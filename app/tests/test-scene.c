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

/* test-scene.c — Clones, a flash at night, a fisheye lens and ghosts.
 *
 * exports: a test program
 * used_by: meson test
 * related: app/core/gimpimage-scene.c
 * rules:   the person is a red box with a green head, on a light blue picture
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | scene effects | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpadjustmentlayer.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpgrouplayer.h"
#include "core/gimpimage.h"
#include "core/gimpfacefinder.h"
#include "core/gimpimage-auto-edit.h"
#include "core/gimpimage-best-face.h"
#include "core/gimpimage-faces.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-scale.h"
#include "core/gimpimage-scene.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimplayermask.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"

#include "file/file-open.h"
#include "file/file-save.h"

#include "plug-in/gimppluginmanager-file.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  600
#define HEIGHT 300


static Gimp *gimp = NULL;


static GimpImage *
new_image (void)
{
  GimpImage *image  = gimp_create_image (gimp, WIDTH, HEIGHT, GIMP_RGB,
                                         GIMP_PRECISION_U8_NON_LINEAR, FALSE);
  GimpLayer *layer  = gimp_layer_new (image, WIDTH, HEIGHT,
                                      gimp_image_get_layer_format (image, TRUE),
                                      "photo", 1.0, GIMP_LAYER_MODE_NORMAL);
  GeglBuffer *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  const struct { const gchar *color; GeglRectangle rect; } boxes[] =
  {
    { "#a0c0f0", {   0,   0, WIDTH, HEIGHT } },
    { "#c02020", { 260,  80,    80,    200 } },
    { "#20c020", { 280,  60,    40,     40 } }
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (boxes); i++)
    {
      GeglColor *color = gegl_color_new (boxes[i].color);

      gegl_buffer_set_color (buffer, &boxes[i].rect, color);
      g_object_unref (color);
    }

  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  gimp_image_undo_free (image);

  return image;
}

static void
select_person (GimpImage *image)
{
  gimp_channel_select_rectangle (gimp_image_get_mask (image), 260, 80, 80, 200,
                                 GIMP_CHANNEL_OP_REPLACE, FALSE, 0.0, 0.0, TRUE);
  gimp_channel_select_rectangle (gimp_image_get_mask (image), 280, 60, 40, 40,
                                 GIMP_CHANNEL_OP_ADD, FALSE, 0.0, 0.0, TRUE);
}

static guchar *
look (GimpImage *image)
{
  GimpProjection *projection = gimp_image_get_projection (image);
  gint            width      = gimp_image_get_width  (image);
  gint            height     = gimp_image_get_height (image);
  guchar         *pixels     = g_new0 (guchar, width * height * 4);

  gimp_pickable_flush (GIMP_PICKABLE (projection));
  gegl_buffer_get (gimp_pickable_get_buffer (GIMP_PICKABLE (projection)),
                   GEGL_RECTANGLE (0, 0, width, height), 1.0,
                   babl_format ("R'G'B'A u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  return pixels;
}

static const guchar *
at (const guchar *pixels,
    gint          x,
    gint          y)
{
  return pixels + 4 * (y * WIDTH + x);
}

static gint
get_difference (const guchar *a,
                const guchar *b)
{
  gint most = 0;
  gint i;

  for (i = 0; i < WIDTH * HEIGHT * 4; i++)
    most = MAX (most, ABS (a[i] - b[i]));

  return most;
}

static gint
count_jobs (GimpImage   *image,
            const gchar *job)
{
  GList *list;
  gint   n = 0;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    n += gimp_layer_has_photo_job (list->data, job);

  return n;
}

/*  Undo takes back all of it at once  */
static void
check_undo (GimpImage    *image,
            const guchar *before)
{
  guchar *after;

  g_assert_true (gimp_image_undo (image));
  after = look (image);
  g_assert_cmpint (get_difference (after, before), <=, 1);
  g_assert_cmpint (g_list_length (gimp_image_get_layer_iter (image)), ==, 1);
  g_free (after);
}

static gboolean
is_red (const guchar *p)
{
  return p[0] > 150 && p[1] < 80 && p[2] < 80;
}

