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

/* gimpimage-blend.h — Two colors that lie softly over the photo.
 *
 * exports: see below
 * used_by: app/display/gimpeasyblend.c
 * related: app/core/gimpimage-photo-jobs.h — the marks of the layers
 * rules:   There is only one blend, on a layer of its own. Its opacity is how
 *          much of it is seen, the parasite has the rest.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-28 | easy mode | created
 */

#pragma once


/*  saved in XCF files: only add at the end  */
typedef enum
{
  GIMP_BLEND_ALL,       /*  as light on all of the photo    */
  GIMP_BLEND_TOP,       /*  from there it fades away        */
  GIMP_BLEND_BOTTOM,
  GIMP_BLEND_LEFT,
  GIMP_BLEND_RIGHT,
  GIMP_BLEND_N_PLACES
} GimpBlendPlace;


/*  @from and @to are 0xrrggbb  */
void       gimp_image_set_blend        (GimpImage      *image,
                                        guint32         from,
                                        guint32         to,
                                        GimpBlendPlace  place);
/*  FALSE if there is none, the others can be NULL  */
gboolean   gimp_image_get_blend        (GimpImage      *image,
                                        guint32        *from,
                                        guint32        *to,
                                        GimpBlendPlace *place,
                                        gdouble        *amount);
void       gimp_image_set_blend_amount (GimpImage      *image,
                                        gdouble         amount);
void       gimp_image_remove_blend     (GimpImage      *image);
