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

/* gimppropgui-selective-color.c — The options of Selective Color.
 *
 * exports: _gimp_prop_gui_new_selective_color()
 * used_by: app/propgui/gimppropgui.c → gui_new_funcs
 * related: app/operations/gimpoperationselectivecolor.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "propgui-types.h"

#include "operations/gimpoperationselectivecolor.h"

#include "core/gimpcontext.h"

#include "widgets/gimppropwidgets.h"

#include "gimppropgui.h"
#include "gimppropgui-selective-color.h"

#include "gimp-intl.h"


GtkWidget *
_gimp_prop_gui_new_selective_color (GObject                  *config,
                                   GParamSpec              **param_specs,
                                   guint                     n_param_specs,
                                   GeglRectangle            *area,
                                   GimpContext              *context,
                                   GimpCreatePickerFunc      create_picker_func,
                                   GimpCreateControllerFunc  create_controller_func,
                                   gpointer                  creator)
{
  static const gchar *ranges[GIMP_SELECTIVE_N_RANGES] =
  {
    N_("Reds"), N_("Yellows"), N_("Greens"), N_("Cyans"), N_("Blues"),
    N_("Magentas"), N_("Whites"), N_("Neutrals"), N_("Blacks")
  };
  GtkWidget *main_vbox;
  GtkWidget *hbox;
  GtkWidget *label;
  GtkWidget *combo;
  GtkWidget *stack;
  GtkWidget *toggle;
  gint       range, ink;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  main_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (main_vbox), hbox, FALSE, FALSE, 0);

  label = gtk_label_new_with_mnemonic (_("_Colors:"));
  gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);

  combo = gtk_combo_box_text_new ();
  gtk_box_pack_start (GTK_BOX (hbox), combo, TRUE, TRUE, 0);
  gtk_label_set_mnemonic_widget (GTK_LABEL (label), combo);

  stack = gtk_stack_new ();
  gtk_box_pack_start (GTK_BOX (main_vbox), stack, FALSE, FALSE, 0);

  for (range = 0; range < GIMP_SELECTIVE_N_RANGES; range++)
    {
      GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
      gchar     *id   = g_strdup_printf ("%d", range);

      gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo), id,
                                 gettext (ranges[range]));
      gtk_stack_add_named (GTK_STACK (stack), vbox, id);
      g_free (id);

      for (ink = 0; ink < GIMP_SELECTIVE_N_INKS; ink++)
        {
          gchar     *name  = gimp_selective_color_get_property (range, ink);
          GtkWidget *scale = gimp_prop_spin_scale_new (config, name, 1.0, 10.0, 0);

          gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
          g_free (name);
        }
    }

  toggle = gimp_prop_check_button_new (config, "relative", NULL);
  gtk_box_pack_start (GTK_BOX (main_vbox), toggle, FALSE, FALSE, 0);

  gtk_widget_show_all (main_vbox);

  g_object_bind_property (combo, "active-id",
                          stack, "visible-child-name",
                          G_BINDING_DEFAULT);
  gtk_combo_box_set_active (GTK_COMBO_BOX (combo), 0);

  return main_vbox;
}
