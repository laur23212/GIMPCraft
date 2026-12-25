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

/* gimpimage-pro-jobs.c — What professionals set up by hand, in one step.
 *
 * exports: see gimpimage-pro-jobs.h
 * used_by: see gimpimage-pro-jobs.h
 * rules:   see gimpimage-pro-jobs.h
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

#include "gimpchannel.h"
#include "gimpcontainer.h"
#include "gimpgrouplayer.h"
#include "gimpimage.h"
#include "gimpimage-pro-jobs.h"
#include "gimpimage-undo.h"
#include "gimpitemstack.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimppickable.h"
#include "gimpprojection.h"

#include "gimp-intl.h"


/*  Marks the group of a clipping mask  */
#define CLIP_PARASITE  "gimpcraft-clipping-mask"

/*  A GKeyFile, one group for each comp  */
#define COMPS_PARASITE "gimpcraft-layer-comps"


/*  private functions  */

static void
add_above (GimpImage *image,
           GimpLayer *layer,
           GimpItem  *below)
{
  gimp_image_add_layer (image, layer,
                        GIMP_LAYER (gimp_item_get_parent (below)),
                        gimp_item_get_index (below), TRUE);
}

static void
set_mark (GimpItem    *item,
          const gchar *name)
{
  GimpParasite *parasite = gimp_parasite_new (name,
                                              GIMP_PARASITE_PERSISTENT |
                                              GIMP_PARASITE_UNDOABLE,
                                              2, "1");

  gimp_item_parasite_attach (item, parasite, FALSE);
  gimp_parasite_free (parasite);
}

static gboolean
is_clip_group (GimpItem *item)
{
  return (item && GIMP_IS_GROUP_LAYER (item) &&
          gimp_item_parasite_find (item, CLIP_PARASITE) != NULL);
}

/*  From the top to the bottom, all in the same group, with nothing between  */
static GList *
get_neighbors (GList *layers)
{
  GList *sorted;
  GList *list;
  gint   index;

  if (! layers)
    return NULL;

  sorted = g_list_copy (layers);

  for (list = layers; list; list = g_list_next (list))
    if (gimp_item_get_parent (list->data) != gimp_item_get_parent (layers->data))
      {
        g_list_free (sorted);
        return NULL;
      }

  /*  few are ever selected  */
  for (list = sorted; list; list = g_list_next (list))
    for (GList *other = g_list_next (list); other; other = g_list_next (other))
      if (gimp_item_get_index (other->data) < gimp_item_get_index (list->data))
        {
          gpointer swap = list->data;

          list->data  = other->data;
          other->data = swap;
        }

  index = gimp_item_get_index (sorted->data);

  for (list = sorted; list; list = g_list_next (list), index++)
    if (gimp_item_get_index (list->data) != index)
      {
        g_list_free (sorted);
        return NULL;
      }

  return sorted;
}

/*  The layer below the ones which are clipped  */
static GimpLayer *
get_base (GimpImage *image,
          GList     *neighbors)
{
  GimpItem      *lowest = g_list_last (neighbors)->data;
  GimpContainer *container;

  container = gimp_item_get_container (lowest);

  return (GimpLayer *) gimp_container_get_child_by_index (container,
                                                          gimp_item_get_index (lowest) + 1);
}


/*  public functions  */

