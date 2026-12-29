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

/* gimpimage-petals.c — Rose petals, hearts, confetti and light over a photo.
 *
 * exports: see gimpimage-petals.h
 * used_by: app/display/gimpeasypetals.c
 * related: app/core/gimpimage-faces.c — faces stay free
 * rules:   One layer for each kind. Near things are large and blurred, like in a
 *          photo with a wide open lens.
 */

#include "config.h"

#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "text/gimptextlayer.h"

#include "gegl/gimp-babl.h"

#include "gimpdrawable.h"
#include "gimpimage.h"
#include "gimpimage-faces.h"
#include "gimpimage-petals.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayer-new.h"

#include "gimp-intl.h"


#define KIND_KEY  "gimp-petals-kind"
#define MAX_FACES 64
#define SOFT_SIZE 300.0  /*  what is out of focus is drawn small, then enlarged  */


typedef struct
{
  gdouble x, y, rx, ry;
} Face;

typedef struct
{
  GRand   *rand;
  gdouble  width, height;
  gdouble  unit;               /*  the smaller side  */
  Face     faces[MAX_FACES];
  gint     n_faces;
} Scene;

typedef struct
{
  gint    n_sharp;
  gdouble sharp_min, sharp_max;    /*  sizes, parts of the unit  */
  gint    n_soft;
  gdouble soft_min, soft_max;
  gdouble middle;                  /*  how many are in the middle of it  */
} Amount;

static const Amount amounts[GIMP_PETALS_N_KINDS] =
{
  { 46,  0.018, 0.048,  9, 0.09,  0.17, 0.30 },
  { 34,  0.016, 0.050, 10, 0.07,  0.14, 0.30 },
  { 150, 0.008, 0.020, 14, 0.03,  0.06, 0.45 },
  { 60,  0.012, 0.060,  0, 0.0,   0.0,  0.35 },
  { 22,  0.030, 0.085, 16, 0.10,  0.20, 0.12 },
  { 0,   0.0,   0.0,    0, 0.0,   0.0,  0.0  },
  { 30,  0.016, 0.085,  4, 0.10,  0.16, 0.30 },
  { 260, 0.003, 0.011, 26, 0.02,  0.05, 0.60 }
};

static const gdouble rose_colors[][3] =
{
  { 0.98, 0.80, 0.83 }, { 0.95, 0.66, 0.72 }, { 0.99, 0.90, 0.90 },
  { 0.90, 0.52, 0.60 }, { 1.00, 0.95, 0.92 }
};

static const gdouble heart_colors[][3] =
{
  { 0.93, 0.36, 0.45 }, { 0.98, 0.62, 0.68 }, { 1.00, 0.86, 0.88 },
  { 0.84, 0.22, 0.34 }
};

static const gdouble confetti_colors[][3] =
{
  { 0.88, 0.71, 0.40 }, { 0.97, 0.91, 0.78 }, { 0.93, 0.68, 0.70 },
  { 1.00, 1.00, 1.00 }, { 0.80, 0.58, 0.32 }
};

static const gdouble light_colors[][3] =
{
  { 1.00, 0.84, 0.56 }, { 1.00, 0.92, 0.76 }, { 1.00, 0.74, 0.55 },
  { 1.00, 0.80, 0.78 }
};


/*  private functions  */

static const gdouble *
pick_color (Scene         *scene,
            const gdouble  colors[][3],
            gint           n_colors)
{
  return colors[g_rand_int_range (scene->rand, 0, n_colors)];
}

