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
/* gimpdisplayshell-start.c — Where to begin, in the middle of an empty window.
 *
 * exports: see gimpdisplayshell-start.h
 * related: plug-ins/python/local-ai/create_ai.py — the window of "Create with AI"
 *          app/display/gimpeasypanel.c — has the same as cards
 * rules:   Only big buttons that lead somewhere. A button whose action does not
 *          exist, because its plug-in is not installed, is left out. Pictures can
 *          still be dropped anywhere. View > Show Tips turns it off.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "config/gimpdisplayconfig.h"

#include "core/gimp.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpoverlaybox.h"
#include "widgets/gimpoverlayframe.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-start.h"
#include "gimpeasyopen.h"

#include "gimp-intl.h"


typedef struct
{
  const gchar *action;
  const gchar *icon;
  const gchar *title;
  const gchar *text;
} Start;

static const Start starts[] =
{
  { "file-open", GIMP_ICON_DOCUMENT_OPEN,
    N_("Open a picture"),
    N_("Choose one from your computer, or drop it here") },
  { "python-fu-templates", "gimp-collage",
    N_("Templates"),
    N_("Choose a design, then change its words and pictures") },
  { "image-new", GIMP_ICON_DOCUMENT_NEW,
    N_("Start with an empty page"),
    N_("In the size you need") },
  { "python-fu-create-with-ai", "gimp-reimagine",
    N_("Create with AI"),
    N_("A poster, a card or a post, from your words and pictures") }
};


/*  private functions  */

static GimpAction *
start_find_action (GimpDisplayShell *shell,
                   const gchar      *name)
{
  GAction *action = g_action_map_lookup_action (G_ACTION_MAP (shell->display->gimp->app),
                                                name);

  return GIMP_IS_ACTION (action) ? GIMP_ACTION (action) : NULL;
}

static void
start_clicked (GtkWidget        *button,
               GimpDisplayShell *shell)
{
  GimpAction *action = start_find_action (shell,
                                          g_object_get_data (G_OBJECT (button),
                                                             "action"));

  if (action)
    gimp_easy_open (shell->display->gimp, button,
                    g_object_get_data (G_OBJECT (button), "text"),
                    action);
}

static GtkWidget *
start_button_new (GimpDisplayShell *shell,
                  const Start      *start,
                  gboolean          main)
{
  GtkWidget *button = gtk_button_new ();
  GtkWidget *row    = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
  GtkWidget *column = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  GtkWidget *label;

  gtk_container_set_border_width (GTK_CONTAINER (row), 6);
  gtk_box_pack_start (GTK_BOX (row),
                      gtk_image_new_from_icon_name (start->icon,
                                                    GTK_ICON_SIZE_DND),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (row), column, TRUE, TRUE, 0);

  label = gtk_label_new (gettext (start->title));
  gimp_label_set_attributes (GTK_LABEL (label),
                             PANGO_ATTR_WEIGHT, PANGO_WEIGHT_BOLD,
                             -1);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_pack_start (GTK_BOX (column), label, FALSE, FALSE, 0);

  label = gtk_label_new (gettext (start->text));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 44);
  gtk_box_pack_start (GTK_BOX (column), label, FALSE, FALSE, 0);
  g_object_set_data (G_OBJECT (button), "text", label);

  gtk_container_add (GTK_CONTAINER (button), row);

  if (main)
    gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                 "suggested-action");

  g_object_set_data (G_OBJECT (button), "action", (gpointer) start->action);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (start_clicked),
                    shell);

  return button;
}

static gboolean
start_show_idle (GimpDisplayShell *shell)
{
  GtkWidget *column;
  gint       i;

  shell->start_id = 0;

  if (shell->start                          ||
      gimp_display_get_image (shell->display) ||
      ! shell->display->config->show_guidance)
    return G_SOURCE_REMOVE;

  shell->start = gimp_overlay_frame_new ();
  gtk_container_set_border_width (GTK_CONTAINER (shell->start), 12);
  g_signal_connect (shell->start, "destroy",
                    G_CALLBACK (gtk_widget_destroyed),
                    &shell->start);

  column = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_add (GTK_CONTAINER (shell->start), column);

  for (i = 0; i < G_N_ELEMENTS (starts); i++)
    if (start_find_action (shell, starts[i].action))
      gtk_box_pack_start (GTK_BOX (column),
                          start_button_new (shell, &starts[i], i == 0),
                          FALSE, FALSE, 0);

  gtk_widget_show_all (shell->start);

  gimp_overlay_box_add_child (GIMP_OVERLAY_BOX (shell->canvas), shell->start,
                              0.5, 0.5);

  /*  without the hint that was in its place  */
  gtk_widget_queue_draw (shell->canvas);

  return G_SOURCE_REMOVE;
}


/*  public functions  */

void
gimp_display_shell_start_show (GimpDisplayShell *shell)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  if (! shell->start && ! shell->start_id)
    shell->start_id = g_idle_add ((GSourceFunc) start_show_idle, shell);
}

void
gimp_display_shell_start_hide (GimpDisplayShell *shell)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  g_clear_handle_id (&shell->start_id, g_source_remove);

  if (shell->start)
    gtk_widget_destroy (shell->start);
}
