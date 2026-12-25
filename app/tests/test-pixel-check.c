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

/* test-pixel-check.c — Nothing may be one pixel off.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * related: app/core/gimpimage-pixel-check.c, app/core/gimpdrawable-transform.c,
 *          app/core/gimpimage-photo-jobs.c, app/core/gimpimage-frames.c
 * rules:   none
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pixel accuracy | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimp-transform-utils.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-auto-edit.h"
#include "core/gimpimage-frames.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-pixel-check.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


static Gimp *gimp = NULL;


static GimpContext *
get_context (void)
{
  return gimp_get_user_context (gimp);
}

static GimpLayer *
add_box (GimpImage   *image,
         const gchar *name,
         gint         x,
         gint         y,
         gint         width,
         gint         height,
         const gchar *color)
{
  GeglColor *gegl_color = gegl_color_new (color);
  GimpLayer *layer      = gimp_layer_new (image, width, height,
                                          babl_format ("R'G'B'A u8"), name,
                                          GIMP_OPACITY_OPAQUE,
                                          GIMP_LAYER_MODE_NORMAL);

  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL,
                         gegl_color);
  gimp_item_set_offset (GIMP_ITEM (layer), x, y);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  g_object_unref (gegl_color);

  return layer;
}

static GimpImage *
new_image (gint width,
           gint height)
{
  GimpImage *image = gimp_image_new (gimp, width, height, GIMP_RGB,
                                     GIMP_PRECISION_U8_NON_LINEAR);

  add_box (image, "Photo", 0, 0, width, height, "rgb(0.2,0.4,0.6)");

  return image;
}

/*  Every pixel of the image has to be there, completely  */
static void
assert_opaque (GimpImage *image)
{
  gint    width  = gimp_image_get_width  (image);
  gint    height = gimp_image_get_height (image);
  guchar *alpha  = g_new (guchar, (gsize) width * height);
  gint    i;

  gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (image)));
  gegl_buffer_get (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (image))),
                   GEGL_RECTANGLE (0, 0, width, height), 1.0,
                   babl_format ("A u8"), alpha,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < width * height; i++)
    if (alpha[i] != 255)
      g_error ("%d x %d: pixel %d, %d has the alpha %d", width, height,
               i % width, i / width, alpha[i]);

  g_free (alpha);
}

static guchar
get_alpha (GimpLayer *layer,
           gint       x,
           gint       y)
{
  guchar alpha;

  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (x, y, 1, 1), 1.0, babl_format ("A u8"),
                   &alpha, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  return alpha;
}

static void
assert_sharp (GimpLayer *layer)
{
  gint width  = gimp_item_get_width  (GIMP_ITEM (layer));
  gint height = gimp_item_get_height (GIMP_ITEM (layer));

  g_assert_cmpint (get_alpha (layer, 0, height / 2), ==, 255);
  g_assert_cmpint (get_alpha (layer, width - 1, height / 2), ==, 255);
  g_assert_cmpint (get_alpha (layer, width / 2, 0), ==, 255);
  g_assert_cmpint (get_alpha (layer, width / 2, height - 1), ==, 255);
}

/*  All sizes, even and odd ones: what the image becomes has no empty line  */
static void
no_empty_lines (void)
{
  static const gint sizes[][2] =
  {
    { 300, 200 }, { 301, 200 }, { 300, 201 }, { 301, 201 }, { 199, 333 },
    { 97, 101 },  { 128, 127 }
  };
  static const gint shapes[][2] = { { 1, 1 }, { 4, 5 }, { 9, 16 }, { 16, 9 } };
  gint i, j;

  for (i = 0; i < G_N_ELEMENTS (sizes); i++)
    {
      for (j = 0; j < G_N_ELEMENTS (shapes); j++)
        {
          GimpImage *image = new_image (sizes[i][0], sizes[i][1]);

          gimp_image_fit_shape (image, get_context (), shapes[j][0], shapes[j][1]);
          assert_opaque (image);
          gimp_image_add_border (image, get_context (), j % 2);
          assert_opaque (image);
          gimp_image_fit_shape (image, get_context (), shapes[3 - j][0],
                                shapes[3 - j][1]);
          assert_opaque (image);
          g_object_unref (image);
        }

      for (j = 1; j < 12; j++)
        {
          GimpImage *image = new_image (sizes[i][0], sizes[i][1]);

          gimp_image_straighten (image, get_context (), j * 1.3 - 8.0);
          assert_opaque (image);
          g_object_unref (image);
        }
    }
}

