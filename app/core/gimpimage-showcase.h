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

/* gimpimage-showcase.h — Puts another picture in the place of one in a design.
 *
 * exports: see below
 * used_by: app/display/gimpstudioshowcase.c, app/tests/test-showcase.c
 * rules:   The new picture gets what was done to the old one: the dots of a
 *          newspaper, black and white, cut out, the edge of a sticker. This is
 *          found in its pixels, so that it works in every design. What was
 *          found stays with the layer, for the next picture.
 *          The new photo stays with the layer too, without any look, so that
 *          every effect can be taken away later, also in a saved design.
 *          gimp_showcase_render() has no side effects, it can run in a thread.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | replace pictures | created
 */

#pragma once


typedef enum
{
  GIMP_SHOWCASE_PLAIN,      /*  as it is                                  */
  GIMP_SHOWCASE_MONO,       /*  black and white                           */
  GIMP_SHOWCASE_DOTS,       /*  as in a newspaper, one ink                */
  GIMP_SHOWCASE_DUO,        /*  the ink for what is dark, paper for light */
  GIMP_SHOWCASE_COPY,       /*  hard contrast, one ink                    */
  GIMP_SHOWCASE_SHAPE,      /*  only its outline, filled with the ink     */
  GIMP_SHOWCASE_STICKER,    /*  cut out of paper, with a white edge       */
  GIMP_SHOWCASE_POP,        /*  a few flat colors, as in a silk print     */
  GIMP_SHOWCASE_N_STYLES
} GimpShowcaseStyle;

#define GIMP_SHOWCASE_MAX_TONES 5

typedef struct
{
  GimpShowcaseStyle style;
  gboolean          cut_out;    /*  only the subject                      */
  gboolean          whole;      /*  all of it, the frame hides the rest   */
  GeglRectangle     box;        /*  the place, in the image               */
  gboolean          bottom;     /*  it stands on the edge of the page     */

  gdouble           step;       /*  between two dots, in pixels           */
  gfloat            ink[3];     /*  sRGB, from 0.0 to 1.0                 */
  gfloat            paper[3];
  gint              n_tones;    /*  of GIMP_SHOWCASE_POP, 0: the usual ones */
  gfloat            tones[GIMP_SHOWCASE_MAX_TONES][3]; /* the darkest first */

  gdouble           zoom;       /*  1.0 fills the box                     */
  gdouble           x;          /*  which part, from -1.0 to 1.0          */
  gdouble           y;
} GimpShowcase;


/*  something that can be exchanged: not a text, a shape or the page  */
gboolean     gimp_showcase_is_possible (GimpLayer          *layer);

/*  The picture that lies on @layer, if that is only the paper for it. Otherwise
 *  @layer itself
 */
GimpLayer  * gimp_showcase_find_picture (GimpLayer         *layer);

/*  Whether @x, @y of the image are inside of a photo that was printed with dots.
 *  There is nothing between the dots, but for the eye it is one picture
 */
gboolean     gimp_showcase_is_in_print (GimpLayer          *layer,
                                        gint                x,
                                        gint                y);

/*  What was done to the picture in @layer  */
void         gimp_showcase_examine     (GimpLayer          *layer,
                                        GimpShowcase       *showcase);

/*  @mask is the subject of @photo, or NULL. Both begin at 0, 0. @x and @y are
 *  where the result belongs in the image
 */
GeglBuffer * gimp_showcase_render      (GeglBuffer         *photo,
                                        GeglBuffer         *mask,
                                        const GimpShowcase *showcase,
                                        gint               *x,
                                        gint               *y);

/*  Only the first change of the same picture is a step to undo. @was is what
 *  gimp_showcase_examine() found, for the next time. @now is how @buffer was
 *  made, and @photo from gimp_showcase_pack_photo() what it was made of. NULL if
 *  the layer has it already
 */
void         gimp_showcase_apply       (GimpLayer          *layer,
                                        const GimpShowcase *was,
                                        const GimpShowcase *now,
                                        GBytes             *photo,
                                        GeglBuffer         *buffer,
                                        gint                x,
                                        gint                y,
                                        const gchar        *name,
                                        gboolean            push_undo);

/*  As a file, small enough to be saved with the design. It can run in a thread  */
GBytes     * gimp_showcase_pack_photo  (GeglBuffer         *photo);

/*  The photo that was put in the place of @layer, as it was before the effects  */
gboolean     gimp_showcase_has_photo   (GimpLayer          *layer);
GeglBuffer * gimp_showcase_get_photo   (GimpLayer          *layer);

/*  How the picture was made that is there now. @showcase is what
 *  gimp_showcase_examine() found. @edited: its pixels were changed since then
 */
void         gimp_showcase_get_now     (GimpLayer          *layer,
                                        GeglBuffer         *photo,
                                        GimpShowcase       *showcase,
                                        gboolean           *edited);
