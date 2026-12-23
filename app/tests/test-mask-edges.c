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

/* test-mask-edges.c — Tests the sliders for the edges in Refine Edge.
 *
 * related: app/core/gimpmaskedges.c, app/core/gimpmatte.cc,
 *          app/core/gimpsheer.cc
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | refine-edge | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpimage.h"
#include "core/gimpimage-new.h"
#include "core/gimpmaskedges.h"
#include "core/gimpmatte.h"
#include "core/gimpsheer.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define SIZE 200


static Gimp *gimp = NULL;


static GeglBuffer *
new_mask (gint width,
          gint height)
{
  return gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                          babl_format ("Y float"));
}

static gfloat
get (GeglBuffer *mask,
     gint        x,
     gint        y)
{
  gfloat v;

  gegl_buffer_sample (mask, x, y, NULL, &v, babl_format ("Y float"),
                      GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);

  return v;
}

static void
fill (GeglBuffer *mask,
      gint        x,
      gint        y,
      gint        width,
      gint        height)
{
  GeglColor *white = gegl_color_new ("white");

  gegl_buffer_set_color (mask, GEGL_RECTANGLE (x, y, width, height), white);
  g_object_unref (white);
}

/*  Selected up to x = 100, all the way to three borders  */
static GeglBuffer *
new_half (void)
{
  GeglBuffer *mask = new_mask (SIZE, SIZE);

  fill (mask, 0, 0, 100, SIZE);

  return mask;
}

/*  How much of a row is selected: where a straight edge is  */
static gdouble
get_edge (GeglBuffer *mask,
          gint        y)
{
  gdouble sum = 0.0;

  for (gint x = 0; x < gegl_buffer_get_width (mask); x++)
    sum += get (mask, x, y);

  return sum;
}

static gint
count_soft (GeglBuffer *mask,
            gint        y)
{
  gint n = 0;

  for (gint x = 0; x < gegl_buffer_get_width (mask); x++)
    n += get (mask, x, y) > 0.02f && get (mask, x, y) < 0.98f;

  return n;
}

static void
nothing (void)
{
  const GimpMaskEdges  edges  = { 0.0, };
  GeglBuffer          *mask   = new_half ();
  GeglBuffer          *result = gimp_mask_edges_adjust (mask, &edges, 1.0);

  g_assert_true (result == mask);
  g_assert_true (gimp_mask_edges_keep_place (&edges));

  g_object_unref (result);
  g_object_unref (mask);
}

/*  Teeth of 4 pixels go away, the edge stays in the middle and sharp  */
static void
smooth (void)
{
  const GimpMaskEdges  edges = { .smooth = 12.0 };
  GeglBuffer          *mask  = new_half ();
  GeglBuffer          *result;
  gdouble              low   = SIZE;
  gdouble              high  = 0.0;

  for (gint y = 0; y < SIZE; y += 8)
    fill (mask, 100, y, 4, 4);

  result = gimp_mask_edges_adjust (mask, &edges, 1.0);

  for (gint y = 20; y < SIZE - 20; y++)
    {
      low  = MIN (low,  get_edge (result, y));
      high = MAX (high, get_edge (result, y));
      g_assert_cmpint (count_soft (result, y), <=, 3);
    }

  g_test_message ("the edge is between %g and %g", low, high);
  g_assert_cmpfloat (high - low, <, 0.5);
  g_assert_cmpfloat (fabs (high - 102.0), <, 0.5);
  g_assert_cmpfloat (get (mask, 101, 0), ==, 1.0f);

  g_object_unref (result);
  g_object_unref (mask);
}

/*  Soft on both sides, but not along the border  */
static void
feather (void)
{
  const GimpMaskEdges  edges  = { .feather = 20.0 };
  GeglBuffer          *mask   = new_half ();
  GeglBuffer          *result = gimp_mask_edges_adjust (mask, &edges, 1.0);

  g_assert_cmpint (count_soft (result, 100), >, 15);
  g_assert_cmpfloat (fabs (get_edge (result, 100) - 100.0), <, 0.5);
  g_assert_cmpfloat (get (result, 0, 100), >, 0.99f);
  g_assert_cmpfloat (get (result, 50, 0),  >, 0.99f);
  g_assert_false (gimp_mask_edges_keep_place (&edges));

  g_object_unref (result);
  g_object_unref (mask);
}

