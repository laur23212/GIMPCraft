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

/* test-replace-color.c — Tests the operation gimp:replace-color.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "core/gimp.h"

#include "operations/gimp-operation-config.h"
#include "operations/gimpoperationsettings.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define SIZE   96
#define RADIUS 33


static Gimp *gimp = NULL;


static gboolean
is_inside (gint i,
           gint margin)
{
  return hypot (i % SIZE - SIZE / 2, i / SIZE - SIZE / 2) < RADIUS + margin;
}

/*  A red ball, with light from the left, in front of a green wall  */
static gfloat *
new_ball (void)
{
  gfloat *pixels = g_new (gfloat, SIZE * SIZE * 4);

  for (gint i = 0; i < SIZE * SIZE; i++)
    {
      gfloat *p     = pixels + 4 * i;
      gfloat  light = is_inside (i, 0) ? 0.95f - 0.6f * (i % SIZE) / SIZE : 1.0f;

      p[0] = light * (is_inside (i, 0) ? 0.90f : 0.45f);
      p[1] = light * (is_inside (i, 0) ? 0.15f : 0.60f);
      p[2] = light * (is_inside (i, 0) ? 0.12f : 0.40f);
      p[3] = (i % 7) ? 1.0f : 0.5f;
    }

  return pixels;
}

static gfloat *
replace (const gfloat *pixels,
         const gchar  *from,
         const gchar  *to,
         gdouble       fuzziness)
{
  const Babl    *format = babl_format ("R'G'B'A float");
  GeglRectangle  rect   = { 0, 0, SIZE, SIZE };
  GeglBuffer    *input  = gegl_buffer_new (&rect, babl_format ("RGBA float"));
  GeglBuffer    *output = gegl_buffer_new (&rect, babl_format ("RGBA float"));
  GeglColor     *color  = gegl_color_new (to);
  gfloat        *result = g_new (gfloat, SIZE * SIZE * 4);
  GeglNode      *graph  = gegl_node_new ();
  GeglNode      *source;
  GeglNode      *node;
  GeglNode      *sink;

  gegl_buffer_set (input, &rect, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);

  source = gegl_node_new_child (graph,
                                "operation", "gegl:buffer-source",
                                "buffer",    input,
                                NULL);
  node   = gegl_node_new_child (graph,
                                "operation", "gimp:replace-color",
                                "to-color",  color,
                                "fuzziness", fuzziness,
                                NULL);
  sink   = gegl_node_new_child (graph,
                                "operation", "gegl:write-buffer",
                                "buffer",    output,
                                NULL);
  g_object_unref (color);

  if (from)
    {
      color = gegl_color_new (from);
      gegl_node_set (node, "from-color", color, NULL);
      g_object_unref (color);
    }

  gegl_node_link_many (source, node, sink, NULL);
  gegl_node_process (sink);

  gegl_buffer_get (output, &rect, 1.0, format, result,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  g_object_unref (graph);
  g_object_unref (input);
  g_object_unref (output);

  return result;
}

static gfloat
get_change (const gfloat *a,
            const gfloat *b)
{
  return MAX (MAX (fabsf (a[0] - b[0]), fabsf (a[1] - b[1])),
              fabsf (a[2] - b[2]));
}

static void
assert_same (const gfloat *a,
             const gfloat *b,
             gfloat        tolerance)
{
  for (gint i = 0; i < SIZE * SIZE; i++)
    {
      g_assert_cmpfloat (get_change (a + 4 * i, b + 4 * i), <=, tolerance);
      g_assert_cmpfloat (fabsf (a[4 * i + 3] - b[4 * i + 3]), <=, 1e-4);
    }
}

static void
nothing_picked (void)
{
  gfloat *pixels = new_ball ();
  gfloat *result = replace (pixels, NULL, "#1040e0", 200.0);

  assert_same (pixels, result, 1e-4);

  g_free (pixels);
  g_free (result);
}

static void
same_color (void)
{
  gfloat *pixels = new_ball ();
  gfloat *result = replace (pixels, "#a01b15", "#a01b15", 40.0);

  assert_same (pixels, result, 0.01);

  g_free (pixels);
  g_free (result);
}

/*  With the default fuzziness, one click is enough for all shades of a color  */
static void
shades (void)
{
  gfloat *pixels    = new_ball ();
  gfloat *result    = replace (pixels, "#a01b15", "#1040e0", 40.0);
  gint    n_inside  = 0;
  gint    n_blue    = 0;
  gint    row       = SIZE / 2 * SIZE;

  for (gint i = 0; i < SIZE * SIZE; i++)
    {
      const gfloat *p = result + 4 * i;

      g_assert_cmpfloat (fabsf (p[3] - pixels[4 * i + 3]), <=, 1e-4);

      if (is_inside (i, 0))
        {
          n_inside++;
          n_blue += (p[2] > p[0] && p[2] > p[1]);
        }
      else
        {
          /*  the wall stays as it is  */
          g_assert_cmpfloat (get_change (p, pixels + 4 * i), <=, 1e-4);
        }
    }

  g_assert_cmpfloat ((gdouble) n_blue / n_inside, >, 0.98);

  /*  it still looks like a ball  */
  g_assert_cmpfloat (result[4 * (row + 20) + 2], >,
                     result[4 * (row + 48) + 2] + 0.05);
  g_assert_cmpfloat (result[4 * (row + 48) + 2], >,
                     result[4 * (row + 76) + 2] + 0.05);

  g_free (pixels);
  g_free (result);
}

/*  gimp_prop_gui_new() finds the options by this name  */
static void
options (void)
{
  GType type = gimp_operation_config_get_type (gimp, "gimp:replace-color", NULL,
                                               GIMP_TYPE_OPERATION_SETTINGS);

  g_assert_cmpstr (g_type_name (type), ==, "GimpGegl-gimp-replace-color-config");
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

  g_test_add_func ("/gimp-replace-color/nothing-picked", nothing_picked);
  g_test_add_func ("/gimp-replace-color/same-color",     same_color);
  g_test_add_func ("/gimp-replace-color/shades",         shades);
  g_test_add_func ("/gimp-replace-color/options",        options);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
