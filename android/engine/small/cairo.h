/* cairo.h — A small Cairo: only what gimpfaceeffects.c and the masks of faces draw with.
 *
 * exports: paths, fills, strokes, gradients, groups, and how large something is
 * used_by: people.c, through the files of the desktop which it includes
 * rules:   Only what is needed is here, a call that is missing does not compile.
 *          Edges are exact: every pixel gets the area that is covered.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android faces | created
 */
#pragma once

#include <glib.h>

typedef struct { double xx, yx, xy, yy, x0, y0; } cairo_matrix_t;
typedef struct { double x, y, width, height; }    cairo_rectangle_t;
typedef struct { int x, y, width, height; }       cairo_rectangle_int_t;
typedef enum { CAIRO_FORMAT_ARGB32 }              cairo_format_t;
typedef enum { CAIRO_CONTENT_COLOR_ALPHA }        cairo_content_t;
typedef enum { CAIRO_OPERATOR_OVER, CAIRO_OPERATOR_CLEAR }              cairo_operator_t;
typedef enum { CAIRO_FILL_RULE_WINDING, CAIRO_FILL_RULE_EVEN_ODD }      cairo_fill_rule_t;
typedef enum { CAIRO_LINE_CAP_BUTT, CAIRO_LINE_CAP_ROUND }              cairo_line_cap_t;
typedef enum { CAIRO_LINE_JOIN_MITER, CAIRO_LINE_JOIN_ROUND }           cairo_line_join_t;

typedef struct
{
  int       w, h;
  uint32_t *data;             /*  NULL: only measures                */
  double    x1, y1, x2, y2;   /*  what was drawn on                  */
} cairo_surface_t;

typedef struct
{
  int            kind;        /*  0 a color, 1 linear, 2 radial, 3 a surface  */
  double         g[6];
  int            n;
  float          stop[8][5];
  cairo_matrix_t inverse;
  uint32_t      *image;
} cairo_pattern_t;

typedef struct
{
  cairo_matrix_t    m;
  cairo_pattern_t   source;
  double            width;
  cairo_line_cap_t  cap;
  cairo_line_join_t join;
  cairo_operator_t  op;
  cairo_fill_rule_t rule;
} cairo_state_t;

typedef struct { float x, y; int start; } cairo_dot_t;   /*  start: 1 a new line, 2 it is closed  */

typedef struct
{
  cairo_surface_t *surface;
  cairo_state_t    s[24];
  int              depth;
  cairo_dot_t     *dots;
  int              n, room;
  int              open;      /*  there is a current point  */
  uint32_t        *below;     /*  of the group              */
} cairo_t;


static inline void cairo_matrix_init (cairo_matrix_t *m, double a, double b, double c, double d, double e, double f) { *m = (cairo_matrix_t) { a, b, c, d, e, f }; }
static inline void cairo_matrix_init_identity (cairo_matrix_t *m) { cairo_matrix_init (m, 1, 0, 0, 1, 0, 0); }
static inline void
cairo_matrix_multiply (cairo_matrix_t *r, const cairo_matrix_t *a, const cairo_matrix_t *b)
{
  *r = (cairo_matrix_t) { a->xx * b->xx + a->yx * b->xy, a->xx * b->yx + a->yx * b->yy,
                          a->xy * b->xx + a->yy * b->xy, a->xy * b->yx + a->yy * b->yy,
                          a->x0 * b->xx + a->y0 * b->xy + b->x0, a->x0 * b->yx + a->y0 * b->yy + b->y0 };
}
static inline void cairo_matrix_translate (cairo_matrix_t *m, double x, double y) { cairo_matrix_t t = { 1, 0, 0, 1, x, y }; cairo_matrix_multiply (m, &t, m); }
static inline void cairo_matrix_scale     (cairo_matrix_t *m, double x, double y) { cairo_matrix_t t = { x, 0, 0, y, 0, 0 }; cairo_matrix_multiply (m, &t, m); }
static inline void cairo_matrix_rotate    (cairo_matrix_t *m, double a) { cairo_matrix_t t = { cos (a), sin (a), - sin (a), cos (a), 0, 0 }; cairo_matrix_multiply (m, &t, m); }
static inline void
cairo_matrix_transform_point (const cairo_matrix_t *m, double *x, double *y)
{
  double X = *x * m->xx + *y * m->xy + m->x0;

  *y = *x * m->yx + *y * m->yy + m->y0;
  *x = X;
}
static inline void
cairo_matrix_invert (cairo_matrix_t *m)
{
  cairo_matrix_t a = *m;
  double         d = a.xx * a.yy - a.xy * a.yx;

  d = fabs (d) < 1e-20 ? 0.0 : 1.0 / d;
  cairo_matrix_init (m, a.yy * d, - a.yx * d, - a.xy * d, a.xx * d,
                     (a.xy * a.y0 - a.yy * a.x0) * d, (a.yx * a.x0 - a.xx * a.y0) * d);
}