/*  starts at its lower end, @size is its length  */
static void
draw_petal (cairo_t       *cr,
            Scene         *scene,
            gdouble        size,
            gdouble        alpha)
{
  const gdouble   *color = pick_color (scene, rose_colors,
                                       G_N_ELEMENTS (rose_colors));
  gdouble          wide  = g_rand_double_range (scene->rand, 0.30, 0.52);
  gdouble          bend  = g_rand_double_range (scene->rand, -0.22, 0.22);
  cairo_pattern_t *pattern;

  cairo_scale (cr, size, size);
  cairo_translate (cr, 0.0, 0.5);

  cairo_move_to (cr, 0.0, 0.0);
  cairo_curve_to (cr, - wide * 0.7, -0.10, - wide * 1.35 + bend, -0.72,
                  -0.10 + bend, -0.98);
  /*  the small notch  */
  cairo_curve_to (cr, -0.04 + bend, -1.0, -0.02 + bend, -0.93,
                  0.02 + bend, -0.93);
  cairo_curve_to (cr, 0.06 + bend, -0.93, 0.08 + bend, -1.0,
                  0.14 + bend, -0.96);
  cairo_curve_to (cr, wide * 1.35 + bend, -0.66, wide * 0.7, -0.08, 0.0, 0.0);

  pattern = cairo_pattern_create_linear (- wide, -0.9, wide, -0.1);
  cairo_pattern_add_color_stop_rgba (pattern, 0.0,
                                     MIN (1.0, color[0] * 1.06),
                                     MIN (1.0, color[1] * 1.10),
                                     MIN (1.0, color[2] * 1.09), alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.55,
                                     color[0], color[1], color[2], alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 1.0,
                                     color[0] * 0.80, color[1] * 0.68,
                                     color[2] * 0.70, alpha);
  cairo_set_source (cr, pattern);
  cairo_fill_preserve (cr);
  cairo_pattern_destroy (pattern);

  /*  its curled side  */
  cairo_save (cr);
  cairo_clip (cr);
  cairo_move_to (cr, 0.0, 0.0);
  cairo_curve_to (cr, wide * 0.2, -0.4, wide * 0.2 + bend, -0.7,
                  0.14 + bend, -1.0);
  cairo_line_to (cr, 1.0, -1.0);
  cairo_line_to (cr, 1.0, 0.0);
  cairo_close_path (cr);
  cairo_set_source_rgba (cr, color[0] * 0.72, color[1] * 0.55, color[2] * 0.58,
                         0.28 * alpha);
  cairo_fill (cr);
  cairo_restore (cr);
}

static void
draw_heart (cairo_t *cr,
            Scene   *scene,
            gdouble  size,
            gdouble  alpha)
{
  const gdouble   *color = pick_color (scene, heart_colors,
                                       G_N_ELEMENTS (heart_colors));
  cairo_pattern_t *pattern;

  cairo_scale (cr, size, size);

  cairo_move_to (cr, 0.0, 0.46);
  cairo_curve_to (cr, -0.20, 0.27, -0.50, 0.08, -0.50, -0.17);
  cairo_curve_to (cr, -0.50, -0.50, -0.12, -0.52, 0.0, -0.24);
  cairo_curve_to (cr, 0.12, -0.52, 0.50, -0.50, 0.50, -0.17);
  cairo_curve_to (cr, 0.50, 0.08, 0.20, 0.27, 0.0, 0.46);
  cairo_close_path (cr);

  pattern = cairo_pattern_create_radial (-0.2, -0.25, 0.02, 0.0, 0.0, 0.75);
  cairo_pattern_add_color_stop_rgba (pattern, 0.0,
                                     (1.0 + color[0]) / 2.0,
                                     (1.0 + color[1]) / 2.0,
                                     (1.0 + color[2]) / 2.0, 0.95 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.45,
                                     color[0], color[1], color[2], 0.90 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 1.0,
                                     color[0] * 0.86, color[1] * 0.75,
                                     color[2] * 0.78, 0.90 * alpha);
  cairo_set_source (cr, pattern);
  cairo_fill (cr);
  cairo_pattern_destroy (pattern);
}

static void
draw_confetti (cairo_t *cr,
               Scene   *scene,
               gdouble  size,
               gdouble  alpha)
{
  const gdouble *color = pick_color (scene, confetti_colors,
                                     G_N_ELEMENTS (confetti_colors));
  gdouble        light = g_rand_double_range (scene->rand, 0.82, 1.10);

  cairo_scale (cr, size, size);

  switch (g_rand_int_range (scene->rand, 0, 3))
    {
    case 0:
      cairo_arc (cr, 0.0, 0.0, 0.42, 0.0, 2.0 * G_PI);
      break;
    case 1:
      cairo_rectangle (cr, -0.5, -0.32, 1.0, 0.64);
      break;
    default:
      /*  a paper streamer  */
      cairo_move_to (cr, -0.8, -0.14);
      cairo_curve_to (cr, -0.3, -0.55, 0.3, 0.30, 0.8, -0.14);
      cairo_line_to (cr, 0.8, 0.14);
      cairo_curve_to (cr, 0.3, 0.58, -0.3, -0.27, -0.8, 0.14);
      cairo_close_path (cr);
      break;
    }

  cairo_set_source_rgba (cr,
                         MIN (1.0, color[0] * light), MIN (1.0, color[1] * light),
                         MIN (1.0, color[2] * light), alpha);
  cairo_fill (cr);
}

