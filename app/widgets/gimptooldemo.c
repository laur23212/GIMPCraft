/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimptooldemo.c
 *
 * exports: gimp_tool_demo_new(), gimp_tool_demo_exists(), gimp_tool_demo_draw()
 * used_by: gimptoolbutton.c, app/tests/test-tool-demo.c
 * rules:   every tool needs a row in demos[], the test checks that
 *          everything is drawn here, there are no files and no text to translate
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | tool-demos | created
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

/*  Small animations in the tooltips of the toolbox, which show what a tool does.
 *  They only appear when the pointer stays on a tool, see HOLD_TIME.
 *
 *  Each is a function which draws the picture at a time from 0.0 to 1.0. Most of
 *  them use the same small photo of a balloon.
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpmath/gimpmath.h"

#include "widgets-types.h"

#include "gimptooldemo.h"


#define W         GIMP_TOOL_DEMO_WIDTH
#define H         GIMP_TOOL_DEMO_HEIGHT
#define SCALE     2      /* pixels of the pictures, for screens with small ones */

#define HOLD_TIME 700    /* ms after the tooltip appeared                       */
#define DURATION  4.2    /* seconds                                             */

/*  the balloon  */
#define BX        152.0
#define BY        50.0
#define BR        27.0


typedef enum
{
  PHOTO_PLAIN  = 0,
  PHOTO_EMPTY  = 1 << 0,  /* no balloon                   */
  PHOTO_BLUE   = 1 << 1,  /* the balloon is blue          */
  PHOTO_MORE   = 1 << 2,  /* two more, small balloons     */
  PHOTO_CUT    = 1 << 3,  /* only the balloon             */
  PHOTO_SPOT   = 1 << 4,  /* a flaw in the sky            */
  PHOTO_NO_SKY = 1 << 5
} Photo;

typedef enum
{
  FILTER_GRAY,
  FILTER_LIGHT,
  FILTER_DARK,
  FILTER_VIVID,
  FILTER_WARM,
  FILTER_CONTRAST,
  FILTER_THRESHOLD,
  FILTER_FLAT
} Filter;

typedef enum
{
  WARP_PUSH,
  WARP_PERSPECTIVE,
  WARP_TURN,
  WARP_CAGE,
  WARP_BEND,
  WARP_STRAIGHTEN,
  WARP_OFFSET
} Warp;

typedef void (* DemoFunc) (cairo_t *cr,
                           gdouble  t,
                           gint     kind);

typedef struct
{
  const gchar *tool_name;
  DemoFunc     draw;
  gint         kind;
} Demo;


/*  helpers  */

/*  from 0.0 at @start to 1.0 at @end, softly  */
static gdouble
part (gdouble t,
      gdouble start,
      gdouble end)
{
  t = CLAMP ((t - start) / (end - start), 0.0, 1.0);

  return t * t * (3.0 - 2.0 * t);
}

static gdouble
mix (gdouble a,
     gdouble b,
     gdouble amount)
{
  return a + (b - a) * amount;
}

static void
balloon_path (cairo_t *cr,
              gdouble  x,
              gdouble  y,
              gdouble  r)
{
  cairo_new_path (cr);
  cairo_arc (cr, x, y, r, G_PI * 0.80, G_PI * 2.20);
  cairo_curve_to (cr,
                  x + r * 0.62, y + r * 0.95,
                  x + r * 0.30, y + r * 1.15,
                  x + r * 0.22, y + r * 1.45);
  cairo_line_to (cr, x + r * 0.22, y + r * 1.85);
  cairo_line_to (cr, x - r * 0.22, y + r * 1.85);
  cairo_line_to (cr, x - r * 0.22, y + r * 1.45);
  cairo_curve_to (cr,
                  x - r * 0.30, y + r * 1.15,
                  x - r * 0.62, y + r * 0.95,
                  x + r * cos (G_PI * 0.80), y + r * sin (G_PI * 0.80));
  cairo_close_path (cr);
}

static void
draw_balloon (cairo_t  *cr,
              gdouble   x,
              gdouble   y,
              gdouble   r,
              gboolean  blue)
{
  cairo_pattern_t *shade;

  cairo_save (cr);

  balloon_path (cr, x, y, r);
  cairo_clip (cr);

  if (blue)
    cairo_set_source_rgb (cr, 0.16, 0.45, 0.86);
  else
    cairo_set_source_rgb (cr, 0.90, 0.27, 0.20);
  cairo_paint (cr);

  cairo_set_source_rgb (cr, 0.99, 0.80, 0.33);
  cairo_save (cr);
  cairo_translate (cr, x, y);
  cairo_scale (cr, 0.36, 1.25);
  cairo_arc (cr, 0, 0, r, 0, 2 * G_PI);
  cairo_restore (cr);
  cairo_fill (cr);

  shade = cairo_pattern_create_linear (x - r, 0, x + r, 0);
  cairo_pattern_add_color_stop_rgba (shade, 0.0, 1, 1, 1, 0.25);
  cairo_pattern_add_color_stop_rgba (shade, 0.5, 1, 1, 1, 0.0);
  cairo_pattern_add_color_stop_rgba (shade, 1.0, 0, 0, 0, 0.30);
  cairo_set_source (cr, shade);
  cairo_paint (cr);
  cairo_pattern_destroy (shade);

  /*  the basket  */
  cairo_rectangle (cr, x - r, y + r * 1.24, 2 * r, r * 0.24);
  cairo_set_source_rgb (cr, 0.93, 0.90, 0.82);
  cairo_fill (cr);
  cairo_rectangle (cr, x - r, y + r * 1.48, 2 * r, r);
  cairo_set_source_rgb (cr, 0.42, 0.26, 0.15);
  cairo_fill (cr);

  cairo_restore (cr);
}

static void
hill_path (cairo_t *cr)
{
  cairo_new_path (cr);
  cairo_move_to (cr, 0, 106);
  cairo_curve_to (cr, 50, 84, 90, 96, 130, 110);
  cairo_curve_to (cr, 170, 120, 200, 104, W, 98);
  cairo_line_to (cr, W, H);
  cairo_line_to (cr, 0, H);
  cairo_close_path (cr);
}

static void
draw_checks (cairo_t *cr)
{
  cairo_set_source_rgb (cr, 0.80, 0.80, 0.80);
  cairo_paint (cr);
  cairo_set_source_rgb (cr, 0.62, 0.62, 0.62);

  for (gint y = 0; y < H; y += 8)
    for (gint x = (y / 8 % 2) * 8; x < W; x += 16)
      cairo_rectangle (cr, x, y, 8, 8);

  cairo_fill (cr);
}

static void
draw_photo (cairo_t *cr,
            Photo    photo)
{
  cairo_pattern_t *sky;

  if (! (photo & (PHOTO_CUT | PHOTO_NO_SKY)))
    {
      sky = cairo_pattern_create_linear (0, 0, 0, 110);
      cairo_pattern_add_color_stop_rgb (sky, 0.0, 0.40, 0.67, 0.90);
      cairo_pattern_add_color_stop_rgb (sky, 1.0, 0.93, 0.92, 0.84);
      cairo_set_source (cr, sky);
      cairo_paint (cr);
      cairo_pattern_destroy (sky);

      cairo_arc (cr, 44, 34, 12, 0, 2 * G_PI);
      cairo_set_source_rgb (cr, 1.0, 0.95, 0.70);
      cairo_fill (cr);
    }

  if (! (photo & PHOTO_CUT))
    {
      cairo_move_to (cr, 0, 100);
      cairo_line_to (cr, 34, 72);
      cairo_line_to (cr, 58, 88);
      cairo_line_to (cr, 92, 62);
      cairo_line_to (cr, 138, 100);
      cairo_line_to (cr, 190, 82);
      cairo_line_to (cr, W, 100);
      cairo_line_to (cr, W, H);
      cairo_line_to (cr, 0, H);
      cairo_close_path (cr);
      cairo_set_source_rgb (cr, 0.45, 0.55, 0.68);
      cairo_fill (cr);

      hill_path (cr);
      cairo_set_source_rgb (cr, 0.35, 0.58, 0.32);
      cairo_fill (cr);
    }

  if (! (photo & PHOTO_EMPTY))
    draw_balloon (cr, BX, BY, BR, photo & PHOTO_BLUE);

  if (photo & PHOTO_MORE)
    {
      draw_balloon (cr, 84, 34, 13, photo & PHOTO_BLUE);
      draw_balloon (cr, 208, 72, 10, photo & PHOTO_BLUE);
    }

  if (photo & PHOTO_SPOT)
    {
      cairo_set_source_rgb (cr, 0.30, 0.24, 0.22);
      cairo_arc (cr, 92, 40, 5, 0, 2 * G_PI);
      cairo_fill (cr);
      cairo_arc (cr, 98, 45, 3, 0, 2 * G_PI);
      cairo_fill (cr);
    }
}

/*  the pixels of a photo, to change them  */
static cairo_surface_t *
photo_new (Photo photo)
{
  cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                                         W * SCALE, H * SCALE);
  cairo_t         *cr;

  cairo_surface_set_device_scale (surface, SCALE, SCALE);

  cr = cairo_create (surface);
  draw_photo (cr, photo);
  cairo_destroy (cr);

  return surface;
}

static void
paint_surface (cairo_t         *cr,
               cairo_surface_t *surface)
{
  cairo_set_source_surface (cr, surface, 0, 0);
  cairo_paint (cr);
  cairo_surface_destroy (surface);
}

static void
filter (cairo_surface_t *surface,
        Filter           type,
        gdouble          amount)
{
  guchar *data;
  gint    stride;

  cairo_surface_flush (surface);
  data   = cairo_image_surface_get_data (surface);
  stride = cairo_image_surface_get_stride (surface);

  for (gint y = 0; y < H * SCALE; y++)
    for (gint x = 0; x < W * SCALE; x++)
      {
        guint32 *pixel = (guint32 *) (data + y * stride) + x;
        gdouble  c[3]  = { ((*pixel >> 16) & 255) / 255.0,
                           ((*pixel >>  8) & 255) / 255.0,
                           ( *pixel        & 255) / 255.0 };
        gdouble  luma  = 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2];
        gint     v[3];

        for (gint i = 0; i < 3; i++)
          {
            gdouble goal = c[i];

            switch (type)
              {
              case FILTER_GRAY:      goal = luma;                         break;
              case FILTER_LIGHT:     goal = 1.0 - pow (1.0 - c[i], 2.2);  break;
              case FILTER_DARK:      goal = c[i] * 0.45;                  break;
              case FILTER_VIVID:     goal = luma + (c[i] - luma) * 1.9;   break;
              case FILTER_WARM:      goal = c[i] * (1.18 - 0.22 * i) + 0.06; break;
              case FILTER_CONTRAST:  goal = 0.5 + (c[i] - 0.55) * 1.9;    break;
              case FILTER_THRESHOLD: goal = luma > 0.60 ? 1.0 : 0.0;      break;
              case FILTER_FLAT:      goal = 0.42 + c[i] * 0.25;           break;
              }

            v[i] = ROUND (255.0 * CLAMP (mix (c[i], goal, amount), 0.0, 1.0));
          }

        *pixel = (*pixel & 0xff000000u) | v[0] << 16 | v[1] << 8 | v[2];
      }

  cairo_surface_mark_dirty (surface);
}

