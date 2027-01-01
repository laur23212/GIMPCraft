/* gimptitlemotion.h — Elegant titles, and titles that are a moment of a motion.
 *
 * exports: draw_look()
 * used_by: app/operations/gimptitlestyle.c only, it is a part of that file
 * related: the titles of Dafin, the video editor, were the model
 * rules:   All sizes are parts of the font size. Everything has to stay inside
 *          of "reach", see the styles. The same moment is always the same
 *          picture.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-28 | title motion | created
 */

#pragma once


typedef struct
{
  Look          look;
  gfloat        moment;     /*  from 0 to 1                          */

  gfloat       *pixels;
  const gfloat *letters;
  gfloat       *distance;   /*  its square, to the letters           */
  gfloat       *shape;
  gfloat       *a;          /*  to work with                         */
  gfloat       *b;
  gfloat       *c;
  gint          width;
  gint          height;
  gint          x1, y1;     /*  where the letters are                */
  gint          x2, y2;
  const Line   *lines;
  gint          n_lines;
  const gfloat *position;   /*  in the line, from 0 to 1             */
  gfloat        size;       /*  of the font                          */
  gfloat        color[3];
  gfloat        other[3];
  gfloat        value;
} Stage;


static const gfloat stage_black[3] = { 0.0f, 0.0f, 0.0f };
static const gfloat stage_white[3] = { 1.0f, 1.0f, 1.0f };


static inline gfloat
mix_values (gfloat a,
            gfloat b,
            gfloat t)
{
  return a + (b - a) * t;
}

static inline gfloat
ramp (gfloat from,
      gfloat to,
      gfloat x)
{
  x = CLAMP ((x - from) / (to - from), 0.0f, 1.0f);

  return x * x * (3.0f - 2.0f * x);
}

/*  fast first, then it settles  */
static inline gfloat
settle (gfloat t)
{
  t = 1.0f - CLAMP (t, 0.0f, 1.0f);

  return 1.0f - t * t * t;
}

static inline gfloat
stage_sample (const gfloat *mask,
              const Stage  *s,
              gfloat        x,
              gfloat        y)
{
  gint   ix = (gint) floorf (x);
  gint   iy = (gint) floorf (y);
  gfloat fx = x - ix;
  gfloat fy = y - iy;
  gfloat v[2];
  gint   k;

  for (k = 0; k < 2; k++)
    {
      const gfloat *row;

      v[k] = 0.0f;
      if (iy + k < 0 || iy + k >= s->height)
        continue;

      row = mask + (gsize) (iy + k) * s->width;
      if (ix >= 0 && ix < s->width)
        v[k] += row[ix] * (1.0f - fx);
      if (ix + 1 >= 0 && ix + 1 < s->width)
        v[k] += row[ix + 1] * fx;
    }

  return v[0] * (1.0f - fy) + v[1] * fy;
}

static void
stage_run (Stage                           *s,
           GeglParallelDistributeRangeFunc  func)
{
  gegl_parallel_distribute_range (s->height, THREAD_COST / MAX (1, s->width),
                                  func, s);
}

static void
stage_blur (Stage        *s,
            const gfloat *src,
            gfloat       *dest,
            gfloat        radius)
{
  blur (src, dest, s->c, s->width, s->height, MAX (1.0f, radius * s->size));
}

static void
stage_paint (Stage        *s,
             const gfloat *mask,
             gfloat        strength,
             const gfloat *color)
{
  paint_mask (s->pixels, mask, s->width, s->height, 0, strength, color);
}

/*  so that it can be read on every photo  */
static void
stage_shadow (Stage        *s,
              const gfloat *mask,
              gfloat        radius,
              gfloat        strength)
{
  stage_blur (s, mask, s->b, radius);
  paint_mask (s->pixels, s->b, s->width, s->height,
              RINT (0.02f * s->size), strength, stage_black);
}

static void
stage_find_distance (Stage *s)
{
  Job job = { s->letters, s->distance, s->width, s->height, 0.0f, 0.0f };

  gegl_parallel_distribute_range (s->width, THREAD_COST / MAX (1, s->height),
                                  distance_columns, &job);
  run (s->height, distance_rows, &job);
}

/*  a thin line around the letters, @value away from them  */
static void
contour_rows (gsize    offset,
              gsize    size,
              gpointer data)
{
  Stage  *s    = data;
  gfloat  half = MAX (0.55f, 0.007f * s->size);
  gsize   i;

  for (i = offset * s->width; i < (offset + size) * s->width; i++)
    {
      gfloat d = s->distance[i] >= FAR_AWAY ? FAR_AWAY : sqrtf (s->distance[i]);

      s->a[i] = (CLAMP (half + 0.5f - fabsf (d - half - s->value), 0.0f, 1.0f) *
                 (1.0f - s->letters[i]));
    }
}


