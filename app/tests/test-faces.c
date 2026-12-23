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

/* test-faces.c — Tests how faces are found and what happens to them.
 *
 * tests:   app/core/gimpfacefinder.cc, app/core/gimpfaceeffects.c,
 *          app/core/gimpimage-faces.c
 * related: app/tests/files/drawn-face.png — it is of nobody
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | face effects | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpfacefinder.h"
#include "core/gimpimage.h"
#include "core/gimpimage-crop.h"
#include "core/gimpimage-faces.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer-new.h"
#include "core/gimplayer.h"
#include "core/gimplayermask.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"
#include "core/gimpundostack.h"

#include "operations/gimpportrait.h"

#include "file/file-open.h"
#include "file/file-save.h"

#include "plug-in/gimppluginmanager-file.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define SIZE 420


static Gimp *gimp = NULL;


/*  @blocks: as if it was enlarged from a tiny photo  */
static GimpImage *
new_photo (gint n_faces,
           gint blocks)
{
  GimpImage *image = gimp_create_image (gimp, SIZE * n_faces, SIZE, GIMP_RGB,
                                        GIMP_PRECISION_U8_NON_LINEAR, FALSE);
  GimpLayer *layer;
  GdkPixbuf *face;
  gchar     *path;
  gint       i;

  path = g_build_filename (g_getenv ("GIMP_TESTING_ABS_TOP_SRCDIR"),
                           "app", "tests", "files", "drawn-face.png", NULL);
  face = gdk_pixbuf_new_from_file (path, NULL);
  g_assert_nonnull (face);
  g_free (path);

  if (blocks > 1)
    {
      GdkPixbuf *small = gdk_pixbuf_scale_simple (face, SIZE / blocks, SIZE / blocks,
                                                  GDK_INTERP_BILINEAR);

      g_object_unref (face);
      face = gdk_pixbuf_scale_simple (small, SIZE, SIZE, GDK_INTERP_NEAREST);
      g_object_unref (small);
    }

  layer = gimp_layer_new (image, SIZE * n_faces, SIZE,
                          gimp_image_get_layer_format (image, TRUE),
                          "photo", 1.0, GIMP_LAYER_MODE_NORMAL);
  for (i = 0; i < n_faces; i++)
    gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                     GEGL_RECTANGLE (i * SIZE, 0, SIZE, SIZE), 0,
                     babl_format (gdk_pixbuf_get_has_alpha (face) ?
                                  "R'G'B'A u8" : "R'G'B' u8"),
                     gdk_pixbuf_get_pixels (face),
                     gdk_pixbuf_get_rowstride (face));
  g_object_unref (face);

  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  gimp_image_undo_free (image);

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

/*  Pixels which are clearly different, in some of the columns  */
static gint
count_changed (GimpImage    *image,
               const guchar *before,
               gint          x1,
               gint          x2)
{
  guchar *now   = look (image);
  gint    width = gimp_image_get_width (image);
  gint    n     = 0;
  gint    x, y;

  for (y = 0; y < gimp_image_get_height (image); y++)
    for (x = x1; x < x2; x++)
      {
        const guchar *a = now    + 4 * (y * width + x);
        const guchar *b = before + 4 * (y * width + x);

        n += (ABS (a[0] - b[0]) + ABS (a[1] - b[1]) + ABS (a[2] - b[2])) > 24;
      }

  g_free (now);

  return n;
}

static gint
count_steps (GimpImage *image)
{
  gint n = 0;

  while (gimp_undo_stack_peek (gimp_image_get_undo_stack (image)))
    {
      gimp_image_undo (image);
      n++;
    }

  return n;
}

static void
wait_for (gint milliseconds)
{
  gint64 end = g_get_monotonic_time () + milliseconds * 1000;

  while (g_get_monotonic_time () < end)
    {
      g_main_context_iteration (NULL, FALSE);
      g_usleep (2000);
    }
}

static gboolean
is_missing (void)
{
  if (gimp_face_finder_is_available ())
    return FALSE;

  g_test_skip ("There is no ONNX Runtime");
  return TRUE;
}

