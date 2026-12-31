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
/* gimpsplitlayouts.c — The split screens: how a page is divided between photos.
 *
 * exports: see gimpsplitlayouts.h
 * used_by: app/core/gimpimage-split.c, app/display/gimpeasysplit.c
 * rules:   The first thirty are those of Dafin (src/core/edit/SplitScreen.cpp), with
 *          the same numbers.
 *          The previews and the masks are drawn by the same code, so a page looks
 *          like its preview at any size.
 *          All positions are parts of the page. What is done to an edge (waves,
 *          torn paper) only depends on where it is, so two neighbours always fit.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpsplitlayouts.h"

#include "gimp-intl.h"


/*  the way @cells is written, one letter and its numbers:
 *
 *  r  x y w h            a rectangle
 *  p  x y x y ...        a polygon
 *  o  x y size           a circle around x y, the size is a part of the short side
 *  h  x y size           a heart
 *  x  x y size           a hexagon
 *  s  x y size           a star
 *  a  x y w h            a window with an arch
 *  k  x y w h angle      an instant photo around x y, w and h like the size
 *  j  x y w h l t r b    a jigsaw piece, a knob on a side is 1, a hole is -1
 *  L O V E  x y w h      a letter
 *
 *  + before it: it lies on the other ones, which leave room for it
 */
enum
{
  STYLE_PLAIN,
  STYLE_WAVES,
  STYLE_ZIGZAG,
  STYLE_TORN,
  STYLE_COMIC,
  STYLE_CARDS,
  STYLE_FILM,
  STYLE_SQUARE     /*  the numbers are parts of a square in the middle  */
};

#define T1 "0.33333"
#define T2 "0.66667"

#define CLEAN  { 0.0,    0.0,   0.0,   0xffffff }
#define WHITE  { 0.022,  0.022, 0.0,   0xffffff }
#define CREAM  { 0.026,  0.05,  0.03,  0xf6efe2 }
#define TORN   { 0.03,   0.0,   0.0,   0xffffff }
#define COMIC  { 0.026,  0.03,  0.0,   0xffffff }
#define CARDS  { 0.0,    0.0,   0.0,   0xe9ddca }
#define FILM   { 0.02,   0.0,   0.012, 0x141414 }

