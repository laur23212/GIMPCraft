/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * template-gallery-dialog.c
 * Copyright (C) 2026 GIMPCraft contributors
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

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "core/gimp.h"
#include "core/gimp-utils.h"
#include "core/gimpcontext.h"
#include "core/gimperror.h"
#include "core/gimpimage.h"
#include "core/gimppickable.h"
#include "core/gimpprogress.h"
#include "core/gimpprojection.h"

#include "file/file-open.h"
#include "file/file-save.h"

#include "plug-in/gimppluginmanager-file.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "template-gallery-dialog.h"

#include "gimp-intl.h"


/*  A gallery of designs to start from. Each template is an image file with a
 *  preview of the same name plus ".png" next to it, or in place of ".xcf" for
 *  those that come with GIMPCraft. Not to be confused with GimpTemplate, which
 *  only knows sizes.
 */

#define TEMPLATES_DIR   "design-templates"
#define PREVIEW_WIDTH   170
#define PREVIEW_HEIGHT  180
#define PREVIEW_SIZE    360    /*  of the saved files  */

enum
{
  RESPONSE_DELETE = 1
};

/*  What someone wants to do with it, not how large the page is  */
typedef enum
{
  PURPOSE_ALL,
  PURPOSE_CELEBRATE,
  PURPOSE_PHOTOS,
  PURPOSE_SELL,
  PURPOSE_EVENT,
  PURPOSE_SOCIAL,
  PURPOSE_OWN
} Purpose;

static const gchar * const purposes[] =
{
  N_("All"),
  N_("Celebrate and thank"),
  N_("Show my photos"),
  N_("Sell and shop"),
  N_("Announce an event"),
  N_("Social media"),
  N_("My templates")
};

typedef struct
{
  const gchar *path;      /*  without the extension  */
  const gchar *name;
  const gchar *format;
  Purpose      purpose;
} Design;

/*  in the order in which they are shown  */
static const Design designs[] =
{
  { "card/birthday-invitation", N_("Birthday invitation"), N_("A5 card"), PURPOSE_CELEBRATE },
  { "card/wedding-invitation", N_("Wedding invitation"), N_("A5 card"), PURPOSE_CELEBRATE },
  { "card/save-the-date", N_("Save the date"), N_("A5 card"), PURPOSE_CELEBRATE },
  { "card/wedding-thank-you", N_("Wedding thank you"), N_("A6 card"), PURPOSE_CELEBRATE },
  { "card/wedding-menu", N_("Wedding menu"), N_("Tall card"), PURPOSE_CELEBRATE },
  { "collage/love-story", N_("Love story"), N_("Photos and a title"), PURPOSE_CELEBRATE },
  { "card/thank-you", N_("Thank you"), N_("A6 card"), PURPOSE_CELEBRATE },
  { "card/christmas-card", N_("Christmas card"), N_("A5 card"), PURPOSE_CELEBRATE },
  { "collage/two-photos", N_("Two photos"), N_("Square"), PURPOSE_PHOTOS },
  { "collage/four-photos", N_("Four photos"), N_("Square"), PURPOSE_PHOTOS },
  { "collage/six-photos", N_("Six photos"), N_("Wide"), PURPOSE_PHOTOS },
  { "collage/before-and-after", N_("Before and after"), N_("Square"), PURPOSE_PHOTOS },
  { "collage/photo-wall", N_("Photo wall"), N_("Wide"), PURPOSE_PHOTOS },
  { "business/for-sale", N_("For sale"), N_("A4 page"), PURPOSE_SELL },
  { "business/price-list", N_("Price list"), N_("A4 page"), PURPOSE_SELL },
  { "business/business-card", N_("Business card"), N_("Small card"), PURPOSE_SELL },
  { "instagram-post/summer-sale", N_("Summer sale"), N_("Instagram post"), PURPOSE_SELL },
  { "instagram-post/new-product", N_("New product"), N_("Instagram post"), PURPOSE_SELL },
  { "sign/wifi-cafe", N_("Wifi cafe"), N_("Sign"), PURPOSE_SELL },
  { "sign/wifi-classic", N_("Wifi classic"), N_("Sign"), PURPOSE_SELL },
  { "sign/wifi-night", N_("Wifi night"), N_("Sign"), PURPOSE_SELL },
  { "poster/flea-market", N_("Flea market"), N_("Poster"), PURPOSE_EVENT },
  { "poster/live-music", N_("Live music"), N_("Poster"), PURPOSE_EVENT },
  { "poster/open-day", N_("Open day"), N_("Poster"), PURPOSE_EVENT },
  { "poster/business-day", N_("Business day"), N_("Poster"), PURPOSE_EVENT },
  { "poster/open-school", N_("Open school"), N_("Poster"), PURPOSE_EVENT },
  { "poster/wellness-day", N_("Wellness day"), N_("Poster"), PURPOSE_EVENT },
  { "poster/cooking-workshop", N_("Cooking workshop"), N_("Poster"), PURPOSE_EVENT },
  { "poster/leadership-workshop",
    N_("Leadership workshop"), N_("Poster"), PURPOSE_EVENT },
  { "poster/photography-workshop",
    N_("Photography workshop"), N_("Poster"), PURPOSE_EVENT },
  { "poster/health-forum", N_("Health forum"), N_("Poster"), PURPOSE_EVENT },
  { "poster/marketing-conference",
    N_("Marketing conference"), N_("Poster"), PURPOSE_EVENT },
  { "poster/online-conference", N_("Online conference"), N_("Poster"), PURPOSE_EVENT },
  { "instagram-post/quote", N_("Quote"), N_("Instagram post"), PURPOSE_SOCIAL },
  { "story/new-video", N_("New video"), N_("Story"), PURPOSE_SOCIAL },
  { "story/questions", N_("Questions"), N_("Story"), PURPOSE_SOCIAL },
  { "story/opening", N_("Opening"), N_("Story"), PURPOSE_SOCIAL },
  { "thumbnail/travel", N_("Travel"), N_("Video thumbnail"), PURPOSE_SOCIAL },
  { "thumbnail/tutorial", N_("Tutorial"), N_("Video thumbnail"), PURPOSE_SOCIAL },
  { "thumbnail/comparison", N_("Comparison"), N_("Video thumbnail"), PURPOSE_SOCIAL }
};

