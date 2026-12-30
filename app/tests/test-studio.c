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

/* test-studio.c — Tests the choice of the layout, and the light of a picture
 *                 that is put on a design.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * related: app/config/gimpguiconfig.c, app/operations/gimpmatchlight.c,
 *          app/widgets/gimpdesigns.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"

#include "operations/gimpmatchlight.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define SIZE 24


static Gimp *gimp = NULL;


static void
fill (gfloat *pixels,
      gdouble l,
      gdouble a,
      gdouble b)
{
  gint i;

  for (i = 0; i < SIZE * SIZE; i++)
    {
      pixels[4 * i + 0] = l;
      pixels[4 * i + 1] = a;
      pixels[4 * i + 2] = b;
      pixels[4 * i + 3] = 1.0f;
    }
}

/*  Every layout can be chosen, and none forgets what the start should be  */
static void
layouts (void)
{
  GimpGuiConfig  *config = GIMP_GUI_CONFIG (gimp->config);
  GimpLayoutKind  kinds[] = { GIMP_LAYOUT_CLASSIC, GIMP_LAYOUT_EASY,
                              GIMP_LAYOUT_STUDIO,  GIMP_LAYOUT_CLASSIC };
  gint            i;

  for (i = 0; i < G_N_ELEMENTS (kinds); i++)
    {
      gimp_gui_config_set_layout (config, kinds[i]);
      g_assert_cmpint (gimp_gui_config_get_layout (config), ==, kinds[i]);
    }

  /*  "the last one": nothing changes  */
  g_object_set (config, "start-layout", GIMP_START_LAYOUT_LAST, NULL);
  gimp_gui_config_set_layout (config, GIMP_LAYOUT_EASY);
  gimp_gui_config_start (config);
  g_assert_cmpint (gimp_gui_config_get_layout (config), ==, GIMP_LAYOUT_EASY);

  g_object_set (config, "start-layout", GIMP_START_LAYOUT_STUDIO, NULL);
  gimp_gui_config_start (config);
  g_assert_cmpint (gimp_gui_config_get_layout (config), ==, GIMP_LAYOUT_STUDIO);

  g_object_set (config, "start-layout", GIMP_START_LAYOUT_CLASSIC, NULL);
  gimp_gui_config_start (config);
  g_assert_cmpint (gimp_gui_config_get_layout (config), ==, GIMP_LAYOUT_CLASSIC);
}

/*  The colors of the Studio leave the ones of the other layouts alone  */
static void
themes (void)
{
  GimpGuiConfig   *config = GIMP_GUI_CONFIG (gimp->config);
  GimpThemeScheme  scheme;
  gchar           *classic;

  gimp_gui_config_set_layout (config, GIMP_LAYOUT_CLASSIC);
  classic = g_strdup (gimp_gui_config_get_theme (config, &scheme));

  g_object_set (config, "studio-theme", "Ocean", NULL);
  g_assert_cmpstr (gimp_gui_config_get_theme (config, &scheme), ==, classic);

  gimp_gui_config_set_layout (config, GIMP_LAYOUT_STUDIO);
  g_assert_cmpstr (gimp_gui_config_get_theme (config, &scheme), ==, "Ocean");

  g_free (classic);
}

/*  A gray thing in front of a dark, warm evening gets darker and warmer, and
 *  nothing happens at strength 0.
 */
static void
light (void)
{
  gfloat               *subject = g_new (gfloat, SIZE * SIZE * 4);
  gfloat               *behind  = g_new (gfloat, SIZE * SIZE * 4);
  GimpMatchLightValues  values  = { { 0.0, } };
  gfloat                pixel[4];

  fill (subject, 70.0, 0.0, 0.0);
  fill (behind,  30.0, 12.0, 28.0);

  g_assert_true (gimp_match_light_find (subject, SIZE * SIZE,
                                        behind, SIZE, SIZE, &values));

  values.v[GIMP_MATCH_STRENGTH] = 100.0;
  memcpy (pixel, subject, sizeof (pixel));
  gimp_match_light_apply (&values, pixel, 1, 0.0, 0.0, 0.0);
  g_assert_cmpfloat (pixel[0], <, 66.0f);
  g_assert_cmpfloat (pixel[0], >, 30.0f);
  g_assert_cmpfloat (pixel[2], >, 3.0f);
  g_assert_cmpfloat (pixel[3], ==, 1.0f);

  values.v[GIMP_MATCH_STRENGTH] = 0.0;
  memcpy (pixel, subject, sizeof (pixel));
  gimp_match_light_apply (&values, pixel, 1, 0.0, 0.0, 0.0);
  g_assert_cmpmem (pixel, sizeof (pixel), subject, sizeof (pixel));

  g_free (subject);
  g_free (behind);
}

/*  The side from which the light comes  */
static void
side (void)
{
  gfloat               *subject = g_new (gfloat, SIZE * SIZE * 4);
  gfloat               *behind  = g_new (gfloat, SIZE * SIZE * 4);
  GimpMatchLightValues  values  = { { 0.0, } };
  gint                  i;

  fill (subject, 50.0, 0.0, 0.0);
  fill (behind,  50.0, 0.0, 0.0);
  for (i = 0; i < SIZE * SIZE; i++)
    behind[4 * i] = 20.0f + 60.0f * (i % SIZE) / SIZE;

  g_assert_true (gimp_match_light_find (subject, SIZE * SIZE,
                                        behind, SIZE, SIZE, &values));
  g_assert_cmpfloat (values.v[GIMP_MATCH_SIDE_X], >, 5.0);
  g_assert_cmpfloat (fabs (values.v[GIMP_MATCH_SIDE_Y]), <, 0.5);

  /*  nothing is behind it  */
  for (i = 0; i < SIZE * SIZE; i++)
    behind[4 * i + 3] = 0.0f;
  g_assert_false (gimp_match_light_find (subject, SIZE * SIZE,
                                         behind, SIZE, SIZE, &values));

  g_free (subject);
  g_free (behind);
}

int
main (int    argc,
      char **argv)
{
  int result;

  g_test_init (&argc, &argv, NULL);

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_SRCDIR",
                                       "app/tests/gimpdir");
  gimp_test_utils_setup_menus_path ();

  gimp = gimp_init_for_testing ();

  g_test_add_func ("/studio/layouts", layouts);
  g_test_add_func ("/studio/themes",  themes);
  g_test_add_func ("/studio/light",   light);
  g_test_add_func ("/studio/side",    side);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
