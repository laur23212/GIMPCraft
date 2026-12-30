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

#include "libgimpwidgets/gimpwidgets.h"

#include "actions-types.h"

#include "operations/layer-modes/gimp-layer-modes.h"

#include "core/gimpchannel.h"
#include "core/gimpgrouplayer.h"
#include "core/gimpimage.h"
#include "core/gimpimage-pro-jobs.h"
#include "core/gimplayer.h"
#include "core/gimplayer-floating-selection.h"
#include "core/gimplinklayer.h"

#include "text/gimptextlayer.h"

#include "path/gimpvectorlayer.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpactiongroup.h"
#include "widgets/gimpwidgets-utils.h"

#include "actions.h"
#include "image-commands.h"
#include "items-actions.h"
#include "layers-actions.h"
#include "layers-commands.h"
#include "layers-design-commands.h"

#include "gimp-intl.h"


static const GimpActionEntry layers_actions[] =
{
  { "layers-edit", GIMP_ICON_EDIT,
    NC_("layers-action", "Default Edit Action"), NULL, { NULL },
    NC_("layers-action", "Activate the default edit action for this type of layer"),
    layers_edit_cmd_callback,
    GIMP_HELP_LAYER_EDIT },

  { "layers-edit-text", GIMP_ICON_EDIT,
    NC_("layers-action", "Edit Te_xt on Canvas"), NULL, { NULL },
    NC_("layers-action", "Edit this text layer content on canvas"),
    layers_edit_text_cmd_callback,
    GIMP_HELP_LAYER_EDIT },

  { "layers-edit-vector", GIMP_ICON_TOOL_PATH,
    NC_("layers-action", "Edit Vector on Canvas"), NULL, { NULL },
    NC_("layers-action", "Activate the path tool on this vector layer"),
    layers_edit_vector_cmd_callback,
    GIMP_HELP_TOOL_PATH },

  { "layers-edit-attributes", GIMP_ICON_EDIT,
    NC_("layers-action", "_Edit Layer Attributes..."), NULL, { NULL },
    NC_("layers-action", "Edit the layer's name"),
    layers_edit_attributes_cmd_callback,
    GIMP_HELP_LAYER_EDIT },

  { "layers-new", GIMP_ICON_DOCUMENT_NEW,
    NC_("layers-action", "_New Layer..."), NULL, { "<primary><shift>N", NULL },
    NC_("layers-action", "Create a new layer and add it to the image"),
    layers_new_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-new-last-values", GIMP_ICON_DOCUMENT_NEW,
    NC_("layers-action", "_New Layer"), NULL, { "<primary><alt><shift>N", NULL },
    NC_("layers-action", "Create new layers with last used values"),
    layers_new_last_vals_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-new-from-visible", NULL,
    NC_("layers-action", "New from _Visible"), NULL, { "<primary><alt><shift>E", NULL },
    NC_("layers-action",
        "Create a new layer from what is visible in this image"),
    layers_new_from_visible_cmd_callback,
    GIMP_HELP_LAYER_NEW_FROM_VISIBLE },

  { "layers-new-group", GIMP_ICON_FOLDER_NEW,
    NC_("layers-action", "New _Group"), NULL, { NULL },
    NC_("layers-action", "Create a new layer group and add it to the image"),
    layers_new_group_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-group", GIMP_ICON_FOLDER_NEW,
    NC_("layers-action", "_Group Layers"), NULL, { "<primary>G", NULL },
    NC_("layers-action", "Put the selected layers in a new layer group"),
    layers_group_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-style-copy", NULL,
    NC_("layers-action", "Cop_y Layer Style"), NULL, { NULL },
    NC_("layers-action", "Copy the shadow, stroke and other effects of the layer style"),
    layers_style_copy_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-style-paste", NULL,
    NC_("layers-action", "_Paste Layer Style"), NULL, { NULL },
    NC_("layers-action", "Give the copied layer style to all selected layers"),
    layers_style_paste_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-style-clear", NULL,
    NC_("layers-action", "Cl_ear Layer Style"), NULL, { NULL },
    NC_("layers-action", "Remove the layer style from the selected layers"),
    layers_style_clear_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-text-replace", NULL,
    NC_("layers-action", "_Find and Replace Text..."), NULL, { NULL },
    NC_("layers-action", "Replace words in all texts of the picture"),
    layers_text_replace_cmd_callback,
    GIMP_HELP_TOOL_TEXT },

  { "layers-ungroup", NULL,
    NC_("layers-action", "_Ungroup Layers"), NULL, { "<primary><shift>G", NULL },
    NC_("layers-action", "Take the layers out of the selected layer groups"),
    layers_ungroup_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-select-all", NULL,
    NC_("layers-action", "Select A_ll Layers"), NULL, { "<primary><alt>A", NULL },
    NC_("layers-action", "Choose all layers at once"),
    layers_select_all_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-activate", GIMP_ICON_EDIT,
    NC_("layers-action", "Edit or _Style Layer"), NULL, { NULL },
    NC_("layers-action",
        "Edit the text or the adjustment, or open the style of the layer"),
    layers_activate_cmd_callback,
    GIMP_HELP_LAYER_EDIT },

  { "layers-via-copy", GIMP_ICON_OBJECT_DUPLICATE,
    NC_("layers-action", "Layer via _Copy"), NULL, { "<primary>J", NULL },
    NC_("layers-action",
        "Copy what is selected to a new layer, or the whole layers if nothing is"),
    layers_via_copy_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-via-cut", GIMP_ICON_EDIT_CUT,
    NC_("layers-action", "Layer via Cu_t"), NULL, { "<primary><shift>J", NULL },
    NC_("layers-action", "Move what is selected to a new layer"),
    layers_via_cut_cmd_callback,
    GIMP_HELP_LAYER_NEW },

  { "layers-clipping-mask", GIMP_ICON_GO_DOWN,
    NC_("layers-action", "Create or Release Clippin_g Mask"), NULL,
    { "<primary><alt>G", NULL },
    NC_("layers-action",
        "Show the selected layers only where the layer below them is"),
    layers_clipping_mask_cmd_callback,
    GIMP_HELP_LAYER_CLIPPING_MASK },

  { "layers-separate-frequencies", GIMP_ICON_TOOL_HEAL,
    NC_("layers-action", "_Frequency Separation..."), NULL, { NULL },
    NC_("layers-action",
        "Split the layer in texture and color, to retouch one without the other"),
    layers_separate_frequencies_cmd_callback,
    GIMP_HELP_LAYER_RETOUCH_SETUP },

  { "layers-dodge-burn", GIMP_ICON_TOOL_DODGE,
    NC_("layers-action", "_Dodge & Burn Layer"), NULL, { NULL },
    NC_("layers-action",
        "Add a gray layer: paint on it with white to lighten, with black to darken"),
    layers_dodge_burn_cmd_callback,
    GIMP_HELP_LAYER_RETOUCH_SETUP },

  { "layers-luminosity-masks", GIMP_ICON_CHANNEL,
    NC_("layers-action", "_Luminosity Masks"), NULL, { NULL },
    NC_("layers-action",
        "Save selections of the lights, the midtones and the darks as channels"),
    layers_luminosity_masks_cmd_callback,
    GIMP_HELP_LAYER_RETOUCH_SETUP },

  { "layers-make-editable", GIMP_ICON_TOOL_TEXT,
    NC_("layers-action", "Make Picture _Editable"), NULL, { NULL },
    NC_("layers-action",
        "Turn the texts of a flat picture into real texts, and its elements into layers"),
    layers_make_editable_cmd_callback,
    GIMP_HELP_LAYER_MAKE_EDITABLE },

  { "layers-reimagine", "gimp-reimagine",
    NC_("layers-action", "AI Rei_magine..."), NULL, { NULL },
    NC_("layers-action",
        "Let an AI on this computer draw a layer again, in another style or from a description"),
    layers_reimagine_cmd_callback,
    GIMP_HELP_LAYER_REIMAGINE },

  { "layers-comps", GIMP_ICON_DIALOG_LAYERS,
    NC_("layers-action", "Layer Com_ps..."), NULL, { NULL },
    NC_("layers-action",
        "Keep several versions of a design in one image"),
    layers_comps_cmd_callback,
    GIMP_HELP_LAYER_COMPS },

  { "layers-duplicate", GIMP_ICON_OBJECT_DUPLICATE,
    NC_("layers-action", "D_uplicate Layers"), NULL, { NULL },
    NC_("layers-action",
        "Create duplicates of selected layers and add them to the image"),
    layers_duplicate_cmd_callback,
    GIMP_HELP_LAYER_DUPLICATE },

  { "layers-delete", GIMP_ICON_EDIT_DELETE,
    NC_("layers-action", "_Delete Layers"), NULL, { NULL },
    NC_("layers-action", "Delete selected layers"),
    layers_delete_cmd_callback,
    GIMP_HELP_LAYER_DELETE },

  { "layers-raise", GIMP_ICON_GO_UP,
    NC_("layers-action", "_Raise Layers"), NULL, { "<primary>bracketright", NULL },
    NC_("layers-action", "Raise the selected layers one step in the layer stack"),
    layers_raise_cmd_callback,
    GIMP_HELP_LAYER_RAISE },

  { "layers-raise-to-top", GIMP_ICON_GO_TOP,
    NC_("layers-action", "Layers to _Top"), NULL, { "<primary><shift>bracketright", "<primary>braceright", NULL },
    NC_("layers-action", "Move the selected layers to the top of the layer stack"),
    layers_raise_to_top_cmd_callback,
    GIMP_HELP_LAYER_RAISE_TO_TOP },

  { "layers-lower", GIMP_ICON_GO_DOWN,
    NC_("layers-action", "_Lower Layers"), NULL, { "<primary>bracketleft", NULL },
    NC_("layers-action", "Lower the selected layers one step in the layer stack"),
    layers_lower_cmd_callback,
    GIMP_HELP_LAYER_LOWER },

  { "layers-lower-to-bottom", GIMP_ICON_GO_BOTTOM,
    NC_("layers-action", "Layers to _Bottom"), NULL, { "<primary><shift>bracketleft", "<primary>braceleft", NULL },
    NC_("layers-action", "Move the selected layers to the bottom of the layer stack"),
    layers_lower_to_bottom_cmd_callback,
    GIMP_HELP_LAYER_LOWER_TO_BOTTOM },

  { "layers-anchor", GIMP_ICON_LAYER_ANCHOR,
    NC_("layers-action", "_Anchor Floating Layer or Mask"), NULL, { NULL },
    NC_("layers-action", "Anchor the floating layer or mask"),
    layers_anchor_cmd_callback,
    GIMP_HELP_LAYER_ANCHOR },

  { "layers-merge-down", GIMP_ICON_LAYER_MERGE_DOWN,
    NC_("layers-action", "Merge Do_wn"), NULL, { "<primary>E", NULL },
    NC_("layers-action", "Merge these layers with the first visible layer below each"),
    layers_merge_down_cmd_callback,
    GIMP_HELP_LAYER_MERGE_DOWN },

  /* this is the same as layers-merge-down, except it's sensitive even if
   * the layer can't be merged down
   */
  { "layers-merge-down-button", GIMP_ICON_LAYER_MERGE_DOWN,
    NC_("layers-action", "Merge Do_wn"), NULL, { NULL },
    NC_("layers-action", "Merge these layers with the first visible layer below each"),
    layers_merge_down_cmd_callback,
    GIMP_HELP_LAYER_MERGE_DOWN },

  { "layers-merge-group", NULL,
    NC_("layers-action", "Merge Layer Groups"), NULL, { NULL },
    NC_("layers-action", "Merge the layer groups' layers into one normal layer"),
    layers_merge_group_cmd_callback,
    GIMP_HELP_LAYER_MERGE_GROUP },

  { "layers-merge-layers", NULL,
    NC_("layers-action", "Merge _Visible Layers..."), NULL, { NULL },
    NC_("layers-action", "Merge all visible layers into one layer"),
    image_merge_layers_cmd_callback,
    GIMP_HELP_IMAGE_MERGE_LAYERS },

  { "layers-merge-layers-last-values", NULL,
    NC_("layers-action", "Merge _Visible Layers"), NULL, { NULL },
    NC_("layers-action", "Merge all visible layers with last used values"),
    image_merge_layers_last_vals_cmd_callback,
    GIMP_HELP_IMAGE_MERGE_LAYERS },

  { "layers-flatten-image", NULL,
    NC_("layers-action", "_Flatten Image"), NULL, { NULL },
    NC_("layers-action", "Merge all layers into one and remove transparency"),
    image_flatten_image_cmd_callback,
    GIMP_HELP_IMAGE_FLATTEN },

  { "layers-rasterize", GIMP_ICON_TOOL_TEXT,
    NC_("layers-action", "_Rasterize"), NULL, { NULL },
    NC_("layers-action", "Turn selected text, link or vector layers into raster layers"),
    layers_rasterize_cmd_callback,
    GIMP_HELP_LAYER_TEXT_DISCARD },

  { "layers-revert-rasterize", GIMP_ICON_TOOL_TEXT,
    NC_("layers-action", "_Revert Rasterize"), NULL, { NULL },
    NC_("layers-action", "Turn rasterized layers back into text, link or vector layers"),
    layers_revert_rasterize_cmd_callback,
    GIMP_HELP_LAYER_TEXT_DISCARD },

  { "layers-text-to-path", GIMP_ICON_TOOL_TEXT,
    NC_("layers-action", "Text to _Path"), NULL, { NULL },
    NC_("layers-action", "Create paths from text layers"),
    layers_text_to_path_cmd_callback,
    GIMP_HELP_LAYER_TEXT_TO_PATH },

  { "layers-text-along-path", GIMP_ICON_TOOL_TEXT,
    NC_("layers-action", "Text alon_g Path"), NULL, { NULL },
    NC_("layers-action", "Warp this layer's text along the current path"),
    layers_text_along_path_cmd_callback,
    GIMP_HELP_LAYER_TEXT_ALONG_PATH },

  { "layers-resize", GIMP_ICON_OBJECT_RESIZE,
    NC_("layers-action", "Layer B_oundary Size..."), NULL, { NULL },
    NC_("layers-action", "Adjust the layer dimensions"),
    layers_resize_cmd_callback,
    GIMP_HELP_LAYER_RESIZE },

  { "layers-resize-to-image", GIMP_ICON_LAYER_TO_IMAGESIZE,
    NC_("layers-action", "Layers to _Image Size"), NULL, { NULL },
    NC_("layers-action", "Resize the layers to the size of the image"),
    layers_resize_to_image_cmd_callback,
    GIMP_HELP_LAYER_RESIZE_TO_IMAGE },

  { "layers-scale", GIMP_ICON_OBJECT_SCALE,
    NC_("layers-action", "_Scale Layer..."), NULL, { NULL },
    NC_("layers-action", "Change the size of the layer content"),
    layers_scale_cmd_callback,
    GIMP_HELP_LAYER_SCALE },

  { "layers-crop-to-selection", GIMP_ICON_TOOL_CROP,
    NC_("layers-action", "_Resize Layers to Selection"), NULL, { NULL },
    NC_("layers-action", "Resize the layers to the extents of the selection"),
    layers_crop_to_selection_cmd_callback,
    GIMP_HELP_LAYER_RESIZE_TO_SELECTION },

  { "layers-crop-to-content", GIMP_ICON_TOOL_CROP,
    NC_("layers-action", "Crop Layers to C_ontent"), NULL, { NULL },
    NC_("layers-action", "Crop the layers to the extents of their content (remove empty borders from the layer)"),
    layers_crop_to_content_cmd_callback,
    GIMP_HELP_LAYER_CROP_TO_CONTENT },

  { "layers-mask-add", GIMP_ICON_LAYER_MASK,
    NC_("layers-action", "Add La_yer Masks..."), NULL, { NULL },
    NC_("layers-action",
        "Add masks to selected layers that allows non-destructive editing of transparency"),
    layers_mask_add_cmd_callback,
    GIMP_HELP_LAYER_MASK_ADD },

  /* this is the same as layers-mask-add, except it's sensitive even if
   * there is a mask on the layer
   */
  { "layers-mask-add-button", GIMP_ICON_LAYER_MASK,
    NC_("layers-action", "Add La_yer Masks..."), NULL, { NULL },
    NC_("layers-action",
        "Add masks to selected layers that allows non-destructive editing of transparency"),
    layers_mask_add_cmd_callback,
    GIMP_HELP_LAYER_MASK_ADD },

  /*  what the button under the layers does: no dialog  */
  { "layers-mask-add-quick", GIMP_ICON_LAYER_MASK,
    NC_("layers-action", "Add Layer Mask"), NULL, { NULL },
    NC_("layers-action",
        "Add a white mask at once, or a mask of the selection if there is one"),
    layers_mask_add_quick_cmd_callback,
    GIMP_HELP_LAYER_MASK_ADD },

  { "layers-mask-from-selection", GIMP_ICON_LAYER_MASK,
    NC_("layers-action", "Mask from _Selection"), NULL, { NULL },
    NC_("layers-action",
        "Hide everything of the selected layers that is not selected. Nothing "
        "is erased, painting on the mask brings it back"),
    layers_mask_from_selection_cmd_callback,
    GIMP_HELP_LAYER_MASK_ADD },

  { "layers-match-light", GIMP_ICON_TOOL_COLOR_BALANCE,
    NC_("layers-action", "Match Li_ght to What Is Behind"), NULL, { NULL },
    NC_("layers-action",
        "Give the selected layers the light and the colors of what is behind "
        "them. The strength can be changed in the effects of the layer"),
    layers_match_light_cmd_callback,
    GIMP_HELP_LAYER_MATCH_LIGHT },

  { "layers-mask-add-last-values", GIMP_ICON_LAYER_MASK,
    NC_("layers-action", "Add La_yer Masks with Last Values"), NULL, { NULL },
    NC_("layers-action",
        "Add mask to selected layers with last used values"),
    layers_mask_add_last_vals_cmd_callback,
    GIMP_HELP_LAYER_MASK_ADD },

  { "layers-alpha-add", GIMP_ICON_TRANSPARENCY,
    NC_("layers-action", "Add Alpha C_hannel"), NULL, { NULL },
    NC_("layers-action", "Add transparency information to the layer"),
    layers_alpha_add_cmd_callback,
    GIMP_HELP_LAYER_ALPHA_ADD },

  { "layers-alpha-remove", NULL,
    NC_("layers-action", "_Remove Alpha Channel"), NULL, { NULL },
    NC_("layers-action", "Remove transparency information from the layer"),
    layers_alpha_remove_cmd_callback,
    GIMP_HELP_LAYER_ALPHA_REMOVE }
};

