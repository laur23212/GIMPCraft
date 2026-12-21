/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimplineselecttools.c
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

#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpimage.h"
#include "core/gimplayer-floating-selection.h"

#include "widgets/gimphelp-ids.h"

#include "display/gimpdisplay.h"

#include "gimplineselecttools.h"
#include "gimpselectionoptions.h"
#include "gimpselectiontool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


/*  Marquees that are one pixel high or wide and as long as the image  */

#define GIMP_TYPE_ROW_SELECT_TOOL    (gimp_row_select_tool_get_type ())
#define GIMP_TYPE_COLUMN_SELECT_TOOL (gimp_column_select_tool_get_type ())
#define GIMP_ROW_SELECT_TOOL(obj)    (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_ROW_SELECT_TOOL, GimpRowSelectTool))
#define IS_COLUMN(tool)              (G_TYPE_CHECK_INSTANCE_TYPE ((tool), GIMP_TYPE_COLUMN_SELECT_TOOL))

typedef struct
{
  GimpSelectionTool  parent_instance;

  gdouble            x;
  gdouble            y;
} GimpRowSelectTool;

typedef GimpSelectionToolClass GimpRowSelectToolClass;
typedef GimpRowSelectTool      GimpColumnSelectTool;
typedef GimpSelectionToolClass GimpColumnSelectToolClass;


static void   gimp_row_select_tool_button_press   (GimpTool              *tool,
                                                   const GimpCoords      *coords,
                                                   guint32                time,
                                                   GdkModifierType        state,
                                                   GimpButtonPressType    press_type,
                                                   GimpDisplay           *display);
static void   gimp_row_select_tool_button_release (GimpTool              *tool,
                                                   const GimpCoords      *coords,
                                                   guint32                time,
                                                   GdkModifierType        state,
                                                   GimpButtonReleaseType  release_type,
                                                   GimpDisplay           *display);
static void   gimp_row_select_tool_motion         (GimpTool              *tool,
                                                   const GimpCoords      *coords,
                                                   guint32                time,
                                                   GdkModifierType        state,
                                                   GimpDisplay           *display);
static void   gimp_row_select_tool_draw           (GimpDrawTool          *draw_tool);


G_DEFINE_TYPE (GimpRowSelectTool, gimp_row_select_tool,
               GIMP_TYPE_SELECTION_TOOL)
G_DEFINE_TYPE (GimpColumnSelectTool, gimp_column_select_tool,
               GIMP_TYPE_ROW_SELECT_TOOL)


void
gimp_row_select_tool_register (GimpToolRegisterCallback  callback,
                               gpointer                  data)
{
  (* callback) (GIMP_TYPE_ROW_SELECT_TOOL,
                GIMP_TYPE_SELECTION_OPTIONS,
                gimp_selection_options_gui,
                0,
                "gimp-row-select-tool",
                _("Single Row Marquee"),
                _("Single Row Marquee Tool: Select a row that is one pixel high"),
                N_("Single Ro_w Marquee"), NULL,
                NULL, GIMP_HELP_TOOL_ROW_SELECT,
                "gimp-tool-row-select",
                data);
}

void
gimp_column_select_tool_register (GimpToolRegisterCallback  callback,
                                  gpointer                  data)
{
  (* callback) (GIMP_TYPE_COLUMN_SELECT_TOOL,
                GIMP_TYPE_SELECTION_OPTIONS,
                gimp_selection_options_gui,
                0,
                "gimp-column-select-tool",
                _("Single Column Marquee"),
                _("Single Column Marquee Tool: Select a column that is one "
                  "pixel wide"),
                N_("Single Col_umn Marquee"), NULL,
                NULL, GIMP_HELP_TOOL_COLUMN_SELECT,
                "gimp-tool-column-select",
                data);
}

static void
gimp_row_select_tool_class_init (GimpRowSelectToolClass *klass)
{
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  tool_class->button_press   = gimp_row_select_tool_button_press;
  tool_class->button_release = gimp_row_select_tool_button_release;
  tool_class->motion         = gimp_row_select_tool_motion;

  draw_tool_class->draw      = gimp_row_select_tool_draw;
}

