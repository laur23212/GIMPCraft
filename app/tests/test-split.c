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
/* test-split.c — Split screens: no photo gets lost, and nothing is left empty.
 *
 * tests:   app/core/gimpimage-split.c, app/core/gimpsplitlayouts.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpcontainer.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimpimage-frames.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"
#include "core/gimpsplitlayouts.h"
#include "core/gimpimage-split.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  400
#define HEIGHT 500

static Gimp *gimp = NULL;

static const guchar photo_colors[][3] =
{
  { 220, 30, 30 }, { 30, 200, 40 }, { 40, 60, 230 }, { 240, 200, 20 }
};


/*  its left half is darker, so it is not of one color  */
static GimpLayer *
new_photo (GimpImage *image,
           gint       color,
           gint       width,
           gint       height)
{
  GimpLayer  *layer;
  GeglBuffer *buffer;
  guchar     *pixels = g_new (guchar, (gsize) width * height * 4);
  gchar      *name   = g_strdup_printf ("Photo %d", color);
  gint        x, y, c;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        guchar *p = pixels + ((gsize) y * width + x) * 4;

        for (c = 0; c < 3; c++)
          p[c] = photo_colors[color][c] * (x < width / 2 ? 0.8 : 1.0);
        p[3] = 255;
      }

  layer  = gimp_layer_new (image, width, height, babl_format ("R'G'B'A u8"), name,
                           GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);
  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  gegl_buffer_set (buffer, NULL, 0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);

  g_free (pixels);
  g_free (name);

  return layer;
}

static GimpImage *
new_page (gint n_photos)
{
  GimpImage *image = gimp_image_new (gimp, WIDTH, HEIGHT, GIMP_RGB,
                                     GIMP_PRECISION_U8_NON_LINEAR);
  gint       i;

  for (i = 0; i < n_photos; i++)
    gimp_image_add_layer (image, new_photo (image, i, 300 + i * 90, 260), NULL, 0, FALSE);

  return image;
}

static void
get_pixels (GimpImage *image,
            guchar    *pixels)
{
  gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (image)));
  gegl_buffer_get (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (image))),
                   GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT), 1.0,
                   babl_format ("R'G'B'A u8"), pixels, GEGL_AUTO_ROWSTRIDE,
                   GEGL_ABYSS_NONE);
}

/*  how much of the page shows the photo, in percent  */
static gdouble
get_part (GimpImage *image,
          gint       color)
{
  guchar *pixels = g_new (guchar, WIDTH * HEIGHT * 4);
  gint    n      = 0;
  gint    i;

  get_pixels (image, pixels);

  for (i = 0; i < WIDTH * HEIGHT; i++)
    {
      const guchar *p    = pixels + i * 4;
      gboolean      same = FALSE;
      gdouble       k;

      for (k = 0.8; k < 1.01; k += 0.2)
        same |= (ABS (p[0] - photo_colors[color][0] * k) < 6 &&
                 ABS (p[1] - photo_colors[color][1] * k) < 6 &&
                 ABS (p[2] - photo_colors[color][2] * k) < 6);
      n += same;
    }

  g_free (pixels);

  return 100.0 * n / (WIDTH * HEIGHT);
}

/*  Every layout: the places do not lie on each other, each of them shows
 *  something, and a layout without gaps leaves no hole
 */
