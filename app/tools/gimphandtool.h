/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimphandtool.h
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

#include "gimptool.h"


#define GIMP_TYPE_HAND_TOOL (gimp_hand_tool_get_type ())
G_DECLARE_FINAL_TYPE (GimpHandTool, gimp_hand_tool, GIMP, HAND_TOOL, GimpTool)


void   gimp_hand_tool_register (GimpToolRegisterCallback  callback,
                                gpointer                  data);
