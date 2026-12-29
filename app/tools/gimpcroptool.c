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

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "config/gimpcoreconfig.h"

#include "core/gimp.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimpimage-crop.h"
#include "core/gimpimage-transform.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitem.h"
#include "core/gimplayer.h"
#include "core/gimppickable.h"
#include "core/gimpprogress.h"
#include "core/gimpprojection.h"
#include "core/gimprasterizable.h"
#include "core/gimpsteps.h"
#include "core/gimptoolinfo.h"
#include "core/gimpturn.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "display/gimpcanvasitem.h"
#include "display/gimpcanvaspassepartout.h"
#include "display/gimpcanvasrectangle.h"
#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimptoolgui.h"
#include "display/gimptoolrectangle.h"

#include "gimpcropoptions.h"
#include "gimpcroptool.h"
#include "gimprectangleoptions.h"
#include "gimptoolcontrol.h"
#include "gimptools-utils.h"
#include "tool_manager.h"

#include "gimp-intl.h"


#define RESPONSE_RESET   1
#define RESPONSE_DISCARD 2

/*  A shorter line is a click that went wrong, in pixels on the screen  */
#define MIN_LINE 10


/*  One step of the crop, for undo  */
typedef struct
{
  gdouble  wanted[4];
  gboolean edited;
  gdouble  angle;
  gboolean typed;     /*  a number is changed many times, that is one step  */
} CropState;


static void      gimp_crop_tool_constructed                (GObject              *object);
static void      gimp_crop_tool_dispose                    (GObject              *object);

static void      gimp_crop_tool_control                    (GimpTool             *tool,
                                                            GimpToolAction        action,
                                                            GimpDisplay          *display);
static void      gimp_crop_tool_button_press               (GimpTool             *tool,
                                                            const GimpCoords     *coords,
                                                            guint32               time,
                                                            GdkModifierType       state,
                                                            GimpButtonPressType   press_type,
                                                            GimpDisplay          *display);
static void      gimp_crop_tool_button_release             (GimpTool             *tool,
                                                            const GimpCoords     *coords,
                                                            guint32               time,
                                                            GdkModifierType       state,
                                                            GimpButtonReleaseType release_type,
                                                            GimpDisplay          *display);
static void      gimp_crop_tool_motion                     (GimpTool             *tool,
                                                            const GimpCoords     *coords,
                                                            guint32               time,
                                                            GdkModifierType       state,
                                                            GimpDisplay          *display);
static void      gimp_crop_tool_options_notify             (GimpTool             *tool,
                                                            GimpToolOptions      *options,
                                                            const GParamSpec     *pspec);

static void      gimp_crop_tool_oper_update                (GimpTool             *tool,
                                                            const GimpCoords     *coords,
                                                            GdkModifierType       state,
                                                            gboolean              proximity,
                                                            GimpDisplay          *display);
static void      gimp_crop_tool_cursor_update              (GimpTool             *tool,
                                                            const GimpCoords     *coords,
                                                            GdkModifierType       state,
                                                            GimpDisplay          *display);
static const gchar * gimp_crop_tool_can_undo               (GimpTool             *tool,
                                                            GimpDisplay          *display);
static const gchar * gimp_crop_tool_can_redo               (GimpTool             *tool,
                                                            GimpDisplay          *display);
static gboolean  gimp_crop_tool_undo                       (GimpTool             *tool,
                                                            GimpDisplay          *display);
static gboolean  gimp_crop_tool_redo                       (GimpTool             *tool,
                                                            GimpDisplay          *display);

static void      gimp_crop_tool_draw                       (GimpDrawTool         *draw_tool);

static void      gimp_crop_tool_rectangle_changed          (GimpToolWidget       *rectangle,
                                                            GimpCropTool         *crop_tool);
static void      gimp_crop_tool_rectangle_response         (GimpToolWidget       *rectangle,
                                                            gint                  response_id,
                                                            GimpCropTool         *crop_tool);
static void      gimp_crop_tool_rectangle_change_complete  (GimpToolRectangle    *rectangle,
                                                            GimpCropTool         *crop_tool);

static void      gimp_crop_tool_queue_start                (GimpCropTool         *crop_tool);
static void      gimp_crop_tool_get_full                   (GimpCropTool         *crop_tool,
                                                            GimpTurnFrame         frame);
static gboolean  gimp_crop_tool_shows_all                  (GimpCropTool         *crop_tool);
static void      gimp_crop_tool_reset                      (GimpCropTool         *crop_tool);
static void      gimp_crop_tool_fit                        (GimpCropTool         *crop_tool);
static void      gimp_crop_tool_set_angle                  (GimpCropTool         *crop_tool,
                                                            gdouble               angle);
static void      gimp_crop_tool_push_state                 (GimpCropTool         *crop_tool,
                                                            gboolean              typed);
static void      gimp_crop_tool_update_gui                 (GimpCropTool         *crop_tool);
static void      gimp_crop_tool_gui_response               (GimpToolGui          *gui,
                                                            gint                  response_id,
                                                            GimpCropTool         *crop_tool);
static void      gimp_crop_tool_start                      (GimpCropTool         *crop_tool,
                                                            GimpDisplay          *display);
static void      gimp_crop_tool_commit                     (GimpCropTool         *crop_tool);
static void      gimp_crop_tool_halt                       (GimpCropTool         *crop_tool);

static void      gimp_crop_tool_update_option_defaults     (GimpCropTool         *crop_tool,
                                                            gboolean              ignore_pending);
static GimpRectangleConstraint
                 gimp_crop_tool_get_constraint             (GimpCropTool         *crop_tool);

static void      gimp_crop_tool_image_changed              (GimpCropTool         *crop_tool,
                                                            GimpImage            *image,
                                                            GimpContext          *context);
static void      gimp_crop_tool_image_size_changed         (GimpCropTool         *crop_tool);
static void   gimp_crop_tool_image_selected_layers_changed (GimpCropTool         *crop_tool);
static void      gimp_crop_tool_layer_size_changed         (GimpCropTool         *crop_tool);

static void      gimp_crop_tool_auto_shrink                (GimpCropTool         *crop_tool);


G_DEFINE_TYPE (GimpCropTool, gimp_crop_tool, GIMP_TYPE_DRAW_TOOL)

#define parent_class gimp_crop_tool_parent_class


/*  public functions  */

void
gimp_crop_tool_register (GimpToolRegisterCallback  callback,
                         gpointer                  data)
{
  (* callback) (GIMP_TYPE_CROP_TOOL,
                GIMP_TYPE_CROP_OPTIONS,
                gimp_crop_options_gui,
                GIMP_CONTEXT_PROP_MASK_FOREGROUND |
                GIMP_CONTEXT_PROP_MASK_BACKGROUND |
                GIMP_CONTEXT_PROP_MASK_PATTERN,
                "gimp-crop-tool",
                _("Crop"),
                _("Crop Tool: Remove edge areas from image or layer"),
                N_("_Crop"), "C",
                NULL, GIMP_HELP_TOOL_CROP,
                GIMP_ICON_TOOL_CROP,
                data);
}

static void
gimp_crop_tool_class_init (GimpCropToolClass *klass)
{
  GObjectClass      *object_class    = G_OBJECT_CLASS (klass);
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  object_class->constructed  = gimp_crop_tool_constructed;
  object_class->dispose      = gimp_crop_tool_dispose;

  tool_class->control        = gimp_crop_tool_control;
  tool_class->button_press   = gimp_crop_tool_button_press;
  tool_class->button_release = gimp_crop_tool_button_release;
  tool_class->motion         = gimp_crop_tool_motion;
  tool_class->options_notify = gimp_crop_tool_options_notify;
  tool_class->oper_update    = gimp_crop_tool_oper_update;
  tool_class->cursor_update  = gimp_crop_tool_cursor_update;
  tool_class->can_undo       = gimp_crop_tool_can_undo;
  tool_class->can_redo       = gimp_crop_tool_can_redo;
  tool_class->undo           = gimp_crop_tool_undo;
  tool_class->redo           = gimp_crop_tool_redo;
  tool_class->is_destructive = FALSE;

  draw_tool_class->draw      = gimp_crop_tool_draw;
}