static void
draw_sparkle (cairo_t *cr,
              Scene   *scene,
              gdouble  size,
              gdouble  alpha)
{
  gboolean         warm  = g_rand_boolean (scene->rand);
  gdouble          green = warm ? 0.93 : 1.0;
  gdouble          blue  = warm ? 0.74 : 1.0;
  cairo_pattern_t *pattern;
  gint             i;

  alpha *= g_rand_double_range (scene->rand, 0.65, 1.0);

  pattern = cairo_pattern_create_radial (0.0, 0.0, 0.0, 0.0, 0.0, size * 0.42);
  cairo_pattern_add_color_stop_rgba (pattern, 0.0, 1.0, green, blue, 0.75 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.3, 1.0, green, blue, 0.20 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 1.0, 1.0, green, blue, 0.0);
  cairo_set_source (cr, pattern);
  cairo_paint (cr);
  cairo_pattern_destroy (pattern);

  cairo_scale (cr, size, size);

  for (i = 0; i < 4; i++)
    {
      gdouble length = i % 2 ? 0.36 : 0.52;

      cairo_move_to (cr, 0.0, - length);
      cairo_curve_to (cr, 0.012, -0.05, 0.02, -0.03, 0.05, 0.0);
      cairo_line_to (cr, -0.05, 0.0);
      cairo_curve_to (cr, -0.02, -0.03, -0.012, -0.05, 0.0, - length);
      cairo_close_path (cr);
      cairo_rotate (cr, G_PI / 2.0);
    }

  cairo_set_source_rgba (cr, 1.0, 1.0, warm ? 0.92 : 1.0, alpha);
  cairo_fill (cr);
}

static void
draw_light (cairo_t *cr,
            Scene   *scene,
            gdouble  size,
            gdouble  alpha)
{
  const gdouble   *color = pick_color (scene, light_colors,
                                       G_N_ELEMENTS (light_colors));
  gdouble          r     = size / 2.0;
  cairo_pattern_t *pattern;

  alpha *= g_rand_double_range (scene->rand, 0.20, 0.50);

  /*  a little brighter at its edge, like in a lens  */
  pattern = cairo_pattern_create_radial (0.0, 0.0, 0.0, 0.0, 0.0, r);
  cairo_pattern_add_color_stop_rgba (pattern, 0.0,
                                     color[0], color[1], color[2], 0.70 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.80,
                                     color[0], color[1], color[2], 0.85 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.92,
                                     color[0], color[1], color[2], 1.15 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 1.0,
                                     color[0], color[1], color[2], 0.0);
  cairo_set_source (cr, pattern);
  cairo_arc (cr, 0.0, 0.0, r, 0.0, 2.0 * G_PI);
  cairo_fill (cr);
  cairo_pattern_destroy (pattern);
}

static void
draw_bubble (cairo_t *cr,
             Scene   *scene,
             gdouble  size,
             gdouble  alpha)
{
  cairo_pattern_t *pattern;

  cairo_scale (cr, size / 2.0, size / 2.0);

  pattern = cairo_pattern_create_radial (0.0, 0.0, 0.55, 0.0, 0.0, 1.0);
  cairo_pattern_add_color_stop_rgba (pattern, 0.0, 1.0, 1.0, 1.0, 0.04 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.6, 0.80, 0.90, 1.0, 0.16 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.85, 1.0, 0.82, 0.93, 0.38 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.95, 0.88, 1.0, 0.96, 0.70 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 1.0, 1.0, 1.0, 1.0, 0.0);
  cairo_set_source (cr, pattern);
  cairo_arc (cr, 0.0, 0.0, 1.0, 0.0, 2.0 * G_PI);
  cairo_fill (cr);
  cairo_pattern_destroy (pattern);

  /*  the window that is mirrored in it  */
  cairo_save (cr);
  cairo_translate (cr, -0.42, -0.46);
  cairo_rotate (cr, -0.75);
  cairo_scale (cr, 0.26, 0.13);
  cairo_arc (cr, 0.0, 0.0, 1.0, 0.0, 2.0 * G_PI);
  cairo_restore (cr);
  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.80 * alpha);
  cairo_fill (cr);
  cairo_arc (cr, 0.50, 0.52, 0.06, 0.0, 2.0 * G_PI);
  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.55 * alpha);
  cairo_fill (cr);
}

