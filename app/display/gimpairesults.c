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
/* gimpairesults.c — What an AI has made: compare it, keep one, or none.
 *
 * exports: see gimpairesults.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai reimagine | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"

#include "gimpairesults.h"

#include "gimp-intl.h"


struct _GimpAiResults
{
  GimpImage         *image;
  gchar             *parasite;
  GimpAiResultsFunc  changed;
  gpointer           data;

  GList             *layers;      /*  references, the first is on top     */
  GimpLayer         *original;    /*  a reference, or NULL                */
  gboolean           kept;        /*  one of them was chosen              */
  GimpLayer         *shown;       /*  the visible one, before the last run */
  gint               last_id;     /*  new ones have larger ones           */

  GtkWidget         *row;
  GtkWidget         *label;
  GtkWidget         *previous;
  GtkWidget         *next;
  GtkWidget         *keep;
};


/*  private functions  */

static GList *
ai_results_get (GimpAiResults *results)
{
  GList *attached = NULL;
  GList *iter;

  /*  they are gone while it is undone, or if they were deleted  */
  for (iter = results->layers; iter; iter = g_list_next (iter))
    if (gimp_item_is_attached (iter->data))
      attached = g_list_prepend (attached, iter->data);

  return g_list_reverse (attached);
}

/*  The same, and the original at the end  */
static GList *
ai_results_get_choices (GimpAiResults *results)
{
  GList *choices = ai_results_get (results);

  if (results->original && gimp_item_is_attached (GIMP_ITEM (results->original)))
    choices = g_list_append (choices, results->original);

  return choices;
}

static GimpLayer *
ai_results_get_visible (GList *layers)
{
  for (; layers; layers = g_list_next (layers))
    if (gimp_item_get_visible (layers->data))
      return layers->data;

  return NULL;
}

static void
ai_results_select (GimpAiResults *results,
                   GimpLayer     *layer)
{
  GList *layers = g_list_prepend (NULL, layer);

  gimp_image_set_selected_layers (results->image, layers);
  g_list_free (layers);
}

static void
ai_results_show (GimpAiResults *results,
                 gint           step)
{
  GList     *choices = ai_results_get_choices (results);
  gint       n       = g_list_length (choices);
  GimpLayer *old     = ai_results_get_visible (choices);
  GimpLayer *new;
  GList     *iter;

  if (n == 0)
    return;

  new = g_list_nth_data (choices,
                         old ? (g_list_index (choices, old) + step + n) % n : 0);

  gimp_image_undo_group_start (results->image, GIMP_UNDO_GROUP_ITEM_VISIBILITY,
                               C_("undo-type", "Show another result"));

  for (iter = choices; iter; iter = g_list_next (iter))
    if (gimp_item_get_visible (iter->data) != (iter->data == new))
      gimp_item_set_visible (iter->data, iter->data == new, TRUE);

  gimp_image_undo_group_end (results->image);

  ai_results_select (results, new);
  gimp_image_flush (results->image);

  g_list_free (choices);
  results->changed (results->data);
}

/*  Deletes them all, except for this one  */
static void
ai_results_finish (GimpAiResults *results,
                   GimpLayer     *keep)
{
  GList *layers = ai_results_get (results);
  GList *iter;

  gimp_image_undo_group_start (results->image, GIMP_UNDO_GROUP_IMAGE_ITEM_REMOVE,
                               keep ? C_("undo-type", "Keep one result") :
                                      C_("undo-type", "Discard the results"));

  for (iter = layers; iter; iter = g_list_next (iter))
    if (iter->data != keep)
      gimp_image_remove_layer (results->image, iter->data, TRUE, NULL);

  if (! keep && results->original &&
      gimp_item_is_attached (GIMP_ITEM (results->original)))
    {
      keep = results->original;

      if (! gimp_item_get_visible (GIMP_ITEM (keep)))
        gimp_item_set_visible (GIMP_ITEM (keep), TRUE, TRUE);

      results->kept = FALSE;
    }
  else
    {
      results->kept = (keep != NULL);
    }

  gimp_image_undo_group_end (results->image);

  if (keep)
    ai_results_select (results, keep);

  gimp_image_flush (results->image);

  /*  they stay in the list, because this can be undone  */
  g_list_free (layers);
  results->changed (results->data);
}

static void
ai_results_previous_clicked (GtkWidget     *button,
                             GimpAiResults *results)
{
  ai_results_show (results, -1);
}

static void
ai_results_next_clicked (GtkWidget     *button,
                         GimpAiResults *results)
{
  ai_results_show (results, 1);
}

