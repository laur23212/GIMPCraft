/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpretouchtools.c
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

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-retouch.h"
#include "core/gimpimage.h"
#include "core/gimplayer.h"
#include "core/gimptoolinfo.h"

#include "display/gimpdisplay.h"

#include "paint/gimpretouchoptions.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimppropwidgets.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimppaintoptions-gui.h"
#include "gimppatchtool.h"
#include "gimpretouchtools.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


#define GET_OPTIONS(tool) \
  (GIMP_RETOUCH_OPTIONS (gimp_tool_get_options (GIMP_TOOL (tool))))


/*  tool options stuff  */

static GtkWidget *
add_enum_combo (GtkWidget   *vbox,
                GObject     *config,
                const gchar *property_name,
                const gchar *label)
{
  GtkWidget *combo = gimp_prop_enum_combo_box_new (config, property_name, 0, 0);

  gimp_int_combo_box_set_label (GIMP_INT_COMBO_BOX (combo), label);
  g_object_set (combo, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
  gtk_box_pack_start (GTK_BOX (vbox), combo, FALSE, FALSE, 0);

  return combo;
}

static void
add_scale (GtkWidget   *vbox,
           GObject     *config,
           const gchar *property_name)
{
  GtkWidget *scale = gimp_prop_spin_scale_new (config, property_name,
                                               1.0, 10.0, 1);

  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
}

static void
add_check_button (GtkWidget   *vbox,
                  GObject     *config,
                  const gchar *property_name)
{
  GtkWidget *button = gimp_prop_check_button_new (config, property_name, NULL);

  gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);
}


/*  sponge  */

typedef struct
{
  GimpBrushTool parent_instance;

  gboolean      toggled;
} GimpSpongeTool;

typedef GimpBrushToolClass GimpSpongeToolClass;

G_DEFINE_TYPE (GimpSpongeTool, gimp_sponge_tool, GIMP_TYPE_BRUSH_TOOL)

static GtkWidget *
gimp_sponge_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_paint_options_gui (tool_options);
  GtkWidget *frame;
  gchar     *str;

  str = g_strdup_printf (_("Mode  (%s)"),
                         gimp_get_mod_string (gimp_get_toggle_behavior_mask ()));
  frame = gimp_prop_enum_radio_frame_new (config, "sponge-mode", str, 0, 0);
  gtk_box_pack_start (GTK_BOX (vbox), frame, FALSE, FALSE, 0);
  g_free (str);

  add_scale        (vbox, config, "flow");
  add_check_button (vbox, config, "vibrance");

  return vbox;
}

void
gimp_sponge_tool_register (GimpToolRegisterCallback  callback,
                           gpointer                  data)
{
  (* callback) (GIMP_TYPE_SPONGE_TOOL,
                GIMP_TYPE_RETOUCH_OPTIONS,
                gimp_sponge_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-sponge-tool",
                _("Sponge"),
                _("Sponge Tool: Make colors stronger or weaker using a brush"),
                N_("Spon_ge"), NULL,
                NULL, GIMP_HELP_TOOL_SPONGE,
                "gimp-tool-sponge",
                data);
}

static void
gimp_sponge_tool_modifier_key (GimpTool        *tool,
                               GdkModifierType  key,
                               gboolean         press,
                               GdkModifierType  state,
                               GimpDisplay     *display)
{
  GimpSpongeTool     *sponge      = (GimpSpongeTool *) tool;
  GimpRetouchOptions *options     = GET_OPTIONS (tool);
  GdkModifierType     line_mask   = GIMP_PAINT_TOOL_LINE_MASK;
  GdkModifierType     toggle_mask = gimp_get_toggle_behavior_mask ();

  /*  the same rules as for dodge / burn  */
  if ((key == toggle_mask && ! (state & line_mask) &&
       press != sponge->toggled) ||
      (key == line_mask && ! press && sponge->toggled &&
       ! (state & toggle_mask)))
    {
      sponge->toggled = press;

      g_object_set (options,
                    "sponge-mode",
                    options->sponge_mode == GIMP_SPONGE_DESATURATE ?
                    GIMP_SPONGE_SATURATE : GIMP_SPONGE_DESATURATE,
                    NULL);
    }

  GIMP_TOOL_CLASS (gimp_sponge_tool_parent_class)->modifier_key (tool, key,
                                                                 press, state,
                                                                 display);
}

