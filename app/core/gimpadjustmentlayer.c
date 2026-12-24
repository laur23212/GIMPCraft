/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpadjustmentlayer.c
 *
 * exports:  see gimpadjustmentlayer.h
 * used_by:  see gimpadjustmentlayer.h
 * related:  core/gimpgrouplayer.c, core/gimpdrawablefilter.c,
 *           core/gimpadjustmentlayerundo.c
 * rules:    never has children; its rectangle always covers the canvas;
 *           whoever moves or transforms the mask leaves it to
 *           end_transform() to make the layer fit again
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

/* An adjustment layer changes the colors of everything below it, and its
 * settings can be changed at any time.
 *
 * It is a layer group which is always empty, and which lets the picture
 * below it through a filter. Everything that knows how to deal with a layer
 * group which passes the picture through knows how to deal with an adjustment
 * layer, that's why it is one.
 *
 * A layer group is as large as what is in it. There is nothing in an
 * adjustment layer, it has a rectangle of its own instead. It covers the
 * canvas, and it is larger where its mask was moved over the edge. The
 * outermost pixels of the mask are repeated where the rectangle had to grow,
 * so an adjustment which reaches the edge of the picture still does after the
 * picture got larger.
 */

#include "config.h"

#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-gegl-loops.h"
#include "gegl/gimp-gegl-utils.h"

#include "operations/gimp-operation-config.h"
#include "operations/gimpoperationsettings.h"
#include "operations/layer-modes/gimp-layer-modes.h"

#include "gimpadjustmentlayer.h"
#include "gimpdrawable-filters.h"
#include "gimpdrawablefilter.h"
#include "gimpdrawablefiltermask.h"
#include "gimperror.h"
#include "gimpimage.h"
#include "gimpimage-undo.h"
#include "gimpimage-undo-push.h"
#include "gimpitemstack.h"
#include "gimplayermask.h"
#include "gimplist.h"
#include "gimpparasitelist.h"
#include "gimpprojectable.h"
#include "gimpsavable.h"
#include "gimpsavable-load.h"

#include "gimp-intl.h"


struct _GimpAdjustmentLayer
{
  GimpGroupLayer  parent_instance;

  GeglRectangle   bounds;       /*  empty until the layer is complete  */
  gint            transforming;

  GeglNode       *crop_node;    /*  what the mask hides is not calculated  */
  GeglRectangle   crop;
};


static void       gimp_adjustment_layer_savable_iface_init (GimpSavableInterface  *iface);

static GeglNode * gimp_adjustment_layer_get_node           (GimpFilter            *filter);

static gboolean   gimp_adjustment_layer_takes_children     (GimpViewable          *viewable);

static GimpItem * gimp_adjustment_layer_duplicate          (GimpItem              *item,
                                                            GType                  new_type);
static void       gimp_adjustment_layer_start_transform    (GimpItem              *item,
                                                            gboolean               push_undo);
static void       gimp_adjustment_layer_end_transform      (GimpItem              *item,
                                                            gboolean               push_undo);
static void       gimp_adjustment_layer_translate          (GimpItem              *item,
                                                            gdouble                offset_x,
                                                            gdouble                offset_y,
                                                            gboolean               push_undo);
static void       gimp_adjustment_layer_resize             (GimpItem              *item,
                                                            GimpContext           *context,
                                                            GimpFillType           fill_type,
                                                            gint                   new_width,
                                                            gint                   new_height,
                                                            gint                   offset_x,
                                                            gint                   offset_y);

static void       gimp_adjustment_layer_scale              (GimpLayer             *layer,
                                                            gint                   new_width,
                                                            gint                   new_height,
                                                            gint                   new_offset_x,
                                                            gint                   new_offset_y,
                                                            GimpInterpolationType  interp_type,
                                                            GimpProgress          *progress);
static void       gimp_adjustment_layer_flip               (GimpLayer             *layer,
                                                            GimpContext           *context,
                                                            GimpOrientationType    flip_type,
                                                            gdouble                axis,
                                                            gboolean               clip_result);
static void       gimp_adjustment_layer_rotate             (GimpLayer             *layer,
                                                            GimpContext           *context,
                                                            GimpRotationType       rotate_type,
                                                            gdouble                center_x,
                                                            gdouble                center_y,
                                                            gboolean               clip_result);
static void       gimp_adjustment_layer_transform          (GimpLayer             *layer,
                                                            GimpContext           *context,
                                                            const GimpMatrix3     *matrix,
                                                            GimpTransformDirection direction,
                                                            GimpInterpolationType  interpolation_type,
                                                            GimpTransformResize    clip_result,
                                                            GimpProgress          *progress,
                                                            gboolean               push_undo);
