/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimptooloptionsbar.h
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


#define GIMP_TYPE_TOOL_OPTIONS_BAR (gimp_tool_options_bar_get_type ())
G_DECLARE_FINAL_TYPE (GimpToolOptionsBar, gimp_tool_options_bar,
                      GIMP, TOOL_OPTIONS_BAR, GtkBox)


GtkWidget * gimp_tool_options_bar_new (GimpContext   *context,
                                       GimpUIManager *ui_manager);

void        gimp_tool_options_bar_widen_entry (GtkWidget       *widget,
                                               gpointer         data);
/*  Only the options, for the bar of the Studio  */
void        gimp_tool_options_bar_set_studio (GimpToolOptionsBar *bar);
void        gimp_tool_options_bar_set_easy (GimpToolOptionsBar *bar,
                                            gboolean            easy);
