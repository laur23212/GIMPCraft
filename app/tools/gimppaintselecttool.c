/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * GimpPaintSelectTool
 * Copyright (C) 2020  Thomas Manni <thomas.manni@free.fr>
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

#include <string.h>
#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>


#include "libgimpmath/gimpmath.h"
#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "config/gimpguiconfig.h"

#include "gegl/gimp-gegl-loops.h"
#include "gegl/gimp-gegl-mask.h"
#include "gegl/gimp-gegl-utils.h"

#include "core/gimp.h"
#include "core/gimpchannel-select.h"
#include "core/gimperror.h"
#include "core/gimpimage.h"
#include "core/gimplayer.h"
#include "core/gimplayermask.h"
#include "core/gimpobjectfinder.h"
#include "core/gimpprogress.h"
#include "core/gimppickable.h"
#include "core/gimpscanconvert.h"
#include "core/gimpsegmentation.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimpdisplayshell-cursor.h"
#include "display/gimptoolgui.h"

#include "dialogs/select-subject.h"

#include "core/gimptoolinfo.h"
#include "core/gimptooloptions.h"
#include "gimppaintselecttool.h"
#include "gimppaintselectoptions.h"
#include "gimpselectiontool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


static void      gimp_paint_select_tool_control                     (GimpTool             *tool,
                                                                     GimpToolAction        action,
                                                                     GimpDisplay          *display);
static void      gimp_paint_select_tool_button_press                (GimpTool             *tool,
                                                                     const GimpCoords     *coords,
                                                                     guint32               time,
                                                                     GdkModifierType       state,
                                                                     GimpButtonPressType   press_type,
                                                                     GimpDisplay           *display);
static void      gimp_paint_select_tool_button_release              (GimpTool              *tool,
                                                                     const GimpCoords      *coords,
                                                                     guint32                time,
                                                                     GdkModifierType        state,
                                                                     GimpButtonReleaseType  release_type,
                                                                     GimpDisplay           *display);
static void      gimp_paint_select_tool_motion                      (GimpTool              *tool,
                                                                     const GimpCoords      *coords,
                                                                     guint32                time,
                                                                     GdkModifierType        state,
                                                                     GimpDisplay           *display);
static gboolean  gimp_paint_select_tool_key_press                   (GimpTool              *tool,
                                                                     GdkEventKey           *kevent,
                                                                     GimpDisplay           *display);
static void      gimp_paint_select_tool_modifier_key                (GimpTool              *tool,
                                                                     GdkModifierType        key,
                                                                     gboolean               press,
                                                                     GdkModifierType        state,
                                                                     GimpDisplay           *display);
static void      gimp_paint_select_tool_oper_update                 (GimpTool              *tool,
                                                                     const GimpCoords      *coords,
                                                                     GdkModifierType        state,
                                                                     gboolean               proximity,
                                                                     GimpDisplay           *display);
static void      gimp_paint_select_tool_options_notify              (GimpTool              *tool,
                                                                     GimpToolOptions       *options,
                                                                     const GParamSpec      *pspec);
static void      gimp_paint_select_tool_cursor_update               (GimpTool              *tool,
                                                                     const GimpCoords      *coords,
                                                                     GdkModifierType        state,
                                                                     GimpDisplay           *display);
static GimpUIManager * gimp_paint_select_tool_get_popup             (GimpTool              *tool,
                                                                     const GimpCoords      *coords,
                                                                     GdkModifierType        state,
                                                                     GimpDisplay           *display,
                                                                     const gchar          **ui_path);
static void      gimp_paint_select_tool_draw                        (GimpDrawTool          *draw_tool);

static void      gimp_paint_select_tool_halt                        (GimpPaintSelectTool   *ps_tool);

static gboolean  gimp_paint_select_tool_can_paint                   (GimpPaintSelectTool   *ps_tool,
                                                                     GimpDisplay           *display,
                                                                     gboolean               show_message);
static gboolean  gimp_paint_select_tool_start                       (GimpPaintSelectTool   *ps_tool,
                                                                     GimpDisplay           *display);
static void      gimp_paint_select_tool_select                      (GimpPaintSelectTool   *ps_tool,
                                                                     GimpDisplay           *display);
