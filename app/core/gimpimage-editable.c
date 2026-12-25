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

/* gimpimage-editable.c — Makes layers and texts out of a flat picture.
 *
 * exports: see gimpimage-editable.h
 * used_by: see gimpimage-editable.h
 * rules:   see gimpimage-editable.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | editable pictures | created
 */

/* The picture is taken apart from the top to the bottom. First the texts: read
 * them, find the font that looks most alike, write them again on a layer, and
 * fill the place where they were. Then the elements, the small ones first: cut
 * one out, fill its place, and go on with what that looks like. What is left at
 * the end is the background.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <pango/pangocairo.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "text/gimpfont.h"
#include "text/gimptext.h"
#include "text/gimptextlayer.h"
#include "text/gimptextlayout.h"
#include "text/gimptextlayout-render.h"

#include "gimp.h"
#include "gimpasync.h"
#include "gimpchannel.h"
#include "gimpcontainer.h"
#include "gimpcontext.h"
#include "gimpdatafactory.h"
#include "gimpfacefinder.h"
#include "gimpimage.h"
#include "gimpimage-editable.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimpinpaint.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimpobjectfinder.h"
#include "gimpphotofiller.h"
#include "gimppickable.h"
#include "gimpprogress.h"
#include "gimpprojection.h"
#include "gimptextfinder.h"
#include "gimpwaitable.h"

#include "gimp-intl.h"


#define MIN_CONFIDENCE  0.6     /*  of a text, others stay pixels          */
#define MATCH_HEIGHT    40      /*  pixels, to compare letters             */
#define MATCH_WIDTH     640
#define MIN_ALIKE       0.35    /*  of a written text and the picture      */
#define N_COLORS        6
#define MAX_POINTS      5       /*  in an element                          */
#define MAX_ELEMENTS    8
#define PERSON_VOTES    1000
#define GRID            9       /*  points along the longer side           */
#define FILL_SIZE       420     /*  pixels, larger gaps are guessed rougher */
#define UNEVENNESS      0.06f
#define ROUGHNESS       0.027f  /*  more than this is no smooth surface    */


/*  R'G'B'A float, of the whole picture  */
typedef struct
{
  gfloat      *pixels;
  gint         width;
  gint         height;
  const gchar *fill_model;
} Picture;

/*  How the letters look, from 0 to 1  */
typedef struct
{
  gfloat *mask;
  gint    width;
  gint    height;
} Letters;

typedef struct
{
  guchar           *mask;         /*  of the reduced picture           */
  gint              votes;
  gint              area;
  gdouble           points[2 * MAX_POINTS];    /*  from 0 to 1         */
  gint              n_points;
  GimpObjectExtent  extent;
} Element;


/*  private functions  */

static inline gfloat *
at (const Picture *picture,
    gint           x,
    gint           y)
{
  return picture->pixels + 4 * ((gsize) y * picture->width + x);
}

static gint
compare_floats (gconstpointer a,
                gconstpointer b)
{
  gfloat x = *(const gfloat *) a;
  gfloat y = *(const gfloat *) b;

  return x < y ? -1 : x > y;
}

/*  Makes the area larger by @radius, as a box  */
static void
grow (guchar *mask,
      gint    width,
      gint    height,
      gint    radius)
{
  guchar *temp = g_new (guchar, MAX (width, height));
  gint    pass;

  for (pass = 0; pass < 2; pass++)
    {
      gint n    = pass ? height : width;
      gint m    = pass ? width  : height;
      gint step = pass ? width  : 1;
      gint i, j;

      for (i = 0; i < m; i++)
        {
          guchar *line = mask + (pass ? (gsize) i : (gsize) i * width);
          gint    last = - radius - 1;

          for (j = 0; j < n; j++)
            temp[j] = line[(gsize) j * step];

          for (j = 0; j < n; j++)
            {
              if (temp[j])
                last = j;
              line[(gsize) j * step] = (j - last <= radius);
            }

          last = n + radius;
          for (j = n - 1; j >= 0; j--)
            {
              if (temp[j])
                last = j;
              if (last - j <= radius)
                line[(gsize) j * step] = 1;
            }
        }
    }

  g_free (temp);
}

/*  Is there a pattern around the hole, or is it plain like a sky?  */
static gboolean
is_smooth (const Picture       *picture,
           const guchar        *hole,
           const GeglRectangle *rect)
{
  guchar   *ring   = g_memdup2 (hole, (gsize) rect->width * rect->height);
  guchar   *inner  = g_memdup2 (hole, (gsize) rect->width * rect->height);
  gfloat   *values = g_new (gfloat, (gsize) rect->width * rect->height);
  gdouble   sum[3][4]  = { { 0.0, } };    /*  v, v², xv, yv  */
  gdouble   place[5]   = { 0.0, };       /*  x, y, x², y², xy  */
  gfloat    uneven     = 0.0f;
  gint      n          = 0;
  gboolean  smooth;
  gint      x, y, c;

  grow (inner, rect->width, rect->height, 3);
  grow (ring,  rect->width, rect->height, 9);

  for (y = 1; y < rect->height - 1; y++)
    for (x = 1; x < rect->width - 1; x++)
      {
        gsize  i    = (gsize) y * rect->width + x;
        gfloat most = 0.0f;

        if (! ring[i] || inner[i])
          continue;

        for (c = 0; c < 3; c++)
          {
            const gfloat *p    = at (picture, rect->x + x, rect->y + y) + c;
            gssize        row  = (gssize) 4 * picture->width;
            gfloat        mean = (p[-4] + p[4] + p[-row] + p[row]) / 4.0f;

            most = MAX (most, fabsf (*p - mean));

            sum[c][0] += *p;
            sum[c][1] += SQR (*p);
            sum[c][2] += (gdouble) x * *p;
            sum[c][3] += (gdouble) y * *p;
          }

        place[0] += x;
        place[1] += y;
        place[2] += (gdouble) x * x;
        place[3] += (gdouble) y * y;
        place[4] += (gdouble) x * y;

        values[n++] = most;
      }

  /*  How far the colors are from a gradient. In a photo that is not sharp there
   *  may be different things around it, and no edge.
   */
  if (n > 2)
    {
      gdouble xx  = place[2] / n - SQR (place[0] / n);
      gdouble yy  = place[3] / n - SQR (place[1] / n);
      gdouble xy  = place[4] / n - place[0] / n * place[1] / n;
      gdouble det = MAX (xx * yy - xy * xy, 1e-6);

      for (c = 0; c < 3; c++)
        {
          gdouble vv = sum[c][1] / n - SQR (sum[c][0] / n);
          gdouble xv = sum[c][2] / n - place[0] / n * sum[c][0] / n;
          gdouble yv = sum[c][3] / n - place[1] / n * sum[c][0] / n;

          vv -= (xv * xv * yy - 2.0 * xv * yv * xy + yv * yv * xx) / det;
          uneven = MAX (uneven, sqrt (MAX (vv, 0.0)));
        }
    }

  /*  one edge that goes on behind it needs more than a blend of colors  */
  if (n > 0)
    qsort (values, n, sizeof (gfloat), compare_floats);
  smooth = (n == 0 || (values[(gsize) n * 994 / 1000] < ROUGHNESS &&
                       uneven < UNEVENNESS));

  g_debug ("%s: %.3f %.3f", G_STRFUNC,
           n ? values[(gsize) n * 994 / 1000] : 0.0, uneven);

  g_free (values);
  g_free (inner);
  g_free (ring);

  return smooth;
}

static GeglBuffer *
picture_to_buffer (const Picture *picture)
{
  GeglBuffer *buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, picture->width,
                                                        picture->height),
                                        babl_format ("R'G'B'A float"));

  gegl_buffer_set (buffer, NULL, 0, babl_format ("R'G'B'A float"),
                   picture->pixels, GEGL_AUTO_ROWSTRIDE);

  return buffer;
}

