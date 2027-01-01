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

/* gimpimage-auto-edit.c — Whole edits of a photo in one step.
 *
 * exports: see gimpimage-auto-edit.h
 * used_by: see gimpimage-auto-edit.h
 * rules:   see gimpimage-auto-edit.h. How strong an edit is depends on the
 *          photo: a good one is hardly changed.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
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

#include "gegl/gimp-gegl-apply-operation.h"

#include "gegl/gimp-gegl-mask-combine.h"
#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "gimpadjustmentlayer.h"
#include "gimpchannel.h"
#include "gimpcontext.h"
#include "gimpdrawablefilter.h"
#include "gimpimage.h"
#include "gimpimage-auto-edit.h"
#include "gimpimage-duplicate.h"
#include "gimpimage-frames.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-transform.h"
#include "gimpimage-undo.h"
#include "gimpimage-undo-push.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimplayermask.h"
#include "gimppickable.h"
#include "gimpprojection.h"
#include "gimpturn.h"

#include "gimp-intl.h"


/*  the photo is measured at this size  */
#define STATS_SIZE    320

/*  Which edit it is, for the layer with the light  */
#define EDIT_PARASITE "gimpcraft-auto-edit"

#define HIDDEN_KEY    "gimpcraft-before-hidden"

#define TILT_SIZE     640     /*  of the photo, to find the horizon  */
#define TILT_LIMIT    12.0    /*  degrees                            */
#define LUT_SIZE      33


typedef struct
{
  const gchar *name;
  gfloat       tone;      /*  how much of the correction for this photo  */
  gfloat       balance;
  gfloat       add[GIMP_LIGHT_N_VALUES];
} Edit;

static const Edit edits[GIMP_AUTO_EDIT_N] =
{
  /*                               exp   con   hi    sh   wh   bl   temp tint vib  sat  cla  haze even */
  { N_("Natural edit"),  1.0,  1.0, { 0,     6,    0,    0,   0,   0,   0,   0,   8,   0,   8,   0 } },
  { N_("Portrait edit"), 0.9,  0.8, { 0.12,  0,  -15,   18,   0,   6,   7,   2,  10,  -4, -14,   0 } },
  { N_("Landscape edit"),1.0,  0.8, { 0,    12,  -35,   22,   8,  -8,   3,   0,  34,   4,  32,  22 } },
  { N_("Food edit"),     1.0,  0.9, { 0.18, 12,  -10,   16,   8,  -4,   8,   3,  26,   6,  16,   0 } },
  { N_("Night edit"),    0.55, 0.5, { 0.25, 10,  -55,   34,   0, -14,  -4,   0,  14,   0,  14,   8 } },
  { N_("Punchy edit"),   1.0,  0.8, { 0.05, 34,  -12,   10,  12, -20,   0,   0,  30,  10,  26,   6 } },
  { N_("Product edit"),  1.0,  1.3, { 0.30, 10,    0,   14,  34,  -4,   0,   0,   6,   0,  14,   0 } },
  { N_("Old photo edit"),1.25, 1.5, { 0,    16,    0,    0,   0,   0,   0,   0,  22,   8,  12,   0 } },
  { N_("Document edit"), 0.0,  0.0, { 0,    60,    0,    0,  80, -70,   0,   0,   0, -100,  0,   0, 100 } }
};


/*  private functions  */

static GeglNode *
get_node (GimpLayer *layer)
{
  GimpDrawableFilter *filter;

  if (! GIMP_IS_ADJUSTMENT_LAYER (layer))
    return NULL;

  filter = gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer));

  return filter ? gimp_drawable_filter_get_operation (filter) : NULL;
}

static void
push_settings_undo (GimpLayer   *layer,
                    const gchar *text)
{
  gimp_image_undo_push_filter_modified (gimp_item_get_image (GIMP_ITEM (layer)),
                                        text, GIMP_DRAWABLE (layer),
                                        gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer)));
}

static void
settings_changed (GimpLayer *layer)
{
  gimp_drawable_filter_apply (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer)),
                              NULL);
}

static void
set_number (GimpLayer   *layer,
            const gchar *name,
            gint         number,
            gboolean     push_undo)
{
  GimpParasite *parasite;
  gchar         text[16];

  g_snprintf (text, sizeof (text), "%d", number);
  parasite = gimp_parasite_new (name,
                                GIMP_PARASITE_PERSISTENT |
                                GIMP_PARASITE_UNDOABLE,
                                strlen (text) + 1, text);
  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, push_undo);
  gimp_parasite_free (parasite);
}

static gint
get_number (GimpLayer   *layer,
            const gchar *name)
{
  const GimpParasite *parasite = gimp_item_parasite_find (GIMP_ITEM (layer), name);
  guint32             size;
  const gchar        *data;

  if (! parasite)
    return -1;

  data = gimp_parasite_get_data (parasite, &size);

  return size > 0 && data[size - 1] == '\0' ? atoi (data) : -1;
}

typedef gboolean (* LeaveOutFunc) (GimpLayer *layer);

static gboolean
is_not_plain (GimpLayer *layer)
{
  return (gimp_layer_is_decoration (layer)                             ||
          gimp_layer_is_scene (layer)                                  ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_LIGHT)       ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_LOOK)        ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_MATCH)       ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_COLOR_POP)   ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_FRONT)       ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_FACES)       ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_PORTRAIT)    ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_CLOTHES));
}

/*  For the subject, its colors have to stay the same  */
static gboolean
is_not_picture (GimpLayer *layer)
{
  return (gimp_layer_is_decoration (layer)                             ||
          (gimp_layer_is_scene (layer) &&
           ! gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_NIGHT))   ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_FRONT)       ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER)     ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_BORDER));
}