/*  still ones  */

static void
window_rows (gsize    offset,
             gsize    size,
             gpointer data)
{
  Stage *s   = data;
  gint   px  = RINT (0.34f * s->size);
  gint   py  = RINT (0.24f * s->size);
  gint   y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      s->shape[(gsize) y * s->width + x] =
        (x >= s->x1 - px && x <= s->x2 + px &&
         y >= s->y1 - py && y <= s->y2 + py);
}

static void
draw_window (Stage *s)
{
  gsize n = (gsize) s->width * s->height;
  gsize i;
  gint  c;

  stage_run (s, window_rows);
  stage_shadow (s, s->shape, 0.16f, 0.45f);

  /*  the plate throws a shadow on the photo behind it, only at the top left  */
  blur (s->letters, s->a, s->c, s->width, s->height, 0.07f * s->size);

  for (i = 0; i < n; i++)
    {
      gfloat *p    = s->pixels + 4 * i;
      gint    move = RINT (0.02f * s->size);
      gsize   from = (gsize) move * s->width + move;
      gfloat  dark = 0.5f * (1.0f - (i >= from ? s->a[i - from] : 0.0f));
      gfloat  hole = s->letters[i];

      if (s->shape[i] <= 0.0f)
        continue;

      for (c = 0; c < 3; c++)
        p[c] = s->color[c];
      p[3] = 1.0f - hole;

      if (hole > 0.0f)
        put (p, stage_black, hole * dark);
    }
}

static void
engraved_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  Stage  *s    = data;
  gfloat  step = MAX (3.0f, 0.036f * s->size);
  gfloat  edge = MAX (0.8f, 0.011f * s->size);
  gint    y, x;

  /*  b: the distance to the edge, from the inside  */
  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat light, wave, line, d;

        s->a[i] = 0.0f;
        if (s->letters[i] <= 0.0f)
          continue;

        d     = s->b[i];
        /*  light from the left, the lines are thicker in the shade  */
        light = 0.42f + 0.34f * s->position[y] - 0.32f * ramp (0.0f, 0.09f * s->size, d);
        wave  = y + 0.05f * s->size * sinf (3.2f * x / s->size);
        line  = fabsf (wave / step - floorf (wave / step) - 0.5f) * 2.0f;
        line  = CLAMP ((light - (1.0f - line)) * step * 0.5f + 0.5f, 0.0f, 1.0f);
        line  = MAX (line, CLAMP (edge + 0.5f - d, 0.0f, 1.0f));

        s->a[i] = MIN (1.0f, line) * s->letters[i];
      }
}

static void
draw_engraved (Stage *s)
{
  Tint   dark = { 0.0f, -0.86f };
  gfloat back[3];

  get_depth (s->letters, s->b, s->c, s->width, s->height);
  stage_run (s, engraved_rows);
  memcpy (s->shape, s->a, (gsize) s->width * s->height * sizeof (gfloat));

  tint_color (s->color, &dark, back);
  stage_shadow (s, s->letters, 0.16f, 0.6f);
  stage_paint (s, s->letters, 0.72f, back);
  stage_paint (s, s->shape, 1.0f, s->color);
}

static void
draw_contour (Stage *s)
{
  static const gfloat away[]  = { 0.045f, 0.095f, 0.15f, 0.21f };
  static const gfloat light[] = { 0.95f, 0.7f, 0.45f, 0.25f };
  gint i;

  stage_find_distance (s);
  stage_shadow (s, s->letters, 0.4f, 0.75f);

  for (i = 0; i < G_N_ELEMENTS (away); i++)
    {
      s->value = away[i] * s->size;
      stage_run (s, contour_rows);
      stage_paint (s, s->a, light[i], s->color);
    }

  stage_paint (s, s->letters, 1.0f, s->color);
}

static void
rules_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Stage  *s      = data;
  gfloat  half   = MAX (0.5f, 0.008f * s->size);
  gfloat  length = MAX (0.5f * (s->x2 - s->x1) + 0.1f * s->size, 0.9f * s->size);
  gfloat  middle = 0.5f * (s->x1 + s->x2);
  gfloat  space  = 0.3f * s->size;
  gfloat  gem    = 0.055f * s->size;
  gint    y, x, k;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat v = s->letters[i];
        gfloat h = fabsf (x - middle);

        for (k = 0; k < 2; k++)
          {
            gfloat d    = fabsf (y - (k ? s->y2 + space : s->y1 - space));
            gfloat line = CLAMP (half + 0.5f - d, 0.0f, 1.0f);

            /*  open in the middle, for the small ornament; thin at the ends  */
            line *= ramp (1.9f * gem, 2.1f * gem, h) *
                    (1.0f - ramp (0.55f * length, length, h));
            v     = MAX (v, line);
            v     = MAX (v, CLAMP ((gem - h - d) * 0.7f + 0.5f, 0.0f, 1.0f));
          }

        s->shape[i] = v;
      }
}

