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
 * exports: GimpPortraitJob, gimp_portrait_get_margin(), gimp_portrait_get_scale(),
 *          gimp_portrait_process()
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
  GIMP_PORTRAIT_MASCARA,
  GIMP_PORTRAIT_FOUNDATION,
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

/*  Guided filter: smooths what differs less than @edge, keeps the rest. The
 *  result is @a * src + @c, also for a @src with more pixels
 */
static inline void
gimp_portrait_smooth (const float *src,
                      float       *a,
                      float       *c,
                      float       *tmp,
                      int          width,
                      int          height,
                      int          radius,
                      float        edge)
{
  size_t n = (size_t) width * height;
  size_t i;

  for (i = 0; i < n; i++)
    a[i] = src[i] * src[i];

  gimp_portrait_mean (src, c, tmp, width, height, radius);
  gimp_portrait_mean (a,   a, tmp, width, height, radius);

  for (i = 0; i < n; i++)
    {
      float variance = a[i] - c[i] * c[i];

      variance = variance > 0.0f ? variance : 0.0f;
      a[i]     = variance / (variance + edge * edge);
      c[i]     = c[i] * (1.0f - a[i]);
    }

  gimp_portrait_mean (a, a, tmp, width, height, radius);
  gimp_portrait_mean (c, c, tmp, width, height, radius);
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

/*  Everything wide is calculated with fewer pixels, that is a lot faster in large
 *  photos and looks the same. Pieces of a photo have to begin at a multiple of
 *  this, or there are seams.
 */
static inline int
gimp_portrait_get_scale (int radius)
{
  return radius < 8 ? 1 : radius / 4;
}

/*  How far around a pixel one has to look  */
static inline int
gimp_portrait_get_margin (GimpPortraitJob job,
                          int             radius)
{
  radius += gimp_portrait_get_scale (radius) / 2;  /*  it gets rounded  */

  /*  the mean of a mean looks further  */
  if (job == GIMP_PORTRAIT_SHINE || job == GIMP_PORTRAIT_FOUNDATION ||
      job == GIMP_PORTRAIT_EYES)
    return 8 * radius + 1;
  if (job == GIMP_PORTRAIT_DARK_CIRCLES || job == GIMP_PORTRAIT_MASCARA)
    return 13 * radius + 1;

  return 5 * radius + 1;
}

/*  Of lips, compared with the skin  */
static inline float
gimp_portrait_get_redness (float a,
                           float b)
{
  return a - 0.45f * b;
}

/*  @wL, @wA, @wB: the mean of the wider area, @wS: only for some jobs.
 *  @sL, @sA, @sB are smooth, but with edges, @fL has no fine texture
 */
static inline void
gimp_portrait_look_around (GimpPortraitJob  job,
                           const float     *L,
                           const float     *sL,
                           const float     *sA,
                           const float     *sB,
                           const float     *fL,
                           float           *wL,
                           float           *wA,
                           float           *wB,
                           float           *wS,
                           float           *tmp,
                           int              width,
                           int              height,
                           int              radius)
{
  size_t n = (size_t) width * height;
  size_t i;

  /*  what is around it, but only the skin: next to an eye are lashes and
   *  brows, and next to a cheek is hair
   */
  if (job == GIMP_PORTRAIT_SHINE        ||
      job == GIMP_PORTRAIT_DARK_CIRCLES ||
      job == GIMP_PORTRAIT_FOUNDATION)
    {
      /*  dark circles are compared with the brighter skin below them  */
      float low  = job == GIMP_PORTRAIT_DARK_CIRCLES ? -12.0f : -22.0f;
      float high = job == GIMP_PORTRAIT_DARK_CIRCLES ?   2.0f :  -8.0f;
      int   wide = job == GIMP_PORTRAIT_DARK_CIRCLES ? 5 * radius : 3 * radius;

      gimp_portrait_mean (sL, wL, tmp, width, height, wide);

      for (i = 0; i < n; i++)
        {
          wS[i]  = gimp_portrait_is_skin (sA[i], sB[i]);
          wS[i] *= gimp_portrait_step (low, high, sL[i] - wL[i]) + 1e-3f;
          wS[i] += 1e-4f;  /*  there can be no skin at all  */
        }
      for (i = 0; i < n; i++)
        {
          wL[i] = wS[i] * sL[i];
          wA[i] = wS[i] * sA[i];
          wB[i] = wS[i] * sB[i];
        }
      gimp_portrait_mean (wL, wL, tmp, width, height, wide);
      gimp_portrait_mean (wA, wA, tmp, width, height, wide);
      gimp_portrait_mean (wB, wB, tmp, width, height, wide);
      gimp_portrait_mean (wS, wS, tmp, width, height, wide);
      for (i = 0; i < n; i++)
        {
          wL[i] /= wS[i];
          wA[i] /= wS[i];
          wB[i] /= wS[i];
        }
    }
  else if (job == GIMP_PORTRAIT_MASCARA)
    {
      /*  the clean skin between the traces: brighter than its surroundings, and
       *  not gray
       */
      gimp_portrait_mean (fL, wL, tmp, width, height, 5 * radius);
      for (i = 0; i < n; i++)
        wB[i] = sqrtf (sA[i] * sA[i] + sB[i] * sB[i]);
      gimp_portrait_mean (wB, wA, tmp, width, height, 5 * radius);

      for (i = 0; i < n; i++)
        {
          wS[i]  = gimp_portrait_is_skin (sA[i], sB[i]);
          wS[i] *= gimp_portrait_step (-5.0f, 3.0f, fL[i] - wL[i]) + 1e-3f;
          wS[i] *= gimp_portrait_step (-4.0f, 2.0f, wB[i] - wA[i]) + 1e-2f;
          /*  nor something colorful behind the face  */
          wS[i] *= 1.0f - 0.99f * gimp_portrait_step (7.0f, 14.0f, wB[i] - wA[i]);
          wS[i] += 1e-4f;
        }
      for (i = 0; i < n; i++)
        {
          wL[i] = wS[i] * fL[i];
          wA[i] = wS[i] * sA[i];
          wB[i] = wS[i] * sB[i];
        }
      gimp_portrait_mean (wL, wL, tmp, width, height, 5 * radius);
      gimp_portrait_mean (wA, wA, tmp, width, height, 5 * radius);
      gimp_portrait_mean (wB, wB, tmp, width, height, 5 * radius);
      gimp_portrait_mean (wS, wS, tmp, width, height, 5 * radius);
      for (i = 0; i < n; i++)
        {
          wL[i] /= wS[i];
          wA[i] /= wS[i];
          wB[i] /= wS[i];
        }

      /*  black makes the skin darker and grayer. A shadow, or a fold of a
       *  smile, is only darker and stays.
       */
      for (i = 0; i < n; i++)
        {
          float clean = sqrtf (wA[i] * wA[i] + wB[i] * wB[i]) + 1.0f;
          float here  = sqrtf (sA[i] * sA[i] + sB[i] * sB[i]);

          wS[i] = (gimp_portrait_step (0.08f, 0.24f, 1.0f - here / clean) *
                   gimp_portrait_step (1.0f, 5.0f, wL[i] - fL[i]));
        }

      /*  the soft edges of a trace belong to it, a few pixels are nothing  */
      gimp_portrait_mean (wS, wS, tmp, width, height, (radius + 1) / 2);
      gimp_portrait_mean (wS, wS, tmp, width, height, (radius + 1) / 2);
      for (i = 0; i < n; i++)
        wS[i] = gimp_portrait_step (0.05f, 0.32f, wS[i]);
    }
  else
    {
      gimp_portrait_mean (L, wL, tmp, width, height, 3 * radius);

      /*  how bright the white of the eye is, or else the skin: the mean of
       *  what is brighter than the mean
       */
      if (job == GIMP_PORTRAIT_EYES)
        {
          for (i = 0; i < n; i++)
            {
              wB[i] = gimp_portrait_step (0.0f, 16.0f, sL[i] - wL[i]) + 1e-3f;
              wS[i] = wB[i] * sL[i];
            }
          gimp_portrait_mean (wS, wS, tmp, width, height, 2 * radius);
          gimp_portrait_mean (wB, wB, tmp, width, height, 2 * radius);
          for (i = 0; i < n; i++)
            wS[i] /= wB[i];
        }

      if (job == GIMP_PORTRAIT_LIPS)
        {
          for (i = 0; i < n; i++)
            wS[i] = gimp_portrait_get_redness (sA[i], sB[i]);
          gimp_portrait_mean (wS, wA, tmp, width, height, 4 * radius);
        }
    }

  /*  no spots where a few pixels have another color, nor where the light makes the
   *  skin so pale that it has none. Hair and brows are darker.
   */
  if (job == GIMP_PORTRAIT_FOUNDATION)
    {
      for (i = 0; i < n; i++)
        {
          float skin = gimp_portrait_is_skin (sA[i], sB[i]);
          float pale = gimp_portrait_step (-14.0f, -4.0f, sL[i] - wL[i]);

          wS[i] = skin > pale ? skin : pale;
        }
      gimp_portrait_mean (wS, wS, tmp, width, height, radius);
    }
}

/*  @lab: one pixel, the others like above. @strength: see below  */
static inline void
gimp_portrait_change (GimpPortraitJob  job,
                      float           *lab,
                      float            sL,
                      float            sA,
                      float            sB,
                      float            fL,
                      float            wL,
                      float            wA,
                      float            wB,
                      float            wS,
                      float            strength,
                      const float     *color)
{
  float L = lab[0];
  float A = lab[1];
  float B = lab[2];
  float l = L;
  float a = A;
  float b = B;
  float w = strength > 1.0f ? 1.0f : strength;
  float d;

  switch (job)
    {
    case GIMP_PORTRAIT_SMOOTH_SKIN:
      w *= gimp_portrait_is_skin (sA, sB);
      l  = sL + 0.45f * (L - fL);
      a  = sA;
      b  = sB;
      break;

    case GIMP_PORTRAIT_REDNESS:
      /*  healthy skin has about as much yellow as red  */
      w *= gimp_portrait_is_skin (sA, sB);
      d  = sA - (0.50f * sB + 4.0f);
      d  = d > 0.0f ? d : 0.0f;
      a -= 0.75f * d;
      b += 0.10f * d;
      l += 0.15f * d;
      break;

    case GIMP_PORTRAIT_SHINE:
      d  = sL - wL - 1.0f;
      d  = d > 0.0f ? d : 0.0f;
      l -= 0.75f * d;
      d  = gimp_portrait_step (3.0f, 16.0f, d);
      a += d * 0.8f * (wA - a);
      b += d * 0.8f * (wB - b);
      break;

    case GIMP_PORTRAIT_DARK_CIRCLES:
      d  = wL - sL;
      d  = d > 0.0f ? d : 0.0f;
      /*  much darker is an eye or a brow  */
      w *= 1.0f - gimp_portrait_step (24.0f, 40.0f, d);
      l += 0.92f * d + 1.5f;
      a += 0.85f * (wA - sA);
      b += 0.85f * (wB - sB);

      if (strength > 1.0f)
        {
          /*  like concealer: the creases, which are finer than the shadow, nearly
           *  go as well, no violet is left, and it is a little brighter than the
           *  skin around it. Never more than that, so it can't look like a mask.
           */
          float more = strength - 1.0f;

          d  = wL + 2.5f - l;
          l += more * 0.72f * (d > 0.0f ? d : 0.0f);
          a += more * 0.75f * (wA - a);
          b += more * 0.75f * (wB - b);
        }
      break;

    case GIMP_PORTRAIT_EYES:
      {
        /*  the white gets whiter, the iris clearer, the black stays. A blue, gray
         *  or green iris can be as pale as the white and brighter than the skin,
         *  but it is darker than the brightest around it, and cooler.
         */
        float chroma = sqrtf (sA * sA + sB * sB);
        float bright = gimp_portrait_step (0.80f, 0.94f, sL / (wS + 1.0f));
        float warm   = sA + 0.5f * sB;
        float cool;
        float clear;

        /*  in a shadow the white is a little blue, but never that much  */
        bright *= gimp_portrait_step (-10.0f, -4.0f, warm);
        cool    = ((1.0f - gimp_portrait_step (-3.0f, 7.0f, warm)) *
                   (1.0f - bright));

        d  = (1.0f - gimp_portrait_step (10.0f, 24.0f, chroma)) * bright;
        l += 0.6f * (L - sL) + 0.35f * (sL - wL) * (sL > wL) * (1.0f - cool);
        l += (9.0f - 4.0f * cool) * gimp_portrait_step (12.0f, 45.0f, sL) *
             (1.0f - gimp_portrait_step (70.0f, 98.0f, l));

        /*  what gets brighter needs more color to look as colorful as before,
         *  and light eyes live from their color
         */
        clear  = l > L ? (l + 8.0f) / (L + 8.0f) : 1.0f;
        clear  = clear < 1.25f ? clear : 1.25f;
        clear  = 1.0f + (clear - 1.0f) * (1.0f - bright);
        clear *= 1.15f + 0.17f * cool;

        /*  the white is only ever too red or too yellow  */
        a *= clear + (a > 0.0f ? d * (0.50f - clear) : 0.0f);
        b *= clear + (b > 0.0f ? d * (0.50f - clear) : d * (1.0f - clear));
      }
      break;

    case GIMP_PORTRAIT_TEETH:
      /*  gums and lips are redder and darker  */
      w *= ((1.0f - gimp_portrait_step (0.45f, 0.95f,
                                        sA / (fabsf (sB) + 8.0f))) *
            gimp_portrait_step (-4.0f, 5.0f, sL - wL) *
            gimp_portrait_step (25.0f, 45.0f, sL));
      l += 0.22f * (97.0f - l);
      a  = 0.45f * a;
      b  = 0.30f * b + 0.5f;
      break;

    case GIMP_PORTRAIT_LIPS:
      /*  not the teeth, and only a little the skin, which is less red.
       *  Never nothing at all: in a bad photo, or on dark skin in warm
       *  light, they can look the same.
       */
      w *= gimp_portrait_step (2.0f, 9.0f, sA);
      w *= 0.55f + 0.45f * gimp_portrait_step (-1.0f, 4.0f, gimp_portrait_get_redness (sA, sB) - wA);
      l += 0.45f * (color[0] - wL);
      a += 0.80f * (color[1] - sA);
      b += 0.80f * (color[2] - sB);
      break;

    case GIMP_PORTRAIT_BLUSH:
      w *= gimp_portrait_is_skin (sA, sB);
      a += 0.45f * (color[1] - sA);
      b += 0.45f * (color[2] - sB);
      l += 0.12f * (color[0] - sL);
      break;

    case GIMP_PORTRAIT_HAIR:
      /*  bright strands take more color than deep shadows, which stay dark */
      d  = gimp_portrait_step (0.0f, 45.0f, l + 0.45f * (color[0] - wL));
      l += 0.45f * (color[0] - wL) * gimp_portrait_step (0.0f, 25.0f, l + 8.0f);
      a += 0.85f * (color[1] * (0.35f + 0.65f * d) - sA);
      b += 0.85f * (color[2] * (0.35f + 0.65f * d) - sB);
      break;

    case GIMP_PORTRAIT_WRINKLES:
      l = sL + 0.7f * (L - fL);
      break;

    case GIMP_PORTRAIT_MASCARA:
      /*  the pores stay  */
      d  = wL - fL;
      d  = d > 0.0f ? d : 0.0f;
      l += wS * (d + 0.3f * (fL - L));
      d  = wS * gimp_portrait_step (0.0f, 3.0f, d);
      a += d * (wA - a);
      b += d * (wB - b);
      break;

    case GIMP_PORTRAIT_FOUNDATION:
      /*  it hides the pores and the small differences of the skin, and has
       *  another color than the neck
       */
      {
        float ca = 0.80f * wA;
        float cb = 0.78f * wB;
        float cl = wL;

        if (color[0] > 1.0f)
          {
            ca = color[1];
            cb = color[2];
            cl = color[0];
          }

        w *= gimp_portrait_step (0.2f, 0.8f, wS);

        d  = 0.35f * (cl - wL);
        d  = d < -6.0f ? -6.0f : (d > 4.0f ? 4.0f : d);
        l += d + 0.20f * (L - sL);
        d  = 0.65f * (ca - wA);
        a += d < -7.0f ? -7.0f : (d > 7.0f ? 7.0f : d);
        a += 0.15f * (sA - wA);
        d  = 0.65f * (cb - wB);
        b += d < -7.0f ? -7.0f : (d > 7.0f ? 7.0f : d);
      }
      break;

    default:
      break;
    }

  l = l < 0.0f ? 0.0f : (l > 100.0f ? 100.0f : l);

  lab[0] = L + w * (l - L);
  lab[1] = A + w * (a - A);
  lab[2] = B + w * (b - B);
}

/**
 * gimp_portrait_process:
 * @lab:    L, a and b, one plane after the other, changed in place
 * @x, @y, @columns, @rows: the part that is changed, the rest is around it
 * @radius: the size of a pimple, in pixels
 * @strength: 1 is all of it. Dark circles go on up to 2
 * @color:  for makeup and hair, in CIE Lab. For less foundation the color of the
 *          skin without it, black if that is not known
 *
 * Returns: 0 when there is not enough memory, then nothing is changed.
 */
static inline int
gimp_portrait_process (float           *lab,
                       int              width,
                       int              height,
                       int              x,
                       int              y,
                       int              columns,
                       int              rows,
                       GimpPortraitJob  job,
                       int              radius,
                       float            strength,
                       const float     *color)
{
  /*  small planes: the coefficients of the smooth ones, then what is around  */
  enum { aL, cL, aA, cA, aB, cB, WL, WA, WB, WS, N_WIDE,
         SL = N_WIDE, SA, SB, L, A, B, TMP, N_SMALL };

  size_t  n      = (size_t) width * height;
  int     fabric = (job == GIMP_PORTRAIT_WRINKLES);
  int     scale;
  int     fine;
  int     sw, sh;
  size_t  sn;
  float  *mem;
  float  *full;
  float  *row;
  float  *plane[N_SMALL];
  float  *fL;
  size_t  i;
  int     r, c, k;

  radius = radius < 1 ? 1 : radius;
  scale  = gimp_portrait_get_scale (radius);
  fine   = radius / 5 < 1 ? 1 : radius / 5;
  sw     = (width  + scale - 1) / scale;
  sh     = (height + scale - 1) / scale;
  sn     = (size_t) sw * sh;

  mem  = malloc (sn * N_SMALL * sizeof (float));
  full = malloc (n * 2 * sizeof (float));
  row  = malloc ((size_t) sw * N_WIDE * sizeof (float));

  if (! mem || ! full || ! row)
    {
      free (mem);
      free (full);
      free (row);
      return 0;
    }

  for (k = 0; k < N_SMALL; k++)
    plane[k] = mem + k * sn;

  /*  the mean of scale * scale pixels  */
  for (k = 0; k < 3; k++)
    for (r = 0; r < sh; r++)
      {
        float *d    = plane[L + k] + (size_t) r * sw;
        int    last = (r + 1) * scale < height ? (r + 1) * scale : height;
        int    v;

        memset (d, 0, sw * sizeof (float));

        for (v = r * scale; v < last; v++)
          {
            const float *s = lab + k * n + (size_t) v * width;

            for (c = 0; c < width; c++)
              d[c / scale] += s[c];
          }
        for (c = 0; c < sw; c++)
          {
            int across = (c + 1) * scale < width ? scale : width - c * scale;

            d[c] /= (float) across * (last - r * scale);
          }
      }

  {
    int small = (radius + scale / 2) / scale;

    gimp_portrait_smooth (plane[L], plane[aL], plane[cL], plane[TMP], sw, sh,
                          small, fabric ? 14.0f : 6.0f);
    gimp_portrait_smooth (plane[A], plane[aA], plane[cA], plane[TMP], sw, sh,
                          small, 5.0f);
    gimp_portrait_smooth (plane[B], plane[aB], plane[cB], plane[TMP], sw, sh,
                          small, 5.0f);

    for (k = 0; k < 3; k++)
      for (i = 0; i < sn; i++)
        plane[SL + k][i] = (plane[aL + 2 * k][i] * plane[L + k][i] +
                            plane[cL + 2 * k][i]);

    /*  with fewer pixels the fine texture is gone already  */
    fL = plane[L];
    if (scale == 1)
      {
        fL = full;
        gimp_portrait_mean (plane[L], fL, plane[TMP], sw, sh, fine);
      }

    gimp_portrait_look_around (job, plane[L], plane[SL], plane[SA], plane[SB], fL,
                               plane[WL], plane[WA], plane[WB], plane[WS],
                               plane[TMP], sw, sh, small);
  }

  fL = full;
  gimp_portrait_mean (lab, fL, full + n, width, height, fine);

  for (r = y; r < y + rows; r++)
    {
      float v  = (r + 0.5f) / scale - 0.5f;
      int   v0 = v > 0.0f ? (int) v : 0;
      int   v1 = v0 + 1 < sh ? v0 + 1 : sh - 1;

      v = v > v0 ? v - v0 : 0.0f;

      for (k = 0; k < N_WIDE; k++)
        {
          const float *s0 = plane[k] + (size_t) v0 * sw;
          const float *s1 = plane[k] + (size_t) v1 * sw;

          for (c = 0; c < sw; c++)
            row[c * N_WIDE + k] = s0[c] + v * (s1[c] - s0[c]);
        }

      for (c = x; c < x + columns; c++)
        {
          float        u  = (c + 0.5f) / scale - 0.5f;
          int          u0 = u > 0.0f ? (int) u : 0;
          int          u1 = u0 + 1 < sw ? u0 + 1 : sw - 1;
          const float *p0 = row + u0 * N_WIDE;
          const float *p1 = row + u1 * N_WIDE;
          float        p[N_WIDE];
          float        pixel[3];

          i = (size_t) r * width + c;
          u = u > u0 ? u - u0 : 0.0f;

          for (k = 0; k < N_WIDE; k++)
            p[k] = p0[k] + u * (p1[k] - p0[k]);

          pixel[0] = lab[i];
          pixel[1] = lab[i + n];
          pixel[2] = lab[i + 2 * n];

          gimp_portrait_change (job, pixel,
                                p[aL] * pixel[0] + p[cL],
                                p[aA] * pixel[1] + p[cA],
                                p[aB] * pixel[2] + p[cB],
                                fL[i], p[WL], p[WA], p[WB], p[WS],
                                strength, color);

          lab[i]         = pixel[0];
          lab[i + n]     = pixel[1];
          lab[i + 2 * n] = pixel[2];
        }
    }

  free (mem);
  free (full);
  free (row);

  return 1;
}
