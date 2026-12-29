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

/* gimpaismile.h — A smile with teeth, drawn by the AI.
 *
 * exports: gimp_ai_smile_new(), gimp_ai_smile_set_faces()
 * used_by: app/display/gimpeasyfaces.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-29 | ai smile | created
 */

#pragma once


GtkWidget * gimp_ai_smile_new       (GimpContext *context);
/*  whether people were found in the photo  */
void        gimp_ai_smile_set_faces (GtkWidget   *box,
                                     gboolean     has_faces);
