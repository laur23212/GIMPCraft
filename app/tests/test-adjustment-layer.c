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

/* test-adjustment-layer.c — Tests the layers which change the colors of
 * what is below them.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * related: app/core/gimpadjustmentlayer.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | adjustment layers | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimp-edit.h"
#include "core/gimpadjustmentlayer.h"
#include "core/gimpchannel-select.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpdrawable-filters.h"
#include "core/gimpdrawable-histogram.h"
#include "core/gimpdrawablefilter.h"
#include "core/gimphistogram.h"
#include "core/gimpimage.h"
#include "core/gimpimage-convert-type.h"
#include "core/gimpimage-crop.h"
#include "core/gimpimage-flip.h"
#include "core/gimpimage-merge.h"
#include "core/gimpimage-resize.h"
#include "core/gimpimage-rotate.h"
#include "core/gimpimage-scale.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer-new.h"
#include "core/gimplayermask.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"

#include "file/file-open.h"
#include "file/file-save.h"

#include "plug-in/gimppluginmanager-file.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  64
#define HEIGHT 48
#define INVERT "gegl:invert-gamma"


static Gimp *gimp = NULL;


static GimpLayer *
add_photo (GimpImage   *image,
           GimpLayer   *parent,
           const gchar *name,
           gint         x,
           gint         y,
           gint         width,
           gint         height)
{
  GimpLayer  *layer;
  GeglBuffer *buffer;
  guchar     *pixels = g_new (guchar, width * height * 4);

  for (gint i = 0; i < width * height; i++)
    {
      pixels[4 * i + 0] = 20 + 3 * (i % width);
      pixels[4 * i + 1] = 30 + 4 * (i / width);
      pixels[4 * i + 2] = 90 + (i * 7) % 60;
      pixels[4 * i + 3] = 255;
    }

  layer  = gimp_layer_new (image, width, height,
                           gimp_image_get_layer_format (image, TRUE),
                           name, 1.0, GIMP_LAYER_MODE_NORMAL);
  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));

  gegl_buffer_set (buffer, GEGL_RECTANGLE (0, 0, width, height), 0,
                   babl_format ("R'G'B'A u8"), pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  gimp_item_set_offset (GIMP_ITEM (layer), x, y);
  gimp_image_add_layer (image, layer, parent, 0, TRUE);

  return layer;
}

static GimpImage *
new_image (void)
{
  GimpImage *image = gimp_create_image (gimp, WIDTH, HEIGHT, GIMP_RGB,
                                        GIMP_PRECISION_U8_NON_LINEAR, FALSE);

  add_photo (image, NULL, "photo", 0, 0, WIDTH, HEIGHT);

  return image;
}

/*  what one sees on the canvas  */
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
    {
      /*  one can't see the color of a transparent pixel  */
      if (a[i | 3] == 0 && b[i | 3] == 0)
        continue;

      max = MAX (max, ABS (a[i] - b[i]));
    }

  return max;
}

static void
assert_looks_like (GimpImage    *image,
                   const guchar *expected,
                   gint          tolerance)
{
  guchar *pixels   = look (image);
  gint    width    = gimp_image_get_width  (image);
  gint    n_pixels = width * gimp_image_get_height (image);

  for (gint i = 0; i < n_pixels; i++)
    {
      const guchar *p = pixels   + 4 * i;
      const guchar *e = expected + 4 * i;

      if (get_difference (p, e, 1) > tolerance)
        g_error ("at %d, %d: %d %d %d %d instead of %d %d %d %d",
                 i % width, i / width,
                 p[0], p[1], p[2], p[3], e[0], e[1], e[2], e[3]);
    }

  g_free (pixels);
}

/*  pixels, inverted inside of a rectangle  */
static guchar *
invert (const guchar *pixels,
        gint          width,
        gint          height,
        gint          x,
        gint          y,
        gint          w,
        gint          h)
{
  guchar *result = g_memdup2 (pixels, width * height * 4);

  for (gint row = MAX (y, 0); row < MIN (y + h, height); row++)
    for (gint col = MAX (x, 0); col < MIN (x + w, width); col++)
      for (gint c = 0; c < 3; c++)
        {
          guchar *p = result + 4 * (row * width + col) + c;

          *p = 255 - *p;
        }

  return result;
}

