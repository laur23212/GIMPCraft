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

/* gimpsubjectguess.c — Finds the main subject of a photo in less than a second.
 *
 * exports: gimp_subject_guess()
 * used_by: app/core/gimpsubjectfinder.cc — the first answer
 * rules:   The network of the object finder sees the photo, and remembers it. A
 *          very small one, of 14000 numbers, says which of 64 x 64 parts look
 *          like the subject. Then the object finder is asked for the outline of
 *          what is there.
 *          make_input() has to do exactly what was done when it was trained.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast subject | created
 */

#include "config.h"

#include <string.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpobjectfinder.h"
#include "gimpsubjectguess.h"


#define FILE_NAME  "subject-guess.bin"
#define FILE_MAGIC "GCSG\1\0\0\0"

#define SIZE       GIMP_OBJECT_FINDER_FEATURE_SIZE
#define CELLS      (SIZE * SIZE)
#define FEATURES   GIMP_OBJECT_FINDER_FEATURES
#define MASK       GIMP_OBJECT_FINDER_MASK_SIZE
#define ANSWERS    GIMP_OBJECT_FINDER_ANSWERS

#define MAX_THINGS 5      /*  a family is several                       */
#define MAX_POINTS 4


typedef struct
{
  gint          k;        /*  so many numbers are left of the features  */
  gint          n_in;
  gint          n_1;
  gint          n_2;
  const gfloat *mean;
  const gfloat *project;  /*  k rows                                    */
  const gfloat *in_mean;
  const gfloat *in_scale;
  const gfloat *w[3];     /*  one row for each number that comes out    */
  const gfloat *b[3];
} Net;


static const Net *
get_net (void)
{
  static gsize once = 0;
  static Net  *net  = NULL;

  if (g_once_init_enter (&once))
    {
      gchar *path = g_build_filename (gimp_data_directory (), "models",
                                      FILE_NAME, NULL);
      gchar *data = NULL;
      gsize  size = 0;

      if (g_file_get_contents (path, &data, &size, NULL) &&
          size > 28 && ! memcmp (data, FILE_MAGIC, 8))
        {
          const gfloat *p    = (const gfloat *) (data + 8);
          Net          *n    = g_new0 (Net, 1);
          gint          i;
          gsize         need;

          n->k    = p[1];
          n->n_in = p[2];
          n->n_1  = p[3];
          n->n_2  = p[4];

          need = 5 + FEATURES + (gsize) n->k * FEATURES + 2 * n->n_in +
                 (gsize) n->n_1 * n->n_in + n->n_1 +
                 (gsize) n->n_2 * n->n_1  + n->n_2 + n->n_2 + 1;

          if (p[0] == FEATURES && n->k > 0 && n->n_in == 5 * n->k + 9 &&
              n->n_1 > 0 && n->n_1 < 1024 && n->n_2 > 0 && n->n_2 < 1024 &&
              size == 8 + need * sizeof (gfloat))
            {
              gint in[3]  = { n->n_in, n->n_1, n->n_2 };
              gint out[3] = { n->n_1,  n->n_2, 1      };

              p += 5;
              n->mean     = p; p += FEATURES;
              n->project  = p; p += (gsize) n->k * FEATURES;
              n->in_mean  = p; p += n->n_in;
              n->in_scale = p; p += n->n_in;

              for (i = 0; i < 3; i++)
                {
                  n->w[i] = p; p += (gsize) in[i] * out[i];
                  n->b[i] = p; p += out[i];
                }

              net  = n;
              data = NULL;   /*  it is needed as long as GIMPCraft runs  */
            }
          else
            {
              g_free (n);
            }
        }

      g_free (data);
      g_free (path);
      g_once_init_leave (&once, 1);
    }

  return net;
}

/*  the mean of the cells around each one, as far as there are some  */
static void
pool (const gfloat *in,
      gfloat       *out,
      gint          radius)
{
  gdouble sum[SIZE + 1][SIZE + 1];
  gint    x, y;

  memset (sum, 0, sizeof (sum));

  for (y = 0; y < SIZE; y++)
    for (x = 0; x < SIZE; x++)
      sum[y + 1][x + 1] = (in[y * SIZE + x] +
                           sum[y][x + 1] + sum[y + 1][x] - sum[y][x]);

  for (y = 0; y < SIZE; y++)
    for (x = 0; x < SIZE; x++)
      {
        gint x0 = MAX (x - radius, 0), x1 = MIN (x + radius + 1, SIZE);
        gint y0 = MAX (y - radius, 0), y1 = MIN (y + radius + 1, SIZE);

        out[y * SIZE + x] = ((sum[y1][x1] - sum[y0][x1] - sum[y1][x0] + sum[y0][x0]) /
                             ((x1 - x0) * (y1 - y0)));
      }
}