static inline cairo_surface_t *
cairo_image_surface_create (cairo_format_t f, int w, int h)
{
  cairo_surface_t *s = g_new0 (cairo_surface_t, 1);

  s->w = w; s->h = h;
  s->data = g_new0 (uint32_t, (size_t) w * h);
  return s;
}
static inline cairo_surface_t *
cairo_recording_surface_create (cairo_content_t c, const cairo_rectangle_t *r)
{
  cairo_surface_t *s = g_new0 (cairo_surface_t, 1);

  s->x1 = s->y1 = 1e9;
  s->x2 = s->y2 = -1e9;
  return s;
}
static inline void
cairo_recording_surface_ink_extents (cairo_surface_t *s, double *x, double *y, double *w, double *h)
{
  *x = s->x1; *y = s->y1; *w = s->x2 - s->x1; *h = s->y2 - s->y1;
}
static inline void    cairo_surface_flush   (cairo_surface_t *s) {}
static inline void    cairo_surface_destroy (cairo_surface_t *s) { free (s->data); free (s); }
static inline guchar *cairo_image_surface_get_data   (cairo_surface_t *s) { return (guchar *) s->data; }
static inline int     cairo_image_surface_get_stride (cairo_surface_t *s) { return s->w * 4; }

static inline cairo_t *
cairo_create (cairo_surface_t *s)
{
  cairo_t *c = g_new0 (cairo_t, 1);

  c->surface = s;
  cairo_matrix_init_identity (&c->s[0].m);
  c->s[0].width = 2.0;
  c->s[0].source.n = 1;
  c->s[0].source.stop[0][4] = 1.0f;
  return c;
}
#define CAIRO_NOW (c->s + c->depth)
static inline void cairo_destroy (cairo_t *c) { free (c->dots); free (c); }
static inline void cairo_save    (cairo_t *c) { if (c->depth == 23) __builtin_trap (); c->s[c->depth + 1] = c->s[c->depth]; c->depth++; }
static inline void cairo_restore (cairo_t *c) { c->depth--; }
static inline void cairo_translate (cairo_t *c, double x, double y) { cairo_matrix_translate (&CAIRO_NOW->m, x, y); }
static inline void cairo_scale     (cairo_t *c, double x, double y) { cairo_matrix_scale (&CAIRO_NOW->m, x, y); }
static inline void cairo_rotate    (cairo_t *c, double a)           { cairo_matrix_rotate (&CAIRO_NOW->m, a); }
static inline void cairo_transform (cairo_t *c, const cairo_matrix_t *m) { cairo_matrix_multiply (&CAIRO_NOW->m, m, &CAIRO_NOW->m); }
static inline void cairo_set_line_width (cairo_t *c, double w)            { CAIRO_NOW->width = w; }
static inline void cairo_set_line_cap   (cairo_t *c, cairo_line_cap_t v)  { CAIRO_NOW->cap = v; }
static inline void cairo_set_line_join  (cairo_t *c, cairo_line_join_t v) { CAIRO_NOW->join = v; }
static inline void cairo_set_operator   (cairo_t *c, cairo_operator_t v)  { CAIRO_NOW->op = v; }
static inline void cairo_set_fill_rule  (cairo_t *c, cairo_fill_rule_t v) { CAIRO_NOW->rule = v; }


