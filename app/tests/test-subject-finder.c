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

/* test-subject-finder.c — Select Subject and the colors of what is cut out.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * rules:   files/subject-red-things.onnx stands in for the real model, which is
 *          too large: its input is 64x64, and what is more red than green is the
 *          subject. subject-red-things-half.onnx is the same, but answers with
 *          half precision numbers, like the real one.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpasync.h"
#include "core/gimpcancelable.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimpimage-new.h"
#include "core/gimpmatte.h"
#include "core/gimpsubjectfinder.h"
#include "core/gimpwaitable.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  600
#define HEIGHT 400


static Gimp *gimp = NULL;


/*  red discs on green  */
static GeglBuffer *
new_discs (gint off_x,
           gint off_y,
           gint n_discs)
{
  GeglBuffer *buffer = gegl_buffer_new (GEGL_RECTANGLE (off_x, off_y,
                                                        WIDTH, HEIGHT),
                                        babl_format ("R'G'B'A u8"));
  guchar     *pixels = g_new (guchar, WIDTH * HEIGHT * 4);

  for (gint y = 0; y < HEIGHT; y++)
    for (gint x = 0; x < WIDTH; x++)
      {
        guchar   *p      = pixels + 4 * (y * WIDTH + x);
        gboolean  inside = ((n_discs > 0 && hypot (x - 180, y - 200) < 90) ||
                            (n_discs > 1 && hypot (x - 450, y - 200) < 90));

        p[0] = inside ? 220 : 40;
        p[1] = inside ? 40  : 160;
        p[2] = 60;
        p[3] = 255;
      }

  gegl_buffer_set (buffer, NULL, 0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  return buffer;
}

static gchar *
get_model (const gchar *name)
{
  return g_build_filename (g_getenv ("GIMP_TESTING_ABS_TOP_SRCDIR"),
                           "app", "tests", "files", name,
                           NULL);
}

static GimpAsync *
start_model (GeglBuffer  *colors,
             GeglBuffer  *guide,
             const gchar *name)
{
  GimpAsync *async;
  gchar     *model;

  if (! gimp_subject_finder_is_supported ())
    {
      g_test_skip ("There is no ONNX Runtime");
      return NULL;
    }

  model = get_model (name);
  async = gimp_subject_finder_find_async (colors, guide, model, FALSE, NULL);
  g_free (model);

  return async;
}

static GimpAsync *
start (GeglBuffer *colors,
       GeglBuffer *guide)
{
  return start_model (colors, guide, "subject-red-things.onnx");
}

static gfloat
get_value (GeglBuffer *mask,
           gint        x,
           gint        y)
{
  gfloat value;

  gegl_buffer_sample (mask, x, y, NULL, &value, babl_format ("Y float"),
                      GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);

  return value;
}

static void
check_whole_image (const gchar *model)
{
  /*  the coordinates of layers may start anywhere  */
  for (gint offset = 0; offset <= 50; offset += 50)
    {
      GeglBuffer              *colors = new_discs (offset, - offset, 1);
      GimpAsync               *async  = start_model (colors, NULL, model);
      const GimpSubjectResult *result;
      gfloat                  *pixels;
      gdouble                  wrong  = 0.0;

      g_object_unref (colors);

      if (! async)
        return;

      gimp_waitable_wait (GIMP_WAITABLE (async));
      result = gimp_async_get_result (async);

      g_assert_cmpint (result->status, ==, GIMP_SUBJECT_FOUND);
      g_assert_cmpint (gegl_buffer_get_x (result->mask), ==, offset);
      g_assert_cmpint (gegl_buffer_get_y (result->mask), ==, - offset);

      pixels = g_new (gfloat, WIDTH * HEIGHT);
      gegl_buffer_get (result->mask, NULL, 1.0, babl_format ("Y float"),
                       pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint y = 0; y < HEIGHT; y++)
        for (gint x = 0; x < WIDTH; x++)
          wrong += fabs (pixels[y * WIDTH + x] -
                         (hypot (x - 180, y - 200) < 90 ? 1.0 : 0.0));
      g_free (pixels);

      /*  A pixel of the input is 9 wide here. Without the detail of the image,
       *  about 1100 pixels are wrong.
       */
      g_test_message ("%g pixels are wrong", wrong);
      g_assert_cmpfloat (wrong, <, 600.0);

      g_object_unref (async);
    }
}

static void
whole_image (void)
{
  check_whole_image ("subject-red-things.onnx");
}

static void
half_precision (void)
{
  check_whole_image ("subject-red-things-half.onnx");
}

/*  A ring with thin spokes, about four times as large as what the network sees,
 *  like a photo and the real model
 */
static void
fine_detail (void)
{
  const gint               size   = 240;
  GeglBuffer              *colors = gegl_buffer_new (GEGL_RECTANGLE (-20, 30,
                                                                     size, size),
                                                     babl_format ("R'G'B'A u8"));
  guchar                  *pixels = g_new (guchar, size * size * 4);
  gfloat                  *truth  = g_new (gfloat, size * size);
  gfloat                  *found  = g_new (gfloat, size * size);
  gchar                   *model;
  gdouble                  wrong[2];

  if (! gimp_subject_finder_is_supported ())
    {
      g_test_skip ("There is no ONNX Runtime");
      g_object_unref (colors);
      g_free (pixels);
      g_free (truth);
      g_free (found);
      return;
    }

  for (gint y = 0; y < size; y++)
    for (gint x = 0; x < size; x++)
      {
        const gdouble  r      = hypot (x - 120, y - 120);
        gboolean       inside = (r > 92 && r < 104) || r < 6;
        guchar        *p      = pixels + 4 * (y * size + x);

        for (gint i = 0; i < 8; i++)
          inside |= r < 96 && fabs ((x - 120) * sin (i * G_PI / 8) -
                                     (y - 120) * cos (i * G_PI / 8)) < 1.5;

        truth[y * size + x] = inside;

        p[0] = inside ? 220 : 40;
        p[1] = inside ? 40  : 160;
        p[2] = 60;
        p[3] = 255;
      }

  gegl_buffer_set (colors, NULL, 0, babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);

  model = get_model ("subject-red-things.onnx");

  for (gint fine = 0; fine < 2; fine++)
    {
      GimpAsync               *async;
      const GimpSubjectResult *result;
      gint                     percent = 0;

      async = gimp_subject_finder_find_async (colors, NULL, model, fine,
                                              &percent);
      gimp_waitable_wait (GIMP_WAITABLE (async));
      result = gimp_async_get_result (async);

      g_assert_cmpint (result->status, ==, GIMP_SUBJECT_FOUND);
      g_assert_true (gegl_rectangle_equal (gegl_buffer_get_extent (result->mask),
                                           gegl_buffer_get_extent (colors)));

      if (fine)
        g_assert_cmpint (percent, >, 50);
      else
        g_assert_cmpint (percent, ==, 0);

      gegl_buffer_get (result->mask, NULL, 1.0, babl_format ("Y float"),
                       found, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      wrong[fine] = 0.0;
      for (gint i = 0; i < size * size; i++)
        wrong[fine] += fabs (found[i] - truth[i]);

      /*  nothing is added far away  */
      g_assert_cmpfloat (found[0], ==, 0.0f);

      g_object_unref (async);
    }

  g_test_message ("%g pixels are wrong, %g with fine detail",
                  wrong[0], wrong[1]);
  g_assert_cmpfloat (wrong[1], <, wrong[0] * 0.85);

  g_object_unref (colors);
  g_free (model);
  g_free (pixels);
  g_free (truth);
  g_free (found);
}

static void
guided (void)
{
  GeglBuffer              *colors = new_discs (0, 0, 2);
  GeglBuffer              *guide  = gegl_buffer_new (GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT),
                                                     babl_format ("Y float"));
  GeglColor               *white  = gegl_color_new ("white");
  GimpAsync               *async;
  const GimpSubjectResult *result;

  gegl_buffer_set_color (guide, GEGL_RECTANGLE (380, 130, 140, 140), white);
  g_object_unref (white);

  async = start (colors, guide);
  g_object_unref (colors);
  g_object_unref (guide);

  if (! async)
    return;

  gimp_waitable_wait (GIMP_WAITABLE (async));
  result = gimp_async_get_result (async);

  g_assert_cmpint (result->status, ==, GIMP_SUBJECT_FOUND);
  g_assert_cmpfloat (get_value (result->mask, 450, 200), >, 0.95);
  g_assert_cmpfloat (get_value (result->mask, 180, 200), <, 0.05);

  g_object_unref (async);
}

/*  The network sees something else than what the user pointed at  */
static void
guided_elsewhere (void)
{
  GeglBuffer              *colors = new_discs (0, 0, 1);
  GeglBuffer              *guide  = gegl_buffer_new (GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT),
                                                     babl_format ("Y float"));
  GeglColor               *white  = gegl_color_new ("white");
  GimpAsync               *async;
  const GimpSubjectResult *result;

  gegl_buffer_set_color (guide, GEGL_RECTANGLE (280, 100, 200, 200), white);
  g_object_unref (white);

  async = start (colors, guide);
  g_object_unref (colors);
  g_object_unref (guide);

  if (! async)
    return;

  gimp_waitable_wait (GIMP_WAITABLE (async));
  result = gimp_async_get_result (async);

  g_assert_cmpint (result->status, ==, GIMP_SUBJECT_NOTHING);
  g_object_unref (async);
}

