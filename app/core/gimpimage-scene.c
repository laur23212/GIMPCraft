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

/* gimpimage-scene.c — Clones, a flash at night, a fisheye lens and ghosts.
 *
 * exports: see gimpimage-scene.h
 * used_by: see gimpimage-scene.h
 * rules:   see gimpimage-scene.h. The clones and the ghosts are layers which are
 *          only as large as the person, so that they can be moved one by one.
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | scene effects | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpadjustmentlayer.h"
#include "gimpchannel.h"
#include "gimpdrawablefilter.h"
#include "gimpimage.h"
#include "gimpimage-auto-edit.h"
#include "gimpimage-duplicate.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-scene.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimplayermask.h"
#include "gimppickable.h"
#include "gimpprojection.h"

#include "gimp-intl.h"


#define SMALL_SIZE   400      /*  the photo is measured at this size      */
#define GHOST_SIZE   900      /*  ghosts are blurred, so this is enough   */
#define MAX_COPIES   6
#define LUT_SIZE     33
#define LENS_ZOOM    1.40     /*  how much larger the middle is           */
#define ROWS         64


/*  Where the person is in the photo  */
typedef struct
{
  GeglRectangle rect;
  gint          width;        /*  of the photo  */
  gint          height;
  gboolean      cut_left;     /*  it goes on outside of the photo  */
  gboolean      cut_right;
  gboolean      cut_bottom;
} Person;

typedef struct
{
  gdouble  x;                 /*  the middle         */
  gdouble  y;                 /*  the lowest point   */
  gdouble  scale;
  gboolean mirror;
  gdouble  opacity;
} Copy;


/*  private functions  */

static inline gfloat
smooth (gfloat from,
        gfloat to,
        gfloat x)
{
  gfloat t = CLAMP ((x - from) / (to - from), 0.0f, 1.0f);

  return t * t * (3.0f - 2.0f * t);
}

static GeglNode *
get_node (GimpLayer *layer)
{
  return gimp_drawable_filter_get_operation (
           gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer)));
}

static void
remove_all (GimpImage   *image,
            const gchar *job)
{
  GimpLayer *layer;

  while ((layer = gimp_image_find_photo_job (image, job)))
    gimp_image_remove_layer (image, layer, TRUE, NULL);
}

