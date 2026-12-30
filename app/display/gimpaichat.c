/* GIMP - The GNU Image Manipulation Program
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

/* gimpaichat.c — Shows and hides the chat with the assistant on this computer.
 *
 * exports: see gimpaichat.h
 * related: plug-ins/python/local-ai/local-ai.py — the window, and what it can do
 *          app/actions/edit-actions.c — "edit-ask-qwen", which all buttons follow
 * rules:   Without an assistant there is no button, only the entry in the Filters
 *          menu that offers the download. The plug-in keeps READY_FILE while one
 *          can be used. While its window exists, one of the two procedures below
 *          does too, and says if the window is visible.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | ask qwen | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"

#include "pdb/gimppdb.h"
#include "pdb/gimpprocedure.h"

#include "widgets/gimpaction.h"
#include "widgets/gimphelp-ids.h"
#include "widgets/gimptoggleaction.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimpaichat.h"
#include "gimpairun.h"

#include "gimp-intl.h"


#define ACTION             "edit-ask-qwen"
#define CHAT_PROCEDURE     "python-fu-local-ai"
#define SHOW_PROCEDURE     "python-fu-local-ai-show"
#define HIDE_PROCEDURE     "python-fu-local-ai-hide"
#define FEATURES_PROCEDURE "python-fu-local-ai-features"
#define READY_FILE         "chat-ready"

/*  after the start there is more important work  */
#define LOOK_SECONDS       12
/*  Python and GTK have to start first  */
#define START_SECONDS      20


static GFileMonitor *monitor   = NULL;
static GimpAiRun    *look      = NULL;
static guint         look_id   = 0;
static guint         update_id = 0;
static gint64        started   = 0;


/*  private functions  */

static GimpAction *
find_action (Gimp        *gimp,
             const gchar *name)
{
  GAction *action = g_action_map_lookup_action (G_ACTION_MAP (gimp->app), name);

  return GIMP_IS_ACTION (action) ? GIMP_ACTION (action) : NULL;
}

static gchar *
get_ready_path (void)
{
  return g_build_filename (gimp_directory (), "local-ai", READY_FILE, NULL);
}

static gboolean
is_ready (Gimp *gimp)
{
  gchar    *path;
  gboolean  ready;

  if (! gimp_pdb_lookup_procedure (gimp->pdb, CHAT_PROCEDURE))
    return FALSE;

  path  = get_ready_path ();
  ready = g_file_test (path, G_FILE_TEST_EXISTS);
  g_free (path);

  return ready;
}

static gboolean
update_idle (gpointer data)
{
  Gimp       *gimp   = data;
  GimpAction *action = find_action (gimp, ACTION);
  gboolean    open   = gimp_ai_chat_is_open (gimp);

  update_id = 0;

  if (open)
    started = 0;

  if (action)
    {
      gimp_action_set_visible (action, open || is_ready (gimp));
      gimp_toggle_action_set_active (GIMP_TOGGLE_ACTION (action), open);
    }

  return G_SOURCE_REMOVE;
}

static void
queue_update (Gimp *gimp)
{
  if (! update_id)
    update_id = g_idle_add (update_idle, gimp);
}

/*  The window came, or was shown or hidden  */
static void
procedure_changed (GimpPDB       *pdb,
                   GimpProcedure *procedure,
                   Gimp          *gimp)
{
  const gchar *name = gimp_object_get_name (procedure);

  if (! g_strcmp0 (name, SHOW_PROCEDURE) || ! g_strcmp0 (name, HIDE_PROCEDURE))
    queue_update (gimp);
}

/*  A model was downloaded, or somebody has removed it  */
static void
ready_file_changed (GFileMonitor      *file_monitor,
                    GFile             *file,
                    GFile             *other,
                    GFileMonitorEvent  event,
                    Gimp              *gimp)
{
  queue_update (gimp);
}

static void
look_set_argument (const gchar *name,
                   GValue      *value,
                   gpointer     data)
{
  if (! strcmp (name, "feature"))
    g_value_set_string (value, "chat");
  else if (! strcmp (name, "action"))
    g_value_set_string (value, "status");
}

static void
look_finished (const gchar *error,
               gpointer     data)
{
  g_clear_pointer (&look, gimp_ai_run_free);
}

/*  LM Studio, Ollama or Dafin may have got a model since the last time. The
 *  plug-in writes down what it finds
 */
static gboolean
look_timeout (gpointer data)
{
  Gimp *gimp = data;

  look_id = 0;

  if (gimp_pdb_lookup_procedure (gimp->pdb, FEATURES_PROCEDURE))
    look = gimp_ai_run_new (gimp, NULL, FEATURES_PROCEDURE,
                            look_set_argument, NULL, look_finished, gimp);

  return G_SOURCE_REMOVE;
}