static void
clones (void)
{
  GimpImage *image  = new_image ();
  guchar    *before = look (image);
  guchar    *after;
  gboolean   last   = FALSE;
  gint       n, x, people = 0;

  /*  nobody is known yet  */
  g_assert_null (gimp_image_set_scene (image, GIMP_SCENE_CLONES));

  select_person (image);
  g_assert_nonnull (gimp_image_set_scene (image, GIMP_SCENE_CLONES));
  n = count_jobs (image, GIMP_PHOTO_JOB_CLONE);
  g_assert_cmpint (n, >=, 4);

  after = look (image);

  /*  the person is where it was, with others on both sides, and the sky is not
   *  changed
   */
  g_assert_true (is_red (at (after, 300, 200)));
  g_assert_cmpint (ABS (at (after, 300, 70)[1] - 0xc0), <=, 2);
  g_assert_true (is_red (at (after, 240, 200)));
  g_assert_true (is_red (at (after, 360, 200)));
  g_assert_cmpint (ABS (at (after, 300, 20)[2] - 0xf0), <=, 2);

  /*  each one has a head, those who are farther away are smaller  */
  for (x = 0; x < WIDTH; x++)
    {
      gboolean head = FALSE;
      gint     y;

      for (y = 60; y < 125; y++)
        head = head || at (after, x, y)[1] > at (after, x, y)[2] + 60;

      people += head && ! last;
      last    = head;
    }
  g_assert_cmpint (people, ==, n + 1);

  /*  again is not twice  */
  g_assert_nonnull (gimp_image_set_scene (image, GIMP_SCENE_CLONES));
  g_assert_cmpint (count_jobs (image, GIMP_PHOTO_JOB_CLONE), ==, n);
  g_assert_cmpint (count_jobs (image, GIMP_PHOTO_JOB_FRONT), ==, 1);
  g_free (after);

  g_assert_true (gimp_image_undo (image));

  /*  ghosts instead of the clones  */
  g_assert_nonnull (gimp_image_set_scene (image, GIMP_SCENE_PHANTOM));
  g_assert_cmpint (count_jobs (image, GIMP_PHOTO_JOB_CLONE), ==, 0);
  g_assert_cmpint (count_jobs (image, GIMP_PHOTO_JOB_PHANTOM), >=, 4);
  g_assert_true (gimp_image_undo (image));
  check_undo (image, before);

  /*  somebody who is as large as the photo  */
  gimp_channel_all (gimp_image_get_mask (image), TRUE);
  g_assert_null (gimp_image_set_scene (image, GIMP_SCENE_CLONES));
  g_assert_null (gimp_image_set_scene (image, GIMP_SCENE_PHANTOM));
  g_assert_cmpint (g_list_length (gimp_image_get_layer_iter (image)), ==, 1);

  g_free (before);
  g_object_unref (image);
}

static void
night (void)
{
  GimpImage *image  = new_image ();
  guchar    *before = look (image);
  guchar    *after;

  select_person (image);
  g_assert_nonnull (gimp_image_set_scene (image, GIMP_SCENE_NIGHT_FLASH));
  after = look (image);

  g_assert_cmpint (at (after, 20, 20)[0], <, 60);
  g_assert_cmpint (at (after, 20, 20)[2], <, 80);
  g_assert_cmpint (at (after, 300, 200)[0], >=, at (before, 300, 200)[0]);
  g_free (after);

  /*  the clones are in the same flash, and the gaps between them are dark  */
  g_assert_nonnull (gimp_image_set_scene (image, GIMP_SCENE_CLONES));
  g_assert_cmpint (count_jobs (image, GIMP_PHOTO_JOB_NIGHT), ==, 2);
  after = look (image);
  g_assert_cmpint (at (after, 240, 200)[0], >, 150);
  g_assert_cmpint (ABS (at (after, 240, 200)[0] - at (after, 300, 200)[0]), <=, 12);
  g_assert_cmpint (at (after, 300, 20)[2], <, 90);
  g_free (after);

  g_assert_true (gimp_image_undo (image));
  check_undo (image, before);

  g_free (before);
  g_object_unref (image);
}

