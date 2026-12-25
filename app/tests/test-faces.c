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
#include "core/gimpchannel.h"
#include "core/gimpobjectfinder.h"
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

      /*  the eyes of the drawing look into the camera already  */
      if (e == GIMP_FACE_GAZE_LEFT || e == GIMP_FACE_GAZE_RIGHT)
        {
          GimpFacePlace aside = { 0.5f, 0.0f, 0.0f, 0.0f };

          gimp_image_set_face_place (image, context, 1, e, &aside, FALSE, FALSE);
        }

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

/*  What a face wears can be moved, resized and turned  */
static void
places (void)
{
  GimpContext      *context = gimp_get_user_context (gimp);
  GimpImage        *image;
  const GimpFace   *face;
  GimpFacePlace     place;
  GimpFacePlace     found;
  cairo_rectangle_t box;
  cairo_matrix_t    matrix;
  guchar           *before;
  guchar           *worn;
  gdouble           size;
  gint              e, i;

  if (is_missing ())
    return;

  image  = new_photo (2, 1);
  before = look (image);
  face   = gimp_image_get_face (image, 1);
  size   = gimp_image_get_face_size (image, 1);

  for (e = 0; e < GIMP_FACE_N_EFFECTS; e++)
    {
      gdouble x1 = G_MAXDOUBLE;
      gdouble x2 = - G_MAXDOUBLE;

      if (! gimp_face_effect_has_place (e))
        {
          g_assert_false (gimp_face_effect_get_box (face, e, 1.0, &box));
          continue;
        }

      /*  the handles are around it, and what they say is what is drawn  */
      place.x = -0.2f; place.y = 0.3f; place.turn = 0.4f; place.size = -0.8f;
      g_assert_true (gimp_face_effect_get_box (face, e, 1.0, &box));
      gimp_face_place_to_matrix (face, e, &place, &matrix);
      gimp_face_place_from_matrix (face, e, &matrix, &found);
      g_assert_cmpfloat (fabs (found.x    - place.x),    <, 1e-3);
      g_assert_cmpfloat (fabs (found.y    - place.y),    <, 1e-3);
      g_assert_cmpfloat (fabs (found.turn - place.turn), <, 1e-3);
      g_assert_cmpfloat (fabs (found.size - place.size), <, 1e-3);

      for (i = 0; i < 4; i++)
        {
          gdouble x = box.x + (i % 2) * box.width;
          gdouble y = box.y + (i / 2) * box.height;

          cairo_matrix_transform_point (&matrix, &x, &y);
          x1 = MIN (x1, x);
          x2 = MAX (x2, x);
        }

      gimp_image_set_face_effect (image, context, 1, e, 1.0, TRUE, FALSE);
      worn = look (image);
      gimp_image_set_face_place (image, context, 1, e, &place, TRUE, FALSE);
      g_assert_cmpint (count_changed (image, worn, SIZE, 2 * SIZE), >, 60);

      /*  what stays at the face, like whiskers, can be outside of it  */
      if (e > GIMP_FACE_BUNNY && e != GIMP_FACE_CLOWN &&
          e != GIMP_FACE_REINDEER)
        {
          x1 = MAX (floor (x1 - 0.1 * size), 0);
          x2 = MIN (ceil  (x2 + 0.1 * size), 2 * SIZE);
          g_assert_cmpint (count_changed (image, before, x1, x2), >, 20);
          g_assert_cmpint (count_changed (image, before, 0, x1), ==, 0);
          g_assert_cmpint (count_changed (image, before, x2, 2 * SIZE), ==, 0);
        }

      /*  the place is gone together with it  */
      gimp_image_set_face_effect (image, context, 1, e, 0.0, TRUE, FALSE);
      g_assert_cmpint (count_changed (image, before, 0, 2 * SIZE), ==, 0);
      gimp_image_set_face_effect (image, context, 1, e, 1.0, TRUE, FALSE);
      g_assert_cmpint (count_changed (image, worn, 0, 2 * SIZE), ==, 0);
      gimp_image_set_face_effect (image, context, 1, e, 0.0, TRUE, FALSE);
      g_free (worn);
    }

  /*  far away to the other face and back leaves nothing there, and it is one step  */
  gimp_image_set_face_effect (image, context, 1, GIMP_FACE_CROWN, 1.0, TRUE, FALSE);
  worn = look (image);
  gimp_image_undo_free (image);
  for (i = 0; i <= 10; i++)
    {
      place.x = - i / 10.0 * SIZE / size; place.y = 0; place.turn = 0; place.size = 1;
      gimp_image_set_face_place (image, context, 1, GIMP_FACE_CROWN, &place, i == 0, TRUE);
    }
  gimp_image_finish_face_effects (image);
  g_assert_cmpint (count_changed (image, before, 0, SIZE), >, 1000);
  g_assert_cmpint (count_steps (image), ==, 1);
  g_assert_cmpint (count_changed (image, worn, 0, 2 * SIZE), ==, 0);
  gimp_image_get_face_place (image, 1, GIMP_FACE_CROWN, &found);
  g_assert_cmpfloat (found.x, ==, 0.0);
  g_assert_true (gimp_image_redo (image));
  g_assert_cmpint (count_changed (image, before, 0, SIZE), >, 1000);

  /*  not out of reach  */
  place.x = 1000.0f; place.size = -50.0f;
  gimp_image_set_face_place (image, context, 1, GIMP_FACE_CROWN, &place, TRUE, FALSE);
  gimp_image_get_face_place (image, 1, GIMP_FACE_CROWN, &found);
  g_assert_cmpfloat (found.x,    ==,   GIMP_FACE_PLACE_MAX_DISTANCE);
  g_assert_cmpfloat (found.size, ==, - GIMP_FACE_PLACE_MAX_SIZE);

  gimp_image_clear_face_effects (image, context, GIMP_ALL_FACES);
  g_assert_cmpint (count_changed (image, before, 0, 2 * SIZE), ==, 0);

  g_free (before);
  g_free (worn);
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

  /*  this one looks into the camera already, there is nothing to see of a gaze  */
  for (e = 0; e < GIMP_FACE_GAZE_LEFT; e++)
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

/*  The middle of what is dark in an eye, from the left  */
static gdouble
get_iris (GimpImage *image,
          gint       eye)
{
  guchar  *pixels = look (image);
  gint     width  = gimp_image_get_width (image);
  gdouble  sum    = 0.0;
  gdouble  n      = 0.0;
  gint     x, y;

  for (y = 178; y < 193; y++)
    for (x = 156 + 76 * eye; x < 188 + 76 * eye; x++)
      if (pixels[4 * (y * width + x)] < 120)
        {
          sum += x;
          n++;
        }

  g_free (pixels);
  g_assert_cmpfloat (n, >, 20.0);

  return sum / n;
}

/*  Both eyes, or one of them, look where they should  */
static void
gaze (void)
{
  GimpContext  *context = gimp_get_user_context (gimp);
  GimpFacePlace right   = {  0.45f, 0.0f, 0.0f, 0.0f };
  GimpFacePlace far     = {  5.00f, 5.0f, 1.0f, 1.0f };
  GimpFacePlace found;
  GimpImage    *image;
  guchar       *before;
  gdouble       old[2];
  gint          eye;

  if (is_missing ())
    return;

  image  = new_photo (1, 1);
  before = look (image);

  for (eye = 0; eye < 2; eye++)
    {
      old[eye] = get_iris (image, eye);

      g_assert_true (gimp_image_get_face_gaze (image, 0, eye, &found));
      g_assert_cmpfloat (fabs (found.x), <, 0.25);
      g_assert_cmpfloat (fabs (found.y), <, 0.25);
    }

  /*  who looks into the camera already nearly stays the same  */
  gimp_image_set_face_effect (image, context, 0, GIMP_FACE_GAZE_LEFT, 1.0,
                              TRUE, FALSE);
  g_assert_cmpfloat (fabs (get_iris (image, 0) - old[0]), <, 3.0);

  gimp_image_set_face_place (image, context, 0, GIMP_FACE_GAZE_LEFT, &right,
                             TRUE, FALSE);
  g_assert_cmpfloat (get_iris (image, 0), >, old[0] + 3.0);
  g_assert_cmpfloat (fabs (get_iris (image, 1) - old[1]), <, 0.01);

  /*  the skin far away from the eyes stays exactly as it is  */
  g_assert_cmpint (count_changed (image, before, 0, 120), ==, 0);
  g_assert_cmpint (count_changed (image, before, 300, SIZE), ==, 0);

  /*  never so far that only the white is left  */
  gimp_image_set_face_place (image, context, 0, GIMP_FACE_GAZE_LEFT, &far,
                             TRUE, FALSE);
  gimp_image_get_face_place (image, 0, GIMP_FACE_GAZE_LEFT, &found);
  g_assert_cmpfloat (hypot (found.x / GIMP_FACE_GAZE_MAX_SIDE,
                            found.y / GIMP_FACE_GAZE_MAX_UP), <, 1.001);
  g_assert_cmpfloat (found.turn, ==, 0.0);

  /*  it is a repair, and not one of the funny things  */
  gimp_image_clear_face_effects (image, context, GIMP_ALL_FACES);
  g_assert_cmpfloat (gimp_image_get_face_effect (image, 0, GIMP_FACE_GAZE_LEFT),
                     ==, 1.0);

  gimp_image_set_face_effect (image, context, 0, GIMP_FACE_GAZE_LEFT, 0.0,
                              TRUE, FALSE);
  g_assert_cmpint (count_changed (image, before, 0, SIZE), ==, 0);

  g_free (before);
  g_object_unref (image);
}

/*  Hair is found next to the right face, without the face  */
static void
hair (void)
{
  GimpImage *image;
  GimpLayer *layer;

  if (is_missing ())
    return;

  if (! gimp_object_finder_is_available ())
    {
      g_test_skip ("Objects can not be found");
      return;
    }

  image = new_photo (2, 1);

  g_assert_true (gimp_image_select_hair (image, 1, "hair"));

  layer = gimp_image_add_portrait_layer (image, "job", NULL, GIMP_PORTRAIT_HAIR,
                                         4, NULL, 1.0);

  g_assert_cmpfloat (get_mask (layer, SIZE + 210,  62), >, 0.8);
  g_assert_cmpfloat (get_mask (layer, SIZE + 210, 150), <, 0.1);
  g_assert_cmpfloat (get_mask (layer, SIZE + 210, 240), <, 0.1);
  g_assert_cmpfloat (get_mask (layer, SIZE +  20,  20), <, 0.1);
  g_assert_cmpfloat (get_mask (layer, 210, 62),         <, 0.1);
  g_assert_true  (gimp_image_layer_has_hair (image, layer, 1));
  g_assert_false (gimp_image_layer_has_hair (image, layer, 0));

  g_object_unref (image);
}

/*  Each of the two spots below the eyes is moved and resized on its own  */
static void
area (void)
{
  GimpImage  *image;
  GimpLayer  *layer;
  GeglBuffer *base;
  gdouble     size;
  gint        i;

  if (is_missing ())
    return;

  image = new_photo (1, 1);
  layer = gimp_image_add_portrait_layer (image, "job", NULL,
                                         GIMP_PORTRAIT_DARK_CIRCLES, 4, NULL, 1.0);
  g_assert_true (gimp_image_paint_face_mask (image, layer, GIMP_ALL_FACES,
                                             GIMP_PORTRAIT_DARK_CIRCLES));
  size = gimp_image_get_face_size (image, 0);
  base = gegl_buffer_dup (gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_layer_get_mask (layer))));

  g_assert_cmpfloat (get_mask (layer, 172, 205), >, 0.5);
  g_assert_cmpfloat (get_mask (layer, 172, 240), <, 0.1);
  g_assert_cmpfloat (get_mask (layer, 210, 205), <, 0.3);

  /*  down by a half of the distance of the eyes  */
  gimp_portrait_layer_adjust_area (layer, base, 0.0, 1.0, 0.0, 0.0, size, FALSE);
  g_assert_cmpfloat (get_mask (layer, 172, 205), <, 0.1);
  g_assert_cmpfloat (get_mask (layer, 172, 205 + size / 2), >, 0.5);
  g_assert_cmpfloat (get_mask (layer, 248, 205 + size / 2), >, 0.5);

  /*  smaller, and still at its place  */
  gimp_portrait_layer_adjust_area (layer, base, 0.0, 0.0, -1.0, 0.0, size, FALSE);
  g_assert_cmpfloat (get_mask (layer, 155, 203), <, 0.2);
  g_assert_cmpfloat (get_mask (layer, 172, 205), >, 0.4);
  g_assert_cmpfloat (get_mask (layer, 248, 205), >, 0.4);

  /*  a soft edge goes farther, and stays strong in the middle  */
  gimp_portrait_layer_adjust_area (layer, base, 0.0, 0.0, 0.0, 1.0, size, FALSE);
  g_assert_cmpfloat (get_mask (layer, 172, 240), >, 0.03);

  /*  and back, exactly  */
  gimp_portrait_layer_adjust_area (layer, base, 0.0, 0.0, 0.0, 0.0, size, FALSE);
  for (i = 0; i < SIZE; i += 7)
    {
      gfloat value;

      gegl_buffer_sample (base, i, 205, NULL, &value, babl_format ("Y float"),
                          GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);
      g_assert_cmpfloat (fabs (get_mask (layer, i, 205) - value), <, 0.005);
    }

  g_object_unref (base);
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
  GimpFacePlace        place = { 0.5f, -0.25f, 0.5f, -0.75f };
  GimpFacePlace        found;

  if (is_missing ())
    return;

  image = new_photo (2, 1);
  gimp_image_set_face_effect (image, context, 1, GIMP_FACE_CROWN, 0.5, TRUE, FALSE);
  gimp_image_set_face_effect (image, context, 1, GIMP_FACE_CHIN, -0.25, TRUE, FALSE);
  gimp_image_set_face_place (image, context, 1, GIMP_FACE_CROWN, &place, TRUE, FALSE);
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

  gimp_image_get_face_place (loaded, 1, GIMP_FACE_CROWN, &found);
  g_assert_cmpfloat (found.x,    ==, place.x);
  g_assert_cmpfloat (found.y,    ==, place.y);
  g_assert_cmpfloat (found.turn, ==, place.turn);
  g_assert_cmpfloat (found.size, ==, place.size);

  /*  it goes on where it was  */
  gimp_image_set_face_effect (loaded, context, 1, GIMP_FACE_CROWN, 0.0, TRUE, FALSE);
  g_assert_cmpint (count_changed (loaded, before, 0, 2 * SIZE), >, 60);
  gimp_image_set_face_effect (loaded, context, 1, GIMP_FACE_CROWN, 0.5, TRUE, FALSE);
  gimp_image_set_face_place (loaded, context, 1, GIMP_FACE_CROWN, &place, TRUE, FALSE);
  g_assert_cmpint (count_changed (loaded, before, 0, 2 * SIZE), ==, 0);

  g_unlink (path);
  g_free (path);
  g_free (before);
  g_object_unref (file);
  g_object_unref (image);
  g_object_unref (loaded);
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

      for (job = 0; job < GIMP_PORTRAIT_N_JOBS; job++)
        {
          GimpLayer *layer;
          gboolean   skin = (job <= GIMP_PORTRAIT_SHINE ||
                             job == GIMP_PORTRAIT_FOUNDATION);
          gboolean   painted;

          /*  these are painted  */
          if (job == GIMP_PORTRAIT_HAIR || job == GIMP_PORTRAIT_WRINKLES)
            continue;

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
              g_assert_true ((below    > 0.5) == (skin || job == GIMP_PORTRAIT_DARK_CIRCLES ||
                                                   job == GIMP_PORTRAIT_MASCARA));
              g_assert_true ((cheek    > 0.5) == (skin || job == GIMP_PORTRAIT_BLUSH ||
                                                   job == GIMP_PORTRAIT_MASCARA));
              g_assert_true ((lip      > 0.8) == (job == GIMP_PORTRAIT_LIPS));
            }

          gimp_image_remove_layer (image, layer, FALSE, NULL);
        }

      g_object_unref (image);
    }
}

