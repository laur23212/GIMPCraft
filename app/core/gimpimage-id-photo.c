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

/* gimpimage-id-photo.c — Photos for a passport or an ID.
 *
 * exports: see gimpimage-id-photo.h
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpimage-faces.c — finds the face
 * rules:   One step to undo each. The sizes of the head are those which the
 *          offices ask for: 32 to 36 mm of 45 mm, 1 to 1 3/8 of 2 inches.
 */

#include "config.h"

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-gegl-loops.h"

#include "gimp.h"
#include "gimpcontext.h"
#include "gimpdrawable.h"
#include "gimpimage.h"
#include "gimpimage-crop.h"
#include "gimpimage-duplicate.h"
#include "gimpimage-faces.h"
#include "gimpimage-id-photo.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-scale.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimppickable.h"
#include "gimpprojection.h"

#include "gimp-intl.h"


#define FOREHEAD   10       /*  points of the face  */
#define CHIN       152

/*  the hair above the forehead, as a part of the face  */
#define HAIR       0.32

#define MAX_PPI    600.0
#define MM         25.4

#define PAPER_LONG  152.4   /*  mm  */
#define PAPER_SHORT 101.6
#define PAPER_PPI   300.0

static const struct
{
  gdouble width, height;    /*  mm                              */
  gdouble head;             /*  parts of the height             */
  gdouble above;            /*  the same, the space over it     */
}
sizes[GIMP_ID_PHOTO_N_SIZES] =
{
  { 35.0, 45.0, 0.72, 0.11 },
  { 50.8, 50.8, 0.58, 0.14 }
};


GimpIdPhotoResult
gimp_image_make_id_photo (GimpImage       *image,
                          GimpContext     *context,
                          GimpIdPhotoSize  size)
{
  GimpIdPhotoResult  result = GIMP_ID_PHOTO_OK;
  const GimpFace    *face;
  gdouble            image_width;
  gdouble            image_height;
  gdouble            head;
  gdouble            top;
  gdouble            middle;
  gdouble            width, height;
  gdouble            x, y;
  gdouble            fit;
  gdouble            ppi;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), GIMP_ID_PHOTO_NO_FACE);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), GIMP_ID_PHOTO_NO_FACE);
  g_return_val_if_fail (size < GIMP_ID_PHOTO_N_SIZES, GIMP_ID_PHOTO_NO_FACE);

  if (gimp_image_get_n_faces (image) < 1)
    return GIMP_ID_PHOTO_NO_FACE;

  face = gimp_image_get_face (image, gimp_image_get_largest_face (image));
  if (! face)
    return GIMP_ID_PHOTO_NO_FACE;

  image_width  = gimp_image_get_width  (image);
  image_height = gimp_image_get_height (image);

  head   = (face->points[CHIN][1] - face->points[FOREHEAD][1]) * (1.0 + HAIR);
  top    = face->points[CHIN][1] - head;
  middle = (face->points[CHIN][0] + face->points[FOREHEAD][0]) / 2.0;

  /*  someone who lies down, or a wrong find  */
  if (head < 16.0)
    return GIMP_ID_PHOTO_NO_FACE;

  height = head / sizes[size].head;
  width  = height * sizes[size].width / sizes[size].height;

  fit = MIN (image_width / width, image_height / height);
  if (fit < 1.0)
    {
      width  *= fit;
      height *= fit;
      result  = GIMP_ID_PHOTO_TOO_CLOSE;
    }

  x = middle - width / 2.0;
  y = top - height * sizes[size].above;

  if (x < 0.0 || y < 0.0 || x + width > image_width || y + height > image_height)
    {
      gdouble moved_x = CLAMP (x, 0.0, image_width  - width);
      gdouble moved_y = CLAMP (y, 0.0, image_height - height);

      /*  a little is within what the offices allow  */
      if (fabs (moved_x - x) > width * 0.03 || fabs (moved_y - y) > height * 0.05)
        result = GIMP_ID_PHOTO_TOO_CLOSE;

      x = moved_x;
      y = moved_y;
    }

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_CROP,
                               C_("undo-type", "ID Photo"));

  gimp_image_crop (image, context, GIMP_FILL_TRANSPARENT,
                   (gint) RINT (x), (gint) RINT (y),
                   MAX (1, (gint) RINT (width)),
                   MAX (1, (gint) RINT (height)),
                   TRUE);

  ppi = height / sizes[size].height * MM;

  if (ppi > MAX_PPI)
    {
      ppi = MAX_PPI;
      gimp_image_scale (image,
                        (gint) RINT (sizes[size].width  / MM * ppi),
                        (gint) RINT (sizes[size].height / MM * ppi),
                        GIMP_INTERPOLATION_NOHALO, NULL);
    }

  gimp_image_set_resolution (image, ppi, ppi);

  gimp_image_undo_group_end (image);

  return result;
}