static void
draw_snow (cairo_t *cr,
           Scene   *scene,
           gdouble  size,
           gdouble  alpha)
{
  cairo_pattern_t *pattern;

  alpha  *= g_rand_double_range (scene->rand, 0.55, 1.0);
  pattern = cairo_pattern_create_radial (0.0, 0.0, 0.0, 0.0, 0.0, size / 2.0);
  cairo_pattern_add_color_stop_rgba (pattern, 0.0, 1.0, 1.0, 1.0, alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 0.5, 1.0, 1.0, 1.0, 0.85 * alpha);
  cairo_pattern_add_color_stop_rgba (pattern, 1.0, 1.0, 1.0, 1.0, 0.0);
  cairo_set_source (cr, pattern);
  cairo_arc (cr, 0.0, 0.0, size / 2.0, 0.0, 2.0 * G_PI);
  cairo_fill (cr);
  cairo_pattern_destroy (pattern);
}

/*  From the upper corner which is farther away from the faces  */
static void
draw_sun (cairo_t *cr,
          Scene   *scene)
{
  gdouble          side  = 0.0;
  gdouble          reach = hypot (scene->width, scene->height);
  gdouble          x, y;
  cairo_pattern_t *pattern;
  gint             i;

  for (i = 0; i < scene->n_faces; i++)
    side += scene->faces[i].x / scene->width - 0.5;

  if (fabs (side) < 0.05)
    side = g_rand_boolean (scene->rand) ? 1.0 : -1.0;

  x = side > 0.0 ? 0.02 * scene->width : 0.98 * scene->width;
  y = g_rand_double_range (scene->rand, -0.02, 0.10) * scene->height;

  pattern = cairo_pattern_create_radial (x, y, 0.0, x, y, reach * 0.80);
  cairo_pattern_add_color_stop_rgba (pattern, 0.00, 1.0, 0.97, 0.86, 0.90);
  cairo_pattern_add_color_stop_rgba (pattern, 0.10, 1.0, 0.90, 0.66, 0.58);
  cairo_pattern_add_color_stop_rgba (pattern, 0.35, 1.0, 0.76, 0.46, 0.25);
  cairo_pattern_add_color_stop_rgba (pattern, 0.70, 1.0, 0.64, 0.42, 0.07);
  cairo_pattern_add_color_stop_rgba (pattern, 1.00, 1.0, 0.60, 0.40, 0.0);
  cairo_set_source (cr, pattern);
  cairo_paint (cr);
  cairo_pattern_destroy (pattern);

  /*  its rays  */
  for (i = 0; i < 9; i++)
    {
      gdouble angle = (0.06 + 0.42 * (i + g_rand_double (scene->rand)) / 9.0) * G_PI;
      gdouble wide  = g_rand_double_range (scene->rand, 0.008, 0.030);
      gdouble alpha = g_rand_double_range (scene->rand, 0.06, 0.18);

      if (side < 0.0)
        angle = G_PI - angle;

      pattern = cairo_pattern_create_radial (x, y, 0.0, x, y, reach * 0.75);
      cairo_pattern_add_color_stop_rgba (pattern, 0.0, 1.0, 0.95, 0.80, alpha);
      cairo_pattern_add_color_stop_rgba (pattern, 1.0, 1.0, 0.85, 0.60, 0.0);
      cairo_set_source (cr, pattern);
      cairo_move_to (cr, x, y);
      cairo_line_to (cr, x + reach * cos (angle - wide), y + reach * sin (angle - wide));
      cairo_line_to (cr, x + reach * cos (angle + wide), y + reach * sin (angle + wide));
      cairo_close_path (cr);
      cairo_fill (cr);
      cairo_pattern_destroy (pattern);
    }
}

