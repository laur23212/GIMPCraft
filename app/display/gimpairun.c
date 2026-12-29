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
/* gimpairun.c — Runs a plug-in in the background, for the panels of AI features.
 *
 * exports: see gimpairun.h
 * related: plug-ins/python/local-ai — the plug-in
 * rules:   What started the run may go away at any time while the plug-in works.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai reimagine | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpprogress.h"

#include "pdb/gimppdb.h"
#include "pdb/gimpprocedure.h"

#include "gimpairun.h"
#include "gimpdisplay.h"

#include "gimp-intl.h"


#define PULSE_INTERVAL 150  /* ms */
#define FILES_SECONDS  30   /*  earlier progress is from reading files     */
#define LONG_SECONDS   120  /*  what takes less needs no words about time  */


/*  What the plug-in talks to. It holds the only reference, so that this is gone
 *  when the plug-in ends, in whatever way it does.
 */

#define AI_TYPE_PROGRESS (ai_progress_get_type ())
G_DECLARE_FINAL_TYPE (AiProgress, ai_progress, AI, PROGRESS, GObject)

struct _AiProgress
{
  GObject    parent_instance;

  GimpAiRun *run;        /*  NULL when nobody waits for it any longer  */
  gboolean   active;
  gboolean   canceled;
  guint      cancel_id;
  gdouble    value;
};

struct _GimpAiRun
{
  GimpDisplay       *display;
  AiProgress        *progress;    /*  no reference  */
  guint              finished_id;
  gchar             *error;
  guint              awake;       /*  keeps the computer from sleeping       */
  gint64             since;       /*  when the plug-in began to draw, or 0   */
  gint64             ends;        /*  when it will be ready, or 0            */
  gboolean           slow;

  GimpAiRunProgress  progress_func;
  GimpAiRunFinished  finished_func;
  gpointer           data;
};


static void   gimp_ai_run_ended    (GimpAiRun *run);
static void   gimp_ai_run_estimate (GimpAiRun *run,
                                    gdouble    value);


/*  the progress of the plug-in  */

static GimpProgress *
ai_progress_start (GimpProgress *progress,
                   gboolean      cancellable,
                   const gchar  *message)
{
  AiProgress *self = AI_PROGRESS (progress);

  if (self->active)
    return NULL;

  self->active = TRUE;
  self->value  = 0.0;

  if (self->run)
    gimp_ai_run_estimate (self->run, 0.0);

  return progress;
}

static void
ai_progress_end (GimpProgress *progress)
{
  AI_PROGRESS (progress)->active = FALSE;
}

static gboolean
ai_progress_is_active (GimpProgress *progress)
{
  return AI_PROGRESS (progress)->active;
}

static void
ai_progress_set_text (GimpProgress *progress,
                      const gchar  *message)
{
}

static void
ai_progress_set_value (GimpProgress *progress,
                       gdouble       percentage)
{
  AiProgress *self = AI_PROGRESS (progress);

  self->value = CLAMP (percentage, 0.0, 1.0);

  if (self->run)
    gimp_ai_run_estimate (self->run, self->value);

  if (self->run && self->run->progress_func)
    self->run->progress_func (self->value, self->run->data);
}

static gdouble
ai_progress_get_value (GimpProgress *progress)
{
  return AI_PROGRESS (progress)->value;
}

static void
ai_progress_pulse (GimpProgress *progress)
{
}

static GBytes *
ai_progress_get_window_handle (GimpProgress *progress)
{
  AiProgress *self = AI_PROGRESS (progress);

  /*  for the window which asks for the model  */
  if (self->run && self->run->display)
    return gimp_progress_get_window_handle (GIMP_PROGRESS (self->run->display));

  return NULL;
}

static gboolean
ai_progress_message (GimpProgress        *progress,
                     Gimp                *gimp,
                     GimpMessageSeverity  severity,
                     const gchar         *domain,
                     const gchar         *message)
{
  AiProgress  *self = AI_PROGRESS (progress);
  const gchar *text;

  if (! self->run)
    return self->canceled;

  /*  the first line only says that the procedure failed  */
  text = strchr (message, '\n');
  text = (text && text[1]) ? text + 1 : message;

  g_free (self->run->error);
  self->run->error = g_strdup (text);

  return TRUE;
}

