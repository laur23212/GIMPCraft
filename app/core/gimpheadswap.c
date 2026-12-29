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

/* gimpheadswap.c — Where to cut, to take a whole head from another shot
 *
 * exports: see gimpheadswap.h
 * used_by: app/core/gimpimage-best-face.c
 * rules:   see gimpheadswap.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-29 | whole heads | created
 *
 * 1. The walls of both photos are brought together, and the shoulders are,
 *    each for itself: people move, walls do not.
 * 2. Around the head the cut goes where both photos look the same. So hair is
 *    never cut out, it keeps the wall that was behind it.
 */

#include "config.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <glib.h>

#include "gimpheadswap.h"


#define SQR(x)   ((x) * (x))

#define N_ANGLES GIMP_HEAD_N_ANGLES
#define N_RADII  140
#define FARTHEST 1.25      /*  the cut from the middle, in sizes of the head  */
#define N_ERRORS 2048
#define SOFT     0.03      /*  half of the soft edge                          */

/*  More than that nobody leans between two shots. If it seems so, something else
 *  was followed, like a sleeve or what someone holds.
 */
#define MOST_TURN  0.09
#define MOST_SCALE 0.05


typedef enum
{
  FIT_ANY,          /*  a wall, seen from a little to the side  */
  FIT_KEEP_SHAPE,
  FIT_MOVE
} Fit;


typedef struct
{
  gfloat *data;
  gint    width;
  gint    height;
} Gray;


/*  private functions  */

static gdouble
smooth (gdouble low,
        gdouble high,
        gdouble value)
{
  gdouble t = CLAMP ((value - low) / (high - low), 0.0, 1.0);

  return t * t * (3.0 - 2.0 * t);
}

static void
apply (const gdouble *m,
       gdouble        x,
       gdouble        y,
       gdouble       *rx,
       gdouble       *ry)
{
  gdouble nx = m[0] * x + m[1] * y + m[2];
  gdouble ny = m[3] * x + m[4] * y + m[5];

  *rx = nx;
  *ry = ny;
}

static void
invert (const gdouble *m,
        gdouble       *r)
{
  gdouble d = m[0] * m[4] - m[1] * m[3];

  r[0] =   m[4] / d;
  r[1] = - m[1] / d;
  r[3] = - m[3] / d;
  r[4] =   m[0] / d;
  r[2] = - (r[0] * m[2] + r[1] * m[5]);
  r[5] = - (r[3] * m[2] + r[4] * m[5]);
}

/*  Between four pixels, FALSE outside  */
static gboolean
sample (const gfloat *data,
        gint          width,
        gint          height,
        gint          n,
        gdouble       x,
        gdouble       y,
        gfloat       *result)
{
  const gfloat *p;
  gdouble       fx, fy;
  gint          ix, iy, c;

  x -= 0.5;
  y -= 0.5;

  if (! (x >= 0.0 && y >= 0.0 && x < width - 1.0 && y < height - 1.0))
    return FALSE;

  ix = x;
  iy = y;
  fx = x - ix;
  fy = y - iy;
  p  = data + ((gsize) iy * width + ix) * n;

  for (c = 0; c < n; c++)
    result[c] = ((1.0 - fy) * ((1.0 - fx) * p[c] + fx * p[n + c]) +
                 fy * ((1.0 - fx) * p[(gsize) width * n + c] +
                       fx * p[(gsize) width * n + n + c]));

  return TRUE;
}

static Gray
gray_new (const GimpHeadImage *image)
{
  Gray  gray = { g_new (gfloat, (gsize) image->width * image->height),
                 image->width, image->height };
  gsize i;

  for (i = 0; i < (gsize) image->width * image->height; i++)
    gray.data[i] = (0.3f * image->data[3 * i] + 0.59f * image->data[3 * i + 1] +
                    0.11f * image->data[3 * i + 2]);

  return gray;
}

static Gray
gray_half (const Gray *gray)
{
  Gray half = { NULL, gray->width / 2, gray->height / 2 };
  gint x, y;

  half.data = g_new (gfloat, (gsize) half.width * half.height);

  for (y = 0; y < half.height; y++)
    for (x = 0; x < half.width; x++)
      {
        const gfloat *p = gray->data + (gsize) 2 * y * gray->width + 2 * x;

        half.data[(gsize) y * half.width + x] =
          (p[0] + p[1] + p[gray->width] + p[gray->width + 1]) / 4.0f;
      }

  return half;
}

static gboolean
solve (gdouble  a[8][9],
       gint     n,
       gdouble *result)
{
  gint i, j, k;

  for (i = 0; i < n; i++)
    {
      gint best = i;

      for (j = i + 1; j < n; j++)
        if (fabs (a[j][i]) > fabs (a[best][i]))
          best = j;

      if (fabs (a[best][i]) < 1e-12)
        return FALSE;

      for (k = 0; k <= n; k++)
        {
          gdouble t = a[i][k];

          a[i][k]    = a[best][k];
          a[best][k] = t;
        }

      for (j = 0; j < n; j++)
        if (j != i)
          {
            gdouble f = a[j][i] / a[i][i];

            for (k = i; k <= n; k++)
              a[j][k] -= f * a[i][k];
          }
    }

  for (i = 0; i < n; i++)
    result[i] = a[i][n] / a[i][i];

  return TRUE;
}

/*  One size of the pictures. What does not fit, like someone who has moved, is
 *  left out more and more.
 */
