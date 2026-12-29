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

/* gimpautosave.c — Keeps a copy of what is not saved yet, for a power cut or a
 *                  crash.
 *
 * exports: see gimpautosave.h
 * used_by: app/gui/gui.c, app/app.c
 * related: app/core/gimp-session-files.c — knows if another GIMP is running
 * rules:   The files of the user are never written to, the copies are in the
 *          cache folder. A copy is deleted when the image is saved or closed.
 *          Nothing is copied while the user does something.
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>

#ifdef G_OS_WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "gui-types.h"

#include "core/gimp.h"
#include "core/gimp-session-files.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimplist.h"
#include "core/gimptoolinfo.h"

#include "tools/gimpfiltertool.h"
#include "tools/gimptransformtool.h"
#include "tools/gimptool.h"
#include "tools/gimptoolcontrol.h"
#include "tools/tool_manager.h"

#include "xcf/xcf.h"

#include "gimpautosave.h"
#include "gui.h"

#include "gimp-intl.h"


#define CHECK_INTERVAL 10                         /*  seconds       */
#define SAVE_INTERVAL  (120 * G_USEC_PER_SEC)     /*  microseconds  */
#define QUIET_TIME     (2   * G_USEC_PER_SEC)
#define COPY_PREFIX         "unsaved-"
#define GROUP          "image"


typedef struct
{
  gchar    *path;          /*  the copy, without the extension  */
  gboolean  changed;
  gint64    changed_time;
  gint64    saved_time;
  gint64    interval;
} Copy;


static guint         check_id      = 0;
static GQuark        copy_quark    = 0;
static GQuark        dirty_handler = 0;
static GQuark        saved_handler = 0;


/*  private functions  */

static gchar *
get_folder (void)
{
  return g_build_filename (gimp_cache_directory (), "unsaved", NULL);
}

static void
delete_files (const gchar *path)
{
  gchar *xcf = g_strconcat (path, ".xcf", NULL);
  gchar *ini = g_strconcat (path, ".ini", NULL);

  g_unlink (xcf);
  g_unlink (ini);

  g_free (xcf);
  g_free (ini);
}

static void
copy_free (Copy *copy)
{
  delete_files (copy->path);
  g_free (copy->path);
  g_free (copy);
}

static Copy *
get_copy (GimpImage *image)
{
  Copy *copy = g_object_get_qdata (G_OBJECT (image), copy_quark);

  if (! copy)
    {
      gchar *folder = get_folder ();
      gchar *name   = g_strdup_printf (COPY_PREFIX "%d-%d",
                                       (gint) getpid (),
                                       gimp_image_get_id (image));

      copy           = g_new0 (Copy, 1);
      copy->path     = g_build_filename (folder, name, NULL);
      copy->interval = SAVE_INTERVAL;
      /*  the first copy is not made at once either  */
      copy->saved_time = g_get_monotonic_time () - SAVE_INTERVAL * 3 / 4;

      g_object_set_qdata_full (G_OBJECT (image), copy_quark, copy,
                               (GDestroyNotify) copy_free);

      g_free (name);
      g_free (folder);
    }

  return copy;
}

static void
image_dirty (GimpImage     *image,
             GimpDirtyMask  dirty_mask,
             gpointer       data)
{
  Copy *copy = get_copy (image);

  copy->changed      = TRUE;
  copy->changed_time = g_get_monotonic_time ();
}

/*  There is a file of the user now, which is as good  */
static void
image_saved (GimpImage *image,
             GFile     *file,
             gpointer   data)
{
  g_object_set_qdata (G_OBJECT (image), copy_quark, NULL);
}

static void
image_removed (GimpContainer *container,
               GimpImage     *image,
               gpointer       data)
{
  g_object_set_qdata (G_OBJECT (image), copy_quark, NULL);
}

