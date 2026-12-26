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

/* gimpdisplayshell-fillbox.c — The box for AI Fill, on the picture: choose the
 *                              area, say what should be there, pick a result.
 *
 * exports: see gimpdisplayshell-fillbox.h
 * related: plug-ins/python/local-ai/ai_fill.py — does the work, and asks for
 *          the model if it is not on this computer yet
 *          gimpdisplayshell-selectionbar.c — says when it has to move
 * rules:   The image, the results and the box itself may go away at any time
 *          while the plug-in works.
 *          RESULT_PARASITE and the names of the arguments are the same in
 *          ai_fill.py.
 *          Only what is typed in takes the keyboard focus, the shortcuts of the
 *          tools need it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai fill box | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"
#include "tools/tools-types.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimpprogress.h"
#include "core/gimptoolinfo.h"

#include "pdb/gimppdb.h"
#include "pdb/gimpprocedure.h"

#include "menus/menus.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpoverlaybox.h"
#include "widgets/gimpoverlayframe.h"
#include "widgets/gimpuimanager.h"

#include "tools/tool_manager.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-fillbox.h"
#include "gimpdisplayshell-selectionbar.h"

#include "gimp-intl.h"


#define FILL_PROCEDURE  "python-fu-ai-fill"
#define RESULT_PARASITE "gimpcraft-ai-fill"

#define PULSE_INTERVAL  150  /* ms */


/*  How to choose the area  */

typedef struct
{
  const gchar *tool;     /*  one of these two  */
  const gchar *action;
  const gchar *icon;
  const gchar *tooltip;
} AreaButton;

static const AreaButton area_buttons[] =
{
  { "gimp-rect-select-tool", NULL, "gimp-tool-rect-select",
    N_("Draw a box. Hold Shift to add another one, Ctrl to take away") },
  { "gimp-free-select-tool", NULL, "gimp-tool-free-select",
    N_("Draw around it. Hold Shift to add more, Ctrl to take away") },
  { "gimp-paint-select-tool", NULL, "gimp-tool-paint-select",
    N_("Paint over it, the edges are found for you. Hold Ctrl to take away") },
  { "gimp-object-select-tool", NULL, "gimp-tool-object-select",
    N_("Click on a person or a thing") },
  { NULL, "select-subject", "gimp-tool-foreground-select",
    N_("The main subject of the picture") },
  { NULL, "select-invert", "gimp-invert",
    N_("Swap inside and outside, for example to fill the background") },
  { NULL, "select-none", "gimp-selection-none",
    N_("Choose the area again") }
};


/*  One run of the plug-in. The plug-in holds the only reference, so that this is
 *  gone when it ends, in whatever way it does.
 */

#define FILL_TYPE_RUN (fill_run_get_type ())
G_DECLARE_FINAL_TYPE (FillRun, fill_run, FILL, RUN, GObject)

typedef struct _FillBox FillBox;

struct _FillRun
{
  GObject   parent_instance;

  FillBox  *box;       /*  NULL when it is closed  */
  gboolean  active;
  gboolean  canceled;
  guint     cancel_id;
  gdouble   value;
};

struct _FillBox
{
  GimpDisplayShell *shell;
  GimpContext      *context;
  GimpImage        *image;

  GtkWidget        *frame;
  GtkWidget        *area[G_N_ELEMENTS (area_buttons)];
  GtkWidget        *hint;
  GtkWidget        *ask;         /*  this row or the next one is shown  */
  GtkWidget        *entry;
  GtkWidget        *count;
  GtkWidget        *generate;
  GtkWidget        *working;
  GtkWidget        *bar;
  GtkWidget        *stop;
  GtkWidget        *results_row;
  GtkWidget        *results_label;
  GtkWidget        *previous;
  GtkWidget        *next;
  GtkWidget        *keep;

  FillRun          *run;         /*  no reference  */
  guint             pulse_id;
  guint             finished_id;
  gchar            *error;       /*  shown until something is changed  */

  GList            *results;     /*  references to layers, the first on top  */
  gboolean          kept;        /*  one of them was chosen                  */
  GimpLayer        *hidden;      /*  shown again if there is nothing new     */
  gint              last_id;     /*  results have larger ones                */
  GeglBuffer       *area_filled; /*  the selection of the results            */
};


