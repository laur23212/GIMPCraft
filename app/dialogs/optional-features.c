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
/* optional-features.c — The features which are downloaded only when wanted: a list
 *                       to install and remove them.
 *
 * exports: see optional-features.h
 * related: select-subject.c, remove-object.c — know what they need
 *          plug-ins/python/local-ai/local_downloads.py — the same for the rest
 * rules:   Nothing is downloaded or deleted without a click.
 *          One at a time. It goes on when the list is closed, so everything about
 *          it is in "features" and not in a list.
 *          Another feature is another line in "features", and in look_at(),
 *          download_thread() and remove_now() if it is not from the plug-in.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | optional features | created
 */

#include "config.h"

#include <errno.h>
#include <string.h>

#include <gegl.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "core/gimp.h"
#include "core/gimpphotofiller.h"
#include "core/gimpsubjectfinder.h"

#include "pdb/gimppdb.h"
#include "pdb/gimpprocedure.h"

#include "display/display-types.h"
#include "display/gimpairun.h"

#include "optional-features.h"
#include "remove-object.h"
#include "select-subject.h"

#include "gimp-intl.h"


#define FEATURES_PROCEDURE "python-fu-local-ai-features"

#define MEGABYTE           G_GINT64_CONSTANT (1000000)
/*  must stay free, some are unpacked or joined after the download  */
#define SPARE_MEGABYTES    2000

#define POLL_INTERVAL      200  /* ms */

#define RESPONSE_UNINSTALL 1


typedef enum
{
  WORK_NONE,
  WORK_WAITING,
  WORK_INSTALLING,
  WORK_REMOVING
} Work;

typedef struct
{
  const gchar *title;
  const gchar *text;
  const gchar *plug_in;     /*  its name there, NULL if it is not from there  */

  gboolean     known;       /*  the next ones are true                        */
  gboolean     available;   /*  it can run on this computer                   */
  gint         needed;      /*  megabytes to download, 0 when it is ready     */
  gint         installed;   /*  megabytes which removing it would free        */
  gchar       *model;       /*  NULL if there is nothing to tell              */

  Work         work;
  gchar       *error;       /*  of the last try                               */
} Feature;

static Feature features[N_OPTIONAL_FEATURES] =
{
  { N_("Select Subject"),
    N_("Selects the person or thing in a photo with one click, also hair") },
  { N_("Remove from Photo"),
    N_("Removes people and things, and continues what was behind them") },
  { N_("Remove from Photo with AI"),
    N_("The same for difficult places, an AI draws what could be there") },
  { N_("AI Fill and AI Reimagine"),
    N_("Draws what you describe, or a layer in another style"),
    "fill" },
  { N_("Local AI assistant"),
    N_("Edits the picture when you ask for it in a chat"),
    "chat" }
};

typedef struct
{
  GtkWidget *box;
  GtkWidget *checks[N_OPTIONAL_FEATURES];
  GtkWidget *names[N_OPTIONAL_FEATURES];
  GtkWidget *texts[N_OPTIONAL_FEATURES];
  GtkWidget *states[N_OPTIONAL_FEATURES];
  GtkWidget *removes[N_OPTIONAL_FEATURES];
  GtkWidget *all;
  GtkWidget *hint;
  GtkWidget *bar;
  GtkWidget *install;
  GtkWidget *stop;
  guint      look_id;
  gboolean   updating;
} List;


/*  there is only one of these  */
static Gimp         *the_gimp   = NULL;
static GList        *lists      = NULL;
static gint          current    = -1;       /*  the feature which is worked on  */
static GimpAiRun    *run        = NULL;     /*  one of these two                */
static GCancellable *download   = NULL;
static gint          megabytes  = 0;        /*  written by the download thread  */
static gdouble       fraction   = 0.0;
static guint         poll_id    = 0;
static gboolean      looking    = FALSE;


static void   features_next   (void);
static void   features_update (void);


/*  what is there  */

static gint
to_megabytes (gint64 bytes)
{
  return (gint) ((bytes + MEGABYTE - 1) / MEGABYTE);
}

