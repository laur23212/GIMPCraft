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

/* gimptitlestyle.c — The finished styles of titles, as math.
 *
 * exports: see gimptitlestyle.h
 * used_by: see gimptitlestyle.h
 * rules:   see gimptitlestyle.h. It runs for every letter that is typed, keep
 *          it fast: only what is around the text is calculated, in threads.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 *          claude-opus-5-6 | anthropic | 2026-12-28 | paper, hand drawn and
 *          shiny styles | added
 *          claude-opus-5-6 | anthropic | 2027-01-01 | craft and print styles |
 *          added, see gimptitlecraft.h
 */

#include "config.h"

#include <string.h>

#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "gimptitlestyle.h"


#define THREAD_COST 32.0
#define FAR_AWAY    1e10f


/*  A color, made from the one of the text  */
typedef struct
{
  gfloat hue;     /*  degrees to turn it                      */
  gfloat light;   /*  from -1, black, to 1, white             */
} Tint;

/*  What the letters are made of, with light on their round or cut edges  */
typedef enum
{
  MATERIAL_NONE,
  MATERIAL_METAL,
  MATERIAL_FOIL,       /*  thin metal, not quite flat  */
  MATERIAL_CRYSTAL,
  MATERIAL_GLASS,      /*  the photo can be seen through it  */
  MATERIAL_HOLOGRAM,
  MATERIAL_MARBLE,
  MATERIAL_GLITTER,
  MATERIAL_GALAXY,
  MATERIAL_MOLTEN
} Material;

/*  What is behind the letters  */
typedef enum
{
  BOX_ROUND,
  BOX_TORN,        /*  a piece of paper, torn off                   */
  BOX_MARKER,      /*  every line, painted over with a highlighter  */
  BOX_RIBBON,
  BOX_FRAME,       /*  only a line around it, like a stamp          */
  BOX_TILES        /*  a piece of paper for every letter            */
} BoxKind;

/*  Drawn in their own way, see gimptitlemotion.h and gimptitlecraft.h  */
typedef enum
{
  LOOK_NONE,

  LOOK_WINDOW,      /*  a plate, the photo is seen through the letters  */
  LOOK_ENGRAVED,    /*  fine lines, like on a banknote                  */
  LOOK_CONTOUR,     /*  thin lines that follow the letters              */
  LOOK_RULES,       /*  a thin line above and below                     */
  LOOK_HORIZON,     /*  the letters disappear in the photo              */

  LOOK_SPOTLIGHT,
  LOOK_SUNBEAMS,
  LOOK_VELOCITY,
  LOOK_RISE,
  LOOK_FOCUS,
  LOOK_STARDUST,
  LOOK_SPLIT,
  LOOK_ECHO,
  LOOK_TIDE,
  LOOK_PRISM,
  LOOK_SPARKLER,
  LOOK_BREEZE,

  /*  from here on see gimptitlecraft.h  */
  LOOK_SPLICE,
  LOOK_LONG_SHADOW,
  LOOK_HALFTONE,
  LOOK_MISPRINT,
  LOOK_BALLOON,
  LOOK_VARSITY,
  LOOK_EMBROIDERY,
  LOOK_CROSS_STITCH,
  LOOK_PIXEL,
  LOOK_WATERCOLOR,
  LOOK_LETTERPRESS,
  LOOK_PAPERCUT,
  LOOK_FLUFFY,
  LOOK_AURA,
  LOOK_MARQUEE,
  LOOK_DRIP,
  LOOK_SKETCH,
  LOOK_STRIPES,
  LOOK_COOKIE,
  LOOK_SPRAY
} Look;

typedef struct
{
  GimpTitleStyleInfo info;

  Tint   top;              /*  the letters, from the top to the bottom  */
  Tint   middle;
  Tint   bottom;

  gfloat line;             /*  around the letters                       */
  Tint   line_tint;
  gfloat line2;            /*  around the first line                    */
  Tint   line2_tint;

  gfloat deep_x, deep_y;   /*  makes blocks out of the letters          */
  Tint   deep_tint;

  gfloat glow;             /*  how far the light goes                   */
  gfloat glow_strength;
  Tint   glow_tint;

  gfloat shadow_y;
  gfloat shadow_blur;
  gfloat shadow_strength;

  gfloat box;              /*  space between the letters and the box    */
  BoxKind box_kind;

  gint   stripes;          /*  the block is made of that many colors ... */
  Tint   stripes_tint;     /*  ... from "deep_tint" to this one         */

  gfloat echo_x, echo_y;   /*  copies of the letters on both sides      */
  Tint   echo_tint;
  Tint   echo2_tint;

  gboolean split;          /*  a horizon in the middle of the letters,  */
  Tint   split_tint;       /*  this is the color right below it         */
  gfloat turn;             /*  of the hue, from the left to the right   */

  gfloat bevel;            /*  round edges, light from the top left     */
  gfloat bevel_strength;
  gfloat lift;             /*  shadow of the letters on what is below   */
  gfloat grain;            /*  holes, like chalk                        */
  gfloat fiber;            /*  the surface of paper                     */

  Material material;       /*  instead of the three colors              */
  gfloat   edge;           /*  how wide the edges of the material are   */
  gboolean chisel;         /*  straight edges, not round ones           */
  gboolean metal_line;     /*  the first line is made of metal          */
  gfloat   tube;           /*  only the outline, as thick as this       */

  Look     look;           /*  instead of all of this                   */
  gfloat   reach;          /*  how far it goes beyond the letters       */
} Style;

typedef struct
{
  gint y1;
  gint y2;
} Line;

/*  what the threads work on  */
typedef struct
{
  const gfloat *src;
  gfloat       *dest;
  gint          width;
  gint          height;
  gfloat        a;
  gfloat        b;
} Job;


#define BLACK { 0.0f, -1.0f }
#define WHITE { 0.0f,  1.0f }