static void   fill_box_update   (FillBox *box);
static void   fill_box_finished (FillBox *box);


/*  the progress of the plug-in  */

static GimpProgress *
fill_run_start (GimpProgress *progress,
                gboolean      cancellable,
                const gchar  *message)
{
  FillRun *run = FILL_RUN (progress);

  if (run->active)
    return NULL;

  run->active = TRUE;
  run->value  = 0.0;

  return progress;
}

static void
fill_run_end (GimpProgress *progress)
{
  FILL_RUN (progress)->active = FALSE;
}

static gboolean
fill_run_is_active (GimpProgress *progress)
{
  return FILL_RUN (progress)->active;
}

static void
fill_run_set_text (GimpProgress *progress,
                   const gchar  *message)
{
}

static void
fill_run_set_value (GimpProgress *progress,
                    gdouble       percentage)
{
  FillRun *run = FILL_RUN (progress);

  run->value = CLAMP (percentage, 0.0, 1.0);

  if (run->box && run->value > 0.0 && run->value < 1.0)
    gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (run->box->bar),
                                   run->value);
}

static gdouble
fill_run_get_value (GimpProgress *progress)
{
  return FILL_RUN (progress)->value;
}

static void
fill_run_pulse (GimpProgress *progress)
{
}

static GBytes *
fill_run_get_window_handle (GimpProgress *progress)
{
  FillRun *run = FILL_RUN (progress);

  /*  for the window which asks for the model  */
  if (run->box)
    return gimp_progress_get_window_handle (GIMP_PROGRESS (run->box->shell->display));

  return NULL;
}

static gboolean
fill_run_message (GimpProgress        *progress,
                  Gimp                *gimp,
                  GimpMessageSeverity  severity,
                  const gchar         *domain,
                  const gchar         *message)
{
  FillRun     *run = FILL_RUN (progress);
  const gchar *text;

  if (! run->box)
    return run->canceled;

  /*  the first line only says that the procedure failed  */
  text = strchr (message, '\n');
  text = (text && text[1]) ? text + 1 : message;

  g_free (run->box->error);
  run->box->error = g_strdup (text);

  return TRUE;
}

static void
fill_run_progress_iface_init (GimpProgressInterface *iface)
{
  iface->start             = fill_run_start;
  iface->end               = fill_run_end;
  iface->is_active         = fill_run_is_active;
  iface->set_text          = fill_run_set_text;
  iface->set_value         = fill_run_set_value;
  iface->get_value         = fill_run_get_value;
  iface->pulse             = fill_run_pulse;
  iface->get_window_handle = fill_run_get_window_handle;
  iface->message           = fill_run_message;
}

G_DEFINE_TYPE_WITH_CODE (FillRun, fill_run, G_TYPE_OBJECT,
                         G_IMPLEMENT_INTERFACE (GIMP_TYPE_PROGRESS,
                                                fill_run_progress_iface_init))

static gboolean
fill_run_finished_idle (gpointer data)
{
  FillBox *box = data;

  box->finished_id = 0;
  fill_box_finished (box);

  return G_SOURCE_REMOVE;
}

static void
fill_run_finalize (GObject *object)
{
  FillRun *run = FILL_RUN (object);

  g_clear_handle_id (&run->cancel_id, g_source_remove);

  if (run->box)
    {
      run->box->run         = NULL;
      run->box->finished_id = g_idle_add (fill_run_finished_idle, run->box);
    }

  G_OBJECT_CLASS (fill_run_parent_class)->finalize (object);
}

static void
fill_run_class_init (FillRunClass *klass)
{
  G_OBJECT_CLASS (klass)->finalize = fill_run_finalize;
}

static void
fill_run_init (FillRun *run)
{
}

/*  The plug-in only listens after it has started its progress  */
static gboolean
fill_run_cancel_timeout (gpointer data)
{
  FillRun *run = data;

  if (! run->active)
    return G_SOURCE_CONTINUE;

  run->cancel_id = 0;
  gimp_progress_cancel (GIMP_PROGRESS (run));

  return G_SOURCE_REMOVE;
}

