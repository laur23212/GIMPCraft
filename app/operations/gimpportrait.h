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

/* gimpportrait.h — The math of the portrait jobs, in CIE Lab.
 *
 * exports: GimpPortraitJob, gimp_portrait_get_margin(), gimp_portrait_process()
 * used_by: app/operations/gimpoperationportrait.c, app/tests/test-portrait.c
 * rules:   People paint roughly, so every job has to leave alone what it is not
 *          meant for: teeth and not gums, skin and not hair. It decides that by
 *          smoothed colors, because the colors of single pixels in pixelated
 *          and compressed photos are wrong.
 *          Fine texture always stays, skin without it looks like plastic.
 *          Only standard C here, to try it out without GIMP.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | portrait jobs | created
 */

#pragma once

#include <math.h>
#include <stdlib.h>
#include <string.h>


/*  saved in XCF files: only add at the end  */
typedef enum
{
  GIMP_PORTRAIT_SMOOTH_SKIN,
  GIMP_PORTRAIT_REDNESS,
  GIMP_PORTRAIT_SHINE,
  GIMP_PORTRAIT_DARK_CIRCLES,
  GIMP_PORTRAIT_EYES,
  GIMP_PORTRAIT_TEETH,
  GIMP_PORTRAIT_LIPS,
  GIMP_PORTRAIT_BLUSH,
  GIMP_PORTRAIT_HAIR,
  GIMP_PORTRAIT_WRINKLES,
  GIMP_PORTRAIT_N_JOBS
} GimpPortraitJob;


static inline float
gimp_portrait_step (float low,
                    float high,
                    float x)
{
  x = (x - low) / (high - low);
  x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);

  return x * x * (3.0f - 2.0f * x);
}

/*  The mean of the pixels around each one, in a time that does not depend on
 *  the radius. @tmp has the same size.
 */
static inline void
gimp_portrait_mean (const float *src,
                    float       *dest,
                    float       *tmp,
                    int          width,
                    int          height,
                    int          radius)
{
  int x, y;

  for (y = 0; y < height; y++)
    {
      const float *s   = src + (size_t) y * width;
      float       *d   = tmp + (size_t) y * width;
      double       sum = 0.0;
      int          n   = 0;

      for (x = 0; x < radius && x < width; x++, n++)
        sum += s[x];

      for (x = 0; x < width; x++)
        {
          if (x + radius < width)
            {
              sum += s[x + radius];
              n++;
            }
          if (x - radius - 1 >= 0)
            {
              sum -= s[x - radius - 1];
              n--;
            }
          d[x] = sum / n;
        }
    }

  /*  whole rows at once, that is a lot faster than column by column  */
  {
    double *sums = calloc (width, sizeof (double));
    int     n    = 0;

    for (y = 0; y < radius && y < height; y++, n++)
      for (x = 0; x < width; x++)
        sums[x] += tmp[(size_t) y * width + x];

    for (y = 0; y < height; y++)
      {
        float *d = dest + (size_t) y * width;

        if (y + radius < height)
          {
            const float *s = tmp + (size_t) (y + radius) * width;

            for (x = 0; x < width; x++)
              sums[x] += s[x];
            n++;
          }
        if (y - radius - 1 >= 0)
          {
            const float *s = tmp + (size_t) (y - radius - 1) * width;

            for (x = 0; x < width; x++)
              sums[x] -= s[x];
            n--;
          }
        for (x = 0; x < width; x++)
          d[x] = sums[x] / n;
      }

    free (sums);
  }
}

/*  Guided filter: smooths what differs less than @edge, keeps the rest  */
static inline void
gimp_portrait_smooth (const float *src,
                      float       *dest,
                      float       *tmp,     /*  three times the size  */
                      int          width,
                      int          height,
                      int          radius,
                      float        edge)
{
  size_t  n    = (size_t) width * height;
  float  *mean = tmp + n;
  float  *a    = tmp + 2 * n;
  size_t  i;

  for (i = 0; i < n; i++)
    a[i] = src[i] * src[i];

  gimp_portrait_mean (src, mean, tmp, width, height, radius);
  gimp_portrait_mean (a,   a,    tmp, width, height, radius);

  for (i = 0; i < n; i++)
    {
      float variance = a[i] - mean[i] * mean[i];

      variance = variance > 0.0f ? variance : 0.0f;
      a[i]     = variance / (variance + edge * edge);
      mean[i]  = mean[i] * (1.0f - a[i]);
    }

  gimp_portrait_mean (a,    a,    tmp, width, height, radius);
  gimp_portrait_mean (mean, mean, tmp, width, height, radius);

  for (i = 0; i < n; i++)
    dest[i] = a[i] * src[i] + mean[i];
}

