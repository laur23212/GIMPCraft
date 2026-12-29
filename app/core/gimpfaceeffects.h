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

/* gimpfaceeffects.h — Reshapes faces, changes their expression, dresses them up.
 *
 * exports: GimpFace, GimpFaceEffect, gimp_face_effects_get_area(),
 *          gimp_face_effects_render(), gimp_face_get_frame()
 * used_by: app/core/gimpimage-faces.c, app/display/gimpeasyfaces.c
 * related: app/core/gimpfacefinder.cc — finds the points of faces
 * rules:   only GLib and Cairo, so that it can be tried without GIMP
 *          the order of GimpFaceEffect is saved in XCF files: only add to its
 *          end, before GIMP_FACE_N_EFFECTS
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | face effects | created
 */

#pragma once

#include <cairo.h>
#include <glib.h>

G_BEGIN_DECLS


#define GIMP_FACE_N_POINTS 468   /*  of the face mesh of MediaPipe  */

typedef struct
{
  gfloat points[GIMP_FACE_N_POINTS][2];
  gfloat iris[2][2];             /*  the left one in the picture is first  */
} GimpFace;

typedef enum
{
  /*  -1 .. 1  */
  GIMP_FACE_NOSE_LENGTH,
  GIMP_FACE_NOSE_SIZE,
  GIMP_FACE_EYES_SIZE,
  GIMP_FACE_MOUTH_SIZE,
  GIMP_FACE_LIPS,
  GIMP_FACE_WIDTH,
  GIMP_FACE_CHIN,
  GIMP_FACE_FOREHEAD,

  /*  0 .. 1  */
  GIMP_FACE_SMILE,
  GIMP_FACE_SAD,
  GIMP_FACE_ANGRY,
  GIMP_FACE_SURPRISED,
  GIMP_FACE_SMUG,

  GIMP_FACE_PINOCCHIO,
  GIMP_FACE_TINY,
  GIMP_FACE_BIG_MOUTH,
  GIMP_FACE_BUG_EYES,
  GIMP_FACE_ALIEN,
  GIMP_FACE_BALLOON,
  GIMP_FACE_SWIRL,
  GIMP_FACE_CHISELED,
  GIMP_FACE_ANIME,

  GIMP_FACE_CAT,
  GIMP_FACE_DOG,
  GIMP_FACE_BUNNY,
  GIMP_FACE_FLOWERS,
  GIMP_FACE_CROWN,
  GIMP_FACE_ANGEL,
  GIMP_FACE_DEVIL,
  GIMP_FACE_SANTA,
  GIMP_FACE_SUNGLASSES,
  GIMP_FACE_HEART_EYES,
  GIMP_FACE_STAR_EYES,
  GIMP_FACE_HEARTS,
  GIMP_FACE_TEARS,
  GIMP_FACE_CLOWN,
  GIMP_FACE_FRECKLES,
  GIMP_FACE_DOLL_CHEEKS,
  GIMP_FACE_MUSTACHE,
  GIMP_FACE_BEARD,

  GIMP_FACE_PARTY,
  GIMP_FACE_WIZARD,
  GIMP_FACE_TOP_HAT,
  GIMP_FACE_COWBOY,
  GIMP_FACE_PIRATE,
  GIMP_FACE_GRADUATE,
  GIMP_FACE_CHEF,
  GIMP_FACE_VIKING,
  GIMP_FACE_UNICORN,
  GIMP_FACE_REINDEER,
  GIMP_FACE_GLASSES,
  GIMP_FACE_EYE_PATCH,
  GIMP_FACE_HERO,
  GIMP_FACE_BUTTERFLIES,
  GIMP_FACE_BOW_TIE,

  /*  Where an eye looks, the left one in the picture is first. x and y of the
   *  place are the sine of the angle to the camera, all zero looks into it. 1 is
   *  all the way from where it looks in the photo
   */
  GIMP_FACE_GAZE_LEFT,
  GIMP_FACE_GAZE_RIGHT,

  /*  0 .. 1, like Dafin has them. New ones go here, see above  */
  GIMP_FACE_CUTOUT,
  GIMP_FACE_JELLY,
  GIMP_FACE_MEWING,
  GIMP_FACE_WIDE_MOUTH,
  GIMP_FACE_FISHEYE,

  /*  0 .. 1, feelings as in life, see gimpfaceemotion.h  */
  GIMP_FACE_REAL_SMILE,
  GIMP_FACE_REAL_SURPRISED,
  GIMP_FACE_REAL_SAD,
  GIMP_FACE_REAL_ANGRY,

  GIMP_FACE_N_EFFECTS
} GimpFaceEffect;

#define GIMP_FACE_N_SHAPES  (GIMP_FACE_FOREHEAD + 1)

/*  Where the user has put something the face wears, compared with the place that
 *  was found for it. All zero is that place. x and y are measured like
 *  everything in the frame of the face
 */
typedef struct
{
  gfloat x, y;
  gfloat turn;    /*  radians                                       */
  gfloat size;    /*  1 is twice as large, -1 is half as large      */
} GimpFacePlace;

#define GIMP_FACE_PLACE_MAX_DISTANCE 5.0
#define GIMP_FACE_PLACE_MAX_SIZE     2.0
/*  together they are the half axes of an ellipse  */
#define GIMP_FACE_GAZE_MAX_SIDE      0.62
#define GIMP_FACE_GAZE_MAX_UP        0.34

/*  Where a face is: from the middle between the eyes, how far to go for one eye
 *  distance to the right and one down
 */
typedef struct
{
  gdouble x, y;
  gdouble right[2];
  gdouble down[2];
  gdouble size;
} GimpFaceFrame;


void       gimp_face_get_frame        (const GimpFace        *face,
                                       GimpFaceFrame         *frame);

/*  Can it be moved, or does it belong to one place in the face?  */
gboolean   gimp_face_effect_has_place (GimpFaceEffect         effect);
/*  What it covers at the place that was found, in the frame of the face  */
gboolean   gimp_face_effect_get_box   (const GimpFace        *face,
                                       GimpFaceEffect         effect,
                                       gdouble                amount,
                                       cairo_rectangle_t     *box);
/*  From the frame of the face, where @box is, to the photo, and back  */
void       gimp_face_place_to_matrix  (const GimpFace        *face,
                                       GimpFaceEffect         effect,
                                       const GimpFacePlace   *place,
                                       cairo_matrix_t        *matrix);
void       gimp_face_place_from_matrix
                                      (const GimpFace        *face,
                                       GimpFaceEffect         effect,
                                       const cairo_matrix_t  *matrix,
                                       GimpFacePlace         *place);

/*  Where an eye looks in the photo. FALSE when it is closed, or too small  */
gboolean   gimp_face_get_gaze         (const GimpFace        *face,
                                       gint                   eye,
                                       const gfloat          *src,
                                       gint                   x,
                                       gint                   y,
                                       gint                   width,
                                       gint                   height,
                                       GimpFacePlace         *gaze);

void       gimp_face_gaze_clamp       (GimpFacePlace         *gaze);

/*  @amounts and @places can be NULL  */
void       gimp_face_effects_get_area (const GimpFace        *face,
                                       const gfloat          *amounts,
                                       const GimpFacePlace   *places,
                                       cairo_rectangle_int_t *area);

void       gimp_face_effects_render   (const GimpFace        *face,
                                       const gfloat          *amounts,
                                       const GimpFacePlace   *places,
                                       const gfloat          *src,
                                       gfloat                *dest,
                                       gint                   x,
                                       gint                   y,
                                       gint                   width,
                                       gint                   height);


G_END_DECLS
