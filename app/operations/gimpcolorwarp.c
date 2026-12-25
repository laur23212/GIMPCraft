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

/* gimpcolorwarp.c — The color warper: a grid over the colors, and what it does.
 *
 * exports: see gimpcolorwarp.h
 * used_by: see gimpcolorwarp.h
 * rules:   the same math as Dafin's src/core/effects/ColorWarp.cpp; colors
 *          between still points stay exactly as they are
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | color-warper | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "gimpcolorwarp.h"


/*  How strongly a point of a 6 x 6 grid stays, while its neighbors pull it
 *  along. With more points each stays less, so that the pull reaches as far.
 */
#define HOLD  0.12

/*  a weaker pull is none  */
#define FADE  0.08

/*  less than what the text keeps  */
#define MOVED 5e-5

#define TAU   (2.0 * G_PI)


/*  a change as seen from the color: outwards, and around the wheel  */
typedef struct
{
  gdouble re;
  gdouble im;
  gdouble radius;
  gdouble lum;
} Local;

struct _GimpColorWarper
{
  GimpColorWarp warp;
  gboolean      has_web;
  gboolean      has_tone;
  Local         local[GIMP_COLOR_WARP_MAX_NODES];
};


/*  grids  */

static void
grid_init (GimpColorWarpGrid *grid,
           gboolean           tone,
           gint               across,
           gint               up)
{
  memset (grid, 0, sizeof (GimpColorWarpGrid));

  grid->tone = tone;
  grid->axis = 240.0;

  gimp_color_warp_grid_resize (grid, across, up);
}

void
gimp_color_warp_init (GimpColorWarp *warp)
{
  warp->model = GIMP_COLOR_WARP_HSP;

  grid_init (&warp->web,  FALSE, 6, 6);
  grid_init (&warp->tone, TRUE,  6, 6);
}

void
gimp_color_warp_grid_resize (GimpColorWarpGrid *grid,
                             gint               across,
                             gint               up)
{
  if (grid->tone)
    {
      across = CLAMP (across, GIMP_COLOR_WARP_MIN_TONE, GIMP_COLOR_WARP_MAX_TONE);
      up     = CLAMP (up,     GIMP_COLOR_WARP_MIN_TONE, GIMP_COLOR_WARP_MAX_TONE);

      /*  gray must be on a line, or nothing could hold it  */
      across += across % 2;

      grid->n_nodes = (across + 1) * (up + 1);
    }
  else
    {
      across = CLAMP (across, GIMP_COLOR_WARP_MIN_HUES, GIMP_COLOR_WARP_MAX_HUES);
      up     = CLAMP (up,     GIMP_COLOR_WARP_MIN_SATS, GIMP_COLOR_WARP_MAX_SATS);

      grid->n_nodes = 1 + across * up;
    }

  grid->across = across;
  grid->up     = up;

  memset (grid->nodes, 0, sizeof (grid->nodes));
}

/*  i is a hue or a column, j is a ring or a row  */
gint
gimp_color_warp_node (const GimpColorWarpGrid *grid,
                      gint                     i,
                      gint                     j)
{
  if (grid->tone)
    return j * (grid->across + 1) + i;

  if (j <= 0)
    return 0;

  return 1 + (j - 1) * grid->across +
         ((i % grid->across) + grid->across) % grid->across;
}

gint
gimp_color_warp_node_i (const GimpColorWarpGrid *grid,
                        gint                     node)
{
  if (grid->tone)
    return node % (grid->across + 1);

  return node <= 0 ? 0 : (node - 1) % grid->across;
}

gint
gimp_color_warp_node_j (const GimpColorWarpGrid *grid,
                        gint                     node)
{
  if (grid->tone)
    return node / (grid->across + 1);

  return node <= 0 ? 0 : 1 + (node - 1) / grid->across;
}

static gboolean
node_is_moved (const GimpColorWarpNode *node)
{
  return node->dx != 0.0 || node->dy != 0.0 || node->lum != 0.0;
}

static gboolean
grid_is_moved (const GimpColorWarpGrid *grid)
{
  gint k;

  for (k = 0; k < grid->n_nodes; k++)
    if (node_is_moved (&grid->nodes[k]))
      return TRUE;

  return FALSE;
}

