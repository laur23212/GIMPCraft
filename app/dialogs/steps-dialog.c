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

/* steps-dialog.c — The window to record steps, and to do them again: with the
 *                  photo that is open, or with many photos at once.
 *
 * exports: see steps-dialog.h
 * related: app/core/gimpsteps.c — records and repeats
 * rules:   The originals are never written: the copies go to a new folder.
 *          It can be closed while something is recorded, and opened again.
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "core/gimp.h"
#include "core/gimp-gui.h"
#include "core/gimp-utils.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpsteps.h"

#include "file/file-open.h"
#include "file/file-save.h"

#include "plug-in/gimppluginmanager-file.h"

#include "display/display-types.h"
#include "display/gimpeasyphotos.h"
#include "display/gimpeasywidgets.h"

#include "steps-dialog.h"

#include "gimp-intl.h"


typedef struct
{
  Gimp        *gimp;
  GimpContext *context;
  gint         ref_count;
  gboolean     closed;

  GtkWidget   *dialog;

  /*  what was recorded earlier  */
  GtkWidget   *home;
  GtkWidget   *record;
  GtkWidget   *record_hint;
  GtkWidget   *saved;
  GtkWidget   *box;
  GtkWidget   *do_it;
  GtkWidget   *done;
  GtkWidget   *done_label;
  GtkWidget   *show;

  /*  while it is recorded  */
  GtkWidget   *recording;
  GtkWidget   *steps;
  GtkWidget   *nothing;
  GtkWidget   *name;
  GtkWidget   *stop;

  /*  many photos  */
  GtkWidget   *working;
  GtkWidget   *bar;
  GFile       *file;
  GSList      *photos;
  gint         n_photos;
  gint         n_done;
  gint         n_failed;
  GFile       *folder;
  guint        work_id;
  gboolean     busy;
  gboolean     cancelled;
} Steps;


static void   steps_update (Steps *self);


static void
steps_unref (Steps *self)
{
  if (--self->ref_count > 0)
    return;

  g_slist_free_full (self->photos, g_object_unref);
  g_clear_object (&self->file);
  g_clear_object (&self->folder);
  g_object_unref (self->context);
  g_free (self);
}

static gchar *
get_name (GFile *file)
{
  gchar *name = g_path_get_basename (gimp_file_get_utf8_name (file));

  if (g_str_has_suffix (name, ".xcf"))
    name[strlen (name) - 4] = '\0';

  return name;
}

/*  A file with this name that is not there yet  */
static GFile *
get_new_file (const gchar *text)
{
  GFile *folder = gimp_steps_get_folder ();
  GFile *file   = NULL;
  gchar *name   = g_strstrip (g_strdup (text));
  gint   i;

  /*  these are not allowed on every system  */
  g_strdelimit (name, "/\\:*?\"<>|", '-');
  if (! *name || *name == '.')
    {
      g_free (name);
      name = g_strdup (_("My steps"));
    }

  for (i = 1; ! file; i++)
    {
      gchar *full = (i == 1 ? g_strdup_printf ("%s.xcf", name) :
                              g_strdup_printf ("%s %d.xcf", name, i));

      file = g_file_get_child (folder, full);
      if (g_file_query_exists (file, NULL))
        g_clear_object (&file);
      g_free (full);
    }

  g_free (name);
  g_object_unref (folder);

  return file;
}

static GFile *
get_chosen (Steps *self)
{
  GtkListBoxRow *row = gtk_list_box_get_selected_row (GTK_LIST_BOX (self->box));

  return row ? g_object_get_data (G_OBJECT (row), "file") : NULL;
}

