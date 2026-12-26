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
/* gimpairun.h — Runs a plug-in in the background, for the panels of AI features.
 *
 * exports: see below
 * used_by: app/display/gimpdisplayshell-fillbox.c, gimpreimaginebox.c,
 *          app/dialogs/optional-features.c
 * rules:   the one who started a run frees it, also after it has finished
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai reimagine | created
 */

#pragma once


typedef struct _GimpAiRun GimpAiRun;

/*  Sets the arguments that are not the same for all procedures  */
typedef void (* GimpAiRunArgument) (const gchar *name,
                                    GValue      *value,
                                    gpointer     data);
/*  @value is 0..1, and 0 as long as nobody knows how far it is  */
typedef void (* GimpAiRunProgress) (gdouble      value,
                                    gpointer     data);
/*  In whatever way it ended. @error is NULL if it worked, or was canceled  */
typedef void (* GimpAiRunFinished) (const gchar *error,
                                    gpointer     data);


/*  @display can be NULL. @finished is always called later, never from here  */
GimpAiRun * gimp_ai_run_new    (Gimp              *gimp,
                                GimpDisplay       *display,
                                const gchar       *procedure,
                                GimpAiRunArgument  argument,
                                GimpAiRunProgress  progress,
                                GimpAiRunFinished  finished,
                                gpointer           data);
void        gimp_ai_run_cancel (GimpAiRun         *run);
/*  Cancels it, @finished is not called then  */
void        gimp_ai_run_free   (GimpAiRun         *run);
