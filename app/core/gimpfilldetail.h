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

/* gimpfilldetail.h — Makes a filled hole as sharp as the photo around it.
 *
 * exports: gimp_fill_detail()
 * used_by: app/core/gimpphotofiller.cc
 * rules:   only the C library and GLib, so that it can be tried without GIMP
 *          pixels are R'G'B' floats, 0..1, three to a pixel
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | remove people | created
 */

/* The network draws the hole at a small size. What it drew has the right shapes
 * and colors, but no grass blades, no grain. For each place in the hole this
 * looks for a place in the photo which looks the same when it is as blurred as
 * the hole, and takes the fine detail (photo minus blurred photo) from there.
 * Neighbors prefer places next to each other, as in "PatchMatch" by Barnes et
 * al., so that whole pieces are taken over and not single pixels.
 */

#pragma once

#include <math.h>
#include <string.h>

#include <glib.h>


#define GIMP_FILL_DETAIL_ROUNDS 5
#define GIMP_FILL_DETAIL_SIDE   2     /*  5 x 5 samples to a patch           */
#define GIMP_FILL_DETAIL_JUMP   2e-4f /*  costs what is not next to neighbors  */


static inline guint32
gimp_fill_detail_random (guint32 *state)
{
  *state ^= *state << 13;
  *state ^= *state >> 17;
  *state ^= *state << 5;

  return *state;
}

/*  Three box filters: nearly a Gaussian. Works in place.  */
static inline void
gimp_fill_detail_blur (gfloat *pixels,
                       gint    width,
                       gint    height,
                       gint    radius)
{
  gint    longest = MAX (width, height);
  gfloat *line    = g_new (gfloat, longest * 3);
  gint    pass, axis;

  for (axis = 0; axis < 2; axis++)
    {
      gint   n      = axis ? height : width;
      gint   lines  = axis ? width  : height;
      gsize  step   = axis ? (gsize) width * 3 : 3;
      gsize  next   = axis ? 3 : (gsize) width * 3;
      gfloat scale  = 1.0f / (2 * radius + 1);
      gint   l, i, c;

      for (l = 0; l < lines; l++)
        {
          gfloat *p = pixels + l * next;

          for (pass = 0; pass < 3; pass++)
            {
              gdouble sum[3] = { 0.0, 0.0, 0.0 };

              for (i = 0; i < n; i++)
                for (c = 0; c < 3; c++)
                  line[3 * i + c] = p[i * step + c];

              for (i = -radius; i <= radius; i++)
                for (c = 0; c < 3; c++)
                  sum[c] += line[3 * CLAMP (i, 0, n - 1) + c];

              for (i = 0; i < n; i++)
                for (c = 0; c < 3; c++)
                  {
                    p[i * step + c] = sum[c] * scale;
                    sum[c] += line[3 * MIN (i + radius + 1, n - 1) + c] -
                              line[3 * MAX (i - radius, 0) + c];
                  }
            }
        }
    }

  g_free (line);
}

typedef struct
{
  const gfloat *blurred;
  const guchar *usable;
  gint          width;
  gint          height;
  gint          offsets[25][2];
} GimpFillDetail;

static inline gfloat
gimp_fill_detail_compare (const GimpFillDetail *detail,
                          gint                  tx,
                          gint                  ty,
                          gint                  sx,
                          gint                  sy,
                          gfloat                limit)
{
  gfloat sum = 0.0f;
  gint   i;

  for (i = 0; i < 25; i++)
    {
      gint          dx = detail->offsets[i][0];
      gint          dy = detail->offsets[i][1];
      const gfloat *a  = detail->blurred +
                         3 * ((gsize) CLAMP (ty + dy, 0, detail->height - 1) *
                              detail->width + CLAMP (tx + dx, 0, detail->width - 1));
      const gfloat *b  = detail->blurred +
                         3 * ((gsize) CLAMP (sy + dy, 0, detail->height - 1) *
                              detail->width + CLAMP (sx + dx, 0, detail->width - 1));

      sum += (a[0] - b[0]) * (a[0] - b[0]) +
             (a[1] - b[1]) * (a[1] - b[1]) +
             (a[2] - b[2]) * (a[2] - b[2]);

      if (sum >= limit)
        break;
    }

  return sum;
}

