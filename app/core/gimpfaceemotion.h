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

/* gimpfaceemotion.h — Feelings that look real: the muscles of a face move its
 * points, the skin between them follows, and gets the folds that belong to it.
 *
 * exports: emotion_init(), emotion_clear(), emotion_reshape(), emotion_paint()
 * used_by: app/core/gimpfaceeffects.c, which includes it after its helpers
 * rules:   Less is more: what goes further than a real face looks uncanny.
 *          Everything is measured in eye distances, in the frame of the face.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-28 | real feelings | created
 */

#pragma once

#define N_EMOTIONS    4      /*  smile, surprised, sad, angry          */
#define EMOTION_STEP  0.03   /*  of the grid                           */
#define EMOTION_X     2.7    /*  the grid goes from - to +             */
#define EMOTION_TOP  -2.4
#define EMOTION_DOWN  3.6
#define EMOTION_MAX   192    /*  points                                */
#define N_LIP         11     /*  points of the opening, each half      */


typedef struct
{
  gint16 left, right;            /*  the same one in the middle        */
  gint8  move[N_EMOTIONS][2];    /*  1/100: outwards, down             */
} Muscle;

static const Muscle muscles[] =
{
  /*  eyebrows: the upper and the lower edge  */
  {  70, 300, { {  0,   0 }, {  0, -10 }, {  0,   3 }, { -1,  -1 } } },
  {  63, 293, { {  0,   0 }, {  0, -14 }, {  0,   0 }, { -1,   2 } } },
  { 105, 334, { {  0,   0 }, {  0, -16 }, { -1,  -4 }, { -2,   5 } } },
  {  66, 296, { {  0,   0 }, {  0, -15 }, { -2,  -9 }, { -4,   8 } } },
  { 107, 336, { {  0,   0 }, {  0, -13 }, { -3, -12 }, { -5,   9 } } },
  {  46, 276, { {  0,   0 }, {  0,  -9 }, {  0,   3 }, { -1,  -1 } } },
  {  53, 283, { {  0,   0 }, {  0, -13 }, {  0,   1 }, { -1,   2 } } },
  {  52, 282, { {  0,   0 }, {  0, -15 }, { -1,  -3 }, { -2,   5 } } },
  {  65, 295, { {  0,   0 }, {  0, -14 }, { -2,  -8 }, { -4,   8 } } },
  {  55, 285, { {  0,   0 }, {  0, -12 }, { -3, -11 }, { -5,   9 } } },

  /*  eyelids  */
  {  33, 263, { {  0,   0 }, {  0,   0 }, {  0,   1 }, {  0,   0 } } },
  { 133, 362, { {  0,   0 }, {  0,   0 }, {  0,   0 }, {  0,   0 } } },
  { 160, 387, { {  0,   1 }, {  0,  -3 }, {  0,   3 }, {  0,   0 } } },
  { 159, 386, { {  0,   1 }, {  0,  -4 }, {  0,   2 }, {  0,   1 } } },
  { 158, 385, { {  0,   1 }, {  0,  -4 }, {  0,   2 }, {  0,   2 } } },
  { 144, 373, { {  0,  -4 }, {  0,   1 }, {  0,   0 }, {  0,  -2 } } },
  { 145, 374, { {  0,  -4 }, {  0,   1 }, {  0,   0 }, {  0,  -2 } } },
  { 153, 380, { {  0,  -3 }, {  0,   1 }, {  0,   0 }, {  0,  -2 } } },

  /*  lips: their outer edge  */
  {  61, 291, { { 13, -15 }, { -8,   4 }, { -1,   5 }, { -2,   2 } } },
  { 185, 409, { { 11, -12 }, { -6,   0 }, {  0,   3 }, { -2,   2 } } },
  {  40, 270, { {  8,  -7 }, { -4,  -2 }, {  0,   1 }, { -1,   2 } } },
  {  39, 269, { {  5,  -2 }, { -2,  -3 }, {  0,  -1 }, {  0,   2 } } },
  {  37, 267, { {  2,   1 }, { -1,  -3 }, {  0,  -2 }, {  0,   2 } } },
  {   0,   0, { {  0,   2 }, {  0,  -3 }, {  0,  -2 }, {  0,   2 } } },
  { 146, 375, { { 11, -11 }, { -6,   9 }, {  0,   4 }, { -2,   0 } } },
  {  91, 321, { {  8,  -6 }, { -4,  13 }, {  0,   2 }, { -1,  -2 } } },
  { 181, 405, { {  5,  -1 }, { -1,  15 }, {  0,   0 }, {  0,  -3 } } },
  {  84, 314, { {  2,   1 }, {  0,  16 }, {  0,  -1 }, {  0,  -3 } } },
  {  17,  17, { {  0,   1 }, {  0,  16 }, {  0,  -2 }, {  0,  -3 } } },

  /*  and where they meet  */
  {  78, 308, { { 13, -15 }, { -7,   4 }, { -1,   5 }, { -2,   1 } } },
  { 191, 415, { { 11, -12 }, { -5,   0 }, {  0,   4 }, { -1,   1 } } },
  {  80, 310, { {  8,  -8 }, { -3,  -2 }, {  0,   1 }, { -1,   0 } } },
  {  81, 311, { {  5,  -4 }, { -1,  -3 }, {  0,  -1 }, {  0,   0 } } },
  {  82, 312, { {  2,  -1 }, {  0,  -3 }, {  0,  -2 }, {  0,   0 } } },
  {  13,  13, { {  0,   0 }, {  0,  -3 }, {  0,  -2 }, {  0,   0 } } },
  {  95, 324, { { 11, -12 }, { -5,   9 }, {  0,   4 }, { -1,   1 } } },
  {  88, 318, { {  8,  -8 }, { -3,  13 }, {  0,   1 }, { -1,   0 } } },
  { 178, 402, { {  5,  -4 }, { -1,  15 }, {  0,  -1 }, {  0,   0 } } },
  {  87, 317, { {  2,  -1 }, {  0,  16 }, {  0,  -2 }, {  0,   0 } } },
  {  14,  14, { {  0,   0 }, {  0,  16 }, {  0,  -2 }, {  0,   0 } } },

  /*  nose, and between the eyebrows  */
  {   1,   1, { {  0,   0 }, {  0,  -1 }, {  0,   0 }, {  0,  -1 } } },
  {   6,   6, { {  0,   0 }, {  0,   0 }, {  0,   0 }, {  0,   1 } } },
  { 168, 168, { {  0,   0 }, {  0,  -2 }, {  0,  -1 }, {  0,   3 } } },
  {   9,   9, { {  0,   0 }, {  0, -10 }, {  0,  -8 }, {  0,   7 } } },
  {  98, 327, { {  2,  -1 }, {  0,   0 }, {  0,   0 }, {  1,  -1 } } },
  { 129, 358, { {  3,  -2 }, {  0,   0 }, {  0,   0 }, {  2,  -2 } } },

  /*  cheeks  */
  { 117, 346, { {  0,  -5 }, {  0,   1 }, {  0,   0 }, {  0,  -1 } } },
  {  50, 280, { {  2,  -8 }, {  0,   2 }, {  0,   0 }, {  0,  -1 } } },
  { 205, 425, { {  4,  -9 }, { -2,   3 }, {  0,   1 }, {  0,  -1 } } },
  { 187, 411, { {  6,  -8 }, { -2,   4 }, {  0,   1 }, {  0,   0 } } },
  { 207, 427, { {  7,  -8 }, { -3,   7 }, {  0,   1 }, {  0,   0 } } },

  /*  the jaw  */
  { 200, 200, { {  0,   1 }, {  0,  16 }, {  0,  -3 }, {  0,  -2 } } },
  { 152, 152, { {  0,   1 }, {  0,  15 }, {  0,  -1 }, {  0,   0 } } },
  { 148, 377, { {  0,   1 }, {  0,  15 }, {  0,  -1 }, {  0,   0 } } },
  { 176, 400, { {  0,   1 }, {  0,  14 }, {  0,   0 }, {  0,   0 } } },
  { 149, 378, { {  1,   0 }, { -1,  13 }, {  0,   0 }, {  0,   0 } } },
  { 150, 379, { {  1,   0 }, { -1,  11 }, {  0,   0 }, {  0,   0 } } },
  { 136, 365, { {  2,   0 }, { -2,   8 }, {  0,   0 }, {  0,   0 } } },
  { 172, 397, { {  2,   0 }, { -2,   5 }, {  0,   0 }, {  0,   0 } } },
  {  58, 288, { {  1,   0 }, { -1,   2 }, {  0,   0 }, {  0,   0 } } },

  /*  the forehead, and what does not move  */
  { 108, 337, { {  0,   0 }, {  0,  -6 }, {  0,  -5 }, {  0,   3 } } },
  {  69, 299, { {  0,   0 }, {  0,  -5 }, {  0,  -2 }, {  0,   2 } } },
  { 151, 151, { {  0,   0 }, {  0,  -6 }, {  0,  -5 }, {  0,   3 } } },
  { 132, 361, { { 0, 0 }, { 0, 1 }, { 0, 0 }, { 0, 0 } } },
  {  93, 323, { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } } },
  { 234, 454, { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } } },
  { 162, 389, { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } } },
  {  54, 284, { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } } },
  { 109, 338, { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } } }
};

