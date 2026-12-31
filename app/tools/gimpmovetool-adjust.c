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
/* gimpmovetool-adjust.c — What the Move tool does like other layout editors.
 *
 * exports: see gimpmovetool-adjust.h
 * related: app/core/gimpimage-frames.c — the picture areas of templates
 * rules:   A photo in a frame must always cover the frame, else the group
 *          shrinks and its mask is cut. A text stays a text when resized.
 * agent:   claude-sonnet-5-6 | anthropic | 2026-12-28 | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "config/gimpdisplayconfig.h"
#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimp-transform-utils.h"
#include "core/gimpgrouplayer.h"
#include "core/gimpadjustmentlayer.h"
#include "core/gimpchannel.h"
#include "core/gimpimage.h"
#include "core/gimpimage-frames.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-pick-item.h"
#include "core/gimpimage-titles.h"
#include "core/gimpimage-undo.h"
#include "core/gimpimage-undo-push.h"
#include "core/gimplayer.h"
#include "core/gimppickable.h"

#include "text/gimptext.h"
#include "text/gimptextbox.h"
#include "text/gimptextlayer.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimpdisplayshell-appearance.h"
#include "display/gimpdisplayshell-text-click.h"
#include "display/gimpdisplayshell-transform.h"

#include "gimpdrawtool.h"
#include "gimpmoveoptions.h"
#include "gimpmovetool.h"
#include "gimpmovetool-adjust.h"
#include "gimptexttool.h"
#include "gimptexttool-editor.h"
#include "gimptoolcontrol.h"
#include "tool_manager.h"

#include "gimp-intl.h"


#define HANDLE   13
#define TURN_DISTANCE 26
#define MIN_SIZE 8.0

typedef enum
{
  DRAG_NONE,
  DRAG_RESIZE,  /*  by a corner                          */
  DRAG_WRAP,    /*  a text, by its left or right side    */
  DRAG_TURN,    /*  a text, by the circle above it       */
  DRAG_PHOTO,   /*  a photo inside its frame             */
  DRAG_TEXT,    /*  moves a text, a second click types   */
  DRAG_NOTHING  /*  the photo below all stays put        */
} DragMode;

/*  after the corners, which are 0 to 3, clockwise from the top left  */
enum
{
  HANDLE_LEFT = 4,
  HANDLE_RIGHT,
  HANDLE_TURN
};

typedef struct
{
  DragMode   mode;
  GimpLayer *layer;
  gint       corner;
  gdouble    press_x;
  gdouble    press_y;
  gint       off_x, off_y;  /*  of the layer, when the button went down   */
  gint       width, height;
  gdouble    new_x, new_y;  /*  where it goes                             */
  gdouble    new_width, new_height;
  gboolean   moved;
  gboolean   was_selected;  /*  before the button went down               */
  gdouble    angle;
  GimpText  *before;        /*  a text while it gets another size         */
} Adjust;


static Adjust *
adjust_get (GimpTool *tool)
{
  Adjust *adjust = g_object_get_data (G_OBJECT (tool), "gimp-move-adjust");

  if (! adjust)
    {
      adjust = g_new0 (Adjust, 1);
      g_object_set_data_full (G_OBJECT (tool), "gimp-move-adjust",
                              adjust, g_free);
    }

  return adjust;
}

/*  The frame which shows @layer, or NULL  */
static GimpLayer *
adjust_frame (GimpLayer     *layer,
              GeglRectangle *rect)
{
  GimpLayer *parent = gimp_layer_get_parent (layer);

  if (parent && gimp_layer_is_frame (parent) &&
      gimp_frame_get_rect (parent, rect))
    return parent;

  return NULL;
}

/*  The bottom layer, when it fills the whole picture  */
static gboolean
adjust_is_background (GimpImage *image,
                      GimpLayer *layer)
{
  GimpItem *item = GIMP_ITEM (layer);
  gint      x, y;

  if (gimp_layer_get_parent (layer) ||
      g_list_last (gimp_image_get_layer_iter (image))->data != layer)
    return FALSE;

  gimp_item_get_offset (item, &x, &y);

  return (x <= 0 && y <= 0                                           &&
          x + gimp_item_get_width  (item) >= gimp_image_get_width  (image) &&
          y + gimp_item_get_height (item) >= gimp_image_get_height (image));
}

