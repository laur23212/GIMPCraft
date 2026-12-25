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

/* layer-comps-dialog.c — Several versions of a design in one image.
 *
 * exports: layer_comps_dialog_new()
 * used_by: app/actions/layers-commands.c
 * related: app/core/gimpimage-pro-jobs.c keeps them
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-pro-jobs.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpviewabledialog.h"

#include "layer-comps-dialog.h"

#include "gimp-intl.h"


enum
{
  RESPONSE_DELETE = 1,
  RESPONSE_UPDATE
};

typedef struct
{
  GimpImage *image;

  GtkWidget *dialog;
  GtkWidget *list;
  GtkWidget *entry;
} CompsDialog;


static const gchar *
get_selected (CompsDialog *comps)
{
  GtkListBoxRow *row = gtk_list_box_get_selected_row (GTK_LIST_BOX (comps->list));

  return row ? g_object_get_data (G_OBJECT (row), "name") : NULL;
}

static void
update_buttons (CompsDialog *comps)
{
  gboolean selected = get_selected (comps) != NULL;

  gtk_dialog_set_response_sensitive (GTK_DIALOG (comps->dialog),
                                     RESPONSE_DELETE, selected);
  gtk_dialog_set_response_sensitive (GTK_DIALOG (comps->dialog),
                                     RESPONSE_UPDATE, selected);
}

/*  @select can be NULL  */
static void
update_list (CompsDialog *comps,
             const gchar *select)
{
  GList *names    = gimp_image_get_layer_comps (comps->image);
  GList *children = gtk_container_get_children (GTK_CONTAINER (comps->list));
  GList *list;

  g_list_free_full (children, (GDestroyNotify) gtk_widget_destroy);

  for (list = names; list; list = g_list_next (list))
    {
      GtkWidget *row   = gtk_list_box_row_new ();
      GtkWidget *label = gtk_label_new (list->data);

      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_widget_set_margin_start (label, 6);
      gtk_widget_set_margin_end (label, 6);
      gtk_widget_set_margin_top (label, 4);
      gtk_widget_set_margin_bottom (label, 4);
      gtk_container_add (GTK_CONTAINER (row), label);
      g_object_set_data_full (G_OBJECT (row), "name", g_strdup (list->data), g_free);
      gtk_widget_show_all (row);
      gtk_list_box_insert (GTK_LIST_BOX (comps->list), row, -1);

      if (! g_strcmp0 (select, list->data))
        gtk_list_box_select_row (GTK_LIST_BOX (comps->list), GTK_LIST_BOX_ROW (row));
    }

  g_list_free_full (names, g_free);

  update_buttons (comps);
}

static void
row_activated (GtkListBox    *list,
               GtkListBoxRow *row,
               CompsDialog   *comps)
{
  if (gimp_image_apply_layer_comp (comps->image,
                                   g_object_get_data (G_OBJECT (row), "name")))
    gimp_image_flush (comps->image);
}

static void
save_clicked (GtkWidget   *widget,
              CompsDialog *comps)
{
  gchar *name = g_strstrip (g_strdup (gtk_entry_get_text (GTK_ENTRY (comps->entry))));

  if (*name == '\0')
    {
      GList *names = gimp_image_get_layer_comps (comps->image);
      gint   i     = g_list_length (names);

      do
        {
          g_free (name);
          name = g_strdup_printf (_("Version %d"), ++i);
        }
      while (g_list_find_custom (names, name, (GCompareFunc) g_strcmp0));

      g_list_free_full (names, g_free);
    }

  gimp_image_save_layer_comp (comps->image, name);
  gimp_image_flush (comps->image);
  gtk_entry_set_text (GTK_ENTRY (comps->entry), "");
  update_list (comps, name);
  g_free (name);
}