static void       gimp_adjustment_layer_mask_changed       (GimpLayer             *layer);
static void       gimp_adjustment_layer_apply_mask_changed (GimpLayer             *layer);
static void       gimp_adjustment_layer_get_effective_mode (GimpLayer             *layer,
                                                            GimpLayerMode         *mode,
                                                            GimpLayerColorSpace   *blend_space,
                                                            GimpLayerColorSpace   *composite_space,
                                                            GimpLayerCompositeMode *composite_mode);

static gboolean   gimp_adjustment_layer_get_own_bounds     (GimpGroupLayer        *group,
                                                            GeglRectangle         *bounds);
static gboolean   gimp_adjustment_layer_get_see_through    (GimpGroupLayer        *group);

static void       gimp_adjustment_layer_save               (GimpSavable           *savable,
                                                            GimpSaveState         *state);
static gboolean   gimp_adjustment_layer_load_enter         (GimpLoadState         *state,
                                                            const gchar          **attribute_names,
                                                            const gchar          **attribute_values,
                                                            gpointer               user_data,
                                                            GError               **error);

static void       gimp_adjustment_layer_get_fitting_bounds (GimpAdjustmentLayer   *layer,
                                                            GeglRectangle         *bounds);
static void       gimp_adjustment_layer_update_crop        (GimpAdjustmentLayer   *layer);
static void       gimp_adjustment_layer_mask_update        (GimpDrawable          *mask,
                                                            gint                   x,
                                                            gint                   y,
                                                            gint                   width,
                                                            gint                   height,
                                                            GimpAdjustmentLayer   *layer);


G_DEFINE_FINAL_TYPE_WITH_CODE (GimpAdjustmentLayer, gimp_adjustment_layer,
                               GIMP_TYPE_GROUP_LAYER,
                               G_IMPLEMENT_INTERFACE (GIMP_TYPE_SAVABLE,
                                                      gimp_adjustment_layer_savable_iface_init))

#define parent_class gimp_adjustment_layer_parent_class

static GimpSavableInterface *layer_savable_iface = NULL;


static void
gimp_adjustment_layer_class_init (GimpAdjustmentLayerClass *klass)
{
  GimpFilterClass     *filter_class   = GIMP_FILTER_CLASS (klass);
  GimpViewableClass   *viewable_class = GIMP_VIEWABLE_CLASS (klass);
  GimpItemClass       *item_class     = GIMP_ITEM_CLASS (klass);
  GimpLayerClass      *layer_class    = GIMP_LAYER_CLASS (klass);
  GimpGroupLayerClass *group_class    = GIMP_GROUP_LAYER_CLASS (klass);

  filter_class->get_node            = gimp_adjustment_layer_get_node;

  viewable_class->default_icon_name = "gimp-tool-levels";
  viewable_class->default_name      = _("Adjustment Layer");
  viewable_class->takes_children    = gimp_adjustment_layer_takes_children;

  item_class->duplicate             = gimp_adjustment_layer_duplicate;
  item_class->start_transform       = gimp_adjustment_layer_start_transform;
  item_class->end_transform         = gimp_adjustment_layer_end_transform;
  item_class->translate             = gimp_adjustment_layer_translate;
  item_class->resize                = gimp_adjustment_layer_resize;

  item_class->rename_desc           = C_("undo-type", "Rename Adjustment Layer");
  item_class->translate_desc        = C_("undo-type", "Move Adjustment Layer");
  item_class->scale_desc            = C_("undo-type", "Scale Adjustment Layer");
  item_class->resize_desc           = C_("undo-type", "Resize Adjustment Layer");
  item_class->flip_desc             = C_("undo-type", "Flip Adjustment Layer");
  item_class->rotate_desc           = C_("undo-type", "Rotate Adjustment Layer");
  item_class->transform_desc        = C_("undo-type", "Transform Adjustment Layer");

  layer_class->scale                = gimp_adjustment_layer_scale;
  layer_class->flip                 = gimp_adjustment_layer_flip;
  layer_class->rotate               = gimp_adjustment_layer_rotate;
  layer_class->transform            = gimp_adjustment_layer_transform;
  layer_class->mask_changed         = gimp_adjustment_layer_mask_changed;
  layer_class->apply_mask_changed   = gimp_adjustment_layer_apply_mask_changed;
  layer_class->get_effective_mode   = gimp_adjustment_layer_get_effective_mode;

  group_class->get_own_bounds       = gimp_adjustment_layer_get_own_bounds;
  group_class->get_see_through      = gimp_adjustment_layer_get_see_through;
}

