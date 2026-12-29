/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995-1997 Spencer Kimball and Peter Mattis
 *
 * gimppropgui-hue-saturation.c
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

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "propgui-types.h"

#include "operations/gimphuesaturationconfig.h"
#include "operations/gimpoperationhuesaturation.h"

#include "core/gimpcontext.h"

#include "widgets/gimppropwidgets.h"

#include "gimppropgui.h"
#include "gimppropgui-hue-saturation.h"

#include "gimp-intl.h"


#define COLOR_WIDTH  40
#define COLOR_HEIGHT 20


static void
hue_saturation_config_notify (GObject          *object,
                              const GParamSpec *pspec,
                              GtkWidget        *color_area)
{
  GimpHueSaturationConfig *config = GIMP_HUE_SATURATION_CONFIG (object);
  GeglColor               *color;
  GimpHueRange             range;

  static const gchar      *default_colors[7] =
  {
    "black",   /* (0, 0, 0) */
    "red",     /* (1, 0, 0) */
    "yellow",  /* (1, 1, 0) */
    "lime",    /* (0, 1, 0) */
    "aqua",    /* (0, 1, 1) */
    "blue",    /* (0, 0, 1) */
    "fuchsia", /* (1, 0, 1) */
  };

  range = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (color_area), "hue-range"));
  color = gegl_color_new (default_colors[range]);

  gimp_operation_hue_saturation_map (config, color, range);
  gimp_color_area_set_color (GIMP_COLOR_AREA (color_area), color);

  g_object_unref (color);
}

static void
hue_saturation_swatch_clicked (GtkWidget *button,
                               GObject   *config)
{
  g_object_set (config,
                "range",
                GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                    "hue-range")),
                NULL);
}

/*  all colors together have no border to others  */
static void
hue_saturation_range_notify (GObject          *object,
                             const GParamSpec *pspec,
                             GtkWidget        *overlap)
{
  gtk_widget_set_sensitive (overlap,
                            GIMP_HUE_SATURATION_CONFIG (object)->range !=
                            GIMP_HUE_RANGE_ALL);
}

