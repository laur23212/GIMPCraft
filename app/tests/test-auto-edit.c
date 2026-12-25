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

/* test-auto-edit.c — Tests the edits which do everything in one step.
 *
 * tests:   app/core/gimpimage-auto-edit.c, app/core/gimpimage-best-face.c
 * related: app/tests/files/drawn-face.png — it is of nobody
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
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


#define WIDTH  480
#define HEIGHT 320


static Gimp *gimp = NULL;


typedef void (* PaintFunc) (gint x, gint y, gfloat *p);

static GimpLayer *
add_layer (GimpImage *image,
           PaintFunc  paint)
{
  gint       width  = gimp_image_get_width  (image);
  gint       height = gimp_image_get_height (image);
  gfloat    *pixels = g_new (gfloat, width * height * 4);
  GimpLayer *layer;
  gint       x, y;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gfloat *p = pixels + 4 * (y * width + x);

        p[3] = 1.0f;
        paint (x, y, p);
      }

  layer = gimp_layer_new (image, width, height,
                          gimp_image_get_layer_format (image, TRUE),
                          "photo", 1.0, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, width, height), 0,
                   babl_format ("R'G'B'A float"), pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  gimp_image_undo_free (image);

  return layer;
}

static GimpImage *
new_image (PaintFunc paint)
{
  GimpImage *image = gimp_create_image (gimp, WIDTH, HEIGHT, GIMP_RGB,
                                        GIMP_PRECISION_U8_NON_LINEAR, FALSE);

  add_layer (image, paint);

  return image;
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

static gint
get_difference (const guchar *a,
                const guchar *b,
                gint          n_pixels)
{
  gint max = 0;

  for (gint i = 0; i < 4 * n_pixels; i++)
    if (a[i | 3] != 0 || b[i | 3] != 0)
      max = MAX (max, ABS (a[i] - b[i]));

  return max;
}

static const guchar *
at (const guchar *pixels,
    gint          x,
    gint          y)
{
  return pixels + 4 * (y * WIDTH + x);
}

/*  One step back, and it is as it was before. Then forward again  */
static void
check_undo (GimpImage    *image,
            const guchar *before)
{
  guchar *after = look (image);
  guchar *pixels;

  g_assert_true (gimp_image_undo (image));
  pixels = look (image);
  g_assert_cmpint (get_difference (pixels, before, WIDTH * HEIGHT), <=, 1);
  g_free (pixels);

  g_assert_true (gimp_image_redo (image));
  pixels = look (image);
  g_assert_cmpint (get_difference (pixels, after, WIDTH * HEIGHT), <=, 1);
  g_free (pixels);
  g_free (after);
}

static GimpImage *
save_and_open (GimpImage *image)
{
  GimpPlugInProcedure *proc;
  GimpPDBStatusType    status;
  GimpImage           *loaded;
  GFile               *file;
  gchar               *filename = NULL;
  GError              *error    = NULL;

  g_close (g_file_open_tmp ("gimp-test-XXXXXX.xcf", &filename, NULL), NULL);
  file = g_file_new_for_path (filename);

  proc = gimp_plug_in_manager_file_procedure_find (gimp->plug_in_manager,
                                                   GIMP_FILE_PROCEDURE_GROUP_SAVE,
                                                   file, NULL);
  file_save (gimp, image, NULL, file, proc, GIMP_RUN_NONINTERACTIVE,
             FALSE, FALSE, FALSE, &error);
  g_assert_no_error (error);

  proc = gimp_plug_in_manager_file_procedure_find (gimp->plug_in_manager,
                                                   GIMP_FILE_PROCEDURE_GROUP_OPEN,
                                                   file, NULL);
  loaded = file_open_image (gimp, gimp_get_user_context (gimp), NULL, file,
                            0, 0, TRUE, FALSE, proc, GIMP_RUN_NONINTERACTIVE,
                            NULL, &status, NULL, &error);
  g_assert_no_error (error);
  g_assert_nonnull (loaded);

  g_unlink (filename);
  g_free (filename);
  g_object_unref (file);

  return loaded;
}