static const GimpSplitLayout layouts[] =
{
  /*  stylized  */
  { "torn-2",     N_("Torn paper"),        2, TRUE, TORN, STYLE_TORN, NULL,
    "r 0 0 1 .5; r 0 .5 1 .5" },
  { "torn-2v",    N_("Torn down the middle"), 2, TRUE, TORN, STYLE_TORN, NULL,
    "p 0 0 .56 0 .44 1 0 1; p .56 0 1 0 1 1 .44 1" },
  { "torn-3",     N_("Three torn strips"), 3, TRUE, TORN, STYLE_TORN, NULL,
    "p 0 0 1 0 1 .3 0 .37; p 0 .37 1 .3 1 .64 0 .7; p 0 .7 1 .64 1 1 0 1" },
  { "torn-4",     N_("Torn in four"),      4, TRUE, TORN, STYLE_TORN, NULL,
    "p 0 0 .53 0 .5 .48 0 .53; p .53 0 1 0 1 .46 .5 .48; "
    "p 0 .53 .5 .48 .46 1 0 1; p .5 .48 1 .46 1 1 .46 1" },

  { "comic-3",    N_("Comic page"),        3, TRUE, COMIC, STYLE_COMIC, NULL,
    "p 0 0 1 0 1 .4 0 .48; p 0 .48 .47 .4424 .56 1 0 1; p .47 .4424 1 .4 1 1 .56 1" },
  { "comic-4",    N_("Comic page"),        4, TRUE, COMIC, STYLE_COMIC, NULL,
    "p 0 0 .62 0 .5 .36 0 .36; p .62 0 1 0 1 .36 .5 .36; "
    "p 0 .36 1 .36 1 .62 0 .7; p 0 .7 1 .62 1 1 0 1" },
  { "comic-5",    N_("Comic page"),        5, TRUE, COMIC, STYLE_COMIC, NULL,
    "p 0 0 .4 0 .48 .33 0 .33; p .4 0 1 0 1 .33 .48 .33; p 0 .33 1 .33 1 .7 0 .64; "
    "p 0 .64 .58 .6748 .5 1 0 1; p .58 .6748 1 .7 1 1 .5 1" },
  { "comic-6",    N_("Comic page"),        6, TRUE, COMIC, STYLE_COMIC, NULL,
    "p 0 0 .55 0 .45 .32 0 .32; p .55 0 1 0 1 .32 .45 .32; "
    "p 0 .32 .36 .32 .42 .66 0 .66; p .36 .32 1 .32 1 .66 .42 .66; "
    "p 0 .66 .64 .66 .56 1 0 1; p .64 .66 1 .66 1 1 .56 1" },

  { "cards-2",    N_("Instant photos"),    2, TRUE, CARDS, STYLE_CARDS, NULL,
    "k .3 .27 .44 .44 -7; k .69 .67 .44 .44 5" },
  { "cards-3",    N_("Instant photos"),    3, TRUE, CARDS, STYLE_CARDS, NULL,
    "k .27 .24 .36 .36 -8; k .74 .42 .36 .36 6; k .3 .73 .36 .36 4" },
  { "cards-4",    N_("Instant photos"),    4, TRUE, CARDS, STYLE_CARDS, NULL,
    "k .26 .23 .35 .35 -6; k .74 .22 .35 .35 4; k .27 .73 .35 .35 5; k .75 .74 .35 .35 -5" },
  { "cards-6",    N_("A wall of memories"), 6, TRUE, CARDS, STYLE_CARDS, NULL,
    "k .19 .25 .24 .24 -7; k .5 .23 .24 .24 3; k .81 .26 .24 .24 -3; "
    "k .2 .74 .24 .24 4; k .51 .75 .24 .24 -4; k .81 .74 .24 .24 6" },

  { "film-3",     N_("Film strip"),        3, TRUE, FILM, STYLE_FILM, NULL,
    "r .14 .02 .72 .31; r .14 .345 .72 .31; r .14 .67 .72 .31" },
  { "film-4",     N_("Contact sheet"),     4, TRUE, FILM, STYLE_FILM, NULL,
    "r .14 .02 .35 .475; r .51 .02 .35 .475; r .14 .505 .35 .475; r .51 .505 .35 .475" },

  { "wave-2",     N_("Wave"),              2, TRUE, WHITE, STYLE_WAVES, NULL,
    "r 0 0 1 .5; r 0 .5 1 .5" },
  { "wave-3",     N_("Waves"),             3, TRUE, WHITE, STYLE_WAVES, NULL,
    "r 0 0 1 " T1 "; r 0 " T1 " 1 " T1 "; r 0 " T2 " 1 " T1 },
  { "wave-3v",    N_("Ribbons"),           3, TRUE, WHITE, STYLE_WAVES, NULL,
    "r 0 0 " T1 " 1; r " T1 " 0 " T1 " 1; r " T2 " 0 " T1 " 1" },
  { "zigzag-2",   N_("Zigzag"),            2, TRUE, WHITE, STYLE_ZIGZAG, NULL,
    "r 0 0 1 .5; r 0 .5 1 .5" },
  { "zigzag-3",   N_("Lightning"),         3, TRUE, WHITE, STYLE_ZIGZAG, NULL,
    "r 0 0 " T1 " 1; r " T1 " 0 " T1 " 1; r " T2 " 0 " T1 " 1" },

  { "heart-5",    N_("A heart in the middle"), 5, TRUE, WHITE, STYLE_PLAIN, NULL,
    "r 0 0 .5 .5; r .5 0 .5 .5; r 0 .5 .5 .5; r .5 .5 .5 .5; + h .5 .5 .56" },
  { "circle-5",   N_("A circle in the middle"), 5, TRUE, WHITE, STYLE_PLAIN, NULL,
    "r 0 0 .5 .5; r .5 0 .5 .5; r 0 .5 .5 .5; r .5 .5 .5 .5; + o .5 .5 .5" },
  { "star-3",     N_("A star in front"),   3, TRUE, WHITE, STYLE_PLAIN, NULL,
    "r 0 0 1 .5; r 0 .5 1 .5; + s .5 .5 .62" },
  { "heart-4",    N_("A heart of photos"), 4, TRUE, { .024, .05, 0, 0xffe9ec }, STYLE_SQUARE,
    "h .5 .5 1",
    "r 0 0 .5 .46; r .5 0 .5 .46; r 0 .46 .5 .54; r .5 .46 .5 .54" },
  { "heart-9",    N_("A heart of nine"),   9, TRUE, { .018, .05, 0, 0xffe9ec }, STYLE_SQUARE,
    "h .5 .5 1",
    "r 0 0 .35 .36; r .35 0 .3 .36; r .65 0 .35 .36; r 0 .36 .35 .28; r .35 .36 .3 .28; "
    "r .65 .36 .35 .28; r 0 .64 .37 .36; r .37 .64 .26 .36; r .63 .64 .37 .36" },
  { "round-4",    N_("Round slices"),      4, TRUE, { .024, .05, 0, 0xf6efe2 }, STYLE_SQUARE,
    "o .5 .5 1",
    "p .5 .5 0 0 1 0; p .5 .5 1 0 1 1; p .5 .5 1 1 0 1; p .5 .5 0 1 0 0" },
  { "love-4",     N_("Love"),              4, TRUE, { .03, .07, 0, 0xffffff }, STYLE_PLAIN, NULL,
    "L 0 0 .48 .48; O .52 0 .48 .48; V 0 .52 .48 .48; E .52 .52 .48 .48" },

  { "honey-7",    N_("Honeycomb"),         7, TRUE, { .02, .03, .012, 0xffc629 }, STYLE_SQUARE, NULL,
    "x .5 .5 .385; x .1667 .5 .385; x .8333 .5 .385; x .3333 .2113 .385; x .6667 .2113 .385; "
    "x .3333 .7887 .385; x .6667 .7887 .385" },
  { "circles-4",  N_("Bubbles"),           4, TRUE, { .02, .03, 0, 0xdcd2ee }, STYLE_SQUARE, NULL,
    "o .33 .33 .66; o .83 .19 .33; o .765 .68 .46; o .3 .84 .31" },
  { "arches-3",   N_("Arches"),            3, TRUE, CREAM, STYLE_PLAIN, NULL,
    "a 0 .08 " T1 " .92; a " T1 " 0 " T1 " 1; a " T2 " .08 " T1 " .92" },
  { "arches-2",   N_("Two windows"),       2, TRUE, CREAM, STYLE_PLAIN, NULL,
    "a 0 0 .5 1; a .5 0 .5 1" },
  { "jigsaw-4",   N_("Jigsaw"),            4, TRUE, { .012, 0, 0, 0xffffff }, STYLE_PLAIN, NULL,
    "j 0 0 .5 .5 0 0 1 -1; j .5 0 .5 .5 -1 0 0 1; j 0 .5 .5 .5 0 1 -1 0; j .5 .5 .5 .5 1 -1 0 0" },
  { "jigsaw-6",   N_("Jigsaw"),            6, TRUE, { .012, 0, 0, 0xffffff }, STYLE_PLAIN, NULL,
    "j 0 0 " T1 " .5 0 0 1 -1; j " T1 " 0 " T1 " .5 -1 0 -1 1; j " T2 " 0 " T1 " .5 1 0 0 -1; "
    "j 0 .5 " T1 " .5 0 1 -1 0; j " T1 " .5 " T1 " .5 1 -1 1 0; j " T2 " .5 " T1 " .5 -1 1 0 0" },
  { "rays-6",     N_("Rays"),              6, TRUE, WHITE, STYLE_PLAIN, NULL,
    "p .5 .5 0 0 .5 0; p .5 .5 .5 0 1 0; p .5 .5 1 0 1 1; p .5 .5 1 1 .5 1; "
    "p .5 .5 .5 1 0 1; p .5 .5 0 1 0 0" },
  { "diamond-5",  N_("A diamond in the middle"), 5, TRUE, WHITE, STYLE_PLAIN, NULL,
    "p 0 0 .5 0 0 .5; p .5 0 1 0 1 .5; p 0 .5 .5 1 0 1; p 1 .5 1 1 .5 1; p .5 0 1 .5 .5 1 0 .5" },
  { "slats-5",    N_("Slats"),             5, TRUE, WHITE, STYLE_PLAIN, NULL,
    "p 0 0 .28 0 .12 1 0 1; p .28 0 .48 0 .32 1 .12 1; p .48 0 .68 0 .52 1 .32 1; "
    "p .68 0 .88 0 .72 1 .52 1; p .88 0 1 0 1 1 .72 1" },
  { "skyline-5",  N_("Skyline"),           5, TRUE, { .03, .05, .02, 0xf6efe2 }, STYLE_PLAIN, NULL,
    "r 0 .16 .2 .72; r .2 .04 .2 .72; r .4 .22 .2 .78; r .6 0 .2 .76; r .8 .14 .2 .74" },
  { "bricks-5",   N_("Bricks"),            5, TRUE, WHITE, STYLE_PLAIN, NULL,
    "r 0 0 .62 " T1 "; r .62 0 .38 " T1 "; r 0 " T1 " 1 " T1 "; r 0 " T2 " .38 " T1 "; r .38 " T2 " .62 " T1 },

  /*  those of Dafin  */
  { "split1",     N_("Left and right"),    2, FALSE, CLEAN, 0, NULL,
    "r 0 0 .5 1; r .5 0 .5 1" },
  { "split3",     N_("Top and bottom"),    2, FALSE, CLEAN, 0, NULL,
    "r 0 0 1 .5; r 0 .5 1 .5" },
  { "split4",     N_("Diagonal"),          2, FALSE, CLEAN, 0, NULL,
    "p 0 0 .56 0 .44 1 0 1; p .56 0 1 0 1 1 .44 1" },
  { "split22",    N_("Slope"),             2, FALSE, CLEAN, 0, NULL,
    "p 0 0 1 0 1 .38 0 .62; p 0 .62 1 .38 1 1 0 1" },
  { "split2",     N_("Wide band"),         2, FALSE, { 0, 0, 0, 0x000000 }, 0, NULL,
    "r 0 .125 .5 .75; r .5 .125 .5 .75" },
  { "left1right2", N_("One and two"),      3, FALSE, CLEAN, 0, NULL,
    "r 0 0 .5 1; r .5 0 .5 .5; r .5 .5 .5 .5" },
  { "split5",     N_("Three columns"),     3, FALSE, CLEAN, 0, NULL,
    "r 0 0 " T1 " 1; r " T1 " 0 " T1 " 1; r " T2 " 0 " T1 " 1" },
  { "split6",     N_("Three rows"),        3, FALSE, CLEAN, 0, NULL,
    "r 0 0 1 " T1 "; r 0 " T1 " 1 " T1 "; r 0 " T2 " 1 " T1 },
  { "split7",     N_("Two and one"),       3, FALSE, CLEAN, 0, NULL,
    "r 0 0 .5 .5; r 0 .5 .5 .5; r .5 0 .5 1" },
  { "split8",     N_("Large above two"),   3, FALSE, CLEAN, 0, NULL,
    "r 0 0 1 .65; r 0 .65 .5 .35; r .5 .65 .5 .35" },
  { "split9",     N_("One above two"),     3, FALSE, CLEAN, 0, NULL,
    "r 0 0 1 .5; r 0 .5 .5 .5; r .5 .5 .5 .5" },
  { "split10",    N_("Leaning right"),     3, FALSE, CLEAN, 0, NULL,
    "p 0 0 .4 0 .27 1 0 1; p .4 0 .73 0 .6 1 .27 1; p .73 0 1 0 1 1 .6 1" },
  { "split11",    N_("Leaning left"),      3, FALSE, CLEAN, 0, NULL,
    "p 0 0 .27 0 .4 1 0 1; p .27 0 .6 0 .73 1 .4 1; p .6 0 1 0 1 1 .73 1" },
  { "split12",    N_("Tent"),              3, FALSE, CLEAN, 0, NULL,
    "p 0 0 .4 0 .28 1 0 1; p .4 0 .6 0 .72 1 .28 1; p .6 0 1 0 1 1 .72 1" },
  { "split13",    N_("Funnel"),            3, FALSE, CLEAN, 0, NULL,
    "p 0 0 .28 0 .4 1 0 1; p .28 0 .72 0 .6 1 .4 1; p .72 0 1 0 1 1 .6 1" },
  { "split23",    N_("Arrow down"),        3, FALSE, CLEAN, 0, NULL,
    "p 0 0 1 0 1 .48 .5 .82 0 .48; p 0 .48 .5 .82 .5 1 0 1; p .5 .82 1 .48 1 1 .5 1" },
  { "split25",    N_("A disc on the right"), 3, FALSE, CLEAN, 0, NULL,
    "r 0 0 .62 .5; r 0 .5 .62 .5; + c .52 .62" },
  { "split29",    N_("A disc on the left"), 3, FALSE, CLEAN, 0, NULL,
    "r .38 0 .62 .5; r .38 .5 .62 .5; + c .48 .38" },
  { "split14",    N_("One and three"),     4, FALSE, CLEAN, 0, NULL,
    "r 0 0 .55 1; r .55 0 .45 " T1 "; r .55 " T1 " .45 " T1 "; r .55 " T2 " .45 " T1 },
  { "split19",    N_("Three and one"),     4, FALSE, CLEAN, 0, NULL,
    "r 0 0 .45 " T1 "; r 0 " T1 " .45 " T1 "; r 0 " T2 " .45 " T1 "; r .45 0 .55 1" },
  { "split15",    N_("One above three"),   4, FALSE, CLEAN, 0, NULL,
    "r 0 0 1 " T2 "; r 0 " T2 " " T1 " " T1 "; r " T1 " " T2 " " T1 " " T1 "; r " T2 " " T2 " " T1 " " T1 },
  { "split16",    N_("Three above one"),   4, FALSE, CLEAN, 0, NULL,
    "r 0 0 " T1 " " T1 "; r " T1 " 0 " T1 " " T1 "; r " T2 " 0 " T1 " " T1 "; r 0 " T1 " 1 " T2 },
  { "split17",    N_("Four columns"),      4, FALSE, CLEAN, 0, NULL,
    "r 0 0 .25 1; r .25 0 .25 1; r .5 0 .25 1; r .75 0 .25 1" },
  { "split18",    N_("Two by two"),        4, FALSE, CLEAN, 0, NULL,
    "r 0 0 .5 .5; r .5 0 .5 .5; r 0 .5 .5 .5; r .5 .5 .5 .5" },
  { "split21",    N_("Arrow right"),       4, FALSE, CLEAN, 0, NULL,
    "p 0 0 .44 0 .55 .5 .44 1 0 1; p .44 0 1 0 1 " T1 " .51333 " T1 "; "
    "p .51333 " T1 " 1 " T1 " 1 " T2 " .51333 " T2 " .55 .5; p .51333 " T2 " 1 " T2 " 1 1 .44 1" },
  { "split30",    N_("Four triangles"),    4, FALSE, CLEAN, 0, NULL,
    "p 0 0 1 0 .5 .5; p 0 1 .5 .5 1 1; p 0 0 .5 .5 0 1; p 1 0 1 1 .5 .5" },
  { "split26",    N_("Two, one, two"),     5, FALSE, CLEAN, 0, NULL,
    "p 0 0 .42 0 .34 .5 0 .5; p 0 .5 .34 .5 .26 1 0 1; p .42 0 .74 0 .58 1 .26 1; "
    "p .74 0 1 0 1 .5 .66 .5; p .66 .5 1 .5 1 1 .58 1" },
  { "split27",    N_("One across"),        5, FALSE, CLEAN, 0, NULL,
    "r 0 0 .5 " T1 "; r .5 0 .5 " T1 "; r 0 " T1 " 1 " T1 "; r 0 " T2 " .5 " T1 "; r .5 " T2 " .5 " T1 },
  { "split28",    N_("Pinwheel"),          5, FALSE, CLEAN, 0, NULL,
    "r 0 0 .35 .67; r .35 0 .65 .3; r .35 .3 .3 .37; r .65 .3 .35 .7; r 0 .67 .65 .33" },
  { "split20",    N_("Three by two"),      6, FALSE, CLEAN, 0, NULL,
    "r 0 0 " T1 " .5; r " T1 " 0 " T1 " .5; r " T2 " 0 " T1 " .5; "
    "r 0 .5 " T1 " .5; r " T1 " .5 " T1 " .5; r " T2 " .5 " T1 " .5" },
  { "split24",    N_("Six leaning"),       6, FALSE, CLEAN, 0, NULL,
    "p 0 0 .38 0 .33 .5 0 .5; p 0 .5 .33 .5 .28 1 0 1; p .38 0 .72 0 .67 .5 .33 .5; "
    "p .33 .5 .67 .5 .62 1 .28 1; p .72 0 1 0 1 .5 .67 .5; p .67 .5 1 .5 1 1 .62 1" },
  { "grid3x3",    N_("Three by three"),    9, FALSE, CLEAN, 0, NULL,
    "r 0 0 " T1 " " T1 "; r " T1 " 0 " T1 " " T1 "; r " T2 " 0 " T1 " " T1 "; "
    "r 0 " T1 " " T1 " " T1 "; r " T1 " " T1 " " T1 " " T1 "; r " T2 " " T1 " " T1 " " T1 "; "
    "r 0 " T2 " " T1 " " T1 "; r " T1 " " T2 " " T1 " " T1 "; r " T2 " " T2 " " T1 " " T1 }
};

