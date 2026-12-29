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

/* test-photo-jobs.c — Tests what Easy Mode does to photos.
 *
 * tests:   app/core/gimpimage-photo-jobs.c, "gimp:portrait", "gimp:photo-look"
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | portrait jobs | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimp-edit.h"
#include "core/gimpadjustmentlayer.h"
#include "core/gimpchannel-select.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpdatafactory.h"
#include "core/gimpdrawable-filters.h"
#include "core/gimpdrawable-histogram.h"
#include "core/gimpdrawablefilter.h"
#include "core/gimphistogram.h"
#include "core/gimpimage.h"
#include "core/gimpimage-convert-type.h"
#include "core/gimpimage-crop.h"
#include "core/gimpimage-flip.h"
#include "core/gimpimage-merge.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-resize.h"
#include "core/gimpimage-rotate.h"
#include "core/gimpimage-scale.h"
#include "core/gimpimage-titles.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer-new.h"
#include "core/gimplayermask.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"

#include "operations/gimpphotolook.h"
#include "operations/gimpportrait.h"
#include "operations/gimptitlestyle.h"

#include "text/gimptextlayer.h"

#include "file/file-open.h"
#include "file/file-save.h"

#include "plug-in/gimppluginmanager-file.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  120
#define HEIGHT 80


static Gimp *gimp = NULL;


/*  @spots: skin with dots, like pimples  */
static GimpImage *
new_photo (gboolean spots)
{
  GimpImage *image  = gimp_create_image (gimp, WIDTH, HEIGHT, GIMP_RGB,
                                         GIMP_PRECISION_U8_NON_LINEAR, FALSE);
  guchar    *pixels = g_new (guchar, WIDTH * HEIGHT * 4);
  GimpLayer *layer;
  gint       x, y;

  for (y = 0; y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      {
        guchar  *p   = pixels + 4 * (y * WIDTH + x);
        gboolean dot = spots && x % 20 < 3 && y % 20 < 3;

        p[0] = dot ? 190 : 215;
        p[1] = dot ? 130 : 165;
        p[2] = dot ? 110 : 140;
        p[3] = 255;
      }

  layer = gimp_layer_new (image, WIDTH, HEIGHT,
                          gimp_image_get_layer_format (image, TRUE),
                          "photo", 1.0, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT), 0,
                   babl_format ("R'G'B'A u8"), pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  gimp_image_undo_free (image);

  return image;
}

static guchar *
look (GimpImage *image)
{
  GimpProjection *projection = gimp_image_get_projection (image);
  gint            width      = gimp_image_get_width  (image);
  gint            height     = gimp_image_get_height (image);
  guchar         *pixels     = g_new0 (guchar, width * height * 4);

  gimp_pickable_flush (GIMP_PICKABLE (projection));

  gegl_buffer_get (gimp_pickable_get_buffer (GIMP_PICKABLE (projection)),
                   GEGL_RECTANGLE (0, 0, width, height), 1.0,
                   babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  return pixels;
}

static gint
get_difference (const guchar *a,
                const guchar *b,
                gint          n_pixels)
{
  gint max = 0;

  for (gint i = 0; i < 4 * n_pixels; i++)
    {
      /*  one can't see the color of a transparent pixel  */
      if (a[i | 3] == 0 && b[i | 3] == 0)
        continue;

      max = MAX (max, ABS (a[i] - b[i]));
    }

  return max;
}

static GimpImage *
save_and_open (GimpImage *image)
{
  GimpPlugInProcedure *proc;
  GimpPDBStatusType    status;
  GimpImage           *loaded;
  GFile               *file;
  gchar               *filename = NULL;
  GError              *error    = NULL;

  g_close (g_file_open_tmp ("gimp-test-XXXXXX.xcf", &filename, NULL), NULL);
  file = g_file_new_for_path (filename);

  proc = gimp_plug_in_manager_file_procedure_find (gimp->plug_in_manager,
                                                   GIMP_FILE_PROCEDURE_GROUP_SAVE,
                                                   file, NULL);
  file_save (gimp, image, NULL, file, proc, GIMP_RUN_NONINTERACTIVE,
             FALSE, FALSE, FALSE, &error);
  g_assert_no_error (error);

  proc = gimp_plug_in_manager_file_procedure_find (gimp->plug_in_manager,
                                                   GIMP_FILE_PROCEDURE_GROUP_OPEN,
                                                   file, NULL);
  loaded = file_open_image (gimp, gimp_get_user_context (gimp), NULL, file,
                            0, 0, TRUE, FALSE, proc, GIMP_RUN_NONINTERACTIVE,
                            NULL, &status, NULL, &error);
  g_assert_no_error (error);
  g_assert_nonnull (loaded);

  g_unlink (filename);
  g_free (filename);
  g_object_unref (file);

  return loaded;
}


static const guchar *
at (const guchar *pixels,
    GimpImage    *image,
    gint          x,
    gint          y)
{
  return pixels + 4 * (y * gimp_image_get_width (image) + x);
}

static void
select_box (GimpImage *image,
            gint       x,
            gint       y,
            gint       width,
            gint       height)
{
  gimp_channel_select_rectangle (gimp_image_get_mask (image),
                                 x, y, width, height,
                                 GIMP_CHANNEL_OP_REPLACE,
                                 FALSE, 0.0, 0.0, TRUE);
}

static gint
count_layers (GimpImage *image)
{
  return g_list_length (gimp_image_get_layer_iter (image));
}

/*  Every job has to be one step, and leave nothing behind  */
static void
check_undo (GimpImage    *image,
            const guchar *before)
{
  guchar *after = look (image);
  guchar *pixels;
  gint    width  = gimp_image_get_width  (image);
  gint    height = gimp_image_get_height (image);

  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (gimp_image_get_width  (image), ==, WIDTH);
  g_assert_cmpint (gimp_image_get_height (image), ==, HEIGHT);
  pixels = look (image);
  g_assert_cmpint (get_difference (pixels, before, WIDTH * HEIGHT), <=, 1);
  g_free (pixels);

  g_assert_true (gimp_image_redo (image));
  g_assert_cmpint (gimp_image_get_width (image), ==, width);
  pixels = look (image);
  g_assert_cmpint (get_difference (pixels, after, width * height), <=, 1);
  g_free (pixels);
  g_free (after);
}

static void
smooth_skin (void)
{
  GimpImage *image  = new_photo (TRUE);
  guchar    *before = look (image);
  guchar    *after;
  GimpLayer *layer;

  layer = gimp_image_add_portrait_layer (image, "skin", NULL,
                                         GIMP_PORTRAIT_SMOOTH_SKIN, 8, NULL,
                                         1.0);
  after = look (image);

  /*  nothing is painted yet  */
  g_assert_cmpint (get_difference (before, after, WIDTH * HEIGHT), <=, 1);
  g_free (after);

  g_assert_true (gimp_image_find_portrait_layer (image, GIMP_PORTRAIT_SMOOTH_SKIN) == layer);
  g_assert_null (gimp_image_find_portrait_layer (image, GIMP_PORTRAIT_TEETH));

  gimp_portrait_layer_set_area (layer, TRUE);
  after = look (image);

  /*  the dots are nearly gone, the skin between them did not change  */
  g_assert_cmpint (at (before, image, 61, 41)[1], ==, 130);
  g_assert_cmpint (at (after,  image, 61, 41)[1], >=, 145);
  g_assert_cmpint (ABS (at (after, image, 70, 50)[1] - 165), <=, 3);

  g_free (after);
  g_assert_true (gimp_image_undo (image));
  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (count_layers (image), ==, 1);

  g_free (before);
  g_object_unref (image);
}

static void
makeup (void)
{
  GimpImage    *image = new_photo (FALSE);
  guchar       *before = look (image);
  guchar       *red;
  guchar       *blue;
  guchar       *pixels;
  GeglColor    *color = gegl_color_new ("#c01020");
  GimpLayer    *layer;
  GimpImage    *loaded;

  select_box (image, 40, 30, 40, 20);
  gimp_image_undo_free (image);

  layer = gimp_image_add_portrait_layer (image, "hair", NULL,
                                         GIMP_PORTRAIT_HAIR, 3, color, 1.0);
  red = look (image);

  g_assert_cmpint (at (red, image, 60, 40)[0] - at (red, image, 60, 40)[1], >, 100);
  g_assert_cmpint (at (red, image, 10, 10)[1], ==, 165);

  check_undo (image, before);
  layer = gimp_image_find_portrait_layer (image, GIMP_PORTRAIT_HAIR);
  g_assert_nonnull (layer);

  g_object_unref (color);
  color = gegl_color_new ("#2030c0");
  gimp_portrait_layer_set_color (layer, color);
  blue = look (image);
  g_assert_cmpint (at (blue, image, 60, 40)[2], >, at (blue, image, 60, 40)[0]);

  g_assert_true (gimp_image_undo (image));
  pixels = look (image);
  g_assert_cmpint (get_difference (pixels, red, WIDTH * HEIGHT), <=, 1);
  g_free (pixels);
  g_assert_true (gimp_image_redo (image));

  /*  still the same, and still known as what it is, when it is opened again  */
  loaded = save_and_open (image);
  pixels = look (loaded);
  g_assert_cmpint (get_difference (pixels, blue, WIDTH * HEIGHT), <=, 1);
  g_assert_nonnull (gimp_image_find_portrait_layer (loaded, GIMP_PORTRAIT_HAIR));

  g_free (pixels);
  g_free (red);
  g_free (blue);
  g_free (before);
  g_object_unref (color);
  g_object_unref (loaded);
  g_object_unref (image);
}

static void
photo_look (void)
{
  GimpImage *image  = new_photo (FALSE);
  guchar    *before = look (image);
  guchar    *pixels;
  GimpLayer *layer;
  GimpImage *loaded;

  gimp_image_set_photo_look (image, GIMP_PHOTO_LOOK_MONO, "look");
  check_undo (image, before);

  pixels = look (image);
  g_assert_cmpint (ABS (at (pixels, image, 60, 40)[0] -
                        at (pixels, image, 60, 40)[2]), <, 12);
  g_free (pixels);

  /*  another one replaces it  */
  gimp_image_set_photo_look (image, GIMP_PHOTO_LOOK_GOLDEN, "look");
  g_assert_cmpint (count_layers (image), ==, 2);
  g_assert_cmpint (gimp_image_get_photo_look (image, &layer), ==,
                   GIMP_PHOTO_LOOK_GOLDEN);
  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (gimp_image_get_photo_look (image, NULL), ==,
                   GIMP_PHOTO_LOOK_MONO);
  g_assert_true (gimp_image_redo (image));

  loaded = save_and_open (image);
  g_assert_cmpint (gimp_image_get_photo_look (loaded, NULL), ==,
                   GIMP_PHOTO_LOOK_GOLDEN);
  g_object_unref (loaded);

  gimp_image_set_photo_look (image, -1, NULL);
  pixels = look (image);
  g_assert_cmpint (get_difference (pixels, before, WIDTH * HEIGHT), <=, 1);

  g_free (pixels);
  g_free (before);
  g_object_unref (image);
}

static void
background (void)
{
  GimpImage *image  = new_photo (TRUE);
  guchar    *before = look (image);
  guchar    *pixels;
  GeglColor *color  = gegl_color_new ("#00a000");
  GimpLayer *picture;

  select_box (image, 40, 20, 40, 40);
  gimp_image_undo_free (image);

  gimp_image_blur_background (image, GIMP_BACKGROUND_BLUR_DEFAULT);
  pixels = look (image);
  g_assert_cmpint (at (pixels, image, 61, 41)[1], ==, 130);   /*  inside   */
  g_assert_cmpint (at (pixels, image, 101, 41)[1], >, 140);   /*  outside  */
  g_free (pixels);
  check_undo (image, before);
  g_assert_true (gimp_image_undo (image));

  gimp_image_color_background (image, color);
  pixels = look (image);
  g_assert_cmpint (at (pixels, image, 60, 50)[0], ==, 215);
  g_assert_cmpint (at (pixels, image, 10, 10)[1], ==, 160);
  g_assert_cmpint (at (pixels, image, 10, 10)[0], ==, 0);
  g_free (pixels);
  check_undo (image, before);

  /*  only the color changes  */
  g_object_unref (color);
  color = gegl_color_new ("#ffffff");
  gimp_image_color_background (image, color);
  g_assert_cmpint (count_layers (image), ==, 2);
  pixels = look (image);
  g_assert_cmpint (at (pixels, image, 60, 50)[0], ==, 215);
  g_assert_cmpint (at (pixels, image, 10, 10)[0], ==, 255);
  g_free (pixels);
  g_assert_true (gimp_image_undo (image));
  g_assert_true (gimp_image_undo (image));

  /*  a small and wide picture has to cover all of it  */
  picture = gimp_layer_new (image, 50, 10,
                            gimp_image_get_layer_format (image, TRUE),
                            "sky", 1.0, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (picture)),
                         NULL, color);
  gimp_image_replace_background (image, gimp_get_user_context (gimp), picture);
  pixels = look (image);
  g_assert_cmpint (at (pixels, image, 60, 50)[0], ==, 215);
  g_assert_cmpint (at (pixels, image, 0, 0)[2], ==, 255);
  g_assert_cmpint (at (pixels, image, WIDTH - 1, HEIGHT - 1)[2], ==, 255);
  g_free (pixels);
  check_undo (image, before);
  g_assert_true (gimp_image_undo (image));

  picture = gimp_layer_new (image, 50, 10,
                            gimp_image_get_layer_format (image, TRUE),
                            "sky", 1.0, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (picture)),
                         NULL, color);
  gimp_image_fill_with_picture (image, gimp_get_user_context (gimp), picture);
  pixels = look (image);
  g_assert_cmpint (at (pixels, image, 60, 50)[2], ==, 255);
  g_assert_cmpint (at (pixels, image, 41, 21)[2], ==, 255);
  g_assert_cmpint (at (pixels, image, 38, 50)[2], ==, 140);
  g_free (pixels);
  check_undo (image, before);

  g_object_unref (color);
  g_free (before);
  g_object_unref (image);
}

