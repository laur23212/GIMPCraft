/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpdisplayshell-popups.h
 * gimpdisplayshell-popups.c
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

#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"
#include "tools/tools-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpdatafactory.h"
#include "core/gimpimage.h"
#include "core/gimplayer.h"
#include "core/gimppickable.h"
#include "core/gimptoolinfo.h"

#include "paint/gimppaintoptions.h"

#include "text/gimptextlayer.h"

#include "menus/menus.h"

#include "tools/gimpbrushtool.h"
#include "tools/gimpmovetool.h"
#include "tools/tool_manager.h"

#include "widgets/gimpcontainericonview.h"
#include "widgets/gimpcontainerview.h"
#include "widgets/gimppropwidgets.h"
#include "widgets/gimpuimanager.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-popups.h"

#include "gimp-intl.h"


#define BRUSHES_WIDTH  300
#define BRUSHES_HEIGHT 190
#define BRUSH_SIZE     40


/*  the brushes  */

static gboolean
popup_destroy_idle (gpointer data)
{
  gtk_widget_destroy (data);
  g_object_unref (data);

  return G_SOURCE_REMOVE;
}

static void
popup_closed (GtkWidget *popover)
{
  g_idle_add (popup_destroy_idle, g_object_ref (popover));
}

static void
popup_brush_chosen (GtkWidget *popover)
{
  gtk_popover_popdown (GTK_POPOVER (popover));
}

static void
popup_brushes (GimpDisplayShell *shell,
               GimpTool         *tool,
               const GdkEvent   *event)
{
  Gimp           *gimp    = shell->display->gimp;
  GimpToolInfo   *info    = tool->tool_info;
  GObject        *options = G_OBJECT (info->tool_options);
  GtkWidget      *popover;
  GtkWidget      *vbox;
  GtkWidget      *scale;
  GtkWidget      *view;
  GdkRectangle    rect    = { 0, 0, 1, 1 };
  gdouble         x, y;

  gdk_event_get_coords (event, &x, &y);
  rect.x = x;
  rect.y = y;

  popover = gtk_popover_new (shell->canvas);
  gtk_popover_set_pointing_to (GTK_POPOVER (popover), &rect);
  gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_RIGHT);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 10);
  gtk_container_add (GTK_CONTAINER (popover), vbox);

  scale = gimp_prop_spin_scale_new (options, "brush-size", 1.0, 10.0, 0);
  gimp_spin_scale_set_scale_limits (GIMP_SPIN_SCALE (scale), 1.0, 1000.0);
  gimp_spin_scale_set_gamma (GIMP_SPIN_SCALE (scale), 1.7);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);

  scale = gimp_prop_spin_scale_new (options, "brush-hardness", 0.01, 0.1, 0);
  gimp_prop_widget_set_factor (scale, 100.0, 1.0, 10.0, 0);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);

  view = gimp_container_icon_view_new (gimp_data_factory_get_container (gimp->brush_factory),
                                       GIMP_CONTEXT (options), BRUSH_SIZE, 1);
  gtk_widget_set_size_request (view, BRUSHES_WIDTH, BRUSHES_HEIGHT);
  gtk_box_pack_start (GTK_BOX (vbox), view, TRUE, TRUE, 0);

  /*  a double-click is the last one  */
  g_signal_connect_object (view, "item-activated",
                           G_CALLBACK (popup_brush_chosen),
                           popover, G_CONNECT_SWAPPED);
  g_signal_connect (popover, "closed",
                    G_CALLBACK (popup_closed),
                    NULL);

  gtk_widget_show_all (vbox);
  gtk_popover_popup (GTK_POPOVER (popover));
}


/*  the layers under the pointer  */

static void
popup_layer_chosen (GtkWidget *item,
                    GimpImage *image)
{
  GWeakRef  *ref   = g_object_get_data (G_OBJECT (item), "layer");
  GimpLayer *layer = g_weak_ref_get (ref);

  if (layer)
    {
      if (gimp_item_is_attached (GIMP_ITEM (layer)))
        {
          GList *layers = g_list_prepend (NULL, layer);

          gimp_image_set_selected_layers (image, layers);
          g_list_free (layers);
          gimp_image_flush (image);
        }
      g_object_unref (layer);
    }
}

static void
popup_free_ref (gpointer data)
{
  g_weak_ref_clear (data);
  g_free (data);
}

