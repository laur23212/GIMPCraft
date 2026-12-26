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

/* test-ai-results.c — Results of an AI are compared, kept and discarded, and the
 *                     downloads of optional features are deleted.
 *
 * related: app/display/gimpairesults.c, app/dialogs/optional-features.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai reimagine | created
 */

#include "config.h"

#include <gegl.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display/display-types.h"

#include "core/gimp.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"

#include "display/gimpairesults.h"

#include "dialogs/dialogs-types.h"
#include "dialogs/optional-features.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


#define PARASITE "test-result"


static Gimp *gimp = NULL;


static void
changed (gpointer data)
{
  (*(gint *) data)++;
}

static GimpLayer *
add_layer (GimpImage   *image,
           const gchar *name,
           gboolean     result,
           gboolean     visible)
{
  GimpLayer *layer = gimp_layer_new (image, 8, 8, babl_format ("R'G'B'A u8"),
                                     name, 1.0, GIMP_LAYER_MODE_NORMAL);

  if (result)
    {
      GimpParasite *parasite = gimp_parasite_new (PARASITE, 0, 1, "1");

      gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, FALSE);
      gimp_parasite_free (parasite);
    }

  gimp_item_set_visible (GIMP_ITEM (layer), visible, FALSE);
  gimp_image_add_layer (image, layer, NULL, 0, TRUE);

  return layer;
}

/*  What the plug-in does  */
static GimpLayer *
make_result (GimpImage *image,
             GimpLayer *original)
{
  if (original)
    gimp_item_set_visible (GIMP_ITEM (original), FALSE, TRUE);

  return add_layer (image, "result", TRUE, TRUE);
}

static gboolean
is_visible (GimpLayer *layer)
{
  return gimp_item_get_visible (GIMP_ITEM (layer));
}

/*  There is always something to see, also while the next ones are made  */
static void
with_an_original (void)
{
  GimpImage     *image    = gimp_image_new (gimp, 8, 8, GIMP_RGB,
                                            GIMP_PRECISION_U8_NON_LINEAR);
  GimpLayer     *original = add_layer (image, "original", FALSE, TRUE);
  gint           n        = 0;
  GimpAiResults *results  = gimp_ai_results_new (image, PARASITE, changed, &n);
  GimpLayer     *first;
  GimpLayer     *second;

  gimp_ai_results_begin (results);
  gimp_ai_results_set_original (results, original);
  g_assert_true (is_visible (original));

  first = make_result (image, original);
  gimp_ai_results_end (results);

  g_assert_true (gimp_ai_results_has_layer (results, first));
  g_assert_false (gimp_ai_results_has_layer (results, original));
  g_assert_true (gimp_ai_results_get_original (results) == original);

  gimp_ai_results_begin (results);
  g_assert_true (is_visible (first));

  second = make_result (image, original);
  gimp_ai_results_end (results);

  g_assert_false (is_visible (first));
  g_assert_true (is_visible (second));

  /*  one that failed changes nothing  */
  gimp_ai_results_begin (results);
  gimp_ai_results_end (results);

  g_assert_true (is_visible (second));
  g_assert_false (is_visible (original));

  gimp_ai_results_forget (results);
  g_assert_false (gimp_ai_results_has_layer (results, first));

  gimp_ai_results_free (results);
  g_object_unref (image);
}

/*  The AI sees the picture, so what it made before must be hidden meanwhile  */
static void
without_an_original (void)
{
  GimpImage     *image   = gimp_image_new (gimp, 8, 8, GIMP_RGB,
                                           GIMP_PRECISION_U8_NON_LINEAR);
  gint           n       = 0;
  GimpAiResults *results = gimp_ai_results_new (image, PARASITE, changed, &n);
  GimpLayer     *first;
  GimpLayer     *other;

  add_layer (image, "photo", FALSE, TRUE);

  gimp_ai_results_begin (results);
  first = make_result (image, NULL);
  other = add_layer (image, "not from the AI", FALSE, TRUE);
  gimp_ai_results_end (results);

  g_assert_true (gimp_ai_results_has_layer (results, first));
  g_assert_false (gimp_ai_results_has_layer (results, other));

  gimp_ai_results_begin (results);
  g_assert_false (is_visible (first));
  gimp_ai_results_end (results);
  g_assert_true (is_visible (first));

  /*  an undo is noticed  */
  n = 0;
  gimp_image_undo (image);
  g_assert_cmpint (n, >, 0);

  gimp_ai_results_free (results);
  g_object_unref (image);
}

static void
downloads_are_deleted (void)
{
  const gchar *endings[] = { "", ".part", ".part.for" };
  gchar       *folder    = g_dir_make_tmp ("test-features-XXXXXX", NULL);
  gchar       *path      = g_build_filename (folder, "model", NULL);
  gchar       *other     = g_build_filename (folder, "model2", NULL);
  GError      *error     = NULL;
  gint         i;

  g_assert_true (g_file_set_contents (other, "x", 1, NULL));

  for (i = 0; i < G_N_ELEMENTS (endings); i++)
    {
      gchar *file = g_strconcat (path, endings[i], NULL);

      g_assert_true (g_file_set_contents (file, "x", 1, NULL));
      g_free (file);
    }

  g_assert_true (optional_features_delete_file (path, &error));
  g_assert_no_error (error);

  for (i = 0; i < G_N_ELEMENTS (endings); i++)
    {
      gchar *file = g_strconcat (path, endings[i], NULL);

      g_assert_false (g_file_test (file, G_FILE_TEST_EXISTS));
      g_free (file);
    }

  /*  nothing is left, and that is not an error  */
  g_assert_true (optional_features_delete_file (path, &error));
  g_assert_true (g_file_test (other, G_FILE_TEST_EXISTS));

  /*  a folder is not a download  */
  g_assert_cmpint (g_mkdir (path, 0700), ==, 0);
  g_assert_false (optional_features_delete_file (path, &error));
  g_assert_nonnull (error);
  g_clear_error (&error);

  g_rmdir (path);
  g_unlink (other);
  g_rmdir (folder);
  g_free (other);
  g_free (path);
  g_free (folder);
}

int
main (int    argc,
      char **argv)
{
  int result;

  g_test_init (&argc, &argv, NULL);

  gimp_test_utils_setup_menus_path ();
  gimp = gimp_init_for_testing ();

#define ADD_TEST(function) \
  g_test_add_func ("/gimp-ai-results/" #function, function)

  ADD_TEST (with_an_original);
  ADD_TEST (without_an_original);
  ADD_TEST (downloads_are_deleted);

  result = g_test_run ();

  gimp_exit (gimp, TRUE);

  return result;
}
