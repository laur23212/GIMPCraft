/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpinpaint.c
 * Copyright (C) 2026 GIMPCraft contributors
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

/* Content-aware filling of image regions.
 *
 * gimp_inpaint_fill() follows Wexler, Shechtman and Irani, "Space-Time
 * Completion of Video", with the nearest neighbor search of Barnes et al.,
 * "PatchMatch: A Randomized Correspondence Algorithm for Structural Image
 * Editing": from a coarse to a fine scale, every patch that touches the hole
 * looks for the most similar patch in the known part of the image, and the
 * patches found vote for the colors in the hole. Besides the color, patches
 * are compared by how busy their surroundings are, as in Newson et al., "Video
 * Inpainting of Complex Scenes". Without it, smooth patches win over textured
 * ones, and the hole ends up blurred.
 *
 * The result does not depend on the number of threads.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>

#include "gimpinpaint.h"


#define DEPTH        4   /*  RGBA                                      */
#define FEATURES     6   /*  RGBA, horizontal and vertical texture     */
#define BAND_ROWS    24
#define MAX_LEVELS   12
#define CONFIDENCE   1.25f
#define FINAL_SIGMA  0.02
#define MAX_SEAM     0.1f
#define MIN_THICKNESS 7.0f
#define EXHAUSTIVE   3e6
#define TEXTURE      7.0f


typedef struct
{
  gint     width;
  gint     height;
  gfloat  *pixels;
  guchar  *hole;

  gint     radius;
  guchar  *valid;       /*  patch center can be used as a source      */
  gint    *valid_list;
  gint     n_valid;

  guchar  *target;      /*  patch centered here touches the hole      */
  gint     n_target;
  gfloat  *confidence;
  gfloat  *norm;        /*  1 / total confidence of the target patch  */

  gint    *nnf;         /*  index of the source patch, for targets    */
  gfloat  *cost;
} Level;

typedef struct
{
  Level   *level;
  gfloat  *result;
  gfloat   sigma2;
  gint     iter;
  gint     band_offset;
  guint32  seed;
  gboolean search;
  gboolean ring;
} Job;


/*  small deterministic random number generator  */

static inline guint32
random_next (guint32 *state)
{
  guint32 x = *state;

  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;

  return *state = x;
}

static inline guint32
random_seed (guint32 a,
             guint32 b,
             guint32 c)
{
  guint32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^
              (c + 0x165667b1u) * 0xc2b2ae35u;

  h ^= h >> 15;
  h *= 0x2c1b3c6du;
  h ^= h >> 12;

  return h ? h : 1;
}


/*  membrane  */

/* Halves the resolution. A coarse pixel averages the known pixels below it,
 * and belongs to the hole when at most one of them is known, so that thin
 * holes disappear instead of growing.
 */
static void
downsample (const gfloat *pixels,
            const guchar *hole,
            gint          width,
            gint          height,
            gint          depth,
            gint          max_hole,
            gfloat       *coarse_pixels,
            guchar       *coarse_hole)
{
  gint cw = (width  + 1) / 2;
  gint ch = (height + 1) / 2;
  gint x, y, i, j, k;

  for (y = 0; y < ch; y++)
    for (x = 0; x < cw; x++)
      {
        gfloat sum[FEATURES] = { 0, };
        gint   known = 0;
        gint   total = 0;

        for (j = 2 * y; j < MIN (2 * y + 2, height); j++)
          for (i = 2 * x; i < MIN (2 * x + 2, width); i++)
            {
              gint o = j * width + i;

              total++;

              if (! hole[o])
                {
                  known++;

                  for (k = 0; k < depth; k++)
                    sum[k] += pixels[o * depth + k];
                }
            }

        for (k = 0; k < depth; k++)
          coarse_pixels[(y * cw + x) * depth + k] = known ? sum[k] / known : 0;

        coarse_hole[y * cw + x] = (known == 0 || total - known > max_hole);
      }
}

/* Fills the hole with the solution of the Laplace equation, a soap film
 * spanned by the pixels around it. Borders of the image are free.
 */
