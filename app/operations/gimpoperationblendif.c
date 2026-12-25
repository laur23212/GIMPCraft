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

/* gimpoperationblendif.c — Hides a layer where it is dark or light.
 *
 * exports: the operation "gimp:blend-if"
 * used_by: app/operations/gimp-operations.c, the menus of adjustment layers
 * related: app/propgui/gimppropgui-blend-if.c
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

#include "gimpoperationblendif.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_DARK_FROM,
  PROP_DARK_TO,
  PROP_LIGHT_FROM,
  PROP_LIGHT_TO
};


static void     gimp_operation_blend_if_get_property (GObject             *object,
                                                      guint                property_id,
                                                      GValue              *value,
                                                      GParamSpec          *pspec);
static void     gimp_operation_blend_if_set_property (GObject             *object,
                                                      guint                property_id,
                                                      const GValue        *value,
                                                      GParamSpec          *pspec);

static void     gimp_operation_blend_if_prepare      (GeglOperation       *operation);
static gboolean gimp_operation_blend_if_process      (GeglOperation       *operation,
                                                      void                *in_buf,
                                                      void                *out_buf,
                                                      glong                samples,
                                                      const GeglRectangle *roi,
                                                      gint                 level);


G_DEFINE_TYPE (GimpOperationBlendIf, gimp_operation_blend_if,
               GIMP_TYPE_OPERATION_POINT_FILTER)

#define parent_class gimp_operation_blend_if_parent_class


static void
gimp_operation_blend_if_class_init (GimpOperationBlendIfClass *klass)
{
  GObjectClass                  *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass            *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationPointFilterClass *point_class     = GEGL_OPERATION_POINT_FILTER_CLASS (klass);

  object_class->set_property = gimp_operation_blend_if_set_property;
  object_class->get_property = gimp_operation_blend_if_get_property;

  operation_class->prepare   = gimp_operation_blend_if_prepare;

  point_class->process       = gimp_operation_blend_if_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:blend-if",
                                 "title",       _("Blend If"),
                                 "categories",  "transparency",
                                 "description", _("Hide the dark or the light parts of a layer, with soft transitions"),
                                 NULL);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_DARK_FROM,
                           "dark-from",
                           _("Hidden below"),
                           _("What is darker than this can't be seen"),
                           0.0, 255.0, 0.0, 0);
  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_DARK_TO,
                           "dark-to",
                           _("Visible from"),
                           _("What is lighter than this can be seen completely"),
                           0.0, 255.0, 0.0, 0);
  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_LIGHT_FROM,
                           "light-from",
                           _("Visible up to"),
                           _("What is darker than this can be seen completely"),
                           0.0, 255.0, 255.0, 0);
  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_LIGHT_TO,
                           "light-to",
                           _("Hidden above"),
                           _("What is lighter than this can't be seen"),
                           0.0, 255.0, 255.0, 0);
}

static void
gimp_operation_blend_if_init (GimpOperationBlendIf *self)
{
}

static void
gimp_operation_blend_if_get_property (GObject    *object,
                                      guint       property_id,
                                      GValue     *value,
                                      GParamSpec *pspec)
{
  GimpOperationBlendIf *self = GIMP_OPERATION_BLEND_IF (object);

  switch (property_id)
    {
    case PROP_DARK_FROM:
      g_value_set_double (value, self->dark_from);
      break;

    case PROP_DARK_TO:
      g_value_set_double (value, self->dark_to);
      break;

    case PROP_LIGHT_FROM:
      g_value_set_double (value, self->light_from);
      break;

    case PROP_LIGHT_TO:
      g_value_set_double (value, self->light_to);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

/*  0.0 at @from, 1.0 at @to. A step if they are the same  */
static inline gfloat
ramp (gfloat value,
      gfloat from,
      gfloat to)
{
  if (to - from < 1e-4f)
    return value >= from ? 1.0f : 0.0f;

  return CLAMP ((value - from) / (to - from), 0.0f, 1.0f);
}

static void
gimp_operation_blend_if_set_property (GObject      *object,
                                      guint         property_id,
                                      const GValue *value,
                                      GParamSpec   *pspec)
{
  GimpOperationBlendIf *self = GIMP_OPERATION_BLEND_IF (object);

  switch (property_id)
    {
    case PROP_DARK_FROM:
      self->dark_from = g_value_get_double (value);
      break;

    case PROP_DARK_TO:
      self->dark_to = g_value_get_double (value);
      break;

    case PROP_LIGHT_FROM:
      self->light_from = g_value_get_double (value);
      break;

    case PROP_LIGHT_TO:
      self->light_to = g_value_get_double (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_blend_if_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("R'G'B'A float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static gboolean
gimp_operation_blend_if_process (GeglOperation       *operation,
                                 void                *in_buf,
                                 void                *out_buf,
                                 glong                samples,
                                 const GeglRectangle *roi,
                                 gint                 level)
{
  GimpOperationBlendIf *self = GIMP_OPERATION_BLEND_IF (operation);
  const gfloat *src  = in_buf;
  gfloat       *dest = out_buf;
  const gfloat  dark_from  = self->dark_from / 255.0;
  const gfloat  dark_to    = MAX (self->dark_from, self->dark_to) / 255.0;
  const gfloat  light_to   = self->light_to / 255.0;
  const gfloat  light_from = MIN (self->light_from, self->light_to) / 255.0;

  while (samples--)
    {
      gfloat light = 0.299f * src[0] + 0.587f * src[1] + 0.114f * src[2];
      gfloat seen  = 1.0f;

      if (dark_to > 0.0f)
        seen *= ramp (light, dark_from, dark_to);
      if (light_from < 1.0f)
        seen *= 1.0f - (light_to - light_from < 1e-4f ?
                        (light > light_to ? 1.0f : 0.0f) :
                        ramp (light, light_from, light_to));

      dest[0] = src[0];
      dest[1] = src[1];
      dest[2] = src[2];
      dest[3] = src[3] * seen;

      src  += 4;
      dest += 4;
    }

  return TRUE;
}