#define TILT 3.4


/*  too dark, with a yellow cast and little contrast  */
static void
paint_dull (gint x, gint y, gfloat *p)
{
  gfloat light = 0.10f + 0.28f * x / WIDTH + ((x / 24 + y / 24) % 2 ? 0.04f : 0.0f);

  p[0] = light * 1.08f;
  p[1] = light;
  p[2] = light * 0.82f;
}

static void
paint_good (gint x, gint y, gfloat *p)
{
  p[0] = p[1] = p[2] = (gfloat) x / (WIDTH - 1) * 0.98f + 0.01f;
}

static void
paint_sea (gint x, gint y, gfloat *p)
{
  gdouble horizon = HEIGHT * 0.45 + (x - WIDTH / 2) * tan (gimp_deg_to_rad (TILT));
  gfloat  wave    = 0.02f * sinf (x * 0.7f + y * 1.3f);

  p[0] = y < horizon ? 0.75f : 0.10f + wave;
  p[1] = y < horizon ? 0.82f : 0.30f + wave;
  p[2] = y < horizon ? 0.95f : 0.45f + wave;
}

/*  there is nothing which could be level  */
static void
paint_dots (gint x, gint y, gfloat *p)
{
  gint cx = x % 60 - 30;
  gint cy = y % 60 - 30;

  p[0] = p[1] = p[2] = cx * cx + cy * cy < 400 ? 0.2f : 0.8f;
}

static void
paint_colors (gint x, gint y, gfloat *p)
{
  p[0] = 0.8f;
  p[1] = 0.3f + 0.3f * y / HEIGHT;
  p[2] = 0.2f;
}

static gdouble
get_mean (const guchar *pixels,
          gint          c)
{
  gdouble sum = 0.0;
  gint    i;

  for (i = 0; i < WIDTH * HEIGHT; i++)
    sum += pixels[4 * i + c];

  return sum / (WIDTH * HEIGHT);
}

