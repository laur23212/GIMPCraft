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

/* gimpmatchlight.c — Gives a picture the light of what it stands in front of.
 *
 * exports: see gimpmatchlight.h
 * used_by: app/operations/gimpoperationmatchlight.c,
 *          app/core/gimpimage-match-light.c
 * rules:   A person must still look like a person: every change has a limit, and
 *          black, white and strong colors change less than the rest.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "gimpmatchlight.h"


#define TINT_LIMIT 26.0
#define SIDE_LIMIT 16.0


typedef struct
{
  const gchar *name;
  gdouble      min;
  gdouble      max;
  gdouble      normal;
} ValueInfo;

static const ValueInfo infos[GIMP_MATCH_N_VALUES] =
{
  { "strength",        0.0, 100.0, 70.0 },
  { "lightness",     -40.0,  40.0,  0.0 },
  { "contrast",        0.5,   1.5,  1.0 },
  { "middle",          0.0, 100.0, 50.0 },
  { "saturation",      0.5,   1.5,  1.0 },
  { "light-a",       -40.0,  40.0,  0.0 },
  { "light-b",       -40.0,  40.0,  0.0 },
  { "shadow-a",      -40.0,  40.0,  0.0 },
  { "shadow-b",      -40.0,  40.0,  0.0 },
  { "side-x",        -30.0,  30.0,  0.0 },
  { "side-y",        -30.0,  30.0,  0.0 }
};

typedef struct
{
  gdouble light;       /*  mean                    */
  gdouble spread;
  gdouble strong;      /*  mean strength of colors */
  gdouble a, b;
} Look;


static gboolean
get_look (const gfloat *pixels,
          gint          n_pixels,
          Look         *look)
{
  gdouble sum[4] = { 0.0, };
  gdouble square = 0.0;
  gdouble weight = 0.0;
  gint    i;

  for (i = 0; i < n_pixels; i++, pixels += 4)
    {
      gdouble w = CLAMP (pixels[3], 0.0f, 1.0f);

      weight += w;
      sum[0] += w * pixels[0];
      sum[1] += w * pixels[1];
      sum[2] += w * pixels[2];
      sum[3] += w * hypot (pixels[1], pixels[2]);
      square += w * SQR ((gdouble) pixels[0]);
    }

  if (weight < 1.0)
    return FALSE;

  look->light  = sum[0] / weight;
  look->a      = sum[1] / weight;
  look->b      = sum[2] / weight;
  look->strong = sum[3] / weight;
  look->spread = sqrt (MAX (0.0, square / weight - SQR (look->light)));

  return TRUE;
}

/*  The color of the lighter or of the darker part  */
static void
get_tint (const gfloat *pixels,
          gint          n_pixels,
          const Look   *look,
          gdouble       side,
          gdouble       color[2])
{
  gdouble sum[2] = { 0.0, 0.0 };
  gdouble weight = 0.0;
  gdouble length;
  gint    i;

  for (i = 0; i < n_pixels; i++, pixels += 4)
    {
      gdouble t = side * (pixels[0] - look->light) / MAX (look->spread, 4.0);
      gdouble w = CLAMP (pixels[3], 0.0f, 1.0f) * CLAMP (0.5 + t, 0.02, 2.0);

      weight += w;
      sum[0] += w * pixels[1];
      sum[1] += w * pixels[2];
    }

  color[0] = weight > 0.0 ? sum[0] / weight : 0.0;
  color[1] = weight > 0.0 ? sum[1] / weight : 0.0;

  /*  A pale color is light of that color. A strong one is paint: it throws
   *  back some of it, but nobody turns as red as a red wall.
   */
  length = hypot (color[0], color[1]);
  if (length > 0.01)
    {
      gdouble factor = TINT_LIMIT * (1.0 - exp (-0.75 * length / TINT_LIMIT)) / length;

      color[0] *= factor;
      color[1] *= factor;
    }
}


/*  public functions  */

const gchar *
gimp_match_light_get_name (GimpMatchLightValue value)
{
  g_return_val_if_fail (value < GIMP_MATCH_N_VALUES, NULL);

  return infos[value].name;
}

void
gimp_match_light_get_range (GimpMatchLightValue  value,
                            gdouble             *min,
                            gdouble             *max,
                            gdouble             *normal)
{
  g_return_if_fail (value < GIMP_MATCH_N_VALUES);

  *min    = infos[value].min;
  *max    = infos[value].max;
  *normal = infos[value].normal;
}

