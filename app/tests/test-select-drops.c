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

/* test-select-drops.c — Tests the brush that selects while the pointer moves.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * related: app/core/gimpselectdrops.c
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | live selection brushes | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpmath/gimpmath.h"

#include "dialogs/dialogs-types.h"

#include "core/gimp.h"
#include "core/gimpselectdrops.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH   1600
#define HEIGHT  1200
#define X       800     /*  a red disc on a green wall, both with some noise  */
#define Y       600
#define RADIUS  300


static GeglBuffer *
new_photo (void)
{
  GeglBuffer *buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT),
                                        babl_format ("R'G'B' u8"));
  guchar     *pixels = g_new (guchar, WIDTH * HEIGHT * 3);
  GRand      *rand   = g_rand_new_with_seed (7);
  gint        x, y;

  for (y = 0; y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      {
        guchar   *p      = pixels + 3 * (y * WIDTH + x);
        gboolean  inside = hypot (x + 0.5 - X, y + 0.5 - Y) < RADIUS;
        gint      noise  = g_rand_int_range (rand, -6, 7);

        p[0] = (inside ? 200 : 90)  + noise;
        p[1] = (inside ? 70  : 140) + noise;
        p[2] = (inside ? 60  : 90)  + noise;
      }

  gegl_buffer_set (buffer, NULL, 0, babl_format ("R'G'B' u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);
  g_rand_free (rand);

  return buffer;
}

static GeglBuffer *
new_selection (gboolean disc)
{
  GeglBuffer *buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT),
                                        babl_format ("Y float"));
  gfloat     *pixels = g_new0 (gfloat, WIDTH * HEIGHT);
  gint        x, y;

  for (y = 0; disc && y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      pixels[y * WIDTH + x] = hypot (x + 0.5 - X, y + 0.5 - Y) < RADIUS;

  gegl_buffer_set (buffer, NULL, 0, babl_format ("Y float"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  return buffer;
}

static void
paint (GimpSelectDrops *drops,
       gdouble          x1,
       gdouble          y1,
       gdouble          x2,
       gdouble          y2,
       gdouble          step)
{
  gint n = MAX (1, ceil (hypot (x2 - x1, y2 - y1) / step));
  gint i;

  for (i = 0; i <= n; i++)
    gimp_select_drops_add (drops, x1 + (x2 - x1) * i / n,
                           y1 + (y2 - y1) * i / n, NULL);
}

/*  the result, as large as the photo  */
static gfloat *
get_pixels (GimpSelectDrops *drops)
{
  gfloat     *pixels = g_new0 (gfloat, WIDTH * HEIGHT);
  GeglBuffer *mask;
  gint        x, y;

  mask = gimp_select_drops_get_mask (drops, TRUE, &x, &y);
  g_assert_nonnull (mask);

  gegl_buffer_get (mask, GEGL_RECTANGLE (-x, -y, WIDTH, HEIGHT), 1.0,
                   babl_format ("Y float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  g_object_unref (mask);

  return pixels;
}

/*  A drop in a corner of an even wall only selects what is around it  */
static void
stays_local (void)
{
  static const gdouble radius[] = { 4.0, 20.0, 90.0 };
  GeglBuffer          *photo     = new_photo ();
  GeglBuffer          *selection = new_selection (FALSE);
  gint                 i, x, y;

  for (i = 0; i < G_N_ELEMENTS (radius); i++)
    {
      GimpSelectDrops *drops;
      GeglRectangle    changed;
      gfloat          *pixels;
      gdouble          farthest = 0.0;
      gdouble          area     = 0.0;

      drops = gimp_select_drops_new (photo, selection, 0, 0, radius[i], FALSE);

      g_assert_true (gimp_select_drops_add (drops, 200.0, 200.0, &changed));
      g_assert_true (gegl_rectangle_contains (&changed,
                                              GEGL_RECTANGLE (199, 199, 2, 2)));

      pixels = get_pixels (drops);

      for (y = 0; y < HEIGHT; y++)
        for (x = 0; x < WIDTH; x++)
          if (pixels[y * WIDTH + x] > 0.5f)
            {
              farthest = MAX (farthest, hypot (x + 0.5 - 200.0, y + 0.5 - 200.0));
              area++;
            }

      g_test_message ("brush %g: reaches %.1f, covers %.2f of the brush",
                      radius[i], farthest,
                      area / (G_PI * SQR (radius[i])));

      g_assert_cmpfloat (farthest, <, 1.7 * radius[i] + 2.0);
      g_assert_cmpfloat (area, >, 0.7 * G_PI * SQR (radius[i]));

      /*  the same place again changes nothing  */
      g_assert_false (gimp_select_drops_add (drops, 200.0, 200.0, NULL));

      g_free (pixels);
      gimp_select_drops_free (drops);
    }

  g_object_unref (selection);
  g_object_unref (photo);
}

/*  Along the inside of the disc: to its edge, and not beyond it  */
static void
stops_at_edges (void)
{
  static const gdouble radius[] = { 15.0, 60.0 };
  GeglBuffer          *photo     = new_photo ();
  GeglBuffer          *selection = new_selection (FALSE);
  gint                 i, x, y;

  for (i = 0; i < G_N_ELEMENTS (radius); i++)
    {
      GimpSelectDrops *drops;
      gfloat          *pixels;
      gdouble          outside = 0.0;
      gdouble          missing = 0.0;
      gdouble          way     = RADIUS - 0.8 * radius[i];
      gdouble          angle;

      drops = gimp_select_drops_new (photo, selection, 0, 0, radius[i], FALSE);

      for (angle = -0.5; angle <= 0.5; angle += radius[i] / 4.0 / RADIUS)
        gimp_select_drops_add (drops, X + way * cos (angle),
                               Y + way * sin (angle), NULL);

      pixels = get_pixels (drops);

      for (y = 0; y < HEIGHT; y++)
        for (x = 0; x < WIDTH; x++)
          {
            gdouble r = hypot (x + 0.5 - X, y + 0.5 - Y);
            gdouble a = atan2 (y + 0.5 - Y, x + 0.5 - X);

            if (r > RADIUS + 1.5)
              outside += pixels[y * WIDTH + x];
            else if (r < RADIUS - 1.5 && r > way && fabs (a) < 0.45)
              missing += 1.0f - pixels[y * WIDTH + x];
          }

      g_test_message ("brush %g: %.0f pixels outside, %.0f missing",
                      radius[i], outside, missing);

      /*  the edge is 300 pixels long  */
      g_assert_cmpfloat (outside, <, 60.0);
      g_assert_cmpfloat (missing, <, 60.0);

      g_free (pixels);
      gimp_select_drops_free (drops);
    }

  g_object_unref (selection);
  g_object_unref (photo);
}

/*  Takes a part of the disc away, and nothing of it that was not painted on  */
static void
takes_away (void)
{
  GeglBuffer      *photo     = new_photo ();
  GeglBuffer      *selection = new_selection (TRUE);
  GimpSelectDrops *drops;
  gfloat          *pixels;
  gfloat           seen[4];

  drops = gimp_select_drops_new (photo, selection, 0, 0, 40.0, TRUE);

  paint (drops, X - 200.0, Y, X - 100.0, Y, 10.0);

  /*  on the screen, at once  */
  gimp_select_drops_get_area (drops, 0, 0,
                              GEGL_RECTANGLE ((X - 150) / 2, Y / 2, 2, 2), 0.5,
                              seen);
  g_assert_cmpfloat (seen[0], >, 0.9f);
  gimp_select_drops_get_area (drops, 0, 0,
                              GEGL_RECTANGLE ((X + 150) / 2, Y / 2, 2, 2), 0.5,
                              seen);
  g_assert_cmpfloat (seen[0], ==, 0.0f);

  pixels = get_pixels (drops);

  g_assert_cmpfloat (pixels[Y * WIDTH + X - 150], >, 0.95f);
  g_assert_cmpfloat (pixels[Y * WIDTH + X + 150], ==, 0.0f);
  g_assert_cmpfloat (pixels[(Y - 150) * WIDTH + X - 150], ==, 0.0f);

  g_free (pixels);
  gimp_select_drops_free (drops);
  g_object_unref (selection);
  g_object_unref (photo);
}

/*  A hand that moves fast, with all brushes: no drop may take longer than a frame  */
static void
is_fast (void)
{
  static const gdouble radius[] = { 5.0, 25.0, 150.0 };
  GeglBuffer          *photo     = new_photo ();
  GeglBuffer          *selection = new_selection (TRUE);
  gint                 i, j;

  for (i = 0; i < G_N_ELEMENTS (radius); i++)
    {
      GimpSelectDrops *drops;
      gint64           start   = g_get_monotonic_time ();
      gint64           longest = 0;
      gint64           all;

      drops = gimp_select_drops_new (photo, selection, 0, 0, radius[i], FALSE);

      for (j = 0; j < 200; j++)
        {
          gint64 before = g_get_monotonic_time ();

          gimp_select_drops_add (drops, 200.0 + 6.0 * j, 300.0 + 3.0 * j, NULL);
          longest = MAX (longest, g_get_monotonic_time () - before);
        }

      all   = g_get_monotonic_time () - start;
      start = g_get_monotonic_time ();
      g_free (get_pixels (drops));

      g_test_message ("brush %g: %.2f ms for a drop, %.1f at most, "
                      "%.0f ms for the exact edge", radius[i],
                      all / 200000.0, longest / 1000.0,
                      (g_get_monotonic_time () - start) / 1000.0);

      /*  generous, a test computer may be busy  */
      g_assert_cmpfloat (all / 200000.0, <, 16.0);

      gimp_select_drops_free (drops);
    }

  g_object_unref (selection);
  g_object_unref (photo);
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

  g_test_add_func ("/gimp-select-drops/stays-local",    stays_local);
  g_test_add_func ("/gimp-select-drops/stops-at-edges", stops_at_edges);
  g_test_add_func ("/gimp-select-drops/takes-away",     takes_away);
  g_test_add_func ("/gimp-select-drops/is-fast",        is_fast);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
