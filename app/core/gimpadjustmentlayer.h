/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpadjustmentlayer.h
 *
 * exports:  GimpAdjustmentLayer, gimp_adjustment_layer_new(),
 *           gimp_adjustment_layer_add_new(),
 *           gimp_adjustment_layer_new_from_group(),
 *           gimp_adjustment_layer_get_filter(),
 *           gimp_adjustment_layer_set_bounds(),
 *           gimp_adjustment_layer_cover_canvas(),
 *           gimp_adjustment_layer_render_backdrop()
 * used_by:  actions/layers-commands.c, actions/layers-actions.c,
 *           core/gimpimage.c, core/gimpimage-merge.c, core/gimpitemtree.c,
 *           core/gimpdrawablefilter.c, core/gimpadjustmentlayerundo.c,
 *           core/gimpdrawable-histogram.c, tools/gimpfiltertool.c,
 *           xcf/xcf-load.c, xcf/xcf-save.c, tests/test-adjustment-layer.c
 * related:  core/gimpgrouplayer.c, core/gimpdrawablefilter.c
 * rules:    never has children; its rectangle always covers the canvas
 * agent:    claude-opus-5-6 | anthropic | 2026-12-23 | adjustment layers | created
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

#pragma once

#include "gimpgrouplayer.h"


/*  The rectangle of an adjustment layer in an XCF file, "x y width height"  */
#define GIMP_ADJUSTMENT_LAYER_PARASITE "gimpcraft-adjustment-layer"


#define GIMP_TYPE_ADJUSTMENT_LAYER (gimp_adjustment_layer_get_type ())
G_DECLARE_FINAL_TYPE (GimpAdjustmentLayer,
                      gimp_adjustment_layer,
                      GIMP, ADJUSTMENT_LAYER,
                      GimpGroupLayer)


GimpLayer          * gimp_adjustment_layer_new             (GimpImage           *image,
                                                            const gchar         *name,
                                                            const gchar         *operation,
                                                            const gchar         *icon_name);
GimpLayer          * gimp_adjustment_layer_add_new         (GimpImage           *image,
                                                            const gchar         *name,
                                                            const gchar         *operation,
                                                            const gchar         *icon_name);
GimpLayer          * gimp_adjustment_layer_new_from_group  (GimpLayer           *group,
                                                            const GeglRectangle *bounds);

GimpDrawableFilter * gimp_adjustment_layer_get_filter      (GimpAdjustmentLayer *layer);

void                 gimp_adjustment_layer_set_bounds      (GimpAdjustmentLayer *layer,
                                                            const GeglRectangle *bounds);
void                 gimp_adjustment_layer_cover_canvas    (GimpAdjustmentLayer *layer);

GeglBuffer         * gimp_adjustment_layer_render_backdrop (GimpAdjustmentLayer *layer,
                                                            const GeglRectangle *rect);