static const Style styles[GIMP_TITLE_N_STYLES] =
{
  /*  CLEAN  */
  { { "Montserrat Bold", 0.85f, 0.0f, 0xffffff },
    .shadow_y = 0.03f, .shadow_blur = 0.16f, .shadow_strength = 0.75f },
  /*  POP  */
  { { "Montserrat Black", 0.9f, 0.0f, 0xffffff },
    .line = 0.07f, .line_tint = BLACK,
    .shadow_y = 0.06f, .shadow_blur = 0.12f, .shadow_strength = 0.6f },
  /*  NEON  */
  { { "Coiny", 1.0f, 0.02f, 0xff39e4 },
    .top = { 0.0f, 0.88f }, .middle = { 0.0f, 0.8f }, .bottom = { 0.0f, 0.7f },
    .line = 0.025f, .line_tint = { 0.0f, 0.0f },
    .glow = 0.36f, .glow_strength = 1.25f, .glow_tint = { -18.0f, 0.0f },
    .shadow_y = 0.0f, .shadow_blur = 0.55f, .shadow_strength = 0.6f },
  /*  GOLD  */
  { { "EB Garamond Medium", 1.15f, 0.05f, 0xe2ab3f },
    .top = { 8.0f, 0.78f }, .middle = { 0.0f, 0.12f }, .bottom = { -6.0f, -0.2f },
    .line = 0.016f, .line_tint = { -6.0f, -0.78f },
    .glow = 0.22f, .glow_strength = 0.4f, .glow_tint = { 0.0f, 0.0f },
    .shadow_y = 0.04f, .shadow_blur = 0.12f, .shadow_strength = 0.75f },
  /*  SUNSET  */
  { { "Sigmar", 0.9f, 0.02f, 0xffb84d },
    .top = { 8.0f, 0.3f }, .middle = { -18.0f, 0.12f }, .bottom = { -68.0f, 0.2f },
    .line = 0.045f, .line_tint = { -126.0f, -0.3f },
    .deep_x = 0.045f, .deep_y = 0.085f, .deep_tint = { -126.0f, -0.45f },
    .shadow_y = 0.02f, .shadow_blur = 0.12f, .shadow_strength = 0.4f },
  /*  COMIC  */
  { { "Bangers", 1.2f, 0.02f, 0xffd92e },
    .top = { 0.0f, 0.15f }, .middle = { 0.0f, 0.0f }, .bottom = { -14.0f, 0.0f },
    .line = 0.035f, .line_tint = BLACK,
    .deep_x = 0.055f, .deep_y = 0.05f, .deep_tint = BLACK },
  /*  BRUSH  */
  { { "Kaushan Script", 1.15f, 0.0f, 0x2f8fd0 },
    .line = 0.05f, .line_tint = WHITE,
    .shadow_y = 0.04f, .shadow_blur = 0.12f, .shadow_strength = 0.5f },
  /*  LABEL  */
  { { "Montserrat Bold", 0.75f, 0.0f, 0xffe11a },
    .shadow_y = 0.04f, .shadow_blur = 0.14f, .shadow_strength = 0.35f,
    .box = 0.32f },
  /*  MOVIE  */
  { { "Bebas Neue", 1.15f, 0.14f, 0xffffff },
    .top = { 0.0f, 0.0f }, .middle = { 0.0f, 0.0f }, .bottom = { 0.0f, -0.28f },
    .shadow_y = 0.02f, .shadow_blur = 0.3f, .shadow_strength = 0.85f },
  /*  BLOCK  */
  { { "Montserrat Black", 0.95f, 0.01f, 0xff5547 },
    .top = { 6.0f, 0.3f }, .middle = { 0.0f, 0.0f }, .bottom = { 0.0f, 0.0f },
    .deep_x = -0.07f, .deep_y = 0.1f, .deep_tint = { -6.0f, -0.52f },
    .shadow_y = 0.06f, .shadow_blur = 0.16f, .shadow_strength = 0.5f },
  /*  BUBBLE  */
  { { "Coiny", 1.0f, 0.03f, 0xff6fae },
    .top = { 0.0f, 0.35f }, .middle = { 0.0f, 0.0f }, .bottom = { 14.0f, 0.0f },
    .line = 0.05f, .line_tint = WHITE,
    .line2 = 0.045f, .line2_tint = { 0.0f, -0.45f },
    .shadow_y = 0.05f, .shadow_blur = 0.1f, .shadow_strength = 0.35f },
  /*  ELEGANT  */
  { { "EB Garamond Medium", 1.1f, 0.08f, 0xffffff },
    .shadow_y = 0.02f, .shadow_blur = 0.2f, .shadow_strength = 0.8f },
  /*  STICKER  */
  { { "Rammetto One", 0.8f, 0.02f, 0xff5a4f },
    .top = { 10.0f, 0.12f }, .middle = { 0.0f, 0.0f }, .bottom = { -8.0f, -0.05f },
    .line = 0.10f, .line_tint = WHITE,
    .bevel = 0.05f, .bevel_strength = 0.35f,
    .shadow_y = 0.035f, .shadow_blur = 0.1f, .shadow_strength = 0.55f },
  /*  PAPER  */
  { { "Sigmar", 0.85f, 0.04f, 0x2fae9b },
    .line = 0.065f, .line_tint = { -120.0f, 0.9f },
    .line2 = 0.055f, .line2_tint = { 0.0f, -0.45f },
    .bevel = 0.015f, .bevel_strength = 0.25f, .lift = 0.6f, .fiber = 0.05f,
    .shadow_y = 0.05f, .shadow_blur = 0.12f, .shadow_strength = 0.6f },
  /*  SCRAPBOOK  */
  { { "Montserrat Black", 0.78f, 0.24f, 0xe8584f },
    .box = 0.12f, .box_kind = BOX_TILES, .fiber = 0.08f,
    .shadow_y = 0.035f, .shadow_blur = 0.09f, .shadow_strength = 0.6f },
  /*  TORN  */
  { { "Caveat Brush", 1.1f, 0.01f, 0xf8efdc },
    .box = 0.34f, .box_kind = BOX_TORN, .fiber = 0.06f,
    .shadow_y = 0.05f, .shadow_blur = 0.14f, .shadow_strength = 0.6f },
  /*  RIBBON  */
  { { "Montserrat Bold", 0.72f, 0.04f, 0xc8323f },
    .box = 0.26f, .box_kind = BOX_RIBBON, .fiber = 0.04f,
    .shadow_y = 0.05f, .shadow_blur = 0.12f, .shadow_strength = 0.5f },
  /*  MARKER  */
  { { "Caveat Brush", 1.1f, 0.01f, 0xffe53b },
    .box = 0.12f, .box_kind = BOX_MARKER },
  /*  CHALK  */
  { { "Caveat Brush", 1.15f, 0.02f, 0xffffff },
    .grain = 0.85f,
    .shadow_y = 0.0f, .shadow_blur = 0.14f, .shadow_strength = 0.35f },
  /*  DOODLE  */
  { { "Caveat Brush", 1.2f, 0.03f, 0xffc93c },
    .line = 0.04f, .line_tint = BLACK,
    .line2 = 0.055f, .line2_tint = WHITE,
    .shadow_y = 0.03f, .shadow_blur = 0.07f, .shadow_strength = 0.4f },
  /*  SEVENTIES  */
  { { "Rammetto One", 0.78f, 0.03f, 0xf28c28 },
    .top = { 14.0f, 0.86f }, .middle = { 14.0f, 0.82f }, .bottom = { 14.0f, 0.78f },
    .line = 0.022f, .line_tint = { -20.0f, -0.72f },
    .deep_x = 0.13f, .deep_y = 0.16f, .deep_tint = { 14.0f, 0.05f },
    .stripes = 3, .stripes_tint = { -34.0f, -0.35f },
    .shadow_y = 0.02f, .shadow_blur = 0.1f, .shadow_strength = 0.35f },
  /*  CANDY  */
  { { "Coiny", 1.0f, 0.04f, 0xff4fa0 },
    .top = { 0.0f, 0.3f }, .middle = { 0.0f, 0.0f }, .bottom = { -20.0f, 0.1f },
    .line = 0.05f, .line_tint = WHITE,
    .bevel = 0.07f, .bevel_strength = 0.8f, .lift = 0.35f,
    .shadow_y = 0.05f, .shadow_blur = 0.12f, .shadow_strength = 0.45f },
  /*  CHROME  */
  { { "Montserrat Black", 0.95f, 0.02f, 0xa3b3c6 },
    .material = MATERIAL_METAL, .edge = 0.035f, .chisel = TRUE,
    .line = 0.014f, .line_tint = { 0.0f, -0.8f },
    .deep_x = 0.0f, .deep_y = 0.05f, .deep_tint = { 0.0f, -0.45f },
    .stripes = 6, .stripes_tint = { 0.0f, -0.88f },
    .shadow_y = 0.04f, .shadow_blur = 0.14f, .shadow_strength = 0.7f },
  /*  ROSE GOLD  */
  { { "Kaushan Script", 1.25f, 0.01f, 0xe39a86 },
    .material = MATERIAL_METAL, .edge = 0.05f,
    .line = 0.01f, .line_tint = { -4.0f, -0.6f },
    .shadow_y = 0.03f, .shadow_blur = 0.14f, .shadow_strength = 0.7f },
  /*  FROST  */
  { { "Sigmar", 0.85f, 0.02f, 0x4db8ff },
    .top = { 0.0f, 0.95f }, .middle = { 0.0f, 0.55f }, .bottom = { 14.0f, 0.0f },
    .line = 0.028f, .line_tint = { 18.0f, -0.55f },
    .bevel = 0.05f, .bevel_strength = 0.6f,
    .glow = 0.26f, .glow_strength = 0.7f, .glow_tint = { 0.0f, 0.3f },
    .shadow_y = 0.02f, .shadow_blur = 0.2f, .shadow_strength = 0.4f },
  /*  GLITCH  */
  { { "Bebas Neue", 1.15f, 0.04f, 0x14e6f0 },
    .top = WHITE, .middle = WHITE, .bottom = WHITE,
    .echo_x = 0.05f, .echo_y = 0.012f,
    .echo_tint = { 0.0f, 0.0f }, .echo2_tint = { 165.0f, 0.0f },
    .shadow_y = 0.0f, .shadow_blur = 0.25f, .shadow_strength = 0.6f },
  /*  RAINBOW  */
  { { "Coiny", 1.0f, 0.03f, 0xff4b4b },
    .top = { 0.0f, 0.15f }, .middle = { 0.0f, 0.0f }, .bottom = { 0.0f, 0.0f },
    .turn = 285.0f,
    .line = 0.055f, .line_tint = WHITE,
    .bevel = 0.045f, .bevel_strength = 0.35f, .lift = 0.3f,
    .shadow_y = 0.04f, .shadow_blur = 0.12f, .shadow_strength = 0.5f },
  /*  STAMP  */
  { { "Montserrat Black", 0.78f, 0.06f, 0xe0342b },
    .box = 0.2f, .box_kind = BOX_FRAME, .grain = 0.6f },
  /*  ROYAL  */
  { { "Noto Serif Display SemiBold", 1.15f, 0.03f, 0xe0a83c },
    .material = MATERIAL_METAL, .edge = 0.09f, .chisel = TRUE,
    .line = 0.01f, .line_tint = { -6.0f, -0.75f },
    .deep_x = 0.02f, .deep_y = 0.055f, .deep_tint = { -8.0f, -0.5f },
    .stripes = 8, .stripes_tint = { -14.0f, -0.88f },
    .shadow_y = 0.05f, .shadow_blur = 0.18f, .shadow_strength = 0.8f },
  /*  FOIL  */
  { { "Noto Serif Display SemiBold", 1.0f, 0.14f, 0xd9ab55 },
    .material = MATERIAL_FOIL, .edge = 0.012f,
    .shadow_y = 0.015f, .shadow_blur = 0.12f, .shadow_strength = 0.75f },
  /*  LIQUID  */
  { { "Shrikhand", 1.1f, 0.02f, 0x8fa3bd },
    .material = MATERIAL_METAL, .edge = 0.14f,
    .shadow_y = 0.05f, .shadow_blur = 0.16f, .shadow_strength = 0.7f },
  /*  CRYSTAL  */
  { { "Montserrat Black", 0.95f, 0.03f, 0x14a884 },
    .material = MATERIAL_CRYSTAL, .edge = 0.07f, .chisel = TRUE,
    .line = 0.014f, .line_tint = { 0.0f, 0.75f },
    .glow = 0.2f, .glow_strength = 0.35f, .glow_tint = { 0.0f, 0.2f },
    .shadow_y = 0.04f, .shadow_blur = 0.16f, .shadow_strength = 0.6f },
  /*  GLASS  */
  { { "Montserrat Black", 1.0f, 0.02f, 0xe4f1ff },
    .material = MATERIAL_GLASS, .edge = 0.075f,
    .shadow_y = 0.04f, .shadow_blur = 0.16f, .shadow_strength = 0.55f },
  /*  HOLOGRAPHIC  */
  { { "Montserrat Black", 0.95f, 0.01f, 0xff8fd8 },
    .material = MATERIAL_HOLOGRAM, .edge = 0.035f,
    .line = 0.012f, .line_tint = { 0.0f, 0.92f },
    .shadow_y = 0.04f, .shadow_blur = 0.16f, .shadow_strength = 0.6f },
  /*  MARBLE  */
  { { "Noto Serif Display SemiBold", 1.15f, 0.05f, 0xdba545 },
    .material = MATERIAL_MARBLE, .edge = 0.02f,
    .line = 0.028f, .metal_line = TRUE,
    .shadow_y = 0.04f, .shadow_blur = 0.16f, .shadow_strength = 0.75f },
  /*  GLITTER  */
  { { "Shrikhand", 1.1f, 0.02f, 0xe8b23f },
    .material = MATERIAL_GLITTER, .edge = 0.03f,
    .line = 0.012f, .line_tint = { 6.0f, 0.65f },
    .glow = 0.2f, .glow_strength = 0.35f, .glow_tint = { 0.0f, 0.2f },
    .shadow_y = 0.04f, .shadow_blur = 0.16f, .shadow_strength = 0.65f },
  /*  GALAXY  */
  { { "Montserrat Black", 1.0f, 0.02f, 0x6a4dff },
    .material = MATERIAL_GALAXY, .edge = 0.02f,
    .line = 0.014f, .line_tint = { 20.0f, 0.75f },
    .glow = 0.32f, .glow_strength = 0.8f, .glow_tint = { 10.0f, 0.1f },
    .shadow_y = 0.0f, .shadow_blur = 0.3f, .shadow_strength = 0.4f },
  /*  MOLTEN  */
  { { "Montserrat Black", 1.0f, 0.02f, 0xff6a14 },
    .material = MATERIAL_MOLTEN, .edge = 0.035f,
    .glow = 0.32f, .glow_strength = 0.8f, .glow_tint = { -10.0f, 0.0f },
    .shadow_y = 0.0f, .shadow_blur = 0.3f, .shadow_strength = 0.6f },
  /*  NEON SIGN  */
  { { "Montserrat Bold", 1.1f, 0.07f, 0xff2f92 },
    .top = { 0.0f, 0.92f }, .middle = { 0.0f, 0.9f }, .bottom = { 0.0f, 0.88f },
    .tube = 0.016f, .line = 0.014f, .line_tint = { 0.0f, 0.15f },
    .glow = 0.42f, .glow_strength = 1.15f, .glow_tint = { -8.0f, 0.0f },
    .shadow_y = 0.0f, .shadow_blur = 0.4f, .shadow_strength = 0.7f },
  /*  OUTLINE  */
  { { "Montserrat Black", 1.05f, 0.05f, 0xffffff },
    .tube = 0.028f,
    .shadow_y = 0.02f, .shadow_blur = 0.14f, .shadow_strength = 0.65f },

  /*  EDITORIAL  */
  { { "Noto Serif Display Light", 1.35f, -0.01f, 0xfffaf0 },
    .shadow_y = 0.015f, .shadow_blur = 0.18f, .shadow_strength = 0.85f },
  /*  STATEMENT  */
  { { "Inter Display Black", 1.15f, -0.035f, 0xf6f1e7 },
    .shadow_y = 0.02f, .shadow_blur = 0.24f, .shadow_strength = 0.6f },
  /*  CHAMPAGNE  */
  { { "Noto Serif Display SemiBold Italic", 1.25f, 0.0f, 0xe6c48f },
    .top = { 4.0f, 0.62f }, .middle = { 0.0f, 0.12f }, .bottom = { -6.0f, -0.16f },
    .shadow_y = 0.02f, .shadow_blur = 0.18f, .shadow_strength = 0.8f },
  /*  ODYSSEY  */
  { { "Montserrat Medium", 0.68f, 0.42f, 0xffffff, 0.0f, TRUE },
    .glow = 0.4f, .glow_strength = 0.4f, .glow_tint = { 0.0f, 0.0f },
    .shadow_y = 0.0f, .shadow_blur = 0.6f, .shadow_strength = 0.8f },
  /*  WINDOW  */
  { { "Inter Display Black", 1.0f, -0.02f, 0xf7f3ea, 0.0f, TRUE },
    .look = LOOK_WINDOW, .reach = 0.56f },
  /*  ENGRAVED  */
  { { "Noto Serif Display SemiBold", 1.3f, 0.02f, 0xf1e3c4 },
    .look = LOOK_ENGRAVED, .reach = 0.2f },
  /*  CONTOUR  */
  { { "Inter Display Black", 1.0f, 0.12f, 0xffffff, 0.0f, TRUE },
    .look = LOOK_CONTOUR, .reach = 0.45f },
  /*  INVITATION  */
  { { "EB Garamond Medium", 0.95f, 0.14f, 0xfff6e4, 0.0f, TRUE },
    .look = LOOK_RULES, .reach = 0.6f },
  /*  HORIZON  */
  { { "Inter Display Black", 1.35f, -0.02f, 0xffffff, 0.0f, TRUE },
    .look = LOOK_HORIZON, .reach = 0.25f },
  /*  DUSK  */
  { { "Inter Display Black", 1.15f, -0.03f, 0xffa96b },
    .top = { 14.0f, 0.42f }, .middle = { 0.0f, 0.1f }, .bottom = { -45.0f, 0.12f },
    .turn = -85.0f,
    .shadow_y = 0.02f, .shadow_blur = 0.22f, .shadow_strength = 0.55f },

  /*  SPOTLIGHT  */
  { { "Inter Display Black", 1.1f, 0.0f, 0xffc56b, 0.42f, TRUE },
    .look = LOOK_SPOTLIGHT, .reach = 0.45f },
  /*  SUNBEAMS  */
  { { "Inter Display Black", 1.0f, 0.01f, 0xffc24d, 0.3f, TRUE },
    .look = LOOK_SUNBEAMS, .reach = 1.1f },
  /*  VELOCITY  */
  { { "Bebas Neue", 1.35f, 0.03f, 0x3fb8ff, 0.45f, TRUE },
    .look = LOOK_VELOCITY, .reach = 1.2f },
  /*  RISE  */
  { { "Inter Display Black", 1.15f, 0.02f, 0xf6f1e7, 0.42f, TRUE },
    .look = LOOK_RISE, .reach = 0.25f },
  /*  FOCUS  */
  { { "Noto Serif Display Light", 1.35f, 0.03f, 0xffffff, 0.3f, FALSE },
    .look = LOOK_FOCUS, .reach = 0.35f },
  /*  STARDUST  */
  { { "Noto Serif Display SemiBold", 1.2f, 0.03f, 0xffe3b0, 0.75f, TRUE },
    .look = LOOK_STARDUST, .reach = 1.25f },
  /*  SPLIT  */
  { { "Inter Display Black", 1.25f, -0.01f, 0xffffff, 0.5f, TRUE },
    .look = LOOK_SPLIT, .reach = 0.6f },
  /*  ECHO  */
  { { "Inter Display Black", 1.0f, 0.0f, 0xffffff, 0.6f, TRUE },
    .look = LOOK_ECHO, .reach = 1.1f },
  /*  TIDE  */
  { { "Montserrat Black", 1.15f, 0.02f, 0x19b7f5, 0.55f, TRUE },
    .look = LOOK_TIDE, .reach = 0.25f },
  /*  PRISM  */
  { { "Inter Display Black", 1.15f, 0.03f, 0xffffff, 0.6f, TRUE },
    .look = LOOK_PRISM, .reach = 0.45f },
  /*  SPARKLER  */
  { { "Kaushan Script", 1.35f, 0.0f, 0xffa82e, 0.72f, FALSE },
    .look = LOOK_SPARKLER, .reach = 0.65f },
  /*  BREEZE  */
  { { "Noto Serif Display SemiBold Italic", 1.3f, 0.02f, 0xe8455f, 0.3f, FALSE },
    .look = LOOK_BREEZE, .reach = 0.4f },

  /*  SPLICE  */
  { { "Montserrat Black", 1.0f, 0.01f, 0xff6f61, 0.0f, FALSE },
    .look = LOOK_SPLICE, .reach = 0.16f },
  /*  LONG SHADOW  */
  { { "Montserrat Black", 1.0f, 0.02f, 0xffd23f, 0.0f, FALSE },
    .look = LOOK_LONG_SHADOW, .reach = 1.05f },
  /*  HALFTONE  */
  { { "Bangers", 1.25f, 0.03f, 0xffd400, 0.0f, TRUE },
    .look = LOOK_HALFTONE, .reach = 0.22f },
  /*  MISPRINT  */
  { { "Inter Display Black", 1.1f, -0.01f, 0xff4f6d, 0.0f, FALSE },
    .look = LOOK_MISPRINT, .reach = 0.12f },
  /*  BALLOON  */
  { { "Baloo 2 ExtraBold", 1.15f, 0.05f, 0xff7fb0, 0.0f, FALSE },
    .look = LOOK_BALLOON, .reach = 0.36f },
  /*  VARSITY  */
  { { "Alfa Slab One", 0.95f, 0.1f, 0xc8202f, 0.0f, TRUE },
    .look = LOOK_VARSITY, .reach = 0.32f },
  /*  EMBROIDERY  */
  { { "Pacifico", 1.1f, 0.0f, 0xe2415a, 0.0f, FALSE },
    .look = LOOK_EMBROIDERY, .reach = 0.2f },
  /*  CROSS STITCH  */
  { { "Montserrat Black", 1.05f, 0.04f, 0xc4161c, 0.0f, TRUE },
    .look = LOOK_CROSS_STITCH, .reach = 0.56f },
  /*  PIXEL  */
  { { "Montserrat Black", 1.0f, 0.07f, 0xffc928, 0.0f, TRUE },
    .look = LOOK_PIXEL, .reach = 0.38f },
  /*  WATERCOLOR  */
  { { "Shrikhand", 1.15f, 0.02f, 0x2f8fd0, 0.0f, FALSE },
    .look = LOOK_WATERCOLOR, .reach = 0.1f },
  /*  LETTERPRESS  */
  { { "Abril Fatface", 1.15f, 0.03f, 0x7d8f86, 0.0f, FALSE },
    .look = LOOK_LETTERPRESS, .reach = 0.12f },
  /*  PAPERCUT  */
  { { "Inter Display Black", 1.25f, 0.03f, 0xff7a59, 0.0f, TRUE },
    .look = LOOK_PAPERCUT, .reach = 0.28f },
  /*  FLUFFY  */
  { { "Baloo 2 ExtraBold", 1.2f, 0.11f, 0xff9fcf, 0.0f, FALSE },
    .look = LOOK_FLUFFY, .reach = 0.4f },
  /*  AURA  */
  { { "Inter Display Black", 1.05f, 0.0f, 0xff8a3d, 0.0f, FALSE },
    .look = LOOK_AURA, .reach = 1.0f },
  /*  MARQUEE  */
  { { "Montserrat Black", 1.25f, 0.08f, 0xd1262e, 0.0f, TRUE },
    .look = LOOK_MARQUEE, .reach = 0.34f },
  /*  DRIP  */
  { { "Sigmar", 0.95f, 0.03f, 0x35c46a, 0.0f, FALSE },
    .look = LOOK_DRIP, .reach = 0.62f },
  /*  SKETCH  */
  { { "Fraunces Black", 1.15f, 0.03f, 0x2b3550, 0.0f, FALSE },
    .look = LOOK_SKETCH, .reach = 0.14f },
  /*  STRIPES  */
  { { "Inter Display Black", 1.25f, 0.01f, 0xff9a3c, 0.0f, TRUE },
    .look = LOOK_STRIPES, .reach = 0.3f },
  /*  COOKIE  */
  { { "Baloo 2 ExtraBold", 1.25f, 0.09f, 0xff86b7, 0.0f, FALSE },
    .look = LOOK_COOKIE, .reach = 0.38f },
  /*  SPRAY  */
  { { "Caveat Brush", 1.35f, 0.01f, 0xff3d8b, 0.0f, FALSE },
    .look = LOOK_SPRAY, .reach = 0.66f }
};


