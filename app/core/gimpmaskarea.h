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

/* gimpmaskarea.h — Moves, resizes and softens the area of an effect.
 *
 * exports: GimpMaskArea, gimp_mask_area_get_reach(), gimp_mask_area_apply()
 * used_by: app/core/gimpimage-photo-jobs.c, android/engine/people.c
 * rules:   Only standard C and GLib. Include operations/gimpportrait.h before it.
 *          Every spot is resized around its own middle: below two eyes there are
 *          two of them, and they must not drift apart.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | area of effects | created
 */

#pragma once


/*  all are 0 for the area as it was found, and go from -1 to 1  */
typedef struct
{
  gfloat x, y;    /*  to the right and down, 1 is the distance of the eyes / 2  */
  gfloat size;    /*  1 is 2.5 times as large, -1 the other way round           */
  gfloat soft;    /*  1 fades out very slowly, -1 has a sharp edge              */
} GimpMaskArea;

#define GIMP_MASK_AREA_MAX_SPOTS 64

typedef struct
{
  gint    x1, y1, x2, y2;
  gdouble x, y;                /*  the middle  */
  gsize   n;
} GimpMaskSpot;


static inline gdouble
gimp_mask_area_get_scale (const GimpMaskArea *area)
{
  return pow (2.5, area->size);
}

static inline gint
gimp_mask_area_get_blur (const GimpMaskArea *area,
                         gdouble             unit)
{
  return area->soft > 0.0f ? (gint) rint (area->soft * 0.16 * unit) : 0;
}

/*  How far outside of its bounds a mask can get, when it is @size large. @unit is
 *  the distance of the eyes in pixels, or what fits as well
 */
static inline gint
gimp_mask_area_get_reach (const GimpMaskArea *area,
                          gdouble             unit,
                          gint                size)
{
  gdouble grow = MAX (gimp_mask_area_get_scale (area) - 1.0, 0.0);

  return (gint) ceil (grow * size / 2.0 +
                      0.5 * unit * MAX (fabs (area->x), fabs (area->y)) +
                      3.0 * gimp_mask_area_get_blur (area, unit)) + 2;
}

/*  Finds the parts of the mask which do not touch each other  */
static inline gint
gimp_mask_area_find_spots (const gfloat *mask,
                           gint          width,
                           gint          height,
                           GimpMaskSpot *spots)
{
  const gfloat  limit   = 0.25f;
  guchar       *seen    = g_new0 (guchar, (gsize) width * height);
  gint         *stack   = g_new (gint, (gsize) width * height);
  gint          n_spots = 0;
  gsize         largest = 0;
  gint          i, k, n;

  for (i = 0; i < width * height; i++)
    {
      GimpMaskSpot spot = { width, height, -1, -1, 0.0, 0.0, 0 };
      gdouble      sum  = 0.0;
      gint         n_stack = 0;

      if (seen[i] || mask[i] < limit)
        continue;

      seen[i]          = 1;
      stack[n_stack++] = i;

      while (n_stack > 0)
        {
          gint p = stack[--n_stack];
          gint x = p % width;
          gint y = p / width;

          spot.x1 = MIN (spot.x1, x);
          spot.y1 = MIN (spot.y1, y);
          spot.x2 = MAX (spot.x2, x);
          spot.y2 = MAX (spot.y2, y);
          spot.x += (gdouble) mask[p] * x;
          spot.y += (gdouble) mask[p] * y;
          sum    += mask[p];
          spot.n++;

#define TRY(condition, q) \
          if ((condition) && ! seen[q] && mask[q] >= limit) \
            { seen[q] = 1; stack[n_stack++] = (q); }

          TRY (x > 0,          p - 1)
          TRY (x < width - 1,  p + 1)
          TRY (y > 0,          p - width)
          TRY (y < height - 1, p + width)
#undef TRY
        }

      spot.x /= sum;
      spot.y /= sum;

      /*  when there are too many, the smallest one is left out  */
      k = n_spots;
      if (n_spots == GIMP_MASK_AREA_MAX_SPOTS)
        for (k = 0, n = 1; n < n_spots; n++)
          if (spots[n].n < spots[k].n)
            k = n;
      if (k == n_spots)
        n_spots++;
      else if (spots[k].n > spot.n)
        continue;

      spots[k] = spot;
      largest  = MAX (largest, spot.n);
    }

  /*  crumbs belong to what is next to them  */
  for (i = 0, n = 0; i < n_spots; i++)
    if (spots[i].n * 50 >= largest)
      spots[n++] = spots[i];

  g_free (stack);
  g_free (seen);

  return n;
}