/*  The one layer which gets handles, and where they are  */
static GimpLayer *
adjust_target (GimpTool      *tool,
               GimpDisplay   *display,
               GeglRectangle *box)
{
  GimpMoveOptions *options = GIMP_MOVE_TOOL_GET_OPTIONS (tool);
  GimpImage       *image   = gimp_display_get_image (display);
  GList           *layers;
  GimpLayer       *layer;
  GimpItem        *item;

  if (! image || options->move_type != GIMP_TRANSFORM_TYPE_LAYER)
    return NULL;

  layers = gimp_image_get_selected_layers (image);

  if (! layers || layers->next)
    return NULL;

  layer = layers->data;
  item  = GIMP_ITEM (layer);

  if (! gimp_item_is_visible (item)                  ||
      GIMP_IS_ADJUSTMENT_LAYER (item)                ||
      gimp_item_is_position_locked (item, NULL)      ||
      gimp_image_get_floating_selection (image)      ||
      (gimp_layer_get_mask (layer) && gimp_layer_get_edit_mask (layer)))
    return NULL;

  if (adjust_frame (layer, box))
    return layer;

  gimp_item_get_offset (item, &box->x, &box->y);
  box->width  = gimp_item_get_width  (item);
  box->height = gimp_item_get_height (item);

  /*  the background is not something to drag around by its corners  */
  if (adjust_is_background (image, layer))
    return NULL;

  return layer;
}

static void
adjust_corner (const GeglRectangle *box,
               gint                 corner,
               gdouble             *x,
               gdouble             *y)
{
  *x = box->x + ((corner == 1 || corner == 2) ? box->width  : 0);
  *y = box->y + ((corner >= 2)                ? box->height : 0);
}

static void
adjust_handle (GimpDisplay         *display,
               const GeglRectangle *box,
               gint                 handle,
               gdouble             *x,
               gdouble             *y)
{
  GimpDisplayShell *shell = gimp_display_get_shell (display);

  switch (handle)
    {
    case HANDLE_LEFT:
    case HANDLE_RIGHT:
      *x = box->x + (handle == HANDLE_RIGHT ? box->width : 0);
      *y = box->y + box->height / 2.0;

      /*  small letters: there is no room between the corners  */
      if (SCALEY (shell, box->height) < 3 * HANDLE)
        *x += (handle == HANDLE_RIGHT ? 1 : -1) * FUNSCALEX (shell, HANDLE + 5);
      break;

    case HANDLE_TURN:
      *x = box->x + box->width / 2.0;
      *y = box->y - FUNSCALEY (shell, TURN_DISTANCE);
      break;

    default:
      adjust_corner (box, handle, x, y);
    }
}

/*  All have the corners. Only texts have lines, and a photo in a frame does not
 *  turn.
 */
static gboolean
adjust_has_handle (GimpLayer *layer,
                   gint       handle)
{
  GeglRectangle rect;

  switch (handle)
    {
    case HANDLE_LEFT:
    case HANDLE_RIGHT:
      return gimp_item_is_text_layer (GIMP_ITEM (layer));

    case HANDLE_TURN:
      return ! adjust_frame (layer, &rect);

    default:
      return TRUE;
    }
}

static gint
adjust_on_handle (GimpTool            *tool,
                  const GimpCoords    *coords,
                  GimpDisplay         *display,
                  GimpLayer           *layer,
                  const GeglRectangle *box)
{
  gint i;

  for (i = 0; i <= HANDLE_TURN; i++)
    {
      gdouble x, y;

      if (! adjust_has_handle (layer, i))
        continue;

      adjust_handle (display, box, i, &x, &y);

      if (gimp_draw_tool_on_handle (GIMP_DRAW_TOOL (tool), display,
                                    coords->x, coords->y,
                                    GIMP_HANDLE_SQUARE, x, y,
                                    HANDLE + 4, HANDLE + 4,
                                    GIMP_HANDLE_ANCHOR_CENTER))
        return i;
    }

  return -1;
}

/*  Undo and the list of layers change things without the pointer  */
static void
adjust_redraw (GimpDrawTool *draw_tool)
{
  gimp_draw_tool_pause (draw_tool);
  gimp_draw_tool_resume (draw_tool);
}

/*  Wherever the handles are shown they follow, also when the pointer was never
 *  above the picture
 */
static void
adjust_follow (GimpTool  *tool,
               GimpImage *image)
{
  if (image &&
      ! g_signal_handler_find (image,
                               G_SIGNAL_MATCH_FUNC | G_SIGNAL_MATCH_DATA,
                               0, 0, NULL, adjust_redraw, tool))
    {
      g_signal_connect_object (image, "undo-event",
                               G_CALLBACK (adjust_redraw), tool,
                               G_CONNECT_SWAPPED);
      g_signal_connect_object (image, "selected-layers-changed",
                               G_CALLBACK (adjust_redraw), tool,
                               G_CONNECT_SWAPPED);
    }
}

