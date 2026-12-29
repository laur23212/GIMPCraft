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

/* gimpimage-best-face.c — Takes a better face from another shot.
 *
 * exports: see gimpimage-best-face.h
 * used_by: see gimpimage-best-face.h
 * rules:   see gimpimage-best-face.h, about photos of the same moment
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <gexiv2/gexiv2.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpfacefinder.h"
#include "gimpheadswap.h"
#include "gimpimage.h"
#include "gimpimage-auto-edit.h"
#include "gimpimage-best-face.h"
#include "gimpimage-faces.h"
#include "gimpimage-metadata.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayer-new.h"

#include "gimp-intl.h"


#define SCENE_SIZE   48     /*  of the photos, to compare them roughly   */
#define SCENE_LEVELS 3      /*  each one is twice as large               */
#define SCENE_LIKE   0.55   /*  how alike the edges have to be, 1 is the same  */
#define TURNED_MOST  0.06   /*  the same head position is about 0.01, looking
                             *  into the camera and beside it 0.11          */
#define SEEN_FROM    0.10   /*  GimpHeadSwap->worst: an edge may be seen      */
#define BROKEN_FROM  0.20   /*  and here it would surely look cut out         */
#define MOST_HEADS   40     /*  for each face, they need much more memory     */
#define N_COLORS     9      /*  steps of light, red and blue in clothes       */
#define SAME_MINUTES 3      /*  between two photos of the same moment         */
#define SAME_CLOTHES 0.60   /*  how alike the colors have to be, 1 is the same */
#define WALL_SIZE    1024   /*  of the photos, to line them up                */
#define HEAD_SIZE    220    /*  of a head, to find the cut                    */
#define SEAM_SIZE    72     /*  of the face, to match its light          */


typedef struct
{
  gfloat *edges;      /*  how strong they are, 0 where nothing is known  */
  gfloat *known;      /*  1, and 0 in faces                              */
  gint    width;
  gint    height;
} Scene;

/*  Around the middle of both  */
typedef struct
{
  gdouble scale;
  gdouble angle;      /*  radians                */
  gdouble x;          /*  parts of the longer side  */
  gdouble y;
} Match;


/*  A face in another shot  */
typedef struct
{
  GeglBuffer *shot;      /*  only the place around the face  */
  GimpFace   face;
  gdouble    eyes_open;
  gdouble    turned;     /*  see fit_faces()  */
  GimpHeadSwap *swap;    /*  only if it is turned: how to take the head  */
  GimpLayer *layer;      /*  made when it is needed  */
} Choice;

struct _GimpBestFaces
{
  GimpImage  *image;
  GeglBuffer *photo;
  GArray     *faces;
  GimpHeadImage small;     /*  the photo, for the wall. Made when needed  */
  gfloat     *small_wall;  /*  1 where nobody is                          */
  GArray     *left_out;    /*  for each face, how many shots              */
  GPtrArray  *choices;   /*  a GArray of Choice for each face  */
};


/*  around the face, see the face mesh of MediaPipe  */
static const gint oval[] =
{
   10, 338, 297, 332, 284, 251, 389, 356, 454, 323, 361, 288,
  397, 365, 379, 378, 400, 377, 152, 148, 176, 149, 150, 136,
  172,  58, 132,  93, 234, 127, 162,  21,  54, 103,  67, 109
};

/*  what does not move when someone smiles or blinks  */
static const gint firm[] =
{
  168, 6, 197, 195, 33, 263, 133, 362, 127, 356, 234, 454, 10, 109, 338,
  54, 284, 162, 389, 93, 323
};


/*  private functions  */

static void
choice_clear (Choice *choice)
{
  g_clear_object (&choice->shot);
  g_clear_pointer (&choice->swap, g_free);
  g_clear_object (&choice->layer);
}

/*  Those that change the photo the least come first  */
static gint
choice_compare (gconstpointer a,
                gconstpointer b)
{
  const Choice *first  = a;
  const Choice *second = b;

  /*  then the whole heads, and at the end those with an edge  */
  gint          a_edge = first->swap  && first->swap->worst  >= SEEN_FROM;
  gint          b_edge = second->swap && second->swap->worst >= SEEN_FROM;

  if (a_edge != b_edge)
    return a_edge - b_edge;

  return ((first->turned > second->turned) - (first->turned < second->turned));
}

/*  Many whole photos would need many GB. The copy has the coordinates of @shot  */
static GeglBuffer *
copy_place (GeglBuffer     *shot,
            const GimpFace *face,
            gboolean        whole_head)
{
  GeglRectangle  area;
  GeglBuffer    *place;
  gdouble        x1 = G_MAXDOUBLE,  y1 = G_MAXDOUBLE;
  gdouble        x2 = -G_MAXDOUBLE, y2 = -G_MAXDOUBLE;
  gdouble        margin;
  gint           i;

  for (i = 0; i < GIMP_FACE_N_POINTS; i++)
    {
      x1 = MIN (x1, face->points[i][0]);
      x2 = MAX (x2, face->points[i][0]);
      y1 = MIN (y1, face->points[i][1]);
      y2 = MAX (y2, face->points[i][1]);
    }

  /*  enough for the soft edge, and for the small picture in the menu. Or for
   *  the hair, the shoulders and the wall around them
   */
  margin = (whole_head ? 1.7 : 0.4) * MAX (x2 - x1, y2 - y1) + 8.0;

  area.x      = floor (x1 - margin);
  area.y      = floor (y1 - margin);
  area.width  = ceil (x2 + margin) - area.x;
  area.height = ceil (y2 + margin) - area.y;

  if (! gegl_rectangle_intersect (&area, &area, gegl_buffer_get_extent (shot)))
    return g_object_ref (shot);

  place = gegl_buffer_new (&area, gegl_buffer_get_format (shot));
  gegl_buffer_copy (shot, &area, GEGL_ABYSS_NONE, place, &area);

  return place;
}

static void
get_middle (const GimpFace *face,
            gdouble        *x,
            gdouble        *y,
            gdouble        *size)
{
  GimpFaceFrame frame;

  gimp_face_get_frame (face, &frame);

  *x    = frame.x;
  *y    = frame.y;
  *size = frame.size;
}

/*  The edges of a photo, without the faces: these are what has changed  */
static void
scene_init (Scene        *scene,
            GeglBuffer   *photo,
            const GArray *faces,
            gint          size)
{
  gint     full_width  = gegl_buffer_get_width  (photo);
  gint     full_height = gegl_buffer_get_height (photo);
  gdouble  scale       = (gdouble) size / MAX (full_width, full_height);
  gfloat  *light;
  gint     x, y, i;

  scene->width  = MAX (8, (gint) (full_width  * scale));
  scene->height = MAX (8, (gint) (full_height * scale));
  scene->edges  = g_new0 (gfloat, scene->width * scene->height * 2);
  scene->known  = g_new  (gfloat, scene->width * scene->height);
  light         = g_new  (gfloat, scene->width * scene->height);

  gegl_buffer_get (photo, GEGL_RECTANGLE (0, 0, scene->width, scene->height),
                   scale, babl_format ("Y' float"), light,
                   GEGL_AUTO_ROWSTRIDE,
                   GEGL_ABYSS_CLAMP | GEGL_BUFFER_FILTER_BOX);

  /*  a little blurry: nobody stands as still as a wall  */
  for (i = 0; i < 2; i++)
    {
      gint step = i ? scene->width : 1;

      for (y = i; y < scene->height - i; y++)
        {
          gfloat last = light[y * scene->width];

          for (x = 1 - i; x < scene->width - 1 + i; x++)
            {
              gfloat *p   = light + y * scene->width + x;
              gfloat  old = *p;

              if (step == 1)
                {
                  *p   = (last + 2.0f * old + p[1]) / 4.0f;
                  last = old;
                }
              else
                {
                  *p = (p[-step] + 2.0f * old + p[step]) / 4.0f;
                }
            }
        }
    }

  for (y = 0; y < scene->height; y++)
    for (x = 0; x < scene->width; x++)
      {
        const gfloat *p = light + y * scene->width + x;
        gfloat       *e = scene->edges + 2 * (y * scene->width + x);

        scene->known[y * scene->width + x] = 1.0f;

        if (x > 0 && y > 0 && x < scene->width - 1 && y < scene->height - 1)
          {
            e[0] = p[1]            - p[-1];
            e[1] = p[scene->width] - p[- scene->width];
          }

        for (i = 0; faces && i < faces->len; i++)
          {
            gdouble cx, cy, s;

            get_middle (&g_array_index (faces, GimpFace, i), &cx, &cy, &s);

            if (hypot (x / scale - cx, (y / scale - cy - 0.4 * s) * 0.8) < 1.7 * s)
              scene->known[y * scene->width + x] = 0.0f;
          }
      }

  g_free (light);
}