/*  Lets the neural network draw it. FALSE if that did not work  */
static gboolean
dream_hole (Picture             *picture,
            const guchar        *hole,
            const GeglRectangle *rect)
{
  GeglBuffer          *photo = picture_to_buffer (picture);
  GeglBuffer          *mask;
  gfloat              *values;
  GimpAsync           *async;
  const GimpPhotoFill *fill;
  gboolean             done  = FALSE;
  gsize                n     = (gsize) rect->width * rect->height;
  gsize                i;
  gint                 x, y, c;

  values = g_new (gfloat, n);
  for (i = 0; i < n; i++)
    values[i] = hole[i];

  mask = gegl_buffer_new (GEGL_RECTANGLE (0, 0, picture->width, picture->height),
                          babl_format ("Y float"));
  gegl_buffer_set (mask, rect, 0, babl_format ("Y float"), values,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (values);

  async = gimp_photo_filler_fill_async (photo, mask, 0, 0,
                                        picture->fill_model, NULL);
  g_object_unref (photo);
  g_object_unref (mask);

  gimp_waitable_wait (GIMP_WAITABLE (async));

  fill = gimp_async_is_finished (async) ? gimp_async_get_result (async) : NULL;

  if (fill && fill->status == GIMP_PHOTO_FILL_DONE)
    {
      gfloat *pixels = g_new (gfloat, n * 4);

      gegl_buffer_get (fill->pixels, rect, 1.0, babl_format ("R'G'B'A float"),
                       pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      done = TRUE;

      for (y = 0; y < rect->height; y++)
        for (x = 0; x < rect->width; x++)
          {
            const gfloat *p = pixels + 4 * ((gsize) y * rect->width + x);
            gfloat       *d = at (picture, rect->x + x, rect->y + y);

            if (! hole[(gsize) y * rect->width + x])
              continue;

            for (c = 0; c < 3; c++)
              d[c] = CLAMP (p[c] * p[3] + d[c] * (1.0f - p[3]), 0.0f, 1.0f);
          }

      g_free (pixels);
    }
  else if (fill)
    {
      g_printerr ("%s: %s\n", G_STRFUNC, fill->message ? fill->message : "no fill");
    }

  g_object_unref (async);

  return done;
}

/*  Guesses what is behind the hole. @hole is as large as @rect. Returns TRUE if
 *  it is a plain surface, then there is not much to guess.
 */
static gboolean
fill_hole (Picture             *picture,
           const guchar        *hole,
           const GeglRectangle *rect)
{
  gsize    n      = (gsize) rect->width * rect->height;
  gfloat  *pixels;
  gboolean smooth = is_smooth (picture, hole, rect);
  gint     x, y, c;
  gsize    i;

  if (! memchr (hole, 1, n))
    return smooth;

  if (! smooth && picture->fill_model && dream_hole (picture, hole, rect))
    return FALSE;

  pixels = g_new (gfloat, n * 4);

  for (y = 0; y < rect->height; y++)
    memcpy (pixels + (gsize) 4 * y * rect->width,
            at (picture, rect->x, rect->y + y),
            4 * rect->width * sizeof (gfloat));

  /*  inpainting works with premultiplied colors  */
  for (i = 0; i < n; i++)
    for (c = 0; c < 3; c++)
      pixels[4 * i + c] *= pixels[4 * i + 3];

  if (smooth)
    {
      gimp_inpaint_membrane (pixels, hole, rect->width, rect->height);
    }
  else
    {
      gint factor = MAX (1, (MAX (rect->width, rect->height) + FILL_SIZE - 1) / FILL_SIZE);

      if (factor == 1)
        {
          gimp_inpaint_fill (pixels, hole, rect->width, rect->height, 3, 1);
        }
      else
        {
          gint    w      = (rect->width  + factor - 1) / factor;
          gint    h      = (rect->height + factor - 1) / factor;
          gfloat *small  = g_new0 (gfloat, (gsize) w * h * 4);
          gfloat *weight = g_new0 (gfloat, (gsize) w * h);
          guchar *gap    = g_new0 (guchar, (gsize) w * h);

          for (y = 0; y < rect->height; y++)
            for (x = 0; x < rect->width; x++)
              {
                gsize from = (gsize) y * rect->width + x;
                gsize to   = (gsize) (y / factor) * w + x / factor;

                if (hole[from])
                  {
                    gap[to] = 1;
                    continue;
                  }

                for (c = 0; c < 4; c++)
                  small[4 * to + c] += pixels[4 * from + c];
                weight[to] += 1.0f;
              }

          for (i = 0; i < (gsize) w * h; i++)
            for (c = 0; c < 4; c++)
              small[4 * i + c] /= MAX (weight[i], 1.0f);

          gimp_inpaint_fill (small, gap, w, h, 3, 1);

          for (y = 0; y < rect->height; y++)
            for (x = 0; x < rect->width; x++)
              {
                gsize  to = (gsize) y * rect->width + x;
                gfloat sx = CLAMP ((x + 0.5f) / factor - 0.5f, 0.0f, w - 1.0f);
                gfloat sy = CLAMP ((y + 0.5f) / factor - 0.5f, 0.0f, h - 1.0f);
                gint   x0 = sx;
                gint   y0 = sy;
                gint   x1 = MIN (x0 + 1, w - 1);
                gint   y1 = MIN (y0 + 1, h - 1);

                if (! hole[to])
                  continue;

                sx -= x0;
                sy -= y0;

                for (c = 0; c < 4; c++)
                  pixels[4 * to + c] =
                    ((small[4 * ((gsize) y0 * w + x0) + c] * (1.0f - sx) +
                      small[4 * ((gsize) y0 * w + x1) + c] * sx) * (1.0f - sy) +
                     (small[4 * ((gsize) y1 * w + x0) + c] * (1.0f - sx) +
                      small[4 * ((gsize) y1 * w + x1) + c] * sx) * sy);
              }

          g_free (small);
          g_free (weight);
          g_free (gap);
        }
    }

  for (y = 0; y < rect->height; y++)
    for (x = 0; x < rect->width; x++)
      {
        const gfloat *p = pixels + 4 * ((gsize) y * rect->width + x);
        gfloat       *d = at (picture, rect->x + x, rect->y + y);

        if (! hole[(gsize) y * rect->width + x])
          continue;

        for (c = 0; c < 3; c++)
          d[c] = p[3] > 1e-4f ? CLAMP (p[c] / p[3], 0.0f, 1.0f) : 0.0f;
        d[3] = CLAMP (p[3], 0.0f, 1.0f);
      }

  g_free (pixels);

  return smooth;
}


/*  texts  */

/*  From the middle of the letters: at their edges the colors are mixed  */
static void
measure_color (const gfloat *pixels,
               gint          width,
               gint          height,
               const gfloat *mask,
               gfloat       *color)
{
  gint radius;

  for (radius = MIN (3, height / 20); radius >= 0; radius--)
    {
      gfloat *values = g_new (gfloat, (gsize) width * height);
      gint    n      = 0;
      gint    x, y, i, c;

      for (c = 0; c < 3; c++)
        {
          n = 0;

          for (y = radius; y < height - radius; y++)
            for (x = radius; x < width - radius; x++)
              {
                gsize    place = (gsize) y * width + x;
                gboolean full  = mask[place] > 0.7f;

                for (i = 1; i <= radius && full; i++)
                  full = (mask[place - i] > 0.7f && mask[place + i] > 0.7f &&
                          mask[place - (gsize) i * width] > 0.7f &&
                          mask[place + (gsize) i * width] > 0.7f);

                if (full)
                  values[n++] = pixels[4 * place + c];
              }

          if (n < 20)
            break;

          qsort (values, n, sizeof (gfloat), compare_floats);
          color[c] = values[n / 2];
        }

      g_free (values);

      if (n >= 20)
        return;
    }
}

/*  How much of a letter each pixel is, when this is the color of the letters.
 *  @mask says roughly where they are. What is behind them is not the same
 *  everywhere, so it is guessed from what is around them.
 */
static void
refine_letters (const gfloat  *pixels,
                gint           width,
                gint           height,
                const gdouble *color,
                gfloat        *mask)
{
  gsize   n      = (gsize) width * height;
  guchar *hole   = g_new (guchar, n);
  gfloat *behind = g_memdup2 (pixels, n * 4 * sizeof (gfloat));
  gsize   i;
  gint    c;

  for (i = 0; i < n; i++)
    hole[i] = mask[i] > 0.3f;
  grow (hole, width, height, MAX (2, height / 40));

  if (memchr (hole, 0, n))
    gimp_inpaint_membrane (behind, hole, width, height);

  for (i = 0; i < n; i++)
    {
      gfloat between = 0.0f;
      gfloat far     = 0.0f;

      for (c = 0; c < 3; c++)
        {
          between += ((pixels[4 * i + c] - behind[4 * i + c]) *
                      (color[c]          - behind[4 * i + c]));
          far     += SQR (color[c] - behind[4 * i + c]);
        }

      if (! hole[i])
        mask[i] = 0.0f;
      else if (far > 0.01f)
        mask[i] = CLAMP (between / far, 0.0f, 1.0f);
    }

  g_free (behind);
  g_free (hole);
}

/*  The most frequent colors, for letters on a photo. Each of them could be the
 *  one of the letters.
 */
static void
find_colors (const gfloat *pixels,
             gsize         n,
             gdouble       colors[N_COLORS][3])
{
  gsize step = MAX (1, n / 20000);
  gint  pass, k, c;
  gsize i;

  /*  start with those that are most different from each other  */
  for (c = 0; c < 3; c++)
    colors[0][c] = pixels[c];

  for (k = 1; k < N_COLORS; k++)
    {
      gdouble farthest = -1.0;
      gsize   best     = 0;

      for (i = 0; i < n; i += step)
        {
          gdouble nearest = G_MAXDOUBLE;
          gint    j;

          for (j = 0; j < k; j++)
            nearest = MIN (nearest,
                           SQR (pixels[4 * i]     - colors[j][0]) +
                           SQR (pixels[4 * i + 1] - colors[j][1]) +
                           SQR (pixels[4 * i + 2] - colors[j][2]));

          if (nearest > farthest)
            {
              farthest = nearest;
              best     = i;
            }
        }

      for (c = 0; c < 3; c++)
        colors[k][c] = pixels[4 * best + c];
    }

  for (pass = 0; pass < 10; pass++)
    {
      gdouble sum[N_COLORS][4] = { { 0.0, } };

      for (i = 0; i < n; i += step)
        {
          gdouble nearest = G_MAXDOUBLE;
          gint    best    = 0;

          for (k = 0; k < N_COLORS; k++)
            {
              gdouble d = (SQR (pixels[4 * i]     - colors[k][0]) +
                           SQR (pixels[4 * i + 1] - colors[k][1]) +
                           SQR (pixels[4 * i + 2] - colors[k][2]));

              if (d < nearest)
                {
                  nearest = d;
                  best    = k;
                }
            }

          for (c = 0; c < 3; c++)
            sum[best][c] += pixels[4 * i + c];
          sum[best][3] += 1.0;
        }

      for (k = 0; k < N_COLORS; k++)
        for (c = 0; c < 3 && sum[k][3] > 0.0; c++)
          colors[k][c] = sum[k][c] / sum[k][3];
    }
}

/*  Only what has nearly this color  */
static gfloat *
separate_color (const gfloat  *pixels,
                gint           width,
                gint           height,
                const gdouble *color)
{
  gsize   n    = (gsize) width * height;
  gfloat *mask = g_new (gfloat, n);
  gsize   i;

  for (i = 0; i < n; i++)
    {
      gdouble d = sqrt (SQR (pixels[4 * i]     - color[0]) +
                        SQR (pixels[4 * i + 1] - color[1]) +
                        SQR (pixels[4 * i + 2] - color[2]));

      mask[i] = CLAMP (1.0 - (d - 0.08) / 0.2, 0.0, 1.0);
    }

  refine_letters (pixels, width, height, color, mask);

  return mask;
}

/*  The colors of the letters and of what is behind them, and how much of a
 *  letter each pixel is. The colors at the edge of the box are not of letters.
 */
static gfloat *
separate_letters (const gfloat *pixels,
                  gint          width,
                  gint          height,
                  gfloat       *color)
{
  gsize    n         = (gsize) width * height;
  gfloat  *mask      = g_new (gfloat, n);
  gdouble  colors[2][3];
  gdouble  sum[2][4] = { { 0.0, } };
  gfloat  *distances = g_new (gfloat, n);
  gfloat  *sorted;
  gfloat   limit;
  gint     pass, k, c, x, y;
  gsize    i;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      if (x < 2 || y < 2 || x >= width - 2 || y >= height - 2)
        {
          const gfloat *p = pixels + 4 * ((gsize) y * width + x);

          for (c = 0; c < 3; c++)
            sum[0][c] += p[c];
          sum[0][3] += 1.0;
        }

  for (c = 0; c < 3; c++)
    colors[0][c] = sum[0][c] / MAX (sum[0][3], 1.0);

  /*  the letters are what is most different from that  */
  for (i = 0; i < n; i++)
    distances[i] = sqrtf (SQR (pixels[4 * i]     - colors[0][0]) +
                          SQR (pixels[4 * i + 1] - colors[0][1]) +
                          SQR (pixels[4 * i + 2] - colors[0][2]));

  sorted = g_memdup2 (distances, n * sizeof (gfloat));
  qsort (sorted, n, sizeof (gfloat), compare_floats);
  limit = sorted[n * 92 / 100];
  g_free (sorted);

  memset (sum, 0, sizeof (sum));
  for (i = 0; i < n; i++)
    if (distances[i] >= limit)
      {
        for (c = 0; c < 3; c++)
          sum[1][c] += pixels[4 * i + c];
        sum[1][3] += 1.0;
      }
  for (c = 0; c < 3; c++)
    colors[1][c] = sum[1][c] / MAX (sum[1][3], 1.0);

  for (pass = 0; pass < 8; pass++)
    {
      memset (sum, 0, sizeof (sum));

      for (i = 0; i < n; i++)
        {
          const gfloat *p = pixels + 4 * i;
          gdouble       d[2];

          for (k = 0; k < 2; k++)
            d[k] = sqrt (SQR (p[0] - colors[k][0]) + SQR (p[1] - colors[k][1]) +
                         SQR (p[2] - colors[k][2]));

          mask[i] = d[0] / MAX (d[0] + d[1], 1e-6);

          /*  what is in between is the edge of a letter, and says nothing  */
          k = mask[i] > 0.5f;
          if (mask[i] < 0.25f || mask[i] > 0.75f)
            {
              for (c = 0; c < 3; c++)
                sum[k][c] += p[c];
              sum[k][3] += 1.0;
            }
        }

      for (k = 0; k < 2; k++)
        if (sum[k][3] > 0.0)
          for (c = 0; c < 3; c++)
            colors[k][c] = sum[k][c] / sum[k][3];
    }

  for (c = 0; c < 3; c++)
    color[c] = colors[1][c];

  g_free (distances);

  refine_letters (pixels, width, height, colors[1], mask);

  return mask;
}

/*  Without what is empty around them. Returns FALSE if there is nothing  */
static gboolean
crop_letters (const gfloat  *mask,
              gint           width,
              gint           height,
              GeglRectangle *rect)
{
  gint x1 = width, y1 = height, x2 = -1, y2 = -1;
  gint x, y;

  for (y = 0; y < height; y++)
    {
      gfloat sum = 0.0f;

      for (x = 0; x < width; x++)
        sum += mask[(gsize) y * width + x] > 0.5f;

      if (sum >= 1.0f)
        {
          y1 = MIN (y1, y);
          y2 = MAX (y2, y);
        }
    }

  for (x = 0; x < width; x++)
    {
      gfloat sum = 0.0f;

      for (y = 0; y < height; y++)
        sum += mask[(gsize) y * width + x] > 0.5f;

      if (sum >= 1.0f)
        {
          x1 = MIN (x1, x);
          x2 = MAX (x2, x);
        }
    }

  rect->x      = x1;
  rect->y      = y1;
  rect->width  = x2 - x1 + 1;
  rect->height = y2 - y1 + 1;

  return x2 >= x1 && y2 >= y1;
}

/*  Makes them @width wide and @height high  */
static Letters
resize_letters (const gfloat        *mask,
                gint                 mask_width,
                const GeglRectangle *rect,
                gint                 width,
                gint                 height)
{
  Letters letters = { g_new (gfloat, (gsize) width * height), width, height };
  gint    x, y, i, j;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gdouble left   = (gdouble) x       * rect->width  / width;
        gdouble right  = (gdouble) (x + 1) * rect->width  / width;
        gdouble top    = (gdouble) y       * rect->height / height;
        gdouble bottom = (gdouble) (y + 1) * rect->height / height;
        gdouble sum    = 0.0;

        for (j = top; j < bottom && j < rect->height; j++)
          for (i = left; i < right && i < rect->width; i++)
            sum += (mask[(gsize) (rect->y + j) * mask_width + rect->x + i] *
                    (MIN (right,  i + 1.0) - MAX (left, (gdouble) i)) *
                    (MIN (bottom, j + 1.0) - MAX (top,  (gdouble) j)));

        letters.mask[y * width + x] = sum / ((right - left) * (bottom - top));
      }

  return letters;
}

/*  Writes the text with a font, only to look at it. Free the mask  */
static gfloat *
write_text (GimpImage   *image,
            GimpFont    *font,
            const gchar *string,
            gdouble      size,
            gdouble      space,
            gint        *width,
            gint        *height)
{
  GimpText       *text;
  GimpTextLayout *layout;
  gfloat         *mask = NULL;

  text = g_object_new (GIMP_TYPE_TEXT,
                       "text",           string,
                       "font",           font,
                       "font-size",      size,
                       "font-size-unit", gimp_unit_pixel (),
                       "letter-spacing", space,
                       NULL);
  layout = gimp_text_layout_new (text, image, 72.0, 72.0, NULL);

  if (layout && gimp_text_layout_get_size (layout, width, height) &&
      *width < 32000 && *height < 8000)
    {
      cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_A8,
                                                             *width, *height);
      cairo_t         *cr      = cairo_create (surface);
      const guchar    *data;
      gint             stride;
      gint             x, y;

      gimp_text_layout_render (layout, cr, text->base_dir, FALSE);
      cairo_destroy (cr);
      cairo_surface_flush (surface);

      data   = cairo_image_surface_get_data (surface);
      stride = cairo_image_surface_get_stride (surface);
      mask   = g_new (gfloat, (gsize) *width * *height);

      for (y = 0; data && y < *height; y++)
        for (x = 0; x < *width; x++)
          mask[(gsize) y * *width + x] = data[(gsize) y * stride + x] / 255.0f;

      cairo_surface_destroy (surface);
    }

  g_clear_object (&layout);
  g_object_unref (text);

  return mask;
}