void
gimp_move_adjust_update (GimpTool    *tool,
                         GimpDisplay *display)
{
  GimpDrawTool *draw_tool = GIMP_DRAW_TOOL (tool);

  adjust_follow (tool, gimp_display_get_image (display));

  if (gimp_draw_tool_is_active (draw_tool))
    {
      gimp_draw_tool_pause (draw_tool);

      if (draw_tool->display != display)
        gimp_draw_tool_stop (draw_tool);

      gimp_draw_tool_resume (draw_tool);
    }

  if (! gimp_draw_tool_is_active (draw_tool))
    gimp_draw_tool_start (draw_tool, display);
}

static void
adjust_turn_matrix (Adjust      *adjust,
                    GimpMatrix3 *matrix)
{
  gimp_matrix3_identity (matrix);
  gimp_transform_matrix_rotate_center (matrix,
                                       adjust->off_x + adjust->width  / 2.0,
                                       adjust->off_y + adjust->height / 2.0,
                                       adjust->angle);
}

void
gimp_move_adjust_draw (GimpDrawTool *draw_tool)
{
  GimpTool      *tool   = GIMP_TOOL (draw_tool);
  Adjust        *adjust = adjust_get (tool);
  GimpLayer     *layer;
  GeglRectangle  box;
  gint           i;

  adjust_follow (tool, gimp_display_get_image (draw_tool->display));

  if (adjust->mode == DRAG_TURN && adjust->moved)
    {
      GimpMatrix3 matrix;
      gdouble     x = adjust->off_x;
      gdouble     y = adjust->off_y;
      GimpVector2 corners[5] = { { x,                 y },
                                 { x + adjust->width, y },
                                 { x + adjust->width, y + adjust->height },
                                 { x,                 y + adjust->height } };

      adjust_turn_matrix (adjust, &matrix);
      gimp_draw_tool_add_transform_preview (draw_tool,
                                            GIMP_PICKABLE (adjust->layer),
                                            &matrix, x, y,
                                            x + adjust->width,
                                            y + adjust->height);

      for (i = 0; i < 4; i++)
        gimp_matrix3_transform_point (&matrix, corners[i].x, corners[i].y,
                                      &corners[i].x, &corners[i].y);
      corners[4] = corners[0];
      gimp_draw_tool_add_lines (draw_tool, corners, 5, NULL, FALSE);
      return;
    }

  if ((adjust->mode == DRAG_RESIZE && ! adjust->before) ||
      adjust->mode == DRAG_TEXT)
    {
      gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                    adjust->new_x, adjust->new_y,
                                    adjust->new_width, adjust->new_height);
      return;
    }

  layer = adjust_target (tool, draw_tool->display, &box);
  if (! layer)
    return;

  gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                box.x, box.y, box.width, box.height);

  for (i = 0; i <= HANDLE_TURN; i++)
    {
      gdouble x, y;

      if (! adjust_has_handle (layer, i))
        continue;

      adjust_handle (draw_tool->display, &box, i, &x, &y);

      if (i == HANDLE_TURN)
        gimp_draw_tool_add_line (draw_tool, x, y, x, box.y);

      gimp_draw_tool_add_handle (draw_tool,
                                 i < HANDLE_LEFT ? GIMP_HANDLE_FILLED_SQUARE :
                                                   GIMP_HANDLE_FILLED_CIRCLE,
                                 x, y,
                                 HANDLE, HANDLE, GIMP_HANDLE_ANCHOR_CENTER);
    }
}

static void
adjust_begin (GimpTool         *tool,
              DragMode          mode,
              GimpLayer        *layer,
              const GimpCoords *coords,
              GimpDisplay      *display)
{
  Adjust   *adjust = adjust_get (tool);
  GimpItem *item   = GIMP_ITEM (layer);

  adjust->mode    = mode;
  adjust->layer   = layer;
  adjust->moved   = FALSE;
  adjust->angle   = 0.0;
  g_clear_object (&adjust->before);

  if (gimp_item_is_text_layer (item) &&
      (mode == DRAG_RESIZE || mode == DRAG_WRAP))
    adjust->before = gimp_config_duplicate (GIMP_CONFIG (gimp_text_layer_get_text (GIMP_TEXT_LAYER (item))));

  /*  without it the group of the frame, and its mask, would get another size
   *  with each step
   */
  if (mode == DRAG_PHOTO)
    gimp_group_layer_suspend_resize (GIMP_GROUP_LAYER (gimp_layer_get_parent (layer)),
                                     FALSE);
  adjust->press_x = coords->x;
  adjust->press_y = coords->y;

  gimp_item_get_offset (item, &adjust->off_x, &adjust->off_y);
  adjust->width  = gimp_item_get_width  (item);
  adjust->height = gimp_item_get_height (item);

  adjust->new_x      = adjust->off_x;
  adjust->new_y      = adjust->off_y;
  adjust->new_width  = adjust->width;
  adjust->new_height = adjust->height;

  tool->display = display;
  gimp_tool_control_activate (tool->control);
  gimp_move_adjust_update (tool, display);
}