/*  private functions  */

static const Style *
get_style (gint style)
{
  return &styles[CLAMP (style, 0, GIMP_TITLE_N_STYLES - 1)];
}

static gfloat
get_brightness (const gfloat *color)
{
  return 0.3f * color[0] + 0.59f * color[1] + 0.11f * color[2];
}

static void
tint_color (const gfloat *color,
            const Tint   *tint,
            gfloat       *result)
{
  gfloat angle = tint->hue * G_PI / 180.0;
  gfloat c     = cosf (angle);
  gfloat s     = sinf (angle) / sqrtf (3.0f);
  gfloat k     = (1.0f - c) / 3.0f;
  gint   i;

  /*  around the axis of the grays  */
  for (i = 0; i < 3; i++)
    {
      gfloat value = (color[i]           * (c + k) +
                      color[(i + 1) % 3] * (k - s) +
                      color[(i + 2) % 3] * (k + s));

      value = CLAMP (value, 0.0f, 1.0f);

      if (tint->light > 0.0f)
        value += (1.0f - value) * tint->light;
      else
        value *= 1.0f + tint->light;

      result[i] = value;
    }
}

/*  A black line around black letters would not be seen, nor white on white  */
static void
get_line_color (const gfloat *color,
                const Tint   *tint,
                gfloat       *result)
{
  Tint other = *tint;

  if ((tint->light <= -1.0f && get_brightness (color) < 0.22f) ||
      (tint->light >=  1.0f && get_brightness (color) > 0.85f))
    other.light = -tint->light;

  tint_color (color, &other, result);
}

