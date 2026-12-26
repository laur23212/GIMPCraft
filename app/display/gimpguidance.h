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
/* gimpguidance.h — Short tips for those who are new. They are read once, and then
 *                  they are out of the way.
 *
 * exports: see below
 * used_by: app/display/gimpeasypanel.c, gimpreimaginebox.c,
 *          gimpdisplayshell-fillbox.c, gimpdisplayshell-tip.c
 * rules:   Never a window that has to be closed, and never take the focus.
 *          The names of the tips are saved, do not change them.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | guidance | created
 */

#pragma once


/*  One line, and @more after a click. "Got it" leaves only a small button that
 *  brings it back. The same when tips are switched off in the View menu
 */
GtkWidget * gimp_guidance_new        (GimpDisplayConfig *config,
                                      const gchar       *name,
                                      const gchar       *text,
                                      const gchar       *more);

/*  A button that shows @text as long as it is needed  */
GtkWidget * gimp_guidance_button_new (const gchar       *title,
                                      const gchar       *text);

/*  How often it was shown, or a large number after "Got it"  */
#define GIMP_GUIDANCE_READ 9

gint        gimp_guidance_get_count  (GimpDisplayConfig *config,
                                      const gchar       *name);
void        gimp_guidance_set_count  (GimpDisplayConfig *config,
                                      const gchar       *name,
                                      gint               count);
