/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimptextbox.c -- The box goes around the text, not the text into a box
 *
 * exports: see gimptextbox.h
 * used_by: app/tools/gimptexttool.c, app/tools/gimpmovetool-adjust.c,
 *          app/text/gimptextlayer.c, app/tests/test-text-box.c
 * rules:   see gimptextbox.h. The same rules as in Dafin, so that a text feels
 *          the same in both.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | text boxes | created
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

#include <math.h>
#include <stdlib.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <pango/pangocairo.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "text-types.h"

#include "core/gimpimage.h"

#include "gimptext.h"
#include "gimptextbox.h"
#include "gimptextlayer.h"
#include "gimptextlayout.h"


#define ROOM      2.0     /*  a rounded letter must not break the line  */
#define MAX_FONT  8192.0
#define TRIES     40


static gboolean
is_vertical (GimpText *text)
{
  switch (text->base_dir)
    {
    case GIMP_TEXT_DIRECTION_TTB_RTL:
    case GIMP_TEXT_DIRECTION_TTB_RTL_UPRIGHT:
    case GIMP_TEXT_DIRECTION_TTB_LTR:
    case GIMP_TEXT_DIRECTION_TTB_LTR_UPRIGHT:
      return TRUE;

    default:
      return FALSE;
    }
}

/*  the same as in gimp_text_layout_position()  */
static gdouble
get_border (GimpText *text)
{
  gdouble border = MAX (text->border, 0);

  if (text->outline != GIMP_TEXT_OUTLINE_NONE &&
      text->outline_direction != GIMP_TEXT_OUTLINE_DIRECTION_INNER)
    border += text->outline_width;

  return border;
}

static GimpTextLayout *
get_layout (GimpTextLayer *layer,
            GimpText      *text,
            gdouble        width)
{
  GimpText       *copy  = gimp_config_duplicate (GIMP_CONFIG (text));
  GimpImage      *image = gimp_item_get_image (GIMP_ITEM (layer));
  GimpTextLayout *layout;
  gdouble         xres, yres;

  gimp_image_get_resolution (image, &xres, &yres);

  if (width > 0 && ! is_vertical (text))
    g_object_set (copy,
                  "box-mode",   GIMP_TEXT_BOX_FIXED,
                  "box-unit",   gimp_unit_pixel (),
                  "box-width",  width,
                  "box-height", 1.0,
                  NULL);
  else
    g_object_set (copy, "box-mode", GIMP_TEXT_BOX_DYNAMIC, NULL);

  layout = gimp_text_layout_new (copy, image, xres, yres, NULL);

  g_object_unref (copy);

  return layout;
}

static void
get_extents (GimpTextLayer  *layer,
             GimpTextLayout *layout,
             gdouble        *width,
             gdouble        *height)
{
  PangoRectangle ink;
  PangoRectangle logical;
  gdouble        xres, yres;

  gimp_image_get_resolution (gimp_item_get_image (GIMP_ITEM (layer)),
                             &xres, &yres);
  pango_layout_get_pixel_extents (gimp_text_layout_get_pango_layout (layout),
                                  &ink, &logical);

  *width  = (MAX (ink.x + ink.width, logical.x + logical.width) -
             MIN (ink.x, logical.x)) * xres / yres;
  *height = (MAX (ink.y + ink.height, logical.y + logical.height) -
             MIN (ink.y, logical.y));
}

void
gimp_text_box_measure (GimpTextLayer *layer,
                       GimpText      *text,
                       gdouble        width,
                       GimpTextSize  *size)
{
  GimpTextLayout *layout;
  gdouble         border;
  gdouble         w, h;

  g_return_if_fail (GIMP_IS_TEXT_LAYER (layer));
  g_return_if_fail (GIMP_IS_TEXT (text));
  g_return_if_fail (size != NULL);

  border = get_border (text);
  layout = get_layout (layer, text, width);

  get_extents (layer, layout, &w, &h);

  size->width   = MAX (1, ceil (w + 2 * border));
  size->height  = MAX (1, ceil (h + 2 * border));
  size->lines   = pango_layout_get_line_count (gimp_text_layout_get_pango_layout (layout));
  size->wrapped = pango_layout_is_wrapped (gimp_text_layout_get_pango_layout (layout));

  g_object_unref (layout);
}