/*  The value is the GEGL operation which changes the colors. The short label
 *  without its dots is also the name of the new layer.
 */
static const GimpStringActionEntry layers_adjustment_actions[] =
{
  { "layers-adjustment-light-color", GIMP_ICON_TOOL_EXPOSURE,
    NC_("layers-action", "New Light & Color Adjustment Layer..."),
    NC_("layers-action", "Light & C_olor..."), { NULL },
    NC_("layers-action", "Exposure, highlights, shadows, white balance, clarity and haze of what is below, all in one place"),
    "gimp:light-color",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-brightness-contrast", GIMP_ICON_TOOL_BRIGHTNESS_CONTRAST,
    NC_("layers-action", "New Brightness-Contrast Adjustment Layer..."),
    NC_("layers-action", "B_rightness-Contrast..."), { NULL },
    NC_("layers-action", "Make what is below lighter or darker, and change its contrast"),
    "gimp:brightness-contrast",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-levels", GIMP_ICON_TOOL_LEVELS,
    NC_("layers-action", "New Levels Adjustment Layer..."),
    NC_("layers-action", "_Levels..."), { NULL },
    NC_("layers-action", "Set the darkest, the middle and the lightest tones of what is below"),
    "gimp:levels",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-curves", GIMP_ICON_TOOL_CURVES,
    NC_("layers-action", "New Curves Adjustment Layer..."),
    NC_("layers-action", "_Curves..."), { NULL },
    NC_("layers-action", "Change the tones of what is below with a curve"),
    "gimp:curves",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-exposure", GIMP_ICON_TOOL_EXPOSURE,
    NC_("layers-action", "New Exposure Adjustment Layer..."),
    NC_("layers-action", "_Exposure..."), { NULL },
    NC_("layers-action", "Change the exposure of what is below"),
    "gegl:exposure",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-hue-saturation", GIMP_ICON_TOOL_HUE_SATURATION,
    NC_("layers-action", "New Hue-Saturation Adjustment Layer..."),
    NC_("layers-action", "_Hue-Saturation..."), { NULL },
    NC_("layers-action", "Change the colors of what is below, and how strong they are"),
    "gimp:hue-saturation",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-color-balance", GIMP_ICON_TOOL_COLOR_BALANCE,
    NC_("layers-action", "New Color Balance Adjustment Layer..."),
    NC_("layers-action", "Color _Balance..."), { NULL },
    NC_("layers-action", "Shift the colors of what is below"),
    "gimp:color-balance",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-color-warper", GIMP_ICON_GEGL,
    NC_("layers-action", "New Color Warper Adjustment Layer..."),
    NC_("layers-action", "Color _Warper..."), { NULL },
    NC_("layers-action", "Drag colors of what is below to other colors"),
    "gimp:color-warper",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-color-temperature", GIMP_ICON_TOOL_COLOR_TEMPERATURE,
    NC_("layers-action", "New Color Temperature Adjustment Layer..."),
    NC_("layers-action", "Color _Temperature..."), { NULL },
    NC_("layers-action", "Make what is below warmer or cooler"),
    "gegl:color-temperature",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-black-white", GIMP_ICON_TOOL_DESATURATE,
    NC_("layers-action", "New Black & White Adjustment Layer..."),
    NC_("layers-action", "Black & _White..."), { NULL },
    NC_("layers-action", "Make what is below black and white, and choose how light each color gets"),
    "gegl:mono-mixer",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-selective-color", GIMP_ICON_TOOL_COLOR_BALANCE,
    NC_("layers-action", "New Selective Color Adjustment Layer..."),
    NC_("layers-action", "_Selective Color..."), { NULL },
    NC_("layers-action", "Change only the reds, the blues, the whites ... of what is below"),
    "gimp:selective-color",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-color-lookup", GIMP_ICON_TOOL_COLOR_PICKER,
    NC_("layers-action", "New Color Lookup Adjustment Layer..."),
    NC_("layers-action", "Color Loo_kup..."), { NULL },
    NC_("layers-action", "Give what is below the color grade of a .cube file"),
    "gimp:color-lookup",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-gradient-map", GIMP_ICON_TOOL_GRADIENT,
    NC_("layers-action", "New Gradient Map Adjustment Layer..."),
    NC_("layers-action", "_Gradient Map..."), { NULL },
    NC_("layers-action", "Give the shadows, the midtones and the highlights below a color each"),
    "gimp:gradient-map",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-colorize", GIMP_ICON_TOOL_COLORIZE,
    NC_("layers-action", "New Colorize Adjustment Layer..."),
    NC_("layers-action", "C_olorize..."), { NULL },
    NC_("layers-action", "Give what is below a single color"),
    "gimp:colorize",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-invert", GIMP_ICON_INVERT,
    NC_("layers-action", "New Invert Adjustment Layer"),
    NC_("layers-action", "_Invert"), { NULL },
    NC_("layers-action", "Turn the colors of what is below into their opposites"),
    "gegl:invert-gamma",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-posterize", GIMP_ICON_TOOL_POSTERIZE,
    NC_("layers-action", "New Posterize Adjustment Layer..."),
    NC_("layers-action", "_Posterize..."), { NULL },
    NC_("layers-action", "Reduce what is below to a few colors"),
    "gimp:posterize",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT },

  { "layers-adjustment-threshold", GIMP_ICON_TOOL_THRESHOLD,
    NC_("layers-action", "New Threshold Adjustment Layer..."),
    NC_("layers-action", "T_hreshold..."), { NULL },
    NC_("layers-action", "Reduce what is below to black and white without grays"),
    "gimp:threshold",
    GIMP_HELP_LAYER_NEW_ADJUSTMENT }
};

