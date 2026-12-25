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

/* test-pro-jobs.c — Tests the tools for professionals.
 *
 * tests:   app/core/gimpimage-pro-jobs.c, "gimp:light-color",
 *          "gimp:selective-color", "gimp:color-lookup", "gimp:gradient-map",
 *          "gimp:blend-if"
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
#include "core/gimpdrawablefilter.h"
#include "core/gimpgrouplayer.h"
#include "core/gimpimage.h"
#include "core/gimpimage-pro-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimplayermask.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"

#include "operations/gimpcolorlookup.h"
#include "operations/gimplightcolor.h"

#include "file/file-open.h"
#include "file/file-save.h"

#include "plug-in/gimppluginmanager-file.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  160
#define HEIGHT 120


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


static void
paint_photo (gint x, gint y, gfloat *p)
{
  p[0] = 0.15f + 0.7f * x / WIDTH;
  p[1] = 0.10f + 0.7f * y / HEIGHT;
  p[2] = (x / 5 + y / 5) % 2 ? 0.55f : 0.35f;
}

static void
paint_box (gint x, gint y, gfloat *p)
{
  p[0] = 0.9f;
  p[1] = p[2] = 0.2f;
  p[3] = x >= 40 && x < 100 && y >= 30 && y < 90;
}

static void
paint_blue (gint x, gint y, gfloat *p)
{
  p[0] = p[1] = 0.1f;
  p[2] = 0.9f;
}

/*  The result of an operation, for R'G'B'A float  */
static gfloat *
run (const gfloat  *pixels,
     GeglRectangle  rect,
     GeglRectangle  roi,
     const gchar   *operation,
     const gchar   *first_property,
     ...)
{
  GeglBuffer *src    = gegl_buffer_new (&rect, babl_format ("R'G'B'A float"));
  GeglNode   *graph  = gegl_node_new ();
  gfloat     *result = g_new (gfloat, roi.width * roi.height * 4);
  GeglNode   *source;
  GeglNode   *node;
  va_list     args;

  gegl_buffer_set (src, &rect, 0, babl_format ("R'G'B'A float"), pixels,
                   GEGL_AUTO_ROWSTRIDE);

  source = gegl_node_new_child (graph,
                                "operation", "gegl:buffer-source",
                                "buffer",    src,
                                NULL);
  node   = gegl_node_new_child (graph, "operation", operation, NULL);

  va_start (args, first_property);
  if (first_property)
    gegl_node_set_valist (node, first_property, args);
  va_end (args);

  gegl_node_link (source, node);
  gegl_node_blit (node, 1.0, &roi, babl_format ("R'G'B'A float"), result,
                  GEGL_AUTO_ROWSTRIDE, GEGL_BLIT_DEFAULT);

  g_object_unref (graph);
  g_object_unref (src);

  return result;
}

static gfloat *
run_one (const gfloat *color,
         const gchar  *operation,
         const gchar  *property,
         gdouble       value)
{
  return run (color, *GEGL_RECTANGLE (0, 0, 1, 1), *GEGL_RECTANGLE (0, 0, 1, 1),
              operation, property, value, NULL);
}