/*  One layer for everyone becomes one for each, and nobody else changes  */
static void
one_person (void)
{
  GimpImage *image;
  GimpLayer *layer;
  GimpLayer *own;
  guchar    *before;
  guchar    *both;
  gint       others;

  if (is_missing ())
    return;

  image  = new_photo (2, 1);
  before = look (image);
  layer  = gimp_image_add_portrait_layer (image, "job", NULL, GIMP_PORTRAIT_LIPS,
                                          4, NULL, 1.0);

  g_assert_false (gimp_image_layer_has_face (image, layer, 0, NULL));
  g_assert_true (gimp_image_paint_face_mask (image, layer, 0, GIMP_PORTRAIT_LIPS));
  g_assert_true  (gimp_image_layer_has_face (image, layer, 0, NULL));
  g_assert_false (gimp_image_layer_has_face (image, layer, 1, NULL));

  /*  it is only for one already  */
  g_assert_true (gimp_image_split_face_layer (image, layer, 0) == layer);

  g_assert_true (gimp_image_paint_face_mask (image, layer, 1, GIMP_PORTRAIT_LIPS));
  g_assert_true (gimp_image_layer_has_face (image, layer, 1, NULL));
  both   = look (image);
  others = count_changed (image, before, 0, SIZE);
  g_assert_cmpint (others, >, 60);
  g_assert_cmpint (count_changed (image, before, SIZE, 2 * SIZE), >, 60);

  gimp_image_undo_free (image);
  own = gimp_image_split_face_layer (image, layer, 1);
  g_assert_true (own != layer);
  g_assert_true (gimp_layer_is_portrait_layer (own, GIMP_PORTRAIT_LIPS));
  g_assert_true  (gimp_image_layer_has_face (image, layer, 0, NULL));
  g_assert_false (gimp_image_layer_has_face (image, layer, 1, NULL));
  g_assert_false (gimp_image_layer_has_face (image, own,   0, NULL));
  g_assert_true  (gimp_image_layer_has_face (image, own,   1, NULL));
  g_assert_cmpint (count_changed (image, both, 0, 2 * SIZE), ==, 0);

  /*  how much is only for the one who was chosen  */
  gimp_layer_set_opacity (own, 0.0, TRUE);
  g_assert_cmpint (count_changed (image, both,   0, SIZE),        ==, 0);
  g_assert_cmpint (count_changed (image, before, 0, SIZE),        ==, others);
  g_assert_cmpint (count_changed (image, before, SIZE, 2 * SIZE), ==, 0);

  g_assert_cmpint (count_steps (image), ==, 2);
  g_assert_cmpint (count_changed (image, both, 0, 2 * SIZE), ==, 0);
  g_assert_true (gimp_image_layer_has_face (image, layer, 1, NULL));

  g_free (before);
  g_free (both);
  g_object_unref (image);
}

