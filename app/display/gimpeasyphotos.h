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

#include "gimpeasywidgets.h"


/*  Asks for photos and says how many are chosen. Folders are allowed, their
 *  photos are taken. @button is what its button says, with %d for the number.
 */
void        gimp_easy_photos_choose      (GtkWidget         *parent,
                                          const gchar       *title,
                                          const gchar       *button,
                                          gint               min,
                                          gint               max,
                                          GimpEasyFilesFunc  func,
                                          gpointer           data);

/*  A small window with a percentage, for work that goes on in this thread.
 *  gtk_widget_destroy() closes it.
 */
GtkWidget * gimp_easy_progress_new       (GtkWidget         *parent,
                                          const gchar       *title);
void        gimp_easy_progress_set       (GtkWidget         *progress,
                                          gdouble            fraction,
                                          const gchar       *text);

/*  A button that ends the work after the current step  */
void        gimp_easy_progress_add_stop   (GtkWidget   *progress,
                                           const gchar *label);
gboolean    gimp_easy_progress_is_stopped (GtkWidget   *progress);
