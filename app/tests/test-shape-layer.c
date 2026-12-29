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

/* test-shape-layer.c — Drawn shapes stay where they belong when they get another
 * size, and a QR code is picked as one thing.
 *
 * tests:   app/path/gimpvectorlayer.c, app/core/gimpimage-pick-item.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-29 | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpgrouplayer.h"
#include "core/gimpimage.h"
#include "core/gimpimage-pick-item.h"
#include "core/gimpimage-scale.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimpstrokeoptions.h"

#include "path/gimpbezierstroke.h"
#include "path/gimppath.h"
#include "path/gimpvectorlayer.h"
#include "path/gimpvectorlayeroptions.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


static Gimp *gimp = NULL;


static GimpImage *
new_image (void)
{
  return gimp_image_new (gimp, 800, 600, GIMP_RGB, GIMP_PRECISION_U8_NON_LINEAR);
}

/*  a filled box  */
static GimpLayer *
add_box (GimpImage *image,
         GimpLayer *parent,
         gdouble    x,
         gdouble    y,
         gdouble    width,
         gdouble    height,
         gdouble    outline)
{
  GimpContext     *context = gimp_get_user_context (gimp);
  GimpPath        *path    = gimp_path_new (image, "box");
  GimpCoords       coords  = GIMP_COORDS_DEFAULT_VALUES;
  GimpVectorLayer *layer;
  GimpStroke      *stroke;

  coords.x = x;
  coords.y = y;
  stroke = gimp_bezier_stroke_new_moveto (&coords);
  coords.x += width;
  gimp_bezier_stroke_lineto (stroke, &coords);
  coords.y += height;
  gimp_bezier_stroke_lineto (stroke, &coords);
  coords.x -= width;
  gimp_bezier_stroke_lineto (stroke, &coords);
  gimp_stroke_close (stroke);
  gimp_path_stroke_add (path, stroke);
  g_object_unref (stroke);

  gimp_image_add_path (image, path, NULL, -1, FALSE);

  layer = gimp_vector_layer_new (image, path, context);
  g_object_set (gimp_vector_layer_get_options (layer),
                "enable-fill",   TRUE,
                "enable-stroke", outline > 0.0,
                NULL);
  if (outline > 0.0)
    g_object_set (gimp_vector_layer_get_options (layer)->stroke_options,
                  "width", outline, NULL);

  gimp_image_add_layer (image, GIMP_LAYER (layer), parent, 0, FALSE);
  gimp_vector_layer_refresh (layer);

  return GIMP_LAYER (layer);
}

static void
assert_box (GimpLayer *layer,
            gint       x,
            gint       y,
            gint       width,
            gint       height)
{
  gint off_x, off_y;

  gimp_item_get_offset (GIMP_ITEM (layer), &off_x, &off_y);

  g_assert_cmpint (ABS (off_x - x), <=, 1);
  g_assert_cmpint (ABS (off_y - y), <=, 1);
  g_assert_cmpint (ABS (gimp_item_get_width  (GIMP_ITEM (layer)) - width),  <=, 1);
  g_assert_cmpint (ABS (gimp_item_get_height (GIMP_ITEM (layer)) - height), <=, 1);
}

static void
resize_after_move (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = add_box (image, NULL, 500, 400, 100, 60, 0.0);

  assert_box (layer, 500, 400, 100, 60);

  gimp_item_translate (GIMP_ITEM (layer), -300, -200, TRUE);
  assert_box (layer, 200, 200, 100, 60);

  gimp_item_scale (GIMP_ITEM (layer), 200, 120, 100, 140,
                   GIMP_INTERPOLATION_CUBIC, NULL);
  assert_box (layer, 100, 140, 200, 120);

  g_assert_true (gimp_image_undo (image));
  assert_box (layer, 200, 200, 100, 60);

  g_object_unref (image);
}

static void
resize_with_outline (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = add_box (image, NULL, 300, 200, 100, 60, 10.0);

  assert_box (layer, 295, 195, 110, 70);

  gimp_item_scale (GIMP_ITEM (layer), 210, 130, 295, 195,
                   GIMP_INTERPOLATION_CUBIC, NULL);
  assert_box (layer, 295, 195, 210, 130);

  g_object_unref (image);
}

static void
resize_image (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = add_box (image, NULL, 300, 200, 100, 60, 0.0);

  gimp_image_scale (image, 1600, 1200, GIMP_INTERPOLATION_CUBIC, NULL);
  assert_box (layer, 600, 400, 200, 120);

  g_object_unref (image);
}

static void
code_is_one_thing (void)
{
  GimpImage    *image = new_image ();
  GimpLayer    *group = gimp_group_layer_new (image);
  GimpLayer    *below = add_box (image, NULL, 0, 0, 800, 600, 0.0);
  GimpParasite *note;

  gimp_image_add_layer (image, group, NULL, 0, FALSE);
  add_box (image, group, 100, 100, 200, 200, 0.0);
  add_box (image, group, 120, 120, 50, 50, 0.0);

  /*  any other group: what was clicked  */
  g_assert_true (gimp_image_pick_layer (image, 140, 140, NULL) != group);

  note = gimp_parasite_new ("gimpcraft-qr-code", GIMP_PARASITE_PERSISTENT, 3, "{}");
  gimp_item_parasite_attach (GIMP_ITEM (group), note, FALSE);
  gimp_parasite_free (note);

  g_assert_true (gimp_image_pick_layer (image, 140, 140, NULL)  == group);
  g_assert_true (gimp_image_pick_layer (image, 250, 250, NULL)  == group);
  g_assert_true (gimp_image_pick_layer (image, 140, 140, group) == below);
  g_assert_true (gimp_image_pick_layer (image, 500, 500, NULL)  == below);

  gimp_item_scale (GIMP_ITEM (group), 100, 100, 400, 300,
                   GIMP_INTERPOLATION_CUBIC, NULL);
  assert_box (group, 400, 300, 100, 100);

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

  g_test_add_func ("/gimp-shape-layer/resize-after-move",   resize_after_move);
  g_test_add_func ("/gimp-shape-layer/resize-with-outline", resize_with_outline);
  g_test_add_func ("/gimp-shape-layer/resize-image",        resize_image);
  g_test_add_func ("/gimp-shape-layer/code-is-one-thing",   code_is_one_thing);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
