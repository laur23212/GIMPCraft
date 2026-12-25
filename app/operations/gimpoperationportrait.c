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

/* gimpoperationportrait.c — Smooth skin, white teeth, color for lips and hair.
 *
 * exports: GimpOperationPortrait, "gimp:portrait"
 * used_by: app/operations/gimp-operations.c, app/core/gimpimage-photo-jobs.c
 * related: app/operations/gimpportrait.h has the math
 * rules:   changes the whole photo, the mask of the layer decides where
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | portrait jobs | created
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

#include "gimpoperationportrait.h"
#include "gimpportrait.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_JOB,
  PROP_RADIUS,
  PROP_STRENGTH,
  PROP_COLOR
};


static void            gimp_operation_portrait_finalize      (GObject             *object);
static void            gimp_operation_portrait_get_property  (GObject             *object,
                                                              guint                property_id,
                                                              GValue              *value,
                                                              GParamSpec          *pspec);
static void            gimp_operation_portrait_set_property  (GObject             *object,
                                                              guint                property_id,
                                                              const GValue        *value,
                                                              GParamSpec          *pspec);

static void            gimp_operation_portrait_prepare       (GeglOperation       *operation);
static GeglRectangle   gimp_operation_portrait_get_required  (GeglOperation       *operation,
                                                              const gchar         *input_pad,
                                                              const GeglRectangle *roi);
static GeglRectangle   gimp_operation_portrait_get_invalid   (GeglOperation       *operation,
                                                              const gchar         *input_pad,
                                                              const GeglRectangle *roi);
static GeglRectangle   gimp_operation_portrait_get_cached    (GeglOperation       *operation,
                                                              const GeglRectangle *roi);
static gboolean        gimp_operation_portrait_process       (GeglOperation       *operation,
                                                              GeglBuffer          *input,
                                                              GeglBuffer          *output,
                                                              const GeglRectangle *roi,
                                                              gint                 level);


G_DEFINE_TYPE (GimpOperationPortrait, gimp_operation_portrait,
               GEGL_TYPE_OPERATION_FILTER)

#define parent_class gimp_operation_portrait_parent_class


static void
gimp_operation_portrait_class_init (GimpOperationPortraitClass *klass)
{
  GObjectClass             *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass       *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationFilterClass *filter_class    = GEGL_OPERATION_FILTER_CLASS (klass);
  GeglColor                *red             = gegl_color_new ("#b5303c");

  object_class->finalize     = gimp_operation_portrait_finalize;
  object_class->set_property = gimp_operation_portrait_set_property;
  object_class->get_property = gimp_operation_portrait_get_property;

  operation_class->prepare                   = gimp_operation_portrait_prepare;
  operation_class->get_required_for_output   = gimp_operation_portrait_get_required;
  operation_class->get_invalidated_by_change = gimp_operation_portrait_get_invalid;
  operation_class->get_cached_region         = gimp_operation_portrait_get_cached;

  filter_class->process      = gimp_operation_portrait_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:portrait",
                                 "title",       _("Portrait"),
                                 "categories",  "color",
                                 "description", _("Smooth skin, whiter teeth "
                                                  "and makeup"),
                                 NULL);

  GIMP_CONFIG_PROP_INT (object_class, PROP_JOB,
                        "job",
                        _("Job"),
                        _("What to improve"),
                        0, GIMP_PORTRAIT_N_JOBS - 1, GIMP_PORTRAIT_SMOOTH_SKIN,
                        GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_INT (object_class, PROP_RADIUS,
                        "radius",
                        _("Size"),
                        _("How large the spots are, in pixels"),
                        1, 200, 6,
                        GIMP_PARAM_STATIC_STRINGS);

  /*  files of older versions don't have it, and have to look like before  */
  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_STRENGTH,
                           "strength",
                           _("Strength"),
                           _("More than 1 only makes a difference for dark circles"),
                           0.0, 2.0, 1.0,
                           GIMP_PARAM_STATIC_STRINGS);

  g_object_class_install_property (object_class, PROP_COLOR,
                                   gimp_param_spec_color ("color",
                                                          _("Color"),
                                                          _("The color for lips, "
                                                            "cheeks and hair"),
                                                          FALSE, red,
                                                          GIMP_CONFIG_PARAM_FLAGS |
                                                          G_PARAM_CONSTRUCT));

  g_object_unref (red);
}

static void
gimp_operation_portrait_init (GimpOperationPortrait *self)
{
}