/*  1 is the same, less is worse  */
static gdouble
compare_font (GimpImage     *image,
              GimpFont      *font,
              const gchar   *string,
              const Letters *letters,
              gdouble        ratio)
{
  GeglRectangle  rect;
  Letters        other;
  gfloat        *mask;
  gdouble        both  = 0.0;
  gdouble        any   = 0.0;
  gdouble        score = -1.0;
  gdouble        wrong;
  gint           width, height;
  gint           i;

  /*  capital letters are about 0.7 of the size  */
  mask = write_text (image, font, string, letters->height * 1.4, 0.0,
                     &width, &height);

  if (mask && crop_letters (mask, width, height, &rect))
    {
      wrong = fabs (log ((gdouble) rect.width / rect.height / ratio));

      /*  much wider or narrower, there is no need to look closer  */
      if (wrong < 0.35)
        {
          other = resize_letters (mask, width, &rect,
                                  letters->width, letters->height);

          for (i = 0; i < letters->width * letters->height; i++)
            {
              both += MIN (letters->mask[i], other.mask[i]);
              any  += MAX (letters->mask[i], other.mask[i]);
            }

          score = both / MAX (any, 1.0) - 0.8 * wrong;
          g_free (other.mask);
        }
    }

  g_free (mask);

  return score;
}