typedef struct
{
  const gchar *name;
  const gchar *uri;
} Website;

static const Website websites[] =
{
  { "PSDFreebies",        "https://www.psdfreebies.com/"               },
  { "Free PSD Templates", "https://free-psd-templates.com/"            },
  { "Resource Boy",       "https://resourceboy.com/flyers/"            },
  { "Elegantflyer",       "https://www.elegantflyer.com/"              },
  { "Vecteezy",           "https://www.vecteezy.com/free-psd/template-psd-free" }
};

typedef struct
{
  GtkWidget   *dialog;
  GtkWidget   *search;
  GtkWidget   *list;
  GtkWidget   *flow;
  GimpContext *context;
} TemplateGallery;


static void       template_gallery_free          (TemplateGallery *gallery);
static void       template_gallery_response      (GtkWidget       *dialog,
                                                  gint             response,
                                                  TemplateGallery *gallery);
static void       template_gallery_reload        (TemplateGallery *gallery);
static void       template_gallery_filter        (TemplateGallery *gallery);
static gboolean   template_gallery_is_visible    (GtkFlowBoxChild *child,
                                                  gpointer         data);
static void       template_gallery_selected      (GtkFlowBox      *flow,
                                                  TemplateGallery *gallery);
static void       template_gallery_stop_search   (GtkSearchEntry  *search,
                                                  TemplateGallery *gallery);
static void       template_gallery_activated     (GtkFlowBox      *flow,
                                                  GtkFlowBoxChild *child,
                                                  TemplateGallery *gallery);
static void       template_gallery_add_clicked   (GtkWidget       *button,
                                                  TemplateGallery *gallery);


static GFile *
get_user_dir (void)
{
  return gimp_directory_file (TEMPLATES_DIR, NULL);
}

static gchar *
get_readable_name (const gchar *basename)
{
  gchar *name = g_strdup (basename);
  gchar *dot  = strrchr (name, '.');

  if (dot && dot != name)
    *dot = '\0';

  return name;
}

/*  A free name in the folder of the user. The preview is the same path plus
 *  ".png", so "a.psd" and "a.xcf" can both be there.
 */
