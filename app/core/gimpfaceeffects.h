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

  GIMP_FACE_N_EFFECTS
} GimpFaceEffect;

#define GIMP_FACE_N_SHAPES  (GIMP_FACE_FOREHEAD + 1)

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

void       gimp_face_effects_get_area (const GimpFace        *face,
                                       cairo_rectangle_int_t *area);

void       gimp_face_effects_render   (const GimpFace        *face,
                                       const gfloat          *amounts,
                                       const gfloat          *src,
                                       gfloat                *dest,
                                       gint                   x,
                                       gint                   y,
                                       gint                   width,
                                       gint                   height);


G_END_DECLS