static void
draw_one (cairo_t    *cr,
          Scene      *scene,
          GimpPetals  kind,
          gdouble     x,
          gdouble     y,
          gdouble     size,
          gdouble     alpha)
{
  cairo_save (cr);
  cairo_translate (cr, x, y);

  if (kind == GIMP_PETALS_ROSE || kind == GIMP_PETALS_CONFETTI)
    {
      /*  it turns in the air  */
      cairo_rotate (cr, g_rand_double_range (scene->rand, 0.0, 2.0 * G_PI));
      cairo_scale (cr, 1.0, g_rand_double_range (scene->rand, 0.40, 1.0));
      cairo_rotate (cr, g_rand_double_range (scene->rand, 0.0, 2.0 * G_PI));
    }
  else if (kind == GIMP_PETALS_HEARTS)
    {
      cairo_rotate (cr, g_rand_double_range (scene->rand, -0.45, 0.45));
    }

  switch (kind)
    {
    case GIMP_PETALS_ROSE:
      draw_petal (cr, scene, size, alpha);
      break;
    case GIMP_PETALS_HEARTS:
      draw_heart (cr, scene, size, alpha);
      break;
    case GIMP_PETALS_CONFETTI:
      draw_confetti (cr, scene, size, alpha);
      break;
    case GIMP_PETALS_SPARKLES:
      draw_sparkle (cr, scene, size, alpha);
      break;
    case GIMP_PETALS_LIGHTS:
      draw_light (cr, scene, size, alpha);
      break;
    case GIMP_PETALS_BUBBLES:
      draw_bubble (cr, scene, size, alpha);
      break;
    case GIMP_PETALS_SNOW:
      draw_snow (cr, scene, size, alpha);
      break;
    default:
      break;
    }

  cairo_restore (cr);
}

/*  Not on a face, and more of them near the edges. FALSE if there is no place  */
static gboolean
find_place (Scene   *scene,
            gdouble  size,
            gdouble  middle,
            gdouble *x,
            gdouble *y)
{
  gint tries;
  gint i;

  for (tries = 0; tries < 60; tries++)
    {
      gdouble edge;

      *x = g_rand_double (scene->rand) * scene->width;
      *y = g_rand_double (scene->rand) * scene->height;

      edge = MAX (fabs (2.0 * *x / scene->width  - 1.0),
                  fabs (2.0 * *y / scene->height - 1.0));

      if (g_rand_double (scene->rand) > middle + (1.0 - middle) * edge * edge)
        continue;

      for (i = 0; i < scene->n_faces; i++)
        {
          gdouble dx = (*x - scene->faces[i].x) / (scene->faces[i].rx + size / 2.0);
          gdouble dy = (*y - scene->faces[i].y) / (scene->faces[i].ry + size / 2.0);

          if (dx * dx + dy * dy < 1.0)
            break;
        }

      if (i == scene->n_faces)
        return TRUE;
    }

  return FALSE;
}

/*  Three times the average of the neighbors is as good as a gaussian blur  */
static void
blur (cairo_surface_t *surface,
      gint             radius)
{
  guchar *data;
  guchar *line;
  gint    stride;
  gint    width, height;
  gint    pass, i, j, c;

  cairo_surface_flush (surface);

  data   = cairo_image_surface_get_data   (surface);
  stride = cairo_image_surface_get_stride (surface);
  width  = cairo_image_surface_get_width  (surface);
  height = cairo_image_surface_get_height (surface);
  line   = g_malloc (MAX (width, height));

  for (pass = 0; pass < 6; pass++)
    {
      gboolean rows = pass < 3;
      gint     n    = rows ? width  : height;
      gint     step = rows ? 4      : stride;
      gint     m    = rows ? height : width;

      for (j = 0; j < m; j++)
        for (c = 0; c < 4; c++)
          {
            guchar *start = data + (rows ? j * stride : j * 4) + c;
            gint    sum   = 0;

            for (i = 0; i < n; i++)
              line[i] = start[i * step];

            /*  the edge goes on outside  */
            for (i = - radius; i <= radius; i++)
              sum += line[CLAMP (i, 0, n - 1)];

            for (i = 0; i < n; i++)
              {
                start[i * step] = (sum + radius) / (2 * radius + 1);
                sum += (line[MIN (i + radius + 1, n - 1)] -
                        line[MAX (i - radius, 0)]);
              }
          }
    }

  g_free (line);
  cairo_surface_mark_dirty (surface);
}

