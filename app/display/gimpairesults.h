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
/* gimpairesults.h — What an AI has made: compare it, keep one, or none.
 *
 * exports: see below
 * used_by: app/display/gimpdisplayshell-fillbox.c, gimpreimaginebox.c
 * rules:   The results are layers of the image. They may be deleted, undone and
 *          redone at any time.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai reimagine | created
 */

#pragma once


typedef struct _GimpAiResults GimpAiResults;

typedef void (* GimpAiResultsFunc) (gpointer data);


/*  @parasite is what the plug-in marks its layers with. @changed is called when
 *  something was clicked, or undone
 */
GimpAiResults * gimp_ai_results_new          (GimpImage         *image,
                                              const gchar       *parasite,
                                              GimpAiResultsFunc  changed,
                                              gpointer           data);
void            gimp_ai_results_free         (GimpAiResults     *results);

/*  The buttons. @narrow needs two lines  */
GtkWidget     * gimp_ai_results_create_row   (GimpAiResults     *results,
                                              gboolean           narrow);
/*  Shows what is true now, and nothing at all if not @visible  */
void            gimp_ai_results_update       (GimpAiResults     *results,
                                              gboolean           visible);

/*  Before the plug-in runs. If there are results of the same place, new ones are
 *  added to them, else call gimp_ai_results_forget() first: they stay as layers
 */
void            gimp_ai_results_begin        (GimpAiResults     *results);
/*  After it has ended, in whatever way  */
void            gimp_ai_results_end          (GimpAiResults     *results);
void            gimp_ai_results_forget       (GimpAiResults     *results);

/*  The layer they were made from, for those that take its place. It can be
 *  compared with them, and is shown again if none is kept
 */
void            gimp_ai_results_set_original (GimpAiResults     *results,
                                              GimpLayer         *original);
GimpLayer     * gimp_ai_results_get_original (GimpAiResults     *results);

/*  Are there some to choose from, neither kept nor discarded?  */
gboolean        gimp_ai_results_pending      (GimpAiResults     *results);

/*  Is it one of them, and not kept yet?  */
gboolean        gimp_ai_results_has_layer    (GimpAiResults     *results,
                                              GimpLayer         *layer);
