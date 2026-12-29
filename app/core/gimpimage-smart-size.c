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

/* gimpimage-smart-size.c — Another shape for a photo, without squashed people.
 *
 * exports: see gimpimage-smart-size.h
 * used_by: see gimpimage-smart-size.h
 * related: app/core/gimpimage-faces.c — finds the faces
 * rules:   Every column and every row of the photo gets one width of its own.
 *          So straight lines that go up or across stay straight, which they
 *          don't when single seams are cut out. One step to undo.
 */

#include "config.h"

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpadjustmentlayer.h"
#include "gimpchannel.h"
#include "gimpcontext.h"
#include "gimpdrawable.h"
#include "gimpgrouplayer.h"
#include "gimpimage.h"
#include "gimpimage-crop.h"
#include "gimpimage-faces.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-resize.h"
#include "gimpimage-smart-size.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayermask.h"

#include "gimp-intl.h"


#define SMALL_SIZE  480     /*  the photo is examined in this size           */
#define PROTECTED   60.0    /*  the weight of people, others have about 1    */
#define SHRINK_MOST 0.30    /*  what is empty does not get narrower ...      */
#define GROW_MOST   3.5     /*  ... or wider than this, as long as it can be */
#define EMPTY_LEAST 0.6     /*  the same for a shape, where edges can go too */
#define EMPTY_MOST  1.9
#define N_SPLITS    16
#define STRIP       64

#define FOREHEAD    10      /*  points of the face  */
#define CHIN        152
#define FACE_LEFT   234
#define FACE_RIGHT  454


/*  one of the two directions  */
typedef struct
{
  gint     n;               /*  pixels of the small photo          */
  gint     length;          /*  pixels of the image                */
  gdouble *weights;
  gdouble *protect;         /*  how much of it are people, 0 to 1  */
  gdouble *widths;          /*  the result, 1.0 is as before       */
  gdouble *places;          /*  n + 1 of them, in the new image    */
  gdouble  first, last;     /*  must not be cut off, in the image  */
} Axis;

typedef struct
{
  gint    start;
  gint    n;
  gfloat *weights;
} Taps;


static void
axis_init (Axis *axis,
           gint  n,
           gint  length)
{
  axis->n       = n;
  axis->length  = length;
  axis->weights = g_new0 (gdouble, n);
  axis->protect = g_new0 (gdouble, n);
  axis->widths  = g_new0 (gdouble, n);
  axis->places  = g_new0 (gdouble, n + 1);
  axis->first   = length;
  axis->last    = 0.0;
}

static void
axis_clear (Axis *axis)
{
  g_free (axis->weights);
  g_free (axis->protect);
  g_free (axis->widths);
  g_free (axis->places);
}

static void
axis_protect (Axis    *axis,
              gdouble  from,       /*  pixels of the image  */
              gdouble  to)
{
  gdouble scale = (gdouble) axis->n / axis->length;
  gint    first = CLAMP ((gint) floor (from * scale), 0, axis->n);
  gint    last  = CLAMP ((gint) ceil  (to   * scale), 0, axis->n);
  gint    i;

  for (i = first; i < last; i++)
    axis->protect[i] = 1.0;
}

static void
axis_keep (Axis    *axis,
           gdouble  from,
           gdouble  to)
{
  axis->first = MIN (axis->first, MAX (from, 0.0));
  axis->last  = MAX (axis->last,  MIN (to, axis->length));
}

static void
smooth (gdouble *values,
        gint     n,
        gint     radius)
{
  gdouble *copy = g_new (gdouble, n);
  gint     pass, i, j;

  for (pass = 0; pass < 2; pass++)
    {
      memcpy (copy, values, n * sizeof (gdouble));

      for (i = 0; i < n; i++)
        {
          gdouble sum = 0.0;

          for (j = -radius; j <= radius; j++)
            sum += copy[CLAMP (i + j, 0, n - 1)];

          values[i] = sum / (2 * radius + 1);
        }
    }

  g_free (copy);
}

