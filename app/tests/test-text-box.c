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

/* test-text-box.c — The box goes around the text: no letter is cut, a side gives
 * more or fewer lines, a corner makes the letters larger, and one step back
 * brings back all.
 *
 * tests:   app/text/gimptextbox.c, app/text/gimptextlayer.c,
 *          app/text/gimptextundo.c, app/core/gimpimage-titles.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"

#include "widgets/widgets-types.h"

#include <math.h>
#include "libgimpcolor/gimpcolor.h"
#include "config/gimpcoreconfig.h"
#include "core/gimpcontainer.h"
#include "core/gimpimage-editable.h"
#include "core/gimplayer-new.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"
#include "core/gimptextfinder.h"
#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpdatafactory.h"
#include "core/gimpimage.h"
#include "core/gimpimage-titles.h"
#include "core/gimpimage-undo.h"
#include "core/gimpimage-undo-push.h"
#include "core/gimplayer.h"

#include "text/gimpfont.h"
#include "text/gimptext.h"
#include "text/gimptextbox.h"
#include "text/gimptextlayer.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define WORDS "Seven quick words that need some room"

static Gimp *gimp = NULL;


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

static GimpLayer *
new_text (GimpImage   *image,
          const gchar *words)
{
  GimpText  *text = g_object_new (GIMP_TYPE_TEXT,
                                  "text",           words,
                                  "font",           get_font ("Montserrat Bold"),
                                  "font-size",      60.0,
                                  "font-size-unit", gimp_unit_pixel (),
                                  NULL);
  GimpLayer *layer = gimp_text_layer_new (image, text);

  g_object_unref (text);

  gimp_item_set_offset (GIMP_ITEM (layer), 100, 50);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);

  return layer;
}

static GimpImage *
new_image (void)
{
  return gimp_image_new (gimp, 1000, 800, GIMP_RGB, GIMP_PRECISION_U8_NON_LINEAR);
}

static GimpText *
get_text (GimpLayer *layer)
{
  return gimp_text_layer_get_text (GIMP_TEXT_LAYER (layer));
}

/*  nothing is cut, and nothing is empty below the last line  */
static void
check_box (GimpLayer *layer)
{
  GimpTextLayer *text_layer = GIMP_TEXT_LAYER (layer);
  GimpText      *text       = get_text (layer);
  GimpTextSize   size;

  gimp_text_box_measure (text_layer, text,
                         gimp_text_box_get_width (text_layer, text), &size);

  g_assert_cmpint (gimp_item_get_width  (GIMP_ITEM (layer)), >=, size.width);
  g_assert_cmpint (ABS (gimp_item_get_height (GIMP_ITEM (layer)) - size.height),
                   <=, 1);
}

static gint
count_lines (GimpLayer *layer)
{
  GimpTextLayer *text_layer = GIMP_TEXT_LAYER (layer);
  GimpText      *text       = get_text (layer);
  GimpTextSize   size;

  gimp_text_box_measure (text_layer, text,
                         gimp_text_box_get_width (text_layer, text), &size);

  return size.lines;
}

static void
test_long_text_gets_lines (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = new_text (image, WORDS);

  g_assert_cmpint (count_lines (layer), ==, 1);

  gimp_text_box_fit (GIMP_TEXT_LAYER (layer), get_text (layer), 500);

  g_assert_cmpint (get_text (layer)->box_mode, ==, GIMP_TEXT_BOX_FIXED);
  g_assert_cmpint (count_lines (layer), >, 1);
  g_assert_cmpint (gimp_item_get_width (GIMP_ITEM (layer)), ==, 500);
  check_box (layer);

  /*  a short one does not need a box  */
  g_object_set (get_text (layer), "text", "Two", NULL);
  gimp_text_box_fit (GIMP_TEXT_LAYER (layer), get_text (layer), 500);

  g_assert_cmpint (get_text (layer)->box_mode, ==, GIMP_TEXT_BOX_DYNAMIC);
  g_assert_cmpint (gimp_item_get_width (GIMP_ITEM (layer)), <, 300);

  g_object_unref (image);
}

static void
test_side_changes_lines (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = new_text (image, WORDS);
  gdouble    size  = get_text (layer)->font_size;
  gint       lines = 1;
  gint       width;

  for (width = 900; width > 0; width -= 60)
    {
      gimp_text_box_wrap (GIMP_TEXT_LAYER (layer), get_text (layer), width);

      check_box (layer);
      g_assert_cmpint (count_lines (layer), >=, lines);
      g_assert_cmpfloat (get_text (layer)->font_size, ==, size);

      lines = count_lines (layer);
    }

  /*  seven words, none is taken apart  */
  g_assert_cmpint (lines, >, 3);
  g_assert_cmpint (lines, <=, 7);

  gimp_text_box_wrap (GIMP_TEXT_LAYER (layer), get_text (layer), 5000);
  g_assert_cmpint (count_lines (layer), ==, 1);
  g_assert_cmpint (get_text (layer)->box_mode, ==, GIMP_TEXT_BOX_DYNAMIC);

  g_object_unref (image);
}

