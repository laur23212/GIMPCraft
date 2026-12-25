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

/* gimpoperationgradientmap.c — Colors by how light the photo is, to grade it.
 *
 * exports: the operation "gimp:gradient-map"
 * used_by: app/operations/gimp-operations.c, the menus of adjustment layers
 * related: plug-ins/common/gradient-map.c takes any gradient, but only once
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"


#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <gegl-plugin.h>
#include <gegl-paramspecs.h>

#include "libgimpcolor/gimpcolor.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "operations-types.h"

#include "gimpoperationgradientmap.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_SHADOWS,
  PROP_MIDTONES,
  PROP_HIGHLIGHTS,
  PROP_MIDPOINT,
  PROP_KEEP_LIGHT
};


static void     gimp_operation_gradient_map_finalize     (GObject             *object);
static void     gimp_operation_gradient_map_get_property (GObject             *object,
                                                          guint                property_id,
                                                          GValue              *value,
                                                          GParamSpec          *pspec);
static void     gimp_operation_gradient_map_set_property (GObject             *object,
                                                          guint                property_id,
                                                          const GValue        *value,
                                                          GParamSpec          *pspec);

static void     gimp_operation_gradient_map_prepare      (GeglOperation       *operation);
static gboolean gimp_operation_gradient_map_process      (GeglOperation       *operation,
                                                          void                *in_buf,
                                                          void                *out_buf,
                                                          glong                samples,
                                                          const GeglRectangle *roi,
                                                          gint                 level);


G_DEFINE_TYPE (GimpOperationGradientMap, gimp_operation_gradient_map,
               GIMP_TYPE_OPERATION_POINT_FILTER)

#define parent_class gimp_operation_gradient_map_parent_class


static void
gimp_operation_gradient_map_class_init (GimpOperationGradientMapClass *klass)
{
  GObjectClass                  *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass            *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationPointFilterClass *point_class     = GEGL_OPERATION_POINT_FILTER_CLASS (klass);
  static const struct
  {
    const gchar *name;
    const gchar *nick;
    const gchar *color;
  }
  colors[3] =
  {
    { "shadows",    N_("Shadows"),    "#0b1c33" },
    { "midtones",   N_("Midtones"),   "#8a5a4a" },
    { "highlights", N_("Highlights"), "#ffe9c4" }
  };
  gint i;

  object_class->finalize     = gimp_operation_gradient_map_finalize;
  object_class->set_property = gimp_operation_gradient_map_set_property;
  object_class->get_property = gimp_operation_gradient_map_get_property;

  operation_class->prepare   = gimp_operation_gradient_map_prepare;

  point_class->process       = gimp_operation_gradient_map_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:gradient-map",
                                 "title",       _("Gradient Map"),
                                 "categories",  "color",
                                 "description", _("Give the shadows, the midtones and the highlights a color each"),
                                 NULL);

  for (i = 0; i < 3; i++)
    {
      GeglColor *color = gegl_color_new (colors[i].color);

      g_object_class_install_property (object_class, PROP_SHADOWS + i,
                                       gimp_param_spec_color (colors[i].name,
                                                              gettext (colors[i].nick),
                                                              NULL,
                                                              FALSE, color,
                                                              GIMP_CONFIG_PARAM_FLAGS |
                                                              G_PARAM_CONSTRUCT));
      g_object_unref (color);
    }

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_MIDPOINT,
                           "midpoint",
                           _("Midpoint"),
                           _("How light the midtones are"),
                           0.05, 0.95, 0.5, 0);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_KEEP_LIGHT,
                            "keep-light",
                            _("_Keep the light"),
                            _("Only the colors change, not how light it is"),
                            FALSE, 0);
}

static void
gimp_operation_gradient_map_init (GimpOperationGradientMap *self)
{
}

static void
gimp_operation_gradient_map_finalize (GObject *object)
{
  GimpOperationGradientMap *self = GIMP_OPERATION_GRADIENT_MAP (object);

  for (gint i = 0; i < 3; i++)
    g_clear_object (&self->colors[i]);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gimp_operation_gradient_map_get_property (GObject    *object,
                                          guint       property_id,
                                          GValue     *value,
                                          GParamSpec *pspec)
{
  GimpOperationGradientMap *self = GIMP_OPERATION_GRADIENT_MAP (object);

  switch (property_id)
    {
    case PROP_SHADOWS:
    case PROP_MIDTONES:
    case PROP_HIGHLIGHTS:
      g_value_set_object (value, self->colors[property_id - PROP_SHADOWS]);
      break;

    case PROP_MIDPOINT:
      g_value_set_double (value, self->midpoint);
      break;

    case PROP_KEEP_LIGHT:
      g_value_set_boolean (value, self->keep_light);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_gradient_map_set_property (GObject      *object,
                                          guint         property_id,
                                          const GValue *value,
                                          GParamSpec   *pspec)
{
  GimpOperationGradientMap *self = GIMP_OPERATION_GRADIENT_MAP (object);

  switch (property_id)
    {
    case PROP_SHADOWS:
    case PROP_MIDTONES:
    case PROP_HIGHLIGHTS:
      g_clear_object (&self->colors[property_id - PROP_SHADOWS]);
      if (g_value_get_object (value))
        self->colors[property_id - PROP_SHADOWS] = gegl_color_duplicate (g_value_get_object (value));
      break;

    case PROP_MIDPOINT:
      self->midpoint = g_value_get_double (value);
      break;

    case PROP_KEEP_LIGHT:
      self->keep_light = g_value_get_boolean (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_gradient_map_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("R'G'B'A float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static gboolean
gimp_operation_gradient_map_process (GeglOperation       *operation,
                                     void                *in_buf,
                                     void                *out_buf,
                                     glong                samples,
                                     const GeglRectangle *roi,
                                     gint                 level)
{
  GimpOperationGradientMap *self = GIMP_OPERATION_GRADIENT_MAP (operation);
  const gfloat *src  = in_buf;
  gfloat       *dest = out_buf;
  const Babl   *format = gegl_operation_get_format (operation, "output");
  gfloat        colors[3][4] = { { 0.0f, }, };
  gint          i, c;

  for (i = 0; i < 3; i++)
    if (self->colors[i])
      gegl_color_get_pixel (self->colors[i], format, colors[i]);

  while (samples--)
    {
      gfloat light = CLAMP (0.2126f * src[0] + 0.7152f * src[1] + 0.0722f * src[2],
                            0.0f, 1.0f);
      gfloat t;

      if (light < self->midpoint)
        {
          t = light / self->midpoint;
          i = 0;
        }
      else
        {
          t = (light - self->midpoint) / (1.0 - self->midpoint);
          i = 1;
        }

      for (c = 0; c < 3; c++)
        dest[c] = colors[i][c] + (colors[i + 1][c] - colors[i][c]) * t;

      if (self->keep_light)
        {
          gfloat change = light - (0.2126f * dest[0] + 0.7152f * dest[1] + 0.0722f * dest[2]);

          for (c = 0; c < 3; c++)
            dest[c] += change;
        }

      dest[3] = src[3];

      src  += 4;
      dest += 4;
    }

  return TRUE;
}
