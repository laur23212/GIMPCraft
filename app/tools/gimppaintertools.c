/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppaintertools.c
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

#include "paint/gimppainteroptions.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimppropwidgets.h"

#include "gimppaintertools.h"
#include "gimppaintoptions-gui.h"
#include "gimpretouchtools.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


static void
add_scale (GtkWidget   *vbox,
           GObject     *config,
           const gchar *property_name)
{
  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_prop_spin_scale_new (config, property_name,
                                                1.0, 10.0, 1),
                      FALSE, FALSE, 0);
}


/*  mixer brush  */

typedef GimpBrushTool      GimpMixerBrushTool;
typedef GimpBrushToolClass GimpMixerBrushToolClass;

G_DEFINE_TYPE (GimpMixerBrushTool, gimp_mixer_brush_tool,
               GIMP_TYPE_BRUSH_TOOL)

static GtkWidget *
gimp_mixer_brush_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_paint_options_gui (tool_options);

  add_scale (vbox, config, "wet");
  add_scale (vbox, config, "load");
  add_scale (vbox, config, "mix");
  add_scale (vbox, config, "mix-flow");
  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_prop_check_button_new (config, "load-brush", NULL),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_prop_check_button_new (config, "clean-brush", NULL),
                      FALSE, FALSE, 0);

  return vbox;
}

void
gimp_mixer_brush_tool_register (GimpToolRegisterCallback  callback,
                                gpointer                  data)
{
  (* callback) (GIMP_TYPE_MIXER_BRUSH_TOOL,
                GIMP_TYPE_PAINTER_OPTIONS,
                gimp_mixer_brush_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-mixer-brush-tool",
                _("Mixer Brush"),
                _("Mixer Brush Tool: Mix the paint of the brush with the colors "
                  "of the image"),
                N_("Mi_xer Brush"), NULL,
                NULL, GIMP_HELP_TOOL_MIXER_BRUSH,
                "gimp-tool-mixer-brush",
                data);
}

static void
gimp_mixer_brush_tool_class_init (GimpMixerBrushToolClass *klass)
{
}

static void
gimp_mixer_brush_tool_init (GimpMixerBrushTool *tool)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  gimp_tool_control_set_tool_cursor (GIMP_TOOL (tool)->control,
                                     GIMP_TOOL_CURSOR_PAINTBRUSH);

  paint_tool->status      = _("Click to mix colors");
  paint_tool->status_line = _("Click to mix colors along the line");
  paint_tool->status_ctrl = NULL;
}


/*  adjustment brush  */

typedef GimpBrushTool      GimpAdjustmentBrushTool;
typedef GimpBrushToolClass GimpAdjustmentBrushToolClass;

G_DEFINE_TYPE (GimpAdjustmentBrushTool, gimp_adjustment_brush_tool,
               GIMP_TYPE_BRUSH_TOOL)

static GtkWidget *
gimp_adjustment_brush_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_paint_options_gui (tool_options);

  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_prop_spin_scale_new (config, "exposure",
                                                0.1, 0.5, 2),
                      FALSE, FALSE, 0);
  add_scale (vbox, config, "contrast");
  add_scale (vbox, config, "saturation");
  add_scale (vbox, config, "temperature");

  return vbox;
}

void
gimp_adjustment_brush_tool_register (GimpToolRegisterCallback  callback,
                                     gpointer                  data)
{
  (* callback) (GIMP_TYPE_ADJUSTMENT_BRUSH_TOOL,
                GIMP_TYPE_PAINTER_OPTIONS,
                gimp_adjustment_brush_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-adjustment-brush-tool",
                _("Adjustment Brush"),
                _("Adjustment Brush Tool: Change the light and the colors of the "
                  "parts that you paint over"),
                N_("Ad_justment Brush"), NULL,
                NULL, GIMP_HELP_TOOL_ADJUSTMENT_BRUSH,
                "gimp-tool-adjustment-brush",
                data);
}

static void
gimp_adjustment_brush_tool_class_init (GimpAdjustmentBrushToolClass *klass)
{
}

static void
gimp_adjustment_brush_tool_init (GimpAdjustmentBrushTool *tool)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  gimp_tool_control_set_tool_cursor (GIMP_TOOL (tool)->control,
                                     GIMP_TOOL_CURSOR_PAINTBRUSH);

  paint_tool->status      = _("Click to adjust");
  paint_tool->status_line = _("Click to adjust along the line");
  paint_tool->status_ctrl = NULL;
}


/*  art history brush  */

typedef GimpBrushTool      GimpArtHistoryTool;
typedef GimpBrushToolClass GimpArtHistoryToolClass;

G_DEFINE_TYPE (GimpArtHistoryTool, gimp_art_history_tool,
               GIMP_TYPE_BRUSH_TOOL)

static GtkWidget *
gimp_art_history_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_paint_options_gui (tool_options);
  GtkWidget *combo;

  gimp_history_source_options_add (vbox, tool_options);

  combo = gimp_prop_enum_combo_box_new (config, "style", 0, 0);
  gimp_int_combo_box_set_label (GIMP_INT_COMBO_BOX (combo), _("Style"));
  g_object_set (combo, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
  gtk_box_pack_start (GTK_BOX (vbox), combo, FALSE, FALSE, 0);

  add_scale (vbox, config, "area");
  add_scale (vbox, config, "difference");

  return vbox;
}

void
gimp_art_history_tool_register (GimpToolRegisterCallback  callback,
                                gpointer                  data)
{
  (* callback) (GIMP_TYPE_ART_HISTORY_TOOL,
                GIMP_TYPE_PAINTER_OPTIONS,
                gimp_art_history_options_gui,
                GIMP_PAINT_OPTIONS_CONTEXT_MASK,
                "gimp-art-history-tool",
                _("Art History Brush"),
                _("Art History Brush Tool: Paint an earlier state of the image "
                  "in with artistic strokes"),
                N_("A_rt History Brush"), NULL,
                NULL, GIMP_HELP_TOOL_ART_HISTORY,
                "gimp-tool-art-history",
                data);
}

static void
gimp_art_history_tool_class_init (GimpArtHistoryToolClass *klass)
{
}

static void
gimp_art_history_tool_init (GimpArtHistoryTool *tool)
{
  GimpPaintTool *paint_tool = GIMP_PAINT_TOOL (tool);

  gimp_tool_control_set_tool_cursor (GIMP_TOOL (tool)->control,
                                     GIMP_TOOL_CURSOR_PAINTBRUSH);

  paint_tool->status      = _("Click to paint with artistic strokes");
  paint_tool->status_line = _("Click to paint artistic strokes along the line");
  paint_tool->status_ctrl = NULL;
}