gboolean
gimp_match_light_find (const gfloat         *subject,
                       gint                  n_subject,
                       const gfloat         *behind,
                       gint                  width,
                       gint                  height,
                       GimpMatchLightValues *values)
{
  Look    from, to;
  gdouble light[2], shadow[2];
  gdouble sum[2]   = { 0.0, 0.0 };
  gdouble scale[2] = { 0.0, 0.0 };
  gdouble mean_x   = 0.0;
  gdouble mean_y   = 0.0;
  gdouble weight   = 0.0;
  gdouble length;
  gint    x, y;

  if (! get_look (subject, n_subject, &from) ||
      ! get_look (behind, width * height, &to))
    return FALSE;

  get_tint (behind, width * height, &to,  1.0, light);
  get_tint (behind, width * height, &to, -1.0, shadow);

  /*  which side is lighter: a plane through the light of all pixels  */
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gdouble w = CLAMP (behind[4 * (y * width + x) + 3], 0.0f, 1.0f);

        weight += w;
        mean_x += w * (2.0 * (x + 0.5) / width  - 1.0);
        mean_y += w * (2.0 * (y + 0.5) / height - 1.0);
      }
  mean_x /= weight;
  mean_y /= weight;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        const gfloat *p  = behind + 4 * (y * width + x);
        gdouble       w  = CLAMP (p[3], 0.0f, 1.0f);
        gdouble       dx = 2.0 * (x + 0.5) / width  - 1.0 - mean_x;
        gdouble       dy = 2.0 * (y + 0.5) / height - 1.0 - mean_y;
        gdouble       dl = p[0] - to.light;

        sum[0]   += w * dx * dl;
        sum[1]   += w * dy * dl;
        scale[0] += w * dx * dx;
        scale[1] += w * dy * dy;
      }

  for (x = 0; x < 2; x++)
    sum[x] = scale[x] > 0.01 ? 0.6 * sum[x] / scale[x] : 0.0;

  /*  Snow or a lit table: things are never lit from below, only a little of
   *  the light comes back from there.
   */
  if (sum[1] > 0.0)
    sum[1] *= 0.35;

  length = hypot (sum[0], sum[1]);
  if (length > SIDE_LIMIT)
    {
      sum[0] *= SIDE_LIMIT / length;
      sum[1] *= SIDE_LIMIT / length;
    }

  /*  only a part: a black cat stays black in the snow  */
  values->v[GIMP_MATCH_LIGHTNESS] = CLAMP (0.4 * (to.light - from.light), -26.0, 16.0);
  values->v[GIMP_MATCH_MIDDLE]    = CLAMP (from.light, 0.0, 100.0);

  /*  a page of one color says nothing about contrast or about strong colors  */
  values->v[GIMP_MATCH_CONTRAST]   = 1.0;
  values->v[GIMP_MATCH_SATURATION] = 1.0;

  if (to.spread > 5.0)
    {
      values->v[GIMP_MATCH_CONTRAST] =
        CLAMP (pow ((to.spread + 4.0) / (from.spread + 4.0), 0.4), 0.78, 1.2);
      values->v[GIMP_MATCH_SATURATION] =
        CLAMP (pow ((to.strong + 6.0) / (from.strong + 6.0), 0.35), 0.75, 1.2);
    }

  values->v[GIMP_MATCH_LIGHT_A]  = light[0];
  values->v[GIMP_MATCH_LIGHT_B]  = light[1];
  values->v[GIMP_MATCH_SHADOW_A] = shadow[0];
  values->v[GIMP_MATCH_SHADOW_B] = shadow[1];
  values->v[GIMP_MATCH_SIDE_X]   = sum[0];
  values->v[GIMP_MATCH_SIDE_Y]   = sum[1];

  return TRUE;
}

void
gimp_match_light_apply (const GimpMatchLightValues *values,
                        gfloat                     *pixels,
                        gint                        n_pixels,
                        gdouble                     x,
                        gdouble                     step,
                        gdouble                     y)
{
  const gdouble *v        = values->v;
  gfloat         strength = v[GIMP_MATCH_STRENGTH] / 100.0;
  gfloat         contrast = 1.0 + strength * (v[GIMP_MATCH_CONTRAST]   - 1.0);
  gfloat         strong   = 1.0 + strength * (v[GIMP_MATCH_SATURATION] - 1.0);
  gfloat         middle   = v[GIMP_MATCH_MIDDLE];
  gfloat         lighter  = strength * v[GIMP_MATCH_LIGHTNESS];
  gint           i;

  if (strength <= 0.0f)
    return;

  for (i = 0; i < n_pixels; i++, pixels += 4, x += step)
    {
      gfloat side = strength * (CLAMP (x, -1.0, 1.0) * v[GIMP_MATCH_SIDE_X] +
                                CLAMP (y, -1.0, 1.0) * v[GIMP_MATCH_SIDE_Y]);
      gfloat l    = CLAMP (pixels[0], 0.0f, 100.0f);
      gfloat t, room, tint;

      l += (contrast - 1.0f) * (l - middle);
      l  = CLAMP (l, 0.0f, 100.0f);

      /*  Light is multiplied: the dark parts change less. And near white there
       *  is no room left.
       */
      t    = lighter + side;
      room = t > 0.0f ? MIN (1.0f, (100.0f - l) / 34.0f) : 1.0f;
      l   += t * room * (0.35f + 0.65f * MIN (1.0f, l / 50.0f));
      l    = CLAMP (l, 0.0f, 100.0f);

      t    = CLAMP ((l - 18.0f) / 64.0f, 0.0f, 1.0f);
      t    = t * t * (3.0f - 2.0f * t);
      tint = strength * MIN (1.0f, l / 16.0f) * (l > 88.0f ? 1.0f - 0.6f * (l - 88.0f) / 12.0f : 1.0f);

      pixels[0] = l;
      pixels[1] = pixels[1] * strong +
                  tint * (v[GIMP_MATCH_SHADOW_A] * (1.0f - t) + v[GIMP_MATCH_LIGHT_A] * t);
      pixels[2] = pixels[2] * strong +
                  tint * (v[GIMP_MATCH_SHADOW_B] * (1.0f - t) + v[GIMP_MATCH_LIGHT_B] * t);
    }
}