static void
test_layouts (void)
{
  static const gint sizes[3][2] = { { 300, 300 }, { 180, 320 }, { 320, 180 } };
  const GimpSplitLayout *layouts;
  gint                   n_layouts;
  gint                   i, s, k, p;

  layouts = gimp_split_layouts_get (&n_layouts);
  g_assert_cmpint (n_layouts, >=, 60);

  for (i = 0; i < n_layouts; i++)
    for (s = 0; s < 3; s++)
      {
        gint             width  = sizes[s][0];
        gint             height = sizes[s][1];
        cairo_surface_t *sum    = cairo_image_surface_create (CAIRO_FORMAT_A8, width, height);
        gint            *count  = g_new0 (gint, width * height);
        gint             holes   = 0;
        gint             doubled = 0;

        g_assert_true (gimp_split_layout_find (layouts[i].id) == &layouts[i]);

        for (k = 0; k < layouts[i].n_cells; k++)
          {
            cairo_surface_t *one = cairo_image_surface_create (CAIRO_FORMAT_A8, width, height);
            cairo_t         *cr  = cairo_create (one);
            GeglRectangle    rect;
            const guchar    *data;
            gint             stride;
            gint             seen = 0;
            gint             x, y;

            cairo_set_source_rgb (cr, 1, 1, 1);
            gimp_split_layout_draw_cell (&layouts[i], &layouts[i].settings, k, cr,
                                         width, height);
            cairo_destroy (cr);
            cairo_surface_flush (one);

            gimp_split_layout_get_cell_rect (&layouts[i], &layouts[i].settings, k,
                                             width, height, &rect);

            data   = cairo_image_surface_get_data (one);
            stride = cairo_image_surface_get_stride (one);

            for (y = 0; y < height; y++)
              for (x = 0; x < width; x++)
                {
                  count[y * width + x] += data[y * stride + x];

                  if (data[y * stride + x] > 128)
                    {
                      seen++;
                      g_assert_true (x >= rect.x && x < rect.x + rect.width &&
                                     y >= rect.y && y < rect.y + rect.height);
                    }
                }

            g_assert_cmpint (seen, >, width * height / 100);
            cairo_surface_destroy (one);
          }

        for (p = 0; p < width * height; p++)
          {
            /*  instant photos may lie on each other  */
            if (count[p] > 255 + 40 && ! g_str_has_prefix (layouts[i].id, "cards"))
              doubled++;
            holes += count[p] < 200;
          }

        g_test_message ("%s, %d x %d: %d doubled, %d holes", layouts[i].id,
                        width, height, doubled, holes);
        g_assert_cmpint (doubled, <=, 3);

        if (layouts[i].settings.gap == 0.0 && layouts[i].settings.edge == 0.0 &&
            ! g_str_has_prefix (layouts[i].id, "cards") &&
            strcmp (layouts[i].id, "split2"))
          g_assert_cmpint (holes, <, width * height / 200);

        g_free (count);
        cairo_surface_destroy (sum);
      }
}

/*  the photos of the page get the places, the other ones wait for a photo  */
static void
test_photos_move_in (void)
{
  const GimpSplitLayout *layout = gimp_split_layout_find ("split18");
  GimpImage             *image  = new_page (2);
  GimpSplitSettings      settings;
  GeglRectangle          rect;
  GimpLayer             *more;
  GList                  one;
  guchar                *before = g_new (guchar, WIDTH * HEIGHT * 4);
  guchar                *after  = g_new (guchar, WIDTH * HEIGHT * 4);
  gint                   n_used;

  get_pixels (image, before);
  gimp_image_set_split (image, layout, &layout->settings, TRUE);

  g_assert_true (gimp_image_get_split (image, &settings) == layout);
  g_assert_cmpint (gimp_image_count_split_places (image, &n_used), ==, 2);
  g_assert_cmpint (n_used, ==, 2);
  g_assert_cmpfloat (fabs (get_part (image, 0) - 25.0), <, 0.6);
  g_assert_cmpfloat (fabs (get_part (image, 1) - 25.0), <, 0.6);

  /*  an empty place is found, and filled without a rest  */
  more      = new_photo (image, 2, 90, 200);
  one.data  = more;
  one.next  = one.prev = NULL;
  g_assert_cmpint (gimp_image_fill_split (image, &one), ==, 1);
  g_assert_cmpfloat (fabs (get_part (image, 2) - 25.0), <, 0.6);
  g_assert_true (gimp_frame_get_split_rect (gimp_layer_get_parent (more), &rect));
  g_assert_true (gegl_rectangle_equal (&rect, GEGL_RECTANGLE (0, 250, 200, 250)));

  gimp_image_undo (image);
  gimp_image_undo (image);
  g_assert_null (gimp_image_get_split (image, NULL));
  get_pixels (image, after);
  g_assert_cmpint (memcmp (before, after, WIDTH * HEIGHT * 4), ==, 0);

  g_free (before);
  g_free (after);
  g_object_unref (image);
}