static void
select_rectangle (GimpImage *image,
                  gint       x,
                  gint       y,
                  gint       w,
                  gint       h)
{
  gimp_channel_select_rectangle (gimp_image_get_mask (image), x, y, w, h,
                                 GIMP_CHANNEL_OP_REPLACE, FALSE, 0, 0, TRUE);
}

static GimpLayer *
add_invert (GimpImage *image)
{
  return gimp_adjustment_layer_add_new (image, "Invert", INVERT, "gimp-invert");
}

static void
paint_mask (GimpLayer *layer,
            gint       x,
            gint       y,
            gint       w,
            gint       h,
            gdouble    value)
{
  GimpDrawable  *mask  = GIMP_DRAWABLE (gimp_layer_get_mask (layer));
  GeglColor     *color = gegl_color_new (NULL);
  GeglRectangle  rect  = { 0, };

  /*  x and y are positions on the canvas  */
  x -= gimp_item_get_offset_x (GIMP_ITEM (mask));
  y -= gimp_item_get_offset_y (GIMP_ITEM (mask));

  if (! gegl_rectangle_intersect (&rect, GEGL_RECTANGLE (x, y, w, h),
                                  gegl_buffer_get_extent (gimp_drawable_get_buffer (mask))))
    g_assert_not_reached ();

  gimp_drawable_push_undo (mask, "Paint", NULL,
                           rect.x, rect.y, rect.width, rect.height);

  gegl_color_set_pixel (color, babl_format ("Y double"), &value);
  gegl_buffer_set_color (gimp_drawable_get_buffer (mask), &rect, color);
  g_object_unref (color);

  gimp_drawable_update (mask, rect.x, rect.y, rect.width, rect.height);
}

static void
assert_covers_canvas (GimpImage *image)
{
  GList *layers = gimp_image_get_layer_list (image);

  for (GList *iter = layers; iter; iter = iter->next)
    {
      GimpItem      *item = iter->data;
      GimpItem      *mask;
      GeglRectangle  canvas = { 0, };
      GeglRectangle  bounds;

      if (! GIMP_IS_ADJUSTMENT_LAYER (item))
        continue;

      canvas.width  = gimp_image_get_width  (image);
      canvas.height = gimp_image_get_height (image);

      gimp_item_get_offset (item, &bounds.x, &bounds.y);
      bounds.width  = gimp_item_get_width  (item);
      bounds.height = gimp_item_get_height (item);

      g_test_message ("%s: %d %d %d %d", gimp_object_get_name (item),
                      bounds.x, bounds.y, bounds.width, bounds.height);

      g_assert_true (gegl_rectangle_contains (&bounds, &canvas));

      mask = GIMP_ITEM (gimp_layer_get_mask (GIMP_LAYER (item)));

      if (mask)
        {
          g_assert_cmpint (gimp_item_get_offset_x (mask), ==, bounds.x);
          g_assert_cmpint (gimp_item_get_offset_y (mask), ==, bounds.y);
          g_assert_cmpint (gimp_item_get_width    (mask), ==, bounds.width);
          g_assert_cmpint (gimp_item_get_height   (mask), ==, bounds.height);
        }
    }

  g_list_free (layers);
}


/*  the tests  */

static void
everywhere (void)
{
  GimpImage *image  = new_image ();
  guchar    *before = look (image);
  guchar    *after  = invert (before, WIDTH, HEIGHT, 0, 0, WIDTH, HEIGHT);
  GimpLayer *layer  = add_invert (image);

  g_assert_true (GIMP_IS_ADJUSTMENT_LAYER (layer));
  g_assert_nonnull (gimp_layer_get_mask (layer));
  g_assert_cmpint (gimp_item_get_index (GIMP_ITEM (layer)), ==, 0);
  g_assert_nonnull (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer)));
  assert_looks_like (image, after, 1);

  gimp_item_set_visible (GIMP_ITEM (layer), FALSE, TRUE);
  assert_looks_like (image, before, 0);
  gimp_item_set_visible (GIMP_ITEM (layer), TRUE, TRUE);
  assert_looks_like (image, after, 1);

  /*  the filter can be turned off, too  */
  gimp_filter_set_active (GIMP_FILTER (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer))),
                          FALSE);
  assert_looks_like (image, before, 0);
  gimp_filter_set_active (GIMP_FILTER (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer))),
                          TRUE);
  assert_looks_like (image, after, 1);

  /*  half of it  */
  gimp_layer_set_opacity (layer, 0.5, TRUE);
  {
    guchar *half = look (image);

    for (gint i = 0; i < 4 * WIDTH * HEIGHT; i++)
      if (i % 4 != 3)
        {
          g_assert_cmpint (half[i], >=, MIN (before[i], after[i]) - 1);
          g_assert_cmpint (half[i], <=, MAX (before[i], after[i]) + 1);
        }
    g_assert_cmpint (get_difference (half, before, WIDTH * HEIGHT), >, 20);
    g_free (half);
  }

  g_free (before);
  g_free (after);
  g_object_unref (image);
}

