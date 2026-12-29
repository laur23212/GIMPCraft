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

/* gimpfaceeffects.c — Reshapes faces, changes their expression, dresses them up.
 *
 * exports: see gimpfaceeffects.h
 * used_by: app/core/gimpimage-faces.c, app/display/gimpeasyfaces.c
 * rules:   everything is measured in the frame of the face: 0, 0 is the middle
 *          between the eyes, 1 is their distance, x goes right and y down along
 *          the face. So it fits faces of any size which are tilted in any way
 *          the shapes work backwards: they tell for a pixel of the result where
 *          in the photo it comes from. They must fade out to "from the same
 *          place", or there is a seam
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | face effects | created
 */

/* Many of the shapes come from the face effects of Dafin (GPL 3 or later), the
 * video editor of the author of GIMPCraft.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <cairo.h>
#include <glib.h>

#include "gimpfaceeffects.h"


/*  points of the mesh, left and right are those of the picture  */
#define NOSE_TIP      1
#define FOREHEAD      10
#define CHIN          152
#define UPPER_LIP     13
#define LOWER_LIP     14
#define MOUTH_LEFT    61
#define MOUTH_RIGHT   291
#define SIDE_LEFT     234
#define SIDE_RIGHT    454
#define BROW_LEFT_IN    55
#define BROW_LEFT_MID   105
#define BROW_LEFT_OUT   46
#define BROW_RIGHT_IN   285
#define BROW_RIGHT_MID  334
#define BROW_RIGHT_OUT  276


typedef struct
{
  gdouble x, y;
} Point;

typedef struct
{
  GimpFaceFrame  frame;
  const gfloat  *amounts;
  const GimpFacePlace *places;       /*  can be NULL                       */
  gboolean       only_placed;        /*  leave out what can't be moved     */

  Point          eye[2];
  Point          nose;
  Point          mouth;
  Point          corner[2];
  Point          upper;       /*  the edges of the mouth, up and down  */
  Point          lower;
  Point          chin;
  Point          forehead;
  Point          brow_in[2];
  Point          brow_mid[2];
  Point          brow_out[2];
  Point          middle;      /*  of the face                          */
  gdouble        half_width;
  gdouble        mouth_width;
} Head;


/*  helpers  */

static inline gdouble
fade (gdouble from,
      gdouble to,
      gdouble value)
{
  gdouble t = CLAMP ((value - from) / (to - from), 0.0, 1.0);

  return t * t * (3.0 - 2.0 * t);
}

static inline gdouble
mix (gdouble a,
     gdouble b,
     gdouble t)
{
  return a + (b - a) * t;
}

static inline Point
to_face (const Head *head,
         gdouble     x,
         gdouble     y)
{
  const GimpFaceFrame *frame = &head->frame;
  gdouble              dx    = x - frame->x;
  gdouble              dy    = y - frame->y;
  gdouble              scale = 1.0 / (frame->size * frame->size);
  Point                p;

  p.x = (dx * frame->right[0] + dy * frame->right[1]) * scale;
  p.y = (dx * frame->down[0]  + dy * frame->down[1])  * scale;

  return p;
}

static Point
get_point (const Head     *head,
           const GimpFace *face,
           gint            index)
{
  return to_face (head, face->points[index][0], face->points[index][1]);
}

static inline gdouble
bump (Point   p,
      gdouble x,
      gdouble y,
      gdouble width,
      gdouble height)
{
  gdouble dx = (p.x - x) / width;
  gdouble dy = (p.y - y) / height;

  return exp (-0.5 * (dx * dx + dy * dy));
}

/*  Makes what is around a point larger, or smaller. Even inside of @core, and
 *  the same as before at the rim. Never folds over itself.
 */
static inline Point
magnify (Point   p,
         Point   c,
         gdouble rx,
         gdouble ry,
         gdouble amount,
         gdouble core)
{
  gdouble fx = (p.x - c.x) / rx;
  gdouble fy = (p.y - c.y) / ry;
  gdouble t  = sqrt (fx * fx + fy * fy);
  gdouble k, h, g;

  if (t >= 1.0 || t < 1e-6 || amount == 0.0)
    return p;

  k = 1.0 / (1.0 + MAX (amount, -0.5));
  h = amount >= 0.0 ? fade (core, 1.0, t) : t * t * (3.0 - 2.0 * t);
  g = k + (1.0 - k) * h;

  p.x = c.x + fx * g * rx;
  p.y = c.y + fy * g * ry;

  return p;
}

static void
head_init (Head                *head,
           const GimpFace      *face,
           const gfloat        *amounts,
           const GimpFacePlace *places)
{
  Point left, right;

  gimp_face_get_frame (face, &head->frame);

  head->amounts     = amounts;
  head->places      = places;
  head->only_placed = FALSE;
  head->eye[0]      = to_face (head, face->iris[0][0], face->iris[0][1]);
  head->eye[1]      = to_face (head, face->iris[1][0], face->iris[1][1]);
  head->nose        = get_point (head, face, NOSE_TIP);
  head->corner[0]   = get_point (head, face, MOUTH_LEFT);
  head->corner[1]   = get_point (head, face, MOUTH_RIGHT);
  head->upper       = get_point (head, face, UPPER_LIP);
  head->lower       = get_point (head, face, LOWER_LIP);
  head->chin        = get_point (head, face, CHIN);
  head->forehead    = get_point (head, face, FOREHEAD);
  head->brow_in[0]  = get_point (head, face, BROW_LEFT_IN);
  head->brow_in[1]  = get_point (head, face, BROW_RIGHT_IN);
  head->brow_mid[0] = get_point (head, face, BROW_LEFT_MID);
  head->brow_mid[1] = get_point (head, face, BROW_RIGHT_MID);
  head->brow_out[0] = get_point (head, face, BROW_LEFT_OUT);
  head->brow_out[1] = get_point (head, face, BROW_RIGHT_OUT);

  left  = get_point (head, face, SIDE_LEFT);
  right = get_point (head, face, SIDE_RIGHT);

  head->mouth.x     = (head->corner[0].x + head->corner[1].x) / 2.0;
  head->mouth.y     = (head->upper.y + head->lower.y) / 2.0;
  head->mouth_width = MAX (head->corner[1].x - head->corner[0].x, 0.3);
  head->middle.x    = (left.x + right.x) / 2.0;
  head->middle.y    = (head->forehead.y + head->chin.y) / 2.0;
  head->half_width  = MAX ((right.x - left.x) / 2.0, 0.6);
}


/*  Around which point something is turned and resized  */
static Point
get_anchor (const Head     *head,
            GimpFaceEffect  effect)
{
  Point p = { 0.0, 0.0 };

  switch (effect)
    {
    case GIMP_FACE_CAT:
    case GIMP_FACE_DOG:
    case GIMP_FACE_BUNNY:
    case GIMP_FACE_FLOWERS:
    case GIMP_FACE_CROWN:
    case GIMP_FACE_ANGEL:
    case GIMP_FACE_DEVIL:
    case GIMP_FACE_SANTA:
    case GIMP_FACE_PARTY:
    case GIMP_FACE_WIZARD:
    case GIMP_FACE_TOP_HAT:
    case GIMP_FACE_COWBOY:
    case GIMP_FACE_PIRATE:
    case GIMP_FACE_GRADUATE:
    case GIMP_FACE_CHEF:
    case GIMP_FACE_VIKING:
    case GIMP_FACE_UNICORN:
    case GIMP_FACE_REINDEER:
      p.x = head->middle.x;
      p.y = head->forehead.y;
      break;

    case GIMP_FACE_CLOWN:
      p = head->nose;
      break;

    case GIMP_FACE_MUSTACHE:
      p.x = head->mouth.x;
      p.y = (head->nose.y + head->upper.y) / 2.0;
      break;

    case GIMP_FACE_BOW_TIE:
      p.x = head->chin.x;
      p.y = head->chin.y + 0.42;
      break;

    default:
      break;
    }

  return p;
}

static void
apply_place (cairo_matrix_t      *matrix,
             Point                anchor,
             const GimpFacePlace *place)
{
  gdouble scale = pow (2.0, place->size);

  cairo_matrix_translate (matrix, anchor.x + place->x, anchor.y + place->y);
  cairo_matrix_rotate    (matrix, place->turn);
  cairo_matrix_scale     (matrix, scale, scale);
  cairo_matrix_translate (matrix, - anchor.x, - anchor.y);
}

/*  What is drawn until cairo_restore() is where the user has put it  */
static void
begin_place (cairo_t        *cr,
             const Head     *head,
             GimpFaceEffect  effect)
{
  cairo_save (cr);

  if (head->places)
    {
      cairo_matrix_t matrix;

      cairo_matrix_init_identity (&matrix);
      apply_place (&matrix, get_anchor (head, effect), &head->places[effect]);
      cairo_transform (cr, &matrix);
    }
}


/*  shapes  */

/*  Pushes what is at x, y by dx, dy  */
static inline void
push (Point   *p,
      Point    from,
      gdouble  x,
      gdouble  y,
      gdouble  dx,
      gdouble  dy,
      gdouble  width,
      gdouble  height)
{
  gdouble w = bump (from, x, y, width, height);

  p->x -= dx * w;
  p->y -= dy * w;
}

#include "gimpfaceemotion.h"
#include "gimpfacefunny.h"

