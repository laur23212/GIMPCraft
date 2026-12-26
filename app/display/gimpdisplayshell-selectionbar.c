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

/* gimpdisplayshell-selectionbar.c — A bar with the next steps, next to the
 *                                   selection.
 *
 * exports: see gimpdisplayshell-selectionbar.h
 * related: app/display/gimpdisplayshell-selection.c (the outline),
 *          app/display/gimpdisplayshell-fillbox.c (takes the place of the bar),
 *          app/tools/gimptexttool-editor.c (another bar on the canvas)
 * rules:   The buttons only run actions, so that undo, shortcuts and what is
 *          possible at the moment are the same as in the menus.
 *          Never take the keyboard focus, the shortcuts of the tools need it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | selection bar | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "config/gimpdisplayconfig.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimptoolinfo.h"

#include "menus/menus.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpoverlaybox.h"
#include "widgets/gimpoverlayframe.h"
#include "widgets/gimpuimanager.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-appearance.h"
#include "gimpdisplayshell-fillbox.h"
#include "gimpdisplayshell-selectionbar.h"
#include "gimpdisplayshell-transform.h"

#include "gimp-intl.h"


#define DISTANCE 16  /*  from the selection  */
#define MARGIN    8  /*  from the edges of the view  */


#define QUIET_KEY "gimp-selection-bar-quiet"


typedef struct
{
  const gchar *group;
  const gchar *action;
  const gchar *label;    /*  NULL shows the icon of the action     */
  const gchar *tooltip;  /*  NULL shows the tooltip of the action  */
} BarButton;


static const BarButton buttons[] =
{
  { "edit",   "edit-ai-fill",                     N_("AI Fill"),     NULL },
  { "layers", "layers-adjustment-hue-saturation", N_("Recolor"),
    N_("Change the colors of what is selected. The picture itself stays as it "
       "is, the change is a layer of its own") },
  { "layers", "layers-mask-from-selection",       N_("Mask"),        NULL },
  { "select", "select-refine-edge",               N_("Refine Edge"), NULL },
  { "layers", "layers-via-copy",                  NULL,              NULL },
  { "select", "select-invert",                    NULL,              NULL },
  { "select", "select-none",                      NULL,              NULL }
};


/*  private functions  */

static void
selection_bar_clicked (GtkWidget        *button,
                       GimpDisplayShell *shell)
{
  const BarButton *item = g_object_get_data (G_OBJECT (button), "bar-button");
  Gimp            *gimp = shell->display->gimp;

  /*  the actions work on the active display  */
  gimp_context_set_display (gimp_get_user_context (gimp), shell->display);

  gimp_ui_manager_activate_action (menus_get_image_manager_singleton (gimp),
                                   item->group, item->action);
}

static void
selection_bar_create (GimpDisplayShell *shell)
{
  GimpUIManager *manager;
  GtkWidget     *box;
  gint           i;

  manager = menus_get_image_manager_singleton (shell->display->gimp);

  shell->selection_bar = gimp_overlay_frame_new ();
  gtk_container_set_border_width (GTK_CONTAINER (shell->selection_bar), 4);
  g_signal_connect (shell->selection_bar, "destroy",
                    G_CALLBACK (gtk_widget_destroyed),
                    &shell->selection_bar);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
  gtk_container_add (GTK_CONTAINER (shell->selection_bar), box);
  gtk_widget_show (box);

  for (i = 0; i < G_N_ELEMENTS (buttons); i++)
    {
      GimpAction *action;
      GtkWidget  *button;

      action = gimp_ui_manager_find_action (manager,
                                            buttons[i].group,
                                            buttons[i].action);
      if (! action)
        continue;

      if (buttons[i].label)
        button = gtk_button_new_with_label (gettext (buttons[i].label));
      else
        button = gtk_button_new_from_icon_name (gimp_action_get_icon_name (action),
                                                GTK_ICON_SIZE_MENU);

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_can_focus (button, FALSE);
      gtk_widget_set_focus_on_click (button, FALSE);

      if (buttons[i].tooltip)
        gimp_help_set_help_data (button, gettext (buttons[i].tooltip), NULL);
      else
        gimp_widget_set_accel_help (button, action);

      g_object_bind_property (action, "sensitive",
                              button, "sensitive",
                              G_BINDING_SYNC_CREATE);

      g_object_set_data (G_OBJECT (button), "bar-button",
                         (gpointer) &buttons[i]);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (selection_bar_clicked),
                        shell);

      gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
      gtk_widget_show (button);
    }

  gimp_overlay_box_add_child (GIMP_OVERLAY_BOX (shell->canvas),
                              shell->selection_bar, 0.0, 0.0);
  gimp_overlay_box_set_child_opacity (GIMP_OVERLAY_BOX (shell->canvas),
                                      shell->selection_bar, 0.95);
}