static gboolean
is_not_below_scene (GimpLayer *layer)
{
  return is_not_picture (layer) || gimp_layer_is_scene (layer);
}

static GeglBuffer *
render_without (GimpImage    *image,
                LeaveOutFunc  leave_out)
{
  GimpImage  *copy = gimp_image_duplicate_to_read (image);
  GeglBuffer *buffer;
  GList      *layers;
  GList      *list;

  gimp_image_undo_disable (copy);

  layers = g_list_copy (gimp_image_get_layer_iter (copy));

  for (list = layers; list; list = g_list_next (list))
    if (leave_out (list->data))
      gimp_image_remove_layer (copy, list->data, FALSE, NULL);

  g_list_free (layers);

  gimp_projection_draw_now (gimp_image_get_projection (copy), NULL);
  buffer = gegl_buffer_dup (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (copy))));

  g_object_unref (copy);

  return buffer;
}

/*  Not larger than @size, free the pixels. Without GEGL_BUFFER_FILTER_BOX, see
 *  get_small() in gimpimage-match-light.c
 */
static gfloat *
get_small (GeglBuffer *buffer,
           const Babl *format,
           gint        n_components,
           gint        size,
           gint       *width,
           gint       *height,
           gdouble    *scale)
{
  gint     full_width  = gegl_buffer_get_width  (buffer);
  gint     full_height = gegl_buffer_get_height (buffer);
  gfloat  *pixels;

  *scale  = MIN (1.0, (gdouble) size / MAX (full_width, full_height));
  *width  = MAX (1, (gint) (full_width  * *scale));
  *height = MAX (1, (gint) (full_height * *scale));

  pixels = g_new (gfloat, (gsize) *width * *height * n_components);
  gegl_buffer_get (buffer,
                   GEGL_RECTANGLE (gegl_buffer_get_x (buffer) * *scale,
                                   gegl_buffer_get_y (buffer) * *scale,
                                   *width, *height),
                   *scale, format, pixels,
                   GEGL_AUTO_ROWSTRIDE,
                   GEGL_ABYSS_CLAMP);

  return pixels;
}

static gint
compare_floats (gconstpointer a,
                gconstpointer b)
{
  gfloat x = *(const gfloat *) a;
  gfloat y = *(const gfloat *) b;

  return x < y ? -1 : x > y;
}

GeglBuffer *
gimp_image_get_subject (GimpImage *image)
{
  GimpChannel         *selection  = gimp_image_get_mask (image);
  GimpLayer           *background = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BACKGROUND);
  GimpLayer           *gray       = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_COLOR_POP);
  GimpLayer           *front      = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FRONT);
  GimpLayer           *flash      = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_NIGHT);
  GimpLayer           *photo      = gimp_image_get_photo (image);
  GimpLayer           *layer      = NULL;
  const GeglRectangle  canvas     = { 0, 0, gimp_image_get_width  (image),
                                            gimp_image_get_height (image) };
  GeglBuffer          *src;
  GeglBuffer          *dest;
  const Babl          *format     = babl_format ("Y float");
  gboolean             invert     = FALSE;
  gint                 x          = 0;
  gint                 y          = 0;
  gfloat              *row;
  gint                 i, j;

  if (! gimp_channel_is_empty (selection))
    {
      src = gimp_drawable_get_buffer (GIMP_DRAWABLE (selection));
    }
  else
    {
      if (background && gimp_layer_get_mask (background))
        {
          layer  = background;
          invert = TRUE;
        }
      else if (photo && gimp_layer_get_mask (photo))
        {
          layer = photo;
        }
      else if (gray && gimp_layer_get_mask (gray))
        {
          layer  = gray;
          invert = TRUE;
        }
      else if (front)
        {
          layer  = front;
          format = babl_format ("A float");
        }
      /*  the upper one is the flash, which is on the subject  */
      else if (flash && gimp_layer_get_mask (flash))
        {
          layer = flash;
        }

      if (! layer)
        return NULL;

      src = gimp_drawable_get_buffer (layer == front ?
                                      GIMP_DRAWABLE (layer) :
                                      GIMP_DRAWABLE (gimp_layer_get_mask (layer)));
      gimp_item_get_offset (GIMP_ITEM (layer), &x, &y);
    }

  dest = gegl_buffer_new (&canvas, babl_format ("Y float"));
  row  = g_new (gfloat, canvas.width);

  for (i = 0; i < canvas.height; i++)
    {
      gegl_buffer_get (src, GEGL_RECTANGLE (-x, i - y, canvas.width, 1), 1.0,
                       format, row,
                       GEGL_AUTO_ROWSTRIDE,
                       invert ? GEGL_ABYSS_WHITE : GEGL_ABYSS_NONE);
      if (invert)
        for (j = 0; j < canvas.width; j++)
          row[j] = 1.0f - row[j];

      gegl_buffer_set (dest, GEGL_RECTANGLE (0, i, canvas.width, 1), 0,
                       babl_format ("Y float"), row, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (row);

  return dest;
}

GimpLayer *
gimp_image_new_subject_layer (GimpImage   *image,
                              GeglBuffer  *subject,
                              const gchar *name,
                              const gchar *job,
                              gboolean     below_scene)
{
  GeglBuffer         *picture = render_without (image,
                                                below_scene ? is_not_below_scene :
                                                              is_not_picture);
  GimpLayer          *layer;
  GeglBufferIterator *iter;
  const Babl         *format;

  layer = gimp_layer_new (image,
                          gimp_image_get_width  (image),
                          gimp_image_get_height (image),
                          gimp_image_get_layer_format (image, TRUE),
                          name, GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));
  gimp_layer_set_photo_job (layer, job);

  format = babl_format_with_space ("R'G'B'A float",
                                   gimp_drawable_get_format (GIMP_DRAWABLE (layer)));

  iter = gegl_buffer_iterator_new (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                                   NULL, 0, format,
                                   GEGL_ACCESS_WRITE, GEGL_ABYSS_NONE, 3);
  gegl_buffer_iterator_add (iter, picture, NULL, 0, format,
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);
  gegl_buffer_iterator_add (iter, subject, NULL, 0, babl_format ("Y float"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat       *d = iter->items[0].data;
      const gfloat *s = iter->items[1].data;
      const gfloat *m = iter->items[2].data;
      gint          n = iter->length;

      for (; n--; d += 4, s += 4, m++)
        {
          d[0] = s[0];
          d[1] = s[1];
          d[2] = s[2];
          /*  a photo that is cut out has less there already  */
          d[3] = MIN (s[3], *m);
        }
    }

  g_object_unref (picture);

  return layer;
}

/*  Below the border, above everything else  */
static gint
get_index_below_border (GimpImage *image)
{
  GimpLayer *border = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BORDER);

  return border ? gimp_item_get_index (GIMP_ITEM (border)) + 1 : 0;
}