static void
gimp_adjustment_layer_savable_iface_init (GimpSavableInterface *iface)
{
  /*  what is special about a layer group is what is in it, save it like an
   *  ordinary layer
   */
  layer_savable_iface =
    g_type_interface_peek_parent (g_type_interface_peek_parent (iface));

  iface->tag        = "adjustment-layer";
  iface->save       = gimp_adjustment_layer_save;
  iface->load_enter = gimp_adjustment_layer_load_enter;
}

static void
gimp_adjustment_layer_init (GimpAdjustmentLayer *layer)
{
}

static GeglNode *
gimp_adjustment_layer_get_node (GimpFilter *filter)
{
  GimpAdjustmentLayer *layer = GIMP_ADJUSTMENT_LAYER (filter);
  GeglNode            *node;
  GeglNode            *offset_node;
  GeglNode            *source;

  node = GIMP_FILTER_CLASS (parent_class)->get_node (filter);

  offset_node = GIMP_LAYER (layer)->layer_offset_node;
  source      = gegl_node_get_producer (offset_node, "input", NULL);

  /*  Without it the operation runs for everything that changes below the
   *  layer, also where its mask is empty. With an operation for one face, and
   *  something large which changes next to it, that is nearly all of the work.
   */
  if (source)
    {
      layer->crop_node = gegl_node_new_child (node,
                                              "operation", "gegl:nop",
                                              NULL);

      gegl_node_link_many (source, layer->crop_node, offset_node, NULL);

      gimp_adjustment_layer_update_crop (layer);
    }

  return node;
}

static gboolean
gimp_adjustment_layer_takes_children (GimpViewable *viewable)
{
  return FALSE;
}

static GimpItem *
gimp_adjustment_layer_duplicate (GimpItem *item,
                                 GType     new_type)
{
  GimpItem *new_item;

  new_item = GIMP_ITEM_CLASS (parent_class)->duplicate (item, new_type);

  if (GIMP_IS_ADJUSTMENT_LAYER (new_item))
    {
      gimp_viewable_set_icon_name (GIMP_VIEWABLE (new_item),
                                   gimp_viewable_get_icon_name (GIMP_VIEWABLE (item)));

      gimp_adjustment_layer_set_bounds (GIMP_ADJUSTMENT_LAYER (new_item),
                                        &GIMP_ADJUSTMENT_LAYER (item)->bounds);
    }

  return new_item;
}

static void
gimp_adjustment_layer_start_transform (GimpItem *item,
                                       gboolean  push_undo)
{
  GimpAdjustmentLayer *layer = GIMP_ADJUSTMENT_LAYER (item);

  /*  Moving and transforming an adjustment layer can't be undone by doing
   *  the opposite, because the layer grows where it doesn't cover the canvas
   *  any longer. Remember what it was like.
   */
  if (layer->transforming++ == 0 && push_undo && gimp_item_is_attached (item))
    gimp_image_undo_push_adjustment_layer_state (gimp_item_get_image (item),
                                                 NULL, layer, FALSE);

  GIMP_ITEM_CLASS (parent_class)->start_transform (item, push_undo);
}

static void
gimp_adjustment_layer_end_transform (GimpItem *item,
                                     gboolean  push_undo)
{
  GimpAdjustmentLayer *layer = GIMP_ADJUSTMENT_LAYER (item);

  if (layer->transforming == 1)
    {
      GeglRectangle bounds;

      gimp_adjustment_layer_get_fitting_bounds (layer, &bounds);
      gimp_adjustment_layer_set_bounds (layer, &bounds);
    }

  GIMP_ITEM_CLASS (parent_class)->end_transform (item, push_undo);

  if (--layer->transforming == 0)
    {
      if (push_undo && gimp_item_is_attached (item))
        gimp_image_undo_push_adjustment_layer_state (gimp_item_get_image (item),
                                                     NULL, layer, TRUE);

      gimp_drawable_update (GIMP_DRAWABLE (layer), 0, 0, -1, -1);
    }
}

static void
gimp_adjustment_layer_translate (GimpItem *item,
                                 gdouble   offset_x,
                                 gdouble   offset_y,
                                 gboolean  push_undo)
{
  GimpItem *mask = GIMP_ITEM (gimp_layer_get_mask (GIMP_LAYER (item)));

  /*  only the mask has a place in the picture, end_transform() moves the
   *  layer after it
   */
  if (mask)
    {
      gimp_item_set_offset (mask,
                            gimp_item_get_offset_x (mask) + SIGNED_ROUND (offset_x),
                            gimp_item_get_offset_y (mask) + SIGNED_ROUND (offset_y));

      gimp_viewable_invalidate_preview (GIMP_VIEWABLE (mask));
    }
}

static void
gimp_adjustment_layer_resize (GimpItem     *item,
                              GimpContext  *context,
                              GimpFillType  fill_type,
                              gint          new_width,
                              gint          new_height,
                              gint          offset_x,
                              gint          offset_y)
{
  /*  it covers the canvas already, and has nothing to cut off  */
}

