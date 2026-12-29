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

/* gimpoperationtitlestyle.c — Gives a title a finished style.
 *
 * exports: the operation "gimp:title-style"
 * used_by: app/core/gimpimage-titles.c, as an effect of a text layer
 * related: app/operations/gimptitlestyle.c has the math
 * rules:   the name and the properties are saved in XCF files
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 */

#include "config.h"

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <gegl-plugin.h>

#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "operations-types.h"

#include "gimpoperationtitlestyle.h"
#include "gimptitlestyle.h"

#include "gimp-intl.h"


/*  how many to read at once, the height of a tile  */
#define ROWS 128


enum
{
  PROP_0,
  PROP_STYLE,
  PROP_SIZE,
  PROP_MOMENT
};


static void            gimp_operation_title_style_get_property (GObject             *object,
                                                                guint                property_id,
                                                                GValue              *value,
                                                                GParamSpec          *pspec);
static void            gimp_operation_title_style_set_property (GObject             *object,
                                                                guint                property_id,
                                                                const GValue        *value,
                                                                GParamSpec          *pspec);

static void            gimp_operation_title_style_prepare      (GeglOperation       *operation);
static GeglRectangle   gimp_operation_title_style_get_bounds   (GeglOperation       *operation);
static GeglRectangle   gimp_operation_title_style_get_required (GeglOperation       *operation,
                                                                const gchar         *input_pad,
                                                                const GeglRectangle *roi);
static GeglRectangle   gimp_operation_title_style_get_invalid  (GeglOperation       *operation,
                                                                const gchar         *input_pad,
                                                                const GeglRectangle *roi);
static GeglRectangle   gimp_operation_title_style_get_cached   (GeglOperation       *operation,
                                                                const GeglRectangle *roi);
static gboolean        gimp_operation_title_style_process      (GeglOperation       *operation,
                                                                GeglBuffer          *input,
                                                                GeglBuffer          *output,
                                                                const GeglRectangle *roi,
                                                                gint                 level);


G_DEFINE_TYPE (GimpOperationTitleStyle, gimp_operation_title_style,
               GEGL_TYPE_OPERATION_FILTER)


