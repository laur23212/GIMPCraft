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


typedef enum
{
  GIMP_ID_PHOTO_35_45,     /*  mm, most of the world  */
  GIMP_ID_PHOTO_2_INCH,    /*  2 x 2 inches, USA      */
  GIMP_ID_PHOTO_N_SIZES
} GimpIdPhotoSize;

typedef enum
{
  GIMP_ID_PHOTO_OK,
  GIMP_ID_PHOTO_NO_FACE,     /*  nothing was changed                       */
  GIMP_ID_PHOTO_TOO_CLOSE    /*  there is less around the head than needed  */
} GimpIdPhotoResult;


/*  Cuts the photo so that the head has the right size and place  */
GimpIdPhotoResult   gimp_image_make_id_photo  (GimpImage       *image,
                                               GimpContext     *context,
                                               GimpIdPhotoSize  size);

/*  A new image with as many copies as a 10 x 15 cm photo paper has space for.
 *  NULL if @image does not have the shape of an ID photo
 */
GimpImage         * gimp_image_new_id_sheet   (GimpImage       *image);
