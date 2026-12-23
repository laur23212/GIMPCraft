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

/* gimpmaskedges.h — Makes the edges of a selection rounder, softer or harder.
 *
 * exports: GimpMaskEdges, gimp_mask_edges_adjust(),
 *          gimp_mask_edges_keep_place()
 * used_by: app/dialogs/refine-edge-dialog.c → preview and OK
 *          app/tests/test-mask-edges.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | refine-edge | created
 */

#pragma once

G_BEGIN_DECLS


/*  zero changes nothing  */
typedef struct
{
  gdouble smooth;    /*  pixels                    */
  gdouble feather;   /*  pixels                    */
  gdouble contrast;  /*  0.0 to 1.0                */
  gdouble shift;     /*  pixels, outwards if > 0   */
} GimpMaskEdges;


GeglBuffer * gimp_mask_edges_adjust     (GeglBuffer          *mask,
                                         const GimpMaskEdges *edges,
                                         gdouble              scale);

gboolean     gimp_mask_edges_keep_place (const GimpMaskEdges *edges);


G_END_DECLS
