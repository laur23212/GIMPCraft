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

/* gimppaper.c — The plain surface that a poster is drawn on.
 *
 * exports: gimp_paper_find(), gimp_paper_free(), gimp_paper_get(),
 *          gimp_paper_fill(), gimp_paper_differs()
 * used_by: app/core/gimpimage-editable.c
 * rules:   only the C library, GLib and gimpinpaint.h, so that it can be tried
 *          without GIMP
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <glib-object.h>

#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpinpaint.h"
#include "gimppaper.h"


#define CELLS      360      /*  along the longer side                       */
#define STEP       0.016f   /*  between cells, more than this is an edge    */
#define SAME       0.03f    /*  other parts of the paper, behind something  */
#define ROUGH      0.05f    /*  more grain than this is no paper            */
#define MIN_AREA   0.18     /*  of the picture                              */
#define MIN_EDGE   0.10     /*  of its edge                                 */
#define TILE       64       /*  pixels of grain                             */


struct _GimpPaper
{
  gint    cell;         /*  pixels                                      */
  gint    columns;
  gint    rows;
  gfloat *colors;       /*  four for each cell                          */
  gfloat  low;          /*  this may be grain                           */
  gfloat  high;         /*  this is not                                 */
  gfloat *grain;        /*  TILE * TILE * 3, or NULL                    */
};


static inline gfloat
distance (const gfloat *a,
          const gfloat *b)
{
  return MAX (fabsf (a[0] - b[0]), MAX (fabsf (a[1] - b[1]), fabsf (a[2] - b[2])));
}

static gint
compare_floats (gconstpointer a,
                gconstpointer b)
{
  gfloat x = *(const gfloat *) a;
  gfloat y = *(const gfloat *) b;

  return x < y ? -1 : x > y;
}

/*  Carries the color of the @known cells on to all others  */
static void
spread (GimpPaper    *paper,
        const gfloat *cells,
        const guchar *known)
{
  gint    n    = paper->columns * paper->rows;
  guchar *hole = g_new (guchar, n);
  gint    x, y, i;

  memcpy (paper->colors, cells, n * 4 * sizeof (gfloat));

  /*  the cells next to something have a bit of it in them  */
  for (y = 0; y < paper->rows; y++)
    for (x = 0; x < paper->columns; x++)
      {
        gint dx, dy;

        i       = y * paper->columns + x;
        hole[i] = ! known[i];

        for (dy = -1; dy <= 1; dy++)
          for (dx = -1; dx <= 1; dx++)
            if (x + dx >= 0 && x + dx < paper->columns &&
                y + dy >= 0 && y + dy < paper->rows    &&
                ! known[i + dy * paper->columns + dx])
              hole[i] = 1;

        paper->colors[4 * i + 3] = 1.0f;
      }

  if (memchr (hole, 0, n) && memchr (hole, 1, n))
    gimp_inpaint_membrane (paper->colors, hole, paper->columns, paper->rows);

  g_free (hole);
}

/*  Some of the grain, from a place where there is nothing else  */
static void
find_grain (GimpPaper    *paper,
            const gfloat *pixels,
            const guchar *unknown,
            gint          width,
            gint          height)
{
  gint x, y, u, v, c;

  for (y = 0; y + TILE <= height; y += TILE / 2)
    for (x = 0; x + TILE <= width; x += TILE / 2)
      {
        gboolean clean = TRUE;

        for (v = 0; v < TILE && clean; v++)
          for (u = 0; u < TILE && clean; u++)
            {
              gsize i = (gsize) (y + v) * width + x + u;

              clean = (! (unknown && unknown[i]) &&
                       gimp_paper_differs (paper, x + u, y + v, pixels + 4 * i) < 2);
            }

        if (! clean)
          continue;

        paper->grain = g_new (gfloat, TILE * TILE * 3);

        for (v = 0; v < TILE; v++)
          for (u = 0; u < TILE; u++)
            {
              gfloat color[3];

              gimp_paper_get (paper, x + u, y + v, color);

              for (c = 0; c < 3; c++)
                paper->grain[3 * (v * TILE + u) + c] =
                  pixels[4 * ((gsize) (y + v) * width + x + u) + c] - color[c];
            }

        return;
      }
}