/*  Between two letters it is still the text that was clicked, unless something
 *  is above it
 */
static GimpLayer *
adjust_pick (GimpImage        *image,
             const GimpCoords *coords)
{
  GimpLayer *layer  = gimp_image_pick_layer (image, coords->x, coords->y, NULL);
  GList     *layers = gimp_image_get_layer_list (image);
  GList     *list;

  for (list = layers; list && list->data != layer; list = g_list_next (list))
    {
      GimpItem *item = list->data;
      gint      x, y;

      if (! gimp_item_is_text_layer (item) || ! gimp_item_is_visible (item))
        continue;

      gimp_item_get_offset (item, &x, &y);

      if (coords->x >= x && coords->x < x + gimp_item_get_width  (item) &&
          coords->y >= y && coords->y < y + gimp_item_get_height (item))
        {
          layer = list->data;
          break;
        }
    }

  g_list_free (layers);

  return layer;
}

/*  Takes the press, when it is not a plain move of what was clicked  */
gboolean
gimp_move_adjust_press (GimpTool         *tool,
                        const GimpCoords *coords,
                        GdkModifierType   state,
                        GimpDisplay      *display)
{
  GimpMoveOptions  *options = GIMP_MOVE_TOOL_GET_OPTIONS (tool);
  GimpImage        *image   = gimp_display_get_image (display);
  GimpDisplayShell *shell   = gimp_display_get_shell (display);
  GeglRectangle     box;
  GeglRectangle     rect;
  GimpLayer        *layer;
  GimpGuiConfig    *config;
  gboolean          easy;
  gint              corner;

  adjust_get (tool)->mode = DRAG_NONE;

  if (options->move_type != GIMP_TRANSFORM_TYPE_LAYER ||
      (state & (GDK_SHIFT_MASK | GDK_CONTROL_MASK | GDK_MOD1_MASK)))
    return FALSE;

  layer = adjust_target (tool, display, &box);

  if (layer &&
      (corner = adjust_on_handle (tool, coords, display, layer, &box)) >= 0)
    {
      adjust_get (tool)->corner = corner;
      adjust_begin (tool,
                    corner <  HANDLE_LEFT ? DRAG_RESIZE :
                    corner == HANDLE_TURN ? DRAG_TURN   : DRAG_WRAP,
                    layer, coords, display);
      return TRUE;
    }

  if (options->move_current ||
      gimp_image_get_floating_selection (image) ||
      (gimp_display_shell_get_show_guides (shell) &&
       gimp_image_pick_guide (image, coords->x, coords->y,
                              FUNSCALEX (shell, display->config->snap_distance),
                              FUNSCALEY (shell, display->config->snap_distance))))
    return FALSE;

  layer = adjust_pick (image, coords);

  if (! layer || gimp_item_is_position_locked (GIMP_ITEM (layer), NULL))
    return FALSE;

  config = GIMP_GUI_CONFIG (display->gimp->config);
  easy   = config->single_window_mode && config->easy_layout;

  if (adjust_frame (layer, &rect)                  ||
      gimp_item_is_text_layer (GIMP_ITEM (layer))  ||
      (easy && adjust_is_background (image, layer)))
    {
      GList *layers   = g_list_prepend (NULL, layer);
      GList *selected = gimp_image_get_selected_layers (image);

      adjust_get (tool)->was_selected = (selected && ! selected->next &&
                                         selected->data == layer);

      gimp_image_set_selected_layers (image, layers);
      g_list_free (layers);
      gimp_image_flush (image);

      adjust_begin (tool,
                    gimp_item_is_text_layer (GIMP_ITEM (layer)) ? DRAG_TEXT :
                    adjust_frame (layer, &rect)                 ? DRAG_PHOTO :
                    DRAG_NOTHING,
                    layer, coords, display);
      return TRUE;
    }

  return FALSE;
}

/*  Keeps the frame covered  */
static void
adjust_cover (Adjust              *adjust,
              const GeglRectangle *rect)
{
  adjust->new_x = CLAMP (adjust->new_x,
                         rect->x + rect->width - adjust->new_width, rect->x);
  adjust->new_y = CLAMP (adjust->new_y,
                         rect->y + rect->height - adjust->new_height, rect->y);
}