static void
scene_clear (Scene *scene)
{
  g_free (scene->edges);
  g_free (scene->known);
}

/*  From -1 to 1. Directions count too, so light can change but not things  */
static gdouble
scene_compare (const Scene *a,
               const Scene *b,
               const Match *match)
{
  gint    size = MAX (a->width, a->height);
  gfloat  c    = match->scale * cos (match->angle);
  gfloat  s    = match->scale * sin (match->angle);
  gfloat  mx   = b->width  / 2.0 + match->x * size;
  gfloat  my   = b->height / 2.0 + match->y * size;
  gdouble ab   = 0.0;
  gdouble aa   = 0.0;
  gdouble bb   = 0.0;
  gint    n    = 0;
  gint    x, y;

  for (y = 0; y < a->height; y++)
    for (x = 0; x < a->width; x++)
      {
        gfloat        px = x - a->width  / 2.0f;
        gfloat        py = y - a->height / 2.0f;
        gfloat        bx = c * px - s * py + mx;
        gfloat        by = s * px + c * py + my;
        gint          x0 = floorf (bx);
        gint          y0 = floorf (by);
        const gfloat *p  = a->edges + 2 * (y * a->width + x);
        gfloat        q[2];
        gint          i;

        if (! a->known[y * a->width + x] ||
            x0 < 0 || y0 < 0 || x0 >= b->width - 1 || y0 >= b->height - 1 ||
            ! b->known[y0 * b->width + x0])
          continue;

        bx -= x0;
        by -= y0;

        for (i = 0; i < 2; i++)
          {
            const gfloat *e = b->edges + 2 * (y0 * b->width + x0) + i;

            q[i] = ((e[0] * (1.0f - bx) + e[2] * bx) * (1.0f - by) +
                    (e[2 * b->width] * (1.0f - bx) + e[2 * b->width + 2] * bx) * by);
          }

        ab += p[0] * q[0] + p[1] * q[1];
        aa += p[0] * p[0] + p[1] * p[1];
        bb += q[0] * q[0] + q[1] * q[1];
        n++;
      }

  /*  too little in common, or nothing to see but an empty wall  */
  if (n < a->width * a->height / 4 || aa / n < 1e-4 || bb / n < 1e-4)
    return -1.0;

  return ab / sqrt (aa * bb);
}

/*  What of the other photo belongs to the point: @m is from this photo to it  */
static inline void
to_other (const gdouble *m,
          gdouble        x,
          gdouble        y,
          gdouble       *ox,
          gdouble       *oy)
{
  gdouble other_x = m[0] * x + m[1] * y + m[2];

  *oy = m[3] * x + m[4] * y + m[5];
  *ox = other_x;
}

/*  The best fit of the firm points, with turning, size and position only: with
 *  more than that the face gets another shape, and is not this person any more.
 *  @turned is how much of the difference is left, as a part of the size of the
 *  face. It is large when the head is turned another way.
 */
static gboolean
fit_faces (const GimpFace *from,
           const GimpFace *to,
           gdouble        *m,
           gdouble        *turned)
{
  gdouble fx = 0.0, fy = 0.0, tx = 0.0, ty = 0.0;
  gdouble a  = 0.0, b  = 0.0, square = 0.0, rest = 0.0;
  gdouble x, y, size;
  gint    n  = G_N_ELEMENTS (firm);
  gint    i;

  for (i = 0; i < n; i++)
    {
      fx += from->points[firm[i]][0] / n;
      fy += from->points[firm[i]][1] / n;
      tx += to->points[firm[i]][0] / n;
      ty += to->points[firm[i]][1] / n;
    }

  for (i = 0; i < n; i++)
    {
      gdouble px = from->points[firm[i]][0] - fx;
      gdouble py = from->points[firm[i]][1] - fy;
      gdouble qx = to->points[firm[i]][0] - tx;
      gdouble qy = to->points[firm[i]][1] - ty;

      a      += px * qx + py * qy;
      b      += px * qy - py * qx;
      square += px * px + py * py;
    }

  if (square < 1e-6 || hypot (a, b) < 1e-6)
    return FALSE;

  a /= square;
  b /= square;

  m[0] = a;
  m[1] = -b;
  m[2] = tx - a * fx + b * fy;
  m[3] = b;
  m[4] = a;
  m[5] = ty - b * fx - a * fy;

  for (i = 0; i < n; i++)
    {
      to_other (m, from->points[firm[i]][0], from->points[firm[i]][1], &x, &y);
      rest += (SQR (x - to->points[firm[i]][0]) +
               SQR (y - to->points[firm[i]][1])) / n;
    }

  get_middle (to, &x, &y, &size);
  *turned = sqrt (rest) / size;

  return TRUE;
}

/*  0 outside of the face, 1 in it, soft in between. @width of it in pixels  */
static gfloat *
draw_mask (const GimpFace      *face,
           const GeglRectangle *area,
           gdouble              soft)
{
  cairo_surface_t *surface;
  cairo_t         *cr;
  gfloat          *mask = g_new (gfloat, (gsize) area->width * area->height);
  gfloat          *row;
  gdouble          cx, cy, size;
  gint             radius;
  gint             x, y, i, pass;

  get_middle (face, &cx, &cy, &size);
  cy += 0.35 * size;

  surface = cairo_image_surface_create (CAIRO_FORMAT_A8, area->width, area->height);
  cr      = cairo_create (surface);
  cairo_translate (cr, - area->x, - area->y);

  /*  smaller, because the soft edge goes to both sides  */
  for (i = 0; i < G_N_ELEMENTS (oval); i++)
    {
      gdouble px   = face->points[oval[i]][0];
      gdouble py   = face->points[oval[i]][1];
      gdouble d    = MAX (1.0, hypot (px - cx, py - cy));
      gdouble part = MAX (0.3, (d - 0.9 * soft) / d);

      cairo_line_to (cr, cx + (px - cx) * part, cy + (py - cy) * part);
    }
  cairo_close_path (cr);
  cairo_fill (cr);
  cairo_destroy (cr);
  cairo_surface_flush (surface);

  for (y = 0; y < area->height; y++)
    for (x = 0; x < area->width; x++)
      mask[(gsize) y * area->width + x] =
        cairo_image_surface_get_data (surface)[y * cairo_image_surface_get_stride (surface) + x] / 255.0f;

  cairo_surface_destroy (surface);

  /*  three times the mean is nearly a gaussian blur  */
  radius = MAX (1, (gint) (soft / 3.0));
  row    = g_new (gfloat, MAX (area->width, area->height));

  for (pass = 0; pass < 6; pass++)
    {
      gboolean across = pass % 2;
      gint     n      = across ? area->width  : area->height;
      gint     m      = across ? area->height : area->width;
      gint     step   = across ? 1 : area->width;

      for (i = 0; i < m; i++)
        {
          gfloat *line = mask + (across ? (gsize) i * area->width : i);
          gdouble sum  = 0.0;

          for (x = -radius; x < n; x++)
            {
              if (x + radius < n)
                sum += line[(gsize) (x + radius) * step];
              if (x - radius - 1 >= 0)
                sum -= row[x - radius - 1];
              if (x >= 0)
                {
                  /*  the old value is needed again  */
                  row[x]                 = line[(gsize) x * step];
                  line[(gsize) x * step] = sum / (2 * radius + 1);
                }
            }
        }
    }

  g_free (row);

  return mask;
}