/*  A picture fills its frame, for every size of both  */
static void
frames (void)
{
  gint i;

  for (i = 0; i < 40; i++)
    {
      GimpImage     *image = new_image (300, 260);
      GeglRectangle  rect  = { 20 + i % 7, 15 + i % 5, 150 + i % 11, 120 + i % 13 };
      GimpLayer     *frame;
      GimpLayer     *picture;
      GList         *layers;
      GimpLayer     *photo = gimp_image_get_layer_iter (image)->data;
      guchar        *alpha;
      gint           x;

      frame   = gimp_image_add_frame (image, &rect, FALSE, NULL);
      picture = gimp_layer_new (image, 61 + 3 * i, 47 + 5 * (i % 9),
                                babl_format ("R'G'B'A u8"), "Picture",
                                GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);
      gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (picture)),
                             NULL, gegl_color_new ("red"));
      layers  = g_list_prepend (NULL, picture);
      gimp_frame_set_contents (frame, layers);
      g_list_free (layers);

      gimp_item_set_visible (GIMP_ITEM (photo), FALSE, FALSE);
      gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (image)));

      alpha = g_new (guchar, rect.width * rect.height);
      gegl_buffer_get (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (image))),
                       &rect, 1.0, babl_format ("A u8"), alpha,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      for (x = 0; x < rect.width * rect.height; x++)
        if (alpha[x] != 255)
          g_error ("frame %d x %d, picture %d: pixel %d, %d has the alpha %d",
                   rect.width, rect.height, i, x % rect.width, x / rect.width,
                   alpha[x]);
      g_free (alpha);

      g_object_unref (image);
    }
}

/*  Scaled and turned layers end on whole pixels  */
static void
transform_on_pixels (void)
{
  gint i;

  for (i = 1; i < 25; i++)
    {
      GimpImage   *image  = new_image (400, 400);
      GimpLayer   *a      = add_box (image, "A", 20, 30, 61, 40, "red");
      GimpLayer   *b      = add_box (image, "B", 81, 30, 50, 40, "blue");
      GimpMatrix3  matrix;
      gint         ax, ay, bx, by;

      gimp_matrix3_identity (&matrix);
      gimp_matrix3_scale (&matrix, 1.0 + i * 0.0731, 1.0 + i * 0.0517);
      gimp_matrix3_translate (&matrix, i * 0.317, - i * 0.211);

      gimp_item_transform (GIMP_ITEM (a), get_context (), &matrix,
                           GIMP_TRANSFORM_FORWARD, GIMP_INTERPOLATION_CUBIC,
                           GIMP_TRANSFORM_RESIZE_ADJUST, NULL);
      gimp_item_transform (GIMP_ITEM (b), get_context (), &matrix,
                           GIMP_TRANSFORM_FORWARD, GIMP_INTERPOLATION_CUBIC,
                           GIMP_TRANSFORM_RESIZE_ADJUST, NULL);

      assert_sharp (a);
      assert_sharp (b);

      /*  they touched each other, and still do  */
      gimp_item_get_offset (GIMP_ITEM (a), &ax, &ay);
      gimp_item_get_offset (GIMP_ITEM (b), &bx, &by);
      g_assert_cmpint (ax + gimp_item_get_width (GIMP_ITEM (a)), ==, bx);
      g_assert_cmpint (ay, ==, by);

      /*  around the middle, which is half a pixel for one of the sizes  */
      gimp_matrix3_identity (&matrix);
      gimp_transform_matrix_rotate_center (&matrix, 50.5, 50.0, G_PI / 2.0);
      bx = gimp_item_get_width  (GIMP_ITEM (b));
      by = gimp_item_get_height (GIMP_ITEM (b));
      gimp_item_transform (GIMP_ITEM (b), get_context (), &matrix,
                           GIMP_TRANSFORM_FORWARD, GIMP_INTERPOLATION_CUBIC,
                           GIMP_TRANSFORM_RESIZE_ADJUST, NULL);
      g_assert_cmpint (gimp_item_get_width  (GIMP_ITEM (b)), ==, by);
      g_assert_cmpint (gimp_item_get_height (GIMP_ITEM (b)), ==, bx);
      assert_sharp (b);

      g_object_unref (image);
    }
}

static const GimpPixelProblem *
find_problem (GPtrArray            *problems,
              GimpPixelProblemType  type)
{
  gint i;

  for (i = 0; i < problems->len; i++)
    {
      const GimpPixelProblem *problem = g_ptr_array_index (problems, i);

      if (problem->type == type)
        return problem;
    }

  return NULL;
}

