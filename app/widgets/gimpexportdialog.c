/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpexportdialog.c
 * Copyright (C) 2015 Jehan <jehan@girinstud.io>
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
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "widgets-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimp-utils.h"
#include "core/gimpimage.h"

#include "config/gimpcoreconfig.h"

#include "file/gimp-file.h"

#include "gimpdesignname.h"
#include "gimpexportdialog.h"
#include "gimphelp-ids.h"

#include "gimp-intl.h"


G_DEFINE_TYPE (GimpExportDialog, gimp_export_dialog,
               GIMP_TYPE_FILE_DIALOG)

#define parent_class gimp_export_dialog_parent_class


static void
gimp_export_dialog_class_init (GimpExportDialogClass *klass)
{
}

static void
gimp_export_dialog_init (GimpExportDialog *dialog)
{
}


/*  public functions  */

GtkWidget *
gimp_export_dialog_new (Gimp *gimp)
{
  gboolean easy;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  /*  the words of the button which opens it  */
  easy = GIMP_GUI_CONFIG (gimp->config)->easy_layout;

  return g_object_new (GIMP_TYPE_EXPORT_DIALOG,
                       "gimp",                  gimp,
                       "title",                 easy ? _("Save as Photo") :
                                                _("Export Image"),
                       "role",                  "gimp-file-export",
                       "help-id",               GIMP_HELP_FILE_EXPORT_AS,
                       "ok-button-label",       easy ? _("_Save") : _("_Export"),

                       "automatic-label",       _("By Extension"),
                       "automatic-help-id",     GIMP_HELP_FILE_SAVE_BY_EXTENSION,

                       "action",                GTK_FILE_CHOOSER_ACTION_SAVE,
                       "file-procs",            GIMP_FILE_PROCEDURE_GROUP_EXPORT,
                       "file-procs-all-images", GIMP_FILE_PROCEDURE_GROUP_SAVE,
                       "file-filter-label",     _("All export images"),
                       NULL);
}

static gboolean
gimp_export_dialog_is_easy (GimpExportDialog *dialog)
{
  GimpGuiConfig *config = GIMP_GUI_CONFIG (GIMP_FILE_DIALOG (dialog)->gimp->config);

  return config->single_window_mode && config->easy_layout;
}

static void
gimp_export_dialog_type_clicked (GtkWidget        *button,
                                 GimpExportDialog *dialog)
{
  GtkFileChooser *chooser   = GTK_FILE_CHOOSER (dialog);
  const gchar    *extension = g_object_get_data (G_OBJECT (button), "extension");
  gchar          *name;
  gchar          *dot;

  if (! gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (button)))
    {
      gtk_style_context_remove_class (gtk_widget_get_style_context (button),
                                      "suggested-action");
      return;
    }

  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "suggested-action");
  gimp_file_dialog_set_file_proc (GIMP_FILE_DIALOG (dialog), NULL);

  name = gtk_file_chooser_get_current_name (chooser);
  dot  = name ? strrchr (name, '.') : NULL;

  if (! dot || g_ascii_strcasecmp (dot + 1, extension))
    {
      gchar *stem = dot ? g_strndup (name, dot - name) : g_strdup (name ? name : "");
      gchar *full = g_strconcat (stem, ".", extension, NULL);

      gtk_file_chooser_set_current_name (chooser, full);
      g_free (full);
      g_free (stem);
    }

  g_free (name);
}

