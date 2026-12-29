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

/* gimpimage-blend.c — Two colors that lie softly over the photo.
 *
 * exports: see gimpimage-blend.h
 * used_by: see gimpimage-blend.h
 * rules:   see gimpimage-blend.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-28 | easy mode | created
 */

#include "config.h"

#include <stdio.h>
#include <string.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimpdrawable.h"
#include "gimpimage.h"
#include "gimpimage-blend.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimpitemundo.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimplayerpropundo.h"

#include "gimp-intl.h"


#define BLEND_PARASITE "gimpcraft-blend"
#define FIRST_AMOUNT   0.7


/*  private functions  */

static void
draw_blend (GimpLayer      *layer,
            guint32         from,
            guint32         to,
            GimpBlendPlace  place)
{
  GeglBuffer *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  const Babl *format = babl_format ("R'G'B'A float");
  gint        width  = gegl_buffer_get_width  (buffer);
  gint        height = gegl_buffer_get_height (buffer);
  gfloat     *row    = g_new (gfloat, (gsize) width * 4);
  gfloat      colors[2][3];
  guint32     noise  = 12345;
  gint        x, y, c;

  for (c = 0; c < 3; c++)
    {
      colors[0][c] = ((from >> (16 - 8 * c)) & 0xff) / 255.0f;
      colors[1][c] = ((to   >> (16 - 8 * c)) & 0xff) / 255.0f;
    }

  for (y = 0; y < height; y++)
    {
      gfloat *p = row;

      for (x = 0; x < width; x++, p += 4)
        {
          gfloat u = (x + 0.5f) / width;
          gfloat v = (y + 0.5f) / height;
          gfloat t = 0.0f;
          gfloat d;

          switch (place)
            {
            case GIMP_BLEND_TOP:    t = v;                break;
            case GIMP_BLEND_BOTTOM: t = 1.0f - v;         break;
            case GIMP_BLEND_LEFT:   t = u;                break;
            case GIMP_BLEND_RIGHT:  t = 1.0f - u;         break;
            default:                t = 0.5f * (u + v);   break;
            }

          p[3] = 1.0f;

          if (place != GIMP_BLEND_ALL)
            {
              /*  soft at both ends, and gone in the middle of the photo  */
              t    = MIN (1.0f, t / 0.68f);
              p[3] = 1.0f - t * t * (3.0f - 2.0f * t);
            }

          t = t * t * (3.0f - 2.0f * t);

          /*  without a little noise one would see stripes  */
          noise = noise * 1664525u + 1013904223u;
          d     = ((noise >> 16) / 65535.0f - 0.5f) / 170.0f;

          for (c = 0; c < 3; c++)
            p[c] = CLAMP (colors[0][c] + (colors[1][c] - colors[0][c]) * t + d,
                          0.0f, 1.0f);
          if (p[3] < 1.0f)
            p[3] = CLAMP (p[3] + d, 0.0f, 1.0f);
        }

      gegl_buffer_set (buffer, GEGL_RECTANGLE (0, y, width, 1), 0,
                       format, row, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (row);
}


/*  On white paper or black, light changes nothing  */
static gboolean
is_empty_page (GimpImage *image)
{
  GimpLayer *photo = gimp_image_get_photo (image);
  gfloat     pixels[24 * 24 * 4];
  gfloat     least = 1.0f;
  gfloat     most  = 0.0f;
  gint       i;

  if (! photo)
    return TRUE;

  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (photo)),
                   GEGL_RECTANGLE (0, 0, 24, 24),
                   MIN (24.0 / gimp_item_get_width  (GIMP_ITEM (photo)),
                        24.0 / gimp_item_get_height (GIMP_ITEM (photo))),
                   babl_format ("R'G'B'A float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  for (i = 0; i < 24 * 24 * 4; i++)
    {
      gfloat v = pixels[i - i % 4 + 3] < 0.05f ? 0.0f : pixels[i];

      if (i % 4 == 3)
        continue;

      least = MIN (least, v);
      most  = MAX (most,  v);
    }

  return most - least < 0.03f;
}


/*  public functions  */

void
gimp_image_set_blend (GimpImage      *image,
                      guint32         from,
                      guint32         to,
                      GimpBlendPlace  place)
{
  GimpLayer    *old;
  GimpLayer    *layer;
  GimpParasite *parasite;
  gdouble       amount = FIRST_AMOUNT;
  gboolean      paper;
  gchar        *text;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (place < GIMP_BLEND_N_PLACES);

  old = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BLEND);
  paper = is_empty_page (image);

  if (old)
    amount = gimp_layer_get_opacity (old);
  else if (paper)
    amount = 1.0;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Blend of Colors"));

  gimp_image_make_rgb (image);

  if (old)
    gimp_image_remove_layer (image, old, TRUE, NULL);

  layer = gimp_layer_new (image,
                          gimp_image_get_width  (image),
                          gimp_image_get_height (image),
                          gimp_image_get_layer_format (image, TRUE),
                          _("Blend of colors"),
                          amount,
                          /*  as light the photo keeps its shadows  */
                          place == GIMP_BLEND_ALL && ! paper ?
                          GIMP_LAYER_MODE_SOFTLIGHT : GIMP_LAYER_MODE_NORMAL);
  draw_blend (layer, from, to, place);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_BLEND);

  text     = g_strdup_printf ("%06x %06x %d", from & 0xffffff, to & 0xffffff, place);
  parasite = gimp_parasite_new (BLEND_PARASITE, GIMP_PARASITE_PERSISTENT,
                                strlen (text) + 1, text);
  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, FALSE);
  gimp_parasite_free (parasite);
  g_free (text);

  gimp_image_add_layer (image, layer, NULL,
                        gimp_image_get_index_above_photos (image), TRUE);

  gimp_image_undo_group_end (image);
}