static void
gimp_sponge_tool_oper_update (GimpTool         *tool,
                              const GimpCoords *coords,
                              GdkModifierType   state,
                              gboolean          proximity,
                              GimpDisplay      *display)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  if (GET_OPTIONS (tool)->sponge_mode == GIMP_SPONGE_DESATURATE)
    {
      paint_tool->status      = _("Click to desaturate");
      paint_tool->status_line = _("Click to desaturate the line");
      paint_tool->status_ctrl = _("%s to saturate");
    }
  else
    {
      paint_tool->status      = _("Click to saturate");
      paint_tool->status_line = _("Click to saturate the line");
      paint_tool->status_ctrl = _("%s to desaturate");
    }

  GIMP_TOOL_CLASS (gimp_sponge_tool_parent_class)->oper_update (tool, coords,
                                                                state,
                                                                proximity,
                                                                display);
}

static void
gimp_sponge_tool_class_init (GimpSpongeToolClass *klass)
{
  GimpToolClass *tool_class = GIMP_TOOL_CLASS (klass);

  tool_class->modifier_key = gimp_sponge_tool_modifier_key;
  tool_class->oper_update  = gimp_sponge_tool_oper_update;
}

static void
gimp_sponge_tool_init (GimpSpongeTool *sponge)
{
  gimp_tool_control_set_tool_cursor (GIMP_TOOL (sponge)->control,
                                     GIMP_TOOL_CURSOR_DODGE);
}


/*  history brush  */

typedef GimpBrushTool      GimpHistoryBrushTool;
typedef GimpBrushToolClass GimpHistoryBrushToolClass;

G_DEFINE_TYPE (GimpHistoryBrushTool, gimp_history_brush_tool,
               GIMP_TYPE_BRUSH_TOOL)

static void
mark_history_clicked (GtkWidget       *button,
                      GimpToolOptions *tool_options)
{
  Gimp      *gimp  = tool_options->tool_info->gimp;
  GimpImage *image = gimp_context_get_image (gimp_get_user_context (gimp));

  if (image)
    {
      gimp_image_mark_history_source (image);

      g_object_set (tool_options,
                    "history-source", GIMP_HISTORY_SOURCE_MARKED,
                    NULL);
    }
}

/*  The source of the history brush and the art history brush  */
void
gimp_history_source_options_add (GtkWidget       *vbox,
                                 GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *button;

  add_enum_combo (vbox, config, "history-source", _("Paint with"));

  button = gtk_button_new_with_mnemonic (_("_Mark Current State"));
  gimp_help_set_help_data (button,
                           _("Use the image as it is now as the source of "
                             "the history brush"),
                           NULL);
  gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);
  gtk_widget_set_visible (button, TRUE);

  g_signal_connect (button, "clicked",
                    G_CALLBACK (mark_history_clicked),
                    tool_options);
}

static GtkWidget *
gimp_history_brush_options_gui (GimpToolOptions *tool_options)
{
  GtkWidget *vbox = gimp_paint_options_gui (tool_options);

  gimp_history_source_options_add (vbox, tool_options);

  return vbox;
}

void
gimp_history_brush_tool_register (GimpToolRegisterCallback  callback,
                                  gpointer                  data)
{
  (* callback) (GIMP_TYPE_HISTORY_BRUSH_TOOL,
                GIMP_TYPE_RETOUCH_OPTIONS,
                gimp_history_brush_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-history-brush-tool",
                _("History Brush"),
                _("History Brush Tool: Paint an earlier state of the image "
                  "back in"),
                N_("Histor_y Brush"), "Y",
                NULL, GIMP_HELP_TOOL_HISTORY_BRUSH,
                "gimp-tool-history-brush",
                data);
}

static void
gimp_history_brush_tool_class_init (GimpHistoryBrushToolClass *klass)
{
}

static void
gimp_history_brush_tool_init (GimpHistoryBrushTool *tool)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  gimp_tool_control_set_tool_cursor (GIMP_TOOL (tool)->control,
                                     GIMP_TOOL_CURSOR_PAINTBRUSH);

  paint_tool->status      = _("Click to paint with the earlier state");
  paint_tool->status_line = _("Click to paint the line with the earlier state");
  paint_tool->status_ctrl = NULL;
}


/*  color replacement  */

