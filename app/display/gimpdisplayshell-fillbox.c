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
 *          gimpairun.c, gimpairesults.c — also for AI Reimagine
 *          app/core/gimpaicommand.c — what needs no AI, like "remove this"
 * rules:   The image, the results and the box itself may go away at any time
 *          while the plug-in works.
 *          RESULT_PARASITE and the names of the arguments are the same in
 *          ai_fill.py.
 *          Only what is typed in takes the keyboard focus, the shortcuts of the
 *          tools need it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai fill box | created
 */

#include "config.h"

#include <math.h>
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
#include "core/gimpimage-ai-command.h"
#include "core/gimptoolinfo.h"

#include "menus/menus.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpdnd.h"
#include "widgets/gimpoverlaybox.h"
#include "widgets/gimpoverlayframe.h"
#include "widgets/gimpuimanager.h"

#include "tools/tool_manager.h"

#include "gimpairesults.h"
#include "gimpairun.h"
#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-fillbox.h"
#include "gimpdisplayshell-selectionbar.h"
#include "gimpdisplayshell-tip.h"
#include "gimpeasyphotos.h"
#include "gimpguidance.h"

#include "gimp-intl.h"


#define FILL_PROCEDURE  "python-fu-ai-fill"
#define RESULT_PARASITE "gimpcraft-ai-fill"

/*  as many as in fill_engine.py  */
#define MAX_REFERENCES  2
#define REFERENCE_SIZE  40   /* pixels */

#define PULSE_INTERVAL  150  /* ms */

#define TYPICAL_SECONDS 240.0  /*  for one result, until one was timed  */
#define SLOW_SECONDS    1800.0 /*  the same without a graphics card     */


/*  A picture of what to draw  */

typedef struct
{
  GFile    *file;
  gboolean  temporary;   /*  a copy, to be deleted  */
} Reference;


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
  /*  first, and the one the box starts with: it takes a person without the
   *  neighbors, which a box cannot
   */
  { "gimp-object-select-tool", NULL, "gimp-tool-object-select",
    N_("Click on a person or a thing. Hold Shift to add more, Ctrl to take "
       "away") },
  { "gimp-rect-select-tool", NULL, "gimp-tool-rect-select",
    N_("Draw a box. Hold Shift to add another one, Ctrl to take away") },
  { "gimp-free-select-tool", NULL, "gimp-tool-free-select",
    N_("Draw around it. Hold Shift to add more, Ctrl to take away") },
  { "gimp-paint-select-tool", NULL, "gimp-tool-paint-select",
    N_("Paint over it, the edges are found for you. Hold Ctrl to take away") },
  { NULL, "select-subject", "gimp-tool-foreground-select",
    N_("The main subject of the picture") },
  { NULL, "select-invert", "gimp-invert",
    N_("Swap inside and outside, for example to fill the background") },
  { NULL, "select-none", "gimp-selection-none",
    N_("Choose the area again") }
};


typedef struct
{
  GimpDisplayShell *shell;
  GimpContext      *context;
  GimpImage        *image;

  GtkWidget        *frame;
  GtkWidget        *area[G_N_ELEMENTS (area_buttons)];
  GtkWidget        *hint;
  GtkWidget        *looks;       /*  the row with the next two           */
  GtkWidget        *references;
  GtkWidget        *add;
  GtkWidget        *ask;         /*  this row or the next one is shown  */
  GtkWidget        *entry;
  GtkWidget        *count;
  GtkWidget        *generate;
  GtkWidget        *draw;        /*  instead of a tool of GIMPCraft     */
  GtkWidget        *working;
  GtkWidget        *bar;
  GtkWidget        *stop;

  GimpAiRun        *run;         /*  NULL while nothing is done  */
  gdouble           value;       /*  how far it is               */
  gint64            started;     /*  when the drawing began      */
  gdouble           expected;    /*  seconds, 0 if not drawing   */
  gboolean          choosing;    /*  it only asks for the model  */
  const gchar      *window;      /*  the argument for it         */
  guint             pulse_id;
  gchar            *error;       /*  shown until something is changed  */
  GimpAiCommand     command;     /*  what a tool of GIMPCraft can do   */
  GList            *shown;       /*  of Reference, what it should look like  */

  GimpAiResults    *results;
  GeglBuffer       *area_filled; /*  the selection of the results      */
} FillBox;