static void
membrane (gfloat       *pixels,
          const guchar *hole,
          gint          width,
          gint          height,
          gint          depth)
{
  gint     iterations = 40;
  gboolean any_hole   = FALSE;
  gboolean any_known  = FALSE;
  gint     x, y, k, iter, parity;

  for (x = 0; x < width * height && ! (any_hole && any_known); x++)
    {
      if (hole[x])
        any_hole = TRUE;
      else
        any_known = TRUE;
    }

  if (! any_hole || ! any_known)
    return;

  if (width > 2 && height > 2)
    {
      gint    cw     = (width  + 1) / 2;
      gint    ch     = (height + 1) / 2;
      gfloat *coarse = g_new (gfloat, (gsize) cw * ch * depth);
      guchar *chole  = g_new (guchar, (gsize) cw * ch);

      downsample (pixels, hole, width, height, depth, 3, coarse, chole);
      membrane (coarse, chole, cw, ch, depth);

      /*  bilinear upsampling as the initial solution  */
      for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
          if (hole[y * width + x])
            {
              gfloat fx = CLAMP ((x - 0.5f) / 2.0f, 0.0f, cw - 1);
              gfloat fy = CLAMP ((y - 0.5f) / 2.0f, 0.0f, ch - 1);
              gint   x0 = (gint) fx;
              gint   y0 = (gint) fy;
              gint   x1 = MIN (x0 + 1, cw - 1);
              gint   y1 = MIN (y0 + 1, ch - 1);

              fx -= x0;
              fy -= y0;

              for (k = 0; k < depth; k++)
                pixels[(y * width + x) * depth + k] =
                  (coarse[(y0 * cw + x0) * depth + k] * (1 - fx) +
                   coarse[(y0 * cw + x1) * depth + k] * fx) * (1 - fy) +
                  (coarse[(y1 * cw + x0) * depth + k] * (1 - fx) +
                   coarse[(y1 * cw + x1) * depth + k] * fx) * fy;
            }

      g_free (coarse);
      g_free (chole);
    }
  else
    {
      iterations = 100;

      for (x = 0; x < width * height; x++)
        if (hole[x])
          memset (pixels + x * depth, 0, depth * sizeof (gfloat));
    }

  for (iter = 0; iter < iterations; iter++)
    for (parity = 0; parity < 2; parity++)
      for (y = 0; y < height; y++)
        for (x = (y ^ parity) & 1; x < width; x += 2)
          {
            gint    o = y * width + x;
            gfloat *p = pixels + (gsize) o * depth;
            gfloat  sum[FEATURES] = { 0, };
            gint    n = 0;

            if (! hole[o])
              continue;

#define ADD_NEIGHBOR(cond, delta)                       \
            if (cond)                                   \
              {                                         \
                const gfloat *q = p + (delta) * depth;  \
                for (k = 0; k < depth; k++)             \
                  sum[k] += q[k];                       \
                n++;                                    \
              }

            ADD_NEIGHBOR (x > 0,          -1)
            ADD_NEIGHBOR (x < width - 1,   1)
            ADD_NEIGHBOR (y > 0,          -width)
            ADD_NEIGHBOR (y < height - 1,  width)

#undef ADD_NEIGHBOR

            if (n)
              for (k = 0; k < depth; k++)
                p[k] += 1.5f * (sum[k] / n - p[k]);
          }
}

void
gimp_inpaint_membrane (gfloat       *pixels,
                       const guchar *hole,
                       gint          width,
                       gint          height)
{
  g_return_if_fail (pixels != NULL);
  g_return_if_fail (hole != NULL);

  membrane (pixels, hole, width, height, DEPTH);
}


/*  distances  */

