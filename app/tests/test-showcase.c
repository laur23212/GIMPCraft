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
/* test-showcase.c — A new picture in a design gets the look of the old one.
 *
 * tests:   app/core/gimpimage-showcase.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-pick-item.h"
#include "core/gimpimage-showcase.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define PHOTO_WIDTH  600
#define PHOTO_HEIGHT 400

static Gimp *gimp = NULL;


/*  a colored ball in front of a gradient, and where the ball is  */
static GeglBuffer *
new_photo (GeglBuffer **mask)
{
  GeglBuffer *photo;
  gfloat     *pixels = g_new (gfloat, PHOTO_WIDTH * PHOTO_HEIGHT * 4);
  gfloat     *shape  = g_new (gfloat, PHOTO_WIDTH * PHOTO_HEIGHT);
  gint        x, y, i;

  for (y = 0, i = 0; y < PHOTO_HEIGHT; y++)
    for (x = 0; x < PHOTO_WIDTH; x++, i++)
      {
        gfloat r    = hypotf (x - 300, y - 210) / 150.0f;
        gfloat wave = 0.5f + 0.5f * sinf (x * 0.05f) * cosf (y * 0.04f);

        shape[i] = CLAMP ((1.0f - r) * 150.0f + 0.5f, 0.0f, 1.0f);

        if (r < 1.0f)
          {
            pixels[i * 4]     = 0.15f + 0.8f * wave;
            pixels[i * 4 + 1] = 0.1f  + 0.4f * wave;
            pixels[i * 4 + 2] = 0.05f + 0.7f * y / PHOTO_HEIGHT;
          }
        else
          {
            pixels[i * 4]     = 0.2f * x / PHOTO_WIDTH;
            pixels[i * 4 + 1] = 0.6f * y / PHOTO_HEIGHT;
            pixels[i * 4 + 2] = 0.9f;
          }

        pixels[i * 4 + 3] = 1.0f;
      }

  photo = gegl_buffer_new (GEGL_RECTANGLE (0, 0, PHOTO_WIDTH, PHOTO_HEIGHT),
                           babl_format ("R'G'B'A u8"));
  gegl_buffer_set (photo, NULL, 0, babl_format ("R'G'B'A float"), pixels,
                   GEGL_AUTO_ROWSTRIDE);

  *mask = gegl_buffer_new (GEGL_RECTANGLE (0, 0, PHOTO_WIDTH, PHOTO_HEIGHT),
                           babl_format ("Y float"));
  gegl_buffer_set (*mask, NULL, 0, babl_format ("Y float"), shape,
                   GEGL_AUTO_ROWSTRIDE);

  g_free (pixels);
  g_free (shape);

  return photo;
}

/*  A design with a picture that was made like @look says  */
static GimpLayer *
new_design (GimpImage         **image,
            const GimpShowcase *look)
{
  GeglBuffer *mask;
  GeglBuffer *photo = new_photo (&mask);
  GeglBuffer *result;
  GimpLayer  *layer;
  gint        x, y;

  result = gimp_showcase_render (photo, mask, look, &x, &y);

  *image = gimp_image_new (gimp, 1000, 800, GIMP_RGB, GIMP_PRECISION_U8_NON_LINEAR);
  layer  = gimp_layer_new (*image,
                           gegl_buffer_get_width  (result),
                           gegl_buffer_get_height (result),
                           babl_format ("R'G'B'A u8"), "Showcase",
                           GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_copy (result, NULL, GEGL_ABYSS_NONE,
                    gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL);
  gimp_item_set_offset (GIMP_ITEM (layer), x, y);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_STICKER);
  gimp_image_add_layer (*image, layer, NULL, 0, FALSE);

  g_object_unref (result);
  g_object_unref (photo);
  g_object_unref (mask);

  return layer;
}

static GimpShowcase
get_look (GimpShowcaseStyle style,
          gboolean          cut_out)
{
  GimpShowcase look = { style, cut_out, };

  look.box   = *GEGL_RECTANGLE (200, 150, 500, 420);
  look.step  = 11.0;
  look.zoom  = 1.0;
  look.ink[0] = 0.10f; look.ink[1] = 0.12f; look.ink[2] = 0.30f;
  look.paper[0] = 0.95f; look.paper[1] = 0.92f; look.paper[2] = 0.80f;

  return look;
}

