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

/* gimpoperationlightcolor.c — All of the basic light and color settings at once.
 *
 * exports: the operation "gimp:light-color"
 * used_by: app/operations/gimp-operations.c, app/actions/layers-actions.c,
 *          app/core/gimpimage-auto-edit.c
 * related: app/operations/gimplightcolor.c has the math
 * rules:   the names of the properties are saved in XCF files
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

#include "gimpoperationlightcolor.h"

#include "gimp-intl.h"


static void            gimp_operation_light_color_get_property (GObject             *object,
                                                                guint                property_id,
                                                                GValue              *value,
                                                                GParamSpec          *pspec);
static void            gimp_operation_light_color_set_property (GObject             *object,
                                                                guint                property_id,
                                                                const GValue        *value,
                                                                GParamSpec          *pspec);

static void            gimp_operation_light_color_prepare      (GeglOperation       *operation);
static GeglRectangle   gimp_operation_light_color_get_required (GeglOperation       *operation,
                                                                const gchar         *input_pad,
                                                                const GeglRectangle *roi);
static GeglRectangle   gimp_operation_light_color_get_invalid  (GeglOperation       *operation,
                                                                const gchar         *input_pad,
                                                                const GeglRectangle *roi);
static GeglRectangle   gimp_operation_light_color_get_cached   (GeglOperation       *operation,
                                                                const GeglRectangle *roi);
static gboolean        gimp_operation_light_color_process      (GeglOperation       *operation,
                                                                GeglBuffer          *input,
                                                                GeglBuffer          *output,
                                                                const GeglRectangle *roi,
                                                                gint                 level);


G_DEFINE_TYPE (GimpOperationLightColor, gimp_operation_light_color,
               GEGL_TYPE_OPERATION_FILTER)


static void
gimp_operation_light_color_class_init (GimpOperationLightColorClass *klass)
{
  GObjectClass             *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass       *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationFilterClass *filter_class    = GEGL_OPERATION_FILTER_CLASS (klass);
  const struct
  {
    const gchar *nick;
    const gchar *blurb;
  }
  texts[GIMP_LIGHT_N_VALUES] =
  {
    { _("Exposure"),    _("How light the photo is, in stops") },
    { _("Contrast"),    _("Lighter lights and darker shadows") },
    { _("Highlights"),  _("Less brings back bright skies") },
    { _("Shadows"),     _("More shows what is hidden in the dark") },
    { _("Whites"),      _("Where white begins") },
    { _("Blacks"),      _("Where black begins") },
    { _("Temperature"), _("From blue to golden") },
    { _("Tint"),        _("From green to magenta") },
    { _("Vibrance"),    _("Stronger pale colors, skin stays natural") },
    { _("Saturation"),  _("How strong all colors are") },
    { _("Clarity"),     _("Contrast of small areas. Less makes skin soft") },
    { _("Dehaze"),      _("Takes haze and fog away, or adds it") },
    { _("Even Light"),  _("Makes the light the same everywhere. For photos of "
                          "paper, walls and paintings") }
  };
  gint i;

  object_class->set_property = gimp_operation_light_color_set_property;
  object_class->get_property = gimp_operation_light_color_get_property;

  operation_class->prepare                   = gimp_operation_light_color_prepare;
  operation_class->get_required_for_output   = gimp_operation_light_color_get_required;
  operation_class->get_invalidated_by_change = gimp_operation_light_color_get_invalid;
  operation_class->get_cached_region         = gimp_operation_light_color_get_cached;

  filter_class->process      = gimp_operation_light_color_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:light-color",
                                 "title",       _("Light & Color"),
                                 "categories",  "color",
                                 "description", _("Exposure, highlights, shadows, "
                                                  "white balance, clarity, haze "
                                                  "and more in one place"),
                                 NULL);

  for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
    {
      gdouble limit = gimp_light_color_get_limit (i);

      GIMP_CONFIG_PROP_DOUBLE (object_class, i + 1,
                               gimp_light_color_get_name (i),
                               texts[i].nick, texts[i].blurb,
                               i == GIMP_LIGHT_EVEN ? 0.0 : -limit, limit,
                               0.0, 0);
    }
}

static void
gimp_operation_light_color_init (GimpOperationLightColor *self)
{
}

static void
gimp_operation_light_color_get_property (GObject    *object,
                                         guint       property_id,
                                         GValue     *value,
                                         GParamSpec *pspec)
{
  GimpOperationLightColor *self = GIMP_OPERATION_LIGHT_COLOR (object);

  if (property_id >= 1 && property_id <= GIMP_LIGHT_N_VALUES)
    g_value_set_double (value, self->values.v[property_id - 1]);
  else
    G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
}

static void
gimp_operation_light_color_set_property (GObject      *object,
                                         guint         property_id,
                                         const GValue *value,
                                         GParamSpec   *pspec)
{
  GimpOperationLightColor *self = GIMP_OPERATION_LIGHT_COLOR (object);

  if (property_id >= 1 && property_id <= GIMP_LIGHT_N_VALUES)
    self->values.v[property_id - 1] = g_value_get_double (value);
  else
    G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
}

static void
gimp_operation_light_color_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("R'G'B'A float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

/*  How large the photo is, not only the part that is needed  */
static GeglRectangle
get_photo (GeglOperation *operation)
{
  const GeglRectangle *bounds = gegl_operation_source_get_bounding_box (operation,
                                                                        "input");

  if (! bounds || gegl_rectangle_is_infinite_plane (bounds))
    return *GEGL_RECTANGLE (0, 0, 1000, 1000);

  return *bounds;
}