/*  One background after the other, the subject is always in front  */
static void
other_background (void)
{
  GimpImage *image = new_photo (TRUE);
  GeglColor *color = gegl_color_new ("#ffffff");
  gint       i;

  g_assert_false (gimp_image_photo_is_cut_out (image));
  select_box (image, 40, 20, 40, 40);

  for (i = 0; i < 4; i++)
    {
      GimpLayer *picture;
      guchar    *pixels;

      if (i % 2 == 0)
        {
          gimp_image_blur_background (image, GIMP_BACKGROUND_BLUR_DEFAULT);
        }
      else
        {
          picture = gimp_layer_new (image, 50, 10,
                                    gimp_image_get_layer_format (image, TRUE),
                                    "sky", 1.0, GIMP_LAYER_MODE_NORMAL);
          gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (picture)),
                                 NULL, color);
          gimp_image_replace_background (image, gimp_get_user_context (gimp),
                                         picture);
        }

      g_assert_true (gimp_image_photo_is_cut_out (image));
      g_assert_true (gimp_channel_is_empty (gimp_image_get_mask (image)));
      g_assert_cmpint (count_layers (image), ==, 2);

      pixels = look (image);
      g_assert_cmpint (at (pixels, image, 61, 41)[1], ==, 130);
      g_assert_cmpint (at (pixels, image, 70, 50)[1], ==, 165);
      if (i % 2 == 0)
        g_assert_cmpint (at (pixels, image, 10, 10)[2], <, 150);
      else
        g_assert_cmpint (at (pixels, image, 10, 10)[2], ==, 255);
      g_free (pixels);
    }

  g_object_unref (color);
  g_object_unref (image);
}