/*  GimpLayer transforms the mask, and end_transform() makes the layer fit it.
 *  There is nothing else to transform.
 */

static void
gimp_adjustment_layer_scale (GimpLayer             *layer,
                             gint                   new_width,
                             gint                   new_height,
                             gint                   new_offset_x,
                             gint                   new_offset_y,
                             GimpInterpolationType  interp_type,
                             GimpProgress          *progress)
{
}

static void
gimp_adjustment_layer_flip (GimpLayer           *layer,
                            GimpContext         *context,
                            GimpOrientationType  flip_type,
                            gdouble              axis,
                            gboolean             clip_result)
{
}

static void
gimp_adjustment_layer_rotate (GimpLayer        *layer,
                              GimpContext      *context,
                              GimpRotationType  rotate_type,
                              gdouble           center_x,
                              gdouble           center_y,
                              gboolean          clip_result)
{
}

static void
gimp_adjustment_layer_transform (GimpLayer              *layer,
                                 GimpContext            *context,
                                 const GimpMatrix3      *matrix,
                                 GimpTransformDirection  direction,
                                 GimpInterpolationType   interpolation_type,
                                 GimpTransformResize     clip_result,
                                 GimpProgress           *progress,
                                 gboolean                push_undo)
{
}

static void
gimp_adjustment_layer_mask_changed (GimpLayer *layer)
{
  GimpLayerMask *mask = gimp_layer_get_mask (layer);

  if (GIMP_LAYER_CLASS (parent_class)->mask_changed)
    GIMP_LAYER_CLASS (parent_class)->mask_changed (layer);

  /*  the mask can come back with undo, it is connected then  */
  if (mask &&
      ! g_signal_handler_find (mask, G_SIGNAL_MATCH_FUNC | G_SIGNAL_MATCH_DATA,
                               0, 0, NULL,
                               gimp_adjustment_layer_mask_update, layer))
    g_signal_connect_object (mask, "update",
                             G_CALLBACK (gimp_adjustment_layer_mask_update),
                             layer, 0);

  gimp_adjustment_layer_update_crop (GIMP_ADJUSTMENT_LAYER (layer));
}

static void
gimp_adjustment_layer_apply_mask_changed (GimpLayer *layer)
{
  if (GIMP_LAYER_CLASS (parent_class)->apply_mask_changed)
    GIMP_LAYER_CLASS (parent_class)->apply_mask_changed (layer);

  gimp_adjustment_layer_update_crop (GIMP_ADJUSTMENT_LAYER (layer));
}

static void
gimp_adjustment_layer_get_effective_mode (GimpLayer              *layer,
                                          GimpLayerMode          *mode,
                                          GimpLayerColorSpace    *blend_space,
                                          GimpLayerColorSpace    *composite_space,
                                          GimpLayerCompositeMode *composite_mode)
{
  if (! gimp_drawable_has_visible_filters (GIMP_DRAWABLE (layer)))
    {
      /*  there is nothing in the layer, and in normal mode that is what one
       *  sees of it
       */
      *mode            = GIMP_LAYER_MODE_NORMAL;
      *blend_space     = gimp_layer_mode_get_blend_space (*mode);
      *composite_space = gimp_layer_mode_get_composite_space (*mode);
      *composite_mode  = gimp_layer_mode_get_composite_mode (*mode);

      return;
    }

  GIMP_LAYER_CLASS (parent_class)->get_effective_mode (layer,
                                                       mode,
                                                       blend_space,
                                                       composite_space,
                                                       composite_mode);

  if (*mode == GIMP_LAYER_MODE_NORMAL ||
      *mode == GIMP_LAYER_MODE_NORMAL_LEGACY)
    {
      /*  the adjusted picture replaces the one below, putting it on top
       *  would make translucent pixels more opaque
       */
      *mode            = GIMP_LAYER_MODE_PASS_THROUGH;
      *blend_space     = gimp_layer_mode_get_blend_space (*mode);
      *composite_space = gimp_layer_mode_get_composite_space (*mode);
      *composite_mode  = gimp_layer_mode_get_composite_mode (*mode);
    }
  else if (*mode != GIMP_LAYER_MODE_PASS_THROUGH &&
           gimp_layer_get_composite_mode (layer) == GIMP_LAYER_COMPOSITE_AUTO &&
           gimp_layer_mode_is_composite_mode_mutable (*mode))
    {
      *composite_mode = GIMP_LAYER_COMPOSITE_CLIP_TO_BACKDROP;
    }
}

