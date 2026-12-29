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

/* gimppropgui-layer-style.c — The effects of a layer, one page for each.
 *
 * exports: _gimp_prop_gui_new_layer_style()
 * used_by: app/propgui/gimppropgui.c → gui_new_funcs
 * related: the operation gegl:styles
 */

#include "config.h"

#include <gegl.h>
#include <gegl-paramspecs.h>
#include <gtk/gtk.h>

#include "libgimpcolor/gimpcolor.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "propgui-types.h"

#include "core/gimpcontext.h"

#include "widgets/gimpcolorpanel.h"
#include "widgets/gimppropwidgets.h"

#include "gimppropgui.h"
#include "gimppropgui-layer-style.h"

#include "gimp-intl.h"


#define SHADOW_OPACITY 0.6

/*  the values of "color-policy"  */
#define COLOR_NONE     0
#define COLOR_MULTIPLY 1
#define COLOR_SOLID    2

typedef struct
{
  const gchar *title;
  const gchar *enable;      /*  NULL: see effect_get_active()  */
  const gchar *names[12];
  const gchar *labels[12];
} Effect;

static const Effect effects[] =
{
  { N_("Drop Shadow"), NULL,
    { "shadow-color", "shadow-opacity", "angle", "shadow-grow-radius",
      "shadow-radius" },
    { N_("Color"), N_("Opacity"), NULL, N_("Spread"), N_("Size") } },
  { N_("Stroke"), "enableoutline",
    { "outline-color", "outline", "outline-opacity", "outline-blur",
      "outline-grow-shape", "outline-x", "outline-y" },
    { N_("Color"), N_("Size"), N_("Opacity"), N_("Softness"), N_("Corners"),
      N_("Move sideways"), N_("Move up or down") } },
  { N_("Inner Glow"), "enableinnerglow",
    { "ig-value", "ig-blend", "ig-opacity", "ig-radius", "ig-grow-radius" },
    { N_("Color"), N_("Blend mode"), N_("Opacity"), N_("Size"),
      N_("Choke") } },
  { N_("Bevel & Emboss"), "enablebevel",
    { "bevel-type", "bevel-blend", "bevel-depth", "bevel-radius",
      "bevel-azimuth", "bevel-elevation", "bevel-outhigh", "bevel-outlow",
      "bevel-dark" },
    { N_("Style"), N_("Blend mode"), N_("Depth"), N_("Size"), N_("Angle"),
      N_("Altitude"), N_("Highlights"), N_("Shadows"), N_("Darken") } },
  { N_("Color Overlay"), NULL,
    { "color-fill", "color-policy" },
    { N_("Color"), N_("Blend mode") } },
  { N_("Picture Overlay"), "enableimage",
    { "image-src", "image-opacity", "image-saturation", "image-lightness" },
    { N_("Picture"), N_("Opacity"), N_("Saturation"), N_("Lightness") } },
  { N_("Stroke Material"), "enablespecialoutline",
    { "enableoutlinebevel", "os-blend", "os-depth", "os-radius", "os-azimuth",
      "os-elevation", "enableimageoutline", "os-src", "os-src-opacity" },
    { N_("Bevel"), N_("Blend mode"), N_("Depth"), N_("Size"), N_("Angle"),
      N_("Altitude"), N_("Use a picture"), N_("Picture"), N_("Opacity") } }
};

enum
{
  DROP_SHADOW,
  STROKE,
  INNER_GLOW,
  BEVEL,
  COLOR_OVERLAY,
  PICTURE_OVERLAY,
  STROKE_MATERIAL
};


/*  which effects are on  */

static gboolean
effect_get_active (GObject *config,
                   gint     effect)
{
  if (effects[effect].enable)
    {
      gboolean active;

      g_object_get (config, effects[effect].enable, &active, NULL);

      return active;
    }

  if (effect == DROP_SHADOW)
    {
      gdouble opacity;

      g_object_get (config, "shadow-opacity", &opacity, NULL);

      return opacity > 0.0;
    }
  else
    {
      GeglColor *color;
      gint       policy;
      gdouble    r, g, b;

      g_object_get (config,
                    "color-policy", &policy,
                    "color-fill",   &color,
                    NULL);
      gegl_color_get_rgba (color, &r, &g, &b, NULL);
      g_object_unref (color);

      /*  white changes nothing when it is multiplied  */
      return (policy == COLOR_SOLID ||
              (policy == COLOR_MULTIPLY && MIN (r, MIN (g, b)) < 0.999));
    }
}

