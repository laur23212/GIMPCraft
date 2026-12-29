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

/* gimpdisplayshell-fillbox.h — The box for AI Fill, on the picture.
 *
 * exports: gimp_display_shell_fill_box_open, …_remove, …_close, …_place, …_drop
 * used_by: gimpdisplayshell-selectionbar.c, gimpdisplayshell.c,
 *          gimpdisplayshell-dnd.c, app/actions/edit-commands.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai fill box | created
 */

#pragma once


/*  Also puts the cursor in it if it is open already  */
void   gimp_display_shell_fill_box_open  (GimpDisplayShell   *shell);

/*  Opens it and removes what is selected. FALSE if nothing was done, because
 *  it is small or there is no model which draws
 */
gboolean   gimp_display_shell_fill_box_remove (GimpDisplayShell *shell);

/*  Stops the fill if there is one  */
void   gimp_display_shell_fill_box_close (GimpDisplayShell   *shell);

/*  Shows it next to the selection, which is in pixels of the view. %NULL if
 *  there is none. Only to be called while shell->fill_box is there.
 */
void   gimp_display_shell_fill_box_place (GimpDisplayShell   *shell,
                                          const GdkRectangle *selection);

/*  Pictures that are dropped on the box show the AI what to draw. FALSE if
 *  the box is not there, @x and @y are in pixels of the view
 */
gboolean   gimp_display_shell_fill_box_drop (GimpDisplayShell *shell,
                                             gint              x,
                                             gint              y,
                                             GList            *uri_list);
gboolean   gimp_display_shell_fill_box_is_at (GimpDisplayShell *shell,
                                              gint              x,
                                              gint              y);
