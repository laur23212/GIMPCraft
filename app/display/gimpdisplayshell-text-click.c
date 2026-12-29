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
/* gimpdisplayshell-text-click.c — Two clicks on a text edit it, with any tool.
 *
 * exports: see gimpdisplayshell-text-click.h
 * related: app/display/gimpeasytitles.c — starts typing in a title the same way
 * rules:   The first click has gone to the chosen tool already. What it did to
 *          the image, like a dot of the brush, is undone. The text tool keeps
 *          its own clicks. With the Move tool the first click shows the box of
 *          a text, and the next one types there.
 * agent:   claude-sonnet-5-6 | anthropic | 2026-12-28 | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "display-types.h"
#include "tools/tools-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-frames.h"
#include "core/gimpimage-pick-item.h"
#include "core/gimpimage-undo.h"
#include "core/gimpprogress.h"
#include "core/gimptoolinfo.h"
#include "core/gimpundostack.h"

#include "text/gimptextlayer.h"

#include "file/file-open.h"

#include "tools/gimpdrawtool.h"
#include "tools/gimptexttool.h"
#include "tools/gimptexttool-editor.h"
#include "tools/tool_manager.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-text-click.h"
#include "gimpdisplayshell-transform.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


typedef struct
{
  guint32    time;
  gdouble    x;
  gdouble    y;
  GimpImage *image;  /*  only compared                        */
  GimpUndo  *undo;   /*  the last step before the first click  */
} FirstClick;


void
gimp_display_shell_text_edit (GimpDisplayShell *shell,
                              GimpLayer        *layer,
                              const GimpCoords *coords)
{
  Gimp         *gimp      = shell->display->gimp;
  GimpContext  *context   = gimp_get_user_context (gimp);
  GimpToolInfo *tool_info = gimp_get_tool_info (gimp, "gimp-text-tool");
  GimpTool     *tool;

  if (! tool_info)
    return;

  gimp_context_set_display (context, shell->display);
  gimp_context_set_tool (context, tool_info);
  tool = tool_manager_get_active (gimp);

  if (GIMP_IS_TEXT_TOOL (tool) &&
      gimp_text_tool_set_layer (GIMP_TEXT_TOOL (tool), layer))
    {
      GtkTextBuffer *buffer = GTK_TEXT_BUFFER (GIMP_TEXT_TOOL (tool)->buffer);
      GtkTextIter    start, end;

      /*  typing replaces the words, a click places the cursor  */
      gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

      gtk_text_buffer_get_bounds (buffer, &start, &end);
      gtk_text_buffer_select_range (buffer, &start, &end);

      if (coords)
        {
          gint x, y;

          gimp_item_get_offset (GIMP_ITEM (layer), &x, &y);
          gimp_text_tool_editor_button_press (GIMP_TEXT_TOOL (tool),
                                              coords->x - x, coords->y - y,
                                              GIMP_BUTTON_PRESS_NORMAL);
        }

      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

      gtk_widget_grab_focus (shell->canvas);

      /*  a click beside it goes back to choosing things  */
      g_object_set_data (G_OBJECT (shell), "gimp-click-edit", layer);
    }
}

static gboolean
text_done_idle (gpointer data)
{
  GimpDisplayShell *shell = data;

  if (shell->display)
    {
      Gimp         *gimp = shell->display->gimp;
      GimpToolInfo *move = gimp_get_tool_info (gimp, "gimp-move-tool");

      g_object_set_data (G_OBJECT (shell), "gimp-click-edit", NULL);

      if (move && GIMP_IS_TEXT_TOOL (tool_manager_get_active (gimp)))
        gimp_context_set_tool (gimp_get_user_context (gimp), move);
    }

  g_object_unref (shell);

  return G_SOURCE_REMOVE;
}

gboolean
gimp_display_shell_text_done (GimpDisplayShell *shell)
{
  g_return_val_if_fail (GIMP_IS_DISPLAY_SHELL (shell), FALSE);

  if (! g_object_get_data (G_OBJECT (shell), "gimp-click-edit"))
    return FALSE;

  /*  not at once: it is the text tool that calls this  */
  g_idle_add (text_done_idle, g_object_ref (shell));

  return TRUE;
}

/*  only one dialog can be open, and what it is for can be gone meanwhile  */
static GWeakRef fill_shell;
static GWeakRef fill_frame;

static void
fill_frame_chosen (GSList   *files,
                   gpointer  data)
{
  GimpDisplayShell *shell = g_weak_ref_get (&fill_shell);
  GimpLayer        *frame = g_weak_ref_get (&fill_frame);

  if (shell && shell->display && frame &&
      gimp_item_is_attached (GIMP_ITEM (frame)))
    {
      Gimp              *gimp    = shell->display->gimp;
      GimpImage         *image   = gimp_item_get_image (GIMP_ITEM (frame));
      GimpPDBStatusType  status;
      GError            *error   = NULL;
      GList             *layers;

      layers = file_open_layers (gimp, gimp_get_user_context (gimp),
                                 GIMP_PROGRESS (shell->display),
                                 image, FALSE, FALSE, files->data,
                                 GIMP_RUN_INTERACTIVE,
                                 NULL, &status, &error);
      if (layers)
        {
          gimp_frame_set_contents (frame, layers);
          gimp_image_set_selected_layers (image, layers);
          g_list_free (layers);
          gimp_image_flush (image);
        }
      else if (status != GIMP_PDB_CANCEL)
        {
          gimp_message (gimp, G_OBJECT (shell->display), GIMP_MESSAGE_ERROR,
                        _("Opening '%s' failed:\n\n%s"),
                        gimp_file_get_utf8_name (files->data),
                        error ? error->message : "");
        }
      g_clear_error (&error);
    }

  g_clear_object (&shell);
  g_clear_object (&frame);
}