typedef struct
{
  gdouble  x, y;
  gboolean outline;   /*  the line to the next point is on the edge of the page  */
} Point;

typedef struct
{
  GArray  *points;    /*  in pixels  */
  gboolean over;
  gdouble  card[5];   /*  x, y, w, h in pixels, and the angle, or w is 0  */
} Cell;

typedef struct
{
  const GimpSplitLayout   *layout;
  const GimpSplitSettings *settings;
  gdouble                  x, y, w, h;   /*  where 0..1 is, in pixels  */
  gdouble                  side;         /*  the short one of the page  */
} Place;


/*  shapes, all of them are polygons at last  */

static void
add (Cell    *cell,
     gdouble  x,
     gdouble  y)
{
  Point point = { x, y, FALSE };

  g_array_append_val (cell->points, point);
}

static void
add_curve (Cell    *cell,
           gdouble  x1,
           gdouble  y1,
           gdouble  x2,
           gdouble  y2,
           gdouble  x3,
           gdouble  y3)
{
  Point p = g_array_index (cell->points, Point, cell->points->len - 1);
  gint  i;

  for (i = 1; i <= 24; i++)
    {
      gdouble t = i / 24.0;
      gdouble u = 1.0 - t;

      add (cell,
           u * u * u * p.x + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3,
           u * u * u * p.y + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3);
    }
}

