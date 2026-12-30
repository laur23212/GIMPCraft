/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * test-updater-utils.c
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

/* Run by test-updater.py, which provides the web server for the tests of
 * the downloads in GIMP_TEST_UPDATER_SERVER. They are skipped without it.
 */

#include "config.h"

#include <string.h>

#include <gio/gio.h>
#include <glib/gstdio.h>

#include "gimp-updater-utils.h"


#define SHA_A "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
#define SETUP "GIMPCraft-Setup-"
#define DOWNLOADS "https://github.com/laur23212/GIMPCraft/releases/download/"


static void
test_old_versions (void)
{
  const gchar *old[]   = { "GIMPCraft-1.2.0-x86_64.AppImage",
                           "GIMPCraft-1.10.0-x86_64.AppImage.previous",
                           "GIMPCraft-1.3.0-update4-x86_64.AppImage", NULL };
  const gchar *other[] = { "GIMPCraft-2.3.1-x86_64.AppImage",
                           "GIMPCraft-2.10.0-x86_64.AppImage",
                           "GIMPCraft-Setup-1.2.0-x64.exe",
                           "GIMPCraft-x86_64.AppImage", "GIMPCraft.AppImage",
                           "GIMPCraft-1.2.0-photo.xcf", "GIMPCraft-1.2.0.AppImage",
                           "Dafin-1.2.0-x86_64.AppImage",
                           "GIMPCraft-1..2-x86_64.AppImage", "", NULL };

  for (gint i = 0; old[i]; i++)
    g_assert_true (gimp_updater_is_old_version (old[i], "2.3.1"));
  for (gint i = 0; other[i]; i++)
    g_assert_false (gimp_updater_is_old_version (other[i], "2.3.1"));
}

static void
write_in (const gchar *folder,
          const gchar *name,
          const gchar *text)
{
  gchar *path = g_build_filename (folder, name, NULL);

  g_assert_true (g_file_set_contents (path, text, -1, NULL));
  g_free (path);
}

static gboolean
is_in (const gchar *folder,
       const gchar *name)
{
  gchar    *path  = g_build_filename (folder, name, NULL);
  gboolean  there = g_file_test (path, G_FILE_TEST_EXISTS);

  g_unlink (path);
  g_free (path);

  return there;
}

static void
test_delete_old_versions (void)
{
  gchar       *folder  = g_dir_make_tmp ("gimpcraft-old-XXXXXX", NULL);
  gchar       *current = g_build_filename (folder,
                                           "GIMPCraft-2.1.0-x86_64.AppImage",
                                           NULL);
  /*  with the separators of the system, "/" and "\" mixed is another path  */
  gchar       *old     = g_build_filename (folder,
                                           "GIMPCraft-1.2.0-x86_64.AppImage",
                                           NULL);
  gchar       *entry   = g_build_filename (folder, "gimpcraft.desktop", NULL);
  const gchar *folders[] = { folder, "/does/not/exist", NULL };
  gchar       *text;
  gchar       *wanted;
  GList       *paths;
  gint64       size;

  write_in (folder, "GIMPCraft-2.1.0-x86_64.AppImage", "this runs");
  write_in (folder, "GIMPCraft-1.2.0-x86_64.AppImage", "12345");
  write_in (folder, "GIMPCraft-1.2.0-x86_64.AppImage.previous", "123");
  write_in (folder, "GIMPCraft-9.0.0-x86_64.AppImage", "newer");
  write_in (folder, "photo.jpg", "photo");
  text = g_strdup_printf ("[Desktop Entry]\nExec=%s %%U\n", old);
  write_in (folder, "gimpcraft.desktop", text);
  g_free (text);

  paths = gimp_updater_find_old_versions (current, "2.3.1", &size);
  g_assert_cmpint (g_list_length (paths), ==, 2);
  g_assert_cmpint (size, ==, 8);

  gimp_updater_delete_old_versions (paths, current, folders);
  g_list_free_full (paths, g_free);

  /*  the menu starts the one that is left  */
  wanted = g_strdup_printf ("[Desktop Entry]\nExec=%s %%U\n", current);
  g_assert_true (g_file_get_contents (entry, &text, NULL, NULL));
  g_assert_cmpstr (text, ==, wanted);
  g_free (wanted);
  g_free (text);

  g_assert_false (is_in (folder, "GIMPCraft-1.2.0-x86_64.AppImage"));
  g_assert_false (is_in (folder, "GIMPCraft-1.2.0-x86_64.AppImage.previous"));
  g_assert_true (is_in (folder, "GIMPCraft-2.1.0-x86_64.AppImage"));
  g_assert_true (is_in (folder, "GIMPCraft-9.0.0-x86_64.AppImage"));
  g_assert_true (is_in (folder, "photo.jpg"));
  g_assert_true (is_in (folder, "gimpcraft.desktop"));
  g_rmdir (folder);

  g_free (entry);
  g_free (old);
  g_free (current);
  g_free (folder);
}

