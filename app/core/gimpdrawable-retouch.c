/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpdrawable-retouch.c
 * Copyright (C) 2026 GIMPCraft contributors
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

#include "config.h"

#include <math.h>
#include <string.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"

#include "core-types.h"

#include "gegl/gimp-gegl-loops.h"
#include "gegl/gimp-gegl-utils.h"

#include "gimpchannel.h"
#include "gimpcontainer.h"
#include "gimpdrawable.h"
#include "gimpdrawable-retouch.h"
#include "gimpdrawablemodundo.h"
#include "gimpdrawableundo.h"
#include "gimpimage.h"
#include "gimpimage-undo.h"
#include "gimpinpaint.h"
#include "operations/gimpportrait.h"
#include "gimpitempropundo.h"
#include "gimplayer.h"
#include "gimplist.h"
#include "gimppickable.h"
#include "gimppickable-contiguous-region.h"
#include "gimpundostack.h"


#define HOLE_THRESHOLD     0.15f
#define MIN_MARGIN         48
#define MAX_MARGIN         600
#define MIN_RED_SPOT       5
#define HISTORY_SOURCE_KEY "gimp-history-brush-source"


/*  private functions  */

static const Babl *
get_blend_format (GimpDrawable *drawable)
{
  return babl_format_with_space ("R'aG'aB'aA float",
                                 gimp_drawable_get_format (drawable));
}

/* The selection inside of @rect, which is in drawable coordinates. Without a
 * selection, everything is selected.
 */
static gfloat *
get_selection (GimpDrawable        *drawable,
               const GeglRectangle *rect)
{
  GimpImage   *image     = gimp_item_get_image (GIMP_ITEM (drawable));
  GimpChannel *selection = gimp_image_get_mask (image);
  gsize        n         = (gsize) rect->width * rect->height;
  gfloat      *result    = g_new (gfloat, n);

  if (GIMP_DRAWABLE (selection) == drawable || gimp_channel_is_empty (selection))
    {
      gsize i;

      for (i = 0; i < n; i++)
        result[i] = 1.0f;
    }
  else
    {
      gint off_x, off_y;

      gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);

      gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (selection)),
                       GEGL_RECTANGLE (rect->x + off_x, rect->y + off_y,
                                       rect->width, rect->height),
                       1.0, babl_format ("Y float"), result,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
    }

  return result;
}

static void
clip_to_drawable (GimpDrawable  *drawable,
                  GeglRectangle *rect)
{
  gegl_rectangle_intersect (rect, rect,
                            GEGL_RECTANGLE (0, 0,
                                            gimp_item_get_width  (GIMP_ITEM (drawable)),
                                            gimp_item_get_height (GIMP_ITEM (drawable))));
}

/* Mixes @pixels into the drawable where @opacity is nonzero, and leaves all
 * other pixels exactly as they are.
 */
