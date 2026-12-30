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

#include "config.h"

#include <string.h>

#include <glib/gstdio.h>
#include <gio/gio.h>
#include <json-glib/json-glib.h>

#ifdef G_OS_WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <io.h>

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif
#else
#include <unistd.h>
#endif

#include "gimp-updater-utils.h"


/* GitHub refuses requests without a user agent. */
#define USER_AGENT          "GIMPCraft/" GIMPCRAFT_VERSION

#define READ_SIZE           (64 * 1024)
#define MAX_TEXT_SIZE       (8 * 1024 * 1024)
#define MAX_RETRY_DELAY     30 /* seconds */


typedef struct
{
  FILE                *file;
  GChecksum           *checksum;
  gint64               written;
  gint                 n_retries;
  gboolean             first_chunk;

  GimpUpdaterDataFunc  progress;
  gpointer             progress_data;
} DownloadData;


static gboolean   gimp_updater_collect_text   (gint64         start,
                                               const guint8  *data,
                                               gsize          length,
                                               gpointer       user_data,
                                               GError       **error);
static gboolean   gimp_updater_write_chunk    (gint64         start,
                                               const guint8  *data,
                                               gsize          length,
                                               gpointer       user_data,
                                               GError       **error);
static void       gimp_updater_append_inline  (GString       *markup,
                                               const gchar   *text,
                                               gsize          length);


G_DEFINE_QUARK (gimp-updater-error-quark, gimp_updater_error)


/*  public functions  */

void
gimp_updater_release_free (GimpUpdaterRelease *release)
{
  if (! release)
    return;

  g_free (release->version);
  g_free (release->notes);
  g_free (release->url);
  g_free (release->asset_name);
  g_free (release->asset_url);
  g_free (release->asset_sha256);
  g_free (release);
}

/**
 * gimp_updater_parse_version:
 * @tag: a release tag, such as "v1.2.0".
 *
 * Returns: (nullable): the version ("1.2.0"), or %NULL if @tag is not
 *          made only of numbers separated by dots.
 */
gchar *
gimp_updater_parse_version (const gchar *tag)
{
  if (! tag)
    return NULL;

  if (*tag == 'v' || *tag == 'V')
    tag++;

  if (! g_regex_match_simple ("^[0-9]{1,9}(\\.[0-9]{1,9})*$", tag,
                              G_REGEX_DOLLAR_ENDONLY, 0))
    return NULL;

  return g_strdup (tag);
}

gint
gimp_updater_version_cmp (const gchar *version1,
                          const gchar *version2)
{
  gchar **parts1 = g_strsplit (version1 ? version1 : "", ".", -1);
  gchar **parts2 = g_strsplit (version2 ? version2 : "", ".", -1);
  gchar **p1     = parts1;
  gchar **p2     = parts2;
  gint    result = 0;

  while (result == 0 && (*p1 || *p2))
    {
      guint64 n1 = *p1 ? g_ascii_strtoull (*p1, NULL, 10) : 0;
      guint64 n2 = *p2 ? g_ascii_strtoull (*p2, NULL, 10) : 0;

      result = (n1 > n2) - (n1 < n2);

      if (*p1)
        p1++;
      if (*p2)
        p2++;
    }

  g_strfreev (parts1);
  g_strfreev (parts2);

  return result;
}

/**
 * gimp_updater_get_downloads_prefix:
 * @feed_url: the address of the latest release in GitHub's API.
 *
 * Returns: (nullable): what the address of every file released by the same
 *          repository starts with, or %NULL if @feed_url isn't GitHub's.
 */
gchar *
gimp_updater_get_downloads_prefix (const gchar *feed_url)
{
  const gchar *api    = "https://api.github.com/repos/";
  const gchar *suffix = "/releases/latest";
  gchar       *repository;
  gchar       *prefix;

  if (! g_str_has_prefix (feed_url, api) ||
      ! g_str_has_suffix (feed_url, suffix) ||
      strlen (feed_url) <= strlen (api) + strlen (suffix))
    return NULL;

  repository = g_strndup (feed_url + strlen (api),
                          strlen (feed_url) - strlen (api) - strlen (suffix));
  prefix = g_strdup_printf ("https://github.com/%s/releases/download/",
                            repository);
  g_free (repository);

  return prefix;
}

static const gchar *
get_string (JsonObject  *object,
            const gchar *name)
{
  JsonNode *node = json_object_get_member (object, name);

  if (node && JSON_NODE_HOLDS_VALUE (node) &&
      json_node_get_value_type (node) == G_TYPE_STRING)
    return json_node_get_string (node);

  return NULL;
}

static gboolean
get_boolean (JsonObject  *object,
             const gchar *name)
{
  JsonNode *node = json_object_get_member (object, name);

  return (node && JSON_NODE_HOLDS_VALUE (node) &&
          json_node_get_value_type (node) == G_TYPE_BOOLEAN &&
          json_node_get_boolean (node));
}

static gchar *
parse_sha256 (const gchar *hex)
{
  if (! hex ||
      ! g_regex_match_simple ("^[0-9a-fA-F]{64}$", hex,
                              G_REGEX_DOLLAR_ENDONLY, 0))
    return NULL;

  return g_ascii_strdown (hex, -1);
}