static void
normal_mode_and_transparency (void)
{
  GimpImage *image = gimp_create_image (gimp, WIDTH, HEIGHT, GIMP_RGB,
                                        GIMP_PRECISION_U8_NON_LINEAR, FALSE);
  GimpLayer *photo = add_photo (image, NULL, "photo", 10, 8, 30, 20);
  GimpLayer *layer;
  guchar    *before;
  guchar    *after;

  gimp_layer_set_opacity (photo, 0.5, FALSE);
  before = look (image);
  after  = invert (before, WIDTH, HEIGHT, 10, 8, 30, 20);

  layer = add_invert (image);
  assert_looks_like (image, after, 1);

  /*  neither more nor less transparent in normal mode  */
  gimp_layer_set_mode (layer, GIMP_LAYER_MODE_NORMAL, FALSE);
  assert_looks_like (image, after, 1);

  /*  other modes don't fill the transparent parts either  */
  gimp_layer_set_mode (layer, GIMP_LAYER_MODE_MULTIPLY, FALSE);
  {
    guchar *multiplied = look (image);

    for (gint i = 0; i < WIDTH * HEIGHT; i++)
      g_assert_cmpint (ABS (multiplied[4 * i + 3] - before[4 * i + 3]), <=, 1);

    g_assert_cmpint (get_difference (multiplied, before, WIDTH * HEIGHT), >, 20);
    g_free (multiplied);
  }

  g_free (before);
  g_free (after);
  g_object_unref (image);
}

static void
selection (void)
{
  GimpImage *image  = new_image ();
  guchar    *before = look (image);
  guchar    *after  = invert (before, WIDTH, HEIGHT, 12, 10, 20, 15);
  GimpLayer *layer;

  select_rectangle (image, 12, 10, 20, 15);
  layer = add_invert (image);

  g_assert_true (gimp_channel_is_empty (gimp_image_get_mask (image)));
  assert_looks_like (image, after, 1);

  /*  one step back, one step forward  */
  g_assert_true (gimp_image_undo (image));
  assert_looks_like (image, before, 0);
  g_assert_false (gimp_channel_is_empty (gimp_image_get_mask (image)));
  g_assert_true (gimp_image_redo (image));
  assert_looks_like (image, after, 1);

  /*  a new selection doesn't change what is there  */
  select_rectangle (image, 0, 0, 5, 5);
  assert_looks_like (image, after, 1);

  /*  painting on the mask does  */
  paint_mask (layer, 12, 10, 20, 15, 0.0);
  assert_looks_like (image, before, 1);

  g_free (before);
  g_free (after);
  g_object_unref (image);
}

