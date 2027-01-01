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

/* gimpimage-photo-jobs.c — What Easy Mode does to photos, as layers.
 *
 * exports: see gimpimage-photo-jobs.h
 * used_by: app/display/gimpeasypanel.c, app/tests/test-photo-jobs.c
 * related: app/operations/gimpportrait.h, app/operations/gimpphotolook.h,
 * rules:   see gimpimage-photo-jobs.h. From top to bottom: texts and other
 *          things of the user, the border, the look, the portrait layers, the
 *          new background, the photo, the blurred edge.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | portrait jobs | created
 */

#include "config.h"

#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-gegl-apply-operation.h"
#include "gegl/gimp-gegl-loops.h"

#include "operations/gimpphotolook.h"
#include "operations/gimpportrait.h"

#include "gimpmaskarea.h"

#include "path/gimpvectorlayer.h"

#include "text/gimptextlayer.h"

#include "gimpadjustmentlayer.h"
#include "gimpchannel.h"
#include "gimpcontext.h"
#include "gimpdrawable.h"
#include "gimpdrawablefilter.h"
#include "gimpimage.h"
#include "gimpimage-convert-type.h"
#include "gimpimage-duplicate.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-resize.h"
#include "gimpimage-undo.h"
#include "gimpimage-undo-push.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimplayermask.h"
#include "gimppickable.h"
#include "gimpprojection.h"

#include "gimp-intl.h"


/*  The mark of a layer, its text is one of the GIMP_PHOTO_JOB_ words  */
#define JOB_PARASITE  "gimpcraft-photo-job"

/*  How much a background is blurred, for the layers with that job  */
#define BLUR_PARASITE "gimpcraft-background-blur"

/*  So many small pixels for the deviation of a blur look like all of them  */
#define BLUR_DETAIL   4.0



/*  private functions  */

void
gimp_layer_set_photo_job (GimpLayer   *layer,
                          const gchar *job)
{
  GimpParasite *parasite = gimp_parasite_new (JOB_PARASITE,
                                              GIMP_PARASITE_PERSISTENT |
                                              GIMP_PARASITE_UNDOABLE,
                                              strlen (job) + 1, job);

  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, FALSE);
  gimp_parasite_free (parasite);
}

gboolean
gimp_layer_has_photo_job (GimpLayer   *layer,
                          const gchar *job)
{
  const GimpParasite *parasite;
  const gchar        *data;
  guint32             size;

  parasite = gimp_item_parasite_find (GIMP_ITEM (layer), JOB_PARASITE);
  if (! parasite)
    return FALSE;

  data = gimp_parasite_get_data (parasite, &size);

  return job == NULL || (size == strlen (job) + 1 &&
                         ! memcmp (data, job, size));
}

GimpLayer *
gimp_image_find_photo_job (GimpImage   *image,
                           const gchar *job)
{
  GList *list;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, job))
      return list->data;

  return NULL;
}

static gint
get_index (GimpLayer *layer)
{
  return layer ? gimp_item_get_index (GIMP_ITEM (layer)) : 0;
}

/*  What the user puts on the photo: a text, a shape or something painted  */
gboolean
gimp_layer_is_decoration (GimpLayer *layer)
{
  return (gimp_item_is_text_layer (GIMP_ITEM (layer))   ||
          gimp_item_is_vector_layer (GIMP_ITEM (layer)) ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_DRAWING) ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_PETALS)  ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER));
}

gboolean
gimp_layer_is_scene (GimpLayer *layer)
{
  return (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_CLONE)   ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_PHANTOM) ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_NIGHT)   ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_FISHEYE));
}

/*  Below the texts and the border, which keep their colors  */
gint
gimp_image_get_index_above_photos (GimpImage *image)
{
  GList *list;
  gint   index = 0;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    {
      if (! gimp_layer_is_decoration (list->data) &&
          ! gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BORDER))
        return index;

      index++;
    }

  return 0;
}

/*  Where the next portrait layer goes: below the look  */
gint
gimp_image_get_portrait_index (GimpImage *image)
{
  GimpLayer *look = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_LOOK);

  return look ? get_index (look) + 1 : gimp_image_get_index_above_photos (image);
}

/*  Texts and shapes keep their colors when they are above the effects. It also
 *  matters for the speed: below them everything has to be calculated again
 *  for each letter.
 */
gint
gimp_image_get_index_above_effects (GimpImage *image)
{
  GList *selected;
  GList *list;
  gint   index = 0;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), -1);

  selected = gimp_image_get_selected_layers (image);

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    {
      /*  it goes above the selected one anyway  */
      if (g_list_find (selected, list->data))
        return GIMP_IS_ADJUSTMENT_LAYER (list->data) ? index : -1;

      if (GIMP_IS_ADJUSTMENT_LAYER (list->data) ||
          gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_FACES))
        return index;

      index++;
    }

  return -1;
}

/*  Color needs an image that can have some  */
void
gimp_image_make_rgb (GimpImage *image)
{
  if (gimp_image_get_base_type (image) != GIMP_RGB)
    gimp_image_convert_type (image, GIMP_RGB, NULL, NULL, NULL);
}

/*  One of the operations of an adjustment layer. Does not end up in the undo
 *  history until the layer is added.
 */