/**
 * gimp_updater_is_asset:
 * @name: (nullable):   the name of a file of a release.
 * @prefix:             how the name of the installer starts.
 * @suffix: (nullable): how it ends, %NULL when there is no installer.
 *
 * Returns: whether @name is the installer for this platform. It can then
 *          be used as a file name on this computer.
 */
gboolean
gimp_updater_is_asset (const gchar *name,
                       const gchar *prefix,
                       const gchar *suffix)
{
  return (name && suffix                  &&
          g_str_has_prefix (name, prefix) &&
          g_str_has_suffix (name, suffix) &&
          strpbrk (name, "/\\:") == NULL);
}

/**
 * gimp_updater_clean_environment:
 * @envp:   (transfer full): an environment.
 * @appdir: where the running AppImage is mounted.
 *
 * What an AppImage adds to its environment points into itself. A program
 * which is still there when it is gone, or another AppImage, must not get it.
 *
 * Returns: (transfer full): @envp without what the AppImage added.
 */
gchar **
gimp_updater_clean_environment (gchar       **envp,
                                const gchar  *appdir)
{
  /* Set by "AppRun", or by the AppImage itself, without a path into it. */
  const gchar  *names[] = { "APPIMAGE", "APPDIR", "ARGV0", "OWD",
                            "GTK_MODULES", "GIO_EXTRA_MODULES",
                            "GTK_USE_PORTAL", "PYTHONDONTWRITEBYTECODE" };
  gchar       **variables;

  for (gint i = 0; i < G_N_ELEMENTS (names); i++)
    envp = g_environ_unsetenv (envp, names[i]);

  if (! appdir || ! *appdir)
    return envp;

  variables = g_strdupv (envp);

  for (gint i = 0; variables[i]; i++)
    {
      gchar    *value = strchr (variables[i], '=');
      gchar   **parts;
      GString  *kept;

      if (! value || ! strstr (value, appdir))
        continue;

      *value++ = '\0';

      /* Lists like PATH also have what was there before. */
      parts = g_strsplit (value, ":", -1);
      kept  = g_string_new (NULL);

      for (gint j = 0; parts[j]; j++)
        if (*parts[j] && ! strstr (parts[j], appdir))
          g_string_append_printf (kept, "%s%s", kept->len ? ":" : "", parts[j]);

      if (kept->len)
        envp = g_environ_setenv (envp, variables[i], kept->str, TRUE);
      else
        envp = g_environ_unsetenv (envp, variables[i]);

      g_string_free (kept, TRUE);
      g_strfreev (parts);
    }

  g_strfreev (variables);

  return envp;
}

/**
 * gimp_updater_parse_release:
 * @json:             a release as described by GitHub's API.
 * @length:           the length of @json, or -1.
 * @asset_prefix:     how the name of the installer for this platform starts.
 * @asset_suffix: (nullable): how it ends, %NULL when there is none.
 * @downloads_prefix: (nullable): only accept files from there.
 * @error:            return location for an error.
 *
 * Returns: the release, or %NULL if @json can't be used, for instance
 *          because it is a draft or a pre-release.
 */
GimpUpdaterRelease *
gimp_updater_parse_release (const gchar  *json,
                            gssize        length,
                            const gchar  *asset_prefix,
                            const gchar  *asset_suffix,
                            const gchar  *downloads_prefix,
                            GError      **error)
{
  GimpUpdaterRelease *release = NULL;
  JsonParser         *parser  = json_parser_new ();
  JsonNode           *root;
  JsonNode           *assets;
  JsonObject         *object;
  gchar              *version = NULL;

  if (! json_parser_load_from_data (parser, json, length, error))
    {
      g_object_unref (parser);
      return NULL;
    }

  root = json_parser_get_root (parser);

  if (root && JSON_NODE_HOLDS_OBJECT (root))
    {
      object = json_node_get_object (root);

      if (! get_boolean (object, "draft") &&
          ! get_boolean (object, "prerelease"))
        version = gimp_updater_parse_version (get_string (object, "tag_name"));
    }

  if (! version)
    {
      g_set_error_literal (error,
                           GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_INVALID,
                           "unexpected release information");
      g_object_unref (parser);
      return NULL;
    }

  release = g_new0 (GimpUpdaterRelease, 1);

  release->version = version;
  release->notes   = g_strdup (get_string (object, "body"));
  release->url     = g_strdup (get_string (object, "html_url"));

  if (release->url && ! g_str_has_prefix (release->url, "https://"))
    g_clear_pointer (&release->url, g_free);

  assets = json_object_get_member (object, "assets");

  if (asset_suffix && assets && JSON_NODE_HOLDS_ARRAY (assets))
    {
      JsonArray *array = json_node_get_array (assets);

      for (guint i = 0; i < json_array_get_length (array); i++)
        {
          JsonNode    *node = json_array_get_element (array, i);
          JsonNode    *size;
          JsonObject  *asset;
          const gchar *name;
          const gchar *url;
          const gchar *digest;

          if (! JSON_NODE_HOLDS_OBJECT (node))
            continue;

          asset = json_node_get_object (node);
          name  = get_string (asset, "name");
          url   = get_string (asset, "browser_download_url");

          if (! url                                                        ||
              ! gimp_updater_is_asset (name, asset_prefix, asset_suffix) ||
              (downloads_prefix && ! g_str_has_prefix (url, downloads_prefix)))
            continue;

          release->asset_name = g_strdup (name);
          release->asset_url  = g_strdup (url);

          digest = get_string (asset, "digest");
          if (digest && g_str_has_prefix (digest, "sha256:"))
            release->asset_sha256 = parse_sha256 (digest + strlen ("sha256:"));

          size = json_object_get_member (asset, "size");
          if (size && JSON_NODE_HOLDS_VALUE (size) &&
              json_node_get_value_type (size) == G_TYPE_INT64)
            release->asset_size = MAX (0, json_node_get_int (size));

          break;
        }
    }

  g_object_unref (parser);

  return release;
}