static void
fill_saved (Steps *self,
            GFile *choose)
{
  GFile           *folder = gimp_steps_get_folder ();
  GFileEnumerator *files;
  GList           *list   = NULL;
  GList           *iter;
  GtkWidget       *first  = NULL;

  gtk_container_foreach (GTK_CONTAINER (self->box),
                         (GtkCallback) gtk_widget_destroy, NULL);

  files = g_file_enumerate_children (folder, G_FILE_ATTRIBUTE_STANDARD_NAME,
                                     G_FILE_QUERY_INFO_NONE, NULL, NULL);
  if (files)
    {
      GFileInfo *info;

      while ((info = g_file_enumerator_next_file (files, NULL, NULL)))
        {
          if (g_str_has_suffix (g_file_info_get_name (info), ".xcf"))
            list = g_list_prepend (list, g_file_enumerator_get_child (files, info));
          g_object_unref (info);
        }

      g_object_unref (files);
    }

  list = g_list_sort (list, (GCompareFunc) gimp_file_compare);

  for (iter = list; iter; iter = g_list_next (iter))
    {
      GtkWidget *row  = gtk_list_box_row_new ();
      GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
      GtkWidget *label;
      gchar     *name = get_name (iter->data);
      gchar     *text = gimp_steps_describe (self->gimp, iter->data);

      gtk_container_set_border_width (GTK_CONTAINER (vbox), 8);
      gtk_container_add (GTK_CONTAINER (row), vbox);

      label = gtk_label_new (name);
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
      gimp_label_set_attributes (GTK_LABEL (label),
                                 PANGO_ATTR_WEIGHT, PANGO_WEIGHT_BOLD,
                                 -1);
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

      label = gtk_label_new (text ? text : _("This file can't be read."));
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
      gtk_label_set_lines (GTK_LABEL (label), 2);
      gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 40);
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

      g_object_set_data_full (G_OBJECT (row), "file",
                              g_object_ref (iter->data), g_object_unref);
      gtk_container_add (GTK_CONTAINER (self->box), row);
      gtk_widget_show_all (row);

      if (! first || (choose && g_file_equal (choose, iter->data)))
        first = row;

      g_free (name);
      g_free (text);
    }

  if (first)
    gtk_list_box_select_row (GTK_LIST_BOX (self->box), GTK_LIST_BOX_ROW (first));

  gtk_widget_set_visible (self->saved, list != NULL);

  g_list_free_full (list, g_object_unref);
  g_object_unref (folder);
}

static void
steps_update (Steps *self)
{
  gboolean image     = gimp_context_get_image (self->context) != NULL;
  gboolean recording = gimp_steps_get_image () != NULL;

  gtk_widget_set_visible (self->working,   self->busy);
  gtk_widget_set_visible (self->recording, recording && ! self->busy);
  gtk_widget_set_visible (self->home,      ! recording && ! self->busy);

  gtk_widget_set_sensitive (self->record, image);
  gtk_widget_set_sensitive (self->do_it,  image);
  gtk_label_set_text (GTK_LABEL (self->record_hint),
                      image ?
                      _("Press Record and edit this photo. Then all your other "
                        "photos can get the same with one click.") :
                      _("Open a photo first. Then you can record what you do."));

  if (recording)
    {
      GList    *list  = gimp_steps_list ();
      GList    *iter;
      gboolean  found = FALSE;

      gtk_container_foreach (GTK_CONTAINER (self->steps),
                             (GtkCallback) gtk_widget_destroy, NULL);

      for (iter = list; iter; iter = g_list_next (iter))
        {
          GimpStepInfo *info  = iter->data;
          GtkWidget    *label = gtk_label_new (NULL);
          gchar        *text;

          if (info->repeated)
            text = g_strdup_printf ("✓  %s", info->label);
          else
            /* TRANSLATORS: %s is what was done, such as "Paintbrush"  */
            text = g_strdup_printf (_("✗  %s – only on this photo, it can't be "
                                      "repeated"), info->label);

          gtk_label_set_text (GTK_LABEL (label), text);
          gtk_label_set_xalign (GTK_LABEL (label), 0.0);
          gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
          gtk_label_set_max_width_chars (GTK_LABEL (label), 40);
          gtk_widget_set_opacity (label, info->repeated ? 1.0 : 0.6);
          gtk_box_pack_start (GTK_BOX (self->steps), label, FALSE, FALSE, 0);
          gtk_widget_show (label);

          found |= info->repeated;
          g_free (text);
        }

      gtk_widget_set_visible (self->nothing, list == NULL);
      gtk_widget_set_sensitive (self->stop, found);

      g_list_free_full (list, (GDestroyNotify) gimp_step_info_free);
    }
}

