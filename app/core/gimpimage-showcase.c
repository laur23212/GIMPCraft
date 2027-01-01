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

/* gimpimage-showcase.c — Puts another picture in the place of one in a design.
 *
 * exports: see gimpimage-showcase.h
 * used_by: app/display/gimpstudioshowcase.c, app/tests/test-showcase.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | replace pictures | created
 */

#include "config.h"

#include <stdio.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-babl.h"

#include "gimpdrawable.h"
#include "gimpgrouplayer.h"
#include "gimpimage.h"
#include "gimpimage-frames.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-showcase.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayermask.h"
#include "gimplinklayer.h"

#include "path/gimpvectorlayer.h"

#include "text/gimptextlayer.h"

#include "gimp-intl.h"


#define PARASITE   "gimpcraft-showcase"
#define NOW        "gimpcraft-showcase-now"
#define PHOTO      "gimpcraft-showcase-photo"
#define LUM(p)     (0.299f * (p)[0] + 0.587f * (p)[1] + 0.114f * (p)[2])
#define MAX_LAG    64      /*  the largest dots that are searched  */


/*  small helpers  */

static const Babl *
showcase_format (void)
{
  return babl_format_with_space ("R'G'B'A float", babl_space ("sRGB"));
}

static inline gfloat
smooth (gfloat low,
        gfloat high,
        gfloat value)
{
  value = CLAMP ((value - low) / (high - low), 0.0f, 1.0f);

  return value * value * (3.0f - 2.0f * value);
}

/*  one line, with a window of 2 * @radius + 1. What is outside repeats the edge  */
static void
blur_line (const gfloat *in,
           gfloat       *out,
           gint          n,
           gint          stride,
           gint          radius)
{
  gdouble sum = 0.0;
  gint    i;

  for (i = -radius; i <= radius; i++)
    sum += in[(gsize) CLAMP (i, 0, n - 1) * stride];

  for (i = 0; i < n; i++)
    {
      out[(gsize) i * stride] = sum / (2 * radius + 1);

      sum += in[(gsize) MIN (i + radius + 1, n - 1) * stride];
      sum -= in[(gsize) MAX (i - radius,     0)     * stride];
    }
}

/*  nearly like a gaussian blur, and takes the same time for each radius  */
static void
blur (gfloat  *values,
      gint     width,
      gint     height,
      gdouble  sigma)
{
  gint    radius = RINT (sqrt (sigma * sigma * 6.0 + 1.0) / 2.0 - 0.5);
  gfloat *other;
  gint    pass, i;

  if (radius < 1)
    return;

  other = g_new (gfloat, (gsize) width * height);

  for (pass = 0; pass < 2; pass++)
    {
      for (i = 0; i < height; i++)
        blur_line (values + (gsize) i * width, other + (gsize) i * width,
                   width, 1, radius);

      /*  whole lines at a time, columns are slow in the memory  */
      {
        gdouble *sum = g_new0 (gdouble, width);
        gint     x, y;

        for (y = -radius; y <= radius; y++)
          {
            const gfloat *line = other + (gsize) CLAMP (y, 0, height - 1) * width;

            for (x = 0; x < width; x++)
              sum[x] += line[x];
          }

        for (y = 0; y < height; y++)
          {
            gfloat       *out  = values + (gsize) y * width;
            const gfloat *more = other + (gsize) MIN (y + radius + 1, height - 1) * width;
            const gfloat *less = other + (gsize) MAX (y - radius, 0) * width;

            for (x = 0; x < width; x++)
              {
                out[x]  = sum[x] / (2 * radius + 1);
                sum[x] += more[x] - less[x];
              }
          }

        g_free (sum);
      }
    }

  g_free (other);
}

/*  Brings the part @from of @in to the size of @out. Each new pixel is the average
 *  of what it covers, colors count as much as they can be seen
 */
static gfloat *
resize (const gfloat *in,
        gint          in_width,
        gint          in_height,
        gint          n,
        gdouble       from_x,
        gdouble       from_y,
        gdouble       scale,
        gint          width,
        gint          height)
{
  gfloat  *half   = g_new0 (gfloat, (gsize) width * in_height * n);
  gfloat  *out    = g_new0 (gfloat, (gsize) width * height * n);
  gdouble  radius = MAX (1.0, 1.0 / scale);
  gint     x, y, c, i;

  for (x = 0; x < width; x++)
    {
      gdouble center = from_x + (x + 0.5) / scale - 0.5;
      gint    first  = ceil  (center - radius);
      gint    last   = floor (center + radius);
      gdouble sum    = 0.0;

      for (i = first; i <= last; i++)
        sum += MAX (0.0, 1.0 - fabs (i - center) / radius);

      for (i = first; i <= last; i++)
        {
          gfloat weight = MAX (0.0, 1.0 - fabs (i - center) / radius) / MAX (sum, 1e-6);
          gint   k      = CLAMP (i, 0, in_width - 1);

          if (weight <= 0.0f)
            continue;

          for (y = 0; y < in_height; y++)
            for (c = 0; c < n; c++)
              half[((gsize) y * width + x) * n + c] +=
                weight * in[((gsize) y * in_width + k) * n + c];
        }
    }

  for (y = 0; y < height; y++)
    {
      gdouble  center = from_y + (y + 0.5) / scale - 0.5;
      gint     first  = ceil  (center - radius);
      gint     last   = floor (center + radius);
      gdouble  sum    = 0.0;
      gfloat  *line   = out + (gsize) y * width * n;

      for (i = first; i <= last; i++)
        sum += MAX (0.0, 1.0 - fabs (i - center) / radius);

      for (i = first; i <= last; i++)
        {
          gfloat        weight = MAX (0.0, 1.0 - fabs (i - center) / radius) / MAX (sum, 1e-6);
          const gfloat *from   = half + (gsize) CLAMP (i, 0, in_height - 1) * width * n;

          if (weight > 0.0f)
            for (x = 0; x < width * n; x++)
              line[x] += weight * from[x];
        }
    }

  g_free (half);

  return out;
}

/*  what is darker than @part of the visible pixels  */
static gfloat
percentile (const gfloat *gray,
            const gfloat *alpha,
            gsize         n,
            gdouble       part)
{
  gdouble bins[256] = { 0.0, };
  gdouble all       = 0.0;
  gdouble sum       = 0.0;
  gsize   i;
  gint    b;

  for (i = 0; i < n; i++)
    {
      bins[(gint) (CLAMP (gray[i], 0.0f, 1.0f) * 255.0f)] += alpha[i];
      all += alpha[i];
    }

  for (b = 0; b < 255; b++)
    {
      sum += bins[b];
      if (sum >= all * part)
        break;
    }

  return b / 255.0f;
}


/*  what was done to a picture  */