static gboolean
popup_layer_is_there (GimpLayer        *layer,
                      const GimpCoords *coords)
{
  GimpItem *item = GIMP_ITEM (layer);
  gint      off_x, off_y;
  gint      x, y;

  if (! gimp_item_is_visible (item) ||
      gimp_viewable_get_children (GIMP_VIEWABLE (layer)))
    return FALSE;

  gimp_item_get_offset (item, &off_x, &off_y);
  x = (gint) floor (coords->x) - off_x;
  y = (gint) floor (coords->y) - off_y;

  if (x < 0 || x >= gimp_item_get_width  (item) ||
      y < 0 || y >= gimp_item_get_height (item))
    return FALSE;

  /*  between the letters it is still the text  */
  return (gimp_item_is_text_layer (item) ||
          gimp_pickable_get_opacity_at (GIMP_PICKABLE (layer), x, y) > 0.05);
}

static void
popup_action_clicked (GtkWidget *item,
                      Gimp      *gimp)
{
  gimp_ui_manager_activate_action (menus_get_image_manager_singleton (gimp),
                                   g_object_get_data (G_OBJECT (item), "group"),
                                   g_object_get_data (G_OBJECT (item), "action"));
}

static void
popup_add_action (GtkWidget   *menu,
                  Gimp        *gimp,
                  const gchar *group,
                  const gchar *action,
                  const gchar *label)
{
  GtkWidget *item = gtk_menu_item_new_with_label (label);

  g_object_set_data (G_OBJECT (item), "group",  (gpointer) group);
  g_object_set_data (G_OBJECT (item), "action", (gpointer) action);
  g_signal_connect (item, "activate",
                    G_CALLBACK (popup_action_clicked),
                    gimp);
  gtk_menu_shell_append (GTK_MENU_SHELL (menu), item);
}

static gboolean
popup_layers (GimpDisplayShell *shell,
              const GdkEvent   *event,
              const GimpCoords *coords)
{
  Gimp      *gimp  = shell->display->gimp;
  GimpImage *image = gimp_display_get_image (shell->display);
  GtkWidget *menu  = NULL;
  GList     *layers;
  GList     *list;

  if (! image)
    return FALSE;

  layers = gimp_image_get_layer_list (image);

  for (list = layers; list; list = g_list_next (list))
    {
      GtkWidget *item;
      GWeakRef  *ref;

      if (! popup_layer_is_there (list->data, coords))
        continue;

      if (! menu)
        menu = gtk_menu_new ();

      item = gtk_check_menu_item_new_with_label (gimp_object_get_name (list->data));
      gtk_check_menu_item_set_draw_as_radio (GTK_CHECK_MENU_ITEM (item), TRUE);
      gtk_check_menu_item_set_active (GTK_CHECK_MENU_ITEM (item),
                                      g_list_find (gimp_image_get_selected_layers (image),
                                                   list->data) != NULL);

      ref = g_new (GWeakRef, 1);
      g_weak_ref_init (ref, list->data);
      g_object_set_data_full (G_OBJECT (item), "layer", ref, popup_free_ref);
      g_signal_connect_object (item, "activate",
                               G_CALLBACK (popup_layer_chosen),
                               image, 0);
      gtk_menu_shell_append (GTK_MENU_SHELL (menu), item);
    }

  g_list_free (layers);

  if (! menu)
    return FALSE;

  gtk_menu_shell_append (GTK_MENU_SHELL (menu), gtk_separator_menu_item_new ());
  popup_add_action (menu, gimp, "layers",  "layers-duplicate",
                    _("Copy This Layer"));

  if (! (GIMP_GUI_CONFIG (gimp->config)->single_window_mode &&
         GIMP_GUI_CONFIG (gimp->config)->easy_layout))
    {
      popup_add_action (menu, gimp, "filters", "filters-layer-style",
                        _("Layer Style..."));
      popup_add_action (menu, gimp, "layers",  "layers-clipping-mask",
                        _("Clipping Mask"));
    }

  popup_add_action (menu, gimp, "layers",  "layers-delete",
                    _("Delete This Layer"));

  gtk_menu_attach_to_widget (GTK_MENU (menu), GTK_WIDGET (shell), NULL);
  g_signal_connect (menu, "selection-done",
                    G_CALLBACK (popup_closed),
                    NULL);
  gtk_widget_show_all (menu);
  gtk_menu_popup_at_pointer (GTK_MENU (menu), event);

  return TRUE;
}


/*  public functions  */

gboolean
gimp_display_shell_tool_popup (GimpDisplayShell *shell,
                               const GdkEvent   *event,
                               const GimpCoords *coords)
{
  GimpTool *tool;

  g_return_val_if_fail (GIMP_IS_DISPLAY_SHELL (shell), FALSE);

  tool = tool_manager_get_active (shell->display->gimp);

  if (GIMP_IS_BRUSH_TOOL (tool))
    {
      popup_brushes (shell, tool, event);
      return TRUE;
    }

  if (GIMP_IS_MOVE_TOOL (tool))
    return popup_layers (shell, event, coords);

  return FALSE;
}
