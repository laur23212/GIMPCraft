/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppath-fit.c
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

#include "config.h"

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "path-types.h"

#include "core/gimpcoords.h"

#include "gimpbezierstroke.h"
#include "gimppath-fit.h"


#define CORNER_DISTANCE 5.0              /*  pixels to look back and ahead  */
#define CORNER_ANGLE    (G_PI * 0.36)


static const GimpCoords default_coords = GIMP_COORDS_DEFAULT_VALUES;


static void
append_coords (GArray            *coords,
               const GimpVector2 *p)
{
  GimpCoords c = default_coords;

  c.x = p->x;
  c.y = p->y;

  g_array_append_val (coords, c);
}

static GimpVector2
direction (const GimpVector2 *from,
           const GimpVector2 *to)
{
  GimpVector2 d;

  gimp_vector2_sub (&d, to, from);

  if (gimp_vector2_length (&d) > 0.0)
    gimp_vector2_normalize (&d);

  return d;
}

static GimpVector2
bezier_point (const GimpVector2 b[4],
              gdouble           t)
{
  gdouble     s = 1.0 - t;
  GimpVector2 p;

  p.x = (s * s * s * b[0].x + 3 * s * s * t * b[1].x +
         3 * s * t * t * b[2].x + t * t * t * b[3].x);
  p.y = (s * s * s * b[0].y + 3 * s * s * t * b[1].y +
         3 * s * t * t * b[2].y + t * t * t * b[3].y);

  return p;
}

/*  least squares, with the directions at the ends fixed  */
static void
fit_controls (const GimpVector2 *p,
              const gdouble     *u,
              gint               n,
              GimpVector2        t1,
              GimpVector2        t2,
              GimpVector2        b[4])
{
  gdouble c00 = 0.0, c01 = 0.0, c11 = 0.0;
  gdouble x0  = 0.0, x1  = 0.0;
  gdouble det, a1, a2, length;
  gint    i;

  b[0] = p[0];
  b[3] = p[n - 1];

  for (i = 0; i < n; i++)
    {
      gdouble     t  = u[i];
      gdouble     s  = 1.0 - t;
      gdouble     b0 = s * s * s;
      gdouble     b1 = 3 * s * s * t;
      gdouble     b2 = 3 * s * t * t;
      gdouble     b3 = t * t * t;
      GimpVector2 v1 = { t1.x * b1, t1.y * b1 };
      GimpVector2 v2 = { t2.x * b2, t2.y * b2 };
      GimpVector2 d;

      d.x = p[i].x - (b[0].x * (b0 + b1) + b[3].x * (b2 + b3));
      d.y = p[i].y - (b[0].y * (b0 + b1) + b[3].y * (b2 + b3));

      c00 += gimp_vector2_inner_product (&v1, &v1);
      c01 += gimp_vector2_inner_product (&v1, &v2);
      c11 += gimp_vector2_inner_product (&v2, &v2);
      x0  += gimp_vector2_inner_product (&v1, &d);
      x1  += gimp_vector2_inner_product (&v2, &d);
    }

  length = hypot (b[3].x - b[0].x, b[3].y - b[0].y);
  det    = c00 * c11 - c01 * c01;

  if (fabs (det) > 1e-9 * MAX (c00 * c11, 1e-9))
    {
      a1 = (x0 * c11 - x1 * c01) / det;
      a2 = (c00 * x1 - c01 * x0) / det;
    }
  else
    {
      a1 = a2 = 0.0;
    }

  if (a1 < 1e-3 * length || a2 < 1e-3 * length)
    a1 = a2 = length / 3.0;

  b[1].x = b[0].x + t1.x * a1;
  b[1].y = b[0].y + t1.y * a1;
  b[2].x = b[3].x + t2.x * a2;
  b[2].y = b[3].y + t2.y * a2;
}

