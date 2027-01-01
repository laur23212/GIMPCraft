/* gimptitlecraft.h — Titles that look made by hand, sewn, baked or printed.
 *
 * exports: draw_craft()
 * used_by: app/operations/gimptitlestyle.c only, it is a part of that file
 * related: gimptitlemotion.h has Stage, what all of them work with
 * rules:   All sizes are parts of the font size. Everything has to stay inside
 *          of "reach", see the styles. Everything is made from the color of the
 *          text, only what is always the same (ink, paper, biscuit) is not.
 *          The same text is always the same picture, so only get_random().
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | craft and print styles | created
 */

#pragma once


static const gfloat craft_ink[3]   = { 0.07f, 0.06f, 0.09f };
static const gfloat craft_cream[3] = { 1.0f, 0.965f, 0.89f };


static inline gfloat
craft_at (const gfloat *mask,
          const Stage  *s,
          gint          x,
          gint          y)
{
  if (x < 0 || y < 0 || x >= s->width || y >= s->height)
    return 0.0f;

  return mask[(gsize) y * s->width + x];
}

/*  The letters, @radius larger. Needs stage_find_distance()  */
static void
craft_grow (Stage  *s,
            gfloat *dest,
            gfloat  radius)
{
  Job job = { s->distance, dest, s->width, s->height, radius * s->size, 0.0f };

  run (s->height, grow_rows, &job);
}

static void
craft_shift (Stage        *s,
             const gfloat *src,
             gfloat       *dest,
             gfloat        move_x,
             gfloat        move_y)
{
  gint dx = RINT (move_x * s->size);
  gint dy = RINT (move_y * s->size);
  gint x, y;

  for (y = 0; y < s->height; y++)
    for (x = 0; x < s->width; x++)
      dest[(gsize) y * s->width + x] = craft_at (src, s, x - dx, y - dy);
}

static void
craft_shadow (Stage        *s,
              const gfloat *mask,
              gfloat        down,
              gfloat        radius,
              gfloat        strength)
{
  stage_blur (s, mask, s->b, radius);
  paint_mask (s->pixels, s->b, s->width, s->height,
              RINT (down * s->size), strength, stage_black);
}

static inline void
craft_light (gfloat *color,
             gfloat  light)
{
  gint c;

  light = CLAMP (light, -1.0f, 1.0f);

  for (c = 0; c < 3; c++)
    color[c] = (light > 0.0f ? color[c] + (1.0f - color[c]) * light :
                color[c] * (1.0f + light));
}

static inline void
craft_tint (const gfloat *color,
            gfloat        hue,
            gfloat        light,
            gfloat       *result)
{
  Tint tint = { hue, light };

  tint_color (color, &tint, result);
}

/*  How far outside of the letters, less than 0 inside. Needs the distance, and
 *  the depth in "b"
 */
static inline gfloat
craft_away (const Stage *s,
            gsize        i)
{
  if (s->distance[i] > 0.0f)
    return s->distance[i] >= FAR_AWAY ? 1e5f : sqrtf (s->distance[i]) - 0.5f;

  return - s->b[i];
}


/*  The color has slipped out of its outline  */
static void
draw_splice (Stage *s)
{
  gsize  n    = (gsize) s->width * s->height;
  gfloat half = MAX (0.8f, 0.018f * s->size);
  gsize  i;

  stage_find_distance (s);
  get_depth (s->letters, s->b, s->c, s->width, s->height);

  for (i = 0; i < n; i++)
    s->shape[i] = CLAMP (half + 0.5f - fabsf (craft_away (s, i)), 0.0f, 1.0f);

  craft_shift (s, s->letters, s->a, 0.06f, 0.06f);
  stage_paint (s, s->letters, 1.0f, craft_cream);
  stage_paint (s, s->a, 1.0f, s->color);
  stage_paint (s, s->shape, 1.0f,
               get_brightness (s->color) < 0.2f ? s->color : craft_ink);
}


/*  Flat, and with a shadow as from a low sun  */
static void
draw_long_shadow (Stage *s)
{
  gfloat step = 1.0f / MAX (1.0f, 0.95f * s->size);
  gint   x, y;
  gfloat dark[3];

  for (y = 0; y < s->height; y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat m = s->letters[i];

        if (x > 0 && y > 0)
          m = MAX (m, s->a[i - s->width - 1] - step);
        s->a[i] = m;
      }

  for (y = 0; y < s->height; y++)
    for (x = 0; x < s->width; x++)
      {
        gsize i = (gsize) y * s->width + x;

        s->shape[i] = ramp (0.0f, 0.75f, s->a[i]);
      }

  craft_tint (s->color, -12.0f, -0.62f, dark);
  stage_paint (s, s->shape, 0.92f, dark);
  stage_paint (s, s->letters, 1.0f, s->color);
}


/*  Dots that grow to the bottom, as in old comics  */
static void
halftone_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  Stage  *s    = data;
  gfloat  cell = MAX (3.0f, 0.062f * s->size);
  gint    y, x, a, b;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat u = (x - s->x1 + y - s->y1) * 0.7071f / cell;
        gfloat v = (x - s->x1 - y + s->y1) * 0.7071f / cell;
        gfloat best = 0.0f;

        s->a[i] = 0.0f;
        if (s->letters[i] <= 0.0f && s->value == 0.0f)
          continue;

        /*  the next dots can be larger than their cell  */
        for (b = -1; b <= 1; b++)
          for (a = -1; a <= 1; a++)
            {
              gfloat cu = floorf (u) + 0.5f + a;
              gfloat cv = floorf (v) + 0.5f + b;
              gint   cy = s->y1 + RINT ((cu - cv) * 0.7071f * cell);
              gfloat p  = s->position[CLAMP (cy, 0, s->height - 1)];
              gfloat r  = s->value > 0.0f ? s->value : 0.74f * ramp (0.12f, 1.1f, p);

              best = MAX (best, (r - hypotf (u - cu, v - cv)) * cell + 0.5f);
            }

        s->a[i] = CLAMP (best, 0.0f, 1.0f);
      }
}

static void
draw_halftone (Stage *s)
{
  gsize  n = (gsize) s->width * s->height;
  gsize  i;
  gfloat other[3];

  stage_find_distance (s);

  /*  the block behind it is made of dots, too  */
  craft_grow (s, s->b, 0.035f);
  craft_shift (s, s->b, s->shape, 0.1f, 0.1f);
  stage_paint (s, s->shape, 1.0f, craft_cream);
  s->value = 0.44f;
  stage_run (s, halftone_rows);
  for (i = 0; i < n; i++)
    s->a[i] *= s->shape[i];
  craft_tint (s->color, 155.0f, -0.05f, other);
  stage_paint (s, s->a, 1.0f, other);

  stage_paint (s, s->b, 1.0f, craft_ink);
  craft_tint (s->color, 0.0f, 0.12f, other);
  stage_paint (s, s->letters, 1.0f, other);
  s->value = 0.0f;
  stage_run (s, halftone_rows);
  for (i = 0; i < n; i++)
    s->a[i] *= s->letters[i];
  craft_tint (s->color, -32.0f, -0.12f, other);
  stage_paint (s, s->a, 1.0f, other);
}


