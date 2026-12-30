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

/* The GIMPCraft updater. It works like the one of Dafin: it looks for the
 * newest release on GitHub, offers it once, downloads its installer when
 * asked to, checks it, and installs it after GIMP is closed, with a helper
 * script which keeps the replaced version until the new one has started.
 *
 * On Windows, the update is run as an installer. On Linux, GIMPCraft is an
 * AppImage: a single file, which is replaced by the downloaded one.
 *
 * Everything which must survive a restart is in the "state" file next to
 * the downloads: a downloaded update stays downloaded, an installation
 * planned for when GIMP closes stays planned, and an installation which
 * did not work is reported the next time GIMP starts.
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>
#include <json-glib/json-glib.h>

#ifdef G_OS_WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#ifdef __linux__
#include <stdlib.h>
#include <unistd.h>
#endif

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "core/core-types.h"

#include "config/gimpcoreconfig.h"

#include "core/gimp.h"
#include "core/gimp-utils.h"

#include "widgets/widgets-types.h"
#include "widgets/gimpdialogfactory.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimp-log.h"
#include "gimp-updater.h"
#include "gimp-updater-script.h"
#include "gimp-updater-utils.h"
#include "gimp-version.h"

#include "gimp-intl.h"


#define DEVELOPMENT_VERSION "0.0.0"
#define STATE_GROUP         "updater"

#define STARTUP_DELAY       5         /* seconds */
#define STARTED_OK_DELAY    8         /* seconds */
#define PERIODIC_CHECK      (30 * 60) /* seconds */
#define PROGRESS_INTERVAL   200       /* milliseconds */
#define HELPER_MAX_AGE      (2 * 60 * 60) /* seconds */

#if defined (G_OS_WIN32) || defined (__linux__)
#define CAN_RUN_HELPER
#endif

#if defined (__linux__)
#define ASSET_PREFIX        "GIMPCraft-"
#if defined (__x86_64__)
#define ASSET_SUFFIX        "-x86_64.AppImage"
#elif defined (__aarch64__)
#define ASSET_SUFFIX        "-aarch64.AppImage"
#else
#define ASSET_SUFFIX        NULL
#endif
#elif defined (G_OS_WIN32)
#define ASSET_PREFIX        "GIMPCraft-Setup-"
#if defined (_M_ARM64) || defined (__aarch64__)
#define ASSET_SUFFIX        "-arm64.exe"
#else
#define ASSET_SUFFIX        "-x64.exe"
#endif
#else
#define ASSET_PREFIX        "GIMPCraft-"
#define ASSET_SUFFIX        NULL
#endif


enum
{
  CHANGED,
  LAST_SIGNAL
};

struct _GimpUpdater
{
  GObject             parent_instance;

  Gimp               *gimp;
  GimpCoreConfig     *config;

  gchar              *feed_url;
  gchar              *downloads_prefix;
  GKeyFile           *state;

  GimpUpdaterRelease *release;      /* A release newer than this one. */
  gchar              *staged_path;  /* Its installer, once verified.  */
  gchar              *error;
  gchar              *whats_new;
  gchar              *whats_new_notes;

  gboolean            checking;
  gboolean            manual_check;
  gboolean            install_on_exit;
  gboolean            relaunch;
  gboolean            show_failure;

  GCancellable       *download;
  guint               progress_id;

  /* Written by the download thread. */
  GMutex              mutex;
  gint64              received;
};

typedef struct
{
  gchar *feed_url;
  gchar *downloads_prefix;
} CheckData;

typedef struct
{
  gchar  *url;
  gchar  *path;
  gchar  *sha256;
  gint64  size;
} DownloadTask;


static void       gimp_updater_finalize          (GObject       *object);

static gchar    * gimp_updater_get_path          (const gchar   *name);
static void       gimp_updater_delete_installers (const gchar   *keep);
static const gchar *
                  gimp_updater_get_feed_url      (void);

static void       gimp_updater_changed           (GimpUpdater   *updater);
static void       gimp_updater_save_state        (GimpUpdater   *updater);
static void       gimp_updater_restore_state     (GimpUpdater   *updater);
static void       gimp_updater_set_state         (GimpUpdater   *updater,
                                                  const gchar   *key,
                                                  const gchar   *value);
static gchar    * gimp_updater_get_state         (GimpUpdater   *updater,
                                                  const gchar   *key);
static void       gimp_updater_set_release       (GimpUpdater   *updater,
                                                  GimpUpdaterRelease *release);
static void       gimp_updater_set_staged        (GimpUpdater   *updater,
                                                  const gchar   *path);
static void       gimp_updater_set_install_on_exit
                                                 (GimpUpdater   *updater,
                                                  gboolean       install);
static void       gimp_updater_set_error         (GimpUpdater   *updater,
                                                  const gchar   *message);
static gchar    * gimp_updater_result_message    (const gchar   *result);

static gboolean   gimp_updater_check_is_due      (GimpUpdater   *updater);
static void       gimp_updater_start_check       (GimpUpdater   *updater,
                                                  gboolean       manual);
static void       gimp_updater_announce          (GimpUpdater   *updater);
static void       gimp_updater_show_dialog       (const gchar   *name);

#ifdef __linux__
static gchar    * gimp_updater_get_appimage      (void);
static gboolean   gimp_updater_clean_up          (gpointer       data);
#endif
static gboolean   gimp_updater_helper_running    (gint64        *pid);
static gboolean   gimp_updater_exit              (Gimp          *gimp,
                                                  gboolean       force,
                                                  GimpUpdater   *updater);


G_DEFINE_TYPE (GimpUpdater, gimp_updater, G_TYPE_OBJECT)

#define parent_class gimp_updater_parent_class

static guint        updater_signals[LAST_SIGNAL] = { 0, };
static GimpUpdater *the_updater                  = NULL;


static void
gimp_updater_class_init (GimpUpdaterClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  updater_signals[CHANGED] =
    g_signal_new ("changed",
                  G_TYPE_FROM_CLASS (klass),
                  G_SIGNAL_RUN_FIRST,
                  0, NULL, NULL, NULL,
                  G_TYPE_NONE, 0);

  object_class->finalize = gimp_updater_finalize;
}

static void
gimp_updater_init (GimpUpdater *updater)
{
  g_mutex_init (&updater->mutex);

  updater->state = g_key_file_new ();
}

static void
gimp_updater_finalize (GObject *object)
{
  GimpUpdater *updater = GIMP_UPDATER (object);

  g_clear_object (&updater->download);
  g_clear_handle_id (&updater->progress_id, g_source_remove);

  g_clear_pointer (&updater->release,          gimp_updater_release_free);
  g_clear_pointer (&updater->state,            g_key_file_unref);
  g_clear_pointer (&updater->feed_url,         g_free);
  g_clear_pointer (&updater->downloads_prefix, g_free);
  g_clear_pointer (&updater->staged_path,      g_free);
  g_clear_pointer (&updater->error,            g_free);
  g_clear_pointer (&updater->whats_new,        g_free);
  g_clear_pointer (&updater->whats_new_notes,  g_free);

  g_mutex_clear (&updater->mutex);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}


/*  public functions  */

/**
 * gimp_updater_yield_to_installer:
 *
 * To be called first thing in main(). While an update is being installed,
 * GIMP must not start: it would use files which are being replaced. The
 * window of the installation is brought forward instead.
 *
 * Returns: %TRUE if GIMP must quit right away.
 */