static void
run_procedure (Gimp        *gimp,
               const gchar *name)
{
  GimpContext    *context   = gimp_get_user_context (gimp);
  GimpProcedure  *procedure = gimp_pdb_lookup_procedure (gimp->pdb, name);
  GimpImage      *image     = gimp_context_get_image (context);
  GimpValueArray *args;
  GError         *error = NULL;
  gint            i;

  if (! procedure)
    return;

  args = gimp_procedure_get_arguments (procedure);

  for (i = 0; i < procedure->num_args; i++)
    if (! strcmp (g_param_spec_get_name (procedure->args[i]), "image-id"))
      g_value_set_int (gimp_value_array_index (args, i),
                       image ? gimp_image_get_id (image) : 0);

  gimp_procedure_execute_async (procedure, gimp, context, NULL, args, NULL,
                                &error);
  gimp_value_array_unref (args);

  if (error)
    {
      g_printerr ("%s: %s\n", name, error->message);
      g_error_free (error);
    }
}

static void
button_toggled (GtkToggleButton  *button,
                GimpToggleAction *action)
{
  gboolean active = gtk_toggle_button_get_active (button);

  if (active != gimp_toggle_action_get_active (action))
    gimp_toggle_action_set_active (action, active);
}


/*  public functions  */

void
gimp_ai_chat_init (Gimp *gimp)
{
  gchar *path;
  GFile *file;

  g_return_if_fail (GIMP_IS_GIMP (gimp));

  if (monitor)
    return;

  path    = get_ready_path ();
  file    = g_file_new_for_path (path);
  monitor = g_file_monitor_file (file, G_FILE_MONITOR_NONE, NULL, NULL);

  if (monitor)
    g_signal_connect (monitor, "changed",
                      G_CALLBACK (ready_file_changed), gimp);

  g_object_unref (file);
  g_free (path);

  g_signal_connect (gimp->pdb, "register-procedure",
                    G_CALLBACK (procedure_changed), gimp);
  g_signal_connect (gimp->pdb, "unregister-procedure",
                    G_CALLBACK (procedure_changed), gimp);

  look_id = g_timeout_add_seconds (LOOK_SECONDS, look_timeout, gimp);
  queue_update (gimp);
}

void
gimp_ai_chat_exit (Gimp *gimp)
{
  g_return_if_fail (GIMP_IS_GIMP (gimp));

  g_clear_handle_id (&look_id, g_source_remove);
  g_clear_handle_id (&update_id, g_source_remove);
  g_clear_pointer (&look, gimp_ai_run_free);
  g_clear_object (&monitor);

  g_signal_handlers_disconnect_by_func (gimp->pdb, procedure_changed, gimp);
}

gboolean
gimp_ai_chat_is_open (Gimp *gimp)
{
  g_return_val_if_fail (GIMP_IS_GIMP (gimp), FALSE);

  return gimp_pdb_lookup_procedure (gimp->pdb, HIDE_PROCEDURE) != NULL;
}

void
gimp_ai_chat_set_open (Gimp     *gimp,
                       gboolean  open)
{
  g_return_if_fail (GIMP_IS_GIMP (gimp));

  if (open == gimp_ai_chat_is_open (gimp))
    return;

  if (! open)
    {
      run_procedure (gimp, HIDE_PROCEDURE);
    }
  else if (gimp_pdb_lookup_procedure (gimp->pdb, SHOW_PROCEDURE))
    {
      run_procedure (gimp, SHOW_PROCEDURE);
    }
  else if (! started ||
           g_get_monotonic_time () - started > START_SECONDS * G_USEC_PER_SEC)
    {
      GimpAction *action = find_action (gimp, CHAT_PROCEDURE);

      started = g_get_monotonic_time ();

      if (action)
        gimp_action_activate (action);
    }
}

GtkWidget *
gimp_ai_chat_button_new (Gimp *gimp)
{
  GimpAction *action;
  GtkWidget  *button;
  GtkWidget  *box;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  action = find_action (gimp, ACTION);

  button = gtk_toggle_button_new ();
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "ask-qwen");
  gtk_widget_set_tooltip_text (button,
                               _("Say what should change, also several things at "
                                 "once. An AI on this computer does it with the "
                                 "tools of GIMPCraft"));

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_container_add (GTK_CONTAINER (button), box);
  gtk_box_pack_start (GTK_BOX (box),
                      gtk_image_new_from_icon_name ("gimp-chat",
                                                    GTK_ICON_SIZE_MENU),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), gtk_label_new (_("Ask Qwen")),
                      FALSE, FALSE, 0);
  gtk_widget_show_all (box);

  gtk_widget_set_no_show_all (button, TRUE);

  if (action)
    {
      g_object_bind_property (action, "visible",
                              button, "visible",
                              G_BINDING_SYNC_CREATE);
      g_object_bind_property (action, "active",
                              button, "active",
                              G_BINDING_SYNC_CREATE);
      g_signal_connect_object (button, "toggled",
                               G_CALLBACK (button_toggled), action, 0);
    }

  return button;
}
