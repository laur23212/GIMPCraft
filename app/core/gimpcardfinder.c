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
/* gimpcardfinder.c — Finds cards, posters and bookmarks in a photo, and scans them.
 *
 * exports: gimp_card_finder_find(), gimp_card_get_size(), gimp_card_scan()
 * used_by: app/dialogs/photo-template-dialog.c, app/tests/test-card-finder.c
 * related: app/core/gimpobjectfinder.cc — the network that outlines things
 *          app/core/gimpimage-editable.c — takes the result apart
 * rules:   any thread can call it, it only reads the picture
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | photo to template | created
 *
 * A card is something with four straight sides, seen from anywhere. The network
 * outlines what is at many places. Four lines are laid around each outline: if they
 * fit, it may be a card. Then the lines are moved to the exact edges in the photo.
 *
 * To scan it, each pixel of the flat card is looked up in the photo. The light is
 * measured where the card is empty, everything else is compared with that.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpasync.h"
#include "gimpcardfinder.h"
#include "gimpobjectfinder.h"


#define MASK_SIZE    GIMP_OBJECT_FINDER_MASK_SIZE
#define MASK_PIXELS  (MASK_SIZE * MASK_SIZE)
#define GRID         12      /*  points along the longer side               */
#define MIN_SCORE    0.60f   /*  how certain the network is                 */
#define MIN_FIT      0.90    /*  how much of the four lines is filled       */
#define MIN_AREA     0.012   /*  of the picture                             */
#define MAX_AREA     0.97
#define MAX_SIDES    22      /*  of an outline, before four are chosen      */
#define SURE         0.7     /*  the window chooses these, see GimpCard      */
#define PRINTED      0.6     /*  the score of what is on another card        */
#define MAX_THREADS  4       /*  the network needs the processor as well    */
#define N_PROFILES   48      /*  places where a side is measured            */


typedef struct
{
  gdouble x, y;
} Point;

/*  a x + b y = c, with (a, b) of length 1, which points outwards  */
typedef struct
{
  gdouble a, b, c;
} Line;


/*  outlines  */

static gint
compare_points (gconstpointer a,
                gconstpointer b)
{
  const Point *p = a;
  const Point *q = b;

  if (p->x != q->x)
    return p->x < q->x ? -1 : 1;

  return p->y < q->y ? -1 : p->y > q->y;
}

