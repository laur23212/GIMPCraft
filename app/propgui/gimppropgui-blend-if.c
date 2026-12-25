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

/* gimppropgui-blend-if.c — The options of Blend If.
 *
 * exports: _gimp_prop_gui_new_blend_if()
 * used_by: app/propgui/gimppropgui.c → gui_new_funcs
 * related: app/operations/gimpoperationblendif.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "propgui-types.h"

#include "core/gimpcontext.h"

#include "widgets/gimppropwidgets.h"

#include "gimppropgui.h"
#include "gimppropgui-blend-if.h"

#include "gimp-intl.h"


GtkWidget *
_gimp_prop_gui_new_blend_if (GObject                  *config,
                            GParamSpec              **param_specs,
                            guint                     n_param_specs,
                            GeglRectangle            *area,
                            GimpContext              *context,
                            GimpCreatePickerFunc      create_picker_func,
                            GimpCreateControllerFunc  create_controller_func,
                            gpointer                  creator)
{
  static const struct
  {
    const gchar *title;
    const gchar *names[2];
  }
  groups[] =
  {
    { N_("Hide what is dark"),  { "dark-from",  "dark-to"  } },
    { N_("Hide what is light"), { "light-from", "light-to" } }
  };
  GtkWidget *main_vbox;
  gint       i, j;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  main_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

  for (i = 0; i < G_N_ELEMENTS (groups); i++)
    {
      GtkWidget *frame = gimp_frame_new (gettext (groups[i].title));
      GtkWidget *vbox  = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);

      gtk_box_pack_start (GTK_BOX (main_vbox), frame, FALSE, FALSE, 0);
      gtk_container_add (GTK_CONTAINER (frame), vbox);

      for (j = 0; j < 2; j++)
        gtk_box_pack_start (GTK_BOX (vbox),
                            gimp_prop_spin_scale_new (config, groups[i].names[j],
                                                      1.0, 10.0, 0),
                            FALSE, FALSE, 0);
    }

  gtk_widget_show_all (main_vbox);

  return main_vbox;
}