static void
draw_rules (Stage *s)
{
  stage_run (s, rules_rows);
  stage_shadow (s, s->shape, 0.18f, 0.8f);
  stage_paint (s, s->shape, 1.0f, s->color);
}

static void
horizon_rows (gsize    offset,
              gsize    size,
              gpointer data)
{
  Stage *s = data;
  gint   y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    {
      gfloat stay = 1.0f - 0.97f * ramp (0.28f, 1.0f, s->position[y]);

      for (x = 0; x < s->width; x++)
        s->shape[(gsize) y * s->width + x] =
          s->letters[(gsize) y * s->width + x] * stay;
    }
}

static void
draw_horizon (Stage *s)
{
  stage_run (s, horizon_rows);
  stage_shadow (s, s->shape, 0.2f, 0.5f);
  stage_paint (s, s->shape, 1.0f, s->color);
}


/*  moments  */

static void
spotlight_rows (gsize    offset,
                gsize    size,
                gpointer data)
{
  Stage  *s     = data;
  gfloat  wide  = MAX (0.75f * s->size, 0.2f * (s->x2 - s->x1));
  gfloat  start = s->x1 - 0.8f * wide;
  gfloat  end   = s->x2 + 0.8f * wide;
  gfloat  at    = start + (end - start) * s->moment;
  gint    y, x;

  /*  shape: the light, it leans a little  */
  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gfloat d = (x - at + 0.35f * (y - 0.5f * (s->y1 + s->y2))) / wide;

        s->shape[(gsize) y * s->width + x] = exp (-1.6f * d * d);
      }
}

static void
draw_spotlight (Stage *s)
{
  static const Tint warm = { 0.0f, 0.55f };
  gsize  n = (gsize) s->width * s->height;
  gsize  i;
  gfloat glow[3];

  stage_run (s, spotlight_rows);
  stage_find_distance (s);
  stage_shadow (s, s->letters, 0.3f, 0.8f);

  /*  the light around the letters  */
  stage_blur (s, s->letters, s->b, 0.42f);
  for (i = 0; i < n; i++)
    s->b[i] *= s->shape[i];
  stage_paint (s, s->b, 1.1f, s->color);
  stage_blur (s, s->letters, s->b, 0.12f);
  for (i = 0; i < n; i++)
    s->b[i] *= s->shape[i];
  stage_paint (s, s->b, 0.7f, s->color);

  s->value = 0.0f;
  stage_run (s, contour_rows);
  stage_paint (s, s->a, 0.5f, s->color);

  for (i = 0; i < n; i++)
    s->a[i] = s->letters[i] * (0.10f + 0.90f * MIN (1.0f, 1.25f * s->shape[i]));
  tint_color (s->color, &warm, glow);
  stage_paint (s, s->a, 1.0f, glow);
  for (i = 0; i < n; i++)
    s->a[i] = s->letters[i] * SQR (s->shape[i]);
  stage_paint (s, s->a, 0.9f, stage_white);
}

static void
sunbeams_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  enum { STEPS = 40 };
  Stage  *s     = data;
  gfloat  at_x  = s->x1 + (s->x2 - s->x1) * s->moment;
  gfloat  at_y  = 0.5f * (s->y1 + s->y2) - 0.1f * s->size;
  gfloat  reach = 1.7f * s->size;
  gint    y, x, k;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i   = (gsize) y * s->width + x;
        gfloat dx  = at_x - x;
        gfloat dy  = at_y - y;
        gfloat d   = MAX (1.0f, hypotf (dx, dy));
        gfloat far = MIN (d, reach);
        gfloat sum = 0.0f;
        /*  another start for every pixel, or one would see steps  */
        gfloat r   = get_random (x, y);

        for (k = 0; k < STEPS; k++)
          {
            gfloat t = (k + r) / STEPS;

            sum += stage_sample (s->b, s, x + dx / d * far * t,
                                 y + dy / d * far * t) * (1.0f - t);
          }

        /*  the letters themselves are in the way of the light to the sides  */
        sum *= 2.0f / STEPS * (0.3f + 0.7f * fabsf (dy) / d);

        /*  the ends of the picture are not seen  */
        d = MIN (MIN (x, s->width - 1 - x), MIN (y, s->height - 1 - y));
        s->a[i] = powf (MIN (1.0f, sum), 1.15f) * ramp (0.0f, 0.7f * s->size, d);
      }
}