static void
gimp_crop_tool_init (GimpCropTool *crop_tool)
{
  GimpTool *tool = GIMP_TOOL (crop_tool);

  crop_tool->states = g_array_new (FALSE, FALSE, sizeof (CropState));

  gimp_tool_control_set_wants_click      (tool->control, TRUE);
  gimp_tool_control_set_active_modifiers (tool->control,
                                          GIMP_TOOL_ACTIVE_MODIFIERS_SEPARATE);
  gimp_tool_control_set_precision        (tool->control,
                                          GIMP_CURSOR_PRECISION_PIXEL_BORDER);
  gimp_tool_control_set_cursor           (tool->control,
                                          GIMP_CURSOR_CROSSHAIR_SMALL);
  gimp_tool_control_set_tool_cursor      (tool->control,
                                          GIMP_TOOL_CURSOR_CROP);

  gimp_draw_tool_set_default_status (GIMP_DRAW_TOOL (tool),
                                     _("Click-Drag to draw a crop rectangle"));
}

static void
gimp_crop_tool_constructed (GObject *object)
{
  GimpTool     *tool      = GIMP_TOOL (object);
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (tool);
  GimpContext  *context;
  GimpToolInfo *tool_info;

  G_OBJECT_CLASS (parent_class)->constructed (object);

  tool_info = GIMP_TOOL (crop_tool)->tool_info;

  context = gimp_get_user_context (tool_info->gimp);

  g_signal_connect_object (context, "image-changed",
                           G_CALLBACK (gimp_crop_tool_image_changed),
                           crop_tool,
                           G_CONNECT_SWAPPED);

  /* Make sure we are connected to "size-changed" for the initial
   * image.
   */
  gimp_crop_tool_image_changed (crop_tool,
                                gimp_context_get_image (context),
                                context);
}

static void
gimp_crop_tool_dispose (GObject *object)
{
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (object);

  /* Clean up current_image and current_layers. */
  gimp_crop_tool_image_changed (crop_tool, NULL, NULL);

  g_clear_handle_id (&crop_tool->start_idle_id, g_source_remove);
  g_clear_object (&crop_tool->gui);
  g_clear_pointer (&crop_tool->states, g_array_unref);
  g_clear_weak_pointer (&crop_tool->shade);

  G_OBJECT_CLASS (parent_class)->dispose (object);
}

static void
gimp_crop_tool_control (GimpTool       *tool,
                        GimpToolAction  action,
                        GimpDisplay    *display)
{
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (tool);

  switch (action)
    {
    case GIMP_TOOL_ACTION_PAUSE:
    case GIMP_TOOL_ACTION_RESUME:
      break;

    case GIMP_TOOL_ACTION_HALT:
      gimp_crop_tool_halt (crop_tool);
      break;

    case GIMP_TOOL_ACTION_COMMIT:
      gimp_crop_tool_commit (crop_tool);
      break;
    }

  GIMP_TOOL_CLASS (parent_class)->control (tool, action, display);
}

static void
gimp_crop_tool_button_press (GimpTool            *tool,
                             const GimpCoords    *coords,
                             guint32              time,
                             GdkModifierType      state,
                             GimpButtonPressType  press_type,
                             GimpDisplay         *display)
{
  GimpCropTool          *crop_tool = GIMP_CROP_TOOL (tool);
  GimpCropOptions       *options   = GIMP_CROP_TOOL_GET_OPTIONS (tool);
  GimpToolRectangle     *rectangle;
  GimpRectangleFunction  function;

  if (tool->display && display != tool->display)
    gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, tool->display);

  if (! tool->display)
    {
      gimp_crop_tool_start (crop_tool, display);

      gimp_tool_widget_hover (crop_tool->widget, coords, state, TRUE);
    }

  rectangle = GIMP_TOOL_RECTANGLE (crop_tool->widget);
  function  = gimp_tool_rectangle_get_function (rectangle);

  crop_tool->drag       = GIMP_CROP_DRAG_NONE;
  crop_tool->drag_x1    = crop_tool->drag_x2 = coords->x;
  crop_tool->drag_y1    = crop_tool->drag_y2 = coords->y;
  crop_tool->drag_angle = crop_tool->angle;

  if (options->straighten)
    {
      gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
      crop_tool->drag = GIMP_CROP_DRAG_LINE;
      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

      gimp_tool_control_activate (tool->control);
      return;
    }

  if (gimp_crop_tool_shows_all (crop_tool) &&
      (function == GIMP_TOOL_RECTANGLE_MOVING ||
       function == GIMP_TOOL_RECTANGLE_DEAD))
    {
      /*  There is nowhere to move a frame around everything, so the user
       *  wants to draw a smaller one.
       */
      gimp_tool_rectangle_set_function (rectangle,
                                        GIMP_TOOL_RECTANGLE_CREATING);
    }
  else if (function == GIMP_TOOL_RECTANGLE_CREATING && ! options->layer_only)
    {
      /*  Outside of the frame  */
      crop_tool->drag = GIMP_CROP_DRAG_TURN;

      gimp_tool_control_activate (tool->control);
      return;
    }

  if (gimp_tool_widget_button_press (crop_tool->widget, coords, time, state,
                                     press_type))
    {
      crop_tool->grab_widget = crop_tool->widget;
    }

  gimp_tool_control_activate (tool->control);
}

static void
gimp_crop_tool_button_release (GimpTool              *tool,
                               const GimpCoords      *coords,
                               guint32                time,
                               GdkModifierType        state,
                               GimpButtonReleaseType  release_type,
                               GimpDisplay           *display)
{
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (tool);

  gimp_tool_control_halt (tool->control);

  if (crop_tool->drag == GIMP_CROP_DRAG_LINE)
    {
      GimpDisplayShell *shell = gimp_display_get_shell (display);
      gdouble           dx    = crop_tool->drag_x2 - crop_tool->drag_x1;
      gdouble           dy    = crop_tool->drag_y2 - crop_tool->drag_y1;

      gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
      crop_tool->drag = GIMP_CROP_DRAG_NONE;
      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

      if (release_type != GIMP_BUTTON_RELEASE_CANCEL &&
          hypot (dx * shell->scale_x, dy * shell->scale_y) >= MIN_LINE)
        {
          gdouble turn = gimp_turn_to_level_line (crop_tool->drag_x1,
                                                  crop_tool->drag_y1,
                                                  crop_tool->drag_x2,
                                                  crop_tool->drag_y2);

          gimp_crop_tool_set_angle (crop_tool, crop_tool->angle + turn);
          gimp_crop_tool_push_state (crop_tool, FALSE);

          g_object_set (gimp_tool_get_options (tool),
                        "straighten", FALSE,
                        NULL);
        }

      return;
    }
  else if (crop_tool->drag == GIMP_CROP_DRAG_TURN)
    {
      crop_tool->drag = GIMP_CROP_DRAG_NONE;

      if (release_type == GIMP_BUTTON_RELEASE_NORMAL)
        gimp_crop_tool_push_state (crop_tool, FALSE);
      else
        gimp_crop_tool_set_angle (crop_tool, crop_tool->drag_angle);

      gimp_crop_tool_update_gui (crop_tool);

      return;
    }

  if (crop_tool->grab_widget)
    {
      /*  A click into the frame around everything is not a new frame  */
      if (gimp_tool_rectangle_rectangle_is_new (GIMP_TOOL_RECTANGLE (crop_tool->widget)) &&
          (release_type == GIMP_BUTTON_RELEASE_CLICK ||
           release_type == GIMP_BUTTON_RELEASE_NO_MOTION))
        {
          release_type = GIMP_BUTTON_RELEASE_CANCEL;
        }

      gimp_tool_widget_button_release (crop_tool->grab_widget,
                                       coords, time, state, release_type);
      crop_tool->grab_widget = NULL;
    }

  if (tool->display && ! gimp_crop_tool_shows_all (crop_tool))
    gimp_tool_push_status (tool, display, _("Click or press Enter to crop"));
}