/*  Two inks above each other that did not meet, with the grain of the paper  */
static void
misprint_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  Stage *s = data;
  gint   y, x, c;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize   i = (gsize) y * s->width + x;
        gfloat *p = s->pixels + 4 * i;
        gfloat  u = (x - s->x1) / s->size;
        gfloat  v = (y - s->y1) / s->size;
        gfloat  one = s->letters[i];
        gfloat  two = s->a[i];
        gfloat  spots;

        if (one <= 0.0f && two <= 0.0f)
          continue;

        spots = (0.6f * get_noise (u * 90.0f, v * 90.0f) +
                 0.4f * get_noise (u * 22.0f + 9.0f, v * 22.0f));
        one  *= 1.0f - 0.35f * ramp (0.62f, 0.85f, spots);
        spots = (0.6f * get_noise (u * 80.0f + 31.0f, v * 80.0f) +
                 0.4f * get_noise (u * 17.0f, v * 17.0f + 5.0f));
        two  *= 1.0f - 0.35f * ramp (0.6f, 0.85f, spots);

        for (c = 0; c < 3; c++)
          p[c] = ((1.0f - one * (1.0f - s->color[c])) *
                  (1.0f - two * (1.0f - s->other[c])));
        p[3] = MAX (s->letters[i], s->a[i]);
      }
}

static void
draw_misprint (Stage *s)
{
  craft_tint (s->color, -128.0f, 0.22f, s->other);
  craft_shift (s, s->letters, s->a, 0.062f, 0.036f);
  stage_run (s, misprint_rows);
}


/*  What is round catches the light. "a" is the height, in pixels  */
static inline void
craft_normal (const Stage *s,
              gint         x,
              gint         y,
              gfloat      *normal)
{
  gfloat nx = craft_at (s->a, s, x - 1, y) - craft_at (s->a, s, x + 1, y);
  gfloat ny = craft_at (s->a, s, x, y - 1) - craft_at (s->a, s, x, y + 1);
  gfloat l  = 1.0f / sqrtf (nx * nx + ny * ny + 4.0f);

  normal[0] = nx * l;
  normal[1] = ny * l;
  normal[2] = 2.0f * l;
}

/*  "a" becomes round hills above @mask, as high as @radius  */
static void
craft_inflate (Stage        *s,
               const gfloat *mask,
               gfloat        radius,
               gfloat        soft)
{
  gsize  n = (gsize) s->width * s->height;
  gfloat r = MAX (1.0f, radius * s->size);
  gsize  i;

  get_depth (mask, s->b, s->c, s->width, s->height);

  for (i = 0; i < n; i++)
    {
      gfloat t = 1.0f - MIN (1.0f, s->b[i] / r);

      s->b[i] = r * sqrtf (MAX (0.0f, 1.0f - t * t));
    }

  blur (s->b, s->a, s->c, s->width, s->height, MAX (1.0f, soft * s->size));
}

static void
balloon_rows (gsize    offset,
              gsize    size,
              gpointer data)
{
  Stage *s = data;
  gint   y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat n[3], color[3];
        gfloat light, shine, edge, u, v, fold;

        if (s->shape[i] <= 0.0f)
          continue;

        craft_normal (s, x, y, n);
        u = (x - s->x1) / s->size;
        v = (y - s->y1) / s->size;

        /*  thin foil has small folds where it is glued together  */
        edge  = ramp (0.75f, 0.35f, n[2]);
        fold  = get_noise (u * 26.0f, v * 26.0f) - 0.5f;
        light = -0.55f * n[0] - 0.75f * n[1] + 0.55f * edge * fold;

        memcpy (color, s->color, sizeof (color));
        craft_light (color, light > 0.0f ? 0.5f * light : 0.8f * light);
        /*  light from below, from the floor  */
        craft_light (color, 0.5f * ramp (0.45f, 0.9f, 0.5f * n[0] + 0.85f * n[1]));

        shine  = -0.44f * n[0] - 0.62f * n[1] + 0.65f * n[2];
        craft_light (color, 0.95f * ramp (0.945f, 0.985f, shine + 0.02f * fold));
        craft_light (color, 0.22f * ramp (0.7f, 0.97f, shine));

        put (s->pixels + 4 * i, color, s->shape[i]);
      }
}

static void
draw_balloon (Stage *s)
{
  stage_find_distance (s);
  craft_grow (s, s->shape, 0.045f);
  craft_shadow (s, s->shape, 0.06f, 0.16f, 0.5f);
  craft_inflate (s, s->shape, 0.13f, 0.03f);
  stage_run (s, balloon_rows);
}


/*  The letter on the jacket of a school team: loops of wool on felt  */
static void
varsity_rows (gsize    offset,
              gsize    size,
              gpointer data)
{
  Stage  *s    = data;
  gfloat  cell = MAX (2.5f, 0.036f * s->size);
  gint    y, x, a, b;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i    = (gsize) y * s->width + x;
        gfloat u    = (x - s->x1) / cell;
        gfloat v    = (y - s->y1) / cell;
        gfloat best = 9.0f;
        gfloat tone = 0.0f;
        gfloat color[3];

        if (s->letters[i] <= 0.0f)
          continue;

        for (b = -1; b <= 1; b++)
          for (a = -1; a <= 1; a++)
            {
              gint   cx = (gint) floorf (u) + a;
              gint   cy = (gint) floorf (v) + b;
              gfloat d  = hypotf (u - cx - 0.2f - 0.6f * get_random (cx, cy),
                                  v - cy - 0.2f - 0.6f * get_random (cy, cx + 77));

              if (d < best)
                {
                  best = d;
                  tone = get_random (cx + 13, cy);
                }
            }

        memcpy (color, s->color, sizeof (color));
        /*  every loop has a hole  */
        craft_light (color, 0.16f * tone - 0.5f * ramp (0.38f, 0.85f, best) -
                            0.22f * ramp (0.22f, 0.0f, best));
        put (s->pixels + 4 * i, color, s->letters[i]);
      }
}