/*  All tones of skin have nearly the same hue, only their lightness differs  */
static inline float
gimp_portrait_is_skin (float a,
                       float b)
{
  float hue    = atan2f (b, a) * 57.29578f;
  float chroma = sqrtf (a * a + b * b);

  return (gimp_portrait_step (-25.0f, 5.0f, hue) *
          (1.0f - gimp_portrait_step (82.0f, 100.0f, hue)) *
          gimp_portrait_step (2.0f, 6.0f, chroma));
}

/*  How far around a pixel one has to look  */
static inline int
gimp_portrait_get_margin (GimpPortraitJob job,
                          int             radius)
{
  return 5 * radius + 1;
}

/**
 * gimp_portrait_process:
 * @lab:    L, a and b, one plane after the other, changed in place
 * @radius: the size of a pimple, in pixels
 * @color:  for makeup and hair, in CIE Lab
 *
 * Returns: 0 when there is not enough memory, then nothing is changed.
 */
static inline int
gimp_portrait_process (float           *lab,
                       int              width,
                       int              height,
                       GimpPortraitJob  job,
                       int              radius,
                       float            strength,
                       const float     *color)
{
  size_t  n   = (size_t) width * height;
  float  *mem = malloc (n * 11 * sizeof (float));
  float  *L   = lab;
  float  *A   = lab + n;
  float  *B   = lab + 2 * n;
  float  *sL, *sA, *sB;       /*  smooth, with edges               */
  float  *fL;                 /*  without the finest texture       */
  float  *wL, *wA, *wB, *wS;  /*  the mean of the wider area       */
  float  *tmp;
  int     fabric = (job == GIMP_PORTRAIT_WRINKLES);
  int     fine;
  size_t  i;

  if (! mem)
    return 0;

  sL  = mem;
  sA  = mem + n;
  sB  = mem + 2 * n;
  fL  = mem + 3 * n;
  wL  = mem + 4 * n;
  wA  = mem + 5 * n;
  wB  = mem + 6 * n;
  wS  = mem + 7 * n;
  tmp = mem + 8 * n;

  radius = radius < 1 ? 1 : radius;
  fine   = radius / 5 < 1 ? 1 : radius / 5;

  gimp_portrait_smooth (L, sL, tmp, width, height, radius,
                        fabric ? 14.0f : 6.0f);
  gimp_portrait_smooth (A, sA, tmp, width, height, radius, 5.0f);
  gimp_portrait_smooth (B, sB, tmp, width, height, radius, 5.0f);
  gimp_portrait_mean   (L, fL, tmp, width, height, fine);

  /*  what is around it, but only the skin: next to an eye are lashes and
   *  brows, and next to a cheek is hair
   */
  if (job == GIMP_PORTRAIT_SHINE || job == GIMP_PORTRAIT_DARK_CIRCLES)
    {
      gimp_portrait_mean (sL, wL, tmp, width, height, 3 * radius);

      for (i = 0; i < n; i++)
        {
          wS[i]  = gimp_portrait_is_skin (sA[i], sB[i]);
          wS[i] *= gimp_portrait_step (-22.0f, -8.0f, sL[i] - wL[i]) + 1e-3f;
        }
      for (i = 0; i < n; i++)
        {
          wL[i] = wS[i] * sL[i];
          wA[i] = wS[i] * sA[i];
          wB[i] = wS[i] * sB[i];
        }
      gimp_portrait_mean (wL, wL, tmp, width, height, 3 * radius);
      gimp_portrait_mean (wA, wA, tmp, width, height, 3 * radius);
      gimp_portrait_mean (wB, wB, tmp, width, height, 3 * radius);
      gimp_portrait_mean (wS, wS, tmp, width, height, 3 * radius);
      for (i = 0; i < n; i++)
        {
          wL[i] /= wS[i];
          wA[i] /= wS[i];
          wB[i] /= wS[i];
        }
    }
  else
    {
      gimp_portrait_mean (L, wL, tmp, width, height, 3 * radius);

      if (job == GIMP_PORTRAIT_LIPS)
        {
          for (i = 0; i < n; i++)
            wS[i] = sA[i] - 0.45f * sB[i];
          gimp_portrait_mean (wS, wA, tmp, width, height, 4 * radius);
        }
    }

  for (i = 0; i < n; i++)
    {
      float l = L[i];
      float a = A[i];
      float b = B[i];
      float w = strength;
      float d;

      switch (job)
        {
        case GIMP_PORTRAIT_SMOOTH_SKIN:
          w *= gimp_portrait_is_skin (sA[i], sB[i]);
          l  = sL[i] + 0.45f * (L[i] - fL[i]);
          a  = sA[i];
          b  = sB[i];
          break;

        case GIMP_PORTRAIT_REDNESS:
          /*  healthy skin has about as much yellow as red  */
          w *= gimp_portrait_is_skin (sA[i], sB[i]);
          d  = sA[i] - (0.50f * sB[i] + 4.0f);
          d  = d > 0.0f ? d : 0.0f;
          a -= 0.75f * d;
          b += 0.10f * d;
          l += 0.15f * d;
          break;

        case GIMP_PORTRAIT_SHINE:
          d  = sL[i] - wL[i] - 1.0f;
          d  = d > 0.0f ? d : 0.0f;
          l -= 0.75f * d;
          d  = gimp_portrait_step (3.0f, 16.0f, d);
          a += d * 0.8f * (wA[i] - a);
          b += d * 0.8f * (wB[i] - b);
          break;

        case GIMP_PORTRAIT_DARK_CIRCLES:
          d  = wL[i] - sL[i];
          d  = d > 0.0f ? d : 0.0f;
          /*  much darker is an eye or a brow  */
          w *= 1.0f - gimp_portrait_step (18.0f, 32.0f, d);
          l += 0.70f * d + 2.0f;
          a += 0.60f * (wA[i] - sA[i]);
          b += 0.60f * (wB[i] - sB[i]);
          break;

        case GIMP_PORTRAIT_EYES:
          /*  the white gets whiter, the iris clearer, the black stays  */
          d  = (1.0f - gimp_portrait_step (10.0f, 24.0f,
                                           sqrtf (sA[i] * sA[i] +
                                                  sB[i] * sB[i]))) *
               gimp_portrait_step (0.0f, 12.0f, sL[i] - wL[i]);
          l += 0.6f * (L[i] - sL[i]) + 0.35f * (sL[i] - wL[i]) * (sL[i] > wL[i]);
          l += 9.0f * gimp_portrait_step (12.0f, 45.0f, sL[i]) *
               (1.0f - gimp_portrait_step (70.0f, 98.0f, l));
          a *= 1.15f - 0.65f * d;
          b *= 1.15f - 0.65f * d;
          break;

        case GIMP_PORTRAIT_TEETH:
          /*  gums and lips are redder and darker  */
          w *= ((1.0f - gimp_portrait_step (0.45f, 0.95f,
                                            sA[i] / (fabsf (sB[i]) + 8.0f))) *
                gimp_portrait_step (-4.0f, 5.0f, sL[i] - wL[i]) *
                gimp_portrait_step (25.0f, 45.0f, sL[i]));
          l += 0.22f * (97.0f - l);
          a  = 0.45f * a;
          b  = 0.30f * b + 0.5f;
          break;

        case GIMP_PORTRAIT_LIPS:
          /*  not the teeth, and only a little the skin, which is less red.
           *  Never nothing at all: in a bad photo, or on dark skin in warm
           *  light, they can look the same.
           */
          w *= gimp_portrait_step (2.0f, 9.0f, sA[i]);
          w *= 0.55f + 0.45f * gimp_portrait_step (-1.0f, 4.0f, wS[i] - wA[i]);
          l += 0.45f * (color[0] - wL[i]);
          a += 0.80f * (color[1] - sA[i]);
          b += 0.80f * (color[2] - sB[i]);
          break;

        case GIMP_PORTRAIT_BLUSH:
          w *= gimp_portrait_is_skin (sA[i], sB[i]);
          a += 0.45f * (color[1] - sA[i]);
          b += 0.45f * (color[2] - sB[i]);
          l += 0.12f * (color[0] - sL[i]);
          break;

        case GIMP_PORTRAIT_HAIR:
          /*  bright strands take more color than deep shadows, which stay dark */
          d  = gimp_portrait_step (0.0f, 45.0f, l + 0.45f * (color[0] - wL[i]));
          l += 0.45f * (color[0] - wL[i]) * gimp_portrait_step (0.0f, 25.0f, l + 8.0f);
          a += 0.85f * (color[1] * (0.35f + 0.65f * d) - sA[i]);
          b += 0.85f * (color[2] * (0.35f + 0.65f * d) - sB[i]);
          break;

        case GIMP_PORTRAIT_WRINKLES:
          l = sL[i] + 0.7f * (L[i] - fL[i]);
          break;

        default:
          break;
        }

      l = l < 0.0f ? 0.0f : (l > 100.0f ? 100.0f : l);

      L[i] += w * (l - L[i]);
      A[i] += w * (a - A[i]);
      B[i] += w * (b - B[i]);
    }

  free (mem);

  return 1;
}
