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
#include <json-glib/json-glib.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "operations/gimptitlestyle.h"

#include "text/gimpfont.h"
#include "text/gimptext.h"
#include "text/gimptextbox.h"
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
#include "gimpimage-faces.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-titles.h"
#include "gimpimage-undo.h"
#include "gimpimage-undo-push.h"
#include "gimplayer.h"
#include "gimppickable.h"
#include "gimpprojection.h"
#include "gimplist.h"

#include "gimp-intl.h"


/*  parts of the height of the image, like "Add a title" in Easy Mode  */
#define TITLE_SIZE 0.11

/*  a parasite that plug-ins/python/local-ai writes  */
#define PLACE_PARASITE "gimpcraft-text"


/*  The one in the photo knows best what it is about  */
static const GimpNamesInfo names[GIMP_NAMES_N_KINDS] =
{
  { { N_("Ana & Paul"), N_("12 . 06 . 2027") },
    { "Kaushan Script", "Montserrat Medium" },
    { 0.125, 0.036 }, { 0.0, 0.16 } },
  { { N_("Just Married"), N_("ANA & PAUL") },
    { "Kaushan Script", "Montserrat Medium" },
    { 0.125, 0.036 }, { 0.0, 0.30 } },
  { { N_("SAVE THE DATE"), N_("Ana & Paul, 12 June 2027") },
    { "Noto Serif Display SemiBold", "Kaushan Script" },
    { 0.095, 0.060 }, { 0.06, 0.0 } },
  { { N_("Thank you"), N_("for sharing our day with us") },
    { "Kaushan Script", "EB Garamond Medium" },
    { 0.135, 0.052 }, { 0.0, 0.02 } },
  { { N_("BEST FRIENDS"), N_("SINCE 2014") },
    { "Inter Display Black", "Montserrat Medium" },
    { 0.098, 0.034 }, { -0.02, 0.36 } },
  { { N_("My best friend"), N_("MAX, 3 YEARS OLD") },
    { "Caveat Brush", "Montserrat Medium" },
    { 0.145, 0.034 }, { 0.0, 0.2 } },
  { { N_("CATCH OF THE DAY"), N_("12 kg, 14 August 2027") },
    { "Bebas Neue", "Montserrat Medium" },
    { 0.125, 0.040 }, { 0.05, 0.06 } },
  { { N_("Happy birthday"), N_("MARIA, 30") },
    { "Shrikhand", "Montserrat Medium" },
    { 0.105, 0.038 }, { 0.0, 0.26 } },
  { { N_("Our family"), N_("SUMMER 2027") },
    { "Noto Serif Display Light", "Montserrat Medium" },
    { 0.145, 0.032 }, { 0.0, 0.34 } },
  { { N_("Hello, world"), N_("Luca, 3.2 kg, 12 June 2027") },
    { "Kaushan Script", "EB Garamond Medium" },
    { 0.130, 0.050 }, { 0.0, 0.03 } },
  { { N_("Greetings from Lisbon"), N_("MAY 2027") },
    { "Noto Serif Display SemiBold Italic", "Montserrat Medium" },
    { 0.080, 0.034 }, { 0.0, 0.34 } },
  { { N_("WE DID IT!"), N_("CLASS OF 2027") },
    { "Inter Display Black", "Montserrat Medium" },
    { 0.118, 0.038 }, { -0.02, 0.3 } }
};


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
                              "moment",    (gdouble) gimp_title_style_get_info (style)->moment,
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

gboolean
gimp_layer_get_title_moment (GimpLayer *layer,
                             gdouble   *moment)
{
  gint style = gimp_layer_get_title_style (layer);

  if (style < 0 || gimp_title_style_get_info (style)->moment <= 0.0f)
    return FALSE;

  if (moment)
    gegl_node_get (gimp_drawable_filter_get_operation (get_filter (layer)),
                   "moment", moment,
                   NULL);

  return TRUE;
}

