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

/* gimpimage-photo-jobs.h — What Easy Mode does to photos, as layers.
 *
 * exports: see below
 * used_by: app/display/gimpeasypanel.c, app/tests/test-photo-jobs.c
 * rules:   Every job is one step to undo. The photo itself is never changed:
 *          each job is a layer of its own, which has a mark that says what it
 *          is, so that the next click changes it instead of adding another one.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | portrait jobs | created
 */

#pragma once


/*  How the layers of jobs are marked, saved in XCF files  */
#define GIMP_PHOTO_JOB_PORTRAIT   "portrait"
/*  a portrait layer with the job "hair", for clothes  */
#define GIMP_PHOTO_JOB_CLOTHES    "clothes"
#define GIMP_PHOTO_JOB_FACES      "faces"
/*  from another shot, see gimpimage-best-face.h  */
#define GIMP_PHOTO_JOB_BETTER_FACE "better-face"
#define GIMP_PHOTO_JOB_LOOK       "look"
#define GIMP_PHOTO_JOB_BACKGROUND "background"
#define GIMP_PHOTO_JOB_EDGE       "edge"
#define GIMP_PHOTO_JOB_BORDER     "border"
/*  the recommended blur of a background, it fits the size of the photo  */
#define GIMP_BACKGROUND_BLUR_DEFAULT 0.5

/*  what was painted in Easy Mode  */
/*  see gimpimage-blend.h  */
#define GIMP_PHOTO_JOB_BLEND      "blend"
#define GIMP_PHOTO_JOB_DRAWING    "drawing"
#define GIMP_PHOTO_JOB_STICKER    "sticker"
/*  petals, light: see gimpimage-petals.h  */
#define GIMP_PHOTO_JOB_PETALS     "petals"
/*  see gimpimage-scene.h  */
#define GIMP_PHOTO_JOB_CLONE      "clone"
#define GIMP_PHOTO_JOB_PHANTOM    "phantom"
#define GIMP_PHOTO_JOB_NIGHT      "night"
#define GIMP_PHOTO_JOB_FISHEYE    "fisheye"

void        gimp_layer_set_photo_job       (GimpLayer     *layer,
                                            const gchar   *job);
/*  @job can be NULL, for any  */
gboolean    gimp_layer_has_photo_job       (GimpLayer     *layer,
                                            const gchar   *job);
gboolean    gimp_layer_is_decoration       (GimpLayer     *layer);
/*  a clone, a ghost, the night or the fisheye  */
gboolean    gimp_layer_is_scene            (GimpLayer     *layer);
/*  The layers which change something at one place in @photo, like the hair. They
 *  go where it goes. Empty if @photo is not the photo. Free the list
 */
GList     * gimp_image_get_photo_edits     (GimpImage     *image,
                                            GimpLayer     *photo);
GimpLayer * gimp_image_find_photo_job      (GimpImage     *image,
                                            const gchar   *job);
gint        gimp_image_get_portrait_index  (GimpImage     *image);
/*  where a new text or shape goes, -1 if there are no effects above the
 *  selected layer
 */
gint        gimp_image_get_index_above_effects
                                           (GimpImage     *image);
void        gimp_image_make_rgb            (GimpImage     *image);
/*  without the look, the portrait layers and the texts  */
GeglBuffer * gimp_image_render_photo       (GimpImage     *image);

/*  With several people there can be one for each of them  */
gboolean    gimp_layer_is_portrait_layer   (GimpLayer     *layer,
                                            gint           job);
GimpLayer * gimp_image_find_portrait_layer (GimpImage     *image,
                                            gint           job);
GimpLayer * gimp_image_add_portrait_layer  (GimpImage     *image,
                                            const gchar   *name,
                                            const gchar   *icon_name,
                                            gint           job,
                                            gint           radius,
                                            GeglColor     *color,
                                            gdouble        opacity);
void        gimp_portrait_layer_set_color  (GimpLayer     *layer,
                                            GeglColor     *color);
GeglColor * gimp_portrait_layer_get_color  (GimpLayer     *layer);
/*  Moves, resizes and softens the area of the layer. @base is its mask as it was
 *  before that. All values go from -1.0 to 1.0, 0.0 changes nothing. @unit is the
 *  distance of the eyes in pixels, or what fits as well
 */
void        gimp_portrait_layer_adjust_area
                                           (GimpLayer     *layer,
                                            GeglBuffer    *base,
                                            gdouble        x,
                                            gdouble        y,
                                            gdouble        size,
                                            gdouble        soft,
                                            gdouble        unit,
                                            gboolean       push_undo);
/*  what is selected, or everything  */
void        gimp_portrait_layer_set_area   (GimpLayer     *layer,
                                            gboolean       everywhere);

/*  @look is a GimpPhotoLook, or -1 for none  */
gint        gimp_image_get_photo_look      (GimpImage     *image,
                                            GimpLayer    **layer);
GimpLayer * gimp_image_set_photo_look      (GimpImage     *image,
                                            gint           look,
                                            const gchar   *name);

GimpLayer * gimp_image_get_photo           (GimpImage     *image);
/*  An empty layer to paint on, above the selected one. The one that is there
 *  already, if there is one.
 */
/*  below texts, stickers and the border  */
gint        gimp_image_get_index_above_photos (GimpImage *image);
GimpLayer * gimp_image_get_drawing_layer   (GimpImage     *image);
/*  it is known what is in front, also from a background that was changed  */
gboolean    gimp_image_photo_is_cut_out    (GimpImage     *image);

/*  These need a selection, or a photo that is already cut out  */
GimpLayer * gimp_image_blur_background     (GimpImage     *image,
                                            gdouble        amount);
/*  From 0.0 to 1.0, or -1.0 if the background is not blurred. It is kept with
 *  the layer, so it can be changed later, also in a file that is opened again.
 */
gdouble     gimp_image_get_background_blur (GimpImage     *image);
void        gimp_image_set_background_blur (GimpImage     *image,
                                            gdouble        amount,
                                            gboolean       push_undo);
GimpLayer * gimp_image_color_background    (GimpImage     *image,
                                            GeglColor     *color);
GimpLayer * gimp_image_replace_background  (GimpImage     *image,
                                            GimpContext   *context,
                                            GimpLayer     *picture);

/*  Puts the picture where the selection is  */
GimpLayer * gimp_image_fill_with_picture   (GimpImage     *image,
                                            GimpContext   *context,
                                            GimpLayer     *picture);

gboolean    gimp_image_fit_shape           (GimpImage     *image,
                                            GimpContext   *context,
                                            gint           ratio_width,
                                            gint           ratio_height);
void        gimp_image_add_border          (GimpImage     *image,
                                            GimpContext   *context,
                                            gboolean       instant_photo);

