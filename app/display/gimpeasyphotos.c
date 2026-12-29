/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/* gimpeasyphotos.c — Chooses several photos, and shows how far their work is.
 *
 * exports: see gimpeasyphotos.h
 * used_by: app/display/gimpeasypanel.c, for the collage,
 *          app/display/gimpeasywidgets.c → gimp_easy_choose_picture()
 * rules:   The button always answers. The file window of the system does
 *          nothing when one of the chosen things is a folder, so this has its
 *          own buttons and looks into the folders.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-29 | easy mode | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimpimage.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpeasyphotos.h"
#include "gimpimagewindow.h"

#include "gimp-intl.h"


#define PREVIEW_SIZE 200


typedef struct
{
  GtkWidget         *dialog;
  GtkFileChooser    *chooser;
  GtkWidget         *ok;
  GtkWidget         *hint;
  const gchar       *button;
  gint               min;
  gint               max;
  GimpEasyFilesFunc  func;
  gpointer           data;
} Photos;


static const gchar *endings[] =
{
  "jpg", "jpeg", "png", "webp", "heic", "heif", "avif", "jxl", "gif", "bmp",
  "tif", "tiff", "xcf", "psd"
};


/*  where the last ones were  */
static GFile *last_folder = NULL;


/*  private functions  */

static gboolean
is_photo (const gchar *name)
{
  const gchar *dot = strrchr (name, '.');
  gint         i;

  if (! dot || name[0] == '.')
    return FALSE;

  for (i = 0; i < G_N_ELEMENTS (endings); i++)
    if (! g_ascii_strcasecmp (dot + 1, endings[i]))
      return TRUE;

  return FALSE;
}

static gint
compare_files (gconstpointer a,
               gconstpointer b)
{
  gchar *name_a = g_file_get_path ((GFile *) a);
  gchar *name_b = g_file_get_path ((GFile *) b);
  gint   result = g_strcmp0 (name_a, name_b);

  g_free (name_a);
  g_free (name_b);

  return result;
}

/*  The photos in a folder, not in those below it  */
static GSList *
get_photos_in (GFile *folder)
{
  GFileEnumerator *children;
  GFileInfo       *info;
  GSList          *files = NULL;

  children = g_file_enumerate_children (folder,
                                        G_FILE_ATTRIBUTE_STANDARD_NAME ","
                                        G_FILE_ATTRIBUTE_STANDARD_TYPE,
                                        G_FILE_QUERY_INFO_NONE, NULL, NULL);
  if (! children)
    return NULL;

  while ((info = g_file_enumerator_next_file (children, NULL, NULL)))
    {
      if (g_file_info_get_file_type (info) == G_FILE_TYPE_REGULAR &&
          is_photo (g_file_info_get_name (info)))
        files = g_slist_prepend (files,
                                 g_file_get_child (folder,
                                                   g_file_info_get_name (info)));
      g_object_unref (info);
    }

  g_object_unref (children);

  return g_slist_sort (files, compare_files);
}

/*  All that was chosen, with what is in the folders  */
static GSList *
photos_get_files (Photos *photos)
{
  GSList *chosen = gtk_file_chooser_get_files (photos->chooser);
  GSList *files  = NULL;
  GSList *list;

  for (list = chosen; list; list = g_slist_next (list))
    {
      if (g_file_query_file_type (list->data, G_FILE_QUERY_INFO_NONE, NULL) !=
          G_FILE_TYPE_DIRECTORY)
        files = g_slist_append (files, g_object_ref (list->data));
      else if (photos->max > 1)
        files = g_slist_concat (files, get_photos_in (list->data));
    }

  g_slist_free_full (chosen, g_object_unref);

  return files;
}