static void
add_heart (Cell    *cell,
           gdouble  x,
           gdouble  y,
           gdouble  size)
{
#define H(a) (x + ((a) - 0.5) * size)
#define V(a) (y + ((a) - 0.5) * size)
  add (cell, H (0.5), V (0.24));
  add_curve (cell, H (0.56), V (0.10), H (0.66), V (0.04), H (0.75), V (0.04));
  add_curve (cell, H (0.90), V (0.04), H (1.00), V (0.16), H (1.00), V (0.31));
  add_curve (cell, H (1.00), V (0.55), H (0.78), V (0.74), H (0.5),  V (0.97));
  add_curve (cell, H (0.22), V (0.74), H (0.00), V (0.55), H (0.00), V (0.31));
  add_curve (cell, H (0.00), V (0.16), H (0.10), V (0.04), H (0.25), V (0.04));
  add_curve (cell, H (0.34), V (0.04), H (0.44), V (0.10), H (0.5),  V (0.24));
#undef H
#undef V
}

static void
add_round (Cell    *cell,
           gdouble  x,
           gdouble  y,
           gdouble  radius,
           gint     n,
           gdouble  inner)
{
  gint i;

  for (i = 0; i < n; i++)
    {
      gdouble angle = 2.0 * G_PI * i / n - G_PI / 2.0;
      gdouble r     = (i & 1) ? radius * inner : radius;

      add (cell, x + r * cos (angle), y + r * sin (angle));
    }
}

/*  one side of a jigsaw piece, the knob is to the left of the way  */
static void
add_jigsaw_side (Cell    *cell,
                 gdouble  x1,
                 gdouble  y1,
                 gdouble  x2,
                 gdouble  y2,
                 gdouble  size,
                 gint     knob)
{
  gdouble length = hypot (x2 - x1, y2 - y1);
  gdouble dx     = (x2 - x1) / length;
  gdouble dy     = (y2 - y1) / length;
  gdouble nx     = dy  * knob;
  gdouble ny     = -dx * knob;
  gdouble mx     = (x1 + x2) / 2.0;
  gdouble my     = (y1 + y2) / 2.0;

#define AT(a, b) mx + (dx * (a) + nx * (b)) * size, my + (dy * (a) + ny * (b)) * size
  add (cell, x1, y1);
  if (knob)
    {
      add (cell, AT (-0.5, 0.0));
      add_curve (cell, AT (-0.18, 0.0),  AT (-0.18, 0.18), AT (-0.26, 0.36));
      add_curve (cell, AT (-0.42, 0.72), AT (-0.22, 0.92), AT (0.0, 0.92));
      add_curve (cell, AT (0.22, 0.92),  AT (0.42, 0.72),  AT (0.26, 0.36));
      add_curve (cell, AT (0.18, 0.18),  AT (0.18, 0.0),   AT (0.5, 0.0));
    }
#undef AT
}