/*  The dots of a print come again after the same distance. Returns it, or 0.0  */
static gdouble
find_step (const gfloat *alpha,
           gint          width,
           gint          height)
{
  gdouble same[MAX_LAG + 1] = { 0.0, };
  gdouble mean  = 0.0;
  gdouble best  = 0.0;
  gdouble low   = 1.0;
  gint    found = 0;
  gsize   n     = (gsize) width * height;
  gint    lag, x, y;
  gsize   i;

  if (width < 3 * MAX_LAG)
    return 0.0;

  for (i = 0; i < n; i++)
    mean += alpha[i];
  mean /= n;

  for (lag = 0; lag <= MAX_LAG; lag++)
    for (y = 0; y < height; y += 3)
      {
        const gfloat *line = alpha + (gsize) y * width;

        for (x = 0; x < width - MAX_LAG; x++)
          same[lag] += (line[x] - mean) * (line[x + lag] - mean);
      }

  if (same[0] <= 0.0)
    return 0.0;

  /*  It is near to itself first, then in the middle between two dots not at all,
   *  and then the next dot comes
   */
  for (lag = 1; lag < MAX_LAG; lag++)
    {
      gdouble value = same[lag] / same[0];

      if (value < low)
        low = value;

      if (lag >= 5                      &&
          same[lag] >= same[lag - 1]    &&
          same[lag] >= same[lag + 1]    &&
          value - low > 0.12 && value > best + 0.05)
        {
          gdouble a = same[lag - 1], b = same[lag], c = same[lag + 1];
          gdouble d = a - 2.0 * b + c;

          best  = value;
          found = lag;

          /*  between two pixels  */
          same[0]  = same[0];
          low      = MIN (low, value);
          if (d < 0.0)
            return (lag + 0.5 * (a - c) / d) / G_SQRT2;
        }
    }

  return found / G_SQRT2;
}

/*  the part of a side which is reached  */
static gdouble
side_part (const gfloat *alpha,
           gint          width,
           gint          stride,
           gint          n,
           gsize         start)
{
  gint i, count = 0;

  for (i = 0; i < n; i++)
    count += alpha[start + (gsize) i * stride] > 0.12f;

  return (gdouble) count / n;
}

/*  Whether all colors lie between two, as in an old brown photo: those which are
 *  equally light are the same then. Gives the darkest and the lightest one
 */
static gboolean
find_two_colors (const gfloat *pixels,
                 gsize         n,
                 gdouble       color,
                 gfloat       *ink,
                 gfloat       *paper)
{
  gdouble num[64]       = { 0.0, };
  gdouble sum[64][3]    = { { 0.0, }, };
  gdouble square[64][3] = { { 0.0, }, };
  gdouble count         = 0.0;
  gdouble spread        = 0.0;
  gdouble below         = 0.0;
  gdouble away          = 0.0;
  gint    low           = -1;
  gint    high          = -1;
  gint    b, c;
  gsize   i;

  for (i = 0; i < n; i++)
    {
      const gfloat *p = pixels + i * 4;

      if (p[3] <= 0.9f)
        continue;

      b       = CLAMP ((gint) (LUM (p) * 64.0f), 0, 63);
      count  += 1.0;
      num[b] += 1.0;

      for (c = 0; c < 3; c++)
        {
          sum[b][c]    += p[c];
          square[b][c] += p[c] * p[c];
        }
    }

  if (count < 1.0)
    return FALSE;

  for (b = 0; b < 64; b++)
    {
      if (num[b] < 1.0)
        continue;

      for (c = 0; c < 3; c++)
        spread += num[b] * sqrt (MAX (0.0, square[b][c] / num[b] -
                                      (sum[b][c] / num[b]) * (sum[b][c] / num[b])));

      if (low < 0 && below + num[b] > 0.01 * count)
        low = b;
      if (high < 0 && below + num[b] >= 0.99 * count)
        high = b;

      below += num[b];
    }

  /*  a third of that is the width of the steps  */
  if (spread / (3.0 * count) > 0.016 || low < 0 || high <= low)
    return FALSE;

  /*  A sky with clouds is like that too, but it is pale. A print goes from dark
   *  to light, or it has a strong color
   */
  if (high - low < 36 && color < 0.1)
    return FALSE;

  for (c = 0; c < 3; c++)
    {
      ink[c]   = sum[low][c]  / num[low];
      paper[c] = sum[high][c] / num[high];
    }

  /*  In a drawing each step can have any color. In a print all of them are a
   *  mixture of the two
   */
  for (b = 0; b < 64; b++)
    {
      gdouble part = CLAMP ((gdouble) (b - low) / (high - low), 0.0, 1.0);

      if (num[b] >= 1.0)
        for (c = 0; c < 3; c++)
          away += num[b] * fabs (sum[b][c] / num[b] -
                                 (ink[c] + part * (paper[c] - ink[c])));
    }

  return away / (3.0 * count) < 0.024;
}

/*  Whether it is made of a few flat and strong colors with many hard edges. A
 *  drawing has flat colors as well, but large areas of them
 */
static gboolean
find_flat_colors (const gfloat *pixels,
                  gint          width,
                  gint          height,
                  gdouble       color,
                  GimpShowcase *showcase)
{
  const gint  step  = MAX (1, MAX (width, height) / 500);
  gint       *cells = g_new (gint, 4096);
  gfloat     *some  = g_new (gfloat, ((gsize) (width  + step - 1) / step) *
                                     ((height + step - 1) / step) * 3);
  gint        n     = 0;
  gint        count;
  gdouble     edges = 0.0;
  gdouble     all   = 0.0;
  gint        x, y, i, k, c;

  showcase->n_tones = 0;

  for (y = 0; y < height; y += step)
    {
      const gfloat *last = NULL;

      for (x = 0; x < width; x += step)
        {
          const gfloat *p = pixels + ((gsize) y * width + x) * 4;

          if (p[3] <= 0.9f)
            {
              last = NULL;
              continue;
            }

          if (last)
            edges += (MAX (fabsf (p[0] - last[0]),
                           MAX (fabsf (p[1] - last[1]),
                                fabsf (p[2] - last[2]))) > 0.12f);

          last = p;
          memcpy (some + n * 3, p, 3 * sizeof (gfloat));
          n++;
        }
    }

  count = n;

  /*  the most frequent color, without it the next one, and so on  */
  while (color > 0.3 && count > 100 && edges > 0.045 * count)
    {
      gdouble sum[3] = { 0.0, };
      gfloat  center[3];
      gint    best   = 0;
      gint    near   = 0;
      gint    left   = 0;

      memset (cells, 0, 4096 * sizeof (gint));

#define CELL(p) (CLAMP ((gint) ((p)[0] * 15.99f), 0, 15) * 256 + \
                 CLAMP ((gint) ((p)[1] * 15.99f), 0, 15) * 16  + \
                 CLAMP ((gint) ((p)[2] * 15.99f), 0, 15))

      for (i = 0; i < n; i++)
        cells[CELL (some + i * 3)]++;
      for (i = 1; i < 4096; i++)
        if (cells[i] > cells[best])
          best = i;

      for (i = 0; i < n; i++)
        if (CELL (some + i * 3) == best)
          for (c = 0; c < 3; c++)
            sum[c] += some[i * 3 + c];

#undef CELL

      if (cells[best] < 1)
        break;

      for (c = 0; c < 3; c++)
        center[c] = sum[c] / cells[best];

      for (i = 0; i < n; i++)
        {
          const gfloat *p = some + i * 3;

          if (fabsf (p[0] - center[0]) < 0.035f &&
              fabsf (p[1] - center[1]) < 0.035f &&
              fabsf (p[2] - center[2]) < 0.035f)
            near++;
          else
            memmove (some + left++ * 3, p, 3 * sizeof (gfloat));
        }

      n = left;

      if (near < 0.04 * count)
        break;

      if (showcase->n_tones == GIMP_SHOWCASE_MAX_TONES)
        {
          /*  too many, that is a photo  */
          showcase->n_tones = 0;
          break;
        }

      all += near;

      for (k = showcase->n_tones;
           k > 0 && LUM (showcase->tones[k - 1]) > LUM (center);
           k--)
        memcpy (showcase->tones[k], showcase->tones[k - 1], sizeof (center));
      memcpy (showcase->tones[k], center, sizeof (center));
      showcase->n_tones++;
    }

  g_free (cells);
  g_free (some);

  if (showcase->n_tones < 3 || all < 0.7 * count ||
      LUM (showcase->tones[showcase->n_tones - 1]) - LUM (showcase->tones[0]) < 0.5f)
    showcase->n_tones = 0;

  return showcase->n_tones > 0;
}