/*  Asks the plug-in. Only returns when it has answered, while the program goes on  */
static void
look_at_plug_in (Feature *feature)
{
  GimpProcedure  *procedure;
  GimpValueArray *args;
  GimpValueArray *values;
  GError         *error = NULL;
  gint            i;

  procedure = gimp_pdb_lookup_procedure (the_gimp->pdb, FEATURES_PROCEDURE);

  feature->available = (procedure != NULL);

  if (! procedure)
    return;

  args = gimp_procedure_get_arguments (procedure);

  for (i = 0; i < procedure->num_args; i++)
    {
      const gchar *name  = g_param_spec_get_name (procedure->args[i]);
      GValue      *value = gimp_value_array_index (args, i);

      if (! strcmp (name, "feature"))
        g_value_set_string (value, feature->plug_in);
      else if (! strcmp (name, "action"))
        g_value_set_string (value, "status");
    }

  values = gimp_procedure_execute (procedure, the_gimp,
                                   gimp_get_user_context (the_gimp),
                                   NULL, args, &error);
  gimp_value_array_unref (args);

  if (gimp_value_array_length (values) == 4 &&
      g_value_get_enum (gimp_value_array_index (values, 0)) == GIMP_PDB_SUCCESS)
    {
      feature->needed    = g_value_get_int (gimp_value_array_index (values, 1));
      feature->installed = g_value_get_int (gimp_value_array_index (values, 2));

      g_free (feature->model);
      feature->model = g_value_dup_string (gimp_value_array_index (values, 3));
    }
  else
    {
      feature->available = FALSE;
    }

  gimp_value_array_unref (values);
  g_clear_error (&error);
}

static void
look_at (gint i)
{
  Feature *feature   = &features[i];
  gint64   needed    = 0;
  gint64   installed = 0;

  switch (i)
    {
    case OPTIONAL_FEATURE_SELECT_SUBJECT:
      feature->available = gimp_subject_finder_is_supported ();
      select_subject_get_download (&needed, &installed);
      break;

    case OPTIONAL_FEATURE_REMOVE:
    case OPTIONAL_FEATURE_REMOVE_AI:
      feature->available = gimp_photo_filler_is_supported ();
      remove_object_get_download (i == OPTIONAL_FEATURE_REMOVE_AI,
                                  &needed, &installed);
      break;

    default:
      look_at_plug_in (feature);
      feature->known = TRUE;
      return;
    }

  feature->needed    = to_megabytes (needed);
  feature->installed = to_megabytes (installed);
  feature->known     = TRUE;
}

/*  Each time a list is opened: files may have come or gone in the meantime  */
static void
look_at_all (void)
{
  gint i;

  if (looking)
    return;

  looking = TRUE;

  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    if (features[i].work == WORK_NONE)
      {
        look_at (i);
        features_update ();
      }

  looking = FALSE;
}

/*  In megabytes, where there is the least space of all places that are used  */
static gint64
get_free_space (void)
{
  const gchar *paths[] = { g_get_user_data_dir (), gimp_directory () };
  gint64       space   = G_MAXINT64;
  gint         i;

  for (i = 0; i < G_N_ELEMENTS (paths); i++)
    {
      GFile     *file = g_file_new_for_path (paths[i]);
      GFileInfo *info;

      info = g_file_query_filesystem_info (file,
                                           G_FILE_ATTRIBUTE_FILESYSTEM_FREE,
                                           NULL, NULL);

      if (info && g_file_info_has_attribute (info, G_FILE_ATTRIBUTE_FILESYSTEM_FREE))
        space = MIN (space,
                     (gint64) (g_file_info_get_attribute_uint64 (info, G_FILE_ATTRIBUTE_FILESYSTEM_FREE) /
                               MEGABYTE));

      g_clear_object (&info);
      g_object_unref (file);
    }

  return space;
}


/*  the work, one after the other  */