/*  Returns the planes of what the small network gets, one after the other  */
static gfloat *
make_input (const Net    *net,
            const gfloat *features)
{
  const gint  k       = net->k;
  gfloat     *planes  = g_new0 (gfloat, (gsize) net->n_in * CELLS);
  gfloat     *close   = planes + (gsize) k * CELLS;
  gfloat     *far     = planes + (gsize) 2 * k * CELLS;
  gfloat     *middle  = planes + (gsize) 3 * k * CELLS;
  gfloat     *edge    = planes + (gsize) 4 * k * CELLS;
  gfloat     *numbers = planes + (gsize) 5 * k * CELLS;
  gfloat     *place   = numbers + 4 * CELLS;
  gfloat     *weight  = g_new (gfloat, CELLS);
  gdouble     sum     = 0.0;
  gint        x, y, i, j, c;

  for (y = 0, i = 0; y < SIZE; y++)
    for (x = 0; x < SIZE; x++, i++)
      {
        gfloat px = (x + 0.5f) / (SIZE / 2) - 1.0f;
        gfloat py = (y + 0.5f) / (SIZE / 2) - 1.0f;
        gfloat r  = px * px + py * py;

        place[i]             = px;
        place[i + CELLS]     = py;
        place[i + 2 * CELLS] = px * px;
        place[i + 3 * CELLS] = py * py;
        place[i + 4 * CELLS] = expf (-2.0f * r);

        weight[i] = expf (-3.0f * r);
        sum += weight[i];
      }

  for (j = 0; j < k; j++)
    {
      gfloat       *z      = planes + (gsize) j * CELLS;
      const gfloat *factor = net->project + (gsize) j * FEATURES;
      gdouble       m      = 0.0;
      gdouble       e      = 0.0;
      gint          n      = 0;

      for (c = 0; c < FEATURES; c++)
        {
          const gfloat *from = features + (gsize) c * CELLS;
          gfloat        f    = factor[c];
          gfloat        mean = net->mean[c];

          for (i = 0; i < CELLS; i++)
            z[i] += (from[i] - mean) * f;
        }

      pool (z, close + (gsize) j * CELLS, 3);
      pool (z, far   + (gsize) j * CELLS, 9);

      for (y = 0, i = 0; y < SIZE; y++)
        for (x = 0; x < SIZE; x++, i++)
          {
            m += z[i] * weight[i];

            if (x < 8 || y < 8 || x >= SIZE - 8 || y >= SIZE - 8)
              {
                e += z[i];
                n++;
              }
          }

      m /= sum;
      e /= n;

      for (i = 0; i < CELLS; i++)
        {
          middle[(gsize) j * CELLS + i] = m;
          edge  [(gsize) j * CELLS + i] = e;

          numbers[i]             += (z[i] - m) * (z[i] - m) / k;
          numbers[i + CELLS]     += (z[i] - e) * (z[i] - e) / k;
          numbers[i + 2 * CELLS] += z[i] * m / k;
          numbers[i + 3 * CELLS] += z[i] * e / k;
        }
    }

  g_free (weight);

  return planes;
}

/*  how much each cell looks like the subject, from 0.0 to 1.0  */
static void
run_net (const Net    *net,
         const gfloat *planes,
         gfloat       *map)
{
  const gint  sizes[4] = { net->n_in, net->n_1, net->n_2, 1 };
  gfloat     *in       = g_new (gfloat, MAX (net->n_in, 1024));
  gfloat     *out      = g_new (gfloat, MAX (net->n_in, 1024));
  gint        cell, layer, i, j;

  for (cell = 0; cell < CELLS; cell++)
    {
      for (j = 0; j < net->n_in; j++)
        in[j] = ((planes[(gsize) j * CELLS + cell] - net->in_mean[j]) /
                 net->in_scale[j]);

      for (layer = 0; layer < 3; layer++)
        {
          gfloat *other;

          for (i = 0; i < sizes[layer + 1]; i++)
            {
              const gfloat *w     = net->w[layer] + (gsize) i * sizes[layer];
              gfloat        value = net->b[layer][i];

              for (j = 0; j < sizes[layer]; j++)
                value += w[j] * in[j];

              out[i] = layer < 2 ? MAX (value, 0.0f) : value;
            }

          other = in;
          in    = out;
          out   = other;
        }

      map[cell] = 1.0f / (1.0f + expf (- CLAMP (in[0], -30.0f, 30.0f)));
    }

  g_free (in);
  g_free (out);
}