GimpLayer *
gimp_image_separate_frequencies (GimpImage    *image,
                                 GimpDrawable *drawable,
                                 gdouble       radius)
{
  const Babl         *format = babl_format ("R'G'B'A float");
  GimpLayer          *group;
  GimpLayer          *layers[2];
  GeglBuffer         *src;
  GeglBuffer         *low;
  GeglBufferIterator *iter;
  GList              *selected;
  gint                width, height;
  gint                x, y;
  gint                i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_LAYER (drawable), NULL);

  gimp_item_get_offset (GIMP_ITEM (drawable), &x, &y);
  width  = gimp_item_get_width  (GIMP_ITEM (drawable));
  height = gimp_item_get_height (GIMP_ITEM (drawable));
  src    = gimp_drawable_get_buffer (drawable);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Frequency Separation"));

  group = gimp_group_layer_new (image);
  gimp_object_set_name (GIMP_OBJECT (group), _("Frequency Separation"));
  add_above (image, group, GIMP_ITEM (drawable));

  for (i = 0; i < 2; i++)
    {
      layers[i] = gimp_layer_new (image, width, height,
                                  gimp_image_get_layer_format (image, TRUE),
                                  i ? _("Texture") : _("Colors"),
                                  GIMP_OPACITY_OPAQUE,
                                  i ? GIMP_LAYER_MODE_GRAIN_MERGE :
                                      GIMP_LAYER_MODE_NORMAL);
      gimp_item_set_offset (GIMP_ITEM (layers[i]), x, y);
    }

  gimp_gegl_apply_gaussian_blur (src, NULL, NULL,
                                 gimp_drawable_get_buffer (GIMP_DRAWABLE (layers[0])),
                                 NULL, radius, radius,
                                 GAUSSIAN_BLUR_ABYSS_CLAMP);

  /*  from the rounded colors, so that both together are exact again  */
  low  = gimp_drawable_get_buffer (GIMP_DRAWABLE (layers[0]));
  iter = gegl_buffer_iterator_new (gimp_drawable_get_buffer (GIMP_DRAWABLE (layers[1])),
                                   NULL, 0, format,
                                   GEGL_ACCESS_WRITE, GEGL_ABYSS_NONE, 3);
  gegl_buffer_iterator_add (iter, src, NULL, 0, format,
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);
  gegl_buffer_iterator_add (iter, low, NULL, 0, format,
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat       *d = iter->items[0].data;
      const gfloat *s = iter->items[1].data;
      const gfloat *l = iter->items[2].data;
      gint          n = iter->length;

      for (; n--; d += 4, s += 4, l += 4)
        {
          for (i = 0; i < 3; i++)
            d[i] = s[i] - l[i] + 128.0f / 255.0f;
          d[3] = s[3];
        }
    }

  gimp_image_add_layer (image, layers[0], group, 0, TRUE);
  gimp_image_add_layer (image, layers[1], group, 0, TRUE);

  selected = g_list_prepend (NULL, layers[0]);
  gimp_image_set_selected_layers (image, selected);
  g_list_free (selected);

  gimp_image_undo_group_end (image);

  return group;
}

GimpLayer *
gimp_image_add_dodge_burn_layer (GimpImage *image)
{
  GimpLayer *layer;
  GeglColor *gray;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  layer = gimp_layer_new (image,
                          gimp_image_get_width  (image),
                          gimp_image_get_height (image),
                          gimp_image_get_layer_format (image, TRUE),
                          _("Dodge & Burn"),
                          GIMP_OPACITY_OPAQUE,
                          GIMP_LAYER_MODE_SOFTLIGHT);

  gray = gegl_color_new (NULL);
  gegl_color_set_pixel (gray, babl_format ("R'G'B' double"),
                        (gdouble[]) { 0.5, 0.5, 0.5 });
  gegl_buffer_set_color (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                         NULL, gray);
  g_object_unref (gray);

  gimp_image_add_layer (image, layer, GIMP_IMAGE_ACTIVE_PARENT, -1, TRUE);

  return layer;
}