static gdouble
align_level (const Gray *photo,
             const Gray *shot,
             const Gray *weight,
             Fit         fit,
             gint        n_steps,
             gdouble    *m)
{
  gint     step   = MAX (1, (gint) sqrt ((gdouble) photo->width * photo->height / (fit == FIT_ANY ? 60000.0 : 25000.0)));
  gint     errors[N_ERRORS];   /*  how many of each size, to find the middle  */
  gdouble  cx     = photo->width  / 2.0;
  gdouble  cy     = photo->height / 2.0;
  gdouble  unit   = MAX (photo->width, photo->height) / 2.0;
  gdouble  gain   = 1.0;
  gdouble  bias   = 0.0;
  gdouble  scale  = 0.1;
  gdouble  rest   = 1.0;
  gint     n      = fit == FIT_ANY ? 8 : fit == FIT_MOVE ? 4 : 6;
  gint     pass, x, y, i, j;

  for (pass = 0; pass <= n_steps; pass++)
    {
      gdouble a[8][9] = { { 0.0, } };
      gdouble d[8];
      gdouble sum   = 0.0;
      gdouble total = 0.0;
      gint    count = 0;
      gint    half  = 0;

      memset (errors, 0, sizeof (errors));

      for (y = 1; y < photo->height - 1; y += step)
        for (x = 1; x < photo->width - 1; x += step)
          {
            gsize   at  = (gsize) y * photo->width + x;
            gdouble w   = weight ? weight->data[at] : 1.0;
            gdouble px  = x + 0.5, py = y + 0.5;
            gdouble nx  = (px - cx) / unit, ny = (py - cy) / unit;
            gdouble sx, sy, gx, gy, e, r;
            gdouble jac[8];
            gfloat  v, l, rr, t, b;

            if (w < 0.05)
              continue;

            apply (m, px, py, &sx, &sy);

            if (! sample (shot->data, shot->width, shot->height, 1, sx, sy, &v)      ||
                ! sample (shot->data, shot->width, shot->height, 1, sx - 1, sy, &l)  ||
                ! sample (shot->data, shot->width, shot->height, 1, sx + 1, sy, &rr) ||
                ! sample (shot->data, shot->width, shot->height, 1, sx, sy - 1, &t)  ||
                ! sample (shot->data, shot->width, shot->height, 1, sx, sy + 1, &b))
              continue;

            gx = gain * (rr - l) / 2.0;
            gy = gain * (b  - t) / 2.0;
            e  = gain * v + bias - photo->data[at];

            errors[(gint) MIN (fabs (e) * N_ERRORS, N_ERRORS - 1)]++;
            count++;
            sum            += w * MIN (fabs (e), 0.15);
            total          += w;

            /*  Tukey  */
            r = e / (4.7 * scale);
            if (fabs (r) >= 1.0)
              continue;
            w *= SQR (1.0 - r * r);

            if (fit == FIT_MOVE)
              {
                jac[0] = gx;
                jac[1] = gy;
                jac[2] = v;
                jac[3] = 1.0;
              }
            else if (fit == FIT_KEEP_SHAPE)
              {
                jac[0] = gx * nx + gy * ny;
                jac[1] = gy * nx - gx * ny;
                jac[2] = gx;
                jac[3] = gy;
                jac[4] = v;
                jac[5] = 1.0;
              }
            else
              {
                jac[0] = gx * nx;
                jac[1] = gx * ny;
                jac[2] = gx;
                jac[3] = gy * nx;
                jac[4] = gy * ny;
                jac[5] = gy;
                jac[6] = v;
                jac[7] = 1.0;
              }

            for (i = 0; i < n; i++)
              {
                for (j = 0; j < n; j++)
                  a[i][j] += w * jac[i] * jac[j];
                a[i][n] -= w * jac[i] * e;
              }
          }

      if (count < 40 || total <= 0.0)
        {
          rest = 1.0;
          break;
        }

      rest = sum / total;

      if (pass == n_steps)
        break;

      for (i = 0; half + errors[i] <= count / 2; i++)
        half += errors[i];
      scale = MAX (0.01, 1.4826 * (i + 0.5) / N_ERRORS);

      /*  a plain black sweater does not say where it is: then it stays  */
      for (i = 0; i < n; i++)
        a[i][i] += 1e-3 * total * (i < n - 2 ? 0.01 : 0.001) + 1e-9;

      if (! solve (a, n, d))
        break;

      if (fit == FIT_MOVE)
        {
          m[2] += d[0];
          m[5] += d[1];
        }
      else if (fit == FIT_KEEP_SHAPE)
        {
          gdouble da = d[0] / unit, db = d[1] / unit;

          m[0] += da;
          m[1] -= db;
          m[2] += d[2] - da * cx + db * cy;
          m[3] += db;
          m[4] += da;
          m[5] += d[3] - db * cx - da * cy;
        }
      else
        {
          m[0] += d[0] / unit;
          m[1] += d[1] / unit;
          m[2] += d[2] - (d[0] * cx + d[1] * cy) / unit;
          m[3] += d[3] / unit;
          m[4] += d[4] / unit;
          m[5] += d[5] - (d[3] * cx + d[4] * cy) / unit;
        }

      gain = CLAMP (gain + d[n - 2], 0.5, 2.0);
      bias = CLAMP (bias + d[n - 1], -0.3, 0.3);

      /*  it does not move any more: only measure once again  */
      for (i = 0, half = 0; i < n - 2; i++)
        half += fabs (d[i]) > 0.01;
      if (! half && pass > 2 && pass < n_steps - 1)
        pass = n_steps - 1;
    }

  return rest;
}