static void
test_versions (void)
{
  const gchar *invalid[] = { "", "v", "1.a", "1..2", "release", "1.2-rc1",
                             "../1.2", "1.2.", NULL };
  gchar       *version;

  version = gimp_updater_parse_version ("v1.2.3");
  g_assert_cmpstr (version, ==, "1.2.3");
  g_free (version);

  version = gimp_updater_parse_version ("10.0.12");
  g_assert_cmpstr (version, ==, "10.0.12");
  g_free (version);

  g_assert_null (gimp_updater_parse_version (NULL));
  for (gint i = 0; invalid[i]; i++)
    g_assert_null (gimp_updater_parse_version (invalid[i]));

  g_assert_cmpint (gimp_updater_version_cmp ("1.10.0", "1.9.9"), >, 0);
  g_assert_cmpint (gimp_updater_version_cmp ("1.2", "1.2.0"), ==, 0);
  g_assert_cmpint (gimp_updater_version_cmp ("1.2", "1.2.1"), <, 0);
  g_assert_cmpint (gimp_updater_version_cmp ("0.0.0", "0.0.1"), <, 0);
}

static void
test_downloads_prefix (void)
{
  gchar *prefix;

  prefix = gimp_updater_get_downloads_prefix (
    "https://api.github.com/repos/laur23212/GIMPCraft/releases/latest");
  g_assert_cmpstr (prefix, ==, DOWNLOADS);
  g_free (prefix);

  g_assert_null (gimp_updater_get_downloads_prefix ("http://localhost/latest"));
  g_assert_null (gimp_updater_get_downloads_prefix (
    "https://api.github.com/repos/releases/latest"));
}

static gchar *
make_release (const gchar *extra,
              const gchar *asset_name,
              const gchar *asset_url,
              const gchar *digest)
{
  return g_strdup_printf ("{ \"tag_name\": \"v1.4.0\", %s"
                          "  \"html_url\": \"https://example.org/v1.4.0\","
                          "  \"body\": \"News\","
                          "  \"assets\": ["
                          "    { \"name\": \"SHA256SUMS\","
                          "      \"browser_download_url\": \"" DOWNLOADS "v1.4.0/SHA256SUMS\" },"
                          "    { \"name\": \"%s\","
                          "      \"browser_download_url\": \"%s\","
                          "      \"size\": 1234,"
                          "      \"digest\": %s } ] }",
                          extra, asset_name, asset_url, digest);
}

