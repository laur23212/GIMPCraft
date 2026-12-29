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

#pragma once


/*  To be called for every press of the first mouse button. Returns TRUE
 *  when it was the second click on a text, which is edited now.
 */
/*  With @coords the cursor goes there, else all words are selected  */
void       gimp_display_shell_text_edit  (GimpDisplayShell     *shell,
                                          GimpLayer            *layer,
                                          const GimpCoords     *coords);
/*  Back to the Move tool, if that is where the typing began  */
gboolean   gimp_display_shell_text_done  (GimpDisplayShell     *shell);

/*  Asks for a photo for an empty frame  */
void       gimp_display_shell_fill_frame (GimpDisplayShell     *shell,
                                          GimpLayer            *frame);

gboolean   gimp_display_shell_text_click (GimpDisplayShell     *shell,
                                          const GdkEventButton *event,
                                          const GimpCoords     *coords);