static gboolean
gimp_adjustment_layer_get_own_bounds (GimpGroupLayer *group,
                                      GeglRectangle  *bounds)
{
  GimpAdjustmentLayer *layer = GIMP_ADJUSTMENT_LAYER (group);

  if (gegl_rectangle_is_empty (&layer->bounds))
    {
      /*  still being put together, stay as you are  */
      gimp_item_get_offset (GIMP_ITEM (layer), &bounds->x, &bounds->y);

      bounds->width  = gimp_item_get_width  (GIMP_ITEM (layer));
      bounds->height = gimp_item_get_height (GIMP_ITEM (layer));
    }
  else
    {
      *bounds = layer->bounds;
    }

  return TRUE;
}

static gboolean
gimp_adjustment_layer_get_see_through (GimpGroupLayer *group)
{
  return gimp_drawable_has_visible_filters (GIMP_DRAWABLE (group));
}

static void
gimp_adjustment_layer_save (GimpSavable   *savable,
                            GimpSaveState *state)
{
  GimpAdjustmentLayer *layer = GIMP_ADJUSTMENT_LAYER (savable);

  gimp_savable_print_element_start (state, "adjustment-layer",
                                    "name",   "%s", gimp_object_get_name (layer),
                                    "x",      "%d", layer->bounds.x,
                                    "y",      "%d", layer->bounds.y,
                                    "width",  "%d", layer->bounds.width,
                                    "height", "%d", layer->bounds.height,
                                    NULL);

  layer_savable_iface->save (savable, state);

  gimp_savable_print_element_end (state, "adjustment-layer");
}

static gboolean
gimp_adjustment_layer_load_enter (GimpLoadState  *state,
                                  const gchar   **attribute_names,
                                  const gchar   **attribute_values,
                                  gpointer        user_data,
                                  GError        **error)
{
  GimpLayer     *layer;
  const gchar   *name   = NULL;
  GeglRectangle  bounds = { 0, };

  for (; *attribute_names; attribute_names++, attribute_values++)
    {
      if (g_strcmp0 (*attribute_names, "name") == 0)
        name = *attribute_values;
      else if (g_strcmp0 (*attribute_names, "x") == 0)
        bounds.x = atoi (*attribute_values);
      else if (g_strcmp0 (*attribute_names, "y") == 0)
        bounds.y = atoi (*attribute_values);
      else if (g_strcmp0 (*attribute_names, "width") == 0)
        bounds.width = atoi (*attribute_values);
      else if (g_strcmp0 (*attribute_names, "height") == 0)
        bounds.height = atoi (*attribute_values);
      else if (error && ! *error)
        g_set_error (error, GIMP_WLBR_ERROR, GIMP_WLBR_ERROR_FORMAT,
                     "%s: unexpected attribute: '%s'",
                     G_STRFUNC, *attribute_names);
    }

  layer_savable_iface->load_enter (state, attribute_names, attribute_values,
                                   user_data, error);

  layer = gimp_adjustment_layer_new (state->image, name, NULL, NULL);

  if (bounds.width  > 0 && bounds.width  <= GIMP_MAX_IMAGE_SIZE &&
      bounds.height > 0 && bounds.height <= GIMP_MAX_IMAGE_SIZE)
    gimp_adjustment_layer_set_bounds (GIMP_ADJUSTMENT_LAYER (layer), &bounds);

  gimp_savable_load_push_active_object (state, G_OBJECT (layer));

  return TRUE;
}


/*  public functions  */

/**
 * gimp_adjustment_layer_new:
 * @image:     the image the layer is for
 * @name:      (nullable): the name of the layer
 * @operation: (nullable): the GEGL operation which changes the colors
 * @icon_name: (nullable): the icon to show for the layer
 *
 * Returns: (transfer full): a new layer which covers the canvas, and which
 *          changes the colors of what is below it with @operation. Without
 *          one it doesn't change anything until a filter is added to it.
 */