static GimpLayer *
new_job_layer (GimpImage   *image,
               const gchar *name,
               const gchar *operation,
               const gchar *icon_name,
               const gchar *job)
{
  GimpLayer *layer = gimp_adjustment_layer_new (image, name, operation,
                                                icon_name);

  gimp_layer_set_photo_job (layer, job);

  return layer;
}

static GeglNode *
get_node (GimpLayer *layer)
{
  GimpDrawableFilter *filter;

  if (! GIMP_IS_ADJUSTMENT_LAYER (layer))
    return NULL;

  filter = gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer));

  return filter ? gimp_drawable_filter_get_operation (filter) : NULL;
}

static gint
get_int (GimpLayer   *layer,
         const gchar *property)
{
  GeglNode *node  = get_node (layer);
  gint      value = -1;

  if (node && gegl_node_find_property (node, property))
    gegl_node_get (node, property, &value, NULL);

  return value;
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

/*  How it looks, without what is above the photo and its background  */
GeglBuffer *
gimp_image_render_photo (GimpImage *image)
{
  GimpImage  *copy = gimp_image_duplicate_to_read (image);
  GeglBuffer *buffer;
  GList      *layers;
  GList      *list;

  gimp_image_undo_disable (copy);

  layers = g_list_copy (gimp_image_get_layer_iter (copy));

  for (list = layers; list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_LOOK)     ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_PORTRAIT) ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_CLOTHES)  ||
        gimp_layer_is_scene (list->data)                               ||
        gimp_layer_is_decoration (list->data))
      gimp_image_remove_layer (copy, list->data, FALSE, NULL);

  g_list_free (layers);

  gimp_projection_draw_now (gimp_image_get_projection (copy), NULL);
  buffer = gegl_buffer_dup (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (copy))));

  g_object_unref (copy);

  return buffer;
}

static GimpLayer *
new_layer (GimpImage   *image,
           const gchar *name,
           gint         width,
           gint         height)
{
  return gimp_layer_new (image, width, height,
                         gimp_image_get_layer_format (image, TRUE),
                         name, GIMP_OPACITY_OPAQUE,
                         gimp_image_get_default_new_layer_mode (image));
}

/*  Scales it until it covers @rect, and cuts off the rest  */
static void
cover_rect (GimpLayer           *layer,
            GimpContext         *context,
            const GeglRectangle *rect)
{
  GimpItem *item   = GIMP_ITEM (layer);
  gint      width  = gimp_item_get_width  (item);
  gint      height = gimp_item_get_height (item);
  gdouble   scale  = MAX ((gdouble) rect->width  / width,
                          (gdouble) rect->height / height);

  width  = MAX (rect->width,  (gint) RINT (width  * scale));
  height = MAX (rect->height, (gint) RINT (height * scale));

  if (width  != gimp_item_get_width  (item) ||
      height != gimp_item_get_height (item))
    gimp_item_scale (item, width, height, 0, 0,
                     GIMP_INTERPOLATION_CUBIC, NULL);

  gimp_item_resize (item, context, GIMP_FILL_TRANSPARENT,
                    rect->width, rect->height,
                    - (width  - rect->width)  / 2,
                    - (height - rect->height) / 2);
  gimp_item_set_offset (item, rect->x, rect->y);
}

/*  The canvas without the border, and without the blurred edge  */
static GeglRectangle
get_content (GimpImage *image,
             gboolean   with_edge)
{
  GeglRectangle  canvas  = { 0, 0, gimp_image_get_width  (image),
                                   gimp_image_get_height (image) };
  GeglRectangle  content = { 0, };
  GList         *list;

  if (! gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BORDER) &&
      (with_edge || ! gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_EDGE)))
    return canvas;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    {
      GimpItem      *item = list->data;
      GeglRectangle  rect;

      /*  adjustment layers always cover everything  */
      if (GIMP_IS_ADJUSTMENT_LAYER (item)    ||
          gimp_item_is_text_layer (item)     ||
          gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BORDER)   ||
          (! with_edge && gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_EDGE)))
        continue;

      gimp_item_get_offset (item, &rect.x, &rect.y);
      rect.width  = gimp_item_get_width  (item);
      rect.height = gimp_item_get_height (item);

      if (content.width == 0)
        content = rect;
      else
        gegl_rectangle_bounding_box (&content, &content, &rect);
    }

  if (! gegl_rectangle_intersect (&content, &content, &canvas))
    return canvas;

  return content;
}

/*  Adds the layer where the photo is not. That is what is not selected, or the
 *  same as for the background before.
 */
static void
add_background (GimpImage *image,
                GimpLayer *layer)
{
  GimpChannel   *selection = gimp_image_get_mask (image);
  GimpLayer     *photo     = gimp_image_get_photo (image);
  GimpLayer     *old       = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BACKGROUND);
  GimpLayerMask *mask      = NULL;
  gint           index;

  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_BACKGROUND);

  if (! gimp_channel_is_empty (selection))
    {
      mask = gimp_layer_create_mask (layer, GIMP_ADD_MASK_WHITE, NULL);
      gimp_gegl_buffer_copy (gimp_drawable_get_buffer (GIMP_DRAWABLE (selection)),
                             NULL, GEGL_ABYSS_NONE,
                             gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                             NULL);
      gimp_channel_invert (GIMP_CHANNEL (mask), FALSE);
    }
  else if (old && gimp_layer_get_mask (old))
    {
      GimpDrawable *old_mask = GIMP_DRAWABLE (gimp_layer_get_mask (old));
      gint          x, y;

      gimp_item_get_offset (GIMP_ITEM (old), &x, &y);

      mask = gimp_layer_create_mask (layer, GIMP_ADD_MASK_WHITE, NULL);
      gimp_gegl_buffer_copy (gimp_drawable_get_buffer (old_mask), NULL,
                             GEGL_ABYSS_NONE,
                             gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                             GEGL_RECTANGLE (x, y, 0, 0));
    }

  if (old)
    gimp_image_remove_layer (image, old, TRUE, NULL);

  /*  on top of the photo with a hole, or behind a photo that has holes  */
  index = get_index (photo);
  gimp_image_add_layer (image, layer, NULL, mask ? index : index + 1, TRUE);

  if (mask)
    gimp_layer_add_mask (layer, mask, FALSE, TRUE, NULL);

  if (! gimp_channel_is_empty (selection))
    gimp_channel_clear (selection, NULL, TRUE);
}