static void
ai_progress_iface_init (GimpProgressInterface *iface)
{
  iface->start             = ai_progress_start;
  iface->end               = ai_progress_end;
  iface->is_active         = ai_progress_is_active;
  iface->set_text          = ai_progress_set_text;
  iface->set_value         = ai_progress_set_value;
  iface->get_value         = ai_progress_get_value;
  iface->pulse             = ai_progress_pulse;
  iface->get_window_handle = ai_progress_get_window_handle;
  iface->message           = ai_progress_message;
}

G_DEFINE_TYPE_WITH_CODE (AiProgress, ai_progress, G_TYPE_OBJECT,
                         G_IMPLEMENT_INTERFACE (GIMP_TYPE_PROGRESS,
                                                ai_progress_iface_init))

static void
ai_progress_finalize (GObject *object)
{
  AiProgress *self = AI_PROGRESS (object);

  g_clear_handle_id (&self->cancel_id, g_source_remove);

  if (self->run)
    {
      self->run->progress = NULL;
      gimp_ai_run_ended (self->run);
    }

  G_OBJECT_CLASS (ai_progress_parent_class)->finalize (object);
}

static void
ai_progress_class_init (AiProgressClass *klass)
{
  G_OBJECT_CLASS (klass)->finalize = ai_progress_finalize;
}

static void
ai_progress_init (AiProgress *self)
{
}

/*  The plug-in only listens after it has started its progress  */
static gboolean
ai_progress_cancel_timeout (gpointer data)
{
  AiProgress *self = data;

  if (! self->active)
    return G_SOURCE_CONTINUE;

  self->cancel_id = 0;
  gimp_progress_cancel (GIMP_PROGRESS (self));

  return G_SOURCE_REMOVE;
}


/*  the run  */

/*  see SLOW_FILE in fill_engine.py  */
static gboolean
gimp_ai_run_find_slow (void)
{
  gchar    *path = g_build_filename (gimp_directory (), "local-ai", "slow", NULL);
  gboolean  slow = g_file_test (path, G_FILE_TEST_EXISTS);

  g_free (path);

  return slow;
}

/*  The plug-in says 0 when it begins to draw, and then tells after each step.
 *  All steps take the same time.
 */
static void
gimp_ai_run_estimate (GimpAiRun *run,
                      gdouble    value)
{
  gint64 now = g_get_monotonic_time ();

  if (value <= 0.0)
    {
      run->since = now;
      run->ends  = 0;
      run->slow  = gimp_ai_run_find_slow ();
    }
  else if (run->since && value < 1.0 &&
           now - run->since > FILES_SECONDS * G_USEC_PER_SEC)
    {
      /*  a little more, for what comes after the last step  */
      run->ends = run->since + 1.08 * (now - run->since) / value;
    }
}

/*  An hour of work is lost if the computer goes to sleep. The screen may.  */
static void
gimp_ai_run_keep_awake (GimpAiRun *run,
                        gboolean   awake)
{
  GApplication *app = g_application_get_default ();

  if (! GTK_IS_APPLICATION (app))
    return;

  if (awake && ! run->awake)
    {
      run->awake = gtk_application_inhibit (GTK_APPLICATION (app), NULL,
                                            GTK_APPLICATION_INHIBIT_SUSPEND,
                                            _("The AI is working on a picture"));
    }
  else if (! awake && run->awake)
    {
      gtk_application_uninhibit (GTK_APPLICATION (app), run->awake);
      run->awake = 0;
    }
}

static gboolean
gimp_ai_run_finished_idle (gpointer data)
{
  GimpAiRun *run   = data;
  gchar     *error = g_steal_pointer (&run->error);

  run->finished_id = 0;

  /*  this may free it  */
  run->finished_func (error, run->data);
  g_free (error);

  return G_SOURCE_REMOVE;
}

static void
gimp_ai_run_ended (GimpAiRun *run)
{
  gimp_ai_run_keep_awake (run, FALSE);

  if (! run->finished_id)
    run->finished_id = g_idle_add (gimp_ai_run_finished_idle, run);
}

