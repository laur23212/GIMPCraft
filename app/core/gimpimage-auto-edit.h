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

/* gimpimage-auto-edit.h — Whole edits of a photo in one step.
 *
 * exports: see below
 * used_by: app/display/gimpeasyauto.c, app/display/gimpeasypanel.c,
 *          app/core/gimpimage-scene.c
 * related: app/core/gimpimage-photo-jobs.h, app/operations/gimplightcolor.h
 * rules:   Like for all photo jobs: one step to undo, the photo itself stays
 *          unchanged, and what is there already is changed, not added again.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#pragma once

#include "operations/gimplightcolor.h"


#define GIMP_PHOTO_JOB_LIGHT      "light"
#define GIMP_PHOTO_JOB_MATCH      "match-colors"
#define GIMP_PHOTO_JOB_COLOR_POP  "color-pop"
#define GIMP_PHOTO_JOB_FRONT      "front"
#define GIMP_PHOTO_JOB_STICKER    "sticker"


/*  Saved as a number, only add to the end  */
typedef enum
{
  GIMP_AUTO_EDIT_NATURAL,
  GIMP_AUTO_EDIT_PEOPLE,
  GIMP_AUTO_EDIT_LANDSCAPE,
  GIMP_AUTO_EDIT_FOOD,
  GIMP_AUTO_EDIT_NIGHT,
  GIMP_AUTO_EDIT_PUNCHY,
  GIMP_AUTO_EDIT_PRODUCT,
  GIMP_AUTO_EDIT_OLD_PHOTO,
  GIMP_AUTO_EDIT_DOCUMENT,

  GIMP_AUTO_EDIT_N
} GimpAutoEdit;

/*  What a photo is like, all from 0 to 1  */
typedef struct
{
  gfloat dark[2];       /*  1 and 5 of 100 pixels are darker            */
  gfloat middle;
  gfloat light[2];      /*  5 and 1 of 100 are lighter                  */
  gfloat strong;        /*  how strong the colors are                   */
  gfloat warm;          /*  how much grays are too red ...              */
  gfloat green;         /*  ... or too green, negative for the opposite */
  gfloat haze;
} GimpPhotoStats;


/*  How the photo looks without the light, the look and the portrait jobs  */
GeglBuffer * gimp_image_render_plain_photo  (GimpImage                  *image);

/*  R'G'B'A float  */
void         gimp_photo_stats_get           (const gfloat               *pixels,
                                             gint                        n_pixels,
                                             GimpPhotoStats             *stats);
void         gimp_auto_edit_get_values      (GimpAutoEdit                edit,
                                             const GimpPhotoStats       *stats,
                                             GimpLightColorValues       *values);

/*  What the edit does to this photo. Looks at all of it  */
void         gimp_image_measure_auto_edit   (GimpImage                  *image,
                                             GimpAutoEdit                edit,
                                             GimpLightColorValues       *values);

/*  Returns the layer. @edit is -1 if the settings were only made by hand  */
GimpLayer  * gimp_image_get_auto_edit       (GimpImage                  *image,
                                             gint                       *edit,
                                             GimpLightColorValues       *values);
/*  -1 takes it away  */
GimpLayer  * gimp_image_set_auto_edit       (GimpImage                  *image,
                                             gint                        edit,
                                             const GimpLightColorValues *values);
void         gimp_image_set_light_value     (GimpImage                  *image,
                                             GimpLightColorValue         value,
                                             gdouble                     amount,
                                             gboolean                    push_undo);

/*  Finds the horizon, or walls. Returns FALSE if there is nothing to go by. The
 *  angle is how far to turn the photo, in degrees and clockwise.
 */
gboolean     gimp_image_find_tilt           (GimpImage                  *image,
                                             gdouble                    *angle);
/*  Turns it, and cuts off the empty corners  */
void         gimp_image_straighten          (GimpImage                  *image,
                                             GimpContext                *context,
                                             gdouble                     angle);

/*  Gives the photo the colors of the other one  */
GimpLayer  * gimp_image_match_colors        (GimpImage                  *image,
                                             GeglBuffer                 *other,
                                             const gchar                *name);

/*  Is it known what is in front? From a selection, or from an earlier job  */
gboolean     gimp_image_has_subject         (GimpImage                  *image);
/*  Where it is, "Y float" and as large as the image. From what is selected, or from
 *  what was cut out before. NULL if that is not known.
 */
GeglBuffer * gimp_image_get_subject         (GimpImage                  *image);
/*  The subject as a layer, with everything done to the photo. @below_scene: without
 *  the night, see gimpimage-scene.h. It is not added to the image.
 */
GimpLayer  * gimp_image_new_subject_layer   (GimpImage                  *image,
                                             GeglBuffer                 *subject,
                                             const gchar                *name,
                                             const gchar                *job,
                                             gboolean                    below_scene);
/*  These need it  */
GimpLayer  * gimp_image_color_pop           (GimpImage                  *image);
GimpLayer  * gimp_image_bring_to_front      (GimpImage                  *image);
GimpLayer  * gimp_image_make_sticker        (GimpImage                  *image);

/*  While a button is held down: only the photo  */
void         gimp_image_show_before         (GimpImage                  *image,
                                             gboolean                    before);
