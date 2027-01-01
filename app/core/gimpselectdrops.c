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

/* gimpselectdrops.c — Selects little by little, while the pointer moves.
 *
 * exports: see gimpselectdrops.h
 * used_by: app/tools/gimppaintselecttool.c, app/tests/test-select-drops.c
 * related: app/core/gimpsegmentation.cc — the exact edges at the end
 *          app/core/gimpimage-select-search.c — finds whole things instead
 * rules:   a drop never gets further than REACH times the brush, so that nothing far
 *          away is selected by surprise. No neural network, it has to be instant
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | live selection brushes | created
 *
 * A drop falls in the middle of the brush and spreads to its neighbors. Each step
 * costs something: a little for the way, more for a change of the color, and even
 * more where the colors are not like those in the middle. What can be reached for
 * less than 1 belongs to the drop. So it flows along a sleeve and stops at its edge.
 *
 * With a large brush all this is done in a smaller copy of the image. The edges of
 * the whole stroke are only made exact at the end.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpsegmentation.h"
#include "gimpselectdrops.h"


#define MAX_RADIUS  22.0    /*  of the brush, in the small copy              */
#define CORE        0.35    /*  of the radius, this is always selected       */
#define REACH       1.5     /*  of the radius, no drop gets further          */
#define CALM        2.5     /*  a change of the color that is only noise     */
#define EDGE        11.0    /*  a change that costs as much as all of it     */
#define ALIKE       9.0     /*  how different the colors in one thing are    */
#define TILE        256     /*  pixels, see find_edges()                     */
#define OTHER       30.0    /*  so much more, and it is another thing        */


struct _GimpSelectDrops
{
  GeglBuffer    *colors;
  GeglBuffer    *selection;
  gint           selection_x;
  gint           selection_y;
  gboolean       subtract;

  gdouble        scale;     /*  from @colors to the small copy  */
  gdouble        radius;    /*  this and all below in the small copy  */
  gint           width;
  gint           height;
  guchar        *wet;       /*  what the drops cover  */
  GeglRectangle  touched;

  gint           size;      /*  of the square around a drop  */
  gfloat        *lab;
  gfloat        *soft;
  gfloat        *before;    /*  the selection  */
  gfloat        *cost;
  gint          *heap;
  gfloat        *heap_cost;
  gint           heap_n;
  gint           heap_max;
};


/*  private functions  */

static void
heap_push (GimpSelectDrops *drops,
           gint             index,
           gfloat           cost)
{
  gint i;

  if (drops->heap_n == drops->heap_max)
    {
      drops->heap_max *= 2;
      drops->heap      = g_renew (gint,   drops->heap,      drops->heap_max);
      drops->heap_cost = g_renew (gfloat, drops->heap_cost, drops->heap_max);
    }

  for (i = drops->heap_n++; i > 0; i = (i - 1) / 2)
    {
      gint parent = (i - 1) / 2;

      if (drops->heap_cost[parent] <= cost)
        break;

      drops->heap[i]      = drops->heap[parent];
      drops->heap_cost[i] = drops->heap_cost[parent];
    }

  drops->heap[i]      = index;
  drops->heap_cost[i] = cost;
}

static gint
heap_pop (GimpSelectDrops *drops,
          gfloat          *cost)
{
  gint   first = drops->heap[0];
  gint   last;
  gfloat last_cost;
  gint   i = 0;

  *cost = drops->heap_cost[0];

  drops->heap_n--;
  last      = drops->heap[drops->heap_n];
  last_cost = drops->heap_cost[drops->heap_n];

  while (2 * i + 1 < drops->heap_n)
    {
      gint child = 2 * i + 1;

      if (child + 1 < drops->heap_n &&
          drops->heap_cost[child + 1] < drops->heap_cost[child])
        child++;

      if (last_cost <= drops->heap_cost[child])
        break;

      drops->heap[i]      = drops->heap[child];
      drops->heap_cost[i] = drops->heap_cost[child];
      i = child;
    }

  drops->heap[i]      = last;
  drops->heap_cost[i] = last_cost;

  return first;
}

/*  The grain of a photo is no edge  */
static void
smooth (const gfloat *in,
        gfloat       *out,
        gint          width,
        gint          height)
{
  gint x, y, c, i, j;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      for (c = 0; c < 3; c++)
        {
          gfloat sum    = 0.0f;
          gfloat weight = 0.0f;

          for (j = MAX (0, y - 1); j <= MIN (height - 1, y + 1); j++)
            for (i = MAX (0, x - 1); i <= MIN (width - 1, x + 1); i++)
              {
                gfloat w = (i == x ? 2.0f : 1.0f) * (j == y ? 2.0f : 1.0f);

                sum    += w * in[3 * (j * width + i) + c];
                weight += w;
              }

          out[3 * (y * width + x) + c] = sum / weight;
        }
}