/*  A word is not taken apart by dragging a side  */
static gdouble
get_longest_word (GimpTextLayer *layer,
                  GimpText      *text)
{
  GimpTextLayout *layout = get_layout (layer, text, 1.0);
  PangoLayout    *pango  = gimp_text_layout_get_pango_layout (layout);
  gdouble         w, h;

  pango_layout_set_wrap (pango, PANGO_WRAP_WORD);
  pango_layout_set_width (pango, 1);
  pango_layout_set_justify (pango, FALSE);
  get_extents (layer, layout, &w, &h);

  g_object_unref (layout);

  return ceil (w + 2 * get_border (text)) + ROOM;
}

gdouble
gimp_text_box_get_width (GimpTextLayer *layer,
                         GimpText      *text)
{
  gdouble xres, yres;

  g_return_val_if_fail (GIMP_IS_TEXT_LAYER (layer), 0.0);
  g_return_val_if_fail (GIMP_IS_TEXT (text), 0.0);

  if (text->box_mode != GIMP_TEXT_BOX_FIXED || is_vertical (text))
    return 0.0;

  gimp_image_get_resolution (gimp_item_get_image (GIMP_ITEM (layer)),
                             &xres, &yres);

  return gimp_units_to_pixels (text->box_width, text->box_unit, xres);
}

static void
set_box (GimpText *text,
         gdouble   width,
         gdouble   height)
{
  g_object_set (text,
                "box-mode",   GIMP_TEXT_BOX_FIXED,
                "box-unit",   gimp_unit_pixel (),
                "box-width",  width,
                "box-height", height,
                NULL);
}

void
gimp_text_box_fit (GimpTextLayer *layer,
                   GimpText      *text,
                   gdouble        width)
{
  GimpTextSize size;

  g_return_if_fail (GIMP_IS_TEXT_LAYER (layer));
  g_return_if_fail (GIMP_IS_TEXT (text));

  if (width > 0 && ! is_vertical (text))
    {
      gimp_text_box_measure (layer, text, width, &size);

      if (size.wrapped)
        {
          /*  one letter can be wider than all that  */
          set_box (text, MAX (width, size.width), size.height);
          return;
        }
    }

  if (text->box_mode != GIMP_TEXT_BOX_DYNAMIC)
    g_object_set (text, "box-mode", GIMP_TEXT_BOX_DYNAMIC, NULL);
}

static gdouble
get_box_height (GimpTextLayer *layer,
                GimpText      *text)
{
  gdouble xres, yres;

  gimp_image_get_resolution (gimp_item_get_image (GIMP_ITEM (layer)),
                             &xres, &yres);

  return gimp_units_to_pixels (text->box_height, text->box_unit, yres);
}

gboolean
gimp_text_box_hugs (GimpTextLayer *layer,
                    GimpText      *text)
{
  GimpTextSize size;
  gdouble      width;

  g_return_val_if_fail (GIMP_IS_TEXT_LAYER (layer), FALSE);
  g_return_val_if_fail (GIMP_IS_TEXT (text), FALSE);

  width = gimp_text_box_get_width (layer, text);

  if (width <= 0)
    return FALSE;

  gimp_text_box_measure (layer, text, width, &size);

  return fabs (get_box_height (layer, text) - size.height) < 1.5;
}

void
gimp_text_box_keep (GimpTextLayer *layer,
                    GimpText      *text,
                    gboolean       hugs)
{
  GimpTextSize size;
  gdouble      width;
  gdouble      height;

  g_return_if_fail (GIMP_IS_TEXT_LAYER (layer));
  g_return_if_fail (GIMP_IS_TEXT (text));

  width = gimp_text_box_get_width (layer, text);

  if (width <= 0)
    return;

  height = get_box_height (layer, text);
  gimp_text_box_measure (layer, text, width, &size);

  if (size.height > height + 0.5 || (hugs && size.height < height - 0.5))
    set_box (text, width, size.height);
}

void
gimp_text_box_wrap (GimpTextLayer *layer,
                    GimpText      *text,
                    gdouble        width)
{
  GimpTextSize size;

  g_return_if_fail (GIMP_IS_TEXT_LAYER (layer));
  g_return_if_fail (GIMP_IS_TEXT (text));

  if (is_vertical (text))
    return;

  width = MAX (floor (width), get_longest_word (layer, text));

  gimp_text_box_measure (layer, text, width, &size);

  /*  no empty space next to the longest line  */
  if (size.wrapped && text->justify != GIMP_TEXT_JUSTIFY_FILL &&
      size.width + ROOM < width)
    {
      GimpTextSize hugged;

      gimp_text_box_measure (layer, text, size.width + ROOM, &hugged);

      if (hugged.lines == size.lines)
        {
          width = size.width + ROOM;
          size  = hugged;
        }
    }

  if (size.wrapped)
    set_box (text, width, size.height);
  else
    g_object_set (text, "box-mode", GIMP_TEXT_BOX_DYNAMIC, NULL);
}

