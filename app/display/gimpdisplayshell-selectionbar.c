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

/* gimpdisplayshell-selectionbar.c — A bar with the next steps, under the
 *                                   picture.
 *
 * exports: see gimpdisplayshell-selectionbar.h
 * related: app/display/gimpdisplayshell-selection.c (the outline),
 *          app/display/gimpdisplayshell-fillbox.c (takes the place of the bar),
 *          app/tools/gimptexttool-editor.c (another bar on the canvas)
 * rules:   The buttons only run actions, so that undo, shortcuts and what is
 *          possible at the moment are the same as in the menus.
 *          Never take the keyboard focus, the shortcuts of the tools need it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | selection bar | created
 *          claude-opus-5-6 | anthropic | 2027-01-01 | live selection brushes | "Add" and
 *          "Reduce"
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimpundo.h"
#include "core/gimpundostack.h"
#include "core/gimptoolinfo.h"
#include "core/gimptooloptions.h"

#include "text/gimptextlayer.h"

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
#include "gimpdisplayshell-momentbar.h"
#include "gimpdisplayshell-selectionbar.h"
#include "gimpdisplayshell-transform.h"

#include "gimp-intl.h"


#define DISTANCE 16  /*  from the picture  */
#define MARGIN    8  /*  from the edges of the view  */


#define QUIET_KEY   "gimp-selection-bar-quiet"
#define CUT_OUT_KEY "gimp-selection-bar-cut-out"
#define TOOL_KEY    "gimp-selection-bar-tool"   /*  what was used before  */
#define BUTTONS_KEY "gimp-selection-bar-buttons"

#define SPACING   2
#define MAX_ROWS  4

#define SMALLEST_BRUSH 20.0  /*  on the screen, smaller ones are made larger  */
#define GOOD_BRUSH     40.0


typedef enum
{
  WHEN_ALWAYS,
  WHEN_NOTHING_SELECTED,
  WHEN_SELECTED
} BarWhen;

typedef struct
{
  BarWhen      when;
  const gchar *group;
  const gchar *action;
  const gchar *label;    /*  NULL shows the icon of the action     */
  const gchar *tooltip;  /*  NULL shows the tooltip of the action  */
  gboolean     cut_out;  /*  hide all but what the action selects  */
  const gchar *icon;     /*  in front of the label, or NULL        */
  gint         brush;    /*  1 paints more to it, -1 takes away    */
} BarButton;


static const BarButton buttons[] =
{
  { WHEN_SELECTED, "tools",  "tools-paint-select",
    NC_("selection-bar", "Add"),
    N_("Drag over the picture to select more. The selection grows while you drag, "
       "and stops at edges"), FALSE, GIMP_ICON_SELECTION_ADD, 1 },
  { WHEN_SELECTED, "tools",  "tools-paint-select",
    NC_("selection-bar", "Reduce"),
    N_("Drag over what should not be selected. The selection shrinks while you "
       "drag"), FALSE, GIMP_ICON_SELECTION_SUBTRACT, -1 },
  { WHEN_ALWAYS,   "edit",   "edit-ai-fill",                     N_("AI Fill"),     NULL },
  { WHEN_ALWAYS,   "edit",   "edit-ask-qwen",                    N_("Ask Qwen"),    NULL },
  { WHEN_NOTHING_SELECTED, "select", "select-subject",      N_("Select Subject"),    NULL },
  { WHEN_NOTHING_SELECTED, "tools",  "tools-object-select", N_("Select Object"),     NULL },
  { WHEN_NOTHING_SELECTED, "select", "select-subject",      N_("Remove Background"),
    N_("Finds the main subject and hides everything else"), TRUE },
  { WHEN_SELECTED, "edit",   "edit-remove-object",               N_("Remove"),      NULL },
  { WHEN_SELECTED, "layers", "layers-adjustment-hue-saturation", N_("Recolor"),
    N_("Change the colors of what is selected. The picture itself stays as it "
       "is, the change is a layer of its own") },
  { WHEN_SELECTED, "layers", "layers-mask-from-selection",       N_("Mask"),        NULL },
  { WHEN_SELECTED, "select", "select-refine-edge",               N_("Refine Edge"), NULL },
  { WHEN_SELECTED, "layers", "layers-via-copy",                  NULL,              NULL },
  { WHEN_SELECTED, "select", "select-invert",                    NULL,              NULL },
  { WHEN_SELECTED, "select", "select-none",                      NULL,              NULL }
};