GimpLayer *
gimp_adjustment_layer_new (GimpImage   *image,
                           const gchar *name,
                           const gchar *operation,
                           const gchar *icon_name)
{
  GimpAdjustmentLayer *layer;
  GeglRectangle        bounds = { 0, };

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (operation == NULL || gegl_has_operation (operation),
                        NULL);

  bounds.width  = gimp_image_get_width  (image);
  bounds.height = gimp_image_get_height (image);

  layer = GIMP_ADJUSTMENT_LAYER (gimp_drawable_new (GIMP_TYPE_ADJUSTMENT_LAYER,
                                                    image, name,
                                                    0, 0,
                                                    bounds.width, bounds.height,
                                                    gimp_image_get_layer_format (image, TRUE)));

  gimp_layer_set_mode (GIMP_LAYER (layer), GIMP_LAYER_MODE_PASS_THROUGH, FALSE);
  gimp_adjustment_layer_set_bounds (layer, &bounds);

  if (icon_name)
    gimp_viewable_set_icon_name (GIMP_VIEWABLE (layer), icon_name);

  if (operation)
    {
      GimpDrawableFilter     *filter;
      GimpDrawableFilterMask *mask;
      GeglNode               *node;

      node = gegl_node_new ();
      gegl_node_set (node,
                     "operation", operation,
                     NULL);

      if (gimp_operation_config_is_custom (image->gimp, operation))
        {
          GObject *config;

          config = g_object_new (gimp_operation_config_get_type (image->gimp,
                                                                 operation,
                                                                 icon_name,
                                                                 GIMP_TYPE_OPERATION_SETTINGS),
                                 NULL);

          /*  like the Levels tool, which can't change the default either  */
          if (! strcmp (operation, "gimp:levels"))
            g_object_set (config, "trc", GIMP_TRC_PERCEPTUAL, NULL);

          gegl_node_set (node, "config", config, NULL);
          g_object_unref (config);
        }

      filter = gimp_drawable_filter_new (GIMP_DRAWABLE (layer), name,
                                         node, icon_name);
      g_object_unref (node);

      /*  the layer has a mask, the filter doesn't need the selection  */
      mask = gimp_drawable_filter_mask_new (image, bounds.width, bounds.height);
      gimp_channel_clear (GIMP_CHANNEL (mask), NULL, FALSE);
      g_object_ref_sink (mask);
      g_object_set (filter, "mask", mask, NULL);
      g_object_unref (mask);

      gimp_drawable_filter_set_region (filter, GIMP_FILTER_REGION_DRAWABLE);
      gimp_drawable_filter_apply (filter, NULL);
      gimp_drawable_filter_commit (filter, TRUE, NULL, FALSE);
      gimp_drawable_filter_layer_mask_freeze (filter);

      g_object_unref (filter);
    }

  return GIMP_LAYER (layer);
}

/**
 * gimp_adjustment_layer_add_new:
 * @image:     an image
 * @name:      the name of the layer
 * @operation: the GEGL operation which changes the colors
 * @icon_name: the icon to show for the layer
 *
 * Adds a new adjustment layer above the selected layers. It works where the
 * selection is, or everywhere when nothing is selected, and that can be
 * changed later by painting on its mask.
 *
 * Returns: (transfer none): the new layer.
 */
GimpLayer *
gimp_adjustment_layer_add_new (GimpImage   *image,
                               const gchar *name,
                               const gchar *operation,
                               const gchar *icon_name)
{
  GimpChannel     *selection;
  GimpLayer       *layer;
  GimpLayer       *parent   = NULL;
  gint             position = 0;
  GimpAddMaskType  mask_type;
  GList           *layers;
  GList           *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (operation != NULL, NULL);

  selection = gimp_image_get_mask (image);
  layers    = gimp_image_get_layer_list (image);

  /*  the list starts with the topmost layer  */
  for (list = layers; list; list = g_list_next (list))
    {
      if (g_list_find (gimp_image_get_selected_layers (image), list->data))
        {
          parent   = gimp_layer_get_parent (list->data);
          position = gimp_item_get_index (list->data);
          break;
        }
    }

  g_list_free (layers);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Adjustment Layer"));

  layer = gimp_adjustment_layer_new (image, name, operation, icon_name);
  gimp_image_add_layer (image, layer, parent, position, TRUE);

  mask_type = (gimp_channel_is_empty (selection) ?
               GIMP_ADD_MASK_WHITE : GIMP_ADD_MASK_SELECTION);

  gimp_layer_add_mask (layer,
                       gimp_layer_create_mask (layer, mask_type, NULL),
                       TRUE, TRUE, NULL);

  /*  the selection is in the mask now, painting on it shouldn't be limited  */
  if (mask_type == GIMP_ADD_MASK_SELECTION)
    gimp_channel_clear (selection, NULL, TRUE);

  gimp_image_undo_group_end (image);

  return layer;
}

/**
 * gimp_adjustment_layer_new_from_group:
 * @group:  an empty layer group which isn't part of the image yet
 * @bounds: the rectangle of the layer
 *
 * An adjustment layer is saved as a layer group, for programs which don't
 * know about them. This makes one again from what was loaded.
 *
 * Returns: (transfer full): the adjustment layer.
 */
