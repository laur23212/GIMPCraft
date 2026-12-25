/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * test-retouch.c
 * Copyright (C) 2026 GIMPCraft contributors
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


#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-retouch.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"

#include "tests.h"

#include "gimp-app-test-utils.h"


#define SIZE 128

#define ADD_TEST(function) \
  g_test_add ("/gimp-retouch/" #function, \
              Fixture, gimp, setup, function, teardown);


typedef struct
{
  GimpImage    *image;
  GimpDrawable *drawable;
} Fixture;


/*  vertical stripes, 8 pixels wide  */
static guchar
stripe (gint x)
{
  return (x / 8) % 2 ? 200 : 60;
}

static void
setup (Fixture       *fixture,
       gconstpointer  data)
{
  GimpLayer *layer;
  guchar    *pixels = g_new (guchar, SIZE * SIZE * 4);
  gint       x, y;

  for (y = 0; y < SIZE; y++)
    for (x = 0; x < SIZE; x++)
      {
        guchar *p = pixels + (y * SIZE + x) * 4;

        p[0] = p[1] = p[2] = stripe (x);
        p[3] = 255;
      }

  fixture->image = gimp_image_new (GIMP (data), SIZE, SIZE,
                                   GIMP_RGB, GIMP_PRECISION_U8_NON_LINEAR);

  layer = gimp_layer_new (fixture->image, SIZE, SIZE,
                          gimp_image_get_layer_format (fixture->image, TRUE),
                          "layer", GIMP_OPACITY_OPAQUE,
                          GIMP_LAYER_MODE_NORMAL);

  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL, 0,
                   babl_format ("R'G'B'A u8"), pixels, GEGL_AUTO_ROWSTRIDE);

  gimp_image_add_layer (fixture->image, layer, NULL, 0, FALSE);

  fixture->drawable = GIMP_DRAWABLE (layer);

  g_free (pixels);
}

static void
teardown (Fixture       *fixture,
          gconstpointer  data)
{
  g_object_unref (fixture->image);
}