/*  someone who can not decide loses nothing  */
static void
test_change_the_layout (void)
{
  const gchar * const ids[] =
  {
    "split18", "split1", "heart-5", "torn-2", "cards-3", "grid3x3", "split6",
    "jigsaw-6", "split18"
  };
  GimpImage *image = new_page (4);
  gint       i, c;

  for (i = 0; i < G_N_ELEMENTS (ids); i++)
    {
      const GimpSplitLayout *layout = gimp_split_layout_find (ids[i]);
      gint                   n_used, n_empty;

      gimp_image_set_split (image, layout, &layout->settings, TRUE);

      n_empty = gimp_image_count_split_places (image, &n_used);
      g_assert_cmpint (n_used,  ==, 4);
      g_assert_cmpint (n_empty, ==, MAX (0, layout->n_cells - 4));

      for (c = 0; c < MIN (4, layout->n_cells); c++)
        g_assert_cmpfloat (get_part (image, c), >, 50.0 / layout->n_cells / 2.0);
      for (; c < 4; c++)
        g_assert_cmpfloat (get_part (image, c), <, 0.2);
    }

  /*  the last one is like the first one  */
  for (c = 0; c < 4; c++)
    g_assert_cmpfloat (fabs (get_part (image, c) - 25.0), <, 0.6);

  /*  each step back works  */
  for (i = 0; i < G_N_ELEMENTS (ids) - 1; i++)
    gimp_image_undo (image);
  g_assert_cmpstr (gimp_image_get_split (image, NULL)->id, ==, "split18");
  for (c = 0; c < 4; c++)
    g_assert_cmpfloat (fabs (get_part (image, c) - 25.0), <, 0.6);

  g_object_unref (image);
}

/*  gaps, corners and shuffling  */
static void
test_settings (void)
{
  const GimpSplitLayout *layout   = gimp_split_layout_find ("split18");
  GimpSplitSettings      settings = layout->settings;
  GimpSplitSettings      now;
  GimpImage             *image    = new_page (4);
  gdouble                part;
  gint                   i, c;

  gimp_image_set_split (image, layout, &settings, TRUE);

  /*  a slider that moves: one step  */
  for (i = 0; i < 6; i++)
    {
      settings.gap   = 0.01 * i;
      settings.round = 0.02 * i;
      settings.color = 0x123456;
      gimp_image_set_split (image, layout, &settings, i == 0);
    }

  gimp_image_get_split (image, &now);
  g_assert_cmpfloat (fabs (now.gap - 0.05), <, 1e-4);
  g_assert_cmphex (now.color, ==, 0x123456);

  part = get_part (image, 0);
  g_assert_cmpfloat (part, <, 23.8);
  g_assert_cmpfloat (part, >, 18.0);

  /*  smaller again: no line stays empty  */
  settings.gap = settings.round = 0.0;
  gimp_image_set_split (image, layout, &settings, TRUE);
  for (c = 0; c < 4; c++)
    g_assert_cmpfloat (fabs (get_part (image, c) - 25.0), <, 0.6);

  gimp_image_undo (image);
  gimp_image_undo (image);
  gimp_image_get_split (image, &now);
  g_assert_cmpfloat (now.gap, <, 1e-4);
  g_assert_cmphex (now.color, ==, layout->settings.color);

  gimp_image_shuffle_split (image);
  for (c = 0; c < 4; c++)
    g_assert_cmpfloat (fabs (get_part (image, c) - 25.0), <, 0.6);

  g_object_unref (image);
}

/*  a click hits the photo that is seen there, not one whose rectangle is there  */
static void
test_pick (void)
{
  const GimpSplitLayout *layout = gimp_split_layout_find ("split30");
  GimpImage             *image  = new_page (4);
  GimpLayer             *top, *bottom, *left, *right;

  gimp_image_set_split (image, layout, &layout->settings, TRUE);

  top    = gimp_image_pick_frame (image, 200, 40);
  bottom = gimp_image_pick_frame (image, 200, 460);
  left   = gimp_image_pick_frame (image, 30, 250);
  right  = gimp_image_pick_frame (image, 370, 250);

  g_assert_true (top && bottom && left && right);
  g_assert_true (top != bottom && top != left && top != right &&
                 bottom != left && bottom != right && left != right);

  g_object_unref (image);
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

  g_test_add_func ("/gimp-split/layouts",           test_layouts);
  g_test_add_func ("/gimp-split/photos-move-in",    test_photos_move_in);
  g_test_add_func ("/gimp-split/change-the-layout", test_change_the_layout);
  g_test_add_func ("/gimp-split/settings",          test_settings);
  g_test_add_func ("/gimp-split/pick",              test_pick);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