/* Chamfer distance to the closest pixel outside of the hole, in pixels.  */
static gfloat *
hole_distance (const guchar *hole,
               gint          width,
               gint          height)
{
  gfloat *dist = g_new (gfloat, (gsize) width * height);
  gint    x, y;

#define RELAX(dx, dy, d)                                               \
  if (x + (dx) >= 0 && x + (dx) < width &&                             \
      y + (dy) >= 0 && y + (dy) < height)                              \
    dist[y * width + x] = MIN (dist[y * width + x],                    \
                               dist[(y + (dy)) * width + x + (dx)] + d)

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        dist[y * width + x] = hole[y * width + x] ? 1e6f : 0.0f;

        RELAX (-1,  0, 1.0f);
        RELAX ( 0, -1, 1.0f);
        RELAX (-1, -1, 1.4142f);
        RELAX ( 1, -1, 1.4142f);
      }

  for (y = height - 1; y >= 0; y--)
    for (x = width - 1; x >= 0; x--)
      {
        RELAX ( 1,  0, 1.0f);
        RELAX ( 0,  1, 1.0f);
        RELAX ( 1,  1, 1.4142f);
        RELAX (-1,  1, 1.4142f);
      }

#undef RELAX

  return dist;
}


/*  patch levels  */

static void
level_free (Level *level)
{
  g_free (level->pixels);
  g_free (level->hole);
  g_free (level->valid);
  g_free (level->valid_list);
  g_free (level->target);
  g_free (level->confidence);
  g_free (level->norm);
  g_free (level->nnf);
  g_free (level->cost);
  g_free (level);
}

/* Takes ownership of @pixels and @hole. Returns FALSE when there is no
 * complete patch to copy from.
 */
static gboolean
level_prepare (Level *level)
{
  gint    width  = level->width;
  gint    height = level->height;
  gint    r      = level->radius;
  gint   *sums   = g_new0 (gint, (gsize) (width + 1) * (height + 1));
  gfloat *dist;
  gint    x, y, i, j;

  level->valid      = g_new0 (guchar, (gsize) width * height);
  level->valid_list = g_new (gint, (gsize) width * height);
  level->target     = g_new0 (guchar, (gsize) width * height);
  level->confidence = g_new (gfloat, (gsize) width * height);
  level->norm       = g_new0 (gfloat, (gsize) width * height);
  level->nnf        = g_new (gint, (gsize) width * height);
  level->cost       = g_new (gfloat, (gsize) width * height);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      sums[(y + 1) * (width + 1) + x + 1] =
        (level->hole[y * width + x] != 0) +
        sums[y * (width + 1) + x + 1]     +
        sums[(y + 1) * (width + 1) + x]   -
        sums[y * (width + 1) + x];

  dist = hole_distance (level->hole, width, height);

  for (i = 0; i < width * height; i++)
    level->confidence[i] = MAX (powf (CONFIDENCE, - dist[i]), 1e-3f);

  g_free (dist);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gint o  = y * width + x;
        gint x0 = MAX (x - r, 0);
        gint y0 = MAX (y - r, 0);
        gint x1 = MIN (x + r + 1, width);
        gint y1 = MIN (y + r + 1, height);
        gint n  = (sums[y1 * (width + 1) + x1] - sums[y0 * (width + 1) + x1] -
                   sums[y1 * (width + 1) + x0] + sums[y0 * (width + 1) + x0]);

        if (n > 0)
          {
            gfloat sum = 0.0f;

            for (j = y0; j < y1; j++)
              for (i = x0; i < x1; i++)
                sum += level->confidence[j * width + i];

            level->target[o] = TRUE;
            level->norm[o]   = 1.0f / sum;
            level->n_target++;
          }
        else if (x >= r && x < width - r && y >= r && y < height - r)
          {
            level->valid[o] = TRUE;
            level->valid_list[level->n_valid++] = o;
          }
      }

  g_free (sums);

  return level->n_valid > 0;
}