/*  the source  */

static inline void
cairo_pattern_add_color_stop_rgba (cairo_pattern_t *p, double at, double r, double g, double b, double a)
{
  float *s = p->stop[p->n];

  if (p->n == 8) __builtin_trap ();
  s[0] = at; s[1] = r; s[2] = g; s[3] = b; s[4] = a;
  p->n++;
}
static inline cairo_pattern_t *
cairo_pattern_create_linear (double x0, double y0, double x1, double y1)
{
  cairo_pattern_t *p = g_new0 (cairo_pattern_t, 1);

  p->kind = 1;
  p->g[0] = x0; p->g[1] = y0; p->g[2] = x1; p->g[3] = y1;
  return p;
}
/*  both circles have the same middle  */
static inline cairo_pattern_t *
cairo_pattern_create_radial (double x0, double y0, double r0, double x1, double y1, double r1)
{
  cairo_pattern_t *p = cairo_pattern_create_linear (x0, y0, r0, r1);

  p->kind = 2;
  return p;
}
static inline void cairo_pattern_destroy (cairo_pattern_t *p) { free (p); }
static inline void
cairo_set_source (cairo_t *c, const cairo_pattern_t *p)
{
  CAIRO_NOW->source         = *p;
  CAIRO_NOW->source.inverse = CAIRO_NOW->m;
  cairo_matrix_invert (&CAIRO_NOW->source.inverse);
}
static inline void
cairo_set_source_rgba (cairo_t *c, double r, double g, double b, double a)
{
  cairo_pattern_t *p = &CAIRO_NOW->source;

  p->kind = p->n = 0;
  cairo_pattern_add_color_stop_rgba (p, 0, r, g, b, a);
}

/*  the color at a pixel, multiplied with its alpha  */
static inline void
cairo_small_color (const cairo_pattern_t *p, double x, double y, float *out)
{
  const float *s = p->stop[0];
  float        t = 0.0f, mixed[5];
  int          i;

  if (p->kind)
    {
      cairo_matrix_transform_point (&p->inverse, &x, &y);
      if (p->kind == 1)
        {
          double dx = p->g[2] - p->g[0], dy = p->g[3] - p->g[1], l = dx * dx + dy * dy;

          t = l > 0.0 ? ((x - p->g[0]) * dx + (y - p->g[1]) * dy) / l : 0.0;
        }
      else
        t = (hypot (x - p->g[0], y - p->g[1]) - p->g[2]) / (p->g[3] - p->g[2]);

      if (t >= p->stop[p->n - 1][0])
        s = p->stop[p->n - 1];
      else if (t > s[0])
        for (i = 1; i < p->n; i++)
          if (t < p->stop[i][0])
            {
              const float *a = p->stop[i - 1], *b = p->stop[i];
              float        f = (t - a[0]) / (b[0] - a[0]);
              int          k;

              for (k = 0; k < 4; k++)
                mixed[k + 1] = a[k + 1] + f * (b[k + 1] - a[k + 1]);
              s = mixed;
              break;
            }
    }

  for (i = 0; i < 3; i++)
    out[i] = s[i + 1] * s[4];
  out[3] = s[4];
}


/*  paths, in pixels of the surface  */

