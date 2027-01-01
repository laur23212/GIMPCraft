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

/* gimpimage-editable.c — Takes a flat picture apart into texts and elements.
 *
 * exports: gimp_image_make_editable(), gimp_editable_look_async(),
 *          gimp_editable_apply(), gimp_editable_free()
 * used_by: app/dialogs/take-apart.c
 * related: app/text/gimpfontmatch.c — which font it is
 *          app/core/gimppaper.c — what is behind everything, if it is plain
 * rules:   everything that takes long is in look(), which runs in a thread and
 *          only has the pixels. The image is only touched by apply()
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | in a thread
 *
 * The texts are read, written again with the font that is most like it, and taken
 * out. Then there are two kinds of pictures. Most posters are drawn on something
 * plain: whatever is different from that is an element, which is exact to the pixel
 * and leaves nothing behind. In a photo, a neural network is asked what is at many
 * places. Another one draws what was behind.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-gegl-loops.h"

#include "text/gimpfont.h"
#include "text/gimpfontmatch.h"
#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "gimp.h"
#include "gimp-parallel.h"
#include "gimpasync.h"
#include "gimpcancelable.h"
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
#include "gimppaper.h"
#include "gimpphotofiller.h"
#include "gimppickable.h"
#include "gimpprojection.h"
#include "gimptextfinder.h"
#include "gimpwaitable.h"

#include "gimp-intl.h"


#define MIN_CONFIDENCE  0.6     /*  of a text, others stay pixels          */
#define MIN_ALIKE       0.6     /*  of a written text and the picture      */
#define MIN_ALIKE_ANY   0.2     /*  if another font is fine as well        */
#define MIN_ALIKE_LARGE 0.45    /*  for a thing that may be a large letter */
#define MAX_CROOKED     3.0     /*  degrees, in something that was scanned */
#define N_COLORS        6
#define MAX_ELEMENTS    30
#define MAX_POINTS      5       /*  for the outline of an element          */
#define GRID            14      /*  points along the longer side           */
#define MIN_SCORE       0.72f   /*  how certain the network is             */
#define MIN_STABLE      0.86f   /*  how clear the outline is               */
#define MAX_CLOSE       4       /*  so many small things are seen closer   */
#define FILL_SIZE       420     /*  pixels, larger gaps are guessed rougher */
#define UNEVENNESS      0.06f
#define ROUGHNESS       0.027f  /*  more than this is no smooth surface    */
#define MASK_SIZE       GIMP_OBJECT_FINDER_MASK_SIZE
#define MASK_PIXELS     (MASK_SIZE * MASK_SIZE)


/*  R'G'B'A float, of the whole picture  */
typedef struct
{
  gfloat      *pixels;
  gint         width;
  gint         height;
} Picture;

typedef struct
{
  gchar    *text;
  GimpFont *font;
  gfloat    rgb[4];
  gdouble   size;
  gdouble   space;
  gdouble   angle;           /*  degrees                                  */
  gdouble   x, y;            /*  the middle of its letters                */
  gint      width, height;   /*  of its letters, if they were not turned  */

  /*  only while it is looking: where the old letters are  */
  GeglRectangle  area;
  guchar        *hole;
} Text;

typedef struct
{
  GeglRectangle  area;
  guchar        *inside;     /*  what surely belongs to it, in the area    */
  guchar        *hole;       /*  everything it changes: soft edges, shadow */
  gint           band;       /*  how wide the edge may be                  */
  gint           size;       /*  pixels inside                             */
  gint           level;      /*  after which others it is cut out          */
  gboolean       scenery;    /*  it stays, but there may be things in it   */
  gfloat        *old;
  GeglBuffer    *pixels;     /*  the result                                */
  gchar         *name;       /*  what is written there, or NULL            */
} Element;

/*  what the network sees at a place, in its own small picture  */
typedef struct
{
  gfloat  *mask;             /*  positive inside                       */
  gint     area;
  gfloat   rating;
  gint     votes;
  gdouble  points[2 * MAX_POINTS];   /*  from 0 to 1  */
  gint     n_points;
  gboolean person;
} Guess;

struct _GimpEditable
{
  gint             width;
  gint             height;
  GPtrArray       *texts;
  GPtrArray       *elements;
  GeglBuffer      *background;

  /*  only while it is looking  */
  gboolean         any_font;  /*  it becomes a template, words are the point */
  Picture          picture;
  GimpFontMatcher *matcher;
  gchar           *fill_model;
  gint            *percent;
  GimpAsync       *async;
  GArray          *unread;    /*  Line: texts in a font that is not here     */
  guchar          *invented;  /*  what the network has drawn                 */
};

typedef struct
{
  GeglRectangle  area;
  gchar         *text;
  gint           group;
} Line;


/*  private functions  */

static inline gboolean
canceled (GimpEditable *editable)
{
  return editable->async && gimp_async_is_canceled (editable->async);
}

static void
set_percent (GimpEditable *editable,
             gdouble       percent)
{
  if (editable->percent)
    g_atomic_int_set (editable->percent, (gint) percent);
}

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

/*  How much of the picture is behind each hole is guessed by the neural network,
 *  or from the texture without it. All holes at once: that takes as long as one.
 */