static void
contrast (void)
{
  const GimpMaskEdges  soft     = { .feather = 20.0 };
  const GimpMaskEdges  half     = { .contrast = 0.5 };
  const GimpMaskEdges  full     = { .contrast = 1.0 };
  GeglBuffer          *mask     = new_half ();
  GeglBuffer          *feather  = gimp_mask_edges_adjust (mask, &soft, 1.0);
  GeglBuffer          *harder   = gimp_mask_edges_adjust (feather, &half, 1.0);
  GeglBuffer          *hard     = gimp_mask_edges_adjust (feather, &full, 1.0);

  g_assert_cmpint (count_soft (harder, 100), <, count_soft (feather, 100));
  g_assert_cmpint (count_soft (harder, 100), >, 3);
  g_assert_cmpint (count_soft (hard, 100), <=, 1);
  g_assert_cmpfloat (fabs (get_edge (hard, 100) - 100.0), <=, 1.0);

  g_object_unref (hard);
  g_object_unref (harder);
  g_object_unref (feather);
  g_object_unref (mask);
}

/*  By parts of a pixel too, and the same in a small preview  */
static void
shift (void)
{
  const gdouble  by[] = { -20.0, -3.0, -0.5, 0.5, 2.5, 20.0 };
  GeglBuffer    *mask = new_half ();

  for (gint i = 0; i < G_N_ELEMENTS (by); i++)
    {
      const GimpMaskEdges  edges = { .shift = by[i] };
      GeglBuffer          *result;

      result = gimp_mask_edges_adjust (mask, &edges, 1.0);
      g_assert_cmpfloat (fabs (get_edge (result, 100) - 100.0 - by[i]), <, 0.05);
      g_assert_cmpfloat (get (result, 0, 0), ==, 1.0f);
      g_assert_false (gimp_mask_edges_keep_place (&edges));
      g_object_unref (result);

      result = gimp_mask_edges_adjust (mask, &edges, 0.15);
      g_assert_cmpfloat (fabs (get_edge (result, 100) - 100.0 - by[i] * 0.15),
                         <, 0.05);
      g_object_unref (result);
    }

  /*  the mask itself was only read  */
  g_assert_cmpfloat (get_edge (mask, 100), ==, 100.0);

  g_object_unref (mask);
}

/*  Cloth which was painted stays, whatever the sliders do around it  */
static void
cloth (void)
{
  GeglBuffer *colors  = gegl_buffer_new (GEGL_RECTANGLE (0, 0, SIZE, SIZE),
                                         babl_format ("RGBA float"));
  GeglBuffer *mask    = new_half ();
  GeglBuffer *outside = new_mask (SIZE, SIZE);
  GeglBuffer *painted = new_mask (SIZE, SIZE);
  GeglBuffer *before;
  GeglBuffer *after;

  for (gint y = 0; y < SIZE; y++)
    for (gint x = 0; x < SIZE; x++)
      {
        const gfloat a        = x < 100 ? 0.4f + 0.6f * (y % 40) / 40.0f : 0.0f;
        const gfloat color[4] = { 0.1f + 0.7f * a, 0.2f + 0.6f * a,
                                  0.3f + 0.4f * a, 1.0f };

        gegl_buffer_set (colors, GEGL_RECTANGLE (x, y, 1, 1), 0,
                         babl_format ("RGBA float"), color,
                         GEGL_AUTO_ROWSTRIDE);
      }

  fill (painted, 60, 40, 60, 100);

  /*  @outside selects everything, so that it has no background to look at  */
  fill (outside, 0, 0, SIZE, SIZE);

  before = gimp_sheer_refine_mask (colors, mask, NULL, painted, 0, NULL);
  after  = gimp_sheer_refine_mask (colors, mask, outside, painted, 0, NULL);
  g_assert_nonnull (before);
  g_assert_nonnull (after);

  for (gint y = 50; y < 130; y += 7)
    {
      g_assert_cmpfloat (fabsf (get (before, 80, y) - get (after, 80, y)), <, 1e-4);
      g_assert_cmpfloat (get (before, 180, y), ==, 0.0f);
      g_assert_cmpfloat (get (after,  180, y), ==, 1.0f);
    }

  g_object_unref (after);
  g_object_unref (before);
  g_object_unref (painted);
  g_object_unref (outside);
  g_object_unref (mask);
  g_object_unref (colors);
}