/*  Moves the pixels. Consumes @surface.  */
static cairo_surface_t *
warp (cairo_surface_t *surface,
      Warp             type,
      gdouble          amount,
      gdouble          from_x,
      gdouble          from_y,
      gdouble          to_x,
      gdouble          to_y)
{
  cairo_surface_t *result = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                                        W * SCALE, H * SCALE);
  const guchar    *src;
  guchar          *dest;
  gint             stride = cairo_image_surface_get_stride (result);

  cairo_surface_set_device_scale (result, SCALE, SCALE);
  cairo_surface_flush (surface);
  cairo_surface_flush (result);
  src  = cairo_image_surface_get_data (surface);
  dest = cairo_image_surface_get_data (result);

  for (gint row = 0; row < H * SCALE; row++)
    for (gint col = 0; col < W * SCALE; col++)
      {
        gdouble x  = (col + 0.5) / SCALE;
        gdouble y  = (row + 0.5) / SCALE;
        gdouble dx = x - W / 2.0;
        gdouble dy = y - H / 2.0;
        gdouble f;
        gint    sx, sy;

        switch (type)
          {
          case WARP_PUSH:
            f  = amount * exp (- (SQR (x - to_x) + SQR (y - to_y)) / 420.0);
            x -= (to_x - from_x) * f;
            y -= (to_y - from_y) * f;
            break;

          case WARP_PERSPECTIVE:  /* the top becomes narrower */
            f = 1.0 - amount * 0.42 * (1.0 - y / H);
            x = W / 2.0 + dx / f;
            break;

          case WARP_STRAIGHTEN:   /* and the other way round  */
            f = 1.0 - (1.0 - amount) * 0.42 * (1.0 - y / H);
            x = W / 2.0 + dx / f;
            break;

          case WARP_TURN:         /* around the vertical axis */
            dx *= 1.25;
            dy *= 1.25;
            f = dx * 300.0 / (300.0 * cos (amount) - dx * sin (amount));
            x = W / 2.0 + f;
            y = H / 2.0 + dy * (1.0 + f * sin (amount) / 300.0);
            break;

          case WARP_CAGE:         /* wider at the bottom      */
            f = 1.0 + amount * 0.7 * sin (G_PI * CLAMP ((y - 20.0) / 100.0, 0, 1));
            x = BX + (x - BX) / f;
            break;

          case WARP_BEND:
            x -= amount * SQR ((H - y) / 40.0) * 3.0;
            break;

          case WARP_OFFSET:
            x = fmod (x - amount * W / 2.0 + 2 * W, W);
            y = fmod (y - amount * H / 2.0 + 2 * H, H);
            break;
          }

        sx = floor (x * SCALE);
        sy = floor (y * SCALE);

        if (sx >= 0 && sx < W * SCALE && sy >= 0 && sy < H * SCALE)
          ((guint32 *) (dest + row * stride))[col] =
            ((const guint32 *) (src + sy * stride))[sx];
      }

  cairo_surface_mark_dirty (result);
  cairo_surface_destroy (surface);

  return result;
}

/*  Makes the photo blurry, or shows it in squares. Consumes @surface.  */
static cairo_surface_t *
coarse (cairo_surface_t *surface,
        gdouble          size,
        cairo_filter_t   quality)
{
  cairo_surface_t *small;
  cairo_t         *cr;

  small = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                      ceil (W / size), ceil (H / size));
  cr = cairo_create (small);
  cairo_scale (cr, 1.0 / size, 1.0 / size);
  cairo_set_source_surface (cr, surface, 0, 0);
  cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_BEST);
  cairo_paint (cr);
  cairo_destroy (cr);

  cr = cairo_create (surface);
  cairo_scale (cr, size, size);
  cairo_set_source_surface (cr, small, 0, 0);
  cairo_pattern_set_filter (cairo_get_source (cr), quality);
  cairo_pattern_set_extend (cairo_get_source (cr), CAIRO_EXTEND_PAD);
  cairo_paint (cr);
  cairo_destroy (cr);
  cairo_surface_destroy (small);

  return surface;
}

/*  the outline of a selection, along the current path  */
static void
ants (cairo_t *cr,
      gdouble  t)
{
  const gdouble dash = 4.0;

  cairo_save (cr);
  cairo_set_line_width (cr, 1.4);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_stroke_preserve (cr);
  cairo_set_dash (cr, &dash, 1, - t * 80.0);
  cairo_set_source_rgb (cr, 0, 0, 0);
  cairo_stroke (cr);
  cairo_restore (cr);
}

/*  a thin line which is visible on everything, along the current path  */
static void
outline (cairo_t *cr)
{
  cairo_set_source_rgba (cr, 0, 0, 0, 0.55);
  cairo_set_line_width (cr, 2.6);
  cairo_stroke_preserve (cr);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_set_line_width (cr, 1.2);
  cairo_stroke (cr);
}

static void
handle (cairo_t *cr,
        gdouble  x,
        gdouble  y)
{
  cairo_rectangle (cr, x - 3, y - 3, 6, 6);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_fill_preserve (cr);
  cairo_set_source_rgb (cr, 0.15, 0.50, 0.92);
  cairo_set_line_width (cr, 1.4);
  cairo_stroke (cr);
}

static void
pointer (cairo_t *cr,
         gdouble  x,
         gdouble  y,
         gboolean pressed)
{
  if (pressed)
    {
      cairo_new_path (cr);
      cairo_arc (cr, x, y, 8, 0, 2 * G_PI);
      cairo_set_source_rgba (cr, 0.15, 0.50, 0.92, 0.45);
      cairo_fill (cr);
    }

  cairo_move_to (cr, x, y);
  cairo_rel_line_to (cr, 0, 14);
  cairo_rel_line_to (cr, 3.4, -3.0);
  cairo_rel_line_to (cr, 2.6, 5.6);
  cairo_rel_line_to (cr, 2.6, -1.2);
  cairo_rel_line_to (cr, -2.6, -5.4);
  cairo_rel_line_to (cr, 4.6, -0.4);
  cairo_close_path (cr);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_set_line_width (cr, 2.4);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
  cairo_stroke_preserve (cr);
  cairo_set_source_rgb (cr, 0.08, 0.08, 0.08);
  cairo_fill (cr);
}

static void
ring (cairo_t *cr,
      gdouble  x,
      gdouble  y,
      gdouble  r)
{
  cairo_new_path (cr);
  cairo_arc (cr, x, y, r, 0, 2 * G_PI);
  outline (cr);
}

/*  a brush stroke across the picture  */
static void
wave (gdouble  u,
      gdouble *x,
      gdouble *y)
{
  *x = 30.0 + 180.0 * u;
  *y = 70.0 - 28.0 * sin (u * 2.0 * G_PI);
}

/*  a brush which goes over all of the balloon  */
static void
rub (gdouble  u,
     gdouble *x,
     gdouble *y)
{
  *x = BX + 24.0 * sin (u * 7.0 * G_PI);
  *y = BY - 24.0 + 72.0 * u;
}

typedef void (* StrokeFunc) (gdouble  u,
                             gdouble *x,
                             gdouble *y);

static void
stroke_path (cairo_t    *cr,
             StrokeFunc  stroke,
             gdouble     from,
             gdouble     to)
{
  const gint n = MAX (1, ceil ((to - from) * 90));

  cairo_new_path (cr);

  for (gint i = 0; i <= n; i++)
    {
      gdouble x, y;

      stroke (mix (from, to, (gdouble) i / n), &x, &y);
      cairo_line_to (cr, x, y);
    }
}

/*  Shows @surface where the brush was. Consumes it.  */
static void
paint_along (cairo_t         *cr,
             cairo_surface_t *surface,
             StrokeFunc       stroke,
             gdouble          done,
             gdouble          size)
{
  if (done > 0.0)
    {
      cairo_save (cr);
      stroke_path (cr, stroke, 0.0, done);
      cairo_set_line_width (cr, size);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
      cairo_set_source_surface (cr, surface, 0, 0);
      cairo_stroke (cr);
      cairo_restore (cr);
    }

  cairo_surface_destroy (surface);
}

static void
brush_ring (cairo_t    *cr,
            StrokeFunc  stroke,
            gdouble     done,
            gdouble     size)
{
  gdouble x, y;

  stroke (done, &x, &y);
  ring (cr, x, y, size / 2.0);
}

static void
paper (cairo_t *cr)
{
  cairo_set_source_rgb (cr, 0.97, 0.96, 0.94);
  cairo_paint (cr);
}


/*  painting on paper  */

enum
{
  PAINT_BRUSH,
  PAINT_PENCIL,
  PAINT_AIRBRUSH,
  PAINT_INK,
  PAINT_MYPAINT,
  PAINT_MIXER
};

static void
demo_paint (cairo_t *cr,
            gdouble  t,
            gint     kind)
{
  gdouble u = part (t, 0.08, 0.72);
  gdouble x, y;

  paper (cr);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);

  switch (kind)
    {
    case PAINT_BRUSH:
      for (gint i = 0; i < 6; i++)
        {
          stroke_path (cr, wave, 0.0, u);
          cairo_set_line_width (cr, 22 - 3 * i);
          cairo_set_source_rgba (cr, 0.13, 0.47, 0.88, 0.32);
          cairo_stroke (cr);
        }
      brush_ring (cr, wave, u, 22);
      break;

    case PAINT_PENCIL:
      cairo_set_antialias (cr, CAIRO_ANTIALIAS_NONE);
      stroke_path (cr, wave, 0.0, u);
      cairo_set_line_width (cr, 3);
      cairo_set_source_rgb (cr, 0.15, 0.15, 0.17);
      cairo_stroke (cr);
      cairo_set_antialias (cr, CAIRO_ANTIALIAS_DEFAULT);
      wave (u, &x, &y);

      cairo_save (cr);
      cairo_translate (cr, x, y);
      cairo_rotate (cr, 0.65);
      cairo_move_to (cr, 0, 0);
      cairo_line_to (cr, -4, -10);
      cairo_line_to (cr, 4, -10);
      cairo_close_path (cr);
      cairo_set_source_rgb (cr, 0.93, 0.78, 0.58);
      cairo_fill (cr);
      cairo_rectangle (cr, -4, -42, 8, 32);
      cairo_set_source_rgb (cr, 0.96, 0.68, 0.12);
      cairo_fill (cr);
      cairo_restore (cr);
      break;

    case PAINT_AIRBRUSH:
      {
        GRand *rand = g_rand_new_with_seed (7);

        cairo_set_source_rgba (cr, 0.85, 0.20, 0.42, 0.55);

        for (gint i = 0; i < 2600; i++)
          {
            gdouble at    = i / 2600.0;
            gdouble angle = g_rand_double_range (rand, 0, 2 * G_PI);
            gdouble r     = 20.0 * g_rand_double (rand);

            wave (at, &x, &y);

            if (at <= u)
              cairo_rectangle (cr, x + r * cos (angle), y + r * sin (angle),
                               1.3, 1.3);
          }

        cairo_fill (cr);
        g_rand_free (rand);
        brush_ring (cr, wave, u, 40);
      }
      break;

    case PAINT_INK:
      cairo_set_source_rgb (cr, 0.10, 0.12, 0.30);
      for (gint i = 0; i < 240 && i / 240.0 <= u; i++)
        {
          wave (i / 240.0, &x, &y);
          cairo_save (cr);
          cairo_translate (cr, x, y);
          cairo_rotate (cr, -0.8);
          cairo_scale (cr, 8.5, 1.6);
          cairo_arc (cr, 0, 0, 1, 0, 2 * G_PI);
          cairo_restore (cr);
          cairo_fill (cr);
        }
      wave (u, &x, &y);
      pointer (cr, x, y, FALSE);
      break;

    case PAINT_MYPAINT:
      for (gint i = -5; i <= 5; i++)
        {
          cairo_save (cr);
          cairo_translate (cr, i * 0.8, i * 2.1);
          stroke_path (cr, wave, 0.0, u);
          cairo_restore (cr);
          cairo_set_line_width (cr, 1.0 + ABS (i * 7 % 3) * 0.7);
          cairo_set_source_rgba (cr, 0.10, 0.45 + 0.03 * i, 0.38, 0.75);
          cairo_stroke (cr);
        }
      brush_ring (cr, wave, u, 24);
      break;

    case PAINT_MIXER:
      cairo_rectangle (cr, 100, 14, 44, 108);
      cairo_set_source_rgb (cr, 0.98, 0.80, 0.18);
      cairo_fill (cr);

      for (gint i = 0; i < 180 && i / 180.0 <= u; i++)
        {
          gdouble at     = i / 180.0;
          gdouble yellow = 0.75 * part (at, 0.36, 0.60);

          wave (at, &x, &y);
          cairo_arc (cr, x, y, 11, 0, 2 * G_PI);
          cairo_set_source_rgb (cr,
                                mix (0.10, 0.75, yellow),
                                mix (0.42, 0.82, yellow),
                                mix (0.86, 0.22, yellow));
          cairo_fill (cr);
        }
      brush_ring (cr, wave, u, 22);
      break;
    }
}


