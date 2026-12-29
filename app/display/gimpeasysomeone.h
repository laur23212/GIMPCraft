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


/*  What was chosen, without the empty space around it  */
typedef struct
{
  GeglBuffer *colors;
  GeglBuffer *mask;          /*  "Y float", of the same size           */
  gdouble     face_size;     /*  distance of the eyes, 0 if no face    */
  gboolean    is_cut_off;    /*  goes on below the edge of its photo   */
} GimpEasySomeone;

typedef void (* GimpEasySomeoneFunc) (const GimpEasySomeone *someone,
                                      gpointer               data);

/*  Asks who should be taken out of @photo. @func is not called if nobody is  */
void   gimp_easy_someone_choose (GtkWidget           *parent,
                                 GeglBuffer          *photo,
                                 GimpEasySomeoneFunc  func,
                                 gpointer             data);