/*  public functions  */

GeglBuffer *
gimp_image_render_plain_photo (GimpImage *image)
{
  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  return render_without (image, is_not_plain);
}

void
gimp_photo_stats_get (const gfloat   *pixels,
                      gint            n_pixels,
                      GimpPhotoStats *stats)
{
  gfloat  *light = g_new (gfloat, MAX (1, n_pixels));
  gfloat  *least = g_new (gfloat, MAX (1, n_pixels));
  gdouble  strong = 0.0;
  gdouble  red    = 0.0;
  gdouble  green  = 0.0;
  gdouble  sum    = 0.0;
  gint     n      = 0;
  gint     n_gray = 0;
  gint     i;

  memset (stats, 0, sizeof (GimpPhotoStats));

  for (i = 0; i < n_pixels; i++, pixels += 4)
    {
      gfloat r   = CLAMP (pixels[0], 0.0f, 1.0f);
      gfloat g   = CLAMP (pixels[1], 0.0f, 1.0f);
      gfloat b   = CLAMP (pixels[2], 0.0f, 1.0f);
      gfloat max = MAX (MAX (r, g), b);
      gfloat min = MIN (MIN (r, g), b);

      /*  what was cut out does not count  */
      if (pixels[3] < 0.5f)
        continue;

      light[n]  = 0.2126f * r + 0.7152f * g + 0.0722f * b;
      least[n]  = min;
      strong   += max - min;

      /*  what could be gray, and is not cut off at one end  */
      if (max - min < 0.22f && light[n] > 0.15f && max < 0.97f)
        {
          red   += r - b;
          green += g - 0.5 * (r + b);
          sum   += light[n];
          n_gray++;
        }

      n++;
    }

  if (n > 0)
    {
      qsort (light, n, sizeof (gfloat), compare_floats);
      qsort (least, n, sizeof (gfloat), compare_floats);

      stats->dark[0]  = light[n / 100];
      stats->dark[1]  = light[n / 20];
      stats->middle   = light[n / 2];
      stats->light[0] = light[n * 19 / 20];
      stats->light[1] = light[n - 1 - n / 100];
      stats->haze     = least[n / 10];
      stats->strong   = strong / n;

      /*  if hardly anything is gray, the colors are most likely right  */
      if (n_gray > n / 6)
        {
          stats->warm  = red   / sum;
          stats->green = green / sum;
        }
    }

  g_free (light);
  g_free (least);
}

void
gimp_auto_edit_get_values (GimpAutoEdit          edit,
                           const GimpPhotoStats *stats,
                           GimpLightColorValues *values)
{
  const Edit *e = &edits[CLAMP (edit, 0, GIMP_AUTO_EDIT_N - 1)];
  gdouble    *v = values->v;
  gdouble     middle, white;
  gint        i;

  memset (values, 0, sizeof (GimpLightColorValues));

  middle = CLAMP (stats->middle, 0.02, 0.98);

  /*  most of the way to the usual light, a dark photo may be meant to be dark  */
  if (middle < 0.42)
    {
      gdouble goal = middle + 0.6 * (0.45 - middle);

      v[GIMP_LIGHT_EXPOSURE] = 2.2 * log2 (log (1.0 - goal) / log (1.0 - middle));
      v[GIMP_LIGHT_EXPOSURE] = MIN (v[GIMP_LIGHT_EXPOSURE], 2.2);
    }
  else if (middle > 0.64)
    {
      gdouble goal = middle + 0.4 * (0.58 - middle);

      v[GIMP_LIGHT_EXPOSURE] = MAX (2.2 * log2 (goal / middle), -0.8);
    }

  if (stats->dark[1] < 0.12)
    v[GIMP_LIGHT_SHADOWS] = (0.12 - stats->dark[1]) / 0.12 * 30.0;

  if (stats->light[0] > 0.88)
    v[GIMP_LIGHT_HIGHLIGHTS] = (stats->light[0] - 0.88) / 0.12 * -40.0;

  /*  how light the lightest is after the exposure  */
  white = stats->light[1];
  if (v[GIMP_LIGHT_EXPOSURE] > 0.0)
    white = 1.0 - pow (1.0 - MIN (white, 1.0), pow (2.0, v[GIMP_LIGHT_EXPOSURE] / 2.2));
  else
    white *= pow (2.0, v[GIMP_LIGHT_EXPOSURE] / 2.2);

  if (white < 0.94 && white > 0.05)
    v[GIMP_LIGHT_WHITES] = MIN ((1.0 - white / 0.96) / 0.25, 0.9) * 80.0;

  if (stats->dark[0] > 0.04)
    v[GIMP_LIGHT_BLACKS] = MIN ((stats->dark[0] - 0.03) / 0.15, 1.0) * -75.0;

  if (stats->haze > 0.24)
    v[GIMP_LIGHT_DEHAZE] = MIN ((stats->haze - 0.22) * 110.0, 35.0);

  v[GIMP_LIGHT_VIBRANCE] = CLAMP (22.0 - stats->strong * 70.0, 0.0, 18.0);

  for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
    v[i] *= e->tone;

  /*  Not all of it: the light of an evening is golden  */
  v[GIMP_LIGHT_TEMPERATURE] = CLAMP (stats->warm / 0.42 * -65.0,
                                     -45.0, 45.0) * e->balance;
  v[GIMP_LIGHT_TINT]        = CLAMP (stats->green / 0.16 * 60.0,
                                     -45.0, 45.0) * e->balance;

  for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
    {
      gdouble limit = gimp_light_color_get_limit (i);

      v[i] = CLAMP (v[i] + e->add[i], -limit, limit);
    }
}