static GFile *
get_free_file (const gchar  *name,
               const gchar  *extension,
               GError      **error)
{
  GFile *dir   = get_user_dir ();
  GFile *file  = NULL;
  gchar *clean = g_strstrip (g_strdup (name));
  gint   n;

  g_strdelimit (clean, "/\\:*?\"<>|\n\r\t", '-');

  if (! *clean || *clean == '.')
    {
      g_free (clean);
      clean = g_strdup (_("Template"));
    }

  if (g_mkdir_with_parents (g_file_peek_path (dir), 0700) != 0)
    {
      g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                   _("Could not create the folder '%s'."),
                   gimp_file_get_utf8_name (dir));
    }
  else
    {
      for (n = 1; ; n++)
        {
          gchar *basename = (n == 1 ?
                             g_strdup_printf ("%s%s", clean, extension) :
                             g_strdup_printf ("%s %d%s", clean, n, extension));

          file = g_file_get_child (dir, basename);
          g_free (basename);

          if (! g_file_query_exists (file, NULL))
            break;

          g_object_unref (file);
        }
    }

  g_free (clean);
  g_object_unref (dir);

  return file;
}

static gboolean
save_preview (GimpImage    *image,
              GFile        *file,
              GError      **error)
{
  GimpPickable *pickable = GIMP_PICKABLE (gimp_image_get_projection (image));
  GdkPixbuf    *pixbuf;
  gchar        *path;
  gdouble       scale;
  gint          width;
  gint          height;
  gboolean      success;

  scale = MIN (1.0, (gdouble) PREVIEW_SIZE /
                    MAX (gimp_image_get_width  (image),
                         gimp_image_get_height (image)));

  width  = MAX (1, (gint) (gimp_image_get_width  (image) * scale));
  height = MAX (1, (gint) (gimp_image_get_height (image) * scale));

  /*  not gimp_viewable_get_pixbuf(), an image without a display may not be
   *  drawn yet
   */
  gimp_pickable_flush (pickable);

  pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, width, height);

  if (pixbuf)
    gegl_buffer_get (gimp_pickable_get_buffer (pickable),
                     GEGL_RECTANGLE (0, 0, width, height), scale,
                     babl_format ("R'G'B'A u8"),
                     gdk_pixbuf_get_pixels (pixbuf),
                     gdk_pixbuf_get_rowstride (pixbuf), GEGL_ABYSS_CLAMP);

  if (! pixbuf)
    {
      g_set_error_literal (error, GIMP_ERROR, GIMP_FAILED,
                           _("The preview could not be made."));
      return FALSE;
    }

  path    = g_strconcat (g_file_peek_path (file), ".png", NULL);
  success = gdk_pixbuf_save (pixbuf, path, "png", error, NULL);

  g_free (path);
  g_object_unref (pixbuf);

  return success;
}

static void
delete_template (GFile *file)
{
  gchar *preview = g_strconcat (g_file_peek_path (file), ".png", NULL);

  g_file_delete (file, NULL, NULL);
  g_unlink (preview);
  g_free (preview);
}


/*  public functions  */