static void       fill_box_update    (FillBox *box);
static gboolean   fill_box_has_model (void);
static void       fill_box_parse     (FillBox *box);


/*  the pictures that show what to draw  */

static void
reference_free (Reference *reference)
{
  if (reference->temporary)
    g_file_delete (reference->file, NULL, NULL);

  g_object_unref (reference->file);
  g_free (reference);
}

static void
fill_box_reference_clicked (GtkWidget *button,
                            FillBox   *box)
{
  Reference *reference = g_object_get_data (G_OBJECT (button), "reference");

  if (box->run)
    return;

  box->shown = g_list_remove (box->shown, reference);
  reference_free (reference);

  fill_box_parse (box);
}

static void
fill_box_show_references (FillBox *box)
{
  GList *children = gtk_container_get_children (GTK_CONTAINER (box->references));
  GList *list;

  g_list_free_full (children, (GDestroyNotify) gtk_widget_destroy);

  for (list = box->shown; list; list = g_list_next (list))
    {
      Reference *reference = list->data;
      gchar     *path      = g_file_get_path (reference->file);
      gchar     *name      = g_path_get_basename (path);
      gchar     *tooltip   = g_strdup_printf (_("%s\nClick to take it away"), name);
      gint       scale     = gtk_widget_get_scale_factor (box->frame);
      GdkPixbuf *pixbuf;
      GtkWidget *button    = gtk_button_new ();
      GtkWidget *row       = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
      GtkWidget *image;

      pixbuf = gdk_pixbuf_new_from_file_at_size (path,
                                                 REFERENCE_SIZE * scale,
                                                 REFERENCE_SIZE * scale, NULL);
      if (pixbuf)
        {
          GdkPixbuf       *upright = gdk_pixbuf_apply_embedded_orientation (pixbuf);
          cairo_surface_t *surface = gdk_cairo_surface_create_from_pixbuf (upright, scale,
                                                                           NULL);

          image = gtk_image_new_from_surface (surface);
          cairo_surface_destroy (surface);
          g_object_unref (upright);
          g_object_unref (pixbuf);
        }
      else
        {
          /*  only GIMPCraft itself can open some kinds  */
          image = gtk_label_new (name);
          gtk_label_set_ellipsize (GTK_LABEL (image), PANGO_ELLIPSIZE_MIDDLE);
          gtk_label_set_max_width_chars (GTK_LABEL (image), 14);
        }

      gtk_box_pack_start (GTK_BOX (row), image, FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (row),
                          gtk_image_new_from_icon_name (GIMP_ICON_CLOSE,
                                                        GTK_ICON_SIZE_MENU),
                          FALSE, FALSE, 0);
      gtk_container_add (GTK_CONTAINER (button), row);

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_can_focus (button, FALSE);
      gimp_help_set_help_data (button, tooltip, NULL);
      atk_object_set_name (gtk_widget_get_accessible (button), tooltip);
      g_object_set_data (G_OBJECT (button), "reference", reference);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (fill_box_reference_clicked),
                        box);

      gtk_box_pack_start (GTK_BOX (box->references), button, FALSE, FALSE, 0);
      gtk_widget_show_all (button);

      g_free (tooltip);
      g_free (name);
      g_free (path);
    }
}