void
gimp_image_measure_auto_edit (GimpImage            *image,
                              GimpAutoEdit          edit,
                              GimpLightColorValues *values)
{
  GimpPhotoStats  stats;
  GeglBuffer     *photo;
  gfloat         *pixels;
  gdouble         scale;
  gint            w, h;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (edit < GIMP_AUTO_EDIT_N);
  g_return_if_fail (values != NULL);

  photo  = gimp_image_render_plain_photo (image);
  scale  = MIN (1.0, (gdouble) STATS_SIZE / MAX (gegl_buffer_get_width (photo),
                                                 gegl_buffer_get_height (photo)));
  w      = MAX (1, (gint) (gegl_buffer_get_width  (photo) * scale));
  h      = MAX (1, (gint) (gegl_buffer_get_height (photo) * scale));
  pixels = g_new (gfloat, w * h * 4);

  gegl_buffer_get (photo, GEGL_RECTANGLE (0, 0, w, h), scale,
                   babl_format ("R'G'B'A float"), pixels,
                   GEGL_AUTO_ROWSTRIDE,
                   GEGL_ABYSS_CLAMP);
  gimp_photo_stats_get (pixels, w * h, &stats);
  gimp_auto_edit_get_values (edit, &stats, values);

  g_free (pixels);
  g_object_unref (photo);
}

GimpLayer *
gimp_image_get_auto_edit (GimpImage            *image,
                          gint                 *edit,
                          GimpLightColorValues *values)
{
  GimpLayer *layer;
  GeglNode  *node;
  gint       i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_LIGHT);
  node  = layer ? get_node (layer) : NULL;

  if (edit)
    *edit = node ? get_number (layer, EDIT_PARASITE) : -1;

  if (values)
    {
      memset (values, 0, sizeof (GimpLightColorValues));

      if (node)
        for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
          gegl_node_get (node, gimp_light_color_get_name (i), &values->v[i], NULL);
    }

  return node ? layer : NULL;
}

/*  In a design with picture areas only the pictures are made better: its
 *  colors and words stay as they were made.
 */
static void
keep_to_pictures (GimpImage *image,
                  GimpLayer *layer)
{
  GList         *layers = gimp_image_get_layer_list (image);
  GimpLayerMask *mask   = NULL;
  GList         *list;

  for (list = layers; list; list = g_list_next (list))
    {
      GimpLayerMask *frame_mask;
      gint           off_x, off_y;

      if (! gimp_layer_is_frame (list->data))
        continue;

      if (! mask)
        mask = gimp_layer_create_mask (layer, GIMP_ADD_MASK_BLACK, NULL);

      frame_mask = gimp_layer_get_mask (list->data);
      gimp_item_get_offset (GIMP_ITEM (frame_mask), &off_x, &off_y);

      gimp_gegl_mask_combine_buffer (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                                     gimp_drawable_get_buffer (GIMP_DRAWABLE (frame_mask)),
                                     GIMP_CHANNEL_OP_ADD, off_x, off_y);
    }

  g_list_free (layers);

  if (mask)
    gimp_layer_add_mask (layer, mask, FALSE, TRUE, NULL);
}

GimpLayer *
gimp_image_set_auto_edit (GimpImage                  *image,
                          gint                        edit,
                          const GimpLightColorValues *values)
{
  GimpLayer   *layer;
  const gchar *name;
  gint         i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (edit < GIMP_AUTO_EDIT_N, NULL);

  layer = gimp_image_get_auto_edit (image, NULL, NULL);

  if (! values)
    {
      if (layer)
        gimp_image_remove_layer (image, layer, TRUE, NULL);

      return NULL;
    }

  name = edit < 0 ? _("Light and color") : gettext (edits[edit].name);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "One-Click Edit"));

  if (layer)
    {
      push_settings_undo (layer, NULL);
      gimp_item_rename (GIMP_ITEM (layer), name, NULL);
      set_number (layer, EDIT_PARASITE, edit, TRUE);
    }
  else
    {
      gimp_image_make_rgb (image);

      layer = gimp_adjustment_layer_new (image, name, "gimp:light-color",
                                         "gimp-tool-exposure");
      gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_LIGHT);
      set_number (layer, EDIT_PARASITE, edit, FALSE);
      gimp_image_add_layer (image, layer, NULL,
                            gimp_image_get_portrait_index (image), TRUE);

      keep_to_pictures (image, layer);
    }

  for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
    gegl_node_set (get_node (layer),
                   gimp_light_color_get_name (i), values->v[i],
                   NULL);
  settings_changed (layer);

  gimp_image_undo_group_end (image);

  return layer;
}