static void
steps_changed (gpointer data)
{
  steps_update (data);
}

static void
steps_image_changed (GimpContext *context,
                     GimpImage   *image,
                     Steps       *self)
{
  if (! self->busy)
    steps_update (self);
}

static void
show_result (Steps       *self,
             const gchar *text,
             gboolean     folder)
{
  gtk_label_set_text (GTK_LABEL (self->done_label), text);
  gtk_widget_set_visible (self->show, folder);
  gtk_widget_set_visible (self->done, TRUE);
}

static void
record_clicked (GtkWidget *button,
                Steps     *self)
{
  GimpImage *image = gimp_context_get_image (self->context);
  GFile     *file;
  gchar     *name;

  if (! image)
    return;

  file = get_new_file (_("My steps"));
  name = get_name (file);
  gtk_entry_set_text (GTK_ENTRY (self->name), name);
  g_free (name);
  g_object_unref (file);

  gtk_widget_hide (self->done);
  gimp_steps_start (image);
}

static void
stop_clicked (GtkWidget *button,
              Steps     *self)
{
  GFile  *file;
  GError *error = NULL;

  if (! gimp_steps_get_image ())
    return;

  file = get_new_file (gtk_entry_get_text (GTK_ENTRY (self->name)));

  if (gimp_steps_stop (file, &error))
    {
      fill_saved (self, file);
      show_result (self,
                   _("Saved. Now choose other photos, they get the same."),
                   FALSE);
    }
  else
    {
      gimp_message_literal (self->gimp, G_OBJECT (self->dialog),
                            GIMP_MESSAGE_ERROR,
                            error ? error->message : _("It could not be saved."));
      g_clear_error (&error);
    }

  g_object_unref (file);
}

static void
cancel_clicked (GtkWidget *button,
                Steps     *self)
{
  gimp_steps_cancel ();
}

static void
do_it_clicked (GtkWidget *button,
               Steps     *self)
{
  GimpImage *image = gimp_context_get_image (self->context);
  GFile     *file  = get_chosen (self);
  GError    *error = NULL;

  if (! image || ! file)
    return;

  gimp_set_busy (self->gimp);
  if (gimp_steps_play (self->gimp, file, image, self->context, &error))
    show_result (self, _("Done. Ctrl+Z takes it back."), FALSE);
  gimp_unset_busy (self->gimp);
  gimp_image_flush (image);

  if (error)
    {
      gimp_message_literal (self->gimp, G_OBJECT (self->dialog),
                            GIMP_MESSAGE_ERROR, error->message);
      g_error_free (error);
    }
}

/*  "holiday.jpg" in the folder of the copies, also if there are two of them  */
static GFile *
get_output (Steps *self,
            GFile *photo)
{
  static const gchar * const same[] =
  {
    ".jpg", ".jpeg", ".png", ".webp", ".tif", ".tiff"
  };
  gchar       *name      = g_file_get_basename (photo);
  gchar       *dot       = strrchr (name, '.');
  const gchar *extension = ".jpg";
  GFile       *output    = NULL;
  gint         i;

  for (i = 0; dot && i < G_N_ELEMENTS (same); i++)
    if (! g_ascii_strcasecmp (dot, same[i]))
      extension = same[i];

  if (dot && dot != name)
    *dot = '\0';

  for (i = 1; ! output; i++)
    {
      gchar *full = (i == 1 ? g_strconcat (name, extension, NULL) :
                              g_strdup_printf ("%s-%d%s", name, i, extension));

      output = g_file_get_child (self->folder, full);
      if (g_file_query_exists (output, NULL))
        g_clear_object (&output);
      g_free (full);
    }

  g_free (name);

  return output;
}

