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

/* test-color-warper.c — The color warper moves some colors, and only those.
 *
 * exports: main()
 * used_by: app/tests/meson.build
 * rules:   same_as_dafin() has the numbers of Dafin's tests/tst_colorwarp.cpp
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | color-warper | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "core/gimp.h"

#include "operations/gimp-operation-config.h"
#include "operations/gimpcolorwarp.h"
#include "operations/gimpoperationcolorwarper.h"
#include "operations/gimpoperationsettings.h"

#include "widgets/gimpcolorwarpview.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


/*  the text in both programs' tests  */
#define SHARED "cw1|hsp|12x6|0,0,0.02,-0.03,0;3,4,-0.1,0.2,0.25;4,4,0.05,0.1,0" \
               "|2,4|6x6@240|4,3,0,-0.08;5,3,0.05,-0.1|3,3"


enum { GRASS, SKY, SKIN, SNOW, N_COLORS };

static const gdouble colors[N_COLORS][3] =
{
  { 0.36, 0.55, 0.16 },
  { 0.25, 0.50, 0.85 },
  { 0.80, 0.58, 0.47 },
  { 0.93, 0.93, 0.93 }
};

static Gimp *gimp = NULL;


static gdouble
get_change (const gdouble *a,
            const gdouble *b)
{
  return MAX (MAX (fabs (a[0] - b[0]), fabs (a[1] - b[1])), fabs (a[2] - b[2]));
}

static void
warp_color (const GimpColorWarp *warp,
            const gdouble       *in,
            gdouble             *out)
{
  GimpColorWarper *warper = gimp_color_warper_new (warp);

  if (! gimp_color_warper_apply (warper, in, out))
    memcpy (out, in, 3 * sizeof (gdouble));

  gimp_color_warper_free (warper);
}

/*  how much a color changes  */
static gdouble
warp_change (const GimpColorWarp *warp,
             gint                 color)
{
  gdouble out[3];

  warp_color (warp, colors[color], out);

  return get_change (out, colors[color]);
}

/*  Drags the point which is the nearest to a color  */
static void
drag_color (GimpColorWarp     *warp,
            GimpColorWarpGrid *grid,
            gint               color,
            gint               lock,
            gdouble            dx,
            gdouble            dy)
{
  GimpColorWarpGrid start = *grid;
  GimpColorWarpHsb  hsb;
  gboolean          selected[GIMP_COLOR_WARP_MAX_NODES] = { FALSE, };
  gdouble           weights[GIMP_COLOR_WARP_MAX_NODES];

  gimp_color_warp_to_hsb (colors[color], warp->model, &hsb);
  selected[gimp_color_warp_nearest (grid, gimp_color_warp_place (grid, &hsb))] = TRUE;

  gimp_color_warp_weights (grid, selected, lock, weights);
  gimp_color_warp_drag (grid, &start, weights, dx, dy);
}

static void
same_as_dafin (void)
{
  static const gdouble expected[N_COLORS][3] =
  {
    { 0.326980, 0.665946, 0.079593 },
    { 0.156091, 0.379376, 0.764662 },
    { 0.800000, 0.580000, 0.470000 },
    { 0.950203, 0.915943, 0.948096 }
  };
  GimpColorWarp  warp;
  gchar         *text;
  gint           i;

  gimp_color_warp_parse (SHARED, &warp);

  for (i = 0; i < N_COLORS; i++)
    {
      gdouble out[3];

      warp_color (&warp, colors[i], out);
      g_assert_cmpfloat (get_change (out, expected[i]), <, 1e-5);
    }

  text = gimp_color_warp_format (&warp);
  g_assert_cmpstr (text, ==, SHARED);
  g_free (text);
}

