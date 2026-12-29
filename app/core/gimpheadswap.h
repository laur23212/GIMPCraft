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

/* gimpheadswap.h — Where to cut, to take a whole head from another shot
 *
 * exports: GimpHeadImage, GimpHeadSwap, gimp_head_align(),
 *          gimp_head_swap_find(), gimp_head_swap_get()
 * used_by: app/core/gimpimage-best-face.c
 * rules:   only GLib and numbers, so that it can be tested alone. The head is
 *          never bent: all of it moves like the shoulders, and only the wall
 *          around it follows the wall of the photo.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-29 | whole heads | created
 */

#pragma once


#define GIMP_HEAD_N_ANGLES 360


/*  R'G'B', three floats for each pixel  */
typedef struct
{
  gfloat *data;
  gint    width;
  gint    height;
} GimpHeadImage;

typedef struct
{
  gdouble wall[6];                     /*  photo → shot, for what is behind  */
  gdouble body[6];                     /*  the same for the person           */
  gdouble x, y;                        /*  the middle of the head            */
  gdouble size;                        /*  from the forehead to the chin     */
  gdouble edge[GIMP_HEAD_N_ANGLES];    /*  how far it goes, for each degree  */
  gdouble gain[3];                     /*  makes the shot as bright          */
  gdouble mismatch;                    /*  along the cut: 0.02 is not seen,
                                        *  more than 0.08 is                 */
  gdouble worst;                       /*  the same where it fits least: an
                                        *  edge is seen from about 0.09      */
} GimpHeadSwap;


/*  Makes @m (photo → shot) exact. @weight is 0 where people are, or NULL.
 *  Returns how much both differ then, from 0 to 1. @wide looks farther around.
 *  @same_place can be NULL: TRUE only if many pieces of the wall agree.
 */
gdouble  gimp_head_align     (const GimpHeadImage *photo,
                              const GimpHeadImage *shot,
                              const gfloat        *weight,
                              gboolean             wide,
                              gdouble              m[6],
                              gboolean            *same_place);

/*  @oval and @new_oval are the outlines of the face in both, @others and
 *  @new_others the outlines of all other faces, one after the other. All have
 *  @n_oval points. @wall is from gimp_head_align(). Returns FALSE if another
 *  face is in the way.
 */
gboolean gimp_head_swap_find (const GimpHeadImage *photo,
                              const GimpHeadImage *shot,
                              const gdouble        wall[6],
                              const gdouble      (*oval)[2],
                              const gdouble      (*new_oval)[2],
                              gint                 n_oval,
                              const gdouble      (*others)[2],
                              gint                 n_others,
                              const gdouble      (*new_others)[2],
                              gint                 n_new_others,
                              GimpHeadSwap        *swap);

/*  For another size of the photo and the shot  */
void     gimp_head_swap_scale (GimpHeadSwap       *swap,
                               gdouble             photo_scale,
                               gdouble             photo_x,
                               gdouble             photo_y,
                               gdouble             shot_scale,
                               gdouble             shot_x,
                               gdouble             shot_y);

/*  Returns how much of the shot is seen at this place of the photo, and which
 *  place of the shot that is
 */
gdouble  gimp_head_swap_get  (const GimpHeadSwap  *swap,
                              gdouble              x,
                              gdouble              y,
                              gdouble             *shot_x,
                              gdouble             *shot_y);