static gdouble
turn (const Point *a,
      const Point *b,
      const Point *c)
{
  return (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
}

static gdouble
polygon_area (const Point *points,
              gint         n)
{
  gdouble area = 0.0;
  gint    i;

  for (i = 0; i < n; i++)
    area += points[i].x * points[(i + 1) % n].y - points[(i + 1) % n].x * points[i].y;

  return fabs (area) / 2.0;
}

/*  The smallest shape without dents around them. @points get sorted  */
static gint
convex_hull (Point *points,
             gint   n,
             Point *hull)
{
  gint k = 0;
  gint i, start;

  qsort (points, n, sizeof (Point), compare_points);

  for (i = 0; i < n; i++)
    {
      while (k >= 2 && turn (&hull[k - 2], &hull[k - 1], &points[i]) <= 0.0)
        k--;
      hull[k++] = points[i];
    }

  for (i = n - 2, start = k + 1; i >= 0; i--)
    {
      while (k >= start && turn (&hull[k - 2], &hull[k - 1], &points[i]) <= 0.0)
        k--;
      hull[k++] = points[i];
    }

  return k - 1;
}

static gboolean
cross_lines (const Line *l,
             const Line *m,
             Point      *point)
{
  gdouble d = l->a * m->b - m->a * l->b;

  if (fabs (d) < 0.05)
    return FALSE;

  point->x = (l->c * m->b - m->c * l->b) / d;
  point->y = (l->a * m->c - m->a * l->c) / d;

  return TRUE;
}

/*  The largest connected part of a mask, without its holes. Returns its size  */
static gint
keep_largest (const gfloat *mask,
              guchar       *part)
{
  gint *stack = g_new (gint, MASK_PIXELS);
  gint *label = g_new0 (gint, MASK_PIXELS);
  gint  best  = 0;
  gint  found = 0;
  gint  n     = 0;
  gint  i, k;

  for (i = 0; i < MASK_PIXELS; i++)
    if (mask[i] > 0.0f && ! label[i])
      {
        gint top  = 0;
        gint size = 0;

        label[i]     = ++n;
        stack[top++] = i;

        while (top)
          {
            gint p = stack[--top];
            gint x = p % MASK_SIZE;
            gint y = p / MASK_SIZE;
            gint next[4] = { x > 0             ? p - 1         : -1,
                             x < MASK_SIZE - 1 ? p + 1         : -1,
                             y > 0             ? p - MASK_SIZE : -1,
                             y < MASK_SIZE - 1 ? p + MASK_SIZE : -1 };

            size++;
            for (k = 0; k < 4; k++)
              if (next[k] >= 0 && mask[next[k]] > 0.0f && ! label[next[k]])
                {
                  label[next[k]] = n;
                  stack[top++]   = next[k];
                }
          }

        if (size > best)
          {
            best  = size;
            found = n;
          }
      }

  /*  what can't be reached from the edge is a hole  */
  {
    gint top = 0;

    memset (part, 1, MASK_PIXELS);
    for (i = 0; i < MASK_SIZE; i++)
      {
        gint edge[4] = { i, MASK_PIXELS - 1 - i, i * MASK_SIZE,
                         i * MASK_SIZE + MASK_SIZE - 1 };

        for (k = 0; k < 4; k++)
          if (part[edge[k]] && (! found || label[edge[k]] != found))
            {
              part[edge[k]] = 0;
              stack[top++]  = edge[k];
            }
      }

    while (top)
      {
        gint p = stack[--top];
        gint x = p % MASK_SIZE;
        gint y = p / MASK_SIZE;
        gint next[4] = { x > 0             ? p - 1         : -1,
                         x < MASK_SIZE - 1 ? p + 1         : -1,
                         y > 0             ? p - MASK_SIZE : -1,
                         y < MASK_SIZE - 1 ? p + MASK_SIZE : -1 };

        for (k = 0; k < 4; k++)
          if (next[k] >= 0 && part[next[k]] && (! found || label[next[k]] != found))
            {
              part[next[k]] = 0;
              stack[top++]  = next[k];
            }
      }
  }

  g_free (stack);
  g_free (label);

  for (i = 0, n = 0; i < MASK_PIXELS; i++)
    n += part[i];

  return n;
}

/*  Four lines around an outline, with as little as possible between them. Round
 *  corners become sharp. All in pixels of the picture.
 */
static gboolean
fit_four_sides (const Point *hull,
                gint         n_hull,
                Point       *corners)
{
  Point   *sides = g_memdup2 (hull, n_hull * sizeof (Point));
  Line     lines[MAX_SIDES];
  gdouble  best  = G_MAXDOUBLE;
  gdouble  inner = polygon_area (hull, n_hull);
  gint     n     = n_hull;
  gint     i, j, k, l;

  /*  the corner that is missed least goes first  */
  while (n > MAX_SIDES)
    {
      gdouble least = G_MAXDOUBLE;
      gint    drop  = 0;

      for (i = 0; i < n; i++)
        {
          gdouble area = fabs (turn (&sides[(i + n - 1) % n], &sides[i],
                                     &sides[(i + 1) % n]));

          if (area < least)
            {
              least = area;
              drop  = i;
            }
        }

      memmove (sides + drop, sides + drop + 1, (n - drop - 1) * sizeof (Point));
      n--;
    }

  for (i = 0; i < n; i++)
    {
      const Point *p      = &sides[i];
      const Point *q      = &sides[(i + 1) % n];
      gdouble      length = MAX (hypot (q->x - p->x, q->y - p->y), 1e-9);

      /*  the hull goes around so that the outside is on this side  */
      lines[i].a = (q->y - p->y) / length;
      lines[i].b = (p->x - q->x) / length;
      lines[i].c = lines[i].a * p->x + lines[i].b * p->y;

      /*  nothing of it may be outside  */
      for (j = 0; j < n_hull; j++)
        lines[i].c = MAX (lines[i].c, lines[i].a * hull[j].x + lines[i].b * hull[j].y);
    }

  for (i = 0; i < n; i++)
    for (j = i + 1; j < n; j++)
      for (k = j + 1; k < n; k++)
        for (l = k + 1; l < n; l++)
          {
            const Line *chosen[4] = { &lines[i], &lines[j], &lines[k], &lines[l] };
            Point       quad[4];
            gdouble     area;
            gint        m;

            for (m = 0; m < 4; m++)
              {
                const Line *a = chosen[m];
                const Line *b = chosen[(m + 1) % 4];

                /*  they have to go around it, by less than half a turn each  */
                if (a->a * b->b - a->b * b->a < 0.2 || ! cross_lines (a, b, &quad[m]))
                  break;
              }

            if (m < 4)
              continue;

            area = polygon_area (quad, 4);
            if (area < best && area >= inner * 0.999)
              {
                best = area;
                memcpy (corners, quad, sizeof (quad));
              }
          }

  g_free (sides);

  return best < G_MAXDOUBLE;
}


/*  the exact edges  */

static void
get_pixel (const gfloat *pixels,
           gint          width,
           gint          height,
           gdouble       x,
           gdouble       y,
           gfloat       *pixel)
{
  gint    x0 = CLAMP ((gint) floor (x - 0.5), 0, width  - 2);
  gint    y0 = CLAMP ((gint) floor (y - 0.5), 0, height - 2);
  gdouble u  = CLAMP (x - 0.5 - x0, 0.0, 1.0);
  gdouble v  = CLAMP (y - 0.5 - y0, 0.0, 1.0);
  gint    c;

  for (c = 0; c < 3; c++)
    {
      const gfloat *p = pixels + 3 * ((gsize) y0 * width + x0) + c;

      pixel[c] = ((p[0]         * (1.0 - u) + p[3]             * u) * (1.0 - v) +
                  (p[3 * width] * (1.0 - u) + p[3 * width + 3] * u) * v);
    }
}

/*  Moves each side to where the colors change most, at many places along it. Most
 *  of them have to agree, others saw something that lies over the edge.
 */
static void
find_edges (const gfloat *pixels,
            gint          width,
            gint          height,
            Point        *corners,
            gdouble       band)
{
  Line sides[4];
  gint s, i;

  for (s = 0; s < 4; s++)
    {
      const Point *p      = &corners[s];
      const Point *q      = &corners[(s + 1) % 4];
      gdouble      length = MAX (hypot (q->x - p->x, q->y - p->y), 1.0);
      gdouble      tx     = (q->x - p->x) / length;
      gdouble      ty     = (q->y - p->y) / length;
      gdouble      nx     =  ty;
      gdouble      ny     = -tx;
      gint         steps  = MAX (4, (gint) ceil (band * 2.0));
      gdouble      along[N_PROFILES];
      gdouble      across[N_PROFILES];
      gdouble      weight[N_PROFILES];
      gdouble      slope  = 0.0;
      gdouble      offset = 0.0;
      gint         best   = 0;
      gint         a, b;

      for (i = 0; i < N_PROFILES; i++)
        {
          gdouble t    = (0.1 + 0.8 * (i + 0.5) / N_PROFILES) * length;
          gdouble most = 0.0;
          gint    k;

          along[i]  = t;
          across[i] = 0.0;

          for (k = -steps; k <= steps; k++)
            {
              gdouble d     = band * k / steps;
              gdouble x     = p->x + tx * t;
              gdouble y     = p->y + ty * t;
              gdouble power = 0.0;
              gfloat  in[3], out[3];
              gint    c;

              get_pixel (pixels, width, height,
                         x + nx * (d - 1.2), y + ny * (d - 1.2), in);
              get_pixel (pixels, width, height,
                         x + nx * (d + 1.2), y + ny * (d + 1.2), out);

              for (c = 0; c < 3; c++)
                power += ABS (in[c] - out[c]);

              /*  the outline was not far off  */
              power *= 1.0 - 0.5 * SQR (d / band);

              if (power > most)
                {
                  most      = power;
                  across[i] = d;
                }
            }

          weight[i] = MIN (most, 0.5);
        }

      /*  the line that most of them are on  */
      for (a = 0; a < N_PROFILES; a += 2)
        for (b = a + N_PROFILES / 4; b < N_PROFILES; b += 2)
          {
            gdouble m     = (across[b] - across[a]) / (along[b] - along[a]);
            gdouble o     = across[a] - m * along[a];
            gdouble votes = 0.0;

            if (fabs (m) > 2.5 * band / length)
              continue;

            for (i = 0; i < N_PROFILES; i++)
              if (fabs (across[i] - m * along[i] - o) < 1.0)
                votes += weight[i];

            if (votes * 1000.0 > best)
              {
                best   = votes * 1000.0;
                slope  = m;
                offset = o;
              }
          }

      /*  and then the middle of these  */
      {
        gdouble sw = 0.0, sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
        gint    n  = 0;

        for (i = 0; i < N_PROFILES; i++)
          if (fabs (across[i] - slope * along[i] - offset) < 1.2)
            {
              sw  += weight[i];
              sx  += weight[i] * along[i];
              sy  += weight[i] * across[i];
              sxx += weight[i] * along[i] * along[i];
              sxy += weight[i] * along[i] * across[i];
              n++;
            }

        if (n >= N_PROFILES / 4 && sw * sxx - sx * sx > 1e-6)
          {
            slope  = (sw * sxy - sx * sy) / (sw * sxx - sx * sx);
            offset = (sy - slope * sx) / sw;
          }
        else
          {
            slope = offset = 0.0;
          }
      }

      {
        gdouble x0 = p->x + nx * offset;
        gdouble y0 = p->y + ny * offset;
        gdouble x1 = p->x + tx * length + nx * (offset + slope * length);
        gdouble y1 = p->y + ty * length + ny * (offset + slope * length);
        gdouble l  = MAX (hypot (x1 - x0, y1 - y0), 1e-9);

        sides[s].a =  (y1 - y0) / l;
        sides[s].b = -(x1 - x0) / l;
        sides[s].c = sides[s].a * x0 + sides[s].b * y0;
      }
    }

  for (s = 0; s < 4; s++)
    {
      Point corner;

      /*  side s starts at corner s  */
      if (cross_lines (&sides[(s + 3) % 4], &sides[s], &corner) &&
          hypot (corner.x - corners[s].x, corner.y - corners[s].y) < 4.0 * band)
        corners[s] = corner;
    }
}


/*  cards  */

static gdouble
side_length (const gdouble *corners,
             gint           side)
{
  gint next = (side + 1) % 4;

  return hypot (corners[2 * next]     - corners[2 * side],
                corners[2 * next + 1] - corners[2 * side + 1]);
}

/*  Opposite sides of a card, seen from the side  */
static gboolean
is_likely (gdouble a,
           gdouble b)
{
  return MAX (a, b) < 2.0 * MIN (a, b);
}

/*  The first corner is the top left one: the side after it goes most to the right.
 *  They go around clockwise.
 */
static void
set_corners (GimpCard    *card,
             const Point *corners)
{
  gdouble best  = -G_MAXDOUBLE;
  gint    first = 0;
  gint    i;

  for (i = 0; i < 4; i++)
    {
      const Point *p = &corners[i];
      const Point *q = &corners[(i + 1) % 4];
      const Point *r = &corners[(i + 3) % 4];
      const Point *s = &corners[(i + 2) % 4];
      gdouble      x = (q->x - p->x + s->x - r->x);
      gdouble      y = (q->y - p->y + s->y - r->y);
      gdouble      right = x / MAX (hypot (x, y), 1e-9);

      if (right > best)
        {
          best  = right;
          first = i;
        }
    }

  for (i = 0; i < 4; i++)
    {
      card->corners[2 * i]     = corners[(first + i) % 4].x;
      card->corners[2 * i + 1] = corners[(first + i) % 4].y;
    }
}

/*  @m maps 0..1, 0..1 to the card in the photo  */
static void
get_map (const gdouble *c,
         gdouble       *m)
{
  gdouble dx1 = c[2] - c[4];
  gdouble dy1 = c[3] - c[5];
  gdouble dx2 = c[6] - c[4];
  gdouble dy2 = c[7] - c[5];
  gdouble sx  = c[0] - c[2] + c[4] - c[6];
  gdouble sy  = c[1] - c[3] + c[5] - c[7];
  gdouble d   = dx1 * dy2 - dx2 * dy1;
  gdouble g   = (sx * dy2 - dx2 * sy) / d;
  gdouble h   = (dx1 * sy - sx * dy1) / d;

  m[0] = c[2] - c[0] + g * c[2];
  m[1] = c[6] - c[0] + h * c[6];
  m[2] = c[0];
  m[3] = c[3] - c[1] + g * c[3];
  m[4] = c[7] - c[1] + h * c[7];
  m[5] = c[1];
  m[6] = g;
  m[7] = h;
}

static void
map_point (const gdouble *m,
           gdouble        u,
           gdouble        v,
           gdouble       *x,
           gdouble       *y)
{
  gdouble w = m[6] * u + m[7] * v + 1.0;

  *x = (m[0] * u + m[1] * v + m[2]) / w;
  *y = (m[3] * u + m[4] * v + m[5]) / w;
}

static gboolean
is_near (const gdouble *corners,
         gdouble        x,
         gdouble        y,
         gdouble        distance)
{
  gint i;

  for (i = 0; i < 4; i++)
    {
      gint j = (i + 1) % 4;

      if ((corners[2 * j] - corners[2 * i]) * (y - corners[2 * i + 1]) -
          (corners[2 * j + 1] - corners[2 * i + 1]) * (x - corners[2 * i]) <
          -distance * side_length (corners, i))
        return FALSE;
    }

  return TRUE;
}

static gdouble
card_area (const GimpCard *card)
{
  const gdouble *c = card->corners;

  return fabs ((c[4] - c[0]) * (c[7] - c[3]) - (c[5] - c[1]) * (c[6] - c[2])) / 2.0;
}

/*  How much of the smaller and how much of both together is in both  */
static void
compare_cards (const GimpCard *a,
               const GimpCard *b,
               gint            width,
               gint            height,
               gdouble        *of_smaller,
               gdouble        *of_all)
{
  gint n_a  = 0;
  gint n_b  = 0;
  gint both = 0;
  gint x, y;

  for (y = 0; y < 100; y++)
    for (x = 0; x < 100; x++)
      {
        gboolean in_a = is_near (a->corners, (x + 0.5) * width / 100.0,
                                 (y + 0.5) * height / 100.0, 0.0);
        gboolean in_b = is_near (b->corners, (x + 0.5) * width / 100.0,
                                 (y + 0.5) * height / 100.0, 0.0);

        n_a  += in_a;
        n_b  += in_b;
        both += in_a && in_b;
      }

  *of_smaller = (gdouble) both / MAX (MIN (n_a, n_b), 1);
  *of_all     = (gdouble) both / MAX (n_a + n_b - both, 1);
}

/*  How round its corners are: how far the outline stays away from them  */
static gdouble
find_radius (const Point *hull,
             gint         n_hull,
             const Point *corners)
{
  gdouble shorter = G_MAXDOUBLE;
  gdouble gaps[4];
  gint    i, j;

  for (i = 0; i < 4; i++)
    {
      const Point *p = &corners[i];
      const Point *q = &corners[(i + 1) % 4];

      shorter = MIN (shorter, hypot (q->x - p->x, q->y - p->y));

      gaps[i] = G_MAXDOUBLE;
      for (j = 0; j < n_hull; j++)
        {
          const Point *a = &hull[j];
          const Point *b = &hull[(j + 1) % n_hull];
          gdouble      l = SQR (b->x - a->x) + SQR (b->y - a->y);
          gdouble      t = l > 0.0 ? ((p->x - a->x) * (b->x - a->x) +
                                      (p->y - a->y) * (b->y - a->y)) / l : 0.0;

          t = CLAMP (t, 0.0, 1.0);
          gaps[i] = MIN (gaps[i], hypot (a->x + t * (b->x - a->x) - p->x,
                                         a->y + t * (b->y - a->y) - p->y));
        }
    }

  /*  one may be hidden below something, so the second and the third count  */
  for (i = 0; i < 3; i++)
    for (j = i + 1; j < 4; j++)
      if (gaps[j] < gaps[i])
        {
          gdouble swap = gaps[i];

          gaps[i] = gaps[j];
          gaps[j] = swap;
        }

  return (gaps[1] + gaps[2]) / 2.0 / (G_SQRT2 - 1.0) / MAX (shorter, 1.0);
}

/*  Is there a card in this answer of the network?  */
static gboolean
look_at_mask (const gfloat *mask,
              gfloat        certain,
              const gfloat *pixels,
              gint          width,
              gint          height,
              GimpCard     *card)
{
  guchar   *part  = g_new (guchar, MASK_PIXELS);
  Point    *edge  = g_new (Point, 4 * MASK_PIXELS);
  Point    *hull;
  Point     corners[4];
  gdouble   sx    = (gdouble) width  / MASK_SIZE;
  gdouble   sy    = (gdouble) height / MASK_SIZE;
  gint      area  = keep_largest (mask, part);
  gint      n     = 0;
  gint      n_hull;
  gint      border = 0;
  gdouble   fit;
  gdouble   dents;
  gint      x, y, i;
  gboolean  success = FALSE;

  if (area < MIN_AREA * MASK_PIXELS || area > MAX_AREA * MASK_PIXELS)
    goto out;

  /*  the exact place between two pixels where it ends  */
  for (y = 0; y < MASK_SIZE; y++)
    for (x = 0; x < MASK_SIZE; x++)
      {
        static const gint dx[4] = { -1, 1, 0, 0 };
        static const gint dy[4] = { 0, 0, -1, 1 };
        gint              p     = y * MASK_SIZE + x;

        if (! part[p])
          continue;

        for (i = 0; i < 4; i++)
          {
            gint    qx = x + dx[i];
            gint    qy = y + dy[i];
            gdouble t  = 0.5;

            if (qx < 0 || qy < 0 || qx >= MASK_SIZE || qy >= MASK_SIZE)
              {
                border++;
              }
            else
              {
                gfloat in  = mask[p];
                gfloat out = mask[qy * MASK_SIZE + qx];

                if (part[qy * MASK_SIZE + qx])
                  continue;

                if (in > 0.0f && out < 0.0f)
                  t = in / (in - out);
              }

            edge[n].x = (x + 0.5 + t * dx[i]) * sx;
            edge[n].y = (y + 0.5 + t * dy[i]) * sy;
            n++;
          }
      }

  hull   = g_new (Point, n + 2);
  n_hull = convex_hull (edge, n, hull);

  if (n_hull >= 4 && fit_four_sides (hull, n_hull, corners))
    {
      dents = area * sx * sy / MAX (polygon_area (hull, n_hull), 1.0);
      fit   = area * sx * sy / MAX (polygon_area (corners, 4), 1.0);

      if (fit > MIN_FIT && dents > 0.94)
        {
          card->radius = find_radius (hull, n_hull, corners);

          find_edges (pixels, width, height, corners,
                      CLAMP (MAX (sx, sy) * 2.0, 3.0, 14.0));
          set_corners (card, corners);

          card->score = (MIN (certain, 1.0f) * CLAMP ((fit - 0.8) / 0.18, 0.0, 1.0) *
                         (1.0 - 0.6 * MIN (1.0, border / (0.5 * MASK_SIZE))));

          card->fit = fit;

          /*  not only a strip of something, and not something that would have to be
           *  very close to the camera on one side
           */
          success = (MIN (side_length (card->corners, 0),
                          side_length (card->corners, 1)) > 0.06 * MAX (width, height) &&
                     is_likely (side_length (card->corners, 0),
                                side_length (card->corners, 2))                        &&
                     is_likely (side_length (card->corners, 1),
                                side_length (card->corners, 3)));
        }
    }

  g_free (hull);

 out:
  g_free (edge);
  g_free (part);

  return success;
}

static gint
compare_scores (gconstpointer a,
                gconstpointer b)
{
  gdouble d = ((const GimpCard *) b)->score - ((const GimpCard *) a)->score;

  return d > 0.0 ? 1 : d < 0.0 ? -1 : 0;
}


/*  light  */

/*  Fills what is not known from its surroundings, from coarse to fine. @size is how
 *  many channels, the last one is how well it is known.
 */
static void
spread (gfloat *map,
        gint    width,
        gint    height)
{
  gfloat *half;
  gint    w = (width  + 1) / 2;
  gint    h = (height + 1) / 2;
  gint    x, y, c;

  if (width < 2 && height < 2)
    return;

  half = g_new0 (gfloat, (gsize) w * h * 4);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      for (c = 0; c < 4; c++)
        half[4 * ((gsize) (y / 2) * w + x / 2) + c] +=
          map[4 * ((gsize) y * width + x) + c];

  /*  well known is well known, more does not help  */
  for (y = 0; y < w * h; y++)
    if (half[4 * y + 3] > 1.0f)
      {
        gfloat k = 1.0f / half[4 * y + 3];

        for (c = 0; c < 4; c++)
          half[4 * y + c] *= k;
      }

  spread (half, w, h);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gfloat  *p = map + 4 * ((gsize) y * width + x);
        gfloat   sum[4] = { 0.0f, };
        gdouble  u  = CLAMP ((x + 0.5) / 2.0 - 0.5, 0.0, w - 1.0);
        gdouble  v  = CLAMP ((y + 0.5) / 2.0 - 0.5, 0.0, h - 1.0);
        gint     x0 = (gint) u;
        gint     y0 = (gint) v;
        gint     i;

        if (p[3] >= 1.0f)
          continue;

        for (i = 0; i < 4; i++)
          {
            gint    hx = MIN (x0 + (i & 1),  w - 1);
            gint    hy = MIN (y0 + (i >> 1), h - 1);
            gdouble k  = (((i & 1)  ? u - x0 : 1.0 - u + x0) *
                          ((i >> 1) ? v - y0 : 1.0 - v + y0));

            for (c = 0; c < 4; c++)
              sum[c] += k * half[4 * ((gsize) hy * w + hx) + c];
          }

        if (sum[3] > 0.0f)
          for (c = 0; c < 3; c++)
            p[c] += (1.0f - p[3]) * sum[c] / sum[3];
        p[3] = 1.0f;
      }

  g_free (half);
}

