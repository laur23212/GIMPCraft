/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpimage-marks.h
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


/*  Things that are attached to a place in the image but are not part of its
 *  pixels. They are saved with the image, in parasites.
 */
typedef enum
{
  GIMP_MARK_NOTE,
  GIMP_MARK_COUNT,
  GIMP_MARK_SLICE,

  GIMP_N_MARK_TYPES
} GimpMarkType;

typedef struct
{
  gdouble  x;
  gdouble  y;
  gdouble  width;    /*  only used by slices                     */
  gdouble  height;
  gchar   *text;     /*  the note, or the name of the slice      */
} GimpMark;


GimpMark  * gimp_mark_new              (gdouble            x,
                                        gdouble            y,
                                        gdouble            width,
                                        gdouble            height,
                                        const gchar       *text);
void        gimp_mark_free             (GimpMark          *mark);

GPtrArray * gimp_image_get_marks       (GimpImage         *image,
                                        GimpMarkType       type);
void        gimp_image_set_marks       (GimpImage         *image,
                                        GimpMarkType       type,
                                        GPtrArray         *marks,
                                        const gchar       *undo_desc);

/*  Call this from everything that moves the contents of the whole image,
 *  when the image already has its new size.
 */
void        gimp_image_transform_marks (GimpImage         *image,
                                        const GimpMatrix3 *matrix);

GPtrArray * gimp_image_get_slices_from_guides
                                       (GimpImage         *image);

/*  Saves the visible image under each mark as a PNG file. Never overwrites
 *  a file. Returns the number of files, or -1 on error.
 */
gint        gimp_image_export_marks    (GimpImage         *image,
                                        GPtrArray         *marks,
                                        GFile             *folder,
                                        GError           **error);