/*  How alike two small pieces are, 1 is the same. How bright they are does not
 *  matter.
 */
static gdouble
compare_pieces (const Gray *a,
                gint        ax,
                gint        ay,
                const Gray *b,
                gint        bx,
                gint        by,
                gint        r)
{
  gdouble sa = 0.0, sb = 0.0, aa = 0.0, bb = 0.0, ab = 0.0;
  gdouble n  = SQR (2 * r + 1);
  gint    x, y;

  for (y = -r; y <= r; y++)
    {
      const gfloat *p = a->data + (gsize) (ay + y) * a->width + ax;
      const gfloat *q = b->data + (gsize) (by + y) * b->width + bx;

      for (x = -r; x <= r; x++)
        {
          sa += p[x];
          sb += q[x];
          aa += p[x] * p[x];
          bb += q[x] * q[x];
          ab += p[x] * q[x];
        }
    }

  aa -= sa * sa / n;
  bb -= sb * sb / n;
  ab -= sa * sb / n;

  if (aa < 1e-9 || bb < 1e-9)
    return 0.0;

  return ab / sqrt (aa * bb);
}

typedef struct
{
  gdouble from[2];
  gdouble to[2];
  gdouble strength;
} Pair;

static gint
compare_pairs (gconstpointer a,
               gconstpointer b)
{
  gdouble x = ((const Pair *) a)->strength;
  gdouble y = ((const Pair *) b)->strength;

  return (x < y) - (x > y);
}

/*  Turning, size and position from these pairs. @used can be NULL  */
static gboolean
fit_pairs (const Pair     *pairs,
           const gboolean *used,
           gint            n,
           gdouble        *m)
{
  gdouble f[2] = { 0.0, }, t[2] = { 0.0, };
  gdouble a = 0.0, b = 0.0, square = 0.0;
  gint    count = 0;
  gint    i;

  for (i = 0; i < n; i++)
    if (! used || used[i])
      {
        f[0] += pairs[i].from[0];
        f[1] += pairs[i].from[1];
        t[0] += pairs[i].to[0];
        t[1] += pairs[i].to[1];
        count++;
      }

  if (count < 2)
    return FALSE;

  f[0] /= count;
  f[1] /= count;
  t[0] /= count;
  t[1] /= count;

  for (i = 0; i < n; i++)
    if (! used || used[i])
      {
        gdouble px = pairs[i].from[0] - f[0], py = pairs[i].from[1] - f[1];
        gdouble qx = pairs[i].to[0]   - t[0], qy = pairs[i].to[1]   - t[1];

        a      += px * qx + py * qy;
        b      += px * qy - py * qx;
        square += px * px + py * py;
      }

  if (square < 1.0)
    return FALSE;

  a /= square;
  b /= square;

  m[0] = a;
  m[1] = -b;
  m[2] = t[0] - a * f[0] + b * f[1];
  m[3] = b;
  m[4] = a;
  m[5] = t[1] - b * f[0] - a * f[1];

  return TRUE;
}

/*  Looks where small pieces of the wall are in the shot, and takes what most of
 *  them say. The people do not agree with that, so they do no harm. Returns
 *  FALSE, and leaves @m, when there is nothing to hold on to.
 */
