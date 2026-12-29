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

/* gimpphotolook.h — The finished looks of Easy Mode, as math.
 *
 * exports: GimpPhotoLook, gimp_photo_look_apply()
 * used_by: app/operations/gimpoperationphotolook.c,
 *          app/display/gimpeasypanel.c (the small previews)
 * rules:   A look has to be kind to skin: strong colors go into the shadows and
 *          the highlights, not into the middle.
 *          Works on R'G'B' values from 0 to 1. Only standard C here.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | photo looks | created
 */

#pragma once

#include <math.h>
#include <stddef.h>


/*  saved in XCF files: only add at the end  */
typedef enum
{
  GIMP_PHOTO_LOOK_BRIGHT,
  GIMP_PHOTO_LOOK_PASTEL,
  GIMP_PHOTO_LOOK_ROSE,
  GIMP_PHOTO_LOOK_GOLDEN,
  GIMP_PHOTO_LOOK_LIGHT_LEAK,
  GIMP_PHOTO_LOOK_FILM,
  GIMP_PHOTO_LOOK_VINTAGE,
  GIMP_PHOTO_LOOK_MOODY,
  GIMP_PHOTO_LOOK_MONO,
  GIMP_PHOTO_LOOK_LOMO,
  GIMP_PHOTO_LOOK_CROSS,
  GIMP_PHOTO_LOOK_MATTE,
  GIMP_PHOTO_LOOK_CINEMA,
  GIMP_PHOTO_LOOK_SUMMER,
  GIMP_PHOTO_LOOK_AUTUMN,
  GIMP_PHOTO_LOOK_WINTER,
  GIMP_PHOTO_LOOK_MOONLIGHT,
  GIMP_PHOTO_LOOK_FOREST,
  GIMP_PHOTO_LOOK_PEACH,
  GIMP_PHOTO_LOOK_INSTANT,
  GIMP_PHOTO_LOOK_VIVID,
  GIMP_PHOTO_LOOK_NIGHTLIFE,
  GIMP_PHOTO_LOOK_SEPIA,
  GIMP_PHOTO_LOOK_BLUEPRINT,
  GIMP_PHOTO_LOOK_NOIR,
  GIMP_PHOTO_LOOK_SILVER,
  GIMP_PHOTO_LOOK_DRESS,
  GIMP_PHOTO_LOOK_AIRY,
  GIMP_PHOTO_LOOK_BLUSH,
  GIMP_PHOTO_LOOK_CHAMPAGNE,
  GIMP_PHOTO_LOOK_FINE_ART,
  GIMP_PHOTO_LOOK_CANDLES,
  GIMP_PHOTO_N_LOOKS
} GimpPhotoLook;

typedef struct
{
  float light;       /*  more than 1 is brighter              */
  float contrast;
  float saturation;
  float warmth;
  float fade;        /*  how gray black becomes               */
  float shadow[3];   /*  added where it is dark               */
  float bright[3];   /*  added where it is bright             */
  float grain;
  float vignette;
  float leak;
  float white;       /*  takes the color out of what should be white  */
} GimpPhotoLookValues;


