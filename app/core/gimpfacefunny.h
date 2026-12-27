/* gimpfacefunny.h — Funny effects which Dafin has, too.
 *
 * exports: nothing, it is a part of gimpfaceeffects.c
 * used_by: app/core/gimpfaceeffects.c
 * related: the main.frag of each face effect of Dafin, where the numbers come from
 * rules:   an amount of FUNNY_USUAL looks as it does in Dafin
 *          what moves there is one moment here
 * agent:   claude-sonnet-5-6 | anthropic | 2026-12-27 | Dafin's effects | created
 */

#pragma once

#define FUNNY_USUAL 0.7
#define JELLY_TIME  0.4

static inline void sample (const gfloat *src,
                           gint          width,
                           gint          height,
                           gdouble       x,
                           gdouble       y,
                           gfloat       *color);

/*  Dafin measures in eye distances, from between the eyes  */
typedef struct
{
  gdouble x, y;       /*  between the eyes                    */
  gdouble unit;       /*  from one eye to the other           */
  gdouble chin;       /*  how far down it is, in @unit        */
} Eyes;

static Eyes
funny_eyes (const Head *head)
{
  Eyes e;

  e.x    = (head->eye[0].x + head->eye[1].x) / 2.0;
  e.y    = (head->eye[0].y + head->eye[1].y) / 2.0;
  e.unit = MAX (hypot (head->eye[1].x - head->eye[0].x,
                       head->eye[1].y - head->eye[0].y), 0.3);
  e.chin = (head->chin.y - e.y) / e.unit;

  return e;
}

/*  How much narrower the face of Mewing is at height y  */
static gdouble
mewing_narrow (gdouble y,
               gdouble chin)
{
  gdouble temple = 0.06 * fade (-0.9, 0.2, y);
  gdouble vee    = 0.30 * fade (0.25, chin * 0.92, y);

  return (temple + vee) * (1.0 - fade (chin + 0.25, chin + 1.1, y));
}

/*  Where to read for the pixel at @p, for the effects which move things  */
static Point
funny_reshape (const Head *head,
               Point       p)
{
  const gfloat *a    = head->amounts;
  Eyes          e    = funny_eyes (head);
  gdouble       chin = CLAMP (e.chin, 1.0, 2.6);

  if (a[GIMP_FACE_FISHEYE] > 0.0f)
    {
      gdouble rx = head->half_width * 1.1;
      gdouble ry = MAX (head->chin.y - head->forehead.y, 1.0) / 2.0 * 1.1;
      gdouble fx = (p.x - head->middle.x) / rx;
      gdouble fy = (p.y - head->middle.y) / ry;
      gdouble t  = sqrt (fx * fx + fy * fy);

      if (t < 1.0 && t > 1e-6)
        {
          gdouble k     = 1.0 + MIN (0.4 * a[GIMP_FACE_FISHEYE] / FUNNY_USUAL, 0.8);
          gdouble blend = 1.0 - fade (0.6, 1.0, t);
          gdouble to    = mix (t, pow (t, k), blend);

          p.x = head->middle.x + fx * to / t * rx;
          p.y = head->middle.y + fy * to / t * ry;
        }
    }

  if (a[GIMP_FACE_JELLY] > 0.0f)
    {
      gdouble cy = e.y + chin * 0.2 * e.unit;
      gdouble fx = (p.x - e.x) / e.unit;
      gdouble fy = (p.y - cy) / e.unit;
      gdouble t  = hypot (fx / 1.45, fy / (chin * 0.95));

      if (t < 1.0)
        {
          gdouble much = 0.06 * MIN (0.6 * a[GIMP_FACE_JELLY] / FUNNY_USUAL, 1.0) *
                         (1.0 - fade (0.55, 1.0, t));
          gdouble ox   = sin (fy * 5.0 + JELLY_TIME * 9.0) +
                         0.5 * sin (fy * 9.0 - JELLY_TIME * 13.0);
          gdouble oy   = cos (fx * 5.0 + JELLY_TIME * 7.0) +
                         0.5 * sin (fx * 8.0 + JELLY_TIME * 11.0);

          p.x += ox * much * e.unit;
          p.y += oy * much * e.unit;
        }
    }

  if (a[GIMP_FACE_WIDE_MOUTH] > 0.0f)
    {
      gdouble k  = a[GIMP_FACE_WIDE_MOUTH] / FUNNY_USUAL;
      gdouble r  = head->mouth_width * 1.2;
      gdouble dx = p.x - head->mouth.x;
      gdouble dy = p.y - head->mouth.y;
      gdouble t  = hypot (dx, dy) / r;

      if (t < 1.0)
        {
          gdouble much = 1.0 - fade (0.0, 1.0, t);

          p.x = head->mouth.x + dx / mix (1.0, 1.0 + 0.6 * k, much);
          p.y = head->mouth.y + dy / mix (1.0, 1.0 + 0.25 * k, much);
        }
    }

  if (a[GIMP_FACE_MEWING] > 0.0f)
    {
      gdouble k       = a[GIMP_FACE_MEWING] / FUNNY_USUAL;
      gdouble jaw     = MIN (k, 1.5);
      gdouble forward = MIN (0.7 * k, 1.0);
      gdouble smolder = MIN (0.5 * k, 1.0);
      gdouble tall    = CLAMP (e.chin, 1.2, 3.0);
      gdouble mouth   = CLAMP ((head->mouth.y - e.y) / e.unit, 0.6, tall - 0.3);
      gdouble fx      = (p.x - e.x) / e.unit;
      gdouble fy      = (p.y - e.y) / e.unit;
      gdouble mask, middle;
      Point   m;
      gint    i;

      /*  narrow, with a sharp jaw  */
      fx *= 1.0 + jaw * mewing_narrow (fy, tall) * (1.0 - fade (1.3, 3.2, fabs (fx)));

      /*  a long chin  */
      mask   = fade (mouth, tall - 0.05, fy) * (1.0 - fade (tall + 0.3, tall + 1.2, fy));
      middle = 1.0 - fade (0.25, 1.0, fabs (fx));
      fy    -= 0.34 * forward * mask * (0.35 + 0.65 * middle);

      /*  hooded eyes  */
      for (i = 0; i < 2; i++)
        {
          gdouble ex = fx - (head->eye[i].x - e.x) / e.unit;
          gdouble ey = fy - (head->eye[i].y - e.y) / e.unit;

          if (ey <= 0.0)
            fy -= 0.26 * smolder * exp (-(pow (ex / 0.42, 2.0) +
                                          pow ((ey + 0.14) / 0.24, 2.0)));
          if (ey >= 0.0)
            fy += 0.20 * smolder * exp (-(pow (ex / 0.34, 2.0) +
                                          pow ((ey - 0.1) / 0.16, 2.0)));
        }

      p.x = e.x + fx * e.unit;
      p.y = e.y + fy * e.unit;

      /*  a small mouth  */
      m = head->mouth;
      p = magnify (p, m, 0.62 * e.unit, 0.34 * e.unit,
                   -0.16 * jaw / 1.5 * (0.4 + 0.6 * forward), 0.0);
    }

  return p;
}

