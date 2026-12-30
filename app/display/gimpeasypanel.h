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


GtkWidget * gimp_easy_panel_new    (GimpContext *context);
GtkWidget * gimp_easy_layers_new   (GtkWidget   *easy_panel);
GtkWidget * gimp_easy_file_bar_new (GimpContext *context);

/*  Other tabs, for the same pages  */
void        gimp_easy_panel_set_studio        (GtkWidget   *easy_panel,
                                               gboolean     studio);
void        gimp_easy_panel_open              (GtkWidget   *easy_panel,
                                               const gchar *page);
void        gimp_easy_panel_remove_background (GtkWidget   *easy_panel);
void        gimp_easy_panel_grab_subject      (GtkWidget   *easy_panel);