gboolean
gimp_color_warp_is_identity (const GimpColorWarp *warp)
{
  return ! grid_is_moved (&warp->web) && ! grid_is_moved (&warp->tone);
}

GimpColorWarpPoint
gimp_color_warp_home (const GimpColorWarpGrid *grid,
                      gint                     node)
{
  gdouble            i = (gdouble) gimp_color_warp_node_i (grid, node) / grid->across;
  gdouble            j = (gdouble) gimp_color_warp_node_j (grid, node) / grid->up;
  GimpColorWarpPoint p = { i, j };

  if (! grid->tone)
    {
      p.x = j * cos (TAU * i);
      p.y = j * sin (TAU * i);
    }

  return p;
}

GimpColorWarpPoint
gimp_color_warp_target (const GimpColorWarpGrid *grid,
                        gint                     node)
{
  GimpColorWarpPoint p = gimp_color_warp_home (grid, node);

  p.x += grid->nodes[node].dx;
  p.y += grid->nodes[node].dy;

  return p;
}

gint
gimp_color_warp_nearest (const GimpColorWarpGrid *grid,
                         GimpColorWarpPoint       at)
{
  gdouble best_distance = G_MAXDOUBLE;
  gint    best          = 0;
  gint    k;

  for (k = 0; k < grid->n_nodes; k++)
    {
      GimpColorWarpPoint p        = gimp_color_warp_target (grid, k);
      gdouble            distance = SQR (p.x - at.x) + SQR (p.y - at.y);

      if (distance < best_distance)
        {
          best_distance = distance;
          best          = k;
        }
    }

  return best;
}


/*  the text  */

static gboolean
parse_size (const gchar *text,
            gint         min_a,
            gint         max_a,
            gint         min_b,
            gint         max_b,
            gint        *a,
            gint        *b)
{
  gchar  *end;
  gint64  va = g_ascii_strtoll (text, &end, 10);
  gint64  vb;

  if (end == text || *end != 'x')
    return FALSE;

  text = end + 1;
  vb   = g_ascii_strtoll (text, &end, 10);

  /*  it can come from a file, so don't trust it  */
  if (end == text ||
      va < min_a || va > max_a || vb < min_b || vb > max_b)
    return FALSE;

  *a = va;
  *b = vb;

  return TRUE;
}

/*  Reads "i,j,v,v;..." into the grid, or pins if there are no values  */
static void
parse_nodes (GimpColorWarpGrid *grid,
             const gchar       *text,
             gint               n_values)
{
  gchar **entries = g_strsplit (text, ";", -1);
  gint    e;

  for (e = 0; entries[e]; e++)
    {
      gchar    **fields   = g_strsplit (entries[e], ",", -1);
      gdouble    values[5] = { 0.0, };
      gboolean   valid    = g_strv_length (fields) >= 2 + n_values;
      gint       i, j, f;

      for (f = 0; valid && f < 2 + n_values; f++)
        {
          gchar *end;

          values[f] = g_ascii_strtod (fields[f], &end);
          valid     = (end != fields[f] && *end == '\0' &&
                       isfinite (values[f])  &&
                       fabs (values[f]) <= (f < 2 ? 100.0 : 4.0));
        }

      g_strfreev (fields);

      i = values[0];
      j = values[1];

      if (! valid || i < 0 || j < 0 || j > grid->up ||
          i >= grid->across + (grid->tone ? 1 : 0))
        continue;

      {
        GimpColorWarpNode *node;

        node = &grid->nodes[gimp_color_warp_node (grid, i, j)];

        if (n_values == 0)
          {
            node->pinned = TRUE;
          }
        else
          {
            node->dx  = values[2];
            node->dy  = values[3];
            node->lum = CLAMP (values[4], -1.0, 1.0);
          }
      }
    }

  g_strfreev (entries);
}

