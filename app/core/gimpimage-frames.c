/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpimage-frames.c
 * Copyright (C) 2026 GIMPCraft contributors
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

#include "config.h"

#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-gegl-utils.h"

#include "gegl/gimp-gegl-apply-operation.h"
#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "gimpchannel.h"
#include "gimpchannel-select.h"
#include "gimpcontainer.h"
#include "gimpcontext.h"
#include "gimpdrawable.h"
#include "gimpgrouplayer.h"
#include "gimpimage.h"
#include "gimpimage-frames.h"
#include "gimpimage-resize.h"
#include "gimpimage-undo.h"
#include "gimpitemstack.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimplayermask.h"
#include "gimpsplitlayouts.h"
#include "gimpimage-split.h"

#include "gimp-intl.h"


#define FRAME_PARASITE    "gimpcraft-frame"
#define ARTBOARD_PARASITE "gimpcraft-artboard"


static void
set_parasite (GimpLayer   *layer,
              const gchar *name)
{
  GimpParasite *parasite = gimp_parasite_new (name,
                                              GIMP_PARASITE_PERSISTENT |
                                              GIMP_PARASITE_UNDOABLE,
                                              1, "1");

  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, TRUE);
  gimp_parasite_free (parasite);
}

static GimpLayer *
new_filled_layer (GimpImage           *image,
                  const GeglRectangle *rect,
                  const gchar         *name,
                  const gchar         *color)
{
  GimpLayer *layer;

  layer = gimp_layer_new (image, rect->width, rect->height,
                          gimp_image_get_layer_format (image, TRUE),
                          name, GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));

  if (color)
    {
      GeglColor *gegl_color = gegl_color_new (color);

      gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                             NULL, gegl_color);
      g_object_unref (gegl_color);
    }

  gimp_item_set_offset (GIMP_ITEM (layer), rect->x, rect->y);

  return layer;
}

/*  Masks the group so that only @rect is visible. The group must already have
 *  its contents.
 */
static void
add_frame_mask (GimpLayer           *group,
                const GeglRectangle *rect,
                gboolean             ellipse)
{
  GimpLayerMask *mask;
  gint           off_x, off_y;

  gimp_item_get_offset (GIMP_ITEM (group), &off_x, &off_y);

  mask = gimp_layer_create_mask (group, GIMP_ADD_MASK_BLACK, NULL);
  gimp_layer_add_mask (group, mask, FALSE, TRUE, NULL);

  if (ellipse)
    gimp_channel_select_ellipse (GIMP_CHANNEL (mask),
                                 rect->x - off_x, rect->y - off_y,
                                 rect->width, rect->height,
                                 GIMP_CHANNEL_OP_REPLACE, TRUE,
                                 FALSE, 0.0, 0.0, TRUE);
  else
    gimp_channel_select_rectangle (GIMP_CHANNEL (mask),
                                   rect->x - off_x, rect->y - off_y,
                                   rect->width, rect->height,
                                   GIMP_CHANNEL_OP_REPLACE,
                                   FALSE, 0.0, 0.0, TRUE);
}

GimpLayer *
gimp_image_add_artboard (GimpImage           *image,
                         GimpContext         *context,
                         const GeglRectangle *rect,
                         gboolean             white)
{
  GimpLayer     *group;
  GimpLayer     *background;
  GeglRectangle  canvas;
  GeglRectangle  bounds;
  GList         *artboards;
  gchar         *name;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (rect->width > 0 && rect->height > 0, NULL);

  canvas = *GEGL_RECTANGLE (0, 0,
                            gimp_image_get_width  (image),
                            gimp_image_get_height (image));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Artboard"));

  gegl_rectangle_bounding_box (&bounds, &canvas, rect);

  if (! gegl_rectangle_equal (&bounds, &canvas))
    gimp_image_resize (image, context, bounds.width, bounds.height,
                       -bounds.x, -bounds.y, NULL);

  bounds = *GEGL_RECTANGLE (rect->x - bounds.x, rect->y - bounds.y,
                            rect->width, rect->height);

  artboards = gimp_image_get_artboards (image);
  name      = g_strdup_printf (_("Artboard %d"), g_list_length (artboards) + 1);
  g_list_free (artboards);

  group = gimp_group_layer_new (image);
  gimp_object_take_name (GIMP_OBJECT (group), name);
  gimp_image_add_layer (image, group, NULL, 0, TRUE);

  background = new_filled_layer (image, &bounds, _("Artboard Background"),
                                 white ? "white" : NULL);
  gimp_image_add_layer (image, background, group, 0, TRUE);

  add_frame_mask (group, &bounds, FALSE);
  set_parasite (group, ARTBOARD_PARASITE);

  gimp_image_undo_group_end (image);

  return group;
}