/*  How much the dots of the photo can still be seen, outside of the subject  */
static gint
get_dots (GimpImage *image)
{
  guchar *pixels = look (image);
  gint    dots   = at (pixels, image, 110, 70)[1] - at (pixels, image, 101, 61)[1];

  g_free (pixels);

  return dots;
}

static void
background_blur (void)
{
  gint cut_out;

  for (cut_out = 0; cut_out < 2; cut_out++)
    {
      GimpImage *image  = new_photo (TRUE);
      GimpLayer *photo  = gimp_image_get_photo (image);
      GimpImage *loaded;
      guchar    *before;
      guchar    *pixels;
      gint       recommended;

      g_assert_cmpfloat (gimp_image_get_background_blur (image), ==, -1.0);

      select_box (image, 40, 20, 40, 40);

      if (cut_out)
        {
          GimpLayerMask *mask = gimp_layer_create_mask (photo,
                                                        GIMP_ADD_MASK_SELECTION,
                                                        NULL);

          gimp_layer_add_mask (photo, mask, FALSE, FALSE, NULL);
          gimp_channel_clear (gimp_image_get_mask (image), NULL, FALSE);
        }

      gimp_image_undo_free (image);

      gimp_image_blur_background (image, GIMP_BACKGROUND_BLUR_DEFAULT);
      g_assert_cmpfloat (gimp_image_get_background_blur (image), ==, 0.5);
      recommended = get_dots (image);
      before      = look (image);

      /*  nothing, more, and a lot  */
      gimp_image_set_background_blur (image, 0.0, TRUE);
      g_assert_cmpint (get_dots (image), ==, 35);
      g_assert_cmpint (recommended, <, 35);
      gimp_image_set_background_blur (image, 0.7, FALSE);
      g_assert_cmpint (get_dots (image), <, recommended);
      gimp_image_set_background_blur (image, 1.0, FALSE);
      g_assert_cmpint (get_dots (image), <=, 2);
      g_assert_cmpfloat (gimp_image_get_background_blur (image), ==, 1.0);

      /*  the subject stays sharp, and there is only one layer more  */
      pixels = look (image);
      g_assert_cmpint (at (pixels, image, 61, 41)[1], ==, 130);
      g_assert_cmpint (at (pixels, image, 70, 50)[1], ==, 165);
      g_free (pixels);
      g_assert_cmpint (count_layers (image), ==, 2);

      loaded = save_and_open (image);
      g_assert_cmpfloat (gimp_image_get_background_blur (loaded), ==, 1.0);
      gimp_image_set_background_blur (loaded, 0.5, TRUE);
      pixels = look (loaded);
      g_assert_cmpint (get_difference (pixels, before, WIDTH * HEIGHT), <=, 1);
      g_free (pixels);
      g_object_unref (loaded);

      /*  all of that was one step  */
      check_undo (image, before);
      g_assert_true (gimp_image_undo (image));
      g_assert_cmpfloat (gimp_image_get_background_blur (image), ==, 0.5);
      g_assert_true (gimp_image_redo (image));
      g_assert_cmpfloat (gimp_image_get_background_blur (image), ==, 1.0);

      /*  a color instead  */
      if (cut_out)
        {
          GeglColor *color = gegl_color_new ("white");

          gimp_image_color_background (image, color);
          g_assert_cmpfloat (gimp_image_get_background_blur (image), ==, -1.0);
          g_assert_cmpint (count_layers (image), ==, 2);
          g_assert_true (gimp_image_undo (image));
          g_assert_cmpfloat (gimp_image_get_background_blur (image), ==, 1.0);
          g_object_unref (color);
        }

      g_free (before);
      g_object_unref (image);
    }
}

