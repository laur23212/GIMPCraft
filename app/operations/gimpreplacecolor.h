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

/* gimpreplacecolor.h — The math of Replace Color, in CIE Lab.
 *
 * exports: gimp_replace_color_init(), gimp_replace_color_match(),
 *          and for several samples:
 *          gimp_replace_colors_init(), …_add(), …_match(), …_apply()
 * used_by: app/operations/gimpoperationreplacecolor.c,
 *          app/tests/test-replace-color.c
 * rules:   only depends on math.h, so that it can be tested on its own
 *          replacing a color by itself must not change anything
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#pragma once

#include <math.h>

/*  Less light divides X, Y and Z by the same number. As Lab is made of their
 *  cube roots, a, b and L + 16 are then all divided by the same number, too:
 *  their ratios are the color without its light.
 */
#define GIMP_REPLACE_COLOR_L0       16.0f
#define GIMP_REPLACE_COLOR_MAX_GAIN 2.5f

/*  another hue is a different thing, another lightness mostly another light  */
#define GIMP_REPLACE_COLOR_HUE      1.5f

typedef struct
{
  float from[3];
  float to[3];
  float tolerance;
  float light_weight;  /*  how much a different lightness counts  */
  float light_scale;   /*  from differences of the old to the new color  */
} GimpReplaceColor;

#define GIMP_REPLACE_COLOR_MAX_SAMPLES 32

typedef struct
{
  float lab[3];
  int   leave;  /*  whether this color stays as it is  */
} GimpReplaceColorSample;

/*  the color which was picked first, and those which were added later  */
typedef struct
{
  GimpReplaceColor first;
  GimpReplaceColor more[GIMP_REPLACE_COLOR_MAX_SAMPLES];
  int              leave[GIMP_REPLACE_COLOR_MAX_SAMPLES];
  int              n_more;
} GimpReplaceColors;

static inline float
gimp_replace_color_clamp (float value,
                          float min,
                          float max)
{
  return value < min ? min : value > max ? max : value;
}

static inline void
gimp_replace_color_init (GimpReplaceColor *rc,
                         const float      *from,
                         const float      *to,
                         float             fuzziness)
{
  float saturation;
  int   i;

  for (i = 0; i < 3; i++)
    {
      rc->from[i] = from[i];
      rc->to[i]   = to[i];
    }

  /*  0 is for the very same color, but for rounding errors  */
  rc->tolerance = fuzziness > 0.5f ? fuzziness : 0.5f;

  /*  The lightness is all that tells gray, black and white apart. For vivid
   *  colors, it mostly tells where the shadows are.
   */
  saturation = (sqrtf (from[1] * from[1] + from[2] * from[2]) /
                (from[0] + GIMP_REPLACE_COLOR_L0));

  rc->light_weight = 1.0f - 0.75f * gimp_replace_color_clamp (saturation / 0.5f,
                                                              0.0f, 1.0f);

  /*  the light differs less on dark things. Don't exaggerate noise.  */
  rc->light_scale = gimp_replace_color_clamp ((to[0]   + GIMP_REPLACE_COLOR_L0) /
                                              (from[0] + GIMP_REPLACE_COLOR_L0),
                                              0.0f, 1.5f);
}

/*  Returns how different @lab is from the color to replace, in the same light  */
static inline float
gimp_replace_color_distance (const GimpReplaceColor *rc,
                             const float            *lab)
{
  float gain = ((rc->from[0] + GIMP_REPLACE_COLOR_L0) /
                (fmaxf (lab[0], 0.0f) + GIMP_REPLACE_COLOR_L0));
  float dl   = rc->light_weight * (lab[0] - rc->from[0]);
  float da;
  float db;

  /*  very dark pixels only have noise instead of a color  */
  gain = gimp_replace_color_clamp (gain,
                                   1.0f / GIMP_REPLACE_COLOR_MAX_GAIN,
                                   GIMP_REPLACE_COLOR_MAX_GAIN);

  da = GIMP_REPLACE_COLOR_HUE * (gain * lab[1] - rc->from[1]);
  db = GIMP_REPLACE_COLOR_HUE * (gain * lab[2] - rc->from[2]);

  return sqrtf (dl * dl + da * da + db * db);
}

