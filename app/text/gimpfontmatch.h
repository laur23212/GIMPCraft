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

/* gimpfontmatch.h — Finds the font of letters in a picture, in a moment.
 *
 * exports: gimp_font_matcher_new(), gimp_font_matcher_free(),
 *          gimp_font_matcher_find(), gimp_font_matcher_write()
 * used_by: app/core/gimpimage-editable.c
 * rules:   create it in the main thread, then use it in one thread at a time. It
 *          draws the outlines itself: a layout of Pango for each font takes a
 *          hundred times as long, and must not be made in another thread
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#pragma once


typedef struct _GimpFontMatcher GimpFontMatcher;


/*  @folder: only the fonts in there, or NULL. All, if there are none  */
GimpFontMatcher * gimp_font_matcher_new   (GimpContainer       *fonts,
                                           const gchar         *folder);
void              gimp_font_matcher_free  (GimpFontMatcher     *matcher);

/*  @mask says from 0 to 1 how much of a letter each pixel is, @rect is where the
 *  letters are in it. @prefer: fonts that win if they are nearly as good. @score:
 *  1.0 is the same, less is worse. NULL if no font has these letters
 */
GimpFont        * gimp_font_matcher_find  (GimpFontMatcher     *matcher,
                                           const gchar         *string,
                                           const gfloat        *mask,
                                           gint                 mask_width,
                                           const GeglRectangle *rect,
                                           GList               *prefer,
                                           gdouble             *score);

/*  The letters like a text layer would show them, without anything around them,
 *  from 0 to 1. Free it. NULL if that is not possible
 */
gfloat          * gimp_font_matcher_write (GimpFontMatcher     *matcher,
                                           GimpFont            *font,
                                           const gchar         *string,
                                           gdouble              size,
                                           gdouble              space,
                                           gint                *width,
                                           gint                *height);