/*  public functions  */

gboolean
gimp_layer_is_portrait_layer (GimpLayer *layer,
                              gint       job)
{
  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  return (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_PORTRAIT) &&
          gimp_layer_get_mask (layer)                               &&
          get_int (layer, "job") == job);
}

GimpLayer *
gimp_image_find_portrait_layer (GimpImage *image,
                                gint       job)
{
  GList *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_layer_is_portrait_layer (list->data, job))
      return list->data;

  return NULL;
}

/*  Without a selection it does nothing until its mask is painted  */
GimpLayer *
gimp_image_add_portrait_layer (GimpImage   *image,
                               const gchar *name,
                               const gchar *icon_name,
                               gint         job,
                               gint         radius,
                               GeglColor   *color,
                               gdouble      opacity)
{
  GimpChannel *selection;
  GimpLayer   *layer;
  gboolean     empty;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  selection = gimp_image_get_mask (image);
  empty     = gimp_channel_is_empty (selection);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD, name);

  gimp_image_make_rgb (image);

  layer = new_job_layer (image, name, "gimp:portrait", icon_name, GIMP_PHOTO_JOB_PORTRAIT);

  gegl_node_set (get_node (layer),
                 "job",    job,
                 "radius", CLAMP (radius, 1, 200),
                 /*  the slider has to go far enough for a short night  */
                 "strength", job == GIMP_PORTRAIT_DARK_CIRCLES ? 2.0 : 1.0,
                 NULL);
  if (color)
    gegl_node_set (get_node (layer), "color", color, NULL);

  gimp_layer_set_opacity (layer, opacity, FALSE);

  gimp_image_add_layer (image, layer, NULL,
                        gimp_image_get_portrait_index (image), TRUE);

  gimp_layer_add_mask (layer,
                       gimp_layer_create_mask (layer,
                                               empty ? GIMP_ADD_MASK_BLACK :
                                                       GIMP_ADD_MASK_SELECTION,
                                               NULL),
                       TRUE, TRUE, NULL);

  gimp_image_undo_group_end (image);

  return layer;
}

void
gimp_portrait_layer_set_color (GimpLayer *layer,
                               GeglColor *color)
{
  g_return_if_fail (GIMP_IS_LAYER (layer));
  g_return_if_fail (GEGL_IS_COLOR (color));

  if (! get_node (layer))
    return;

  push_settings_undo (layer, C_("undo-type", "Choose Color"));
  gegl_node_set (get_node (layer), "color", color, NULL);
  settings_changed (layer);
}

/*  Returns NULL if it is another kind of layer, or a new color  */
GeglColor *
gimp_portrait_layer_get_color (GimpLayer *layer)
{
  GeglColor *color = NULL;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), NULL);

  if (get_node (layer))
    gegl_node_get (get_node (layer), "color", &color, NULL);

  return color;
}

