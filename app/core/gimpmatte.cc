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

/* gimpmatte.cc — Takes the old background out of soft edges.
 *
 * exports: gimp_matte_remember(), gimp_matte_clean_colors()
 * used_by: app/dialogs/select-subject.c, app/actions/layers-commands.c
 * rules:   only changes pixels whose selection still is what was remembered: the
 *          user wants to keep the colors where a selection was feathered
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | created
 */

/*  A half transparent hair has the color of what was behind it as well, which
 *  gives a halo in front of something else. The color of the hair alone comes
 *  from the averages of the subject and of the background around it:
 *
 *    M. Forte, "Approximate Fast Foreground Colour Estimation", ICIP 2021.
 */

#include "config.h"

#include <math.h>

#include <vector>

#include <gegl.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

extern "C"
{
#include "core-types.h"

#include "gimpmatte.h"
#include "gimppickable.h"
}


#define MATTE_KEY      "gimpcraft-matte"
#define CLEANED_KEY    "gimpcraft-matte-cleaned"
#define EDGES_KEY      "gimpcraft-matte-edges"
#define WORKING_SIZE   1536    /* of the image which the averages come from */
#define WIDE_RADIUS    90
#define NARROW_RADIUS  6
#define TOLERANCE      0.01f
#define STRIP_HEIGHT   64


typedef std::vector<gfloat> FloatVector;

/*  Other files have types with the same names, the linker must not mix them  */
namespace
{

/*  The colors of something see-through  */
struct Plate
{
  GeglBuffer *buffer;
  gint        x;        /*  where it is in the image  */
  gint        y;
};

}

static void
plate_free (gpointer data)
{
  Plate *plate = (Plate *) data;

  g_object_unref (plate->buffer);
  delete plate;
}


/*  Averages in a square, with zero outside of the plane: only quotients of two
 *  of these are used.
 */
static void
box_sum (FloatVector &plane,
         gint         width,
         gint         height,
         gint         radius)
{
  FloatVector line;

  for (gint pass = 0; pass < 2; pass++)
    {
      const gint  length = pass ? height : width;
      const gint  lines  = pass ? width  : height;
      const gsize stride = pass ? width  : 1;

      line.resize (length);

      for (gint l = 0; l < lines; l++)
        {
          gfloat  *p   = &plane[pass ? (gsize) l : (gsize) l * width];
          gdouble  sum = 0.0;

          for (gint i = 0; i < length; i++)
            line[i] = p[i * stride];

          for (gint i = 0; i < MIN (radius, length); i++)
            sum += line[i];

          for (gint i = 0; i < length; i++)
            {
              if (i + radius < length)
                sum += line[i + radius];

              p[i * stride] = MAX (0.0, sum) / (2 * radius + 1);

              if (i - radius >= 0)
                sum -= line[i - radius];
            }
        }
    }
}

/*  Averages of the colors where @weight is high. Where it is zero all around,
 *  the result stays what it was.
 */
static void
weighted_mean (FloatVector       *colors,
               const FloatVector &weight,
               gint               width,
               gint               height,
               gint               radius)
{
  FloatVector total = weight;

  box_sum (total, width, height, radius);

  for (gint c = 0; c < 3; c++)
    {
      FloatVector sum (weight.size ());

      for (gsize i = 0; i < sum.size (); i++)
        sum[i] = colors[c][i] * weight[i];

      box_sum (sum, width, height, radius);

      for (gsize i = 0; i < sum.size (); i++)
        if (total[i] > 1e-5f)
          colors[c][i] = sum[i] / total[i];
    }
}

/*  the color of the subject alone  */
static inline gfloat
unmix (gfloat color,
       gfloat alpha,
       gfloat subject,
       gfloat background)
{
  gfloat value = subject + alpha * (color - alpha * subject -
                                    (1.0f - alpha) * background);

  return CLAMP (value, 0.0f, 1.0f);
}


/*  public functions  */

/**
 * gimp_matte_remember:
 * @selection: the selection of an image
 * @edges:     %FALSE if the user made the edges soft or moved them. Only what is
 *             in @cleaned changes its colors then
 * @cleaned:   (nullable): the colors of the subject alone, where they are known
 *             already and its alpha is not zero
 * @cleaned_x: where @cleaned is in the image
 * @cleaned_y: where @cleaned is in the image
 *
 * Tells that the selection, as it is now, is how much of each pixel belongs to
 * the subject.
 **/
