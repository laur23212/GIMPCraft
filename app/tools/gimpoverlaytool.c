/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpoverlaytool.c
 * Copyright (C) 2026 GIMPCraft contributors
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

#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"

#include "gimpoverlaytool.h"
#include "gimptoolcontrol.h"


static void   gimp_overlay_tool_control     (GimpTool         *tool,
                                             GimpToolAction    action,
                                             GimpDisplay      *display);
static void   gimp_overlay_tool_oper_update (GimpTool         *tool,
                                             const GimpCoords *coords,
                                             GdkModifierType   state,
                                             gboolean          proximity,
                                             GimpDisplay      *display);


G_DEFINE_ABSTRACT_TYPE (GimpOverlayTool, gimp_overlay_tool,
                        GIMP_TYPE_DRAW_TOOL)

#define parent_class gimp_overlay_tool_parent_class


static void
gimp_overlay_tool_class_init (GimpOverlayToolClass *klass)
{
  GimpToolClass *tool_class = GIMP_TOOL_CLASS (klass);

  tool_class->control        = gimp_overlay_tool_control;
  tool_class->oper_update    = gimp_overlay_tool_oper_update;
  tool_class->is_destructive = FALSE;
}

static void
gimp_overlay_tool_init (GimpOverlayTool *overlay)
{
}

static void
gimp_overlay_tool_control (GimpTool       *tool,
                           GimpToolAction  action,
                           GimpDisplay    *display)
{
  if (action == GIMP_TOOL_ACTION_HALT)
    {
      if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
        gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

      tool->display = NULL;
    }

  GIMP_TOOL_CLASS (parent_class)->control (tool, action, display);
}

static void
gimp_overlay_tool_oper_update (GimpTool         *tool,
                               const GimpCoords *coords,
                               GdkModifierType   state,
                               gboolean          proximity,
                               GimpDisplay      *display)
{
  GimpDrawTool *draw_tool = GIMP_DRAW_TOOL (tool);
  const gchar  *status;

  gimp_draw_tool_pause (draw_tool);

  GIMP_OVERLAY_TOOL (tool)->hover = *coords;

  if (gimp_draw_tool_is_active (draw_tool) && draw_tool->display != display)
    gimp_draw_tool_stop (draw_tool);

  if (! gimp_draw_tool_is_active (draw_tool))
    gimp_draw_tool_start (draw_tool, display);

  gimp_tool_pop_status (tool, display);

  status = G_TYPE_INSTANCE_GET_CLASS (tool, GIMP_TYPE_OVERLAY_TOOL,
                                      GimpOverlayToolClass)->status;

  if (proximity && status)
    gimp_tool_push_status (tool, display, "%s", status);

  GIMP_TOOL_CLASS (parent_class)->oper_update (tool, coords, state, proximity,
                                               display);

  gimp_draw_tool_resume (draw_tool);
}

void
gimp_overlay_tool_begin (GimpOverlayTool  *overlay,
                         const GimpCoords *coords,
                         GimpDisplay      *display)
{
  GimpTool     *tool      = GIMP_TOOL (overlay);
  GimpDrawTool *draw_tool = GIMP_DRAW_TOOL (overlay);

  overlay->hover = *coords;

  if (tool->display && tool->display != display)
    gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, tool->display);

  tool->display = display;

  gimp_tool_control_activate (tool->control);

  if (gimp_draw_tool_is_active (draw_tool) && draw_tool->display != display)
    gimp_draw_tool_stop (draw_tool);

  if (! gimp_draw_tool_is_active (draw_tool))
    gimp_draw_tool_start (draw_tool, display);
}

void
gimp_overlay_tool_end (GimpOverlayTool *overlay)
{
  gimp_tool_control_halt (GIMP_TOOL (overlay)->control);
}

gdouble
gimp_overlay_tool_get_reach (GimpOverlayTool *overlay,
                             gdouble          pixels)
{
  GimpDisplay      *display = GIMP_DRAW_TOOL (overlay)->display;
  GimpDisplayShell *shell;

  if (! display)
    return pixels;

  shell = gimp_display_get_shell (display);

  return MAX (FUNSCALEX (shell, pixels), FUNSCALEY (shell, pixels));
}
