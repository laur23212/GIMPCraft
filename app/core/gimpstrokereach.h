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

/* gimpstrokereach.h — How far a brush selects around where it painted.
 *
 * exports: gimp_stroke_reach_limit(), GIMP_STROKE_REACH
 * used_by: app/tools/gimppaintselecttool.c, app/tools/gimpselectpreview.c
 * rules:   any thread can call it
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | gradual selecting | created
 */

#pragma once

G_BEGIN_DECLS


/*  beyond the edge of the brush, compared with its size  */
#define GIMP_STROKE_REACH 0.8


void   gimp_stroke_reach_limit (GeglBuffer *colors,
                                GeglBuffer *stroke,
                                gdouble     brush_size,
                                GeglBuffer *mask);


G_END_DECLS