static void
draw_varsity (Stage *s)
{
  gfloat dark[3];

  stage_find_distance (s);

  craft_tint (s->color, 150.0f, -0.78f, dark);
  craft_grow (s, s->shape, 0.125f);
  craft_shadow (s, s->shape, 0.04f, 0.12f, 0.55f);
  stage_paint (s, s->shape, 1.0f, dark);
  add_fiber (s->pixels, s->shape, s->width, s->height, s->x1, s->y1, s->size, 0.06f);

  craft_grow (s, s->shape, 0.08f);
  craft_shadow (s, s->shape, 0.012f, 0.03f, 0.5f);
  stage_paint (s, s->shape, 1.0f, craft_cream);
  add_fiber (s->pixels, s->shape, s->width, s->height, s->x1, s->y1, s->size, 0.07f);

  stage_blur (s, s->letters, s->b, 0.045f);
  {
    gsize n = (gsize) s->width * s->height;
    gsize i;
    gint  c;

    /*  only on the felt, not around it  */
    for (i = 0; i < n; i++)
      for (c = 0; c < 3; c++)
        s->pixels[4 * i + c] *= 1.0f - 0.4f * s->b[i] * s->shape[i];
  }
  stage_run (s, varsity_rows);
}


/*  Shiny threads next to each other. The one around the letters goes the other way  */
static void
embroidery_rows (gsize    offset,
                 gsize    size,
                 gpointer data)
{
  Stage  *s     = data;
  gfloat  pitch = MAX (2.2f, 0.0235f * s->size);
  gfloat  angle = s->value > 0.0f ? 0.95f : -0.42f;
  gfloat  cs    = cosf (angle);
  gfloat  sn    = sinf (angle);
  gint    y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat along, across, round, pull, cover, sheen;
        gfloat color[3];
        gint   thread;

        if (s->shape[i] <= 0.0f && s->a[i] <= 0.0f)
          continue;

        along  = (x - s->x1) * cs + (y - s->y1) * sn;
        across = (-(x - s->x1) * sn + (y - s->y1) * cs) / pitch;
        across += 0.25f * get_noise (along / (0.3f * s->size), across * 0.15f);
        thread = (gint) floorf (across);
        round  = 2.0f * (across - thread) - 1.0f;

        /*  they do not all end at the same place  */
        pull  = (get_random (thread, 5) - 0.5f) * 0.022f * s->size;
        cover = stage_sample (s->shape, s, x + pull * cs, y + pull * sn);
        if (cover <= 0.0f)
          continue;

        memcpy (color, s->value > 0.0f ? s->other : s->color, sizeof (color));
        sheen = sinf (along / (0.16f * s->size) + 2.5f * get_random (thread, 9));
        craft_light (color, 0.34f * (1.0f - round * round) - 0.04f +
                            0.13f * sheen + 0.12f * (get_random (thread, 2) - 0.5f) -
                            0.38f * ramp (0.60f, 1.0f, fabsf (round)) -
                            0.35f * ramp (0.03f * s->size, 0.0f, s->b[i]));
        put (s->pixels + 4 * i, color, cover);
      }
}

static void
draw_embroidery (Stage *s)
{
  stage_find_distance (s);

  /*  a border of thread, and below it what it is sewn on  */
  craft_grow (s, s->a, 0.05f);
  craft_shadow (s, s->a, 0.022f, 0.06f, 0.75f);
  craft_tint (s->color, -10.0f, -0.38f, s->other);

  memcpy (s->shape, s->a, (gsize) s->width * s->height * sizeof (gfloat));
  get_depth (s->shape, s->b, s->c, s->width, s->height);
  s->value = 1.0f;
  stage_run (s, embroidery_rows);

  memcpy (s->shape, s->letters, (gsize) s->width * s->height * sizeof (gfloat));
  get_depth (s->shape, s->b, s->c, s->width, s->height);
  s->value = 0.0f;
  stage_run (s, embroidery_rows);
}


/*  Crosses of wool, with a row of them above and below, as on a folk blouse  */
static gint
cross_kind (const Stage *s,
            gint         column,
            gint         row,
            gfloat       cell)
{
  gint columns = (gint) ceilf ((s->x2 + 1 - s->x1) / cell);
  gint rows    = (gint) ceilf ((s->y2 + 1 - s->y1) / cell);
  gint middle  = column - columns / 2;
  gint down    = row < 0 ? -3 - row : row - rows - 2;
  gint turn;

  if (row >= 0 && row < rows)
    return stage_sample (s->b, s, s->x1 + (column + 0.5f) * cell,
                         s->y1 + (row + 0.5f) * cell) > 0.5f ? 1 : 0;

  if (down < 0 || down > 4 || column < 0 || column >= columns)
    return 0;

  /*  a zigzag with a small diamond in every second corner  */
  turn = ((middle % 8) + 8) % 8;
  turn = turn > 4 ? 8 - turn : turn;
  if (turn == down)
    return 1;
  if (down == 0 && turn == 4)
    return 2;
  if (down == 4 && turn == 0)
    return 2;

  return 0;
}

static void
cross_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Stage  *s    = data;
  gfloat  cell = MAX (3.0f, 0.047f * s->size);
  gint    y, x, k;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gfloat  u      = (x + 0.5f - s->x1) / cell;
        gfloat  v      = (y + 0.5f - s->y1) / cell;
        gint    column = (gint) floorf (u);
        gint    row    = (gint) floorf (v);
        gint    kind   = cross_kind (s, column, row, cell);
        gfloat *p      = s->pixels + 4 * ((gsize) y * s->width + x);
        gfloat  color[3];

        if (! kind)
          continue;

        u -= column + 0.5f;
        v -= row + 0.5f;

        /*  the cloth below it, in the shade of the wool  */
        memcpy (color, kind == 1 ? s->color : s->other, sizeof (color));
        craft_light (color, -0.55f);
        put (p, color, 1.0f);

        for (k = 0; k < 2; k++)
          {
            gfloat a = (k ? u - v : u + v) * 0.7071f;
            gfloat b = (k ? u + v : u - v) * 0.7071f;
            gfloat d = fabsf (a) / 0.235f;

            if (d >= 1.0f + 1.0f / cell)
              continue;

            memcpy (color, kind == 1 ? s->color : s->other, sizeof (color));
            craft_light (color, (k ? 0.20f : 0.0f) - 0.45f * d * d +
                                0.10f * (get_random (column, row + 50 * k) - 0.5f) +
                                0.09f * sinf (26.0f * b + 9.0f * a));
            put (p, color, CLAMP ((1.0f - d) * 0.235f * cell + 0.5f, 0.0f, 1.0f));
          }
      }
}

static void
draw_cross_stitch (Stage *s)
{
  gsize n = (gsize) s->width * s->height;
  gsize i;

  craft_tint (s->color, 0.0f, -0.86f, s->other);
  blur (s->letters, s->b, s->c, s->width, s->height, MAX (1.0f, 0.03f * s->size));
  stage_run (s, cross_rows);

  /*  below the wool, so after it  */
  for (i = 0; i < n; i++)
    s->shape[i] = s->pixels[4 * i + 3];
  blur (s->shape, s->b, s->c, s->width, s->height, 0.07f * s->size);
  for (i = 0; i < n; i++)
    if (s->shape[i] <= 0.0f && s->b[i] > 0.0f)
      put (s->pixels + 4 * i, stage_black, 0.5f * s->b[i]);
}


