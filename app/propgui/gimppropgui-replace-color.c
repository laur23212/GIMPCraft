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

/* gimppropgui-replace-color.c — The options of Replace Color.
 *
 * exports: _gimp_prop_gui_new_replace_color()
 * used_by: app/propgui/gimppropgui.c → gui_new_funcs
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "propgui-types.h"

#include "core/gimpcontext.h"

#include "widgets/gimppropwidgets.h"

#include "gimppropgui.h"
#include "gimppropgui-replace-color.h"

#include "gimp-intl.h"


static void
from_color_picked (GObject    *config,
                   gpointer    identifier,
                   gdouble     x,
                   gdouble     y,
                   const Babl *sample_format,
                   GeglColor  *picked_color)
{
  GeglColor *color;
  gdouble    rgba[4];

  gegl_color_get_pixel (picked_color, babl_format ("R'G'B'A double"), rgba);

  /*  there is no color where the layer is transparent  */
  if (rgba[3] <= 0.0)
    return;

  color = gegl_color_duplicate (picked_color);
  gimp_color_set_alpha (color, 1.0);

  g_object_set (config,
                "from-color", color,
                NULL);

  g_object_unref (color);
}

static GtkWidget *
color_row_new (GtkWidget   *vbox,
               GObject     *config,
               const gchar *property_name,
               const gchar *text)
{
  GtkWidget *hbox;
  GtkWidget *label;
  GtkWidget *button;

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);
  gtk_widget_set_visible (hbox, TRUE);

  label = gtk_label_new_with_mnemonic (text);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_pack_start (GTK_BOX (hbox), label, TRUE, TRUE, 0);
  gtk_widget_set_visible (label, TRUE);

  button = gimp_prop_color_button_new (config, property_name, NULL, FALSE,
                                       64, 24, GIMP_COLOR_AREA_SMALL_CHECKS);
  gimp_color_button_set_update (GIMP_COLOR_BUTTON (button), TRUE);
  gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);
  gtk_widget_set_visible (button, TRUE);

  gtk_label_set_mnemonic_widget (GTK_LABEL (label), button);

  return hbox;
}

GtkWidget *
_gimp_prop_gui_new_replace_color (GObject                  *config,
                                  GParamSpec              **param_specs,
                                  guint                     n_param_specs,
                                  GeglRectangle            *area,
                                  GimpContext              *context,
                                  GimpCreatePickerFunc      create_picker_func,
                                  GimpCreateControllerFunc  create_controller_func,
                                  gpointer                  creator)
{
  GtkWidget *vbox;
  GtkWidget *hint;
  GtkWidget *hbox;
  GtkWidget *scale;
  GeglColor *color;
  gdouble    rgba[4];
  gboolean   picked;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  g_object_get (config, "from-color", &color, NULL);
  gegl_color_get_pixel (color, babl_format ("R'G'B'A double"), rgba);
  g_object_unref (color);

  picked = (rgba[3] > 0.0);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

  hint = gtk_label_new (_("Click the color to replace in the image, "
                          "then choose the new one."));
  gtk_label_set_xalign (GTK_LABEL (hint), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (hint), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (hint), 40);
  gtk_box_pack_start (GTK_BOX (vbox), hint, FALSE, FALSE, 0);
  gtk_widget_set_visible (hint, TRUE);

  hbox = color_row_new (vbox, config, "from-color", _("Color to _replace:"));

  if (create_picker_func)
    {
      GtkWidget *button;

      button = create_picker_func (creator,
                                   "from-color",
                                   GIMP_ICON_COLOR_PICKER_GRAY,
                                   _("Pick the color to replace from the image"),
                                   /* pick_abyss = */ FALSE,
                                   (GimpPickerCallback) from_color_picked,
                                   config);

      /*  not from the preview, where it has the new color already  */
      g_object_set_data (G_OBJECT (button),
                         "picker-original", GINT_TO_POINTER (TRUE));

      gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);
      gtk_widget_set_visible (button, TRUE);

      /*  picking is the first thing to do  */
      if (! picked)
        gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), TRUE);
    }

  scale = gimp_prop_spin_scale_new (config, "fuzziness", 1.0, 10.0, 0);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
  gtk_widget_set_visible (scale, TRUE);

  color_row_new (vbox, config, "to-color", _("_New color:"));

  return vbox;
}
