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
/* test-designs.c — All ready-made designs open, with their fonts and photos.
 *
 * tests:   app/widgets/gimpdesigns.c, design-templates/
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitem.h"
#include "core/gimplist.h"

#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "widgets/gimpdesigns.h"

#include "tests.h"
#include "gimp-app-test-utils.h"


static Gimp *gimp = NULL;


/*  each is there once, with a picture and a name  */
static void
designs_are_listed (void)
{
  GHashTable       *seen = g_hash_table_new (g_str_hash, g_str_equal);
  const GimpDesign *designs;
  gint              n_designs;
  gint              i;

  designs = gimp_designs_get (&n_designs);
  g_assert_cmpint (n_designs, >, 200);

  for (i = 0; i < n_designs; i++)
    {
      GFile *file    = gimp_design_get_file (&designs[i]);
      GFile *preview = gimp_design_get_preview (&designs[i]);

      if (! g_file_query_exists (file, NULL) ||
          ! g_file_query_exists (preview, NULL))
        g_error ("a file of '%s' is missing", designs[i].path);

      g_assert_true (g_hash_table_add (seen, (gpointer) designs[i].path));
      g_assert_true (gimp_design_matches (&designs[i], designs[i].name));

      g_object_unref (file);
      g_object_unref (preview);
    }

  g_hash_table_unref (seen);
}

static void
designs_open (gconstpointer data)
{
  gint              part = GPOINTER_TO_INT (data);
  const GimpDesign *designs;
  gint              n_designs;
  gint64            longest = 0;
  const gchar      *slowest = NULL;
  gint              i;

  designs = gimp_designs_get (&n_designs);

  for (i = part; i < n_designs; i += 4)
    {
      GimpImage *image;
      GList     *layers;
      GList     *list;
      GError    *error = NULL;
      gboolean   complete;
      gint64     start = g_get_monotonic_time ();

      image = gimp_design_load (&designs[i], gimp_get_user_context (gimp),
                                &complete, &error);
      if (! image)
        g_error ("'%s' does not open: %s", designs[i].path, error->message);
      if (! complete)
        g_error ("a photo of '%s' is missing", designs[i].path);

      start = g_get_monotonic_time () - start;
      if (start > longest)
        {
          longest = start;
          slowest = designs[i].path;
        }

      /*  a new image, not a file that could be written over  */
      g_assert_null (gimp_image_get_file (image));
      g_assert_true (gimp_image_undo_is_enabled (image));
      g_assert_false (gimp_image_is_dirty (image));

      layers = gimp_image_get_layer_list (image);
      g_assert_nonnull (layers);

      for (list = layers; list; list = g_list_next (list))
        g_assert_null (gimp_item_parasite_find (list->data,
                                                "gimpcraft-picture"));

      g_list_free (layers);
      g_object_unref (image);
    }

  g_test_message ("the slowest is '%s', %.2f s", slowest, longest / 1e6);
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

  g_test_add_func ("/gimp-designs/listed", designs_are_listed);
  g_test_add_data_func ("/gimp-designs/open-1", GINT_TO_POINTER (0), designs_open);
  g_test_add_data_func ("/gimp-designs/open-2", GINT_TO_POINTER (1), designs_open);
  g_test_add_data_func ("/gimp-designs/open-3", GINT_TO_POINTER (2), designs_open);
  g_test_add_data_func ("/gimp-designs/open-4", GINT_TO_POINTER (3), designs_open);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  return result;
}