static void
draw_sunbeams (Stage *s)
{
  static const Tint pale = { 0.0f, 0.82f };
  gfloat light[3];

  memcpy (s->b, s->letters, (gsize) s->width * s->height * sizeof (gfloat));
  stage_run (s, sunbeams_rows);
  memcpy (s->shape, s->a, (gsize) s->width * s->height * sizeof (gfloat));
  stage_blur (s, s->shape, s->a, 0.03f);

  stage_shadow (s, s->letters, 0.4f, 0.55f);
  stage_paint (s, s->a, 1.5f, s->color);
  stage_blur (s, s->letters, s->b, 0.14f);
  stage_paint (s, s->b, 0.8f, s->color);
  tint_color (s->color, &pale, light);
  stage_paint (s, s->letters, 1.0f, light);
}

static void
velocity_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  Stage  *s     = data;
  gfloat  left  = 1.0f - s->moment;
  gint    band  = MAX (1, RINT (0.02f * s->size));
  gint    shift = RINT (-0.25f * s->size * left * left);
  gint    y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    {
      gfloat *a = s->a     + (gsize) y * s->width;
      gfloat *d = s->shape + (gsize) y * s->width;
      gfloat  r = get_random (y / band, 7);
      gfloat  q = get_random (y / band, 91);
      gfloat  length = s->size * left * (0.12f + 1.15f * r * r);
      gfloat  fade   = length > 0.5f ? 1.0f / length : 1.0f;
      gfloat  v      = 0.0f;
      gint    move   = shift + RINT ((q - 0.5f) * 0.02f * s->size * left * left);

      for (x = s->width - 1; x >= 0; x--)
        {
          gint   from = x - move;
          gfloat l    = (from >= 0 && from < s->width ?
                         s->letters[(gsize) y * s->width + from] : 0.0f);

          v    = MAX (l, v - fade);
          d[x] = l;
          a[x] = v * v * (0.35f + 0.65f * q);
        }
    }
}

static void
draw_velocity (Stage *s)
{
  static const Tint pale = { 0.0f, 0.85f };
  gfloat light[3];

  stage_run (s, velocity_rows);
  stage_shadow (s, s->shape, 0.3f, 0.6f);
  stage_blur (s, s->a, s->b, 0.12f);
  stage_paint (s, s->b, 0.5f, s->color);
  stage_paint (s, s->a, 0.9f, s->color);
  tint_color (s->color, &pale, light);
  stage_paint (s, s->shape, 1.0f, light);
}

/*  Every letter that does not touch another one  */
static void
draw_rise (Stage *s)
{
  gint l, x, y;

  memset (s->shape, 0, (gsize) s->width * s->height * sizeof (gfloat));

  for (l = 0; l < s->n_lines; l++)
    {
      const Line *line = &s->lines[l];
      gint        top  = MAX (0, line->y1 - 1);
      gint        low  = MIN (s->height - 1, line->y2 + 1);
      gint        last = -1;

      for (x = MAX (0, s->x1 - 1); x <= MIN (s->width - 1, s->x2 + 2); x++)
        {
          gboolean ink = FALSE;

          for (y = top; y <= low && ! ink; y++)
            ink = s->letters[(gsize) y * s->width + x] > 0.02f;

          if (ink && last < 0)
            {
              last = x;
            }
          else if (! ink && last >= 0)
            {
              /*  one after the other  */
              gfloat place = (0.5f * (last + x) - s->x1) / MAX (1, s->x2 - s->x1);
              gfloat t     = settle ((s->moment * 1.55f - 0.55f * place));
              gint   move  = RINT ((1.0f - t) * (low - top + 2));
              gint   u;

              for (y = top + move; y <= low; y++)
                for (u = last; u < x; u++)
                  s->shape[(gsize) y * s->width + u] =
                    s->letters[(gsize) (y - move) * s->width + u];

              last = -1;
            }
        }

      /*  the edge that they come from  */
      for (y = low + 1 + (gint) (0.045f * s->size);
           y <= MIN (s->height - 1, low + (gint) (0.045f * s->size) +
                     MAX (1, (gint) RINT (0.016f * s->size)));
           y++)
        for (x = s->x1; x <= s->x1 + (s->x2 - s->x1) * settle (1.6f * s->moment); x++)
          s->shape[(gsize) y * s->width + x] = 1.0f;
    }

  stage_shadow (s, s->shape, 0.18f, 0.75f);
  stage_paint (s, s->shape, 1.0f, s->color);
}