void
gimp_display_shell_fill_frame (GimpDisplayShell *shell,
                               GimpLayer        *frame)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));
  g_return_if_fail (GIMP_IS_LAYER (frame));

  g_weak_ref_set (&fill_shell, shell);
  g_weak_ref_set (&fill_frame, frame);

  gimp_easy_choose_picture (GTK_WIDGET (shell), _("Choose a Photo"),
                                fill_frame_chosen, NULL);
}

/*  After a click started the typing, a click beside the text is meant for
 *  what is there, not for a new text
 */
static void
text_click_leave (GimpDisplayShell *shell,
                  GimpTextTool     *text_tool,
                  const GimpCoords *coords)
{
  Gimp         *gimp  = shell->display->gimp;
  GimpLayer    *layer = g_object_get_data (G_OBJECT (shell), "gimp-click-edit");
  GimpToolInfo *move  = gimp_get_tool_info (gimp, "gimp-move-tool");
  GimpItem     *item;
  gdouble       margin_x, margin_y;
  gint          x, y;
  GimpGuiConfig *config;
  gboolean       easy;

  /*  in Easy Mode this is so for every text, the Text page has a button for a
   *  new one
   */
  config = GIMP_GUI_CONFIG (gimp->config);
  easy   = config->single_window_mode && config->easy_layout;

  if (! text_tool->layer || ! move ||
      (! easy && (GimpLayer *) text_tool->layer != layer))
    return;

  item     = GIMP_ITEM (text_tool->layer);
  margin_x = FUNSCALEX (shell, 16);
  margin_y = FUNSCALEY (shell, 16);
  gimp_item_get_offset (item, &x, &y);

  if (coords->x >= x - margin_x                               &&
      coords->y >= y - margin_y                               &&
      coords->x <  x + gimp_item_get_width  (item) + margin_x &&
      coords->y <  y + gimp_item_get_height (item) + margin_y)
    return;

  g_object_set_data (G_OBJECT (shell), "gimp-click-edit", NULL);
  gimp_context_set_tool (gimp_get_user_context (gimp), move);
}

static gboolean
text_click_is_second (GimpDisplayShell     *shell,
                      const FirstClick     *first,
                      const GdkEventButton *event)
{
  gint max_time;
  gint max_distance;

  g_object_get (gtk_widget_get_settings (shell->canvas),
                "gtk-double-click-time",     &max_time,
                "gtk-double-click-distance", &max_distance,
                NULL);

  return (event->time - first->time <= max_time      &&
          fabs (event->x - first->x) <= max_distance &&
          fabs (event->y - first->y) <= max_distance);
}

gboolean
gimp_display_shell_text_click (GimpDisplayShell     *shell,
                               const GdkEventButton *event,
                               const GimpCoords     *coords)
{
  GimpImage     *image = gimp_display_get_image (shell->display);
  GimpTool      *tool  = tool_manager_get_active (shell->display->gimp);
  GimpTextLayer *layer;
  FirstClick    *first;
  GimpUndo      *undo;

  if (image && GIMP_IS_TEXT_TOOL (tool))
    {
      /*  the first click of the two put the cursor there  */
      first = g_object_get_data (G_OBJECT (shell), "gimp-first-click");

      if (first && first->image == image                    &&
          g_object_get_data (G_OBJECT (shell), "gimp-click-edit") &&
          text_click_is_second (shell, first, event))
        {
          GtkTextBuffer *buffer = GTK_TEXT_BUFFER (GIMP_TEXT_TOOL (tool)->buffer);
          GtkTextIter    start, end;

          first->image = NULL;
          gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
          gtk_text_buffer_get_bounds (buffer, &start, &end);
          gtk_text_buffer_select_range (buffer, &start, &end);
          gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
          return TRUE;
        }

      text_click_leave (shell, GIMP_TEXT_TOOL (tool), coords);
    }

  tool = tool_manager_get_active (shell->display->gimp);

  if (! image || GIMP_IS_TEXT_TOOL (tool) ||
      (event->state & (GDK_SHIFT_MASK | GDK_CONTROL_MASK | GDK_MOD1_MASK)))
    return FALSE;

  first = g_object_get_data (G_OBJECT (shell), "gimp-first-click");

  if (! first)
    {
      first = g_new0 (FirstClick, 1);
      g_object_set_data_full (G_OBJECT (shell), "gimp-first-click",
                              first, g_free);
    }

  undo = gimp_undo_stack_peek (gimp_image_get_undo_stack (image));

  if (first->image == image                    &&
      text_click_is_second (shell, first, event) &&
      (layer = gimp_image_pick_text_layer (image, coords->x, coords->y)))
    {
      first->image = NULL;

      if (undo && undo != first->undo)
        {
          gimp_image_undo (image);
          gimp_image_flush (image);
        }

      gimp_display_shell_text_edit (shell, GIMP_LAYER (layer), NULL);

      return TRUE;
    }

  first->time  = event->time;
  first->x     = event->x;
  first->y     = event->y;
  first->image = image;
  first->undo  = undo;

  return FALSE;
}
