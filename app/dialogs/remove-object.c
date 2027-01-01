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
 * exports: remove_object_start(), remove_object_get_model(), remove_object_find_model(),
 *          remove_object_get_download(), remove_object_download_now(),
 *          remove_object_remove_download(), remove_object_is_busy()
 * used_by: app/actions/edit-commands.c, app/dialogs/optional-features.c
 * related: app/core/gimpphotofiller.cc — does the work
 *          app/core/gimpdreamfile.c — prepares what was downloaded
 *          app/dialogs/select-subject.c — works in the same way
 * rules:   the image may be changed or closed at any time while this runs
 *          never hold a reference to the display: "disconnect" would not come
 *          every url has a revision, so that the file never changes. A new model
 *          needs another name, size and sha256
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
#include "core/gimpdreamfile.h"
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

#include "optional-features.h"
#include "remove-object.h"

#include "gimp-intl.h"


typedef struct
{
  const gchar *url;
  const gchar *name;
  gint64       size;
  const gchar *sha256;
} ModelFile;

/*  for continuing the surroundings, which is quick  */
static const ModelFile quick_files[] =
{
  /*  LaMa (Apache License 2.0), as converted by OpenCV  */
  { "https://huggingface.co/opencv/inpainting_lama/resolve/"
    "aee6d22f0a13e5e35af1c9a1c3afd62841fc6f3f/inpainting_lama_2025jan.onnx",
    "inpainting-lama-2025jan.onnx",
    G_GINT64_CONSTANT (92591623),
    "7df918ac3921d3daf0aae1d219776cf0dc4e4935f035af81841b40adcf74fdf2" }
};

/*  for drawing something new, see app/core/gimpphotodreamer.cc. The first and
 *  the last become DREAM_FILE, and are deleted then.
 */
enum
{
  DREAM_MODEL,
  DREAM_DECODER,
  DREAM_CHANGE
};

#define DREAM_FILE      "sd15-inpainting-unet-lcm.safetensors"
#define DREAM_FILE_SIZE G_GINT64_CONSTANT (1719154104)

static const ModelFile dream_files[] =
{
  /*  Stable Diffusion 1.5 Inpainting (CreativeML Open RAIL-M)  */
  { "https://huggingface.co/stable-diffusion-v1-5/stable-diffusion-inpainting/"
    "resolve/8a4288a76071f7280aedbdb3253bdb9e9d5d84bb/unet/"
    "diffusion_pytorch_model.fp16.safetensors",
    "sd15-inpainting-unet-fp16.safetensors",
    G_GINT64_CONSTANT (1719154104),
    "24b788b4a777748377cc20364eea4ae113c8c42f4468c16bc8c02fdae5492af9" },

  { "https://huggingface.co/stable-diffusion-v1-5/stable-diffusion-inpainting/"
    "resolve/8a4288a76071f7280aedbdb3253bdb9e9d5d84bb/vae/"
    "diffusion_pytorch_model.fp16.safetensors",
    "sd15-inpainting-vae-fp16.safetensors",
    G_GINT64_CONSTANT (167335342),
    "4fbcf0ebe55a0984f5a5e00d8c4521d52359af7229bb4d81890039d2aa16dd7c" },

  /*  LCM-LoRA (CreativeML Open RAIL++-M)  */
  { "https://huggingface.co/latent-consistency/lcm-lora-sdv1-5/resolve/"
    "cf2fced511dbe7e26c8d1d397e728fbab875db4b/pytorch_lora_weights.safetensors",
    "lcm-lora-sdv1-5.safetensors",
    G_GINT64_CONSTANT (134621556),
    "8f90d840e075ff588a58e22c6586e2ae9a6f7922996ee6649a7f01072333afe4" }
};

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

  gboolean        reimagine;  /*  draw something new, which takes longer  */
  const ModelFile *files;
  gint            n_files;
  gchar          *folder;     /*  where they are    */
  GtkWidget      *question;
  GCancellable   *download;
  gint            total;      /*  of the download, in megabytes  */
  gint64          done;       /*  bytes of files before this one, only for the
                               *  thread which works                       */
  GimpAsync      *async;
  gint            megabytes;  /*  written by the thread which works  */
  gint           *report;     /*  the same for somebody else, or NULL  */
  gint            preparing;  /*  this as well                       */

  GimpProgress   *progress;
  guint           pulse_id;

  RemoveObjectModelFunc func; /*  somebody else needs the model, or NULL  */
} Job;


static void   remove_object_find (Job *job);


/*  One at a time: the second would not see what the first did  */
static Job *running = NULL;


static gchar *
remove_object_get_folder (void)
{
  /*  for all versions of GIMPCraft, they are large  */
  return g_build_filename (g_get_user_data_dir (), "GIMPCraft", "models", NULL);
}

