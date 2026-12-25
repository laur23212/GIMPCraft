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

/* gimpoperationselectivecolor.c — Changes the inks of the reds, the whites ... on their own.
 *
 * exports: the operation "gimp:selective-color"
 * used_by: app/operations/gimp-operations.c, the menus of adjustment layers
 * related: app/propgui/gimppropgui-selective-color.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <string.h>


#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <gegl-plugin.h>
#include <gegl-paramspecs.h>

#include "libgimpcolor/gimpcolor.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "operations-types.h"

#include "gimpoperationselectivecolor.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_RELATIVE,
  PROP_INKS
};


static void     gimp_operation_selective_color_get_property (GObject             *object,
                                                             guint                property_id,
                                                             GValue              *value,
                                                             GParamSpec          *pspec);
static void     gimp_operation_selective_color_set_property (GObject             *object,
                                                             guint                property_id,
                                                             const GValue        *value,
                                                             GParamSpec          *pspec);

static void     gimp_operation_selective_color_prepare      (GeglOperation       *operation);
static gboolean gimp_operation_selective_color_process      (GeglOperation       *operation,
                                                             void                *in_buf,
                                                             void                *out_buf,
                                                             glong                samples,
                                                             const GeglRectangle *roi,
                                                             gint                 level);


G_DEFINE_TYPE (GimpOperationSelectiveColor, gimp_operation_selective_color,
               GIMP_TYPE_OPERATION_POINT_FILTER)

#define parent_class gimp_operation_selective_color_parent_class


static void
gimp_operation_selective_color_class_init (GimpOperationSelectiveColorClass *klass)
{
  GObjectClass                  *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass            *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationPointFilterClass *point_class     = GEGL_OPERATION_POINT_FILTER_CLASS (klass);
  static const gchar            *inks[GIMP_SELECTIVE_N_INKS] =
  {
    N_("Cyan"), N_("Magenta"), N_("Yellow"), N_("Black")
  };
  gint                           range, ink;

  object_class->set_property = gimp_operation_selective_color_set_property;
  object_class->get_property = gimp_operation_selective_color_get_property;

  operation_class->prepare   = gimp_operation_selective_color_prepare;

  point_class->process       = gimp_operation_selective_color_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:selective-color",
                                 "title",       _("Selective Color"),
                                 "categories",  "color",
                                 "description", _("Add ink to, or take it from, one range of colors"),
                                 NULL);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_RELATIVE,
                            "relative",
                            _("_Relative"),
                            _("A part of the ink that is there already, "
                              "instead of the same amount everywhere"),
                            TRUE, 0);

  for (range = 0; range < GIMP_SELECTIVE_N_RANGES; range++)
    for (ink = 0; ink < GIMP_SELECTIVE_N_INKS; ink++)
      {
        gchar *name = gimp_selective_color_get_property (range, ink);

        /*  the names have to stay  */
        GIMP_CONFIG_PROP_DOUBLE (object_class,
                                 PROP_INKS + range * GIMP_SELECTIVE_N_INKS + ink,
                                 g_intern_string (name),
                                 gettext (inks[ink]), NULL,
                                 -100.0, 100.0, 0.0, 0);
        g_free (name);
      }
}

static void
gimp_operation_selective_color_init (GimpOperationSelectiveColor *self)
{
}

static void
gimp_operation_selective_color_get_property (GObject    *object,
                                             guint       property_id,
                                             GValue     *value,
                                             GParamSpec *pspec)
{
  GimpOperationSelectiveColor *self = GIMP_OPERATION_SELECTIVE_COLOR (object);

  if (property_id == PROP_RELATIVE)
    g_value_set_boolean (value, self->relative);
  else if (property_id >= PROP_INKS &&
           property_id <  PROP_INKS + GIMP_SELECTIVE_N_RANGES * GIMP_SELECTIVE_N_INKS)
    g_value_set_double (value, self->inks[(property_id - PROP_INKS) / GIMP_SELECTIVE_N_INKS]
                                  [(property_id - PROP_INKS) % GIMP_SELECTIVE_N_INKS]);
  else
    G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
}