/*  Everything that is found in a face stays there, whoever is chosen  */
static void
every_job (void)
{
  gint job;

  if (is_missing ())
    return;

  for (job = 0; job < GIMP_PORTRAIT_N_JOBS; job++)
    {
      GimpImage *image;
      gint       face;

      /*  they are painted over  */
      if (job == GIMP_PORTRAIT_HAIR || job == GIMP_PORTRAIT_WRINKLES)
        continue;

      image = new_photo (3, 1);

      for (face = 0; face < 3; face++)
        {
          GimpLayer *layer;
          gfloat    *pixels = g_new (gfloat, 3 * SIZE * SIZE);
          gdouble    sum[3] = { 0.0, };
          gint       i;

          layer = gimp_image_add_portrait_layer (image, "job", NULL, job, 4,
                                                 NULL, 1.0);
          g_assert_true (gimp_image_paint_face_mask (image, layer, face, job));

          gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_layer_get_mask (layer))),
                           GEGL_RECTANGLE (0, 0, 3 * SIZE, SIZE), 1.0,
                           babl_format ("Y float"), pixels,
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
          for (i = 0; i < 3 * SIZE * SIZE; i++)
            sum[(i % (3 * SIZE)) / SIZE] += pixels[i];

          for (i = 0; i < 3; i++)
            {
              if (i == face)
                g_assert_cmpfloat (sum[i], >, 20.0);
              else
                g_assert_cmpfloat (sum[i], <, 0.01);

              g_assert_true (gimp_image_layer_has_face (image, layer, i, NULL) ==
                             (i == face));
            }

          g_free (pixels);
        }

      g_object_unref (image);
    }
}

