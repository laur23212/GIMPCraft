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

/* select-subject.c — Selects the subject of an image in the background.
 *
 * exports: select_subject_start(), select_subject_get_download(),
 *          select_subject_download_now(), select_subject_remove_download(),
 *          select_subject_is_busy()
 * used_by: app/actions/select-commands.c, app/tools/gimppaintselecttool.c,
 *          app/dialogs/optional-features.c
 * related: app/core/gimpsubjectfinder.cc — does the work
 *          app/gimp-updater-utils.c — downloads the model
 * rules:   the image may be changed or closed at any time while this runs
 *          never hold a reference to the display: "disconnect" would not come
 *          MODEL_URL has a revision, so that the file never changes. A new model
 *          needs another GIMP_SUBJECT_MODEL_FILE, _SIZE and MODEL_SHA256
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "gegl/gimp-gegl-loops.h"

#include "core/gimp.h"
#include "core/gimpasync.h"
#include "core/gimpcancelable.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayermask.h"
#include "core/gimpmatte.h"
#include "core/gimpprogress.h"
#include "core/gimpsubjectfinder.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpmessagebox.h"
#include "widgets/gimpmessagedialog.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"

#include "gimp-updater-utils.h"

#include "optional-features.h"
#include "select-subject.h"

#include "gimp-intl.h"


/*  BEN2 Base by Prama LLC, MIT License  */
#define MODEL_URL    "https://huggingface.co/PramaLLC/BEN2/resolve/" \
                     "e48a20765fb421d19dcdb0bf3cc61e802ca5ec8f/"     \
                     "BEN2_Base.onnx"
#define MODEL_SIZE   GIMP_SUBJECT_MODEL_SIZE
#define MODEL_SHA256 "22cea62108ff53b7ccc20f7a008bf30494228d84b1687f29ecbe76936a998101"

#define PULSE_INTERVAL 150  /* ms */


typedef struct
{
  GimpDisplay    *display;    /*  no reference, NULL when it is closed  */
  GimpImage      *image;
  gint            width;      /*  of the image when this was started  */
  gint            height;

  GeglBuffer     *colors;
  gint            x;
  gint            y;
  GeglBuffer     *guide;
  GimpChannelOps  operation;
  gboolean        fine;

  gchar          *model;
  GtkWidget      *question;
  GCancellable   *download;
  GimpAsync      *async;
  gint            percent;    /*  written by the thread which works  */
  gboolean        may_ask;    /*  for the download, if it is needed  */
  gint           *megabytes;  /*  the same for somebody else, or NULL  */

  GimpProgress   *progress;
  const gchar    *text;
  guint           pulse_id;
} Job;


static void   select_subject_find (Job *job);
static void   select_subject_ask  (Job *job);


/*  The first look at an image is selected at once. To look at the edges from close
 *  by takes several times as long, so nobody has to wait for it: what was made with
 *  the first result gets the finer one, if it is still the same then.
 */
typedef struct
{
  GimpImage  *image;     /*  no reference, this ends when it is closed  */
  GeglBuffer *selected;  /*  the selection after the first look         */
  gint        x;
  gint        y;
  GeglBuffer *colors;    /*  what it needs until it starts              */
  gchar      *model;
  gboolean    fine;
  guint       start_id;
  GimpAsync  *async;     /*  NULL before                                */
} Finer;

#define FINER_DELAY 1200  /*  ms, and then as soon as nothing has to be drawn  */


/*  One at a time: each needs several GB of memory  */
static Job   *running = NULL;
static Finer *finer   = NULL;


static gchar *
select_subject_get_model (void)
{
  return gimp_subject_finder_get_place ();
}

static void
select_subject_message (Job                 *job,
                        GimpMessageSeverity  severity,
                        const gchar         *message)
{
  gimp_message_literal (job->display->gimp, G_OBJECT (job->display),
                        severity, message);
}

static void   select_subject_disconnect (GimpDisplay  *display,
                                         Job          *job);
static void   select_subject_cancel     (GimpProgress *progress,
                                         Job          *job);