static void
photos_changed (GtkFileChooser *chooser,
                Photos         *photos)
{
  GSList *files = photos_get_files (photos);
  gint    n     = g_slist_length (files);
  gchar  *text;

  g_slist_free_full (files, g_object_unref);

  text = g_strdup_printf (photos->button, CLAMP (n, photos->min, photos->max));
  gtk_button_set_label (GTK_BUTTON (photos->ok), text);
  gtk_widget_set_sensitive (photos->ok, n >= photos->min);
  g_free (text);

  if (photos->max == 1)
    text = g_strdup (_("Click on the photo you want."));
  else if (n == 0)
    text = g_strdup (_("Hold Ctrl and click to choose several photos. You can "
                       "also click on a folder."));
  else if (n < photos->min)
    text = g_strdup_printf (_("%d chosen. Hold Ctrl and click on more."), n);
  else if (n > photos->max)
    text = g_strdup_printf (_("%d chosen. The first %d are used."),
                            n, photos->max);
  else
    text = g_strdup_printf (_("%d chosen."), n);

  gtk_label_set_text (GTK_LABEL (photos->hint), text);
  g_free (text);
}

static void
photos_update_preview (GtkFileChooser *chooser,
                       GtkWidget      *image)
{
  gchar     *name   = gtk_file_chooser_get_preview_filename (chooser);
  GdkPixbuf *pixbuf = NULL;

  if (name && g_file_test (name, G_FILE_TEST_IS_REGULAR))
    {
      pixbuf = gdk_pixbuf_new_from_file_at_size (name,
                                                 PREVIEW_SIZE, PREVIEW_SIZE,
                                                 NULL);
      if (pixbuf)
        {
          GdkPixbuf *turned = gdk_pixbuf_apply_embedded_orientation (pixbuf);

          g_object_unref (pixbuf);
          pixbuf = turned;
        }
    }

  gtk_image_set_from_pixbuf (GTK_IMAGE (image), pixbuf);
  gtk_file_chooser_set_preview_widget_active (chooser, pixbuf != NULL);
  g_clear_object (&pixbuf);
  g_free (name);
}

static void
photos_response (GtkWidget *dialog,
                 gint       response,
                 Photos    *photos)
{
  GSList *files = NULL;

  if (response == GTK_RESPONSE_OK)
    {
      files = photos_get_files (photos);

      if (g_slist_length (files) < photos->min)
        {
          g_slist_free_full (files, g_object_unref);
          return;
        }
    }

  gtk_widget_hide (dialog);

  if (files)
    {
      g_clear_object (&last_folder);
      last_folder = gtk_file_chooser_get_current_folder_file (photos->chooser);
    }

  if (files)
    {
      GSList *rest = g_slist_nth (files, photos->max - 1);

      if (rest)
        {
          g_slist_free_full (rest->next, g_object_unref);
          rest->next = NULL;
        }

      photos->func (files, photos->data);
      g_slist_free_full (files, g_object_unref);
    }

  gtk_widget_destroy (dialog);
}

/*  A double-click: on a folder it is opened already, on a photo it is enough  */
static void
photos_activated (GtkFileChooser *chooser,
                  Photos         *photos)
{
  if (gtk_widget_get_sensitive (photos->ok))
    gtk_dialog_response (GTK_DIALOG (photos->dialog), GTK_RESPONSE_OK);
}


/*  public functions  */