static guchar *
get_pixels (Fixture *fixture)
{
  guchar *pixels = g_new (guchar, SIZE * SIZE * 4);

  gegl_buffer_get (gimp_drawable_get_buffer (fixture->drawable), NULL, 1.0,
                   babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  return pixels;
}

static void
paint (Fixture *fixture,
       gint     x,
       gint     y,
       gint     width,
       gint     height,
       guchar   r,
       guchar   g,
       guchar   b)
{
  guchar     pixel[4] = { r, g, b, 255 };
  GeglColor *color    = gegl_color_new (NULL);

  gegl_color_set_pixel (color, babl_format ("R'G'B'A u8"), pixel);
  gegl_buffer_set_color (gimp_drawable_get_buffer (fixture->drawable),
                         GEGL_RECTANGLE (x, y, width, height), color);
  g_object_unref (color);
}

static void
select_rectangle (Fixture *fixture,
                  gint     x,
                  gint     y,
                  gint     width,
                  gint     height)
{
  gimp_channel_select_rectangle (gimp_image_get_mask (fixture->image),
                                 x, y, width, height,
                                 GIMP_CHANNEL_OP_REPLACE,
                                 FALSE, 0.0, 0.0, TRUE);
}

static void
assert_pixels_equal (const guchar *a,
                     const guchar *b)
{
  g_assert_cmpmem (a, SIZE * SIZE * 4, b, SIZE * SIZE * 4);
}

/*  the hole gets the stripes back, and nothing else changes  */
static void
inpaint (Fixture       *fixture,
         gconstpointer  data)
{
  guchar *original = get_pixels (fixture);
  guchar *flawed;
  guchar *result;
  guchar *repeated;
  gint    wrong    = 0;
  gint    x, y, i;

  paint (fixture, 50, 50, 24, 24, 255, 0, 0);
  flawed = get_pixels (fixture);

  select_rectangle (fixture, 48, 48, 28, 28);

  g_assert_true (gimp_drawable_inpaint (fixture->drawable, NULL,
                                        GEGL_RECTANGLE (48, 48, 28, 28),
                                        NULL, 0, 0, FALSE, TRUE, "test"));
  result = get_pixels (fixture);

  for (y = 0; y < SIZE; y++)
    for (x = 0; x < SIZE; x++)
      {
        const guchar *p = result   + (y * SIZE + x) * 4;
        const guchar *o = original + (y * SIZE + x) * 4;

        if (x >= 48 && x < 76 && y >= 48 && y < 76)
          wrong += ABS (p[0] - o[0]) > 40 || ABS (p[1] - o[1]) > 40;
        else
          for (i = 0; i < 4; i++)
            g_assert_cmpint (p[i], ==, o[i]);
      }

  g_assert_cmpint (wrong, <, 28 * 28 / 20);

  /*  undo brings the flaw back, and the result does not depend on chance  */
  g_assert_true (gimp_image_undo (fixture->image));
  repeated = get_pixels (fixture);
  assert_pixels_equal (repeated, flawed);
  g_free (repeated);

  gimp_drawable_inpaint (fixture->drawable, NULL,
                         GEGL_RECTANGLE (48, 48, 28, 28),
                         NULL, 0, 0, FALSE, TRUE, "test");
  repeated = get_pixels (fixture);
  assert_pixels_equal (repeated, result);

  g_free (repeated);
  g_free (result);
  g_free (flawed);
  g_free (original);
}

/*  a patch from two stripes further has the same stripes  */
static void
patch (Fixture       *fixture,
       gconstpointer  data)
{
  guchar *original = get_pixels (fixture);
  guchar *result;
  gint    x, y;

  paint (fixture, 52, 52, 16, 16, 255, 0, 0);
  select_rectangle (fixture, 50, 50, 20, 20);

  g_assert_true (gimp_drawable_patch (fixture->drawable, -32, 0, FALSE, 1.0,
                                      "test"));
  result = get_pixels (fixture);

  for (y = 0; y < SIZE; y++)
    for (x = 0; x < SIZE; x++)
      {
        gint o = (y * SIZE + x) * 4;

        g_assert_cmpint (ABS (result[o]     - original[o]),     <=, 3);
        g_assert_cmpint (ABS (result[o + 1] - original[o + 1]), <=, 3);
      }

  g_free (result);
  g_free (original);
}

static void
content_aware_move (Fixture       *fixture,
                    gconstpointer  data)
{
  guchar       *result;
  const guchar *p;

  paint (fixture, 30, 60, 10, 10, 0, 0, 255);
  select_rectangle (fixture, 28, 58, 14, 14);

  g_assert_true (gimp_drawable_content_aware_move (fixture->drawable, 48, 0,
                                                   FALSE, 0.0, "test"));
  result = get_pixels (fixture);

  p = result + (65 * SIZE + 35 + 48) * 4;
  g_assert_cmpint (p[0], ==, 0);
  g_assert_cmpint (p[2], ==, 255);

  p = result + (65 * SIZE + 35) * 4;
  g_assert_cmpint (ABS (p[0] - stripe (35)), <, 40);
  g_assert_cmpint (ABS (p[2] - stripe (35)), <, 40);

  g_free (result);
}

/*  What is moved keeps its colors, what was around it there becomes as it is here
 */
static void
move_keeps_colors (Fixture       *fixture,
                   gconstpointer  data)
{
  guchar       *result;
  const guchar *p;

  paint (fixture, 0, 40, 48, 48, 30, 30, 30);
  paint (fixture, 64, 40, 48, 48, 230, 230, 230);
  paint (fixture, 18, 58, 12, 12, 0, 90, 220);
  select_rectangle (fixture, 10, 50, 28, 28);

  g_assert_true (gimp_drawable_content_aware_move (fixture->drawable, 64, 0,
                                                   TRUE, 0.1, "test"));
  result = get_pixels (fixture);

  p = result + (64 * SIZE + 24 + 64) * 4;
  g_assert_cmpint (p[0], <, 40);
  g_assert_cmpint (ABS (p[2] - 220), <, 25);

  p = result + (54 * SIZE + 24 + 64) * 4;
  g_assert_cmpint (p[0], >, 215);
  g_assert_cmpint (p[2], >, 215);

  g_free (result);
}

/*  The wall gets one brightness again. What is on it stays, and so does something
 *  black next to it
 */
static void
erase_shadow (Fixture       *fixture,
              gconstpointer  data)
{
  guchar *pixels;
  gint    x, y;

  /*  a wall with fine lines, a shadow on it, and a black coat  */
  for (y = 0; y < SIZE; y++)
    {
      gint light = y % 4 ? 220 : 200;

      paint (fixture, 0, y, SIZE, 1, light, light, light);
      if (y >= 40 && y < 80)
        paint (fixture, 30, y, 40, 1, light / 2, light / 2, light / 2 + 8);
    }
  paint (fixture, 90, 0, SIZE - 90, SIZE, 12, 12, 14);

  gimp_channel_select_rectangle (gimp_image_get_mask (fixture->image),
                                 22, 32, 74, 56, GIMP_CHANNEL_OP_REPLACE,
                                 FALSE, 0.0, 0.0, FALSE);

  for (x = 0; x < 3; x++)
    g_assert_true (gimp_drawable_erase_shadow (fixture->drawable, NULL,
                                               GEGL_RECTANGLE (22, 32, 74, 56),
                                               x > 0, x == 0, "shadow"));

  pixels = get_pixels (fixture);

  for (y = 44; y < 76; y++)
    {
      const guchar *p = pixels + 4 * (y * SIZE + 50);

      g_assert_cmpint (ABS (p[0] - (y % 4 ? 220 : 200)), <, 22);
      g_assert_cmpint (ABS (p[0] - p[2]), <, 8);
    }

  /*  the lines are still there  */
  g_assert_cmpint (pixels[4 * (61 * SIZE + 50)], >,
                   pixels[4 * (60 * SIZE + 50)] + 8);
  /*  the coat  */
  g_assert_cmpint (pixels[4 * (60 * SIZE + 93)], <, 30);
  /*  and what was not chosen  */
  g_assert_cmpint (pixels[4 * (10 * SIZE + 10)], ==, 220);

  g_free (pixels);
}

/*  the seed decides between two pupils, without it the larger one counts  */
static void
red_eye (Fixture       *fixture,
         gconstpointer  data)
{
  guchar *result;
  gint    small = (24 * SIZE + 24) * 4;
  gint    large = (84 * SIZE + 84) * 4;

  paint (fixture, 20, 20, 8,  8,  200, 30, 30);
  paint (fixture, 76, 76, 16, 16, 200, 30, 30);

  g_assert_true (gimp_drawable_remove_red_eye (fixture->drawable,
                                               GEGL_RECTANGLE (0, 0, SIZE, SIZE),
                                               GEGL_RECTANGLE (24, 24, 1, 1),
                                               0.35, 0.5, "test"));
  result = get_pixels (fixture);
  g_assert_cmpint (result[small], <=, 31);
  g_assert_cmpint (result[large], ==, 200);
  g_free (result);

  g_assert_true (gimp_drawable_remove_red_eye (fixture->drawable,
                                               GEGL_RECTANGLE (0, 0, SIZE, SIZE),
                                               NULL, 0.35, 0.5, "test"));
  result = get_pixels (fixture);
  g_assert_cmpint (result[large], <=, 31);
  g_free (result);

  g_assert_false (gimp_drawable_remove_red_eye (fixture->drawable,
                                                GEGL_RECTANGLE (0, 0, SIZE, SIZE),
                                                NULL, 0.35, 0.5, "test"));
}

static void
erase_similar (Fixture       *fixture,
               gconstpointer  data)
{
  guchar *result;

  g_assert_true (gimp_drawable_erase_similar (fixture->drawable, 4, 4,
                                              TRUE, FALSE, 0.1, 1.0, FALSE,
                                              "test"));
  result = get_pixels (fixture);
  g_assert_cmpint (result[4 * 4 + 3],  ==, 0);
  g_assert_cmpint (result[12 * 4 + 3], ==, 255);
  g_assert_cmpint (result[20 * 4 + 3], ==, 255);
  g_free (result);

  g_assert_true (gimp_drawable_erase_similar (fixture->drawable, 20, 4,
                                              FALSE, FALSE, 0.1, 1.0, FALSE,
                                              "test"));
  result = get_pixels (fixture);
  g_assert_cmpint (result[12 * 4 + 3], ==, 255);
  g_assert_cmpint (result[20 * 4 + 3], ==, 0);
  g_assert_cmpint (result[36 * 4 + 3], ==, 0);
  g_free (result);
}

static gint
get_history_red (Fixture  *fixture,
                 gboolean  marked)
{
  GeglBuffer *state;
  gint        off_x, off_y;
  guchar      pixel[4];

  state = gimp_drawable_get_history_state (fixture->drawable, marked,
                                           &off_x, &off_y);
  g_assert_nonnull (state);
  g_assert_cmpint (off_x, ==, 0);
  g_assert_cmpint (off_y, ==, 0);

  gegl_buffer_get (state, GEGL_RECTANGLE (4, 4, 1, 1), 1.0,
                   babl_format ("R'G'B'A u8"), pixel,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  g_object_unref (state);

  return pixel[0];
}

/*  the state can lie before or after the current one  */
static void
history (Fixture       *fixture,
         gconstpointer  data)
{
  gimp_drawable_push_undo (fixture->drawable, "one", NULL, 0, 0, 16, 16);
  paint (fixture, 0, 0, 16, 16, 100, 0, 0);

  g_assert_false (gimp_image_has_history_source (fixture->image));
  gimp_image_mark_history_source (fixture->image);
  g_assert_true (gimp_image_has_history_source (fixture->image));

  gimp_drawable_push_undo (fixture->drawable, "two", NULL, 0, 0, 16, 16);
  paint (fixture, 0, 0, 16, 16, 250, 0, 0);

  g_assert_cmpint (get_history_red (fixture, FALSE), ==, stripe (4));
  g_assert_cmpint (get_history_red (fixture, TRUE),  ==, 100);

  gimp_image_undo (fixture->image);
  g_assert_cmpint (get_history_red (fixture, TRUE),  ==, 100);

  gimp_image_undo (fixture->image);
  g_assert_cmpint (get_history_red (fixture, FALSE), ==, stripe (4));
  g_assert_cmpint (get_history_red (fixture, TRUE),  ==, 100);
}

int
main (int    argc,
      char **argv)
{
  Gimp *gimp;
  int   result;

  g_test_init (&argc, &argv, NULL);

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_SRCDIR",
                                       "app/tests/gimpdir");

  gimp = gimp_init_for_testing ();

  ADD_TEST (inpaint);
  ADD_TEST (patch);
  ADD_TEST (content_aware_move);
  ADD_TEST (move_keeps_colors);
  ADD_TEST (erase_shadow);
  ADD_TEST (red_eye);
  ADD_TEST (erase_similar);
  ADD_TEST (history);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