static inline gfloat
distance (const gfloat *a,
          const gfloat *b)
{
  return sqrtf (SQR (a[0] - b[0]) + SQR (a[1] - b[1]) + SQR (a[2] - b[2]));
}

/*  Whether the drops or the selection before cover it. To take something away, what
 *  was not selected counts like that
 */
static inline gboolean
is_covered (const GimpSelectDrops *drops,
            const GeglRectangle   *area,
            gint                   x,
            gint                   y)
{
  if (x < area->x || y < area->y ||
      x >= area->x + area->width || y >= area->y + area->height)
    return FALSE;

  return (drops->wet[(gsize) y * drops->width + x] ||
          (drops->before[(y - area->y) * area->width + x - area->x] > 0.5f) !=
          drops->subtract);
}

/*  how much of a pixel is wet, smooth between them  */
static gfloat
get_wet (const GimpSelectDrops *drops,
         gdouble                x,
         gdouble                y)
{
  gint   x0 = floor (x);
  gint   y0 = floor (y);
  gfloat fx = x - x0;
  gfloat fy = y - y0;
  gint   x1 = CLAMP (x0 + 1, 0, drops->width  - 1);
  gint   y1 = CLAMP (y0 + 1, 0, drops->height - 1);

  if (x < -1.0 || y < -1.0 || x > drops->width || y > drops->height)
    return 0.0f;

  x0 = CLAMP (x0, 0, drops->width  - 1);
  y0 = CLAMP (y0, 0, drops->height - 1);

#define WET(u, v) drops->wet[(gsize) (v) * drops->width + (u)]

  return ((WET (x0, y0) * (1.0f - fx) + WET (x1, y0) * fx) * (1.0f - fy) +
          (WET (x0, y1) * (1.0f - fx) + WET (x1, y1) * fx) * fy);

#undef WET
}

typedef struct
{
  GeglBuffer    *colors;
  GeglBuffer    *mask;
  GeglBuffer    *exact;
  GeglRectangle  area;
  gint           radius;
  gboolean       antialias;
  gint           columns;
} Edges;

/*  Several pieces at the same time, and only those with an edge in them. They overlap,
 *  so that nobody sees where one ends
 */