static gboolean
selection_bar_is_possible (GimpDisplayShell *shell)
{
  GimpImage *image = gimp_display_get_image (shell->display);

  return (image                                             &&
          ! g_object_get_data (G_OBJECT (image), QUIET_KEY) &&
          shell->selection_bar_wanted                       &&
          shell->display->config->show_selection_bar        &&
          gimp_display_shell_get_show_selection (shell)     &&
          ! shell->grab_seat                                &&
          ! shell->mask);  /*  the selection is still being worked on  */
}

/*  Whether something is selected, and where it is  */
static gboolean
selection_bar_get_selection (GimpDisplayShell *shell,
                             GdkRectangle     *selection)
{
  GimpImage *image = gimp_display_get_image (shell->display);
  gint       x, y, width, height;
  gdouble    x1, y1, x2, y2;

  if (! image)
    return FALSE;

  if (! gimp_item_bounds (GIMP_ITEM (gimp_image_get_mask (image)),
                          &x, &y, &width, &height))
    return FALSE;

  gimp_display_shell_transform_bounds (shell,
                                       x, y, x + width, y + height,
                                       &x1, &y1, &x2, &y2);

  selection->x      = floor (x1);
  selection->y      = floor (y1);
  selection->width  = MAX (1, ceil (x2) - selection->x);
  selection->height = MAX (1, ceil (y2) - selection->y);

  return TRUE;
}

static gboolean
selection_bar_idle (gpointer data)
{
  GimpDisplayShell *shell = data;
  GdkRectangle      selection;
  gboolean          visible;

  shell->selection_bar_idle_id = 0;

  if (shell->fill_box)
    gimp_display_shell_fill_box_place (shell,
                                       selection_bar_get_selection (shell,
                                                                    &selection) ?
                                       &selection : NULL);

  visible = (! shell->fill_box                 &&
             selection_bar_is_possible (shell) &&
             selection_bar_get_selection (shell, &selection));

  if (visible)
    {
      GtkRequisition size;
      gint           x, y;

      if (! shell->selection_bar)
        selection_bar_create (shell);

      /*  hidden widgets have no size  */
      gtk_widget_show (shell->selection_bar);
      gtk_widget_get_preferred_size (shell->selection_bar, &size, NULL);

      visible = gimp_selection_bar_place (&selection,
                                          shell->disp_width, shell->disp_height,
                                          size.width, size.height,
                                          &x, &y);
      if (visible)
        gimp_overlay_box_set_child_position (GIMP_OVERLAY_BOX (shell->canvas),
                                             shell->selection_bar, x, y);
    }

  if (! visible && shell->selection_bar)
    gtk_widget_hide (shell->selection_bar);

  return G_SOURCE_REMOVE;
}

/*  The names, because the tools are built on top of the display  */
static gboolean
selection_bar_tool_selects (GimpToolInfo *tool_info)
{
  const gchar *names[] = { "GimpSelectionTool", "GimpPaintSelectTool" };
  gint         i;

  for (i = 0; tool_info && i < G_N_ELEMENTS (names); i++)
    {
      GType type = g_type_from_name (names[i]);

      if (type && g_type_is_a (tool_info->tool_type, type))
        return TRUE;
    }

  return FALSE;
}

static void
selection_bar_mask_changed (GimpImage        *image,
                            GimpDisplayShell *shell)
{
  shell->selection_bar_wanted = TRUE;

  gimp_display_shell_selection_bar_update (shell);
}

static void
selection_bar_tool_changed (GimpContext      *context,
                            GimpToolInfo     *tool_info,
                            GimpDisplayShell *shell)
{
  shell->selection_bar_wanted = selection_bar_tool_selects (tool_info);

  gimp_display_shell_selection_bar_update (shell);
}