static void
gimp_operation_portrait_finalize (GObject *object)
{
  GimpOperationPortrait *self = GIMP_OPERATION_PORTRAIT (object);

  g_clear_object (&self->color);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gimp_operation_portrait_get_property (GObject    *object,
                                      guint       property_id,
                                      GValue     *value,
                                      GParamSpec *pspec)
{
  GimpOperationPortrait *self = GIMP_OPERATION_PORTRAIT (object);

  switch (property_id)
    {
    case PROP_JOB:
      g_value_set_int (value, self->job);
      break;

    case PROP_RADIUS:
      g_value_set_int (value, self->radius);
      break;

    case PROP_STRENGTH:
      g_value_set_double (value, self->strength);
      break;

    case PROP_COLOR:
      g_value_set_object (value, self->color);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_portrait_set_property (GObject      *object,
                                      guint         property_id,
                                      const GValue *value,
                                      GParamSpec   *pspec)
{
  GimpOperationPortrait *self = GIMP_OPERATION_PORTRAIT (object);

  switch (property_id)
    {
    case PROP_JOB:
      self->job = g_value_get_int (value);
      break;

    case PROP_RADIUS:
      self->radius = g_value_get_int (value);
      break;

    case PROP_STRENGTH:
      self->strength = g_value_get_double (value);
      break;

    case PROP_COLOR:
      g_clear_object (&self->color);
      if (g_value_get_object (value))
        self->color = gegl_color_duplicate (g_value_get_object (value));
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_portrait_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("CIE Lab alpha float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static GeglRectangle
grow (GeglOperation       *operation,
      const GeglRectangle *roi)
{
  GimpOperationPortrait *self   = GIMP_OPERATION_PORTRAIT (operation);
  const GeglRectangle   *bounds = gegl_operation_source_get_bounding_box (operation,
                                                                          "input");
  gint                   margin = gimp_portrait_get_margin (self->job,
                                                            self->radius);
  gint                   scale  = gimp_portrait_get_scale (self->radius);
  GeglRectangle          rect   = *roi;

  rect.x      -= margin;
  rect.y      -= margin;
  rect.width  += 2 * margin;
  rect.height += 2 * margin;

  gegl_rectangle_align (&rect, &rect,
                        GEGL_RECTANGLE (bounds ? bounds->x : 0,
                                        bounds ? bounds->y : 0, scale, scale),
                        GEGL_RECTANGLE_ALIGNMENT_SUPERSET);

  if (bounds)
    gegl_rectangle_intersect (&rect, &rect, bounds);

  return rect;
}

static GeglRectangle
gimp_operation_portrait_get_required (GeglOperation       *operation,
                                      const gchar         *input_pad,
                                      const GeglRectangle *roi)
{
  return grow (operation, roi);
}

static GeglRectangle
gimp_operation_portrait_get_invalid (GeglOperation       *operation,
                                     const gchar         *input_pad,
                                     const GeglRectangle *roi)
{
  return grow (operation, roi);
}

/*  Most of the work is in the margin, so small pieces, as they are needed for
 *  the screen, would take many times longer than some large ones which are kept
 */
static GeglRectangle
gimp_operation_portrait_get_cached (GeglOperation       *operation,
                                    const GeglRectangle *roi)
{
  GimpOperationPortrait *self   = GIMP_OPERATION_PORTRAIT (operation);
  const GeglRectangle   *bounds = gegl_operation_source_get_bounding_box (operation,
                                                                          "input");
  gint                   size   = 2 * gimp_portrait_get_margin (self->job,
                                                                self->radius);
  GeglRectangle          rect;

  size = CLAMP ((size + 63) / 64 * 64, 512, 1024);
  gegl_rectangle_align (&rect, roi, GEGL_RECTANGLE (0, 0, size, size),
                        GEGL_RECTANGLE_ALIGNMENT_SUPERSET);

  if (bounds)
    gegl_rectangle_intersect (&rect, &rect, bounds);

  return rect;
}

static gboolean
gimp_operation_portrait_process (GeglOperation       *operation,
                                 GeglBuffer          *input,
                                 GeglBuffer          *output,
                                 const GeglRectangle *roi,
                                 gint                 level)
{
  GimpOperationPortrait *self   = GIMP_OPERATION_PORTRAIT (operation);
  const Babl            *format = gegl_operation_get_format (operation, "output");
  GeglRectangle          rect   = grow (operation, roi);
  GeglRectangle          visible;
  gfloat                 color[4] = { 50.0f, 0.0f, 0.0f, 1.0f };
  gfloat                *pixels;
  gfloat                *planes;
  gsize                  n;
  gsize                  i;
  gint                   x, y;

  if (! gegl_rectangle_intersect (&visible, roi, &rect))
    return TRUE;

  n      = (gsize) rect.width * rect.height;
  pixels = g_new (gfloat, n * 4);
  planes = g_new (gfloat, n * 3);

  gegl_buffer_get (input, &rect, 1.0, format, pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  for (i = 0; i < n; i++)
    {
      planes[i]         = pixels[4 * i];
      planes[i + n]     = pixels[4 * i + 1];
      planes[i + 2 * n] = pixels[4 * i + 2];
    }

  if (self->color)
    gegl_color_get_pixel (self->color, babl_format ("CIE Lab alpha float"),
                          color);

  gimp_portrait_process (planes, rect.width, rect.height,
                         visible.x - rect.x, visible.y - rect.y,
                         visible.width, visible.height,
                         self->job, self->radius, self->strength, color);

  /*  without the margin, and packed  */
  for (y = 0; y < visible.height; y++)
    {
      gsize   s = ((gsize) (y + visible.y - rect.y) * rect.width +
                   visible.x - rect.x);
      gfloat *d = pixels + (gsize) y * visible.width * 4;

      for (x = 0; x < visible.width; x++, s++, d += 4)
        {
          gfloat alpha = pixels[4 * s + 3];

          d[0] = planes[s];
          d[1] = planes[s + n];
          d[2] = planes[s + 2 * n];
          d[3] = alpha;
        }
    }

  gegl_buffer_set (output, &visible, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);

  g_free (planes);
  g_free (pixels);

  return TRUE;
}