/*  A soft edge which the user made keeps its colors, painted cloth does not  */
static void
colors (void)
{
  const GimpMaskEdges  edges     = { .feather = 30.0 };
  const gfloat         left[4]   = { 0.8f, 0.2f, 0.1f, 1.0f };
  const gfloat         right[4]  = { 0.1f, 0.3f, 0.8f, 1.0f };
  const gfloat         known[4]  = { 0.0f, 1.0f, 0.0f, 1.0f };
  GimpImage           *image     = gimp_image_new (gimp, SIZE, SIZE, GIMP_RGB,
                                                   GIMP_PRECISION_FLOAT_LINEAR);
  GimpChannel         *selection = gimp_image_get_mask (image);
  const Babl          *format    = babl_format ("RGBA float");
  GeglBuffer          *layer     = gegl_buffer_new (GEGL_RECTANGLE (0, 0, SIZE, SIZE),
                                                    format);
  GeglBuffer          *cleaned   = gegl_buffer_new (GEGL_RECTANGLE (0, 0, SIZE, SIZE),
                                                    format);
  GeglBuffer          *mask      = new_half ();
  GeglBuffer          *result    = gimp_mask_edges_adjust (mask, &edges, 1.0);

  for (gint y = 0; y < SIZE; y++)
    for (gint x = 0; x < SIZE; x++)
      gegl_buffer_set (layer, GEGL_RECTANGLE (x, y, 1, 1), 0, format,
                       x < 100 ? left : right, GEGL_AUTO_ROWSTRIDE);

  for (gint y = 0; y < 50; y++)
    for (gint x = 0; x < SIZE; x++)
      gegl_buffer_set (cleaned, GEGL_RECTANGLE (x, y, 1, 1), 0, format,
                       known, GEGL_AUTO_ROWSTRIDE);

  gimp_channel_select_buffer (selection, "test", result, 0, 0,
                              GIMP_CHANNEL_OP_REPLACE, FALSE, 0.0, 0.0);

  for (gint clean = 0; clean < 2; clean++)
    {
      GeglBuffer *cutout = gegl_buffer_dup (layer);
      gfloat      top[4];
      gfloat      bottom[4];

      gimp_matte_remember (selection, clean, cleaned, 0, 0);
      gimp_matte_clean_colors (selection, layer, 0, 0, cutout, 0, 0);

      gegl_buffer_sample (cutout, 104, 20, NULL, top, format,
                          GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);
      gegl_buffer_sample (cutout, 104, 150, NULL, bottom, format,
                          GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);

      g_assert_cmpfloat (top[1], >, 0.9f);

      if (clean)
        g_assert_cmpfloat (fabsf (bottom[2] - right[2]), >, 0.05f);
      else
        g_assert_cmpfloat (fabsf (bottom[2] - right[2]), <, 0.01f);

      g_object_unref (cutout);
    }

  g_object_unref (result);
  g_object_unref (mask);
  g_object_unref (cleaned);
  g_object_unref (layer);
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

  g_test_add_func ("/gimp-mask-edges/nothing",  nothing);
  g_test_add_func ("/gimp-mask-edges/smooth",   smooth);
  g_test_add_func ("/gimp-mask-edges/feather",  feather);
  g_test_add_func ("/gimp-mask-edges/contrast", contrast);
  g_test_add_func ("/gimp-mask-edges/shift",    shift);
  g_test_add_func ("/gimp-mask-edges/cloth",    cloth);
  g_test_add_func ("/gimp-mask-edges/colors",   colors);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