/*  Free the pixels  */
static gfloat *
get_small (GeglBuffer *buffer,
           const Babl *format,
           gint        n_components,
           gint        size,
           gint       *width,
           gint       *height)
{
  gint     full_width  = gegl_buffer_get_width  (buffer);
  gint     full_height = gegl_buffer_get_height (buffer);
  gdouble  scale       = MIN (1.0, (gdouble) size / MAX (full_width, full_height));
  gfloat  *pixels;

  *width  = MAX (1, (gint) (full_width  * scale));
  *height = MAX (1, (gint) (full_height * scale));
  pixels  = g_new (gfloat, (gsize) *width * *height * n_components);

  gegl_buffer_get (buffer, GEGL_RECTANGLE (0, 0, *width, *height), scale,
                   format, pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  return pixels;
}

/*  A smooth value between four pixels of a small picture  */
static inline void
get_between (const gfloat *pixels,
             gint          width,
             gint          height,
             gint          n_components,
             gfloat        x,
             gfloat        y,
             gfloat       *value)
{
  gint          x0, y0, x1, y1, c;
  gfloat        fx, fy;
  const gfloat *a, *b;

  x  = CLAMP (x - 0.5f, 0.0f, width  - 1.0f);
  y  = CLAMP (y - 0.5f, 0.0f, height - 1.0f);
  x0 = x;
  y0 = y;
  x1 = MIN (x0 + 1, width  - 1);
  y1 = MIN (y0 + 1, height - 1);
  fx = x - x0;
  fy = y - y0;
  a  = pixels + (gsize) y0 * width * n_components;
  b  = pixels + (gsize) y1 * width * n_components;

  for (c = 0; c < n_components; c++)
    {
      gfloat top    = a[x0 * n_components + c] * (1.0f - fx) + a[x1 * n_components + c] * fx;
      gfloat bottom = b[x0 * n_components + c] * (1.0f - fx) + b[x1 * n_components + c] * fx;

      value[c] = top * (1.0f - fy) + bottom * fy;
    }
}

/*  The mean of 2 * @radius + 1 values around each one. @stride: to the next one  */
static void
blur_line (gfloat *values,
           gfloat *line,
           gint    n,
           gint    stride,
           gint    radius)
{
  gdouble sum = 0.0;
  gint    i;

  for (i = 0; i < n; i++)
    line[i] = values[(gsize) i * stride];

  for (i = -radius; i <= radius; i++)
    sum += i >= 0 && i < n ? line[i] : 0.0f;

  for (i = 0; i < n; i++)
    {
      values[(gsize) i * stride] = sum / (2 * radius + 1);

      if (i + radius + 1 < n)
        sum += line[i + radius + 1];
      if (i - radius >= 0)
        sum -= line[i - radius];
    }
}

/*  What was only half found, like a lamp behind the person, would be seen again and
 *  again. Hair stays, it is next to something that was found for sure.
 */
static void
clean_subject (GeglBuffer *subject)
{
  const Babl *format = babl_format ("Y float");
  gint        width  = gegl_buffer_get_width  (subject);
  gint        height = gegl_buffer_get_height (subject);
  gint        small_width, small_height, radius;
  gfloat     *near   = get_small (subject, format, 1, SMALL_SIZE,
                                  &small_width, &small_height);
  gfloat     *row    = g_new (gfloat, MAX (width, height));
  gint        x, y, i;

  for (i = 0; i < small_width * small_height; i++)
    near[i] = near[i] > 0.75f;

  radius = MAX (1, MAX (small_width, small_height) / 100);

  for (y = 0; y < small_height; y++)
    blur_line (near + y * small_width, row, small_width, 1, radius);
  for (x = 0; x < small_width; x++)
    blur_line (near + x, row, small_height, small_width, radius);

  for (y = 0; y < height; y++)
    {
      gegl_buffer_get (subject, GEGL_RECTANGLE (0, y, width, 1), 1.0, format, row,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (x = 0; x < width; x++)
        if (row[x] > 0.0f)
          {
            gfloat value;

            get_between (near, small_width, small_height, 1,
                         (x + 0.5f) * small_width  / width,
                         (y + 0.5f) * small_height / height, &value);
            row[x] *= smooth (0.0f, 0.2f, value);
          }

      gegl_buffer_set (subject, GEGL_RECTANGLE (0, y, width, 1), 0, format, row,
                       GEGL_AUTO_ROWSTRIDE);
    }

  g_free (row);
  g_free (near);
}

static gboolean
get_person (GeglBuffer *subject,
            Person     *person)
{
  gint     width, height;
  gfloat  *small;
  gdouble  sx, sy;
  gint     x1, y1, x2, y2;
  gint     x, y;

  person->width  = gegl_buffer_get_width  (subject);
  person->height = gegl_buffer_get_height (subject);

  small = get_small (subject, babl_format ("Y float"), 1, SMALL_SIZE, &width, &height);
  sx    = (gdouble) person->width  / width;
  sy    = (gdouble) person->height / height;
  x1    = width;
  y1    = height;
  x2    = y2 = -1;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      if (small[y * width + x] > 0.3f)
        {
          x1 = MIN (x1, x);
          x2 = MAX (x2, x);
          y1 = MIN (y1, y);
          y2 = MAX (y2, y);
        }

  g_free (small);

  if (x2 < x1)
    return FALSE;

  person->cut_left   = x1 <= 1;
  person->cut_right  = x2 >= width  - 2;
  person->cut_bottom = y2 >= height - 2;

  /*  one more, a thin edge can be outside of what was measured  */
  x1 = MAX (x1 - 1, 0);
  y1 = MAX (y1 - 1, 0);
  x2 = MIN (x2 + 2, width);
  y2 = MIN (y2 + 2, height);

  person->rect.x      = x1 * sx;
  person->rect.y      = y1 * sy;
  person->rect.width  = MAX (1, MIN ((gint) ceil (x2 * sx), person->width)  - person->rect.x);
  person->rect.height = MAX (1, MIN ((gint) ceil (y2 * sy), person->height) - person->rect.y);

  return TRUE;
}

static GimpLayer *
new_copy_layer (GimpImage           *image,
                const GeglRectangle *rect,
                const gchar         *name,
                const gchar         *job,
                gdouble              opacity)
{
  GimpLayer *layer;

  layer = gimp_layer_new (image, rect->width, rect->height,
                          gimp_image_get_layer_format (image, TRUE),
                          name, opacity,
                          gimp_image_get_default_new_layer_mode (image));
  gimp_layer_set_photo_job (layer, job);
  gimp_item_set_offset (GIMP_ITEM (layer), rect->x, rect->y);

  return layer;
}

/*  Another one of the person in full detail. One who stands on something gets a
 *  soft shadow at the feet.
 */
static GimpLayer *
new_clone (GimpImage    *image,
           GeglBuffer   *picture,
           const Person *person,
           const Copy   *copy,
           gint          number)
{
  const Babl    *format = babl_format_with_space ("R'aG'aB'aA float",
                                                  gegl_buffer_get_format (picture));
  GeglRectangle  from;
  GeglRectangle  rect;
  GimpLayer     *layer;
  GeglBuffer    *buffer;
  gfloat        *pixels;
  gchar         *name;
  gint           below;
  gint           y;

  from.x      = person->rect.x * copy->scale;
  from.y      = person->rect.y * copy->scale;
  from.width  = MAX (1, person->rect.width  * copy->scale);
  from.height = MAX (1, person->rect.height * copy->scale);

  below       = person->cut_bottom ? 0 : from.height / 30 + 1;
  rect.x      = RINT (copy->x - from.width / 2.0);
  rect.y      = RINT (copy->y) - from.height;
  rect.width  = from.width;
  rect.height = from.height + below;

  name   = g_strdup_printf (_("Clone %d"), number);
  layer  = new_copy_layer (image, &rect, name, GIMP_PHOTO_JOB_CLONE, copy->opacity);
  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  pixels = g_new (gfloat, (gsize) from.width * ROWS * 4);
  g_free (name);

  for (y = 0; y < rect.height; y += ROWS)
    {
      gint rows = MIN (ROWS, rect.height - y);
      gint i, j, c;

      /*  nothing is below the feet  */
      gegl_buffer_get (picture,
                       GEGL_RECTANGLE (from.x, from.y + y, from.width, rows),
                       copy->scale, format, pixels,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (j = 0; j < rows; j++)
        {
          gfloat *row = pixels + (gsize) j * from.width * 4;

          if (copy->mirror)
            for (i = 0; i < from.width / 2; i++)
              for (c = 0; c < 4; c++)
                {
                  gfloat *a = row + 4 * i + c;
                  gfloat *b = row + 4 * (from.width - 1 - i) + c;
                  gfloat  t = *a;

                  *a = *b;
                  *b = t;
                }

          if (below && y + j > from.height - 2 * below)
            {
              gfloat dy = (y + j - from.height) / (gfloat) below;

              for (i = 0; i < from.width; i++)
                {
                  gfloat dx     = (i - from.width / 2.0f) / (from.width / 2.0f);
                  gfloat shadow = 0.5f * smooth (1.0f, 0.0f, dx * dx + dy * dy);

                  row[4 * i + 3] += (1.0f - row[4 * i + 3]) * shadow;
                }
            }
        }

      gegl_buffer_set (buffer, GEGL_RECTANGLE (0, y, from.width, rows), 0,
                       format, pixels, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (pixels);

  return layer;
}

/*  The person while moving: partly sharp, and lost at the bottom  */
static GimpLayer *
new_ghost (GimpImage    *image,
           GeglBuffer   *picture,
           const Person *person,
           const Copy   *copy,
           gint          number)
{
  const Babl    *format = babl_format_with_space ("R'aG'aB'aA float",
                                                  gegl_buffer_get_format (picture));
  gdouble        full   = MAX (person->rect.width, person->rect.height);
  gdouble        scale  = MIN (1.0, GHOST_SIZE / full);
  gint           width  = MAX (1, person->rect.width  * scale);
  gint           height = MAX (1, person->rect.height * scale);
  gint           radius = MAX (1, width / 11);
  gint           space  = 2 * radius;
  gint           wide   = width + 2 * space;
  gfloat        *sharp  = g_new0 (gfloat, (gsize) wide * height * 4);
  gfloat        *moved;
  gfloat        *line   = g_new (gfloat, MAX (wide, height));
  gfloat        *row;
  GeglRectangle  rect;
  GimpLayer     *layer;
  GeglBuffer    *buffer;
  gchar         *name;
  gint           x, y, c;

  gegl_buffer_get (picture,
                   GEGL_RECTANGLE (person->rect.x * scale, person->rect.y * scale,
                                   width, height),
                   scale, format, sharp + 4 * space,
                   wide * 4 * sizeof (gfloat), GEGL_ABYSS_NONE);

  moved = g_memdup2 (sharp, (gsize) wide * height * 4 * sizeof (gfloat));

  for (y = 0; y < height; y++)
    for (c = 0; c < 4; c++)
      {
        gfloat *values = moved + (gsize) y * wide * 4 + c;

        blur_line (values, line, wide, 4, radius);
        blur_line (values, line, wide, 4, radius / 2);
        /*  what stays visible is a little soft, too  */
        blur_line (sharp + (gsize) y * wide * 4 + c, line, wide, 4,
                   MAX (1, width / 160));
      }

  for (y = 0; y < height; y++)
    {
      gfloat  fade = 1.0f - smooth (0.62f, 1.0f, (y + 0.5f) / height);
      gfloat *s    = sharp + (gsize) y * wide * 4;
      gfloat *m    = moved + (gsize) y * wide * 4;

      for (x = 0; x < wide * 4; x++)
        s[x] = (0.5f * s[x] + 0.5f * m[x]) * fade;
    }

  g_free (moved);
  g_free (line);

  rect.width  = MAX (1, wide / scale * copy->scale);
  rect.height = MAX (1, height / scale * copy->scale);
  rect.x      = RINT (copy->x - rect.width / 2.0);
  rect.y      = RINT (copy->y) - rect.height;

  name   = g_strdup_printf (_("Ghost %d"), number);
  layer  = new_copy_layer (image, &rect, name, GIMP_PHOTO_JOB_PHANTOM, copy->opacity);
  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  row    = g_new (gfloat, (gsize) rect.width * 4);
  g_free (name);

  for (y = 0; y < rect.height; y++)
    {
      for (x = 0; x < rect.width; x++)
        {
          gint i = copy->mirror ? rect.width - 1 - x : x;

          get_between (sharp, wide, height, 4,
                       (i + 0.5f) * wide   / rect.width,
                       (y + 0.5f) * height / rect.height,
                       row + 4 * x);
        }

      gegl_buffer_set (buffer, GEGL_RECTANGLE (0, y, rect.width, 1), 0,
                       format, row, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (row);
  g_free (sharp);

  return layer;
}

/*  The side which was cut off by the photo is hidden behind the person  */
static gboolean
get_mirror (const Person *person,
            gboolean      left,
            gboolean      otherwise)
{
  if (person->cut_left == person->cut_right)
    return otherwise;

  return left == person->cut_left;
}

/*  Next to the person on both sides, as many as there is room for. The first
 *  ones are the nearest.
 */
static gint
place_clones (const Person *person,
              Copy         *copies)
{
  gdouble middle = person->rect.x + person->rect.width / 2.0;
  gdouble bottom = person->rect.y + person->rect.height;
  gint    n      = 0;
  gint    step, side;

  for (step = 1; step <= MAX_COPIES / 2; step++)
    for (side = 0; side < 2; side++)
      {
        gdouble scale = 1.0 - 0.07 * step;
        gdouble width = person->rect.width * scale;
        gdouble x     = middle + (side ? 1.0 : -1.0) * (0.72 * step - 0.04 * step * step) *
                                 person->rect.width;
        /*  at least most of the face has to be in the photo  */
        gdouble edge  = 0.22 * width;

        if (step == 1)
          x = CLAMP (x, edge, person->width - edge);

        if (x < edge || x > person->width - edge ||
            fabs (x - middle) < 0.42 * person->rect.width)
          continue;

        copies[n].x       = x;
        /*  who is farther away stands higher in the photo  */
        copies[n].y       = person->cut_bottom ?
                            person->height :
                            bottom - 0.3 * (1.0 - scale) * person->rect.height;
        copies[n].scale   = scale;
        copies[n].mirror  = get_mirror (person, ! side, (step + side) % 2);
        copies[n].opacity = 1.0;
        n++;
      }

  return n;
}

/*  Around the head and the shoulders  */
static gint
place_ghosts (const Person *person,
              Copy         *copies)
{
  /*  from the person: the middle, the top, in its width and height  */
  static const struct
  {
    gdouble  x, y, scale;
    gboolean mirror;
    gdouble  opacity;
  } places[] =
  {
    { -0.66, -0.01, 0.86, TRUE,  0.74 },
    {  0.66, -0.04, 0.88, FALSE, 0.74 },
    { -0.52,  0.30, 0.74, FALSE, 0.62 },
    {  0.56,  0.27, 0.76, TRUE,  0.62 },
    {  0.10, -0.20, 0.72, TRUE,  0.52 }
  };
  gdouble middle = person->rect.x + person->rect.width / 2.0;
  gint    n      = 0;
  gint    i;

  for (i = 0; i < G_N_ELEMENTS (places); i++)
    {
      gdouble width  = person->rect.width  * places[i].scale;
      gdouble height = person->rect.height * places[i].scale;
      gdouble x      = middle + places[i].x * person->rect.width;
      gdouble top    = person->rect.y + places[i].y * person->rect.height;

      x = CLAMP (x, 0.3 * width, person->width - 0.3 * width);

      /*  no room above the head, or next to it  */
      if (top < -0.04 * person->height ||
          (fabs (places[i].x) > 0.3 && fabs (x - middle) < 0.3 * person->rect.width))
        continue;

      copies[n].x       = x;
      copies[n].y       = top + height;
      copies[n].scale   = places[i].scale;
      copies[n].mirror  = get_mirror (person, places[i].x < 0.0, places[i].mirror);
      copies[n].opacity = places[i].opacity;
      n++;
    }

  return n;
}

/*  Below the night and the fisheye, above everything of the photo  */
static gint
get_people_index (GimpImage *image)
{
  GimpLayer *night = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_NIGHT);
  GimpLayer *lens  = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FISHEYE);

  if (night)
    {
      /*  it has two layers, this has to be below both  */
      GList *list;
      gint   index = 0;
      gint   i     = 0;

      for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list), i++)
        if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_NIGHT))
          index = i + 1;

      return index;
    }

  return lens ? gimp_item_get_index (GIMP_ITEM (lens)) + 1 :
                gimp_image_get_portrait_index (image);
}

static void
add_people (GimpImage    *image,
            GeglBuffer   *subject,
            const Person *person,
            const Copy   *copies,
            gint          n,
            GimpScene     scene)
{
  GimpLayer   *self;
  GimpLayer   *front;
  GeglBuffer  *picture;
  gint         index;
  gint         i;

  self    = gimp_image_new_subject_layer (image, subject, _("In front"),
                                          GIMP_PHOTO_JOB_FRONT, TRUE);
  picture = gimp_drawable_get_buffer (GIMP_DRAWABLE (self));

  /*  clones behind ghosts are hard to look at  */
  remove_all (image, GIMP_PHOTO_JOB_CLONE);
  remove_all (image, GIMP_PHOTO_JOB_PHANTOM);

  index = get_people_index (image);
  front = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FRONT);

  /*  one who is in front of a text stays there  */
  if (front && gimp_item_get_index (GIMP_ITEM (front)) >= index)
    {
      index = gimp_item_get_index (GIMP_ITEM (front));
      gimp_image_remove_layer (image, front, TRUE, NULL);
      front = NULL;
    }

  /*  the farthest first, each one goes on top of it  */
  for (i = n - 1; i >= 0; i--)
    {
      GimpLayer *layer = scene == GIMP_SCENE_CLONES ?
                         new_clone (image, picture, person, &copies[i], i + 1) :
                         new_ghost (image, picture, person, &copies[i], i + 1);

      gimp_image_add_layer (image, layer, NULL, index, TRUE);
    }

  if (front)
    g_object_unref (g_object_ref_sink (self));
  else
    gimp_image_add_layer (image, self, NULL, index, TRUE);
}