/*  public functions  */

GimpPaper *
gimp_paper_find (const gfloat *pixels,
                 const guchar *unknown,
                 gint          width,
                 gint          height)
{
  GimpPaper *paper = g_new0 (GimpPaper, 1);
  gfloat    *cells;
  gfloat    *noise;
  guchar    *known;
  gint      *region;
  gint      *todo;
  gint       n;
  gint       n_regions = 0;
  gint       best      = -1;
  gint       best_area = 0;
  gint       x, y, c, i, pass;

  paper->cell    = MAX (1, (MAX (width, height) + CELLS - 1) / CELLS);
  paper->columns = (width  + paper->cell - 1) / paper->cell;
  paper->rows    = (height + paper->cell - 1) / paper->cell;

  n             = paper->columns * paper->rows;
  paper->colors = g_new (gfloat, n * 4);
  cells         = g_new0 (gfloat, n * 4);
  noise         = g_new0 (gfloat, n);
  known         = g_new0 (guchar, n);
  region        = g_new (gint, n);
  todo          = g_new (gint, n);

  for (y = 0; y < paper->rows; y++)
    for (x = 0; x < paper->columns; x++)
      {
        gdouble sum[3]    = { 0.0, };
        gdouble square[3] = { 0.0, };
        gint    count     = 0;
        gint    all       = 0;
        gint    u, v;

        i = y * paper->columns + x;

        for (v = y * paper->cell; v < MIN (height, (y + 1) * paper->cell); v++)
          for (u = x * paper->cell; u < MIN (width, (x + 1) * paper->cell); u++)
            {
              gsize         at = (gsize) v * width + u;
              const gfloat *p  = pixels + 4 * at;

              all++;
              if (unknown && unknown[at])
                continue;

              for (c = 0; c < 3; c++)
                {
                  sum[c]    += p[c];
                  square[c] += p[c] * p[c];
                }
              count++;
            }

        region[i] = -1;

        /*  mostly unknown  */
        if (count * 3 < all)
          {
            noise[i] = 1.0f;
            continue;
          }

        for (c = 0; c < 3; c++)
          {
            cells[4 * i + c] = sum[c] / count;
            noise[i] = MAX (noise[i],
                            sqrt (MAX (0.0, square[c] / count - SQR (sum[c] / count))));
          }
        cells[4 * i + 3] = 1.0f;
      }

  /*  what is connected without an edge in between  */
  for (gint start = 0; start < n; start++)
    {
      gint n_todo = 0;
      gint area   = 0;
      gint edge   = 0;

      if (region[start] >= 0 || noise[start] > ROUGH)
        continue;

      region[start]  = n_regions;
      todo[n_todo++] = start;

      while (n_todo > 0)
        {
          gint k = todo[--n_todo];
          gint d;

          x = k % paper->columns;
          y = k / paper->columns;

          area++;
          edge += (x == 0 || y == 0 || x == paper->columns - 1 || y == paper->rows - 1);

          for (d = 0; d < 4; d++)
            {
              gint u = x + (d == 0) - (d == 1);
              gint v = y + (d == 2) - (d == 3);
              gint j = v * paper->columns + u;

              if (u >= 0 && v >= 0 && u < paper->columns && v < paper->rows &&
                  region[j] < 0 && noise[j] <= ROUGH &&
                  distance (cells + 4 * k, cells + 4 * j) < STEP)
                {
                  region[j]      = n_regions;
                  todo[n_todo++] = j;
                }
            }
        }

      if (edge >= MIN_EDGE * 2 * (paper->columns + paper->rows) && area > best_area)
        {
          best      = n_regions;
          best_area = area;
        }

      n_regions++;
    }

  if (best >= 0)
    {
      for (i = 0; i < n; i++)
        known[i] = region[i] == best;

      /*  the same paper may go on at the other side of something  */
      for (pass = 0; pass < 2; pass++)
        {
          spread (paper, cells, known);

          for (i = 0, best_area = 0; i < n; i++)
            {
              known[i] = (noise[i] <= ROUGH &&
                          distance (cells + 4 * i, paper->colors + 4 * i) <
                          (region[i] == best ? 2.0f * SAME : SAME));
              best_area += known[i];
            }
        }
    }

  if (best < 0 || best_area < MIN_AREA * n)
    {
      g_clear_pointer (&paper, gimp_paper_free);
    }
  else
    {
      gfloat *sorted = g_new (gfloat, n);
      gint    count  = 0;

      spread (paper, cells, known);

      for (i = 0; i < n; i++)
        if (known[i])
          sorted[count++] = noise[i];

      qsort (sorted, count, sizeof (gfloat), compare_floats);
      paper->low  = CLAMP (4.0f * sorted[count / 2], 0.012f, 0.09f);
      paper->high = MAX (0.055f, 1.6f * paper->low);

      if (sorted[count / 2] > 0.002f)
        find_grain (paper, pixels, unknown, width, height);

      g_free (sorted);
    }

  g_free (cells);
  g_free (noise);
  g_free (known);
  g_free (region);
  g_free (todo);

  return paper;
}

