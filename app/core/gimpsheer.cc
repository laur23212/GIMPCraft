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

/* gimpsheer.cc — How much a thin cloth covers of what is behind it.
 *
 * exports: gimp_sheer_refine_mask()
 * used_by: app/dialogs/refine-edge-dialog.c, app/tests/test-sheer.c
 * related: app/core/gimpmatte.cc — puts the colors from here into the cutout
 * rules:   mixes in linear light, like layers do. Otherwise the old background
 *          would not come back when the cutout is put on it
 *          runs on the main thread for each preview: keep it fast
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | see-through | created
 */

/*  Thin cloth lets the background through all over, so that its edges tell
 *  nothing. But each of its pixels is a mix of two colors: the one of the
 *  background, which can be seen next to the cloth, and the one of the cloth
 *  where it is thickest. How far a pixel is on the way from one to the other is
 *  how much of it is cloth.
 *
 *  That only works in front of a plain background.
 */

#include "config.h"

#include <math.h>

#include <algorithm>
#include <vector>

#include <gegl.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

extern "C"
{
#include "core-types.h"

#include "gimpsheer.h"
}


#define WORKING_SIZE   384     /* of the image which the background is from   */
#define MIN_MARGIN     64      /* where to look for the background            */
#define IS_BACKGROUND  0.02f   /* selected less than this                     */
#define N_SAMPLES      100000
#define THICKEST       0.85    /* these pixels show the cloth alone           */
#define NOISE_LINE     0.03f   /* less cloth than this is noise               */
#define NOISE_COLOR    0.05f   /* ... if its color is not further off         */
#define MIN_ALPHA      0.05f
#define OTHER_COLOR    0.06f   /* something else than cloth, not see-through  */


typedef std::vector<gfloat> FloatVector;

/*  Other files have types with the same names, the linker must not mix them  */
namespace
{

struct Color
{
  gfloat c[3];
};

}


static inline gfloat
to_perceptual (gfloat value)
{
  value = CLAMP (value, 0.0f, 1.0f);

  return (value <= 0.0031308f ?
          value * 12.92f : 1.055f * powf (value, 1.0f / 2.4f) - 0.055f);
}

/*  how different they look  */
static inline gfloat
distance (const gfloat *a,
          const gfloat *b)
{
  gfloat sum = 0.0f;

  for (gint c = 0; c < 3; c++)
    {
      const gfloat d = to_perceptual (a[c]) - to_perceptual (b[c]);

      sum += d * d;
    }

  return sqrtf (sum);
}

/*  The box around what is painted. FALSE if there is nothing  */
static gboolean
get_painted_area (GeglBuffer          *painted,
                  const GeglRectangle *extent,
                  GeglRectangle       *area)
{
  std::vector<guint8> row (extent->width);
  gint                x1 = G_MAXINT;
  gint                y1 = G_MAXINT;
  gint                x2 = G_MININT;
  gint                y2 = G_MININT;

  for (gint y = extent->y; y < extent->y + extent->height; y++)
    {
      gegl_buffer_get (painted,
                       GEGL_RECTANGLE (extent->x, y, extent->width, 1), 1.0,
                       babl_format ("Y u8"), row.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint x = 0; x < extent->width; x++)
        if (row[x])
          {
            x1 = MIN (x1, extent->x + x);
            x2 = MAX (x2, extent->x + x + 1);
            y1 = MIN (y1, y);
            y2 = MAX (y2, y + 1);
          }
    }

  if (x1 > x2)
    return FALSE;

  gegl_rectangle_set (area, x1, y1, x2 - x1, y2 - y1);

  return TRUE;
}

/*  Averages in a square, twice, which is almost round  */
static void
blur (FloatVector &plane,
      gint         width,
      gint         height,
      gint         radius)
{
  FloatVector line;

  for (gint pass = 0; pass < 4; pass++)
    {
      const gint  length = pass % 2 ? height : width;
      const gint  lines  = pass % 2 ? width  : height;
      const gsize stride = pass % 2 ? width  : 1;

      line.resize (length);

      for (gint l = 0; l < lines; l++)
        {
          gfloat  *p   = &plane[pass % 2 ? (gsize) l : (gsize) l * width];
          gdouble  sum = 0.0;

          auto at = [&] (gint i) { return line[CLAMP (i, 0, length - 1)]; };

          for (gint i = 0; i < length; i++)
            line[i] = p[i * stride];

          for (gint i = - radius; i <= radius; i++)
            sum += at (i);

          for (gint i = 0; i < length; i++)
            {
              p[i * stride] = sum / (2 * radius + 1);
              sum += at (i + radius + 1) - at (i - radius);
            }
        }
    }
}


