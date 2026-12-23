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

/* test-sheer.c — Tests how see-through cloth is selected.
 *
 * related: app/core/gimpsheer.cc, app/core/gimpmatte.cc
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | see-through | created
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
#include "core/gimpmatte.h"
#include "core/gimpsheer.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define SIZE 300


static Gimp *gimp = NULL;

/*  linear  */
static const gfloat cloth[3] = { 0.80f, 0.78f, 0.75f };
static const gfloat other[3] = { 0.90f, 0.60f, 0.02f };


/*  A wall which gets darker to the bottom  */
static void
get_wall (gint    y,
          gfloat *color)
{
  const gfloat light = 1.0f - 0.4f * y / SIZE;

  color[0] = 0.10f * light;
  color[1] = 0.22f * light;
  color[2] = 0.35f * light;
}

/*  A round piece of cloth with folds, where it is thicker  */
static gfloat
get_cloth (gint x,
           gint y)
{
  if (hypot (x - 150, y - 150) > 80)
    return 0.0f;

  return 0.65f + 0.35f * sin (x / 6.0);
}

static void
make_picture (GeglBuffer **colors,
              GeglBuffer **mask,
              GeglBuffer **painted)
{
  const GeglRectangle extent = { 0, 0, SIZE, SIZE };

  /*  8 bits, as in a photo  */
  *colors  = gegl_buffer_new (&extent, babl_format ("R'G'B' u8"));
  *mask    = gegl_buffer_new (&extent, babl_format ("Y float"));
  *painted = gegl_buffer_new (&extent, babl_format ("Y u8"));

  for (gint y = 0; y < SIZE; y++)
    for (gint x = 0; x < SIZE; x++)
      {
        const GeglRectangle pixel = { x, y, 1, 1 };
        const gfloat        alpha = get_cloth (x, y);
        const gfloat        found = alpha > 0.0f;
        const guint8        brush = hypot (x - 150, y - 150) < 100 ? 255 : 0;
        gfloat              color[3];

        get_wall (y, color);
        for (gint c = 0; c < 3; c++)
          color[c] = alpha * cloth[c] + (1.0f - alpha) * color[c];

        gegl_buffer_set (*colors, &pixel, 0, babl_format ("RGB float"), color,
                         GEGL_AUTO_ROWSTRIDE);
        gegl_buffer_set (*mask, &pixel, 0, babl_format ("Y float"), &found,
                         GEGL_AUTO_ROWSTRIDE);
        gegl_buffer_set (*painted, &pixel, 0, babl_format ("Y u8"), &brush,
                         GEGL_AUTO_ROWSTRIDE);
      }
}