static void
gimp_crop_tool_motion (GimpTool         *tool,
                       const GimpCoords *coords,
                       guint32           time,
                       GdkModifierType   state,
                       GimpDisplay      *display)
{
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (tool);

  if (crop_tool->drag == GIMP_CROP_DRAG_LINE)
    {
      gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

      crop_tool->drag_x2 = coords->x;
      crop_tool->drag_y2 = coords->y;

      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

      /*  TRANSLATORS: an angle in degrees  */
      gimp_tool_replace_status (tool, display, _("Turn by %.1f°"),
                                gimp_turn_to_level_line (crop_tool->drag_x1,
                                                         crop_tool->drag_y1,
                                                         crop_tool->drag_x2,
                                                         crop_tool->drag_y2));
    }
  else if (crop_tool->drag == GIMP_CROP_DRAG_TURN)
    {
      GimpImage *image    = gimp_display_get_image (display);
      gdouble    center_x = gimp_image_get_width  (image) / 2.0;
      gdouble    center_y = gimp_image_get_height (image) / 2.0;
      gdouble    turn;

      /*  The point below the mouse follows it around the center  */
      turn = gimp_rad_to_deg (atan2 (coords->y - center_y,
                                     coords->x - center_x) -
                              atan2 (crop_tool->drag_y1 - center_y,
                                     crop_tool->drag_x1 - center_x));

      if (turn > 180.0)
        turn -= 360.0;
      else if (turn < -180.0)
        turn += 360.0;

      gimp_crop_tool_set_angle (crop_tool, crop_tool->drag_angle + turn);

      gimp_tool_replace_status (tool, display, _("Angle: %.1f°"),
                                crop_tool->angle);
    }
  else if (crop_tool->grab_widget)
    {
      gimp_tool_widget_motion (crop_tool->grab_widget, coords, time, state);
    }
}

static void
gimp_crop_tool_oper_update (GimpTool         *tool,
                            const GimpCoords *coords,
                            GdkModifierType   state,
                            gboolean          proximity,
                            GimpDisplay      *display)
{
  GimpCropTool    *crop_tool = GIMP_CROP_TOOL (tool);
  GimpCropOptions *options   = GIMP_CROP_TOOL_GET_OPTIONS (tool);
  const gchar     *status    = NULL;

  GIMP_TOOL_CLASS (parent_class)->oper_update (tool, coords, state, proximity,
                                               display);

  if (! crop_tool->widget || display != tool->display || ! proximity)
    return;

  if (options->straighten)
    {
      status = _("Draw a line along the horizon or a wall");
    }
  else
    {
      switch (gimp_tool_rectangle_get_function (GIMP_TOOL_RECTANGLE (crop_tool->widget)))
        {
        case GIMP_TOOL_RECTANGLE_CREATING:
          if (options->layer_only)
            status = _("Click-Drag to draw a crop rectangle");
          else
            status = _("Drag to turn the image");
          break;

        case GIMP_TOOL_RECTANGLE_MOVING:
        case GIMP_TOOL_RECTANGLE_DEAD:
          if (gimp_crop_tool_shows_all (crop_tool))
            status = _("Drag to draw a frame, or drag the edges");
          else
            status = _("Drag to move the frame, click or press Enter to crop");
          break;

        default:
          status = _("Drag to change the frame");
          break;
        }
    }

  gimp_tool_replace_status (tool, display, "%s", status);
}

static void
gimp_crop_tool_cursor_update (GimpTool         *tool,
                              const GimpCoords *coords,
                              GdkModifierType   state,
                              GimpDisplay      *display)
{
  GimpCropTool    *crop_tool = GIMP_CROP_TOOL (tool);
  GimpCropOptions *options   = GIMP_CROP_TOOL_GET_OPTIONS (tool);

  if (crop_tool->widget && display == tool->display)
    {
      GimpRectangleFunction function;

      function = gimp_tool_rectangle_get_function (GIMP_TOOL_RECTANGLE (crop_tool->widget));

      if (options->straighten)
        {
          gimp_tool_set_cursor (tool, display,
                                GIMP_CURSOR_CROSSHAIR_SMALL,
                                GIMP_TOOL_CURSOR_MEASURE,
                                GIMP_CURSOR_MODIFIER_NONE);
          return;
        }
      else if (function == GIMP_TOOL_RECTANGLE_CREATING && ! options->layer_only)
        {
          gimp_tool_set_cursor (tool, display,
                                GIMP_CURSOR_MOUSE,
                                GIMP_TOOL_CURSOR_ROTATE,
                                GIMP_CURSOR_MODIFIER_NONE);
          return;
        }
      else if (function == GIMP_TOOL_RECTANGLE_MOVING &&
               gimp_crop_tool_shows_all (crop_tool))
        {
          gimp_tool_set_cursor (tool, display,
                                GIMP_CURSOR_CROSSHAIR_SMALL,
                                GIMP_TOOL_CURSOR_CROP,
                                GIMP_CURSOR_MODIFIER_NONE);
          return;
        }
    }

  GIMP_TOOL_CLASS (parent_class)->cursor_update (tool, coords, state, display);
}

static const gchar *
gimp_crop_tool_can_undo (GimpTool    *tool,
                         GimpDisplay *display)
{
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (tool);

  if (display != tool->display || crop_tool->state == 0)
    return NULL;

  return _("Crop Step");
}

static const gchar *
gimp_crop_tool_can_redo (GimpTool    *tool,
                         GimpDisplay *display)
{
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (tool);

  if (display != tool->display ||
      crop_tool->state + 1 >= crop_tool->states->len)
    return NULL;

  return _("Crop Step");
}

static void
gimp_crop_tool_go_to_state (GimpCropTool *crop_tool,
                            guint         index)
{
  const CropState *state = &g_array_index (crop_tool->states, CropState, index);

  crop_tool->state  = index;
  crop_tool->edited = state->edited;
  memcpy (crop_tool->wanted, state->wanted, sizeof (crop_tool->wanted));

  gimp_crop_tool_set_angle (crop_tool, state->angle);
  gimp_crop_tool_update_gui (crop_tool);
}

static gboolean
gimp_crop_tool_undo (GimpTool    *tool,
                     GimpDisplay *display)
{
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (tool);

  gimp_crop_tool_go_to_state (crop_tool, crop_tool->state - 1);

  return TRUE;
}

static gboolean
gimp_crop_tool_redo (GimpTool    *tool,
                     GimpDisplay *display)
{
  GimpCropTool *crop_tool = GIMP_CROP_TOOL (tool);

  gimp_crop_tool_go_to_state (crop_tool, crop_tool->state + 1);

  return TRUE;
}