gboolean
gimp_image_get_blend (GimpImage      *image,
                      guint32        *from,
                      guint32        *to,
                      GimpBlendPlace *place,
                      gdouble        *amount)
{
  GimpLayer          *layer;
  const GimpParasite *parasite;
  gchar              *text;
  guint32             size;
  guint               a = 0, b = 0;
  gint                p = 0;
  gboolean            valid;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BLEND);
  if (! layer)
    return FALSE;

  parasite = gimp_item_parasite_find (GIMP_ITEM (layer), BLEND_PARASITE);
  if (! parasite)
    return FALSE;

  text  = (gchar *) gimp_parasite_get_data (parasite, &size);
  text  = g_strndup (text, size);
  valid = (sscanf (text, "%x %x %d", &a, &b, &p) == 3 &&
           p >= 0 && p < GIMP_BLEND_N_PLACES);
  g_free (text);

  if (! valid)
    return FALSE;

  if (from)   *from   = a;
  if (to)     *to     = b;
  if (place)  *place  = p;
  if (amount) *amount = gimp_layer_get_opacity (layer);

  return TRUE;
}

void
gimp_image_set_blend_amount (GimpImage *image,
                             gdouble    amount)
{
  GimpLayer *layer;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BLEND);

  if (layer)
    {
      GimpUndo *undo = gimp_image_undo_can_compress (image, GIMP_TYPE_LAYER_PROP_UNDO,
                                                     GIMP_UNDO_LAYER_OPACITY);

      /*  dragging the slider is one step  */
      gimp_layer_set_opacity (layer, CLAMP (amount, 0.0, 1.0),
                              ! (undo && GIMP_ITEM_UNDO (undo)->item ==
                                         GIMP_ITEM (layer)));
    }
}

void
gimp_image_remove_blend (GimpImage *image)
{
  GimpLayer *layer;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BLEND);

  if (layer)
    gimp_image_remove_layer (image, layer, TRUE, NULL);
}