/*  The cloth is as see-through as it is  */
static void
see_through (void)
{
  GeglBuffer *colors;
  GeglBuffer *mask;
  GeglBuffer *painted;
  GeglBuffer *result;
  GeglBuffer *cleaned;
  gfloat     *found = g_new (gfloat, SIZE * SIZE);
  gdouble     sum   = 0.0;
  gdouble     worst = 0.0;

  make_picture (&colors, &mask, &painted);

  result = gimp_sheer_refine_mask (colors, mask, NULL, painted, 4, &cleaned);
  g_assert_nonnull (result);
  g_assert_nonnull (cleaned);

  gegl_buffer_get (result, NULL, 1.0, babl_format ("Y float"), found,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (gint i = 0; i < SIZE * SIZE; i++)
    {
      const gdouble wrong = fabs (found[i] - get_cloth (i % SIZE, i / SIZE));

      sum  += wrong;
      worst = MAX (worst, wrong);
    }

  g_test_message ("wrong by %g on average, %g at most",
                  sum / (G_PI * 80 * 80), worst);
  g_assert_cmpfloat (sum / (G_PI * 80 * 80), <, 0.02);
  g_assert_cmpfloat (worst, <, 0.06);

  g_free (found);
  g_object_unref (cleaned);
  g_object_unref (result);
  g_object_unref (painted);
  g_object_unref (mask);
  g_object_unref (colors);
}

/*  Only what is painted changes, and nothing without a background  */
static void
only_painted (void)
{
  GeglBuffer *colors;
  GeglBuffer *mask;
  GeglBuffer *painted;
  GeglBuffer *result;
  GeglBuffer *cleaned;
  GeglColor  *white = gegl_color_new ("white");
  gfloat      v;

  make_picture (&colors, &mask, &painted);

  gegl_buffer_clear (painted, GEGL_RECTANGLE (0, 0, 150, SIZE));
  result = gimp_sheer_refine_mask (colors, mask, NULL, painted, 4, NULL);
  g_assert_nonnull (result);

  for (gint x = 80; x < 150; x++)
    {
      gegl_buffer_sample (result, x, 150, NULL, &v, babl_format ("Y float"),
                          GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);
      g_assert_cmpfloat (v, ==, 1.0f);
    }

  gegl_buffer_sample (result, 170, 150, NULL, &v, babl_format ("Y float"),
                      GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);
  g_assert_cmpfloat (fabs (v - get_cloth (170, 150)), <, 0.05);
  g_object_unref (result);

  gegl_buffer_clear (painted, NULL);
  cleaned = colors;
  g_assert_null (gimp_sheer_refine_mask (colors, mask, NULL, painted, 4, &cleaned));
  g_assert_null (cleaned);

  /*  everything is selected: what is behind can't be known  */
  gegl_buffer_set_color (painted, GEGL_RECTANGLE (100, 100, 50, 50), white);
  gegl_buffer_set_color (mask, NULL, white);
  g_assert_null (gimp_sheer_refine_mask (colors, mask, NULL, painted, 4, &cleaned));
  g_assert_null (cleaned);

  g_object_unref (white);
  g_object_unref (painted);
  g_object_unref (mask);
  g_object_unref (colors);
}

/*  Layer via Copy, then something else behind it  */
static void
new_background (void)
{
  GimpImage   *image     = gimp_image_new (gimp, SIZE, SIZE, GIMP_RGB,
                                           GIMP_PRECISION_U8_NON_LINEAR);
  GimpChannel *selection = gimp_image_get_mask (image);
  GeglBuffer  *colors;
  GeglBuffer  *mask;
  GeglBuffer  *painted;
  GeglBuffer  *result;
  GeglBuffer  *cleaned;
  gdouble      wrong[2]  = { 0.0, 0.0 };

  make_picture (&colors, &mask, &painted);
  result = gimp_sheer_refine_mask (colors, mask, NULL, painted, 4, &cleaned);

  gimp_channel_select_buffer (selection, "test", result, 0, 0,
                              GIMP_CHANNEL_OP_REPLACE, FALSE, 0.0, 0.0);

  for (gint known = 0; known < 2; known++)
    {
      GeglBuffer *cutout = gegl_buffer_new (GEGL_RECTANGLE (0, 0, SIZE, SIZE),
                                            babl_format ("R'G'B'A u8"));

      gegl_buffer_copy (colors, NULL, GEGL_ABYSS_NONE, cutout, NULL);
      gimp_matte_remember (selection, TRUE, known ? cleaned : NULL, 0, 0);
      gimp_matte_clean_colors (selection, colors, 0, 0, cutout, 0, 0);

      for (gint y = 80; y < 220; y += 3)
        for (gint x = 80; x < 220; x++)
          {
            const gfloat a = get_cloth (x, y);
            gfloat       v[4];
            gfloat       m;

            gegl_buffer_sample (cutout, x, y, NULL, v, babl_format ("RGBA float"),
                                GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);
            gegl_buffer_sample (result, x, y, NULL, &m, babl_format ("Y float"),
                                GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);

            for (gint c = 0; c < 3; c++)
              wrong[known] += fabs (m * v[c] + (1 - m) * other[c] -
                                    a * cloth[c] - (1 - a) * other[c]);
          }

      wrong[known] /= 47 * 140 * 3;
      g_object_unref (cutout);
    }

  g_test_message ("wrong by %g without the colors of the cloth, %g with them",
                  wrong[0], wrong[1]);
  g_assert_cmpfloat (wrong[1], <, 0.015);
  g_assert_cmpfloat (wrong[1], <, wrong[0]);

  g_object_unref (cleaned);
  g_object_unref (result);
  g_object_unref (painted);
  g_object_unref (mask);
  g_object_unref (colors);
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

  g_test_add_func ("/gimp-sheer/see-through",    see_through);
  g_test_add_func ("/gimp-sheer/only-painted",   only_painted);
  g_test_add_func ("/gimp-sheer/new-background", new_background);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
