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

/* gimpimage-pro-jobs.h — What professionals set up by hand, in one step.
 *
 * exports: see below
 * used_by: app/actions/layers-commands.c, app/dialogs/layer-comps-dialog.c
 * rules:   Every job is one step to undo, and leaves only normal layers and
 *          channels behind, so other programs can open the result.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#pragma once


/*  Splits the layer in a group with its colors below and its texture on top,
 *  which look the same together. The layer stays below the group.
 */
GimpLayer * gimp_image_separate_frequencies (GimpImage    *image,
                                             GimpDrawable *drawable,
                                             gdouble       radius);

/*  A gray layer that changes nothing until it is painted on  */
GimpLayer * gimp_image_add_dodge_burn_layer (GimpImage    *image);

/*  Three channels each for the lights, the midtones and the darks  */
void        gimp_image_add_luminosity_masks (GimpImage    *image);

/*  The layers are only seen where the one below them is. Returns FALSE if there
 *  is none.
 */
gboolean    gimp_image_can_clip_layers      (GimpImage    *image,
                                             GList        *layers);
gboolean    gimp_image_clip_layers          (GimpImage    *image,
                                             GList        *layers);
gboolean    gimp_layer_is_clipped           (GimpLayer    *layer);
void        gimp_image_release_layers       (GimpImage    *image,
                                             GList        *layers);

/*  Layer comps: which layers are visible, where they are and how they are
 *  mixed, under a name. Saved in XCF files.
 */
GList     * gimp_image_get_layer_comps      (GimpImage    *image);
void        gimp_image_save_layer_comp      (GimpImage    *image,
                                             const gchar  *name);
void        gimp_image_delete_layer_comp    (GimpImage    *image,
                                             const gchar  *name);
gboolean    gimp_image_apply_layer_comp     (GimpImage    *image,
                                             const gchar  *name);
