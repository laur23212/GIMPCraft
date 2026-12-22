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

/* gimpobjectfinder.h — Finds objects with a neural network.
 *
 * exports: gimp_object_finder_find()
 * used_by: app/tools/gimppaintselecttool.c → gimp_paint_select_tool_select
 * rules:   returns NULL when there is no network, callers need a fallback
 *          only call it from the main thread, it keeps the last image
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | object-selection | created
 */

#pragma once

G_BEGIN_DECLS


GeglBuffer * gimp_object_finder_find (GeglBuffer          *colors,
                                      const GeglRectangle *bounds,
                                      const gdouble       *points,
                                      gint                 n_points,
                                      gboolean             whole_object,
                                      gboolean             smooth_edges);


G_END_DECLS