static gboolean
do_photo (Steps   *self,
          GFile   *photo,
          GError **error)
{
  GimpImage           *image;
  GimpImage           *before  = gimp_context_get_image (self->context);
  GimpDisplay         *display = NULL;
  GimpPlugInProcedure *procedure;
  GFile               *output;
  GimpPDBStatusType    status;
  gboolean             success;

  image = file_open_image (self->gimp, self->context, NULL, photo, 0, 0, TRUE,
                           FALSE, NULL, GIMP_RUN_NONINTERACTIVE, NULL, &status,
                           NULL, error);
  if (! image)
    return FALSE;

  /*  Commands work on the photo that can be seen  */
  if (gimp_steps_need_display (self->gimp, self->file))
    display = gimp_create_display (self->gimp, image, gimp_unit_pixel (), 1.0,
                                   NULL);

  gimp_context_set_image (self->context, image);

  success = gimp_steps_play (self->gimp, self->file, image, self->context, error);

  if (success)
    {
      output    = get_output (self, photo);
      procedure = gimp_plug_in_manager_file_procedure_find (self->gimp->plug_in_manager,
                                                            GIMP_FILE_PROCEDURE_GROUP_EXPORT,
                                                            output, error);
      success = (procedure &&
                 file_save (self->gimp, image, NULL, output, procedure,
                            GIMP_RUN_NONINTERACTIVE, FALSE, FALSE, FALSE,
                            error) == GIMP_PDB_SUCCESS);
      g_object_unref (output);
    }

  if (display)
    gimp_delete_display (self->gimp, display);

  g_object_unref (image);

  if (before && g_list_find (gimp_get_image_iter (self->gimp), before))
    gimp_context_set_image (self->context, before);

  return success;
}

static void
show_progress (Steps *self)
{
  gdouble  fraction = (gdouble) self->n_done / self->n_photos;
  gchar   *text;

  /* TRANSLATORS: for example "Photo 3 of 12 – 17%"  */
  text = g_strdup_printf (_("Photo %d of %d – %d%%"),
                          MIN (self->n_done + 1, self->n_photos), self->n_photos,
                          (gint) (fraction * 100.0));
  gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (self->bar), fraction);
  gtk_progress_bar_set_text (GTK_PROGRESS_BAR (self->bar), text);
  g_free (text);
}

static void
work_ends (Steps *self)
{
  gint     n = self->n_done - self->n_failed;
  gchar   *name;
  GString *text;

  self->busy = FALSE;

  if (self->closed)
    return;

  name = get_name (self->folder);
  text = g_string_new (NULL);
  g_string_append_printf (text,
                          ngettext ("%d photo is ready in the folder \"%s\". "
                                    "The original did not change.",
                                    "%d photos are ready in the folder \"%s\". "
                                    "The originals did not change.", n),
                          n, name);
  g_free (name);
  if (self->n_failed)
    {
      g_string_append_c (text, '\n');
      g_string_append_printf (text,
                              ngettext ("%d file could not be used.",
                                        "%d files could not be used.",
                                        self->n_failed),
                              self->n_failed);
    }

  show_result (self, text->str, n > 0);
  g_string_free (text, TRUE);

  steps_update (self);
}

static gboolean
work (gpointer data)
{
  Steps  *self  = data;
  GFile  *photo;
  GError *error = NULL;

  self->work_id = 0;

  if (! self->photos || self->cancelled)
    {
      work_ends (self);
      steps_unref (self);
      return G_SOURCE_REMOVE;
    }

  photo = self->photos->data;
  self->photos = g_slist_delete_link (self->photos, self->photos);

  if (! do_photo (self, photo, &error))
    {
      self->n_failed++;
      gimp_message (self->gimp, NULL, GIMP_MESSAGE_WARNING, "%s: %s",
                    gimp_file_get_utf8_name (photo),
                    error ? error->message : _("It could not be saved."));
      g_clear_error (&error);
    }

  g_object_unref (photo);
  self->n_done++;

  if (! self->closed)
    show_progress (self);

  /*  so that the progress can be seen before the next one  */
  self->work_id = g_timeout_add (30, work, self);

  return G_SOURCE_REMOVE;
}