static Point
reshape (const Head *head,
         Point       p)
{
  const gfloat *a    = head->amounts;
  gdouble       chin = MAX (head->chin.y, 1.0);
  gdouble       t;
  gint          i;

  /*  the whole head first, then smaller and smaller parts  */

  p = funny_reshape (head, p);

  if (a[GIMP_FACE_SWIRL] > 0.0f)
    {
      gdouble dx = p.x - head->nose.x;
      gdouble dy = p.y - head->nose.y;

      t = sqrt (dx * dx + dy * dy) / (chin * 0.95);

      if (t < 1.0)
        {
          gdouble angle = 2.4 * a[GIMP_FACE_SWIRL] * (1.0 - fade (0.0, 1.0, t));

          p.x = head->nose.x + dx * cos (angle) - dy * sin (angle);
          p.y = head->nose.y + dx * sin (angle) + dy * cos (angle);
        }
    }

  if (a[GIMP_FACE_BALLOON] > 0.0f)
    p = magnify (p, head->middle, head->half_width * 1.7,
                 (chin - head->forehead.y) * 0.95,
                 1.1 * a[GIMP_FACE_BALLOON], 0.0);

  if (a[GIMP_FACE_TINY] > 0.0f)
    {
      Point   c  = { head->middle.x, chin * 0.24 };
      gdouble rx = 0.92;
      gdouble ry = chin * 0.7;
      gdouble fx = (p.x - c.x) / rx;
      gdouble fy = (p.y - c.y) / ry;
      gdouble s  = 1.0 - 0.6 * a[GIMP_FACE_TINY];

      t = sqrt (fx * fx + fy * fy);

      if (t < 1.3 && t > 1e-6)
        {
          gdouble g = t / s;

          if (t >= s)
            {
              gdouble u = (t - s) / (1.3 - s);

              g = mix (1.0, 1.3, u * u * (3.0 - 2.0 * u) * 0.35 + u * 0.65);
            }

          p.x = c.x + fx / t * g * rx;
          p.y = c.y + fy / t * g * ry;
        }
    }

  /*  the top of the head  */
  t = a[GIMP_FACE_FOREHEAD] * 0.35 + a[GIMP_FACE_ANIME] * 0.05;
  if (t != 0.0 || a[GIMP_FACE_ALIEN] > 0.0f)
    {
      gdouble top    = head->forehead.y;
      gdouble depth  = fade (-0.25, top, p.y);
      gdouble side   = 1.0 - fade (head->half_width * 1.2,
                                   head->half_width * 2.0,
                                   fabs (p.x - head->middle.x));
      gdouble ease   = fade (0.0, 1.0, depth) * side;
      gdouble longer = t + 0.9 * a[GIMP_FACE_ALIEN];
      gdouble wider  = 0.28 * a[GIMP_FACE_ALIEN];

      /*  everything above goes up by the same, so it does not fade out to the
       *  top of the photo, where only background is
       */
      if (p.y < -0.25)
        {
          gdouble grown = (-0.25 - top) * longer * side;
          gdouble span  = (-0.25 - top) + grown;
          gdouble at    = -0.25 - p.y;

          if (at < span)
            p.y = -0.25 - at * (-0.25 - top) / MAX (span, 1e-3);
          else
            p.y += grown * (1.0 - fade (span, span + 2.5, at));
        }

      p.x = head->middle.x + (p.x - head->middle.x) / (1.0 + wider * ease);
    }

  t = a[GIMP_FACE_WIDTH];
  if (t != 0.0)
    {
      gdouble y = 1.0 - fade (0.55, 1.15,
                              fabs (p.y - chin * 0.35) /
                              ((chin - head->forehead.y) * 0.72));
      gdouble d = p.x - head->middle.x;
      gdouble x = 1.0 - fade (head->half_width * 0.95,
                              head->half_width * 2.1, fabs (d));

      p.x = head->middle.x + d / (1.0 + (t > 0.0 ? 0.42 : 0.24) * t * x * y);
    }

  /*  The chin gets longer and pointed, or shorter  */
  t = a[GIMP_FACE_CHIN] + 0.7 * a[GIMP_FACE_CHISELED] - 0.6 * a[GIMP_FACE_ANIME];
  if (t != 0.0)
    {
      gdouble low    = fade (head->lower.y + 0.05, chin, p.y) *
                       (1.0 - fade (chin + 0.2, chin + 1.5, p.y));
      gdouble centre = 1.0 - fade (0.2, head->half_width * 1.25,
                                   fabs (p.x - head->chin.x));

      p.y -= 0.34 * t * low * centre;
    }

  t = a[GIMP_FACE_CHISELED] + 0.7 * a[GIMP_FACE_ANIME];
  if (t > 0.0)
    {
      gdouble d   = p.x - head->middle.x;
      gdouble vee = (0.05 * fade (-0.9, 0.2, p.y) +
                     0.24 * fade (0.25, chin * 0.92, p.y)) *
                    (1.0 - fade (chin + 0.25, chin + 1.1, p.y));

      p.x = head->middle.x +
            d * (1.0 + t * vee * (1.0 - fade (head->half_width * 1.05,
                                              head->half_width * 2.4, fabs (d))));
    }

  /*  expressions  */

  if (a[GIMP_FACE_SMILE] > 0.0f || a[GIMP_FACE_SAD]   > 0.0f ||
      a[GIMP_FACE_ANGRY] > 0.0f || a[GIMP_FACE_SMUG]  > 0.0f ||
      a[GIMP_FACE_SURPRISED] > 0.0f)
    {
      gdouble smile = a[GIMP_FACE_SMILE];
      gdouble sad   = a[GIMP_FACE_SAD];
      gdouble angry = a[GIMP_FACE_ANGRY];
      gdouble smug  = a[GIMP_FACE_SMUG];
      gdouble wow   = a[GIMP_FACE_SURPRISED];
      Point   from  = p;

      for (i = 0; i < 2; i++)
        {
          gdouble out    = i ? 1.0 : -1.0;
          Point   corner = head->corner[i];
          Point   in     = head->brow_in[i];
          Point   mid    = head->brow_mid[i];
          Point   end    = head->brow_out[i];
          Point   eye    = head->eye[i];
          gdouble one    = i ? smug : 0.0;

          /*  corners of the mouth, and the cheeks above them  */
          push (&p, from, corner.x, corner.y,
                out * (0.13 * smile - 0.03 * sad - 0.05 * angry - 0.06 * wow + 0.07 * one),
                -0.13 * smile + 0.17 * sad + 0.11 * angry - 0.16 * one,
                0.17, 0.17);
          push (&p, from, corner.x + out * 0.18, corner.y - 0.38,
                out * 0.02 * smile, -0.07 * smile - 0.05 * one, 0.22, 0.18);

          /*  eyebrows  */
          push (&p, from, in.x, in.y,
                out * (-0.07 * angry + 0.03 * sad),
                0.17 * angry - 0.15 * sad - 0.15 * wow, 0.17, 0.12);
          push (&p, from, mid.x, mid.y, 0.0,
                0.04 * angry - 0.02 * sad - 0.19 * wow - 0.17 * one,
                0.17, 0.11);
          push (&p, from, end.x, end.y, 0.0,
                -0.08 * angry + 0.09 * sad - 0.13 * wow - 0.08 * one,
                0.15, 0.12);

          /*  eyelids  */
          push (&p, from, eye.x - out * 0.05, eye.y - 0.12, 0.0,
                0.06 * angry + 0.05 * sad + 0.05 * smug, 0.2, 0.07);
          push (&p, from, eye.x, eye.y + 0.12, 0.0,
                -0.05 * smile - 0.045 * angry - 0.03 * smug, 0.2, 0.07);

          if (wow > 0.0)
            p = magnify (p, eye, 0.42, 0.42, 0.45 * wow, 0.3);
        }

      /*  the middle of the mouth goes against its corners  */
      push (&p, from, head->mouth.x, head->lower.y + 0.06, 0.0,
            0.03 * smile - 0.06 * sad - 0.05 * angry, 0.2, 0.12);
      push (&p, from, head->mouth.x, head->upper.y - 0.06, 0.0,
            0.01 * smile - 0.05 * sad, 0.17, 0.09);

      if (wow > 0.0)
        {
          /*  round, and the jaw drops  */
          p = magnify (p, head->mouth, head->mouth_width * 0.75, 0.62,
                       0.35 * wow, 0.3);
          push (&p, p, head->mouth.x, head->chin.y - 0.1, 0.0,
                0.16 * wow, 0.5, 0.35);
        }
    }

  /*  parts  */

  t = 0.9 * a[GIMP_FACE_MOUTH_SIZE] - 0.45 * a[GIMP_FACE_ANIME] -
      0.12 * a[GIMP_FACE_CHISELED];
  t = t < 0.0 ? MAX (t * 0.55, -0.5) : t;
  if (t != 0.0)
    p = magnify (p, head->mouth, head->mouth_width * 0.62 + 0.3,
                 0.34 + 0.35 * (head->lower.y - head->upper.y) + 0.12 * MAX (t, 0.0),
                 t, 0.35);

  if (a[GIMP_FACE_BIG_MOUTH] > 0.0f)
    p = magnify (p, head->mouth, head->mouth_width * 1.15,
                 head->mouth_width * 0.9, 1.9 * a[GIMP_FACE_BIG_MOUTH], 0.6);

  /*  only the lips get thicker: away from the line between them  */
  t = a[GIMP_FACE_LIPS];
  if (t != 0.0)
    {
      gdouble across = (p.x - head->mouth.x) / (head->mouth_width * 0.6);
      gdouble w      = 1.0 - fade (0.3, 1.0, fabs (across));
      gdouble half   = MAX ((head->lower.y - head->upper.y) / 2.0, 0.0);
      gdouble reach  = 0.42 + half;
      gdouble d      = (p.y - head->mouth.y) / reach;
      Point   line   = { p.x, head->mouth.y };

      if (fabs (d) < 1.0)
        p = magnify (p, line, 1.0, reach, (t > 0.0 ? 0.75 : 0.45) * t * w, 0.35);
    }

  t = 0.75 * a[GIMP_FACE_NOSE_SIZE];
  if (t != 0.0)
    {
      Point c = { head->nose.x * 0.9, head->nose.y - 0.04 };

      p = magnify (p, c, 0.52, 0.42, t < 0.0 ? t * 0.65 : t, 0.3);
    }

  /*  The tip goes down and the skin between it and the mouth gets out of its
   *  way
   */
  t = a[GIMP_FACE_NOSE_LENGTH];
  if (t != 0.0)
    {
      gdouble room  = MAX (head->upper.y - 0.12 - head->nose.y, 0.12);
      gdouble top   = 0.05;
      gdouble tip   = head->nose.y + 0.06;
      gdouble moved = t > 0.0 ? 0.62 * room * t : 0.5 * (tip - top) * t * 0.55;
      gdouble w     = 1.0 - fade (0.16, 0.5, fabs (p.x - head->nose.x));
      gdouble end   = tip + room + 0.02;

      if (p.y > top && p.y < end && w > 0.0)
        {
          gdouble new_tip = tip + moved;
          gdouble from    = p.y < new_tip ?
                            top + (p.y - top) * (tip - top) / (new_tip - top) :
                            tip + (p.y - new_tip) * (end - tip) / (end - new_tip);

          p.y = mix (p.y, from, w);
        }
    }

  t = 0.75 * a[GIMP_FACE_EYES_SIZE] + 0.7 * a[GIMP_FACE_ANIME] +
      1.6 * a[GIMP_FACE_BUG_EYES] + 0.2 * a[GIMP_FACE_TEARS];
  if (t != 0.0)
    {
      gdouble r = 0.45 + 0.08 * a[GIMP_FACE_BUG_EYES];

      for (i = 0; i < 2; i++)
        p = magnify (p, head->eye[i], MIN (r, 0.49), r * 1.1,
                     t < 0.0 ? t * 0.6 : t, 0.28);
    }

  /*  heavy eyelids  */
  t = a[GIMP_FACE_CHISELED];
  if (t > 0.0)
    for (i = 0; i < 2; i++)
      {
        Point from = p;

        push (&p, from, head->eye[i].x, head->eye[i].y - 0.13, 0.0, 0.06 * t, 0.2, 0.07);
        push (&p, from, head->eye[i].x, head->eye[i].y + 0.12, 0.0, -0.05 * t, 0.2, 0.07);
      }

  return p;
}


/*  things to wear, drawn with Cairo in the frame of the face  */

static void
set_rgb (cairo_t *cr,
         guint32  color,
         gdouble  alpha)
{
  cairo_set_source_rgba (cr,
                         ((color >> 16) & 0xff) / 255.0,
                         ((color >>  8) & 0xff) / 255.0,
                         ( color        & 0xff) / 255.0,
                         alpha);
}

static void
add_stop (cairo_pattern_t *pattern,
          gdouble          offset,
          guint32          color,
          gdouble          alpha)
{
  cairo_pattern_add_color_stop_rgba (pattern, offset,
                                     ((color >> 16) & 0xff) / 255.0,
                                     ((color >>  8) & 0xff) / 255.0,
                                     ( color        & 0xff) / 255.0,
                                     alpha);
}

static void
ellipse (cairo_t *cr,
         gdouble  x,
         gdouble  y,
         gdouble  rx,
         gdouble  ry)
{
  cairo_save (cr);
  cairo_translate (cr, x, y);
  cairo_scale (cr, rx, ry);
  cairo_new_sub_path (cr);
  cairo_arc (cr, 0.0, 0.0, 1.0, 0.0, 2.0 * G_PI);
  cairo_restore (cr);
}

/*  Fades out to all sides  */
static void
glow (cairo_t *cr,
      gdouble  x,
      gdouble  y,
      gdouble  rx,
      gdouble  ry,
      guint32  color,
      gdouble  alpha)
{
  cairo_pattern_t *pattern = cairo_pattern_create_radial (0, 0, 0, 0, 0, 1);

  add_stop (pattern, 0.0, color, alpha);
  add_stop (pattern, 0.5, color, alpha * 0.55);
  add_stop (pattern, 1.0, color, 0.0);

  cairo_save (cr);
  cairo_translate (cr, x, y);
  cairo_scale (cr, rx, ry);
  cairo_set_source (cr, pattern);
  cairo_arc (cr, 0, 0, 1, 0, 2 * G_PI);
  cairo_fill (cr);
  cairo_restore (cr);

  cairo_pattern_destroy (pattern);
}

/*  Fills the path from light to dark, with a thin dark edge  */
static void
fill_shaded (cairo_t *cr,
             gdouble  x1,
             gdouble  y1,
             gdouble  x2,
             gdouble  y2,
             guint32  light,
             guint32  dark,
             guint32  edge)
{
  cairo_pattern_t *pattern = cairo_pattern_create_linear (x1, y1, x2, y2);

  add_stop (pattern, 0.0, light, 1.0);
  add_stop (pattern, 1.0, dark,  1.0);
  cairo_set_source (cr, pattern);
  cairo_fill_preserve (cr);
  cairo_pattern_destroy (pattern);

  set_rgb (cr, edge, 0.75);
  cairo_set_line_width (cr, 0.022);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
  cairo_stroke (cr);
}

static void
heart_path (cairo_t *cr,
            gdouble  x,
            gdouble  y,
            gdouble  size)
{
  cairo_save (cr);
  cairo_translate (cr, x, y);
  cairo_scale (cr, size, size);
  cairo_new_sub_path (cr);
  cairo_move_to  (cr,  0.0,  0.46);
  cairo_curve_to (cr, -0.18, 0.28, -0.52, 0.10, -0.52, -0.16);
  cairo_curve_to (cr, -0.52, -0.52, -0.10, -0.56, 0.0, -0.22);
  cairo_curve_to (cr,  0.10, -0.56, 0.52, -0.52, 0.52, -0.16);
  cairo_curve_to (cr,  0.52, 0.10, 0.18, 0.28, 0.0, 0.46);
  cairo_close_path (cr);
  cairo_restore (cr);
}

static void
draw_heart (cairo_t *cr,
            gdouble  x,
            gdouble  y,
            gdouble  size)
{
  heart_path (cr, x, y, size);
  fill_shaded (cr, x, y - size / 2, x, y + size / 2, 0xff5c8f, 0xd80f4a, 0x8c0a31);

  cairo_save (cr);
  cairo_translate (cr, x - size * 0.25, y - size * 0.22);
  cairo_rotate (cr, -0.6);
  ellipse (cr, 0, 0, size * 0.12, size * 0.065);
  cairo_restore (cr);
  set_rgb (cr, 0xffffff, 0.85);
  cairo_fill (cr);
}

static void
star_path (cairo_t *cr,
           gdouble  x,
           gdouble  y,
           gdouble  size,
           gdouble  inner,
           gint     n)
{
  gint i;

  cairo_new_sub_path (cr);
  for (i = 0; i < 2 * n; i++)
    {
      gdouble r = i & 1 ? size * inner : size;
      gdouble a = i * G_PI / n - G_PI / 2;

      cairo_line_to (cr, x + r * cos (a), y + r * sin (a));
    }
  cairo_close_path (cr);
}

static void
draw_flower (cairo_t *cr,
             gdouble  x,
             gdouble  y,
             gdouble  size,
             gdouble  turn,
             guint32  light,
             guint32  dark)
{
  gint i;

  for (i = 0; i < 6; i++)
    {
      cairo_pattern_t *pattern;

      cairo_save (cr);
      cairo_translate (cr, x, y);
      cairo_rotate (cr, turn + i * G_PI / 3);
      ellipse (cr, 0, -size * 0.6, size * 0.36, size * 0.5);

      pattern = cairo_pattern_create_linear (0, 0, 0, -size * 1.1);
      add_stop (pattern, 0.0, dark, 1.0);
      add_stop (pattern, 0.7, light, 1.0);
      cairo_set_source (cr, pattern);
      cairo_fill_preserve (cr);
      cairo_pattern_destroy (pattern);

      set_rgb (cr, dark, 0.6);
      cairo_set_line_width (cr, 0.012);
      cairo_stroke (cr);
      cairo_restore (cr);
    }

  ellipse (cr, x, y, size * 0.27, size * 0.27);
  fill_shaded (cr, x, y - size * 0.3, x, y + size * 0.3, 0xffe37a, 0xe59a1c, 0xb06c10);
}

/*  A pointed ear, its foot at 0, 0  */
static void
draw_cat_ear (cairo_t *cr)
{
  cairo_move_to  (cr, -0.36, 0.16);
  cairo_curve_to (cr, -0.36, -0.18, -0.16, -0.52, 0.02, -0.72);
  cairo_curve_to (cr,  0.20, -0.52, 0.38, -0.16, 0.36, 0.16);
  cairo_curve_to (cr,  0.16, 0.06, -0.16, 0.06, -0.36, 0.16);
  cairo_close_path (cr);
  fill_shaded (cr, 0, -0.7, 0, 0.15, 0x5a5560, 0x2c2930, 0x131116);

  cairo_move_to  (cr, -0.20, 0.03);
  cairo_curve_to (cr, -0.20, -0.18, -0.08, -0.40, 0.02, -0.52);
  cairo_curve_to (cr,  0.12, -0.40, 0.22, -0.18, 0.20, 0.03);
  cairo_curve_to (cr,  0.10, -0.01, -0.10, -0.01, -0.20, 0.03);
  cairo_close_path (cr);
  fill_shaded (cr, 0, -0.5, 0, 0.05, 0xffb9c8, 0xe0788f, 0xb75a70);
}

/*  A brim or a band around the head, seen from a little below  */
static void
brim_path (cairo_t *cr,
           gdouble  x,
           gdouble  y,
           gdouble  width,
           gdouble  up,
           gdouble  down)
{
  cairo_move_to  (cr, x - width, y);
  cairo_curve_to (cr, x - width * 0.5, y - up, x + width * 0.5, y - up, x + width, y);
  cairo_curve_to (cr, x + width * 0.5, y + down, x - width * 0.5, y + down, x - width, y);
  cairo_close_path (cr);
}

static void
draw_butterfly (cairo_t *cr,
                guint32  light,
                guint32  dark)
{
  gint i;

  for (i = 0; i < 2; i++)
    {
      cairo_save (cr);
      cairo_scale (cr, i ? 1.0 : -1.0, 1.0);

      cairo_move_to  (cr, 0.03, 0.02);
      cairo_curve_to (cr, 0.15, 0.02, 0.62, 0.12, 0.50, 0.38);
      cairo_curve_to (cr, 0.42, 0.62, 0.12, 0.45, 0.03, 0.08);
      cairo_close_path (cr);
      fill_shaded (cr, 0, 0, 0.5, 0.5, light, dark, 0x2a1c30);

      cairo_move_to  (cr, 0.03, 0.04);
      cairo_curve_to (cr, 0.10, -0.35, 0.50, -0.68, 0.76, -0.50);
      cairo_curve_to (cr, 0.92, -0.32, 0.60, 0.10, 0.03, 0.06);
      cairo_close_path (cr);
      fill_shaded (cr, 0.05, 0, 0.8, -0.5, light, dark, 0x2a1c30);

      ellipse (cr, 0.56, -0.34, 0.085, 0.075);
      set_rgb (cr, 0xffffff, 0.8);
      cairo_fill (cr);
      ellipse (cr, 0.34, 0.33, 0.055, 0.055);
      cairo_fill (cr);

      set_rgb (cr, 0x2a1c30, 1.0);
      cairo_set_line_width (cr, 0.025);
      cairo_move_to  (cr, 0.01, -0.16);
      cairo_curve_to (cr, 0.04, -0.34, 0.10, -0.42, 0.18, -0.46);
      cairo_stroke (cr);
      cairo_restore (cr);
    }

  ellipse (cr, 0, 0.06, 0.05, 0.27);
  set_rgb (cr, 0x2a1c30, 1.0);
  cairo_fill (cr);
}