/*  Could these be the letters of the text? Tries only a few fonts  */
static gdouble
look_like_letters (GimpImage           *image,
                   const gchar         *string,
                   const gfloat        *mask,
                   gint                 width,
                   const GeglRectangle *rect,
                   GList               *used)
{
  GimpContainer *fonts = gimp_data_factory_get_container (image->gimp->font_factory);
  gint           n     = gimp_container_get_n_children (fonts);
  gdouble        ratio = (gdouble) rect->width / rect->height;
  gdouble        best  = -1.0;
  Letters        letters;
  gint           i;

  letters = resize_letters (mask, width, rect,
                            CLAMP (MATCH_HEIGHT * rect->width / rect->height,
                                   4, MATCH_WIDTH),
                            MATCH_HEIGHT);

  for (i = 0; i < n; i += MAX (1, n / 40))
    best = MAX (best,
                compare_font (image,
                              (GimpFont *) gimp_container_get_child_by_index (fonts, i),
                              string, &letters, ratio));

  for (; used; used = g_list_next (used))
    best = MAX (best, compare_font (image, used->data, string, &letters, ratio));

  g_free (letters.mask);

  return best;
}

/*  @used are the fonts of the lines before, a poster has only a few  */
static GimpFont *
find_font (GimpImage     *image,
           GimpContext   *context,
           const gchar   *string,
           const Letters *letters,
           gdouble        ratio,
           GList        **used)
{
  GimpContainer *fonts;
  GimpFont      *best       = NULL;
  gdouble        best_score = -1.0;
  GList         *list;
  gint           i;

  fonts = gimp_data_factory_get_container (image->gimp->font_factory);

  for (i = 0; i < gimp_container_get_n_children (fonts); i++)
    {
      GimpFont *font  = (GimpFont *) gimp_container_get_child_by_index (fonts, i);
      gdouble   score = compare_font (image, font, string, letters, ratio);

      if (score > best_score)
        {
          best_score = score;
          best       = font;
        }
    }

  for (list = *used; list && best; list = g_list_next (list))
    if (compare_font (image, list->data, string, letters, ratio) > best_score - 0.04)
      {
        best = list->data;
        break;
      }

  if (! best)
    best = gimp_context_get_font (context);

  if (! g_list_find (*used, best))
    *used = g_list_append (*used, best);

  g_debug ("%s: '%s' is %s, %.2f", G_STRFUNC, string,
           gimp_object_get_name (best), best_score);

  return best;
}

/*  The letters of a layer, where they are in it  */
static gboolean
get_layer_letters (GimpLayer     *layer,
                   GeglRectangle *rect)
{
  gint      width  = gimp_item_get_width  (GIMP_ITEM (layer));
  gint      height = gimp_item_get_height (GIMP_ITEM (layer));
  gfloat   *alpha  = g_new (gfloat, (gsize) width * height);
  gboolean  found;

  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, width, height), 1.0,
                   babl_format ("A float"), alpha,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  found = crop_letters (alpha, width, height, rect);
  g_free (alpha);

  return found;
}

/*  Finds the size, the space between the letters, and the place, for which the
 *  written text covers the letters of the picture best. @found gets where its
 *  letters are then.
 */