static void
adjust_move_to (GimpLayer *layer,
                gdouble    x,
                gdouble    y,
                gboolean   push_undo)
{
  gint off_x, off_y;

  gimp_item_get_offset (GIMP_ITEM (layer), &off_x, &off_y);

  if (RINT (x) != off_x || RINT (y) != off_y)
    gimp_item_translate (GIMP_ITEM (layer),
                         RINT (x) - off_x, RINT (y) - off_y, push_undo);
}

/*  The corner or the side which stays where it is  */
static void
adjust_hold (Adjust   *adjust,
             gdouble   along_x,
             gdouble   along_y,
             gboolean  push_undo)
{
  GimpItem *item = GIMP_ITEM (adjust->layer);

  adjust_move_to (adjust->layer,
                  adjust->off_x +
                  along_x * (adjust->width  - gimp_item_get_width  (item)),
                  adjust->off_y +
                  along_y * (adjust->height - gimp_item_get_height (item)),
                  push_undo);
}

static void
adjust_set_text (Adjust   *adjust,
                 GimpText *text,
                 gboolean  push_undo)
{
  GimpTextLayer *layer = GIMP_TEXT_LAYER (adjust->layer);
  GObject       *now   = G_OBJECT (gimp_text_layer_get_text (layer));

  /*  the way back in one step of Undo has to begin at the old text  */
  if (push_undo)
    {
      gimp_config_sync (G_OBJECT (adjust->before), now, 0);
      gimp_image_undo_push_text_layer (gimp_item_get_image (GIMP_ITEM (layer)),
                                       NULL, layer, NULL);
    }

  gimp_config_sync (G_OBJECT (text), now, 0);
}

/*  The letters grow with the box  */
static void
adjust_scale_text (Adjust   *adjust,
                   gboolean  push_undo)
{
  GimpText *text   = gimp_config_duplicate (GIMP_CONFIG (adjust->before));
  gdouble   factor = adjust->new_width / adjust->width;

  gimp_text_box_scale (GIMP_TEXT_LAYER (adjust->layer),
                       text, adjust->before, factor);

  adjust_set_text (adjust, text, push_undo);
  adjust_hold (adjust,
               (adjust->corner == 1 || adjust->corner == 2) ? 0.0 : 1.0,
               (adjust->corner >= 2)                        ? 0.0 : 1.0,
               push_undo);

  g_object_unref (text);
}

/*  The letters stay as large as they are, the lines get another length  */
static void
adjust_wrap (Adjust   *adjust,
             gdouble   dx,
             gboolean  push_undo)
{
  GimpText *text  = gimp_config_duplicate (GIMP_CONFIG (adjust->before));
  gdouble   width = (adjust->width +
                     (adjust->corner == HANDLE_RIGHT ? dx : - dx));
  gdouble   max_width, font_size, anchor;

  /*  one line has no alignment, but in a template it has its place  */
  if (adjust->before->box_mode == GIMP_TEXT_BOX_DYNAMIC &&
      gimp_layer_get_text_place (adjust->layer,
                                 &max_width, &font_size, &anchor) &&
      text->justify == GIMP_TEXT_JUSTIFY_LEFT)
    g_object_set (text,
                  "justify", (anchor == 0.5 ? GIMP_TEXT_JUSTIFY_CENTER :
                              anchor == 1.0 ? GIMP_TEXT_JUSTIFY_RIGHT  :
                                              GIMP_TEXT_JUSTIFY_LEFT),
                  NULL);

  gimp_text_box_wrap (GIMP_TEXT_LAYER (adjust->layer), text, width);

  adjust_set_text (adjust, text, push_undo);
  adjust_hold (adjust, adjust->corner == HANDLE_RIGHT ? 0.0 : 1.0, 0.0,
               push_undo);

  g_object_unref (text);
}