static gboolean
read_parasite (GimpLayer    *layer,
               GimpShowcase *showcase)
{
  const GimpParasite *parasite = gimp_item_parasite_find (GIMP_ITEM (layer),
                                                          PARASITE);
  GimpShowcase        s        = *showcase;
  gchar              *text;
  guint32             size;
  gint                style, cut_out, bottom, ink[3], paper[3], step;
  gint                x, y, off_x, off_y, width, height, was_width, was_height;
  gboolean            success;

  if (! parasite)
    return FALSE;

  text = (gchar *) gimp_parasite_get_data (parasite, &size);
  text = g_strndup (text, size);

  /*  whole numbers, they are written the same in every language  */
  success = (sscanf (text, "1 %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
                     &style, &cut_out, &bottom, &step,
                     &ink[0], &ink[1], &ink[2], &paper[0], &paper[1], &paper[2],
                     &x, &y, &width, &height,
                     &off_x, &off_y, &was_width, &was_height) == 18 &&
             style >= 0 && style < GIMP_SHOWCASE_N_STYLES           &&
             width > 0 && height > 0 && step > 0                    &&
             was_width > 0 && was_height > 0);

  if (success && style == GIMP_SHOWCASE_POP)
    {
      gchar **words = g_strsplit (text, " ", -1);

      /*  after the "1" and those 18  */
      if (g_strv_length (words) > 19)
        s.n_tones = CLAMP (atoi (words[19]), 0, GIMP_SHOWCASE_MAX_TONES);

      if (g_strv_length (words) == 20 + 3 * s.n_tones)
        {
          gint i;

          for (i = 0; i < 3 * s.n_tones; i++)
            s.tones[i / 3][i % 3] = CLAMP (atoi (words[20 + i]), 0, 255) / 255.0f;
        }
      else
        {
          s.n_tones = 0;
        }

      g_strfreev (words);
    }

  g_free (text);

  if (success)
    {
      gdouble sx = (gdouble) gimp_item_get_width  (GIMP_ITEM (layer)) / was_width;
      gdouble sy = (gdouble) gimp_item_get_height (GIMP_ITEM (layer)) / was_height;
      gint    now_x, now_y, i;

      gimp_item_get_offset (GIMP_ITEM (layer), &now_x, &now_y);

      s.style      = style;
      s.cut_out    = cut_out;
      s.bottom     = bottom;
      s.step       = step / 100.0;
      /*  it may have been moved and resized since then  */
      s.box        = *GEGL_RECTANGLE (RINT (now_x + (x - off_x) * sx),
                                      RINT (now_y + (y - off_y) * sy),
                                      MAX (1, RINT (width  * sx)),
                                      MAX (1, RINT (height * sy)));

      for (i = 0; i < 3; i++)
        {
          s.ink[i]   = ink[i]   / 255.0f;
          s.paper[i] = paper[i] / 255.0f;
        }

      *showcase = s;
    }

  return success;
}

static void
write_parasite (GimpLayer          *layer,
                const GimpShowcase *s,
                gint                off_x,
                gint                off_y,
                gint                width,
                gint                height,
                gboolean            push_undo)
{
  GimpParasite *parasite;
  gchar        *text;

  text = g_strdup_printf ("1 %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
                          s->style, s->cut_out, s->bottom,
                          (gint) RINT (s->step * 100.0),
                          (gint) RINT (s->ink[0] * 255),
                          (gint) RINT (s->ink[1] * 255),
                          (gint) RINT (s->ink[2] * 255),
                          (gint) RINT (s->paper[0] * 255),
                          (gint) RINT (s->paper[1] * 255),
                          (gint) RINT (s->paper[2] * 255),
                          s->box.x, s->box.y, s->box.width, s->box.height,
                          off_x, off_y, width, height);

  if (s->style == GIMP_SHOWCASE_POP)
    {
      GString *tones = g_string_new (text);
      gint     i;

      g_string_append_printf (tones, " %d", s->n_tones);
      for (i = 0; i < 3 * s->n_tones; i++)
        g_string_append_printf (tones, " %d",
                                (gint) RINT (s->tones[i / 3][i % 3] * 255));

      g_free (text);
      text = g_string_free (tones, FALSE);
    }

  parasite = gimp_parasite_new (PARASITE,
                                GIMP_PARASITE_PERSISTENT |
                                (push_undo ? GIMP_PARASITE_UNDOABLE : 0),
                                strlen (text) + 1, text);
  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, push_undo);
  gimp_parasite_free (parasite);
  g_free (text);
}


/*  the looks  */

static void
make_gray (const gfloat *pixels,
           const gfloat *alpha,
           gsize         n,
           gfloat       *gray,
           gdouble       low,
           gdouble       high)
{
  gfloat black, white;
  gsize  i;

  for (i = 0; i < n; i++)
    gray[i] = LUM (pixels + i * 4);

  black = percentile (gray, alpha, n, low);
  white = percentile (gray, alpha, n, high);

  /*  fog stays fog  */
  if (white - black < 0.3f)
    {
      gfloat middle = (white + black) / 2.0f;

      black = MAX (0.0f, middle - 0.15f);
      white = MIN (1.0f, middle + 0.15f);
    }

  for (i = 0; i < n; i++)
    gray[i] = CLAMP ((gray[i] - black) / (white - black), 0.0f, 1.0f);
}

static void
draw_style (gfloat             *pixels,
            gfloat             *alpha,
            gint                width,
            gint                height,
            const GimpShowcase *s)
{
  gsize   n    = (gsize) width * height;
  gfloat *gray = g_new (gfloat, n);
  gsize   i;
  gint    x, y, c;

  switch (s->style)
    {
    case GIMP_SHOWCASE_MONO:
      make_gray (pixels, alpha, n, gray, 0.004, 0.996);
      for (i = 0; i < n; i++)
        {
          gfloat g = gray[i];

          /*  a little more contrast in the middle  */
          g += 0.35f * g * (1.0f - g) * (2.0f * g - 1.0f);
          pixels[i * 4] = pixels[i * 4 + 1] = pixels[i * 4 + 2] = g;
        }
      break;

    case GIMP_SHOWCASE_DUO:
      make_gray (pixels, alpha, n, gray, 0.01, 0.985);
      for (i = 0; i < n; i++)
        for (c = 0; c < 3; c++)
          pixels[i * 4 + c] = s->ink[c] + gray[i] * (s->paper[c] - s->ink[c]);
      break;

    case GIMP_SHOWCASE_DOTS:
      {
        const gfloat turn = M_SQRT1_2 / s->step * 2.0 * G_PI;
        gfloat       hard = s->step * 0.55;

        make_gray (pixels, alpha, n, gray, 0.01, 0.97);
        for (i = 0; i < n; i++)
          gray[i] = powf (gray[i], 0.9f);

        blur (gray, width, height, s->step * 0.3);

        for (y = 0, i = 0; y < height; y++)
          for (x = 0; x < width; x++, i++)
            {
              /*  cos (a + b) + cos (a - b) is 2 cos (a) cos (b)  */
              gfloat screen = (0.25f * (cosf ((x + y) * turn) +
                                        cosf ((y - x) * turn)) + 0.5f);
              gfloat ink    = CLAMP ((screen - gray[i]) * hard + 0.5f, 0.0f, 1.0f);

              alpha[i] *= ink;
              for (c = 0; c < 3; c++)
                pixels[i * 4 + c] = s->ink[c];
            }
      }
      break;

    case GIMP_SHOWCASE_COPY:
      {
        gfloat *around = g_new (gfloat, n);

        make_gray (pixels, alpha, n, gray, 0.01, 0.99);
        blur (gray, width, height, MAX (width, height) / 1400.0);
        memcpy (around, gray, n * sizeof (gfloat));
        blur (around, width, height, MAX (width, height) / 28.0);

        /*  darker than what is around it, or dark at all  */
        for (i = 0; i < n; i++)
          {
            gfloat value = gray[i] - 0.55f * around[i];

            alpha[i] *= 1.0f - smooth (0.14f, 0.24f, value);
            for (c = 0; c < 3; c++)
              pixels[i * 4 + c] = s->ink[c];
          }

        g_free (around);
      }
      break;

    case GIMP_SHOWCASE_POP:
      {
        static const gfloat usual[4][3] =
        {
          { 0.11f, 0.08f, 0.39f },
          { 0.95f, 0.22f, 0.56f },
          { 1.00f, 0.83f, 0.00f },
          { 1.00f, 0.96f, 0.79f }
        };
        const gfloat (* tones)[3] = s->n_tones > 1 ? s->tones : usual;
        gint            n_tones   = s->n_tones > 1 ? s->n_tones : 4;

        /*  without the hairs, a screen for printing cannot have them  */
        make_gray (pixels, alpha, n, gray, 0.02, 0.98);
        blur (gray, width, height, MAX (width, height) / 420.0);

        for (i = 0; i < n; i++)
          {
            gfloat level = CLAMP (gray[i] * n_tones - 0.5f, 0.0f, n_tones - 1.0f);
            gint   from  = MIN ((gint) level, n_tones - 2);
            gfloat part  = CLAMP ((level - from - 0.5f) * 14.0f + 0.5f, 0.0f, 1.0f);

            for (c = 0; c < 3; c++)
              pixels[i * 4 + c] = (tones[from][c] +
                                   part * (tones[from + 1][c] - tones[from][c]));
          }
      }
      break;

    case GIMP_SHOWCASE_SHAPE:
      for (i = 0; i < n; i++)
        for (c = 0; c < 3; c++)
          pixels[i * 4 + c] = s->ink[c];
      break;

    default:
      break;
    }

  g_free (gray);
}