static void
light_color (void)
{
  const GeglRectangle   all    = { 0, 0, 400, 300 };
  const GeglRectangle   part   = { 130, 90, 60, 50 };
  gfloat               *pixels = g_new (gfloat, 400 * 300 * 4);
  gfloat               *result;
  gfloat               *piece;
  gint                  x, y, i;
  GimpLightColorValues  zero   = { { 0.0, } };

  for (y = 0; y < 300; y++)
    for (x = 0; x < 400; x++)
      {
        gfloat *p = pixels + 4 * (y * 400 + x);

        paint_photo (x % WIDTH, y % HEIGHT, p);
        p[3] = 1.0f;
      }

  /*  nothing set, nothing changed  */
  result = g_memdup2 (pixels, 400 * 300 * 4 * sizeof (gfloat));
  gimp_light_color_apply (&zero, 400, 300, result, 400, 300);
  for (i = 0; i < 400 * 300 * 4; i++)
    g_assert_cmpfloat_with_epsilon (result[i], pixels[i], 1e-5);
  g_free (result);

  /*  it does not matter in which pieces it is calculated  */
  result = run (pixels, all, all, "gimp:light-color",
                "shadows", 60.0, "highlights", -50.0, "clarity", 50.0,
                "dehaze", 40.0, "exposure", 0.5, "vibrance", 30.0,
                "even-light", 30.0, NULL);
  piece  = run (pixels, all, part, "gimp:light-color",
                "shadows", 60.0, "highlights", -50.0, "clarity", 50.0,
                "dehaze", 40.0, "exposure", 0.5, "vibrance", 30.0,
                "even-light", 30.0, NULL);
  for (y = 0; y < part.height; y++)
    for (x = 0; x < part.width * 4; x++)
      g_assert_cmpfloat_with_epsilon (piece[y * part.width * 4 + x],
                                      result[((y + part.y) * 400 + part.x) * 4 + x],
                                      1e-3);
  g_free (piece);
  g_free (result);

  /*  paper in the shadow gets as white as in the sun, letters stay black  */
  for (y = 0; y < 300; y++)
    for (x = 0; x < 400; x++)
      {
        gfloat *p = pixels + 4 * (y * 400 + x);

        p[0] = p[1] = p[2] = (0.35f + 0.6f * x / 400) * (x % 20 < 3 && y % 12 < 6 ? 0.25f : 1.0f);
      }
  result = run (pixels, all, all, "gimp:light-color", "even-light", 100.0, NULL);
  g_assert_cmpfloat_with_epsilon (result[4 * (150 * 400 + 50)],
                                  result[4 * (150 * 400 + 350)], 0.05);
  g_assert_cmpfloat (result[4 * (146 * 400 + 41)],  <, 0.35);
  g_assert_cmpfloat (result[4 * (146 * 400 + 341)], <, 0.35);
  g_free (result);
  g_free (pixels);

  /*  each one does what its name says, also at its limits  */
  for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
    {
      const gfloat  gray[4]  = { 0.3f, 0.3f, 0.3f, 1.0f };
      const gfloat  color[4] = { 0.6f, 0.45f, 0.5f, 1.0f };
      const gchar  *name     = gimp_light_color_get_name (i);
      gdouble       limit    = gimp_light_color_get_limit (i);
      gfloat       *more     = run_one (gray, "gimp:light-color", name,  limit);
      gfloat       *less     = run_one (gray, "gimp:light-color", name,
                                        i == GIMP_LIGHT_EVEN ? 0.0 : -limit);

      for (x = 0; x < 4; x++)
        {
          g_assert_true (isfinite (more[x]));
          g_assert_true (isfinite (less[x]));
        }

      switch (i)
        {
        case GIMP_LIGHT_EXPOSURE:
        case GIMP_LIGHT_SHADOWS:
        case GIMP_LIGHT_WHITES:
        case GIMP_LIGHT_BLACKS:
          g_assert_cmpfloat (more[1], >, 0.31);
          g_assert_cmpfloat (less[1], <, 0.29);
          break;

        case GIMP_LIGHT_TEMPERATURE:
          g_assert_cmpfloat (more[0], >, more[2] + 0.05);
          g_assert_cmpfloat (less[0], <, less[2] - 0.05);
          break;

        case GIMP_LIGHT_TINT:
          g_assert_cmpfloat (more[1], <, more[0] - 0.02);
          g_assert_cmpfloat (less[1], >, less[0] + 0.02);
          break;

        case GIMP_LIGHT_SATURATION:
        case GIMP_LIGHT_VIBRANCE:
          g_free (more);
          g_free (less);
          more = run_one (color, "gimp:light-color", name,  limit);
          less = run_one (color, "gimp:light-color", name, -limit);
          g_assert_cmpfloat (more[0] - more[1], >, 0.2);
          g_assert_cmpfloat (less[0] - less[1], <, 0.1);
          break;
        }

      g_free (more);
      g_free (less);
    }
}

static void
selective_color (void)
{
  const gfloat  red[4]  = { 0.8f, 0.2f, 0.2f, 1.0f };
  const gfloat  blue[4] = { 0.2f, 0.2f, 0.8f, 1.0f };
  const gfloat  gray[4] = { 0.5f, 0.5f, 0.5f, 1.0f };
  gfloat       *p;

  p = run_one (red, "gimp:selective-color", "reds-cyan", 100.0);
  g_assert_cmpfloat (p[0], <, 0.75);
  g_assert_cmpfloat_with_epsilon (p[1], 0.2, 1e-4);
  g_free (p);

  p = run_one (blue, "gimp:selective-color", "reds-cyan", 100.0);
  g_assert_cmpfloat_with_epsilon (p[0], 0.2, 1e-4);
  g_assert_cmpfloat_with_epsilon (p[2], 0.8, 1e-4);
  g_free (p);

  p = run_one (gray, "gimp:selective-color", "neutrals-yellow", 50.0);
  g_assert_cmpfloat (p[2], <, 0.45);
  g_assert_cmpfloat_with_epsilon (p[0], 0.5, 1e-4);
  g_free (p);

  p = run_one (gray, "gimp:selective-color", "blacks-black", 100.0);
  g_assert_cmpfloat_with_epsilon (p[0], 0.5, 1e-4);
  g_free (p);
}