namespace
{

/*  The colors of the background, also where something is in front of it  */
struct Background
{
  GeglRectangle      area;
  gint               width;
  gint               height;
  std::vector<Color> colors;
  gboolean           found = FALSE;

  /*  Where a cell is empty, take what is around it: go to smaller and smaller
   *  grids until all of their cells have a color, and back
   */
  static void
  fill (std::vector<Color> &colors,
        FloatVector        &weight,
        gint                width,
        gint                height)
  {
    if (width == 1 && height == 1)
      return;

    const gint         w = (width  + 1) / 2;
    const gint         h = (height + 1) / 2;
    std::vector<Color> small_colors ((gsize) w * h, Color { { 0, 0, 0 } });
    FloatVector        small_weight ((gsize) w * h);

    for (gint y = 0; y < height; y++)
      for (gint x = 0; x < width; x++)
        {
          const gsize i = (gsize) y * width + x;
          const gsize s = (gsize) (y / 2) * w + x / 2;

          for (gint c = 0; c < 3; c++)
            small_colors[s].c[c] += weight[i] * colors[i].c[c];
          small_weight[s] += weight[i];
        }

    for (gsize s = 0; s < small_weight.size (); s++)
      if (small_weight[s] > 0.0f)
        {
          for (gint c = 0; c < 3; c++)
            small_colors[s].c[c] /= small_weight[s];
          small_weight[s] = MIN (small_weight[s], 1.0f);
        }

    fill (small_colors, small_weight, w, h);

    for (gint y = 0; y < height; y++)
      for (gint x = 0; x < width; x++)
        {
          const gsize i = (gsize) y * width + x;

          if (weight[i] < 1.0f)
            {
              const Color around = sample (small_colors, w, h,
                                           x / 2.0 - 0.25, y / 2.0 - 0.25);

              for (gint c = 0; c < 3; c++)
                colors[i].c[c] = (weight[i] * colors[i].c[c] +
                                  (1.0f - weight[i]) * around.c[c]);
              weight[i] = 1.0f;
            }
        }
  }

  static Color
  sample (const std::vector<Color> &colors,
          gint                      width,
          gint                      height,
          gdouble                   x,
          gdouble                   y)
  {
    Color result;

    x = CLAMP (x, 0.0, width  - 1.0);
    y = CLAMP (y, 0.0, height - 1.0);

    const gint   x0 = x;
    const gint   y0 = y;
    const gint   x1 = MIN (x0 + 1, width  - 1);
    const gint   y1 = MIN (y0 + 1, height - 1);
    const gfloat fx = x - x0;
    const gfloat fy = y - y0;

    for (gint c = 0; c < 3; c++)
      result.c[c] = ((1 - fy) * ((1 - fx) * colors[(gsize) y0 * width + x0].c[c] +
                                 fx       * colors[(gsize) y0 * width + x1].c[c]) +
                     fy       * ((1 - fx) * colors[(gsize) y1 * width + x0].c[c] +
                                 fx       * colors[(gsize) y1 * width + x1].c[c]));

    return result;
  }