GimpLayer *
gimp_adjustment_layer_new_from_group (GimpLayer           *group,
                                      const GeglRectangle *bounds)
{
  GimpItem         *item = GIMP_ITEM (group);
  GimpItem         *new_item;
  GimpLayer        *layer;
  GimpParasiteList *parasites;

  g_return_val_if_fail (GIMP_IS_GROUP_LAYER (group), NULL);
  g_return_val_if_fail (! gimp_item_is_attached (item), NULL);
  g_return_val_if_fail (bounds != NULL, NULL);

  layer    = gimp_adjustment_layer_new (gimp_item_get_image (item),
                                        gimp_object_get_name (group),
                                        NULL, NULL);
  new_item = GIMP_ITEM (layer);

  gimp_adjustment_layer_set_bounds (GIMP_ADJUSTMENT_LAYER (layer), bounds);

  gimp_item_set_tattoo (new_item, gimp_item_get_tattoo (item));

  parasites = gimp_parasite_list_copy (gimp_item_get_parasites (item));
  gimp_parasite_list_remove (parasites, GIMP_ADJUSTMENT_LAYER_PARASITE);
  gimp_item_set_parasites (new_item, parasites);
  g_object_unref (parasites);

  gimp_item_set_visible         (new_item, gimp_item_get_visible (item), FALSE);
  gimp_item_set_color_tag       (new_item, gimp_item_get_color_tag (item), FALSE);
  gimp_item_set_lock_content    (new_item, gimp_item_get_lock_content (item), FALSE);
  gimp_item_set_lock_position   (new_item, gimp_item_get_lock_position (item), FALSE);
  gimp_item_set_lock_visibility (new_item, gimp_item_get_lock_visibility (item), FALSE);

  gimp_layer_set_opacity         (layer, gimp_layer_get_opacity (group), FALSE);
  gimp_layer_set_mode            (layer, gimp_layer_get_mode (group), FALSE);
  gimp_layer_set_blend_space     (layer, gimp_layer_get_blend_space (group), FALSE);
  gimp_layer_set_composite_space (layer, gimp_layer_get_composite_space (group), FALSE);
  gimp_layer_set_composite_mode  (layer, gimp_layer_get_composite_mode (group), FALSE);

  return layer;
}

/**
 * gimp_adjustment_layer_get_filter:
 * @layer: an adjustment layer
 *
 * Returns: (transfer none) (nullable): the filter whose settings are the
 *          settings of the layer.
 */
GimpDrawableFilter *
gimp_adjustment_layer_get_filter (GimpAdjustmentLayer *layer)
{
  GimpContainer *filters;
  GList         *list;

  g_return_val_if_fail (GIMP_IS_ADJUSTMENT_LAYER (layer), NULL);

  filters = gimp_drawable_get_filters (GIMP_DRAWABLE (layer));

  /*  the filter which was there first is the last one in the list  */
  for (list = GIMP_LIST (filters)->queue->tail; list; list = list->prev)
    {
      if (GIMP_IS_DRAWABLE_FILTER (list->data) &&
          ! gimp_drawable_filter_get_temporary (list->data))
        return list->data;
    }

  return NULL;
}

/**
 * gimp_adjustment_layer_set_bounds:
 * @layer:  an adjustment layer
 * @bounds: its new rectangle
 *
 * The part of the mask which is inside of @bounds stays where it is in the
 * picture.
 */
void
gimp_adjustment_layer_set_bounds (GimpAdjustmentLayer *layer,
                                  const GeglRectangle *bounds)
{
  g_return_if_fail (GIMP_IS_ADJUSTMENT_LAYER (layer));
  g_return_if_fail (bounds != NULL && ! gegl_rectangle_is_empty (bounds));

  layer->bounds = *bounds;

  _gimp_group_layer_update_size (GIMP_GROUP_LAYER (layer));
}

/**
 * gimp_adjustment_layer_cover_canvas:
 * @layer: an adjustment layer
 *
 * Makes the layer larger if there are parts of the canvas it doesn't cover.
 */
void
gimp_adjustment_layer_cover_canvas (GimpAdjustmentLayer *layer)
{
  GeglRectangle bounds;

  g_return_if_fail (GIMP_IS_ADJUSTMENT_LAYER (layer));

  gimp_adjustment_layer_get_fitting_bounds (layer, &bounds);

  /*  never make it smaller here, undo may still have a mask which fits  */
  gegl_rectangle_bounding_box (&bounds, &bounds, &layer->bounds);

  if (! gegl_rectangle_equal (&bounds, &layer->bounds))
    gimp_adjustment_layer_set_bounds (layer, &bounds);
}

/**
 * gimp_adjustment_layer_render_backdrop:
 * @layer: an adjustment layer which is part of an image
 * @rect:  the part of the picture to render, in the coordinates of the image
 *
 * Returns: (transfer full): the picture the layer changes, before it does.
 */
