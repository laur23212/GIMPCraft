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

/* gimpfacefinder.h — Finds faces in photos, and where everything in them is.
 *
 * exports: gimp_face_finder_is_available(), gimp_face_finder_find(),
 *          gimp_face_finder_find_mouth()
 * used_by: app/core/gimpimage-faces.c
 * related: app/core/gimpfaceeffects.h — GimpFace
 * rules:   only call it from the main thread, it takes some tenths of a second
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | face effects | created
 */

#pragma once

#include "gimpfaceeffects.h"

G_BEGIN_DECLS


#define GIMP_FACE_FINDER_MAX_FACES 60

gboolean   gimp_face_finder_is_available (void);

/*  an array of GimpFace, from left to right  */
GArray   * gimp_face_finder_find         (GeglBuffer *photo);

/*  the ends of the mouth of a person or an animal, FALSE if there is none  */
gboolean   gimp_face_finder_find_mouth   (GeglBuffer *photo,
                                          gdouble     corners[2][2]);


G_END_DECLS