/*  Takes the pictures that there is room for  */
static void
fill_box_add_references (FillBox *box,
                         GSList  *files)
{
  gint left_out = 0;

  if (box->run)
    return;

  for (; files; files = g_slist_next (files))
    {
      GFile     *file = NULL;
      GError    *error = NULL;
      Reference *reference;

      if (g_list_length (box->shown) >= MAX_REFERENCES)
        {
          left_out++;
          continue;
        }

      /*  only a file has a path, for the plug-in  */
      if (g_file_is_native (files->data))
        file = gimp_dnd_copy_dropped_file (files->data, &error);

      g_clear_error (&error);

      if (! file)
        continue;

      reference            = g_new0 (Reference, 1);
      reference->file      = file;
      reference->temporary = (file != files->data);

      box->shown = g_list_append (box->shown, reference);
    }

  fill_box_parse (box);

  if (left_out)
    {
      box->error = g_strdup_printf (_("The AI can look at %d pictures at once. "
                                      "Click on one to take it away."),
                                    MAX_REFERENCES);
      fill_box_update (box);
    }
}

/*  @data is the shell, the box may be closed by now  */
static void
fill_box_references_chosen (GSList   *files,
                            gpointer  data)
{
  GimpDisplayShell *shell = data;

  if (shell->fill_box)
    fill_box_add_references (shell->fill_box, files);
}

static void
fill_box_add_clicked (GtkWidget *button,
                      FillBox   *box)
{
  gimp_easy_photos_choose (GTK_WIDGET (box->shell),
                           _("Show the AI a picture of it"),
                           _("Use this picture"), 1, 1,
                           fill_box_references_chosen, box->shell);
}

static gchar *
fill_box_get_references (FillBox *box)
{
  GString *paths = g_string_new (NULL);
  GList   *list;

  for (list = box->shown; list; list = g_list_next (list))
    {
      gchar *path = g_file_get_path (((Reference *) list->data)->file);

      g_string_append_printf (paths, "%s\n", path);
      g_free (path);
    }

  return g_string_free (paths, FALSE);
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

static void
fill_box_set_argument (const gchar *name,
                       GValue      *value,
                       gpointer     data)
{
  FillBox *box = data;

  if (! strcmp (name, "image"))
    {
      g_value_set_object (value, box->image);
    }
  else if (! strcmp (name, "prompt"))
    {
      /*  no words mean "take it away" to the model, in any language  */
      g_value_set_string (value,
                          box->command.type == GIMP_AI_COMMAND_REMOVE ?
                          "" : gtk_entry_get_text (GTK_ENTRY (box->entry)));
    }
  else if (! strcmp (name, "references"))
    {
      g_value_take_string (value, fill_box_get_references (box));
    }
  else if (! strcmp (name, "variations"))
    {
      /*  one to take something away, "Try again" makes another one  */
      g_value_set_int (value,
                       box->command.type == GIMP_AI_COMMAND_REMOVE ?
                       1 : gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (box->count)));
    }
  else if (! strcmp (name, "window"))
    {
      g_value_set_string (value, box->window);
    }
  else if (GIMP_VALUE_HOLDS_CORE_OBJECT_ARRAY (value))
    {
      GObject *none[] = { NULL };

      g_value_set_boxed (value, none);
    }
}

/*  Loading the model takes most of the time and reports nothing, so the bar
 *  goes by how long it took before
 */
static gchar *
fill_box_time_path (void)
{
  return g_build_filename (gimp_directory (), "local-ai", "fill-seconds", NULL);
}

/*  each further result takes less, the model is loaded only once  */
static gdouble
fill_box_work (FillBox *box)
{
  gint count = (box->command.type == GIMP_AI_COMMAND_REMOVE ?
                1 : gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (box->count)));

  /*  measured with FLUX: looking at a picture takes a fifth more  */
  return (0.6 + 0.4 * count) * (1.0 + 0.2 * g_list_length (box->shown));
}