gboolean
gimp_updater_yield_to_installer (void)
{
#ifdef CAN_RUN_HELPER
  gint64    pid        = 0;
  gchar    *path;
  gchar    *window_pid = NULL;
  gboolean  has_window;

  if (! gimp_updater_helper_running (&pid))
    return FALSE;

  /* The helper starts GIMP when it is done, or shows its window now. */
  path = gimp_updater_get_path ("relaunch-after-install");
  g_file_set_contents (path, "1", -1, NULL);
  g_free (path);

  path = gimp_updater_get_path ("install-window");
  g_file_get_contents (path, &window_pid, NULL, NULL);
  g_free (path);

  has_window = (window_pid &&
                g_ascii_strtoll (window_pid, NULL, 10) == pid);
  g_free (window_pid);

#ifdef G_OS_WIN32
  if (has_window)
    AllowSetForegroundWindow ((DWORD) pid);
  else
    /* This early, translations are not available. */
    MessageBoxW (NULL,
                 L"GIMPCraft is installing an update.\n\n"
                 L"It opens by itself when the update is done.",
                 L"GIMPCraft", MB_OK | MB_ICONINFORMATION);
#else
  /* The window may only need another moment, and comes forward by itself. */
  if (! has_window)
    g_printerr ("GIMPCraft is installing an update. "
                "It opens by itself when the update is done.\n");
#endif

  return TRUE;
#else
  return FALSE;
#endif
}

gboolean
gimp_updater_is_supported (void)
{
#ifdef CHECK_UPDATE
  const gchar *feed_url = gimp_updater_get_feed_url ();

  if (! feed_url || ! *feed_url)
    return FALSE;

  /* A package which has another way to update says so in "gimp-release". */
  return (gimp_version_check_update () ||
          strcmp (feed_url, GIMPCRAFT_UPDATE_FEED) != 0);
#else
  return FALSE;
#endif
}

static gboolean
gimp_updater_startup (gpointer data)
{
  GimpUpdater *updater = data;

  if (updater->show_failure)
    {
      updater->show_failure = FALSE;
      gimp_updater_show_dialog ("gimp-update-dialog");
    }
  else if (updater->whats_new)
    {
      /* It tells what is new, and has the list of optional features. */
      gimp_updater_show_dialog ("gimp-welcome-dialog");
    }

  if (updater->config->check_updates)
    {
      if (gimp_updater_check_is_due (updater))
        gimp_updater_start_check (updater, FALSE);
      else
        gimp_updater_announce (updater);
    }

  return G_SOURCE_REMOVE;
}

static void
gimp_updater_delete_previous_thread (GTask        *task,
                                     gpointer      source,
                                     gpointer      path,
                                     GCancellable *cancellable)
{
  GFile *file = g_file_new_for_path (path);

  gimp_file_delete_recursive (file, NULL);
  g_object_unref (file);
}

static gboolean
gimp_updater_started_ok (gpointer data)
{
  gchar *path;

  /* The helper waits for this file. If GIMP is gone before writing it, it
   * puts the previous version back.
   */
  path = gimp_updater_get_path ("started-ok");
  g_file_set_contents (path, GIMPCRAFT_VERSION, -1, NULL);
  g_free (path);

  /* This version works, the one it replaced is not needed any more. */
  path = gimp_updater_get_path ("previous");
  if (g_file_test (path, G_FILE_TEST_IS_DIR) &&
      ! gimp_updater_helper_running (NULL))
    {
      GTask *task = g_task_new (NULL, NULL, NULL, NULL);

      g_task_set_task_data (task, g_strdup (path), g_free);
      g_task_run_in_thread (task, gimp_updater_delete_previous_thread);
      g_object_unref (task);
    }
  g_free (path);

#ifdef __linux__
  if (the_updater)
    g_timeout_add_seconds (1, gimp_updater_clean_up, NULL);
#endif

  return G_SOURCE_REMOVE;
}

static gboolean
gimp_updater_periodic (gpointer data)
{
  GimpUpdater *updater = data;

  if (updater->config->check_updates             &&
      updater->config->check_update_interval > 0 &&
      gimp_updater_check_is_due (updater))
    gimp_updater_start_check (updater, FALSE);

  return G_SOURCE_CONTINUE;
}

/**
 * gimp_updater_start:
 * @gimp:   the #Gimp object.
 * @config: where the settings are.
 *
 * Starts the updater. Nothing in the startup of GIMP waits for it.
 */
void
gimp_updater_start (Gimp           *gimp,
                    GimpCoreConfig *config)
{
  g_return_if_fail (GIMP_IS_GIMP (gimp));
  g_return_if_fail (GIMP_IS_CORE_CONFIG (config));

  if (the_updater || gimp->no_interface || ! gimp_updater_is_supported ())
    return;

  the_updater = g_object_new (GIMP_TYPE_UPDATER, NULL);

  the_updater->gimp             = gimp;
  the_updater->config           = config;
  the_updater->feed_url         = g_strdup (gimp_updater_get_feed_url ());
  the_updater->downloads_prefix =
    gimp_updater_get_downloads_prefix (the_updater->feed_url);

  gimp_updater_restore_state (the_updater);

  /* After everything else which may still cancel quitting. */
  g_signal_connect_after (gimp, "exit",
                          G_CALLBACK (gimp_updater_exit),
                          the_updater);

  g_timeout_add_seconds (STARTED_OK_DELAY, gimp_updater_started_ok, NULL);

  /* A build which isn't a release only checks when asked to. */
  if (strcmp (GIMPCRAFT_VERSION, DEVELOPMENT_VERSION) != 0 ||
      ! the_updater->downloads_prefix)
    {
      g_timeout_add_seconds (STARTUP_DELAY,
                             gimp_updater_startup, the_updater);
      g_timeout_add_seconds (PERIODIC_CHECK,
                             gimp_updater_periodic, the_updater);
    }
}

/**
 * gimp_updater_get:
 *
 * Returns: (nullable) (transfer none): the updater, or %NULL if this copy
 *          of GIMP doesn't have one.
 */
GimpUpdater *
gimp_updater_get (void)
{
  return the_updater;
}

GimpUpdaterPhase
gimp_updater_get_phase (GimpUpdater *updater)
{
  g_return_val_if_fail (GIMP_IS_UPDATER (updater), GIMP_UPDATER_IDLE);

  if (updater->download)
    return GIMP_UPDATER_DOWNLOADING;

  if (updater->checking)
    return GIMP_UPDATER_CHECKING;

  if (updater->release)
    {
      if (updater->error)
        return GIMP_UPDATER_FAILED;

      if (updater->staged_path)
        return GIMP_UPDATER_READY;

      return GIMP_UPDATER_AVAILABLE;
    }

  return GIMP_UPDATER_IDLE;
}

/**
 * gimp_updater_can_install:
 * @updater: the updater.
 *
 * Returns: whether the new version can be installed from here. If not, it
 *          can only be downloaded from its page: this copy was not made by
 *          the installer, or is not an AppImage in a folder which can be
 *          written to, or there is no installer with a known checksum.
 */
