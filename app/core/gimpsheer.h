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

/* gimpsheer.h — How much a thin cloth covers of what is behind it.
 *
 * exports: gimp_sheer_refine_mask()
 * used_by: app/dialogs/refine-edge-dialog.c → preview and OK
 *          app/tests/test-sheer.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | see-through | created
 */

#pragma once

G_BEGIN_DECLS


GeglBuffer * gimp_sheer_refine_mask (GeglBuffer  *colors,
                                     GeglBuffer  *mask,
                                     GeglBuffer  *outside,
                                     GeglBuffer  *painted,
                                     gint         feather,
                                     GeglBuffer **cleaned);


G_END_DECLS