void
gimp_color_warp_parse (const gchar   *text,
                       GimpColorWarp *warp)
{
  gchar **fields;
  gint    n_fields;
  gint    a, b;

  gimp_color_warp_init (warp);

  if (! text)
    return;

  fields   = g_strsplit (text, "|", -1);
  n_fields = g_strv_length (fields);

  if (n_fields >= 3 && ! strcmp (g_strstrip (fields[0]), "cw1"))
    {
      if (! strcmp (fields[1], "hsy"))
        warp->model = GIMP_COLOR_WARP_HSY;
      else if (! strcmp (fields[1], "hsv"))
        warp->model = GIMP_COLOR_WARP_HSV;

      if (parse_size (fields[2],
                      GIMP_COLOR_WARP_MIN_HUES, GIMP_COLOR_WARP_MAX_HUES,
                      GIMP_COLOR_WARP_MIN_SATS, GIMP_COLOR_WARP_MAX_SATS,
                      &a, &b))
        gimp_color_warp_grid_resize (&warp->web, a, b);

      if (n_fields > 3)
        parse_nodes (&warp->web, fields[3], 3);
      if (n_fields > 4)
        parse_nodes (&warp->web, fields[4], 0);

      if (n_fields > 5)
        {
          const gchar *at = strchr (fields[5], '@');

          if (parse_size (fields[5],
                          GIMP_COLOR_WARP_MIN_TONE, GIMP_COLOR_WARP_MAX_TONE,
                          GIMP_COLOR_WARP_MIN_TONE, GIMP_COLOR_WARP_MAX_TONE,
                          &a, &b))
            gimp_color_warp_grid_resize (&warp->tone, a, b);

          if (at)
            {
              gchar   *end;
              gdouble  axis = g_ascii_strtod (at + 1, &end);

              if (end != at + 1 && isfinite (axis) && fabs (axis) <= 3600.0)
                warp->tone.axis = fmod (fmod (axis, 360.0) + 360.0, 360.0);
            }
        }

      if (n_fields > 6)
        parse_nodes (&warp->tone, fields[6], 2);
      if (n_fields > 7)
        parse_nodes (&warp->tone, fields[7], 0);
    }

  g_strfreev (fields);
}

static void
append_number (GString *string,
               gdouble  value)
{
  gchar  number[G_ASCII_DTOSTR_BUF_SIZE];
  gchar *end;

  /*  the same text in every language  */
  g_ascii_formatd (number, sizeof (number), "%.4f", value);

  for (end = number + strlen (number) - 1; *end == '0'; end--)
    *end = '\0';
  if (*end == '.')
    *end = '\0';

  g_string_append (string, strcmp (number, "-0") ? number : "0");
}

static gboolean
append_nodes (GString                 *string,
              const GimpColorWarpGrid *grid,
              gboolean                 pins)
{
  gboolean any = FALSE;
  gint     k;

  for (k = 0; k < grid->n_nodes; k++)
    {
      const GimpColorWarpNode *node = &grid->nodes[k];

      if (pins ? ! node->pinned : (fabs (node->dx)  < MOVED &&
                                   fabs (node->dy)  < MOVED &&
                                   fabs (node->lum) < MOVED))
        continue;

      g_string_append_printf (string, "%s%d,%d", any ? ";" : "",
                              gimp_color_warp_node_i (grid, k),
                              gimp_color_warp_node_j (grid, k));
      any = TRUE;

      if (! pins)
        {
          g_string_append_c (string, ',');
          append_number (string, node->dx);
          g_string_append_c (string, ',');
          append_number (string, node->dy);

          if (! grid->tone)
            {
              g_string_append_c (string, ',');
              append_number (string, node->lum);
            }
        }
    }

  return any;
}

gchar *
gimp_color_warp_format (const GimpColorWarp *warp)
{
  static const gchar *models[] = { "hsp", "hsy", "hsv" };
  GString            *string   = g_string_new ("cw1|");
  gboolean            any;

  any = (warp->model       != GIMP_COLOR_WARP_HSP                    ||
         warp->web.across  != 6 || warp->web.up  != 6                ||
         warp->tone.across != 6 || warp->tone.up != 6                ||
         warp->tone.axis   != 240.0);

  g_string_append_printf (string, "%s|%dx%d|", models[warp->model],
                          warp->web.across, warp->web.up);
  any |= append_nodes (string, &warp->web, FALSE);
  g_string_append_c (string, '|');
  any |= append_nodes (string, &warp->web, TRUE);
  g_string_append_printf (string, "|%dx%d@", warp->tone.across, warp->tone.up);
  append_number (string, warp->tone.axis);
  g_string_append_c (string, '|');
  any |= append_nodes (string, &warp->tone, FALSE);
  g_string_append_c (string, '|');
  any |= append_nodes (string, &warp->tone, TRUE);

  if (! any)
    g_string_truncate (string, 0);

  return g_string_free (string, FALSE);
}