/*  what was done to a picture is found in its pixels  */
static void
test_finds_the_look (void)
{
  static const struct
  {
    GimpShowcaseStyle style;
    gboolean          cut_out;
  }
  looks[] =
  {
    { GIMP_SHOWCASE_PLAIN,   TRUE  },
    { GIMP_SHOWCASE_PLAIN,   FALSE },
    { GIMP_SHOWCASE_MONO,    TRUE  },
    { GIMP_SHOWCASE_MONO,    FALSE },
    { GIMP_SHOWCASE_DUO,     TRUE  },
    { GIMP_SHOWCASE_DUO,     FALSE },
    { GIMP_SHOWCASE_DOTS,    TRUE  },
    { GIMP_SHOWCASE_DOTS,    FALSE },
    { GIMP_SHOWCASE_SHAPE,   TRUE  },
    { GIMP_SHOWCASE_STICKER, TRUE  }
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (looks); i++)
    {
      GimpShowcase  look = get_look (looks[i].style, looks[i].cut_out);
      GimpShowcase  found;
      GimpImage    *image;
      GimpLayer    *layer = new_design (&image, &look);

      g_assert_true (gimp_showcase_is_possible (layer));
      gimp_showcase_examine (layer, &found);

      g_assert_cmpint (found.style,   ==, look.style);
      g_assert_cmpint (found.cut_out, ==, look.cut_out);

      if (look.style == GIMP_SHOWCASE_DOTS)
        {
          g_assert_cmpfloat (fabs (found.step - look.step), <, 0.4);
          g_assert_cmpfloat (fabsf (found.ink[2] - look.ink[2]), <, 0.02f);
        }

      if (! look.cut_out)
        {
          g_assert_cmpint (ABS (found.box.x - look.box.x), <, 12);
          g_assert_cmpint (ABS (found.box.width - look.box.width), <, 16);
        }

      g_object_unref (image);
    }
}

/*  it is as large as the old one, and in the same place  */
static void
test_fits_the_place (void)
{
  GimpShowcase  look = get_look (GIMP_SHOWCASE_PLAIN, FALSE);
  GeglBuffer   *mask;
  GeglBuffer   *photo = new_photo (&mask);
  GeglBuffer   *result;
  gint          x, y, width, height;

  result = gimp_showcase_render (photo, NULL, &look, &x, &y);
  g_assert_cmpint (x, ==, 200);
  g_assert_cmpint (y, ==, 150);
  g_assert_cmpint (gegl_buffer_get_width  (result), ==, 500);
  g_assert_cmpint (gegl_buffer_get_height (result), ==, 420);
  g_object_unref (result);

  look.cut_out = TRUE;
  result = gimp_showcase_render (photo, mask, &look, &x, &y);
  width  = gegl_buffer_get_width  (result);
  height = gegl_buffer_get_height (result);

  /*  a ball stays round  */
  g_assert_cmpint (ABS (width - height), <=, 3);
  g_assert_cmpfloat (fabs (sqrt ((gdouble) width * height) - sqrt (500.0 * 420.0)),
                     <, 4.0);
  g_assert_cmpint (ABS (x + width  / 2 - 450), <=, 2);
  g_assert_cmpint (ABS (y + height / 2 - 360), <=, 2);
  g_object_unref (result);

  /*  what stands at the bottom of the page still does  */
  look.bottom = TRUE;
  result = gimp_showcase_render (photo, mask, &look, &x, &y);
  g_assert_cmpint (y + gegl_buffer_get_height (result), ==, 570);
  g_object_unref (result);

  g_object_unref (photo);
  g_object_unref (mask);
}

/*  A photo without transparency gets some, that is part of the same step  */
static void
test_undo_opaque (void)
{
  GimpShowcase  look = { 0, };
  GimpImage    *image;
  GimpLayer    *layer;
  GeglBuffer   *photo;
  GeglBuffer   *result;
  gint          x, y;

  image = gimp_create_image (gimp, 300, 200, GIMP_RGB,
                             GIMP_PRECISION_U8_NON_LINEAR, FALSE);
  layer = gimp_layer_new (image, 300, 200,
                          gimp_image_get_layer_format (image, FALSE),
                          "Photo", GIMP_OPACITY_OPAQUE,
                          GIMP_LAYER_MODE_NORMAL);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);

  photo = gegl_buffer_new (GEGL_RECTANGLE (0, 0, 60, 60),
                           babl_format ("R'G'B'A u8"));
  gimp_showcase_examine (layer, &look);
  result = gimp_showcase_render (photo, NULL, &look, &x, &y);
  gimp_showcase_apply (layer, &look, NULL, NULL, result, x, y, "New", TRUE);
  g_assert_true (gimp_drawable_has_alpha (GIMP_DRAWABLE (layer)));

  g_assert_true (gimp_image_undo (image));
  g_assert_false (gimp_drawable_has_alpha (GIMP_DRAWABLE (layer)));
  g_assert_cmpstr (gimp_object_get_name (layer), ==, "Photo");

  g_object_unref (result);
  g_object_unref (photo);
  g_object_unref (image);
}