/*  As in the games of the eighties  */
static inline gboolean
pixel_is_set (const Stage *s,
              gint         column,
              gint         row,
              gfloat       cell)
{
  return stage_sample (s->b, s, s->x1 + (column + 0.5f) * cell,
                       s->y1 + (row + 0.5f) * cell) > 0.48f;
}

static void
pixel_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Stage  *s    = data;
  gfloat  cell = MAX (2.0f, RINT (0.058f * s->size));
  gint    y, x, a, b;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gint    column = (gint) floorf ((x - s->x1) / cell);
        gint    row    = (gint) floorf ((y - s->y1) / cell);
        gfloat *p      = s->pixels + 4 * ((gsize) y * s->width + x);
        gfloat  color[3];

        if (pixel_is_set (s, column, row, cell))
          {
            gint   at   = CLAMP ((gint) (s->y1 + (row + 0.5f) * cell), 0, s->height - 1);
            gint   band = (gint) (4.0f * MIN (0.99f, s->position[at]));

            craft_tint (s->color, -14.0f * band, 0.28f - 0.14f * band, color);
            if (! pixel_is_set (s, column, row - 1, cell))
              craft_light (color, 0.65f);
            else if (! pixel_is_set (s, column, row + 1, cell))
              craft_light (color, -0.38f);
            put (p, color, 1.0f);
          }
        else
          {
            gboolean line = FALSE;
            gboolean deep = FALSE;

            for (b = -1; b <= 1 && ! line; b++)
              for (a = -1; a <= 1 && ! line; a++)
                line = pixel_is_set (s, column + a, row + b, cell);

            for (b = -3; b <= 0 && ! line && ! deep; b++)
              for (a = -1; a <= 1 && ! deep; a++)
                deep = pixel_is_set (s, column + a, row + b, cell);

            if (line)
              put (p, craft_ink, 1.0f);
            else if (deep)
              {
                craft_tint (s->color, -60.0f, -0.55f, color);
                put (p, color, 1.0f);
              }
          }
      }
}

static void
draw_pixel (Stage *s)
{
  blur (s->letters, s->b, s->c, s->width, s->height, MAX (1.0f, 0.03f * s->size));
  stage_run (s, pixel_rows);
}


/*  Wet paint on paper: darker where it dried last  */
static void
watercolor_rows (gsize    offset,
                 gsize    size,
                 gpointer data)
{
  Stage *s = data;
  gint   y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat u = (x - s->x1) / s->size;
        gfloat v = (y - s->y1) / s->size;
        gfloat d, cover, wet, edge, grain;
        gfloat color[3], light[3];
        gint   c;

        d = craft_away (s, i) / s->size;
        if (d > 0.05f)
          continue;

        d    += (0.034f * (get_noise (u * 9.0f, v * 9.0f) - 0.5f) +
                 0.014f * (get_noise (u * 34.0f, v * 34.0f) - 0.5f));
        cover = CLAMP (0.5f - d * s->size * 0.8f, 0.0f, 1.0f);
        if (cover <= 0.0f)
          continue;

        wet   = get_clouds (u * 1.7f + 3.0f, v * 2.2f);
        edge  = ramp (-0.032f, -0.004f, d);
        grain = get_noise (u * 120.0f, v * 120.0f) - 0.5f;

        craft_tint (s->color, 95.0f * (wet - 0.5f), 0.0f, color);
        wet = (0.30f + 0.62f * ramp (0.25f, 0.75f, get_clouds (u * 2.6f, v * 2.6f + 8.0f)) +
               0.40f * edge + 0.10f * grain);
        wet = CLAMP (wet, 0.0f, 1.0f);

        for (c = 0; c < 3; c++)
          light[c] = 1.0f - wet * (1.0f - color[c]);
        craft_light (light, -0.12f * edge);

        put (s->pixels + 4 * i, light, cover);
      }
}

static void
draw_watercolor (Stage *s)
{
  stage_find_distance (s);
  get_depth (s->letters, s->b, s->c, s->width, s->height);
  stage_run (s, watercolor_rows);
}


/*  Pressed into thick paper  */
static void
draw_letterpress (Stage *s)
{
  gsize  n    = (gsize) s->width * s->height;
  gint   step = MAX (1, RINT (0.02f * s->size));
  gsize  i;
  gint   x, y;

  blur (s->letters, s->b, s->c, s->width, s->height, MAX (1.0f, 0.045f * s->size));
  craft_shift (s, s->letters, s->shape, 0.016f, 0.018f);

  /*  the lower edge of the hole catches the light  */
  for (i = 0; i < n; i++)
    s->shape[i] = MAX (0.0f, s->shape[i] - s->letters[i]);
  stage_paint (s, s->shape, 0.75f, stage_white);
  craft_shift (s, s->letters, s->shape, -0.010f, -0.012f);
  for (i = 0; i < n; i++)
    s->shape[i] = MAX (0.0f, s->shape[i] - s->letters[i]);
  stage_paint (s, s->shape, 0.35f, stage_black);

  for (y = 0; y < s->height; y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  p = (gsize) y * s->width + x;
        gfloat color[3];
        gfloat shade;

        if (s->letters[p] <= 0.0f)
          continue;

        shade = 1.0f - craft_at (s->b, s, x - step, y - step);
        memcpy (color, s->color, sizeof (color));
        craft_light (color, 0.10f * (get_noise ((x - s->x1) * 60.0f / s->size,
                                                (y - s->y1) * 60.0f / s->size) - 0.5f) -
                            0.62f * ramp (0.05f, 0.9f, shade));
        put (s->pixels + 4 * p, color, 0.94f * s->letters[p]);
      }
}


/*  Sheets of paper below each other, each with a smaller hole  */
static void
papercut_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  Stage  *s    = data;
  gfloat  step = MAX (1.5f, 0.034f * s->size);
  gint    off  = MAX (1, RINT (0.016f * s->size));
  gint    y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat color[3], next[3];
        gfloat depth, level, part, shade;
        gint   k;

        if (s->letters[i] <= 0.0f)
          continue;

        depth = s->b[i] / step;
        level = MIN (4.0f, floorf (depth));
        part  = CLAMP ((depth - level) * step, 0.0f, 1.0f);
        k     = (gint) level;

        craft_tint (s->color, 30.0f - 27.0f * k, 0.46f - 0.20f * k, color);
        shade = craft_at (s->b, s, x - off, y - off) / step - level;
        craft_light (color, -0.42f * (1.0f - ramp (-0.45f, 0.45f, shade)));

        if (k > 0 && part < 1.0f)
          {
            /*  a smooth edge to the sheet above it  */
            craft_tint (s->color, 30.0f - 27.0f * (k - 1), 0.46f - 0.20f * (k - 1), next);
            craft_light (next, 0.15f);
            color[0] += (next[0] - color[0]) * (1.0f - part);
            color[1] += (next[1] - color[1]) * (1.0f - part);
            color[2] += (next[2] - color[2]) * (1.0f - part);
          }

        put (s->pixels + 4 * i, color, s->letters[i]);
      }
}