/*  The color of the photo or of what is above it  */
static void
get_lab (GimpImage *image,
         gint       x,
         gint       y,
         gfloat    *lab)
{
  GimpPickable *projection = GIMP_PICKABLE (gimp_image_get_projection (image));
  gfloat        pixels[25 * 3];
  gint          i;

  gimp_pickable_flush (projection);
  gegl_buffer_get (gimp_pickable_get_buffer (projection),
                   GEGL_RECTANGLE (x - 2, y - 2, 5, 5), 1.0,
                   babl_format ("CIE Lab float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  lab[0] = lab[1] = lab[2] = 0.0f;
  for (i = 0; i < 25 * 3; i++)
    lab[i % 3] += pixels[i] / 25.0f;
}

static gdouble
lab_distance (const gfloat *a,
              const gfloat *b)
{
  return sqrt ((a[0] - b[0]) * (a[0] - b[0]) +
               (a[1] - b[1]) * (a[1] - b[1]) +
               (a[2] - b[2]) * (a[2] - b[2]));
}

static GimpLayer *
add_job (GimpImage *image,
         gint       job,
         GeglColor *color)
{
  GimpLayer *layer;

  layer = gimp_image_add_portrait_layer (image, "job", NULL, job,
                                         0.06 * gimp_image_get_face_size (image, 0),
                                         color, 1.0);
  g_assert_true (gimp_image_paint_face_mask (image, layer, 0, job));

  return layer;
}

/*  Black traces on the cheeks go away, and what is clean stays  */
static void
mascara (void)
{
  GimpImage  *image;
  GeglBuffer *buffer;
  GeglColor  *color;
  gfloat      clean[3], dirty[3], now[3], beside[3], around[3], after[3];

  if (is_missing ())
    return;

  image  = new_photo (1, 1);
  get_lab (image, 160, 222, clean);
  get_lab (image, 20, 400, around);

  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_photo (image)));
  color  = gegl_color_new ("#3a3030");
  gegl_buffer_set_color (buffer, GEGL_RECTANGLE (157, 204, 6, 36), color);
  g_object_unref (color);
  gimp_drawable_update (GIMP_DRAWABLE (gimp_image_get_photo (image)),
                        157, 204, 6, 36);
  get_lab (image, 160, 222, dirty);
  get_lab (image, 178, 222, beside);

  add_job (image, GIMP_PORTRAIT_MASCARA, NULL);
  get_lab (image, 160, 222, now);
  get_lab (image, 178, 222, after);

  g_assert_cmpfloat (lab_distance (dirty, clean), >, 20.0);
  g_assert_cmpfloat (lab_distance (now, clean), <, 0.35 * lab_distance (dirty, clean));
  g_assert_cmpfloat (lab_distance (beside, after), <, 4.0);

  /*  nor does anything around the face  */
  get_lab (image, 20, 400, after);
  g_assert_cmpfloat (lab_distance (around, after), <, 1.0);

  g_object_unref (image);
}