/*  one Newton step towards the parameter of the nearest point  */
static gdouble
improve_parameter (const GimpVector2  b[4],
                   const GimpVector2 *p,
                   gdouble            u)
{
  GimpVector2 q = bezier_point (b, u);
  GimpVector2 d1, d2;
  gdouble     s = 1.0 - u;
  gdouble     num, den;

  d1.x = 3 * (s * s * (b[1].x - b[0].x) + 2 * s * u * (b[2].x - b[1].x) +
              u * u * (b[3].x - b[2].x));
  d1.y = 3 * (s * s * (b[1].y - b[0].y) + 2 * s * u * (b[2].y - b[1].y) +
              u * u * (b[3].y - b[2].y));
  d2.x = 6 * (s * (b[2].x - 2 * b[1].x + b[0].x) +
              u * (b[3].x - 2 * b[2].x + b[1].x));
  d2.y = 6 * (s * (b[2].y - 2 * b[1].y + b[0].y) +
              u * (b[3].y - 2 * b[2].y + b[1].y));

  num = (q.x - p->x) * d1.x + (q.y - p->y) * d1.y;
  den = (d1.x * d1.x + d1.y * d1.y +
         (q.x - p->x) * d2.x + (q.y - p->y) * d2.y);

  if (fabs (den) < 1e-9)
    return u;

  return CLAMP (u - num / den, 0.0, 1.0);
}

/*  Appends two control points and the end point for each curve. This is
 *  Philip J. Schneider's algorithm from "Graphics Gems".
 */
static void
fit_curve (GArray            *coords,
           const GimpVector2 *p,
           gint               n,
           GimpVector2        t1,
           GimpVector2        t2,
           gdouble            tolerance)
{
  GimpVector2  b[4];
  GimpVector2  middle;
  gdouble     *u;
  gdouble      max_error = 0.0;
  gint         split     = n / 2;
  gint         i, pass;

  if (n <= 2)
    {
      gdouble length = hypot (p[n - 1].x - p[0].x, p[n - 1].y - p[0].y) / 3.0;

      b[1].x = p[0].x + t1.x * length;
      b[1].y = p[0].y + t1.y * length;
      b[2].x = p[n - 1].x + t2.x * length;
      b[2].y = p[n - 1].y + t2.y * length;

      append_coords (coords, &b[1]);
      append_coords (coords, &b[2]);
      append_coords (coords, &p[n - 1]);
      return;
    }

  u    = g_new (gdouble, n);
  u[0] = 0.0;

  for (i = 1; i < n; i++)
    u[i] = u[i - 1] + hypot (p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);

  for (i = 1; i < n; i++)
    u[i] /= u[n - 1];

  for (pass = 0; pass < 6; pass++)
    {
      fit_controls (p, u, n, t1, t2, b);

      max_error = 0.0;

      for (i = 1; i < n - 1; i++)
        {
          GimpVector2 q     = bezier_point (b, u[i]);
          gdouble     error = hypot (q.x - p[i].x, q.y - p[i].y);

          if (error > max_error)
            {
              max_error = error;
              split     = i;
            }
        }

      if (max_error <= tolerance || max_error > 5.0 * tolerance)
        break;

      for (i = 1; i < n - 1; i++)
        u[i] = improve_parameter (b, &p[i], u[i]);
    }

  g_free (u);

  if (max_error <= tolerance)
    {
      append_coords (coords, &b[1]);
      append_coords (coords, &b[2]);
      append_coords (coords, &b[3]);
      return;
    }

  middle = direction (&p[MIN (split + 2, n - 1)], &p[MAX (split - 2, 0)]);

  if (gimp_vector2_length (&middle) == 0.0)
    middle = direction (&p[split], &p[split - 1]);

  fit_curve (coords, p, split + 1, t1, middle, tolerance);

  gimp_vector2_neg (&middle);
  fit_curve (coords, p + split, n - split, middle, t2, tolerance);
}

/*  the direction in which the line leaves the end @from  */
static GimpVector2
end_direction (const GimpVector2 *p,
               gint               from,
               gint               to)
{
  gint        step = (to > from) ? 1 : -1;
  GimpVector2 dir  = { 0.0, 0.0 };
  gint        i;

  for (i = from + step; ; i += step)
    {
      dir = direction (&p[from], &p[i]);

      if (i == to || hypot (p[i].x - p[from].x, p[i].y - p[from].y) >= 4.0)
        break;
    }

  return dir;
}