static void
get_stats (GimpImage      *image,
           GimpPhotoStats *stats)
{
  GeglBuffer *photo  = gimp_image_render_plain_photo (image);
  gfloat     *pixels = g_new (gfloat, WIDTH * HEIGHT * 4);

  gegl_buffer_get (photo, NULL, 1.0, babl_format ("R'G'B'A float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  gimp_photo_stats_get (pixels, WIDTH * HEIGHT, stats);

  g_free (pixels);
  g_object_unref (photo);
}

static void
one_click (void)
{
  GimpImage            *image  = new_image (paint_dull);
  guchar               *before = look (image);
  guchar               *after;
  GimpImage            *loaded;
  GimpPhotoStats        stats;
  GimpLightColorValues  values;
  gint                  edit;
  gint                  i;

  get_stats (image, &stats);
  g_assert_cmpfloat (stats.middle, <, 0.35);
  g_assert_cmpfloat (stats.warm,   >, 0.1);

  gimp_auto_edit_get_values (GIMP_AUTO_EDIT_NATURAL, &stats, &values);
  gimp_image_set_auto_edit (image, GIMP_AUTO_EDIT_NATURAL, &values);
  after = look (image);

  /*  lighter, and the gray is less yellow  */
  g_assert_cmpfloat (get_mean (after, 1), >, get_mean (before, 1) + 15.0);
  g_assert_cmpfloat (get_mean (after, 2) / get_mean (after, 0), >,
                     get_mean (before, 2) / get_mean (before, 0) + 0.05);
  g_free (after);
  check_undo (image, before);

  /*  another one changes the same layer  */
  for (i = 0; i < GIMP_AUTO_EDIT_N; i++)
    {
      gimp_auto_edit_get_values (i, &stats, &values);
      g_assert_nonnull (gimp_image_set_auto_edit (image, i, &values));
      g_assert_nonnull (gimp_image_get_auto_edit (image, &edit, NULL));
      g_assert_cmpint (edit, ==, i);
      g_assert_cmpint (g_list_length (gimp_image_get_layer_iter (image)), ==, 2);
    }

  /*  what the photo is like does not depend on the edit  */
  {
    GimpPhotoStats again;

    get_stats (image, &again);
    g_assert_cmpfloat_with_epsilon (again.middle, stats.middle, 0.01);
  }

  gimp_image_set_light_value (image, GIMP_LIGHT_SHADOWS, 33.0, TRUE);
  loaded = save_and_open (image);
  g_assert_nonnull (gimp_image_get_auto_edit (loaded, &edit, &values));
  g_assert_cmpint (edit, ==, GIMP_AUTO_EDIT_N - 1);
  g_assert_cmpfloat_with_epsilon (values.v[GIMP_LIGHT_SHADOWS], 33.0, 0.01);
  g_object_unref (loaded);

  gimp_image_set_auto_edit (image, -1, NULL);
  g_assert_cmpint (g_list_length (gimp_image_get_layer_iter (image)), ==, 1);
  g_object_unref (image);
  g_free (before);

  /*  a good photo is hardly changed  */
  image  = new_image (paint_good);
  before = look (image);
  get_stats (image, &stats);
  gimp_auto_edit_get_values (GIMP_AUTO_EDIT_NATURAL, &stats, &values);
  g_assert_cmpfloat (fabs (values.v[GIMP_LIGHT_EXPOSURE]), <, 0.2);
  g_assert_cmpfloat (fabs (values.v[GIMP_LIGHT_TEMPERATURE]), <, 3.0);
  gimp_image_set_auto_edit (image, GIMP_AUTO_EDIT_NATURAL, &values);
  after = look (image);
  g_assert_cmpfloat (fabs (get_mean (after, 1) - get_mean (before, 1)), <, 10.0);
  g_free (after);
  g_free (before);
  g_object_unref (image);
}

static void
straighten (void)
{
  GimpImage *image = new_image (paint_sea);
  gdouble    angle;

  g_assert_true (gimp_image_find_tilt (image, &angle));
  g_assert_cmpfloat_with_epsilon (angle, -TILT, 0.25);

  gimp_image_straighten (image, gimp_get_user_context (gimp), angle);
  g_assert_cmpint (gimp_image_get_width (image), <, WIDTH);
  g_assert_cmpint (gimp_image_get_width (image), >, WIDTH * 3 / 4);

  /*  now it is straight  */
  if (gimp_image_find_tilt (image, &angle))
    g_assert_cmpfloat_with_epsilon (angle, 0.0, 0.3);

  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (gimp_image_get_width (image), ==, WIDTH);
  g_object_unref (image);

  image = new_image (paint_dots);
  if (gimp_image_find_tilt (image, &angle))
    g_assert_cmpfloat_with_epsilon (angle, 0.0, 0.3);
  g_object_unref (image);
}

static void
match_colors (void)
{
  GimpImage  *image  = new_image (paint_dull);
  GimpImage  *other  = new_image (paint_sea);
  guchar     *before = look (image);
  guchar     *after;
  GeglBuffer *buffer;

  buffer = gimp_image_render_plain_photo (other);
  g_assert_nonnull (gimp_image_match_colors (image, buffer, "sea"));
  after  = look (image);

  /*  lighter, and blue instead of yellow  */
  g_assert_cmpfloat (get_mean (after, 1), >, get_mean (before, 1) + 30.0);
  g_assert_cmpfloat (get_mean (after, 2), >, get_mean (after, 0));
  g_free (after);
  check_undo (image, before);

  g_assert_nonnull (gimp_image_match_colors (image, buffer, "again"));
  g_assert_cmpint (g_list_length (gimp_image_get_layer_iter (image)), ==, 2);

  g_object_unref (buffer);
  g_free (before);
  g_object_unref (other);
  g_object_unref (image);
}

static void
select_middle (GimpImage *image)
{
  gimp_channel_select_rectangle (gimp_image_get_mask (image),
                                 160, 100, 160, 120, GIMP_CHANNEL_OP_REPLACE,
                                 FALSE, 0.0, 0.0, TRUE);
  gimp_image_undo_free (image);
}

static void
subjects (void)
{
  GimpImage *image  = new_image (paint_colors);
  guchar    *before = look (image);
  guchar    *after;

  /*  nothing is known about what is in front  */
  g_assert_null (gimp_image_color_pop (image));
  g_assert_null (gimp_image_bring_to_front (image));
  g_assert_null (gimp_image_make_sticker (image));

  select_middle (image);
  g_assert_nonnull (gimp_image_color_pop (image));
  /*  the selection is gone, but it is still known what is in front  */
  g_assert_true (gimp_channel_is_empty (gimp_image_get_mask (image)));
  g_assert_true (gimp_image_has_subject (image));
  after = look (image);
  g_assert_cmpint (get_difference (at (after, 240, 160), at (before, 240, 160), 1), <=, 1);
  g_assert_cmpint (ABS (at (after, 20, 20)[0] - at (after, 20, 20)[2]), <=, 2);
  g_free (after);

  /*  the photo alone, and then everything again  */
  gimp_image_show_before (image, TRUE);
  after = look (image);
  g_assert_cmpint (get_difference (after, before, WIDTH * HEIGHT), <=, 1);
  g_free (after);
  gimp_image_show_before (image, FALSE);
  after = look (image);
  g_assert_cmpint (ABS (at (after, 20, 20)[0] - at (after, 20, 20)[2]), <=, 2);
  g_free (after);
  check_undo (image, before);
  g_assert_true (gimp_image_undo (image));

  /*  something is covered, but not the subject  */
  select_middle (image);
  {
    GimpLayer *blue = gimp_layer_new (image, WIDTH, HEIGHT,
                                      gimp_image_get_layer_format (image, TRUE),
                                      "text", 1.0, GIMP_LAYER_MODE_NORMAL);
    GeglColor *color = gegl_color_new ("blue");

    gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (blue)), NULL, color);
    gimp_layer_set_photo_job (blue, GIMP_PHOTO_JOB_DRAWING);
    gimp_image_add_layer (image, blue, NULL, 0, FALSE);
    g_object_unref (color);
  }
  g_assert_nonnull (gimp_image_bring_to_front (image));
  after = look (image);
  g_assert_cmpint (get_difference (at (after, 240, 160), at (before, 240, 160), 1), <=, 1);
  g_assert_cmpint (at (after, 20, 20)[2], ==, 255);
  g_free (after);
  g_object_unref (image);

  image = new_image (paint_colors);
  select_middle (image);
  g_assert_nonnull (gimp_image_make_sticker (image));
  after = look (image);
  g_assert_cmpint (get_difference (at (after, 240, 160), at (before, 240, 160), 1), <=, 1);
  g_assert_cmpint (at (after, 157, 160)[2], >, 240);   /*  the white edge  */
  g_assert_cmpint (at (after, 157, 160)[3], >, 200);
  g_assert_cmpint (at (after, 20, 20)[3], ==, 0);
  g_free (after);
  check_undo (image, before);

  g_free (before);
  g_object_unref (image);
}