void
gimp_easy_photos_choose (GtkWidget         *parent,
                         const gchar       *title,
                         const gchar       *button,
                         gint               min,
                         gint               max,
                         GimpEasyFilesFunc  func,
                         gpointer           data)
{
  Photos        *photos;
  GtkWidget     *box;
  GtkWidget     *image;
  GtkFileFilter *filter;
  GtkWidget     *window;
  GFile         *file = NULL;
  const gchar   *folder;
  gint           i;

  g_return_if_fail (GTK_IS_WIDGET (parent));
  g_return_if_fail (func != NULL);

  photos = g_new0 (Photos, 1);
  photos->button = button;
  photos->min    = min;
  photos->max    = max;
  photos->func   = func;
  photos->data   = data;

  photos->dialog = gimp_dialog_new (title, "gimp-easy-photos",
                                    gtk_widget_get_toplevel (parent),
                                    GTK_DIALOG_MODAL |
                                    GTK_DIALOG_DESTROY_WITH_PARENT,
                                    NULL, NULL,
                                    _("_Cancel"), GTK_RESPONSE_CANCEL,
                                    "",           GTK_RESPONSE_OK,
                                    NULL);
  gtk_window_set_default_size (GTK_WINDOW (photos->dialog), 860, 560);
  g_object_set_data_full (G_OBJECT (photos->dialog), "gimp-easy-photos",
                          photos, g_free);
  photos->ok = gtk_dialog_get_widget_for_response (GTK_DIALOG (photos->dialog),
                                                   GTK_RESPONSE_OK);
  gtk_style_context_add_class (gtk_widget_get_style_context (photos->ok),
                               "suggested-action");
  gtk_dialog_set_default_response (GTK_DIALOG (photos->dialog),
                                   GTK_RESPONSE_OK);
  g_signal_connect (photos->dialog, "response",
                    G_CALLBACK (photos_response), photos);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width (GTK_CONTAINER (box), 8);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (photos->dialog))),
                      box, TRUE, TRUE, 0);

  photos->hint = gtk_label_new (NULL);
  gimp_label_set_attributes (GTK_LABEL (photos->hint),
                             PANGO_ATTR_WEIGHT, PANGO_WEIGHT_BOLD,
                             -1);
  gtk_box_pack_start (GTK_BOX (box), photos->hint, FALSE, FALSE, 0);

  photos->chooser =
    GTK_FILE_CHOOSER (gtk_file_chooser_widget_new (GTK_FILE_CHOOSER_ACTION_OPEN));
  gtk_file_chooser_set_select_multiple (photos->chooser, max > 1);
  gtk_box_pack_start (GTK_BOX (box), GTK_WIDGET (photos->chooser), TRUE, TRUE, 0);

  /*  other photos are mostly next to the one that is open  */
  window = gtk_widget_get_toplevel (parent);
  if (last_folder)
    {
      gtk_file_chooser_set_current_folder_file (photos->chooser, last_folder,
                                                NULL);
    }
  else if (GIMP_IS_IMAGE_WINDOW (window))
    {
      GimpDisplayShell *shell;
      GimpImage        *open = NULL;

      shell = gimp_image_window_get_active_shell (GIMP_IMAGE_WINDOW (window));
      if (shell && shell->display)
        open = gimp_display_get_image (shell->display);
      if (open)
        file = gimp_image_get_any_file (open);
    }

  folder = g_get_user_special_dir (G_USER_DIRECTORY_PICTURES);
  if (file && g_file_is_native (file))
    {
      GFile *open_folder = g_file_get_parent (file);

      gtk_file_chooser_set_current_folder_file (photos->chooser, open_folder,
                                                NULL);
      g_object_unref (open_folder);
    }
  else if (folder && ! last_folder)
    gtk_file_chooser_set_current_folder (photos->chooser, folder);

  filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (filter, _("Pictures"));
  for (i = 0; i < G_N_ELEMENTS (endings); i++)
    {
      GString     *pattern = g_string_new ("*.");
      const gchar *c;

      /*  cameras write IMG_1234.JPG  */
      for (c = endings[i]; *c; c++)
        g_string_append_printf (pattern, "[%c%c]", *c, g_ascii_toupper (*c));

      gtk_file_filter_add_pattern (filter, pattern->str);
      g_string_free (pattern, TRUE);
    }
  gtk_file_chooser_add_filter (photos->chooser, filter);

  filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (filter, _("All files"));
  gtk_file_filter_add_pattern (filter, "*");
  gtk_file_chooser_add_filter (photos->chooser, filter);

  image = gtk_image_new ();
  gtk_widget_set_size_request (image, PREVIEW_SIZE, -1);
  gtk_widget_show (image);
  gtk_file_chooser_set_preview_widget (photos->chooser, image);
  gtk_file_chooser_set_use_preview_label (photos->chooser, FALSE);
  g_signal_connect (photos->chooser, "update-preview",
                    G_CALLBACK (photos_update_preview), image);
  g_signal_connect (photos->chooser, "selection-changed",
                    G_CALLBACK (photos_changed), photos);
  g_signal_connect (photos->chooser, "file-activated",
                    G_CALLBACK (photos_activated), photos);

  photos_changed (photos->chooser, photos);

  gtk_widget_show_all (box);
  gtk_widget_show (photos->dialog);
}

