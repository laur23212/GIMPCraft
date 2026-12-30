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
/* gimpimage-ai-command.h — Does what gimpaicommand.c has understood.
 *
 * exports: see below
 * used_by: app/display/gimpdisplayshell-fillbox.c, gimpreimaginebox.c,
 *          app/core/gimpimage-assistant.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | smart commands | created
 */

#pragma once

#include "gimpaicommand.h"


/*  What will be done, in one sentence for the user  */
gchar    * gimp_ai_command_describe    (const GimpAiCommand *command,
                                        GimpImage           *image);

/*  What is still missing, as a sentence, or NULL if it can be done  */
const gchar *
           gimp_ai_command_get_missing (const GimpAiCommand *command,
                                        GimpImage           *image);

/*  It is too large to continue it from the sides. Then Edit > Remove from Photo
 *  does this better, which is not in the core
 */
gboolean   gimp_ai_command_is_large    (const GimpAiCommand *command,
                                        GimpImage           *image);

/*  Always adds a layer, or a mask, in one step to undo. Nothing that is there is
 *  changed. @message is what to tell afterwards, or what went wrong
 */
gboolean   gimp_ai_command_run         (const GimpAiCommand *command,
                                        GimpImage           *image,
                                        gchar              **message);

/*  The same, but for one face, or for GIMP_ALL_FACES. The usual is the one whose
 *  head is selected
 */
#define GIMP_AI_COMMAND_FACE_SELECTED (-3)

/*  The kind of its portrait layer, or -1 if it is not about a face  */
gint       gimp_ai_command_get_portrait_job
                                       (const GimpAiCommand *command);
gboolean   gimp_ai_command_run_on_face (const GimpAiCommand *command,
                                        GimpImage           *image,
                                        gint                 face,
                                        gchar              **message);
