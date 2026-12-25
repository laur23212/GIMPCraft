/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpretouchoptions.c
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

#include "gimpretouchoptions.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_SPONGE_MODE,
  PROP_FLOW,
  PROP_VIBRANCE,
  PROP_REPLACE_MODE,
  PROP_SAMPLING,
  PROP_LIMITS,
  PROP_TOLERANCE,
  PROP_PROTECT_FOREGROUND,
  PROP_HISTORY_SOURCE,
  PROP_SAMPLE_MERGED,
  PROP_ONLY_SHADOW
};


static void   gimp_retouch_options_set_property (GObject      *object,
                                                 guint         property_id,
                                                 const GValue *value,
                                                 GParamSpec   *pspec);
static void   gimp_retouch_options_get_property (GObject      *object,
                                                 guint         property_id,
                                                 GValue       *value,
                                                 GParamSpec   *pspec);


G_DEFINE_TYPE (GimpRetouchOptions, gimp_retouch_options,
               GIMP_TYPE_PAINT_OPTIONS)


static void
gimp_retouch_options_class_init (GimpRetouchOptionsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = gimp_retouch_options_set_property;
  object_class->get_property = gimp_retouch_options_get_property;

  GIMP_CONFIG_PROP_ENUM (object_class, PROP_SPONGE_MODE,
                         "sponge-mode",
                         _("Mode"),
                         NULL,
                         GIMP_TYPE_SPONGE_MODE,
                         GIMP_SPONGE_DESATURATE,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_FLOW,
                           "flow",
                           _("Flow"),
                           _("How strongly each stroke changes the saturation"),
                           0.0, 100.0, 50.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_VIBRANCE,
                            "vibrance",
                            _("Vibrance"),
                            _("Change colors less that are already saturated, "
                              "or already gray"),
                            TRUE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_ENUM (object_class, PROP_REPLACE_MODE,
                         "replace-mode",
                         _("Replace"),
                         _("What to take from the foreground color"),
                         GIMP_TYPE_COLOR_REPLACE_MODE,
                         GIMP_COLOR_REPLACE_COLOR,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_ENUM (object_class, PROP_SAMPLING,
                         "sampling",
                         _("Sampling"),
                         _("Which color to change: the one under the center "
                           "of the brush at any time, the one where the stroke "
                           "started, or the background color"),
                         GIMP_TYPE_RETOUCH_SAMPLING,
                         GIMP_RETOUCH_SAMPLING_CONTINUOUS,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_ENUM (object_class, PROP_LIMITS,
                         "limits",
                         _("Limits"),
                         _("Change only pixels connected to the center of the "
                           "brush, or all similar pixels under the brush"),
                         GIMP_TYPE_RETOUCH_LIMITS,
                         GIMP_RETOUCH_LIMITS_CONTIGUOUS,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_TOLERANCE,
                           "tolerance",
                           _("Tolerance"),
                           _("How different the colors can be"),
                           1.0, 100.0, 30.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_PROTECT_FOREGROUND,
                            "protect-foreground",
                            _("Protect foreground color"),
                            _("Do not erase pixels in the foreground color"),
                            FALSE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_ENUM (object_class, PROP_HISTORY_SOURCE,
                         "history-source",
                         _("Paint with"),
                         _("The state in the undo history to paint with"),
                         GIMP_TYPE_HISTORY_SOURCE,
                         GIMP_HISTORY_SOURCE_OLDEST,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_SAMPLE_MERGED,
                            "sample-merged",
                            _("Sample merged"),
                            _("Look at all visible layers, and paint the "
                              "result on the selected layer"),
                            FALSE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_ONLY_SHADOW,
                            "only-shadow",
                            _("Only the shadow"),
                            _("Make the place as bright as its surroundings, "
                              "and keep what is there"),
                            FALSE,
                            GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_retouch_options_init (GimpRetouchOptions *options)
{
}

static void
gimp_retouch_options_set_property (GObject      *object,
                                   guint         property_id,
                                   const GValue *value,
                                   GParamSpec   *pspec)
{
  GimpRetouchOptions *options = GIMP_RETOUCH_OPTIONS (object);

  switch (property_id)
    {
    case PROP_SPONGE_MODE:
      options->sponge_mode = g_value_get_enum (value);
      break;
    case PROP_FLOW:
      options->flow = g_value_get_double (value);
      break;
    case PROP_VIBRANCE:
      options->vibrance = g_value_get_boolean (value);
      break;
    case PROP_REPLACE_MODE:
      options->replace_mode = g_value_get_enum (value);
      break;
    case PROP_SAMPLING:
      options->sampling = g_value_get_enum (value);
      break;
    case PROP_LIMITS:
      options->limits = g_value_get_enum (value);
      break;
    case PROP_TOLERANCE:
      options->tolerance = g_value_get_double (value);
      break;
    case PROP_PROTECT_FOREGROUND:
      options->protect_foreground = g_value_get_boolean (value);
      break;
    case PROP_HISTORY_SOURCE:
      options->history_source = g_value_get_enum (value);
      break;
    case PROP_SAMPLE_MERGED:
      options->sample_merged = g_value_get_boolean (value);
      break;
    case PROP_ONLY_SHADOW:
      options->only_shadow = g_value_get_boolean (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_retouch_options_get_property (GObject    *object,
                                   guint       property_id,
                                   GValue     *value,
                                   GParamSpec *pspec)
{
  GimpRetouchOptions *options = GIMP_RETOUCH_OPTIONS (object);

  switch (property_id)
    {
    case PROP_SPONGE_MODE:
      g_value_set_enum (value, options->sponge_mode);
      break;
    case PROP_FLOW:
      g_value_set_double (value, options->flow);
      break;
    case PROP_VIBRANCE:
      g_value_set_boolean (value, options->vibrance);
      break;
    case PROP_REPLACE_MODE:
      g_value_set_enum (value, options->replace_mode);
      break;
    case PROP_SAMPLING:
      g_value_set_enum (value, options->sampling);
      break;
    case PROP_LIMITS:
      g_value_set_enum (value, options->limits);
      break;
    case PROP_TOLERANCE:
      g_value_set_double (value, options->tolerance);
      break;
    case PROP_PROTECT_FOREGROUND:
      g_value_set_boolean (value, options->protect_foreground);
      break;
    case PROP_HISTORY_SOURCE:
      g_value_set_enum (value, options->history_source);
      break;
    case PROP_SAMPLE_MERGED:
      g_value_set_boolean (value, options->sample_merged);
      break;
    case PROP_ONLY_SHADOW:
      g_value_set_boolean (value, options->only_shadow);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}