static GeglBuffer * gimp_paint_select_tool_find_object              (GimpPaintSelectTool   *ps_tool,
                                                                     GeglBuffer            *selection,
                                                                     const GeglRectangle   *bounds);
static void      gimp_paint_select_tool_init_scribble               (GimpPaintSelectTool   *ps_tool);
static void      gimp_paint_select_tool_paint_scribble              (GimpPaintSelectTool   *ps_tool,
                                                                     gdouble                x,
                                                                     gdouble                y);

static void      gimp_paint_select_tool_toggle_scribbles_visibility (GimpPaintSelectTool   *ps_tool);


G_DEFINE_TYPE (GimpPaintSelectTool, gimp_paint_select_tool, GIMP_TYPE_DRAW_TOOL)

#define parent_class gimp_paint_select_tool_parent_class


void
gimp_paint_select_tool_register (GimpToolRegisterCallback  callback,
                                 gpointer                  data)
{
  (* callback) (GIMP_TYPE_PAINT_SELECT_TOOL,
                GIMP_TYPE_PAINT_SELECT_OPTIONS,
                gimp_paint_select_options_gui,
                0,
                "gimp-paint-select-tool",
                _("Quick Selection"),
                _("Quick Selection Tool: Select objects by painting over them or "
                  "by drawing a rectangle around them"),
                N_("_Quick Selection"), "W",
                NULL, GIMP_HELP_TOOL_PAINT_SELECT,
                GIMP_ICON_TOOL_PAINT_SELECT,
                data);
}

static void
gimp_paint_select_tool_class_init (GimpPaintSelectToolClass *klass)
{
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  tool_class->button_press           = gimp_paint_select_tool_button_press;
  tool_class->button_release         = gimp_paint_select_tool_button_release;
  tool_class->control                = gimp_paint_select_tool_control;
  tool_class->cursor_update          = gimp_paint_select_tool_cursor_update;
  tool_class->key_press              = gimp_paint_select_tool_key_press;
  tool_class->modifier_key           = gimp_paint_select_tool_modifier_key;
  tool_class->motion                 = gimp_paint_select_tool_motion;
  tool_class->oper_update            = gimp_paint_select_tool_oper_update;
  tool_class->options_notify         = gimp_paint_select_tool_options_notify;
  tool_class->get_popup              = gimp_paint_select_tool_get_popup;

  draw_tool_class->draw              = gimp_paint_select_tool_draw;
}

static void
gimp_paint_select_tool_init (GimpPaintSelectTool *ps_tool)
{
  GimpTool *tool = GIMP_TOOL (ps_tool);

  gimp_tool_control_set_motion_mode       (tool->control, GIMP_MOTION_MODE_EXACT);
  gimp_tool_control_set_scroll_lock       (tool->control, FALSE);
  gimp_tool_control_set_preserve          (tool->control, FALSE);
  gimp_tool_control_set_dirty_mask        (tool->control,
                                           GIMP_DIRTY_IMAGE           |
                                           GIMP_DIRTY_ACTIVE_DRAWABLE);
  gimp_tool_control_set_dirty_action      (tool->control,
                                           GIMP_TOOL_ACTION_HALT);
  gimp_tool_control_set_precision         (tool->control,
                                           GIMP_CURSOR_PRECISION_SUBPIXEL);
  gimp_tool_control_set_tool_cursor       (tool->control,
                                           GIMP_TOOL_CURSOR_PAINTBRUSH);
  gimp_tool_control_set_cursor_modifier   (tool->control,
                                           GIMP_CURSOR_MODIFIER_PLUS);
  gimp_tool_control_set_action_pixel_size (tool->control,
                                           "tools-paint-select-pixel-size-set");
  /* TODO: the size-set action is not implemented. */
  gimp_tool_control_set_action_size       (tool->control,
                                           "tools-paint-select-size-set");
}