/*  The shadows, lights and brows of Mewing  */
static void
mewing_paint (const Head *head,
              Point       p,
              gfloat     *color)
{
  gdouble k          = head->amounts[GIMP_FACE_MEWING] / FUNNY_USUAL;
  gdouble definition = MIN (0.6 * k, 1.0);
  gdouble brows      = MIN (0.8 * k, 1.0);
  Eyes    e          = funny_eyes (head);
  gdouble tall       = CLAMP (e.chin, 1.2, 3.0);
  gdouble ox         = (p.x - e.x) / e.unit;
  gdouble oy         = (p.y - e.y) / e.unit;
  gdouble sx         = fabs (ox);
  gdouble half       = 1.12 / (1.0 + MIN (k, 1.5) * mewing_narrow (oy, tall));
  gdouble inside     = sx / half;
  gdouble line       = 0.55 + 0.45 * (1.2 - sx);
  gdouble pixel      = 1.0 / (head->frame.size * e.unit);
  gdouble hollow, edge, cheek, tip, stroke = 0.0, ridge = 0.0;
  gdouble dark[3]    = { 0.20, 0.16, 0.14 };
  gint    i, c;

  hollow = exp (-pow ((oy - line) / 0.16, 2.0)) *
           fade (0.35, 0.7, sx) * (1.0 - fade (0.95, 1.2, sx));
  edge   = fade (0.72, 0.97, inside) * (1.0 - fade (0.99, 1.1, inside)) *
           fade (0.35, 0.9, oy) * (1.0 - fade (tall - 1.0, tall - 0.55, oy));
  cheek  = exp (-pow ((oy - line + 0.22) / 0.11, 2.0)) *
           fade (0.4, 0.75, sx) * (1.0 - fade (0.95, 1.15, sx));
  tip    = exp (-(pow (ox / 0.3, 2.0) + pow ((oy - tall + 0.28) / 0.2, 2.0)));

  for (i = 0; i < 2; i++)
    {
      gdouble ex = (p.x - head->eye[i].x) / e.unit;
      gdouble ey = (p.y - head->eye[i].y) / e.unit;
      gdouble u  = i == 0 ? ex : -ex;          /*  to the nose  */
      gdouble t  = CLAMP ((u + 0.46) / 0.88, 0.0, 1.0);
      gdouble yb = mix (-0.46, -0.21, t) - 0.05 * sin (G_PI * t);
      gdouble h  = mix (0.03, 0.07, fade (0.0, 0.7, t)) *
                   (1.0 - 0.45 * fade (0.8, 1.0, t));
      gdouble at = fade (-0.48, -0.38, u) * (1.0 - fade (0.38, 0.44, u));

      stroke = MAX (stroke, at * (1.0 - fade (0.0, 2.5 * pixel, fabs (ey - yb) - h)));
      ridge  = MAX (ridge, at * exp (-pow ((ey - (yb + 0.16)) / 0.11, 2.0)));
    }

  for (c = 0; c < 3; c++)
    {
      gdouble v = color[c];

      v *= 1.0 - definition * (0.32 * hollow + 0.42 * edge);
      v += definition * (0.10 * cheek + 0.06 * tip);
      v *= 1.0 - brows * 0.22 * ridge;
      v  = mix (v, v * dark[c], brows * stroke * 0.94);

      color[c] = CLAMP (v, 0.0, 1.0);
    }
}