/*  There is one problem of this type, and it is gone after it was fixed  */
static void
assert_fixed (GimpImage            *image,
              GimpPixelProblemType  type)
{
  GPtrArray              *problems = gimp_image_check_pixels (image);
  const GimpPixelProblem *problem  = find_problem (problems, type);

  g_assert_nonnull (problem);
  g_test_message ("%s", problem->text);

  gimp_image_fix_pixel_problem (image, get_context (), problem);
  g_ptr_array_unref (problems);

  problems = gimp_image_check_pixels (image);
  if (problems->len)
    g_error ("still there: %s",
             ((GimpPixelProblem *) g_ptr_array_index (problems, 0))->text);
  g_ptr_array_unref (problems);

  assert_opaque (image);
}

static void
problems (void)
{
  GimpImage *image;
  GimpLayer *layer;
  GPtrArray *found;
  GeglColor *color;
  gint       side;

  /*  an image that is right  */
  image = new_image (400, 300);
  add_box (image, "Button",  150, 100, 100, 40, "red");
  add_box (image, "Another", 150, 200, 60, 40, "green");
  found = gimp_image_check_pixels (image);
  g_assert_cmpint (found->len, ==, 0);
  g_ptr_array_unref (found);
  g_object_unref (image);

  /*  the photo is moved by one pixel  */
  image = new_image (400, 300);
  gimp_item_translate (gimp_image_get_layer_iter (image)->data, 1, -1, FALSE);
  assert_fixed (image, GIMP_PIXEL_PROBLEM_SHIFTED);
  g_object_unref (image);

  /*  a layer ends too early, on each side  */
  for (side = 0; side < 4; side++)
    {
      const GeglRectangle rects[] = { { 2, 0, 398, 300 }, { 0, 0, 397, 300 },
                                      { 0, 1, 400, 299 }, { 0, 0, 400, 298 } };

      image = gimp_image_new (gimp, 400, 300, GIMP_RGB,
                              GIMP_PRECISION_U8_NON_LINEAR);
      add_box (image, "Paper", rects[side].x, rects[side].y,
               rects[side].width, rects[side].height, "yellow");
      assert_fixed (image, GIMP_PIXEL_PROBLEM_SHORT);
      g_object_unref (image);
    }

  /*  a white line that was left over  */
  for (side = 0; side < 4; side++)
    {
      const GeglRectangle rects[] = { { 0, 0, 1, 300 },   { 398, 0, 2, 300 },
                                      { 0, 0, 400, 3 },   { 0, 299, 400, 1 } };

      image = new_image (400, 300);
      layer = gimp_image_get_layer_iter (image)->data;
      color = gegl_color_new ("white");
      gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                             &rects[side], color);
      g_object_unref (color);
      assert_fixed (image, GIMP_PIXEL_PROBLEM_LINE);
      g_object_unref (image);
    }

  /*  an edge between two pixels  */
  image = new_image (400, 300);
  layer = add_box (image, "Box", 150, 80, 100, 60, "red");
  color = gegl_color_new ("rgba(1,0,0,0.6)");
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         GEGL_RECTANGLE (0, 0, 1, 60), color);
  g_object_unref (color);
  assert_fixed (image, GIMP_PIXEL_PROBLEM_SOFT_EDGE);
  g_assert_cmpint (get_alpha (layer, 0, 30), ==, 255);
  g_object_unref (image);

  /*  a gap  */
  image = new_image (400, 300);
  add_box (image, "Left",  50,  60, 100, 80, "red");
  add_box (image, "Right", 151, 60, 120, 80, "blue");
  assert_fixed (image, GIMP_PIXEL_PROBLEM_SLIT);
  g_object_unref (image);

  /*  not in the middle, and not under each other  */
  image = new_image (400, 300);
  add_box (image, "Title", 152, 60, 100, 40, "red");
  assert_fixed (image, GIMP_PIXEL_PROBLEM_NOT_ALIGNED);
  g_object_unref (image);

  image = new_image (400, 300);
  add_box (image, "First",  50, 60,  140, 40, "red");
  add_box (image, "Second", 51, 180, 90,  40, "red");
  assert_fixed (image, GIMP_PIXEL_PROBLEM_NOT_ALIGNED);
  g_object_unref (image);

  /*  a dot nobody saw  */
  image = new_image (400, 300);
  layer = add_box (image, "Drawing", 100, 50, 200, 200, "red");
  gegl_buffer_clear (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                     GEGL_RECTANGLE (0, 0, 60, 200));
  gegl_buffer_clear (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                     GEGL_RECTANGLE (160, 0, 40, 200));
  color = gegl_color_new ("rgba(1,0,0,0.05)");
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         GEGL_RECTANGLE (10, 20, 2, 2), color);
  g_object_unref (color);
  gimp_item_translate (GIMP_ITEM (layer), -10, 0, FALSE);
  found = gimp_image_check_pixels (image);
  g_assert_nonnull (find_problem (found, GIMP_PIXEL_PROBLEM_STRAY));
  gimp_image_fix_pixel_problem (image, get_context (),
                                find_problem (found, GIMP_PIXEL_PROBLEM_STRAY));
  g_ptr_array_unref (found);
  g_assert_cmpint (get_alpha (layer, 10, 20), ==, 0);
  g_assert_cmpint (get_alpha (layer, 100, 100), ==, 255);
  g_object_unref (image);
}