static gint
get_margin (GeglOperation *operation)
{
  GimpOperationLightColor *self  = GIMP_OPERATION_LIGHT_COLOR (operation);
  GeglRectangle            photo = get_photo (operation);

  return gimp_light_color_get_margin (&self->values, photo.width, photo.height);
}

static GeglRectangle
grow (GeglOperation       *operation,
      const GeglRectangle *roi)
{
  const GeglRectangle *bounds = gegl_operation_source_get_bounding_box (operation,
                                                                        "input");
  gint                 margin = get_margin (operation);
  GeglRectangle        rect   = *roi;

  rect.x      -= margin;
  rect.y      -= margin;
  rect.width  += 2 * margin;
  rect.height += 2 * margin;

  if (bounds)
    gegl_rectangle_intersect (&rect, &rect, bounds);

  return rect;
}

static GeglRectangle
gimp_operation_light_color_get_required (GeglOperation       *operation,
                                         const gchar         *input_pad,
                                         const GeglRectangle *roi)
{
  return grow (operation, roi);
}

static GeglRectangle
gimp_operation_light_color_get_invalid (GeglOperation       *operation,
                                        const gchar         *input_pad,
                                        const GeglRectangle *roi)
{
  return grow (operation, roi);
}

/*  Small pieces would mostly calculate their margins  */
static GeglRectangle
gimp_operation_light_color_get_cached (GeglOperation       *operation,
                                       const GeglRectangle *roi)
{
  const GeglRectangle *bounds = gegl_operation_source_get_bounding_box (operation,
                                                                        "input");
  GeglRectangle        rect   = *roi;
  gint                 margin = get_margin (operation);

  if (margin > 0)
    {
      gint size = CLAMP ((2 * margin + 63) / 64 * 64, 512, 1024);

      gegl_rectangle_align (&rect, roi, GEGL_RECTANGLE (0, 0, size, size),
                            GEGL_RECTANGLE_ALIGNMENT_SUPERSET);
      if (bounds)
        gegl_rectangle_intersect (&rect, &rect, bounds);
    }

  return rect;
}

static gboolean
gimp_operation_light_color_process (GeglOperation       *operation,
                                    GeglBuffer          *input,
                                    GeglBuffer          *output,
                                    const GeglRectangle *roi,
                                    gint                 level)
{
  GimpOperationLightColor *self   = GIMP_OPERATION_LIGHT_COLOR (operation);
  const Babl              *format = gegl_operation_get_format (operation, "output");
  GeglRectangle            photo  = get_photo (operation);
  GeglRectangle            rect   = grow (operation, roi);
  GeglRectangle            visible;
  gfloat                  *pixels;

  if (! gegl_rectangle_intersect (&visible, roi, &rect))
    return TRUE;

  pixels = g_new (gfloat, (gsize) rect.width * rect.height * 4);

  gegl_buffer_get (input, &rect, 1.0, format, pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  gimp_light_color_apply (&self->values, photo.width, photo.height,
                          pixels, rect.width, rect.height);

  gegl_buffer_set (output, &visible, 0, format,
                   pixels + 4 * ((gsize) (visible.y - rect.y) * rect.width +
                                 visible.x - rect.x),
                   rect.width * 4 * sizeof (gfloat));

  g_free (pixels);

  return TRUE;
}
