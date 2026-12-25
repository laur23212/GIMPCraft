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

/* gimplightcolor.c — Light, color and detail of a photo, as math.
 *
 * exports: see gimplightcolor.h
 * used_by: see gimplightcolor.h
 * rules:   Highlights, shadows, clarity and dehaze need to know how light the
 *          surroundings are. A guided filter ("Guided Image Filtering", He, Sun
 *          and Tang) finds that without glowing edges.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "gimplightcolor.h"


#define EDGE  0.0064f   /*  smaller differences than about 0.08 are no edges  */
#define AIR   0.95f     /*  how light haze is                                 */
#define EVEN  0.80f     /*  how light the lights are when they are even       */


typedef struct
{
  const GimpLightColorValues *values;
  gfloat                     *pixels;
  const gfloat               *base;
  const gfloat               *haze;
  const gfloat               *lamp;
  gint                        width;
} Job;

typedef struct
{
  const gfloat *src;
  gfloat       *dest;
  gint          width;
  gint          height;
  gint          radius;
} Box;


static const struct
{
  const gchar *name;
  gdouble      limit;
}
infos[GIMP_LIGHT_N_VALUES] =
{
  { "exposure",      5.0 },
  { "contrast",    100.0 },
  { "highlights",  100.0 },
  { "shadows",     100.0 },
  { "whites",      100.0 },
  { "blacks",      100.0 },
  { "temperature", 100.0 },
  { "tint",        100.0 },
  { "vibrance",    100.0 },
  { "saturation",  100.0 },
  { "clarity",     100.0 },
  { "dehaze",      100.0 },
  { "even-light",  100.0 }
};


/*  private functions  */

static inline gfloat
get_light (const gfloat *p)
{
  return 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
}

/*  The mean of a row or column, the window gets smaller at the ends  */
static void
box_rows (gsize    offset,
          gsize    size,
          gpointer data)
{
  Box   *box = data;
  gsize  y;

  for (y = offset; y < offset + size; y++)
    {
      const gfloat *s   = box->src  + y * box->width;
      gfloat       *d   = box->dest + y * box->width;
      gdouble       sum = 0.0;
      gint          n   = 0;
      gint          x;

      for (x = 0; x < MIN (box->radius, box->width); x++, n++)
        sum += s[x];

      for (x = 0; x < box->width; x++)
        {
          if (x + box->radius < box->width)
            {
              sum += s[x + box->radius];
              n++;
            }
          if (x - box->radius - 1 >= 0)
            {
              sum -= s[x - box->radius - 1];
              n--;
            }
          d[x] = sum / n;
        }
    }
}

static void
box_columns (gsize    offset,
             gsize    size,
             gpointer data)
{
  Box     *box = data;
  gdouble *sum = g_new0 (gdouble, size);
  gint     n   = 0;
  gint     x, y;

  for (y = 0; y < MIN (box->radius, box->height); y++, n++)
    for (x = 0; x < size; x++)
      sum[x] += box->src[(gsize) y * box->width + offset + x];

  for (y = 0; y < box->height; y++)
    {
      gfloat *d = box->dest + (gsize) y * box->width + offset;

      if (y + box->radius < box->height)
        {
          const gfloat *s = box->src + (gsize) (y + box->radius) * box->width + offset;

          for (x = 0; x < size; x++)
            sum[x] += s[x];
          n++;
        }
      if (y - box->radius - 1 >= 0)
        {
          const gfloat *s = box->src + (gsize) (y - box->radius - 1) * box->width + offset;

          for (x = 0; x < size; x++)
            sum[x] -= s[x];
          n--;
        }

      for (x = 0; x < size; x++)
        d[x] = sum[x] / n;
    }

  g_free (sum);
}

static void
box_blur (gfloat *plane,
          gfloat *temp,
          gint    width,
          gint    height,
          gint    radius)
{
  Box box = { plane, temp, width, height, radius };

  gegl_parallel_distribute_range (height, 4096.0 / width, box_rows, &box);
  box.src  = temp;
  box.dest = plane;
  gegl_parallel_distribute_range (width, 4096.0 / height, box_columns, &box);
}

/*  Smooth, but the edges stay  */
static void
smooth (gfloat *plane,
        gint    width,
        gint    height,
        gint    radius)
{
  gsize   n    = (gsize) width * height;
  gfloat *a    = g_new (gfloat, n);
  gfloat *b    = g_memdup2 (plane, n * sizeof (gfloat));
  gfloat *temp = g_new (gfloat, n);
  gsize   i;

  for (i = 0; i < n; i++)
    a[i] = plane[i] * plane[i];

  box_blur (a, temp, width, height, radius);
  box_blur (b, temp, width, height, radius);

  for (i = 0; i < n; i++)
    {
      gfloat variance = MAX (0.0f, a[i] - b[i] * b[i]);

      a[i]  = variance / (variance + EDGE);
      b[i] *= 1.0f - a[i];
    }

  box_blur (a, temp, width, height, radius);
  box_blur (b, temp, width, height, radius);

  for (i = 0; i < n; i++)
    plane[i] = a[i] * plane[i] + b[i];

  g_free (a);
  g_free (b);
  g_free (temp);
}

