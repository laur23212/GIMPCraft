/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattisbvf
 *
 * gimpimage-transform.h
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

#pragma once


void   gimp_image_transform (GimpImage              *image,
                             GimpContext            *context,
                             const GimpMatrix3      *matrix,
                             GimpTransformDirection  direction,
                             GimpInterpolationType   interpolation_type,
                             GimpTransformResize     clip_result,
                             GimpProgress           *progress);

/*  Straightens the convex quadrangle to a rectangle of the given size, and
 *  crops the image to it. The points are the top left, top right, bottom right
 *  and bottom left corner of the result.
 */
void     gimp_image_crop_turned      (GimpImage             *image,
                                      GimpContext           *context,
                                      gdouble                angle,
                                      gint                   x,
                                      gint                   y,
                                      gint                   width,
                                      gint                   height,
                                      GimpInterpolationType  interpolation_type,
                                      gboolean               delete_pixels,
                                      GimpProgress          *progress);

gboolean gimp_image_perspective_crop (GimpImage             *image,
                                      GimpContext           *context,
                                      const GimpVector2      quad[4],
                                      gint                   width,
                                      gint                   height,
                                      GimpInterpolationType  interpolation_type,
                                      GimpProgress          *progress);
