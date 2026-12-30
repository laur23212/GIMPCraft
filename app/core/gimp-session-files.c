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

/* gimp-session-files.c — Deletes what is only of use while GIMP runs.
 *
 * exports: gimp_session_files_init(), gimp_session_files_exit(),
 *          gimp_session_files_add_copy(), gimp_session_files_discard_backup()
 * used_by: app/app.c, app/widgets/gimpdnd.c
 * related: libgimpbase/gimpenv.c deletes the temporary folder of the process,
 *          app/gimp-updater.c the installers of updates
 * rules:   Whoever makes a file deletes it. This is for what stays behind when
 *          that can't happen: after a crash, or when a plug-in is stopped.
 *          Another GIMP may be using such files right now, so nothing is
 *          deleted from a folder without having its lock alone.
 *          Only delete names which nobody but GIMP gives, never a whole folder
 *          of the user. Downloaded models and engines stay.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | leftover files | created
 */

#include "config.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <gio/gio.h>
#include <glib/gstdio.h>

#ifdef G_OS_WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/file.h>
#include <unistd.h>
#endif

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"

#include "core-types.h"

#include "config/gimpgeglconfig.h"

#include "gimp.h"
#include "gimp-session-files.h"
#include "gimp-utils.h"


#define LOCK_NAME       GIMP_PACKAGE "-" GIMP_USER_VERSION ".lock"
#define TEMP_PREFIX     GIMP_PACKAGE "-" GIMP_USER_VERSION "-"
#define TEMP_RANDOM     7   /* characters, see gimp_temp_directory() */
#define AI_RANDOM       8   /* characters, from mkdtemp() of Python */

/* The mail program may still need the attachment after GIMP has quit. */
#define MAIL_MAX_AGE    (1  * 24 * 60 * 60) /* seconds */
#define PART_MAX_AGE    (3  * 24 * 60 * 60) /* seconds */
#define CRASH_MAX_AGE   (30 * 24 * 60 * 60) /* seconds */


/* Every running GIMP shares the lock of a folder. The system releases it when
 * the process ends, no matter how.
 */
typedef struct
{
  gchar    *path;
#ifdef G_OS_WIN32
  HANDLE    handle;
#else
  gint      fd;
#endif
} FolderLock;

typedef gboolean (* MatchFunc) (const gchar    *name,
                                const gchar    *path,
                                const GStatBuf *info);

typedef struct
{
  GFile *file;
  gchar *etag;
} Copy;


static gboolean   folder_lock_open     (FolderLock     *lock,
                                        const gchar    *folder);
static gboolean   folder_lock_alone    (FolderLock     *lock);
static void       folder_lock_share    (FolderLock     *lock);
static void       folder_lock_close    (FolderLock     *lock);

static void       delete_matching      (const gchar    *folder,
                                        MatchFunc       match);
static void       clean_cache          (void);
static void       clean_config         (gboolean        exiting);
static void       clean_temp           (void);


static FolderLock  cache_lock;
static FolderLock  config_lock;
static FolderLock  temp_lock;

static gchar      *crash_folder = NULL;
static gchar      *temp_folder  = NULL; /* where gimp_get_temp_file() puts them */
static GSList     *copies       = NULL;
static gboolean    cache_alone  = FALSE;


/*  public functions  */

/**
 * gimp_session_files_init:
 * @gimp:           the #Gimp object, its configuration must be loaded
 * @backtrace_file: (nullable): where a crash of this session would be written
 *
 * Deletes what a previous session left behind because it did not end properly.
 * To be called before there are images or plug-ins.
 **/
void
gimp_session_files_init (Gimp        *gimp,
                         const gchar *backtrace_file)
{
  GFile *file;

  g_return_if_fail (GIMP_IS_GIMP (gimp));
  g_return_if_fail (temp_folder == NULL);

  if (backtrace_file)
    crash_folder = g_path_get_dirname (backtrace_file);

  file = gimp_file_new_for_config_path (GIMP_GEGL_CONFIG (gimp->config)->temp_path,
                                        NULL);
  if (file)
    {
      temp_folder = g_file_get_path (file);
      g_object_unref (file);
    }

  if (folder_lock_open (&cache_lock, gimp_cache_directory ()))
    {
      cache_alone = folder_lock_alone (&cache_lock);

      if (cache_alone)
        clean_cache ();

      folder_lock_share (&cache_lock);
    }

  if (folder_lock_open (&config_lock, gimp_directory ()))
    {
      if (folder_lock_alone (&config_lock))
        clean_config (FALSE);

      folder_lock_share (&config_lock);
    }

  if (folder_lock_open (&temp_lock, g_get_tmp_dir ()))
    {
      if (folder_lock_alone (&temp_lock))
        clean_temp ();

      folder_lock_share (&temp_lock);
    }
}