static void
new_settings (void)
{
  GimpImage          *image  = new_image ();
  guchar             *before = look (image);
  guchar             *brighter;
  GimpLayer          *layer;
  GimpDrawableFilter *filter;
  const gchar        *names[] = { "exposure", NULL };
  GimpValueArray     *values  = gimp_value_array_new (1);
  GValue              value   = G_VALUE_INIT;
  const gchar        *no_names[]  = { NULL };
  GimpDrawable       *no_inputs[] = { NULL };
  GError             *error       = NULL;

  layer  = gimp_adjustment_layer_add_new (image, "Exposure", "gegl:exposure",
                                          "gimp-tool-exposure");
  filter = gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer));

  assert_looks_like (image, before, 1);

  g_value_init (&value, G_TYPE_DOUBLE);

  for (gint i = 0; i < 2; i++)
    {
      g_value_set_double (&value, i == 0 ? 1.0 : 0.0);
      gimp_value_array_append (values, &value);

      gimp_drawable_filter_update (filter, names, values, 1.0,
                                   GIMP_LAYER_MODE_REPLACE,
                                   GIMP_LAYER_COLOR_SPACE_AUTO,
                                   GIMP_LAYER_COLOR_SPACE_AUTO,
                                   GIMP_LAYER_COMPOSITE_AUTO,
                                   no_names, no_inputs,
                                   &error);
      g_assert_no_error (error);
      gimp_value_array_remove (values, 0);

      brighter = look (image);
      if (i == 0)
        g_assert_cmpint (brighter[4 * 700], >, before[4 * 700] + 15);
      else
        g_assert_cmpint (get_difference (brighter, before, WIDTH * HEIGHT), <=, 1);
      g_free (brighter);
    }

  /*  the ones which have settings of their own  */
  {
    const gchar *operations[] =
      {
        "gimp:brightness-contrast", "gimp:levels", "gimp:curves",
        "gimp:hue-saturation", "gimp:color-balance"
      };

    for (gint i = 0; i < G_N_ELEMENTS (operations); i++)
      {
        layer = gimp_adjustment_layer_add_new (image, operations[i],
                                               operations[i], NULL);
        g_assert_true (gimp_drawable_has_visible_filters (GIMP_DRAWABLE (layer)));
        assert_looks_like (image, before, 3);
      }
  }

  gimp_value_array_unref (values);
  g_free (before);
  g_object_unref (image);
}

static void
nothing_inside (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = add_invert (image);
  GimpLayer *photo;

  g_assert_false (gimp_viewable_takes_children (GIMP_VIEWABLE (layer)));

  /*  it is the selected layer, a new one goes above it  */
  photo = gimp_layer_new (image, 10, 10,
                          gimp_image_get_layer_format (image, TRUE),
                          "new", 1.0, GIMP_LAYER_MODE_NORMAL);
  gimp_image_add_layer (image, photo, GIMP_IMAGE_ACTIVE_PARENT, -1, TRUE);

  g_assert_null (gimp_item_get_parent (GIMP_ITEM (photo)));
  g_assert_cmpint (gimp_item_get_index (GIMP_ITEM (photo)), ==, 0);
  g_assert_cmpint (gimp_item_get_index (GIMP_ITEM (layer)), ==, 1);

  g_object_unref (image);
}

static void
canvas (void)
{
  GimpContext *context = gimp_get_user_context (gimp);
  GimpImage   *image   = new_image ();
  guchar      *before;
  guchar      *after;

  /*  up to the edge of the canvas  */
  select_rectangle (image, 30, 0, WIDTH - 30, HEIGHT);
  add_invert (image);

  gimp_image_resize (image, context, WIDTH + 20, HEIGHT + 12, 6, 5, NULL);
  assert_covers_canvas (image);

  add_photo (image, NULL, "larger", 0, 0, WIDTH + 20, HEIGHT + 12);
  gimp_image_reorder_item (image, gimp_image_get_layer_iter (image)->data,
                           NULL, 2, FALSE, NULL);

  gimp_image_reorder_item (image,
                           GIMP_ITEM (gimp_image_get_layer_iter (image)->next->data),
                           NULL, 2, FALSE, NULL);
  gimp_item_set_visible (gimp_image_get_layer_iter (image)->data, FALSE, FALSE);
  before = look (image);
  gimp_item_set_visible (gimp_image_get_layer_iter (image)->data, TRUE, FALSE);
  after = invert (before, WIDTH + 20, HEIGHT + 12,
                  36, 0, WIDTH, HEIGHT + 12);
  assert_looks_like (image, after, 1);

  g_free (before);
  g_free (after);
  g_object_unref (image);
}