/*  A white edge around it, and its shadow on the paper  */
static void
draw_sticker (gfloat *pixels,
              gfloat *alpha,
              gint    width,
              gint    height,
              gint    edge)
{
  gsize   n      = (gsize) width * height;
  gfloat *paper  = g_memdup2 (alpha, n * sizeof (gfloat));
  gfloat *shadow = g_new0 (gfloat, n);
  gsize   i;
  gint    x, y, c;
  gint    down   = MAX (1, edge / 3);

  /*  what is nearer than the edge becomes paper: a blur, and then a low limit  */
  blur (paper, width, height, edge * 0.62);
  for (i = 0; i < n; i++)
    paper[i] = MAX (alpha[i], smooth (0.07f, 0.07f + 0.5f / edge, paper[i]));

  for (y = down; y < height; y++)
    for (x = down / 2; x < width; x++)
      shadow[(gsize) y * width + x] =
        paper[(gsize) (y - down) * width + x - down / 2];
  blur (shadow, width, height, edge * 0.45);

  for (i = 0; i < n; i++)
    {
      gfloat a    = alpha[i];
      gfloat p    = paper[i];
      gfloat dark = shadow[i] * 0.38f * (1.0f - p);
      gfloat all  = p + dark;

      for (c = 0; c < 3; c++)
        {
          static const gfloat white[3] = { 0.985f, 0.975f, 0.95f };
          gfloat              value    = white[c] + a * (pixels[i * 4 + c] - white[c]);

          pixels[i * 4 + c] = all > 0.0f ? (value * p + 0.12f * dark) / all : 0.0f;
        }

      alpha[i] = all;
    }

  g_free (shadow);
  g_free (paper);
}


/*  public functions  */

gboolean
gimp_showcase_is_possible (GimpLayer *layer)
{
  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  return (! gimp_viewable_get_children (GIMP_VIEWABLE (layer)) &&
          ! gimp_item_is_text_layer   (GIMP_ITEM (layer))      &&
          ! gimp_item_is_vector_layer (GIMP_ITEM (layer))      &&
          ! gimp_item_is_link_layer   (GIMP_ITEM (layer))      &&
          ! GIMP_IS_LAYER_MASK (layer)                         &&
          (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER) ||
           ! gimp_layer_has_photo_job (layer, NULL)));
}

typedef struct
{
  GeglBuffer *buffer;     /*  only to compare  */
  gint        width;
  gint        height;
  gint        columns;    /*  0: it is not a print  */
  gint        rows;
  guchar     *inside;
} Print;

static void
print_free (Print *print)
{
  g_free (print->inside);
  g_free (print);
}

static GQuark
print_quark (void)
{
  return g_quark_from_static_string ("gimp-showcase-print");
}

/*  Dots of one color, and dark and light areas like in a photo. In a pattern of
 *  dots they have all the same size, or grow from one side to the other
 */