static void
gimp_paint_select_tool_button_press (GimpTool            *tool,
                                     const GimpCoords    *coords,
                                     guint32              time,
                                     GdkModifierType      state,
                                     GimpButtonPressType  press_type,
                                     GimpDisplay         *display)
{
  GimpPaintSelectTool    *ps_tool = GIMP_PAINT_SELECT_TOOL (tool);
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (ps_tool);
  gboolean                whole_objects;

  whole_objects = GIMP_PAINT_SELECT_TOOL_GET_CLASS (ps_tool)->whole_objects;

  if (tool->display && display != tool->display)
    gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, tool->display);

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  if (gimp_paint_select_tool_start (ps_tool, display))
    {
      ps_tool->start_pos.x = coords->x;
      ps_tool->start_pos.y = coords->y;
      ps_tool->last_pos    = ps_tool->start_pos;

      ps_tool->painting_op = options->operation;
      ps_tool->rectangle   = (whole_objects ||
                              options->mode == GIMP_PAINT_SELECT_MODE_RECTANGLE);

      g_clear_pointer (&ps_tool->path, g_array_unref);
      ps_tool->path = g_array_new (FALSE, FALSE, sizeof (GimpVector2));
      g_array_append_val (ps_tool->path, ps_tool->start_pos);

      if (! ps_tool->rectangle)
        gimp_paint_select_tool_paint_scribble (ps_tool, coords->x, coords->y);

      gimp_tool_control_activate (tool->control);
    }

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_paint_select_tool_button_release (GimpTool              *tool,
                                       const GimpCoords      *coords,
                                       guint32                time,
                                       GdkModifierType        state,
                                       GimpButtonReleaseType  release_type,
                                       GimpDisplay           *display)
{
  GimpPaintSelectTool *ps_tool   = GIMP_PAINT_SELECT_TOOL (tool);
  GimpDrawTool        *draw_tool = GIMP_DRAW_TOOL (tool);

  gimp_draw_tool_pause (draw_tool);
  gimp_tool_control_halt (tool->control);

  if (release_type != GIMP_BUTTON_RELEASE_CANCEL && ps_tool->stroke)
    {
      gboolean click;

      click = (ps_tool->rectangle &&
               (fabs (ps_tool->last_pos.x - ps_tool->start_pos.x) < 2.0 ||
                fabs (ps_tool->last_pos.y - ps_tool->start_pos.y) < 2.0));

      /*  a click does not make a rectangle, but may point at an object  */
      if (click && GIMP_PAINT_SELECT_TOOL_GET_CLASS (ps_tool)->whole_objects)
        {
          ps_tool->rectangle = FALSE;
          gimp_paint_select_tool_paint_scribble (ps_tool,
                                                 ps_tool->start_pos.x,
                                                 ps_tool->start_pos.y);
          click = FALSE;
        }

      if (! click)
        gimp_paint_select_tool_select (ps_tool, display);
    }

  ps_tool->rectangle = FALSE;

  g_clear_object (&ps_tool->stroke);
  g_clear_object (&ps_tool->colors);

  gimp_paint_select_tool_toggle_scribbles_visibility (ps_tool);

  gimp_draw_tool_resume (draw_tool);
}

static void
gimp_paint_select_tool_control (GimpTool       *tool,
                                GimpToolAction  action,
                                GimpDisplay    *display)
{
  GimpPaintSelectTool *paint_select = GIMP_PAINT_SELECT_TOOL (tool);

  switch (action)
    {
    case GIMP_TOOL_ACTION_PAUSE:
      break;

    case GIMP_TOOL_ACTION_RESUME:
      break;

    case GIMP_TOOL_ACTION_HALT:
      gimp_paint_select_tool_halt (paint_select);
      break;

    case GIMP_TOOL_ACTION_COMMIT:
      break;
    }

  GIMP_TOOL_CLASS (parent_class)->control (tool, action, display);
}

static void
gimp_paint_select_tool_cursor_update (GimpTool         *tool,
                                      const GimpCoords *coords,
                                      GdkModifierType   state,
                                      GimpDisplay      *display)
{
  GimpPaintSelectOptions *options  = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (tool);
  GimpCursorModifier      modifier = GIMP_CURSOR_MODIFIER_NONE;

  switch (options->operation)
    {
    case GIMP_CHANNEL_OP_ADD:
      modifier = GIMP_CURSOR_MODIFIER_PLUS;
      break;

    case GIMP_CHANNEL_OP_SUBTRACT:
      modifier = GIMP_CURSOR_MODIFIER_MINUS;
      break;

    case GIMP_CHANNEL_OP_REPLACE:
      modifier = GIMP_CURSOR_MODIFIER_NONE;
      break;

    case GIMP_CHANNEL_OP_INTERSECT:
      modifier = GIMP_CURSOR_MODIFIER_INTERSECT;
      break;
    }

  gimp_tool_control_set_cursor_modifier (tool->control, modifier);

  GIMP_TOOL_CLASS (parent_class)->cursor_update (tool, coords, state, display);
}