static void
find (void)
{
  gint blocks;

  if (is_missing ())
    return;

  for (blocks = 1; blocks <= 7; blocks += 3)
    {
      GimpImage      *image = new_photo (2, blocks);
      const GimpFace *face;
      gint            i;

      g_assert_cmpint (gimp_image_get_n_faces (image), ==, 2);

      for (i = 0; i < 2; i++)
        {
          face = gimp_image_get_face (image, i);

          /*  the eyes and the chin of the drawing  */
          g_assert_cmpfloat (fabs (face->iris[0][0] - (i * SIZE + 172)), <, 9);
          g_assert_cmpfloat (fabs (face->iris[1][0] - (i * SIZE + 248)), <, 9);
          g_assert_cmpfloat (fabs (face->iris[0][1] - 185), <, 9);
          g_assert_cmpfloat (fabs (face->points[152][1] - 327), <, 20);
        }

      g_object_unref (image);
    }
}

static void
effects (void)
{
  GimpContext *context = gimp_get_user_context (gimp);
  GimpImage   *image;
  GimpLayer   *photo;
  guchar      *before;
  guchar      *after;
  gint         e;

  if (is_missing ())
    return;

  image  = new_photo (2, 1);
  photo  = gimp_image_get_photo (image);
  before = look (image);

  for (e = 0; e < GIMP_FACE_N_EFFECTS; e++)
    {
      gimp_image_set_face_effect (image, context, 1, e, 1.0, TRUE, FALSE);

      /*  only the right one, but that visibly  */
      g_assert_cmpint (count_changed (image, before, SIZE, 2 * SIZE), >, 60);
      g_assert_cmpint (count_changed (image, before, 0, SIZE / 2), ==, 0);
      g_assert_cmpfloat (gimp_image_get_face_effect (image, 1, e), ==, 1.0);
      g_assert_cmpfloat (gimp_image_get_face_effect (image, 0, e), ==, 0.0);

      gimp_image_set_face_effect (image, context, 1, e, 0.0, TRUE, FALSE);
      g_assert_cmpint (count_changed (image, before, 0, 2 * SIZE), ==, 0);
    }

  g_assert_cmpint (g_list_length (gimp_image_get_layer_iter (image)), ==, 2);
  g_assert_true (gimp_image_get_photo (image) == photo);
  g_assert_true (gimp_image_get_selected_layers (image)->data == photo);
  gimp_image_undo_free (image);

  /*  a slider that is dragged is one step  */
  for (e = 0; e <= 10; e++)
    gimp_image_set_face_effect (image, context, GIMP_ALL_FACES,
                                GIMP_FACE_NOSE_LENGTH, e / 10.0, e == 0, TRUE);
  gimp_image_finish_face_effects (image);
  after = look (image);
  g_assert_cmpint (count_changed (image, before, 0, SIZE), >, 60);
  g_assert_cmpint (count_changed (image, before, SIZE, 2 * SIZE), >, 60);

  g_assert_cmpint (count_steps (image), ==, 1);
  g_assert_cmpint (count_changed (image, before, 0, 2 * SIZE), ==, 0);
  g_assert_cmpfloat (gimp_image_get_face_effect (image, 0, GIMP_FACE_NOSE_LENGTH),
                     ==, 0.0);

  g_assert_true (gimp_image_redo (image));
  g_assert_cmpint (count_changed (image, after, 0, 2 * SIZE), ==, 0);
  g_assert_cmpfloat (gimp_image_get_face_effect (image, 0, GIMP_FACE_NOSE_LENGTH),
                     ==, 1.0);

  /*  the effects do not add up  */
  gimp_image_set_face_effect (image, context, GIMP_ALL_FACES,
                              GIMP_FACE_NOSE_LENGTH, 0.3, TRUE, FALSE);
  gimp_image_set_face_effect (image, context, GIMP_ALL_FACES,
                              GIMP_FACE_NOSE_LENGTH, 1.0, TRUE, FALSE);
  g_assert_cmpint (count_changed (image, after, 0, 2 * SIZE), ==, 0);

  gimp_image_clear_face_effects (image, context, GIMP_ALL_FACES);
  g_assert_cmpint (count_changed (image, before, 0, 2 * SIZE), ==, 0);

  g_free (before);
  g_free (after);
  g_object_unref (image);
}

