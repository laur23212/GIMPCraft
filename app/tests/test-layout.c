/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * test-layout.c
 * Copyright (C) 2026 GIMPCraft contributors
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


#include <math.h>
#include <string.h>

#ifndef _WIN32
#include <unistd.h>
#else
#include <windows.h>
#include <io.h>
#endif

#include <gegl.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpdrawable.h"
#include "core/gimpgrouplayer.h"
#include "core/gimpguide.h"
#include "core/gimpimage.h"
#include "core/gimpimage-crop.h"
#include "core/gimpimage-flip.h"
#include "core/gimpimage-frames.h"
#include "core/gimpimage-guides.h"
#include "core/gimpimage-marks.h"
#include "core/gimpimage-rotate.h"
#include "core/gimpimage-scale.h"
#include "core/gimpimage-transform.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimppickable.h"

#include "plug-in/gimppluginmanager-file.h"

#include "file/file-open.h"
#include "file/file-save.h"

#include "path/gimppath-fit.h"
#include "path/gimpstroke.h"

#include "tests.h"

#include "gimp-app-test-utils.h"


#define WIDTH  200
#define HEIGHT 100

#define ADD_TEST(function) \
  g_test_add ("/gimp-layout/" #function, \
              Fixture, gimp, setup, function, teardown);


typedef struct
{
  Gimp      *gimp;
  GimpImage *image;
  GimpLayer *layer;
} Fixture;


static GimpLayer *
new_layer (GimpImage *image,
           gint       width,
           gint       height,
           guchar     r,
           guchar     g,
           guchar     b)
{
  guchar     pixel[4] = { r, g, b, 255 };
  GeglColor *color    = gegl_color_new (NULL);
  GimpLayer *layer;

  gegl_color_set_pixel (color, babl_format ("R'G'B'A u8"), pixel);

  layer = gimp_layer_new (image, width, height,
                          gimp_image_get_layer_format (image, TRUE),
                          "layer", GIMP_OPACITY_OPAQUE,
                          GIMP_LAYER_MODE_NORMAL);
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         NULL, color);
  g_object_unref (color);

  return layer;
}

static void
fill (GimpLayer *layer,
      gint       x,
      gint       y,
      gint       width,
      gint       height,
      guchar     r,
      guchar     g,
      guchar     b)
{
  guchar     pixel[4] = { r, g, b, 255 };
  GeglColor *color    = gegl_color_new (NULL);

  gegl_color_set_pixel (color, babl_format ("R'G'B'A u8"), pixel);
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         GEGL_RECTANGLE (x, y, width, height), color);
  g_object_unref (color);
}

/*  Compares a pixel of the whole image as it is shown  */
#define assert_pixel(...) \
  check_pixel (__LINE__, __VA_ARGS__)

