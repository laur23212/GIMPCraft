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

/* gimpoperationmatchlight.c — Gives a layer the light of what is behind it.
 *
 * exports: the operation "gimp:match-light"
 * used_by: app/operations/gimp-operations.c, app/core/gimpimage-match-light.c
 * related: app/operations/gimpmatchlight.c has the math
 * rules:   the names of the properties are saved in XCF files
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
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

#include "gimpoperationmatchlight.h"

#include "gimp-intl.h"


static void       gimp_operation_match_light_get_property (GObject             *object,
                                                           guint                property_id,
                                                           GValue              *value,
                                                           GParamSpec          *pspec);
static void       gimp_operation_match_light_set_property (GObject             *object,
                                                           guint                property_id,
                                                           const GValue        *value,
                                                           GParamSpec          *pspec);

static void       gimp_operation_match_light_prepare      (GeglOperation       *operation);
static gboolean   gimp_operation_match_light_process      (GeglOperation       *operation,
                                                           GeglBuffer          *input,
                                                           GeglBuffer          *output,
                                                           const GeglRectangle *roi,
                                                           gint                 level);


G_DEFINE_TYPE (GimpOperationMatchLight, gimp_operation_match_light,
               GEGL_TYPE_OPERATION_FILTER)


static void
gimp_operation_match_light_class_init (GimpOperationMatchLightClass *klass)
{
  GObjectClass             *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass       *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationFilterClass *filter_class    = GEGL_OPERATION_FILTER_CLASS (klass);
  const gchar              *nicks[GIMP_MATCH_N_VALUES] =
  {
    _("Strength"),
    _("Lightness"),
    _("Contrast"),
    _("Middle"),
    _("Saturation"),
    _("Light: green to red"),
    _("Light: blue to yellow"),
    _("Shadows: green to red"),
    _("Shadows: blue to yellow"),
    _("Lighter on the right"),
    _("Lighter at the bottom")
  };
  gint i;

  object_class->set_property = gimp_operation_match_light_set_property;
  object_class->get_property = gimp_operation_match_light_get_property;

  operation_class->prepare   = gimp_operation_match_light_prepare;

  filter_class->process      = gimp_operation_match_light_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:match-light",
                                 "title",       _("Match Light"),
                                 "categories",  "color",
                                 "description", _("Gives a picture the light and the "
                                                  "colors of what is behind it"),
                                 NULL);

  for (i = 0; i < GIMP_MATCH_N_VALUES; i++)
    {
      gdouble min, max, normal;

      gimp_match_light_get_range (i, &min, &max, &normal);

      GIMP_CONFIG_PROP_DOUBLE (object_class, i + 1,
                               gimp_match_light_get_name (i),
                               nicks[i], NULL,
                               min, max, normal, 0);
    }
}

static void
gimp_operation_match_light_init (GimpOperationMatchLight *self)
{
}

static void
gimp_operation_match_light_get_property (GObject    *object,
                                         guint       property_id,
                                         GValue     *value,
                                         GParamSpec *pspec)
{
  GimpOperationMatchLight *self = GIMP_OPERATION_MATCH_LIGHT (object);

  if (property_id >= 1 && property_id <= GIMP_MATCH_N_VALUES)
    g_value_set_double (value, self->values.v[property_id - 1]);
  else
    G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
}

static void
gimp_operation_match_light_set_property (GObject      *object,
                                         guint         property_id,
                                         const GValue *value,
                                         GParamSpec   *pspec)
{
  GimpOperationMatchLight *self = GIMP_OPERATION_MATCH_LIGHT (object);

  if (property_id >= 1 && property_id <= GIMP_MATCH_N_VALUES)
    self->values.v[property_id - 1] = g_value_get_double (value);
  else
    G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
}

static void
gimp_operation_match_light_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("CIE Lab alpha float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static gboolean
gimp_operation_match_light_process (GeglOperation       *operation,
                                    GeglBuffer          *input,
                                    GeglBuffer          *output,
                                    const GeglRectangle *roi,
                                    gint                 level)
{
  GimpOperationMatchLight *self   = GIMP_OPERATION_MATCH_LIGHT (operation);
  const Babl              *format = gegl_operation_get_format (operation, "output");
  const GeglRectangle     *bounds;
  GeglRectangle            photo  = { 0, 0, 1000, 1000 };
  GeglBufferIterator      *iter;

  bounds = gegl_operation_source_get_bounding_box (operation, "input");
  if (bounds && ! gegl_rectangle_is_infinite_plane (bounds) &&
      bounds->width > 0 && bounds->height > 0)
    photo = *bounds;

  iter = gegl_buffer_iterator_new (output, roi, level, format,
                                   GEGL_ACCESS_WRITE, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter, input, roi, level, format,
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      const GeglRectangle *area = &iter->items[0].roi;
      gfloat              *dest = iter->items[0].data;
      gint                 y;

      memcpy (dest, iter->items[1].data, sizeof (gfloat) * 4 * iter->length);

      for (y = 0; y < area->height; y++)
        gimp_match_light_apply (&self->values,
                                dest + 4 * y * area->width, area->width,
                                2.0 * (area->x + 0.5 - photo.x) / photo.width - 1.0,
                                2.0 / photo.width,
                                2.0 * (area->y + y + 0.5 - photo.y) / photo.height - 1.0);
    }

  return TRUE;
}