static void   select_subject_question_response
                                        (GtkWidget    *dialog,
                                         gint          response,
                                         Job          *job);

static void
select_subject_end_progress (Job *job)
{
  g_clear_handle_id (&job->pulse_id, g_source_remove);

  if (job->progress)
    {
      g_signal_handlers_disconnect_by_func (job->progress,
                                            select_subject_cancel, job);
      gimp_progress_end (job->progress);
      job->progress = NULL;
    }
}

static void
select_subject_free (Job *job)
{
  select_subject_end_progress (job);

  if (job->display)
    g_signal_handlers_disconnect_by_func (job->display,
                                          select_subject_disconnect, job);

  if (job->question)
    {
      GtkWidget *question = job->question;

      g_signal_handlers_disconnect_by_func (question,
                                            select_subject_question_response,
                                            job);
      g_clear_weak_pointer (&job->question);
      gtk_widget_destroy (question);
    }

  g_clear_object (&job->download);
  g_clear_object (&job->async);
  g_clear_object (&job->colors);
  g_clear_object (&job->guide);
  g_clear_object (&job->image);
  g_free (job->model);

  if (running == job)
    running = NULL;

  g_free (job);
}

static void
select_subject_cancel (GimpProgress *progress,
                       Job          *job)
{
  if (job->download)
    g_cancellable_cancel (job->download);

  if (job->async)
    gimp_cancelable_cancel (GIMP_CANCELABLE (job->async));
}

/*  The window or the image is closed  */
static void
select_subject_disconnect (GimpDisplay *display,
                           Job         *job)
{
  select_subject_end_progress (job);

  g_signal_handlers_disconnect_by_func (display,
                                        select_subject_disconnect, job);
  job->display = NULL;

  if (job->async)
    {
      /*  calls select_subject_found(), which frees the job  */
      gimp_async_cancel_and_wait (job->async);
    }
  else if (job->download)
    {
      g_cancellable_cancel (job->download);
    }
  else
    {
      select_subject_free (job);
    }
}

/*  %FALSE if something else shows its progress there. What it returns may be gone
 *  before the display is.
 */
static gboolean
select_subject_show_progress (Job *job)
{
  if (! gimp_progress_start (GIMP_PROGRESS (job->display), TRUE, "%s", job->text))
    return FALSE;

  job->progress = GIMP_PROGRESS (job->display);
  g_signal_connect (job->progress, "cancel",
                    G_CALLBACK (select_subject_cancel), job);

  return TRUE;
}

static gboolean
select_subject_pulse (gpointer data)
{
  Job *job = data;

  /*  something else had its progress there, like a picture that was opened  */
  if (! job->progress && ! select_subject_show_progress (job))
    return G_SOURCE_CONTINUE;

  if (job->async)
    {
      gint percent = g_atomic_int_get (&job->percent);

      if (percent > 0)
        {
          gimp_progress_set_value (job->progress, percent / 100.0);
          gimp_progress_set_text (job->progress,
                                  _("Looking at the fine details (%d%%)"),
                                  percent);
        }
      else
        {
          gimp_progress_pulse (job->progress);
        }
    }
  else
    {
      gint percent = g_atomic_int_get (&job->percent);

      gimp_progress_set_value (job->progress, percent / 100.0);
      gimp_progress_set_text (job->progress,
                              _("Downloading the model for Select Subject "
                                "(%d%% of %d MB)"),
                              percent, (gint) (MODEL_SIZE / 1000000));
    }

  return G_SOURCE_CONTINUE;
}

static void
select_subject_start_progress (Job         *job,
                               const gchar *text)
{
  select_subject_end_progress (job);

  job->text = text;
  select_subject_show_progress (job);
  job->pulse_id = g_timeout_add (PULSE_INTERVAL, select_subject_pulse, job);
}

/*  Combines soft masks: what is selected twice must not become harder. Returns
 *  the whole selection.
 */