GimpLayer *
gimp_image_add_frame (GimpImage           *image,
                      const GeglRectangle *rect,
                      gboolean             ellipse,
                      GimpLayer           *layer)
{
  GimpLayer *group;
  GimpLayer *parent = NULL;
  gint       index  = 0;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (rect->width > 0 && rect->height > 0, NULL);
  g_return_val_if_fail (layer == NULL || GIMP_IS_LAYER (layer), NULL);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Frame"));

  if (layer)
    {
      parent = gimp_layer_get_parent (layer);
      index  = gimp_item_get_index (GIMP_ITEM (layer));
    }
  else
    {
      GList *artboards = gimp_image_get_artboards (image);
      GList *list;

      /*  a frame drawn on an artboard belongs to it  */
      for (list = artboards; list; list = g_list_next (list))
        {
          GeglRectangle board;

          if (gimp_frame_get_rect (list->data, &board) &&
              gegl_rectangle_contains (&board, rect))
            {
              parent = list->data;
              break;
            }
        }

      g_list_free (artboards);
    }

  group = gimp_group_layer_new (image);
  gimp_object_set_static_name (GIMP_OBJECT (group), _("Frame"));
  gimp_image_add_layer (image, group, parent, index, TRUE);

  if (layer)
    {
      gimp_image_reorder_item (image, GIMP_ITEM (layer), GIMP_ITEM (group),
                               0, TRUE, NULL);
    }
  else
    {
      gimp_image_add_layer (image,
                            new_filled_layer (image, rect, _("Empty Frame"),
                                              "rgb(0.6,0.6,0.6)"),
                            group, 0, TRUE);
    }

  add_frame_mask (group, rect, ellipse);
  set_parasite (group, FRAME_PARASITE);

  gimp_image_undo_group_end (image);

  return group;
}

#define ORIGINAL "gimp-frame-original"

/*  Painting on a layer makes the kept original outdated  */
static void
gimp_frame_original_outdated (GeglBuffer          *buffer,
                              const GeglRectangle *rect)
{
  g_object_set_data (G_OBJECT (buffer), ORIGINAL, NULL);
}

/*  The original belongs to the buffer, so Undo brings both back together  */
static void
gimp_frame_keep_original (GimpDrawable *drawable,
                          GeglBuffer   *original)
{
  GeglBuffer *buffer = gimp_drawable_get_buffer (drawable);

  g_object_set_data_full (G_OBJECT (buffer), ORIGINAL,
                          g_object_ref (original), g_object_unref);
  gegl_buffer_signal_connect (buffer, "changed",
                              G_CALLBACK (gimp_frame_original_outdated), NULL);
}

static gboolean
gimp_frame_can_keep_original (GimpItem *item)
{
  return (GIMP_IS_LAYER (item)                       &&
          ! GIMP_IS_GROUP_LAYER (item)               &&
          ! gimp_item_is_text_layer (item)           &&
          ! gimp_layer_get_mask (GIMP_LAYER (item)));
}

/*  A photo of a phone is much larger than its place. Half of it, or a quarter, is
 *  kept, so that only the first time takes long. It also looks better than
 *  leaving out most of the pixels. @scale is that of the result to the original,
 *  and becomes that to what is returned
 */
static GeglBuffer *
gimp_frame_get_reduced (GeglBuffer *original,
                        gdouble    *scale)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (original);
  const Babl          *format = gegl_buffer_get_format (original);
  GeglBuffer          *reduced;
  GeglRectangle        rect   = { 0, 0, };
  gchar                key[32];
  gint                 part   = 1;

  while (part < 64 && *scale * part * 2 <= 1.0)
    part *= 2;

  if (part == 1)
    return g_object_ref (original);

  *scale *= part;

  g_snprintf (key, sizeof (key), "gimp-frame-reduced-%d", part);
  reduced = g_object_get_data (G_OBJECT (original), key);

  if (! reduced)
    {
      GeglBufferIterator *iter;

      rect.width  = MAX (1, extent->width  / part);
      rect.height = MAX (1, extent->height / part);
      reduced     = gegl_buffer_new (&rect, format);

      iter = gegl_buffer_iterator_new (reduced, NULL, 0, format,
                                       GEGL_ACCESS_WRITE, GEGL_ABYSS_NONE, 1);

      while (gegl_buffer_iterator_next (iter))
        gegl_buffer_get (original, &iter->items[0].roi, 1.0 / part, format,
                         iter->items[0].data, GEGL_AUTO_ROWSTRIDE,
                         GEGL_ABYSS_CLAMP);

      g_object_set_data_full (G_OBJECT (original), key, reduced, g_object_unref);
    }

  return g_object_ref (reduced);
}

