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

/* test-object-finder.c — Tests of finding objects.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * rules:   passes without ONNX Runtime or its models, there is nothing to test
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | object-selection | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpobjectfinder.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  600
#define HEIGHT 400
#define X      330
#define Y      210
#define RADIUS 90


/*  A disc of two colors. One half is about as dark as the background, so that
 *  the colors alone do not tell that it is part of the disc.
 */
static GeglBuffer *
new_disc (gint off_x,
          gint off_y)
{
  GeglBuffer *buffer = gegl_buffer_new (GEGL_RECTANGLE (off_x, off_y,
                                                        WIDTH, HEIGHT),
                                        babl_format ("R'G'B'A u8"));
  guchar     *pixels = g_new (guchar, WIDTH * HEIGHT * 4);

  for (gint y = 0; y < HEIGHT; y++)
    for (gint x = 0; x < WIDTH; x++)
      {
        guchar   *p      = pixels + 4 * (y * WIDTH + x);
        gboolean  inside = hypot (x - X, y - Y) < RADIUS;

        p[0] = inside ? (y < Y ? 220 : 60) : 90;
        p[1] = inside ? (y < Y ? 60  : 70) : 140;
        p[2] = inside ? (y < Y ? 50  : 200) : 90;
        p[3] = 255;
      }

  gegl_buffer_set (buffer, NULL, 0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  return buffer;
}

static void
assert_disc (GeglBuffer *mask)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (mask);
  gfloat              *pixels = g_new (gfloat, WIDTH * HEIGHT);
  gdouble              both   = 0.0;
  gdouble              any    = 0.0;

  g_assert_cmpint (extent->width,  ==, WIDTH);
  g_assert_cmpint (extent->height, ==, HEIGHT);

  gegl_buffer_get (mask, extent, 1.0, babl_format ("Y float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (gint y = 0; y < HEIGHT; y++)
    for (gint x = 0; x < WIDTH; x++)
      {
        gdouble expected = hypot (x - X, y - Y) < RADIUS;

        both += MIN (expected, pixels[y * WIDTH + x]);
        any  += MAX (expected, pixels[y * WIDTH + x]);
      }

  g_free (pixels);

  g_assert_cmpfloat (both / any, >, 0.97);
}

static void
rectangle (void)
{
  /*  the coordinates of layers may start anywhere  */
  for (gint offset = 0; offset <= 50; offset += 50)
    {
      GeglBuffer    *colors = new_disc (offset, - offset);
      GeglRectangle  bounds = { offset + X - RADIUS - 8, Y - RADIUS - 8 - offset,
                                2 * RADIUS + 16, 2 * RADIUS + 16 };
      GeglBuffer    *mask;

      mask = gimp_object_finder_find (colors, NULL, &bounds, NULL, 0, TRUE, TRUE);
      g_object_unref (colors);

      if (! mask)
        {
          g_test_skip ("There is no neural network");
          return;
        }

      assert_disc (mask);
      g_object_unref (mask);
    }
}

static void
outside (void)
{
  GeglBuffer    *colors   = new_disc (0, 0);
  const gdouble  points[] = { -50.0, -50.0, -60.0, 1000.0 };

  g_assert_null (gimp_object_finder_find (colors, NULL, NULL, points, 2,
                                          TRUE, TRUE));

  g_object_unref (colors);
}

/*  Selects what is at x, y as Object Selection does with a click. Returns how much
 *  the mask is like a disc there, or -1.0 if there is no neural network.
 */
static gdouble
click_on_disc (GeglBuffer *colors,
               gint        x,
               gint        y,
               gint        radius)
{
  const GeglRectangle *extent  = gegl_buffer_get_extent (colors);
  const gdouble        point[] = { x, y };
  GeglBuffer          *reduced;
  GeglBuffer          *mask;
  gfloat              *pixels;
  gdouble              both    = 0.0;
  gdouble              any     = 0.0;

  if (! gimp_object_finder_is_available ())
    return -1.0;

  reduced = gimp_object_finder_reduce (colors);
  mask    = gimp_object_finder_find (colors, reduced, NULL, point, 1,
                                     TRUE, FALSE);
  g_object_unref (reduced);

  g_assert_nonnull (mask);

  pixels = g_new (gfloat, (gsize) extent->width * extent->height);
  gegl_buffer_get (mask, extent, 1.0, babl_format ("Y float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (gint row = 0; row < extent->height; row++)
    for (gint col = 0; col < extent->width; col++)
      {
        gdouble expected = hypot (col - x, row - y) < radius;
        gfloat  found    = pixels[(gsize) row * extent->width + col];

        both += MIN (expected, found);
        any  += MAX (expected, found);
      }

  g_free (pixels);
  g_object_unref (mask);

  return both / any;
}

/*  Squares of one color are not the objects of a photo  */
static void
pixelated (void)
{
  const gint  size   = 8;
  GeglBuffer *colors = new_disc (0, 0);
  guchar     *pixels = g_new (guchar, WIDTH * HEIGHT * 4);
  gdouble     result;

  gegl_buffer_get (colors, NULL, 1.0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (gint y = 0; y < HEIGHT; y++)
    for (gint x = 0; x < WIDTH; x++)
      memcpy (pixels + 4 * (y * WIDTH + x),
              pixels + 4 * (y / size * size * WIDTH + x / size * size), 4);

  gegl_buffer_set (colors, NULL, 0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  result = click_on_disc (colors, X, Y, RADIUS);
  g_object_unref (colors);

  if (result < 0.0)
    g_test_skip ("There is no neural network");
  else
    g_assert_cmpfloat (result, >, 0.85);
}

/*  A thing of 40 pixels in a photo of 12 megapixels has 10 of them when the
 *  whole photo is shrunk for the network.
 */
static void
small_detail (void)
{
  const gint  width  = 4000;
  const gint  height = 3000;
  const gint  radius = 20;
  GeglBuffer *colors = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                                        babl_format ("R'G'B'A u8"));
  guchar     *pixels = g_new (guchar, (gsize) width * height * 4);
  gdouble     result;

  for (gint y = 0; y < height; y++)
    for (gint x = 0; x < width; x++)
      {
        guchar   *p      = pixels + 4 * ((gsize) y * width + x);
        gboolean  inside = hypot (x - 2900, y - 1100) < radius;

        /*  soft waves, so that there is something else to see  */
        p[0] = inside ? 200 : 110 + 25 * sin (x / 210.0);
        p[1] = inside ? 60  : 130 + 25 * sin (y / 170.0);
        p[2] = inside ? 50  : 100;
        p[3] = 255;
      }

  gegl_buffer_set (colors, NULL, 0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  result = click_on_disc (colors, 2900, 1100, radius);
  g_object_unref (colors);

  if (result < 0.0)
    g_test_skip ("There is no neural network");
  else
    g_assert_cmpfloat (result, >, 0.9);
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

  g_test_add_func ("/gimp-object-finder/rectangle", rectangle);
  g_test_add_func ("/gimp-object-finder/outside",   outside);
  g_test_add_func ("/gimp-object-finder/pixelated", pixelated);
  g_test_add_func ("/gimp-object-finder/small-detail", small_detail);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