void
gimp_portrait_layer_adjust_area (GimpLayer  *layer,
                                 GeglBuffer *base,
                                 gdouble     x,
                                 gdouble     y,
                                 gdouble     size,
                                 gdouble     soft,
                                 gdouble     unit,
                                 gboolean    push_undo)
{
  GimpMaskArea   area = { x, y, size, soft };
  GimpLayerMask *mask;
  GeglBuffer    *buffer;
  const Babl    *format;
  GeglRectangle  extent;
  GeglRectangle  rect;
  gfloat        *src;
  gfloat        *dest;
  gint           x1, y1, x2, y2, reach, column, row;

  g_return_if_fail (GIMP_IS_LAYER (layer));
  g_return_if_fail (GEGL_IS_BUFFER (base));

  mask = gimp_layer_get_mask (layer);
  if (! mask)
    return;

  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (mask));
  extent = *gegl_buffer_get_extent (buffer);
  format = babl_format ("Y float");

  if (push_undo)
    gimp_drawable_push_undo (GIMP_DRAWABLE (mask), C_("undo-type", "Change Area"),
                             NULL, extent.x, extent.y,
                             extent.width, extent.height);

  /*  where there is something in it  */
  x1  = extent.width;
  y1  = extent.height;
  x2  = y2 = -1;
  src = g_new (gfloat, extent.width);

  for (row = 0; row < extent.height; row++)
    {
      gegl_buffer_get (base, GEGL_RECTANGLE (0, row, extent.width, 1), 1.0,
                       format, src, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (column = 0; column < extent.width; column++)
        if (src[column] > 0.002f)
          {
            x1 = MIN (x1, column);
            x2 = MAX (x2, column);
            y1 = MIN (y1, row);
            y2 = row;
          }
    }
  g_free (src);

  gegl_buffer_clear (buffer, NULL);

  if (x2 >= x1)
    {
      reach = gimp_mask_area_get_reach (&area, unit,
                                        MAX (x2 - x1, y2 - y1) + 1);
      rect  = *GEGL_RECTANGLE (x1 - reach, y1 - reach,
                               x2 - x1 + 1 + 2 * reach,
                               y2 - y1 + 1 + 2 * reach);
      gegl_rectangle_intersect (&rect, &rect, &extent);

      src  = g_new (gfloat, (gsize) rect.width * rect.height);
      dest = g_new (gfloat, (gsize) rect.width * rect.height);

      gegl_buffer_get (base, &rect, 1.0, format, src,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      gimp_mask_area_apply (src, dest, rect.width, rect.height, &area, unit);
      gegl_buffer_set (buffer, &rect, 0, format, dest, GEGL_AUTO_ROWSTRIDE);

      g_free (dest);
      g_free (src);
    }

  gimp_drawable_update (GIMP_DRAWABLE (mask), 0, 0, -1, -1);
}

/*  Where two masks of the same size are not the same  */
static gboolean
get_difference (GeglBuffer    *a,
                GeglBuffer    *b,
                GeglRectangle *area)
{
  GeglBufferIterator *iter;
  const Babl         *format = babl_format ("Y float");
  gint                x1 = G_MAXINT, y1 = G_MAXINT;
  gint                x2 = G_MININT, y2 = G_MININT;

  iter = gegl_buffer_iterator_new (a, NULL, 0, format,
                                   GEGL_ACCESS_READ, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter, b, NULL, 0, format,
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      const GeglRectangle *roi = &iter->items[0].roi;
      const gfloat        *pa  = iter->items[0].data;
      const gfloat        *pb  = iter->items[1].data;
      gint                 x, y;

      for (y = 0; y < roi->height; y++, pa += roi->width, pb += roi->width)
        {
          if (! memcmp (pa, pb, roi->width * sizeof (gfloat)))
            continue;

          for (x = 0; x < roi->width; x++)
            if (pa[x] != pb[x])
              {
                x1 = MIN (x1, roi->x + x);
                x2 = MAX (x2, roi->x + x + 1);
              }

          y1 = MIN (y1, roi->y + y);
          y2 = MAX (y2, roi->y + y + 1);
        }
    }

  if (x2 <= x1)
    return FALSE;

  gegl_rectangle_set (area, x1, y1, x2 - x1, y2 - y1);

  return TRUE;
}

void
gimp_portrait_layer_set_area (GimpLayer *layer,
                              gboolean   everywhere)
{
  GimpImage     *image;
  GimpLayerMask *mask;

  g_return_if_fail (GIMP_IS_LAYER (layer));

  image = gimp_item_get_image (GIMP_ITEM (layer));
  mask  = gimp_layer_get_mask (layer);

  if (! mask)
    return;

  if (everywhere)
    {
      gimp_channel_all (GIMP_CHANNEL (mask), TRUE);
    }
  else
    {
      GimpLayerMask *new_mask;
      GeglRectangle  area;

      new_mask = gimp_layer_create_mask (layer, GIMP_ADD_MASK_SELECTION, NULL);

      /*  only that, or a stroke of the brush computes the whole photo again  */
      if (get_difference (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                          gimp_drawable_get_buffer (GIMP_DRAWABLE (new_mask)),
                          &area))
        {
          gimp_drawable_push_undo (GIMP_DRAWABLE (mask),
                                   C_("undo-type", "Choose Area"), NULL,
                                   area.x, area.y, area.width, area.height);
          gimp_gegl_buffer_copy (gimp_drawable_get_buffer (GIMP_DRAWABLE (new_mask)),
                                 &area, GEGL_ABYSS_NONE,
                                 gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                                 &area);
          gimp_drawable_update (GIMP_DRAWABLE (mask),
                                area.x, area.y, area.width, area.height);
        }

      g_object_ref_sink (new_mask);
      g_object_unref (new_mask);
    }

  gimp_image_flush (image);
}

gint
gimp_image_get_photo_look (GimpImage  *image,
                           GimpLayer **layer)
{
  GimpLayer *look;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), -1);

  look = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_LOOK);

  if (layer)
    *layer = look;

  return look ? get_int (look, "look") : -1;
}

GimpLayer *
gimp_image_set_photo_look (GimpImage   *image,
                           gint         look,
                           const gchar *name)
{
  GimpLayer *layer;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (look < GIMP_PHOTO_N_LOOKS, NULL);

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_LOOK);

  if (look < 0)
    {
      if (layer)
        gimp_image_remove_layer (image, layer, TRUE, NULL);

      return NULL;
    }

  if (layer && get_node (layer))
    {
      push_settings_undo (layer, C_("undo-type", "Choose Look"));
      gegl_node_set (get_node (layer), "look", look, NULL);
      settings_changed (layer);

      return layer;
    }

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Choose Look"));

  gimp_image_make_rgb (image);

  layer = new_job_layer (image, name, "gimp:photo-look", "gimp-effects",
                         GIMP_PHOTO_JOB_LOOK);
  gegl_node_set (get_node (layer), "look", look, NULL);
  gimp_image_add_layer (image, layer, NULL, gimp_image_get_index_above_photos (image),
                        TRUE);

  gimp_image_undo_group_end (image);

  return layer;
}