static inline gfloat
patch_cost (const Level *level,
            gint         tx,
            gint         ty,
            gint         source,
            gfloat       best)
{
  const gint width = level->width;
  const gint r     = level->radius;
  const gint x0    = MAX (tx - r, 0) - tx;
  const gint x1    = MIN (tx + r, width - 1) - tx;
  const gint y0    = MAX (ty - r, 0) - ty;
  const gint y1    = MIN (ty + r, level->height - 1) - ty;
  gfloat     norm  = level->norm[ty * width + tx];
  gfloat     limit = best / norm;
  gfloat     sum   = 0.0f;
  gint       i, j;

  for (j = y0; j <= y1; j++)
    {
      const gfloat *t = level->pixels +
                        (gsize) ((ty + j) * width + tx + x0) * FEATURES;
      const gfloat *s = level->pixels +
                        (gsize) (source + j * width + x0) * FEATURES;
      const gfloat *c = level->confidence + (ty + j) * width + tx + x0;

      for (i = x0; i <= x1; i++)
        {
          gfloat d0 = t[0] - s[0];
          gfloat d1 = t[1] - s[1];
          gfloat d2 = t[2] - s[2];
          gfloat d3 = t[3] - s[3];
          gfloat d4 = t[4] - s[4];
          gfloat d5 = t[5] - s[5];

          sum += *c * (d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3 +
                       d4 * d4 + d5 * d5);

          t += FEATURES;
          s += FEATURES;
          c++;
        }

      if (sum >= limit)
        return G_MAXFLOAT;
    }

  return sum * norm;
}

static inline void
try_source (Level *level,
            gint   x,
            gint   y,
            gint   sx,
            gint   sy)
{
  gint   o = y * level->width + x;
  gint   s;
  gfloat cost;

  if (sx < 0 || sx >= level->width || sy < 0 || sy >= level->height)
    return;

  s = sy * level->width + sx;

  if (! level->valid[s] || s == level->nnf[o])
    return;

  cost = patch_cost (level, x, y, s, level->cost[o]);

  if (cost < level->cost[o])
    {
      level->cost[o] = cost;
      level->nnf[o]  = s;
    }
}

static void
search_bands (gsize    offset,
              gsize    size,
              gpointer data)
{
  Job   *job     = data;
  Level *level   = job->level;
  gint   width   = level->width;
  gint   height  = level->height;
  gint   forward = (job->iter & 1) == 0;
  gsize  band;

  for (band = offset; band < offset + size; band++)
    {
      gint    y0    = (gint) band * BAND_ROWS - job->band_offset;
      gint    y1    = MIN (y0 + BAND_ROWS, height);
      guint32 state = random_seed (job->seed, (guint32) band, job->iter);
      gint    step  = forward ? 1 : -1;
      gint    x, y;

      y0 = MAX (y0, 0);

      if (y0 >= y1)
        continue;

      /*  the hole has changed since the last search  */
      for (y = y0; y < y1; y++)
        for (x = 0; x < width; x++)
          {
            gint o = y * width + x;

            if (level->target[o])
              level->cost[o] = patch_cost (level, x, y, level->nnf[o],
                                           G_MAXFLOAT);
          }

      for (y = forward ? y0 : y1 - 1; y >= y0 && y < y1; y += step)
        for (x = forward ? 0 : width - 1; x >= 0 && x < width; x += step)
          {
            gint o = y * width + x;
            gint range;

            if (! level->target[o])
              continue;

            if (x - step >= 0 && x - step < width && level->target[o - step])
              {
                gint s = level->nnf[o - step];

                try_source (level, x, y, s % width + step, s / width);
              }

            if (y - step >= y0 && y - step < y1 &&
                level->target[o - step * width])
              {
                gint s = level->nnf[o - step * width];

                try_source (level, x, y, s % width, s / width + step);
              }

            range = job->search ? MAX (width, height) : 4;

            for (; range >= 1; range /= 2)
              {
                gint s  = level->nnf[o];
                gint dx = (gint) (random_next (&state) %
                                  (2 * range + 1)) - range;
                gint dy = (gint) (random_next (&state) %
                                  (2 * range + 1)) - range;

                try_source (level, x, y, s % width + dx, s / width + dy);
              }

            if (job->search)
              {
                gint s = level->valid_list[random_next (&state) %
                                           level->n_valid];

                try_source (level, x, y, s % width, s / width);
              }
          }
    }
}