static void
shape (void)
{
  GimpContext *context = gimp_get_user_context (gimp);
  GimpImage   *image   = new_photo (TRUE);
  guchar      *before  = look (image);
  guchar      *pixels;

  g_assert_true (gimp_image_fit_shape (image, context, 1, 1));
  g_assert_cmpint (gimp_image_get_width  (image), ==, WIDTH);
  g_assert_cmpint (gimp_image_get_height (image), ==, WIDTH);

  /*  nothing is empty, and the photo itself did not change  */
  pixels = look (image);
  g_assert_cmpint (at (pixels, image, 0, 0)[3], ==, 255);
  g_assert_cmpint (at (pixels, image, WIDTH - 1, WIDTH - 1)[3], ==, 255);
  g_assert_cmpint (at (pixels, image, 61, 61)[1], ==, 130);
  g_free (pixels);
  check_undo (image, before);

  g_assert_false (gimp_image_fit_shape (image, context, 1, 1));

  /*  starts again from the photo, does not grow with each click  */
  g_assert_true (gimp_image_fit_shape (image, context, 2, 1));
  g_assert_cmpint (gimp_image_get_width  (image), ==, 160);
  g_assert_cmpint (gimp_image_get_height (image), ==, HEIGHT);
  g_assert_cmpint (count_layers (image), ==, 2);
  g_assert_true (gimp_image_fit_shape (image, context, WIDTH, HEIGHT));
  g_assert_cmpint (gimp_image_get_width  (image), ==, WIDTH);
  g_assert_cmpint (gimp_image_get_height (image), ==, HEIGHT);
  g_assert_cmpint (count_layers (image), ==, 1);

  g_free (before);
  g_object_unref (image);
}