static void
effect_set_active (GObject  *config,
                   gint      effect,
                   gboolean  active)
{
  if (effect_get_active (config, effect) == active)
    return;

  if (effect == DROP_SHADOW)
    g_object_set (config, "shadow-opacity", active ? SHADOW_OPACITY : 0.0, NULL);
  else if (effect == COLOR_OVERLAY)
    g_object_set (config, "color-policy", active ? COLOR_SOLID : COLOR_NONE, NULL);
  else
    g_object_set (config, effects[effect].enable, active, NULL);

  /*  this one is drawn on the stroke  */
  if (effect == STROKE_MATERIAL && active)
    g_object_set (config, "enableoutline", TRUE, NULL);
}

static void
effect_config_notify (GObject    *config,
                      GParamSpec *pspec,
                      GtkWidget  *check)
{
  gint     effect = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (check),
                                                        "effect"));
  gboolean active = effect_get_active (config, effect);

  if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (check)) != active)
    {
      g_object_set_data (G_OBJECT (check), "updating", GINT_TO_POINTER (TRUE));
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (check), active);
      g_object_set_data (G_OBJECT (check), "updating", NULL);
    }
}

static void
effect_check_toggled (GtkToggleButton *check,
                      GObject         *config)
{
  GtkWidget *list = g_object_get_data (G_OBJECT (check), "list");
  gint       effect;

  if (g_object_get_data (G_OBJECT (check), "updating"))
    return;

  effect = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (check), "effect"));
  effect_set_active (config, effect, gtk_toggle_button_get_active (check));

  /*  its settings are what comes next  */
  gtk_list_box_select_row (GTK_LIST_BOX (list),
                           gtk_list_box_get_row_at_index (GTK_LIST_BOX (list),
                                                          effect));
}

static void
effect_row_selected (GtkListBox    *list,
                     GtkListBoxRow *row,
                     GtkStack      *stack)
{
  if (row)
    gtk_stack_set_visible_child_name (stack,
                                      effects[gtk_list_box_row_get_index (row)].title);
}

/*  a click on the name also turns it on, who chooses it wants to see it  */
static void
effect_row_activated (GtkListBox    *list,
                      GtkListBoxRow *row,
                      GObject       *config)
{
  effect_set_active (config, gtk_list_box_row_get_index (row), TRUE);
}


/*  the shadow has x and y, but light comes from an angle  */

typedef struct
{
  GObject       *config;
  GtkAdjustment *angle;
  GtkAdjustment *distance;
  gboolean       updating;
} Shadow;

static void
shadow_changed (Shadow *shadow)
{
  gdouble angle    = gimp_deg_to_rad (gtk_adjustment_get_value (shadow->angle));
  gdouble distance = gtk_adjustment_get_value (shadow->distance);

  if (shadow->updating)
    return;

  shadow->updating = TRUE;
  g_object_set (shadow->config,
                "shadow-x", - cos (angle) * distance,
                "shadow-y",   sin (angle) * distance,
                NULL);
  shadow->updating = FALSE;
}

static void
shadow_config_notify (GObject    *config,
                      GParamSpec *pspec,
                      Shadow     *shadow)
{
  gdouble x, y;

  if (shadow->updating)
    return;

  g_object_get (config, "shadow-x", &x, "shadow-y", &y, NULL);

  shadow->updating = TRUE;
  gtk_adjustment_set_value (shadow->distance, hypot (x, y));
  /*  without a distance the angle stays what it was  */
  if (hypot (x, y) > 0.01)
    gtk_adjustment_set_value (shadow->angle, gimp_rad_to_deg (atan2 (y, - x)));
  shadow->updating = FALSE;
}

static void
shadow_free (GtkWidget *box,
             Shadow    *shadow)
{
  g_signal_handlers_disconnect_by_data (shadow->config, shadow);
  g_object_unref (shadow->config);
  g_free (shadow);
}