/*  Which spot a place belongs to  */
static inline gint
gimp_mask_area_get_spot (const GimpMaskSpot *spots,
                         gint                n_spots,
                         gdouble             x,
                         gdouble             y)
{
  gdouble best  = 1e300;
  gint    found = 0;
  gint    i;

  for (i = 0; i < n_spots; i++)
    {
      const GimpMaskSpot *s  = &spots[i];
      gdouble             dx = MAX (MAX (s->x1 - x, x - s->x2), 0.0);
      gdouble             dy = MAX (MAX (s->y1 - y, y - s->y2), 0.0);
      gdouble             d  = dx * dx + dy * dy;

      if (d < best)
        {
          best  = d;
          found = i;
        }
    }

  return found;
}

/**
 * gimp_mask_area_apply:
 * @src:  the mask, from 0 to 1, with enough space around it, see
 *        gimp_mask_area_get_reach()
 * @dest: (out): the changed mask. Not @src
 * @unit: the distance of the eyes in pixels, or what fits as well
 **/
static inline void
gimp_mask_area_apply (const gfloat       *src,
                      gfloat             *dest,
                      gint                width,
                      gint                height,
                      const GimpMaskArea *area,
                      gdouble             unit)
{
  GimpMaskSpot spots[GIMP_MASK_AREA_MAX_SPOTS];
  gsize        all     = (gsize) width * height;
  gdouble      scale   = gimp_mask_area_get_scale (area);
  gdouble      move_x  = 0.5 * unit * area->x;
  gdouble      move_y  = 0.5 * unit * area->y;
  gint         blur    = gimp_mask_area_get_blur (area, unit);
  gint         n_spots = gimp_mask_area_find_spots (src, width, height, spots);
  gsize        o;
  gint         i, x, y;

  if (n_spots == 0)
    {
      memcpy (dest, src, all * sizeof (gfloat));
      return;
    }

  if (scale == 1.0 && move_x == 0.0 && move_y == 0.0)
    {
      memcpy (dest, src, all * sizeof (gfloat));
    }
  else
    {
      memset (dest, 0, all * sizeof (gfloat));

      for (i = 0; i < n_spots; i++)
        {
          const GimpMaskSpot *s   = &spots[i];
          /*  the soft edge around it comes along  */
          gdouble             rim = 0.35 * unit + 4.0;
          gint                x1  = floor (s->x + move_x + (s->x1 - rim - s->x) * scale);
          gint                y1  = floor (s->y + move_y + (s->y1 - rim - s->y) * scale);
          gint                x2  = ceil  (s->x + move_x + (s->x2 + rim - s->x) * scale);
          gint                y2  = ceil  (s->y + move_y + (s->y2 + rim - s->y) * scale);

          for (y = MAX (y1, 0); y <= MIN (y2, height - 1); y++)
            for (x = MAX (x1, 0); x <= MIN (x2, width - 1); x++)
              {
                gdouble u = s->x + (x - move_x - s->x) / scale;
                gdouble v = s->y + (y - move_y - s->y) / scale;
                gint    ix, iy;
                gfloat  fx, fy, value;
                const gfloat *p;

                if (u < 0.0 || v < 0.0 || u >= width - 1 || v >= height - 1 ||
                    (n_spots > 1 &&
                     gimp_mask_area_get_spot (spots, n_spots, u, v) != i))
                  continue;

                ix    = (gint) u;
                iy    = (gint) v;
                fx    = u - ix;
                fy    = v - iy;
                p     = src + (gsize) iy * width + ix;
                value = ((p[0] * (1.0f - fx) + p[1] * fx) * (1.0f - fy) +
                         (p[width] * (1.0f - fx) + p[width + 1] * fx) * fy);

                o = (gsize) y * width + x;
                dest[o] = MAX (dest[o], value);
              }
        }
    }

  if (blur > 0)
    {
      gfloat *tmp    = g_new (gfloat, all);
      gfloat *result = g_new (gfloat, all);
      gfloat  before = 0.0f;
      gfloat  after  = 0.001f;

      for (o = 0; o < all; o++)
        before = MAX (before, dest[o]);

      for (i = 0; i < 3; i++)
        {
          gimp_portrait_mean (dest, result, tmp, width, height, blur);
          memcpy (dest, result, all * sizeof (gfloat));
        }

      /*  something thin, like lips, stays as strong in its middle  */
      for (o = 0; o < all; o++)
        after = MAX (after, dest[o]);
      for (o = 0; o < all; o++)
        dest[o] *= MIN (before / after, 4.0f);

      g_free (result);
      g_free (tmp);
    }
  else if (area->soft < 0.0f)
    {
      gfloat steep = 1.0f / MAX (1.0f + area->soft, 0.04f);

      for (o = 0; o < all; o++)
        dest[o] = CLAMP ((dest[o] - 0.5f) * steep + 0.5f, 0.0f, 1.0f);
    }
}