/*  Numbers the areas which belong together. Returns how many there are  */
static gint
find_things (const gfloat *map,
             gint         *things,
             gint         *sizes)
{
  gint *stack = g_new (gint, CELLS);
  gint  count = 0;
  gint  i;

  memset (things, 0, CELLS * sizeof (gint));

  for (i = 0; i < CELLS; i++)
    {
      gint n = 0;

      if (map[i] <= 0.5f || things[i])
        continue;

      count++;
      sizes[count] = 0;
      things[i]    = count;
      stack[n++]   = i;

      while (n > 0)
        {
          static const gint dx[4] = { 1, -1, 0, 0 };
          static const gint dy[4] = { 0, 0, 1, -1 };
          gint              at    = stack[--n];
          gint              d;

          sizes[count]++;

          for (d = 0; d < 4; d++)
            {
              gint x = at % SIZE + dx[d];
              gint y = at / SIZE + dy[d];
              gint j = y * SIZE + x;

              if (x >= 0 && y >= 0 && x < SIZE && y < SIZE &&
                  map[j] > 0.5f && ! things[j])
                {
                  things[j]  = count;
                  stack[n++] = j;
                }
            }
        }
    }

  g_free (stack);

  return count;
}

/*  Points well inside of it, and not close to each other  */
static gint
find_points (const gint *things,
             gint        thing,
             gdouble     points[MAX_POINTS][2])
{
  gint depth[CELLS];
  gint deepest = 0;
  gint n, i, round;

  /*  how far it is to its edge  */
  for (i = 0; i < CELLS; i++)
    depth[i] = things[i] == thing;

  for (round = 1; round < SIZE; round++)
    {
      gboolean changed = FALSE;

      for (i = 0; i < CELLS; i++)
        {
          gint x = i % SIZE, y = i / SIZE;

          /*  the edge of the photo is not the edge of the thing  */
          if (depth[i] == round                                &&
              (x == 0        || depth[i - 1]    >= round)      &&
              (x == SIZE - 1 || depth[i + 1]    >= round)      &&
              (y == 0        || depth[i - SIZE] >= round)      &&
              (y == SIZE - 1 || depth[i + SIZE] >= round))
            {
              depth[i] = round + 1;
              changed  = TRUE;
            }
        }

      if (! changed)
        break;

      deepest = round + 1;
    }

  for (n = 0; n < MAX_POINTS; n++)
    {
      gdouble best = 0.0;
      gint    at   = -1;

      for (i = 0; i < CELLS; i++)
        {
          gdouble value = depth[i];
          gint    j;

          if (things[i] != thing || depth[i] < 0.45 * deepest)
            continue;

          for (j = 0; j < n; j++)
            {
              gdouble dx = i % SIZE + 0.5 - points[j][0];
              gdouble dy = i / SIZE + 0.5 - points[j][1];
              gdouble d  = sqrt (dx * dx + dy * dy);

              value = j == 0 ? d : MIN (value, d);
            }

          if (value > best)
            {
              best = value;
              at   = i;
            }
        }

      if (at < 0 || (n > 0 && best < 5.0))
        break;

      points[n][0] = at % SIZE + 0.5;
      points[n][1] = at / SIZE + 0.5;
    }

  return n;
}

/*  the part of each cell which is in the @mask  */
static void
reduce_mask (const gfloat *mask,
             gfloat       *cells)
{
  const gint step = MASK / SIZE;
  gint       x, y;

  memset (cells, 0, CELLS * sizeof (gfloat));

  for (y = 0; y < MASK; y++)
    for (x = 0; x < MASK; x++)
      if (mask[y * MASK + x] > 0.0f)
        cells[(y / step) * SIZE + x / step] += 1.0f / (step * step);
}

/*  A collar or a button is not a hole. Between an arm and the body there is one,
 *  it is larger
 */
static void
fill_small_holes (gfloat *mask)
{
  const gint  n     = MASK * MASK;
  const gint  limit = n / 400;
  guint8     *seen  = g_new0 (guint8, n);
  gint       *stack = g_new (gint, n);
  gint        i;

  for (i = 0; i < n; i++)
    {
      gint     end  = 0;
      gint     at   = 0;
      gboolean open = FALSE;

      if (seen[i] || mask[i] > 0.0f)
        continue;

      /*  the stack keeps all of them, so that they can be filled  */
      stack[end++] = i;
      seen[i]      = TRUE;

      while (at < end)
        {
          gint k = stack[at++];
          gint x = k % MASK;
          gint y = k / MASK;

          static const gint dx[4] = { -1, 1, 0, 0 };
          static const gint dy[4] = { 0, 0, -1, 1 };
          gint              d;

          for (d = 0; d < 4; d++)
            {
              gint nx = x + dx[d];
              gint ny = y + dy[d];
              gint to = ny * MASK + nx;

              if (nx < 0 || ny < 0 || nx >= MASK || ny >= MASK)
                {
                  open = TRUE;
                }
              else if (! seen[to] && mask[to] <= 0.0f)
                {
                  seen[to]     = TRUE;
                  stack[end++] = to;
                }
            }
        }

      if (! open && end < limit)
        for (at = 0; at < end; at++)
          mask[stack[at]] = 5.0f;
    }

  g_free (stack);
  g_free (seen);
}

