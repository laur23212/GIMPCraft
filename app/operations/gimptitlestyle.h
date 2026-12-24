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

/* gimptitlestyle.h — The finished styles of titles, as math.
 *
 * exports: GimpTitleStyle, gimp_title_style_get_info(),
 *          gimp_title_style_get_margin(), gimp_title_style_render()
 * used_by: app/operations/gimpoperationtitlestyle.c,
 *          app/core/gimpimage-titles.c (the font and the color),
 *          app/display/gimpeasytitles.c (the small previews)
 * related: the styles of Dafin, the video editor, were the model
 * rules:   Everything is made from the color of the text, so that choosing
 *          another color works with every style.
 *          All sizes are parts of the font size.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 */

#pragma once


/*  saved in XCF files: only add at the end  */
typedef enum
{
  GIMP_TITLE_STYLE_CLEAN,
  GIMP_TITLE_STYLE_POP,
  GIMP_TITLE_STYLE_NEON,
  GIMP_TITLE_STYLE_GOLD,
  GIMP_TITLE_STYLE_SUNSET,
  GIMP_TITLE_STYLE_COMIC,
  GIMP_TITLE_STYLE_BRUSH,
  GIMP_TITLE_STYLE_LABEL,
  GIMP_TITLE_STYLE_MOVIE,
  GIMP_TITLE_STYLE_BLOCK,
  GIMP_TITLE_STYLE_BUBBLE,
  GIMP_TITLE_STYLE_ELEGANT,
  GIMP_TITLE_N_STYLES
} GimpTitleStyle;

typedef struct
{
  const gchar *font;
  gfloat       size;      /*  compared to other titles  */
  gfloat       spacing;   /*  between the letters       */
  guint32      color;
} GimpTitleStyleInfo;


const GimpTitleStyleInfo *
         gimp_title_style_get_info   (gint     style);

/*  How far it goes beyond the letters, in pixels  */
gint     gimp_title_style_get_margin (gint     style,
                                      gdouble  font_size);

/*  @pixels are R'G'B'A, and are replaced. Needs the margin around the text.  */
void     gimp_title_style_render     (gint     style,
                                      gdouble  font_size,
                                      gfloat  *pixels,
                                      gint     width,
                                      gint     height);
