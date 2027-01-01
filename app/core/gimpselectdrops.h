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

/* gimpselectdrops.h — Selects little by little, while the pointer moves.
 *
 * exports: GimpSelectDrops, gimp_select_drops_new(), _add(), _get_area(), _get_mask(),
 *          _free()
 * used_by: app/tools/gimppaintselecttool.c, app/tests/test-select-drops.c
 * rules:   fast enough for each move of the pointer, whatever the size of the image
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | live selection brushes | created
 */

#pragma once

G_BEGIN_DECLS


typedef struct _GimpSelectDrops GimpSelectDrops;


/*  All places and areas are in the coordinates of @colors, and nobody may write to
 *  it. @selection is what was selected before, its pixel @selection_x, @selection_y
 *  is the first one of @colors. @radius is the one of the brush
 */
GimpSelectDrops * gimp_select_drops_new      (GeglBuffer          *colors,
                                              GeglBuffer          *selection,
                                              gint                 selection_x,
                                              gint                 selection_y,
                                              gdouble              radius,
                                              gboolean             subtract);
void              gimp_select_drops_free     (GimpSelectDrops     *drops);

/*  Lets one drop fall. It spreads a little, and stops at edges. FALSE if nothing
 *  has changed
 */
gboolean          gimp_select_drops_add      (GimpSelectDrops     *drops,
                                              gdouble              x,
                                              gdouble              y,
                                              GeglRectangle       *changed);

/*  For the screen: what the drops cover in @area, as "Y float". @area is in pixels
 *  of an image in @scale, the colors begin at @x, @y in the image
 */
void              gimp_select_drops_get_area (GimpSelectDrops     *drops,
                                              gint                 x,
                                              gint                 y,
                                              const GeglRectangle *area,
                                              gdouble              scale,
                                              gfloat              *pixels);

/*  What to add to the selection, or to take away from it, with exact edges. Its
 *  first pixel belongs to @x, @y. NULL if nothing was painted on
 */
GeglBuffer      * gimp_select_drops_get_mask (GimpSelectDrops     *drops,
                                              gboolean             antialias,
                                              gint                *x,
                                              gint                *y);


G_END_DECLS