/*  A color of the photo, at a place in the face  */
static void
funny_sample (const Head   *head,
              const gfloat *photo,
              gint          x,
              gint          y,
              gint          width,
              gint          height,
              Point         at,
              gfloat       *color)
{
  const GimpFaceFrame *f  = &head->frame;
  gdouble              px = f->x + at.x * f->right[0] + at.y * f->down[0];
  gdouble              py = f->y + at.x * f->right[1] + at.y * f->down[1];

  sample (photo, width, height, px - x - 0.5, py - y - 0.5, color);
}

/*  The average color of the skin, for the cutout  */
static void
cutout_skin (const Head   *head,
             const gfloat *photo,
             gint          x,
             gint          y,
             gint          width,
             gint          height,
             gfloat       *skin)
{
  static const gdouble at[8][2] =
  {
    { -0.62, 0.75 }, { 0.62, 0.75 }, { -0.5, 0.95 }, { 0.5, 0.95 },
    { 0.0, -0.55 }, { -0.3, -0.5 }, { 0.3, -0.5 }, { 0.0, 0.3 }
  };
  Eyes e = funny_eyes (head);
  gint i, c;

  skin[0] = skin[1] = skin[2] = 0.0f;

  for (i = 0; i < 8; i++)
    {
      Point  p = { e.x + at[i][0] * e.unit, e.y + at[i][1] * e.unit };
      gfloat color[4];

      funny_sample (head, photo, x, y, width, height, p, color);

      for (c = 0; c < 3; c++)
        skin[c] += color[c] / 8.0f;
    }
}

/*  A blank face with only large eyes and a large mouth  */
static void
cutout_paint (const Head   *head,
              const gfloat *photo,
              gint          x,
              gint          y,
              gint          width,
              gint          height,
              const gfloat *skin,
              Point         p,
              gfloat       *color)
{
  gdouble a     = head->amounts[GIMP_FACE_CUTOUT];
  gdouble grow  = 1.0 + MIN (0.6 * a / FUNNY_USUAL, 1.4);
  gdouble soft  = 0.04 + (0.45 - 0.04) * 0.45;
  Eyes    e     = funny_eyes (head);
  gdouble chin  = CLAMP (e.chin, 1.0, 2.6);
  gdouble fx    = (p.x - e.x) / e.unit / 1.2;
  gdouble fy    = ((p.y - e.y) / e.unit - chin * 0.2) / (chin * 0.8);
  gdouble face  = 1.0 - fade (1.0 - soft * 0.5, 1.0, hypot (fx, fy));
  gdouble shade, wide, t, m;
  gfloat  result[3], part[4];
  Point   at, from;
  gint    i, c;

  face *= fade (0.0, 0.25, a);
  if (face <= 0.0)
    return;

  shade = 1.0 - 0.16 * fade (0.35, 1.0, hypot (fx, fy)) +
          0.05 * (1.0 - fade (0.0, 0.7, hypot (fx + 0.25, fy + 0.35)));

  for (c = 0; c < 3; c++)
    result[c] = mix (color[c], skin[c] * shade, face);

  for (i = 0; i < 2; i++)
    {
      at.x = e.x + (head->eye[i].x - e.x) * (1.0 + 0.32 * (grow - 1.0));
      at.y = e.y + (head->eye[i].y - e.y) * (1.0 + 0.32 * (grow - 1.0));
      t    = hypot ((p.x - at.x) / (0.33 * grow * e.unit),
                    (p.y - at.y) / (0.21 * grow * e.unit));
      m    = (1.0 - fade (1.0 - soft, 1.0, t)) * face;

      if (m <= 0.0)
        continue;

      from.x = head->eye[i].x + (p.x - at.x) / grow;
      from.y = head->eye[i].y + (p.y - at.y) / grow;
      funny_sample (head, photo, x, y, width, height, from, part);

      for (c = 0; c < 3; c++)
        result[c] = mix (result[c], part[c], m);
    }

  wide = CLAMP (head->mouth_width / e.unit, 0.4, 1.6);
  at.x = head->mouth.x;
  at.y = head->mouth.y + 0.12 * (grow - 1.0) * e.unit;
  t    = hypot ((p.x - at.x) / (0.66 * wide * grow * e.unit),
                (p.y - at.y) / (0.27 * grow * e.unit));
  m    = (1.0 - fade (1.0 - soft, 1.0, t)) * face;

  if (m > 0.0)
    {
      from.x = head->mouth.x + (p.x - at.x) / grow;
      from.y = head->mouth.y + (p.y - at.y) / grow;
      funny_sample (head, photo, x, y, width, height, from, part);

      for (c = 0; c < 3; c++)
        result[c] = mix (result[c], part[c], m);
    }

  for (c = 0; c < 3; c++)
    color[c] = result[c];
}
