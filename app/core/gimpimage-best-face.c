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
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpfacefinder.h"
#include "gimpimage.h"
#include "gimpimage-auto-edit.h"
#include "gimpimage-best-face.h"
#include "gimpimage-faces.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayer-new.h"

#include "gimp-intl.h"


#define SCENE_SIZE   48     /*  of the photos, to compare them roughly   */
#define SCENE_LEVELS 3      /*  each one is twice as large               */
#define SCENE_LIKE   0.55   /*  how alike the edges have to be, 1 is the same  */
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

/*  The best fit of the firm points, with turning, size and a slight lean  */
static gboolean
fit_faces (const GimpFace *from,
           const GimpFace *to,
           gdouble        *m)
{
  GimpMatrix3 matrix;
  gdouble     s[3][3] = { { 0.0, } };
  gdouble     r[2][3] = { { 0.0, } };
  gint        n       = G_N_ELEMENTS (firm) + G_N_ELEMENTS (oval);
  gint        i, j, k;

  for (i = 0; i < n; i++)
    {
      gboolean inner  = i < G_N_ELEMENTS (firm);
      gint     index  = inner ? firm[i] : oval[i - G_N_ELEMENTS (firm)];
      gdouble  weight = inner ? 1.0 : 0.35;
      gdouble  p[3]   = { from->points[index][0], from->points[index][1], 1.0 };

      for (j = 0; j < 3; j++)
        {
          for (k = 0; k < 3; k++)
            s[j][k] += weight * p[j] * p[k];

          r[0][j] += weight * p[j] * to->points[index][0];
          r[1][j] += weight * p[j] * to->points[index][1];
        }
    }

  memcpy (matrix.coeff, s, sizeof (s));

  if (fabs (gimp_matrix3_determinant (&matrix)) < 1e-6)
    return FALSE;

  gimp_matrix3_invert (&matrix);

  for (i = 0; i < 2; i++)
    for (j = 0; j < 3; j++)
      {
        m[3 * i + j] = 0.0;
        for (k = 0; k < 3; k++)
          m[3 * i + j] += matrix.coeff[j][k] * r[i][k];
      }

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
  gdouble        cx, cy, size, soft;
  gdouble        x1 = G_MAXDOUBLE, y1 = G_MAXDOUBLE;
  gdouble        x2 = -G_MAXDOUBLE, y2 = -G_MAXDOUBLE;
  gint           x, y, i;

  if (! fit_faces (face, other_face, m))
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

GimpBestFaceResult
gimp_image_take_better_face (GimpImage  *image,
                             GeglBuffer *other,
                             gint        face)
{
  GimpBestFaceResult  result = GIMP_BEST_FACE_NOT_THERE;
  GeglBuffer         *photo;
  GArray             *faces;
  GArray             *other_faces;
  GList              *layers = NULL;
  GList              *list;
  gdouble             m[6];
  gint                i, j;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), GIMP_BEST_FACE_NO_FACE);
  g_return_val_if_fail (GEGL_IS_BUFFER (other), GIMP_BEST_FACE_NO_FACE);

  photo       = gimp_image_render_plain_photo (image);
  faces       = gimp_face_finder_find (photo);
  other_faces = gimp_face_finder_find (other);

  if (! faces || faces->len == 0 || face >= (gint) faces->len)
    {
      result = GIMP_BEST_FACE_NO_FACE;
    }
  else if (! gimp_best_face_match_shots (photo, faces, other, other_faces, m))
    {
      result = GIMP_BEST_FACE_OTHER_SCENE;
    }
  else
    {
      for (i = 0; i < faces->len; i++)
        {
          const GimpFace *old    = &g_array_index (faces, GimpFace, i);
          const GimpFace *better = NULL;
          gdouble         x, y, size;
          gdouble         closest = G_MAXDOUBLE;

          if (face != GIMP_ALL_FACES && i != face)
            continue;

          get_middle (old, &x, &y, &size);
          to_other (m, x, y, &x, &y);
          size *= hypot (m[0], m[3]);

          /*  the same person: at the same place, and as large  */
          for (j = 0; other_faces && j < other_faces->len; j++)
            {
              const GimpFace *there = &g_array_index (other_faces, GimpFace, j);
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

          if (! better)
            continue;

          if (face == GIMP_ALL_FACES &&
              gimp_face_get_eyes_open (other, better) <
              gimp_face_get_eyes_open (photo, old) * 1.25 + 0.03)
            {
              if (! layers)
                result = GIMP_BEST_FACE_NOT_BETTER;
              continue;
            }

          {
            GimpLayer *layer = make_layer (image, photo, old, other, better);

            if (layer)
              {
                layers = g_list_prepend (layers, layer);
                result = GIMP_BEST_FACE_DONE;
              }
          }
        }
    }

  if (layers)
    {
      GimpLayer *below = gimp_image_get_photo (image);

      gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                                   C_("undo-type", "Better Face"));

      for (list = layers; list; list = g_list_next (list))
        gimp_image_add_layer (image, list->data, NULL,
                              below ? gimp_item_get_index (GIMP_ITEM (below)) : 0,
                              TRUE);

      gimp_image_undo_group_end (image);
      g_list_free (layers);
    }

  g_object_unref (photo);
  g_clear_pointer (&faces, g_array_unref);
  g_clear_pointer (&other_faces, g_array_unref);

  return result;
}