static const GimpToggleActionEntry layers_toggle_actions[] =
{
  { "layers-mask-edit", GIMP_ICON_EDIT,
    NC_("layers-action", "_Edit Layer Mask"), NULL, { NULL },
    NC_("layers-action", "Work on the layer mask"),
    layers_mask_edit_cmd_callback,
    FALSE,
    GIMP_HELP_LAYER_MASK_EDIT },

  { "layers-mask-show", GIMP_ICON_VISIBLE,
    NC_("layers-action", "S_how Layer Masks"), NULL, { NULL }, NULL,
    layers_mask_show_cmd_callback,
    FALSE,
    GIMP_HELP_LAYER_MASK_SHOW },

  { "layers-mask-disable", NULL,
    NC_("layers-action", "_Disable Layer Masks"), NULL, { NULL },
    NC_("layers-action", "Dismiss the effect of the layer masks"),
    layers_mask_disable_cmd_callback,
    FALSE,
    GIMP_HELP_LAYER_MASK_DISABLE },

  { "layers-visible", GIMP_ICON_VISIBLE,
    NC_("layers-action", "Toggle Layer _Visibility"), NULL, { "<primary>comma", NULL }, NULL,
    layers_visible_cmd_callback,
    FALSE,
    GIMP_HELP_LAYER_VISIBLE },

  { "layers-lock-content", GIMP_ICON_LOCK_CONTENT,
    NC_("layers-action", "L_ock Pixels of Layer"), NULL, { "<primary>slash", NULL }, NULL,
    layers_lock_content_cmd_callback,
    FALSE,
    GIMP_HELP_LAYER_LOCK_PIXELS },

  { "layers-lock-position", GIMP_ICON_LOCK_POSITION,
    NC_("layers-action", "L_ock Position of Layer"), NULL, { NULL }, NULL,
    layers_lock_position_cmd_callback,
    FALSE,
    GIMP_HELP_LAYER_LOCK_POSITION },

  { "layers-lock-alpha", GIMP_ICON_LOCK_ALPHA,
    NC_("layers-action", "Lock Alph_a Channel"), NULL, { NULL },
    NC_("layers-action",
        "Keep transparency information on this layer from being modified"),
    layers_lock_alpha_cmd_callback,
    FALSE,
    GIMP_HELP_LAYER_LOCK_ALPHA },
};

static const GimpRadioActionEntry layers_blend_space_actions[] =
{
  { "layers-blend-space-auto", NULL,
    NC_("layers-action", "Auto"), NULL, { NULL },
    NC_("layers-action", "Layer Blend Space: Auto"),
    GIMP_LAYER_COLOR_SPACE_AUTO,
    NULL },

  { "layers-blend-space-rgb-linear", NULL,
    NC_("layers-action", "RGB (linear)"), NULL, { NULL },
    NC_("layers-action", "Layer Blend Space: RGB (linear)"),
    GIMP_LAYER_COLOR_SPACE_RGB_LINEAR,
    NULL },

  { "layers-blend-space-rgb-non-linear", NULL,
    NC_("layers-action", "RGB (from color profile)"), NULL, { NULL },
    NC_("layers-action", "Layer Blend Space: RGB (from color profile)"),
    GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR,
    NULL },

  { "layers-blend-space-rgb-perceptual", NULL,
    NC_("layers-action", "RGB (perceptual)"), NULL, { NULL },
    NC_("layers-action", "Layer Blend Space: RGB (perceptual)"),
    GIMP_LAYER_COLOR_SPACE_RGB_PERCEPTUAL,
    NULL }
};