/* Compares every target patch with every source patch.  */
static void
search_exhaustive (gsize    offset,
                   gsize    size,
                   gpointer data)
{
  Job   *job   = data;
  Level *level = job->level;
  gint   x, y, i;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < level->width; x++)
      {
        gint o = y * level->width + x;

        if (! level->target[o])
          continue;

        level->cost[o] = patch_cost (level, x, y, level->nnf[o], G_MAXFLOAT);

        for (i = 0; i < level->n_valid; i++)
          {
            gint s = level->valid_list[i];

            try_source (level, x, y, s % level->width, s / level->width);
          }
      }
}

static void
vote_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  Job   *job    = data;
  Level *level  = job->level;
  gint   width  = level->width;
  gint   height = level->height;
  gint   r      = level->radius;
  gfloat scale  = -0.5f / job->sigma2;
  gint   x, y, i, j, k;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < width; x++)
      {
        gint    o = y * width + x;
        gfloat *p = job->result + (gsize) o * FEATURES;
        gfloat  sum[FEATURES] = { 0, };
        gfloat  total      = 0.0f;

        if (! level->hole[o] && ! (job->ring && level->target[o]))
          {
            memcpy (p, level->pixels + (gsize) o * FEATURES,
                    FEATURES * sizeof (gfloat));
            continue;
          }

        for (j = MAX (y - r, 0); j <= MIN (y + r, height - 1); j++)
          for (i = MAX (x - r, 0); i <= MIN (x + r, width - 1); i++)
            {
              gint          t = j * width + i;
              const gfloat *s;
              gfloat        weight;

              if (! level->target[t])
                continue;

              s = level->pixels +
                  (gsize) (level->nnf[t] + (y - j) * width + (x - i)) * FEATURES;

              weight = level->confidence[t] *
                       expf (MAX (level->cost[t] * scale, -40.0f)) + 1e-20f;

              for (k = 0; k < FEATURES; k++)
                sum[k] += weight * s[k];

              total += weight;
            }

        for (k = 0; k < FEATURES; k++)
          p[k] = sum[k] / total;
      }
}

static void
level_iterate (Level    *level,
               gint      iterations,
               gboolean  finest,
               guint32   seed)
{
  gsize   n_bytes = (gsize) level->width * level->height * FEATURES *
                    sizeof (gfloat);
  gfloat *result  = g_malloc (n_bytes);
  Job     job     = { 0, };
  gint    iter;

  job.level  = level;
  job.result = result;
  job.seed   = seed;

  for (iter = 0; iter < iterations; iter++)
    {
      gboolean last = finest && iter == iterations - 1;
      gint     pass;
      gdouble  sum  = 0.0;
      gint     i;

      if ((gdouble) level->n_target * level->n_valid < EXHAUSTIVE)
        {
          gegl_parallel_distribute_range (level->height, 1.0,
                                          search_exhaustive, &job);
        }
      else for (pass = 0; pass < 2; pass++)
        {
          job.iter        = iter * 2 + pass;
          job.band_offset = pass ? BAND_ROWS / 2 : 0;
          job.search      = ! finest || iter == 0;

          gegl_parallel_distribute_range (level->height / BAND_ROWS + 2, 1.0,
                                          search_bands, &job);
        }

      for (i = 0; i < level->width * level->height; i++)
        if (level->target[i])
          sum += level->cost[i];

      /*  In the end only the best patches count, to keep the texture sharp  */
      job.sigma2 = MAX (sum / level->n_target, 1e-6) * (last ? FINAL_SIGMA : 0.5);
      job.ring   = last;

      gegl_parallel_distribute_range (level->height, 1.0, vote_rows, &job);

      if (last)
        {
          /*  Around the hole both the true and the voted color are known.
           *  Spread the difference over the hole, so that no seam is left.
           */
          for (i = 0; i < level->width * level->height * FEATURES; i++)
            {
              if (level->hole[i / FEATURES])
                {
                  gfloat voted = result[i];

                  result[i]        = level->pixels[i];
                  level->pixels[i] = voted;
                }
              else
                {
                  result[i] = CLAMP (level->pixels[i] - result[i],
                                     - MAX_SEAM, MAX_SEAM);
                }
            }

          membrane (result, level->hole,
                    level->width, level->height, FEATURES);

          for (i = 0; i < level->width * level->height * FEATURES; i++)
            if (level->hole[i / FEATURES])
              level->pixels[i] += result[i];
        }
      else
        {
          memcpy (level->pixels, result, n_bytes);
        }
    }

  g_free (result);
}