static inline void
cairo_small_dot (cairo_t *c, double x, double y, int start)
{
  if (c->n == c->room)
    {
      c->room = MAX (256, c->room * 2);
      c->dots = realloc (c->dots, c->room * sizeof (cairo_dot_t));
      if (! c->dots) __builtin_trap ();
    }
  c->dots[c->n++] = (cairo_dot_t) { x, y, start };
}
static inline void cairo_new_sub_path (cairo_t *c) { c->open = 0; }
static inline void
cairo_line_to (cairo_t *c, double x, double y)
{
  cairo_matrix_transform_point (&CAIRO_NOW->m, &x, &y);
  cairo_small_dot (c, x, y, ! c->open);
  c->open = 1;
}
static inline void cairo_move_to (cairo_t *c, double x, double y) { c->open = 0; cairo_line_to (c, x, y); }
static inline void
cairo_close_path (cairo_t *c)
{
  int i = c->n - 1;

  if (! c->open) return;
  while (i > 0 && ! (c->dots[i].start & 1)) i--;
  c->dots[i].start |= 2;
  /*  the next line begins where this one began  */
  c->open = 0;
}
static inline void
cairo_curve_to (cairo_t *c, double x1, double y1, double x2, double y2, double x3, double y3)
{
  const cairo_matrix_t *m = &CAIRO_NOW->m;
  double                x0, y0, l;
  int                   i, n;

  if (! c->open) cairo_move_to (c, x1, y1);
  x0 = c->dots[c->n - 1].x;
  y0 = c->dots[c->n - 1].y;
  cairo_matrix_transform_point (m, &x1, &y1);
  cairo_matrix_transform_point (m, &x2, &y2);
  cairo_matrix_transform_point (m, &x3, &y3);
  l = hypot (x1 - x0, y1 - y0) + hypot (x2 - x1, y2 - y1) + hypot (x3 - x2, y3 - y2);
  n = CLAMP ((int) (sqrt (l) * 1.6) + 2, 4, 160);

  for (i = 1; i <= n; i++)
    {
      double t = (double) i / n, u = 1.0 - t, a = u * u * u, b = 3 * u * u * t, d = 3 * u * t * t, e = t * t * t;

      cairo_small_dot (c, a * x0 + b * x1 + d * x2 + e * x3, a * y0 + b * y1 + d * y2 + e * y3, 0);
    }
}
static inline void
cairo_arc (cairo_t *c, double x, double y, double r, double a1, double a2)
{
  const cairo_matrix_t *m    = &CAIRO_NOW->m;
  double                size = r * sqrt (MAX (m->xx * m->xx + m->yx * m->yx, m->xy * m->xy + m->yy * m->yy));
  int                   n, i;

  while (a2 < a1) a2 += 2.0 * G_PI;
  n = CLAMP ((int) ((sqrt (size) * 3.2 + 6.0) * (a2 - a1) / (2.0 * G_PI)) + 2, 4, 240);
  for (i = 0; i <= n; i++)
    {
      double a = a1 + (a2 - a1) * i / n;

      cairo_line_to (c, x + r * cos (a), y + r * sin (a));
    }
}
static inline void
cairo_rectangle (cairo_t *c, double x, double y, double w, double h)
{
  cairo_move_to (c, x, y);
  cairo_line_to (c, x + w, y);
  cairo_line_to (c, x + w, y + h);
  cairo_line_to (c, x, y + h);
  cairo_close_path (c);
}


/*  Every line changes how much is covered to the right of it. The sum over a row
 *  is the area that is inside.
 */
typedef struct { float *sum; int x, y, w, h; double x1, y1, x2, y2; } cairo_area_t;