static void
draw_papercut (Stage *s)
{
  stage_find_distance (s);
  craft_grow (s, s->shape, 0.06f);
  craft_shadow (s, s->shape, 0.035f, 0.1f, 0.6f);
  stage_paint (s, s->shape, 1.0f, craft_cream);
  add_fiber (s->pixels, s->shape, s->width, s->height, s->x1, s->y1, s->size, 0.03f);

  get_depth (s->letters, s->b, s->c, s->width, s->height);
  stage_run (s, papercut_rows);
}


/*  Long soft hair, combed from the inside to the outside  */
static void
fluffy_rows (gsize    offset,
             gsize    size,
             gpointer data)
{
  Stage  *s     = data;
  gfloat  step  = MAX (0.5f, 0.0060f * s->size);
  gfloat  fine  = 1.0f / MAX (1.0f, 0.0105f * s->size);
  gint    y, x, k;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat px = x, py = y;
        gfloat sum = 0.0f, cover, hair, deep;
        gfloat color[3];

        if (s->a[i] <= 0.004f)
          continue;

        /*  what is the same along a hair comes from its root  */
        for (k = 0; k < 14; k++)
          {
            gint   ix = (gint) px;
            gint   iy = (gint) py;
            gfloat gx = craft_at (s->a, s, ix + 2, iy) - craft_at (s->a, s, ix - 2, iy);
            gfloat gy = craft_at (s->a, s, ix, iy + 2) - craft_at (s->a, s, ix, iy - 2);
            gfloat l  = hypotf (gx, gy);

            sum += get_noise ((px - s->x1) * fine, (py - s->y1) * fine);
            /*  and it hangs a little  */
            gx = l > 1e-5f ? gx / l : 0.0f;
            gy = l > 1e-5f ? gy / l : 0.0f;
            px += step * (gx + 0.15f);
            py += step * (gy - 0.45f);
          }

        hair  = CLAMP ((sum / 14.0f - 0.5f) * 3.2f + 0.5f, 0.0f, 1.0f);
        cover = ramp (0.30f, 0.52f, s->a[i] + 0.52f * (hair - 0.5f));
        cover = MAX (cover, s->letters[i]);
        if (cover <= 0.0f)
          continue;

        deep = ramp (0.2f, 0.85f, s->a[i]);
        memcpy (color, s->color, sizeof (color));
        craft_light (color, 0.62f * (hair - 0.55f) + 0.30f * deep - 0.12f -
                            0.14f * s->position[y]);
        put (s->pixels + 4 * i, color, cover);
      }
}

static void
draw_fluffy (Stage *s)
{
  stage_find_distance (s);
  craft_grow (s, s->shape, 0.022f);
  craft_shadow (s, s->shape, 0.05f, 0.14f, 0.5f);
  blur (s->shape, s->a, s->c, s->width, s->height, 0.095f * s->size);
  stage_run (s, fluffy_rows);
}


/*  Warm in the middle, then all the colors, as on a photo of heat  */
static void
aura_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  Stage *s = data;
  gint   y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat u, v, d, cover, grain;
        gfloat color[3];

        if (s->a[i] <= 0.0f)
          continue;

        u     = (x - s->x1) / s->size;
        v     = (y - s->y1) / s->size;
        d     = 1.0f - MIN (1.0f, 1.55f * s->a[i]);
        d    += 0.22f * (get_clouds (u * 1.1f, v * 1.1f) - 0.5f);
        d     = CLAMP (d, 0.0f, 1.0f);
        grain = get_random (x, y) - 0.5f;

        craft_tint (s->color, 24.0f - 165.0f * d * d,
                    0.55f * (1.0f - ramp (0.0f, 0.45f, d)), color);
        craft_light (color, 0.10f * grain);
        cover = ramp (0.0f, 0.30f, s->a[i]);
        put (s->pixels + 4 * i, color, cover * (0.97f + 0.06f * grain));
      }
}

static void
draw_aura (Stage *s)
{
  gsize  n = (gsize) s->width * s->height;
  gsize  i;

  blur (s->letters, s->a, s->c, s->width, s->height, 0.86f * s->size);
  blur (s->letters, s->b, s->c, s->width, s->height, 0.34f * s->size);
  for (i = 0; i < n; i++)
    s->a[i] = 0.55f * s->a[i] + 0.45f * s->b[i];

  stage_run (s, aura_rows);
  stage_paint (s, s->letters, 1.0f, stage_white);
}


