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

/* gimpimage-editable.h — Takes a flat picture apart into texts and elements.
 *
 * exports: gimp_image_make_editable(), gimp_editable_look_async(),
 *          gimp_editable_apply(), gimp_editable_free()
 * used_by: app/dialogs/take-apart.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | in a thread
 */

#pragma once


typedef struct _GimpEditable GimpEditable;

typedef struct
{
  gint        n_texts;
  gint        n_elements;
  GimpLayer  *background;
} GimpEditableResult;


GimpAsync * gimp_editable_look_async (GimpImage           *image,
                                      const gchar         *fill_model,
                                      gboolean             any_font,
                                      gint                *percent);
gboolean    gimp_editable_apply      (GimpEditable        *editable,
                                      GimpImage           *image,
                                      GimpContext         *context,
                                      GimpEditableResult  *result);
void        gimp_editable_free       (GimpEditable        *editable);

/*  waits until it is done  */
gboolean    gimp_image_make_editable (GimpImage           *image,
                                      GimpContext         *context,
                                      const gchar         *fill_model,
                                      gboolean             any_font,
                                      GimpEditableResult  *result);