static void
border (void)
{
  GimpContext *context = gimp_get_user_context (gimp);
  GimpImage   *image   = new_photo (TRUE);
  guchar      *before  = look (image);
  guchar      *pixels;

  gimp_image_add_border (image, context, TRUE);
  g_assert_cmpint (gimp_image_get_width  (image), ==, WIDTH + 8);
  g_assert_cmpint (gimp_image_get_height (image), ==, HEIGHT + 20);
  check_undo (image, before);

  /*  a look does not change the color of the paper  */
  gimp_image_set_photo_look (image, GIMP_PHOTO_LOOK_MOODY, "look");
  pixels = look (image);
  g_assert_cmpint (at (pixels, image, 1, 1)[0], ==, 0xfb);
  g_assert_cmpint (at (pixels, image, 30, 30)[0], <, 212);
  g_free (pixels);

  /*  the other one replaces it  */
  gimp_image_add_border (image, context, FALSE);
  g_assert_cmpint (gimp_image_get_width  (image), ==, WIDTH + 6);
  g_assert_cmpint (gimp_image_get_height (image), ==, HEIGHT + 6);
  g_assert_cmpint (count_layers (image), ==, 3);

  g_free (before);
  g_object_unref (image);
}

static void
collage (void)
{
  gint n;

  for (n = 1; n <= GIMP_COLLAGE_MAX_PHOTOS; n++)
    {
      gint i, j;

      for (i = 0; i < n; i++)
        {
          GeglRectangle a;

          gimp_collage_get_rect (n, i, 1200, &a);
          g_assert_true (gegl_rectangle_contains (GEGL_RECTANGLE (20, 20, 1160, 1160), &a));
          g_assert_cmpint (a.width,  >, 300);
          g_assert_cmpint (a.height, >, 300);

          for (j = 0; j < i; j++)
            {
              GeglRectangle b;

              gimp_collage_get_rect (n, j, 1200, &b);
              g_assert_false (gegl_rectangle_intersect (NULL, &a, &b));
            }
        }
    }
}