static void
grading (void)
{
  const gfloat  dark[4]  = { 0.05f, 0.05f, 0.05f, 1.0f };
  const gfloat  light[4] = { 0.95f, 0.95f, 0.95f, 1.0f };
  const gfloat  mid[4]   = { 0.5f,  0.5f,  0.5f,  1.0f };
  gfloat       *p;

  /*  blue shadows and warm lights  */
  p = run_one (dark, "gimp:gradient-map", "midpoint", 0.5);
  g_assert_cmpfloat (p[2], >, p[0]);
  g_free (p);
  p = run_one (light, "gimp:gradient-map", "midpoint", 0.5);
  g_assert_cmpfloat (p[0], >, p[2]);
  g_free (p);

  p = run_one (dark, "gimp:blend-if", "dark-from", 0.0);
  g_assert_cmpfloat (p[3], ==, 1.0);
  g_free (p);
  p = run (dark, *GEGL_RECTANGLE (0, 0, 1, 1), *GEGL_RECTANGLE (0, 0, 1, 1),
           "gimp:blend-if", "dark-from", 51.0, "dark-to", 102.0, NULL);
  g_assert_cmpfloat (p[3], ==, 0.0);
  g_free (p);
  p = run (mid, *GEGL_RECTANGLE (0, 0, 1, 1), *GEGL_RECTANGLE (0, 0, 1, 1),
           "gimp:blend-if", "light-from", 102.0, "light-to", 153.0, NULL);
  g_assert_cmpfloat_with_epsilon (p[3], 0.5, 0.02);
  g_free (p);
  p = run_one (light, "gimp:blend-if", "light-to", 255.0);
  g_assert_cmpfloat (p[3], ==, 1.0);
  g_free (p);
}

static void
color_lookup (void)
{
  const gchar     *bad[] =
  {
    "",
    "LUT_3D_SIZE 2\n0 0 0\n",
    "LUT_3D_SIZE 100000\n0 0 0\n",
    "LUT_3D_SIZE -3\n",
    "0 0 0\n",
    "LUT_1D_SIZE 2\n0 0 0\n1 1\n",
    "LUT_1D_SIZE 2\n0 0 0\n1 1 1\n1 1 1\n",
    "LUT_1D_SIZE 2\nDOMAIN_MAX 0 0 0\n0 0 0\n1 1 1\n"
  };
  /*  red and blue are swapped  */
  const gchar     *swap  = "TITLE \"swap\"\r\n# a note\r\nLUT_3D_SIZE 2\r\n"
                           "0 0 0\r\n0 0 1\r\n0 1 0\r\n0 1 1\r\n"
                           "1 0 0\r\n1 0 1\r\n1 1 0\r\n1 1 1\r\n";
  const gfloat     color[4] = { 0.8f, 0.3f, 0.1f, 0.5f };
  GimpImage       *image;
  GimpImage       *loaded;
  GimpLayer       *layer;
  GimpColorLookup *lookup;
  guchar          *before, *after, *again;
  gfloat          *p;
  gint             i;

  for (i = 0; i < G_N_ELEMENTS (bad); i++)
    {
      GError *error = NULL;

      g_assert_null (gimp_color_lookup_parse (bad[i], &error));
      g_assert_nonnull (error);
      g_clear_error (&error);
    }

  lookup = gimp_color_lookup_parse (swap, NULL);
  g_assert_nonnull (lookup);
  gimp_color_lookup_free (lookup);

  p = run (color, *GEGL_RECTANGLE (0, 0, 1, 1), *GEGL_RECTANGLE (0, 0, 1, 1),
           "gimp:color-lookup", "table", swap, NULL);
  g_assert_cmpfloat_with_epsilon (p[0], 0.1, 1e-3);
  g_assert_cmpfloat_with_epsilon (p[1], 0.3, 1e-3);
  g_assert_cmpfloat_with_epsilon (p[2], 0.8, 1e-3);
  g_assert_cmpfloat_with_epsilon (p[3], 0.5, 1e-3);
  g_free (p);

  /*  the whole grade is saved with the image  */
  image  = new_image (paint_photo);
  before = look (image);
  layer  = gimp_adjustment_layer_add_new (image, "grade", "gimp:color-lookup", NULL);
  gegl_node_set (gimp_drawable_filter_get_operation (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer))),
                 "table", swap, NULL);
  gimp_drawable_filter_apply (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer)), NULL);
  after  = look (image);
  g_assert_cmpint (at (after, 150, 10)[2], ==, at (before, 150, 10)[0]);

  loaded = save_and_open (image);
  again  = look (loaded);
  g_assert_cmpint (get_difference (after, again, WIDTH * HEIGHT), <=, 1);

  g_free (before);
  g_free (after);
  g_free (again);
  g_object_unref (loaded);
  g_object_unref (image);
}