static void
check_pixel (gint       line,
             GimpImage *image,
             gint       x,
             gint       y,
             gint       r,
             gint       g,
             gint       b,
             gint       a)
{
  guchar pixel[4];

  /*  the image is drawn when nothing else is to do  */
  gimp_image_flush (image);
  while (g_main_context_iteration (NULL, FALSE));
  gimp_pickable_flush (GIMP_PICKABLE (image));
  gegl_buffer_get (gimp_pickable_get_buffer (GIMP_PICKABLE (image)),
                   GEGL_RECTANGLE (x, y, 1, 1), 1.0,
                   babl_format ("R'G'B'A u8"), pixel,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  g_test_message ("line %d: %d %d %d %d", line,
                  pixel[0], pixel[1], pixel[2], pixel[3]);

  g_assert_cmpint (abs (pixel[3] - a), <=, 3);

  if (a > 0)
    {
      g_assert_cmpint (abs (pixel[0] - r), <=, 3);
      g_assert_cmpint (abs (pixel[1] - g), <=, 3);
      g_assert_cmpint (abs (pixel[2] - b), <=, 3);
    }
}

static void
setup (Fixture       *fixture,
       gconstpointer  data)
{
  fixture->gimp  = GIMP (data);
  fixture->image = gimp_image_new (fixture->gimp, WIDTH, HEIGHT,
                                   GIMP_RGB, GIMP_PRECISION_U8_NON_LINEAR);
  fixture->layer = new_layer (fixture->image, WIDTH, HEIGHT, 200, 100, 50);

  gimp_image_add_layer (fixture->image, fixture->layer, NULL, 0, FALSE);
}

static void
teardown (Fixture       *fixture,
          gconstpointer  data)
{
  g_object_unref (fixture->image);
}

static void
add_mark (GimpImage    *image,
          GimpMarkType  type,
          gdouble       x,
          gdouble       y,
          gdouble       width,
          gdouble       height,
          const gchar  *text)
{
  GPtrArray *marks = gimp_image_get_marks (image, type);

  g_ptr_array_add (marks, gimp_mark_new (x, y, width, height, text));
  gimp_image_set_marks (image, type, marks, "test");
  g_ptr_array_unref (marks);
}

static void
assert_mark (GimpImage    *image,
             GimpMarkType  type,
             gint          index,
             gdouble       x,
             gdouble       y,
             gdouble       width,
             gdouble       height)
{
  GPtrArray *marks = gimp_image_get_marks (image, type);
  GimpMark  *mark;

  g_assert_cmpint (index, <, marks->len);
  mark = g_ptr_array_index (marks, index);

  g_assert_cmpfloat_with_epsilon (mark->x,      x,      0.01);
  g_assert_cmpfloat_with_epsilon (mark->y,      y,      0.01);
  g_assert_cmpfloat_with_epsilon (mark->width,  width,  0.01);
  g_assert_cmpfloat_with_epsilon (mark->height, height, 0.01);

  g_ptr_array_unref (marks);
}

static gint
count_marks (GimpImage    *image,
             GimpMarkType  type)
{
  GPtrArray *marks = gimp_image_get_marks (image, type);
  gint       n     = marks->len;

  g_ptr_array_unref (marks);

  return n;
}


/*  marks keep any text, and every step can be undone  */
static void
marks_undo (Fixture       *fixture,
            gconstpointer  data)
{
  const gchar *text = "Notă: \"șters\"\n\\ (două) rânduri %s";
  GPtrArray   *marks;

  g_assert_cmpint (count_marks (fixture->image, GIMP_MARK_NOTE), ==, 0);

  add_mark (fixture->image, GIMP_MARK_NOTE, 10.5, 20.25, 0, 0, text);
  add_mark (fixture->image, GIMP_MARK_NOTE, 30, 40, 0, 0, "");
  add_mark (fixture->image, GIMP_MARK_COUNT, 5, 5, 0, 0, NULL);

  marks = gimp_image_get_marks (fixture->image, GIMP_MARK_NOTE);
  g_assert_cmpint (marks->len, ==, 2);
  g_assert_cmpstr (((GimpMark *) g_ptr_array_index (marks, 0))->text, ==, text);
  g_ptr_array_unref (marks);

  assert_mark (fixture->image, GIMP_MARK_NOTE, 0, 10.5, 20.25, 0, 0);

  gimp_image_undo (fixture->image);
  g_assert_cmpint (count_marks (fixture->image, GIMP_MARK_COUNT), ==, 0);
  g_assert_cmpint (count_marks (fixture->image, GIMP_MARK_NOTE),  ==, 2);

  gimp_image_undo (fixture->image);
  gimp_image_undo (fixture->image);
  g_assert_cmpint (count_marks (fixture->image, GIMP_MARK_NOTE), ==, 0);

  gimp_image_redo (fixture->image);
  g_assert_cmpint (count_marks (fixture->image, GIMP_MARK_NOTE), ==, 1);
}

/*  marks stay on the same spot of the picture  */
static void
marks_follow (Fixture       *fixture,
              gconstpointer  data)
{
  GimpImage   *image   = fixture->image;
  GimpContext *context = gimp_get_user_context (fixture->gimp);

  add_mark (image, GIMP_MARK_SLICE, 20, 10, 40, 30, "slice");

  gimp_image_crop (image, context, GIMP_FILL_TRANSPARENT,
                   10, 5, 180, 90, TRUE);
  assert_mark (image, GIMP_MARK_SLICE, 0, 10, 5, 40, 30);
  gimp_image_undo (image);
  assert_mark (image, GIMP_MARK_SLICE, 0, 20, 10, 40, 30);

  gimp_image_scale (image, 2 * WIDTH, 2 * HEIGHT,
                    GIMP_INTERPOLATION_NONE, NULL);
  assert_mark (image, GIMP_MARK_SLICE, 0, 40, 20, 80, 60);
  gimp_image_undo (image);

  gimp_image_flip (image, context, GIMP_ORIENTATION_HORIZONTAL, NULL);
  assert_mark (image, GIMP_MARK_SLICE, 0, 140, 10, 40, 30);
  gimp_image_undo (image);

  gimp_image_rotate (image, context, GIMP_ROTATE_DEGREES90, NULL);
  assert_mark (image, GIMP_MARK_SLICE, 0, 60, 20, 30, 40);
  gimp_image_undo (image);
  assert_mark (image, GIMP_MARK_SLICE, 0, 20, 10, 40, 30);
}

static void
slices_from_guides (Fixture       *fixture,
                    gconstpointer  data)
{
  GPtrArray *slices;
  gdouble    area = 0.0;
  gint       i;

  gimp_image_add_vguide (fixture->image, 50, FALSE);
  gimp_image_add_vguide (fixture->image, 120, FALSE);
  gimp_image_add_hguide (fixture->image, 40, FALSE);

  slices = gimp_image_get_slices_from_guides (fixture->image);
  g_assert_cmpint (slices->len, ==, 6);

  for (i = 0; i < slices->len; i++)
    {
      GimpMark *slice = g_ptr_array_index (slices, i);

      area += slice->width * slice->height;
    }

  g_assert_cmpfloat_with_epsilon (area, WIDTH * HEIGHT, 0.01);
  g_ptr_array_unref (slices);
}

/*  two slices of the same name give two files  */
static void
export_slices (Fixture       *fixture,
               gconstpointer  data)
{
  GError    *error = NULL;
  gchar     *path  = g_dir_make_tmp ("gimp-slices-XXXXXX", &error);
  GFile     *folder;
  GPtrArray *marks;
  GDir      *dir;
  const gchar *name;
  gint       n = 0;

  g_assert_no_error (error);
  folder = g_file_new_for_path (path);

  add_mark (fixture->image, GIMP_MARK_SLICE, 0,   0, 50, 40, "a/b");
  add_mark (fixture->image, GIMP_MARK_SLICE, 50, 20, 30, 10, "a/b");

  marks = gimp_image_get_marks (fixture->image, GIMP_MARK_SLICE);
  g_assert_cmpint (gimp_image_export_marks (fixture->image, marks, folder,
                                            &error), ==, 2);
  g_assert_no_error (error);
  g_assert_cmpint (gimp_image_export_marks (fixture->image, marks, folder,
                                            &error), ==, 2);
  g_ptr_array_unref (marks);

  dir = g_dir_open (path, 0, NULL);
  while ((name = g_dir_read_name (dir)))
    {
      gchar *file = g_build_filename (path, name, NULL);
      gint   width, height;

      g_assert_nonnull (gdk_pixbuf_get_file_info (file, &width, &height));
      g_assert_true ((width == 50 && height == 40) ||
                     (width == 30 && height == 10));
      n++;

      g_remove (file);
      g_free (file);
    }
  g_dir_close (dir);
  g_rmdir (path);

  /*  the second export did not overwrite the first one  */
  g_assert_cmpint (n, ==, 4);

  g_object_unref (folder);
  g_free (path);
}

static void
frame (Fixture       *fixture,
       gconstpointer  data)
{
  GimpImage     *image = fixture->image;
  GimpLayer     *layer;
  GimpLayer     *group;
  GeglRectangle  rect;
  GList         *layers;

  layer = new_layer (image, 40, 40, 0, 0, 250);
  gimp_image_add_layer (image, layer, NULL, 0, TRUE);

  group = gimp_image_add_frame (image, GEGL_RECTANGLE (100, 20, 60, 30),
                                FALSE, NULL);
  g_assert_true (gimp_layer_is_frame (group));
  g_assert_false (gimp_layer_is_artboard (group));
  g_assert_true (gimp_frame_get_rect (group, &rect));
  g_assert_cmpint (rect.x, ==, 100);
  g_assert_cmpint (rect.y, ==, 20);
  g_assert_cmpint (rect.width, ==, 60);
  g_assert_cmpint (rect.height, ==, 30);

  g_assert_true (gimp_image_pick_frame (image, 110, 30) == group);
  g_assert_null (gimp_image_pick_frame (image, 90, 30));

  /*  the picture covers the frame, and nothing around it  */
  layers = g_list_prepend (NULL, new_layer (image, 20, 20, 0, 250, 0));
  gimp_frame_set_contents (group, layers);
  g_list_free (layers);

  assert_pixel (image, 101, 21, 0, 250, 0, 255);
  assert_pixel (image, 158, 48, 0, 250, 0, 255);
  assert_pixel (image, 98,  30, 200, 100, 50, 255);
  assert_pixel (image, 130, 15, 200, 100, 50, 255);
  assert_pixel (image, 130, 55, 200, 100, 50, 255);

  /*  it can be moved like any other layer  */
  gimp_item_translate (GIMP_ITEM (group), -50, 10, TRUE);
  g_assert_true (gimp_frame_get_rect (group, &rect));
  g_assert_cmpint (rect.x, ==, 50);
  g_assert_cmpint (rect.y, ==, 30);
  assert_pixel (image, 52, 32, 0, 250, 0, 255);
  assert_pixel (image, 158, 48, 200, 100, 50, 255);

  gimp_image_undo (image);
  gimp_image_undo (image);
  g_assert_true (gimp_frame_get_rect (group, &rect));
  g_assert_cmpint (rect.x, ==, 100);
  gimp_image_undo (image);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 2);
}