static GeglBuffer *
select_subject_combine (Job        *job,
                        GeglBuffer *selected,
                        GeglBuffer *mask)
{
  const Babl          *format = babl_format ("Y float");
  GeglBuffer          *result;
  GeglBufferIterator  *iter;
  GeglRectangle        extent = *gegl_buffer_get_extent (mask);
  GeglRectangle        area   = extent;

  /*  only the layer was looked at, what is outside of it is not the subject  */
  if (job->operation == GIMP_CHANNEL_OP_REPLACE ||
      job->operation == GIMP_CHANNEL_OP_INTERSECT)
    result = gegl_buffer_new (gegl_buffer_get_extent (selected), format);
  else
    result = gegl_buffer_dup (selected);

  area.x += job->x;
  area.y += job->y;

  if (! gegl_rectangle_intersect (&area, &area,
                                  gegl_buffer_get_extent (result)))
    return result;

  extent.x      = area.x - job->x;
  extent.y      = area.y - job->y;
  extent.width  = area.width;
  extent.height = area.height;

  iter = gegl_buffer_iterator_new (result, &area, 0, format,
                                   GEGL_ACCESS_WRITE, GEGL_ABYSS_NONE, 3);
  gegl_buffer_iterator_add (iter, mask, &extent, 0, format,
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);
  gegl_buffer_iterator_add (iter, selected, &area, 0, format,
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat       *out = iter->items[0].data;
      const gfloat *new = iter->items[1].data;
      const gfloat *old = iter->items[2].data;

      for (gint i = 0; i < iter->length; i++)
        switch (job->operation)
          {
          case GIMP_CHANNEL_OP_ADD:
            out[i] = MAX (old[i], new[i]);
            break;
          case GIMP_CHANNEL_OP_SUBTRACT:
            out[i] = MIN (old[i], 1.0f - new[i]);
            break;
          case GIMP_CHANNEL_OP_REPLACE:
            out[i] = new[i];
            break;
          case GIMP_CHANNEL_OP_INTERSECT:
            out[i] = MIN (old[i], new[i]);
            break;
          }
    }

  return result;
}

static void
select_subject_apply (Job        *job,
                      GeglBuffer *mask)
{
  GimpChannel *selection = gimp_image_get_mask (job->image);
  GeglBuffer  *result;

  result = select_subject_combine (job,
                                   gimp_drawable_get_buffer (GIMP_DRAWABLE (selection)),
                                   mask);

  gimp_channel_select_buffer (selection, C_("undo-type", "Select Subject"),
                              result, 0, 0, GIMP_CHANNEL_OP_REPLACE,
                              FALSE, 0.0, 0.0);
  g_object_unref (result);

  gimp_matte_remember (selection, TRUE, NULL, 0, 0);

  gimp_image_flush (job->image);
}

static void   select_subject_finer_image_gone (gpointer  data,
                                               GObject  *image);

static void
select_subject_finer_free (void)
{
  Finer *old = g_steal_pointer (&finer);

  if (! old)
    return;

  if (old->image)
    g_object_weak_unref (G_OBJECT (old->image),
                         select_subject_finer_image_gone, NULL);

  g_clear_handle_id (&old->start_id, g_source_remove);
  g_clear_object (&old->selected);
  g_clear_object (&old->colors);
  g_free (old->model);
  g_clear_object (&old->async);
  g_free (old);
}

/*  Something else is wanted now, or nobody can see it anymore  */
static void
select_subject_finer_stop (void)
{
  if (finer)
    {
      GimpAsync *async = finer->async ? g_object_ref (finer->async) : NULL;

      select_subject_finer_free ();

      if (async)
        {
          gimp_async_cancel_and_wait (async);
          g_object_unref (async);
        }
    }
}

static void
select_subject_finer_image_gone (gpointer  data,
                                 GObject  *image)
{
  finer->image = NULL;
  select_subject_finer_stop ();
}