static void
frequencies (void)
{
  GimpImage *image  = new_image (paint_photo);
  GimpLayer *photo  = gimp_image_get_layer_iter (image)->data;
  guchar    *before = look (image);
  guchar    *after;
  GimpLayer *group;

  group = gimp_image_separate_frequencies (image, GIMP_DRAWABLE (photo), 6.0);
  after = look (image);

  g_assert_true (GIMP_IS_GROUP_LAYER (group));
  g_assert_cmpint (gimp_container_get_n_children (gimp_viewable_get_children (GIMP_VIEWABLE (group))), ==, 2);

  /*  both together look like the photo  */
  g_assert_cmpint (get_difference (before, after, WIDTH * HEIGHT), <=, 1);

  g_free (after);
  check_undo (image, before);
  g_free (before);
  g_object_unref (image);
}

static void
dodge_burn (void)
{
  GimpImage *image  = new_image (paint_photo);
  guchar    *before = look (image);
  guchar    *after;

  g_assert_nonnull (gimp_image_add_dodge_burn_layer (image));
  after = look (image);
  g_assert_cmpint (get_difference (before, after, WIDTH * HEIGHT), <=, 1);

  g_free (after);
  check_undo (image, before);
  g_free (before);
  g_object_unref (image);
}

static void
luminosity_masks (void)
{
  GimpImage   *image    = new_image (paint_photo);
  GList       *selected = g_list_copy (gimp_image_get_selected_layers (image));
  GList       *channels;
  gfloat       dark, light;

  gimp_image_add_luminosity_masks (image);
  channels = gimp_image_get_channel_iter (image);
  g_assert_cmpint (g_list_length (channels), ==, 9);
  g_assert_true (g_list_length (gimp_image_get_selected_layers (image)) ==
                 g_list_length (selected));

  /*  the first one is of the lights  */
  gegl_buffer_get (gimp_drawable_get_buffer (channels->data),
                   GEGL_RECTANGLE (2, 2, 1, 1), 1.0, babl_format ("Y float"),
                   &dark, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  gegl_buffer_get (gimp_drawable_get_buffer (channels->data),
                   GEGL_RECTANGLE (155, 115, 1, 1), 1.0, babl_format ("Y float"),
                   &light, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  g_assert_cmpfloat (light, >, dark + 0.4);

  g_assert_true (gimp_image_undo (image));
  g_assert_null (gimp_image_get_channel_iter (image));

  g_list_free (selected);
  g_object_unref (image);
}

static void
clipping_mask (void)
{
  GimpImage *image  = new_image (paint_photo);
  GimpLayer *box    = add_layer (image, paint_box);
  GimpLayer *blue   = add_layer (image, paint_blue);
  GimpLayer *gray;
  GList     *layers = g_list_prepend (NULL, blue);
  guchar    *before = look (image);
  guchar    *after;
  guchar    *photo;

  g_assert_cmpint (at (before, 5, 5)[2], ==, 230);

  g_assert_true (gimp_image_can_clip_layers (image, layers));
  g_assert_true (gimp_image_clip_layers (image, layers));
  g_assert_true (gimp_layer_is_clipped (blue));
  g_assert_false (gimp_layer_is_clipped (box));
  after = look (image);

  /*  only seen in the box, the photo is around it  */
  g_assert_cmpint (at (after, 60, 60)[2], ==, 230);
  g_assert_cmpint (at (after, 5, 5)[2],   <, 200);
  g_free (after);
  check_undo (image, before);

  /*  so is an adjustment, it does not change the photo  */
  gimp_image_release_layers (image, layers);
  g_assert_false (gimp_layer_is_clipped (blue));
  after = look (image);
  g_assert_cmpint (get_difference (before, after, WIDTH * HEIGHT), <=, 1);
  g_free (after);
  g_assert_cmpint (g_list_length (gimp_image_get_layer_iter (image)), ==, 3);

  gimp_image_remove_layer (image, blue, FALSE, NULL);
  photo = look (image);
  layers->data = box;
  gimp_image_set_selected_layers (image, layers);
  gray = gimp_adjustment_layer_add_new (image, "gray", "gimp:light-color", NULL);
  gegl_node_set (gimp_drawable_filter_get_operation (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (gray))),
                 "saturation", -100.0, NULL);
  gimp_drawable_filter_apply (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (gray)), NULL);

  layers->data = gray;
  g_assert_true (gimp_image_clip_layers (image, layers));
  after = look (image);
  g_assert_cmpint (ABS (at (after, 60, 60)[0] - at (after, 60, 60)[2]), <=, 2);
  g_assert_cmpint (ABS (at (after, 120, 20)[0] - at (photo, 120, 20)[0]), <=, 1);
  g_assert_cmpint (ABS (at (after, 120, 20)[2] - at (photo, 120, 20)[2]), <=, 1);

  g_free (photo);
  g_free (after);
  g_free (before);
  g_list_free (layers);
  g_object_unref (image);
}