/* Adds the texture features to the colors: the average absolute difference
 * between horizontal and vertical neighbors, over a large window.
 */
static gfloat *
texture_features (const gfloat *pixels,
                  const guchar *hole,
                  gint          width,
                  gint          height)
{
  gfloat  *result = g_new (gfloat, (gsize) width * height * FEATURES);
  gdouble *sums   = g_new0 (gdouble, (gsize) (width + 1) * (height + 1) * 3);
  gint     stride = (width + 1) * 3;
  gint     r      = 8;
  gint     x, y, k;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gsize          o   = (gsize) y * width + x;
        const gfloat  *p   = pixels + o * DEPTH;
        gdouble       *sum = sums + (gsize) (y + 1) * stride + (x + 1) * 3;
        gdouble        v[3] = { 0.0, 0.0, 0.0 };

        if (x + 1 < width && y + 1 < height &&
            ! hole[o] && ! hole[o + 1] && ! hole[o + width])
          {
            for (k = 0; k < DEPTH; k++)
              {
                v[0] += fabsf (p[DEPTH + k] - p[k]) / 3.0f;
                v[1] += fabsf (p[(gsize) width * DEPTH + k] - p[k]) / 3.0f;
              }

            v[2] = 1.0;
          }

        for (k = 0; k < 3; k++)
          sum[k] = v[k] + sum[k - 3] + sum[k - stride] - sum[k - stride - 3];
      }

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gsize          o  = (gsize) y * width + x;
        gint           x0 = MAX (x - r, 0) * 3;
        gint           x1 = MIN (x + r + 1, width) * 3;
        const gdouble *s0 = sums + (gsize) MAX (y - r, 0) * stride;
        const gdouble *s1 = sums + (gsize) MIN (y + r + 1, height) * stride;
        gdouble        v[3];

        for (k = 0; k < 3; k++)
          v[k] = s1[x1 + k] - s1[x0 + k] - s0[x1 + k] + s0[x0 + k];

        for (k = 0; k < DEPTH; k++)
          result[o * FEATURES + k] = pixels[o * DEPTH + k];

        result[o * FEATURES + DEPTH]     = v[2] > 0.5 ? TEXTURE * v[0] / v[2] : 0;
        result[o * FEATURES + DEPTH + 1] = v[2] > 0.5 ? TEXTURE * v[1] / v[2] : 0;
      }

  g_free (sums);

  return result;
}

/* Fills the hole with texture from the rest of @pixels. Returns FALSE, and
 * leaves a smooth fill, if there is nothing to copy texture from.
 */