static gboolean
align_pieces (const Gray *photo,
              const Gray *shot,
              const Gray *weight,
              gboolean    wide,
              gdouble    *m,
              gboolean   *same_place)
{
  const gint  r       = 7;
  const gint  cell    = MAX (12, MAX (photo->width, photo->height) / 32);
  const gint  range   = MAX (photo->width, photo->height) / (wide ? 9 : 24);
  Pair       *pairs   = g_new0 (Pair, (photo->width / cell + 1) *
                                      (photo->height / cell + 1));
  gboolean   *used;
  GRand      *rand    = g_rand_new_with_seed (1);
  gint        n       = 0;
  gint        n_found = 0;
  gint        n_best  = 0;
  gint        i, j, x, y, dx, dy;
  gboolean    good    = FALSE;

  /*  the place with the most pattern in each cell  */
  for (y = 0; y < photo->height; y += cell)
    for (x = 0; x < photo->width; x += cell)
      {
        Pair best = { { 0.0, } };

        for (dy = MAX (y, r + 1); dy < MIN (y + cell, photo->height - r - 2); dy += 3)
          for (dx = MAX (x, r + 1); dx < MIN (x + cell, photo->width - r - 2); dx += 3)
            {
              const gfloat *p  = photo->data + (gsize) dy * photo->width + dx;
              gdouble       xx = 0.0, yy = 0.0, xy = 0.0, value;
              gint          k, l;

              if (weight && weight->data[p - photo->data] < 0.5)
                continue;

              for (k = -r; k <= r; k += 2)
                for (l = -r; l <= r; l += 2)
                  {
                    const gfloat *q  = p + k * photo->width + l;
                    gdouble       gx = q[1] - q[-1];
                    gdouble       gy = q[photo->width] - q[- photo->width];

                    xx += gx * gx;
                    yy += gy * gy;
                    xy += gx * gy;
                  }

              /*  a corner, a line could slide along itself  */
              value = (xx * yy - xy * xy) / (xx + yy + 1e-6);

              if (value > best.strength)
                {
                  best.from[0]  = dx + 0.5;
                  best.from[1]  = dy + 0.5;
                  best.strength = value;
                }
            }

        if (best.strength > 0.0)
          pairs[n++] = best;
      }

  qsort (pairs, n, sizeof (Pair), compare_pairs);
  n = MIN (n, 160);

  for (i = 0; i < n; i++)
    {
      Pair    pair = pairs[i];
      gdouble cx, cy;
      gdouble best = 0.0;
      gint    bx = 0, by = 0;

      apply (m, pair.from[0], pair.from[1], &cx, &cy);

      for (y = cy - range; y <= cy + range; y++)
        for (x = cx - range; x <= cx + range; x++)
          {
            gdouble value;

            if (x < r || y < r || x >= shot->width - r || y >= shot->height - r)
              continue;

            value = compare_pieces (photo, pair.from[0], pair.from[1],
                                    shot, x, y, r);
            if (value > best)
              {
                best = value;
                bx   = x;
                by   = y;
              }
          }

      if (best > 0.7)
        {
          pair.to[0] = bx + 0.5;
          pair.to[1] = by + 0.5;
          pairs[n_found++] = pair;
        }
    }

  used = g_new0 (gboolean, MAX (1, n_found));

  if (n_found >= 8)
    {
      gdouble limit = MAX (1.5, photo->width / 400.0);

      for (i = 0; i < 1500; i++)
        {
          Pair    two[2];
          gdouble try[6];
          gint    count = 0;

          two[0] = pairs[g_rand_int_range (rand, 0, n_found)];
          two[1] = pairs[g_rand_int_range (rand, 0, n_found)];

          if (hypot (two[0].from[0] - two[1].from[0],
                     two[0].from[1] - two[1].from[1]) < photo->width / 6.0 ||
              ! fit_pairs (two, NULL, 2, try)                              ||
              fabs (hypot (try[0], try[3]) / hypot (m[0], m[3]) - 1.0) > 0.15)
            continue;

          for (j = 0; j < n_found; j++)
            {
              gdouble px, py;

              apply (try, pairs[j].from[0], pairs[j].from[1], &px, &py);
              count += hypot (px - pairs[j].to[0], py - pairs[j].to[1]) < limit;
            }

          if (count > n_best)
            {
              n_best = count;

              for (j = 0; j < n_found; j++)
                {
                  gdouble px, py;

                  apply (try, pairs[j].from[0], pairs[j].from[1], &px, &py);
                  used[j] = hypot (px - pairs[j].to[0],
                                   py - pairs[j].to[1]) < limit;
                }
            }
        }

      if (n_best >= MAX (6, n_found / 8))
        good = fit_pairs (pairs, used, n_found, m);
    }

  if (same_place)
    *same_place = good && n_best >= MAX (16, n_found / 3);

  g_debug ("%s: %d of %d pieces agree", G_STRFUNC, n_best, n_found);

  g_rand_free (rand);
  g_free (used);
  g_free (pairs);

  return good;
}

/*  The first place that a line from the middle leaves the outline, or enters
 *  another one. Returns a negative number if it does not meet it.
 */
static gdouble
meet_outline (const gdouble (*points)[2],
              gint            n,
              gdouble         x,
              gdouble         y,
              gdouble         dx,
              gdouble         dy,
              gboolean        last)
{
  gdouble found = -1.0;
  gint    i;

  for (i = 0; i < n; i++)
    {
      const gdouble *p  = points[i];
      const gdouble *q  = points[(i + 1) % n];
      gdouble        ex = q[0] - p[0], ey = q[1] - p[1];
      gdouble        d  = dx * ey - dy * ex;
      gdouble        t, s;

      if (fabs (d) < 1e-9)
        continue;

      t = ((p[0] - x) * ey - (p[1] - y) * ex) / d;
      s = ((p[0] - x) * dy - (p[1] - y) * dx) / d;

      if (t > 0.0 && s >= 0.0 && s <= 1.0 &&
          (found < 0.0 || (last ? t > found : t < found)))
        found = t;
    }

  return found;
}


static gdouble
align_images (const GimpHeadImage *photo,
              const GimpHeadImage *shot,
              const gfloat        *weight,
              Fit                  fit,
              gboolean             wide,
              gdouble             *m,
              gboolean            *same_place)
{
  Gray    p[6], s[6], w[6];
  gdouble rest = 1.0;
  gint    n    = 1;
  gint    i;

  p[0] = gray_new (photo);
  s[0] = gray_new (shot);
  if (weight)
    {
      w[0].width  = photo->width;
      w[0].height = photo->height;
      w[0].data   = g_new (gfloat, (gsize) photo->width * photo->height);
      memcpy (w[0].data, weight,
              (gsize) photo->width * photo->height * sizeof (gfloat));
    }

  while (n < 6 &&
         MIN (MIN (p[n - 1].width, p[n - 1].height),
              MIN (s[n - 1].width, s[n - 1].height)) >= 48)
    {
      p[n] = gray_half (&p[n - 1]);
      s[n] = gray_half (&s[n - 1]);
      if (weight)
        w[n] = gray_half (&w[n - 1]);
      n++;
    }

  for (i = 1; i < n; i++)
    {
      m[2] /= 2.0;
      m[5] /= 2.0;
    }

  for (i = n - 1; i >= 0; i--)
    {
      if (fit == FIT_ANY && i > 0)
        {
          /*  the size where 600 pixels are left is enough for that  */
          if (i == MIN (n - 1, 1))
            align_pieces (&p[i], &s[i], weight ? &w[i] : NULL, wide, m,
                          same_place);

          m[2] *= 2.0;
          m[5] *= 2.0;
          continue;
        }

      rest = align_level (&p[i], &s[i], weight ? &w[i] : NULL,
                          fit, i ? 25 : 12, m);
      if (i)
        {
          m[2] *= 2.0;
          m[5] *= 2.0;
        }
    }

  for (i = 0; i < n; i++)
    {
      g_free (p[i].data);
      g_free (s[i].data);
      if (weight)
        g_free (w[i].data);
    }

  return rest;
}

