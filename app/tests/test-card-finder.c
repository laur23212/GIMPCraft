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


/* test-card-finder.c — A card that lies at an angle on a table is found, and looked at from the front.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * related: app/core/gimpcardfinder.c
 * rules:   the picture is drawn here, so it is known exactly where the corners are
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | photo to template | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpcardfinder.h"
#include "core/gimpobjectfinder.h"

#include "tests.h"

#include "gimp-app-test-utils.h"


#define WIDTH   900
#define HEIGHT  700


/*  top left, top right, bottom right, bottom left. The card is 500 x 700  */
static const gdouble corners[8] = { 330.0, 110.0, 640.0, 160.0,
                                    590.0, 620.0, 240.0, 540.0 };


/*  Where the point of the picture is on the card, 0 .. 1  */
static void
get_matrix (gdouble m[9])
{
  /*  Heckbert, "Fundamentals of texture mapping": from the square to the card,
   *  then the other way around
   */
  const gdouble *c   = corners;
  gdouble        dx1 = c[2] - c[4], dx2 = c[6] - c[4];
  gdouble        dy1 = c[3] - c[5], dy2 = c[7] - c[5];
  gdouble        sx  = c[0] - c[2] + c[4] - c[6];
  gdouble        sy  = c[1] - c[3] + c[5] - c[7];
  gdouble        det = dx1 * dy2 - dx2 * dy1;
  gdouble        g   = (sx * dy2 - dx2 * sy) / det;
  gdouble        h   = (dx1 * sy - sx * dy1) / det;
  gdouble        a   = c[2] - c[0] + g * c[2];
  gdouble        b   = c[6] - c[0] + h * c[6];
  gdouble        d   = c[3] - c[1] + g * c[3];
  gdouble        e   = c[7] - c[1] + h * c[7];
  gdouble        x   = c[0], y = c[1];

  m[0] = e - y * h;      m[1] = x * h - b;      m[2] = b * y - x * e;
  m[3] = y * g - d;      m[4] = a - x * g;      m[5] = x * d - a * y;
  m[6] = d * h - e * g;  m[7] = b * g - a * h;  m[8] = a * e - b * d;
}

static GeglBuffer *
draw_picture (void)
{
  GeglBuffer *buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT),
                                        babl_format ("R'G'B'A u8"));
  guchar     *pixels = g_malloc (WIDTH * HEIGHT * 4);
  GRand      *rand   = g_rand_new_with_seed (7);
  gdouble     m[9];
  gint        x, y, k;

  get_matrix (m);

  for (y = 0; y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      {
        guchar  *pixel    = pixels + 4 * (y * WIDTH + x);
        gdouble  w        = m[6] * (x + 0.5) + m[7] * (y + 0.5) + m[8];
        gdouble  u        = (m[0] * (x + 0.5) + m[1] * (y + 0.5) + m[2]) / w;
        gdouble  v        = (m[3] * (x + 0.5) + m[4] * (y + 0.5) + m[5]) / w;
        gdouble  color[3] = { 120.0, 80.0, 50.0 };
        /*  darker to the right, as next to a window  */
        gdouble  light    = 1.0 - 0.35 * x / WIDTH;

        if (u >= 0.0 && u <= 1.0 && v >= 0.0 && v <= 1.0)
          {
            color[0] = color[1] = color[2] = 250.0;

            /*  something is printed on it  */
            if (u > 0.3 && u < 0.7 && v > 0.15 && v < 0.35)
              {
                color[0] = 200.0;
                color[1] = 40.0;
                color[2] = 60.0;
              }
          }
        else
          {
            gdouble wood = 14.0 * sin (y / 7.0 + 2.0 * sin (x / 60.0));

            for (k = 0; k < 3; k++)
              color[k] += wood;
          }

        for (k = 0; k < 3; k++)
          pixel[k] = CLAMP (color[k] * light +
                            g_rand_double_range (rand, -3.0, 3.0), 0.0, 255.0);
        pixel[3] = 255;
      }

  gegl_buffer_set (buffer, NULL, 0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_rand_free (rand);
  g_free (pixels);

  return buffer;
}

static void
get_color (GeglBuffer *buffer,
           gdouble     u,
           gdouble     v,
           guchar     *color)
{
  gegl_buffer_sample (buffer,
                      u * gegl_buffer_get_width  (buffer),
                      v * gegl_buffer_get_height (buffer),
                      NULL, color, babl_format ("R'G'B' u8"),
                      GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);
}

static void
find_and_scan (void)
{
  GeglBuffer     *picture;
  GeglBuffer     *scan;
  GArray         *cards;
  const GimpCard *card;
  guchar          left[3], right[3], print[3];
  gint            width, height;
  gint            k;

  if (! gimp_object_finder_is_available ())
    {
      g_test_skip ("The object finder is not there");
      return;
    }

  picture = draw_picture ();
  cards   = gimp_card_finder_find (picture, NULL, NULL);

  g_assert_cmpint (cards->len, >, 0);

  card = &g_array_index (cards, GimpCard, 0);
  g_assert_cmpfloat (card->score, >, 0.7);

  for (k = 0; k < 8; k++)
    g_assert_cmpfloat (fabs (card->corners[k] - corners[k]), <, 4.0);

  /*  nothing else looks like one  */
  for (k = 1; k < cards->len; k++)
    g_assert_cmpfloat (g_array_index (cards, GimpCard, k).score, <, 0.7);

  gimp_card_get_size (card, WIDTH, HEIGHT, &width, &height);
  g_assert_cmpint (width, <, height);

  scan = gimp_card_scan (picture, card, cards, width, height, TRUE);
  g_assert_cmpint (gegl_buffer_get_width  (scan), ==, width);
  g_assert_cmpint (gegl_buffer_get_height (scan), ==, height);

  /*  the paper has the same color everywhere, and the print is where it was  */
  get_color (scan, 0.05, 0.5,  left);
  get_color (scan, 0.95, 0.5,  right);
  get_color (scan, 0.5,  0.25, print);

  for (k = 0; k < 3; k++)
    g_assert_cmpint (ABS (left[k] - right[k]), <, 12);

  g_assert_cmpint (left[1],  >, 215);
  g_assert_cmpint (print[1], <, 110);
  g_assert_cmpint (print[0], >, 130);

  get_color (scan, 0.5, 0.12, print);
  g_assert_cmpint (print[1], >, 215);
  get_color (scan, 0.5, 0.38, print);
  g_assert_cmpint (print[1], >, 215);

  g_object_unref (scan);
  g_array_unref (cards);
  g_object_unref (picture);
}

/*  The corners go around in the same direction, from one that was turned  */
static void
size_when_turned (void)
{
  GimpCard card = { { 100.0, 100.0, 300.0, 100.0, 300.0, 400.0, 100.0, 400.0 } };
  GimpCard side = { { 100.0, 400.0, 100.0, 100.0, 300.0, 100.0, 300.0, 400.0 } };
  gint     w1, h1, w2, h2;

  gimp_card_get_size (&card, WIDTH, HEIGHT, &w1, &h1);
  gimp_card_get_size (&side, WIDTH, HEIGHT, &w2, &h2);

  g_assert_cmpint (w1, ==, h2);
  g_assert_cmpint (h1, ==, w2);
  g_assert_cmpfloat_with_epsilon ((gdouble) h1 / w1, 1.5, 0.02);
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

  g_test_add_func ("/gimp-card-finder/size-when-turned", size_when_turned);
  g_test_add_func ("/gimp-card-finder/find-and-scan",    find_and_scan);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