static void
fill_mask (GimpLayer           *layer,
           const GeglRectangle *rect)
{
  GimpDrawable *mask  = GIMP_DRAWABLE (gimp_layer_get_mask (layer));
  GeglColor    *white = gegl_color_new ("white");

  gegl_buffer_set_color (gimp_drawable_get_buffer (mask), rect, white);
  gimp_drawable_update (mask, rect->x, rect->y, rect->width, rect->height);
  g_object_unref (white);
}

/*  Only what the mask shows is calculated, one must not see a difference  */
static void
only_in_mask (void)
{
  static const GeglRectangle places[] =
  {
    { 10, 10, 30, 30 }, { 70, 40, 40, 30 }, { 0, 0, WIDTH, HEIGHT }
  };

  GimpImage *image = new_photo (TRUE);
  GimpImage *plain = new_photo (TRUE);
  GimpLayer *layer;
  guchar    *before = look (plain);
  guchar    *all;
  gint       i;

  /*  the same effect without a mask  */
  layer = gimp_image_add_portrait_layer (plain, "Smooth skin", "gimp-layer",
                                         GIMP_PORTRAIT_SMOOTH_SKIN, 4, NULL, 1.0);
  gimp_layer_apply_mask (layer, GIMP_MASK_DISCARD, FALSE);
  all = look (plain);
  g_assert_cmpint (memcmp (all, before, WIDTH * HEIGHT * 4), !=, 0);

  layer = gimp_image_add_portrait_layer (image, "Smooth skin", "gimp-layer",
                                         GIMP_PORTRAIT_SMOOTH_SKIN, 4, NULL, 1.0);

  for (i = -1; i < (gint) G_N_ELEMENTS (places); i++)
    {
      guchar *now;
      gint    x, y, k, c;

      if (i >= 0)
        fill_mask (layer, &places[i]);

      now = look (image);

      for (y = 0; y < HEIGHT; y++)
        for (x = 0; x < WIDTH; x++)
          {
            gboolean inside = FALSE;

            for (k = 0; k <= i; k++)
              inside = inside || gegl_rectangle_contains (&places[k],
                                                          GEGL_RECTANGLE (x, y, 1, 1));

            for (c = 0; c < 4; c++)
              {
                gint p = 4 * (y * WIDTH + x) + c;

                g_assert_cmpint (abs (now[p] - (inside ? all : before)[p]), <=, 1);
              }
          }

      g_free (now);
    }

  g_free (all);
  g_free (before);
  g_object_unref (image);
  g_object_unref (plain);
}

