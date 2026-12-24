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


/* gimpstrokereach.cc — How far a brush selects around where it painted.
 *
 * exports: gimp_stroke_reach_limit()
 * used_by: app/tools/gimppaintselecttool.c, app/tools/gimpselectpreview.c
 * rules:   colors, stroke and mask have the same extent
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | gradual selecting | created
 */

#include "config.h"

#include <cmath>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include <gegl.h>

extern "C"
{

#include "core-types.h"

#include "gimpstrokereach.h"

} /* extern "C" */


#define MAX_PIXELS (1 << 20)  /*  a large area is looked at in less detail     */
#define MIN_REACH  3.0
#define NOISE      1.5f       /*  a difference that is only noise or a shadow  */
#define EDGE       12.0f      /*  a difference that is not crossed             */
#define BINS       26         /*  for each channel of the colors               */
#define COMMON     0.01       /*  so much of what was painted on has the color */
#define SIMILAR    8.0f       /*  a difference between shades of one thing     */
#define FOREIGN    3.0f       /*  so much more makes the way twice as long     */


/*  the mean of the neighbors  */
static void
smooth (std::vector<gfloat> &pixels,
        gint                 width,
        gint                 height,
        gint                 channels)
{
  const std::vector<gfloat> old = pixels;

  for (gint y = 0; y < height; y++)
    for (gint x = 0; x < width; x++)
      for (gint c = 0; c < channels; c++)
        {
          gfloat sum = 0.0f;

          for (gint dy = -1; dy <= 1; dy++)
            for (gint dx = -1; dx <= 1; dx++)
              sum += old[((gsize) CLAMP (y + dy, 0, height - 1) * width +
                          CLAMP (x + dx, 0, width - 1)) * channels + c];

          pixels[((gsize) y * width + x) * channels + c] = sum / 9.0f;
        }
}

static gboolean
get_painted_area (GeglBuffer    *stroke,
                  GeglRectangle *area)
{
  const GeglRectangle extent = *gegl_buffer_get_extent (stroke);
  std::vector<gfloat> row (extent.width);
  gint                x1 = G_MAXINT, y1 = G_MAXINT;
  gint                x2 = G_MININT, y2 = G_MININT;

  for (gint y = extent.y; y < extent.y + extent.height; y++)
    {
      gegl_buffer_get (stroke, GEGL_RECTANGLE (extent.x, y, extent.width, 1),
                       1.0, babl_format ("Y float"), row.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint x = 0; x < extent.width; x++)
        if (row[x] >= 0.5f)
          {
            x1 = MIN (x1, extent.x + x);
            x2 = MAX (x2, extent.x + x + 1);
            y1 = MIN (y1, y);
            y2 = MAX (y2, y + 1);
          }
    }

  if (x1 >= x2)
    return FALSE;

  *area = *GEGL_RECTANGLE (x1, y1, x2 - x1, y2 - y1);

  return TRUE;
}

/*  Keeps the middle of the brush: its edge touches things that are not meant.
 *  Returns how far it is from there to the edge.
 */
static gfloat
keep_middle (std::vector<gfloat> &painted,
             gint                 width,
             gint                 height,
             gfloat               radius)
{
  std::vector<gfloat> depth (painted.size ());
  gfloat              deepest = 0.0f;

  auto update = [&] (gint x, gint y, gint dx, gint dy, gfloat length)
    {
      if (x + dx >= 0 && x + dx < width && y + dy >= 0 && y + dy < height)
        {
          gfloat &d = depth[(gsize) y * width + x];

          d = MIN (d, depth[(gsize) (y + dy) * width + x + dx] + length);
        }
    };

  for (gsize i = 0; i < depth.size (); i++)
    depth[i] = painted[i] >= 0.5f ? G_MAXFLOAT / 2.0f : 0.0f;

  for (gint y = 0; y < height; y++)
    for (gint x = 0; x < width; x++)
      {
        update (x, y, -1,  0, 1.0f);
        update (x, y,  0, -1, 1.0f);
        update (x, y, -1, -1, G_SQRT2);
        update (x, y,  1, -1, G_SQRT2);
      }

  for (gint y = height - 1; y >= 0; y--)
    for (gint x = width - 1; x >= 0; x--)
      {
        update (x, y,  1,  0, 1.0f);
        update (x, y,  0,  1, 1.0f);
        update (x, y,  1,  1, G_SQRT2);
        update (x, y, -1,  1, G_SQRT2);

        deepest = MAX (deepest, depth[(gsize) y * width + x]);
      }

  const gfloat middle = 0.6f * MIN (radius, deepest);

  for (gsize i = 0; i < depth.size (); i++)
    painted[i] = (depth[i] > 0.0f && depth[i] >= middle) ? 1.0f : 0.0f;

  return middle;
}