/*  How light white would be at each place: the mean of the surroundings, where
 *  dark things like letters hardly count
 */
static gfloat *
get_lamp (const gfloat *pixels,
          gint          width,
          gint          height,
          gint          radius)
{
  gsize   n      = (gsize) width * height;
  gfloat *lamp   = g_new (gfloat, n);
  gfloat *weight = g_new (gfloat, n);
  gfloat *temp   = g_new (gfloat, n);
  gsize   i;

  for (i = 0; i < n; i++)
    {
      gfloat light = CLAMP (get_light (pixels + 4 * i), 0.0f, 1.0f);

      weight[i] = light * light * light * light + 1e-5f;
      lamp[i]   = light * weight[i];
    }

  for (i = 0; i < 2; i++)
    {
      box_blur (lamp,   temp, width, height, radius);
      box_blur (weight, temp, width, height, radius);
    }

  for (i = 0; i < n; i++)
    lamp[i] = MAX (0.06f, lamp[i] / weight[i]);

  g_free (weight);
  g_free (temp);

  return lamp;
}

static gint
get_detail_radius (const GimpLightColorValues *values,
                   gint                        width,
                   gint                        height)
{
  if (values->v[GIMP_LIGHT_HIGHLIGHTS] == 0.0 &&
      values->v[GIMP_LIGHT_SHADOWS]    == 0.0 &&
      values->v[GIMP_LIGHT_CLARITY]    == 0.0 &&
      values->v[GIMP_LIGHT_DEHAZE]     <= 0.0)
    return 0;

  return CLAMP (MIN (width, height) / 50, 2, 80);
}

static gint
get_lamp_radius (const GimpLightColorValues *values,
                 gint                        width,
                 gint                        height)
{
  return (values->v[GIMP_LIGHT_EVEN] > 0.0 ?
          CLAMP (MIN (width, height) / 14, 4, 200) : 0);
}

static void
apply_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Job           *job        = data;
  const gdouble *v          = job->values->v;
  const gfloat   gain       = powf (2.0f, v[GIMP_LIGHT_EXPOSURE] / 2.2);
  const gfloat   contrast   = v[GIMP_LIGHT_CONTRAST]    / 100.0;
  const gfloat   highlights = v[GIMP_LIGHT_HIGHLIGHTS]  / 100.0;
  const gfloat   shadows    = v[GIMP_LIGHT_SHADOWS]     / 100.0;
  const gfloat   whites     = v[GIMP_LIGHT_WHITES]      / 100.0;
  const gfloat   blacks     = v[GIMP_LIGHT_BLACKS]      / 100.0;
  const gfloat   warm       = v[GIMP_LIGHT_TEMPERATURE] / 100.0;
  const gfloat   tint       = v[GIMP_LIGHT_TINT]        / 100.0;
  const gfloat   vibrance   = v[GIMP_LIGHT_VIBRANCE]    / 100.0;
  const gfloat   saturation = v[GIMP_LIGHT_SATURATION]  / 100.0;
  const gfloat   clarity    = v[GIMP_LIGHT_CLARITY]     / 100.0;
  const gfloat   dehaze     = v[GIMP_LIGHT_DEHAZE]      / 100.0;
  const gfloat   even       = v[GIMP_LIGHT_EVEN]        / 100.0;
  gfloat         balance[3];
  gfloat         white;
  gfloat         black;
  gsize          i;
  gint           c;

  balance[0] = (1.0f + 0.18f * warm) * (1.0f + 0.06f * tint);
  balance[1] = (1.0f + 0.02f * warm) * (1.0f - 0.10f * tint);
  balance[2] = (1.0f - 0.24f * warm) * (1.0f + 0.06f * tint);
  white      = whites > 0.0f ? 1.0f / (1.0f - 0.25f * whites) : 1.0f + 0.2f * whites;
  black      = blacks > 0.0f ? 0.12f * blacks : 0.15f * blacks;

  for (i = offset * job->width; i < (offset + size) * job->width; i++)
    {
      gfloat *p = job->pixels + 4 * i;
      gfloat  light, now;

      if (p[3] <= 0.0f)
        continue;

      if (job->lamp)
        {
          gfloat factor = powf (EVEN / job->lamp[i], even);

          for (c = 0; c < 3; c++)
            p[c] *= factor;
        }

      /*  what haze has added, or more of it  */
      if (dehaze > 0.0f)
        {
          gfloat t = MAX (0.2f, 1.0f - 0.9f * dehaze *
                                CLAMP (job->haze[i], 0.0f, 1.0f));

          for (c = 0; c < 3; c++)
            p[c] = (p[c] - AIR * (1.0f - t)) / t;
        }
      else if (dehaze < 0.0f)
        {
          for (c = 0; c < 3; c++)
            p[c] += (AIR - p[c]) * -0.5f * dehaze;
        }

      if (warm != 0.0f || tint != 0.0f)
        {
          light = get_light (p);
          for (c = 0; c < 3; c++)
            p[c] *= balance[c];
          now = get_light (p);

          if (now > 1e-4f)
            for (c = 0; c < 3; c++)
              p[c] *= light / now;
        }

      /*  the light, all in one step, so that the colors stay the same  */
      if (job->base)
        {
          gfloat base = CLAMP (job->base[i], 0.0f, 1.0f);
          gfloat dark = 1.0f - base;
          gfloat ratio;

          light = get_light (p);
          now   = light;

          now += 1.6f * highlights * base * base * base * (1.15f - base);
          now += (shadows > 0.0f ? 2.6f : 0.9f) * shadows * base * dark * dark * dark;
          now += 3.6f * clarity * (light - base) * base * dark;

          ratio = (MAX (now, 0.0f) + 0.02f) / (MAX (light, 0.0f) + 0.02f);

          for (c = 0; c < 3; c++)
            p[c] *= ratio;
        }

      for (c = 0; c < 3; c++)
        {
          gfloat value = p[c];

          /*  lighter never cuts off what is light already  */
          if (gain > 1.0f)
            value = value < 1.0f ? 1.0f - powf (1.0f - MAX (value, 0.0f), gain) : value;
          else
            value *= gain;

          value *= white;
          value  = black > 0.0f ? value + black * (1.0f - value) :
                                  (value + black) / (1.0f + black);

          if (contrast != 0.0f)
            {
              gfloat x = CLAMP (value, 0.0f, 1.0f);

              if (contrast > 0.0f)
                value += contrast * (x * x * (3.0f - 2.0f * x) - x);
              else
                value += contrast * 0.5f * (value - 0.5f);
            }

          p[c] = value;
        }

      if (saturation != 0.0f || vibrance != 0.0f)
        {
          gfloat max    = MAX (MAX (p[0], p[1]), p[2]);
          gfloat min    = MIN (MIN (p[0], p[1]), p[2]);
          gfloat rest   = 1.0f - CLAMP (max - min, 0.0f, 1.0f);
          gfloat amount = vibrance * rest * rest;

          /*  skin must not turn orange  */
          if (amount > 0.0f && p[0] > p[1] && p[1] > p[2])
            amount *= 0.55f;

          amount = MAX (0.0f, (1.0f + saturation) * (1.0f + amount));
          light  = get_light (p);

          for (c = 0; c < 3; c++)
            p[c] = light + (p[c] - light) * amount;
        }
    }
}