/*  How light the surroundings are, from 0 to 100: of 100 pixels, 97 are darker.
 *  And how light the person is.
 */
static void
get_light (GeglBuffer *photo,
           GeglBuffer *subject,
           gfloat     *around,
           gfloat     *person)
{
  gint    width, height;
  gfloat *pixels = get_small (photo, babl_format ("CIE Lab alpha float"), 4,
                              SMALL_SIZE, &width, &height);
  gfloat *mask   = get_small (subject, babl_format ("Y float"), 1,
                              SMALL_SIZE, &width, &height);
  gint    count[2][101] = { { 0, }, };
  gint    sum[2]        = { 0, };
  gfloat *result[2]     = { around, person };
  gint    i, k;

  for (i = 0; i < width * height; i++)
    if (pixels[4 * i + 3] > 0.5f)
      {
        k = mask[i] > 0.5f;
        count[k][(gint) CLAMP (pixels[4 * i], 0.0f, 100.0f)]++;
        sum[k]++;
      }

  for (k = 0; k < 2; k++)
    {
      gint n = 0;

      for (i = 0; i < 100 && n <= sum[k] * (k ? 0.5 : 0.97); i++)
        n += count[k][i];

      *result[k] = sum[k] ? i : 50.0f;
    }

  g_free (mask);
  g_free (pixels);
}

