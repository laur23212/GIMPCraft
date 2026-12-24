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

/* gimpimage-titles.h — Titles with a finished style.
 *
 * exports: see below
 * used_by: app/display/gimpeasytitles.c, app/text/gimptextlayer.c,
 *          app/tests/test-photo-jobs.c
 * related: app/operations/gimptitlestyle.h
 * rules:   A title is a text layer with the effect "gimp:title-style", the text
 *          can always be changed.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 */

#pragma once


/*  The style of a text layer, or -1  */
gint        gimp_layer_get_title_style  (GimpLayer   *layer);
/*  @style can be -1, for none. @name is for the effect.  */
void        gimp_layer_set_title_style  (GimpLayer   *layer,
                                         gint         style,
                                         const gchar *name);
/*  After the font size has changed  */
void        gimp_layer_sync_title_style (GimpLayer   *layer);

/*  In the middle, where there is no other text yet  */
GimpLayer * gimp_image_add_title        (GimpImage   *image,
                                         GimpContext *context,
                                         gint         style,
                                         const gchar *name,
                                         const gchar *text);