/*  private functions  */

static GimpToolInfo *
selection_bar_get_brush (GimpDisplayShell *shell)
{
  return gimp_get_tool_info (shell->display->gimp, "gimp-paint-select-tool");
}

/*  What the brush does at the moment, see BarButton. 0 if it is not used  */
static gint
selection_bar_get_brush_state (GimpDisplayShell *shell)
{
  GimpContext    *context = gimp_get_user_context (shell->display->gimp);
  GimpToolInfo   *brush   = selection_bar_get_brush (shell);
  GimpChannelOps  operation;

  if (! brush || gimp_context_get_tool (context) != brush)
    return 0;

  g_object_get (brush->tool_options, "operation", &operation, NULL);

  return operation == GIMP_CHANNEL_OP_SUBTRACT ? -1 : 1;
}

/*  "Add" and "Reduce" stay pressed while one paints. Another click gives the tool
 *  back that was used before.
 */
static void
selection_bar_brush_clicked (GtkWidget        *button,
                             GimpDisplayShell *shell)
{
  const BarButton *item    = g_object_get_data (G_OBJECT (button), "bar-button");
  Gimp            *gimp    = shell->display->gimp;
  GimpContext     *context = gimp_get_user_context (gimp);
  GimpImage       *image   = gimp_display_get_image (shell->display);
  GimpToolInfo    *brush   = selection_bar_get_brush (shell);
  GimpToolInfo    *tool    = gimp_context_get_tool (context);
  gint             state   = selection_bar_get_brush_state (shell);

  if (! brush || ! image)
    return;

  gimp_context_set_display (context, shell->display);

  if (state == item->brush)
    {
      tool = g_object_get_data (G_OBJECT (shell), TOOL_KEY);
      gimp_context_set_tool (context,
                             tool ? tool : gimp_get_tool_info (gimp,
                                                               "gimp-move-tool"));
    }
  else
    {
      GList   *drawables = gimp_image_get_selected_drawables (image);
      gboolean on_screen;
      gint     width;

      if (! state)
        g_object_set_data_full (G_OBJECT (shell), TOOL_KEY,
                                tool ? g_object_ref (tool) : NULL,
                                g_object_unref);

      g_object_get (brush->tool_options,
                    "screen-size",  &on_screen,
                    "stroke-width", &width,
                    NULL);

      /*  a brush for a small picture is hard to see on a large one  */
      if (! on_screen && width * shell->scale_x < SMALLEST_BRUSH)
        width = MIN (6000, ceil (GOOD_BRUSH / shell->scale_x));

      g_object_set (brush->tool_options,
                    "operation",    item->brush > 0 ? GIMP_CHANNEL_OP_ADD :
                                                      GIMP_CHANNEL_OP_SUBTRACT,
                    "mode",         0, /*  the brush, not the rectangle  */
                    "stroke-width", width,
                    NULL);

      /*  it needs one layer, or looks at all of them  */
      if (! drawables || drawables->next ||
          gimp_viewable_get_children (drawables->data))
        g_object_set (brush->tool_options, "sample-merged", TRUE, NULL);

      g_list_free (drawables);

      gimp_context_set_tool (context, brush);
    }

  gimp_display_shell_selection_bar_update (shell);
}

