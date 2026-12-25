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

/* gimpimage-pixel-check.h — Finds what is one, two or three pixels off.
 *
 * exports: GimpPixelProblem, gimp_image_check_pixels(),
 *          gimp_image_fix_pixel_problem(), gimp_image_fix_all_pixels()
 * used_by: app/dialogs/pixel-check-dialog.c, app/tests/test-pixel-check.c
 * related: app/core/gimpdrawable-transform.c keeps the edges of scaled layers on
 *          whole pixels
 * rules:   checking never changes the image
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pixel accuracy | created
 */

#pragma once


typedef enum
{
  GIMP_PIXEL_PROBLEM_SHIFTED,      /*  as large as the canvas, but moved       */
  GIMP_PIXEL_PROBLEM_SHORT,        /*  ends just before the edge of the canvas */
  GIMP_PIXEL_PROBLEM_LINE,         /*  a thin line of another color at an edge */
  GIMP_PIXEL_PROBLEM_SOFT_EDGE,    /*  an edge in the middle of a pixel        */
  GIMP_PIXEL_PROBLEM_SLIT,         /*  a thin gap between two layers           */
  GIMP_PIXEL_PROBLEM_NOT_ALIGNED,
  GIMP_PIXEL_PROBLEM_STRAY         /*  forgotten pixels, hardly visible        */
} GimpPixelProblemType;

/*  the sides of a rectangle  */
typedef enum
{
  GIMP_PIXEL_SIDE_LEFT,
  GIMP_PIXEL_SIDE_RIGHT,
  GIMP_PIXEL_SIDE_TOP,
  GIMP_PIXEL_SIDE_BOTTOM
} GimpPixelSide;

typedef struct
{
  GimpPixelProblemType  type;
  GimpLayer            *layer;
  GimpPixelSide         side;
  gint                  amount;    /*  pixels                             */
  gint                  dx, dy;    /*  how to move the layer, if it helps */
  gint                  x, y;      /*  where to look in the image         */
  gchar                *text;      /*  translated                         */
} GimpPixelProblem;


/*  GimpPixelProblem. Free it with g_ptr_array_unref()  */
GPtrArray * gimp_image_check_pixels      (GimpImage              *image);

void        gimp_image_fix_pixel_problem (GimpImage              *image,
                                          GimpContext            *context,
                                          const GimpPixelProblem *problem);

/*  Returns how many  */
gint        gimp_image_fix_all_pixels    (GimpImage              *image,
                                          GimpContext            *context);