static void
test_release (void)
{
  const gchar        *name = "GIMPCraft-Setup-1.4.0-x64.exe";
  const gchar        *url  = DOWNLOADS "v1.4.0/GIMPCraft-Setup-1.4.0-x64.exe";
  GimpUpdaterRelease *release;
  GError             *error = NULL;
  gchar              *json;

  json    = make_release ("", name, url, "\"sha256:" SHA_A "\"");
  release = gimp_updater_parse_release (json, -1, SETUP, "-x64.exe", DOWNLOADS, &error);
  g_assert_no_error (error);
  g_assert_cmpstr (release->version,      ==, "1.4.0");
  g_assert_cmpstr (release->notes,        ==, "News");
  g_assert_cmpstr (release->asset_name,   ==, name);
  g_assert_cmpstr (release->asset_url,    ==, url);
  g_assert_cmpstr (release->asset_sha256, ==, SHA_A);
  g_assert_cmpint (release->asset_size,   ==, 1234);
  gimp_updater_release_free (release);

  /* Another platform. */
  release = gimp_updater_parse_release (json, -1, "GIMPCraft-",
                                        "-x86_64.AppImage", DOWNLOADS, &error);
  g_assert_no_error (error);
  g_assert_null (release->asset_name);
  gimp_updater_release_free (release);

  release = gimp_updater_parse_release (json, -1, SETUP, "-arm64.exe", DOWNLOADS, &error);
  g_assert_no_error (error);
  g_assert_null (release->asset_name);
  gimp_updater_release_free (release);
  g_free (json);

  json    = make_release ("", "GIMPCraft-1.4.0-x86_64.AppImage",
                          DOWNLOADS "v1.4.0/GIMPCraft-1.4.0-x86_64.AppImage",
                          "\"sha256:" SHA_A "\"");
  release = gimp_updater_parse_release (json, -1, "GIMPCraft-",
                                        "-x86_64.AppImage", DOWNLOADS, &error);
  g_assert_no_error (error);
  g_assert_cmpstr (release->asset_name,   ==, "GIMPCraft-1.4.0-x86_64.AppImage");
  g_assert_cmpstr (release->asset_sha256, ==, SHA_A);
  gimp_updater_release_free (release);
  g_free (json);

  /* No checksum. */
  json    = make_release ("", name, url, "null");
  release = gimp_updater_parse_release (json, -1, SETUP, "-x64.exe", DOWNLOADS, &error);
  g_assert_no_error (error);
  g_assert_cmpstr (release->asset_name, ==, name);
  g_assert_null (release->asset_sha256);
  gimp_updater_release_free (release);
  g_free (json);

  /* A file from somewhere else. */
  json    = make_release ("", name, "https://example.org/x.exe",
                          "\"sha256:" SHA_A "\"");
  release = gimp_updater_parse_release (json, -1, SETUP, "-x64.exe", DOWNLOADS, &error);
  g_assert_no_error (error);
  g_assert_null (release->asset_name);
  gimp_updater_release_free (release);
  g_free (json);

  /* A name which would leave the folder of the downloads. */
  json    = make_release ("", "GIMPCraft-Setup-/../../x-x64.exe", url, "null");
  release = gimp_updater_parse_release (json, -1, SETUP, "-x64.exe", DOWNLOADS, &error);
  g_assert_no_error (error);
  g_assert_null (release->asset_name);
  gimp_updater_release_free (release);
  g_free (json);

  /* Not published. */
  json = make_release ("\"draft\": true,", name, url, "null");
  g_assert_null (gimp_updater_parse_release (json, -1, SETUP, "-x64.exe", DOWNLOADS, &error));
  g_assert_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_INVALID);
  g_clear_error (&error);
  g_free (json);

  json = make_release ("\"prerelease\": true,", name, url, "null");
  g_assert_null (gimp_updater_parse_release (json, -1, SETUP, "-x64.exe", DOWNLOADS, &error));
  g_assert_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_INVALID);
  g_clear_error (&error);
  g_free (json);

  g_assert_null (gimp_updater_parse_release ("[]", -1, SETUP, NULL, NULL, &error));
  g_assert_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_INVALID);
  g_clear_error (&error);

  g_assert_null (gimp_updater_parse_release ("<html>", -1, SETUP, NULL, NULL, &error));
  g_assert_nonnull (error);
  g_clear_error (&error);
}

static void
test_asset (void)
{
  const gchar *prefix = "GIMPCraft-";
  const gchar *suffix = "-x86_64.AppImage";

  g_assert_true (gimp_updater_is_asset ("GIMPCraft-1.4.0-x86_64.AppImage",
                                        prefix, suffix));

  g_assert_false (gimp_updater_is_asset (NULL, prefix, suffix));
  g_assert_false (gimp_updater_is_asset ("GIMPCraft-1.4.0-x86_64.AppImage",
                                         prefix, NULL));
  g_assert_false (gimp_updater_is_asset ("GIMPCraft-Setup-1.4.0-x64.exe",
                                         prefix, suffix));
  g_assert_false (gimp_updater_is_asset ("GIMPCraft-/../a-x86_64.AppImage",
                                         prefix, suffix));
}

