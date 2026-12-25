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

/* gimpcolorlookup.h — Reads and applies .cube files.
 *
 * exports: GimpColorLookup, gimp_color_lookup_*()
 * used_by: app/operations/gimpoperationcolorlookup.c,
 *          app/propgui/gimppropgui-color-lookup.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#pragma once


typedef struct _GimpColorLookup GimpColorLookup;


GimpColorLookup * gimp_color_lookup_parse (const gchar            *text,
                                           GError                **error);
void              gimp_color_lookup_free  (GimpColorLookup        *lookup);

/*  R'G'B'A float  */
void              gimp_color_lookup_apply (const GimpColorLookup  *lookup,
                                           const gfloat           *src,
                                           gfloat                 *dest,
                                           glong                   samples);
