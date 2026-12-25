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

/* gimplightcolor.h — Light, color and detail of a photo, as math.
 *
 * exports: GimpLightColorValues, gimp_light_color_*()
 * used_by: app/operations/gimpoperationlightcolor.c,
 *          app/core/gimpimage-auto-edit.c, app/display/gimpeasyauto.c
 * rules:   All zero changes nothing. Pixels are R'G'B'A float. The order of the
 *          values is the one of the properties of "gimp:light-color".
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#pragma once


typedef enum
{
  GIMP_LIGHT_EXPOSURE,      /*  in stops, -5 .. 5; all others -100 .. 100  */
  GIMP_LIGHT_CONTRAST,
  GIMP_LIGHT_HIGHLIGHTS,
  GIMP_LIGHT_SHADOWS,
  GIMP_LIGHT_WHITES,
  GIMP_LIGHT_BLACKS,
  GIMP_LIGHT_TEMPERATURE,
  GIMP_LIGHT_TINT,
  GIMP_LIGHT_VIBRANCE,
  GIMP_LIGHT_SATURATION,
  GIMP_LIGHT_CLARITY,
  GIMP_LIGHT_DEHAZE,
  GIMP_LIGHT_EVEN,          /*  only 0 .. 100  */

  GIMP_LIGHT_N_VALUES
} GimpLightColorValue;

typedef struct
{
  gdouble v[GIMP_LIGHT_N_VALUES];
} GimpLightColorValues;


const gchar * gimp_light_color_get_name   (GimpLightColorValue         value);
gdouble       gimp_light_color_get_limit  (GimpLightColorValue         value);

/*  How far pixels look around, for a photo of this size. 0 if they don't  */
gint          gimp_light_color_get_margin (const GimpLightColorValues *values,
                                           gint                        photo_width,
                                           gint                        photo_height);

/*  Changes a part of the photo in place. What is closer than the margin to an
 *  edge of the part is only right if this is the edge of the photo too.
 */
void          gimp_light_color_apply      (const GimpLightColorValues *values,
                                           gint                        photo_width,
                                           gint                        photo_height,
                                           gfloat                     *pixels,
                                           gint                        width,
                                           gint                        height);