/*  Merging and flattening must not change what one sees  */
static void
merging (void)
{
  GimpContext *context = gimp_get_user_context (gimp);

  for (gint i = 0; i < 5; i++)
    {
      GimpImage *image = new_image ();
      GimpLayer *small;
      GimpLayer *layer;
      GimpLayer *merged = NULL;
      GError    *error  = NULL;
      guchar    *before;
      gint       n_layers;

      small = add_photo (image, NULL, "small", 12, 9, 30, 25);
      gimp_layer_set_opacity (small, 0.7, FALSE);

      select_rectangle (image, 5, 5, 40, 30);
      layer = add_invert (image);
      add_photo (image, NULL, "top", 30, 20, 20, 10);

      if (i == 3)
        gimp_layer_set_mode (layer, GIMP_LAYER_MODE_MULTIPLY, FALSE);

      before   = look (image);
      n_layers = gimp_image_get_n_layers (image);

      switch (i)
        {
        case 0:
        case 3:
          merged = gimp_image_merge_visible_layers (image, context,
                                                    GIMP_EXPAND_AS_NECESSARY,
                                                    FALSE, FALSE, NULL)->data;
          g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);
          break;

        case 1:
          merged = gimp_image_flatten (image, context, NULL, &error);
          g_assert_no_error (error);
          g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);
          break;

        case 2:
          {
            GList *layers = g_list_prepend (NULL, layer);
            GList *result;

            /*  what is below "small" isn't adjusted any more  */
            gimp_item_set_visible (GIMP_ITEM (gimp_image_get_layer_iter (image)->next->next->next->data),
                                   FALSE, FALSE);
            g_free (before);
            before = look (image);

            result = gimp_image_merge_down (image, layers, context,
                                            GIMP_EXPAND_AS_NECESSARY, NULL,
                                            NULL, &error);
            g_assert_no_error (error);
            g_assert_nonnull (result);
            merged = result->data;

            g_assert_cmpint (gimp_image_get_n_layers (image), ==, n_layers - 1);
            g_assert_cmpint (gimp_item_get_width (GIMP_ITEM (merged)), ==, 30);
            g_assert_cmpint (gimp_item_get_height (GIMP_ITEM (merged)), ==, 25);

            g_list_free (layers);
            g_list_free (result);
          }
          break;

        case 4:
          {
            GList *layers = g_list_prepend (NULL,
                                            gimp_image_get_layer_iter (image)->data);

            /*  there is nothing to merge into  */
            g_assert_null (gimp_image_merge_down (image, layers, context,
                                                  GIMP_EXPAND_AS_NECESSARY,
                                                  NULL, NULL, &error));
            g_assert_nonnull (error);
            g_clear_error (&error);
            g_list_free (layers);
          }
          break;
        }

      if (merged)
        g_assert_false (GIMP_IS_GROUP_LAYER (merged));

      assert_looks_like (image, before, 2);

      if (i != 4)
        {
          g_assert_true (gimp_image_undo (image));
          g_assert_cmpint (gimp_image_get_n_layers (image), ==, n_layers);
          assert_looks_like (image, before, 0);
          g_assert_true (gimp_image_redo (image));
          assert_looks_like (image, before, 2);
        }

      g_free (before);
      g_object_unref (image);
    }
}

static void
group (void)
{
  for (gint pass_through = 0; pass_through < 2; pass_through++)
    {
      GimpImage *image = new_image ();
      GimpLayer *parent;
      GimpLayer *layer;
      guchar    *before;
      guchar    *after;

      parent = gimp_group_layer_new (image);
      gimp_image_add_layer (image, parent, NULL, 0, TRUE);
      gimp_layer_set_mode (parent, pass_through ?
                           GIMP_LAYER_MODE_PASS_THROUGH :
                           GIMP_LAYER_MODE_NORMAL, FALSE);

      add_photo (image, parent, "inside", 20, 10, 20, 20);
      before = look (image);

      select_rectangle (image, 10, 5, 20, 20);
      layer = add_invert (image);
      g_assert_true (gimp_layer_get_parent (layer) == parent);

      if (pass_through)
        after = invert (before, WIDTH, HEIGHT, 10, 5, 20, 20);
      else
        after = invert (before, WIDTH, HEIGHT, 20, 10, 10, 15);

      assert_looks_like (image, after, 1);

      g_free (before);
      g_free (after);
      g_object_unref (image);
    }
}