static const GimpRadioActionEntry layers_composite_space_actions[] =
{
  { "layers-composite-space-auto", NULL,
    NC_("layers-action", "Auto"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Space: Auto"),
    GIMP_LAYER_COLOR_SPACE_AUTO,
    NULL },

  { "layers-composite-space-rgb-linear", NULL,
    NC_("layers-action", "RGB (linear)"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Space: RGB (linear)"),
    GIMP_LAYER_COLOR_SPACE_RGB_LINEAR,
    NULL },

  { "layers-composite-space-rgb-non-linear", NULL,
    NC_("layers-action", "RGB (from color profile)"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Space: RGB (from color profile)"),
    GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR,
    NULL },

  { "layers-composite-space-rgb-perceptual", NULL,
    NC_("layers-action", "RGB (perceptual)"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Space: RGB (perceptual)"),
    GIMP_LAYER_COLOR_SPACE_RGB_PERCEPTUAL,
    NULL }
};

static const GimpRadioActionEntry layers_composite_mode_actions[] =
{
  { "layers-composite-mode-auto", NULL,
    NC_("layers-action", "Auto"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Mode: Auto"),
    GIMP_LAYER_COMPOSITE_AUTO,
    NULL },

  { "layers-composite-mode-union", NULL,
    NC_("layers-action", "Union"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Mode: Union"),
    GIMP_LAYER_COMPOSITE_UNION,
    NULL },

  { "layers-composite-mode-clip-to-backdrop", NULL,
    NC_("layers-action", "Clip to Backdrop"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Mode: Clip to Backdrop"),
    GIMP_LAYER_COMPOSITE_CLIP_TO_BACKDROP,
    NULL },

  { "layers-composite-mode-clip-to-layer", NULL,
    NC_("layers-action", "Clip to Layer"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Mode: Clip to Layer"),
    GIMP_LAYER_COMPOSITE_CLIP_TO_LAYER,
    NULL },

  { "layers-composite-mode-intersection", NULL,
    NC_("layers-action", "Intersection"), NULL, { NULL },
    NC_("layers-action", "Layer Composite Mode: Intersection"),
    GIMP_LAYER_COMPOSITE_INTERSECTION,
    NULL }
};

static const GimpEnumActionEntry layers_color_tag_actions[] =
{
  { "layers-color-tag-none", GIMP_ICON_EDIT_CLEAR,
    NC_("layers-action", "None"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Clear"),
    GIMP_COLOR_TAG_NONE, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG },

  { "layers-color-tag-blue", NULL,
    NC_("layers-action", "Blue"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Set to Blue"),
    GIMP_COLOR_TAG_BLUE, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG },

  { "layers-color-tag-green", NULL,
    NC_("layers-action", "Green"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Set to Green"),
    GIMP_COLOR_TAG_GREEN, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG },

  { "layers-color-tag-yellow", NULL,
    NC_("layers-action", "Yellow"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Set to Yellow"),
    GIMP_COLOR_TAG_YELLOW, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG },

  { "layers-color-tag-orange", NULL,
    NC_("layers-action", "Orange"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Set to Orange"),
    GIMP_COLOR_TAG_ORANGE, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG },

  { "layers-color-tag-brown", NULL,
    NC_("layers-action", "Brown"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Set to Brown"),
    GIMP_COLOR_TAG_BROWN, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG },

  { "layers-color-tag-red", NULL,
    NC_("layers-action", "Red"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Set to Red"),
    GIMP_COLOR_TAG_RED, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG },

  { "layers-color-tag-violet", NULL,
    NC_("layers-action", "Violet"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Set to Violet"),
    GIMP_COLOR_TAG_VIOLET, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG },

  { "layers-color-tag-gray", NULL,
    NC_("layers-action", "Gray"), NULL, { NULL },
    NC_("layers-action", "Layer Color Tag: Set to Gray"),
    GIMP_COLOR_TAG_GRAY, FALSE,
    GIMP_HELP_LAYER_COLOR_TAG }
};

static const GimpEnumActionEntry layers_mask_apply_actions[] =
{
  { "layers-mask-apply", NULL,
    NC_("layers-action", "Apply Layer _Masks"), NULL, { NULL },
    NC_("layers-action", "Apply the effect of the layer masks and remove them"),
    GIMP_MASK_APPLY, FALSE,
    GIMP_HELP_LAYER_MASK_APPLY },

  { "layers-mask-delete", GIMP_ICON_EDIT_DELETE,
    NC_("layers-action", "Delete Layer Mas_ks"), NULL, { NULL },
    NC_("layers-action", "Remove layer masks and their effect"),
    GIMP_MASK_DISCARD, FALSE,
    GIMP_HELP_LAYER_MASK_DELETE }
};

static const GimpEnumActionEntry layers_mask_to_selection_actions[] =
{
  { "layers-mask-selection-replace", GIMP_ICON_SELECTION_REPLACE,
    NC_("layers-action", "_Masks to Selection"), NULL, { NULL },
    NC_("layers-action", "Replace the selection with the layer masks"),
    GIMP_CHANNEL_OP_REPLACE, FALSE,
    GIMP_HELP_LAYER_MASK_SELECTION_REPLACE },

  { "layers-mask-selection-add", GIMP_ICON_SELECTION_ADD,
    NC_("layers-action", "_Add Masks to Selection"), NULL, { NULL },
    NC_("layers-action", "Add the layer masks to the current selection"),
    GIMP_CHANNEL_OP_ADD, FALSE,
    GIMP_HELP_LAYER_MASK_SELECTION_ADD },

  { "layers-mask-selection-subtract", GIMP_ICON_SELECTION_SUBTRACT,
    NC_("layers-action", "_Subtract Masks from Selection"), NULL, { NULL },
    NC_("layers-action", "Subtract the layer masks from the current selection"),
    GIMP_CHANNEL_OP_SUBTRACT, FALSE,
    GIMP_HELP_LAYER_MASK_SELECTION_SUBTRACT },

  { "layers-mask-selection-intersect", GIMP_ICON_SELECTION_INTERSECT,
    NC_("layers-action", "_Intersect Masks with Selection"), NULL, { NULL },
    NC_("layers-action", "Intersect the layer masks with the current selection"),
    GIMP_CHANNEL_OP_INTERSECT, FALSE,
    GIMP_HELP_LAYER_MASK_SELECTION_INTERSECT }
};

static const GimpEnumActionEntry layers_alpha_to_selection_actions[] =
{
  { "layers-alpha-selection-replace", GIMP_ICON_SELECTION_REPLACE,
    NC_("layers-action", "Al_pha to Selection"), NULL, { NULL },
    NC_("layers-action",
        "Replace the selection with the layer's alpha channel"),
    GIMP_CHANNEL_OP_REPLACE, FALSE,
    GIMP_HELP_LAYER_ALPHA_SELECTION_REPLACE },

  { "layers-alpha-selection-add", GIMP_ICON_SELECTION_ADD,
    NC_("layers-action", "A_dd Alpha to Selection"), NULL, { NULL },
    NC_("layers-action",
        "Add the layer's alpha channel to the current selection"),
    GIMP_CHANNEL_OP_ADD, FALSE,
    GIMP_HELP_LAYER_ALPHA_SELECTION_ADD },

  { "layers-alpha-selection-subtract", GIMP_ICON_SELECTION_SUBTRACT,
    NC_("layers-action", "_Subtract Alpha from Selection"), NULL, { NULL },
    NC_("layers-action",
        "Subtract the layer's alpha channel from the current selection"),
    GIMP_CHANNEL_OP_SUBTRACT, FALSE,
    GIMP_HELP_LAYER_ALPHA_SELECTION_SUBTRACT },

  { "layers-alpha-selection-intersect", GIMP_ICON_SELECTION_INTERSECT,
    NC_("layers-action", "_Intersect Alpha with Selection"), NULL, { NULL },
    NC_("layers-action",
        "Intersect the layer's alpha channel with the current selection"),
    GIMP_CHANNEL_OP_INTERSECT, FALSE,
    GIMP_HELP_LAYER_ALPHA_SELECTION_INTERSECT }
};

static const GimpEnumActionEntry layers_align_actions[] =
{
  { "layers-align-left", GIMP_ICON_GRAVITY_WEST,
    NC_("layers-action", "_Left Edges"), NULL, { NULL },
    NC_("layers-action", "Align the left edges of the selected layers, or one layer to the picture"),
    LAYERS_ALIGN_LEFT, FALSE,
    GIMP_HELP_LAYER_NEW },

  { "layers-align-center", GIMP_ICON_CENTER_HORIZONTAL,
    NC_("layers-action", "_Horizontal Centers"), NULL, { NULL },
    NC_("layers-action", "Center the selected layers from left to right"),
    LAYERS_ALIGN_CENTER, FALSE,
    GIMP_HELP_LAYER_NEW },

  { "layers-align-right", GIMP_ICON_GRAVITY_EAST,
    NC_("layers-action", "_Right Edges"), NULL, { NULL },
    NC_("layers-action", "Align the right edges of the selected layers, or one layer to the picture"),
    LAYERS_ALIGN_RIGHT, FALSE,
    GIMP_HELP_LAYER_NEW },

  { "layers-align-top", GIMP_ICON_GRAVITY_NORTH,
    NC_("layers-action", "_Top Edges"), NULL, { NULL },
    NC_("layers-action", "Align the top edges of the selected layers, or one layer to the picture"),
    LAYERS_ALIGN_TOP, FALSE,
    GIMP_HELP_LAYER_NEW },

  { "layers-align-middle", GIMP_ICON_CENTER_VERTICAL,
    NC_("layers-action", "_Vertical Centers"), NULL, { NULL },
    NC_("layers-action", "Center the selected layers from top to bottom"),
    LAYERS_ALIGN_MIDDLE, FALSE,
    GIMP_HELP_LAYER_NEW },

  { "layers-align-bottom", GIMP_ICON_GRAVITY_SOUTH,
    NC_("layers-action", "_Bottom Edges"), NULL, { NULL },
    NC_("layers-action", "Align the bottom edges of the selected layers, or one layer to the picture"),
    LAYERS_ALIGN_BOTTOM, FALSE,
    GIMP_HELP_LAYER_NEW },

  { "layers-align-both", GIMP_ICON_CENTER,
    NC_("layers-action", "In the _Middle"), NULL, { NULL },
    NC_("layers-action", "Put the selected layers in the middle"),
    LAYERS_ALIGN_BOTH, FALSE,
    GIMP_HELP_LAYER_NEW },

  { "layers-distribute-horizontal", GIMP_ICON_EVEN_HORIZONTAL_GAP,
    NC_("layers-action", "Distribute _Horizontally"), NULL, { NULL },
    NC_("layers-action", "The same space between three or more layers, from left to right"),
    LAYERS_DISTRIBUTE_HORIZONTAL, FALSE,
    GIMP_HELP_LAYER_NEW },

  { "layers-distribute-vertical", GIMP_ICON_EVEN_VERTICAL_GAP,
    NC_("layers-action", "Distribute _Vertically"), NULL, { NULL },
    NC_("layers-action", "The same space between three or more layers, from top to bottom"),
    LAYERS_DISTRIBUTE_VERTICAL, FALSE,
    GIMP_HELP_LAYER_NEW }
};

static const GimpEnumActionEntry layers_text_change_actions[] =
{
  { "layers-text-upper", NULL,
    NC_("layers-action", "_UPPERCASE"), NULL, { NULL },
    NC_("layers-action", "Write the selected texts in capital letters"),
    LAYERS_TEXT_UPPER, FALSE,
    GIMP_HELP_TOOL_TEXT },

  { "layers-text-lower", NULL,
    NC_("layers-action", "_lowercase"), NULL, { NULL },
    NC_("layers-action", "Write the selected texts in small letters"),
    LAYERS_TEXT_LOWER, FALSE,
    GIMP_HELP_TOOL_TEXT },

  { "layers-text-title", NULL,
    NC_("layers-action", "_Title Case"), NULL, { NULL },
    NC_("layers-action", "Start every word of the selected texts with a capital letter"),
    LAYERS_TEXT_TITLE, FALSE,
    GIMP_HELP_TOOL_TEXT },

  { "layers-text-larger", NULL,
    NC_("layers-action", "L_arger"), NULL, { "<primary><shift>greater", NULL },
    NC_("layers-action", "Make the selected texts a little larger"),
    LAYERS_TEXT_LARGER, FALSE,
    GIMP_HELP_TOOL_TEXT },

  { "layers-text-smaller", NULL,
    NC_("layers-action", "S_maller"), NULL, { "<primary><shift>less", NULL },
    NC_("layers-action", "Make the selected texts a little smaller"),
    LAYERS_TEXT_SMALLER, FALSE,
    GIMP_HELP_TOOL_TEXT },

  { "layers-text-left", GIMP_ICON_FORMAT_JUSTIFY_LEFT,
    NC_("layers-action", "_Left"), NULL, { NULL },
    NC_("layers-action", "Align the lines of the selected texts to the left"),
    LAYERS_TEXT_LEFT, FALSE,
    GIMP_HELP_TOOL_TEXT },

  { "layers-text-center", GIMP_ICON_FORMAT_JUSTIFY_CENTER,
    NC_("layers-action", "_Center"), NULL, { NULL },
    NC_("layers-action", "Center the lines of the selected texts"),
    LAYERS_TEXT_CENTER, FALSE,
    GIMP_HELP_TOOL_TEXT },

  { "layers-text-right", GIMP_ICON_FORMAT_JUSTIFY_RIGHT,
    NC_("layers-action", "_Right"), NULL, { NULL },
    NC_("layers-action", "Align the lines of the selected texts to the right"),
    LAYERS_TEXT_RIGHT, FALSE,
    GIMP_HELP_TOOL_TEXT },

  { "layers-text-fill", GIMP_ICON_FORMAT_JUSTIFY_FILL,
    NC_("layers-action", "_Justify"), NULL, { NULL },
    NC_("layers-action", "Fill the whole width with the lines of the selected texts"),
    LAYERS_TEXT_FILL, FALSE,
    GIMP_HELP_TOOL_TEXT }
};

static const GimpEnumActionEntry layers_select_actions[] =
{
  { "layers-select-top", NULL,
    NC_("layers-action", "Select _Top Layer"), NULL, { "Home", NULL },
    NC_("layers-action", "Select the topmost layer"),
    GIMP_ACTION_SELECT_FIRST, FALSE,
    GIMP_HELP_LAYER_TOP },

  { "layers-select-bottom", NULL,
    NC_("layers-action", "Select _Bottom Layer"), NULL, { "End", NULL },
    NC_("layers-action", "Select the bottommost layer"),
    GIMP_ACTION_SELECT_LAST, FALSE,
    GIMP_HELP_LAYER_BOTTOM },

  { "layers-select-previous", NULL,
    NC_("layers-action", "Select _Previous Layers"), NULL, { "Prior", "<alt>bracketright", NULL },
    NC_("layers-action",
        "Select the layers above each currently selected layer. "
        "Layers will not be selected outside their current group level."),
    GIMP_ACTION_SELECT_PREVIOUS, FALSE,
    GIMP_HELP_LAYER_PREVIOUS },

  { "layers-select-next", NULL,
    NC_("layers-action", "Select _Next Layers"), NULL, { "Next", "<alt>bracketleft", NULL },
    NC_("layers-action",
        "Select the layers below each currently selected layer. "
        "Layers will not be selected outside their current group level."),
    GIMP_ACTION_SELECT_NEXT, FALSE,
    GIMP_HELP_LAYER_NEXT },

  { "layers-select-flattened-previous", NULL,
    NC_("layers-action", "Select Previous Layers (flattened view)"), NULL, { NULL },
    NC_("layers-action", "Select the layers above each currently selected layer"),
    GIMP_ACTION_SELECT_FLAT_PREVIOUS, FALSE,
    GIMP_HELP_LAYER_PREVIOUS },

  { "layers-select-flattened-next", NULL,
    NC_("layers-action", "Select Next Layers (flattened view)"), NULL, { NULL },
    NC_("layers-action", "Select the layers below each currently selected layer"),
    GIMP_ACTION_SELECT_FLAT_NEXT, FALSE,
    GIMP_HELP_LAYER_NEXT }
};

static const GimpEnumActionEntry layers_opacity_actions[] =
{
  { "layers-opacity-set", GIMP_ICON_TRANSPARENCY,
    NC_("layers-action", "Layer Opacity: Set"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_SET, TRUE,
    GIMP_HELP_LAYER_OPACITY },
  { "layers-opacity-transparent", GIMP_ICON_TRANSPARENCY,
    NC_("layers-action", "Layer Opacity: Make Completely Transparent"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_FIRST, FALSE,
    GIMP_HELP_LAYER_OPACITY },
  { "layers-opacity-opaque", GIMP_ICON_TRANSPARENCY,
    NC_("layers-action", "Layer Opacity: Make Completely Opaque"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_LAST, FALSE,
    GIMP_HELP_LAYER_OPACITY },
  { "layers-opacity-decrease", GIMP_ICON_TRANSPARENCY,
    NC_("layers-action", "Layer Opacity: Make More Transparent"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_PREVIOUS, FALSE,
    GIMP_HELP_LAYER_OPACITY },
  { "layers-opacity-increase", GIMP_ICON_TRANSPARENCY,
    NC_("layers-action", "Layer Opacity: Make More Opaque"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_NEXT, FALSE,
    GIMP_HELP_LAYER_OPACITY },
  { "layers-opacity-decrease-skip", GIMP_ICON_TRANSPARENCY,
    NC_("layers-action", "Layer Opacity: Make 10% More Transparent"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_SKIP_PREVIOUS, FALSE,
    GIMP_HELP_LAYER_OPACITY },
  { "layers-opacity-increase-skip", GIMP_ICON_TRANSPARENCY,
    NC_("layers-action", "Layer Opacity: Make 10% More Opaque"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_SKIP_NEXT, FALSE,
    GIMP_HELP_LAYER_OPACITY }
};

static const GimpEnumActionEntry layers_mode_actions[] =
{
  { "layers-mode-first", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Select First"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_FIRST, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-mode-last", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Select Last"), NULL, { NULL }, NULL,
    GIMP_ACTION_SELECT_LAST, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-mode-previous", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Select Previous"), NULL, { "underscore", NULL }, NULL,
    GIMP_ACTION_SELECT_PREVIOUS, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-mode-next", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Select Next"), NULL, { "plus", NULL }, NULL,
    GIMP_ACTION_SELECT_NEXT, FALSE,
    GIMP_HELP_LAYER_MODE }
};

/*  the keys of Photoshop  */
static const GimpEnumActionEntry layers_set_mode_actions[] =
{
  { "layers-set-mode-normal", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Normal"), NULL, { "<alt><shift>N", NULL }, NULL,
    GIMP_LAYER_MODE_NORMAL, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-dissolve", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Dissolve"), NULL, { "<alt><shift>I", NULL }, NULL,
    GIMP_LAYER_MODE_DISSOLVE, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-darken", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Darken"), NULL, { "<alt><shift>K", NULL }, NULL,
    GIMP_LAYER_MODE_DARKEN_ONLY, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-multiply", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Multiply"), NULL, { "<alt><shift>M", NULL }, NULL,
    GIMP_LAYER_MODE_MULTIPLY, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-color-burn", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Color Burn"), NULL, { "<alt><shift>B", NULL }, NULL,
    GIMP_LAYER_MODE_BURN, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-linear-burn", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Linear Burn"), NULL, { "<alt><shift>A", NULL }, NULL,
    GIMP_LAYER_MODE_LINEAR_BURN, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-lighten", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Lighten"), NULL, { "<alt><shift>G", NULL }, NULL,
    GIMP_LAYER_MODE_LIGHTEN_ONLY, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-screen", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Screen"), NULL, { "<alt><shift>S", NULL }, NULL,
    GIMP_LAYER_MODE_SCREEN, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-color-dodge", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Color Dodge"), NULL, { "<alt><shift>D", NULL }, NULL,
    GIMP_LAYER_MODE_DODGE, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-linear-dodge", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Linear Dodge (Add)"), NULL, { "<alt><shift>W", NULL }, NULL,
    GIMP_LAYER_MODE_ADDITION, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-overlay", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Overlay"), NULL, { "<alt><shift>O", NULL }, NULL,
    GIMP_LAYER_MODE_OVERLAY, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-soft-light", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Soft Light"), NULL, { "<alt><shift>F", NULL }, NULL,
    GIMP_LAYER_MODE_SOFTLIGHT, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-hard-light", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Hard Light"), NULL, { "<alt><shift>H", NULL }, NULL,
    GIMP_LAYER_MODE_HARDLIGHT, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-vivid-light", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Vivid Light"), NULL, { "<alt><shift>V", NULL }, NULL,
    GIMP_LAYER_MODE_VIVID_LIGHT, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-linear-light", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Linear Light"), NULL, { "<alt><shift>J", NULL }, NULL,
    GIMP_LAYER_MODE_LINEAR_LIGHT, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-pin-light", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Pin Light"), NULL, { "<alt><shift>Z", NULL }, NULL,
    GIMP_LAYER_MODE_PIN_LIGHT, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-hard-mix", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Hard Mix"), NULL, { "<alt><shift>L", NULL }, NULL,
    GIMP_LAYER_MODE_HARD_MIX, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-difference", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Difference"), NULL, { "<alt><shift>E", NULL }, NULL,
    GIMP_LAYER_MODE_DIFFERENCE, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-exclusion", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Exclusion"), NULL, { "<alt><shift>X", NULL }, NULL,
    GIMP_LAYER_MODE_EXCLUSION, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-hue", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Hue"), NULL, { "<alt><shift>U", NULL }, NULL,
    GIMP_LAYER_MODE_LCH_HUE, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-saturation", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Saturation"), NULL, { "<alt><shift>T", NULL }, NULL,
    GIMP_LAYER_MODE_LCH_CHROMA, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-color", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Color"), NULL, { "<alt><shift>C", NULL }, NULL,
    GIMP_LAYER_MODE_LCH_COLOR, FALSE,
    GIMP_HELP_LAYER_MODE },
  { "layers-set-mode-luminosity", GIMP_ICON_TOOL_PENCIL,
    NC_("layers-action", "Layer Mode: Luminosity"), NULL, { "<alt><shift>Y", NULL }, NULL,
    GIMP_LAYER_MODE_LUMINANCE, FALSE,
    GIMP_HELP_LAYER_MODE }
};