/*  colors  */

static inline gdouble
brightness (const gdouble      *c,
            GimpColorWarpModel  model)
{
  switch (model)
    {
    case GIMP_COLOR_WARP_HSY:
      return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];

    case GIMP_COLOR_WARP_HSV:
      return MAX (MAX (c[0], c[1]), c[2]);

    default:
      return sqrt (0.299 * SQR (c[0]) + 0.587 * SQR (c[1]) + 0.114 * SQR (c[2]));
    }
}

void
gimp_color_warp_to_hsb (const gdouble      *rgb,
                        GimpColorWarpModel  model,
                        GimpColorWarpHsb   *hsb)
{
  gdouble max    = MAX (MAX (rgb[0], rgb[1]), rgb[2]);
  gdouble min    = MIN (MIN (rgb[0], rgb[1]), rgb[2]);
  gdouble chroma = max - min;
  gdouble h;

  hsb->hue    = 0.0;
  hsb->sat    = 0.0;
  hsb->bright = brightness (rgb, model);

  if (chroma <= 1e-9 || max <= 1e-9)
    return;

  if (rgb[0] >= max)
    h = (rgb[1] - rgb[2]) / chroma;
  else if (rgb[1] >= max)
    h = 2.0 + (rgb[2] - rgb[0]) / chroma;
  else
    h = 4.0 + (rgb[0] - rgb[1]) / chroma;

  h /= 6.0;

  hsb->hue = h - floor (h);
  hsb->sat = chroma / max;
}

void
gimp_color_warp_from_hsb (const GimpColorWarpHsb *hsb,
                          GimpColorWarpModel      model,
                          gdouble                *rgb)
{
  static const gdouble shift[3] = { 3.0, 1.0, 5.0 };
  gdouble              h        = (hsb->hue - floor (hsb->hue)) * 6.0;
  gdouble              s        = CLAMP (hsb->sat,    0.0, 1.0);
  gdouble              bright   = CLAMP (hsb->bright, 0.0, 1.0);
  gdouble              full;
  gdouble              v;
  gint                 c;

  for (c = 0; c < 3; c++)
    {
      gdouble away = fabs (fmod (h + shift[c], 6.0) - 3.0) - 1.0;

      rgb[c] = 1.0 - s * CLAMP (away, 0.0, 1.0);
    }

  full = brightness (rgb, model);
  v    = full > 1e-9 ? bright / full : 0.0;

  for (c = 0; c < 3; c++)
    rgb[c] *= v;

  /*  brighter than this color can be: keep the brightness, not the color  */
  if (v > 1.0)
    {
      gdouble keep = bright >= 1.0 ? 0.0 : (1.0 - bright) / (v - bright);

      for (c = 0; c < 3; c++)
        {
          rgb[c] = bright + (rgb[c] - bright) * keep;
          rgb[c] = CLAMP (rgb[c], 0.0, 1.0);
        }
    }
}

GimpColorWarpPoint
gimp_color_warp_place (const GimpColorWarpGrid *grid,
                       const GimpColorWarpHsb  *hsb)
{
  GimpColorWarpPoint p;

  if (grid->tone)
    {
      p.x = (hsb->sat * cos (TAU * hsb->hue - grid->axis * G_PI / 180.0) + 1.0) / 2.0;
      p.y = hsb->bright;
    }
  else
    {
      p.x = hsb->sat * cos (TAU * hsb->hue);
      p.y = hsb->sat * sin (TAU * hsb->hue);
    }

  return p;
}

