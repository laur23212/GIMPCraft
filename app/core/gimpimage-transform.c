/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpimage-transform.c
 * Copyright (C) 2019 Ell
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

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "path/gimppath.h"
#include "path/gimpvectorlayer.h"

#include "gimp.h"
#include "gimp-transform-resize.h"
#include "gimp-transform-utils.h"
#include "gimpchannel.h"
#include "gimpcontext.h"
#include "gimpguide.h"
#include "gimpimage.h"
#include "gimpimage-guides.h"
#include "gimpimage-marks.h"
#include "gimpimage-sample-points.h"
#include "gimpimage-transform.h"
#include "gimpimage-undo.h"
#include "gimpimage-undo-push.h"
#include "gimpimage-crop.h"
#include "gimpimage-resize.h"
#include "gimpitem.h"
#include "gimpobjectqueue.h"
#include "gimpprogress.h"
#include "gimpgrouplayer.h"
#include "gimplayer.h"
#include "gimplayermask.h"
#include "gimprasterizable.h"
#include "gimpsamplepoint.h"
#include "gimpturn.h"

#include "path/gimpvectorlayer.h"

#include "gimp-intl.h"


#define EPSILON 1e-6


/*  local function prototypes  */

static void    gimp_image_transform_guides        (GimpImage           *image,
                                                   const GimpMatrix3   *matrix,
                                                   const GeglRectangle *old_bounds);
static void    gimp_image_transform_sample_points (GimpImage           *image,
                                                   const GimpMatrix3   *matrix,
                                                   const GeglRectangle *old_bounds);


/*  private functions  */

static void
gimp_image_transform_guides (GimpImage           *image,
                             const GimpMatrix3   *matrix,
                             const GeglRectangle *old_bounds)
{
  GList *iter;

  for (iter = gimp_image_get_guides (image); iter;)
    {
      GimpGuide           *guide           = iter->data;
      GimpOrientationType  old_orientation = gimp_guide_get_orientation (guide);
      gint                 old_position    = gimp_guide_get_position (guide);
      GimpOrientationType  new_orientation;
      gint                 new_position;
      GimpVector2          vertices[2];
      gint                 n_vertices;
      GimpVector2          diff;

      iter = g_list_next (iter);

      switch (old_orientation)
        {
        case GIMP_ORIENTATION_HORIZONTAL:
          vertices[0].x = old_bounds->x;
          vertices[0].y = old_bounds->y + old_position;

          vertices[1].x = old_bounds->x + old_bounds->width / 2.0;
          vertices[1].y = old_bounds->y + old_position;
          break;

        case GIMP_ORIENTATION_VERTICAL:
          vertices[0].x = old_bounds->x + old_position;
          vertices[0].y = old_bounds->y;

          vertices[1].x = old_bounds->x + old_position;
          vertices[1].y = old_bounds->y + old_bounds->height / 2.0;
          break;

        case GIMP_ORIENTATION_UNKNOWN:
          g_return_if_reached ();
        }

      gimp_transform_polygon (matrix,
                              vertices, 2, FALSE,
                              vertices, &n_vertices);

      if (n_vertices < 2)
        {
          gimp_image_remove_guide (image, guide, TRUE);

          continue;
        }

      gimp_vector2_sub (&diff, &vertices[1], &vertices[0]);

      if (gimp_vector2_length (&diff) <= EPSILON)
        {
          gimp_image_remove_guide (image, guide, TRUE);

          continue;
        }

      if (fabs (diff.x) >= fabs (diff.y))
        {
          new_orientation = GIMP_ORIENTATION_HORIZONTAL;
          new_position    = SIGNED_ROUND (vertices[1].y);

          if (new_position < 0 || new_position > gimp_image_get_height (image))
            {
              gimp_image_remove_guide (image, guide, TRUE);

              continue;
            }
        }
      else
        {
          new_orientation = GIMP_ORIENTATION_VERTICAL;
          new_position    = SIGNED_ROUND (vertices[1].x);

          if (new_position < 0 || new_position > gimp_image_get_width (image))
            {
              gimp_image_remove_guide (image, guide, TRUE);

              continue;
            }
        }

      if (new_orientation != old_orientation ||
          new_position    != old_position)
        {
          gimp_image_undo_push_guide (image, NULL, guide);

          gimp_guide_set_orientation (guide, new_orientation);
          gimp_guide_set_position    (guide, new_position);

          gimp_image_guide_moved (image, guide);
        }
    }
}