static gint
get_bin (const gfloat *lab)
{
  const gint l = CLAMP ((gint) (lab[0] / 4.0f),            0, BINS - 1);
  const gint a = CLAMP ((gint) ((lab[1] + 104.0f) / 8.0f), 0, BINS - 1);
  const gint b = CLAMP ((gint) ((lab[2] + 104.0f) / 8.0f), 0, BINS - 1);

  return (l * BINS + a) * BINS + b;
}

/*  How much every color differs from those that were painted on  */
static std::vector<gfloat>
get_differences (const std::vector<guint> &bins,
                 guint                     common)
{
  std::vector<gfloat> differences (bins.size (), G_MAXFLOAT);
  std::vector<gint>   painted;

  for (gsize i = 0; i < bins.size (); i++)
    if (bins[i] >= common)
      painted.push_back (i);

  for (gsize i = 0; i < bins.size (); i++)
    for (gint p : painted)
      {
        const gfloat l = 4.0f * ((gint) (i / BINS / BINS) - p / BINS / BINS);
        const gfloat a = 8.0f * ((gint) (i / BINS % BINS) - p / BINS % BINS);
        const gfloat b = 8.0f * ((gint) (i % BINS)        - p % BINS);

        differences[i] = MIN (differences[i], std::sqrt (l * l + a * a + b * b));
      }

  for (gfloat &d : differences)
    d = MAX (0.0f, d - SIMILAR);

  return differences;
}

/**
 * gimp_stroke_reach_limit:
 * @colors:     the image
 * @stroke:     where the user painted
 * @brush_size: the diameter of the brush, in pixels of @colors
 * @mask:       what was found for the stroke, it becomes smaller
 *
 * Leaves only what is near the stroke. The way there counts, not the distance:
 * it is long where colors begin that were not painted on, so painting on hair
 * does not reach the face, and an eye can be selected without the skin around
 * it. The middle of the brush decides what was painted on.
 **/
