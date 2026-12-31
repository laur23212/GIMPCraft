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

/* gimpsubjectfinder.h — Finds the subject of a photo, with soft hair.
 *
 * exports: gimp_subject_finder_is_supported(), gimp_subject_finder_find_async(),
 *          gimp_subject_finder_is_same(), gimp_subject_result_free()
 * used_by: app/dialogs/select-subject.c, app/tests/test-subject-finder.c
 * rules:   takes many seconds and several GB of memory, so it runs in a thread:
 *          cancel the GimpAsync to stop it
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | created
 */

#pragma once

G_BEGIN_DECLS


typedef enum
{
  GIMP_SUBJECT_FOUND,
  GIMP_SUBJECT_NOTHING,     /*  the image has no clear subject             */
  GIMP_SUBJECT_NO_MEMORY,
  GIMP_SUBJECT_FAILED       /*  the model can't be used, message says why  */
} GimpSubjectStatus;

typedef struct
{
  GimpSubjectStatus  status;
  GeglBuffer        *mask;     /*  "Y float" with the extent of the image  */
  gchar             *message;  /*  not translated                          */
  gboolean           better;   /*  a longer search would find more detail  */
} GimpSubjectResult;


gboolean    gimp_subject_finder_is_supported (void);

/*  Where the model is, or will be when it is downloaded. For all versions of
 *  GIMPCraft, it is large
 */
#define GIMP_SUBJECT_MODEL_FILE "ben2-base-fp16.onnx"
#define GIMP_SUBJECT_MODEL_SIZE G_GINT64_CONSTANT (222932053)

gchar     * gimp_subject_finder_get_place    (void);
/*  NULL if it is not there  */
gchar     * gimp_subject_finder_get_model    (void);

GimpAsync * gimp_subject_finder_find_async   (GeglBuffer        *colors,
                                              GeglBuffer        *guide,
                                              const gchar       *model,
                                              gboolean           fine,
                                              gint              *percent);

/*  Whether two masks show the same thing, apart from their edges. @b_x and @b_y
 *  are where @a begins in @b
 */
gboolean    gimp_subject_finder_is_same      (GeglBuffer        *a,
                                              GeglBuffer        *b,
                                              gint               b_x,
                                              gint               b_y);

/*  Only the first answer, usually in about a second. It works without the @model
 *  as well, if the subject is clear
 */
GimpAsync * gimp_subject_finder_find_first_async
                                             (GeglBuffer        *colors,
                                              const gchar       *model,
                                              gboolean           fine);

void        gimp_subject_result_free         (GimpSubjectResult *result);


G_END_DECLS
