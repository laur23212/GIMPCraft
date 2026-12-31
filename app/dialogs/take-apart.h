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

/* take-apart.h — Takes a picture apart in the background.
 *
 * exports: take_apart_start()
 * used_by: app/actions/layers-commands.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#pragma once


/*  @model: what remove_object_get_model() gives  */
void   take_apart_start (GimpDisplay *display,
                         const gchar *model);
