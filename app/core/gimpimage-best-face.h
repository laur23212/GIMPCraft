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

/* gimpimage-best-face.h — Takes a better face from another shot.
 *
 * exports: GimpBestFaceResult, gimp_image_take_better_face()
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpfacefinder.h, app/core/gimpimage-faces.h
 * rules:   Only between two photos of the same moment, and only for the person
 *          who is at the same place in both. That is on purpose: it repairs
 *          closed eyes, it must not put anyone into a photo they were not in.
 *          Do not add a way around gimp_best_face_match_shots().
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#pragma once

#include "gimpfaceeffects.h"


typedef enum
{
  GIMP_BEST_FACE_DONE,
  GIMP_BEST_FACE_NO_FACE,        /*  in this photo                          */
  GIMP_BEST_FACE_OTHER_SCENE,    /*  the photos are not of the same moment  */
  GIMP_BEST_FACE_NOT_THERE,      /*  nobody is at this place in the other   */
  GIMP_BEST_FACE_NOT_BETTER      /*  everyone looks as good already         */
} GimpBestFaceResult;


/*  How open the eyes are, about 0.3 is usual and less than 0.15 is closed. The
 *  points of a face are not enough, they hardly move when someone blinks: this
 *  also looks if there is an eye, or only skin.
 */
gdouble            gimp_face_get_eyes_open     (GeglBuffer      *photo,
                                                const GimpFace  *face);

/*  From places in @photo to those in @other: x' = m[0] * x + m[1] * y + m[2],
 *  y' = m[3] * x + m[4] * y + m[5]. Returns FALSE if they do not show the same
 *  scene. The faces are not looked at.
 */
gboolean           gimp_best_face_match_shots  (GeglBuffer      *photo,
                                                const GArray    *photo_faces,
                                                GeglBuffer      *other,
                                                const GArray    *other_faces,
                                                gdouble          m[6]);

/*  @face can be GIMP_ALL_FACES: everyone whose eyes are more open in the other
 *  shot
 */
GimpBestFaceResult gimp_image_take_better_face (GimpImage       *image,
                                                GeglBuffer      *other,
                                                gint             face);