/*  a third of a turn  */
#define TURN_COS -0.5
#define TURN_SIN  0.86602540378443864676

GimpColorWarpPoint
gimp_color_warp_web_to_view (GimpColorWarpPoint p)
{
  GimpColorWarpPoint v = { p.x * TURN_COS - p.y * TURN_SIN,
                           p.x * TURN_SIN + p.y * TURN_COS };

  return v;
}

GimpColorWarpPoint
gimp_color_warp_view_to_web (GimpColorWarpPoint v)
{
  GimpColorWarpPoint p = {  v.x * TURN_COS + v.y * TURN_SIN,
                           -v.x * TURN_SIN + v.y * TURN_COS };

  return p;
}


/*  the warp  */

/*  0 where the slopes disagree: never more than the points say, and nothing
 *  at all between two points which don't move
 */
static inline gdouble
tangent (gdouble before,
         gdouble after)
{
  return before * after > 0.0 ? 2.0 * before * after / (before + after) : 0.0;
}

static inline gdouble
cubic (gdouble y0,
       gdouble y1,
       gdouble m0,
       gdouble m1,
       gdouble t)
{
  gdouble u = 1.0 - t;

  return y0 + t * t * (3.0 - 2.0 * t) * (y1 - y0) + t * u * u * m0 - t * t * u * m1;
}

/*  values at -1, 0, 1 and 2, read between 0 and 1  */
static inline gdouble
along (gdouble before,
       gdouble y0,
       gdouble y1,
       gdouble after,
       gdouble t)
{
  return cubic (y0, y1,
                tangent (y0 - before, y1 - y0),
                tangent (y1 - y0, after - y1), t);
}

/*  the same, where the grid can end on one side  */
static inline gdouble
along_ends (gdouble  before,
            gdouble  y0,
            gdouble  y1,
            gdouble  after,
            gboolean first,
            gboolean last,
            gdouble  t)
{
  gdouble slope = y1 - y0;

  return cubic (y0, y1,
                first ? slope : tangent (y0 - before, slope),
                last  ? slope : tangent (slope, after - y1), t);
}

GimpColorWarper *
gimp_color_warper_new (const GimpColorWarp *warp)
{
  GimpColorWarper         *warper = g_new0 (GimpColorWarper, 1);
  const GimpColorWarpGrid *web    = &warper->warp.web;
  gint                     k;

  warper->warp     = *warp;
  warper->has_web  = grid_is_moved (&warp->web);
  warper->has_tone = grid_is_moved (&warp->tone);

  for (k = 0; warper->has_web && k < web->n_nodes; k++)
    {
      const GimpColorWarpNode *node  = &web->nodes[k];
      Local                   *local = &warper->local[k];
      gdouble                  a;

      a = TAU * gimp_color_warp_node_i (web, k) / web->across;

      local->re  =  node->dx * cos (a) + node->dy * sin (a);
      local->im  = -node->dx * sin (a) + node->dy * cos (a);
      local->lum =  node->lum;

      if (node_is_moved (node))
        {
          GimpColorWarpPoint to = gimp_color_warp_target (web, k);

          local->radius = (hypot (to.x, to.y) -
                           (gdouble) gimp_color_warp_node_j (web, k) / web->up);
        }
    }

  return warper;
}

void
gimp_color_warper_free (GimpColorWarper *warper)
{
  g_free (warper);
}