/*  The layer at the bottom that shows something and was not added by a job  */
GList *
gimp_image_get_photo_edits (GimpImage *image,
                            GimpLayer *photo)
{
  static const gchar * const jobs[] =
  {
    GIMP_PHOTO_JOB_PORTRAIT, GIMP_PHOTO_JOB_CLOTHES, GIMP_PHOTO_JOB_FACES,
    GIMP_PHOTO_JOB_BETTER_FACE, GIMP_PHOTO_JOB_BACKGROUND
  };
  GList *edits = NULL;
  GList *list;
  gint   i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_LAYER (photo), NULL);

  if (photo != gimp_image_get_photo (image))
    return NULL;

  for (list = gimp_image_get_layer_iter (image);
       list && list->data != photo;
       list = g_list_next (list))
    for (i = 0; i < G_N_ELEMENTS (jobs); i++)
      if (gimp_layer_has_photo_job (list->data, jobs[i]))
        {
          edits = g_list_prepend (edits, list->data);
          break;
        }

  return g_list_reverse (edits);
}

GimpLayer *
gimp_image_get_photo (GimpImage *image)
{
  GimpLayer *photo = NULL;
  GList     *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_item_get_visible (list->data)       &&
        ! gimp_layer_is_decoration (list->data)  &&
        ! GIMP_IS_ADJUSTMENT_LAYER (list->data)  &&
        ! gimp_layer_has_photo_job (list->data, NULL))
      photo = list->data;

  return photo;
}

GimpLayer *
gimp_image_get_drawing_layer (GimpImage *image)
{
  GimpLayer *layer;
  GList     *selected;
  GList     *list;
  gint       index = 0;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  selected = gimp_image_get_selected_layers (image);

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    {
      if (g_list_find (selected, list->data))
        break;

      if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_DRAWING) &&
          gimp_item_get_visible (list->data)                            &&
          ! gimp_item_is_content_locked (list->data, NULL))
        return list->data;
    }

  layer = gimp_layer_new (image,
                          gimp_image_get_width  (image),
                          gimp_image_get_height (image),
                          gimp_image_get_layer_format (image, TRUE),
                          _("Drawing"),
                          GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));

  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_DRAWING);

  /*  the border stays on top  */
  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    {
      if (! gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BORDER))
        break;

      index++;
    }

  gimp_image_add_layer (image, layer, NULL, index, TRUE);

  return layer;
}

gboolean
gimp_image_photo_is_cut_out (GimpImage *image)
{
  GimpLayer *photo      = gimp_image_get_photo (image);
  GimpLayer *background = gimp_image_find_photo_job (image,
                                                     GIMP_PHOTO_JOB_BACKGROUND);

  return (photo && (gimp_layer_get_mask (photo) ||
                    (background && gimp_layer_get_mask (background))));
}

/*  The blur of a background, calculated in a smaller size if it is a strong one.
 *  That looks the same, but it follows the slider also on large photos.
 */
typedef struct
{
  GeglBuffer    *photo;
  gint           photo_x, photo_y;   /*  where the result begins in it      */
  GeglBuffer    *matte;              /*  what is in front, or NULL          */
  gint           matte_x, matte_y;
  gboolean       inverted;           /*  the matte is what is not in front  */

  GeglBuffer    *dest;
  gint           width, height;

  gint           factor;
  gfloat        *small;              /*  premultiplied  */
  gint           small_width, small_height;
} Blur;

/*  Takes the subject out, otherwise its colors make a glowing edge around it.
 *  The place just around it still has some of them.
 */