GtkWidget *
template_gallery_dialog_new (GimpContext *context)
{
  TemplateGallery *gallery;
  GtkWidget       *dialog;
  GtkWidget       *main_vbox;
  GtkWidget       *hbox;
  GtkWidget       *scrolled;
  GtkWidget       *label;
  GtkWidget       *button;
  GtkWidget       *popover;
  GtkWidget       *vbox;
  gint             i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  gallery = g_slice_new0 (TemplateGallery);

  gallery->context = g_object_ref (context);
  gallery->dialog  = dialog =
    gimp_dialog_new (_("New from Template"), "gimp-template-gallery",
                     NULL, 0,
                     gimp_standard_help_func, GIMP_HELP_FILE_NEW,

                     _("_Delete"), RESPONSE_DELETE,
                     _("_Cancel"), GTK_RESPONSE_CANCEL,
                     _("_Open"),   GTK_RESPONSE_OK,

                     NULL);

  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
  gimp_dialog_set_alternative_button_order (GTK_DIALOG (dialog),
                                            RESPONSE_DELETE,
                                            GTK_RESPONSE_OK,
                                            GTK_RESPONSE_CANCEL,
                                            -1);
  gtk_window_set_default_size (GTK_WINDOW (dialog), 820, 620);

  g_object_set_data_full (G_OBJECT (dialog), "gimp-template-gallery", gallery,
                          (GDestroyNotify) template_gallery_free);

  g_signal_connect (dialog, "response",
                    G_CALLBACK (template_gallery_response),
                    gallery);

  main_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width (GTK_CONTAINER (main_vbox), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                      main_vbox, TRUE, TRUE, 0);

  gallery->search = gtk_search_entry_new ();
  gtk_entry_set_placeholder_text (GTK_ENTRY (gallery->search),
                                  _("Search, for example: birthday, poster, menu"));
  gtk_box_pack_start (GTK_BOX (main_vbox), gallery->search, FALSE, FALSE, 0);
  g_signal_connect_swapped (gallery->search, "search-changed",
                            G_CALLBACK (template_gallery_filter),
                            gallery);
  g_signal_connect (gallery->search, "stop-search",
                    G_CALLBACK (template_gallery_stop_search),
                    gallery);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_box_pack_start (GTK_BOX (main_vbox), hbox, TRUE, TRUE, 0);

  /*  the categories  */
  gallery->list = gtk_list_box_new ();
  gtk_widget_set_size_request (gallery->list, 150, -1);
  gtk_box_pack_start (GTK_BOX (hbox), gallery->list, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (purposes); i++)
    {
      label = gtk_label_new (gettext (purposes[i]));
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      g_object_set (label,
                    "margin-start",  12,
                    "margin-end",    12,
                    "margin-top",    8,
                    "margin-bottom", 8,
                    NULL);
      gtk_container_add (GTK_CONTAINER (gallery->list), label);
    }

  /*  the previews  */
  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolled),
                                       GTK_SHADOW_IN);
  gtk_box_pack_start (GTK_BOX (hbox), scrolled, TRUE, TRUE, 0);

  gallery->flow = gtk_flow_box_new ();
  gtk_flow_box_set_activate_on_single_click (GTK_FLOW_BOX (gallery->flow),
                                             FALSE);
  gtk_flow_box_set_homogeneous (GTK_FLOW_BOX (gallery->flow), TRUE);
  gtk_flow_box_set_min_children_per_line (GTK_FLOW_BOX (gallery->flow), 2);
  gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (gallery->flow), 8);
  gtk_widget_set_valign (gallery->flow, GTK_ALIGN_START);
  gtk_container_set_border_width (GTK_CONTAINER (gallery->flow), 6);
  gtk_flow_box_set_filter_func (GTK_FLOW_BOX (gallery->flow),
                                template_gallery_is_visible, gallery, NULL);
  gtk_container_add (GTK_CONTAINER (scrolled), gallery->flow);

  g_signal_connect (gallery->flow, "selected-children-changed",
                    G_CALLBACK (template_gallery_selected),
                    gallery);
  g_signal_connect (gallery->flow, "child-activated",
                    G_CALLBACK (template_gallery_activated),
                    gallery);

  /*  other sources  */
  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (main_vbox), hbox, FALSE, FALSE, 0);

  button = gtk_button_new_with_mnemonic (_("_Add a PSD or XCF File..."));
  gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (template_gallery_add_clicked),
                    gallery);

  button = gtk_menu_button_new ();
  gtk_button_set_label (GTK_BUTTON (button), _("_Find More Online"));
  gtk_button_set_use_underline (GTK_BUTTON (button), TRUE);
  gtk_menu_button_set_direction (GTK_MENU_BUTTON (button), GTK_ARROW_UP);
  gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);

  popover = gtk_popover_new (button);
  gtk_menu_button_set_popover (GTK_MENU_BUTTON (button), popover);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);
  gtk_container_add (GTK_CONTAINER (popover), vbox);

  label = gtk_label_new (_("Download a PSD file there, then add it here. Each "
                           "website has its own license, so check what it "
                           "allows."));
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 36);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_widget_set_margin_bottom (label, 6);
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (websites); i++)
    gtk_box_pack_start (GTK_BOX (vbox),
                        gtk_link_button_new_with_label (websites[i].uri,
                                                        websites[i].name),
                        FALSE, FALSE, 0);

  gtk_widget_show_all (vbox);

  label = gtk_label_new (_("Click a photo area with the Frame tool to put "
                           "your own picture in it."));
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_xalign (GTK_LABEL (label), 1.0);
  gimp_label_set_attributes (GTK_LABEL (label),
                             PANGO_ATTR_STYLE, PANGO_STYLE_ITALIC,
                             -1);
  gtk_box_pack_end (GTK_BOX (hbox), label, TRUE, TRUE, 0);

  gtk_widget_show_all (main_vbox);

  template_gallery_reload (gallery);

  gtk_list_box_select_row (GTK_LIST_BOX (gallery->list),
                           gtk_list_box_get_row_at_index (GTK_LIST_BOX (gallery->list), 0));
  g_signal_connect_swapped (gallery->list, "row-selected",
                            G_CALLBACK (template_gallery_filter),
                            gallery);

  template_gallery_selected (GTK_FLOW_BOX (gallery->flow), gallery);

  return dialog;
}

