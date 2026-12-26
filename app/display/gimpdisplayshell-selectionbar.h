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

/* gimpdisplayshell-selectionbar.h — A bar with the next steps, next to the
 *                                   selection.
 *
 * exports: gimp_display_shell_selection_bar_connect, …_disconnect, …_update,
 *          …_free, gimp_selection_bar_place,
 *          gimp_selection_bar_set_quiet
 * used_by: gimpdisplayshell.c, gimpdisplayshell-handlers.c,
 *          gimpdisplayshell-grab.c, gimpdisplayshell-appearance.c,
 *          gimpdisplayshell-fillbox.c, gimpeasyportrait.c, gimpeasypanel.c,
 *          app/tests/test-selection-bar.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | selection bar | created
 */

#pragma once


void   gimp_display_shell_selection_bar_connect    (GimpDisplayShell   *shell,
                                                    GimpImage          *image);
void   gimp_display_shell_selection_bar_disconnect (GimpDisplayShell   *shell,
                                                    GimpImage          *image);

/*  To be called when the bar may have to show, move or hide. Cheap, the work
 *  is done later, once.
 */
void   gimp_display_shell_selection_bar_update     (GimpDisplayShell   *shell);

void   gimp_display_shell_selection_bar_free       (GimpDisplayShell   *shell);

/*  While a job of Easy Mode uses the selection, other next steps only confuse  */
void   gimp_selection_bar_set_quiet                (GimpImage          *image,
                                                    gboolean            quiet);

/*  Where the bar goes, in pixels of the view. FALSE if nothing of the
 *  selection is in the view.
 */
gboolean gimp_selection_bar_place                  (const GdkRectangle *selection,
                                                    gint                view_width,
                                                    gint                view_height,
                                                    gint                bar_width,
                                                    gint                bar_height,
                                                    gint               *x,
                                                    gint               *y);
