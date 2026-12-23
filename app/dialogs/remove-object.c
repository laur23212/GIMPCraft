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

/* remove-object.c — Removes what is selected from a photo, in the background.
 *
 * exports: remove_object_start()
 * used_by: app/actions/edit-commands.c
 * related: app/core/gimpphotofiller.cc — does the work
 *          app/dialogs/select-subject.c — works in the same way
 * rules:   the image may be changed or closed at any time while this runs
 *          never hold a reference to the display: "disconnect" would not come
 *          MODEL_URL has a revision, so that the file never changes. A new model
 *          needs another MODEL_FILE, MODEL_SIZE and MODEL_SHA256
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | remove people | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "core/gimp.h"
#include "core/gimpasync.h"
#include "core/gimpcancelable.h"
#include "core/gimpchannel.h"
#include "core/gimpadjustmentlayer.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-retouch.h"
#include "core/gimpimage.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimpphotofiller.h"
#include "core/gimpprogress.h"

#include "text/gimptextlayer.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpmessagebox.h"
#include "widgets/gimpmessagedialog.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"

#include "gimp-updater-utils.h"

#include "remove-object.h"

#include "gimp-intl.h"


/*  LaMa (Apache License 2.0), as converted by OpenCV  */
#define MODEL_URL    "https://huggingface.co/opencv/inpainting_lama/resolve/" \
                     "aee6d22f0a13e5e35af1c9a1c3afd62841fc6f3f/"              \
                     "inpainting_lama_2025jan.onnx"
#define MODEL_FILE   "inpainting-lama-2025jan.onnx"
#define MODEL_SIZE   G_GINT64_CONSTANT (92591623)
#define MODEL_SHA256 "7df918ac3921d3daf0aae1d219776cf0dc4e4935f035af81841b40adcf74fdf2"

#define PULSE_INTERVAL 150  /* ms */


typedef struct
{
  GimpDisplay    *display;    /*  no reference, NULL when it is closed  */
  GimpImage      *image;
  GimpDrawable   *drawable;
  gint            width;      /*  of the drawable when this was started  */
  gint            height;
  gint            offset_x;
  gint            offset_y;

  gchar          *model;
  GtkWidget      *question;
  GCancellable   *download;
  GimpAsync      *async;
  gint            percent;    /*  written by the thread which works  */

  GimpProgress   *progress;
  guint           pulse_id;
} Job;


static void   remove_object_find (Job *job);


/*  One at a time: the second would not see what the first did  */
static Job *running = NULL;


static gchar *
remove_object_get_model (void)
{
  /*  for all versions of GIMPCraft, it is large  */
  return g_build_filename (g_get_user_data_dir (), "GIMPCraft", "models",
                           MODEL_FILE, NULL);
}

static void
remove_object_message (Job                 *job,
                        GimpMessageSeverity  severity,
                        const gchar         *message)
{
  gimp_message_literal (job->display->gimp, G_OBJECT (job->display),
                        severity, message);
}

static void   remove_object_disconnect (GimpDisplay  *display,
                                         Job          *job);
static void   remove_object_cancel     (GimpProgress *progress,
                                         Job          *job);
static void   remove_object_question_response
                                        (GtkWidget    *dialog,
                                         gint          response,
                                         Job          *job);

static void
remove_object_end_progress (Job *job)
{
  g_clear_handle_id (&job->pulse_id, g_source_remove);

  if (job->progress)
    {
      g_signal_handlers_disconnect_by_func (job->progress,
                                            remove_object_cancel, job);
      gimp_progress_end (job->progress);
      job->progress = NULL;
    }
}

static void
remove_object_free (Job *job)
{
  remove_object_end_progress (job);

  if (job->display)
    g_signal_handlers_disconnect_by_func (job->display,
                                          remove_object_disconnect, job);

  if (job->question)
    {
      GtkWidget *question = job->question;

      g_signal_handlers_disconnect_by_func (question,
                                            remove_object_question_response,
                                            job);
      g_clear_weak_pointer (&job->question);
      gtk_widget_destroy (question);
    }

  g_clear_object (&job->download);
  g_clear_object (&job->async);
  g_clear_object (&job->drawable);
  g_clear_object (&job->image);
  g_free (job->model);

  if (running == job)
    running = NULL;

  g_free (job);
}