static void
work_ended (const gchar *error)
{
  Feature *feature = &features[current];

  g_clear_handle_id (&poll_id, g_source_remove);

  feature->work = WORK_NONE;
  g_free (feature->error);
  feature->error = g_strdup (error);

  look_at (current);

  /*  nobody sees it in a list  */
  if (error && ! lists)
    gimp_message (the_gimp, NULL, GIMP_MESSAGE_ERROR, "%s: %s",
                  gettext (feature->title), error);

  current = -1;
  features_update ();
  features_next ();
}

static void
run_set_argument (const gchar *name,
                  GValue      *value,
                  gpointer     data)
{
  if (! strcmp (name, "feature"))
    g_value_set_string (value, features[current].plug_in);
  else if (! strcmp (name, "action"))
    g_value_set_string (value,
                        features[current].work == WORK_REMOVING ? "remove" :
                                                                  "install");
}

static void
run_set_progress (gdouble  value,
                  gpointer data)
{
  fraction = value;
  features_update ();
}

static void
run_finished (const gchar *error,
              gpointer     data)
{
  g_clear_pointer (&run, gimp_ai_run_free);
  work_ended (error);
}

static gboolean
poll_progress (gpointer data)
{
  gint done = g_atomic_int_get (&megabytes);

  fraction = CLAMP ((gdouble) done / MAX (1, features[current].needed), 0.0, 1.0);
  features_update ();

  return G_SOURCE_CONTINUE;
}

static void
download_thread (GTask        *task,
                 gpointer      source,
                 gpointer      task_data,
                 GCancellable *cancellable)
{
  gint      feature = GPOINTER_TO_INT (task_data);
  GError   *error   = NULL;
  gboolean  success;

  if (feature == OPTIONAL_FEATURE_SELECT_SUBJECT)
    success = select_subject_download_now (&megabytes, cancellable, &error);
  else
    success = remove_object_download_now (feature == OPTIONAL_FEATURE_REMOVE_AI,
                                          &megabytes, cancellable, &error);

  if (success)
    g_task_return_boolean (task, TRUE);
  else
    g_task_return_error (task, error);
}

static void
download_done (GObject      *source,
               GAsyncResult *result,
               gpointer      data)
{
  GError *error = NULL;

  g_task_propagate_boolean (G_TASK (result), &error);
  g_clear_object (&download);

  work_ended (error && ! g_error_matches (error,
                                          G_IO_ERROR, G_IO_ERROR_CANCELLED) ?
              error->message : NULL);
  g_clear_error (&error);
}

static gchar *
remove_now (gint feature)
{
  GError *error = NULL;
  gchar  *text  = NULL;

  if (feature == OPTIONAL_FEATURE_SELECT_SUBJECT)
    select_subject_remove_download (&error);
  else
    remove_object_remove_download (feature == OPTIONAL_FEATURE_REMOVE_AI, &error);

  if (error)
    text = g_strdup (error->message);

  g_clear_error (&error);

  return text;
}

static void
start_work (gint i,
            Work work)
{
  gboolean busy;

  current          = i;
  fraction         = 0.0;
  features[i].work = work;
  g_clear_pointer (&features[i].error, g_free);

  if (features[i].plug_in)
    {
      run = gimp_ai_run_new (the_gimp, NULL, FEATURES_PROCEDURE,
                             run_set_argument, run_set_progress, run_finished,
                             NULL);
      features_update ();
      return;
    }

  if (work == WORK_REMOVING)
    {
      gchar *error = remove_now (i);

      work_ended (error);
      g_free (error);
      return;
    }

  /*  the feature itself also asks and downloads  */
  busy = (i == OPTIONAL_FEATURE_SELECT_SUBJECT ? select_subject_is_busy () :
                                                 remove_object_is_busy ());
  if (busy)
    {
      work_ended (_("It is in use at the moment."));
    }
  else
    {
      GTask *task;

      g_atomic_int_set (&megabytes, 0);

      download = g_cancellable_new ();
      poll_id  = g_timeout_add (POLL_INTERVAL, poll_progress, NULL);

      task = g_task_new (NULL, download, download_done, NULL);
      g_task_set_task_data (task, GINT_TO_POINTER (i), NULL);
      g_task_run_in_thread (task, download_thread);
      g_object_unref (task);

      features_update ();
    }
}

