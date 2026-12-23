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
 *          app/core/gimpimage-frames.c (the frames of a collage)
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
#define JOB_PARASITE "gimpcraft-photo-job"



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

/*  Below the texts and the border, which keep their colors  */
static gint
get_index_above_photos (GimpImage *image)
{
  GList *list;
  gint   index = 0;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    {
      if (! gimp_item_is_text_layer (list->data) &&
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

  return look ? get_index (look) + 1 : get_index_above_photos (image);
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
  GimpImage  *copy = gimp_image_duplicate (image);
  GeglBuffer *buffer;
  GList      *layers;
  GList      *list;

  gimp_image_undo_disable (copy);

  layers = g_list_copy (gimp_image_get_layer_iter (copy));

  for (list = layers; list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_LOOK)     ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_PORTRAIT) ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_CLOTHES)  ||
        gimp_item_is_text_layer (list->data))
      gimp_image_remove_layer (copy, list->data, FALSE, NULL);

  g_list_free (layers);

  gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (copy)));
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

/*  Adds the layer where the photo is not  */
static void
add_background (GimpImage *image,
                GimpLayer *layer)
{
  GimpChannel *selection = gimp_image_get_mask (image);
  GimpLayer   *photo     = gimp_image_get_photo (image);
  GimpLayer   *old       = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BACKGROUND);
  gint         index     = get_index (photo);
  gboolean     cut_out   = gimp_channel_is_empty (selection);

  if (old)
    {
      gimp_image_remove_layer (image, old, TRUE, NULL);
      index = get_index (photo);
    }

  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_BACKGROUND);

  /*  behind a photo that has holes, or on top of it with a hole  */
  gimp_image_add_layer (image, layer, NULL, cut_out ? index + 1 : index, TRUE);

  if (! cut_out)
    {
      GimpLayerMask *mask;

      mask = gimp_layer_create_mask (layer, GIMP_ADD_MASK_SELECTION, NULL);
      gimp_channel_invert (GIMP_CHANNEL (mask), FALSE);
      gimp_layer_add_mask (layer, mask, FALSE, TRUE, NULL);

      gimp_channel_clear (selection, NULL, TRUE);
    }
}


/*  public functions  */

GimpLayer *
gimp_image_find_portrait_layer (GimpImage *image,
                                gint       job)
{
  GList *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_PORTRAIT) &&
        gimp_layer_get_mask (list->data)   &&
        get_int (list->data, "job") == job)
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

      new_mask = gimp_layer_create_mask (layer, GIMP_ADD_MASK_SELECTION, NULL);

      gimp_drawable_push_undo (GIMP_DRAWABLE (mask), C_("undo-type", "Choose Area"),
                               NULL, 0, 0,
                               gimp_item_get_width  (GIMP_ITEM (mask)),
                               gimp_item_get_height (GIMP_ITEM (mask)));
      gimp_gegl_buffer_copy (gimp_drawable_get_buffer (GIMP_DRAWABLE (new_mask)),
                             NULL, GEGL_ABYSS_NONE,
                             gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                             NULL);
      gimp_drawable_update (GIMP_DRAWABLE (mask), 0, 0, -1, -1);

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
  gimp_image_add_layer (image, layer, NULL, get_index_above_photos (image),
                        TRUE);

  gimp_image_undo_group_end (image);

  return layer;
}

/*  The layer at the bottom that shows something and was not added by a job  */
GimpLayer *
gimp_image_get_photo (GimpImage *image)
{
  GimpLayer *photo = NULL;
  GList     *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_item_get_visible (list->data)       &&
        ! gimp_item_is_text_layer (list->data)   &&
        ! GIMP_IS_ADJUSTMENT_LAYER (list->data)  &&
        ! gimp_layer_has_photo_job (list->data, NULL))
      photo = list->data;

  return photo;
}

gboolean
gimp_image_photo_is_cut_out (GimpImage *image)
{
  GimpLayer *photo = gimp_image_get_photo (image);

  return photo && gimp_layer_get_mask (photo);
}