/**
 * gimp_session_files_exit:
 *
 * Deletes what is left of this session. To be called when there are no images
 * and plug-ins any more.
 **/
void
gimp_session_files_exit (void)
{
  while (copies)
    {
      Copy      *copy = copies->data;
      GFileInfo *info;

      info = g_file_query_info (copy->file, G_FILE_ATTRIBUTE_ETAG_VALUE,
                                G_FILE_QUERY_INFO_NONE, NULL, NULL);

      /* If it was changed, then the user saved something there. */
      if (info && copy->etag &&
          g_strcmp0 (g_file_info_get_etag (info), copy->etag) == 0)
        g_file_delete (copy->file, NULL, NULL);

      g_clear_object (&info);
      g_object_unref (copy->file);
      g_free (copy->etag);
      g_free (copy);

      copies = g_slist_delete_link (copies, copies);
    }

  if (folder_lock_alone (&cache_lock))
    clean_cache ();

  if (folder_lock_alone (&config_lock))
    clean_config (TRUE);

  if (folder_lock_alone (&temp_lock))
    clean_temp ();

  folder_lock_close (&cache_lock);
  folder_lock_close (&config_lock);
  folder_lock_close (&temp_lock);

  cache_alone = FALSE;

  g_clear_pointer (&crash_folder, g_free);
  g_clear_pointer (&temp_folder, g_free);
}

/**
 * gimp_session_files_add_copy:
 * @copy: a file which GIMP copied to be able to open it
 *
 * Has @copy deleted at the end of the session, unless it is written to.
 **/
void
gimp_session_files_add_copy (GFile *copy)
{
  GFileInfo *info;
  Copy      *item;

  g_return_if_fail (G_IS_FILE (copy));

  info = g_file_query_info (copy, G_FILE_ATTRIBUTE_ETAG_VALUE,
                            G_FILE_QUERY_INFO_NONE, NULL, NULL);
  if (! info)
    return;

  item = g_new0 (Copy, 1);

  item->file = g_object_ref (copy);
  item->etag = g_strdup (g_file_info_get_etag (info));

  copies = g_slist_prepend (copies, item);

  g_object_unref (info);
}

/**
 * gimp_session_files_is_alone:
 *
 * Returns: whether no other GIMP was running when this one was started.
 **/
gboolean
gimp_session_files_is_alone (void)
{
  return cache_alone;
}

/**
 * gimp_session_files_discard_backup:
 * @folder: a backup of an image, see errors_recovered()
 *
 * Deletes a backup which the user does not want to recover.
 *
 * Returns: whether it was deleted.
 **/
gboolean
gimp_session_files_discard_backup (GFile *folder)
{
  g_return_val_if_fail (G_IS_FILE (folder), FALSE);

  /* Otherwise it may be an image which is open in another GIMP. */
  return cache_alone && gimp_file_delete_recursive (folder, NULL);
}


/*  locks  */

#ifdef G_OS_WIN32