static void
ai_results_keep_clicked (GtkWidget     *button,
                         GimpAiResults *results)
{
  GList     *layers = ai_results_get (results);
  GimpLayer *keep   = ai_results_get_visible (layers);

  g_list_free (layers);

  if (keep)
    ai_results_finish (results, keep);
}

static void
ai_results_discard_clicked (GtkWidget     *button,
                            GimpAiResults *results)
{
  ai_results_finish (results, NULL);
}

static void
ai_results_undo_event (GimpImage     *image,
                       GimpUndoEvent  event,
                       GimpUndo      *undo,
                       GimpAiResults *results)
{
  if (results->layers)
    results->changed (results->data);
}

static GtkWidget *
ai_results_add_button (GimpAiResults *results,
                       GtkWidget     *row,
                       const gchar   *icon,
                       const gchar   *text,
                       const gchar   *tooltip,
                       GCallback      callback)
{
  GtkWidget *button = text ? gtk_button_new_with_label (text) : gtk_button_new ();

  if (icon)
    gtk_button_set_image (GTK_BUTTON (button),
                          gtk_image_new_from_icon_name (icon,
                                                        GTK_ICON_SIZE_MENU));

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gimp_help_set_help_data (button, tooltip, NULL);

  g_signal_connect (button, "clicked", callback, results);

  gtk_box_pack_start (GTK_BOX (row), button, FALSE, FALSE, 0);
  gtk_widget_show (button);

  return button;
}


/*  public functions  */

GimpAiResults *
gimp_ai_results_new (GimpImage         *image,
                     const gchar       *parasite,
                     GimpAiResultsFunc  changed,
                     gpointer           data)
{
  GimpAiResults *results;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (parasite != NULL && changed != NULL, NULL);

  results = g_new0 (GimpAiResults, 1);

  results->image    = image;
  results->parasite = g_strdup (parasite);
  results->changed  = changed;
  results->data     = data;

  g_signal_connect (image, "undo-event",
                    G_CALLBACK (ai_results_undo_event),
                    results);

  return results;
}

void
gimp_ai_results_free (GimpAiResults *results)
{
  g_return_if_fail (results != NULL);

  g_signal_handlers_disconnect_by_data (results->image, results);

  if (results->row)
    {
      GtkWidget *row = results->row;

      g_clear_weak_pointer (&results->row);
      gtk_widget_destroy (row);
    }

  gimp_ai_results_forget (results);
  g_clear_object (&results->shown);
  g_free (results->parasite);
  g_free (results);
}

GtkWidget *
gimp_ai_results_create_row (GimpAiResults *results,
                            gboolean       narrow)
{
  GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  GtkWidget *all = row;

  g_return_val_if_fail (results != NULL && ! results->row, NULL);

  results->previous = ai_results_add_button (results, row,
                                             GIMP_ICON_GO_PREVIOUS, NULL,
                                             _("Show the result before this one"),
                                             G_CALLBACK (ai_results_previous_clicked));

  results->label = gtk_label_new (NULL);
  gtk_box_pack_start (GTK_BOX (row), results->label, narrow, narrow, 0);
  gtk_widget_show (results->label);

  results->next = ai_results_add_button (results, row,
                                         GIMP_ICON_GO_NEXT, NULL,
                                         _("Show the next result"),
                                         G_CALLBACK (ai_results_next_clicked));

  if (narrow)
    {
      all = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
      gtk_box_pack_start (GTK_BOX (all), row, FALSE, FALSE, 0);
      gtk_widget_show (row);

      row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
      gtk_box_set_homogeneous (GTK_BOX (row), TRUE);
      gtk_box_pack_start (GTK_BOX (all), row, FALSE, FALSE, 0);
      gtk_widget_show (row);
    }

  results->keep = ai_results_add_button (results, row,
                                         NULL, _("Keep This One"),
                                         _("Deletes the other results"),
                                         G_CALLBACK (ai_results_keep_clicked));

  ai_results_add_button (results, row,
                         NULL, _("Discard"),
                         _("Deletes all results, the picture is as before"),
                         G_CALLBACK (ai_results_discard_clicked));

  /*  gtk_widget_show_all() must not show it before there is something  */
  gtk_widget_set_no_show_all (all, TRUE);
  g_set_weak_pointer (&results->row, all);

  return all;
}

