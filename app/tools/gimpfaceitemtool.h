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

/* gimpfaceitemtool.h — Moves, resizes and turns what a face wears, on the photo.
 *
 * exports: gimp_face_item_tool_register(), GIMP_IS_FACE_ITEM_TOOL()
 * used_by: app/tools/gimp-tools.c, app/tools/tool_manager.c
 * rules:   Not in the toolbox. app/display/gimpeasyfaces.c borrows it, and sets
 *          "effect" and "face" of its options. Setting them again, also to the
 *          same values, makes the handles fit to what is in the image.
 *          It notifies "effect" itself when the user has let go.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | arrange face items | created
 */

#pragma once

#include "core/gimptooloptions.h"

#include "gimpdrawtool.h"


#define GIMP_TYPE_FACE_ITEM_OPTIONS (gimp_face_item_options_get_type ())
G_DECLARE_FINAL_TYPE (GimpFaceItemOptions, gimp_face_item_options,
                      GIMP, FACE_ITEM_OPTIONS, GimpToolOptions)

#define GIMP_TYPE_FACE_ITEM_TOOL    (gimp_face_item_tool_get_type ())
G_DECLARE_FINAL_TYPE (GimpFaceItemTool, gimp_face_item_tool,
                      GIMP, FACE_ITEM_TOOL, GimpDrawTool)


void   gimp_face_item_tool_register (GimpToolRegisterCallback  callback,
                                     gpointer                  data);
