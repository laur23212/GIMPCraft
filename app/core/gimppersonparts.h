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

/* gimppersonparts.h — Finds the hair and the clothes of a person.
 *
 * exports: gimp_person_part_find(), gimp_person_parts_prepare(), gimp_person_parts_exit()
 * used_by: app/core/gimpimage-faces.c → gimp_image_select_person_part(), gimp_image_prepare_person_parts()
 * related: app/core/gimpobjectfinder.h — says what belongs together
 * rules:   rather too little than too much: what is missing can be painted
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | long hair, clothes | created
 */

#pragma once

#include "gimpfaceeffects.h"

G_BEGIN_DECLS


typedef enum
{
  GIMP_PERSON_HAIR,
  GIMP_PERSON_CLOTHES
} GimpPersonPart;

/*  @faces is an array of GimpFace. The mask has the size of @area, which is the
 *  part of @photo that was looked at. NULL if nothing was found.
 */
GeglBuffer * gimp_person_part_find (GeglBuffer     *photo,
                                    GArray         *faces,
                                    gint            face,
                                    GimpPersonPart  part,
                                    GeglRectangle  *area);

/*  Looks for hair and clothes of all the faces in the background, so that
 *  gimp_person_part_find() is fast later. @photo must not change.
 */
void         gimp_person_parts_prepare (GeglBuffer *photo,
                                        GArray     *faces);
void         gimp_person_parts_exit    (void);


G_END_DECLS