static void
blur_shrink_rows (gsize    offset,
                  gsize    size,
                  gpointer data)
{
  Blur       *blur   = data;
  const Babl *format = babl_format_with_space ("RaGaBaA float",
                                               gegl_buffer_get_format (blur->photo));
  gint        f      = blur->factor;
  gfloat     *pixels = g_new (gfloat, (gsize) blur->width * f * 4);
  gfloat     *matte  = g_new0 (gfloat, (gsize) blur->width * f);
  gsize       row;

  for (row = offset; row < offset + size; row++)
    {
      gfloat       *dest   = blur->small + row * blur->small_width * 4;
      gint          y      = row * f;
      gint          height = MIN (f, blur->height - y);
      const gfloat *p      = pixels;
      const gfloat *m      = matte;
      gint          x, i, c;

      memset (dest, 0, sizeof (gfloat) * 4 * blur->small_width);

      gegl_buffer_get (blur->photo,
                       GEGL_RECTANGLE (blur->photo_x, blur->photo_y + y,
                                       blur->width, height),
                       1.0, format, pixels,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      if (blur->matte)
        gegl_buffer_get (blur->matte,
                         GEGL_RECTANGLE (blur->matte_x, blur->matte_y + y,
                                         blur->width, height),
                         1.0, babl_format ("Y float"), matte,
                         GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (i = 0; i < height; i++)
        for (x = 0; x < blur->width; x++, p += 4, m++)
          {
            gfloat *d    = dest + x / f * 4;
            gfloat  rest = 1.0f;

            if (blur->matte)
              {
                rest = CLAMP (1.0f - 1.6f * (blur->inverted ? 1.0f - *m : *m),
                              0.0f, 1.0f);
                rest = rest * rest + 1e-4f;
              }

            for (c = 0; c < 4; c++)
              d[c] += p[c] * rest;
          }

      for (x = 0; x < blur->small_width; x++)
        for (c = 0; c < 4; c++)
          dest[4 * x + c] /= height * MIN (f, blur->width - x * f);
    }

  g_free (pixels);
  g_free (matte);
}

static void
blur_enlarge_rows (gsize    offset,
                   gsize    size,
                   gpointer data)
{
  Blur       *blur   = data;
  const Babl *format = babl_format_with_space ("RGBA float",
                                               gegl_buffer_get_format (blur->photo));
  gfloat     *row    = g_new (gfloat, (gsize) blur->width * 4);
  gsize       y;

  for (y = offset; y < offset + size; y++)
    {
      gfloat        sy = CLAMP ((y + 0.5f) / blur->factor - 0.5f,
                                0.0f, blur->small_height - 1.0f);
      gint          y0 = sy;
      const gfloat *a  = blur->small + (gsize) y0 * blur->small_width * 4;
      const gfloat *b  = blur->small + (gsize) MIN (y0 + 1, blur->small_height - 1) *
                                       blur->small_width * 4;
      gint          x, c;

      sy -= y0;

      for (x = 0; x < blur->width; x++)
        {
          gfloat  sx = CLAMP ((x + 0.5f) / blur->factor - 0.5f,
                              0.0f, blur->small_width - 1.0f);
          gint    x0 = sx;
          gint    x1 = MIN (x0 + 1, blur->small_width - 1);
          gfloat *p  = row + 4 * x;

          sx -= x0;

          for (c = 0; c < 4; c++)
            p[c] = ((a[4 * x0 + c] * (1.0f - sx) + a[4 * x1 + c] * sx) * (1.0f - sy) +
                    (b[4 * x0 + c] * (1.0f - sx) + b[4 * x1 + c] * sx) * sy);

          for (c = 0; c < 3; c++)
            p[c] = p[3] > 1e-7f ? p[c] / p[3] : 0.0f;

          p[3] = 1.0f;
        }

      gegl_buffer_set (blur->dest, GEGL_RECTANGLE (0, y, blur->width, 1),
                       0, format, row, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (row);
}

/*  What the layer of a blurred background shows. What is in front of it is in
 *  the mask of the layer or of the photo.
 */
static GeglBuffer *
render_background_blur (GimpLayer *layer,
                        GimpLayer *photo,
                        gdouble    amount)
{
  Blur    blur = { 0, };
  gint    layer_x, layer_y;
  gint    photo_x, photo_y;
  gdouble deviation;

  gimp_item_get_offset (GIMP_ITEM (layer), &layer_x, &layer_y);
  gimp_item_get_offset (GIMP_ITEM (photo), &photo_x, &photo_y);

  blur.width   = gimp_item_get_width  (GIMP_ITEM (layer));
  blur.height  = gimp_item_get_height (GIMP_ITEM (layer));
  blur.photo   = gimp_drawable_get_buffer (GIMP_DRAWABLE (photo));
  blur.photo_x = layer_x - photo_x;
  blur.photo_y = layer_y - photo_y;
  blur.dest    = gegl_buffer_new (GEGL_RECTANGLE (0, 0, blur.width, blur.height),
                                  gimp_drawable_get_format (GIMP_DRAWABLE (layer)));

  if (gimp_layer_get_mask (layer))
    {
      blur.matte    = gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_layer_get_mask (layer)));
      blur.inverted = TRUE;
    }
  else if (gimp_layer_get_mask (photo))
    {
      blur.matte   = gimp_drawable_get_buffer (GIMP_DRAWABLE (gimp_layer_get_mask (photo)));
      blur.matte_x = blur.photo_x;
      blur.matte_y = blur.photo_y;
    }

  /*  finer steps for a soft blur, four times the recommended one at the end  */
  deviation  = MAX (1.5, MIN (blur.width, blur.height) * 0.014);
  deviation *= SQR (amount / GIMP_BACKGROUND_BLUR_DEFAULT);

  blur.factor       = MAX (1, (gint) (deviation / BLUR_DETAIL));
  blur.small_width  = (blur.width  + blur.factor - 1) / blur.factor;
  blur.small_height = (blur.height + blur.factor - 1) / blur.factor;
  blur.small        = g_new (gfloat,
                             (gsize) blur.small_width * blur.small_height * 4);

  gegl_parallel_distribute_range (blur.small_height, 1.0,
                                  blur_shrink_rows, &blur);

  if (deviation > 0.2)
    {
      const Babl          *format = babl_format ("RaGaBaA float");
      const GeglRectangle  rect   = { 0, 0, blur.small_width, blur.small_height };
      GeglBuffer          *src    = gegl_buffer_new (&rect, format);
      GeglBuffer          *dest   = gegl_buffer_new (&rect, format);

      gegl_buffer_set (src, &rect, 0, format, blur.small, GEGL_AUTO_ROWSTRIDE);
      gimp_gegl_apply_gaussian_blur (src, NULL, NULL, dest, NULL,
                                     deviation / blur.factor,
                                     deviation / blur.factor,
                                     GAUSSIAN_BLUR_ABYSS_CLAMP);
      gegl_buffer_get (dest, &rect, 1.0, format, blur.small,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      g_object_unref (src);
      g_object_unref (dest);
    }

  gegl_parallel_distribute_range (blur.height, 64.0, blur_enlarge_rows, &blur);

  g_free (blur.small);

  return blur.dest;
}

static void
set_blur_amount (GimpLayer *layer,
                 gdouble    amount,
                 gboolean   push_undo)
{
  GimpParasite *parasite;
  gchar         text[G_ASCII_DTOSTR_BUF_SIZE];

  g_ascii_formatd (text, sizeof (text), "%.4f", amount);

  parasite = gimp_parasite_new (BLUR_PARASITE,
                                GIMP_PARASITE_PERSISTENT |
                                GIMP_PARASITE_UNDOABLE,
                                strlen (text) + 1, text);
  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, push_undo);
  gimp_parasite_free (parasite);
}

GimpLayer *
gimp_image_blur_background (GimpImage *image,
                            gdouble    amount)
{
  GimpLayer  *photo;
  GimpLayer  *layer;
  GeglBuffer *blurred;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  photo  = gimp_image_get_photo (image);
  amount = CLAMP (amount, 0.0, 1.0);

  if (! photo)
    return NULL;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Blur Background"));

  layer = new_layer (image, _("Blurred background"),
                     gimp_image_get_width  (image),
                     gimp_image_get_height (image));
  set_blur_amount (layer, amount, FALSE);
  add_background (image, layer);

  /*  now it has the mask  */
  blurred = render_background_blur (layer, photo, amount);
  gimp_drawable_set_buffer (GIMP_DRAWABLE (layer), FALSE, NULL, blurred);
  g_object_unref (blurred);

  gimp_image_undo_group_end (image);

  return layer;
}

static GimpLayer *
find_blurred_background (GimpImage *image)
{
  GimpLayer *layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BACKGROUND);

  return (layer && gimp_item_parasite_find (GIMP_ITEM (layer), BLUR_PARASITE) ?
          layer : NULL);
}

gdouble
gimp_image_get_background_blur (GimpImage *image)
{
  const GimpParasite *parasite;
  GimpLayer          *layer;
  const gchar        *data;
  gchar              *text;
  guint32             size;
  gdouble             amount;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), -1.0);

  layer = find_blurred_background (image);
  if (! layer)
    return -1.0;

  parasite = gimp_item_parasite_find (GIMP_ITEM (layer), BLUR_PARASITE);
  data     = gimp_parasite_get_data (parasite, &size);
  text     = g_strndup (data, size);
  amount   = g_ascii_strtod (text, NULL);
  g_free (text);

  return CLAMP (amount, 0.0, 1.0);
}