GtkWidget *
gimp_easy_progress_new (GtkWidget   *parent,
                        const gchar *title)
{
  GtkWidget *window;
  GtkWidget *box;
  GtkWidget *label;
  GtkWidget *bar;

  window = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title (GTK_WINDOW (window), title);
  gtk_window_set_transient_for (GTK_WINDOW (window),
                                GTK_WINDOW (gtk_widget_get_toplevel (parent)));
  gtk_window_set_modal (GTK_WINDOW (window), TRUE);
  gtk_window_set_type_hint (GTK_WINDOW (window), GDK_WINDOW_TYPE_HINT_DIALOG);
  gtk_window_set_position (GTK_WINDOW (window), GTK_WIN_POS_CENTER_ON_PARENT);
  gtk_window_set_resizable (GTK_WINDOW (window), FALSE);
  gtk_window_set_deletable (GTK_WINDOW (window), FALSE);
  g_signal_connect (window, "delete-event", G_CALLBACK (gtk_true), NULL);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width (GTK_CONTAINER (box), 24);
  gtk_container_add (GTK_CONTAINER (window), box);

  label = gtk_label_new (title);
  gimp_label_set_attributes (GTK_LABEL (label),
                             PANGO_ATTR_WEIGHT, PANGO_WEIGHT_BOLD,
                             PANGO_ATTR_SCALE,  PANGO_SCALE_LARGE,
                             -1);
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);

  bar = gtk_progress_bar_new ();
  gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (bar), TRUE);
  gtk_widget_set_size_request (bar, 340, -1);
  gtk_box_pack_start (GTK_BOX (box), bar, FALSE, FALSE, 0);

  label = gtk_label_new (NULL);
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);

  g_object_set_data (G_OBJECT (window), "box",   box);
  g_object_set_data (G_OBJECT (window), "bar",   bar);
  g_object_set_data (G_OBJECT (window), "label", label);
  gtk_widget_show_all (window);

  return window;
}

void
gimp_easy_progress_set (GtkWidget   *progress,
                        gdouble      fraction,
                        const gchar *text)
{
  gint64 until = g_get_monotonic_time () + 60 * 1000;

  gtk_progress_bar_set_fraction (g_object_get_data (G_OBJECT (progress), "bar"),
                                 CLAMP (fraction, 0.0, 1.0));
  gtk_label_set_text (g_object_get_data (G_OBJECT (progress), "label"), text);

  /*  the work goes on in this thread, but this has to be seen  */
  do
    {
      while (gtk_events_pending ())
        gtk_main_iteration ();
      g_usleep (4000);
    }
  while (g_get_monotonic_time () < until);
}

static void
progress_stop_clicked (GtkWidget *button,
                       GtkWidget *progress)
{
  g_object_set_data (G_OBJECT (progress), "stopped", GINT_TO_POINTER (TRUE));
  gtk_widget_set_sensitive (button, FALSE);
}

void
gimp_easy_progress_add_stop (GtkWidget   *progress,
                             const gchar *label)
{
  GtkWidget *button = gtk_button_new_with_label (label);

  gtk_widget_set_halign (button, GTK_ALIGN_CENTER);
  gtk_box_pack_start (g_object_get_data (G_OBJECT (progress), "box"), button,
                      FALSE, FALSE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (progress_stop_clicked), progress);
  gtk_widget_show (button);
}

gboolean
gimp_easy_progress_is_stopped (GtkWidget *progress)
{
  return g_object_get_data (G_OBJECT (progress), "stopped") != NULL;
}
