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

/* gimpimage-titles.c — Titles with a finished style.
 *
 * exports: see gimpimage-titles.h
 * used_by: see gimpimage-titles.h
 * rules:   see gimpimage-titles.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 */

#include "config.h"

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "operations/gimptitlestyle.h"

#include "text/gimpfont.h"
#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "gimp.h"
#include "gimpchannel.h"
#include "gimpcontainer.h"
#include "gimpcontext.h"
#include "gimpdatafactory.h"
#include "gimpdrawable-filters.h"
#include "gimpdrawablefilter.h"
#include "gimpdrawablefiltermask.h"
#include "gimpimage.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-titles.h"
#include "gimpimage-undo.h"
#include "gimpimage-undo-push.h"
#include "gimplayer.h"
#include "gimplist.h"

#include "gimp-intl.h"


/*  parts of the height of the image, like "Add a title" in Easy Mode  */
#define TITLE_SIZE 0.11


/*  private functions  */

static GimpDrawableFilter *
get_filter (GimpLayer *layer)
{
  GimpContainer *filters = gimp_drawable_get_filters (GIMP_DRAWABLE (layer));
  GList         *list;

  for (list = GIMP_LIST (filters)->queue->head; list; list = g_list_next (list))
    if (GIMP_IS_DRAWABLE_FILTER (list->data) &&
        ! gimp_drawable_filter_get_temporary (list->data))
      {
        GeglNode *node = gimp_drawable_filter_get_operation (list->data);

        if (node && ! g_strcmp0 (gegl_node_get_operation (node),
                                 "gimp:title-style"))
          return list->data;
      }

  return NULL;
}

static gdouble
get_font_size (GimpLayer *layer)
{
  GimpText *text = gimp_text_layer_get_text (GIMP_TEXT_LAYER (layer));
  gdouble   xres, yres;

  gimp_image_get_resolution (gimp_item_get_image (GIMP_ITEM (layer)),
                             &xres, &yres);

  return CLAMP (gimp_units_to_pixels (text->font_size, text->unit, yres),
                1.0, 8192.0);
}

/*  The names can end with the weight, "Bangers Regular"  */
static GimpFont *
get_font (GimpContext *context,
          const gchar *name)
{
  GimpContainer *fonts;
  GimpFont      *font;
  gchar         *longer;

  gimp_data_factory_data_wait (context->gimp->font_factory);

  fonts  = gimp_data_factory_get_container (context->gimp->font_factory);
  longer = g_strconcat (name, " Regular", NULL);
  font   = (GimpFont *) gimp_container_get_child_by_name (fonts, name);

  if (! font)
    font = (GimpFont *) gimp_container_get_child_by_name (fonts, longer);

  g_free (longer);

  return font ? font : gimp_context_get_font (context);
}

static GeglColor *
get_color (gint style)
{
  guint32    rgb   = gimp_title_style_get_info (style)->color;
  guchar     c[3]  = { rgb >> 16, (rgb >> 8) & 0xff, rgb & 0xff };
  GeglColor *color = gegl_color_new (NULL);

  gegl_color_set_pixel (color, babl_format ("R'G'B' u8"), c);

  return color;
}

static void
add_filter (GimpLayer   *layer,
            gint         style,
            const gchar *name)
{
  GimpImage               *image = gimp_item_get_image (GIMP_ITEM (layer));
  GimpDrawableFilter      *filter;
  GimpDrawableFilterMask  *mask;
  GeglNode                *node;

  node = gegl_node_new_child (NULL,
                              "operation", "gimp:title-style",
                              "style",     style,
                              "size",      get_font_size (layer),
                              NULL);

  filter = gimp_drawable_filter_new (GIMP_DRAWABLE (layer), name, node,
                                     "gimp-effects");
  g_object_unref (node);

  /*  what is selected in the photo does not matter for the text  */
  mask = gimp_drawable_filter_mask_new (image,
                                        gimp_image_get_width  (image),
                                        gimp_image_get_height (image));
  gimp_channel_clear (GIMP_CHANNEL (mask), NULL, FALSE);
  g_object_ref_sink (mask);
  g_object_set (filter, "mask", mask, NULL);
  g_object_unref (mask);

  if (gimp_item_is_attached (GIMP_ITEM (layer)))
    gimp_image_undo_push_filter_add (image, C_("undo-type", "Choose Title Style"),
                                     GIMP_DRAWABLE (layer), filter);

  /*  the light and the lines go beyond the layer  */
  gimp_drawable_filter_set_clip (filter, FALSE);
  gimp_drawable_filter_apply (filter, NULL);
  gimp_drawable_filter_commit (filter, TRUE, NULL, FALSE);
  gimp_drawable_filter_layer_mask_freeze (filter);

  g_object_unref (filter);
}


/*  public functions  */

gint
gimp_layer_get_title_style (GimpLayer *layer)
{
  GimpDrawableFilter *filter;
  gint                style = -1;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), -1);

  if (! gimp_item_is_text_layer (GIMP_ITEM (layer)))
    return -1;

  filter = get_filter (layer);
  if (filter)
    gegl_node_get (gimp_drawable_filter_get_operation (filter),
                   "style", &style,
                   NULL);

  return style;
}

