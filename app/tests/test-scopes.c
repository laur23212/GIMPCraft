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
/* test-scopes.c — Do the scopes show things where they belong?
 *
 * related: app/widgets/gimpscopes.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | scopes | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"

#include "widgets/gimpscopes.h"

#include "tests.h"


#define COLUMNS 90
#define ROWS    40
#define WIDTH   300
#define HEIGHT  120


static Gimp *gimp = NULL;


static guint32 *
show (GimpScope scope,
      guchar    r,
      guchar    g,
      guchar    b)
{
  guchar  *pixels = g_new (guchar, 4 * COLUMNS * ROWS);
  guint32 *result = g_new (guint32, WIDTH * HEIGHT);
  gint     i;

  /*  the right half is transparent, and does not count  */
  for (i = 0; i < COLUMNS * ROWS; i++)
    {
      gboolean there = (i % COLUMNS < COLUMNS / 2);

      pixels[4 * i + 0] = there ? r : 10;
      pixels[4 * i + 1] = there ? g : 200;
      pixels[4 * i + 2] = there ? b : 90;
      pixels[4 * i + 3] = there ? 255 : 0;
    }

  gimp_scopes_render (scope, pixels, COLUMNS, ROWS, result, WIDTH, HEIGHT);
  g_free (pixels);

  return result;
}

/*  Where something is, as a part of the size  */
static void
find (const guint32 *result,
      gint           from,
      gint           to,
      gdouble       *x,
      gdouble       *y)
{
  gdouble n = 0;
  gint    i, j;

  *x = *y = 0;

  for (j = 0; j < HEIGHT; j++)
    for (i = from; i < to; i++)
      if (result[j * WIDTH + i] & 0xffffff)
        {
          *x += i;
          *y += j;
          n++;
        }

  g_assert_cmpfloat (n, >, 0);
  *x /= n * WIDTH;
  *y /= n * HEIGHT;
}

static void
waves (void)
{
  guint32 *result;
  gdouble  x, y;

  result = show (GIMP_SCOPE_WAVEFORM, 255, 255, 255);
  find (result, 0, WIDTH, &x, &y);
  g_assert_cmpfloat_with_epsilon (y, 0.0,  0.02);
  g_assert_cmpfloat_with_epsilon (x, 0.25, 0.02);
  g_free (result);

  result = show (GIMP_SCOPE_WAVEFORM, 0, 0, 0);
  find (result, 0, WIDTH, &x, &y);
  g_assert_cmpfloat_with_epsilon (y, 1.0, 0.02);
  g_free (result);

  /*  red is high, green is in the middle, blue is low  */
  result = show (GIMP_SCOPE_PARADE, 230, 128, 25);
  find (result, 0, 100, &x, &y);
  g_assert_cmpfloat_with_epsilon (y, 0.1, 0.02);
  find (result, 100, 200, &x, &y);
  g_assert_cmpfloat_with_epsilon (y, 0.5, 0.02);
  find (result, 200, 300, &x, &y);
  g_assert_cmpfloat_with_epsilon (y, 0.9, 0.02);
  g_free (result);
}

static void
vectors (void)
{
  guint32 *result;
  gdouble  x, y;

  result = show (GIMP_SCOPE_VECTORSCOPE, 128, 128, 128);
  find (result, 0, WIDTH, &x, &y);
  g_assert_cmpfloat_with_epsilon (x, 0.5, 0.01);
  g_assert_cmpfloat_with_epsilon (y, 0.5, 0.01);
  g_free (result);

  /*  red is at the top, blue at the right, and all of them fit in  */
  result = show (GIMP_SCOPE_VECTORSCOPE, 255, 0, 0);
  find (result, 0, WIDTH, &x, &y);
  g_assert_cmpfloat (y, <, 0.1);
  g_assert_cmpfloat (x, <, 0.5);
  g_free (result);

  result = show (GIMP_SCOPE_VECTORSCOPE, 0, 0, 255);
  find (result, 0, WIDTH, &x, &y);
  g_assert_cmpfloat (x, >, 0.6);
  g_free (result);

  /*  skin is up and to the left, near its line  */
  result = show (GIMP_SCOPE_VECTORSCOPE, 224, 172, 140);
  find (result, 0, WIDTH, &x, &y);
  g_assert_cmpfloat_with_epsilon (atan2 (0.5 * HEIGHT - y * HEIGHT,
                                         x * WIDTH - 0.5 * WIDTH) * 180.0 / G_PI,
                                  123.0, 14.0);
  g_free (result);
}

static void
histogram (void)
{
  guint32 *result = show (GIMP_SCOPE_HISTOGRAM, 128, 128, 128);

  g_assert_cmphex (result[(HEIGHT - 5) * WIDTH + WIDTH / 2] & 0xffffff, !=, 0);
  g_assert_cmphex (result[(HEIGHT - 5) * WIDTH + 20] & 0xffffff, ==, 0);
  g_free (result);
}

/*  How long one takes in the size it has in the program  */
static void
is_quick (void)
{
  guchar  *pixels = g_malloc (4 * 640 * 480);
  guint32 *result = g_new (guint32, 330 * 180);
  gint64   start;
  gint     i;

  for (i = 0; i < 4 * 640 * 480; i++)
    pixels[i] = (i % 4 == 3) ? 255 : (guchar) (i * 2654435761u >> 24);

  start = g_get_monotonic_time ();
  for (i = 0; i < GIMP_N_SCOPES; i++)
    gimp_scopes_render (i, pixels, 640, 480, result, 330, 180);

  g_test_message ("%.1f ms for all of them",
                  (g_get_monotonic_time () - start) / 1000.0);
  g_assert_cmpint (g_get_monotonic_time () - start, <, 1000000);

  g_free (pixels);
  g_free (result);
}

int
main (int    argc,
      char **argv)
{
  int result;

  g_test_init (&argc, &argv, NULL);

  gimp = gimp_init_for_testing ();

#define ADD_TEST(function) \
  g_test_add_func ("/gimp-scopes/" #function, function)

  ADD_TEST (waves);
  ADD_TEST (vectors);
  ADD_TEST (histogram);
  ADD_TEST (is_quick);

  result = g_test_run ();

  gimp_exit (gimp, TRUE);

  return result;
}