static void
remove_object_init_job (Job      *job,
                        gboolean  reimagine)
{
  job->folder    = remove_object_get_folder ();
  job->reimagine = reimagine;
  job->files     = reimagine ? dream_files : quick_files;
  job->n_files   = (reimagine ? G_N_ELEMENTS (dream_files) :
                                G_N_ELEMENTS (quick_files));
}

static gboolean
remove_object_has (Job         *job,
                   const gchar *name,
                   gint64       size)
{
  gchar    *path = g_build_filename (job->folder, name, NULL);
  GStatBuf  info;
  gboolean  found;

  /*  it only gets this name when all of it is there and correct  */
  found = (g_stat (path, &info) == 0 && info.st_size == size);
  g_free (path);

  return found;
}

static gboolean
remove_object_is_prepared (Job *job)
{
  return (! job->reimagine ||
          remove_object_has (job, DREAM_FILE, DREAM_FILE_SIZE));
}

static gboolean
remove_object_has_file (Job             *job,
                        const ModelFile *file)
{
  if (file == &dream_files[DREAM_MODEL] || file == &dream_files[DREAM_CHANGE])
    {
      if (remove_object_is_prepared (job))
        return TRUE;
    }

  return remove_object_has (job, file->name, file->size);
}

/*  what has to be downloaded, 0 if everything is there  */
static gint64
remove_object_get_missing (Job *job)
{
  gint64 missing = 0;

  for (gint i = 0; i < job->n_files; i++)
    if (! remove_object_has_file (job, &job->files[i]))
      missing += job->files[i].size;

  return missing;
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
  g_free (job->folder);

  if (running == job)
    running = NULL;

  g_free (job);
}

/*  Ends the job, and tells who wanted the model where it is  */
static void
remove_object_give_model (Job      *job,
                          gboolean  found)
{
  RemoveObjectModelFunc  func    = job->func;
  GimpDisplay           *display = job->display;
  gchar                 *model   = NULL;

  if (found)
    model = g_build_filename (job->folder, job->files[0].name, NULL);

  remove_object_free (job);

  if (display)
    func (display, model);

  g_free (model);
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

  if (job->async && job->reimagine)
    {
      gimp_progress_set_value (job->progress,
                               gimp_photo_filler_get_progress (job->async));
    }
  else if (job->async)
    {
      gimp_progress_pulse (job->progress);
    }
  else if (g_atomic_int_get (&job->preparing))
    {
      gimp_progress_set_text (job->progress,
                              _("Getting it ready, this is needed only once"));
      gimp_progress_pulse (job->progress);
    }
  else
    {
      gint megabytes = g_atomic_int_get (&job->megabytes);

      gimp_progress_set_value (job->progress,
                               (gdouble) megabytes / job->total);
      gimp_progress_set_text (job->progress,
                              _("Downloading what is needed to remove "
                                "people (%d of %d MB)"),
                              megabytes, job->total);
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
  gchar *model;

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

  model = g_build_filename (job->folder, quick_files[0].name, NULL);

  job->async = gimp_photo_filler_fill_async (
    gimp_drawable_get_buffer (job->drawable),
    gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_mask (job->image))),
    job->offset_x, job->offset_y,
    job->reimagine ? NULL : model,
    job->reimagine ? job->folder : NULL);

  g_free (model);

  remove_object_start_progress (job,
                                job->reimagine ?
                                _("Drawing what could be behind it, this can "
                                  "take a minute or two") :
                                _("Removing it from the photo"));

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

  g_atomic_int_set (&job->megabytes,
                    (gint) CLAMP ((job->done + start + (gint64) length) / 1000000,
                                  0, job->total));

  if (job->report)
    g_atomic_int_set (job->report, g_atomic_int_get (&job->megabytes));

  return TRUE;
}

static gboolean
remove_object_prepare (Job           *job,
                       GCancellable  *cancellable,
                       GError       **error)
{
  gchar    *model  = g_build_filename (job->folder,
                                       dream_files[DREAM_MODEL].name, NULL);
  gchar    *change = g_build_filename (job->folder,
                                       dream_files[DREAM_CHANGE].name, NULL);
  gchar    *result = g_build_filename (job->folder, DREAM_FILE, NULL);
  gboolean  success;

  g_atomic_int_set (&job->preparing, TRUE);

  success = gimp_dream_file_merge (model, change, result, cancellable, error);

  if (success)
    {
      g_unlink (model);
      g_unlink (change);
    }

  g_free (model);
  g_free (change);
  g_free (result);

  return success;
}