static void
remove_object_cancel (GimpProgress *progress,
                       Job          *job)
{
  if (job->download)
    g_cancellable_cancel (job->download);

  if (job->async)
    gimp_cancelable_cancel (GIMP_CANCELABLE (job->async));
}

/*  The window or the image is closed  */
static void
remove_object_disconnect (GimpDisplay *display,
                           Job         *job)
{
  remove_object_end_progress (job);

  g_signal_handlers_disconnect_by_func (display,
                                        remove_object_disconnect, job);
  job->display = NULL;

  if (job->async)
    {
      /*  calls remove_object_found(), which frees the job  */
      gimp_async_cancel_and_wait (job->async);
    }
  else if (job->download)
    {
      g_cancellable_cancel (job->download);
    }
  else
    {
      remove_object_free (job);
    }
}

static gboolean
remove_object_pulse (gpointer data)
{
  Job *job = data;

  if (job->async)
    {
      gimp_progress_pulse (job->progress);
    }
  else
    {
      gint percent = g_atomic_int_get (&job->percent);

      gimp_progress_set_value (job->progress, percent / 100.0);
      gimp_progress_set_text (job->progress,
                              _("Downloading what is needed to remove "
                                "people (%d%% of %d MB)"),
                              percent, (gint) (MODEL_SIZE / 1000000));
    }

  return G_SOURCE_CONTINUE;
}

static void
remove_object_start_progress (Job         *job,
                               const gchar *text)
{
  remove_object_end_progress (job);

  /*  %NULL if something else shows its progress there. What it returns may be
   *  gone before the display is.
   */
  if (gimp_progress_start (GIMP_PROGRESS (job->display), TRUE, "%s", text))
    {
      job->progress = GIMP_PROGRESS (job->display);
      g_signal_connect (job->progress, "cancel",
                        G_CALLBACK (remove_object_cancel), job);
      job->pulse_id = g_timeout_add (PULSE_INTERVAL, remove_object_pulse, job);
    }
}

static void
remove_object_found (GimpAsync *async,
                     gpointer   data)
{
  Job                 *job = data;
  const GimpPhotoFill *fill;
  gint                 offset_x, offset_y;

  remove_object_end_progress (job);

  /*  canceled, or the image is gone  */
  if (! job->display                   ||
      ! gimp_async_is_finished (async) ||
      gimp_async_is_canceled (async)   ||
      gimp_display_get_image (job->display) != job->image)
    {
      remove_object_free (job);
      return;
    }

  fill = gimp_async_get_result (async);

  gimp_item_get_offset (GIMP_ITEM (job->drawable), &offset_x, &offset_y);

  if (! gimp_item_is_attached (GIMP_ITEM (job->drawable))               ||
      gimp_item_get_width  (GIMP_ITEM (job->drawable)) != job->width    ||
      gimp_item_get_height (GIMP_ITEM (job->drawable)) != job->height   ||
      offset_x != job->offset_x || offset_y != job->offset_y)
    {
      remove_object_message (job, GIMP_MESSAGE_WARNING,
                             _("The photo was changed in the meantime. Please "
                               "try again."));
    }
  else
    {
      switch (fill->status)
        {
        case GIMP_PHOTO_FILL_DONE:
          gimp_image_undo_group_start (job->image, GIMP_UNDO_GROUP_PAINT,
                                       C_("undo-type", "Remove from Photo"));
          gimp_drawable_paint_over (job->drawable, fill->pixels, NULL);
          gimp_channel_clear (gimp_image_get_mask (job->image), NULL, TRUE);
          gimp_image_undo_group_end (job->image);

          gimp_image_flush (job->image);
          break;

        case GIMP_PHOTO_FILL_NOTHING:
          remove_object_message (job, GIMP_MESSAGE_WARNING,
                                 _("Select the person or thing to remove "
                                   "first. Something of the photo has to stay "
                                   "around it."));
          break;

        case GIMP_PHOTO_FILL_NO_MEMORY:
          remove_object_message (job, GIMP_MESSAGE_WARNING,
                                 _("There is not enough free memory for this. "
                                   "Close other programs and try again."));
          break;

        case GIMP_PHOTO_FILL_FAILED:
          {
            gchar *text = g_strdup_printf (_("It could not be removed: %s"),
                                           fill->message);

            remove_object_message (job, GIMP_MESSAGE_ERROR, text);
            g_free (text);
          }
          break;
        }
    }

  remove_object_free (job);
}