typedef GimpBrushTool      GimpColorReplaceTool;
typedef GimpBrushToolClass GimpColorReplaceToolClass;

G_DEFINE_TYPE (GimpColorReplaceTool, gimp_color_replace_tool,
               GIMP_TYPE_BRUSH_TOOL)

static GtkWidget *
gimp_color_replace_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_paint_options_gui (tool_options);

  add_enum_combo (vbox, config, "replace-mode", _("Replace"));
  add_enum_combo (vbox, config, "sampling",     _("Sampling"));
  add_enum_combo (vbox, config, "limits",       _("Limits"));
  add_scale      (vbox, config, "tolerance");

  return vbox;
}

void
gimp_color_replace_tool_register (GimpToolRegisterCallback  callback,
                                  gpointer                  data)
{
  (* callback) (GIMP_TYPE_COLOR_REPLACE_TOOL,
                GIMP_TYPE_RETOUCH_OPTIONS,
                gimp_color_replace_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-color-replace-tool",
                _("Color Replacement"),
                _("Color Replacement Tool: Paint a new color over an old one, "
                  "and keep its light and shadow"),
                N_("Color _Replacement"), NULL,
                NULL, GIMP_HELP_TOOL_COLOR_REPLACE,
                "gimp-tool-color-replace",
                data);
}

static void
gimp_color_replace_tool_class_init (GimpColorReplaceToolClass *klass)
{
}

static void
gimp_color_replace_tool_init (GimpColorReplaceTool *tool)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  gimp_tool_control_set_tool_cursor (GIMP_TOOL (tool)->control,
                                     GIMP_TOOL_CURSOR_PAINTBRUSH);

  gimp_paint_tool_enable_color_picker (paint_tool,
                                       GIMP_COLOR_PICK_TARGET_FOREGROUND);

  paint_tool->status      = _("Click to replace the color");
  paint_tool->status_line = _("Click to replace the color along the line");
  paint_tool->status_ctrl = _("%s to pick a color");
}


/*  background eraser  */

typedef GimpBrushTool      GimpBackgroundEraserTool;
typedef GimpBrushToolClass GimpBackgroundEraserToolClass;

G_DEFINE_TYPE (GimpBackgroundEraserTool, gimp_background_eraser_tool,
               GIMP_TYPE_BRUSH_TOOL)

static GtkWidget *
gimp_background_eraser_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_paint_options_gui (tool_options);

  add_enum_combo   (vbox, config, "sampling", _("Sampling"));
  add_enum_combo   (vbox, config, "limits",   _("Limits"));
  add_scale        (vbox, config, "tolerance");
  add_check_button (vbox, config, "protect-foreground");

  return vbox;
}

void
gimp_background_eraser_tool_register (GimpToolRegisterCallback  callback,
                                      gpointer                  data)
{
  (* callback) (GIMP_TYPE_BACKGROUND_ERASER_TOOL,
                GIMP_TYPE_RETOUCH_OPTIONS,
                gimp_background_eraser_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-background-eraser-tool",
                _("Background Eraser"),
                _("Background Eraser Tool: Erase the color under the center "
                  "of the brush, and leave other colors"),
                N_("_Background Eraser"), NULL,
                NULL, GIMP_HELP_TOOL_BACKGROUND_ERASER,
                "gimp-tool-background-eraser",
                data);
}

static void
gimp_background_eraser_tool_button_press (GimpTool            *tool,
                                          const GimpCoords    *coords,
                                          guint32              time,
                                          GdkModifierType      state,
                                          GimpButtonPressType  press_type,
                                          GimpDisplay         *display)
{
  if (! gimp_color_tool_is_enabled (GIMP_COLOR_TOOL (tool)))
    {
      GimpDrawable *drawable = gimp_patch_tool_check_drawable (tool, display);

      if (! drawable)
        return;

      if (GIMP_IS_LAYER (drawable) && ! gimp_drawable_has_alpha (drawable))
        gimp_layer_add_alpha (GIMP_LAYER (drawable));
    }

  GIMP_TOOL_CLASS (gimp_background_eraser_tool_parent_class)->button_press
    (tool, coords, time, state, press_type, display);
}

static gboolean
gimp_background_eraser_tool_is_alpha_only (GimpPaintTool *paint_tool,
                                           GimpDrawable  *drawable)
{
  /*  a layer without alpha channel gets one when the stroke starts  */
  return ! GIMP_IS_LAYER (drawable) || gimp_drawable_has_alpha (drawable);
}