static void
print_examine (Print     *print,
               GimpLayer *layer)
{
  GimpImage *image   = gimp_item_get_image (GIMP_ITEM (layer));
  gint       page_w  = gimp_image_get_width  (image);
  gint       page_h  = gimp_image_get_height (image);
  gint       w       = print->width;
  gint       h       = print->height;
  gint       cell    = MAX (4, MAX (w, h) / 48);
  gint       columns = w / cell;
  gint       rows    = h / cell;
  gint       n       = columns * rows;
  guchar    *alpha;
  gdouble   *part;
  gdouble    solid   = 0.0;
  gdouble    changes = 0.0;
  gdouble    slope_x = 0.0;
  gdouble    slope_y = 0.0;
  gdouble    norm_x  = 0.0;
  gdouble    norm_y  = 0.0;
  gdouble    rest    = 0.0;
  gdouble    sum[3]    = { 0.0, };
  gdouble    square[3] = { 0.0, };
  gdouble    count     = 0.0;
  gint       x, y, i, k, c;

  /*  what fills the page is its background, also with dots  */
  if (columns < 8 || rows < 8 || MIN (w, h) < 80 ||
      (w > 0.95 * page_w && h > 0.95 * page_h))
    return;

  alpha = g_new (guchar, (gsize) w * h);
  part  = g_new0 (gdouble, n);

  gegl_buffer_get (print->buffer, GEGL_RECTANGLE (0, 0, w, h), 1.0,
                   babl_format ("A u8"), alpha,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (y = 0; y < rows * cell; y++)
    {
      const guchar *line = alpha + (gsize) y * w;

      for (x = 0; x < columns * cell; x++)
        {
          part[y / cell * columns + x / cell] += line[x] > 127;

          if (x)
            changes += (line[x] > 127) != (line[x - 1] > 127);
        }
    }

  for (i = 0; i < n; i++)
    {
      part[i] /= cell * cell;
      solid   += part[i] / n;
    }

  /*  a plane through all of it, and what is left without that  */
  for (y = 0, i = 0; y < rows; y++)
    for (x = 0; x < columns; x++, i++)
      {
        gdouble dx = x - (columns - 1) / 2.0;
        gdouble dy = y - (rows    - 1) / 2.0;

        slope_x += dx * part[i];
        slope_y += dy * part[i];
        norm_x  += dx * dx;
        norm_y  += dy * dy;
      }

  for (y = 0, i = 0; y < rows; y++)
    for (x = 0; x < columns; x++, i++)
      {
        gdouble value = (part[i] - solid -
                         slope_x / norm_x * (x - (columns - 1) / 2.0) -
                         slope_y / norm_y * (y - (rows    - 1) / 2.0));

        rest += value * value / n;
      }

  /*  its color, from some lines  */
  if (solid > 0.08 && solid < 0.92 && changes / (rows * cell) > MAX (12.0, w / 60.0) &&
      sqrt (rest) > 0.1)
    {
      gfloat *line = g_new (gfloat, (gsize) w * 4);

      for (k = 1; k < 16; k++)
        {
          gegl_buffer_get (print->buffer, GEGL_RECTANGLE (0, h * k / 16, w, 1),
                           1.0, showcase_format (), line,
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

          for (x = 0; x < w; x++)
            if (line[x * 4 + 3] > 0.9f)
              {
                count += 1.0;

                for (c = 0; c < 3; c++)
                  {
                    sum[c]    += line[x * 4 + c];
                    square[c] += line[x * 4 + c] * line[x * 4 + c];
                  }
              }
        }

      g_free (line);
    }

  for (c = 0, rest = 0.0; c < 3 && count > 0.0; c++)
    rest += sqrt (MAX (0.0, square[c] / count -
                       (sum[c] / count) * (sum[c] / count))) / 3.0;

  if (count > 0.0 && rest < 0.02)
    {
      /*  Inside is what has dots on all sides  */
      print->columns = columns;
      print->rows    = rows;
      print->inside  = g_new0 (guchar, n);

      for (y = 0, i = 0; y < rows; y++)
        for (x = 0; x < columns; x++, i++)
          {
            gint sides = 0;
            gint dx, dy;

            for (dy = -1; dy <= 1; dy++)
              for (dx = -1; dx <= 1; dx++)
                {
                  gint px = x + dx;
                  gint py = y + dy;

                  if (! dx && ! dy)
                    continue;

                  while (px >= 0 && py >= 0 && px < columns && py < rows)
                    {
                      if (part[py * columns + px] > 0.02)
                        {
                          sides++;
                          break;
                        }

                      px += dx;
                      py += dy;
                    }
                }

            print->inside[i] = part[i] > 0.02 || sides >= 7;
          }
    }

  g_free (alpha);
  g_free (part);
}

static Print *
print_get (GimpLayer *layer)
{
  Print      *print  = g_object_get_qdata (G_OBJECT (layer), print_quark ());
  GeglBuffer *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  gint        width  = gegl_buffer_get_width  (buffer);
  gint        height = gegl_buffer_get_height (buffer);

  if (! print || print->buffer != buffer ||
      print->width != width || print->height != height)
    {
      print = g_new0 (Print, 1);

      print->buffer = buffer;
      print->width  = width;
      print->height = height;

      if (gimp_drawable_has_alpha (GIMP_DRAWABLE (layer)))
        print_examine (print, layer);

      g_object_set_qdata_full (G_OBJECT (layer), print_quark (),
                               print, (GDestroyNotify) print_free);
    }

  return print;
}

gboolean
gimp_showcase_is_in_print (GimpLayer *layer,
                           gint       x,
                           gint       y)
{
  Print *print;
  gint   off_x, off_y;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  gimp_item_get_offset (GIMP_ITEM (layer), &off_x, &off_y);
  x -= off_x;
  y -= off_y;

  if (x < 0 || y < 0                                 ||
      x >= gimp_item_get_width  (GIMP_ITEM (layer))  ||
      y >= gimp_item_get_height (GIMP_ITEM (layer))  ||
      ! gimp_showcase_is_possible (layer))
    return FALSE;

  print = print_get (layer);

  if (! print->columns)
    return FALSE;

  return print->inside[MIN (y * print->rows / print->height, print->rows - 1) *
                       print->columns +
                       MIN (x * print->columns / print->width, print->columns - 1)];
}

GimpLayer *
gimp_showcase_find_picture (GimpLayer *layer)
{
  GimpShowcase  look;
  GimpImage    *image;
  GimpLayer    *found = layer;
  GList        *layers;
  GList        *iter;
  gdouble       best  = 0.0;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), NULL);

  if (! gimp_showcase_is_possible (layer))
    return layer;

  gimp_showcase_examine (layer, &look);

  /*  only one flat color, without dots  */
  if (look.whole || look.style != GIMP_SHOWCASE_SHAPE)
    return layer;

  /*  a photo can be the background of the page  */
  image = gimp_item_get_image (GIMP_ITEM (layer));

  if (look.box.width  >= 0.95 * gimp_image_get_width  (image) &&
      look.box.height >= 0.95 * gimp_image_get_height (image))
    return layer;

  layers = gimp_image_get_layer_list (image);

  for (iter = layers; iter && iter->data != layer; iter = g_list_next (iter))
    {
      GimpItem      *item = iter->data;
      GeglRectangle  both;
      GeglRectangle  box;
      gdouble        area;

      if (! gimp_item_is_visible (item) || ! gimp_showcase_is_possible (iter->data))
        continue;

      gimp_item_get_offset (item, &box.x, &box.y);
      box.width  = gimp_item_get_width  (item);
      box.height = gimp_item_get_height (item);
      area       = (gdouble) box.width * box.height;

      /*  it lies on it, and it is not only a piece of tape  */
      if (area > best                                                     &&
          gegl_rectangle_intersect (&both, &box, &look.box)               &&
          (gdouble) both.width * both.height > 0.75 * area                &&
          (gdouble) both.width * both.height > 0.3 * look.box.width * look.box.height)
        {
          GimpShowcase other;

          gimp_showcase_examine (iter->data, &other);

          /*  another shape, a line or a second sheet of paper is not meant  */
          if (! other.whole &&
              (other.style == GIMP_SHOWCASE_SHAPE ||
               other.style == GIMP_SHOWCASE_COPY  ||
               (other.style == GIMP_SHOWCASE_DOTS &&
                ! print_get (iter->data)->columns)))
            continue;

          best  = area;
          found = iter->data;
        }
    }

  g_list_free (layers);

  return found;
}