/*  whether @mask, which is at @x, @y in the image, is what was selected first  */
static gboolean
select_subject_is_first (GeglBuffer *mask,
                         gint        x,
                         gint        y)
{
  const Babl         *format = babl_format ("Y float");
  GeglBufferIterator *iter;
  GeglRectangle       area   = *gegl_buffer_get_extent (mask);
  gdouble             wrong  = 0.0;
  gdouble             all    = 0.0;

  area.x += x;
  area.y += y;

  iter = gegl_buffer_iterator_new (mask, NULL, 0, format,
                                   GEGL_ACCESS_READ, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter, finer->selected, &area, 0, format,
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      const gfloat *a = iter->items[0].data;
      const gfloat *b = iter->items[1].data;

      for (gint i = 0; i < iter->length; i++)
        {
          wrong += fabsf (a[i] - b[i]) > 0.02f;
          all   += a[i];
        }
    }

  /*  one stroke with a brush is more than this  */
  return all > 0.0 && wrong <= all / 10000.0;
}

static void
select_subject_finer_found (GimpAsync *async,
                            gpointer   data)
{
  const GimpSubjectResult *result;
  GimpImage               *image;
  GimpChannel             *selection;
  GList                   *list;

  if (! finer || finer->async != async)
    return;

  if (! gimp_async_is_finished (async) || gimp_async_is_canceled (async))
    {
      select_subject_finer_free ();
      return;
    }

  image     = finer->image;
  result    = gimp_async_get_result (async);
  selection = gimp_image_get_mask (image);

  /*  The first answer was of somebody who was sure. If this is something else, it
   *  is not what the user has seen and gone on with
   */
  if (result->status == GIMP_SUBJECT_FOUND &&
      gimp_subject_finder_is_same (result->mask, finer->selected,
                                   finer->x, finer->y))
    {
      /*  to undo it brings back what was before the first look  */
      gimp_image_undo_freeze (image);

      if (select_subject_is_first (gimp_drawable_get_buffer (GIMP_DRAWABLE (selection)),
                                   0, 0))
        {
          gimp_channel_select_buffer (selection, "", result->mask,
                                      finer->x, finer->y,
                                      GIMP_CHANNEL_OP_REPLACE,
                                      FALSE, 0.0, 0.0);
          gimp_matte_remember (selection, TRUE, NULL, 0, 0);
        }

      for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
        {
          GimpLayerMask *mask = gimp_layer_get_mask (list->data);
          GeglBuffer    *buffer;
          GeglRectangle  area;
          gint           x, y;

          if (! mask)
            continue;

          buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (mask));
          gimp_item_get_offset (list->data, &x, &y);

          if (! select_subject_is_first (buffer, x, y))
            continue;

          area    = *gegl_buffer_get_extent (buffer);
          area.x += x - finer->x;
          area.y += y - finer->y;

          gimp_gegl_buffer_copy (result->mask, &area, GEGL_ABYSS_NONE,
                                 buffer, NULL);
          gimp_drawable_update (GIMP_DRAWABLE (mask), 0, 0, -1, -1);
        }

      gimp_image_undo_thaw (image);
      gimp_image_flush (image);
    }

  select_subject_finer_free ();
}

static gboolean
select_subject_finer_run (gpointer data)
{
  finer->start_id = 0;
  finer->async    = gimp_subject_finder_find_async (finer->colors, NULL,
                                                    finer->model, finer->fine,
                                                    NULL);
  gimp_async_add_callback (finer->async, select_subject_finer_found, NULL);

  return G_SOURCE_REMOVE;
}

/*  After the first result was selected. First that has to be seen  */
static void
select_subject_finer_start (Job *job)
{
  GeglBuffer *selected;

  select_subject_finer_stop ();

  selected = gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_mask (job->image)));

  finer = g_new0 (Finer, 1);

  finer->image    = job->image;
  finer->selected = gegl_buffer_dup (selected);
  finer->x        = job->x;
  finer->y        = job->y;

  g_object_weak_ref (G_OBJECT (job->image),
                     select_subject_finer_image_gone, NULL);

  finer->colors   = g_object_ref (job->colors);
  finer->model    = g_strdup (job->model);
  finer->fine     = job->fine;
  finer->start_id = g_timeout_add_full (G_PRIORITY_LOW, FINER_DELAY,
                                        select_subject_finer_run, NULL, NULL);
}