/*  the opening of the mouth, from the left to the right  */
static const gint16 lip_up[N_LIP] =
{  78, 191,  80,  81,  82,  13, 312, 311, 310, 415, 308 };
static const gint16 lip_low[N_LIP] =
{  78,  95,  88, 178,  87,  14, 317, 402, 318, 324, 308 };

typedef struct
{
  gdouble  amount[N_EMOTIONS];
  gfloat  *grid;                 /*  how far away the skin comes from  */
  gint     columns, rows;

  /*  where everything is afterwards  */
  Point    corner[2];
  Point    wing[2];
  Point    brow_in[2];
  Point    brow_top;
  Point    up[N_LIP];
  Point    low[N_LIP];
  gdouble  inside;               /*  a mouth that was closed is open   */
  gfloat   lip[3];
  gdouble  unit;
} Emotion;


static inline gdouble
emotion_kernel (gdouble r2)
{
  return r2 > 1e-12 ? 0.5 * r2 * log (r2) : 0.0;
}

/*  Solves it for the two columns at the right, FALSE if there is no solution  */
static gboolean
emotion_solve (gdouble *m,
               gint     n)
{
  const gint w = n + 2;
  gint       i, j, k;

  for (i = 0; i < n; i++)
    {
      gint best = i;

      for (j = i + 1; j < n; j++)
        if (fabs (m[j * w + i]) > fabs (m[best * w + i]))
          best = j;

      if (fabs (m[best * w + i]) < 1e-12)
        return FALSE;

      if (best != i)
        for (k = i; k < w; k++)
          {
            gdouble t = m[i * w + k];

            m[i * w + k]    = m[best * w + k];
            m[best * w + k] = t;
          }

      for (j = i + 1; j < n; j++)
        {
          gdouble f = m[j * w + i] / m[i * w + i];

          if (f != 0.0)
            for (k = i; k < w; k++)
              m[j * w + k] -= f * m[i * w + k];
        }
    }

  for (i = n - 1; i >= 0; i--)
    for (k = n; k < w; k++)
      {
        for (j = i + 1; j < n; j++)
          m[i * w + k] -= m[i * w + j] * m[j * w + k];
        m[i * w + k] /= m[i * w + i];
      }

  return TRUE;
}