/*  "Remove Background": hides the rest once the subject is selected  */
static gboolean
selection_bar_cut_out_idle (gpointer data)
{
  GimpDisplayShell *shell = data;
  GimpImage        *image = gimp_display_get_image (shell->display);
  GimpUIManager    *manager;
  GimpUndo         *undo;

  if (! image || ! g_object_get_data (G_OBJECT (image), CUT_OUT_KEY))
    return G_SOURCE_REMOVE;

  g_object_set_data (G_OBJECT (image), CUT_OUT_KEY, NULL);

  /*  the search for the subject can be canceled, do not take another selection
   *  for it which was made later
   */
  undo = gimp_undo_stack_peek (gimp_image_get_undo_stack (image));

  if (! undo || g_strcmp0 (gimp_object_get_name (undo),
                           C_("undo-type", "Select Subject")))
    return G_SOURCE_REMOVE;

  manager = menus_get_image_manager_singleton (shell->display->gimp);

  gimp_context_set_display (gimp_get_user_context (shell->display->gimp),
                            shell->display);
  gimp_ui_manager_activate_action (manager, "layers", "layers-mask-from-selection");
  gimp_ui_manager_activate_action (manager, "select", "select-none");

  return G_SOURCE_REMOVE;
}

static void
selection_bar_clicked (GtkWidget        *button,
                       GimpDisplayShell *shell)
{
  const BarButton *item = g_object_get_data (G_OBJECT (button), "bar-button");
  Gimp            *gimp = shell->display->gimp;

  /*  the actions work on the active display  */
  gimp_context_set_display (gimp_get_user_context (gimp), shell->display);

  if (gimp_display_get_image (shell->display))
    g_object_set_data (G_OBJECT (gimp_display_get_image (shell->display)),
                       CUT_OUT_KEY, GINT_TO_POINTER (item->cut_out));

  /*  people and other large things are drawn over, with the box for AI Fill  */
  if (! strcmp (item->action, "edit-remove-object") &&
      gimp_display_shell_fill_box_remove (shell))
    return;

  gimp_ui_manager_activate_action (menus_get_image_manager_singleton (gimp),
                                   item->group, item->action);
}

static void
selection_bar_create (GimpDisplayShell *shell)
{
  GimpUIManager *manager;
  GtkWidget     *box;
  GtkWidget     *row;
  GPtrArray     *all = g_ptr_array_new ();
  gint           i;

  manager = menus_get_image_manager_singleton (shell->display->gimp);

  shell->selection_bar = gimp_overlay_frame_new ();
  gtk_container_set_border_width (GTK_CONTAINER (shell->selection_bar), 4);
  g_signal_connect (shell->selection_bar, "destroy",
                    G_CALLBACK (gtk_widget_destroyed),
                    &shell->selection_bar);

  g_object_set_data_full (G_OBJECT (shell->selection_bar), BUTTONS_KEY, all,
                          (GDestroyNotify) g_ptr_array_unref);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, SPACING);
  gtk_container_add (GTK_CONTAINER (shell->selection_bar), box);
  gtk_widget_show (box);

  /*  see selection_bar_arrange()  */
  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SPACING);
  gtk_widget_set_halign (row, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (box), row, FALSE, FALSE, 0);
  gtk_widget_show (row);

  for (i = 0; i < G_N_ELEMENTS (buttons); i++)
    {
      GimpAction *action;
      GtkWidget  *button;

      action = gimp_ui_manager_find_action (manager,
                                            buttons[i].group,
                                            buttons[i].action);
      if (! action)
        continue;

      if (buttons[i].brush)
        {
          button = gtk_toggle_button_new_with_label (g_dpgettext2 (NULL,
                                                                   "selection-bar",
                                                                   buttons[i].label));
          gtk_button_set_image (GTK_BUTTON (button),
                                gtk_image_new_from_icon_name (buttons[i].icon,
                                                              GTK_ICON_SIZE_MENU));
          gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);
        }
      else if (buttons[i].label)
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

      /*  what is not installed is not there, but can come later  */
      g_signal_connect_object (action, "notify::visible",
                               G_CALLBACK (gimp_display_shell_selection_bar_update),
                               shell, G_CONNECT_SWAPPED);
      g_object_set_data (G_OBJECT (button), "bar-action", action);
      g_object_set_data (G_OBJECT (button), "bar-button",
                         (gpointer) &buttons[i]);
      g_signal_connect (button, "clicked",
                        buttons[i].brush ?
                        G_CALLBACK (selection_bar_brush_clicked) :
                        G_CALLBACK (selection_bar_clicked),
                        shell);

      gtk_box_pack_start (GTK_BOX (row), button, FALSE, FALSE, 0);
      gtk_widget_show (button);
      g_ptr_array_add (all, button);
    }

  /*  another tool was chosen, or Ctrl is pressed while painting  */
  g_signal_connect_object (gimp_get_user_context (shell->display->gimp),
                           "tool-changed",
                           G_CALLBACK (gimp_display_shell_selection_bar_update),
                           shell, G_CONNECT_SWAPPED);
  if (selection_bar_get_brush (shell))
    g_signal_connect_object (selection_bar_get_brush (shell)->tool_options,
                             "notify::operation",
                             G_CALLBACK (gimp_display_shell_selection_bar_update),
                             shell, G_CONNECT_SWAPPED);

  gimp_overlay_box_add_child (GIMP_OVERLAY_BOX (shell->canvas),
                              shell->selection_bar, 0.0, 0.0);
  gimp_overlay_box_set_child_opacity (GIMP_OVERLAY_BOX (shell->canvas),
                                      shell->selection_bar, 0.95);
}

