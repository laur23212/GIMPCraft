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

/* gimpfacegaze.h — Lets the eyes in a photo look somewhere else.
 *
 * exports: Eye, eye_init(), eye_turn(), eye_get_gaze()
 * used_by: app/core/gimpfaceeffects.c, which includes it
 * rules:   Everything comes from the photo itself: the iris is moved, the white
 *          where it was is continued, and the lids follow. Nothing is drawn.
 *          A gaze is the sine of the angle to the camera, 0, 0 looks into it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | eye direction | created
 */

#pragma once


/*  the radius of an eyeball, in radii of its iris  */
#define EYE_BALL         2.05
#define EYE_N_LID        9
#define EYE_N_RINGS      24
#define EYE_N_TERMS      6

typedef struct
{
  gdouble x, y;               /*  the middle between the corners, in pixels    */
  gdouble right[2];           /*  one pixel along the eye, and across          */
  gdouble down[2];
  gdouble width;              /*  from corner to corner                        */
  gdouble upper[EYE_N_LID];   /*  the lids, from corner to corner              */
  gdouble lower[EYE_N_LID];
  gdouble at[EYE_N_LID][2];   /*  and where along the eye these points are     */
  gdouble iris[2];            /*  where the iris is                            */
  gdouble radius;
  gdouble ahead[2];           /*  where it is when the eye looks at the camera */
  gdouble open;               /*  how high the opening is, 1 is the width      */
} Eye;

/*  the lids in the mesh, from the left corner to the right one in the picture  */
static const gint eye_points[2][2][EYE_N_LID] =
{
  { {  33, 246, 161, 160, 159, 158, 157, 173, 133 },
    {  33,   7, 163, 144, 145, 153, 154, 155, 133 } },
  { { 362, 398, 384, 385, 386, 387, 388, 466, 263 },
    { 362, 382, 381, 380, 374, 373, 390, 249, 263 } }
};


static inline void
eye_to_local (const Eye *eye,
              gdouble    x,
              gdouble    y,
              gdouble   *u,
              gdouble   *v)
{
  x -= eye->x;
  y -= eye->y;

  *u = x * eye->right[0] + y * eye->right[1];
  *v = x * eye->down[0]  + y * eye->down[1];
}

static inline void
eye_to_photo (const Eye *eye,
              gdouble    u,
              gdouble    v,
              gdouble   *x,
              gdouble   *y)
{
  *x = eye->x + u * eye->right[0] + v * eye->down[0];
  *y = eye->y + u * eye->right[1] + v * eye->down[1];
}

/*  Where a lid is at @u. A smooth curve through its points  */
static gdouble
eye_lid (const Eye *eye,
         gint       lower,
         gdouble    u)
{
  const gdouble *lid = lower ? eye->lower : eye->upper;
  gint           i;
  gdouble        x0, x1, y0, y1, h, t, m0, m1;

#define LID_AT(k) (eye->at[k][lower])
#define LID_SLOPE(k) \
  ((lid[MIN (k + 1, EYE_N_LID - 1)] - lid[MAX (k - 1, 0)]) / \
   MAX (LID_AT (MIN (k + 1, EYE_N_LID - 1)) - LID_AT (MAX (k - 1, 0)), 1e-3))

  if (u <= LID_AT (0))
    return lid[0];
  if (u >= LID_AT (EYE_N_LID - 1))
    return lid[EYE_N_LID - 1];

  for (i = 0; i < EYE_N_LID - 2 && u > LID_AT (i + 1); i++);

  x0 = LID_AT (i);
  x1 = LID_AT (i + 1);
  y0 = lid[i];
  y1 = lid[i + 1];
  h  = MAX (x1 - x0, 1e-3);
  t  = (u - x0) / h;
  m0 = LID_SLOPE (i) * h;
  m1 = LID_SLOPE (i + 1) * h;

#undef LID_AT
#undef LID_SLOPE

  return (((2.0 * t - 3.0) * t * t + 1.0) * y0 + (((t - 2.0) * t + 1.0) * t) * m0 +
          ((3.0 - 2.0 * t) * t * t) * y1 + ((t - 1.0) * t * t) * m1);
}