/*  @pixels: the photo, with what the network drew where @hole is set
 *  @scale:  how much larger the photo is than what the network saw
 *
 *  Returns FALSE if it was canceled.
 */
static inline gboolean
gimp_fill_detail (gfloat         *pixels,
                  const guchar   *hole,
                  gint            width,
                  gint            height,
                  gdouble         scale,
                  gboolean      (* is_canceled) (gpointer data),
                  gpointer        data)
{
  GimpFillDetail  detail;
  gsize           n       = (gsize) width * height;
  gint            radius  = MAX (1, (gint) (scale * 0.8 + 0.5));
  gint            edge    = 3 * radius + 1;
  gfloat         *blurred;
  guchar         *usable;
  gint           *from;
  gfloat         *costs;
  gint           *list;
  gint            n_list  = 0;
  guint32         random  = 0x9e3779b9u;
  gint            round, x, y, i;
  gint            x1 = width, y1 = height, x2 = -1, y2 = -1;
  gboolean        done    = TRUE;

  blurred = g_new (gfloat, n * 3);
  memcpy (blurred, pixels, n * 3 * sizeof (gfloat));
  gimp_fill_detail_blur (blurred, width, height, radius);

  /*  Only what the blurred hole did not reach can be a source. A sum over
   *  columns, then over rows, finds it in one pass each.
   */
  usable = g_new (guchar, n);
  {
    gint *column = g_new0 (gint, width);

    for (y = 0; y < edge && y < height; y++)
      for (x = 0; x < width; x++)
        column[x] += hole[(gsize) y * width + x] != 0;

    for (y = 0; y < height; y++)
      {
        gint sum = 0;

        if (y + edge < height)
          for (x = 0; x < width; x++)
            column[x] += hole[(gsize) (y + edge) * width + x] != 0;
        if (y - edge - 1 >= 0)
          for (x = 0; x < width; x++)
            column[x] -= hole[(gsize) (y - edge - 1) * width + x] != 0;

        for (x = 0; x < edge && x < width; x++)
          sum += column[x];

        for (x = 0; x < width; x++)
          {
            if (x + edge < width)
              sum += column[x + edge];
            if (x - edge - 1 >= 0)
              sum -= column[x - edge - 1];

            usable[(gsize) y * width + x] = sum == 0;
          }
      }

    g_free (column);
  }

  list = g_new (gint, n);
  for (i = 0; i < (gint) n; i++)
    {
      if (usable[i])
        list[n_list++] = i;

      if (hole[i])
        {
          x1 = MIN (x1, i % width);
          x2 = MAX (x2, i % width);
          y1 = MIN (y1, i / width);
          y2 = MAX (y2, i / width);
        }
    }

  if (n_list < 64 || x2 < 0)
    {
      g_free (list);
      g_free (usable);
      g_free (blurred);
      return TRUE;
    }

  detail.blurred = blurred;
  detail.usable  = usable;
  detail.width   = width;
  detail.height  = height;

  /*  the middle first, it tells the most  */
  for (i = 0; i < 25; i++)
    {
      static const gint order[25] = { 12,  0,  4, 20, 24, 10, 14,  2, 22,
                                       6,  8, 16, 18,  7, 11, 13, 17,
                                       1,  3,  5,  9, 15, 19, 21, 23 };

      detail.offsets[i][0] = (order[i] % 5 - GIMP_FILL_DETAIL_SIDE) * 2 * radius;
      detail.offsets[i][1] = (order[i] / 5 - GIMP_FILL_DETAIL_SIDE) * 2 * radius;
    }

  from  = g_new (gint, n);
  costs = g_new (gfloat, n);

  for (y = y1; y <= y2; y++)
    for (x = x1; x <= x2; x++)
      {
        gsize t = (gsize) y * width + x;

        if (hole[t])
          {
            from[t]  = list[gimp_fill_detail_random (&random) % n_list];
            costs[t] = gimp_fill_detail_compare (&detail, x, y,
                                                 from[t] % width,
                                                 from[t] / width, G_MAXFLOAT) +
                       GIMP_FILL_DETAIL_JUMP;
          }
      }

  for (round = 0; round < GIMP_FILL_DETAIL_ROUNDS && done; round++)
    {
      gint back = round & 1 ? -1 : 1;
      gint row, column;

      for (row = 0; row <= y2 - y1 && done; row++)
        {
          y = back > 0 ? y1 + row : y2 - row;

          if (is_canceled && (row & 15) == 0 && is_canceled (data))
            done = FALSE;

          for (column = 0; column <= x2 - x1; column++)
            {
              gsize  t;
              gfloat best;
              gint   best_from;
              gint   reach;

              x = back > 0 ? x1 + column : x2 - column;
              t = (gsize) y * width + x;

              if (! hole[t])
                continue;

              best      = costs[t];
              best_from = from[t];

              /*  go on where the neighbors are  */
              for (i = 0; i < 2; i++)
                {
                  gint nx = x - (i == 0 ? back : 0);
                  gint ny = y - (i == 1 ? back : 0);
                  gint sx, sy;

                  if (nx < 0 || ny < 0 || nx >= width || ny >= height ||
                      ! hole[(gsize) ny * width + nx])
                    continue;

                  sx = from[(gsize) ny * width + nx] % width + (x - nx);
                  sy = from[(gsize) ny * width + nx] / width + (y - ny);

                  if (sx >= 0 && sy >= 0 && sx < width && sy < height &&
                      usable[(gsize) sy * width + sx])
                    {
                      gfloat cost = gimp_fill_detail_compare (&detail, x, y,
                                                              sx, sy, best);

                      if (cost < best)
                        {
                          best      = cost;
                          best_from = sy * width + sx;
                        }
                    }
                }

              /*  look around, closer and closer. The last rounds only tidy up  */
              for (reach = MAX (width, height);
                   reach > 8 && round < GIMP_FILL_DETAIL_ROUNDS - 1;
                   reach /= 3)
                {
                  gint sx = best_from % width +
                            (gint) (gimp_fill_detail_random (&random) % (2 * reach + 1)) - reach;
                  gint sy = best_from / width +
                            (gint) (gimp_fill_detail_random (&random) % (2 * reach + 1)) - reach;

                  if (sx >= 0 && sy >= 0 && sx < width && sy < height &&
                      usable[(gsize) sy * width + sx])
                    {
                      gfloat cost = gimp_fill_detail_compare (&detail, x, y, sx, sy,
                                                              best - GIMP_FILL_DETAIL_JUMP);

                      if (cost + GIMP_FILL_DETAIL_JUMP < best)
                        {
                          best      = cost + GIMP_FILL_DETAIL_JUMP;
                          best_from = sy * width + sx;
                        }
                    }
                }

              costs[t] = best;
              from[t]  = best_from;
            }
        }
    }

  if (done)
    {
      /*  sources are never in the hole, nothing is read after it was written  */
      for (y = y1; y <= y2; y++)
        for (x = x1; x <= x2; x++)
          {
            gsize t = (gsize) y * width + x;

            if (hole[t])
              for (i = 0; i < 3; i++)
                pixels[3 * t + i] = CLAMP (blurred[3 * t + i] +
                                           pixels[3 * (gsize) from[t] + i] -
                                           blurred[3 * (gsize) from[t] + i],
                                           0.0f, 1.0f);
          }
    }

  g_free (costs);
  g_free (from);
  g_free (list);
  g_free (usable);
  g_free (blurred);

  return done;
}
