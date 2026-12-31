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

/* gimppaper.h — The plain surface that a poster is drawn on.
 *
 * exports: gimp_paper_find(), gimp_paper_free(), gimp_paper_get(),
 *          gimp_paper_fill(), gimp_paper_differs()
 * used_by: app/core/gimpimage-editable.c
 * rules:   only the C library, GLib and gimpinpaint.h
 *          pixels are R'G'B'A floats, 0..1, four to a pixel
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#pragma once


typedef struct _GimpPaper GimpPaper;


/*  One color, or one that changes slowly, perhaps with some grain. It must be
 *  seen at the edge of the picture. @unknown: what to ignore, or NULL. Returns
 *  NULL if there is no such surface.
 */
GimpPaper * gimp_paper_find    (const gfloat    *pixels,
                                const guchar    *unknown,
                                gint             width,
                                gint             height);
void        gimp_paper_free    (GimpPaper       *paper);

/*  its color at a place, without the grain  */
void        gimp_paper_get     (const GimpPaper *paper,
                                gint             x,
                                gint             y,
                                gfloat          *color);

/*  Puts the empty paper at a pixel, with its grain  */
void        gimp_paper_fill    (const GimpPaper *paper,
                                gint             x,
                                gint             y,
                                gfloat          *pixel);

/*  Returns 0 if this pixel is paper, 1 if it may be the shadow or the soft edge of
 *  something, 2 if there surely is something
 */
gint        gimp_paper_differs (const GimpPaper *paper,
                                gint             x,
                                gint             y,
                                const gfloat    *pixel);