/*  How far inside of the opening a place is, in pixels, less than 0 outside  */
static inline gdouble
eye_depth (const Eye *eye,
           gdouble    u,
           gdouble    v,
           gdouble    upper,
           gdouble    lower)
{
  gdouble side = eye->width / 2.0 - fabs (u);
  gdouble d    = MIN (v - upper, lower - v);

  /*  the corners are sharp, so it gets less there quickly  */
  return MIN (d, side * 0.6);
}

static inline gdouble
eye_luma (const gfloat *photo,
          gint          width,
          gint          height,
          gdouble       x,
          gdouble       y)
{
  gfloat c[4];

  sample (photo, width, height, x - 0.5, y - 0.5, c);

  return 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2];
}

/*  The network only guesses how large the iris is. Where the picture gets
 *  brighter to the left and to the right is its edge.
 */
static void
eye_find_iris (Eye          *eye,
               const gfloat *photo,
               gint          width,
               gint          height)
{
  gdouble cu   = eye->iris[0];
  gdouble cv   = eye->iris[1];
  gdouble w    = eye->width;
  gdouble best = 0.0;
  gdouble r, du, dv;

  eye->radius = 0.200 * w;

  for (r = 0.150 * w; r <= 0.255 * w; r += 0.007 * w)
    for (du = -0.07 * w; du <= 0.0701 * w; du += 0.0175 * w)
      for (dv = -0.04 * w; dv <= 0.0801 * w; dv += 0.02 * w)
        {
          gdouble sum[2]  = { 0.0, 0.0 };
          gdouble many[2] = { 0.0, 0.0 };
          gdouble score;
          gint    i, side;

          for (side = 0; side < 2; side++)
            for (i = -3; i <= 5; i++)
              {
                gdouble a  = i * G_PI / 15.0;
                gdouble ku = (side ? 1.0 : -1.0) * cos (a);
                gdouble kv = sin (a);
                gdouble u  = cu + du + ku * r;
                gdouble v  = cv + dv + kv * r;
                gdouble x1, y1, x2, y2, step = 0.16 * r;

                if (eye_depth (eye, u, v, eye_lid (eye, 0, u),
                               eye_lid (eye, 1, u)) < 0.03 * w)
                  continue;

                eye_to_photo (eye, u - ku * step, v - kv * step, &x1, &y1);
                eye_to_photo (eye, u + ku * step, v + kv * step, &x2, &y2);

                sum[side]  += (eye_luma (photo, width, height, x2, y2) -
                               eye_luma (photo, width, height, x1, y1));
                many[side] += 1.0;
              }

          if (many[0] + many[1] < 5.0)
            continue;

          /*  one side can be hidden in the corner  */
          for (side = 0; side < 2; side++)
            sum[side] = many[side] >= 2.0 ? sum[side] / many[side] : -1.0;

          if (sum[0] < -0.9)
            score = 0.8 * sum[1];
          else if (sum[1] < -0.9)
            score = 0.8 * sum[0];
          else
            score = 0.5 * (sum[0] + sum[1]) + 0.5 * MIN (sum[0], sum[1]);

          score -= (0.30 * hypot (du, dv) + 0.9 * fabs (r - 0.200 * w)) / w * 0.35;

          if (score > best)
            {
              best         = score;
              eye->radius  = r;
              eye->iris[0] = cu + du;
              eye->iris[1] = cv + dv;
            }
        }
}

/*  The lids of the network are a little beside the real ones, which is a lot in
 *  something as small as an eye. Moves both to where the picture has an edge:
 *  below the lower one there is skin, above the upper one there are lashes.
 */