void
gimp_matte_remember (GimpChannel *selection,
                     gboolean     edges,
                     GeglBuffer  *cleaned,
                     gint         cleaned_x,
                     gint         cleaned_y)
{
  g_return_if_fail (GIMP_IS_PICKABLE (selection));
  g_return_if_fail (cleaned == NULL || GEGL_IS_BUFFER (cleaned));

  /*  copies of buffers share what is not changed  */
  g_object_set_data_full (G_OBJECT (selection), MATTE_KEY,
                          gegl_buffer_dup (gimp_pickable_get_buffer (GIMP_PICKABLE (selection))),
                          g_object_unref);
  g_object_set_data (G_OBJECT (selection), EDGES_KEY, GINT_TO_POINTER (edges));

  if (cleaned)
    g_object_set_data_full (G_OBJECT (selection), CLEANED_KEY,
                            new Plate { (GeglBuffer *) g_object_ref (cleaned),
                                        cleaned_x, cleaned_y },
                            plate_free);
  else
    g_object_set_data (G_OBJECT (selection), CLEANED_KEY, NULL);
}

/**
 * gimp_matte_clean_colors:
 * @selection: the selection that @cutout was made with
 * @source:    the layer, as it was before
 * @source_x:  where the layer is in the image
 * @source_y:  where the layer is in the image
 * @cutout:    what was copied from it, its colors get changed
 * @cutout_x:  where @cutout is in the image
 * @cutout_y:  where @cutout is in the image
 *
 * Replaces the colors along soft edges by the ones of the subject alone. Does
 * nothing if the selection did not come from gimp_matte_remember().
 **/