static void
select_subject_found (GimpAsync *async,
                      gpointer   data)
{
  Job                     *job = data;
  const GimpSubjectResult *result;

  select_subject_end_progress (job);

  /*  canceled, or the image is gone  */
  if (! job->display                   ||
      ! gimp_async_is_finished (async) ||
      gimp_async_is_canceled (async)   ||
      gimp_display_get_image (job->display) != job->image)
    {
      select_subject_free (job);
      return;
    }

  result = gimp_async_get_result (async);

  /*  not a clear subject, the large model is needed  */
  if (job->may_ask && result->status == GIMP_SUBJECT_FAILED)
    {
      job->may_ask = FALSE;
      g_clear_object (&job->async);
      select_subject_ask (job);
      return;
    }

  if (gimp_image_get_width  (job->image) != job->width ||
      gimp_image_get_height (job->image) != job->height)
    {
      select_subject_message (job, GIMP_MESSAGE_WARNING,
                              _("The size of the image was changed while its "
                                "subject was searched. Please try again."));
    }
  else
    {
      switch (result->status)
        {
        case GIMP_SUBJECT_FOUND:
          select_subject_apply (job, result->mask);

          if (result->better && job->operation == GIMP_CHANNEL_OP_REPLACE)
            select_subject_finer_start (job);
          break;

        case GIMP_SUBJECT_NOTHING:
          /*  the quick result is what the user pointed at  */
          if (job->guide)
            select_subject_apply (job, job->guide);
          else
            select_subject_message (job, GIMP_MESSAGE_WARNING,
                                    _("No clear subject was found. Click on "
                                      "what you want with the Object Selection "
                                      "tool instead."));
          break;

        case GIMP_SUBJECT_NO_MEMORY:
          select_subject_message (job, GIMP_MESSAGE_WARNING,
                                  _("There is not enough free memory for "
                                    "Select Subject. Close other programs and "
                                    "try again, or use the Object Selection "
                                    "tool without \"Best quality\"."));
          break;

        case GIMP_SUBJECT_FAILED:
          {
            gchar *text;

            text = g_strdup_printf (_("Select Subject failed: %s"),
                                    result->message);
            select_subject_message (job, GIMP_MESSAGE_ERROR, text);
            g_free (text);
          }
          break;
        }
    }

  select_subject_free (job);
}

static void
select_subject_find (Job *job)
{
  g_atomic_int_set (&job->percent, 0);

  if (job->guide || job->operation != GIMP_CHANNEL_OP_REPLACE)
    job->async = gimp_subject_finder_find_async (job->colors, job->guide,
                                                 job->model,
                                                 job->fine,
                                                 &job->percent);
  else
    job->async = gimp_subject_finder_find_first_async (job->colors, job->model,
                                                       job->fine);

  select_subject_start_progress (job, _("Selecting the subject"));

  gimp_async_add_callback (job->async, select_subject_found, job);
}


/*  download  */

static gboolean
select_subject_download_progress (gint64         start,
                                  const guint8  *data,
                                  gsize          length,
                                  gpointer       user_data,
                                  GError       **error)
{
  Job *job = user_data;

  g_atomic_int_set (&job->percent,
                    (gint) CLAMP ((start + (gint64) length) * 100 / MODEL_SIZE,
                                  0, 100));

  if (job->megabytes)
    g_atomic_int_set (job->megabytes, (gint) ((start + (gint64) length) / 1000000));

  return TRUE;
}

static void
select_subject_download_thread (GTask        *task,
                                gpointer      source,
                                gpointer      task_data,
                                GCancellable *cancellable)
{
  Job    *job   = task_data;
  GError *error = NULL;

  if (gimp_updater_fetch_file (MODEL_URL, job->model, MODEL_SHA256, MODEL_SIZE,
                               select_subject_download_progress, job,
                               cancellable, &error))
    g_task_return_boolean (task, TRUE);
  else
    g_task_return_error (task, error);
}

