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

/* gimpimage-assistant.h — The tools of Easy Mode, for an assistant that is told
 *                         in words what to do.
 *
 * exports: see below
 * used_by: pdb/groups/assistant.pdb
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | ask qwen | created
 */

#pragma once


#define GIMP_ASSISTANT_ERROR (gimp_assistant_error_quark ())

GQuark     gimp_assistant_error_quark      (void) G_GNUC_CONST;

/*  @what is "subject", "hair", "clothes" or "object". For an object, @box is the
 *  place where it is. @person counts from 1 on the left, 0 is everyone. This can
 *  take a minute
 */
gboolean   gimp_image_assistant_select     (GimpImage            *image,
                                            const gchar          *what,
                                            const GeglRectangle  *box,
                                            gint                  person,
                                            GError              **error);

/*  @job is one of gimp_image_assistant_get_jobs(). @color can be NULL, 1.0 is
 *  the usual @amount. Selects what it needs, if nothing is selected. Returns what
 *  to tell afterwards, or NULL
 */
gchar    * gimp_image_assistant_do         (GimpImage            *image,
                                            GimpContext          *context,
                                            const gchar          *job,
                                            GeglColor            *color,
                                            gdouble               amount,
                                            gint                  person,
                                            GError              **error);

/*  @kind is "light", "hue", "blur", "sharpen", "grain" or "vignette", @settings
 *  are "name=number;...", what they are now for light plus the number. Changes what
 *  is selected, or the whole photo with its background
 */
gboolean   gimp_image_assistant_adjust     (GimpImage            *image,
                                            const gchar          *kind,
                                            const gchar          *settings,
                                            GError              **error);

/*  Puts @picture behind the subject, and gives the subject its light  */
gboolean   gimp_image_assistant_background (GimpImage            *image,
                                            GimpContext          *context,
                                            GimpLayer            *picture,
                                            GError              **error);

/*  The names of all jobs, with spaces between them  */
gchar    * gimp_image_assistant_get_jobs   (void);