/*  notes and frames are still there after saving and opening the image  */
static void
save_and_load (Fixture       *fixture,
               gconstpointer  data)
{
  GimpPlugInProcedure *proc;
  GimpPDBStatusType    status;
  GimpImage           *loaded;
  GimpLayer           *group;
  GPtrArray           *marks;
  GeglRectangle        rect;
  GFile               *file;
  gchar               *filename = NULL;
  gint                 fd;

  add_mark (fixture->image, GIMP_MARK_NOTE,  10, 20, 0, 0, "o notă\n2");
  add_mark (fixture->image, GIMP_MARK_SLICE, 1, 2, 30, 40, "slice");
  gimp_image_add_frame (fixture->image, GEGL_RECTANGLE (100, 20, 60, 30),
                        TRUE, NULL);

  fd = g_file_open_tmp ("gimp-test-XXXXXX.xcf", &filename, NULL);
  g_assert_cmpint (fd, !=, -1);
  close (fd);
  file = g_file_new_for_path (filename);
  g_free (filename);

  proc = gimp_plug_in_manager_file_procedure_find (fixture->gimp->plug_in_manager,
                                                   GIMP_FILE_PROCEDURE_GROUP_SAVE,
                                                   file, NULL);
  file_save (fixture->gimp, fixture->image, NULL, file, proc,
             GIMP_RUN_NONINTERACTIVE, FALSE, FALSE, FALSE, NULL);

  loaded = file_open_image (fixture->gimp,
                            gimp_get_user_context (fixture->gimp), NULL,
                            file, 0, 0, TRUE, FALSE, NULL,
                            GIMP_RUN_NONINTERACTIVE, NULL,
                            &status, NULL, NULL);
  g_assert_nonnull (loaded);

  marks = gimp_image_get_marks (loaded, GIMP_MARK_NOTE);
  g_assert_cmpint (marks->len, ==, 1);
  g_assert_cmpstr (((GimpMark *) g_ptr_array_index (marks, 0))->text,
                   ==, "o notă\n2");
  g_ptr_array_unref (marks);
  assert_mark (loaded, GIMP_MARK_SLICE, 0, 1, 2, 30, 40);

  group = gimp_image_pick_frame (loaded, 130, 35);
  g_assert_nonnull (group);
  g_assert_true (gimp_frame_get_rect (group, &rect));
  g_assert_cmpint (rect.x, ==, 100);
  g_assert_cmpint (rect.width, ==, 60);

  g_file_delete (file, NULL, NULL);
  g_object_unref (file);
}