void
gimp_image_set_light_value (GimpImage           *image,
                            GimpLightColorValue  value,
                            gdouble              amount,
                            gboolean             push_undo)
{
  GimpLayer *layer;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (value < GIMP_LIGHT_N_VALUES);

  layer = gimp_image_get_auto_edit (image, NULL, NULL);

  if (! layer)
    {
      GimpLightColorValues values = { { 0.0, } };

      values.v[value] = amount;
      gimp_image_set_auto_edit (image, -1, &values);
      return;
    }

  if (push_undo)
    push_settings_undo (layer, C_("undo-type", "Light and Color"));

  gegl_node_set (get_node (layer), gimp_light_color_get_name (value), amount, NULL);
  settings_changed (layer);
}

/*  How well edges line up when they are looked at from this angle: the rows of
 *  a level horizon are either full or empty
 */
static gdouble
get_alignment (const gfloat *points,
               gint          n_points,
               gdouble       angle,
               gfloat       *bins,
               gint          n_bins)
{
  gfloat  s   = sin (gimp_deg_to_rad (angle));
  gfloat  c   = cos (gimp_deg_to_rad (angle));
  gdouble sum = 0.0;
  gint    i;

  memset (bins, 0, n_bins * sizeof (gfloat));

  for (i = 0; i < n_points; i++, points += 3)
    {
      gfloat place = points[1] * c - points[0] * s + n_bins / 2;
      gint   bin   = place;
      gfloat part  = place - bin;

      if (bin < 0 || bin + 1 >= n_bins)
        continue;

      bins[bin]     += points[2] * (1.0f - part);
      bins[bin + 1] += points[2] * part;
    }

  for (i = 0; i < n_bins; i++)
    sum += SQR ((gdouble) bins[i]);

  return sum;
}

gboolean
gimp_image_find_tilt (GimpImage *image,
                      gdouble   *angle)
{
  const gint  n_steps = 2 * TILT_LIMIT / 0.25 + 1;
  GeglBuffer *photo;
  gfloat     *light;
  gfloat     *points;
  gfloat     *bins;
  gdouble    *scores;
  gdouble    *sorted;
  gdouble     scale;
  gdouble     best   = 0.0;
  gdouble     finest = 0.0;
  gboolean    found;
  gint        width, height;
  gint        n_points = 0;
  gint        x, y, i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  *angle = 0.0;

  photo = gimp_image_render_plain_photo (image);
  light = get_small (photo, babl_format ("Y' float"), 1, TILT_SIZE,
                     &width, &height, &scale);
  g_object_unref (photo);

  points = g_new (gfloat, (gsize) width * height * 3);

  /*  Only edges which are nearly level or nearly upright. The upright ones are
   *  turned by 90 degrees, so that all say the same.
   */
  for (y = 1; y < height - 1; y++)
    for (x = 1; x < width - 1; x++)
      {
        const gfloat *p  = light + y * width + x;
        gfloat        gx = (p[1 - width] + 2.0f * p[1] + p[1 + width] -
                            p[-1 - width] - 2.0f * p[-1] - p[-1 + width]) / 4.0f;
        gfloat        gy = (p[width - 1] + 2.0f * p[width] + p[width + 1] -
                            p[-width - 1] - 2.0f * p[-width] - p[-width + 1]) / 4.0f;
        gfloat       *q  = points + 3 * n_points;

        if (MAX (ABS (gx), ABS (gy)) < 0.05f)
          continue;

        if (ABS (gy) > 3.0f * ABS (gx))
          {
            q[0] = x - width  / 2.0f;
            q[1] = y - height / 2.0f;
            q[2] = MIN (ABS (gy), 0.25f);
            n_points++;
          }
        else if (ABS (gx) > 3.0f * ABS (gy))
          {
            q[0] = y - height / 2.0f;
            q[1] = width / 2.0f - x;
            q[2] = MIN (ABS (gx), 0.25f) * 0.8f;
            n_points++;
          }
      }

  bins   = g_new (gfloat, 2 * TILT_SIZE);
  scores = g_new (gdouble, n_steps);

  for (i = 0; i < n_steps; i++)
    {
      scores[i] = get_alignment (points, n_points, -TILT_LIMIT + i * 0.25,
                                 bins, 2 * TILT_SIZE);
      if (scores[i] > best)
        {
          best   = scores[i];
          *angle = -TILT_LIMIT + i * 0.25;
        }
    }

  sorted = g_memdup2 (scores, n_steps * sizeof (gdouble));
  for (i = 1; i < n_steps; i++)
    for (x = i; x > 0 && sorted[x] < sorted[x - 1]; x--)
      {
        gdouble swap = sorted[x];

        sorted[x]     = sorted[x - 1];
        sorted[x - 1] = swap;
      }

  /*  clearly better than most other angles, and not only at the limit  */
  found = (n_points > (width + height) / 4          &&
           best > 1.18 * sorted[n_steps / 2]        &&
           ABS (*angle) < TILT_LIMIT - 0.3);

  if (found)
    {
      gdouble middle = *angle;

      for (i = -8; i <= 8; i++)
        {
          gdouble score = get_alignment (points, n_points, middle + i * 0.04,
                                         bins, 2 * TILT_SIZE);
          if (score > finest)
            {
              finest = score;
              *angle = middle + i * 0.04;
            }
        }

      /*  a line which goes down to the right has to be turned back  */
      *angle = - *angle;
    }

  g_free (sorted);
  g_free (scores);
  g_free (bins);
  g_free (points);
  g_free (light);

  return found;
}