static void
draw_holes (GimpEditable *editable,
            const guchar *holes)
{
  Picture       *picture = &editable->picture;
  GeglRectangle  whole   = { 0, 0, picture->width, picture->height };
  gsize          n       = (gsize) picture->width * picture->height;
  gboolean       done    = FALSE;
  gsize          i;
  gint           c;

  if (! memchr (holes, 1, n))
    return;

  if (! editable->invented)
    editable->invented = g_new0 (guchar, n);
  for (i = 0; i < n; i++)
    editable->invented[i] |= holes[i];

  if (editable->fill_model)
    {
      GeglBuffer    *photo = picture_to_buffer (picture);
      GeglBuffer    *mask  = gegl_buffer_new (&whole, babl_format ("Y u8"));
      guchar        *bytes = g_new (guchar, n);
      GimpPhotoFill *fill;

      for (i = 0; i < n; i++)
        bytes[i] = holes[i] ? 255 : 0;
      gegl_buffer_set (mask, NULL, 0, babl_format ("Y u8"), bytes,
                       GEGL_AUTO_ROWSTRIDE);
      g_free (bytes);

      fill = gimp_photo_filler_fill (photo, mask, editable->fill_model,
                                     editable->async);
      g_object_unref (photo);
      g_object_unref (mask);

      if (fill && fill->status == GIMP_PHOTO_FILL_DONE)
        {
          gfloat *row = g_new (gfloat, (gsize) picture->width * 4);
          gint    x, y;

          for (y = 0; y < picture->height; y++)
            {
              gegl_buffer_get (fill->pixels,
                               GEGL_RECTANGLE (0, y, picture->width, 1), 1.0,
                               babl_format ("R'G'B'A float"), row,
                               GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

              for (x = 0; x < picture->width; x++)
                {
                  const gfloat *p = row + 4 * x;
                  gfloat       *d = at (picture, x, y);

                  if (holes[(gsize) y * picture->width + x])
                    for (c = 0; c < 3; c++)
                      d[c] = CLAMP (p[c] * p[3] + d[c] * (1.0f - p[3]), 0.0f, 1.0f);
                }
            }

          g_free (row);
          done = TRUE;
        }

      gimp_photo_fill_free (fill);
    }

  if (! done && ! canceled (editable))
    {
      /*  smaller, that is enough for a guess  */
      gint    factor = MAX (1, (MAX (picture->width, picture->height) +
                                FILL_SIZE - 1) / FILL_SIZE);
      gint    w      = (picture->width  + factor - 1) / factor;
      gint    h      = (picture->height + factor - 1) / factor;
      gfloat *small  = g_new0 (gfloat, (gsize) w * h * 4);
      gfloat *weight = g_new0 (gfloat, (gsize) w * h);
      guchar *gap    = g_new0 (guchar, (gsize) w * h);
      gint    x, y;

      for (y = 0; y < picture->height; y++)
        for (x = 0; x < picture->width; x++)
          {
            gsize to = (gsize) (y / factor) * w + x / factor;

            if (holes[(gsize) y * picture->width + x])
              {
                gap[to] = 1;
                continue;
              }

            for (c = 0; c < 4; c++)
              small[4 * to + c] += at (picture, x, y)[c];
            weight[to] += 1.0f;
          }

      for (i = 0; i < (gsize) w * h; i++)
        for (c = 0; c < 4; c++)
          small[4 * i + c] /= MAX (weight[i], 1.0f);

      if (memchr (gap, 0, (gsize) w * h))
        gimp_inpaint_fill (small, gap, w, h, 3, 1);

      for (y = 0; y < picture->height; y++)
        for (x = 0; x < picture->width; x++)
          {
            gfloat  sx = CLAMP ((x + 0.5f) / factor - 0.5f, 0.0f, w - 1.0f);
            gfloat  sy = CLAMP ((y + 0.5f) / factor - 0.5f, 0.0f, h - 1.0f);
            gint    x0 = sx;
            gint    y0 = sy;
            gint    x1 = MIN (x0 + 1, w - 1);
            gint    y1 = MIN (y0 + 1, h - 1);
            gfloat *d  = at (picture, x, y);

            if (! holes[(gsize) y * picture->width + x])
              continue;

            sx -= x0;
            sy -= y0;

            for (c = 0; c < 3; c++)
              d[c] = CLAMP ((small[4 * ((gsize) y0 * w + x0) + c] * (1.0f - sx) +
                             small[4 * ((gsize) y0 * w + x1) + c] * sx) * (1.0f - sy) +
                            (small[4 * ((gsize) y1 * w + x0) + c] * (1.0f - sx) +
                             small[4 * ((gsize) y1 * w + x1) + c] * sx) * sy,
                            0.0f, 1.0f);
          }

      g_free (small);
      g_free (weight);
      g_free (gap);
    }
}

/*  Something may touch the hole at one side, and it is plain everywhere else. Adds
 *  what is not plain to @other, and returns whether that is possible.
 */
static gboolean
is_mostly_plain (const Picture       *picture,
                 const guchar        *hole,
                 const GeglRectangle *rect,
                 guchar              *other)
{
  gsize     n      = (gsize) rect->width * rect->height;
  guchar   *inner  = g_memdup2 (hole, n);
  guchar   *ring   = g_memdup2 (hole, n);
  gfloat   *values = g_new (gfloat, n);
  gfloat    middle[3];
  gint      count  = 0;
  gint      good   = 0;
  gboolean  plain  = FALSE;
  gint      x, y, c;
  gsize     i;

  grow (inner, rect->width, rect->height, 2);
  grow (ring,  rect->width, rect->height, 14);

  for (c = 0; c < 3; c++)
    {
      count = 0;

      for (i = 0; i < n; i++)
        if (ring[i] && ! inner[i])
          values[count++] = at (picture, rect->x + i % rect->width,
                                rect->y + i / rect->width)[c];

      if (count < 50)
        break;

      qsort (values, count, sizeof (gfloat), compare_floats);
      middle[c] = values[count / 2];
    }

  if (count >= 50)
    {
      for (y = 0; y < rect->height; y++)
        for (x = 0; x < rect->width; x++)
          {
            const gfloat *p = at (picture, rect->x + x, rect->y + y);
            gboolean      same;

            i    = (gsize) y * rect->width + x;
            same = (fabsf (p[0] - middle[0]) < 0.09f &&
                    fabsf (p[1] - middle[1]) < 0.09f &&
                    fabsf (p[2] - middle[2]) < 0.09f);

            if (ring[i] && ! inner[i])
              good += same;

            other[i] = hole[i] || (inner[i] && ! hole[i]) || ! same;
          }

      plain = good > 0.72 * count;
    }

  if (plain)
    grow (other, rect->width, rect->height, 2);

  g_free (inner);
  g_free (ring);
  g_free (values);

  return plain && memchr (other, 0, n);
}

/*  Where it is plain around the hole it is filled now, and FALSE is returned.
 *  Otherwise the hole is added to @later.
 */
static gboolean
fill_or_wait (Picture             *picture,
              const guchar        *hole,
              const GeglRectangle *rect,
              guchar              *later)
{
  gsize   n = (gsize) rect->width * rect->height;
  guchar *unknown;
  gfloat *pixels;
  gint    x, y;

  if (! memchr (hole, 1, n))
    return FALSE;

  unknown = g_memdup2 (hole, n);

  if (! is_smooth (picture, hole, rect) &&
      ! is_mostly_plain (picture, hole, rect, unknown))
    {
      g_free (unknown);

      for (y = 0; y < rect->height; y++)
        for (x = 0; x < rect->width; x++)
          if (hole[(gsize) y * rect->width + x])
            later[(gsize) (rect->y + y) * picture->width + rect->x + x] = 1;

      return TRUE;
    }

  pixels = g_new (gfloat, n * 4);

  for (y = 0; y < rect->height; y++)
    memcpy (pixels + (gsize) 4 * y * rect->width,
            at (picture, rect->x, rect->y + y),
            4 * rect->width * sizeof (gfloat));

  gimp_inpaint_membrane (pixels, unknown, rect->width, rect->height);
  g_free (unknown);

  for (y = 0; y < rect->height; y++)
    for (x = 0; x < rect->width; x++)
      if (hole[(gsize) y * rect->width + x])
        memcpy (at (picture, rect->x + x, rect->y + y),
                pixels + 4 * ((gsize) y * rect->width + x), 3 * sizeof (gfloat));

  g_free (pixels);

  return FALSE;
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

/*  The tails of the line above reach into the box, and the tops of the one below.
 *  They come in from the edge, and do not go far.
 */
static void
drop_neighbors (gfloat *mask,
                gint    width,
                gint    height)
{
  gsize   n    = (gsize) width * height;
  guchar *seen = g_new0 (guchar, n);
  gint   *todo = g_new (gint, n);
  gint    start;

  for (start = 0; start < 2 * width; start++)
    {
      gint first = 0;
      gint last  = 0;
      gint x1    = width;
      gint x2    = 0;
      gint y1    = height;
      gint y2    = 0;
      gint k     = start < width ? start : (height - 1) * width + start - width;

      if (seen[k] || mask[k] < 0.3f)
        continue;

      todo[last++] = k;
      seen[k]      = 1;

      while (first < last)
        {
          gint x, y;

          k = todo[first++];
          x = k % width;
          y = k / width;

          x1 = MIN (x1, x);
          x2 = MAX (x2, x);
          y1 = MIN (y1, y);
          y2 = MAX (y2, y);

#define VISIT(j) if (! seen[j] && mask[j] >= 0.3f) { seen[j] = 1; todo[last++] = (j); }
          if (x > 0)          VISIT (k - 1)
          if (x < width - 1)  VISIT (k + 1)
          if (y > 0)          VISIT (k - width)
          if (y < height - 1) VISIT (k + width)
#undef VISIT
        }

      if (y2 - y1 + 1 < 0.45 * height && x2 - x1 + 1 < 0.5 * width)
        while (last > 0)
          mask[todo[--last]] = 0.0f;
    }

  g_free (todo);
  g_free (seen);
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

/*  How well the written letters cover those of the picture, at the best place
 *  near @left, @top, which gets it
 */
static gdouble
cover (const gfloat *test,
       gint          test_width,
       gint          test_height,
       const gfloat *mask,
       gint          width,
       gint          height,
       gdouble       sum,
       gint          reach,
       gint         *left,
       gint         *top)
{
  gdouble weight = 0.0;
  gdouble best   = -1.0;
  gint    best_x = *left;
  gint    best_y = *top;
  gint    step   = MAX (1, test_height / 60);
  gint    x, y, dx, dy;

  for (y = 0; y < test_height; y++)
    for (x = 0; x < test_width; x++)
      weight += test[(gsize) y * test_width + x];

  for (dy = -reach; dy <= reach; dy++)
    for (dx = -reach; dx <= reach; dx++)
      {
        gint    x0   = *left + dx;
        gint    y0   = *top  + dy;
        gdouble both = 0.0;
        gdouble score;

        for (y = MAX (0, - y0); y < test_height && y0 + y < height; y += step)
          for (x = MAX (0, - x0); x < test_width && x0 + x < width; x++)
            both += MIN (test[(gsize) y * test_width + x],
                         mask[(gsize) (y0 + y) * width + x0 + x]);

        both *= step;
        score = both / MAX (sum + weight - both, 1.0);

        if (score > best)
          {
            best   = score;
            best_x = x0;
            best_y = y0;
          }
      }

  *left = best_x;
  *top  = best_y;

  return best;
}

/*  Finds the size, the space between the letters, and the place, for which the
 *  written text covers the letters of the picture best. @found gets where its
 *  letters are then.
 */
static gdouble
fit_text (GimpFontMatcher     *matcher,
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
  gfloat  *test;
  gdouble  by_height = rect->height;
  gdouble  by_width  = rect->height;
  gdouble  sizes[6];
  gdouble  best      = -1.0;
  gdouble  sum       = 0.0;
  gint     n_letters = g_utf8_strlen (string, -1);
  gint     w, h;
  gint     pass, i;

  for (pass = 0; pass < 3; pass++)
    {
      test = gimp_font_matcher_write (matcher, font, string, by_height, 0.0, &w, &h);
      if (test)
        by_height = CLAMP (by_height * rect->height / h, 1.0, 8000.0);
      g_free (test);

      test = gimp_font_matcher_write (matcher, font, string, by_width, 0.0, &w, &h);
      if (test)
        by_width = CLAMP (by_width * rect->width / w, 1.0, 8000.0);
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
      gdouble score;
      gint    left, top;

      if (fabs (try_size / by_height - 1.0) > MAX (0.06, 2.0 / rect->height))
        continue;

      test = gimp_font_matcher_write (matcher, font, string, try_size, 0.0, &w, &h);

      if (test && i % 2 && n_letters > 1)
        {
          /*  a little more or less space makes it as wide  */
          try_space = (gdouble) (rect->width - w) / (n_letters - 1);
          g_free (test);

          if (abs (rect->width - w) < 2 || fabs (try_space) > 0.4 * try_size)
            continue;

          test = gimp_font_matcher_write (matcher, font, string, try_size,
                                          try_space, &w, &h);
        }

      if (! test)
        continue;

      left  = rect->x + (rect->width  - w) / 2;
      top   = rect->y + (rect->height - h) / 2;
      score = cover (test, w, h, mask, width, height, sum, 2, &left, &top);
      g_free (test);

      if (try_space != 0.0)
        score -= 0.01 + 1.0 * fabs (try_space) / try_size;
      if (try_size != RINT (try_size))
        score -= 0.005;

      if (score > best)
        {
          best   = score;
          *size  = try_size;
          *space = try_space;
          *found = *GEGL_RECTANGLE (left, top, w, h);
        }
    }

  return best;
}

static void
text_free (Text *text)
{
  g_free (text->text);
  g_clear_object (&text->font);
  g_free (text->hole);
  g_free (text);
}

/*  how different two colors are  */
static gdouble
color_distance (const gfloat *a,
                const gfloat *b)
{
  return sqrt (SQR (a[0] - b[0]) + SQR (a[1] - b[1]) + SQR (a[2] - b[2]));
}

/*  what is around the letters, at the edge of their box  */
static void
measure_behind (const gfloat *pixels,
                gint          width,
                gint          height,
                gfloat       *color)
{
  gfloat *values = g_new (gfloat, 2 * (width + height));
  gint    c, i;

  for (c = 0; c < 3; c++)
    {
      gint n = 0;

      for (i = 0; i < width; i++)
        {
          values[n++] = pixels[4 * i + c];
          values[n++] = pixels[4 * ((gsize) (height - 1) * width + i) + c];
        }
      for (i = 0; i < height; i++)
        {
          values[n++] = pixels[4 * ((gsize) i * width) + c];
          values[n++] = pixels[4 * ((gsize) i * width + width - 1) + c];
        }

      qsort (values, n, sizeof (gfloat), compare_floats);
      color[c] = values[n / 2];
    }

  g_free (values);
}

/*  How different the most different things in a box are from what is behind them  */
static gdouble
measure_contrast (const gfloat *pixels,
                  gsize         n,
                  const gfloat *behind)
{
  gfloat  *values = g_new (gfloat, n);
  gdouble  most;
  gsize    i;

  for (i = 0; i < n; i++)
    values[i] = color_distance (pixels + 4 * i, behind);

  qsort (values, n, sizeof (gfloat), compare_floats);
  most = values[n * 97 / 100];
  g_free (values);

  return most;
}

/*  In a photo small letters are blurred, and lighter than they were printed: what is
 *  most different from the paper is the nearest to that.
 */
static void
measure_print (const gfloat *pixels,
               gsize         n,
               const gfloat *mask,
               const gfloat *behind,
               gfloat       *color)
{
  gfloat  *values = g_new (gfloat, n);
  gdouble  sum[3] = { 0.0, };
  gfloat   limit;
  gint     count  = 0;
  gsize    i;
  gint     c;

  for (i = 0; i < n; i++)
    if (mask[i] > 0.5f)
      values[count++] = color_distance (pixels + 4 * i, behind);

  if (count < 8)
    {
      g_free (values);
      return;
    }

  qsort (values, count, sizeof (gfloat), compare_floats);
  limit = values[count * 4 / 5];
  g_free (values);

  for (i = 0, count = 0; i < n; i++)
    if (mask[i] > 0.5f && color_distance (pixels + 4 * i, behind) >= limit)
      {
        for (c = 0; c < 3; c++)
          sum[c] += pixels[4 * i + c];
        count++;
      }

  for (c = 0; c < 3; c++)
    color[c] = sum[c] / count;
}

/*  Reads the pixels along the line, and finds out how to write the text again. NULL
 *  if this does not look like letters. @alike: how much it does. @wanted: the font
 *  to take, or NULL
 */
static Text *
look_along (GimpEditable       *editable,
            const GimpTextLine *line,
            GList              *used,
            GimpFont           *wanted,
            gdouble            *alike)
{
  Picture       *picture = &editable->picture;
  gboolean       turned  = fabs (line->angle) > 1.5;
  gdouble        c       = turned ? cos (gimp_deg_to_rad (line->angle)) : 1.0;
  gdouble        s       = turned ? sin (gimp_deg_to_rad (line->angle)) : 0.0;
  gint           width;
  gint           height;
  gfloat        *pixels;
  gfloat        *mask;
  gfloat         rgb[4]  = { 0.0f, 0.0f, 0.0f, 1.0f };
  gfloat         behind[3];
  gdouble        contrast;
  GeglRectangle  rect;
  GeglRectangle  area;
  GeglRectangle  real;
  GimpFont      *font    = NULL;
  Text          *text;
  guchar        *hole;
  gdouble        left, top;
  gdouble        size;
  gdouble        space;
  gdouble        score   = -1.0;
  gboolean       found;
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

  *alike = -1.0;

  measure_behind (pixels, width, height, behind);
  contrast = measure_contrast (pixels, (gsize) width * height, behind);
  mask = separate_letters (pixels, width, height, rgb);
  drop_neighbors (mask, width, height);
  found = (crop_letters (mask, width, height, &rect) &&
           rect.height >= 5 && rect.width >= 3);
  if (found)
    font = gimp_font_matcher_find (editable->matcher, line->text, mask, width,
                                   &rect, used, &score);

  /*  something else is there too, like a photo. Then it is one of its colors  */
  if (score < 0.6 && ! (editable->any_font && score > 0.25 &&
                        color_distance (rgb, behind) > 0.7 * contrast))
    {
      gdouble colors[N_COLORS][3];

      find_colors (pixels, (gsize) width * height, colors);

      for (i = 0; i < N_COLORS; i++)
        {
          gfloat         color[3] = { colors[i][0], colors[i][1], colors[i][2] };
          gfloat        *other;
          GimpFont      *other_font  = NULL;
          GeglRectangle  other_rect;
          gdouble        other_score = -1.0;

          /*  what is between the letters looks like a word in a heavy font  */
          if (editable->any_font &&
              (color_distance (color, behind) < 0.15 ||
               color_distance (color, behind) < 0.55 * contrast))
            continue;

          other = separate_color (pixels, width, height, colors[i]);
          drop_neighbors (other, width, height);

          if (crop_letters (other, width, height, &other_rect) &&
              other_rect.height >= 5 && other_rect.width >= 3)
            other_font = gimp_font_matcher_find (editable->matcher, line->text,
                                                 other, width, &other_rect,
                                                 used, &other_score);

          if (other_font && other_score > score)
            {
              score  = other_score;
              font   = other_font;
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

  if (found && font)
    {
      gdouble exact[3];

      measure_color (pixels, width, height, mask, rgb);
      if (editable->any_font)
        measure_print (pixels, (gsize) width * height, mask, behind, rgb);

      for (i = 0; i < 3; i++)
        exact[i] = rgb[i];
      refine_letters (pixels, width, height, exact, mask);

      /*  sharp again, a font has no blurred letters  */
      if (editable->any_font)
        {
          for (i = 0; i < width * height; i++)
            mask[i] = CLAMP ((mask[i] - 0.55f) * 3.0f + 0.5f, 0.0f, 1.0f);
          found = color_distance (rgb, behind) > 0.12;
        }

      drop_neighbors (mask, width, height);
      found = found && crop_letters (mask, width, height, &rect);

      if (found && wanted)
        font = wanted;
      else if (found)
        font = gimp_font_matcher_find (editable->matcher, line->text, mask, width,
                                       &rect, used, &score);
    }

  g_free (pixels);

  if (! found || ! font)
    {
      g_free (mask);
      return NULL;
    }

  score = fit_text (editable->matcher, font, line->text, mask, width, height,
                    &rect, &size, &space, &real);

  g_debug ("'%s' (%.1f degrees): %s, size %.1f, space %.2f, %.2f", line->text,
           line->angle, gimp_object_get_name (font), size, space, score);

  /*  it would look different, so it stays as it is  */
  if (score < (editable->any_font ? MIN_ALIKE_ANY : MIN_ALIKE))
    {
      g_free (mask);
      return NULL;
    }

  *alike = score;

  /*  How wide it is in the picture counts, not how wide it would be if the letters
   *  were not at whole pixels. Unless there is some dirt beside them
   */
  if (abs (rect.width - real.width) <= MAX (3, real.width / 100))
    {
      real.x     = rect.x;
      real.width = rect.width;
    }

  text = g_new0 (Text, 1);
  text->text   = g_strdup (line->text);
  text->font   = g_object_ref (font);
  text->size   = size;
  text->space  = space;
  text->angle  = turned ? line->angle : 0.0;
  text->width  = real.width;
  text->height = real.height;
  text->x      = left + (real.x + real.width / 2.0) * c - (real.y + real.height / 2.0) * s;
  text->y      = top  + (real.x + real.width / 2.0) * s + (real.y + real.height / 2.0) * c;
  memcpy (text->rgb, rgb, sizeof (rgb));
  text->rgb[3] = 1.0f;

  /*  The old letters, with their soft edges and what JPEG has done around them.
   *  There is some space around the hole, to see what goes on there.
   */
  if (editable->any_font)
    reach = MAX (5, (gint) RINT (rect.height * 0.10));
  else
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

  text->area = area;
  text->hole = hole;

  g_free (mask);

  return text;
}

/*  @used are the fonts of the lines before, a poster has only a few  */
static Text *
look_at_text (GimpEditable        *editable,
              const GimpTextLine  *line,
              GList              **used,
              GimpFont            *wanted,
              gdouble             *how_alike)
{
  gdouble  alike = -1.0;
  Text    *text  = NULL;

  /*  nobody prints a line that is a bit crooked, the card was not quite flat  */
  if (! (editable->any_font && fabs (line->angle) < MAX_CROOKED))
    text = look_along (editable, line, *used, wanted, &alike);

  /*  letters that jump up and down, or one long tail, only seem to be turned  */
  if (! text && editable->any_font && fabs (line->angle) <= 0.4)
    {
      GimpTextLine straight = *line;

      straight.angle = 0.0;
      text = look_along (editable, &straight, *used, wanted, &alike);
    }
  else if (alike < 0.8 && fabs (line->angle) > 0.4 && fabs (line->angle) < 9.0)
    {
      GimpTextLine  straight = *line;
      gdouble       straight_alike;
      Text         *other;

      straight.angle   = 0.0;
      straight.height += line->width * fabs (sin (gimp_deg_to_rad (line->angle)));

      other = look_along (editable, &straight, *used, wanted, &straight_alike);

      if (other && straight_alike > alike)
        {
          Text *worse = text;

          text  = other;
          other = worse;
          alike = straight_alike;
        }

      if (other)
        text_free (other);
    }

  if (text && ! g_list_find (*used, text->font))
    *used = g_list_append (*used, text->font);

  *how_alike = alike;

  return text;
}

/*  A few letters say little about a font. If they are as large and have the color of
 *  a line that was settled, it is the same font.
 */
static gboolean
is_like_others (GPtrArray      *texts,
                const gboolean *settled,
                gint            which,
                gdouble         worse)
{
  const Text *text = g_ptr_array_index (texts, which);
  gint        i;

  if (worse > 0.13 + 0.5 / g_utf8_strlen (text->text, -1))
    return FALSE;

  for (i = 0; i < texts->len; i++)
    {
      const Text *other = g_ptr_array_index (texts, i);

      if (settled[i]                          &&
          other->size < 1.25 * text->size     &&
          text->size < 1.25 * other->size     &&
          color_distance (text->rgb, other->rgb) < 0.35)
        return TRUE;
    }

  return FALSE;
}

/*  Each line has a font that is only similar, so each of them found another one. But
 *  a design has one or two: the lines agree on the fonts which suit most letters.
 *  @lines is what was read, in the same order as the texts.
 */
static void
agree_on_fonts (GimpEditable *editable,
                GPtrArray    *lines,
                GArray       *alike)
{
  GPtrArray *texts   = editable->texts;
  GPtrArray *fonts   = g_ptr_array_new ();
  gint       n       = texts->len;
  gdouble   *scores;
  Text     **tries;
  gboolean  *settled = g_new0 (gboolean, n);
  GList     *used    = NULL;
  gint       left    = n;
  gint       i, j, f;

  for (i = 0; i < n && fonts->len < 6; i++)
    {
      Text *text = g_ptr_array_index (texts, i);

      if (! g_ptr_array_find (fonts, text->font, NULL))
        g_ptr_array_add (fonts, text->font);
    }

  if (fonts->len < 2)
    {
      g_ptr_array_unref (fonts);
      g_free (settled);
      return;
    }

  scores = g_new (gdouble, (gsize) n * fonts->len);
  tries  = g_new0 (Text *, (gsize) n * fonts->len);

  for (i = 0; i < n; i++)
    for (f = 0; f < fonts->len; f++)
      {
        Text    *text  = g_ptr_array_index (texts, i);
        gdouble *score = &scores[i * fonts->len + f];

        *score = -1.0;
        if (canceled (editable))
          continue;

        if (text->font == g_ptr_array_index (fonts, f))
          *score = g_array_index (alike, gdouble, i);
        else
          tries[i * fonts->len + f] =
            look_at_text (editable, g_ptr_array_index (lines, i), &used,
                          g_ptr_array_index (fonts, f), score);
      }

  while (left && ! canceled (editable))
    {
      gdouble most   = -1.0;
      gint    best   = 0;
      gint    before = left;

      for (f = 0; f < fonts->len; f++)
        {
          gdouble sum = 0.0;

          for (i = 0; i < n; i++)
            if (! settled[i])
              sum += (MAX (scores[i * fonts->len + f], 0.0) *
                      g_utf8_strlen (((Text *) g_ptr_array_index (texts, i))->text, -1));

          if (sum > most)
            {
              most = sum;
              best = f;
            }
        }

      /*  first who is sure, then the short words which are like them  */
      for (j = 0; j < 2 * n; j++)
        if (! settled[i = j % n])
          {
            gdouble own = -1.0;

            for (f = 0; f < fonts->len; f++)
              own = MAX (own, scores[i * fonts->len + f]);

            if (scores[i * fonts->len + best] > own - 0.13 ||
                (j >= n && is_like_others (texts, settled, i,
                                           own - scores[i * fonts->len + best])))
              {
                Text **other = &tries[i * fonts->len + best];

                if (*other)
                  {
                    Text *text = g_ptr_array_index (texts, i);

                    g_ptr_array_index (texts, i) = *other;
                    *other = text;
                  }
                settled[i] = TRUE;
                left--;
              }
          }

      /*  nobody wants this one again  */
      for (i = 0; i < n; i++)
        scores[i * fonts->len + best] = -1.0;

      if (left == before && most <= 0.0)
        break;
    }

  for (i = 0; i < n * (gint) fonts->len; i++)
    g_clear_pointer (&tries[i], text_free);

  g_list_free (used);
  g_free (tries);
  g_free (scores);
  g_free (settled);
  g_ptr_array_unref (fonts);
}


/*  Small letters are lighter in a photo than they were printed. If there are larger
 *  ones, and these could be the same color mixed with the paper, they have it.
 */
static void
agree_on_colors (GimpEditable    *editable,
                 const GimpPaper *paper)
{
  GPtrArray *texts = editable->texts;
  gint       i, j, c;

  for (i = 0; i < texts->len; i++)
    {
      Text    *text = g_ptr_array_index (texts, i);
      gdouble  most = text->height;
      gfloat   behind[4];
      gfloat   color[3];
      gboolean found = FALSE;

      gimp_paper_get (paper, CLAMP (text->x, 0, editable->width  - 1),
                      CLAMP (text->y, 0, editable->height - 1), behind);

      for (j = 0; j < texts->len; j++)
        {
          const Text *other = g_ptr_array_index (texts, j);
          gdouble     both  = 0.0;
          gdouble     far   = 0.0;
          gdouble     miss  = 0.0;
          gdouble     k;

          if (other->height <= most)
            continue;

          for (c = 0; c < 3; c++)
            {
              both += (text->rgb[c] - behind[c]) * (other->rgb[c] - behind[c]);
              far  += SQR (other->rgb[c] - behind[c]);
            }

          k = both / MAX (far, 1e-6);
          for (c = 0; c < 3; c++)
            miss += SQR (text->rgb[c] - behind[c] - k * (other->rgb[c] - behind[c]));

          if (k > 0.45 && k < 1.1 && sqrt (miss) < 0.07)
            {
              most  = other->height;
              found = TRUE;
              memcpy (color, other->rgb, sizeof (color));
            }
        }

      if (found)
        memcpy (text->rgb, color, sizeof (color));
      else if (MAX (MAX (text->rgb[0], text->rgb[1]), text->rgb[2]) < 0.36 &&
               color_distance (text->rgb, behind) > 0.6)
        for (c = 0; c < 3; c++)
          text->rgb[c] = MAX (0.0f, text->rgb[c] - 0.5f *
                              MIN (MIN (text->rgb[0], text->rgb[1]), text->rgb[2]));
    }
}


/*  elements  */

static void
element_free (Element *element)
{
  g_free (element->inside);
  g_free (element->hole);
  g_free (element->old);
  g_free (element->name);
  g_clear_object (&element->pixels);
  g_free (element);
}

static void
guess_free (Guess *guess)
{
  g_free (guess->mask);
  g_free (guess);
}

static gint
compare_guesses (gconstpointer a,
                 gconstpointer b)
{
  return (*(const Guess **) a)->area - (*(const Guess **) b)->area;
}

static gint
compare_elements (gconstpointer a,
                  gconstpointer b)
{
  return (*(const Element **) b)->size - (*(const Element **) a)->size;
}

static gint
count_both (const gfloat *a,
            const gfloat *b)
{
  gint both = 0;
  gint i;

  for (i = 0; i < MASK_PIXELS; i++)
    both += a[i] > 0.0f && b[i] > 0.0f;

  return both;
}

/*  Asks the network what is at a place, and takes the answer which looks most like
 *  a whole thing. See rate_answer() in gimpobjectfinder.cc. NULL if there is
 *  nothing clear. @where: only things that are mostly in there, or NULL
 */
static Guess *
ask (GeglBuffer    *reduced,
     const gdouble *point,
     const guchar  *where)
{
  static const gfloat bias[GIMP_OBJECT_FINDER_ANSWERS] = { -1.2f, 0.3f, 1.2f };
  gfloat  scores[GIMP_OBJECT_FINDER_ANSWERS];
  gfloat *masks = g_new (gfloat, GIMP_OBJECT_FINDER_ANSWERS * MASK_PIXELS);
  Guess  *guess = NULL;
  gint    m, i;

  if (! gimp_object_finder_ask (reduced, GEGL_RECTANGLE (0, 0, 1000, 1000),
                                point, 1, 0, scores, masks))
    {
      g_free (masks);
      return NULL;
    }

  for (m = 0; m < GIMP_OBJECT_FINDER_ANSWERS; m++)
    {
      const gfloat *mask  = masks + m * MASK_PIXELS;
      gint          area  = 0;
      gint          inner = 0;
      gint          outer = 0;
      gint          in    = 0;
      gint          edge  = 0;
      gfloat        stable;
      gfloat        rating;

      for (i = 0; i < MASK_PIXELS; i++)
        {
          gint x = i % MASK_SIZE;
          gint y = i / MASK_SIZE;

          inner += mask[i] >  1.0f;
          outer += mask[i] > -1.0f;

          if (mask[i] > 0.0f)
            {
              area++;
              in   += where && where[i];
              edge += (x == 0 || y == 0 || x == MASK_SIZE - 1 || y == MASK_SIZE - 1);
            }
        }

      stable = (gfloat) inner / MAX (outer, 1);

      if (scores[m] < MIN_SCORE || stable < MIN_STABLE  ||
          area < MASK_PIXELS * 0.0025                   ||
          area > MASK_PIXELS * 0.55                     ||
          (where && in < 0.85 * area)                   ||
          edge > 0.25 * 4 * MASK_SIZE)
        continue;

      rating = (1.9f * scores[m] + 4.4f * stable +
                0.22f * logf ((gfloat) area / MASK_PIXELS) + bias[m]);

      if (! guess || rating > guess->rating)
        {
          if (! guess)
            guess = g_new0 (Guess, 1);

          g_free (guess->mask);
          guess->mask      = g_memdup2 (mask, MASK_PIXELS * sizeof (gfloat));
          guess->area      = area;
          guess->rating    = rating;
          guess->votes     = 1;
          guess->n_points  = 1;
          guess->points[0] = point[0] / 1000.0;
          guess->points[1] = point[1] / 1000.0;
        }
    }

  g_free (masks);

  return guess;
}

/*  Everyone in the picture, with all they wear  */
static void
find_people (GimpEditable *editable,
             GeglBuffer   *reduced,
             GPtrArray    *guesses)
{
  /*  the face, the chest and the shoulders, if they are in the picture. In
   *  distances of the eyes: to the right, and down.
   */
  static const gdouble body[MAX_POINTS][2] = { { 0.0, 0.8 }, { 0.0, 5.5 },
                                               { -2.8, 5.0 }, { 2.8, 5.0 },
                                               { 0.0, 2.9 } };
  gint    width  = gegl_buffer_get_width  (reduced);
  gint    height = gegl_buffer_get_height (reduced);
  GArray *faces;
  gint    i, j;

  if (! gimp_face_finder_is_available ())
    return;

  faces = gimp_face_finder_find (reduced);

  for (i = 0; i < faces->len && ! canceled (editable); i++)
    {
      Guess         *guess = g_new0 (Guess, 1);
      gdouble        points[2 * MAX_POINTS];
      GimpFaceFrame  frame;
      GeglBuffer    *found;
      gboolean       closer = FALSE;

      gimp_face_get_frame (&g_array_index (faces, GimpFace, i), &frame);

      for (j = 0; j < MAX_POINTS; j++)
        {
          gdouble x = frame.x + body[j][0] * frame.right[0] + body[j][1] * frame.down[0];
          gdouble y = frame.y + body[j][0] * frame.right[1] + body[j][1] * frame.down[1];

          if (x >= 0 && x < width && y >= 0 && y < height * 0.95)
            {
              points[2 * guess->n_points]            = x;
              points[2 * guess->n_points + 1]        = y;
              guess->points[2 * guess->n_points]     = x / width;
              guess->points[2 * guess->n_points + 1] = y / height;
              guess->n_points++;
            }
        }

      found = guess->n_points ?
              gimp_object_finder_find_cancelable (reduced, reduced, NULL, points,
                                                  guess->n_points,
                                                  GIMP_OBJECT_LARGEST, FALSE,
                                                  &closer, editable->async) : NULL;

      if (! found)
        {
          guess_free (guess);
          continue;
        }

      guess->mask   = g_new (gfloat, MASK_PIXELS);
      guess->person = TRUE;

      for (j = 0; j < MASK_PIXELS; j++)
        {
          gfloat value;

          gegl_buffer_sample (found,
                              (j % MASK_SIZE + 0.5) * width  / MASK_SIZE,
                              (j / MASK_SIZE + 0.5) * height / MASK_SIZE,
                              NULL, &value, babl_format ("Y float"),
                              GEGL_SAMPLER_NEAREST, GEGL_ABYSS_CLAMP);
          guess->mask[j] = value - 0.5f;
          guess->area   += value > 0.5f;
        }

      g_object_unref (found);

      if (guess->area < MASK_PIXELS * 0.004 || guess->area > MASK_PIXELS * 0.8)
        guess_free (guess);
      else
        g_ptr_array_add (guesses, guess);
    }

  g_array_unref (faces);
}

/*  Is it a card, or a drawing or a photo of something? A card is mostly one color.
 *  @small are the colors of the picture, as large as the mask.
 */
static gboolean
is_card (const gfloat *small,
         const Guess  *guess)
{
  gint bins[8 * 8 * 8] = { 0, };
  gint most = 0;
  gint n    = 0;
  gint i, c;

  for (i = 0; i < MASK_PIXELS; i++)
    if (guess->mask[i] > 0.0f)
      {
        gint bin = 0;

        for (c = 0; c < 3; c++)
          bin = bin * 8 + CLAMP ((gint) (small[3 * i + c] * 8.0f), 0, 7);

        most = MAX (most, ++bins[bin]);
      }

  if (most < 0.3 * guess->area)
    return FALSE;

  /*  its color may be near the edge of a bin  */
  for (i = 0; bins[i] != most; i++);

  {
    gdouble sum[3] = { 0.0, };
    gint    k;

    for (k = 0; k < MASK_PIXELS; k++)
      if (guess->mask[k] > 0.0f &&
          ((CLAMP ((gint) (small[3 * k]     * 8.0f), 0, 7) * 8 +
            CLAMP ((gint) (small[3 * k + 1] * 8.0f), 0, 7)) * 8 +
           CLAMP ((gint) (small[3 * k + 2] * 8.0f), 0, 7)) == i)
        for (c = 0; c < 3; c++)
          sum[c] += small[3 * k + c] / most;

    for (k = 0; k < MASK_PIXELS; k++)
      n += (guess->mask[k] > 0.0f                 &&
            fabs (small[3 * k]     - sum[0]) < 0.06 &&
            fabs (small[3 * k + 1] - sum[1]) < 0.06 &&
            fabs (small[3 * k + 2] - sum[2]) < 0.06);
  }

  return n > 0.6 * guess->area;
}

/*  what the network sees, R'G'B'  */
static gfloat *
get_small (GeglBuffer *reduced)
{
  gfloat *small  = g_new (gfloat, MASK_PIXELS * 3);
  gint    width  = gegl_buffer_get_width  (reduced);
  gint    height = gegl_buffer_get_height (reduced);
  gint    i;

  for (i = 0; i < MASK_PIXELS; i++)
    gegl_buffer_sample (reduced,
                        (i % MASK_SIZE + 0.5) * width  / MASK_SIZE,
                        (i / MASK_SIZE + 0.5) * height / MASK_SIZE,
                        NULL, small + 3 * i, babl_format ("R'G'B' float"),
                        GEGL_SAMPLER_NEAREST, GEGL_ABYSS_CLAMP);

  return small;
}

/*  Asks what is at many places. Several places say the same about a thing, a part of
 *  it is only found once. From small to large. @where: only in there, or NULL.
 */
static GPtrArray *
find_things (GimpEditable *editable,
             GeglBuffer   *reduced,
             const guchar *where,
             gdouble       from,
             gdouble       to)
{
  GPtrArray *guesses = g_ptr_array_new_with_free_func ((GDestroyNotify) guess_free);
  gint       width   = gegl_buffer_get_width  (reduced);
  gint       height  = gegl_buffer_get_height (reduced);
  gint       columns = MAX (3, GRID * width  / MAX (width, height));
  gint       rows    = MAX (3, GRID * height / MAX (width, height));
  gfloat    *small   = get_small (reduced);
  gint       i, j, k;

  if (! where)
    find_people (editable, reduced, guesses);

  /*  first every second place, then what is in between and still unclear  */
  for (k = 0; k < 2 * columns * rows && ! canceled (editable); k++)
    {
      gint     place    = k % (columns * rows);
      gint     column   = place % columns;
      gint     row      = place / columns;
      gdouble  point[2] = { (column + 0.5) * 1000.0 / columns,
                            (row    + 0.5) * 1000.0 / rows };
      gint     index    = ((gint) (point[1] * MASK_SIZE / 1000.0) * MASK_SIZE +
                           (gint) (point[0] * MASK_SIZE / 1000.0));
      gboolean known    = FALSE;
      Guess   *guess;

      if ((column + row) % 2 != k / (columns * rows) || (where && ! where[index]))
        continue;

      for (j = 0; j < guesses->len && ! known; j++)
        {
          const Guess *other = g_ptr_array_index (guesses, j);

          known = (other->mask[index] > 0.0f &&
                   (other->person || (other->votes > 1 && ! is_card (small, other))));
        }

      set_percent (editable, from + (to - from) * k / (2 * columns * rows));

      if (known || ! (guess = ask (reduced, point, where)))
        continue;

      for (j = 0; j < guesses->len; j++)
        {
          Guess *other = g_ptr_array_index (guesses, j);
          gint   both  = count_both (guess->mask, other->mask);

          if (both > 0.75 * (guess->area + other->area - both))
            {
              if (other->n_points < MAX_POINTS && ! other->person)
                {
                  other->points[2 * other->n_points]     = guess->points[0];
                  other->points[2 * other->n_points + 1] = guess->points[1];
                  other->n_points++;
                }
              other->votes++;
              break;
            }
        }

      if (j < guesses->len)
        guess_free (guess);
      else
        g_ptr_array_add (guesses, guess);
    }

  g_ptr_array_sort (guesses, compare_guesses);

  /*  A part of a thing stays with it, but what lies on a card does not. What covers
   *  a part of another thing is not clear enough.
   */
  for (i = 0; i < (gint) guesses->len; i++)
    {
      Guess    *guess = g_ptr_array_index (guesses, i);
      gboolean  drop  = (guess->votes < 2 && ! guess->person &&
                         guess->area > MASK_PIXELS * 0.03);

      for (j = 0; j < guesses->len && ! drop; j++)
        {
          Guess *other = g_ptr_array_index (guesses, j);
          gint   both;

          if (other == guess || guess->person)
            continue;

          both = count_both (guess->mask, other->mask);

          /*  nobody wants to move the face or the coat of a person  */
          if (other->person)
            drop = both > 0.3 * guess->area;
          else if (j > i && both > 0.85 * guess->area)
            drop = (guess->area > 0.85 * other->area || ! is_card (small, other));
          else if (both > 0.15 * MIN (guess->area, other->area) &&
                   both <= 0.85 * MIN (guess->area, other->area))
            drop = (guess->votes < other->votes ||
                    (guess->votes == other->votes && j > i));
        }

      if (drop)
        g_ptr_array_remove_index (guesses, i--);
    }

  g_free (small);

  return guesses;
}

/*  Without the small holes in it, a large one shows what is behind it  */
static void
close_small_holes (guchar *mask,
                   gint    width,
                   gint    height)
{
  gsize   n     = (gsize) width * height;
  guchar *state = g_memdup2 (mask, n);
  gint   *todo  = g_new (gint, n);
  gint    area  = 0;
  gsize   i;

  for (i = 0; i < n; i++)
    area += mask[i] != 0;

  for (gsize start = 0; start < n; start++)
    {
      gint     first = 0;
      gint     last  = 0;
      gboolean edge  = FALSE;

      if (state[start])
        continue;

      todo[last++]  = start;
      state[start]  = 2;

      while (first < last)
        {
          gint k = todo[first++];
          gint x = k % width;
          gint y = k / width;

          if (x == 0 || y == 0 || x == width - 1 || y == height - 1)
            edge = TRUE;

#define VISIT(j) if (state[j] == 0) { state[j] = 2; todo[last++] = (j); }
          if (x > 0)          VISIT (k - 1)
          if (x < width - 1)  VISIT (k + 1)
          if (y > 0)          VISIT (k - width)
          if (y < height - 1) VISIT (k + width)
#undef VISIT
        }

      if (! edge && last < area * 0.1)
        while (last > 0)
          mask[todo[--last]] = 1;
    }

  g_free (todo);
  g_free (state);
}

/*  Everything that is not paper, each piece alone. Soft edges and shadows belong to
 *  what they touch.
 */
static GPtrArray *
find_pieces (GimpEditable    *editable,
             const GimpPaper *paper)
{
  Picture   *picture = &editable->picture;
  gint       width   = picture->width;
  gint       height  = picture->height;
  gsize      n       = (gsize) width * height;
  GPtrArray *pieces  = g_ptr_array_new_with_free_func ((GDestroyNotify) element_free);
  guchar    *state   = g_new (guchar, n);
  guchar    *near;
  gint      *todo    = g_new (gint, n);
  gint       join    = MAX (1, MAX (width, height) / 700);
  gint       tiny    = MAX (12, (gint) (n / 60000));
  Element   *rest    = NULL;
  gint       x, y;
  gsize      i;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      state[(gsize) y * width + x] =
        gimp_paper_differs (paper, x, y, at (picture, x, y));

  /*  a small gap does not separate anything  */
  near = g_new (guchar, n);
  for (i = 0; i < n; i++)
    near[i] = state[i] == 2;
  grow (near, width, height, join);

  for (gsize start = 0; start < n; start++)
    {
      Element *element;
      gint     first = 0;
      gint     last  = 0;
      gint     sure  = 0;
      gint     edge  = 0;
      gint     x1 = width, y1 = height, x2 = -1, y2 = -1;
      gint     k;

      if (state[start] != 2)
        continue;

      todo[last++]  = start;
      state[start] |= 4;

      while (first < last)
        {
          k = todo[first++];
          x = k % width;
          y = k / width;

          sure += (state[k] & 3) == 2;
          edge += (x == 0 || y == 0 || x == width - 1 || y == height - 1);
          x1 = MIN (x1, x);
          x2 = MAX (x2, x);
          y1 = MIN (y1, y);
          y2 = MAX (y2, y);

#define VISIT(j) if (! (state[j] & 4) && ((state[j] & 3) || near[j])) \
                   { state[j] |= 4; todo[last++] = (j); }
          if (x > 0)          VISIT (k - 1)
          if (x < width - 1)  VISIT (k + 1)
          if (y > 0)          VISIT (k - width)
          if (y < height - 1) VISIT (k + width)
#undef VISIT
        }

      /*  dust  */
      if (sure < tiny)
        continue;

      element = g_new0 (Element, 1);

      /*  that is what everything else stands on  */
      element->scenery = (sure > 0.3 * n && edge > 0.25 * 2 * (width + height));

      element->area.x      = MAX (0, x1 - 2);
      element->area.y      = MAX (0, y1 - 2);
      element->area.width  = MIN (width,  x2 + 3) - element->area.x;
      element->area.height = MIN (height, y2 + 3) - element->area.y;
      element->band        = 2;
      element->size        = sure;
      element->inside      = g_new0 (guchar, (gsize) element->area.width * element->area.height);
      element->hole        = g_new0 (guchar, (gsize) element->area.width * element->area.height);

      while (last > 0)
        {
          gsize to;

          k  = todo[--last];
          to = ((gsize) (k / width - element->area.y) * element->area.width +
                k % width - element->area.x);

          element->hole[to]   = 1;
          element->inside[to] = (state[k] & 3) == 2;
        }

      g_ptr_array_add (pieces, element);
    }

  g_free (state);
  g_free (near);
  g_free (todo);

  g_ptr_array_sort (pieces, compare_elements);

  /*  nobody wants a hundred layers of confetti, so the smallest stay together  */
  if (pieces->len > MAX_ELEMENTS)
    {
      GeglRectangle all = { 0, 0, 0, 0 };
      gint          j;

      for (j = MAX_ELEMENTS - 1; j < pieces->len; j++)
        gegl_rectangle_bounding_box (&all, &all,
                                     &((Element *) g_ptr_array_index (pieces, j))->area);

      rest = g_new0 (Element, 1);
      rest->area   = all;
      rest->band   = 2;
      rest->inside = g_new0 (guchar, (gsize) all.width * all.height);
      rest->hole   = g_new0 (guchar, (gsize) all.width * all.height);

      for (j = MAX_ELEMENTS - 1; j < pieces->len; j++)
        {
          Element *piece = g_ptr_array_index (pieces, j);

          rest->size += piece->size;

          for (y = 0; y < piece->area.height; y++)
            for (x = 0; x < piece->area.width; x++)
              {
                gsize from = (gsize) y * piece->area.width + x;
                gsize to   = ((gsize) (piece->area.y - all.y + y) * all.width +
                              piece->area.x - all.x + x);

                rest->hole[to]   |= piece->hole[from];
                rest->inside[to] |= piece->inside[from];
              }
        }

      g_ptr_array_set_size (pieces, MAX_ELEMENTS - 1);
      g_ptr_array_add (pieces, rest);
    }

  for (i = 0; i < pieces->len; i++)
    {
      Element *piece = g_ptr_array_index (pieces, i);
      gsize    all   = (gsize) piece->area.width * piece->area.height;
      gsize    j;

      if (piece != rest)
        close_small_holes (piece->inside, piece->area.width, piece->area.height);

      for (j = 0; j < all; j++)
        piece->hole[j] |= piece->inside[j];
    }

  return pieces;
}

/*  Where exactly it is in the picture  */
static Element *
outline_thing (GimpEditable *editable,
               GeglBuffer   *colors,
               GeglBuffer   *reduced,
               const Guess  *guess,
               gint         *n_close)
{
  gint           width  = editable->picture.width;
  gint           height = editable->picture.height;
  gint           bounds[4] = { MASK_SIZE, MASK_SIZE, -1, -1 };
  gdouble        points[2 * MAX_POINTS];
  GeglRectangle  box;
  GeglRectangle  area;
  GeglBuffer    *found;
  Element       *element;
  gfloat        *mask;
  gboolean       closer;
  gdouble        both = 0.0;
  gdouble        any  = 0.0;
  gsize          n;
  gint           x, y, i;

  for (i = 0; i < MASK_PIXELS; i++)
    if (guess->mask[i] > 0.0f)
      {
        bounds[0] = MIN (bounds[0], i % MASK_SIZE);
        bounds[1] = MIN (bounds[1], i / MASK_SIZE);
        bounds[2] = MAX (bounds[2], i % MASK_SIZE);
        bounds[3] = MAX (bounds[3], i / MASK_SIZE);
      }

  box.x      = bounds[0] * width  / MASK_SIZE;
  box.y      = bounds[1] * height / MASK_SIZE;
  box.width  = (bounds[2] + 1) * width  / MASK_SIZE - box.x;
  box.height = (bounds[3] + 1) * height / MASK_SIZE - box.y;

  for (i = 0; i < guess->n_points; i++)
    {
      points[2 * i]     = guess->points[2 * i]     * width;
      points[2 * i + 1] = guess->points[2 * i + 1] * height;
    }

  /*  something small is hardly seen from far away  */
  closer = (*n_close < MAX_CLOSE &&
            MAX (box.width, box.height) < 0.3 * MAX (width, height));
  *n_close += closer;

  found = gimp_object_finder_find_cancelable (colors, reduced, &box, points,
                                              guess->n_points,
                                              GIMP_OBJECT_WHOLE, TRUE,
                                              &closer, editable->async);

  /*  is it still the same thing?  */
  for (i = 0; found && i < MASK_PIXELS; i += 3)
    {
      gfloat value;

      gegl_buffer_sample (found,
                          (i % MASK_SIZE + 0.5) * width  / MASK_SIZE,
                          (i / MASK_SIZE + 0.5) * height / MASK_SIZE,
                          NULL, &value, babl_format ("Y float"),
                          GEGL_SAMPLER_NEAREST, GEGL_ABYSS_CLAMP);
      both += value > 0.5f && guess->mask[i] > 0.0f;
      any  += value > 0.5f || guess->mask[i] > 0.0f;
    }

  if (! found || both < 0.7 * any)
    {
      g_clear_object (&found);
      found = gimp_object_finder_render (colors, guess->mask);
    }

  if (! found)
    return NULL;

  element       = g_new0 (Element, 1);
  element->band = CLAMP (MAX (width, height) / 320, 3, 12);

  /*  a quarter more on each side, to see what goes on behind it  */
  i = element->band + 16 + MAX (box.width, box.height) / 4;
  area.x      = box.x - i;
  area.y      = box.y - i;
  area.width  = box.width  + 2 * i;
  area.height = box.height + 2 * i;
  gegl_rectangle_intersect (&element->area, &area,
                            GEGL_RECTANGLE (0, 0, width, height));
  area = element->area;

  n    = (gsize) area.width * area.height;
  mask = g_new (gfloat, n);
  gegl_buffer_get (found, &area, 1.0, babl_format ("Y float"), mask,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  g_object_unref (found);

  element->inside = g_new (guchar, n);
  for (y = 0; y < area.height; y++)
    for (x = 0; x < area.width; x++)
      element->inside[(gsize) y * area.width + x] =
        mask[(gsize) y * area.width + x] > 0.5f;
  g_free (mask);

  close_holes (element->inside, area.width, area.height);

  for (n = 0; n < (gsize) area.width * area.height; n++)
    element->size += element->inside[n];

  element->hole = g_memdup2 (element->inside, (gsize) area.width * area.height);
  grow (element->hole, area.width, area.height, element->band);

  if (element->size < 64)
    g_clear_pointer (&element, element_free);

  return element;
}

/*  Cuts the element out, when it is known what is behind it. The outline is not
 *  exact to the pixel, but each pixel of the edge tells how much of it belongs to
 *  the element. A shadow becomes one that can be put on something else.
 */
static void
cut_element (Picture *picture,
             Element *element)
{
  GeglRectangle  area = element->area;
  gsize          n    = (gsize) area.width * area.height;
  gint           band = element->band;
  guchar        *core = g_new (guchar, n);
  guchar        *known;
  guchar        *next;
  gfloat        *near;
  gfloat        *cut;
  gint           x, y, c, pass;
  gsize          i;

  /*  what surely belongs to it: smaller by the width of the edge  */
  for (i = 0; i < n; i++)
    core[i] = ! element->inside[i];
  grow (core, area.width, area.height, band);
  for (i = 0; i < n; i++)
    core[i] = ! core[i];

  /*  something thin has nothing but edges  */
  if (! memchr (core, 1, n))
    memcpy (core, element->inside, n);

  /*  its colors, carried over the edge from the inside  */
  near  = g_memdup2 (element->old, n * 4 * sizeof (gfloat));
  known = g_memdup2 (core, n);
  next  = g_new (guchar, n);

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
            if (known[i] || ! element->hole[i])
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

  cut = g_new0 (gfloat, n * 4);

  for (y = 0; y < area.height; y++)
    for (x = 0; x < area.width; x++)
      {
        const gfloat *behind = at (picture, area.x + x, area.y + y);
        const gfloat *front;
        const gfloat *now;
        gfloat        alpha   = 0.0f;
        gfloat        between = 0.0f;
        gfloat        far     = 0.0f;

        i     = (gsize) y * area.width + x;
        front = near + 4 * i;
        now   = element->old + 4 * i;

        if (! element->hole[i])
          continue;

        if (core[i])
          {
            memcpy (cut + 4 * i, now, 4 * sizeof (gfloat));
            continue;
          }

        if (known[i])
          {
            for (c = 0; c < 3; c++)
              {
                between += (now[c]   - behind[c]) * (front[c] - behind[c]);
                far     += (front[c] - behind[c]) * (front[c] - behind[c]);
              }

            /*  it has nearly the same color as what is behind it  */
            if (far < 0.006f)
              alpha = element->inside[i];
            else
              alpha = CLAMP (between / far, 0.0f, 1.0f);
          }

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

  element->pixels = gegl_buffer_new (GEGL_RECTANGLE (0, 0, area.width, area.height),
                                     babl_format ("R'G'B'A float"));
  gegl_buffer_set (element->pixels, NULL, 0, babl_format ("R'G'B'A float"), cut,
                   GEGL_AUTO_ROWSTRIDE);

  g_free (cut);
  g_free (near);
  g_free (known);
  g_free (next);
  g_free (core);

  g_clear_pointer (&element->old,    g_free);
  g_clear_pointer (&element->inside, g_free);
}

static void
keep_old (const Picture *picture,
          Element       *element)
{
  gint y;

  element->old = g_new (gfloat, (gsize) element->area.width * element->area.height * 4);

  for (y = 0; y < element->area.height; y++)
    memcpy (element->old + (gsize) 4 * y * element->area.width,
            at (picture, element->area.x, element->area.y + y),
            4 * element->area.width * sizeof (gfloat));
}

/*  where nearly nothing but paper is left, there is only paper  */
static void
snap_to_paper (Picture         *picture,
               const GimpPaper *paper,
               const guchar    *holes)
{
  gint x, y;

  for (y = 0; y < picture->height; y++)
    for (x = 0; x < picture->width; x++)
      if (holes[(gsize) y * picture->width + x])
        {
          gfloat *p = at (picture, x, y);
          gfloat  color[3];

          gimp_paper_get (paper, x, y, color);

          if (fabsf (p[0] - color[0]) < 0.12f && fabsf (p[1] - color[1]) < 0.12f &&
              fabsf (p[2] - color[2]) < 0.12f)
            gimp_paper_fill (paper, x, y, p);
        }
}

/*  whether something of both is at the same place  */
static gboolean
overlap (const Element *a,
         const Element *b)
{
  GeglRectangle both;
  gint          x, y;

  if (! gegl_rectangle_intersect (&both, &a->area, &b->area))
    return FALSE;

  for (y = both.y; y < both.y + both.height; y++)
    for (x = both.x; x < both.x + both.width; x++)
      if (a->hole[(gsize) (y - a->area.y) * a->area.width + x - a->area.x] &&
          b->hole[(gsize) (y - b->area.y) * b->area.width + x - b->area.x])
        return TRUE;

  return FALSE;
}

/*  Cuts out the things which the network has found. What does not touch another one
 *  is done at the same time.
 */
static void
cut_things (GimpEditable    *editable,
            GeglBuffer      *reduced,
            GPtrArray       *guesses,
            const GimpPaper *paper,
            gdouble          from,
            gdouble          to)
{
  Picture    *picture = &editable->picture;
  gsize       n       = (gsize) picture->width * picture->height;
  GPtrArray  *things  = g_ptr_array_new ();
  GeglBuffer *colors  = picture_to_buffer (picture);
  gint        n_close = 0;
  gint        levels  = 0;
  gint        level;
  gint        i, j;

  for (i = 0; i < guesses->len && ! canceled (editable); i++)
    {
      Element *element = outline_thing (editable, colors, reduced,
                                        g_ptr_array_index (guesses, i), &n_close);

      set_percent (editable, from + (to - from) * 0.5 * i / guesses->len);

      if (! element)
        continue;

      for (j = 0; j < things->len; j++)
        {
          const Element *other = g_ptr_array_index (things, j);

          if (other->level >= element->level && overlap (element, other))
            element->level = other->level + 1;
        }

      levels = MAX (levels, element->level + 1);
      g_ptr_array_add (things, element);
    }

  g_object_unref (colors);

  for (level = 0; level < levels && ! canceled (editable); level++)
    {
      guchar *later = g_new0 (guchar, n);

      for (i = 0; i < things->len; i++)
        {
          Element *element = g_ptr_array_index (things, i);

          if (element->level == level)
            {
              keep_old (picture, element);
              fill_or_wait (picture, element->hole, &element->area, later);
            }
        }

      draw_holes (editable, later);
      if (paper)
        snap_to_paper (picture, paper, later);
      g_free (later);

      set_percent (editable, from + (to - from) * (0.5 + 0.5 * (level + 1) / levels));

      for (i = 0; i < things->len; i++)
        {
          Element *element = g_ptr_array_index (things, i);

          if (element->level == level && element->old)
            cut_element (picture, element);
        }
    }

  for (i = 0; i < things->len; i++)
    {
      Element *element = g_ptr_array_index (things, i);

      if (element->pixels)
        g_ptr_array_add (editable->elements, element);
      else
        element_free (element);
    }

  g_ptr_array_unref (things);
}

/*  Would the network say that this piece is one thing? Then it is not split, unless
 *  it is a card with something on it.
 */
static gboolean
is_one_thing (GimpEditable  *editable,
              GeglBuffer    *reduced,
              const Element *piece,
              const gfloat  *small)
{
  gdouble        scale    = ((gdouble) gegl_buffer_get_width (reduced) /
                             editable->picture.width);
  gint           width    = gegl_buffer_get_width  (reduced);
  gint           height   = gegl_buffer_get_height (reduced);
  GeglRectangle  box      = { floor (piece->area.x * scale),
                              floor (piece->area.y * scale),
                              ceil  (piece->area.width  * scale),
                              ceil  (piece->area.height * scale) };
  gboolean       closer   = FALSE;
  gboolean       one;
  Guess          guess    = { NULL, };
  gint           both     = 0;
  gint           any      = 0;
  GeglBuffer    *found;
  gint           i;

  found = gimp_object_finder_find_cancelable (reduced, reduced, &box, NULL, 0,
                                              GIMP_OBJECT_WHOLE, FALSE, &closer,
                                              editable->async);
  if (! found)
    return FALSE;

  guess.mask = g_new (gfloat, MASK_PIXELS);

  for (i = 0; i < MASK_PIXELS; i++)
    {
      gdouble  px     = (i % MASK_SIZE + 0.5) / MASK_SIZE;
      gdouble  py     = (i / MASK_SIZE + 0.5) / MASK_SIZE;
      gint     x      = px * editable->picture.width  - piece->area.x;
      gint     y      = py * editable->picture.height - piece->area.y;
      gboolean inside = (x >= 0 && y >= 0 &&
                         x < piece->area.width && y < piece->area.height &&
                         piece->inside[(gsize) y * piece->area.width + x]);
      gfloat   value;

      gegl_buffer_sample (found, px * width, py * height, NULL, &value,
                          babl_format ("Y float"),
                          GEGL_SAMPLER_NEAREST, GEGL_ABYSS_CLAMP);

      guess.mask[i] = inside ? 1.0f : -1.0f;
      guess.area   += inside;

      both += inside && value > 0.5f;
      any  += inside || value > 0.5f;
    }

  g_object_unref (found);

  one = both > 0.85 * any && ! is_card (small, &guess);

  g_debug ("a piece of %d: alike %.2f, one thing: %d", piece->size,
           (gdouble) both / MAX (any, 1), one);

  g_free (guess.mask);

  return one;
}

/*  For the network: where the large pieces are, which may be several things  */
static guchar *
where_to_split (GimpEditable *editable,
                GeglBuffer   *reduced,
                GPtrArray    *pieces)
{
  gint    width  = editable->picture.width;
  gint    height = editable->picture.height;
  guchar *where  = NULL;
  gfloat *small  = NULL;
  gint    i, j;

  for (i = 0; i < pieces->len; i++)
    {
      const Element *piece = g_ptr_array_index (pieces, i);

      if (piece->size < 0.012 * width * height || canceled (editable))
        continue;

      if (! small)
        small = get_small (reduced);

      if (! piece->scenery && is_one_thing (editable, reduced, piece, small))
        continue;

      if (! where)
        where = g_new0 (guchar, MASK_PIXELS);

      for (j = 0; j < MASK_PIXELS; j++)
        {
          gint x = (j % MASK_SIZE + 0.5) * width  / MASK_SIZE - piece->area.x;
          gint y = (j / MASK_SIZE + 0.5) * height / MASK_SIZE - piece->area.y;

          if (x >= 0 && y >= 0 && x < piece->area.width && y < piece->area.height &&
              piece->inside[(gsize) y * piece->area.width + x])
            where[j] = 1;
        }
    }

  g_free (small);

  return where;
}

/*  A thing that is nearly a whole piece is not a part of it  */
static void
drop_whole_pieces (GimpEditable *editable,
                   GPtrArray    *guesses,
                   GPtrArray    *pieces)
{
  gdouble scale = ((gdouble) editable->picture.width * editable->picture.height /
                   MASK_PIXELS);
  gint    i, j, k;

  for (i = 0; i < (gint) guesses->len; i++)
    {
      const Guess *guess = g_ptr_array_index (guesses, i);

      for (j = 0; j < pieces->len; j++)
        {
          const Element *piece = g_ptr_array_index (pieces, j);
          gint           both  = 0;

          for (k = 0; k < MASK_PIXELS; k++)
            if (guess->mask[k] > 0.0f)
              {
                gint x = ((k % MASK_SIZE + 0.5) * editable->picture.width  / MASK_SIZE -
                          piece->area.x);
                gint y = ((k / MASK_SIZE + 0.5) * editable->picture.height / MASK_SIZE -
                          piece->area.y);

                if (x >= 0 && y >= 0 &&
                    x < piece->area.width && y < piece->area.height)
                  both += piece->inside[(gsize) y * piece->area.width + x];
              }

          if (both * scale > 0.88 * piece->size)
            {
              g_ptr_array_remove_index (guesses, i--);
              break;
            }
        }
    }
}

/*  What is only there because the network has drawn it was no element  */
static void
forget_invented (GimpEditable    *editable,
                 const GimpPaper *paper,
                 GPtrArray       *pieces)
{
  Picture *picture = &editable->picture;
  gint     i, x, y;

  for (i = 0; editable->invented && i < (gint) pieces->len; i++)
    {
      const Element *piece = g_ptr_array_index (pieces, i);
      gint           count = 0;

      for (y = 0; y < piece->area.height; y++)
        for (x = 0; x < piece->area.width; x++)
          count += (piece->inside[(gsize) y * piece->area.width + x] &&
                    editable->invented[(gsize) (piece->area.y + y) * picture->width +
                                       piece->area.x + x]);

      /*  nothing that was in the picture may get lost  */
      if (piece->size - count > MAX (30, piece->size / 50) || piece->scenery)
        continue;

      for (y = 0; y < piece->area.height; y++)
        for (x = 0; x < piece->area.width; x++)
          if (piece->hole[(gsize) y * piece->area.width + x])
            gimp_paper_fill (paper, piece->area.x + x, piece->area.y + y,
                             at (picture, piece->area.x + x, piece->area.y + y));

      g_ptr_array_remove_index (pieces, i--);
    }
}

/*  Where a group can be as one element: what is between its parts may not get above
 *  or below them. -1 if there is no such place
 */
static gint
find_place (GPtrArray  *elements,
            const gint *groups,
            gint        group)
{
  gint     first = -1;
  gint     last  = -1;
  gboolean up    = TRUE;
  gboolean down  = TRUE;
  gint     i, k;

  for (i = 0; i < elements->len; i++)
    if (groups[i] == group)
      {
        if (first < 0)
          first = i;
        last = i;
      }

  for (k = first + 1; first >= 0 && k < last; k++)
    if (groups[k] != group)
      for (i = first; i <= last; i++)
        if (groups[i] == group &&
            overlap (g_ptr_array_index (elements, i), g_ptr_array_index (elements, k)))
          {
            if (i > k)
              up = FALSE;
            else
              down = FALSE;
          }

  return up ? first : (down ? last : -1);
}

/*  Makes one element of all whose group is @group, if that looks the same. Takes the
 *  @name.
 */
static gboolean
merge_elements (GimpEditable *editable,
                gint         *groups,
                gint          group,
                gchar        *name)
{
  GPtrArray     *elements = editable->elements;
  GeglRectangle  all      = { 0, 0, 0, 0 };
  Element       *whole;
  gfloat        *pixels;
  gsize          n;
  gint           place    = find_place (elements, groups, group);
  gint           i;

  if (place < 0)
    {
      g_free (name);
      return FALSE;
    }

  for (i = 0; i < elements->len; i++)
    if (groups[i] == group)
      {
        const Element *element = g_ptr_array_index (elements, i);

        gegl_rectangle_bounding_box (&all, &all, &element->area);
      }

  n           = (gsize) all.width * all.height;
  whole       = g_new0 (Element, 1);
  whole->area = all;
  whole->name = name;
  whole->hole = g_new0 (guchar, n);
  pixels      = g_new0 (gfloat, n * 4);

  /*  what is on top comes first in the list  */
  for (i = 0; i < elements->len; i++)
    {
      Element *element = g_ptr_array_index (elements, i);
      gfloat  *piece;
      gint     x, y, c;

      if (groups[i] != group)
        continue;

      whole->size += element->size;

      piece = g_new (gfloat, (gsize) element->area.width * element->area.height * 4);
      gegl_buffer_get (element->pixels, NULL, 1.0, babl_format ("R'G'B'A float"),
                       piece, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (y = 0; y < element->area.height; y++)
        for (x = 0; x < element->area.width; x++)
          {
            gsize         from = (gsize) y * element->area.width + x;
            gsize         to   = ((gsize) (element->area.y - all.y + y) * all.width +
                                  element->area.x - all.x + x);
            const gfloat *p    = piece  + 4 * from;
            gfloat       *d    = pixels + 4 * to;
            gfloat        a    = d[3] + p[3] * (1.0f - d[3]);

            if (a > 0.0f)
              for (c = 0; c < 3; c++)
                d[c] = (d[c] * d[3] + p[c] * p[3] * (1.0f - d[3])) / a;
            d[3] = a;

            whole->hole[to] |= element->hole[from];
          }

      g_free (piece);
    }

  whole->pixels = gegl_buffer_new (GEGL_RECTANGLE (0, 0, all.width, all.height),
                                   babl_format ("R'G'B'A float"));
  gegl_buffer_set (whole->pixels, NULL, 0, babl_format ("R'G'B'A float"),
                   pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  element_free (g_ptr_array_index (elements, place));
  g_ptr_array_index (elements, place) = whole;
  groups[place] = -1;

  for (i = elements->len - 1; i >= 0; i--)
    if (groups[i] == group)
      {
        g_ptr_array_remove_index (elements, i);
        memmove (groups + i, groups + i + 1, (elements->len - i) * sizeof (gint));
      }

  return TRUE;
}

/*  The outline which the network has found is not always complete. A scrap that is
 *  left beside a thing belongs to it.
 */
static void
keep_scraps_together (GimpEditable *editable)
{
  gint i, j, k;

  for (i = 0; i < (gint) editable->elements->len; i++)
    {
      const Element *scrap = g_ptr_array_index (editable->elements, i);

      for (j = 0; j < editable->elements->len; j++)
        {
          const Element *thing = g_ptr_array_index (editable->elements, j);

          if (j != i && thing->band > 2 && scrap->size < 0.04 * thing->size &&
              scrap->area.width  < 0.25 * thing->area.width  &&
              scrap->area.height < 0.25 * thing->area.height &&
              overlap (thing, scrap))
            {
              gint *groups = g_new (gint, editable->elements->len + 1);
              gint  band   = thing->band;
              gint  place;

              for (k = 0; k < editable->elements->len; k++)
                groups[k] = (k == i || k == j) ? 0 : -1;

              place = find_place (editable->elements, groups, 0);

              if (merge_elements (editable, groups, 0, NULL))
                {
                  if (place == MAX (i, j))
                    place--;
                  ((Element *) g_ptr_array_index (editable->elements, place))->band = band;

                  g_free (groups);
                  i = -1;
                  break;
                }

              g_free (groups);
            }
        }
    }
}

/*  Letters which could not be written again stay as they are, but nobody wants to
 *  move each of them alone. Two lines may touch each other.
 */
static void
keep_letters_together (GimpEditable *editable)
{
  GArray *lines  = editable->unread;
  gint   *groups = g_new (gint, editable->elements->len + 1);
  gint    i, j, k;

  for (i = 0; i < editable->elements->len; i++)
    {
      const Element *element = g_ptr_array_index (editable->elements, i);
      gdouble        area    = (gdouble) element->area.width * element->area.height;

      groups[i] = -1;

      for (j = 0; j < lines->len; j++)
        {
          Line          *line = &g_array_index (lines, Line, j);
          GeglRectangle  wide = line->area;
          GeglRectangle  both;
          gint           more = wide.height / 6;

          wide.x      -= more;
          wide.y      -= more;
          wide.width  += 2 * more;
          wide.height += 2 * more;

          if (! gegl_rectangle_intersect (&both, &wide, &element->area) ||
              (gdouble) both.width * both.height <
              (groups[i] < 0 ? 0.55 : 0.25) * area)
            continue;

          if (groups[i] < 0)
            {
              groups[i] = line->group;
            }
          else if (groups[i] != line->group)
            {
              gint old = line->group;

              for (k = 0; k < lines->len; k++)
                if (g_array_index (lines, Line, k).group == old)
                  g_array_index (lines, Line, k).group = groups[i];
              for (k = 0; k < i; k++)
                if (groups[k] == old)
                  groups[k] = groups[i];
            }
        }
    }

  for (j = 0; j < lines->len; j++)
    {
      GString *name = g_string_new (NULL);

      for (k = 0; k < lines->len; k++)
        if (g_array_index (lines, Line, k).group == j)
          g_string_append_printf (name, "%s%s", name->len ? " " : "",
                                  g_array_index (lines, Line, k).text);

      merge_elements (editable, groups, j, g_string_free (name, FALSE));
    }

  g_free (groups);
}

/*  FALSE if there is something else around these letters. @letters: where all of
 *  them are
 */
static gboolean
fill_with_paper (Picture         *picture,
                 const GimpPaper *paper,
                 const guchar    *letters,
                 const Text      *text)
{
  gint    width  = text->area.width;
  gint    height = text->area.height;
  guchar *ring   = g_memdup2 (text->hole, (gsize) width * height);
  gint    all    = 0;
  gint    other  = 0;
  gint    x, y;

  grow (ring, width, height, 4);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gsize i  = (gsize) y * width + x;
        gint  px = text->area.x + x;
        gint  py = text->area.y + y;

        if (ring[i] && ! letters[(gsize) py * picture->width + px])
          {
            all++;
            other += gimp_paper_differs (paper, px, py, at (picture, px, py)) == 2;
          }
      }

  g_free (ring);

  if (other > all / 500)
    return FALSE;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      if (text->hole[(gsize) y * width + x])
        gimp_paper_fill (paper, text->area.x + x, text->area.y + y,
                         at (picture, text->area.x + x, text->area.y + y));

  return TRUE;
}

/*  A very large letter is not seen as a text in the whole picture. What has one color
 *  is read again, alone and smaller.
 */
static void
read_elements (GimpEditable    *editable,
               const GimpPaper *paper)
{
  GList *used = NULL;
  gint   i;

  for (i = 0; i < editable->texts->len; i++)
    {
      const Text *text = g_ptr_array_index (editable->texts, i);

      if (! g_list_find (used, text->font))
        used = g_list_append (used, text->font);
    }

  for (i = 0; i < editable->elements->len && ! canceled (editable); i++)
    {
      Element       *element = g_ptr_array_index (editable->elements, i);
      Picture        whole   = editable->picture;
      Picture        alone;
      gint           pad     = MAX (element->area.width, element->area.height) * 3 / 4;
      gfloat        *pixels;
      gfloat         behind[4];
      gdouble        sum[3]  = { 0.0, };
      gint           count   = 0;
      gint           same    = 0;
      GimpTextLine   line    = { 0, };
      GeglBuffer    *buffer;
      GeglBuffer    *small;
      gdouble        scale;
      gsize          n       = (gsize) element->area.width * element->area.height;
      gsize          k;
      gint           x, y, c;

      if (element->name || element->area.height < 40 ||
          n > 0.5 * editable->width * editable->height)
        continue;

      pixels = g_new (gfloat, n * 4);
      gegl_buffer_get (element->pixels, NULL, 1.0, babl_format ("R'G'B'A float"),
                       pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (k = 0; k < n; k++)
        if (pixels[4 * k + 3] > 0.9f)
          {
            for (c = 0; c < 3; c++)
              sum[c] += pixels[4 * k + c];
            count++;
          }

      for (k = 0; k < n && count; k++)
        if (pixels[4 * k + 3] > 0.9f)
          same += (fabs (pixels[4 * k]     - sum[0] / count) < 0.10 &&
                   fabs (pixels[4 * k + 1] - sum[1] / count) < 0.10 &&
                   fabs (pixels[4 * k + 2] - sum[2] / count) < 0.10);

      g_debug ("element %d: %d x %d, %.2f of it has one color", i,
               element->area.width, element->area.height,
               (gdouble) same / MAX (count, 1));

      if (count < 200 || same < 0.8 * count)
        {
          g_free (pixels);
          continue;
        }

      gimp_paper_get (paper, element->area.x + element->area.width  / 2,
                      element->area.y + element->area.height / 2, behind);

      alone.width  = element->area.width  + 2 * pad;
      alone.height = element->area.height + 2 * pad;
      alone.pixels = g_new (gfloat, (gsize) alone.width * alone.height * 4);

      for (k = 0; k < (gsize) alone.width * alone.height; k++)
        {
          for (c = 0; c < 3; c++)
            alone.pixels[4 * k + c] = behind[c];
          alone.pixels[4 * k + 3] = 1.0f;
        }
      for (y = 0; y < element->area.height; y++)
        for (x = 0; x < element->area.width; x++)
          {
            const gfloat *p = pixels + 4 * ((gsize) y * element->area.width + x);
            gfloat       *q = at (&alone, pad + x, pad + y);

            for (c = 0; c < 3; c++)
              q[c] = p[c] * p[3] + behind[c] * (1.0f - p[3]);
          }
      g_free (pixels);

      scale  = MIN (1.0, 90.0 / element->area.height);
      buffer = picture_to_buffer (&alone);
      small  = gegl_buffer_new (GEGL_RECTANGLE (0, 0,
                                                MAX (1, alone.width  * scale),
                                                MAX (1, alone.height * scale)),
                                babl_format ("R'G'B'A float"));
      pixels = g_new (gfloat, (gsize) gegl_buffer_get_width (small) *
                              gegl_buffer_get_height (small) * 4);
      gegl_buffer_get (buffer, gegl_buffer_get_extent (small), scale,
                       babl_format ("R'G'B'A float"), pixels,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
      gegl_buffer_set (small, NULL, 0, babl_format ("R'G'B'A float"), pixels,
                       GEGL_AUTO_ROWSTRIDE);
      g_free (pixels);

      line.x      = alone.width  * scale / 2.0;
      line.y      = alone.height * scale / 2.0;
      line.height = (element->area.height + 8) * scale * 1.15;
      /*  a letter without room around it is not seen  */
      line.width  = alone.width * scale;
      line.angle  = 0.0;

      if (gimp_text_finder_read (small, &line))
        {
          g_debug ("element %d says '%s', %.2f", i, line.text, line.confidence);

          /*  a ring is no O: there has to be something that can only be read  */
          if (line.confidence > 0.7 &&
              strspn (line.text, "oO0QcCDIiLl1JUVTX|/\\-_=~.,:;*+'\"()<>") < strlen (line.text))
            {
              Text    *text;
              gdouble  alike;

              line.x      = alone.width  / 2.0;
              line.y      = alone.height / 2.0;
              line.width  = element->area.width  + 8;
              line.height = element->area.height + 8;

              editable->picture = alone;
              text = look_at_text (editable, &line, &used, NULL, &alike);
              editable->picture = whole;

              /*  many things look a little like some letter  */
              if (text && alike < MIN_ALIKE_LARGE)
                g_clear_pointer (&text, text_free);

              if (text)
                {
                  text->x += element->area.x - pad;
                  text->y += element->area.y - pad;
                  g_clear_pointer (&text->hole, g_free);
                  g_ptr_array_add (editable->texts, text);
                  g_ptr_array_remove_index (editable->elements, i--);
                }
            }
        }

      g_object_unref (small);
      g_object_unref (buffer);
      g_free (line.text);
      g_free (alone.pixels);
    }

  g_list_free (used);
}

static gpointer
get_ready_in_thread (gpointer model)
{
  gimp_photo_filler_prepare (model);
  g_free (model);

  return NULL;
}

/*  It takes seconds, and is often not needed: nobody waits for it at the end  */
static void
get_ready (const gchar *model)
{
  if (model)
    g_thread_unref (g_thread_new ("take-apart", get_ready_in_thread,
                                  g_strdup (model)));
}

static void
look (GimpEditable *editable)
{
  Picture    *picture = &editable->picture;
  gsize       n       = (gsize) picture->width * picture->height;
  GeglBuffer *flat    = picture_to_buffer (picture);
  GPtrArray  *lines   = gimp_text_finder_find (flat);
  GeglBuffer *reduced = NULL;
  guchar     *later   = g_new0 (guchar, n);
  GimpPaper  *paper;
  GPtrArray  *written = g_ptr_array_new ();
  GArray     *alike   = g_array_new (FALSE, FALSE, sizeof (gdouble));
  GList      *used    = NULL;
  gint        i;

  g_object_unref (flat);
  set_percent (editable, 12);

  for (i = 0; i < lines->len && ! canceled (editable); i++)
    {
      GimpTextLine *line = g_ptr_array_index (lines, i);
      Text         *text;
      gdouble       score;

      g_debug ("read '%s', %.2f", line->text, line->confidence);

      if (line->confidence < (g_utf8_strlen (line->text, -1) >
                              (editable->any_font ? 2 : 1) ? MIN_CONFIDENCE : 0.85))
        continue;

      text = look_at_text (editable, line, &used, NULL, &score);

      if (! text)
        {
          gdouble angle  = gimp_deg_to_rad (line->angle);
          gdouble half_x = (fabs (line->width  * cos (angle)) +
                            fabs (line->height * sin (angle))) / 2.0;
          gdouble half_y = (fabs (line->width  * sin (angle)) +
                            fabs (line->height * cos (angle))) / 2.0;
          Line    unread;

          unread.area.x      = line->x - half_x;
          unread.area.y      = line->y - half_y;
          unread.area.width  = 2.0 * half_x;
          unread.area.height = 2.0 * half_y;
          unread.text        = g_strdup (line->text);
          unread.group       = editable->unread->len;

          g_array_append_val (editable->unread, unread);
        }
      else
        {
          g_ptr_array_add (editable->texts, text);
          g_ptr_array_add (written, line);
          g_array_append_val (alike, score);
        }

      set_percent (editable, 12 + 18.0 * (i + 1) / lines->len);
    }

  if (editable->any_font)
    agree_on_fonts (editable, written, alike);

  for (i = 0; i < editable->texts->len; i++)
    {
      const Text *text = g_ptr_array_index (editable->texts, i);
      gint        x, y;

      for (y = 0; y < text->area.height; y++)
        for (x = 0; x < text->area.width; x++)
          if (text->hole[(gsize) y * text->area.width + x])
            later[(gsize) (text->area.y + y) * picture->width +
                  text->area.x + x] = 1;
    }

  g_array_unref (alike);
  g_ptr_array_unref (written);
  g_ptr_array_unref (lines);
  g_list_free (used);

  if (canceled (editable))
    {
      g_free (later);
      return;
    }

  paper = gimp_paper_find (picture->pixels, later, picture->width, picture->height);

  /*  where the texts were  */
  {
    guchar *letters = later;

    later = g_new0 (guchar, n);

    for (i = 0; i < editable->texts->len; i++)
      {
        Text *text = g_ptr_array_index (editable->texts, i);

        if (! (paper && fill_with_paper (picture, paper, letters, text)))
          fill_or_wait (picture, text->hole, &text->area, later);

        g_clear_pointer (&text->hole, g_free);
      }

    g_free (letters);
  }

  if (! paper && gimp_object_finder_is_available ())
    get_ready (editable->fill_model);

  draw_holes (editable, later);
  if (paper)
    snap_to_paper (picture, paper, later);
  g_free (later);
  set_percent (editable, 40);

  if (gimp_object_finder_is_available () && ! canceled (editable))
    {
      flat    = picture_to_buffer (picture);
      reduced = gimp_object_finder_reduce (flat);
      g_object_unref (flat);
    }

  if (paper && ! canceled (editable))
    {
      GPtrArray *pieces = find_pieces (editable, paper);
      guchar    *where  = reduced ? where_to_split (editable, reduced, pieces) : NULL;

      if (where)
        {
          GPtrArray *guesses;

          get_ready (editable->fill_model);

          guesses = find_things (editable, reduced, where, 40, 65);
          drop_whole_pieces (editable, guesses, pieces);

          if (guesses->len)
            {
              cut_things (editable, reduced, guesses, paper, 65, 95);

              g_ptr_array_unref (pieces);
              pieces = find_pieces (editable, paper);
              forget_invented (editable, paper, pieces);
            }

          g_ptr_array_unref (guesses);
          g_free (where);
        }

      for (i = 0; i < pieces->len; i++)
        {
          Element *piece = g_ptr_array_index (pieces, i);
          gint     x, y;

          if (piece->scenery)
            {
              element_free (piece);
              continue;
            }

          keep_old (picture, piece);

          for (y = 0; y < piece->area.height; y++)
            for (x = 0; x < piece->area.width; x++)
              if (piece->hole[(gsize) y * piece->area.width + x])
                gimp_paper_fill (paper, piece->area.x + x, piece->area.y + y,
                                 at (picture, piece->area.x + x, piece->area.y + y));

          cut_element (picture, piece);

          /*  a speck is from the photo, not from the design  */
          if (editable->any_font && piece->size < 0.0003 * n)
            element_free (piece);
          else
            g_ptr_array_add (editable->elements, piece);
        }

      g_ptr_array_set_free_func (pieces, NULL);
      g_ptr_array_unref (pieces);
    }
  else if (reduced && ! canceled (editable))
    {
      GPtrArray *guesses = find_things (editable, reduced, NULL, 40, 65);

      cut_things (editable, reduced, guesses, NULL, 65, 95);
      g_ptr_array_unref (guesses);
    }

  if (! canceled (editable))
    {
      keep_scraps_together (editable);
      keep_letters_together (editable);
    }

  /*  one clean color is better to change than the grain of a photo  */
  if (paper && editable->any_font && ! canceled (editable))
    {
      gint x, y;

      read_elements (editable, paper);
      agree_on_colors (editable, paper);

      for (y = 0; y < picture->height; y++)
        for (x = 0; x < picture->width; x++)
          if (gimp_paper_differs (paper, x, y, at (picture, x, y)) < 2)
            gimp_paper_get (paper, x, y, at (picture, x, y));
    }

  if (! canceled (editable))
    editable->background = picture_to_buffer (picture);

  gimp_paper_free (paper);
  g_clear_object (&reduced);


  set_percent (editable, 100);
}

static void
line_clear (Line *line)
{
  g_free (line->text);
}

/*  only what is needed for apply()  */
static void
stop_looking (GimpEditable *editable)
{
  g_clear_pointer (&editable->picture.pixels, g_free);
  g_clear_pointer (&editable->matcher,        gimp_font_matcher_free);
  g_clear_pointer (&editable->fill_model,     g_free);
  g_clear_pointer (&editable->invented,       g_free);
  g_clear_pointer (&editable->unread,         g_array_unref);
  editable->percent = NULL;
  editable->async   = NULL;
}

/*  In the main thread. NULL if there is not enough memory  */
static GimpEditable *
editable_new (GimpImage   *image,
              const gchar *fill_model,
              gboolean     any_font,
              gint        *percent)
{
  GimpEditable *editable = g_new0 (GimpEditable, 1);
  GimpPickable *pickable = GIMP_PICKABLE (gimp_image_get_projection (image));

  editable->width    = editable->picture.width  = gimp_image_get_width  (image);
  editable->height   = editable->picture.height = gimp_image_get_height (image);
  editable->texts    = g_ptr_array_new_with_free_func ((GDestroyNotify) text_free);
  editable->elements = g_ptr_array_new_with_free_func ((GDestroyNotify) element_free);
  editable->percent  = percent;
  editable->any_font = any_font;
  editable->unread   = g_array_new (FALSE, FALSE, sizeof (Line));
  g_array_set_clear_func (editable->unread, (GDestroyNotify) line_clear);

  editable->picture.pixels =
    g_try_new (gfloat, (gsize) editable->width * editable->height * 4);

  if (! editable->picture.pixels)
    {
      gimp_editable_free (editable);
      return NULL;
    }

  if (fill_model && gimp_photo_filler_is_supported ())
    editable->fill_model = g_strdup (fill_model);

  gimp_pickable_flush (pickable);
  gegl_buffer_get (gimp_pickable_get_buffer (pickable),
                   GEGL_RECTANGLE (0, 0, editable->width, editable->height),
                   1.0, babl_format ("R'G'B'A float"), editable->picture.pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  gimp_data_factory_data_wait (image->gimp->font_factory);

  /*  a template has to look the same on other computers, which only have our fonts  */
  {
    gchar *folder = any_font ? g_build_filename (gimp_data_directory (), "fonts", NULL) : NULL;

    editable->matcher =
      gimp_font_matcher_new (gimp_data_factory_get_container (image->gimp->font_factory),
                             folder);
    g_free (folder);
  }

  return editable;
}

static void
look_in_thread (GimpAsync    *async,
                GimpEditable *editable)
{
  editable->async = async;
  look (editable);
  stop_looking (editable);

  if (gimp_async_is_canceled (async))
    {
      gimp_editable_free (editable);
      gimp_async_abort (async);
    }
  else
    {
      gimp_async_finish_full (async, editable, (GDestroyNotify) gimp_editable_free);
    }
}

/*  A layer whose letters are exactly where they were  */
static GimpLayer *
make_text (GimpImage   *image,
           GimpContext *context,
           const Text  *found)
{
  GimpLayer     *layer = NULL;
  GeglColor     *color = gegl_color_new (NULL);
  GeglRectangle  ink;
  gdouble        space = found->space;
  gint           n     = g_utf8_strlen (found->text, -1);
  gint           pass;

  gegl_color_set_pixel (color, babl_format ("R'G'B'A float"), found->rgb);

  for (pass = 0; pass < 2; pass++)
    {
      GimpText  *text = g_object_new (GIMP_TYPE_TEXT,
                                      "text",           found->text,
                                      "font",           found->font,
                                      "font-size",      found->size,
                                      "font-size-unit", gimp_unit_pixel (),
                                      "letter-spacing", space,
                                      "color",          color,
                                      NULL);

      g_clear_object (&layer);
      layer = gimp_text_layer_new (image, text);
      g_object_unref (text);

      if (! layer || ! get_layer_letters (layer, &ink))
        {
          g_clear_object (&layer);
          break;
        }

      /*  a text layer rounds the place of each letter  */
      if (n < 2 || abs (found->width - ink.width) <= 1)
        break;

      space += (gdouble) (found->width - ink.width) / (n - 1);
    }

  g_object_unref (color);

  if (layer)
    {
      gimp_item_set_offset (GIMP_ITEM (layer),
                            RINT (found->x - ink.width  / 2.0) - ink.x,
                            RINT (found->y - ink.height / 2.0) - ink.y);
      gimp_layer_set_composite_space (layer, GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR,
                                      FALSE);
      gimp_image_add_layer (image, layer, NULL, 0, TRUE);

      if (found->angle != 0.0)
        {
          GimpMatrix3 matrix;

          gimp_matrix3_identity (&matrix);
          gimp_matrix3_translate (&matrix, -found->x, -found->y);
          gimp_matrix3_rotate (&matrix, gimp_deg_to_rad (found->angle));
          gimp_matrix3_translate (&matrix, found->x, found->y);
          gimp_item_transform (GIMP_ITEM (layer), context, &matrix,
                               GIMP_TRANSFORM_FORWARD, GIMP_INTERPOLATION_CUBIC,
                               GIMP_TRANSFORM_RESIZE_ADJUST, NULL);
        }
    }

  return layer;
}


/*  public functions  */

void
gimp_editable_free (GimpEditable *editable)
{
  if (editable)
    {
      stop_looking (editable);
      g_ptr_array_unref (editable->texts);
      g_ptr_array_unref (editable->elements);
      g_clear_object (&editable->background);
      g_free (editable);
    }
}

/**
 * gimp_editable_look_async:
 * @image:      the flat picture
 * @fill_model: the file of the network that draws what is behind something, or %NULL
 * @any_font:   write each text again, also if the font is only similar, and make a
 *              plain background clean. Else everything looks as before
 * @percent:    gets how far it is. It must stay there until this has ended
 *
 * Looks for the texts and the elements in @image, which is not changed.
 *
 * Returns: (transfer full) (nullable): gives a #GimpEditable, or %NULL if there is
 *          not enough memory.
 **/
GimpAsync *
gimp_editable_look_async (GimpImage   *image,
                          const gchar *fill_model,
                          gboolean     any_font,
                          gint        *percent)
{
  GimpEditable *editable;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  editable = editable_new (image, fill_model, any_font, percent);

  if (! editable)
    return NULL;

  return gimp_parallel_run_async_independent ((GimpRunAsyncFunc) look_in_thread,
                                              editable);
}

/**
 * gimp_editable_apply:
 * @editable: what gimp_editable_look_async() has found
 * @image:    where it was found
 * @context:  the context
 * @result:   gets what there is now
 *
 * Puts everything on layers of its own, in one step to undo.
 *
 * Returns: %FALSE if there was nothing to take out, or @image has another size now.
 **/
gboolean
gimp_editable_apply (GimpEditable       *editable,
                     GimpImage          *image,
                     GimpContext        *context,
                     GimpEditableResult *result)
{
  GList *hidden;
  GList *list;
  gint   i;

  g_return_val_if_fail (editable != NULL, FALSE);
  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), FALSE);
  g_return_val_if_fail (result != NULL, FALSE);

  memset (result, 0, sizeof (GimpEditableResult));

  if (! editable->background                             ||
      editable->texts->len + editable->elements->len == 0 ||
      gimp_image_get_width  (image) != editable->width   ||
      gimp_image_get_height (image) != editable->height)
    return FALSE;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Make Editable"));

  gimp_image_make_rgb (image);

  hidden = g_list_copy (gimp_image_get_layer_iter (image));

  /*  the first line is on top  */
  for (i = (gint) editable->texts->len - 1; i >= 0; i--)
    if (make_text (image, context, g_ptr_array_index (editable->texts, i)))
      result->n_texts++;

  for (i = 0; i < editable->elements->len; i++)
    {
      const Element *element = g_ptr_array_index (editable->elements, i);
      GimpLayer     *layer;
      gchar         *name;

      /* TRANSLATORS: a thing in a picture, which is on its own layer now  */
      name  = (element->name ? g_strdup (element->name) :
               g_strdup_printf (_("Element %d"), result->n_elements + 1));
      layer = gimp_layer_new (image, element->area.width, element->area.height,
                              gimp_image_get_layer_format (image, TRUE),
                              name, GIMP_OPACITY_OPAQUE,
                              gimp_image_get_default_new_layer_mode (image));
      g_free (name);

      /*  the soft edges are mixed like this in most pictures  */
      gimp_layer_set_composite_space (layer, GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR,
                                      FALSE);
      gimp_item_set_offset (GIMP_ITEM (layer), element->area.x, element->area.y);
      gimp_gegl_buffer_copy (element->pixels, NULL, GEGL_ABYSS_NONE,
                             gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL);
      gimp_image_add_layer (image, layer, NULL,
                            result->n_texts + result->n_elements, TRUE);
      result->n_elements++;
    }

  result->background =
    gimp_layer_new (image, editable->width, editable->height,
                    gimp_image_get_layer_format (image, TRUE),
                    _("Background"), GIMP_OPACITY_OPAQUE,
                    gimp_image_get_default_new_layer_mode (image));
  gimp_gegl_buffer_copy (editable->background, NULL, GEGL_ABYSS_NONE,
                         gimp_drawable_get_buffer (GIMP_DRAWABLE (result->background)),
                         NULL);
  gimp_image_add_layer (image, result->background, NULL,
                        result->n_texts + result->n_elements, TRUE);

  /*  so that only what is on it gets moved  */
  gimp_item_set_lock_position (GIMP_ITEM (result->background), TRUE, FALSE);

  for (list = hidden; list; list = g_list_next (list))
    gimp_item_set_visible (list->data, FALSE, TRUE);

  gimp_image_undo_group_end (image);

  g_list_free (hidden);

  return TRUE;
}

/*  Both at once, for tests. It takes long  */
gboolean
gimp_image_make_editable (GimpImage          *image,
                          GimpContext        *context,
                          const gchar        *fill_model,
                          gboolean            any_font,
                          GimpEditableResult *result)
{
  GimpEditable *editable;
  GimpAsync    *async;
  gboolean      done;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), FALSE);
  g_return_val_if_fail (result != NULL, FALSE);

  memset (result, 0, sizeof (GimpEditableResult));

  editable = editable_new (image, fill_model, any_font, NULL);

  if (! editable)
    return FALSE;

  async           = gimp_async_new ();
  editable->async = async;

  look (editable);

  editable->async = NULL;
  gimp_async_abort (async);
  g_object_unref (async);

  done = gimp_editable_apply (editable, image, context, result);
  gimp_editable_free (editable);

  return done;
}