gboolean
template_gallery_save_image (GimpImage     *image,
                             GimpContext   *context,
                             GimpProgress  *progress,
                             const gchar   *name,
                             GError       **error)
{
  GimpPlugInProcedure *proc;
  GFile               *file;
  gboolean             success = FALSE;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), FALSE);
  g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

  file = get_free_file (name, ".xcf", error);

  if (! file)
    return FALSE;

  proc = gimp_plug_in_manager_file_procedure_find (image->gimp->plug_in_manager,
                                                   GIMP_FILE_PROCEDURE_GROUP_SAVE,
                                                   file, error);

  /*  the image keeps its own file and its unsaved changes  */
  if (proc)
    success = (file_save (image->gimp, image, progress, file, proc,
                          GIMP_RUN_NONINTERACTIVE,
                          FALSE, FALSE, FALSE,
                          error) == GIMP_PDB_SUCCESS &&
               save_preview (image, file, error));

  if (! success)
    delete_template (file);

  g_object_unref (file);

  return success;
}


/*  private functions  */

static void
template_gallery_free (TemplateGallery *gallery)
{
  g_object_unref (gallery->context);

  g_slice_free (TemplateGallery, gallery);
}

static void
template_gallery_add (TemplateGallery *gallery,
                      GFile           *file,
                      GFile           *preview,
                      const Design    *design)
{
  GtkWidget *vbox;
  GtkWidget *image;
  GtkWidget *label;
  GtkWidget *child;
  GdkPixbuf *pixbuf;
  gchar     *basename = g_file_get_basename (file);
  gchar     *name;
  gchar     *text;
  gint       scale    = gtk_widget_get_scale_factor (gallery->dialog);

  name = design ? g_strdup (gettext (design->name)) : get_readable_name (basename);
  g_free (basename);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 6);

  pixbuf = gdk_pixbuf_new_from_file_at_size (g_file_peek_path (preview),
                                             PREVIEW_WIDTH  * scale,
                                             PREVIEW_HEIGHT * scale, NULL);
  if (pixbuf)
    {
      cairo_surface_t *surface;

      surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);
      image   = gtk_image_new_from_surface (surface);

      cairo_surface_destroy (surface);
      g_object_unref (pixbuf);
    }
  else
    {
      image = gtk_image_new_from_icon_name (GIMP_ICON_IMAGE,
                                            GTK_ICON_SIZE_DIALOG);
    }

  gtk_widget_set_size_request (image, PREVIEW_WIDTH, PREVIEW_HEIGHT);
  gtk_box_pack_start (GTK_BOX (vbox), image, FALSE, FALSE, 0);

  label = gtk_label_new (name);
  gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 18);
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  if (design)
    {
      label = gtk_label_new (gettext (design->format));
      gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                   "dim-label");
      gimp_label_set_attributes (GTK_LABEL (label),
                                 PANGO_ATTR_SCALE, PANGO_SCALE_SMALL,
                                 -1);
      gtk_widget_set_margin_top (label, -4);
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
    }

  gtk_container_add (GTK_CONTAINER (gallery->flow), vbox);
  child = gtk_widget_get_parent (vbox);

  g_object_set_data_full (G_OBJECT (child), "file", g_object_ref (file),
                          g_object_unref);
  g_object_set_data (G_OBJECT (child), "purpose",
                     GINT_TO_POINTER (design ? design->purpose : PURPOSE_OWN));

  /*  what the search looks at  */
  if (design)
    text = g_strjoin (" ", name, gettext (design->format),
                      gettext (purposes[design->purpose]), NULL);
  else
    text = g_strdup (name);

  g_object_set_data_full (G_OBJECT (child), "name",
                          g_utf8_casefold (text, -1), g_free);
  g_free (text);

  gtk_widget_show_all (child);

  g_free (name);
}