/*  Only returns when everything is there and ready  */
static gboolean
remove_object_fetch (Job           *job,
                     GCancellable  *cancellable,
                     GError       **error)
{
  for (gint i = 0; i < job->n_files; i++)
    {
      const ModelFile *file = &job->files[i];
      gchar           *path;
      gboolean         success;

      if (remove_object_has_file (job, file))
        continue;

      path    = g_build_filename (job->folder, file->name, NULL);
      success = gimp_updater_fetch_file (file->url, path,
                                         file->sha256, file->size,
                                         remove_object_download_progress, job,
                                         cancellable, error);
      g_free (path);

      if (! success)
        return FALSE;

      job->done += file->size;
    }

  return (remove_object_is_prepared (job) ||
          remove_object_prepare (job, cancellable, error));
}

static void
remove_object_download_thread (GTask        *task,
                                gpointer      source,
                                gpointer      task_data,
                                GCancellable *cancellable)
{
  GError *error = NULL;

  if (remove_object_fetch (task_data, cancellable, &error))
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
      if (job->func)
        remove_object_give_model (job, TRUE);
      else
        remove_object_find (job);
      return;
    }

  remove_object_end_progress (job);

  if (job->display && ! g_error_matches (error,
                                         G_IO_ERROR, G_IO_ERROR_CANCELLED))
    {
      gchar *text;

      text = g_strdup_printf (job->func ?
                              _("What draws the hidden parts could not be "
                                "downloaded: %s") :
                              _("What is needed to remove people could not be "
                                "downloaded: %s"), error->message);
      remove_object_message (job, GIMP_MESSAGE_ERROR, text);
      g_free (text);
    }

  g_clear_error (&error);

  if (job->func)
    remove_object_give_model (job, FALSE);
  else
    remove_object_free (job);
}

