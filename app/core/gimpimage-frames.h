/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpimage-frames.h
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

#pragma once


/*  A frame is a layer group whose mask only shows a rectangle or an ellipse.
 *  An artboard is a frame with a background layer. The position of either is
 *  that of the white area of the mask, so they can be moved like any group.
 */

/*  Enlarges the image if @rect does not fit  */
GimpLayer * gimp_image_add_artboard    (GimpImage           *image,
                                        GimpContext         *context,
                                        const GeglRectangle *rect,
                                        gboolean             white);

/*  With a @layer, that layer moves into the frame. Without one, the frame
 *  shows a gray area.
 */
GimpLayer * gimp_image_add_frame       (GimpImage           *image,
                                        const GeglRectangle *rect,
                                        gboolean             ellipse,
                                        GimpLayer           *layer);

/*  Takes the layers, scales them to fill the frame, and removes what the
 *  frame had before.
 */
/*  The picture that stands for a photo to come  */
gboolean    gimp_layer_is_empty_frame  (GimpLayer           *layer);

void        gimp_frame_set_contents    (GimpLayer           *frame,
                                        GList               *layers);

/*  Resizes a photo of a frame from what it was when it was put there  */
void        gimp_frame_scale_photo     (GimpLayer           *photo,
                                        gint                 width,
                                        gint                 height,
                                        gint                 x,
                                        gint                 y);

gboolean    gimp_layer_is_frame        (GimpLayer           *layer);
gboolean    gimp_layer_is_artboard     (GimpLayer           *layer);
gboolean    gimp_frame_get_rect        (GimpLayer           *frame,
                                        GeglRectangle       *rect);

GimpLayer * gimp_image_pick_frame      (GimpImage           *image,
                                        gint                 x,
                                        gint                 y);
GList     * gimp_image_get_artboards   (GimpImage           *image);
