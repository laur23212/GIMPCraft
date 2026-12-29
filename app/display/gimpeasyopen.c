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
/* gimpeasyopen.c — A click on a big button is answered at once.
 *
 * exports: see gimpeasyopen.h
 * related: app/display/gimpdisplayshell-start.c, app/display/gimpeasypanel.c
 * rules:   A window of a plug-in is another program, which only shows itself
 *          after some seconds. Until then the button spins. The window has come
 *          when the main window loses the focus. While the plug-in runs, it is
 *          not started again.
 * agent:   claude-sonnet-5-6 | anthropic | 2026-12-28 | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "display-types.h"

#include "core/gimp.h"

#include "plug-in/gimpplugin.h"
#include "plug-in/gimppluginmanager.h"
#include "plug-in/gimppluginprocedure.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpprocedureaction.h"

#include "gimpeasyopen.h"

#include "gimp-intl.h"


#define OPEN_CHECK_MS    200
#define OPEN_PATIENCE_MS 60000
#define OPEN_NOTE_MS     2500


typedef struct
{
  GtkWidget     *button;
  GtkWidget     *label;
  GtkWidget     *spinner;
  gchar         *text;       /*  what the button said before            */
  GimpProcedure *procedure;  /*  NULL when only a note is shown         */
  gint           waited;
} Opening;


static gboolean
easy_open_running (GimpProcedure *procedure)
{
  Gimp   *gimp = g_object_get_data (G_OBJECT (procedure), "gimp-easy-open-gimp");
  GSList *list;

  if (! gimp)
    return FALSE;

  for (list = gimp->plug_in_manager->open_plug_ins; list; list = list->next)
    {
      GimpPlugIn *plug_in = list->data;

      if (plug_in->main_proc_frame.procedure == procedure)
        return TRUE;
    }

  return FALSE;
}

static void
easy_open_end (Opening *opening)
{
  if (opening->spinner)
    {
      gtk_widget_destroy (opening->spinner);
      g_object_unref (opening->spinner);
    }

  gtk_label_set_text (GTK_LABEL (opening->label), opening->text);

  if (opening->procedure)
    {
      g_object_set_data (G_OBJECT (opening->procedure),
                         "gimp-easy-opening", NULL);
      g_object_unref (opening->procedure);
    }

  g_object_set_data (G_OBJECT (opening->button), "gimp-easy-open-busy", NULL);

  g_object_unref (opening->button);
  g_object_unref (opening->label);
  g_free (opening->text);
  g_slice_free (Opening, opening);
}

static gboolean
easy_open_check (Opening *opening)
{
  GtkWidget *toplevel = gtk_widget_get_toplevel (opening->button);

  opening->waited += OPEN_CHECK_MS;

  if (opening->waited < OPEN_PATIENCE_MS        &&
      easy_open_running (opening->procedure)    &&
      (! GTK_IS_WINDOW (toplevel) ||
       gtk_window_is_active (GTK_WINDOW (toplevel))))
    return G_SOURCE_CONTINUE;

  easy_open_end (opening);

  return G_SOURCE_REMOVE;
}

static gboolean
easy_open_note_done (Opening *opening)
{
  easy_open_end (opening);

  return G_SOURCE_REMOVE;
}

static Opening *
easy_open_say (GtkWidget   *button,
               GtkWidget   *label,
               const gchar *text)
{
  Opening *opening = g_slice_new0 (Opening);

  opening->button = g_object_ref (button);
  opening->label  = g_object_ref (label);
  opening->text   = g_strdup (gtk_label_get_text (GTK_LABEL (label)));

  gtk_label_set_text (GTK_LABEL (label), text);
  g_object_set_data (G_OBJECT (button), "gimp-easy-open-busy", opening);

  return opening;
}

void
gimp_easy_open (Gimp       *gimp,
                GtkWidget  *button,
                GtkWidget  *text_label,
                GimpAction *action)
{
  GimpProcedure *procedure = NULL;
  Opening       *opening;
  GtkWidget     *row;

  g_return_if_fail (GTK_IS_BUTTON (button));
  g_return_if_fail (GTK_IS_LABEL (text_label));
  g_return_if_fail (GIMP_IS_ACTION (action));

  if (GIMP_IS_PROCEDURE_ACTION (action))
    procedure = GIMP_PROCEDURE_ACTION (action)->procedure;

  /*  what is built in opens at once  */
  if (! GIMP_IS_PLUG_IN_PROCEDURE (procedure))
    {
      gimp_action_activate (action);
      return;
    }

  /*  it has answered already  */
  if (g_object_get_data (G_OBJECT (button), "gimp-easy-open-busy"))
    return;

  g_object_set_data (G_OBJECT (procedure), "gimp-easy-open-gimp", gimp);

  if (easy_open_running (procedure))
    {
      opening = easy_open_say (button, text_label,
                               g_object_get_data (G_OBJECT (procedure),
                                                  "gimp-easy-opening") ?
                               _("Opening, please wait…") :
                               _("It is already open"));

      g_timeout_add (OPEN_NOTE_MS,
                     (GSourceFunc) easy_open_note_done, opening);
      return;
    }

  gimp_action_activate (action);

  /*  it could not be started  */
  if (! easy_open_running (procedure))
    return;

  opening = easy_open_say (button, text_label, _("Opening, please wait…"));

  opening->procedure = g_object_ref (procedure);
  g_object_set_data (G_OBJECT (procedure), "gimp-easy-opening", opening);

  row = gtk_bin_get_child (GTK_BIN (button));

  if (GTK_IS_BOX (row))
    {
      opening->spinner = g_object_ref (gtk_spinner_new ());
      gtk_box_pack_end (GTK_BOX (row), opening->spinner, FALSE, FALSE, 0);
      gtk_spinner_start (GTK_SPINNER (opening->spinner));
      gtk_widget_show (opening->spinner);
    }

  g_timeout_add (OPEN_CHECK_MS, (GSourceFunc) easy_open_check, opening);
}
