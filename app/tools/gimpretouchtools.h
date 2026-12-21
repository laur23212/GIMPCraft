/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpretouchtools.h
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

#include "gimpbrushtool.h"


#define GIMP_TYPE_SPONGE_TOOL            (gimp_sponge_tool_get_type ())
#define GIMP_TYPE_HISTORY_BRUSH_TOOL     (gimp_history_brush_tool_get_type ())
#define GIMP_TYPE_COLOR_REPLACE_TOOL     (gimp_color_replace_tool_get_type ())
#define GIMP_TYPE_BACKGROUND_ERASER_TOOL (gimp_background_eraser_tool_get_type ())
#define GIMP_TYPE_SPOT_HEAL_TOOL         (gimp_spot_heal_tool_get_type ())
#define GIMP_TYPE_REMOVE_TOOL            (gimp_remove_tool_get_type ())


GType   gimp_sponge_tool_get_type              (void);
GType   gimp_history_brush_tool_get_type       (void);
GType   gimp_color_replace_tool_get_type       (void);
GType   gimp_background_eraser_tool_get_type   (void);
GType   gimp_spot_heal_tool_get_type           (void);
GType   gimp_remove_tool_get_type              (void);

void    gimp_sponge_tool_register              (GimpToolRegisterCallback  callback,
                                                gpointer                  data);
void    gimp_history_brush_tool_register       (GimpToolRegisterCallback  callback,
                                                gpointer                  data);
void    gimp_color_replace_tool_register       (GimpToolRegisterCallback  callback,
                                                gpointer                  data);
void    gimp_background_eraser_tool_register   (GimpToolRegisterCallback  callback,
                                                gpointer                  data);
void    gimp_spot_heal_tool_register           (GimpToolRegisterCallback  callback,
                                                gpointer                  data);
void    gimp_remove_tool_register              (GimpToolRegisterCallback  callback,
                                                gpointer                  data);

void    gimp_history_source_options_add        (GtkWidget                *vbox,
                                                GimpToolOptions          *tool_options);
