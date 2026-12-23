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

/* test-selection-bar.c — Tests where the bar next to the selection goes.
 *
 * related: app/display/gimpdisplayshell-selectionbar.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | selection bar | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "display/display-types.h"

#include "display/gimpdisplayshell-selectionbar.h"


#define VIEW_WIDTH  1000
#define VIEW_HEIGHT  700
#define BAR_WIDTH    300
#define BAR_HEIGHT    40


typedef struct
{
  const gchar  *name;
  GdkRectangle  selection;
  gint          x;  /*  -1 for no bar  */
  gint          y;
} Place;

static const Place places[] =
{
  { "below",             { 400, 100, 200, 200 }, 350, 316 },
  { "above",             { 400, 400, 200, 280 }, 350, 344 },
  { "left_edge",         {   0, 100,  50,  50 },   8, 166 },
  { "right_edge",        { 950, 100,  50,  50 }, 692, 166 },
  { "everything",        {   0,   0, 1000, 700 }, 350, 652 },
  { "larger_than_view",  { -500, -500, 3000, 3000 }, 350, 652 },
  { "center_of_visible", { -400, 100, 1000, 100 }, 150, 216 },
  { "just_over_top",     { 400, -90, 200, 100 }, 350,  26 },
  { "scrolled_away",     { 400, -300, 200, 200 }, -1, -1 },
  { "away_to_the_right", { 1000, 100, 200, 200 }, -1, -1 }
};


static void
place (gconstpointer data)
{
  const Place *p = data;
  gint         x = -1;
  gint         y = -1;
  gboolean     visible;

  visible = gimp_selection_bar_place (&p->selection,
                                      VIEW_WIDTH, VIEW_HEIGHT,
                                      BAR_WIDTH, BAR_HEIGHT,
                                      &x, &y);

  g_assert_cmpint (visible, ==, p->x >= 0);
  g_assert_cmpint (x, ==, p->x);
  g_assert_cmpint (y, ==, p->y);
}

int
main (int    argc,
      char **argv)
{
  gint i;

  g_test_init (&argc, &argv, NULL);

  for (i = 0; i < G_N_ELEMENTS (places); i++)
    {
      gchar *path = g_strconcat ("/selection-bar/place/", places[i].name, NULL);

      g_test_add_data_func (path, &places[i], place);
      g_free (path);
    }

  return g_test_run ();
}
