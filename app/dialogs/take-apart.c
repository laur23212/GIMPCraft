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

/* take-apart.c — Takes a picture apart in the background.
 *
 * exports: take_apart_start()
 * used_by: app/actions/layers-commands.c
 * related: app/core/gimpimage-editable.c — does the work
 *          app/dialogs/select-subject.c — works in the same way
 * rules:   the image may be changed or closed at any time while this runs
 *          never hold a reference to the display: "disconnect" would not come
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "dialogs-types.h"

#include "core/gimp.h"
#include "core/gimpasync.h"
#include "core/gimpcancelable.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-editable.h"
#include "core/gimpprogress.h"
#include "core/gimptoolinfo.h"

#include "display/gimpdisplay.h"

#include "take-apart.h"

#include "gimp-intl.h"


#define PULSE_INTERVAL 150  /* ms */


typedef struct
{
  GimpDisplay  *display;    /*  no reference, NULL when it is closed  */
  GimpImage    *image;
  GimpAsync    *async;
  gint          percent;    /*  written by the thread which works  */
  GimpProgress *progress;
  guint         pulse_id;
} Job;


static Job *running = NULL;


static void   take_apart_cancel     (GimpProgress *progress,
                                     Job          *job);
static void   take_apart_disconnect (GimpDisplay  *display,
                                     Job          *job);


static void
take_apart_end_progress (Job *job)
{
  g_clear_handle_id (&job->pulse_id, g_source_remove);

  if (job->progress)
    {
      g_signal_handlers_disconnect_by_func (job->progress, take_apart_cancel, job);
      gimp_progress_end (job->progress);
      job->progress = NULL;
    }
}

static void
take_apart_free (Job *job)
{
  take_apart_end_progress (job);

  if (job->display)
    g_signal_handlers_disconnect_by_func (job->display, take_apart_disconnect, job);

  g_clear_object (&job->async);
  g_clear_object (&job->image);

  if (running == job)
    running = NULL;

  g_free (job);
}

static void
take_apart_cancel (GimpProgress *progress,
                   Job          *job)
{
  gimp_cancelable_cancel (GIMP_CANCELABLE (job->async));
}

/*  The window or the image is closed  */
static void
take_apart_disconnect (GimpDisplay *display,
                       Job         *job)
{
  take_apart_end_progress (job);

  g_signal_handlers_disconnect_by_func (display, take_apart_disconnect, job);
  job->display = NULL;

  /*  calls take_apart_found(), which frees the job  */
  gimp_async_cancel_and_wait (job->async);
}

static gboolean
take_apart_pulse (gpointer data)
{
  Job  *job     = data;
  gint  percent = g_atomic_int_get (&job->percent);

  if (job->progress)
    {
      gimp_progress_set_value (job->progress, percent / 100.0);
      gimp_progress_set_text_literal (job->progress,
                                      percent < 30 ?
                                      _("Reading the texts") :
                                      percent < 65 ?
                                      _("Looking for elements") :
                                      _("Cutting out the elements"));
    }

  return G_SOURCE_CONTINUE;
}

static void
take_apart_show (Job          *job,
                 GimpEditable *editable)
{
  GimpDisplay        *display = job->display;
  Gimp               *gimp    = display->gimp;
  GimpEditableResult  result;

  if (gimp_editable_apply (editable, job->image, gimp_get_user_context (gimp),
                           &result))
    {
      GimpToolInfo *move   = gimp_get_tool_info (gimp, "gimp-move-tool");
      GList        *layers = g_list_prepend (NULL,
                                             gimp_image_get_layer_iter (job->image)->data);

      gimp_image_set_selected_layers (job->image, layers);
      g_list_free (layers);
      gimp_image_flush (job->image);

      /*  everything can be dragged right away  */
      if (move)
        {
          g_object_set (move->tool_options, "move-current", FALSE, NULL);
          gimp_context_set_tool (gimp_get_user_context (gimp), move);
        }

      gimp_message (gimp, G_OBJECT (display), GIMP_MESSAGE_INFO,
                    _("Texts: %d. Elements: %d. Drag them where you want. To "
                      "write something else, click on a text with the Text "
                      "tool. The old picture is hidden below them."),
                    result.n_texts, result.n_elements);
    }
  else
    {
      gimp_message_literal (gimp, G_OBJECT (display), GIMP_MESSAGE_INFO,
                            _("No texts or elements were found that could be "
                              "taken out of this picture."));
    }
}

static void
take_apart_found (GimpAsync *async,
                  gpointer   data)
{
  Job *job = data;

  take_apart_end_progress (job);

  if (job->display                                             &&
      gimp_display_get_image (job->display) == job->image      &&
      gimp_async_is_finished (async) && ! gimp_async_is_canceled (async))
    take_apart_show (job, gimp_async_get_result (async));

  take_apart_free (job);
}


/*  public functions  */

void
take_apart_start (GimpDisplay *display,
                  const gchar *model)
{
  GimpImage *image;
  Job       *job;

  g_return_if_fail (GIMP_IS_DISPLAY (display));

  image = gimp_display_get_image (display);

  if (! image)
    return;

  if (running)
    {
      gimp_message_literal (display->gimp, G_OBJECT (display),
                            GIMP_MESSAGE_WARNING,
                            _("A picture is being taken apart already. Please "
                              "wait until it is done, or cancel it."));
      return;
    }

  job = running = g_new0 (Job, 1);

  job->display = display;
  job->image   = g_object_ref (image);
  job->async   = gimp_editable_look_async (image, model, FALSE, &job->percent);

  if (! job->async)
    {
      gimp_message_literal (display->gimp, G_OBJECT (display),
                            GIMP_MESSAGE_ERROR,
                            _("There is not enough free memory for this "
                              "picture."));
      take_apart_free (job);
      return;
    }

  g_signal_connect (display, "disconnect",
                    G_CALLBACK (take_apart_disconnect), job);

  if (gimp_progress_start (GIMP_PROGRESS (display), TRUE, "%s",
                           _("Reading the texts")))
    {
      job->progress = GIMP_PROGRESS (display);
      g_signal_connect (job->progress, "cancel",
                        G_CALLBACK (take_apart_cancel), job);
      job->pulse_id = g_timeout_add (PULSE_INTERVAL, take_apart_pulse, job);
    }

  gimp_async_add_callback (job->async, take_apart_found, job);
}