/*  a layer moves into its new frame, and undo brings it back  */
static void
frame_from_layer (Fixture       *fixture,
                  gconstpointer  data)
{
  GimpImage *image = fixture->image;
  GimpLayer *layer = new_layer (image, 80, 80, 0, 0, 250);
  GimpLayer *group;

  gimp_image_add_layer (image, layer, NULL, 0, TRUE);

  group = gimp_image_add_frame (image, GEGL_RECTANGLE (10, 10, 40, 40),
                                TRUE, layer);
  g_assert_true (gimp_item_get_parent (GIMP_ITEM (layer)) ==
                 GIMP_ITEM (group));

  assert_pixel (image, 30, 30, 0, 0, 250, 255);
  assert_pixel (image, 11, 11, 200, 100, 50, 255);
  assert_pixel (image, 60, 30, 200, 100, 50, 255);

  gimp_image_undo (image);
  g_assert_null (gimp_item_get_parent (GIMP_ITEM (layer)));
  assert_pixel (image, 60, 30, 0, 0, 250, 255);
}

static void
artboard (Fixture       *fixture,
          gconstpointer  data)
{
  GimpImage     *image   = fixture->image;
  GimpContext   *context = gimp_get_user_context (fixture->gimp);
  GimpLayer     *group;
  GeglRectangle  rect;
  GList         *artboards;

  add_mark (image, GIMP_MARK_COUNT, 5, 5, 0, 0, NULL);

  group = gimp_image_add_artboard (image, context,
                                   GEGL_RECTANGLE (250, -20, 100, 80), TRUE);
  g_assert_true (gimp_layer_is_artboard (group));

  /*  the image grew to the right and to the top  */
  g_assert_cmpint (gimp_image_get_width (image),  >=, 350);
  g_assert_cmpint (gimp_image_get_height (image), >=, HEIGHT + 20);

  g_assert_true (gimp_frame_get_rect (group, &rect));
  g_assert_cmpint (rect.width, ==, 100);
  g_assert_cmpint (rect.height, ==, 80);
  g_assert_cmpint (rect.x, >=, 250);
  g_assert_cmpint (rect.y, >=, 0);
  g_assert_cmpint (rect.y + rect.height, <=, gimp_image_get_height (image));

  assert_pixel (image, rect.x + 50, rect.y + 40, 255, 255, 255, 255);
  assert_pixel (image, rect.x - 10, rect.y + 40, 0, 0, 0, 0);
  assert_mark (image, GIMP_MARK_COUNT, 0, 5, 5 + 20 + rect.y, 0, 0);

  artboards = gimp_image_get_artboards (image);
  g_assert_cmpint (g_list_length (artboards), ==, 1);
  g_list_free (artboards);

  gimp_image_undo (image);
  g_assert_cmpint (gimp_image_get_width (image),    ==, WIDTH);
  g_assert_cmpint (gimp_image_get_height (image),   ==, HEIGHT);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);
}

