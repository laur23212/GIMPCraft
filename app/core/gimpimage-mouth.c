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

/* gimpimage-mouth.c — Puts the picture of a mouth on a person or an animal.
 *
 * exports: gimp_mouths_get(), gimp_mouth_load(), gimp_image_put_mouth(),
 *          gimp_layer_is_mouth()
 * used_by: app/display/gimpmouthbox.c
 * rules:   see gimpimage-mouth.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | instant mouths | created
 */

#include "config.h"

#include <math.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-babl.h"

#include "gimp.h"
#include "gimpcontext.h"
#include "gimpdrawable.h"
#include "gimpfacefinder.h"
#include "gimpimage.h"
#include "gimpimage-faces.h"
#include "gimpimage-mouth.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimpitem.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimpselection.h"
#include "gimpchannel.h"

#include "text/gimptextlayer.h"

#include "path/gimpvectorlayer.h"

#include "gimp-intl.h"


#define MOUTH_PARASITE "gimpcraft-mouth"
#define LARGER         1.25    /*  than the own mouth, which has to be covered  */
#define MIN_ANGLE      2.0     /*  degrees                                      */

#define LEFT_CORNER    61      /*  points of the face                           */
#define RIGHT_CORNER   291


/*  @line is written by data/mouths/make-mouths.py  */
static const GimpMouth mouths[] =
{
  { "smile",  N_("White smile"), 0.302 },
  { "grin",   N_("Big grin"),    0.312 },
  { "laugh",  N_("Laughing"),    0.364 },
  { "tongue", N_("Tongue out"),  0.233 },
  { "gap",    N_("Gap between the teeth"), 0.269 },
  { "gold",   N_("Gold tooth"),  0.329 },
  { "kiss",   N_("Kiss"),        0.520 },
  { "smirk",  N_("Smirk"),       0.237 }
};

/*  in pixels of the image  */
typedef struct
{
  gdouble x, y;      /*  the middle between the corners  */
  gdouble width;     /*  from one corner to the other    */
  gdouble angle;     /*  degrees                         */
} Place;


/*  private functions  */

/*  The layer the mouth goes on: a cut out animal on a poster is not at the bottom  */
static GimpLayer *
get_photo (GimpImage *image)
{
  GList *selected = gimp_image_get_selected_layers (image);

  if (selected && ! selected->next                        &&
      ! gimp_viewable_get_children (selected->data)       &&
      ! gimp_item_is_text_layer (selected->data)          &&
      ! gimp_item_is_vector_layer (selected->data)        &&
      ! gimp_layer_is_mouth (selected->data)              &&
      ! gimp_layer_has_photo_job (selected->data, GIMP_PHOTO_JOB_DRAWING) &&
      gimp_item_get_visible (selected->data)              &&
      gimp_drawable_is_rgb (selected->data))
    return selected->data;

  return gimp_image_get_photo (image);
}

static void
set_corners (Place   *place,
             gdouble  corners[2][2],
             gdouble  offset_x,
             gdouble  offset_y)
{
  gdouble dx = corners[1][0] - corners[0][0];
  gdouble dy = corners[1][1] - corners[0][1];

  place->x     = (corners[0][0] + corners[1][0]) / 2.0 + offset_x;
  place->y     = (corners[0][1] + corners[1][1]) / 2.0 + offset_y;
  place->width = hypot (dx, dy) * LARGER;
  place->angle = gimp_rad_to_deg (atan2 (dy, dx));
}

