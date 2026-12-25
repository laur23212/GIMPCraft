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

/* gimppropgui-color-lookup.c — The options of Color Lookup.
 *
 * exports: _gimp_prop_gui_new_color_lookup()
 * used_by: app/propgui/gimppropgui.c → gui_new_funcs
 * related: app/operations/gimpoperationcolorlookup.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "propgui-types.h"

#include "operations/gimpcolorlookup.h"

#include "core/gimpcontext.h"

#include "widgets/gimppropwidgets.h"

#include "gimppropgui.h"
#include "gimppropgui-color-lookup.h"

#include "gimp-intl.h"


#define MAX_FILE_SIZE (64 * 1024 * 1024)


static void
color_lookup_update_label (GObject    *config,
                           GParamSpec *pspec,
                           GtkWidget  *label)
{
  gchar *name = NULL;

  g_object_get (config, "name", &name, NULL);

  gtk_label_set_text (GTK_LABEL (label),
                      name && *name ? name :
                      _("Any .cube file works, for example from film looks or "
                        "from a video editor. It is saved with the image."));
  g_free (name);
}

static void
color_lookup_file_set (GtkFileChooserButton *button,
                       GObject              *config)
{
  GtkWidget       *label  = g_object_get_data (G_OBJECT (button), "label");
  GFile           *file   = gtk_file_chooser_get_file (GTK_FILE_CHOOSER (button));
  GimpColorLookup *lookup = NULL;
  GFileInfo       *info;
  gchar           *text   = NULL;
  gsize            length = 0;
  GError          *error  = NULL;

  if (! file)
    return;

  info = g_file_query_info (file, G_FILE_ATTRIBUTE_STANDARD_SIZE,
                            G_FILE_QUERY_INFO_NONE, NULL, &error);

  if (info && g_file_info_get_size (info) <= MAX_FILE_SIZE)
    g_file_load_contents (file, NULL, &text, &length, NULL, &error);
  else if (info)
    g_set_error_literal (&error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                         _("This is not a complete .cube file"));
  g_clear_object (&info);

  /*  a text in another encoding could not be saved with the image  */
  if (text && ! g_utf8_validate (text, length, NULL))
    {
      gchar *valid = g_utf8_make_valid (text, length);

      g_free (text);
      text = valid;
    }

  if (text)
    lookup = gimp_color_lookup_parse (text, &error);

  if (lookup)
    {
      gchar *name = gimp_file_get_utf8_name (file) ?
                    g_path_get_basename (gimp_file_get_utf8_name (file)) : NULL;

      g_object_set (config,
                    "table", text,
                    "name",  name,
                    NULL);
      g_free (name);
      gimp_color_lookup_free (lookup);
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), error->message);
    }

  g_clear_error (&error);
  g_free (text);
  g_object_unref (file);
}

GtkWidget *
_gimp_prop_gui_new_color_lookup (GObject                  *config,
                                GParamSpec              **param_specs,
                                guint                     n_param_specs,
                                GeglRectangle            *area,
                                GimpContext              *context,
                                GimpCreatePickerFunc      create_picker_func,
                                GimpCreateControllerFunc  create_controller_func,
                                gpointer                  creator)
{
  GtkWidget     *vbox;
  GtkWidget     *button;
  GtkWidget     *label;
  GtkFileFilter *filter;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

  button = gtk_file_chooser_button_new (_("Choose a .cube file"),
                                        GTK_FILE_CHOOSER_ACTION_OPEN);
  filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (filter, _("Color grades (*.cube)"));
  gtk_file_filter_add_pattern (filter, "*.cube");
  gtk_file_filter_add_pattern (filter, "*.CUBE");
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (button), filter);
  gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);

  label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 40);
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
  g_object_set_data (G_OBJECT (button), "label", label);

  g_signal_connect_object (button, "file-set",
                           G_CALLBACK (color_lookup_file_set),
                           config, 0);
  g_signal_connect_object (config, "notify::name",
                           G_CALLBACK (color_lookup_update_label),
                           label, 0);
  color_lookup_update_label (config, NULL, label);

  gtk_widget_show_all (vbox);

  return vbox;
}
