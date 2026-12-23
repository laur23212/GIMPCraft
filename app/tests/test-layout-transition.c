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

/* test-layout-transition.c — Tests the animation between two layouts.
 *
 * related: app/display/gimplayouttransition.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | easy mode | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "display/display-types.h"

#include "display/gimplayouttransition.h"


typedef struct
{
  GtkWidget *window;
  GtkWidget *transition;
  GtkWidget *panel;
  GtkWidget *center;

  gint       changes;
  gint       settled;
  gint       center_x;   /*  when it was settled  */
} Fixture;


static void
setup (Fixture       *fixture,
       gconstpointer  data)
{
  GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);

  fixture->panel  = gtk_drawing_area_new ();
  fixture->center = gtk_drawing_area_new ();
  gtk_widget_set_size_request (fixture->panel, 100, -1);
  gtk_box_pack_start (GTK_BOX (box), fixture->panel, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), fixture->center, TRUE, TRUE, 0);
  gtk_widget_show (fixture->center);
  gtk_widget_show (box);

  fixture->transition = gimp_layout_transition_new (box);
  gtk_widget_show (fixture->transition);

  fixture->window = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  gtk_window_set_default_size (GTK_WINDOW (fixture->window), 400, 300);
  gtk_container_add (GTK_CONTAINER (fixture->window), fixture->transition);
}

static void
teardown (Fixture       *fixture,
          gconstpointer  data)
{
  gtk_widget_destroy (fixture->window);
}

static void
measure (GimpLayoutPlaces *places,
         gpointer          data)
{
  Fixture *fixture = data;

  places->left  = gtk_widget_get_visible (fixture->panel) ? 100 : 0;
  places->right = 0;
  places->top   = 0;
  places->scale = 0.0;
}

static void
change (gpointer data)
{
  Fixture *fixture = data;

  fixture->changes++;
  gtk_widget_set_visible (fixture->panel,
                          ! gtk_widget_get_visible (fixture->panel));
}

static void
settle (gpointer data)
{
  Fixture *fixture = data;

  gtk_widget_translate_coordinates (fixture->center, fixture->transition,
                                    0, 0, &fixture->center_x, NULL);
  fixture->settled++;
}

static gboolean
stop_waiting (gpointer data)
{
  *(gboolean *) data = TRUE;

  return G_SOURCE_REMOVE;
}

static void
wait_ms (guint ms)
{
  gboolean done = FALSE;

  g_timeout_add (ms, stop_waiting, &done);
  while (! done)
    g_main_context_iteration (NULL, TRUE);
}

static void
run (Fixture *fixture)
{
  gimp_layout_transition_run (fixture->transition, measure, change, settle,
                              fixture);
}

/*  only the content is left when it is over  */
static void
assert_finished (Fixture *fixture)
{
  GList *children;
  GList *list;
  gint   visible = 0;

  children = gtk_container_get_children (GTK_CONTAINER (fixture->transition));
  for (list = children; list; list = g_list_next (list))
    visible += gtk_widget_get_visible (list->data) ? 1 : 0;
  g_list_free (children);

  g_assert_cmpint (visible, ==, 1);
}

/*  the real widgets change once, and have their size when it is settled  */
static void
once (Fixture       *fixture,
      gconstpointer  data)
{
  gtk_widget_show (fixture->window);
  wait_ms (200);

  run (fixture);
  wait_ms (1500);

  g_assert_cmpint (fixture->changes, ==, 1);
  g_assert_cmpint (fixture->settled, ==, 1);
  g_assert_cmpint (fixture->center_x, ==, 100);
  assert_finished (fixture);
}

/*  somebody who clicks again before the end gets what they want too  */
static void
impatient (Fixture       *fixture,
           gconstpointer  data)
{
  gtk_widget_show (fixture->window);
  wait_ms (200);

  run (fixture);
  run (fixture);
  wait_ms (120);
  run (fixture);
  wait_ms (1500);

  g_assert_cmpint (fixture->changes, ==, 3);
  g_assert_cmpint (fixture->settled, ==, 3);
  g_assert_true (gtk_widget_get_visible (fixture->panel));
  g_assert_cmpint (fixture->center_x, ==, 100);
  assert_finished (fixture);
}

/*  the window is closed in the middle of it  */
static void
closed (Fixture       *fixture,
        gconstpointer  data)
{
  gtk_widget_show (fixture->window);
  wait_ms (200);

  run (fixture);
  wait_ms (100);
  gtk_widget_hide (fixture->window);
  wait_ms (200);
}

static void
hidden (Fixture       *fixture,
        gconstpointer  data)
{
  run (fixture);

  g_assert_cmpint (fixture->changes, ==, 1);
  assert_finished (fixture);
}

static void
no_animations (Fixture       *fixture,
               gconstpointer  data)
{
  g_object_set (gtk_settings_get_default (),
                "gtk-enable-animations", FALSE, NULL);

  gtk_widget_show (fixture->window);
  wait_ms (200);

  run (fixture);

  g_assert_cmpint (fixture->changes, ==, 1);
  g_assert_cmpint (fixture->settled, ==, 1);
  g_assert_cmpint (fixture->center_x, ==, 100);
  assert_finished (fixture);

  g_object_set (gtk_settings_get_default (),
                "gtk-enable-animations", TRUE, NULL);
}

#define ADD_TEST(function) \
  g_test_add ("/layout-transition/" #function, \
              Fixture, NULL, setup, function, teardown);

int
main (int    argc,
      char **argv)
{
  g_test_init (&argc, &argv, NULL);

  if (! gtk_init_check (&argc, &argv))
    return 77;  /*  skipped, there is no screen  */

  ADD_TEST (once);
  ADD_TEST (impatient);
  ADD_TEST (closed);
  ADD_TEST (hidden);
  ADD_TEST (no_animations);

  return g_test_run ();
}