static gdouble
fit_text (GimpImage           *image,
          GimpFont            *font,
          const gchar         *string,
          const gfloat        *mask,
          gint                 width,
          gint                 height,
          const GeglRectangle *rect,
          gdouble             *size,
          gdouble             *space,
          GeglRectangle       *found)
{
  GeglRectangle  real;
  gfloat        *test;
  gdouble        sizes[6];
  gdouble        by_height = rect->height;
  gdouble        by_width  = rect->height;
  gdouble        best      = -1.0;
  gdouble        sum       = 0.0;
  gint           n_letters = g_utf8_strlen (string, -1);
  gint           test_width, test_height;
  gint           pass, i, x, y;

  for (pass = 0; pass < 3; pass++)
    {
      test = write_text (image, font, string, by_height, 0.0,
                         &test_width, &test_height);
      if (test && crop_letters (test, test_width, test_height, &real))
        by_height = CLAMP (by_height * rect->height / real.height, 1.0, 8000.0);
      g_free (test);

      test = write_text (image, font, string, by_width, 0.0,
                         &test_width, &test_height);
      if (test && crop_letters (test, test_width, test_height, &real))
        by_width = CLAMP (by_width * rect->width / real.width, 1.0, 8000.0);
      g_free (test);
    }

  *size  = by_height;
  *space = 0.0;
  *found = *rect;

  for (i = 0; i < width * height; i++)
    sum += mask[i];

  /*  most people choose a round size  */
  sizes[0] = RINT (by_width);
  sizes[1] = RINT (by_height);
  sizes[2] = RINT (by_width  * 10.0) / 10.0;
  sizes[3] = RINT (by_height * 10.0) / 10.0;
  sizes[4] = sizes[1] + 1.0;
  sizes[5] = MAX (1.0, sizes[1] - 1.0);

  for (i = 0; i < 2 * G_N_ELEMENTS (sizes); i++)
    {
      gdouble try_size  = MAX (1.0, sizes[i / 2]);
      gdouble try_space = 0.0;
      gdouble weight    = 0.0;
      gint    left, top;
      gint    dx, dy;

      if (fabs (try_size / by_height - 1.0) > MAX (0.06, 2.0 / rect->height))
        continue;

      test = write_text (image, font, string, try_size, 0.0,
                         &test_width, &test_height);

      if (test && i % 2 && n_letters > 1 &&
          crop_letters (test, test_width, test_height, &real))
        {
          /*  a little more or less space makes it as wide  */
          try_space = (gdouble) (rect->width - real.width) / (n_letters - 1);
          g_free (test);

          if (abs (rect->width - real.width) < 2 ||
              fabs (try_space) > 0.4 * try_size)
            continue;

          test = write_text (image, font, string, try_size, try_space,
                             &test_width, &test_height);
        }

      if (! test || ! crop_letters (test, test_width, test_height, &real))
        {
          g_free (test);
          continue;
        }

      for (y = 0; y < real.height; y++)
        for (x = 0; x < real.width; x++)
          weight += test[(gsize) (real.y + y) * test_width + real.x + x];

      left = rect->x + (rect->width  - real.width)  / 2;
      top  = rect->y + (rect->height - real.height) / 2;

      for (dy = -2; dy <= 2; dy++)
        for (dx = -2; dx <= 2; dx++)
          {
            gdouble both = 0.0;
            gdouble score;

            for (y = MAX (0, - top - dy); y < real.height && top + dy + y < height; y++)
              for (x = MAX (0, - left - dx); x < real.width && left + dx + x < width; x++)
                both += MIN (test[(gsize) (real.y + y) * test_width + real.x + x],
                             mask[(gsize) (top + dy + y) * width + left + dx + x]);

            score = both / MAX (sum + weight - both, 1.0);

            if (try_space != 0.0)
              score -= 0.01;
            if (try_size != RINT (try_size))
              score -= 0.005;

            if (score > best)
              {
                best   = score;
                *size  = try_size;
                *space = try_space;
                *found = *GEGL_RECTANGLE (left + dx, top + dy,
                                          real.width, real.height);
              }
          }

      g_free (test);
    }

  g_debug ("%s: '%s' size %.1f space %.2f, %.2f", G_STRFUNC, string,
           *size, *space, best);

  return best;
}

/*  Reads the pixels along the line, writes the text again, and takes the old
 *  letters away. NULL if this does not look like letters.
 */
static GimpLayer *
make_text (GimpImage          *image,
           GimpContext        *context,
           Picture            *picture,
           const GimpTextLine *line,
           GList             **used)
{
  gboolean       turned  = fabs (line->angle) > 1.5;
  gdouble        c       = turned ? cos (gimp_deg_to_rad (line->angle)) : 1.0;
  gdouble        s       = turned ? sin (gimp_deg_to_rad (line->angle)) : 0.0;
  gint           width;
  gint           height;
  gfloat        *pixels;
  gfloat        *mask;
  gfloat         rgb[4]  = { 0.0f, 0.0f, 0.0f, 1.0f };
  GeglRectangle  rect;
  GeglRectangle  area;
  GeglRectangle  real;
  GeglRectangle  ink;
  Letters        letters;
  GimpFont      *font;
  GimpText      *text;
  GimpLayer     *layer;
  GeglColor     *color;
  guchar        *hole;
  gdouble        left, top;
  gdouble        size;
  gdouble        space;
  gdouble        score;
  gboolean       found;
  gdouble        middle_x, middle_y;
  gint           reach;
  gint           x, y, i;

  /*  a line that is hardly turned gets a box that is a little higher  */
  width  = MAX (4, (gint) ceil (line->width));
  height = MAX (4, (gint) ceil (line->height +
                                (turned ? 0.0 :
                                 line->width * fabs (sin (gimp_deg_to_rad (line->angle))))));
  left   = line->x - (width  * c - height * s) / 2.0;
  top    = line->y - (width  * s + height * c) / 2.0;

  if (! turned)
    {
      left = RINT (left);
      top  = RINT (top);
    }

  pixels = g_new (gfloat, (gsize) width * height * 4);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gdouble px = left + (x + 0.5) * c - (y + 0.5) * s - 0.5;
        gdouble py = top  + (x + 0.5) * s + (y + 0.5) * c - 0.5;
        gint    x0 = floor (px + 1e-6);
        gint    y0 = floor (py + 1e-6);
        gfloat  fx = MAX (0.0, px - x0);
        gfloat  fy = MAX (0.0, py - y0);
        gint    xa = CLAMP (x0,     0, picture->width  - 1);
        gint    xb = CLAMP (x0 + 1, 0, picture->width  - 1);
        gint    ya = CLAMP (y0,     0, picture->height - 1);
        gint    yb = CLAMP (y0 + 1, 0, picture->height - 1);

        for (i = 0; i < 4; i++)
          pixels[4 * ((gsize) y * width + x) + i] =
            ((at (picture, xa, ya)[i] * (1.0f - fx) +
              at (picture, xb, ya)[i] * fx) * (1.0f - fy) +
             (at (picture, xa, yb)[i] * (1.0f - fx) +
              at (picture, xb, yb)[i] * fx) * fy);
      }

  mask  = separate_letters (pixels, width, height, rgb);
  found = (crop_letters (mask, width, height, &rect) &&
           rect.height >= 5 && rect.width >= 3);
  score = found ? look_like_letters (image, line->text, mask, width, &rect, *used) : -1.0;

  /*  something else is there too, like a photo. Then it is one of its colors  */
  if (score < 0.45)
    {
      gdouble colors[N_COLORS][3];

      find_colors (pixels, (gsize) width * height, colors);

      for (i = 0; i < N_COLORS; i++)
        {
          gfloat        *other = separate_color (pixels, width, height, colors[i]);
          GeglRectangle  other_rect;
          gdouble        other_score = -1.0;

          if (crop_letters (other, width, height, &other_rect) &&
              other_rect.height >= 5 && other_rect.width >= 3)
            other_score = look_like_letters (image, line->text, other, width,
                                             &other_rect, *used);

          if (other_score > score)
            {
              score  = other_score;
              rect   = other_rect;
              rgb[0] = colors[i][0];
              rgb[1] = colors[i][1];
              rgb[2] = colors[i][2];
              g_free (mask);
              mask   = other;
              found  = TRUE;
            }
          else
            {
              g_free (other);
            }
        }
    }

  if (found)
    {
      gdouble exact[3];

      measure_color (pixels, width, height, mask, rgb);

      for (i = 0; i < 3; i++)
        exact[i] = rgb[i];
      refine_letters (pixels, width, height, exact, mask);
      found = crop_letters (mask, width, height, &rect);
    }

  g_free (pixels);

  if (! found)
    {
      g_free (mask);
      return NULL;
    }

  letters = resize_letters (mask, width, &rect,
                            CLAMP (MATCH_HEIGHT * rect.width / rect.height,
                                   4, MATCH_WIDTH),
                            MATCH_HEIGHT);
  font    = find_font (image, context, line->text, &letters,
                       (gdouble) rect.width / rect.height, used);
  g_free (letters.mask);

  score = fit_text (image, font, line->text, mask, width, height, &rect,
                    &size, &space, &real);

  /*  it would look different, so it stays as it is  */
  if (score < MIN_ALIKE)
    {
      g_free (mask);
      return NULL;
    }

  color = gegl_color_new (NULL);
  gegl_color_set_pixel (color, babl_format ("R'G'B'A float"), rgb);
  text = g_object_new (GIMP_TYPE_TEXT,
                       "text",           line->text,
                       "font",           font,
                       "font-size",      size,
                       "font-size-unit", gimp_unit_pixel (),
                       "letter-spacing", space,
                       "color",          color,
                       NULL);
  g_object_unref (color);

  layer = gimp_text_layer_new (image, text);
  g_object_unref (text);

  if (! layer || ! get_layer_letters (layer, &ink))
    {
      g_clear_object (&layer);
      g_free (mask);
      return NULL;
    }

  /*  the letters exactly where they were  */
  middle_x = left + (real.x + real.width / 2.0) * c - (real.y + real.height / 2.0) * s;
  middle_y = top  + (real.x + real.width / 2.0) * s + (real.y + real.height / 2.0) * c;

  gimp_item_set_offset (GIMP_ITEM (layer),
                        RINT (middle_x - ink.width  / 2.0) - ink.x,
                        RINT (middle_y - ink.height / 2.0) - ink.y);
  gimp_layer_set_composite_space (layer, GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR, FALSE);
  gimp_image_add_layer (image, layer, NULL, 0, TRUE);

  if (turned)
    {
      GimpMatrix3 matrix;

      gimp_matrix3_identity (&matrix);
      gimp_matrix3_translate (&matrix, -middle_x, -middle_y);
      gimp_matrix3_rotate (&matrix, gimp_deg_to_rad (line->angle));
      gimp_matrix3_translate (&matrix, middle_x, middle_y);
      gimp_item_transform (GIMP_ITEM (layer), context, &matrix,
                           GIMP_TRANSFORM_FORWARD, GIMP_INTERPOLATION_CUBIC,
                           GIMP_TRANSFORM_RESIZE_ADJUST, NULL);
    }

  /*  The old letters, with their soft edges and what JPEG has done around them.
   *  There is some space around the hole, to see what goes on there.
   */
  reach = MAX (3, (gint) RINT (rect.height * 0.06));

  {
    gdouble half_x = (fabs (width * c) + fabs (height * s)) / 2.0 + reach + 24;
    gdouble half_y = (fabs (width * s) + fabs (height * c)) / 2.0 + reach + 24;

    area.x      = floor (line->x - half_x);
    area.y      = floor (line->y - half_y);
    area.width  = ceil (2.0 * half_x) + 1;
    area.height = ceil (2.0 * half_y) + 1;
  }

  gegl_rectangle_intersect (&area, &area,
                            GEGL_RECTANGLE (0, 0, picture->width, picture->height));
  hole = g_new0 (guchar, (gsize) area.width * area.height);

  for (y = 0; y < area.height; y++)
    for (x = 0; x < area.width; x++)
      {
        gdouble px = area.x + x + 0.5 - left;
        gdouble py = area.y + y + 0.5 - top;
        gint    u  = floor (  px * c + py * s);
        gint    v  = floor (- px * s + py * c);

        if (u >= 0 && v >= 0 && u < width && v < height &&
            mask[(gsize) v * width + u] > 0.25f)
          hole[(gsize) y * area.width + x] = 1;
      }

  grow (hole, area.width, area.height, reach);
  fill_hole (picture, hole, &area);

  g_free (hole);
  g_free (mask);

  return layer;
}


