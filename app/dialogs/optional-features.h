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
/* optional-features.h — The features which are downloaded only when wanted.
 *
 * exports: see below
 * used_by: app/dialogs/welcome-dialog.c, dialogs-constructors.c,
 *          select-subject.c, remove-object.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | optional features | created
 */

#pragma once


typedef enum
{
  OPTIONAL_FEATURE_SELECT_SUBJECT,
  OPTIONAL_FEATURE_REMOVE,
  OPTIONAL_FEATURE_REMOVE_AI,
  OPTIONAL_FEATURE_FILL,
  OPTIONAL_FEATURE_CHAT,
  N_OPTIONAL_FEATURES
} OptionalFeature;


/*  The list, with what installs and removes them. What was started goes on when
 *  the list is closed
 */
GtkWidget * optional_features_list_new      (Gimp            *gimp);
GtkWidget * optional_features_dialog_create (Gimp            *gimp);

/*  Is the list downloading or removing it, or about to?  */
gboolean    optional_features_is_working    (OptionalFeature  feature);

/*  Deletes a download, also what there is of it. No error if it is not there  */
gboolean    optional_features_delete_file   (const gchar     *path,
                                             GError         **error);
