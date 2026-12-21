/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimplayoutoptions.c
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

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "widgets/gimppropwidgets.h"

#include "gimplayoutoptions.h"
#include "gimptooloptions-gui.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_ARTBOARD_WIDTH,
  PROP_ARTBOARD_HEIGHT,
  PROP_ARTBOARD_WHITE,
  PROP_FRAME_ELLIPSE,
  PROP_FRAME_SELECTED_LAYER,
  PROP_CROP_WIDTH,
  PROP_CROP_HEIGHT,
  PROP_SHOW_GRID,
  PROP_CURVE_FIT,
  PROP_LABEL_SIZE
};


static void   gimp_layout_options_set_property (GObject      *object,
                                                guint         property_id,
                                                const GValue *value,
                                                GParamSpec   *pspec);
static void   gimp_layout_options_get_property (GObject      *object,
                                                guint         property_id,
                                                GValue       *value,
                                                GParamSpec   *pspec);


G_DEFINE_TYPE (GimpLayoutOptions, gimp_layout_options, GIMP_TYPE_TOOL_OPTIONS)


static void
gimp_layout_options_class_init (GimpLayoutOptionsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = gimp_layout_options_set_property;
  object_class->get_property = gimp_layout_options_get_property;

  GIMP_CONFIG_PROP_INT (object_class, PROP_ARTBOARD_WIDTH,
                         "artboard-width",
                         _("Width"),
                         _("Width of the artboard that a click adds"),
                         1, GIMP_MAX_IMAGE_SIZE, 1080,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_INT (object_class, PROP_ARTBOARD_HEIGHT,
                         "artboard-height",
                         _("Height"),
                         _("Height of the artboard that a click adds"),
                         1, GIMP_MAX_IMAGE_SIZE, 1080,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_ARTBOARD_WHITE,
                         "artboard-white",
                         _("White background"),
                         _("Fill new artboards with white"),
                         TRUE,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_FRAME_ELLIPSE,
                         "frame-ellipse",
                         _("Ellipse"),
                         _("Draw elliptic frames"),
                         FALSE,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_FRAME_SELECTED_LAYER,
                         "frame-selected-layer",
                         _("Frame the selected layer"),
                         _("Put the selected layer in the frame, instead "
                               "of an image file"),
                         FALSE,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_INT (object_class, PROP_CROP_WIDTH,
                         "crop-width",
                         _("Width"),
                         _("Width of the result in pixels, 0 measures it"),
                         0, GIMP_MAX_IMAGE_SIZE, 0,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_INT (object_class, PROP_CROP_HEIGHT,
                         "crop-height",
                         _("Height"),
                         _("Height of the result in pixels, 0 measures "
                               "it"),
                         0, GIMP_MAX_IMAGE_SIZE, 0,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_SHOW_GRID,
                         "show-grid",
                         _("Show grid"),
                         _("Show the perspective inside the crop area"),
                         TRUE,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_CURVE_FIT,
                         "curve-fit",
                         _("Curve fit"),
                         _("How closely the path follows the pointer. "
                               "Higher values make a simpler path."),
                         0.5, 10.0, 2.0,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_LABEL_SIZE,
                         "label-size",
                         _("Label size"),
                         _("Size of the numbers"),
                         6.0, 100.0, 14.0,
                         GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_layout_options_init (GimpLayoutOptions *options)
{
}

static void
gimp_layout_options_set_property (GObject      *object,
                                  guint         property_id,
                                  const GValue *value,
                                  GParamSpec   *pspec)
{
  GimpLayoutOptions *options = GIMP_LAYOUT_OPTIONS (object);

  switch (property_id)
    {
    case PROP_ARTBOARD_WIDTH:
      options->artboard_width = g_value_get_int (value);
      break;
    case PROP_ARTBOARD_HEIGHT:
      options->artboard_height = g_value_get_int (value);
      break;
    case PROP_ARTBOARD_WHITE:
      options->artboard_white = g_value_get_boolean (value);
      break;
    case PROP_FRAME_ELLIPSE:
      options->frame_ellipse = g_value_get_boolean (value);
      break;
    case PROP_FRAME_SELECTED_LAYER:
      options->frame_selected_layer = g_value_get_boolean (value);
      break;
    case PROP_CROP_WIDTH:
      options->crop_width = g_value_get_int (value);
      break;
    case PROP_CROP_HEIGHT:
      options->crop_height = g_value_get_int (value);
      break;
    case PROP_SHOW_GRID:
      options->show_grid = g_value_get_boolean (value);
      break;
    case PROP_CURVE_FIT:
      options->curve_fit = g_value_get_double (value);
      break;
    case PROP_LABEL_SIZE:
      options->label_size = g_value_get_double (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_layout_options_get_property (GObject    *object,
                                  guint       property_id,
                                  GValue     *value,
                                  GParamSpec *pspec)
{
  GimpLayoutOptions *options = GIMP_LAYOUT_OPTIONS (object);

  switch (property_id)
    {
    case PROP_ARTBOARD_WIDTH:
      g_value_set_int (value, options->artboard_width);
      break;
    case PROP_ARTBOARD_HEIGHT:
      g_value_set_int (value, options->artboard_height);
      break;
    case PROP_ARTBOARD_WHITE:
      g_value_set_boolean (value, options->artboard_white);
      break;
    case PROP_FRAME_ELLIPSE:
      g_value_set_boolean (value, options->frame_ellipse);
      break;
    case PROP_FRAME_SELECTED_LAYER:
      g_value_set_boolean (value, options->frame_selected_layer);
      break;
    case PROP_CROP_WIDTH:
      g_value_set_int (value, options->crop_width);
      break;
    case PROP_CROP_HEIGHT:
      g_value_set_int (value, options->crop_height);
      break;
    case PROP_SHOW_GRID:
      g_value_set_boolean (value, options->show_grid);
      break;
    case PROP_CURVE_FIT:
      g_value_set_double (value, options->curve_fit);
      break;
    case PROP_LABEL_SIZE:
      g_value_set_double (value, options->label_size);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}


/*  tool options stuff  */

static void
add_scale (GtkWidget   *vbox,
           GObject     *config,
           const gchar *property_name,
           gdouble      max,
           gint         digits)
{
  GtkWidget *scale = gimp_prop_spin_scale_new (config, property_name,
                                               1.0, 10.0, digits);

  /*  the slider is for common values, larger ones can be typed  */
  if (max > 0.0)
    gimp_spin_scale_set_scale_limits (GIMP_SPIN_SCALE (scale),
                                      gtk_adjustment_get_lower (gtk_spin_button_get_adjustment (GTK_SPIN_BUTTON (scale))),
                                      max);

  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
}

static void
add_check_button (GtkWidget   *vbox,
                  GObject     *config,
                  const gchar *property_name)
{
  GtkWidget *button = gimp_prop_check_button_new (config, property_name, NULL);

  gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);
}

GtkWidget *
gimp_artboard_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);

  add_scale        (vbox, config, "artboard-width",  4000.0, 0);
  add_scale        (vbox, config, "artboard-height", 4000.0, 0);
  add_check_button (vbox, config, "artboard-white");

  return vbox;
}

GtkWidget *
gimp_frame_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);

  add_check_button (vbox, config, "frame-ellipse");
  add_check_button (vbox, config, "frame-selected-layer");

  return vbox;
}

GtkWidget *
gimp_perspective_crop_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);

  add_scale        (vbox, config, "crop-width",  4000.0, 0);
  add_scale        (vbox, config, "crop-height", 4000.0, 0);
  add_check_button (vbox, config, "show-grid");

  return vbox;
}

GtkWidget *
gimp_count_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);

  add_scale (vbox, config, "label-size", 0.0, 0);

  return vbox;
}

GtkWidget *
gimp_freeform_pen_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);

  add_scale (vbox, config, "curve-fit", 0.0, 1);

  return vbox;
}