/*  brushes which change a photo  */

enum
{
  CHANGE_ERASE,
  CHANGE_ERASE_BACKGROUND,
  CHANGE_HISTORY,
  CHANGE_ART,
  CHANGE_DODGE,
  CHANGE_SPONGE,
  CHANGE_BLUR,
  CHANGE_ADJUST,
  CHANGE_REPLACE
};

static void
demo_change (cairo_t *cr,
             gdouble  t,
             gint     kind)
{
  const gdouble    u      = part (t, 0.08, 0.76);
  cairo_surface_t *before = photo_new (PHOTO_PLAIN);
  cairo_surface_t *after  = photo_new (kind == CHANGE_REPLACE ?
                                       PHOTO_BLUE : PHOTO_PLAIN);
  StrokeFunc       stroke = wave;
  gdouble          size   = 40.0;
  cairo_t         *cr2;

  switch (kind)
    {
    case CHANGE_ERASE:
    case CHANGE_ERASE_BACKGROUND:
      cr2 = cairo_create (after);
      draw_checks (cr2);
      if (kind == CHANGE_ERASE_BACKGROUND)
        draw_balloon (cr2, BX, BY, BR, FALSE);
      cairo_destroy (cr2);
      break;

    case CHANGE_HISTORY:
      filter (before, FILTER_GRAY, 1.0);
      break;

    case CHANGE_ART:
      {
        const guchar *data;
        guchar       *copy;
        gint          stride = cairo_image_surface_get_stride (after);

        cairo_surface_flush (after);
        data = cairo_image_surface_get_data (after);
        copy = g_memdup2 (data, (gsize) stride * H * SCALE);
        cr2  = cairo_create (after);

        /*  short strokes in the colors of the photo  */
        for (gint i = 0; i < 1500; i++)
          {
            gint    x     = (i * 97) % W;
            gint    y     = (i * 61 + i / 13) % H;
            guint32 pixel = ((guint32 *) (copy + y * SCALE * stride))[x * SCALE];
            gdouble angle = sin (x * 0.05) + cos (y * 0.06);

            cairo_set_source_rgb (cr2,
                                  ((pixel >> 16) & 255) / 255.0 + (i % 5 - 2) * 0.03,
                                  ((pixel >>  8) & 255) / 255.0 + (i % 3 - 1) * 0.03,
                                  ( pixel        & 255) / 255.0);
            cairo_set_line_width (cr2, 4);
            cairo_set_line_cap (cr2, CAIRO_LINE_CAP_ROUND);
            cairo_move_to (cr2, x - 5 * cos (angle), y - 5 * sin (angle));
            cairo_line_to (cr2, x + 5 * cos (angle), y + 5 * sin (angle));
            cairo_stroke (cr2);
          }

        cairo_destroy (cr2);
        g_free (copy);
      }
      break;

    case CHANGE_DODGE:
      filter (before, FILTER_DARK, 0.45);
      filter (after,  FILTER_LIGHT, 0.7);
      break;

    case CHANGE_SPONGE:
      filter (before, FILTER_GRAY, 0.7);
      filter (after,  FILTER_VIVID, 1.0);
      break;

    case CHANGE_BLUR:
      after = coarse (after, 7, CAIRO_FILTER_BILINEAR);
      break;

    case CHANGE_ADJUST:
      filter (after, FILTER_WARM, 1.0);
      filter (after, FILTER_CONTRAST, 0.35);
      break;
    }

  if (kind == CHANGE_REPLACE || kind == CHANGE_BLUR ||
      kind == CHANGE_ERASE_BACKGROUND)
    stroke = rub;

  if (kind == CHANGE_REPLACE)
    size = 24.0;

  paint_surface (cr, before);
  paint_along (cr, after, stroke, u, size);
  brush_ring (cr, stroke, u, size);
}

static void
demo_smudge (cairo_t *cr,
             gdouble  t,
             gint     kind)
{
  cairo_surface_t *surface = photo_new (PHOTO_EMPTY);
  cairo_t         *cr2     = cairo_create (surface);
  const gdouble    colors[4][3] = { { 0.92, 0.33, 0.27 }, { 0.98, 0.76, 0.25 },
                                    { 0.25, 0.67, 0.50 }, { 0.20, 0.45, 0.83 } };
  gdouble          y = 34;

  for (gint i = 0; i < 4; i++)
    {
      cairo_set_source_rgb (cr2, colors[i][0], colors[i][1], colors[i][2]);
      cairo_rectangle (cr2, i * 60, 0, 60, H);
      cairo_fill (cr2);
    }
  cairo_destroy (cr2);

  for (gint i = 0; i < 3; i++)
    {
      gdouble u    = part (t, 0.08 + i * 0.25, 0.30 + i * 0.25);
      gdouble from = 44 + i * 60;

      if (u > 0.0)
        {
          surface = warp (surface, WARP_PUSH, 0.95, from, 68, from + 34 * u, 68);
          y       = from + 34 * u;
        }
    }

  paint_surface (cr, surface);
  ring (cr, MAX (y, 44), 68, 17);
}


/*  repairs  */

enum
{
  REPAIR_CLONE,
  REPAIR_CLONE_PERSPECTIVE,
  REPAIR_HEAL,
  REPAIR_SPOT,
  REPAIR_PATCH,
  REPAIR_MOVE,
  REPAIR_REMOVE,
  REPAIR_PASTE
};

static void
demo_repair (cairo_t *cr,
             gdouble  t,
             gint     kind)
{
  gdouble u = part (t, 0.25, 0.75);
  gdouble x, y;

  switch (kind)
    {
    case REPAIR_CLONE:
    case REPAIR_CLONE_PERSPECTIVE:
      {
        const gdouble    size = kind == REPAIR_CLONE ? 1.0 : 0.6;
        cairo_surface_t *copy = photo_new (PHOTO_EMPTY);
        cairo_t         *cr2  = cairo_create (copy);

        draw_photo (cr, PHOTO_PLAIN);
        draw_balloon (cr2, 62, BY + (1.0 - size) * 40, BR * size, FALSE);
        cairo_destroy (cr2);

        cairo_save (cr);
        cairo_translate (cr, 62 - BX, 0);
        stroke_path (cr, rub, 0.0, u);
        cairo_restore (cr);

        if (u > 0.0)
          {
            cairo_set_source_surface (cr, copy, 0, 0);
            cairo_set_line_width (cr, 26);
            cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
            cairo_stroke (cr);
          }
        cairo_new_path (cr);
        cairo_surface_destroy (copy);

        rub (u, &x, &y);

        /*  where it is copied from  */
        cairo_move_to (cr, x - 6, y);
        cairo_line_to (cr, x + 6, y);
        cairo_move_to (cr, x, y - 6);
        cairo_line_to (cr, x, y + 6);
        outline (cr);

        ring (cr, x + 62 - BX, y, 13);
      }
      break;

    case REPAIR_HEAL:
    case REPAIR_SPOT:
      draw_photo (cr, PHOTO_SPOT);

      if (kind == REPAIR_HEAL)
        {
          u = part (t, 0.45, 0.60);
          x = mix (124, 95, part (t, 0.18, 0.40));
        }
      else
        {
          u = part (t, 0.50, 0.62);
          x = mix (170, 95, part (t, 0.05, 0.35));
        }

      cairo_save (cr);
      cairo_arc (cr, 95, 42, 14, 0, 2 * G_PI);
      cairo_clip (cr);
      cairo_push_group (cr);
      draw_photo (cr, PHOTO_EMPTY);
      cairo_pop_group_to_source (cr);
      cairo_paint_with_alpha (cr, u);
      if (kind == REPAIR_SPOT && t > 0.38)
        {
          cairo_set_source_rgba (cr, 0.1, 0.1, 0.1, 0.4 * (1.0 - u));
          cairo_paint (cr);
        }
      cairo_restore (cr);

      if (kind == REPAIR_HEAL)
        {
          cairo_move_to (cr, 118, 42);
          cairo_line_to (cr, 130, 42);
          cairo_move_to (cr, 124, 36);
          cairo_line_to (cr, 124, 48);
          outline (cr);
        }

      ring (cr, x, 42, 14);
      break;

    case REPAIR_PATCH:
      {
        gdouble offset = 46 * part (t, 0.35, 0.62);
        gdouble done   = part (t, 0.68, 0.78);

        draw_photo (cr, PHOTO_SPOT);

        cairo_save (cr);
        cairo_arc (cr, 95, 42, 15, 0, 2 * G_PI);
        cairo_clip (cr);
        if (offset > 0.0)
          {
            cairo_translate (cr, - offset * 0.55, 0);
            draw_photo (cr, offset > 20 ? PHOTO_EMPTY : PHOTO_SPOT);
          }
        cairo_restore (cr);

        if (done < 1.0)
          {
            cairo_arc (cr, 95 + offset * 0.55 * (1.0 - done), 42, 15, 0,
                       2 * G_PI * part (t, 0.05, 0.28));
            ants (cr, t);
          }

        pointer (cr, 95 + offset * 0.55, 42, t > 0.33 && t < 0.66);
      }
      break;

    case REPAIR_MOVE:
      x = mix (BX, 74, part (t, 0.30, 0.62));

      draw_photo (cr, t > 0.30 ? PHOTO_EMPTY : PHOTO_PLAIN);
      if (t > 0.30)
        draw_balloon (cr, x, BY, BR, FALSE);

      if (t < 0.78)
        {
          balloon_path (cr, x, BY, BR + 3);
          ants (cr, t);
        }
      pointer (cr, x, BY + 6, t > 0.28 && t < 0.66);
      break;

    case REPAIR_REMOVE:
      u = part (t, 0.08, 0.52);
      draw_photo (cr, PHOTO_PLAIN);

      cairo_push_group (cr);
      draw_photo (cr, PHOTO_EMPTY);
      cairo_pop_group_to_source (cr);
      cairo_paint_with_alpha (cr, part (t, 0.60, 0.74));

      if (t < 0.70)
        {
          stroke_path (cr, rub, 0.0, u);
          cairo_set_line_width (cr, 24);
          cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
          cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
          cairo_set_source_rgba (cr, 0.85, 0.15, 0.55,
                                 0.55 * (1.0 - part (t, 0.60, 0.70)));
          cairo_stroke (cr);
          brush_ring (cr, rub, u, 24);
        }
      break;

    case REPAIR_PASTE:
      {
        gdouble blend = part (t, 0.58, 0.74);

        x = mix (190, 86, part (t, 0.12, 0.50));

        draw_photo (cr, PHOTO_EMPTY);

        /*  the pasted picture still has its own background at first  */
        cairo_rectangle (cr, x - 36, 14, 72, 96);
        cairo_set_source_rgba (cr, 0.96, 0.84, 0.74, 1.0 - blend);
        cairo_fill (cr);
        draw_balloon (cr, x, BY, BR, FALSE);

        if (blend < 1.0)
          {
            cairo_rectangle (cr, x - 36, 14, 72, 96);
            ants (cr, t);
          }
        pointer (cr, x, BY + 6, t > 0.10 && t < 0.54);
      }
      break;
    }
}