gboolean
gimp_inpaint_fill (gfloat       *pixels,
                   const guchar *hole,
                   gint          width,
                   gint          height,
                   gint          patch_radius,
                   guint32       seed)
{
  Level    *levels[MAX_LEVELS];
  gint      n_levels = 0;
  gsize     n        = (gsize) width * height;
  gboolean  success;
  gint      l;
  gsize     i;

  g_return_val_if_fail (pixels != NULL, FALSE);
  g_return_val_if_fail (hole != NULL, FALSE);
  g_return_val_if_fail (patch_radius > 0, FALSE);

  while (n_levels < MAX_LEVELS)
    {
      Level   *level = g_new0 (Level, 1);
      gfloat  *dist;
      gfloat   thickness = 0.0f;

      if (n_levels == 0)
        {
          level->width  = width;
          level->height = height;
          level->pixels = texture_features (pixels, hole, width, height);
          level->hole   = g_memdup2 (hole, n);
        }
      else
        {
          Level *fine = levels[n_levels - 1];

          level->width  = (fine->width  + 1) / 2;
          level->height = (fine->height + 1) / 2;
          level->pixels = g_new (gfloat, (gsize) level->width *
                                         level->height * FEATURES);
          level->hole   = g_new (guchar, (gsize) level->width *
                                         level->height);

          downsample (fine->pixels, fine->hole, fine->width, fine->height,
                      FEATURES, 1, level->pixels, level->hole);
        }

      level->radius = patch_radius;

      if (! level_prepare (level) || level->n_target == 0)
        {
          level_free (level);
          break;
        }

      levels[n_levels++] = level;

      dist = hole_distance (level->hole, level->width, level->height);

      for (i = 0; i < (gsize) level->width * level->height; i++)
        thickness = MAX (thickness, dist[i]);

      g_free (dist);

      if (thickness <= MIN_THICKNESS)
        break;
    }

  success = (n_levels > 0);

  if (! success)
    {
      gimp_inpaint_membrane (pixels, hole, width, height);

      return FALSE;
    }

  for (l = n_levels - 1; l >= 0; l--)
    {
      Level   *level = levels[l];
      guint32  state = random_seed (seed, l, 77);
      gint     iterations;
      gint     x, y;

      if (l == n_levels - 1)
        {
          membrane (level->pixels, level->hole,
                    level->width, level->height, FEATURES);
        }

      for (y = 0; y < level->height; y++)
        for (x = 0; x < level->width; x++)
          {
            gint o = y * level->width + x;
            gint s = -1;

            if (! level->target[o])
              continue;

            if (l < n_levels - 1)
              {
                Level *coarse = levels[l + 1];
                gint   c      = (y / 2) * coarse->width + x / 2;

                if (coarse->target[c])
                  {
                    gint sx = 2 * (coarse->nnf[c] % coarse->width) + (x & 1);
                    gint sy = 2 * (coarse->nnf[c] / coarse->width) + (y & 1);

                    if (sx < level->width && sy < level->height &&
                        level->valid[sy * level->width + sx])
                      s = sy * level->width + sx;
                  }
              }

            if (s < 0)
              s = level->valid_list[random_next (&state) % level->n_valid];

            level->nnf[o] = s;
          }

      /*  start from the coarse result  */
      if (l < n_levels - 1)
        {
          Level *coarse = levels[l + 1];

          for (y = 0; y < level->height; y++)
            for (x = 0; x < level->width; x++)
              {
                gint o = y * level->width + x;

                if (level->hole[o])
                  memcpy (level->pixels + (gsize) o * FEATURES,
                          coarse->pixels +
                          (gsize) ((y / 2) * coarse->width + x / 2) * FEATURES,
                          FEATURES * sizeof (gfloat));
              }
        }

      if (level->n_target > 600000)
        iterations = 1;
      else if (level->n_target > 150000)
        iterations = 2;
      else if (l == 0)
        iterations = 4;
      else
        iterations = 8;

      level_iterate (level, iterations, l == 0, random_seed (seed, l, 1));
    }

  for (i = 0; i < n; i++)
    if (hole[i])
      memcpy (pixels + i * DEPTH, levels[0]->pixels + i * FEATURES,
              DEPTH * sizeof (gfloat));

  for (l = 0; l < n_levels; l++)
    level_free (levels[l]);

  return TRUE;
}

#define SAME 0.14f

/* What of @src is only the surroundings of the thing which is in the hole: all
 * that can be reached from the border and looks like what lies outside, from
 * 0.0 to 1.0.
 */
