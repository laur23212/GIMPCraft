/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpspottools.c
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

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-retouch.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"

#include "display/gimpdisplay.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimppatchoptions.h"
#include "gimppatchtool.h"
#include "gimpspottools.h"
#include "gimptoolcontrol.h"
#include "gimptools-utils.h"

#include "gimp-intl.h"


/*  red eye  */

typedef struct
{
  GimpDrawTool parent_instance;

  gdouble      x1, y1;
  gdouble      x2, y2;
} GimpRedEyeTool;

typedef GimpDrawToolClass GimpRedEyeToolClass;

G_DEFINE_TYPE (GimpRedEyeTool, gimp_red_eye_tool, GIMP_TYPE_DRAW_TOOL)

void
gimp_red_eye_tool_register (GimpToolRegisterCallback  callback,
                            gpointer                  data)
{
  (* callback) (GIMP_TYPE_RED_EYE_TOOL,
                GIMP_TYPE_PATCH_OPTIONS,
                gimp_red_eye_options_gui,
                0,
                "gimp-red-eye-tool",
                _("Red Eye"),
                _("Red Eye Tool: Remove red pupils caused by a flash"),
                N_("Re_d Eye"), NULL,
                NULL, GIMP_HELP_TOOL_RED_EYE,
                "gimp-tool-red-eye",
                data);
}

static void
gimp_red_eye_tool_halt (GimpTool *tool)
{
  if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
    gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

  tool->display = NULL;
  g_clear_pointer (&tool->drawables, g_list_free);
}

static void
gimp_red_eye_tool_control (GimpTool       *tool,
                           GimpToolAction  action,
                           GimpDisplay    *display)
{
  if (action == GIMP_TOOL_ACTION_HALT)
    gimp_red_eye_tool_halt (tool);

  GIMP_TOOL_CLASS (gimp_red_eye_tool_parent_class)->control (tool, action,
                                                             display);
}

static void
gimp_red_eye_tool_button_press (GimpTool            *tool,
                                const GimpCoords    *coords,
                                guint32              time,
                                GdkModifierType      state,
                                GimpButtonPressType  press_type,
                                GimpDisplay         *display)
{
  GimpRedEyeTool *red_eye = (GimpRedEyeTool *) tool;
  GimpDrawable   *drawable;

  if (tool->display)
    gimp_red_eye_tool_halt (tool);

  drawable = gimp_patch_tool_check_drawable (tool, display);

  if (! drawable)
    return;

  red_eye->x1 = red_eye->x2 = coords->x;
  red_eye->y1 = red_eye->y2 = coords->y;

  tool->display   = display;
  tool->drawables = g_list_prepend (NULL, drawable);

  gimp_tool_control_activate (tool->control);

  if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
    gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

  gimp_draw_tool_start (GIMP_DRAW_TOOL (tool), display);
}

static void
gimp_red_eye_tool_motion (GimpTool         *tool,
                          const GimpCoords *coords,
                          guint32           time,
                          GdkModifierType   state,
                          GimpDisplay      *display)
{
  GimpRedEyeTool *red_eye = (GimpRedEyeTool *) tool;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  red_eye->x2 = coords->x;
  red_eye->y2 = coords->y;

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_red_eye_tool_button_release (GimpTool              *tool,
                                  const GimpCoords      *coords,
                                  guint32                time,
                                  GdkModifierType        state,
                                  GimpButtonReleaseType  release_type,
                                  GimpDisplay           *display)
{
  GimpRedEyeTool   *red_eye = (GimpRedEyeTool *) tool;
  GimpPatchOptions *options = GIMP_PATCH_TOOL_GET_OPTIONS (tool);
  GimpImage        *image   = gimp_display_get_image (display);

  gimp_tool_control_halt (tool->control);

  if (release_type != GIMP_BUTTON_RELEASE_CANCEL)
    {
      GimpDrawable  *drawable = tool->drawables->data;
      GeglRectangle  seed;
      GeglRectangle  area;
      gboolean       click;
      gint           off_x, off_y;

      gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);

      seed  = *GEGL_RECTANGLE (floor (red_eye->x1) - off_x,
                               floor (red_eye->y1) - off_y, 1, 1);
      click = (release_type == GIMP_BUTTON_RELEASE_CLICK ||
               (ABS (red_eye->x2 - red_eye->x1) < 2.0 &&
                ABS (red_eye->y2 - red_eye->y1) < 2.0));

      if (click)
        {
          gint size = MAX (gimp_image_get_width  (image),
                           gimp_image_get_height (image)) / 8;

          size = MAX (size, 32);

          area = *GEGL_RECTANGLE (seed.x - size / 2, seed.y - size / 2,
                                  size, size);
        }
      else
        {
          area.x      = floor (MIN (red_eye->x1, red_eye->x2)) - off_x;
          area.y      = floor (MIN (red_eye->y1, red_eye->y2)) - off_y;
          area.width  = ceil (ABS (red_eye->x2 - red_eye->x1)) + 1;
          area.height = ceil (ABS (red_eye->y2 - red_eye->y1)) + 1;
        }

      if (gimp_drawable_remove_red_eye (drawable, &area,
                                        click ? &seed : NULL,
                                        options->red_threshold,
                                        options->darken,
                                        gimp_tool_get_undo_desc (tool)))
        gimp_image_flush (image);
      else
        gimp_tool_message_literal (tool, display,
                                   _("There is no red pupil here. Drag a "
                                     "rectangle around the eye, or lower the "
                                     "threshold."));
    }

  gimp_red_eye_tool_halt (tool);
}