static gint
compare_names (gconstpointer a,
               gconstpointer b)
{
  return g_utf8_collate (*(const gchar **) a, *(const gchar **) b);
}

static void
template_gallery_add_own (TemplateGallery *gallery)
{
  GFile     *dir     = get_user_dir ();
  GDir      *entries = g_dir_open (g_file_peek_path (dir), 0, NULL);
  GPtrArray *names;
  gint       i;

  if (! entries)
    {
      g_object_unref (dir);
      return;
    }

  names = g_ptr_array_new_with_free_func (g_free);

  while (TRUE)
    {
      const gchar *name = g_dir_read_name (entries);

      if (! name)
        break;

      if (name[0] != '.' && ! g_str_has_suffix (name, ".png"))
        g_ptr_array_add (names, g_strdup (name));
    }

  g_dir_close (entries);
  g_ptr_array_sort (names, compare_names);

  for (i = 0; i < names->len; i++)
    {
      const gchar *name = g_ptr_array_index (names, i);
      GFile       *file = g_file_get_child (dir, name);
      GFile       *preview;
      gchar       *preview_name = g_strconcat (name, ".png", NULL);

      preview = g_file_get_child (dir, preview_name);
      g_free (preview_name);

      if (g_file_query_file_type (file, G_FILE_QUERY_INFO_NONE,
                                  NULL) == G_FILE_TYPE_REGULAR)
        template_gallery_add (gallery, file, preview, NULL);

      g_object_unref (preview);
      g_object_unref (file);
    }

  g_ptr_array_unref (names);
  g_object_unref (dir);
}

static void
template_gallery_reload (TemplateGallery *gallery)
{
  gint i;

  gtk_container_foreach (GTK_CONTAINER (gallery->flow),
                         (GtkCallback) gtk_widget_destroy, NULL);

  /*  the own ones first: who made them wants to find them again  */
  template_gallery_add_own (gallery);

  for (i = 0; i < G_N_ELEMENTS (designs); i++)
    {
      gchar *path    = g_strconcat (TEMPLATES_DIR "/", designs[i].path, ".xcf", NULL);
      GFile *file    = gimp_data_directory_file (path, NULL);
      GFile *preview;

      g_free (path);
      path    = g_strconcat (TEMPLATES_DIR "/", designs[i].path, ".png", NULL);
      preview = gimp_data_directory_file (path, NULL);
      g_free (path);

      if (g_file_query_exists (file, NULL))
        template_gallery_add (gallery, file, preview, &designs[i]);

      g_object_unref (preview);
      g_object_unref (file);
    }

  gtk_flow_box_invalidate_filter (GTK_FLOW_BOX (gallery->flow));
}

static void
template_gallery_filter (TemplateGallery *gallery)
{
  gtk_flow_box_unselect_all (GTK_FLOW_BOX (gallery->flow));
  gtk_flow_box_invalidate_filter (GTK_FLOW_BOX (gallery->flow));
}

static gboolean
template_gallery_is_visible (GtkFlowBoxChild *child,
                             gpointer         data)
{
  TemplateGallery *gallery = data;
  GtkListBoxRow   *row     = gtk_list_box_get_selected_row (GTK_LIST_BOX (gallery->list));
  Purpose          purpose = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (child), "purpose"));
  const gchar     *name    = g_object_get_data (G_OBJECT (child), "name");
  Purpose          wanted  = PURPOSE_ALL;
  gchar           *text;
  gboolean         visible;

  /*  it is just being added  */
  if (! name)
    return FALSE;

  if (row)
    wanted = gtk_list_box_row_get_index (row);

  if (wanted != PURPOSE_ALL && wanted != purpose)
    return FALSE;

  text = g_utf8_casefold (gtk_entry_get_text (GTK_ENTRY (gallery->search)), -1);
  g_strstrip (text);
  visible = (strstr (name, text) != NULL);
  g_free (text);

  return visible;
}