gboolean
gimp_move_adjust_motion (GimpTool         *tool,
                         const GimpCoords *coords,
                         GimpDisplay      *display)
{
  Adjust           *adjust = adjust_get (tool);
  GimpDisplayShell *shell  = gimp_display_get_shell (display);
  gdouble           dx     = coords->x - adjust->press_x;
  gdouble           dy     = coords->y - adjust->press_y;
  GeglRectangle     rect;
  gboolean          framed;

  if (adjust->mode == DRAG_NONE)
    return FALSE;

  if (adjust->mode == DRAG_NOTHING)
    return TRUE;

  if (! adjust->moved &&
      fabs (dx) <= FUNSCALEX (shell, 4) && fabs (dy) <= FUNSCALEY (shell, 4))
    return TRUE;

  adjust->moved = TRUE;
  framed        = adjust_frame (adjust->layer, &rect) != NULL;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  if (adjust->mode == DRAG_TURN)
    {
      /*  only the turned one is seen  */
      if (gimp_item_get_visible (GIMP_ITEM (adjust->layer)))
        {
          gimp_item_set_visible (GIMP_ITEM (adjust->layer), FALSE, FALSE);
          gimp_display_flush_step (display);
        }
    }

  if (adjust->mode == DRAG_TURN)
    {
      gdouble cx = adjust->off_x + adjust->width  / 2.0;
      gdouble cy = adjust->off_y + adjust->height / 2.0;
      gdouble step = G_PI / 12.0;
      gdouble round;

      adjust->angle = (atan2 (coords->y - cy, coords->x - cx) -
                       atan2 (adjust->press_y - cy, adjust->press_x - cx));

      /*  it stays for a moment at each 15 degrees  */
      round = RINT (adjust->angle / step) * step;
      if (fabs (adjust->angle - round) < G_PI / 90.0)
        adjust->angle = round;

      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

      return TRUE;
    }

  if (adjust->mode == DRAG_WRAP)
    {
      adjust_wrap (adjust, dx, FALSE);
      gimp_display_flush_step (display);
      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

      return TRUE;
    }

  if (adjust->mode == DRAG_RESIZE)
    {
      GeglRectangle box = { adjust->off_x, adjust->off_y,
                            adjust->width, adjust->height };
      gdouble       cx, cy, ax, ay, factor, smallest;

      if (framed)
        box = rect;

      adjust_corner (&box, adjust->corner, &cx, &cy);

      if (framed)
        {
          /*  around the middle of the frame  */
          ax = box.x + box.width  / 2.0;
          ay = box.y + box.height / 2.0;
          smallest = MAX ((gdouble) rect.width  / adjust->width,
                          (gdouble) rect.height / adjust->height);
        }
      else
        {
          adjust_corner (&box, (adjust->corner + 2) % 4, &ax, &ay);
          smallest = MIN_SIZE / MIN (adjust->width, adjust->height);
        }

      factor = ((cx + dx - ax) * (cx - ax) + (cy + dy - ay) * (cy - ay)) /
               MAX (1.0, SQR (cx - ax) + SQR (cy - ay));
      factor = MAX (factor, smallest);

      adjust->new_width  = adjust->width  * factor;
      adjust->new_height = adjust->height * factor;
      adjust->new_x      = ax - (ax - adjust->off_x) * factor;
      adjust->new_y      = ay - (ay - adjust->off_y) * factor;
    }
  else
    {
      adjust->new_x = adjust->off_x + dx;
      adjust->new_y = adjust->off_y + dy;
    }

  if (framed)
    adjust_cover (adjust, &rect);

  if (adjust->mode == DRAG_RESIZE && adjust->before)
    {
      adjust_scale_text (adjust, FALSE);
      gimp_display_flush_step (display);
    }

  if (adjust->mode == DRAG_PHOTO)
    {
      /*  seen while dragging, the step for Undo is made on release  */
      adjust_move_to (adjust->layer, adjust->new_x, adjust->new_y, FALSE);
      gimp_display_flush_step (display);
    }

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

  return TRUE;
}

static void
adjust_resize (Adjust    *adjust,
               GimpImage *image)
{
  GimpItem      *item = GIMP_ITEM (adjust->layer);
  GeglRectangle  rect;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_ITEM_SCALE,
                               C_("undo-type", "Resize"));

  if (adjust->before)
    {
      adjust_scale_text (adjust, TRUE);
    }
  else
    {
      gint width  = MAX (1, ceil (adjust->new_width  - 1e-6));
      gint height = MAX (1, ceil (adjust->new_height - 1e-6));
      gint x      = floor (adjust->new_x + 1e-6);
      gint y      = floor (adjust->new_y + 1e-6);

      if (adjust_frame (adjust->layer, &rect))
        {
          x = CLAMP (x, rect.x + rect.width  - width,  rect.x);
          y = CLAMP (y, rect.y + rect.height - height, rect.y);

          gimp_frame_scale_photo (adjust->layer, width, height, x, y);
        }
      else
        {
          GList   *edits   = gimp_image_get_photo_edits (image, adjust->layer);
          gdouble  scale_x = (gdouble) width  / adjust->width;
          gdouble  scale_y = (gdouble) height / adjust->height;
          GList   *list;

          gimp_item_scale (item, width, height, x, y,
                           GIMP_INTERPOLATION_CUBIC, NULL);

          for (list = edits; list; list = g_list_next (list))
            {
              gint edit_x, edit_y;

              gimp_item_get_offset (list->data, &edit_x, &edit_y);
              gimp_item_scale (list->data,
                               MAX (1, RINT (gimp_item_get_width  (list->data) * scale_x)),
                               MAX (1, RINT (gimp_item_get_height (list->data) * scale_y)),
                               RINT (x + (edit_x - adjust->off_x) * scale_x),
                               RINT (y + (edit_y - adjust->off_y) * scale_y),
                               GIMP_INTERPOLATION_CUBIC, NULL);
            }
          g_list_free (edits);
        }
    }

  gimp_image_undo_group_end (image);
}