static void
histogram (void)
{
  GimpImage     *image     = new_image ();
  GimpHistogram *of_photo  = gimp_histogram_new (GIMP_TRC_NON_LINEAR);
  GimpHistogram *of_layer  = gimp_histogram_new (GIMP_TRC_NON_LINEAR);
  GimpLayer     *photo     = gimp_image_get_layer_iter (image)->data;
  GimpLayer     *layer;

  select_rectangle (image, 12, 10, 20, 15);
  gimp_drawable_calculate_histogram (GIMP_DRAWABLE (photo), of_photo, TRUE);

  layer = add_invert (image);
  gimp_drawable_calculate_histogram (GIMP_DRAWABLE (layer), of_layer, FALSE);

  g_assert_cmpfloat (gimp_histogram_get_count (of_photo, GIMP_HISTOGRAM_RED, 0, 255),
                     ==, 300);
  g_assert_cmpfloat (gimp_histogram_get_count (of_layer, GIMP_HISTOGRAM_RED, 0, 255),
                     ==, 300);
  g_assert_cmpfloat_with_epsilon (gimp_histogram_get_mean (of_photo, GIMP_HISTOGRAM_RED, 0, 255),
                                  gimp_histogram_get_mean (of_layer, GIMP_HISTOGRAM_RED, 0, 255),
                                  0.01);

  g_object_unref (of_photo);
  g_object_unref (of_layer);
  g_object_unref (image);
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

static void
saving (void)
{
  GimpImage *image = new_image ();
  GimpImage *loaded;
  GimpLayer *parent;
  GimpLayer *layer;
  GimpLayer *loaded_layer;
  guchar    *before;

  select_rectangle (image, 12, 10, 20, 15);
  layer = add_invert (image);
  gimp_layer_set_opacity (layer, 0.8, FALSE);
  gimp_item_set_color_tag (GIMP_ITEM (layer), GIMP_COLOR_TAG_RED, FALSE);

  /*  one which is larger than the canvas  */
  gimp_item_translate (GIMP_ITEM (layer), -4, 7, TRUE);

  /*  one in a group, and one without a mask  */
  parent = gimp_group_layer_new (image);
  gimp_image_add_layer (image, parent, NULL, 0, TRUE);
  add_photo (image, parent, "inside", 20, 10, 20, 20);
  add_invert (image);
  layer = add_invert (image);
  gimp_layer_apply_mask (layer, GIMP_MASK_DISCARD, FALSE);
  gimp_layer_set_opacity (layer, 0.3, FALSE);

  before = look (image);
  loaded = save_and_open (image);

  assert_covers_canvas (loaded);
  assert_looks_like (loaded, before, 0);

  g_assert_cmpint (gimp_image_get_n_layers (loaded), ==, 6);

  loaded_layer = gimp_image_get_layer_iter (loaded)->next->data;
  layer        = gimp_image_get_layer_iter (image)->next->data;

  g_assert_true (GIMP_IS_ADJUSTMENT_LAYER (loaded_layer));
  g_assert_cmpstr (gimp_object_get_name (loaded_layer), ==, "Invert");
  g_assert_cmpfloat_with_epsilon (gimp_layer_get_opacity (loaded_layer), 0.8, 1e-6);
  g_assert_cmpint (gimp_item_get_color_tag (GIMP_ITEM (loaded_layer)), ==,
                   GIMP_COLOR_TAG_RED);
  g_assert_cmpint (gimp_item_get_height (GIMP_ITEM (loaded_layer)), ==,
                   gimp_item_get_height (GIMP_ITEM (layer)));
  g_assert_null (gimp_item_parasite_find (GIMP_ITEM (loaded_layer),
                                          GIMP_ADJUSTMENT_LAYER_PARASITE));
  g_assert_nonnull (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (loaded_layer)));

  g_free (before);
  g_object_unref (loaded);
  g_object_unref (image);
}

