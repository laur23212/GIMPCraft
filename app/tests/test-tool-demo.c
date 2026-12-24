/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * test-tool-demo.c
 *
 * exports: main()
 * used_by: app/tests/meson.build
 * rules:   with GIMP_TOOL_DEMO_DIR set, a contact sheet of each demo is written
 *          there, to look at them
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | tool-demos | created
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

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpcontainer.h"
#include "core/gimptoolinfo.h"

#include "widgets/gimptooldemo.h"

#include "tools/gimp-tools.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define N_TIMES 6


static Gimp *gimp = NULL;


static cairo_surface_t *
draw (const gchar *tool_name,
      gdouble      time)
{
  cairo_surface_t *surface;
  cairo_t         *cr;

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                        GIMP_TOOL_DEMO_WIDTH,
                                        GIMP_TOOL_DEMO_HEIGHT);
  cr = cairo_create (surface);
  gimp_tool_demo_draw (tool_name, cr, time);
  g_assert_cmpint (cairo_status (cr), ==, CAIRO_STATUS_SUCCESS);
  cairo_destroy (cr);
  cairo_surface_flush (surface);

  return surface;
}

/*  Each tool in the toolbox has a demo, and something happens in it  */
static void
all_tools (void)
{
  const gchar *folder = g_getenv ("GIMP_TOOL_DEMO_DIR");
  gint         n      = gimp_container_get_n_children (gimp->tool_info_list);

  g_assert_cmpint (n, >, 60);

  for (gint i = 0; i < n; i++)
    {
      GimpObject      *info = gimp_container_get_child_by_index (gimp->tool_info_list, i);
      const gchar     *name = gimp_object_get_name (info);
      cairo_surface_t *sheet;
      cairo_t         *cr;
      guchar          *first     = NULL;
      gboolean         different = FALSE;

      /*  it is not in the toolbox, Easy Mode explains it  */
      if (! strcmp (name, "gimp-face-item-tool"))
        continue;

      if (! gimp_tool_demo_exists (name))
        {
          g_test_message ("%s has no demo", name);
          g_test_fail ();
          continue;
        }

      sheet = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                          N_TIMES * (GIMP_TOOL_DEMO_WIDTH + 4),
                                          GIMP_TOOL_DEMO_HEIGHT + 4);
      cr = cairo_create (sheet);

      for (gint t = 0; t < N_TIMES; t++)
        {
          cairo_surface_t *surface = draw (name, 0.07 + t * 0.168);
          gsize            size    = (cairo_image_surface_get_stride (surface) *
                                      GIMP_TOOL_DEMO_HEIGHT);

          if (! first)
            first = g_memdup2 (cairo_image_surface_get_data (surface), size);
          else if (memcmp (first, cairo_image_surface_get_data (surface), size))
            different = TRUE;

          cairo_set_source_surface (cr, surface,
                                    t * (GIMP_TOOL_DEMO_WIDTH + 4), 0);
          cairo_paint (cr);
          cairo_surface_destroy (surface);
        }

      if (! different)
        {
          g_test_message ("Nothing happens in the demo of %s", name);
          g_test_fail ();
        }

      cairo_destroy (cr);

      if (folder)
        {
          gchar *path = g_strdup_printf ("%s/%s.png", folder, name);

          cairo_surface_write_to_png (sheet, path);
          g_free (path);
        }

      cairo_surface_destroy (sheet);
      g_free (first);
    }
}

/*  Experienced users are not disturbed: it takes no space at first  */
static void
hold (void)
{
  GtkWidget *window = gtk_window_new (GTK_WINDOW_POPUP);
  GtkWidget *demo   = gimp_tool_demo_new ("gimp-crop-tool");
  gint64     end;
  gint       height;

  g_assert_null (gimp_tool_demo_new ("gimp-unknown-tool"));

  gtk_container_add (GTK_CONTAINER (window), demo);
  gtk_widget_show (window);

  while (gtk_events_pending ())
    gtk_main_iteration ();

  gtk_widget_get_preferred_height (demo, NULL, &height);
  g_assert_cmpint (height, ==, 0);

  end = g_get_monotonic_time () + 1.5 * G_USEC_PER_SEC;
  while (g_get_monotonic_time () < end)
    {
      gtk_main_iteration_do (FALSE);
      g_usleep (2000);
    }

  gtk_widget_get_preferred_height (demo, NULL, &height);
  g_assert_cmpint (height, >=, GIMP_TOOL_DEMO_HEIGHT);

  /*  and it starts again the next time  */
  gtk_widget_hide (window);
  gtk_widget_get_preferred_height (demo, NULL, &height);
  g_assert_cmpint (height, ==, 0);

  gtk_widget_destroy (window);
}

int
main (int    argc,
      char **argv)
{
  int result;

  gimp_test_bail_if_no_display ();
  gtk_test_init (&argc, &argv, NULL);

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_SRCDIR",
                                       "app/tests/gimpdir");

  gimp = gimp_init_for_testing ();
  gimp_tools_init (gimp);

  g_test_add_func ("/gimp-tool-demo/all-tools", all_tools);
  g_test_add_func ("/gimp-tool-demo/hold",      hold);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
