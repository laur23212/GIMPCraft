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

/* test-turn.c — Tests how the crop tool turns a picture.
 *
 * related: app/core/gimpturn.c, app/core/gimpimage-transform.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | crop | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpmath/gimpmath.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimpimage-new.h"
#include "core/gimpimage-transform.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimpturn.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  300
#define HEIGHT 200
#define ANGLE  5.0


static Gimp *gimp = NULL;


/*  Sea below, sky above, and the horizon falls to the right by ANGLE  */
static gdouble
get_horizon (gdouble x)
{
  return HEIGHT / 2.0 + (x - WIDTH / 2.0) * tan (gimp_deg_to_rad (ANGLE));
}

static GimpImage *
new_photo (gboolean alpha)
{
  GimpImage  *image;
  GimpLayer  *layer;
  const Babl *format = babl_format (alpha ? "RGBA float" : "RGB float");
  gint        n      = alpha ? 4 : 3;
  gfloat     *pixels = g_new (gfloat, WIDTH * HEIGHT * n);
  gint        x, y;

  image = gimp_image_new (gimp, WIDTH, HEIGHT, GIMP_RGB,
                          GIMP_PRECISION_FLOAT_NON_LINEAR);

  layer = gimp_layer_new (image, WIDTH, HEIGHT, format, "photo",
                          GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);

  for (y = 0; y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      {
        gfloat *p = pixels + (y * WIDTH + x) * n;

        p[0] = p[1] = 0.2f;
        p[2] = y + 0.5 < get_horizon (x + 0.5) ? 1.0f : 0.0f;

        if (alpha)
          p[3] = 1.0f;
      }

  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   NULL, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  gimp_image_add_layer (image, layer, NULL, 0, FALSE);

  return image;
}

static void
get_pixel (GimpImage *image,
           gint       x,
           gint       y,
           gfloat    *pixel)
{
  GimpItem *layer = gimp_image_get_layer_iter (image)->data;

  gegl_buffer_sample (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                      x - gimp_item_get_offset_x (layer),
                      y - gimp_item_get_offset_y (layer), NULL,
                      pixel, babl_format ("R'G'B'A float"),
                      GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);
}

/*  The biggest frame in the middle that has the shape of the picture  */
static void
get_frame (gdouble       angle,
           GimpTurnFrame frame)
{
  const GimpTurnFrame middle = { WIDTH / 2.0, HEIGHT / 2.0,
                                 WIDTH / 2.0, HEIGHT / 2.0 };
  const GimpTurnFrame full   = { 0.0, 0.0, WIDTH, HEIGHT };
  gdouble             t      = gimp_turn_get_limit (WIDTH, HEIGHT, angle,
                                                    middle, full);
  gint                i;

  for (i = 0; i < 4; i++)
    frame[i] = rint (middle[i] + t * (full[i] - middle[i]));
}

static void
level_line (void)
{
  gdouble slope = tan (gimp_deg_to_rad (3.0));

  /*  the horizon, drawn in both directions  */
  g_assert_cmpfloat_with_epsilon (gimp_turn_to_level_line (0, 0, 100,
                                                           100 * slope),
                                  -3.0, 1e-6);
  g_assert_cmpfloat_with_epsilon (gimp_turn_to_level_line (100, 100 * slope,
                                                           0, 0),
                                  -3.0, 1e-6);

  /*  a wall, up and down  */
  g_assert_cmpfloat_with_epsilon (gimp_turn_to_level_line (0, 0, 100 * slope,
                                                           100),
                                  3.0, 1e-6);
  g_assert_cmpfloat_with_epsilon (gimp_turn_to_level_line (100 * slope, 100,
                                                           0, 0),
                                  3.0, 1e-6);

  /*  a click, not a line  */
  g_assert_cmpfloat (gimp_turn_to_level_line (5, 5, 5, 5), ==, 0.0);
}

static void
turned_line_is_level (void)
{
  GimpMatrix3 matrix;
  gdouble     x1, y1, x2, y2;

  gimp_turn_get_matrix (WIDTH, HEIGHT,
                        gimp_turn_to_level_line (10, 40, 250, 80), &matrix);
  gimp_matrix3_transform_point (&matrix, 10,  40, &x1, &y1);
  gimp_matrix3_transform_point (&matrix, 250, 80, &x2, &y2);

  g_assert_cmpfloat_with_epsilon (y1, y2, 1e-6);
  g_assert_cmpfloat (x1, <, x2);
}

static void
limit (void)
{
  const GimpTurnFrame full = { 0.0, 0.0, WIDTH, HEIGHT };
  gdouble             angle;

  g_assert_true (gimp_turn_frame_fits (WIDTH, HEIGHT, 0.0, full, 0.0));

  for (angle = -45.0; angle <= 45.0; angle += 7.5)
    {
      GimpTurnFrame frame;
      GimpTurnFrame bigger;

      if (angle == 0.0)
        continue;

      g_assert_false (gimp_turn_frame_fits (WIDTH, HEIGHT, angle, full, 0.0));

      get_frame (angle, frame);
      /*  rounding moves a corner by less than the safety margin  */
      g_assert_true (gimp_turn_frame_fits (WIDTH, HEIGHT, angle,
                                           frame, 0.0));

      /*  there is no room left  */
      bigger[0] = frame[0] - 3.0;
      bigger[1] = frame[1] - 2.0;
      bigger[2] = frame[2] + 3.0;
      bigger[3] = frame[3] + 2.0;
      g_assert_false (gimp_turn_frame_fits (WIDTH, HEIGHT, angle, bigger,
                                            GIMP_TURN_MARGIN));
    }
}

static void
assert_box (const GimpVector2 *corners,
            gdouble            width,
            gdouble            height,
            gdouble            angle)
{
  GimpTurnBox box;

  gimp_turn_get_box (corners, &box);

  g_assert_cmpfloat_with_epsilon (box.width,  width,  1e-6);
  g_assert_cmpfloat_with_epsilon (box.height, height, 1e-6);
  g_assert_cmpfloat_with_epsilon (box.angle,  angle,  1e-6);
}

static void
box (void)
{
  GimpVector2 corners[4] = { { 10, 20 }, { 50, 20 }, { 10, 40 }, { 50, 40 } };
  GimpVector2 slanted[4] = { {  0,  0 }, { 40,  0 }, { 10, 20 }, { 50, 20 } };
  GimpTurnBox flat       = { 40.0, 0.0, 0.0 };
  GimpTurnBox wanted     = { 80.0, 10.0, 30.0 };

  assert_box (corners, 40.0, 20.0, 0.0);

  /*  all at once, and the center stays  */
  g_assert_true (gimp_turn_set_box (corners, &wanted));
  assert_box (corners, 80.0, 10.0, 30.0);
  g_assert_cmpfloat_with_epsilon ((corners[0].x + corners[3].x) / 2.0,
                                  30.0, 1e-6);
  g_assert_cmpfloat_with_epsilon ((corners[0].y + corners[3].y) / 2.0,
                                  30.0, 1e-6);

  /*  mirrored, the angle does not jump  */
  wanted.width = -80.0;
  g_assert_true (gimp_turn_set_box (corners, &wanted));
  assert_box (corners, -80.0, 10.0, 30.0);
  wanted.width  = 80.0;
  wanted.height = -10.0;
  g_assert_true (gimp_turn_set_box (corners, &wanted));
  assert_box (corners, 80.0, -10.0, 30.0);

  /*  one number does not change the others, even if the box is slanted  */
  assert_box (slanted, 40.0, 20.0, 0.0);
  wanted = (GimpTurnBox) { 60.0, 20.0, 0.0 };
  g_assert_true (gimp_turn_set_box (slanted, &wanted));
  assert_box (slanted, 60.0, 20.0, 0.0);
  g_assert_cmpfloat (slanted[2].x - slanted[0].x, >, 1.0);

  g_assert_false (gimp_turn_set_box (slanted, &flat));
  assert_box (slanted, 60.0, 20.0, 0.0);
}

static void
crop_turned (gconstpointer data)
{
  gboolean       delete_pixels = GPOINTER_TO_INT (data);
  GimpImage     *image         = new_photo (FALSE);
  GimpContext   *context       = gimp_get_user_context (gimp);
  GimpLayer     *layer         = gimp_image_get_layer_iter (image)->data;
  GimpTurnFrame  frame;
  gint           width, height;
  gint           x, y;
  gint           horizon = -1;

  get_frame (-ANGLE, frame);
  width  = frame[2] - frame[0];
  height = frame[3] - frame[1];

  gimp_image_crop_turned (image, context, -ANGLE,
                          frame[0], frame[1], width, height,
                          GIMP_INTERPOLATION_CUBIC, delete_pixels, NULL);

  g_assert_cmpint (gimp_image_get_width  (image), ==, width);
  g_assert_cmpint (gimp_image_get_height (image), ==, height);

  /*  no empty corner, and nothing half empty at the edges  */
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x += (y == 0 || y == height - 1) ? 1 : width - 1)
      {
        gfloat pixel[4];

        get_pixel (image, x, y, pixel);
        g_assert_cmpfloat (pixel[3], >, 0.999f);
      }

  /*  the horizon is at the same height on both sides  */
  for (x = 2; x < width; x += (width - 5))
    {
      for (y = 0; y < height; y++)
        {
          gfloat pixel[4];

          get_pixel (image, x, y, pixel);

          if (pixel[2] < 0.5f)
            break;
        }

      if (horizon < 0)
        horizon = y;

      g_assert_cmpint (ABS (y - horizon), <=, 1);
    }

  /*  the layer has no transparency if nothing is hidden around it  */
  g_assert_cmpint (gimp_drawable_has_alpha (GIMP_DRAWABLE (layer)), ==,
                   ! delete_pixels);

  if (! delete_pixels)
    g_assert_cmpint (gimp_item_get_width (GIMP_ITEM (layer)), >, WIDTH);

  /*  one step back, and everything is as before  */
  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (gimp_image_get_width  (image), ==, WIDTH);
  g_assert_cmpint (gimp_image_get_height (image), ==, HEIGHT);
  g_assert_false (gimp_drawable_has_alpha (GIMP_DRAWABLE (layer)));

  g_object_unref (image);
}