gboolean
gimp_updater_can_install (GimpUpdater *updater)
{
  gboolean installed = FALSE;

  g_return_val_if_fail (GIMP_IS_UPDATER (updater), FALSE);

  if (! updater->release            ||
      ! updater->release->asset_url ||
      ! updater->release->asset_sha256)
    return FALSE;

#ifdef G_OS_WIN32
  {
    gchar       *path = g_build_filename (gimp_installation_directory (),
                                          "uninst", NULL);
    GDir        *dir  = g_dir_open (path, 0, NULL);
    const gchar *name;

    while (dir && ! installed && (name = g_dir_read_name (dir)))
      installed = (g_str_has_prefix (name, "unins") &&
                   g_str_has_suffix (name, ".exe"));

    g_clear_pointer (&dir, g_dir_close);
    g_free (path);
  }
#elif defined (__linux__)
  {
    gchar *appimage = gimp_updater_get_appimage ();

    if (appimage)
      {
        gchar *dir = g_path_get_dirname (appimage);

        /* The new file is put next to the old one and gets its name. */
        installed = (g_access (dir, W_OK | X_OK) == 0);
        g_free (dir);
      }

    g_free (appimage);
  }
#endif

  return installed;
}

gboolean
gimp_updater_is_downloaded (GimpUpdater *updater)
{
  g_return_val_if_fail (GIMP_IS_UPDATER (updater), FALSE);

  return updater->staged_path != NULL;
}

gboolean
gimp_updater_get_install_on_exit (GimpUpdater *updater)
{
  g_return_val_if_fail (GIMP_IS_UPDATER (updater), FALSE);

  return updater->install_on_exit;
}

const gchar *
gimp_updater_get_latest_version (GimpUpdater *updater)
{
  g_return_val_if_fail (GIMP_IS_UPDATER (updater), NULL);

  return updater->release ? updater->release->version : NULL;
}

const gchar *
gimp_updater_get_notes (GimpUpdater *updater)
{
  g_return_val_if_fail (GIMP_IS_UPDATER (updater), NULL);

  return updater->release ? updater->release->notes : NULL;
}

const gchar *
gimp_updater_get_page_url (GimpUpdater *updater)
{
  g_return_val_if_fail (GIMP_IS_UPDATER (updater), NULL);

  return updater->release ? updater->release->url : NULL;
}

/**
 * gimp_updater_get_error:
 * @updater: the updater.
 *
 * Returns: (nullable): what went wrong with the last check, download or
 *          installation.
 */
const gchar *
gimp_updater_get_error (GimpUpdater *updater)
{
  g_return_val_if_fail (GIMP_IS_UPDATER (updater), NULL);

  return updater->error;
}

/**
 * gimp_updater_get_whats_new:
 * @updater: the updater.
 * @notes: (out) (optional): the notes of this version.
 *
 * Returns: (nullable): this version, if it was just installed.
 */
const gchar *
gimp_updater_get_whats_new (GimpUpdater  *updater,
                            const gchar **notes)
{
  g_return_val_if_fail (GIMP_IS_UPDATER (updater), NULL);

  if (notes)
    *notes = updater->whats_new_notes;

  return updater->whats_new;
}

void
gimp_updater_get_progress (GimpUpdater *updater,
                           gint64      *received,
                           gint64      *total)
{
  g_return_if_fail (GIMP_IS_UPDATER (updater));

  g_mutex_lock (&updater->mutex);
  *received = updater->received;
  g_mutex_unlock (&updater->mutex);

  *total = updater->release ? updater->release->asset_size : 0;
}

void
gimp_updater_check (GimpUpdater *updater)
{
  g_return_if_fail (GIMP_IS_UPDATER (updater));

  /* Who asks wants to know about whatever there is. */
  gimp_updater_set_state (updater, "skipped-version", NULL);

  gimp_updater_start_check (updater, TRUE);
}

static gboolean
gimp_updater_download_progress (gint64         received,
                                const guint8  *data,
                                gsize          length,
                                gpointer       user_data,
                                GError       **error)
{
  GimpUpdater *updater = user_data;

  g_mutex_lock (&updater->mutex);
  updater->received = received;
  g_mutex_unlock (&updater->mutex);

  return TRUE;
}

static void
gimp_updater_download_thread (GTask        *task,
                              gpointer      source,
                              gpointer      task_data,
                              GCancellable *cancellable)
{
  DownloadTask *data  = task_data;
  GError       *error = NULL;

  if (gimp_updater_fetch_file (data->url, data->path,
                               data->sha256, data->size,
                               gimp_updater_download_progress, source,
                               cancellable, &error))
    g_task_return_boolean (task, TRUE);
  else
    g_task_return_error (task, error);
}

