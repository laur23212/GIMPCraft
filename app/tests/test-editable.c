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

/* test-editable.c — A flat poster becomes texts and layers again.
 *
 * exports: none
 * used_by: app/tests/meson.build
 * related: app/core/gimpimage-editable.c, app/core/gimptextfinder.cc
 * rules:   none
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | editable pictures | created
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"

#include "widgets/widgets-types.h"

#include "config/gimpcoreconfig.h"

#include "core/gimp.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpdatafactory.h"
#include "core/gimpimage.h"
#include "core/gimpimage-editable.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"
#include "core/gimptextfinder.h"

#include "text/gimpfont.h"
#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WIDTH  900
#define HEIGHT 600
#define N      (WIDTH * HEIGHT)

static Gimp *gimp = NULL;


/*  "R'G'B' float" of what the image looks like  */
static gfloat *
get_look (GimpImage *image)
{
  gfloat *pixels = g_new (gfloat, N * 3);

  gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (image)));
  gegl_buffer_get (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (image))),
                   GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT), 1.0,
                   babl_format ("R'G'B' float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  return pixels;
}

static GimpImage *
new_image (const gfloat *pixels)
{
  GimpImage *image = gimp_image_new (gimp, WIDTH, HEIGHT, GIMP_RGB,
                                     GIMP_PRECISION_U8_NON_LINEAR);
  GimpLayer *layer = gimp_layer_new (image, WIDTH, HEIGHT,
                                     babl_format ("R'G'B' u8"), "Poster",
                                     GIMP_OPACITY_OPAQUE,
                                     GIMP_LAYER_MODE_NORMAL);

  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, WIDTH, HEIGHT), 0,
                   babl_format ("R'G'B' float"), pixels, GEGL_AUTO_ROWSTRIDE);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);

  return image;
}

static GimpFont *
get_font (const gchar *name)
{
  GimpContainer *fonts = gimp_data_factory_get_container (gimp->font_factory);
  gint           i;

  for (i = 0; i < gimp_container_get_n_children (fonts); i++)
    {
      GimpObject *font = gimp_container_get_child_by_index (fonts, i);

      if (! g_strcmp0 (gimp_object_get_name (font), name))
        return GIMP_FONT (font);
    }

  return NULL;
}

