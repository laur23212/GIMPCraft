/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpadjustmentlayerundo.c
 *
 * exports:  see gimpadjustmentlayerundo.h
 * used_by:  core/gimpimage-undo-push.c
 * related:  core/gimpadjustmentlayer.c
 * rules:    strokes on the mask are undone at positions inside of the mask,
 *           so undo and redo have to bring back exactly the same rectangle
 * agent:    claude-opus-5-6 | anthropic | 2026-12-23 | adjustment layers | created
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

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"

#include "core-types.h"

#include "gimp-memsize.h"
#include "gimpadjustmentlayer.h"
#include "gimpadjustmentlayerundo.h"
#include "gimplayermask.h"


enum
{
  PROP_0,
  PROP_AFTER
};


struct _GimpAdjustmentLayerUndo
{
  GimpItemUndo   parent_instance;

  gboolean       after;

  GeglRectangle  bounds;
  GeglBuffer    *mask_buffer;
  GeglRectangle  mask_bounds;
};


static void     gimp_adjustment_layer_undo_constructed  (GObject             *object);
static void     gimp_adjustment_layer_undo_set_property (GObject             *object,
                                                         guint                property_id,
                                                         const GValue        *value,
                                                         GParamSpec          *pspec);
static void     gimp_adjustment_layer_undo_get_property (GObject             *object,
                                                         guint                property_id,
                                                         GValue              *value,
                                                         GParamSpec          *pspec);

static gint64   gimp_adjustment_layer_undo_get_memsize  (GimpObject          *object,
                                                         gint64              *gui_size);

static void     gimp_adjustment_layer_undo_pop          (GimpUndo            *undo,
                                                         GimpUndoMode         undo_mode,
                                                         GimpUndoAccumulator *accum);
static void     gimp_adjustment_layer_undo_free         (GimpUndo            *undo,
                                                         GimpUndoMode         undo_mode);

static void     gimp_adjustment_layer_undo_remember     (GimpAdjustmentLayerUndo *undo);
static void     gimp_adjustment_layer_undo_restore      (GimpAdjustmentLayerUndo *undo);


G_DEFINE_FINAL_TYPE (GimpAdjustmentLayerUndo, gimp_adjustment_layer_undo,
                     GIMP_TYPE_ITEM_UNDO)

#define parent_class gimp_adjustment_layer_undo_parent_class


static void
gimp_adjustment_layer_undo_class_init (GimpAdjustmentLayerUndoClass *klass)
{
  GObjectClass    *object_class      = G_OBJECT_CLASS (klass);
  GimpObjectClass *gimp_object_class = GIMP_OBJECT_CLASS (klass);
  GimpUndoClass   *undo_class        = GIMP_UNDO_CLASS (klass);

  object_class->constructed      = gimp_adjustment_layer_undo_constructed;
  object_class->set_property     = gimp_adjustment_layer_undo_set_property;
  object_class->get_property     = gimp_adjustment_layer_undo_get_property;

  gimp_object_class->get_memsize = gimp_adjustment_layer_undo_get_memsize;

  undo_class->pop                = gimp_adjustment_layer_undo_pop;
  undo_class->free               = gimp_adjustment_layer_undo_free;

  g_object_class_install_property (object_class, PROP_AFTER,
                                   g_param_spec_boolean ("after", NULL, NULL,
                                                         FALSE,
                                                         GIMP_PARAM_READWRITE |
                                                         G_PARAM_CONSTRUCT_ONLY));
}

static void
gimp_adjustment_layer_undo_init (GimpAdjustmentLayerUndo *undo)
{
}

static void
gimp_adjustment_layer_undo_constructed (GObject *object)
{
  GimpAdjustmentLayerUndo *undo = GIMP_ADJUSTMENT_LAYER_UNDO (object);

  G_OBJECT_CLASS (parent_class)->constructed (object);

  g_return_if_fail (GIMP_IS_ADJUSTMENT_LAYER (GIMP_ITEM_UNDO (object)->item));

  gimp_adjustment_layer_undo_remember (undo);
}