static void
write_pixels (GimpDrawable        *drawable,
              const GeglRectangle *rect,
              const gfloat        *pixels,
              const gfloat        *opacity)
{
  GeglBuffer        *buffer = gimp_drawable_get_buffer (drawable);
  const Babl        *blend  = get_blend_format (drawable);
  const Babl        *plain  = babl_format_with_space ("R'G'B'A float",
                                                      gimp_drawable_get_format (drawable));
  const Babl        *fish   = babl_fish (blend, plain);
  GimpComponentMask  affect = gimp_drawable_get_active_mask (drawable);
  gfloat            *row    = g_new (gfloat, rect->width * 4);
  gfloat            *mixed  = g_new (gfloat, rect->width * 4);
  gfloat            *old    = g_new (gfloat, rect->width * 4);
  gint               x, y, i, k;

  for (y = 0; y < rect->height; y++)
    {
      const gfloat *o = opacity + (gsize) y * rect->width;
      const gfloat *p = pixels  + (gsize) y * rect->width * 4;

      for (x = 0; x < rect->width; x++)
        {
          GeglRectangle run;
          gint          start = x;

          if (o[x] <= 0.0f)
            continue;

          while (x < rect->width && o[x] > 0.0f)
            x++;

          run = *GEGL_RECTANGLE (rect->x + start, rect->y + y, x - start, 1);

          gegl_buffer_get (buffer, &run, 1.0, blend, row,
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

          for (i = 0; i < run.width; i++)
            for (k = 0; k < 4; k++)
              row[i * 4 + k] += (o[start + i] *
                                 (p[(start + i) * 4 + k] - row[i * 4 + k]));

          babl_process (fish, row, mixed, run.width);

          if (affect != GIMP_COMPONENT_MASK_ALL)
            {
              gegl_buffer_get (buffer, &run, 1.0, plain, old,
                               GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

              for (i = 0; i < run.width; i++)
                for (k = 0; k < 4; k++)
                  if (! (affect & (1 << k)))
                    mixed[i * 4 + k] = old[i * 4 + k];
            }

          gegl_buffer_set (buffer, &run, 0, plain, mixed, GEGL_AUTO_ROWSTRIDE);
        }
    }

  g_free (old);
  g_free (mixed);
  g_free (row);

  gimp_drawable_update (drawable,
                        rect->x, rect->y, rect->width, rect->height);
}

static void
push_pixels_undo (GimpDrawable        *drawable,
                  const GeglRectangle *rect,
                  const gchar         *undo_desc)
{
  gimp_drawable_push_undo (drawable, undo_desc, NULL,
                           rect->x, rect->y, rect->width, rect->height);
}

/* Blends @src, which covers @rect, into the drawable where @selection is
 * nonzero.
 */
static void
blend_pixels (GimpDrawable        *drawable,
              const GeglRectangle *rect,
              const gfloat        *src,
              const gfloat        *selection,
              gdouble              adaptation,
              const gchar         *undo_desc)
{
  gsize   n      = (gsize) rect->width * rect->height;
  gfloat *pixels = g_new (gfloat, n * 4);
  guchar *hole   = g_new (guchar, n);
  gsize   i;

  gegl_buffer_get (gimp_drawable_get_buffer (drawable), rect, 1.0,
                   get_blend_format (drawable), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < n; i++)
    hole[i] = selection[i] > 0.0f;

  gimp_inpaint_blend (pixels, src, hole, rect->width, rect->height,
                      adaptation);

  push_pixels_undo (drawable, rect, undo_desc);
  write_pixels (drawable, rect, pixels, selection);

  g_free (hole);
  g_free (pixels);
}


/*  public functions  */

/**
 * gimp_drawable_inpaint:
 * @drawable:     the drawable to change
 * @mask:         (nullable): what to replace, in drawable coordinates. %NULL
 *                replaces the selection
 * @bounds:       the area of the drawable in which @mask is not empty
 * @src_buffer:   (nullable): take the surroundings from this buffer, instead of
 *                from the drawable
 * @src_offset_x: position of the drawable in @src_buffer
 * @src_offset_y: position of the drawable in @src_buffer
 * @search_far:   look for matching texture in a large area
 * @push_undo:    whether to push an undo step
 * @undo_desc:    description of the undo step
 *
 * Replaces an area by texture that continues its surroundings.
 *
 * Returns: %TRUE if the drawable was changed.
 */
gboolean
gimp_drawable_inpaint (GimpDrawable        *drawable,
                       GeglBuffer          *mask,
                       const GeglRectangle *bounds,
                       GeglBuffer          *src_buffer,
                       gint                 src_offset_x,
                       gint                 src_offset_y,
                       gboolean             search_far,
                       gboolean             push_undo,
                       const gchar         *undo_desc)
{
  GeglRectangle  target;
  GeglRectangle  rect;
  gfloat        *pixels;
  gfloat        *opacity;
  guchar        *hole;
  gint           margin;
  gint           x1 = G_MAXINT, y1 = G_MAXINT, x2 = -1, y2 = -1;
  gint           x, y;
  gsize          n;

  g_return_val_if_fail (GIMP_IS_DRAWABLE (drawable), FALSE);
  g_return_val_if_fail (bounds != NULL, FALSE);

  target = *bounds;
  clip_to_drawable (drawable, &target);

  if (gegl_rectangle_is_empty (&target))
    return FALSE;

  margin = MAX (target.width, target.height) * (search_far ? 1.5 : 0.75);
  margin = CLAMP (margin, search_far ? 2 * MIN_MARGIN : MIN_MARGIN, MAX_MARGIN);

  rect = *GEGL_RECTANGLE (target.x - margin, target.y - margin,
                          target.width  + 2 * margin,
                          target.height + 2 * margin);
  clip_to_drawable (drawable, &rect);

  n       = (gsize) rect.width * rect.height;
  opacity = get_selection (drawable, &rect);
  hole    = g_new0 (guchar, n);

  if (mask)
    {
      gfloat *coverage = g_new (gfloat, n);
      gsize   i;

      gegl_buffer_get (mask, &rect, 1.0, babl_format ("Y float"), coverage,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (i = 0; i < n; i++)
        if (coverage[i] <= HOLE_THRESHOLD)
          opacity[i] = 0.0f;

      g_free (coverage);
    }

  for (y = 0; y < rect.height; y++)
    for (x = 0; x < rect.width; x++)
      {
        gsize o = (gsize) y * rect.width + x;

        if (! gegl_rectangle_contains (&target,
                                       GEGL_RECTANGLE (rect.x + x, rect.y + y,
                                                       1, 1)))
          opacity[o] = 0.0f;

        if (opacity[o] > 0.0f)
          {
            hole[o] = TRUE;

            x1 = MIN (x1, x);
            y1 = MIN (y1, y);
            x2 = MAX (x2, x);
            y2 = MAX (y2, y);
          }
      }

  /*  nothing to do, or nothing to learn from  */
  if (x2 < 0 || memchr (hole, FALSE, n) == NULL)
    {
      g_free (hole);
      g_free (opacity);

      return FALSE;
    }

  pixels = g_new (gfloat, n * 4);

  if (src_buffer)
    gegl_buffer_get (src_buffer,
                     GEGL_RECTANGLE (rect.x + src_offset_x,
                                     rect.y + src_offset_y,
                                     rect.width, rect.height),
                     1.0, get_blend_format (drawable), pixels,
                     GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  else
    gegl_buffer_get (gimp_drawable_get_buffer (drawable), &rect,
                     1.0, get_blend_format (drawable), pixels,
                     GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  gimp_inpaint_fill (pixels, hole, rect.width, rect.height, 3,
                     rect.x * 31 + rect.y);

  if (push_undo)
    push_pixels_undo (drawable,
                      GEGL_RECTANGLE (rect.x + x1, rect.y + y1,
                                      x2 - x1 + 1, y2 - y1 + 1),
                      undo_desc);

  write_pixels (drawable, &rect, pixels, opacity);

  g_free (pixels);
  g_free (hole);
  g_free (opacity);

  return TRUE;
}

/**
 * gimp_drawable_erase_shadow:
 * @drawable:  the drawable to change
 * @mask:      (nullable): what was painted over, in drawable coordinates. %NULL
 *             is the selection
 * @bounds:    the area of the drawable in which @mask is not empty
 * @rest:      it was erased already, only what is left of it goes away
 * @push_undo: whether to push an undo step
 * @undo_desc: description of the undo step
 *
 * Makes a place as bright as its surroundings and keeps what is there, like the
 * texture of a wall. The same as unshade() in android/engine/fix.c.
 *
 * Returns: %TRUE if the drawable was changed.
 */
gboolean
gimp_drawable_erase_shadow (GimpDrawable        *drawable,
                            GeglBuffer          *mask,
                            const GeglRectangle *bounds,
                            gboolean             rest,
                            gboolean             push_undo,
                            const gchar         *undo_desc)
{
  GeglRectangle  rect;
  GeglRectangle  area;
  const Babl    *format;
  gfloat        *pixels;
  gfloat        *opacity;
  gfloat        *plane, *a, *b, *tmp, *light;
  guchar        *hole;
  gint          *count;
  gint           margin, reduce, w, h, x, y, c;
  gsize          n, i;
  gboolean       changed = FALSE;

  g_return_val_if_fail (GIMP_IS_DRAWABLE (drawable), FALSE);
  g_return_val_if_fail (mask == NULL || GEGL_IS_BUFFER (mask), FALSE);
  g_return_val_if_fail (bounds != NULL, FALSE);

  rect = *bounds;
  clip_to_drawable (drawable, &rect);

  if (gegl_rectangle_is_empty (&rect))
    return FALSE;

  margin = MAX (rect.width, rect.height) / 4 + 8;
  area   = *GEGL_RECTANGLE (rect.x - margin, rect.y - margin,
                            rect.width  + 2 * margin,
                            rect.height + 2 * margin);
  clip_to_drawable (drawable, &area);

  format  = babl_format_with_space ("R'G'B'A float",
                                    gimp_drawable_get_format (drawable));
  pixels  = g_new (gfloat, 4 * (gsize) area.width * area.height);
  opacity = g_new0 (gfloat, (gsize) area.width * area.height);

  gegl_buffer_get (gimp_drawable_get_buffer (drawable), &area, 1.0, format,
                   pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  if (mask)
    {
      gegl_buffer_get (mask, &area, 1.0, babl_format ("Y float"), opacity,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
    }
  else
    {
      g_free (opacity);
      opacity = get_selection (drawable, &area);
    }

  /*  light is the same factor for all colors, so everything is a logarithm. The
   *  light changes slowly, a small copy is enough for it
   */
  for (i = 0; i < (gsize) area.width * area.height; i++)
    opacity[i] = MIN (1.0f, 1.7f * opacity[i]);   /*  brushes are soft  */

  reduce = MAX (1, MAX (area.width, area.height) / 640);
  w      = (area.width  + reduce - 1) / reduce;
  h      = (area.height + reduce - 1) / reduce;
  n      = (gsize) w * h;
  plane  = g_new0 (gfloat, n * 3);
  a      = g_new (gfloat, n * 3);
  b      = g_new (gfloat, n * 3);
  tmp    = g_new (gfloat, n);
  light  = g_new0 (gfloat, n * 4);
  hole   = g_new0 (guchar, n);
  count  = g_new0 (gint, n);

  for (y = 0; y < area.height; y++)
    for (x = 0; x < area.width; x++)
      {
        gsize   o = (gsize) y * area.width + x;
        gfloat *p = pixels + 4 * o;

        i = (gsize) (y / reduce) * w + x / reduce;

        for (c = 0; c < 3; c++)
          {
            p[c] = logf (CLAMP (p[c], 0.0f, 1.0f) + 0.008f);
            plane[c * n + i] += p[c];
          }
        count[i]++;

        if (opacity[o] > 0.25f)
          hole[i] = TRUE;
      }

  for (i = 0; i < n; i++)
    for (c = 0; c < 3; c++)
      plane[c * n + i] /= count[i];

  for (c = 0; c < 3; c++)
    {
      gimp_portrait_smooth (plane + c * n, a + c * n, b + c * n, tmp, w, h,
                            MAX (2, MAX (w, h) / 60), 0.08f);
      for (i = 0; i < n; i++)
        if (! hole[i])
          light[4 * i + c] = a[c * n + i] * plane[c * n + i] + b[c * n + i];
    }

  /*  A dark coat beside the shadow does not tell how bright the wall is. Only
   *  what is as bright as most of the surroundings does
   */
  {
    gint bins[256] = { 0, };
    gint all       = 0;
    gint sum       = 0;
    gint k;

    for (i = 0; i < n; i++)
      if (! hole[i])
        {
          bins[(gint) CLAMP ((light[4 * i + 1] + 5.0f) * 51.0f, 0.0f, 255.0f)]++;
          all++;
        }

    for (k = 255; k > 0 && sum < all * 3 / 10; k--)
      sum += bins[k];

    for (i = 0; i < n; i++)
      if (! hole[i] && light[4 * i + 1] < k / 51.0f - 5.0f - 0.3f)
        hole[i] = TRUE;
  }

  if (memchr (hole, 0, n))
    {
      gimp_inpaint_membrane (light, hole, w, h);

      for (y = 0; y < area.height; y++)
        for (x = 0; x < area.width; x++)
          {
            gsize   o  = (gsize) y * area.width + x;
            gfloat *p  = pixels + 4 * o;
            gfloat  gx = CLAMP ((x + 0.5f) / reduce - 0.5f, 0.0f, w - 1.0f);
            gfloat  gy = CLAMP ((y + 0.5f) / reduce - 0.5f, 0.0f, h - 1.0f);
            gint    ix = (gint) gx;
            gint    iy = (gint) gy;
            gint    jx = MIN (ix + 1, w - 1);
            gint    jy = MIN (iy + 1, h - 1);

            gx -= ix;
            gy -= iy;

#define AT(q, step, offset) \
  (((q)[(gsize) (iy * w + ix) * (step) + (offset)] * (1.0f - gx) + \
    (q)[(gsize) (iy * w + jx) * (step) + (offset)] * gx) * (1.0f - gy) + \
   ((q)[(gsize) (jy * w + ix) * (step) + (offset)] * (1.0f - gx) + \
    (q)[(gsize) (jy * w + jx) * (step) + (offset)] * gx) * gy)

            {
              gfloat d[3];
              gfloat most = 0.0f;
              gfloat m;

              for (c = 0; c < 3; c++)
                {
                  gfloat low = AT (a, 1, c * n) * p[c] + AT (b, 1, c * n);

                  d[c] = CLAMP (AT (light, 4, c) - low, 0.0f, 1.9f);
                  most = MAX (most, d[c]);
                }

              /*  a shadow is not that dark, a black sleeve is  */
              m = 1.0f - (rest ? gimp_portrait_step (0.35f, 0.70f, most) :
                                 gimp_portrait_step (1.25f, 1.60f, most));

              for (c = 0; c < 3; c++)
                p[c] = CLAMP (expf (p[c] + d[c] * m) - 0.008f, 0.0f, 1.0f);
            }
#undef AT

            /*  write_pixels() mixes with what is there  */
            for (c = 0; c < 3; c++)
              p[c] *= p[3];
          }

      if (push_undo)
        push_pixels_undo (drawable, &area, undo_desc);

      write_pixels (drawable, &area, pixels, opacity);
      changed = TRUE;
    }

  g_free (count);
  g_free (hole);
  g_free (light);
  g_free (tmp);
  g_free (b);
  g_free (a);
  g_free (plane);
  g_free (opacity);
  g_free (pixels);

  return changed;
}

/**
 * gimp_drawable_paint_over:
 * @drawable:  the drawable to change
 * @pixels:    what to put over it, in drawable coordinates
 * @undo_desc: description of the undo step
 *
 * The selection does not matter.
 *
 * Returns: %TRUE if the drawable was changed.
 */
gboolean
gimp_drawable_paint_over (GimpDrawable *drawable,
                          GeglBuffer   *pixels,
                          const gchar  *undo_desc)
{
  GeglRectangle  rect;
  gfloat        *colors;
  gfloat        *opacity;
  gsize          n, i;

  g_return_val_if_fail (GIMP_IS_DRAWABLE (drawable), FALSE);
  g_return_val_if_fail (GEGL_IS_BUFFER (pixels), FALSE);

  rect = *gegl_buffer_get_extent (pixels);
  clip_to_drawable (drawable, &rect);

  if (gegl_rectangle_is_empty (&rect))
    return FALSE;

  n       = (gsize) rect.width * rect.height;
  colors  = g_new (gfloat, n * 4);
  opacity = g_new (gfloat, n);

  gegl_buffer_get (pixels, &rect, 1.0, babl_format ("R'G'B'A float"), colors,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < n; i++)
    {
      opacity[i]        = colors[4 * i + 3];
      colors[4 * i + 3] = 1.0f;
    }

  /*  the same colors in the space of the drawable  */
  babl_process (babl_fish (babl_format ("R'G'B'A float"),
                           get_blend_format (drawable)), colors, colors, n);

  push_pixels_undo (drawable, &rect, undo_desc);
  write_pixels (drawable, &rect, colors, opacity);

  g_free (opacity);
  g_free (colors);

  return TRUE;
}

/**
 * gimp_drawable_patch:
 * @drawable:       the drawable to change
 * @offset_x:       how far the selection was dragged
 * @offset_y:       how far the selection was dragged
 * @to_destination: %FALSE replaces the selected area by what is at the offset,
 *                  %TRUE copies the selected area to the offset
 * @adaptation:     how much of the patch takes on the surrounding colors
 * @undo_desc:      description of the undo step
 *
 * Returns: %TRUE if the drawable was changed.
 */
gboolean
gimp_drawable_patch (GimpDrawable *drawable,
                     gint          offset_x,
                     gint          offset_y,
                     gboolean      to_destination,
                     gdouble       adaptation,
                     const gchar  *undo_desc)
{
  GeglRectangle  rect;
  GeglRectangle  src_rect;
  GeglRectangle  sel_rect;
  gfloat        *selection;
  gfloat        *src;

  g_return_val_if_fail (GIMP_IS_DRAWABLE (drawable), FALSE);

  if (offset_x == 0 && offset_y == 0)
    return FALSE;

  if (! gimp_item_mask_intersect (GIMP_ITEM (drawable),
                                  &rect.x, &rect.y,
                                  &rect.width, &rect.height))
    return FALSE;

  /*  the pixels around the selection are needed too  */
  rect = *GEGL_RECTANGLE (rect.x - 1, rect.y - 1,
                          rect.width + 2, rect.height + 2);

  if (to_destination)
    {
      rect.x += offset_x;
      rect.y += offset_y;
    }

  clip_to_drawable (drawable, &rect);

  if (gegl_rectangle_is_empty (&rect))
    return FALSE;

  sel_rect = rect;
  src_rect = rect;

  if (to_destination)
    {
      sel_rect.x -= offset_x;
      sel_rect.y -= offset_y;
      src_rect.x -= offset_x;
      src_rect.y -= offset_y;
    }
  else
    {
      src_rect.x += offset_x;
      src_rect.y += offset_y;
    }

  selection = get_selection (drawable, &sel_rect);
  src       = g_new (gfloat, (gsize) rect.width * rect.height * 4);

  gegl_buffer_get (gimp_drawable_get_buffer (drawable), &src_rect,
                   1.0, get_blend_format (drawable), src,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  blend_pixels (drawable, &rect, src, selection, adaptation, undo_desc);

  g_free (src);
  g_free (selection);

  return TRUE;
}

/**
 * gimp_drawable_content_aware_move:
 * @drawable:      the drawable to change
 * @offset_x:      how far to move the selected pixels
 * @offset_y:      how far to move the selected pixels
 * @keep_original: %TRUE leaves the selected pixels at the old place too
 * @adaptation:    how much of the pixels takes on the surrounding colors
 * @undo_desc:     description of the undo step
 *
 * Moves the selected pixels, and fills the place they came from with texture
 * that continues its surroundings. The selection itself does not move.
 *
 * Returns: %TRUE if the drawable was changed.
 */
gboolean
gimp_drawable_content_aware_move (GimpDrawable *drawable,
                                  gint          offset_x,
                                  gint          offset_y,
                                  gboolean      keep_original,
                                  gdouble       adaptation,
                                  const gchar  *undo_desc)
{
  GeglRectangle  bounds;
  GeglRectangle  rect;
  GeglRectangle  src_rect;
  gfloat        *selection = NULL;
  gfloat        *src       = NULL;
  gboolean       changed   = FALSE;

  g_return_val_if_fail (GIMP_IS_DRAWABLE (drawable), FALSE);

  if (offset_x == 0 && offset_y == 0)
    return FALSE;

  if (! gimp_item_mask_intersect (GIMP_ITEM (drawable),
                                  &bounds.x, &bounds.y,
                                  &bounds.width, &bounds.height))
    return FALSE;

  rect = *GEGL_RECTANGLE (bounds.x + offset_x - 1, bounds.y + offset_y - 1,
                          bounds.width + 2, bounds.height + 2);
  clip_to_drawable (drawable, &rect);

  if (! gegl_rectangle_is_empty (&rect))
    {
      gint x, y;

      src_rect    = rect;
      src_rect.x -= offset_x;
      src_rect.y -= offset_y;

      selection = get_selection (drawable, &src_rect);
      src       = g_new (gfloat, (gsize) rect.width * rect.height * 4);

      gegl_buffer_get (gimp_drawable_get_buffer (drawable), &src_rect,
                       1.0, get_blend_format (drawable), src,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

      /*  there is nothing to move outside of the drawable  */
      for (y = 0; y < rect.height; y++)
        for (x = 0; x < rect.width; x++)
          if (! gegl_rectangle_contains (&bounds,
                                         GEGL_RECTANGLE (src_rect.x + x,
                                                         src_rect.y + y,
                                                         1, 1)))
            selection[(gsize) y * rect.width + x] = 0.0f;
    }

  if (! keep_original)
    changed = gimp_drawable_inpaint (drawable, NULL, &bounds, NULL, 0, 0,
                                     TRUE, TRUE, undo_desc);

  if (src)
    {
      blend_pixels (drawable, &rect, src, selection, adaptation, undo_desc);
      changed = TRUE;
    }

  g_free (src);
  g_free (selection);

  return changed;
}

/**
 * gimp_drawable_remove_red_eye:
 * @drawable:  the drawable to change
 * @area:      where to look for a red pupil
 * @seed:      (nullable): a pixel in or near the pupil
 * @threshold: how red a pixel has to be, from 0.0 to 1.0
 * @darken:    how much to darken the pupil, from 0.0 to 1.0
 * @undo_desc: description of the undo step
 *
 * Finds the red spot at @seed, or without it the largest one in @area, and
 * takes the red out of it.
 *
 * Returns: %TRUE if a red spot was found.
 */
gboolean
gimp_drawable_remove_red_eye (GimpDrawable        *drawable,
                              const GeglRectangle *area,
                              const GeglRectangle *seed,
                              gdouble              threshold,
                              gdouble              darken,
                              const gchar         *undo_desc)
{
  GeglRectangle  rect;
  gfloat        *pixels;
  gfloat        *opacity;
  gfloat        *spot;
  gint          *label;
  gint          *stack;
  gint           n_labels   = 0;
  gint           best_label = 0;
  gdouble        best_score = 0.0;
  gint           width, height;
  gint           x, y, i, j;
  gsize          n, o;

  g_return_val_if_fail (GIMP_IS_DRAWABLE (drawable), FALSE);
  g_return_val_if_fail (area != NULL, FALSE);

  rect = *area;
  clip_to_drawable (drawable, &rect);

  if (gegl_rectangle_is_empty (&rect))
    return FALSE;

  width   = rect.width;
  height  = rect.height;
  n       = (gsize) width * height;
  pixels  = g_new  (gfloat, n * 4);
  spot    = g_new0 (gfloat, n);
  label   = g_new0 (gint, n);
  stack   = g_new  (gint, n);
  opacity = get_selection (drawable, &rect);

  gegl_buffer_get (gimp_drawable_get_buffer (drawable), &rect,
                   1.0, get_blend_format (drawable), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

#define IS_RED(o)                                                          \
  (pixels[(o) * 4] > 0.15f &&                                              \
   (pixels[(o) * 4] - MAX (pixels[(o) * 4 + 1], pixels[(o) * 4 + 2])) >    \
   threshold * pixels[(o) * 4])

  for (o = 0; o < n; o++)
    {
      gint    n_stack  = 0;
      gint    size     = 0;
      gdouble distance = G_MAXDOUBLE;
      gdouble score;

      if (label[o] || ! IS_RED (o))
        continue;

      label[o]         = ++n_labels;
      stack[n_stack++] = o;

      while (n_stack > 0)
        {
          gint p = stack[--n_stack];

          size++;

          if (seed)
            {
              gdouble dx = rect.x + p % width - seed->x;
              gdouble dy = rect.y + p / width - seed->y;

              distance = MIN (distance, dx * dx + dy * dy);
            }

          for (j = -1; j <= 1; j++)
            for (i = -1; i <= 1; i++)
              {
                gint q;

                x = p % width + i;
                y = p / width + j;

                if (x < 0 || x >= width || y < 0 || y >= height)
                  continue;

                q = y * width + x;

                if (! label[q] && IS_RED (q))
                  {
                    label[q]         = n_labels;
                    stack[n_stack++] = q;
                  }
              }
        }

      /*  neither noise, nor something far from where the user pointed  */
      if (size < MIN_RED_SPOT || (seed && distance > 4.0 * size))
        continue;

      score = seed ? size / (1.0 + distance) : size;

      if (score > best_score)
        {
          best_score = score;
          best_label = n_labels;
        }
    }

#undef IS_RED

  if (best_score > 0.0)
    {
      /*  Grow the spot by a pixel and soften its edge. That also closes the
       *  small highlight in the pupil from the side of the red ring.
       */
      for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
          {
            gint count = 0;

            for (j = MAX (y - 2, 0); j <= MIN (y + 2, height - 1); j++)
              for (i = MAX (x - 2, 0); i <= MIN (x + 2, width - 1); i++)
                count += (label[j * width + i] == best_label);

            spot[y * width + x] = MIN (count / 9.0f, 1.0f);
          }

      for (o = 0; o < n; o++)
        {
          gfloat *p    = pixels + o * 4;
          gfloat  gray = (p[1] + p[2]) / 2.0f;

          opacity[o] *= spot[o];

          /*  leave pixels alone that are not red, like the highlight  */
          if (p[0] <= gray)
            {
              opacity[o] = 0.0f;
              continue;
            }

          /*  the more red there was, the more certain it is the pupil  */
          gray *= 1.0f - darken * (p[0] - gray) / p[0];

          p[0] = gray;
          p[1] = gray;
          p[2] = gray;
        }

      push_pixels_undo (drawable, &rect, undo_desc);
      write_pixels (drawable, &rect, pixels, opacity);
    }

  g_free (opacity);
  g_free (stack);
  g_free (label);
  g_free (spot);
  g_free (pixels);

  return best_score > 0.0;
}

/**
 * gimp_drawable_erase_similar:
 * @drawable:      a drawable with an alpha channel
 * @x:             the pixel to compare with
 * @y:             the pixel to compare with
 * @contiguous:    whether to erase only what is connected to the pixel
 * @antialias:     whether to smooth the edges
 * @threshold:     how different the colors can be, from 0.0 to 1.0
 * @opacity:       how much to erase, from 0.0 to 1.0
 * @sample_merged: whether to compare the colors of the whole image
 * @undo_desc:     description of the undo step
 *
 * Returns: %TRUE if the drawable was changed.
 */
gboolean
gimp_drawable_erase_similar (GimpDrawable *drawable,
                             gint          x,
                             gint          y,
                             gboolean      contiguous,
                             gboolean      antialias,
                             gdouble       threshold,
                             gdouble       opacity,
                             gboolean      sample_merged,
                             const gchar  *undo_desc)
{
  GimpImage           *image;
  GimpPickable        *pickable;
  GeglBuffer          *region = NULL;
  GeglBuffer          *buffer;
  GeglBufferIterator  *iter;
  GeglRectangle        rect;
  gfloat              *selection;
  const Babl          *format;
  gint                 off_x = 0, off_y = 0;

  g_return_val_if_fail (GIMP_IS_DRAWABLE (drawable), FALSE);
  g_return_val_if_fail (gimp_drawable_has_alpha (drawable), FALSE);

  image = gimp_item_get_image (GIMP_ITEM (drawable));

  if (sample_merged)
    {
      pickable = GIMP_PICKABLE (image);
      gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);
    }
  else
    {
      pickable = GIMP_PICKABLE (drawable);
    }

  gimp_pickable_flush (pickable);

  if (contiguous)
    {
      region = gimp_pickable_contiguous_region_by_seed (pickable,
                                                        antialias, threshold,
                                                        FALSE,
                                                        GIMP_SELECT_CRITERION_COMPOSITE,
                                                        FALSE, 0,
                                                        x + off_x, y + off_y);
    }
  else
    {
      GeglColor *color = gimp_pickable_get_color_at (pickable,
                                                     x + off_x, y + off_y);

      if (color)
        {
          region = gimp_pickable_contiguous_region_by_color (pickable,
                                                             antialias, threshold,
                                                             FALSE,
                                                             GIMP_SELECT_CRITERION_COMPOSITE,
                                                             color, NULL);
          g_object_unref (color);
        }
    }

  if (! region)
    return FALSE;

  if (! gimp_item_mask_intersect (GIMP_ITEM (drawable),
                                  &rect.x, &rect.y,
                                  &rect.width, &rect.height))
    {
      g_object_unref (region);
      return FALSE;
    }

  push_pixels_undo (drawable, &rect, undo_desc);

  selection = get_selection (drawable, &rect);
  buffer    = gimp_drawable_get_buffer (drawable);
  format    = babl_format_with_space ("R'G'B'A float",
                                      gimp_drawable_get_format (drawable));

  iter = gegl_buffer_iterator_new (buffer, &rect, 0, format,
                                   GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter, region,
                            GEGL_RECTANGLE (rect.x + off_x, rect.y + off_y,
                                            rect.width, rect.height),
                            0, babl_format ("Y float"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat       *p    = iter->items[0].data;
      const gfloat *m    = iter->items[1].data;
      GeglRectangle roi  = iter->items[0].roi;
      gint          i, j;

      for (j = 0; j < roi.height; j++)
        for (i = 0; i < roi.width; i++)
          {
            gsize o = ((gsize) (roi.y - rect.y + j) * rect.width +
                       roi.x - rect.x + i);

            p[3] *= 1.0f - *m * selection[o] * opacity;

            p += 4;
            m++;
          }
    }

  g_free (selection);
  g_object_unref (region);

  gimp_drawable_update (drawable, rect.x, rect.y, rect.width, rect.height);

  return TRUE;
}


/*  history  */

typedef struct
{
  GimpDrawable *drawable;
  GeglBuffer   *buffer;
  gint          offset_x;
  gint          offset_y;
} HistoryState;

/* Undo steps hold the pixels they replaced, and after being undone the pixels
 * to redo. So this moves the state over a step in either direction.
 */
static void
history_state_step (HistoryState *state,
                    GimpUndo     *undo)
{
  if (GIMP_IS_UNDO_STACK (undo))
    {
      GList *list;

      for (list = GIMP_LIST (GIMP_UNDO_STACK (undo)->undos)->queue->head;
           list;
           list = g_list_next (list))
        history_state_step (state, list->data);
    }
  else if (GIMP_IS_ITEM_UNDO (undo) &&
           GIMP_ITEM_UNDO (undo)->item == GIMP_ITEM (state->drawable))
    {
      if (GIMP_IS_DRAWABLE_UNDO (undo))
        {
          GimpDrawableUndo *drawable_undo = GIMP_DRAWABLE_UNDO (undo);

          gimp_gegl_buffer_copy (drawable_undo->buffer, NULL, GEGL_ABYSS_NONE,
                                 state->buffer,
                                 GEGL_RECTANGLE (drawable_undo->x,
                                                 drawable_undo->y, 0, 0));
        }
      else if (GIMP_IS_DRAWABLE_MOD_UNDO (undo))
        {
          GimpDrawableModUndo *mod_undo = GIMP_DRAWABLE_MOD_UNDO (undo);

          g_object_unref (state->buffer);

          state->buffer   = gimp_gegl_buffer_dup (mod_undo->buffer, NULL);
          state->offset_x = mod_undo->offset_x;
          state->offset_y = mod_undo->offset_y;
        }
      else if (GIMP_IS_ITEM_PROP_UNDO (undo) &&
               undo->undo_type == GIMP_UNDO_ITEM_DISPLACE)
        {
          state->offset_x = GIMP_ITEM_PROP_UNDO (undo)->offset_x;
          state->offset_y = GIMP_ITEM_PROP_UNDO (undo)->offset_y;
        }
    }
}

static void
history_source_free (gpointer data)
{
  g_weak_ref_clear (data);
  g_free (data);
}

static GimpUndo *
history_source_get (GimpImage *image)
{
  GWeakRef *ref = g_object_get_data (G_OBJECT (image), HISTORY_SOURCE_KEY);

  return ref ? g_weak_ref_get (ref) : NULL;
}

/**
 * gimp_image_mark_history_source:
 * @image: an image
 *
 * Remembers the current state of the image, for
 * gimp_drawable_get_history_state().
 */
void
gimp_image_mark_history_source (GimpImage *image)
{
  GimpUndo *undo;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  undo = gimp_undo_stack_peek (gimp_image_get_undo_stack (image));

  if (undo)
    {
      GWeakRef *ref = g_new0 (GWeakRef, 1);

      g_weak_ref_init (ref, undo);

      g_object_set_data_full (G_OBJECT (image), HISTORY_SOURCE_KEY, ref,
                              history_source_free);
    }
  else
    {
      g_object_set_data (G_OBJECT (image), HISTORY_SOURCE_KEY, NULL);
    }
}

/**
 * gimp_image_has_history_source:
 * @image: an image
 *
 * Returns: %TRUE if the state that was marked is still in the undo history.
 */
gboolean
gimp_image_has_history_source (GimpImage *image)
{
  GimpUndo *undo;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  undo = history_source_get (image);

  if (undo)
    g_object_unref (undo);

  return undo != NULL;
}

/**
 * gimp_drawable_get_history_state:
 * @drawable: a drawable
 * @marked:   use the state marked by gimp_image_mark_history_source(), if it
 *            still exists, otherwise use the oldest state
 * @offset_x: (out): position of the drawable in the image at that time
 * @offset_y: (out): position of the drawable in the image at that time
 *
 * Returns: (transfer full): the pixels of @drawable at an earlier or later
 *          point in the undo history.
 */
GeglBuffer *
gimp_drawable_get_history_state (GimpDrawable *drawable,
                                 gboolean      marked,
                                 gint         *offset_x,
                                 gint         *offset_y)
{
  GimpImage     *image;
  GimpUndo      *source = NULL;
  GimpContainer *undos;
  GimpContainer *redos;
  GList         *list;
  HistoryState   state;

  g_return_val_if_fail (GIMP_IS_DRAWABLE (drawable), NULL);
  g_return_val_if_fail (offset_x != NULL && offset_y != NULL, NULL);

  image = gimp_item_get_image (GIMP_ITEM (drawable));
  undos = gimp_image_get_undo_stack (image)->undos;
  redos = gimp_image_get_redo_stack (image)->undos;

  state.drawable = drawable;
  state.buffer   = gimp_gegl_buffer_dup (gimp_drawable_get_buffer (drawable),
                                         NULL);
  gimp_item_get_offset (GIMP_ITEM (drawable),
                        &state.offset_x, &state.offset_y);

  if (marked)
    source = history_source_get (image);

  if (source && gimp_container_have (redos, GIMP_OBJECT (source)))
    {
      for (list = GIMP_LIST (redos)->queue->head; list; list = g_list_next (list))
        {
          history_state_step (&state, list->data);

          if (list->data == (gpointer) source)
            break;
        }
    }
  else
    {
      for (list = GIMP_LIST (undos)->queue->head; list; list = g_list_next (list))
        {
          if (list->data == (gpointer) source)
            break;

          history_state_step (&state, list->data);
        }
    }

  g_clear_object (&source);

  *offset_x = state.offset_x;
  *offset_y = state.offset_y;

  return state.buffer;
}