static void
photos_chosen (GSList   *files,
               gpointer  data)
{
  Steps  *self = data;
  GFile  *file;
  GFile  *parent;
  gchar  *name;
  GError *error = NULL;
  GSList *list;
  gint    i;

  if (self->closed || self->busy)
    return;

  file = get_chosen (self);
  if (! file || ! files)
    return;

  g_set_object (&self->file, file);
  g_slist_free_full (self->photos, g_object_unref);
  self->photos = NULL;
  for (list = files; list; list = g_slist_next (list))
    self->photos = g_slist_append (self->photos, g_object_ref (list->data));

  /*  a new folder next to the photos  */
  g_clear_object (&self->folder);
  parent = g_file_get_parent (self->photos->data);
  name   = get_name (file);

  for (i = 1; ! self->folder; i++)
    {
      gchar *full = (i == 1 ? g_strdup (name) :
                              g_strdup_printf ("%s (%d)", name, i));

      self->folder = g_file_get_child (parent, full);
      if (g_file_query_exists (self->folder, NULL))
        g_clear_object (&self->folder);
      g_free (full);
    }

  g_free (name);
  g_object_unref (parent);

  if (! g_file_make_directory (self->folder, NULL, &error))
    {
      gimp_message_literal (self->gimp, G_OBJECT (self->dialog),
                            GIMP_MESSAGE_ERROR, error->message);
      g_error_free (error);
      return;
    }

  self->n_photos  = g_slist_length (self->photos);
  self->n_done    = 0;
  self->n_failed  = 0;
  self->busy      = TRUE;
  self->cancelled = FALSE;

  gtk_widget_hide (self->done);
  show_progress (self);
  steps_update (self);

  self->ref_count++;
  self->work_id = g_timeout_add (30, work, self);
}

static void
many_clicked (GtkWidget *button,
              Steps     *self)
{
  gimp_easy_photos_choose (self->dialog,
                           _("Choose the photos. Yours stay as they are, the "
                             "copies go to a new folder next to them"),
                           _("Do it (%d)"), 1, 9999,
                           photos_chosen, self);
}

static void
work_stop_clicked (GtkWidget *button,
                   Steps     *self)
{
  self->cancelled = TRUE;
}

static void
show_clicked (GtkWidget *button,
              Steps     *self)
{
  GError *error = NULL;

  if (self->folder && ! gimp_file_show_in_file_manager (self->folder, &error))
    {
      gimp_message_literal (self->gimp, G_OBJECT (self->dialog),
                            GIMP_MESSAGE_ERROR, error ? error->message : "");
      g_clear_error (&error);
    }
}

static void
renamed (GtkWidget   *box,
         const gchar *text,
         gpointer     data)
{
  Steps *self = data;
  GFile *file = get_chosen (self);
  GFile *target;
  gchar *old;

  if (! file)
    return;

  old = get_name (file);

  if (strcmp (old, text))
    {
      g_object_ref (file);
      target = get_new_file (text);
      if (g_file_move (file, target, G_FILE_COPY_NONE, NULL, NULL, NULL, NULL))
        fill_saved (self, target);
      g_object_unref (target);
      g_object_unref (file);
    }

  g_free (old);
}

static void
rename_clicked (GtkWidget *button,
                Steps     *self)
{
  GFile *file = get_chosen (self);

  if (file)
    {
      gchar *name = get_name (file);

      gtk_widget_show (gimp_query_string_box (_("Rename"), self->dialog,
                                              gimp_standard_help_func, NULL,
                                              _("New name"), name,
                                              G_OBJECT (self->dialog), "destroy",
                                              renamed, self, NULL));
      g_free (name);
    }
}

static void
deleted (GtkWidget *box,
         gboolean   yes,
         gpointer   data)
{
  Steps *self = data;
  GFile *file = get_chosen (self);

  if (yes && file)
    {
      if (! g_file_trash (file, NULL, NULL))
        g_file_delete (file, NULL, NULL);
      gtk_widget_hide (self->done);
      fill_saved (self, NULL);
    }
}

