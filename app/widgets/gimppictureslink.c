/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppictureslink.c
 * One quiet line below the layers, for who needs another picture.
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

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "widgets-types.h"

#include "core/gimp.h"

#include "gimpaction.h"
#include "gimppictureslink.h"

#include "gimp-intl.h"


#define PICTURES_ACTION "python-fu-free-pictures"


static GAction *
pictures_link_find (Gimp *gimp)
{
  return g_action_map_lookup_action (G_ACTION_MAP (gimp->app),
                                     PICTURES_ACTION);
}

static gboolean
pictures_link_activate (GtkLabel    *label,
                        const gchar *uri,
                        Gimp        *gimp)
{
  GAction *action = pictures_link_find (gimp);

  if (GIMP_IS_ACTION (action))
    gimp_action_activate (GIMP_ACTION (action));

  return TRUE;
}

/*  Plug-ins come after the panels, and the one for pictures can be missing  */
static void
pictures_link_update (GActionGroup *group,
                      const gchar  *name,
                      GtkWidget    *label)
{
  gtk_widget_set_visible (label,
                          g_action_group_has_action (group, PICTURES_ACTION));
}


/*  public functions  */

GtkWidget *
gimp_pictures_link_new (Gimp *gimp)
{
  GtkWidget *label;
  gchar     *link;
  gchar     *markup;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  label = gtk_label_new (NULL);

  link   = g_markup_printf_escaped ("<a href=\"pictures\">%s</a>",
                                    _("Search free stock photos"));
  /* TRANSLATORS: %s is the link "Search free stock photos" */
  markup = g_strdup_printf (_("Need another picture? %s"), link);
  gtk_label_set_markup (GTK_LABEL (label), markup);
  g_free (markup);
  g_free (link);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 28);
  gtk_label_set_track_visited_links (GTK_LABEL (label), FALSE);
  gtk_widget_set_tooltip_text (label,
                               _("Photos, museum art, textures and icons that "
                                 "everybody may use"));
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "pictures-link");
  gtk_widget_set_no_show_all (label, TRUE);

  g_signal_connect_object (label, "activate-link",
                           G_CALLBACK (pictures_link_activate),
                           gimp, 0);
  g_signal_connect_object (gimp->app, "action-added::" PICTURES_ACTION,
                           G_CALLBACK (pictures_link_update),
                           label, G_CONNECT_AFTER);
  g_signal_connect_object (gimp->app, "action-removed::" PICTURES_ACTION,
                           G_CALLBACK (pictures_link_update),
                           label, G_CONNECT_AFTER);
  pictures_link_update (G_ACTION_GROUP (gimp->app), NULL, label);

  return label;
}