/*  Returns the selected template, or NULL  */
static GtkFlowBoxChild *
template_gallery_get_selected (TemplateGallery *gallery)
{
  GList           *list  = gtk_flow_box_get_selected_children (GTK_FLOW_BOX (gallery->flow));
  GtkFlowBoxChild *child = list ? list->data : NULL;

  g_list_free (list);

  return child;
}

static void
template_gallery_selected (GtkFlowBox      *flow,
                           TemplateGallery *gallery)
{
  GtkFlowBoxChild *child = template_gallery_get_selected (gallery);

  gtk_dialog_set_response_sensitive (GTK_DIALOG (gallery->dialog),
                                     GTK_RESPONSE_OK, child != NULL);

  /*  only the own ones can be deleted  */
  gtk_widget_set_visible (gtk_dialog_get_widget_for_response (GTK_DIALOG (gallery->dialog),
                                                              RESPONSE_DELETE),
                          child &&
                          GPOINTER_TO_INT (g_object_get_data (G_OBJECT (child),
                                                              "purpose")) == PURPOSE_OWN);
}

/*  Escape clears the search first, and closes the dialog after that  */
static void
template_gallery_stop_search (GtkSearchEntry  *search,
                              TemplateGallery *gallery)
{
  if (*gtk_entry_get_text (GTK_ENTRY (search)))
    gtk_entry_set_text (GTK_ENTRY (search), "");
  else
    gtk_dialog_response (GTK_DIALOG (gallery->dialog), GTK_RESPONSE_CANCEL);
}

static void
template_gallery_activated (GtkFlowBox      *flow,
                            GtkFlowBoxChild *child,
                            TemplateGallery *gallery)
{
  gtk_flow_box_select_child (flow, child);
  gtk_dialog_response (GTK_DIALOG (gallery->dialog), GTK_RESPONSE_OK);
}

static void
template_gallery_show_error (TemplateGallery   *gallery,
                             GFile             *file,
                             GimpPDBStatusType  status,
                             GError            *error)
{
  if (status == GIMP_PDB_CANCEL)
    return;

  gimp_message (gallery->context->gimp, G_OBJECT (gallery->dialog),
                GIMP_MESSAGE_ERROR,
                _("Opening '%s' failed:\n\n%s"),
                gimp_file_get_utf8_name (file),
                error ? error->message : "");
}

static void
template_gallery_delete_response (GtkWidget       *confirm,
                                  gint             response,
                                  TemplateGallery *gallery)
{
  if (response == GTK_RESPONSE_OK)
    {
      delete_template (g_object_get_data (G_OBJECT (confirm), "file"));
      template_gallery_reload (gallery);
    }

  gtk_widget_destroy (confirm);
}

static void
template_gallery_response (GtkWidget       *dialog,
                           gint             response,
                           TemplateGallery *gallery)
{
  GtkFlowBoxChild   *child  = template_gallery_get_selected (gallery);
  GError            *error  = NULL;
  GimpPDBStatusType  status = GIMP_PDB_EXECUTION_ERROR;
  GimpImage         *image;
  GFile             *file;

  if (response != GTK_RESPONSE_OK && response != RESPONSE_DELETE)
    {
      gtk_widget_destroy (dialog);
      return;
    }

  if (! child)
    return;

  file = g_object_ref (g_object_get_data (G_OBJECT (child), "file"));

  if (response == RESPONSE_DELETE)
    {
      GtkWidget *confirm;
      gchar     *basename = g_file_get_basename (file);
      gchar     *name     = get_readable_name (basename);

      confirm = gtk_message_dialog_new (GTK_WINDOW (dialog),
                                        GTK_DIALOG_MODAL |
                                        GTK_DIALOG_DESTROY_WITH_PARENT,
                                        GTK_MESSAGE_QUESTION,
                                        GTK_BUTTONS_NONE,
                                        _("Delete the template '%s'?"),
                                        name);
      g_free (name);
      g_free (basename);

      gtk_dialog_add_buttons (GTK_DIALOG (confirm),
                              _("_Cancel"), GTK_RESPONSE_CANCEL,
                              _("_Delete"), GTK_RESPONSE_OK,
                              NULL);
      g_object_set_data_full (G_OBJECT (confirm), "file", file,
                              g_object_unref);
      g_signal_connect (confirm, "response",
                        G_CALLBACK (template_gallery_delete_response),
                        gallery);
      gtk_window_present (GTK_WINDOW (confirm));
      return;
    }

  /*  as a new image, so that saving never overwrites the template  */
  gtk_widget_set_sensitive (dialog, FALSE);

  image = file_open_with_display (gallery->context->gimp, gallery->context,
                                  NULL, file, TRUE,
                                  G_OBJECT (gimp_widget_get_monitor (dialog)),
                                  &status, &error);

  gtk_widget_set_sensitive (dialog, TRUE);

  if (image)
    gtk_widget_destroy (dialog);
  else
    template_gallery_show_error (gallery, file, status, error);

  g_clear_error (&error);
  g_object_unref (file);
}