/*  The light and the color of the skin around the face, continued through it:
 *  the seam can't be seen, and the light is the one of this photo. Known where
 *  the mask is thin, smooth everywhere else.
 */
static void
match_light (gfloat       *face,
             const gfloat *photo,
             const gfloat *mask,
             gint          width,
             gint          height)
{
  gint    factor = MAX (1, (MAX (width, height) + SEAM_SIZE - 1) / SEAM_SIZE);
  gint    w      = (width  + factor - 1) / factor;
  gint    h      = (height + factor - 1) / factor;
  gfloat *change = g_new0 (gfloat, w * h * 3);
  gfloat *weight = g_new0 (gfloat, w * h);
  gdouble mean[3] = { 0.0, };
  gdouble total   = 0.0;
  gint    x, y, c, i;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gsize  n    = (gsize) y * width + x;
        gint   cell = y / factor * w + x / factor;
        gfloat m    = mask[n];
        gfloat seam;

        /*  the ring where both can be seen  */
        if (m < 0.02f || m > 0.6f)
          continue;

        seam = 1.0f - fabsf (m - 0.25f);

        for (c = 0; c < 3; c++)
          seam *= 1.0f - MIN (0.95f, 2.5f * fabsf (photo[4 * n + c] - face[4 * n + c]));

        weight[cell] += seam;
        for (c = 0; c < 3; c++)
          change[3 * cell + c] += seam * (photo[4 * n + c] - face[4 * n + c]);
      }

  for (i = 0; i < w * h; i++)
    if (weight[i] > 0.0f)
      {
        total += weight[i];
        for (c = 0; c < 3; c++)
          mean[c] += change[3 * i + c];
      }

  if (total > 0.0)
    {
      for (c = 0; c < 3; c++)
        mean[c] /= total;

      for (i = 0; i < w * h; i++)
        for (c = 0; c < 3; c++)
          if (weight[i] <= 0.0f)
            change[3 * i + c] = mean[c];
          else
            change[3 * i + c] = CLAMP (change[3 * i + c] / weight[i],
                                       mean[c] - 0.15, mean[c] + 0.15);

      /*  Each cell becomes the mean of its neighbors. The known ones too, but
       *  they are pulled back: hair in the seam does not make stripes
       */
      {
        gfloat *known = g_memdup2 (change, w * h * 3 * sizeof (gfloat));

        for (i = 0; i < 700; i++)
          for (y = 0; y < h; y++)
            for (x = (y + i) % 2; x < w; x += 2)
              {
                gint   n    = y * w + x;
                gint   l    = x > 0     ? n - 1 : n;
                gint   r    = x < w - 1 ? n + 1 : n;
                gint   u    = y > 0     ? n - w : n;
                gint   d    = y < h - 1 ? n + w : n;
                gfloat pull = weight[n] > 0.0f ? 0.35f : 0.0f;

                for (c = 0; c < 3; c++)
                  change[3 * n + c] =
                    ((change[3 * l + c] + change[3 * r + c] +
                      change[3 * u + c] + change[3 * d + c]) / 4.0f * (1.0f - pull) +
                     known[3 * n + c] * pull);
              }

        g_free (known);
      }

      for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
          {
            gfloat  sx = CLAMP ((x + 0.5f) / factor - 0.5f, 0.0f, w - 1.0f);
            gfloat  sy = CLAMP ((y + 0.5f) / factor - 0.5f, 0.0f, h - 1.0f);
            gint    x0 = sx;
            gint    y0 = sy;
            gint    x1 = MIN (x0 + 1, w - 1);
            gint    y1 = MIN (y0 + 1, h - 1);
            gfloat *p  = face + 4 * ((gsize) y * width + x);

            sx -= x0;
            sy -= y0;

            for (c = 0; c < 3; c++)
              p[c] += ((change[3 * (y0 * w + x0) + c] * (1.0f - sx) +
                        change[3 * (y0 * w + x1) + c] * sx) * (1.0f - sy) +
                       (change[3 * (y1 * w + x0) + c] * (1.0f - sx) +
                        change[3 * (y1 * w + x1) + c] * sx) * sy);
          }
    }

  g_free (change);
  g_free (weight);
}

static GimpLayer *
make_layer (GimpImage      *image,
            GeglBuffer     *photo,
            const GimpFace *face,
            GeglBuffer     *other,
            const GimpFace *other_face)
{
  const Babl    *format = babl_format ("R'G'B'A float");
  GeglRectangle  canvas = *gegl_buffer_get_extent (photo);
  GeglRectangle  area;
  GeglSampler   *sampler;
  GimpLayer     *layer;
  gfloat        *pixels;
  gfloat        *old;
  gfloat        *mask;
  gdouble        m[6];
  gdouble        cx, cy, size, soft, turned;
  gdouble        x1 = G_MAXDOUBLE, y1 = G_MAXDOUBLE;
  gdouble        x2 = -G_MAXDOUBLE, y2 = -G_MAXDOUBLE;
  gint           x, y, i;

  if (! fit_faces (face, other_face, m, &turned))
    return NULL;

  get_middle (face, &cx, &cy, &size);
  soft = 0.22 * size;

  for (i = 0; i < G_N_ELEMENTS (oval); i++)
    {
      x1 = MIN (x1, face->points[oval[i]][0]);
      y1 = MIN (y1, face->points[oval[i]][1]);
      x2 = MAX (x2, face->points[oval[i]][0]);
      y2 = MAX (y2, face->points[oval[i]][1]);
    }

  area.x      = floor (x1 - soft);
  area.y      = floor (y1 - soft);
  area.width  = ceil (x2 + soft) - area.x;
  area.height = ceil (y2 + soft) - area.y;

  if (! gegl_rectangle_intersect (&area, &area, &canvas) ||
      area.width < 8 || area.height < 8)
    return NULL;

  pixels = g_new (gfloat, (gsize) area.width * area.height * 4);
  old    = g_new (gfloat, (gsize) area.width * area.height * 4);
  mask   = draw_mask (face, &area, soft);

  gegl_buffer_get (photo, &area, 1.0, format, old,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  sampler = gegl_buffer_sampler_new (other, format, GEGL_SAMPLER_NOHALO);

  for (y = 0; y < area.height; y++)
    for (x = 0; x < area.width; x++)
      {
        GeglBufferMatrix2 scale = { { { m[0], m[1] }, { m[3], m[4] } } };
        gsize             n     = (gsize) y * area.width + x;
        gdouble           ox, oy;

        if (mask[n] <= 0.002f)
          {
            memcpy (pixels + 4 * n, old + 4 * n, 4 * sizeof (gfloat));
            continue;
          }

        to_other (m, area.x + x + 0.5, area.y + y + 0.5, &ox, &oy);
        gegl_sampler_get (sampler, ox, oy, &scale, pixels + 4 * n,
                          GEGL_ABYSS_CLAMP);
      }

  g_object_unref (sampler);

  match_light (pixels, old, mask, area.width, area.height);

  for (i = 0; i < area.width * area.height; i++)
    {
      gint c;

      for (c = 0; c < 3; c++)
        pixels[4 * i + c] = CLAMP (pixels[4 * i + c], 0.0f, 1.0f);

      pixels[4 * i + 3] = mask[i] <= 0.002f ? 0.0f : mask[i] * old[4 * i + 3];
    }

  layer = gimp_layer_new (image, area.width, area.height,
                          gimp_image_get_layer_format (image, TRUE),
                          _("Better face"), GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));
  gimp_item_set_offset (GIMP_ITEM (layer), area.x, area.y);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_BETTER_FACE);
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, area.width, area.height), 0,
                   format, pixels, GEGL_AUTO_ROWSTRIDE);

  g_free (mask);
  g_free (old);
  g_free (pixels);

  return layer;
}


