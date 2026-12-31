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

/* gimpimage-match-light.c — A picture on a page or a photo gets its light.
 *
 * exports: see gimpimage-match-light.h
 * used_by: app/actions/layers-design-commands.c, app/display/gimpstudiobar.c
 * related: app/operations/gimpmatchlight.c, app/core/gimpimage-titles.c adds
 *          its effects in the same way
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <math.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "operations/gimpmatchlight.h"

#include "gimpchannel.h"
#include "gimpcontainer.h"
#include "gimpdrawable.h"
#include "gimpdrawable-filters.h"
#include "gimpdrawablefilter.h"
#include "gimpdrawablefiltermask.h"
#include "gimpimage.h"
#include "gimpimage-duplicate.h"
#include "gimpimage-match-light.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimpimage-undo-push.h"
#include "gimplayer.h"
#include "gimplayermask.h"
#include "gimplist.h"
#include "gimppickable.h"
#include "gimpprojection.h"

#include "gimp-intl.h"


#define MATCH_LIGHT "gimp:match-light"
#define RECOLOR     "gegl:hue-chroma"
#define SIZE        160      /*  of the small pictures to look at  */
#define AROUND      0.3      /*  what is close by counts as well   */


static GimpDrawableFilter *
get_filter (GimpLayer   *layer,
            const gchar *operation)
{
  GimpContainer *filters = gimp_drawable_get_filters (GIMP_DRAWABLE (layer));
  GList         *list;

  for (list = GIMP_LIST (filters)->queue->head; list; list = g_list_next (list))
    if (GIMP_IS_DRAWABLE_FILTER (list->data) &&
        ! gimp_drawable_filter_get_temporary (list->data))
      {
        GeglNode *node = gimp_drawable_filter_get_operation (list->data);

        if (node && ! g_strcmp0 (gegl_node_get_operation (node), operation))
          return list->data;
      }

  return NULL;
}

/*  "CIE Lab alpha float", free it  */
static gfloat *
get_small (GeglBuffer          *buffer,
           const GeglRectangle *area,
           const Babl          *format,
           gint                 n_components,
           gint                *width,
           gint                *height)
{
  gdouble  scale = MIN (1.0, (gdouble) SIZE / MAX (area->width, area->height));
  gfloat  *pixels;

  *width  = MAX (1, (gint) (area->width  * scale));
  *height = MAX (1, (gint) (area->height * scale));

  /*  Never GEGL_BUFFER_FILTER_BOX: GEGL writes behind the end of its own memory
   *  with it, when the picture is a little less than 2, 4, 8... times as large
   *  as the small one. GIMPCraft crashes some time later then.
   */
  pixels = g_new (gfloat, (gsize) *width * *height * n_components);
  gegl_buffer_get (buffer,
                   GEGL_RECTANGLE (floor (area->x * scale), floor (area->y * scale),
                                   *width, *height),
                   scale, format, pixels,
                   GEGL_AUTO_ROWSTRIDE,
                   GEGL_ABYSS_NONE);

  return pixels;
}

/*  How it looks without the layer and all that is in front of it  */
static GeglBuffer *
render_behind (GimpLayer *layer)
{
  GimpImage    *image = gimp_item_get_image (GIMP_ITEM (layer));
  GimpImage    *copy  = gimp_image_duplicate_to_read (image);
  GimpViewable *top   = GIMP_VIEWABLE (layer);
  GeglBuffer   *buffer;
  GList        *layers;
  GList        *list;
  gint          index;

  /*  a picture in a frame of a template: the page is behind the frame  */
  while (gimp_viewable_get_parent (top))
    top = gimp_viewable_get_parent (top);

  index = gimp_item_get_index (GIMP_ITEM (top));

  gimp_image_undo_disable (copy);

  layers = g_list_copy (gimp_image_get_layer_iter (copy));
  for (list = layers; list && index >= 0; list = g_list_next (list), index--)
    gimp_image_remove_layer (copy, list->data, FALSE, NULL);
  g_list_free (layers);

  gimp_projection_draw_now (gimp_image_get_projection (copy), NULL);
  buffer = gegl_buffer_dup (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (copy))));

  g_object_unref (copy);

  return buffer;
}