static gboolean
gimp_paint_select_tool_can_paint (GimpPaintSelectTool *ps_tool,
                                  GimpDisplay         *display,
                                  gboolean             show_message)
{
  GimpTool      *tool      = GIMP_TOOL (ps_tool);
  GimpGuiConfig *config    = GIMP_GUI_CONFIG (display->gimp->config);
  GimpImage     *image     = gimp_display_get_image (display);
  GList         *drawables = gimp_image_get_selected_drawables (image);
  GimpDrawable  *drawable;

  if (g_list_length (drawables) != 1)
    {
      if (show_message)
        {
          if (g_list_length (drawables) > 1)
            gimp_tool_message_literal (tool, display,
                                       _("Cannot paint select on multiple layers. Select only one layer."));
          else
            gimp_tool_message_literal (tool, display,
                                       _("No active drawables."));
        }

      g_list_free (drawables);

      return FALSE;
    }

  drawable = drawables->data;
  g_list_free (drawables);

  if (gimp_viewable_get_children (GIMP_VIEWABLE (drawable)))
    {
      if (show_message)
        {
          gimp_tool_message_literal (tool, display,
                                     _("Cannot paint select on layer groups."));
        }

      return FALSE;
    }

  if (! gimp_item_is_visible (GIMP_ITEM (drawable)) &&
      ! config->edit_non_visible)
    {
      if (show_message)
        {
          gimp_tool_message_literal (tool, display,
                                     _("The active layer is not visible."));
        }

      return FALSE;
    }

  return TRUE;
}

static gboolean
gimp_paint_select_tool_start (GimpPaintSelectTool *ps_tool,
                              GimpDisplay         *display)
{
  GimpTool               *tool    = GIMP_TOOL (ps_tool);
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (ps_tool);
  GimpImage              *image   = gimp_display_get_image (display);

  g_clear_object (&ps_tool->stroke);
  g_clear_object (&ps_tool->colors);

  if (! options->sample_merged &&
      ! gimp_paint_select_tool_can_paint (ps_tool, display, TRUE))
    return FALSE;

  tool->display   = display;
  g_list_free (tool->drawables);
  tool->drawables = gimp_image_get_selected_drawables (image);

  if (options->sample_merged)
    {
      gimp_pickable_flush (GIMP_PICKABLE (image));

      ps_tool->colors   = g_object_ref (gimp_pickable_get_buffer (GIMP_PICKABLE (image)));
      ps_tool->colors_x = 0;
      ps_tool->colors_y = 0;
    }
  else
    {
      GimpDrawable *drawable = tool->drawables->data;

      ps_tool->colors =
        gimp_pickable_get_buffer_with_effects (GIMP_PICKABLE (drawable));

      gimp_item_get_offset (GIMP_ITEM (drawable),
                            &ps_tool->colors_x,
                            &ps_tool->colors_y);
    }

  /*  new buffers are empty  */
  ps_tool->stroke = gegl_buffer_new (gegl_buffer_get_extent (ps_tool->colors),
                                     babl_format ("Y float"));

  if (! gimp_draw_tool_is_active (GIMP_DRAW_TOOL (ps_tool)))
    gimp_draw_tool_start (GIMP_DRAW_TOOL (ps_tool), display);

  return TRUE;
}