/*  Of too many whole heads, the one with the most closed eyes goes  */
static void
leave_out_heads (GArray *choices)
{
  gint n_heads = 0;
  gint worst   = -1;
  gint i;

  for (i = 0; i < choices->len; i++)
    {
      const Choice *choice = &g_array_index (choices, Choice, i);

      if (choice->turned <= TURNED_MOST)
        continue;

      n_heads++;

      if (worst < 0 ||
          choice->eyes_open <= g_array_index (choices, Choice, worst).eyes_open)
        worst = i;
    }

  if (n_heads > MOST_HEADS)
    g_array_remove_index (choices, worst);
}

/*  A part of @buffer, @scale times as large. @area is in pixels of the result  */
static GimpHeadImage
get_small (GeglBuffer          *buffer,
           const GeglRectangle *area,
           gdouble              scale)
{
  GimpHeadImage small = { NULL, area->width, area->height };

  small.data = g_new (gfloat, (gsize) area->width * area->height * 3);
  gegl_buffer_get (buffer, area, scale, babl_format ("R'G'B' float"),
                   small.data, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  return small;
}

static GimpHeadImage
get_small_photo (GeglBuffer *buffer,
                 gdouble    *scale)
{
  gint width  = gegl_buffer_get_width  (buffer);
  gint height = gegl_buffer_get_height (buffer);

  *scale = MIN (1.0, (gdouble) WALL_SIZE / MAX (width, height));

  return get_small (buffer,
                    GEGL_RECTANGLE (0, 0,
                                    MAX (1, floor (width  * *scale)),
                                    MAX (1, floor (height * *scale))),
                    *scale);
}

static void
get_outline (const GimpFace *face,
             gdouble       (*points)[2])
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (oval); i++)
    {
      points[i][0] = face->points[oval[i]][0];
      points[i][1] = face->points[oval[i]][1];
    }
}

/*  Of all but one  */
static GArray *
get_outlines (GArray         *faces,
              const GimpFace *without)
{
  GArray *outlines = g_array_new (FALSE, FALSE, 2 * sizeof (gdouble));
  gint    i;

  for (i = 0; i < faces->len; i++)
    {
      const GimpFace *face = &g_array_index (faces, GimpFace, i);
      gdouble         points[G_N_ELEMENTS (oval)][2];

      if (face == without)
        continue;

      get_outline (face, points);
      g_array_append_vals (outlines, points, G_N_ELEMENTS (oval));
    }

  return outlines;
}

/*  @m is roughly right, @wall is exact. Returns TRUE if it surely is the same
 *  wall
 */
static gboolean
align_walls (GimpBestFaces *faces,
             GeglBuffer    *shot,
             const gdouble *m,
             gboolean       wide,
             gdouble       *wall)
{
  GimpHeadImage small;
  gboolean      same_place;
  gdouble       photo_scale, shot_scale;
  gint          i, x, y;

  photo_scale = MIN (1.0, ((gdouble) WALL_SIZE /
                           MAX (gegl_buffer_get_width  (faces->photo),
                                gegl_buffer_get_height (faces->photo))));

  if (! faces->small.data)
    {
      faces->small      = get_small_photo (faces->photo, &photo_scale);
      faces->small_wall = g_new (gfloat, ((gsize) faces->small.width *
                                          faces->small.height));

      for (i = 0; i < faces->small.width * faces->small.height; i++)
        faces->small_wall[i] = 1.0f;

      for (i = 0; i < faces->faces->len; i++)
        {
          gdouble cx, cy, size;

          get_middle (&g_array_index (faces->faces, GimpFace, i), &cx, &cy, &size);
          cx   *= photo_scale;
          cy   *= photo_scale;
          size *= photo_scale;

          /*  the head with its hair, and everything below the shoulders  */
          for (y = 0; y < faces->small.height; y++)
            for (x = 0; x < faces->small.width; x++)
              {
                gdouble dx = (x - cx) / size;
                gdouble dy = (y - cy) / size;

                if (hypot (dx, dy - 0.3) < 2.3 || (dy > 1.8 && fabs (dx) < 3.5))
                  faces->small_wall[(gsize) y * faces->small.width + x] = 0.0f;
              }
        }
    }

  small = get_small_photo (shot, &shot_scale);

  for (i = 0; i < 6; i++)
    wall[i] = m[i] * (i % 3 == 2 ? shot_scale : shot_scale / photo_scale);

  gimp_head_align (&faces->small, &small, faces->small_wall, wide, wall,
                   &same_place);

  for (i = 0; i < 6; i++)
    wall[i] *= i % 3 == 2 ? 1.0 / shot_scale : photo_scale / shot_scale;

  g_free (small.data);

  return same_place;
}

/*  When the photo was taken, in seconds. 0 if it does not say  */
static gint64
get_time (GimpMetadata *metadata)
{
  gchar  *text;
  gint    year, month, day, hour, minute, second;
  gint64  result = 0;

  if (! metadata)
    return 0;

  text = gexiv2_metadata_try_get_tag_string (GEXIV2_METADATA (metadata),
                                             "Exif.Photo.DateTimeOriginal",
                                             NULL);

  if (text && sscanf (text, "%d:%d:%d %d:%d:%d",
                      &year, &month, &day, &hour, &minute, &second) == 6)
    {
      GDateTime *time = g_date_time_new_utc (year, month, day,
                                             hour, minute, second);

      if (time)
        {
          result = g_date_time_to_unix (time);
          g_date_time_unref (time);
        }
    }

  g_free (text);

  return result;
}

/*  What colors are below a face. Returns FALSE if too little of it is seen  */
static gboolean
get_clothes (GeglBuffer     *buffer,
             const GimpFace *face,
             const gdouble  *gain,
             gdouble        *colors)
{
  const GeglRectangle *canvas = gegl_buffer_get_extent (buffer);
  const gint           n      = 48;
  GimpHeadImage        small;
  GeglRectangle        area;
  gdouble              x, y, size, scale;
  gdouble              total = 0.0;
  gint                 i, k, c;

  get_middle (face, &x, &y, &size);

  scale       = n / (4.0 * size);
  area.x      = floor ((x - 2.0 * size) * scale);
  area.y      = floor ((y + 2.3 * size) * scale);
  area.width  = n;
  area.height = n / 2;

  if (! gegl_rectangle_intersect (&area, &area,
                                  GEGL_RECTANGLE (0, 0,
                                                  floor (canvas->width  * scale),
                                                  floor (canvas->height * scale))) ||
      area.width * area.height < n * n / 5)
    return FALSE;

  small = get_small (buffer, &area, scale);
  memset (colors, 0, N_COLORS * N_COLORS * N_COLORS * sizeof (gdouble));

  for (i = 0; i < area.width * area.height; i++)
    {
      gdouble v[3], part[3];
      gint    at[3];
      gdouble light;

      for (c = 0; c < 3; c++)
        v[c] = CLAMP (small.data[3 * i + c] * gain[c], 0.0, 1.0);

      /*  how light it is, and how much red and blue there is in it  */
      light = (v[0] + v[1] + v[2]) / 3.0;
      v[0]  = 0.5 + (v[0] - v[1]) / (light + 0.10) / 3.0;
      v[2]  = 0.5 + (v[2] - v[1]) / (light + 0.10) / 3.0;
      v[1]  = sqrt (light);

      for (c = 0; c < 3; c++)
        {
          part[c] = CLAMP (v[c], 0.0, 0.999) * (N_COLORS - 1);
          at[c]   = part[c];
          part[c] -= at[c];
        }

      for (k = 0; k < 8; k++)
        colors[((at[0] + (k & 1)) * N_COLORS +
                at[1] + ((k >> 1) & 1)) * N_COLORS + at[2] + (k >> 2)] +=
          ((k & 1        ? part[0] : 1.0 - part[0]) *
           ((k >> 1) & 1 ? part[1] : 1.0 - part[1]) *
           (k >> 2       ? part[2] : 1.0 - part[2]));
      total += 1.0;
    }

  for (i = 0; i < N_COLORS * N_COLORS * N_COLORS; i++)
    colors[i] /= total;

  g_free (small.data);

  return TRUE;
}