/*  Light bulbs in a metal case, as above an old cinema  */
static void
draw_marquee (Stage *s)
{
  GArray *points  = g_array_new (FALSE, FALSE, sizeof (gfloat) * 2);
  GArray *bulbs   = g_array_new (FALSE, FALSE, sizeof (gfloat) * 2);
  gfloat  space   = 0.125f * s->size;
  gfloat  deepest = 0.0f;
  gfloat  inside;
  gfloat  last[2] = { 0.0f, 0.0f };
  gfloat  warm[3], dark[3], metal[3];
  gsize   n       = (gsize) s->width * s->height;
  gsize   i;
  gint    skip    = MAX (1, (gint) (s->size / 90.0f));
  gint    x, y;
  guint   k;

  stage_find_distance (s);
  craft_tint (s->color, 0.0f, -0.52f, dark);
  craft_tint (s->color, 38.0f, 0.72f, metal);
  warm[0] = 1.0f; warm[1] = 0.93f; warm[2] = 0.72f;

  craft_grow (s, s->shape, 0.075f);
  craft_shadow (s, s->shape, 0.05f, 0.14f, 0.65f);

  /*  the case: metal, then a dark edge, then the ground with a shade at the top  */
  stage_paint (s, s->shape, 1.0f, metal);
  craft_grow (s, s->shape, 0.045f);
  stage_paint (s, s->shape, 1.0f, dark);
  blur (s->letters, s->b, s->c, s->width, s->height, MAX (1.0f, 0.06f * s->size));
  for (y = 0; y < s->height; y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  p = (gsize) y * s->width + x;
        gfloat color[3];

        if (s->letters[p] <= 0.0f)
          continue;

        memcpy (color, s->color, sizeof (color));
        craft_light (color, -0.5f * (1.0f - ramp (0.3f, 1.0f,
                     craft_at (s->b, s, x, y - (gint) (0.03f * s->size)))));
        put (s->pixels + 4 * p, color, s->letters[p]);
      }

  /*  the bulbs follow the edge, or the middle of thin letters  */
  get_depth (s->letters, s->b, s->c, s->width, s->height);
  for (i = 0; i < n; i++)
    deepest = MAX (deepest, s->b[i]);
  inside = MIN (0.078f * s->size, 0.62f * deepest);

  for (y = s->y1; y <= s->y2; y += skip)
    for (x = s->x1; x <= s->x2; x += skip)
      {
        gfloat d = craft_at (s->b, s, x, y);

        if (d > inside - 0.75f * skip && d <= inside + 0.75f * skip)
          {
            gfloat point[2] = { x, y };

            g_array_append_val (points, point);
          }
      }

  /*  always the nearest place that is far enough from all the others  */
  while (points->len > 0 && bulbs->len < 2000)
    {
      gfloat (*p)[2] = (gfloat (*)[2]) points->data;
      gfloat   best  = G_MAXFLOAT;
      guint    found = 0;
      guint    left  = 0;

      for (k = 0; k < points->len; k++)
        {
          gfloat d = bulbs->len ? hypotf (p[k][0] - last[0], p[k][1] - last[1]) : k;

          if (d < best)
            {
              best  = d;
              found = k;
            }
        }

      last[0] = p[found][0];
      last[1] = p[found][1];
      g_array_append_val (bulbs, last);

      for (k = 0; k < points->len; k++)
        if (hypotf (p[k][0] - last[0], p[k][1] - last[1]) >= space)
          {
            p[left][0] = p[k][0];
            p[left][1] = p[k][1];
            left++;
          }
      g_array_set_size (points, left);
    }

  for (k = 0; k < bulbs->len; k++)
    {
      const gfloat *bulb = ((gfloat (*)[2]) bulbs->data)[k];
      gfloat        r    = MAX (1.0f, 0.033f * s->size);
      gint          far_ = ceilf (4.2f * r);

      for (y = MAX (0, bulb[1] - far_); y < MIN (s->height, bulb[1] + far_ + 1); y++)
        for (x = MAX (0, bulb[0] - far_); x < MIN (s->width, bulb[0] + far_ + 1); x++)
          {
            gsize   p     = (gsize) y * s->width + x;
            gfloat  d     = hypotf (x - bulb[0], y - bulb[1]);
            gfloat  light = ramp (4.0f * r, 0.6f * r, d);
            gfloat  color[3];

            memcpy (color, warm, sizeof (color));
            put (s->pixels + 4 * p, color, 0.55f * light * light * s->shape[p]);
            craft_light (color, 0.9f * ramp (r, 0.2f * r, hypotf (x - bulb[0] + 0.25f * r,
                                                                  y - bulb[1] + 0.3f * r)));
            put (s->pixels + 4 * p, color, CLAMP (r + 0.5f - d, 0.0f, 1.0f));
          }
    }

  g_array_free (points, TRUE);
  g_array_free (bulbs, TRUE);
}


/*  Too much paint  */
static void
glossy_rows (gsize    offset,
             gsize    size,
             gpointer data)
{
  Stage *s = data;
  gint   y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat n[3], color[3];
        gfloat shine;

        if (s->shape[i] <= 0.0f)
          continue;

        craft_normal (s, x, y, n);
        memcpy (color, s->color, sizeof (color));
        shine = -0.5f * n[0] - 0.68f * n[1];
        craft_light (color, shine > 0.0f ? 0.25f * shine : 0.62f * shine);
        craft_light (color, 0.9f * ramp (0.60f, 0.74f, shine) *
                            ramp (0.97f, 0.80f, shine));
        put (s->pixels + 4 * i, color, s->shape[i]);
      }
}

static void
draw_drip (Stage *s)
{
  gint l, k, x, y;

  memcpy (s->shape, s->letters, (gsize) s->width * s->height * sizeof (gfloat));

  for (l = 0; l < s->n_lines; l++)
    {
      const Line *line = &s->lines[l];
      gint        n    = (s->x2 - s->x1) / (0.105f * s->size) + 1;

      for (k = 0; k < n; k++)
        {
          gfloat cx     = s->x1 + (k + 0.2f + 0.6f * get_random (k, 3 + l)) * 0.105f * s->size;
          gfloat r      = (0.017f + 0.019f * get_random (k, 11 + l)) * s->size;
          gfloat length = get_random (k, 23 + l);
          gint   bottom = -1;

          if (get_random (k, 41 + l) < 0.25f)
            continue;

          length = (0.05f + 0.40f * length * length) * s->size;
          for (y = line->y2; y >= line->y1 && bottom < 0; y--)
            if (craft_at (s->letters, s, cx, y)     >= 0.5f &&
                craft_at (s->letters, s, cx - r, y - 0.03f * s->size) >= 0.5f &&
                craft_at (s->letters, s, cx + r, y - 0.03f * s->size) >= 0.5f)
              bottom = y;

          if (bottom < 0)
            continue;

          for (y = MAX (0, bottom - 2 * r);
               y < MIN (s->height, bottom + length + 2 * r + 2); y++)
            for (x = MAX (0, cx - 4 * r); x < MIN (s->width, cx + 4 * r + 1); x++)
              {
                gsize  i    = (gsize) y * s->width + x;
                gfloat down = (y - bottom) / MAX (1.0f, length);
                gfloat wide, d;

                /*  wide where it starts, thin, and a drop at the end  */
                wide = r * (0.72f + 2.2f * powf (1.0f - CLAMP (1.6f * down, 0.0f, 1.0f), 4.0f) +
                            0.36f * ramp (0.45f, 1.0f, down));
                if (y <= bottom + length)
                  d = fabsf (x - cx) - wide;
                else
                  d = hypotf (x - cx, y - bottom - length) - wide;

                s->shape[i] = MAX (s->shape[i], get_cover (d));
              }
        }
    }

  craft_shadow (s, s->shape, 0.03f, 0.1f, 0.5f);
  craft_inflate (s, s->shape, 0.05f, 0.016f);
  stage_run (s, glossy_rows);
}