static void
gimp_background_eraser_tool_class_init (GimpBackgroundEraserToolClass *klass)
{
  GimpToolClass      *tool_class       = GIMP_TOOL_CLASS (klass);
  GimpPaintToolClass *paint_tool_class = GIMP_PAINT_TOOL_CLASS (klass);

  tool_class->button_press        = gimp_background_eraser_tool_button_press;

  paint_tool_class->is_alpha_only = gimp_background_eraser_tool_is_alpha_only;
}

static void
gimp_background_eraser_tool_init (GimpBackgroundEraserTool *tool)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  gimp_tool_control_set_tool_cursor (GIMP_TOOL (tool)->control,
                                     GIMP_TOOL_CURSOR_ERASER);

  gimp_paint_tool_enable_color_picker (paint_tool,
                                       GIMP_COLOR_PICK_TARGET_BACKGROUND);

  paint_tool->status      = _("Click to erase the color under the pointer");
  paint_tool->status_line = _("Click to erase along the line");
  paint_tool->status_ctrl = _("%s to pick a background color");
}


/*  spot healing and remove  */

typedef GimpBrushTool      GimpSpotHealTool;
typedef GimpBrushToolClass GimpSpotHealToolClass;
typedef GimpBrushTool      GimpRemoveTool;
typedef GimpBrushToolClass GimpRemoveToolClass;

G_DEFINE_TYPE (GimpSpotHealTool, gimp_spot_heal_tool, GIMP_TYPE_BRUSH_TOOL)
G_DEFINE_TYPE (GimpRemoveTool,   gimp_remove_tool,    GIMP_TYPE_BRUSH_TOOL)

static GtkWidget *
gimp_spot_heal_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_paint_options_gui (tool_options);

  add_check_button (vbox, config, "sample-merged");

  return vbox;
}

static GtkWidget *
gimp_remove_options_gui (GimpToolOptions *tool_options)
{
  GtkWidget *vbox = gimp_spot_heal_options_gui (tool_options);

  add_check_button (vbox, G_OBJECT (tool_options), "only-shadow");

  return vbox;
}

void
gimp_spot_heal_tool_register (GimpToolRegisterCallback  callback,
                              gpointer                  data)
{
  (* callback) (GIMP_TYPE_SPOT_HEAL_TOOL,
                GIMP_TYPE_RETOUCH_OPTIONS,
                gimp_spot_heal_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-spot-heal-tool",
                _("Spot Healing Brush"),
                _("Spot Healing Brush Tool: Paint over a flaw to replace it by its "
                  "surroundings"),
                N_("Sp_ot Healing Brush"), "J",
                NULL, GIMP_HELP_TOOL_SPOT_HEAL,
                "gimp-tool-spot-heal",
                data);
}

void
gimp_remove_tool_register (GimpToolRegisterCallback  callback,
                           gpointer                  data)
{
  (* callback) (GIMP_TYPE_REMOVE_TOOL,
                GIMP_TYPE_RETOUCH_OPTIONS,
                gimp_remove_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-remove-tool",
                _("Remove"),
                _("Remove Tool: Paint over an object to remove it from the "
                  "image"),
                N_("Re_move"), NULL,
                NULL, GIMP_HELP_TOOL_REMOVE,
                "gimp-tool-remove",
                data);
}

static void
gimp_spot_heal_tool_class_init (GimpSpotHealToolClass *klass)
{
}

static void
gimp_spot_heal_tool_init (GimpSpotHealTool *tool)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  gimp_tool_control_set_tool_cursor (GIMP_TOOL (tool)->control,
                                     GIMP_TOOL_CURSOR_HEAL);

  paint_tool->status      = _("Click to heal a spot");
  paint_tool->status_line = _("Click to heal the line");
  paint_tool->status_ctrl = NULL;
}

static void
gimp_remove_tool_class_init (GimpRemoveToolClass *klass)
{
}

static void
gimp_remove_tool_init (GimpRemoveTool *tool)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  gimp_tool_control_set_tool_cursor (GIMP_TOOL (tool)->control,
                                     GIMP_TOOL_CURSOR_HEAL);

  paint_tool->status      = _("Paint over the object to remove");
  paint_tool->status_line = _("Click to remove what is under the line");
  paint_tool->status_ctrl = NULL;
}