/*  Who does not know what an extension is can still get what a printer needs  */
static void
gimp_export_dialog_show_types (GimpExportDialog *dialog,
                               const gchar      *basename)
{
  static const struct { const gchar *extension, *label, *tip; } types[] =
  {
    { "jpg", N_("JPG, to share"),    N_("Small files that open everywhere") },
    { "png", N_("PNG, sharp"),       N_("For drawings, words and what is transparent") },
    { "pdf", N_("PDF, for printing"), N_("What a print shop asks for, words stay sharp at every size") }
  };
  const gchar *dot = strrchr (basename, '.');
  GList       *buttons;
  GList       *list;
  gint         i;

  if (! dialog->types)
    {
      GtkWidget *group = NULL;

      dialog->types = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
      gtk_style_context_add_class (gtk_widget_get_style_context (dialog->types),
                                   "linked");

      /*  nobody sees this one, it is chosen when it is another type  */
      group = gtk_radio_button_new (NULL);
      gtk_widget_set_no_show_all (group, TRUE);
      gtk_box_pack_start (GTK_BOX (dialog->types), group, FALSE, FALSE, 0);

      for (i = 0; i < G_N_ELEMENTS (types); i++)
        {
          GtkWidget *button;

          button = gtk_radio_button_new_with_label_from_widget (GTK_RADIO_BUTTON (group),
                                                                _(types[i].label));
          gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (button), FALSE);
          gtk_widget_set_tooltip_text (button, _(types[i].tip));
          g_object_set_data (G_OBJECT (button), "extension",
                             (gpointer) types[i].extension);
          gtk_box_pack_start (GTK_BOX (dialog->types), button, FALSE, FALSE, 0);
          g_signal_connect_object (button, "toggled",
                                   G_CALLBACK (gimp_export_dialog_type_clicked),
                                   dialog, 0);
        }

      gimp_file_dialog_add_extra_widget (GIMP_FILE_DIALOG (dialog),
                                         dialog->types, FALSE, FALSE, 0);
      gtk_widget_show_all (dialog->types);
    }

  buttons = gtk_container_get_children (GTK_CONTAINER (dialog->types));
  gtk_toggle_button_set_active (buttons->data, TRUE);

  for (list = buttons->next; list; list = g_list_next (list))
    if (dot && ! g_ascii_strcasecmp (dot + 1, g_object_get_data (list->data, "extension")))
      gtk_toggle_button_set_active (list->data, TRUE);

  g_list_free (buttons);
}