static void
features_next (void)
{
  gint i;

  if (current >= 0)
    return;

  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    if (features[i].work == WORK_WAITING)
      {
        start_work (i, WORK_INSTALLING);
        return;
      }
}


/*  the list  */

static gchar *
format_size (gint size)
{
  if (size >= 1000)
    return g_strdup_printf (_("%.1f GB"), size / 1000.0);

  return g_strdup_printf (_("%d MB"), size);
}

static gint
list_get_total (List *list)
{
  gint total = 0;
  gint i;

  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    if (gtk_widget_get_visible (list->checks[i])   &&
        gtk_widget_get_sensitive (list->checks[i]) &&
        gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (list->checks[i])))
      total += features[i].needed;

  return total;
}

static void
list_update_row (List *list,
                 gint  i)
{
  Feature  *feature = &features[i];
  gboolean  ready   = feature->known && feature->needed == 0;
  gboolean  idle    = (feature->work == WORK_NONE);
  gchar    *size;
  gchar    *text;

  if (feature->known && ! feature->available)
    {
      gtk_widget_hide (list->checks[i]);
      gtk_widget_hide (list->names[i]);
      gtk_widget_hide (list->states[i]);
      gtk_widget_hide (list->removes[i]);
      return;
    }

  /*  a check mark is what will be installed. Not for what is there already  */
  gtk_widget_set_sensitive (list->checks[i],
                            feature->known && ! ready && idle);
  if (ready || ! idle)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (list->checks[i]), FALSE);

  if (feature->error)
    text = g_strdup (feature->error);
  else if (feature->model && *feature->model)
    text = g_strdup_printf ("%s (%s)", gettext (feature->text), feature->model);
  else
    text = g_strdup (gettext (feature->text));

  gtk_label_set_text (GTK_LABEL (list->texts[i]), text);
  g_free (text);

  size = format_size (feature->needed);

  if (feature->work == WORK_WAITING)
    text = g_strdup (_("Waiting"));
  else if (feature->work == WORK_INSTALLING)
    text = g_strdup_printf (_("%d%% of %s"), (gint) (fraction * 100.0), size);
  else if (feature->work == WORK_REMOVING)
    text = g_strdup (_("Uninstalling"));
  else if (! feature->known)
    text = g_strdup (_("Looking..."));
  else if (ready && feature->installed == 0)
    text = g_strdup (_("Ready, from another program"));
  else if (ready)
    text = g_strdup (_("Installed"));
  else
    text = g_strdup (size);

  gtk_label_set_text (GTK_LABEL (list->states[i]), text);
  g_free (text);
  g_free (size);

  /*  what is there of a download that was stopped can be deleted as well  */
  gtk_widget_set_visible (list->removes[i], feature->installed > 0 && idle);
  gtk_widget_set_sensitive (list->removes[i], current < 0);
}

static void
list_update (List *list)
{
  gint      total;
  gint      n_open    = 0;
  gint      n_checked = 0;
  gboolean  working   = (current >= 0);
  gboolean  space     = TRUE;
  gchar    *text;
  gint      i;

  list->updating = TRUE;

  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    {
      list_update_row (list, i);

      if (gtk_widget_get_visible (list->checks[i]) &&
          gtk_widget_get_sensitive (list->checks[i]))
        {
          n_open++;

          if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (list->checks[i])))
            n_checked++;
        }
    }

  gtk_widget_set_sensitive (list->all, n_open > 0);
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (list->all),
                                n_open > 0 && n_checked == n_open);

  total = list_get_total (list);

  if (total > 0)
    {
      gchar *size = format_size (total);

      space = (get_free_space () >= (gint64) total + SPARE_MEGABYTES);
      text  = g_strdup_printf (_("Download and Install (%s)"), size);
      g_free (size);
    }
  else
    {
      text = g_strdup (_("Download and Install"));
    }

  gtk_button_set_label (GTK_BUTTON (list->install), text);
  g_free (text);

  gtk_widget_set_sensitive (list->install, total > 0 && space);

  gtk_label_set_text (GTK_LABEL (list->hint),
                      ! space ?
                      _("There is not enough free disk space for all of these.") :
                      working && features[current].work == WORK_INSTALLING ?
                      _("You can close this window, the download goes on. If "
                        "it is stopped, it continues from there the next time.") :
                      _("They run on this computer, your pictures are not "
                        "uploaded. This list is also in Edit > Optional "
                        "Features."));

  gtk_widget_set_visible (list->bar, working);
  gtk_widget_set_visible (list->stop,
                          working && features[current].work == WORK_INSTALLING);

  if (working)
    {
      text = g_strdup_printf ("%s: %s", gettext (features[current].title),
                              gtk_label_get_text (GTK_LABEL (list->states[current])));
      gtk_progress_bar_set_text (GTK_PROGRESS_BAR (list->bar), text);
      gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (list->bar), fraction);
      g_free (text);
    }

  list->updating = FALSE;
}