static void
gimp_updater_download_done (GObject      *source,
                            GAsyncResult *result,
                            gpointer      user_data)
{
  GimpUpdater  *updater = GIMP_UPDATER (source);
  DownloadTask *data    = g_task_get_task_data (G_TASK (result));
  GError       *error   = NULL;

  g_clear_object (&updater->download);
  g_clear_handle_id (&updater->progress_id, g_source_remove);

  if (g_task_propagate_boolean (G_TASK (result), &error))
    {
      gimp_updater_set_staged (updater, data->path);
      gimp_updater_save_state (updater);
    }
  else
    {
      if (! g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        {
          gchar *message;

          message = g_strdup_printf (_("The update could not be downloaded: %s"),
                                     error->message);
          gimp_updater_set_error (updater, message);
          g_free (message);
        }

      g_error_free (error);
    }

  gimp_updater_changed (updater);
}

static void
gimp_updater_download_task_free (DownloadTask *data)
{
  g_free (data->url);
  g_free (data->path);
  g_free (data->sha256);
  g_free (data);
}

static gboolean
gimp_updater_progress_timeout (gpointer data)
{
  gimp_updater_changed (data);

  return G_SOURCE_CONTINUE;
}

/**
 * gimp_updater_download:
 * @updater: the updater.
 *
 * Downloads the installer of the new version, continuing where a previous
 * download stopped.
 */
void
gimp_updater_download (GimpUpdater *updater)
{
  DownloadTask *data;
  GTask        *task;

  g_return_if_fail (GIMP_IS_UPDATER (updater));

  if (updater->download || updater->checking || updater->staged_path ||
      ! gimp_updater_can_install (updater))
    return;

  gimp_updater_set_error (updater, NULL);

  /* Installers of other releases are not needed any more. */
  gimp_updater_delete_installers (updater->release->asset_name);

  data = g_new0 (DownloadTask, 1);

  data->url    = g_strdup (updater->release->asset_url);
  data->path   = gimp_updater_get_path (updater->release->asset_name);
  data->sha256 = g_strdup (updater->release->asset_sha256);
  data->size   = updater->release->asset_size;

  updater->received    = 0;
  updater->download    = g_cancellable_new ();
  updater->progress_id = g_timeout_add (PROGRESS_INTERVAL,
                                        gimp_updater_progress_timeout,
                                        updater);

  task = g_task_new (updater, updater->download,
                     gimp_updater_download_done, NULL);
  g_task_set_task_data (task, data,
                        (GDestroyNotify) gimp_updater_download_task_free);
  g_task_run_in_thread (task, gimp_updater_download_thread);
  g_object_unref (task);

  gimp_updater_changed (updater);
}

void
gimp_updater_cancel (GimpUpdater *updater)
{
  g_return_if_fail (GIMP_IS_UPDATER (updater));

  if (updater->download)
    g_cancellable_cancel (updater->download);
}

/**
 * gimp_updater_skip:
 * @updater: the updater.
 *
 * Forgets the new version. The next one will be offered again.
 */
void
gimp_updater_skip (GimpUpdater *updater)
{
  g_return_if_fail (GIMP_IS_UPDATER (updater));

  if (! updater->release || updater->download)
    return;

  gimp_updater_set_state (updater, "skipped-version",
                          updater->release->version);

  /* Also what was received of one which was not downloaded completely. */
  gimp_updater_delete_installers (NULL);

  gimp_updater_set_release (updater, NULL);
  gimp_updater_save_state (updater);
  gimp_updater_changed (updater);
}

void
gimp_updater_install_on_exit (GimpUpdater *updater)
{
  g_return_if_fail (GIMP_IS_UPDATER (updater));

  if (! updater->staged_path)
    return;

  updater->relaunch = FALSE;
  gimp_updater_set_error (updater, NULL);
  gimp_updater_set_install_on_exit (updater, TRUE);
  gimp_updater_save_state (updater);
  gimp_updater_changed (updater);
}

/**
 * gimp_updater_restart:
 * @updater: the updater.
 *
 * Quits, installs the update and starts GIMP again. Unsaved images are
 * asked about as always. If quitting is cancelled there, the update gets
 * installed whenever GIMP is closed.
 */
void
gimp_updater_restart (GimpUpdater *updater)
{
  g_return_if_fail (GIMP_IS_UPDATER (updater));

  if (! updater->staged_path)
    return;

  gimp_updater_install_on_exit (updater);
  updater->relaunch = TRUE;

  gimp_exit (updater->gimp, FALSE);
}

void
gimp_updater_dismiss_whats_new (GimpUpdater *updater)
{
  g_return_if_fail (GIMP_IS_UPDATER (updater));

  g_clear_pointer (&updater->whats_new, g_free);
  g_clear_pointer (&updater->whats_new_notes, g_free);
}


/*  private functions  */

/* Not in the configuration directory, which is copied between computers
 * and backed up: this one holds big files.
 */
static gchar *
gimp_updater_get_path (const gchar *name)
{
  gchar *dir = g_build_filename (g_get_user_data_dir (),
                                 "GIMPCraft", "updates", NULL);
  gchar *path;

  g_mkdir_with_parents (dir, 0700);

  if (! name)
    return dir;

  path = g_build_filename (dir, name, NULL);
  g_free (dir);

  return path;
}

/* Deletes the downloaded installers, also the parts of them, but not those
 * whose name begins with @keep.
 */
static void
gimp_updater_delete_installers (const gchar *keep)
{
  gchar *path = gimp_updater_get_path (NULL);
  GDir  *dir  = g_dir_open (path, 0, NULL);

  if (dir)
    {
      const gchar *name;

      while ((name = g_dir_read_name (dir)))
        if (g_str_has_prefix (name, ASSET_PREFIX) &&
            ! (keep && g_str_has_prefix (name, keep)))
          {
            gchar *old = g_build_filename (path, name, NULL);

            g_unlink (old);
            g_free (old);
          }

      g_dir_close (dir);
    }

  g_free (path);
}

static const gchar *
gimp_updater_get_feed_url (void)
{
  /* Lets a build which isn't a release try another feed. */
  if (strcmp (GIMPCRAFT_VERSION, DEVELOPMENT_VERSION) == 0)
    {
      const gchar *feed_url = g_getenv ("GIMPCRAFT_UPDATE_FEED");

      if (feed_url && *feed_url)
        return feed_url;
    }

  return GIMPCRAFT_UPDATE_FEED;
}

static void
gimp_updater_changed (GimpUpdater *updater)
{
  g_signal_emit (updater, updater_signals[CHANGED], 0);
}

static void
gimp_updater_set_state (GimpUpdater *updater,
                        const gchar *key,
                        const gchar *value)
{
  if (value)
    g_key_file_set_string (updater->state, STATE_GROUP, key, value);
  else
    g_key_file_remove_key (updater->state, STATE_GROUP, key, NULL);
}

static gchar *
gimp_updater_get_state (GimpUpdater *updater,
                        const gchar *key)
{
  return g_key_file_get_string (updater->state, STATE_GROUP, key, NULL);
}

static void
gimp_updater_save_state (GimpUpdater *updater)
{
  gchar  *path  = gimp_updater_get_path ("state");
  GError *error = NULL;

  if (! g_key_file_save_to_file (updater->state, path, &error))
    {
      g_printerr ("%s: %s\n", G_STRFUNC, error->message);
      g_error_free (error);
    }

  g_free (path);
}

static void
gimp_updater_set_release (GimpUpdater        *updater,
                          GimpUpdaterRelease *release)
{
  /* What was downloaded belongs to another release. */
  if (updater->release &&
      (! release ||
       strcmp (release->version, updater->release->version) != 0 ||
       (release->asset_sha256 &&
        g_strcmp0 (release->asset_sha256,
                   updater->release->asset_sha256) != 0)))
    {
      gimp_updater_set_staged (updater, NULL);
      gimp_updater_set_install_on_exit (updater, FALSE);
      gimp_updater_set_error (updater, NULL);
    }

  gimp_updater_release_free (updater->release);
  updater->release = release;

  gimp_updater_set_state (updater, "version",
                          release ? release->version      : NULL);
  gimp_updater_set_state (updater, "notes",
                          release ? release->notes        : NULL);
  gimp_updater_set_state (updater, "url",
                          release ? release->url          : NULL);
  gimp_updater_set_state (updater, "asset-name",
                          release ? release->asset_name   : NULL);
  gimp_updater_set_state (updater, "asset-url",
                          release ? release->asset_url    : NULL);
  gimp_updater_set_state (updater, "asset-sha256",
                          release ? release->asset_sha256 : NULL);

  if (release)
    g_key_file_set_int64 (updater->state, STATE_GROUP, "asset-size",
                          release->asset_size);
  else
    gimp_updater_set_state (updater, "asset-size", NULL);
}

static void
gimp_updater_set_staged (GimpUpdater *updater,
                         const gchar *path)
{
  g_set_str (&updater->staged_path, path);
  gimp_updater_set_state (updater, "staged-path", path);
}

static void
gimp_updater_set_install_on_exit (GimpUpdater *updater,
                                  gboolean     install)
{
  updater->install_on_exit = install;
  gimp_updater_set_state (updater, "install-on-exit",
                          install ? "true" : NULL);
}

static void
gimp_updater_set_error (GimpUpdater *updater,
                        const gchar *message)
{
  g_set_str (&updater->error, message);
}

static gchar *
gimp_updater_result_message (const gchar *result)
{
  if (g_strcmp0 (result, "cancelled") == 0)
    return g_strdup (_("The update was not installed: the permission asked "
                       "by Windows was not given."));

  if (g_strcmp0 (result, "rolledback") == 0)
    return g_strdup (_("The new version did not start, so the previous one "
                       "was put back."));

  if (g_strcmp0 (result, "failed:copy") == 0)
    return g_strdup (_("The update was not installed: the new file could not "
                       "be written. Is there enough free space?"));

  if (g_strcmp0 (result, "failed:changed") == 0)
    return g_strdup (_("The update was not installed: the downloaded file "
                       "was damaged."));

  if (result && g_str_has_prefix (result, "failed:") &&
      strcmp (result, "failed:start") != 0)
    return g_strdup_printf (_("The update was not installed: the installer "
                              "stopped with code %s."),
                            result + strlen ("failed:"));

  return g_strdup (_("The update was not installed."));
}

static void
gimp_updater_restore_state (GimpUpdater *updater)
{
  GimpUpdaterRelease *release;
  gchar              *path;
  gchar              *version;
  gchar              *last_run;
  gchar              *attempt;
  gchar              *staged;
  gchar              *install;
  gchar              *asset;
  gboolean            helper_running = gimp_updater_helper_running (NULL);

  path = gimp_updater_get_path ("state");
  g_key_file_load_from_file (updater->state, path, G_KEY_FILE_NONE, NULL);
  g_free (path);

  version  = gimp_updater_get_state (updater, "version");
  last_run = gimp_updater_get_state (updater, "last-run-version");
  attempt  = gimp_updater_get_state (updater, "attempt-version");
  staged   = gimp_updater_get_state (updater, "staged-path");
  install  = gimp_updater_get_state (updater, "install-on-exit");
  asset    = gimp_updater_get_state (updater, "asset-name");

  /* Versions which could not update themselves on this system remembered the
   * file for another one. Forget about that release, and look it up again.
   */
  if (asset && ! gimp_updater_is_asset (asset, ASSET_PREFIX, ASSET_SUFFIX))
    {
      g_clear_pointer (&version, g_free);
      gimp_updater_set_state (updater, "announced-version", NULL);
      g_object_set (updater->config,
                    "check-update-timestamp", (gint64) 0,
                    NULL);
    }
  g_free (asset);

  if (last_run &&
      gimp_updater_version_cmp (GIMPCRAFT_VERSION, last_run) > 0)
    {
      updater->whats_new = g_strdup (GIMPCRAFT_VERSION);

      if (g_strcmp0 (version, GIMPCRAFT_VERSION) == 0)
        updater->whats_new_notes = gimp_updater_get_state (updater, "notes");
    }

  gimp_updater_set_state (updater, "last-run-version", GIMPCRAFT_VERSION);

  if (version &&
      gimp_updater_version_cmp (version, GIMPCRAFT_VERSION) > 0)
    {
      release = g_new0 (GimpUpdaterRelease, 1);

      release->version      = g_strdup (version);
      release->notes        = gimp_updater_get_state (updater, "notes");
      release->url          = gimp_updater_get_state (updater, "url");
      release->asset_name   = gimp_updater_get_state (updater, "asset-name");
      release->asset_url    = gimp_updater_get_state (updater, "asset-url");
      release->asset_sha256 = gimp_updater_get_state (updater, "asset-sha256");
      release->asset_size   = g_key_file_get_int64 (updater->state,
                                                    STATE_GROUP,
                                                    "asset-size", NULL);
      updater->release = release;

      if (staged && g_file_test (staged, G_FILE_TEST_IS_REGULAR))
        {
          gimp_updater_set_staged (updater, staged);
          updater->install_on_exit = (install != NULL);
        }
      else
        {
          gimp_updater_set_staged (updater, NULL);
          gimp_updater_set_install_on_exit (updater, FALSE);
        }
    }
  else
    {
      /* There is nothing to update to: this version was installed by the
       * helper, or by hand.
       */
      if (! helper_running)
        gimp_updater_delete_installers (NULL);

      gimp_updater_set_release (updater, NULL);
      gimp_updater_set_staged (updater, NULL);
      gimp_updater_set_install_on_exit (updater, FALSE);
    }

  /* What the helper was started with. While there is an attempt whose result
   * was not looked at, it may just be starting.
   */
  if (! attempt && ! helper_running)
    {
      const gchar * const names[] =
      {
        "install-update.ps1",
        "install-settings.json",
        "install-copy.log",
        "install-setup.log"
      };

      for (gint i = 0; i < G_N_ELEMENTS (names); i++)
        {
          path = gimp_updater_get_path (names[i]);
          g_unlink (path);
          g_free (path);
        }
    }

  /* If the helper is still at work, the next start will tell. */
  if (attempt && ! helper_running)
    {
      gchar *result = NULL;

      path = gimp_updater_get_path ("install-result");
      g_file_get_contents (path, &result, NULL, NULL);
      g_unlink (path);
      g_free (path);

      if (result)
        g_strstrip (result);

      if (updater->release &&
          strcmp (updater->release->version, attempt) == 0)
        {
          gchar *message = gimp_updater_result_message (result);

          /* Trying again is up to the user. */
          gimp_updater_set_install_on_exit (updater, FALSE);

          if (g_strcmp0 (result, "failed:changed") == 0)
            gimp_updater_set_staged (updater, NULL);

          gimp_updater_set_error (updater, message);
          updater->show_failure = TRUE;
          g_free (message);
        }

      gimp_updater_set_state (updater, "attempt-version", NULL);
      g_free (result);
    }

  gimp_updater_save_state (updater);

  g_free (version);
  g_free (last_run);
  g_free (attempt);
  g_free (staged);
  g_free (install);
}

static gboolean
gimp_updater_check_is_due (GimpUpdater *updater)
{
  gint64 last     = updater->config->check_update_timestamp;
  gint64 now      = g_get_real_time () / G_USEC_PER_SEC;
  gint64 interval = updater->config->check_update_interval * 3600;

  /* The clock may have been wrong. */
  return (last <= 0 || last > now || now - last >= interval);
}

static void
gimp_updater_check_data_free (CheckData *data)
{
  g_free (data->feed_url);
  g_free (data->downloads_prefix);
  g_free (data);
}

static void
gimp_updater_check_thread (GTask        *task,
                           gpointer      source,
                           gpointer      task_data,
                           GCancellable *cancellable)
{
  CheckData          *data    = task_data;
  GimpUpdaterRelease *release = NULL;
  GError             *error   = NULL;
  gchar              *json;

  json = gimp_updater_http_get_text (data->feed_url, cancellable, &error);

  if (json)
    {
      release = gimp_updater_parse_release (json, -1,
                                            ASSET_PREFIX, ASSET_SUFFIX,
                                            data->downloads_prefix, &error);
      g_free (json);
    }
  else if (g_error_matches (error, GIMP_UPDATER_ERROR,
                            GIMP_UPDATER_ERROR_NOT_FOUND))
    {
      /* Nothing was released yet. */
      g_error_free (error);
      g_task_return_pointer (task, NULL, NULL);
      return;
    }

  if (! release)
    {
      g_task_return_error (task, error);
      return;
    }

  /* GitHub knows the checksum of every file, but if it doesn't tell, it is
   * also in a file of the release. An installer without one is not used.
   */
  if (release->asset_url && ! release->asset_sha256)
    {
      gchar *dir  = g_path_get_dirname (release->asset_url);
      gchar *url  = g_strconcat (dir, "/SHA256SUMS", NULL);
      gchar *sums = gimp_updater_http_get_text (url, cancellable, NULL);

      if (sums)
        release->asset_sha256 = gimp_updater_sums_lookup (sums,
                                                          release->asset_name);

      g_free (dir);
      g_free (url);
      g_free (sums);
    }

  g_task_return_pointer (task, release,
                         (GDestroyNotify) gimp_updater_release_free);
}

static void
gimp_updater_check_done (GObject      *source,
                         GAsyncResult *result,
                         gpointer      user_data)
{
  GimpUpdater        *updater = GIMP_UPDATER (source);
  GimpUpdaterRelease *release;
  GError             *error   = NULL;
  gchar              *skipped;

  updater->checking = FALSE;

  release = g_task_propagate_pointer (G_TASK (result), &error);

  if (error)
    {
      GIMP_LOG (UPDATE, "check failed: %s", error->message);

      /* Being offline is nothing to bother the user with, unless they
       * asked. The next automatic check will come soon enough.
       */
      if (updater->manual_check)
        {
          gchar *message;

          message = g_strdup_printf (_("Could not check for updates: %s"),
                                     error->message);
          /* Not an error of the update which may be known already. */
          if (! updater->release)
            gimp_updater_set_error (updater, message);
          g_free (message);
        }

      g_error_free (error);
      gimp_updater_changed (updater);
      return;
    }

  g_object_set (updater->config,
                "check-update-timestamp", g_get_real_time () / G_USEC_PER_SEC,
                NULL);

  /* After an installation by hand nobody has told yet what is new. */
  if (release && updater->whats_new && ! updater->whats_new_notes &&
      gimp_updater_version_cmp (release->version, updater->whats_new) == 0)
    updater->whats_new_notes = g_strdup (release->notes);

  skipped = gimp_updater_get_state (updater, "skipped-version");

  if (release &&
      (gimp_updater_version_cmp (release->version, GIMPCRAFT_VERSION) <= 0 ||
       g_strcmp0 (release->version, skipped) == 0))
    g_clear_pointer (&release, gimp_updater_release_free);

  g_free (skipped);

  GIMP_LOG (UPDATE, "running %s, update available: %s", GIMPCRAFT_VERSION,
            release ? release->version : "none");

  gimp_updater_set_release (updater, release);
  gimp_updater_save_state (updater);
  gimp_updater_changed (updater);

  if (! updater->manual_check)
    gimp_updater_announce (updater);
}

static void
gimp_updater_start_check (GimpUpdater *updater,
                          gboolean     manual)
{
  CheckData *data;
  GTask     *task;

  if (updater->checking)
    {
      updater->manual_check |= manual;
      return;
    }

  if (updater->download)
    return;

  updater->checking     = TRUE;
  updater->manual_check = manual;

  /* The error of a check. The one of an installation stays. */
  if (! updater->release)
    gimp_updater_set_error (updater, NULL);

  data = g_new0 (CheckData, 1);

  data->feed_url         = g_strdup (updater->feed_url);
  data->downloads_prefix = g_strdup (updater->downloads_prefix);

  task = g_task_new (updater, NULL, gimp_updater_check_done, NULL);
  g_task_set_task_data (task, data,
                        (GDestroyNotify) gimp_updater_check_data_free);
  g_task_run_in_thread (task, gimp_updater_check_thread);
  g_object_unref (task);

  gimp_updater_changed (updater);
}

/* Every new version is only announced once. */
static void
gimp_updater_announce (GimpUpdater *updater)
{
  gchar *announced;

  if (gimp_updater_get_phase (updater) != GIMP_UPDATER_AVAILABLE)
    return;

  announced = gimp_updater_get_state (updater, "announced-version");

  if (g_strcmp0 (announced, updater->release->version) != 0)
    {
      gimp_updater_set_state (updater, "announced-version",
                              updater->release->version);
      gimp_updater_save_state (updater);

      gimp_updater_show_dialog ("gimp-update-dialog");
    }

  g_free (announced);
}

static void
gimp_updater_show_dialog (const gchar *name)
{
  gimp_dialog_factory_dialog_new (gimp_dialog_factory_get_singleton (),
                                  gimp_get_monitor_at_pointer (),
                                  NULL, NULL,
                                  name, -1, TRUE);
}

/* The helper writes its process ID to a file as long as it works. */
static gboolean
gimp_updater_helper_running (gint64 *pid)
{
#ifdef CAN_RUN_HELPER
  gchar    *path     = gimp_updater_get_path ("install-running");
  gchar    *contents = NULL;
  gint64    helper   = 0;
  gboolean  running  = FALSE;
  GStatBuf  info;

  if (g_file_get_contents (path, &contents, NULL, NULL) &&
      g_stat (path, &info) == 0)
    {
      helper = g_ascii_strtoll (contents, NULL, 10);

      if (g_get_real_time () / G_USEC_PER_SEC - info.st_mtime > HELPER_MAX_AGE)
        {
          /* It was killed: the process may be any other by now. */
          g_unlink (path);
        }
      else if (helper > 0)
        {
#ifdef G_OS_WIN32
          HANDLE process = OpenProcess (SYNCHRONIZE, FALSE, (DWORD) helper);

          if (process)
            {
              running = (WaitForSingleObject (process, 0) == WAIT_TIMEOUT);
              CloseHandle (process);
            }
#else
          /* Its number may belong to another process already, for instance
           * after the computer was turned off in the middle of an update.
           */
          gchar *cmdline = NULL;
          gchar *file;
          gsize  length  = 0;

          file = g_strdup_printf ("/proc/%" G_GINT64_FORMAT "/cmdline", helper);

          /* It is empty for a moment whenever the process becomes another
           * program, as the AppImage does twice until the script runs.
           */
          for (gint i = 0;
               i < 10 && g_file_get_contents (file, &cmdline, &length, NULL) &&
               length == 0;
               i++)
            {
              g_clear_pointer (&cmdline, g_free);
              g_usleep (G_USEC_PER_SEC / 100);
            }

          if (cmdline)
            {
              for (gsize i = 0; i < length; i++)
                if (cmdline[i] == '\0')
                  cmdline[i] = ' ';

              running = (strstr (cmdline, "install-update") != NULL);
            }
          g_free (cmdline);
          g_free (file);
#endif
        }
    }

  g_free (contents);
  g_free (path);

  if (pid)
    *pid = helper;

  return running;
#else
  if (pid)
    *pid = 0;

  return FALSE;
#endif
}

#ifdef CAN_RUN_HELPER

static void
add_string (JsonObject  *object,
            const gchar *name,
            gchar       *value)
{
  json_object_set_string_member (object, name, value);
  g_free (value);
}

/* The words of the window which the helper shows. */
static JsonObject *
gimp_updater_get_texts (const gchar *version)
{
  JsonObject *texts = json_object_new ();

  add_string (texts, "Title",
              g_strdup (_("Updating GIMPCraft")));
  add_string (texts, "Subtitle",
              g_strdup_printf (_("GIMPCraft %s is on its way"), version));
  add_string (texts, "Closing",
              g_strdup (_("Closing GIMPCraft...")));
  add_string (texts, "Backup",
              g_strdup (_("Keeping your current version, just in case...")));
  add_string (texts, "BackupDetail",
              g_strdup (_("If the new version does not start, this one is put back.")));
#ifdef G_OS_WIN32
  add_string (texts, "Permission",
              g_strdup (_("Waiting for your permission...")));
  add_string (texts, "PermissionDetail",
              g_strdup (_("Windows asks whether the update may be installed. Choose Yes.")));
  add_string (texts, "InstallingDetail",
              g_strdup (_("This takes a few minutes. You can keep using other applications.")));
#else
  add_string (texts, "InstallingDetail",
              g_strdup (_("This only takes a moment.")));
#endif
  add_string (texts, "Installing",
              g_strdup_printf (_("Installing GIMPCraft %s..."), version));
  add_string (texts, "DoneTitle",
              g_strdup_printf (_("GIMPCraft %s is ready"), version));
  add_string (texts, "Done",
              g_strdup (_("The update is installed.")));
  add_string (texts, "DoneDetail",
              g_strdup (_("Your images and settings are where you left them.")));
#ifdef G_OS_WIN32
  add_string (texts, "CancelledTitle",
              g_strdup (_("Update cancelled")));
  add_string (texts, "Cancelled",
              g_strdup (_("The permission asked by Windows was not given.")));
  add_string (texts, "CancelledDetail",
              g_strdup (_("The update stays downloaded. Open GIMPCraft to try again.")));
#endif
  add_string (texts, "FailedTitle",
              g_strdup (_("The update was not installed")));
  add_string (texts, "Failed",
              g_strdup (_("Your current version is still there.")));
#ifdef G_OS_WIN32
  /* Translators: keep {code} as it is, it is replaced by a number. */
  add_string (texts, "FailedDetail",
              g_strdup (_("The installer stopped with code {code}. Open GIMPCraft to try again.")));
  add_string (texts, "FailedStartDetail",
              g_strdup (_("The installer could not be started. Open GIMPCraft to try again.")));
#else
  add_string (texts, "FailedCopyDetail",
              g_strdup (_("The new file could not be written. Is there enough free space?")));
  add_string (texts, "FailedChangedDetail",
              g_strdup (_("The downloaded file was damaged. Open GIMPCraft to download it again.")));
#endif
  add_string (texts, "Open",
              g_strdup (_("Open GIMPCraft")));
  add_string (texts, "Close",
              g_strdup (_("Close")));
  add_string (texts, "Minimize",
              g_strdup (_("Minimize")));

  return texts;
}

#endif /* CAN_RUN_HELPER */

#ifdef G_OS_WIN32

static void
add_path (JsonObject  *object,
          const gchar *name,
          gchar       *path)
{
  g_strdelimit (path, "/", '\\');
  add_string (object, name, path);
}

static gboolean
gimp_updater_launch_helper (GimpUpdater  *updater,
                            GError      **error)
{
  JsonObject          *settings;
  JsonNode            *node;
  STARTUPINFOW         startup  = { 0, };
  PROCESS_INFORMATION  process  = { 0, };
  wchar_t              exe[MAX_PATH * 4];
  wchar_t              system_dir[MAX_PATH];
  gchar               *script;
  gchar               *settings_path;
  gchar               *text;
  gchar               *system;
  gchar               *powershell;
  gchar               *dir;
  gchar               *command;
  gunichar2           *wide_powershell;
  gunichar2           *wide_command;
  gunichar2           *wide_dir;
  gboolean             success;

  script        = gimp_updater_get_path ("install-update.ps1");
  settings_path = gimp_updater_get_path ("install-settings.json");
  g_strdelimit (script, "/", '\\');
  g_strdelimit (settings_path, "/", '\\');

  settings = json_object_new ();

  json_object_set_int_member (settings, "pid", GetCurrentProcessId ());
  json_object_set_boolean_member (settings, "relaunch", updater->relaunch);
  json_object_set_string_member (settings, "sha256",
                                 updater->release->asset_sha256);
  add_path (settings, "installer",
            g_strdup (updater->staged_path));
  add_path (settings, "installDir",
            g_strdup (gimp_installation_directory ()));
  add_path (settings, "workDir",
            gimp_updater_get_path (NULL));

  memset (exe, 0, sizeof (exe));
  GetModuleFileNameW (NULL, exe, G_N_ELEMENTS (exe) - 1);
  add_path (settings, "exe",
            g_utf16_to_utf8 ((gunichar2 *) exe, -1, NULL, NULL, NULL));

  json_object_set_object_member (settings, "texts",
                                 gimp_updater_get_texts (updater->release->version));

  node = json_node_init_object (json_node_alloc (), settings);
  text = json_to_string (node, TRUE);
  json_node_free (node);
  json_object_unref (settings);

  success = (g_file_set_contents (script,
                                  (const gchar *) gimp_updater_script,
                                  sizeof (gimp_updater_script), error) &&
             g_file_set_contents (settings_path, text, -1, error));
  g_free (text);

  if (! success)
    {
      g_free (script);
      g_free (settings_path);
      return FALSE;
    }

  GetSystemDirectoryW (system_dir, G_N_ELEMENTS (system_dir));
  system     = g_utf16_to_utf8 ((gunichar2 *) system_dir, -1,
                                NULL, NULL, NULL);
  powershell = g_strconcat (system,
                            "\\WindowsPowerShell\\v1.0\\powershell.exe", NULL);

  /* -Sta: the window is made with WPF, which needs it. */
  command = g_strdup_printf ("\"%s\" -NoProfile -Sta -ExecutionPolicy Bypass "
                             "-WindowStyle Hidden -File \"%s\" -Settings \"%s\"",
                             powershell, script, settings_path);
  dir     = gimp_updater_get_path (NULL);

  wide_powershell = g_utf8_to_utf16 (powershell, -1, NULL, NULL, NULL);
  wide_command    = g_utf8_to_utf16 (command, -1, NULL, NULL, NULL);
  wide_dir        = g_utf8_to_utf16 (dir, -1, NULL, NULL, NULL);

  startup.cb = sizeof (startup);

  /* The helper must not use anything of the installation it replaces: not
   * its folder as the current one, nor its libraries.
   */
  SetDllDirectoryW (NULL);

  /* Lets its window come to the front when GIMP is gone. */
  AllowSetForegroundWindow (ASFW_ANY);

  success = CreateProcessW ((wchar_t *) wide_powershell,
                            (wchar_t *) wide_command,
                            NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL,
                            (wchar_t *) wide_dir, &startup, &process);
  if (success)
    {
      CloseHandle (process.hThread);
      CloseHandle (process.hProcess);
    }
  else
    {
      gchar *message = g_win32_error_message (GetLastError ());

      g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_FAILED, message);
      g_free (message);
    }

  g_free (wide_powershell);
  g_free (wide_command);
  g_free (wide_dir);
  g_free (powershell);
  g_free (system);
  g_free (command);
  g_free (dir);
  g_free (script);
  g_free (settings_path);

  return success;
}