static void
draw_hats (cairo_t    *cr,
           const Head *head)
{
  const gfloat *a   = head->amounts;
  gdouble       top = head->forehead.y;
  gdouble       mx  = head->middle.x;
  gdouble       hw  = head->half_width;
  gdouble       size;
  gint          i, k;

  if (a[GIMP_FACE_PARTY] > 0.0f)
    {
      static const guint32 dots[4] = { 0xffe14d, 0x4dd2ff, 0xffffff, 0x8cf06a };
      gdouble w = hw * 0.62;
      gdouble h = 0.8 + 0.8 * a[GIMP_FACE_PARTY];
      gdouble y = top - 0.02;

      begin_place (cr, head, GIMP_FACE_PARTY);
      cairo_move_to  (cr, mx - w, y - 0.08);
      cairo_line_to  (cr, mx, y - h);
      cairo_line_to  (cr, mx + w, y - 0.08);
      cairo_curve_to (cr, mx + w * 0.5, y + 0.1, mx - w * 0.5, y + 0.1, mx - w, y - 0.08);
      cairo_close_path (cr);
      fill_shaded (cr, mx - w, 0, mx + w, 0, 0xff6fae, 0xb0289a, 0x6d1460);

      for (i = 0; i < 9; i++)
        {
          static const gdouble at[9][2] = { { -0.62, 0.10 }, { -0.18, 0.09 }, { 0.28, 0.08 },
                                            {  0.68, 0.12 }, { -0.42, 0.33 }, { 0.10, 0.32 },
                                            {  0.52, 0.36 }, { -0.12, 0.56 }, { 0.20, 0.62 } };
          gdouble t = at[i][1];

          ellipse (cr, mx + at[i][0] * w * (1.0 - t * 0.55), y - 0.05 - t * h,
                   0.065, 0.065);
          set_rgb (cr, dots[i % 4], 1.0);
          cairo_fill (cr);
        }

      star_path (cr, mx, y - h, 0.24, 0.55, 9);
      fill_shaded (cr, 0, y - h - 0.2, 0, y - h + 0.2, 0xfff3a0, 0xffb52e, 0xb87410);
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_WIZARD] > 0.0f)
    {
      gdouble w = hw * 0.86;
      gdouble h = 0.9 + 0.9 * a[GIMP_FACE_WIZARD];
      gdouble y = top - 0.05;

      begin_place (cr, head, GIMP_FACE_WIZARD);
      cairo_move_to  (cr, mx - w, y);
      cairo_curve_to (cr, mx - w * 0.6, y - h * 0.3, mx - w * 0.42, y - h * 0.7,
                      mx + w * 0.05, y - h);
      cairo_curve_to (cr, mx + w * 0.3, y - h * 1.1, mx + w * 0.62, y - h * 1.02,
                      mx + w * 0.72, y - h * 0.84);
      cairo_curve_to (cr, mx + w * 0.42, y - h * 0.92, mx + w * 0.34, y - h * 0.8,
                      mx + w * 0.42, y - h * 0.62);
      cairo_curve_to (cr, mx + w * 0.56, y - h * 0.4, mx + w * 0.75, y - h * 0.2,
                      mx + w, y);
      cairo_close_path (cr);
      fill_shaded (cr, mx - w, 0, mx + w, 0, 0x6257c9, 0x2a2170, 0x150f40);

      star_path (cr, mx - w * 0.22, y - h * 0.42, 0.13, 0.45, 5);
      star_path (cr, mx + w * 0.28, y - h * 0.32, 0.09, 0.45, 5);
      star_path (cr, mx + w * 0.10, y - h * 0.72, 0.10, 0.45, 5);
      set_rgb (cr, 0xffdc5e, 1.0);
      cairo_fill (cr);

      brim_path (cr, mx, y, hw * 1.42, 0.26, 0.2);
      fill_shaded (cr, 0, y - 0.2, 0, y + 0.15, 0x6257c9, 0x2a2170, 0x150f40);
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_TOP_HAT] > 0.0f)
    {
      gdouble w = hw * 0.76;
      gdouble h = 0.65 + 0.7 * a[GIMP_FACE_TOP_HAT];
      gdouble y = top - 0.03;

      begin_place (cr, head, GIMP_FACE_TOP_HAT);
      cairo_move_to  (cr, mx - w, y);
      cairo_curve_to (cr, mx - w * 0.92, y - h * 0.4, mx - w * 0.95, y - h * 0.7,
                      mx - w * 1.1, y - h);
      cairo_curve_to (cr, mx - w * 0.5, y - h - 0.12, mx + w * 0.5, y - h - 0.12,
                      mx + w * 1.1, y - h);
      cairo_curve_to (cr, mx + w * 0.95, y - h * 0.7, mx + w * 0.92, y - h * 0.4,
                      mx + w, y);
      cairo_close_path (cr);
      fill_shaded (cr, mx - w, 0, mx + w, 0, 0x4c4d58, 0x15161b, 0x08080a);

      cairo_move_to  (cr, mx - w, y);
      cairo_line_to  (cr, mx - w * 0.95, y - 0.24);
      cairo_curve_to (cr, mx - w * 0.4, y - 0.32, mx + w * 0.4, y - 0.32,
                      mx + w * 0.95, y - 0.24);
      cairo_line_to  (cr, mx + w, y);
      cairo_close_path (cr);
      fill_shaded (cr, mx - w, 0, mx + w, 0, 0xd8344a, 0x861226, 0x4d0712);

      brim_path (cr, mx, y - 0.02, hw * 1.2, 0.14, 0.18);
      fill_shaded (cr, 0, y - 0.15, 0, y + 0.13, 0x4c4d58, 0x15161b, 0x08080a);
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_COWBOY] > 0.0f)
    {
      gdouble w = hw * 0.8;
      gdouble h = 0.55 + 0.6 * a[GIMP_FACE_COWBOY];
      gdouble y = top - 0.04;

      begin_place (cr, head, GIMP_FACE_COWBOY);
      cairo_move_to  (cr, mx - w, y);
      cairo_curve_to (cr, mx - w * 0.95, y - h * 0.6, mx - w * 0.75, y - h * 1.15,
                      mx - w * 0.38, y - h * 1.08);
      cairo_curve_to (cr, mx - w * 0.15, y - h * 1.02, mx - w * 0.1, y - h * 0.86,
                      mx, y - h * 0.86);
      cairo_curve_to (cr, mx + w * 0.1, y - h * 0.86, mx + w * 0.15, y - h * 1.02,
                      mx + w * 0.38, y - h * 1.08);
      cairo_curve_to (cr, mx + w * 0.75, y - h * 1.15, mx + w * 0.95, y - h * 0.6,
                      mx + w, y);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y - h, 0, y, 0xc98d52, 0x7d4c22, 0x432610);

      cairo_move_to  (cr, mx - w, y);
      cairo_line_to  (cr, mx - w * 0.97, y - 0.17);
      cairo_curve_to (cr, mx - w * 0.4, y - 0.25, mx + w * 0.4, y - 0.25,
                      mx + w * 0.97, y - 0.17);
      cairo_line_to  (cr, mx + w, y);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y - 0.2, 0, y, 0x5a3015, 0x331a0a, 0x1f0f05);

      /*  the sides of the brim are bent up  */
      cairo_move_to  (cr, mx - hw * 1.72, y - 0.42);
      cairo_curve_to (cr, mx - hw * 1.2, y - 0.02, mx - hw * 0.6, y - 0.1, mx, y - 0.08);
      cairo_curve_to (cr, mx + hw * 0.6, y - 0.1, mx + hw * 1.2, y - 0.02,
                      mx + hw * 1.72, y - 0.42);
      cairo_curve_to (cr, mx + hw * 1.5, y + 0.12, mx + hw * 0.7, y + 0.2, mx, y + 0.18);
      cairo_curve_to (cr, mx - hw * 0.7, y + 0.2, mx - hw * 1.5, y + 0.12,
                      mx - hw * 1.72, y - 0.42);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y - 0.3, 0, y + 0.18, 0xd69a5e, 0x86532a, 0x432610);

      star_path (cr, mx, y - 0.12, 0.13, 0.45, 5);
      fill_shaded (cr, 0, y - 0.25, 0, y, 0xfff0a8, 0xd9a021, 0x7c5206);
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_PIRATE] > 0.0f)
    {
      gdouble w = hw * 1.42;
      gdouble h = 0.6 + 0.6 * a[GIMP_FACE_PIRATE];
      gdouble y = top + 0.04;
      gdouble s = 0.55 + 0.4 * a[GIMP_FACE_PIRATE];
      gdouble sy = y - h * 0.52;

      begin_place (cr, head, GIMP_FACE_PIRATE);
      cairo_move_to  (cr, mx - w, y - 0.12);
      cairo_curve_to (cr, mx - w * 0.75, y - h * 0.4, mx - w * 0.5, y - h * 1.15,
                      mx, y - h * 1.15);
      cairo_curve_to (cr, mx + w * 0.5, y - h * 1.15, mx + w * 0.75, y - h * 0.4,
                      mx + w, y - 0.12);
      cairo_curve_to (cr, mx + w * 0.6, y + 0.02, mx + w * 0.4, y - 0.12, mx, y - 0.12);
      cairo_curve_to (cr, mx - w * 0.4, y - 0.12, mx - w * 0.6, y + 0.02,
                      mx - w, y - 0.12);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y - h, 0, y, 0x474652, 0x141318, 0x08080a);

      set_rgb (cr, 0xe0b040, 1.0);
      cairo_set_line_width (cr, 0.05);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      cairo_move_to  (cr, mx - w * 0.92, y - 0.17);
      cairo_curve_to (cr, mx - w * 0.7, y - h * 0.42, mx - w * 0.48, y - h * 1.05,
                      mx, y - h * 1.05);
      cairo_curve_to (cr, mx + w * 0.48, y - h * 1.05, mx + w * 0.7, y - h * 0.42,
                      mx + w * 0.92, y - 0.17);
      cairo_stroke (cr);

      /*  bones and a skull  */
      cairo_save (cr);
      cairo_translate (cr, mx, sy);
      cairo_scale (cr, s, s);
      set_rgb (cr, 0xf4f0e6, 1.0);
      cairo_set_line_width (cr, 0.075);
      for (i = 0; i < 2; i++)
        {
          gdouble out = i ? 1.0 : -1.0;

          cairo_move_to (cr, -0.34 * out, -0.14);
          cairo_line_to (cr,  0.34 * out,  0.24);
          cairo_stroke (cr);
          for (k = 0; k < 2; k++)
            {
              ellipse (cr, (k ? -0.36 : 0.36) * out, (k ? -0.19 : 0.20), 0.055, 0.055);
              ellipse (cr, (k ? -0.40 : 0.40) * out, (k ? -0.13 : 0.28), 0.055, 0.055);
            }
          cairo_fill (cr);
        }
      ellipse (cr, 0, -0.05, 0.21, 0.19);
      fill_shaded (cr, 0, -0.24, 0, 0.14, 0xffffff, 0xddd6c4, 0x6b6557);
      cairo_rectangle (cr, -0.1, 0.09, 0.2, 0.12);
      fill_shaded (cr, 0, 0.09, 0, 0.21, 0xf4f0e6, 0xd2cab6, 0x6b6557);
      ellipse (cr, -0.08, -0.03, 0.055, 0.06);
      ellipse (cr,  0.08, -0.03, 0.055, 0.06);
      ellipse (cr,  0.0,   0.055, 0.022, 0.03);
      set_rgb (cr, 0x141318, 1.0);
      cairo_fill (cr);
      cairo_restore (cr);

      cairo_restore (cr);
    }

  if (a[GIMP_FACE_GRADUATE] > 0.0f)
    {
      gdouble y;

      size = 0.75 + 0.45 * a[GIMP_FACE_GRADUATE];
      y    = top - 0.38 * size;

      begin_place (cr, head, GIMP_FACE_GRADUATE);
      cairo_move_to  (cr, mx - hw * 0.84, top - 0.42 * size);
      cairo_line_to  (cr, mx - hw * 0.88, top + 0.02);
      cairo_curve_to (cr, mx - hw * 0.4, top - 0.1, mx + hw * 0.4, top - 0.1,
                      mx + hw * 0.88, top + 0.02);
      cairo_line_to  (cr, mx + hw * 0.84, top - 0.42 * size);
      cairo_close_path (cr);
      fill_shaded (cr, 0, top - 0.4, 0, top, 0x20222c, 0x3b3e4d, 0x08080a);

      cairo_move_to (cr, mx, y - 0.42 * size);
      cairo_line_to (cr, mx + hw * 1.5 * size, y - 0.1 * size);
      cairo_line_to (cr, mx, y + 0.24 * size);
      cairo_line_to (cr, mx - hw * 1.5 * size, y - 0.1 * size);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y - 0.4 * size, 0, y + 0.24 * size, 0x555a6e, 0x23252f, 0x08080a);

      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      set_rgb (cr, 0xe3ab2c, 1.0);
      cairo_set_line_width (cr, 0.045);
      cairo_move_to  (cr, mx, y - 0.1 * size);
      cairo_curve_to (cr, mx + hw * 0.5, y - 0.08 * size, mx + hw * 1.1 * size, y - 0.1 * size,
                      mx + hw * 1.12 * size, y + 0.42 * size);
      cairo_stroke (cr);
      ellipse (cr, mx, y - 0.1 * size, 0.06, 0.04);
      cairo_fill (cr);

      cairo_move_to (cr, mx + hw * 1.12 * size - 0.05, y + 0.4 * size);
      cairo_line_to (cr, mx + hw * 1.12 * size + 0.05, y + 0.4 * size);
      cairo_line_to (cr, mx + hw * 1.12 * size + 0.1,  y + 0.76 * size);
      cairo_line_to (cr, mx + hw * 1.12 * size - 0.1,  y + 0.76 * size);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y + 0.4 * size, 0, y + 0.76 * size, 0xffdf7a, 0xd3900f, 0x7c5206);
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_CHEF] > 0.0f)
    {
      static const gdouble puffs[5][3] = { { -0.78, 0.74, 0.40 }, { 0.78, 0.74, 0.40 },
                                           { -0.36, 0.98, 0.44 }, { 0.36, 0.98, 0.44 },
                                           {  0.00, 0.80, 0.50 } };
      gdouble w = hw * 0.8;
      gdouble h = 0.6 + 0.6 * a[GIMP_FACE_CHEF];
      gdouble y = top;

      begin_place (cr, head, GIMP_FACE_CHEF);

      /*  one edge around all of it first  */
      for (k = 0; k < 2; k++)
        for (i = 0; i < 5; i++)
          {
            gdouble px = mx + puffs[i][0] * w;
            gdouble py = y - puffs[i][1] * h;
            gdouble r  = puffs[i][2] * (0.55 + 0.45 * h) + (k ? 0.0 : 0.025);

            ellipse (cr, px, py, r, r);
            if (k)
              {
                cairo_pattern_t *pattern;

                pattern = cairo_pattern_create_linear (0, py - r, 0, py + r);
                add_stop (pattern, 0.0, 0xffffff, 1.0);
                add_stop (pattern, 0.6, 0xfafbfd, 1.0);
                add_stop (pattern, 1.0, 0xe3e6ec, 1.0);
                cairo_set_source (cr, pattern);
                cairo_pattern_destroy (pattern);
              }
            else
              {
                set_rgb (cr, 0xa4aab6, 1.0);
              }
            cairo_fill (cr);
          }

      cairo_move_to  (cr, mx - w * 1.02, y - h * 0.58);
      cairo_line_to  (cr, mx - w, y);
      cairo_curve_to (cr, mx - w * 0.5, y + 0.09, mx + w * 0.5, y + 0.09, mx + w, y);
      cairo_line_to  (cr, mx + w * 1.02, y - h * 0.58);
      cairo_curve_to (cr, mx + w * 0.5, y - h * 0.5, mx - w * 0.5, y - h * 0.5,
                      mx - w * 1.02, y - h * 0.58);
      cairo_close_path (cr);
      fill_shaded (cr, mx - w, 0, mx + w, 0, 0xffffff, 0xd6dae2, 0xa4aab6);

      set_rgb (cr, 0xa4aab6, 0.55);
      cairo_set_line_width (cr, 0.018);
      for (i = -3; i <= 3; i++)
        {
          cairo_move_to (cr, mx + i * w * 0.27, y - h * 0.5);
          cairo_line_to (cr, mx + i * w * 0.27, y + 0.02);
          cairo_stroke (cr);
        }
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_VIKING] > 0.0f)
    {
      gdouble w = hw * 1.04;
      gdouble h;
      gdouble y = top + 0.06;

      size = 0.7 + 0.5 * a[GIMP_FACE_VIKING];
      h    = 0.9 * size;

      begin_place (cr, head, GIMP_FACE_VIKING);
      for (i = 0; i < 2; i++)
        {
          cairo_save (cr);
          cairo_translate (cr, mx + (i ? 1 : -1) * w * 0.86, y - 0.36 * size);
          cairo_scale (cr, (i ? 1 : -1) * size, size);
          cairo_move_to  (cr, -0.05, -0.18);
          cairo_curve_to (cr, 0.35, -0.12, 0.52, -0.45, 0.42, -1.0);
          cairo_curve_to (cr, 0.86, -0.5, 0.72, 0.2, -0.02, 0.2);
          cairo_close_path (cr);
          fill_shaded (cr, 0, 0.1, 0.4, -0.95, 0xfdf4dc, 0xb99a68, 0x5e4a2a);
          cairo_restore (cr);
        }

      cairo_move_to  (cr, mx - w, y);
      cairo_curve_to (cr, mx - w, y - h * 1.3, mx + w, y - h * 1.3, mx + w, y);
      cairo_close_path (cr);
      fill_shaded (cr, mx - w, y - h, mx + w, y, 0xe6ebf2, 0x7b8594, 0x3c434e);

      cairo_move_to  (cr, mx - 0.1, y);
      cairo_line_to  (cr, mx - 0.07, y - h * 0.96);
      cairo_line_to  (cr, mx + 0.07, y - h * 0.96);
      cairo_line_to  (cr, mx + 0.1, y);
      cairo_close_path (cr);
      fill_shaded (cr, mx - 0.1, 0, mx + 0.1, 0, 0xf1cf73, 0xa8731a, 0x5a3c08);

      cairo_move_to  (cr, mx - w * 1.03, y - 0.14);
      cairo_curve_to (cr, mx - w * 0.5, y - 0.24, mx + w * 0.5, y - 0.24,
                      mx + w * 1.03, y - 0.14);
      cairo_line_to  (cr, mx + w * 1.03, y + 0.08);
      cairo_curve_to (cr, mx + w * 0.5, y - 0.02, mx - w * 0.5, y - 0.02,
                      mx - w * 1.03, y + 0.08);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y - 0.2, 0, y + 0.06, 0xf1cf73, 0xa8731a, 0x5a3c08);

      for (i = -3; i <= 3; i++)
        {
          ellipse (cr, mx + i * w * 0.3, y - 0.105 + 0.01 * i * i, 0.04, 0.04);
          fill_shaded (cr, 0, y - 0.15, 0, y, 0xffffff, 0x8a93a0, 0x5a3c08);
        }
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_UNICORN] > 0.0f)
    {
      static const guint32 mane[5][2] = { { 0xff9ecb, 0xe85a9c }, { 0xffd48a, 0xf09a3e },
                                          { 0xa9f0c0, 0x48bd7e }, { 0xa5dcff, 0x4a9be0 },
                                          { 0xd9b8ff, 0x9462d6 } };

      size = 0.65 + 0.55 * a[GIMP_FACE_UNICORN];

      begin_place (cr, head, GIMP_FACE_UNICORN);
      cairo_translate (cr, mx, top);
      for (i = 0; i < 2; i++)
        {
          cairo_save (cr);
          cairo_translate (cr, (i ? 1 : -1) * hw * 0.62, 0.0);
          cairo_rotate (cr, (i ? 1 : -1) * 0.35);
          cairo_scale (cr, size, size);
          cairo_move_to  (cr, -0.18, 0.08);
          cairo_curve_to (cr, -0.28, -0.25, -0.12, -0.52, 0.0, -0.66);
          cairo_curve_to (cr,  0.12, -0.52, 0.28, -0.25, 0.18, 0.08);
          cairo_close_path (cr);
          fill_shaded (cr, 0, -0.6, 0, 0.1, 0xffffff, 0xddd3e2, 0xa294aa);
          cairo_move_to  (cr, -0.08, -0.02);
          cairo_curve_to (cr, -0.15, -0.22, -0.07, -0.4, 0.0, -0.48);
          cairo_curve_to (cr,  0.07, -0.4, 0.15, -0.22, 0.08, -0.02);
          cairo_close_path (cr);
          fill_shaded (cr, 0, -0.48, 0, 0, 0xffc4dc, 0xef8db4, 0xd8779e);
          cairo_restore (cr);
        }

      cairo_save (cr);
      cairo_scale (cr, size, size);
      cairo_move_to  (cr, -0.17, 0.02);
      cairo_line_to  (cr,  0.0, -1.3);
      cairo_line_to  (cr,  0.17, 0.02);
      cairo_close_path (cr);
      fill_shaded (cr, -0.17, 0, 0.17, 0, 0xfff2b8, 0xe0a63a, 0x94681a);
      set_rgb (cr, 0x94681a, 0.7);
      cairo_set_line_width (cr, 0.025);
      for (i = 0; i < 6; i++)
        {
          gdouble y = -0.06 - i * 0.18;
          gdouble w = 0.17 * (1.0 + y / 1.3);

          cairo_move_to  (cr, -w, y);
          cairo_curve_to (cr, -w * 0.3, y + 0.05, w * 0.4, y - 0.02, w * 0.93, y - 0.09);
          cairo_stroke (cr);
        }
      cairo_restore (cr);

      for (i = 0; i < 5; i++)
        {
          cairo_save (cr);
          cairo_translate (cr, (i - 2) * 0.2 * size, 0.03 * abs (i - 2));
          cairo_rotate (cr, (i - 2) * -0.28);
          cairo_scale (cr, size, size);
          cairo_move_to  (cr, -0.13, -0.1);
          cairo_curve_to (cr, -0.1, -0.25, 0.1, -0.25, 0.13, -0.1);
          cairo_curve_to (cr,  0.16, 0.1, 0.1, 0.24, 0.0, 0.36);
          cairo_curve_to (cr,  0.0, 0.2, -0.14, 0.1, -0.13, -0.1);
          cairo_close_path (cr);
          fill_shaded (cr, 0, -0.2, 0, 0.35, mane[i][0], mane[i][1], mane[i][1]);
          cairo_restore (cr);
        }
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_REINDEER] > 0.0f)
    {
      size = 0.65 + 0.5 * a[GIMP_FACE_REINDEER];

      begin_place (cr, head, GIMP_FACE_REINDEER);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
      for (i = 0; i < 2; i++)
        {
          cairo_save (cr);
          cairo_translate (cr, mx + (i ? 1 : -1) * hw * 0.42, top - 0.02);
          cairo_scale (cr, (i ? 1 : -1) * size, size);

          for (k = 0; k < 2; k++)
            {
              set_rgb (cr, k ? 0xa8713d : 0x4f2f14, 1.0);
              cairo_set_line_width (cr, k ? 0.105 : 0.15);
              cairo_move_to  (cr, 0.0, 0.05);
              cairo_curve_to (cr, 0.05, -0.4, 0.5, -0.5, 0.52, -1.15);
              cairo_move_to  (cr, 0.12, -0.32);
              cairo_curve_to (cr, 0.02, -0.5, -0.02, -0.6, -0.02, -0.78);
              cairo_move_to  (cr, 0.36, -0.62);
              cairo_curve_to (cr, 0.3, -0.8, 0.24, -0.9, 0.24, -1.06);
              cairo_move_to  (cr, 0.42, -0.72);
              cairo_curve_to (cr, 0.6, -0.76, 0.74, -0.84, 0.82, -1.0);
              cairo_stroke (cr);
            }

          cairo_save (cr);
          cairo_translate (cr, 0.38, 0.0);
          cairo_rotate (cr, 1.0);
          cairo_move_to  (cr, -0.12, 0.05);
          cairo_curve_to (cr, -0.26, -0.2, -0.14, -0.46, 0.0, -0.58);
          cairo_curve_to (cr,  0.14, -0.46, 0.26, -0.2, 0.12, 0.05);
          cairo_close_path (cr);
          fill_shaded (cr, 0, -0.55, 0, 0.05, 0xb98452, 0x7a4a22, 0x4f2f14);
          ellipse (cr, 0, -0.24, 0.07, 0.17);
          set_rgb (cr, 0xf0c9a8, 1.0);
          cairo_fill (cr);
          cairo_restore (cr);
          cairo_restore (cr);
        }
      cairo_restore (cr);

      if (! head->only_placed)
        {
          glow (cr, head->nose.x, head->nose.y - 0.02, 0.42, 0.4, 0xff4030, 0.5);
          ellipse (cr, head->nose.x, head->nose.y - 0.02, 0.2, 0.185);
          fill_shaded (cr, 0, head->nose.y - 0.2, 0, head->nose.y + 0.18,
                       0xff6a58, 0xc01016, 0x7d0508);
          ellipse (cr, head->nose.x - 0.07, head->nose.y - 0.09, 0.05, 0.035);
          set_rgb (cr, 0xffffff, 0.85);
          cairo_fill (cr);
        }
    }
}