void
gimp_stroke_reach_limit (GeglBuffer *colors,
                         GeglBuffer *stroke,
                         gdouble     brush_size,
                         GeglBuffer *mask)
{
  typedef std::pair<gfloat, gint> Step;

  const Babl         *format = babl_format ("Y float");
  const gdouble       reach  = MAX (MIN_REACH, brush_size * GIMP_STROKE_REACH);
  GeglRectangle       extent;
  GeglRectangle       area;
  gint                factor = 1;
  gint                width, height;

  g_return_if_fail (GEGL_IS_BUFFER (colors));
  g_return_if_fail (GEGL_IS_BUFFER (stroke));
  g_return_if_fail (GEGL_IS_BUFFER (mask));

  extent = *gegl_buffer_get_extent (mask);

  if (! get_painted_area (stroke, &area))
    {
      gegl_buffer_clear (mask, NULL);
      return;
    }

  area.x      -= ceil (reach) + 2;
  area.y      -= ceil (reach) + 2;
  area.width  += 2 * (ceil (reach) + 2);
  area.height += 2 * (ceil (reach) + 2);
  gegl_rectangle_intersect (&area, &area, &extent);

  while ((gdouble) (area.width / factor) * (area.height / factor) > MAX_PIXELS)
    factor *= 2;

  width  = (area.width  + factor - 1) / factor;
  height = (area.height + factor - 1) / factor;

  std::vector<gfloat> lab     ((gsize) width * height * 3);
  std::vector<gfloat> painted ((gsize) width * height, 0.0f);
  std::vector<gfloat> cost    ((gsize) width * height, G_MAXFLOAT);

  /*  the mean of each square  */
  {
    std::vector<gfloat> row     ((gsize) area.width * 3);
    std::vector<gfloat> touched (area.width);
    std::vector<gint>   count   ((gsize) width * height, 0);

    for (gint y = 0; y < area.height; y++)
      {
        const GeglRectangle line = { area.x, area.y + y, area.width, 1 };

        gegl_buffer_get (colors, &line, 1.0, babl_format ("CIE Lab float"),
                         row.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
        gegl_buffer_get (stroke, &line, 1.0, format,
                         touched.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

        for (gint x = 0; x < area.width; x++)
          {
            const gsize i = (gsize) (y / factor) * width + x / factor;

            for (gint c = 0; c < 3; c++)
              lab[i * 3 + c] += row[x * 3 + c];
            painted[i] = MAX (painted[i], touched[x]);
            count[i]++;
          }
      }

    for (gsize i = 0; i < count.size (); i++)
      for (gint c = 0; c < 3; c++)
        lab[i * 3 + c] /= count[i];
  }

  smooth (lab, width, height, 3);

  /*  the shortest ways from the stroke  */
  const gfloat middle = keep_middle (painted, width, height,
                                     brush_size / 2.0 / factor);
  const gfloat limit  = MAX (1.0, reach / factor) + middle;
  std::priority_queue<Step, std::vector<Step>, std::greater<Step>> steps;

  std::vector<guint> bins (BINS * BINS * BINS, 0);
  guint              n_painted = 0;

  for (gsize i = 0; i < painted.size (); i++)
    if (painted[i] >= 0.5f)
      {
        cost[i] = 0.0f;
        steps.push (Step (0.0f, i));
        bins[get_bin (&lab[i * 3])]++;
        n_painted++;
      }

  const std::vector<gfloat> differences =
    get_differences (bins, MAX (1, (guint) (COMMON * n_painted)));

  while (! steps.empty ())
    {
      const Step step = steps.top ();
      const gint i    = step.second;
      const gint x    = i % width;
      const gint y    = i / width;

      steps.pop ();

      if (step.first > cost[i])
        continue;

      for (gint dy = -1; dy <= 1; dy++)
        for (gint dx = -1; dx <= 1; dx++)
          {
            const gint j = i + dy * width + dx;

            if ((! dx && ! dy) ||
                x + dx < 0 || x + dx >= width ||
                y + dy < 0 || y + dy >= height)
              continue;

            const gfloat *a      = &lab[(gsize) i * 3];
            const gfloat *b      = &lab[(gsize) j * 3];
            const gfloat  length = (dx && dy) ? (gfloat) G_SQRT2 : 1.0f;
            const gfloat  change = std::sqrt ((a[0] - b[0]) * (a[0] - b[0]) +
                                              (a[1] - b[1]) * (a[1] - b[1]) +
                                              (a[2] - b[2]) * (a[2] - b[2]));
            /*  the strands of the hair have many colors  */
            const gfloat  other  = differences[get_bin (b)];
            const gfloat  edge   = (other > 0.0f ?
                                    MAX (0.0f, change - NOISE) : 0.0f);
            const gfloat  next   = (step.first +
                                    length * (1.0f + other / FOREIGN) +
                                    limit / EDGE * edge);

            if (next < cost[j] && next <= limit + 1.0f)
              {
                cost[j] = next;
                steps.push (Step (next, j));
              }
          }
    }

  for (gfloat &c : cost)
    c = CLAMP (limit + 0.5f - c, 0.0f, 1.0f);

  smooth (cost, width, height, 1);

  for (gsize i = 0; i < cost.size (); i++)
    cost[i] = MAX (cost[i], painted[i]);

  std::vector<gfloat> row (extent.width);

  for (gint y = extent.y; y < extent.y + extent.height; y++)
    {
      const GeglRectangle line = { extent.x, y, extent.width, 1 };

      if (y < area.y || y >= area.y + area.height)
        {
          gegl_buffer_clear (mask, &line);
          continue;
        }

      gegl_buffer_get (mask, &line, 1.0, format, row.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      const gfloat v  = CLAMP ((y - area.y + 0.5f) / factor - 0.5f,
                               0.0f, height - 1.0f);
      const gint   v1 = v;
      const gint   v2 = MIN (v1 + 1, height - 1);

      for (gint i = 0; i < extent.width; i++)
        {
          const gint x = extent.x + i - area.x;

          if (x < 0 || x >= area.width)
            {
              row[i] = 0.0f;
              continue;
            }

          const gfloat u  = CLAMP ((x + 0.5f) / factor - 0.5f,
                                   0.0f, width - 1.0f);
          const gint   u1 = u;
          const gint   u2 = MIN (u1 + 1, width - 1);
          const gfloat t  = (cost[(gsize) v1 * width + u1] * (1.0f - (u - u1)) +
                             cost[(gsize) v1 * width + u2] * (u - u1));
          const gfloat b  = (cost[(gsize) v2 * width + u1] * (1.0f - (u - u1)) +
                             cost[(gsize) v2 * width + u2] * (u - u1));

          row[i] *= t * (1.0f - (v - v1)) + b * (v - v1);
        }

      gegl_buffer_set (mask, &line, 0, format, row.data (), GEGL_AUTO_ROWSTRIDE);
    }
}
