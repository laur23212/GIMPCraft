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

/* gimpeasytitles.h — The finished titles on the text page of Easy Mode.
 *
 * exports: gimp_easy_titles_new()
 * used_by: app/display/gimpeasypanel.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 */

#pragma once


GtkWidget * gimp_easy_titles_new (GimpContext *context);

/*  Its text is selected, so that typing replaces it  */
void        gimp_easy_start_typing (GimpContext *context,
                                    GimpLayer   *layer);