static void
draw_accessories (cairo_t    *cr,
                  const Head *head)
{
  const gfloat *a  = head->amounts;
  gdouble       mx = head->middle.x;
  gdouble       hw = head->half_width;
  gdouble       size;
  gint          i;

  if (a[GIMP_FACE_GLASSES] > 0.0f)
    {
      gdouble r;

      size = 0.85 + 0.35 * a[GIMP_FACE_GLASSES];
      r    = 0.36 * size;

      begin_place (cr, head, GIMP_FACE_GLASSES);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      set_rgb (cr, 0x2b1a12, 1.0);
      cairo_set_line_width (cr, 0.055);
      for (i = 0; i < 2; i++)
        {
          cairo_move_to (cr, head->eye[i].x + (i ? r : -r), -0.04);
          cairo_line_to (cr, mx + (i ? 1 : -1) * MAX (hw * 0.99, 0.5 + r), -0.06);
          cairo_stroke (cr);
        }
      cairo_move_to  (cr, head->eye[0].x + r * 0.97, -0.03);
      cairo_curve_to (cr, -0.05, -0.13, 0.05, -0.13, head->eye[1].x - r * 0.97, -0.03);
      cairo_stroke (cr);

      for (i = 0; i < 2; i++)
        {
          gdouble x = head->eye[i].x;
          gdouble y = head->eye[i].y + 0.03;

          ellipse (cr, x, y, r, r);
          set_rgb (cr, 0xdff1ff, 0.16);
          cairo_fill_preserve (cr);
          set_rgb (cr, 0x2b1a12, 1.0);
          cairo_set_line_width (cr, 0.075);
          cairo_stroke_preserve (cr);
          set_rgb (cr, 0x8a5a36, 1.0);
          cairo_set_line_width (cr, 0.025);
          cairo_stroke (cr);

          set_rgb (cr, 0xffffff, 0.55);
          cairo_set_line_width (cr, 0.035);
          cairo_new_sub_path (cr);
          cairo_arc (cr, x, y, r * 0.72, 1.08 * G_PI, 1.36 * G_PI);
          cairo_stroke (cr);
        }
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_EYE_PATCH] > 0.0f)
    {
      gdouble x = head->eye[1].x;
      gdouble y = head->eye[1].y;

      size = 0.8 + 0.4 * a[GIMP_FACE_EYE_PATCH];

      begin_place (cr, head, GIMP_FACE_EYE_PATCH);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      set_rgb (cr, 0x17161b, 1.0);
      cairo_set_line_width (cr, 0.055);
      cairo_move_to  (cr, mx - hw * 0.86, head->forehead.y * 0.72);
      cairo_curve_to (cr, mx - hw * 0.4, head->forehead.y * 0.62,
                      x - 0.4, y - 0.32, x - 0.2 * size, y - 0.2 * size);
      cairo_stroke (cr);
      cairo_move_to  (cr, x + 0.25 * size, y - 0.15 * size);
      cairo_line_to  (cr, mx + hw * 0.99, y - 0.02);
      cairo_stroke (cr);

      cairo_move_to  (cr, x - 0.36 * size, y - 0.24 * size);
      cairo_curve_to (cr, x - 0.12 * size, y - 0.34 * size, x + 0.16 * size, y - 0.33 * size,
                      x + 0.36 * size, y - 0.2 * size);
      cairo_curve_to (cr, x + 0.40 * size, y + 0.16 * size, x + 0.16 * size, y + 0.38 * size,
                      x - 0.02 * size, y + 0.38 * size);
      cairo_curve_to (cr, x - 0.22 * size, y + 0.36 * size, x - 0.40 * size, y + 0.12 * size,
                      x - 0.36 * size, y - 0.24 * size);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y - 0.3 * size, 0, y + 0.38 * size, 0x4d4a57, 0x141317, 0x08080a);
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_HERO] > 0.0f)
    {
      gdouble w = MAX (hw * 0.96, 0.85);

      size = 0.8 + 0.4 * a[GIMP_FACE_HERO];

      begin_place (cr, head, GIMP_FACE_HERO);

      /*  with holes for the eyes  */
      cairo_push_group (cr);
      cairo_move_to  (cr, 0.0, -0.2 * size);
      cairo_curve_to (cr, w * 0.3, -0.44 * size, w * 0.75, -0.42 * size,
                      w * 1.08, -0.5 * size);
      cairo_curve_to (cr, w * 1.02, 0.0, w * 0.8, 0.42 * size, w * 0.48, 0.4 * size);
      cairo_curve_to (cr, w * 0.25, 0.38 * size, w * 0.14, 0.14 * size, 0.0, 0.12 * size);
      cairo_curve_to (cr, - w * 0.14, 0.14 * size, - w * 0.25, 0.38 * size,
                      - w * 0.48, 0.4 * size);
      cairo_curve_to (cr, - w * 0.8, 0.42 * size, - w * 1.02, 0.0,
                      - w * 1.08, -0.5 * size);
      cairo_curve_to (cr, - w * 0.75, -0.42 * size, - w * 0.3, -0.44 * size,
                      0.0, -0.2 * size);
      cairo_close_path (cr);
      fill_shaded (cr, 0, -0.45 * size, 0, 0.4 * size, 0xf0413c, 0x9d0f1c, 0x4f060d);

      for (i = 0; i < 2; i++)
        {
          cairo_save (cr);
          cairo_translate (cr, head->eye[i].x, head->eye[i].y);
          cairo_scale (cr, i ? 1.0 : -1.0, 1.0);
          cairo_move_to  (cr, -0.25, 0.05);
          cairo_curve_to (cr, -0.12, -0.17, 0.14, -0.2, 0.28, -0.1);
          cairo_curve_to (cr,  0.2, 0.12, -0.08, 0.19, -0.25, 0.05);
          cairo_close_path (cr);
          cairo_restore (cr);
        }
      cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
      cairo_fill_preserve (cr);
      cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
      set_rgb (cr, 0xffd257, 1.0);
      cairo_set_line_width (cr, 0.035);
      cairo_stroke (cr);
      cairo_pop_group_to_source (cr);
      cairo_paint (cr);

      cairo_restore (cr);
    }

  if (a[GIMP_FACE_BUTTERFLIES] > 0.0f)
    {
      static const gdouble at[6][4] = { { -1.30, -0.80, 0.42, -0.5 }, { -0.62, -1.62, 0.34, -0.2 },
                                        {  0.40, -1.75, 0.44,  0.3 }, {  1.22, -1.10, 0.36,  0.5 },
                                        {  1.52,  0.05, 0.30,  0.2 }, { -1.56,  0.25, 0.30, -0.3 } };
      static const guint32 colors[6][2] = { { 0x8fd8ff, 0x2f6fd0 }, { 0xffc68a, 0xe8622a },
                                            { 0xf3b0ff, 0x9a3fcf }, { 0xfff09a, 0xe8a21c },
                                            { 0xa8f0c8, 0x1f9c78 }, { 0xffb0cc, 0xdc3a78 } };

      begin_place (cr, head, GIMP_FACE_BUTTERFLIES);
      for (i = 0; i < 6; i++)
        {
          size = at[i][2] * (0.7 + 0.8 * a[GIMP_FACE_BUTTERFLIES]);

          cairo_save (cr);
          cairo_translate (cr, mx + at[i][0] * hw / 0.95, at[i][1]);
          cairo_rotate (cr, at[i][3]);
          cairo_scale (cr, size, size);
          draw_butterfly (cr, colors[i][0], colors[i][1]);
          cairo_restore (cr);
        }
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_BOW_TIE] > 0.0f)
    {
      gdouble y = head->chin.y + 0.42;

      size = 0.75 + 0.6 * a[GIMP_FACE_BOW_TIE];

      begin_place (cr, head, GIMP_FACE_BOW_TIE);
      for (i = 0; i < 2; i++)
        {
          gint k;

          cairo_save (cr);
          cairo_translate (cr, head->chin.x, y);
          cairo_scale (cr, (i ? 1 : -1) * size, size);
          cairo_move_to  (cr, 0.05, -0.08);
          cairo_curve_to (cr, 0.25, -0.2, 0.42, -0.32, 0.62, -0.3);
          cairo_curve_to (cr, 0.7, -0.1, 0.7, 0.1, 0.62, 0.3);
          cairo_curve_to (cr, 0.42, 0.32, 0.25, 0.2, 0.05, 0.08);
          cairo_close_path (cr);
          fill_shaded (cr, 0.05, 0, 0.65, 0, 0x9c1226, 0xe33a50, 0x55070f);

          set_rgb (cr, 0xffffff, 0.9);
          for (k = 0; k < 5; k++)
            {
              static const gdouble dots[5][2] = { { 0.26, 0.0 }, { 0.42, -0.14 }, { 0.42, 0.14 },
                                                  { 0.56, 0.0 }, { 0.57, -0.22 } };

              ellipse (cr, dots[k][0], dots[k][1], 0.028, 0.028);
              cairo_fill (cr);
            }
          cairo_restore (cr);
        }

      ellipse (cr, head->chin.x, y, 0.11 * size, 0.13 * size);
      fill_shaded (cr, 0, y - 0.13 * size, 0, y + 0.13 * size, 0xe33a50, 0x86101f, 0x55070f);
      cairo_restore (cr);
    }
}