static gint
compare_floats (gconstpointer a,
                gconstpointer b)
{
  gfloat x = *(const gfloat *) a;
  gfloat y = *(const gfloat *) b;

  return x < y ? -1 : x > y;
}

static gfloat
luminance (const gfloat *p)
{
  return 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
}

/*  Makes the empty parts of a card one color, and everything else as much lighter
 *  as they get there. @pixels are linear RGB.
 *
 *  Empty is what has the tint that is there most, and is reached from there without
 *  a jump: the light changes slowly, print does not.
 */
static gboolean
even_the_light (gfloat       *pixels,
                const guchar *hidden,
                gint          width,
                gint          height,
                gfloat       *paper)
{
  gint     scale  = MAX (1, MAX (width, height) / 420);
  gint     w      = (width  + scale - 1) / scale;
  gint     h      = (height + scale - 1) / scale;
  gsize    n      = (gsize) w * h;
  gfloat  *small  = g_new0 (gfloat, n * 4);
  gfloat  *rough  = g_new0 (gfloat, n);
  guchar  *empty  = g_new0 (guchar, n);
  gint    *stack  = g_new (gint, n);
  gfloat  *light  = g_new0 (gfloat, n * 4);
  gint    *votes  = g_new0 (gint, 64 * 64);
  gfloat  *list;
  gfloat   tint[2] = { 0.0f, };
  gboolean success = FALSE;
  gint     n_list  = 0;
  gint     best    = 0;
  gint     top     = 0;
  gint     most    = 0;
  gboolean white   = FALSE;
  gint     x, y, i, c;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gfloat       *s = small + 4 * ((gsize) (y / scale) * w + x / scale);
        const gfloat *p = pixels + 3 * ((gsize) y * width + x);

        for (c = 0; c < 3; c++)
          s[c] += p[c];
        s[3] += 1.0f;

        if (hidden[(gsize) y * width + x])
          empty[(gsize) (y / scale) * w + x / scale] = 2;
      }

  for (i = 0; i < n; i++)
    for (c = 0; c < 3; c++)
      small[4 * i + c] = MAX (small[4 * i + c] / small[4 * i + 3], 0.002f);

  /*  how much it changes from one to the next  */
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++)
      {
        gint   p    = y * w + x;
        gfloat here = luminance (small + 4 * p);
        gint   dx, dy;

        for (dy = -1; dy <= 1; dy++)
          for (dx = -1; dx <= 1; dx++)
            {
              gint q = CLAMP (y + dy, 0, h - 1) * w + CLAMP (x + dx, 0, w - 1);

              rough[p] = MAX (rough[p],
                              fabsf (logf (luminance (small + 4 * q) / here)));
              if (empty[q] == 2)
                rough[p] = 1.0f;
            }
      }

  /*  the tint which covers most of it  */