/*  Returns how much a color belongs to the color to replace, from 0 to 1  */
static inline float
gimp_replace_color_match_distance (const GimpReplaceColor *rc,
                                   float                   distance)
{
  /*  a soft transition, for antialiased edges  */
  return gimp_replace_color_clamp (2.0f - 2.0f * distance / rc->tolerance,
                                   0.0f, 1.0f);
}

static inline float
gimp_replace_color_match (const GimpReplaceColor *rc,
                          const float            *lab)
{
  return gimp_replace_color_match_distance (rc,
                                            gimp_replace_color_distance (rc, lab));
}

static inline void
gimp_replace_colors_init (GimpReplaceColors *rcs,
                          const float       *from,
                          const float       *to,
                          float              fuzziness)
{
  gimp_replace_color_init (&rcs->first, from, to, fuzziness);
  rcs->n_more = 0;
}

static inline void
gimp_replace_colors_add (GimpReplaceColors            *rcs,
                         const GimpReplaceColorSample *sample,
                         const float                  *to,
                         float                         fuzziness)
{
  if (rcs->n_more < GIMP_REPLACE_COLOR_MAX_SAMPLES)
    {
      gimp_replace_color_init (&rcs->more[rcs->n_more], sample->lab, to,
                               fuzziness);
      rcs->leave[rcs->n_more] = sample->leave;
      rcs->n_more++;
    }
}

/*  Returns how much of @lab is replaced, from 0 to 1. @from is the color, for
 *  the same lightness, which it is made of, needed by gimp_replace_colors_apply()
 */
static inline float
gimp_replace_colors_match (const GimpReplaceColors *rcs,
                           const float             *lab,
                           float                   *from)
{
  float nearest = gimp_replace_color_distance (&rcs->first, lab);
  float match   = gimp_replace_color_match_distance (&rcs->first, nearest);
  float leave   = -1.0f;
  float light   = 1.0f / (rcs->first.from[0] + GIMP_REPLACE_COLOR_L0);
  float weight  = match * match;
  float sum     = weight;
  int   i;

  from[0] = weight * light * rcs->first.from[1];
  from[1] = weight * light * rcs->first.from[2];

  for (i = 0; i < rcs->n_more; i++)
    {
      const GimpReplaceColor *rc       = &rcs->more[i];
      float                   distance = gimp_replace_color_distance (rc, lab);

      if (rcs->leave[i])
        {
          if (leave < 0.0f || distance < leave)
            leave = distance;
        }
      else
        {
          float m = gimp_replace_color_match_distance (rc, distance);

          nearest = fminf (nearest, distance);
          match   = fmaxf (match, m);
          weight  = m * m;
          light   = 1.0f / (rc->from[0] + GIMP_REPLACE_COLOR_L0);

          from[0] += weight * light * rc->from[1];
          from[1] += weight * light * rc->from[2];
          sum     += weight;
        }
    }

  if (match <= 0.0f)
    return 0.0f;

  from[0] /= sum;
  from[1] /= sum;

  /*  what is nearer to a color which stays, stays as well  */
  if (leave >= 0.0f)
    match *= gimp_replace_color_clamp (5.0f * (leave / (leave + nearest + 1e-4f) -
                                               0.4f),
                                       0.0f, 1.0f);

  return match;
}

/*  Changes the color of @lab, but keeps its light and texture.
 *  Light and shadow are relative to the first color, or parts with different
 *  colors would all get the same lightness.
 */
static inline void
gimp_replace_colors_apply (const GimpReplaceColors *rcs,
                           const float             *from,
                           float                   *lab)
{
  const GimpReplaceColor *rc    = &rcs->first;
  float                   light = lab[0] + GIMP_REPLACE_COLOR_L0;
  float                   new_l;
  float                   new_light;

  new_l     = gimp_replace_color_clamp (rc->to[0] +
                                        rc->light_scale * (lab[0] - rc->from[0]),
                                        0.0f, 100.0f);
  new_light = ((new_l     + GIMP_REPLACE_COLOR_L0) /
               (rc->to[0] + GIMP_REPLACE_COLOR_L0));

  lab[0] = new_l;
  lab[1] = rc->to[1] * new_light + (lab[1] - from[0] * light);
  lab[2] = rc->to[2] * new_light + (lab[2] - from[1] * light);
}