/*  A drawing with a soft pencil  */
static void
sketch_rows (gsize    offset,
             gsize    size,
             gpointer data)
{
  Stage  *s    = data;
  gfloat  half = MAX (0.5f, 0.0085f * s->size);
  gfloat  step = MAX (2.5f, 0.037f * s->size);
  gint    y, x, k;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i     = (gsize) y * s->width + x;
        gfloat d     = craft_away (s, i);
        gfloat u     = (x - s->x1) / s->size;
        gfloat v     = (y - s->y1) / s->size;
        gfloat line  = 0.0f;
        gfloat grain = 0.55f + 0.75f * get_noise (u * 110.0f, v * 110.0f);

        if (d > 0.08f * s->size)
          continue;

        /*  once around is never enough  */
        for (k = 0; k < 3; k++)
          {
            gfloat away = (0.05f * (get_noise (u * 2.6f + 17.0f * k, v * 2.6f) - 0.5f) +
                           0.010f * k - 0.008f) * s->size;
            gfloat m    = CLAMP (half * (k == 1 ? 1.25f : 0.8f) + 0.5f - fabsf (d - away),
                                 0.0f, 1.0f);

            line = MAX (line, m * (k == 1 ? 1.0f : 0.75f));
          }

        if (d < 0.0f)
          {
            gfloat across = (x * 0.80f + y * 0.60f) / step;
            gfloat hatch;

            across += 0.5f * get_noise (u * 3.0f, v * 3.0f);
            hatch   = fabsf (across - floorf (across) - 0.5f) * 2.0f;
            hatch   = CLAMP ((hatch - 0.50f) * step * 0.5f + 0.2f, 0.0f, 1.0f);
            hatch  *= 0.55f + 0.45f * ramp (0.1f, 0.9f, s->position[y]);
            line    = MAX (line, hatch * ramp (0.0f, 0.02f * s->size, -d));
          }

        s->shape[i] = CLAMP (line * grain, 0.0f, 1.0f);
      }
}

static void
draw_sketch (Stage *s)
{
  stage_find_distance (s);
  get_depth (s->letters, s->b, s->c, s->width, s->height);
  memset (s->shape, 0, (gsize) s->width * s->height * sizeof (gfloat));
  stage_run (s, sketch_rows);
  craft_grow (s, s->a, 0.03f);
  stage_paint (s, s->a, 0.94f, craft_cream);
  stage_paint (s, s->shape, 1.0f, s->color);
}


/*  The sun above the sea, with more and more lines of water in it  */
static void
draw_stripes (Stage *s)
{
  gint n = 9;
  gint x, y;

  for (y = 0; y < s->height; y++)
    {
      gfloat p     = s->position[y];
      gfloat high  = 1.0f;
      gfloat space = 1.0f;
      gint   l;

      for (l = 0; l < s->n_lines; l++)
        if (y >= s->lines[l].y1)
          high = s->lines[l].y2 - s->lines[l].y1 + 1;

      if (p > 0.30f && p < 1.0f)
        {
          gfloat row  = (p - 0.30f) / 0.70f * n;
          gfloat part = row - floorf (row);
          gfloat gap  = 0.10f + 0.46f * (floorf (row) / (n - 1));
          gfloat unit = 0.70f * high / n;

          space = CLAMP ((fabsf (part - 0.5f * gap) - 0.5f * gap) * unit + 0.5f, 0.0f, 1.0f);
          space = part > 0.5f + 0.5f * gap ?
                  MIN (1.0f, (1.0f - part) * unit + 0.5f) : space;
        }

      for (x = 0; x < s->width; x++)
        {
          gsize i = (gsize) y * s->width + x;

          s->shape[i] = s->letters[i] * space;
        }
    }

  craft_shadow (s, s->shape, 0.02f, 0.2f, 0.45f);

  for (y = 0; y < s->height; y++)
    {
      gfloat p = s->position[y];
      gfloat color[3];

      craft_tint (s->color, 18.0f - 92.0f * p, 0.18f * (1.0f - p), color);
      for (x = 0; x < s->width; x++)
        {
          gsize i = (gsize) y * s->width + x;

          put (s->pixels + 4 * i, color, s->shape[i]);
        }
    }
}


/*  A biscuit with icing and sprinkles  */
static void
biscuit_rows (gsize    offset,
              gsize    size,
              gpointer data)
{
  static const gfloat biscuit[3] = { 0.86f, 0.62f, 0.34f };
  Stage              *s          = data;
  gint                y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i = (gsize) y * s->width + x;
        gfloat u = (x - s->x1) / s->size;
        gfloat v = (y - s->y1) / s->size;
        gfloat n[3], color[3];

        if (s->shape[i] <= 0.0f)
          continue;

        craft_normal (s, x, y, n);
        memcpy (color, biscuit, sizeof (color));
        craft_light (color, -0.45f * n[0] - 0.55f * n[1]);
        /*  brown where it was nearest to the heat  */
        craft_light (color, -0.38f * ramp (0.07f * s->size, 0.0f, s->b[i]));
        craft_light (color, 0.16f * (get_noise (u * 30.0f, v * 30.0f) - 0.5f) +
                            0.12f * (get_noise (u * 90.0f, v * 90.0f) - 0.5f) -
                            0.30f * ramp (0.83f, 0.92f, get_noise (u * 24.0f + 50.0f, v * 24.0f)));
        put (s->pixels + 4 * i, color, s->shape[i]);
      }
}

static void
draw_cookie (Stage *s)
{
  static const gfloat turns[] = { 48.0f, 130.0f, 205.0f, 290.0f, 0.0f };
  gfloat cell = 0.088f * s->size;
  gint   row, column, x, y;
  gsize  n = (gsize) s->width * s->height;

  stage_find_distance (s);
  craft_grow (s, s->shape, 0.135f);
  craft_shadow (s, s->shape, 0.045f, 0.12f, 0.6f);
  craft_inflate (s, s->shape, 0.05f, 0.022f);
  get_depth (s->shape, s->b, s->c, s->width, s->height);
  stage_run (s, biscuit_rows);

  /*  the icing, soft at the corners  */
  craft_grow (s, s->a, 0.008f);
  blur (s->a, s->shape, s->c, s->width, s->height, MAX (1.0f, 0.032f * s->size));
  {
    gfloat sharp = MAX (2.0f, 0.06f * s->size);
    gsize  i;

    for (i = 0; i < n; i++)
      s->shape[i] = MAX (s->letters[i],
                         CLAMP ((s->shape[i] - 0.48f) * sharp + 0.5f, 0.0f, 1.0f));
  }
  stage_blur (s, s->shape, s->b, 0.035f);
  paint_mask (s->pixels, s->b, s->width, s->height,
              RINT (0.014f * s->size), 0.38f, stage_black);
  craft_inflate (s, s->shape, 0.045f, 0.02f);
  stage_run (s, glossy_rows);

  get_depth (s->letters, s->b, s->c, s->width, s->height);

  for (row = 0; row <= (s->y2 - s->y1) / cell; row++)
    for (column = 0; column <= (s->x2 - s->x1) / cell; column++)
      {
        gfloat cx     = s->x1 + (column + 0.2f + 0.6f * get_random (column, row)) * cell;
        gfloat cy     = s->y1 + (row    + 0.2f + 0.6f * get_random (row, column + 31)) * cell;
        gfloat angle  = G_PI * get_random (column + 7, row);
        gfloat r      = MAX (0.8f, 0.0105f * s->size);
        gfloat length = 0.021f * s->size;
        gfloat reach  = length + r + 2.0f;
        gfloat color[3];
        gint   which  = (gint) (4.99f * get_random (column, row + 90));

        if (craft_at (s->b, s, cx, cy) < 0.035f * s->size ||
            get_random (column + 3, row + 61) < 0.25f)
          continue;

        if (which == 4)
          memcpy (color, stage_white, sizeof (color));
        else
          craft_tint (s->color, turns[which], 0.15f, color);

        for (y = MAX (0, cy - reach); y < MIN (s->height, cy + reach); y++)
          for (x = MAX (0, cx - reach); x < MIN (s->width, cx + reach); x++)
            {
              gfloat a    = (x - cx) * cosf (angle) + (y - cy) * sinf (angle);
              gfloat b    = (y - cy) * cosf (angle) - (x - cx) * sinf (angle);
              gfloat over = MAX (0.0f, fabsf (a) - length);
              gfloat d    = hypotf (over, b) - r;
              gfloat *p   = s->pixels + 4 * ((gsize) y * s->width + x);

              put (p, stage_black, 0.25f * CLAMP (0.5f - (d - 1.2f) * 0.5f, 0.0f, 1.0f));
              put (p, color, get_cover (d));
            }
      }
}