#define TINT(p, k) (logf ((p)[2 * (k)] / (p)[1]))
#define BIN(v)     CLAMP ((gint) (((v) + 2.0f) * 16.0f), 0, 63)
  for (i = 0; i < n; i++)
    if (rough[i] < 0.06f && luminance (small + 4 * i) > 0.03f)
      {
        gint bin = (BIN (TINT (small + 4 * i, 0)) * 64 + BIN (TINT (small + 4 * i, 1)));

        if (++votes[bin] > most)
          {
            most = votes[bin];
            best = bin;
          }
      }

  if (most < 0.04 * n)
    goto out;

  for (c = 0; c < 2; c++)
    {
      gdouble sum   = 0.0;
      gint    count = 0;

      for (i = 0; i < n; i++)
        if (rough[i] < 0.06f && luminance (small + 4 * i) > 0.03f &&
            abs (BIN (TINT (small + 4 * i, 0)) - best / 64) <= 1  &&
            abs (BIN (TINT (small + 4 * i, 1)) - best % 64) <= 1)
          {
            sum += TINT (small + 4 * i, c);
            count++;
          }

      tint[c] = sum / MAX (count, 1);
    }

  /*  shadows are a bit bluer, the sun is a bit yellower  */
#define HAS_TINT(p) (fabsf (TINT (p, 0) - tint[0]) < 0.16f && \
                     fabsf (TINT (p, 1) - tint[1]) < 0.20f)
  /*  the seeds are as light as most of it  */
  list = g_new (gfloat, n);
  for (i = 0; i < n; i++)
    if (rough[i] < 0.04f && HAS_TINT (small + 4 * i))
      list[n_list++] = luminance (small + 4 * i);

  if (n_list > 0.04 * n)
    {
      gfloat middle;

      qsort (list, n_list, sizeof (gfloat), compare_floats);
      middle = list[n_list / 2];

      for (i = 0; i < n; i++)
        if (rough[i] < 0.04f && HAS_TINT (small + 4 * i) &&
            fabsf (logf (luminance (small + 4 * i) / middle)) < 0.15f)
          {
            empty[i]     = 1;
            stack[top++] = i;
          }

      while (top)
        {
          gint p = stack[--top];
          gint k;

          for (k = 0; k < 4; k++)
            {
              gint qx = p % w + (k == 0) - (k == 1);
              gint qy = p / w + (k == 2) - (k == 3);
              gint q  = qy * w + qx;

              if (qx < 0 || qy < 0 || qx >= w || qy >= h || empty[q])
                continue;

              /*  the tint of the light may change as well, but slowly  */
              if (rough[q] < 0.09f &&
                  fabsf (TINT (small + 4 * q, 0) - TINT (small + 4 * p, 0)) < 0.02f &&
                  fabsf (TINT (small + 4 * q, 1) - TINT (small + 4 * p, 1)) < 0.02f &&
                  fabsf (TINT (small + 4 * q, 0) - tint[0]) < 0.30f &&
                  fabsf (TINT (small + 4 * q, 1) - tint[1]) < 0.45f)
                {
                  empty[q]     = 1;
                  stack[top++] = q;
                }
            }
        }

      n_list = 0;
      for (i = 0; i < n; i++)
        if (empty[i] == 1)
          {
            list[n_list++] = luminance (small + 4 * i);
            for (c = 0; c < 3; c++)
              light[4 * i + c] = small[4 * i + c];
            light[4 * i + 3] = 1.0f;
          }

      /*  the card is as light as in the sun, not as in the brightest spot  */
      qsort (list, n_list, sizeof (gfloat), compare_floats);
      middle = list[(gint) (n_list * 0.85)];

      for (c = 0; c < 3; c++)
        {
          gdouble sum   = 0.0;
          gint    count = 0;

          for (i = 0; i < n; i++)
            if (empty[i] == 1 && fabsf (logf (luminance (small + 4 * i) / middle)) < 0.08f)
              {
                sum += small[4 * i + c];
                count++;
              }

          paper[c] = sum / MAX (count, 1);
        }

      spread (light, w, h);
      success = TRUE;

      /*  a white card is never quite white in a photo  */
      {
        gfloat most_of  = MAX (MAX (paper[0], paper[1]), paper[2]);
        gfloat least_of = MIN (MIN (paper[0], paper[1]), paper[2]);

        /*  or the light was warm, or the shadow blue. Pink is pink  */
        white = (most_of > 0.35f &&
                 (least_of > 0.93f * most_of ||
                  (least_of > 0.74f * most_of && paper[1] > 0.93f * most_of)));
      }

      for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
          {
            gfloat  *p  = pixels + 3 * ((gsize) y * width + x);
            gdouble  u  = CLAMP ((x + 0.5) / scale - 0.5, 0.0, w - 1.0);
            gdouble  v  = CLAMP ((y + 0.5) / scale - 0.5, 0.0, h - 1.0);
            gint     x0 = (gint) u;
            gint     y0 = (gint) v;
            gint     x1 = MIN (x0 + 1, w - 1);
            gint     y1 = MIN (y0 + 1, h - 1);

            u -= x0;
            v -= y0;

            for (c = 0; c < 3; c++)
              {
                gdouble l = ((light[4 * ((gsize) y0 * w + x0) + c] * (1.0 - u) +
                              light[4 * ((gsize) y0 * w + x1) + c] * u) * (1.0 - v) +
                             (light[4 * ((gsize) y1 * w + x0) + c] * (1.0 - u) +
                              light[4 * ((gsize) y1 * w + x1) + c] * u) * v);

                p[c] *= CLAMP ((white ? 1.0 : paper[c]) / MAX (l, 1e-4), 0.3, 5.0);
              }
          }

      if (white)
        paper[0] = paper[1] = paper[2] = 1.0f;
    }

  g_free (list);

 out:
  g_free (votes);
  g_free (light);
  g_free (stack);
  g_free (empty);
  g_free (rough);
  g_free (small);

  return success;
}