static void
gimp_image_transform_sample_points (GimpImage           *image,
                                    const GimpMatrix3   *matrix,
                                    const GeglRectangle *old_bounds)
{
  GList *iter;

  for (iter = gimp_image_get_sample_points (image); iter;)
    {
      GimpSamplePoint     *sample_point = iter->data;
      gint                 old_x;
      gint                 old_y;
      gint                 new_x;
      gint                 new_y;
      GimpVector2          vertices[1];
      gint                 n_vertices;

      iter = g_list_next (iter);

      gimp_sample_point_get_position (sample_point, &old_x, &old_y);

      vertices[0].x = old_x;
      vertices[0].y = old_y;

      gimp_transform_polygon (matrix,
                              vertices, 1, FALSE,
                              vertices, &n_vertices);

      if (n_vertices < 1)
        {
          gimp_image_remove_sample_point (image, sample_point, TRUE);

          continue;
        }

      new_x = SIGNED_ROUND (vertices[0].x);
      new_y = SIGNED_ROUND (vertices[0].y);

      if (new_x < 0 || new_x >= gimp_image_get_width  (image) ||
          new_y < 0 || new_y >= gimp_image_get_height (image))
        {
          gimp_image_remove_sample_point (image, sample_point, TRUE);

          continue;
        }

      if (new_x != old_x || new_y != old_y)
        gimp_image_move_sample_point (image, sample_point, new_x, new_y, TRUE);
    }
}


/*  public functions  */

void
gimp_image_transform (GimpImage              *image,
                      GimpContext            *context,
                      const GimpMatrix3      *matrix,
                      GimpTransformDirection  direction,
                      GimpInterpolationType   interpolation_type,
                      GimpTransformResize     clip_result,
                      GimpProgress           *progress)
{
  GimpObjectQueue *queue;
  GimpItem        *item;
  GimpMatrix3      transform;
  GeglRectangle    old_bounds;
  GeglRectangle    new_bounds;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (matrix != NULL);
  g_return_if_fail (progress == NULL || GIMP_IS_PROGRESS (progress));

  gimp_set_busy (image->gimp);

  old_bounds.x      = 0;
  old_bounds.y      = 0;
  old_bounds.width  = gimp_image_get_width  (image);
  old_bounds.height = gimp_image_get_height (image);

  transform = *matrix;

  if (direction == GIMP_TRANSFORM_BACKWARD)
    gimp_matrix3_invert (&transform);

  gimp_transform_resize_boundary (&transform, clip_result,

                                  old_bounds.x,
                                  old_bounds.y,
                                  old_bounds.x + old_bounds.width,
                                  old_bounds.y + old_bounds.height,

                                  &new_bounds.x,
                                  &new_bounds.y,
                                  &new_bounds.width,
                                  &new_bounds.height);

  new_bounds.width  -= new_bounds.x;
  new_bounds.height -= new_bounds.y;

  gimp_matrix3_translate (&transform,
                          old_bounds.x - new_bounds.x,
                          old_bounds.y - new_bounds.y);

  queue    = gimp_object_queue_new (progress);
  progress = GIMP_PROGRESS (queue);

  gimp_object_queue_push_container (queue, gimp_image_get_layers (image));
  gimp_object_queue_push (queue, gimp_image_get_mask (image));
  gimp_object_queue_push_container (queue, gimp_image_get_channels (image));
  gimp_object_queue_push_container (queue, gimp_image_get_paths (image));

  g_object_freeze_notify (G_OBJECT (image));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_TRANSFORM, NULL);

  /*  Transform all layers, channels (including selection mask), and path  */
  while ((item = gimp_object_queue_pop (queue)))
    {
      GimpTransformResize clip = GIMP_TRANSFORM_RESIZE_ADJUST;

      /* Non-rasterized vector layers will be transformed when their path is */
      if (gimp_item_is_vector_layer (item))
        continue;

      if (GIMP_IS_CHANNEL (item))
        clip = clip_result;

      gimp_item_transform (item,
                           context,
                           &transform, direction,
                           interpolation_type, clip,
                           progress);

      if (GIMP_IS_PATH (item))
        gimp_item_set_size (item, new_bounds.width, new_bounds.height);
    }

  /*  Resize the image (if needed)  */
  if (! gegl_rectangle_equal (&new_bounds, &old_bounds))
    {
      gimp_image_undo_push_image_size (image,
                                       NULL,
                                       new_bounds.x,
                                       new_bounds.y,
                                       new_bounds.width,
                                       new_bounds.height);

      g_object_set (image,
                    "width",  new_bounds.width,
                    "height", new_bounds.height,
                    NULL);
    }

  /*  Transform all Guides  */
  gimp_image_transform_guides (image, &transform, &old_bounds);

  /*  Transform all sample points  */
  gimp_image_transform_sample_points (image, &transform, &old_bounds);

  /*  Transform notes, count marks and slices  */
  gimp_image_transform_marks (image, &transform);

  gimp_image_undo_group_end (image);

  g_object_unref (queue);

  if (! gegl_rectangle_equal (&new_bounds, &old_bounds))
    {
      gimp_image_size_changed_detailed (image,
                                        old_bounds.x - new_bounds.x,
                                        old_bounds.y - new_bounds.y,
                                        old_bounds.width,
                                        old_bounds.height);
    }

  g_object_thaw_notify (G_OBJECT (image));

  gimp_unset_busy (image->gimp);
}

