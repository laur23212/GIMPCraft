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

/* test-photo-filler.c — Tests how holes in photos are filled.
 *
 * tests:   app/core/gimpphotofiller.cc, gimp_drawable_paint_over()
 * related: app/tests/files/fill-green.onnx — a network that fills with the green
 *          of the photo here
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | remove people | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpasync.h"
#include "core/gimpcancelable.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-retouch.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer-new.h"
#include "core/gimpimage-new.h"
#include "core/gimpphotofiller.h"
#include "core/gimpwaitable.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  900
#define HEIGHT 640


static Gimp *gimp = NULL;


/*  red things on green, and a selection which is a little too small  */
static void
new_photo (gint         x,
           gint         y,
           GeglBuffer **photo,
           GeglBuffer **mask)
{
  const Babl *format = babl_format ("R'G'B'A u8");
  GeglColor  *green  = gegl_color_new (NULL);
  GeglColor  *red    = gegl_color_new ("#dc283c");
  GeglColor  *white  = gegl_color_new ("white");
  guchar      rgba[] = { 40, 160, 60, 255 };

  gegl_color_set_pixel (green, format, rgba);

  *photo = gegl_buffer_new (GEGL_RECTANGLE (x, y, WIDTH, HEIGHT), format);
  *mask  = gegl_buffer_new (GEGL_RECTANGLE (0, 0, WIDTH + 100, HEIGHT + 100),
                            babl_format ("Y float"));

  gegl_buffer_set_color (*photo, NULL, green);
  gegl_buffer_set_color (*photo, GEGL_RECTANGLE (x + 100, y + 100, 150, 300), red);
  gegl_buffer_set_color (*photo, GEGL_RECTANGLE (x + 800, y + 500, 40, 60), red);

  /*  this one stays  */
  gegl_buffer_set_color (*photo, GEGL_RECTANGLE (x + 500, y + 100, 50, 50), red);

  /*  the photo starts at 30, 20 of the image  */
  gegl_buffer_set_color (*mask, GEGL_RECTANGLE (30 + 102, 20 + 102, 146, 296), white);
  gegl_buffer_set_color (*mask, GEGL_RECTANGLE (30 + 802, 20 + 502, 36, 56), white);
  gegl_buffer_clear (*mask, GEGL_RECTANGLE (30 + 170, 20 + 200, 8, 8));

  g_object_unref (green);
  g_object_unref (red);
  g_object_unref (white);
}

static GimpAsync *
start (GeglBuffer *photo,
       GeglBuffer *mask)
{
  GimpAsync *async;
  gchar     *model;

  if (! gimp_photo_filler_is_supported ())
    {
      g_test_skip ("There is no ONNX Runtime");
      return NULL;
    }

  model = g_build_filename (g_getenv ("GIMP_TESTING_ABS_TOP_SRCDIR"),
                            "app", "tests", "files", "fill-green.onnx", NULL);
  async = gimp_photo_filler_fill_async (photo, mask,
                                        30 - gegl_buffer_get_x (photo),
                                        20 - gegl_buffer_get_y (photo),
                                        model);
  g_free (model);

  return async;
}

static gint
count_red (GeglBuffer *buffer)
{
  guchar *pixels = g_new (guchar, WIDTH * HEIGHT * 4);
  gint    red    = 0;

  gegl_buffer_get (buffer, NULL, 1.0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (gint i = 0; i < WIDTH * HEIGHT; i++)
    red += pixels[4 * i] > 60;

  g_free (pixels);

  return red;
}

static void
fill (void)
{
  for (gint offset = 0; offset <= 50; offset += 50)
    {
      GeglBuffer          *photo;
      GeglBuffer          *mask;
      GimpAsync           *async;
      const GimpPhotoFill *result;

      new_photo (offset, - offset, &photo, &mask);
      async = start (photo, mask);

      if (async)
        {
          GimpImage *image;
          GimpLayer *layer;
          gint       before;

          gimp_waitable_wait (GIMP_WAITABLE (async));
          result = gimp_async_get_result (async);

          g_assert_cmpint (result->status, ==, GIMP_PHOTO_FILL_DONE);
          g_assert_cmpint (gegl_buffer_get_x (result->pixels), <, offset + 100);
          g_assert_cmpint (gegl_buffer_get_x (result->pixels), >, offset + 80);

          if (offset == 0)
            {
              image = gimp_image_new (gimp, WIDTH, HEIGHT, GIMP_RGB,
                                      GIMP_PRECISION_U8_NON_LINEAR);
              layer = gimp_layer_new_from_gegl_buffer (photo, image,
                                                       babl_format ("R'G'B'A u8"),
                                                       "photo", 1.0,
                                                       GIMP_LAYER_MODE_NORMAL, NULL);
              gimp_image_add_layer (image, layer, NULL, 0, FALSE);
              gimp_image_undo_free (image);

              before = count_red (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)));
              g_assert_cmpint (before, ==, 150 * 300 + 40 * 60 + 50 * 50);

              /*  only what was not selected is still there  */
              g_assert_true (gimp_drawable_paint_over (GIMP_DRAWABLE (layer),
                                                       result->pixels, "Remove"));
              g_assert_cmpint (count_red (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer))),
                               ==, 50 * 50);

              g_assert_true (gimp_image_undo (image));
              g_assert_cmpint (count_red (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer))),
                               ==, before);

              g_object_unref (image);
            }

          g_object_unref (async);
        }

      g_object_unref (photo);
      g_object_unref (mask);
    }
}

static void
nothing (void)
{
  GeglBuffer *photo;
  GeglBuffer *mask;

  new_photo (0, 0, &photo, &mask);

  for (gint all = 0; all < 2; all++)
    {
      GeglColor *color = gegl_color_new (all ? "white" : "black");
      GimpAsync *async;

      gegl_buffer_set_color (mask, NULL, color);
      g_object_unref (color);

      async = start (photo, mask);

      if (async)
        {
          const GimpPhotoFill *result;

          gimp_waitable_wait (GIMP_WAITABLE (async));
          result = gimp_async_get_result (async);
          g_assert_cmpint (result->status, ==, GIMP_PHOTO_FILL_NOTHING);
          g_object_unref (async);
        }
    }

  g_object_unref (photo);
  g_object_unref (mask);
}

static void
canceled (void)
{
  GeglBuffer *photo;
  GeglBuffer *mask;
  GimpAsync  *async;

  new_photo (0, 0, &photo, &mask);
  async = start (photo, mask);

  if (async)
    {
      gimp_cancelable_cancel (GIMP_CANCELABLE (async));
      gimp_waitable_wait (GIMP_WAITABLE (async));
      g_object_unref (async);
    }

  g_object_unref (photo);
  g_object_unref (mask);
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

  g_test_add_func ("/gimp-photo-filler/fill",     fill);
  g_test_add_func ("/gimp-photo-filler/nothing",  nothing);
  g_test_add_func ("/gimp-photo-filler/canceled", canceled);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