static void
remove_object_find (Job *job)
{
  /*  the download took a while  */
  if (! gimp_item_is_attached (GIMP_ITEM (job->drawable)))
    {
      remove_object_free (job);
      return;
    }

  job->width  = gimp_item_get_width  (GIMP_ITEM (job->drawable));
  job->height = gimp_item_get_height (GIMP_ITEM (job->drawable));
  gimp_item_get_offset (GIMP_ITEM (job->drawable),
                        &job->offset_x, &job->offset_y);

  job->async = gimp_photo_filler_fill_async (
    gimp_drawable_get_buffer (job->drawable),
    gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_mask (job->image))),
    job->offset_x, job->offset_y,
    job->model);

  remove_object_start_progress (job, _("Removing it from the photo"));

  gimp_async_add_callback (job->async, remove_object_found, job);
}


/*  download  */

static gboolean
remove_object_download_progress (gint64         start,
                                  const guint8  *data,
                                  gsize          length,
                                  gpointer       user_data,
                                  GError       **error)
{
  Job *job = user_data;

  g_atomic_int_set (&job->percent,
                    (gint) CLAMP ((start + (gint64) length) * 100 / MODEL_SIZE,
                                  0, 100));

  return TRUE;
}

static void
remove_object_download_thread (GTask        *task,
                                gpointer      source,
                                gpointer      task_data,
                                GCancellable *cancellable)
{
  Job    *job   = task_data;
  GError *error = NULL;

  if (gimp_updater_fetch_file (MODEL_URL, job->model, MODEL_SHA256, MODEL_SIZE,
                               remove_object_download_progress, job,
                               cancellable, &error))
    g_task_return_boolean (task, TRUE);
  else
    g_task_return_error (task, error);
}

static void
remove_object_download_done (GObject      *source,
                              GAsyncResult *result,
                              gpointer      data)
{
  Job    *job   = data;
  GError *error = NULL;

  g_clear_object (&job->download);

  if (g_task_propagate_boolean (G_TASK (result), &error) && job->display)
    {
      remove_object_find (job);
      return;
    }

  remove_object_end_progress (job);

  if (job->display && ! g_error_matches (error,
                                         G_IO_ERROR, G_IO_ERROR_CANCELLED))
    {
      gchar *text;

      text = g_strdup_printf (_("What is needed to remove people could not be "
                                "downloaded: %s"), error->message);
      remove_object_message (job, GIMP_MESSAGE_ERROR, text);
      g_free (text);
    }

  g_clear_error (&error);
  remove_object_free (job);
}

static void
remove_object_download (Job *job)
{
  GTask *task;
  gchar *folder = g_path_get_dirname (job->model);

  g_mkdir_with_parents (folder, 0700);
  g_free (folder);

  job->download = g_cancellable_new ();

  remove_object_start_progress (job, _("Downloading what is needed to "
                                       "remove people"));

  task = g_task_new (NULL, job->download, remove_object_download_done, job);
  g_task_set_task_data (task, job, NULL);
  g_task_run_in_thread (task, remove_object_download_thread);
  g_object_unref (task);
}

static void
remove_object_question_response (GtkWidget *dialog,
                                  gint       response,
                                  Job       *job)
{
  g_signal_handlers_disconnect_by_func (dialog,
                                        remove_object_question_response, job);
  g_clear_weak_pointer (&job->question);
  gtk_widget_destroy (dialog);

  if (response == GTK_RESPONSE_OK)
    remove_object_download (job);
  else
    remove_object_free (job);
}

