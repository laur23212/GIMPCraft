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

/* test-select-preview.c — Tests the search which runs while the pointer moves.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * rules:   passes with and without a neural network
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpmath/gimpmath.h"

#include "tools/tools-types.h"

#include "core/gimp.h"
#include "core/gimpobjectfinder.h"

#include "tools/gimpselectpreview.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH   1500  /*  larger than what the previews look at  */
#define HEIGHT  1000
#define X       800
#define Y       500
#define RADIUS  240
#define TIMEOUT 40    /*  seconds, the first search may be slow  */


typedef struct
{
  gint        n_results;
  GeglBuffer *mask;
} Result;


static Gimp        *gimp   = NULL;
static const gdouble scale = (gdouble) GIMP_OBJECT_FINDER_SIZE / WIDTH;


static GeglBuffer *
new_disc (void)
{
  GeglBuffer *buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT),
                                        babl_format ("R'G'B'A u8"));
  guchar     *pixels = g_new (guchar, WIDTH * HEIGHT * 4);
  GeglBuffer *reduced;

  for (gint y = 0; y < HEIGHT; y++)
    for (gint x = 0; x < WIDTH; x++)
      {
        guchar   *p      = pixels + 4 * (y * WIDTH + x);
        gboolean  inside = hypot (x - X, y - Y) < RADIUS;

        p[0] = inside ? 220 : 90;
        p[1] = inside ? 60  : 140;
        p[2] = inside ? 50  : 90;
        p[3] = 255;
      }

  gegl_buffer_set (buffer, NULL, 0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  reduced = gimp_object_finder_reduce (buffer);
  g_object_unref (buffer);

  g_assert_cmpint (gegl_buffer_get_width  (reduced), ==, GIMP_OBJECT_FINDER_SIZE);
  g_assert_cmpint (gegl_buffer_get_height (reduced), ==, ROUND (HEIGHT * scale));

  return reduced;
}

static void
found (GeglBuffer *mask,
       gpointer    data)
{
  Result *result = data;

  result->n_results++;
  g_set_object (&result->mask, mask);
}

static gboolean
give_up (gpointer data)
{
  g_error ("The search did not end");

  return G_SOURCE_REMOVE;
}

static void
wait_for (Result *result,
          gint    n_results)
{
  guint id = g_timeout_add_seconds (TIMEOUT, give_up, NULL);

  while (result->n_results < n_results)
    g_main_context_iteration (NULL, TRUE);

  g_source_remove (id);
}

static gfloat
get_pixel (GeglBuffer *mask,
           gint        x,
           gint        y)
{
  gfloat pixel;

  gegl_buffer_get (mask,
                   GEGL_RECTANGLE (floor (x * scale), floor (y * scale), 1, 1),
                   1.0, babl_format ("Y float"), &pixel,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  return pixel;
}

static void
find_disc (GimpSelectPreview *preview)
{
  GimpVector2 stroke[] = { { (X - 80) * scale, Y        * scale },
                           {  X       * scale, (Y + 30) * scale },
                           { (X + 80) * scale, Y        * scale } };

  gimp_select_preview_find (preview, stroke, G_N_ELEMENTS (stroke),
                            40 * scale, FALSE);
}

static void
stroke (void)
{
  Result             result  = { 0, NULL };
  GeglBuffer        *reduced = new_disc ();
  GimpSelectPreview *preview = gimp_select_preview_new (gimp, found, &result);

  gimp_select_preview_set_image (preview, reduced);
  find_disc (preview);
  wait_for (&result, 1);

  g_assert_nonnull (result.mask);
  g_assert_cmpfloat (get_pixel (result.mask, X, Y),                >, 0.5);
  g_assert_cmpfloat (get_pixel (result.mask, X, Y - RADIUS + 20),  >, 0.5);
  g_assert_cmpfloat (get_pixel (result.mask, X + RADIUS - 20, Y),  >, 0.5);
  g_assert_cmpfloat (get_pixel (result.mask, X, Y - RADIUS - 20),  <, 0.5);
  g_assert_cmpfloat (get_pixel (result.mask, X + RADIUS + 20, Y),  <, 0.5);
  g_assert_cmpfloat (get_pixel (result.mask, 30, 30),              <, 0.5);

  gimp_select_preview_free (preview);
  g_clear_object (&result.mask);
  g_object_unref (reduced);
}

/*  Painting on a selection to subtract shows what is left  */
static void
subtract (void)
{
  Result             result    = { 0, NULL };
  GeglBuffer        *reduced   = new_disc ();
  GimpSelectPreview *preview   = gimp_select_preview_new (gimp, found, &result);
  GeglBuffer        *selection = gegl_buffer_new (gegl_buffer_get_extent (reduced),
                                                  babl_format ("Y float"));
  GeglColor         *white     = gegl_color_new ("white");

  gegl_buffer_set_color (selection, NULL, white);

  gimp_select_preview_set_image (preview, reduced);
  gimp_select_preview_set_selection (preview, selection,
                                     GIMP_CHANNEL_OP_SUBTRACT);
  find_disc (preview);
  wait_for (&result, 1);

  g_assert_nonnull (result.mask);
  g_assert_cmpfloat (get_pixel (result.mask, X, Y),   <, 0.5);
  g_assert_cmpfloat (get_pixel (result.mask, 30, 30), >, 0.5);

  gimp_select_preview_free (preview);
  g_clear_object (&result.mask);
  g_object_unref (white);
  g_object_unref (selection);
  g_object_unref (reduced);
}

/*  Only the newest of many requests is worth the time  */
static void
newest (void)
{
  Result             result  = { 0, NULL };
  GeglBuffer        *reduced = new_disc ();
  GimpSelectPreview *preview = gimp_select_preview_new (gimp, found, &result);

  gimp_select_preview_set_image (preview, reduced);

  for (gint i = 0; i < 50; i++)
    find_disc (preview);

  wait_for (&result, 1);
  g_usleep (G_USEC_PER_SEC / 2);

  while (g_main_context_iteration (NULL, FALSE));

  g_assert_cmpint (result.n_results, ==, 1);

  /*  nobody waits for this one  */
  find_disc (preview);
  gimp_select_preview_cancel (preview);

  /*  but for this one, which has to come after it  */
  find_disc (preview);
  wait_for (&result, 2);

  /*  the tool is gone before the search ends  */
  find_disc (preview);
  gimp_select_preview_free (preview);
  g_usleep (G_USEC_PER_SEC);

  while (g_main_context_iteration (NULL, FALSE));

  g_assert_cmpint (result.n_results, ==, 2);

  g_clear_object (&result.mask);
  g_object_unref (reduced);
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

  g_test_add_func ("/gimp-select-preview/stroke",   stroke);
  g_test_add_func ("/gimp-select-preview/subtract", subtract);
  g_test_add_func ("/gimp-select-preview/newest",   newest);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