/*  elements  */

static void
element_free (Element *element)
{
  g_free (element->mask);
  g_free (element);
}

static gint
compare_elements (gconstpointer a,
                  gconstpointer b)
{
  const Element *x = *(const Element **) a;
  const Element *y = *(const Element **) b;

  return x->area - y->area;
}

static gint
count_both (const Element *a,
            const Element *b,
            gint           n)
{
  gint both = 0;
  gint i;

  for (i = 0; i < n; i++)
    both += a->mask[i] && b->mask[i];

  return both;
}

/*  Without the holes in it: something in front was there, and is gone now  */
static void
close_holes (guchar *mask,
             gint    width,
             gint    height)
{
  gint *todo   = g_new (gint, (gsize) width * height);
  gint  n_todo = 0;
  gint  x, y, i;

#define VISIT(i) if (mask[i] == 0) { mask[i] = 2; todo[n_todo++] = (i); }

  for (x = 0; x < width; x++)
    {
      VISIT (x)
      VISIT ((gsize) (height - 1) * width + x)
    }
  for (y = 0; y < height; y++)
    {
      VISIT ((gsize) y * width)
      VISIT ((gsize) y * width + width - 1)
    }

  while (n_todo > 0)
    {
      i = todo[--n_todo];
      x = i % width;
      y = i / width;

      if (x > 0)          VISIT (i - 1)
      if (x < width - 1)  VISIT (i + 1)
      if (y > 0)          VISIT (i - width)
      if (y < height - 1) VISIT (i + width)
    }

#undef VISIT

  for (i = 0; i < width * height; i++)
    mask[i] = mask[i] != 2;

  g_free (todo);
}

/*  Points everywhere, and asks what is there. What several points agree about is
 *  a thing. From small to large.
 */
