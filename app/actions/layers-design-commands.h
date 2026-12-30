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

#pragma once


typedef enum
{
  LAYERS_ALIGN_LEFT,
  LAYERS_ALIGN_CENTER,
  LAYERS_ALIGN_RIGHT,
  LAYERS_ALIGN_TOP,
  LAYERS_ALIGN_MIDDLE,
  LAYERS_ALIGN_BOTTOM,
  LAYERS_ALIGN_BOTH,           /*  the middle, in both directions  */
  LAYERS_DISTRIBUTE_HORIZONTAL,
  LAYERS_DISTRIBUTE_VERTICAL
} LayersAlign;

typedef enum
{
  LAYERS_TEXT_UPPER,
  LAYERS_TEXT_LOWER,
  LAYERS_TEXT_TITLE,
  LAYERS_TEXT_LARGER,
  LAYERS_TEXT_SMALLER,
  LAYERS_TEXT_LEFT,
  LAYERS_TEXT_CENTER,
  LAYERS_TEXT_RIGHT,
  LAYERS_TEXT_FILL
} LayersTextChange;


void       layers_align_cmd_callback        (GimpAction *action,
                                             GVariant   *value,
                                             gpointer    data);
void       layers_text_change_cmd_callback  (GimpAction *action,
                                             GVariant   *value,
                                             gpointer    data);
void       layers_text_replace_cmd_callback (GimpAction *action,
                                             GVariant   *value,
                                             gpointer    data);
void       layers_style_copy_cmd_callback   (GimpAction *action,
                                             GVariant   *value,
                                             gpointer    data);
void       layers_style_paste_cmd_callback  (GimpAction *action,
                                             GVariant   *value,
                                             gpointer    data);
void       layers_style_clear_cmd_callback  (GimpAction *action,
                                             GVariant   *value,
                                             gpointer    data);

void       layers_match_light_cmd_callback  (GimpAction *action,
                                             GVariant   *value,
                                             gpointer    data);

gboolean   layers_has_style                 (GimpLayer  *layer);
gboolean   layers_style_is_copied           (void);