/*  What looks similar, but is meant  */
static void
no_false_alarms (void)
{
  GimpImage *image;
  GimpLayer *layer;
  GPtrArray *found;
  GeglColor *color;
  guchar    *pixels;
  gint       x, y, c;

  /*  a thin frame around everything  */
  image = new_image (400, 300);
  layer = gimp_image_get_layer_iter (image)->data;
  color = gegl_color_new ("black");
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL, color);
  g_object_unref (color);
  color = gegl_color_new ("white");
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         GEGL_RECTANGLE (2, 2, 396, 296), color);
  g_object_unref (color);
  found = gimp_image_check_pixels (image);
  g_assert_cmpint (found->len, ==, 0);
  g_ptr_array_unref (found);
  g_object_unref (image);

  /*  a photo with a lot of detail, and a soft shadow  */
  image  = new_image (300, 200);
  layer  = gimp_image_get_layer_iter (image)->data;
  pixels = g_new (guchar, 300 * 200 * 4);
  for (y = 0; y < 200; y++)
    for (x = 0; x < 300; x++)
      for (c = 0; c < 4; c++)
        pixels[4 * (y * 300 + x) + c] =
          c == 3 ? 255 : 128 + 60 * sin (x * 0.7 + c) + 60 * sin (y * 0.9 + x * 0.2);
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL, 0,
                   babl_format ("R'G'B'A u8"), pixels, GEGL_AUTO_ROWSTRIDE);

  layer = add_box (image, "Shadow", 60, 50, 90, 70, "black");
  for (y = 0; y < 70; y++)
    for (x = 0; x < 90; x++)
      {
        gdouble far = hypot (x - 44.5, y - 34.5) / 34.0;

        for (c = 0; c < 3; c++)
          pixels[4 * (y * 90 + x) + c] = 0;
        pixels[4 * (y * 90 + x) + 3] = 200 * CLAMP (1.0 - far, 0.0, 1.0);
      }
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL, 0,
                   babl_format ("R'G'B'A u8"), pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  found = gimp_image_check_pixels (image);
  if (found->len)
    g_error ("%s", ((GimpPixelProblem *) g_ptr_array_index (found, 0))->text);
  g_ptr_array_unref (found);
  g_object_unref (image);
}

static void
fix_all (void)
{
  GimpImage *image = gimp_image_new (gimp, 400, 300, GIMP_RGB,
                                     GIMP_PRECISION_U8_NON_LINEAR);
  GPtrArray *found;

  add_box (image, "Paper", 0,   0,   399, 298, "yellow");
  add_box (image, "Left",  60,  60,  90,  80,  "red");
  add_box (image, "Right", 152, 60,  90,  80,  "blue");
  add_box (image, "Title", 101, 200, 200, 40,  "green");

  g_assert_cmpint (gimp_image_fix_all_pixels (image, get_context ()), >=, 4);
  found = gimp_image_check_pixels (image);
  g_assert_cmpint (found->len, ==, 0);
  g_ptr_array_unref (found);
  assert_opaque (image);

  /*  one step  */
  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (gimp_item_get_width (g_list_last (gimp_image_get_layer_iter (image))->data),
                   ==, 399);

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

  g_test_add_func ("/pixel-check/no-empty-lines", no_empty_lines);
  g_test_add_func ("/pixel-check/frames", frames);
  g_test_add_func ("/pixel-check/transform-on-pixels", transform_on_pixels);
  g_test_add_func ("/pixel-check/problems", problems);
  g_test_add_func ("/pixel-check/no-false-alarms", no_false_alarms);
  g_test_add_func ("/pixel-check/fix-all", fix_all);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