static Point
emotion_move (const Emotion *emotion,
              const Head    *head,
              const Muscle  *muscle,
              gint           side,
              Point          p)
{
  gdouble out   = muscle->left == muscle->right ? 0.0 : (side ? 1.0 : -1.0);
  /*  the half that is turned away is narrower  */
  gdouble width = CLAMP (fabs (head->corner[side].x - head->upper.x) / 0.4,
                         0.4, 1.25);
  gint    e;

  for (e = 0; e < N_EMOTIONS; e++)
    {
      /*  no face is the same on both sides  */
      gdouble t = emotion->amount[e] * (side ? 1.0 : 0.92) / 100.0;

      p.x += out * width * t * muscle->move[e][0];
      p.y += emotion->unit * t * muscle->move[e][1];
    }

  return p;
}

static void
emotion_clear (Emotion *emotion)
{
  g_clear_pointer (&emotion->grid, g_free);
}

/*  Returns FALSE if there is nothing to do  */
static gboolean
emotion_init (Emotion        *emotion,
              const Head     *head,
              const GimpFace *face)
{
  Point    to[EMOTION_MAX];
  Point    from[EMOTION_MAX];
  gdouble *m;
  gdouble  sum = 0.0;
  gint     n   = 0;
  gint     w, i, j, side;

  memset (emotion, 0, sizeof (Emotion));

  emotion->amount[0] = head->amounts[GIMP_FACE_REAL_SMILE];
  emotion->amount[1] = head->amounts[GIMP_FACE_REAL_SURPRISED];
  emotion->amount[2] = head->amounts[GIMP_FACE_REAL_SAD];
  emotion->amount[3] = head->amounts[GIMP_FACE_REAL_ANGRY];

  for (i = 0; i < N_EMOTIONS; i++)
    sum += emotion->amount[i];
  if (sum <= 0.0)
    return FALSE;

  emotion->unit = CLAMP (head->chin.y / 1.75, 0.75, 1.25);

  for (i = 0; i < (gint) G_N_ELEMENTS (muscles); i++)
    for (side = 0; side < 2; side++)
      {
        gint index = side ? muscles[i].right : muscles[i].left;

        if (side && muscles[i].left == muscles[i].right)
          continue;

        from[n] = get_point (head, face, index);
        to[n]   = emotion_move (emotion, head, &muscles[i], side, from[n]);

        for (j = 0; j < N_LIP; j++)
          {
            if (lip_up[j] == index)
              emotion->up[j] = to[n];
            if (lip_low[j] == index)
              emotion->low[j] = to[n];
          }

        switch (index)
          {
          case  61: emotion->corner[0]  = to[n]; break;
          case 291: emotion->corner[1]  = to[n]; break;
          case 129: emotion->wing[0]    = to[n]; break;
          case 358: emotion->wing[1]    = to[n]; break;
          case 107: emotion->brow_in[0] = to[n]; break;
          case 336: emotion->brow_in[1] = to[n]; break;
          default: break;
          }
        n++;
      }

  emotion->brow_top.x = (emotion->brow_in[0].x + emotion->brow_in[1].x) / 2.0;
  emotion->brow_top.y = MIN (emotion->brow_in[0].y, emotion->brow_in[1].y);

  /*  the eyes themselves stay, and what is around the head  */
  for (i = 0; i < 2; i++)
    from[n] = to[n] = head->eye[i], n++;

  for (i = 0; i < 16; i++)
    {
      gdouble angle = i * G_PI / 8.0;

      from[n].x = head->middle.x + cos (angle) * head->half_width * 1.6;
      from[n].y = head->middle.y + sin (angle) *
                  (head->chin.y - head->forehead.y) * 0.5 * 1.65;
      to[n] = from[n];
      n++;
    }

  /*  a thin plate that is bent at the points, so it is smooth between them  */
  w = n + 5;
  m = g_new0 (gdouble, (gsize) (n + 3) * w);

  for (i = 0; i < n; i++)
    {
      gdouble *row = m + (gsize) i * w;

      for (j = 0; j < n; j++)
        {
          gdouble dx = to[i].x - to[j].x;
          gdouble dy = to[i].y - to[j].y;

          row[j] = emotion_kernel (dx * dx + dy * dy);
        }
      /*  points which are nearly the same one do not tear the skin  */
      row[i]    += 4e-4;
      row[n]     = m[(gsize) n * w + i]       = 1.0;
      row[n + 1] = m[(gsize) (n + 1) * w + i] = to[i].x;
      row[n + 2] = m[(gsize) (n + 2) * w + i] = to[i].y;
      row[n + 3] = from[i].x - to[i].x;
      row[n + 4] = from[i].y - to[i].y;
    }

  if (emotion_solve (m, n + 3))
    {
      gint column, row;

      emotion->columns = (gint) (2.0 * EMOTION_X / EMOTION_STEP) + 2;
      emotion->rows    = (gint) ((EMOTION_DOWN - EMOTION_TOP) / EMOTION_STEP) + 2;
      emotion->grid    = g_new0 (gfloat, (gsize) 2 * emotion->columns * emotion->rows);

      for (row = 0; row < emotion->rows; row++)
        for (column = 0; column < emotion->columns; column++)
          {
            gfloat  *g    = emotion->grid + 2 * ((gsize) row * emotion->columns + column);
            gdouble  x    = column * EMOTION_STEP - EMOTION_X;
            gdouble  y    = row    * EMOTION_STEP + EMOTION_TOP;
            gdouble  fx   = (x - head->middle.x) / head->half_width;
            gdouble  fy   = (y - head->middle.y) /
                            ((head->chin.y - head->forehead.y) * 0.5);
            gdouble  edge = 1.0 - fade (1.25, 1.6, sqrt (fx * fx + fy * fy));
            gdouble  d[2];

            if (edge <= 0.0)
              continue;

            for (i = 0; i < 2; i++)
              d[i] = (m[(gsize) n * w + n + 3 + i] +
                      m[(gsize) (n + 1) * w + n + 3 + i] * x +
                      m[(gsize) (n + 2) * w + n + 3 + i] * y);

            for (j = 0; j < n; j++)
              {
                gdouble dx = x - to[j].x;
                gdouble dy = y - to[j].y;
                gdouble k  = emotion_kernel (dx * dx + dy * dy);

                d[0] += k * m[(gsize) j * w + n + 3];
                d[1] += k * m[(gsize) j * w + n + 4];
              }

            g[0] = d[0] * edge;
            g[1] = d[1] * edge;
          }
    }

  g_free (m);

  /*  the inside of a mouth is in the photo already when it was open  */
  emotion->inside = 1.0 - fade (0.05, 0.12, head->lower.y - head->upper.y);

  return emotion->grid != NULL;
}