static void
run (gsize                           size,
     GeglParallelDistributeRangeFunc func,
     Job                            *job)
{
  gegl_parallel_distribute_range (size, THREAD_COST / MAX (1, job->width), func, job);
}

/*  The square of the distance to the next letter: first in the columns ...  */
static void
distance_columns (gsize    offset,
                  gsize    size,
                  gpointer data)
{
  Job     *job  = data;
  gint     n    = size;
  gint    *last = g_new (gint, n);
  gint     x, y;

  for (x = 0; x < n; x++)
    last[x] = -1;

  for (y = 0; y < job->height; y++)
    {
      const gfloat *s = job->src  + (gsize) y * job->width + offset;
      gfloat       *d = job->dest + (gsize) y * job->width + offset;

      for (x = 0; x < n; x++)
        {
          if (s[x] >= 0.5f)
            last[x] = y;

          d[x] = last[x] < 0 ? FAR_AWAY : SQR ((gfloat) (y - last[x]));
        }
    }

  for (x = 0; x < n; x++)
    last[x] = -1;

  for (y = job->height - 1; y >= 0; y--)
    {
      const gfloat *s = job->src  + (gsize) y * job->width + offset;
      gfloat       *d = job->dest + (gsize) y * job->width + offset;

      for (x = 0; x < n; x++)
        {
          if (s[x] >= 0.5f)
            last[x] = y;

          if (last[x] >= 0)
            d[x] = MIN (d[x], SQR ((gfloat) (last[x] - y)));
        }
    }

  g_free (last);
}

/*  ... then in the rows, see "Distance Transforms of Sampled Functions" by
 *  Felzenszwalb and Huttenlocher
 */
static void
distance_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  Job    *job = data;
  gint    w   = job->width;
  gfloat *f   = g_new (gfloat, w);
  gint   *v   = g_new (gint, w);
  gfloat *z   = g_new (gfloat, w + 1);
  gsize   y;
  gint    q;

  for (y = offset; y < offset + size; y++)
    {
      gfloat *d = job->dest + y * w;
      gint    k = -1;

      memcpy (f, d, w * sizeof (gfloat));

      for (q = 0; q < w; q++)
        {
          gfloat start = -FAR_AWAY;

          if (f[q] >= FAR_AWAY)
            continue;

          while (k >= 0)
            {
              start = ((f[q] + (gfloat) q * q) - (f[v[k]] + (gfloat) v[k] * v[k])) /
                      (2.0f * (q - v[k]));
              if (start > z[k])
                break;
              k--;
              start = -FAR_AWAY;
            }

          k++;
          v[k]     = q;
          z[k]     = start;
          z[k + 1] = FAR_AWAY;
        }

      if (k < 0)
        continue;

      for (q = 0, k = 0; q < w; q++)
        {
          while (z[k + 1] < q)
            k++;

          d[q] = SQR ((gfloat) (q - v[k])) + f[v[k]];
        }
    }

  g_free (f);
  g_free (v);
  g_free (z);
}

/*  "a" is how far to go  */
static void
grow_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  Job   *job = data;
  gsize  i;

  for (i = offset * job->width; i < (offset + size) * job->width; i++)
    {
      gfloat d = job->src[i];

      d = d >= SQR (job->a + 1.0f) ? 0.0f : job->a + 1.0f - sqrtf (d);
      job->dest[i] = CLAMP (d, 0.0f, 1.0f);
    }
}

/*  "a" and "b" are how far to pull it  */
static void
pull_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  Job  *job   = data;
  gint  steps = MAX (1, (gint) ceilf (MAX (fabsf (job->a), fabsf (job->b))));
  gint  w     = job->width;
  gint  y, x, i;

  for (y = offset; y < (gint) (offset + size); y++)
    {
      gfloat *d = job->dest + (gsize) y * w;

      memset (d, 0, w * sizeof (gfloat));

      for (i = 0; i <= steps; i++)
        {
          gint dx = RINT (job->a * i / steps);
          gint dy = RINT (job->b * i / steps);

          if (y - dy < 0 || y - dy >= job->height)
            continue;

          for (x = MAX (0, dx); x < MIN (w, w + dx); x++)
            d[x] = MAX (d[x], job->src[(gsize) (y - dy) * w + x - dx]);
        }
    }
}

/*  "a" is the radius  */
static void
blur_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  Job   *job = data;
  gint   w   = job->width;
  gint   r   = job->a;
  gfloat f   = 1.0f / (2 * r + 1);
  gsize  y;
  gint   x;

  for (y = offset; y < offset + size; y++)
    {
      const gfloat *s   = job->src  + y * w;
      gfloat       *d   = job->dest + y * w;
      gdouble       sum = 0.0;

      for (x = 0; x < r && x < w; x++)
        sum += s[x];

      for (x = 0; x < w; x++)
        {
          if (x + r < w)
            sum += s[x + r];
          if (x - r - 1 >= 0)
            sum -= s[x - r - 1];

          d[x] = sum * f;
        }
    }
}

static void
blur_columns (gsize    offset,
              gsize    size,
              gpointer data)
{
  Job     *job  = data;
  gint     w    = job->width;
  gint     h    = job->height;
  gint     r    = job->a;
  gfloat   f    = 1.0f / (2 * r + 1);
  gint     n    = size;
  gdouble *sums = g_new0 (gdouble, n);
  gint     x, y;

  for (y = 0; y < r && y < h; y++)
    for (x = 0; x < n; x++)
      sums[x] += job->src[(gsize) y * w + offset + x];

  for (y = 0; y < h; y++)
    {
      const gfloat *in  = (y + r < h ?
                           job->src + (gsize) (y + r) * w + offset : NULL);
      const gfloat *out = (y - r - 1 >= 0 ?
                           job->src + (gsize) (y - r - 1) * w + offset : NULL);
      gfloat       *d   = job->dest + (gsize) y * w + offset;

      if (in)
        for (x = 0; x < n; x++)
          sums[x] += in[x];
      if (out)
        for (x = 0; x < n; x++)
          sums[x] -= out[x];

      for (x = 0; x < n; x++)
        d[x] = sums[x] * f;
    }

  g_free (sums);
}

/*  Three times a mean is close to a real blur, it ends after @radius pixels  */
static void
blur (const gfloat *src,
      gfloat       *dest,
      gfloat       *tmp,
      gint          width,
      gint          height,
      gfloat        radius)
{
  Job  job = { src, tmp, width, height, 0.0f, 0.0f };
  gint i;

  job.a = MAX (1, (gint) (radius / 3.0f));

  for (i = 0; i < 3; i++)
    {
      job.src  = i == 0 ? src : dest;
      job.dest = tmp;
      run (height, blur_rows, &job);

      job.src  = tmp;
      job.dest = dest;
      gegl_parallel_distribute_range (width, THREAD_COST / MAX (1, height),
                                      blur_columns, &job);
    }
}

typedef struct
{
  gfloat       *pixels;
  const gfloat *mask;
  gint          width;
  gint          height;
  gint          shift_y;
  gfloat        strength;
  gfloat        color[3];
} Paint;

/*  Puts a color above what is there  */
static inline void
put (gfloat       *pixel,
     const gfloat *color,
     gfloat        alpha)
{
  gfloat rest = pixel[3] * (1.0f - alpha);
  gfloat sum  = alpha + rest;
  gint   c;

  if (alpha <= 0.0f)
    return;

  for (c = 0; c < 3; c++)
    pixel[c] = (color[c] * alpha + pixel[c] * rest) / sum;
  pixel[3] = sum;
}

static void
paint_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Paint *paint = data;
  gint   y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    {
      gfloat       *p = paint->pixels + (gsize) y * paint->width * 4;
      const gfloat *m;

      if (y - paint->shift_y < 0 || y - paint->shift_y >= paint->height)
        continue;

      m = paint->mask + (gsize) (y - paint->shift_y) * paint->width;

      for (x = 0; x < paint->width; x++, p += 4)
        put (p, paint->color, MIN (1.0f, m[x] * paint->strength));
    }
}

static void
paint_mask (gfloat       *pixels,
            const gfloat *mask,
            gint          width,
            gint          height,
            gint          shift_y,
            gfloat        strength,
            const gfloat *color)
{
  Paint paint = { pixels, mask, width, height, shift_y, strength,
                  { color[0], color[1], color[2] } };

  gegl_parallel_distribute_range (height, THREAD_COST / MAX (1, width),
                                  paint_rows, &paint);
}

/*  Always the same numbers, so that nothing changes while one types  */
static inline gfloat
get_random (gint x,
            gint y)
{
  guint32 h = (guint32) x * 374761393u + (guint32) y * 668265263u;

  h = (h ^ (h >> 13)) * 1274126177u;

  return ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}

/*  Soft spots, one for every whole number, from 0 to 1  */
static gfloat
get_noise (gfloat x,
           gfloat y)
{
  gint   ix = (gint) floorf (x);
  gint   iy = (gint) floorf (y);
  gfloat fx = x - ix;
  gfloat fy = y - iy;
  gfloat a, b;

  fx = fx * fx * (3.0f - 2.0f * fx);
  fy = fy * fy * (3.0f - 2.0f * fy);

  a = get_random (ix, iy);
  a += (get_random (ix + 1, iy) - a) * fx;
  b = get_random (ix, iy + 1);
  b += (get_random (ix + 1, iy + 1) - b) * fx;

  return a + (b - a) * fy;
}

/*  Chalk, or a stamp without enough ink  */
static void
make_holes (gfloat  *mask,
            gint     width,
            gint     height,
            gint     x0,
            gint     y0,
            gdouble  font_size,
            gfloat   strength)
{
  gint x, y;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gfloat *m = mask + (gsize) y * width + x;

        if (*m > 0.0f)
          {
            gfloat u = (x - x0) / font_size;
            gfloat v = (y - y0) / font_size;
            gfloat n = (0.55f * get_noise (u * 34.0f + v * 16.0f, v * 46.0f) +
                        0.45f * get_noise (u * 9.0f + 40.0f, v * 12.0f));

            n   = CLAMP ((n - 0.22f) * 6.0f, 0.0f, 1.0f);
            *m *= 1.0f - strength * (1.0f - n);
          }
      }
}

/*  Paper isn't the same everywhere  */
static void
add_fiber (gfloat       *pixels,
           const gfloat *mask,
           gint          width,
           gint          height,
           gint          x0,
           gint          y0,
           gdouble       font_size,
           gfloat        strength)
{
  gint x, y, c;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gsize i = (gsize) y * width + x;

        if (mask[i] > 0.0f)
          {
            gfloat u = (x - x0) / font_size;
            gfloat v = (y - y0) / font_size;
            gfloat n = (0.6f * get_noise (u * 50.0f, v * 24.0f) +
                        0.4f * get_noise (u * 7.0f, v * 7.0f) - 0.5f);

            n *= 2.0f * strength * mask[i];

            for (c = 0; c < 3; c++)
              pixels[4 * i + c] = CLAMP (pixels[4 * i + c] + n, 0.0f, 1.0f);
          }
      }
}

