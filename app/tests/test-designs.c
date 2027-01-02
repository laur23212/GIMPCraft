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
 * tests:   app/widgets/gimpdesigns.c, design-templates/,
 *          app/display/gimpeasystickers.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#include "config.h"

#include <string.h>

#include <glib/gstdio.h>
#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets/widgets-types.h"

#include "core/gimp.h"
#include "core/gimpimage.h"
#include "core/gimpcontext.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitem.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimplist.h"

#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "widgets/gimpdesigns.h"

#include "display/display-types.h"
#include "display/gimpeasystickers.h"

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

/*  what is called so comes before what only belongs to the same occasion  */
static void
designs_are_found (void)
{
  GPtrArray *designs = gimp_designs_find ("wedding");
  gint       n_named = 0;
  gint       i;

  for (i = 0; i < designs->len; i++)
    {
      const GimpDesign *design = g_ptr_array_index (designs, i);
      gchar            *name   = g_ascii_strdown (design->name, -1);

      if (strstr (name, "wedding"))
        {
          g_assert_cmpint (n_named, ==, i);
          n_named++;
        }

      g_free (name);
    }

  g_assert_cmpint (n_named, >=, 5);
  g_assert_cmpint (designs->len, >, n_named);
  g_ptr_array_unref (designs);

  designs = gimp_designs_find ("no such thing");
  g_assert_cmpint (designs->len, ==, 0);
  g_ptr_array_unref (designs);
}