/**
 * layers_actions_fix_tooltip:
 * @group:
 * @action:
 * @modifiers:
 *
 * Make layer alpha to selection click-shortcuts discoverable, at
 * least in theory.
 **/
static void
layers_actions_fix_tooltip (GimpActionGroup *group,
                            const gchar     *action,
                            GdkModifierType  modifiers)
{
  const gchar *old_hint;
  gchar       *new_hint;

  old_hint = gimp_action_group_get_action_tooltip (group,
                                                   action);
  new_hint = g_strconcat (old_hint,
                          "\n",
                          /* Will be followed with e.g. "Shift-Click
                             on thumbnail"
                           */
                          _("Shortcut: "),
                          gimp_get_mod_string (modifiers),
                          /* Will be prepended with a modifier key
                             string, e.g. "Shift"
                           */
                          _("-Click on thumbnail in Layers dockable"),
                          NULL);

  gimp_action_group_set_action_tooltip (group, action, new_hint);
  g_free (new_hint);
}

void
layers_actions_setup (GimpActionGroup *group)
{
  GdkDisplay      *display = gdk_display_get_default ();
  GdkModifierType  extend_mask;
  GdkModifierType  modify_mask;

  extend_mask =
    gdk_keymap_get_modifier_mask (gdk_keymap_get_for_display (display),
                                  GDK_MODIFIER_INTENT_EXTEND_SELECTION);
  modify_mask =
    gdk_keymap_get_modifier_mask (gdk_keymap_get_for_display (display),
                                  GDK_MODIFIER_INTENT_MODIFY_SELECTION);

  gimp_action_group_add_actions (group, "layers-action",
                                 layers_actions,
                                 G_N_ELEMENTS (layers_actions));

  gimp_action_group_add_string_actions (group, "layers-action",
                                        layers_adjustment_actions,
                                        G_N_ELEMENTS (layers_adjustment_actions),
                                        layers_new_adjustment_cmd_callback);

  gimp_action_group_add_toggle_actions (group, "layers-action",
                                        layers_toggle_actions,
                                        G_N_ELEMENTS (layers_toggle_actions));

  gimp_action_group_add_radio_actions (group, "layers-action",
                                       layers_blend_space_actions,
                                       G_N_ELEMENTS (layers_blend_space_actions),
                                       NULL, 0,
                                       layers_blend_space_cmd_callback);

  gimp_action_group_add_radio_actions (group, "layers-action",
                                       layers_composite_space_actions,
                                       G_N_ELEMENTS (layers_composite_space_actions),
                                       NULL, 0,
                                       layers_composite_space_cmd_callback);

  gimp_action_group_add_radio_actions (group, "layers-action",
                                       layers_composite_mode_actions,
                                       G_N_ELEMENTS (layers_composite_mode_actions),
                                       NULL, 0,
                                       layers_composite_mode_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_color_tag_actions,
                                      G_N_ELEMENTS (layers_color_tag_actions),
                                      layers_color_tag_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_mask_apply_actions,
                                      G_N_ELEMENTS (layers_mask_apply_actions),
                                      layers_mask_apply_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_mask_to_selection_actions,
                                      G_N_ELEMENTS (layers_mask_to_selection_actions),
                                      layers_mask_to_selection_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_alpha_to_selection_actions,
                                      G_N_ELEMENTS (layers_alpha_to_selection_actions),
                                      layers_alpha_to_selection_cmd_callback);

  layers_actions_fix_tooltip (group, "layers-alpha-selection-replace",
                              GDK_MOD1_MASK);
  layers_actions_fix_tooltip (group, "layers-alpha-selection-add",
                              extend_mask | GDK_MOD1_MASK);
  layers_actions_fix_tooltip (group, "layers-alpha-selection-subtract",
                              modify_mask | GDK_MOD1_MASK);
  layers_actions_fix_tooltip (group, "layers-alpha-selection-intersect",
                              extend_mask | modify_mask | GDK_MOD1_MASK);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_align_actions,
                                      G_N_ELEMENTS (layers_align_actions),
                                      layers_align_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_text_change_actions,
                                      G_N_ELEMENTS (layers_text_change_actions),
                                      layers_text_change_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_select_actions,
                                      G_N_ELEMENTS (layers_select_actions),
                                      layers_select_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_opacity_actions,
                                      G_N_ELEMENTS (layers_opacity_actions),
                                      layers_opacity_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_mode_actions,
                                      G_N_ELEMENTS (layers_mode_actions),
                                      layers_mode_cmd_callback);

  gimp_action_group_add_enum_actions (group, "layers-action",
                                      layers_set_mode_actions,
                                      G_N_ELEMENTS (layers_set_mode_actions),
                                      layers_set_mode_cmd_callback);

  items_actions_setup (group, "layers");
}