static void
nothing (void)
{
  GeglBuffer              *colors = new_discs (0, 0, 0);
  GimpAsync               *async  = start (colors, NULL);
  const GimpSubjectResult *result;

  g_object_unref (colors);

  if (! async)
    return;

  gimp_waitable_wait (GIMP_WAITABLE (async));
  result = gimp_async_get_result (async);

  g_assert_cmpint (result->status, ==, GIMP_SUBJECT_NOTHING);
  g_object_unref (async);
}

static void
canceled (void)
{
  GeglBuffer *colors = new_discs (0, 0, 1);
  GimpAsync  *async  = start (colors, NULL);

  g_object_unref (colors);

  if (! async)
    return;

  /*  it may have been faster, but must end in any case  */
  gimp_async_cancel_and_wait (async);
  g_assert_true (gimp_async_is_stopped (async));
  g_object_unref (async);
}

static void
no_model (void)
{
  GeglBuffer              *colors;
  GimpAsync               *async;
  const GimpSubjectResult *result;

  if (! gimp_subject_finder_is_supported ())
    {
      g_test_skip ("There is no ONNX Runtime");
      return;
    }

  colors = new_discs (0, 0, 1);
  async  = gimp_subject_finder_find_async (colors, NULL, "does-not-exist.onnx",
                                           FALSE, NULL);
  g_object_unref (colors);

  gimp_waitable_wait (GIMP_WAITABLE (async));
  result = gimp_async_get_result (async);

  g_assert_cmpint (result->status, ==, GIMP_SUBJECT_FAILED);
  g_assert_nonnull (result->message);
  g_object_unref (async);
}