static void
fill_run_cancel (FillRun *run)
{
  if (run->canceled)
    return;

  run->canceled = TRUE;

  if (run->active)
    gimp_progress_cancel (GIMP_PROGRESS (run));
  else
    run->cancel_id = g_timeout_add (PULSE_INTERVAL,
                                    fill_run_cancel_timeout, run);
}


/*  the results  */

static GList *
fill_box_get_results (FillBox *box)
{
  GList *results = NULL;
  GList *iter;

  /*  they are gone while their fill is undone, or if they were deleted  */
  for (iter = box->results; iter; iter = g_list_next (iter))
    if (gimp_item_is_attached (iter->data))
      results = g_list_prepend (results, iter->data);

  return g_list_reverse (results);
}

static GimpLayer *
fill_box_get_visible_result (GList *results)
{
  for (; results; results = g_list_next (results))
    if (gimp_item_get_visible (results->data))
      return results->data;

  return NULL;
}

static void
fill_box_select_layer (FillBox   *box,
                       GimpLayer *layer)
{
  GList *layers = g_list_prepend (NULL, layer);

  gimp_image_set_selected_layers (box->image, layers);
  g_list_free (layers);
}

static void
fill_box_show_result (FillBox *box,
                      gint     step)
{
  GList     *results = fill_box_get_results (box);
  gint       n       = g_list_length (results);
  GimpLayer *old     = fill_box_get_visible_result (results);
  GimpLayer *new;
  GList     *iter;

  if (n == 0)
    return;

  new = g_list_nth_data (results,
                         old ? (g_list_index (results, old) + step + n) % n : 0);

  gimp_image_undo_group_start (box->image, GIMP_UNDO_GROUP_ITEM_VISIBILITY,
                               C_("undo-type", "Show another result"));

  for (iter = results; iter; iter = g_list_next (iter))
    if (gimp_item_get_visible (iter->data) != (iter->data == new))
      gimp_item_set_visible (iter->data, iter->data == new, TRUE);

  gimp_image_undo_group_end (box->image);

  fill_box_select_layer (box, new);
  gimp_image_flush (box->image);

  g_list_free (results);
  fill_box_update (box);
}

/*  Deletes them all, except for this one  */
static void
fill_box_end_results (FillBox   *box,
                      GimpLayer *keep)
{
  GList *results = fill_box_get_results (box);
  GList *iter;

  gimp_image_undo_group_start (box->image, GIMP_UNDO_GROUP_IMAGE_ITEM_REMOVE,
                               keep ? C_("undo-type", "Keep one result") :
                                      C_("undo-type", "Discard the results"));

  for (iter = results; iter; iter = g_list_next (iter))
    if (iter->data != keep)
      gimp_image_remove_layer (box->image, iter->data, TRUE, NULL);

  gimp_image_undo_group_end (box->image);

  if (keep)
    fill_box_select_layer (box, keep);

  gimp_image_flush (box->image);

  /*  they stay in the list, because this can be undone  */
  box->kept = (keep != NULL);

  g_list_free (results);
  fill_box_update (box);
}

static void
fill_box_previous_clicked (GtkWidget *button,
                           FillBox   *box)
{
  fill_box_show_result (box, -1);
}

static void
fill_box_next_clicked (GtkWidget *button,
                       FillBox   *box)
{
  fill_box_show_result (box, 1);
}

static void
fill_box_keep_clicked (GtkWidget *button,
                       FillBox   *box)
{
  GList     *results = fill_box_get_results (box);
  GimpLayer *keep    = fill_box_get_visible_result (results);

  g_list_free (results);

  if (keep)
    fill_box_end_results (box, keep);
}

static void
fill_box_discard_clicked (GtkWidget *button,
                          FillBox   *box)
{
  fill_box_end_results (box, NULL);
}


/*  the fill  */

/*  "mask-changed" comes too often to rely on it, for example when a plug-in
 *  duplicates the image
 */