/*  Everyone wears something else, so this tells if someone else stands there  */
static gboolean
same_clothes (GimpBestFaces  *faces,
              const GimpFace *face,
              GeglBuffer     *shot,
              const GimpFace *there,
              const gdouble  *gain)
{
  const gdouble  one[3] = { 1.0, 1.0, 1.0 };
  gdouble        a[N_COLORS * N_COLORS * N_COLORS];
  gdouble        b[N_COLORS * N_COLORS * N_COLORS];
  gdouble        same = 0.0;
  gint           i;

  if (get_clothes (faces->photo, face,  one,  a) &&
      get_clothes (shot,         there, gain, b))
    for (i = 0; i < G_N_ELEMENTS (a); i++)
      same += MIN (a[i], b[i]);

  g_debug ("%s: %.2f", G_STRFUNC, same);

  return same >= SAME_CLOTHES;
}

/*  How much brighter the wall of the photo is than that of the shot  */
static void
get_wall_gain (GimpBestFaces *faces,
               GeglBuffer    *shot,
               const gdouble *wall,
               gdouble       *gain)
{
  gdouble       photo_scale, shot_scale;
  GimpHeadImage small  = get_small_photo (shot, &shot_scale);
  gdouble       a[3]   = { 1e-3, 1e-3, 1e-3 };
  gdouble       b[3]   = { 1e-3, 1e-3, 1e-3 };
  gint          x, y, c;

  photo_scale = ((gdouble) faces->small.width /
                 gegl_buffer_get_width (faces->photo));

  for (y = 0; y < faces->small.height; y += 3)
    for (x = 0; x < faces->small.width; x += 3)
      {
        gsize   i = (gsize) y * faces->small.width + x;
        gdouble sx, sy;

        if (faces->small_wall[i] < 0.5f)
          continue;

        to_other (wall, x / photo_scale, y / photo_scale, &sx, &sy);
        sx *= shot_scale;
        sy *= shot_scale;

        if (sx < 0.0 || sy < 0.0 || sx >= small.width || sy >= small.height)
          continue;

        for (c = 0; c < 3; c++)
          {
            a[c] += faces->small.data[3 * i + c];
            b[c] += small.data[3 * ((gsize) sy * small.width + (gsize) sx) + c];
          }
      }

  for (c = 0; c < 3; c++)
    gain[c] = CLAMP (a[c] / b[c], 0.5, 2.0);

  g_free (small.data);
}

/*  People who moved can hide from gimp_best_face_match_shots() that it is the
 *  same moment. Here the photos have to say that they were taken at the same
 *  time, and the wall has to be exactly the same. The clothes are looked at
 *  later, for each person.
 */
static gboolean
look_closer (GimpBestFaces *faces,
             GeglBuffer    *shot,
             GFile         *file,
             gdouble       *wall)
{
  GimpMetadata *metadata;
  gint64        time, other_time;
  gdouble       scale;
  gdouble       m[6] = { 0.0, };

  time = get_time (gimp_image_get_metadata (faces->image));

  if (! time || ! file)
    return FALSE;

  metadata   = gimp_metadata_load_from_file (file, NULL);
  other_time = get_time (metadata);
  g_clear_object (&metadata);

  if (! other_time || ABS (time - other_time) > SAME_MINUTES * 60)
    return FALSE;

  scale = ((gdouble) gegl_buffer_get_width (shot) /
           gegl_buffer_get_width (faces->photo));
  m[0]  = m[4] = scale;

  return align_walls (faces, shot, m, TRUE, wall);
}

/*  How to take the whole head from @shot, FALSE if that is not possible  */
static gboolean
find_head (GimpBestFaces *faces,
           gint           index,
           GeglBuffer    *shot,
           GArray        *shot_faces,
           const GimpFace *better,
           const gdouble *shot_wall,
           GimpHeadSwap  *swap)
{
  const GeglRectangle *canvas   = gegl_buffer_get_extent (faces->photo);
  const GeglRectangle *place    = gegl_buffer_get_extent (shot);
  const GimpFace      *face     = &g_array_index (faces->faces, GimpFace, index);
  GArray              *others;
  GArray              *shot_others;
  const gint           n_points = G_N_ELEMENTS (oval);
  GimpHeadImage        small, small_shot;
  GeglRectangle        area, shot_area;
  gdouble              outline[G_N_ELEMENTS (oval)][2];
  gdouble              new_outline[G_N_ELEMENTS (oval)][2];
  gdouble              wall[6];
  gdouble              x1 = G_MAXDOUBLE,  y1 = G_MAXDOUBLE;
  gdouble              x2 = -G_MAXDOUBLE, y2 = -G_MAXDOUBLE;
  gdouble              size, scale;
  gboolean             found;
  gint                 i;

  get_outline (face,          outline);
  get_outline (better, new_outline);

  for (i = 0; i < n_points; i++)
    {
      x1 = MIN (x1, outline[i][0]);
      x2 = MAX (x2, outline[i][0]);
      y1 = MIN (y1, outline[i][1]);
      y2 = MAX (y2, outline[i][1]);
    }

  size  = MAX (x2 - x1, y2 - y1);
  scale = MIN (1.0, HEAD_SIZE / size);

  area.x      = floor (((x1 + x2) / 2.0 - 1.7 * size) * scale);
  area.y      = floor (((y1 + y2) / 2.0 - 1.7 * size) * scale);
  area.width  = ceil (3.4 * size * scale);
  area.height = area.width;

  /*  the same place in the shot, and some more because people move  */
  to_other (shot_wall, (x1 + x2) / 2.0, (y1 + y2) / 2.0, &x1, &y1);
  size *= hypot (shot_wall[0], shot_wall[3]);

  shot_area.x      = floor ((x1 - 2.3 * size) * scale);
  shot_area.y      = floor ((y1 - 2.3 * size) * scale);
  shot_area.width  = ceil (4.6 * size * scale);
  shot_area.height = shot_area.width;

  if (! gegl_rectangle_intersect (&shot_area, &shot_area,
                                  GEGL_RECTANGLE (0, 0,
                                                  floor (place->width  * scale),
                                                  floor (place->height * scale))) ||
      ! gegl_rectangle_intersect (&area, &area,
                                  GEGL_RECTANGLE (0, 0,
                                                  floor (canvas->width  * scale),
                                                  floor (canvas->height * scale))) ||
      MIN (area.width, area.height) < 48 ||
      MIN (shot_area.width, shot_area.height) < 48)
    return FALSE;

  others      = get_outlines (faces->faces, face);
  shot_others = get_outlines (shot_faces, better);

  small      = get_small (faces->photo, &area,      scale);
  small_shot = get_small (shot,          &shot_area, scale);

  /*  everything in the coordinates of these two  */
#define TO_SMALL(points, n, rect)                              \
  for (i = 0; i < (n); i++)                                    \
    {                                                          \
      (points)[i][0] = (points)[i][0] * scale - (rect).x;      \
      (points)[i][1] = (points)[i][1] * scale - (rect).y;      \
    }

  TO_SMALL (outline,     n_points, area);
  TO_SMALL (new_outline, n_points, shot_area);
  TO_SMALL ((gdouble (*)[2]) others->data, (gint) others->len, area);
  TO_SMALL ((gdouble (*)[2]) shot_others->data, (gint) shot_others->len, shot_area);
#undef TO_SMALL

  memcpy (wall, shot_wall, sizeof (wall));
  wall[2] = wall[2] * scale + wall[0] * area.x + wall[1] * area.y - shot_area.x;
  wall[5] = wall[5] * scale + wall[3] * area.x + wall[4] * area.y - shot_area.y;

  found = gimp_head_swap_find (&small, &small_shot, wall,
                               (const gdouble (*)[2]) outline,
                               (const gdouble (*)[2]) new_outline, n_points,
                               (const gdouble (*)[2]) others->data,
                               others->len / n_points,
                               (const gdouble (*)[2]) shot_others->data,
                               shot_others->len / n_points,
                               swap);

  g_free (small.data);
  g_free (small_shot.data);
  g_array_unref (others);
  g_array_unref (shot_others);

  g_debug ("%s: %s, %.3f, worst %.3f", G_STRFUNC, found ? "found" : "not possible",
           found ? swap->mismatch : 0.0, found ? swap->worst : 0.0);

  if (found)
    gimp_head_swap_scale (swap,
                          1.0 / scale, area.x / scale, area.y / scale,
                          1.0 / scale, shot_area.x / scale, shot_area.y / scale);

  return found;
}