/*  Takes away what is only at the edge of the card, and does not go on in it: that is
 *  from behind it, no edge is exact. The same for what is below other things.
 */
static void
clean_edges (gfloat       *pixels,
             const guchar *hidden,
             gint          width,
             gint          height,
             const gfloat *paper)
{
  gsize   n     = (gsize) width * height;
  guchar *other = g_new0 (guchar, n);
  gint   *stack = g_new (gint, n);
  gint   *found = g_new (gint, n);
  gint    strip = MAX (3, MIN (width, height) / 40);
  gsize   i;
  gint    c;

  for (i = 0; i < n; i++)
    {
      gfloat away = 0.0f;

      for (c = 0; c < 3; c++)
        away = MAX (away, fabsf (sqrtf (MAX (pixels[3 * i + c], 0.0f)) -
                                 sqrtf (paper[c])));

      other[i] = ! hidden[i] && away > 0.03f;
    }

  for (i = 0; i < n; i++)
    {
      gint     x       = i % width;
      gint     y       = i / width;
      gint     top     = 0;
      gint     n_found = 0;
      gboolean drop    = TRUE;

      if (other[i] != 1 ||
          (x > 1 && y > 1 && x < width - 2 && y < height - 2))
        continue;

      other[i]     = 2;
      stack[top++] = i;

      while (top)
        {
          gint p = stack[--top];
          gint k;

          x = p % width;
          y = p / width;

          found[n_found++] = p;
          if (MIN (MIN (x, y), MIN (width - 1 - x, height - 1 - y)) >= strip)
            drop = FALSE;

          for (k = 0; k < 4; k++)
            {
              gint qx = x + (k == 0) - (k == 1);
              gint qy = y + (k == 2) - (k == 3);

              if (qx >= 0 && qy >= 0 && qx < width && qy < height &&
                  other[(gsize) qy * width + qx] == 1)
                {
                  other[(gsize) qy * width + qx] = 2;
                  stack[top++] = qy * width + qx;
                }
            }
        }

      if (drop)
        while (n_found)
          {
            gint p = found[--n_found];

            for (c = 0; c < 3; c++)
              pixels[3 * (gsize) p + c] = paper[c];
          }
    }

  g_free (found);
  g_free (stack);
  g_free (other);
}