/*  The buttons are for photos. In Easy Mode they do not cover the words, or the
 *  handles around them, while a text is worked on.
 */
static gboolean
selection_bar_is_in_the_way (GimpDisplayShell *shell,
                             GimpImage        *image)
{
  GimpGuiConfig *config = GIMP_GUI_CONFIG (shell->display->gimp->config);
  GList         *layers = gimp_image_get_selected_layers (image);

  /*  the bar above the picture has these there  */
  if (gimp_gui_config_get_layout (config) == GIMP_LAYOUT_STUDIO &&
      gimp_channel_is_empty (gimp_image_get_mask (image)))
    return TRUE;

  return (config->single_window_mode && config->easy_layout &&
          layers && ! layers->next                          &&
          gimp_item_is_text_layer (layers->data)            &&
          gimp_channel_is_empty (gimp_image_get_mask (image)));
}

static gboolean
selection_bar_is_possible (GimpDisplayShell *shell)
{
  GimpImage *image = gimp_display_get_image (shell->display);

  return (image                                             &&
          ! g_object_get_data (G_OBJECT (image), QUIET_KEY) &&
          shell->selection_bar_wanted                       &&
          shell->display->config->show_selection_bar        &&
          ! shell->grab_seat                                &&
          ! selection_bar_is_in_the_way (shell, image)      &&
          /*  the selection is still being worked on. What is shown under
           *  the pointer is not that: the bar has to stay, to be reached
           */
          (! shell->mask || shell->mask_is_hover));
}

/*  Where the picture is in the view  */
static gboolean
selection_bar_get_picture (GimpDisplayShell *shell,
                           GdkRectangle     *picture)
{
  GimpImage *image = gimp_display_get_image (shell->display);
  gdouble    x1, y1, x2, y2;

  if (! image)
    return FALSE;

  gimp_display_shell_transform_bounds (shell,
                                       0, 0,
                                       gimp_image_get_width  (image),
                                       gimp_image_get_height (image),
                                       &x1, &y1, &x2, &y2);

  picture->x      = floor (x1);
  picture->y      = floor (y1);
  picture->width  = MAX (1, ceil (x2) - picture->x);
  picture->height = MAX (1, ceil (y2) - picture->y);

  return TRUE;
}

