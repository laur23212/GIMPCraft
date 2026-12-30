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

/* gimpmatchlight.h — Gives a picture the light of what it stands in front of.
 *
 * exports: GimpMatchLightValues, gimp_match_light_find(), gimp_match_light_apply()
 * used_by: app/operations/gimpoperationmatchlight.c,
 *          app/core/gimpimage-match-light.c, app/tests/test-studio.c
 * rules:   only math, no GEGL here
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#pragma once


/*  All in CIE Lab. The names are saved in XCF files, only add to the end  */
typedef enum
{
  GIMP_MATCH_STRENGTH,     /*  0 to 100                                     */
  GIMP_MATCH_LIGHTNESS,    /*  how much lighter                             */
  GIMP_MATCH_CONTRAST,     /*  1 is as it was                               */
  GIMP_MATCH_MIDDLE,       /*  what stays as light as it is                 */
  GIMP_MATCH_SATURATION,   /*  1 is as it was                               */
  GIMP_MATCH_LIGHT_A,      /*  the color of the light ...                   */
  GIMP_MATCH_LIGHT_B,
  GIMP_MATCH_SHADOW_A,     /*  ... and of the shadows                       */
  GIMP_MATCH_SHADOW_B,
  GIMP_MATCH_SIDE_X,       /*  how much lighter it is on the right ...      */
  GIMP_MATCH_SIDE_Y,       /*  ... and at the bottom                        */

  GIMP_MATCH_N_VALUES
} GimpMatchLightValue;

typedef struct
{
  gdouble v[GIMP_MATCH_N_VALUES];
} GimpMatchLightValues;


const gchar * gimp_match_light_get_name  (GimpMatchLightValue         value);
void          gimp_match_light_get_range (GimpMatchLightValue         value,
                                          gdouble                    *min,
                                          gdouble                    *max,
                                          gdouble                    *normal);

/*  Both are "CIE Lab alpha float". FALSE if there is nothing to go by. The
 *  strength is not changed.
 */
gboolean      gimp_match_light_find      (const gfloat               *subject,
                                          gint                        n_subject,
                                          const gfloat               *behind,
                                          gint                        width,
                                          gint                        height,
                                          GimpMatchLightValues       *values);

/*  @pixels is a row, "CIE Lab alpha float". @x and @step go from -1 at the left
 *  to 1 at the right of the picture, @y from the top to the bottom.
 */
void          gimp_match_light_apply     (const GimpMatchLightValues *values,
                                          gfloat                     *pixels,
                                          gint                        n_pixels,
                                          gdouble                     x,
                                          gdouble                     step,
                                          gdouble                     y);