/*  How similar they are. If there is a @thing, the others do not count  */
static gdouble
compare (const gfloat *cells,
         const gfloat *map,
         const gint   *things,
         gint          thing)
{
  gdouble both = 0.0;
  gdouble all  = 0.0;
  gint    i;

  for (i = 0; i < CELLS; i++)
    {
      if (things && things[i] && things[i] != thing)
        continue;

      both += MIN (cells[i], map[i]);
      all  += MAX (cells[i], map[i]);
    }

  return all > 0.0 ? both / all : 0.0;
}

GeglBuffer *
gimp_subject_guess (GeglBuffer *colors,
                    gdouble    *certain)
{
  const Net           *net = get_net ();
  const GeglRectangle *extent;
  const GeglRectangle  unit = { 0, 0, SIZE, SIZE };
  GeglBuffer          *reduced;
  GeglBuffer          *result = NULL;
  gfloat              *features;
  gfloat              *planes;
  gfloat              *masks;
  gfloat              *all;
  gfloat               map[CELLS];
  gfloat               cells[CELLS];
  gint                *things;
  gint                *sizes;
  gint                 count, i, n;
  gint                 largest = 0;
  gint                 taken   = 0;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (certain != NULL, NULL);

  *certain = 0.0;
  extent   = gegl_buffer_get_extent (colors);

  if (! net || extent->width < 16 || extent->height < 16)
    return NULL;

  reduced  = gimp_object_finder_reduce (colors);
  features = g_new (gfloat, (gsize) FEATURES * CELLS);

  if (! gimp_object_finder_get_features (reduced ? reduced : colors, features))
    {
      g_free (features);
      g_clear_object (&reduced);
      return NULL;
    }

  planes = make_input (net, features);
  g_free (features);
  run_net (net, planes, map);
  g_free (planes);

  things = g_new  (gint, CELLS);
  sizes  = g_new0 (gint, CELLS + 1);
  masks  = g_new  (gfloat, (gsize) ANSWERS * MASK * MASK);
  all    = g_new  (gfloat, MASK * MASK);

  for (i = 0; i < MASK * MASK; i++)
    all[i] = -20.0f;

  count = find_things (map, things, sizes);
  for (i = 1; i <= count; i++)
    largest = MAX (largest, sizes[i]);

  for (n = 0; n < MAX_THINGS && largest >= 6; n++)
    {
      gdouble  points[MAX_POINTS][2];
      gfloat  *best_mask = NULL;
      gdouble  best      = 0.0;
      gint     thing     = 0;
      gint     n_points, tried;

      for (i = 1; i <= count; i++)
        if (sizes[i] > (thing ? sizes[thing] : 0))
          thing = i;

      if (! thing || sizes[thing] < 0.12 * largest || sizes[thing] < 6)
        break;

      n_points = find_points (things, thing, points);

      /*  one point says little about something large, and four of them may be
       *  on two things
       */
      for (tried = 1; tried <= n_points; tried = tried == 1 ? 2 : tried + 2)
        {
          gfloat scores[ANSWERS];
          gint   a;

          if (! gimp_object_finder_ask (reduced ? reduced : colors, &unit,
                                        &points[0][0], MIN (tried, n_points), 0,
                                        scores, masks))
            break;

          for (a = 0; a < ANSWERS; a++)
            {
              const gfloat *mask = masks + (gsize) a * MASK * MASK;
              gdouble       value;

              reduce_mask (mask, cells);
              value = compare (cells, map, things, thing);

              if (value > best)
                {
                  best = value;
                  g_free (best_mask);
                  best_mask = g_memdup2 (mask, (gsize) MASK * MASK * sizeof (gfloat));
                }
            }

          if (best > 0.93)
            break;
        }

      if (best_mask && best > 0.5)
        {
          for (i = 0; i < MASK * MASK; i++)
            all[i] = MAX (all[i], best_mask[i]);
          taken++;
        }

      g_free (best_mask);
      sizes[thing] = 0;
    }

  if (taken)
    {
      gdouble area = 0.0;

      fill_small_holes (all);
      reduce_mask (all, cells);

      for (i = 0; i < CELLS; i++)
        area += cells[i] / CELLS;

      /*  both networks have to see the same, and there has to be something else
       *  as well
       */
      *certain = compare (cells, map, NULL, 0);
      if (area > 0.93)
        *certain = MIN (*certain, 0.5);

      result = gimp_object_finder_render (colors, all);
    }

  g_free (things);
  g_free (sizes);
  g_free (masks);
  g_free (all);
  g_clear_object (&reduced);

  return result;
}