static void
focus_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Stage  *s    = data;
  gfloat  wide = MAX (1.0f * s->size, 0.3f * (s->x2 - s->x1));
  gfloat  at   = s->x1 + (s->x2 - s->x1) * s->moment;
  gint    y, x;

  /*  a little, b a lot out of focus  */
  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat d = 2.0f * ramp (0.25f, 1.9f, fabsf (x - at) / wide);

        s->shape[i] = (d < 1.0f ? mix_values (s->letters[i], s->a[i], d) :
                                  mix_values (s->a[i], s->b[i], d - 1.0f));
      }
}

static void
draw_focus (Stage *s)
{
  stage_blur (s, s->letters, s->a, 0.06f);
  stage_blur (s, s->letters, s->b, 0.17f);
  stage_run (s, focus_rows);
  stage_shadow (s, s->shape, 0.3f, 0.7f);
  /*  thin letters get too weak when they are blurred  */
  stage_paint (s, s->shape, 1.25f, s->color);
}

static void
stage_dot (Stage  *s,
           gfloat *mask,
           gfloat  x,
           gfloat  y,
           gfloat  radius,
           gfloat  strength)
{
  gint ix, iy;

  for (iy = MAX (0, (gint) floorf (y - radius - 1));
       iy <= MIN (s->height - 1, (gint) ceilf (y + radius + 1));
       iy++)
    for (ix = MAX (0, (gint) floorf (x - radius - 1));
         ix <= MIN (s->width - 1, (gint) ceilf (x + radius + 1));
         ix++)
      {
        gfloat  v = CLAMP (radius + 0.5f - hypotf (ix - x, iy - y), 0.0f, 1.0f);
        gfloat *m = &mask[(gsize) iy * s->width + ix];

        *m = MAX (*m, MIN (1.0f, v * strength));
      }
}

static void
draw_stardust (Stage *s)
{
  gfloat grain = MAX (1.3f, 0.017f * s->size);
  gfloat wide  = MAX (1.4f * s->size, 0.5f * (s->x2 - s->x1));
  gfloat edge  = s->x2 + 0.1f * s->size -
                 (s->x2 - s->x1 + 0.1f * s->size + 0.4f * wide) * (1.0f - s->moment);
  gint   nx    = (s->x2 - s->x1) / grain + 2;
  gint   ny    = (s->y2 - s->y1) / grain + 2;
  gsize  i;
  gint   gx, gy, x, y;

  memset (s->a, 0, (gsize) s->width * s->height * sizeof (gfloat));

  /*  what is still whole ends in single grains  */
  for (y = 0, i = 0; y < s->height; y++)
    for (x = 0; x < s->width; x++, i++)
      {
        gfloat t = (x - edge) / wide;
        gfloat r = (0.6f * get_random (x / grain, y / grain) +
                    0.4f * get_noise (4.0f * x / s->size, 4.0f * y / s->size));

        s->shape[i] = (t < 0.0f ? s->letters[i] :
                       s->letters[i] * CLAMP ((r - 2.6f * t) * 8.0f, 0.0f, 1.0f));
      }

  for (gy = 0; gy < ny; gy++)
    for (gx = 0; gx < nx; gx++)
      {
        gfloat px = s->x1 + (gx + get_random (gx, gy + 300)) * grain;
        gfloat py = s->y1 + (gy + get_random (gx + 300, gy)) * grain;
        gfloat t  = (px - edge) / wide;
        gfloat r  = get_random (gx, gy);
        gfloat q  = get_random (gx + 77, gy + 11);
        gfloat wind, away;

        if (t <= 0.0f || stage_sample (s->letters, s, px, py) < 0.5f)
          continue;

        /*  every grain leaves a little later or earlier  */
        t += 0.25f * (r - 0.5f);
        if (t <= 0.0f || r < 0.25f + 0.75f * t)
          continue;

        wind = get_noise (2.0f * px / s->size + 9.0f, 2.0f * py / s->size) - 0.5f;
        away = MIN (1.15f, 1.5f * t * (0.35f + q));

        stage_dot (s, s->a,
                   px + away * s->size,
                   py - (0.55f * away - 1.3f * wind * away +
                         0.2f * (q - 0.5f) * away) * s->size,
                   grain * (0.75f - 0.45f * MIN (1.0f, t)) * (0.6f + 0.7f * q),
                   1.2f - 0.7f * t);
      }

  stage_shadow (s, s->shape, 0.22f, 0.65f);
  stage_blur (s, s->a, s->b, 0.07f);
  stage_paint (s, s->b, 1.3f, s->color);
  stage_paint (s, s->a, 1.0f, s->color);
  stage_paint (s, s->shape, 1.0f, s->color);
}