static void
draw_scene (cairo_t    *cr,
            Scene      *scene,
            GimpPetals  kind)
{
  const Amount *amount = &amounts[kind];
  gint          i;

  if (kind == GIMP_PETALS_SUN)
    {
      draw_sun (cr, scene);
      return;
    }

  for (i = 0; i < amount->n_sharp; i++)
    {
      /*  more small ones than large ones  */
      gdouble r    = g_rand_double (scene->rand);
      gdouble size = scene->unit * (amount->sharp_min +
                                    (amount->sharp_max - amount->sharp_min) *
                                    r * r);
      gdouble x, y;

      if (find_place (scene, size, amount->middle, &x, &y))
        draw_one (cr, scene, kind, x, y, size, 1.0);
    }

  if (amount->n_soft)
    {
      cairo_surface_t *surface;
      cairo_t         *soft;
      gdouble          scale = MIN (1.0, SOFT_SIZE / scene->unit);

      surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                            ceil (scene->width  * scale) + 1,
                                            ceil (scene->height * scale) + 1);
      soft    = cairo_create (surface);
      cairo_scale (soft, scale, scale);

      for (i = 0; i < amount->n_soft; i++)
        {
          gdouble size = scene->unit * g_rand_double_range (scene->rand,
                                                            amount->soft_min,
                                                            amount->soft_max);
          gdouble x, y;

          if (find_place (scene, size, amount->middle * 0.4, &x, &y))
            draw_one (soft, scene, kind, x, y, size, 0.72);
        }

      cairo_destroy (soft);
      blur (surface, MAX (1, RINT (scene->unit * scale * 0.010)));

      cairo_save (cr);
      cairo_scale (cr, 1.0 / scale, 1.0 / scale);
      cairo_set_source_surface (cr, surface, 0, 0);
      cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_BILINEAR);
      cairo_paint (cr);
      cairo_restore (cr);
      cairo_surface_destroy (surface);
    }
}

static void
find_faces (GimpImage *image,
            Scene     *scene)
{
  gint n = MIN (gimp_image_get_n_faces (image), MAX_FACES);
  gint i, j;

  for (i = 0; i < n; i++)
    {
      const GimpFace *face = gimp_image_get_face (image, i);
      gdouble         x1 = G_MAXDOUBLE, y1 = G_MAXDOUBLE;
      gdouble         x2 = - G_MAXDOUBLE, y2 = - G_MAXDOUBLE;
      Face           *place = &scene->faces[scene->n_faces];

      if (! face)
        continue;

      for (j = 0; j < GIMP_FACE_N_POINTS; j++)
        {
          x1 = MIN (x1, face->points[j][0]);
          x2 = MAX (x2, face->points[j][0]);
          y1 = MIN (y1, face->points[j][1]);
          y2 = MAX (y2, face->points[j][1]);
        }

      /*  and the hair  */
      place->x  = (x1 + x2) / 2.0;
      place->y  = (y1 + y2) / 2.0 - 0.10 * (y2 - y1);
      place->rx = 0.70 * (x2 - x1);
      place->ry = 0.75 * (y2 - y1);
      scene->n_faces++;
    }
}


/*  public functions  */

GimpLayer *
gimp_image_find_petals (GimpImage  *image,
                        GimpPetals  kind)
{
  GList *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_PETALS) &&
        GPOINTER_TO_INT (g_object_get_data (list->data, KIND_KEY)) == kind + 1)
      return list->data;

  return NULL;
}