/*  a rectangle gives the same as an ordinary crop, also with layers of
 *  another size, with groups and with masks
 */
static void
perspective_crop (Fixture       *fixture,
                  gconstpointer  data)
{
  GimpImage         *image   = fixture->image;
  GimpContext       *context = gimp_get_user_context (fixture->gimp);
  const GimpVector2  rect[4] = { { 40, 20 }, { 140, 20 }, { 140, 80 }, { 40, 80 } };
  const GimpVector2  quad[4] = { { 40, 20 }, { 140, 10 }, { 160, 90 }, { 20, 80 } };
  const GimpVector2  bad[4]  = { { 40, 20 }, { 140, 80 }, { 140, 20 }, { 40, 80 } };
  GimpLayer         *group;
  GimpLayer         *child;
  GimpLayerMask     *mask;

  fill (fixture->layer, 0, 0, 90, HEIGHT, 0, 0, 0);

  group = gimp_group_layer_new (image);
  gimp_image_add_layer (image, group, NULL, 0, TRUE);
  child = new_layer (image, 30, 20, 0, 250, 0);
  gimp_item_set_offset (GIMP_ITEM (child), 60, 40);
  gimp_image_add_layer (image, child, group, 0, TRUE);
  mask = gimp_layer_create_mask (child, GIMP_ADD_MASK_WHITE, NULL);
  gimp_layer_add_mask (child, mask, TRUE, TRUE, NULL);

  g_assert_true (gimp_image_perspective_crop (image, context, rect, 100, 60,
                                              GIMP_INTERPOLATION_LINEAR,
                                              NULL));

  g_assert_cmpint (gimp_image_get_width (image),  ==, 100);
  g_assert_cmpint (gimp_image_get_height (image), ==, 60);
  assert_pixel (image, 10, 10, 0, 0, 0, 255);
  assert_pixel (image, 80, 10, 200, 100, 50, 255);
  assert_pixel (image, 30, 30, 0, 250, 0, 255);
  assert_pixel (image, 15, 30, 0, 0, 0, 255);
  assert_pixel (image, 30, 45, 0, 0, 0, 255);

  gimp_image_undo (image);
  g_assert_cmpint (gimp_image_get_width (image),  ==, WIDTH);
  g_assert_cmpint (gimp_image_get_height (image), ==, HEIGHT);
  assert_pixel (image, 70, 50, 0, 250, 0, 255);
  assert_pixel (image, 199, 99, 200, 100, 50, 255);

  /*  a real quadrangle is filled to its corners  */
  g_assert_true (gimp_image_perspective_crop (image, context, quad, 120, 70,
                                              GIMP_INTERPOLATION_LINEAR,
                                              NULL));
  assert_pixel (image, 1,   1,  0,   0,   0,  255);
  assert_pixel (image, 118, 1,  200, 100, 50, 255);
  assert_pixel (image, 118, 68, 200, 100, 50, 255);
  assert_pixel (image, 1,   68, 0,   0,   0,  255);
  gimp_image_undo (image);

  /*  crossed sides are refused  */
  g_assert_false (gimp_image_perspective_crop (image, context, bad, 100, 60,
                                               GIMP_INTERPOLATION_LINEAR,
                                               NULL));
  g_assert_cmpint (gimp_image_get_width (image), ==, WIDTH);
}

