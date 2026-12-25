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

/* gimpcolorwarp.h — The color warper: a grid over the colors, and what it does.
 *
 * exports: GimpColorWarp, GimpColorWarper, gimp_color_warp_…
 * used_by: app/operations/gimpoperationcolorwarper.c,
 *          app/widgets/gimpcolorwarpview.c,
 *          app/propgui/gimppropgui-color-warper.c
 * rules:   the text is shared with Dafin (src/core/effects/ColorWarp.cpp):
 *          change the format or the math in both, and the shared test numbers
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | color-warper | created
 */

#pragma once


/*  Colors lie on a web (hue around, saturation outwards) and on a tone grid
 *  (one color axis across, brightness up). Moving a point of a grid moves all
 *  colors near it. Everything is kept in one text:
 *
 *    cw1|hsp|6x6|i,j,dx,dy,lum;...|i,j;...|6x6@240|i,j,dx,dy;...|i,j;...
 *
 *  version, model, size of the web (hues x saturations), its moved points, its
 *  pinned points, size of the tone grid (colors x brightness) @ the hue at its
 *  right, its moved points, its pinned points. No text is no change.
 */

#define GIMP_COLOR_WARP_MIN_HUES  3
#define GIMP_COLOR_WARP_MAX_HUES 24
#define GIMP_COLOR_WARP_MIN_SATS  2
#define GIMP_COLOR_WARP_MAX_SATS 16
#define GIMP_COLOR_WARP_MIN_TONE  2
#define GIMP_COLOR_WARP_MAX_TONE 16

#define GIMP_COLOR_WARP_MAX_NODES (1 + GIMP_COLOR_WARP_MAX_HUES * \
                                   GIMP_COLOR_WARP_MAX_SATS)


/*  What stays the same while hue and saturation change  */
typedef enum
{
  GIMP_COLOR_WARP_HSP,  /*  brightness as the eye sees it  */
  GIMP_COLOR_WARP_HSY,  /*  Rec. 709 luma                  */
  GIMP_COLOR_WARP_HSV   /*  the largest channel            */
} GimpColorWarpModel;

typedef struct
{
  gdouble  dx;      /*  web: in the color plane, x = sat cos hue, y = sat sin hue  */
  gdouble  dy;      /*  tone grid: across and up, both 0..1                        */
  gdouble  lum;     /*  web only: brightness, -1..1 stops                          */
  gboolean pinned;
} GimpColorWarpNode;

/*  One grid, either the web or the tone grid. In the web, node 0 is gray, and
 *  the others are ring by ring; in the tone grid they are row by row.
 */
typedef struct
{
  gboolean          tone;
  gint              across;  /*  hues, or columns                        */
  gint              up;      /*  saturations, or rows                    */
  gdouble           axis;    /*  tone grid: the hue at its right, degrees  */
  gint              n_nodes;
  GimpColorWarpNode nodes[GIMP_COLOR_WARP_MAX_NODES];
} GimpColorWarpGrid;

typedef struct
{
  GimpColorWarpModel model;
  GimpColorWarpGrid  web;
  GimpColorWarpGrid  tone;
} GimpColorWarp;

typedef struct
{
  gdouble x;
  gdouble y;
} GimpColorWarpPoint;

typedef struct
{
  gdouble hue;     /*  0..1  */
  gdouble sat;
  gdouble bright;
} GimpColorWarpHsb;

/*  Ready for many colors  */
typedef struct _GimpColorWarper GimpColorWarper;


void     gimp_color_warp_init         (GimpColorWarp            *warp);
void     gimp_color_warp_parse        (const gchar              *text,
                                       GimpColorWarp            *warp);
gchar  * gimp_color_warp_format       (const GimpColorWarp      *warp);
gboolean gimp_color_warp_is_identity  (const GimpColorWarp      *warp);

gint     gimp_color_warp_node         (const GimpColorWarpGrid  *grid,
                                       gint                      i,
                                       gint                      j);
gint     gimp_color_warp_node_i       (const GimpColorWarpGrid  *grid,
                                       gint                      node);
gint     gimp_color_warp_node_j       (const GimpColorWarpGrid  *grid,
                                       gint                      node);
void     gimp_color_warp_grid_resize  (GimpColorWarpGrid        *grid,
                                       gint                      across,
                                       gint                      up);

/*  where a point rests, and where it is now  */
GimpColorWarpPoint
         gimp_color_warp_home         (const GimpColorWarpGrid  *grid,
                                       gint                      node);
GimpColorWarpPoint
         gimp_color_warp_target       (const GimpColorWarpGrid  *grid,
                                       gint                      node);
gint     gimp_color_warp_nearest      (const GimpColorWarpGrid  *grid,
                                       GimpColorWarpPoint        at);

void     gimp_color_warp_to_hsb       (const gdouble            *rgb,
                                       GimpColorWarpModel        model,
                                       GimpColorWarpHsb         *hsb);
void     gimp_color_warp_from_hsb     (const GimpColorWarpHsb   *hsb,
                                       GimpColorWarpModel        model,
                                       gdouble                  *rgb);
GimpColorWarpPoint
         gimp_color_warp_place        (const GimpColorWarpGrid  *grid,
                                       const GimpColorWarpHsb   *hsb);

/*  The web as it is drawn, y up: red at the upper left, blue at the right, as
 *  in a vectorscope.
 */
GimpColorWarpPoint
         gimp_color_warp_web_to_view  (GimpColorWarpPoint        plane);
GimpColorWarpPoint
         gimp_color_warp_view_to_web  (GimpColorWarpPoint        view);

/*  The same change with another number of points; pins are lost  */
void     gimp_color_warp_resample     (GimpColorWarpGrid        *grid,
                                       gint                      across,
                                       gint                      up);

/*  How much each point follows the selected ones, 0..1. Without a lock (0) the
 *  grid stretches; with n, points which are n or more steps away stay.
 */
void     gimp_color_warp_weights      (const GimpColorWarpGrid  *grid,
                                       const gboolean           *selected,
                                       gint                      lock,
                                       gdouble                  *weights);
void     gimp_color_warp_drag         (GimpColorWarpGrid        *grid,
                                       const GimpColorWarpGrid  *start,
                                       const gdouble            *weights,
                                       gdouble                   dx,
                                       gdouble                   dy);

GimpColorWarper *
         gimp_color_warper_new        (const GimpColorWarp      *warp);
void     gimp_color_warper_free       (GimpColorWarper          *warper);
/*  Returns FALSE if the color stays exactly as it is. Colors are display RGB.  */
gboolean gimp_color_warper_apply      (const GimpColorWarper    *warper,
                                       const gdouble            *in,
                                       gdouble                  *out);