static Place
find_place (GimpImage *image,
            GimpLayer *photo,
            gint       face)
{
  Place           place;
  const GimpFace *found = face >= 0 ? gimp_image_get_face (image, face) : NULL;
  gdouble         corners[2][2];
  gint            x, y, width, height;
  gint            offset_x = 0;
  gint            offset_y = 0;

  if (photo)
    gimp_item_get_offset (GIMP_ITEM (photo), &offset_x, &offset_y);

  /*  what the user has marked is where it goes  */
  if (gimp_item_bounds (GIMP_ITEM (gimp_image_get_mask (image)),
                        &x, &y, &width, &height) &&
      ! gimp_channel_is_empty (gimp_image_get_mask (image)))
    {
      GeglBuffer *part;
      gboolean    ok = FALSE;

      if (photo)
        {
          /*  the head of the animal, or the animal  */
          part = gegl_buffer_create_sub_buffer (gimp_drawable_get_buffer (GIMP_DRAWABLE (photo)),
                                                GEGL_RECTANGLE (x - offset_x, y - offset_y,
                                                                width, height));
          ok = gimp_face_finder_find_mouth (part, corners);
          g_object_unref (part);
        }

      if (ok)
        {
          set_corners (&place, corners, offset_x, offset_y);
        }
      else
        {
          place.x     = x + width  / 2.0;
          place.y     = y + height / 2.0;
          place.width = MIN (width, 1.6 * height) * 0.7;
          place.angle = 0.0;
        }
    }
  else if (found && photo == gimp_image_get_photo (image))
    {
      gint c;

      for (c = 0; c < 2; c++)
        {
          corners[0][c] = found->points[LEFT_CORNER][c];
          corners[1][c] = found->points[RIGHT_CORNER][c];
        }

      set_corners (&place, corners, offset_x, offset_y);
    }
  else if (photo &&
           gimp_face_finder_find_mouth (gimp_drawable_get_buffer (GIMP_DRAWABLE (photo)),
                                        corners))
    {
      set_corners (&place, corners, offset_x, offset_y);
    }
  else
    {
      GimpItem *item = photo ? GIMP_ITEM (photo) : NULL;

      width  = item ? gimp_item_get_width  (item) : gimp_image_get_width  (image);
      height = item ? gimp_item_get_height (item) : gimp_image_get_height (image);

      place.x     = offset_x + width  / 2.0;
      place.y     = offset_y + height / 2.0;
      place.width = MIN (width, height) * 0.3;
      place.angle = 0.0;
    }

  /*  it has to be seen, and be large enough to get hold of it  */
  place.width = CLAMP (place.width, 12.0,
                       1.2 * MAX (gimp_image_get_width  (image),
                                  gimp_image_get_height (image)));
  place.x     = CLAMP (place.x, 0.0, gimp_image_get_width  (image));
  place.y     = CLAMP (place.y, 0.0, gimp_image_get_height (image));

  return place;
}

/*  As bright as the photo is there, and a little of its color  */
static void
match_light (GdkPixbuf   *pixbuf,
             GimpImage   *image,
             GimpLayer   *photo,
             const Place *place)
{
  GeglRectangle  area;
  GeglRectangle  whole;
  guchar        *pixels = gdk_pixbuf_get_pixels (pixbuf);
  gint           stride = gdk_pixbuf_get_rowstride (pixbuf);
  gdouble        sum[3] = { 0.0, };
  gdouble        weight = 0.0;
  gdouble        factor[3];
  gdouble        tint[3];
  gdouble        light;
  gfloat        *around;
  gdouble        scale;
  gint           offset_x, offset_y;
  gint           width, height;
  gint           x, y, c;

  if (! photo)
    return;

  gimp_item_get_offset (GIMP_ITEM (photo), &offset_x, &offset_y);

  whole = *GEGL_RECTANGLE (0, 0, gimp_item_get_width  (GIMP_ITEM (photo)),
                           gimp_item_get_height (GIMP_ITEM (photo)));
  area  = *GEGL_RECTANGLE (place->x - offset_x - place->width * 0.6,
                           place->y - offset_y - place->width * 0.4,
                           place->width * 1.2, place->width * 0.8);

  if (! gegl_rectangle_intersect (&area, &area, &whole))
    return;

  scale  = MIN (1.0, 48.0 / MAX (area.width, area.height));
  width  = MAX (1, (gint) (area.width  * scale));
  height = MAX (1, (gint) (area.height * scale));
  around = g_new (gfloat, width * height * 4);

  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (photo)),
                   GEGL_RECTANGLE (area.x * scale, area.y * scale, width, height),
                   scale, babl_format ("R'G'B'A float"), around,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  for (x = 0; x < width * height; x++)
    {
      const gfloat *p = around + 4 * x;
      gdouble       a = CLAMP (p[3], 0.0, 1.0);

      weight += a;
      for (c = 0; c < 3; c++)
        sum[c] += a * CLAMP (p[c], 0.0, 1.0);
    }

  g_free (around);

  if (weight < 1.0)
    return;

  light = (0.3 * sum[0] + 0.59 * sum[1] + 0.11 * sum[2]) / weight;

  for (c = 0; c < 3; c++)
    {
      tint[c]   = CLAMP (sum[c] / weight / MAX (light, 0.05), 0.5, 1.6);
      factor[c] = CLAMP (0.62 + 0.55 * light, 0.65, 1.04) * (1.0 + 0.22 * (tint[c] - 1.0));
    }

  for (y = 0; y < gdk_pixbuf_get_height (pixbuf); y++)
    for (x = 0; x < gdk_pixbuf_get_width (pixbuf); x++)
      {
        guchar  *p     = pixels + (gsize) y * stride + 4 * x;
        gdouble  gray  = 0.3 * p[0] + 0.59 * p[1] + 0.11 * p[2];
        gint     high  = MAX (p[0], MAX (p[1], p[2]));
        gint     low   = MIN (p[0], MIN (p[1], p[2]));
        /*  the lips, not the teeth  */
        gdouble  lips  = 0.5 * CLAMP (3.0 * (high - low) / (high + 1.0), 0.0, 1.0);

        for (c = 0; c < 3; c++)
          p[c] = CLAMP (RINT (((1.0 - lips) * p[c] + lips * 0.9 * gray * tint[c]) *
                              factor[c]), 0, 255);
      }
}