static void
gimp_red_eye_tool_oper_update (GimpTool         *tool,
                               const GimpCoords *coords,
                               GdkModifierType   state,
                               gboolean          proximity,
                               GimpDisplay      *display)
{
  gimp_tool_pop_status (tool, display);

  if (proximity)
    gimp_tool_push_status (tool, display, "%s",
                           _("Click a red pupil, or drag a rectangle around "
                             "the eye"));

  GIMP_TOOL_CLASS (gimp_red_eye_tool_parent_class)->oper_update (tool, coords,
                                                                 state,
                                                                 proximity,
                                                                 display);
}

static void
gimp_red_eye_tool_draw (GimpDrawTool *draw_tool)
{
  GimpRedEyeTool *red_eye = (GimpRedEyeTool *) draw_tool;

  if (GIMP_TOOL (draw_tool)->display)
    gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                  MIN (red_eye->x1, red_eye->x2),
                                  MIN (red_eye->y1, red_eye->y2),
                                  ABS (red_eye->x2 - red_eye->x1),
                                  ABS (red_eye->y2 - red_eye->y1));
}

static void
gimp_red_eye_tool_class_init (GimpRedEyeToolClass *klass)
{
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  tool_class->control        = gimp_red_eye_tool_control;
  tool_class->button_press   = gimp_red_eye_tool_button_press;
  tool_class->button_release = gimp_red_eye_tool_button_release;
  tool_class->motion         = gimp_red_eye_tool_motion;
  tool_class->oper_update    = gimp_red_eye_tool_oper_update;

  draw_tool_class->draw      = gimp_red_eye_tool_draw;
}

static void
gimp_red_eye_tool_init (GimpRedEyeTool *red_eye)
{
}


/*  magic eraser  */

typedef GimpTool      GimpMagicEraserTool;
typedef GimpToolClass GimpMagicEraserToolClass;

G_DEFINE_TYPE (GimpMagicEraserTool, gimp_magic_eraser_tool, GIMP_TYPE_TOOL)

void
gimp_magic_eraser_tool_register (GimpToolRegisterCallback  callback,
                                 gpointer                  data)
{
  (* callback) (GIMP_TYPE_MAGIC_ERASER_TOOL,
                GIMP_TYPE_PATCH_OPTIONS,
                gimp_magic_eraser_options_gui,
                GIMP_CONTEXT_PROP_MASK_OPACITY,
                "gimp-magic-eraser-tool",
                _("Magic Eraser"),
                _("Magic Eraser Tool: Erase all similar pixels with one "
                  "click"),
                N_("Ma_gic Eraser"), NULL,
                NULL, GIMP_HELP_TOOL_MAGIC_ERASER,
                "gimp-tool-magic-eraser",
                data);
}

