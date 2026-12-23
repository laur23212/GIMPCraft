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

/* gimpmatte.h — Takes the old background out of soft edges.
 *
 * exports: gimp_matte_remember(), gimp_matte_clean_colors()
 * used_by: app/dialogs/select-subject.c, refine-edge-dialog.c → remember
 *          app/actions/layers-commands.c → layers_via_selection
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | created
 */

#pragma once

G_BEGIN_DECLS


void   gimp_matte_remember     (GimpChannel *selection,
                                gboolean     edges,
                                GeglBuffer  *cleaned,
                                gint         cleaned_x,
                                gint         cleaned_y);

void   gimp_matte_clean_colors (GimpChannel *selection,
                                GeglBuffer  *source,
                                gint         source_x,
                                gint         source_y,
                                GeglBuffer  *cutout,
                                gint         cutout_x,
                                gint         cutout_y);


G_END_DECLS