void
gimp_image_set_background_blur (GimpImage *image,
                                gdouble    amount,
                                gboolean   push_undo)
{
  GimpLayer  *layer;
  GimpLayer  *photo;
  GeglBuffer *blurred;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  layer  = find_blurred_background (image);
  photo  = gimp_image_get_photo (image);
  amount = CLAMP (amount, 0.0, 1.0);

  if (! layer || ! photo)
    return;

  if (push_undo)
    gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                                 C_("undo-type", "Blur Background"));

  blurred = render_background_blur (layer, photo, amount);
  gimp_drawable_set_buffer (GIMP_DRAWABLE (layer), push_undo, NULL, blurred);
  g_object_unref (blurred);

  set_blur_amount (layer, amount, push_undo);

  if (push_undo)
    gimp_image_undo_group_end (image);
}

GimpLayer *
gimp_image_color_background (GimpImage *image,
                             GeglColor *color)
{
  GimpLayer *layer;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GEGL_IS_COLOR (color), NULL);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Color Background"));

  gimp_image_make_rgb (image);

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BACKGROUND);

  /*  only another color  */
  if (layer && gimp_channel_is_empty (gimp_image_get_mask (image)))
    {
      gimp_drawable_push_undo (GIMP_DRAWABLE (layer),
                               C_("undo-type", "Color Background"),
                               NULL, 0, 0,
                               gimp_item_get_width  (GIMP_ITEM (layer)),
                               gimp_item_get_height (GIMP_ITEM (layer)));
      gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                             NULL, color);
      gimp_drawable_update (GIMP_DRAWABLE (layer), 0, 0, -1, -1);

      /*  it was a blurred one until now  */
      if (gimp_item_parasite_find (GIMP_ITEM (layer), BLUR_PARASITE))
        {
          gimp_item_parasite_detach (GIMP_ITEM (layer), BLUR_PARASITE, TRUE);
          gimp_item_rename (GIMP_ITEM (layer), _("Background color"), NULL);
        }
    }
  else
    {
      layer = new_layer (image, _("Background color"),
                         gimp_image_get_width  (image),
                         gimp_image_get_height (image));
      gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                             NULL, color);
      add_background (image, layer);
    }

  gimp_image_undo_group_end (image);

  return layer;
}

/*  Takes the picture, which was made for this image but is not part of it  */
GimpLayer *
gimp_image_replace_background (GimpImage   *image,
                               GimpContext *context,
                               GimpLayer   *picture)
{
  GeglRectangle rect = { 0, };

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_LAYER (picture), NULL);

  rect.width  = gimp_image_get_width  (image);
  rect.height = gimp_image_get_height (image);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Change Background"));

  cover_rect (picture, context, &rect);
  add_background (image, picture);

  gimp_image_undo_group_end (image);

  return picture;
}