/*  As leaves or fur: many edges, and all from dark to light  */
static GeglBuffer *
new_texture (void)
{
  GeglBuffer *photo;
  gfloat     *pixels = g_new (gfloat, PHOTO_WIDTH * PHOTO_HEIGHT * 4);
  gint        x, y, i;

  for (y = 0, i = 0; y < PHOTO_HEIGHT; y++)
    for (x = 0; x < PHOTO_WIDTH; x++, i++)
      {
        gfloat wave = 0.5f + 0.5f * sinf (x * 0.21f) * cosf (y * 0.17f);

        pixels[i * 4]     = wave;
        pixels[i * 4 + 1] = 0.8f * wave;
        pixels[i * 4 + 2] = 0.5f * wave;
        pixels[i * 4 + 3] = 1.0f;
      }

  photo = gegl_buffer_new (GEGL_RECTANGLE (0, 0, PHOTO_WIDTH, PHOTO_HEIGHT),
                           babl_format ("R'G'B'A u8"));
  gegl_buffer_set (photo, NULL, 0, babl_format ("R'G'B'A float"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  return photo;
}

/*  The colors of a silk print stay with the picture, also for the third photo  */
static void
test_pop_colors (void)
{
  static const gfloat tones[3][3] =
  {
    { 0.05f, 0.23f, 0.18f }, { 0.12f, 0.66f, 0.48f }, { 1.00f, 0.94f, 0.96f }
  };
  GimpShowcase  look = get_look (GIMP_SHOWCASE_POP, FALSE);
  GimpShowcase  found, again;
  GimpImage    *image;
  GimpLayer    *layer;
  GeglBuffer   *photo = new_texture ();
  GeglBuffer   *result;
  gint          x, y, i;

  look.n_tones = 3;
  memcpy (look.tones, tones, sizeof (tones));

  result = gimp_showcase_render (photo, NULL, &look, &x, &y);
  image  = gimp_image_new (gimp, 1000, 800, GIMP_RGB, GIMP_PRECISION_U8_NON_LINEAR);
  layer  = gimp_layer_new (image,
                           gegl_buffer_get_width  (result),
                           gegl_buffer_get_height (result),
                           babl_format ("R'G'B'A u8"), "Showcase",
                           GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_copy (result, NULL, GEGL_ABYSS_NONE,
                    gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  g_object_unref (result);

  gimp_showcase_examine (layer, &found);

  g_assert_cmpint (found.style,   ==, GIMP_SHOWCASE_POP);
  g_assert_cmpint (found.n_tones, ==, 3);
  for (i = 0; i < 9; i++)
    g_assert_cmpfloat (fabsf (found.tones[i / 3][i % 3] - tones[i / 3][i % 3]), <, 0.02f);

  result = gimp_showcase_render (photo, NULL, &found, &x, &y);
  gimp_showcase_apply (layer, &found, NULL, NULL, result, x, y, "New", TRUE);
  gimp_showcase_examine (layer, &again);

  g_assert_cmpint (again.style,   ==, GIMP_SHOWCASE_POP);
  g_assert_cmpint (again.n_tones, ==, 3);
  for (i = 0; i < 9; i++)
    g_assert_cmpfloat (fabsf (again.tones[i / 3][i % 3] - found.tones[i / 3][i % 3]), <, 0.005f);

  g_object_unref (result);
  g_object_unref (photo);
  g_object_unref (image);
}

/*  Between the dots there is the paper, but it is the picture that is meant  */
static void
test_printed_on_paper (void)
{
  GimpShowcase  look  = get_look (GIMP_SHOWCASE_DOTS, FALSE);
  GimpImage    *image;
  GimpLayer    *print = new_design (&image, &look);
  GimpLayer    *paper;
  GimpLayer    *page;
  GimpLayer    *tape;
  GeglColor    *color;
  gint          x, y;

  color = gegl_color_new ("#f5edda");

  page = gimp_layer_new (image, 1000, 800, babl_format ("R'G'B'A u8"), "Page",
                         GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (page)), NULL, color);
  gimp_image_add_layer (image, page, NULL, 1, FALSE);

  paper = gimp_layer_new (image, 560, 480, babl_format ("R'G'B'A u8"), "Paper",
                          GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (paper)), NULL, color);
  gimp_item_set_offset (GIMP_ITEM (paper), 170, 120);
  gimp_image_add_layer (image, paper, NULL, 1, FALSE);

  tape = gimp_layer_new (image, 540, 400, babl_format ("R'G'B'A u8"), "Tape",
                         GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (tape)),
                         GEGL_RECTANGLE (0, 0, 60, 20), color);
  gimp_item_set_offset (GIMP_ITEM (tape), 175, 122);
  gimp_image_add_layer (image, tape, NULL, 0, FALSE);
  g_object_unref (color);

  for (y = 200; y < 500; y += 37)
    for (x = 260; x < 640; x += 41)
      g_assert_true (gimp_image_pick_layer (image, x, y, NULL) == print);

  /*  its margin, and the page  */
  g_assert_true (gimp_image_pick_layer (image, 180, 590, NULL) == paper);
  g_assert_true (gimp_image_pick_layer (image, 50, 50, NULL)   == page);

  g_assert_true (gimp_showcase_find_picture (paper) == print);
  g_assert_true (gimp_showcase_find_picture (print) == print);
  g_assert_true (gimp_showcase_find_picture (page)  == page);

  g_object_unref (image);
}

/*  Several changes are one step, and the next picture gets the first look  */
static void
test_undo_and_again (void)
{
  GimpShowcase  look = get_look (GIMP_SHOWCASE_DOTS, FALSE);
  GimpShowcase  was, other, again;
  GimpImage    *image;
  GimpLayer    *layer = new_design (&image, &look);
  GeglBuffer   *mask;
  GeglBuffer   *photo = new_photo (&mask);
  GeglBuffer   *result;
  gint          width = gimp_item_get_width (GIMP_ITEM (layer));
  gint          x, y, i;

  gimp_showcase_examine (layer, &was);

  other = was;
  other.style   = GIMP_SHOWCASE_MONO;
  other.cut_out = TRUE;

  for (i = 0; i < 3; i++)
    {
      other.zoom = 1.0 - 0.1 * i;
      result = gimp_showcase_render (photo, mask, &other, &x, &y);
      gimp_showcase_apply (layer, &was, NULL, NULL, result, x, y, "New", i == 0);
      g_object_unref (result);
    }

  g_assert_cmpint (gimp_item_get_width (GIMP_ITEM (layer)), !=, width);
  g_assert_cmpstr (gimp_object_get_name (layer), ==, "New");
  g_assert_false (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER));

  /*  moved, and then replaced again  */
  gimp_item_translate (GIMP_ITEM (layer), 40, -10, TRUE);
  gimp_showcase_examine (layer, &again);
  g_assert_cmpint (again.style,   ==, GIMP_SHOWCASE_DOTS);
  g_assert_cmpint (again.cut_out, ==, FALSE);
  g_assert_cmpint (again.box.x, ==, was.box.x + 40);
  g_assert_cmpint (again.box.y, ==, was.box.y - 10);
  g_assert_cmpint (again.box.width, ==, was.box.width);

  gimp_image_undo (image);
  gimp_image_undo (image);

  g_assert_cmpint (gimp_item_get_width (GIMP_ITEM (layer)), ==, width);
  g_assert_cmpstr (gimp_object_get_name (layer), ==, "Showcase");
  g_assert_true (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER));
  gimp_showcase_examine (layer, &again);
  g_assert_cmpint (again.style, ==, GIMP_SHOWCASE_DOTS);
  g_assert_null (gimp_item_parasite_find (GIMP_ITEM (layer), "gimpcraft-showcase"));

  gimp_image_redo (image);
  g_assert_cmpstr (gimp_object_get_name (layer), ==, "New");

  g_object_unref (photo);
  g_object_unref (mask);
  g_object_unref (image);
}