static void
test_environment (void)
{
  const gchar *variables[] =
    {
      "HOME=/home/x",
      "APPIMAGE=/home/x/GIMPCraft.AppImage",
      "APPDIR=/tmp/.mount_a",
      "GTK_MODULES=",
      "GTK_PATH=/tmp/.mount_a/usr/lib/gtk-3.0",
      "LD_PRELOAD=/tmp/.mount_a/a.so:/tmp/.mount_a/b.so",
      "PATH=/tmp/.mount_a/usr/bin/:/usr/bin:/bin",
      "XDG_DATA_DIRS=/tmp/.mount_a/usr/share/:",
      NULL
    };
  gchar **envp;

  envp = gimp_updater_clean_environment (g_strdupv ((gchar **) variables),
                                         "/tmp/.mount_a");
  g_assert_cmpint (g_strv_length (envp), ==, 2);
  g_assert_cmpstr (g_environ_getenv (envp, "HOME"), ==, "/home/x");
  g_assert_cmpstr (g_environ_getenv (envp, "PATH"), ==, "/usr/bin:/bin");
  g_strfreev (envp);

  /* Not an AppImage. */
  envp = gimp_updater_clean_environment (g_strdupv ((gchar **) variables), NULL);
  g_assert_cmpstr (g_environ_getenv (envp, "PATH"), ==,
                   "/tmp/.mount_a/usr/bin/:/usr/bin:/bin");
  g_strfreev (envp);
}

static void
test_sums (void)
{
  const gchar *sums = "1234  short.exe\r\n"
                      SHA_A "  one.exe\r\n"
                      SHA_A " *two words.exe\n";
  gchar       *sha256;

  sha256 = gimp_updater_sums_lookup (sums, "one.exe");
  g_assert_cmpstr (sha256, ==, SHA_A);
  g_free (sha256);

  sha256 = gimp_updater_sums_lookup (sums, "two words.exe");
  g_assert_cmpstr (sha256, ==, SHA_A);
  g_free (sha256);

  g_assert_null (gimp_updater_sums_lookup (sums, "short.exe"));
  g_assert_null (gimp_updater_sums_lookup (sums, "three.exe"));
}

static void
test_notes (void)
{
  const gchar *notes = "## What's <new>\n"
                       "- **Bold** & `code_*x*`\n"
                       "[a link](https://example.org/?a=1&b=2)\n"
                       "2 * 3 ** unfinished";
  gchar       *markup;
  gchar       *text;
  GError      *error = NULL;

  markup = gimp_updater_notes_to_markup (notes);
  g_test_message ("%s", markup);

  g_assert_nonnull (strstr (markup, "<b>What&apos;s &lt;new&gt;</b>"));
  g_assert_nonnull (strstr (markup, "<b>Bold</b> &amp; "));

  /* Whatever the notes are, the markup must be well-formed. */
  text = g_strdup_printf ("<markup>%s</markup>", markup);
  {
    const GMarkupParser  parser  = { 0, };
    GMarkupParseContext *context = g_markup_parse_context_new (&parser, 0,
                                                               NULL, NULL);

    g_assert_true (g_markup_parse_context_parse (context, text, -1, &error));
    g_assert_no_error (error);
    g_assert_true (g_markup_parse_context_end_parse (context, &error));
    g_markup_parse_context_free (context);
  }
  g_free (text);
  g_free (markup);

  markup = gimp_updater_notes_to_markup (NULL);
  g_assert_cmpstr (markup, ==, "");
  g_free (markup);
}


/*  the downloads  */

#ifndef G_OS_WIN32
static gboolean
has_program (const gchar *name)
{
  gchar    *path   = g_find_program_in_path (name);
  gboolean  result = (path != NULL);

  g_free (path);

  return result;
}
#endif

static gchar *
server_url (const gchar *path)
{
  const gchar *server = g_getenv ("GIMP_TEST_UPDATER_SERVER");

  if (! server)
    {
      g_test_skip ("no server");
      return NULL;
    }

#ifndef G_OS_WIN32
  if (! has_program ("curl") &&
      ! has_program ("wget") &&
      ! g_strv_contains (g_vfs_get_supported_uri_schemes (g_vfs_get_default ()),
                         "http"))
    {
      g_test_skip ("Nothing can use HTTP here");
      return NULL;
    }
#endif

  return g_strconcat (server, path, NULL);
}