static GPtrArray *
find_elements (GeglBuffer   *reduced,
               const gdouble *texts,
               gint           n_texts,
               GimpProgress *progress,
               gdouble       from,
               gdouble       to)
{
  GPtrArray *elements = g_ptr_array_new_with_free_func ((GDestroyNotify) element_free);
  gint       width    = gegl_buffer_get_width  (reduced);
  gint       height   = gegl_buffer_get_height (reduced);
  gint       n        = width * height;
  gint       columns  = MAX (3, GRID * width  / MAX (width, height));
  gint       rows     = MAX (3, GRID * height / MAX (width, height));
  GArray    *faces;
  gint       n_people;
  gint       i, j, k;

  if (gimp_face_finder_is_available ())
    faces = gimp_face_finder_find (reduced);
  else
    faces = g_array_new (FALSE, FALSE, sizeof (GimpFace));
  n_people = faces->len;

  /*  also behind each text: it may be a button  */
  for (i = 0; i < n_people + n_texts + columns * rows; i++)
    {
      gboolean    person    = i < n_people;
      gint        text      = i - n_people;
      gint        place     = text - n_texts;
      gdouble     points[2 * MAX_POINTS] = { 0.0, };
      gint        n_points  = 1;
      GeglBuffer *found;
      Element    *element;
      gfloat     *mask;
      gint        edge = 0;
      gint        x, y;

      if (person)
        {
          /*  the face, the chest and the shoulders, if they are in the picture.
           *  In distances of the eyes: to the right, and down.
           */
          const gdouble body[MAX_POINTS][2] = { { 0.0, 0.8 }, { 0.0, 5.5 },
                                                { -2.8, 5.0 }, { 2.8, 5.0 },
                                                { 0.0, 2.9 } };
          GimpFaceFrame frame;

          gimp_face_get_frame (&g_array_index (faces, GimpFace, i), &frame);
          n_points = 0;

          for (j = 0; j < MAX_POINTS; j++)
            {
              x = frame.x + body[j][0] * frame.right[0] + body[j][1] * frame.down[0];
              y = frame.y + body[j][0] * frame.right[1] + body[j][1] * frame.down[1];

              if (x >= 0 && x < width && y >= 0 && y < height * 0.95)
                {
                  points[2 * n_points]     = x;
                  points[2 * n_points + 1] = y;
                  n_points++;
                }
            }
        }
      else if (place < 0)
        {
          points[0] = texts[2 * text]     * width;
          points[1] = texts[2 * text + 1] * height;
        }
      else
        {
          points[0] = (place % columns + 0.5) * width  / columns;
          points[1] = (place / columns + 0.5) * height / rows;
        }

      if (progress)
        gimp_progress_set_value (progress,
                                 from + (to - from) * i /
                                 (n_people + n_texts + columns * rows));

      found = gimp_object_finder_find (reduced, reduced, NULL, points, n_points,
                                       person ? GIMP_OBJECT_LARGEST : GIMP_OBJECT_WHOLE,
                                       FALSE);
      if (! found)
        continue;

      mask = g_new (gfloat, n);
      gegl_buffer_get (found, GEGL_RECTANGLE (0, 0, width, height), 1.0,
                       babl_format ("Y float"), mask,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      g_object_unref (found);

      element = g_new0 (Element, 1);
      element->mask     = g_new (guchar, n);
      element->votes    = person ? PERSON_VOTES : 1;
      element->n_points = n_points;
      element->extent   = person ? GIMP_OBJECT_LARGEST : GIMP_OBJECT_WHOLE;

      for (j = 0; j < n_points; j++)
        {
          element->points[2 * j]     = points[2 * j]     / width;
          element->points[2 * j + 1] = points[2 * j + 1] / height;
        }

      for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
          {
            gint index = y * width + x;

            element->mask[index] = mask[index] > 0.5f;
          }

      if (person)
        close_holes (element->mask, width, height);

      for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
          {
            gint index = y * width + x;

            element->area += element->mask[index];

            if (x == 0 || y == 0 || x == width - 1 || y == height - 1)
              edge += element->mask[index];
          }

      g_free (mask);

      /*  Too small to be meant, or it goes on outside of the picture. A person
       *  may stand at the edge.
       */
      if (element->area < n * 0.004 ||
          element->area > n * (person ? 0.8 : 0.55) ||
          edge > (person ? 0.45 : 0.05) * 2 * (width + height))
        {
          element_free (element);
          continue;
        }

      for (j = 0; j < elements->len; j++)
        {
          Element *other = g_ptr_array_index (elements, j);
          gint     both  = count_both (element, other, n);

          if (both > 0.75 * (element->area + other->area - both))
            {
              other->votes++;
              break;
            }
        }

      if (j < elements->len)
        element_free (element);
      else
        g_ptr_array_add (elements, element);
    }

  g_array_unref (faces);

  g_ptr_array_sort (elements, compare_elements);

  /*  A part of a thing stays with it, unless it is an element of its own. What
   *  covers a part of another thing is not clear enough.
   */
  for (i = 0; i < (gint) elements->len; i++)
    {
      Element  *element = g_ptr_array_index (elements, i);
      gboolean  drop    = (element->votes < 2 && element->area > n * 0.03);

      /*  nobody wants to move the face or the coat of a person  */
      for (j = 0; j < elements->len && ! drop; j++)
        {
          Element *person = g_ptr_array_index (elements, j);

          if (element->votes < PERSON_VOTES && person->votes >= PERSON_VOTES &&
              count_both (element, person, n) > 0.3 * element->area)
            drop = TRUE;
        }

      for (j = i + 1; j < elements->len && ! drop; j++)
        {
          Element *larger = g_ptr_array_index (elements, j);
          gint     both   = count_both (element, larger, n);

          if (element->votes >= PERSON_VOTES)
            break;

          if (both > 0.85 * element->area)
            drop = (element->votes < 2 || element->area < 0.06 * larger->area ||
                    element->area > 0.85 * larger->area);
          else if (both > 0.15 * element->area)
            drop = element->votes <= larger->votes;
        }

      if (drop)
        g_ptr_array_remove_index (elements, i--);
    }

  while (elements->len > MAX_ELEMENTS)
    {
      gint least = 0;

      for (k = 1; k < elements->len; k++)
        if (((Element *) g_ptr_array_index (elements, k))->votes <
            ((Element *) g_ptr_array_index (elements, least))->votes)
          least = k;

      g_ptr_array_remove_index (elements, least);
    }

  return elements;
}

/*  Cuts the element out of the picture, and fills its place. The edge of what
 *  the network has found is not exact to the pixel. But when it is known what is
 *  behind it, each pixel of the edge tells how much of it belongs to it.
 */
static GimpLayer *
cut_element (GimpImage     *image,
             Picture       *picture,
             const Element *element,
             GeglBuffer    *reduced,
             const gchar   *name)
{
  GeglRectangle  extent = { 0, 0, picture->width, picture->height };
  GeglRectangle  area;
  GeglBuffer    *colors;
  GeglBuffer    *found;
  GimpLayer     *layer;
  gdouble        points[2 * MAX_POINTS];
  gfloat        *mask;
  guchar        *inside;
  guchar        *hole;
  guchar        *core;
  gfloat        *old;
  gfloat        *cut;
  gfloat        *near;
  gboolean       smooth;
  gsize          n;
  gint           band;
  gint           x1 = picture->width, y1 = picture->height, x2 = -1, y2 = -1;
  gint           x, y, c, pass;
  gsize          i;

  for (c = 0; c < element->n_points; c++)
    {
      points[2 * c]     = element->points[2 * c]     * picture->width;
      points[2 * c + 1] = element->points[2 * c + 1] * picture->height;
    }

  colors = picture_to_buffer (picture);
  found  = gimp_object_finder_find (colors, reduced, NULL,
                                    points, element->n_points,
                                    element->extent, TRUE);
  g_object_unref (colors);

  if (! found)
    return NULL;

  n    = (gsize) picture->width * picture->height;
  mask = g_new (gfloat, n);
  gegl_buffer_get (found, &extent, 1.0, babl_format ("Y float"), mask,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  g_object_unref (found);

  for (y = 0; y < picture->height; y++)
    for (x = 0; x < picture->width; x++)
      if (mask[(gsize) y * picture->width + x] > 0.5f)
        {
          x1 = MIN (x1, x);
          x2 = MAX (x2, x);
          y1 = MIN (y1, y);
          y2 = MAX (y2, y);
        }

  band = CLAMP (MAX (picture->width, picture->height) / 320, 3, 12);

  if (x2 < x1 || (gsize) (x2 - x1 + 1) * (y2 - y1 + 1) < 64)
    {
      g_free (mask);
      return NULL;
    }

  /*  a quarter more on each side, to see what goes on behind it  */
  {
    gint more = band + 16 + MAX (x2 - x1, y2 - y1) / 4;

    area.x      = x1 - more;
    area.y      = y1 - more;
    area.width  = x2 - x1 + 1 + 2 * more;
    area.height = y2 - y1 + 1 + 2 * more;
    gegl_rectangle_intersect (&area, &area, &extent);
  }

  n      = (gsize) area.width * area.height;
  inside = g_new (guchar, n);

  for (y = 0; y < area.height; y++)
    for (x = 0; x < area.width; x++)
      inside[(gsize) y * area.width + x] =
        mask[(gsize) (area.y + y) * picture->width + area.x + x] > 0.5f;
  g_free (mask);

  close_holes (inside, area.width, area.height);

  hole = g_memdup2 (inside, n);
  grow (hole, area.width, area.height, band);

  /*  what surely belongs to it: smaller by the same  */
  core = g_new (guchar, n);
  for (i = 0; i < n; i++)
    core[i] = ! inside[i];
  grow (core, area.width, area.height, band);
  for (i = 0; i < n; i++)
    core[i] = ! core[i];

  old = g_new (gfloat, n * 4);
  for (y = 0; y < area.height; y++)
    memcpy (old + (gsize) 4 * y * area.width, at (picture, area.x, area.y + y),
            4 * area.width * sizeof (gfloat));

  smooth = fill_hole (picture, hole, &area);

  /*  Between other things only what touches the edge can belong to it, the rest
   *  is as it was.
   */
  if (! smooth)
    {
      guchar *edge = g_memdup2 (inside, n);

      grow (edge, area.width, area.height, 2);

      for (y = 0; y < area.height; y++)
        for (x = 0; x < area.width; x++)
          {
            i = (gsize) y * area.width + x;

            if (hole[i] && ! edge[i])
              {
                memcpy (at (picture, area.x + x, area.y + y), old + 4 * i,
                        4 * sizeof (gfloat));
                hole[i] = 0;
              }
          }

      g_free (edge);
    }

  /*  its colors, carried over the edge from the inside  */
  near = g_memdup2 (old, n * 4 * sizeof (gfloat));
  {
    guchar *known = g_memdup2 (core, n);
    guchar *next  = g_new (guchar, n);

    for (pass = 0; pass < 2 * band + 1; pass++)
      {
        memcpy (next, known, n);

        for (y = 0; y < area.height; y++)
          for (x = 0; x < area.width; x++)
            {
              gfloat sum[3] = { 0.0f, };
              gint   count  = 0;
              gint   dx, dy;

              i = (gsize) y * area.width + x;
              if (known[i] || ! hole[i])
                continue;

              for (dy = -1; dy <= 1; dy++)
                for (dx = -1; dx <= 1; dx++)
                  if (x + dx >= 0 && y + dy >= 0 &&
                      x + dx < area.width && y + dy < area.height &&
                      known[i + (gssize) dy * area.width + dx])
                    {
                      const gfloat *p = near + 4 * (i + (gssize) dy * area.width + dx);

                      for (c = 0; c < 3; c++)
                        sum[c] += p[c];
                      count++;
                    }

              if (count)
                {
                  for (c = 0; c < 3; c++)
                    near[4 * i + c] = sum[c] / count;
                  next[i] = 1;
                }
            }

        memcpy (known, next, n);
      }

    g_free (known);
    g_free (next);
  }

  cut = g_new0 (gfloat, n * 4);

  for (y = 0; y < area.height; y++)
    for (x = 0; x < area.width; x++)
      {
        const gfloat *behind = at (picture, area.x + x, area.y + y);
        const gfloat *front;
        const gfloat *now;
        gfloat        alpha;
        gfloat        between = 0.0f;
        gfloat        far     = 0.0f;

        i     = (gsize) y * area.width + x;
        front = near + 4 * i;
        now   = old  + 4 * i;

        if (! hole[i])
          continue;

        if (core[i])
          {
            memcpy (cut + 4 * i, now, 4 * sizeof (gfloat));
            continue;
          }

        for (c = 0; c < 3; c++)
          {
            between += (now[c]   - behind[c]) * (front[c] - behind[c]);
            far     += (front[c] - behind[c]) * (front[c] - behind[c]);
          }

        /*  it has nearly the same color as what is behind it  */
        if (far < 0.006f)
          alpha = inside[i];
        else
          alpha = CLAMP (between / far, 0.0f, 1.0f);

        /*  no color could be strong enough with less than this  */
        for (c = 0; c < 3; c++)
          {
            gfloat change = now[c] - behind[c];
            gfloat room   = change > 0.0f ? 1.0f - behind[c] : behind[c];

            if (fabsf (change) > 0.006f)
              alpha = MAX (alpha, MIN (1.0f, fabsf (change) / MAX (room, 1e-4f)));
          }

        if (alpha < 0.01f)
          continue;

        /*  the color which gives exactly the old one again  */
        for (c = 0; c < 3; c++)
          cut[4 * i + c] = CLAMP ((now[c] - (1.0f - alpha) * behind[c]) / alpha,
                                  0.0f, 1.0f);
        cut[4 * i + 3] = alpha * now[3];
      }

  layer = gimp_layer_new (image, area.width, area.height,
                          gimp_image_get_layer_format (image, TRUE),
                          name, GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));
  /*  the soft edges are mixed like this in most pictures, and here above  */
  gimp_layer_set_composite_space (layer, GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR, FALSE);
  gimp_item_set_offset (GIMP_ITEM (layer), area.x, area.y);
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, area.width, area.height), 0,
                   babl_format ("R'G'B'A float"), cut, GEGL_AUTO_ROWSTRIDE);

  g_free (cut);
  g_free (near);
  g_free (old);
  g_free (core);
  g_free (hole);
  g_free (inside);

  return layer;
}