static void
axis_finish (Axis *axis)
{
  gint     radius = MAX (1, axis->n / 80);
  gdouble *keep   = g_memdup2 (axis->protect, axis->n * sizeof (gdouble));
  gdouble  sum    = 0.0;
  gint     i;

  smooth (axis->weights, axis->n, radius);
  smooth (axis->protect, axis->n, radius);

  for (i = 0; i < axis->n; i++)
    sum += axis->weights[i] / axis->n;

  for (i = 0; i < axis->n; i++)
    {
      axis->protect[i] = MAX (axis->protect[i], keep[i]);
      axis->weights[i] = (0.15 + axis->weights[i] / MAX (sum, 1e-6) +
                          PROTECTED * axis->protect[i]);
    }

  g_free (keep);
}

/*  Gives every part a width, so that the least important ones change most.
 *  Returns how bad it is.
 */
static gdouble
axis_solve (Axis    *axis,
            gdouble  ratio,
            gdouble  low,
            gdouble  high)
{
  gdouble total  = ratio * axis->n;
  gdouble a, b;
  gdouble cost   = 0.0;
  gdouble sum    = 0.0;
  gint    i, j;

  /*  more than it can do, then everything takes its part  */
  if (ratio < low * 1.05)
    low = ratio / 1.05;
  if (ratio > high / 1.05)
    high = ratio * 1.05;

  a = - 1.0;
  b =   1.0;
  for (i = 0; i < axis->n; i++)
    {
      a = MIN (a, (low  - 1.0) * axis->weights[i]);
      b = MAX (b, (high - 1.0) * axis->weights[i]);
    }

  for (j = 0; j < 60; j++)
    {
      gdouble middle = (a + b) / 2.0;

      sum = 0.0;
      for (i = 0; i < axis->n; i++)
        {
          axis->widths[i] = CLAMP (1.0 + middle / axis->weights[i], low, high);
          sum += axis->widths[i];
        }

      if (sum < total)
        a = middle;
      else
        b = middle;
    }

  for (i = 0; i < axis->n; i++)
    {
      axis->widths[i] *= total / sum;
      cost += axis->weights[i] * SQR (log (axis->widths[i]));
    }

  return cost / axis->n;
}

/*  How far it can go while people stay exactly as they are  */
static gdouble
axis_get_limit (Axis    *axis,
                gdouble  empty)
{
  gdouble sum = 0.0;
  gint    i;

  for (i = 0; i < axis->n; i++)
    sum += (axis->protect[i] > 0.02) ? 1.0 : empty;

  return sum / axis->n;
}

/*  How wide the people are now  */
static gdouble
axis_get_protected (Axis *axis)
{
  gdouble sum     = 0.0;
  gdouble weights = 0.0;
  gint    i;

  for (i = 0; i < axis->n; i++)
    {
      sum     += axis->protect[i] * axis->widths[i];
      weights += axis->protect[i];
    }

  return weights > 0.0 ? sum / weights : 1.0;
}

static void
axis_set_length (Axis *axis,
                 gint  length)
{
  gdouble sum = 0.0;
  gint    i;

  for (i = 0; i < axis->n; i++)
    sum += axis->widths[i];

  axis->places[0] = 0.0;
  for (i = 0; i < axis->n; i++)
    axis->places[i + 1] = (axis->places[i] + axis->widths[i] * length / sum);
}

/*  From the old image to the new one, also outside of it  */
static gdouble
axis_forward (Axis    *axis,
              gdouble  place)
{
  gdouble p = place * axis->n / axis->length;
  gint    i = CLAMP ((gint) floor (p), 0, axis->n - 1);

  return axis->places[i] + (p - i) * (axis->places[i + 1] - axis->places[i]);
}