/*  Asks the object finder. Returns NULL if it does not know either.  */
static GeglBuffer *
gimp_paint_select_tool_find_object (GimpPaintSelectTool *ps_tool,
                                    GeglBuffer          *selection,
                                    const GeglRectangle *bounds)
{
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (ps_tool);
  GeglBuffer             *result;
  GArray                 *points;
  GeglBufferIterator     *iter;
  GeglRectangle           extent;
  GeglRectangle           selection_rect;
  gboolean                subtract;

  points = g_array_new (FALSE, FALSE, sizeof (GimpVector2));

  if (! bounds)
    {
      for (guint i = 0; i < ps_tool->path->len; i++)
        {
          GimpVector2 point = g_array_index (ps_tool->path, GimpVector2, i);

          point.x -= ps_tool->colors_x;
          point.y -= ps_tool->colors_y;

          g_array_append_val (points, point);
        }
    }

  result = gimp_object_finder_find (ps_tool->colors, bounds,
                                    points->len ?
                                    &g_array_index (points, GimpVector2, 0).x :
                                    NULL,
                                    points->len,
                                    GIMP_PAINT_SELECT_TOOL_GET_CLASS (ps_tool)->whole_objects,
                                    options->antialias);
  g_array_unref (points);

  /*  this one is only the guide for the slow network, see _tool_select()  */
  if (options->best_quality)
    return result;

  if (! result ||
      (ps_tool->painting_op != GIMP_CHANNEL_OP_ADD &&
       ps_tool->painting_op != GIMP_CHANNEL_OP_SUBTRACT))
    return result;

  /*  Only the difference to the selection, or smooth edges which are selected
   *  twice add up to hard ones.
   */
  subtract = (ps_tool->painting_op == GIMP_CHANNEL_OP_SUBTRACT);

  extent            = *gegl_buffer_get_extent (result);
  selection_rect    = extent;
  selection_rect.x += ps_tool->colors_x;
  selection_rect.y += ps_tool->colors_y;

  iter = gegl_buffer_iterator_new (result, &extent, 0, babl_format ("Y float"),
                                   GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter, selection, &selection_rect, 0,
                            babl_format ("Y float"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat       *mask     = iter->items[0].data;
      const gfloat *selected = iter->items[1].data;

      for (gint i = 0; i < iter->length; i++)
        {
          if (subtract)
            mask[i] = MAX (0.0f, selected[i] - (1.0f - mask[i]));
          else
            mask[i] = MAX (0.0f, mask[i] - selected[i]);
        }
    }

  return result;
}

/*  Selects the object that @guide roughly is, in the background  */
static void
gimp_paint_select_tool_select_best (GimpPaintSelectTool *ps_tool,
                                    GimpDisplay         *display,
                                    GeglBuffer          *guide)
{
  gimp_display_shell_unset_override_cursor (gimp_display_get_shell (display));

  select_subject_start (display, ps_tool->colors,
                        ps_tool->colors_x, ps_tool->colors_y,
                        guide, ps_tool->painting_op);
  g_object_unref (guide);
}

static void
gimp_paint_select_tool_select (GimpPaintSelectTool *ps_tool,
                               GimpDisplay         *display)
{
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (ps_tool);
  GimpDisplayShell       *shell   = gimp_display_get_shell (display);
  GimpImage              *image   = gimp_display_get_image (display);
  GimpChannel            *mask    = gimp_image_get_mask (image);
  GeglBuffer             *selection;
  GeglBuffer             *result;

  selection = gimp_drawable_get_buffer (GIMP_DRAWABLE (mask));

  gimp_display_shell_set_override_cursor (shell, (GimpCursorType) GDK_WATCH);

  if (ps_tool->rectangle)
    {
      GeglRectangle bounds;

      bounds.x      = floor (MIN (ps_tool->start_pos.x, ps_tool->last_pos.x));
      bounds.y      = floor (MIN (ps_tool->start_pos.y, ps_tool->last_pos.y));
      bounds.width  = ceil (MAX (ps_tool->start_pos.x,
                                 ps_tool->last_pos.x)) - bounds.x;
      bounds.height = ceil (MAX (ps_tool->start_pos.y,
                                 ps_tool->last_pos.y)) - bounds.y;

      bounds.x -= ps_tool->colors_x;
      bounds.y -= ps_tool->colors_y;

      result = gimp_paint_select_tool_find_object (ps_tool, selection, &bounds);

      if (result && options->best_quality)
        {
          gimp_paint_select_tool_select_best (ps_tool, display, result);
          return;
        }

      /*  the colors are better than nothing  */
      if (! result)
        result = gimp_segmentation_select_object (ps_tool->colors, &bounds,
                                                  options->antialias);
    }
  else
    {
      result = gimp_paint_select_tool_find_object (ps_tool, selection, NULL);

      if (result && options->best_quality)
        {
          gimp_paint_select_tool_select_best (ps_tool, display, result);
          return;
        }

      if (! result)
        {
          GeglBuffer *nothing = NULL;

          /*  what is selected does not matter when it is replaced  */
          if (ps_tool->painting_op == GIMP_CHANNEL_OP_REPLACE ||
              ps_tool->painting_op == GIMP_CHANNEL_OP_INTERSECT)
            nothing = gegl_buffer_new (gegl_buffer_get_extent (selection),
                                       babl_format ("Y float"));

          result = gimp_segmentation_grow_stroke (ps_tool->colors,
                                                  nothing ? nothing : selection,
                                                  ps_tool->colors_x,
                                                  ps_tool->colors_y,
                                                  ps_tool->stroke,
                                                  ps_tool->painting_op ==
                                                  GIMP_CHANNEL_OP_SUBTRACT,
                                                  options->antialias);
          g_clear_object (&nothing);
        }
    }

  gimp_channel_select_buffer (mask,
                              GIMP_TOOL (ps_tool)->tool_info->label,
                              result,
                              ps_tool->colors_x,
                              ps_tool->colors_y,
                              ps_tool->painting_op,
                              FALSE,
                              0,
                              0);
  gimp_image_flush (image);

  g_object_unref (result);

  gimp_display_shell_unset_override_cursor (shell);
}

static gboolean
gimp_paint_select_tool_key_press (GimpTool    *tool,
                                  GdkEventKey *kevent,
                                  GimpDisplay *display)
{
  return GIMP_TOOL_CLASS (parent_class)->key_press (tool, kevent, display);
}

/* Based on gimp_selection_tool_modifier_key () */
static void
gimp_paint_select_tool_modifier_key (GimpTool        *tool,
                                     GdkModifierType  key,
                                     gboolean         press,
                                     GdkModifierType  state,
                                     GimpDisplay     *display)
{
  GimpPaintSelectTool    *ps_tool = GIMP_PAINT_SELECT_TOOL (tool);
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (ps_tool);
  GdkModifierType         extend_mask;
  GdkModifierType         modify_mask;

  extend_mask = gimp_get_extend_selection_mask ();
  modify_mask = gimp_get_modify_selection_mask ();

  if (key == extend_mask ||
      key == modify_mask ||
      key == GDK_MOD1_MASK)
    {
      GimpChannelOps button_op = options->operation;

      state &= extend_mask | modify_mask | GDK_MOD1_MASK;

      if (press)
        {
          if (key == state || ! state)
            ps_tool->saved_op = options->operation;
        }
      else
        {
          if (! state)
            button_op = ps_tool->saved_op;
        }

      if (state & (extend_mask | modify_mask | GDK_MOD1_MASK))
        {
          /*  Alt counts as the modify (subtract) modifier, like Ctrl. */
          GdkModifierType op_state = state;
          GimpChannelOps  op;

          if (op_state & GDK_MOD1_MASK)
            op_state = (op_state & ~GDK_MOD1_MASK) | modify_mask;

          op = gimp_modifiers_to_channel_op (op_state);

          switch (op)
            {
            case GIMP_CHANNEL_OP_ADD:
              button_op = GIMP_CHANNEL_OP_ADD;
              break;

            case GIMP_CHANNEL_OP_SUBTRACT:
              button_op = GIMP_CHANNEL_OP_SUBTRACT;
              break;

            default:
              /*  painting can only add or subtract  */
              if (GIMP_PAINT_SELECT_TOOL_GET_CLASS (ps_tool)->whole_objects)
                button_op = op;
              break;
            }
        }

      if (button_op != options->operation)
        g_object_set (options, "operation", button_op, NULL);
    }
}

static void
gimp_paint_select_tool_motion (GimpTool         *tool,
                               const GimpCoords *coords,
                               guint32           time,
                               GdkModifierType   state,
                               GimpDisplay      *display)
{
  GimpPaintSelectTool *ps_tool = GIMP_PAINT_SELECT_TOOL (tool);

  GIMP_TOOL_CLASS (parent_class)->motion (tool, coords, time, state, display);

  if (! ps_tool->stroke)
    return;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  if (! ps_tool->rectangle)
    {
      GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (tool);
      gdouble                 dx      = coords->x - ps_tool->last_pos.x;
      gdouble                 dy      = coords->y - ps_tool->last_pos.y;
      gint                    steps;
      gint                    i;

      /*  leave no gaps, however fast the pointer moves  */
      steps = ceil (hypot (dx, dy) / MAX (options->stroke_width / 4.0, 1.0));

      for (i = 1; i <= steps; i++)
        gimp_paint_select_tool_paint_scribble (ps_tool,
                                               ps_tool->last_pos.x + dx * i / steps,
                                               ps_tool->last_pos.y + dy * i / steps);

      gimp_paint_select_tool_toggle_scribbles_visibility (ps_tool);

      if (steps > 0)
        {
          GimpVector2 point = { coords->x, coords->y };

          g_array_append_val (ps_tool->path, point);
        }
    }

  ps_tool->last_pos.x = coords->x;
  ps_tool->last_pos.y = coords->y;

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_paint_select_tool_oper_update (GimpTool         *tool,
                                    const GimpCoords *coords,
                                    GdkModifierType   state,
                                    gboolean          proximity,
                                    GimpDisplay      *display)
{
  GimpPaintSelectTool *ps        = GIMP_PAINT_SELECT_TOOL (tool);
  GimpDrawTool        *draw_tool = GIMP_DRAW_TOOL (tool);

  if (proximity)
    {
      gimp_draw_tool_pause (draw_tool);

      if (! tool->display || display == tool->display)
        {
          ps->last_pos.x = coords->x;
          ps->last_pos.y = coords->y;
        }

      if (! gimp_draw_tool_is_active (draw_tool))
        gimp_draw_tool_start (draw_tool, display);

      gimp_draw_tool_resume (draw_tool);
    }
  else if (gimp_draw_tool_is_active (draw_tool))
    {
      gimp_draw_tool_stop (draw_tool);
    }
}

static GimpUIManager *
gimp_paint_select_tool_get_popup (GimpTool          *tool,
                                  const GimpCoords  *coords,
                                  GdkModifierType    state,
                                  GimpDisplay       *display,
                                  const gchar      **ui_path)
{
  GimpUIManager *ui_manager;

  ui_manager = gimp_selection_tool_get_selection_popup (display, ui_path);

  if (ui_manager)
    return ui_manager;

  return GIMP_TOOL_CLASS (parent_class)->get_popup (tool, coords, state,
                                                    display, ui_path);
}

static void
gimp_paint_select_tool_draw (GimpDrawTool *draw_tool)
{
  GimpPaintSelectTool    *paint_select = GIMP_PAINT_SELECT_TOOL (draw_tool);
  GimpPaintSelectOptions *options      = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (paint_select);
  gint                    size         = options->stroke_width;

  if (paint_select->rectangle)
    {
      gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                    MIN (paint_select->start_pos.x,
                                         paint_select->last_pos.x),
                                    MIN (paint_select->start_pos.y,
                                         paint_select->last_pos.y),
                                    fabs (paint_select->last_pos.x -
                                          paint_select->start_pos.x),
                                    fabs (paint_select->last_pos.y -
                                          paint_select->start_pos.y));
      return;
    }

  if (options->mode == GIMP_PAINT_SELECT_MODE_RECTANGLE ||
      GIMP_PAINT_SELECT_TOOL_GET_CLASS (paint_select)->whole_objects)
    return;

  gimp_draw_tool_add_arc (draw_tool,
                          FALSE,
                          paint_select->last_pos.x - (size / 2.0),
                          paint_select->last_pos.y - (size / 2.0),
                          size, size,
                          0.0, (2.0 * G_PI));
}

static void
gimp_paint_select_tool_options_notify (GimpTool         *tool,
                                       GimpToolOptions  *options,
                                       const GParamSpec *pspec)
{
  GimpPaintSelectTool *ps_tool = GIMP_PAINT_SELECT_TOOL (tool);

  if (! strcmp (pspec->name, "stroke-width") ||
      ! strcmp (pspec->name, "mode"))
    {
      /* This triggers a redraw of the tool pointer, especially useful
       * here when we change the pen size with on-canvas interaction.
       */
      gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
    }

  if (! tool->display)
    return;

  if (! strcmp (pspec->name, "stroke-width") && ps_tool->scribble)
    {
      g_object_unref (ps_tool->scribble);
      ps_tool->scribble = NULL;
    }
  else if (! strcmp (pspec->name, "show-scribbles"))
    {
      gimp_paint_select_tool_toggle_scribbles_visibility (ps_tool);
    }
}

static void
gimp_paint_select_tool_halt (GimpPaintSelectTool *ps_tool)
{
  GimpTool *tool = GIMP_TOOL (ps_tool);

  g_clear_object (&ps_tool->stroke);
  g_clear_object (&ps_tool->colors);
  g_clear_object (&ps_tool->scribble);
  g_clear_pointer (&ps_tool->path, g_array_unref);

  ps_tool->rectangle = FALSE;

  if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
    gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

  if (tool->display)
    gimp_display_shell_set_mask (gimp_display_get_shell (tool->display),
                                 NULL, 0, 0, NULL, FALSE);

  tool->display = NULL;
  g_clear_pointer (&tool->drawables, g_list_free);
}

static void
gimp_paint_select_tool_init_scribble (GimpPaintSelectTool *ps_tool)
{
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (ps_tool);
  GimpScanConvert        *scan_convert;
  GimpVector2             points[2];
  gint                    size   = options->stroke_width;
  gdouble                 radius = size / 2.0;
  GeglRectangle           square = { 0, 0, size, size };

  g_clear_object (&ps_tool->scribble);

  ps_tool->scribble = gegl_buffer_linear_new (&square, babl_format ("Y float"));

  points[0].x = points[1].x = radius;
  points[0].y = points[1].y = radius;
  points[1].x += 0.01;
  points[1].y += 0.01;

  scan_convert = gimp_scan_convert_new ();
  gimp_scan_convert_add_polyline (scan_convert, 2, points, FALSE);
  gimp_scan_convert_stroke (scan_convert, size,
                            GIMP_JOIN_ROUND, GIMP_CAP_ROUND, 10.0,
                            0.0, NULL);
  gimp_scan_convert_compose (scan_convert, ps_tool->scribble, 0, 0);
  gimp_scan_convert_free (scan_convert);
}

static void
gimp_paint_select_tool_paint_scribble (GimpPaintSelectTool *ps_tool,
                                       gdouble              x,
                                       gdouble              y)
{
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (ps_tool);
  GeglBufferIterator     *iter;
  GeglRectangle           area;
  GeglRectangle           scribble_area;
  gint                    size    = options->stroke_width;

  if (! ps_tool->scribble)
    gimp_paint_select_tool_init_scribble (ps_tool);

  area.x      = floor (x - size / 2.0 + 0.5) - ps_tool->colors_x;
  area.y      = floor (y - size / 2.0 + 0.5) - ps_tool->colors_y;
  area.width  = size;
  area.height = size;

  scribble_area = area;

  if (! gegl_rectangle_intersect (&area, &area,
                                  gegl_buffer_get_extent (ps_tool->stroke)))
    return;

  scribble_area.x      = area.x - scribble_area.x;
  scribble_area.y      = area.y - scribble_area.y;
  scribble_area.width  = area.width;
  scribble_area.height = area.height;

  iter = gegl_buffer_iterator_new (ps_tool->stroke, &area, 0,
                                   babl_format ("Y float"),
                                   GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter, ps_tool->scribble, &scribble_area, 0,
                            babl_format ("Y float"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat *stroke   = iter->items[0].data;
      gfloat *scribble = iter->items[1].data;
      gint    count    = iter->length;

      while (count--)
        {
          /*  always at least one pixel, even with the smallest brush  */
          if (*scribble >= 0.5f || size == 1)
            *stroke = 1.0f;

          stroke++;
          scribble++;
        }
    }
}

static void
gimp_paint_select_tool_toggle_scribbles_visibility (GimpPaintSelectTool *ps_tool)
{
  GimpTool               *tool    = GIMP_TOOL (ps_tool);
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_TOOL_GET_OPTIONS (tool);
  GimpDisplayShell       *shell;

  if (! tool->display)
    return;

  shell = gimp_display_get_shell (tool->display);

  if (options->show_scribbles && ps_tool->stroke)
    {
      GeglColor *color = gegl_color_new ("fuchsia");

      gimp_color_set_alpha (color, 0.5);

      gimp_display_shell_set_mask (shell,
                                   ps_tool->stroke,
                                   ps_tool->colors_x,
                                   ps_tool->colors_y,
                                   color,
                                   FALSE);
      g_object_unref (color);
    }
  else
    {
      gimp_display_shell_set_mask (shell, NULL, 0, 0, NULL, FALSE);
    }
}