/**
 * gimp_updater_is_old_version:
 * @name:    the name of a file, without its folder
 * @current: the version that runs
 *
 * Returns: whether @name is an AppImage of GIMPCraft with a version older than
 *          @current, like "GIMPCraft-1.2.0-x86_64.AppImage".
 **/
gboolean
gimp_updater_is_old_version (const gchar *name,
                             const gchar *current)
{
  const gchar *prefix = "GIMPCraft-";
  gchar       *text;
  gchar       *version;
  gsize        length;
  gboolean     old    = FALSE;

  g_return_val_if_fail (name != NULL, FALSE);
  g_return_val_if_fail (current != NULL, FALSE);

  if (! g_str_has_prefix (name, prefix) ||
      ! (g_str_has_suffix (name, ".AppImage") ||
         g_str_has_suffix (name, ".AppImage.previous")))
    return FALSE;

  name   += strlen (prefix);
  length  = strspn (name, "0123456789.");

  if (name[length] != '-')
    return FALSE;

  text    = g_strndup (name, length);
  version = gimp_updater_parse_version (text);

  if (version)
    old = gimp_updater_version_cmp (version, current) < 0;

  g_free (version);
  g_free (text);

  return old;
}

/**
 * gimp_updater_find_old_versions:
 * @appimage:                           the file that runs
 * @current:                            its version
 * @size: (out) (optional): what they take, in bytes
 *
 * Returns: (element-type filename) (transfer full): older AppImages of GIMPCraft
 *          in the same folder. Links are left alone, and so is everything that
 *          another user has put there.
 **/
GList *
gimp_updater_find_old_versions (const gchar *appimage,
                                const gchar *current,
                                gint64      *size)
{
  gchar       *folder;
  gchar       *own;
  GDir        *dir;
  const gchar *name;
  GList       *paths = NULL;
  gint64       total = 0;

  g_return_val_if_fail (appimage != NULL, NULL);
  g_return_val_if_fail (current != NULL, NULL);

  folder = g_path_get_dirname (appimage);
  own    = g_path_get_basename (appimage);
  dir    = g_dir_open (folder, 0, NULL);

  while (dir && (name = g_dir_read_name (dir)))
    {
      gchar    *path = g_build_filename (folder, name, NULL);
      GStatBuf  info;

      if (strcmp (name, own) != 0                      &&
          gimp_updater_is_old_version (name, current)  &&
          g_lstat (path, &info) == 0                   &&
#ifndef G_OS_WIN32
          info.st_uid == getuid ()                     &&
#endif
          (info.st_mode & S_IFMT) == S_IFREG)
        {
          paths  = g_list_insert_sorted (paths, path,
                                         (GCompareFunc) g_strcmp0);
          total += info.st_size;
        }
      else
        {
          g_free (path);
        }
    }

  if (dir)
    g_dir_close (dir);

  g_free (own);
  g_free (folder);

  if (size)
    *size = total;

  return paths;
}

static void
replace_in_menu_entries (const gchar *folder,
                         const gchar *old,
                         const gchar *new)
{
  GDir        *dir = g_dir_open (folder, 0, NULL);
  const gchar *name;

  if (! dir)
    return;

  while ((name = g_dir_read_name (dir)))
    {
      gchar    *path = g_build_filename (folder, name, NULL);
      gchar    *text = NULL;
      GStatBuf  info;

      if (g_str_has_suffix (name, ".desktop")       &&
          g_lstat (path, &info) == 0                &&
          (info.st_mode & S_IFMT) == S_IFREG        &&
          g_file_get_contents (path, &text, NULL, NULL) &&
          strstr (text, old))
        {
          gchar **parts    = g_strsplit (text, old, -1);
          gchar  *replaced = g_strjoinv (new, parts);

          /*  an entry on the desktop must stay executable  */
          g_file_set_contents_full (path, replaced, -1,
                                    G_FILE_SET_CONTENTS_CONSISTENT,
                                    info.st_mode & 0777, NULL);
          g_free (replaced);
          g_strfreev (parts);
        }

      g_free (text);
      g_free (path);
    }

  g_dir_close (dir);
}

/**
 * gimp_updater_delete_old_versions:
 * @paths: (element-type filename): from gimp_updater_find_old_versions()
 * @appimage: the file that runs
 * @folders:  (array zero-terminated=1): where menu entries are
 **/
void
gimp_updater_delete_old_versions (GList               *paths,
                                  const gchar         *appimage,
                                  const gchar * const *folders)
{
  GList *list;
  gint   i;

  g_return_if_fail (appimage != NULL);
  g_return_if_fail (folders != NULL);

  /*  the longer names first: "x.AppImage" is the beginning of
   *  "x.AppImage.previous"
   */
  for (list = g_list_last (paths); list; list = g_list_previous (list))
    {
      for (i = 0; folders[i]; i++)
        replace_in_menu_entries (folders[i], list->data, appimage);

      g_unlink (list->data);
    }
}