static void
gimp_crop_tool_draw (GimpDrawTool *draw_tool)
{
  GimpCropTool     *crop_tool = GIMP_CROP_TOOL (draw_tool);
  GimpDisplay      *display   = draw_tool->display;
  GimpDisplayShell *shell     = gimp_display_get_shell (display);

  if (crop_tool->angle != 0.0)
    {
      GimpImage    *image  = gimp_display_get_image (display);
      gint          width  = gimp_image_get_width  (image);
      gint          height = gimp_image_get_height (image);
      GimpPickable *pickable;
      GimpMatrix3   matrix;
      gboolean      highlight;
      gdouble       opacity;

      gimp_turn_get_matrix (width, height, crop_tool->angle, &matrix);

      if (shell->show_all)
        pickable = GIMP_PICKABLE (gimp_image_get_projection (image));
      else
        pickable = GIMP_PICKABLE (image);

      gimp_draw_tool_add_transform_preview (draw_tool, pickable, &matrix,
                                            0, 0, width, height);

      /*  The shade of the display is below the preview, so add another one  */
      g_object_get (gimp_tool_get_options (GIMP_TOOL (draw_tool)),
                    "highlight",         &highlight,
                    "highlight-opacity", &opacity,
                    NULL);

      if (highlight)
        {
          GimpCanvasItem *shade;
          gdouble         x1, y1, x2, y2;

          gimp_tool_rectangle_get_public_rect (GIMP_TOOL_RECTANGLE (crop_tool->widget),
                                               &x1, &y1, &x2, &y2);

          shade = gimp_canvas_passe_partout_new (shell, x1, y1,
                                                 x2 - x1, y2 - y1);
          g_object_set (shade,
                        "turn",    crop_tool->angle,
                        "opacity", opacity,
                        NULL);

          gimp_draw_tool_add_preview (draw_tool, shade);

          g_set_weak_pointer (&crop_tool->shade, shade);
          g_object_unref (shade);
        }
    }

  GIMP_DRAW_TOOL_CLASS (parent_class)->draw (draw_tool);

  if (crop_tool->drag == GIMP_CROP_DRAG_LINE)
    {
      gimp_draw_tool_add_line (draw_tool,
                               crop_tool->drag_x1, crop_tool->drag_y1,
                               crop_tool->drag_x2, crop_tool->drag_y2);
      gimp_draw_tool_add_handle (draw_tool, GIMP_HANDLE_CROSS,
                                 crop_tool->drag_x1, crop_tool->drag_y1,
                                 GIMP_TOOL_HANDLE_SIZE_CROSS,
                                 GIMP_TOOL_HANDLE_SIZE_CROSS,
                                 GIMP_HANDLE_ANCHOR_CENTER);
      gimp_draw_tool_add_handle (draw_tool, GIMP_HANDLE_CROSS,
                                 crop_tool->drag_x2, crop_tool->drag_y2,
                                 GIMP_TOOL_HANDLE_SIZE_CROSS,
                                 GIMP_TOOL_HANDLE_SIZE_CROSS,
                                 GIMP_HANDLE_ANCHOR_CENTER);
    }
}

static void
gimp_crop_tool_options_notify (GimpTool         *tool,
                               GimpToolOptions  *options,
                               const GParamSpec *pspec)
{
  GimpCropTool    *crop_tool    = GIMP_CROP_TOOL (tool);
  GimpCropOptions *crop_options = GIMP_CROP_OPTIONS (options);

  if (! strcmp (pspec->name, "layer-only") ||
      ! strcmp (pspec->name, "allow-growing"))
    {
      if (crop_tool->widget)
        {
          /*  only the whole image can be turned  */
          if (crop_options->layer_only)
            {
              if (crop_options->straighten)
                g_object_set (options, "straighten", FALSE, NULL);

              gimp_crop_tool_set_angle (crop_tool, 0.0);
            }

          crop_tool->updating++;
          gimp_tool_rectangle_set_constraint (GIMP_TOOL_RECTANGLE (crop_tool->widget),
                                              gimp_crop_tool_get_constraint (crop_tool));
          crop_tool->updating--;

          /*  the default proportions are those of what we crop  */
          if (! crop_tool->edited)
            gimp_crop_tool_update_option_defaults (crop_tool, TRUE);

          gimp_crop_tool_fit (crop_tool);
          gimp_crop_tool_update_gui (crop_tool);
        }
      else
        {
          gimp_crop_tool_update_option_defaults (crop_tool, FALSE);
        }
    }
  else if (! crop_tool->widget || crop_tool->updating || crop_tool->grab_widget)
    {
      return;
    }
  else if (! strcmp (pspec->name, "angle"))
    {
      /*  Our own change may be announced late, when "updating" is over. Don't
       *  answer it, that would go on forever.
       */
      if (crop_options->angle == crop_tool->angle)
        return;

      if (crop_options->angle != 0.0 && crop_options->layer_only)
        g_object_set (options, "layer-only", FALSE, NULL);

      gimp_crop_tool_set_angle (crop_tool, crop_options->angle);
      gimp_crop_tool_push_state (crop_tool, TRUE);
    }
  else if (! strcmp (pspec->name, "straighten"))
    {
      if (crop_options->straighten)
        {
          if (crop_options->layer_only)
            g_object_set (options, "layer-only", FALSE, NULL);

          gimp_tool_replace_status (tool, tool->display, "%s",
                                    _("Draw a line along the horizon or a wall"));
        }
      else
        {
          gimp_tool_pop_status (tool, tool->display);
        }
    }
  else if (g_str_has_prefix (pspec->name, "fixed-rule")    ||
           g_str_has_prefix (pspec->name, "desired-fixed") ||
           g_str_has_prefix (pspec->name, "aspect-"))
    {
      /*  the frame we made ourselves follows the wishes of the user  */
      if (! crop_tool->edited)
        {
          gimp_crop_tool_fit (crop_tool);
          gimp_crop_tool_update_gui (crop_tool);
        }
    }
}

static void
gimp_crop_tool_rectangle_changed (GimpToolWidget *rectangle,
                                  GimpCropTool   *crop_tool)
{
  if (crop_tool->shade)
    {
      gdouble x1, y1, x2, y2;

      gimp_tool_rectangle_get_public_rect (GIMP_TOOL_RECTANGLE (rectangle),
                                           &x1, &y1, &x2, &y2);

      gimp_canvas_rectangle_set (crop_tool->shade, x1, y1, x2 - x1, y2 - y1);
    }
}

static void
gimp_crop_tool_rectangle_response (GimpToolWidget *rectangle,
                                   gint            response_id,
                                   GimpCropTool   *crop_tool)
{
  GimpTool *tool = GIMP_TOOL (crop_tool);

  switch (response_id)
    {
    case GIMP_TOOL_WIDGET_RESPONSE_CONFIRM:
      /*  Without a change by hand, the user can still ask for it. Leaving the
       *  tool is not enough then, see gimp_crop_tool_commit().
       */
      if (! gimp_crop_tool_shows_all (crop_tool))
        crop_tool->edited = TRUE;

      gimp_tool_control (tool, GIMP_TOOL_ACTION_COMMIT, tool->display);
      gimp_crop_tool_queue_start (crop_tool);
      break;

    case GIMP_TOOL_WIDGET_RESPONSE_CANCEL:
      gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, tool->display);
      gimp_crop_tool_queue_start (crop_tool);
      break;
    }
}