static gdouble
fill_box_expected_time (FillBox *box)
{
  gchar   *path    = fill_box_time_path ();
  gchar   *text    = NULL;
  gdouble  seconds = 0.0;

  if (g_file_get_contents (path, &text, NULL, NULL))
    seconds = g_ascii_strtod (text, NULL);

  if (! (seconds >= 1.0 && seconds <= 6 * 3600.0))
    seconds = gimp_ai_run_is_slow (box->run) ? SLOW_SECONDS : TYPICAL_SECONDS;

  g_free (text);
  g_free (path);

  return seconds * fill_box_work (box);
}

static void
fill_box_remember_time (FillBox *box)
{
  gchar   *path    = fill_box_time_path ();
  gdouble  seconds = ((g_get_monotonic_time () - box->started) /
                      (gdouble) G_USEC_PER_SEC / fill_box_work (box));
  gchar    text[G_ASCII_DTOSTR_BUF_SIZE];

  g_ascii_formatd (text, sizeof (text), "%.0f", seconds);
  g_file_set_contents (path, text, -1, NULL);

  g_free (path);
}

/*  Evenly while it is as long as expected, then slower and slower: it only is
 *  full when the result is there
 */
static void
fill_box_show_progress (FillBox *box)
{
  gdouble  passed = ((g_get_monotonic_time () - box->started) /
                     (gdouble) G_USEC_PER_SEC / box->expected);
  gdouble  shown  = (passed < 0.9 ?
                     passed : 0.9 + 0.09 * (1.0 - exp ((0.9 - passed) * 4.0)));
  gchar   *text;

  /*  The steps of drawing are in the second half. What comes at the very
   *  beginning is only from reading and writing the files. Without a graphics
   *  card, the steps are nearly everything.
   */
  if (gimp_ai_run_is_slow (box->run))
    {
      if (gimp_ai_run_get_minutes (box->run))
        shown = 0.95 * box->value;
      else
        shown = MIN (shown, 0.2);
    }
  else if (passed > 0.1 && box->value > 0.0 && box->value < 1.0)
    shown = MAX (shown, 0.5 + 0.4 * box->value);

  shown = MAX (shown, gtk_progress_bar_get_fraction (GTK_PROGRESS_BAR (box->bar)));

  gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), shown);

  text = g_strdup_printf ("%d%%", (gint) (100.0 * shown));
  gtk_progress_bar_set_text (GTK_PROGRESS_BAR (box->bar), text);
  g_free (text);
}

static void
fill_box_set_progress (gdouble  value,
                       gpointer data)
{
  FillBox *box = data;

  box->value = value;

  /*  Now it begins. Before, there may have been a window with a question.  */
  if (value <= 0.0)
    {
      box->started = g_get_monotonic_time ();
      gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), 0.0);
    }

  if (box->expected > 0.0)
    fill_box_show_progress (box);
  else if (value > 0.0 && value < 1.0)
    gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), value);
}

static gboolean
fill_box_pulse (gpointer data)
{
  FillBox *box = data;

  if (! box->choosing && ! box->error &&
      (gimp_ai_run_is_slow (box->run) || gimp_ai_run_get_minutes (box->run)))
    {
      gchar *hint = gimp_ai_run_get_hint (box->run);

      if (strcmp (hint, gtk_label_get_text (GTK_LABEL (box->hint))))
        gtk_label_set_text (GTK_LABEL (box->hint), hint);

      g_free (hint);
    }

  if (box->expected > 0.0)
    fill_box_show_progress (box);
  else if (box->value <= 0.0 || box->value >= 1.0)
    gtk_progress_bar_pulse (GTK_PROGRESS_BAR (box->bar));

  return G_SOURCE_CONTINUE;
}