static inline void
cairo_small_edge (cairo_area_t *a, double x0, double y0, double x1, double y1)
{
  double dir = 1.0, dxdy, x;
  int    y;

  if (! a->sum)
    {
      a->x1 = MIN (a->x1, MIN (x0, x1)); a->x2 = MAX (a->x2, MAX (x0, x1));
      a->y1 = MIN (a->y1, MIN (y0, y1)); a->y2 = MAX (a->y2, MAX (y0, y1));
      return;
    }
  if (y0 == y1) return;
  x0 -= a->x; x1 -= a->x; y0 -= a->y; y1 -= a->y;
  if (y0 > y1) { double t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; dir = -1.0; }
  dxdy = (x1 - x0) / (y1 - y0);
  x    = x0;
  if (y0 < 0.0) x -= y0 * dxdy;

  for (y = MAX (0, (int) floor (y0)); y < MIN (a->h, (int) ceil (y1)); y++)
    {
      float *row  = a->sum + (size_t) y * (a->w + 2);
      double dy   = MIN (y + 1.0, y1) - MAX ((double) y, y0);
      double next = x + dxdy * dy;
      double d    = dy * dir, l = MIN (x, next), r = MAX (x, next);
      int    li, ri, i;

      x = next;
      l = CLAMP (l, 0.0, a->w); r = CLAMP (r, 0.0, a->w);
      li = (int) l; ri = (int) ceil (r);

      if (ri <= li + 1)
        {
          double mid = 0.5 * (l + r) - li;

          row[li]     += d - d * mid;
          row[li + 1] += d * mid;
        }
      else
        {
          double s = 1.0 / (r - l), f = 1.0 - (l - li), a0 = 0.5 * s * f * f, am = 0.5 * s * (r - ri + 1.0) * (r - ri + 1.0);

          row[li] += d * a0;
          if (ri == li + 2)
            row[li + 1] += d * (1.0 - a0 - am);
          else
            {
              double a1 = s * (1.5 - (l - li));

              row[li + 1] += d * (a1 - a0);
              for (i = li + 2; i < ri - 1; i++) row[i] += d * s;
              row[ri - 1] += d * (1.0 - (a1 + (ri - li - 3) * s) - am);
            }
          row[ri] += d * am;
        }
    }
}

/*  a piece without dents, always in the same direction  */
static inline void
cairo_small_piece (cairo_area_t *a, const cairo_matrix_t *m, const double (*p)[2], int n)
{
  double q[40][2], area = 0.0;
  int    i;

  for (i = 0; i < n; i++)
    {
      q[i][0] = p[i][0]; q[i][1] = p[i][1];
      cairo_matrix_transform_point (m, &q[i][0], &q[i][1]);
    }
  for (i = 0; i < n; i++)
    area += q[i][0] * q[(i + 1) % n][1] - q[(i + 1) % n][0] * q[i][1];
  for (i = 0; i < n; i++)
    {
      const double *f = q[area > 0 ? i : (i + 1) % n], *t = q[area > 0 ? (i + 1) % n : i];

      cairo_small_edge (a, f[0], f[1], t[0], t[1]);
    }
}
static inline void
cairo_small_round (cairo_area_t *a, const cairo_matrix_t *m, double x, double y, double r, double size)
{
  double p[40][2];
  int    n = CLAMP ((int) (sqrt (size) * 3.0) + 6, 8, 40), i;

  for (i = 0; i < n; i++)
    {
      p[i][0] = x + r * cos (2.0 * G_PI * i / n);
      p[i][1] = y + r * sin (2.0 * G_PI * i / n);
    }
  cairo_small_piece (a, m, (const double (*)[2]) p, n);
}