static gboolean
find_values (GimpLayer            *layer,
             GimpMatchLightValues *values)
{
  const Babl    *lab    = babl_format ("CIE Lab alpha float");
  GimpImage     *image  = gimp_item_get_image (GIMP_ITEM (layer));
  GimpLayerMask *mask   = gimp_layer_get_mask (layer);
  GeglRectangle  canvas = { 0, 0, gimp_image_get_width  (image),
                                  gimp_image_get_height (image) };
  GeglRectangle  bounds = { 0, 0, gimp_item_get_width  (GIMP_ITEM (layer)),
                                  gimp_item_get_height (GIMP_ITEM (layer)) };
  GeglRectangle  area;
  GeglBuffer    *buffer;
  gfloat        *subject;
  gfloat        *behind;
  gint           x, y;
  gint           width, height;
  gint           behind_width, behind_height;
  gint           around_x, around_y;
  gboolean       found;

  gimp_item_get_offset (GIMP_ITEM (layer), &x, &y);

  around_x = AROUND * bounds.width;
  around_y = AROUND * bounds.height;
  area     = *GEGL_RECTANGLE (x - around_x, y - around_y,
                              bounds.width  + 2 * around_x,
                              bounds.height + 2 * around_y);

  if (! gegl_rectangle_intersect (&area, &area, &canvas))
    return FALSE;

  /*  the picture as it is, without its effects  */
  subject = get_small (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                       &bounds, lab, 4, &width, &height);

  if (mask && gimp_layer_get_apply_mask (layer))
    {
      gfloat *visible = get_small (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                                   &bounds, babl_format ("Y float"), 1,
                                   &width, &height);
      gint    i;

      for (i = 0; i < width * height; i++)
        subject[4 * i + 3] *= visible[i];

      g_free (visible);
    }

  buffer = render_behind (layer);
  behind = get_small (buffer, &area, lab, 4, &behind_width, &behind_height);
  g_object_unref (buffer);

  found = gimp_match_light_find (subject, width * height,
                                 behind, behind_width, behind_height,
                                 values);

  g_free (behind);
  g_free (subject);

  return found;
}

static void
add_filter (GimpLayer   *layer,
            GeglNode    *node,
            const gchar *name)
{
  GimpImage              *image = gimp_item_get_image (GIMP_ITEM (layer));
  GimpDrawableFilter     *filter;
  GimpDrawableFilterMask *mask;

  filter = gimp_drawable_filter_new (GIMP_DRAWABLE (layer), name,
                                     node, "gimp-tool-color-balance");

  /*  what is selected does not matter, all of the picture is in the light  */
  mask = gimp_drawable_filter_mask_new (image,
                                        gimp_image_get_width  (image),
                                        gimp_image_get_height (image));
  gimp_channel_clear (GIMP_CHANNEL (mask), NULL, FALSE);
  g_object_ref_sink (mask);
  g_object_set (filter, "mask", mask, NULL);
  g_object_unref (mask);

  gimp_image_undo_push_filter_add (image, name,
                                   GIMP_DRAWABLE (layer), filter);

  gimp_drawable_filter_apply (filter, NULL);
  gimp_drawable_filter_commit (filter, TRUE, NULL, FALSE);
  gimp_drawable_filter_layer_mask_freeze (filter);

  g_object_unref (filter);
}


/*  public functions  */

gboolean
gimp_layer_match_light (GimpLayer *layer,
                        gdouble    strength)
{
  GimpMatchLightValues  values;
  GimpDrawableFilter   *filter;
  GeglNode             *node;
  gdouble               min, max, normal;
  gint                  i;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);
  g_return_val_if_fail (gimp_item_is_attached (GIMP_ITEM (layer)), FALSE);

  if (! find_values (layer, &values))
    return FALSE;

  filter = get_filter (layer, MATCH_LIGHT);

  if (strength < 0.0 && ! gimp_layer_get_match_light_strength (layer, &strength))
    {
      gimp_match_light_get_range (GIMP_MATCH_STRENGTH, &min, &max, &normal);
      strength = normal;
    }

  values.v[GIMP_MATCH_STRENGTH] = strength;

  if (filter)
    {
      gimp_image_undo_push_filter_modified (gimp_item_get_image (GIMP_ITEM (layer)),
                                            C_("undo-type", "Match Light"),
                                            GIMP_DRAWABLE (layer), filter);
      node = g_object_ref (gimp_drawable_filter_get_operation (filter));
    }
  else
    {
      node = gegl_node_new_child (NULL, "operation", MATCH_LIGHT, NULL);
    }

  for (i = 0; i < GIMP_MATCH_N_VALUES; i++)
    {
      gimp_match_light_get_range (i, &min, &max, &normal);
      gegl_node_set (node,
                     gimp_match_light_get_name (i), CLAMP (values.v[i], min, max),
                     NULL);
    }

  if (filter)
    gimp_drawable_filter_apply (filter, NULL);
  else
    add_filter (layer, node, _("Match Light"));

  g_object_unref (node);

  return TRUE;
}

