/* GIMP - The GNU Image Manipulation Program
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

/* gimpaichat.h — Shows and hides the chat with the assistant on this computer.
 *
 * exports: see below
 * used_by: app/gui/gui.c, app/actions/edit-commands.c, gimptooloptionsbar.c,
 *          gimpstudioheader.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | ask qwen | created
 */

#pragma once


void        gimp_ai_chat_init       (Gimp *gimp);
void        gimp_ai_chat_exit       (Gimp *gimp);

/*  Is the window there now?  */
gboolean    gimp_ai_chat_is_open    (Gimp *gimp);
void        gimp_ai_chat_set_open   (Gimp     *gimp,
                                     gboolean  open);

/*  A button for a bar. It is only visible while there is an assistant  */
GtkWidget * gimp_ai_chat_button_new (Gimp *gimp);