static gboolean
fill_box_is_same_area (FillBox *box)
{
  GeglBuffer          *area   = gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_mask (box->image)));
  const GeglRectangle *extent = gegl_buffer_get_extent (area);
  GeglBufferIterator  *iter;
  gboolean             same   = TRUE;

  if (! box->area_filled ||
      ! gegl_rectangle_equal (extent, gegl_buffer_get_extent (box->area_filled)))
    return FALSE;

  iter = gegl_buffer_iterator_new (area, extent, 0, babl_format ("Y u8"),
                                   GEGL_ACCESS_READ, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter, box->area_filled, extent, 0,
                            babl_format ("Y u8"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      if (memcmp (iter->items[0].data, iter->items[1].data, iter->length))
        {
          same = FALSE;
          gegl_buffer_iterator_stop (iter);
          break;
        }
    }

  return same;
}

static GimpValueArray *
fill_box_get_arguments (FillBox       *box,
                        GimpProcedure *procedure,
                        const gchar   *window)
{
  GimpValueArray *args = gimp_procedure_get_arguments (procedure);
  gint            i;

  for (i = 0; i < procedure->num_args; i++)
    {
      const gchar *name  = g_param_spec_get_name (procedure->args[i]);
      GValue      *value = gimp_value_array_index (args, i);

      if (! strcmp (name, "run-mode"))
        g_value_set_enum (value, GIMP_RUN_NONINTERACTIVE);
      else if (! strcmp (name, "image"))
        g_value_set_object (value, box->image);
      else if (! strcmp (name, "prompt"))
        g_value_set_string (value, gtk_entry_get_text (GTK_ENTRY (box->entry)));
      else if (! strcmp (name, "variations"))
        g_value_set_int (value, gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (box->count)));
      else if (! strcmp (name, "window"))
        g_value_set_string (value, window);
      else if (GIMP_VALUE_HOLDS_CORE_OBJECT_ARRAY (value))
        {
          GObject *none[] = { NULL };

          g_value_set_boxed (value, none);
        }
    }

  return args;
}

static gboolean
fill_box_pulse (gpointer data)
{
  FillBox *box = data;

  /*  nobody knows how long it takes to load the model, or what comes after
   *  the last step
   */
  if (box->run && (box->run->value <= 0.0 || box->run->value >= 1.0))
    gtk_progress_bar_pulse (GTK_PROGRESS_BAR (box->bar));

  return G_SOURCE_CONTINUE;
}

/*  @window: "ask" to only ask for the model if it is needed, "model" to only
 *           choose one, see ai_fill.py
 */
static void
fill_box_run (FillBox     *box,
              const gchar *window)
{
  Gimp           *gimp = box->shell->display->gimp;
  GimpProcedure  *procedure;
  GimpValueArray *args;
  FillRun        *run;
  GError         *error = NULL;

  g_clear_pointer (&box->error, g_free);

  procedure = gimp_pdb_lookup_procedure (gimp->pdb, FILL_PROCEDURE);

  if (! procedure)
    {
      box->error = g_strdup (_("AI Fill is not installed. It needs the "
                               "Python plug-ins of GIMPCraft."));
      fill_box_update (box);
      return;
    }

  run      = g_object_new (FILL_TYPE_RUN, NULL);
  run->box = box;
  box->run = run;

  gtk_widget_set_sensitive (box->stop, TRUE);
  gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), 0.0);
  box->pulse_id = g_timeout_add (PULSE_INTERVAL, fill_box_pulse, box);
  fill_box_update (box);

  args = fill_box_get_arguments (box, procedure, window);
  gimp_procedure_execute_async (procedure, gimp,
                                gimp_get_user_context (gimp),
                                GIMP_PROGRESS (run), args,
                                box->shell->display, &error);
  gimp_value_array_unref (args);

  if (error)
    {
      g_free (box->error);
      box->error = g_strdup (error->message);
      g_error_free (error);
    }

  /*  if it could not be started, this ends it  */
  g_object_unref (run);
}