static gboolean
write_copy (Gimp      *gimp,
            GimpImage *image,
            Copy      *copy)
{
  gchar         *folder  = get_folder ();
  gchar         *xcf     = g_strconcat (copy->path, ".xcf", NULL);
  gchar         *part    = g_strconcat (copy->path, ".part", NULL);
  gchar         *ini     = g_strconcat (copy->path, ".ini", NULL);
  GFile         *file    = g_file_new_for_path (part);
  GFile         *own     = gimp_image_get_file (image);
  GFile         *origin  = own ? own : gimp_image_get_imported_file (image);
  GOutputStream *output  = NULL;
  gboolean       success = FALSE;

  if (g_mkdir_with_parents (folder, 0700) == 0)
    output = G_OUTPUT_STREAM (g_file_replace (file, NULL, FALSE,
                                              G_FILE_CREATE_PRIVATE,
                                              NULL, NULL));

  if (output)
    {
      GError *error = NULL;

      success = xcf_save_stream (gimp, image, output, file, NULL, &error);
      g_object_unref (output);

      if (error)
        {
          g_printerr ("No copy of the unsaved image: %s\n", error->message);
          g_clear_error (&error);
        }
    }

  if (success)
    {
      GKeyFile *key = g_key_file_new ();

      if (origin)
        {
          gchar *uri = g_file_get_uri (origin);

          g_key_file_set_string  (key, GROUP, "file", uri);
          g_key_file_set_boolean (key, GROUP, "project", own != NULL);
          g_free (uri);
        }
      else
        {
          g_key_file_set_boolean (key, GROUP, "project", FALSE);
        }

      g_key_file_save_to_file (key, ini, NULL);
      g_key_file_unref (key);

      /*  the last good copy is there until the new one is complete  */
      success = (g_rename (part, xcf) == 0);
    }

  if (! success)
    g_unlink (part);

  g_object_unref (file);
  g_free (folder);
  g_free (xcf);
  g_free (part);
  g_free (ini);

  return success;
}

static gboolean
user_is_busy (Gimp *gimp)
{
  GimpTool        *tool = tool_manager_get_active (gimp);
  GdkDisplay      *display;
  GdkModifierType  state = 0;

  if (gimp->busy || gtk_grab_get_current ())
    return TRUE;

  if (tool)
    {
      if (gimp_tool_control_is_active (tool->control))
        return TRUE;

      /*  its result is not in the image yet  */
      if (tool->display &&
          (GIMP_IS_FILTER_TOOL (tool) || GIMP_IS_TRANSFORM_TOOL (tool)))
        return TRUE;
    }

  display = gdk_display_get_default ();
  if (display)
    {
      GdkSeat   *seat    = gdk_display_get_default_seat (display);
      GdkDevice *pointer = gdk_seat_get_pointer (seat);

      if (pointer)
        gdk_device_get_state (pointer,
                              gdk_screen_get_root_window (gdk_display_get_default_screen (display)),
                              NULL, &state);
    }

  return (state & (GDK_BUTTON1_MASK | GDK_BUTTON2_MASK | GDK_BUTTON3_MASK)) != 0;
}

static gboolean
check_images (gpointer data)
{
  Gimp   *gimp = data;
  GList  *list;
  gint64  now  = g_get_monotonic_time ();

  if (user_is_busy (gimp))
    return G_SOURCE_CONTINUE;

  for (list = gimp_get_image_iter (gimp); list; list = g_list_next (list))
    {
      GimpImage *image = list->data;
      Copy      *copy  = g_object_get_qdata (G_OBJECT (image), copy_quark);

      if (copy                                       &&
          copy->changed                              &&
          gimp_image_get_display_count (image) > 0   &&
          gimp_image_is_dirty (image)                &&
          now - copy->changed_time >= QUIET_TIME     &&
          now - copy->saved_time   >= copy->interval)
        {
          /*  not tried again at once if there is no space  */
          copy->changed = ! write_copy (gimp, image, copy);

          copy->saved_time = g_get_monotonic_time ();

          /*  a very large image is copied less often  */
          copy->interval = MAX (SAVE_INTERVAL,
                                (copy->saved_time - now) * 100);

          /*  one at a time, to go on at once if the user comes back  */
          break;
        }
    }

  return G_SOURCE_CONTINUE;
}

