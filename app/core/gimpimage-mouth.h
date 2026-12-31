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

/* gimpimage-mouth.h — Puts the picture of a mouth on a person or an animal.
 *
 * exports: see below
 * used_by: app/display/gimpmouthbox.c
 * related: app/core/gimpfacefinder.h — finds the place
 *          data/mouths — the pictures. No real person is in them
 * rules:   It is a layer like every sticker, so it can be moved, resized and
 *          turned with the handles. The photo is not changed.
 *          The corners of the mouth are at GIMP_MOUTH_CORNER and 1 - it, of the
 *          width of every picture, and at "line" of the height.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | instant mouths | created
 */

#pragma once


#define GIMP_MOUTH_CORNER 0.15

typedef struct
{
  const gchar *id;      /*  the name of the file  */
  const gchar *title;   /*  to be translated      */
  gdouble      line;
} GimpMouth;


const GimpMouth * gimp_mouths_get      (gint            *n_mouths);
/*  NULL if the file is not there. @width can be -1  */
GdkPixbuf       * gimp_mouth_load      (const GimpMouth *mouth,
                                        gint             width);

/*  The chosen mouth is exchanged, otherwise there is one more. @face is one of
 *  gimp_image_get_face(), or -1 to look for one, also of an animal
 */
GimpLayer       * gimp_image_put_mouth (GimpImage       *image,
                                        GimpContext     *context,
                                        const GimpMouth *mouth,
                                        gint             face);
gboolean          gimp_layer_is_mouth  (GimpLayer       *layer);