GimpAiRun *
gimp_ai_run_new (Gimp              *gimp,
                 GimpDisplay       *display,
                 const gchar       *procedure_name,
                 GimpAiRunArgument  argument,
                 GimpAiRunProgress  progress,
                 GimpAiRunFinished  finished,
                 gpointer           data)
{
  GimpProcedure  *procedure;
  GimpValueArray *args;
  GimpAiRun      *run;
  AiProgress     *self;
  GError         *error = NULL;
  gint            i;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);
  g_return_val_if_fail (procedure_name != NULL, NULL);
  g_return_val_if_fail (finished != NULL, NULL);

  run = g_new0 (GimpAiRun, 1);

  run->display       = display;
  run->progress_func = progress;
  run->finished_func = finished;
  run->data          = data;
  run->slow          = gimp_ai_run_find_slow ();

  procedure = gimp_pdb_lookup_procedure (gimp->pdb, procedure_name);

  if (! procedure)
    {
      run->error = g_strdup (_("This AI feature is not installed. It needs the "
                               "Python plug-ins of GIMPCraft."));
      gimp_ai_run_ended (run);
      return run;
    }

  self          = g_object_new (AI_TYPE_PROGRESS, NULL);
  self->run     = run;
  run->progress = self;

  gimp_ai_run_keep_awake (run, TRUE);

  args = gimp_procedure_get_arguments (procedure);

  for (i = 0; i < procedure->num_args; i++)
    {
      const gchar *name  = g_param_spec_get_name (procedure->args[i]);
      GValue      *value = gimp_value_array_index (args, i);

      if (! strcmp (name, "run-mode"))
        g_value_set_enum (value, GIMP_RUN_NONINTERACTIVE);
      else if (argument)
        argument (name, value, data);
    }

  gimp_procedure_execute_async (procedure, gimp,
                                gimp_get_user_context (gimp),
                                GIMP_PROGRESS (self), args,
                                display, &error);
  gimp_value_array_unref (args);

  if (error)
    {
      g_free (run->error);
      run->error = g_strdup (error->message);
      g_error_free (error);
    }

  /*  if it could not be started, this ends it  */
  g_object_unref (self);

  return run;
}

gboolean
gimp_ai_run_is_slow (GimpAiRun *run)
{
  g_return_val_if_fail (run != NULL, FALSE);

  return run->slow;
}

gint
gimp_ai_run_get_minutes (GimpAiRun *run)
{
  g_return_val_if_fail (run != NULL, 0);

  if (! run->ends || run->ends - run->since < LONG_SECONDS * G_USEC_PER_SEC)
    return 0;

  return MAX (1, ceil ((run->ends - g_get_monotonic_time ()) /
                       (60.0 * G_USEC_PER_SEC)));
}

gchar *
gimp_ai_run_get_hint (GimpAiRun *run)
{
  gchar *time;
  gchar *hint;
  gint   minutes;

  g_return_val_if_fail (run != NULL, NULL);

  minutes = gimp_ai_run_get_minutes (run);

  if (minutes)
    time = g_strdup_printf (ngettext ("About %d minute left.",
                                      "About %d minutes left.", minutes),
                            minutes);
  else if (run->slow)
    time = g_strdup (_("It can take an hour or more. The time that is left is "
                       "shown after the first step."));
  else
    return g_strdup (_("This takes from some seconds to some minutes. You can go "
                       "on working."));

  if (run->slow)
    hint = g_strdup_printf ("%s %s",
                            time,
                            _("The AI is slow here because this computer has no "
                              "dedicated NVIDIA or AMD graphics card. You can go "
                              "on working."));
  else
    hint = g_strdup_printf ("%s %s", time, _("You can go on working."));

  g_free (time);

  return hint;
}

void
gimp_ai_run_cancel (GimpAiRun *run)
{
  AiProgress *self;

  g_return_if_fail (run != NULL);

  self = run->progress;

  if (! self || self->canceled)
    return;

  self->canceled = TRUE;

  if (self->active)
    gimp_progress_cancel (GIMP_PROGRESS (self));
  else
    self->cancel_id = g_timeout_add (PULSE_INTERVAL,
                                     ai_progress_cancel_timeout, self);
}

void
gimp_ai_run_free (GimpAiRun *run)
{
  g_return_if_fail (run != NULL);

  if (run->progress)
    {
      AiProgress *self = run->progress;

      gimp_ai_run_cancel (run);

      /*  canceling may already have ended it  */
      if (run->progress)
        self->run = NULL;
    }

  gimp_ai_run_keep_awake (run, FALSE);
  g_clear_handle_id (&run->finished_id, g_source_remove);
  g_free (run->error);
  g_free (run);
}