static void
copy_to_other_image (void)
{
  GimpContext *context = gimp_get_user_context (gimp);
  GimpImage   *image   = new_image ();
  GimpImage   *other;
  GimpLayer   *layer;
  GimpObject  *copy;
  GList       *pasted;
  GList       *layers;
  GError      *error = NULL;
  guchar      *before;
  guchar      *after;

  other  = gimp_create_image (gimp, 100, 80, GIMP_RGB,
                              GIMP_PRECISION_U8_NON_LINEAR, FALSE);
  add_photo (other, NULL, "photo", 0, 0, 100, 80);
  before = look (other);
  after  = invert (before, 100, 80, 0, 0, 100, 80);

  layer  = add_invert (image);
  layers = g_list_prepend (NULL, layer);
  copy   = gimp_edit_copy (image, layers, context, FALSE, &error);
  g_assert_no_error (error);
  g_list_free (layers);

  pasted = gimp_edit_paste (other,
                            gimp_image_get_selected_drawables (other), copy,
                            GIMP_PASTE_TYPE_NEW_LAYER, context, FALSE,
                            0, 0, 100, 80);
  g_assert_nonnull (pasted);
  g_assert_true (GIMP_IS_ADJUSTMENT_LAYER (pasted->data));
  assert_covers_canvas (other);
  assert_looks_like (other, after, 1);

  g_free (before);
  g_free (after);
  g_list_free (pasted);
  g_object_unref (image);
  g_object_unref (other);
}

static void
other_colors (void)
{
  GimpImageBaseType types[] = { GIMP_GRAY, GIMP_INDEXED };

  for (gint i = 0; i < G_N_ELEMENTS (types); i++)
    {
      GimpImage *image = new_image ();
      GError    *error = NULL;
      guchar    *before;

      select_rectangle (image, 12, 10, 20, 15);
      add_invert (image);
      before = look (image);

      if (types[i] == GIMP_GRAY)
        g_assert_true (gimp_image_convert_type (image, types[i], NULL, NULL, &error));
      g_assert_no_error (error);

      g_free (look (image));
      g_assert_true (gimp_image_undo (image));
      if (types[i] == GIMP_GRAY)
        assert_looks_like (image, before, 0);

      g_free (before);
      g_object_unref (image);
    }
}

/*  Do lots of things, and check that undo and redo come back to exactly the
 *  same picture every time
 */