static void
draw_wear (cairo_t        *cr,
           const Head     *head,
           const GimpFace *face)
{
  const gfloat *a     = head->amounts;
  gdouble       top   = head->forehead.y;
  gdouble       mx    = head->middle.x;
  gdouble       hw    = head->half_width;
  gdouble       size;
  gint          i, k;

  if (a[GIMP_FACE_FRECKLES] > 0.0f)
    {
      GRand *rand = g_rand_new_with_seed (7);

      for (i = 0; i < 90; i++)
        {
          gdouble u = g_rand_double_range (rand, -1.0, 1.0);
          gdouble v = g_rand_double_range (rand, -1.0, 1.0);
          gdouble r = g_rand_double_range (rand, 0.008, 0.021);
          gdouble s = g_rand_double_range (rand, 0.25, 0.6);
          gdouble x = head->nose.x * 0.6 + u * 0.72;
          gdouble y = head->nose.y * 0.82 + v * 0.27 + 0.1 * u * u;

          if (u * u + v * v * 0.8 < 1.0)
            glow (cr, x, y, r * 1.5, r * 1.35, 0x7a3f1d,
                  s * 1.3 * a[GIMP_FACE_FRECKLES]);
        }

      g_rand_free (rand);
    }

  if (a[GIMP_FACE_DOLL_CHEEKS] > 0.0f || a[GIMP_FACE_ANIME] > 0.0f)
    {
      gdouble s = MAX (a[GIMP_FACE_DOLL_CHEEKS], 0.7 * a[GIMP_FACE_ANIME]);

      for (i = 0; i < 2; i++)
        {
          gdouble x = head->eye[i].x + (i ? 0.08 : -0.08);
          gdouble y = mix (head->eye[i].y, head->mouth.y, 0.56);

          glow (cr, x, y, 0.4, 0.27, 0xff5f86, 0.62 * s);

          set_rgb (cr, 0xd23a63, 0.75 * s);
          cairo_set_line_width (cr, 0.02);
          cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
          for (k = -1; k <= 1; k++)
            {
              cairo_move_to (cr, x + k * 0.09 + 0.03, y - 0.055);
              cairo_line_to (cr, x + k * 0.09 - 0.03, y + 0.055);
              cairo_stroke (cr);
            }
        }
    }

  if (a[GIMP_FACE_TEARS] > 0.0f)
    for (i = 0; i < 2; i++)
      {
        gdouble out = i ? 1.0 : -1.0;
        gdouble x   = head->eye[i].x + out * 0.1;
        gdouble y   = head->eye[i].y + 0.14;
        gdouble l   = (head->chin.y - y) * (0.35 + 0.6 * a[GIMP_FACE_TEARS]);
        cairo_pattern_t *pattern;

        cairo_move_to  (cr, x - 0.1, y);
        cairo_curve_to (cr, x - 0.05, y + l * 0.4, x + out * 0.1 - 0.12, y + l * 0.6,
                        x + out * 0.12 - 0.11, y + l);
        cairo_curve_to (cr, x + out * 0.12 - 0.11, y + l + 0.15,
                        x + out * 0.12 + 0.11, y + l + 0.15,
                        x + out * 0.12 + 0.11, y + l);
        cairo_curve_to (cr, x + out * 0.1 + 0.1, y + l * 0.6, x + 0.1, y + l * 0.4,
                        x + 0.12, y);
        cairo_curve_to (cr, x + 0.05, y + 0.05, x - 0.05, y + 0.05, x - 0.1, y);
        cairo_close_path (cr);

        pattern = cairo_pattern_create_linear (x - 0.1, 0, x + 0.14, 0);
        add_stop (pattern, 0.0, 0x4fb4ee, 0.75);
        add_stop (pattern, 0.4, 0xd8f2ff, 0.8);
        add_stop (pattern, 1.0, 0x55b9f0, 0.75);
        cairo_set_source (cr, pattern);
        cairo_fill_preserve (cr);
        cairo_pattern_destroy (pattern);
        set_rgb (cr, 0x2b7fb8, 0.5);
        cairo_set_line_width (cr, 0.014);
        cairo_stroke (cr);
      }

  if (a[GIMP_FACE_CAT] > 0.0f)
    {
      size = 0.55 + 0.6 * a[GIMP_FACE_CAT];

      for (i = 0; i < 2; i++)
        {
          begin_place (cr, head, GIMP_FACE_CAT);
          cairo_translate (cr, mx + (i ? 1 : -1) * hw * 0.68, top - 0.16);
          cairo_rotate (cr, (i ? 1 : -1) * 0.34);
          cairo_scale (cr, (i ? 1 : -1) * size, size);
          draw_cat_ear (cr);
          cairo_restore (cr);

          /*  the ears can be moved, the whiskers belong to the nose  */
          if (head->only_placed)
            continue;

          set_rgb (cr, 0xffffff, 0.92);
          cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
          cairo_set_line_width (cr, 0.022);
          for (k = -1; k <= 1; k++)
            {
              gdouble out = i ? 1 : -1;
              gdouble y   = head->nose.y + 0.2 + k * 0.09;

              cairo_move_to  (cr, head->nose.x + out * 0.38, y);
              cairo_curve_to (cr, head->nose.x + out * 0.65, y + k * 0.05 - 0.03,
                              head->nose.x + out * 0.9,  y + k * 0.11 - 0.03,
                              head->nose.x + out * 1.12, y + k * 0.17 + 0.03);
              cairo_stroke (cr);
            }
        }

      if (! head->only_placed)
        {
          cairo_move_to  (cr, head->nose.x - 0.13, head->nose.y - 0.06);
          cairo_curve_to (cr, head->nose.x - 0.05, head->nose.y - 0.11,
                          head->nose.x + 0.05, head->nose.y - 0.11,
                          head->nose.x + 0.13, head->nose.y - 0.06);
          cairo_curve_to (cr, head->nose.x + 0.13, head->nose.y + 0.02,
                          head->nose.x + 0.03, head->nose.y + 0.08,
                          head->nose.x, head->nose.y + 0.09);
          cairo_curve_to (cr, head->nose.x - 0.03, head->nose.y + 0.08,
                          head->nose.x - 0.13, head->nose.y + 0.02,
                          head->nose.x - 0.13, head->nose.y - 0.06);
          fill_shaded (cr, 0, head->nose.y - 0.1, 0, head->nose.y + 0.1,
                       0xff9db4, 0xd9567a, 0x8d2f4a);
        }
    }

  if (a[GIMP_FACE_DOG] > 0.0f)
    {
      size = 0.6 + 0.55 * a[GIMP_FACE_DOG];

      for (i = 0; i < 2; i++)
        {
          begin_place (cr, head, GIMP_FACE_DOG);
          cairo_translate (cr, mx + (i ? 1 : -1) * hw * 0.82, top - 0.12);
          cairo_scale (cr, (i ? 1 : -1) * size, size);
          cairo_move_to  (cr, -0.30, 0.06);
          cairo_curve_to (cr, -0.20, -0.42, 0.30, -0.46, 0.50, -0.10);
          cairo_curve_to (cr,  0.72, 0.26, 0.80, 0.74, 0.60, 1.00);
          cairo_curve_to (cr,  0.42, 1.14, 0.26, 0.86, 0.22, 0.56);
          cairo_curve_to (cr,  0.18, 0.28, 0.02, 0.10, -0.30, 0.06);
          cairo_close_path (cr);
          fill_shaded (cr, 0, -0.4, 0.5, 1.0, 0xa9713f, 0x5f371a, 0x35200f);

          cairo_move_to  (cr, 0.28, 0.02);
          cairo_curve_to (cr, 0.50, 0.20, 0.62, 0.60, 0.52, 0.86);
          cairo_curve_to (cr, 0.40, 0.80, 0.36, 0.40, 0.28, 0.02);
          set_rgb (cr, 0xe0a07a, 0.7);
          cairo_fill (cr);
          cairo_restore (cr);
        }

      if (! head->only_placed)
        {
          /*  the tongue hangs out of the mouth  */
          {
            gdouble x = head->mouth.x + 0.06;
            gdouble y = head->mouth.y + 0.01;
            gdouble l = 0.35 + 0.35 * a[GIMP_FACE_DOG];

            cairo_move_to  (cr, x - 0.17, y);
            cairo_curve_to (cr, x - 0.22, y + l * 0.5, x - 0.2, y + l, x, y + l);
            cairo_curve_to (cr, x + 0.2, y + l, x + 0.22, y + l * 0.5, x + 0.17, y);
            cairo_close_path (cr);
            fill_shaded (cr, 0, y, 0, y + l, 0xd9415f, 0xff8ba0, 0xa32742);
            cairo_move_to (cr, x, y + 0.04);
            cairo_line_to (cr, x, y + l * 0.7);
            set_rgb (cr, 0xa32742, 0.6);
            cairo_stroke (cr);
          }

          cairo_move_to  (cr, head->nose.x, head->nose.y + 0.17);
          cairo_curve_to (cr, head->nose.x - 0.12, head->nose.y + 0.15,
                          head->nose.x - 0.3, head->nose.y + 0.03,
                          head->nose.x - 0.24, head->nose.y - 0.1);
          cairo_curve_to (cr, head->nose.x - 0.14, head->nose.y - 0.2,
                          head->nose.x + 0.14, head->nose.y - 0.2,
                          head->nose.x + 0.24, head->nose.y - 0.1);
          cairo_curve_to (cr, head->nose.x + 0.3, head->nose.y + 0.03,
                          head->nose.x + 0.12, head->nose.y + 0.15,
                          head->nose.x, head->nose.y + 0.17);
          fill_shaded (cr, 0, head->nose.y - 0.2, 0, head->nose.y + 0.15,
                       0x55494a, 0x171213, 0x000000);
          ellipse (cr, head->nose.x - 0.07, head->nose.y - 0.1, 0.075, 0.03);
          set_rgb (cr, 0xffffff, 0.7);
          cairo_fill (cr);
        }
    }

  if (a[GIMP_FACE_BUNNY] > 0.0f)
    {
      size = 0.6 + 0.6 * a[GIMP_FACE_BUNNY];

      for (i = 0; i < 2; i++)
        {
          begin_place (cr, head, GIMP_FACE_BUNNY);
          cairo_translate (cr, mx + (i ? 1 : -1) * hw * 0.42, top - 0.1);
          cairo_rotate (cr, (i ? 1 : -1) * 0.2);
          cairo_scale (cr, size, size);
          cairo_move_to  (cr, -0.18, 0.1);
          cairo_curve_to (cr, -0.36, -0.5, -0.26, -1.4, 0.0, -1.42);
          cairo_curve_to (cr,  0.26, -1.4, 0.36, -0.5, 0.18, 0.1);
          cairo_close_path (cr);
          fill_shaded (cr, 0, -1.4, 0, 0.1, 0xffffff, 0xd9d2d6, 0x9c9297);
          cairo_move_to  (cr, -0.08, -0.06);
          cairo_curve_to (cr, -0.2, -0.5, -0.15, -1.16, 0.0, -1.2);
          cairo_curve_to (cr,  0.15, -1.16, 0.2, -0.5, 0.08, -0.06);
          cairo_close_path (cr);
          fill_shaded (cr, 0, -1.2, 0, 0, 0xffc4d3, 0xf091a9, 0xe08099);
          cairo_restore (cr);
        }

      if (! head->only_placed)
        {
          ellipse (cr, head->nose.x, head->nose.y - 0.02, 0.13, 0.085);
          fill_shaded (cr, 0, head->nose.y - 0.1, 0, head->nose.y + 0.08,
                       0xffb3c5, 0xe66b8b, 0xa8415d);

          for (i = 0; i < 2; i++)
            {
              cairo_rectangle (cr, head->mouth.x + (i ? 0.005 : -0.125),
                               head->mouth.y - 0.02, 0.12, 0.2);
              fill_shaded (cr, 0, head->mouth.y, 0, head->mouth.y + 0.2,
                           0xffffff, 0xe9e4da, 0x8a8478);
            }
        }
    }

  if (a[GIMP_FACE_CLOWN] > 0.0f)
    {
      size = 0.6 + 0.6 * a[GIMP_FACE_CLOWN];

      for (i = 0; i < 2 && ! head->only_placed; i++)
        glow (cr, head->eye[i].x + (i ? 0.12 : -0.12),
              mix (head->eye[i].y, head->mouth.y, 0.6), 0.34, 0.3, 0xff2b2b, 0.75);

      begin_place (cr, head, GIMP_FACE_CLOWN);
      ellipse (cr, head->nose.x, head->nose.y - 0.02, 0.24 * size, 0.23 * size);
      fill_shaded (cr, 0, head->nose.y - 0.25, 0, head->nose.y + 0.22,
                   0xff5a4d, 0xb80e12, 0x7d0508);
      ellipse (cr, head->nose.x - 0.08 * size, head->nose.y - 0.11 * size,
               0.065 * size, 0.045 * size);
      set_rgb (cr, 0xffffff, 0.85);
      cairo_fill (cr);
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_DEVIL] > 0.0f)
    {
      size = 0.6 + 0.6 * a[GIMP_FACE_DEVIL];

      begin_place (cr, head, GIMP_FACE_DEVIL);
      for (i = 0; i < 2; i++)
        {
          cairo_save (cr);
          cairo_translate (cr, mx + (i ? 1 : -1) * hw * 0.56, top - 0.08);
          cairo_scale (cr, (i ? 1 : -1) * size, size);
          cairo_move_to  (cr, -0.2, 0.06);
          cairo_curve_to (cr, -0.14, -0.3, 0.1, -0.46, 0.3, -0.84);
          cairo_curve_to (cr,  0.52, -0.4, 0.4, -0.02, 0.18, 0.14);
          cairo_curve_to (cr,  0.06, 0.06, -0.08, 0.03, -0.2, 0.06);
          cairo_close_path (cr);
          fill_shaded (cr, 0.3, -0.8, 0, 0.1, 0xff6a4a, 0x8d0b12, 0x4b0508);
          set_rgb (cr, 0x5a070b, 0.55);
          cairo_set_line_width (cr, 0.02);
          for (k = 0; k < 3; k++)
            {
              cairo_move_to  (cr, -0.12 + k * 0.1, -0.1 - k * 0.15);
              cairo_curve_to (cr, 0.05 + k * 0.08, -0.08 - k * 0.14,
                              0.15 + k * 0.07, -0.08 - k * 0.14,
                              0.29 + k * 0.05, -0.12 - k * 0.14);
              cairo_stroke (cr);
            }
          cairo_restore (cr);
        }

      cairo_restore (cr);
    }

  if (a[GIMP_FACE_ANGEL] > 0.0f)
    {
      gdouble y = top - 0.62;

      size = 0.75 + 0.4 * a[GIMP_FACE_ANGEL];

      begin_place (cr, head, GIMP_FACE_ANGEL);
      glow (cr, mx, y, 1.15 * size, 0.6 * size, 0xfff0a0, 0.6);

      cairo_save (cr);
      cairo_translate (cr, mx, y);
      cairo_scale (cr, 0.72 * size, 0.19 * size);
      cairo_arc (cr, 0, 0, 1, 0, 2 * G_PI);
      cairo_restore (cr);
      set_rgb (cr, 0xd99a12, 1.0);
      cairo_set_line_width (cr, 0.13 * size);
      cairo_stroke_preserve (cr);
      set_rgb (cr, 0xffd84d, 1.0);
      cairo_set_line_width (cr, 0.095 * size);
      cairo_stroke_preserve (cr);
      set_rgb (cr, 0xfffbdc, 1.0);
      cairo_set_line_width (cr, 0.035 * size);
      cairo_stroke (cr);

      cairo_restore (cr);
    }

  if (a[GIMP_FACE_CROWN] > 0.0f)
    {
      gdouble w = hw * 0.92;
      gdouble h = 0.45 + 0.45 * a[GIMP_FACE_CROWN];
      gdouble y = top - 0.05;

      begin_place (cr, head, GIMP_FACE_CROWN);
      cairo_move_to  (cr, mx - w, y - 0.12);
      cairo_line_to  (cr, mx - w * 1.12, y - h);
      cairo_line_to  (cr, mx - w * 0.6, y - h * 0.52);
      cairo_line_to  (cr, mx - w * 0.36, y - h * 1.12);
      cairo_line_to  (cr, mx, y - h * 0.5);
      cairo_line_to  (cr, mx + w * 0.36, y - h * 1.12);
      cairo_line_to  (cr, mx + w * 0.6, y - h * 0.52);
      cairo_line_to  (cr, mx + w * 1.12, y - h);
      cairo_line_to  (cr, mx + w, y - 0.12);
      cairo_curve_to (cr, mx + w * 0.4, y + 0.08, mx - w * 0.4, y + 0.08, mx - w, y - 0.12);
      cairo_close_path (cr);
      fill_shaded (cr, 0, y - h, 0, y, 0xffe98a, 0xd3900f, 0x7c5206);

      for (i = -2; i <= 2; i++)
        {
          static const guint32 gems[5] = { 0xd4204f, 0x2f7de0, 0x25a862, 0x2f7de0, 0xd4204f };
          gdouble gx = mx + i * w * 0.38;
          gdouble gy = y - 0.12 - 0.022 * i * i + 0.03;

          ellipse (cr, gx, gy, 0.062, 0.062);
          fill_shaded (cr, 0, gy - 0.1, 0, gy + 0.06, 0xffffff, gems[i + 2], 0x6d4704);
        }

      for (i = 0; i < 4; i++)
        {
          static const gdouble at[4][2] = { { -1.12, 1.0 }, { -0.36, 1.12 },
                                            {  0.36, 1.12 }, { 1.12, 1.0 } };

          ellipse (cr, mx + at[i][0] * w, y - at[i][1] * h, 0.065, 0.065);
          fill_shaded (cr, 0, y - h * 1.2, 0, y - h * 0.9, 0xffffff, 0xf2b632, 0x7c5206);
        }

      cairo_restore (cr);
    }

  if (a[GIMP_FACE_FLOWERS] > 0.0f)
    {
      static const guint32 colors[4][2] = { { 0xffc2d4, 0xe5628c }, { 0xfff6ee, 0xe9b79a },
                                            { 0xe3c9ff, 0x9a68d0 }, { 0xffd7a8, 0xee8455 } };

      size = 0.17 + 0.11 * a[GIMP_FACE_FLOWERS];

      begin_place (cr, head, GIMP_FACE_FLOWERS);
      for (k = 0; k < 2; k++)
        for (i = -5; i <= 5; i++)
          {
            gdouble t = i / 5.0;
            gdouble x = mx + t * hw * 1.02;
            gdouble y = top - 0.1 + 0.42 * t * t;
            gdouble s = size * (1.0 + 0.28 * ((i + 20) % 2) + 0.15 * (1.0 - fabs (t)));

            if (k == 0)
              {
                gint l;

                for (l = 0; l < 2; l++)
                  {
                    cairo_save (cr);
                    cairo_translate (cr, x, y);
                    cairo_rotate (cr, t * 1.2 + (l ? 0.75 : -0.75));
                    ellipse (cr, 0, -s * 1.15, s * 0.28, s * 0.6);
                    fill_shaded (cr, 0, -s * 1.7, 0, 0, 0x9ccf74, 0x4a8a3e, 0x2f6129);
                    cairo_restore (cr);
                  }
              }
            else
              {
                draw_flower (cr, x, y, s, i * 0.7,
                             colors[(i + 20) % 4][0], colors[(i + 20) % 4][1]);
              }
          }

      cairo_restore (cr);
    }

  if (a[GIMP_FACE_SANTA] > 0.0f)
    {
      gdouble y = top + 0.02;
      gdouble w = hw * 1.06;
      gdouble h = 0.8 + 0.7 * a[GIMP_FACE_SANTA];

      begin_place (cr, head, GIMP_FACE_SANTA);
      cairo_move_to  (cr, mx - w * 0.95, y - 0.1);
      cairo_curve_to (cr, mx - w * 0.9, y - h * 0.75, mx - w * 0.1, y - h * 1.12,
                      mx + w * 0.55, y - h * 0.95);
      cairo_curve_to (cr, mx + w * 1.1, y - h * 0.85, mx + w * 1.45, y - h * 0.55,
                      mx + w * 1.4, y - h * 0.12);
      cairo_curve_to (cr, mx + w * 1.2, y - h * 0.42, mx + w * 1.05, y - h * 0.5,
                      mx + w * 0.86, y - h * 0.5);
      cairo_curve_to (cr, mx + w * 0.98, y - h * 0.32, mx + w * 1.0, y - h * 0.2,
                      mx + w * 0.95, y - 0.1);
      cairo_close_path (cr);
      fill_shaded (cr, mx - w * 0.4, y - h, mx + w * 0.4, y, 0xe8323a, 0x9c0f1b, 0x5f0710);

      /*  fur  */
      for (k = 0; k < 2; k++)
        {
          for (i = -9; i <= 9; i++)
            {
              gdouble t = i / 9.0;

              ellipse (cr, mx + t * w * 1.04,
                       y - 0.06 - 0.13 * (1.0 - t * t) + (k ? 0.0 : 0.03),
                       k ? 0.135 : 0.15, k ? 0.125 : 0.14);
            }
          set_rgb (cr, k ? 0xffffff : 0xc9ced6, 1.0);
          cairo_fill (cr);
        }

      ellipse (cr, mx + w * 1.4, y - h * 0.05, 0.19, 0.19);
      fill_shaded (cr, 0, y - h * 0.3, 0, y + h * 0.1, 0xffffff, 0xcfd5de, 0xb4bbc6);

      cairo_restore (cr);
    }

  if (a[GIMP_FACE_SUNGLASSES] > 0.0f)
    {
      size = 0.85 + 0.35 * a[GIMP_FACE_SUNGLASSES];

      begin_place (cr, head, GIMP_FACE_SUNGLASSES);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      set_rgb (cr, 0x101014, 1.0);
      cairo_set_line_width (cr, 0.07);
      for (i = 0; i < 2; i++)
        {
          cairo_move_to (cr, head->eye[i].x + (i ? 0.38 : -0.38) * size, -0.12);
          cairo_line_to (cr, mx + (i ? 1 : -1) * hw * 0.99, -0.06);
          cairo_stroke (cr);
        }
      cairo_move_to  (cr, head->eye[0].x + 0.36 * size, -0.09);
      cairo_curve_to (cr, -0.05, -0.17, 0.05, -0.17, head->eye[1].x - 0.36 * size, -0.09);
      cairo_stroke (cr);

      for (i = 0; i < 2; i++)
        {
          cairo_pattern_t *pattern;

          cairo_save (cr);
          cairo_translate (cr, head->eye[i].x, head->eye[i].y + 0.03);
          cairo_scale (cr, (i ? 1 : -1) * size, size);
          cairo_move_to  (cr, -0.40, -0.17);
          cairo_curve_to (cr, -0.15, -0.23, 0.22, -0.25, 0.45, -0.21);
          cairo_curve_to (cr,  0.50, 0.02, 0.38, 0.30, 0.06, 0.31);
          cairo_curve_to (cr, -0.24, 0.31, -0.38, 0.10, -0.40, -0.17);
          cairo_close_path (cr);

          pattern = cairo_pattern_create_linear (0, -0.25, 0, 0.32);
          add_stop (pattern, 0.0, 0x07080c, 0.98);
          add_stop (pattern, 1.0, 0x3f4656, 0.88);
          cairo_set_source (cr, pattern);
          cairo_fill_preserve (cr);
          cairo_pattern_destroy (pattern);
          set_rgb (cr, 0x101014, 1.0);
          cairo_set_line_width (cr, 0.045);
          cairo_stroke (cr);
          cairo_restore (cr);

          cairo_save (cr);
          cairo_translate (cr, head->eye[i].x - 0.12 * size, head->eye[i].y - 0.06);
          cairo_scale (cr, size, size);
          cairo_move_to (cr, -0.1, 0.12);
          cairo_line_to (cr, 0.02, -0.08);
          cairo_line_to (cr, 0.1, -0.08);
          cairo_line_to (cr, -0.02, 0.12);
          cairo_close_path (cr);
          set_rgb (cr, 0xffffff, 0.28);
          cairo_fill (cr);
          cairo_restore (cr);
        }

      cairo_restore (cr);
    }

  if (a[GIMP_FACE_HEART_EYES] > 0.0f)
    {
      begin_place (cr, head, GIMP_FACE_HEART_EYES);
      for (i = 0; i < 2; i++)
        draw_heart (cr, head->eye[i].x, head->eye[i].y,
                    0.45 + 0.4 * a[GIMP_FACE_HEART_EYES]);
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_STAR_EYES] > 0.0f)
    {
      size = 0.24 + 0.2 * a[GIMP_FACE_STAR_EYES];

      begin_place (cr, head, GIMP_FACE_STAR_EYES);
      for (i = 0; i < 2; i++)
        {
          star_path (cr, head->eye[i].x, head->eye[i].y, size, 0.48, 5);
          fill_shaded (cr, 0, -size, 0, size, 0xffed85, 0xf0a313, 0x8c5a05);
        }
      cairo_restore (cr);
    }

  if (a[GIMP_FACE_HEARTS] > 0.0f)
    {
      static const gdouble at[9][3] = { { -1.35, -0.75, 0.30 }, { -0.95, -1.45, 0.22 },
                                        { -0.30, -1.85, 0.28 }, {  0.45, -1.75, 0.20 },
                                        {  1.00, -1.35, 0.30 }, {  1.42, -0.65, 0.24 },
                                        { -1.62,  0.05, 0.20 }, {  1.62,  0.15, 0.28 },
                                        {  0.05, -1.42, 0.17 } };

      begin_place (cr, head, GIMP_FACE_HEARTS);
      for (i = 0; i < 9; i++)
        {
          cairo_save (cr);
          cairo_translate (cr, mx + at[i][0] * hw / 0.95, at[i][1]);
          cairo_rotate (cr, 0.35 * sin (i * 2.1));
          draw_heart (cr, 0, 0, at[i][2] * (0.8 + 0.8 * a[GIMP_FACE_HEARTS]));
          cairo_restore (cr);
        }

      cairo_restore (cr);
    }

  draw_accessories (cr, head);
  draw_hats (cr, head);

  if (a[GIMP_FACE_ANIME] > 0.0f)
    for (i = 0; i < 2; i++)
      {
        gdouble s = 1.0 + 0.4 * a[GIMP_FACE_ANIME];
        gdouble x = head->eye[i].x;
        gdouble y = head->eye[i].y;

        set_rgb (cr, 0xffffff, 0.95 * a[GIMP_FACE_ANIME]);
        ellipse (cr, x - 0.028 * s, y - 0.026 * s, 0.024 * s, 0.024 * s);
        cairo_fill (cr);
        ellipse (cr, x + 0.024 * s, y + 0.026 * s, 0.011 * s, 0.011 * s);
        cairo_fill (cr);
        star_path (cr, x + 0.04 * s, y - 0.035 * s, 0.03 * s, 0.25, 4);
        cairo_fill (cr);
      }
}

