/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppath-fit.h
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


/*  A stroke that follows a line drawn by hand. No point is further away from
 *  it than about @tolerance, except for shaky places.
 */
GimpStroke * gimp_bezier_stroke_new_fitted (const GimpCoords *points,
                                            gint              n_points,
                                            gdouble           tolerance,
                                            gboolean          closed);

/*  A stroke that goes through all points, in smooth curves except where
 *  @corners says so.
 */
GimpStroke * gimp_bezier_stroke_new_smooth (const GimpCoords *points,
                                            const gboolean   *corners,
                                            gint              n_points,
                                            gboolean          closed);
