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
/* gimpcardfinder.h — Finds cards, posters and bookmarks in a photo, and scans them.
 *
 * exports: GimpCard, gimp_card_finder_find(), gimp_card_get_size(),
 *          gimp_card_scan()
 * used_by: app/dialogs/photo-template-dialog.c, app/tests/test-card-finder.c
 * rules:   any thread can call it, it only reads the picture
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | photo to template | created
 */

#pragma once


typedef struct
{
  gdouble corners[8];   /*  x, y in pixels: top left, top right, bottom right,
                         *  bottom left, as somebody reads the card           */
  gdouble radius;       /*  of round corners, 1.0 is the shorter side         */
  gdouble fit;          /*  0 .. 1, how much of it is seen                    */
  gdouble score;        /*  0 .. 1, how much it looks like a card. Above 0.7  *
                         *  it is one, and not printed on another card        */
} GimpCard;


/*  GimpCard, the best first. It is empty if there is none  */
GArray     * gimp_card_finder_find (GeglBuffer     *picture,
                                    GimpAsync      *async,
                                    gint           *percent);

/*  How large it is when it is seen from the front  */
void         gimp_card_get_size    (const GimpCard *card,
                                    gint            picture_width,
                                    gint            picture_height,
                                    gint           *width,
                                    gint           *height);

/*  @cards: all in the picture, or NULL. What one of them hides is made up.
 *  @even_light: without the shadows and the sun that were on it
 */
GeglBuffer * gimp_card_scan        (GeglBuffer     *picture,
                                    const GimpCard *card,
                                    const GArray   *cards,
                                    gint            width,
                                    gint            height,
                                    gboolean        even_light);