static void
eye_find_lids (Eye          *eye,
               const gfloat *photo,
               gint          width,
               gint          height)
{
  gdouble w       = eye->width;
  gdouble skin[3] = { 0.0, 0.0, 0.0 };
  gdouble found[2][3];
  gdouble old[2][EYE_N_LID];
  gint    i, c, lower;

  for (i = 1; i < EYE_N_LID - 1; i++)
    {
      gfloat  p[4];
      gdouble x, y;

      eye_to_photo (eye, eye->at[i][1], eye->lower[i] + 0.22 * w, &x, &y);
      sample (photo, width, height, x - 0.5, y - 0.5, p);
      for (c = 0; c < 3; c++)
        skin[c] += p[c] / (EYE_N_LID - 2);
    }

  memcpy (old[0], eye->upper, sizeof (eye->upper));
  memcpy (old[1], eye->lower, sizeof (eye->lower));

  for (lower = 1; lower >= 0; lower--)
    {
      gdouble best = -1e9;
      gdouble shift, tilt, round;

      found[lower][0] = found[lower][1] = found[lower][2] = 0.0;

      for (shift = -0.04; shift <= 0.1201; shift += 0.01)
        for (tilt = -0.06; tilt <= 0.0601; tilt += 0.02)
          for (round = -0.02; round <= 0.0601; round += 0.02)
          {
            gdouble score = 0.0;
            gdouble hint  = lower ? 0.03 : 0.5 * found[1][0];
            gint    n     = 0;
            gdouble t;

            for (t = -0.36; t <= 0.3601; t += 0.04)
              {
                gdouble u = t * w;
                gdouble v = eye_lid (eye, lower, u) + (shift + tilt * t +
                                                         (lower ? round : - round) *
                                                         (1.0 - 4.0 * t * t)) * w;
                gfloat  in[4], out[4];
                gdouble x, y, l_in, l_out;

                eye_to_photo (eye, u, v + (lower ? -0.035 : 0.035) * w, &x, &y);
                sample (photo, width, height, x - 0.5, y - 0.5, in);
                eye_to_photo (eye, u, v + (lower ? 0.035 : -0.030) * w, &x, &y);
                sample (photo, width, height, x - 0.5, y - 0.5, out);

                l_in  = 0.30 * in[0]  + 0.59 * in[1]  + 0.11 * in[2];
                l_out = 0.30 * out[0] + 0.59 * out[1] + 0.11 * out[2];

                if (lower)
                  {
                    /*  how unlike skin it is, in brightness and in redness  */
                    gdouble l = 0.30 * skin[0] + 0.59 * skin[1] + 0.11 * skin[2];
                    gdouble r = skin[0] - skin[1];

                    score += (0.5 * fabs (l_in  - l) + 1.6 * fabs (in[0]  - in[1]  - r) -
                              0.5 * fabs (l_out - l) - 1.6 * fabs (out[0] - out[1] - r));
                  }
                else if (fabs (u - eye->iris[0]) > 0.9 * eye->radius)
                  {
                    score += l_in - l_out;
                  }
                else
                  {
                    /*  the lashes are not brighter than the iris  */
                    score += 0.4 * MIN (l_in - l_out, 0.05);
                  }
                n++;
              }

            score = score / n - 0.45 * fabs (shift - hint) - 0.25 * fabs (tilt) -
                     0.35 * fabs (round);

            if (score > best)
              {
                best            = score;
                found[lower][0] = shift;
                found[lower][1] = tilt;
                found[lower][2] = lower ? round : - round;
              }
          }
    }

  for (i = 0; i < EYE_N_LID; i++)
    for (lower = 0; lower < 2; lower++)
      {
        gdouble t   = eye->at[i][lower] / w;
        gdouble all = (found[0][0] + found[1][0]) / 2.0;
        gdouble own = (found[lower][0] + found[lower][1] * t) * w;
        gdouble bow = CLAMP (1.0 - 4.0 * t * t, 0.0, 1.0);

        /*  both end in the same corners  */
        own = mix (all * w, own, sqrt (bow)) + found[lower][2] * bow * w;

        if (lower)
          eye->lower[i] = old[1][i] + own;
        else
          eye->upper[i] = old[0][i] + own;
      }
}