static void
gimp_crop_tool_rectangle_change_complete (GimpToolRectangle *rectangle,
                                          GimpCropTool      *crop_tool)
{
  GimpTurnFrame frame;

  gimp_tool_rectangle_get_public_rect (GIMP_TOOL_RECTANGLE (rectangle),
                                       &frame[0], &frame[1],
                                       &frame[2], &frame[3]);

  /*  A drag against the edge of the image may not change anything  */
  if (! crop_tool->updating &&
      memcmp (frame, crop_tool->shown, sizeof (frame)))
    {
      memcpy (crop_tool->wanted, frame, sizeof (frame));
      memcpy (crop_tool->shown,  frame, sizeof (frame));

      crop_tool->edited = ! gimp_crop_tool_shows_all (crop_tool);

      gimp_crop_tool_push_state (crop_tool, FALSE);
      gimp_crop_tool_update_gui (crop_tool);
    }

  gimp_crop_tool_update_option_defaults (crop_tool, FALSE);
}

static gboolean
gimp_crop_tool_start_idle (GimpCropTool *crop_tool)
{
  GimpTool    *tool = GIMP_TOOL (crop_tool);
  Gimp        *gimp = tool->tool_info->gimp;
  GimpDisplay *display;

  crop_tool->start_idle_id = 0;

  display = gimp_context_get_display (gimp_get_user_context (gimp));

  if (tool_manager_get_active (gimp) == tool &&
      ! tool->display                        &&
      display                                &&
      gimp_display_get_image (display))
    {
      gimp_crop_tool_start (crop_tool, display);
    }

  return G_SOURCE_REMOVE;
}

/*  Shows the frame without waiting for a click. Not right now, because the
 *  tool, the image or the display may be in the middle of a change.
 */
static void
gimp_crop_tool_queue_start (GimpCropTool *crop_tool)
{
  if (! crop_tool->start_idle_id)
    crop_tool->start_idle_id =
      g_idle_add ((GSourceFunc) gimp_crop_tool_start_idle, crop_tool);
}

/*  The bounds of what will be cropped  */
static void
gimp_crop_tool_get_full (GimpCropTool  *crop_tool,
                         GimpTurnFrame  frame)
{
  GimpTool        *tool    = GIMP_TOOL (crop_tool);
  GimpCropOptions *options = GIMP_CROP_TOOL_GET_OPTIONS (tool);
  GimpImage       *image   = gimp_display_get_image (tool->display);
  GList           *layers  = NULL;
  GList           *iter;

  if (options->layer_only)
    layers = gimp_image_get_selected_layers (image);

  frame[0] = 0.0;
  frame[1] = 0.0;
  frame[2] = gimp_image_get_width  (image);
  frame[3] = gimp_image_get_height (image);

  for (iter = layers; iter; iter = iter->next)
    {
      gint    x, y;
      gdouble x2, y2;

      gimp_item_get_offset (iter->data, &x, &y);
      x2 = x + gimp_item_get_width  (iter->data);
      y2 = y + gimp_item_get_height (iter->data);

      frame[0] = iter == layers ? x  : MIN (frame[0], x);
      frame[1] = iter == layers ? y  : MIN (frame[1], y);
      frame[2] = iter == layers ? x2 : MAX (frame[2], x2);
      frame[3] = iter == layers ? y2 : MAX (frame[3], y2);
    }
}

/*  If cropping now would not change anything  */
static gboolean
gimp_crop_tool_shows_all (GimpCropTool *crop_tool)
{
  GimpTurnFrame full;
  gdouble       x1, y1, x2, y2;

  if (! crop_tool->widget)
    return TRUE;

  if (crop_tool->angle != 0.0)
    return FALSE;

  gimp_crop_tool_get_full (crop_tool, full);
  gimp_tool_rectangle_get_public_rect (GIMP_TOOL_RECTANGLE (crop_tool->widget),
                                       &x1, &y1, &x2, &y2);

  return (x1 == full[0] && y1 == full[1] && x2 == full[2] && y2 == full[3]);
}

/*  The biggest frame that obeys the "Fixed" options  */
static void
gimp_crop_tool_get_default_frame (GimpCropTool  *crop_tool,
                                  GimpTurnFrame  frame)
{
  GObject               *options = G_OBJECT (GIMP_CROP_TOOL_GET_OPTIONS (crop_tool));
  gboolean               active;
  GimpRectangleFixedRule rule;
  gdouble                numerator, denominator;
  gdouble                fixed_width, fixed_height;
  gdouble                size_width, size_height;
  gdouble                width, height;
  gdouble                center_x, center_y;

  gimp_crop_tool_get_full (crop_tool, frame);

  g_object_get (options,
                "fixed-rule-active",         &active,
                "fixed-rule",                &rule,
                "aspect-numerator",          &numerator,
                "aspect-denominator",        &denominator,
                "desired-fixed-width",       &fixed_width,
                "desired-fixed-height",      &fixed_height,
                "desired-fixed-size-width",  &size_width,
                "desired-fixed-size-height", &size_height,
                NULL);

  if (! active)
    return;

  width    = frame[2] - frame[0];
  height   = frame[3] - frame[1];
  center_x = (frame[0] + frame[2]) / 2.0;
  center_y = (frame[1] + frame[3]) / 2.0;

  switch (rule)
    {
    case GIMP_RECTANGLE_FIXED_ASPECT:
      if (numerator > 0.0 && denominator > 0.0)
        {
          gdouble aspect = numerator / denominator;

          if (width / height > aspect)
            width = height * aspect;
          else
            height = width / aspect;
        }
      break;

    case GIMP_RECTANGLE_FIXED_WIDTH:
      width = MIN (width, fixed_width);
      break;

    case GIMP_RECTANGLE_FIXED_HEIGHT:
      height = MIN (height, fixed_height);
      break;

    case GIMP_RECTANGLE_FIXED_SIZE:
      width  = MIN (width,  size_width);
      height = MIN (height, size_height);
      break;
    }

  width  = MAX (rint (width),  1.0);
  height = MAX (rint (height), 1.0);

  frame[0] = rint (center_x - width  / 2.0);
  frame[1] = rint (center_y - height / 2.0);
  frame[2] = frame[0] + width;
  frame[3] = frame[1] + height;
}

/*  Shows the frame the user wants, as far as there is picture below it  */
static void
gimp_crop_tool_fit (GimpCropTool *crop_tool)
{
  GimpTool          *tool      = GIMP_TOOL (crop_tool);
  GimpCropOptions   *options   = GIMP_CROP_TOOL_GET_OPTIONS (tool);
  GimpToolRectangle *rectangle = GIMP_TOOL_RECTANGLE (crop_tool->widget);
  GimpImage         *image     = gimp_display_get_image (tool->display);
  GimpTurnFrame      frame;
  gint               i;

  if (! crop_tool->edited)
    gimp_crop_tool_get_default_frame (crop_tool, crop_tool->wanted);

  memcpy (frame, crop_tool->wanted, sizeof (frame));

  if (crop_tool->angle != 0.0 && ! options->allow_growing)
    {
      gint          width  = gimp_image_get_width  (image);
      gint          height = gimp_image_get_height (image);
      GimpTurnFrame point;
      gdouble       part;

      /*  Shrink around the center of the frame, that keeps its shape. If not
       *  even the center is on the picture, go to the middle of it.
       */
      point[0] = point[2] = (frame[0] + frame[2]) / 2.0;
      point[1] = point[3] = (frame[1] + frame[3]) / 2.0;

      if (! gimp_turn_frame_fits (width, height, crop_tool->angle, point,
                                  GIMP_TURN_MARGIN))
        {
          point[0] = point[2] = width  / 2.0;
          point[1] = point[3] = height / 2.0;
        }

      part = gimp_turn_get_limit (width, height, crop_tool->angle,
                                  point, frame);

      for (i = 0; i < 4; i++)
        frame[i] = point[i] + part * (frame[i] - point[i]);
    }

  crop_tool->updating++;

  gimp_tool_rectangle_set_turn  (rectangle, crop_tool->angle);
  gimp_tool_rectangle_set_frame (rectangle,
                                 frame[0], frame[1], frame[2], frame[3]);

  gimp_tool_rectangle_get_public_rect (rectangle,
                                       &crop_tool->shown[0],
                                       &crop_tool->shown[1],
                                       &crop_tool->shown[2],
                                       &crop_tool->shown[3]);

  crop_tool->updating--;
}