/*  public functions  */

gboolean
gimp_image_make_editable (GimpImage          *image,
                          GimpContext        *context,
                          const gchar        *fill_model,
                          GimpProgress       *progress,
                          GimpEditableResult *result)
{
  Picture     picture = { NULL, };
  GPtrArray  *lines;
  GPtrArray  *elements = NULL;
  GList      *hidden;
  GList      *list;
  GList      *used = NULL;
  GeglBuffer *flat;
  gdouble    *texts;
  gsize       n;
  gint        i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), FALSE);
  g_return_val_if_fail (result != NULL, FALSE);

  memset (result, 0, sizeof (GimpEditableResult));

  picture.width  = gimp_image_get_width  (image);
  picture.height = gimp_image_get_height (image);

  n              = (gsize) picture.width * picture.height;
  picture.pixels = g_try_new (gfloat, n * 4);

  if (! picture.pixels)
    return FALSE;

  if (fill_model && gimp_photo_filler_is_supported ())
    picture.fill_model = fill_model;

  gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (image)));
  flat = gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (image)));
  gegl_buffer_get (flat, GEGL_RECTANGLE (0, 0, picture.width, picture.height),
                   1.0, babl_format ("R'G'B'A float"), picture.pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  /*  look first, nothing changes if there is nothing to find  */
  flat  = picture_to_buffer (&picture);
  lines = gimp_text_finder_find (flat);
  gimp_data_factory_data_wait (image->gimp->font_factory);
  g_object_unref (flat);

  if (progress)
    gimp_progress_set_value (progress, 0.1);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Make Editable"));

  gimp_image_make_rgb (image);

  hidden = g_list_copy (gimp_image_get_layer_iter (image));

  texts  = g_new (gdouble, 2 * lines->len + 1);

  for (i = 0; i < lines->len; i++)
    {
      const GimpTextLine *line = g_ptr_array_index (lines, i);

      if (progress)
        gimp_progress_set_value (progress, 0.1 + 0.4 * i / lines->len);

      if (line->confidence >= (line->text[1] ? MIN_CONFIDENCE : 0.85) &&
          make_text (image, context, &picture, line, &used))
        {
          texts[2 * result->n_texts]     = line->x / picture.width;
          texts[2 * result->n_texts + 1] = line->y / picture.height;
          result->n_texts++;
        }
    }

  g_ptr_array_unref (lines);
  g_list_free (used);

  if (gimp_object_finder_is_available ())
    {
      GeglBuffer *reduced;

      flat     = picture_to_buffer (&picture);
      reduced  = gimp_object_finder_reduce (flat);
      elements = find_elements (reduced, texts, result->n_texts,
                                progress, 0.5, 0.8);
      g_object_unref (flat);

      for (i = 0; i < elements->len; i++)
        {
          GimpLayer *layer;
          gchar     *name;

          if (progress)
            gimp_progress_set_value (progress, 0.8 + 0.2 * i / elements->len);

          /* TRANSLATORS: a thing in a picture, which is on its own layer now  */
          name  = g_strdup_printf (_("Element %d"), result->n_elements + 1);
          layer = cut_element (image, &picture, g_ptr_array_index (elements, i),
                               reduced, name);
          g_free (name);

          if (layer)
            {
              gimp_image_add_layer (image, layer, NULL,
                                    result->n_texts + result->n_elements, TRUE);
              result->n_elements++;
            }
        }

      g_object_unref (reduced);
      g_ptr_array_unref (elements);
    }

  if (result->n_texts + result->n_elements > 0)
    {
      result->background =
        gimp_layer_new (image, picture.width, picture.height,
                        gimp_image_get_layer_format (image, TRUE),
                        _("Background"), GIMP_OPACITY_OPAQUE,
                        gimp_image_get_default_new_layer_mode (image));
      gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (result->background)),
                       GEGL_RECTANGLE (0, 0, picture.width, picture.height), 0,
                       babl_format ("R'G'B'A float"), picture.pixels,
                       GEGL_AUTO_ROWSTRIDE);
      gimp_image_add_layer (image, result->background, NULL,
                            result->n_texts + result->n_elements, TRUE);

      /*  so that only what is on it gets moved  */
      gimp_item_set_lock_position (GIMP_ITEM (result->background), TRUE, FALSE);

      for (list = hidden; list; list = g_list_next (list))
        gimp_item_set_visible (list->data, FALSE, TRUE);
    }

  gimp_image_undo_group_end (image);

  g_list_free (hidden);
  g_free (texts);
  g_free (picture.pixels);

  return result->background != NULL;
}