/*  A soft edge between a red subject and a green background: what is cut out
 *  has to be red, but only if the selection is a matte.
 */
static void
clean_colors (void)
{
  GimpImage   *image     = gimp_image_new (gimp, 200, 100, GIMP_RGB,
                                           GIMP_PRECISION_U8_NON_LINEAR);
  GimpChannel *selection = gimp_image_get_mask (image);
  GeglBuffer  *layer     = gegl_buffer_new (GEGL_RECTANGLE (0, 0, 200, 100),
                                            babl_format ("R'G'B' u8"));
  GeglBuffer  *mask      = gegl_buffer_new (GEGL_RECTANGLE (0, 0, 200, 100),
                                            babl_format ("Y float"));

  for (gint y = 0; y < 100; y++)
    for (gint x = 0; x < 200; x++)
      {
        gfloat a    = CLAMP ((110 - x) / 20.0f, 0.0f, 1.0f);
        guchar p[3] = { 220 * a + 40 * (1 - a), 40 * a + 160 * (1 - a), 60 };

        gegl_buffer_set (layer, GEGL_RECTANGLE (x, y, 1, 1), 0,
                         babl_format ("R'G'B' u8"), p, GEGL_AUTO_ROWSTRIDE);
        gegl_buffer_set (mask, GEGL_RECTANGLE (x, y, 1, 1), 0,
                         babl_format ("Y float"), &a, GEGL_AUTO_ROWSTRIDE);
      }

  gimp_channel_select_buffer (selection, "test", mask, 0, 0,
                              GIMP_CHANNEL_OP_REPLACE, FALSE, 0.0, 0.0);

  for (gint matte = 0; matte < 2; matte++)
    {
      GeglBuffer *cutout = gegl_buffer_new (GEGL_RECTANGLE (0, 0, 110, 100),
                                            babl_format ("R'G'B'A u8"));
      guchar      p[4];

      gegl_buffer_copy (layer, GEGL_RECTANGLE (0, 0, 110, 100), GEGL_ABYSS_NONE,
                        cutout, NULL);

      if (matte)
        gimp_matte_remember (selection, TRUE, NULL, 0, 0);

      gimp_matte_clean_colors (selection, layer, 0, 0, cutout, 0, 0);

      gegl_buffer_sample (cutout, 100, 50, NULL, p, babl_format ("R'G'B'A u8"),
                          GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);
      g_test_message ("matte %d: %d %d %d", matte, p[0], p[1], p[2]);

      if (matte)
        {
          g_assert_cmpint (p[0], >, 195);
          g_assert_cmpint (p[1], <, 60);
        }
      else
        {
          g_assert_cmpint (p[0], <, 140);
          g_assert_cmpint (p[1], >, 90);
        }

      g_object_unref (cutout);
    }

  g_object_unref (layer);
  g_object_unref (mask);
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

  g_test_add_func ("/gimp-subject-finder/whole-image",      whole_image);
  g_test_add_func ("/gimp-subject-finder/half-precision",   half_precision);
  g_test_add_func ("/gimp-subject-finder/fine-detail",      fine_detail);
  g_test_add_func ("/gimp-subject-finder/guided",           guided);
  g_test_add_func ("/gimp-subject-finder/guided-elsewhere", guided_elsewhere);
  g_test_add_func ("/gimp-subject-finder/nothing",          nothing);
  g_test_add_func ("/gimp-subject-finder/canceled",         canceled);
  g_test_add_func ("/gimp-subject-finder/no-model",         no_model);
  g_test_add_func ("/gimp-subject-finder/clean-colors",     clean_colors);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