static const GimpPhotoLookValues gimp_photo_looks[GIMP_PHOTO_N_LOOKS] =
{
  /*  light contrast satur warmth fade    shadow                bright              grain vign leak */
  { 1.28f, 1.06f, 1.08f,  0.01f, 0.00f, { 0.00f, 0.00f, 0.01f }, { 0.01f, 0.01f, 0.01f }, 0.000f, 0.0f, 0.0f },
  { 1.32f, 0.80f, 0.78f,  0.01f, 0.09f, { 0.03f, 0.02f, 0.06f }, { 0.03f, 0.00f, 0.01f }, 0.000f, 0.0f, 0.0f },
  { 1.16f, 0.92f, 0.90f,  0.02f, 0.05f, { 0.05f, 0.00f, 0.04f }, { 0.04f, -0.02f, 0.00f }, 0.000f, 0.0f, 0.0f },
  { 1.12f, 1.04f, 1.10f,  0.07f, 0.02f, { 0.04f, 0.00f, -0.02f }, { 0.05f, 0.01f, -0.07f }, 0.000f, 0.1f, 0.0f },
  { 1.10f, 0.94f, 1.02f,  0.03f, 0.05f, { 0.03f, 0.00f, 0.01f }, { 0.02f, 0.00f, -0.02f }, 0.020f, 0.0f, 0.9f },
  { 1.06f, 0.96f, 0.90f,  0.01f, 0.06f, { -0.01f, 0.02f, 0.03f }, { 0.03f, 0.01f, -0.03f }, 0.045f, 0.1f, 0.0f },
  { 1.08f, 0.82f, 0.68f,  0.04f, 0.12f, { 0.03f, 0.00f, 0.02f }, { 0.03f, 0.00f, -0.09f }, 0.035f, 0.3f, 0.0f },
  { 0.90f, 1.12f, 0.70f, -0.01f, 0.04f, { -0.02f, 0.01f, 0.04f }, { 0.03f, 0.01f, -0.02f }, 0.000f, 0.5f, 0.0f },
  { 1.08f, 1.10f, 0.00f,  0.00f, 0.03f, { 0.00f, 0.00f, 0.00f }, { 0.01f, 0.00f, -0.01f }, 0.025f, 0.2f, 0.0f },
  { 1.02f, 1.32f, 1.38f,  0.02f, 0.00f, { 0.00f, -0.01f, 0.05f }, { 0.02f, 0.02f, -0.05f }, 0.000f, 0.9f, 0.0f },
  { 1.08f, 1.24f, 1.18f, -0.01f, 0.00f, { -0.03f, 0.00f, 0.13f }, { 0.03f, 0.07f, -0.16f }, 0.000f, 0.0f, 0.0f },
  { 1.04f, 0.88f, 0.76f,  0.01f, 0.13f, { 0.01f, 0.01f, 0.02f }, { 0.00f, 0.00f, -0.01f }, 0.000f, 0.0f, 0.0f },
  { 1.02f, 1.10f, 1.02f,  0.01f, 0.02f, { -0.05f, 0.02f, 0.06f }, { 0.06f, 0.01f, -0.05f }, 0.015f, 0.25f, 0.0f },
  { 1.20f, 1.06f, 1.14f,  0.03f, 0.00f, { 0.02f, 0.01f, 0.01f }, { 0.02f, 0.01f, -0.02f }, 0.000f, 0.0f, 0.0f },
  { 1.04f, 1.04f, 0.98f,  0.08f, 0.03f, { 0.04f, 0.00f, -0.03f }, { 0.05f, -0.01f, -0.06f }, 0.000f, 0.2f, 0.0f },
  { 1.16f, 1.02f, 0.78f, -0.05f, 0.02f, { 0.00f, 0.01f, 0.05f }, { -0.02f, 0.01f, 0.04f }, 0.000f, 0.0f, 0.0f },
  { 0.72f, 1.08f, 0.55f, -0.10f, 0.02f, { -0.03f, 0.00f, 0.10f }, { -0.04f, 0.00f, 0.07f }, 0.000f, 0.6f, 0.0f },
  { 0.98f, 1.04f, 0.85f,  0.01f, 0.05f, { -0.02f, 0.04f, 0.01f }, { 0.03f, 0.02f, -0.05f }, 0.000f, 0.3f, 0.0f },
  { 1.22f, 0.92f, 0.95f,  0.05f, 0.05f, { 0.05f, 0.01f, 0.01f }, { 0.05f, 0.00f, -0.03f }, 0.000f, 0.0f, 0.0f },
  { 1.14f, 0.90f, 0.86f,  0.02f, 0.10f, { -0.01f, 0.03f, 0.05f }, { 0.05f, 0.03f, -0.07f }, 0.030f, 0.25f, 0.0f },
  { 1.08f, 1.12f, 1.24f,  0.00f, 0.00f, { 0.00f, 0.00f, 0.01f }, { 0.01f, 0.01f, 0.00f }, 0.000f, 0.0f, 0.0f },
  { 0.95f, 1.20f, 1.25f, -0.02f, 0.02f, { 0.06f, -0.04f, 0.14f }, { 0.02f, -0.02f, 0.05f }, 0.000f, 0.4f, 0.0f },
  { 1.06f, 1.02f, 0.00f,  0.00f, 0.05f, { 0.13f, 0.02f, -0.08f }, { 0.11f, 0.00f, -0.17f }, 0.030f, 0.35f, 0.0f },
  { 1.05f, 1.10f, 0.00f,  0.00f, 0.04f, { -0.12f, 0.00f, 0.22f }, { -0.05f, 0.00f, 0.05f }, 0.000f, 0.1f, 0.0f },
  { 0.90f, 1.35f, 0.00f,  0.00f, 0.00f, { 0.00f, 0.00f, 0.00f }, { 0.00f, 0.00f, 0.00f }, 0.040f, 0.7f, 0.0f },
  { 1.22f, 0.88f, 0.00f,  0.00f, 0.07f, { 0.00f, 0.00f, 0.02f }, { 0.00f, 0.00f, 0.01f }, 0.012f, 0.0f, 0.0f },
  { 1.10f, 1.00f, 1.00f,  0.00f, 0.00f, { 0.00f, 0.00f, 0.00f }, { 0.01f, 0.01f, 0.01f }, 0.000f, 0.0f, 0.0f, 1.0f },
  { 1.36f, 0.90f, 0.90f,  0.01f, 0.04f, { 0.02f, 0.02f, 0.04f }, { 0.03f, 0.02f, 0.02f }, 0.000f, 0.0f, 0.0f, 0.8f },
  { 1.24f, 0.90f, 0.88f,  0.02f, 0.05f, { 0.05f, 0.01f, 0.03f }, { 0.04f, 0.00f, 0.01f }, 0.000f, 0.0f, 0.0f, 0.5f },
  { 1.18f, 0.94f, 0.84f,  0.04f, 0.05f, { 0.04f, 0.02f, -0.01f }, { 0.03f, 0.01f, -0.04f }, 0.000f, 0.0f, 0.0f, 0.3f },
  { 1.16f, 0.86f, 0.80f,  0.01f, 0.08f, { 0.00f, 0.03f, 0.03f }, { 0.04f, 0.02f, -0.01f }, 0.022f, 0.0f, 0.0f, 0.5f },
  { 1.02f, 1.04f, 0.98f,  0.07f, 0.03f, { 0.04f, 0.00f, -0.02f }, { 0.04f, 0.00f, -0.05f }, 0.000f, 0.45f, 0.0f, 0.0f }
};