static void
features_update (void)
{
  g_list_foreach (lists, (GFunc) list_update, NULL);
}

static void
list_check_toggled (GtkWidget *button,
                    List      *list)
{
  if (! list->updating)
    list_update (list);
}

/*  Not a part of the check box: it must be easy to read, also without one  */
static gboolean
list_name_clicked (GtkWidget *name,
                   GdkEvent  *event,
                   GtkWidget *check)
{
  if (gtk_widget_get_sensitive (check))
    gtk_button_clicked (GTK_BUTTON (check));

  return TRUE;
}

static void
list_all_toggled (GtkToggleButton *button,
                  List            *list)
{
  gboolean active = gtk_toggle_button_get_active (button);
  gint     i;

  if (list->updating)
    return;

  list->updating = TRUE;

  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    if (gtk_widget_get_visible (list->checks[i]) &&
        gtk_widget_get_sensitive (list->checks[i]))
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (list->checks[i]), active);

  list_update (list);
}

static void
list_install_clicked (GtkWidget *button,
                      List      *list)
{
  gint i;

  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    if (gtk_widget_get_visible (list->checks[i])   &&
        gtk_widget_get_sensitive (list->checks[i]) &&
        gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (list->checks[i])))
      {
        features[i].work = WORK_WAITING;
        g_clear_pointer (&features[i].error, g_free);
      }

  features_update ();
  features_next ();
}

/*  All of them, not only the one which is downloaded now  */
static void
list_stop_clicked (GtkWidget *button,
                   List      *list)
{
  gint i;

  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    if (features[i].work == WORK_WAITING)
      features[i].work = WORK_NONE;

  if (download)
    g_cancellable_cancel (download);

  if (run)
    gimp_ai_run_cancel (run);

  features_update ();
}

static void
list_remove_response (GtkWidget *dialog,
                      gint       response,
                      gpointer   data)
{
  gint i = GPOINTER_TO_INT (data);

  gtk_widget_destroy (dialog);

  if (response == RESPONSE_UNINSTALL &&
      current < 0 && features[i].work == WORK_NONE)
    start_work (i, WORK_REMOVING);
}

static void
list_remove_clicked (GtkWidget *button,
                     gpointer   data)
{
  gint       i = GPOINTER_TO_INT (data);
  GtkWidget *dialog;
  gchar     *size;

  dialog = gtk_message_dialog_new (GTK_WINDOW (gtk_widget_get_toplevel (button)),
                                   GTK_DIALOG_MODAL |
                                   GTK_DIALOG_DESTROY_WITH_PARENT,
                                   GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                                   _("Uninstall \"%s\"?"),
                                   gettext (features[i].title));

  size = format_size (features[i].installed);
  gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (dialog),
                                            _("This frees %s. You can download "
                                              "it again at any time."), size);
  g_free (size);

  gtk_dialog_add_buttons (GTK_DIALOG (dialog),
                          _("_Cancel"),    GTK_RESPONSE_CANCEL,
                          _("_Uninstall"), RESPONSE_UNINSTALL,
                          NULL);

  g_signal_connect (dialog, "response",
                    G_CALLBACK (list_remove_response),
                    data);

  gtk_window_present (GTK_WINDOW (dialog));
}