void
gimp_image_straighten (GimpImage   *image,
                       GimpContext *context,
                       gdouble      angle)
{
  gdouble             width  = gimp_image_get_width  (image);
  gdouble             height = gimp_image_get_height (image);
  const GimpTurnFrame middle = { width / 2.0, height / 2.0,
                                 width / 2.0, height / 2.0 };
  const GimpTurnFrame full   = { 0.0, 0.0, width, height };
  gdouble             t      = gimp_turn_get_limit (width, height, angle,
                                                    middle, full);
  gint                x, y;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  /*  the largest frame with the same shape  */
  x = ceil (width  / 2.0 * (1.0 - t));
  y = ceil (height / 2.0 * (1.0 - t));

  gimp_image_crop_turned (image, context, angle, x, y,
                          MAX (1, (gint) width  - 2 * x),
                          MAX (1, (gint) height - 2 * y),
                          GIMP_INTERPOLATION_CUBIC, TRUE, NULL);
}

/*  The mean and the spread of the colors in Lab, and how light they are  */
typedef struct
{
  gfloat mean[3];
  gfloat spread[3];
  gfloat light[21];     /*  every 5 of 100  */
} Colors;

static gboolean
get_colors (GeglBuffer *photo,
            Colors     *colors)
{
  gfloat  *pixels;
  gfloat  *light;
  gdouble  sum[3]    = { 0.0, };
  gdouble  square[3] = { 0.0, };
  gdouble  scale;
  gint     width, height;
  gint     n = 0;
  gint     i, c;

  pixels = get_small (photo, babl_format ("CIE Lab alpha float"), 4, 320,
                      &width, &height, &scale);
  light  = g_new (gfloat, width * height);

  for (i = 0; i < width * height; i++)
    {
      const gfloat *p = pixels + 4 * i;

      if (p[3] < 0.5f)
        continue;

      light[n++] = p[0];
      for (c = 0; c < 3; c++)
        {
          sum[c]    += p[c];
          square[c] += SQR ((gdouble) p[c]);
        }
    }

  if (n > 0)
    {
      qsort (light, n, sizeof (gfloat), compare_floats);

      for (i = 0; i <= 20; i++)
        colors->light[i] = light[MIN (n - 1, n * i / 20)];

      for (c = 0; c < 3; c++)
        {
          colors->mean[c]   = sum[c] / n;
          colors->spread[c] = sqrt (MAX (0.0, square[c] / n - SQR (sum[c] / n)));
        }
    }

  g_free (light);
  g_free (pixels);

  return n > 0;
}

/*  Every color of a photo becomes one of a table, as in a .cube file  */
static gchar *
make_match_table (const Colors *from,
                  const Colors *to)
{
  const Babl *lab  = babl_format ("CIE Lab float");
  const Babl *rgb  = babl_format ("R'G'B' float");
  GString    *text = g_string_new (NULL);
  gfloat      curve[21];
  gfloat      factor[3];
  gint        r, g, b, i, c;

  for (c = 1; c < 3; c++)
    factor[c] = CLAMP ((to->spread[c] + 2.0f) / (from->spread[c] + 2.0f), 0.5f, 1.7f);

  /*  only most of the light: a night does not become a day  */
  for (i = 0; i <= 20; i++)
    curve[i] = from->light[i] + 0.7f * (to->light[i] - from->light[i]);

  g_string_append_printf (text, "LUT_3D_SIZE %d\n", LUT_SIZE);

  for (b = 0; b < LUT_SIZE; b++)
    for (g = 0; g < LUT_SIZE; g++)
      for (r = 0; r < LUT_SIZE; r++)
        {
          gfloat color[3] = { r / (LUT_SIZE - 1.0f), g / (LUT_SIZE - 1.0f),
                              b / (LUT_SIZE - 1.0f) };
          gfloat p[3];
          gfloat light, weight;

          babl_process (babl_fish (rgb, lab), color, p, 1);
          light = CLAMP (p[0], 0.0f, 100.0f);

          /*  through 0 and 100, black stays black and white stays white  */
          i = 0;
          while (i < 21 && from->light[i] < light)
            i++;

          {
            gfloat x0 = i > 0  ? from->light[i - 1] : 0.0f;
            gfloat y0 = i > 0  ? curve[i - 1]       : 0.0f;
            gfloat x1 = i < 21 ? from->light[i]     : 100.0f;
            gfloat y1 = i < 21 ? curve[i]           : 100.0f;

            p[0] = x1 - x0 > 0.01f ? y0 + (y1 - y0) * (light - x0) / (x1 - x0) : y1;
          }

          /*  no color in the darkest and the lightest  */
          weight = CLAMP (MIN (light, 100.0f - light) / 12.0f, 0.0f, 1.0f);

          for (c = 1; c < 3; c++)
            {
              gfloat value = (p[c] - from->mean[c]) * factor[c] + to->mean[c];

              p[c] += (value - p[c]) * weight * 0.9f;
            }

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

GimpLayer *
gimp_image_match_colors (GimpImage   *image,
                         GeglBuffer  *other,
                         const gchar *name)
{
  GimpLayer  *layer;
  GimpLayer  *old;
  GeglBuffer *photo;
  Colors      from = { { 0.0f, }, };
  Colors      to   = { { 0.0f, }, };
  gchar      *table;
  gboolean    good;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (other), NULL);

  photo = gimp_image_render_plain_photo (image);
  good  = get_colors (photo, &from) && get_colors (other, &to);
  g_object_unref (photo);

  if (! good)
    return NULL;

  table = make_match_table (&from, &to);
  old   = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_MATCH);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Match Colors"));

  if (old)
    gimp_image_remove_layer (image, old, TRUE, NULL);

  gimp_image_make_rgb (image);

  layer = gimp_adjustment_layer_new (image, _("Matched colors"),
                                     "gimp:color-lookup",
                                     "gimp-tool-color-balance");
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_MATCH);
  gegl_node_set (get_node (layer),
                 "table", table,
                 "name",  name,
                 NULL);
  gimp_image_add_layer (image, layer, NULL,
                        gimp_image_get_portrait_index (image), TRUE);

  gimp_image_undo_group_end (image);

  g_free (table);

  return layer;
}