void
gimp_export_dialog_set_image (GimpExportDialog *dialog,
                              GimpImage        *image,
                              GimpObject       *display)
{
  GimpFileDialog *file_dialog;
  GFile          *dir_file  = NULL;
  GFile          *name_file = NULL;
  GFile          *ext_file  = NULL;
  GFile          *pictures  = NULL;
  GFile          *jpg       = NULL;
  gchar          *basename;

  g_return_if_fail (GIMP_IS_EXPORT_DIALOG (dialog));
  g_return_if_fail (GIMP_IS_IMAGE (image));

  file_dialog = GIMP_FILE_DIALOG (dialog);

  file_dialog->image = image;
  dialog->display    = display;

  gimp_file_dialog_set_file_proc (file_dialog, NULL);

  /* Priority of default paths for Export:
   *
   *   1. Last Export path
   *   2. Path of import source
   *   3. Path of XCF source
   *   4. Last path of any save to XCF
   *   5. Last Export path of any document
   *   6. The default path, or the folder for pictures
   */

  dir_file = gimp_image_get_exported_file (image);

  if (! dir_file)
    dir_file = g_object_get_data (G_OBJECT (image),
                                  "gimp-image-source-file");

  if (! dir_file)
    dir_file = gimp_image_get_imported_file (image);

  if (! dir_file)
    dir_file = gimp_image_get_file (image);

  if (! dir_file)
    dir_file = g_object_get_data (G_OBJECT (file_dialog->gimp),
                                  GIMP_FILE_SAVE_LAST_FILE_KEY);

  if (! dir_file)
    dir_file = g_object_get_data (G_OBJECT (file_dialog->gimp),
                                  GIMP_FILE_EXPORT_LAST_FILE_KEY);

  /*  photos are looked for among the pictures  */
  if (! dir_file && ! file_dialog->gimp->default_folder &&
      g_get_user_special_dir (G_USER_DIRECTORY_PICTURES))
    dir_file = pictures =
      g_file_new_for_path (g_get_user_special_dir (G_USER_DIRECTORY_PICTURES));

  if (! dir_file)
    dir_file = gimp_file_dialog_get_default_folder (file_dialog);

  /* Priority of default basenames for Export:
   *
   *   1. Last Export name
   *   3. Save URI
   *   2. Source file name
   *   3. 'Untitled'
   */

  name_file = gimp_image_get_exported_file (image);

  if (! name_file)
    name_file = gimp_image_get_file (image);

  if (! name_file)
    name_file = gimp_image_get_imported_file (image);

  if (! name_file)
    name_file = gimp_design_get_name_file (image);


  /* Priority of default type/extension for Export:
   *
   *   1. Type of last Export
   *   2. Type of the image Import
   *   3. Type of latest Export of any document
   *   4. Default file type set in Preferences
   */

  ext_file = gimp_image_get_exported_file (image);

  if (! ext_file)
    ext_file = gimp_image_get_imported_file (image);

  /*  the photos of phones and cameras come in types that others cannot open  */
  if (ext_file && ! gimp_image_get_exported_file (image) &&
      gimp_export_dialog_is_easy (dialog))
    {
      gchar *name = g_ascii_strdown (gimp_file_get_utf8_name (ext_file), -1);

      if (! g_str_has_suffix (name, ".jpg")  &&
          ! g_str_has_suffix (name, ".jpeg") &&
          ! g_str_has_suffix (name, ".png")  &&
          ! g_str_has_suffix (name, ".webp"))
        ext_file = jpg = g_file_new_for_path ("photo.jpg");

      g_free (name);
    }

  if (! ext_file)
    ext_file = g_object_get_data (G_OBJECT (file_dialog->gimp),
                                  GIMP_FILE_EXPORT_LAST_FILE_KEY);

  if (ext_file)
    {
      g_object_ref (ext_file);
    }
  else
    {
      const gchar *extension;
      gchar       *uri;

      extension = image->gimp->config->export_file_type_extension;

      uri = g_strconcat ("file:///we/only/care/about/extension.",
                         extension, NULL);
      ext_file = g_file_new_for_uri (uri);
      g_free (uri);
    }

  if (ext_file)
    {
      GFile *tmp_file = gimp_file_with_new_extension (name_file, ext_file);

      basename = g_path_get_basename (gimp_file_get_utf8_name (tmp_file));
      g_object_unref (tmp_file);
      g_object_unref (ext_file);
    }
  else
    {
      basename = g_path_get_basename (gimp_file_get_utf8_name (name_file));
    }

  g_clear_object (&jpg);

  /*  who only clicks on "Save" must not lose the photo as it was  */
  if (gimp_export_dialog_is_easy (dialog) &&
      ! gimp_image_get_exported_file (image) &&
      gimp_image_get_imported_file (image))
    {
      gchar *original = g_path_get_basename (gimp_file_get_utf8_name (gimp_image_get_imported_file (image)));
      gchar *dot      = strrchr (basename, '.');

      if (dot && ! strcmp (original, basename))
        {
          gchar *stem = g_strndup (basename, dot - basename);
          /*  the name of the changed copy of a photo, like "beach edited.jpg"  */
          gchar *name = g_strdup_printf (_("%s edited"), stem);
          gchar *full = g_strconcat (name, dot, NULL);

          g_free (stem);
          g_free (name);
          g_free (basename);
          basename = full;
        }
      g_free (original);
    }

  if (g_file_query_file_type (dir_file, G_FILE_QUERY_INFO_NONE, NULL) ==
      G_FILE_TYPE_DIRECTORY)
    {
      gtk_file_chooser_set_current_folder_file (GTK_FILE_CHOOSER (dialog),
                                                dir_file, NULL);
    }
  else
    {
      GFile *parent_file = g_file_get_parent (dir_file);

      gtk_file_chooser_set_current_folder_file (GTK_FILE_CHOOSER (dialog),
                                                parent_file, NULL);
      g_object_unref (parent_file);
    }

  g_clear_object (&pictures);

  gtk_file_chooser_set_current_name (GTK_FILE_CHOOSER (dialog), basename);

  if (gimp_export_dialog_is_easy (dialog))
    gimp_export_dialog_show_types (dialog, basename);
  g_free (basename);
}