static void
add_letter (Cell    *cell,
            gchar    letter,
            gdouble  x,
            gdouble  y,
            gdouble  w,
            gdouble  h)
{
  static const gdouble l[] = { 0, 0, .4, 0, .4, .68, 1, .68, 1, 1, 0, 1 };
  static const gdouble v[] = { 0, 0, .38, 0, .5, .56, .62, 0, 1, 0, .7, 1, .3, 1 };
  static const gdouble e[] = { 0, 0, 1, 0, 1, .27, .4, .27, .4, .37, .92, .37, .92, .63,
                               .4, .63, .4, .73, 1, .73, 1, 1, 0, 1 };
  const gdouble *p = letter == 'L' ? l : letter == 'V' ? v : e;
  gint           n = letter == 'L' ? 6 : letter == 'V' ? 7 : 12;
  gint           i;

  for (i = 0; i < n; i++)
    add (cell, x + p[i * 2] * w, y + p[i * 2 + 1] * h);
}

static gdouble
next_number (const gchar **text)
{
  gchar   *end;
  gdouble  number;

  while (**text == ' ')
    (*text)++;

  number = g_ascii_strtod (*text, &end);
  *text  = end;

  return number;
}

static gboolean
has_number (const gchar *text)
{
  while (*text == ' ')
    text++;

  return g_ascii_isdigit (*text) || *text == '.' || *text == '-';
}

/*  even noise from -1 to 1, the same for the same place  */
static gdouble
noise (gdouble x,
       guint   seed)
{
  gint    i = floor (x);
  gdouble t = x - i;
  gdouble v[2];
  gint    k;

  for (k = 0; k < 2; k++)
    {
      guint32 h = (guint32) (i + k) * 374761393u + seed * 668265263u;

      h    = (h ^ (h >> 13)) * 1274126177u;
      v[k] = ((h ^ (h >> 16)) & 0xffff) / 32767.5 - 1.0;
    }

  t = t * t * (3.0 - 2.0 * t);

  return v[0] + t * (v[1] - v[0]);
}

/*  how far an edge is moved, at @along of it. @seed is another one for each sheet
 *  of paper, whose fibres are not the same as those of the next one
 */
static gdouble
get_shift (const Place *place,
           gdouble      along,
           guint        line,
           guint        seed)
{
  gdouble t;

  switch (place->layout->style)
    {
    case STYLE_WAVES:
      return 0.035 * place->side * sin (along * 2.0 * G_PI * 1.5);

    case STYLE_ZIGZAG:
      t = along * 5.0;
      t = t - floor (t);
      return 0.03 * place->side * (t < 0.5 ? 4.0 * t - 1.0 : 3.0 - 4.0 * t);

    case STYLE_TORN:
      return place->side * (0.016  * noise (along * 5.0,   line) +
                            0.007  * noise (along * 19.0,  line + 7) +
                            0.009  * noise (along * 31.0,  seed + 11) +
                            0.003  * noise (along * 110.0, seed + 23) +
                            0.0015 * noise (along * 260.0, seed + 41));
    default:
      return 0.0;
    }
}

/*  Divides the edges and moves them. Two neighbours have the same edge, so the
 *  shift may only depend on the place
 */
static void
bend_edges (const Place *place,
            Cell        *cell,
            guint        seed)
{
  GArray *old  = cell->points;
  gint    n    = place->layout->style == STYLE_TORN ? 400 : 100;
  guint   i;
  gint    k;

  cell->points = g_array_new (FALSE, FALSE, sizeof (Point));

  for (i = 0; i < old->len; i++)
    {
      Point    a      = g_array_index (old, Point, i);
      Point    b      = g_array_index (old, Point, (i + 1) % old->len);
      gboolean across = fabs (b.x - a.x) > fabs (b.y - a.y);
      guint    line;

      if (a.outline)
        {
          Point point = a;

          /*  the end of the edge before it was moved along the page  */
          g_array_append_val (cell->points, point);
          continue;
        }

      /*  the middle of the edge says which one it is  */
      line = across ? 100 + RINT ((a.y + b.y) / 2.0 / place->h * 40.0) :
                      200 + RINT ((a.x + b.x) / 2.0 / place->w * 40.0);

      for (k = 0; k <= n; k++)
        {
          gdouble t     = (gdouble) k / n;
          gdouble x     = a.x + t * (b.x - a.x);
          gdouble y     = a.y + t * (b.y - a.y);
          gdouble shift = across ? get_shift (place, (x - place->x) / place->w, line, seed) :
                                   get_shift (place, (y - place->y) / place->h, line, seed);
          Point   point = { x + (across ? 0.0 : shift), y + (across ? shift : 0.0), FALSE };

          g_array_append_val (cell->points, point);
        }
    }

  g_array_unref (old);
}

static void
place_init (Place                   *place,
            const GimpSplitLayout   *layout,
            const GimpSplitSettings *settings,
            gint                     width,
            gint                     height)
{
  gdouble edge;

  place->layout   = layout;
  place->settings = settings;
  place->side     = MIN (width, height);

  edge = settings->edge * place->side;

  place->x = edge;
  place->y = edge;
  place->w = MAX (1.0, width  - 2.0 * edge);
  place->h = MAX (1.0, height - 2.0 * edge);

  if (layout->style == STYLE_SQUARE)
    {
      gdouble side = MIN (place->w, place->h);

      place->x = (width  - side) / 2.0;
      place->y = (height - side) / 2.0;
      place->w = place->h = side;
    }
}

static void
cell_clear (Cell *cell)
{
  g_clear_pointer (&cell->points, g_array_unref);
}