static void
layer_comps (void)
{
  GimpImage *image = new_image (paint_photo);
  GimpLayer *box   = add_layer (image, paint_box);
  GimpImage *loaded;
  GList     *comps;
  guchar    *with, *without, *pixels;

  gimp_image_save_layer_comp (image, "With [box] = 1");
  with = look (image);

  gimp_item_set_visible (GIMP_ITEM (box), FALSE, TRUE);
  gimp_image_save_layer_comp (image, "Without");
  without = look (image);
  g_assert_cmpint (get_difference (with, without, WIDTH * HEIGHT), >, 50);

  g_assert_true (gimp_image_apply_layer_comp (image, "With [box] = 1"));
  pixels = look (image);
  g_assert_cmpint (get_difference (with, pixels, WIDTH * HEIGHT), ==, 0);
  g_free (pixels);
  g_assert_false (gimp_image_apply_layer_comp (image, "Something else"));

  /*  position and opacity too  */
  gimp_item_translate (GIMP_ITEM (box), 20, 10, TRUE);
  gimp_layer_set_opacity (box, 0.5, TRUE);
  g_assert_true (gimp_image_apply_layer_comp (image, "With [box] = 1"));
  pixels = look (image);
  g_assert_cmpint (get_difference (with, pixels, WIDTH * HEIGHT), ==, 0);
  g_free (pixels);

  loaded = save_and_open (image);
  comps  = gimp_image_get_layer_comps (loaded);
  g_assert_cmpint (g_list_length (comps), ==, 2);
  g_assert_cmpstr (comps->data, ==, "With [box] = 1");
  g_list_free_full (comps, g_free);

  g_assert_true (gimp_image_apply_layer_comp (loaded, "Without"));
  pixels = look (loaded);
  g_assert_cmpint (get_difference (without, pixels, WIDTH * HEIGHT), <=, 1);
  g_free (pixels);

  gimp_image_delete_layer_comp (loaded, "Without");
  comps = gimp_image_get_layer_comps (loaded);
  g_assert_cmpint (g_list_length (comps), ==, 1);
  g_list_free_full (comps, g_free);

  g_free (with);
  g_free (without);
  g_object_unref (loaded);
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

  g_test_add_func ("/gimp-pro-jobs/light-color", light_color);
  g_test_add_func ("/gimp-pro-jobs/selective-color", selective_color);
  g_test_add_func ("/gimp-pro-jobs/grading", grading);
  g_test_add_func ("/gimp-pro-jobs/color-lookup", color_lookup);
  g_test_add_func ("/gimp-pro-jobs/frequencies", frequencies);
  g_test_add_func ("/gimp-pro-jobs/dodge-burn", dodge_burn);
  g_test_add_func ("/gimp-pro-jobs/luminosity-masks", luminosity_masks);
  g_test_add_func ("/gimp-pro-jobs/clipping-mask", clipping_mask);
  g_test_add_func ("/gimp-pro-jobs/layer-comps", layer_comps);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