static inline float
gimp_photo_look_noise (int x,
                       int y)
{
  unsigned int n = (unsigned int) x * 374761393u + (unsigned int) y * 668265263u;

  n = (n ^ (n >> 13)) * 1274126177u;
  n = n ^ (n >> 16);

  return (n & 0xffff) / 32767.5f - 1.0f;
}

/*  From -1 to 1. The grains are as large as in a film, not as pixels  */
static inline float
gimp_photo_look_grain (float x,
                       float y)
{
  int   ix = floorf (x);
  int   iy = floorf (y);
  float fx = x - ix;
  float fy = y - iy;
  float a, b;

  fx = fx * fx * (3.0f - 2.0f * fx);
  fy = fy * fy * (3.0f - 2.0f * fy);

  a = (gimp_photo_look_noise (ix, iy) * (1.0f - fx) +
       gimp_photo_look_noise (ix + 1, iy) * fx);
  b = (gimp_photo_look_noise (ix, iy + 1) * (1.0f - fx) +
       gimp_photo_look_noise (ix + 1, iy + 1) * fx);

  return a * (1.0f - fy) + b * fy;
}

/**
 * gimp_photo_look_apply:
 * @rgba:   one row of pixels, changed in place
 * @x:      where the row starts in the photo
 * @y:      the row
 * @width:  the size of the whole photo
 * @height: the size of the whole photo
 */
