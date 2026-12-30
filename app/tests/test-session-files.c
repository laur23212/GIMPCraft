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

/* test-session-files.c — What a session leaves behind is deleted, and only that.
 *
 * related: app/core/gimp-session-files.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | leftover files | created
 */

#include "config.h"

#include <fcntl.h>
#include <string.h>

#include <gegl.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>

#ifdef G_OS_WIN32
#include <sys/utime.h>
#else
#include <sys/file.h>
#include <unistd.h>
#include <utime.h>
#endif

#include "libgimpbase/gimpbase.h"

#include "core/core-types.h"

#include "core/gimp.h"
#include "core/gimp-session-files.h"
#include "core/gimp-utils.h"

#include "tests.h"

#define TEMP "tmp/" GIMP_PACKAGE "-" GIMP_USER_VERSION "-"
#define DAY  (24 * 60 * 60)


#define PICTURES "config/local-ai/create/pictures/"


static Gimp  *gimp = NULL;
static gchar *root = NULL;


/* Every file is in its own folder, so this makes the folders as well. */
static void
make (const gchar *name,
      gint         days_old)
{
  gchar          *path   = g_build_filename (root, name, NULL);
  gchar          *folder = g_path_get_dirname (path);
  struct utimbuf  times;

  g_assert_cmpint (g_mkdir_with_parents (folder, 0700), ==, 0);
  g_assert_true (g_file_set_contents (path, "x", 1, NULL));

  times.actime = times.modtime = time (NULL) - days_old * DAY;
  g_assert_cmpint (g_utime (path, &times), ==, 0);

  g_free (folder);
  g_free (path);
}

static gboolean
is_there (const gchar *name)
{
  gchar    *path  = g_build_filename (root, name, NULL);
  gboolean  there = g_file_test (path, G_FILE_TEST_EXISTS);

  g_free (path);

  return there;
}

static void
make_leftovers (void)
{
  make ("cache/images/image-7/buffers/GimpLayer-1-0.buffer", 0);
  make (TEMP "ABCDEFG/gimp-temp-1.png", 0);
  make ("config/local-ai/fill-ab12_xyz/picture.png", 0);
  make ("config/local-ai/sd-cli.log", 0);
  make ("config/local-ai/llama-server.log", 0);
  make ("config/tmp/plug-in-mail-image/old.png", 3);
  make ("config/CrashLog/gimp-crash-1.txt", 90);
  make (PICTURES "0293a50967e919082bba9a69.jpg", 0);
  make (PICTURES "search-0293a50967e919082bba.json", 0);
  make ("user-cache/GIMPCraft/pictures/127a10fa29983a98a5f9b349.png", 0);
  make ("config/local-ai/models/large.safetensors.part", 5);
  make ("user-data/GIMPCraft/models/subject.onnx.part", 5);
}

static void
assert_leftovers (gboolean there)
{
  g_assert_cmpint (is_there ("cache/images/image-7"), ==, there);
  g_assert_cmpint (is_there (TEMP "ABCDEFG"), ==, there);
  g_assert_cmpint (is_there ("config/local-ai/fill-ab12_xyz"), ==, there);
  g_assert_cmpint (is_there ("config/local-ai/sd-cli.log"), ==, there);
  g_assert_cmpint (is_there ("config/local-ai/llama-server.log"), ==, there);
  g_assert_cmpint (is_there ("config/tmp/plug-in-mail-image/old.png"), ==, there);
  g_assert_cmpint (is_there ("config/CrashLog/gimp-crash-1.txt"), ==, there);
  g_assert_cmpint (is_there (PICTURES "0293a50967e919082bba9a69.jpg"), ==, there);
  g_assert_cmpint (is_there (PICTURES "search-0293a50967e919082bba.json"), ==, there);
  g_assert_cmpint (is_there ("user-cache/GIMPCraft/pictures/127a10fa29983a98a5f9b349.png"), ==, there);
  g_assert_cmpint (is_there ("config/local-ai/models/large.safetensors.part"), ==, there);
  g_assert_cmpint (is_there ("user-data/GIMPCraft/models/subject.onnx.part"), ==, there);
}

static void
start (void)
{
  gchar *crash = g_build_filename (root, "config", "CrashLog", "now.txt", NULL);

  gimp_session_files_init (gimp, crash);
  g_free (crash);
}


/*  tests  */

static void
deleted_at_the_start_and_the_end (void)
{
  make_leftovers ();
  start ();
  assert_leftovers (FALSE);

  make_leftovers ();
  make ("config/gimp-agent-launch.log", 0);
  gimp_session_files_exit ();
  assert_leftovers (FALSE);
  g_assert_false (is_there ("config/gimp-agent-launch.log"));
}

static void
the_rest_stays (void)
{
  const gchar *names[] =
  {
    /* can be recovered */
    "cache/images/image-8/wlbr-project.xml",
    "cache/images/image-8/buffers/GimpLayer-1-0.buffer",
    /* not made by GIMP */
    "cache/images/image-9b/file",
    "cache/images/image-/file",
    "cache/images/my-photo.png",
    TEMP "short/file",
    TEMP "much-too-long/file",
    "tmp/photo.png",
    /* downloaded, and the settings */
    "config/local-ai/fill-engine/sd-cli",
    "config/local-ai/engine/llama-server",
    "config/local-ai/models/model.gguf",
    "config/local-ai/fill.json",
    "user-data/GIMPCraft/models/subject.onnx",
    /* still being downloaded */
    "config/local-ai/models/other.gguf.part",
    /* not made by a plug-in */
    PICTURES "my-photo.jpg",
    "config/local-ai/create/pixabay-key",
    "config/brushes/fill-ab12_xyz/brush.gbr",
    /* may still be sent, or reported */
    "config/tmp/plug-in-mail-image/new.png",
    "config/CrashLog/gimp-crash-2.txt"
  };

  for (gint i = 0; i < G_N_ELEMENTS (names); i++)
    make (names[i], 0);
  make ("config/CrashLog/notes.txt", 90);
  /* at the start, the MCP server still writes to it */
  make ("config/gimp-agent-launch.log", 0);

  start ();
  g_assert_true (is_there ("config/gimp-agent-launch.log"));
  gimp_session_files_exit ();

  for (gint i = 0; i < G_N_ELEMENTS (names); i++)
    if (! is_there (names[i]))
      g_error ("%s was deleted", names[i]);
  g_assert_true (is_there ("config/CrashLog/notes.txt"));
}