static void
delete_clicked (GtkWidget *button,
                Steps     *self)
{
  GFile *file = get_chosen (self);

  if (file)
    {
      gchar *name = get_name (file);
      gchar *text = g_strdup_printf (_("Delete the steps \"%s\"? Your photos "
                                       "stay as they are."), name);

      gtk_widget_show (gimp_query_boolean_box (_("Delete"), self->dialog,
                                               gimp_standard_help_func, NULL,
                                               GIMP_ICON_DIALOG_QUESTION, text,
                                               _("_Delete"), _("_Cancel"),
                                               G_OBJECT (self->dialog), "destroy",
                                               deleted, self, NULL));
      g_free (text);
      g_free (name);
    }
}

static void
steps_destroy (GtkWidget *dialog,
               Steps     *self)
{
  self->closed    = TRUE;
  self->cancelled = TRUE;

  gimp_steps_watch (NULL, NULL);
  g_signal_handlers_disconnect_by_data (self->context, self);
  steps_unref (self);
}

static GtkWidget *
add_button (GtkWidget   *box,
            const gchar *icon_name,
            const gchar *text,
            const gchar *hint,
            GCallback    callback,
            Steps       *self)
{
  GtkWidget *button = gtk_button_new_with_mnemonic (text);

  if (icon_name)
    {
      gtk_button_set_image (GTK_BUTTON (button),
                            gtk_image_new_from_icon_name (icon_name,
                                                          GTK_ICON_SIZE_BUTTON));
      gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);
    }

  gimp_help_set_help_data (button, hint, NULL);
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
  g_signal_connect (button, "clicked", callback, self);

  return button;
}

static GtkWidget *
add_text (GtkWidget   *box,
          const gchar *text)
{
  GtkWidget *label = gtk_label_new (text);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_line_wrap_mode (GTK_LABEL (label), PANGO_WRAP_WORD_CHAR);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 44);
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);

  return label;
}


/*  public functions  */

