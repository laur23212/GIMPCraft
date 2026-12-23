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

/* gimpturn.c — The geometry of turned pictures and boxes.
 *
 * exports: gimp_turn_get_matrix, gimp_turn_to_level_line,
 *          gimp_turn_frame_fits, gimp_turn_get_limit,
 *          gimp_turn_get_box, gimp_turn_set_box
 * used_by: app/core/gimpimage-transform.c, app/display/gimptoolrectangle.c,
 *          app/tools/gimpcroptool.c, app/tools/gimpunifiedtransformtool.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | crop | created
 */

#include "config.h"

#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimp-transform-utils.h"
#include "gimpturn.h"


/**
 * gimp_turn_get_matrix:
 * @width:  the width of the picture
 * @height: the height of the picture
 * @angle:  how far it is turned, in degrees
 * @matrix: (out): from the picture as it is, to the turned one
 **/
void
gimp_turn_get_matrix (gdouble      width,
                      gdouble      height,
                      gdouble      angle,
                      GimpMatrix3 *matrix)
{
  g_return_if_fail (matrix != NULL);

  gimp_matrix3_identity (matrix);
  gimp_transform_matrix_rotate_center (matrix, width / 2.0, height / 2.0,
                                       gimp_deg_to_rad (angle));
}

/**
 * gimp_turn_to_level_line:
 *
 * Returns: how far to turn the picture, so that the line becomes level, or
 *          upright if it is nearer to that. Between -45 and 45 degrees.
 **/
gdouble
gimp_turn_to_level_line (gdouble x1,
                         gdouble y1,
                         gdouble x2,
                         gdouble y2)
{
  gdouble angle;

  if (x1 == x2 && y1 == y2)
    return 0.0;

  angle = gimp_rad_to_deg (atan2 (y2 - y1, x2 - x1));

  return 90.0 * rint (angle / 90.0) - angle;
}

/**
 * gimp_turn_frame_fits:
 *
 * @margin: how far the frame has to stay away from the edges
 *
 * Returns: %TRUE if there is picture everywhere in the @frame.
 **/
gboolean
gimp_turn_frame_fits (gdouble             width,
                      gdouble             height,
                      gdouble             angle,
                      const GimpTurnFrame frame,
                      gdouble             margin)
{
  gdouble c = cos (gimp_deg_to_rad (angle));
  gdouble s = sin (gimp_deg_to_rad (angle));
  gint    i;

  for (i = 0; i < 4; i++)
    {
      gdouble x = frame[(i & 1) ? 2 : 0] - width  / 2.0;
      gdouble y = frame[(i & 2) ? 3 : 1] - height / 2.0;

      /*  turn the corner back, to where the picture is a plain rectangle  */
      if (fabs (  x * c + y * s) > width  / 2.0 - margin + 1e-6 ||
          fabs (- x * s + y * c) > height / 2.0 - margin + 1e-6)
        return FALSE;
    }

  return TRUE;
}

/**
 * gimp_turn_get_limit:
 * @from: a frame that fits
 * @to:   the frame that is wanted
 *
 * Returns: how much of the way between the frames is possible, from 0.0 to
 *          1.0. As the picture has no dents, everything before it fits, too.
 **/
gdouble
gimp_turn_get_limit (gdouble             width,
                     gdouble             height,
                     gdouble             angle,
                     const GimpTurnFrame from,
                     const GimpTurnFrame to)
{
  /*  the edges are clean if the picture is not turned  */
  gdouble margin = angle == 0.0 ? 0.0 : GIMP_TURN_MARGIN;
  gdouble low    = 0.0;
  gdouble high   = 1.0;
  gint    i, j;

  if (gimp_turn_frame_fits (width, height, angle, to, margin))
    return 1.0;

  for (i = 0; i < 40; i++)
    {
      gdouble       middle = (low + high) / 2.0;
      GimpTurnFrame frame;

      for (j = 0; j < 4; j++)
        frame[j] = from[j] + middle * (to[j] - from[j]);

      if (gimp_turn_frame_fits (width, height, angle, frame, margin))
        low = middle;
      else
        high = middle;
    }

  return low;
}

/*  The middle between the top and the bottom edge, and between the left and
 *  the right one. For a box without perspective they are the edges.
 */
static void
get_axes (const GimpVector2  corners[4],
          GimpVector2       *right,
          GimpVector2       *down)
{
  right->x = (corners[1].x - corners[0].x + corners[3].x - corners[2].x) / 2.0;
  right->y = (corners[1].y - corners[0].y + corners[3].y - corners[2].y) / 2.0;
  down->x  = (corners[2].x - corners[0].x + corners[3].x - corners[1].x) / 2.0;
  down->y  = (corners[2].y - corners[0].y + corners[3].y - corners[1].y) / 2.0;
}

/**
 * gimp_turn_get_box:
 *
 * Tells the size and the angle of a box, as a user would describe them: a
 * mirrored box has a negative size, instead of standing upside down.
 **/
void
gimp_turn_get_box (const GimpVector2  corners[4],
                   GimpTurnBox       *box)
{
  GimpVector2 right, down;
  gdouble     area;

  g_return_if_fail (box != NULL);

  get_axes (corners, &right, &down);

  area        = right.x * down.y - right.y * down.x;
  box->width  = hypot (right.x, right.y);
  box->height = box->width > 0.0 ? area / box->width : 0.0;
  box->angle  = gimp_rad_to_deg (atan2 (right.y, right.x));

  if (area < 0.0 && fabs (box->angle) > 90.0)
    {
      box->width  = - box->width;
      box->height = - box->height;
      box->angle += box->angle > 0.0 ? -180.0 : 180.0;
    }
}

/**
 * gimp_turn_set_box:
 *
 * Resizes and turns a box around its center. If it is slanted, it stays so.
 *
 * Returns: %FALSE if the box is flat, before or after
 **/
gboolean
gimp_turn_set_box (GimpVector2        corners[4],
                   const GimpTurnBox *box)
{
  GimpTurnBox old;
  GimpVector2 center = { 0.0, 0.0 };
  gdouble     scale_x, scale_y;
  gdouble     c1, s1, c2, s2;
  gint        i;

  g_return_val_if_fail (box != NULL, FALSE);

  gimp_turn_get_box (corners, &old);

  if (fabs (old.width)  < 1e-6 || fabs (old.height)  < 1e-6 ||
      fabs (box->width) < 1e-6 || fabs (box->height) < 1e-6)
    return FALSE;

  scale_x = box->width  / old.width;
  scale_y = box->height / old.height;

  c1 = cos (gimp_deg_to_rad (old.angle));
  s1 = sin (gimp_deg_to_rad (old.angle));
  c2 = cos (gimp_deg_to_rad (box->angle));
  s2 = sin (gimp_deg_to_rad (box->angle));

  for (i = 0; i < 4; i++)
    {
      center.x += corners[i].x / 4.0;
      center.y += corners[i].y / 4.0;
    }

  for (i = 0; i < 4; i++)
    {
      gdouble dx = corners[i].x - center.x;
      gdouble dy = corners[i].y - center.y;
      gdouble x  = (  dx * c1 + dy * s1) * scale_x;
      gdouble y  = (- dx * s1 + dy * c1) * scale_y;

      corners[i].x = center.x + x * c2 - y * s2;
      corners[i].y = center.y + x * s2 + y * c2;
    }

  return TRUE;
}