/*  Daylight becomes night: the sky nearly black and blue. In a photo which is dark
 *  already the lamps stay light.
 */
static gchar *
make_night_table (gfloat around)
{
  const Babl *lab   = babl_format ("CIE Lab float");
  const Babl *rgb   = babl_format ("R'G'B' float");
  GString    *text  = g_string_new (NULL);
  gfloat      light = CLAMP (around, 25.0f, 100.0f);
  gfloat      night = 15.0f + 9.0f * (1.0f - light / 100.0f);
  gint        r, g, b, c;

  g_string_append_printf (text, "LUT_3D_SIZE %d\n", LUT_SIZE);

  for (b = 0; b < LUT_SIZE; b++)
    for (g = 0; g < LUT_SIZE; g++)
      for (r = 0; r < LUT_SIZE; r++)
        {
          gfloat color[3] = { r / (LUT_SIZE - 1.0f), g / (LUT_SIZE - 1.0f),
                              b / (LUT_SIZE - 1.0f) };
          gfloat p[3];
          gfloat lamp;

          babl_process (babl_fish (rgb, lab), color, p, 1);
          p[0] = CLAMP (p[0], 0.0f, 100.0f);

          /*  only what is much lighter than everything else  */
          lamp = light < 88.0f ? smooth (light, 100.0f, p[0]) : 0.0f;

          p[0]  = night * powf (MIN (p[0], light) / light, 1.35f);
          p[0] += lamp * (88.0f - night);
          p[1] *= 0.45f + 0.5f * lamp;
          p[2]  = p[2] * (0.45f + 0.5f * lamp) +
                  (lamp * 16.0f - (1.0f - lamp) * 0.45f * p[0]);

          babl_process (babl_fish (lab, rgb), p, color, 1);

          for (c = 0; c < 3; c++)
            {
              gchar number[G_ASCII_DTOSTR_BUF_SIZE];

              g_ascii_formatd (number, sizeof (number), "%.5f",
                               CLAMP (color[c], 0.0f, 1.0f));
              g_string_append (text, number);
              g_string_append_c (text, c < 2 ? ' ' : '\n');
            }
        }

  return g_string_free (text, FALSE);
}

