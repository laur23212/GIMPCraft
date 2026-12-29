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

/* gimp-session-files.h — Deletes what is only of use while GIMP runs.
 *
 * exports: gimp_session_files_init(), gimp_session_files_exit(),
 *          gimp_session_files_add_copy(), gimp_session_files_discard_backup(),
 *          gimp_session_files_is_alone()
 * used_by: app/app.c, app/gui/gimpautosave.c, app/widgets/gimpdnd.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | leftover files | created
 */

#pragma once


void       gimp_session_files_init           (Gimp        *gimp,
                                              const gchar *backtrace_file);
void       gimp_session_files_exit           (void);

void       gimp_session_files_add_copy       (GFile       *copy);
gboolean   gimp_session_files_is_alone       (void);
gboolean   gimp_session_files_discard_backup (GFile       *folder);