/*  Painting on a text or on an effect goes to a layer of its own  */
static void
drawing (void)
{
  GimpImage *image = new_photo (FALSE);
  GimpLayer *photo = gimp_image_get_photo (image);
  GimpLayer *effect;
  GimpLayer *layer;
  GList     *selected;

  /*  nothing is above the photo  */
  selected = g_list_prepend (NULL, photo);
  gimp_image_set_selected_layers (image, selected);
  g_assert_cmpint (gimp_image_get_index_above_effects (image), ==, -1);

  effect = gimp_image_add_portrait_layer (image, "Smooth skin", "gimp-layer",
                                          GIMP_PORTRAIT_SMOOTH_SKIN, 4, NULL, 1.0);

  /*  a text goes above the effect, also when the photo is selected  */
  g_assert_cmpint (gimp_image_get_index_above_effects (image), ==, 0);
  gimp_image_set_selected_layers (image, selected);
  g_assert_cmpint (gimp_image_get_index_above_effects (image), ==, 0);

  layer = gimp_image_get_drawing_layer (image);
  g_assert_nonnull (layer);
  g_assert_true (gimp_layer_is_decoration (layer));
  g_assert_true (gimp_drawable_has_alpha (GIMP_DRAWABLE (layer)));
  g_assert_cmpint (gimp_item_get_index (GIMP_ITEM (layer)), ==, 0);

  /*  the next stroke does not need another one  */
  gimp_image_set_selected_layers (image, selected);
  g_assert_true (gimp_image_get_drawing_layer (image) == layer);

  /*  it is not a photo, and the effects stay below it  */
  g_assert_true (gimp_image_get_photo (image) == photo);
  g_assert_cmpint (gimp_image_get_portrait_index (image), ==,
                   gimp_item_get_index (GIMP_ITEM (effect)));

  gimp_image_undo (image);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 2);

  g_list_free (selected);
  g_object_unref (image);
}

/*  Every style draws something, and ends inside its margin  */
static void
title_styles (void)
{
  gint style;

  for (style = 0; style < GIMP_TITLE_N_STYLES; style++)
    {
      const gdouble size   = 60.0;
      const gint    margin = gimp_title_style_get_margin (style, size);
      const gint    width  = 90 + 2 * margin;
      const gint    height = 50 + 2 * margin;
      gfloat       *pixels = g_new0 (gfloat, width * height * 4);
      gint          beyond = 0;
      gdouble       inside = 0.0;
      gint          x, y, i;

      /*  two bars, like a wide letter  */
      for (y = margin; y < margin + 50; y++)
        for (x = margin; x < margin + 90; x++)
          if (x < margin + 25 || x >= margin + 65)
            {
              gfloat *p = pixels + 4 * (y * width + x);

              p[0] = 0.9f;
              p[1] = 0.6f;
              p[2] = 0.2f;
              p[3] = 1.0f;
            }

      gimp_title_style_render (style, size, 0.5, pixels, width, height);

      for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
          {
            const gfloat *p = pixels + 4 * (y * width + x);

            for (i = 0; i < 4; i++)
              g_assert_true (p[i] >= -0.001f && p[i] <= 1.001f);

            if (x == 0 || y == 0 || x == width - 1 || y == height - 1)
              g_assert_cmpfloat (p[3], <, 0.01f);

            if ((x < margin || y < margin) && p[3] > 0.05f)
              beyond++;

            if (x >= margin && x < margin + 25 && y >= margin && y < margin + 50)
              inside += p[3] / (25.0 * 50.0);
          }

      /*  chalk and stamps have small holes, the photo can be seen through
       *  glass, and others are only an outline
       */
      if (style == GIMP_TITLE_STYLE_CHALK || style == GIMP_TITLE_STYLE_STAMP)
        g_assert_cmpfloat (inside, >, 0.6);
      else if (style == GIMP_TITLE_STYLE_GLASS     ||
               style == GIMP_TITLE_STYLE_NEON_SIGN ||
               style == GIMP_TITLE_STYLE_OUTLINE)
        g_assert_cmpfloat (inside, >, 0.1);
      /*  see-through on purpose, each with its own limit  */
      else if (style == GIMP_TITLE_STYLE_WINDOW)
        g_assert_cmpfloat (inside, >, 0.02);
      else if (style == GIMP_TITLE_STYLE_HORIZON)
        g_assert_cmpfloat (inside, >, 0.65);
      else if (style == GIMP_TITLE_STYLE_TIDE)
        g_assert_cmpfloat (inside, >, 0.80);
      else if (style == GIMP_TITLE_STYLE_SPLIT)
        g_assert_cmpfloat (inside, >, 0.83);
      else if (style == GIMP_TITLE_STYLE_VELOCITY)
        g_assert_cmpfloat (inside, >, 0.86);
      else if (style == GIMP_TITLE_STYLE_BREEZE)
        g_assert_cmpfloat (inside, >, 0.87);
      else if (style == GIMP_TITLE_STYLE_SPOTLIGHT)
        g_assert_cmpfloat (inside, >, 0.88);
      else if (style == GIMP_TITLE_STYLE_ENGRAVED)
        g_assert_cmpfloat (inside, >, 0.90);
      else
        g_assert_cmpfloat (inside, >, 0.97);
      g_assert_cmpint (beyond, >, 0);

      g_free (pixels);
    }

  /*  no text yet  */
  {
    gfloat empty[4 * 16] = { 0.0f, };

    gimp_title_style_render (GIMP_TITLE_STYLE_POP, 20.0, 0.5, empty, 4, 4);
    g_assert_cmpfloat (empty[3], ==, 0.0f);
  }
}