/*  The name of the property, free it  */
gchar *
gimp_selective_color_get_property (gint range,
                                   gint ink)
{
  static const gchar *ranges[GIMP_SELECTIVE_N_RANGES] =
  {
    "reds", "yellows", "greens", "cyans", "blues", "magentas",
    "whites", "neutrals", "blacks"
  };
  static const gchar *names[GIMP_SELECTIVE_N_INKS] =
  {
    "cyan", "magenta", "yellow", "black"
  };

  return g_strconcat (ranges[range], "-", names[ink], NULL);
}

static void
gimp_operation_selective_color_set_property (GObject      *object,
                                             guint         property_id,
                                             const GValue *value,
                                             GParamSpec   *pspec)
{
  GimpOperationSelectiveColor *self = GIMP_OPERATION_SELECTIVE_COLOR (object);

  if (property_id == PROP_RELATIVE)
    self->relative = g_value_get_boolean (value);
  else if (property_id >= PROP_INKS &&
           property_id <  PROP_INKS + GIMP_SELECTIVE_N_RANGES * GIMP_SELECTIVE_N_INKS)
    self->inks[(property_id - PROP_INKS) / GIMP_SELECTIVE_N_INKS]
                                  [(property_id - PROP_INKS) % GIMP_SELECTIVE_N_INKS] = g_value_get_double (value);
  else
    G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
}

static void
gimp_operation_selective_color_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("R'G'B'A float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static gboolean
gimp_operation_selective_color_process (GeglOperation       *operation,
                                        void                *in_buf,
                                        void                *out_buf,
                                        glong                samples,
                                        const GeglRectangle *roi,
                                        gint                 level)
{
  GimpOperationSelectiveColor *self = GIMP_OPERATION_SELECTIVE_COLOR (operation);
  const gfloat *src  = in_buf;
  gfloat       *dest = out_buf;

  while (samples--)
    {
      gfloat rgb[3];
      gfloat weights[GIMP_SELECTIVE_N_RANGES] = { 0.0f, };
      gfloat min, mid, max;
      gint   high, low;
      gint   range, c;

      for (c = 0; c < 3; c++)
        rgb[c] = CLAMP (src[c], 0.0f, 1.0f);

      high = rgb[0] >= rgb[1] ? (rgb[0] >= rgb[2] ? 0 : 2) : (rgb[1] >= rgb[2] ? 1 : 2);
      low  = rgb[0] <  rgb[1] ? (rgb[0] <  rgb[2] ? 0 : 2) : (rgb[1] <  rgb[2] ? 1 : 2);
      max  = rgb[high];
      min  = rgb[low];
      mid  = rgb[0] + rgb[1] + rgb[2] - max - min;

      /*  Red, green and blue are where one is largest, the others where one is
       *  smallest: no red is cyan
       */
      weights[high * 2]            = max - mid;
      weights[(low * 2 + 3) % 6]   = mid - min;
      weights[GIMP_SELECTIVE_WHITES]   = MAX (0.0f, 2.0f * min - 1.0f);
      weights[GIMP_SELECTIVE_BLACKS]   = MAX (0.0f, 1.0f - 2.0f * max);
      weights[GIMP_SELECTIVE_NEUTRALS] = 1.0f - (ABS (max - 0.5f) + ABS (min - 0.5f));

      for (c = 0; c < 3; c++)
        {
          gfloat change = 0.0f;

          for (range = 0; range < GIMP_SELECTIVE_N_RANGES; range++)
            if (weights[range] > 0.0f)
              {
                gfloat ink   = self->inks[range][c] / 100.0;
                gfloat black = self->inks[range][GIMP_SELECTIVE_BLACK] / 100.0;
                gfloat part  = (-1.0f - ink) * black - ink;

                if (self->relative)
                  part *= 1.0f - rgb[c];

                change += CLAMP (part, - rgb[c], 1.0f - rgb[c]) * weights[range];
              }

          /*  brighter than white stays that way  */
          dest[c] = src[c] + change;
        }

      dest[3] = src[3];

      src  += 4;
      dest += 4;
    }

  return TRUE;
}