/*  public functions  */

void
gimp_display_shell_selection_bar_connect (GimpDisplayShell *shell,
                                          GimpImage        *image)
{
  GimpContext *context;

  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));
  g_return_if_fail (GIMP_IS_IMAGE (image));

  context = gimp_get_user_context (shell->display->gimp);

  g_signal_connect (image, "mask-changed",
                    G_CALLBACK (selection_bar_mask_changed),
                    shell);
  g_signal_connect (context, "tool-changed",
                    G_CALLBACK (selection_bar_tool_changed),
                    shell);
  g_signal_connect_swapped (shell->display->config,
                            "notify::show-selection-bar",
                            G_CALLBACK (gimp_display_shell_selection_bar_update),
                            shell);
  g_signal_connect (shell, "scaled",
                    G_CALLBACK (gimp_display_shell_selection_bar_update),
                    NULL);
  g_signal_connect (shell, "scrolled",
                    G_CALLBACK (gimp_display_shell_selection_bar_update),
                    NULL);
  g_signal_connect (shell, "rotated",
                    G_CALLBACK (gimp_display_shell_selection_bar_update),
                    NULL);

  selection_bar_tool_changed (context, gimp_context_get_tool (context), shell);
}

void
gimp_display_shell_selection_bar_disconnect (GimpDisplayShell *shell,
                                             GimpImage        *image)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));
  g_return_if_fail (GIMP_IS_IMAGE (image));

  gimp_display_shell_fill_box_close (shell);

  g_signal_handlers_disconnect_by_func (image,
                                        selection_bar_mask_changed,
                                        shell);
  g_signal_handlers_disconnect_by_func (gimp_get_user_context (shell->display->gimp),
                                        selection_bar_tool_changed,
                                        shell);
  g_signal_handlers_disconnect_by_func (shell->display->config,
                                        gimp_display_shell_selection_bar_update,
                                        shell);
  g_signal_handlers_disconnect_by_func (shell,
                                        gimp_display_shell_selection_bar_update,
                                        NULL);

  shell->selection_bar_wanted = FALSE;

  gimp_display_shell_selection_bar_update (shell);
}

void
gimp_display_shell_selection_bar_update (GimpDisplayShell *shell)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  if (! shell->selection_bar_idle_id &&
      (shell->selection_bar_wanted || shell->selection_bar || shell->fill_box))
    {
      /*  before the next redraw, or the bar would lag behind the picture  */
      shell->selection_bar_idle_id =
        g_idle_add_full (G_PRIORITY_HIGH_IDLE, selection_bar_idle, shell, NULL);
    }
}

void
gimp_display_shell_selection_bar_free (GimpDisplayShell *shell)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  shell->selection_bar_wanted = FALSE;

  g_clear_handle_id (&shell->selection_bar_idle_id, g_source_remove);
  g_clear_pointer (&shell->selection_bar, gtk_widget_destroy);
}

gboolean
gimp_selection_bar_place (const GdkRectangle *selection,
                          gint                view_width,
                          gint                view_height,
                          gint                bar_width,
                          gint                bar_height,
                          gint               *x,
                          gint               *y)
{
  const GdkRectangle view = { 0, 0, view_width, view_height };
  GdkRectangle       visible;
  gint               below, above, lowest;

  g_return_val_if_fail (selection != NULL && x != NULL && y != NULL, FALSE);

  if (! gdk_rectangle_intersect (selection, &view, &visible))
    return FALSE;

  *x = visible.x + (visible.width - bar_width) / 2;
  *x = MAX (MARGIN, MIN (*x, view_width - bar_width - MARGIN));

  below  = selection->y + selection->height + DISTANCE;
  above  = selection->y - DISTANCE - bar_height;
  lowest = view_height - bar_height - MARGIN;

  if (below <= lowest)
    *y = MAX (MARGIN, below);
  else if (above >= MARGIN)
    *y = MIN (above, lowest);
  else
    *y = MAX (MARGIN, lowest);

  return TRUE;
}

void
gimp_selection_bar_set_quiet (GimpImage *image,
                              gboolean   quiet)
{
  g_return_if_fail (GIMP_IS_IMAGE (image));

  g_object_set_data (G_OBJECT (image), QUIET_KEY, GINT_TO_POINTER (quiet));
}
