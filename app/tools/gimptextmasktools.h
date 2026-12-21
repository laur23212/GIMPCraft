/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimptextmasktools.h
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


GType   gimp_vertical_text_tool_get_type      (void) G_GNUC_CONST;
GType   gimp_text_mask_tool_get_type          (void) G_GNUC_CONST;
GType   gimp_vertical_text_mask_tool_get_type (void) G_GNUC_CONST;

void    gimp_vertical_text_tool_register      (GimpToolRegisterCallback  callback,
                                               gpointer                  data);
void    gimp_text_mask_tool_register          (GimpToolRegisterCallback  callback,
                                               gpointer                  data);
void    gimp_vertical_text_mask_tool_register (GimpToolRegisterCallback  callback,
                                               gpointer                  data);