static void
gimp_magic_eraser_tool_button_press (GimpTool            *tool,
                                     const GimpCoords    *coords,
                                     guint32              time,
                                     GdkModifierType      state,
                                     GimpButtonPressType  press_type,
                                     GimpDisplay         *display)
{
  GimpDrawable *drawable;

  if (press_type != GIMP_BUTTON_PRESS_NORMAL)
    return;

  drawable = gimp_patch_tool_check_drawable (tool, display);

  if (! drawable)
    return;

  tool->display   = display;
  tool->drawables = g_list_prepend (NULL, drawable);

  gimp_tool_control_activate (tool->control);
}

static void
gimp_magic_eraser_tool_erase (GimpTool     *tool,
                              GimpDrawable *drawable,
                              gint          x,
                              gint          y,
                              GimpDisplay  *display)
{
  GimpPatchOptions *options   = GIMP_PATCH_TOOL_GET_OPTIONS (tool);
  GimpImage        *image     = gimp_display_get_image (display);
  const gchar      *undo_desc = gimp_tool_get_undo_desc (tool);
  GimpLayer        *locked    = NULL;
  gboolean          changed;
  gint              off_x, off_y;

  gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);

  x -= off_x;
  y -= off_y;

  if (x < 0 || x >= gimp_item_get_width  (GIMP_ITEM (drawable)) ||
      y < 0 || y >= gimp_item_get_height (GIMP_ITEM (drawable)))
    return;

  if (! GIMP_IS_LAYER (drawable))
    {
      gimp_tool_message_literal (tool, display,
                                 _("Only layers can be made transparent."));
      return;
    }

  if (gimp_layer_is_alpha_locked (GIMP_LAYER (drawable), &locked))
    {
      gimp_tool_message_literal (tool, display,
                                 _("The selected layer's alpha channel is "
                                   "locked."));
      gimp_tools_blink_lock_box (display->gimp, GIMP_ITEM (locked));
      return;
    }

  gimp_set_busy (display->gimp);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_DRAWABLE_MOD, undo_desc);

  if (! gimp_drawable_has_alpha (drawable))
    gimp_layer_add_alpha (GIMP_LAYER (drawable));

  changed = gimp_drawable_erase_similar (drawable, x, y,
                                         options->contiguous,
                                         options->antialias,
                                         options->threshold / 255.0,
                                         gimp_context_get_opacity (GIMP_CONTEXT (options)),
                                         options->sample_merged,
                                         undo_desc);

  gimp_image_undo_group_end (image);

  gimp_unset_busy (display->gimp);

  if (! changed)
    gimp_tool_message_literal (tool, display,
                               _("There is nothing to erase here."));

  gimp_image_flush (image);
}

static void
gimp_magic_eraser_tool_button_release (GimpTool              *tool,
                                       const GimpCoords      *coords,
                                       guint32                time,
                                       GdkModifierType        state,
                                       GimpButtonReleaseType  release_type,
                                       GimpDisplay           *display)
{
  gimp_tool_control_halt (tool->control);

  if (release_type != GIMP_BUTTON_RELEASE_CANCEL)
    gimp_magic_eraser_tool_erase (tool, tool->drawables->data,
                                  floor (coords->x), floor (coords->y),
                                  display);

  tool->display = NULL;
  g_clear_pointer (&tool->drawables, g_list_free);
}

static void
gimp_magic_eraser_tool_oper_update (GimpTool         *tool,
                                    const GimpCoords *coords,
                                    GdkModifierType   state,
                                    gboolean          proximity,
                                    GimpDisplay      *display)
{
  gimp_tool_pop_status (tool, display);

  if (proximity)
    gimp_tool_push_status (tool, display, "%s",
                           _("Click to erase similar pixels"));

  GIMP_TOOL_CLASS (gimp_magic_eraser_tool_parent_class)->oper_update
    (tool, coords, state, proximity, display);
}

static void
gimp_magic_eraser_tool_class_init (GimpMagicEraserToolClass *klass)
{
  klass->button_press   = gimp_magic_eraser_tool_button_press;
  klass->button_release = gimp_magic_eraser_tool_button_release;
  klass->oper_update    = gimp_magic_eraser_tool_oper_update;
}

static void
gimp_magic_eraser_tool_init (GimpMagicEraserTool *tool)
{
  gimp_tool_control_set_tool_cursor     (tool->control,
                                         GIMP_TOOL_CURSOR_ERASER);
  gimp_tool_control_set_cursor_modifier (tool->control,
                                         GIMP_CURSOR_MODIFIER_NONE);
}