static void
fill_box_generate (GtkWidget *widget,
                   FillBox   *box)
{
  GList *results;
  GList *iter;

  if (box->run || box->finished_id)
    return;

  /*  such as a line around something which is not closed yet  */
  tool_manager_control_active (box->shell->display->gimp,
                               GIMP_TOOL_ACTION_COMMIT,
                               box->shell->display);

  if (gimp_channel_is_empty (gimp_image_get_mask (box->image)))
    {
      fill_box_update (box);
      return;
    }

  /*  More for the same area are added to the results. For another one the
   *  results stay as they are.
   */
  results = fill_box_get_results (box);

  /*  what was kept belongs to the picture now  */
  if (box->kept && ! g_list_nth (results, 1))
    g_clear_list (&box->results, g_object_unref);

  g_list_free (results);
  box->kept = FALSE;

  if (! fill_box_is_same_area (box))
    {
      g_clear_list (&box->results, g_object_unref);

      g_clear_object (&box->area_filled);
      box->area_filled =
        gegl_buffer_dup (gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_mask (box->image))));
    }

  results = fill_box_get_results (box);

  /*  the AI would continue what it sees  */
  g_set_object (&box->hidden, fill_box_get_visible_result (results));
  if (box->hidden)
    {
      gimp_item_set_visible (GIMP_ITEM (box->hidden), FALSE, TRUE);
      gimp_image_flush (box->image);
    }

  g_list_free (results);

  box->last_id = 0;
  for (iter = gimp_image_get_layer_iter (box->image);
       iter;
       iter = g_list_next (iter))
    box->last_id = MAX (box->last_id, gimp_item_get_id (iter->data));

  fill_box_run (box, "ask");
}

/*  In whatever way: it may also be canceled, or have crashed  */
static void
fill_box_finished (FillBox *box)
{
  GList *found = NULL;
  GList *iter;

  g_clear_handle_id (&box->pulse_id, g_source_remove);

  for (iter = gimp_image_get_layer_iter (box->image);
       iter && box->last_id;
       iter = g_list_next (iter))
    {
      if (gimp_item_get_id (iter->data) > box->last_id &&
          gimp_item_parasite_find (iter->data, RESULT_PARASITE))
        found = g_list_prepend (found, g_object_ref (iter->data));
    }

  box->last_id = 0;

  if (found)
    {
      box->results = g_list_concat (g_list_reverse (found), box->results);
    }
  else if (box->hidden && gimp_item_is_attached (GIMP_ITEM (box->hidden)))
    {
      gimp_item_set_visible (GIMP_ITEM (box->hidden), TRUE, TRUE);
      gimp_image_flush (box->image);
    }

  g_clear_object (&box->hidden);

  fill_box_update (box);
}

static void
fill_box_stop_clicked (GtkWidget *button,
                       FillBox   *box)
{
  if (box->run)
    fill_run_cancel (box->run);

  gtk_widget_set_sensitive (button, FALSE);
}

static void
fill_box_model_clicked (GtkWidget *button,
                        FillBox   *box)
{
  if (! box->run && ! box->finished_id)
    fill_box_run (box, "model");
}


/*  the area  */

static void
fill_box_area_clicked (GtkWidget *button,
                       FillBox   *box)
{
  const AreaButton *item    = g_object_get_data (G_OBJECT (button), "area");
  GimpDisplay      *display = box->shell->display;

  /*  the actions work on the active display  */
  gimp_context_set_display (box->context, display);

  if (item->action)
    {
      gimp_ui_manager_activate_action (menus_get_image_manager_singleton (display->gimp),
                                       "select", item->action);
    }
  else
    {
      gimp_context_set_tool (box->context,
                             gimp_get_tool_info (display->gimp, item->tool));

      /*  a click on the one in use switches it off  */
      fill_box_update (box);
    }

  gtk_widget_grab_focus (box->shell->canvas);
}

static void
fill_box_mask_changed (GimpImage *image,
                       FillBox   *box)
{
  if (! box->run)
    g_clear_pointer (&box->error, g_free);

  fill_box_update (box);
}

static void
fill_box_undo_event (GimpImage     *image,
                     GimpUndoEvent  event,
                     GimpUndo      *undo,
                     FillBox       *box)
{
  if (box->results)
    fill_box_update (box);
}


/*  the box  */

