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

#pragma once


/*  the names of the layers are saved, the numbers are not  */
typedef enum
{
  GIMP_PETALS_ROSE,
  GIMP_PETALS_HEARTS,
  GIMP_PETALS_CONFETTI,
  GIMP_PETALS_SPARKLES,
  GIMP_PETALS_LIGHTS,
  GIMP_PETALS_SUN,
  GIMP_PETALS_BUBBLES,
  GIMP_PETALS_SNOW,
  GIMP_PETALS_N_KINDS
} GimpPetals;


/*  Lets them fall over the photo, but not over the faces. Every time at other
 *  places, instead of those of this kind that are there already.
 */
GimpLayer * gimp_image_add_petals    (GimpImage   *image,
                                      GimpPetals   kind,
                                      const gchar *name);
GimpLayer * gimp_image_find_petals   (GimpImage   *image,
                                      GimpPetals   kind);
void        gimp_image_remove_petals (GimpImage   *image);

/*  an example, in the size of @cr: a square of @size  */
void        gimp_petals_draw_example (cairo_t     *cr,
                                      GimpPetals   kind,
                                      gdouble      size);