/*  Without the edge  */
static void
get_place (const GimpHeadSwap *swap,
           gdouble             x,
           gdouble             y,
           gdouble            *shot_x,
           gdouble            *shot_y)
{
  gdouble dx    = (x - swap->x) / swap->size;
  gdouble dy    = (y - swap->y) / swap->size;
  gdouble head  = 1.0 - smooth (0.80, 1.10, hypot (dx, dy));
  gdouble below = (smooth (0.30, 0.65, dy) *
                   (1.0 - smooth (0.75, 1.25, fabs (dx))));
  gdouble w     = MAX (head, below);
  gdouble ax, ay, bx, by;

  apply (swap->wall, x, y, &ax, &ay);
  apply (swap->body, x, y, &bx, &by);

  *shot_x = ax + w * (bx - ax);
  *shot_y = ay + w * (by - ay);
}

/*  How far the colors on both sides of the cut are apart, where that is most. A
 *  pattern that does not fit is hardly seen, but one side that is darker is.
 */
static gdouble
get_worst (const GimpHeadImage *photo,
           const GimpHeadImage *shot,
           const GimpHeadSwap  *swap)
{
  gdouble step[N_ANGLES][3];
  gdouble rest[N_ANGLES];
  gint    count[N_ANGLES];
  gdouble worst = 0.0;
  gint    i, k, c;

  for (i = 0; i < N_ANGLES; i++)
    {
      gdouble dx = cos (i * 2.0 * G_PI / N_ANGLES);
      gdouble dy = sin (i * 2.0 * G_PI / N_ANGLES);

      step[i][0] = step[i][1] = step[i][2] = rest[i] = 0.0;
      count[i]   = 0;

      for (k = -4; k <= 4; k++)
        {
          gdouble radius = swap->edge[i] + k * SOFT * swap->size / 3.0;
          gdouble px     = swap->x + dx * radius;
          gdouble py     = swap->y + dy * radius;
          gdouble sx, sy;
          gfloat  p[3], s[3] = { 0.0f, };

          if (! sample (photo->data, photo->width, photo->height, 3, px, py, p))
            continue;

          get_place (swap, px, py, &sx, &sy);
          count[i]++;

          if (! sample (shot->data, shot->width, shot->height, 3, sx, sy, s))
            {
              /*  there is nothing to take  */
              rest[i] += 1.0;
              continue;
            }

          for (c = 0; c < 3; c++)
            {
              gdouble d = p[c] - swap->gain[c] * s[c];

              step[i][c] += d;
              rest[i]    += fabs (d) / 3.0;
            }
        }
    }

  for (i = 0; i < N_ANGLES; i++)
    {
      gdouble sum[3] = { 0.0, };
      gdouble all    = 0.0;
      gint    n      = 0;

      for (k = -8; k <= 8; k++)
        {
          gint at = (i + k + N_ANGLES) % N_ANGLES;

          for (c = 0; c < 3; c++)
            sum[c] += step[at][c];
          all += rest[at];
          n   += count[at];
        }

      if (n > 40)
        worst = MAX (worst, ((fabs (sum[0]) + fabs (sum[1]) + fabs (sum[2])) / 3.0 +
                             0.35 * all) / n);
    }

  return worst;
}

/*  The cut for one place of the shoulders. Returns FALSE if another face is in
 *  the way. @step is how many angles and radii are looked at together: 1 is
 *  exact, 3 is enough to compare.
 */