static void
select_subject_download_done (GObject      *source,
                              GAsyncResult *result,
                              gpointer      data)
{
  Job    *job   = data;
  GError *error = NULL;

  g_clear_object (&job->download);

  if (g_task_propagate_boolean (G_TASK (result), &error) && job->display)
    {
      select_subject_find (job);
      return;
    }

  select_subject_end_progress (job);

  if (job->display && ! g_error_matches (error,
                                         G_IO_ERROR, G_IO_ERROR_CANCELLED))
    {
      gchar *text;

      text = g_strdup_printf (_("The model for Select Subject could not be "
                                "downloaded: %s"), error->message);
      select_subject_message (job, GIMP_MESSAGE_ERROR, text);
      g_free (text);
    }

  g_clear_error (&error);
  select_subject_free (job);
}

static void
select_subject_download (Job *job)
{
  GTask *task;
  gchar *folder = g_path_get_dirname (job->model);

  g_mkdir_with_parents (folder, 0700);
  g_free (folder);

  job->download = g_cancellable_new ();

  select_subject_start_progress (job, _("Downloading the model for "
                                        "Select Subject"));

  task = g_task_new (NULL, job->download, select_subject_download_done, job);
  g_task_set_task_data (task, job, NULL);
  g_task_run_in_thread (task, select_subject_download_thread);
  g_object_unref (task);
}

static void
select_subject_question_response (GtkWidget *dialog,
                                  gint       response,
                                  Job       *job)
{
  g_signal_handlers_disconnect_by_func (dialog,
                                        select_subject_question_response, job);
  g_clear_weak_pointer (&job->question);
  gtk_widget_destroy (dialog);

  if (response == GTK_RESPONSE_OK)
    select_subject_download (job);
  else
    select_subject_free (job);
}

static void
select_subject_ask (Job *job)
{
  GtkWidget *dialog;

  dialog = gimp_message_dialog_new (_("Select Subject"), GIMP_ICON_DIALOG_QUESTION,
                                    GTK_WIDGET (gimp_display_get_shell (job->display)),
                                    GTK_DIALOG_DESTROY_WITH_PARENT,
                                    gimp_standard_help_func,
                                    GIMP_HELP_SELECTION_SUBJECT,

                                    _("_Cancel"),   GTK_RESPONSE_CANCEL,
                                    _("_Download"), GTK_RESPONSE_OK,

                                    NULL);

  gimp_dialog_set_alternative_button_order (GTK_DIALOG (dialog),
                                            GTK_RESPONSE_OK,
                                            GTK_RESPONSE_CANCEL,
                                            -1);
  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);

  gimp_message_box_set_primary_text (GIMP_MESSAGE_DIALOG (dialog)->box,
                                     _("Download the model for Select Subject?"));
  gimp_message_box_set_text (GIMP_MESSAGE_DIALOG (dialog)->box,
                             _("It is a download of %d MB from "
                               "huggingface.co, needed only once. Your images "
                               "stay on this computer."),
                             (gint) (MODEL_SIZE / 1000000));

  /*  it is destroyed together with the window of the image  */
  g_set_weak_pointer (&job->question, dialog);

  g_signal_connect (dialog, "response",
                    G_CALLBACK (select_subject_question_response), job);

  gtk_window_present (GTK_WINDOW (dialog));
}


/*  public functions  */

/**
 * select_subject_start:
 * @display:   the display of the image
 * @colors:    what to look at
 * @colors_x:  where @colors is in the image
 * @colors_y:  where @colors is in the image
 * @guide:     (nullable): a rough mask of the object to select, with the extent
 *             of @colors. %NULL selects the main subject
 * @operation: what to do with the current selection
 * @fine:      whether to take more time for thin things in large images
 *
 * Selects the subject. Returns immediately, the selection changes when it is
 * done. Asks before it downloads the model.
 **/