/*  In whatever way: it may also be canceled, or have crashed  */
static void
fill_box_finished (const gchar *error,
                   gpointer     data)
{
  FillBox *box = data;

  g_clear_handle_id (&box->pulse_id, g_source_remove);
  g_clear_pointer (&box->run, gimp_ai_run_free);

  g_free (box->error);
  box->error = g_strdup (error);

  gimp_ai_results_end (box->results);

  /*  only a run with a result tells how long one takes  */
  if (box->expected > 0.0 && ! error && gtk_widget_get_sensitive (box->stop) &&
      gimp_ai_results_pending (box->results))
    fill_box_remember_time (box);

  fill_box_update (box);
}

/*  @window: "ask" to only ask for the model if it is needed, "model" to only
 *           choose one, see ai_fill.py
 */
static void
fill_box_run (FillBox     *box,
              const gchar *window)
{
  g_clear_pointer (&box->error, g_free);

  box->window   = window;
  box->choosing = ! strcmp (window, "model");
  box->value    = 0.0;

  gtk_widget_set_sensitive (box->stop, TRUE);
  gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), 0.0);
  gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (box->bar), FALSE);

  /*  without a model it first asks for one, that has a bar of its own  */
  box->expected = 0.0;

  box->pulse_id = g_timeout_add (PULSE_INTERVAL, fill_box_pulse, box);

  box->run = gimp_ai_run_new (box->shell->display->gimp, box->shell->display,
                              FILL_PROCEDURE,
                              fill_box_set_argument,
                              fill_box_set_progress,
                              fill_box_finished,
                              box);

  if (! box->choosing && fill_box_has_model ())
    {
      box->started  = g_get_monotonic_time ();
      box->expected = fill_box_expected_time (box);
      gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (box->bar), TRUE);
    }

  fill_box_update (box);
}

/*  such as a line around something which is not closed yet  */
static void
fill_box_finish_area (FillBox *box)
{
  tool_manager_control_active (box->shell->display->gimp,
                               GIMP_TOOL_ACTION_COMMIT,
                               box->shell->display);
}

static void
fill_box_draw (GtkWidget *widget,
               FillBox   *box)
{
  if (box->run)
    return;

  fill_box_finish_area (box);

  if (gimp_channel_is_empty (gimp_image_get_mask (box->image)))
    {
      fill_box_update (box);
      return;
    }

  /*  More for the same area are added to the results. For another one the
   *  results stay as they are.
   */
  if (! fill_box_is_same_area (box))
    {
      gimp_ai_results_forget (box->results);

      g_clear_object (&box->area_filled);
      box->area_filled =
        gegl_buffer_dup (gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_image_get_mask (box->image))));
    }

  gimp_ai_results_begin (box->results);

  fill_box_run (box, "ask");
}

/*  whether a model was chosen for drawing before, see fill_engine.py  */
static gboolean
fill_box_has_model (void)
{
  gchar    *path = g_build_filename (gimp_directory (), "local-ai", "fill.json",
                                     NULL);
  gboolean  has  = g_file_test (path, G_FILE_TEST_EXISTS);

  g_free (path);

  return has;
}

/*  The quick tools smear something large, such as a person. Who has a model
 *  for drawing gets the background drawn by it instead.
 */
static gboolean
fill_box_draws_removal (FillBox *box)
{
  return (gimp_ai_command_is_large (&box->command, box->image) &&
          fill_box_has_model ());
}

/*  With a tool of GIMPCraft if there is one for it, else the AI draws  */
static void
fill_box_generate (GtkWidget *widget,
                   FillBox   *box)
{
  gchar *message = NULL;

  if (box->run)
    return;

  if (box->command.type == GIMP_AI_COMMAND_NONE)
    {
      fill_box_draw (widget, box);
      return;
    }

  fill_box_finish_area (box);

  if (fill_box_draws_removal (box))
    {
      fill_box_draw (widget, box);
      return;
    }

  /*  this one has a neural network, and shows its own progress  */
  if (gimp_ai_command_is_large (&box->command, box->image))
    {
      gimp_context_set_display (box->context, box->shell->display);
      gimp_ui_manager_activate_action (menus_get_image_manager_singleton (box->shell->display->gimp),
                                       "edit", "edit-remove-object");
      return;
    }

  gimp_set_busy (box->shell->display->gimp);
  gimp_ai_command_run (&box->command, box->image, &message);
  gimp_unset_busy (box->shell->display->gimp);

  /*  the selection may be gone, that is not a reason to forget the message  */
  g_free (box->error);
  box->error = message;

  fill_box_update (box);
}

