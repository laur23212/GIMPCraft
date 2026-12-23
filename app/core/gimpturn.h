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

/* gimpturn.h — The geometry of turned pictures and boxes.
 *
 * exports: gimp_turn_get_matrix, gimp_turn_to_level_line,
 *          gimp_turn_frame_fits, gimp_turn_get_limit,
 *          gimp_turn_get_box, gimp_turn_set_box
 * used_by: app/core/gimpimage-transform.c, app/display/gimptoolrectangle.c,
 *          app/tools/gimpcroptool.c, app/tools/gimpunifiedtransformtool.c
 * rules:   No GUI in here. Angles are in degrees, and clockwise on the
 *          screen. The picture turns around its center, the frame never does.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | crop | created
 */

#pragma once


/*  The edge of a turned picture is a mix of picture and nothing. A frame
 *  stays away from it by this many pixels, which also leaves room to round it.
 */
#define GIMP_TURN_MARGIN 1.0


/*  A frame: left, top, right, bottom  */
typedef gdouble GimpTurnFrame[4];

/*  A box in numbers. The size is negative if the box is mirrored.  */
typedef struct
{
  gdouble width;
  gdouble height;
  gdouble angle;
} GimpTurnBox;


void      gimp_turn_get_matrix    (gdouble              width,
                                   gdouble              height,
                                   gdouble              angle,
                                   GimpMatrix3         *matrix);

gdouble   gimp_turn_to_level_line (gdouble              x1,
                                   gdouble              y1,
                                   gdouble              x2,
                                   gdouble              y2);

gboolean  gimp_turn_frame_fits    (gdouble              width,
                                   gdouble              height,
                                   gdouble              angle,
                                   const GimpTurnFrame  frame,
                                   gdouble              margin);

gdouble   gimp_turn_get_limit     (gdouble              width,
                                   gdouble              height,
                                   gdouble              angle,
                                   const GimpTurnFrame  from,
                                   const GimpTurnFrame  to);

/*  The corners are: top left, top right, bottom left, bottom right  */
void      gimp_turn_get_box       (const GimpVector2    corners[4],
                                   GimpTurnBox         *box);
gboolean  gimp_turn_set_box       (GimpVector2          corners[4],
                                   const GimpTurnBox   *box);
