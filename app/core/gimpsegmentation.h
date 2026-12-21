/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpsegmentation.h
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

G_BEGIN_DECLS


/*  All the masks are "Y float" buffers in the coordinates of @colors.
 *  The returned buffers have the extent of @colors.
 */

GeglBuffer * gimp_segmentation_grow_stroke      (GeglBuffer          *colors,
                                                 GeglBuffer          *selection,
                                                 gint                 selection_x,
                                                 gint                 selection_y,
                                                 GeglBuffer          *stroke,
                                                 gboolean             subtract,
                                                 gboolean             smooth_edges);

GeglBuffer * gimp_segmentation_select_object    (GeglBuffer          *colors,
                                                 const GeglRectangle *bounds,
                                                 gboolean             smooth_edges);

GeglBuffer * gimp_segmentation_snap_to_edges    (GeglBuffer          *colors,
                                                 GeglBuffer          *mask,
                                                 gint                 radius,
                                                 gboolean             smooth_edges);

GeglBuffer * gimp_segmentation_refine_edges     (GeglBuffer          *colors,
                                                 GeglBuffer          *mask,
                                                 gint                 radius);

void         gimp_segmentation_smooth_edges     (GeglBuffer          *colors,
                                                 GeglBuffer          *mask);


G_END_DECLS