static void
test_corner_changes_letters (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = new_text (image, WORDS);
  GimpText  *before;
  gint       lines;
  gdouble    factor;

  g_object_set (get_text (layer),
                "markup", "<markup>Seven <span size=\"40960\">quick</span> words "
                          "that need some room</markup>",
                NULL);
  gimp_text_box_wrap (GIMP_TEXT_LAYER (layer), get_text (layer), 450);

  before = gimp_config_duplicate (GIMP_CONFIG (get_text (layer)));
  lines  = count_lines (layer);
  g_assert_cmpint (lines, >, 1);

  for (factor = 0.3; factor < 3.0; factor += 0.17)
    {
      gimp_text_box_scale (GIMP_TEXT_LAYER (layer), get_text (layer), before,
                           factor);

      check_box (layer);
      g_assert_cmpint (count_lines (layer), ==, lines);
      g_assert_cmpfloat_with_epsilon (get_text (layer)->font_size,
                                      60.0 * factor, 0.01);
    }

  /*  the word with a size of its own too  */
  gimp_text_box_scale (GIMP_TEXT_LAYER (layer), get_text (layer), before, 2.0);
  g_assert_nonnull (strstr (get_text (layer)->markup, "size=\"81920\""));

  g_object_unref (before);
  g_object_unref (image);
}

static void
test_larger_font_is_not_cut (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = new_text (image, WORDS);
  gint       height;

  gimp_text_box_wrap (GIMP_TEXT_LAYER (layer), get_text (layer), 500);
  height = gimp_item_get_height (GIMP_ITEM (layer));

  gimp_text_layer_set (GIMP_TEXT_LAYER (layer), "Size", "font-size", 90.0, NULL);
  check_box (layer);
  g_assert_cmpint (gimp_item_get_height (GIMP_ITEM (layer)), >, height);

  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (gimp_item_get_height (GIMP_ITEM (layer)), ==, height);

  /*  an outline takes some room  */
  gimp_text_layer_set (GIMP_TEXT_LAYER (layer), "Outline",
                       "outline",       GIMP_TEXT_OUTLINE_STROKE_FILL,
                       "outline-width", 12.0,
                       NULL);
  check_box (layer);

  g_object_unref (image);
}

static void
test_undo_brings_back_the_place (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer = new_text (image, "Short");
  gint       x, y;

  gimp_image_undo_push_text_layer (image, "Text", GIMP_TEXT_LAYER (layer), NULL);
  g_object_set (get_text (layer), "text", WORDS, NULL);
  gimp_text_box_fit (GIMP_TEXT_LAYER (layer), get_text (layer), 400);
  gimp_item_translate (GIMP_ITEM (layer), -70, 0, FALSE);

  g_assert_true (gimp_image_undo (image));
  gimp_item_get_offset (GIMP_ITEM (layer), &x, &y);
  g_assert_cmpint (x, ==, 100);
  g_assert_cmpint (y, ==, 50);
  g_assert_cmpstr (get_text (layer)->text, ==, "Short");

  g_assert_true (gimp_image_redo (image));
  gimp_item_get_offset (GIMP_ITEM (layer), &x, &y);
  g_assert_cmpint (x, ==, 30);
  g_assert_cmpstr (get_text (layer)->text, ==, WORDS);
  check_box (layer);

  g_object_unref (image);
}

static void
test_stays_on_the_page (void)
{
  GimpImage *image = new_image ();

  /*  from the left edge to as far from the right one  */
  g_assert_cmpfloat_with_epsilon (gimp_text_box_get_limit (image, 100, 200, 0.0),
                                  800, 0.01);
  /*  one may begin to type far on the right  */
  g_assert_cmpfloat_with_epsilon (gimp_text_box_get_limit (image, 900, 0, 0.0),
                                  500, 0.01);
  g_assert_cmpfloat (gimp_text_box_get_x (image, 900, 0, 500, 0.0) + 500, <=, 1000);

  /*  in the middle it stays in the middle  */
  g_assert_cmpfloat_with_epsilon (gimp_text_box_get_x (image, 400, 200, 600, 0.5),
                                  200, 0.01);
  g_assert_cmpfloat_with_epsilon (gimp_text_box_get_x (image, 700, 200, 300, 1.0),
                                  600, 0.01);

  g_object_unref (image);
}

static void
test_new_heading_hugs (void)
{
  GimpImage *image = new_image ();
  GimpLayer *layer;
  gint       x, width;

  layer = gimp_image_add_plain_text (image, gimp_get_user_context (gimp),
                                     0, "Hello");
  g_assert_nonnull (layer);
  check_box (layer);

  x     = gimp_item_get_offset_x (GIMP_ITEM (layer));
  width = gimp_item_get_width (GIMP_ITEM (layer));

  g_assert_cmpint (width, <, 600);
  g_assert_cmpint (ABS (x + width / 2 - 500), <=, 1);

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

  g_test_add_func ("/gimp-text-box/long-text-gets-lines",
                   test_long_text_gets_lines);
  g_test_add_func ("/gimp-text-box/side-changes-lines",
                   test_side_changes_lines);
  g_test_add_func ("/gimp-text-box/corner-changes-letters",
                   test_corner_changes_letters);
  g_test_add_func ("/gimp-text-box/larger-font-is-not-cut",
                   test_larger_font_is_not_cut);
  g_test_add_func ("/gimp-text-box/undo-brings-back-the-place",
                   test_undo_brings_back_the_place);
  g_test_add_func ("/gimp-text-box/stays-on-the-page",
                   test_stays_on_the_page);
  g_test_add_func ("/gimp-text-box/new-heading-hugs",
                   test_new_heading_hugs);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