GeglBuffer *
gimp_adjustment_layer_render_backdrop (GimpAdjustmentLayer *layer,
                                       const GeglRectangle *rect)
{
  GimpImage  *image;
  GeglBuffer *buffer;
  GeglNode   *node;
  GeglNode   *producer;

  g_return_val_if_fail (GIMP_IS_ADJUSTMENT_LAYER (layer), NULL);
  g_return_val_if_fail (gimp_item_is_attached (GIMP_ITEM (layer)), NULL);
  g_return_val_if_fail (rect != NULL, NULL);

  image  = gimp_item_get_image (GIMP_ITEM (layer));
  buffer = gegl_buffer_new (rect, gimp_drawable_get_format (GIMP_DRAWABLE (layer)));

  /*  make sure the layers are connected  */
  (void) gimp_projectable_get_graph (GIMP_PROJECTABLE (image));

  node     = gimp_filter_get_node (GIMP_FILTER (layer));
  producer = gegl_node_get_producer (node, "input", NULL);

  if (producer)
    gegl_node_blit_buffer (producer, buffer, rect, 0, GEGL_ABYSS_NONE);

  return buffer;
}


/*  private functions  */

/*  The smallest rectangle which covers the canvas and the mask  */
static void
gimp_adjustment_layer_get_fitting_bounds (GimpAdjustmentLayer *layer,
                                          GeglRectangle       *bounds)
{
  GimpImage *image = gimp_item_get_image (GIMP_ITEM (layer));
  GimpItem  *mask  = GIMP_ITEM (gimp_layer_get_mask (GIMP_LAYER (layer)));

  bounds->x      = 0;
  bounds->y      = 0;
  bounds->width  = gimp_image_get_width  (image);
  bounds->height = gimp_image_get_height (image);

  if (mask)
    {
      GeglRectangle mask_bounds;

      gimp_item_get_offset (mask, &mask_bounds.x, &mask_bounds.y);

      mask_bounds.width  = gimp_item_get_width  (mask);
      mask_bounds.height = gimp_item_get_height (mask);

      gegl_rectangle_bounding_box (bounds, bounds, &mask_bounds);
    }
}

static void
gimp_adjustment_layer_set_crop (GimpAdjustmentLayer *layer,
                                const GeglRectangle *crop)
{
  GeglRectangle rect = *crop;

  layer->crop = rect;

  /*  to gegl:crop an empty rectangle means everything  */
  if (gegl_rectangle_is_empty (&rect))
    gegl_rectangle_set (&rect, -2, -2, 1, 1);

  gegl_node_set (layer->crop_node,
                 "operation", "gegl:crop",
                 "x",         (gdouble) rect.x,
                 "y",         (gdouble) rect.y,
                 "width",     (gdouble) rect.width,
                 "height",    (gdouble) rect.height,
                 NULL);
}

/*  Looks where the mask is not empty  */
static void
gimp_adjustment_layer_update_crop (GimpAdjustmentLayer *layer)
{
  GimpLayerMask *mask = gimp_layer_get_mask (GIMP_LAYER (layer));

  if (! layer->crop_node)
    return;

  if (mask && gimp_layer_get_apply_mask (GIMP_LAYER (layer)))
    {
      GeglRectangle bounds;

      /*  with an empty mask there is nothing to do at all  */
      if (! gimp_item_bounds (GIMP_ITEM (mask),
                              &bounds.x,     &bounds.y,
                              &bounds.width, &bounds.height))
        bounds.width = bounds.height = 0;

      gimp_adjustment_layer_set_crop (layer, &bounds);
    }
  else
    {
      gegl_node_set (layer->crop_node,
                     "operation", "gegl:nop",
                     NULL);
    }
}

static void
gimp_adjustment_layer_mask_update (GimpDrawable        *mask,
                                   gint                 x,
                                   gint                 y,
                                   gint                 width,
                                   gint                 height,
                                   GimpAdjustmentLayer *layer)
{
  GeglRectangle rect = { x, y, width, height };

  if (! layer->crop_node                                            ||
      gimp_layer_get_mask (GIMP_LAYER (layer)) != (gpointer) mask   ||
      ! gimp_layer_get_apply_mask (GIMP_LAYER (layer))              ||
      width < 1 || height < 1)
    return;

  if (width  >= gimp_item_get_width  (GIMP_ITEM (mask)) &&
      height >= gimp_item_get_height (GIMP_ITEM (mask)))
    {
      gimp_adjustment_layer_update_crop (layer);
    }
  else if (! gegl_rectangle_contains (&layer->crop, &rect))
    {
      /*  while one paints on it, it only grows  */
      if (gegl_rectangle_is_empty (&layer->crop))
        layer->crop = rect;
      else
        gegl_rectangle_bounding_box (&rect, &rect, &layer->crop);

      gimp_adjustment_layer_set_crop (layer, &rect);
    }
}