#endif /* G_OS_WIN32 */

#ifdef __linux__

/* The AppImage this copy of GIMP was started from, or %NULL. */
static gchar *
gimp_updater_get_appimage (void)
{
  const gchar *appimage = g_getenv ("APPIMAGE");
  const gchar *appdir   = g_getenv ("APPDIR");
  gchar       *real     = NULL;
  gchar       *mounted;
  gchar       *installation;

  if (! appimage || ! g_path_is_absolute (appimage) || ! appdir)
    return NULL;

  /* The variables may come from another AppImage which started this GIMP. */
  mounted      = realpath (appdir, NULL);
  installation = realpath (gimp_installation_directory (), NULL);

  if (mounted && installation                   &&
      g_str_has_prefix (installation, mounted)  &&
      (installation[strlen (mounted)] == '/' ||
       installation[strlen (mounted)] == '\0')  &&
      g_file_test (appimage, G_FILE_TEST_IS_REGULAR))
    {
      /* A link to it stays a link. */
      real = realpath (appimage, NULL);
    }

  free (mounted);
  free (installation);

  if (real)
    {
      gchar *result = g_strdup (real);

      free (real);
      return result;
    }

  return NULL;
}

static gchar *
gimp_updater_get_names (GList *paths)
{
  GString *names = g_string_new (NULL);

  for (; paths; paths = g_list_next (paths))
    {
      gchar *name = g_path_get_basename (paths->data);

      g_string_append_printf (names, "%s%s", names->len ? "\n" : "", name);
      g_free (name);
    }

  return g_string_free (names, FALSE);
}