/*  reads the shape which begins at @text  */
static void
cell_read (Cell        *cell,
           const Place *place,
           const gchar *text,
           guint        seed)
{
  gdouble  n[8] = { 0.0, };
  gdouble  small = MIN (place->w, place->h);
  gdouble  x, y, w, h;
  gchar    kind;
  guint    i;

  memset (cell, 0, sizeof (Cell));
  cell->points = g_array_new (FALSE, FALSE, sizeof (Point));

  while (*text == ' ' || *text == '+')
    cell->over |= *text++ == '+';

  kind = *text++;

  if (kind == 'p')
    {
      while (has_number (text))
        {
          x = next_number (&text);
          y = next_number (&text);
          add (cell, place->x + x * place->w, place->y + y * place->h);
        }
    }
  else
    {
      for (i = 0; i < G_N_ELEMENTS (n) && has_number (text); i++)
        n[i] = next_number (&text);

      x = place->x + n[0] * place->w;
      y = place->y + n[1] * place->h;
      w = n[2] * place->w;
      h = n[3] * place->h;

      switch (kind)
        {
        case 'r':
          add (cell, x,     y);
          add (cell, x + w, y);
          add (cell, x + w, y + h);
          add (cell, x,     y + h);
          break;

        case 'o':
          add_round (cell, x, y, n[2] * small / 2.0, 180, 1.0);
          break;

        case 'x':
          add_round (cell, x, y, n[2] * small / 2.0, 6, 1.0);
          break;

        case 's':
          add_round (cell, x, y, n[2] * small / 2.0, 10, 0.5);
          break;

        case 'h':
          add_heart (cell, x, y, n[2] * small);
          break;

        case 'c':
          {
            /*  a disc over a side of the page, round at every size: it is at n[0]
             *  in the middle, and at n[1] at the top and the bottom
             */
            gdouble mid  = n[0] * place->w;
            gdouble end  = n[1] * place->w;
            gdouble half = place->h / 2.0;
            gdouble r    = (half * half + (end - mid) * (end - mid)) / (2.0 * fabs (end - mid));
            gdouble cx   = place->x + mid + (end > mid ? r : -r);
            gdouble max  = asin (MIN (1.0, half / r));

            for (i = 0; i <= 60; i++)
              {
                gdouble a = -max + 2.0 * max * i / 60.0;

                add (cell,
                     cx + (end > mid ? -1.0 : 1.0) * r * cos (a),
                     place->y + half + r * sin (a));
              }

            x = place->x + (end > mid ? place->w : 0.0);
            add (cell, x, place->y + place->h);
            add (cell, x, place->y);
          }
          break;

        case 'a':
          {
            gdouble r = MIN (w / 2.0, h);

            add (cell, x + w, y + h);
            add (cell, x,     y + h);
            for (i = 0; i <= 60; i++)
              add (cell,
                   x + w / 2.0 - r * cos (G_PI * i / 60.0),
                   y + r       - r * sin (G_PI * i / 60.0));
          }
          break;

        case 'k':
          {
            gdouble a = n[4] * G_PI / 180.0;
            gint    k;

            /*  three beside each other on a wide page are three rows on a tall one  */
            if (place->layout->n_cells == 6 && place->h > place->w)
              {
                x = place->x + (1.0 - n[1]) * place->w;
                y = place->y + n[0] * place->h;
              }

            w = sqrt (place->w * place->h);
            w = MIN (w, (place->layout->n_cells == 6 ? 1.35 : 1.04) * small);
            h = n[3] * w;
            w = n[2] * w;

            for (k = 0; k < 4; k++)
              {
                gdouble px = (k == 1 || k == 2) ? w / 2.0 : -w / 2.0;
                gdouble py = (k >= 2)           ? h / 2.0 : -h / 2.0;

                add (cell,
                     x + px * cos (a) - py * sin (a),
                     y + px * sin (a) + py * cos (a));
              }

            cell->card[0] = x;
            cell->card[1] = y;
            cell->card[2] = w;
            cell->card[3] = h;
            cell->card[4] = a;
          }
          break;

        case 'j':
          {
            gdouble size = MIN (w, h) * 0.3;

            add_jigsaw_side (cell, x, y,         x + w, y,     size, n[5]);
            add_jigsaw_side (cell, x + w, y,     x + w, y + h, size, n[6]);
            add_jigsaw_side (cell, x + w, y + h, x, y + h,     size, n[7]);
            add_jigsaw_side (cell, x, y + h,     x, y,         size, n[4]);
          }
          break;

        case 'O':
          {
            gdouble k;

            /*  between a circle and a rectangle, like the other letters  */
            for (i = 0; i < 180; i++)
              {
                gdouble a = 2.0 * G_PI * i / 180.0;
                gdouble c = cos (a);
                gdouble s = sin (a);

                k = 1.0 / pow (pow (fabs (c), 3.0) + pow (fabs (s), 3.0), 1.0 / 3.0);
                add (cell, x + w / 2.0 * (1.0 + k * c), y + h / 2.0 * (1.0 + k * s));
              }
          }
          break;

        case 'L':
        case 'V':
        case 'E':
          add_letter (cell, kind, x, y, w, h);
          break;

        default:
          g_warn_if_reached ();
          break;
        }
    }

  for (i = 0; i < cell->points->len; i++)
    {
      Point *a = &g_array_index (cell->points, Point, i);
      Point *b = &g_array_index (cell->points, Point, (i + 1) % cell->points->len);

      a->outline = ((a->x < place->x + 0.01 && b->x < place->x + 0.01)                             ||
                    (a->y < place->y + 0.01 && b->y < place->y + 0.01)                             ||
                    (a->x > place->x + place->w - 0.01 && b->x > place->x + place->w - 0.01) ||
                    (a->y > place->y + place->h - 0.01 && b->y > place->y + place->h - 0.01));
    }

  if (place->layout->style == STYLE_WAVES  ||
      place->layout->style == STYLE_ZIGZAG ||
      place->layout->style == STYLE_TORN)
    bend_edges (place, cell, seed);
}

static const gchar *
find_cell (const GimpSplitLayout *layout,
           gint                   cell)
{
  const gchar *text = layout->cells;

  while (cell-- > 0)
    {
      text = strchr (text, ';');
      g_return_val_if_fail (text != NULL, layout->cells);
      text++;
    }

  return text;
}


/*  drawing  */

static void
cell_path (const Cell *cell,
           cairo_t    *cr)
{
  guint i;

  cairo_new_path (cr);
  for (i = 0; i < cell->points->len; i++)
    {
      const Point *p = &g_array_index (cell->points, Point, i);

      cairo_line_to (cr, p->x, p->y);
    }
  cairo_close_path (cr);
}

/*  only the edges with a neighbour, those of the page stay where they are  */
static void
cell_inner_path (const Cell *cell,
                 cairo_t    *cr)
{
  guint    n     = cell->points->len;
  guint    start = 0;
  gboolean open  = FALSE;
  guint    i;

  for (i = 0; i < n; i++)
    if (g_array_index (cell->points, Point, i).outline)
      start = i + 1;

  if (start == 0)
    {
      cell_path (cell, cr);
      return;
    }

  cairo_new_path (cr);
  for (i = 0; i < n; i++)
    {
      const Point *a = &g_array_index (cell->points, Point, (start + i) % n);
      const Point *b = &g_array_index (cell->points, Point, (start + i + 1) % n);

      if (a->outline)
        {
          open = FALSE;
          continue;
        }

      if (! open)
        cairo_move_to (cr, a->x, a->y);
      cairo_line_to (cr, b->x, b->y);
      open = TRUE;
    }
}

