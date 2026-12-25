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

/* gimpcolorwarpview.h — The grid of the color warper, to look at and to drag.
 *
 * exports: GimpColorWarpView, gimp_color_warp_view_…
 * used_by: app/propgui/gimppropgui-color-warper.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | color-warper | created
 */

#pragma once


#define GIMP_TYPE_COLOR_WARP_VIEW            (gimp_color_warp_view_get_type ())
G_DECLARE_FINAL_TYPE (GimpColorWarpView, gimp_color_warp_view,
                      GIMP, COLOR_WARP_VIEW, GtkDrawingArea)


/*  what is selected, the numbers are about the point which was taken last  */
typedef struct
{
  gint     n_selected;
  gboolean pinned;
  gdouble  lum;
  /*  web: hue in degrees and saturation; tone grid: color -1..1, brightness  */
  gdouble  from[2];
  gdouble  to[2];
} GimpColorWarpSelection;


/*  "property_name" is a text property of "config", see
 *  operations/gimpcolorwarp.h. Signals: "selection-changed" when something in
 *  GimpColorWarpSelection changes, or the size of the grid.
 */
GtkWidget * gimp_color_warp_view_new            (GObject           *config,
                                                 const gchar       *property_name);

/*  colors of the image before the change, R'G'B' doubles  */
void        gimp_color_warp_view_set_samples    (GimpColorWarpView *view,
                                                 const gdouble     *rgb,
                                                 gint               n_samples);

void        gimp_color_warp_view_set_tone       (GimpColorWarpView *view,
                                                 gboolean           tone);
gboolean    gimp_color_warp_view_get_tone       (GimpColorWarpView *view);
/*  0: the grid stretches; n: points n or more steps away stay  */
void        gimp_color_warp_view_set_lock       (GimpColorWarpView *view,
                                                 gint               lock);

void        gimp_color_warp_view_get_grid       (GimpColorWarpView *view,
                                                 gint              *across,
                                                 gint              *up,
                                                 gint              *axis,
                                                 gint              *model);
void        gimp_color_warp_view_set_grid       (GimpColorWarpView *view,
                                                 gint               across,
                                                 gint               up);
void        gimp_color_warp_view_set_axis       (GimpColorWarpView *view,
                                                 gint               axis);
void        gimp_color_warp_view_set_model      (GimpColorWarpView *view,
                                                 gint               model);

void        gimp_color_warp_view_get_selection  (GimpColorWarpView      *view,
                                                 GimpColorWarpSelection *selection);
void        gimp_color_warp_view_set_lum        (GimpColorWarpView *view,
                                                 gdouble            lum);
void        gimp_color_warp_view_toggle_pins    (GimpColorWarpView *view);
/*  all points of the same ring (row), or else of the same spoke (column)  */
void        gimp_color_warp_view_select_line    (GimpColorWarpView *view,
                                                 gboolean           ring);
void        gimp_color_warp_view_reset_selected (GimpColorWarpView *view);
void        gimp_color_warp_view_reset_grid     (GimpColorWarpView *view);

/*  Drag a color of the image: "rgb" is what it was before the change, the
 *  distances are pixels of the screen.
 */
void        gimp_color_warp_view_pick_start     (GimpColorWarpView *view,
                                                 const gdouble     *rgb);
void        gimp_color_warp_view_pick_move      (GimpColorWarpView *view,
                                                 gdouble            dx,
                                                 gdouble            dy);
void        gimp_color_warp_view_pick_end       (GimpColorWarpView *view);