void
gimp_layer_set_title_moment (GimpLayer *layer,
                             gdouble    moment,
                             gboolean   push_undo)
{
  GimpDrawableFilter *filter;

  g_return_if_fail (GIMP_IS_LAYER (layer));

  if (! gimp_layer_get_title_moment (layer, NULL))
    return;

  filter = get_filter (layer);

  if (push_undo)
    gimp_image_undo_push_filter_modified (gimp_item_get_image (GIMP_ITEM (layer)),
                                          C_("undo-type", "Choose the Moment"),
                                          GIMP_DRAWABLE (layer), filter);

  gegl_node_set (gimp_drawable_filter_get_operation (filter),
                 "moment", CLAMP (moment, 0.0, 1.0),
                 NULL);
  gimp_drawable_filter_apply (filter, NULL);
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

gboolean
gimp_layer_get_text_place (GimpLayer *layer,
                           gdouble   *max_width,
                           gdouble   *font_size,
                           gdouble   *anchor)
{
  const GimpParasite *parasite;
  const gchar        *data;
  guint32             size;
  JsonParser         *parser;
  gboolean            found = FALSE;

  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  parasite = gimp_item_parasite_find (GIMP_ITEM (layer), PLACE_PARASITE);
  if (! parasite)
    return FALSE;

  data   = gimp_parasite_get_data (parasite, &size);
  parser = json_parser_new ();

  if (json_parser_load_from_data (parser, data, size, NULL) &&
      json_parser_get_root (parser)                         &&
      JSON_NODE_HOLDS_OBJECT (json_parser_get_root (parser)))
    {
      JsonObject  *object = json_node_get_object (json_parser_get_root (parser));
      gdouble      page   = json_object_get_double_member_with_default (object, "page", 0);
      const gchar *align  = json_object_get_string_member_with_default (object, "align", "left");

      if (page > 0)
        {
          /*  somebody may have scaled the image  */
          gdouble scale = (gimp_image_get_width (gimp_item_get_image (GIMP_ITEM (layer))) /
                           page);

          *max_width = scale * json_object_get_double_member_with_default (object, "limit", 0);
          *font_size = scale * json_object_get_double_member_with_default (object, "size", 0);
          *anchor    = (! g_strcmp0 (align, "center") ? 0.5 :
                        ! g_strcmp0 (align, "right")  ? 1.0 : 0.0);

          found = *max_width > 0 && *font_size > 0;
        }
    }

  g_object_unref (parser);

  return found;
}

void
gimp_layer_keep_text_place (GimpLayer *layer,
                            gint       old_width)
{
  gdouble max_width;
  gdouble font_size;
  gdouble anchor;
  gint    new_width;

  g_return_if_fail (GIMP_IS_LAYER (layer));

  new_width = gimp_item_get_width (GIMP_ITEM (layer));

  if (new_width != old_width &&
      gimp_layer_get_text_place (layer, &max_width, &font_size, &anchor))
    gimp_item_translate (GIMP_ITEM (layer),
                         (gint) (old_width * anchor) - (gint) (new_width * anchor),
                         0, FALSE);
}

const GimpNamesInfo *
gimp_names_get_info (GimpNames kind)
{
  return &names[CLAMP (kind, 0, GIMP_NAMES_N_KINDS - 1)];
}

/*  The box goes around the words, in the middle of @width  */
static void
hug_words (GimpLayer *layer,
           gint       x,
           gint       width)
{
  GimpItem *item = GIMP_ITEM (layer);
  gint      y;

  gimp_text_box_fit (GIMP_TEXT_LAYER (layer),
                     gimp_text_layer_get_text (GIMP_TEXT_LAYER (layer)), width);

  gimp_item_get_offset (item, NULL, &y);
  gimp_item_set_offset (item, x + (width - gimp_item_get_width (item)) / 2, y);
}

GimpLayer *
gimp_image_add_names (GimpImage   *image,
                      GimpContext *context,
                      GimpNames    kind)
{
  GimpLayer *layers[2] = { NULL, NULL };
  GeglColor *color;
  GList     *list;
  gint       heights[2];
  gint       width, height;
  gint       box_width;
  gint       total;
  gint       margin;
  gint       top, bottom;       /*  of all faces  */
  gint       y;
  gint       n_faces;
  gint       index = 0;
  gint       i, j;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (kind < GIMP_NAMES_N_KINDS, NULL);

  width     = gimp_image_get_width  (image);
  height    = gimp_image_get_height (image);
  box_width = MAX (1, RINT (width * 0.94));
  margin    = RINT (height * 0.045);
  top       = height;
  bottom    = 0;
  n_faces   = gimp_image_get_n_faces (image);

  for (i = 0; i < n_faces; i++)
    {
      const GimpFace *face = gimp_image_get_face (image, i);
      gint            y1   = height;
      gint            y2   = 0;

      for (j = 0; j < GIMP_FACE_N_POINTS; j++)
        {
          y1 = MIN (y1, (gint) face->points[j][1]);
          y2 = MAX (y2, (gint) face->points[j][1]);
        }

      /*  and the hair  */
      top    = MIN (top, y1 - (y2 - y1) * 4 / 10);
      bottom = MAX (bottom, y2);
    }

  for (i = 0; i < 2; i++)
    heights[i] = RINT (names[kind].size[i] * MIN (width, height) * 1.42);

  total = heights[0] + heights[1];
  y     = height - margin - total;

  if (y < bottom && top - total > margin)
    y = margin;

  /*  the other end, if there is a text already  */
  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_item_is_text_layer (list->data) &&
        gimp_item_get_visible (list->data)   &&
        gimp_item_get_offset_y (list->data) < y + total &&
        gimp_item_get_offset_y (list->data) +
        gimp_item_get_height (list->data) > y)
      {
        y = (y == margin) ? height - margin - total : margin;
        break;
      }

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_TEXT,
                               C_("undo-type", "Add Names"));

  gimp_image_make_rgb (image);

  for (list = gimp_image_get_layer_iter (image);
       list && gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BORDER);
       list = g_list_next (list))
    index++;

  color = gegl_color_new ("white");

  /*  the large one last, so that it is the one that is chosen  */
  for (i = 1; i >= 0; i--)
    {
      gdouble   size = CLAMP (RINT (names[kind].size[i] * MIN (width, height)),
                              6.0, 8192.0);
      GimpText *text;

      text = g_object_new (GIMP_TYPE_TEXT,
                           "text",           gettext (names[kind].text[i]),
                           "font",           get_font (context, names[kind].font[i]),
                           "font-size",      size,
                           "font-size-unit", gimp_unit_pixel (),
                           "color",          color,
                           "letter-spacing", names[kind].spacing[i] * size,
                           "justify",        GIMP_TEXT_JUSTIFY_CENTER,
                           "box-mode",       GIMP_TEXT_BOX_FIXED,
                           "box-unit",       gimp_unit_pixel (),
                           "box-width",      (gdouble) box_width,
                           "box-height",     (gdouble) heights[i],
                           NULL);

      layers[i] = gimp_text_layer_new (image, text);
      g_object_unref (text);

      if (layers[i])
        {
          gimp_item_set_offset (GIMP_ITEM (layers[i]),
                                (width - box_width) / 2,
                                i == 0 ? y : y + heights[0]);
          hug_words (layers[i], (width - box_width) / 2, box_width);
          gimp_image_add_layer (image, layers[i], NULL, index, TRUE);
          add_filter (layers[i], GIMP_TITLE_STYLE_CLEAN,
                      g_dpgettext2 (NULL, "title-style", "Clean"));
        }
    }

  g_object_unref (color);

  gimp_image_undo_group_end (image);

  return layers[0];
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
      hug_words (layer, x, box_width);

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

