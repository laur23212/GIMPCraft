/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimptooloptionsbar.c
 *
 * A horizontal bar below the menubar with the most used options of the
 * active tool.  All widgets are bound to the same properties as the
 * tool options dockable, which keeps offering the complete set.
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

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimptoolinfo.h"
#include "core/gimptooloptions.h"

#include "widgets/gimpcolorpanel.h"
#include "widgets/gimplayermodebox.h"
#include "widgets/gimppropwidgets.h"
#include "widgets/gimpuimanager.h"
#include "widgets/gimpviewablebox.h"

#include "gimpaichat.h"
#include "gimplayoutchooser.h"
#include "gimptooloptionsbar.h"

#include "gimp-intl.h"


typedef enum
{
  ITEM_END,
  ITEM_SEPARATOR,
  ITEM_CHECK,          /*  boolean                                      */
  ITEM_CHECK_CONFIG,   /*  boolean of the preferences, not of the tool  */
  ITEM_CHECK_INVERTED, /*  boolean, checked means FALSE                 */
  ITEM_ICONS,          /*  enum, "extra" is the icon prefix             */
  ITEM_ADD_SUBTRACT,   /*  enum, to add to or subtract from selection   */
  ITEM_COMBO,          /*  enum                                         */
  ITEM_SPIN,           /*  int or double                                */
  ITEM_PERCENT,        /*  double from 0.0 to 1.0, shown as percentage  */
  ITEM_COLOR,
  ITEM_PAINT_MODE,
  ITEM_BRUSH,
  ITEM_MYBRUSH,
  ITEM_GRADIENT,
  ITEM_FONT,
  ITEM_ICON_ACTION,     /*  the same as an icon, "extra" is its name  */
  ITEM_ACTION          /*  button, "property" is an action name         */
} ItemType;

typedef struct
{
  ItemType     type;
  const gchar *property;
  const gchar *label;    /*  NULL uses the nick of the property  */
  const gchar *extra;
} OptionItem;

typedef struct
{
  const gchar      *tool;
  const OptionItem *groups[5];  /*  the last one is always NULL  */
} ToolItems;

struct _GimpToolOptionsBar
{
  GtkBox         parent_instance;

  GimpContext   *context;
  GimpUIManager *ui_manager;

  GtkWidget     *icon;
  GtkWidget     *items;

  /*  Easy Mode  */
  GtkWidget     *toggle;
  GtkWidget     *studio;
  GtkWidget     *colors;
  GtkWidget     *toggle_label;
  GtkWidget     *tool_name;
  GList         *expert_widgets;  /*  not shown then  */
  gboolean       easy;
  gboolean       in_studio;
};


/*  All that is shown in Easy Mode  */
static const gchar * const easy_properties[] =
{
  "brush-size", "stroke-width", "effect-size",
  "opacity", "exposure", "effect-strength",
  "font", "font-size", "justify", "foreground",
  "enable-fill", "fill-foreground", "enable-stroke", "stroke-foreground",
  "gradient", "gradient-type", "gradient-reverse",
  "fixed-rule-active", "fixed-rule", "straighten", "flip-type",
  "keep-original"
};


/*  Items shared by several tools  */

static const OptionItem selection_items[] =
{
  { ITEM_ICONS,     "operation",      NULL, "gimp-selection" },
  { ITEM_SEPARATOR },
  { ITEM_CHECK,     "feather",        N_("Feather:") },
  { ITEM_SPIN,      "feather-radius", "" },
  { ITEM_CHECK,     "antialias",      N_("Anti-alias") },
  { ITEM_END }
};

static const OptionItem rectangle_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_CHECK,     "fixed-rule-active", N_("Fixed:") },
  { ITEM_COMBO,     "fixed-rule",        "" },
  { ITEM_SPIN,      "width",             N_("W:") },
  { ITEM_SPIN,      "height",            N_("H:") },
  { ITEM_END }
};

static const OptionItem region_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_SPIN,      "threshold",        N_("Tolerance:") },
  { ITEM_COMBO,     "select-criterion", "" },
  { ITEM_CHECK,     "sample-merged",    N_("Sample All Layers") },
  { ITEM_END }
};

static const OptionItem brush_items[] =
{
  { ITEM_BRUSH,     "brush" },
  { ITEM_SPIN,      "brush-size",       N_("Size:") },
  { ITEM_PERCENT,   "brush-hardness",   N_("Hardness:") },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem paint_items[] =
{
  { ITEM_PAINT_MODE, "paint-mode" },
  { ITEM_PERCENT,    "opacity",         N_("Opacity:") },
  { ITEM_END }
};

static const OptionItem opacity_items[] =
{
  { ITEM_PERCENT,   "opacity",          N_("Opacity:") },
  { ITEM_END }
};

static const OptionItem smoothing_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_CHECK,     "use-smoothing",    N_("Smoothing:") },
  { ITEM_SPIN,      "smoothing-factor", "" },
  { ITEM_CHECK,     "dynamics-enabled", N_("Pen dynamics") },
  { ITEM_END }
};

static const OptionItem source_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_COMBO,     "align-mode",       N_("Aligned:") },
  { ITEM_CHECK,     "sample-merged",    N_("Sample All Layers") },
  { ITEM_END }
};

static const OptionItem transform_items[] =
{
  { ITEM_ICONS,     "type",             NULL, "gimp" },
  { ITEM_SEPARATOR },
  { ITEM_COMBO,     "direction",        N_("Direction:") },
  { ITEM_COMBO,     "interpolation",    N_("Interpolation:") },
  { ITEM_COMBO,     "clip",             N_("Clipping:") },
  { ITEM_CHECK,     "show-preview",     N_("Preview") },
  { ITEM_END }
};

static const OptionItem free_transform_items[] =
{
  { ITEM_CHECK,     "all-handles",      NULL },
  { ITEM_END }
};

static const OptionItem outline_items[] =
{
  { ITEM_CHECK,     "enable-fill",       N_("Fill:") },
  { ITEM_COLOR,     "fill-foreground",   "" },
  { ITEM_CHECK,     "enable-stroke",     N_("Stroke:") },
  { ITEM_COLOR,     "stroke-foreground", "" },
  { ITEM_SPIN,      "stroke-width",      "" },
  { ITEM_END }
};