/*  What another thing hides becomes like its surroundings  */
static void
fill_hidden (gfloat       *pixels,
             const guchar *hidden,
             gint          width,
             gint          height)
{
  gsize   n   = (gsize) width * height;
  gfloat *map = g_new (gfloat, n * 4);
  gsize   i;
  gint    c;

  for (i = 0; i < n; i++)
    {
      for (c = 0; c < 3; c++)
        map[4 * i + c] = hidden[i] ? 0.0f : pixels[3 * i + c];
      map[4 * i + 3] = hidden[i] ? 0.0f : 1.0f;
    }

  spread (map, width, height);

  for (i = 0; i < n; i++)
    if (hidden[i])
      for (c = 0; c < 3; c++)
        pixels[3 * i + c] = map[4 * i + c];

  g_free (map);
}


/*  What the network says about one place, and the cards in it  */
typedef struct
{
  gfloat    scores[GIMP_OBJECT_FINDER_ANSWERS];
  gfloat   *masks;
  gboolean  found[GIMP_OBJECT_FINDER_ANSWERS];
  GimpCard  cards[GIMP_OBJECT_FINDER_ANSWERS];
} Answer;

typedef struct
{
  gfloat *pixels;
  gint    width;
  gint    height;
  Answer *answers;
} Search;