/*  Whether the picture is dark there  */
static gboolean
is_dark_at (GimpImage *image,
            gint       x,
            gint       y,
            gint       width,
            gint       height)
{
  GimpPickable *pickable = GIMP_PICKABLE (gimp_image_get_projection (image));
  gdouble       pixel[4];

  gimp_pickable_flush (pickable);
  gimp_pickable_get_pixel_average (pickable,
                                   GEGL_RECTANGLE (x, y, width, height),
                                   babl_format ("R'G'B'A double"), pixel);

  return (pixel[3] > 0.5 &&
          0.3 * pixel[0] + 0.59 * pixel[1] + 0.11 * pixel[2] < 0.5);
}

GimpLayer *
gimp_image_add_plain_text (GimpImage     *image,
                           GimpContext   *context,
                           GimpPlainText  kind,
                           const gchar   *string)
{
  static const struct
  {
    const gchar *font;
    gdouble      size;     /*  part of the mean of both sides  */
    gdouble      place;    /*  part of the height              */
  }
  kinds[] =
  {
    { "Montserrat Bold",   0.085, 0.42 },
    { "Montserrat Medium", 0.045, 0.55 },
    { "Montserrat Medium", 0.026, 0.63 }
  };

  GimpText  *text;
  GimpLayer *layer;
  GeglColor *color;
  GList     *list;
  gint       width;
  gint       height;
  gint       box_width;
  gint       box_height;
  gint       x, y;
  gint       index;
  gdouble    size;
  gboolean   taken = TRUE;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (kind < G_N_ELEMENTS (kinds), NULL);

  width      = gimp_image_get_width  (image);
  height     = gimp_image_get_height (image);
  size       = kinds[kind].size * sqrt ((gdouble) width * height);
  size       = CLAMP (RINT (MIN (size, width * 0.12)), 6.0, 8192.0);
  box_width  = MAX (1, RINT (width * 0.8));
  box_height = MAX (1, RINT (size * 1.4));
  x          = (width - box_width) / 2;
  y          = RINT (kinds[kind].place * height);

  /*  below the others, until the page ends  */
  while (taken && y + 2 * box_height < height)
    {
      taken = FALSE;

      for (list = gimp_image_get_layer_iter (image); list; list = list->next)
        if (gimp_item_is_text_layer (list->data)                 &&
            gimp_item_get_visible (list->data)                   &&
            gimp_item_get_offset_y (list->data) < y + box_height &&
            gimp_item_get_offset_y (list->data) +
            gimp_item_get_height (list->data) > y)
          {
            taken = TRUE;
            y     = (gimp_item_get_offset_y (list->data) +
                     gimp_item_get_height (list->data) + 1);
          }
    }

  y = CLAMP (y, 0, MAX (0, height - box_height));

  color = gegl_color_new ("white");

  if (! is_dark_at (image, x, y, box_width, MIN (box_height, height - y)))
    {
      static const guchar ink[3] = { 0x1a, 0x1b, 0x26 };

      gegl_color_set_pixel (color, babl_format ("R'G'B' u8"), ink);
    }

  text = g_object_new (GIMP_TYPE_TEXT,
                       "text",           string,
                       "font",           get_font (context, kinds[kind].font),
                       "font-size",      size,
                       "font-size-unit", gimp_unit_pixel (),
                       "color",          color,
                       "justify",        GIMP_TEXT_JUSTIFY_CENTER,
                       "box-mode",       GIMP_TEXT_BOX_FIXED,
                       "box-unit",       gimp_unit_pixel (),
                       "box-width",      (gdouble) box_width,
                       "box-height",     (gdouble) box_height,
                       NULL);
  g_object_unref (color);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_TEXT,
                               C_("undo-type", "Add Text"));
  gimp_image_make_rgb (image);

  layer = gimp_text_layer_new (image, text);
  g_object_unref (text);

  if (layer)
    {
      gimp_item_set_offset (GIMP_ITEM (layer), x, y);
      hug_words (layer, x, box_width);
      index = gimp_image_get_index_above_effects (image);
      gimp_image_add_layer (image, layer, NULL, MAX (index, 0), TRUE);
    }

  gimp_image_undo_group_end (image);

  return layer;
}