/*  Only the buttons for what can be done now  */
static void
selection_bar_show_buttons (GimpDisplayShell *shell)
{
  GimpImage *image = gimp_display_get_image (shell->display);
  GPtrArray *all   = g_object_get_data (G_OBJECT (shell->selection_bar), BUTTONS_KEY);
  gboolean   empty = gimp_channel_is_empty (gimp_image_get_mask (image));
  gint       state = selection_bar_get_brush_state (shell);
  gint       i;

  for (i = 0; i < all->len; i++)
    {
      GtkWidget       *button = g_ptr_array_index (all, i);
      const BarButton *item   = g_object_get_data (G_OBJECT (button), "bar-button");
      GimpAction      *action = g_object_get_data (G_OBJECT (button), "bar-action");

      if (item->brush)
        {
          g_signal_handlers_block_by_func (button,
                                           selection_bar_brush_clicked, shell);
          gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button),
                                        state == item->brush);
          g_signal_handlers_unblock_by_func (button,
                                             selection_bar_brush_clicked, shell);
        }

      /*  with the brush one can also begin again with nothing  */
      gtk_widget_set_visible (button,
                              gimp_action_get_visible (action) &&
                              (item->when == WHEN_ALWAYS ||
                               (item->brush && state)    ||
                               (item->when == WHEN_NOTHING_SELECTED) == empty));
    }
}

/*  With large letters, or in a small window, the bar gets more than one row  */
static void
selection_bar_arrange (GimpDisplayShell *shell)
{
  GPtrArray *all   = g_object_get_data (G_OBJECT (shell->selection_bar), BUTTONS_KEY);
  GtkWidget *box   = gtk_bin_get_child (GTK_BIN (shell->selection_bar));
  gint       room  = shell->disp_width - 2 * MARGIN - 24;
  gint       total = 0;
  gint       used  = 0;
  gint       row   = 0;
  GtkWidget *rows[MAX_ROWS];
  GList     *children;
  gint       n_rows, width, i;

  for (i = 0; i < all->len; i++)
    if (gtk_widget_get_visible (g_ptr_array_index (all, i)))
      {
        gtk_widget_get_preferred_width (g_ptr_array_index (all, i), NULL, &width);
        total += width + SPACING;
      }

  n_rows = CLAMP ((total + MAX (room, 1) - 1) / MAX (room, 1), 1, MAX_ROWS);

  children = gtk_container_get_children (GTK_CONTAINER (box));

  for (i = 0; i < MAX_ROWS; i++)
    {
      rows[i] = g_list_nth_data (children, i);

      if (! rows[i])
        {
          rows[i] = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SPACING);
          gtk_widget_set_halign (rows[i], GTK_ALIGN_CENTER);
          gtk_box_pack_start (GTK_BOX (box), rows[i], FALSE, FALSE, 0);
        }
    }

  g_list_free (children);

  for (i = 0; i < all->len; i++)
    {
      GtkWidget *button = g_ptr_array_index (all, i);

      if (gtk_widget_get_visible (button))
        {
          gtk_widget_get_preferred_width (button, NULL, &width);
          width += SPACING;

          /*  all rows are about as long as each other  */
          if (used > 0 && row < MAX_ROWS - 1 &&
              (used + width > room || used + width / 2 > total / n_rows))
            {
              row++;
              used = 0;
            }

          used += width;
        }

      if (gtk_widget_get_parent (button) != rows[row])
        {
          g_object_ref (button);
          gtk_container_remove (GTK_CONTAINER (gtk_widget_get_parent (button)),
                                button);
          gtk_box_pack_start (GTK_BOX (rows[row]), button, FALSE, FALSE, 0);
          g_object_unref (button);
        }

      gtk_box_reorder_child (GTK_BOX (rows[row]), button, i);
    }

  for (i = 0; i < MAX_ROWS; i++)
    gtk_widget_set_visible (rows[i], i <= row);
}