/*  @photo starts at @x, @y. Returns FALSE when the eye is closed, or too small  */
static gboolean
eye_init (Eye            *eye,
          const GimpFace *face,
          gint            which,
          const gfloat   *photo,
          gint            x,
          gint            y,
          gint            width,
          gint            height)
{
  const gfloat *a = face->points[eye_points[which][0][0]];
  const gfloat *b = face->points[eye_points[which][0][EYE_N_LID - 1]];
  gdouble       dx = b[0] - a[0];
  gdouble       dy = b[1] - a[1];
  gdouble       side;
  gint          i, lower;

  eye->width = hypot (dx, dy);

  if (eye->width < 5.0)
    return FALSE;

  eye->x        = (a[0] + b[0]) / 2.0 - x;
  eye->y        = (a[1] + b[1]) / 2.0 - y;
  eye->right[0] =   dx / eye->width;
  eye->right[1] =   dy / eye->width;
  eye->down[0]  = - eye->right[1];
  eye->down[1]  =   eye->right[0];
  eye->open     = 0.0;

  for (lower = 0; lower < 2; lower++)
    for (i = 0; i < EYE_N_LID; i++)
      {
        const gfloat *p = face->points[eye_points[which][lower][i]];

        eye_to_local (eye, p[0] - x, p[1] - y, &eye->at[i][lower],
                      lower ? &eye->lower[i] : &eye->upper[i]);
      }

  for (i = 0; i < EYE_N_LID; i++)
    eye->open = MAX (eye->open, (eye->lower[i] - eye->upper[i]) / eye->width);

  if (eye->open < 0.13)
    return FALSE;

  eye_to_local (eye, face->iris[which][0] - x, face->iris[which][1] - y,
                &eye->iris[0], &eye->iris[1]);
  eye_find_iris (eye, photo, width, height);
  eye_find_lids (eye, photo, width, height);
  eye_find_iris (eye, photo, width, height);

  /*  an iris that is not hidden below ends above the lid, with all of its rim  */
  {
    gdouble end  = eye->iris[1] + 1.20 * eye->radius;
    gdouble lid  = eye_lid (eye, 1, eye->iris[0]);
    gdouble more = end - lid;

    if (more > 0.0 && more < 0.20 * eye->radius + 0.05 * eye->width)
      for (i = 1; i < EYE_N_LID - 1; i++)
        {
          gdouble t = (eye->at[i][1] - eye->iris[0]) / (1.6 * eye->radius);

          eye->lower[i] += 0.8 * more * exp (- t * t);
        }
  }

  /*  A head that is turned shows its eyeballs beside the middle of the lids:
   *  they are deeper in the head than the corners.
   */
  {
    const gfloat *nose  = face->points[1];
    const gfloat *left  = face->points[234];
    const gfloat *right = face->points[454];
    gdouble       l     = hypot (nose[0] - left[0],  nose[1] - left[1]);
    gdouble       r     = hypot (nose[0] - right[0], nose[1] - right[1]);

    side = CLAMP ((l - r) / MAX (l + r, 1.0), -0.6, 0.6);
  }

  /*  the inner corner is farther from it, because of the tear duct  */
  eye->ahead[0] = (- 0.18 * side + (which ? 0.045 : -0.045)) * eye->width;
  eye->ahead[1] = mix (eye_lid (eye, 0, eye->ahead[0]),
                       eye_lid (eye, 1, eye->ahead[0]), 0.24);

  return TRUE;
}

/*  Where it looks now  */
static void
eye_get_gaze (const Eye *eye,
              gdouble   *side,
              gdouble   *up_down)
{
  *side    = (eye->iris[0] - eye->ahead[0]) / (EYE_BALL * eye->radius);
  *up_down = (eye->iris[1] - eye->ahead[1]) / (EYE_BALL * eye->radius);
}

/*  Farther and only the white would be left  */
static inline void
eye_clamp_gaze (gdouble *side,
                gdouble *up_down)
{
  gdouble far = hypot (*side    / GIMP_FACE_GAZE_MAX_SIDE,
                       *up_down / GIMP_FACE_GAZE_MAX_UP);

  if (far > 1.0)
    {
      *side    /= far;
      *up_down /= far;
    }
}

static void
eye_terms (gdouble  u,
           gdouble  v,
           gdouble *terms)
{
  terms[0] = 1.0;
  terms[1] = u;
  terms[2] = v;
  terms[3] = u * u;
  terms[4] = v * v;
  terms[5] = u * v;
}

/*  The white of the eye as a smooth surface, from what can be seen of it. It is
 *  never plain: the lids throw a shadow and the ball is round.
 */