/*  The head of someone who looks another way: with the hair, the neck and the
 *  wall around it, so that nothing has to be bent or cut out
 */
static GimpLayer *
make_head_layer (GimpBestFaces *faces,
                 Choice        *choice)
{
  const Babl          *format   = babl_format ("R'G'B'A float");
  const GeglRectangle *canvas   = gegl_buffer_get_extent (faces->photo);
  const GimpHeadSwap  *swap     = choice->swap;
  GeglRectangle        area;
  GimpLayer           *layer;
  GeglSampler         *sampler;
  gfloat              *pixels;
  gdouble              farthest = 0.0;
  gint                 i, x, y;

  for (i = 0; i < GIMP_HEAD_N_ANGLES; i++)
    farthest = MAX (farthest, swap->edge[i]);
  farthest += 0.04 * swap->size;

  area.x      = floor (swap->x - farthest);
  area.y      = floor (swap->y - farthest);
  area.width  = ceil (swap->x + farthest) - area.x;
  area.height = ceil (swap->y + farthest) - area.y;
  gegl_rectangle_intersect (&area, &area, canvas);

  pixels = g_new0 (gfloat, (gsize) area.width * area.height * 4);
  gegl_buffer_get (faces->photo, &area, 1.0, format, pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  sampler = gegl_buffer_sampler_new (choice->shot, format,
                                     GEGL_SAMPLER_NOHALO);

  for (y = 0; y < area.height; y++)
    for (x = 0; x < area.width; x++)
      {
        gfloat  *p = pixels + 4 * ((gsize) y * area.width + x);
        gdouble  sx, sy;
        gdouble  alpha = gimp_head_swap_get (swap,
                                             area.x + x + 0.5,
                                             area.y + y + 0.5, &sx, &sy);
        gfloat   old = p[3];

        if (alpha > 0.0)
          {
            GeglBufferMatrix2 matrix = { { { swap->body[0], swap->body[1] },
                                           { swap->body[3], swap->body[4] } } };

            gegl_sampler_get (sampler, sx, sy, &matrix, p, GEGL_ABYSS_CLAMP);

            for (i = 0; i < 3; i++)
              p[i] = CLAMP (p[i] * swap->gain[i], 0.0, 1.0);
          }

        p[3] = alpha * old;
      }

  g_object_unref (sampler);

  layer = gimp_layer_new (faces->image, area.width, area.height,
                          gimp_image_get_layer_format (faces->image, TRUE),
                          _("Whole head"), GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (faces->image));
  gimp_item_set_offset (GIMP_ITEM (layer), area.x, area.y);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_BETTER_FACE);
  gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, area.width, area.height), 0,
                   format, pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (pixels);

  return layer;
}


/*  public functions  */