GimpLayer *
gimp_image_fill_with_picture (GimpImage   *image,
                              GimpContext *context,
                              GimpLayer   *picture)
{
  GimpChannel   *selection;
  GeglRectangle  rect;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_LAYER (picture), NULL);

  selection = gimp_image_get_mask (image);

  gimp_item_bounds (GIMP_ITEM (selection),
                    &rect.x, &rect.y, &rect.width, &rect.height);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Fill with Picture"));

  cover_rect (picture, context, &rect);
  gimp_image_add_layer (image, picture, NULL,
                        get_index (gimp_image_get_photo (image)), TRUE);
  gimp_layer_add_mask (picture,
                       gimp_layer_create_mask (picture,
                                               GIMP_ADD_MASK_SELECTION, NULL),
                       FALSE, TRUE, NULL);
  gimp_channel_clear (selection, NULL, TRUE);

  gimp_image_undo_group_end (image);

  return picture;
}

/*  Makes the canvas larger, without cutting anything off, and fills the new
 *  space with a blurred copy of the photo. Returns FALSE when it already has
 *  this shape.
 */
gboolean
gimp_image_fit_shape (GimpImage   *image,
                      GimpContext *context,
                      gint         ratio_width,
                      gint         ratio_height)
{
  GimpLayer     *old_edge;
  GimpLayer     *edge;
  GeglBuffer    *photo;
  GeglBuffer    *part;
  GeglBuffer    *copy;
  GeglRectangle  content;
  GeglRectangle  canvas = { 0, };
  gdouble        ratio;
  gdouble        blur;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (ratio_width > 0 && ratio_height > 0, FALSE);

  old_edge = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_EDGE);
  ratio    = (gdouble) ratio_width / ratio_height;

  /*  With a border everything is one picture, which gets a new edge  */
  if (gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BORDER))
    content = *GEGL_RECTANGLE (0, 0,
                               gimp_image_get_width  (image),
                               gimp_image_get_height (image));
  else
    content = get_content (image, FALSE);

  canvas.width  = MAX (content.width,  (gint) RINT (content.height * ratio));
  canvas.height = MAX (content.height, (gint) RINT (content.width  / ratio));

  if (canvas.width  == gimp_image_get_width  (image) &&
      canvas.height == gimp_image_get_height (image))
    return FALSE;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_RESIZE,
                               C_("undo-type", "Fit Shape"));

  photo = gimp_image_render_photo (image);

  if (old_edge)
    gimp_image_remove_layer (image, old_edge, TRUE, NULL);

  gimp_image_resize (image, context, canvas.width, canvas.height,
                     (canvas.width  - content.width)  / 2 - content.x,
                     (canvas.height - content.height) / 2 - content.y,
                     NULL);

  if (canvas.width != content.width || canvas.height != content.height)
    {
      edge = new_layer (image, _("Blurred edge"), content.width, content.height);
      part = gimp_drawable_get_buffer (GIMP_DRAWABLE (edge));

      gimp_gegl_buffer_copy (photo, &content, GEGL_ABYSS_CLAMP, part,
                             GEGL_RECTANGLE (0, 0, 0, 0));
      gimp_layer_set_photo_job (edge, GIMP_PHOTO_JOB_EDGE);
      cover_rect (edge, context, &canvas);

      part = gimp_drawable_get_buffer (GIMP_DRAWABLE (edge));
      copy = gegl_buffer_dup (part);
      blur = MAX (2.0, MIN (canvas.width, canvas.height) * 0.035);
      gimp_gegl_apply_gaussian_blur (copy, NULL, NULL, part, NULL, blur, blur,
                                     GAUSSIAN_BLUR_ABYSS_CLAMP);
      g_object_unref (copy);

      gimp_image_add_layer (image, edge, NULL,
                            g_list_length (gimp_image_get_layer_iter (image)),
                            TRUE);
    }

  g_object_unref (photo);

  gimp_image_undo_group_end (image);

  return TRUE;
}

void
gimp_image_add_border (GimpImage   *image,
                       GimpContext *context,
                       gboolean     instant_photo)
{
  GimpLayer     *old;
  GimpLayer     *layer;
  GeglColor     *paper;
  GeglColor     *none;
  GeglRectangle  content;
  gint           size;
  gint           side;
  gint           bottom;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  old     = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BORDER);
  content = get_content (image, TRUE);
  size    = MIN (content.width, content.height);
  side    = MAX (2, (gint) RINT (size * (instant_photo ? 0.055 : 0.04)));
  bottom  = instant_photo ? MAX (4, (gint) RINT (size * 0.20)) : side;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_RESIZE,
                               C_("undo-type", "Add Border"));

  if (old)
    gimp_image_remove_layer (image, old, TRUE, NULL);

  gimp_image_resize (image, context,
                     content.width + 2 * side,
                     content.height + side + bottom,
                     side - content.x, side - content.y, NULL);

  /*  on top, so that a look does not change the color of the paper  */
  layer = new_layer (image, _("Border"),
                     gimp_image_get_width  (image),
                     gimp_image_get_height (image));
  paper = gegl_color_new (instant_photo ? "#fbf9f4" : "#ffffff");
  none  = gegl_color_new ("transparent");
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         NULL, paper);
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         GEGL_RECTANGLE (side, side,
                                         content.width, content.height),
                         none);
  g_object_unref (paper);
  g_object_unref (none);

  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_BORDER);

  /*  a text stays above it  */
  gimp_image_add_layer (image, layer, NULL, gimp_image_get_index_above_photos (image),
                        TRUE);

  gimp_image_undo_group_end (image);
}
