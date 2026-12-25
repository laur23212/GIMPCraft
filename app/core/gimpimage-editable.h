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

/* gimpimage-editable.h — Makes layers and texts out of a flat picture.
 *
 * exports: GimpEditableResult, gimp_image_make_editable()
 * used_by: app/actions/layers-commands.c, app/tests/test-editable.c
 * related: app/core/gimptextfinder.h, app/core/gimpobjectfinder.h
 * rules:   One step to undo. The picture itself is only hidden. Before anything
 *          is moved the result has to look like the picture.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | editable pictures | created
 */

#pragma once


typedef struct
{
  gint        n_texts;
  gint        n_elements;
  GimpLayer  *background;
} GimpEditableResult;


/*  @fill_model: the file of the network that draws what is behind something, see
 *  gimp_photo_filler_fill_async(). Without it, it is guessed from the texture
 */
gboolean   gimp_image_make_editable (GimpImage           *image,
                                     GimpContext         *context,
                                     const gchar         *fill_model,
                                     GimpProgress        *progress,
                                     GimpEditableResult  *result);
