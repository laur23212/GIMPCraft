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
#include <glib/gstdio.h>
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
#include "core/gimpdreamfile.h"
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
start (GeglBuffer  *photo,
       GeglBuffer  *mask,
       const gchar *folder)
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
                                        folder ? NULL : model, folder);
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
      async = start (photo, mask, NULL);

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

      async = start (photo, mask, NULL);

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
  async = start (photo, mask, NULL);

  if (async)
    {
      gimp_cancelable_cancel (GIMP_CANCELABLE (async));
      gimp_waitable_wait (GIMP_WAITABLE (async));
      g_object_unref (async);
    }

  g_object_unref (photo);
  g_object_unref (mask);
}

static void
write_tensors (const gchar   *path,
               const gchar   *header,
               const guint16 *numbers,
               gsize          n)
{
  GString *text   = g_string_new (NULL);
  guint64  length = GUINT64_TO_LE (strlen (header));

  g_string_append_len (text, (const gchar *) &length, 8);
  g_string_append (text, header);
  g_string_append_len (text, (const gchar *) numbers, n * 2);

  g_assert_true (g_file_set_contents (path, text->str, text->len, NULL));
  g_string_free (text, TRUE);
}

/*  2 x 3 numbers, and a change that is a product  */
static void
merge (void)
{
  /*  "half" numbers  */
  enum { ZERO = 0, HALF = 0x3800, ONE = 0x3c00, TWO = 0x4000, THREE = 0x4200,
         FOUR = 0x4400, FIVE = 0x4500, SIX = 0x4600, SEVEN = 0x4700 };

  const guint16  model[]    = { ONE, TWO, THREE, FOUR, FIVE, SIX, SEVEN };
  const guint16  change[]   = { HALF, ONE, TWO, TWO, ZERO, ZERO };
  /*  1 + 1, 2, 3 and 4 + 2, 5, 6, then turned  */
  const guint16  expected[] = { TWO, SIX, TWO, FIVE, THREE, SIX, SEVEN };
  const gchar   *header     =
    "{\"a.b.weight\":{\"dtype\":\"F16\",\"shape\":[2,3],\"data_offsets\":[0,12]},"
    "\"a.b.bias\":{\"dtype\":\"F16\",\"shape\":[1],\"data_offsets\":[12,14]}}";
  gchar         *folder     = g_dir_make_tmp ("gimp-dream-XXXXXX", NULL);
  gchar         *from       = g_build_filename (folder, "model", NULL);
  gchar         *by         = g_build_filename (folder, "change", NULL);
  gchar         *to         = g_build_filename (folder, "result", NULL);
  gchar         *data;
  gsize          size;
  GError        *error      = NULL;

  write_tensors (from, header, model, 7);
  write_tensors (by,
    "{\"lora_unet_a_b.alpha\":{\"dtype\":\"F16\",\"shape\":[],\"data_offsets\":[0,2]},"
    "\"lora_unet_a_b.lora_up.weight\":{\"dtype\":\"F16\",\"shape\":[2,1],\"data_offsets\":[2,6]},"
    "\"lora_unet_a_b.lora_down.weight\":{\"dtype\":\"F16\",\"shape\":[1,3],\"data_offsets\":[6,12]}}",
    change, 6);

  g_assert_true (gimp_dream_file_merge (from, by, to, NULL, &error));
  g_assert_no_error (error);
  g_assert_true (g_file_get_contents (to, &data, &size, NULL));
  g_assert_cmpuint (size, ==, 8 + strlen (header) + sizeof (expected));
  g_assert_cmpmem (data + size - sizeof (expected), sizeof (expected),
                   expected, sizeof (expected));
  g_free (data);
  g_unlink (to);

  /*  files that do not belong together  */
  g_assert_false (gimp_dream_file_merge (from, from, to, NULL, &error));
  g_assert_nonnull (error);
  g_clear_error (&error);
  g_assert_false (g_file_test (to, G_FILE_TEST_EXISTS));

  g_unlink (from);
  g_unlink (by);
  g_rmdir (folder);
  g_free (from);
  g_free (by);
  g_free (to);
  g_free (folder);
}

/*  The large files are not there, or only a part of them: that is an answer, and
 *  not a crash
 */
static void
no_files (void)
{
  GeglBuffer *photo;
  GeglBuffer *mask;
  GimpAsync  *async;

  new_photo (0, 0, &photo, &mask);
  async = start (photo, mask, g_get_tmp_dir ());

  if (async)
    {
      const GimpPhotoFill *result;

      gimp_waitable_wait (GIMP_WAITABLE (async));
      result = gimp_async_get_result (async);
      g_assert_cmpint (result->status, ==, GIMP_PHOTO_FILL_FAILED);
      g_assert_nonnull (result->message);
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
  g_test_add_func ("/gimp-photo-filler/no-files", no_files);
  g_test_add_func ("/gimp-photo-filler/merge", merge);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