static void
warp_web_at (const GimpColorWarper *warper,
             gdouble                hue,
             gdouble                sat,
             Local                 *result)
{
  const GimpColorWarpGrid *web     = &warper->warp.web;
  gdouble                  u       = hue * web->across;
  gdouble                  v       = CLAMP (sat, 0.0, 1.0) * web->up;
  gint                     i       = floor (u);
  gint                     j       = MIN ((gint) floor (v), web->up - 1);
  Local                    ring[4] = { { 0.0, }, };
  gint                     r;

  u -= i;
  v -= j;

  for (r = 0; r < 4; r++)
    {
      Local   *out = &ring[r];
      gint     at  = j - 1 + r;
      gdouble  home;
      gdouble  re, got, want;

      if (at < 0 || at > web->up)
        continue;

      if (at == 0)
        {
          /*  gray is one color, it moves the same way from every side  */
          const GimpColorWarpNode *node = &web->nodes[0];
          gdouble                  a    = TAU * hue;

          out->re  =  node->dx * cos (a) + node->dy * sin (a);
          out->im  = -node->dx * sin (a) + node->dy * cos (a);
          out->lum =  node->lum;
          continue;
        }

      {
        const Local *a = &warper->local[gimp_color_warp_node (web, i - 1, at)];
        const Local *b = &warper->local[gimp_color_warp_node (web, i,     at)];
        const Local *c = &warper->local[gimp_color_warp_node (web, i + 1, at)];
        const Local *d = &warper->local[gimp_color_warp_node (web, i + 2, at)];

        out->re     = along (a->re,     b->re,     c->re,     d->re,     u);
        out->im     = along (a->im,     b->im,     c->im,     d->im,     u);
        out->lum    = along (a->lum,    b->lum,    c->lum,    d->lum,    u);
        out->radius = along (a->radius, b->radius, c->radius, d->radius, u);
      }

      /*  The straight line between two hues is nearer to gray than both. Give
       *  the colors in between their saturation back, except where the points
       *  are at opposite sides, and the way really leads through gray.
       */
      home = (gdouble) at / web->up;
      re   = home + out->re;
      want = home + out->radius;
      got  = hypot (re, out->im);

      if (want > 1e-9 && got > 1e-9)
        {
          gdouble t   = CLAMP (got / want / 0.5, 0.0, 1.0);
          gdouble fix = want * t * t * (3.0 - 2.0 * t) / got;

          if (fabs (fix - 1.0) > 1e-12)
            {
              out->re  = re * fix - home;
              out->im *= fix;
            }
        }
    }

#define ACROSS_RINGS(m) \
  along_ends (ring[0].m, ring[1].m, ring[2].m, ring[3].m, \
              j == 0, j == web->up - 1, v)

  result->re  = ACROSS_RINGS (re);
  result->im  = ACROSS_RINGS (im);
  result->lum = ACROSS_RINGS (lum);

#undef ACROSS_RINGS
}

static GimpColorWarpPoint
warp_tone_at (const GimpColorWarper *warper,
              gdouble                x,
              gdouble                y)
{
  const GimpColorWarpGrid *tone  = &warper->warp.tone;
  gdouble                  u     = CLAMP (x, 0.0, 1.0) * tone->across;
  gdouble                  v     = CLAMP (y, 0.0, 1.0) * tone->up;
  gint                     i     = MIN ((gint) floor (u), tone->across - 1);
  gint                     j     = MIN ((gint) floor (v), tone->up     - 1);
  gdouble                  rx[4] = { 0.0, };
  gdouble                  ry[4] = { 0.0, };
  GimpColorWarpPoint       result;
  gint                     r, c;

  u -= i;
  v -= j;

  for (r = 0; r < 4; r++)
    {
      gdouble nx[4] = { 0.0, };
      gdouble ny[4] = { 0.0, };
      gint    row   = j - 1 + r;

      if (row < 0 || row > tone->up)
        continue;

      for (c = 0; c < 4; c++)
        {
          gint col = i - 1 + c;

          if (col >= 0 && col <= tone->across)
            {
              gint k = gimp_color_warp_node (tone, col, row);

              nx[c] = tone->nodes[k].dx;
              ny[c] = tone->nodes[k].dy;
            }
        }

      rx[r] = along_ends (nx[0], nx[1], nx[2], nx[3],
                          i == 0, i == tone->across - 1, u);
      ry[r] = along_ends (ny[0], ny[1], ny[2], ny[3],
                          i == 0, i == tone->across - 1, u);
    }

  result.x = along_ends (rx[0], rx[1], rx[2], rx[3],
                         j == 0, j == tone->up - 1, v);
  result.y = along_ends (ry[0], ry[1], ry[2], ry[3],
                         j == 0, j == tone->up - 1, v);

  return result;
}