void
gimp_showcase_examine (GimpLayer    *layer,
                       GimpShowcase *showcase)
{
  GimpItem      *item;
  GimpImage     *image;
  GeglBuffer    *buffer;
  GimpLayer     *parent;
  GeglRectangle  rect;
  gint           off_x, off_y;
  gint           width, height;
  gint           x0, y0, x1, y1;
  gfloat        *pixels;
  gfloat        *alpha;
  gdouble        sum[3]    = { 0.0, };
  gdouble        square[3] = { 0.0, };
  gdouble        dark[3]   = { 0.0, };
  gdouble        light[3]  = { 0.0, };
  gdouble        n_dark    = 0.0;
  gdouble        n_light   = 0.0;
  gdouble        sat       = 0.0;
  gdouble        count     = 0.0;
  gdouble        solid     = 0.0;
  gdouble        spread    = 0.0;
  gint           sides     = 0;
  gboolean       top;
  gint           x, y, c;
  gsize          i, n;

  g_return_if_fail (GIMP_IS_LAYER (layer));
  g_return_if_fail (showcase != NULL);

  item   = GIMP_ITEM (layer);
  image  = gimp_item_get_image (item);
  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  parent = gimp_layer_get_parent (layer);

  gimp_item_get_offset (item, &off_x, &off_y);
  width  = gegl_buffer_get_width  (buffer);
  height = gegl_buffer_get_height (buffer);

  memset (showcase, 0, sizeof (GimpShowcase));

  showcase->zoom     = 1.0;
  showcase->box      = *GEGL_RECTANGLE (off_x, off_y, width, height);
  showcase->step     = MAX (4.0, gimp_image_get_width (image) / 146.0);
  showcase->paper[0] = 0.97f;
  showcase->paper[1] = 0.94f;
  showcase->paper[2] = 0.87f;
  showcase->ink[0]   = 0.09f;
  showcase->ink[1]   = 0.09f;
  showcase->ink[2]   = 0.10f;

  if (parent && gimp_layer_is_frame (parent) &&
      gimp_frame_get_rect (parent, &rect))
    {
      showcase->box   = rect;
      showcase->whole = TRUE;

      /*  the drawing in it only says that a photo belongs there  */
      if (gimp_layer_is_empty_frame (layer))
        return;

      if (read_parasite (layer, showcase))
        {
          /*  the frame says where  */
          showcase->box     = rect;
          showcase->cut_out = FALSE;
          showcase->bottom  = FALSE;
          return;
        }
    }
  else if (read_parasite (layer, showcase))
    {
      return;
    }

  n      = (gsize) width * height;
  pixels = g_new (gfloat, n * 4);
  alpha  = g_new (gfloat, n);

  gegl_buffer_get (buffer, GEGL_RECTANGLE (0, 0, width, height), 1.0,
                   showcase_format (), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  x0 = width; y0 = height; x1 = y1 = 0;

  for (y = 0, i = 0; y < height; y++)
    for (x = 0; x < width; x++, i++)
      {
        const gfloat *p = pixels + i * 4;
        gfloat        l = LUM (p);

        alpha[i] = p[3];

        if (p[3] > 0.1f)
          {
            x0 = MIN (x0, x); x1 = MAX (x1, x + 1);
            y0 = MIN (y0, y); y1 = MAX (y1, y + 1);
          }

        if (p[3] <= 0.6f)
          continue;

        count += 1.0;
        sat   += MAX (p[0], MAX (p[1], p[2])) - MIN (p[0], MIN (p[1], p[2]));

        for (c = 0; c < 3; c++)
          {
            sum[c]    += p[c];
            square[c] += p[c] * p[c];
          }

        if (l < 0.25f)
          {
            n_dark += 1.0;
            for (c = 0; c < 3; c++)
              dark[c] += p[c];
          }
        else if (l > 0.75f)
          {
            n_light += 1.0;
            for (c = 0; c < 3; c++)
              light[c] += p[c];
          }
      }

  if (count < 1.0 || x1 <= x0 || y1 <= y0)
    {
      g_free (pixels);
      g_free (alpha);
      return;
    }

  /*  the place is where something can be seen, it is not the empty margin  */
  if (! showcase->whole)
    {
      showcase->box = *GEGL_RECTANGLE (off_x + x0, off_y + y0, x1 - x0, y1 - y0);

      /*  A photo reaches all sides. People who stand at the bottom reach three  */
      top    = side_part (alpha, width, 1, x1 - x0, (gsize) MIN (y0 + 2, y1 - 1) * width + x0) > 0.25;
      sides += side_part (alpha, width, 1, x1 - x0, (gsize) MAX (y1 - 3, y0) * width + x0) > 0.25;
      sides += side_part (alpha, width, width, y1 - y0, (gsize) y0 * width + MIN (x0 + 2, x1 - 1)) > 0.25;
      sides += side_part (alpha, width, width, y1 - y0, (gsize) y0 * width + MAX (x1 - 3, x0)) > 0.25;

      showcase->cut_out = ! top || sides < 2;
      showcase->bottom  = (showcase->box.y + showcase->box.height >=
                           gimp_image_get_height (image) - 2);
    }

  for (c = 0; c < 3; c++)
    spread += sqrt (MAX (0.0, square[c] / count -
                         (sum[c] / count) * (sum[c] / count))) / 3.0;

  if (spread < 0.02)
    {
      gdouble step;

      for (c = 0; c < 3; c++)
        showcase->ink[c] = sum[c] / count;

      step = find_step (alpha, width, height);

      if (step >= 3.0)
        {
          showcase->style = GIMP_SHOWCASE_DOTS;
          showcase->step  = step;
        }
      else
        {
          /*  thin lines, or one large shape  */
          blur (alpha, width, height, MAX (width, height) / 60.0);
          for (i = 0; i < n; i++)
            solid += alpha[i] > 0.9f;

          showcase->style = solid > 0.45 * count ? GIMP_SHOWCASE_SHAPE :
                                                   GIMP_SHOWCASE_COPY;
        }
    }
  else
    {
      gfloat ink[3];
      gfloat paper[3];

      if (n_dark > 0.03 * count)
        for (c = 0; c < 3; c++)
          showcase->ink[c] = dark[c] / n_dark;
      if (n_light > 0.03 * count)
        for (c = 0; c < 3; c++)
          showcase->paper[c] = light[c] / n_light;

      if (sat / count < 0.03)
        {
          showcase->style = GIMP_SHOWCASE_MONO;
        }
      else if (! showcase->cut_out &&
               find_flat_colors (pixels, width, height, sat / count, showcase))
        {
          showcase->style = GIMP_SHOWCASE_POP;
        }
      else if (find_two_colors (pixels, n, sat / count, ink, paper))
        {
          showcase->style = GIMP_SHOWCASE_DUO;
          memcpy (showcase->ink,   ink,   sizeof (ink));
          memcpy (showcase->paper, paper, sizeof (paper));
        }
      else if (showcase->cut_out)
        {
          /*  the outermost line of a sticker is white paper everywhere  */
          gfloat  *inside = g_memdup2 (alpha, n * sizeof (gfloat));
          gdouble  ring   = 0.0;
          gdouble  white  = 0.0;
          gint     edge   = MAX (3, MAX (width, height) / 90);

          blur (inside, width, height, edge * 0.7);

          for (i = 0; i < n; i++)
            if (alpha[i] > 0.97f && inside[i] > 0.62f && inside[i] < 0.85f)
              {
                const gfloat *p = pixels + i * 4;

                ring  += 1.0;
                white += (LUM (p) > 0.82f &&
                          MAX (p[0], MAX (p[1], p[2])) -
                          MIN (p[0], MIN (p[1], p[2])) < 0.16f);
              }

          if (ring > 0.0 && white > 0.85 * ring && n_light < 0.8 * count)
            showcase->style = GIMP_SHOWCASE_STICKER;

          g_free (inside);
        }
    }

  g_free (pixels);
  g_free (alpha);
}

GeglBuffer *
gimp_showcase_render (GeglBuffer         *photo,
                      GeglBuffer         *mask,
                      const GimpShowcase *showcase,
                      gint               *x,
                      gint               *y)
{
  GimpShowcase   s = *showcase;
  GeglBuffer    *result;
  gfloat        *pixels;
  gfloat        *alpha;
  gfloat        *input;
  gint           in_width, in_height;
  gint           width, height;
  gint           left, top;
  gint           margin = 0;
  gdouble        scale;
  gdouble        from_x, from_y;
  GeglRectangle  seen;
  gsize          n, i;
  gint           c;

  g_return_val_if_fail (GEGL_IS_BUFFER (photo), NULL);
  g_return_val_if_fail (mask == NULL || GEGL_IS_BUFFER (mask), NULL);
  g_return_val_if_fail (x != NULL && y != NULL, NULL);

  in_width  = gegl_buffer_get_width  (photo);
  in_height = gegl_buffer_get_height (photo);
  n         = (gsize) in_width * in_height;
  input     = g_new (gfloat, n * 4);

  gegl_buffer_get (photo, NULL, 1.0, showcase_format (), input,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  seen = *GEGL_RECTANGLE (0, 0, in_width, in_height);

  if (s.cut_out && mask)
    {
      gfloat *line = g_new (gfloat, n);
      gint    x0 = in_width, y0 = in_height, x1 = 0, y1 = 0;
      gint    px, py;

      gegl_buffer_get (mask, NULL, 1.0, babl_format ("Y float"), line,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (py = 0, i = 0; py < in_height; py++)
        for (px = 0; px < in_width; px++, i++)
          {
            /*  the last bit of the edge has the color of what was behind it  */
            gfloat a = CLAMP ((line[i] - 0.12f) / 0.8f, 0.0f, 1.0f);

            input[i * 4 + 3] *= a;

            if (a > 0.3f)
              {
                x0 = MIN (x0, px); x1 = MAX (x1, px + 1);
                y0 = MIN (y0, py); y1 = MAX (y1, py + 1);
              }
          }

      g_free (line);

      if (x1 > x0 && y1 > y0)
        seen = *GEGL_RECTANGLE (x0, y0, x1 - x0, y1 - y0);
    }
  else
    {
      s.cut_out = FALSE;

      /*  the shape of a whole photo is only a rectangle  */
      if (s.style == GIMP_SHOWCASE_SHAPE)
        s.style = GIMP_SHOWCASE_COPY;
    }

  if (s.cut_out)
    {
      gdouble w = s.box.width;
      gdouble h = s.box.height;

      /*  As large as the old one. A tall subject in a wide place may be somewhat
       *  higher than it, or it would be tiny
       */
      scale = sqrt (w * h / ((gdouble) seen.width * seen.height));
      scale = MIN (scale, 1.35 * w / seen.width);
      scale = MIN (scale, 1.35 * h / seen.height) * s.zoom;

      width  = MAX (1, RINT (seen.width  * scale));
      height = MAX (1, RINT (seen.height * scale));

      left   = RINT (s.box.x + (w - width) / 2.0 + s.x * w / 2.0);
      top    = s.bottom ? s.box.y + s.box.height - height :
                          RINT (s.box.y + (h - height) / 2.0);
      top   += RINT (s.y * h / 2.0);

      from_x = seen.x;
      from_y = seen.y;

      if (s.style == GIMP_SHOWCASE_STICKER)
        margin = MAX (6, MAX (width, height) / 11);
    }
  else
    {
      scale = MAX ((gdouble) s.box.width  / in_width,
                   (gdouble) s.box.height / in_height) * MAX (1.0, s.zoom);

      if (s.whole)
        {
          width  = MAX (s.box.width,  (gint) ceil (in_width  * scale - 1e-6));
          height = MAX (s.box.height, (gint) ceil (in_height * scale - 1e-6));
          left   = s.box.x - RINT ((width  - s.box.width)  * (1.0 + s.x) / 2.0);
          top    = s.box.y - RINT ((height - s.box.height) * (1.0 + s.y) / 2.0);
          from_x = from_y = 0.0;
        }
      else
        {
          width  = s.box.width;
          height = s.box.height;
          left   = s.box.x;
          top    = s.box.y;
          from_x = (in_width  - width  / scale) * (1.0 + s.x) / 2.0;
          from_y = (in_height - height / scale) * (1.0 + s.y) / 2.0;
        }
    }

  /*  for the edges, colors count as much as they are seen  */
  for (i = 0; i < n; i++)
    for (c = 0; c < 3; c++)
      input[i * 4 + c] *= input[i * 4 + 3];

  pixels = resize (input, in_width, in_height, 4,
                   from_x, from_y, scale, width, height);
  g_free (input);

  if (margin)
    {
      gint    w     = width  + 2 * margin;
      gint    h     = height + 2 * margin;
      gfloat *large = g_new0 (gfloat, (gsize) w * h * 4);
      gint    row;

      for (row = 0; row < height; row++)
        memcpy (large + ((gsize) (row + margin) * w + margin) * 4,
                pixels + (gsize) row * width * 4,
                (gsize) width * 4 * sizeof (gfloat));

      g_free (pixels);
      pixels  = large;
      width   = w;
      height  = h;
      left   -= margin;
      top    -= margin;
    }

  n     = (gsize) width * height;
  alpha = g_new (gfloat, n);

  for (i = 0; i < n; i++)
    {
      alpha[i] = CLAMP (pixels[i * 4 + 3], 0.0f, 1.0f);

      if (alpha[i] > 0.0f)
        for (c = 0; c < 3; c++)
          pixels[i * 4 + c] /= pixels[i * 4 + 3];
    }

  if (s.style == GIMP_SHOWCASE_STICKER && s.cut_out)
    draw_sticker (pixels, alpha, width, height, MAX (3, margin * 3 / 10));
  else
    draw_style (pixels, alpha, width, height, &s);

  for (i = 0; i < n; i++)
    pixels[i * 4 + 3] = alpha[i];
  g_free (alpha);

  result = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                            babl_format_with_space ("R'G'B'A u8",
                                                    babl_space ("sRGB")));
  gegl_buffer_set (result, NULL, 0, showcase_format (), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  *x = left;
  *y = top;

  return result;
}

/*  Only to see whether somebody else has changed the pixels  */
static guint32
get_sum (GimpLayer *layer)
{
  GeglBuffer *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  const Babl *format = babl_format ("R'G'B'A u8");
  gint        width  = gegl_buffer_get_width  (buffer);
  gint        height = gegl_buffer_get_height (buffer);
  guint32    *line   = g_new (guint32, width);
  guint32     sum    = 2166136261u;
  gint        x, y;

  for (y = 0; y < height; y++)
    {
      gegl_buffer_get (buffer, GEGL_RECTANGLE (0, y, width, 1), 1.0, format,
                       line, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (x = 0; x < width; x++)
        sum = (sum ^ line[x]) * 16777619u;
    }

  g_free (line);

  return sum;
}

static void
attach (GimpLayer     *layer,
        const gchar   *name,
        gconstpointer  data,
        gsize          size,
        gboolean       push_undo)
{
  GimpParasite *parasite;

  parasite = gimp_parasite_new (name,
                                GIMP_PARASITE_PERSISTENT |
                                (push_undo ? GIMP_PARASITE_UNDOABLE : 0),
                                size, data);
  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, push_undo);
  gimp_parasite_free (parasite);
}

static void
write_now (GimpLayer          *layer,
           const GimpShowcase *s,
           gboolean            push_undo)
{
  gchar *text = g_strdup_printf ("1 %d %d %d %d %d %u",
                                 s->style, s->cut_out,
                                 (gint) RINT (s->zoom * 1000.0),
                                 (gint) RINT (s->x    * 1000.0),
                                 (gint) RINT (s->y    * 1000.0),
                                 get_sum (layer));

  attach (layer, NOW, text, strlen (text) + 1, push_undo);
  g_free (text);
}

GBytes *
gimp_showcase_pack_photo (GeglBuffer *photo)
{
  const Babl *format = babl_format_with_space ("R'G'B'A u8", babl_space ("sRGB"));
  GdkPixbuf  *pixbuf;
  GError     *error  = NULL;
  gchar      *data   = NULL;
  gsize       size   = 0;
  gboolean    opaque = TRUE;
  gint        width, height, stride;
  gint        x, y;
  guchar     *pixels;

  g_return_val_if_fail (GEGL_IS_BUFFER (photo), NULL);

  width  = gegl_buffer_get_width  (photo);
  height = gegl_buffer_get_height (photo);
  pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, width, height);

  if (! pixbuf)
    return NULL;

  pixels = gdk_pixbuf_get_pixels (pixbuf);
  stride = gdk_pixbuf_get_rowstride (pixbuf);

  gegl_buffer_get (photo, NULL, 1.0, format, pixels, stride, GEGL_ABYSS_NONE);

  for (y = 0; y < height && opaque; y++)
    for (x = 0; x < width && opaque; x++)
      opaque = pixels[(gsize) y * stride + x * 4 + 3] == 255;

  /*  a photo is ten times smaller as a JPEG, but that has no transparency  */
  if (! opaque ||
      ! gdk_pixbuf_save_to_buffer (pixbuf, &data, &size, "jpeg", NULL,
                                   "quality", "95", NULL))
    {
      if (! gdk_pixbuf_save_to_buffer (pixbuf, &data, &size, "png", &error,
                                       "compression", "3", NULL))
        {
          g_printerr ("%s: %s\n", G_STRFUNC, error->message);
          g_clear_error (&error);
        }
    }

  g_object_unref (pixbuf);

  return data ? g_bytes_new_take (data, size) : NULL;
}

gboolean
gimp_showcase_has_photo (GimpLayer *layer)
{
  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  return gimp_item_parasite_find (GIMP_ITEM (layer), PHOTO) != NULL;
}

GeglBuffer *
gimp_showcase_get_photo (GimpLayer *layer)
{
  const GimpParasite *parasite;
  GdkPixbufLoader    *loader;
  GdkPixbuf          *pixbuf;
  GeglBuffer         *photo = NULL;
  gconstpointer       data;
  guint32             size;
  gboolean            success;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), NULL);

  parasite = gimp_item_parasite_find (GIMP_ITEM (layer), PHOTO);

  if (! parasite)
    return NULL;

  data    = gimp_parasite_get_data (parasite, &size);
  loader  = gdk_pixbuf_loader_new ();
  success = gdk_pixbuf_loader_write (loader, data, size, NULL);
  success = gdk_pixbuf_loader_close (loader, NULL) && success;
  pixbuf  = success ? gdk_pixbuf_loader_get_pixbuf (loader) : NULL;

  if (pixbuf)
    {
      const Babl *format;

      format = babl_format_with_space (gdk_pixbuf_get_has_alpha (pixbuf) ?
                                       "R'G'B'A u8" : "R'G'B' u8",
                                       babl_space ("sRGB"));
      photo  = gegl_buffer_new (GEGL_RECTANGLE (0, 0,
                                                gdk_pixbuf_get_width  (pixbuf),
                                                gdk_pixbuf_get_height (pixbuf)),
                                babl_format_with_space ("R'G'B'A u8",
                                                        babl_space ("sRGB")));
      gegl_buffer_set (photo, NULL, 0, format,
                       gdk_pixbuf_get_pixels (pixbuf),
                       gdk_pixbuf_get_rowstride (pixbuf));
    }

  g_object_unref (loader);

  return photo;
}