static void
gimp_updater_old_versions_response (GtkWidget   *dialog,
                                    gint         response,
                                    GimpUpdater *updater)
{
  GList *paths = g_object_get_data (G_OBJECT (dialog), "paths");

  if (response == GTK_RESPONSE_OK)
    {
      gchar       *menu    = g_build_filename (g_get_user_data_dir (),
                                               "applications", NULL);
      const gchar *folders[] =
        {
          menu, g_get_user_special_dir (G_USER_DIRECTORY_DESKTOP), NULL
        };

      gimp_updater_delete_old_versions (paths,
                                        g_object_get_data (G_OBJECT (dialog),
                                                           "appimage"),
                                        folders);
      g_free (menu);
    }
  else
    {
      /* These are not asked about again, only newer ones. */
      gchar *names = gimp_updater_get_names (paths);

      gimp_updater_set_state (updater, "kept-versions", names);
      gimp_updater_save_state (updater);
      g_free (names);
    }

  gtk_widget_destroy (dialog);
}

static void
gimp_updater_free_paths (gpointer paths)
{
  g_list_free_full (paths, g_free);
}

/* What this version replaced is deleted now that it works. AppImages which the
 * user has downloaded before are theirs: asks once.
 */
static gboolean
gimp_updater_clean_up (gpointer data)
{
  GimpUpdater *updater = the_updater;
  gchar       *appimage;
  gchar       *previous;
  gchar       *names;
  gchar       *kept;
  GList       *paths;
  gint64       size = 0;

  if (! updater)
    return G_SOURCE_REMOVE;

  /* Another question is open: waits, two at once can't be answered. */
  if (gtk_grab_get_current ())
    return G_SOURCE_CONTINUE;

  appimage = gimp_updater_get_appimage ();
  if (! appimage)
    return G_SOURCE_REMOVE;

  previous = g_strconcat (appimage, ".previous", NULL);
  g_unlink (previous);
  g_free (previous);

  paths = gimp_updater_find_old_versions (appimage, GIMPCRAFT_VERSION, &size);
  names = gimp_updater_get_names (paths);
  kept  = gimp_updater_get_state (updater, "kept-versions");

  if (paths && g_strcmp0 (names, kept) != 0)
    {
      GtkWidget *dialog;
      GtkWidget *label;
      gchar     *takes = g_format_size (size);
      gchar     *text;

      dialog = gimp_dialog_new (_("Older Versions"),
                                "gimp-old-versions-dialog",
                                NULL, 0, NULL, NULL,

                                _("_Keep"),   GTK_RESPONSE_CANCEL,
                                _("_Delete"), GTK_RESPONSE_OK,

                                NULL);
      gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
      gtk_window_set_resizable (GTK_WINDOW (dialog), FALSE);

      text = g_strdup_printf (_("These older versions of GIMPCraft are still on "
                                "your computer. They take %s and are not needed "
                                "any more. Your pictures and settings stay.\n\n"
                                "%s"),
                              takes, names);
      label = gtk_label_new (text);
      gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 60);
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      g_object_set (label, "margin", 12, NULL);
      gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                          label, TRUE, TRUE, 0);
      gtk_widget_show (label);
      g_free (text);
      g_free (takes);

      g_object_set_data_full (G_OBJECT (dialog), "paths", paths,
                              gimp_updater_free_paths);
      g_object_set_data_full (G_OBJECT (dialog), "appimage",
                              g_strdup (appimage), g_free);
      g_signal_connect_object (dialog, "response",
                               G_CALLBACK (gimp_updater_old_versions_response),
                               updater, 0);
      gtk_window_present (GTK_WINDOW (dialog));
    }
  else
    {
      gimp_updater_free_paths (paths);
    }

  g_free (names);
  g_free (kept);
  g_free (appimage);

  return G_SOURCE_REMOVE;
}

