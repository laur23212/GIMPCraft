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
 *          gimp_replace_color_apply()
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

/*  Returns how much @lab belongs to the color to replace, from 0 to 1  */
static inline float
gimp_replace_color_match (const GimpReplaceColor *rc,
                          const float            *lab)
{
  float gain = ((rc->from[0] + GIMP_REPLACE_COLOR_L0) /
                (fmaxf (lab[0], 0.0f) + GIMP_REPLACE_COLOR_L0));
  float dl   = rc->light_weight * (lab[0] - rc->from[0]);
  float da;
  float db;
  float distance;

  /*  very dark pixels only have noise instead of a color  */
  gain = gimp_replace_color_clamp (gain,
                                   1.0f / GIMP_REPLACE_COLOR_MAX_GAIN,
                                   GIMP_REPLACE_COLOR_MAX_GAIN);

  da = GIMP_REPLACE_COLOR_HUE * (gain * lab[1] - rc->from[1]);
  db = GIMP_REPLACE_COLOR_HUE * (gain * lab[2] - rc->from[2]);

  distance = sqrtf (dl * dl + da * da + db * db);

  /*  a soft transition, for antialiased edges  */
  return gimp_replace_color_clamp (2.0f - 2.0f * distance / rc->tolerance,
                                   0.0f, 1.0f);
}

/*  Changes the color of @lab, but keeps its light and texture  */
static inline void
gimp_replace_color_apply (const GimpReplaceColor *rc,
                          float                  *lab)
{
  float light     = ((lab[0]      + GIMP_REPLACE_COLOR_L0) /
                     (rc->from[0] + GIMP_REPLACE_COLOR_L0));
  float new_l     = gimp_replace_color_clamp (rc->to[0] +
                                              rc->light_scale *
                                              (lab[0] - rc->from[0]),
                                              0.0f, 100.0f);
  float new_light = ((new_l     + GIMP_REPLACE_COLOR_L0) /
                     (rc->to[0] + GIMP_REPLACE_COLOR_L0));

  lab[0] = new_l;
  lab[1] = rc->to[1] * new_light + (lab[1] - rc->from[1] * light);
  lab[2] = rc->to[2] * new_light + (lab[2] - rc->from[2] * light);
}