gboolean
gimp_image_has_subject (GimpImage *image)
{
  GimpLayer *gray;
  GimpLayer *flash;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  gray  = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_COLOR_POP);
  flash = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_NIGHT);

  return (! gimp_channel_is_empty (gimp_image_get_mask (image)) ||
          gimp_image_photo_is_cut_out (image)                   ||
          gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FRONT) ||
          (gray  && gimp_layer_get_mask (gray))                 ||
          (flash && gimp_layer_get_mask (flash)));
}

GimpLayer *
gimp_image_color_pop (GimpImage *image)
{
  GeglBuffer    *subject;
  GimpLayer     *layer;
  GimpLayer     *old;
  GimpLayerMask *mask;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  subject = gimp_image_get_subject (image);
  if (! subject)
    return NULL;

  old = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_COLOR_POP);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Color Pop"));

  if (old)
    gimp_image_remove_layer (image, old, TRUE, NULL);

  gimp_image_make_rgb (image);

  layer = gimp_adjustment_layer_new (image, _("Gray surroundings"),
                                     "gimp:light-color",
                                     "gimp-tool-desaturate");
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_COLOR_POP);
  gegl_node_set (get_node (layer), "saturation", -100.0, NULL);
  gimp_image_add_layer (image, layer, NULL,
                        gimp_image_get_portrait_index (image), TRUE);

  mask = gimp_layer_create_mask (layer, GIMP_ADD_MASK_WHITE, NULL);
  gegl_buffer_copy (subject, NULL, GEGL_ABYSS_NONE,
                    gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)), NULL);
  gimp_channel_invert (GIMP_CHANNEL (mask), FALSE);
  gimp_layer_add_mask (layer, mask, FALSE, TRUE, NULL);

  if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
    gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

  gimp_image_undo_group_end (image);

  g_object_unref (subject);

  return layer;
}

/*  Where the letters of a text are, its box can be much larger  */
static gboolean
get_letters (GimpItem      *item,
             GeglRectangle *rect)
{
  gint    width  = gimp_item_get_width  (item);
  gint    height = gimp_item_get_height (item);
  guchar *alpha  = g_new (guchar, (gsize) width * height);
  gint    x1     = width;
  gint    y1     = height;
  gint    x2     = -1;
  gint    y2     = -1;
  gint    x, y;

  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (item)),
                   GEGL_RECTANGLE (0, 0, width, height), 1.0,
                   babl_format ("A u8"), alpha,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      if (alpha[(gsize) y * width + x] > 127)
        {
          x1 = MIN (x1, x);
          x2 = MAX (x2, x);
          y1 = MIN (y1, y);
          y2 = MAX (y2, y);
        }

  g_free (alpha);

  rect->x      = gimp_item_get_offset_x (item) + x1;
  rect->y      = gimp_item_get_offset_y (item) + y1;
  rect->width  = x2 - x1 + 1;
  rect->height = y2 - y1 + 1;

  return x2 >= x1;
}