static inline void
cairo_small_outline (cairo_t *c, cairo_area_t *area, int stroke)
{
  const cairo_state_t *s   = CAIRO_NOW;
  cairo_matrix_t       inv = s->m;
  double               w   = s->width / 2.0, size = w * sqrt (fabs (s->m.xx * s->m.yy - s->m.xy * s->m.yx));
  int                  i, first, last;

  cairo_matrix_invert (&inv);

  for (first = 0; first < c->n; first = last)
    {
      int closed = c->dots[first].start & 2, n = 0, k;
      double (*p)[2];

      for (last = first + 1; last < c->n && ! (c->dots[last].start & 1); last++);

      if (! stroke)
        {
          for (i = first; i < last; i++)
            {
              const cairo_dot_t *q = &c->dots[i], *r = &c->dots[i + 1 < last ? i + 1 : first];

              cairo_small_edge (area, q->x, q->y, r->x, r->y);
            }
          continue;
        }

      /*  the pen has its shape where the line was set, not on the surface  */
      p = (double (*)[2]) g_new (double, 2 * (last - first));
      for (i = first; i < last; i++)
        {
          double x = c->dots[i].x, y = c->dots[i].y;

          cairo_matrix_transform_point (&inv, &x, &y);
          if (n && hypot (x - p[n - 1][0], y - p[n - 1][1]) < w * 1e-3) continue;
          p[n][0] = x; p[n][1] = y; n++;
        }
      if (closed && n > 1 && hypot (p[0][0] - p[n - 1][0], p[0][1] - p[n - 1][1]) < w * 1e-3) n--;

      for (i = 0; i < (closed ? n : n - 1); i++)
        {
          const double *a = p[i], *b = p[(i + 1) % n];
          double        l = hypot (b[0] - a[0], b[1] - a[1]), nx = - (b[1] - a[1]) / l * w, ny = (b[0] - a[0]) / l * w;
          double        q[4][2] = { { a[0] + nx, a[1] + ny }, { b[0] + nx, b[1] + ny }, { b[0] - nx, b[1] - ny }, { a[0] - nx, a[1] - ny } };

          cairo_small_piece (area, &s->m, (const double (*)[2]) q, 4);
        }
      for (i = 0; i < n; i++)
        {
          int end = ! closed && (i == 0 || i == n - 1);

          if (end ? s->cap == CAIRO_LINE_CAP_ROUND : s->join == CAIRO_LINE_JOIN_ROUND)
            cairo_small_round (area, &s->m, p[i][0], p[i][1], w, size);
          else if (! end)
            {
              const double *a = p[(i + n - 1) % n], *b = p[i], *d = p[(i + 1) % n];
              double l1 = hypot (b[0] - a[0], b[1] - a[1]), l2 = hypot (d[0] - b[0], d[1] - b[1]);
              double n1[2] = { - (b[1] - a[1]) / l1, (b[0] - a[0]) / l1 }, n2[2] = { - (d[1] - b[1]) / l2, (d[0] - b[0]) / l2 };
              double turn = n1[0] * n2[1] - n1[1] * n2[0], side = turn > 0 ? -w : w, dot = n1[0] * n2[0] + n1[1] * n2[1];

              if (fabs (turn) < 1e-6) continue;
              k = 0;
              {
                double q[4][2] = { { b[0], b[1] }, { b[0] + n1[0] * side, b[1] + n1[1] * side } };

                k = 2;
                /*  not longer than ten times the width  */
                if (2.0 / (1.0 + dot) < 100.0)
                  {
                    q[k][0] = b[0] + (n1[0] + n2[0]) * side / (1.0 + dot);
                    q[k][1] = b[1] + (n1[1] + n2[1]) * side / (1.0 + dot);
                    k++;
                  }
                q[k][0] = b[0] + n2[0] * side; q[k][1] = b[1] + n2[1] * side; k++;
                cairo_small_piece (area, &s->m, (const double (*)[2]) q, k);
              }
            }
        }
      free (p);
    }
}

static inline void
cairo_small_put (uint32_t *to, const float *color, float cover, int clear)
{
  uint32_t v = *to, out = 0;
  float    keep = 1.0f - cover * (clear ? 1.0f : color[3]);
  int      k;

  for (k = 0; k < 4; k++)
    {
      int   shift = k == 3 ? 24 : 16 - 8 * k;
      float x     = ((v >> shift) & 255) * keep + (clear ? 0.0f : color[k] * cover * 255.0f);

      out |= (uint32_t) (CLAMP (x, 0.0f, 255.0f) + 0.5f) << shift;
    }
  *to = out;
}