GimpStroke *
gimp_bezier_stroke_new_fitted (const GimpCoords *points,
                               gint              n_points,
                               gdouble           tolerance,
                               gboolean          closed)
{
  GArray      *coords;
  GimpVector2 *p;
  gdouble     *turn;
  GimpStroke  *stroke;
  gint         n = 0;
  gint         start;
  gint         i;

  g_return_val_if_fail (points != NULL, NULL);
  g_return_val_if_fail (n_points > 0, NULL);

  tolerance = MAX (tolerance, 0.1);
  p         = g_new (GimpVector2, n_points + 1);

  for (i = 0; i < n_points; i++)
    if (n == 0 || hypot (points[i].x - p[n - 1].x,
                         points[i].y - p[n - 1].y) >= 0.25)
      {
        p[n].x = points[i].x;
        p[n].y = points[i].y;
        n++;
      }

  if (closed && n > 2)
    {
      while (n > 3 && hypot (p[n - 1].x - p[0].x, p[n - 1].y - p[0].y) < 0.25)
        n--;

      p[n++] = p[0];
    }
  else
    {
      closed = FALSE;
    }

  coords = g_array_new (FALSE, FALSE, sizeof (GimpCoords));
  append_coords (coords, &p[0]);
  append_coords (coords, &p[0]);

  /*  how sharply the line turns at each point  */
  turn = g_new0 (gdouble, n);

  for (i = 1; i < n - 1; i++)
    {
      GimpVector2 in, out;
      gint        a = i - 1;
      gint        b = i + 1;

      while (a > 0 &&
             hypot (p[a].x - p[i].x, p[a].y - p[i].y) < CORNER_DISTANCE)
        a--;
      while (b < n - 1 &&
             hypot (p[b].x - p[i].x, p[b].y - p[i].y) < CORNER_DISTANCE)
        b++;

      in  = direction (&p[a], &p[i]);
      out = direction (&p[i], &p[b]);

      turn[i] = acos (CLAMP (gimp_vector2_inner_product (&in, &out),
                             -1.0, 1.0));
    }

  for (start = 0, i = 1; i < n; i++)
    {
      gboolean corner = (i == n - 1);

      if (! corner && turn[i] > CORNER_ANGLE)
        {
          gint k;

          corner = TRUE;

          /*  only the sharpest point of a turn  */
          for (k = i - 1;
               k > start && hypot (p[k].x - p[i].x,
                                   p[k].y - p[i].y) < CORNER_DISTANCE;
               k--)
            corner = corner && turn[k] < turn[i];

          for (k = i + 1;
               k < n - 1 && hypot (p[k].x - p[i].x,
                                   p[k].y - p[i].y) < CORNER_DISTANCE;
               k++)
            corner = corner && turn[k] <= turn[i];
        }

      if (corner)
        {
          fit_curve (coords, p + start, i - start + 1,
                     end_direction (p, start, i),
                     end_direction (p, i, start),
                     tolerance);
          start = i;
        }
    }

  if (closed)
    {
      /*  the last point is the first one, move its control point there  */
      GimpCoords *c = (GimpCoords *) coords->data;

      c[0] = c[coords->len - 2];
      g_array_set_size (coords, coords->len - 2);
    }
  else
    {
      append_coords (coords, &p[n - 1]);
    }

  stroke = gimp_bezier_stroke_new_from_coords ((GimpCoords *) coords->data,
                                               coords->len, closed);

  g_array_free (coords, TRUE);
  g_free (turn);
  g_free (p);

  return stroke;
}

/*  The length of the handle that turns a chord into an arc of a circle, when
 *  the handle and the chord enclose @angle.
 */
static gdouble
handle_length (gdouble chord,
               gdouble angle)
{
  gdouble c = cos (MIN (fabs (angle), G_PI * 0.75) / 2.0);

  return chord / (3.0 * c * c);
}