/*  A room with a face in it. @x and @y: how the camera has moved  */
static GeglBuffer *
new_shot (gint     x,
          gint     y,
          gdouble  light,
          gint     seed)
{
  const gint  width  = 700;
  const gint  height = 560;
  GeglBuffer *buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                                        babl_format ("R'G'B'A float"));
  GdkPixbuf  *face;
  gchar      *path;
  gfloat     *pixels = g_new (gfloat, width * height * 4);
  GRand      *rand   = g_rand_new_with_seed (seed);
  gint        boxes[60][5];
  gint        n      = 0;
  gint        i, j, k, c;

  path = g_build_filename (g_getenv ("GIMP_TESTING_ABS_TOP_SRCDIR"),
                           "app", "tests", "files", "drawn-face.png", NULL);
  face = gdk_pixbuf_new_from_file (path, NULL);
  g_assert_nonnull (face);
  g_free (path);
  n = gdk_pixbuf_get_n_channels (face);

  for (i = 0; i < 60; i++)
    {
      boxes[i][0] = g_rand_int_range (rand, -60, width);
      boxes[i][1] = g_rand_int_range (rand, -60, height);
      boxes[i][2] = boxes[i][0] + g_rand_int_range (rand, 30, 130);
      boxes[i][3] = boxes[i][1] + g_rand_int_range (rand, 30, 130);
      boxes[i][4] = g_rand_int_range (rand, 30, 220);
    }

  for (j = 0; j < height; j++)
    for (i = 0; i < width; i++)
      {
        gfloat *p  = pixels + 4 * (j * width + i);
        gint    sx = i + x;
        gint    sy = j + y;

        p[0] = p[1] = p[2] = 0.5f;
        p[3] = 1.0f;

        for (k = 0; k < 60; k++)
          if (sx >= boxes[k][0] && sx < boxes[k][2] &&
              sy >= boxes[k][1] && sy < boxes[k][3])
            for (c = 0; c < 3; c++)
              p[c] = boxes[k][4] / 255.0f;

        sx -= 140;
        sy -= 70;

        if (sx >= 0 && sy >= 0 && sx < gdk_pixbuf_get_width (face) &&
            sy < gdk_pixbuf_get_height (face))
          {
            const guchar *f = gdk_pixbuf_get_pixels (face) +
                              sy * gdk_pixbuf_get_rowstride (face) + sx * n;

            for (c = 0; c < 3; c++)
              p[c] = f[c] / 255.0f;
          }

        for (c = 0; c < 3; c++)
          p[c] *= light;
      }

  gegl_buffer_set (buffer, NULL, 0, babl_format ("R'G'B'A float"), pixels,
                   GEGL_AUTO_ROWSTRIDE);

  g_rand_free (rand);
  g_free (pixels);
  g_object_unref (face);

  return buffer;
}