static gboolean
eye_fit_white (const Eye    *eye,
               const gfloat *photo,
               gint          width,
               gint          height,
               gdouble       white[3][EYE_N_TERMS])
{
  gdouble m[EYE_N_TERMS][EYE_N_TERMS + 3];
  gdouble half = eye->width / 2.0;
  gdouble step = eye->width / 50.0;
  gdouble all  = 0.0;
  gdouble u, v, terms[EYE_N_TERMS];
  gdouble limit = 0.0;
  gint    bins[200];
  gint    n = 0;
  gint    pass, i, j, k;

  memset (bins, 0, sizeof (bins));
  memset (m, 0, sizeof (m));

  /*  lashes are darker, the lids and the corner with the tear are redder. Only
   *  the whiter half of all that is not iris can be the white
   */
  for (pass = 0; pass < 2; pass++)
    {
      for (u = - half; u <= half; u += step)
        {
          gdouble upper = eye_lid (eye, 0, u);
          gdouble lower = eye_lid (eye, 1, u);

          for (v = upper; v <= lower; v += step)
            {
              gdouble depth = eye_depth (eye, u, v, upper, lower);
              gdouble away  = hypot (u - eye->iris[0], v - eye->iris[1]) / eye->radius;
              gdouble x, y, weight, clean;
              gfloat  c[4];

              if (depth < 0.02 * eye->width || away < 1.2)
                continue;

              eye_to_photo (eye, u, v, &x, &y);
              sample (photo, width, height, x - 0.5, y - 0.5, c);
              clean = (0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2] -
                       2.0 * (c[0] - c[1]));

              if (pass == 0)
                {
                  bins[(gint) CLAMP ((clean + 1.0) * 100.0, 0.0, 199.0)]++;
                  n++;
                  continue;
                }

              weight = (fade (0.02, 0.05, depth / eye->width) *
                        fade (1.15, 1.4, away) *
                        fade (limit - 0.05, limit + 0.05, clean));
              all   += weight;

              eye_terms (u / half, v / half, terms);
              for (i = 0; i < EYE_N_TERMS; i++)
                {
                  for (j = 0; j < EYE_N_TERMS; j++)
                    m[i][j] += weight * terms[i] * terms[j];
                  for (k = 0; k < 3; k++)
                    m[i][EYE_N_TERMS + k] += weight * terms[i] * c[k];
                }
            }
        }

      if (pass == 0)
        {
          for (i = 199, k = 0; i > 0 && k < n * 45 / 100; i--)
            k += bins[i];
          limit = i / 100.0 - 1.0;
        }
    }

  if (all < 3.0)
    return FALSE;

  /*  few places, or only one side: then it is rather plain  */
  for (i = 1; i < EYE_N_TERMS; i++)
    m[i][i] += all * (i < 3 ? 0.03 : 0.10);

  for (i = 0; i < EYE_N_TERMS; i++)
    {
      gdouble p = m[i][i];

      for (j = 0; j < EYE_N_TERMS + 3; j++)
        m[i][j] /= p;

      for (k = 0; k < EYE_N_TERMS; k++)
        if (k != i)
          {
            gdouble f = m[k][i];

            for (j = 0; j < EYE_N_TERMS + 3; j++)
              m[k][j] -= f * m[i][j];
          }
    }

  for (k = 0; k < 3; k++)
    for (i = 0; i < EYE_N_TERMS; i++)
      white[k][i] = m[i][EYE_N_TERMS + k];

  return TRUE;
}

/*  How the iris looks from its middle to its edge, for what the lids hide  */
static void
eye_fit_rings (const Eye    *eye,
               const gfloat *photo,
               gint          width,
               gint          height,
               gdouble       rings[EYE_N_RINGS][3])
{
  gint  i, k, c;
  gint  last = -1;

  for (i = 0; i < EYE_N_RINGS; i++)
    {
      gdouble r      = (i + 0.5) / EYE_N_RINGS * 1.3 * eye->radius;
      gdouble sum[3] = { 0.0, 0.0, 0.0 };
      gdouble all    = 0.0;
      gdouble luma   = 0.0;
      gint    pass;

      /*  the light that is reflected in it is only at one place  */
      for (pass = 0; pass < 2; pass++)
        {
          gdouble mean = luma;

          sum[0] = sum[1] = sum[2] = all = luma = 0.0;

          for (k = 0; k < 48; k++)
            {
              gdouble a = k * G_PI / 24.0;
              gdouble u = eye->iris[0] + r * cos (a);
              gdouble v = eye->iris[1] + r * sin (a);
              gdouble depth = eye_depth (eye, u, v, eye_lid (eye, 0, u),
                                         eye_lid (eye, 1, u));
              gdouble x, y, l, weight = fade (0.02, 0.07, depth / eye->width);
              gfloat  p[4];

              if (weight <= 0.0)
                continue;

              eye_to_photo (eye, u, v, &x, &y);
              sample (photo, width, height, x - 0.5, y - 0.5, p);
              l = 0.30 * p[0] + 0.59 * p[1] + 0.11 * p[2];

              if (pass > 0)
                weight *= 1.0 - 0.97 * fade (0.02, 0.12, l - mean);

              for (c = 0; c < 3; c++)
                sum[c] += weight * p[c];
              luma += weight * l;
              all  += weight;
            }

          if (all > 0.0)
            luma /= all;
        }

      if (all > 0.05)
        {
          for (c = 0; c < 3; c++)
            rings[i][c] = sum[c] / all;
          if (last < 0)
            for (k = 0; k < i; k++)
              memcpy (rings[k], rings[i], sizeof (rings[i]));
          last = i;
        }
      else if (last >= 0)
        {
          memcpy (rings[i], rings[last], sizeof (rings[i]));
        }
    }

  if (last < 0)
    memset (rings, 0, sizeof (gdouble) * EYE_N_RINGS * 3);
}