static void
demo_red_eye (cairo_t *cr,
              gdouble  t,
              gint     kind)
{
  gdouble done = part (t, 0.50, 0.62);

  cairo_set_source_rgb (cr, 0.93, 0.76, 0.65);
  cairo_paint (cr);

  cairo_move_to (cr, 50, 70);
  cairo_curve_to (cr, 90, 24, 150, 24, 190, 70);
  cairo_curve_to (cr, 150, 112, 90, 112, 50, 70);
  cairo_set_source_rgb (cr, 0.98, 0.98, 0.98);
  cairo_fill_preserve (cr);
  cairo_set_source_rgb (cr, 0.38, 0.22, 0.17);
  cairo_set_line_width (cr, 3.5);
  cairo_stroke (cr);

  cairo_arc (cr, 120, 68, 27, 0, 2 * G_PI);
  cairo_set_source_rgb (cr, 0.35, 0.55, 0.50);
  cairo_fill (cr);
  cairo_arc (cr, 120, 68, 14, 0, 2 * G_PI);
  cairo_set_source_rgb (cr, mix (0.90, 0.06, done), 0.06, mix (0.10, 0.06, done));
  cairo_fill (cr);
  cairo_arc (cr, 128, 59, 5, 0, 2 * G_PI);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_fill (cr);

  pointer (cr,
           mix (200, 118, part (t, 0.10, 0.42)),
           mix (120, 68, part (t, 0.10, 0.42)),
           t > 0.46 && t < 0.56);
}


/*  selections  */

enum
{
  SELECT_RECTANGLE,
  SELECT_ELLIPSE,
  SELECT_ROW,
  SELECT_COLUMN,
  SELECT_FREE,
  SELECT_EDGES,
  SELECT_FOREGROUND,
  SELECT_WAND,
  SELECT_COLOR,
  SELECT_OBJECT,
  SELECT_QUICK
};

static void
sky_path (cairo_t *cr)
{
  cairo_new_path (cr);
  cairo_move_to (cr, 1, 1);
  cairo_line_to (cr, W - 1, 1);
  cairo_line_to (cr, W - 1, 99);
  cairo_line_to (cr, 190, 82);
  cairo_line_to (cr, 158, 93);
  cairo_line_to (cr, 146, 97);
  cairo_line_to (cr, 138, 100);
  cairo_line_to (cr, 92, 62);
  cairo_line_to (cr, 58, 88);
  cairo_line_to (cr, 34, 72);
  cairo_line_to (cr, 1, 99);
  cairo_close_path (cr);
}

/*  the outline of the balloon until @done, by hand or exactly  */
static void
lasso_path (cairo_t  *cr,
            gdouble   done,
            gdouble   wobble,
            gdouble  *x,
            gdouble  *y)
{
  const gint n = 1 + done * 100;

  cairo_new_path (cr);

  for (gint i = 0; i <= n; i++)
    {
      gdouble angle = (MIN (i / 100.0, 1.0) - 0.25) * 2 * G_PI;
      gdouble dx    = cos (angle);
      gdouble dy    = sin (angle);
      gdouble r     = BR + wobble * (1.6 + sin (angle * 5.0) * 0.6);

      /*  longer towards the basket  */
      *x = BX + r * dx * (dy > 0 ? 1.0 - 0.30 * dy * dy : 1.0);
      *y = BY + r * dy * (dy > 0 ? 1.80 : 1.0);

      cairo_line_to (cr, *x, *y);
    }
}

static void
demo_select (cairo_t *cr,
             gdouble  t,
             gint     kind)
{
  gdouble u = part (t, 0.15, 0.60);
  gdouble x, y;

  draw_photo (cr, kind == SELECT_COLOR ? PHOTO_MORE : PHOTO_PLAIN);

  switch (kind)
    {
    case SELECT_RECTANGLE:
    case SELECT_ELLIPSE:
      x = mix (112, 194, u);
      y = mix (14, 112, u);

      if (u > 0.0)
        {
          if (kind == SELECT_RECTANGLE)
            {
              cairo_rectangle (cr, 112, 14, x - 112, y - 14);
            }
          else
            {
              cairo_save (cr);
              cairo_translate (cr, (112 + x) / 2, (14 + y) / 2);
              cairo_scale (cr, MAX (x - 112, 1) / 2, MAX (y - 14, 1) / 2);
              cairo_new_path (cr);
              cairo_arc (cr, 0, 0, 1, 0, 2 * G_PI);
              cairo_restore (cr);
            }
          ants (cr, t);
        }
      pointer (cr, x, y, t > 0.12 && t < 0.62);
      break;

    case SELECT_ROW:
    case SELECT_COLUMN:
      x = mix (200, 90, part (t, 0.08, 0.36));
      y = mix (110, 64, part (t, 0.08, 0.36));

      if (t > 0.42)
        {
          if (kind == SELECT_ROW)
            cairo_rectangle (cr, -4, y - 1.5, W + 8, 3);
          else
            cairo_rectangle (cr, x - 1.5, -4, 3, H + 8);
          ants (cr, t);
        }
      pointer (cr, x, y, t > 0.40 && t < 0.50);
      break;

    case SELECT_FREE:
    case SELECT_EDGES:
      {
        gdouble wobble = kind == SELECT_FREE ? 4.0 : 0.6;

        lasso_path (cr, u, wobble, &x, &y);

        if (u >= 1.0)
          {
            ants (cr, t);
          }
        else
          {
            outline (cr);

            if (kind == SELECT_EDGES)
              for (gint i = 0; i <= 7 && i / 8.0 <= u; i++)
                {
                  gdouble hx, hy;

                  lasso_path (cr, i / 8.0, wobble, &hx, &hy);
                  cairo_new_path (cr);
                  handle (cr, hx, hy);
                }
          }
        pointer (cr, x, y, t > 0.12 && t < 0.62);
      }
      break;

    case SELECT_FOREGROUND:
      {
        gdouble done = part (t, 0.68, 0.80);

        if (done > 0.0)
          {
            cairo_push_group (cr);
            draw_checks (cr);
            draw_photo (cr, PHOTO_CUT);
            cairo_pop_group_to_source (cr);
            cairo_paint_with_alpha (cr, done);
          }

        if (done < 1.0)
          {
            u = part (t, 0.05, 0.35);
            lasso_path (cr, u, 5.0, &x, &y);
            outline (cr);

            u = part (t, 0.38, 0.64);
            if (u > 0.0)
              {
                stroke_path (cr, rub, 0.12, 0.12 + 0.7 * u);
                cairo_set_source_rgba (cr, 0.15, 0.50, 0.92, 0.75);
                cairo_set_line_width (cr, 6);
                cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
                cairo_stroke (cr);
                rub (0.12 + 0.7 * u, &x, &y);
              }
            pointer (cr, x, y, TRUE);
          }
      }
      break;

    case SELECT_WAND:
      x = mix (210, 104, part (t, 0.08, 0.36));
      y = mix (120, 26, part (t, 0.08, 0.36));

      if (t > 0.42)
        {
          sky_path (cr);
          ants (cr, t);
          balloon_path (cr, BX, BY, BR);
          ants (cr, t);
          cairo_arc (cr, 44, 34, 12, 0, 2 * G_PI);
          ants (cr, t);
        }
      pointer (cr, x, y, t > 0.40 && t < 0.50);
      break;

    case SELECT_COLOR:
      x = mix (60, BX - 18, part (t, 0.08, 0.36));
      y = mix (120, 54, part (t, 0.08, 0.36));

      if (t > 0.42)
        {
          balloon_path (cr, BX, BY, BR);
          ants (cr, t);
          balloon_path (cr, 84, 34, 13);
          ants (cr, t);
          balloon_path (cr, 208, 72, 10);
          ants (cr, t);
        }
      pointer (cr, x, y, t > 0.40 && t < 0.50);
      break;

    case SELECT_OBJECT:
      x = mix (60, BX + 4, part (t, 0.08, 0.34));
      y = mix (118, 60, part (t, 0.08, 0.34));

      balloon_path (cr, BX, BY, BR);

      if (t > 0.58)
        {
          ants (cr, t);
        }
      else
        {
          cairo_set_source_rgba (cr, 0.16, 0.54, 1.0,
                                 0.55 * part (t, 0.32, 0.40));
          cairo_fill (cr);
        }
      pointer (cr, x, y, t > 0.54 && t < 0.64);
      break;

    case SELECT_QUICK:
      u = part (t, 0.12, 0.62);
      x = BX + 6 * sin (u * 6);
      y = BY - 18 + 60 * u;

      if (u > 0.0)
        {
          cairo_save (cr);
          cairo_rectangle (cr, 0, 0, W, mix (30, 110, part (t, 0.12, 0.54)));
          cairo_clip (cr);
          balloon_path (cr, BX, BY, BR);
          ants (cr, t);
          cairo_restore (cr);
        }
      ring (cr, x, y, 9);
      break;
    }
}


/*  one click  */

enum
{
  CLICK_FILL,
  CLICK_ERASE,
  CLICK_PICK
};

static void
demo_click (cairo_t *cr,
            gdouble  t,
            gint     kind)
{
  gdouble u    = part (t, 0.08, 0.38);
  gdouble done = part (t, 0.44, 0.54);
  gdouble x    = mix (210, 104, u);
  gdouble y    = mix (120, 26, u);

  if (kind == CLICK_ERASE)
    draw_checks (cr);

  if (kind == CLICK_PICK)
    {
      draw_photo (cr, PHOTO_PLAIN);
      x = mix (70, BX - 18, u);
      y = mix (118, 48, u);

      cairo_rectangle (cr, 14, 92, 32, 32);
      cairo_set_source_rgb (cr,
                            mix (0.85, 0.90, done),
                            mix (0.85, 0.27, done),
                            mix (0.85, 0.20, done));
      cairo_fill_preserve (cr);
      outline (cr);

      if (t > 0.36 && t < 0.60)
        {
          cairo_new_path (cr);
          cairo_arc (cr, x, y, 13, 0, 2 * G_PI);
          cairo_set_source_rgb (cr, 0.90, 0.27, 0.20);
          cairo_set_line_width (cr, 6);
          cairo_stroke (cr);
        }
    }
  else
    {
      cairo_push_group (cr);
      draw_photo (cr, PHOTO_NO_SKY);
      cairo_pop_group_to_source (cr);

      if (kind == CLICK_FILL)
        {
          cairo_pattern_t *front = cairo_pattern_reference (cairo_get_source (cr));

          draw_photo (cr, PHOTO_PLAIN);
          cairo_set_source_rgba (cr, 0.97, 0.62, 0.38, done);
          cairo_paint (cr);
          cairo_set_source (cr, front);
          cairo_pattern_destroy (front);
          cairo_paint (cr);
        }
      else
        {
          cairo_push_group (cr);
          draw_photo (cr, PHOTO_PLAIN);
          cairo_pop_group_to_source (cr);
          cairo_paint_with_alpha (cr, 1.0 - done);
          draw_photo (cr, PHOTO_NO_SKY);
        }
    }

  pointer (cr, x, y, t > 0.40 && t < 0.50);
}

static void
demo_gradient (cairo_t *cr,
               gdouble  t,
               gint     kind)
{
  gdouble          u = part (t, 0.12, 0.62);
  gdouble          x = mix (40, 200, u);
  gdouble          y = mix (104, 34, u);
  cairo_pattern_t *gradient;

  paper (cr);

  if (u > 0.01)
    {
      gradient = cairo_pattern_create_linear (40, 104, x, y);
      cairo_pattern_add_color_stop_rgb (gradient, 0.0, 0.36, 0.22, 0.72);
      cairo_pattern_add_color_stop_rgb (gradient, 0.5, 0.92, 0.35, 0.50);
      cairo_pattern_add_color_stop_rgb (gradient, 1.0, 1.00, 0.80, 0.40);
      cairo_set_source (cr, gradient);
      cairo_paint (cr);
      cairo_pattern_destroy (gradient);

      cairo_move_to (cr, 40, 104);
      cairo_line_to (cr, x, y);
      outline (cr);
      handle (cr, 40, 104);
      handle (cr, x, y);
    }

  pointer (cr, x, y, t > 0.10 && t < 0.66);
}


