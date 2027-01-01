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

/* gimpstudioshowcase.h — see gimpstudioshowcase.c */

#pragma once


/*  "Replace" was clicked: the next picture that is chosen takes its place  */
void        gimp_studio_showcase_start      (GimpContext *context,
                                             GimpLayer   *layer);
/*  "Effects" was clicked: what was done to the picture that was replaced before  */
void        gimp_studio_showcase_reopen     (GimpContext *context,
                                             GimpLayer   *layer);
/*  TRUE if @file takes the place of a picture, it is not added then  */
gboolean    gimp_studio_showcase_take       (GimpContext *context,
                                             GFile       *file);
void        gimp_studio_showcase_stop       (void);
gboolean    gimp_studio_showcase_is_active  (GimpImage   *image);

/*  Says on the page with the pictures what a click will do  */
GtkWidget * gimp_studio_showcase_note_new   (void);
/*  What can be done with the new picture. @easy_panel shows the pictures  */
GtkWidget * gimp_studio_showcase_tools_new  (GtkWidget   *easy_panel);

typedef void (* GimpStudioShowcaseFunc) (gpointer data);

/*  @func gets @data, when it begins, ends or changes, until @owner is gone  */
void        gimp_studio_showcase_watch      (GObject     *owner,
                                             GimpStudioShowcaseFunc func,
                                             gpointer     data);
