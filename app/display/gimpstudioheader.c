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

/* gimpstudioheader.c — What is at the top of the window in the Studio.
 *
 * exports: see gimpstudioheader.h
 * used_by: app/display/gimpimagewindow.c
 * related: app/display/gimplayoutchooser.c, gimpstudiohome.c (the sizes)
 * rules:   Only what is needed all the time. Everything else is found with
 *          "Find anything", so nothing is missing.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"

#include "menus/menus.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpdesigns.h"
#include "widgets/gimpuimanager.h"

#include "gimpaichat.h"
#include "gimplayoutchooser.h"
#include "gimpstudioheader.h"
#include "gimpstudiohome.h"
#include "gimpstudiopages.h"

#include "gimp-intl.h"


typedef struct
{
  const gchar *action;     /*  NULL is a line       */
  const gchar *icon;
  const gchar *label;
  const gchar *text;       /*  small, below it      */
} MenuItem;

static const MenuItem file_items[] =
{
  { "image-new",              "document-new",          N_("New page…") },
  { "file-open",              "gimp-pictures",         N_("Open…") },
  { "image-template-from-photo", "gimp-photo-template", N_("Template from a photo…") },
  { NULL },
  { "file-save",              "document-save",         N_("Save the design"),
    N_("With all its parts, to change it later") },
  { "file-save-a-copy",       "gimp-duplicate",        N_("Save a copy…") },
  { "image-save-as-template", "gimp-templates",        N_("Save as a template…"),
    N_("For yourself, or to send it to the creator of GIMPCraft") },
  { NULL },
  { "file-print",             "document-print",        N_("Print…") },
  { "dialogs-action-search",  "edit-find",             N_("Find anything…"),
    N_("All tools, filters and settings") },
  { "dialogs-preferences",    "gimp-tool-options",     N_("Settings…") },
  { NULL },
  { "view-close",             "gimp-close",            N_("Close the design") }
};

static const MenuItem download_items[] =
{
  { "file-download-png",      "gimp-pictures",         N_("PNG"),
    N_("Best for posts, texts and logos") },
  { "file-download-jpg",      "gimp-portrait",         N_("JPG"),
    N_("A small file, for photos and e-mail") },
  { "file-download-pdf",      "document-print",        N_("PDF"),
    N_("To print it") },
  { NULL },
  { "edit-copy-visible",      "edit-copy",             N_("Copy the picture"),
    N_("Then paste it into a chat or a document") },
  { "file-export-as",         "gimp-more",             N_("Other formats…"),
    N_("WebP, PSD, TIFF, with all their settings") }
};


static void
header_item_clicked (GtkWidget  *button,
                     GimpAction *action)
{
  GtkWidget *popover = gtk_widget_get_ancestor (button, GTK_TYPE_POPOVER);

  /*  at once: some of them open a window that waits  */
  if (popover)
    gtk_widget_hide (popover);

  gimp_action_activate (action);
}

static GtkWidget *
header_row_new (const gchar *icon,
                const gchar *title,
                const gchar *text)
{
  GtkWidget *button = gtk_button_new ();
  GtkWidget *box    = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
  GtkWidget *vbox   = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  GtkWidget *label;

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-row");
  gtk_container_add (GTK_CONTAINER (button), box);
  gtk_box_pack_start (GTK_BOX (box),
                      gtk_image_new_from_icon_name (icon, GTK_ICON_SIZE_MENU),
                      FALSE, FALSE, 0);
  gtk_widget_set_valign (vbox, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (box), vbox, TRUE, TRUE, 0);

  label = gtk_label_new (title);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  if (text)
    {
      label = gtk_label_new (text);
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                   "studio-row-text");
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
    }

  return button;
}

static GtkWidget *
header_menu_new (GimpContext    *context,
                 const MenuItem *items,
                 gint            n_items)
{
  GimpUIManager *manager = menus_get_image_manager_singleton (context->gimp);
  GtkWidget     *vbox    = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gint           i;

  for (i = 0; i < n_items; i++)
    {
      GimpAction *action;
      GtkWidget  *row;

      if (! items[i].action)
        {
          row = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
          gtk_box_pack_start (GTK_BOX (vbox), row, FALSE, FALSE, 4);
          continue;
        }

      action = gimp_ui_manager_find_action (manager, NULL, items[i].action);
      if (! action)
        continue;

      row = header_row_new (items[i].icon, gettext (items[i].label),
                            items[i].text ? gettext (items[i].text) : NULL);
      g_object_bind_property (action, "sensitive",
                              row, "sensitive",
                              G_BINDING_SYNC_CREATE);
      g_signal_connect (row, "clicked",
                        G_CALLBACK (header_item_clicked), action);
      gtk_box_pack_start (GTK_BOX (vbox), row, FALSE, FALSE, 0);
    }

  return vbox;
}

