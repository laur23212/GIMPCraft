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

/* gimpimage-faces.h — The faces in an image, and the layer with their effects.
 *
 * exports: see below
 * used_by: app/display/gimpeasyfaces.c, app/display/gimpeasypanel.c,
 *          app/display/gimpeasyportrait.c
 * related: app/core/gimpfaceeffects.h — what the effects are
 *          app/core/gimpimage-photo-jobs.h — the marks of the layers
 * rules:   The photo itself is never changed: all effects of all faces are on
 *          one layer, which also remembers how strong they are.
 *          The numbers of the faces go from left to right.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | face effects | created
 */

#pragma once

#include "gimpfaceeffects.h"


#define GIMP_ALL_FACES (-1)

/*  Looks for them if the photo has changed since the last time  */
gint             gimp_image_get_n_faces       (GimpImage      *image);
/*  Those which were found the last time, is fast  */
gint             gimp_image_get_n_known_faces (GimpImage      *image);
/*  Another number tells that they were looked for again  */
gint             gimp_image_get_faces_serial  (GimpImage      *image);
const GimpFace * gimp_image_get_face          (GimpImage      *image,
                                               gint            face);
gint             gimp_image_get_largest_face  (GimpImage      *image);
/*  the distance of the eyes, in pixels  */
gdouble          gimp_image_get_face_size     (GimpImage      *image,
                                               gint            face);

gdouble          gimp_image_get_face_effect   (GimpImage      *image,
                                               gint            face,
                                               GimpFaceEffect  effect);
/*  While a slider is dragged: @new_step the first time, and @draft always, then
 *  gimp_image_finish_face_effects()
 */
void             gimp_image_set_face_effect   (GimpImage      *image,
                                               GimpContext    *context,
                                               gint            face,
                                               GimpFaceEffect  effect,
                                               gdouble         amount,
                                               gboolean        new_step,
                                               gboolean        draft);
/*  Where something the face wears is, compared with the place that was found.
 *  Moving it works like a slider: @new_step, @draft, and finish at the end
 */
void             gimp_image_get_face_place    (GimpImage      *image,
                                               gint            face,
                                               GimpFaceEffect  effect,
                                               GimpFacePlace  *place);
void             gimp_image_set_face_place    (GimpImage      *image,
                                               GimpContext    *context,
                                               gint            face,
                                               GimpFaceEffect  effect,
                                               const GimpFacePlace *place,
                                               gboolean        new_step,
                                               gboolean        draft);
/*  Where an eye looks in the photo, 0 is the left one. FALSE when that can't be
 *  changed. @gaze can be NULL
 */
gboolean         gimp_image_get_face_gaze     (GimpImage      *image,
                                               gint            face,
                                               gint            eye,
                                               GimpFacePlace  *gaze);
void             gimp_image_finish_face_effects
                                              (GimpImage      *image);
/*  Not where the eyes look, that is a repair  */
void             gimp_image_clear_face_effects
                                              (GimpImage      *image,
                                               GimpContext    *context,
                                               gint            face);

/*  Keeps the effects right when the photo below them is changed  */
void             gimp_image_set_faces_live    (GimpImage      *image,
                                               gboolean        live);

/*  R'G'B' of @size * @size. @effect can be GIMP_FACE_N_EFFECTS, for none  */
GdkPixbuf      * gimp_image_get_face_preview  (GimpImage      *image,
                                               gint            face,
                                               GimpFaceEffect  effect,
                                               gdouble         amount,
                                               gint            size);

/*  Adds the lips, the eyes ... to the mask of a portrait layer. Returns FALSE if
 *  there is nothing to paint, like teeth in a closed mouth.
 */
gboolean         gimp_image_paint_face_mask   (GimpImage      *image,
                                               GimpLayer      *layer,
                                               gint            face,
                                               gint            portrait_job);

/*  Looks for hair and clothes in the background, so that the two functions below
 *  are fast later
 */
void             gimp_image_prepare_person_parts (GimpImage *image);

/*  Selects the hair or the clothes of a face, or of everyone, in one step to undo.
 *  Returns FALSE if none was found, or if objects can't be found on this computer.
 *  Takes some seconds
 */
gboolean         gimp_image_select_hair       (GimpImage      *image,
                                               gint            face,
                                               const gchar    *undo_desc);
gboolean         gimp_image_select_clothes    (GimpImage      *image,
                                               gint            face,
                                               const gchar    *undo_desc);

/*  Does the mask of the layer color the hair of this face?  */
gboolean         gimp_image_layer_has_hair    (GimpImage      *image,
                                               GimpLayer      *layer,
                                               gint            face);

/*  Does the mask of the layer change this face, and @others too? That can be
 *  NULL. It does not look for the faces again, gimp_image_get_n_faces() does
 */
gboolean         gimp_image_layer_has_face    (GimpImage      *image,
                                               GimpLayer      *layer,
                                               gint            face,
                                               gboolean       *others);
/*  Moves what the layer does to this face to a new layer, which looks the same
 *  and is returned. If the layer is only for this face it stays as it is.
 */
GimpLayer      * gimp_image_split_face_layer  (GimpImage      *image,
                                               GimpLayer      *layer,
                                               gint            face);

/*  The skin below the chin, where no makeup is. NULL if it can't be seen  */
GeglColor      * gimp_image_get_neck_color    (GimpImage      *image,
                                               gint            face);