/*  Where the skin at @p was before  */
static Point
emotion_reshape (const Emotion *emotion,
                 Point          p)
{
  gdouble       x = (p.x + EMOTION_X)   / EMOTION_STEP;
  gdouble       y = (p.y - EMOTION_TOP) / EMOTION_STEP;
  gint          column, row;
  const gfloat *g, *h;

  if (! emotion->grid || x < 0.0 || y < 0.0 ||
      x >= emotion->columns - 1 || y >= emotion->rows - 1)
    return p;

  column = (gint) x;
  row    = (gint) y;
  x     -= column;
  y     -= row;
  g      = emotion->grid + 2 * ((gsize) row * emotion->columns + column);
  h      = g + 2 * emotion->columns;

  p.x += (g[0] * (1.0 - x) + g[2] * x) * (1.0 - y) + (h[0] * (1.0 - x) + h[2] * x) * y;
  p.y += (g[1] * (1.0 - x) + g[3] * x) * (1.0 - y) + (h[1] * (1.0 - x) + h[3] * x) * y;

  return p;
}

/*  A fold along a curve from @a over @b to @c: dark in it, and light where the
 *  skin beside it bulges, on the side of @bulge
 */
static gdouble
emotion_fold (Point   p,
              Point   a,
              Point   b,
              Point   c,
              gdouble width,
              gdouble bulge)
{
  gdouble best = G_MAXDOUBLE;
  gdouble at   = 0.0;
  gdouble side = 1.0;
  Point   last = a;
  gint    i;

  if (p.x < MIN (a.x, MIN (b.x, c.x)) - 0.3 || p.x > MAX (a.x, MAX (b.x, c.x)) + 0.3 ||
      p.y < MIN (a.y, MIN (b.y, c.y)) - 0.3 || p.y > MAX (a.y, MAX (b.y, c.y)) + 0.3)
    return 0.0;

  for (i = 1; i <= 8; i++)
    {
      gdouble t = i / 8.0;
      Point   q = { (1 - t) * (1 - t) * a.x + 2 * t * (1 - t) * b.x + t * t * c.x,
                    (1 - t) * (1 - t) * a.y + 2 * t * (1 - t) * b.y + t * t * c.y };
      gdouble ex = q.x - last.x;
      gdouble ey = q.y - last.y;
      gdouble u  = CLAMP (((p.x - last.x) * ex + (p.y - last.y) * ey) /
                          MAX (ex * ex + ey * ey, 1e-9), 0.0, 1.0);
      gdouble d  = hypot (p.x - last.x - u * ex, p.y - last.y - u * ey);

      if (d < best)
        {
          best = d;
          at   = (i - 1 + u) / 8.0;
          side = (ex * (p.y - last.y) - ey * (p.x - last.x)) >= 0.0 ? 1.0 : -1.0;
        }
      last = q;
    }

  {
    gdouble ends  = fade (0.0, 0.3, at) * (1.0 - fade (0.6, 1.0, at));
    gdouble d     = best * side * bulge;
    gdouble dark  = exp (- pow (best / width, 2.0));
    gdouble light = exp (- pow ((d - 2.4 * width) / (1.5 * width), 2.0));

    return ends * (dark - 0.25 * light);
  }
}