static void
blur_line (gfloat *line,
           gfloat *copy,
           gint    n,
           gint    stride,
           gint    radius,
           gboolean go_on)
{
  gdouble sum = 0.0;
  gint    i;

  for (i = 0; i < n; i++)
    copy[i] = line[i * stride];

#define AT(k) ((k) < 0 ? (go_on ? copy[0] : 0.0f) : \
               (k) >= n ? (go_on ? copy[n - 1] : 0.0f) : copy[k])
  for (i = -radius; i <= radius; i++)
    sum += AT (i);

  for (i = 0; i < n; i++)
    {
      line[i * stride]  = sum / (2 * radius + 1);
      sum              += AT (i + radius + 1) - AT (i - radius);
    }
#undef AT
}

/*  An edge that was blurred is where it was, but a corner has moved in  */
static void
round_corners (cairo_surface_t *surface,
               gdouble          radius,
               gboolean         go_on)
{
  gint    width  = cairo_image_surface_get_width  (surface);
  gint    height = cairo_image_surface_get_height (surface);
  gint    stride = cairo_image_surface_get_stride (surface);
  guchar *data   = cairo_image_surface_get_data   (surface);
  gint    r      = MAX (1, RINT (radius * 0.42));
  gfloat *values = g_new (gfloat, (gsize) width * height);
  gfloat *copy   = g_new (gfloat, MAX (width, height));
  gfloat  slope  = (2 * r + 1) * 1.1f;
  gint    x, y, k;

  cairo_surface_flush (surface);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      values[(gsize) y * width + x] = data[(gsize) y * stride + x] / 255.0f;

  for (k = 0; k < 3; k++)
    {
      for (y = 0; y < height; y++)
        blur_line (values + (gsize) y * width, copy, width, 1, r, go_on);
      for (x = 0; x < width; x++)
        blur_line (values + x, copy, height, width, r, go_on);
    }

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gfloat v = (values[(gsize) y * width + x] - 0.5f) * slope + 0.5f;

        data[(gsize) y * stride + x] = CLAMP (v, 0.0f, 1.0f) * 255.0f + 0.5f;
      }

  cairo_surface_mark_dirty (surface);
  g_free (values);
  g_free (copy);
}

static void
cell_get_bounds (const Cell    *cell,
                 gdouble        more,
                 gint           width,
                 gint           height,
                 GeglRectangle *rect)
{
  gdouble x1 = G_MAXDOUBLE;
  gdouble y1 = G_MAXDOUBLE;
  gdouble x2 = -G_MAXDOUBLE;
  gdouble y2 = -G_MAXDOUBLE;
  guint   i;

  for (i = 0; i < cell->points->len; i++)
    {
      const Point *p = &g_array_index (cell->points, Point, i);

      x1 = MIN (x1, p->x); x2 = MAX (x2, p->x);
      y1 = MIN (y1, p->y); y2 = MAX (y2, p->y);
    }

  rect->x      = floor (x1 - more + 0.01);
  rect->y      = floor (y1 - more + 0.01);
  rect->width  = ceil (x2 + more - 0.01) - rect->x;
  rect->height = ceil (y2 + more - 0.01) - rect->y;

  if (! gegl_rectangle_intersect (rect, rect,
                                  GEGL_RECTANGLE (0, 0, width, height)))
    *rect = *GEGL_RECTANGLE (0, 0, 1, 1);
}


/*  public functions  */

const GimpSplitLayout *
gimp_split_layouts_get (gint *n_layouts)
{
  if (n_layouts)
    *n_layouts = G_N_ELEMENTS (layouts);

  return layouts;
}

const GimpSplitLayout *
gimp_split_layout_find (const gchar *id)
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (layouts); i++)
    if (! g_strcmp0 (layouts[i].id, id))
      return &layouts[i];

  return NULL;
}

void
gimp_split_layout_draw_cell (const GimpSplitLayout   *layout,
                             const GimpSplitSettings *settings,
                             gint                     index,
                             cairo_t                 *cr,
                             gint                     width,
                             gint                     height)
{
  Place            place;
  Cell             cell;
  GeglRectangle    rect;
  cairo_surface_t *surface;
  cairo_t         *mask;
  gdouble          gap;
  gint             i;

  g_return_if_fail (layout != NULL && settings != NULL);
  g_return_if_fail (index >= 0 && index < layout->n_cells);

  place_init (&place, layout, settings, width, height);
  cell_read (&cell, &place, find_cell (layout, index), index * 31);
  cell_get_bounds (&cell, 0.0, width, height, &rect);

  gap     = settings->gap * place.side;
  surface = cairo_image_surface_create (CAIRO_FORMAT_A8, rect.width, rect.height);
  mask    = cairo_create (surface);

  cairo_translate (mask, -rect.x, -rect.y);
  cairo_set_line_join (mask, CAIRO_LINE_JOIN_ROUND);
  cairo_set_line_cap (mask, CAIRO_LINE_CAP_ROUND);

  cell_path (&cell, mask);
  cairo_fill (mask);

  if (layout->clip)
    {
      Cell clip;

      cell_read (&clip, &place, layout->clip, 0);
      cell_path (&clip, mask);
      cairo_set_operator (mask, CAIRO_OPERATOR_DEST_IN);
      cairo_fill (mask);
      cell_clear (&clip);
    }

  cairo_set_operator (mask, CAIRO_OPERATOR_DEST_OUT);

  if (gap > 0.0 && ! cell.over)
    {
      cell_inner_path (&cell, mask);
      cairo_set_line_width (mask, gap);
      cairo_stroke (mask);
    }

  /*  what lies on top of it  */
  for (i = index + 1; i < layout->n_cells; i++)
    {
      Cell over;

      cell_read (&over, &place, find_cell (layout, i), i * 31);

      if (over.over)
        {
          cell_path (&over, mask);
          cairo_fill_preserve (mask);

          if (gap > 0.0)
            {
              cairo_set_line_width (mask, 2.0 * gap);
              cairo_stroke (mask);
            }
          cairo_new_path (mask);
        }

      cell_clear (&over);
    }

  cairo_destroy (mask);

  if (settings->round * place.side >= 1.0)
    round_corners (surface, settings->round * place.side,
                   settings->edge <= 0.0 && layout->style != STYLE_FILM);

  cairo_mask_surface (cr, surface, rect.x, rect.y);

  cairo_surface_destroy (surface);
  cell_clear (&cell);
}

