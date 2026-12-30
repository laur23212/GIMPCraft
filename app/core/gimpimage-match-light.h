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

/* gimpimage-match-light.h — A picture on a page gets its light, or other colors.
 *
 * exports: see below
 * used_by: app/actions/layers-design-commands.c, app/display/gimpstudiobar.c
 * related: app/operations/gimpmatchlight.c has the math
 * rules:   The picture itself stays unchanged: it is an effect of the layer. One
 *          step to undo. There is never more than one on a layer.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#pragma once


/*  Looks at what is behind the layer now. If it was moved, call it again. FALSE
 *  if nothing is behind it. @strength is from 0 to 100, or negative for the one
 *  that it has, or the usual one.
 */
gboolean gimp_layer_match_light              (GimpLayer *layer,
                                              gdouble    strength);
void     gimp_layer_unmatch_light            (GimpLayer *layer);

/*  FALSE if it has not been matched  */
gboolean gimp_layer_get_match_light_strength (GimpLayer *layer,
                                              gdouble   *strength);
void     gimp_layer_set_match_light_strength (GimpLayer *layer,
                                              gdouble    strength,
                                              gboolean   push_undo);

/*  Other colors for a drawing. @hue is from -180 to 180, @strong and @light from
 *  -100 to 100. All of them 0.0 takes the effect away.
 */
void     gimp_layer_get_recolor              (GimpLayer *layer,
                                              gdouble   *hue,
                                              gdouble   *strong,
                                              gdouble   *light);
void     gimp_layer_set_recolor              (GimpLayer *layer,
                                              gdouble    hue,
                                              gdouble    strong,
                                              gdouble    light,
                                              gboolean   push_undo);
