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

/* gimpsubjectguess.h — Finds the main subject of a photo in less than a second.
 *
 * exports: gimp_subject_guess()
 * used_by: app/core/gimpsubjectfinder.cc — the first answer
 * related: app/core/gimpobjectfinder.cc — its network sees the photo
 *          data/models/subject-guess.bin, see data/models/README.md
 * rules:   any thread can call it
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast subject | created
 */

#pragma once

G_BEGIN_DECLS


/*  A guess that is less certain than this needs a second opinion  */
#define GIMP_SUBJECT_GUESS_SURE 0.72
/*  What is enough when there is nobody else to ask  */
#define GIMP_SUBJECT_GUESS_FAIR 0.5

/*  "Y float" with the extent of @colors, or NULL. @certain is from 0.0 to 1.0  */
GeglBuffer * gimp_subject_guess (GeglBuffer *colors,
                                 gdouble    *certain);


G_END_DECLS