static void
poster (void)
{
  static const struct
  {
    const gchar *text;
    const gchar *font;
    gdouble      size;
    gint         x, y;
    const gchar *color;
  }
  texts[] =
  {
    { "Concert în parc",   "Montserrat Bold",   60.0, 60,  40, "white" },
    { "Sâmbătă, 14 iunie", "Montserrat Medium", 36.0, 62, 130, "#ffd060" }
  };
  gfloat             *pixels = g_new (gfloat, N * 3);
  gfloat             *before;
  gfloat             *after;
  GimpImage          *image;
  GimpEditableResult  result;
  gint                different = 0;
  gint                found     = 0;
  gint                x, y, i;
  GList              *list;

  if (! gimp_text_finder_is_available () || ! get_font ("Montserrat Bold"))
    {
      g_test_skip ("The networks or the fonts are not here");
      g_free (pixels);
      return;
    }

  /*  a dark gradient with a light disc on it  */
  for (y = 0; y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      {
        gfloat *p    = pixels + 3 * (y * WIDTH + x);
        gfloat  disc = CLAMP (110.5 - hypot (x - 600.0, y - 400.0), 0.0, 1.0);

        p[0] = (0.10f + 0.0001f * y) * (1.0f - disc) + 0.95f * disc;
        p[1] = (0.15f + 0.0002f * y) * (1.0f - disc) + 0.45f * disc;
        p[2] = (0.35f + 0.0002f * y) * (1.0f - disc) + 0.15f * disc;
      }

  image = new_image (pixels);
  for (i = 0; i < G_N_ELEMENTS (texts); i++)
    {
      GeglColor *color = gegl_color_new (texts[i].color);
      GimpText  *text  = g_object_new (GIMP_TYPE_TEXT,
                                       "text",           texts[i].text,
                                       "font",           get_font (texts[i].font),
                                       "font-size",      texts[i].size,
                                       "font-size-unit", gimp_unit_pixel (),
                                       "color",          color,
                                       NULL);
      GimpLayer *layer = gimp_text_layer_new (image, text);

      gimp_item_set_offset (GIMP_ITEM (layer), texts[i].x, texts[i].y);
      gimp_layer_set_composite_space (layer, GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR,
                                      FALSE);
      gimp_image_add_layer (image, layer, NULL, 0, FALSE);
      g_object_unref (text);
      g_object_unref (color);
    }
  g_free (pixels);
  before = get_look (image);
  g_object_unref (image);

  image = new_image (before);
  g_assert_true (gimp_image_make_editable (image, gimp_get_user_context (gimp),
                                           NULL, FALSE, &result));
  g_assert_cmpint (result.n_texts, ==, 2);
  g_assert_cmpint (result.n_elements, ==, 1);
  g_assert_nonnull (result.background);

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_item_is_text_layer (list->data))
      {
        GimpText *text = gimp_text_layer_get_text (list->data);

        for (i = 0; i < G_N_ELEMENTS (texts); i++)
          if (! g_strcmp0 (text->text, texts[i].text))
            {
              g_assert_cmpstr (gimp_object_get_name (text->font), ==, texts[i].font);
              g_assert_cmpfloat (fabs (text->font_size - texts[i].size), <, 0.05);
              g_assert_cmpint (gimp_item_get_offset_x (list->data), ==, texts[i].x);
              g_assert_cmpint (gimp_item_get_offset_y (list->data), ==, texts[i].y);
              found++;
            }
      }
  g_assert_cmpint (found, ==, 2);

  /*  nothing may look different before something is moved  */
  after = get_look (image);
  for (i = 0; i < N * 3; i++)
    different += fabsf (after[i] - before[i]) > 0.05f;
  g_assert_cmpint (different, <, 400);
  g_free (after);

  /*  without the elements only the gradient is left  */
  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    gimp_item_set_visible (list->data, list->data == result.background, FALSE);
  after = get_look (image);
  for (y = 0, different = 0; y < HEIGHT; y++)
    for (x = 0; x < WIDTH; x++)
      different += (fabsf (after[3 * (y * WIDTH + x)]     - 0.10f - 0.0001f * y) > 0.02f ||
                    fabsf (after[3 * (y * WIDTH + x) + 1] - 0.15f - 0.0002f * y) > 0.02f);
  g_assert_cmpint (different, ==, 0);
  g_free (after);

  /*  one step to undo  */
  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);

  g_object_unref (image);
  g_free (before);
}

static void
nothing_to_find (void)
{
  gfloat             *pixels = g_new (gfloat, N * 3);
  GimpImage          *image;
  GimpEditableResult  result;
  gint                i;

  for (i = 0; i < N * 3; i++)
    pixels[i] = 0.5f;

  image = new_image (pixels);
  g_free (pixels);

  g_assert_false (gimp_image_make_editable (image, gimp_get_user_context (gimp),
                                            NULL, FALSE, &result));
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);
  g_assert_true (gimp_item_get_visible (gimp_image_get_layer_iter (image)->data));

  g_object_unref (image);
}

int
main (int    argc,
      char **argv)
{
  gchar *fonts;
  int    result;

  g_test_init (&argc, &argv, NULL);

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_SRCDIR",
                                       "app/tests/gimpdir");

  gimp = gimp_init_for_testing ();

  /*  tests start without fonts, this one needs some  */
  fonts = g_build_filename (g_getenv ("GIMP_TESTING_ABS_TOP_SRCDIR"),
                            "design-templates", "fonts", NULL);
  g_object_set (gimp->config, "font-path", fonts, NULL);
  g_free (fonts);
  gimp->no_fonts = FALSE;
  gimp_data_factory_data_refresh (gimp->font_factory, gimp_get_user_context (gimp));
  gimp_data_factory_data_wait (gimp->font_factory);

  g_test_add_func ("/editable/poster", poster);
  g_test_add_func ("/editable/nothing-to-find", nothing_to_find);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