/*  Where there is no skin nothing can be compared, but it must not get black  */
static void
background (void)
{
  gint jobs[] = { GIMP_PORTRAIT_SHINE, GIMP_PORTRAIT_DARK_CIRCLES,
                  GIMP_PORTRAIT_MASCARA, GIMP_PORTRAIT_FOUNDATION };
  gint i;

  if (is_missing ())
    return;

  for (i = 0; i < G_N_ELEMENTS (jobs); i++)
    {
      GimpImage  *image  = new_photo (1, 1);
      GeglBuffer *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_photo (image)));
      GeglColor  *color  = gegl_color_new ("#3060c0");
      gfloat      before[3], after[3];

      gegl_buffer_set_color (buffer, GEGL_RECTANGLE (0, 0, 90, SIZE), color);
      gimp_drawable_update (GIMP_DRAWABLE (gimp_image_get_photo (image)),
                            0, 0, 90, SIZE);
      get_lab (image, 10, 200, before);
      add_job (image, jobs[i], color);
      get_lab (image, 10, 200, after);
      g_assert_cmpfloat (lab_distance (before, after), <, 1.0);

      g_object_unref (color);
      g_object_unref (image);
    }
}

/*  The face gets nearer to the color of the neck, or paler if it can't be seen  */
static void
foundation (void)
{
  GimpImage *image;
  GeglColor *color;
  gfloat     neck[3] = { 60.0f, 12.0f, 14.0f };
  gfloat     before[3], after[3];

  if (is_missing ())
    return;

  image = new_photo (1, 1);
  get_lab (image, 158, 230, before);

  color = gegl_color_new (NULL);
  gegl_color_set_pixel (color, babl_format ("CIE Lab float"), neck);
  add_job (image, GIMP_PORTRAIT_FOUNDATION, color);
  get_lab (image, 158, 230, after);
  g_assert_cmpfloat (lab_distance (after, neck), <, lab_distance (before, neck) - 1.0);
  g_object_unref (color);
  g_object_unref (image);

  image = new_photo (1, 1);
  color = gegl_color_new ("black");
  add_job (image, GIMP_PORTRAIT_FOUNDATION, color);
  get_lab (image, 158, 230, after);
  g_assert_cmpfloat (hypot (after[1], after[2]), <, hypot (before[1], before[2]) - 1.0);
  g_assert_cmpfloat (fabs (after[0] - before[0]), <, 4.0);
  g_object_unref (color);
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

  g_test_add_func ("/gimp-faces/find",          find);
  g_test_add_func ("/gimp-faces/effects",       effects);
  g_test_add_func ("/gimp-faces/places",        places);
  g_test_add_func ("/gimp-faces/gaze",          gaze);
  g_test_add_func ("/gimp-faces/hair",          hair);
  g_test_add_func ("/gimp-faces/area",          area);
  g_test_add_func ("/gimp-faces/previews",      previews);
  g_test_add_func ("/gimp-faces/changes-below", changes_below);
  g_test_add_func ("/gimp-faces/save-and-load", save_and_load);
  g_test_add_func ("/gimp-faces/masks",         masks);
  g_test_add_func ("/gimp-faces/one-person",    one_person);
  g_test_add_func ("/gimp-faces/every-job",     every_job);
  g_test_add_func ("/gimp-faces/mascara",       mascara);
  g_test_add_func ("/gimp-faces/background",    background);
  g_test_add_func ("/gimp-faces/foundation",    foundation);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
