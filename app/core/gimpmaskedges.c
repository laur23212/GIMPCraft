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

/* gimpmaskedges.c — Makes the edges of a selection rounder, softer or harder.
 *
 * exports: gimp_mask_edges_adjust(), gimp_mask_edges_keep_place()
 * used_by: app/dialogs/refine-edge-dialog.c, app/tests/test-mask-edges.c
 * rules:   runs on the main thread for each preview: keep it fast
 *          a small preview has to look like the result: sizes are not rounded
 *          nothing pulls the edges away from the border of the mask
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | refine-edge | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-gegl-apply-operation.h"

#include "gimpmaskedges.h"


#define SMOOTH_TO_BLUR 0.5     /*  bumps of this size go away  */
#define MAX_GAIN       1000.0  /*  as good as a hard edge      */


static GeglBuffer *
new_mask (GeglBuffer *mask)
{
  return gegl_buffer_new (gegl_buffer_get_extent (mask),
                          babl_format ("Y float"));
}

/*  Makes the edge @gain times as steep, and keeps its middle where it is  */
static void
steepen (GeglBuffer *mask,
         gdouble     gain)
{
  GeglBufferIterator *iter;

  iter = gegl_buffer_iterator_new (mask, NULL, 0, babl_format ("Y float"),
                                   GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 1);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat *v = iter->items[0].data;

      for (gint i = 0; i < iter->length; i++)
        v[i] = CLAMP ((v[i] - 0.5f) * (gfloat) gain + 0.5f, 0.0f, 1.0f);
    }
}

/*  Moves the edge by whole pixels  */
static GeglBuffer *
shift_by (GeglBuffer *mask,
          gint        pixels)
{
  GeglBuffer *result;

  if (pixels == 0)
    return g_object_ref (mask);

  result = new_mask (mask);

  if (pixels > 0)
    gimp_gegl_apply_grow (mask, NULL, NULL, result, NULL, pixels, pixels);
  else
    gimp_gegl_apply_shrink (mask, NULL, NULL, result, NULL, -pixels, -pixels,
                            TRUE);

  return result;
}

static GeglBuffer *
shift (GeglBuffer *mask,
       gdouble     pixels)
{
  const gint    whole = floor (pixels);
  const gfloat  part  = pixels - whole;
  GeglBuffer   *result;
  GeglBuffer   *next;

  result = shift_by (mask, whole);

  if (part < 0.01f)
    return result;

  /*  between two pixels, a mix of both puts the edge in between  */
  next = shift_by (mask, whole + 1);

  if (result == mask)
    {
      g_object_unref (result);
      result = gegl_buffer_dup (mask);
    }

    {
      GeglBufferIterator *iter;

      iter = gegl_buffer_iterator_new (result, NULL, 0, babl_format ("Y float"),
                                       GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 2);
      gegl_buffer_iterator_add (iter, next, NULL, 0, babl_format ("Y float"),
                                GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

      while (gegl_buffer_iterator_next (iter))
        {
          gfloat       *a = iter->items[0].data;
          const gfloat *b = iter->items[1].data;

          for (gint i = 0; i < iter->length; i++)
            a[i] += part * (b[i] - a[i]);
        }
    }

  g_object_unref (next);

  return result;
}


/*  public functions  */

/**
 * gimp_mask_edges_adjust:
 * @mask:  a mask, which stays as it is
 * @edges: what to do
 * @scale: the size of @mask, compared to the image which @edges is meant for
 *
 * Returns: (transfer full): the mask with changed edges
 **/
GeglBuffer *
gimp_mask_edges_adjust (GeglBuffer          *mask,
                        const GimpMaskEdges *edges,
                        gdouble              scale)
{
  GeglBuffer *result;

  g_return_val_if_fail (GEGL_IS_BUFFER (mask), NULL);
  g_return_val_if_fail (edges != NULL, NULL);

  if (edges->smooth   <= 0.0 && edges->feather <= 0.0 &&
      edges->contrast <= 0.0 && edges->shift   == 0.0)
    return g_object_ref (mask);

  /*  copies of buffers share what is not changed  */
  result = gegl_buffer_dup (mask);

  if (edges->smooth > 0.0)
    {
      const gdouble  blur    = edges->smooth * SMOOTH_TO_BLUR * scale;
      GeglBuffer    *blurred = new_mask (mask);

      gimp_gegl_apply_gaussian_blur (result, NULL, NULL, blurred, NULL,
                                     blur, blur, GAUSSIAN_BLUR_ABYSS_CLAMP);
      g_object_unref (result);
      result = blurred;

      /*  a straight edge is one pixel wide again then  */
      steepen (result, MAX (1.0, blur * sqrt (2.0 * G_PI)));
    }

  if (edges->feather > 0.0)
    {
      GeglBuffer *blurred = new_mask (mask);

      gimp_gegl_apply_feather (result, NULL, NULL, blurred, NULL,
                               edges->feather * scale, edges->feather * scale,
                               TRUE);
      g_object_unref (result);
      result = blurred;
    }

  if (edges->contrast > 0.0)
    steepen (result, 1.0 / MAX (1.0 - edges->contrast, 1.0 / MAX_GAIN));

  if (edges->shift != 0.0)
    {
      GeglBuffer *shifted = shift (result, edges->shift * scale);

      g_object_unref (result);
      result = shifted;
    }

  return result;
}

/**
 * gimp_mask_edges_keep_place:
 * @edges: what to do
 *
 * Returns: whether the softness of the edges still tells about how much of each
 *          pixel belongs to the subject. It does not if the user made them soft,
 *          or moved them.
 **/
gboolean
gimp_mask_edges_keep_place (const GimpMaskEdges *edges)
{
  g_return_val_if_fail (edges != NULL, FALSE);

  return edges->feather <= 0.0 && edges->shift == 0.0;
}