void
gimp_image_add_luminosity_masks (GimpImage *image)
{
  static const struct
  {
    const gchar *name;
    guint32      color;
  }
  infos[] =
  {
    { N_("Lights 1"),   0xffe08a },
    { N_("Lights 2"),   0xffd050 },
    { N_("Lights 3"),   0xffc010 },
    { N_("Midtones 1"), 0x9ad0a0 },
    { N_("Midtones 2"), 0x6ab878 },
    { N_("Midtones 3"), 0x3aa050 },
    { N_("Darks 1"),    0x90a8d8 },
    { N_("Darks 2"),    0x6080c0 },
    { N_("Darks 3"),    0x3058a8 }
  };
  GimpPickable *pickable;
  GimpChannel  *channels[G_N_ELEMENTS (infos)];
  GList        *selected_layers;
  gint          width, height;
  gfloat       *light;
  gfloat       *row;
  gint          i, x, y;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  width    = gimp_image_get_width  (image);
  height   = gimp_image_get_height (image);
  pickable = GIMP_PICKABLE (gimp_image_get_projection (image));
  gimp_pickable_flush (pickable);

  for (i = 0; i < G_N_ELEMENTS (infos); i++)
    {
      GeglColor *color = gegl_color_new (NULL);
      gdouble    rgba[4];

      rgba[0] = (infos[i].color >> 16)        / 255.0;
      rgba[1] = (infos[i].color >> 8  & 0xff) / 255.0;
      rgba[2] = (infos[i].color       & 0xff) / 255.0;
      rgba[3] = 0.5;
      gegl_color_set_pixel (color, babl_format ("R'G'B'A double"), rgba);

      channels[i] = gimp_channel_new (image, width, height,
                                      gettext (infos[i].name), color);
      g_object_unref (color);
    }

  light = g_new (gfloat, width);
  row   = g_new (gfloat, width);

  for (y = 0; y < height; y++)
    {
      const GeglRectangle rect = { 0, y, width, 1 };

      gegl_buffer_get (gimp_pickable_get_buffer (pickable), &rect, 1.0,
                       babl_format ("Y' float"), light,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (i = 0; i < G_N_ELEMENTS (infos); i++)
        {
          for (x = 0; x < width; x++)
            {
              gfloat value = CLAMP (light[x], 0.0f, 1.0f);

              if (i / 3 == 1)
                value = 4.0f * value * (1.0f - value);
              else if (i / 3 == 2)
                value = 1.0f - value;

              /*  each one is narrower than the one before  */
              row[x] = (i % 3 == 0 ? value :
                        i % 3 == 1 ? value * value :
                                     value * value * value * value);
            }

          gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (channels[i])),
                           &rect, 0, babl_format ("Y float"), row,
                           GEGL_AUTO_ROWSTRIDE);
        }
    }

  g_free (light);
  g_free (row);

  /*  the layers stay selected, a new channel would take that away  */
  selected_layers = g_list_copy (gimp_image_get_selected_layers (image));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                               C_("undo-type", "Luminosity Masks"));

  for (i = G_N_ELEMENTS (infos) - 1; i >= 0; i--)
    {
      gimp_item_set_visible (GIMP_ITEM (channels[i]), FALSE, FALSE);
      gimp_image_add_channel (image, channels[i], NULL, 0, TRUE);
    }

  if (selected_layers)
    gimp_image_set_selected_layers (image, selected_layers);

  gimp_image_undo_group_end (image);

  g_list_free (selected_layers);
}

gboolean
gimp_layer_is_clipped (GimpLayer *layer)
{
  GimpItem *parent;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  parent = gimp_item_get_parent (GIMP_ITEM (layer));

  /*  the lowest one is what the others are clipped to  */
  return (is_clip_group (parent) &&
          gimp_item_get_index (GIMP_ITEM (layer)) + 1 <
          gimp_container_get_n_children (gimp_item_get_container (GIMP_ITEM (layer))));
}

gboolean
gimp_image_can_clip_layers (GimpImage *image,
                            GList     *layers)
{
  GList    *neighbors = get_neighbors (layers);
  gboolean  can;

  if (! neighbors)
    return FALSE;

  can = (get_base (image, neighbors) != NULL &&
         ! is_clip_group (gimp_item_get_parent (neighbors->data)));

  g_list_free (neighbors);

  return can;
}

/*  A group with the layers and the one below. In it, "Clip to Backdrop" means
 *  that one, and an adjustment layer changes nothing else.
 */
gboolean
gimp_image_clip_layers (GimpImage *image,
                        GList     *layers)
{
  GList     *neighbors;
  GList     *list;
  GimpLayer *base;
  GimpLayer *group;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  if (! gimp_image_can_clip_layers (image, layers))
    return FALSE;

  neighbors = get_neighbors (layers);
  base      = get_base (image, neighbors);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_ITEM_REORDER,
                               C_("undo-type", "Create Clipping Mask"));

  if (is_clip_group (GIMP_ITEM (base)))
    {
      group = base;
    }
  else
    {
      gchar *name;

      group = gimp_group_layer_new (image);
      /* TRANSLATORS: %s is the name of a layer. Others are only seen where it is */
      name  = g_strdup_printf (_("Clipped to %s"), gimp_object_get_name (base));
      gimp_object_take_name (GIMP_OBJECT (group), name);
      set_mark (GIMP_ITEM (group), CLIP_PARASITE);

      add_above (image, group, GIMP_ITEM (base));
      gimp_image_reorder_item (image, GIMP_ITEM (base), GIMP_ITEM (group), 0,
                               TRUE, NULL);
    }

  for (list = g_list_last (neighbors); list; list = g_list_previous (list))
    {
      gimp_image_reorder_item (image, list->data, GIMP_ITEM (group), 0,
                               TRUE, NULL);
      gimp_layer_set_composite_mode (list->data,
                                     GIMP_LAYER_COMPOSITE_CLIP_TO_BACKDROP,
                                     TRUE);
    }

  gimp_image_set_selected_layers (image, layers);

  gimp_image_undo_group_end (image);

  g_list_free (neighbors);

  return TRUE;
}

