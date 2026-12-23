/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimptooldemo.h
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


#define GIMP_TOOL_DEMO_WIDTH  240
#define GIMP_TOOL_DEMO_HEIGHT 136


GtkWidget * gimp_tool_demo_new    (const gchar *tool_name);

gboolean    gimp_tool_demo_exists (const gchar *tool_name);
void        gimp_tool_demo_draw   (const gchar *tool_name,
                                   cairo_t     *cr,
                                   gdouble      time);