void
layers_actions_update (GimpActionGroup *group,
                       gpointer         data)
{
  GimpImage     *image              = action_data_get_image (data);
  GList         *layers             = NULL;
  GList         *iter               = NULL;
  GimpLayer     *layer              = NULL;
  gboolean       fs                 = FALSE;    /*  floating sel           */
  gboolean       ac                 = FALSE;    /*  Has selected channels  */
  gboolean       sel                = FALSE;
  gboolean       indexed            = FALSE;    /*  is indexed             */
  gboolean       lock_alpha         = TRUE;
  gboolean       can_lock_alpha     = FALSE;
  gboolean       has_rasterizable   = FALSE;
  gboolean       has_rasterized     = FALSE;
  gboolean       has_raster         = FALSE;
  gboolean       text_layer         = FALSE;
  gboolean       vector_layer       = FALSE;
  gboolean       bs_mutable         = FALSE; /* At least 1 selected layers' blend space is mutable.     */
  gboolean       cs_mutable         = FALSE; /* At least 1 selected layers' composite space is mutable. */
  gboolean       cm_mutable         = FALSE; /* At least 1 selected layers' composite mode is mutable.  */
  gboolean       next_mode          = TRUE;
  gboolean       prev_mode          = TRUE;
  gboolean       last_mode          = FALSE;
  gboolean       first_mode         = FALSE;

  gboolean       first_selected     = FALSE; /* First layer is selected  */
  gboolean       last_selected      = FALSE; /* Last layer is selected   */

  gboolean       have_masks         = FALSE; /* At least 1 selected layer has a mask.             */
  gboolean       have_no_masks      = FALSE; /* At least 1 selected layer has no mask.            */
  gboolean       have_no_groups     = FALSE; /* At least 1 selected layer is not a group.         */
  gboolean       can_merge_group    = FALSE; /* At least 1 selected layer can have layers in it.  */
  gboolean       have_writable      = FALSE; /* At least 1 selected layer has no contents lock.   */
  gboolean       have_prev          = FALSE; /* At least 1 selected layer has a previous sibling. */
  gboolean       have_next          = FALSE; /* At least 1 selected layer has a next sibling.     */
  gboolean       have_alpha         = FALSE; /* At least 1 selected layer has an alpha channel.   */
  gboolean       have_no_alpha      = FALSE; /* At least 1 selected layer has no alpha channel.   */

  gboolean       all_visible        = TRUE;
  gboolean       all_next_visible   = TRUE;
  gboolean       any_mask_shown     = FALSE;
  gboolean       any_mask_disabled  = FALSE;
  gboolean       all_writable       = TRUE;
  gboolean       all_movable        = TRUE;

  gint           n_selected_layers  = 0;
  gint           n_layers           = 0;
  gint           n_text_layers      = 0;


  if (image)
    {
      fs      = (gimp_image_get_floating_selection (image) != NULL);
      ac      = (gimp_image_get_selected_channels (image) != NULL);
      sel     = ! gimp_channel_is_empty (gimp_image_get_mask (image));
      indexed = (gimp_image_get_base_type (image) == GIMP_INDEXED);

      layers            = gimp_image_get_selected_layers (image);
      n_selected_layers = g_list_length (layers);
      n_layers          = gimp_image_get_n_layers (image);

      for (iter = layers; iter; iter = iter->next)
        {
          GimpLayerMode *modes;
          GimpLayerMode  mode;
          GList         *layer_list;
          GList         *iter2;
          gint           n_modes;
          gint           i = 0;

          /* have_masks and have_no_masks are not opposite. 3 cases are
           * possible: all layers have masks, none have masks, or some
           * have masks, and some none.
           */
          if (gimp_layer_get_mask (iter->data))
            {
              have_masks = TRUE;

              if (gimp_layer_get_show_mask (iter->data))
                any_mask_shown = TRUE;
              if (! gimp_layer_get_apply_mask (iter->data))
                any_mask_disabled = TRUE;
            }
          else
            {
              have_no_masks = TRUE;
            }

          if (! gimp_viewable_get_children (GIMP_VIEWABLE (iter->data)))
            have_no_groups = TRUE;

          /*  an adjustment layer looks like a group from the inside only  */
          if (gimp_viewable_takes_children (GIMP_VIEWABLE (iter->data)))
            can_merge_group = TRUE;

          if (! gimp_item_is_content_locked (GIMP_ITEM (iter->data), NULL))
            have_writable = TRUE;
          else
            all_writable  = FALSE;

          if (gimp_item_is_position_locked (GIMP_ITEM (iter->data), NULL))
            all_movable = FALSE;

          if (gimp_layer_can_lock_alpha (iter->data))
            {
              if (! gimp_layer_get_lock_alpha (iter->data))
                lock_alpha = FALSE;
              can_lock_alpha = TRUE;
            }

          mode = gimp_layer_get_mode (iter->data);
          modes = gimp_layer_mode_get_context_array (mode,
                                                     GIMP_LAYER_MODE_CONTEXT_LAYER,
                                                     &n_modes);
          while (i < (n_modes - 1) && modes[i] != mode)
            i++;
          g_free (modes);
          if (i >= n_modes - 1)
            next_mode = FALSE;
          else
            last_mode = TRUE;
          if (i <= 0)
            prev_mode = FALSE;
          else
            first_mode = TRUE;

          layer_list = gimp_item_get_container_iter (GIMP_ITEM (iter->data));
          iter2 = g_list_find (layer_list, iter->data);

          if (iter2)
            {
              GList *next_visible;

              if (gimp_item_get_index (iter2->data) == 0)
                first_selected = TRUE;
              if (gimp_item_get_index (iter2->data) == n_layers - 1)
                last_selected = TRUE;

              if (g_list_previous (iter2))
                have_prev = TRUE;

              if (g_list_next (iter2))
                have_next = TRUE;

              for (next_visible = g_list_next (iter2);
                   next_visible;
                   next_visible = g_list_next (next_visible))
                {
                  if (gimp_item_get_visible (next_visible->data))
                    {
                      /*  "next_visible" is actually "next_visible" and
                       *  "writable" and "not group"
                       */
                      if (gimp_item_is_content_locked (next_visible->data, NULL) ||
                          gimp_viewable_get_children (next_visible->data))
                        next_visible = NULL;

                      break;
                    }
                }

              if (! next_visible)
                all_next_visible = FALSE;
            }

          if (gimp_layer_mode_is_blend_space_mutable (mode))
            bs_mutable = TRUE;
          if (gimp_layer_mode_is_composite_space_mutable (mode))
            cs_mutable = TRUE;
          if (gimp_layer_mode_is_composite_mode_mutable (mode))
            cm_mutable = TRUE;

          if (! gimp_item_get_visible (iter->data))
            all_visible = FALSE;

          if (gimp_drawable_has_alpha (iter->data))
            have_alpha    = TRUE;
          else
            have_no_alpha = TRUE;

          if (GIMP_IS_TEXT_LAYER (iter->data))
            n_text_layers++;

          has_rasterizable = has_rasterizable || gimp_item_is_rasterizable (iter->data);
          has_rasterized   = has_rasterized || gimp_item_is_rasterized (iter->data);
          has_raster       = (gimp_item_is_rasterized (iter->data) ||
                              ! gimp_item_is_rasterizable (iter->data));
        }

      if (n_selected_layers == 1)
        {
          /* Special unique layer case. */
          const gchar *action = NULL;

          layer  = layers->data;
          switch (gimp_layer_get_blend_space (layer))
            {
            case GIMP_LAYER_COLOR_SPACE_AUTO:
              action = "layers-blend-space-auto"; break;
            case GIMP_LAYER_COLOR_SPACE_RGB_LINEAR:
              action = "layers-blend-space-rgb-linear"; break;
            case GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR:
              action = "layers-blend-space-rgb-non-linear"; break;
            case GIMP_LAYER_COLOR_SPACE_RGB_PERCEPTUAL:
              action = "layers-blend-space-rgb-perceptual"; break;
            default:
              action = NULL; break; /* can't happen */
            }

          if (action)
            gimp_action_group_set_action_active (group, action, TRUE);

          switch (gimp_layer_get_composite_space (layer))
            {
            case GIMP_LAYER_COLOR_SPACE_AUTO:
              action = "layers-composite-space-auto"; break;
            case GIMP_LAYER_COLOR_SPACE_RGB_LINEAR:
              action = "layers-composite-space-rgb-linear"; break;
            case GIMP_LAYER_COLOR_SPACE_RGB_NON_LINEAR:
              action = "layers-composite-space-rgb-non-linear"; break;
            case GIMP_LAYER_COLOR_SPACE_RGB_PERCEPTUAL:
              action = "layers-composite-space-rgb-perceptual"; break;
            default:
              action = NULL; break; /* can't happen */
            }

          if (action)
            gimp_action_group_set_action_active (group, action, TRUE);

          switch (gimp_layer_get_composite_mode (layer))
            {
            case GIMP_LAYER_COMPOSITE_AUTO:
              action = "layers-composite-mode-auto"; break;
            case GIMP_LAYER_COMPOSITE_UNION:
              action = "layers-composite-mode-union"; break;
            case GIMP_LAYER_COMPOSITE_CLIP_TO_BACKDROP:
              action = "layers-composite-mode-clip-to-backdrop"; break;
            case GIMP_LAYER_COMPOSITE_CLIP_TO_LAYER:
              action = "layers-composite-mode-clip-to-layer"; break;
            case GIMP_LAYER_COMPOSITE_INTERSECTION:
              action = "layers-composite-mode-intersection"; break;
            }

          gimp_action_group_set_action_active (group, action, TRUE);

          text_layer   = gimp_item_is_text_layer (GIMP_ITEM (layer));
          vector_layer = gimp_item_is_vector_layer (GIMP_ITEM (layer));
        }
    }

#define SET_VISIBLE(action,condition) \
        gimp_action_group_set_action_visible (group, action, (condition) != 0)
#define SET_SENSITIVE(action,condition) \
        gimp_action_group_set_action_sensitive (group, action, (condition) != 0, NULL)
#define SET_ACTIVE(action,condition) \
        gimp_action_group_set_action_active (group, action, (condition) != 0)
#define SET_LABEL(action,label) \
        gimp_action_group_set_action_label (group, action, label)

  SET_SENSITIVE ("layers-edit",             !ac && ((layer && !fs) || text_layer));
  SET_VISIBLE   ("layers-edit-text",        text_layer && !ac);
  SET_SENSITIVE ("layers-edit-text",        text_layer && !ac);
  SET_VISIBLE   ("layers-edit-vector",      vector_layer && !ac);
  SET_SENSITIVE ("layers-edit-attributes",  layer && !fs && !ac);

  if (layer && gimp_layer_is_floating_sel (layer))
    {
      SET_LABEL ("layers-new",             C_("layers-action", "To _New Layer"));
      SET_LABEL ("layers-new-last-values", C_("layers-action", "To _New Layer"));
    }
  else
    {
      SET_LABEL ("layers-new",             C_("layers-action", "_New Layer..."));
      SET_LABEL ("layers-new-last-values", C_("layers-action", "_New Layer"));
    }

  SET_SENSITIVE ("layers-new",              image);
  SET_SENSITIVE ("layers-new-last-values",  image);
  SET_SENSITIVE ("layers-new-from-visible", image);
  SET_SENSITIVE ("layers-new-group",        image && !indexed && !fs);
  SET_SENSITIVE ("layers-group",            n_selected_layers > 0 && !indexed && !fs && !ac);
  SET_SENSITIVE ("layers-via-copy",         n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-via-cut",          n_selected_layers > 0 && !fs && !ac && sel && all_writable && have_no_groups);
  SET_SENSITIVE ("layers-match-light",      n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-duplicate",        n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-delete",           n_selected_layers > 0 && !ac);

  {
    gboolean groups = FALSE;

    for (iter = layers; iter && ! groups; iter = iter->next)
      groups = (gimp_viewable_get_children (iter->data) != NULL);

    SET_SENSITIVE ("layers-ungroup",        groups && !fs);
  }
  SET_SENSITIVE ("layers-style-copy",       layer && !fs && !ac && layers_has_style (layer));
  SET_SENSITIVE ("layers-style-clear",      layer && !fs && !ac && layers_has_style (layer));
  SET_SENSITIVE ("layers-style-paste",      n_selected_layers > 0 && !fs && !ac && layers_style_is_copied ());

  {
    static const gchar *aligns[] =
    {
      "layers-align-left", "layers-align-center", "layers-align-right",
      "layers-align-top", "layers-align-middle", "layers-align-bottom",
      "layers-align-both"
    };
    static const gchar *texts[] =
    {
      "layers-text-upper", "layers-text-lower", "layers-text-title",
      "layers-text-larger", "layers-text-smaller", "layers-text-left",
      "layers-text-center", "layers-text-right", "layers-text-fill"
    };
    gint i;

    for (i = 0; i < G_N_ELEMENTS (aligns); i++)
      SET_SENSITIVE (aligns[i], n_selected_layers > 0 && !fs && !ac);

    for (i = 0; i < G_N_ELEMENTS (texts); i++)
      SET_SENSITIVE (texts[i], n_text_layers > 0 && !ac);

    SET_SENSITIVE ("layers-distribute-horizontal", n_selected_layers > 2 && !ac);
    SET_SENSITIVE ("layers-distribute-vertical",   n_selected_layers > 2 && !ac);
    SET_SENSITIVE ("layers-text-replace",          n_layers > 0 && !ac);
  }

  SET_SENSITIVE ("layers-select-all",       n_layers > 0 && !fs);
  SET_SENSITIVE ("layers-activate",         n_selected_layers == 1 && !fs);

  SET_SENSITIVE ("layers-mode-first",       n_selected_layers > 0 && !ac && first_mode);
  SET_SENSITIVE ("layers-mode-last",        n_selected_layers > 0 && !ac && last_mode);
  SET_SENSITIVE ("layers-mode-previous",    n_selected_layers > 0 && !ac && prev_mode);
  SET_SENSITIVE ("layers-mode-next",        n_selected_layers > 0 && !ac && next_mode);

  SET_SENSITIVE ("layers-select-top",       n_layers > 0 && !fs && (n_selected_layers == 0 || have_prev));
  SET_SENSITIVE ("layers-select-bottom",    n_layers > 0 && !fs && (n_selected_layers == 0 || have_next));
  SET_SENSITIVE ("layers-select-previous",  n_selected_layers > 0 && !fs && !ac && have_prev);
  SET_SENSITIVE ("layers-select-next",      n_selected_layers > 0 && !fs && !ac && have_next);

  SET_SENSITIVE ("layers-raise",            n_selected_layers > 0 && !fs && !ac && have_prev && !first_selected);
  SET_SENSITIVE ("layers-raise-to-top",     n_selected_layers > 0 && !fs && !ac && have_prev);
  SET_SENSITIVE ("layers-lower",            n_selected_layers > 0 && !fs && !ac && have_next && !last_selected);
  SET_SENSITIVE ("layers-lower-to-bottom",  n_selected_layers > 0 && !fs && !ac && have_next);

  SET_VISIBLE   ("layers-anchor",            fs && !ac);
  SET_VISIBLE   ("layers-merge-down",        !fs);
  SET_SENSITIVE ("layers-merge-down",        n_selected_layers > 0 && !fs && !ac && all_visible && all_next_visible);
  SET_VISIBLE   ("layers-merge-down-button", !fs);
  SET_SENSITIVE ("layers-merge-down-button", n_selected_layers > 0 && !fs && !ac);
  SET_VISIBLE   ("layers-merge-group",       can_merge_group);
  SET_SENSITIVE ("layers-merge-group",       n_selected_layers && !fs && !ac && can_merge_group);
  SET_SENSITIVE ("layers-merge-layers",      n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-flatten-image",     !fs && !ac);

  SET_VISIBLE   ("layers-rasterize",         has_rasterizable);
  SET_VISIBLE   ("layers-revert-rasterize",  has_rasterized);

  SET_VISIBLE   ("layers-text-to-path",      n_text_layers > 0 && !ac);
  SET_VISIBLE   ("layers-text-along-path",   text_layer && !ac);

  SET_SENSITIVE ("layers-resize",          n_selected_layers == 1 && all_writable && all_movable && !ac && has_raster);
  SET_SENSITIVE ("layers-resize-to-image", all_writable && all_movable && !ac && has_raster);
  SET_SENSITIVE ("layers-scale",           n_selected_layers == 1 && all_writable && all_movable && !ac);

  SET_SENSITIVE ("layers-crop-to-selection", all_writable && all_movable && sel);
  SET_SENSITIVE ("layers-crop-to-content",   all_writable && all_movable);

  SET_SENSITIVE ("layers-alpha-add",    all_writable && have_no_groups && !fs && have_no_alpha);
  SET_SENSITIVE ("layers-alpha-remove", all_writable && have_no_groups && !fs && have_alpha);

  SET_SENSITIVE ("layers-lock-alpha", can_lock_alpha);
  SET_ACTIVE    ("layers-lock-alpha", lock_alpha);

  SET_SENSITIVE ("layers-blend-space-auto",           n_selected_layers && bs_mutable);
  SET_SENSITIVE ("layers-blend-space-rgb-linear",     n_selected_layers && bs_mutable);
  SET_SENSITIVE ("layers-blend-space-rgb-non-linear", n_selected_layers && bs_mutable);
  SET_SENSITIVE ("layers-blend-space-rgb-perceptual", n_selected_layers && bs_mutable);

  SET_SENSITIVE ("layers-composite-space-auto",           n_selected_layers && cs_mutable);
  SET_SENSITIVE ("layers-composite-space-rgb-linear",     n_selected_layers && cs_mutable);
  SET_SENSITIVE ("layers-composite-space-rgb-non-linear", n_selected_layers && cs_mutable);
  SET_SENSITIVE ("layers-composite-space-rgb-perceptual", n_selected_layers && cs_mutable);

  SET_SENSITIVE ("layers-composite-mode-auto",             n_selected_layers && cm_mutable);
  SET_SENSITIVE ("layers-composite-mode-union",            n_selected_layers && cm_mutable);
  SET_SENSITIVE ("layers-composite-mode-clip-to-backdrop", n_selected_layers && cm_mutable);
  SET_SENSITIVE ("layers-composite-mode-clip-to-layer",    n_selected_layers && cm_mutable);
  SET_SENSITIVE ("layers-composite-mode-intersection",     n_selected_layers && cm_mutable);

  SET_SENSITIVE ("layers-mask-add",             n_selected_layers > 0 && !fs && !ac && have_no_masks);
  SET_SENSITIVE ("layers-mask-add-button",      n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-mask-add-quick",       n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-mask-from-selection",  n_selected_layers > 0 && !fs && !ac && have_no_masks && sel);
  SET_SENSITIVE ("layers-mask-add-last-values", n_selected_layers > 0 && !fs && !ac && have_no_masks);

  SET_SENSITIVE ("layers-mask-apply",  have_writable && !fs && !ac && have_masks && have_no_groups && has_raster);
  SET_SENSITIVE ("layers-mask-delete", n_selected_layers > 0 && !fs && !ac && have_masks);

  SET_SENSITIVE ("layers-mask-edit",    n_selected_layers == 1 && !fs && !ac && have_masks);
  SET_SENSITIVE ("layers-mask-show",    n_selected_layers > 0 && !fs && !ac && have_masks);
  SET_SENSITIVE ("layers-mask-disable", n_selected_layers > 0 && !fs && !ac && have_masks);

  SET_ACTIVE ("layers-mask-edit",    n_selected_layers == 1 && have_masks && gimp_layer_get_edit_mask (layers->data));
  SET_ACTIVE ("layers-mask-show",    any_mask_shown);
  SET_ACTIVE ("layers-mask-disable", any_mask_disabled);

  SET_SENSITIVE ("layers-mask-selection-replace",   n_selected_layers && !fs && !ac && have_masks);
  SET_SENSITIVE ("layers-mask-selection-add",       n_selected_layers && !fs && !ac && have_masks);
  SET_SENSITIVE ("layers-mask-selection-subtract",  n_selected_layers && !fs && !ac && have_masks);
  SET_SENSITIVE ("layers-mask-selection-intersect", n_selected_layers && !fs && !ac && have_masks);

  SET_SENSITIVE ("layers-alpha-selection-replace",   n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-alpha-selection-add",       n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-alpha-selection-subtract",  n_selected_layers > 0 && !fs && !ac);
  SET_SENSITIVE ("layers-alpha-selection-intersect", n_selected_layers > 0 && !fs && !ac);

  SET_SENSITIVE ("layers-clipping-mask",
                 n_selected_layers > 0 && !fs && !ac &&
                 (gimp_layer_is_clipped (layers->data) ||
                  gimp_image_can_clip_layers (image, layers)));
  SET_SENSITIVE ("layers-separate-frequencies",
                 n_selected_layers == 1 && !fs && !ac && ! indexed &&
                 have_no_groups && ! GIMP_IS_GROUP_LAYER (layers->data));
  SET_SENSITIVE ("layers-dodge-burn",       image && !fs && ! indexed);
  SET_SENSITIVE ("layers-luminosity-masks", image && !fs);
  SET_SENSITIVE ("layers-comps",            image);
  SET_SENSITIVE ("layers-make-editable",    image && !fs);
  SET_SENSITIVE ("layers-reimagine",        image);

  for (gint i = 0; i < G_N_ELEMENTS (layers_adjustment_actions); i++)
    {
      const gchar *operation = layers_adjustment_actions[i].value;
      const gchar *reason    = NULL;

      if (indexed)
        reason = _("This does not work in an image with indexed colors.");
      else if (image                                         &&
               gimp_image_get_base_type (image) == GIMP_GRAY &&
               (! strcmp (operation, "gimp:hue-saturation")    ||
                ! strcmp (operation, "gimp:color-balance")     ||
                ! strcmp (operation, "gimp:color-warper")      ||
                ! strcmp (operation, "gegl:color-temperature") ||
                ! strcmp (operation, "gegl:mono-mixer")        ||
                ! strcmp (operation, "gimp:selective-color")   ||
                ! strcmp (operation, "gimp:color-lookup")      ||
                ! strcmp (operation, "gimp:gradient-map")      ||
                ! strcmp (operation, "gimp:colorize")))
        reason = _("This does not work in a grayscale image.");

      gimp_action_group_set_action_sensitive (group,
                                              layers_adjustment_actions[i].name,
                                              image && ! fs && ! reason,
                                              reason);
    }

#undef SET_VISIBLE
#undef SET_SENSITIVE
#undef SET_ACTIVE
#undef SET_LABEL

  items_actions_update (group, "layers", layers);
}