GimpStroke *
gimp_bezier_stroke_new_smooth (const GimpCoords *points,
                               const gboolean   *corners,
                               gint              n_points,
                               gboolean          closed)
{
  GimpVector2 *p;
  GimpVector2 *tangent;
  GArray      *coords;
  GimpStroke  *stroke;
  gint         n = n_points;
  gint         i;

  g_return_val_if_fail (points != NULL, NULL);
  g_return_val_if_fail (n_points > 0, NULL);

  if (n < 3)
    closed = FALSE;

  p       = g_new  (GimpVector2, n);
  tangent = g_new0 (GimpVector2, n);

  for (i = 0; i < n; i++)
    {
      p[i].x = points[i].x;
      p[i].y = points[i].y;
    }

  /*  the tangent of the circle through a point and its two neighbors  */
  for (i = 0; i < n; i++)
    {
      const GimpVector2 *prev = &p[(i + n - 1) % n];
      const GimpVector2 *next = &p[(i + 1) % n];
      GimpVector2        in, out;
      gdouble            l_in, l_out;

      if ((corners && corners[i]) || (! closed && (i == 0 || i == n - 1)))
        continue;

      in    = direction (prev, &p[i]);
      out   = direction (&p[i], next);
      l_in  = hypot (p[i].x - prev->x, p[i].y - prev->y);
      l_out = hypot (next->x - p[i].x, next->y - p[i].y);

      tangent[i].x = in.x * l_out + out.x * l_in;
      tangent[i].y = in.y * l_out + out.y * l_in;

      if (gimp_vector2_length (&tangent[i]) > 1e-6)
        {
          gimp_vector2_normalize (&tangent[i]);
        }
      else
        {
          tangent[i].x = -in.y;
          tangent[i].y = in.x;
        }
    }

  coords = g_array_new (FALSE, FALSE, sizeof (GimpCoords));

  for (i = 0; i < n; i++)
    {
      gint side;

      for (side = -1; side <= 1; side += 2)
        {
          gint        k     = i + side;
          GimpVector2 c     = p[i];
          gboolean    exists = closed || (k >= 0 && k < n);

          k = (k + n) % n;

          if (exists)
            {
              GimpVector2 chord  = direction (&p[i], &p[k]);
              gdouble     length = hypot (p[k].x - p[i].x, p[k].y - p[i].y);
              GimpVector2 dir    = { 0.0, 0.0 };

              if (gimp_vector2_length (&tangent[i]) > 0.0)
                {
                  dir.x = tangent[i].x * side;
                  dir.y = tangent[i].y * side;
                }
              else if (! (corners && corners[i]) &&
                       gimp_vector2_length (&tangent[k]) > 0.0)
                {
                  /*  the end of an open curve: mirror the direction at the
                   *  neighbor, that makes the segment an arc
                   */
                  GimpVector2 v;
                  gdouble     d;

                  v.x = -side * tangent[k].x;
                  v.y = -side * tangent[k].y;
                  d   = gimp_vector2_inner_product (&v, &chord);

                  dir.x = v.x - 2.0 * d * chord.x;
                  dir.y = v.y - 2.0 * d * chord.y;
                }

              if (gimp_vector2_length (&dir) > 0.0)
                {
                  gdouble cosine = gimp_vector2_inner_product (&dir, &chord);
                  gdouble l;

                  l = handle_length (length,
                                     acos (CLAMP (cosine, -1.0, 1.0)));
                  l = MIN (l, length * 1.5);

                  c.x += dir.x * l;
                  c.y += dir.y * l;
                }
            }

          append_coords (coords, &c);

          if (side < 0)
            append_coords (coords, &p[i]);
        }
    }

  stroke = gimp_bezier_stroke_new_from_coords ((GimpCoords *) coords->data,
                                               coords->len, closed);

  g_array_free (coords, TRUE);
  g_free (tangent);
  g_free (p);

  return stroke;
}
