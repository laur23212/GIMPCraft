/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimptextmasktools.c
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
#include <gdk/gdkkeysyms.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "display/gimpdisplay.h"
#include "display/gimptoolrectangle.h"

#include "gimptextmasktools.h"
#include "gimptextoptions.h"
#include "gimptexttool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


/*  Three variants of the text tool. The vertical ones write new text from
 *  top to bottom. The mask ones select the shape of the letters instead of
 *  leaving a text layer; see gimp_text_tool_finish_mask().
 */

#define GIMP_TYPE_VERTICAL_TEXT_TOOL      (gimp_vertical_text_tool_get_type ())
#define GIMP_TYPE_TEXT_MASK_TOOL          (gimp_text_mask_tool_get_type ())
#define GIMP_TYPE_VERTICAL_TEXT_MASK_TOOL (gimp_vertical_text_mask_tool_get_type ())

typedef GimpTextTool      GimpVerticalTextTool;
typedef GimpTextToolClass GimpVerticalTextToolClass;
typedef GimpTextTool      GimpTextMaskTool;
typedef GimpTextToolClass GimpTextMaskToolClass;
typedef GimpTextTool      GimpVerticalTextMaskTool;
typedef GimpTextToolClass GimpVerticalTextMaskToolClass;


static void       gimp_text_mask_tool_button_press (GimpTool            *tool,
                                                    const GimpCoords    *coords,
                                                    guint32              time,
                                                    GdkModifierType      state,
                                                    GimpButtonPressType  press_type,
                                                    GimpDisplay         *display);
static gboolean   gimp_text_mask_tool_key_press    (GimpTool            *tool,
                                                    GdkEventKey         *kevent,
                                                    GimpDisplay         *display);


G_DEFINE_TYPE (GimpVerticalTextTool, gimp_vertical_text_tool,
               GIMP_TYPE_TEXT_TOOL)
G_DEFINE_TYPE (GimpTextMaskTool, gimp_text_mask_tool,
               GIMP_TYPE_TEXT_TOOL)
G_DEFINE_TYPE (GimpVerticalTextMaskTool, gimp_vertical_text_mask_tool,
               GIMP_TYPE_TEXT_MASK_TOOL)


/*  registration  */

#define TEXT_CONTEXT_PROPS (GIMP_CONTEXT_PROP_MASK_FOREGROUND | \
                            GIMP_CONTEXT_PROP_MASK_FONT       | \
                            GIMP_CONTEXT_PROP_MASK_PALETTE)

void
gimp_vertical_text_tool_register (GimpToolRegisterCallback  callback,
                                  gpointer                  data)
{
  (* callback) (GIMP_TYPE_VERTICAL_TEXT_TOOL,
                GIMP_TYPE_TEXT_OPTIONS,
                gimp_text_options_gui,
                TEXT_CONTEXT_PROPS,
                "gimp-vertical-text-tool",
                _("Vertical Type"),
                _("Vertical Type Tool: Write text from top to bottom"),
                N_("_Vertical Type"), NULL,
                NULL, GIMP_HELP_TOOL_VERTICAL_TEXT,
                "gimp-tool-vertical-text",
                data);
}

void
gimp_text_mask_tool_register (GimpToolRegisterCallback  callback,
                              gpointer                  data)
{
  (* callback) (GIMP_TYPE_TEXT_MASK_TOOL,
                GIMP_TYPE_TEXT_OPTIONS,
                gimp_text_options_gui,
                TEXT_CONTEXT_PROPS,
                "gimp-text-mask-tool",
                _("Horizontal Type Mask"),
                _("Horizontal Type Mask Tool: Make a selection in the shape "
                  "of text"),
                N_("_Horizontal Type Mask"), NULL,
                NULL, GIMP_HELP_TOOL_TEXT_MASK,
                "gimp-tool-text-mask",
                data);
}

void
gimp_vertical_text_mask_tool_register (GimpToolRegisterCallback  callback,
                                       gpointer                  data)
{
  (* callback) (GIMP_TYPE_VERTICAL_TEXT_MASK_TOOL,
                GIMP_TYPE_TEXT_OPTIONS,
                gimp_text_options_gui,
                TEXT_CONTEXT_PROPS,
                "gimp-vertical-text-mask-tool",
                _("Vertical Type Mask"),
                _("Vertical Type Mask Tool: Make a selection in the shape of "
                  "text that runs from top to bottom"),
                N_("V_ertical Type Mask"), NULL,
                NULL, GIMP_HELP_TOOL_VERTICAL_TEXT_MASK,
                "gimp-tool-vertical-text-mask",
                data);
}


/*  classes  */

static void
gimp_vertical_text_tool_class_init (GimpVerticalTextToolClass *klass)
{
}

static void
gimp_vertical_text_tool_init (GimpVerticalTextTool *text_tool)
{
  text_tool->vertical = TRUE;
}

static void
gimp_text_mask_tool_class_init (GimpTextMaskToolClass *klass)
{
  GimpToolClass *tool_class = GIMP_TOOL_CLASS (klass);

  tool_class->button_press = gimp_text_mask_tool_button_press;
  tool_class->key_press    = gimp_text_mask_tool_key_press;
}

static void
gimp_text_mask_tool_init (GimpTextMaskTool *text_tool)
{
  text_tool->type_mask = TRUE;
}

static void
gimp_vertical_text_mask_tool_class_init (GimpVerticalTextMaskToolClass *klass)
{
}

static void
gimp_vertical_text_mask_tool_init (GimpVerticalTextMaskTool *text_tool)
{
  text_tool->vertical = TRUE;
}


/*  events  */

static void
gimp_text_mask_tool_button_press (GimpTool            *tool,
                                  const GimpCoords    *coords,
                                  guint32              time,
                                  GdkModifierType      state,
                                  GimpButtonPressType  press_type,
                                  GimpDisplay         *display)
{
  GimpTextTool *text_tool = GIMP_TEXT_TOOL (tool);

  /*  a click next to the text is the end of the text  */
  if (press_type == GIMP_BUTTON_PRESS_NORMAL &&
      tool->display == display               &&
      text_tool->widget                      &&
      text_tool->mask_layer                  &&
      gimp_tool_rectangle_get_function (GIMP_TOOL_RECTANGLE (text_tool->widget)) ==
      GIMP_TOOL_RECTANGLE_CREATING)
    {
      gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, display);
      return;
    }

  GIMP_TOOL_CLASS (gimp_text_mask_tool_parent_class)->button_press (tool,
                                                                    coords,
                                                                    time,
                                                                    state,
                                                                    press_type,
                                                                    display);
}

static gboolean
gimp_text_mask_tool_key_press (GimpTool    *tool,
                               GdkEventKey *kevent,
                               GimpDisplay *display)
{
  GimpTextTool *text_tool = GIMP_TEXT_TOOL (tool);

  if (display && display == tool->display && ! text_tool->preedit_active)
    {
      switch (kevent->keyval)
        {
        case GDK_KEY_Escape:
          text_tool->mask_discard = TRUE;
          gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, display);
          text_tool->mask_discard = FALSE;
          return TRUE;

        case GDK_KEY_Return:
          if (! (kevent->state & gimp_get_toggle_behavior_mask ()))
            break;
          /* fall through */

        case GDK_KEY_KP_Enter:
          gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, display);
          return TRUE;
        }
    }

  return GIMP_TOOL_CLASS (gimp_text_mask_tool_parent_class)->key_press (tool,
                                                                        kevent,
                                                                        display);
}