/*  Is there one at the same place already? For two dogs  */
static gboolean
is_taken (GimpImage   *image,
          const Place *place)
{
  GList *list;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_layer_is_mouth (list->data) && gimp_item_get_visible (list->data))
      {
        gint x, y;

        gimp_item_get_offset (list->data, &x, &y);

        if (hypot (x + gimp_item_get_width  (list->data) / 2.0 - place->x,
                   y + gimp_item_get_height (list->data) / 2.0 - place->y) <
            place->width * 0.4)
          return TRUE;
      }

  return FALSE;
}


/*  public functions  */

const GimpMouth *
gimp_mouths_get (gint *n_mouths)
{
  g_return_val_if_fail (n_mouths != NULL, NULL);

  *n_mouths = G_N_ELEMENTS (mouths);

  return mouths;
}

GdkPixbuf *
gimp_mouth_load (const GimpMouth *mouth,
                 gint             width)
{
  GdkPixbuf *pixbuf;
  gchar     *name;
  gchar     *path;

  g_return_val_if_fail (mouth != NULL, NULL);

  name   = g_strconcat (mouth->id, ".png", NULL);
  path   = g_build_filename (gimp_data_directory (), "mouths", name, NULL);
  pixbuf = (width > 0 ?
            gdk_pixbuf_new_from_file_at_scale (path, width, width, TRUE, NULL) :
            gdk_pixbuf_new_from_file (path, NULL));

  g_free (name);
  g_free (path);

  return pixbuf;
}

gboolean
gimp_layer_is_mouth (GimpLayer *layer)
{
  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  return gimp_item_parasite_find (GIMP_ITEM (layer), MOUTH_PARASITE) != NULL;
}

