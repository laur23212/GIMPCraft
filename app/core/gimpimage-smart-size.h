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

/* gimpimage-smart-size.h — Another shape for a photo, without squashed people.
 *
 * exports: gimp_image_smart_shape(), gimp_image_smart_size()
 * used_by: app/display/gimpeasypanel.c, app/actions/image-commands.c,
 *          app/core/gimpsteps.c
 * rules:   see the .c file
 */

#pragma once


/*  People never change. Where there is not enough that is empty, the edges are cut
 *  off, but never through a face. What is still missing gets a blurred edge.
 */
void      gimp_image_smart_shape (GimpImage    *image,
                                  GimpContext  *context,
                                  gint          ratio_width,
                                  gint          ratio_height);
/*  Exactly this size. Returns how much people and what is selected had to be
 *  squashed for it: 1.0 is not at all, 0.8 is a fifth.
 */
gdouble   gimp_image_smart_size  (GimpImage    *image,
                                  GimpContext  *context,
                                  gint          width,
                                  gint          height);