/*  Copies the file and makes a preview. Opening it for that also shows whether
 *  it can be used at all.
 */
static void
template_gallery_import (TemplateGallery *gallery,
                         GFile           *source)
{
  Gimp              *gimp     = gallery->context->gimp;
  GError            *error    = NULL;
  GimpPDBStatusType  status   = GIMP_PDB_EXECUTION_ERROR;
  GimpImage         *image;
  GFile             *file;
  gchar             *basename = g_file_get_basename (source);
  gchar             *name     = get_readable_name (basename);

  image = file_open_image (gimp, gallery->context, NULL, source,
                           0, 0, TRUE, FALSE, NULL,
                           GIMP_RUN_NONINTERACTIVE, NULL,
                           &status, NULL, &error);

  if (image)
    {
      file = get_free_file (name, basename + strlen (name), &error);

      if (file)
        {
          if (g_file_copy (source, file, G_FILE_COPY_NONE,
                           NULL, NULL, NULL, &error) &&
              save_preview (image, file, &error))
            {
              template_gallery_reload (gallery);
              gtk_entry_set_text (GTK_ENTRY (gallery->search), "");
              gtk_list_box_select_row (GTK_LIST_BOX (gallery->list),
                                       gtk_list_box_get_row_at_index (GTK_LIST_BOX (gallery->list),
                                                                      PURPOSE_OWN));
            }
          else
            {
              delete_template (file);
            }

          g_object_unref (file);
        }

      if (error)
        gimp_message_literal (gimp, G_OBJECT (gallery->dialog),
                              GIMP_MESSAGE_ERROR, error->message);

      g_object_unref (image);
    }
  else
    {
      template_gallery_show_error (gallery, source, status, error);
    }

  g_clear_error (&error);
  g_free (name);
  g_free (basename);
}

static void
template_gallery_add_response (GtkWidget       *chooser,
                               gint             response,
                               TemplateGallery *gallery)
{
  GFile *file = NULL;

  if (response == GTK_RESPONSE_OK)
    file = gtk_file_chooser_get_file (GTK_FILE_CHOOSER (chooser));

  gtk_widget_destroy (chooser);

  if (file)
    {
      template_gallery_import (gallery, file);
      g_object_unref (file);
    }
}

static void
template_gallery_add_clicked (GtkWidget       *button,
                              TemplateGallery *gallery)
{
  GtkWidget     *chooser;
  GtkFileFilter *filter;

  chooser = gtk_file_chooser_dialog_new (_("Add a Template"),
                                         GTK_WINDOW (gallery->dialog),
                                         GTK_FILE_CHOOSER_ACTION_OPEN,

                                         _("_Cancel"), GTK_RESPONSE_CANCEL,
                                         _("_Add"),    GTK_RESPONSE_OK,

                                         NULL);
  gtk_dialog_set_default_response (GTK_DIALOG (chooser), GTK_RESPONSE_OK);
  gtk_window_set_modal (GTK_WINDOW (chooser), TRUE);
  gtk_window_set_destroy_with_parent (GTK_WINDOW (chooser), TRUE);

  filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (filter, _("Templates (PSD, XCF)"));
  gtk_file_filter_add_pattern (filter, "*.[pP][sS][dD]");
  gtk_file_filter_add_pattern (filter, "*.[pP][sS][bB]");
  gtk_file_filter_add_pattern (filter, "*.[xX][cC][fF]");
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (chooser), filter);

  g_signal_connect (chooser, "response",
                    G_CALLBACK (template_gallery_add_response),
                    gallery);

  gtk_window_present (GTK_WINDOW (chooser));
}