/*  Hair on the upper lip and the chin, as many strands  */
static void
draw_beard (cairo_t        *cr,
            const Head     *head,
            const GimpFace *face)
{
  const gfloat *a     = head->amounts;
  GRand        *rand  = g_rand_new_with_seed (11);
  gdouble       lip   = head->upper.y - 0.1;
  gdouble       under = MIN (head->nose.y + 0.13, lip);
  gint          i;

  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);

  if (a[GIMP_FACE_MUSTACHE] > 0.0f)
    {
      gdouble size = 0.65 + 0.7 * a[GIMP_FACE_MUSTACHE];
      gdouble y    = mix (under, lip, 0.55);

      for (i = 0; i < 2; i++)
        {
          gdouble out = i ? 1.0 : -1.0;
          gint    k;

          begin_place (cr, head, GIMP_FACE_MUSTACHE);
          cairo_translate (cr, head->mouth.x, y);
          cairo_scale (cr, out * size, size);
          cairo_move_to  (cr, 0.0, -0.07);
          cairo_curve_to (cr, 0.14, -0.13, 0.34, -0.06, 0.46, 0.0);
          cairo_curve_to (cr, 0.58, 0.05, 0.72, 0.0, 0.70, -0.13);
          cairo_curve_to (cr, 0.69, -0.2, 0.59, -0.2, 0.57, -0.13);
          cairo_curve_to (cr, 0.62, -0.2, 0.78, -0.22, 0.79, -0.08);
          cairo_curve_to (cr, 0.8, 0.12, 0.56, 0.17, 0.40, 0.13);
          cairo_curve_to (cr, 0.24, 0.12, 0.10, 0.11, 0.0, 0.05);
          cairo_close_path (cr);
          fill_shaded (cr, 0, -0.1, 0, 0.14, 0x5a3a24, 0x21130b, 0x150b06);

          cairo_set_line_width (cr, 0.008);
          for (k = 0; k < 26; k++)
            {
              gdouble v = g_rand_double_range (rand, 0.0, 1.0);

              set_rgb (cr, k & 1 ? 0x8a6242 : 0x120a05, 0.55);
              cairo_move_to  (cr, 0.02, mix (-0.05, 0.04, v));
              cairo_curve_to (cr, 0.18, mix (-0.09, 0.1, v), 0.34, mix (-0.04, 0.12, v),
                              0.5 + 0.08 * v, mix (0.03, 0.11, v));
              cairo_stroke (cr);
            }
          cairo_restore (cr);
        }
    }

  if (a[GIMP_FACE_BEARD] > 0.0f)
    {
      static const gint jaw[] = { 234, 93, 132, 58, 172, 136, 150, 149, 176, 148, 152,
                                  377, 400, 378, 379, 365, 397, 288, 361, 323, 454 };
      const gint        n     = G_N_ELEMENTS (jaw);
      gdouble           full  = a[GIMP_FACE_BEARD];

      for (i = 0; i < 9000; i++)
        {
          gdouble u   = g_rand_double (rand);
          gdouble v   = g_rand_double (rand);
          gdouble at  = u * (n - 1);
          gint    k   = MIN ((gint) at, n - 2);
          Point   p1  = get_point (head, face, jaw[k]);
          Point   p2  = get_point (head, face, jaw[k + 1]);
          Point   e   = { mix (p1.x, p2.x, at - k), mix (p1.y, p2.y, at - k) };
          gdouble mid = 1.0 - fabs (u - 0.5) * 2.0;
          /*  how far it goes up from the jaw: to the lips in the middle  */
          Point   to  = { mix (e.x, head->mouth.x, 0.3 + 0.35 * mid),
                          mix (e.y, mix (e.y, lip, 0.8), fade (0.25, 0.75, mid)) };
          gdouble x, y, l, turn;
          gdouble dx, dy;

          to.x = mix (e.x + (e.x < head->mouth.x ? 0.16 : -0.16), to.x, fade (0.3, 0.7, mid));
          x    = mix (e.x, to.x, v);
          y    = mix (e.y, to.y, v);

          /*  not on the lips, thinner to its upper edge  */
          dx = (x - head->mouth.x) / (head->mouth_width * 0.6);
          dy = (y - (head->mouth.y + 0.02)) /
               ((head->lower.y - head->upper.y) * 0.5 + 0.17);
          if (dx * dx + dy * dy < 1.0 || g_rand_double (rand) < fade (0.55, 1.05, v))
            continue;

          l    = (0.07 + 0.12 * full * (1.0 - v)) * g_rand_double_range (rand, 0.7, 1.2);
          turn = (x - head->mouth.x) * 0.45 + g_rand_double_range (rand, -0.25, 0.25);

          set_rgb (cr, i % 7 == 0 ? 0x7a5a42 : i % 2 ? 0x2a1a10 : 0x150c07, 0.8);
          cairo_set_line_width (cr, 0.009);
          cairo_move_to  (cr, x, y);
          cairo_curve_to (cr, x + turn * l * 0.3, y + l * 0.4,
                          x + turn * l * 0.7, y + l * 0.7, x + turn * l, y + l);
          cairo_stroke (cr);
        }
    }

  g_rand_free (rand);
}