static void
fill_box_update (FillBox *box)
{
  GimpToolInfo *tool    = gimp_context_get_tool (box->context);
  GList        *results = fill_box_get_results (box);
  gint          n       = g_list_length (results);
  gboolean      working = (box->run != NULL);
  gboolean      empty   = gimp_channel_is_empty (gimp_image_get_mask (box->image));
  const gchar  *hint;
  gint          i;

  for (i = 0; i < G_N_ELEMENTS (area_buttons); i++)
    {
      if (box->area[i] && area_buttons[i].tool)
        {
          g_signal_handlers_block_by_func (box->area[i],
                                           fill_box_area_clicked, box);
          gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->area[i]),
                                        tool &&
                                        ! strcmp (gimp_object_get_name (tool),
                                                  area_buttons[i].tool));
          g_signal_handlers_unblock_by_func (box->area[i],
                                             fill_box_area_clicked, box);
        }
    }

  if (box->error)
    hint = box->error;
  else if (working && ! box->last_id)
    hint = _("Choose a model in the window.");
  else if (working)
    hint = _("Only the area you chose changes. It runs on this computer.");
  else if (empty)
    hint = _("Choose one of these, then mark the area to fill.");
  else
    hint = _("Say what should be there, or leave it empty to remove.");

  gtk_label_set_text (GTK_LABEL (box->hint), hint);

  gtk_widget_set_visible (box->ask, ! working);
  gtk_widget_set_visible (box->working, working);
  gtk_widget_set_sensitive (box->generate, ! empty);

  gtk_widget_set_visible (box->results_row,
                          n > (box->kept ? 1 : 0) && ! working);

  if (n > 0)
    {
      GimpLayer *visible = fill_box_get_visible_result (results);
      gchar     *text;

      if (visible)
        text = g_strdup_printf (_("Result %d of %d"),
                                g_list_index (results, visible) + 1, n);
      else
        text = g_strdup (_("The results are hidden"));

      gtk_label_set_text (GTK_LABEL (box->results_label), text);
      g_free (text);

      gtk_widget_set_sensitive (box->previous, n > 1 || ! visible);
      gtk_widget_set_sensitive (box->next,     n > 1 || ! visible);
      gtk_widget_set_sensitive (box->keep,     visible != NULL);
    }

  g_list_free (results);

  /*  it may have another size now  */
  gimp_display_shell_selection_bar_update (box->shell);
}

static gboolean
fill_box_key_press (GtkWidget   *widget,
                    GdkEventKey *event,
                    FillBox     *box)
{
  if (event->keyval != GDK_KEY_Escape)
    return FALSE;

  gimp_display_shell_fill_box_close (box->shell);

  return TRUE;
}

static void
fill_box_close_clicked (GtkWidget *button,
                        FillBox   *box)
{
  gimp_display_shell_fill_box_close (box->shell);
}

static GtkWidget *
fill_box_add_button (FillBox     *box,
                     GtkWidget   *row,
                     GtkWidget   *button,
                     const gchar *icon,
                     const gchar *tooltip,
                     GCallback    callback)
{
  if (icon)
    gtk_button_set_image (GTK_BUTTON (button),
                          gtk_image_new_from_icon_name (icon,
                                                        GTK_ICON_SIZE_MENU));

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_focus_on_click (button, FALSE);

  if (tooltip)
    gimp_help_set_help_data (button, tooltip, NULL);

  g_signal_connect (button, "clicked", callback, box);

  gtk_box_pack_start (GTK_BOX (row), button, FALSE, FALSE, 0);
  gtk_widget_show (button);

  return button;
}

static GtkWidget *
fill_box_add_row (GtkWidget *parent)
{
  GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);

  gtk_box_pack_start (GTK_BOX (parent), row, FALSE, FALSE, 0);
  gtk_widget_show (row);

  return row;
}