static void
remove_object_download (Job *job)
{
  GTask *task;

  g_mkdir_with_parents (job->folder, 0700);

  job->download  = g_cancellable_new ();
  job->total     = MAX (1, remove_object_get_missing (job) / 1000000);
  job->megabytes = 0;
  job->done      = 0;

  remove_object_start_progress (job,
                                job->func ?
                                _("Downloading what draws the hidden parts") :
                                _("Downloading what is needed to "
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
  else if (job->func && response == GTK_RESPONSE_CANCEL)
    remove_object_give_model (job, FALSE);
  else
    remove_object_free (job);
}

static void
remove_object_ask (Job       *job,
                   GtkWidget *parent)
{
  GtkWidget *dialog;

  if (optional_features_is_working (job->reimagine ?
                                    OPTIONAL_FEATURE_REMOVE_AI :
                                    OPTIONAL_FEATURE_REMOVE))
    {
      remove_object_message (job, GIMP_MESSAGE_WARNING,
                             _("The model for this is being downloaded, see "
                               "Edit > Optional Features. Please try again "
                               "when it is ready."));
      remove_object_free (job);
      return;
    }

  dialog = gimp_message_dialog_new (job->func ? _("Make Editable") :
                                                _("Remove from Photo"), GIMP_ICON_DIALOG_QUESTION,
                                    parent ? parent :
                                    GTK_WIDGET (gimp_display_get_shell (job->display)),
                                    GTK_DIALOG_DESTROY_WITH_PARENT,
                                    gimp_standard_help_func,
                                    job->func ? GIMP_HELP_LAYER_MAKE_EDITABLE :
                                                GIMP_HELP_EDIT_REMOVE_OBJECT,

                                    job->func ? _("_Without It") : _("_Cancel"),
                                                    GTK_RESPONSE_CANCEL,
                                    _("_Download"), GTK_RESPONSE_OK,

                                    NULL);

  gimp_dialog_set_alternative_button_order (GTK_DIALOG (dialog),
                                            GTK_RESPONSE_OK,
                                            GTK_RESPONSE_CANCEL,
                                            -1);
  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);

  gimp_message_box_set_primary_text (GIMP_MESSAGE_DIALOG (dialog)->box,
                                     job->reimagine ?
                                     _("Download the AI that draws what could "
                                       "be behind it?") :
                                     job->func ?
                                     _("Download the AI that draws what is "
                                       "hidden behind texts and things?") :
                                     _("Download what is needed to remove people?"));
  gimp_message_box_set_text (GIMP_MESSAGE_DIALOG (dialog)->box,
                             job->reimagine ?
                             _("It is a download of %d MB from "
                               "huggingface.co, needed only once. Getting it "
                               "ready takes 4 GB of free disk space, and "
                               "drawing about 6 GB of memory. Your images stay "
                               "on this computer.") :
                             job->func ?
                             _("It is a download of %d MB from "
                               "huggingface.co, needed only once. Your images "
                               "stay on this computer. Without it, plain "
                               "backgrounds look the same, but photos behind "
                               "a thing are only filled roughly.") :
                             _("It is a download of %d MB from "
                               "huggingface.co, needed only once. Your images "
                               "stay on this computer."),
                             (gint) (remove_object_get_missing (job) / 1000000));

  /*  it is destroyed together with the window of the image  */
  g_set_weak_pointer (&job->question, dialog);

  g_signal_connect (dialog, "response",
                    G_CALLBACK (remove_object_question_response), job);

  gtk_window_present (GTK_WINDOW (dialog));
}


/*  public functions  */

/**
 * remove_object_start:
 * @display:   the display of the image
 * @reimagine: draw something new, instead of continuing the surroundings
 *
 * Fills the selection of the image with what could have been behind it. Returns
 * immediately, the photo changes when it is done. Asks before it downloads the
 * model.
 **/
void
remove_object_start (GimpDisplay *display,
                     gboolean     reimagine)
{
  GimpImage    *image;
  GimpDrawable *drawable = NULL;
  GList        *drawables;
  Job          *job;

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

  remove_object_init_job (job, reimagine);

  g_signal_connect (display, "disconnect",
                    G_CALLBACK (remove_object_disconnect), job);

  if (remove_object_get_missing (job) > 0)
    remove_object_ask (job, NULL);
  else if (! remove_object_is_prepared (job))
    remove_object_download (job);
  else
    remove_object_find (job);
}

gchar *
remove_object_find_model (void)
{
  Job    job   = { 0, };
  gchar *model = NULL;

  remove_object_init_job (&job, FALSE);

  if (gimp_photo_filler_is_supported () && ! remove_object_get_missing (&job))
    model = g_build_filename (job.folder, job.files[0].name, NULL);

  g_free (job.folder);

  return model;
}

void
remove_object_get_model (GimpDisplay           *display,
                         GtkWidget             *parent,
                         RemoveObjectModelFunc  func)
{
  Job *job;

  g_return_if_fail (GIMP_IS_DISPLAY (display));
  g_return_if_fail (func != NULL);

  if (! gimp_photo_filler_is_supported ())
    {
      func (display, NULL);
      return;
    }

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

  job->display = display;
  job->func    = func;

  /*  the start page of the Studio has none  */
  if (gimp_display_get_image (display))
    job->image = g_object_ref (gimp_display_get_image (display));

  remove_object_init_job (job, FALSE);

  g_signal_connect (display, "disconnect",
                    G_CALLBACK (remove_object_disconnect), job);

  if (remove_object_get_missing (job) > 0)
    remove_object_ask (job, parent);
  else
    remove_object_give_model (job, TRUE);
}

/*  For the list of optional features. @needed is what still has to be
 *  downloaded, @installed what is there, both in bytes
 */
void
remove_object_get_download (gboolean  reimagine,
                            gint64   *needed,
                            gint64   *installed)
{
  Job      job = { 0, };
  GStatBuf info;

  remove_object_init_job (&job, reimagine);

  *needed    = remove_object_get_missing (&job);
  *installed = 0;

  for (gint i = -1; i < job.n_files; i++)
    {
      const gchar *name = i < 0 ? DREAM_FILE : job.files[i].name;
      gchar       *path = g_build_filename (job.folder, name, NULL);
      gchar       *part = g_strconcat (path, ".part", NULL);

      if (i >= 0 || reimagine)
        {
          if (g_stat (path, &info) == 0)
            *installed += info.st_size;
          if (g_stat (part, &info) == 0)
            *installed += info.st_size;
        }

      g_free (part);
      g_free (path);
    }

  /*  only the last step is missing, it takes no download  */
  if (*needed == 0 && ! remove_object_is_prepared (&job))
    *needed = 1;

  g_free (job.folder);
}

/*  Only returns when it is done: call it in a thread. @megabytes is set while it
 *  works
 */
gboolean
remove_object_download_now (gboolean       reimagine,
                            gint          *megabytes,
                            GCancellable  *cancellable,
                            GError       **error)
{
  Job      job = { 0, };
  gboolean success;

  remove_object_init_job (&job, reimagine);
  g_mkdir_with_parents (job.folder, 0700);

  job.total  = MAX (1, remove_object_get_missing (&job) / 1000000);
  job.report = megabytes;

  success = remove_object_fetch (&job, cancellable, error);

  g_free (job.folder);

  return success;
}

gboolean
remove_object_remove_download (gboolean   reimagine,
                               GError   **error)
{
  Job      job     = { 0, };
  gboolean success = TRUE;

  if (remove_object_is_busy ())
    {
      g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_BUSY,
                           _("It is in use at the moment."));
      return FALSE;
    }

  remove_object_init_job (&job, reimagine);

  for (gint i = reimagine ? -1 : 0; i < job.n_files && success; i++)
    {
      gchar *path = g_build_filename (job.folder,
                                      i < 0 ? DREAM_FILE : job.files[i].name,
                                      NULL);

      success = optional_features_delete_file (path, error);
      g_free (path);
    }

  g_free (job.folder);

  return success;
}

/*  Is a download, or a removal from a photo, on its way?  */
gboolean
remove_object_is_busy (void)
{
  return running && (running->download || running->async);
}