static GtkWidget *
shadow_box_new (GObject *config)
{
  Shadow    *shadow = g_new0 (Shadow, 1);
  GtkWidget *box    = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  GtkWidget *scale;

  shadow->config   = g_object_ref (config);
  shadow->angle    = gtk_adjustment_new (120.0, -180.0, 180.0, 1.0, 15.0, 0.0);
  shadow->distance = gtk_adjustment_new (0.0, 0.0, 30000.0, 1.0, 10.0, 0.0);

  scale = gimp_spin_scale_new (shadow->angle, _("Angle of the light"), 0);
  gtk_box_pack_start (GTK_BOX (box), scale, FALSE, FALSE, 0);

  scale = gimp_spin_scale_new (shadow->distance, _("Distance"), 0);
  gimp_spin_scale_set_scale_limits (GIMP_SPIN_SCALE (scale), 0.0, 300.0);
  gimp_spin_scale_set_gamma (GIMP_SPIN_SCALE (scale), 1.7);
  gtk_box_pack_start (GTK_BOX (box), scale, FALSE, FALSE, 0);

  shadow_config_notify (config, NULL, shadow);

  g_signal_connect_swapped (shadow->angle, "value-changed",
                            G_CALLBACK (shadow_changed), shadow);
  g_signal_connect_swapped (shadow->distance, "value-changed",
                            G_CALLBACK (shadow_changed), shadow);
  g_signal_connect (config, "notify::shadow-x",
                    G_CALLBACK (shadow_config_notify), shadow);
  g_signal_connect (config, "notify::shadow-y",
                    G_CALLBACK (shadow_config_notify), shadow);
  g_signal_connect (box, "destroy",
                    G_CALLBACK (shadow_free), shadow);

  return box;
}

/*  Not gimp_prop_widget_new(): what that makes is hidden with the parts of
 *  "guichange", and takes back the name that the operation gave it.
 */
static GtkWidget *
effect_widget_new (GObject              *config,
                   const gchar          *name,
                   const gchar          *title,
                   GimpContext          *context,
                   GimpCreatePickerFunc  create_picker_func,
                   gpointer              creator)
{
  GParamSpec *pspec = g_object_class_find_property (G_OBJECT_GET_CLASS (config),
                                                    name);
  GtkWidget  *widget;
  GtkWidget  *hbox;
  GtkWidget  *label;

  if (! pspec)
    return NULL;

  if (GEGL_IS_PARAM_SPEC_DOUBLE (pspec))
    {
      GeglParamSpecDouble *gspec = GEGL_PARAM_SPEC_DOUBLE (pspec);
      GParamSpecDouble    *dspec = G_PARAM_SPEC_DOUBLE (pspec);

      if (dspec->minimum == 0.0 && dspec->maximum == 1.0)
        {
          widget = gimp_prop_spin_scale_new (config, name, 0.01, 0.1, 0);
          gimp_prop_widget_set_factor (widget, 100.0, 1.0, 10.0, 0);
        }
      else
        {
          widget = gimp_prop_spin_scale_new (config, name,
                                             gspec->ui_step_small,
                                             gspec->ui_step_big,
                                             gspec->ui_maximum -
                                             gspec->ui_minimum <= 3.0 ? 2 : 0);
          gimp_spin_scale_set_scale_limits (GIMP_SPIN_SCALE (widget),
                                            gspec->ui_minimum,
                                            gspec->ui_maximum);
        }

      gimp_spin_scale_set_label (GIMP_SPIN_SCALE (widget), title);
      return widget;
    }

  if (G_IS_PARAM_SPEC_INT (pspec))
    {
      widget = gimp_prop_spin_scale_new (config, name, 1.0, 10.0, 0);
      gimp_spin_scale_set_label (GIMP_SPIN_SCALE (widget), title);
      return widget;
    }

  if (G_IS_PARAM_SPEC_BOOLEAN (pspec))
    return gimp_prop_check_button_new (config, name, title);

  if (G_IS_PARAM_SPEC_ENUM (pspec))
    {
      /*  no color at all is what the check button is for  */
      if (! strcmp (name, "color-policy"))
        widget = gimp_prop_enum_combo_box_new (config, name,
                                               COLOR_MULTIPLY, COLOR_SOLID);
      else
        widget = gimp_prop_enum_combo_box_new (config, name, 0, 0);
    }
  else if (GIMP_IS_PARAM_SPEC_COLOR (pspec) ||
           GEGL_IS_PARAM_SPEC_COLOR (pspec))
    {
      GtkWidget *button;

      widget = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);

      button = gimp_prop_color_button_new (config, name, title,
                                           FALSE, 128, 24,
                                           GIMP_COLOR_AREA_SMALL_CHECKS);
      gimp_color_button_set_update (GIMP_COLOR_BUTTON (button), TRUE);
      gimp_color_panel_set_context (GIMP_COLOR_PANEL (button), context);
      gtk_box_pack_start (GTK_BOX (widget), button, TRUE, TRUE, 0);

      if (create_picker_func)
        {
          button = create_picker_func (creator, name,
                                       GIMP_ICON_COLOR_PICKER_GRAY,
                                       _("Pick color from the image"),
                                       /* pick_abyss = */ FALSE,
                                       NULL, NULL);
          gtk_box_pack_start (GTK_BOX (widget), button, FALSE, FALSE, 0);
        }
    }
  else if (GIMP_IS_PARAM_SPEC_CONFIG_PATH (pspec))
    {
      widget = gimp_prop_file_chooser_button_new (config, name, title,
                                                  GTK_FILE_CHOOSER_ACTION_OPEN);
    }
  else
    {
      return NULL;
    }

  hbox  = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  label = gtk_label_new (title);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_widget_set_size_request (label, 80, -1);
  gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (hbox), widget, TRUE, TRUE, 0);

  return hbox;
}