gboolean
gimp_color_warper_apply (const GimpColorWarper *warper,
                         const gdouble         *in,
                         gdouble               *out)
{
  GimpColorWarpHsb c;
  gboolean         changed = FALSE;

  if (! warper->has_web && ! warper->has_tone)
    return FALSE;

  gimp_color_warp_to_hsb (in, warper->warp.model, &c);

  if (warper->has_web)
    {
      Local l;

      warp_web_at (warper, c.hue, c.sat, &l);

      if (l.re != 0.0 || l.im != 0.0 || l.lum != 0.0)
        {
          gdouble re  = c.sat + l.re;
          gdouble sat = hypot (re, l.im);

          if (sat > 1e-9)
            {
              c.hue += atan2 (l.im, re) / TAU;
              c.hue -= floor (c.hue);
            }

          c.sat    = MIN (sat, 1.0);
          c.bright = MIN (c.bright * exp2 (l.lum), 1.0);
          changed  = TRUE;
        }
    }

  if (warper->has_tone)
    {
      gdouble            axis   = warper->warp.tone.axis * G_PI / 180.0;
      gdouble            across = c.sat * cos (TAU * c.hue - axis);
      gdouble            beside = c.sat * sin (TAU * c.hue - axis);
      GimpColorWarpPoint d;

      d = warp_tone_at (warper, (across + 1.0) / 2.0, c.bright);

      if (d.x != 0.0 || d.y != 0.0)
        {
          gdouble x   = CLAMP (across + 2.0 * d.x, -1.0, 1.0);
          gdouble sat = hypot (x, beside);

          if (sat > 1e-9)
            {
              c.hue  = (atan2 (beside, x) + axis) / TAU;
              c.hue -= floor (c.hue);
            }

          c.sat    = MIN (sat, 1.0);
          c.bright = CLAMP (c.bright + d.y, 0.0, 1.0);
          changed  = TRUE;
        }
    }

  if (changed)
    gimp_color_warp_from_hsb (&c, warper->warp.model, out);

  return changed;
}


/*  editing  */

void
gimp_color_warp_resample (GimpColorWarpGrid *grid,
                          gint               across,
                          gint               up)
{
  GimpColorWarp    warp;
  GimpColorWarper *warper;
  gboolean         moved = grid_is_moved (grid);
  gint             k;

  gimp_color_warp_init (&warp);

  if (grid->tone)
    warp.tone = *grid;
  else
    warp.web = *grid;

  gimp_color_warp_grid_resize (grid, across, up);

  if (! moved)
    return;

  warper = gimp_color_warper_new (&warp);

  for (k = 0; k < grid->n_nodes; k++)
    {
      GimpColorWarpNode *node = &grid->nodes[k];

      if (grid->tone)
        {
          GimpColorWarpPoint at = gimp_color_warp_home (grid, k);
          GimpColorWarpPoint d  = warp_tone_at (warper, at.x, at.y);

          node->dx = d.x;
          node->dy = d.y;
        }
      else
        {
          gdouble hue = (gdouble) gimp_color_warp_node_i (grid, k) / grid->across;
          gdouble sat = (gdouble) gimp_color_warp_node_j (grid, k) / grid->up;
          Local   l;

          warp_web_at (warper, hue, sat, &l);

          node->dx  = l.re * cos (TAU * hue) - l.im * sin (TAU * hue);
          node->dy  = l.re * sin (TAU * hue) + l.im * cos (TAU * hue);
          node->lum = l.lum;
        }
    }

  gimp_color_warper_free (warper);
}

static gint
grid_neighbors (const GimpColorWarpGrid *grid,
                gint                     node,
                gint                    *next)
{
  gint i = gimp_color_warp_node_i (grid, node);
  gint j = gimp_color_warp_node_j (grid, node);
  gint n = 0;

  if (grid->tone)
    {
      if (i > 0)
        next[n++] = gimp_color_warp_node (grid, i - 1, j);
      if (i < grid->across)
        next[n++] = gimp_color_warp_node (grid, i + 1, j);
      if (j > 0)
        next[n++] = gimp_color_warp_node (grid, i, j - 1);
    }
  else if (j == 0)
    {
      for (n = 0; n < grid->across; n++)
        next[n] = gimp_color_warp_node (grid, n, 1);

      return n;
    }
  else
    {
      next[n++] = gimp_color_warp_node (grid, i - 1, j);
      next[n++] = gimp_color_warp_node (grid, i + 1, j);
      next[n++] = gimp_color_warp_node (grid, i, j - 1);
    }

  if (j < grid->up)
    next[n++] = gimp_color_warp_node (grid, i, j + 1);

  return n;
}