/*  paths and shapes  */

enum
{
  PATH_PEN,
  PATH_HAND,
  PATH_CURVATURE
};

static void
demo_path (cairo_t *cr,
           gdouble  t,
           gint     kind)
{
  static const gdouble points[4][2] = { { 34, 100 }, { 92, 36 },
                                        { 150, 98 }, { 208, 34 } };
  gdouble u = part (t, 0.08, 0.72);
  gdouble x, y;

  paper (cr);

  if (kind == PATH_HAND)
    {
      stroke_path (cr, wave, 0.0, u);
      cairo_set_source_rgb (cr, 0.15, 0.50, 0.92);
      cairo_set_line_width (cr, 2.4);
      cairo_stroke (cr);
      wave (u, &x, &y);

      if (u >= 1.0)
        for (gint i = 0; i <= 4; i++)
          {
            gdouble hx, hy;

            wave (i / 4.0, &hx, &hy);
            handle (cr, hx, hy);
          }
    }
  else
    {
      gdouble at = 3.0 * CLAMP ((t - 0.08) / 0.64, 0.0, 1.0);
      gint    n  = floor (at);
      gdouble f  = part (at - n, 0.0, 0.7);

      x = n < 3 ? mix (points[n][0], points[n + 1][0], f) : points[3][0];
      y = n < 3 ? mix (points[n][1], points[n + 1][1], f) : points[3][1];

      cairo_move_to (cr, points[0][0], points[0][1]);

      for (gint i = 1; i <= MIN (n + 1, 3); i++)
        {
          gdouble px = i <= n ? points[i][0] : x;
          gdouble py = i <= n ? points[i][1] : y;
          gdouble dx = (px - points[i - 1][0]) * 0.5;

          cairo_curve_to (cr, points[i - 1][0] + dx, points[i - 1][1],
                          px - dx, py, px, py);
        }
      cairo_set_source_rgb (cr, 0.15, 0.50, 0.92);
      cairo_set_line_width (cr, 2.4);
      cairo_stroke (cr);

      for (gint i = 0; i <= n; i++)
        {
          if (kind == PATH_PEN)
            {
              cairo_move_to (cr, points[i][0] - 22, points[i][1]);
              cairo_line_to (cr, points[i][0] + 22, points[i][1]);
              cairo_set_source_rgb (cr, 0.45, 0.45, 0.45);
              cairo_set_line_width (cr, 1);
              cairo_stroke (cr);
              cairo_arc (cr, points[i][0] - 22, points[i][1], 2.4, 0, 2 * G_PI);
              cairo_fill (cr);
              cairo_arc (cr, points[i][0] + 22, points[i][1], 2.4, 0, 2 * G_PI);
              cairo_fill (cr);
            }
          handle (cr, points[i][0], points[i][1]);
        }
    }

  pointer (cr, x, y, kind == PATH_HAND && t > 0.06 && t < 0.74);
}

static void
demo_shape (cairo_t *cr,
            gdouble  t,
            gint     kind)
{
  gdouble a = part (t, 0.06, 0.28);
  gdouble b = part (t, 0.34, 0.54);
  gdouble c = part (t, 0.60, 0.78);

  paper (cr);

  cairo_rectangle (cr, 22, 34, 56 * a, 66 * a);
  cairo_set_source_rgb (cr, 0.15, 0.50, 0.92);
  cairo_fill (cr);

  if (b > 0.0)
    {
      cairo_arc (cr, 92 + 28 * b, 40 + 28 * b, 28 * b, 0, 2 * G_PI);
      cairo_set_source_rgb (cr, 0.96, 0.62, 0.15);
      cairo_fill (cr);
    }

  if (c > 0.0)
    {
      for (gint i = 0; i < 10; i++)
        {
          gdouble r = (i % 2 ? 14 : 33) * c;

          cairo_line_to (cr,
                         190 + r * sin (i * G_PI / 5),
                         70  - r * cos (i * G_PI / 5));
        }
      cairo_close_path (cr);
      cairo_set_source_rgb (cr, 0.88, 0.26, 0.38);
      cairo_fill (cr);
    }

  if (t < 0.32)
    pointer (cr, 22 + 56 * a, 34 + 66 * a, TRUE);
  else if (t < 0.58)
    pointer (cr, 92 + 56 * b, 40 + 56 * b, TRUE);
  else
    pointer (cr, 190 + 30 * c, 70 + 30 * c, t < 0.80);
}


/*  text  */

enum
{
  TEXT_VERTICAL = 1 << 0,
  TEXT_MASK     = 1 << 1
};