/*  Everybody the flash reaches: the person, and the clones  */
static void
add_clones_to_subject (GimpImage  *image,
                       GeglBuffer *subject)
{
  const Babl *y_format = babl_format ("Y float");
  const Babl *a_format = babl_format ("A float");
  GList      *list;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_CLONE) &&
        gimp_item_get_visible (list->data))
      {
        GeglBuffer    *buffer = gimp_drawable_get_buffer (list->data);
        GeglRectangle  rect;
        gfloat        *a, *b;
        gint           x, y, row, i;

        gimp_item_get_offset (list->data, &x, &y);
        rect.x      = x;
        rect.y      = y;
        rect.width  = gimp_item_get_width  (list->data);
        rect.height = gimp_item_get_height (list->data);

        if (! gegl_rectangle_intersect (&rect, &rect, gegl_buffer_get_extent (subject)))
          continue;

        a = g_new (gfloat, rect.width);
        b = g_new (gfloat, rect.width);

        for (row = 0; row < rect.height; row++)
          {
            GeglRectangle line = { rect.x, rect.y + row, rect.width, 1 };

            gegl_buffer_get (subject, &line, 1.0, y_format, a,
                             GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
            gegl_buffer_get (buffer,
                             GEGL_RECTANGLE (line.x - x, line.y - y, line.width, 1),
                             1.0, a_format, b, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

            /*  not their shadows  */
            for (i = 0; i < rect.width; i++)
              a[i] = MAX (a[i], smooth (0.5f, 1.0f, b[i]));

            gegl_buffer_set (subject, &line, 0, y_format, a, GEGL_AUTO_ROWSTRIDE);
          }

        g_free (a);
        g_free (b);
      }
}

static void
add_night_mask (GimpImage    *image,
                GimpLayer    *layer,
                GeglBuffer   *subject,
                const gfloat *near,
                gint          small_width,
                gint          small_height)
{
  GimpLayerMask *mask   = gimp_layer_create_mask (layer, GIMP_ADD_MASK_WHITE, NULL);
  GeglBuffer    *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (mask));
  const Babl    *format = babl_format ("Y float");
  gint           width  = gimp_image_get_width  (image);
  gint           height = gimp_image_get_height (image);
  gfloat        *row    = g_new (gfloat, width);
  gint           x, y;

  for (y = 0; y < height; y++)
    {
      gegl_buffer_get (subject, GEGL_RECTANGLE (0, y, width, 1), 1.0, format, row,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (x = 0; x < width; x++)
        {
          /*  the edge has some of the light sky in it, so it is dark, too  */
          gfloat person = smooth (0.2f, 0.95f, row[x]);

          if (near)
            {
              gfloat flash;

              get_between (near, small_width, small_height, 1,
                           (x + 0.5f) * small_width  / width,
                           (y + 0.5f) * small_height / height, &flash);
              row[x] = (1.0f - person) * (1.0f - 0.10f * flash);
            }
          else
            {
              row[x] = person;
            }
        }

      gegl_buffer_set (buffer, GEGL_RECTANGLE (0, y, width, 1), 0, format, row,
                       GEGL_AUTO_ROWSTRIDE);
    }

  g_free (row);
  gimp_layer_add_mask (layer, mask, FALSE, TRUE, NULL);
}

/*  The surroundings are dark, and the flash is on the person  */
static void
add_night (GimpImage  *image,
           GeglBuffer *subject)
{
  GeglBuffer *lit   = gegl_buffer_dup (subject);
  GeglBuffer *photo = gimp_image_render_plain_photo (image);
  GimpLayer  *night;
  GimpLayer  *flash;
  GimpLayer  *lens;
  gfloat      around, person;
  gfloat     *near;
  gfloat     *line;
  gchar      *table;
  gint        width, height, radius;
  gint        index, i;

  get_light (photo, subject, &around, &person);
  g_object_unref (photo);

  add_clones_to_subject (image, lit);

  /*  some of the flash falls on what is near  */
  near   = get_small (lit, babl_format ("Y float"), 1, SMALL_SIZE, &width, &height);
  line   = g_new (gfloat, MAX (width, height));
  radius = MAX (1, MAX (width, height) / 14);

  for (i = 0; i < 2 * height; i++)
    blur_line (near + (i / 2) * width, line, width, 1, radius);
  for (i = 0; i < 2 * width; i++)
    blur_line (near + i / 2, line, height, width, radius);
  g_free (line);

  remove_all (image, GIMP_PHOTO_JOB_NIGHT);

  lens  = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FISHEYE);
  index = lens ? gimp_item_get_index (GIMP_ITEM (lens)) + 1 :
                 gimp_image_get_portrait_index (image);

  table = make_night_table (around);
  night = gimp_adjustment_layer_new (image, _("Night"), "gimp:color-lookup",
                                     "gimp-tool-dodge");
  gimp_layer_set_photo_job (night, GIMP_PHOTO_JOB_NIGHT);
  gegl_node_set (get_node (night), "table", table, "name", "Night", NULL);
  gimp_image_add_layer (image, night, NULL, index, TRUE);
  add_night_mask (image, night, lit, near, width, height);
  g_free (table);

  /*  a person in the shade gets more of it  */
  flash = gimp_adjustment_layer_new (image, _("Flash"), "gimp:light-color",
                                     "gimp-tool-dodge");
  gimp_layer_set_photo_job (flash, GIMP_PHOTO_JOB_NIGHT);
  gegl_node_set (get_node (flash),
                 "exposure",    CLAMP ((58.0 - person) / 30.0, 0.1, 0.9),
                 "contrast",    16.0,
                 "highlights", -12.0,
                 "blacks",     -12.0,
                 "temperature", -4.0,
                 NULL);
  gimp_image_add_layer (image, flash, NULL, index, TRUE);
  add_night_mask (image, flash, lit, NULL, 0, 0);

  g_free (near);
  g_object_unref (lit);
}