gdouble
gimp_face_get_eyes_open (GeglBuffer     *photo,
                         const GimpFace *face)
{
  /*  the corners, the upper and the lower lid, then all around it  */
  static const gint corners[2][4] = { {  33, 133, 159, 145 },
                                      { 362, 263, 386, 374 } };
  static const gint rings[2][16]  = { {  33, 246, 161, 160, 159, 158, 157, 173,
                                        133, 155, 154, 153, 145, 144, 163,   7 },
                                      { 362, 398, 384, 385, 386, 387, 388, 466,
                                        263, 249, 390, 373, 374, 380, 381, 382 } };
  static const gint cheeks[2]     = { 50, 280 };
  gdouble           open[2];
  gint              i, j, k;

  for (i = 0; i < 2; i++)
    {
      const gfloat  *a      = face->points[corners[i][0]];
      const gfloat  *b      = face->points[corners[i][1]];
      const gfloat  *c      = face->points[corners[i][2]];
      const gfloat  *d      = face->points[corners[i][3]];
      gdouble        width  = MAX (1.0, hypot (a[0] - b[0], a[1] - b[1]));
      gint           size   = CLAMP ((gint) (width / 6.0), 1, 24);
      gdouble        skin   = 0.0;
      gdouble        n      = 0.0;
      gdouble        n_eye  = 0.0;
      gfloat        *light  = g_new (gfloat, size * size);
      gint           x, y;

      open[i] = hypot (c[0] - d[0], c[1] - d[1]) / width;

      gegl_buffer_get (photo,
                       GEGL_RECTANGLE (face->points[cheeks[i]][0] - size / 2,
                                       face->points[cheeks[i]][1] - size / 2,
                                       size, size),
                       1.0, babl_format ("Y' float"), light,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
      for (j = 0; j < size * size; j++)
        skin += light[j] / (size * size);
      g_free (light);

      /*  The white and the iris are lighter or darker than skin. In a closed eye
       *  only the lashes are.
       */
      {
        GeglRectangle rect;

        rect.x      = floor (MIN (a[0], b[0]));
        rect.y      = floor (MIN (a[1], b[1]) - width / 2.0);
        rect.width  = ceil (width) + 1;
        rect.height = ceil (width) + 1;

        light = g_new (gfloat, rect.width * rect.height);
        gegl_buffer_get (photo, &rect, 1.0, babl_format ("Y' float"), light,
                         GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

        for (y = 0; y < rect.height; y++)
          for (x = 0; x < rect.width; x++)
            {
              gdouble  px     = rect.x + x + 0.5;
              gdouble  py     = rect.y + y + 0.5;
              gboolean inside = FALSE;

              for (j = 0, k = 15; j < 16; k = j++)
                {
                  const gfloat *p = face->points[rings[i][j]];
                  const gfloat *q = face->points[rings[i][k]];

                  if ((p[1] > py) != (q[1] > py) &&
                      px < (q[0] - p[0]) * (py - p[1]) / (q[1] - p[1]) + p[0])
                    inside = ! inside;
                }

              if (inside)
                {
                  n++;
                  if (fabs (light[y * rect.width + x] - skin) > 0.25 * skin)
                    n_eye++;
                }
            }

        g_free (light);
      }

      if (n > 0.0)
        open[i] *= CLAMP (n_eye / n / 0.5, 0.0, 1.0);
    }

  /*  a wink is no blink, but it is not better either  */
  return MIN (open[0], open[1]);
}

gboolean
gimp_best_face_match_shots (GeglBuffer   *photo,
                            const GArray *photo_faces,
                            GeglBuffer   *other,
                            const GArray *other_faces,
                            gdouble       m[6])
{
  Match    match = { 1.0, 0.0, 0.0, 0.0 };
  gdouble  best  = -1.0;
  gdouble  to_a, to_b;
  gdouble  size;
  gdouble  c, s;
  Scene    a, b;
  gint     level;
  gint     i, x, y;

  /*  first roughly: up to a quarter of the photo to each side, and 12 percent
   *  closer or farther
   */
  scene_init (&a, photo, photo_faces, SCENE_SIZE);
  scene_init (&b, other, other_faces, SCENE_SIZE);

  for (i = -3; i <= 3; i++)
    for (y = - a.height / 4; y <= a.height / 4; y++)
      for (x = - a.width / 4; x <= a.width / 4; x++)
        {
          Match   other_match = { 1.0 + 0.04 * i, 0.0,
                                  (gdouble) x / SCENE_SIZE,
                                  (gdouble) y / SCENE_SIZE };
          gdouble score       = scene_compare (&a, &b, &other_match);

          if (score > best)
            {
              best  = score;
              match = other_match;
            }
        }

  scene_clear (&a);
  scene_clear (&b);

  /*  then better and better, now also turned  */
  for (level = 0; level < SCENE_LEVELS; level++)
    {
      gdouble pixels = SCENE_SIZE << level;
      gdouble step;

      scene_init (&a, photo, photo_faces, pixels);
      scene_init (&b, other, other_faces, pixels);

      best = scene_compare (&a, &b, &match);

      for (step = 1.6; step > 0.1; step /= 2.0)
        {
          gboolean better = TRUE;

          for (i = 0; i < 12 && better; i++)
            {
              gint k;

              better = FALSE;

              for (k = 0; k < 8; k++)
                {
                  Match   next = match;
                  gdouble move = (k % 2 ? -step : step) / pixels;
                  gdouble score;

                  switch (k / 2)
                    {
                    case 0: next.x     += move;       break;
                    case 1: next.y     += move;       break;
                    case 2: next.scale += 2.0 * move; break;
                    case 3: next.angle += 2.0 * move; break;
                    }

                  /*  a hand is not more shaky than this  */
                  if (fabs (next.angle) > 0.12)
                    continue;

                  score = scene_compare (&a, &b, &next);

                  if (score > best)
                    {
                      best   = score;
                      match  = next;
                      better = TRUE;
                    }
                }
            }
        }

      scene_clear (&a);
      scene_clear (&b);
    }

  /*  from pixels to pixels  */
  size = SCENE_SIZE << (SCENE_LEVELS - 1);
  to_a = size / MAX (gegl_buffer_get_width  (photo), gegl_buffer_get_height (photo));
  to_b = size / MAX (gegl_buffer_get_width  (other), gegl_buffer_get_height (other));
  c    = match.scale * cos (match.angle) * to_a / to_b;
  s    = match.scale * sin (match.angle) * to_a / to_b;

  m[0] = c;
  m[1] = -s;
  m[3] = s;
  m[4] = c;
  m[2] = (gegl_buffer_get_width (other) / 2.0 + match.x * size / to_b -
          c * gegl_buffer_get_width  (photo) / 2.0 +
          s * gegl_buffer_get_height (photo) / 2.0);
  m[5] = (gegl_buffer_get_height (other) / 2.0 + match.y * size / to_b -
          s * gegl_buffer_get_width  (photo) / 2.0 -
          c * gegl_buffer_get_height (photo) / 2.0);

  g_debug ("%s: %.3f, turned by %.2f", G_STRFUNC, best,
           gimp_rad_to_deg (match.angle));

  return best >= SCENE_LIKE;
}

GimpBestFaces *
gimp_best_faces_new (GimpImage *image)
{
  GimpBestFaces *faces;
  gint           i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  faces = g_new0 (GimpBestFaces, 1);

  faces->image   = g_object_ref (image);
  faces->photo   = gimp_image_render_plain_photo (image);
  faces->faces   = gimp_face_finder_find (faces->photo);
  faces->choices = g_ptr_array_new_with_free_func ((GDestroyNotify) g_array_unref);

  faces->left_out = g_array_new (FALSE, TRUE, sizeof (gint));
  g_array_set_size (faces->left_out, gimp_best_faces_get_n_faces (faces));

  for (i = 0; i < gimp_best_faces_get_n_faces (faces); i++)
    {
      GArray *choices = g_array_new (FALSE, TRUE, sizeof (Choice));

      g_array_set_clear_func (choices, (GDestroyNotify) choice_clear);
      g_ptr_array_add (faces->choices, choices);
    }

  return faces;
}

void
gimp_best_faces_free (GimpBestFaces *faces)
{
  g_ptr_array_unref (faces->choices);
  g_clear_pointer (&faces->faces, g_array_unref);
  g_array_unref (faces->left_out);
  g_free (faces->small.data);
  g_free (faces->small_wall);
  g_object_unref (faces->photo);
  g_object_unref (faces->image);
  g_free (faces);
}

GimpBestFaceResult
gimp_best_faces_add_shot (GimpBestFaces *faces,
                          GeglBuffer    *shot,
                          GFile         *file)
{
  GimpBestFaceResult  result = GIMP_BEST_FACE_NOT_THERE;
  GArray             *others;
  gdouble             m[6];
  gdouble             wall[6];
  gdouble             gain[3];
  gboolean            wall_known = FALSE;
  gboolean            check_clothes = FALSE;
  gint                i, j;

  g_return_val_if_fail (GEGL_IS_BUFFER (shot), GIMP_BEST_FACE_NO_FACE);

  if (gimp_best_faces_get_n_faces (faces) == 0)
    return GIMP_BEST_FACE_NO_FACE;

  others = gimp_face_finder_find (shot);

  if (! gimp_best_face_match_shots (faces->photo, faces->faces, shot, others, m))
    {
      if (! others || ! look_closer (faces, shot, file, wall))
        {
          g_clear_pointer (&others, g_array_unref);
          return GIMP_BEST_FACE_OTHER_SCENE;
        }

      memcpy (m, wall, sizeof (m));
      wall_known    = TRUE;
      check_clothes = TRUE;
      get_wall_gain (faces, shot, wall, gain);
    }

  for (i = 0; i < faces->faces->len; i++)
    {
      const GimpFace *old    = &g_array_index (faces->faces, GimpFace, i);
      const GimpFace *better = NULL;
      gdouble         closest = G_MAXDOUBLE;
      gdouble         x, y, size;

      get_middle (old, &x, &y, &size);
      to_other (m, x, y, &x, &y);
      size *= hypot (m[0], m[3]);

      /*  the same person: at the same place, and as large  */
      for (j = 0; others && j < others->len; j++)
        {
          const GimpFace *there = &g_array_index (others, GimpFace, j);
          gdouble         ox, oy, osize;
          gdouble         distance;

          get_middle (there, &ox, &oy, &osize);
          distance = hypot (ox - x, oy - y);

          if (distance < 1.3 * size && distance < closest &&
              osize > 0.7 * size && osize < 1.4 * size)
            {
              better  = there;
              closest = distance;
            }
        }

      if (better && check_clothes &&
          ! same_clothes (faces, old, shot, better, gain))
        better = NULL;

      if (better)
        {
          Choice choice = { NULL, *better, 0.0, G_MAXDOUBLE, NULL, NULL };
          GArray *choices = g_ptr_array_index (faces->choices, i);
          gdouble fit[6];

          choice.eyes_open = gimp_face_get_eyes_open (shot, better);
          fit_faces (old, better, fit, &choice.turned);

          if (choice.turned > TURNED_MOST)
            {
              if (! wall_known)
                align_walls (faces, shot, m, FALSE, wall);
              wall_known = TRUE;

              choice.swap = g_new0 (GimpHeadSwap, 1);

              if (! find_head (faces, i, shot, others, better, wall,
                               choice.swap) ||
                  choice.swap->worst >= BROKEN_FROM)
                {
                  /*  better no choice than one that looks cut out  */
                  g_free (choice.swap);
                  g_array_index (faces->left_out, gint, i)++;
                  result = GIMP_BEST_FACE_DONE;
                  continue;
                }
            }

          choice.shot = copy_place (shot, better, choice.turned > TURNED_MOST);

          g_array_append_val (choices, choice);
          g_array_sort (choices, choice_compare);
          leave_out_heads (choices);
          result = GIMP_BEST_FACE_DONE;
        }
    }

  g_clear_pointer (&others, g_array_unref);

  return result;
}

GeglBuffer *
gimp_best_faces_get_photo (GimpBestFaces *faces)
{
  return faces->photo;
}

gint
gimp_best_faces_get_n_faces (GimpBestFaces *faces)
{
  return faces->faces ? faces->faces->len : 0;
}

const GimpFace *
gimp_best_faces_get_face (GimpBestFaces *faces,
                          gint           face)
{
  g_return_val_if_fail (face >= 0 && face < gimp_best_faces_get_n_faces (faces),
                        NULL);

  return &g_array_index (faces->faces, GimpFace, face);
}

gint
gimp_best_faces_get_n_choices (GimpBestFaces *faces,
                               gint           face)
{
  g_return_val_if_fail (face >= 0 && face < gimp_best_faces_get_n_faces (faces),
                        0);

  return ((GArray *) g_ptr_array_index (faces->choices, face))->len;
}

const GimpFace *
gimp_best_faces_get_choice (GimpBestFaces  *faces,
                            gint            face,
                            gint            choice,
                            GeglBuffer    **shot)
{
  Choice *c;

  g_return_val_if_fail (choice >= 0 &&
                        choice < gimp_best_faces_get_n_choices (faces, face),
                        NULL);

  c = &g_array_index ((GArray *) g_ptr_array_index (faces->choices, face),
                      Choice, choice);

  if (shot)
    *shot = c->shot;

  return &c->face;
}

gboolean
gimp_best_faces_choice_fits (GimpBestFaces *faces,
                             gint           face,
                             gint           choice)
{
  g_return_val_if_fail (choice >= 0 &&
                        choice < gimp_best_faces_get_n_choices (faces, face),
                        FALSE);

  return g_array_index ((GArray *) g_ptr_array_index (faces->choices, face),
                        Choice, choice).turned <= TURNED_MOST;
}

gint
gimp_best_faces_get_best (GimpBestFaces *faces,
                          gint           face)
{
  gint    n    = gimp_best_faces_get_n_choices (faces, face);
  gint    best = -1;
  gdouble open;
  gint    i;

  if (! n)
    return -1;

  open = gimp_face_get_eyes_open (faces->photo,
                                  gimp_best_faces_get_face (faces, face)) *
         1.25 + 0.03;

  for (i = 0; i < n; i++)
    {
      Choice *c = &g_array_index ((GArray *) g_ptr_array_index (faces->choices, face),
                                  Choice, i);

      if (c->turned <= TURNED_MOST && c->eyes_open >= open)
        {
          best = i;
          open = c->eyes_open;
        }
    }

  return best;
}

GimpLayer *
gimp_best_faces_get_layer (GimpBestFaces *faces,
                           gint           face,
                           gint           choice)
{
  Choice *c;

  g_return_val_if_fail (choice >= 0 &&
                        choice < gimp_best_faces_get_n_choices (faces, face),
                        NULL);

  c = &g_array_index ((GArray *) g_ptr_array_index (faces->choices, face),
                      Choice, choice);

  if (! c->layer)
    {
      if (c->turned > TURNED_MOST)
        c->layer = make_head_layer (faces, c);
      else
        c->layer = make_layer (faces->image, faces->photo,
                               gimp_best_faces_get_face (faces, face),
                               c->shot,
                               &c->face);
      if (c->layer)
        g_object_ref_sink (c->layer);
    }

  return c->layer;
}

gboolean
gimp_best_faces_choice_is_exact (GimpBestFaces *faces,
                                 gint           face,
                                 gint           choice)
{
  const Choice *c;

  g_return_val_if_fail (choice >= 0 &&
                        choice < gimp_best_faces_get_n_choices (faces, face),
                        FALSE);

  c = &g_array_index ((GArray *) g_ptr_array_index (faces->choices, face),
                      Choice, choice);

  return ! c->swap || c->swap->worst < SEEN_FROM;
}

gint
gimp_best_faces_get_n_left_out (GimpBestFaces *faces,
                                gint           face)
{
  g_return_val_if_fail (face >= 0 && face < faces->left_out->len, 0);

  return g_array_index (faces->left_out, gint, face);
}

gboolean
gimp_best_faces_apply (GimpBestFaces *faces,
                       const gint    *choices)
{
  GimpImage *image = faces->image;
  GimpLayer *below = gimp_image_get_photo (image);
  gboolean   done  = FALSE;
  gint       i;

  for (i = 0; i < gimp_best_faces_get_n_faces (faces); i++)
    {
      GimpLayer *layer = (choices[i] < 0 ? NULL :
                          gimp_best_faces_get_layer (faces, i, choices[i]));

      if (! layer || gimp_item_is_attached (GIMP_ITEM (layer)))
        continue;

      if (! done)
        gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                                     C_("undo-type", "Better Face"));
      done = TRUE;

      gimp_image_add_layer (image, layer, NULL,
                            below ? gimp_item_get_index (GIMP_ITEM (below)) : 0,
                            TRUE);
    }

  if (done)
    gimp_image_undo_group_end (image);

  return done;
}

GimpBestFaceResult
gimp_image_take_better_face (GimpImage  *image,
                             GeglBuffer *other,
                             gint        face)
{
  GimpBestFaceResult  result;
  GimpBestFaces      *faces;
  gint               *choices;
  gint                n, i;
  gboolean            there = FALSE;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), GIMP_BEST_FACE_NO_FACE);
  g_return_val_if_fail (GEGL_IS_BUFFER (other), GIMP_BEST_FACE_NO_FACE);

  faces   = gimp_best_faces_new (image);
  n       = gimp_best_faces_get_n_faces (faces);
  choices = g_new (gint, MAX (n, 1));

  if (face >= n)
    result = GIMP_BEST_FACE_NO_FACE;
  else
    result = gimp_best_faces_add_shot (faces, other, NULL);

  if (result == GIMP_BEST_FACE_DONE)
    {
      for (i = 0; i < n; i++)
        {
          choices[i] = -1;

          if ((face == GIMP_ALL_FACES || i == face) &&
              gimp_best_faces_get_n_choices (faces, i) > 0)
            {
              there      = TRUE;
              choices[i] = (face == GIMP_ALL_FACES ?
                            gimp_best_faces_get_best (faces, i) :
                            gimp_best_faces_choice_fits (faces, i, 0) ? 0 : -1);
            }
        }

      if (! there)
        result = GIMP_BEST_FACE_NOT_THERE;
      else if (! gimp_best_faces_apply (faces, choices))
        result = (face == GIMP_ALL_FACES ?
                  GIMP_BEST_FACE_NOT_BETTER : GIMP_BEST_FACE_NOT_THERE);
    }

  g_free (choices);
  gimp_best_faces_free (faces);

  return result;
}