static inline gfloat
get_cover (gfloat distance)
{
  return CLAMP (0.5f - distance, 0.0f, 1.0f);
}

/*  How far outside of a rectangle  */
static inline gfloat
get_outside (gfloat x,
             gfloat y,
             gfloat x1,
             gfloat y1,
             gfloat x2,
             gfloat y2)
{
  return MAX (MAX (x1 - x, x - x2), MAX (y1 - y, y - y2));
}

/*  @inner is the front of the paper, without the edge where it was torn  */
static void
make_torn (gfloat              *mask,
           gfloat              *inner,
           gint                 width,
           gint                 height,
           const GeglRectangle *box,
           gdouble              font_size)
{
  gint x, y;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gsize  i = (gsize) y * width + x;
        gfloat d = get_outside (x + 0.5f, y + 0.5f, box->x, box->y,
                                box->x + box->width, box->y + box->height);
        gfloat u = (x - box->x) / font_size;
        gfloat v = (y - box->y) / font_size;
        gfloat a = (0.09f * get_noise (u * 3.0f, v * 3.0f) +
                    0.04f * get_noise (u * 14.0f, v * 14.0f));
        gfloat b = (0.02f + 0.06f * get_noise (u * 5.0f + 50.0f, v * 5.0f) +
                    0.03f * get_noise (u * 22.0f, v * 22.0f + 50.0f));

        mask[i]  = get_cover (d + a * font_size);
        inner[i] = get_cover (d + (a + b) * font_size);
      }
}

/*  A thick pen leaves streaks where it starts and ends  */
static void
make_marker (gfloat     *mask,
             gint        width,
             gint        height,
             const Line *line,
             gint        x1,
             gint        x2,
             gfloat      space,
             gdouble     font_size)
{
  gfloat top    = line->y1 - 0.6f * space;
  gfloat bottom = line->y2 + 1.2f * space;
  gint   x, y;

  for (y = MAX (0, top - space); y < MIN (height, bottom + space); y++)
    for (x = 0; x < width; x++)
      {
        gsize  i     = (gsize) y * width + x;
        gfloat u     = (x - x1) / font_size;
        gfloat v     = (y - line->y1) / font_size;
        gfloat slant = 0.10f * (0.4f - v) * font_size;
        gfloat left  = x1 - space * (1.7f - 1.4f * get_noise (3.0f, v * 16.0f));
        gfloat right = x2 + space * (1.7f - 1.4f * get_noise (9.0f, v * 13.0f));
        gfloat wave  = 0.05f * font_size * (get_noise (u * 0.9f, 5.0f) - 0.5f);
        gfloat d     = get_outside (x + 0.5f - slant, y + 0.5f + wave,
                                    left, top, right, bottom);

        mask[i] = MAX (mask[i], get_cover (d));
      }
}

/*  @mask is all of it, @front, @ends and @folds are the parts  */
static void
make_ribbon (gfloat              *mask,
             gfloat              *front,
             gfloat              *ends,
             gfloat              *folds,
             gint                 width,
             gint                 height,
             const GeglRectangle *box,
             gdouble              font_size)
{
  gfloat middle = box->x + 0.5f * box->width;
  gfloat half   = 0.5f * box->width;
  gfloat drop   = 0.16f * font_size;
  gfloat fold   = MIN (0.24f * font_size, 0.5f * half);
  gfloat length = 0.46f * font_size;
  gfloat top    = box->y;
  gfloat bottom = box->y + box->height;
  gint   x, y;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gsize  i  = (gsize) y * width + x;
        gfloat px = fabsf (x + 0.5f - middle);   /*  both sides are the same  */
        gfloat py = y + 0.5f;
        gfloat v  = (py - drop - 0.5f * (top + bottom)) / (0.5f * box->height);
        gfloat d;

        front[i] = get_cover (get_outside (px, py, -half, top, half, bottom));

        d = get_outside (px, py, half - fold, top + drop,
                         half + length, bottom + drop);
        d = MAX (d, (px - (half + length - 0.26f * font_size *
                           (1.0f - MIN (1.0f, fabsf (v))))) * 0.8f);
        ends[i] = get_cover (d);

        /*  below the line from the corner to the end of the fold  */
        d = get_outside (px, py, half - fold, bottom, half, bottom + drop);
        d = MAX (d, (py - bottom - drop * (half - px) / fold) * 0.8f);
        folds[i] = get_cover (d);

        mask[i] = MAX (front[i], MAX (ends[i], folds[i]));
      }
}

/*  A box with round corners  */
static void
make_box (gfloat              *mask,
          gint                 width,
          gint                 height,
          const GeglRectangle *box)
{
  gfloat radius = 0.28f * box->height;
  gint   x, y;

  radius = MIN (radius, 0.5f * box->width);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gfloat dx = fabsf (x + 0.5f - box->x - 0.5f * box->width)  -
                    0.5f * box->width  + radius;
        gfloat dy = fabsf (y + 0.5f - box->y - 0.5f * box->height) -
                    0.5f * box->height + radius;
        gfloat d  = (hypotf (MAX (dx, 0.0f), MAX (dy, 0.0f)) +
                     MIN (MAX (dx, dy), 0.0f) - radius);

        mask[(gsize) y * width + x] = CLAMP (0.5f - d, 0.0f, 1.0f);
      }
}


/*  A piece of paper with a slightly wrong shape for every letter. With @tiles
 *  it adds them to the mask, for the shadow, else it draws them.
 */
static void
draw_tiles (gfloat       *pixels,
            gfloat       *tiles,
            const gfloat *letters,
            gint          width,
            gint          height,
            const Line   *lines,
            gint          n_lines,
            gfloat        space,
            gdouble       font_size,
            const gfloat *color)
{
  static const Tint tints[] =
  {
    { 0.0f, 0.0f }, { 40.0f, 0.86f }, { 172.0f, -0.35f },
    { 46.0f, 0.18f }, { 0.0f, -0.82f }, { 150.0f, 0.62f }
  };
  gint index = 0;
  gint l, x, y;

  /*  all the letters after all the paper, lines can be close together  */
  for (l = 0; l < (tiles ? 1 : 2) * n_lines; l++)
    {
      const Line *line  = &lines[l % n_lines];
      gboolean    write = l >= n_lines;
      gint        start = -1;
      gint        end   = -1;

      for (x = 0; x <= width; x++)
        {
          gboolean ink = FALSE;

          for (y = line->y1; x < width && y <= line->y2 && ! ink; y++)
            ink = letters[(gsize) y * width + x] >= 0.5f;

          if (ink)
            {
              start = start < 0 ? x : start;
              end   = x;
            }
          else if (start >= 0 &&
                   (x == width || x - end > MAX (1.0, 0.05 * font_size)))
            {
              gfloat paper[3];
              gfloat ink_color[3];
              gfloat corners[4][2];
              gfloat wobble = 0.55f * space;
              gint   tile   = index;
              gint   i, row, column;

              index++;

              for (i = 0; i < 4; i++)
                {
                  gfloat dx = (get_random (tile, 2 * i)     - 0.5f) * wobble;
                  gfloat dy = (get_random (tile, 2 * i + 1) - 0.5f) * 2.0f * wobble;

                  corners[i][0] = ((i == 0 || i == 3) ?
                                   start - space : end + 1 + space) + dx;
                  corners[i][1] = (i < 2 ? line->y1 - 1.6f * space :
                                   line->y2 + 1 + 1.6f * space) + dy;
                }

              tint_color (color, &tints[tile % G_N_ELEMENTS (tints)], paper);
              ink_color[0] = ink_color[1] = ink_color[2] =
                get_brightness (paper) > 0.5f ? 0.10f : 0.98f;

              for (row = MAX (0, line->y1 - 3 * space);
                   row < MIN (height, line->y2 + 3 * space + 1);
                   row++)
                for (column = MAX (0, start - 2 * space);
                     column < MIN (width, end + 2 * space + 1);
                     column++)
                  {
                    gsize  p = (gsize) row * width + column;
                    gfloat d = -FAR_AWAY;

                    for (i = 0; i < 4; i++)
                      {
                        const gfloat *a  = corners[i];
                        const gfloat *b  = corners[(i + 1) % 4];
                        gfloat        ex = b[0] - a[0];
                        gfloat        ey = b[1] - a[1];

                        d = MAX (d, ((column + 0.5f - a[0]) * ey -
                                     (row + 0.5f - a[1]) * ex) /
                                    MAX (hypotf (ex, ey), 0.001f));
                      }

                    if (tiles)
                      {
                        tiles[p] = MAX (tiles[p], get_cover (d));
                      }
                    else
                      {
                        if (! write)
                          put (pixels + 4 * p, paper, get_cover (d));
                        else if (column >= start - 1 && column <= end + 1 &&
                                 row >= line->y1 - 1 && row <= line->y2 + 1)
                          put (pixels + 4 * p, ink_color, letters[p]);
                      }
                  }

              start = -1;
            }
        }

      if (l == n_lines - 1)
        index = 0;
    }
}


/*  The distance to the outside, for what is inside of @mask. The first pixel
 *  of the letters has 0.5
 */
static void
get_depth (const gfloat *mask,
           gfloat       *depth,
           gfloat       *tmp,
           gint          width,
           gint          height)
{
  gsize n   = (gsize) width * height;
  Job   job = { tmp, depth, width, height, 0.0f, 0.0f };
  gsize i;

  for (i = 0; i < n; i++)
    tmp[i] = 1.0f - mask[i];

  gegl_parallel_distribute_range (width, THREAD_COST / MAX (1, height),
                                  distance_columns, &job);
  run (height, distance_rows, &job);

  /*  the part of a pixel that is covered makes it smooth  */
  for (i = 0; i < n; i++)
    depth[i] = (depth[i] <= 0.0f || depth[i] >= FAR_AWAY ? 0.0f :
                MAX (0.0f, sqrtf (depth[i]) - 0.5f));
}

/*  Only the outline of the letters stays  */
static void
make_tube (gfloat *letters,
           gfloat *distance,
           gfloat *depth,
           gfloat *tmp,
           gint    width,
           gint    height,
           gfloat  thickness)
{
  gsize  n    = (gsize) width * height;
  gfloat half = MAX (0.6f, thickness);
  Job    job  = { letters, distance, width, height, 0.0f, 0.0f };
  gsize  i;

  gegl_parallel_distribute_range (width, THREAD_COST / MAX (1, height),
                                  distance_columns, &job);
  run (height, distance_rows, &job);
  get_depth (letters, depth, tmp, width, height);

  for (i = 0; i < n; i++)
    {
      gfloat outside = distance[i] > 0.0f ? sqrtf (distance[i]) - 0.5f : 0.0f;

      distance[i] = MIN (outside, 4.0f * half + 4.0f) -
                    MIN (depth[i], 4.0f * half + 4.0f);
    }

  if (half > 1.5f)
    {
      gfloat *smooth = g_new (gfloat, n);

      blur (distance, smooth, tmp, width, height, 3.0f);
      memcpy (distance, smooth, n * sizeof (gfloat));
      g_free (smooth);
    }

  for (i = 0; i < n; i++)
    letters[i] = CLAMP (half + 0.5f - fabsf (distance[i]), 0.0f, 1.0f);
}