static gdouble
axis_backward (Axis    *axis,
               gdouble  place,
               gint    *near)
{
  gint i = *near;

  while (i < axis->n - 1 && place > axis->places[i + 1]) i++;
  while (i > 0           && place < axis->places[i])     i--;

  *near = i;

  return ((i + (place - axis->places[i]) / (axis->places[i + 1] - axis->places[i])) *
          axis->length / axis->n);
}

/*  Where a part of @wanted pixels starts, so that nothing important is missing.
 *  It gets larger if there is no such place.
 */
static gint
axis_get_cut (Axis *axis,
              gint  length,
              gint *wanted)
{
  gdouble first = 0.0;
  gdouble last  = length;
  gdouble start;

  if (axis->last > axis->first)
    {
      first = MAX (axis_forward (axis, axis->first), 0.0);
      last  = MIN (axis_forward (axis, axis->last),  length);

      *wanted = CLAMP ((gint) ceil (last - first), *wanted, length);
    }

  start = (first + last - *wanted) / 2.0;

  return CLAMP ((gint) RINT (start), 0, length - *wanted);
}

/*  Looks where the photo is busy, and where there are people  */
static void
examine (GimpImage *image,
         Axis      *columns,
         Axis      *rows)
{
  GeglBuffer *photo  = gimp_image_render_photo (image);
  GimpChannel *selection = gimp_image_get_mask (image);
  gint        width  = gimp_image_get_width  (image);
  gint        height = gimp_image_get_height (image);
  gdouble     scale  = MIN (1.0, (gdouble) SMALL_SIZE / MAX (width, height));
  gint        w      = MAX (8, (gint) (width  * scale));
  gint        h      = MAX (8, (gint) (height * scale));
  gfloat     *pixels = g_new0 (gfloat, w * h * 3);
  gint        n_faces;
  gint        x, y, i;

  axis_init (columns, w, width);
  axis_init (rows,    h, height);

  scale = MIN ((gdouble) w / width, (gdouble) h / height);
  gegl_buffer_get (photo, GEGL_RECTANGLE (0, 0, w, h), scale,
                   babl_format ("R'G'B' float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
  g_object_unref (photo);

  for (y = 0; y < h - 1; y++)
    for (x = 0; x < w - 1; x++)
      {
        const gfloat *p      = pixels + (y * w + x) * 3;
        gdouble       across = 0.0;
        gdouble       down   = 0.0;

        for (i = 0; i < 3; i++)
          {
            across += fabs (p[3 + i]     - p[i]);
            down   += fabs (p[3 * w + i] - p[i]);
          }

        /*  what is squashed in one direction shows most in lines that go in
         *  the other one
         */
        columns->weights[x] += across + 0.3 * down;
        rows->weights[y]    += down   + 0.3 * across;
      }

  g_free (pixels);

  columns->weights[w - 1] = columns->weights[w - 2];
  rows->weights[h - 1]    = rows->weights[h - 2];

  /*  what was selected is the most important  */
  if (! gimp_channel_is_empty (selection))
    {
      gint sx, sy, sw, sh;

      if (gimp_item_bounds (GIMP_ITEM (selection), &sx, &sy, &sw, &sh))
        {
          axis_protect (columns, sx, sx + sw);
          axis_protect (rows,    sy, sy + sh);
          axis_keep    (columns, sx, sx + sw);
          axis_keep    (rows,    sy, sy + sh);
        }
    }
  else
    {
      n_faces = gimp_image_get_n_faces (image);

      for (i = 0; i < n_faces; i++)
        {
          const GimpFace *face = gimp_image_get_face (image, i);
          gdouble         size;
          gdouble         middle_x;
          gdouble         top;

          if (! face)
            continue;

          size = MAX (hypot (face->points[CHIN][0] - face->points[FOREHEAD][0],
                             face->points[CHIN][1] - face->points[FOREHEAD][1]),
                      hypot (face->points[FACE_RIGHT][0] -
                             face->points[FACE_LEFT][0],
                             face->points[FACE_RIGHT][1] -
                             face->points[FACE_LEFT][1]));

          middle_x = (face->points[CHIN][0] + face->points[FOREHEAD][0]) / 2.0;
          top      = MIN (face->points[CHIN][1], face->points[FOREHEAD][1]);

          /*  the shoulders and arms, and all of the body below the head  */
          axis_protect (columns, middle_x - 1.6 * size, middle_x + 1.6 * size);
          axis_protect (rows,    top - 0.5 * size, top + 8.5 * size);

          /*  a shoulder can be cut off, a face can't  */
          axis_keep (columns, middle_x - 0.95 * size, middle_x + 0.95 * size);
          axis_keep (rows,    top - 0.4 * size,       top + 1.7 * size);
        }
    }

  axis_finish (columns);
  axis_finish (rows);
}

/*  How @ratio, which is wider or narrower than now, is best shared by the two
 *  directions
 */
static gdouble
share (Axis    *columns,
       Axis    *rows,
       gdouble  ratio,
       gdouble  low,
       gdouble  high)
{
  gdouble best      = 1.0;
  gdouble best_cost = G_MAXDOUBLE;
  gint    i;

  for (i = 0; i <= N_SPLITS; i++)
    {
      gdouble across = pow (ratio, (gdouble) i / N_SPLITS);
      gdouble cost   = (axis_solve (columns, across,         low, high) +
                        axis_solve (rows,    across / ratio, low, high));

      if (cost < best_cost)
        {
          best_cost = cost;
          best      = across;
        }
    }

  axis_solve (columns, best,         low, high);
  axis_solve (rows,    best / ratio, low, high);

  return best;
}

static inline gdouble
cubic (gdouble x)
{
  x = fabs (x);

  if (x < 1.0)
    return ((1.5 * x - 2.5) * x) * x + 1.0;
  else if (x < 2.0)
    return ((-0.5 * x + 2.5) * x - 4.0) * x + 2.0;

  return 0.0;
}

/*  Of what pixels of the old layer each of the new one is made  */
static Taps *
get_taps (Axis *axis,
          gint  old_start,
          gint  old_length,
          gint  new_start,
          gint  new_length)
{
  Taps *taps = g_new0 (Taps, new_length);
  gint  near = 0;
  gint  i, j;

  for (i = 0; i < new_length; i++)
    {
      gdouble from   = axis_backward (axis, new_start + i,       &near) - old_start;
      gdouble to     = axis_backward (axis, new_start + i + 1.0, &near) - old_start;
      gdouble middle = (from + to) / 2.0 - 0.5;
      gdouble wide   = MAX (1.0, to - from);
      gdouble sum    = 0.0;
      gint    first  = (gint) ceil  (middle - 2.0 * wide);
      gint    last   = (gint) floor (middle + 2.0 * wide);

      taps[i].start   = first;
      taps[i].n       = last - first + 1;
      taps[i].weights = g_new (gfloat, taps[i].n);

      for (j = 0; j < taps[i].n; j++)
        {
          taps[i].weights[j] = cubic ((first + j - middle) / wide);
          sum += taps[i].weights[j];
        }
      for (j = 0; j < taps[i].n; j++)
        taps[i].weights[j] /= sum;
    }

  return taps;
}

static void
free_taps (Taps *taps,
           gint  n)
{
  gint i;

  for (i = 0; i < n; i++)
    g_free (taps[i].weights);

  g_free (taps);
}

static inline void
add_taps (const Taps   *taps,
          const gfloat *src,
          gint          length,
          gint          step,
          gint          n_components,
          gfloat       *dest)
{
  gint j, c;

  for (c = 0; c < n_components; c++)
    dest[c] = 0.0f;

  for (j = 0; j < taps->n; j++)
    {
      const gfloat *p = src + (gsize) CLAMP (taps->start + j, 0, length - 1) * step;

      for (c = 0; c < n_components; c++)
        dest[c] += p[c] * taps->weights[j];
    }

  for (c = 0; c < n_components; c++)
    dest[c] = MAX (dest[c], 0.0f);
}

/*  Returns the pixels in the new shape. @new_rect is set to their place  */
static GeglBuffer *
warp (GimpDrawable        *drawable,
      const GeglRectangle *old_rect,
      const GeglRectangle *new_rect,
      Axis                *columns,
      Axis                *rows)
{
  GeglBuffer *src = gimp_drawable_get_buffer (drawable);
  GeglBuffer *half;
  GeglBuffer *dest;
  const Babl *format;
  Taps       *taps;
  gfloat     *in;
  gfloat     *out;
  gint        n;
  gint        i, x, y;

  if (GIMP_IS_CHANNEL (drawable))
    {
      format = babl_format ("Y float");
      n      = 1;
    }
  else
    {
      format = babl_format_with_space ("R'aG'aB'aA float",
                                       gimp_drawable_get_format (drawable));
      n      = 4;
    }

  half = gegl_buffer_new (GEGL_RECTANGLE (0, 0, new_rect->width, old_rect->height),
                          format);
  dest = gegl_buffer_new (GEGL_RECTANGLE (0, 0, new_rect->width, new_rect->height),
                          gimp_drawable_get_format (drawable));

  taps = get_taps (columns, old_rect->x, old_rect->width,
                   new_rect->x, new_rect->width);
  in   = g_new (gfloat, (gsize) old_rect->width * STRIP * n);
  out  = g_new (gfloat, (gsize) new_rect->width * STRIP * n);

  for (y = 0; y < old_rect->height; y += STRIP)
    {
      gint lines = MIN (STRIP, old_rect->height - y);

      gegl_buffer_get (src, GEGL_RECTANGLE (0, y, old_rect->width, lines), 1.0,
                       format, in, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (i = 0; i < lines; i++)
        for (x = 0; x < new_rect->width; x++)
          add_taps (&taps[x], in + (gsize) i * old_rect->width * n,
                    old_rect->width, n, n,
                    out + ((gsize) i * new_rect->width + x) * n);

      gegl_buffer_set (half, GEGL_RECTANGLE (0, y, new_rect->width, lines), 0,
                       format, out, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (in);
  g_free (out);
  free_taps (taps, new_rect->width);

  taps = get_taps (rows, old_rect->y, old_rect->height,
                   new_rect->y, new_rect->height);
  in   = g_new (gfloat, (gsize) old_rect->height * STRIP * n);
  out  = g_new (gfloat, (gsize) new_rect->height * STRIP * n);

  for (x = 0; x < new_rect->width; x += STRIP)
    {
      gint wide = MIN (STRIP, new_rect->width - x);

      gegl_buffer_get (half, GEGL_RECTANGLE (x, 0, wide, old_rect->height), 1.0,
                       format, in, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (y = 0; y < new_rect->height; y++)
        for (i = 0; i < wide; i++)
          add_taps (&taps[y], in + i * n, old_rect->height, wide * n, n,
                    out + ((gsize) y * wide + i) * n);

      gegl_buffer_set (dest, GEGL_RECTANGLE (x, 0, wide, new_rect->height), 0,
                       format, out, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (in);
  g_free (out);
  free_taps (taps, new_rect->height);
  g_object_unref (half);

  return dest;
}

/*  Texts, stickers and small pictures only move  */
static gboolean
is_small (GimpImage *image,
          GimpLayer *layer)
{
  GimpItem *item = GIMP_ITEM (layer);

  if (GIMP_IS_ADJUSTMENT_LAYER (layer))
    return FALSE;

  if (gimp_item_is_rasterizable (item) && ! gimp_item_is_rasterized (item))
    return TRUE;

  return (gimp_item_get_width  (item) < gimp_image_get_width  (image) * 0.9 &&
          gimp_item_get_height (item) < gimp_image_get_height (image) * 0.9);
}

static void
change_layer (GimpImage   *image,
              GimpContext *context,
              GimpLayer   *layer,
              Axis        *columns,
              Axis        *rows,
              gdouble      scale)
{
  GimpItem      *item = GIMP_ITEM (layer);
  GimpLayerMask *mask = gimp_layer_get_mask (layer);
  GeglBuffer    *pixels      = NULL;
  GeglBuffer    *mask_pixels = NULL;
  GeglRectangle  old_rect;
  GeglRectangle  new_rect;

  gimp_item_get_offset (item, &old_rect.x, &old_rect.y);
  old_rect.width  = gimp_item_get_width  (item);
  old_rect.height = gimp_item_get_height (item);

  if (is_small (image, layer))
    {
      gdouble x = axis_forward (columns, old_rect.x + old_rect.width  / 2.0);
      gdouble y = axis_forward (rows,    old_rect.y + old_rect.height / 2.0);

      if (fabs (scale - 1.0) > 0.005)
        {
          new_rect.width  = MAX (1, (gint) RINT (old_rect.width  * scale));
          new_rect.height = MAX (1, (gint) RINT (old_rect.height * scale));

          gimp_item_scale (item, new_rect.width, new_rect.height,
                           (gint) RINT (x - new_rect.width  / 2.0),
                           (gint) RINT (y - new_rect.height / 2.0),
                           GIMP_INTERPOLATION_NOHALO, NULL);
        }
      else
        {
          gimp_item_translate (item,
                               RINT (x - old_rect.width  / 2.0) - old_rect.x,
                               RINT (y - old_rect.height / 2.0) - old_rect.y,
                               TRUE);
        }

      return;
    }

  new_rect.x      = (gint) RINT (axis_forward (columns, old_rect.x));
  new_rect.y      = (gint) RINT (axis_forward (rows,    old_rect.y));
  new_rect.width  = MAX (1, (gint) RINT (axis_forward (columns, old_rect.x +
                                                       old_rect.width))  - new_rect.x);
  new_rect.height = MAX (1, (gint) RINT (axis_forward (rows, old_rect.y +
                                                       old_rect.height)) - new_rect.y);

  if (! GIMP_IS_ADJUSTMENT_LAYER (layer))
    pixels = warp (GIMP_DRAWABLE (layer), &old_rect, &new_rect, columns, rows);
  if (mask)
    mask_pixels = warp (GIMP_DRAWABLE (mask), &old_rect, &new_rect, columns, rows);

  gimp_item_resize (item, context, GIMP_FILL_TRANSPARENT,
                    new_rect.width, new_rect.height,
                    old_rect.x - new_rect.x, old_rect.y - new_rect.y);

  if (pixels)
    {
      gimp_drawable_set_buffer_full (GIMP_DRAWABLE (layer), TRUE, NULL, pixels,
                                     GEGL_RECTANGLE (new_rect.x, new_rect.y, 0, 0),
                                     TRUE);
      g_object_unref (pixels);
    }

  if (mask_pixels)
    {
      gimp_drawable_set_buffer_full (GIMP_DRAWABLE (mask), TRUE, NULL, mask_pixels,
                                     GEGL_RECTANGLE (new_rect.x, new_rect.y, 0, 0),
                                     TRUE);
      g_object_unref (mask_pixels);
    }
}

static void
change (GimpImage   *image,
        GimpContext *context,
        Axis        *columns,
        Axis        *rows,
        gint         width,
        gint         height,
        gdouble      scale)
{
  GList *layers;
  GList *list;

  axis_set_length (columns, width);
  axis_set_length (rows,    height);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_RESIZE,
                               C_("undo-type", "Resize Without Squashing"));

  gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

  layers = gimp_image_get_layer_list (image);

  for (list = layers; list; list = g_list_next (list))
    if (GIMP_IS_ADJUSTMENT_LAYER (list->data) ||
        ! GIMP_IS_GROUP_LAYER (list->data))
      change_layer (image, context, list->data, columns, rows, scale);

  g_list_free (layers);

  gimp_image_resize (image, context, width, height, 0, 0, NULL);

  gimp_image_undo_group_end (image);
}


/*  public functions  */

void
gimp_image_smart_shape (GimpImage   *image,
                        GimpContext *context,
                        gint         ratio_width,
                        gint         ratio_height)
{
  Axis    columns;
  Axis    rows;
  gdouble shape;
  gdouble ratio;
  gdouble across;
  gint    width;
  gint    height;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (ratio_width > 0 && ratio_height > 0);

  width  = gimp_image_get_width  (image);
  height = gimp_image_get_height (image);
  shape  = (gdouble) ratio_width / ratio_height;
  ratio  = shape / ((gdouble) width / height);

  if (fabs (ratio - 1.0) * MAX (width, height) < 1.0)
    return;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_RESIZE,
                               C_("undo-type", "Resize Without Squashing"));

  examine (image, &columns, &rows);

  /*  as far as the empty places allow it  */
  if (ratio < 1.0)
    ratio = MAX (ratio, (axis_get_limit (&columns, EMPTY_LEAST) /
                         axis_get_limit (&rows,    EMPTY_MOST)));
  else
    ratio = MIN (ratio, (axis_get_limit (&columns, EMPTY_MOST) /
                         axis_get_limit (&rows,    EMPTY_LEAST)));

  across = share (&columns, &rows, ratio, EMPTY_LEAST, EMPTY_MOST);
  width  = MAX (1, (gint) RINT (width  * across));
  height = MAX (1, (gint) RINT (height * across / ratio));

  change (image, context, &columns, &rows, width, height, 1.0);

  /*  then the edges are cut off, but not through a face  */
  if (fabs (width / shape - height) >= 1.0)
    {
      gint crop_width  = MIN (width,  (gint) RINT (height * shape));
      gint crop_height = MIN (height, (gint) RINT (width  / shape));
      gint first_x     = 0;
      gint first_y     = 0;

      if (crop_width < width)
        first_x = axis_get_cut (&columns, width, &crop_width);
      if (crop_height < height)
        first_y = axis_get_cut (&rows, height, &crop_height);

      gimp_image_crop (image, context, GIMP_FILL_TRANSPARENT,
                       first_x, first_y, crop_width, crop_height, TRUE);

      /*  and what is still missing is a blurred edge  */
      if (fabs (crop_width / shape - crop_height) >= 1.5)
        gimp_image_fit_shape (image, context, ratio_width, ratio_height);
    }

  gimp_image_undo_group_end (image);

  axis_clear (&columns);
  axis_clear (&rows);
}

gdouble
gimp_image_smart_size (GimpImage   *image,
                       GimpContext *context,
                       gint         width,
                       gint         height)
{
  Axis    columns;
  Axis    rows;
  gdouble across_ratio;
  gdouble ratio;
  gdouble across;
  gdouble kept;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), 1.0);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), 1.0);
  g_return_val_if_fail (width > 0 && height > 0, 1.0);

  across_ratio = (gdouble) width / gimp_image_get_width (image);
  ratio        = (across_ratio /
                  ((gdouble) height / gimp_image_get_height (image)));

  examine (image, &columns, &rows);
  across = share (&columns, &rows, ratio, SHRINK_MOST, GROW_MOST);

  kept = axis_get_protected (&columns) / axis_get_protected (&rows);
  kept = MIN (kept, 1.0 / kept);

  change (image, context, &columns, &rows, width, height, across_ratio / across);

  axis_clear (&columns);
  axis_clear (&rows);

  return kept;
}