static void
undo_everything (void)
{
  GimpContext *context = gimp_get_user_context (gimp);

  for (gint seed = 0; seed < 30; seed++)
    {
      GRand     *rand   = g_rand_new_with_seed (seed);
      GimpImage *image  = new_image ();
      GPtrArray *looks  = g_ptr_array_new_with_free_func (g_free);
      GimpLayer *parent = gimp_group_layer_new (image);
      gint       n_steps;

      gimp_image_undo_disable (image);
      gimp_image_add_layer (image, parent, NULL, 0, FALSE);
      gimp_layer_set_mode (parent, GIMP_LAYER_MODE_PASS_THROUGH, FALSE);
      add_photo (image, parent, "inside", 20, 10, 20, 20);
      select_rectangle (image, 12, 10, 30, 25);
      add_invert (image);
      gimp_image_undo_enable (image);

      g_ptr_array_add (looks, look (image));

      for (gint step = 0; step < 25; step++)
        {
          GList     *layers      = gimp_image_get_layer_list (image);
          GList     *adjustments = NULL;
          GimpLayer *layer       = NULL;
          gint       width       = gimp_image_get_width  (image);
          gint       height      = gimp_image_get_height (image);
          gint       dx          = g_rand_int_range (rand, -9, 10);
          gint       dy          = g_rand_int_range (rand, -9, 10);
          gint       operation;

          for (GList *iter = layers; iter; iter = iter->next)
            if (GIMP_IS_ADJUSTMENT_LAYER (iter->data))
              adjustments = g_list_prepend (adjustments, iter->data);

          if (adjustments)
            layer = g_list_nth_data (adjustments,
                                     g_rand_int_range (rand, 0, g_list_length (adjustments)));

          gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC, "Step");

          operation = g_rand_int_range (rand, 0, 12);
          g_test_message ("seed %d, step %d, operation %d", seed, step, operation);

          switch (operation)
            {
            case 0:
            case 1:
            case 2:
              if (layer && gimp_layer_get_mask (layer))
                paint_mask (layer,
                            g_rand_int_range (rand, 0, width - 6),
                            g_rand_int_range (rand, 0, height - 6),
                            g_rand_int_range (rand, 1, 20),
                            g_rand_int_range (rand, 1, 20),
                            g_rand_int_range (rand, 0, 3) / 2.0);
              break;

            case 3:
              if (layer)
                gimp_item_translate (GIMP_ITEM (layer), dx, dy, TRUE);
              break;

            case 4:
              gimp_item_translate (GIMP_ITEM (parent), dx, dy, TRUE);
              break;

            case 5:
              gimp_image_resize (image, context,
                                 CLAMP (width + dx, 30, 120),
                                 CLAMP (height + dy, 30, 120),
                                 dy, dx, NULL);
              break;

            case 6:
              if (width > 40 && height > 40)
                gimp_image_crop (image, context, GIMP_FILL_TRANSPARENT,
                                 ABS (dx) / 2, ABS (dy) / 2,
                                 width - ABS (dx), height - ABS (dy), TRUE);
              break;

            case 7:
              gimp_image_scale (image,
                                CLAMP (width + 2 * dx, 30, 120),
                                CLAMP (height + 2 * dy, 30, 120),
                                GIMP_INTERPOLATION_LINEAR, NULL);
              break;

            case 8:
              gimp_image_rotate (image, context, GIMP_ROTATE_DEGREES90, NULL);
              break;

            case 9:
              gimp_image_flip (image, context, GIMP_ORIENTATION_HORIZONTAL, NULL);
              break;

            case 10:
              if (layer)
                {
                  GimpItem *copy = gimp_item_duplicate (GIMP_ITEM (layer),
                                                        G_TYPE_FROM_INSTANCE (layer));

                  gimp_image_add_layer (image, GIMP_LAYER (copy), NULL, 0, TRUE);
                }
              break;

            case 11:
              if (layer && g_list_length (adjustments) > 1)
                gimp_image_remove_layer (image, layer, TRUE, NULL);
              else
                add_invert (image);
              break;
            }

          /*  a step without changes would not be an undo step  */
          gimp_item_set_visible (gimp_image_get_layer_iter (image)->data,
                                 ! gimp_item_get_visible (gimp_image_get_layer_iter (image)->data),
                                 TRUE);
          gimp_item_set_visible (gimp_image_get_layer_iter (image)->data,
                                 ! gimp_item_get_visible (gimp_image_get_layer_iter (image)->data),
                                 TRUE);

          gimp_image_undo_group_end (image);

          assert_covers_canvas (image);
          g_ptr_array_add (looks, look (image));

          g_list_free (adjustments);
          g_list_free (layers);
        }

      n_steps = looks->len - 1;

      for (gint round = 0; round < 2; round++)
        {
          for (gint step = n_steps - 1; step >= 0; step--)
            {
              g_test_message ("undo to %d", step);
              g_assert_true (gimp_image_undo (image));
              assert_covers_canvas (image);
              assert_looks_like (image, g_ptr_array_index (looks, step), 0);
            }

          for (gint step = 1; step <= n_steps; step++)
            {
              g_test_message ("redo to %d", step);
              g_assert_true (gimp_image_redo (image));
              assert_covers_canvas (image);
              assert_looks_like (image, g_ptr_array_index (looks, step), 0);
            }
        }

      g_ptr_array_unref (looks);
      g_rand_free (rand);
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

  g_test_add_func ("/gimp-adjustment-layer/everywhere",       everywhere);
  g_test_add_func ("/gimp-adjustment-layer/transparency",     normal_mode_and_transparency);
  g_test_add_func ("/gimp-adjustment-layer/selection",        selection);
  g_test_add_func ("/gimp-adjustment-layer/new-settings",     new_settings);
  g_test_add_func ("/gimp-adjustment-layer/nothing-inside",   nothing_inside);
  g_test_add_func ("/gimp-adjustment-layer/canvas",           canvas);
  g_test_add_func ("/gimp-adjustment-layer/merging",          merging);
  g_test_add_func ("/gimp-adjustment-layer/group",            group);
  g_test_add_func ("/gimp-adjustment-layer/histogram",        histogram);
  g_test_add_func ("/gimp-adjustment-layer/saving",           saving);
  g_test_add_func ("/gimp-adjustment-layer/copy",             copy_to_other_image);
  g_test_add_func ("/gimp-adjustment-layer/other-colors",     other_colors);
  g_test_add_func ("/gimp-adjustment-layer/undo-everything",  undo_everything);

  result = g_test_run ();

  /*  Don't write files to the source dir  */
  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");

  gimp_exit (gimp, TRUE);

  return result;
}