static gboolean
folder_lock_open (FolderLock  *lock,
                  const gchar *folder)
{
  gunichar2 *wide;

  g_mkdir_with_parents (folder, 0700);

  lock->path = g_build_filename (folder, LOCK_NAME, NULL);
  wide       = g_utf8_to_utf16 (lock->path, -1, NULL, NULL, NULL);

  lock->handle = CreateFileW ((wchar_t *) wide, GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  g_free (wide);

  if (lock->handle == INVALID_HANDLE_VALUE)
    g_clear_pointer (&lock->path, g_free);

  return lock->path != NULL;
}

static gboolean
folder_lock_alone (FolderLock *lock)
{
  OVERLAPPED overlapped = { 0, };

  if (! lock->path)
    return FALSE;

  /* A lock can't be changed, only replaced. */
  UnlockFileEx (lock->handle, 0, 1, 0, &overlapped);

  return LockFileEx (lock->handle,
                     LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY,
                     0, 1, 0, &overlapped) != 0;
}

static void
folder_lock_share (FolderLock *lock)
{
  OVERLAPPED overlapped = { 0, };

  UnlockFileEx (lock->handle, 0, 1, 0, &overlapped);

  /* Waits for a GIMP which is cleaning up. */
  LockFileEx (lock->handle, 0, 0, 1, 0, &overlapped);
}

static void
folder_lock_close (FolderLock *lock)
{
  if (lock->path)
    CloseHandle (lock->handle);

  g_clear_pointer (&lock->path, g_free);
}

#else /* ! G_OS_WIN32 */

static gboolean
folder_lock_open (FolderLock  *lock,
                  const gchar *folder)
{
  gchar *name;

  g_mkdir_with_parents (folder, 0700);

  /* Other users have their own in a shared folder. */
  name       = g_strdup_printf (".%u-%s", (guint) getuid (), LOCK_NAME);
  lock->path = g_build_filename (folder, name, NULL);
  g_free (name);

  /* Plug-ins must not inherit it. */
  lock->fd = g_open (lock->path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW,
                     0600);

  if (lock->fd == -1)
    g_clear_pointer (&lock->path, g_free);

  return lock->path != NULL;
}

static gboolean
folder_lock_alone (FolderLock *lock)
{
  return lock->path && flock (lock->fd, LOCK_EX | LOCK_NB) == 0;
}

static void
folder_lock_share (FolderLock *lock)
{
  gint result;

  /* Waits for a GIMP which is cleaning up. */
  do
    result = flock (lock->fd, LOCK_SH);
  while (result == -1 && errno == EINTR);
}

static void
folder_lock_close (FolderLock *lock)
{
  if (lock->path)
    close (lock->fd);

  g_clear_pointer (&lock->path, g_free);
}

#endif /* ! G_OS_WIN32 */


/*  what to delete  */

static void
delete_matching (const gchar *folder,
                 MatchFunc    match)
{
  GDir        *dir = g_dir_open (folder, 0, NULL);
  const gchar *name;

  if (! dir)
    return;

  while ((name = g_dir_read_name (dir)))
    {
      gchar    *path = g_build_filename (folder, name, NULL);
      GStatBuf  info;

      if (g_lstat (path, &info) == 0 &&
#ifndef G_OS_WIN32
          info.st_uid == getuid ()   &&
#endif
          match (name, path, &info))
        {
          GFile *file = g_file_new_for_path (path);

          gimp_file_delete_recursive (file, NULL);
          g_object_unref (file);
        }

      g_free (path);
    }

  g_dir_close (dir);
}

static gboolean
is_older_than (const GStatBuf *info,
               gint64          seconds)
{
  return g_get_real_time () / G_USEC_PER_SEC - (gint64) info->st_mtime > seconds;
}

/* The pixels of an image which was open. Without the XML file nothing can put
 * them together again, see errors_recovered().
 */
static gboolean
match_lost_image (const gchar    *name,
                  const gchar    *path,
                  const GStatBuf *info)
{
  gchar    *xml;
  gboolean  lost;

  if (! S_ISDIR (info->st_mode)          ||
      ! g_str_has_prefix (name, "image-") ||
      ! name[strlen ("image-")]           ||
      strspn (name + strlen ("image-"),
              "0123456789") != strlen (name + strlen ("image-")))
    return FALSE;

  xml  = g_build_filename (path, "wlbr-project.xml", NULL);
  lost = ! g_file_test (xml, G_FILE_TEST_EXISTS);
  g_free (xml);

  return lost;
}

static gboolean
match_temp_folder (const gchar    *name,
                   const gchar    *path,
                   const GStatBuf *info)
{
  return (S_ISDIR (info->st_mode)                               &&
          g_str_has_prefix (name, TEMP_PREFIX)                  &&
          strlen (name) == strlen (TEMP_PREFIX) + TEMP_RANDOM   &&
          g_strcmp0 (path, gimp_temp_directory ()) != 0);
}

static gboolean
match_temp_file (const gchar    *name,
                 const gchar    *path,
                 const GStatBuf *info)
{
  return S_ISREG (info->st_mode) && g_str_has_prefix (name, "gimp-temp-");
}

/* A part of the photo and the results, see ai_fill.py */
static gboolean
match_ai_fill (const gchar    *name,
               const gchar    *path,
               const GStatBuf *info)
{
  /* "fill-engine" is next to them, and stays. */
  return (S_ISDIR (info->st_mode)                        &&
          g_str_has_prefix (name, "fill-")               &&
          strlen (name) == strlen ("fill-") + AI_RANDOM  &&
          strcmp (name, "fill-engine") != 0);
}

static gboolean
match_old_mail (const gchar    *name,
                const gchar    *path,
                const GStatBuf *info)
{
  return S_ISREG (info->st_mode) && is_older_than (info, MAIL_MAX_AGE);
}

/* Pictures from the internet, and copies of the ones of the user which a plug-in
 * could read. The images have their own copies. See photo_sources.py and
 * design_builder.py.
 */
static gboolean
match_picture (const gchar    *name,
               const gchar    *path,
               const GStatBuf *info)
{
  return (S_ISREG (info->st_mode)                                       &&
          (strspn (name, "0123456789abcdef") >= 20                      ||
           (g_str_has_prefix (name, "search-") &&
            g_str_has_suffix (name, ".json"))                           ||
           strcmp (name, "sheet.png") == 0));
}

/* A download that was stopped can go on later, but not for ever: these are
 * hundreds of megabytes.
 */
static gboolean
match_old_part (const gchar    *name,
                const gchar    *path,
                const GStatBuf *info)
{
  return (S_ISREG (info->st_mode)         &&
          g_str_has_suffix (name, ".part") &&
          is_older_than (info, PART_MAX_AGE));
}

static gboolean
match_old_crash (const gchar    *name,
                 const gchar    *path,
                 const GStatBuf *info)
{
  return (S_ISREG (info->st_mode)            &&
          strstr (name, "-crash-")           &&
          g_str_has_suffix (name, ".txt")    &&
          (info->st_size == 0 || is_older_than (info, CRASH_MAX_AGE)));
}

static void
clean_cache (void)
{
  gchar *folder = g_build_filename (gimp_cache_directory (), "images", NULL);

  delete_matching (folder, match_lost_image);
  g_free (folder);
}

static void
clean_config (gboolean exiting)
{
  static const gchar * const logs[] = { "sd-cli.log", "llama-server.log" };
  gchar                     *folder;
  gchar                     *path;

  folder = g_build_filename (gimp_directory (), "local-ai", NULL);
  delete_matching (folder, match_ai_fill);

  for (gint i = 0; i < G_N_ELEMENTS (logs); i++)
    {
      path = g_build_filename (folder, logs[i], NULL);
      g_unlink (path);
      g_free (path);
    }
  g_free (folder);

  if (exiting)
    {
      /* Not at the start: the MCP server which started GIMP writes to it, and
       * it is of use when that failed.
       */
      path = g_build_filename (gimp_directory (), "gimp-agent-launch.log", NULL);
      g_unlink (path);
      g_free (path);
    }

  folder = g_build_filename (gimp_directory (), "local-ai", "create",
                             "pictures", NULL);
  delete_matching (folder, match_picture);
  g_free (folder);

  folder = g_build_filename (g_get_user_cache_dir (), "GIMPCraft",
                             "pictures", NULL);
  delete_matching (folder, match_picture);
  g_free (folder);

  folder = g_build_filename (gimp_directory (), "local-ai", "models", NULL);
  delete_matching (folder, match_old_part);
  g_free (folder);

  folder = g_build_filename (g_get_user_data_dir (), "GIMPCraft", "models",
                             NULL);
  delete_matching (folder, match_old_part);
  g_free (folder);

  folder = g_build_filename (gimp_directory (), "tmp", "plug-in-mail-image", NULL);
  delete_matching (folder, match_old_mail);
  g_free (folder);

  if (crash_folder)
    delete_matching (crash_folder, match_old_crash);
}

static void
clean_temp (void)
{
  delete_matching (g_get_tmp_dir (), match_temp_folder);

  /* The user can choose another folder, which is not deleted as a whole. */
  if (temp_folder)
    delete_matching (temp_folder, match_temp_file);
}
