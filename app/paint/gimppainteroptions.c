/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppainteroptions.c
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

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"

#include "paint-types.h"

#include "gimppainteroptions.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_WET,
  PROP_LOAD,
  PROP_MIX,
  PROP_MIX_FLOW,
  PROP_LOAD_BRUSH,
  PROP_CLEAN_BRUSH,
  PROP_EXPOSURE,
  PROP_CONTRAST,
  PROP_SATURATION,
  PROP_TEMPERATURE,
  PROP_STYLE,
  PROP_AREA,
  PROP_DIFFERENCE
};


static void   gimp_painter_options_set_property (GObject      *object,
                                                 guint         property_id,
                                                 const GValue *value,
                                                 GParamSpec   *pspec);
static void   gimp_painter_options_get_property (GObject      *object,
                                                 guint         property_id,
                                                 GValue       *value,
                                                 GParamSpec   *pspec);


G_DEFINE_TYPE (GimpPainterOptions, gimp_painter_options,
               GIMP_TYPE_RETOUCH_OPTIONS)


static void
gimp_painter_options_class_init (GimpPainterOptionsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = gimp_painter_options_set_property;
  object_class->get_property = gimp_painter_options_get_property;

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_WET,
                           "wet",
                           _("Wet"),
                           _("How much paint the brush carries along from the "
                             "image"),
                           0.0, 100.0, 50.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_LOAD,
                           "load",
                           _("Load"),
                           _("How much paint is on the brush. With less paint, "
                             "a stroke dries out sooner."),
                           1.0, 100.0, 50.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_MIX,
                           "mix",
                           _("Mix"),
                           _("How much of the paint comes from the image, and "
                             "how much from the brush"),
                           0.0, 100.0, 50.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_MIX_FLOW,
                           "mix-flow",
                           _("Flow"),
                           _("How quickly the paint is applied"),
                           1.0, 100.0, 60.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_LOAD_BRUSH,
                            "load-brush",
                            _("Load brush after each stroke"),
                            _("Start each stroke with the foreground color. "
                              "Otherwise the brush only mixes the colors of the "
                              "image."),
                            TRUE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_CLEAN_BRUSH,
                            "clean-brush",
                            _("Clean brush after each stroke"),
                            _("Do not carry colors of the image from one stroke "
                              "to the next"),
                            TRUE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_EXPOSURE,
                           "exposure",
                           _("Exposure"),
                           _("Make the image lighter or darker, in stops"),
                           -4.0, 4.0, 0.5,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_CONTRAST,
                           "contrast",
                           _("Contrast"),
                           NULL,
                           -100.0, 100.0, 0.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_SATURATION,
                           "saturation",
                           _("Saturation"),
                           NULL,
                           -100.0, 100.0, 0.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_TEMPERATURE,
                           "temperature",
                           _("Temperature"),
                           _("Make the colors warmer or cooler"),
                           -100.0, 100.0, 0.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_ENUM (object_class, PROP_STYLE,
                         "style",
                         _("Style"),
                         _("The shape of the paint strokes"),
                         GIMP_TYPE_ART_HISTORY_STYLE,
                         GIMP_ART_HISTORY_TIGHT_SHORT,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_AREA,
                           "area",
                           _("Area"),
                           _("The size of the area that is covered with "
                             "strokes around the pointer, in pixels"),
                           1.0, 500.0, 50.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_DIFFERENCE,
                           "difference",
                           _("Tolerance"),
                           _("Paint only where the image differs at least this "
                             "much from the earlier state"),
                           0.0, 100.0, 0.0,
                           GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_painter_options_init (GimpPainterOptions *options)
{
}

static void
gimp_painter_options_set_property (GObject      *object,
                                   guint         property_id,
                                   const GValue *value,
                                   GParamSpec   *pspec)
{
  GimpPainterOptions *options = GIMP_PAINTER_OPTIONS (object);

  switch (property_id)
    {
    case PROP_WET:
      options->wet = g_value_get_double (value);
      break;
    case PROP_LOAD:
      options->load = g_value_get_double (value);
      break;
    case PROP_MIX:
      options->mix = g_value_get_double (value);
      break;
    case PROP_MIX_FLOW:
      options->mix_flow = g_value_get_double (value);
      break;
    case PROP_LOAD_BRUSH:
      options->load_brush = g_value_get_boolean (value);
      break;
    case PROP_CLEAN_BRUSH:
      options->clean_brush = g_value_get_boolean (value);
      break;
    case PROP_EXPOSURE:
      options->exposure = g_value_get_double (value);
      break;
    case PROP_CONTRAST:
      options->contrast = g_value_get_double (value);
      break;
    case PROP_SATURATION:
      options->saturation = g_value_get_double (value);
      break;
    case PROP_TEMPERATURE:
      options->temperature = g_value_get_double (value);
      break;
    case PROP_STYLE:
      options->style = g_value_get_enum (value);
      break;
    case PROP_AREA:
      options->area = g_value_get_double (value);
      break;
    case PROP_DIFFERENCE:
      options->difference = g_value_get_double (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_painter_options_get_property (GObject      *object,
                                   guint         property_id,
                                   GValue       *value,
                                   GParamSpec   *pspec)
{
  GimpPainterOptions *options = GIMP_PAINTER_OPTIONS (object);

  switch (property_id)
    {
    case PROP_WET:
      g_value_set_double (value, options->wet);
      break;
    case PROP_LOAD:
      g_value_set_double (value, options->load);
      break;
    case PROP_MIX:
      g_value_set_double (value, options->mix);
      break;
    case PROP_MIX_FLOW:
      g_value_set_double (value, options->mix_flow);
      break;
    case PROP_LOAD_BRUSH:
      g_value_set_boolean (value, options->load_brush);
      break;
    case PROP_CLEAN_BRUSH:
      g_value_set_boolean (value, options->clean_brush);
      break;
    case PROP_EXPOSURE:
      g_value_set_double (value, options->exposure);
      break;
    case PROP_CONTRAST:
      g_value_set_double (value, options->contrast);
      break;
    case PROP_SATURATION:
      g_value_set_double (value, options->saturation);
      break;
    case PROP_TEMPERATURE:
      g_value_set_double (value, options->temperature);
      break;
    case PROP_STYLE:
      g_value_set_enum (value, options->style);
      break;
    case PROP_AREA:
      g_value_set_double (value, options->area);
      break;
    case PROP_DIFFERENCE:
      g_value_set_double (value, options->difference);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}
