/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimphandtool.c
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

#include "core/gimptooloptions.h"

#include "widgets/gimphelp-ids.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimpdisplayshell-scroll.h"
#include "display/gimpdisplayshell-transform.h"

#include "gimphandtool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


struct _GimpHandTool
{
  GimpTool  parent_instance;

  /*  last pointer position, in display coordinates  */
  gdouble   last_x;
  gdouble   last_y;
};


static void   gimp_hand_tool_button_press   (GimpTool              *tool,
                                             const GimpCoords      *coords,
                                             guint32                time,
                                             GdkModifierType        state,
                                             GimpButtonPressType    press_type,
                                             GimpDisplay           *display);
static void   gimp_hand_tool_button_release (GimpTool              *tool,
                                             const GimpCoords      *coords,
                                             guint32                time,
                                             GdkModifierType        state,
                                             GimpButtonReleaseType  release_type,
                                             GimpDisplay           *display);
static void   gimp_hand_tool_motion         (GimpTool              *tool,
                                             const GimpCoords      *coords,
                                             guint32                time,
                                             GdkModifierType        state,
                                             GimpDisplay           *display);


G_DEFINE_FINAL_TYPE (GimpHandTool, gimp_hand_tool, GIMP_TYPE_TOOL)


void
gimp_hand_tool_register (GimpToolRegisterCallback  callback,
                         gpointer                  data)
{
  (* callback) (GIMP_TYPE_HAND_TOOL,
                GIMP_TYPE_TOOL_OPTIONS,
                NULL,
                0,
                "gimp-hand-tool",
                C_("tool", "Hand"),
                _("Hand Tool: Drag to move the image inside its window"),
                N_("_Hand"), "H",
                NULL, GIMP_HELP_TOOL_HAND,
                GIMP_ICON_TOOL_HAND,
                data);
}

static void
gimp_hand_tool_class_init (GimpHandToolClass *klass)
{
  GimpToolClass *tool_class = GIMP_TOOL_CLASS (klass);

  tool_class->button_press   = gimp_hand_tool_button_press;
  tool_class->button_release = gimp_hand_tool_button_release;
  tool_class->motion         = gimp_hand_tool_motion;
  tool_class->is_destructive = FALSE;
}

static void
gimp_hand_tool_init (GimpHandTool *hand)
{
  GimpTool *tool = GIMP_TOOL (hand);

  gimp_tool_control_set_scroll_lock (tool->control, TRUE);
  gimp_tool_control_set_snap_to     (tool->control, FALSE);
  gimp_tool_control_set_cursor      (tool->control,
                                     (GimpCursorType) GDK_FLEUR);
}

static void
gimp_hand_tool_button_press (GimpTool            *tool,
                             const GimpCoords    *coords,
                             guint32              time,
                             GdkModifierType      state,
                             GimpButtonPressType  press_type,
                             GimpDisplay         *display)
{
  GimpHandTool *hand = GIMP_HAND_TOOL (tool);

  gimp_tool_control_activate (tool->control);
  tool->display = display;

  gimp_display_shell_transform_xy_f (gimp_display_get_shell (display),
                                     coords->x, coords->y,
                                     &hand->last_x, &hand->last_y);
}

static void
gimp_hand_tool_button_release (GimpTool              *tool,
                               const GimpCoords      *coords,
                               guint32                time,
                               GdkModifierType        state,
                               GimpButtonReleaseType  release_type,
                               GimpDisplay           *display)
{
  gimp_tool_control_halt (tool->control);
  tool->display = NULL;
}

static void
gimp_hand_tool_motion (GimpTool         *tool,
                       const GimpCoords *coords,
                       guint32           time,
                       GdkModifierType   state,
                       GimpDisplay      *display)
{
  GimpHandTool     *hand  = GIMP_HAND_TOOL (tool);
  GimpDisplayShell *shell = gimp_display_get_shell (display);
  gdouble           x, y;
  gint              dx, dy;

  /*  Scrolling changes how image coordinates map to the display, so
   *  the movement has to be measured in display coordinates.
   */
  gimp_display_shell_transform_xy_f (shell, coords->x, coords->y, &x, &y);

  dx = SIGNED_ROUND (hand->last_x - x);
  dy = SIGNED_ROUND (hand->last_y - y);

  if (dx || dy)
    {
      hand->last_x -= dx;
      hand->last_y -= dy;

      gimp_display_shell_scroll (shell, dx, dy);
    }
}