typedef struct
{
  const guint16 *pixels;      /*  "R'aG'aB'aA"                                */
  GeglBuffer    *dest;
  const Babl    *format;
  gint           width;
  gint           height;
  gdouble        radius;      /*  of the round picture                        */
  gdouble        near;        /*  of the photo for each of it, in the middle  */
  gdouble        far_x;       /*  what comes on top of that towards the edge  */
  gdouble        far_y;
  gdouble        look_x;      /*  the middle of the lens looks here           */
  gdouble        look_y;
} Lens;

static inline void
lens_add_pixel (const Lens *lens,
                gdouble     x,
                gdouble     y,
                gint        channel,
                gfloat     *sum)
{
  const guint16 *a, *b;
  gint           x0, y0, dx, c, last;
  gfloat         fx, fy;

  x  = CLAMP (x - 0.5, 0.0, lens->width  - 1.0);
  y  = CLAMP (y - 0.5, 0.0, lens->height - 1.0);
  x0 = x;
  y0 = y;
  fx = x - x0;
  fy = y - y0;
  dx = x0 + 1 < lens->width ? 4 : 0;
  a  = lens->pixels + 4 * ((gsize) y0 * lens->width + x0);
  b  = y0 + 1 < lens->height ? a + 4 * (gsize) lens->width : a;

  /*  the green one also takes how much there is  */
  last = channel == 1 ? 3 : channel;

  for (c = channel; c <= last; c += 2)
    sum[c] += ((a[c] * (1.0f - fx) + a[c + dx] * fx) * (1.0f - fy) +
               (b[c] * (1.0f - fx) + b[c + dx] * fx) * fy) / 65535.0f;
}