/**
 * gimp_image_crop_turned:
 * @angle:         how far to turn the image around its center, in degrees
 * @x:             the left edge of what to keep, in the turned image
 * @y:             the top edge of what to keep, in the turned image
 * @width:         the width of the result
 * @height:        the height of the result
 * @delete_pixels: whether to forget what is outside of the result
 *
 * Turns the image and crops it, in one undo step.
 **/
void
gimp_image_crop_turned (GimpImage             *image,
                        GimpContext           *context,
                        gdouble                angle,
                        gint                   x,
                        gint                   y,
                        gint                   width,
                        gint                   height,
                        GimpInterpolationType  interpolation_type,
                        gboolean               delete_pixels,
                        GimpProgress          *progress)
{
  GimpMatrix3    matrix;
  GimpTurnFrame  frame = { x, y, x + width, y + height };
  GeglRectangle  old_bounds;
  GList         *layers;
  GList         *opaque = NULL;
  GList         *list;
  gint           x1, y1, x2, y2;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (width > 0 && height > 0);
  g_return_if_fail (progress == NULL || GIMP_IS_PROGRESS (progress));

  old_bounds.x      = 0;
  old_bounds.y      = 0;
  old_bounds.width  = gimp_image_get_width  (image);
  old_bounds.height = gimp_image_get_height (image);

  gimp_turn_get_matrix (old_bounds.width, old_bounds.height, angle, &matrix);

  gimp_set_busy (image->gimp);

  g_object_freeze_notify (G_OBJECT (image));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_CROP,
                               C_("undo-type", "Straighten and Crop"));

  /*  The corners of a turned layer are empty, so it needs an alpha channel.
   *  A layer that fills the result does not need it any longer afterwards.
   */
  layers = gimp_image_get_layer_list (image);

  for (list = layers; list; list = g_list_next (list))
    {
      GimpItem      *item = list->data;
      GeglRectangle  rect;

      if (GIMP_IS_GROUP_LAYER (item)                ||
          (GIMP_IS_RASTERIZABLE (item) &&
           ! gimp_rasterizable_is_rasterized (GIMP_RASTERIZABLE (item))) ||
          gimp_drawable_has_alpha (GIMP_DRAWABLE (item)))
        continue;

      gimp_item_get_offset (item, &rect.x, &rect.y);
      rect.width  = gimp_item_get_width  (item);
      rect.height = gimp_item_get_height (item);

      if (delete_pixels                              &&
          ! gimp_item_is_content_locked (item, NULL) &&
          gegl_rectangle_contains (&rect, &old_bounds))
        opaque = g_list_prepend (opaque, item);

      gimp_layer_add_alpha (GIMP_LAYER (item));
    }

  g_list_free (layers);

  /*  The image grows, so that nothing gets lost before the crop. The same
   *  function tells where the old corner is then.
   */
  gimp_transform_resize_boundary (&matrix, GIMP_TRANSFORM_RESIZE_ADJUST,
                                  0, 0, old_bounds.width, old_bounds.height,
                                  &x1, &y1, &x2, &y2);

  gimp_image_transform (image, context, &matrix, GIMP_TRANSFORM_FORWARD,
                        interpolation_type, GIMP_TRANSFORM_RESIZE_ADJUST,
                        progress);

  gimp_image_crop (image, context, GIMP_FILL_TRANSPARENT,
                   x - x1, y - y1, width, height, delete_pixels);

  /*  The frame may use up the safety margin, it has been rounded  */
  if (gimp_turn_frame_fits (old_bounds.width, old_bounds.height,
                            angle, frame, 0.0))
    {
      for (list = opaque; list; list = g_list_next (list))
        if (gimp_item_is_attached (list->data))
          gimp_layer_remove_alpha (list->data, context);
    }

  g_list_free (opaque);

  gimp_image_undo_group_end (image);

  g_object_thaw_notify (G_OBJECT (image));

  gimp_unset_busy (image->gimp);
}