static void
gimp_crop_tool_set_angle (GimpCropTool *crop_tool,
                          gdouble       angle)
{
  GimpTool     *tool      = GIMP_TOOL (crop_tool);
  GimpDrawTool *draw_tool = GIMP_DRAW_TOOL (tool);

  /*  what the options show is what happens  */
  angle = CLAMP (rint (angle * 10.0) / 10.0, -45.0, 45.0);

  gimp_draw_tool_pause (draw_tool);

  crop_tool->angle = angle;

  if (GIMP_CROP_TOOL_GET_OPTIONS (tool)->angle != angle)
    g_object_set (gimp_tool_get_options (tool), "angle", angle, NULL);

  /*  the turned picture is drawn by us  */
  gimp_display_shell_set_show_image (gimp_display_get_shell (tool->display),
                                     angle == 0.0);

  gimp_crop_tool_fit (crop_tool);

  gimp_draw_tool_resume (draw_tool);
}

/*  Back to the frame around everything, and forget all steps  */
static void
gimp_crop_tool_reset (GimpCropTool *crop_tool)
{
  crop_tool->edited = FALSE;
  gimp_crop_tool_set_angle (crop_tool, 0.0);

  g_array_set_size (crop_tool->states, 0);
  crop_tool->state = 0;
  gimp_crop_tool_push_state (crop_tool, FALSE);

  gimp_crop_tool_update_gui (crop_tool);
}

static void
gimp_crop_tool_push_state (GimpCropTool *crop_tool,
                           gboolean      typed)
{
  GimpTool  *tool = GIMP_TOOL (crop_tool);
  CropState  state;

  memcpy (state.wanted, crop_tool->wanted, sizeof (state.wanted));
  state.edited = crop_tool->edited;
  state.angle  = crop_tool->angle;
  state.typed  = typed;

  if (crop_tool->states->len > 0)
    {
      CropState *current = &g_array_index (crop_tool->states, CropState,
                                           crop_tool->state);

      if (current->angle == state.angle &&
          ! memcmp (current->wanted, state.wanted, sizeof (state.wanted)))
        {
          return;
        }

      g_array_set_size (crop_tool->states, crop_tool->state + 1);

      if (typed && current->typed)
        g_array_set_size (crop_tool->states, crop_tool->state);
    }

  g_array_append_val (crop_tool->states, state);
  crop_tool->state = crop_tool->states->len - 1;

  gimp_crop_tool_update_gui (crop_tool);

  /*  update the undo actions / menu items  */
  if (crop_tool->state > 0)
    gimp_image_flush (gimp_display_get_image (tool->display));
}

/*  The buttons are only there if there is something to decide  */
static void
gimp_crop_tool_update_gui (GimpCropTool *crop_tool)
{
  GimpTool         *tool  = GIMP_TOOL (crop_tool);
  GimpDisplayShell *shell = gimp_display_get_shell (tool->display);
  gdouble           x1, y1, x2, y2;
  gchar            *text;

  if (gimp_crop_tool_shows_all (crop_tool))
    {
      if (crop_tool->gui)
        gimp_tool_gui_hide (crop_tool->gui);

      return;
    }

  if (! crop_tool->gui)
    {
      crop_tool->gui = gimp_tool_gui_new (tool->tool_info,
                                          NULL, NULL, NULL, NULL,
                                          gimp_widget_get_monitor (GTK_WIDGET (shell)),
                                          TRUE,

                                          _("_Reset"),  RESPONSE_RESET,
                                          _("_Cancel"), RESPONSE_DISCARD,
                                          _("_Done"),   GTK_RESPONSE_OK,

                                          NULL);

      gimp_tool_gui_set_auto_overlay (crop_tool->gui, TRUE);
      gimp_tool_gui_set_default_response (crop_tool->gui, GTK_RESPONSE_OK);

      g_signal_connect (crop_tool->gui, "response",
                        G_CALLBACK (gimp_crop_tool_gui_response),
                        crop_tool);

      crop_tool->size_label = gtk_label_new (NULL);
      gtk_box_pack_start (GTK_BOX (gimp_tool_gui_get_vbox (crop_tool->gui)),
                          crop_tool->size_label, FALSE, FALSE, 0);
      gtk_widget_set_visible (crop_tool->size_label, TRUE);
    }

  gimp_tool_rectangle_get_public_rect (GIMP_TOOL_RECTANGLE (crop_tool->widget),
                                       &x1, &y1, &x2, &y2);

  /*  TRANSLATORS: width × height, in pixels  */
  text = g_strdup_printf (_("%d × %d px"), (gint) (x2 - x1), (gint) (y2 - y1));
  gtk_label_set_text (GTK_LABEL (crop_tool->size_label), text);
  g_free (text);

  gimp_tool_gui_set_shell (crop_tool->gui, shell);
  gimp_tool_gui_show (crop_tool->gui);
}

static void
gimp_crop_tool_gui_response (GimpToolGui  *gui,
                             gint          response_id,
                             GimpCropTool *crop_tool)
{
  if (! crop_tool->widget)
    return;

  switch (response_id)
    {
    case GTK_RESPONSE_OK:
      gimp_crop_tool_rectangle_response (crop_tool->widget,
                                         GIMP_TOOL_WIDGET_RESPONSE_CONFIRM,
                                         crop_tool);
      break;

    case RESPONSE_RESET:
      crop_tool->edited = FALSE;
      gimp_crop_tool_set_angle (crop_tool, 0.0);
      gimp_crop_tool_push_state (crop_tool, FALSE);
      break;

    default:
      gimp_crop_tool_rectangle_response (crop_tool->widget,
                                         GIMP_TOOL_WIDGET_RESPONSE_CANCEL,
                                         crop_tool);
      break;
    }
}

static void
gimp_crop_tool_start (GimpCropTool *crop_tool,
                      GimpDisplay  *display)
{
  static const gchar *properties[] =
  {
    "highlight",
    "highlight-opacity",
    "guide",
    "x",
    "y",
    "width",
    "height",
    "fixed-rule-active",
    "fixed-rule",
    "desired-fixed-width",
    "desired-fixed-height",
    "desired-fixed-size-width",
    "desired-fixed-size-height",
    "aspect-numerator",
    "aspect-denominator",
    "fixed-center"
  };

  GimpTool         *tool    = GIMP_TOOL (crop_tool);
  GimpDisplayShell *shell   = gimp_display_get_shell (display);
  GimpCropOptions  *options = GIMP_CROP_TOOL_GET_OPTIONS (crop_tool);
  GimpToolWidget   *widget;
  gint              i;

  tool->display = display;

  crop_tool->updating++;

  crop_tool->widget = widget = gimp_tool_rectangle_new (shell);

  g_object_set (widget,
                "status-title", _("Crop to: "),
                NULL);

  gimp_draw_tool_set_widget (GIMP_DRAW_TOOL (tool), widget);

  for (i = 0; i < G_N_ELEMENTS (properties); i++)
    {
      GBinding *binding =
        g_object_bind_property (G_OBJECT (options), properties[i],
                                G_OBJECT (widget),  properties[i],
                                G_BINDING_SYNC_CREATE |
                                G_BINDING_BIDIRECTIONAL);

      crop_tool->bindings = g_list_prepend (crop_tool->bindings, binding);
    }

  gimp_rectangle_options_connect (GIMP_RECTANGLE_OPTIONS (options),
                                  gimp_display_get_image (shell->display),
                                  G_CALLBACK (gimp_crop_tool_auto_shrink),
                                  crop_tool);

  gimp_tool_rectangle_set_constraint (GIMP_TOOL_RECTANGLE (widget),
                                      gimp_crop_tool_get_constraint (crop_tool));

  g_signal_connect (widget, "changed",
                    G_CALLBACK (gimp_crop_tool_rectangle_changed),
                    crop_tool);
  g_signal_connect (widget, "response",
                    G_CALLBACK (gimp_crop_tool_rectangle_response),
                    crop_tool);
  g_signal_connect (widget, "change-complete",
                    G_CALLBACK (gimp_crop_tool_rectangle_change_complete),
                    crop_tool);

  gimp_draw_tool_start (GIMP_DRAW_TOOL (tool), display);

  crop_tool->updating--;

  gimp_crop_tool_reset (crop_tool);
}