/*  Some letters or words have a size of their own  */
static gboolean
scale_match (const GMatchInfo *match,
             GString          *result,
             gpointer          data)
{
  gdouble  factor = *(gdouble *) data;
  gchar   *name   = g_match_info_fetch (match, 1);
  gchar   *value  = g_match_info_fetch (match, 2);

  g_string_append_printf (result, "%s=\"%d\"",
                          name, (gint) RINT (atoi (value) * factor));

  g_free (name);
  g_free (value);

  return FALSE;
}

static gchar *
scale_markup (const gchar *markup,
              gdouble      factor)
{
  static GRegex *regex = NULL;

  if (! regex)
    regex = g_regex_new ("\\b(size|font_size|letter_spacing|rise)=\"(-?[0-9]+)\"",
                         0, 0, NULL);

  return g_regex_replace_eval (regex, markup, -1, 0, 0,
                               scale_match, &factor, NULL);
}

void
gimp_text_box_scale (GimpTextLayer *layer,
                     GimpText      *text,
                     GimpText      *before,
                     gdouble        factor)
{
  GimpTextSize start;
  GimpTextSize size;
  gdouble      width;
  gint         i;

  g_return_if_fail (GIMP_IS_TEXT_LAYER (layer));
  g_return_if_fail (GIMP_IS_TEXT (text));
  g_return_if_fail (GIMP_IS_TEXT (before));

  factor = CLAMP (before->font_size * factor, 1.0, MAX_FONT) /
           MAX (before->font_size, 0.01);

  g_object_set (text,
                "font-size",      before->font_size      * factor,
                "letter-spacing", before->letter_spacing * factor,
                "line-spacing",   before->line_spacing   * factor,
                "indent",         before->indent         * factor,
                "outline-width",  before->outline_width  * factor,
                "box-width",      before->box_width      * factor,
                "box-height",     before->box_height     * factor,
                NULL);

  if (before->markup)
    {
      gchar *markup = scale_markup (before->markup, factor);

      if (markup)
        g_object_set (text, "markup", markup, NULL);
      g_free (markup);
    }

  width = gimp_text_box_get_width (layer, before);

  if (width <= 0)
    return;

  gimp_text_box_measure (layer, before, width, &start);

  width = MAX (1.0, width * factor);

  /*  letters are not exactly twice as wide when they are twice as large, and
   *  one word must not jump from line to line while one drags
   */
  for (i = 0; i < TRIES; i++)
    {
      gimp_text_box_measure (layer, text, width, &size);

      if (size.lines == start.lines)
        break;

      width *= size.lines > start.lines ? 1.01 : 0.993;
    }

  set_box (text, RINT (width), size.height);
}

gdouble
gimp_text_box_get_limit (GimpImage *image,
                         gdouble    x,
                         gdouble    width,
                         gdouble    anchor)
{
  gdouble page;
  gdouble margin;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), width);

  page   = gimp_image_get_width (image);
  margin = (anchor >= 1.0 ? page - x - width :
            anchor >  0.0 ? 0.05 * page      : x);

  return MAX (width, CLAMP (page - 2.0 * margin, 0.5 * page, 0.95 * page));
}

gdouble
gimp_text_box_get_x (GimpImage *image,
                     gdouble    x,
                     gdouble    width,
                     gdouble    new_width,
                     gdouble    anchor)
{
  gdouble page;
  gdouble new_x;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), x);

  page  = gimp_image_get_width (image);
  new_x = x + anchor * (width - new_width);

  /*  what was on the page stays on it, if there is room  */
  if (x >= -0.5 && x + width <= page + 0.5 && new_width <= page &&
      (new_x < 0 || new_x + new_width > page))
    {
      gdouble margin = MIN (0.02 * page, (page - new_width) / 2.0);

      new_x = CLAMP (new_x, margin, page - new_width - margin);
    }

  return new_x;
}