static gfloat *
find_surroundings (const gfloat *src,
                   const guchar *hole,
                   gint          width,
                   gint          height)
{
  gsize   n       = (gsize) width * height;
  gfloat *around  = g_new (gfloat, n * DEPTH);
  gfloat *found   = g_new0 (gfloat, n);
  gfloat *soft    = g_new0 (gfloat, n);
  gint   *queue   = g_new (gint, n);
  gint    n_queue = 0;
  gsize   i;
  gint    q, k, x, y, pass;

  for (i = 0; i < n * DEPTH; i++)
    around[i] = hole[i / DEPTH] ? 0.0f : src[i];

  gimp_inpaint_membrane (around, hole, width, height);

  for (i = 0; i < n; i++)
    if (! hole[i])
      {
        found[i]         = 1.0f;
        queue[n_queue++] = i;
      }

  for (q = 0; q < n_queue; q++)
    for (k = 0; k < 4; k++)
      {
        gsize  o;
        gfloat d = 0.0f;
        gint   c;

        x = queue[q] % width  + (k == 0) - (k == 1);
        y = queue[q] / width  + (k == 2) - (k == 3);

        if (x < 0 || y < 0 || x >= width || y >= height)
          continue;

        o = (gsize) y * width + x;

        if (found[o] > 0.0f)
          continue;

        for (c = 0; c < DEPTH; c++)
          d = MAX (d, fabsf (src[o * DEPTH + c] - around[o * DEPTH + c]));

        if (d < SAME)
          {
            found[o]         = 1.0f;
            queue[n_queue++] = o;
          }
      }

  /*  a soft edge  */
  for (pass = 0; pass < 2; pass++)
    {
      gfloat *swap;

      for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
          {
            gfloat sum = 0.0f;
            gint   u, v;

            for (v = -1; v <= 1; v++)
              for (u = -1; u <= 1; u++)
                sum += found[(gsize) CLAMP (y + v, 0, height - 1) * width +
                             CLAMP (x + u, 0, width - 1)];

            soft[(gsize) y * width + x] = sum / 9.0f;
          }

      swap  = found;
      found = soft;
      soft  = swap;
    }

  g_free (around);
  g_free (soft);
  g_free (queue);

  return found;
}

/* Replaces the hole in @dest by @src, shifting the colors of @src so that
 * they match @dest at the border of the hole. With an @adaptation of 1.0 the
 * shift reaches the whole hole (Perez et al., "Poisson Image Editing"), with
 * less the thing in @src keeps more of its own colors, and what was around it
 * there still fits in. With 0.0 all but the edge stays as it is.
 */
void
gimp_inpaint_blend (gfloat       *dest,
                    const gfloat *src,
                    const guchar *hole,
                    gint          width,
                    gint          height,
                    gdouble       adaptation)
{
  gsize   n    = (gsize) width * height;
  gfloat *diff = g_new (gfloat, n * DEPTH);
  gfloat *dist = NULL;
  gfloat *rest = NULL;
  gsize   i;
  gint    k;

  g_return_if_fail (dest != NULL);
  g_return_if_fail (src != NULL);
  g_return_if_fail (hole != NULL);

  for (i = 0; i < n * DEPTH; i++)
    diff[i] = hole[i / DEPTH] ? 0.0f : dest[i] - src[i];

  gimp_inpaint_membrane (diff, hole, width, height);

  if (adaptation < 1.0)
    dist = hole_distance (hole, width, height);

  if (adaptation > 0.0 && adaptation < 1.0)
    rest = find_surroundings (src, hole, width, height);

  for (i = 0; i < n; i++)
    if (hole[i])
      {
        gfloat weight = 1.0f;

        if (dist)
          weight = MAX (0.0f, 1.0f - (dist[i] - 1.0f) / 8.0f) *
                   (1.0f - adaptation) + adaptation;

        if (rest)
          weight = MAX (weight, rest[i] * MIN (1.0f, 10.0f * adaptation));

        for (k = 0; k < DEPTH; k++)
          dest[i * DEPTH + k] = src[i * DEPTH + k] +
                                weight * diff[i * DEPTH + k];
      }

  g_free (rest);
  g_free (dist);
  g_free (diff);
}