void
gimp_matte_clean_colors (GimpChannel *selection,
                         GeglBuffer  *source,
                         gint         source_x,
                         gint         source_y,
                         GeglBuffer  *cutout,
                         gint         cutout_x,
                         gint         cutout_y)
{
  GeglBuffer    *matte;
  Plate         *plate;
  gboolean       edges;
  GeglBuffer    *selected;
  GeglRectangle  area;
  GeglRectangle  reduced;
  gdouble        scale;
  gint           width;
  gint           height;
  FloatVector    subject[3];
  FloatVector    background[3];

  g_return_if_fail (GIMP_IS_PICKABLE (selection));
  g_return_if_fail (GEGL_IS_BUFFER (source));
  g_return_if_fail (GEGL_IS_BUFFER (cutout));

  matte = (GeglBuffer *) g_object_get_data (G_OBJECT (selection), MATTE_KEY);

  plate = (Plate *) g_object_get_data (G_OBJECT (selection), CLEANED_KEY);
  edges = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (selection), EDGES_KEY));

  if (! matte ||
      babl_format_is_palette (gegl_buffer_get_format (cutout)) ||
      ! babl_format_has_alpha (gegl_buffer_get_format (cutout)))
    return;

  selected = gimp_pickable_get_buffer (GIMP_PICKABLE (selection));

  if (! gegl_rectangle_equal (gegl_buffer_get_extent (matte),
                              gegl_buffer_get_extent (selected)))
    return;

  const Babl *mask_format  = babl_format ("Y float");
  const Babl *color_format =
    babl_format_with_space ("R'G'B'A float",
                            gegl_buffer_get_format (cutout));

  area = *gegl_buffer_get_extent (cutout);

  /*  the averages do not need every pixel  */
  scale = MIN (1.0, (gdouble) WORKING_SIZE / MAX (area.width, area.height));

  width  = MAX (1, ROUND (area.width  * scale));
  height = MAX (1, ROUND (area.height * scale));

  const gsize n = (gsize) width * height;

  {
    FloatVector pixels (n * 4);
    FloatVector alpha (n);
    FloatVector weight (n);
    FloatVector rest (n);

    reduced.width  = width;
    reduced.height = height;

    reduced.x = floor ((area.x + cutout_x - source_x) * scale);
    reduced.y = floor ((area.y + cutout_y - source_y) * scale);
    gegl_buffer_get (source, &reduced, scale, color_format, pixels.data (),
                     GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

    reduced.x = floor ((area.x + cutout_x) * scale);
    reduced.y = floor ((area.y + cutout_y) * scale);
    gegl_buffer_get (selected, &reduced, scale, mask_format, alpha.data (),
                     GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

    for (gsize i = 0; i < n; i++)
      {
        const gfloat opacity = CLAMP (pixels[4 * i + 3], 0.0f, 1.0f);

        const gfloat a       = alpha[i];
        const gfloat b       = 1.0f - a;

        /*  mostly from pixels which are not mixed much themselves  */
        weight[i] = a * a * a * opacity;
        rest[i]   = b * b * b * opacity;
      }

    for (gint c = 0; c < 3; c++)
      {
        subject[c].resize (n);

        for (gsize i = 0; i < n; i++)
          subject[c][i] = CLAMP (pixels[4 * i + c], 0.0f, 1.0f);

        background[c] = subject[c];
      }

    weighted_mean (subject,    weight, width, height, WIDE_RADIUS);
    weighted_mean (background, rest,   width, height, WIDE_RADIUS);

    for (gint c = 0; c < 3; c++)
      for (gsize i = 0; i < n; i++)
        subject[c][i] = unmix (CLAMP (pixels[4 * i + c], 0.0f, 1.0f), alpha[i],
                               subject[c][i], background[c][i]);

    weighted_mean (subject,    weight, width, height, NARROW_RADIUS);
    weighted_mean (background, rest,   width, height, NARROW_RADIUS);
  }

  for (gint top = 0; top < area.height; top += STRIP_HEIGHT)
    {
      const gint    rows  = MIN (STRIP_HEIGHT, area.height - top);
      const gsize   size  = (gsize) area.width * rows;
      GeglRectangle strip = { area.x, area.y + top, area.width, rows };
      GeglRectangle on_image = { strip.x + cutout_x, strip.y + cutout_y,
                                 strip.width, strip.height };
      FloatVector   now (size);
      FloatVector   before (size);
      FloatVector   pixels;
      FloatVector   cleaned;
      gboolean      soft = FALSE;

      gegl_buffer_get (selected, &on_image, 1.0, mask_format, now.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      gegl_buffer_get (matte, &on_image, 1.0, mask_format, before.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gsize i = 0; i < size && ! soft; i++)
        soft = now[i] > 0.0f && now[i] < 1.0f;

      if (! soft)
        continue;

      pixels.resize (4 * size);
      gegl_buffer_get (cutout, &strip, 1.0, color_format, pixels.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      if (plate)
        {
          GeglRectangle on_plate = { on_image.x - plate->x,
                                     on_image.y - plate->y,
                                     strip.width, strip.height };

          cleaned.resize (4 * size);

          gegl_buffer_get (plate->buffer, &on_plate, 1.0, color_format,
                           cleaned.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
        }

      for (gint y = 0; y < rows; y++)
        {
          const gdouble sy = CLAMP ((top + y + 0.5) * height / area.height - 0.5,
                                    0.0, height - 1.0);
          const gint    y0 = sy;
          const gint    y1 = MIN (y0 + 1, height - 1);
          const gfloat  fy = sy - y0;

          for (gint x = 0; x < area.width; x++)
            {
              const gsize i = (gsize) y * area.width + x;

              if (now[i] <= 0.0f || now[i] >= 1.0f ||
                  fabsf (now[i] - before[i]) > TOLERANCE)
                continue;

              /*  the averages are for edges, and don't know what is behind a
               *  whole piece of cloth
               */
              if (plate && cleaned[4 * i + 3] > 0.0f)
                {
                  for (gint c = 0; c < 3; c++)
                    pixels[4 * i + c] = cleaned[4 * i + c];
                  continue;
                }

              if (! edges)
                continue;

              const gdouble sx = CLAMP ((x + 0.5) * width / area.width - 0.5,
                                        0.0, width - 1.0);
              const gint    x0 = sx;
              const gint    x1 = MIN (x0 + 1, width - 1);
              const gfloat  fx = sx - x0;

              auto sample = [&] (const FloatVector &plane) -> gfloat
                {
                  const gfloat *a = &plane[(gsize) y0 * width];
                  const gfloat *b = &plane[(gsize) y1 * width];

                  return ((1 - fy) * ((1 - fx) * a[x0] + fx * a[x1]) +
                          fy       * ((1 - fx) * b[x0] + fx * b[x1]));
                };

              for (gint c = 0; c < 3; c++)
                pixels[4 * i + c] = unmix (pixels[4 * i + c], now[i],
                                           sample (subject[c]),
                                           sample (background[c]));
            }
        }

      gegl_buffer_set (cutout, &strip, 0, color_format, pixels.data (),
                       GEGL_AUTO_ROWSTRIDE);
    }
}