static gboolean
selection_bar_idle (gpointer data)
{
  GimpDisplayShell *shell = data;
  GdkRectangle      picture;
  gboolean          visible;
  gboolean          moment;

  shell->selection_bar_idle_id = 0;

  if (shell->fill_box)
    gimp_display_shell_fill_box_place (shell,
                                       selection_bar_get_picture (shell,
                                                                  &picture) ?
                                       &picture : NULL);

  /*  a title that moves needs its slider more than the photo its buttons  */
  moment = gimp_display_shell_moment_bar_place (shell,
                                                (! shell->fill_box           &&
                                                 shell->selection_bar_wanted &&
                                                 selection_bar_get_picture (shell,
                                                                            &picture)) ?
                                                &picture : NULL);

  visible = (! moment                          &&
             ! shell->fill_box                 &&
             selection_bar_is_possible (shell) &&
             selection_bar_get_picture (shell, &picture));

  if (visible)
    {
      GtkRequisition size;
      gint           x, y;

      if (! shell->selection_bar)
        selection_bar_create (shell);

      selection_bar_show_buttons (shell);
      selection_bar_arrange (shell);

      /*  hidden widgets have no size  */
      gtk_widget_show (shell->selection_bar);
      gtk_widget_get_preferred_size (shell->selection_bar, &size, NULL);

      visible = gimp_selection_bar_place (&picture,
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

static void
selection_bar_mask_changed (GimpImage        *image,
                            GimpDisplayShell *shell)
{
  if (g_object_get_data (G_OBJECT (image), CUT_OUT_KEY))
    g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, selection_bar_cut_out_idle,
                     g_object_ref (shell), g_object_unref);

  gimp_display_shell_selection_bar_update (shell);
}

/*  public functions  */

void
gimp_display_shell_selection_bar_connect (GimpDisplayShell *shell,
                                          GimpImage        *image)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));
  g_return_if_fail (GIMP_IS_IMAGE (image));

  g_signal_connect (image, "mask-changed",
                    G_CALLBACK (selection_bar_mask_changed),
                    shell);
  g_signal_connect_swapped (image, "size-changed",
                            G_CALLBACK (gimp_display_shell_selection_bar_update),
                            shell);
  g_signal_connect_swapped (image, "selected-layers-changed",
                            G_CALLBACK (gimp_display_shell_selection_bar_update),
                            shell);
  /*  a title gets a style, or another moment  */
  g_signal_connect_swapped (image, "undo-event",
                            G_CALLBACK (gimp_display_shell_selection_bar_update),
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

  shell->selection_bar_wanted = TRUE;

  gimp_display_shell_selection_bar_update (shell);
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
  g_signal_handlers_disconnect_by_func (image,
                                        gimp_display_shell_selection_bar_update,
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
      (shell->selection_bar_wanted || shell->selection_bar || shell->fill_box ||
       shell->moment_bar))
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
  gimp_display_shell_moment_bar_free (shell);
}

gboolean
gimp_selection_bar_place (const GdkRectangle *picture,
                          gint                view_width,
                          gint                view_height,
                          gint                bar_width,
                          gint                bar_height,
                          gint               *x,
                          gint               *y)
{
  const GdkRectangle view = { 0, 0, view_width, view_height };
  GdkRectangle       visible;
  gint               below, lowest;

  g_return_val_if_fail (picture != NULL && x != NULL && y != NULL, FALSE);

  if (! gdk_rectangle_intersect (picture, &view, &visible))
    return FALSE;

  *x = visible.x + (visible.width - bar_width) / 2;
  *x = MAX (MARGIN, MIN (*x, view_width - bar_width - MARGIN));

  below  = picture->y + picture->height + DISTANCE;
  lowest = view_height - bar_height - MARGIN;

  *y = MAX (MARGIN, MIN (below, lowest));

  return TRUE;
}

void
gimp_selection_bar_set_quiet (GimpImage *image,
                              gboolean   quiet)
{
  g_return_if_fail (GIMP_IS_IMAGE (image));

  g_object_set_data (G_OBJECT (image), QUIET_KEY, GINT_TO_POINTER (quiet));
}
