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
/* gimpimage-split.h — Split screens: a page that is divided between photos.
 *
 * exports: gimp_image_get_split(), gimp_image_set_split(),
 *          gimp_image_shuffle_split(), gimp_image_fill_split(),
 *          gimp_image_get_empty_split_frame(),
 *          gimp_image_count_split_places(), gimp_frame_get_split_rect(),
 *          gimp_image_split_is_photo()
 * used_by: app/core/gimpimage-frames.c, app/display/gimpeasysplit.c,
 *          app/display/gimpstudiopages.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#pragma once


/*  NULL if the page is not divided. @settings can be NULL  */
const GimpSplitLayout *
            gimp_image_get_split             (GimpImage               *image,
                                              GimpSplitSettings       *settings);

/*  Divides the page, or divides it in another way. Photos which are on the page
 *  move into the places. If there are more of them than places, the others are
 *  hidden until there is a place for them again. Without @push_undo it belongs to
 *  the change before, that is for a slider which is still moving; the layout must
 *  be the same then
 */
void        gimp_image_set_split             (GimpImage               *image,
                                              const GimpSplitLayout   *layout,
                                              const GimpSplitSettings *settings,
                                              gboolean                 push_undo);

/*  Each photo goes to the next place  */
void        gimp_image_shuffle_split         (GimpImage               *image);

/*  Puts the @layers, which are not in the image yet, into the empty places.
 *  Returns how many there was room for
 */
gint        gimp_image_fill_split            (GimpImage               *image,
                                              GList                   *layers);
/*  the one that is chosen, or the first one, or NULL  */
GimpLayer * gimp_image_get_empty_split_frame (GimpImage               *image);
/*  @n_used can be NULL, it also counts the photos without a place  */
gint        gimp_image_count_split_places    (GimpImage               *image,
                                              gint                    *n_used);

/*  What a photo has to cover, also when the gaps get smaller. FALSE if it is
 *  another frame
 */
gboolean    gimp_frame_get_split_rect        (GimpLayer               *frame,
                                              GeglRectangle           *rect);

/*  whether it is a photo that would get a place  */
gboolean    gimp_image_split_is_photo        (GimpLayer               *layer);