static void
gimp_adjustment_layer_undo_set_property (GObject      *object,
                                         guint         property_id,
                                         const GValue *value,
                                         GParamSpec   *pspec)
{
  GimpAdjustmentLayerUndo *undo = GIMP_ADJUSTMENT_LAYER_UNDO (object);

  switch (property_id)
    {
    case PROP_AFTER:
      undo->after = g_value_get_boolean (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_adjustment_layer_undo_get_property (GObject    *object,
                                         guint       property_id,
                                         GValue     *value,
                                         GParamSpec *pspec)
{
  GimpAdjustmentLayerUndo *undo = GIMP_ADJUSTMENT_LAYER_UNDO (object);

  switch (property_id)
    {
    case PROP_AFTER:
      g_value_set_boolean (value, undo->after);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static gint64
gimp_adjustment_layer_undo_get_memsize (GimpObject *object,
                                        gint64     *gui_size)
{
  GimpAdjustmentLayerUndo *undo    = GIMP_ADJUSTMENT_LAYER_UNDO (object);
  gint64                   memsize = 0;

  memsize += gimp_gegl_buffer_get_memsize (undo->mask_buffer);

  return memsize + GIMP_OBJECT_CLASS (parent_class)->get_memsize (object,
                                                                  gui_size);
}

static void
gimp_adjustment_layer_undo_pop (GimpUndo            *undo,
                                GimpUndoMode         undo_mode,
                                GimpUndoAccumulator *accum)
{
  GimpAdjustmentLayerUndo *layer_undo = GIMP_ADJUSTMENT_LAYER_UNDO (undo);

  GIMP_UNDO_CLASS (parent_class)->pop (undo, undo_mode, accum);

  if (layer_undo->after)
    {
      /*  Undo starts here, and redo ends here. A layer which is dragged only
       *  gets an undo step for the start of it, that's why the state to come
       *  back to is remembered as late as possible.
       */
      if (undo_mode == GIMP_UNDO_MODE_UNDO)
        gimp_adjustment_layer_undo_remember (layer_undo);
      else
        gimp_adjustment_layer_undo_restore (layer_undo);
    }
  else if (undo_mode == GIMP_UNDO_MODE_UNDO)
    {
      gimp_adjustment_layer_undo_restore (layer_undo);
    }
}

static void
gimp_adjustment_layer_undo_free (GimpUndo     *undo,
                                 GimpUndoMode  undo_mode)
{
  g_clear_object (&GIMP_ADJUSTMENT_LAYER_UNDO (undo)->mask_buffer);

  GIMP_UNDO_CLASS (parent_class)->free (undo, undo_mode);
}


/*  private functions  */

static void
gimp_adjustment_layer_undo_remember (GimpAdjustmentLayerUndo *undo)
{
  GimpItem *item = GIMP_ITEM_UNDO (undo)->item;
  GimpItem *mask = GIMP_ITEM (gimp_layer_get_mask (GIMP_LAYER (item)));

  gimp_item_get_offset (item, &undo->bounds.x, &undo->bounds.y);

  undo->bounds.width  = gimp_item_get_width  (item);
  undo->bounds.height = gimp_item_get_height (item);

  g_clear_object (&undo->mask_buffer);

  if (mask)
    {
      undo->mask_buffer =
        g_object_ref (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)));

      gimp_item_get_offset (mask, &undo->mask_bounds.x, &undo->mask_bounds.y);

      undo->mask_bounds.width  = gimp_item_get_width  (mask);
      undo->mask_bounds.height = gimp_item_get_height (mask);
    }
}

static void
gimp_adjustment_layer_undo_restore (GimpAdjustmentLayerUndo *undo)
{
  GimpLayer     *layer = GIMP_LAYER (GIMP_ITEM_UNDO (undo)->item);
  GimpLayerMask *mask  = gimp_layer_get_mask (layer);

  gimp_adjustment_layer_set_bounds (GIMP_ADJUSTMENT_LAYER (layer),
                                    &undo->bounds);

  if (mask && undo->mask_buffer)
    gimp_drawable_set_buffer_full (GIMP_DRAWABLE (mask),
                                   FALSE, NULL,
                                   undo->mask_buffer, &undo->mask_bounds,
                                   TRUE);

  gimp_drawable_update (GIMP_DRAWABLE (layer), 0, 0, -1, -1);
}