static gboolean
find_cut (const GimpHeadImage *photo,
          const GimpHeadImage *shot,
          const gdouble      (*oval)[2],
          const gdouble      (*new_oval)[2],
          gint                 n_oval,
          const gdouble      (*others)[2],
          gint                 n_others,
          const gdouble      (*new_others)[2],
          gint                 n_new_others,
          gint                 step,
          GimpHeadSwap        *swap)
{
  const gint  n_all = N_ANGLES * 3;
  gfloat     *cost;
  gdouble    *sums;
  gint       *from;
  gint       *path;
  gdouble   (*moved)[2];
  gdouble   (*moved_others)[2];
  gdouble     back[6];
  gdouble     sum_ps[3] = { 0.0, }, sum_ss[3] = { 0.0, };
  gint        inner[N_ANGLES], outer[N_ANGLES];
  gboolean    possible = TRUE;
  gint        i, j, k, c, x, y;

  /*  the other outlines, where they come to be in the photo  */
  invert (swap->body, back);
  moved = g_malloc_n (n_oval, 2 * sizeof (gdouble));
  for (i = 0; i < n_oval; i++)
    apply (back, new_oval[i][0], new_oval[i][1], &moved[i][0], &moved[i][1]);
  moved_others = g_malloc_n (MAX (1, n_new_others * n_oval), 2 * sizeof (gdouble));
  for (i = 0; i < n_new_others * n_oval; i++)
    apply (back, new_others[i][0], new_others[i][1],
           &moved_others[i][0], &moved_others[i][1]);

  for (i = 0; i < N_ANGLES; i++)
    {
      gdouble dx   = cos (i * 2.0 * G_PI / N_ANGLES);
      gdouble dy   = sin (i * 2.0 * G_PI / N_ANGLES);
      gdouble low  = MAX (meet_outline (oval,  n_oval, swap->x, swap->y, dx, dy, TRUE),
                          meet_outline ((const gdouble (*)[2]) moved, n_oval,
                                        swap->x, swap->y, dx, dy, TRUE));
      gdouble high = FARTHEST * swap->size;

      low = MAX (low, 0.2 * swap->size) + 1.5 * SOFT * swap->size;

      for (j = 0; j < n_others + n_new_others; j++)
        {
          gdouble t;

          if (j < n_others)
            t = meet_outline (others + j * n_oval, n_oval,
                              swap->x, swap->y, dx, dy, FALSE);
          else
            t = meet_outline ((const gdouble (*)[2]) moved_others +
                              (j - n_others) * n_oval, n_oval,
                              swap->x, swap->y, dx, dy, FALSE);

          if (t > 0.0)
            high = MIN (high, t - 1.5 * SOFT * swap->size);
        }

      inner[i] = ceil (low / (FARTHEST * swap->size) * (N_RADII - 1));
      outer[i] = floor (high / (FARTHEST * swap->size) * (N_RADII - 1));

      if (outer[i] < inner[i])
        {
          /*  a little of the cheek can go, but not more  */
          if (inner[i] - outer[i] > N_RADII / 14)
            possible = FALSE;
          inner[i] = outer[i] = MAX (0, (inner[i] + outer[i]) / 2);
        }
    }

  g_free (moved);
  g_free (moved_others);

  if (! possible)
    return FALSE;

  /*  how bright: from everything around that is the same in both  */
  for (k = 0; k < 3; k++)
    {
      gdouble gain[3];

      for (c = 0; c < 3; c++)
        {
          gain[c]   = k ? CLAMP (sum_ps[c] / MAX (sum_ss[c], 1e-6), 0.6, 1.7) : 1.0;
          sum_ps[c] = sum_ss[c] = 1e-3;
        }

      for (y = 0; y < photo->height; y += 1 + step)
        for (x = 0; x < photo->width; x += 1 + step)
          {
            const gfloat *p = photo->data + 3 * ((gsize) y * photo->width + x);
            gdouble       sx, sy, d = 0.0, w;
            gfloat        s[3];

            if (hypot (x - swap->x, y - swap->y) < 0.6 * swap->size)
              continue;

            get_place (swap, x + 0.5, y + 0.5, &sx, &sy);
            if (! sample (shot->data, shot->width, shot->height, 3, sx, sy, s))
              continue;

            for (c = 0; c < 3; c++)
              d += fabs (p[c] - gain[c] * s[c]) / 3.0;

            w = SQR (1.0 - MIN (1.0, d / (k ? 0.10 : 0.25)));
            for (c = 0; c < 3; c++)
              {
                sum_ps[c] += w * p[c] * s[c];
                sum_ss[c] += w * s[c] * s[c];
              }
          }
    }
  for (c = 0; c < 3; c++)
    swap->gain[c] = CLAMP (sum_ps[c] / sum_ss[c], 0.6, 1.7);

  /*  the difference, around the head  */
  cost = g_new (gfloat, N_ANGLES * N_RADII);

  for (i = 0; i < N_ANGLES; i++)
    for (j = 0; j < N_RADII; j++)
      {
        gdouble r     = j * FARTHEST * swap->size / (N_RADII - 1);
        gdouble dx    = cos (i * 2.0 * G_PI / N_ANGLES);
        gdouble dy    = sin (i * 2.0 * G_PI / N_ANGLES);
        gdouble value = 0.0;
        gint    n     = 0;

        if (i % step || j % step)
          {
            cost[i * N_RADII + j] =
              cost[(i - i % step) * N_RADII + j - j % step];
            continue;
          }

        for (k = -4; k <= 4; k += step > 1 ? 2 : 1)
          {
            /*  over the soft edge, both have to be the same all along it  */
            gdouble px = swap->x + dx * (r + k * SOFT * swap->size / 3.0);
            gdouble py = swap->y + dy * (r + k * SOFT * swap->size / 3.0);
            gdouble sx, sy;
            gfloat  p[3], s[3];

            get_place (swap, px, py, &sx, &sy);

            if (! sample (photo->data, photo->width, photo->height, 3, px, py, p))
              continue;   /*  nothing is cut outside of the photo  */

            n++;

            if (! sample (shot->data, shot->width, shot->height, 3, sx, sy, s))
              {
                value += 1.0;
                continue;
              }

            for (c = 0; c < 3; c++)
              value += fabs (p[c] - swap->gain[c] * s[c]) / 3.0;
          }

        cost[i * N_RADII + j] = n ? value / n : 0.0;
      }

  swap->mismatch = 0.0;

  /*  the cheapest way around, three times so that the ends fit  */
  sums = g_new (gdouble, (gsize) n_all * N_RADII);
  from = g_new (gint,    (gsize) n_all * N_RADII);
  path = g_new (gint, n_all);

  for (i = 0; i < n_all; i++)
    {
      gint a = i % N_ANGLES;

      for (j = 0; j < N_RADII; j++)
        {
          gdouble value = G_MAXDOUBLE;
          gdouble own;

          from[(gsize) i * N_RADII + j] = j;

          if (j < inner[a])
            own = 3.0 + 0.2 * (inner[a] - j);
          else if (j > outer[a])
            own = 3.0 + 0.2 * (j - outer[a]);
          else
            own = (SQR (cost[a * N_RADII + j]) * 20.0 +
                   cost[a * N_RADII + j] * 0.5 +
                   0.01 * j / N_RADII);

          if (i == 0)
            {
              sums[j] = own;
              continue;
            }

          for (k = MAX (0, j - 4); k <= MIN (N_RADII - 1, j + 4); k++)
            {
              gdouble v = (sums[(gsize) (i - 1) * N_RADII + k] +
                           0.003 * ABS (k - j));

              if (v < value)
                {
                  value = v;
                  from[(gsize) i * N_RADII + j] = k;
                }
            }

          sums[(gsize) i * N_RADII + j] = value + own;
        }
    }

  k = 0;
  for (j = 1; j < N_RADII; j++)
    if (sums[(gsize) (n_all - 1) * N_RADII + j] <
        sums[(gsize) (n_all - 1) * N_RADII + k])
      k = j;

  for (i = n_all - 1; i >= 0; i--)
    {
      path[i] = k;
      k       = from[(gsize) i * N_RADII + k];
    }

  for (i = 0; i < N_ANGLES; i++)
    {
      gdouble sum = 0.0, total = 0.0;

      for (k = -5; k <= 5; k++)
        {
          gdouble w = exp (- k * k / 8.0);

          sum   += w * path[N_ANGLES + i + k];
          total += w;
        }

      swap->edge[i]   = sum / total * FARTHEST * swap->size / (N_RADII - 1);
      swap->mismatch += cost[i * N_RADII + path[N_ANGLES + i]] / N_ANGLES;
    }

  swap->worst = get_worst (photo, shot, swap);

  g_free (cost);
  g_free (sums);
  g_free (from);
  g_free (path);

  return TRUE;
}