/*  Clouds, from 0 to 1  */
static gfloat
get_clouds (gfloat x,
            gfloat y)
{
  return (0.50f * get_noise (x, y) +
          0.27f * get_noise (x * 2.1f + 7.0f, y * 2.1f) +
          0.15f * get_noise (x * 4.3f, y * 4.3f + 5.0f) +
          0.08f * get_noise (x * 8.7f + 3.0f, y * 8.7f));
}

/*  What can be seen in polished metal: the sky, the dark horizon and the
 *  ground, in one color
 */
static gfloat
get_reflection (gfloat p)
{
  static const gfloat stops[][2] =
  {
    { -9.0f,  0.70f }, { 0.00f,  0.80f }, { 0.20f,  0.30f }, { 0.36f, -0.05f },
    { 0.47f, -0.30f }, { 0.52f, -0.72f }, { 0.60f, -0.48f }, { 0.74f, -0.05f },
    { 0.86f,  0.55f }, { 0.93f,  0.85f }, { 1.05f,  0.10f }, { 1.25f, -0.45f },
    {  9.0f, -0.60f }
  };
  gint i = 1;

  while (i < G_N_ELEMENTS (stops) - 1 && p > stops[i][0])
    i++;

  p = (p - stops[i - 1][0]) / (stops[i][0] - stops[i - 1][0]);
  p = CLAMP (p, 0.0f, 1.0f);
  p = p * p * (3.0f - 2.0f * p);

  return stops[i - 1][1] + (stops[i][1] - stops[i - 1][1]) * p;
}

typedef struct
{
  gfloat       *pixels;
  const gfloat *mask;
  const gfloat *surface;      /*  how high it is  */
  const gfloat *position;
  gint          width;
  gint          height;
  gint          x0;
  gint          y0;
  gfloat        font_size;
  gfloat        edge;
  Material      material;
  gfloat        color[3];
} Surface;

static void
material_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  const Surface *s = data;
  const gint     w = s->width;
  gint           x, y, c;

  for (y = MAX (1, (gint) offset);
       y < MIN (s->height - 1, (gint) (offset + size));
       y++)
    for (x = 1; x < w - 1; x++)
      {
        gsize         i     = (gsize) y * w + x;
        const gfloat *h     = s->surface + i;
        gfloat        alpha = s->mask[i];
        gfloat        u     = (x - s->x0) / s->font_size;
        gfloat        v     = (y - s->y0) / s->font_size;
        gfloat        p     = s->position[y];
        gfloat        shine = 0.0f;
        gfloat        white;
        gfloat        nx, ny, nz;
        gfloat        result[3];
        Tint          tint  = { 0.0f, 0.0f };

        if (alpha <= 0.0f)
          continue;

        /*  where the surface looks to  */
        nx = -0.5f * (h[1] - h[-1]);
        ny = -0.5f * (h[w] - h[-w]);

        if (s->material == MATERIAL_FOIL)
          {
            nx += 1.1f * (get_clouds (u * 3.1f, v * 3.1f) - 0.5f);
            ny += 1.1f * (get_clouds (u * 3.1f + 30.0f, v * 3.1f) - 0.5f);
          }
        else if (s->material == MATERIAL_CRYSTAL)
          {
            /*  the cut faces, every one looks somewhere else  */
            gfloat best = FAR_AWAY;
            gfloat fx   = u * 4.2f;
            gfloat fy   = v * 4.2f;
            gint   cx   = 0;
            gint   cy   = 0;
            gint   a, b;

            for (b = -1; b <= 1; b++)
              for (a = -1; a <= 1; a++)
                {
                  gint   gx = (gint) floorf (fx) + a;
                  gint   gy = (gint) floorf (fy) + b;
                  gfloat d  = (SQR (gx + get_random (gx, gy) - fx) +
                               SQR (gy + get_random (gx + 91, gy) - fy));

                  if (d < best)
                    {
                      best = d;
                      cx   = gx;
                      cy   = gy;
                    }
                }

            nx += 0.9f * (get_random (cx, cy + 57) - 0.5f);
            ny += 0.9f * (get_random (cx + 23, cy) - 0.5f);
          }

        nz  = 1.0f / sqrtf (1.0f + nx * nx + ny * ny);
        nx *= nz;
        ny *= nz;

        /*  the lamp is at the top left  */
        shine = -0.42f * nx - 0.60f * ny + 0.68f * nz;
        shine = MAX (0.0f, shine);
        white = powf (shine, 28.0f);

        switch (s->material)
          {
          case MATERIAL_METAL:
          case MATERIAL_FOIL:
            {
              gfloat soft = 0.16f * (get_clouds (u * 0.9f, v * 0.9f) - 0.5f);
              gfloat e    = 0.10f + 0.80f * p + 0.62f * ny + 0.24f * nx + soft;

              if (s->material == MATERIAL_FOIL)
                e = 0.24f + 1.0f * ny + 0.5f * nx + 0.2f * (p - 0.5f);

              tint.light = get_reflection (e);
              if (s->material == MATERIAL_FOIL)
                tint.light = MAX (0.55f * tint.light, tint.light);
              tint.hue   = tint.light > 0.0f ? 9.0f * tint.light :
                                               12.0f * tint.light;
              tint_color (s->color, &tint, result);
              white *= 0.75f;
            }
            break;

          case MATERIAL_CRYSTAL:
            tint.light = 1.25f * (shine - 0.62f) + 0.25f * (0.5f - p);
            tint.light = CLAMP (tint.light, -0.75f, 0.85f);
            tint.hue   = 26.0f * nx;
            tint_color (s->color, &tint, result);
            white = powf (shine, 40.0f);
            break;

          case MATERIAL_GLASS:
            {
              gfloat edge  = 1.0f - nz;
              gfloat light = -0.55f * nx - 0.80f * ny;

              tint.light = CLAMP (0.35f + 0.9f * light, -0.55f, 1.0f);
              tint_color (s->color, &tint, result);

              /*  light gathers at the edges, also at the far one  */
              alpha *= CLAMP (0.10f + 0.20f * (1.0f - p) + 1.1f * edge +
                              0.55f * MAX (0.0f, light), 0.0f, 0.95f);
              white  = powf (shine, 22.0f) + 0.55f * powf (MAX (0.0f, 0.42f * nx + 0.6f * ny + 0.68f * nz), 30.0f) * MIN (1.0f, 4.0f * edge);
              white  = MIN (1.0f, white) * MIN (1.0f, 5.0f * edge);

              /*  a thin line of light where it was polished  */
              edge   = CLAMP (1.15f - h[0] / (0.42f * s->edge), 0.0f, 1.0f);
              white  = MAX (white, 0.75f * edge);
              alpha  = MAX (alpha, 0.7f * edge * s->mask[i]);
            }
            break;

          case MATERIAL_HOLOGRAM:
            {
              gfloat wave = (get_clouds (u * 0.8f, v * 1.1f) - 0.5f);

              tint.hue   = 360.0f * (0.34f * u + 0.55f * v + 1.1f * wave +
                                     0.4f * nx + 0.4f * ny);
              tint.light = 0.42f + 0.33f * sinf (9.0f * (0.6f * u - v) + 11.0f * wave);
              tint_color (s->color, &tint, result);
              white *= 0.8f;
            }
            break;

          case MATERIAL_MARBLE:
            {
              gfloat a    = get_clouds (u * 1.3f, v * 1.3f);
              gfloat b    = get_clouds (u * 1.5f + 2.2f * a + 4.0f, v * 1.9f + 1.6f * a);
              gfloat d    = get_clouds (u * 2.6f + 2.0f * a + 60.0f, v * 2.2f - 1.5f * a);
              gfloat vein = powf (1.0f - MIN (1.0f, fabsf (b - 0.5f) * 5.0f), 5.0f);
              gfloat gold = powf (1.0f - MIN (1.0f, fabsf (d - 0.56f) * 9.0f), 6.0f);
              gfloat gray = 0.97f - 0.14f * a - 0.42f * vein + 0.25f * (shine - 0.68f);

              for (c = 0; c < 3; c++)
                {
                  result[c]  = gray + (c == 2 ? 0.015f : 0.0f);
                  result[c] += (s->color[c] - result[c]) * 0.85f * gold;
                }
              white *= 0.4f;
            }
            break;

          case MATERIAL_GLITTER:
            {
              gfloat light = 0.0f;
              gint   k, a, b;

              /*  two layers of small flakes, some of them face the light  */
              for (k = 0; k < 2; k++)
                {
                  gfloat gx   = u * (k ? 21.0f : 36.0f) + 0.45f * k;
                  gfloat gy   = v * (k ? 21.0f : 36.0f);
                  gfloat best = FAR_AWAY;
                  gfloat r    = 0.0f;

                  for (b = -1; b <= 1; b++)
                    for (a = -1; a <= 1; a++)
                      {
                        gint   ix = (gint) floorf (gx) + a;
                        gint   iy = (gint) floorf (gy) + b;
                        gfloat d  = (SQR (ix + get_random (ix, iy + 31 * k) - gx) +
                                     SQR (iy + get_random (ix + 57, iy) - gy));

                        if (d < best)
                          {
                            best = d;
                            r    = get_random (ix + 131 * k, iy + 17);
                          }
                      }

                  if (k == 0)
                    light = 0.75f * r * r * r;
                  else if (r > 0.86f)
                    light = MAX (light, CLAMP (1.5f - 3.0f * sqrtf (best), 0.0f, 1.0f));
                }

              tint.light = -0.55f + 1.55f * light + 0.35f * (shine - 0.68f);
              tint.light = CLAMP (tint.light, -0.7f, 1.0f);
              tint.hue   = 14.0f * light - 8.0f;
              tint_color (s->color, &tint, result);
              white *= 0.35f;
            }
            break;

          case MATERIAL_GALAXY:
            {
              static const Tint dark  = {  18.0f, -0.80f };
              static const Tint pink  = {  62.0f,  0.25f };
              static const Tint blue  = { -48.0f,  0.20f };
              gfloat a = get_clouds (u * 1.1f + 3.0f, v * 1.4f);
              gfloat b = get_clouds (u * 1.7f + 1.5f * a, v * 2.0f + 20.0f);
              gfloat gx = u * 15.0f;
              gfloat gy = v * 15.0f;
              gint   ix = (gint) floorf (gx);
              gint   iy = (gint) floorf (gy);
              gfloat r  = get_random (ix, iy);
              gfloat dx = gx - ix - 0.25f - 0.5f * get_random (ix + 7, iy);
              gfloat dy = gy - iy - 0.25f - 0.5f * get_random (ix, iy + 7);
              gfloat star;
              gfloat one[3], two[3], three[3];

              tint_color (s->color, &dark, one);
              tint_color (s->color, &pink, two);
              tint_color (s->color, &blue, three);

              a = CLAMP ((a - 0.36f) * 3.2f, 0.0f, 1.0f);
              b = CLAMP ((b - 0.42f) * 4.0f, 0.0f, 1.0f);

              for (c = 0; c < 3; c++)
                {
                  result[c]  = one[c] + (s->color[c] - one[c]) * a;
                  result[c] += (two[c]   - result[c]) * 0.8f * a * b;
                  result[c] += (three[c] - result[c]) * 0.55f * a * (1.0f - b);
                }

              star  = r > 0.72f ? (r - 0.72f) / 0.28f : 0.0f;
              star *= CLAMP (1.15f - hypotf (dx, dy) * (11.0f - 6.0f * star), 0.0f, 1.0f);
              white = MAX (star, 0.5f * white);
            }
            break;

          case MATERIAL_MOLTEN:
            {
              gfloat a     = get_clouds (u * 2.2f, v * 2.2f);
              gfloat b     = get_clouds (u * 3.4f + 1.4f * a, v * 3.4f + 1.4f * a + 9.0f);
              gfloat crack = powf (1.0f - MIN (1.0f, fabsf (b - 0.5f) * 6.5f), 1.8f);
              gfloat heat  = CLAMP (1.15f * crack + 0.75f * (p - 0.55f) +
                                    0.5f * (a - 0.5f), 0.0f, 1.0f);
              gfloat rock  = 0.10f + 0.14f * a + 0.35f * (shine - 0.68f);
              gfloat hot[3];

              tint.light = -0.35f + 1.15f * heat;
              tint.hue   = 34.0f * heat - 8.0f;
              tint_color (s->color, &tint, hot);
              heat = CLAMP (heat * 3.0f - 0.25f, 0.0f, 1.0f);

              for (c = 0; c < 3; c++)
                result[c] = rock * (1.0f - 0.12f * c) * (1.0f - heat) + hot[c] * heat;
              white *= 0.25f * (1.0f - heat);
            }
            break;

          default:
            continue;
          }

        for (c = 0; c < 3; c++)
          {
            result[c] += (1.0f - result[c]) * MIN (1.0f, white);
            result[c]  = CLAMP (result[c], 0.0f, 1.0f);
          }

        put (s->pixels + 4 * i, result, alpha);
      }
}