static void
gimp_updater_helper_setup (gpointer data)
{
  /* The end of GIMP, or of the terminal it was started from, is not its end. */
  setsid ();
}

/* The helper is a Python script. This AppImage is started once more for it, with
 * an option which "AppRun" knows: it has all that the script needs, and stays
 * usable as long as the script runs, even when its file is replaced.
 */
static gboolean
gimp_updater_launch_helper (GimpUpdater  *updater,
                            GError      **error)
{
  JsonObject  *settings;
  JsonNode    *node;
  gchar       *argv[5];
  gchar      **envp;
  gchar       *appimage;
  gchar       *script;
  gchar       *settings_path;
  gchar       *text;
  GPid         pid     = 0;
  gboolean     success;

  appimage = gimp_updater_get_appimage ();

  if (! appimage)
    {
      g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_NOENT,
                           "the AppImage is gone");
      return FALSE;
    }

  script        = gimp_updater_get_path ("install-update.py");
  settings_path = gimp_updater_get_path ("install-settings.json");

  settings = json_object_new ();

  json_object_set_int_member (settings, "pid", getpid ());
  json_object_set_boolean_member (settings, "relaunch", updater->relaunch);
  json_object_set_string_member (settings, "sha256",
                                 updater->release->asset_sha256);
  json_object_set_string_member (settings, "installer", updater->staged_path);
  json_object_set_string_member (settings, "target", appimage);
  add_string (settings, "workDir", gimp_updater_get_path (NULL));
  json_object_set_object_member (settings, "texts",
                                 gimp_updater_get_texts (updater->release->version));

  node = json_node_init_object (json_node_alloc (), settings);
  text = json_to_string (node, TRUE);
  json_node_free (node);
  json_object_unref (settings);

  success = (g_file_set_contents (script,
                                  (const gchar *) gimp_updater_script,
                                  sizeof (gimp_updater_script), error) &&
             g_file_set_contents (settings_path, text, -1, error));
  g_free (text);

  if (success)
    {
      argv[0] = appimage;
      argv[1] = "--install-update";
      argv[2] = script;
      argv[3] = settings_path;
      argv[4] = NULL;

      envp = gimp_updater_clean_environment (g_get_environ (),
                                             g_getenv ("APPDIR"));

      success = g_spawn_async ("/", argv, envp,
                               G_SPAWN_STDOUT_TO_DEV_NULL |
                               G_SPAWN_STDERR_TO_DEV_NULL,
                               gimp_updater_helper_setup, NULL, &pid, error);
      g_strfreev (envp);
    }

  if (success)
    {
      /* It writes its own when it runs, but a GIMP which is opened before must
       * know as well.
       */
      gchar *path   = gimp_updater_get_path ("install-running");
      gchar *number = g_strdup_printf ("%d", (gint) pid);

      if (! g_file_test (path, G_FILE_TEST_EXISTS) ||
          ! gimp_updater_helper_running (NULL))
        g_file_set_contents (path, number, -1, NULL);

      g_free (number);
      g_free (path);
    }

  g_free (appimage);
  g_free (script);
  g_free (settings_path);

  return success;
}

#endif /* __linux__ */

static gboolean
gimp_updater_exit (Gimp        *gimp,
                   gboolean     force,
                   GimpUpdater *updater)
{
  /* What was received is kept for the next time. */
  gimp_updater_cancel (updater);

#ifdef CAN_RUN_HELPER
  if (updater->install_on_exit && updater->staged_path)
    {
      GError *error = NULL;
      gchar  *path;

      path = gimp_updater_get_path ("install-result");
      g_unlink (path);
      g_free (path);

      path = gimp_updater_get_path ("relaunch-after-install");
      g_unlink (path);
      g_free (path);

      /* The next start compares this to its own version. */
      gimp_updater_set_state (updater, "attempt-version",
                              updater->release->version);
      gimp_updater_set_install_on_exit (updater, FALSE);
      gimp_updater_save_state (updater);

      if (! gimp_updater_launch_helper (updater, &error))
        {
          g_printerr ("%s: %s\n", G_STRFUNC, error->message);
          g_error_free (error);
        }

      gimp_updater_set_staged (updater, NULL);
    }
#endif

  return FALSE; /* continue exiting */
}
