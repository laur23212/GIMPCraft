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

/* gimpselectwarmup.h — Looks at a photo as soon as it is opened.
 *
 * exports: gimp_select_warm_up_init(), gimp_select_warm_up_exit()
 * used_by: app/tools/gimp-tools.c
 * rules:   none
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#pragma once


void   gimp_select_warm_up_init (Gimp *gimp);
void   gimp_select_warm_up_exit (Gimp *gimp);