/*  @edge is the width of the round or cut edges, in pixels  */
static void
draw_material (gfloat       *pixels,
               const gfloat *mask,
               gint          width,
               gint          height,
               Material      material,
               gfloat        edge,
               gboolean      chisel,
               const gfloat *position,
               gint          x0,
               gint          y0,
               gdouble       font_size,
               const gfloat *color)
{
  gsize    n       = (gsize) width * height;
  gfloat  *depth   = g_new (gfloat, n);
  gfloat  *surface = g_new (gfloat, n);
  gfloat  *tmp     = g_new (gfloat, n);
  Surface  s       = { pixels, mask, surface, position, width, height, x0, y0,
                       font_size, MAX (edge, 1.0f), material,
                       { color[0], color[1], color[2] } };
  gsize    i;

  edge = MAX (edge, 1.0f);
  get_depth (mask, depth, tmp, width, height);

  for (i = 0; i < n; i++)
    {
      gfloat d = MIN (depth[i] / edge, 1.0f);

      depth[i] = edge * (chisel ? 0.95f * d : sqrtf (d * (2.0f - d)));
    }

  /*  the steps of the pixels must not be seen  */
  blur (depth, surface, tmp, width, height,
        MAX (3.0f, (chisel ? 0.34f : 0.45f) * edge));

  gegl_parallel_distribute_range (height, THREAD_COST / MAX (1, width),
                                  material_rows, &s);

  g_free (tmp);
  g_free (surface);
  g_free (depth);
}


#include "gimptitlemotion.h"
#include "gimptitlecraft.h"


/*  public functions  */

const GimpTitleStyleInfo *
gimp_title_style_get_info (gint style)
{
  return &get_style (style)->info;
}

gint
gimp_title_style_get_margin (gint    style,
                             gdouble font_size)
{
  const Style *s      = get_style (style);
  gfloat       shape  = s->line + s->line2 + s->box +
                        MAX (fabsf (s->deep_x), fabsf (s->deep_y));
  gfloat       around = s->tube + MAX (s->glow, s->shadow_blur + s->shadow_y);

  shape += MAX (fabsf (s->echo_x), fabsf (s->echo_y));
  shape += s->reach;

  if (s->box_kind == BOX_RIBBON)
    shape += 0.56f;
  else if (s->box > 0.0f)
    shape += s->box;

  return (gint) ceil ((shape + around) * font_size) + 4;
}