static void
lens_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  const Lens *lens = data;
  gfloat     *row  = g_new (gfloat, (gsize) lens->width * 4);
  gdouble     soft = MAX (1.5 / lens->radius, 0.012);
  gint        x, y, i, c;

  for (y = offset; y < offset + size; y++)
    {
      for (x = 0; x < lens->width; x++)
        {
          gfloat  *p   = row + 4 * x;
          gdouble  mx  = (x + 0.5 - lens->width  / 2.0) / lens->radius;
          gdouble  my  = (y + 0.5 - lens->height / 2.0) / lens->radius;
          gdouble  far = sqrt (mx * mx + my * my);
          gfloat   light;
          gint     n;

          p[0] = p[1] = p[2] = 0.0f;
          p[3] = 1.0f;

          if (far >= 1.0)
            continue;

          /*  many pixels of the photo become one near the edge  */
          n = far > 0.45 ? 3 : 2;
          p[3] = 0.0f;

          for (i = 0; i < n * n; i++)
            {
              gdouble ux = mx + ((i % n + 0.5) / n - 0.5) / lens->radius;
              gdouble uy = my + ((i / n + 0.5) / n - 0.5) / lens->radius;
              gdouble r  = MIN (sqrt (ux * ux + uy * uy), 1.0);
              gdouble in = (1.0 - r * r) * (1.0 - r * r);
              gdouble sx = ux * (lens->near + lens->far_x * r * r);
              gdouble sy = uy * (lens->near + lens->far_y * r * r);

              /*  a real lens breaks red and blue a little differently  */
              for (c = 0; c < 3; c++)
                {
                  gdouble g = 1.0 + (c - 1) * 0.004 * r * r;

                  lens_add_pixel (lens,
                                  lens->width  / 2.0 + sx * g + lens->look_x * in,
                                  lens->height / 2.0 + sy * g + lens->look_y * in,
                                  c, p);
                }
            }

          light = (1.0f - 0.35f * smooth (0.72f, 1.0f, far)) *
                  (1.0f - smooth (1.0f - soft, 1.0f, far)) / (n * n);

          for (c = 0; c < 3; c++)
            p[c] *= light;

          /*  black behind it  */
          p[3] = 1.0f;
        }

      gegl_buffer_set (lens->dest, GEGL_RECTANGLE (0, y, lens->width, 1), 0,
                       lens->format, row, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (row);
}

/*  How everything from the layer @index down looks  */
static GeglBuffer *
render_below (GimpImage *image,
              gint       index)
{
  GimpImage  *copy = gimp_image_duplicate_to_read (image);
  GeglBuffer *buffer;
  gint        i;

  gimp_image_undo_disable (copy);

  for (i = 0; i < index; i++)
    gimp_image_remove_layer (copy, gimp_image_get_layer_iter (copy)->data, FALSE, NULL);

  gimp_projection_draw_now (gimp_image_get_projection (copy), NULL);
  buffer = gegl_buffer_dup (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (copy))));
  g_object_unref (copy);

  return buffer;
}