static void
response (GtkWidget   *dialog,
          gint         response_id,
          CompsDialog *comps)
{
  gchar *name = g_strdup (get_selected (comps));

  switch (response_id)
    {
    case RESPONSE_DELETE:
      if (name)
        {
          gimp_image_delete_layer_comp (comps->image, name);
          gimp_image_flush (comps->image);
          update_list (comps, NULL);
        }
      break;

    case RESPONSE_UPDATE:
      if (name)
        {
          gimp_image_save_layer_comp (comps->image, name);
          gimp_image_flush (comps->image);
          update_list (comps, name);
        }
      break;

    default:
      gtk_widget_destroy (dialog);
      break;
    }

  g_free (name);
}

static void
undo_event (GimpImage     *image,
            GimpUndoEvent  event,
            GimpUndo      *undo,
            GtkWidget     *dialog)
{
  CompsDialog *comps = g_object_get_data (G_OBJECT (dialog), "layer-comps");

  if (comps && (event == GIMP_UNDO_EVENT_UNDO || event == GIMP_UNDO_EVENT_REDO))
    update_list (comps, get_selected (comps));
}


/*  public functions  */

GtkWidget *
layer_comps_dialog_new (GimpImage   *image,
                        GimpContext *context,
                        GtkWidget   *parent)
{
  CompsDialog *comps;
  GtkWidget   *vbox;
  GtkWidget   *hbox;
  GtkWidget   *label;
  GtkWidget   *scrolled;
  GtkWidget   *button;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  comps = g_new0 (CompsDialog, 1);
  comps->image = image;

  comps->dialog = gimp_viewable_dialog_new (g_list_prepend (NULL, image), context,
                                            _("Layer Comps"), "gimp-layer-comps",
                                            GIMP_ICON_DIALOG_LAYERS,
                                            _("Several versions of a design in "
                                              "one image"),
                                            parent,
                                            gimp_standard_help_func,
                                            GIMP_HELP_LAYER_COMPS,

                                            _("_Delete"), RESPONSE_DELETE,
                                            _("_Update"), RESPONSE_UPDATE,
                                            _("_Close"),  GTK_RESPONSE_CLOSE,

                                            NULL);
  g_object_set_data_full (G_OBJECT (comps->dialog), "layer-comps", comps, g_free);
  gtk_window_set_default_size (GTK_WINDOW (comps->dialog), 340, 360);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (comps->dialog))),
                      vbox, TRUE, TRUE, 0);

  label = gtk_label_new (_("A comp remembers which layers are visible, where "
                           "they are, and their opacity and mode. Click on one "
                           "to show it."));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 40);
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolled),
                                       GTK_SHADOW_IN);
  gtk_box_pack_start (GTK_BOX (vbox), scrolled, TRUE, TRUE, 0);

  comps->list = gtk_list_box_new ();
  gtk_list_box_set_activate_on_single_click (GTK_LIST_BOX (comps->list), TRUE);
  gtk_container_add (GTK_CONTAINER (scrolled), comps->list);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);

  comps->entry = gtk_entry_new ();
  gtk_entry_set_placeholder_text (GTK_ENTRY (comps->entry),
                                  _("Name of a new comp"));
  gtk_box_pack_start (GTK_BOX (hbox), comps->entry, TRUE, TRUE, 0);

  button = gtk_button_new_with_mnemonic (_("_Save Comp"));
  gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);

  gtk_widget_show_all (vbox);

  g_signal_connect (comps->list, "row-activated",
                    G_CALLBACK (row_activated),
                    comps);
  g_signal_connect_swapped (comps->list, "selected-rows-changed",
                            G_CALLBACK (update_buttons),
                            comps);
  g_signal_connect (comps->entry, "activate",
                    G_CALLBACK (save_clicked),
                    comps);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (save_clicked),
                    comps);
  g_signal_connect (comps->dialog, "response",
                    G_CALLBACK (response),
                    comps);
  g_signal_connect_object (image, "undo-event",
                           G_CALLBACK (undo_event),
                           comps->dialog, 0);

  update_list (comps, NULL);

  return comps->dialog;
}