static void
fisheye (void)
{
  GimpImage *image  = new_image ();
  guchar    *before = look (image);
  guchar    *after;
  gint       x, y, wide = 0, high = 0;

  g_assert_nonnull (gimp_image_set_scene (image, GIMP_SCENE_FISHEYE));
  after = look (image);

  /*  black corners, and what is in the middle is larger  */
  g_assert_cmpint (at (after, 1, 1)[2], <, 5);
  g_assert_cmpint (at (after, 1, 1)[3], ==, 255);
  for (x = 0; x < WIDTH; x++)
    wide += is_red (at (after, x, 160));
  /*  also the feet are in it  */
  for (y = 0; y < HEIGHT; y++)
    high += is_red (at (after, WIDTH / 2, y));
  g_assert_cmpint (high, >, 150);
  g_assert_false (is_red (at (after, WIDTH / 2, HEIGHT - 1)));
  g_assert_cmpint (wide, >, 95);
  g_free (after);

  /*  what comes later is below it  */
  select_person (image);
  g_assert_nonnull (gimp_image_set_scene (image, GIMP_SCENE_PHANTOM));
  g_assert_true (gimp_layer_has_photo_job (gimp_image_get_layer_iter (image)->data,
                                           GIMP_PHOTO_JOB_FISHEYE));
  g_assert_cmpint (count_jobs (image, GIMP_PHOTO_JOB_FISHEYE), ==, 1);

  g_assert_true (gimp_image_undo (image));
  while (gimp_channel_is_empty (gimp_image_get_mask (image)) == FALSE)
    g_assert_true (gimp_image_undo (image));
  check_undo (image, before);

  g_free (before);
  g_object_unref (image);
}

static void
ghosts (void)
{
  GimpImage *image  = new_image ();
  guchar    *before = look (image);
  guchar    *after;

  select_person (image);
  g_assert_nonnull (gimp_image_set_scene (image, GIMP_SCENE_PHANTOM));
  g_assert_cmpint (count_jobs (image, GIMP_PHOTO_JOB_PHANTOM), >=, 4);
  after = look (image);

  /*  the person stays sharp, the others can be seen through  */
  g_assert_true (is_red (at (after, 300, 200)));
  g_assert_cmpint (ABS (at (after, 300, 200)[0] - at (before, 300, 200)[0]), <=, 2);
  g_assert_cmpint (at (after, 235, 150)[2], <, 210);
  g_assert_cmpint (at (after, 235, 150)[2], >, 60);
  g_free (after);
  check_undo (image, before);

  g_free (before);
  g_object_unref (image);
}

/*  A large photo, without waiting long  */
static void
is_fast (void)
{
  GimpImage *image = new_image ();
  GTimer    *timer;
  gint       i;
  static const gchar *names[] = { "clones", "night", "fisheye", "ghosts" };

  gimp_image_scale (image, 6000, 3000, GIMP_INTERPOLATION_NONE, NULL);

  for (i = 0; i <= GIMP_SCENE_PHANTOM; i++)
    {
      gimp_channel_select_rectangle (gimp_image_get_mask (image), 2600, 600, 800, 2200,
                                     GIMP_CHANNEL_OP_REPLACE, FALSE, 0.0, 0.0, TRUE);
      timer = g_timer_new ();
      g_assert_nonnull (gimp_image_set_scene (image, i));
      g_test_message ("%s: %.2f s", names[i], g_timer_elapsed (timer, NULL));
      g_assert_cmpfloat (g_timer_elapsed (timer, NULL), <, 15.0);
      g_timer_destroy (timer);
      g_assert_true (gimp_image_undo (image));
    }

  g_object_unref (image);
}

int
main (int    argc,
      char **argv)
{
  gint result;

  g_test_init (&argc, &argv, NULL);

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_SRCDIR",
                                       "app/tests/gimpdir");

  gimp = gimp_init_for_testing ();

  g_test_add_func ("/gimp-scene/clones", clones);
  g_test_add_func ("/gimp-scene/night", night);
  g_test_add_func ("/gimp-scene/fisheye", fisheye);
  g_test_add_func ("/gimp-scene/ghosts", ghosts);
  g_test_add_func ("/gimp-scene/is-fast", is_fast);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