/**
 * eye_turn:
 * @eye:     the eye
 * @side:    where it should look, the sine of the angle to the right
 * @up_down: and downward
 * @amount:  how far it goes there from where it looks now, from 0 to 1
 * @photo:   the pixels, changed in place
 * @touched: becomes TRUE for the pixels that were changed
 **/
static void
eye_turn (const Eye *eye,
          gdouble    side,
          gdouble    up_down,
          gdouble    amount,
          gfloat    *photo,
          guchar    *touched,
          gint       width,
          gint       height)
{
  gdouble  white[3][EYE_N_TERMS];
  gdouble  rings[EYE_N_RINGS][3];
  gdouble  half   = eye->width / 2.0;
  gdouble  r      = eye->radius;
  gdouble  reach  = 0.42 * eye->width;    /*  of the skin that follows  */
  gdouble  now[2], to[2], next[2];
  gdouble  squeeze[2];
  gdouble  lift, sink;
  gfloat  *before;
  gint     x0, y0, x1, y1, w, h, x, y, c;
  gdouble  bound = half + reach + 2.0;

  eye_clamp_gaze (&side, &up_down);

  eye_get_gaze (eye, &now[0], &now[1]);
  to[0] = now[0] + (side    - now[0]) * amount;
  to[1] = now[1] + (up_down - now[1]) * amount;

  next[0] = eye->ahead[0] + to[0] * EYE_BALL * r;
  next[1] = eye->ahead[1] + to[1] * EYE_BALL * r;

  if (hypot (next[0] - eye->iris[0], next[1] - eye->iris[1]) < 0.05 ||
      ! eye_fit_white (eye, photo, width, height, white))
    return;

  eye_fit_rings (eye, photo, width, height, rings);

  /*  a disk that is seen from the side  */
  for (c = 0; c < 2; c++)
    squeeze[c] = (sqrt (1.0 - MIN (now[c] * now[c], 0.75)) /
                  sqrt (1.0 - MIN (to[c]  * to[c],  0.75)));

  /*  the lids go up and down with the eye, the lower one only a little  */
  lift = 0.62 * (next[1] - eye->iris[1]);
  sink = 0.22 * (next[1] - eye->iris[1]);
  lift = CLAMP (lift, - 0.14 * eye->width, 0.62 * eye->open * eye->width);

  x0 = MAX (0,      (gint) floor (eye->x - bound));
  y0 = MAX (0,      (gint) floor (eye->y - bound));
  x1 = MIN (width,  (gint) ceil  (eye->x + bound));
  y1 = MIN (height, (gint) ceil  (eye->y + bound));
  w  = x1 - x0;
  h  = y1 - y0;

  if (w < 1 || h < 1)
    return;

  before = g_new (gfloat, (gsize) w * h * 4);
  for (y = 0; y < h; y++)
    memcpy (before + (gsize) y * w * 4,
            photo + 4 * ((gsize) (y + y0) * width + x0),
            sizeof (gfloat) * 4 * w);

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++)
      {
        gfloat  *out = photo + 4 * ((gsize) (y + y0) * width + x + x0);
        gdouble  u, v, upper, lower, new_upper, new_lower;
        gdouble  bow, inside, source, m;
        gfloat   skin[4];
        gdouble  result[3];
        gdouble  sx, sy;

        eye_to_local (eye, x + x0 + 0.5, y + y0 + 0.5, &u, &v);

        bow = u / (half * 1.05);
        bow = MAX (0.0, 1.0 - bow * bow);
        if (bow <= 0.0)
          continue;

        upper     = eye_lid (eye, 0, u);
        lower     = eye_lid (eye, 1, u);
        new_upper = upper + lift * bow;
        new_lower = lower + sink * bow;

        /*  the skin beside the opening goes with its lid  */
        source = v;
        if (v < new_upper)
          source = v - lift * bow * (1.0 - fade (0.0, 1.0, (new_upper - v) / reach));
        else if (v > new_lower)
          source = v - sink * bow * (1.0 - fade (0.0, 1.0, (v - new_lower) / reach));
        else if (v < new_upper + 0.03 * eye->width)
          source = v - lift * bow;      /*  the rim and the lashes  */
        else if (v > new_lower - 0.03 * eye->width)
          source = v - sink * bow;

        eye_to_photo (eye, u, source, &sx, &sy);
        if (fabs (source - v) < 0.004)
          memcpy (skin, before + 4 * ((gsize) y * w + x), sizeof (skin));
        else
          sample (before, w, h, sx - x0 - 0.5, sy - y0 - 0.5, skin);

        inside = fade (0.004, 0.045,
                       eye_depth (eye, u, v, new_upper, new_lower) / eye->width);

        if (inside > 0.0)
          {
            gdouble terms[EYE_N_TERMS];
            gdouble qu   = (u - next[0]);
            gdouble qv   = (v - next[1]);
            gdouble away, own, seen, there;
            gfloat  p[4];

            /*  the white, with its veins where the iris was not  */
            eye_terms (u / half, v / half, terms);
            own  = hypot (u - eye->iris[0], v - eye->iris[1]) / r;
            seen = (fade (1.14, 1.42, own) *
                    fade (0.01, 0.05, eye_depth (eye, u, v, upper, lower) / eye->width));

            for (c = 0; c < 3; c++)
              {
                gdouble smooth = 0.0;
                gint    k;

                for (k = 0; k < EYE_N_TERMS; k++)
                  smooth += white[c][k] * terms[k];

                smooth    = CLAMP (smooth * 0.95, 0.0, 1.0);
                result[c] = mix (smooth, before[4 * ((gsize) y * w + x) + c], seen);
              }

            /*  the iris at its new place  */
            qu  *= squeeze[0];
            qv  *= squeeze[1];
            away = hypot (qu, qv) / r;
            m    = 1.0 - fade (0.98, 1.20, away);

            if (m > 0.0)
              {
                gdouble fu = eye->iris[0] + qu;
                gdouble fv = eye->iris[1] + qv;
                gdouble at = CLAMP (away / 1.3 * EYE_N_RINGS - 0.5, 0.0,
                                    EYE_N_RINGS - 1.001);
                gint    i  = (gint) at;

                eye_to_photo (eye, fu, fv, &sx, &sy);
                sample (before, w, h, sx - x0 - 0.5, sy - y0 - 0.5, p);
                there = fade (0.015, 0.060,
                              eye_depth (eye, fu, fv, eye_lid (eye, 0, fu),
                                         eye_lid (eye, 1, fu)) / eye->width);

                for (c = 0; c < 3; c++)
                  {
                    gdouble ring = mix (rings[i][c], rings[i + 1][c], at - i);

                    result[c] = mix (result[c], mix (ring, p[c], there), m);
                  }
              }

            /*  the shadow of the upper lid  */
            m = 1.0 - 0.22 * (1.0 - fade (0.0, 0.10, (v - new_upper) / eye->width)) *
                      (1.0 - seen);

            for (c = 0; c < 3; c++)
              skin[c] = mix (skin[c], result[c] * m, inside);
          }

        for (c = 0; c < 3; c++)
          if (fabsf (out[c] - skin[c]) > 0.0005f)
            {
              out[c] = skin[c];
              touched[(gsize) (y + y0) * width + x + x0] = TRUE;
            }
      }

  g_free (before);
}