/*  @content is made when it is opened the first time, for the ones that are not
 *  needed often
 */
static GtkWidget *
header_popover_new (GtkWidget *child,
                    GtkWidget *content)
{
  GtkWidget *button  = gtk_menu_button_new ();
  GtkWidget *popover = gtk_popover_new (button);

  if (gtk_bin_get_child (GTK_BIN (button)))
    gtk_widget_destroy (gtk_bin_get_child (GTK_BIN (button)));

  gtk_container_add (GTK_CONTAINER (button), child);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);

  gtk_style_context_add_class (gtk_widget_get_style_context (popover),
                               "studio-popover");
  g_object_set (content, "margin", 8, NULL);
  gtk_container_add (GTK_CONTAINER (popover), content);
  gtk_widget_show_all (content);
  gtk_menu_button_set_popover (GTK_MENU_BUTTON (button), popover);

  return button;
}

static void
header_set_sensitive (GtkWidget *button,
                      GimpImage *image)
{
  gtk_widget_set_sensitive (button, image != NULL);
}

static void
header_size_clicked (GtkWidget   *button,
                     GimpContext *context)
{
  const GimpStudioFormat *format  = g_object_get_data (G_OBJECT (button), "format");
  GtkWidget              *popover = gtk_widget_get_ancestor (button, GTK_TYPE_POPOVER);

  gtk_widget_hide (popover);
  gimp_studio_resize_copy (context, format->width, format->height);
}

static GtkWidget *
header_sizes_new (GimpContext *context)
{
  const GimpStudioFormat *formats;
  GtkWidget              *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  GtkWidget              *label;
  GtkWidget              *grid;
  gint                    n_formats;
  gint                    i;

  label = gtk_label_new (_("A copy of this design in another size"));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_style_context_add_class (gtk_widget_get_style_context (label), "heading");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 4);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), grid, FALSE, FALSE, 0);

  formats = gimp_studio_get_formats (&n_formats);

  for (i = 0; i < n_formats; i++)
    {
      GtkWidget *row;

      row = header_row_new (formats[i].icon, gettext (formats[i].name),
                            gettext (formats[i].text));
      g_object_set_data (G_OBJECT (row), "format", (gpointer) &formats[i]);
      g_signal_connect_object (row, "clicked",
                               G_CALLBACK (header_size_clicked), context, 0);
      gtk_grid_attach (GTK_GRID (grid), row, i % 2, i / 2, 1, 1);
    }

  return vbox;
}

static GtkWidget *
header_action_button_new (GimpContext *context,
                          const gchar *action_name,
                          const gchar *icon,
                          const gchar *tooltip)
{
  GimpAction *action =
    gimp_ui_manager_find_action (menus_get_image_manager_singleton (context->gimp),
                                 NULL, action_name);
  GtkWidget  *button = gtk_button_new_from_icon_name (icon, GTK_ICON_SIZE_MENU);

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text (button, tooltip);

  if (action)
    {
      g_object_bind_property (action, "sensitive",
                              button, "sensitive",
                              G_BINDING_SYNC_CREATE);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (header_item_clicked), action);
    }

  return button;
}


/*  the name of the design  */

static void
header_name_update (GtkWidget *label)
{
  GimpImage *image = g_object_get_data (G_OBJECT (label), "image");

  if (image)
    {
      gchar *name = gimp_studio_get_design_name (image);
      gchar *text;

      text = g_strdup_printf (gimp_image_is_dirty (image) ?
                              /* TRANSLATORS: the name of a design */
                              _("%s · not saved yet") : "%s", name);
      gtk_label_set_text (GTK_LABEL (label), text);
      g_free (text);
      g_free (name);
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), NULL);
    }
}

static void
header_name_dirty (GimpImage *image,
                   gint       mask,
                   GtkWidget *label)
{
  header_name_update (label);
}