/*  Items of a single tool  */

static const OptionItem move_items[] =
{
  { ITEM_ICONS,          "move-type",    NULL, "gimp" },
  { ITEM_SEPARATOR },
  { ITEM_CHECK_INVERTED, "move-current", N_("Auto-Select") },
  { ITEM_SEPARATOR },
  { ITEM_ICON_ACTION,   "layers-align-left", N_("Align the left edges of the selected layers, or one layer to the picture"), GIMP_ICON_GRAVITY_WEST },
  { ITEM_ICON_ACTION,   "layers-align-center", N_("Center the selected layers from left to right"), GIMP_ICON_CENTER_HORIZONTAL },
  { ITEM_ICON_ACTION,   "layers-align-right", N_("Align the right edges of the selected layers, or one layer to the picture"), GIMP_ICON_GRAVITY_EAST },
  { ITEM_ICON_ACTION,   "layers-align-top", N_("Align the top edges of the selected layers, or one layer to the picture"), GIMP_ICON_GRAVITY_NORTH },
  { ITEM_ICON_ACTION,   "layers-align-middle", N_("Center the selected layers from top to bottom"), GIMP_ICON_CENTER_VERTICAL },
  { ITEM_ICON_ACTION,   "layers-align-bottom", N_("Align the bottom edges of the selected layers, or one layer to the picture"), GIMP_ICON_GRAVITY_SOUTH },
  { ITEM_ICON_ACTION,   "layers-distribute-horizontal", N_("The same space between three or more layers, from left to right"), GIMP_ICON_EVEN_HORIZONTAL_GAP },
  { ITEM_ICON_ACTION,   "layers-distribute-vertical", N_("The same space between three or more layers, from top to bottom"), GIMP_ICON_EVEN_VERTICAL_GAP },
  { ITEM_END }
};

static const OptionItem align_items[] =
{
  { ITEM_CHECK,     "align-layers",     N_("Layers") },
  { ITEM_CHECK,     "align-paths",      N_("Paths") },
  { ITEM_SEPARATOR },
  { ITEM_COMBO,     "align-reference",  N_("Align To:") },
  { ITEM_CHECK,     "align-contents",   NULL },
  { ITEM_END }
};

static const OptionItem free_select_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_CHECK,     "snap-to-edges",    NULL },
  { ITEM_END }
};

static const OptionItem paint_select_items[] =
{
  { ITEM_ADD_SUBTRACT, "operation" },
  { ITEM_SEPARATOR },
  { ITEM_COMBO,     "mode",             "" },
  { ITEM_SPIN,      "stroke-width",     N_("Size:") },
  { ITEM_CHECK,     "sample-merged",    N_("Sample All Layers") },
  { ITEM_CHECK,     "antialias",        N_("Anti-alias") },
  { ITEM_END }
};

static const OptionItem object_select_items[] =
{
  { ITEM_ICONS,     "operation",        NULL, "gimp-selection" },
  { ITEM_SEPARATOR },
  { ITEM_CHECK,     "sample-merged",    N_("Sample All Layers") },
  { ITEM_CHECK,     "antialias",        N_("Anti-alias") },
  { ITEM_CHECK,     "best-quality",     N_("Best Quality (Slower)") },
  { ITEM_END }
};

static const OptionItem subject_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_ACTION,    "select-subject",   N_("Select Subject") },
  { ITEM_CHECK_CONFIG, "select-subject-fine", N_("Fine Detail (Slower)") },
  { ITEM_END }
};

static const OptionItem free_select_extra_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_CHECK,     "interactive",      NULL },
  { ITEM_CHECK,     "magnetic",         NULL },
  { ITEM_END }
};

static const OptionItem foreground_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_COMBO,     "draw-mode",        N_("Mode:") },
  { ITEM_SPIN,      "stroke-width",     N_("Size:") },
  { ITEM_COMBO,     "engine",           N_("Engine:") },
  { ITEM_END }
};

static const OptionItem crop_items[] =
{
  { ITEM_CHECK,     "straighten",       N_("Straighten") },
  { ITEM_SPIN,      "angle",            N_("Angle:") },
  { ITEM_CHECK,     "delete-pixels",    N_("Delete Cropped Pixels") },
  { ITEM_CHECK,     "layer-only",       NULL },
  { ITEM_CHECK,     "allow-growing",    NULL },
  { ITEM_END }
};

static const OptionItem picker_items[] =
{
  { ITEM_COMBO,     "pick-target",      N_("Target:") },
  { ITEM_SEPARATOR },
  { ITEM_CHECK,     "sample-average",   N_("Average, radius:") },
  { ITEM_SPIN,      "average-radius",   "" },
  { ITEM_CHECK,     "sample-merged",    N_("Sample All Layers") },
  { ITEM_CHECK,     "use-info-window",  NULL },
  { ITEM_END }
};

static const OptionItem measure_items[] =
{
  { ITEM_COMBO,     "orientation",      NULL },
  { ITEM_CHECK,     "use-info-window",  NULL },
  { ITEM_END }
};

static const OptionItem airbrush_items[] =
{
  { ITEM_SPIN,      "rate",             N_("Rate:") },
  { ITEM_SPIN,      "flow",             N_("Flow:") },
  { ITEM_END }
};

