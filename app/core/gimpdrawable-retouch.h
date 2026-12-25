/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpdrawable-retouch.h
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


gboolean     gimp_drawable_inpaint            (GimpDrawable        *drawable,
                                               GeglBuffer          *mask,
                                               const GeglRectangle *bounds,
                                               GeglBuffer          *src_buffer,
                                               gint                 src_offset_x,
                                               gint                 src_offset_y,
                                               gboolean             search_far,
                                               gboolean             push_undo,
                                               const gchar         *undo_desc);

gboolean     gimp_drawable_erase_shadow       (GimpDrawable        *drawable,
                                               GeglBuffer          *mask,
                                               const GeglRectangle *bounds,
                                               gboolean             rest,
                                               gboolean             push_undo,
                                               const gchar         *undo_desc);

gboolean     gimp_drawable_patch              (GimpDrawable        *drawable,
                                               gint                 offset_x,
                                               gint                 offset_y,
                                               gboolean             to_destination,
                                               gdouble              adaptation,
                                               const gchar         *undo_desc);

gboolean     gimp_drawable_content_aware_move (GimpDrawable        *drawable,
                                               gint                 offset_x,
                                               gint                 offset_y,
                                               gboolean             keep_original,
                                               gdouble              adaptation,
                                               const gchar         *undo_desc);

gboolean     gimp_drawable_remove_red_eye     (GimpDrawable        *drawable,
                                               const GeglRectangle *area,
                                               const GeglRectangle *seed,
                                               gdouble              threshold,
                                               gdouble              darken,
                                               const gchar         *undo_desc);

gboolean     gimp_drawable_erase_similar      (GimpDrawable        *drawable,
                                               gint                 x,
                                               gint                 y,
                                               gboolean             contiguous,
                                               gboolean             antialias,
                                               gdouble              threshold,
                                               gdouble              opacity,
                                               gboolean             sample_merged,
                                               const gchar         *undo_desc);

gboolean     gimp_drawable_paint_over          (GimpDrawable        *drawable,
                                               GeglBuffer          *pixels,
                                               const gchar         *undo_desc);

void         gimp_image_mark_history_source   (GimpImage           *image);
gboolean     gimp_image_has_history_source    (GimpImage           *image);
GeglBuffer * gimp_drawable_get_history_state  (GimpDrawable        *drawable,
                                               gboolean             marked,
                                               gint                *offset_x,
                                               gint                *offset_y);
