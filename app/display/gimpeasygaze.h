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

/* gimpeasygaze.h — Where the eyes look, in Easy Mode. See gimpeasygaze.c
 */

#pragma once


GtkWidget * gimp_easy_gaze_new    (GimpContext *context);
/*  Another face was chosen, or the faces were looked for again  */
void        gimp_easy_gaze_update (GtkWidget   *gaze);
void        gimp_easy_gaze_remove (GtkWidget   *gaze);