/*  From a can, on a wall  */
static void
spray_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Stage  *s    = data;
  gfloat  cell = MAX (1.0f, 0.013f * s->size);
  gint    y, x, a, b;

  for (y = offset; y < (gint) (offset + size); y++)
    for (x = 0; x < s->width; x++)
      {
        gsize  i    = (gsize) y * s->width + x;
        gfloat far_ = s->b[i];
        gfloat u    = x / cell;
        gfloat v    = y / cell;
        gfloat m, cloud;

        if (far_ <= 0.001f && s->letters[i] <= 0.0f)
          {
            s->shape[i] = 0.0f;
            continue;
          }

        cloud = get_clouds ((x - s->x1) * 2.4f / s->size, (y - s->y1) * 2.4f / s->size);
        m     = ramp (0.30f, 0.72f, s->a[i]);
        m     = MAX (m, 0.42f * far_ * (0.5f + cloud));

        /*  drops, fewer of them farther away  */
        for (b = -1; b <= 1; b++)
          for (a = -1; a <= 1; a++)
            {
              gint   cx = (gint) floorf (u) + a;
              gint   cy = (gint) floorf (v) + b;
              gfloat r  = get_random (cx, cy + 400);

              if (r < 0.62f * far_ * far_ + 0.10f * far_)
                {
                  gfloat d = hypotf (u - cx - get_random (cx + 9, cy),
                                     v - cy - get_random (cy, cx + 9));

                  m = MAX (m, CLAMP ((0.25f + 0.5f * get_random (cy, cx) - d) * cell + 0.5f,
                                     0.0f, 1.0f));
                }
            }

        s->shape[i] = MAX (m, s->letters[i] * (0.97f + 0.03f * cloud));
      }
}

static void
draw_spray (Stage *s)
{
  gint k, x, y;

  blur (s->letters, s->a, s->c, s->width, s->height, MAX (1.0f, 0.06f * s->size));
  blur (s->letters, s->b, s->c, s->width, s->height, 0.34f * s->size);
  stage_run (s, spray_rows);

  /*  a few places got too much of it  */
  for (k = 0; k < (s->x2 - s->x1) / (0.42f * s->size) + 1; k++)
    {
      gfloat cx     = s->x1 + (k + get_random (k, 71)) * 0.42f * s->size;
      gfloat r      = MAX (0.7f, 0.0105f * s->size);
      gfloat length = (0.12f + 0.4f * get_random (k, 72)) * s->size;
      gint   bottom = -1;

      for (y = s->y2; y >= s->y1 && bottom < 0; y--)
        if (craft_at (s->letters, s, cx, y) >= 0.5f)
          bottom = y;

      if (bottom < 0)
        continue;

      for (y = bottom - 2; y < MIN (s->height, bottom + length + 3 * r); y++)
        for (x = MAX (0, cx - 3 * r); x < MIN (s->width, cx + 3 * r + 1); x++)
          {
            gsize  i = (gsize) y * s->width + x;
            gfloat d = y <= bottom + length ? fabsf (x - cx) - r :
                       hypotf (x - cx, y - bottom - length) - 1.25f * r;

            s->shape[i] = MAX (s->shape[i], get_cover (d));
          }
    }

  stage_paint (s, s->shape, 1.0f, s->color);

  /*  light on the upper half, from a second can  */
  {
    gfloat light[3];
    gsize  i;

    craft_tint (s->color, 22.0f, 0.55f, light);
    for (y = 0, i = 0; y < s->height; y++)
      for (x = 0; x < s->width; x++, i++)
        {
          gfloat m = (ramp (0.62f, 0.0f, s->position[y]) * s->letters[i] *
                      ramp (0.45f, 0.95f, s->a[i]));

          m *= 0.55f + 0.75f * get_random (x / MAX (1, (gint) (0.012f * s->size)),
                                           y / MAX (1, (gint) (0.012f * s->size)));
          put (s->pixels + 4 * i, light, CLAMP (0.8f * m, 0.0f, 1.0f));
        }
  }
}


static void
draw_craft (Stage *s)
{
  switch (s->look)
    {
    case LOOK_SPLICE:       draw_splice (s);       break;
    case LOOK_LONG_SHADOW:  draw_long_shadow (s);  break;
    case LOOK_HALFTONE:     draw_halftone (s);     break;
    case LOOK_MISPRINT:     draw_misprint (s);     break;
    case LOOK_BALLOON:      draw_balloon (s);      break;
    case LOOK_VARSITY:      draw_varsity (s);      break;
    case LOOK_EMBROIDERY:   draw_embroidery (s);   break;
    case LOOK_CROSS_STITCH: draw_cross_stitch (s); break;
    case LOOK_PIXEL:        draw_pixel (s);        break;
    case LOOK_WATERCOLOR:   draw_watercolor (s);   break;
    case LOOK_LETTERPRESS:  draw_letterpress (s);  break;
    case LOOK_PAPERCUT:     draw_papercut (s);     break;
    case LOOK_FLUFFY:       draw_fluffy (s);       break;
    case LOOK_AURA:         draw_aura (s);         break;
    case LOOK_MARQUEE:      draw_marquee (s);      break;
    case LOOK_DRIP:         draw_drip (s);         break;
    case LOOK_SKETCH:       draw_sketch (s);       break;
    case LOOK_STRIPES:      draw_stripes (s);      break;
    case LOOK_COOKIE:       draw_cookie (s);       break;
    case LOOK_SPRAY:        draw_spray (s);        break;
    default:                                       break;
    }
}