void
gimp_image_release_layers (GimpImage *image,
                           GList     *layers)
{
  GList *copy;
  GList *list;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  copy = g_list_copy (layers);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_IMAGE_ITEM_REORDER,
                               C_("undo-type", "Release Clipping Mask"));

  for (list = copy; list; list = g_list_next (list))
    {
      GimpItem *item  = list->data;
      GimpItem *group = gimp_item_get_parent (item);
      GimpItem *base;

      if (! gimp_layer_is_clipped (list->data))
        continue;

      gimp_layer_set_composite_mode (list->data, GIMP_LAYER_COMPOSITE_AUTO,
                                     TRUE);
      gimp_image_reorder_item (image, item, gimp_item_get_parent (group),
                               gimp_item_get_index (group), TRUE, NULL);

      /*  the last one, so nothing is clipped any more  */
      if (gimp_container_get_n_children (gimp_viewable_get_children (GIMP_VIEWABLE (group))) == 1)
        {
          base = GIMP_ITEM (gimp_container_get_first_child (gimp_viewable_get_children (GIMP_VIEWABLE (group))));

          gimp_image_reorder_item (image, base, gimp_item_get_parent (group),
                                   gimp_item_get_index (group), TRUE, NULL);
          gimp_image_remove_layer (image, GIMP_LAYER (group), TRUE, NULL);
        }
    }

  gimp_image_set_selected_layers (image, copy);

  gimp_image_undo_group_end (image);

  g_list_free (copy);
}


/*  layer comps  */

static GKeyFile *
load_comps (GimpImage *image)
{
  const GimpParasite *parasite = gimp_image_parasite_find (image, COMPS_PARASITE);
  GKeyFile           *comps    = g_key_file_new ();

  if (parasite)
    {
      guint32       size;
      const gchar  *data = gimp_parasite_get_data (parasite, &size);

      if (size > 0)
        g_key_file_load_from_data (comps, data, strnlen (data, size),
                                   G_KEY_FILE_NONE, NULL);
    }

  return comps;
}

static void
save_comps (GimpImage *image,
            GKeyFile  *comps)
{
  GimpParasite *parasite;
  gchar        *text;
  gsize         length;

  text     = g_key_file_to_data (comps, &length, NULL);
  parasite = gimp_parasite_new (COMPS_PARASITE,
                                GIMP_PARASITE_PERSISTENT |
                                GIMP_PARASITE_UNDOABLE,
                                length + 1, text);
  gimp_image_parasite_attach (image, parasite, TRUE);
  gimp_parasite_free (parasite);
  g_free (text);
}

/*  Names can have any letters, the groups of a GKeyFile can't  */
static gchar *
find_comp (GKeyFile    *comps,
           const gchar *name)
{
  gchar **groups = g_key_file_get_groups (comps, NULL);
  gchar  *found  = NULL;
  gint    i;

  for (i = 0; groups[i] && ! found; i++)
    {
      gchar *other = g_key_file_get_string (comps, groups[i], "name", NULL);

      if (! g_strcmp0 (name, other))
        found = g_strdup (groups[i]);

      g_free (other);
    }

  g_strfreev (groups);

  return found;
}

/*  The names, free with g_list_free_full (list, g_free)  */
GList *
gimp_image_get_layer_comps (GimpImage *image)
{
  GKeyFile  *comps;
  GList     *names = NULL;
  gchar    **groups;
  gint       i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  comps  = load_comps (image);
  groups = g_key_file_get_groups (comps, NULL);

  for (i = 0; groups[i]; i++)
    {
      gchar *name = g_key_file_get_string (comps, groups[i], "name", NULL);

      if (name)
        names = g_list_prepend (names, name);
    }

  g_strfreev (groups);
  g_key_file_free (comps);

  return g_list_reverse (names);
}