/*  public functions  */

GtkWidget *
_gimp_prop_gui_new_layer_style (GObject                  *config,
                                GParamSpec              **param_specs,
                                guint                     n_param_specs,
                                GeglRectangle            *area,
                                GimpContext              *context,
                                GimpCreatePickerFunc      create_picker_func,
                                GimpCreateControllerFunc  create_controller_func,
                                gpointer                  creator)
{
  GtkWidget *main_hbox;
  GtkWidget *frame;
  GtkWidget *list;
  GtkWidget *stack;
  gint       chosen = -1;
  gint       i, j;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  main_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);

  frame = gtk_frame_new (NULL);
  gtk_box_pack_start (GTK_BOX (main_hbox), frame, FALSE, FALSE, 0);

  list = gtk_list_box_new ();
  gtk_container_add (GTK_CONTAINER (frame), list);

  stack = gtk_stack_new ();
  gtk_widget_set_size_request (stack, 270, -1);
  gtk_box_pack_start (GTK_BOX (main_hbox), stack, TRUE, TRUE, 0);

  g_signal_connect (list, "row-selected",
                    G_CALLBACK (effect_row_selected), stack);
  g_signal_connect_object (list, "row-activated",
                           G_CALLBACK (effect_row_activated), config, 0);

  for (i = 0; i < G_N_ELEMENTS (effects); i++)
    {
      GtkWidget *hbox  = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
      GtkWidget *check = gtk_check_button_new ();
      GtkWidget *label = gtk_label_new (gettext (effects[i].title));
      GtkWidget *vbox  = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);

      gtk_container_set_border_width (GTK_CONTAINER (hbox), 5);
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_box_pack_start (GTK_BOX (hbox), check, FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (hbox), label, TRUE, TRUE, 0);
      gtk_container_add (GTK_CONTAINER (list), hbox);
      atk_object_set_name (gtk_widget_get_accessible (check),
                           gettext (effects[i].title));

      g_object_set_data (G_OBJECT (check), "effect", GINT_TO_POINTER (i));
      g_object_set_data (G_OBJECT (check), "list",   list);
      effect_config_notify (config, NULL, check);
      g_signal_connect_object (check, "toggled",
                               G_CALLBACK (effect_check_toggled), config, 0);
      g_signal_connect_object (config, "notify",
                               G_CALLBACK (effect_config_notify), check, 0);

      if (chosen < 0 && effect_get_active (config, i))
        chosen = i;

      label = gtk_label_new (gettext (effects[i].title));
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gimp_label_set_attributes (GTK_LABEL (label),
                                 PANGO_ATTR_WEIGHT, PANGO_WEIGHT_BOLD,
                                 -1);
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 2);

      for (j = 0; j < G_N_ELEMENTS (effects[i].names) && effects[i].names[j]; j++)
        {
          const gchar *title = effects[i].labels[j];
          GtkWidget   *widget;

          if (! title)
            {
              gtk_box_pack_start (GTK_BOX (vbox), shadow_box_new (config),
                                  FALSE, FALSE, 0);
              continue;
            }

          widget = effect_widget_new (config, effects[i].names[j],
                                      gettext (title), context,
                                      create_picker_func, creator);
          if (! widget)
            continue;

          gtk_box_pack_start (GTK_BOX (vbox), widget, FALSE, FALSE, 0);
        }

      gtk_widget_show_all (vbox);
      gtk_stack_add_named (GTK_STACK (stack), vbox, effects[i].title);
    }

  gtk_widget_show_all (main_hbox);

  gtk_list_box_select_row (GTK_LIST_BOX (list),
                           gtk_list_box_get_row_at_index (GTK_LIST_BOX (list),
                                                          MAX (chosen, 0)));

  return main_hbox;
}