static void
look_at_answer (gpointer data,
                gpointer user_data)
{
  Answer       *answer = data;
  const Search *search = user_data;
  gint          i;

  for (i = 0; i < GIMP_OBJECT_FINDER_ANSWERS; i++)
    answer->found[i] = (answer->scores[i] >= MIN_SCORE &&
                        look_at_mask (answer->masks + i * MASK_PIXELS,
                                      answer->scores[i], search->pixels,
                                      search->width, search->height,
                                      &answer->cards[i]));

  g_clear_pointer (&answer->masks, g_free);
}


/*  public functions  */

GArray *
gimp_card_finder_find (GeglBuffer *picture,
                       GimpAsync  *async,
                       gint       *percent)
{
  GArray     *cards   = g_array_new (FALSE, TRUE, sizeof (GimpCard));
  gint        width   = gegl_buffer_get_width  (picture);
  gint        height  = gegl_buffer_get_height (picture);
  gint        columns = MAX (4, GRID * width  / MAX (width, height));
  gint        rows    = MAX (4, GRID * height / MAX (width, height));
  GThreadPool *pool;
  GeglBuffer  *reduced;
  Search       search;
  gint         i, j, k;

  if (! gimp_object_finder_is_available () || width < 16 || height < 16)
    return cards;

  reduced = gimp_object_finder_reduce (picture);

  search.width   = width;
  search.height  = height;
  search.pixels  = g_new (gfloat, (gsize) width * height * 3);
  search.answers = g_new0 (Answer, columns * rows);

  pool = g_thread_pool_new (look_at_answer, &search,
                            CLAMP ((gint) g_get_num_processors () / 2,
                                   1, MAX_THREADS), FALSE, NULL);

  gegl_buffer_get (picture, gegl_buffer_get_extent (picture), 1.0,
                   babl_format ("R'G'B' float"), search.pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  /*  the next question is asked while the last answer is looked at  */
  for (k = 0; k < columns * rows; k++)
    {
      Answer  *answer   = &search.answers[k];
      gdouble  point[2] = { (k % columns + 0.5) * 1000.0 / columns,
                            (k / columns + 0.5) * 1000.0 / rows };

      if (async && gimp_async_is_canceled (async))
        break;

      if (percent)
        g_atomic_int_set (percent, 100 * k / (columns * rows));

      answer->masks = g_new (gfloat, GIMP_OBJECT_FINDER_ANSWERS * MASK_PIXELS);

      if (! gimp_object_finder_ask (reduced, GEGL_RECTANGLE (0, 0, 1000, 1000),
                                    point, 1, 0, answer->scores, answer->masks))
        {
          g_clear_pointer (&answer->masks, g_free);
          break;
        }

      g_thread_pool_push (pool, answer, NULL);
    }

  g_thread_pool_free (pool, FALSE, TRUE);

  for (k = 0; k < columns * rows; k++)
    {
      for (i = 0; i < GIMP_OBJECT_FINDER_ANSWERS; i++)
        {
          GimpCard card = search.answers[k].cards[i];

          if (! search.answers[k].found[i])
            continue;

          for (j = 0; j < cards->len; j++)
            {
              GimpCard *other = &g_array_index (cards, GimpCard, j);
              gdouble   of_smaller, of_all;

              compare_cards (&card, other, width, height, &of_smaller, &of_all);
              if (of_all > 0.8)
                {
                  if (card.score > other->score)
                    *other = card;
                  break;
                }
            }

          if (j == cards->len)
            g_array_append_val (cards, card);
        }
    }

  /*  A photo or a field that is printed on a card looks like a card as well. It
   *  stays behind those that are surely cards, but one can still choose it
   */
  for (i = 0; i < cards->len; i++)
    for (j = 0; j < cards->len; j++)
      {
        GimpCard *inner = &g_array_index (cards, GimpCard, i);
        GimpCard *outer = &g_array_index (cards, GimpCard, j);
        gdouble   of_smaller, of_all;

        if (i == j || outer->score < SURE || inner->score < PRINTED ||
            card_area (inner) >= card_area (outer))
          continue;

        compare_cards (inner, outer, width, height, &of_smaller, &of_all);
        if (of_smaller > 0.9)
          inner->score = PRINTED;
      }

  g_array_sort (cards, compare_scores);

  g_free (search.answers);
  g_free (search.pixels);
  g_object_unref (reduced);

  return cards;
}

void
gimp_card_get_size (const GimpCard *card,
                    gint            picture_width,
                    gint            picture_height,
                    gint           *width,
                    gint           *height)
{
  /*  long to short. What people print, and what websites want  */
  static const gdouble shapes[] = { 1.0, 1.25, 1.2941, 4.0 / 3.0, 1.4, G_SQRT2, 1.5,
                                    1.545, 1.75, 16.0 / 9.0, 2.0, 3.0 };
  const gdouble *c      = card->corners;
  gdouble        across = (side_length (c, 0) + side_length (c, 2)) / 2.0;
  gdouble        down   = (side_length (c, 1) + side_length (c, 3)) / 2.0;
  gdouble        plain  = across / MAX (down, 1.0);
  gdouble        ratio  = plain;
  gdouble        longer;
  gdouble        shape;
  gint           i;

  /*  the corners, as the camera sees them: 1 and 2 in the first row, 3 and 4 below.
   *  Zhang and He, "Whiteboard scanning and image enhancement"
   */
  {
    static const gint order[4] = { 0, 1, 3, 2 };
    gdouble           p[4][3];
    gdouble           n2[3], n3[3];
    gdouble           k2, k3, f2;
    gdouble           a[3], b[3];

    for (i = 0; i < 4; i++)
      {
        p[i][0] = c[2 * order[i]]     - picture_width  / 2.0;
        p[i][1] = c[2 * order[i] + 1] - picture_height / 2.0;
        p[i][2] = 1.0;
      }

#define CROSS(r, u, v) G_STMT_START {                  \
      (r)[0] = (u)[1] * (v)[2] - (u)[2] * (v)[1];      \
      (r)[1] = (u)[2] * (v)[0] - (u)[0] * (v)[2];      \
      (r)[2] = (u)[0] * (v)[1] - (u)[1] * (v)[0]; } G_STMT_END
#define DOT(u, v) ((u)[0] * (v)[0] + (u)[1] * (v)[1] + (u)[2] * (v)[2])

    CROSS (a, p[0], p[3]);
    CROSS (b, p[1], p[3]);
    k2 = DOT (a, p[2]) / DOT (b, p[2]);
    CROSS (b, p[2], p[3]);
    k3 = DOT (a, p[1]) / DOT (b, p[1]);

    for (i = 0; i < 3; i++)
      {
        n2[i] = k2 * p[1][i] - p[0][i];
        n3[i] = k3 * p[2][i] - p[0][i];
      }

    /*  without a vanishing point it is seen from far away, that says nothing  */
    if (fabs (n2[2]) > 0.02 && fabs (n3[2]) > 0.02)
      {
        f2 = -(n2[0] * n3[0] + n2[1] * n3[1]) / (n2[2] * n3[2]);

        /*  lenses from very wide to long  */
        if (f2 > SQR (0.4 * MAX (picture_width, picture_height)) &&
            f2 < SQR (8.0 * MAX (picture_width, picture_height)))
          ratio = sqrt (((SQR (n2[0]) + SQR (n2[1])) / f2 + SQR (n2[2])) /
                        ((SQR (n3[0]) + SQR (n3[1])) / f2 + SQR (n3[2])));
      }
  }

  /*  a part of a photo does not show where the middle was  */
  if (! (ratio > plain * 0.7 && ratio < plain * 1.45))
    ratio = plain;

  shape = MAX (ratio, 1.0 / ratio);
  for (i = 0; i < G_N_ELEMENTS (shapes); i++)
    if (fabs (shape / shapes[i] - 1.0) < 0.02)
      {
        shape = shapes[i];
        break;
      }

  /*  texts are drawn again, they need some room  */
  longer  = CLAMP (MAX (MAX (side_length (c, 0), side_length (c, 2)),
                        MAX (side_length (c, 1), side_length (c, 3))),
                   1800.0, 4000.0);

  *width  = ROUND (ratio >= 1.0 ? longer : longer / shape);
  *height = ROUND (ratio >= 1.0 ? longer / shape : longer);
}