GimpLayer *
gimp_image_put_mouth (GimpImage       *image,
                      GimpContext     *context,
                      const GimpMouth *mouth,
                      gint             face)
{
  GList        *selected;
  GimpLayer    *photo;
  GimpLayer    *layer;
  GimpLayer    *old   = NULL;
  GimpParasite *parasite;
  GdkPixbuf    *pixbuf;
  GdkPixbuf    *scaled;
  Place         place;
  gint          width, height;
  gint          index = 0;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (mouth != NULL, NULL);

  pixbuf = gimp_mouth_load (mouth, -1);
  if (! pixbuf)
    return NULL;

  selected = gimp_image_get_selected_layers (image);
  if (selected && ! selected->next && gimp_layer_is_mouth (selected->data))
    old = selected->data;

  photo = old ? gimp_image_get_photo (image) : get_photo (image);

  if (old)
    {
      const GimpParasite *mark = gimp_item_parasite_find (GIMP_ITEM (old), MOUTH_PARASITE);
      guint32             size;
      const gchar        *data = gimp_parasite_get_data (mark, &size);
      gchar              *text = g_strndup (data, size);
      gchar             **parts = g_strsplit (text, " ", 3);
      gdouble             line  = 0.32;
      gdouble             angle = 0.0;
      gdouble             w, h, s, c;
      gint                x, y;

      if (parts[0] && parts[1])
        {
          line  = g_ascii_strtod (parts[0], NULL);
          angle = g_ascii_strtod (parts[1], NULL);
        }
      g_strfreev (parts);
      g_free (text);

      /*  the user has moved it, and the new one goes where the old one is  */
      gimp_item_get_offset (GIMP_ITEM (old), &x, &y);
      width  = gimp_item_get_width  (GIMP_ITEM (old));
      height = gimp_item_get_height (GIMP_ITEM (old));

      /*  the box around it was larger if it was turned  */
      s = fabs (sin (gimp_deg_to_rad (angle)));
      c = fabs (cos (gimp_deg_to_rad (angle)));
      w = width;
      h = height;
      if (c * c - s * s > 0.1)
        {
          w = (width  * c - height * s) / (c * c - s * s);
          h = (height * c - width  * s) / (c * c - s * s);
        }

      place.width = MAX (4.0, w * (1.0 - 2.0 * GIMP_MOUTH_CORNER));
      place.angle = angle;
      place.x     = x + width  / 2.0 - (line - 0.5) * h * sin (gimp_deg_to_rad (angle));
      place.y     = y + height / 2.0 + (line - 0.5) * h * cos (gimp_deg_to_rad (angle));
    }
  else
    {
      place = find_place (image, photo, face);

      while (is_taken (image, &place) &&
             place.x + place.width < gimp_image_get_width (image))
        place.x += place.width;
    }

  if (fabs (place.angle) < MIN_ANGLE)
    place.angle = 0.0;

  width  = MAX (4, RINT (place.width / (1.0 - 2.0 * GIMP_MOUTH_CORNER)));
  height = MAX (2, RINT ((gdouble) width * gdk_pixbuf_get_height (pixbuf) /
                         gdk_pixbuf_get_width (pixbuf)));
  scaled = gdk_pixbuf_scale_simple (pixbuf, width, height, GDK_INTERP_BILINEAR);
  g_object_unref (pixbuf);

  if (! scaled)
    return NULL;

  match_light (scaled, image, photo, &place);

  layer = gimp_layer_new_from_pixbuf (scaled, image,
                                      gimp_image_get_layer_format (image, TRUE),
                                      gettext (mouth->title),
                                      GIMP_OPACITY_OPAQUE,
                                      GIMP_LAYER_MODE_NORMAL);
  g_object_unref (scaled);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add a Mouth"));

  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_STICKER);

  {
    gchar  number[2][G_ASCII_DTOSTR_BUF_SIZE];
    gchar *text;

    g_ascii_formatd (number[0], G_ASCII_DTOSTR_BUF_SIZE, "%.4f", mouth->line);
    g_ascii_formatd (number[1], G_ASCII_DTOSTR_BUF_SIZE, "%.2f", place.angle);
    text     = g_strdup_printf ("%s %s", number[0], number[1]);
    parasite = gimp_parasite_new (MOUTH_PARASITE, GIMP_PARASITE_PERSISTENT,
                                  strlen (text), text);
    gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, FALSE);
    gimp_parasite_free (parasite);
    g_free (text);
  }

  gimp_item_set_offset (GIMP_ITEM (layer),
                        RINT (place.x - width / 2.0),
                        RINT (place.y - height * mouth->line));

  if (old)
    {
      index = gimp_item_get_index (GIMP_ITEM (old));
      gimp_image_add_layer (image, layer, gimp_layer_get_parent (old), index, TRUE);
      gimp_image_remove_layer (image, old, TRUE, NULL);
    }
  else
    {
      if (photo)
        {
          GList *edits = gimp_image_get_photo_edits (image, photo);
          GList *list;

          index = gimp_item_get_index (GIMP_ITEM (photo));

          /*  the face with its effects would cover it  */
          for (list = edits; list; list = g_list_next (list))
            if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_FACES) ||
                gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BETTER_FACE))
              index = MIN (index, gimp_item_get_index (list->data));

          g_list_free (edits);
        }
      gimp_image_add_layer (image, layer,
                            photo ? gimp_layer_get_parent (photo) : NULL, index, TRUE);
    }

  if (place.angle != 0.0)
    {
      GimpMatrix3 matrix;

      gimp_matrix3_identity (&matrix);
      gimp_matrix3_translate (&matrix, -place.x, -place.y);
      gimp_matrix3_rotate (&matrix, gimp_deg_to_rad (place.angle));
      gimp_matrix3_translate (&matrix, place.x, place.y);
      gimp_item_transform (GIMP_ITEM (layer), context, &matrix,
                           GIMP_TRANSFORM_FORWARD, GIMP_INTERPOLATION_CUBIC,
                           GIMP_TRANSFORM_RESIZE_ADJUST, NULL);
    }

  gimp_image_undo_group_end (image);

  return layer;
}
