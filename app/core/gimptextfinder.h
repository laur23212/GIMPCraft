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

/* gimptextfinder.h — Finds and reads the texts in a picture.
 *
 * exports: GimpTextLine, gimp_text_finder_*()
 * used_by: app/core/gimpimage-editable.c, app/tests/test-editable.c
 * related: data/models/README.md — the neural networks
 * rules:   everything runs on this computer, no picture is sent anywhere
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | editable pictures | created
 */

#pragma once

G_BEGIN_DECLS


typedef struct
{
  gdouble  x, y;             /*  the middle                              */
  gdouble  width, height;    /*  along the letters, and across them      */
  gdouble  angle;            /*  degrees, clockwise                      */
  gdouble  confidence;       /*  0 .. 1                                  */
  gchar   *text;
} GimpTextLine;


gboolean   gimp_text_finder_is_available (void);

/*  GimpTextLine, from the top to the bottom. Free it with g_ptr_array_unref()  */
GPtrArray * gimp_text_finder_find        (GeglBuffer *picture);

/*  Reads what is at a place that is known already. @line gets its text, free that.
 *  FALSE if there is nothing to read
 */
gboolean    gimp_text_finder_read        (GeglBuffer   *picture,
                                          GimpTextLine *line);


G_END_DECLS