typedef struct
{
  GimpDisplayShell *shell;
  GimpLayer        *layer;
  GimpCoords        coords;
  GdkEvent         *key;
} Typing;

/*  Changing the tool from inside the tool would pull it away under its feet  */
static gboolean
adjust_start_typing (gpointer data)
{
  Typing *typing = data;

  if (gimp_item_is_attached (GIMP_ITEM (typing->layer)))
    gimp_display_shell_text_edit (typing->shell, typing->layer,
                                  &typing->coords);

  g_object_unref (typing->shell);
  g_object_unref (typing->layer);
  g_free (typing);

  return G_SOURCE_REMOVE;
}

static gboolean
adjust_fill_frame (gpointer data)
{
  Typing *typing = data;

  if (gimp_item_is_attached (GIMP_ITEM (typing->layer)) &&
      gimp_layer_get_parent (typing->layer))
    gimp_display_shell_fill_frame (typing->shell,
                                   gimp_layer_get_parent (typing->layer));

  g_object_unref (typing->shell);
  g_object_unref (typing->layer);
  g_free (typing);

  return G_SOURCE_REMOVE;
}

gboolean
gimp_move_adjust_release (GimpTool              *tool,
                          const GimpCoords      *coords,
                          GimpButtonReleaseType  release_type,
                          GimpDisplay           *display)
{
  Adjust    *adjust = adjust_get (tool);
  GimpImage *image  = gimp_display_get_image (display);
  DragMode   mode   = adjust->mode;

  if (mode == DRAG_NONE)
    return FALSE;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  adjust->mode = DRAG_NONE;

  if (mode == DRAG_PHOTO)
    {
      adjust_move_to (adjust->layer, adjust->off_x, adjust->off_y, FALSE);
      gimp_group_layer_resume_resize (GIMP_GROUP_LAYER (gimp_layer_get_parent (adjust->layer)),
                                      FALSE);
    }

  if (mode == DRAG_TURN && adjust->moved)
    gimp_item_set_visible (GIMP_ITEM (adjust->layer), TRUE, FALSE);

  if (adjust->before)
    {
      gimp_config_sync (G_OBJECT (adjust->before),
                        G_OBJECT (gimp_text_layer_get_text (GIMP_TEXT_LAYER (adjust->layer))),
                        0);
      adjust_move_to (adjust->layer, adjust->off_x, adjust->off_y, FALSE);
    }

  if (release_type != GIMP_BUTTON_RELEASE_CANCEL && adjust->moved)
    {
      if (mode == DRAG_RESIZE)
        {
          adjust_resize (adjust, image);
        }
      else if (mode == DRAG_WRAP)
        {
          gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_ITEM_SCALE,
                                       C_("undo-type", "Resize"));
          adjust_wrap (adjust, coords->x - adjust->press_x, TRUE);
          gimp_image_undo_group_end (image);
        }
      else if (mode == DRAG_TURN)
        {
          GimpMatrix3  matrix;
          GList       *layers;
          GList       *list;

          layers = g_list_prepend (gimp_image_get_photo_edits (image, adjust->layer),
                                   adjust->layer);

          adjust_turn_matrix (adjust, &matrix);
          gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_TRANSFORM,
                                       C_("undo-type", "Rotate"));
          for (list = layers; list; list = g_list_next (list))
            gimp_item_transform (GIMP_ITEM (list->data),
                                 gimp_get_user_context (image->gimp), &matrix,
                                 GIMP_TRANSFORM_FORWARD,
                                 GIMP_INTERPOLATION_CUBIC,
                                 GIMP_TRANSFORM_RESIZE_ADJUST, NULL);
          gimp_image_undo_group_end (image);
          g_list_free (layers);
        }
      else
        adjust_move_to (adjust->layer, adjust->new_x, adjust->new_y, TRUE);
    }
  else if (release_type != GIMP_BUTTON_RELEASE_CANCEL &&
           ((mode == DRAG_TEXT && adjust->was_selected) ||
            (mode == DRAG_PHOTO && gimp_layer_is_empty_frame (adjust->layer))))
    {
      /*  The first click shows the box of a text, the next one types where
       *  it lands. An empty frame asks for a photo.
       */
      Typing *typing = g_new (Typing, 1);

      typing->shell = g_object_ref (gimp_display_get_shell (display));
      typing->layer = g_object_ref (adjust->layer);
      typing->coords = *coords;

      g_idle_add (mode == DRAG_TEXT ? adjust_start_typing : adjust_fill_frame,
                  typing);
    }

  g_clear_object (&adjust->before);

  gimp_image_flush (image);
  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

  return TRUE;
}

