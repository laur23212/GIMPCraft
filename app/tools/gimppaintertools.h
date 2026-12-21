/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppaintertools.h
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


#define GIMP_TYPE_MIXER_BRUSH_TOOL      (gimp_mixer_brush_tool_get_type ())
#define GIMP_TYPE_ADJUSTMENT_BRUSH_TOOL (gimp_adjustment_brush_tool_get_type ())
#define GIMP_TYPE_ART_HISTORY_TOOL      (gimp_art_history_tool_get_type ())


GType   gimp_mixer_brush_tool_get_type      (void) G_GNUC_CONST;
GType   gimp_adjustment_brush_tool_get_type (void) G_GNUC_CONST;
GType   gimp_art_history_tool_get_type      (void) G_GNUC_CONST;

void    gimp_mixer_brush_tool_register      (GimpToolRegisterCallback  callback,
                                             gpointer                  data);
void    gimp_adjustment_brush_tool_register (GimpToolRegisterCallback  callback,
                                             gpointer                  data);
void    gimp_art_history_tool_register      (GimpToolRegisterCallback  callback,
                                             gpointer                  data);