static void
fill_box_create_area (FillBox   *box,
                      GtkWidget *row)
{
  Gimp      *gimp = box->shell->display->gimp;
  GtkWidget *button;
  gint       i;

  for (i = 0; i < G_N_ELEMENTS (area_buttons); i++)
    {
      const AreaButton *item   = &area_buttons[i];
      GimpAction       *action = NULL;

      /*  not all of them are in every build  */
      if (item->tool && ! gimp_get_tool_info (gimp, item->tool))
        continue;

      if (item->action)
        {
          action = gimp_ui_manager_find_action (menus_get_image_manager_singleton (gimp),
                                                "select", item->action);
          if (! action)
            continue;
        }

      button = item->tool ? gtk_toggle_button_new () : gtk_button_new ();
      g_object_set_data (G_OBJECT (button), "area", (gpointer) item);

      box->area[i] = fill_box_add_button (box, row, button,
                                          item->icon, gettext (item->tooltip),
                                          G_CALLBACK (fill_box_area_clicked));

      if (action)
        g_object_bind_property (action, "sensitive",
                                button, "sensitive",
                                G_BINDING_SYNC_CREATE);
    }

  button = fill_box_add_button (box, row, gtk_button_new (),
                                GIMP_ICON_CLOSE, _("Close"),
                                G_CALLBACK (fill_box_close_clicked));
  gtk_box_set_child_packing (GTK_BOX (row), button,
                             FALSE, FALSE, 0, GTK_PACK_END);
}

static void
fill_box_create (FillBox *box)
{
  GtkWidget *vbox;
  GtkWidget *row;

  box->frame = gimp_overlay_frame_new ();
  gtk_container_set_border_width (GTK_CONTAINER (box->frame), 6);
  gtk_style_context_add_class (gtk_widget_get_style_context (box->frame),
                               "fill-box");
  g_signal_connect (box->frame, "key-press-event",
                    G_CALLBACK (fill_box_key_press),
                    box);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_container_add (GTK_CONTAINER (box->frame), vbox);
  gtk_widget_show (vbox);

  fill_box_create_area (box, fill_box_add_row (vbox));

  box->hint = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (box->hint), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (box->hint), TRUE);
  gtk_label_set_width_chars (GTK_LABEL (box->hint), 56);
  gtk_label_set_max_width_chars (GTK_LABEL (box->hint), 56);
  gtk_box_pack_start (GTK_BOX (vbox), box->hint, FALSE, FALSE, 0);
  gtk_widget_show (box->hint);

  /*  what should be there  */
  box->ask = row = fill_box_add_row (vbox);

  box->entry = gtk_entry_new ();
  gtk_entry_set_placeholder_text (GTK_ENTRY (box->entry),
                                  _("What should be there?"));
  gtk_box_pack_start (GTK_BOX (row), box->entry, TRUE, TRUE, 0);
  gtk_widget_show (box->entry);
  g_signal_connect (box->entry, "activate",
                    G_CALLBACK (fill_box_generate),
                    box);

  box->count = gtk_spin_button_new_with_range (1, 4, 1);
  gtk_spin_button_set_value (GTK_SPIN_BUTTON (box->count), 3);
  gimp_help_set_help_data (box->count,
                           _("How many results to choose from. Fewer are "
                             "faster"), NULL);
  gtk_box_pack_start (GTK_BOX (row), box->count, FALSE, FALSE, 0);
  gtk_widget_show (box->count);

  fill_box_add_button (box, row, gtk_button_new (),
                       GIMP_ICON_PREFERENCES_SYSTEM,
                       _("Choose or download the AI model"),
                       G_CALLBACK (fill_box_model_clicked));

  box->generate = fill_box_add_button (box, row,
                                       gtk_button_new_with_label (_("Generate")),
                                       NULL, NULL,
                                       G_CALLBACK (fill_box_generate));
  gtk_button_set_relief (GTK_BUTTON (box->generate), GTK_RELIEF_NORMAL);

  /*  while it works  */
  box->working = row = fill_box_add_row (vbox);

  box->bar = gtk_progress_bar_new ();
  gtk_widget_set_valign (box->bar, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (row), box->bar, TRUE, TRUE, 0);
  gtk_widget_show (box->bar);

  box->stop = fill_box_add_button (box, row,
                                   gtk_button_new_with_label (_("Stop")),
                                   NULL, NULL,
                                   G_CALLBACK (fill_box_stop_clicked));

  /*  what came out  */
  box->results_row = row = fill_box_add_row (vbox);

  box->previous = fill_box_add_button (box, row, gtk_button_new (),
                                       GIMP_ICON_GO_PREVIOUS,
                                       _("Show the result before this one"),
                                       G_CALLBACK (fill_box_previous_clicked));

  box->results_label = gtk_label_new (NULL);
  gtk_box_pack_start (GTK_BOX (row), box->results_label, FALSE, FALSE, 0);
  gtk_widget_show (box->results_label);

  box->next = fill_box_add_button (box, row, gtk_button_new (),
                                   GIMP_ICON_GO_NEXT,
                                   _("Show the next result"),
                                   G_CALLBACK (fill_box_next_clicked));

  box->keep = fill_box_add_button (box, row,
                                   gtk_button_new_with_label (_("Keep This One")),
                                   NULL,
                                   _("Deletes the other results"),
                                   G_CALLBACK (fill_box_keep_clicked));

  fill_box_add_button (box, row,
                       gtk_button_new_with_label (_("Discard")),
                       NULL,
                       _("Deletes all results, the picture is as before"),
                       G_CALLBACK (fill_box_discard_clicked));

  gimp_overlay_box_add_child (GIMP_OVERLAY_BOX (box->shell->canvas),
                              box->frame, 0.0, 0.0);
}