static void
gimp_operation_title_style_class_init (GimpOperationTitleStyleClass *klass)
{
  GObjectClass             *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass       *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationFilterClass *filter_class    = GEGL_OPERATION_FILTER_CLASS (klass);

  object_class->set_property = gimp_operation_title_style_set_property;
  object_class->get_property = gimp_operation_title_style_get_property;

  /*  Otherwise it runs once for every thread, for a strip of the text. But
   *  every strip needs the whole text, and it uses the threads itself.
   */
  operation_class->threaded                  = FALSE;

  operation_class->prepare                   = gimp_operation_title_style_prepare;
  operation_class->get_bounding_box          = gimp_operation_title_style_get_bounds;
  operation_class->get_required_for_output   = gimp_operation_title_style_get_required;
  operation_class->get_invalidated_by_change = gimp_operation_title_style_get_invalid;
  operation_class->get_cached_region         = gimp_operation_title_style_get_cached;

  filter_class->process                      = gimp_operation_title_style_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:title-style",
                                 "title",       _("Title Style"),
                                 "categories",  "light",
                                 "description", _("Outlines, light and depth "
                                                  "for a text"),
                                 NULL);

  GIMP_CONFIG_PROP_INT (object_class, PROP_STYLE,
                        "style",
                        _("Style"),
                        NULL,
                        0, GIMP_TITLE_N_STYLES - 1, GIMP_TITLE_STYLE_CLEAN,
                        GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_SIZE,
                           "size",
                           _("Size"),
                           _("The font size, in pixels"),
                           1.0, 8192.0, 100.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_MOMENT,
                           "moment",
                           _("Moment"),
                           _("Which moment of the motion is shown, for the "
                             "styles that move"),
                           0.0, 1.0, 0.5,
                           GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_operation_title_style_init (GimpOperationTitleStyle *self)
{
}

static void
gimp_operation_title_style_get_property (GObject    *object,
                                         guint       property_id,
                                         GValue     *value,
                                         GParamSpec *pspec)
{
  GimpOperationTitleStyle *self = GIMP_OPERATION_TITLE_STYLE (object);

  switch (property_id)
    {
    case PROP_STYLE:
      g_value_set_int (value, self->style);
      break;

    case PROP_SIZE:
      g_value_set_double (value, self->size);
      break;

    case PROP_MOMENT:
      g_value_set_double (value, self->moment);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_title_style_set_property (GObject      *object,
                                         guint         property_id,
                                         const GValue *value,
                                         GParamSpec   *pspec)
{
  GimpOperationTitleStyle *self = GIMP_OPERATION_TITLE_STYLE (object);

  switch (property_id)
    {
    case PROP_STYLE:
      self->style = g_value_get_int (value);
      break;

    case PROP_SIZE:
      self->size = g_value_get_double (value);
      break;

    case PROP_MOMENT:
      self->moment = g_value_get_double (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_title_style_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("R'G'B'A float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static GeglRectangle
get_input_bounds (GeglOperation *operation)
{
  const GeglRectangle *bounds = gegl_operation_source_get_bounding_box (operation,
                                                                        "input");

  if (! bounds || gegl_rectangle_is_infinite_plane (bounds))
    return *GEGL_RECTANGLE (0, 0, 0, 0);

  return *bounds;
}

static GeglRectangle
gimp_operation_title_style_get_bounds (GeglOperation *operation)
{
  GimpOperationTitleStyle *self   = GIMP_OPERATION_TITLE_STYLE (operation);
  GeglRectangle            rect   = get_input_bounds (operation);
  gint                     margin = gimp_title_style_get_margin (self->style,
                                                                 self->size);

  if (! gegl_rectangle_is_empty (&rect))
    {
      rect.x      -= margin;
      rect.y      -= margin;
      rect.width  += 2 * margin;
      rect.height += 2 * margin;
    }

  return rect;
}

/*  The colors depend on where the text begins and ends  */
static GeglRectangle
gimp_operation_title_style_get_required (GeglOperation       *operation,
                                         const gchar         *input_pad,
                                         const GeglRectangle *roi)
{
  return get_input_bounds (operation);
}

static GeglRectangle
gimp_operation_title_style_get_invalid (GeglOperation       *operation,
                                        const gchar         *input_pad,
                                        const GeglRectangle *roi)
{
  return gimp_operation_title_style_get_bounds (operation);
}

static GeglRectangle
gimp_operation_title_style_get_cached (GeglOperation       *operation,
                                       const GeglRectangle *roi)
{
  return gimp_operation_title_style_get_bounds (operation);
}

static gboolean
gimp_operation_title_style_process (GeglOperation       *operation,
                                    GeglBuffer          *input,
                                    GeglBuffer          *output,
                                    const GeglRectangle *roi,
                                    gint                 level)
{
  GimpOperationTitleStyle *self   = GIMP_OPERATION_TITLE_STYLE (operation);
  const Babl              *format = gegl_operation_get_format (operation, "output");
  GeglRectangle            bounds = get_input_bounds (operation);
  GeglRectangle            text   = { 0, 0, -1, -1 };
  gint                     margin = gimp_title_style_get_margin (self->style,
                                                                 self->size);
  gfloat                  *pixels;
  gint                     x1, y1, x2, y2;
  gint                     x, y;

  gegl_buffer_clear (output, roi);

  if (gegl_rectangle_is_empty (&bounds))
    return TRUE;

  /*  The layer is often a lot larger than the text. Another format than the one
   *  it has would take longer than all the rest.
   */
  x1 = bounds.width;
  y1 = bounds.height;
  x2 = y2 = -1;
  pixels = g_new (gfloat, (gsize) bounds.width * ROWS * 4);

  for (y = 0; y < bounds.height; y += ROWS)
    {
      gint          n = MIN (ROWS, bounds.height - y);
      const gfloat *p = pixels;
      gint          row;

      gegl_buffer_get (input,
                       GEGL_RECTANGLE (bounds.x, bounds.y + y, bounds.width, n),
                       1.0, format, pixels,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (row = y; row < y + n; row++)
        for (x = 0; x < bounds.width; x++, p += 4)
          if (p[3] > 0.0f)
            {
              x1 = MIN (x1, x);
              x2 = MAX (x2, x);
              y1 = MIN (y1, row);
              y2 = row;
            }
    }

  g_free (pixels);

  if (x2 < 0)
    return TRUE;

  text.x      = bounds.x + x1 - margin;
  text.y      = bounds.y + y1 - margin;
  text.width  = x2 - x1 + 1 + 2 * margin;
  text.height = y2 - y1 + 1 + 2 * margin;

  pixels = g_new (gfloat, (gsize) text.width * text.height * 4);

  gegl_buffer_get (input, &text, 1.0, format, pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  gimp_title_style_render (self->style, self->size, self->moment, pixels,
                           text.width, text.height);

  gegl_buffer_set (output, &text, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);

  g_free (pixels);

  return TRUE;
}
