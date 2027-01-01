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

/* remove-object.h — Removes what is selected from a photo, in the background.
 *
 * exports: remove_object_start(), remove_object_get_model()
 * used_by: app/actions/edit-commands.c → edit_remove_object_cmd_callback,
 *          app/actions/layers-commands.c → layers_make_editable_cmd_callback
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | remove people | created
 */

#pragma once


/*  @model is NULL if the user does not want to download it, or can't  */
typedef void (* RemoveObjectModelFunc) (GimpDisplay *display,
                                        const gchar *model);


void   remove_object_start     (GimpDisplay           *display,
                                gboolean               reimagine);

/*  The model that remove_object_get_model() would give, NULL if it has to be
 *  downloaded first
 */
gchar * remove_object_find_model (void);

/*  Asks before a download, above @parent or the window of @display if that is
 *  NULL. Only calls @func while @display is open
 */
void   remove_object_get_model (GimpDisplay           *display,
                                GtkWidget             *parent,
                                RemoveObjectModelFunc  func);

/*  For the list of optional features. @reimagine is the AI, else what continues
 *  the surroundings
 */
void     remove_object_get_download    (gboolean       reimagine,
                                        gint64        *needed,
                                        gint64        *installed);
gboolean remove_object_download_now    (gboolean       reimagine,
                                        gint          *megabytes,
                                        GCancellable  *cancellable,
                                        GError       **error);
gboolean remove_object_remove_download (gboolean       reimagine,
                                        GError       **error);
gboolean remove_object_is_busy         (void);