static void
test_get_text (void)
{
  gchar  *url   = server_url ("/text");
  GError *error = NULL;
  gchar  *text;

  if (! url)
    return;

  text = gimp_updater_http_get_text (url, NULL, &error);
  g_assert_no_error (error);
  g_assert_cmpstr (text, ==, "some text");
  g_free (text);
  g_free (url);

  url = server_url ("/missing");
  g_assert_null (gimp_updater_http_get_text (url, NULL, &error));
  g_assert_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_NOT_FOUND);
  g_clear_error (&error);
  g_free (url);

  /* Nobody listens there. */
  g_assert_null (gimp_updater_http_get_text ("http://127.0.0.1:9/", NULL, &error));
  g_assert_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_NETWORK);
  g_clear_error (&error);
}

static void
test_fetch (gconstpointer data)
{
  const gchar *path  = data;
  gchar       *url   = server_url (path);
  GError      *error = NULL;
  gchar       *sha256;
  gchar       *dir;
  gchar       *file;
  gchar       *part;
  gchar       *text;
  gint64       size;

  if (! url)
    return;

  text = g_strconcat (g_getenv ("GIMP_TEST_UPDATER_SERVER"), "/sha256", NULL);
  sha256 = gimp_updater_http_get_text (text, NULL, &error);
  g_assert_no_error (error);
  g_free (text);
  text = g_strconcat (g_getenv ("GIMP_TEST_UPDATER_SERVER"), "/size", NULL);
  g_free (url);
  url  = gimp_updater_http_get_text (text, NULL, &error);
  g_assert_no_error (error);
  size = g_ascii_strtoll (url, NULL, 10);
  g_free (url);
  g_free (text);

  url  = server_url (path);
  dir  = g_dir_make_tmp ("gimp-updater-XXXXXX", &error);
  g_assert_no_error (error);
  file = g_build_filename (dir, "file.exe", NULL);
  part = g_strconcat (file, ".part", NULL);

  g_assert_true (gimp_updater_fetch_file (url, file, sha256, size,
                                          NULL, NULL, NULL, &error));
  g_assert_no_error (error);
  g_assert_false (g_file_test (part, G_FILE_TEST_EXISTS));

  text = gimp_updater_file_sha256 (file, NULL, &error);
  g_assert_no_error (error);
  g_assert_cmpstr (text, ==, sha256);
  g_free (text);

  /* A file which isn't the released one is not kept. */
  g_unlink (file);
  g_assert_false (gimp_updater_fetch_file (url, file, SHA_A, size,
                                           NULL, NULL, NULL, &error));
  g_assert_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_INVALID);
  g_clear_error (&error);
  g_assert_false (g_file_test (file, G_FILE_TEST_EXISTS));
  g_assert_false (g_file_test (part, G_FILE_TEST_EXISTS));

  g_rmdir (dir);
  g_free (part);
  g_free (file);
  g_free (dir);
  g_free (sha256);
  g_free (url);
}

int
main (int    argc,
      char **argv)
{
  g_test_init (&argc, &argv, NULL);

  g_test_add_func ("/updater/old-versions", test_old_versions);
  g_test_add_func ("/updater/old-versions/delete", test_delete_old_versions);
  g_test_add_func ("/updater/versions",         test_versions);
  g_test_add_func ("/updater/downloads-prefix", test_downloads_prefix);
  g_test_add_func ("/updater/release",          test_release);
  g_test_add_func ("/updater/asset",            test_asset);
  g_test_add_func ("/updater/environment",      test_environment);
  g_test_add_func ("/updater/sums",             test_sums);
  g_test_add_func ("/updater/notes",            test_notes);
  g_test_add_func ("/updater/get-text",         test_get_text);

  g_test_add_data_func ("/updater/fetch/simple",      "/file",      test_fetch);
  g_test_add_data_func ("/updater/fetch/interrupted", "/cut",       test_fetch);
  g_test_add_data_func ("/updater/fetch/no-resume",   "/no-resume", test_fetch);
  g_test_add_data_func ("/updater/fetch/redirected",  "/redirect",  test_fetch);

  return g_test_run ();
}