static void
gimp_crop_tool_commit (GimpCropTool *crop_tool)
{
  GimpTool *tool = GIMP_TOOL (crop_tool);

  if (tool->display)
    {
      GimpCropOptions *options = GIMP_CROP_TOOL_GET_OPTIONS (tool);
      GimpImage       *image   = gimp_display_get_image (tool->display);
      gdouble          x, y;
      gdouble          x2, y2;
      gint             w, h;

      gimp_tool_rectangle_get_public_rect (GIMP_TOOL_RECTANGLE (crop_tool->widget),
                                           &x, &y, &x2, &y2);
      w = x2 - x;
      h = y2 - y;

      gimp_tool_pop_status (tool, tool->display);

      /*  Nothing to do. Also if the user only looked at a frame we made, and
       *  chose another tool then.
       */
      if (! crop_tool->edited && crop_tool->angle == 0.0)
        return;

      crop_tool->updating++;

      /* if rectangle exists, crop it */
      if (w > 0 && h > 0)
        {
          if (options->layer_only)
            {
              GList    *layers = gimp_image_get_selected_layers (image);
              GList    *iter;
              gint      off_x, off_y;
              gchar    *undo_text;
              gboolean  has_non_raster_layers = FALSE;

              if (! layers)
                {
                  gimp_tool_message_literal (tool, tool->display,
                                             _("There are no selected layers to crop."));
                  crop_tool->updating--;
                  return;
                }

              for (iter = layers; iter; iter = iter->next)
                if (! gimp_item_is_content_locked (GIMP_ITEM (iter->data), NULL))
                  break;

              if (iter == NULL)
                {
                  gimp_tool_message_literal (tool, tool->display,
                                             _("All selected layers' pixels are locked."));
                  gimp_tools_blink_lock_box (tool->display->gimp, GIMP_ITEM (layers->data));
                  crop_tool->updating--;
                  return;
                }

              undo_text = ngettext ("Resize Layer", "Resize %d layers",
                                    g_list_length (layers));
              undo_text = g_strdup_printf (undo_text, g_list_length (layers));
              gimp_image_undo_group_start (image,
                                           GIMP_UNDO_GROUP_IMAGE_CROP,
                                           undo_text);
              g_free (undo_text);
              for (iter = layers; iter; iter = iter->next)
                {
                  /* Don't crop non-raster layers */
                  if (GIMP_IS_RASTERIZABLE (iter->data) &&
                      ! gimp_rasterizable_is_rasterized (GIMP_RASTERIZABLE (iter->data)))
                    {
                      has_non_raster_layers = TRUE;
                      continue;
                    }

                  gimp_item_get_offset (GIMP_ITEM (iter->data), &off_x, &off_y);

                  off_x -= x;
                  off_y -= y;

                  /* If we have the crop tool set to allow growing and to fill
                   * with transparency, and the crop rectangle is larger than
                   * the layer, then we add transparency if there is none */
                  if (options->allow_growing                                 &&
                      (gimp_item_get_width (GIMP_ITEM (iter->data)) < w      ||
                       gimp_item_get_width (GIMP_ITEM (iter->data)) < h)     &&
                      options->fill_type == GIMP_FILL_TRANSPARENT            &&
                      ! gimp_drawable_has_alpha (GIMP_DRAWABLE (iter->data)))
                    {
                      gimp_layer_add_alpha (GIMP_LAYER (iter->data));
                    }

                  gimp_item_resize (GIMP_ITEM (iter->data),
                                    GIMP_CONTEXT (options), options->fill_type,
                                    w, h, off_x, off_y);
                }
              gimp_image_undo_group_end (image);

              if (has_non_raster_layers)
                {
                  gchar *menu_path = _("Layer > Rasterize");
                  gchar *message   = NULL;

                  /* TODO: Translate after string freeze */
                  message = g_strdup_printf ("Non-raster layers must be rasterized (%s).",
                                             menu_path);

                  gimp_tool_message_literal (tool, tool->display, message);
                  g_free (message);
                }
            }
          else if (crop_tool->angle != 0.0)
            {
              /*  the preview shows the image as it was  */
              gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

              gimp_image_crop_turned (image, GIMP_CONTEXT (options),
                                      crop_tool->angle, x, y, w, h,
                                      image->gimp->config->interpolation_type,
                                      options->delete_pixels,
                                      GIMP_PROGRESS (tool));
            }
          else
            {
              gimp_steps_record_crop (image, x, y, w, h);

              gimp_image_crop (image,
                               GIMP_CONTEXT (options), GIMP_FILL_TRANSPARENT,
                               x, y, w, h, options->delete_pixels);
            }

          gimp_image_flush (image);
        }

      crop_tool->updating--;
    }
}

static void
gimp_crop_tool_halt (GimpCropTool *crop_tool)
{
  GimpTool         *tool    = GIMP_TOOL (crop_tool);
  GimpCropOptions  *options = GIMP_CROP_TOOL_GET_OPTIONS (crop_tool);

  if (tool->display)
    {
      GimpDisplayShell *shell = gimp_display_get_shell (tool->display);

      gimp_display_shell_set_highlight (shell, NULL, 0.0);
      gimp_display_shell_set_show_image (shell, TRUE);

      if (crop_tool->gui)
        gimp_tool_gui_hide (crop_tool->gui);

      gimp_rectangle_options_disconnect (GIMP_RECTANGLE_OPTIONS (options),
                                         G_CALLBACK (gimp_crop_tool_auto_shrink),
                                         crop_tool);
    }

  if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
    gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

  /*  disconnect bindings manually so they are really gone *now*, we
   *  might be in the middle of a signal emission that keeps the
   *  widget and its bindings alive.
   */
  g_list_free_full (crop_tool->bindings, (GDestroyNotify) g_object_unref);
  crop_tool->bindings = NULL;

  gimp_draw_tool_set_widget (GIMP_DRAW_TOOL (tool), NULL);
  g_clear_object (&crop_tool->widget);

  crop_tool->drag   = GIMP_CROP_DRAG_NONE;
  crop_tool->edited = FALSE;
  crop_tool->angle  = 0.0;
  crop_tool->state  = 0;
  if (crop_tool->states)
    g_array_set_size (crop_tool->states, 0);

  g_object_set (options,
                "angle",      0.0,
                "straighten", FALSE,
                NULL);

  tool->display   = NULL;
  g_list_free (tool->drawables);
  tool->drawables = NULL;

  gimp_crop_tool_update_option_defaults (crop_tool, TRUE);
}

/**
 * gimp_crop_tool_update_option_defaults:
 * @crop_tool:
 * @ignore_pending: %TRUE to ignore any pending crop rectangle.
 *
 * Sets the default Fixed: Aspect ratio and Fixed: Size option
 * properties.
 */