/*  photo  */

static inline void
sample (const gfloat *src,
        gint          width,
        gint          height,
        gdouble       x,
        gdouble       y,
        gfloat       *color)
{
  gint          x0, y0, x1, y1, c;
  gfloat        fx, fy;
  const gfloat *p00, *p10, *p01, *p11;

  x  = CLAMP (x, 0.0, width  - 1.0);
  y  = CLAMP (y, 0.0, height - 1.0);
  x0 = (gint) x;
  y0 = (gint) y;
  x1 = MIN (x0 + 1, width - 1);
  y1 = MIN (y0 + 1, height - 1);
  fx = x - x0;
  fy = y - y0;

  p00 = src + 4 * ((gsize) y0 * width + x0);
  p10 = src + 4 * ((gsize) y0 * width + x1);
  p01 = src + 4 * ((gsize) y1 * width + x0);
  p11 = src + 4 * ((gsize) y1 * width + x1);

  for (c = 0; c < 4; c++)
    color[c] = (p00[c] * (1 - fx) + p10[c] * fx) * (1 - fy) +
               (p01[c] * (1 - fx) + p11[c] * fx) * fy;
}

#include "gimpfacegaze.h"

/*  Light and shadow which belong to an expression  */
static void
shade (const Head *head,
       Point       p,
       gfloat     *color)
{
  const gfloat *a     = head->amounts;
  gdouble       chin  = head->chin.y;
  gdouble       dark  = 0.0;
  gdouble       light = 0.0;
  gdouble       red   = 0.0;
  gint          i, c;

  if (a[GIMP_FACE_ANGRY] > 0.0f)
    {
      gdouble t   = a[GIMP_FACE_ANGRY];
      gdouble bx  = (head->brow_in[0].x + head->brow_in[1].x) / 2.0;
      gdouble by  = (head->brow_in[0].y + head->brow_in[1].y) / 2.0;
      gdouble dx  = (p.x - head->middle.x) / (head->half_width * 1.02);
      gdouble dy  = (p.y - head->middle.y) / ((chin - head->forehead.y) * 0.54);

      for (i = -1; i <= 1; i += 2)
        dark += 0.3 * t * bump (p, bx + i * (0.055 + 0.03 * (p.y - by)), by - 0.02,
                                0.014, 0.085);

      red = 0.13 * t * (1.0 - fade (0.35, 1.0, sqrt (dx * dx + dy * dy)));
    }

  if (a[GIMP_FACE_CHISELED] > 0.0f)
    {
      gdouble t  = a[GIMP_FACE_CHISELED];
      gdouble sx = fabs (p.x - head->middle.x) / head->half_width;
      gdouble l  = mix (head->nose.y, head->mouth.y, 0.75) - 0.42 * (sx - 0.55);

      dark  += 0.22 * t * exp (-pow ((p.y - l) / 0.15, 2.0)) *
               fade (0.4, 0.68, sx) * (1.0 - fade (0.82, 1.0, sx));
      light += 0.10 * t * exp (-pow ((p.y - l + 0.25) / 0.11, 2.0)) *
               fade (0.4, 0.65, sx) * (1.0 - fade (0.8, 0.98, sx));

      for (i = 0; i < 2; i++)
        dark += 0.16 * t * bump (p, head->eye[i].x, head->eye[i].y - 0.15, 0.2, 0.07);
    }

  if (dark > 0.0 || light > 0.0)
    for (c = 0; c < 3; c++)
      color[c] = CLAMP (color[c] * (1.0 - MIN (dark, 0.8)) + light, 0.0, 1.0);

  if (red > 0.0)
    {
      color[0] = CLAMP (color[0] * (1.0 + 0.25 * red), 0.0, 1.0);
      color[1] = CLAMP (color[1] * (1.0 - 0.75 * red), 0.0, 1.0);
      color[2] = CLAMP (color[2] * (1.0 - 0.75 * red), 0.0, 1.0);
    }
}

/*  A nose like that of Pinocchio, made of the skin of the real one. Returns how
 *  much of it is here.
 */
static gdouble
long_nose (const Head   *head,
           Point         p,
           gdouble       amount,
           Point        *from,
           gdouble      *light)
{
  const gdouble w0     = 0.19;
  Point         bridge = { head->nose.x * 0.25, 0.18 };
  gdouble       ax     = head->nose.x - bridge.x;
  gdouble       ay     = head->nose.y - bridge.y;
  gdouble       l0     = MAX (sqrt (ax * ax + ay * ay), 0.2);
  gdouble       turn   = CLAMP ((head->nose.x - CLAMP (head->nose.x, -0.08, 0.08)) * 4.0,
                                 -1.0, 1.0) * 1.25;
  gdouble       ln     = l0 + 0.15 + 1.6 * amount;
  gdouble       dirx, diry, u, v, u0, v0, rr, width, m, along;

  ax /= l0;
  ay /= l0;

  /*  it points to where the head looks  */
  dirx =  ax * cos (turn) + ay * sin (turn);
  diry = -ax * sin (turn) + ay * cos (turn);

  u = (p.x - bridge.x) * dirx + (p.y - bridge.y) * diry;
  v = (p.x - bridge.x) * diry - (p.y - bridge.y) * dirx;

  if (u < -0.1)
    return 0.0;

  width = mix (w0, w0 * 0.9, fade (0.0, ln, u));

  if (u <= ln)
    {
      u0 = MAX (u, 0.0) * l0 / ln;
      v0 = v * w0 / width;
      rr = fabs (v) / width;
    }
  else
    {
      gdouble x = (u - ln) / width;
      gdouble y = v / width;

      u0 = l0 + x * w0;
      v0 = y * w0;
      rr = sqrt (x * x + y * y);
    }

  m = (1.0 - fade (0.82, 1.0, rr)) * fade (-0.1, 0.15, u) * fade (0.0, 0.12, amount);

  if (m <= 0.0)
    return 0.0;

  from->x = bridge.x + ax * u0 + ay * v0;
  from->y = bridge.y + ay * u0 - ax * v0;

  /*  rounder than the stretched skin alone  */
  along  = fade (l0 * 0.6, ln, u);
  *light = 1.0 - 0.3 * along * pow (rr, 2.5) +
           0.12 * along * exp (- pow (v / width + 0.3, 2.0) * 18.0);

  return m;
}

#define MAX_THREADS 16

typedef struct
{
  const Head   *head;
  const gfloat *photo;
  const gfloat *src;
  gfloat       *dest;
  const guchar *touched;
  gint          x, y, width, height;
  gint          first_row, last_row;
  const gfloat *skin;       /*  for the cutout  */
  const Emotion *emotion;   /*  or NULL         */
} Part;

