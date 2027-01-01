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
  GIMP_TITLE_STYLE_STICKER,
  GIMP_TITLE_STYLE_PAPER,
  GIMP_TITLE_STYLE_SCRAPBOOK,
  GIMP_TITLE_STYLE_TORN,
  GIMP_TITLE_STYLE_RIBBON,
  GIMP_TITLE_STYLE_MARKER,
  GIMP_TITLE_STYLE_CHALK,
  GIMP_TITLE_STYLE_DOODLE,
  GIMP_TITLE_STYLE_SEVENTIES,
  GIMP_TITLE_STYLE_CANDY,
  GIMP_TITLE_STYLE_CHROME,
  GIMP_TITLE_STYLE_ROSE_GOLD,
  GIMP_TITLE_STYLE_FROST,
  GIMP_TITLE_STYLE_GLITCH,
  GIMP_TITLE_STYLE_RAINBOW,
  GIMP_TITLE_STYLE_STAMP,
  GIMP_TITLE_STYLE_ROYAL,
  GIMP_TITLE_STYLE_FOIL,
  GIMP_TITLE_STYLE_LIQUID,
  GIMP_TITLE_STYLE_CRYSTAL,
  GIMP_TITLE_STYLE_GLASS,
  GIMP_TITLE_STYLE_HOLOGRAPHIC,
  GIMP_TITLE_STYLE_MARBLE,
  GIMP_TITLE_STYLE_GLITTER,
  GIMP_TITLE_STYLE_GALAXY,
  GIMP_TITLE_STYLE_MOLTEN,
  GIMP_TITLE_STYLE_NEON_SIGN,
  GIMP_TITLE_STYLE_OUTLINE,
  GIMP_TITLE_STYLE_EDITORIAL,
  GIMP_TITLE_STYLE_STATEMENT,
  GIMP_TITLE_STYLE_CHAMPAGNE,
  GIMP_TITLE_STYLE_ODYSSEY,
  GIMP_TITLE_STYLE_WINDOW,
  GIMP_TITLE_STYLE_ENGRAVED,
  GIMP_TITLE_STYLE_CONTOUR,
  GIMP_TITLE_STYLE_INVITATION,
  GIMP_TITLE_STYLE_HORIZON,
  GIMP_TITLE_STYLE_DUSK,
  GIMP_TITLE_STYLE_SPOTLIGHT,
  GIMP_TITLE_STYLE_SUNBEAMS,
  GIMP_TITLE_STYLE_VELOCITY,
  GIMP_TITLE_STYLE_RISE,
  GIMP_TITLE_STYLE_FOCUS,
  GIMP_TITLE_STYLE_STARDUST,
  GIMP_TITLE_STYLE_SPLIT,
  GIMP_TITLE_STYLE_ECHO,
  GIMP_TITLE_STYLE_TIDE,
  GIMP_TITLE_STYLE_PRISM,
  GIMP_TITLE_STYLE_SPARKLER,
  GIMP_TITLE_STYLE_BREEZE,
  GIMP_TITLE_STYLE_SPLICE,
  GIMP_TITLE_STYLE_LONG_SHADOW,
  GIMP_TITLE_STYLE_HALFTONE,
  GIMP_TITLE_STYLE_MISPRINT,
  GIMP_TITLE_STYLE_BALLOON,
  GIMP_TITLE_STYLE_VARSITY,
  GIMP_TITLE_STYLE_EMBROIDERY,
  GIMP_TITLE_STYLE_CROSS_STITCH,
  GIMP_TITLE_STYLE_PIXEL,
  GIMP_TITLE_STYLE_WATERCOLOR,
  GIMP_TITLE_STYLE_LETTERPRESS,
  GIMP_TITLE_STYLE_PAPERCUT,
  GIMP_TITLE_STYLE_FLUFFY,
  GIMP_TITLE_STYLE_AURA,
  GIMP_TITLE_STYLE_MARQUEE,
  GIMP_TITLE_STYLE_DRIP,
  GIMP_TITLE_STYLE_SKETCH,
  GIMP_TITLE_STYLE_STRIPES,
  GIMP_TITLE_STYLE_COOKIE,
  GIMP_TITLE_STYLE_SPRAY,
  GIMP_TITLE_N_STYLES
} GimpTitleStyle;

typedef struct
{
  const gchar *font;
  gfloat       size;      /*  compared to other titles  */
  gfloat       spacing;   /*  between the letters       */
  guint32      color;
  gfloat       moment;    /*  the best one of the motion, or 0 if it stands still  */
  gboolean     capitals;  /*  made for them             */
} GimpTitleStyleInfo;


const GimpTitleStyleInfo *
         gimp_title_style_get_info   (gint     style);

/*  How far it goes beyond the letters, in pixels  */
gint     gimp_title_style_get_margin (gint     style,
                                      gdouble  font_size);

/*  @pixels are R'G'B'A, and are replaced. Needs the margin around the text.
 *  @moment is from 0 to 1, for the styles that move.
 */
void     gimp_title_style_render     (gint     style,
                                      gdouble  font_size,
                                      gdouble  moment,
                                      gfloat  *pixels,
                                      gint     width,
                                      gint     height);