static void
broken_text (void)
{
  static const gchar *broken[] =
  {
    "", "hello", "cw1", "cw1|hsp|900x-3|zz;1,1;9,9,1,1,1|||",
    "cw1|hsp|6x6|1,1,nan,0,0;2,1,1e9,0,0;-1,1,1,1,1;1,99,1,1,1|||",
    "cw1|hsp|6x6||1,2|6x6@inf|99,99,1,1|"
  };
  GimpColorWarp  warp;
  gchar         *text;
  gint           i;

  gimp_color_warp_parse (NULL, &warp);
  g_assert_true (gimp_color_warp_is_identity (&warp));

  for (i = 0; i < G_N_ELEMENTS (broken); i++)
    {
      gimp_color_warp_parse (broken[i], &warp);
      g_assert_true (gimp_color_warp_is_identity (&warp));
      g_assert_cmpfloat (warp.tone.axis, ==, 240.0);
    }

  /*  nothing to say, no text  */
  gimp_color_warp_init (&warp);
  text = gimp_color_warp_format (&warp);
  g_assert_cmpstr (text, ==, "");
  g_free (text);
}

/*  Turns the grass, and leaves the skin  */
static void
auto_lock (void)
{
  GimpColorWarp warp;

  gimp_color_warp_init (&warp);
  gimp_color_warp_grid_resize (&warp.web, 12, 6);
  drag_color (&warp, &warp.web, GRASS, 1, 0.4, -0.3);

  g_assert_cmpfloat (warp_change (&warp, GRASS), >, 0.05);
  g_assert_cmpfloat (warp_change (&warp, SKIN),  ==, 0.0);
  g_assert_cmpfloat (warp_change (&warp, SKY),   ==, 0.0);
  g_assert_cmpfloat (warp_change (&warp, SNOW),  ==, 0.0);

  /*  without it, the skin comes along, but gray never does  */
  gimp_color_warp_grid_resize (&warp.web, 12, 6);
  drag_color (&warp, &warp.web, GRASS, 0, 0.4, -0.3);

  g_assert_cmpfloat (warp_change (&warp, SKIN), >, 0.002);
  g_assert_cmpfloat (warp_change (&warp, SKY),  ==, 0.0);
  g_assert_cmpfloat (warp_change (&warp, SNOW), ==, 0.0);
}

static void
pins (void)
{
  GimpColorWarp warp;
  gint          k;

  gimp_color_warp_init (&warp);
  gimp_color_warp_grid_resize (&warp.web, 12, 6);

  /*  everything which is not green  */
  for (k = 0; k < warp.web.n_nodes; k++)
    if (gimp_color_warp_node_i (&warp.web, k) < 2 ||
        gimp_color_warp_node_i (&warp.web, k) > 5)
      warp.web.nodes[k].pinned = TRUE;

  drag_color (&warp, &warp.web, GRASS, 0, 0.4, -0.3);

  g_assert_cmpfloat (warp_change (&warp, GRASS), >, 0.05);
  g_assert_cmpfloat (warp_change (&warp, SKIN),  ==, 0.0);
  g_assert_cmpfloat (warp_change (&warp, SKY),   ==, 0.0);
}

static void
deeper_sky (void)
{
  GimpColorWarp    warp;
  GimpColorWarpHsb before;
  GimpColorWarpHsb after;
  gdouble          out[3];

  gimp_color_warp_init (&warp);
  drag_color (&warp, &warp.tone, SKY, 1, 0.0, -0.15);

  warp_color (&warp, colors[SKY], out);
  gimp_color_warp_to_hsb (colors[SKY], warp.model, &before);
  gimp_color_warp_to_hsb (out,         warp.model, &after);

  g_assert_cmpfloat (after.bright, <, before.bright - 0.04);
  g_assert_cmpfloat (fabs (after.hue - before.hue), <, 1e-6);
  g_assert_cmpfloat (warp_change (&warp, SNOW),  ==, 0.0);
  g_assert_cmpfloat (warp_change (&warp, GRASS), ==, 0.0);
}