static void
demo_text (cairo_t *cr,
           gdouble  t,
           gint     kind)
{
  static const gchar *letters[] = { "G", "I", "M", "P" };

  const gboolean vertical = kind & TEXT_VERTICAL;
  const gint     n        = CLAMP ((t - 0.15) / 0.11 + 1, 0, 4);
  gdouble        x        = vertical ? 120 : 40;
  gdouble        y        = vertical ? 32  : 88;

  if (kind & TEXT_MASK)
    draw_photo (cr, PHOTO_PLAIN);
  else
    paper (cr);

  cairo_select_font_face (cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                          CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size (cr, vertical ? 32 : 58);
  cairo_new_path (cr);

  for (gint i = 0; i < n; i++)
    {
      cairo_text_extents_t extents;

      cairo_text_extents (cr, letters[i], &extents);

      if (vertical)
        {
          cairo_move_to (cr, x - extents.width / 2 - extents.x_bearing, y);
          cairo_text_path (cr, letters[i]);
          y += 29;
        }
      else
        {
          cairo_move_to (cr, x, y);
          cairo_text_path (cr, letters[i]);
          x += extents.x_advance;
        }
    }

  if (kind & TEXT_MASK)
    {
      if (t > 0.66)
        {
          ants (cr, t);
        }
      else
        {
          /*  what will not be selected is red  */
          cairo_rectangle (cr, 0, 0, W, H);
          cairo_set_fill_rule (cr, CAIRO_FILL_RULE_EVEN_ODD);
          cairo_set_source_rgba (cr, 0.9, 0.1, 0.1, 0.45);
          cairo_fill (cr);
        }
    }
  else
    {
      cairo_set_source_rgb (cr, 0.13, 0.32, 0.62);
      cairo_fill (cr);
    }

  if (t < 0.66 && fmod (t * DURATION, 0.7) < 0.42)
    {
      if (vertical)
        cairo_rectangle (cr, x - 13, MIN (y, 122) - 26, 26, 2);
      else
        cairo_rectangle (cr, x + 3, 42, 2, 50);
      cairo_set_source_rgb (cr, 0.1, 0.1, 0.1);
      cairo_fill (cr);
    }
}


/*  parts of the image  */

static void
demo_crop (cairo_t *cr,
           gdouble  t,
           gint     perspective)
{
  gdouble u    = part (t, 0.12, 0.50);
  gdouble done = part (t, 0.62, 0.80);

  if (perspective)
    {
      /*  a leaning picture is outlined and becomes straight  */
      const gdouble    corners[4][2] = { { 50.4, 1 }, { 189.6, 1 },
                                         { 239, 135 }, { 1, 135 } };
      cairo_surface_t *surface       = photo_new (PHOTO_PLAIN);
      gint             n             = CLAMP ((t - 0.10) / 0.11, 0, 4);

      cairo_set_source_rgb (cr, 0.25, 0.25, 0.25);
      cairo_paint (cr);
      paint_surface (cr, warp (surface, WARP_STRAIGHTEN, done, 0, 0, 0, 0));

      if (done <= 0.0)
        {
          for (gint i = 0; i < n; i++)
            cairo_line_to (cr, corners[i][0], corners[i][1]);
          if (n == 4)
            cairo_close_path (cr);
          outline (cr);
          for (gint i = 0; i < n; i++)
            handle (cr, corners[i][0], corners[i][1]);
          pointer (cr,
                   corners[MIN (n, 3)][0] * 0.96 + 4,
                   corners[MIN (n, 3)][1] * 0.86 + 6, FALSE);
        }
      return;
    }

  {
    /*  from the whole image to the frame  */
    gdouble x1 = mix (0, 98, u);
    gdouble y1 = mix (0, 8, u);
    gdouble x2 = mix (W, 206, u);
    gdouble y2 = mix (H, 69.2, u) + 48 * u;
    gdouble zoom;

    x2   = mix (x2, x1 + (y2 - y1) * W / H, 0.0);
    zoom = mix (1.0, H / (y2 - y1), done);

    cairo_set_source_rgb (cr, 0.25, 0.25, 0.25);
    cairo_paint (cr);

    cairo_save (cr);
    cairo_translate (cr, W / 2.0, H / 2.0);
    cairo_scale (cr, zoom, zoom);
    cairo_translate (cr,
                     - mix (W / 2.0, (x1 + x2) / 2, done),
                     - mix (H / 2.0, (y1 + y2) / 2, done));

    cairo_save (cr);
    cairo_rectangle (cr, 0, 0, W, H);
    cairo_clip (cr);
    draw_photo (cr, PHOTO_PLAIN);
    cairo_restore (cr);

    cairo_set_fill_rule (cr, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_rectangle (cr, -W, -H, 3 * W, 3 * H);
    cairo_rectangle (cr, x1, y1, x2 - x1, y2 - y1);
    cairo_set_source_rgba (cr, 0.25, 0.25, 0.25, mix (0.65, 1.0, done));
    cairo_fill (cr);

    if (done < 1.0)
      {
        cairo_rectangle (cr, x1, y1, x2 - x1, y2 - y1);
        for (gint i = 1; i < 3; i++)
          {
            cairo_move_to (cr, mix (x1, x2, i / 3.0), y1);
            cairo_line_to (cr, mix (x1, x2, i / 3.0), y2);
            cairo_move_to (cr, x1, mix (y1, y2, i / 3.0));
            cairo_line_to (cr, x2, mix (y1, y2, i / 3.0));
          }
        cairo_set_source_rgba (cr, 1, 1, 1, 0.85 * (1.0 - done));
        cairo_set_line_width (cr, 1.2);
        cairo_stroke (cr);
      }

    cairo_restore (cr);

    if (done <= 0.0)
      pointer (cr, x2 - 2, y2 - 2, t > 0.10 && t < 0.54);
  }
}

static void
demo_frame (cairo_t *cr,
            gdouble  t,
            gint     kind)
{
  gdouble u    = part (t, 0.10, 0.42);
  gdouble x    = mix (50, 190, u);
  gdouble y    = mix (18, 118, u);
  gdouble done = part (t, 0.52, 0.68);

  paper (cr);

  cairo_rectangle (cr, 50, 18, x - 50, y - 18);
  cairo_set_source_rgb (cr, 0.86, 0.87, 0.89);
  cairo_fill_preserve (cr);
  cairo_save (cr);
  cairo_clip (cr);
  if (done > 0.0)
    {
      cairo_push_group (cr);
      cairo_translate (cr, -32, 2);
      draw_photo (cr, PHOTO_PLAIN);
      cairo_pop_group_to_source (cr);
      cairo_paint_with_alpha (cr, done);
    }
  else
    {
      cairo_move_to (cr, 50, 18);
      cairo_line_to (cr, x, y);
      cairo_move_to (cr, x, 18);
      cairo_line_to (cr, 50, y);
      cairo_set_source_rgb (cr, 0.55, 0.57, 0.60);
      cairo_set_line_width (cr, 1);
      cairo_stroke (cr);
    }
  cairo_restore (cr);

  cairo_rectangle (cr, 50, 18, x - 50, y - 18);
  cairo_set_source_rgb (cr, 0.15, 0.50, 0.92);
  cairo_set_line_width (cr, 1.6);
  cairo_stroke (cr);

  pointer (cr, x, y, t > 0.08 && t < 0.46);
}

static void
demo_artboard (cairo_t *cr,
               gdouble  t,
               gint     kind)
{
  gdouble u = part (t, 0.10, 0.36);
  gdouble v = part (t, 0.48, 0.74);

  cairo_set_source_rgb (cr, 0.25, 0.25, 0.25);
  cairo_paint (cr);

  cairo_save (cr);
  cairo_rectangle (cr, 18, 28, 124 * u, 80 * u);
  cairo_clip (cr);
  cairo_translate (cr, 0, 20);
  cairo_translate (cr, -40, -8);
  draw_photo (cr, PHOTO_PLAIN);
  cairo_restore (cr);

  cairo_save (cr);
  cairo_rectangle (cr, 158, 14, 62 * v, 108 * v);
  cairo_clip (cr);
  cairo_translate (cr, 189 - BX, 8);
  draw_photo (cr, PHOTO_BLUE);
  cairo_restore (cr);

  if (t < 0.42)
    pointer (cr, 18 + 124 * u, 28 + 80 * u, TRUE);
  else
    pointer (cr, 158 + 62 * v, 14 + 108 * v, t > 0.46 && t < 0.78);
}

static void
demo_slice (cairo_t *cr,
            gdouble  t,
            gint     kind)
{
  gdouble u     = part (t, 0.08, 0.30);
  gdouble v     = part (t, 0.36, 0.56);
  gdouble apart = 5 * part (t, 0.66, 0.80);

  cairo_set_source_rgb (cr, 0.25, 0.25, 0.25);
  cairo_paint (cr);

  for (gint i = 0; i < 3; i++)
    {
      gdouble x1 = i ? 112 : 0;
      gdouble x2 = i ? W   : 112;
      gdouble y1 = i == 2 ? 96 : 0;
      gdouble y2 = i == 1 ? 96 : H;

      cairo_save (cr);
      cairo_translate (cr, i ? apart : - apart, i == 2 ? apart : - apart * (i == 1));
      cairo_rectangle (cr, x1, y1, x2 - x1, y2 - y1);
      cairo_clip (cr);
      draw_photo (cr, PHOTO_PLAIN);
      cairo_restore (cr);
    }

  if (apart <= 0.0)
    {
      cairo_move_to (cr, 112, 0);
      cairo_line_to (cr, 112, H * u);
      if (v > 0.0)
        {
          cairo_move_to (cr, 112, 96);
          cairo_line_to (cr, mix (112, W, v), 96);
        }
      cairo_set_source_rgb (cr, 0.15, 0.55, 1.0);
      cairo_set_line_width (cr, 2);
      cairo_stroke (cr);
    }

  if (t < 0.34)
    pointer (cr, 112, 120 * u, TRUE);
  else
    pointer (cr, mix (112, 226, v), 96, t < 0.60);
}


/*  looking and measuring  */

static void
demo_measure (cairo_t *cr,
              gdouble  t,
              gint     kind)
{
  gdouble u     = part (t, 0.12, 0.66);
  gdouble x     = mix (36, 196, u);
  gdouble y     = mix (108, 40, u);
  gdouble angle = atan2 (108 - y, x - 36);
  gchar  *text;

  draw_photo (cr, PHOTO_EMPTY);

  cairo_move_to (cr, 36, 108);
  cairo_line_to (cr, x, y);
  cairo_move_to (cr, 36, 108);
  cairo_line_to (cr, 80, 108);
  outline (cr);

  if (u > 0.05)
    {
      cairo_arc_negative (cr, 36, 108, 30, 0, - angle);
      outline (cr);

      text = g_strdup_printf ("%d px   %.0f\302\260",
                              (gint) (hypot (x - 36, 108 - y) * 5),
                              angle * 180 / G_PI);
      cairo_rectangle (cr, 128, 104, 98, 22);
      cairo_set_source_rgba (cr, 0.1, 0.1, 0.1, 0.8);
      cairo_fill (cr);
      cairo_select_font_face (cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                              CAIRO_FONT_WEIGHT_NORMAL);
      cairo_set_font_size (cr, 12);
      cairo_move_to (cr, 137, 119.5);
      cairo_set_source_rgb (cr, 1, 1, 1);
      cairo_show_text (cr, text);
      g_free (text);
    }

  pointer (cr, x, y, t > 0.10 && t < 0.70);
}

static void
demo_note (cairo_t *cr,
           gdouble  t,
           gint     kind)
{
  gdouble x    = mix (60, 150, part (t, 0.08, 0.34));
  gdouble y    = mix (118, 34, part (t, 0.08, 0.34));
  gdouble open = part (t, 0.42, 0.52);

  draw_photo (cr, PHOTO_EMPTY);

  if (open > 0.0)
    {
      cairo_rectangle (cr, 150, 34, 74 * open, 62 * open);
      cairo_set_source_rgb (cr, 1.0, 0.90, 0.45);
      cairo_fill_preserve (cr);
      cairo_set_source_rgb (cr, 0.72, 0.58, 0.15);
      cairo_set_line_width (cr, 1.2);
      cairo_stroke (cr);

      for (gint i = 0; i < 4; i++)
        {
          gdouble w = (i == 3 ? 30 : 58) * part (t, 0.52 + i * 0.07, 0.59 + i * 0.07);

          cairo_rectangle (cr, 158, 46 + 12 * i, w, 2.6);
        }
      cairo_set_source_rgb (cr, 0.35, 0.30, 0.15);
      cairo_fill (cr);
    }

  pointer (cr, x, y, t > 0.38 && t < 0.48);
}

static void
demo_count (cairo_t *cr,
            gdouble  t,
            gint     kind)
{
  static const gdouble places[4][2] = { { 60, 128 }, { 84, 34 },
                                        { BX, BY }, { 208, 72 } };
  gdouble at = 3.0 * CLAMP ((t - 0.06) / 0.66, 0.0, 1.0);
  gint    n  = MIN (floor (at), 2);
  gdouble f  = part (at - n, 0.0, 0.75);

  draw_photo (cr, PHOTO_MORE);

  cairo_select_font_face (cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                          CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size (cr, 13);

  for (gint i = 1; i <= 3; i++)
    if (at >= i - 0.2)
      {
        gchar text[2] = { '0' + i, 0 };

        cairo_new_path (cr);
        cairo_arc (cr, places[i][0], places[i][1], 10, 0, 2 * G_PI);
        cairo_set_source_rgb (cr, 0.15, 0.50, 0.92);
        cairo_fill_preserve (cr);
        cairo_set_source_rgb (cr, 1, 1, 1);
        cairo_set_line_width (cr, 1.6);
        cairo_stroke (cr);
        cairo_move_to (cr, places[i][0] - 4.2, places[i][1] + 4.8);
        cairo_show_text (cr, text);
      }

  pointer (cr,
           mix (places[n][0], places[n + 1][0], f) + 4,
           mix (places[n][1], places[n + 1][1], f) + 4,
           f >= 1.0 && t < 0.74);
}

static void
demo_view (cairo_t *cr,
           gdouble  t,
           gint     zoom)
{
  gdouble u = zoom ? part (t, 0.38, 0.56) + part (t, 0.62, 0.80)
                   : part (t, 0.12, 0.44) - part (t, 0.52, 0.82);

  cairo_save (cr);

  if (zoom)
    {
      cairo_translate (cr, BX, BY + 6);
      cairo_scale (cr, 1.0 + 0.6 * u, 1.0 + 0.6 * u);
      cairo_translate (cr, - BX, - BY - 6);
    }
  else
    {
      /*  the image is larger than its window  */
      cairo_translate (cr, -24 - 70 * u, -14 - 22 * u);
      cairo_scale (cr, 1.45, 1.45);
    }
  draw_photo (cr, PHOTO_PLAIN);
  cairo_restore (cr);

  if (zoom)
    {
      gdouble x = mix (70, BX, part (t, 0.06, 0.32));
      gdouble y = mix (110, BY + 6, part (t, 0.06, 0.32));

      cairo_move_to (cr, x + 9, y + 9);
      cairo_line_to (cr, x + 20, y + 20);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      cairo_set_line_width (cr, 6);
      cairo_set_source_rgb (cr, 1, 1, 1);
      cairo_stroke_preserve (cr);
      cairo_set_line_width (cr, 3.6);
      cairo_set_source_rgb (cr, 0.15, 0.15, 0.15);
      cairo_stroke (cr);
      ring (cr, x, y, 12);
      cairo_move_to (cr, x - 5, y);
      cairo_line_to (cr, x + 5, y);
      cairo_move_to (cr, x, y - 5);
      cairo_line_to (cr, x, y + 5);
      outline (cr);
    }
  else
    {
      pointer (cr, 160 - 70 * u, 74 - 22 * u, t > 0.10 && t < 0.84);
    }
}

static void
demo_move (cairo_t *cr,
           gdouble  t,
           gint     kind)
{
  gdouble u = part (t, 0.18, 0.66);
  gdouble x = mix (BX, 70, u);
  gdouble y = mix (BY, 40, u);

  draw_photo (cr, PHOTO_EMPTY);
  draw_balloon (cr, x, y, BR, FALSE);

  cairo_rectangle (cr, x - BR - 3, y - BR - 3, 2 * BR + 6, BR * 2.85 + 6);
  cairo_set_source_rgb (cr, 1.0, 0.87, 0.15);
  cairo_set_line_width (cr, 1.2);
  cairo_set_dash (cr, (const gdouble[]) { 5, 4 }, 2, 0);
  cairo_stroke (cr);
  cairo_set_dash (cr, NULL, 0, 0);

  pointer (cr, x, y + 4, t > 0.15 && t < 0.70);
}

static void
demo_align (cairo_t *cr,
            gdouble  t,
            gint     kind)
{
  static const gdouble boxes[3][3] = { { 90, 20, 84 }, { 38, 56, 58 },
                                       { 128, 92, 72 } };
  static const gdouble colors[3][3] = { { 0.15, 0.50, 0.92 },
                                        { 0.96, 0.62, 0.15 },
                                        { 0.88, 0.26, 0.38 } };
  gdouble u = part (t, 0.35, 0.62);

  paper (cr);

  for (gint i = 0; i < 3; i++)
    {
      cairo_rectangle (cr, mix (boxes[i][0], 38, u), boxes[i][1], boxes[i][2], 26);
      cairo_set_source_rgb (cr, colors[i][0], colors[i][1], colors[i][2]);
      cairo_fill (cr);
    }

  cairo_move_to (cr, 38, 6);
  cairo_line_to (cr, 38, H - 6);
  cairo_set_source_rgba (cr, 0.85, 0.10, 0.70, part (t, 0.15, 0.30));
  cairo_set_line_width (cr, 1.4);
  cairo_stroke (cr);
}


/*  transformations  */

enum
{
  TRANSFORM_ROTATE,
  TRANSFORM_SCALE,
  TRANSFORM_SHEAR,
  TRANSFORM_FLIP,
  TRANSFORM_FREE,
  TRANSFORM_HANDLES,
  TRANSFORM_PERSPECTIVE,
  TRANSFORM_3D,
  TRANSFORM_CAGE,
  TRANSFORM_BEND,
  TRANSFORM_WARP
};

static void
demo_transform (cairo_t *cr,
                gdouble  t,
                gint     kind)
{
  const gdouble  u = part (t, 0.14, 0.44);
  const gdouble  v = part (t, 0.50, 0.78);
  cairo_matrix_t matrix;
  gdouble        x, y;

  cairo_set_source_rgb (cr, 0.25, 0.25, 0.25);
  cairo_paint (cr);

  switch (kind)
    {
    case TRANSFORM_PERSPECTIVE:
    case TRANSFORM_3D:
      cairo_save (cr);
      cairo_translate (cr, W / 2, H / 2);
      cairo_scale (cr, 0.8, 0.8);
      cairo_translate (cr, - W / 2, - H / 2);

      if (kind == TRANSFORM_PERSPECTIVE)
        {
          gdouble f = 0.42 * u * W / 2;

          paint_surface (cr, warp (photo_new (PHOTO_PLAIN),
                                   WARP_PERSPECTIVE, u, 0, 0, 0, 0));
          cairo_move_to (cr, f, 0);
          cairo_line_to (cr, W - f, 0);
          cairo_line_to (cr, W, H);
          cairo_line_to (cr, 0, H);
          cairo_close_path (cr);
          outline (cr);
          handle (cr, f, 0);
          handle (cr, W - f, 0);
          handle (cr, 0, H);
          handle (cr, W, H);
          pointer (cr, W - f, 0, t > 0.12 && t < 0.48);
        }
      else
        {
          gdouble angle = 0.9 * sin (t * 2 * G_PI);

          paint_surface (cr, warp (photo_new (PHOTO_PLAIN),
                                   WARP_TURN, angle, 0, 0, 0, 0));
          pointer (cr, W / 2 + 70 * sin (t * 2 * G_PI), H / 2, TRUE);
        }
      cairo_restore (cr);
      return;

    case TRANSFORM_CAGE:
    case TRANSFORM_BEND:
    case TRANSFORM_WARP:
      {
        cairo_surface_t *balloon = photo_new (PHOTO_CUT);

        draw_photo (cr, PHOTO_EMPTY);

        if (kind == TRANSFORM_WARP)
          {
            x = mix (BX - BR, BX - BR - 26, u);
            y = BY;
            balloon = warp (balloon, WARP_PUSH, u > 0 ? 1.0 : 0.0,
                            BX - BR + 4, BY, x + 4, BY);

            if (v > 0.0)
              {
                x = mix (BX + BR, BX + BR + 24, v);
                y = BY - 6;
                balloon = warp (balloon, WARP_PUSH, 1.0,
                                BX + BR - 4, y, x - 4, y);
              }
            paint_surface (cr, balloon);
            ring (cr, x, y, 14);
            return;
          }

        if (kind == TRANSFORM_CAGE)
          {
            const gdouble w  = 34;
            const gdouble w2 = w * (1.0 + 0.7 * u);

            paint_surface (cr, warp (balloon, WARP_CAGE, u, 0, 0, 0, 0));
            cairo_move_to (cr, BX - w, 18);
            cairo_line_to (cr, BX + w, 18);
            cairo_line_to (cr, BX + w2, 64);
            cairo_line_to (cr, BX + w, 112);
            cairo_line_to (cr, BX - w, 112);
            cairo_line_to (cr, BX - w2, 64);
            cairo_close_path (cr);
            outline (cr);
            handle (cr, BX - w, 18);
            handle (cr, BX + w, 18);
            handle (cr, BX + w, 112);
            handle (cr, BX - w, 112);
            handle (cr, BX - w2, 64);
            handle (cr, BX + w2, 64);
            pointer (cr, BX + w2, 64, t > 0.12 && t < 0.48);
          }
        else
          {
            gdouble bend = -1.6 * u + 1.6 * v;

            paint_surface (cr, warp (balloon, WARP_BEND, bend, 0, 0, 0, 0));
            handle (cr, BX, 98);
            handle (cr, BX + bend * 9, 64);
            x = BX + bend * SQR ((H - 30) / 40.0) * 3.0;
            handle (cr, x, 30);
            pointer (cr, x, 30, t > 0.12 && t < 0.80);
          }
      }
      return;
    }

  cairo_matrix_init_translate (&matrix, W / 2, H / 2);

  switch (kind)
    {
    case TRANSFORM_ROTATE:
      cairo_matrix_rotate (&matrix, 0.5 * u - 0.75 * v);
      break;

    case TRANSFORM_SCALE:
      cairo_matrix_scale (&matrix, 1.0 - 0.45 * u + 0.75 * v, 1.0 - 0.45 * u + 0.75 * v);
      break;

    case TRANSFORM_SHEAR:
      {
        cairo_matrix_t shear;

        cairo_matrix_init (&shear, 1, 0, 0.5 * u - 0.85 * v, 1, 0, 0);
        cairo_matrix_multiply (&matrix, &shear, &matrix);
      }
      break;

    case TRANSFORM_FLIP:
      x = cos (G_PI * part (t, 0.28, 0.44)) * cos (G_PI * part (t, 0.62, 0.78));
      cairo_matrix_scale (&matrix, ABS (x) < 0.02 ? 0.02 : x, 1);
      break;

    case TRANSFORM_FREE:
      cairo_matrix_rotate (&matrix, -0.35 * v);
      cairo_matrix_scale (&matrix, 1.0 - 0.30 * u, 1.0 - 0.30 * u);
      break;

    case TRANSFORM_HANDLES:
      cairo_matrix_translate (&matrix, -72, 40);
      cairo_matrix_rotate (&matrix, -0.4 * u);
      cairo_matrix_scale (&matrix, 1.0 - 0.25 * v, 1.0 - 0.25 * v);
      cairo_matrix_translate (&matrix, 72, -40);
      break;
    }

  cairo_matrix_scale (&matrix, 0.62, 0.62);
  cairo_matrix_translate (&matrix, - W / 2, - H / 2);

  cairo_save (cr);
  cairo_transform (cr, &matrix);
  cairo_rectangle (cr, 0, 0, W, H);
  cairo_clip (cr);
  draw_photo (cr, PHOTO_PLAIN);
  cairo_restore (cr);

  if (kind == TRANSFORM_FLIP)
    {
      pointer (cr, 150, 80, (t > 0.24 && t < 0.32) || (t > 0.58 && t < 0.66));
      return;
    }

  for (gint i = 0; i < 4; i++)
    {
      x = (i == 1 || i == 2) ? W : 0;
      y = i >= 2 ? H : 0;
      cairo_matrix_transform_point (&matrix, &x, &y);
      cairo_line_to (cr, x, y);
    }
  cairo_close_path (cr);
  outline (cr);

  for (gint i = 0; i < 4; i++)
    {
      x = (i == 1 || i == 2) ? W : 0;
      y = i >= 2 ? H : 0;

      if (kind == TRANSFORM_HANDLES)
        {
          if (i == 3)
            continue;
          x = i == 0 ? 4 : i == 1 ? 200 : 120;
          y = i == 0 ? 132 : i == 1 ? 36 : 20;
        }
      cairo_matrix_transform_point (&matrix, &x, &y);
      handle (cr, x, y);
    }

  x = kind == TRANSFORM_HANDLES ? 200 : W;
  y = kind == TRANSFORM_HANDLES ? 36  : kind == TRANSFORM_SHEAR ? 0 : H;
  cairo_matrix_transform_point (&matrix, &x, &y);
  pointer (cr, x, y, (t > 0.12 && t < 0.47) || (t > 0.48 && t < 0.80));
}


/*  tools which open a dialog  */

enum
{
  DIALOG_OFFSET,
  DIALOG_CURVES,
  DIALOG_LEVELS,
  DIALOG_CONTRAST,
  DIALOG_THRESHOLD,
  DIALOG_FILTER
};

static void
demo_dialog (cairo_t *cr,
             gdouble  t,
             gint     kind)
{
  gdouble          u       = part (t, 0.15, 0.48);
  cairo_surface_t *surface = photo_new (PHOTO_PLAIN);

  switch (kind)
    {
    case DIALOG_OFFSET:
      surface = warp (surface, WARP_OFFSET, u, 0, 0, 0, 0);
      break;

    case DIALOG_CURVES:
      filter (surface, FILTER_CONTRAST, 0.8 * u);
      break;

    case DIALOG_LEVELS:
    case DIALOG_CONTRAST:
      filter (surface, FILTER_FLAT, 1.0 - u);
      break;

    case DIALOG_THRESHOLD:
      filter (surface, FILTER_THRESHOLD, u);
      break;

    case DIALOG_FILTER:
      if (u > 0.05)
        surface = coarse (surface, 1 + 7 * u, CAIRO_FILTER_NEAREST);
      break;
    }

  paint_surface (cr, surface);

  /*  a curve, or a slider  */
  if (kind == DIALOG_CURVES)
    {
      cairo_rectangle (cr, 12, 62, 62, 62);
      cairo_set_source_rgba (cr, 0.15, 0.15, 0.15, 0.85);
      cairo_fill (cr);
      cairo_move_to (cr, 12, 124);
      cairo_curve_to (cr, 12 + 20 + 10 * u, 124 - 20 + 18 * u,
                      74 - 20 - 10 * u, 62 + 20 - 18 * u, 74, 62);
      cairo_set_source_rgb (cr, 1, 1, 1);
      cairo_set_line_width (cr, 2);
      cairo_stroke (cr);
      pointer (cr, 56 - 3 * u, 80 - 8 * u, t > 0.12 && t < 0.52);
    }
  else
    {
      gdouble x = mix (40, 172, u);

      cairo_rectangle (cr, 26, 106, W - 52, 20);
      cairo_set_source_rgba (cr, 0.15, 0.15, 0.15, 0.85);
      cairo_fill (cr);
      cairo_rectangle (cr, 36, 114.5, W - 72, 3);
      cairo_set_source_rgb (cr, 0.5, 0.5, 0.5);
      cairo_fill (cr);
      cairo_arc (cr, x, 116, 5.5, 0, 2 * G_PI);
      cairo_set_source_rgb (cr, 0.25, 0.60, 1.0);
      cairo_fill (cr);
      pointer (cr, x, 117, t > 0.12 && t < 0.52);
    }
}


static const Demo demos[] =
{
  { "gimp-adjustment-brush-tool",    demo_change,    CHANGE_ADJUST             },
  { "gimp-airbrush-tool",            demo_paint,     PAINT_AIRBRUSH            },
  { "gimp-align-tool",               demo_align,     0                         },
  { "gimp-art-history-tool",         demo_change,    CHANGE_ART                },
  { "gimp-artboard-tool",            demo_artboard,  0                         },
  { "gimp-background-eraser-tool",   demo_change,    CHANGE_ERASE_BACKGROUND   },
  { "gimp-brightness-contrast-tool", demo_dialog,    DIALOG_CONTRAST           },
  { "gimp-bucket-fill-tool",         demo_click,     CLICK_FILL                },
  { "gimp-by-color-select-tool",     demo_select,    SELECT_COLOR              },
  { "gimp-cage-tool",                demo_transform, TRANSFORM_CAGE            },
  { "gimp-clone-tool",               demo_repair,    REPAIR_CLONE              },
  { "gimp-color-picker-tool",        demo_click,     CLICK_PICK                },
  { "gimp-color-replace-tool",       demo_change,    CHANGE_REPLACE            },
  { "gimp-column-select-tool",       demo_select,    SELECT_COLUMN             },
  { "gimp-content-move-tool",        demo_repair,    REPAIR_MOVE               },
  { "gimp-convolve-tool",            demo_change,    CHANGE_BLUR               },
  { "gimp-count-tool",               demo_count,     0                         },
  { "gimp-crop-tool",                demo_crop,      FALSE                     },
  { "gimp-curvature-pen-tool",       demo_path,      PATH_CURVATURE            },
  { "gimp-curves-tool",              demo_dialog,    DIALOG_CURVES             },
  { "gimp-dodge-burn-tool",          demo_change,    CHANGE_DODGE              },
  { "gimp-ellipse-select-tool",      demo_select,    SELECT_ELLIPSE            },
  { "gimp-eraser-tool",              demo_change,    CHANGE_ERASE              },
  { "gimp-flip-tool",                demo_transform, TRANSFORM_FLIP            },
  { "gimp-foreground-select-tool",   demo_select,    SELECT_FOREGROUND         },
  { "gimp-frame-tool",               demo_frame,     0                         },
  { "gimp-free-select-tool",         demo_select,    SELECT_FREE               },
  { "gimp-freeform-pen-tool",        demo_path,      PATH_HAND                 },
  { "gimp-fuzzy-select-tool",        demo_select,    SELECT_WAND               },
  { "gimp-gegl-tool",                demo_dialog,    DIALOG_FILTER             },
  { "gimp-gradient-tool",            demo_gradient,  0                         },
  { "gimp-hand-tool",                demo_view,      FALSE                     },
  { "gimp-handle-transform-tool",    demo_transform, TRANSFORM_HANDLES         },
  { "gimp-heal-tool",                demo_repair,    REPAIR_HEAL               },
  { "gimp-history-brush-tool",       demo_change,    CHANGE_HISTORY            },
  { "gimp-ink-tool",                 demo_paint,     PAINT_INK                 },
  { "gimp-iscissors-tool",           demo_select,    SELECT_EDGES              },
  { "gimp-levels-tool",              demo_dialog,    DIALOG_LEVELS             },
  { "gimp-magic-eraser-tool",        demo_click,     CLICK_ERASE               },
  { "gimp-measure-tool",             demo_measure,   0                         },
  { "gimp-mixer-brush-tool",         demo_paint,     PAINT_MIXER               },
  { "gimp-move-tool",                demo_move,      0                         },
  { "gimp-mypaint-brush-tool",       demo_paint,     PAINT_MYPAINT             },
  { "gimp-n-point-deformation-tool", demo_transform, TRANSFORM_BEND            },
  { "gimp-note-tool",                demo_note,      0                         },
  { "gimp-object-select-tool",       demo_select,    SELECT_OBJECT             },
  { "gimp-offset-tool",              demo_dialog,    DIALOG_OFFSET             },
  { "gimp-operation-tool",           demo_dialog,    DIALOG_FILTER             },
  { "gimp-paint-select-tool",        demo_select,    SELECT_QUICK              },
  { "gimp-paintbrush-tool",          demo_paint,     PAINT_BRUSH               },
  { "gimp-patch-tool",               demo_repair,    REPAIR_PATCH              },
  { "gimp-path-tool",                demo_path,      PATH_PEN                  },
  { "gimp-pencil-tool",              demo_paint,     PAINT_PENCIL              },
  { "gimp-perspective-clone-tool",   demo_repair,    REPAIR_CLONE_PERSPECTIVE  },
  { "gimp-perspective-crop-tool",    demo_crop,      TRUE                      },
  { "gimp-perspective-tool",         demo_transform, TRANSFORM_PERSPECTIVE     },
  { "gimp-rect-select-tool",         demo_select,    SELECT_RECTANGLE          },
  { "gimp-red-eye-tool",             demo_red_eye,   0                         },
  { "gimp-remove-tool",              demo_repair,    REPAIR_REMOVE             },
  { "gimp-rotate-tool",              demo_transform, TRANSFORM_ROTATE          },
  { "gimp-row-select-tool",          demo_select,    SELECT_ROW                },
  { "gimp-scale-tool",               demo_transform, TRANSFORM_SCALE           },
  { "gimp-seamless-clone-tool",      demo_repair,    REPAIR_PASTE              },
  { "gimp-shape-tool",               demo_shape,     0                         },
  { "gimp-shear-tool",               demo_transform, TRANSFORM_SHEAR           },
  { "gimp-slice-tool",               demo_slice,     0                         },
  { "gimp-smudge-tool",              demo_smudge,    0                         },
  { "gimp-sponge-tool",              demo_change,    CHANGE_SPONGE             },
  { "gimp-spot-heal-tool",           demo_repair,    REPAIR_SPOT               },
  { "gimp-text-mask-tool",           demo_text,      TEXT_MASK                 },
  { "gimp-text-tool",                demo_text,      0                         },
  { "gimp-threshold-tool",           demo_dialog,    DIALOG_THRESHOLD          },
  { "gimp-transform-3d-tool",        demo_transform, TRANSFORM_3D              },
  { "gimp-unified-transform-tool",   demo_transform, TRANSFORM_FREE            },
  { "gimp-vertical-text-mask-tool",  demo_text,      TEXT_VERTICAL | TEXT_MASK },
  { "gimp-vertical-text-tool",       demo_text,      TEXT_VERTICAL             },
  { "gimp-warp-tool",                demo_transform, TRANSFORM_WARP            },
  { "gimp-zoom-tool",                demo_view,      TRUE                      }
};

static const Demo *
find_demo (const gchar *tool_name)
{
  for (gint i = 0; i < G_N_ELEMENTS (demos); i++)
    if (! g_strcmp0 (tool_name, demos[i].tool_name))
      return &demos[i];

  return NULL;
}


/*  the widget: a box which is empty until the pointer has stayed long enough  */

typedef struct
{
  const gchar *tool_name;
  GtkWidget   *box;
  GtkWidget   *area;
  guint        hold_id;
  gint64       start;
} Player;

static gboolean
player_tick (GtkWidget     *area,
             GdkFrameClock *clock,
             gpointer       data)
{
  gtk_widget_queue_draw (area);

  return G_SOURCE_CONTINUE;
}

static gboolean
player_draw (GtkWidget *area,
             cairo_t   *cr,
             Player    *player)
{
  gboolean animate = TRUE;
  gint64   now     = gdk_frame_clock_get_frame_time (gtk_widget_get_frame_clock (area));
  gdouble  time    = 0.9;

  g_object_get (gtk_widget_get_settings (area),
                "gtk-enable-animations", &animate,
                NULL);

  if (! player->start)
    player->start = now;

  /*  one picture says something too  */
  if (animate)
    time = fmod ((now - player->start) / (G_USEC_PER_SEC * DURATION), 1.0);

  gimp_tool_demo_draw (player->tool_name, cr, time);

  return TRUE;
}

/*  Tooltips are placed when they appear, but this one has grown. Move it if it
 *  leaves the screen, next to the pointer: below the pointer it would disappear.
 */
static void
keep_on_screen (GtkWidget *window)
{
  GdkWindow      *gdk_window = gtk_widget_get_window (window);
  GdkDisplay     *display    = gtk_widget_get_display (window);
  GdkMonitor     *monitor;
  GdkRectangle    area;
  GtkRequisition  size;
  gint            x, y;
  gint            pointer_x, pointer_y;

  if (! gdk_window)
    return;

  gdk_window_get_origin (gdk_window, &x, &y);
  gtk_widget_get_preferred_size (window, NULL, &size);
  gdk_device_get_position (gdk_seat_get_pointer (gdk_display_get_default_seat (display)),
                           NULL, &pointer_x, &pointer_y);
  monitor = gdk_display_get_monitor_at_point (display, pointer_x, pointer_y);
  gdk_monitor_get_workarea (monitor, &area);

  if (y + size.height <= area.y + area.height)
    return;

  y = MAX (area.y, area.y + area.height - size.height);
  x = pointer_x + 28;

  if (x + size.width > area.x + area.width)
    x = MAX (area.x, pointer_x - 28 - size.width);

  gtk_window_move (GTK_WINDOW (window), x, y);
}

static gboolean
player_show (gpointer data)
{
  Player    *player = data;
  GtkWidget *window;

  player->hold_id = 0;
  player->start   = 0;

  gtk_widget_show (player->area);

  window = gtk_widget_get_toplevel (player->box);
  if (GTK_IS_WINDOW (window))
    keep_on_screen (window);

  return G_SOURCE_REMOVE;
}

static void
player_map (GtkWidget *box,
            Player    *player)
{
  if (! player->hold_id && ! gtk_widget_get_visible (player->area))
    player->hold_id = g_timeout_add (HOLD_TIME, player_show, player);
}

static void
player_unmap (GtkWidget *box,
              Player    *player)
{
  g_clear_handle_id (&player->hold_id, g_source_remove);
  gtk_widget_hide (player->area);
}

static void
player_free (Player *player)
{
  g_clear_handle_id (&player->hold_id, g_source_remove);
  g_free (player);
}


/*  public functions  */

/**
 * gimp_tool_demo_new:
 * @tool_name: the name of a tool, such as "gimp-crop-tool"
 *
 * To be put into a tooltip. It takes no space at first. When the tooltip has been
 * visible for a moment, an animation of what the tool does appears.
 *
 * Returns: (nullable): a new widget, or %NULL if there is no animation.
 **/
GtkWidget *
gimp_tool_demo_new (const gchar *tool_name)
{
  const Demo *demo = find_demo (tool_name);
  Player     *player;

  if (! demo)
    return NULL;

  player = g_new0 (Player, 1);

  player->tool_name = demo->tool_name;
  player->box       = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  player->area      = gtk_drawing_area_new ();

  gtk_widget_set_size_request (player->area,
                               GIMP_TOOL_DEMO_WIDTH, GIMP_TOOL_DEMO_HEIGHT);
  gtk_widget_set_halign (player->area, GTK_ALIGN_START);
  gtk_widget_set_margin_top (player->area, 6);
  gtk_widget_set_margin_bottom (player->area, 4);
  gtk_box_pack_start (GTK_BOX (player->box), player->area, FALSE, FALSE, 0);

  gtk_widget_add_tick_callback (player->area, player_tick, NULL, NULL);

  g_signal_connect (player->area, "draw",
                    G_CALLBACK (player_draw),
                    player);
  g_signal_connect (player->box, "map",
                    G_CALLBACK (player_map),
                    player);
  g_signal_connect (player->box, "unmap",
                    G_CALLBACK (player_unmap),
                    player);
  g_object_set_data_full (G_OBJECT (player->box), "gimp-tool-demo", player,
                          (GDestroyNotify) player_free);

  gtk_widget_show (player->box);

  return player->box;
}

gboolean
gimp_tool_demo_exists (const gchar *tool_name)
{
  return find_demo (tool_name) != NULL;
}

/**
 * gimp_tool_demo_draw:
 * @tool_name: the name of a tool
 * @cr:        where to draw %GIMP_TOOL_DEMO_WIDTH x %GIMP_TOOL_DEMO_HEIGHT pixels
 * @time:      from 0.0 for the start to 1.0 for the end
 **/
void
gimp_tool_demo_draw (const gchar *tool_name,
                     cairo_t     *cr,
                     gdouble      time)
{
  const Demo *demo = find_demo (tool_name);
  gdouble     fade;

  g_return_if_fail (demo != NULL);

  cairo_save (cr);

  /*  round corners  */
  cairo_new_path (cr);
  cairo_arc (cr, W - 5, 5,     5, -0.5 * G_PI, 0);
  cairo_arc (cr, W - 5, H - 5, 5, 0,           0.5 * G_PI);
  cairo_arc (cr, 5,     H - 5, 5, 0.5 * G_PI,  G_PI);
  cairo_arc (cr, 5,     5,     5, G_PI,        1.5 * G_PI);
  cairo_close_path (cr);
  cairo_clip (cr);

  cairo_save (cr);
  demo->draw (cr, CLAMP (time, 0.0, 1.0), demo->kind);
  cairo_restore (cr);

  /*  softly back to the start  */
  fade = MAX (part (time, 0.95, 1.0), 1.0 - part (time, 0.0, 0.05));
  cairo_set_source_rgba (cr, 0.25, 0.25, 0.25, fade);
  cairo_paint (cr);

  cairo_restore (cr);
}