static void
remove_object_ask (Job *job)
{
  GtkWidget *dialog;

  dialog = gimp_message_dialog_new (_("Remove from Photo"), GIMP_ICON_DIALOG_QUESTION,
                                    GTK_WIDGET (gimp_display_get_shell (job->display)),
                                    GTK_DIALOG_DESTROY_WITH_PARENT,
                                    gimp_standard_help_func,
                                    GIMP_HELP_EDIT_REMOVE_OBJECT,

                                    _("_Cancel"),   GTK_RESPONSE_CANCEL,
                                    _("_Download"), GTK_RESPONSE_OK,

                                    NULL);

  gimp_dialog_set_alternative_button_order (GTK_DIALOG (dialog),
                                            GTK_RESPONSE_OK,
                                            GTK_RESPONSE_CANCEL,
                                            -1);
  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);

  gimp_message_box_set_primary_text (GIMP_MESSAGE_DIALOG (dialog)->box,
                                     _("Download what is needed to remove people?"));
  gimp_message_box_set_text (GIMP_MESSAGE_DIALOG (dialog)->box,
                             _("It is a download of %d MB from "
                               "huggingface.co, needed only once. Your images "
                               "stay on this computer."),
                             (gint) (MODEL_SIZE / 1000000));

  /*  it is destroyed together with the window of the image  */
  g_set_weak_pointer (&job->question, dialog);

  g_signal_connect (dialog, "response",
                    G_CALLBACK (remove_object_question_response), job);

  gtk_window_present (GTK_WINDOW (dialog));
}


/*  public functions  */

/**
 * remove_object_start:
 * @display: the display of the image
 *
 * Fills the selection of the image with what could have been behind it. Returns
 * immediately, the photo changes when it is done. Asks before it downloads the
 * model.
 **/
void
remove_object_start (GimpDisplay *display)
{
  GimpImage    *image;
  GimpDrawable *drawable = NULL;
  GList        *drawables;
  Job          *job;
  GStatBuf      info;

  g_return_if_fail (GIMP_IS_DISPLAY (display));

  image = gimp_display_get_image (display);

  if (! gimp_photo_filler_is_supported ())
    {
      gimp_message_literal (display->gimp, G_OBJECT (display),
                            GIMP_MESSAGE_WARNING,
                            _("This does not run on this computer: ONNX "
                              "Runtime is missing, or the processor is too "
                              "old for it. Use the Remove tool instead."));
      return;
    }

  /*  one that has no pixels of its own can't be the photo  */
  drawables = gimp_image_get_selected_drawables (image);

  if (g_list_length (drawables) == 1               &&
      GIMP_IS_LAYER (drawables->data)              &&
      ! GIMP_IS_ADJUSTMENT_LAYER (drawables->data) &&
      ! gimp_item_is_text_layer (drawables->data)  &&
      ! gimp_viewable_get_children (drawables->data))
    drawable = drawables->data;

  g_list_free (drawables);

  if (! drawable)
    drawable = GIMP_DRAWABLE (gimp_image_get_photo (image));

  if (! drawable                                         ||
      gimp_viewable_get_children (GIMP_VIEWABLE (drawable)) ||
      gimp_channel_is_empty (gimp_image_get_mask (image)))
    {
      gimp_message_literal (display->gimp, G_OBJECT (display),
                            GIMP_MESSAGE_WARNING,
                            _("Select the person or thing to remove first."));
      return;
    }

  if (gimp_item_is_content_locked (GIMP_ITEM (drawable), NULL))
    {
      gimp_message_literal (display->gimp, G_OBJECT (display),
                            GIMP_MESSAGE_WARNING,
                            _("The layer of the photo is locked."));
      return;
    }

  /*  the question went away with its window  */
  if (running && ! running->question && ! running->download && ! running->async)
    remove_object_free (running);

  if (running)
    {
      if (running->question)
        gtk_window_present (GTK_WINDOW (running->question));
      else
        gimp_message_literal (display->gimp, G_OBJECT (display),
                              GIMP_MESSAGE_WARNING,
                              _("Something is being removed already. Please "
                                "wait until it is done, or cancel it."));
      return;
    }

  job = running = g_new0 (Job, 1);

  job->display  = display;
  job->image    = g_object_ref (image);
  job->drawable = g_object_ref (drawable);
  job->model    = remove_object_get_model ();

  g_signal_connect (display, "disconnect",
                    G_CALLBACK (remove_object_disconnect), job);

  /*  its checksum was compared when it got this name  */
  if (g_stat (job->model, &info) == 0 && info.st_size == MODEL_SIZE)
    remove_object_find (job);
  else
    remove_object_ask (job);
}