static void
finer_grid (void)
{
  GimpColorWarp coarse;
  GimpColorWarp fine;
  gint          i;

  gimp_color_warp_init (&coarse);
  drag_color (&coarse, &coarse.web, GRASS, 0, 0.2, -0.2);

  fine = coarse;
  gimp_color_warp_resample (&fine.web, 24, 12);
  g_assert_cmpint (fine.web.n_nodes, ==, 1 + 24 * 12);

  for (i = 0; i < N_COLORS; i++)
    {
      gdouble a[3];
      gdouble b[3];

      warp_color (&coarse, colors[i], a);
      warp_color (&fine,   colors[i], b);
      g_assert_cmpfloat (get_change (a, b), <, 0.03);
    }
}

/*  The filter itself, with alpha, and with colors brighter than white  */
static void
filter (void)
{
  const Babl    *format = babl_format ("R'G'B'A float");
  GeglRectangle  rect   = { 0, 0, 6, 1 };
  gfloat         pixels[6][4];
  gfloat         result[6][4];
  GeglBuffer    *input  = gegl_buffer_new (&rect, format);
  GeglBuffer    *output = gegl_buffer_new (&rect, format);
  GeglNode      *graph  = gegl_node_new ();
  GeglNode      *source;
  GeglNode      *node;
  GeglNode      *sink;
  GimpColorWarp  warp;
  gchar         *text;
  gint           i, c;

  gimp_color_warp_init (&warp);
  gimp_color_warp_grid_resize (&warp.web, 12, 6);
  drag_color (&warp, &warp.web, GRASS, 1, 0.4, -0.3);
  text = gimp_color_warp_format (&warp);
  gimp_color_warp_parse (text, &warp);

  for (i = 0; i < 6; i++)
    {
      for (c = 0; c < 3; c++)
        pixels[i][c] = i < N_COLORS ? colors[i][c] : i == 4 ? 2.5f : colors[GRASS][c];
      pixels[i][3] = i == 5 ? 0.5f : 1.0f;
    }

  gegl_buffer_set (input, &rect, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);

  source = gegl_node_new_child (graph,
                                "operation", "gegl:buffer-source",
                                "buffer",    input,
                                NULL);
  node   = gegl_node_new_child (graph,
                                "operation", "gimp:color-warper",
                                "warp",      text,
                                NULL);
  sink   = gegl_node_new_child (graph,
                                "operation", "gegl:write-buffer",
                                "buffer",    output,
                                NULL);
  gegl_node_link_many (source, node, sink, NULL);
  gegl_node_process (sink);
  gegl_buffer_get (output, &rect, 1.0, format, result,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < 6; i++)
    {
      gdouble out[3];

      warp_color (&warp, colors[i < N_COLORS ? i : GRASS], out);

      for (c = 0; c < 3; c++)
        {
          if (i == GRASS || i == 5)
            g_assert_cmpfloat (fabs (result[i][c] - out[c]), <, 1e-4);
          else
            g_assert_cmpfloat (fabsf (result[i][c] - pixels[i][c]), <, 1e-5);
        }

      g_assert_cmpfloat (result[i][3], ==, pixels[i][3]);
    }

  g_free (text);
  g_object_unref (graph);
  g_object_unref (input);
  g_object_unref (output);
}