/*  public functions  */

const gchar *
gimp_light_color_get_name (GimpLightColorValue value)
{
  g_return_val_if_fail (value < GIMP_LIGHT_N_VALUES, NULL);

  return infos[value].name;
}

gdouble
gimp_light_color_get_limit (GimpLightColorValue value)
{
  g_return_val_if_fail (value < GIMP_LIGHT_N_VALUES, 0.0);

  return infos[value].limit;
}

gint
gimp_light_color_get_margin (const GimpLightColorValues *values,
                             gint                        photo_width,
                             gint                        photo_height)
{
  return 2 * MAX (get_detail_radius (values, photo_width, photo_height),
                  get_lamp_radius (values, photo_width, photo_height));
}

void
gimp_light_color_apply (const GimpLightColorValues *values,
                        gint                        photo_width,
                        gint                        photo_height,
                        gfloat                     *pixels,
                        gint                        width,
                        gint                        height)
{
  Job     job    = { values, pixels, NULL, NULL, NULL, width };
  gint    radius = get_detail_radius (values, photo_width, photo_height);
  gsize   n      = (gsize) width * height;
  gfloat *base   = NULL;
  gfloat *haze   = NULL;
  gfloat *lamp   = NULL;
  gsize   i;

  if (radius > 0)
    {
      if (values->v[GIMP_LIGHT_HIGHLIGHTS] != 0.0 ||
          values->v[GIMP_LIGHT_SHADOWS]    != 0.0 ||
          values->v[GIMP_LIGHT_CLARITY]    != 0.0)
        {
          base = g_new (gfloat, n);
          for (i = 0; i < n; i++)
            base[i] = CLAMP (get_light (pixels + 4 * i), 0.0f, 1.0f);
          smooth (base, width, height, radius);
        }

      if (values->v[GIMP_LIGHT_DEHAZE] > 0.0)
        {
          haze = g_new (gfloat, n);
          for (i = 0; i < n; i++)
            {
              const gfloat *p = pixels + 4 * i;

              haze[i] = CLAMP (MIN (MIN (p[0], p[1]), p[2]), 0.0f, 1.0f);
            }
          smooth (haze, width, height, radius);
        }
    }

  if (values->v[GIMP_LIGHT_EVEN] > 0.0)
    lamp = get_lamp (pixels, width, height,
                     get_lamp_radius (values, photo_width, photo_height));

  job.base = base;
  job.haze = haze;
  job.lamp = lamp;

  gegl_parallel_distribute_range (height, 1024.0 / MAX (1, width),
                                  apply_rows, &job);

  g_free (base);
  g_free (haze);
  g_free (lamp);
}