static void
set_color (cairo_t *cr,
           guint32  color,
           gdouble  alpha)
{
  cairo_set_source_rgba (cr,
                         ((color >> 16) & 0xff) / 255.0,
                         ((color >> 8)  & 0xff) / 255.0,
                         ( color        & 0xff) / 255.0, alpha);
}

/*  the white paper of an instant photo, which is wider below  */
static void
draw_card (cairo_t    *cr,
           const Cell *cell)
{
  gdouble w      = cell->card[2];
  gdouble h      = cell->card[3];
  gdouble border = w * 0.07;
  gint    k;

  cairo_save (cr);
  cairo_translate (cr, cell->card[0], cell->card[1]);
  cairo_rotate (cr, cell->card[4]);

  /*  many thin layers are a soft shadow  */
  for (k = 12; k > 0; k--)
    {
      gdouble more = w * 0.003 * k;

      cairo_set_source_rgba (cr, 0.16, 0.1, 0.05, 0.022);
      cairo_rectangle (cr,
                       -w / 2.0 - border - more + w * 0.008,
                       -h / 2.0 - border - more + w * 0.02,
                       w + 2.0 * border + 2.0 * more,
                       h + border + w * 0.22 + 2.0 * more);
      cairo_fill (cr);
    }

  cairo_set_source_rgb (cr, 0.995, 0.992, 0.98);
  cairo_rectangle (cr, -w / 2.0 - border, -h / 2.0 - border,
                   w + 2.0 * border, h + border + w * 0.22);
  cairo_fill (cr);

  cairo_restore (cr);
}

/*  the holes on both sides of a film  */
static void
draw_film (cairo_t *cr,
           gint     width,
           gint     height)
{
  gdouble w    = width * 0.055;
  gdouble h    = w * 0.72;
  gint    n    = MAX (3, RINT (height / (h * 1.9)));
  gdouble step = (gdouble) height / n;
  gdouble r    = h * 0.22;
  gint    i, k;

  cairo_set_source_rgb (cr, 0.96, 0.95, 0.92);

  for (i = 0; i < n; i++)
    for (k = 0; k < 2; k++)
      {
        gdouble x = k ? width * 0.93 - w / 2.0 : width * 0.07 - w / 2.0;
        gdouble y = (i + 0.5) * step - h / 2.0;

        cairo_new_path (cr);
        cairo_arc (cr, x + w - r, y + r,     r, -G_PI / 2.0, 0.0);
        cairo_arc (cr, x + w - r, y + h - r, r, 0.0, G_PI / 2.0);
        cairo_arc (cr, x + r,     y + h - r, r, G_PI / 2.0, G_PI);
        cairo_arc (cr, x + r,     y + r,     r, G_PI, 1.5 * G_PI);
        cairo_close_path (cr);
        cairo_fill (cr);
      }
}

void
gimp_split_layout_draw_page (const GimpSplitLayout   *layout,
                             const GimpSplitSettings *settings,
                             cairo_t                 *cr,
                             gint                     width,
                             gint                     height)
{
  Place place;
  gint  i, k;

  g_return_if_fail (layout != NULL && settings != NULL);

  place_init (&place, layout, settings, width, height);

  cairo_save (cr);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
  set_color (cr, settings->color, 1.0);
  cairo_rectangle (cr, 0, 0, width, height);
  cairo_fill (cr);

  if (layout->style == STYLE_FILM)
    draw_film (cr, width, height);

  for (i = 0; i < layout->n_cells; i++)
    {
      Cell cell;

      if (layout->style != STYLE_CARDS &&
          layout->style != STYLE_COMIC &&
          layout->style != STYLE_TORN)
        break;

      cell_read (&cell, &place, find_cell (layout, i), i * 31);

      switch (layout->style)
        {
        case STYLE_CARDS:
          draw_card (cr, &cell);
          break;

        case STYLE_COMIC:
          /*  the ink around a picture, its inner half is covered by the photo  */
          {
            gdouble ink = MIN (0.0055, settings->gap * 0.4) * place.side;

            cairo_push_group (cr);
            set_color (cr, 0x101010, 1.0);
            cell_path (&cell, cr);
            cairo_fill (cr);
            cairo_set_operator (cr, CAIRO_OPERATOR_DEST_OUT);
            cell_inner_path (&cell, cr);
            cairo_set_line_width (cr, MAX (0.0, settings->gap * place.side - 2.0 * ink));
            cairo_stroke (cr);
            cairo_pop_group_to_source (cr);
            cairo_paint (cr);

            if (settings->edge > 0.0)
              {
                set_color (cr, 0x101010, 1.0);
                cairo_rectangle (cr, place.x - ink / 2.0, place.y - ink / 2.0,
                                 place.w + ink, place.h + ink);
                cairo_set_line_width (cr, ink);
                cairo_stroke (cr);
                set_color (cr, settings->color, 1.0);
              }
          }
          break;

        case STYLE_TORN:
          /*  the sheet lies on the one before, with a soft shadow below its edge  */
          for (k = 5; k > 0; k--)
            {
              cairo_set_source_rgba (cr, 0.1, 0.08, 0.05, 0.035);
              cell_inner_path (&cell, cr);
              cairo_set_line_width (cr, settings->gap * place.side * 0.22 * k);
              cairo_stroke (cr);
            }
          break;
        }

      cell_clear (&cell);
    }

  cairo_restore (cr);
}

void
gimp_split_layout_get_cell_rect (const GimpSplitLayout   *layout,
                                 const GimpSplitSettings *settings,
                                 gint                     index,
                                 gint                     width,
                                 gint                     height,
                                 GeglRectangle           *rect)
{
  GimpSplitSettings other = *settings;
  GeglRectangle     now;
  Place             place;
  Cell              cell;

  g_return_if_fail (layout != NULL && settings != NULL && rect != NULL);
  g_return_if_fail (index >= 0 && index < layout->n_cells);

  place_init (&place, layout, settings, width, height);
  cell_read (&cell, &place, find_cell (layout, index), index * 31);
  cell_get_bounds (&cell, 0.0, width, height, &now);
  cell_clear (&cell);

  /*  without an edge it is largest  */
  other.edge = 0.0;
  place_init (&place, layout, &other, width, height);
  cell_read (&cell, &place, find_cell (layout, index), index * 31);
  cell_get_bounds (&cell, 0.0, width, height, rect);
  cell_clear (&cell);

  gegl_rectangle_bounding_box (rect, rect, &now);
}