/*  A frame that leaves the picture gets empty corners, not black ones  */
static void
crop_outside (void)
{
  GimpImage *image = new_photo (FALSE);
  gfloat     pixel[4];

  gimp_image_crop_turned (image, gimp_get_user_context (gimp), 20.0,
                          0, 0, WIDTH, HEIGHT,
                          GIMP_INTERPOLATION_CUBIC, TRUE, NULL);

  g_assert_cmpint (gimp_image_get_width (image), ==, WIDTH);

  get_pixel (image, 0, 0, pixel);
  g_assert_cmpfloat (pixel[3], ==, 0.0f);

  get_pixel (image, WIDTH / 2, HEIGHT / 2, pixel);
  g_assert_cmpfloat (pixel[3], >, 0.999f);

  g_object_unref (image);
}

int
main (int    argc,
      char **argv)
{
  gint result;

  gimp_test_bail_if_no_display ();
  gtk_test_init (&argc, &argv, NULL);

  gimp_test_utils_setup_menus_path ();
  gimp = gimp_init_for_testing ();

  g_test_add_func ("/turn/level_line",           level_line);
  g_test_add_func ("/turn/turned_line_is_level", turned_line_is_level);
  g_test_add_func ("/turn/limit",                limit);
  g_test_add_func ("/turn/box",                  box);
  g_test_add_data_func ("/turn/crop_turned/delete",
                        GINT_TO_POINTER (TRUE), crop_turned);
  g_test_add_data_func ("/turn/crop_turned/keep",
                        GINT_TO_POINTER (FALSE), crop_turned);
  g_test_add_func ("/turn/crop_outside",         crop_outside);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