void
select_subject_start (GimpDisplay    *display,
                      GeglBuffer     *colors,
                      gint            colors_x,
                      gint            colors_y,
                      GeglBuffer     *guide,
                      GimpChannelOps  operation,
                      gboolean        fine)
{
  Job      *job;
  GStatBuf  info;

  g_return_if_fail (GIMP_IS_DISPLAY (display));
  g_return_if_fail (GEGL_IS_BUFFER (colors));
  g_return_if_fail (guide == NULL || GEGL_IS_BUFFER (guide));

  if (! gimp_subject_finder_is_supported ())
    {
      gimp_message_literal (display->gimp, G_OBJECT (display),
                            GIMP_MESSAGE_WARNING,
                            _("Select Subject does not run on this computer: "
                              "ONNX Runtime is missing, or the processor is "
                              "too old for it."));
      return;
    }

  /*  the question went away with its window  */
  if (running && ! running->question && ! running->download && ! running->async)
    select_subject_free (running);

  if (running)
    {
      if (running->question)
        gtk_window_present (GTK_WINDOW (running->question));
      else
        gimp_message_literal (display->gimp, G_OBJECT (display),
                              GIMP_MESSAGE_WARNING,
                              _("A subject is being selected already. Please "
                                "wait until it is done, or cancel it."));
      return;
    }

  select_subject_finer_stop ();

  job = running = g_new0 (Job, 1);

  job->display   = display;
  job->image     = g_object_ref (gimp_display_get_image (display));
  job->width     = gimp_image_get_width  (job->image);
  job->height    = gimp_image_get_height (job->image);
  job->colors    = gegl_buffer_dup (colors);
  job->x         = colors_x;
  job->y         = colors_y;
  job->guide     = guide ? g_object_ref (guide) : NULL;
  job->operation = operation;
  job->fine      = fine;
  job->model     = select_subject_get_model ();

  g_signal_connect (display, "disconnect",
                    G_CALLBACK (select_subject_disconnect), job);

  /*  its checksum was compared when it got this name  */
  if (g_stat (job->model, &info) == 0 && info.st_size == MODEL_SIZE)
    {
      select_subject_find (job);
    }
  else if (optional_features_is_working (OPTIONAL_FEATURE_SELECT_SUBJECT))
    {
      gimp_message_literal (display->gimp, G_OBJECT (display),
                            GIMP_MESSAGE_WARNING,
                            _("The model for this is being downloaded, see "
                              "Edit > Optional Features. Please try again "
                              "when it is ready."));
      select_subject_free (job);
    }
  else if (! guide && operation == GIMP_CHANNEL_OP_REPLACE)
    {
      /*  most subjects are found without it  */
      job->may_ask = TRUE;
      select_subject_find (job);
    }
  else
    {
      select_subject_ask (job);
    }
}

/*  For the list of optional features. @needed is what still has to be
 *  downloaded, @installed what is there, both in bytes
 */
void
select_subject_get_download (gint64 *needed,
                             gint64 *installed)
{
  gchar    *model = select_subject_get_model ();
  gchar    *part  = g_strconcat (model, ".part", NULL);
  GStatBuf  info;

  *needed    = MODEL_SIZE;
  *installed = 0;

  if (g_stat (model, &info) == 0)
    {
      *installed += info.st_size;

      if (info.st_size == MODEL_SIZE)
        *needed = 0;
    }

  if (g_stat (part, &info) == 0)
    *installed += info.st_size;

  g_free (part);
  g_free (model);
}

/*  Only returns when it is done: call it in a thread. @megabytes is set while it
 *  works
 */
gboolean
select_subject_download_now (gint          *megabytes,
                             GCancellable  *cancellable,
                             GError       **error)
{
  Job       job    = { 0, };
  gchar    *folder;
  gboolean  success;

  job.model     = select_subject_get_model ();
  job.megabytes = megabytes;

  folder = g_path_get_dirname (job.model);
  g_mkdir_with_parents (folder, 0700);
  g_free (folder);

  success = gimp_updater_fetch_file (MODEL_URL, job.model,
                                     MODEL_SHA256, MODEL_SIZE,
                                     select_subject_download_progress, &job,
                                     cancellable, error);
  g_free (job.model);

  return success;
}

gboolean
select_subject_remove_download (GError **error)
{
  gchar    *model;
  gboolean  success;

  if (select_subject_is_busy ())
    {
      g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_BUSY,
                           _("It is in use at the moment."));
      return FALSE;
    }

  model   = select_subject_get_model ();
  success = optional_features_delete_file (model, error);
  g_free (model);

  return success;
}

/*  Is a download, or a selection, on its way?  */
gboolean
select_subject_is_busy (void)
{
  return running && (running->download || running->async);
}