static void
find_edges (gsize    offset,
            gsize    size,
            gpointer data)
{
  Edges *edges = data;
  gsize  i;

  for (i = offset; i < offset + size; i++)
    {
      gint           margin = 4 * edges->radius + 8;
      GeglRectangle  tile;
      GeglRectangle  around;
      GeglBuffer    *colors;
      GeglBuffer    *mask;
      GeglBuffer    *exact;
      gfloat        *pixels;
      gsize          n, k;

      tile.x      = edges->area.x + (i % edges->columns) * TILE;
      tile.y      = edges->area.y + (i / edges->columns) * TILE;
      tile.width  = TILE;
      tile.height = TILE;
      gegl_rectangle_intersect (&tile, &tile, &edges->area);

      around.x      = tile.x - margin;
      around.y      = tile.y - margin;
      around.width  = tile.width  + 2 * margin;
      around.height = tile.height + 2 * margin;
      gegl_rectangle_intersect (&around, &around, &edges->area);

      n      = (gsize) around.width * around.height;
      pixels = g_new (gfloat, n);
      gegl_buffer_get (edges->mask, &around, 1.0, babl_format ("Y float"), pixels,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (k = 1; k < n && pixels[k] == pixels[0]; k++);

      if (k < n)
        {
          colors = gegl_buffer_create_sub_buffer (edges->colors, &around);
          mask   = gegl_buffer_new (&around, babl_format ("Y float"));
          gegl_buffer_set (mask, &around, 0, babl_format ("Y float"), pixels,
                           GEGL_AUTO_ROWSTRIDE);

          exact = gimp_segmentation_snap_to_edges (colors, mask, edges->radius,
                                                   edges->antialias);
          if (exact)
            {
              gegl_buffer_get (exact, &tile, 1.0, babl_format ("Y float"), pixels,
                               GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
              gegl_buffer_set (edges->exact, &tile, 0, babl_format ("Y float"),
                               pixels, GEGL_AUTO_ROWSTRIDE);
              g_object_unref (exact);
            }

          g_object_unref (mask);
          g_object_unref (colors);
        }

      g_free (pixels);
    }
}


/*  public functions  */

GimpSelectDrops *
gimp_select_drops_new (GeglBuffer *colors,
                       GeglBuffer *selection,
                       gint        selection_x,
                       gint        selection_y,
                       gdouble     radius,
                       gboolean    subtract)
{
  GimpSelectDrops     *drops;
  const GeglRectangle *extent;
  gsize                n;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (selection), NULL);

  extent = gegl_buffer_get_extent (colors);
  radius = MAX (radius, 0.5);

  drops = g_new0 (GimpSelectDrops, 1);

  drops->colors      = g_object_ref (colors);
  drops->selection   = gegl_buffer_dup (selection);
  drops->selection_x = selection_x;
  drops->selection_y = selection_y;
  drops->subtract    = subtract;
  drops->scale       = MIN (1.0, MAX_RADIUS / radius);
  drops->radius      = radius * drops->scale;
  drops->width       = MAX (1, (gint) ceil (extent->width  * drops->scale));
  drops->height      = MAX (1, (gint) ceil (extent->height * drops->scale));
  drops->wet         = g_try_new0 (guchar, (gsize) drops->width * drops->height);

  drops->size        = 2 * (gint) ceil (REACH * drops->radius + 2.0) + 1;
  n                  = (gsize) drops->size * drops->size;
  drops->lab         = g_new (gfloat, 3 * n);
  drops->soft        = g_new (gfloat, 3 * n);
  drops->before      = g_new (gfloat, n);
  drops->cost        = g_new (gfloat, n);
  drops->heap_max    = 4 * n;
  drops->heap        = g_new (gint,   drops->heap_max);
  drops->heap_cost   = g_new (gfloat, drops->heap_max);

  if (! drops->wet)
    g_clear_pointer (&drops, gimp_select_drops_free);

  return drops;
}

void
gimp_select_drops_free (GimpSelectDrops *drops)
{
  if (! drops)
    return;

  g_object_unref (drops->colors);
  g_object_unref (drops->selection);
  g_free (drops->wet);
  g_free (drops->lab);
  g_free (drops->soft);
  g_free (drops->before);
  g_free (drops->cost);
  g_free (drops->heap);
  g_free (drops->heap_cost);
  g_free (drops);
}

gboolean
gimp_select_drops_add (GimpSelectDrops *drops,
                       gdouble          x,
                       gdouble          y,
                       GeglRectangle   *changed)
{
  const GeglRectangle *extent;
  GeglRectangle        area;
  GeglRectangle        there;
  gdouble              core;
  gfloat               mean[3] = { 0.0f, };
  gfloat               spread  = 0.0f;
  gfloat               alike;
  gfloat               step;
  gint                 n_core  = 0;
  gint                 left, top, right, bottom;
  gint                 i, j, k, pass;

  g_return_val_if_fail (drops != NULL, FALSE);

  extent = gegl_buffer_get_extent (drops->colors);
  x      = (x - extent->x) * drops->scale;
  y      = (y - extent->y) * drops->scale;

  if (! gegl_rectangle_intersect (&area,
                                  GEGL_RECTANGLE ((gint) floor (x) - drops->size / 2,
                                                  (gint) floor (y) - drops->size / 2,
                                                  drops->size, drops->size),
                                  GEGL_RECTANGLE (0, 0, drops->width, drops->height)))
    return FALSE;

  there    = area;
  there.x += floor (extent->x * drops->scale);
  there.y += floor (extent->y * drops->scale);

  gegl_buffer_get (drops->colors, &there, drops->scale,
                   babl_format ("CIE Lab float"), drops->lab,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  there    = area;
  there.x += floor (drops->selection_x * drops->scale);
  there.y += floor (drops->selection_y * drops->scale);

  gegl_buffer_get (drops->selection, &there, drops->scale,
                   babl_format ("Y float"), drops->before,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  smooth (drops->lab, drops->soft, area.width, area.height);

  for (i = 0; i < area.width * area.height; i++)
    drops->cost[i] = G_MAXFLOAT;

  drops->heap_n = 0;

  /*  where it falls. The smallest brush still covers the pixel below it  */
  core = MAX (CORE * drops->radius, 0.71);

  for (pass = 0; pass < 2; pass++)
    {
      for (j = 0; j < area.height; j++)
        for (i = 0; i < area.width; i++)
          if (hypot (area.x + i + 0.5 - x, area.y + j + 0.5 - y) <= core)
            {
              gint          index = j * area.width + i;
              const gfloat *p     = drops->soft + 3 * index;

              if (pass == 0)
                {
                  for (k = 0; k < 3; k++)
                    mean[k] += p[k];
                  n_core++;
                }
              else
                {
                  spread += distance (p, mean) / n_core;
                  drops->cost[index] = 0.0f;
                  heap_push (drops, index, 0.0f);
                }
            }

      if (! n_core)
        return FALSE;

      if (pass == 0)
        for (k = 0; k < 3; k++)
          mean[k] /= n_core;
    }

  alike = ALIKE + 2.0f * spread;
  step  = 1.0f / MAX ((REACH - CORE) * drops->radius, 1.0);

  while (drops->heap_n > 0)
    {
      gfloat cost;
      gint   index = heap_pop (drops, &cost);
      gint   px    = index % area.width;
      gint   py    = index / area.width;

      if (cost > drops->cost[index])
        continue;

      for (j = MAX (0, py - 1); j <= MIN (area.height - 1, py + 1); j++)
        for (i = MAX (0, px - 1); i <= MIN (area.width - 1, px + 1); i++)
          {
            gint    next = j * area.width + i;
            gfloat  way  = (i != px && j != py) ? G_SQRT2 : 1.0f;
            gfloat  total;
            gfloat  jump;
            gfloat  other;

            if (next == index)
              continue;

            jump  = distance (drops->soft + 3 * next, drops->soft + 3 * index) / way;
            other = distance (drops->soft + 3 * next, mean) - alike;
            total = (cost + way * (step +
                                   MAX (0.0f, jump - CALM) / EDGE +
                                   MAX (0.0f, other) / OTHER));

            if (total < 1.0f && total < drops->cost[next])
              {
                drops->cost[next] = total;
                heap_push (drops, next, total);
              }
          }
    }

  left  = area.x + area.width;
  top   = area.y + area.height;
  right = bottom = -1;

  /*  then the pinholes in it, and the gaps to what was selected before  */
  for (pass = 0; pass < 3; pass++)
    for (j = 0; j < area.height; j++)
      for (i = 0; i < area.width; i++)
        {
          gint    ix  = area.x + i;
          gint    iy  = area.y + j;
          guchar *wet = &drops->wet[(gsize) iy * drops->width + ix];

          if (*wet)
            continue;

          if (pass == 0)
            {
              *wet = drops->cost[j * area.width + i] < 1.0f;
            }
          else if (! is_covered (drops, &area, ix, iy))
            {
              gint n_around = 0;
              gint n_wet    = 0;

              for (k = 0; k < 9; k++)
                {
                  gint nx = ix + k % 3 - 1;
                  gint ny = iy + k / 3 - 1;

                  if (k != 4 && is_covered (drops, &area, nx, ny))
                    {
                      n_around++;
                      n_wet += drops->wet[(gsize) ny * drops->width + nx] != 0;
                    }
                }

              *wet = n_around >= 6 && n_wet > 0;
            }

          if (*wet)
            {
              left   = MIN (left,   ix);
              top    = MIN (top,    iy);
              right  = MAX (right,  ix);
              bottom = MAX (bottom, iy);
            }
        }

  if (right < 0)
    return FALSE;

  gegl_rectangle_bounding_box (&drops->touched, &drops->touched,
                               GEGL_RECTANGLE (left, top,
                                               right - left + 1, bottom - top + 1));

  if (changed)
    {
      changed->x      = extent->x + floor ((left - 1) / drops->scale);
      changed->y      = extent->y + floor ((top  - 1) / drops->scale);
      changed->width  = ceil ((right  - left + 3) / drops->scale) + 1;
      changed->height = ceil ((bottom - top  + 3) / drops->scale) + 1;

      gegl_rectangle_intersect (changed, changed, extent);
    }

  return TRUE;
}

void
gimp_select_drops_get_area (GimpSelectDrops     *drops,
                            gint                 x,
                            gint                 y,
                            const GeglRectangle *area,
                            gdouble              scale,
                            gfloat              *pixels)
{
  const GeglRectangle *extent;
  gint                 i, j;

  g_return_if_fail (drops != NULL && area != NULL && pixels != NULL);

  extent = gegl_buffer_get_extent (drops->colors);

  x += extent->x;
  y += extent->y;

  for (j = 0; j < area->height; j++)
    for (i = 0; i < area->width; i++)
      *pixels++ =
        get_wet (drops,
                 ((area->x + i + 0.5) / scale - x) * drops->scale - 0.5,
                 ((area->y + j + 0.5) / scale - y) * drops->scale - 0.5);
}

GeglBuffer *
gimp_select_drops_get_mask (GimpSelectDrops *drops,
                            gboolean         antialias,
                            gint            *x,
                            gint            *y)
{
  const GeglRectangle *extent;
  GeglRectangle        area;
  GeglBuffer          *colors;
  GeglBuffer          *mask;
  GeglBuffer          *exact;
  gfloat              *wet;
  gfloat              *pixels;
  gint                 margin;
  gsize                n, i;

  g_return_val_if_fail (drops != NULL && x != NULL && y != NULL, NULL);

  if (gegl_rectangle_is_empty (&drops->touched))
    return NULL;

  extent = gegl_buffer_get_extent (drops->colors);
  margin = ceil (2.5 / drops->scale) + 2;

  area.x      = extent->x + floor (drops->touched.x / drops->scale) - margin;
  area.y      = extent->y + floor (drops->touched.y / drops->scale) - margin;
  area.width  = ceil (drops->touched.width  / drops->scale) + 2 * margin + 1;
  area.height = ceil (drops->touched.height / drops->scale) + 2 * margin + 1;

  if (! gegl_rectangle_intersect (&area, &area, extent))
    return NULL;

  n      = (gsize) area.width * area.height;
  wet    = g_new (gfloat, n);
  pixels = g_new (gfloat, n);

  gimp_select_drops_get_area (drops, 0, 0, &area, 1.0, wet);

  /*  What was selected before is part of the thing, or there would be an edge where
   *  the two meet
   */
  gegl_buffer_get (drops->selection,
                   GEGL_RECTANGLE (area.x - extent->x + drops->selection_x,
                                   area.y - extent->y + drops->selection_y,
                                   area.width, area.height), 1.0,
                   babl_format ("Y float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < n; i++)
    pixels[i] = (wet[i] >= 0.5f || (pixels[i] > 0.5f) != drops->subtract) ? 1.0f : 0.0f;

  mask = gegl_buffer_new (&area, babl_format ("Y float"));
  gegl_buffer_set (mask, &area, 0, babl_format ("Y float"), pixels,
                   GEGL_AUTO_ROWSTRIDE);

  colors = gegl_buffer_create_sub_buffer (drops->colors, &area);

  if (drops->scale < 1.0)
    {
      Edges edges;

      edges.colors    = colors;
      edges.mask      = mask;
      edges.exact     = gegl_buffer_dup (mask);
      edges.area      = area;
      edges.radius    = ceil (1.5 / drops->scale);
      edges.antialias = antialias;
      edges.columns   = (area.width  + TILE - 1) / TILE;

      gegl_parallel_distribute_range (edges.columns *
                                      ((area.height + TILE - 1) / TILE), 1.0,
                                      find_edges, &edges);
      g_object_unref (mask);
      mask = edges.exact;
    }
  else if (antialias)
    {
      gimp_segmentation_smooth_edges (colors, mask);
    }

  g_object_unref (colors);

  gegl_buffer_get (mask, &area, 1.0, babl_format ("Y float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  /*  only near to where somebody painted  */
  {
    gint reach = ceil (2.0 / drops->scale);
    gint px, py;

    for (py = 0, i = 0; py < area.height; py++)
      for (px = 0; px < area.width; px++, i++)
        if (pixels[i] > 0.0f && wet[i] < 0.5f)
          {
            gboolean near = FALSE;
            gint     u, v;

            for (v = -2; v <= 2 && ! near; v++)
              for (u = -2; u <= 2 && ! near; u++)
                {
                  gint nx = px + u * reach / 2;
                  gint ny = py + v * reach / 2;

                  near = (nx >= 0 && ny >= 0 && nx < area.width && ny < area.height &&
                          wet[(gsize) ny * area.width + nx] >= 0.5f);
                }

            if (! near)
              pixels[i] = 0.0f;
          }
  }

  *x = area.x;
  *y = area.y;

  exact = gegl_buffer_new (GEGL_RECTANGLE (0, 0, area.width, area.height),
                           babl_format ("Y float"));
  gegl_buffer_set (exact, NULL, 0, babl_format ("Y float"), pixels,
                   GEGL_AUTO_ROWSTRIDE);

  g_object_unref (mask);
  g_free (pixels);
  g_free (wet);

  return exact;
}