void
gimp_paper_free (GimpPaper *paper)
{
  if (paper)
    {
      g_free (paper->colors);
      g_free (paper->grain);
      g_free (paper);
    }
}

void
gimp_paper_get (const GimpPaper *paper,
                gint             x,
                gint             y,
                gfloat          *color)
{
  gfloat        fx = CLAMP ((x + 0.5f) / paper->cell - 0.5f, 0.0f, paper->columns - 1.0f);
  gfloat        fy = CLAMP ((y + 0.5f) / paper->cell - 0.5f, 0.0f, paper->rows    - 1.0f);
  gint          x0 = fx;
  gint          y0 = fy;
  gint          x1 = MIN (x0 + 1, paper->columns - 1);
  gint          y1 = MIN (y0 + 1, paper->rows    - 1);
  const gfloat *a  = paper->colors + 4 * (y0 * paper->columns + x0);
  const gfloat *b  = paper->colors + 4 * (y0 * paper->columns + x1);
  const gfloat *d  = paper->colors + 4 * (y1 * paper->columns + x0);
  const gfloat *e  = paper->colors + 4 * (y1 * paper->columns + x1);
  gint          c;

  fx -= x0;
  fy -= y0;

  for (c = 0; c < 3; c++)
    color[c] = ((a[c] * (1.0f - fx) + b[c] * fx) * (1.0f - fy) +
                (d[c] * (1.0f - fx) + e[c] * fx) * fy);
}

void
gimp_paper_fill (const GimpPaper *paper,
                 gint             x,
                 gint             y,
                 gfloat          *pixel)
{
  gint c;

  gimp_paper_get (paper, x, y, pixel);

  if (paper->grain)
    {
      /*  there and back, so that the tiles have no edges  */
      gint u = x % (2 * TILE);
      gint v = y % (2 * TILE);

      if (u >= TILE)
        u = 2 * TILE - 1 - u;
      if (v >= TILE)
        v = 2 * TILE - 1 - v;

      for (c = 0; c < 3; c++)
        pixel[c] += paper->grain[3 * (v * TILE + u) + c];
    }

  for (c = 0; c < 3; c++)
    pixel[c] = CLAMP (pixel[c], 0.0f, 1.0f);
  pixel[3] = 1.0f;
}

gint
gimp_paper_differs (const GimpPaper *paper,
                    gint             x,
                    gint             y,
                    const gfloat    *pixel)
{
  gfloat color[3];
  gfloat d;

  gimp_paper_get (paper, x, y, color);
  d = distance (color, pixel);

  return d > paper->high ? 2 : d > paper->low;
}
