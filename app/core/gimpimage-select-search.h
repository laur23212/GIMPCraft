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

/* gimpimage-select-search.h — Selects what a click or a stroke points at, on
 * another thread.
 *
 * exports: GimpSelectQuestion, gimp_image_select_search(),
 *          gimp_select_search_finish(), gimp_image_select_search_is_busy()
 * used_by: app/tools/gimppaintselecttool.c → gimp_paint_select_tool_ask
 *          app/widgets/gimpaction.c → gimp_action_emit_activate
 * rules:   only for the main thread. Questions are answered in their order, and
 *          each gives one undo step. A finer outline that comes later does not
 *          give another one, and never replaces what somebody else selected
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#pragma once

#include "gimpobjectfinder.h"

G_BEGIN_DECLS


typedef struct _GimpSelectQuestion GimpSelectQuestion;

/*  @object: what was found if @best, for who asks the slow network about it. It is
 *  selected already otherwise. @recognized: FALSE if only colors were used
 */
typedef void (* GimpSelectAnswerFunc) (GimpImage                *image,
                                       const GimpSelectQuestion *question,
                                       GeglBuffer               *object,
                                       gboolean                  recognized,
                                       gpointer                  user_data);

struct _GimpSelectQuestion
{
  GeglBuffer           *colors;       /*  nobody may write to it              */
  GeglBuffer           *reduced;      /*  a small copy of it, or NULL         */
  gint                  colors_x;     /*  where they are in the image         */
  gint                  colors_y;
  GeglBuffer           *stroke;       /*  what was painted on                 */

  GArray               *path;         /*  GimpVector2, in the image           */
  gboolean              has_bounds;   /*  a rectangle was drawn instead       */
  GeglRectangle         bounds;       /*  in @colors                          */

  GimpChannelOps        operation;
  GimpObjectExtent      extent;
  gint                  size;         /*  of the brush                        */

  gboolean              click;        /*  it did not move                     */
  gboolean              simple;       /*  see GimpPaintSelectSimple           */
  gboolean              limit;        /*  stay close to the stroke            */
  gboolean              antialias;
  gboolean              best;         /*  only tell what was found            */

  gchar                *undo_desc;

  GimpSelectAnswerFunc  func;
  gpointer              user_data;
  GDestroyNotify        user_data_destroy;
};


GimpSelectQuestion * gimp_select_question_new  (void);

/*  Takes the question. The selection changes when it is answered  */
void       gimp_image_select_search            (GimpImage          *image,
                                                GimpSelectQuestion *question);

/*  whether a click is not answered yet  */
gboolean   gimp_image_select_search_is_busy    (GimpImage          *image);

/*  Waits until all clicks are answered, in all images. Finer outlines may still
 *  come later. Does nothing most of the time
 */
void       gimp_select_search_finish           (void);

/*  also waits for these, for tests  */
void       gimp_image_select_search_finish_all (GimpImage          *image);


G_END_DECLS