GtkWidget *
_gimp_prop_gui_new_hue_saturation (GObject                  *config,
                                   GParamSpec              **param_specs,
                                   guint                     n_param_specs,
                                   GeglRectangle            *area,
                                   GimpContext              *context,
                                   GimpCreatePickerFunc      create_picker_func,
                                   GimpCreateControllerFunc  create_controller_func,
                                   gpointer                  creator)
{
  GtkWidget *main_vbox;
  GtkWidget *hbox;
  GtkWidget *combo;
  GtkWidget *scale;
  GtkWidget *button;
  gint       i;

  /*  in the order of the rainbow  */
  static const struct
  {
    GimpHueRange  range;
    const gchar  *label;
  }
  ranges[] =
  {
    { GIMP_HUE_RANGE_ALL,     N_("Master")   },
    { GIMP_HUE_RANGE_RED,     N_("Reds")     },
    { GIMP_HUE_RANGE_YELLOW,  N_("Yellows")  },
    { GIMP_HUE_RANGE_GREEN,   N_("Greens")   },
    { GIMP_HUE_RANGE_CYAN,    N_("Cyans")    },
    { GIMP_HUE_RANGE_BLUE,    N_("Blues")    },
    { GIMP_HUE_RANGE_MAGENTA, N_("Magentas") }
  };
  GtkListStore *store;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (param_specs != NULL, NULL);
  g_return_val_if_fail (n_param_specs > 0, NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  main_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);

  store = GTK_LIST_STORE (g_object_new (GIMP_TYPE_INT_STORE, NULL));
  for (i = 0; i < G_N_ELEMENTS (ranges); i++)
    gtk_list_store_insert_with_values (store, NULL, -1,
                                       GIMP_INT_STORE_VALUE, ranges[i].range,
                                       GIMP_INT_STORE_LABEL, gettext (ranges[i].label),
                                       -1);

  combo = gimp_prop_int_combo_box_new (config, "range", GIMP_INT_STORE (store));
  g_object_unref (store);
  gtk_box_pack_start (GTK_BOX (main_vbox), combo, FALSE, FALSE, 0);
  gtk_widget_set_visible (combo, TRUE);

  /*  what becomes of each color, a click chooses it  */
  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_box_pack_start (GTK_BOX (main_vbox), hbox, FALSE, FALSE, 0);
  gtk_widget_set_visible (hbox, TRUE);

  for (i = 1; i < G_N_ELEMENTS (ranges); i++)
    {
      GtkWidget *color_area;
      GeglColor *color = gegl_color_new ("transparent");

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gimp_help_set_help_data (button, gettext (ranges[i].label), NULL);
      g_object_set_data (G_OBJECT (button), "hue-range",
                         GINT_TO_POINTER (ranges[i].range));
      gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
      gtk_widget_set_visible (button, TRUE);

      color_area = gimp_color_area_new (color, GIMP_COLOR_AREA_FLAT, 0);
      gtk_widget_set_size_request (color_area, COLOR_WIDTH, COLOR_HEIGHT);
      gtk_container_add (GTK_CONTAINER (button), color_area);
      gtk_widget_set_visible (color_area, TRUE);

      g_object_set_data (G_OBJECT (color_area), "hue-range",
                         GINT_TO_POINTER (ranges[i].range));
      g_signal_connect_object (config, "notify",
                               G_CALLBACK (hue_saturation_config_notify),
                               color_area, 0);
      hue_saturation_config_notify (config, NULL, color_area);

      g_signal_connect (button, "clicked",
                        G_CALLBACK (hue_saturation_swatch_clicked),
                        config);
      g_object_unref (color);
    }

  /*  Create the hue scale widget  */
  scale = gimp_prop_spin_scale_new (config, "hue",
                                    1.0 / 180.0, 15.0 / 180.0, 0);
  gimp_prop_widget_set_factor (scale, 180.0, 1.0, 15.0, 1);
  gimp_spin_scale_set_label (GIMP_SPIN_SCALE (scale), _("_Hue"));
  gtk_box_pack_start (GTK_BOX (main_vbox), scale, FALSE, FALSE, 0);

  /*  Create the saturation scale widget  */
  scale = gimp_prop_spin_scale_new (config, "saturation", 0.01, 0.1, 0);
  gimp_prop_widget_set_factor (scale, 100.0, 1.0, 10.0, 1);
  gimp_spin_scale_set_label (GIMP_SPIN_SCALE (scale), _("_Saturation"));
  gtk_box_pack_start (GTK_BOX (main_vbox), scale, FALSE, FALSE, 0);

  /*  Create the lightness scale widget  */
  scale = gimp_prop_spin_scale_new (config, "lightness", 0.01, 0.1, 0);
  gimp_prop_widget_set_factor (scale, 100.0, 1.0, 10.0, 1);
  gimp_spin_scale_set_label (GIMP_SPIN_SCALE (scale), _("_Lightness"));
  gtk_box_pack_start (GTK_BOX (main_vbox), scale, FALSE, FALSE, 0);

  /*  how softly one color goes over into the next  */
  scale = gimp_prop_spin_scale_new (config, "overlap", 0.01, 0.1, 0);
  gimp_prop_widget_set_factor (scale, 100.0, 1.0, 10.0, 1);
  gimp_spin_scale_set_label (GIMP_SPIN_SCALE (scale), _("_Overlap"));
  gtk_box_pack_start (GTK_BOX (main_vbox), scale, FALSE, FALSE, 0);

  g_signal_connect_object (config, "notify::range",
                           G_CALLBACK (hue_saturation_range_notify),
                           scale, 0);
  hue_saturation_range_notify (config, NULL, scale);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (main_vbox), hbox, FALSE, FALSE, 0);
  gtk_widget_set_visible (hbox, TRUE);

  button = gtk_button_new_with_mnemonic (_("R_eset Color"));
  gtk_box_pack_end (GTK_BOX (hbox), button, FALSE, FALSE, 0);
  gtk_widget_set_visible (button, TRUE);

  g_signal_connect_swapped (button, "clicked",
                            G_CALLBACK (gimp_hue_saturation_config_reset_range),
                            config);

  return main_vbox;
}