/**
 * gimp_updater_sums_lookup:
 * @sums:      the contents of a SHA256SUMS file.
 * @file_name: the file to look for.
 *
 * Returns: (nullable): the checksum of @file_name.
 */
gchar *
gimp_updater_sums_lookup (const gchar *sums,
                          const gchar *file_name)
{
  gchar **lines  = g_strsplit (sums, "\n", -1);
  gchar  *result = NULL;

  for (gint i = 0; lines[i] && ! result; i++)
    {
      gchar *line = g_strstrip (lines[i]);
      gchar *name = strpbrk (line, " \t");

      if (! name)
        continue;

      *name++ = '\0';
      name = g_strchug (name);
      if (*name == '*')
        name++;

      if (strcmp (name, file_name) == 0)
        result = parse_sha256 (line);
    }

  g_strfreev (lines);

  return result;
}

gchar *
gimp_updater_file_sha256 (const gchar   *path,
                          GCancellable  *cancellable,
                          GError       **error)
{
  GFile        *file     = g_file_new_for_path (path);
  GInputStream *stream   = G_INPUT_STREAM (g_file_read (file, cancellable,
                                                        error));
  GChecksum    *checksum = NULL;
  gchar        *result   = NULL;
  guint8       *buffer;
  gssize        n_read;

  g_object_unref (file);

  if (! stream)
    return NULL;

  checksum = g_checksum_new (G_CHECKSUM_SHA256);
  buffer   = g_malloc (READ_SIZE);

  while ((n_read = g_input_stream_read (stream, buffer, READ_SIZE,
                                        cancellable, error)) > 0)
    g_checksum_update (checksum, buffer, n_read);

  if (n_read == 0)
    result = g_strdup (g_checksum_get_string (checksum));

  g_free (buffer);
  g_checksum_free (checksum);
  g_object_unref (stream);

  return result;
}

#ifdef G_OS_WIN32

static void
set_winhttp_error (GError      **error,
                   const gchar  *what)
{
  DWORD  code    = GetLastError ();
  gchar *message = NULL;

  /* The messages of WinHTTP are in its own library. */
  if (code >= WINHTTP_ERROR_BASE && code <= WINHTTP_ERROR_LAST)
    {
      wchar_t *text = NULL;

      FormatMessageW (FORMAT_MESSAGE_ALLOCATE_BUFFER |
                      FORMAT_MESSAGE_FROM_HMODULE    |
                      FORMAT_MESSAGE_IGNORE_INSERTS,
                      GetModuleHandleW (L"winhttp.dll"), code, 0,
                      (LPWSTR) &text, 0, NULL);
      if (text)
        {
          message = g_utf16_to_utf8 ((gunichar2 *) text, -1,
                                     NULL, NULL, NULL);
          LocalFree (text);
        }
    }

  if (! message)
    message = g_win32_error_message (code);

  g_set_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_NETWORK,
               "%s: %s", what, g_strchomp (message));
  g_free (message);
}

/**
 * gimp_updater_http_get:
 * @url:         what to fetch.
 * @offset:      the first byte wanted.
 * @func:        called with every piece received.
 * @user_data:   data for @func.
 * @cancellable: (nullable): a #GCancellable.
 * @error:       return location for an error.
 *
 * Fetches @url and only returns when done: call this in a thread. WinHTTP
 * is used directly, because the streams of GIO on Windows can't continue
 * a download.
 */