/*  "barza" finds "Barza" with its accent, and the other way round  */
static void
accents_are_optional (void)
{
  g_assert_true  (gimp_designs_has_text ("Barză cu bebe în roz", "barza"));
  g_assert_true  (gimp_designs_has_text ("Barză cu bebe în roz", "BARZĂ"));
  g_assert_true  (gimp_designs_has_text ("Rățușcă", "ratusca"));
  g_assert_true  (gimp_designs_has_text ("Bebeluși", "bebelusi"));
  g_assert_true  (gimp_designs_has_text ("Peony", "péony"));
  g_assert_true  (gimp_designs_has_text ("Stork Аист", "аист"));
  g_assert_true  (gimp_designs_has_text ("Barză", ""));
  g_assert_false (gimp_designs_has_text ("Barză", "berze"));
  g_assert_false (gimp_designs_has_text ("Аист", "?"));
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

/*  A release installs only the previews: the user's folder becomes that of this
 *  repository, as if each design was downloaded
 */
static gchar *
designs_use_repository (void)
{
  gchar *home   = g_dir_make_tmp ("gimpcraft-designs-XXXXXX", NULL);
  gchar *folder = g_build_filename (home, "GIMPCraft", NULL);
  gchar *link   = g_build_filename (folder, "design-templates", NULL);
  gchar *target = g_build_filename (g_getenv ("GIMP_TESTING_ABS_TOP_SRCDIR"),
                                    "design-templates", NULL);
  GFile *file   = g_file_new_for_path (link);

  g_mkdir_with_parents (folder, 0700);
  if (g_file_make_symbolic_link (file, target, NULL, NULL))
    g_setenv ("XDG_DATA_HOME", home, TRUE);

  g_object_unref (file);
  g_free (target);
  g_free (link);
  g_free (folder);

  return home;
}

static void
designs_forget_repository (gchar *home)
{
  gchar *folder = g_build_filename (home, "GIMPCraft", NULL);
  gchar *link   = g_build_filename (folder, "design-templates", NULL);

  /*  only the link, never what it points to  */
  g_unlink (link);
  g_rmdir (folder);
  g_rmdir (home);

  g_free (link);
  g_free (folder);
  g_free (home);
}

/*  The one with this name among the elements  */
static GtkWidget *
element_find (GtkWidget   *stickers,
              const gchar *name)
{
  GList *list;

  for (list = g_object_get_data (G_OBJECT (stickers), "buttons");
       list;
       list = g_list_next (list))
    {
      gchar    *tooltip = gtk_widget_get_tooltip_text (list->data);
      gboolean  found   = ! strcmp (tooltip, name);

      g_free (tooltip);

      if (found)
        return list->data;
    }

  g_error ("there is no element '%s'", name);

  return NULL;
}

/*  each element gives a layer that can be seen, in the page or at its edge, and
 *  a background is replaced by the next one
 */
static void
elements_are_added (void)
{
  GimpContext *context = gimp_get_user_context (gimp);
  GimpImage   *image;
  GimpLayer   *layer;
  GtkWidget   *stickers;
  GList       *list;
  gint         n       = 0;

  image = gimp_image_new (gimp, 600, 840, GIMP_RGB,
                          GIMP_PRECISION_U8_NON_LINEAR);
  layer = gimp_layer_new (image, 600, 840,
                          gimp_image_get_layer_format (image, TRUE), "Page",
                          GIMP_OPACITY_OPAQUE, GIMP_LAYER_MODE_NORMAL);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  gimp_context_set_image (context, image);

  stickers = g_object_ref_sink (gimp_easy_stickers_new (context));
  list     = g_object_get_data (G_OBJECT (stickers), "buttons");

  /*  a few of each group are shown, all can be found  */
  g_assert_cmpint (g_list_length (list), >, 400);
  g_assert_cmpint (gimp_easy_stickers_filter (stickers, ""), ==,
                   g_list_length (list));
  g_assert_cmpint (gimp_easy_stickers_filter (stickers, "peony"), >, 1);
  g_assert_cmpint (gimp_easy_stickers_filter (stickers, "péony"), ==,
                   gimp_easy_stickers_filter (stickers, "peony"));
  g_assert_cmpint (gimp_easy_stickers_filter (stickers, "no such thing"), ==, 0);
  gimp_easy_stickers_filter (stickers, "");

  for (; list; list = g_list_next (list))
    {
      gchar *name = gtk_widget_get_tooltip_text (list->data);
      gint   before;
      gint   x, y;

      before = gimp_image_get_n_layers (image);
      gtk_button_clicked (list->data);

      /*  the same number of layers: it took the place of a background  */
      layer = gimp_image_get_selected_layers (image)->data;
      if (gimp_image_get_n_layers (image) != before + 1 &&
          gimp_image_get_n_layers (image) != before)
        g_error ("'%s' was not added", name);

      gimp_item_get_offset (GIMP_ITEM (layer), &x, &y);
      if (strcmp (gimp_object_get_name (layer), name) ||
          x + gimp_item_get_width  (GIMP_ITEM (layer)) <= 0 || x >= 600 ||
          y + gimp_item_get_height (GIMP_ITEM (layer)) <= 0 || y >= 840)
        g_error ("'%s' cannot be seen, its layer is '%s'",
                 name, gimp_object_get_name (layer));

      if (gimp_image_get_n_layers (image) > 1 &&
          ! gimp_item_parasite_find (GIMP_ITEM (layer),
                                     "gimp-studio-background"))
        gimp_image_remove_layer (image, layer, FALSE, NULL);

      g_free (name);
      n++;
    }

  g_assert_cmpint (n, >, 400);

  /*  the page and one background above it  */
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 2);

  gtk_button_clicked (GTK_BUTTON (element_find (stickers, "Pink peony")));
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 3);

  gtk_button_clicked (GTK_BUTTON (element_find (stickers, "Autumn forest")));
  layer = gimp_image_get_selected_layers (image)->data;
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 3);
  g_assert_cmpint (gimp_item_get_index (GIMP_ITEM (layer)), ==, 1);
  g_assert_cmpint (gimp_item_get_width  (GIMP_ITEM (layer)), ==, 600);
  g_assert_cmpint (gimp_item_get_height (GIMP_ITEM (layer)), ==, 840);

  /*  one step back, and the background of before is there again  */
  gimp_image_undo (image);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 3);

  gtk_widget_destroy (stickers);
  g_object_unref (stickers);
  gimp_context_set_image (context, NULL);
  g_object_unref (image);
}

int
main (int    argc,
      char **argv)
{
  gchar *home;
  gint   result;

  home = designs_use_repository ();

  g_test_init (&argc, &argv, NULL);

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_SRCDIR",
                                       "app/tests/gimpdir");

  gimp = gimp_init_for_testing ();

  g_test_add_func ("/gimp-designs/listed", designs_are_listed);
  g_test_add_func ("/gimp-designs/found", designs_are_found);
  g_test_add_func ("/gimp-designs/accents", accents_are_optional);

  /*  only the buttons of the elements need a display  */
  if (gtk_init_check (&argc, &argv))
    g_test_add_func ("/gimp-designs/elements", elements_are_added);

  g_test_add_data_func ("/gimp-designs/open-1", GINT_TO_POINTER (0), designs_open);
  g_test_add_data_func ("/gimp-designs/open-2", GINT_TO_POINTER (1), designs_open);
  g_test_add_data_func ("/gimp-designs/open-3", GINT_TO_POINTER (2), designs_open);
  g_test_add_data_func ("/gimp-designs/open-4", GINT_TO_POINTER (3), designs_open);

  result = g_test_run ();

  gimp_test_utils_set_gimp3_directory ("GIMP_TESTING_ABS_TOP_BUILDDIR",
                                       "app/tests/gimpdir-output");
  gimp_exit (gimp, TRUE);

  designs_forget_repository (home);

  return result;
}