static gdouble
distance_to_stroke (GArray  *line,
                    gdouble  x,
                    gdouble  y)
{
  gdouble best = G_MAXDOUBLE;
  gint    i;

  for (i = 0; i + 1 < line->len; i++)
    {
      GimpCoords *a  = &g_array_index (line, GimpCoords, i);
      GimpCoords *b  = &g_array_index (line, GimpCoords, i + 1);
      gdouble     dx = b->x - a->x;
      gdouble     dy = b->y - a->y;
      gdouble     l  = dx * dx + dy * dy;
      gdouble     t  = l > 0 ? ((x - a->x) * dx + (y - a->y) * dy) / l : 0;

      t    = CLAMP (t, 0.0, 1.0);
      best = MIN (best, hypot (a->x + t * dx - x, a->y + t * dy - y));
    }

  return best;
}

static gint
count_anchors (GimpStroke *stroke)
{
  GList *anchors = gimp_stroke_get_draw_anchors (stroke);
  gint   n       = g_list_length (anchors);

  g_list_free (anchors);

  return n;
}

/*  few anchors, but close to the line that was drawn  */
static void
fitted_path (Fixture       *fixture,
             gconstpointer  data)
{
  GimpCoords  points[200];
  GimpStroke *stroke;
  GArray     *line;
  gboolean    closed;
  gint        i;

  memset (points, 0, sizeof (points));

  for (i = 0; i < 200; i++)
    {
      points[i].x = i;
      points[i].y = 50.0 + 30.0 * sin (i / 20.0);
      points[i].pressure = 1.0;
    }

  stroke = gimp_bezier_stroke_new_fitted (points, 200, 1.0, FALSE);
  g_assert_nonnull (stroke);
  g_assert_cmpint (count_anchors (stroke), <, 20);

  line = gimp_stroke_interpolate (stroke, 0.1, &closed);
  g_assert_false (closed);

  for (i = 0; i < 200; i++)
    g_assert_cmpfloat (distance_to_stroke (line, points[i].x, points[i].y),
                       <, 1.5);

  g_array_free (line, TRUE);
  g_object_unref (stroke);

  /*  a click without any movement must not crash  */
  stroke = gimp_bezier_stroke_new_fitted (points, 1, 1.0, FALSE);
  g_clear_object (&stroke);
  points[1] = points[0];
  stroke = gimp_bezier_stroke_new_fitted (points, 2, 1.0, TRUE);
  g_clear_object (&stroke);
}