/*  What is to be done, from the words and the pictures  */
static void
fill_box_parse (FillBox *box)
{
  const gchar *text = gtk_entry_get_text (GTK_ENTRY (box->entry));

  if (box->shown)
    {
      /*  only the AI can look at pictures  */
      box->command.type = GIMP_AI_COMMAND_NONE;
    }
  else if (! gimp_ai_command_parse (text, &box->command))
    {
      gchar *stripped = g_strstrip (g_strdup (text));

      /*  nothing at all means that it should go  */
      if (! *stripped)
        box->command.type = GIMP_AI_COMMAND_REMOVE;

      g_free (stripped);
    }

  g_clear_pointer (&box->error, g_free);
  fill_box_show_references (box);
  fill_box_update (box);
}

static void
fill_box_entry_changed (GtkEntry *entry,
                        FillBox  *box)
{
  fill_box_parse (box);
}

static void
fill_box_stop_clicked (GtkWidget *button,
                       FillBox   *box)
{
  if (box->run)
    gimp_ai_run_cancel (box->run);

  gtk_widget_set_sensitive (button, FALSE);
}

static void
fill_box_model_clicked (GtkWidget *button,
                        FillBox   *box)
{
  if (! box->run)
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

/*  Clicks on things, unless one of the tools for the area is in use already  */
static void
fill_box_choose_area_tool (FillBox *box)
{
  Gimp         *gimp = box->shell->display->gimp;
  GimpToolInfo *tool = gimp_context_get_tool (box->context);
  GimpToolInfo *best = gimp_get_tool_info (gimp, area_buttons[0].tool);
  gint          i;

  for (i = 0; tool && i < G_N_ELEMENTS (area_buttons); i++)
    if (area_buttons[i].tool &&
        ! strcmp (gimp_object_get_name (tool), area_buttons[i].tool))
      return;

  if (! best)
    best = gimp_get_tool_info (gimp, "gimp-rect-select-tool");

  if (best)
    gimp_context_set_tool (box->context, best);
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
fill_box_results_changed (gpointer data)
{
  fill_box_update (data);
}


/*  the box  */

static void
fill_box_update (FillBox *box)
{
  GimpToolInfo *tool    = gimp_context_get_tool (box->context);
  gboolean      working = (box->run != NULL);
  gboolean      empty   = gimp_channel_is_empty (gimp_image_get_mask (box->image));
  gboolean      tool_does_it = (box->command.type != GIMP_AI_COMMAND_NONE);
  gchar        *does    = NULL;
  const gchar  *missing = NULL;
  const gchar  *hint;
  gboolean      removes = (box->command.type == GIMP_AI_COMMAND_REMOVE);
  gboolean      again;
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
  else if (working && box->choosing)
    hint = _("Choose a model in the window.");
  else if (working)
    hint = _("Only the area you chose changes. It runs on this computer.");
  else if (tool_does_it && *gtk_entry_get_text (GTK_ENTRY (box->entry)))
    {
      missing = gimp_ai_command_get_missing (&box->command, box->image);
      hint    = missing;

      if (! hint)
        hint = does = gimp_ai_command_describe (&box->command, box->image);
    }
  else if (empty)
    hint = _("Click on the person or thing on the picture, or choose another way above.");
  else if (box->shown)
    hint = _("The AI draws what your picture shows. Say more if you want, such "
             "as \"this vase, with flowers\".");
  else
    hint = _("Say what should be there or what to change, or leave it empty to "
             "remove.");

  gtk_label_set_text (GTK_LABEL (box->hint), hint);
  g_free (does);

  /*  the AI is still there for who wants something new  */
  again = (removes && ! working && fill_box_draws_removal (box) &&
           gimp_ai_results_pending (box->results) &&
           fill_box_is_same_area (box));
  gtk_button_set_label (GTK_BUTTON (box->generate),
                        again        ? _("Try again") :
                        removes      ? _("Remove") :
                        tool_does_it ? _("Do It") : _("Generate"));
  gtk_widget_set_visible (box->count, ! removes);
  gtk_widget_set_visible (box->draw,
                          tool_does_it && ! fill_box_draws_removal (box));
  gtk_widget_set_sensitive (box->draw, ! empty);

  gtk_widget_set_visible (box->add, g_list_length (box->shown) < MAX_REFERENCES);
  gtk_button_set_label (GTK_BUTTON (box->add),
                        box->shown ?
                        _("Add another one") : _("Add a reference picture"));
  gtk_widget_set_visible (box->looks, ! working);
  gtk_widget_set_visible (box->ask, ! working);
  gtk_widget_set_visible (box->working, working);
  gtk_widget_set_sensitive (box->generate,
                            tool_does_it ?
                            ! gimp_ai_command_get_missing (&box->command, box->image) :
                            ! empty);

  gimp_ai_results_update (box->results, ! working);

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

  button = gimp_guidance_button_new (_("How AI Fill works"),
                                     _("Mark a place, then say what you want.\n\n"
                                       "\342\200\242 \"Remove the switch\", \"make my hair "
                                       "green\", \"brighter\": GIMPCraft has tools for "
                                       "these. They are quick, need no download, and "
                                       "change nothing else.\n"
                                       "\342\200\242 \"A red vase\", \"replace it with a "
                                       "window\": an AI draws it. All of the place you "
                                       "marked is drawn anew, so mark only what may "
                                       "change.\n"
                                       "\342\200\242 Add a reference picture to show the AI "
                                       "what it should look like, or drop one on "
                                       "this box.\n"
                                       "\342\200\242 To remove something, mark its shadow as "
                                       "well.\n\n"
                                       "The AI makes mistakes with letters, hands and "
                                       "faces. Make several results and compare them. "
                                       "Everything runs on this computer."));
  gtk_box_pack_end (GTK_BOX (row), button, FALSE, FALSE, 0);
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

  /*  what it should look like  */
  box->looks = row = fill_box_add_row (vbox);

  box->references = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_pack_start (GTK_BOX (row), box->references, FALSE, FALSE, 0);
  gtk_widget_show (box->references);

  box->add = fill_box_add_button (box, row,
                                  gtk_button_new_with_label (_("Add a reference picture")),
                                  "gimp-image-open",
                                  _("Show the AI what to draw, or how it should "
                                    "look. You can also drop a picture here"),
                                  G_CALLBACK (fill_box_add_clicked));
  gtk_button_set_always_show_image (GTK_BUTTON (box->add), TRUE);
  gtk_button_set_relief (GTK_BUTTON (box->add), GTK_RELIEF_NORMAL);

  /*  what should be there  */
  box->ask = row = fill_box_add_row (vbox);

  box->entry = gtk_entry_new ();
  gtk_entry_set_placeholder_text (GTK_ENTRY (box->entry),
                                  _("\"Remove the switch\", \"a red vase\"..."));
  gtk_box_pack_start (GTK_BOX (row), box->entry, TRUE, TRUE, 0);
  gtk_widget_show (box->entry);
  g_signal_connect (box->entry, "activate",
                    G_CALLBACK (fill_box_generate),
                    box);
  g_signal_connect (box->entry, "changed",
                    G_CALLBACK (fill_box_entry_changed),
                    box);
  box->command.type = GIMP_AI_COMMAND_REMOVE;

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

  box->draw = fill_box_add_button (box, row,
                                   gtk_button_new_with_label (_("Draw with AI")),
                                   NULL,
                                   _("Lets the AI draw it instead. It needs a "
                                     "download the first time"),
                                   G_CALLBACK (fill_box_draw));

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
  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_ai_results_create_row (box->results, FALSE),
                      FALSE, FALSE, 0);

  gimp_overlay_box_add_child (GIMP_OVERLAY_BOX (box->shell->canvas),
                              box->frame, 0.0, 0.0);
}

static void
fill_box_free (FillBox *box)
{
  g_clear_pointer (&box->run, gimp_ai_run_free);
  g_clear_handle_id (&box->pulse_id, g_source_remove);

  g_signal_handlers_disconnect_by_data (box->image, box);

  g_clear_pointer (&box->results, gimp_ai_results_free);
  gtk_widget_destroy (box->frame);

  g_clear_object (&box->area_filled);
  g_free (box->error);
  g_list_free_full (box->shown, (GDestroyNotify) reference_free);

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
      box->results = gimp_ai_results_new (image, RESULT_PARASITE,
                                          fill_box_results_changed, box);

      shell->fill_box = box;

      fill_box_create (box);

      g_signal_connect (image, "mask-changed",
                        G_CALLBACK (fill_box_mask_changed),
                        box);
    }

  gimp_display_shell_tip_hide (shell);

  /*  so that the area can be marked right away. With the tool from before, a
   *  drag on the picture would paint on it, or move it.
   */
  if (gimp_channel_is_empty (gimp_image_get_mask (image)))
    fill_box_choose_area_tool (box);

  fill_box_update (box);
  gtk_widget_show (box->frame);

  /*  without a selection, the next step is on the picture  */
  if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
    gtk_widget_grab_focus (box->entry);
}