/*  The effects can be taken away later: the photo is still there, in color  */
static void
test_keeps_the_photo (void)
{
  GimpShowcase  look = get_look (GIMP_SHOWCASE_MONO, FALSE);
  GimpShowcase  was, now;
  GimpImage    *image;
  GimpLayer    *layer = new_design (&image, &look);
  GeglBuffer   *mask;
  GeglBuffer   *photo = new_photo (&mask);
  GeglBuffer   *kept;
  GeglBuffer   *result;
  GBytes       *packed;
  guchar        before[4], after[4];
  gboolean      edited;
  gint          x, y, i;

  g_assert_false (gimp_showcase_has_photo (layer));

  gimp_showcase_examine (layer, &was);
  g_assert_cmpint (was.style, ==, GIMP_SHOWCASE_MONO);

  now      = was;
  now.zoom = 1.5;
  now.x    = 0.25;

  packed = gimp_showcase_pack_photo (photo);
  g_assert_nonnull (packed);

  result = gimp_showcase_render (photo, NULL, &now, &x, &y);
  gimp_showcase_apply (layer, &was, &now, packed, result, x, y, "New", TRUE);
  g_object_unref (result);
  g_bytes_unref (packed);

  /*  it is black and white now, but the photo is not  */
  g_assert_true (gimp_showcase_has_photo (layer));
  kept = gimp_showcase_get_photo (layer);
  g_assert_nonnull (kept);
  g_assert_cmpint (gegl_buffer_get_width  (kept), ==, PHOTO_WIDTH);
  g_assert_cmpint (gegl_buffer_get_height (kept), ==, PHOTO_HEIGHT);

  gegl_buffer_get (photo, GEGL_RECTANGLE (300, 300, 1, 1), 1.0,
                   babl_format ("R'G'B'A u8"), before,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  gegl_buffer_get (kept, GEGL_RECTANGLE (300, 300, 1, 1), 1.0,
                   babl_format ("R'G'B'A u8"), after,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  for (i = 0; i < 4; i++)
    g_assert_cmpint (ABS (before[i] - after[i]), <, 12);

  /*  what the design had, and what it is now  */
  gimp_showcase_examine (layer, &was);
  now = was;
  gimp_showcase_get_now (layer, kept, &now, &edited);
  g_assert_false (edited);
  g_assert_cmpint (was.style, ==, GIMP_SHOWCASE_MONO);
  g_assert_cmpint (now.style, ==, GIMP_SHOWCASE_MONO);
  g_assert_cmpfloat_with_epsilon (now.zoom, 1.5,  0.002);
  g_assert_cmpfloat_with_epsilon (now.x,    0.25, 0.002);

  /*  without the effect  */
  now.style = GIMP_SHOWCASE_PLAIN;
  result = gimp_showcase_render (kept, NULL, &now, &x, &y);
  gimp_showcase_apply (layer, &was, &now, NULL, result, x, y, NULL, TRUE);
  g_object_unref (result);

  g_assert_cmpstr (gimp_object_get_name (layer), ==, "New");
  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (5, 5, 1, 1), 1.0,
                   babl_format ("R'G'B'A u8"), after,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  g_assert_cmpint (after[2], >, after[0] + 60);

  gimp_showcase_examine (layer, &was);
  now = was;
  gimp_showcase_get_now (layer, kept, &now, &edited);
  g_assert_cmpint (was.style, ==, GIMP_SHOWCASE_MONO);
  g_assert_cmpint (now.style, ==, GIMP_SHOWCASE_PLAIN);
  g_assert_false (edited);

  /*  somebody paints on it  */
  after[0] = 255 - after[0];
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (5, 5, 1, 1), 0,
                   babl_format ("R'G'B'A u8"), after, GEGL_AUTO_ROWSTRIDE);
  gimp_showcase_get_now (layer, kept, &now, &edited);
  g_assert_true (edited);

  gimp_image_undo (image);
  gimp_image_undo (image);
  g_assert_false (gimp_showcase_has_photo (layer));
  g_assert_cmpstr (gimp_object_get_name (layer), ==, "Showcase");

  g_object_unref (kept);
  g_object_unref (photo);
  g_object_unref (mask);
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

  g_test_add_func ("/gimp-showcase/finds-the-look",  test_finds_the_look);
  g_test_add_func ("/gimp-showcase/fits-the-place",  test_fits_the_place);
  g_test_add_func ("/gimp-showcase/undo-and-again",  test_undo_and_again);
  g_test_add_func ("/gimp-showcase/keeps-the-photo", test_keeps_the_photo);
  g_test_add_func ("/gimp-showcase/undo-opaque",     test_undo_opaque);
  g_test_add_func ("/gimp-showcase/pop-colors",      test_pop_colors);
  g_test_add_func ("/gimp-showcase/printed-on-paper", test_printed_on_paper);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