static gboolean
adjust_start_with_key (gpointer data)
{
  Typing   *typing = data;
  GimpTool *tool;

  if (gimp_item_is_attached (GIMP_ITEM (typing->layer)))
    {
      gimp_display_shell_text_edit (typing->shell, typing->layer, NULL);

      tool = tool_manager_get_active (typing->shell->display->gimp);
      if (GIMP_IS_TEXT_TOOL (tool))
        gimp_text_tool_editor_key_press (GIMP_TEXT_TOOL (tool),
                                         (GdkEventKey *) typing->key);
    }

  gdk_event_free (typing->key);
  g_object_unref (typing->shell);
  g_object_unref (typing->layer);
  g_free (typing);

  return G_SOURCE_REMOVE;
}

/*  In Easy Mode what has a box can be deleted, and typing on a text replaces
 *  its words. The letters are shortcuts else: a beginner who types would get
 *  another tool, and paint with the next click.
 */
gboolean
gimp_move_adjust_key_press (GimpTool    *tool,
                            GdkEventKey *kevent,
                            GimpDisplay *display)
{
  GimpGuiConfig    *config = GIMP_GUI_CONFIG (display->gimp->config);
  GimpDisplayShell *shell  = gimp_display_get_shell (display);
  GimpImage        *image  = gimp_display_get_image (display);
  GimpLayer        *layer;
  GeglRectangle     box;
  gunichar          letter = gdk_keyval_to_unicode (kevent->keyval);

  if (! config->single_window_mode || ! config->easy_layout ||
      ! gtk_widget_has_focus (shell->canvas)                ||
      adjust_get (tool)->mode != DRAG_NONE                  ||
      (kevent->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK |
                        GDK_SUPER_MASK | GDK_META_MASK)))
    return FALSE;

  layer = adjust_target (tool, display, &box);
  if (! layer)
    /*  Delete does not empty the photo, and who types something does not get
     *  another tool with each letter
     */
    return (image                                                  &&
            gimp_channel_is_empty (gimp_image_get_mask (image))    &&
            (kevent->keyval == GDK_KEY_Delete    ||
             kevent->keyval == GDK_KEY_BackSpace ||
             g_unichar_isalnum (letter)));

  if (kevent->keyval == GDK_KEY_Delete || kevent->keyval == GDK_KEY_BackSpace)
    {
      /*  a frame needs something in it  */
      if (! adjust_frame (layer, &box) &&
          ! gimp_item_is_content_locked (GIMP_ITEM (layer), NULL))
        {
          gimp_image_remove_layer (image, layer, TRUE, NULL);
          gimp_image_flush (image);
        }
      return TRUE;
    }

  if (gimp_item_is_text_layer (GIMP_ITEM (layer)) && g_unichar_isgraph (letter))
    {
      Typing *typing = g_new0 (Typing, 1);

      typing->shell = g_object_ref (shell);
      typing->layer = g_object_ref (layer);
      typing->key   = gdk_event_copy ((GdkEvent *) kevent);

      /*  before the next key arrives  */
      g_idle_add_full (G_PRIORITY_HIGH, adjust_start_with_key, typing, NULL);
      return TRUE;
    }

  return g_unichar_isalnum (letter);
}

/*  TRUE when the pointer is on a corner, and the cursor is set for it  */
gboolean
gimp_move_adjust_cursor (GimpTool         *tool,
                         const GimpCoords *coords,
                         GimpDisplay      *display)
{
  GeglRectangle  box;
  GimpLayer     *layer = adjust_target (tool, display, &box);
  gint           handle;

  if (! layer ||
      (handle = adjust_on_handle (tool, coords, display, layer, &box)) < 0)
    return FALSE;

  gimp_tool_control_set_cursor          (tool->control, GIMP_CURSOR_MOUSE);
  gimp_tool_control_set_tool_cursor     (tool->control,
                                         handle == HANDLE_TURN ?
                                         GIMP_TOOL_CURSOR_ROTATE :
                                         GIMP_TOOL_CURSOR_RESIZE);
  gimp_tool_control_set_cursor_modifier (tool->control,
                                         GIMP_CURSOR_MODIFIER_NONE);

  return TRUE;
}