/*  How much of it the subject would hide, if it was at @y  */
static gdouble
get_hidden (GeglBuffer          *subject,
            const GeglRectangle *rect,
            gint                 y)
{
  gfloat  *row = g_new (gfloat, rect->width);
  gdouble  sum = 0.0;
  gint     i, x;

  for (i = 0; i < 12; i++)
    {
      gegl_buffer_get (subject,
                       GEGL_RECTANGLE (rect->x, y + rect->height * (2 * i + 1) / 24,
                                       rect->width, 1),
                       1.0, babl_format ("Y float"), row,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (x = 0; x < rect->width; x++)
        sum += row[x];
    }

  g_free (row);

  return sum / (12 * rect->width);
}

/*  A text which is completely behind someone can't be seen. Then it becomes as
 *  wide as the photo, and goes where only a part of it is hidden, which is
 *  usually behind the head.
 */
static void
place_text_behind (GimpImage  *image,
                   GeglBuffer *subject)
{
  GimpItem      *item    = NULL;
  gint           width   = gimp_image_get_width  (image);
  gint           height  = gimp_image_get_height (image);
  gint           best    = height / 40;
  gdouble        closest = G_MAXDOUBLE;
  gdouble        scale;
  GeglRectangle  rect;
  GList         *list;
  gint           y;

  for (list = gimp_image_get_layer_iter (image); list && ! item; list = g_list_next (list))
    if (gimp_item_is_text_layer (list->data) &&
        gimp_item_get_visible (list->data)   &&
        ! gimp_item_is_content_locked (list->data, NULL))
      item = list->data;

  if (! item || ! get_letters (item, &rect) ||
      get_hidden (subject, &rect, rect.y) < 0.6)
    return;

  /*  long words, but not letters as high as the photo  */
  scale = MIN (0.92 * width / rect.width, 0.3 * height / rect.height);

  if (rect.width < 0.7 * width && scale > 1.05)
    {
      GimpText *text = gimp_text_layer_get_text (GIMP_TEXT_LAYER (item));

      /*  the box would break the line  */
      gimp_text_layer_set (GIMP_TEXT_LAYER (item), _("Text Size"),
                           "font-size", text->font_size * scale,
                           "box-mode",  GIMP_TEXT_BOX_DYNAMIC,
                           NULL);

      if (! get_letters (item, &rect))
        return;
    }

  gimp_item_translate (item, (width - rect.width) / 2 - rect.x, 0, TRUE);
  rect.x = (width - rect.width) / 2;

  for (y = height / 40; y + rect.height <= height; y += MAX (1, height / 60))
    {
      gdouble distance = fabs (get_hidden (subject, &rect, y) - 0.28);

      if (distance < closest - 0.01)
        {
          closest = distance;
          best    = y;
        }
    }

  gimp_item_translate (item, 0, best - rect.y, TRUE);
}

/*  A copy of the subject above the texts  */
GimpLayer *
gimp_image_bring_to_front (GimpImage *image)
{
  GeglBuffer *subject;
  GimpLayer  *layer;
  GimpLayer  *old;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  subject = gimp_image_get_subject (image);
  if (! subject)
    return NULL;

  old = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FRONT);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Bring to Front"));

  layer = gimp_image_new_subject_layer (image, subject, _("In front of the text"),
                                        GIMP_PHOTO_JOB_FRONT, FALSE);

  if (old)
    gimp_image_remove_layer (image, old, TRUE, NULL);

  place_text_behind (image, subject);

  gimp_image_add_layer (image, layer, NULL, get_index_below_border (image), TRUE);

  if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
    gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

  gimp_image_undo_group_end (image);

  g_object_unref (subject);

  return layer;
}

/*  The subject with a white edge, and nothing around it  */
GimpLayer *
gimp_image_make_sticker (GimpImage *image)
{
  GeglBuffer    *subject;
  GeglBuffer    *grown;
  GimpLayer     *layer;
  GimpLayer     *edge;
  GeglColor     *white;
  GimpLayerMask *mask;
  GList         *list;
  gint           size;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  subject = gimp_image_get_subject (image);
  if (! subject)
    return NULL;

  size = MAX (2, MIN (gimp_image_get_width  (image),
                      gimp_image_get_height (image)) / 55);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Make Sticker"));

  layer = gimp_image_new_subject_layer (image, subject, _("Sticker"),
                                        GIMP_PHOTO_JOB_STICKER, FALSE);

  edge = gimp_layer_new (image,
                         gimp_image_get_width  (image),
                         gimp_image_get_height (image),
                         gimp_image_get_layer_format (image, TRUE),
                         _("Edge of the sticker"), GIMP_OPACITY_OPAQUE,
                         gimp_image_get_default_new_layer_mode (image));
  gimp_layer_set_photo_job (edge, GIMP_PHOTO_JOB_STICKER);
  white = gegl_color_new ("white");
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (edge)),
                         NULL, white);
  g_object_unref (white);

  /*  everything else is only hidden  */
  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_item_get_visible (list->data) &&
        ! gimp_layer_is_decoration (list->data))
      gimp_item_set_visible (list->data, FALSE, TRUE);

  gimp_image_add_layer (image, edge, NULL,
                        gimp_image_get_portrait_index (image), TRUE);
  gimp_image_add_layer (image, layer, NULL,
                        gimp_item_get_index (GIMP_ITEM (edge)), TRUE);

  /*  a little too large, then softer, so that the edge is round  */
  mask  = gimp_layer_create_mask (edge, GIMP_ADD_MASK_WHITE, NULL);
  grown = gegl_buffer_new (gegl_buffer_get_extent (subject), babl_format ("Y float"));
  gimp_gegl_apply_grow (subject, NULL, NULL, grown, NULL, size, size);
  gimp_gegl_apply_gaussian_blur (grown, NULL, NULL,
                                 gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                                 NULL, size / 5.0, size / 5.0,
                                 GAUSSIAN_BLUR_ABYSS_CLAMP);
  g_object_unref (grown);
  gimp_layer_add_mask (edge, mask, FALSE, TRUE, NULL);

  if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
    gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

  gimp_image_undo_group_end (image);

  g_object_unref (subject);

  return layer;
}

void
gimp_image_show_before (GimpImage *image,
                        gboolean   before)
{
  GList *hidden;
  GList *list;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  hidden = g_object_get_data (G_OBJECT (image), HIDDEN_KEY);

  if (before && ! hidden)
    {
      GimpLayer *photo = gimp_image_get_photo (image);

      if (! photo)
        return;

      for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
        if (list->data != photo && gimp_item_get_visible (list->data))
          {
            hidden = g_list_prepend (hidden, g_object_ref (list->data));
            gimp_item_set_visible (list->data, FALSE, FALSE);
          }

      g_object_set_data (G_OBJECT (image), HIDDEN_KEY, hidden);
    }
  else if (! before && hidden)
    {
      g_object_set_data (G_OBJECT (image), HIDDEN_KEY, NULL);

      for (list = hidden; list; list = g_list_next (list))
        if (gimp_item_is_attached (list->data))
          gimp_item_set_visible (list->data, TRUE, FALSE);

      g_list_free_full (hidden, g_object_unref);
    }
  else
    {
      return;
    }

  gimp_image_flush (image);
}