static void
split_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Stage  *s     = data;
  gfloat  apart = 1.0f - settle (s->moment);
  gfloat  shift = 0.55f * s->size * apart;
  gfloat  gap   = 0.016f * s->size + 0.05f * s->size * apart;
  gint    y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i    = (gsize) y * s->width + x;
        gfloat slope = 0.16f;
        gfloat cut  = 0.5f * (s->y1 + s->y2) -
                      slope * (x - 0.5f * (s->x1 + s->x2)) *
                      MIN (1.0f, 2.2f * s->size / MAX (1, s->x2 - s->x1));
        gfloat side = y - cut;
        gfloat way  = side < 0.0f ? -1.0f : 1.0f;
        gfloat v    = stage_sample (s->letters, s, x - way * shift, y - way * 0.5f * gap);

        s->shape[i] = v * CLAMP (fabsf (side) - gap + 0.5f, 0.0f, 1.0f);
      }
}

static void
draw_split (Stage *s)
{
  stage_run (s, split_rows);
  stage_shadow (s, s->shape, 0.2f, 0.7f);
  stage_paint (s, s->shape, 1.0f, s->color);
}

static void
echo_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  static const gfloat strength[] = { 0.8f, 0.5f, 0.28f, 0.13f };
  Stage *s    = data;
  gfloat step = (0.02f + 0.24f * s->moment) * s->size;
  gint   y, x, k;

  /*  b: the outline  */
  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gfloat v = 0.0f;

        for (k = 1; k <= 4; k++)
          {
            v = MAX (v, strength[k - 1] * stage_sample (s->b, s, x, y - k * step));
            v = MAX (v, strength[k - 1] * stage_sample (s->b, s, x, y + k * step));
          }

        s->shape[(gsize) y * s->width + x] = v;
      }
}

static void
draw_echo (Stage *s)
{
  stage_find_distance (s);
  s->value = 0.0f;
  stage_run (s, contour_rows);
  stage_shadow (s, s->letters, 0.4f, 0.75f);
  memcpy (s->b, s->a, (gsize) s->width * s->height * sizeof (gfloat));
  stage_run (s, echo_rows);
  stage_paint (s, s->shape, 1.0f, s->color);
  stage_paint (s, s->letters, 1.0f, s->color);
}

static void
tide_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  static const Tint surface = {   0.0f,  0.62f };
  static const Tint shallow = {   0.0f,  0.0f  };
  static const Tint deep    = { 24.0f, -0.3f };
  Stage  *s = data;
  gfloat  level = 1.12f - 1.24f * s->moment;   /*  1 is the bottom of the line  */
  gfloat  tall  = MAX (1.0f, s->n_lines > 0 ?
                       s->lines[0].y2 - s->lines[0].y1 : 1.0f);
  gfloat  edge  = MAX (0.8f, 0.016f * s->size);
  gfloat  c[3][3];
  gint    y, x, k;

  tint_color (s->color, &surface, c[0]);
  tint_color (s->color, &shallow, c[1]);
  tint_color (s->color, &deep,    c[2]);

  /*  b: the distance to the edge, from the inside  */
  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize   i = (gsize) y * s->width + x;
        gfloat  u = x / s->size;
        gfloat *p = s->pixels + 4 * i;
        gfloat  m = s->letters[i];
        gfloat  back, front, line, d;

        if (m <= 0.0f)
          continue;

        d     = s->position[y] - level;
        front = d + 0.055f * sinf (4.1f * u + 11.0f * s->moment) +
                    0.022f * sinf (9.3f * u - 17.0f * s->moment);
        back  = d + 0.06f  * sinf (3.3f * u - 9.0f * s->moment + 2.0f) + 0.045f;

        put (p, stage_white, 0.13f * m);
        put (p, c[0], m * 0.75f * CLAMP (back * tall + 0.5f, 0.0f, 1.0f));

        if (front * tall > -0.5f)
          {
            gfloat water[3];
            gfloat t = CLAMP (front / 0.75f, 0.0f, 1.0f);

            for (k = 0; k < 3; k++)
              water[k] = mix_values (c[1][k], c[2][k], t);
            put (p, water, m * CLAMP (front * tall + 0.5f, 0.0f, 1.0f));

            /*  light on the surface, and a few bubbles  */
            line = CLAMP (0.018f * s->size + 0.5f - fabsf (front * tall), 0.0f, 1.0f);
            put (p, c[0], 0.9f * m * line);

            {
              gfloat gx = u * 6.5f;
              gfloat gy = (y / s->size + 0.9f * s->moment) * 6.5f;
              gint   ix = (gint) floorf (gx);
              gint   iy = (gint) floorf (gy);
              gfloat r  = get_random (ix + 13, iy + 5);

              if (r > 0.7f && front > 0.08f)
                {
                  gfloat e = hypotf (gx - ix - 0.5f, gy - iy - 0.5f);
                  gfloat w = 0.10f + 0.6f * (r - 0.7f);

                  put (p, stage_white,
                       0.65f * m * CLAMP (1.0f - fabsf (e - w) * s->size / 6.5f + 0.2f,
                                          0.0f, 1.0f));
                }
            }
          }

        line = CLAMP (edge + 0.5f - s->b[i], 0.0f, 1.0f);
        put (p, stage_white, 0.95f * m * line);
      }
}