GeglBuffer *
gimp_card_scan (GeglBuffer     *picture,
                const GimpCard *card,
                const GArray   *cards,
                gint            width,
                gint            height,
                gboolean        even_light)
{
  const Babl  *format  = babl_format ("RGB float");
  GeglSampler *sampler = gegl_buffer_sampler_new (picture, format,
                                                  GEGL_SAMPLER_CUBIC);
  GeglBuffer  *buffer;
  gfloat      *pixels  = g_new (gfloat, (gsize) width * height * 3);
  guchar      *hidden  = g_new0 (guchar, (gsize) width * height);
  gfloat       paper[3];
  gboolean     covered = FALSE;
  gdouble      map[8];
  gdouble      shorter = MIN (width, height);
  gdouble      radius  = card->radius > 0.02 ? card->radius * shorter * 1.15 : 0.0;
  gdouble      inset   = 1.0;
  gint         steps;
  gint         x, y;

  get_map (card->corners, map);

  /*  the edge itself is half of what is behind it  */
  inset = 2.0 * shorter / MAX (MIN (side_length (card->corners, 0),
                                    side_length (card->corners, 1)), 1.0);

  /*  a large photo of a small card: several pixels become one  */
  steps = CLAMP ((gint) ceil (MAX (side_length (card->corners, 0) / width,
                                   side_length (card->corners, 1) / height)), 1, 4);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gfloat  *p   = pixels + 3 * ((gsize) y * width + x);
        gdouble  cx  = CLAMP (x + 0.5, inset, width  - inset);
        gdouble  cy  = CLAMP (y + 0.5, inset, height - inset);
        gdouble  sum[3] = { 0.0, };
        gint     i, j, c;

        /*  outside of a round corner is what is just inside of it  */
        if (radius > 0.0)
          {
            gdouble r  = radius;
            gdouble mx = CLAMP (cx, r, width  - r);
            gdouble my = CLAMP (cy, r, height - r);
            gdouble d  = hypot (cx - mx, cy - my);

            if (cx != mx && cy != my && d > r - inset)
              {
                cx = mx + (cx - mx) * (r - inset) / d;
                cy = my + (cy - my) * (r - inset) / d;
              }
          }

        for (j = 0; j < steps; j++)
          for (i = 0; i < steps; i++)
            {
              gfloat  pixel[3];
              gdouble px, py;

              map_point (map,
                         (cx - 0.5 + (i + 0.5) / steps) / width,
                         (cy - 0.5 + (j + 0.5) / steps) / height, &px, &py);
              gegl_sampler_get (sampler, px, py, NULL, pixel, GEGL_ABYSS_CLAMP);

              for (c = 0; c < 3; c++)
                sum[c] += pixel[c];
            }

        for (c = 0; c < 3; c++)
          p[c] = MAX (sum[c] / (steps * steps), 0.0);

        /*  another card lies on it  */
        for (i = 0; cards && i < cards->len; i++)
          {
            const GimpCard *other = &g_array_index (cards, GimpCard, i);
            gdouble         px, py;

            if (other == card || other->fit <= card->fit)
              continue;

            map_point (map, cx / width, cy / height, &px, &py);
            if (is_near (other->corners, px, py, 2.5))
              hidden[(gsize) y * width + x] = covered = TRUE;
          }
      }

  g_object_unref (sampler);

  if (even_light && even_the_light (pixels, hidden, width, height, paper))
    clean_edges (pixels, hidden, width, height, paper);

  if (covered)
    fill_hidden (pixels, hidden, width, height);

  g_free (hidden);

  buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                            babl_format ("R'G'B'A u8"));
  gegl_buffer_set (buffer, NULL, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  return buffer;
}