void
gimp_frame_scale_photo (GimpLayer *photo,
                        gint       width,
                        gint       height,
                        gint       x,
                        gint       y)
{
  GimpItem     *item     = GIMP_ITEM (photo);
  GimpDrawable *drawable = GIMP_DRAWABLE (photo);
  GeglBuffer   *original = NULL;
  GeglBuffer   *source;
  GeglBuffer   *buffer;
  gdouble       scale;

  g_return_if_fail (GIMP_IS_LAYER (photo));
  g_return_if_fail (width > 0 && height > 0);

  if (gimp_frame_can_keep_original (item))
    original = g_object_get_data (G_OBJECT (gimp_drawable_get_buffer (drawable)),
                                  ORIGINAL);

  if (! original)
    {
      gimp_item_scale (item, width, height, x, y,
                       GIMP_INTERPOLATION_CUBIC, NULL);
      return;
    }

  g_object_ref (original);

  buffer = gimp_gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                                 gimp_drawable_get_format (drawable),
                                 drawable);
  scale  = MAX ((gdouble) width  / gegl_buffer_get_width  (original),
                (gdouble) height / gegl_buffer_get_height (original));
  source = gimp_frame_get_reduced (original, &scale);

  gimp_gegl_apply_scale (source, NULL, C_("undo-type", "Scale"),
                         buffer, GIMP_INTERPOLATION_CUBIC,
                         (gdouble) width  / gegl_buffer_get_width  (source),
                         (gdouble) height / gegl_buffer_get_height (source));
  g_object_unref (source);
  gimp_drawable_set_buffer_full (drawable, gimp_item_is_attached (item), NULL,
                                 buffer, GEGL_RECTANGLE (x, y, 0, 0), TRUE);
  g_object_unref (buffer);

  gimp_frame_keep_original (drawable, original);
  g_object_unref (original);
}

gboolean
gimp_layer_is_empty_frame (GimpLayer *layer)
{
  GimpLayer   *frame;
  const gchar *name;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  frame = gimp_layer_get_parent (layer);
  name  = gimp_object_get_name (layer);

  /*  the templates were made in English  */
  return (frame && gimp_layer_is_frame (frame) &&
          (g_str_has_prefix (name, "Empty Frame") ||
           g_str_has_prefix (name, _("Empty Frame"))));
}

void
gimp_frame_set_contents (GimpLayer *frame,
                         GList     *layers)
{
  GimpImage     *image;
  GimpContainer *children;
  GeglRectangle  rect;
  GeglRectangle  bounds = { 0, };
  GList         *old;
  GList         *list;
  gdouble        scale;
  gint           index = 0;

  g_return_if_fail (GIMP_IS_GROUP_LAYER (frame));
  g_return_if_fail (layers != NULL);

  if (! gimp_frame_get_split_rect (frame, &rect) &&
      ! gimp_frame_get_rect (frame, &rect))
    return;

  image    = gimp_item_get_image (GIMP_ITEM (frame));
  children = gimp_viewable_get_children (GIMP_VIEWABLE (frame));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Place Image in Frame"));

  old = g_list_copy (gimp_item_stack_get_item_iter (GIMP_ITEM_STACK (children)));

  for (list = layers; list; list = g_list_next (list))
    {
      GimpItem      *item = list->data;
      GeglRectangle  r;

      gimp_item_get_offset (item, &r.x, &r.y);
      r.width  = gimp_item_get_width  (item);
      r.height = gimp_item_get_height (item);

      if (list == layers)
        bounds = r;
      else
        gegl_rectangle_bounding_box (&bounds, &bounds, &r);
    }

  scale = MAX ((gdouble) rect.width  / bounds.width,
               (gdouble) rect.height / bounds.height);

  /*  Without this the group, and with it the mask, would grow and shrink
   *  with each step.
   */
  gimp_group_layer_suspend_resize (GIMP_GROUP_LAYER (frame), TRUE);

  for (list = layers; list; list = g_list_next (list))
    {
      GimpItem *item = list->data;
      gint      width, height;
      gint      off_x, off_y;

      gimp_item_get_offset (item, &off_x, &off_y);

      width  = MAX (1, ceil (gimp_item_get_width  (item) * scale - 1e-6));
      height = MAX (1, ceil (gimp_item_get_height (item) * scale - 1e-6));

      gimp_image_add_layer (image, list->data, frame, index++, TRUE);

      /*  a later, larger size is made from this again, so it stays sharp  */
      if (gimp_frame_can_keep_original (item))
        {
          GeglBuffer *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (item));

          if (! g_object_get_data (G_OBJECT (buffer), ORIGINAL))
            {
              GeglBuffer *original = gegl_buffer_dup (buffer);

              gimp_frame_keep_original (GIMP_DRAWABLE (item), original);
              g_object_unref (original);
            }
        }

      /*  without the 1e-6, what is nearly 0 could become -1, and leave a line of
       *  the frame empty
       */
      gimp_frame_scale_photo (GIMP_LAYER (item), width, height,
                               rect.x + floor ((rect.width -
                                                bounds.width * scale) / 2.0 +
                                               (off_x - bounds.x) * scale + 1e-6),
                               rect.y + floor ((rect.height -
                                                bounds.height * scale) / 2.0 +
                                               (off_y - bounds.y) * scale + 1e-6));
    }

  for (list = old; list; list = g_list_next (list))
    gimp_image_remove_layer (image, list->data, TRUE, NULL);

  gimp_group_layer_resume_resize (GIMP_GROUP_LAYER (frame), TRUE);

  g_list_free (old);

  gimp_image_undo_group_end (image);
}

