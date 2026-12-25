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

/* gimpoperationcolorwarper.c — Moves colors with a grid over them.
 *
 * exports: GimpOperationColorWarper, "gimp:color-warper"
 * used_by: app/operations/gimp-operations.c, app/actions/filters-actions.c
 * rules:   colors which no moved point reaches stay exactly as they are
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | color-warper | created
 */

#include "config.h"

#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpconfig/gimpconfig.h"

#include "operations-types.h"

#include "gimpcolorwarp.h"
#include "gimpoperationcolorwarper.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_WARP
};


static void     gimp_operation_color_warper_finalize     (GObject             *object);
static void     gimp_operation_color_warper_get_property (GObject             *object,
                                                          guint                property_id,
                                                          GValue              *value,
                                                          GParamSpec          *pspec);
static void     gimp_operation_color_warper_set_property (GObject             *object,
                                                          guint                property_id,
                                                          const GValue        *value,
                                                          GParamSpec          *pspec);

static void     gimp_operation_color_warper_prepare      (GeglOperation       *operation);
static gboolean gimp_operation_color_warper_process      (GeglOperation       *operation,
                                                          void                *in_buf,
                                                          void                *out_buf,
                                                          glong                samples,
                                                          const GeglRectangle *roi,
                                                          gint                 level);


G_DEFINE_TYPE (GimpOperationColorWarper, gimp_operation_color_warper,
               GIMP_TYPE_OPERATION_POINT_FILTER)

#define parent_class gimp_operation_color_warper_parent_class


static void
gimp_operation_color_warper_class_init (GimpOperationColorWarperClass *klass)
{
  GObjectClass                  *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass            *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationPointFilterClass *point_class     = GEGL_OPERATION_POINT_FILTER_CLASS (klass);

  object_class->finalize     = gimp_operation_color_warper_finalize;
  object_class->set_property = gimp_operation_color_warper_set_property;
  object_class->get_property = gimp_operation_color_warper_get_property;

  operation_class->prepare   = gimp_operation_color_warper_prepare;

  point_class->process       = gimp_operation_color_warper_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:color-warper",
                                 "title",       _("Color Warper"),
                                 "categories",  "color",
                                 "description", _("Drag colors to other colors, "
                                                  "on a grid or in the image"),
                                 NULL);

  GIMP_CONFIG_PROP_STRING (object_class, PROP_WARP,
                           "warp",
                           _("Grid"),
                           _("The moved points of the grid, as a text. Dafin "
                             "has the same."),
                           "",
                           GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_operation_color_warper_init (GimpOperationColorWarper *self)
{
}

static void
gimp_operation_color_warper_finalize (GObject *object)
{
  GimpOperationColorWarper *self = GIMP_OPERATION_COLOR_WARPER (object);

  g_clear_pointer (&self->warp,   g_free);
  g_clear_pointer (&self->warper, gimp_color_warper_free);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gimp_operation_color_warper_get_property (GObject    *object,
                                          guint       property_id,
                                          GValue     *value,
                                          GParamSpec *pspec)
{
  GimpOperationColorWarper *self = GIMP_OPERATION_COLOR_WARPER (object);

  switch (property_id)
    {
    case PROP_WARP:
      g_value_set_string (value, self->warp);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_color_warper_set_property (GObject      *object,
                                          guint         property_id,
                                          const GValue *value,
                                          GParamSpec   *pspec)
{
  GimpOperationColorWarper *self = GIMP_OPERATION_COLOR_WARPER (object);

  switch (property_id)
    {
    case PROP_WARP:
      {
        GimpColorWarp warp;

        g_free (self->warp);
        self->warp = g_value_dup_string (value);

        gimp_color_warp_parse (self->warp, &warp);

        g_clear_pointer (&self->warper, gimp_color_warper_free);

        if (! gimp_color_warp_is_identity (&warp))
          self->warper = gimp_color_warper_new (&warp);
      }
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_color_warper_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("R'G'B'A float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static gboolean
gimp_operation_color_warper_process (GeglOperation       *operation,
                                     void                *in_buf,
                                     void                *out_buf,
                                     glong                samples,
                                     const GeglRectangle *roi,
                                     gint                 level)
{
  GimpOperationColorWarper *self = GIMP_OPERATION_COLOR_WARPER (operation);
  const gfloat             *src  = in_buf;
  gfloat                   *dest = out_buf;

  if (dest != src)
    memcpy (dest, src, samples * 4 * sizeof (gfloat));

  if (! self->warper)
    return TRUE;

  while (samples--)
    {
      gdouble  in[3];
      gdouble  out[3];
      gboolean number = TRUE;
      gint     c;

      for (c = 0; c < 3; c++)
        {
          number = number && dest[c] == dest[c];
          in[c]  = CLAMP (dest[c], 0.0f, 1.0f);
        }

      if (dest[3] != 0.0f && number &&
          gimp_color_warper_apply (self->warper, in, out))
        {
          /*  what is brighter than white, or outside of the color space, is
           *  kept on top
           */
          for (c = 0; c < 3; c++)
            dest[c] = out[c] + (dest[c] - in[c]);
        }

      dest += 4;
    }

  return TRUE;
}