GimpLayer *
gimp_image_blur_background (GimpImage *image)
{
  GimpLayer          *photo;
  GimpLayer          *layer;
  GimpChannel        *selection;
  GeglBuffer         *hole;
  GeglBuffer         *blurred;
  GeglBufferIterator *iter;
  const Babl         *format;
  GeglRectangle       extent;
  gint                off_x, off_y;
  gdouble             size;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  photo     = gimp_image_get_photo (image);
  selection = gimp_image_get_mask (image);

  if (! photo)
    return NULL;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Blur Background"));

  format = babl_format_with_space ("RGBA float",
                                   gimp_drawable_get_space (GIMP_DRAWABLE (photo)));
  extent = *GEGL_RECTANGLE (0, 0,
                            gimp_image_get_width  (image),
                            gimp_image_get_height (image));
  gimp_item_get_offset (GIMP_ITEM (photo), &off_x, &off_y);

  hole    = gegl_buffer_new (&extent, format);
  blurred = gegl_buffer_new (&extent, format);

  gimp_gegl_buffer_copy (gimp_drawable_get_buffer (GIMP_DRAWABLE (photo)), NULL,
                         GEGL_ABYSS_NONE, hole,
                         GEGL_RECTANGLE (off_x, off_y, 0, 0));

  /*  Take the subject out first, otherwise its colors make a glowing edge
   *  around it. The place just around it still has some of them.
   */
  if (! gimp_channel_is_empty (selection))
    {
      iter = gegl_buffer_iterator_new (hole, NULL, 0, format,
                                       GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE,
                                       2);
      gegl_buffer_iterator_add (iter,
                                gimp_drawable_get_buffer (GIMP_DRAWABLE (selection)),
                                NULL, 0, babl_format ("Y float"),
                                GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

      while (gegl_buffer_iterator_next (iter))
        {
          gfloat       *p = iter->items[0].data;
          const gfloat *m = iter->items[1].data;
          gint          i;

          for (i = 0; i < iter->length; i++, p += 4)
            {
              gfloat rest = CLAMP (1.0f - 1.6f * m[i], 0.0f, 1.0f);

              p[3] *= rest * rest + 1e-4f;
            }
        }
    }

  size = MIN (extent.width, extent.height);
  gimp_gegl_apply_gaussian_blur (hole, NULL, NULL, blurred, NULL,
                                 MAX (1.5, size * 0.014),
                                 MAX (1.5, size * 0.014),
                                 GAUSSIAN_BLUR_ABYSS_CLAMP);
  g_object_unref (hole);

  iter = gegl_buffer_iterator_new (blurred, NULL, 0, format,
                                   GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 1);
  while (gegl_buffer_iterator_next (iter))
    {
      gfloat *p = iter->items[0].data;
      gint    i;

      for (i = 0; i < iter->length; i++, p += 4)
        p[3] = 1.0f;
    }

  layer = new_layer (image, _("Blurred background"),
                     extent.width, extent.height);
  gimp_gegl_buffer_copy (blurred, NULL, GEGL_ABYSS_NONE,
                         gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         NULL);
  g_object_unref (blurred);

  add_background (image, layer);

  gimp_image_undo_group_end (image);

  return layer;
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
  gimp_image_add_layer (image, layer, NULL, get_index_above_photos (image),
                        TRUE);

  gimp_image_undo_group_end (image);
}

void
gimp_collage_get_rect (gint           n_photos,
                       gint           index,
                       gint           size,
                       GeglRectangle *rect)
{
  /*  how many photos are in each row  */
  static const gint rows[GIMP_COLLAGE_MAX_PHOTOS][3] =
  {
    { 1 }, { 2 }, { 1, 2 }, { 2, 2 }, { 2, 3 }, { 3, 3 },
    { 2, 3, 2 }, { 3, 2, 3 }, { 3, 3, 3 }
  };
  const gint *row;
  gint        n_rows = 0;
  gint        r      = 0;
  gint        gap    = MAX (1, size / 60);
  gint        x1, x2, y1, y2;

  g_return_if_fail (n_photos > 0 && n_photos <= GIMP_COLLAGE_MAX_PHOTOS);
  g_return_if_fail (index >= 0 && index < n_photos);
  g_return_if_fail (rect != NULL);

  row = rows[n_photos - 1];

  while (n_rows < 3 && row[n_rows] > 0)
    n_rows++;

  while (index >= row[r])
    index -= row[r++];

  x1 = gap + (size - gap) * index       / row[r];
  x2 =       (size - gap) * (index + 1) / row[r];
  y1 = gap + (size - gap) * r           / n_rows;
  y2 =       (size - gap) * (r + 1)     / n_rows;

  rect->x      = x1;
  rect->y      = y1;
  rect->width  = x2 - x1;
  rect->height = y2 - y1;
}