static gboolean
list_look (gpointer data)
{
  List *list = data;

  list->look_id = 0;

  /*  the list may be gone after it  */
  look_at_all ();

  return G_SOURCE_REMOVE;
}

static void
list_map (GtkWidget *box,
          List      *list)
{
  if (! list->look_id)
    list->look_id = g_idle_add_full (G_PRIORITY_LOW, list_look, list, NULL);
}

static void
list_destroy (GtkWidget *box,
              List      *list)
{
  g_clear_handle_id (&list->look_id, g_source_remove);
  lists = g_list_remove (lists, list);
}


/*  public functions  */

GtkWidget *
optional_features_list_new (Gimp *gimp)
{
  List      *list;
  GtkWidget *grid;
  GtkWidget *row;
  gint       i;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  the_gimp = gimp;

  list = g_new0 (List, 1);

  list->box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  g_object_set_data_full (G_OBJECT (list->box), "optional-features", list, g_free);

  /*  above the rows: a small screen may not show what is below them  */
  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (list->box), row, FALSE, FALSE, 0);

  list->all = gtk_check_button_new_with_label (_("All of them"));
  gtk_box_pack_start (GTK_BOX (row), list->all, FALSE, FALSE, 0);

  list->install = gtk_button_new_with_label (_("Download and Install"));
  gtk_style_context_add_class (gtk_widget_get_style_context (list->install),
                               "suggested-action");
  gtk_box_pack_end (GTK_BOX (row), list->install, FALSE, FALSE, 0);
  g_signal_connect (list->install, "clicked",
                    G_CALLBACK (list_install_clicked),
                    list);

  list->stop = gtk_button_new_with_label (_("Stop"));
  gtk_box_pack_end (GTK_BOX (row), list->stop, FALSE, FALSE, 0);
  g_signal_connect (list->stop, "clicked",
                    G_CALLBACK (list_stop_clicked),
                    list);

  list->bar = gtk_progress_bar_new ();
  gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (list->bar), TRUE);
  gtk_box_pack_start (GTK_BOX (list->box), list->bar, FALSE, FALSE, 0);

  grid = gtk_grid_new ();
  gtk_grid_set_column_spacing (GTK_GRID (grid), 12);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 4);
  gtk_box_pack_start (GTK_BOX (list->box), grid, FALSE, FALSE, 0);

  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    {
      GtkWidget     *vbox  = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
      GtkWidget     *title = gtk_label_new (gettext (features[i].title));
      PangoAttrList *attrs = pango_attr_list_new ();

      pango_attr_list_insert (attrs, pango_attr_weight_new (PANGO_WEIGHT_BOLD));
      gtk_label_set_attributes (GTK_LABEL (title), attrs);
      pango_attr_list_unref (attrs);
      gtk_label_set_xalign (GTK_LABEL (title), 0.0);
      gtk_box_pack_start (GTK_BOX (vbox), title, FALSE, FALSE, 0);

      list->texts[i] = gtk_label_new (gettext (features[i].text));
      gtk_label_set_xalign (GTK_LABEL (list->texts[i]), 0.0);
      gtk_label_set_line_wrap (GTK_LABEL (list->texts[i]), TRUE);
      gtk_label_set_width_chars (GTK_LABEL (list->texts[i]), 56);
      gtk_label_set_max_width_chars (GTK_LABEL (list->texts[i]), 56);
      gtk_style_context_add_class (gtk_widget_get_style_context (list->texts[i]),
                                   GTK_STYLE_CLASS_DIM_LABEL);
      gtk_box_pack_start (GTK_BOX (vbox), list->texts[i], FALSE, FALSE, 0);

      list->checks[i] = gtk_check_button_new ();
      atk_object_set_name (gtk_widget_get_accessible (list->checks[i]),
                           gettext (features[i].title));
      gtk_grid_attach (GTK_GRID (grid), list->checks[i], 0, i, 1, 1);

      list->names[i] = gtk_event_box_new ();
      gtk_event_box_set_visible_window (GTK_EVENT_BOX (list->names[i]), FALSE);
      gtk_container_add (GTK_CONTAINER (list->names[i]), vbox);
      gtk_widget_set_hexpand (list->names[i], TRUE);
      gtk_grid_attach (GTK_GRID (grid), list->names[i], 1, i, 1, 1);
      g_signal_connect (list->names[i], "button-press-event",
                        G_CALLBACK (list_name_clicked),
                        list->checks[i]);

      list->states[i] = gtk_label_new (NULL);
      gtk_label_set_xalign (GTK_LABEL (list->states[i]), 1.0);
      gtk_grid_attach (GTK_GRID (grid), list->states[i], 2, i, 1, 1);

      list->removes[i] = gtk_button_new_with_label (_("Uninstall"));
      gtk_widget_set_valign (list->removes[i], GTK_ALIGN_CENTER);
      gtk_grid_attach (GTK_GRID (grid), list->removes[i], 3, i, 1, 1);
      g_signal_connect (list->removes[i], "clicked",
                        G_CALLBACK (list_remove_clicked),
                        GINT_TO_POINTER (i));
    }

  list->hint = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (list->hint), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (list->hint), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (list->hint), 60);
  gtk_style_context_add_class (gtk_widget_get_style_context (list->hint),
                               GTK_STYLE_CLASS_DIM_LABEL);
  gtk_box_pack_start (GTK_BOX (list->box), list->hint, FALSE, FALSE, 0);

  gtk_widget_show_all (list->box);

  g_signal_connect (list->all, "toggled",
                    G_CALLBACK (list_all_toggled),
                    list);
  for (i = 0; i < N_OPTIONAL_FEATURES; i++)
    g_signal_connect (list->checks[i], "toggled",
                      G_CALLBACK (list_check_toggled),
                      list);

  g_signal_connect_after (list->box, "map",
                          G_CALLBACK (list_map),
                          list);
  g_signal_connect (list->box, "destroy",
                    G_CALLBACK (list_destroy),
                    list);

  lists = g_list_prepend (lists, list);
  list_update (list);

  return list->box;
}