static void
gimp_crop_tool_update_option_defaults (GimpCropTool *crop_tool,
                                       gboolean      ignore_pending)
{
  GimpTool             *tool      = GIMP_TOOL (crop_tool);
  GimpToolRectangle    *rectangle = GIMP_TOOL_RECTANGLE (crop_tool->widget);
  GimpRectangleOptions *options;

  options = GIMP_RECTANGLE_OPTIONS (GIMP_TOOL_GET_OPTIONS (tool));

  if (rectangle && ! ignore_pending)
    {
      /* There is a pending rectangle and we should not ignore it, so
       * set default Fixed: Aspect ratio to the same as the current
       * pending rectangle width/height.
       */

      gimp_tool_rectangle_pending_size_set (rectangle,
                                            G_OBJECT (options),
                                            "default-aspect-numerator",
                                            "default-aspect-denominator");

      g_object_set (G_OBJECT (options),
                    "use-string-current", TRUE,
                    NULL);
    }
  else
    {
      /* There is no pending rectangle, set default Fixed: Aspect
       * ratio to that of the current image/layer.
       */

      if (! rectangle)
        {
          /* ugly hack: if we don't have a widget, construct a temporary one
           * so that we can use it to call
           * gimp_tool_rectangle_constraint_size_set().
           */

          GimpContext *context = gimp_get_user_context (tool->tool_info->gimp);
          GimpDisplay *display = gimp_context_get_display (context);

          if (display)
            {
              GimpDisplayShell *shell = gimp_display_get_shell (display);

              rectangle = GIMP_TOOL_RECTANGLE (gimp_tool_rectangle_new (shell));

              gimp_tool_rectangle_set_constraint (
                rectangle, gimp_crop_tool_get_constraint (crop_tool));
            }
        }

      if (rectangle)
        {
          gimp_tool_rectangle_constraint_size_set (rectangle,
                                                   G_OBJECT (options),
                                                   "default-aspect-numerator",
                                                   "default-aspect-denominator");

          if (! crop_tool->widget)
            g_object_unref (rectangle);
        }

      g_object_set (G_OBJECT (options),
                    "use-string-current", FALSE,
                    NULL);
    }
}

static GimpRectangleConstraint
gimp_crop_tool_get_constraint (GimpCropTool *crop_tool)
{
  GimpCropOptions *crop_options = GIMP_CROP_TOOL_GET_OPTIONS (crop_tool);

  if (crop_options->allow_growing)
    {
      return GIMP_RECTANGLE_CONSTRAIN_NONE;
    }
  else
    {
      return crop_options->layer_only ? GIMP_RECTANGLE_CONSTRAIN_DRAWABLE :
                                        GIMP_RECTANGLE_CONSTRAIN_IMAGE;
    }
}

static void
gimp_crop_tool_image_changed (GimpCropTool *crop_tool,
                              GimpImage    *image,
                              GimpContext  *context)
{
  if (crop_tool->current_image)
    {
      g_signal_handlers_disconnect_by_func (crop_tool->current_image,
                                            gimp_crop_tool_image_size_changed,
                                            crop_tool);
      g_signal_handlers_disconnect_by_func (crop_tool->current_image,
                                            gimp_crop_tool_image_selected_layers_changed,
                                            crop_tool);
    }

  g_set_weak_pointer (&crop_tool->current_image, image);

  if (crop_tool->current_image)
    {
      g_signal_connect_object (crop_tool->current_image, "size-changed",
                               G_CALLBACK (gimp_crop_tool_image_size_changed),
                               crop_tool,
                               G_CONNECT_SWAPPED);
      g_signal_connect_object (crop_tool->current_image, "selected-layers-changed",
                               G_CALLBACK (gimp_crop_tool_image_selected_layers_changed),
                               crop_tool,
                               G_CONNECT_SWAPPED);
    }

  /* Make sure we are connected to "size-changed" for the initial
   * layer.
   */
  gimp_crop_tool_image_selected_layers_changed (crop_tool);

  gimp_crop_tool_update_option_defaults (GIMP_CROP_TOOL (crop_tool), FALSE);

  if (image)
    {
      GimpTool *tool = GIMP_TOOL (crop_tool);

      /*  a frame nobody touched follows the user to the other image  */
      if (tool->display                                  &&
          gimp_display_get_image (tool->display) != image &&
          ! crop_tool->edited && crop_tool->angle == 0.0)
        {
          gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, tool->display);
        }

      gimp_crop_tool_queue_start (crop_tool);
    }
}

static void
gimp_crop_tool_image_size_changed (GimpCropTool *crop_tool)
{
  /*  the old frame makes no sense any longer  */
  if (crop_tool->widget && ! crop_tool->updating &&
      gimp_display_get_image (GIMP_TOOL (crop_tool)->display) == crop_tool->current_image)
    {
      gimp_crop_tool_reset (crop_tool);
    }

  gimp_crop_tool_update_option_defaults (crop_tool, FALSE);
}

static void
gimp_crop_tool_image_selected_layers_changed (GimpCropTool *crop_tool)
{
  GList *iter;

  if (crop_tool->current_layers)
    {
      for (iter = crop_tool->current_layers; iter; iter = iter->next)
        {
          if (iter->data)
            {
              g_signal_handlers_disconnect_by_func (iter->data,
                                                    gimp_crop_tool_layer_size_changed,
                                                    crop_tool);

              g_clear_weak_pointer (&iter->data);
            }
        }
      g_list_free (crop_tool->current_layers);
      crop_tool->current_layers = NULL;
    }

  if (crop_tool->current_image)
    {
      crop_tool->current_layers = gimp_image_get_selected_layers (crop_tool->current_image);
      crop_tool->current_layers = g_list_copy (crop_tool->current_layers);
    }
  else
    {
      crop_tool->current_layers = NULL;
    }

  if (crop_tool->current_layers)
    {
      for (iter = crop_tool->current_layers; iter; iter = iter->next)
        {
          /* NOT g_set_weak_pointer() because the pointer is already set */
          g_object_add_weak_pointer (G_OBJECT (iter->data),
                                     (gpointer) &iter->data);

          g_signal_connect_object (iter->data, "size-changed",
                                   G_CALLBACK (gimp_crop_tool_layer_size_changed),
                                   crop_tool,
                                   G_CONNECT_SWAPPED);
        }
    }

  if (crop_tool->current_image && crop_tool->widget &&
      ! crop_tool->updating && ! crop_tool->edited)
    gimp_crop_tool_fit (crop_tool);

  gimp_crop_tool_update_option_defaults (crop_tool, FALSE);
}

static void
gimp_crop_tool_layer_size_changed (GimpCropTool *crop_tool)
{
  if (crop_tool->widget && ! crop_tool->updating && ! crop_tool->edited)
    gimp_crop_tool_fit (crop_tool);

  gimp_crop_tool_update_option_defaults (crop_tool, FALSE);
}

static void
gimp_crop_tool_auto_shrink (GimpCropTool *crop_tool)
{
  GimpTool *tool = GIMP_TOOL (crop_tool);
  gboolean  shrink_merged;

  if (crop_tool->angle != 0.0)
    {
      gimp_tool_message_literal (tool, tool->display,
                                 _("Auto Shrink only works before "
                                   "the image is turned."));
      return;
    }

  g_object_get (gimp_tool_get_options (GIMP_TOOL (crop_tool)),
                "shrink-merged", &shrink_merged,
                NULL);

  gimp_tool_rectangle_auto_shrink (GIMP_TOOL_RECTANGLE (crop_tool->widget),
                                   shrink_merged);
}