gboolean
gimp_updater_http_get (const gchar          *url,
                       gint64                offset,
                       GimpUpdaterDataFunc   func,
                       gpointer              user_data,
                       GCancellable         *cancellable,
                       GError              **error)
{
  URL_COMPONENTS  parts      = { 0, };
  HINTERNET       session    = NULL;
  HINTERNET       connection = NULL;
  HINTERNET       request    = NULL;
  gunichar2      *wide_url;
  wchar_t         host[256];
  wchar_t        *resource   = NULL;
  guint8         *buffer     = NULL;
  DWORD           policy     = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
  DWORD           status     = 0;
  DWORD           size       = sizeof (status);
  wchar_t         number[64];
  gint64          total      = -1;
  gint64          received   = 0;
  gint64          start      = 0;
  gboolean        success    = FALSE;

  wide_url = g_utf8_to_utf16 (url, -1, NULL, NULL, error);
  if (! wide_url)
    return FALSE;

  resource = g_new0 (wchar_t, wcslen ((wchar_t *) wide_url) + 2);

  parts.dwStructSize      = sizeof (parts);
  parts.lpszHostName      = host;
  parts.dwHostNameLength  = G_N_ELEMENTS (host);
  parts.dwUrlPathLength   = (DWORD) -1;
  parts.dwExtraInfoLength = (DWORD) -1;

  if (! WinHttpCrackUrl ((wchar_t *) wide_url, 0, 0, &parts))
    {
      g_set_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_INVALID,
                   "invalid address '%s'", url);
      goto out;
    }

  /* The path points into the address and the query string follows it. */
  if (parts.dwUrlPathLength + parts.dwExtraInfoLength > 0)
    wcsncpy (resource, parts.lpszUrlPath,
             parts.dwUrlPathLength + parts.dwExtraInfoLength);
  else
    wcscpy (resource, L"/");

  /* The automatic proxy detection needs Windows 8.1. */
  session = WinHttpOpen (L"" USER_AGENT, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                         WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (! session)
    session = WinHttpOpen (L"" USER_AGENT, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                           WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (session)
    {
      /* Not a limit for the whole transfer: the last one only ends a
       * connection which stays silent for that long.
       */
      WinHttpSetTimeouts (session, 15000, 15000, 30000, 60000);
      connection = WinHttpConnect (session, host, parts.nPort, 0);
    }
  if (connection)
    request = WinHttpOpenRequest (connection, L"GET", resource, NULL,
                                  WINHTTP_NO_REFERER,
                                  WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  parts.nScheme == INTERNET_SCHEME_HTTPS ?
                                  WINHTTP_FLAG_SECURE : 0);
  if (! request)
    {
      set_winhttp_error (error, "could not start the request");
      goto out;
    }

  WinHttpSetOption (request, WINHTTP_OPTION_REDIRECT_POLICY,
                    &policy, sizeof (policy));

  if (offset > 0)
    {
      wchar_t range[64];

      _snwprintf (range, G_N_ELEMENTS (range), L"Range: bytes=%I64d-",
                  (long long) offset);
      range[G_N_ELEMENTS (range) - 1] = 0;
      WinHttpAddRequestHeaders (request, range, (DWORD) -1,
                                WINHTTP_ADDREQ_FLAG_ADD);
    }

  if (! WinHttpSendRequest (request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      ! WinHttpReceiveResponse (request, NULL)                ||
      ! WinHttpQueryHeaders (request,
                             WINHTTP_QUERY_STATUS_CODE |
                             WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX,
                             &status, &size, WINHTTP_NO_HEADER_INDEX))
    {
      set_winhttp_error (error, "no answer");
      goto out;
    }

  if (status == 206)
    {
      wchar_t range[128] = { 0, };

      size = sizeof (range) - sizeof (wchar_t);
      if (WinHttpQueryHeaders (request, WINHTTP_QUERY_CONTENT_RANGE,
                               WINHTTP_HEADER_NAME_BY_INDEX,
                               range, &size, WINHTTP_NO_HEADER_INDEX) &&
          wcsncmp (range, L"bytes ", 6) == 0)
        start = _wcstoi64 (range + 6, NULL, 10);
      else
        start = -1;
    }

  if (status == 404 || status == 410)
    {
      g_set_error (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_NOT_FOUND,
                   "not found (HTTP %u)", (guint) status);
      goto out;
    }
  else if ((status != 200 && status != 206) ||
           (status == 206 && start != offset))
    {
      /* 408, 429 and 5xx: the server is busy. 416, or another part of the
       * file than asked for: it won't continue the file, which the caller
       * solves by starting over.
       */
      gboolean again = (status == 408 || status == 429 ||
                        status >= 500);

      g_set_error (error, GIMP_UPDATER_ERROR,
                   again ?
                   GIMP_UPDATER_ERROR_NETWORK : GIMP_UPDATER_ERROR_REFUSED,
                   "the server answered HTTP %u", (guint) status);
      goto out;
    }

  size = sizeof (number) - sizeof (wchar_t);
  memset (number, 0, sizeof (number));
  if (WinHttpQueryHeaders (request, WINHTTP_QUERY_CONTENT_LENGTH,
                           WINHTTP_HEADER_NAME_BY_INDEX,
                           number, &size, WINHTTP_NO_HEADER_INDEX))
    total = _wcstoi64 (number, NULL, 10);

  buffer = g_malloc (READ_SIZE);

  while (TRUE)
    {
      DWORD n_read = 0;

      if (g_cancellable_set_error_if_cancelled (cancellable, error))
        goto out;

      if (! WinHttpReadData (request, buffer, READ_SIZE, &n_read))
        {
          set_winhttp_error (error, "the connection was lost");
          goto out;
        }

      if (n_read == 0)
        break;

      if (! func (start + received, buffer, n_read, user_data, error))
        goto out;

      received += n_read;
    }

  if (total >= 0 && received < total)
    g_set_error_literal (error,
                         GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_NETWORK,
                         "the connection was closed too early");
  else
    success = TRUE;

 out:
  g_free (buffer);
  if (request)
    WinHttpCloseHandle (request);
  if (connection)
    WinHttpCloseHandle (connection);
  if (session)
    WinHttpCloseHandle (session);
  g_free (resource);
  g_free (wide_url);

  return success;
}

#else /* ! G_OS_WIN32 */

/*  GIO only reads from the web where GVfs is installed. Most other systems have
 *  one of these programs. The result is as in gimp_updater_http_get().
 */
static gboolean
http_get_with_program (const gchar          *url,
                       gint64                offset,
                       GimpUpdaterDataFunc   func,
                       gpointer              user_data,
                       GCancellable         *cancellable,
                       GError              **error)
{
  GSubprocess  *process;
  GInputStream *stream;
  GError       *my_error = NULL;
  gchar        *wget     = g_find_program_in_path ("wget");
  gchar        *curl     = wget ? NULL : g_find_program_in_path ("curl");
  gchar        *range;
  gchar         message[1024] = "";
  guint8       *buffer;
  gint64        position = offset;
  gssize        n_read;
  gint          status;
  gboolean      success  = FALSE;

  const GSubprocessFlags flags = (G_SUBPROCESS_FLAGS_STDOUT_PIPE |
                                  G_SUBPROCESS_FLAGS_STDERR_PIPE);

  if (! curl && ! wget)
    {
      g_set_error_literal (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_REFUSED,
                           "please install curl, wget or gvfs-backends");
      return FALSE;
    }

  /*  If the server can't continue, wget skips what is known already. curl fails
   *  then, so it is the second choice.
   */
  range = g_strdup_printf (curl ? "%" G_GINT64_FORMAT :
                                  "--start-pos=%" G_GINT64_FORMAT,
                           offset);

  if (curl)
    process = g_subprocess_new (flags, &my_error,
                                curl, "-fsSL", "--connect-timeout", "30",
                                "--proto", "=http,https",
                                "--user-agent", USER_AGENT,
                                "--continue-at", range, "--", url, NULL);
  else
    process = g_subprocess_new (flags, &my_error,
                                wget, "-nv", "-O", "-", "--timeout=30",
                                "--tries=1",
                                "--user-agent=" USER_AGENT,
                                range, "--", url, NULL);

  g_free (range);

  if (! process)
    {
      g_set_error_literal (error, GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_REFUSED,
                           my_error->message);
      g_error_free (my_error);
      g_free (curl);
      g_free (wget);
      return FALSE;
    }

  stream = g_subprocess_get_stdout_pipe (process);
  buffer = g_malloc (READ_SIZE);

  while ((n_read = g_input_stream_read (stream, buffer, READ_SIZE,
                                        cancellable, &my_error)) > 0)
    {
      if (! func (position, buffer, n_read, user_data, error))
        break;

      position += n_read;
    }

  g_free (buffer);

  if (n_read != 0)
    {
      /*  canceled, or what was received can't be written  */
      g_subprocess_force_exit (process);
      g_subprocess_wait (process, NULL, NULL);

      if (my_error)
        g_propagate_error (error, my_error);
    }
  else
    {
      gsize length = 0;

      /*  a line or two, which only have to be read before it ends  */
      g_input_stream_read_all (g_subprocess_get_stderr_pipe (process),
                               message, sizeof (message) - 1, &length,
                               NULL, NULL);
      message[length] = '\0';

      g_subprocess_wait (process, NULL, NULL);
      status  = g_subprocess_get_if_exited (process) ?
                g_subprocess_get_exit_status (process) : -1;
      success = (status == 0);

      /*  22 and 8 are answers of the server like "not found", 33 is that it
       *  can't continue
       */
      if (! success)
        g_set_error (error, GIMP_UPDATER_ERROR,
                     status == (curl ? 22 : 8) || (curl && status == 33) ?
                     (strstr (message, " 404") ?
                      GIMP_UPDATER_ERROR_NOT_FOUND :
                      GIMP_UPDATER_ERROR_REFUSED) : GIMP_UPDATER_ERROR_NETWORK,
                     "%s", *g_strstrip (message) ? message : "no connection");
    }

  g_object_unref (process);
  g_free (curl);
  g_free (wget);

  return success;
}


gboolean
gimp_updater_http_get (const gchar          *url,
                       gint64                offset,
                       GimpUpdaterDataFunc   func,
                       gpointer              user_data,
                       GCancellable         *cancellable,
                       GError              **error)
{
  GFile        *file     = g_file_new_for_uri (url);
  GError       *my_error = NULL;
  GInputStream *stream;
  guint8       *buffer;
  gint64        position = 0;
  gssize        n_read   = -1;

  stream = G_INPUT_STREAM (g_file_read (file, cancellable, &my_error));
  g_object_unref (file);

  if (! stream                                                                &&
      g_error_matches (my_error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED)        &&
      (g_str_has_prefix (url, "https://") || g_str_has_prefix (url, "http://")))
    {
      g_error_free (my_error);

      return http_get_with_program (url, offset, func, user_data,
                                    cancellable, error);
    }

  if (stream)
    {
      if (offset > 0                                &&
          G_IS_SEEKABLE (stream)                    &&
          g_seekable_can_seek (G_SEEKABLE (stream)) &&
          g_seekable_seek (G_SEEKABLE (stream), offset, G_SEEK_SET,
                           cancellable, NULL))
        position = offset;

      buffer = g_malloc (READ_SIZE);

      while ((n_read = g_input_stream_read (stream, buffer, READ_SIZE,
                                            cancellable, &my_error)) > 0)
        {
          if (! func (position, buffer, n_read, user_data, error))
            {
              g_free (buffer);
              g_object_unref (stream);
              return FALSE;
            }

          position += n_read;
        }

      g_free (buffer);
      g_object_unref (stream);
    }

  if (! my_error)
    return TRUE;

  if (g_error_matches (my_error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
    {
      g_propagate_error (error, my_error);
    }
  else
    {
      gint code = GIMP_UPDATER_ERROR_NETWORK;

      if (g_error_matches (my_error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
        code = GIMP_UPDATER_ERROR_NOT_FOUND;
      else if (g_error_matches (my_error, G_IO_ERROR,
                                G_IO_ERROR_NOT_SUPPORTED) ||
               g_error_matches (my_error, G_IO_ERROR,
                                G_IO_ERROR_PERMISSION_DENIED))
        code = GIMP_UPDATER_ERROR_REFUSED;

      g_set_error_literal (error, GIMP_UPDATER_ERROR, code, my_error->message);
      g_error_free (my_error);
    }

  return FALSE;
}

#endif /* ! G_OS_WIN32 */

gchar *
gimp_updater_http_get_text (const gchar   *url,
                            GCancellable  *cancellable,
                            GError       **error)
{
  GString *text = g_string_new (NULL);

  if (! gimp_updater_http_get (url, 0, gimp_updater_collect_text, text,
                               cancellable, error))
    {
      g_string_free (text, TRUE);
      return NULL;
    }

  return g_string_free (text, FALSE);
}

/**
 * gimp_updater_fetch_file:
 * @url:         what to download.
 * @path:        where to.
 * @sha256:      the checksum the file must have.
 * @size:        the size of the file, or 0 if unknown.
 * @progress: (nullable): called with every piece written.
 * @user_data:   data for @progress.
 * @cancellable: (nullable): a #GCancellable.
 * @error:       return location for an error.
 *
 * Downloads a file and only returns when done: call this in a thread.
 *
 * A slow or lost connection doesn't end the download. It waits a little
 * and asks for the rest, as long as needed, until the file is complete or
 * @cancellable is cancelled. What was received is kept in "@path.part", so
 * that the next call for the same file continues it. Only a file with the
 * right checksum ever gets the name @path.
 */
gboolean
gimp_updater_fetch_file (const gchar          *url,
                         const gchar          *path,
                         const gchar          *sha256,
                         gint64                size,
                         GimpUpdaterDataFunc   progress,
                         gpointer              user_data,
                         GCancellable         *cancellable,
                         GError              **error)
{
  DownloadData  data    = { 0, };
  gchar        *part    = g_strconcat (path, ".part", NULL);
  gchar        *owner   = g_strconcat (path, ".part.for", NULL);
  gchar        *text    = NULL;
  gboolean      success = FALSE;

  /* A previous download may be complete already. */
  if (g_file_test (path, G_FILE_TEST_EXISTS))
    {
      gchar *existing = gimp_updater_file_sha256 (path, cancellable, NULL);

      success = (g_strcmp0 (existing, sha256) == 0);
      g_free (existing);

      if (success)
        goto out;

      g_unlink (path);
    }

  data.checksum      = g_checksum_new (G_CHECKSUM_SHA256);
  data.progress      = progress;
  data.progress_data = user_data;

  /* ".part.for" tells which file the partial one belongs to. */
  if (g_file_get_contents (owner, &text, NULL, NULL) &&
      strcmp (text, sha256) == 0)
    data.file = g_fopen (part, "r+b");
  g_free (text);

  if (data.file)
    {
      guint8 *buffer = g_malloc (READ_SIZE);
      gsize   n_read;

      while ((n_read = fread (buffer, 1, READ_SIZE, data.file)) > 0)
        {
          g_checksum_update (data.checksum, buffer, n_read);
          data.written += n_read;
        }

      g_free (buffer);

      /* Between reading and writing, the position must be set. */
      if (ferror (data.file)                     ||
          (size > 0 && data.written >= size)     ||
          fseek (data.file, 0, SEEK_END) != 0)
        {
          fclose (data.file);
          data.file    = NULL;
          data.written = 0;
          g_checksum_reset (data.checksum);
        }
    }

  if (! data.file)
    {
      data.file = g_fopen (part, "w+b");

      if (! data.file || ! g_file_set_contents (owner, sha256, -1, NULL))
        {
          g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                       "could not write to '%s'", part);
          goto out;
        }
    }

  while (TRUE)
    {
      GError *my_error = NULL;
      gint    delay;

      data.first_chunk = TRUE;

      if (gimp_updater_http_get (url, data.written,
                                 gimp_updater_write_chunk, &data,
                                 cancellable, &my_error) &&
          (size <= 0 || data.written >= size))
        break;

      if (my_error && data.written > 0 &&
          g_error_matches (my_error,
                           GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_REFUSED))
        {
          /* The server doesn't want to continue: start over, once. */
          g_clear_error (&my_error);

          if (! gimp_updater_write_chunk (0, NULL, 0, &data, error))
            goto out;
        }

      if (my_error &&
          ! g_error_matches (my_error,
                             GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_NETWORK))
        {
          g_propagate_error (error, my_error);
          goto out;
        }

      g_clear_error (&my_error);

      /* 2, 4, 8... seconds. */
      data.n_retries = MIN (data.n_retries + 1, 5);
      delay          = MIN (1 << data.n_retries, MAX_RETRY_DELAY);

      for (gint i = 0; i < delay * 10; i++)
        {
          if (g_cancellable_set_error_if_cancelled (cancellable, error))
            goto out;

          g_usleep (G_USEC_PER_SEC / 10);
        }
    }

  if (fclose (data.file) != 0)
    {
      data.file = NULL;
      g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                   "could not write to '%s'", part);
      goto out;
    }

  data.file = NULL;
  g_unlink (owner);

  if (strcmp (g_checksum_get_string (data.checksum), sha256) != 0)
    {
      g_unlink (part);
      g_set_error_literal (error,
                           GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_INVALID,
                           "the file does not match the release");
      goto out;
    }

  if (g_rename (part, path) != 0)
    {
      g_unlink (part);
      g_set_error (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                   "could not write to '%s'", path);
      goto out;
    }

  success = TRUE;

 out:
  if (data.file)
    fclose (data.file);
  g_clear_pointer (&data.checksum, g_checksum_free);
  g_free (part);
  g_free (owner);

  return success;
}

/**
 * gimp_updater_notes_to_markup:
 * @notes: release notes in Markdown.
 *
 * Handles what release notes are made of: titles, lists, bold, code and
 * links. Everything else is shown as it is.
 *
 * Returns: Pango markup.
 */
gchar *
gimp_updater_notes_to_markup (const gchar *notes)
{
  GString  *markup = g_string_new (NULL);
  gchar    *valid  = g_utf8_make_valid (notes ? notes : "", -1);
  gchar   **lines  = g_strsplit (valid, "\n", -1);

  for (gint i = 0; lines[i]; i++)
    {
      const gchar *line  = g_strchomp (lines[i]);
      const gchar *text  = line;
      gint         level = 0;

      if (i > 0)
        g_string_append_c (markup, '\n');

      while (*text == '#')
        {
          level++;
          text++;
        }

      if (level > 0 && level <= 6 && *text == ' ')
        {
          text++;
          g_string_append (markup, level < 3 ? "<big><b>" : "<b>");
          /* No nested bold in a title. */
          while (*text)
            {
              gsize length = strcspn (text, "*");

              gimp_updater_append_inline (markup, text, length);
              text += length;
              text += strspn (text, "*");
            }
          g_string_append (markup, level < 3 ? "</b></big>" : "</b>");
          continue;
        }

      text = line;
      while (*text == ' ')
        text++;

      if ((*text == '-' || *text == '*') && text[1] == ' ')
        {
          g_string_append_len (markup, line, text - line);
          g_string_append (markup, " \342\200\242 ");
          text += 2;
        }
      else
        {
          text = line;
        }

      gimp_updater_append_inline (markup, text, strlen (text));
    }

  g_strfreev (lines);
  g_free (valid);

  return g_string_free (markup, FALSE);
}


/*  private functions  */

static gboolean
gimp_updater_collect_text (gint64         start,
                           const guint8  *data,
                           gsize          length,
                           gpointer       user_data,
                           GError       **error)
{
  GString *text = user_data;

  if (text->len + length > MAX_TEXT_SIZE)
    {
      g_set_error_literal (error,
                           GIMP_UPDATER_ERROR, GIMP_UPDATER_ERROR_INVALID,
                           "the answer is too long");
      return FALSE;
    }

  g_string_append_len (text, (const gchar *) data, length);

  return TRUE;
}

static gboolean
gimp_updater_write_chunk (gint64         start,
                          const guint8  *data,
                          gsize          length,
                          gpointer       user_data,
                          GError       **error)
{
  DownloadData *download = user_data;

  if (download->first_chunk || length == 0)
    {
      download->first_chunk = FALSE;

      /* The server sends the whole file again. */
      if (start != download->written)
        {
          rewind (download->file);
#ifdef G_OS_WIN32
          if (_chsize_s (_fileno (download->file), 0) != 0)
#else
          if (ftruncate (fileno (download->file), 0) != 0)
#endif
            {
              g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                                   "could not write the file");
              return FALSE;
            }

          g_checksum_reset (download->checksum);
          download->written = 0;
        }
    }

  if (length == 0)
    return TRUE;

  if (fwrite (data, 1, length, download->file) != length)
    {
      g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_NOSPC,
                           "could not write the file");
      return FALSE;
    }

  g_checksum_update (download->checksum, data, length);
  download->written   += length;
  download->n_retries  = 0;

  if (download->progress)
    return download->progress (download->written, data, length,
                               download->progress_data, error);

  return TRUE;
}

static void
append_escaped (GString     *markup,
                const gchar *text,
                gsize        length)
{
  gchar *escaped = g_markup_escape_text (text, length);

  g_string_append (markup, escaped);
  g_free (escaped);
}

static void
gimp_updater_append_inline (GString     *markup,
                            const gchar *text,
                            gsize        length)
{
  const gchar *end = text + length;

  while (text < end)
    {
      const gchar *close;

      if (end - text > 4 && strncmp (text, "**", 2) == 0 &&
          (close = g_strstr_len (text + 2, end - text - 2, "**")))
        {
          g_string_append (markup, "<b>");
          gimp_updater_append_inline (markup, text + 2, close - text - 2);
          g_string_append (markup, "</b>");
          text = close + 2;
        }
      else if (*text == '`' &&
               (close = memchr (text + 1, '`', end - text - 1)))
        {
          g_string_append (markup, "<tt>");
          append_escaped (markup, text + 1, close - text - 1);
          g_string_append (markup, "</tt>");
          text = close + 1;
        }
      else if (*text == '[' &&
               (close = g_strstr_len (text, end - text, "](http")) &&
               memchr (close, ')', end - close))
        {
          const gchar *url     = close + 2;
          const gchar *url_end = memchr (url, ')', end - url);

          g_string_append (markup, "<a href=\"");
          append_escaped (markup, url, url_end - url);
          g_string_append (markup, "\">");
          append_escaped (markup, text + 1, close - text - 1);
          g_string_append (markup, "</a>");
          text = url_end + 1;
        }
      else
        {
          gsize n = 1 + strcspn (text + 1, "*`[");

          n = MIN (n, (gsize) (end - text));
          append_escaped (markup, text, n);
          text += n;
        }
    }
}