/*  public functions  */

gdouble
gimp_head_align (const GimpHeadImage *photo,
                 const GimpHeadImage *shot,
                 const gfloat        *weight,
                 gboolean             wide,
                 gdouble              m[6],
                 gboolean            *same_place)
{
  if (same_place)
    *same_place = FALSE;

  return align_images (photo, shot, weight, FIT_ANY, wide, m, same_place);
}

gboolean
gimp_head_swap_find (const GimpHeadImage *photo,
                     const GimpHeadImage *shot,
                     const gdouble        wall[6],
                     const gdouble      (*oval)[2],
                     const gdouble      (*new_oval)[2],
                     gint                 n_oval,
                     const gdouble      (*others)[2],
                     gint                 n_others,
                     const gdouble      (*new_others)[2],
                     gint                 n_new_others,
                     GimpHeadSwap        *swap)
{
  GimpHeadSwap  try;
  GimpHeadImage part;
  gfloat       *weight;
  gdouble       tried[7][6];
  gdouble       x1 = G_MAXDOUBLE,  y1 = G_MAXDOUBLE;
  gdouble       x2 = -G_MAXDOUBLE, y2 = -G_MAXDOUBLE;
  gdouble       nx = 0.0, ny = 0.0, ox = 0.0, oy = 0.0;
  gdouble       wall_scale = hypot (wall[0], wall[3]);
  gdouble       best = G_MAXDOUBLE;
  gint          left, top;
  gint          n_tried = 0;
  gint          i, j, x, y;

  for (i = 0; i < n_oval; i++)
    {
      x1  = MIN (x1, oval[i][0]);
      x2  = MAX (x2, oval[i][0]);
      y1  = MIN (y1, oval[i][1]);
      y2  = MAX (y2, oval[i][1]);
      ox += oval[i][0] / n_oval;
      oy += oval[i][1] / n_oval;
      nx += new_oval[i][0] / n_oval;
      ny += new_oval[i][1] / n_oval;
    }

  memset (&try, 0, sizeof (GimpHeadSwap));
  memcpy (try.wall, wall, 6 * sizeof (gdouble));
  try.size = MAX (x2 - x1, y2 - y1);
  try.x    = (x1 + x2) / 2.0;
  try.y    = (y1 + y2) / 2.0 - 0.06 * try.size;

  /*  Where the neck and the shoulders are now. They can have moved with the
   *  head or not at all, and what is in front of them can move by itself. So
   *  there are several guesses, and the one with the best cut is taken.
   */
  memcpy (tried[n_tried++], wall, 6 * sizeof (gdouble));

  left        = CLAMP (try.x - 1.05 * try.size, 0, photo->width  - 1);
  top         = CLAMP (try.y + 0.55 * try.size, 0, photo->height - 1);
  part.width  = CLAMP (2.1  * try.size, 1, photo->width  - left);
  part.height = CLAMP (1.0  * try.size, 1, photo->height - top);
  part.data   = g_new (gfloat, (gsize) part.width * part.height * 3);
  weight      = g_new (gfloat, (gsize) part.width * part.height);

  for (y = 0; y < part.height; y++)
    {
      memcpy (part.data + (gsize) y * part.width * 3,
              photo->data + ((gsize) (y + top) * photo->width + left) * 3,
              part.width * 3 * sizeof (gfloat));

      for (x = 0; x < part.width; x++)
        {
          gdouble dx = fabs (x + left + 0.5 - try.x) / try.size;
          gdouble dy = (y + top + 0.5 - try.y) / try.size;

          weight[(gsize) y * part.width + x] =
            (smooth (0.60, 0.75, dy) * (1.0 - smooth (1.2, 1.5, dy)) *
             (1.0 - smooth (0.5, 0.95, dx)));
        }
    }

  for (i = 0; i < 6 && MIN (part.width, part.height) >= 16; i++)
    {
      gdouble  m[6];
      gdouble  px, py;
      gboolean known = FALSE;

      if (i % 2 == 0)
        {
          /*  not moved, moved like the head, and in between  */
          memcpy (m, wall, sizeof (m));
          apply (m, ox, oy, &px, &py);
          m[2] += (nx - px) * i / 4.0;
          m[5] += (ny - py) * i / 4.0;
        }
      else
        {
          memcpy (m, tried[n_tried - 1], sizeof (m));
        }

      m[2] += m[0] * left + m[1] * top;
      m[5] += m[3] * left + m[4] * top;
      align_images (&part, shot, weight, i % 2 ? FIT_KEEP_SHAPE : FIT_MOVE,
                    FALSE, m, NULL);
      m[2] -= m[0] * left + m[1] * top;
      m[5] -= m[3] * left + m[4] * top;

      apply (m, ox, oy, &px, &py);
      if (hypot (px - nx, py - ny) > 0.6 * try.size                  ||
          fabs (hypot (m[0], m[3]) / wall_scale - 1.0) > MOST_SCALE ||
          fabs (atan2 (m[3], m[0]) - atan2 (wall[3], wall[0])) > MOST_TURN)
        continue;

      for (j = 0; j < n_tried && ! known; j++)
        {
          gdouble ax, ay, bx, by, cx, cy;

          apply (tried[j], ox, oy, &ax, &ay);
          apply (m,        ox, oy + 1.2 * try.size, &bx, &by);
          apply (tried[j], ox, oy + 1.2 * try.size, &cx, &cy);

          known = (hypot (ax - px, ay - py) < 0.004 * try.size &&
                   hypot (bx - cx, by - cy) < 0.004 * try.size);
        }

      if (! known)
        memcpy (tried[n_tried++], m, sizeof (m));
    }
  g_free (weight);
  g_free (part.data);

  for (i = 0; i < n_tried; i++)
    {
      gdouble score;

      memcpy (try.body, tried[i], sizeof (try.body));
      try.mismatch = 0.0;

      if (! find_cut (photo, shot, oval, new_oval, n_oval,
                      others, n_others, new_others, n_new_others, 3, &try))
        continue;

      score = (try.worst + 0.5 * try.mismatch +
               /*  if both are as good, then the shoulders that were found  */
               (i ? 0.0 : 0.02) +
               0.1 * fabs (atan2 (try.body[3], try.body[0]) -
                           atan2 (wall[3], wall[0])));

      if (score < best)
        {
          best  = score;
          *swap = try;
        }
    }

  return (best < G_MAXDOUBLE &&
          find_cut (photo, shot, oval, new_oval, n_oval,
                    others, n_others, new_others, n_new_others, 1, swap));
}