static const OptionItem ink_items[] =
{
  { ITEM_SPIN,      "size",             N_("Size:") },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem mybrush_items[] =
{
  { ITEM_MYBRUSH,   "mybrush" },
  { ITEM_SPIN,      "radius",           N_("Radius:") },
  { ITEM_SPIN,      "hardness",         N_("Hardness:") },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem eraser_items[] =
{
  { ITEM_CHECK,     "hard",             NULL },
  { ITEM_CHECK,     "anti-erase",       NULL },
  { ITEM_END }
};

static const OptionItem gradient_items[] =
{
  { ITEM_GRADIENT,  "gradient" },
  { ITEM_COMBO,     "gradient-type",    N_("Shape:") },
  { ITEM_CHECK,     "gradient-reverse", N_("Reverse") },
  { ITEM_CHECK,     "dither",           N_("Dither") },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem bucket_items[] =
{
  { ITEM_COMBO,     "fill-mode",        N_("Source:") },
  { ITEM_COMBO,     "fill-area",        N_("Area:") },
  { ITEM_SPIN,      "threshold",        N_("Tolerance:") },
  { ITEM_CHECK,     "antialias",        N_("Anti-alias") },
  { ITEM_CHECK,     "sample-merged",    N_("All Layers") },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem convolve_items[] =
{
  { ITEM_COMBO,     "type",             N_("Type:") },
  { ITEM_SPIN,      "rate",             N_("Strength:") },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem smudge_items[] =
{
  { ITEM_SPIN,      "rate",             N_("Strength:") },
  { ITEM_SPIN,      "flow",             N_("Flow:") },
  { ITEM_CHECK,     "sample-merged",    N_("Sample All Layers") },
  { ITEM_END }
};

static const OptionItem dodge_items[] =
{
  { ITEM_COMBO,     "type",             N_("Type:") },
  { ITEM_COMBO,     "mode",             N_("Range:") },
  { ITEM_SPIN,      "exposure",         N_("Exposure:") },
  { ITEM_END }
};

static const OptionItem spot_heal_items[] =
{
  { ITEM_CHECK,     "hard",               NULL },
  { ITEM_CHECK,     "sample-merged",      N_("Sample All Layers") },
  { ITEM_END }
};

static const OptionItem patch_items[] =
{
  { ITEM_CHECK,     "to-destination",     N_("Drag Good Pixels onto the Flaw") },
  { ITEM_PERCENT,   "adaptation",         N_("Color:") },
  { ITEM_END }
};

static const OptionItem content_move_items[] =
{
  { ITEM_CHECK,     "keep-original",      N_("Extend") },
  { ITEM_PERCENT,   "adaptation",         N_("Color:") },
  { ITEM_END }
};

static const OptionItem red_eye_items[] =
{
  { ITEM_PERCENT,   "red-threshold",      N_("Threshold:") },
  { ITEM_PERCENT,   "darken",             N_("Darken Amount:") },
  { ITEM_END }
};

static const OptionItem color_replace_items[] =
{
  { ITEM_COMBO,     "replace-mode",       N_("Mode:") },
  { ITEM_COMBO,     "sampling",           N_("Sampling:") },
  { ITEM_COMBO,     "limits",             N_("Limits:") },
  { ITEM_SPIN,      "tolerance",          N_("Tolerance:") },
  { ITEM_END }
};

static const OptionItem history_brush_items[] =
{
  { ITEM_SEPARATOR },
  { ITEM_COMBO,     "history-source",     N_("Source:") },
  { ITEM_END }
};

static const OptionItem background_eraser_items[] =
{
  { ITEM_COMBO,     "sampling",           N_("Sampling:") },
  { ITEM_COMBO,     "limits",             N_("Limits:") },
  { ITEM_SPIN,      "tolerance",          N_("Tolerance:") },
  { ITEM_CHECK,     "protect-foreground", N_("Protect Foreground Color") },
  { ITEM_END }
};

static const OptionItem magic_eraser_items[] =
{
  { ITEM_SPIN,      "threshold",          N_("Tolerance:") },
  { ITEM_CHECK,     "antialias",          N_("Anti-alias") },
  { ITEM_CHECK,     "contiguous",         N_("Contiguous") },
  { ITEM_CHECK,     "sample-merged",      N_("Sample All Layers") },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem sponge_items[] =
{
  { ITEM_COMBO,     "sponge-mode",        N_("Mode:") },
  { ITEM_SPIN,      "flow",               N_("Flow:") },
  { ITEM_CHECK,     "vibrance",           N_("Vibrance") },
  { ITEM_END }
};

static const OptionItem mixer_items[] =
{
  { ITEM_SPIN,         "wet",                N_("Wet:") },
  { ITEM_SPIN,         "load",               N_("Load:") },
  { ITEM_SPIN,         "mix",                N_("Mix:") },
  { ITEM_SPIN,         "mix-flow",           N_("Flow:") },
  { ITEM_CHECK,        "load-brush",         N_("Load Brush") },
  { ITEM_CHECK,        "clean-brush",        N_("Clean Brush") },
  { ITEM_END }
};

static const OptionItem adjustment_items[] =
{
  { ITEM_SPIN,         "exposure",           N_("Exposure:") },
  { ITEM_SPIN,         "contrast",           N_("Contrast:") },
  { ITEM_SPIN,         "saturation",         N_("Saturation:") },
  { ITEM_SPIN,         "temperature",        N_("Temperature:") },
  { ITEM_END }
};

static const OptionItem art_history_items[] =
{
  { ITEM_COMBO,        "style",              N_("Style:") },
  { ITEM_SPIN,         "area",               N_("Area:") },
  { ITEM_SPIN,         "difference",         N_("Tolerance:") },
  { ITEM_END }
};

static const OptionItem perspective_crop_items[] =
{
  { ITEM_SPIN,         "crop-width",         N_("W:") },
  { ITEM_SPIN,         "crop-height",        N_("H:") },
  { ITEM_CHECK,        "show-grid",          N_("Show Grid") },
  { ITEM_END }
};

static const OptionItem frame_items[] =
{
  { ITEM_CHECK,        "frame-ellipse",      N_("Ellipse") },
  { ITEM_CHECK,        "frame-selected-layer",N_("Frame the Selected Layer") },
  { ITEM_END }
};

static const OptionItem artboard_items[] =
{
  { ITEM_SPIN,         "artboard-width",     N_("W:") },
  { ITEM_SPIN,         "artboard-height",    N_("H:") },
  { ITEM_CHECK,        "artboard-white",     N_("White Background") },
  { ITEM_ACTION,    "image-export-artboards", N_("Export Artboards...") },
  { ITEM_END }
};

static const OptionItem slice_items[] =
{
  { ITEM_ACTION,    "image-slices-from-guides", N_("Slices from Guides") },
  { ITEM_ACTION,    "image-export-slices", N_("Export Slices...") },
  { ITEM_ACTION,    "image-clear-slices", N_("Clear") },
  { ITEM_END }
};

static const OptionItem note_items[] =
{
  { ITEM_ACTION,    "image-clear-notes", N_("Clear All") },
  { ITEM_END }
};

static const OptionItem count_items[] =
{
  { ITEM_SPIN,         "label-size",         N_("Label Size:") },
  { ITEM_ACTION,    "image-clear-counts", N_("Clear") },
  { ITEM_END }
};

static const OptionItem freeform_pen_items[] =
{
  { ITEM_SPIN,         "curve-fit",          N_("Curve Fit:") },
  { ITEM_END }
};

static const OptionItem path_items[] =
{
  { ITEM_COMBO,     "path-edit-mode",   N_("Mode:") },
  { ITEM_CHECK,     "path-polygonal",   NULL },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem text_items[] =
{
  { ITEM_FONT,      "font" },
  { ITEM_SPIN,      "font-size",        N_("Size:") },
  { ITEM_CHECK,     "antialias",        N_("Anti-alias") },
  { ITEM_SEPARATOR },
  { ITEM_ICONS,     "justify",          NULL, "format-justify" },
  { ITEM_SEPARATOR },
  { ITEM_COLOR,     "foreground",       "" },
  { ITEM_END }
};

static const OptionItem flip_items[] =
{
  { ITEM_COMBO,     "flip-type",        N_("Direction:") },
  { ITEM_COMBO,     "clip",             N_("Clipping:") },
  { ITEM_END }
};

static const OptionItem warp_items[] =
{
  { ITEM_COMBO,     "behavior",         "" },
  { ITEM_SPIN,      "effect-size",      N_("Size:") },
  { ITEM_SPIN,      "effect-hardness",  N_("Hardness:") },
  { ITEM_SPIN,      "effect-strength",  N_("Strength:") },
  { ITEM_END }
};

static const OptionItem cage_items[] =
{
  { ITEM_COMBO,     "cage-mode",        N_("Mode:") },
  { ITEM_CHECK,     "fill-plain-color", NULL },
  { ITEM_END }
};

static const OptionItem zoom_items[] =
{
  { ITEM_COMBO,     "zoom-type",        N_("Mode:") },
  { ITEM_CHECK,     "auto-resize",      N_("Resize Window to Fit") },
  { ITEM_SEPARATOR },
  { ITEM_END }
};

static const OptionItem view_items[] =
{
  { ITEM_ACTION,    "view-zoom-1-1",    N_("100%") },
  { ITEM_ACTION,    "view-zoom-fit-in", N_("Fit Screen") },
  { ITEM_ACTION,    "view-zoom-fill",   N_("Fill Screen") },
  { ITEM_END }
};


static const ToolItems tool_items[] =
{
  { "gimp-move-tool",              { move_items } },
  { "gimp-align-tool",             { align_items } },
  { "gimp-rect-select-tool",       { selection_items, rectangle_items } },
  { "gimp-ellipse-select-tool",    { selection_items, rectangle_items } },
  { "gimp-free-select-tool",       { selection_items, free_select_items } },
  { "gimp-iscissors-tool",         { selection_items, free_select_extra_items } },
  { "gimp-foreground-select-tool", { selection_items, foreground_items } },
  { "gimp-object-select-tool",     { object_select_items, subject_items } },
  { "gimp-paint-select-tool",      { paint_select_items, subject_items } },
  { "gimp-fuzzy-select-tool",      { selection_items, region_items, subject_items } },
  { "gimp-by-color-select-tool",   { selection_items, region_items } },
  { "gimp-crop-tool",              { crop_items, rectangle_items } },
  { "gimp-color-picker-tool",      { picker_items } },
  { "gimp-measure-tool",           { measure_items } },
  { "gimp-heal-tool",              { brush_items, paint_items, source_items } },
  { "gimp-paintbrush-tool",        { brush_items, paint_items, smoothing_items } },
  { "gimp-pencil-tool",            { brush_items, paint_items, smoothing_items } },
  { "gimp-airbrush-tool",          { brush_items, paint_items, airbrush_items } },
  { "gimp-ink-tool",               { ink_items, paint_items } },
  { "gimp-mypaint-brush-tool",     { mybrush_items, opacity_items } },
  { "gimp-clone-tool",             { brush_items, paint_items, source_items } },
  { "gimp-perspective-clone-tool", { brush_items, paint_items, source_items } },
  { "gimp-eraser-tool",            { brush_items, opacity_items, eraser_items } },
  { "gimp-gradient-tool",          { gradient_items, paint_items } },
  { "gimp-bucket-fill-tool",       { bucket_items, paint_items } },
  { "gimp-convolve-tool",          { brush_items, convolve_items, opacity_items } },
  { "gimp-smudge-tool",            { brush_items, smudge_items } },
  { "gimp-dodge-burn-tool",        { brush_items, dodge_items } },
  { "gimp-sponge-tool",            { brush_items, sponge_items } },
  { "gimp-spot-heal-tool",         { brush_items, spot_heal_items } },
  { "gimp-remove-tool",            { brush_items, spot_heal_items } },
  { "gimp-patch-tool",             { patch_items } },
  { "gimp-content-move-tool",      { content_move_items } },
  { "gimp-red-eye-tool",           { red_eye_items } },
  { "gimp-color-replace-tool",     { brush_items, color_replace_items } },
  { "gimp-history-brush-tool",     { brush_items, opacity_items, history_brush_items } },
  { "gimp-background-eraser-tool", { brush_items, background_eraser_items } },
  { "gimp-magic-eraser-tool",      { magic_eraser_items, opacity_items } },
  { "gimp-mixer-brush-tool",     { brush_items, mixer_items } },
  { "gimp-adjustment-brush-tool",{ brush_items, opacity_items, adjustment_items } },
  { "gimp-art-history-tool",     { brush_items, opacity_items, history_brush_items, art_history_items } },
  { "gimp-row-select-tool",      { selection_items } },
  { "gimp-column-select-tool",   { selection_items } },
  { "gimp-perspective-crop-tool",{ perspective_crop_items } },
  { "gimp-frame-tool",           { frame_items } },
  { "gimp-artboard-tool",        { artboard_items } },
  { "gimp-count-tool",           { count_items } },
  { "gimp-slice-tool",             { slice_items } },
  { "gimp-note-tool",              { note_items } },
  { "gimp-freeform-pen-tool",    { freeform_pen_items } },
  { "gimp-vertical-text-tool",   { text_items } },
  { "gimp-text-mask-tool",       { text_items } },
  { "gimp-vertical-text-mask-tool",{ text_items } },
  { "gimp-path-tool",              { path_items, outline_items } },
  { "gimp-shape-tool",             { outline_items } },
  { "gimp-text-tool",              { text_items } },
  { "gimp-unified-transform-tool", { transform_items, free_transform_items } },
  { "gimp-scale-tool",             { transform_items } },
  { "gimp-rotate-tool",            { transform_items } },
  { "gimp-shear-tool",             { transform_items } },
  { "gimp-perspective-tool",       { transform_items } },
  { "gimp-transform-3d-tool",      { transform_items } },
  { "gimp-handle-transform-tool",  { transform_items } },
  { "gimp-flip-tool",              { flip_items } },
  { "gimp-warp-tool",              { warp_items } },
  { "gimp-cage-tool",              { cage_items } },
  { "gimp-hand-tool",              { view_items } },
  { "gimp-zoom-tool",              { zoom_items, view_items } }
};


static void        gimp_tool_options_bar_constructed  (GObject            *object);
static void        gimp_tool_options_bar_dispose      (GObject            *object);

static GtkWidget * gimp_tool_options_bar_add_button   (GimpToolOptionsBar *bar,
                                                       const gchar        *icon_name,
                                                       const gchar        *tooltip,
                                                       const gchar        *action,
                                                       GtkPackType         pack_type);
static void        gimp_tool_options_bar_activate     (GtkWidget          *button,
                                                       GimpToolOptionsBar *bar);
static void        gimp_tool_options_bar_open_studio  (GtkWidget          *button,
                                                       GimpToolOptionsBar *bar);
static void        gimp_tool_options_bar_toggle_easy  (GtkWidget          *button,
                                                       GimpToolOptionsBar *bar);
static void        gimp_tool_options_bar_tool_changed (GimpContext        *context,
                                                       GimpToolInfo       *tool_info,
                                                       GimpToolOptionsBar *bar);
static void        gimp_tool_options_bar_add_item     (GimpToolOptionsBar *bar,
                                                       GObject            *options,
                                                       const OptionItem   *item);


G_DEFINE_FINAL_TYPE (GimpToolOptionsBar, gimp_tool_options_bar, GTK_TYPE_BOX)

#define parent_class gimp_tool_options_bar_parent_class


static void
gimp_tool_options_bar_class_init (GimpToolOptionsBarClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->constructed = gimp_tool_options_bar_constructed;
  object_class->dispose     = gimp_tool_options_bar_dispose;

  gtk_widget_class_set_css_name (GTK_WIDGET_CLASS (klass),
                                 "GimpToolOptionsBar");
}

static void
gimp_tool_options_bar_init (GimpToolOptionsBar *bar)
{
}

static void
gimp_tool_options_bar_constructed (GObject *object)
{
  GimpToolOptionsBar *bar = GIMP_TOOL_OPTIONS_BAR (object);
  GtkWidget          *separator;
  GtkWidget          *scrolled;
  GtkWidget          *button;
  GtkWidget          *box;

  G_OBJECT_CLASS (parent_class)->constructed (object);

  gtk_box_set_spacing (GTK_BOX (bar), 6);

  button = gimp_tool_options_bar_add_button (bar, "go-home",
                                             _("Welcome screen"),
                                             "dialogs-welcome", GTK_PACK_START);
  bar->expert_widgets = g_list_prepend (bar->expert_widgets, button);

  separator = gtk_separator_new (GTK_ORIENTATION_VERTICAL);
  bar->expert_widgets = g_list_prepend (bar->expert_widgets, separator);
  gtk_box_pack_start (GTK_BOX (bar), separator, FALSE, FALSE, 0);
  gtk_widget_set_visible (separator, TRUE);

  bar->icon = gtk_image_new ();
  gtk_style_context_add_class (gtk_widget_get_style_context (bar->icon),
                               "active-tool");
  gtk_box_pack_start (GTK_BOX (bar), bar->icon, FALSE, FALSE, 4);
  gtk_widget_set_visible (bar->icon, TRUE);

  bar->tool_name = gtk_label_new (NULL);
  gtk_style_context_add_class (gtk_widget_get_style_context (bar->tool_name),
                               "tool-name");
  gtk_box_pack_start (GTK_BOX (bar), bar->tool_name, FALSE, FALSE, 0);

  button = gimp_tool_options_bar_add_button (bar, GIMP_ICON_EDIT_FIND,
                                             _("Search all actions"),
                                             "dialogs-action-search",
                                             GTK_PACK_END);
  bar->expert_widgets = g_list_prepend (bar->expert_widgets, button);

  button = gimp_tool_options_bar_add_button (bar, GIMP_ICON_DIALOG_TOOL_OPTIONS,
                                             _("Show all options of this tool"),
                                             "dialogs-tool-options",
                                             GTK_PACK_END);
  bar->expert_widgets = g_list_prepend (bar->expert_widgets, button);

  /*  Always at the same place, to go there and back  */
  bar->toggle = gtk_button_new ();
  gtk_widget_set_can_focus (bar->toggle, FALSE);
  gtk_widget_set_valign (bar->toggle, GTK_ALIGN_CENTER);
  gtk_style_context_add_class (gtk_widget_get_style_context (bar->toggle),
                               "easy-mode");
  g_signal_connect (bar->toggle, "clicked",
                    G_CALLBACK (gimp_tool_options_bar_toggle_easy),
                    bar);
  gtk_box_pack_end (GTK_BOX (bar), bar->toggle, FALSE, FALSE, 6);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_container_add (GTK_CONTAINER (bar->toggle), box);
  gtk_box_pack_start (GTK_BOX (box),
                      gtk_image_new_from_icon_name (GIMP_ICON_WILBER,
                                                    GTK_ICON_SIZE_MENU),
                      FALSE, FALSE, 0);
  bar->toggle_label = gtk_label_new (NULL);
  gtk_box_pack_start (GTK_BOX (box), bar->toggle_label, FALSE, FALSE, 0);
  gtk_widget_show_all (bar->toggle);

  bar->studio = gtk_button_new_with_label (_("Studio"));
  gtk_widget_set_can_focus (bar->studio, FALSE);
  gtk_widget_set_valign (bar->studio, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text (bar->studio,
                               _("A layout for designs, with templates, text "
                                 "and pictures on a page. Your picture stays "
                                 "as it is, and you can come back at any "
                                 "time"));
  gtk_style_context_add_class (gtk_widget_get_style_context (bar->studio),
                               "easy-mode");
  g_signal_connect (bar->studio, "clicked",
                    G_CALLBACK (gimp_tool_options_bar_open_studio),
                    bar);
  gtk_box_pack_end (GTK_BOX (bar), bar->studio, FALSE, FALSE, 0);
  gtk_widget_set_visible (bar->studio, TRUE);

  bar->colors = gtk_menu_button_new ();
  gtk_widget_set_can_focus (bar->colors, FALSE);
  gtk_widget_set_valign (bar->colors, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text (bar->colors, _("Another layout, or other colors"));
  atk_object_set_name (gtk_widget_get_accessible (bar->colors),
                       _("Layout and colors"));
  gtk_button_set_relief (GTK_BUTTON (bar->colors), GTK_RELIEF_NONE);
  gtk_container_add (GTK_CONTAINER (bar->colors),
                     gtk_image_new_from_icon_name ("gimp-palette",
                                                   GTK_ICON_SIZE_MENU));
  gtk_box_pack_end (GTK_BOX (bar), bar->colors, FALSE, FALSE, 6);
  gtk_widget_show_all (bar->colors);

  /*  Let the window shrink below the width of the options  */
  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
  gtk_box_pack_start (GTK_BOX (bar), scrolled, TRUE, TRUE, 0);
  gtk_widget_set_visible (scrolled, TRUE);

  bar->items = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_container_add (GTK_CONTAINER (scrolled), bar->items);
  gtk_widget_set_visible (bar->items, TRUE);
}

static void
gimp_tool_options_bar_dispose (GObject *object)
{
  GimpToolOptionsBar *bar = GIMP_TOOL_OPTIONS_BAR (object);

  if (bar->context)
    g_signal_handlers_disconnect_by_data (bar->context, bar);

  g_clear_object (&bar->context);
  g_clear_pointer (&bar->expert_widgets, g_list_free);
  g_clear_weak_pointer (&bar->ui_manager);

  G_OBJECT_CLASS (parent_class)->dispose (object);
}


/*  public functions  */

GtkWidget *
gimp_tool_options_bar_new (GimpContext   *context,
                           GimpUIManager *ui_manager)
{
  GimpToolOptionsBar *bar;
  GtkWidget          *popover;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (GIMP_IS_UI_MANAGER (ui_manager), NULL);

  bar = g_object_new (GIMP_TYPE_TOOL_OPTIONS_BAR, NULL);

  bar->context = g_object_ref (context);
  g_set_weak_pointer (&bar->ui_manager, ui_manager);

  popover = gtk_popover_new (bar->colors);
  gtk_style_context_add_class (gtk_widget_get_style_context (popover),
                               "studio-popover");
  gtk_container_add (GTK_CONTAINER (popover),
                     gimp_layout_chooser_new (bar->context->gimp, FALSE));
  gtk_menu_button_set_popover (GTK_MENU_BUTTON (bar->colors), popover);
  gtk_box_pack_end (GTK_BOX (bar), gimp_ai_chat_button_new (context->gimp),
                    FALSE, FALSE, 0);

  /*  it would be above what was just opened  */
  g_object_bind_property (bar->colors, "active",
                          bar->colors, "has-tooltip",
                          G_BINDING_INVERT_BOOLEAN);

  /*  The tool options manager connects the options to the user context
   *  in its own handler, so run after it.
   */
  g_signal_connect_after (context, "tool-changed",
                          G_CALLBACK (gimp_tool_options_bar_tool_changed),
                          bar);

  gimp_tool_options_bar_set_easy (bar, FALSE);

  return GTK_WIDGET (bar);
}

/**
 * gimp_tool_options_bar_set_easy:
 * @bar:  the bar
 * @easy: whether Easy Mode is on
 *
 * In Easy Mode, the name of the tool and its few most important options are
 * shown, as sliders.
 **/
void
gimp_tool_options_bar_set_easy (GimpToolOptionsBar *bar,
                                gboolean            easy)
{
  GList *list;

  g_return_if_fail (GIMP_IS_TOOL_OPTIONS_BAR (bar));

  bar->easy = easy;

  for (list = bar->expert_widgets; list; list = g_list_next (list))
    gtk_widget_set_visible (list->data, ! easy);

  gtk_widget_set_visible (bar->tool_name, easy);

  gtk_label_set_text (GTK_LABEL (bar->toggle_label),
                      easy ? _("Classic Layout") : _("Easy Mode"));
  gtk_widget_set_tooltip_text (bar->toggle,
                               easy ?
                               _("Back to all menus, tools and panels. Your "
                                 "picture stays as it is") :
                               _("A simple layout with the everyday jobs in "
                                 "plain words. Your picture stays as it is, "
                                 "and you can come back at any time"));

  gimp_tool_options_bar_tool_changed (bar->context,
                                      gimp_context_get_tool (bar->context),
                                      bar);
}

/*  The name of a font can be read, there is enough space for it  */
void
gimp_tool_options_bar_widen_entry (GtkWidget *widget,
                                   gpointer   data)
{
  if (GTK_IS_ENTRY (widget))
    gtk_entry_set_width_chars (GTK_ENTRY (widget), 16);
  else if (GTK_IS_CONTAINER (widget))
    gtk_container_foreach (GTK_CONTAINER (widget),
                           gimp_tool_options_bar_widen_entry, data);
}

void
gimp_tool_options_bar_set_studio (GimpToolOptionsBar *bar)
{
  g_return_if_fail (GIMP_IS_TOOL_OPTIONS_BAR (bar));

  gimp_tool_options_bar_set_easy (bar, TRUE);

  gtk_widget_set_no_show_all (GTK_WIDGET (bar), TRUE);
  gtk_widget_set_visible (GTK_WIDGET (bar), TRUE);
  gtk_widget_set_visible (bar->toggle, FALSE);
  gtk_widget_set_visible (bar->studio, FALSE);
  gtk_widget_set_visible (bar->colors, FALSE);
  gtk_widget_set_visible (bar->tool_name, FALSE);
  bar->in_studio = TRUE;

  /*  it is in the middle, and as wide as it has to be  */
  g_object_set (gtk_widget_get_ancestor (bar->items, GTK_TYPE_SCROLLED_WINDOW),
                "propagate-natural-width", TRUE,
                NULL);
}


/*  private functions  */

static GtkWidget *
gimp_tool_options_bar_add_button (GimpToolOptionsBar *bar,
                                  const gchar        *icon_name,
                                  const gchar        *tooltip,
                                  const gchar        *action,
                                  GtkPackType         pack_type)
{
  GtkWidget *button;

  button = gtk_button_new_from_icon_name (icon_name, GTK_ICON_SIZE_MENU);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gimp_help_set_help_data (button, tooltip, NULL);
  g_object_set_data (G_OBJECT (button), "gimp-action", (gpointer) action);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (gimp_tool_options_bar_activate),
                    bar);

  if (pack_type == GTK_PACK_START)
    gtk_box_pack_start (GTK_BOX (bar), button, FALSE, FALSE, 0);
  else
    gtk_box_pack_end (GTK_BOX (bar), button, FALSE, FALSE, 0);

  gtk_widget_set_visible (button, TRUE);

  return button;
}

static void
gimp_tool_options_bar_activate (GtkWidget          *button,
                                GimpToolOptionsBar *bar)
{
  const gchar *action = g_object_get_data (G_OBJECT (button), "gimp-action");

  if (bar->ui_manager)
    gimp_ui_manager_activate_action (bar->ui_manager,
                                     g_str_has_prefix (action, "view-")   ? "view"   :
                                     g_str_has_prefix (action, "image-")  ? "image"  :
                                     g_str_has_prefix (action, "select-") ? "select" :
                                     g_str_has_prefix (action, "layers-") ? "layers" :
                                                                            "dialogs",
                                     action);
}

static void
gimp_tool_options_bar_toggle_easy (GtkWidget          *button,
                                   GimpToolOptionsBar *bar)
{
  gimp_gui_config_set_layout (GIMP_GUI_CONFIG (bar->context->gimp->config),
                              bar->easy ? GIMP_LAYOUT_CLASSIC : GIMP_LAYOUT_EASY);
}

static void
gimp_tool_options_bar_open_studio (GtkWidget          *button,
                                   GimpToolOptionsBar *bar)
{
  gimp_gui_config_set_layout (GIMP_GUI_CONFIG (bar->context->gimp->config),
                              GIMP_LAYOUT_STUDIO);
}

static gboolean
gimp_tool_options_bar_is_easy (const OptionItem *item)
{
  gint i;

  /*  "Select Subject" and the like are easy  */
  if (item->type == ITEM_ACTION || item->type == ITEM_SEPARATOR)
    return TRUE;

  for (i = 0; i < G_N_ELEMENTS (easy_properties); i++)
    if (! strcmp (item->property, easy_properties[i]))
      return TRUE;

  return FALSE;
}

/*  A slider with its name inside, instead of a field for numbers  */
static GtkWidget *
gimp_tool_options_bar_slider (GObject          *options,
                              const OptionItem *item,
                              GParamSpec       *pspec,
                              const gchar      *text)
{
  GtkWidget *scale;
  gchar     *label;
  gint       length;

  if (item->type == ITEM_PERCENT)
    {
      scale = gimp_prop_spin_scale_new (options, item->property, 0.01, 0.1, 0);
      gimp_prop_widget_set_factor (scale, 100.0, 1.0, 10.0, 0);
    }
  else
    {
      scale = gimp_prop_spin_scale_new (options, item->property, 1.0, 10.0, 0);

      /*  the useful sizes, larger ones can still be typed  */
      if ((G_IS_PARAM_SPEC_DOUBLE (pspec) &&
           G_PARAM_SPEC_DOUBLE (pspec)->maximum > 1000.0) ||
          (G_IS_PARAM_SPEC_INT (pspec) &&
           G_PARAM_SPEC_INT (pspec)->maximum > 1000))
        {
          gimp_spin_scale_set_scale_limits (GIMP_SPIN_SCALE (scale),
                                            1.0, 1000.0);
          gimp_spin_scale_set_gamma (GIMP_SPIN_SCALE (scale), 1.7);
        }
    }

  /*  the full layout shows this one without a name, next to its checkbox  */
  label  = g_strdup (*text ? text : _("Line width"));
  length = strlen (label);
  if (length > 0 && label[length - 1] == ':')
    label[length - 1] = '\0';

  gimp_spin_scale_set_label (GIMP_SPIN_SCALE (scale), label);
  gtk_widget_set_size_request (scale, 180, -1);
  g_free (label);

  return scale;
}

static void
gimp_tool_options_bar_tool_changed (GimpContext        *context,
                                    GimpToolInfo       *tool_info,
                                    GimpToolOptionsBar *bar)
{
  const gchar *name;

  gtk_container_foreach (GTK_CONTAINER (bar->items),
                         (GtkCallback) gtk_widget_destroy, NULL);

  if (! tool_info || ! tool_info->tool_options)
    {
      gtk_image_clear (GTK_IMAGE (bar->icon));
      gtk_label_set_text (GTK_LABEL (bar->tool_name), NULL);
      return;
    }

  gtk_image_set_from_icon_name (GTK_IMAGE (bar->icon),
                                gimp_viewable_get_icon_name (GIMP_VIEWABLE (tool_info)),
                                GTK_ICON_SIZE_LARGE_TOOLBAR);
  gimp_help_set_help_data (bar->icon, tool_info->tooltip, NULL);
  gtk_label_set_text (GTK_LABEL (bar->tool_name), tool_info->label);

  name = gimp_object_get_name (tool_info);

  for (gint i = 0; i < G_N_ELEMENTS (tool_items); i++)
    {
      if (strcmp (tool_items[i].tool, name))
        continue;

      for (gint g = 0; tool_items[i].groups[g]; g++)
        {
          const OptionItem *item = tool_items[i].groups[g];

          for (; item->type != ITEM_END; item++)
            if (! bar->easy || gimp_tool_options_bar_is_easy (item))
              gimp_tool_options_bar_add_item (bar,
                                              G_OBJECT (tool_info->tool_options),
                                              item);
        }
    }
}

static void
hide_all_but_first (GtkWidget *box)
{
  GList *children = gtk_container_get_children (GTK_CONTAINER (box));

  for (GList *iter = children ? children->next : NULL; iter; iter = iter->next)
    gtk_widget_set_visible (iter->data, FALSE);

  g_list_free (children);
}

static void
gimp_tool_options_bar_add_item (GimpToolOptionsBar *bar,
                                GObject            *options,
                                const OptionItem   *item)
{
  GtkWidget   *widget  = NULL;
  GParamSpec  *pspec   = NULL;
  const gchar *text    = NULL;
  gboolean     labeled = FALSE;

  if (item->type == ITEM_CHECK_CONFIG)
    options = G_OBJECT (bar->context->gimp->config);

  if (item->type != ITEM_SEPARATOR && item->type != ITEM_ACTION &&
      item->type != ITEM_ICON_ACTION)
    {
      pspec = g_object_class_find_property (G_OBJECT_GET_CLASS (options),
                                            item->property);

      /*  Not every tool of a family has all properties  */
      if (! pspec)
        return;

      text = item->label ? item->label : g_param_spec_get_nick (pspec);
      if (item->label && *item->label)
        text = gettext (item->label);
    }

  switch (item->type)
    {
    case ITEM_END:
      return;

    case ITEM_SEPARATOR:
      widget = gtk_separator_new (GTK_ORIENTATION_VERTICAL);
      break;

    case ITEM_CHECK:
    case ITEM_CHECK_CONFIG:
      widget = gimp_prop_check_button_new (options, item->property, text);
      break;

    case ITEM_CHECK_INVERTED:
      widget = gtk_check_button_new_with_mnemonic (text);
      g_object_bind_property (options, item->property,
                              widget,  "active",
                              G_BINDING_BIDIRECTIONAL |
                              G_BINDING_SYNC_CREATE   |
                              G_BINDING_INVERT_BOOLEAN);
      break;

    case ITEM_ICONS:
      widget = gimp_prop_enum_icon_box_new (options, item->property,
                                            item->extra, 0, 0);
      break;

    case ITEM_ADD_SUBTRACT:
      widget = gimp_prop_enum_icon_box_new (options, item->property,
                                            "gimp-selection",
                                            GIMP_CHANNEL_OP_ADD,
                                            GIMP_CHANNEL_OP_SUBTRACT);
      break;

    case ITEM_COMBO:
      widget  = gimp_prop_enum_combo_box_new (options, item->property, 0, 0);
      labeled = TRUE;
      break;

    case ITEM_SPIN:
      if (bar->easy)
        {
          widget = gimp_tool_options_bar_slider (options, item, pspec, text);
          break;
        }

      widget  = gimp_prop_spin_button_new (options, item->property,
                                           1.0, 10.0,
                                           G_IS_PARAM_SPEC_INT (pspec) ? 0 : 1);
      labeled = TRUE;
      break;

    case ITEM_PERCENT:
      if (bar->easy)
        {
          widget = gimp_tool_options_bar_slider (options, item, pspec, text);
          break;
        }

      widget  = gimp_prop_spin_button_new (options, item->property,
                                           0.01, 0.1, 0);
      gimp_prop_widget_set_factor (widget, 100.0, 1.0, 10.0, 0);
      labeled = TRUE;
      break;

    case ITEM_COLOR:
      widget = gimp_prop_color_button_new (options, item->property, text,
                                           TRUE, 36, 18,
                                           GIMP_COLOR_AREA_FLAT);
      gimp_color_panel_set_context (GIMP_COLOR_PANEL (widget),
                                    GIMP_CONTEXT (options));
      break;

    case ITEM_PAINT_MODE:
      widget = gimp_prop_layer_mode_box_new (options, item->property,
                                             GIMP_LAYER_MODE_CONTEXT_PAINT);
      gimp_layer_mode_box_set_label (GIMP_LAYER_MODE_BOX (widget), _("Mode"));
      break;

    case ITEM_BRUSH:
      widget = gimp_prop_brush_box_new (NULL, GIMP_CONTEXT (options), NULL, 2,
                                        "brush-view-type", "brush-view-size",
                                        NULL, NULL);
      hide_all_but_first (widget);
      break;

    case ITEM_MYBRUSH:
      widget = gimp_mybrush_box_new (NULL, GIMP_CONTEXT (options), NULL, 2);
      hide_all_but_first (widget);
      break;

    case ITEM_GRADIENT:
      widget = gimp_prop_gradient_box_new (NULL, GIMP_CONTEXT (options), NULL, 2,
                                           "gradient-view-type",
                                           "gradient-view-size",
                                           NULL, NULL, NULL, NULL);
      hide_all_but_first (widget);
      break;

    case ITEM_FONT:
      widget = gimp_prop_font_box_new (NULL, GIMP_CONTEXT (options), NULL, 2,
                                       "font-view-type", "font-view-size");
      if (bar->in_studio)
        gimp_tool_options_bar_widen_entry (widget, NULL);
      break;

    case ITEM_ICON_ACTION:
      widget = gtk_button_new_from_icon_name (item->extra, GTK_ICON_SIZE_MENU);
      gtk_button_set_relief (GTK_BUTTON (widget), GTK_RELIEF_NONE);
      gtk_widget_set_can_focus (widget, FALSE);
      gimp_help_set_help_data (widget, gettext (item->label), NULL);
      g_object_set_data (G_OBJECT (widget), "gimp-action",
                         (gpointer) item->property);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (gimp_tool_options_bar_activate),
                        bar);
      break;

    case ITEM_ACTION:
      widget = gtk_button_new_with_label (gettext (item->label));
      gtk_widget_set_can_focus (widget, FALSE);
      g_object_set_data (G_OBJECT (widget), "gimp-action",
                         (gpointer) item->property);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (gimp_tool_options_bar_activate),
                        bar);
      break;
    }

  if (labeled && *text)
    {
      GtkWidget *label = gtk_label_new_with_mnemonic (text);

      gtk_label_set_mnemonic_widget (GTK_LABEL (label), widget);
      gtk_box_pack_start (GTK_BOX (bar->items), label, FALSE, FALSE, 0);
      gtk_widget_set_visible (label, TRUE);
    }

  gtk_widget_set_valign (widget,
                         item->type == ITEM_SEPARATOR ?
                         GTK_ALIGN_FILL : GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (bar->items), widget, FALSE, FALSE, 0);
  gtk_widget_set_visible (widget, TRUE);
}