static void
title (void)
{
  GimpImage   *image = new_photo (FALSE);
  GimpContext *context = gimp_get_user_context (gimp);
  GimpLayer   *layer;
  GimpLayer   *second;

  if (gimp_container_is_empty (gimp_data_factory_get_container (gimp->font_factory)))
    {
      g_test_skip ("no fonts");
      g_object_unref (image);
      return;
    }

  layer = gimp_image_add_title (image, context, GIMP_TITLE_STYLE_NEON,
                                "Neon", "Title");
  g_assert_nonnull (layer);
  g_assert_true (gimp_item_is_text_layer (GIMP_ITEM (layer)));
  g_assert_cmpint (gimp_layer_get_title_style (layer), ==, GIMP_TITLE_STYLE_NEON);

  /*  not on top of each other  */
  second = gimp_image_add_title (image, context, GIMP_TITLE_STYLE_GOLD,
                                 "Gold", "Title");
  g_assert_cmpint (gimp_item_get_offset_y (GIMP_ITEM (layer)), !=,
                   gimp_item_get_offset_y (GIMP_ITEM (second)));

  gimp_layer_set_title_style (layer, GIMP_TITLE_STYLE_COMIC, "Comic");
  g_assert_cmpint (gimp_layer_get_title_style (layer), ==, GIMP_TITLE_STYLE_COMIC);
  gimp_layer_set_title_style (layer, -1, NULL);
  g_assert_cmpint (gimp_layer_get_title_style (layer), ==, -1);

  gimp_image_undo (image);
  g_assert_cmpint (gimp_layer_get_title_style (layer), ==, GIMP_TITLE_STYLE_COMIC);
  gimp_image_undo (image);
  g_assert_cmpint (gimp_layer_get_title_style (layer), ==, GIMP_TITLE_STYLE_NEON);
  gimp_image_redo (image);
  g_assert_cmpint (gimp_layer_get_title_style (layer), ==, GIMP_TITLE_STYLE_COMIC);

  /*  each title was one step  */
  gimp_image_undo (image);
  gimp_image_undo (image);
  gimp_image_undo (image);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);

  g_object_unref (image);
}

int
main (int    argc,
      char **argv)
{
  int result;

  g_test_init (&argc, &argv, NULL);

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_SRCDIR",
                                       "app/tests/gimpdir");

  gimp = gimp_init_for_testing ();

  g_test_add_func ("/gimp-photo-jobs/smooth-skin", smooth_skin);
  g_test_add_func ("/gimp-photo-jobs/makeup",      makeup);
  g_test_add_func ("/gimp-photo-jobs/look",        photo_look);
  g_test_add_func ("/gimp-photo-jobs/background",  background);
  g_test_add_func ("/gimp-photo-jobs/another",     other_background);
  g_test_add_func ("/gimp-photo-jobs/blur",        background_blur);
  g_test_add_func ("/gimp-photo-jobs/shape",       shape);
  g_test_add_func ("/gimp-photo-jobs/border",      border);
  g_test_add_func ("/gimp-photo-jobs/collage",     collage);
  g_test_add_func ("/gimp-photo-jobs/mask",        only_in_mask);
  g_test_add_func ("/gimp-photo-jobs/drawing",     drawing);
  g_test_add_func ("/gimp-photo-jobs/styles",      title_styles);
  g_test_add_func ("/gimp-photo-jobs/title",       title);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