void
gimp_showcase_get_now (GimpLayer    *layer,
                       GeglBuffer   *photo,
                       GimpShowcase *showcase,
                       gboolean     *edited)
{
  const GimpParasite *parasite;
  gchar              *text;
  guint32             size;
  gint                style, cut_out, zoom, x, y;
  guint               sum;

  g_return_if_fail (GIMP_IS_LAYER (layer));
  g_return_if_fail (GEGL_IS_BUFFER (photo));
  g_return_if_fail (showcase != NULL && edited != NULL);

  *edited  = FALSE;
  parasite = gimp_item_parasite_find (GIMP_ITEM (layer), NOW);

  if (! parasite)
    return;

  text = (gchar *) gimp_parasite_get_data (parasite, &size);
  text = g_strndup (text, size);

  if (sscanf (text, "1 %d %d %d %d %d %u",
              &style, &cut_out, &zoom, &x, &y, &sum) == 6 &&
      style >= 0 && style < GIMP_SHOWCASE_N_STYLES && zoom > 0)
    {
      showcase->style   = style;
      showcase->cut_out = cut_out != 0;
      showcase->zoom    = zoom / 1000.0;
      showcase->x       = CLAMP (x / 1000.0, -1.0, 1.0);
      showcase->y       = CLAMP (y / 1000.0, -1.0, 1.0);

      *edited = sum != get_sum (layer);
    }

  g_free (text);

  /*  in a frame it may have been moved with the mouse  */
  if (showcase->whole)
    {
      const GeglRectangle *box    = &showcase->box;
      gint                 width  = gimp_item_get_width  (GIMP_ITEM (layer));
      gint                 height = gimp_item_get_height (GIMP_ITEM (layer));
      gdouble              scale  = (gdouble) width / gegl_buffer_get_width (photo);
      gint                 off_x, off_y;

      gimp_item_get_offset (GIMP_ITEM (layer), &off_x, &off_y);

      if (fabs (gegl_buffer_get_height (photo) * scale - height) < 3.0)
        {
          showcase->zoom = MAX (1.0, scale /
                                MAX ((gdouble) box->width  / gegl_buffer_get_width  (photo),
                                     (gdouble) box->height / gegl_buffer_get_height (photo)));

          if (width > box->width)
            showcase->x = CLAMP (2.0 * (box->x - off_x) /
                                 (width - box->width) - 1.0, -1.0, 1.0);
          if (height > box->height)
            showcase->y = CLAMP (2.0 * (box->y - off_y) /
                                 (height - box->height) - 1.0, -1.0, 1.0);
        }
    }
}