GtkWidget *
steps_dialog_create (Gimp *gimp)
{
  Steps     *self;
  GtkWidget *vbox;
  GtkWidget *hbox;
  GtkWidget *scrolled;
  GtkWidget *label;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  self = g_new0 (Steps, 1);
  self->ref_count = 1;
  self->gimp      = gimp;
  self->context   = g_object_ref (gimp_get_user_context (gimp));

  self->dialog = gimp_dialog_new (_("My Steps"), "gimp-steps-dialog",
                                  NULL, 0, NULL, NULL,
                                  _("_Close"), GTK_RESPONSE_CLOSE,
                                  NULL);
  gtk_window_set_default_size (GTK_WINDOW (self->dialog), 380, -1);
  gtk_window_set_resizable (GTK_WINDOW (self->dialog), FALSE);
  g_signal_connect (self->dialog, "response",
                    G_CALLBACK (gtk_widget_destroy),
                    NULL);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (self->dialog))),
                      vbox, TRUE, TRUE, 0);
  gtk_widget_show (vbox);

  /*  what was recorded earlier  */
  self->home = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
  gtk_box_pack_start (GTK_BOX (vbox), self->home, TRUE, TRUE, 0);

  self->record_hint = add_text (self->home, NULL);
  self->record = add_button (self->home, "media-record", _("_Record"), NULL,
                             G_CALLBACK (record_clicked), self);

  self->done = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_box_pack_start (GTK_BOX (self->home), self->done, FALSE, FALSE, 0);
  self->done_label = add_text (self->done, NULL);
  self->show = add_button (self->done, "folder-open", _("_Show them"), NULL,
                           G_CALLBACK (show_clicked), self);

  self->saved = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_box_pack_start (GTK_BOX (self->home), self->saved, TRUE, TRUE, 0);

  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolled),
                                       GTK_SHADOW_IN);
  gtk_scrolled_window_set_propagate_natural_height (GTK_SCROLLED_WINDOW (scrolled),
                                                    TRUE);
  gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (scrolled), 260);
  gtk_box_pack_start (GTK_BOX (self->saved), scrolled, TRUE, TRUE, 0);

  self->box = gtk_list_box_new ();
  gtk_widget_set_name (self->box, "gimp-steps-list");
  gtk_list_box_set_selection_mode (GTK_LIST_BOX (self->box),
                                   GTK_SELECTION_BROWSE);
  gtk_container_add (GTK_CONTAINER (scrolled), self->box);

  self->do_it = add_button (self->saved, NULL, _("Do it on _this photo"), NULL,
                            G_CALLBACK (do_it_clicked), self);
  add_button (self->saved, NULL, _("Do it on _many photos..."),
              _("Your photos stay as they are, the copies go to a new folder "
                "next to them"),
              G_CALLBACK (many_clicked), self);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_box_pack_start (GTK_BOX (self->saved), hbox, FALSE, FALSE, 0);
  gtk_box_set_child_packing (GTK_BOX (self->saved), hbox, FALSE, TRUE, 0,
                             GTK_PACK_START);
  gtk_box_set_child_packing (GTK_BOX (hbox),
                             add_button (hbox, NULL, _("Re_name..."), NULL,
                                         G_CALLBACK (rename_clicked), self),
                             TRUE, TRUE, 0, GTK_PACK_START);
  gtk_box_set_child_packing (GTK_BOX (hbox),
                             add_button (hbox, NULL, _("_Delete..."), NULL,
                                         G_CALLBACK (delete_clicked), self),
                             TRUE, TRUE, 0, GTK_PACK_START);

  gtk_widget_show_all (self->home);
  gtk_widget_hide (self->done);

  /*  while it is recorded  */
  self->recording = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
  gtk_box_pack_start (GTK_BOX (vbox), self->recording, TRUE, TRUE, 0);

  label = add_text (self->recording, NULL);
  gtk_label_set_markup (GTK_LABEL (label),
                        /* TRANSLATORS: keep the tags as they are  */
                        _("<span foreground=\"#e5484d\">●</span> <b>Recording. "
                          "Edit your photo now.</b>"));

  self->nothing = add_text (self->recording,
                            _("Everything you do will be listed here: looks, "
                              "light, crop, size, texts, filters. Only what "
                              "you paint by hand can't be repeated."));

  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_propagate_natural_height (GTK_SCROLLED_WINDOW (scrolled),
                                                    TRUE);
  gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (scrolled), 260);
  gtk_box_pack_start (GTK_BOX (self->recording), scrolled, TRUE, TRUE, 0);
  self->steps = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_container_add (GTK_CONTAINER (scrolled), self->steps);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (self->recording), hbox, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (hbox), gtk_label_new (_("Name")), FALSE, FALSE, 0);
  self->name = gtk_entry_new ();
  gtk_entry_set_text (GTK_ENTRY (self->name), _("My steps"));
  gtk_box_pack_start (GTK_BOX (hbox), self->name, TRUE, TRUE, 0);
  g_signal_connect (self->name, "activate",
                    G_CALLBACK (stop_clicked),
                    self);

  self->stop = add_button (self->recording, "media-playback-stop",
                           _("_Stop and save"), NULL,
                           G_CALLBACK (stop_clicked), self);
  add_button (self->recording, NULL, _("Don't save it"),
              _("What you did to the photo stays"),
              G_CALLBACK (cancel_clicked), self);

  gtk_widget_show_all (self->recording);

  /*  many photos  */
  self->working = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
  gtk_box_pack_start (GTK_BOX (vbox), self->working, TRUE, TRUE, 0);
  self->bar = gtk_progress_bar_new ();
  gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (self->bar), TRUE);
  gtk_box_pack_start (GTK_BOX (self->working), self->bar, FALSE, FALSE, 0);
  add_button (self->working, NULL, _("_Stop"),
              _("The photos that are ready stay"),
              G_CALLBACK (work_stop_clicked), self);
  gtk_widget_show_all (self->working);

  g_signal_connect (self->dialog, "destroy",
                    G_CALLBACK (steps_destroy),
                    self);
  g_signal_connect (self->context, "image-changed",
                    G_CALLBACK (steps_image_changed),
                    self);
  gimp_steps_watch (steps_changed, self);

  fill_saved (self, NULL);
  steps_update (self);

  return self->dialog;
}