void
gimp_head_swap_scale (GimpHeadSwap *swap,
                      gdouble       photo_scale,
                      gdouble       photo_x,
                      gdouble       photo_y,
                      gdouble       shot_scale,
                      gdouble       shot_x,
                      gdouble       shot_y)
{
  gdouble *m[2] = { swap->wall, swap->body };
  gint     i, j;

  for (i = 0; i < 2; i++)
    {
      for (j = 0; j < 6; j++)
        if (j % 3 != 2)
          m[i][j] *= shot_scale / photo_scale;

      m[i][2] = m[i][2] * shot_scale + shot_x - m[i][0] * photo_x - m[i][1] * photo_y;
      m[i][5] = m[i][5] * shot_scale + shot_y - m[i][3] * photo_x - m[i][4] * photo_y;
    }

  swap->x    = swap->x * photo_scale + photo_x;
  swap->y    = swap->y * photo_scale + photo_y;
  swap->size *= photo_scale;
  for (i = 0; i < N_ANGLES; i++)
    swap->edge[i] *= photo_scale;
}

gdouble
gimp_head_swap_get (const GimpHeadSwap *swap,
                    gdouble             x,
                    gdouble             y,
                    gdouble            *shot_x,
                    gdouble            *shot_y)
{
  gdouble dx    = x - swap->x;
  gdouble dy    = y - swap->y;
  gdouble angle = atan2 (dy, dx) / (2.0 * G_PI) * N_ANGLES + N_ANGLES;
  gint    i     = floor (angle);
  gdouble part  = angle - i;
  gdouble edge  = ((1.0 - part) * swap->edge[i % N_ANGLES] +
                   part * swap->edge[(i + 1) % N_ANGLES]);
  gdouble alpha = 1.0 - smooth (- SOFT * swap->size, SOFT * swap->size,
                                hypot (dx, dy) - edge);

  if (alpha > 0.0)
    get_place (swap, x, y, shot_x, shot_y);

  return alpha;
}