gboolean
gimp_display_shell_fill_box_remove (GimpDisplayShell *shell)
{
  GimpAiCommand  command = { 0, };
  GimpImage     *image;
  FillBox       *box;

  g_return_val_if_fail (GIMP_IS_DISPLAY_SHELL (shell), FALSE);

  image        = gimp_display_get_image (shell->display);
  command.type = GIMP_AI_COMMAND_REMOVE;

  if (! image || ! fill_box_has_model () ||
      ! gimp_ai_command_is_large (&command, image))
    return FALSE;

  gimp_display_shell_fill_box_open (shell);
  box = shell->fill_box;

  if (! box->run)
    {
      gtk_entry_set_text (GTK_ENTRY (box->entry), "");
      fill_box_generate (NULL, box);
    }

  return TRUE;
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

gboolean
gimp_display_shell_fill_box_is_at (GimpDisplayShell *shell,
                                   gint              x,
                                   gint              y)
{
  FillBox       *box;
  GtkRequisition size;
  gint           box_x, box_y;

  g_return_val_if_fail (GIMP_IS_DISPLAY_SHELL (shell), FALSE);

  box = shell->fill_box;

  if (! box ||
      ! gtk_widget_translate_coordinates (box->frame, shell->canvas, 0, 0,
                                          &box_x, &box_y))
    return FALSE;

  size.width  = gtk_widget_get_allocated_width  (box->frame);
  size.height = gtk_widget_get_allocated_height (box->frame);

  return (x >= box_x && x < box_x + size.width &&
          y >= box_y && y < box_y + size.height);
}

gboolean
gimp_display_shell_fill_box_drop (GimpDisplayShell *shell,
                                  gint              x,
                                  gint              y,
                                  GList            *uri_list)
{
  GSList *files = NULL;

  if (! gimp_display_shell_fill_box_is_at (shell, x, y))
    return FALSE;

  for (; uri_list; uri_list = g_list_next (uri_list))
    files = g_slist_append (files, g_file_new_for_uri (uri_list->data));

  fill_box_add_references (shell->fill_box, files);
  g_slist_free_full (files, g_object_unref);

  return TRUE;
}