static inline void
cairo_small_draw (cairo_t *c, int stroke, int keep)
{
  const cairo_state_t *s = CAIRO_NOW;
  cairo_surface_t     *t = c->surface;
  cairo_area_t         a = { NULL, 0, 0, 0, 0, 1e9, 1e9, -1e9, -1e9 };
  int                  x, y;

  if (c->n)
    cairo_small_outline (c, &a, stroke);

  if (! t->data)
    {
      if (a.x2 > a.x1 && s->op == CAIRO_OPERATOR_OVER)
        {
          t->x1 = MIN (t->x1, a.x1); t->x2 = MAX (t->x2, a.x2);
          t->y1 = MIN (t->y1, a.y1); t->y2 = MAX (t->y2, a.y2);
        }
    }
  else
    {
      int x1 = MAX (0, (int) floor (CLAMP (a.x1, -1e6, 1e6))), y1 = MAX (0, (int) floor (CLAMP (a.y1, -1e6, 1e6)));
      int x2 = MIN (t->w, (int) ceil (CLAMP (a.x2, -1e6, 1e6))), y2 = MIN (t->h, (int) ceil (CLAMP (a.y2, -1e6, 1e6)));

      if (x2 > x1 && y2 > y1)
        {
          float color[4];

          a.x = x1; a.y = y1; a.w = x2 - x1; a.h = y2 - y1;
          a.sum = g_new0 (float, (size_t) (a.w + 2) * a.h);
          cairo_small_outline (c, &a, stroke);
          cairo_small_color (&s->source, 0, 0, color);

          for (y = 0; y < a.h; y++)
            {
              const float *row = a.sum + (size_t) y * (a.w + 2);
              float        sum = 0.0f;

              for (x = 0; x < a.w; x++)
                {
                  float cover;

                  sum  += row[x];
                  cover = fabsf (sum);
                  if (! stroke && s->rule == CAIRO_FILL_RULE_EVEN_ODD) { cover = fmodf (cover, 2.0f); cover = cover > 1.0f ? 2.0f - cover : cover; }
                  if (cover < 0.002f) continue;
                  if (s->source.kind && s->op == CAIRO_OPERATOR_OVER)
                    cairo_small_color (&s->source, x + x1 + 0.5, y + y1 + 0.5, color);
                  cairo_small_put (t->data + (size_t) (y + y1) * t->w + x + x1, color, MIN (cover, 1.0f), s->op == CAIRO_OPERATOR_CLEAR);
                }
            }
          free (a.sum);
        }
    }

  if (! keep) c->n = c->open = 0;
}
static inline void cairo_fill            (cairo_t *c) { cairo_small_draw (c, 0, 0); }
static inline void cairo_fill_preserve   (cairo_t *c) { cairo_small_draw (c, 0, 1); }
static inline void cairo_stroke          (cairo_t *c) { cairo_small_draw (c, 1, 0); }
static inline void cairo_stroke_preserve (cairo_t *c) { cairo_small_draw (c, 1, 1); }

/*  one group at a time, and paint() only puts it back  */
static inline void
cairo_push_group (cairo_t *c)
{
  cairo_save (c);
  if (! c->surface->data) return;
  c->below         = c->surface->data;
  c->surface->data = g_new0 (uint32_t, (size_t) c->surface->w * c->surface->h);
}
static inline void
cairo_pop_group_to_source (cairo_t *c)
{
  cairo_restore (c);
  CAIRO_NOW->source.kind = 3;
  if (! c->surface->data) return;
  CAIRO_NOW->source.image = c->surface->data;
  c->surface->data        = c->below;
}
static inline void
cairo_paint (cairo_t *c)
{
  cairo_pattern_t *p = &CAIRO_NOW->source;
  size_t           i, n = (size_t) c->surface->w * c->surface->h;

  if (p->kind != 3 || ! p->image) return;
  for (i = 0; i < n; i++)
    if (p->image[i])
      {
        uint32_t v = p->image[i];
        float    f[4] = { ((v >> 16) & 255) / 255.0f, ((v >> 8) & 255) / 255.0f, (v & 255) / 255.0f, (v >> 24) / 255.0f };

        cairo_small_put (c->surface->data + i, f, 1.0f, 0);
      }
  free (p->image);
  p->image = NULL;
}