static void
previews (void)
{
  GimpImage *image;
  GdkPixbuf *plain;
  gint       e;

  if (is_missing ())
    return;

  image = new_photo (1, 4);

  for (e = 0; e < GIMP_FACE_N_EFFECTS; e++)
    {
      GdkPixbuf *preview;
      gint       n = 0;
      gint       i;

      plain   = gimp_image_get_face_preview (image, 0, e, 0.0, 84);
      preview = gimp_image_get_face_preview (image, 0, e, 0.8, 84);

      for (i = 0; i < 84 * gdk_pixbuf_get_rowstride (plain) - 4; i++)
        n += ABS (gdk_pixbuf_get_pixels (plain)[i] -
                  gdk_pixbuf_get_pixels (preview)[i]) > 10;

      g_assert_cmpint (n, >, 20);
      g_object_unref (plain);
      g_object_unref (preview);
    }

  g_assert_null (gimp_image_get_face_preview (image, 1, 0, 1.0, 84));
  g_object_unref (image);
}

static void
changes_below (void)
{
  GimpContext *context = gimp_get_user_context (gimp);
  GimpImage   *image;
  GeglBuffer  *buffer;
  GeglColor   *color;
  const GimpFace *face;
  guchar      *after;
  guchar      *later;

  if (is_missing ())
    return;

  image = new_photo (1, 1);
  gimp_image_set_faces_live (image, TRUE);
  gimp_image_set_face_effect (image, context, 0, GIMP_FACE_WIDTH, 1.0, TRUE, FALSE);
  after = look (image);

  /*  nothing happens again and again  */
  face = gimp_image_get_face (image, 0);
  wait_for (700);
  g_assert_true (face == gimp_image_get_face (image, 0));

  /*  a spot on the cheek, below the effects, is also seen above  */
  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_photo (image)));
  color  = gegl_color_new ("#2040ff");
  gegl_buffer_set_color (buffer, GEGL_RECTANGLE (150, 230, 16, 16), color);
  g_object_unref (color);
  gimp_drawable_update (GIMP_DRAWABLE (gimp_image_get_photo (image)),
                        150, 230, 16, 16);
  g_assert_cmpint (count_changed (image, after, 0, SIZE), ==, 0);
  wait_for (1500);
  g_assert_cmpint (count_changed (image, after, 0, SIZE), >, 200);

  /*  the effects stay with the face when the edges are cut off  */
  later = look (image);
  gimp_image_crop (image, context, GIMP_FILL_TRANSPARENT,
                   30, 20, SIZE - 60, SIZE - 40, TRUE);
  wait_for (1500);
  g_assert_cmpint (gimp_image_get_n_faces (image), ==, 1);
  g_assert_cmpfloat (gimp_image_get_face_effect (image, 0, GIMP_FACE_WIDTH), ==, 1.0);
  gimp_image_undo (image);
  wait_for (1500);
  g_assert_cmpint (count_changed (image, later, 0, SIZE), <, 40);

  g_free (after);
  g_free (later);
  g_object_unref (image);
}