static GimpImage *
open_copy (Gimp        *gimp,
           const gchar *path)
{
  gchar        *xcf   = g_strconcat (path, ".xcf", NULL);
  gchar        *ini   = g_strconcat (path, ".ini", NULL);
  GFile        *file  = g_file_new_for_path (xcf);
  GInputStream *input = G_INPUT_STREAM (g_file_read (file, NULL, NULL));
  GimpImage    *image = NULL;
  GError       *error = NULL;

  if (input)
    {
      image = xcf_load_stream (gimp, input, file, NULL, &error);
      g_object_unref (input);
    }

  if (image)
    {
      GKeyFile *key = g_key_file_new ();
      gchar    *uri = NULL;

      /*  the copy is not a file of the user, never save to it  */
      gimp_image_set_file (image, NULL);

      if (g_key_file_load_from_file (key, ini, G_KEY_FILE_NONE, NULL))
        uri = g_key_file_get_string (key, GROUP, "file", NULL);

      if (uri)
        {
          GFile *origin = g_file_new_for_uri (uri);

          if (g_key_file_get_boolean (key, GROUP, "project", NULL))
            gimp_image_set_file (image, origin);
          else
            gimp_image_set_imported_file (image, origin);

          g_object_unref (origin);
        }

      g_free (uri);
      g_key_file_unref (key);
    }
  else
    {
      g_printerr ("Can't open '%s': %s\n", xcf,
                  error ? error->message : "not found");
      g_clear_error (&error);
    }

  g_object_unref (file);
  g_free (xcf);
  g_free (ini);

  return image;
}


/*  public functions  */

void
gimp_autosave_init (Gimp *gimp)
{
  g_return_if_fail (GIMP_IS_GIMP (gimp));

  if (check_id)
    return;

  copy_quark = g_quark_from_static_string ("gimp-autosave-copy");

  dirty_handler = gimp_container_add_handler (gimp->images, "dirty",
                                              G_CALLBACK (image_dirty), NULL);
  saved_handler = gimp_container_add_handler (gimp->images, "saved",
                                              G_CALLBACK (image_saved), NULL);
  g_signal_connect (gimp->images, "remove",
                    G_CALLBACK (image_removed), NULL);

  check_id = g_timeout_add_seconds_full (G_PRIORITY_LOW, CHECK_INTERVAL,
                                         check_images, gimp, NULL);
}

void
gimp_autosave_exit (Gimp *gimp)
{
  g_return_if_fail (GIMP_IS_GIMP (gimp));

  if (! check_id)
    return;

  g_source_remove (check_id);
  check_id = 0;

  gimp_container_remove_handler (gimp->images, dirty_handler);
  gimp_container_remove_handler (gimp->images, saved_handler);
  g_signal_handlers_disconnect_by_func (gimp->images, image_removed, NULL);
}

void
gimp_autosave_recover (Gimp *gimp)
{
  gchar       *folder;
  GDir        *dir;
  GList       *paths = NULL;
  GList       *list;
  const gchar *name;

  g_return_if_fail (GIMP_IS_GIMP (gimp));

  /*  otherwise they may belong to the other one  */
  if (! gimp_session_files_is_alone ())
    return;

  folder = get_folder ();
  dir    = g_dir_open (folder, 0, NULL);

  if (dir)
    {
      while ((name = g_dir_read_name (dir)))
        {
          gchar *path = g_build_filename (folder, name, NULL);

          if (g_str_has_prefix (name, COPY_PREFIX) && g_str_has_suffix (name, ".xcf"))
            {
              path[strlen (path) - strlen (".xcf")] = '\0';
              paths = g_list_insert_sorted (paths, path, (GCompareFunc) strcmp);
              continue;
            }

          /*  it was not complete  */
          if (g_str_has_prefix (name, COPY_PREFIX) && g_str_has_suffix (name, ".part"))
            g_unlink (path);

          g_free (path);
        }

      g_dir_close (dir);
    }

  if (paths)
    {
      gboolean recover = gui_recover (g_list_length (paths));

      for (list = paths; list; list = g_list_next (list))
        {
          GimpImage *image = NULL;

          if (recover)
            {
              image = open_copy (gimp, list->data);

              /*  it stays there, a later version may be able to open it  */
              if (! image)
                continue;

              gimp_create_display (gimp, image, gimp_unit_pixel (), 1.0, NULL);
              gimp_image_dirty (image, GIMP_DIRTY_IMAGE);
              gimp_image_flush (image);

              /*  the old copy goes only when there is a new one  */
              if (! write_copy (gimp, image, get_copy (image)))
                {
                  g_object_unref (image);
                  continue;
                }

              g_object_unref (image);
            }

          delete_files (list->data);
        }
    }

  g_list_free_full (paths, g_free);
  g_free (folder);
}
