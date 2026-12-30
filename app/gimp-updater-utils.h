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

#pragma once


/* The parts of the GIMPCraft updater which know nothing about GIMP:
 * reading a GitHub release, comparing versions, checking and fetching
 * files. They only need GLib and json-glib so that they can be tested
 * on their own.
 */

typedef enum
{
  GIMP_UPDATER_ERROR_NETWORK,   /* May work when tried again.             */
  GIMP_UPDATER_ERROR_NOT_FOUND, /* The server says there is no such file. */
  GIMP_UPDATER_ERROR_REFUSED,   /* Any other final answer of the server.  */
  GIMP_UPDATER_ERROR_INVALID    /* An answer which makes no sense.        */
} GimpUpdaterError;

#define GIMP_UPDATER_ERROR (gimp_updater_error_quark ())

GQuark gimp_updater_error_quark (void);


typedef struct
{
  gchar  *version;
  gchar  *notes;
  gchar  *url;

  /* The installer for this platform. The name is NULL if there is none;
   * the checksum may still be NULL when there is one.
   */
  gchar  *asset_name;
  gchar  *asset_url;
  gchar  *asset_sha256;
  gint64  asset_size;
} GimpUpdaterRelease;

/* @start is where in the file the first call of a request begins: it is 0
 * even if another offset was asked for when the server can't continue.
 */
typedef gboolean (* GimpUpdaterDataFunc) (gint64         start,
                                          const guint8  *data,
                                          gsize          length,
                                          gpointer       user_data,
                                          GError       **error);


void       gimp_updater_release_free  (GimpUpdaterRelease   *release);

gchar    * gimp_updater_parse_version (const gchar          *tag);
gint       gimp_updater_version_cmp   (const gchar          *version1,
                                       const gchar          *version2);

gchar    * gimp_updater_get_downloads_prefix
                                      (const gchar          *feed_url);

GimpUpdaterRelease *
           gimp_updater_parse_release (const gchar          *json,
                                       gssize                length,
                                       const gchar          *asset_prefix,
                                       const gchar          *asset_suffix,
                                       const gchar          *downloads_prefix,
                                       GError              **error);
gboolean   gimp_updater_is_asset      (const gchar          *name,
                                       const gchar          *prefix,
                                       const gchar          *suffix);
gchar   ** gimp_updater_clean_environment
                                      (gchar               **envp,
                                       const gchar          *appdir);
/* Whether this is the name of an AppImage of an older GIMPCraft, or of what an
 * update kept of it
 */
gboolean   gimp_updater_is_old_version
                                      (const gchar          *name,
                                       const gchar          *current);
/* The ones next to @appimage, which is not one of them: a list of paths, and
 * how much they take together
 */
GList    * gimp_updater_find_old_versions
                                      (const gchar          *appimage,
                                       const gchar          *current,
                                       gint64               *size);
/* Menu entries in @folders which start one of them start @appimage from then on */
void       gimp_updater_delete_old_versions
                                      (GList                *paths,
                                       const gchar          *appimage,
                                       const gchar * const  *folders);
gchar    * gimp_updater_sums_lookup   (const gchar          *sums,
                                       const gchar          *file_name);

gchar    * gimp_updater_file_sha256   (const gchar          *path,
                                       GCancellable         *cancellable,
                                       GError              **error);

gboolean   gimp_updater_http_get      (const gchar          *url,
                                       gint64                offset,
                                       GimpUpdaterDataFunc   func,
                                       gpointer              user_data,
                                       GCancellable         *cancellable,
                                       GError              **error);
gchar    * gimp_updater_http_get_text (const gchar          *url,
                                       GCancellable         *cancellable,
                                       GError              **error);

gboolean   gimp_updater_fetch_file    (const gchar          *url,
                                       const gchar          *path,
                                       const gchar          *sha256,
                                       gint64                size,
                                       GimpUpdaterDataFunc   progress,
                                       gpointer              user_data,
                                       GCancellable         *cancellable,
                                       GError              **error);

gchar    * gimp_updater_notes_to_markup (const gchar        *notes);