static void
header_name_image_changed (GimpContext *context,
                           GimpImage   *image,
                           GtkWidget   *label)
{
  GimpImage *before = g_object_get_data (G_OBJECT (label), "image");

  if (before)
    g_signal_handlers_disconnect_by_data (before, label);

  g_object_set_data_full (G_OBJECT (label), "image",
                          image ? g_object_ref (image) : NULL,
                          image ? g_object_unref : NULL);

  if (image)
    {
      g_signal_connect_object (image, "dirty",
                               G_CALLBACK (header_name_dirty), label,
                               G_CONNECT_AFTER);
      g_signal_connect_object (image, "clean",
                               G_CALLBACK (header_name_dirty), label,
                               G_CONNECT_AFTER);
      g_signal_connect_object (image, "name-changed",
                               G_CALLBACK (header_name_update), label,
                               G_CONNECT_AFTER | G_CONNECT_SWAPPED);
    }

  header_name_update (label);
}


/*  public functions  */

GtkWidget *
gimp_studio_header_start_new (GimpContext *context,
                              GCallback    home,
                              gpointer     home_data)
{
  GtkWidget *box;
  GtkWidget *button;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
  gtk_widget_set_name (box, "gimp-studio-header");
  gtk_widget_set_valign (box, GTK_ALIGN_CENTER);

  button = gtk_button_new_from_icon_name ("go-home", GTK_ICON_SIZE_MENU);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_tooltip_text (button, _("Home: new designs, templates and "
                                         "your last ones"));
  g_signal_connect_swapped (button, "clicked", home, home_data);
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);

  button = header_popover_new (gtk_label_new (_("File")),
                               header_menu_new (context, file_items,
                                                G_N_ELEMENTS (file_items)));
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);

  button = header_popover_new (gtk_label_new (_("Resize")),
                               header_sizes_new (context));
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
  g_signal_connect_object (context, "image-changed",
                           G_CALLBACK (header_set_sensitive),
                           button, G_CONNECT_SWAPPED);
  gtk_widget_set_sensitive (button, gimp_context_get_image (context) != NULL);

  gtk_box_pack_start (GTK_BOX (box),
                      header_action_button_new (context, "edit-undo",
                                                GIMP_ICON_EDIT_UNDO,
                                                _("Undo (Ctrl+Z)")),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box),
                      header_action_button_new (context, "edit-redo",
                                                GIMP_ICON_EDIT_REDO,
                                                _("Redo (Ctrl+Y)")),
                      FALSE, FALSE, 0);

  gtk_widget_show_all (box);

  return box;
}

GtkWidget *
gimp_studio_header_end_new (GimpContext *context)
{
  GtkWidget *box;
  GtkWidget *button;
  GtkWidget *label;
  GtkWidget *hbox;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_widget_set_name (box, "gimp-studio-header");
  gtk_widget_set_valign (box, GTK_ALIGN_CENTER);

  label = gtk_label_new (NULL);
  gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_MIDDLE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 40);
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "studio-name");
  gtk_widget_set_tooltip_text (label,
                               _("A copy is kept every two minutes, in case "
                                 "something goes wrong. Save it with Ctrl+S to "
                                 "go on with it another day."));
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 8);
  g_signal_connect_object (context, "image-changed",
                           G_CALLBACK (header_name_image_changed), label, 0);
  header_name_image_changed (context, gimp_context_get_image (context), label);

  gtk_box_pack_start (GTK_BOX (box), gimp_ai_chat_button_new (context->gimp),
                      FALSE, FALSE, 0);

  button = header_popover_new (gtk_label_new (_("Layout")),
                               gimp_layout_chooser_new (context->gimp, FALSE));
  gtk_widget_set_tooltip_text (button, _("Another layout, or other colors"));
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-outlined");
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (hbox),
                      gtk_image_new_from_icon_name ("gimp-download",
                                                    GTK_ICON_SIZE_MENU),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (hbox), gtk_label_new (_("Download")),
                      FALSE, FALSE, 0);
  button = header_popover_new (hbox,
                               header_menu_new (context, download_items,
                                                G_N_ELEMENTS (download_items)));
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-download");
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
  g_signal_connect_object (context, "image-changed",
                           G_CALLBACK (header_set_sensitive),
                           button, G_CONNECT_SWAPPED);
  gtk_widget_set_sensitive (button, gimp_context_get_image (context) != NULL);

  gtk_widget_show_all (box);

  return box;
}