static void
save_and_load (void)
{
  GimpContext         *context = gimp_get_user_context (gimp);
  GimpImage           *image;
  GimpImage           *loaded;
  GimpPlugInProcedure *proc;
  GimpPDBStatusType    status;
  GFile               *file;
  gchar               *path;
  guchar              *before;

  if (is_missing ())
    return;

  image = new_photo (2, 1);
  gimp_image_set_face_effect (image, context, 1, GIMP_FACE_CROWN, 0.5, TRUE, FALSE);
  gimp_image_set_face_effect (image, context, 1, GIMP_FACE_CHIN, -0.25, TRUE, FALSE);
  before = look (image);

  path = g_build_filename (g_get_tmp_dir (), "gimp-test-faces.xcf", NULL);
  file = g_file_new_for_path (path);

  proc = gimp_plug_in_manager_file_procedure_find (image->gimp->plug_in_manager,
                                                   GIMP_FILE_PROCEDURE_GROUP_SAVE,
                                                   file, NULL);
  file_save (gimp, image, NULL, file, proc, GIMP_RUN_NONINTERACTIVE,
             FALSE, FALSE, FALSE, NULL);
  proc = gimp_plug_in_manager_file_procedure_find (gimp->plug_in_manager,
                                                   GIMP_FILE_PROCEDURE_GROUP_OPEN,
                                                   file, NULL);
  loaded = file_open_image (gimp, context, NULL, file,
                            0, 0, TRUE, FALSE, proc, GIMP_RUN_NONINTERACTIVE,
                            NULL, &status, NULL, NULL);
  g_assert_nonnull (loaded);

  g_assert_cmpfloat (gimp_image_get_face_effect (loaded, 1, GIMP_FACE_CROWN), ==, 0.5);
  g_assert_cmpfloat (gimp_image_get_face_effect (loaded, 1, GIMP_FACE_CHIN), ==, -0.25);
  g_assert_cmpfloat (gimp_image_get_face_effect (loaded, 0, GIMP_FACE_CROWN), ==, 0.0);

  /*  it goes on where it was  */
  gimp_image_set_face_effect (loaded, context, 1, GIMP_FACE_CROWN, 0.0, TRUE, FALSE);
  g_assert_cmpint (count_changed (loaded, before, 0, 2 * SIZE), >, 60);
  gimp_image_set_face_effect (loaded, context, 1, GIMP_FACE_CROWN, 0.5, TRUE, FALSE);
  g_assert_cmpint (count_changed (loaded, before, 0, 2 * SIZE), ==, 0);

  g_unlink (path);
  g_free (path);
  g_free (before);
  g_object_unref (file);
  g_object_unref (image);
  g_object_unref (loaded);
}

static gdouble
get_mask (GimpLayer *layer,
          gint       x,
          gint       y)
{
  gfloat value;

  gegl_buffer_sample (gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_layer_get_mask (layer))),
                      x, y, NULL, &value, babl_format ("Y float"),
                      GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);

  return value;
}

/*  The right places are found, in pixelated photos too  */
static void
masks (void)
{
  gint blocks;

  if (is_missing ())
    return;

  for (blocks = 1; blocks <= 4; blocks += 3)
    {
      GimpImage *image = new_photo (1, blocks);
      gint       job;

      for (job = 0; job < GIMP_PORTRAIT_HAIR; job++)
        {
          GimpLayer *layer;
          gboolean   skin = job <= GIMP_PORTRAIT_SHINE;
          gboolean   painted;

          layer   = gimp_image_add_portrait_layer (image, "job", NULL, job, 4,
                                                   NULL, 1.0);
          painted = gimp_image_paint_face_mask (image, layer, GIMP_ALL_FACES, job);

          /*  the mouth of the drawing is nearly closed  */
          g_assert_true (painted || job == GIMP_PORTRAIT_TEETH);

          if (painted)
            {
              gdouble forehead = get_mask (layer, 210, 140);
              gdouble eye      = get_mask (layer, 172, 185);
              gdouble below    = get_mask (layer, 172, 205);
              gdouble cheek    = get_mask (layer, 158, 226);
              gdouble lip      = get_mask (layer, 210, 273);
              gdouble hair     = get_mask (layer, 210, 60);

              g_assert_cmpfloat (hair, <, 0.02);
              g_assert_true ((forehead > 0.9) == skin);
              g_assert_true ((eye      > 0.8) == (job == GIMP_PORTRAIT_EYES));
              g_assert_true ((below    > 0.5) == (skin || job == GIMP_PORTRAIT_DARK_CIRCLES));
              g_assert_true ((cheek    > 0.5) == (skin || job == GIMP_PORTRAIT_BLUSH));
              g_assert_true ((lip      > 0.8) == (job == GIMP_PORTRAIT_LIPS));
            }

          gimp_image_remove_layer (image, layer, FALSE, NULL);
        }

      g_object_unref (image);
    }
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

  g_test_add_func ("/gimp-faces/find",          find);
  g_test_add_func ("/gimp-faces/effects",       effects);
  g_test_add_func ("/gimp-faces/previews",      previews);
  g_test_add_func ("/gimp-faces/changes-below", changes_below);
  g_test_add_func ("/gimp-faces/save-and-load", save_and_load);
  g_test_add_func ("/gimp-faces/masks",         masks);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