void
gimp_color_warp_weights (const GimpColorWarpGrid *grid,
                         const gboolean          *selected,
                         gint                     lock,
                         gdouble                 *weights)
{
  gint     steps[GIMP_COLOR_WARP_MAX_NODES];
  gint     queue[GIMP_COLOR_WARP_MAX_NODES];
  gboolean fixed[GIMP_COLOR_WARP_MAX_NODES];
  gint     next[MAX (GIMP_COLOR_WARP_MAX_HUES, 4)];
  gint     first = 0;
  gint     last  = 0;
  gboolean grays = FALSE;
  gdouble  hold  = HOLD * 36.0 / (grid->across * grid->up);
  gint     k, n, i, pass;

  for (k = 0; k < grid->n_nodes; k++)
    {
      steps[k]   = selected[k] ? 0   : -1;
      weights[k] = selected[k] ? 1.0 : 0.0;

      if (selected[k])
        {
          queue[last++] = k;

          grays |= grid->tone &&
                   gimp_color_warp_node_i (grid, k) == grid->across / 2;
        }
    }

  while (first < last)
    {
      k = queue[first++];
      n = grid_neighbors (grid, k, next);

      for (i = 0; i < n; i++)
        if (steps[next[i]] < 0)
          {
            steps[next[i]] = steps[k] + 1;
            queue[last++]  = next[i];
          }
    }

  for (k = 0; k < grid->n_nodes; k++)
    {
      /*  grays stay gray, unless a gray is what is dragged  */
      gboolean gray = grid->tone ? (! grays &&
                                    gimp_color_warp_node_i (grid, k) ==
                                    grid->across / 2)
                                 : k == 0;

      fixed[k] = (steps[k] <= 0 || gray || grid->nodes[k].pinned ||
                  (lock > 0 && steps[k] >= lock));
    }

  /*  the others settle between their neighbors  */
  for (pass = 0; pass < 200; pass++)
    {
      gdouble change = 0.0;

      for (k = 0; k < grid->n_nodes; k++)
        {
          gdouble sum = 0.0;

          if (fixed[k])
            continue;

          n = grid_neighbors (grid, k, next);

          for (i = 0; i < n; i++)
            sum += weights[next[i]];

          sum        /= n * (1.0 + hold);
          change      = MAX (change, fabs (sum - weights[k]));
          weights[k]  = sum;
        }

      if (change < 1e-5)
        break;
    }

  /*  after a few steps there is no pull at all: dragging the grass must not
   *  creep into the sky
   */
  for (k = 0; k < grid->n_nodes; k++)
    weights[k] = MAX (0.0, (weights[k] - FADE) / (1.0 - FADE));
}

void
gimp_color_warp_drag (GimpColorWarpGrid       *grid,
                      const GimpColorWarpGrid *start,
                      const gdouble           *weights,
                      gdouble                  dx,
                      gdouble                  dy)
{
  gint k;

  for (k = 0; k < grid->n_nodes; k++)
    {
      GimpColorWarpNode  *node = &grid->nodes[k];
      GimpColorWarpPoint  home = gimp_color_warp_home (grid, k);
      gdouble             x    = home.x + start->nodes[k].dx + weights[k] * dx;
      gdouble             y    = home.y + start->nodes[k].dy + weights[k] * dy;

      if (weights[k] <= 0.0)
        {
          *node = start->nodes[k];
          continue;
        }

      if (grid->tone)
        {
          x = CLAMP (x, 0.0, 1.0);
          y = CLAMP (y, 0.0, 1.0);
        }
      else if (hypot (x, y) > 1.0)
        {
          gdouble r = hypot (x, y);

          x /= r;
          y /= r;
        }

      node->dx = x - home.x;
      node->dy = y - home.y;
    }
}