GtkWidget *
optional_features_dialog_create (Gimp *gimp)
{
  GtkWidget *dialog;
  GtkWidget *list;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  dialog = gimp_dialog_new (_("Optional Features"),
                            "gimp-optional-features-dialog",
                            NULL, 0,
                            NULL, NULL,

                            _("_Close"), GTK_RESPONSE_CLOSE,

                            NULL);
  gtk_window_set_resizable (GTK_WINDOW (dialog), FALSE);

  g_signal_connect (dialog, "response",
                    G_CALLBACK (gtk_widget_destroy),
                    NULL);

  list = optional_features_list_new (gimp);
  gtk_container_set_border_width (GTK_CONTAINER (list), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                      list, TRUE, TRUE, 0);

  return dialog;
}

gboolean
optional_features_is_working (OptionalFeature feature)
{
  g_return_val_if_fail (feature < N_OPTIONAL_FEATURES, FALSE);

  return features[feature].work != WORK_NONE;
}

gboolean
optional_features_delete_file (const gchar  *path,
                               GError      **error)
{
  /*  what gimp_updater_fetch_file() leaves when it is stopped  */
  static const gchar * const endings[] = { "", ".part", ".part.for" };

  gint i;

  for (i = 0; i < G_N_ELEMENTS (endings); i++)
    {
      gchar *file = g_strconcat (path, endings[i], NULL);

      if (g_unlink (file) != 0 && errno != ENOENT)
        {
          gint saved_errno = errno;

          g_set_error (error, G_FILE_ERROR,
                       g_file_error_from_errno (saved_errno),
                       _("\"%s\" could not be deleted: %s"),
                       gimp_filename_to_utf8 (file), g_strerror (saved_errno));
          g_free (file);
          return FALSE;
        }

      g_free (file);
    }

  return TRUE;
}