void
gimp_image_save_layer_comp (GimpImage   *image,
                            const gchar *name)
{
  GKeyFile *comps;
  gchar    *group;
  GList    *layers;
  GList    *list;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (name != NULL);

  comps = load_comps (image);
  group = find_comp (comps, name);

  if (group)
    {
      g_key_file_remove_group (comps, group, NULL);
    }
  else
    {
      gint i = 1;

      do
        {
          g_free (group);
          group = g_strdup_printf ("comp %d", i++);
        }
      while (g_key_file_has_group (comps, group));
    }

  g_key_file_set_string (comps, group, "name", name);

  layers = gimp_image_get_layer_list (image);

  for (list = layers; list; list = g_list_next (list))
    {
      GimpItem *item  = list->data;
      gchar     key[32];
      gchar     opacity[G_ASCII_DTOSTR_BUF_SIZE];
      gchar    *value;

      g_snprintf (key, sizeof (key), "layer-%u", gimp_item_get_tattoo (item));
      g_ascii_formatd (opacity, sizeof (opacity), "%.5f",
                       gimp_layer_get_opacity (list->data));

      /*  visible, opacity, mode, x, y  */
      value = g_strdup_printf ("%d %s %d %d %d",
                               gimp_item_get_visible (item) ? 1 : 0,
                               opacity,
                               gimp_layer_get_mode (list->data),
                               gimp_item_get_offset_x (item),
                               gimp_item_get_offset_y (item));
      g_key_file_set_string (comps, group, key, value);
      g_free (value);
    }

  save_comps (image, comps);

  g_list_free (layers);
  g_free (group);
  g_key_file_free (comps);
}

void
gimp_image_delete_layer_comp (GimpImage   *image,
                              const gchar *name)
{
  GKeyFile *comps;
  gchar    *group;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  comps = load_comps (image);
  group = find_comp (comps, name);

  if (group)
    {
      g_key_file_remove_group (comps, group, NULL);
      save_comps (image, comps);
      g_free (group);
    }

  g_key_file_free (comps);
}

gboolean
gimp_image_apply_layer_comp (GimpImage   *image,
                             const gchar *name)
{
  GKeyFile *comps;
  gchar    *group;
  GList    *layers;
  GList    *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  comps = load_comps (image);
  group = find_comp (comps, name);

  if (! group)
    {
      g_key_file_free (comps);
      return FALSE;
    }

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                               C_("undo-type", "Apply Layer Comp"));

  layers = gimp_image_get_layer_list (image);

  /*  layers which are newer than the comp stay as they are  */
  for (list = layers; list; list = g_list_next (list))
    {
      GimpItem  *item  = list->data;
      GimpLayer *layer = list->data;
      gchar      key[32];
      gchar     *value;
      gchar    **parts;

      g_snprintf (key, sizeof (key), "layer-%u", gimp_item_get_tattoo (item));
      value = g_key_file_get_string (comps, group, key, NULL);

      if (! value)
        continue;

      parts = g_strsplit (value, " ", 0);

      if (g_strv_length (parts) == 5)
        {
          gboolean      visible = atoi (parts[0]) != 0;
          gdouble       opacity = CLAMP (g_ascii_strtod (parts[1], NULL), 0.0, 1.0);
          GimpLayerMode mode    = atoi (parts[2]);
          gint          x       = atoi (parts[3]);
          gint          y       = atoi (parts[4]);

          if (visible != gimp_item_get_visible (item))
            gimp_item_set_visible (item, visible, TRUE);

          if (fabs (opacity - gimp_layer_get_opacity (layer)) > 1e-4)
            gimp_layer_set_opacity (layer, opacity, TRUE);

          if (mode != gimp_layer_get_mode (layer) &&
              g_enum_get_value (g_type_class_peek (GIMP_TYPE_LAYER_MODE), mode) &&
              (mode != GIMP_LAYER_MODE_PASS_THROUGH ||
               GIMP_IS_GROUP_LAYER (layer)))
            gimp_layer_set_mode (layer, mode, TRUE);

          /*  a group is where its layers are  */
          if (! GIMP_IS_GROUP_LAYER (layer) &&
              ! gimp_item_is_position_locked (item, NULL) &&
              (x != gimp_item_get_offset_x (item) ||
               y != gimp_item_get_offset_y (item)))
            gimp_item_translate (item,
                                 x - gimp_item_get_offset_x (item),
                                 y - gimp_item_get_offset_y (item), TRUE);
        }

      g_strfreev (parts);
      g_free (value);
    }

  gimp_image_undo_group_end (image);

  g_list_free (layers);
  g_free (group);
  g_key_file_free (comps);

  return TRUE;
}