static void
draw_tide (Stage *s)
{
  get_depth (s->letters, s->b, s->c, s->width, s->height);
  memcpy (s->a, s->b, (gsize) s->width * s->height * sizeof (gfloat));
  stage_shadow (s, s->letters, 0.22f, 0.6f);
  memcpy (s->b, s->a, (gsize) s->width * s->height * sizeof (gfloat));
  stage_run (s, tide_rows);
}

static void
prism_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  enum { COLORS = 12 };
  Stage  *s     = data;
  gfloat  apart = 0.22f * s->size * SQR (1.0f - s->moment) + 0.006f * s->size;
  gint    y, x, k, c;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i      = (gsize) y * s->width + x;
        gfloat sum[3] = { 0.0f, 0.0f, 0.0f };
        gfloat all[3] = { 0.0f, 0.0f, 0.0f };
        gfloat most   = 0.0f;

        for (k = 0; k < COLORS; k++)
          {
            gfloat t    = k / (COLORS - 1.0f);
            gfloat v    = stage_sample (s->letters, s, x - (2.0f * t - 1.0f) * apart, y);
            gfloat w[3] = { 1.0f - ramp (0.18f, 0.55f, t) + 0.35f * ramp (0.88f, 1.0f, t),
                            ramp (0.12f, 0.45f, t) * (1.0f - ramp (0.55f, 0.85f, t)),
                            ramp (0.5f, 0.8f, t) };

            for (c = 0; c < 3; c++)
              {
                sum[c] += v * w[c];
                all[c] += w[c];
              }
          }

        for (c = 0; c < 3; c++)
          {
            sum[c] = MIN (1.0f, 1.3f * sum[c] / all[c]);
            most   = MAX (most, sum[c]);
          }

        s->shape[i] = most;

        if (most > 0.0f)
          {
            for (c = 0; c < 3; c++)
              sum[c] = sum[c] / most * s->color[c];
            put (s->pixels + 4 * i, sum, most);
          }
      }
}

static void
draw_prism (Stage *s)
{
  stage_shadow (s, s->letters, 0.4f, 0.6f);
  stage_run (s, prism_rows);
}