static void
smooth_path (Fixture       *fixture,
             gconstpointer  data)
{
  GimpCoords  points[4];
  gboolean    corners[4] = { FALSE, };
  GimpStroke *stroke;
  GArray     *line;
  gboolean    closed;
  gint        i;

  memset (points, 0, sizeof (points));
  points[0].x = 10;  points[0].y = 10;
  points[1].x = 90;  points[1].y = 10;
  points[2].x = 90;  points[2].y = 90;
  points[3].x = 10;  points[3].y = 90;

  stroke = gimp_bezier_stroke_new_smooth (points, corners, 4, TRUE);
  g_assert_cmpint (count_anchors (stroke), ==, 4);
  line = gimp_stroke_interpolate (stroke, 0.1, &closed);
  g_assert_true (closed);

  for (i = 0; i < 4; i++)
    g_assert_cmpfloat (distance_to_stroke (line, points[i].x, points[i].y),
                       <, 0.5);

  /*  the sides are round  */
  g_assert_cmpfloat (distance_to_stroke (line, 50, 10), >, 5.0);
  g_array_free (line, TRUE);
  g_object_unref (stroke);

  for (i = 0; i < 4; i++)
    corners[i] = TRUE;

  stroke = gimp_bezier_stroke_new_smooth (points, corners, 4, TRUE);
  line   = gimp_stroke_interpolate (stroke, 0.1, &closed);
  g_assert_cmpfloat (distance_to_stroke (line, 50, 10), <, 0.5);
  g_array_free (line, TRUE);
  g_object_unref (stroke);
}

int
main (int    argc,
      char **argv)
{
  Gimp *gimp;
  int   result;

  g_test_init (&argc, &argv, NULL);

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_SRCDIR",
                                       "app/tests/gimpdir");

  gimp = gimp_init_for_testing ();

  ADD_TEST (marks_undo);
  ADD_TEST (marks_follow);
  ADD_TEST (slices_from_guides);
  ADD_TEST (export_slices);
  ADD_TEST (frame);
  ADD_TEST (frame_from_layer);
  ADD_TEST (save_and_load);
  ADD_TEST (artboard);
  ADD_TEST (perspective_crop);
  ADD_TEST (fitted_path);
  ADD_TEST (smooth_path);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