gboolean
gimp_image_perspective_crop (GimpImage             *image,
                             GimpContext           *context,
                             const GimpVector2      quad[4],
                             gint                   width,
                             gint                   height,
                             GimpInterpolationType  interpolation_type,
                             GimpProgress          *progress)
{
  GimpVector2    input[4];
  GimpVector2    output[4];
  GimpMatrix3    matrix;
  GeglRectangle  bounds;
  GeglRectangle  canvas;
  GHashTable    *opaque;
  GList         *layers;
  GList         *list;
  gdouble        x1, y1, x2, y2;
  gint           i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), FALSE);
  g_return_val_if_fail (width > 0 && height > 0, FALSE);
  g_return_val_if_fail (progress == NULL || GIMP_IS_PROGRESS (progress), FALSE);

  if (! gimp_transform_polygon_is_convex (quad[0].x, quad[0].y,
                                          quad[1].x, quad[1].y,
                                          quad[3].x, quad[3].y,
                                          quad[2].x, quad[2].y))
    return FALSE;

  x1 = MIN (MIN (quad[0].x, quad[1].x), MIN (quad[2].x, quad[3].x));
  y1 = MIN (MIN (quad[0].y, quad[1].y), MIN (quad[2].y, quad[3].y));
  x2 = MAX (MAX (quad[0].x, quad[1].x), MAX (quad[2].x, quad[3].x));
  y2 = MAX (MAX (quad[0].y, quad[1].y), MAX (quad[2].y, quad[3].y));

  bounds.x      = floor (x1);
  bounds.y      = floor (y1);
  bounds.width  = MAX (1, ceil (x2) - bounds.x);
  bounds.height = MAX (1, ceil (y2) - bounds.y);

  /*  The perspective can move pixels that are outside of the quadrangle very
   *  far away. So work on a canvas that has room for both the quadrangle and
   *  the result, and clip everything to it.
   */
  canvas.x      = bounds.x;
  canvas.y      = bounds.y;
  canvas.width  = MAX (bounds.width,  width);
  canvas.height = MAX (bounds.height, height);

  for (i = 0; i < 4; i++)
    {
      input[i].x  = quad[i].x - canvas.x;
      input[i].y  = quad[i].y - canvas.y;
      output[i].x = (i == 1 || i == 2) ? width  : 0.0;
      output[i].y = (i == 2 || i == 3) ? height : 0.0;
    }

  gimp_matrix3_identity (&matrix);

  if (! gimp_transform_matrix_generic (&matrix, input, output))
    return FALSE;

  gimp_set_busy (image->gimp);

  g_object_freeze_notify (G_OBJECT (image));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_TRANSFORM,
                               C_("undo-type", "Perspective Crop"));

  /*  the layers without alpha channel that cover the whole quadrangle, they
   *  don't need one in the result either
   */
  opaque = g_hash_table_new (g_direct_hash, g_direct_equal);
  layers = gimp_image_get_layer_list (image);

  for (list = layers; list; list = g_list_next (list))
    {
      GimpItem *item = list->data;

      if (GIMP_IS_GROUP_LAYER (item) || gimp_item_is_vector_layer (item))
        continue;

      if (GIMP_IS_RASTERIZABLE (item) &&
          ! gimp_rasterizable_is_rasterized (GIMP_RASTERIZABLE (item)))
        gimp_rasterizable_rasterize (GIMP_RASTERIZABLE (item), TRUE);

      if (! gimp_drawable_has_alpha (GIMP_DRAWABLE (item)))
        {
          GeglRectangle rect;

          gimp_item_get_offset (item, &rect.x, &rect.y);
          rect.width  = gimp_item_get_width  (item);
          rect.height = gimp_item_get_height (item);

          if (gegl_rectangle_contains (&rect, &bounds))
            g_hash_table_add (opaque, item);

          gimp_layer_add_alpha (GIMP_LAYER (item));
        }
    }

  gimp_image_resize_with_layers (image, context, GIMP_FILL_TRANSPARENT,
                                 canvas.width, canvas.height,
                                 -canvas.x, -canvas.y,
                                 GIMP_ITEM_SET_ALL, TRUE, NULL);

  for (list = layers; list; list = g_list_next (list))
    {
      GimpItem *item = list->data;

      if (gimp_item_is_vector_layer (item))
        continue;

      if (GIMP_IS_GROUP_LAYER (item))
        {
          /*  the group follows the layers in it, but its mask does not  */
          item = GIMP_ITEM (gimp_layer_get_mask (GIMP_LAYER (item)));

          if (! item)
            continue;
        }

      gimp_item_transform (item, context, &matrix, GIMP_TRANSFORM_FORWARD,
                           interpolation_type, GIMP_TRANSFORM_RESIZE_CLIP,
                           progress);
    }

  gimp_item_transform (GIMP_ITEM (gimp_image_get_mask (image)), context,
                       &matrix, GIMP_TRANSFORM_FORWARD,
                       interpolation_type, GIMP_TRANSFORM_RESIZE_CLIP, NULL);

  for (list = gimp_image_get_channel_iter (image);
       list;
       list = g_list_next (list))
    gimp_item_transform (list->data, context, &matrix, GIMP_TRANSFORM_FORWARD,
                         interpolation_type, GIMP_TRANSFORM_RESIZE_CLIP, NULL);

  for (list = gimp_image_get_path_iter (image);
       list;
       list = g_list_next (list))
    gimp_item_transform (list->data, context, &matrix, GIMP_TRANSFORM_FORWARD,
                         interpolation_type, GIMP_TRANSFORM_RESIZE_CLIP, NULL);

  bounds.x      = 0;
  bounds.y      = 0;
  bounds.width  = canvas.width;
  bounds.height = canvas.height;

  gimp_image_transform_guides        (image, &matrix, &bounds);
  gimp_image_transform_sample_points (image, &matrix, &bounds);
  gimp_image_transform_marks         (image, &matrix);

  gimp_image_crop (image, context, GIMP_FILL_TRANSPARENT,
                   0, 0, width, height, TRUE);

  for (list = layers; list; list = g_list_next (list))
    if (g_hash_table_contains (opaque, list->data) &&
        gimp_item_is_attached (list->data))
      gimp_layer_remove_alpha (list->data, context);

  g_list_free (layers);
  g_hash_table_destroy (opaque);

  gimp_image_undo_group_end (image);

  g_object_thaw_notify (G_OBJECT (image));

  gimp_unset_busy (image->gimp);

  return TRUE;
}