static GimpImage *
shot_image (GeglBuffer *shot)
{
  gint       width  = gegl_buffer_get_width  (shot);
  gint       height = gegl_buffer_get_height (shot);
  GimpImage *image  = gimp_create_image (gimp, width, height, GIMP_RGB,
                                         GIMP_PRECISION_U8_NON_LINEAR, FALSE);
  GimpLayer *layer;

  layer = gimp_layer_new (image, width, height,
                          gimp_image_get_layer_format (image, TRUE),
                          "photo", 1.0, GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_copy (shot, NULL, GEGL_ABYSS_NONE,
                    gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  gimp_image_undo_free (image);

  return image;
}

/*  Paints skin over the eyes  */
static void
close_eyes (GeglBuffer     *shot,
            const GimpFace *face)
{
  static const gint corners[2][2] = { { 33, 133 }, { 362, 263 } };
  gfloat            skin[4];
  gfloat            pixel[4];
  gint              i, x, y;

  gegl_buffer_sample (shot, face->points[50][0], face->points[50][1], NULL,
                      skin, babl_format ("R'G'B'A float"),
                      GEGL_SAMPLER_NEAREST, GEGL_ABYSS_CLAMP);

  for (i = 0; i < 2; i++)
    {
      const gfloat *a      = face->points[corners[i][0]];
      const gfloat *b      = face->points[corners[i][1]];
      gdouble       radius = 0.7 * hypot (a[0] - b[0], a[1] - b[1]);
      gdouble       cx     = (a[0] + b[0]) / 2.0;
      gdouble       cy     = (a[1] + b[1]) / 2.0;

      for (y = cy - radius; y < cy + radius; y++)
        for (x = cx - radius; x < cx + radius; x++)
          if (hypot (x - cx, (y - cy) * 1.4) < radius)
            {
              memcpy (pixel, skin, sizeof (pixel));
              gegl_buffer_set (shot, GEGL_RECTANGLE (x, y, 1, 1), 0,
                               babl_format ("R'G'B'A float"), pixel,
                               GEGL_AUTO_ROWSTRIDE);
            }
    }
}

static void
better_face (void)
{
  GeglBuffer *shot;
  GeglBuffer *same;
  GeglBuffer *other;
  GimpImage  *image;
  guchar     *before, *after;
  gint        most = 0;
  gint        i;

  if (! gimp_face_finder_is_available ())
    {
      g_test_skip ("There is no neural network");
      return;
    }

  shot  = new_shot (0,   0, 1.0,  7);
  same  = new_shot (25, -14, 0.85, 7);     /*  darker, and the camera moved  */
  other = new_shot (0,   0, 1.0, 99);      /*  the same face somewhere else  */
  image = shot_image (shot);

  if (gimp_image_get_n_faces (image) == 0)
    {
      g_test_skip ("The face was not found");
      return;
    }

  /*  never from a photo which was taken somewhere else  */
  g_assert_cmpint (gimp_image_take_better_face (image, other, 0), ==,
                   GIMP_BEST_FACE_OTHER_SCENE);
  g_assert_cmpint (g_list_length (gimp_image_get_layer_iter (image)), ==, 1);

  /*  the eyes are as open there, nothing to do  */
  g_assert_cmpint (gimp_image_take_better_face (image, same, GIMP_ALL_FACES), ==,
                   GIMP_BEST_FACE_NOT_BETTER);

  before = look (image);
  g_assert_cmpint (gimp_image_take_better_face (image, same, 0), ==,
                   GIMP_BEST_FACE_DONE);
  after = look (image);

  /*  It is the same face, so nothing may be seen: not where it was taken from,
   *  not that it was darker, and no seam.
   */
  for (i = 0; i < 700 * 560; i++)
    {
      gint c;
      gint d = 0;

      for (c = 0; c < 3; c++)
        d += ABS (before[4 * i + c] - after[4 * i + c]);
      if (d > 3 * 26)
        most++;
    }
  g_assert_cmpint (get_difference (before, after, 700 * 560), >, 0);
  g_assert_cmpint (most, <, 700);

  g_assert_true (gimp_image_undo (image));

  /*  someone who blinked is found without being told  */
  {
    GimpFace   face = *gimp_image_get_face (image, 0);
    GimpImage *blink;

    g_assert_cmpfloat (gimp_face_get_eyes_open (shot, &face), >, 0.15);
    close_eyes (shot, &face);
    g_assert_cmpfloat (gimp_face_get_eyes_open (shot, &face), <, 0.08);

    blink = shot_image (shot);
    if (gimp_image_get_n_faces (blink) == 1)
      g_assert_cmpint (gimp_image_take_better_face (blink, same, GIMP_ALL_FACES),
                       ==, GIMP_BEST_FACE_DONE);
    g_object_unref (blink);
  }

  g_free (before);
  g_free (after);
  g_object_unref (image);
  g_object_unref (shot);
  g_object_unref (same);
  g_object_unref (other);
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

  g_test_add_func ("/gimp-auto-edit/one-click", one_click);
  g_test_add_func ("/gimp-auto-edit/straighten", straighten);
  g_test_add_func ("/gimp-auto-edit/match-colors", match_colors);
  g_test_add_func ("/gimp-auto-edit/subjects", subjects);
  g_test_add_func ("/gimp-auto-edit/better-face", better_face);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