GimpLayer *
gimp_image_add_petals (GimpImage   *image,
                       GimpPetals   kind,
                       const gchar *name)
{
  Scene            scene = { 0, };
  GimpLayer       *layer;
  GimpLayer       *old;
  GimpLayerMode    mode;
  cairo_surface_t *surface;
  cairo_t         *cr;
  gint             width, height;
  gint             index = 0;
  GList           *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (kind < GIMP_PETALS_N_KINDS, NULL);

  width   = gimp_image_get_width  (image);
  height  = gimp_image_get_height (image);
  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);

  if (cairo_surface_status (surface) != CAIRO_STATUS_SUCCESS)
    {
      cairo_surface_destroy (surface);
      return NULL;
    }

  scene.rand   = g_rand_new ();
  scene.width  = width;
  scene.height = height;
  scene.unit   = MIN (width, height);
  find_faces (image, &scene);

  cr = cairo_create (surface);
  draw_scene (cr, &scene, kind);
  cairo_destroy (cr);
  cairo_surface_flush (surface);
  g_rand_free (scene.rand);

  mode = (kind == GIMP_PETALS_LIGHTS || kind == GIMP_PETALS_SUN ||
          kind == GIMP_PETALS_SPARKLES ?
          GIMP_LAYER_MODE_SCREEN :
          gimp_image_get_default_new_layer_mode (image));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD, name);

  gimp_image_make_rgb (image);

  layer = gimp_layer_new (image, width, height,
                          gimp_image_get_layer_format (image, TRUE),
                          name, GIMP_OPACITY_OPAQUE, mode);
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, width, height), 0,
                   babl_format ("cairo-ARGB32"),
                   cairo_image_surface_get_data (surface),
                   cairo_image_surface_get_stride (surface));
  cairo_surface_destroy (surface);

  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_PETALS);
  g_object_set_data (G_OBJECT (layer), KIND_KEY, GINT_TO_POINTER (kind + 1));

  old = gimp_image_find_petals (image, kind);

  if (old)
    {
      gimp_layer_set_opacity (layer, gimp_layer_get_opacity (old), FALSE);
      index = gimp_item_get_index (GIMP_ITEM (old));
      gimp_image_remove_layer (image, old, TRUE, NULL);
    }
  else
    {
      /*  below the texts and the border  */
      for (list = gimp_image_get_layer_iter (image);
           list;
           list = g_list_next (list), index++)
        if (! gimp_item_is_text_layer (list->data) &&
            ! gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BORDER))
          break;

      if (! list)
        index = 0;
    }

  gimp_image_add_layer (image, layer, NULL, index, TRUE);
  gimp_image_undo_group_end (image);

  return layer;
}

void
gimp_image_remove_petals (GimpImage *image)
{
  GList *layers;
  GList *list;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  layers = g_list_copy (gimp_image_get_layer_iter (image));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_ITEM_REMOVE,
                               _("Take it away"));

  for (list = layers; list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_PETALS))
      gimp_image_remove_layer (image, list->data, TRUE, NULL);

  gimp_image_undo_group_end (image);
  g_list_free (layers);
}

void
gimp_petals_draw_example (cairo_t    *cr,
                          GimpPetals  kind,
                          gdouble     size)
{
  static const gdouble places[][3] =
  {
    { 0.34, 0.36, 0.50 }, { 0.72, 0.62, 0.42 }, { 0.30, 0.78, 0.26 },
    { 0.76, 0.22, 0.24 }, { 0.55, 0.88, 0.16 }, { 0.10, 0.14, 0.16 }
  };
  Scene scene = { 0, };
  gint  i;

  g_return_if_fail (kind < GIMP_PETALS_N_KINDS);

  scene.rand  = g_rand_new_with_seed (kind + 5);
  scene.width = scene.height = scene.unit = size;

  cairo_rectangle (cr, 0, 0, size, size);
  cairo_clip (cr);

  if (kind == GIMP_PETALS_SUN)
    draw_sun (cr, &scene);
  else
    for (i = 0; i < G_N_ELEMENTS (places); i++)
      draw_one (cr, &scene, kind, places[i][0] * size, places[i][1] * size,
                places[i][2] * size *
                (kind == GIMP_PETALS_SPARKLES ? 1.5 :
                 kind == GIMP_PETALS_CONFETTI ? 0.7 :
                 kind == GIMP_PETALS_SNOW     ? 0.5 : 1.0),
                kind == GIMP_PETALS_LIGHTS ? 1.8 : 1.0);

  g_rand_free (scene.rand);
}