/*  The height of a lip at @x, round between its points  */
static gdouble
emotion_lip (const Point *lip,
             gdouble      x)
{
  gdouble slope[2];
  gdouble h, t;
  gint    i, k;

  for (i = 0; i < N_LIP - 2 && x > lip[i + 1].x; i++)
    ;

  h = MAX (lip[i + 1].x - lip[i].x, 1e-6);
  t = CLAMP ((x - lip[i].x) / h, 0.0, 1.0);

  for (k = 0; k < 2; k++)
    {
      const Point *a = &lip[MAX (i + k - 1, 0)];
      const Point *b = &lip[MIN (i + k + 1, N_LIP - 1)];

      slope[k] = (b->y - a->y) / MAX (b->x - a->x, 1e-6);
    }

  return ((2 * t * t * t - 3 * t * t + 1) * lip[i].y +
          (t * t * t - 2 * t * t + t) * h * slope[0] +
          (3 * t * t - 2 * t * t * t) * lip[i + 1].y +
          (t * t * t - t * t) * h * slope[1]);
}

/*  The light on the skin, and the inside of the mouth. @p is where the pixel is
 *  now
 */
static void
emotion_paint (const Emotion *emotion,
               const Head    *head,
               Point          p,
               gfloat        *color)
{
  const gdouble *a    = emotion->amount;
  gdouble        dark = 0.0;
  gint           i, c;

  if (! emotion->grid)
    return;

  for (i = 0; i < 2; i++)
    {
      gdouble out    = i ? 1.0 : -1.0;
      Point   wing   = emotion->wing[i];
      Point   corner = emotion->corner[i];
      Point   eye    = head->eye[i];

      /*  from the nose around the mouth  */
      if (a[0] > 0.0 || a[3] > 0.0)
        {
          Point from = { wing.x + out * 0.03, wing.y - 0.03 };
          Point to   = { corner.x + out * 0.11, corner.y + 0.08 };
          Point over = { mix (from.x, to.x, 0.72), mix (from.y, to.y, 0.32) };

          dark += (0.13 * a[0] + 0.09 * a[3]) *
                  emotion_fold (p, from, over, to, 0.055, -out);
        }

      if (a[0] > 0.0)
        {
          Point from = { eye.x - out * 0.16, eye.y + 0.17 };
          Point over = { eye.x + out * 0.05, eye.y + 0.24 };
          Point to   = { eye.x + out * 0.30, eye.y + 0.12 };

          /*  the cheek pushes the skin below the eye up, that makes a smile real  */
          dark += 0.09 * a[0] * emotion_fold (p, from, over, to, 0.032, out);
          dark += 0.13 * a[0] * bump (p, corner.x + out * 0.03, corner.y, 0.028, 0.035);
          dark -= 0.05 * a[0] * bump (p, eye.x + out * 0.14, eye.y + 0.40, 0.14, 0.10);
        }

      if (a[2] > 0.0)
        {
          Point from = { corner.x + out * 0.02, corner.y - 0.04 };
          Point over = { corner.x + out * 0.05, corner.y + 0.06 };
          Point to   = { corner.x + out * 0.05, corner.y + 0.24 };
          Point brow = emotion->brow_in[i];
          Point b0   = { brow.x - out * 0.03, brow.y + 0.06 };
          Point b1   = { brow.x - out * 0.02, brow.y - 0.04 };
          Point b2   = { brow.x + out * 0.05, brow.y - 0.13 };

          dark += 0.11 * a[2] * emotion_fold (p, from, over, to, 0.042, -out);
          dark += 0.08 * a[2] * emotion_fold (p, b0, b1, b2, 0.030, out);
          dark += 0.06 * a[2] * bump (p, eye.x, eye.y - 0.14, 0.17, 0.05);
        }

      if (a[3] > 0.0)
        {
          Point brow = emotion->brow_in[i];
          Point b0   = { brow.x - out * 0.045, brow.y + 0.13 };
          Point b1   = { brow.x - out * 0.075, brow.y + 0.02 };
          Point b2   = { brow.x - out * 0.040, brow.y - 0.16 };

          dark += 0.17 * a[3] * emotion_fold (p, b0, b1, b2, 0.032, out);
          dark += 0.13 * a[3] * bump (p, eye.x - out * 0.10, eye.y - 0.14, 0.15, 0.05);
        }
    }

  /*  the forehead  */
  if (a[1] > 0.0 || a[2] > 0.0)
    {
      gdouble room = emotion->brow_top.y - head->forehead.y;

      for (i = 0; i < 3 && room > 0.25; i++)
        {
          gdouble half = head->half_width * (0.52 - 0.05 * i);
          gdouble y    = emotion->brow_top.y - 0.10 - room * 0.2 * i;
          gdouble x    = emotion->brow_top.x + 0.03 * (i - 1);
          Point   from = { x - half, y - 0.02 };
          Point   over = { x, y + (i == 1 ? 0.05 : 0.025) };
          Point   to   = { x + half, y - 0.03 };

          dark += 0.07 * a[1] * emotion_fold (p, from, over, to, 0.024, -1.0);

          if (i < 2)
            {
              from.x = x - 0.24;
              to.x   = x + 0.24;
              over.y = y - 0.03;
              dark  += 0.055 * a[2] * emotion_fold (p, from, over, to, 0.024, -1.0);
            }
        }
    }

  if (dark != 0.0)
    {
      static const gdouble skin[3] = { 0.82, 1.0, 1.06 };  /*  shadows are warm  */

      for (c = 0; c < 3; c++)
        color[c] = CLAMP (color[c] * (1.0 - CLAMP (dark, -0.2, 0.6) * skin[c]), 0.0, 1.0);
    }

  /*  the open mouth  */
  if (a[1] > 0.0 && emotion->inside > 0.0 &&
      p.x > emotion->up[0].x && p.x < emotion->up[N_LIP - 1].x)
    {
      gdouble top = emotion_lip (emotion->up,  p.x);
      gdouble low = emotion_lip (emotion->low, p.x);

      if (low > top)
        {
          gdouble soft   = MIN (0.022, (low - top) * 0.4);
          gdouble in     = (fade (- soft * 0.4, soft, p.y - top) *
                            fade (- soft * 0.4, soft, low - p.y)) * emotion->inside *
                           fade (0.0, 0.03, low - top);
          gdouble v      = (p.y - top) / (low - top);
          gdouble side   = (p.x - head->mouth.x) / (head->mouth_width * 0.32);
          gdouble tongue = fade (0.5, 0.95, v) * exp (- side * side);

          for (c = 0; c < 3; c++)
            color[c] = mix (color[c],
                            emotion->lip[c] * ((c ? 0.10 : 0.20) +
                                               (c ? 0.24 : 0.36) * tongue), in);
        }
    }
}