static GimpLayer *
add_fisheye (GimpImage  *image,
             GeglBuffer *subject)
{
  GimpLayer  *layer;
  GeglBuffer *photo;
  const Babl *format;
  guint16    *pixels;
  Lens        lens = { 0, };
  Person      person;
  gint        index;

  remove_all (image, GIMP_PHOTO_JOB_FISHEYE);

  index = gimp_image_get_portrait_index (image);
  photo = render_below (image, index);

  lens.width  = gimp_image_get_width  (image);
  lens.height = gimp_image_get_height (image);
  /*  the whole photo is in it, and nothing in the middle is wider than high  */
  lens.radius = MIN (lens.width, lens.height) * 0.54;
  lens.near   = lens.radius / LENS_ZOOM;
  lens.far_x  = lens.width  / 2.0 - lens.near;
  lens.far_y  = lens.height / 2.0 - lens.near;

  /*  the head comes near the middle, so it is the largest  */
  if (subject && get_person (subject, &person))
    {
      gdouble limit = 0.18 * MIN (lens.width, lens.height);

      lens.look_x = 0.6 * (person.rect.x + person.rect.width / 2.0 - lens.width / 2.0);
      lens.look_y = 0.6 * (person.rect.y + MIN (person.rect.height * 0.25,
                                                person.rect.width  * 0.5) -
                           lens.height / 2.0);
      lens.look_x = CLAMP (lens.look_x, -limit, limit);
      lens.look_y = CLAMP (lens.look_y, -limit, limit);
    }

  layer = gimp_layer_new (image, lens.width, lens.height,
                          gimp_image_get_layer_format (image, TRUE),
                          _("Fisheye"), GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_FISHEYE);

  format = gimp_drawable_get_format (GIMP_DRAWABLE (layer));
  pixels = g_new (guint16, (gsize) lens.width * lens.height * 4);
  gegl_buffer_get (photo, GEGL_RECTANGLE (0, 0, lens.width, lens.height), 1.0,
                   babl_format_with_space ("R'aG'aB'aA u16", format), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  g_object_unref (photo);

  lens.pixels = pixels;
  lens.dest   = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  lens.format = babl_format_with_space ("R'aG'aB'aA float", format);

  gegl_parallel_distribute_range (lens.height, 4.0, lens_rows, &lens);
  g_free (pixels);

  gimp_image_add_layer (image, layer, NULL, index, TRUE);

  return layer;
}


/*  public functions  */

gboolean
gimp_scene_needs_subject (GimpScene scene)
{
  return scene != GIMP_SCENE_FISHEYE;
}

GimpLayer *
gimp_image_set_scene (GimpImage *image,
                      GimpScene  scene)
{
  const gchar *undo[] =
  {
    C_("undo-type", "Clones"),
    C_("undo-type", "Flash at Night"),
    C_("undo-type", "Fisheye"),
    C_("undo-type", "Ghosts")
  };
  const gchar *jobs[] =
  {
    GIMP_PHOTO_JOB_CLONE, GIMP_PHOTO_JOB_NIGHT,
    GIMP_PHOTO_JOB_FISHEYE, GIMP_PHOTO_JOB_PHANTOM
  };
  GeglBuffer *subject;
  Person      person;
  Copy        copies[MAX_COPIES];
  gint        n = 0;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (scene <= GIMP_SCENE_PHANTOM, NULL);

  subject = gimp_image_get_subject (image);

  if (! subject && gimp_scene_needs_subject (scene))
    return NULL;

  if (subject)
    clean_subject (subject);

  if (scene == GIMP_SCENE_CLONES || scene == GIMP_SCENE_PHANTOM)
    {
      if (get_person (subject, &person))
        n = scene == GIMP_SCENE_CLONES ? place_clones (&person, copies) :
                                         place_ghosts (&person, copies);

      /*  the person covers the whole photo  */
      if (n == 0)
        {
          g_object_unref (subject);
          return NULL;
        }
    }

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD, undo[scene]);

  gimp_image_make_rgb (image);

  if (n > 0)
    add_people (image, subject, &person, copies, n, scene);

  /*  what is above has to fit to it again  */
  if (scene == GIMP_SCENE_NIGHT_FLASH ||
      (n > 0 &&
       gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_NIGHT)))
    add_night (image, subject);

  if (scene == GIMP_SCENE_FISHEYE ||
      gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FISHEYE))
    add_fisheye (image, subject);

  if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
    gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

  gimp_image_undo_group_end (image);

  g_clear_object (&subject);

  return gimp_image_find_photo_job (image, jobs[scene]);
}