void
gimp_ai_results_update (GimpAiResults *results,
                        gboolean       visible)
{
  GList     *layers;
  GList     *choices;
  GimpLayer *shown;
  gint       n;
  gint       n_choices;

  g_return_if_fail (results != NULL);

  if (! results->row)
    return;

  layers    = ai_results_get (results);
  choices   = ai_results_get_choices (results);
  shown     = ai_results_get_visible (choices);
  n         = g_list_length (layers);
  n_choices = g_list_length (choices);

  gtk_widget_set_visible (results->row, visible && n > (results->kept ? 1 : 0));

  if (n > 0)
    {
      gchar *text;

      if (! shown)
        text = g_strdup (_("The results are hidden"));
      else if (shown == results->original)
        text = g_strdup (_("The original"));
      else
        text = g_strdup_printf (_("Result %d of %d"),
                                g_list_index (layers, shown) + 1, n);

      gtk_label_set_text (GTK_LABEL (results->label), text);
      g_free (text);

      gtk_widget_set_sensitive (results->previous, n_choices > 1 || ! shown);
      gtk_widget_set_sensitive (results->next,     n_choices > 1 || ! shown);
      gtk_widget_set_sensitive (results->keep,
                                shown && shown != results->original);
    }

  g_list_free (layers);
  g_list_free (choices);
}

gboolean
gimp_ai_results_pending (GimpAiResults *results)
{
  GList    *layers;
  gboolean  pending;

  g_return_val_if_fail (results != NULL, FALSE);

  layers  = ai_results_get (results);
  pending = g_list_length (layers) > (results->kept ? 1 : 0);
  g_list_free (layers);

  return pending;
}

void
gimp_ai_results_begin (GimpAiResults *results)
{
  GList *layers;
  GList *iter;

  g_return_if_fail (results != NULL);

  layers = ai_results_get (results);

  g_set_object (&results->shown, ai_results_get_visible (layers));

  /*  what was kept belongs to the picture now  */
  if (results->kept && ! g_list_nth (layers, 1))
    {
      g_clear_list (&results->layers, g_object_unref);
      g_clear_pointer (&layers, g_list_free);

      if (! results->original)
        g_clear_object (&results->shown);
    }

  results->kept = FALSE;

  /*  The AI would continue what it sees. With an original it only sees that one,
   *  and hiding this would leave a hole in the picture until it is done.
   */
  if (results->shown && ! results->original)
    {
      gimp_item_set_visible (GIMP_ITEM (results->shown), FALSE, TRUE);
      gimp_image_flush (results->image);
    }

  g_list_free (layers);

  layers = gimp_image_get_layer_list (results->image);

  results->last_id = 0;
  for (iter = layers; iter; iter = g_list_next (iter))
    results->last_id = MAX (results->last_id, gimp_item_get_id (iter->data));

  g_list_free (layers);
}

void
gimp_ai_results_end (GimpAiResults *results)
{
  GList *layers;
  GList *iter;
  GList *found = NULL;

  g_return_if_fail (results != NULL);

  if (! results->last_id)
    return;

  layers = gimp_image_get_layer_list (results->image);

  for (iter = layers; iter; iter = g_list_next (iter))
    {
      if (gimp_item_get_id (iter->data) > results->last_id &&
          gimp_item_parasite_find (iter->data, results->parasite))
        found = g_list_prepend (found, g_object_ref (iter->data));
    }

  g_list_free (layers);
  results->last_id = 0;

  if (found)
    {
      results->layers = g_list_concat (g_list_reverse (found), results->layers);
    }

  /*  either the new ones take its place, or it is shown again  */
  if (results->shown && gimp_item_is_attached (GIMP_ITEM (results->shown)) &&
      gimp_item_get_visible (GIMP_ITEM (results->shown)) == (found != NULL))
    {
      gimp_item_set_visible (GIMP_ITEM (results->shown), found == NULL, TRUE);
      gimp_image_flush (results->image);
    }

  g_clear_object (&results->shown);
}

void
gimp_ai_results_forget (GimpAiResults *results)
{
  g_return_if_fail (results != NULL);

  g_clear_list (&results->layers, g_object_unref);
  g_clear_object (&results->original);
  results->kept = FALSE;
}

void
gimp_ai_results_set_original (GimpAiResults *results,
                              GimpLayer     *original)
{
  g_return_if_fail (results != NULL);
  g_return_if_fail (original == NULL || GIMP_IS_LAYER (original));

  g_set_object (&results->original, original);
}

GimpLayer *
gimp_ai_results_get_original (GimpAiResults *results)
{
  g_return_val_if_fail (results != NULL, NULL);

  return results->original;
}

gboolean
gimp_ai_results_has_layer (GimpAiResults *results,
                           GimpLayer     *layer)
{
  g_return_val_if_fail (results != NULL, FALSE);

  return ! results->kept && g_list_find (results->layers, layer) != NULL;
}