void
gimp_showcase_apply (GimpLayer          *layer,
                     const GimpShowcase *was,
                     const GimpShowcase *now,
                     GBytes             *photo,
                     GeglBuffer         *buffer,
                     gint                x,
                     gint                y,
                     const gchar        *name,
                     gboolean            push_undo)
{
  GimpDrawable *drawable;
  GimpImage    *image;
  GeglBuffer   *own;
  gint          width, height;

  g_return_if_fail (GIMP_IS_LAYER (layer));
  g_return_if_fail (GEGL_IS_BUFFER (buffer));

  g_object_set_qdata (G_OBJECT (layer), print_quark (), NULL);

  drawable = GIMP_DRAWABLE (layer);
  image    = gimp_item_get_image (GIMP_ITEM (layer));
  width    = gegl_buffer_get_width  (buffer);
  height   = gegl_buffer_get_height (buffer);

  if (push_undo)
    gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_DRAWABLE_MOD,
                                 C_("undo-type", "Replace Picture"));

  if (! gimp_drawable_has_alpha (drawable))
    gimp_layer_add_alpha (layer);

  /*  It belonged to the old picture. If only the look of the same one changes, it
   *  still fits
   */
  if (push_undo && gimp_layer_get_mask (layer) &&
      (photo || ! now || ! gimp_showcase_has_photo (layer)   ||
       width  != gimp_item_get_width  (GIMP_ITEM (layer))    ||
       height != gimp_item_get_height (GIMP_ITEM (layer))))
    gimp_layer_apply_mask (layer, GIMP_MASK_DISCARD, TRUE);

  own = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                         gimp_drawable_get_format (drawable));
  gegl_buffer_copy (buffer, NULL, GEGL_ABYSS_NONE, own, NULL);

  gimp_drawable_set_buffer_full (drawable, push_undo,
                                 C_("undo-type", "Replace Picture"),
                                 own, GEGL_RECTANGLE (x, y, 0, 0), TRUE);
  g_object_unref (own);

  if (push_undo)
    {
      /*  it is a photo now, with all that can be done to one  */
      if (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER))
        gimp_item_parasite_detach (GIMP_ITEM (layer), "gimpcraft-photo-job", TRUE);

      if (name && *name)
        gimp_item_rename (GIMP_ITEM (layer), name, NULL);
    }

  write_parasite (layer, was, x, y, width, height, push_undo);

  if (photo)
    attach (layer, PHOTO, g_bytes_get_data (photo, NULL),
            g_bytes_get_size (photo), push_undo);
  if (now)
    write_now (layer, now, push_undo);

  if (push_undo)
    gimp_image_undo_group_end (image);
}