  /*  Averages of @buffer over the cells  */
  static void
  reduce (GeglBuffer          *buffer,
          const GeglRectangle &area,
          gint                 width,
          gint                 height,
          const Babl          *format,
          gint                 n_components,
          FloatVector         &result)
  {
    FloatVector row ((gsize) area.width * n_components);
    FloatVector count ((gsize) width * height);

    result.assign ((gsize) width * height * n_components, 0.0f);

    for (gint y = 0; y < area.height; y++)
      {
        const gsize line = (gsize) ((gint64) y * height / area.height) * width;

        gegl_buffer_get (buffer,
                         GEGL_RECTANGLE (area.x, area.y + y, area.width, 1),
                         1.0, format, row.data (),
                         GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

        for (gint x = 0; x < area.width; x++)
          {
            const gsize i = line + (gint64) x * width / area.width;

            for (gint c = 0; c < n_components; c++)
              result[i * n_components + c] += row[(gsize) x * n_components + c];
            count[i] += 1.0f;
          }
      }

    for (gsize i = 0; i < count.size (); i++)
      for (gint c = 0; c < n_components; c++)
        result[i * n_components + c] /= count[i];
  }

  Background (GeglBuffer          *image,
              GeglBuffer          *mask,
              GeglBuffer          *painted,
              const GeglRectangle &where,
              const Babl          *color_format) :
    area (where)
  {
    const gdouble scale = MIN (1.0, (gdouble) WORKING_SIZE /
                                    MAX (area.width, area.height));
    FloatVector   pixels;
    FloatVector   selected;
    FloatVector   zone;

    width  = MAX (1, (gint) (area.width  * scale));
    height = MAX (1, (gint) (area.height * scale));

    reduce (image,   area, width, height, color_format,            4, pixels);
    reduce (mask,    area, width, height, babl_format ("Y float"), 1, selected);
    reduce (painted, area, width, height, babl_format ("Y float"), 1, zone);

    /*  What is painted may show cloth which is not selected yet. Only look
     *  there if there is nothing else.
     */
    for (gint inside = 0; inside < 2 && ! found; inside++)
      {
        FloatVector weight (zone.size ());

        colors.resize (zone.size ());

        for (gsize i = 0; i < zone.size (); i++)
          {
            for (gint c = 0; c < 3; c++)
              colors[i].c[c] = pixels[4 * i + c];

            if (selected[i] < IS_BACKGROUND && pixels[4 * i + 3] > 0.99f &&
                (inside || zone[i] <= 0.0f))
              {
                weight[i] = 1.0f;
                found     = TRUE;
              }
          }

        if (found)
          fill (colors, weight, width, height);
      }
  }

  Color
  get (gint x,
       gint y) const
  {
    return sample (colors, width, height,
                   (x - area.x + 0.5) * width  / area.width  - 0.5,
                   (y - area.y + 0.5) * height / area.height - 0.5);
  }
};

}


/*  public functions  */

/**
 * gimp_sheer_refine_mask:
 * @colors:     the image
 * @mask:       what is selected, with the extent of @colors
 * @outside:    (nullable): what is selected where nothing is painted, if that is
 *              not the same as @mask
 * @painted:    not zero where the cloth is, with the extent of @colors
 * @feather:    how many pixels the painted area takes to have its full effect,
 *              so that its border is not seen where it is on the cloth
 * @cleaned:    (out) (optional) (nullable) (transfer full): the linear colors
 *              without the background, with an alpha of 1 in the painted area
 *
 * Makes thin cloth as see-through as it is. The background next to it has to be
 * plain, and unselected.
 *
 * Returns: (transfer full) (nullable): the new mask, or %NULL if nothing is
 *          painted or no background can be seen.
 **/
GeglBuffer *
gimp_sheer_refine_mask (GeglBuffer  *colors,
                        GeglBuffer  *mask,
                        GeglBuffer  *outside,
                        GeglBuffer  *painted,
                        gint         feather,
                        GeglBuffer **cleaned)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (mask), NULL);
  g_return_val_if_fail (outside == NULL || GEGL_IS_BUFFER (outside), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (painted), NULL);

  const GeglRectangle  extent       = *gegl_buffer_get_extent (colors);
  const Babl          *mask_format  = babl_format ("Y float");
  const Babl          *color_format = babl_format ("RGBA float");
  GeglBuffer          *result;
  GeglRectangle        area;
  GeglRectangle        around;

  if (cleaned)
    *cleaned = NULL;

  if (! get_painted_area (painted, &extent, &area))
    return NULL;

  const gint margin = MAX (MIN_MARGIN, MAX (area.width, area.height) / 2);

  around = { area.x - margin, area.y - margin,
             area.width + 2 * margin, area.height + 2 * margin };
  gegl_rectangle_intersect (&around, &around, &extent);

  Background behind (colors, mask, painted, around, color_format);

  if (! behind.found)
    behind = Background (colors, mask, painted, extent, color_format);

  if (! behind.found)
    return NULL;

  const gsize n = (gsize) area.width * area.height;
  FloatVector zone (n);

  gegl_buffer_get (painted, &area, 1.0, mask_format, zone.data (),
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  /*  the color of the cloth  */
  std::vector<std::pair<gfloat, Color>> samples;
  FloatVector                           row ((gsize) area.width * 4);
  const gint                            step =
    MAX (1, (gint) ceil (sqrt ((gdouble) n / N_SAMPLES)));

  for (gint y = 0; y < area.height; y += step)
    {
      gegl_buffer_get (colors,
                       GEGL_RECTANGLE (area.x, area.y + y, area.width, 1),
                       1.0, color_format, row.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint x = 0; x < area.width; x += step)
        if (zone[(gsize) y * area.width + x] > 0.5f && row[4 * x + 3] > 0.99f)
          {
            const Color b     = behind.get (area.x + x, area.y + y);
            const Color color = { { row[4 * x], row[4 * x + 1], row[4 * x + 2] } };

            samples.push_back ({ distance (color.c, b.c), color });
          }
    }

  if (samples.empty ())
    return NULL;

  const gsize first = (samples.size () - 1) * THICKEST;
  const gsize count = samples.size () - first;
  Color       cloth;

  std::nth_element (samples.begin (), samples.begin () + first, samples.end (),
                    [] (const std::pair<gfloat, Color> &a,
                        const std::pair<gfloat, Color> &b)
                    {
                      return a.first < b.first;
                    });

  for (gint c = 0; c < 3; c++)
    {
      FloatVector values (count);

      for (gsize i = 0; i < count; i++)
        values[i] = samples[first + i].second.c[c];

      std::nth_element (values.begin (), values.begin () + count / 2,
                        values.end ());
      cloth.c[c] = values[count / 2];
    }

  /*  the border of the painted area  */
  FloatVector effect = zone;

  if (feather > 0)
    {
      /*  outside of the area is not painted either, outside of the image may
       *  be anything
       */
      const gint  pad    = 2 * feather;
      const gint  width  = area.width  + 2 * pad;
      const gint  height = area.height + 2 * pad;
      FloatVector padded ((gsize) width * height);

      for (gint y = 0; y < height; y++)
        for (gint x = 0; x < width; x++)
          {
            const gint px = CLAMP (area.x + x - pad, extent.x,
                                   extent.x + extent.width  - 1) - area.x;
            const gint py = CLAMP (area.y + y - pad, extent.y,
                                   extent.y + extent.height - 1) - area.y;

            if (px >= 0 && py >= 0 && px < area.width && py < area.height)
              padded[(gsize) y * width + x] = zone[(gsize) py * area.width + px];
          }

      blur (padded, width, height, feather);

      for (gint y = 0; y < area.height; y++)
        for (gint x = 0; x < area.width; x++)
          {
            const gfloat v = padded[(gsize) (y + pad) * width + x + pad];

            effect[(gsize) y * area.width + x] =
              CLAMP (2.0f * v - 1.0f, 0.0f, 1.0f);
          }
    }

  result = gegl_buffer_new (&extent, mask_format);
  gegl_buffer_copy (outside ? outside : mask, &extent, GEGL_ABYSS_NONE,
                    result, &extent);

  if (cleaned)
    *cleaned = gegl_buffer_new (&extent, babl_format ("RGBA half"));

  FloatVector selected (area.width);
  FloatVector clean ((gsize) area.width * 4);

  for (gint y = 0; y < area.height; y++)
    {
      const GeglRectangle  line = { area.x, area.y + y, area.width, 1 };
      const gfloat        *w    = &effect[(gsize) y * area.width];

      gegl_buffer_get (colors, &line, 1.0, color_format, row.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      gegl_buffer_get (result, &line, 1.0, mask_format, selected.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint x = 0; x < area.width; x++)
        {
          const Color  b      = behind.get (line.x + x, line.y);
          gfloat       length = 1e-6f;
          gfloat       along  = 0.0f;
          gfloat       expected[3];

          for (gint c = 0; c < 3; c++)
            {
              const gfloat v = cloth.c[c] - b.c[c];

              length += v * v;
              along  += v * (row[4 * x + c] - b.c[c]);
            }
          clean[4 * x + 3] = w[x] > 0.0f;

          if (w[x] <= 0.0f)
            continue;

          along /= length;

          for (gint c = 0; c < 3; c++)
            expected[c] = b.c[c] + along * (cloth.c[c] - b.c[c]);

          const gfloat off   = distance (&row[4 * x], expected);
          gfloat       alpha = CLAMP (along, 0.0f, 1.0f);

          if (along < NOISE_LINE && off < NOISE_COLOR)
            alpha = 0.0f;
          else
            alpha = MIN (1.0f, alpha + CLAMP ((off - OTHER_COLOR) * 5.0f,
                                              0.0f, 1.0f));

          alpha       = w[x] * alpha + (1.0f - w[x]) * selected[x];
          selected[x] = alpha;

          /*  The thinner the cloth, the more of an error in the background is
           *  left after it was taken out, but the less can be seen of the cloth
           *  itself: rather take the color which all of it has
           */
          const gfloat trust = (alpha * alpha /
                                (alpha * alpha +
                                 (1.0f - alpha) * (1.0f - alpha)));

          for (gint c = 0; c < 3; c++)
            {
              const gfloat own = ((row[4 * x + c] - (1.0f - alpha) * b.c[c]) /
                                  MAX (alpha, MIN_ALPHA));

              clean[4 * x + c] = (trust * CLAMP (own, 0.0f, 1.0f) +
                                  (1.0f - trust) * cloth.c[c]);
            }
        }

      gegl_buffer_set (result, &line, 0, mask_format, selected.data (),
                       GEGL_AUTO_ROWSTRIDE);

      if (cleaned)
        gegl_buffer_set (*cleaned, &line, 0, color_format, clean.data (),
                         GEGL_AUTO_ROWSTRIDE);
    }

  return result;
}