void
gimp_title_style_render (gint     style,
                         gdouble  font_size,
                         gdouble  moment,
                         gfloat  *pixels,
                         gint     width,
                         gint     height)
{
  const Style   *s    = get_style (style);
  gsize          n    = (gsize) width * height;
  gfloat        *text = g_new (gfloat, n * 4);
  gfloat        *letters;
  gfloat        *distance;
  gfloat        *shape;       /*  everything but the shadow and the light  */
  gfloat        *mask;
  gfloat        *tmp;
  gfloat        *position;    /*  in the line, for the colors  */
  gfloat         color[3]     = { 0.0f, 0.0f, 0.0f };
  gfloat         tinted[3][3];
  gfloat         other[3];
  gfloat         split[3]     = { 0.0f, 0.0f, 0.0f };
  gdouble        sums[4]      = { 0.0, };
  GeglRectangle  box      = { 0, 0, 1, 1 };
  GArray        *lines    = g_array_new (FALSE, FALSE, sizeof (Line));
  gfloat        *extra    = NULL;
  gint           x1 = width, y1 = height, x2 = -1, y2 = -1;
  gint           start;
  gint           gap;
  gint           x, y, c;
  gsize          i;
  Job            job;
  gboolean       plain;

  memcpy (text, pixels, n * 4 * sizeof (gfloat));
  memset (pixels, 0, n * 4 * sizeof (gfloat));

  letters  = g_new (gfloat, n);
  distance = g_new (gfloat, n);
  shape    = g_new (gfloat, n);
  mask     = g_new (gfloat, n);
  tmp      = g_new (gfloat, MAX (n, (gsize) height));
  position = g_new0 (gfloat, height);

  for (y = 0, i = 0; y < height; y++)
    for (x = 0; x < width; x++, i++)
      {
        gfloat alpha = CLAMP (text[4 * i + 3], 0.0f, 1.0f);

        letters[i] = alpha;

        if (alpha > 0.0f)
          {
            for (c = 0; c < 3; c++)
              sums[c] += text[4 * i + c] * alpha;
            sums[3] += alpha;

            if (alpha >= 0.5f)
              {
                x1 = MIN (x1, x);
                x2 = MAX (x2, x);
                y1 = MIN (y1, y);
                y2 = MAX (y2, y);
                position[y] = 1.0f;
              }
          }
      }

  if (x2 < 0)
    goto out;

  for (c = 0; c < 3; c++)
    color[c] = CLAMP (sums[c] / sums[3], 0.0, 1.0);

  /*  every line of the text gets all the colors. Accents and the dot of the
   *  letter i belong to the line below them.
   */
  gap = MAX (1, (gint) (0.12 * font_size));

  for (y = y1, start = y1; y <= y2; y++)
    {
      gint next = y + 1;

      while (next <= y2 && position[next] == 0.0f)
        next++;

      if (next > y2 || (next - y > gap && y - start > 0.4 * font_size))
        {
          gint row;

          Line line = { start, y };

          for (row = start; row < next && row < height; row++)
            tmp[row] = CLAMP ((row - start) / (gfloat) MAX (1, y - start),
                              0.0f, 1.0f);
          g_array_append_val (lines, line);
          start = next;
        }

      y = next - 1;
    }

  for (y = 0; y < height; y++)
    position[y] = (y < y1 ? 0.0f : (y > y2 ? 1.0f : tmp[y]));

  job.width  = width;
  job.height = height;

  if (s->look != LOOK_NONE)
    {
      Stage stage = { s->look, CLAMP (moment, 0.0, 1.0),
                      pixels, letters, distance, shape, mask, tmp, NULL,
                      width, height, x1, y1, x2, y2,
                      (const Line *) lines->data, lines->len, position,
                      font_size, { color[0], color[1], color[2] } };

      extra   = g_new (gfloat, n);
      stage.c = extra;
      if (s->look < LOOK_SPLICE)
        draw_look (&stage);
      else
        draw_craft (&stage);
      goto out;
    }

  if (s->tube > 0.0f)
    make_tube (letters, distance, mask, tmp, width, height, s->tube * font_size);

  if (s->grain > 0.0f)
    make_holes (letters, width, height, x1, y1, font_size, s->grain);

  if (s->tube > 0.0f)
    {
      /*  it is a little larger than the letters were  */
      gint more = ceil (s->tube * font_size);

      x1 = MAX (0, x1 - more);
      y1 = MAX (0, y1 - more);
      x2 = MIN (width  - 1, x2 + more);
      y2 = MIN (height - 1, y2 + more);
    }

  if (s->box_kind != BOX_ROUND || s->bevel > 0.0f)
    extra = g_new (gfloat, n * 3);

  if (s->line > 0.0f)
    {
      job.src  = letters;
      job.dest = distance;
      gegl_parallel_distribute_range (width, THREAD_COST / height,
                                      distance_columns, &job);
      run (height, distance_rows, &job);
    }

  /*  the outside, for what is behind it  */
  if (s->box > 0.0f)
    {
      gint space = RINT (s->box * font_size);

      box.x      = x1 - space * 5 / 4;
      box.y      = y1 - space;
      box.width  = x2 + 1 - x1 + space * 5 / 2;
      box.height = y2 + 1 - y1 + space * 2;

      switch (s->box_kind)
        {
        case BOX_ROUND:
          make_box (shape, width, height, &box);
          break;

        case BOX_TORN:
          make_torn (shape, extra, width, height, &box, font_size);
          break;

        case BOX_MARKER:
          memset (shape, 0, n * sizeof (gfloat));
          for (i = 0; i < lines->len; i++)
            {
              const Line *line = &g_array_index (lines, Line, i);
              gint        a    = width;
              gint        b    = 0;

              for (y = line->y1; y <= line->y2; y++)
                for (x = x1; x <= x2; x++)
                  if (letters[(gsize) y * width + x] >= 0.5f)
                    {
                      a = MIN (a, x);
                      b = MAX (b, x);
                    }

              make_marker (shape, width, height, line, a, b, space, font_size);
            }
          break;

        case BOX_RIBBON:
          make_ribbon (shape, extra, extra + n, extra + 2 * n,
                       width, height, &box, font_size);
          break;

        case BOX_FRAME:
          {
            GeglRectangle inside = box;
            gint          line   = MAX (1, RINT (0.07 * font_size));

            inside.x      += line;
            inside.y      += line;
            inside.width   = MAX (1, inside.width  - 2 * line);
            inside.height  = MAX (1, inside.height - 2 * line);

            make_box (shape, width, height, &box);
            make_box (extra, width, height, &inside);
            for (i = 0; i < n; i++)
              shape[i] = MAX (0.0f, shape[i] - extra[i]);
            make_holes (shape, width, height, x1, y1, font_size, s->grain);
          }
          break;

        case BOX_TILES:
          memset (shape, 0, n * sizeof (gfloat));
          draw_tiles (NULL, shape, letters, width, height,
                      (const Line *) lines->data, lines->len,
                      space, font_size, color);
          break;
        }
    }
  else if (s->line > 0.0f)
    {
      job.src  = distance;
      job.dest = shape;
      job.a    = (s->line + s->line2) * font_size;
      run (height, grow_rows, &job);
    }
  else
    {
      memcpy (shape, letters, n * sizeof (gfloat));
    }

  if (s->deep_x != 0.0f || s->deep_y != 0.0f)
    {
      memcpy (tmp, shape, n * sizeof (gfloat));
      job.src  = tmp;
      job.dest = shape;
      job.a    = s->deep_x * font_size;
      job.b    = s->deep_y * font_size;
      run (height, pull_rows, &job);
    }

  if (s->shadow_strength > 0.0f)
    {
      static const gfloat black[3] = { 0.0f, 0.0f, 0.0f };

      blur (shape, mask, tmp, width, height, s->shadow_blur * font_size);
      paint_mask (pixels, mask, width, height,
                  RINT (s->shadow_y * font_size), s->shadow_strength, black);
    }

  if (s->glow > 0.0f)
    {
      tint_color (color, &s->glow_tint, other);
      blur (shape, mask, tmp, width, height, s->glow * font_size);
      paint_mask (pixels, mask, width, height, 0, s->glow_strength, other);

      blur (shape, mask, tmp, width, height, 0.4f * s->glow * font_size);
      paint_mask (pixels, mask, width, height, 0, 0.8f * s->glow_strength, color);
    }

  if (s->box > 0.0f)
    {
      static const Tint back  = { 0.0f, -0.28f };
      static const Tint fold  = { 0.0f, -0.6f };
      static const Tint edge  = { 0.0f,  0.65f };

      switch (s->box_kind)
        {
        case BOX_RIBBON:
          tint_color (color, &back, other);
          paint_mask (pixels, extra + n, width, height, 0, 1.0f, other);
          tint_color (color, &fold, other);
          paint_mask (pixels, extra + 2 * n, width, height, 0, 1.0f, other);
          paint_mask (pixels, extra, width, height, 0, 1.0f, color);
          break;

        case BOX_TORN:
          tint_color (color, &edge, other);
          paint_mask (pixels, shape, width, height, 0, 1.0f, other);
          paint_mask (pixels, extra, width, height, 0, 1.0f, color);
          break;

        case BOX_TILES:
          draw_tiles (pixels, NULL, letters, width, height,
                      (const Line *) lines->data, lines->len,
                      RINT (s->box * font_size), font_size, color);
          break;

        default:
          paint_mask (pixels, shape, width, height, 0, 1.0f, color);
          break;
        }

      if (s->fiber > 0.0f)
        add_fiber (pixels, shape, width, height, x1, y1, font_size, s->fiber);

      if (s->box_kind == BOX_TILES)
        goto out;

      /*  dark on light, light on dark  */
      if (s->box_kind != BOX_FRAME)
        color[0] = color[1] = color[2] =
          get_brightness (color) > 0.5f ? 0.07f : 1.0f;
    }

  if (s->deep_x != 0.0f || s->deep_y != 0.0f)
    {
      gint n_stripes = MAX (1, s->stripes);
      gint stripe;

      /*  the farthest one first, it is the whole shape  */
      for (stripe = n_stripes; stripe > 0; stripe--)
        {
          Tint   tint = s->deep_tint;
          gfloat part = n_stripes > 1 ? (stripe - 1.0f) / (n_stripes - 1) : 0.0f;

          if (n_stripes > 1)
            {
              tint.hue   += (s->stripes_tint.hue   - tint.hue)   * part;
              tint.light += (s->stripes_tint.light - tint.light) * part;
            }

          get_line_color (color, &tint, other);

          if (stripe < n_stripes)
            {
              job.src  = distance;
              job.dest = tmp;
              job.a    = (s->line + s->line2) * font_size;
              run (height, grow_rows, &job);

              job.src  = tmp;
              job.dest = mask;
              job.a    = s->deep_x * font_size * stripe / n_stripes;
              job.b    = s->deep_y * font_size * stripe / n_stripes;
              run (height, pull_rows, &job);
            }

          paint_mask (pixels, stripe == n_stripes ? shape : mask,
                      width, height, 0, 1.0f, other);
        }
    }

  if (s->echo_x != 0.0f || s->echo_y != 0.0f)
    {
      gint dx = RINT (s->echo_x * font_size);
      gint dy = RINT (s->echo_y * font_size);
      gint side;

      if (dx == 0)
        dx = 1;

      for (side = -1; side <= 1; side += 2)
        {
          tint_color (color, side < 0 ? &s->echo_tint : &s->echo2_tint, other);

          for (y = 0; y < height; y++)
            for (x = 0; x < width; x++)
              {
                gint sx = x - side * dx;
                gint sy = y - side * dy;

                if (sx >= 0 && sx < width && sy >= 0 && sy < height)
                  put (pixels + 4 * ((gsize) y * width + x), other,
                       letters[(gsize) sy * width + sx]);
              }
        }
    }

  if (s->line2 > 0.0f)
    {
      tint_color (color, &s->line2_tint, other);
      job.src  = distance;
      job.dest = mask;
      job.a    = (s->line + s->line2) * font_size;
      run (height, grow_rows, &job);
      paint_mask (pixels, mask, width, height, 0, 1.0f, other);
    }

  if (s->line > 0.0f)
    {
      get_line_color (color, &s->line_tint, other);
      job.src  = distance;
      job.dest = mask;
      job.a    = s->line * font_size;
      run (height, grow_rows, &job);
      paint_mask (pixels, mask, width, height, 0, 1.0f, other);
    }

  if (s->metal_line)
    {
      job.src  = distance;
      job.dest = mask;
      job.a    = s->line * font_size;
      run (height, grow_rows, &job);
      draw_material (pixels, mask, width, height, MATERIAL_METAL,
                     s->line * font_size, FALSE, position,
                     x1, y1, font_size, color);
    }

  /*  only on the lines, not on the photo  */
  if (s->lift > 0.0f)
    {
      gint shift = RINT (0.025 * font_size);

      blur (letters, mask, tmp, width, height, 0.07f * font_size);

      for (y = shift; y < height; y++)
        for (x = 0; x < width; x++)
          {
            gsize  p     = (gsize) y * width + x;
            gfloat shade = 1.0f - s->lift * mask[p - (gsize) shift * width];

            if (shape[p] > 0.0f)
              for (c = 0; c < 3; c++)
                pixels[4 * p + c] *= shade;
          }
    }

  tint_color (color, &s->top,    tinted[0]);
  tint_color (color, &s->middle, tinted[1]);
  tint_color (color, &s->bottom, tinted[2]);

  /*  letters with different colors keep them  */
  plain = (s->box == 0.0f &&
           s->top.hue    == 0.0f && s->top.light    == 0.0f &&
           s->middle.hue == 0.0f && s->middle.light == 0.0f &&
           s->bottom.hue == 0.0f && s->bottom.light == 0.0f &&
           s->turn == 0.0f);

  if (s->split)
    tint_color (color, &s->split_tint, split);

  if (s->material == MATERIAL_GLASS)
    {
      /*  no shadow below the glass  */
      for (i = 0; i < n; i++)
        pixels[4 * i + 3] *= 1.0f - 0.85f * letters[i];
    }

  if (s->material != MATERIAL_NONE)
    {
      draw_material (pixels, letters, width, height, s->material,
                     s->edge * font_size, s->chisel, position,
                     x1, y1, font_size, color);
      goto out;
    }

  for (y = y1 > 0 ? y1 - 1 : 0; y <= MIN (y2 + 1, height - 1); y++)
    {
      gfloat        p    = 2.0f * position[y];
      const gfloat *from = tinted[p < 1.0f ? 0 : 1];
      const gfloat *to   = tinted[p < 1.0f ? 1 : 2];

      if (s->split && p >= 1.0f)
        from = split;

      p = p < 1.0f ? p : p - 1.0f;

      for (c = 0; c < 3; c++)
        other[c] = from[c] + (to[c] - from[c]) * p;

      for (x = 0, i = (gsize) y * width; x < width; x++, i++)
        {
          if (s->turn != 0.0f && letters[i] > 0.0f)
            {
              Tint   tint = { s->turn * (x - x1) / MAX (1, x2 - x1), 0.0f };
              gfloat turned[3];

              tint_color (other, &tint, turned);
              put (pixels + 4 * i, turned, letters[i]);
            }
          else
            {
              put (pixels + 4 * i, plain ? text + 4 * i : other, letters[i]);
            }
        }
    }

  if (s->bevel > 0.0f)
    {
      gint d = MAX (1, RINT (0.5 * s->bevel * font_size));

      blur (letters, extra, tmp, width, height, 1.5f * s->bevel * font_size);

      for (y = MAX (d, y1 - 1); y <= MIN (y2 + 1, height - 1 - d); y++)
        for (x = MAX (d, x1 - 1); x <= MIN (x2 + 1, width - 1 - d); x++)
          {
            gsize  p     = (gsize) y * width + x;
            gfloat light = (extra[p + (gsize) d * width + d] -
                            extra[p - (gsize) d * width - d]);

            light = CLAMP (light * s->bevel_strength * 1.4f, -0.45f, 0.9f) *
                    letters[p];

            for (c = 0; c < 3; c++)
              {
                gfloat *v = pixels + 4 * p + c;

                *v = light > 0.0f ? *v + (1.0f - *v) * light : *v * (1.0f + light);
              }
          }
    }

  if (s->fiber > 0.0f && s->box == 0.0f)
    add_fiber (pixels, shape, width, height, x1, y1, font_size, s->fiber);

 out:
  g_array_free (lines, TRUE);
  g_free (extra);
  g_free (position);
  g_free (tmp);
  g_free (mask);
  g_free (shape);
  g_free (distance);
  g_free (letters);
  g_free (text);
}