void
gimp_layer_unmatch_light (GimpLayer *layer)
{
  GimpDrawableFilter *filter;

  g_return_if_fail (GIMP_IS_LAYER (layer));

  filter = get_filter (layer, MATCH_LIGHT);

  if (filter)
    {
      gimp_image_undo_push_filter_remove (gimp_item_get_image (GIMP_ITEM (layer)),
                                          C_("undo-type", "Match Light"),
                                          GIMP_DRAWABLE (layer), filter);
      gimp_drawable_filter_abort (filter);
    }
}

gboolean
gimp_layer_get_match_light_strength (GimpLayer *layer,
                                     gdouble   *strength)
{
  GimpDrawableFilter *filter;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  filter = get_filter (layer, MATCH_LIGHT);

  if (filter && strength)
    gegl_node_get (gimp_drawable_filter_get_operation (filter),
                   "strength", strength,
                   NULL);

  return filter != NULL;
}

void
gimp_layer_set_match_light_strength (GimpLayer *layer,
                                     gdouble    strength,
                                     gboolean   push_undo)
{
  GimpDrawableFilter *filter;

  g_return_if_fail (GIMP_IS_LAYER (layer));

  filter = get_filter (layer, MATCH_LIGHT);

  if (! filter)
    return;

  if (push_undo)
    gimp_image_undo_push_filter_modified (gimp_item_get_image (GIMP_ITEM (layer)),
                                          C_("undo-type", "Match Light"),
                                          GIMP_DRAWABLE (layer), filter);

  gegl_node_set (gimp_drawable_filter_get_operation (filter),
                 "strength", CLAMP (strength, 0.0, 100.0),
                 NULL);
  gimp_drawable_filter_apply (filter, NULL);
}

void
gimp_layer_get_recolor (GimpLayer *layer,
                        gdouble   *hue,
                        gdouble   *strong,
                        gdouble   *light)
{
  GimpDrawableFilter *filter;

  g_return_if_fail (GIMP_IS_LAYER (layer));

  *hue = *strong = *light = 0.0;

  filter = get_filter (layer, RECOLOR);

  if (filter)
    gegl_node_get (gimp_drawable_filter_get_operation (filter),
                   "hue",       hue,
                   "chroma",    strong,
                   "lightness", light,
                   NULL);
}

void
gimp_layer_set_recolor (GimpLayer *layer,
                        gdouble    hue,
                        gdouble    strong,
                        gdouble    light,
                        gboolean   push_undo)
{
  GimpDrawableFilter *filter;
  GimpImage          *image;
  gboolean            nothing = (hue == 0.0 && strong == 0.0 && light == 0.0);

  g_return_if_fail (GIMP_IS_LAYER (layer));

  image  = gimp_item_get_image (GIMP_ITEM (layer));
  filter = get_filter (layer, RECOLOR);

  if (nothing && filter)
    {
      gimp_image_undo_push_filter_remove (image, C_("undo-type", "Other Colors"),
                                          GIMP_DRAWABLE (layer), filter);
      gimp_drawable_filter_abort (filter);
    }
  else if (filter)
    {
      if (push_undo)
        gimp_image_undo_push_filter_modified (image,
                                              C_("undo-type", "Other Colors"),
                                              GIMP_DRAWABLE (layer), filter);

      gegl_node_set (gimp_drawable_filter_get_operation (filter),
                     "hue",       hue,
                     "chroma",    strong,
                     "lightness", light,
                     NULL);
      gimp_drawable_filter_apply (filter, NULL);
    }
  else if (! nothing)
    {
      GeglNode *node = gegl_node_new_child (NULL,
                                            "operation", RECOLOR,
                                            "hue",       hue,
                                            "chroma",    strong,
                                            "lightness", light,
                                            NULL);

      gimp_image_make_rgb (image);
      add_filter (layer, node, _("Other Colors"));
      g_object_unref (node);
    }
}