void
gimp_layer_set_title_style (GimpLayer   *layer,
                            gint         style,
                            const gchar *name)
{
  GimpDrawableFilter *filter;
  GimpImage          *image;

  g_return_if_fail (GIMP_IS_LAYER (layer));
  g_return_if_fail (gimp_item_is_text_layer (GIMP_ITEM (layer)));
  g_return_if_fail (style < GIMP_TITLE_N_STYLES);

  image  = gimp_item_get_image (GIMP_ITEM (layer));
  filter = get_filter (layer);

  if (style < 0 && ! filter)
    return;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_TEXT,
                               C_("undo-type", "Choose Title Style"));

  if (filter)
    {
      gimp_image_undo_push_filter_remove (image,
                                          C_("undo-type", "Choose Title Style"),
                                          GIMP_DRAWABLE (layer), filter);
      gimp_drawable_filter_abort (filter);
    }

  if (style >= 0)
    {
      const GimpTitleStyleInfo *info  = gimp_title_style_get_info (style);
      GeglColor                *color = get_color (style);

      gimp_text_layer_set (GIMP_TEXT_LAYER (layer),
                           C_("undo-type", "Choose Title Style"),
                           "font",           get_font (gimp_get_user_context (image->gimp),
                                                       info->font),
                           "color",          color,
                           "letter-spacing", info->spacing * get_font_size (layer),
                           NULL);
      g_object_unref (color);

      add_filter (layer, style, name);
    }

  gimp_image_undo_group_end (image);
}

void
gimp_layer_sync_title_style (GimpLayer *layer)
{
  GimpDrawableFilter *filter;
  gdouble             size;
  gdouble             old_size;

  g_return_if_fail (GIMP_IS_LAYER (layer));

  filter = get_filter (layer);
  if (! filter)
    return;

  size = get_font_size (layer);

  gegl_node_get (gimp_drawable_filter_get_operation (filter),
                 "size", &old_size,
                 NULL);

  if (fabs (size - old_size) > 0.01)
    gegl_node_set (gimp_drawable_filter_get_operation (filter),
                   "size", size,
                   NULL);
}

GimpLayer *
gimp_image_add_title (GimpImage   *image,
                      GimpContext *context,
                      gint         style,
                      const gchar *name,
                      const gchar *string)
{
  /*  below the faces first  */
  static const gdouble      places[] = { 0.68, 0.06, 0.38 };
  const GimpTitleStyleInfo *info;
  GimpText                 *text;
  GimpLayer                *layer;
  GeglColor                *color;
  GList                    *list;
  gint                      width;
  gint                      height;
  gint                      box_width;
  gint                      box_height;
  gint                      x, y;
  gdouble                   size;
  gint                      index = 0;
  gint                      i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (style >= 0 && style < GIMP_TITLE_N_STYLES, NULL);

  info       = gimp_title_style_get_info (style);
  width      = gimp_image_get_width  (image);
  height     = gimp_image_get_height (image);
  size       = MIN (height * TITLE_SIZE, width * 0.12) * info->size;
  size       = CLAMP (RINT (size), 8.0, 8192.0);
  box_width  = MAX (1, RINT (width * 0.9));
  box_height = MAX (1, RINT (MAX (height * 0.26, size * 1.5)));
  x          = (width - box_width) / 2;
  y          = RINT (places[0] * height);

  for (i = 0; i < G_N_ELEMENTS (places); i++)
    {
      gint     top   = RINT (places[i] * height);
      gboolean taken = FALSE;

      for (list = gimp_image_get_layer_iter (image);
           list;
           list = g_list_next (list))
        if (gimp_item_is_text_layer (list->data)   &&
            gimp_item_get_visible (list->data)     &&
            gimp_item_get_offset_y (list->data) < top + box_height &&
            gimp_item_get_offset_y (list->data) +
            gimp_item_get_height (list->data) > top)
          taken = TRUE;

      if (! taken)
        {
          y = top;
          break;
        }
    }

  color = get_color (style);

  /*  the whole width, so that it stays in the middle while one types  */
  text = g_object_new (GIMP_TYPE_TEXT,
                       "text",           string,
                       "font",           get_font (context, info->font),
                       "font-size",      size,
                       "font-size-unit", gimp_unit_pixel (),
                       "color",          color,
                       "letter-spacing", info->spacing * size,
                       "justify",        GIMP_TEXT_JUSTIFY_CENTER,
                       "box-mode",       GIMP_TEXT_BOX_FIXED,
                       "box-unit",       gimp_unit_pixel (),
                       "box-width",      (gdouble) box_width,
                       "box-height",     (gdouble) box_height,
                       NULL);
  g_object_unref (color);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_TEXT,
                               C_("undo-type", "Add Title"));

  gimp_image_make_rgb (image);

  layer = gimp_text_layer_new (image, text);
  g_object_unref (text);

  if (layer)
    {
      gimp_item_set_offset (GIMP_ITEM (layer), x, y);

      /*  only the border is above it  */
      for (list = gimp_image_get_layer_iter (image);
           list && gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BORDER);
           list = g_list_next (list))
        index++;

      gimp_image_add_layer (image, layer, NULL, index, TRUE);
      add_filter (layer, style, name);
    }

  gimp_image_undo_group_end (image);

  return layer;
}