static void
fill_box_free (FillBox *box)
{
  if (box->run)
    {
      box->run->box = NULL;
      fill_run_cancel (box->run);
    }

  g_clear_handle_id (&box->pulse_id, g_source_remove);
  g_clear_handle_id (&box->finished_id, g_source_remove);

  g_signal_handlers_disconnect_by_data (box->image, box);

  gtk_widget_destroy (box->frame);

  g_clear_list (&box->results, g_object_unref);
  g_clear_object (&box->hidden);
  g_clear_object (&box->area_filled);
  g_free (box->error);

  g_free (box);
}


/*  public functions  */

void
gimp_display_shell_fill_box_open (GimpDisplayShell *shell)
{
  FillBox   *box;
  GimpImage *image;

  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  image = gimp_display_get_image (shell->display);

  if (! image)
    return;

  box = shell->fill_box;

  if (! box)
    {
      box = g_new0 (FillBox, 1);

      box->shell   = shell;
      box->context = gimp_get_user_context (shell->display->gimp);
      box->image   = image;

      shell->fill_box = box;

      fill_box_create (box);

      g_signal_connect (image, "mask-changed",
                        G_CALLBACK (fill_box_mask_changed),
                        box);
      g_signal_connect (image, "undo-event",
                        G_CALLBACK (fill_box_undo_event),
                        box);
    }

  fill_box_update (box);
  gtk_widget_show (box->frame);

  /*  without a selection, the next step is on the picture  */
  if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
    gtk_widget_grab_focus (box->entry);
}

void
gimp_display_shell_fill_box_close (GimpDisplayShell *shell)
{
  FillBox  *box;
  gboolean  had_focus;

  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  box = shell->fill_box;

  if (! box)
    return;

  had_focus = (gtk_container_get_focus_child (GTK_CONTAINER (box->frame)) != NULL);

  shell->fill_box = NULL;
  fill_box_free (box);

  if (had_focus)
    gtk_widget_grab_focus (shell->canvas);

  /*  the bar has its place again  */
  gimp_display_shell_selection_bar_update (shell);
}

void
gimp_display_shell_fill_box_place (GimpDisplayShell   *shell,
                                   const GdkRectangle *selection)
{
  const GdkRectangle  view = { 0, 0, shell->disp_width, shell->disp_height };
  FillBox            *box;
  GtkRequisition      size;
  gint                x, y;

  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));
  g_return_if_fail (shell->fill_box != NULL);

  box = shell->fill_box;

  /*  to not be in the way while something is dragged  */
  if (shell->grab_seat)
    {
      gtk_widget_hide (box->frame);
      return;
    }

  /*  hidden widgets have no size  */
  gtk_widget_show (box->frame);
  gtk_widget_get_preferred_size (box->frame, &size, NULL);

  /*  at the bottom if there is no selection, or if it is not in the view  */
  if (! selection ||
      ! gimp_selection_bar_place (selection, view.width, view.height,
                                  size.width, size.height, &x, &y))
    gimp_selection_bar_place (&view, view.width, view.height,
                              size.width, size.height, &x, &y);

  gimp_overlay_box_set_child_position (GIMP_OVERLAY_BOX (shell->canvas),
                                       box->frame, x, y);
}