static void
draw_sparkler (Stage *s)
{
  static const Tint pale = { 0.0f, 0.9f };
  gsize  n    = (gsize) s->width * s->height;
  gfloat edge = s->x1 + (s->x2 - s->x1 + 1) * s->moment;
  gfloat tip  = 0.5f * (s->y1 + s->y2);
  gfloat light[3];
  gdouble sum   = 0.0;
  gdouble count = 0.0;
  gint   frame  = RINT (s->moment * 60.0f);
  gsize  i;
  gint   x, y, k;

  for (y = 0, i = 0; y < s->height; y++)
    for (x = 0; x < s->width; x++, i++)
      s->shape[i] = s->letters[i] * (1.0f - ramp (-0.5f, 0.5f, x - edge));

  /*  where the hand is  */
  for (x = MAX (0, (gint) (edge - 0.05f * s->size)); x <= MIN (s->width - 1, (gint) edge); x++)
    for (y = s->y1; y <= s->y2; y++)
      {
        sum   += y * s->letters[(gsize) y * s->width + x];
        count += s->letters[(gsize) y * s->width + x];
      }
  if (count > 0.5)
    tip = sum / count;

  memset (s->a, 0, n * sizeof (gfloat));

  for (k = 0; k < 90; k++)
    {
      gfloat angle = 2.0f * G_PI * get_random (k, frame);
      gfloat r     = get_random (k + 200, frame);
      gfloat far   = (0.06f + 0.5f * r * r) * s->size;
      gfloat near_ = far * (0.35f + 0.4f * get_random (k + 400, frame));
      gfloat t;

      for (t = near_; t < far; t += 0.5f)
        stage_dot (s, s->a,
                   edge + t * cosf (angle),
                   tip + t * sinf (angle) + 0.35f * t * t / s->size,
                   MAX (0.3f, 0.006f * s->size), 1.0f - 0.7f * t / (0.56f * s->size));
    }

  /*  some of them stay on the way  */
  for (k = 0; k < 70; k++)
    {
      gfloat r  = get_random (k + 600, 3);
      gfloat px = s->x1 + (s->x2 - s->x1) * r;

      if (px < edge)
        stage_dot (s, s->a, px,
                   s->y1 + (s->y2 - s->y1) * (1.3f * get_random (k + 700, 5) - 0.1f) +
                   0.12f * (edge - px) * get_random (k, 9) / MAX (1, s->x2 - s->x1) * s->size,
                   MAX (0.4f, 0.011f * s->size * get_random (k, 8)), 0.8f);
    }

  stage_dot (s, s->a, edge, tip, 0.035f * s->size, 1.0f);

  tint_color (s->color, &pale, light);
  stage_shadow (s, s->shape, 0.5f, 0.7f);
  stage_blur (s, s->shape, s->b, 0.34f);
  stage_paint (s, s->b, 1.2f, s->color);
  stage_blur (s, s->shape, s->b, 0.1f);
  stage_paint (s, s->b, 0.9f, s->color);
  stage_blur (s, s->a, s->b, 0.2f);
  stage_paint (s, s->b, 2.4f, s->color);
  stage_blur (s, s->a, s->b, 0.045f);
  stage_paint (s, s->b, 1.2f, s->color);
  stage_paint (s, s->a, 1.0f, light);
  stage_paint (s, s->shape, 1.0f, light);
}

static inline gfloat
breeze_phase (const Stage *s,
              gfloat       x)
{
  return 2.0f * G_PI * (1.15f * (x - s->x1) / MAX (1.9f * s->size, s->x2 - s->x1) -
                        s->moment);
}

static void
breeze_rows (gsize    offset,
             gsize    size,
             gpointer data)
{
  Stage *s = data;
  gint   y, x, c;

  /*  value 0: where it is; 1: with the light on it  */
  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i     = (gsize) y * s->width + x;
        gfloat phase = breeze_phase (s, x);
        gfloat move  = 0.17f * s->size * sinf (phase);

        if (s->value < 0.5f)
          {
            s->shape[i] = stage_sample (s->letters, s, x, y - move);
          }
        else if (s->shape[i] > 0.0f)
          {
            gfloat light = cosf (phase + 0.5f);
            Tint   tint  = { 14.0f * light, light > 0.0f ? 0.4f * light : 0.48f * light };
            gfloat color[3];

            tint_color (s->color, &tint, color);
            for (c = 0; c < 3; c++)
              color[c] = CLAMP (color[c], 0.0f, 1.0f);
            put (s->pixels + 4 * i, color, s->shape[i]);
          }
      }
}

static void
draw_breeze (Stage *s)
{
  s->value = 0.0f;
  stage_run (s, breeze_rows);
  stage_shadow (s, s->shape, 0.16f, 0.65f);
  s->value = 1.0f;
  stage_run (s, breeze_rows);
}


static void
draw_look (Stage *s)
{
  switch (s->look)
    {
    case LOOK_NONE:                          break;
    case LOOK_WINDOW:    draw_window (s);    break;
    case LOOK_ENGRAVED:  draw_engraved (s);  break;
    case LOOK_CONTOUR:   draw_contour (s);   break;
    case LOOK_RULES:     draw_rules (s);     break;
    case LOOK_HORIZON:   draw_horizon (s);   break;
    case LOOK_SPOTLIGHT: draw_spotlight (s); break;
    case LOOK_SUNBEAMS:  draw_sunbeams (s);  break;
    case LOOK_VELOCITY:  draw_velocity (s);  break;
    case LOOK_RISE:      draw_rise (s);      break;
    case LOOK_FOCUS:     draw_focus (s);     break;
    case LOOK_STARDUST:  draw_stardust (s);  break;
    case LOOK_SPLIT:     draw_split (s);     break;
    case LOOK_ECHO:      draw_echo (s);      break;
    case LOOK_TIDE:      draw_tide (s);      break;
    case LOOK_PRISM:     draw_prism (s);     break;
    case LOOK_SPARKLER:  draw_sparkler (s);  break;
    case LOOK_BREEZE:    draw_breeze (s);    break;
    default:                                 break;
    }
}