/*  Every pixel of the result, in some of the rows  */
static gpointer
render_rows (gpointer data)
{
  const Part   *part    = data;
  const Head   *head    = part->head;
  const gfloat *amounts = head->amounts;
  const gfloat *photo   = part->photo;
  const gfloat *src     = part->src;
  gfloat       *dest    = part->dest;
  const guchar *touched = part->touched;
  const gint    x       = part->x;
  const gint    y       = part->y;
  const gint    width   = part->width;
  const gint    height  = part->height;
  gint          row, column, c;

  for (row = part->first_row; row < part->last_row; row++)
    for (column = 0; column < width; column++)
      {
        gsize    o    = (gsize) row * width + column;
        gfloat  *out  = dest + 4 * o;
        Point    p    = to_face (head, x + column + 0.5, y + row + 0.5);
        Point    r    = reshape (head, p);
        Point    q    = part->emotion ? emotion_reshape (part->emotion, r) : r;
        gdouble  dx   = (q.x - p.x);
        gdouble  dy   = (q.y - p.y);
        gdouble  mx   = dx * head->frame.right[0] + dy * head->frame.down[0];
        gdouble  my   = dx * head->frame.right[1] + dy * head->frame.down[1];
        gdouble  dist = MAX (fabs (p.x - head->middle.x), fabs (p.y + 0.1));
        gdouble  edge = 1.0 - fade (3.2, 3.95, dist);
        gfloat   before[4];
        gdouble  m, light;
        Point    from;
        gboolean changed;

        /*  nothing may reach the border of the area  */
        mx *= edge;
        my *= edge;

        changed = touched[o] || fabs (mx) > 0.01 || fabs (my) > 0.01;

        if (changed)
          sample (photo, width, height, column + mx, row + my, out);
        else
          memcpy (out, photo + 4 * o, 4 * sizeof (gfloat));

        memcpy (before, out, sizeof (before));
        shade (head, q, out);
        if (part->emotion)
          emotion_paint (part->emotion, head, r, out);

        if (amounts[GIMP_FACE_MEWING] > 0.0f)
          mewing_paint (head, p, out);

        if (amounts[GIMP_FACE_CUTOUT] > 0.0f)
          cutout_paint (head, photo, x, y, width, height, part->skin, p, out);

        if (amounts[GIMP_FACE_PINOCCHIO] > 0.0f &&
            (m = long_nose (head, p, amounts[GIMP_FACE_PINOCCHIO],
                            &from, &light)) > 0.0)
          {
            gfloat  nose[4];
            gdouble fx = head->frame.x + from.x * head->frame.right[0] +
                         from.y * head->frame.down[0];
            gdouble fy = head->frame.y + from.x * head->frame.right[1] +
                         from.y * head->frame.down[1];

            sample (photo, width, height, fx - x - 0.5, fy - y - 0.5, nose);

            for (c = 0; c < 3; c++)
              out[c] = mix (out[c], CLAMP (nose[c] * light, 0.0, 1.0), m);
          }

        for (c = 0; c < 3 && ! changed; c++)
          changed = fabsf (out[c] - src[4 * o + c]) > 0.0005f;

        if (! changed)
          out[3] = 0.0f;
      }

  return NULL;
}


/*  public functions  */

void
gimp_face_get_frame (const GimpFace *face,
                     GimpFaceFrame  *frame)
{
  gdouble dx     = face->iris[1][0] - face->iris[0][0];
  gdouble dy     = face->iris[1][1] - face->iris[0][1];
  gdouble eyes   = MAX (hypot (dx, dy), 1e-3);
  gdouble height = hypot (face->points[CHIN][0] - face->points[FOREHEAD][0],
                          face->points[CHIN][1] - face->points[FOREHEAD][1]);

  frame->x = (face->iris[0][0] + face->iris[1][0]) / 2.0;
  frame->y = (face->iris[0][1] + face->iris[1][1]) / 2.0;

  /*  the eyes of a face which looks to the side are close to each other  */
  frame->size = MAX (eyes, height * 0.32);

  frame->right[0] = dx / eyes * frame->size;
  frame->right[1] = dy / eyes * frame->size;
  frame->down[0]  = - frame->right[1];
  frame->down[1]  =   frame->right[0];
}

gboolean
gimp_face_effect_has_place (GimpFaceEffect effect)
{
  return ((effect >= GIMP_FACE_CAT && effect <= GIMP_FACE_HEARTS) ||
          effect == GIMP_FACE_CLOWN ||
          effect == GIMP_FACE_MUSTACHE                            ||
          (effect >= GIMP_FACE_PARTY && effect <= GIMP_FACE_BOW_TIE));
}

gboolean
gimp_face_effect_get_box (const GimpFace    *face,
                          GimpFaceEffect     effect,
                          gdouble            amount,
                          cairo_rectangle_t *box)
{
  const gdouble    scale = 200.0;  /*  Cairo counts in 1/256  */
  gfloat           amounts[GIMP_FACE_N_EFFECTS] = { 0.0f, };
  Head             head;
  cairo_surface_t *surface;
  cairo_t         *cr;

  if (! gimp_face_effect_has_place (effect) || amount <= 0.0)
    return FALSE;

  amounts[effect] = amount;
  head_init (&head, face, amounts, NULL);
  head.only_placed = TRUE;

  /*  it is measured by drawing it, so it is always right  */
  surface = cairo_recording_surface_create (CAIRO_CONTENT_COLOR_ALPHA, NULL);
  cr      = cairo_create (surface);
  cairo_scale (cr, scale, scale);
  draw_beard (cr, &head, face);
  draw_wear  (cr, &head, face);
  cairo_destroy (cr);

  cairo_recording_surface_ink_extents (surface, &box->x, &box->y,
                                       &box->width, &box->height);
  cairo_surface_destroy (surface);

  box->x      /= scale;
  box->y      /= scale;
  box->width  /= scale;
  box->height /= scale;

  return box->width > 0.0 && box->height > 0.0;
}

static void
get_frame_matrix (const GimpFaceFrame *frame,
                  cairo_matrix_t      *matrix)
{
  cairo_matrix_init (matrix,
                     frame->right[0], frame->right[1],
                     frame->down[0],  frame->down[1],
                     frame->x, frame->y);
}

void
gimp_face_place_to_matrix (const GimpFace      *face,
                           GimpFaceEffect       effect,
                           const GimpFacePlace *place,
                           cairo_matrix_t      *matrix)
{
  Head head;

  head_init (&head, face, NULL, NULL);
  get_frame_matrix (&head.frame, matrix);
  apply_place (matrix, get_anchor (&head, effect), place);
}

/*  Only what a place can be: moved, turned and resized, and not too far  */
void
gimp_face_place_from_matrix (const GimpFace       *face,
                             GimpFaceEffect        effect,
                             const cairo_matrix_t *matrix,
                             GimpFacePlace        *place)
{
  Head           head;
  cairo_matrix_t m;
  Point          anchor;
  gdouble        x, y;

  head_init (&head, face, NULL, NULL);
  get_frame_matrix (&head.frame, &m);
  cairo_matrix_invert (&m);
  cairo_matrix_multiply (&m, matrix, &m);

  anchor = get_anchor (&head, effect);
  x      = anchor.x;
  y      = anchor.y;
  cairo_matrix_transform_point (&m, &x, &y);

  place->x    = CLAMP (x - anchor.x, - GIMP_FACE_PLACE_MAX_DISTANCE,
                       GIMP_FACE_PLACE_MAX_DISTANCE);
  place->y    = CLAMP (y - anchor.y, - GIMP_FACE_PLACE_MAX_DISTANCE,
                       GIMP_FACE_PLACE_MAX_DISTANCE);
  place->turn = atan2 (m.yx, m.xx);
  place->size = CLAMP (0.5 * log2 (MAX (fabs (m.xx * m.yy - m.xy * m.yx), 1e-6)),
                       - GIMP_FACE_PLACE_MAX_SIZE, GIMP_FACE_PLACE_MAX_SIZE);
}

void
gimp_face_gaze_clamp (GimpFacePlace *gaze)
{
  gdouble side    = gaze->x;
  gdouble up_down = gaze->y;

  eye_clamp_gaze (&side, &up_down);

  gaze->x    = side;
  gaze->y    = up_down;
  gaze->turn = 0.0f;
  gaze->size = 0.0f;
}

gboolean
gimp_face_get_gaze (const GimpFace *face,
                    gint            eye,
                    const gfloat   *src,
                    gint            x,
                    gint            y,
                    gint            width,
                    gint            height,
                    GimpFacePlace  *gaze)
{
  Eye     e;
  gdouble side, up_down;

  if (! eye_init (&e, face, eye, src, x, y, width, height))
    return FALSE;

  eye_get_gaze (&e, &side, &up_down);

  eye_clamp_gaze (&side, &up_down);

  gaze->x    = side;
  gaze->y    = up_down;
  gaze->turn = 0.0f;
  gaze->size = 0.0f;

  return TRUE;
}

/**
 * gimp_face_effects_get_area:
 * @face: a face
 * @amounts: (nullable): how much there is of each #GimpFaceEffect
 * @places: (nullable): where the user has put them
 * @area: (out): what the effects can change, and what they have to see. May be
 *        partly outside of the photo
 **/
void
gimp_face_effects_get_area (const GimpFace        *face,
                            const gfloat          *amounts,
                            const GimpFacePlace   *places,
                            cairo_rectangle_int_t *area)
{
  GimpFaceFrame frame;
  gdouble       cx, cy, r;
  gdouble       reach = 4.0;
  gint          e;

  gimp_face_get_frame (face, &frame);

  /*  the eyes alone need much less, so they stay sharp while they move  */
  for (e = 0; amounts && e < GIMP_FACE_N_EFFECTS &&
       (amounts[e] == 0.0f ||
        e == GIMP_FACE_GAZE_LEFT || e == GIMP_FACE_GAZE_RIGHT); e++);

  if (amounts && e == GIMP_FACE_N_EFFECTS &&
      (amounts[GIMP_FACE_GAZE_LEFT]  != 0.0f ||
       amounts[GIMP_FACE_GAZE_RIGHT] != 0.0f))
    reach = 1.35;

  cx = frame.x - 0.1 * frame.down[0];
  cy = frame.y - 0.1 * frame.down[1];

  /*  what was moved away or made larger must not be cut off  */
  for (e = 0; amounts && places && e < GIMP_FACE_N_EFFECTS; e++)
    if (amounts[e] > 0.0f && gimp_face_effect_has_place (e))
      {
        const GimpFacePlace *place = &places[e];

        if (place->x != 0.0f || place->y != 0.0f ||
            place->turn != 0.0f || place->size != 0.0f)
          reach = MAX (reach, (hypot (place->x, place->y) + 1.6 +
                               2.6 * pow (2.0, place->size)));
      }

  r = frame.size * reach;

  area->x      = (gint) floor (cx - r);
  area->y      = (gint) floor (cy - r);
  area->width  = (gint) ceil (2.0 * r);
  area->height = (gint) ceil (2.0 * r);
}

/**
 * gimp_face_effects_render:
 * @face:    the face
 * @amounts: how much there is of each #GimpFaceEffect
 * @places:  (nullable): where the user has put them
 * @src:     the photo, "R'G'B'A float"
 * @dest:    (out): what to put over the photo, transparent where nothing
 *           changed. Not @src
 * @x:       where @src starts, in the coordinates of @face
 * @y:       where @src starts, in the coordinates of @face
 * @width:   of @src and @dest
 * @height:  of @src and @dest
 **/
void
gimp_face_effects_render (const GimpFace *face,
                          const gfloat   *amounts,
                          const GimpFacePlace *places,
                          const gfloat   *src,
                          gfloat         *dest,
                          gint            x,
                          gint            y,
                          gint            width,
                          gint            height)
{
  Head             head;
  gfloat          *photo;
  cairo_surface_t *surface;
  cairo_t         *cr;
  cairo_matrix_t   matrix;
  const guchar    *drawn;
  guchar          *touched;
  gint             stride;
  Part             parts[MAX_THREADS];
  GThread         *threads[MAX_THREADS];
  gint             n_parts;
  gint             row, column, i, c;
  gsize            n    = (gsize) width * height;
  gboolean         wear = FALSE;
  gfloat           skin[3] = { 0.0f, };
  Emotion          emotion;
  gboolean         feels;

  head_init (&head, face, amounts, places);

  for (i = GIMP_FACE_ANIME; i < GIMP_FACE_GAZE_LEFT; i++)
    wear |= amounts[i] > 0.0f;

  /*  what it wears is reshaped together with the face  */
  photo   = g_new (gfloat, n * 4);
  touched = g_new0 (guchar, n);
  memcpy (photo, src, n * 4 * sizeof (gfloat));

  /*  the eyes first, so that all others go on with them  */
  for (i = 0; i < 2; i++)
    if (amounts[GIMP_FACE_GAZE_LEFT + i] > 0.0f)
      {
        const GimpFacePlace *to = places ? &places[GIMP_FACE_GAZE_LEFT + i] : NULL;
        Eye                  eye;

        if (eye_init (&eye, face, i, src, x, y, width, height))
          eye_turn (&eye, to ? to->x : 0.0, to ? to->y : 0.0,
                    amounts[GIMP_FACE_GAZE_LEFT + i],
                    photo, touched, width, height);
      }

  if (wear)
    {
      surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
      cr      = cairo_create (surface);

      cairo_matrix_init (&matrix,
                         head.frame.right[0], head.frame.right[1],
                         head.frame.down[0],  head.frame.down[1],
                         head.frame.x - x, head.frame.y - y);
      cairo_transform (cr, &matrix);

      draw_beard (cr, &head, face);
      draw_wear  (cr, &head, face);

      cairo_destroy (cr);
      cairo_surface_flush (surface);

      drawn  = cairo_image_surface_get_data (surface);
      stride = cairo_image_surface_get_stride (surface);

      if (drawn)
        for (row = 0; row < height; row++)
          for (column = 0; column < width; column++)
            {
              guint32  value = ((const guint32 *) (drawn + (gsize) row * stride))[column];
              gfloat   alpha = (value >> 24) / 255.0f;
              gfloat  *p     = photo + 4 * ((gsize) row * width + column);

              if (alpha <= 0.0f)
                continue;

              touched[(gsize) row * width + column] = TRUE;

              for (c = 0; c < 3; c++)
                p[c] = ((value >> (16 - 8 * c)) & 0xff) / 255.0f +
                       p[c] * (1.0f - alpha);
              p[3] = alpha + p[3] * (1.0f - alpha);
            }

      cairo_surface_destroy (surface);
    }

  if (amounts[GIMP_FACE_CUTOUT] > 0.0f)
    cutout_skin (&head, photo, x, y, width, height, skin);

  feels = emotion_init (&emotion, &head, face);
  if (feels)
    {
      /*  the mouth is as red inside as the lips are, but there is no light  */
      Point   at = { head.mouth.x, head.lower.y + 0.05 };
      gfloat  lip[4];
      gdouble fx = head.frame.x + at.x * head.frame.right[0] + at.y * head.frame.down[0];
      gdouble fy = head.frame.y + at.x * head.frame.right[1] + at.y * head.frame.down[1];

      sample (photo, width, height, fx - x - 0.5, fy - y - 0.5, lip);
      for (c = 0; c < 3; c++)
        emotion.lip[c] = lip[c];
    }

  /*  large photos have millions of pixels  */
  n_parts = CLAMP ((gint) g_get_num_processors (), 1, MAX_THREADS);
  if (n < 256 * 256)
    n_parts = 1;

  for (i = 0; i < n_parts; i++)
    {
      Part part = { &head, photo, src, dest, touched, x, y, width, height,
                    (gint) ((gint64) height * i / n_parts),
                    (gint) ((gint64) height * (i + 1) / n_parts),
                    skin, feels ? &emotion : NULL };

      parts[i] = part;

      if (i > 0)
        threads[i] = g_thread_new ("face-effects", render_rows, &parts[i]);
    }

  render_rows (&parts[0]);

  for (i = 1; i < n_parts; i++)
    g_thread_join (threads[i]);

  emotion_clear (&emotion);
  g_free (touched);
  g_free (photo);
}