GimpImage *
gimp_image_new_id_sheet (GimpImage *image)
{
  GimpImage  *copy;
  GimpImage  *sheet;
  GimpLayer  *layer;
  GeglBuffer *photo;
  GeglBuffer *paper;
  GeglColor  *color;
  gdouble     ratio;
  gint        size;
  gint        columns, rows;
  gint        width, height;     /*  of one photo, in pixels  */
  gint        long_side, short_side;
  gint        gap = 0;
  gint        left, top;
  gint        i, j;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  ratio = (gdouble) gimp_image_get_width (image) / gimp_image_get_height (image);

  for (size = 0; size < GIMP_ID_PHOTO_N_SIZES; size++)
    if (fabs (ratio / (sizes[size].width / sizes[size].height) - 1.0) < 0.01)
      break;

  if (size == GIMP_ID_PHOTO_N_SIZES)
    return NULL;

  long_side  = (gint) RINT (PAPER_LONG  / MM * PAPER_PPI);
  short_side = (gint) RINT (PAPER_SHORT / MM * PAPER_PPI);
  width      = (gint) RINT (sizes[size].width  / MM * PAPER_PPI);
  height     = (gint) RINT (sizes[size].height / MM * PAPER_PPI);

  columns = long_side  / width;
  rows    = short_side / height;

  /*  space for the scissors, if there is any  */
  gap = MIN ((long_side  - columns * width)  / (columns + 1),
             (short_side - rows    * height) / (rows    + 1));
  gap = CLAMP (gap, 0, 24);

  left = (long_side  - columns * width  - (columns - 1) * gap) / 2;
  top  = (short_side - rows    * height - (rows    - 1) * gap) / 2;

  /*  all layers as one, in the size of the print  */
  copy = gimp_image_duplicate_to_read (image);
  gimp_image_undo_disable (copy);
  gimp_image_make_rgb (copy);
  gimp_image_scale (copy, width, height, GIMP_INTERPOLATION_NOHALO, NULL);
  gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (copy)));
  photo = gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (copy)));

  sheet = gimp_create_image (image->gimp, long_side, short_side,
                             GIMP_RGB, gimp_image_get_precision (copy), FALSE);
  gimp_image_undo_disable (sheet);
  gimp_image_set_resolution (sheet, PAPER_PPI, PAPER_PPI);

  layer = gimp_layer_new (sheet, long_side, short_side,
                          gimp_image_get_layer_format (sheet, FALSE),
                          _("Photos to cut out"), GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (sheet));
  paper = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));

  color = gegl_color_new ("white");
  gegl_buffer_set_color (paper, NULL, color);
  g_object_unref (color);

  color = gegl_color_new ("#bbbbbb");

  for (j = 0; j < rows; j++)
    for (i = 0; i < columns; i++)
      {
        gint x = left + i * (width  + gap);
        gint y = top  + j * (height + gap);

        /*  a thin line shows where to cut a white background  */
        gegl_buffer_set_color (paper,
                               GEGL_RECTANGLE (x - 1, y - 1,
                                               width + 2, height + 2), color);
        gimp_gegl_buffer_copy (photo, GEGL_RECTANGLE (0, 0, width, height),
                               GEGL_ABYSS_NONE,
                               paper, GEGL_RECTANGLE (x, y, width, height));
      }

  g_object_unref (color);

  gimp_image_add_layer (sheet, layer, NULL, 0, FALSE);
  gimp_image_undo_enable (sheet);

  g_object_unref (copy);

  return sheet;
}