static void
links_are_not_followed (void)
{
#ifndef G_OS_WIN32
  gchar *target = g_build_filename (root, "precious", NULL);
  gchar *link   = g_build_filename (root, "cache", "images", "image-5",
                                    "buffers", "link", NULL);
  gchar *temp   = g_build_filename (root, TEMP "LINKLIN", NULL);

  make ("precious/photo.png", 0);
  make ("cache/images/image-5/buffers/file", 0);
  g_assert_cmpint (symlink (target, link), ==, 0);
  g_assert_cmpint (symlink (target, temp), ==, 0);

  start ();
  gimp_session_files_exit ();

  g_assert_false (is_there ("cache/images/image-5"));
  g_assert_true (is_there ("precious/photo.png"));

  g_free (target);
  g_free (link);
  g_free (temp);
#endif
}

static void
not_while_another_gimp_runs (void)
{
#ifndef G_OS_WIN32
  const gchar *folders[] = { "cache", "config", "tmp" };
  GFile       *backup;
  gchar       *path;
  gint         fds[3];

  make_leftovers ();

  for (gint i = 0; i < 3; i++)
    {
      gchar *name = g_strdup_printf (".%u-" GIMP_PACKAGE "-" GIMP_USER_VERSION
                                     ".lock", (guint) getuid ());

      path   = g_build_filename (root, folders[i], name, NULL);
      fds[i] = g_open (path, O_RDWR | O_CREAT, 0600);
      g_assert_cmpint (flock (fds[i], LOCK_SH), ==, 0);
      g_free (path);
      g_free (name);
    }

  start ();
  assert_leftovers (TRUE);

  path   = g_build_filename (root, "cache", "images", "image-7", NULL);
  backup = g_file_new_for_path (path);
  g_assert_false (gimp_session_files_discard_backup (backup));
  assert_leftovers (TRUE);

  gimp_session_files_exit ();
  assert_leftovers (TRUE);

  /* Now the other one is gone. */
  for (gint i = 0; i < 3; i++)
    close (fds[i]);

  start ();
  assert_leftovers (FALSE);

  make ("cache/images/image-7/wlbr-project.xml", 0);
  g_assert_true (gimp_session_files_discard_backup (backup));
  g_assert_false (is_there ("cache/images/image-7"));
  gimp_session_files_exit ();

  g_object_unref (backup);
  g_free (path);
#endif
}

static void
copies (void)
{
  gchar *path1 = g_build_filename (root, "tmp", "copy1.png", NULL);
  gchar *path2 = g_build_filename (root, "tmp", "copy2.xcf", NULL);
  GFile *copy1 = g_file_new_for_path (path1);
  GFile *copy2 = g_file_new_for_path (path2);

  make ("tmp/copy1.png", 1);
  make ("tmp/copy2.xcf", 1);

  start ();
  gimp_session_files_add_copy (copy1);
  gimp_session_files_add_copy (copy2);

  /* The user saves into the second. */
  g_assert_true (g_file_set_contents (path2, "saved", -1, NULL));

  gimp_session_files_exit ();

  g_assert_false (is_there ("tmp/copy1.png"));
  g_assert_true (is_there ("tmp/copy2.xcf"));

  g_object_unref (copy1);
  g_object_unref (copy2);
  g_free (path1);
  g_free (path2);
}

static void
set_folder (const gchar *variable,
            const gchar *name)
{
  gchar *path = g_build_filename (root, name, NULL);

  g_assert_cmpint (g_mkdir_with_parents (path, 0700), ==, 0);
  g_setenv (variable, path, TRUE);
  g_free (path);
}

int
main (int    argc,
      char **argv)
{
  GFile *folder;
  int    result;

  /* Before anything asks for the folders */
  root = g_strdup_printf ("%s/session-files-%u",
                          g_getenv ("GIMP_TESTING_ABS_TOP_BUILDDIR"),
                          g_random_int ());
  set_folder ("GIMP3_DIRECTORY", "config");
  set_folder ("GIMP3_CACHEDIR",  "cache");
  set_folder ("XDG_CACHE_HOME",  "user-cache");
  set_folder ("XDG_DATA_HOME",   "user-data");
  set_folder ("TMPDIR",          "tmp");
  set_folder ("TEMP",            "tmp");

  g_test_init (&argc, &argv, NULL);

  gimp = gimp_init_for_testing ();

#define ADD_TEST(function) \
  g_test_add_func ("/gimp-session-files/" #function, function)

  ADD_TEST (deleted_at_the_start_and_the_end);
  ADD_TEST (the_rest_stays);
  ADD_TEST (links_are_not_followed);
  ADD_TEST (not_while_another_gimp_runs);
  ADD_TEST (copies);

  result = g_test_run ();

  gimp_exit (gimp, TRUE);

  folder = g_file_new_for_path (root);
  gimp_file_delete_recursive (folder, NULL);
  g_object_unref (folder);
  g_free (root);

  return result;
}