/*  Dragging in the image, and what the window does with the grid  */
static void
view (void)
{
  GObject                *config;
  GtkWidget              *window;
  GtkWidget              *widget;
  GimpColorWarpView      *warp_view;
  GimpColorWarpSelection  selection;
  GimpColorWarp           warp;
  gchar                  *text;
  gint                    across, up, axis, model;

  config = g_object_new (gimp_operation_config_get_type (gimp, "gimp:color-warper", NULL,
                                                         GIMP_TYPE_OPERATION_SETTINGS),
                         NULL);

  window = gtk_offscreen_window_new ();
  widget = gimp_color_warp_view_new (config, "warp");
  gtk_widget_set_size_request (widget, 300, 300);
  gtk_container_add (GTK_CONTAINER (window), widget);
  gtk_widget_show_all (window);

  warp_view = GIMP_COLOR_WARP_VIEW (widget);
  gimp_color_warp_view_set_samples (warp_view, colors[0], N_COLORS);

  gimp_color_warp_view_set_grid (warp_view, 12, 6);
  gimp_color_warp_view_get_grid (warp_view, &across, &up, &axis, &model);
  g_assert_cmpint (across, ==, 12);
  g_assert_cmpint (up, ==, 6);

  gimp_color_warp_view_set_lock (warp_view, 1);
  gimp_color_warp_view_pick_start (warp_view, colors[GRASS]);
  gimp_color_warp_view_get_selection (warp_view, &selection);
  g_assert_cmpint (selection.n_selected, ==, 1);
  g_assert_cmpfloat (fabs (selection.from[0] - 90.0), <, 1e-6);

  gimp_color_warp_view_pick_move (warp_view, 40.0, 0.0);
  gimp_color_warp_view_pick_move (warp_view, 60.0, 10.0);
  gimp_color_warp_view_pick_end (warp_view);

  while (gtk_events_pending ())
    gtk_main_iteration ();

  g_object_get (config, "warp", &text, NULL);
  gimp_color_warp_parse (text, &warp);
  g_free (text);
  g_assert_cmpfloat (warp_change (&warp, GRASS), >, 0.05);
  g_assert_cmpfloat (warp_change (&warp, SKIN),  ==, 0.0);

  gimp_color_warp_view_set_lum (warp_view, -0.5);
  gimp_color_warp_view_toggle_pins (warp_view);
  gimp_color_warp_view_get_selection (warp_view, &selection);
  g_assert_cmpfloat (selection.lum, ==, -0.5);
  g_assert_true (selection.pinned);

  gimp_color_warp_view_select_line (warp_view, TRUE);
  gimp_color_warp_view_get_selection (warp_view, &selection);
  g_assert_cmpint (selection.n_selected, ==, 12);

  gimp_color_warp_view_set_tone (warp_view, TRUE);
  gimp_color_warp_view_set_axis (warp_view, 180);
  gimp_color_warp_view_get_selection (warp_view, &selection);
  g_assert_cmpint (selection.n_selected, ==, 0);

  /*  Reset in the window of the filter  */
  g_object_set (config, "warp", "", NULL);
  gimp_color_warp_view_get_grid (warp_view, &across, &up, &axis, &model);
  g_assert_cmpint (axis, ==, 240);

  while (gtk_events_pending ())
    gtk_main_iteration ();

  gtk_widget_destroy (window);
  g_object_unref (config);
}

/*  gimp_prop_gui_new() finds the options by this name  */
static void
options (void)
{
  GType type = gimp_operation_config_get_type (gimp, "gimp:color-warper", NULL,
                                               GIMP_TYPE_OPERATION_SETTINGS);

  g_assert_cmpstr (g_type_name (type), ==, "GimpGegl-gimp-color-warper-config");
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

  g_test_add_func ("/gimp-color-warper/same-as-dafin", same_as_dafin);
  g_test_add_func ("/gimp-color-warper/broken-text",   broken_text);
  g_test_add_func ("/gimp-color-warper/auto-lock",     auto_lock);
  g_test_add_func ("/gimp-color-warper/pins",          pins);
  g_test_add_func ("/gimp-color-warper/deeper-sky",    deeper_sky);
  g_test_add_func ("/gimp-color-warper/finer-grid",    finer_grid);
  g_test_add_func ("/gimp-color-warper/filter",        filter);
  g_test_add_func ("/gimp-color-warper/options",       options);

  if (gtk_init_check (&argc, &argv))
    g_test_add_func ("/gimp-color-warper/view",        view);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
