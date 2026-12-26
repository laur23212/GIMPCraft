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

/* select-subject.h — Selects the subject of an image in the background.
 *
 * exports: select_subject_start()
 * used_by: app/actions/select-commands.c → select_subject_cmd_callback
 *          app/tools/gimppaintselecttool.c → gimp_paint_select_tool_find_object
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | created
 */

#pragma once


void   select_subject_start (GimpDisplay    *display,
                             GeglBuffer     *colors,
                             gint            colors_x,
                             gint            colors_y,
                             GeglBuffer     *guide,
                             GimpChannelOps  operation,
                             gboolean        fine);

/*  For the list of optional features  */
void     select_subject_get_download    (gint64        *needed,
                                         gint64        *installed);
gboolean select_subject_download_now    (gint          *megabytes,
                                         GCancellable  *cancellable,
                                         GError       **error);
gboolean select_subject_remove_download (GError       **error);
gboolean select_subject_is_busy         (void);