static void
gimp_row_select_tool_init (GimpRowSelectTool *row_select)
{
  GimpTool *tool = GIMP_TOOL (row_select);

  gimp_tool_control_set_scroll_lock (tool->control, TRUE);
  gimp_tool_control_set_precision   (tool->control,
                                     GIMP_CURSOR_PRECISION_PIXEL_CENTER);
  gimp_tool_control_set_tool_cursor (tool->control,
                                     GIMP_TOOL_CURSOR_RECT_SELECT);
}

static void
gimp_column_select_tool_class_init (GimpColumnSelectToolClass *klass)
{
}

static void
gimp_column_select_tool_init (GimpColumnSelectTool *column_select)
{
}

static void
gimp_row_select_tool_button_press (GimpTool            *tool,
                                   const GimpCoords    *coords,
                                   guint32              time,
                                   GdkModifierType      state,
                                   GimpButtonPressType  press_type,
                                   GimpDisplay         *display)
{
  GimpRowSelectTool *row_select = GIMP_ROW_SELECT_TOOL (tool);

  if (gimp_selection_tool_start_edit (GIMP_SELECTION_TOOL (tool),
                                      display, coords))
    return;

  row_select->x = coords->x;
  row_select->y = coords->y;

  gimp_tool_control_activate (tool->control);
  tool->display = display;

  gimp_draw_tool_start (GIMP_DRAW_TOOL (tool), display);
}

static void
gimp_row_select_tool_motion (GimpTool         *tool,
                             const GimpCoords *coords,
                             guint32           time,
                             GdkModifierType   state,
                             GimpDisplay      *display)
{
  GimpRowSelectTool *row_select = GIMP_ROW_SELECT_TOOL (tool);

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  row_select->x = coords->x;
  row_select->y = coords->y;

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_row_select_tool_button_release (GimpTool              *tool,
                                     const GimpCoords      *coords,
                                     guint32                time,
                                     GdkModifierType        state,
                                     GimpButtonReleaseType  release_type,
                                     GimpDisplay           *display)
{
  GimpRowSelectTool    *row_select = GIMP_ROW_SELECT_TOOL (tool);
  GimpSelectionOptions *options    = GIMP_SELECTION_TOOL_GET_OPTIONS (tool);
  GimpImage            *image      = gimp_display_get_image (display);

  gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));
  gimp_tool_control_halt (tool->control);

  if (release_type == GIMP_BUTTON_RELEASE_CANCEL)
    return;

  if (GIMP_SELECTION_TOOL (tool)->function == SELECTION_ANCHOR)
    {
      if (gimp_image_get_floating_selection (image))
        floating_sel_anchor (gimp_image_get_floating_selection (image));
      else
        gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);
    }
  else
    {
      gboolean column = IS_COLUMN (tool);
      gint     width  = gimp_image_get_width  (image);
      gint     height = gimp_image_get_height (image);
      gint     x      = CLAMP (floor (row_select->x), 0, width  - 1);
      gint     y      = CLAMP (floor (row_select->y), 0, height - 1);

      gimp_channel_select_rectangle (gimp_image_get_mask (image),
                                     column ? x : 0,
                                     column ? 0 : y,
                                     column ? 1 : width,
                                     column ? height : 1,
                                     options->operation,
                                     options->feather,
                                     options->feather_radius,
                                     options->feather_radius,
                                     TRUE);
    }

  gimp_image_flush (image);
}

static void
gimp_row_select_tool_draw (GimpDrawTool *draw_tool)
{
  GimpRowSelectTool *row_select = GIMP_ROW_SELECT_TOOL (draw_tool);
  GimpImage         *image;
  gdouble            width;
  gdouble            height;

  if (GIMP_SELECTION_TOOL (draw_tool)->function == SELECTION_ANCHOR)
    return;

  image  = gimp_display_get_image (draw_tool->display);
  width  = gimp_image_get_width  (image);
  height = gimp_image_get_height (image);

  if (IS_COLUMN (draw_tool))
    gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                  CLAMP (floor (row_select->x), 0, width - 1),
                                  0, 1, height);
  else
    gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                  0,
                                  CLAMP (floor (row_select->y), 0, height - 1),
                                  width, 1);
}