gboolean
gimp_layer_is_frame (GimpLayer *layer)
{
  return (GIMP_IS_GROUP_LAYER (layer)  &&
          gimp_layer_get_mask (layer) &&
          gimp_item_parasite_find (GIMP_ITEM (layer), FRAME_PARASITE));
}

gboolean
gimp_layer_is_artboard (GimpLayer *layer)
{
  return (GIMP_IS_GROUP_LAYER (layer)  &&
          gimp_layer_get_mask (layer) &&
          gimp_item_parasite_find (GIMP_ITEM (layer), ARTBOARD_PARASITE));
}

gboolean
gimp_frame_get_rect (GimpLayer     *frame,
                     GeglRectangle *rect)
{
  GimpItem *mask;
  gint      off_x, off_y;

  g_return_val_if_fail (GIMP_IS_LAYER (frame), FALSE);
  g_return_val_if_fail (rect != NULL, FALSE);

  mask = GIMP_ITEM (gimp_layer_get_mask (frame));

  if (! mask ||
      ! gimp_item_bounds (mask,
                          &rect->x, &rect->y, &rect->width, &rect->height))
    return FALSE;

  gimp_item_get_offset (mask, &off_x, &off_y);

  rect->x += off_x;
  rect->y += off_y;

  return rect->width > 0 && rect->height > 0;
}

/*  a frame can have any shape, and only shows something where its mask is  */
static gboolean
frame_is_seen_at (GimpLayer *frame,
                  gint       x,
                  gint       y)
{
  GimpItem *mask = GIMP_ITEM (gimp_layer_get_mask (frame));
  gfloat    value;
  gint      off_x, off_y;

  gimp_item_get_offset (mask, &off_x, &off_y);

  gegl_buffer_sample (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                      x - off_x, y - off_y, NULL, &value,
                      babl_format ("Y float"), GEGL_SAMPLER_NEAREST,
                      GEGL_ABYSS_NONE);

  return value > 0.3f;
}

GimpLayer *
gimp_image_pick_frame (GimpImage *image,
                       gint       x,
                       gint       y)
{
  GimpLayer *result = NULL;
  GimpLayer *near   = NULL;
  GList     *layers;
  GList     *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  layers = gimp_image_get_layer_list (image);

  for (list = layers; list && ! result; list = g_list_next (list))
    {
      GeglRectangle rect;

      if (gimp_item_is_visible (list->data) &&
          gimp_layer_is_frame (list->data)  &&
          gimp_frame_get_rect (list->data, &rect) &&
          x >= rect.x && x < rect.x + rect.width  &&
          y >= rect.y && y < rect.y + rect.height)
        {
          if (frame_is_seen_at (list->data, x, y))
            result = list->data;
          else if (! near)
            near = list->data;
        }
    }

  g_list_free (layers);

  return result ? result : near;
}

/*  in the order in which they were added  */
GList *
gimp_image_get_artboards (GimpImage *image)
{
  GList *artboards = NULL;
  GList *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  for (list = gimp_image_get_layer_iter (image);
       list;
       list = g_list_next (list))
    if (gimp_layer_is_artboard (list->data))
      artboards = g_list_prepend (artboards, list->data);

  return artboards;
}