static inline void
gimp_photo_look_apply (GimpPhotoLook  look,
                       float         *rgba,
                       int            n_pixels,
                       int            x,
                       int            y,
                       int            width,
                       int            height)
{
  const GimpPhotoLookValues *v     = &gimp_photo_looks[look];
  float                      small = width < height ? width : height;
  float                      grain = small > 1200.0f ? 1200.0f / small : 1.0f;
  float                      gamma = 1.0f / v->light;
  int                        i, c;

  for (i = 0; i < n_pixels; i++, rgba += 4)
    {
      float px    = (x + i + 0.5f) / width;
      float py    = (y + 0.5f) / height;
      float light = 0.0f;
      float add   = 0.0f;
      float scale = 1.0f;
      float dark, high;

      if (v->white > 0.0f)
        {
          /*  a white dress is bright and has only a little color, skin more  */
          float top = rgba[0] > rgba[1] ? rgba[0] : rgba[1];
          float low = rgba[0] < rgba[1] ? rgba[0] : rgba[1];
          float s, t;

          top = rgba[2] > top ? rgba[2] : top;
          low = rgba[2] < low ? rgba[2] : low;
          s   = (0.34f - (top > 0.0f ? (top - low) / top : 1.0f)) / 0.20f;
          t   = (top - 0.45f) / 0.25f;
          s   = s < 0.0f ? 0.0f : (s > 1.0f ? 1.0f : s);
          t   = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
          s   = v->white * s * s * (3.0f - 2.0f * s) * t * t * (3.0f - 2.0f * t);

          for (c = 0; c < 3; c++)
            rgba[c] += s * (0.96f * top - rgba[c]);
        }

      for (c = 0; c < 3; c++)
        {
          float p = rgba[c];

          p = p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
          p = powf (p, gamma);

          /*  like a curve, so that nothing gets cut off  */
          if (v->contrast >= 1.0f)
            p += (v->contrast - 1.0f) * 4.0f * p * (1.0f - p) * (p - 0.5f) * 2.0f;
          else
            p = 0.85f + (p - 0.85f) * v->contrast;

          rgba[c] = p;
        }

      rgba[0] *= 1.0f + v->warmth;
      rgba[2] *= 1.0f - v->warmth;

      light = 0.30f * rgba[0] + 0.59f * rgba[1] + 0.11f * rgba[2];

      if (v->grain > 0.0f)
        add = v->grain * gimp_photo_look_grain ((x + i) * grain, y * grain) *
              (1.2f - light);

      if (v->vignette > 0.0f)
        {
          float dx = 2.0f * px - 1.0f;
          float dy = 2.0f * py - 1.0f;
          float d  = (dx * dx + dy * dy) / 2.0f;

          scale = 1.0f - 0.75f * v->vignette * d * d;
        }

      dark = 1.0f - light;
      dark = dark < 0.0f ? 0.0f : dark * dark;
      high = light * light;

      for (c = 0; c < 3; c++)
        {
          float p = light + v->saturation * (rgba[c] - light);

          p += dark * v->shadow[c] + high * v->bright[c] + add;
          p  = v->fade + p * (1.0f - v->fade);

          rgba[c] = p * scale;
        }

      if (v->leak > 0.0f)
        {
          /*  red light comes in at one side, and a little at the other  */
          float bend = 0.10f * sinf (py * 5.0f + 0.6f);
          float a    = (px - 0.60f + bend) / 0.40f;
          float b    = (0.16f - px + bend * 0.6f) / 0.16f;
          float s;

          a = a < 0.0f ? 0.0f : a;
          b = b < 0.0f ? 0.0f : b;
          s = v->leak * (a * a * 0.85f + b * b * 0.35f);
          s = s > 0.95f ? 0.95f : s;

          rgba[0] = 1.0f - (1.0f - rgba[0]) * (1.0f - s);
          rgba[1] = 1.0f - (1.0f - rgba[1]) * (1.0f - s * 0.45f);
          rgba[2] = 1.0f - (1.0f - rgba[2]) * (1.0f - s * 0.18f);
        }

      for (c = 0; c < 3; c++)
        rgba[c] = rgba[c] < 0.0f ? 0.0f : (rgba[c] > 1.0f ? 1.0f : rgba[c]);
    }
}
