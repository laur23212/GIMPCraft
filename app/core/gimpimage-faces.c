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

/* gimpimage-faces.c — The faces in an image, and the layer with their effects.
 *
 * exports: see gimpimage-faces.h
 * used_by: app/display/gimpeasyfaces.c, app/display/gimpeasypanel.c
 * related: app/core/gimpfacefinder.cc, app/core/gimpfaceeffects.c
 * rules:   The effects are always made from what is below their layer, never
 *          from the layer itself, or they would add up.
 *          What was found is kept with the image until something in it changes.
 *          The amounts are saved in a parasite of the layer, so that undo and
 *          XCF files have them too.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | face effects | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-gegl-loops.h"

#include "operations/gimpportrait.h"

#include "gimpcontainer.h"
#include "gimpcontext.h"
#include "gimpdrawable.h"
#include "gimpdrawable-filters.h"
#include "gimpfacefinder.h"
#include "gimpadjustmentlayer.h"
#include "gimpimage.h"
#include "gimpimage-duplicate.h"
#include "gimpimage-faces.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimpobjectfinder.h"
#include "gimppersonparts.h"
#include "gimpchannel.h"
#include "gimpchannel-combine.h"
#include "gimpchannel-select.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimplayermask.h"
#include "gimppickable.h"
#include "gimpprojectable.h"
#include "gimpprojection.h"
#include "gimpundostack.h"

#include "gimp-intl.h"


#define AMOUNTS_PARASITE "gimpcraft-face-effects"
#define DRAFT_PIXELS     (900 * 900)  /*  of a face, while a slider moves  */
#define REFRESH_DELAY    300          /*  milliseconds                     */


typedef struct
{
  gfloat        amounts[GIMP_FACE_N_EFFECTS];
  GimpFacePlace places[GIMP_FACE_N_EFFECTS];
  GeglRectangle drawn;     /*  what of the layer is used, empty if unknown  */
} FaceState;

typedef struct
{
  GimpImage  *image;
  GeglBuffer *below;       /*  the image without the effects, NULL if only
                            *  its colors have changed                     */
  cairo_region_t *drawn;   /*  what of it is there, NULL for everything.
                            *  Use get_below()                             */
  GArray     *faces;       /*  GimpFace                                    */
  FaceState  *states;
  gboolean    stale;       /*  something below has changed                 */
  gint        busy;        /*  we change something ourselves               */
  GimpUndo   *step;        /*  the undo step of the slider that is dragged */
  gboolean    draft;       /*  the layer is blurry                         */
  gboolean    live;
  guint       refresh_id;
  gint        serial;      /*  one more whenever they were looked for      */
  guint64     looks;       /*  get_looks() when they were looked for       */
  guint64     prepared;    /*  the looks for which hair was looked for     */
} Faces;


/*  local function prototypes  */

static gboolean   faces_refresh_timeout (gpointer data);


/*  private functions  */

static void
faces_invalidated (Faces *faces)
{
  if (faces->busy)
    return;

  faces->stale = TRUE;

  if (faces->live)
    {
      g_clear_handle_id (&faces->refresh_id, g_source_remove);
      faces->refresh_id = g_timeout_add (REFRESH_DELAY,
                                         faces_refresh_timeout, faces);
    }
}

/*  What is above the effects does not change the faces. Looking for them again
 *  takes a second, that would be noticed after every letter of a text. The layer
 *  with the effects counts too: when it changes and not from here, that is an
 *  undo step, and the amounts are other ones.
 */
static gboolean
faces_is_below (Faces     *faces,
                GimpLayer *item)
{
  GimpLayer *layer = gimp_image_find_photo_job (faces->image,
                                                GIMP_PHOTO_JOB_FACES);
  gint       index = gimp_item_get_index (GIMP_ITEM (item));

  if (layer)
    return index >= gimp_item_get_index (GIMP_ITEM (layer));

  return index >= gimp_image_get_portrait_index (faces->image);
}

static void
faces_clear_below (Faces *faces)
{
  g_clear_object (&faces->below);
  g_clear_pointer (&faces->drawn, cairo_region_destroy);
}

/*  New colors do not move a face. Looking for them again after every undo step
 *  of a color would be noticed.
 */
static void
faces_layer_changed (Faces     *faces,
                     GimpLayer *item)
{
  if (GIMP_IS_ADJUSTMENT_LAYER (item) &&
      ! faces->busy && ! faces->stale && faces->faces && faces->faces->len &&
      ! gimp_image_find_photo_job (faces->image, GIMP_PHOTO_JOB_FACES))
    faces_clear_below (faces);
  else
    faces_invalidated (faces);
}

static void
faces_layer_update (GimpLayer *item,
                    gint       x,
                    gint       y,
                    gint       width,
                    gint       height,
                    Faces     *faces)
{
  if (! faces->busy && gimp_item_get_visible (GIMP_ITEM (item)) &&
      faces_is_below (faces, item))
    faces_layer_changed (faces, item);
}

static void
faces_layer_active (GimpLayer *item,
                    Faces     *faces)
{
  if (! faces->busy && faces_is_below (faces, item))
    faces_layer_changed (faces, item);
}

static void
faces_layer_added (GimpContainer *layers,
                   GimpLayer     *item,
                   Faces         *faces)
{
  if (! faces->busy && faces_is_below (faces, item))
    faces_layer_changed (faces, item);
}

/*  It is not known any more where it was, but texts, shapes and drawings are
 *  above the effects
 */
static void
faces_layer_removed (GimpContainer *layers,
                     GimpLayer     *item,
                     Faces         *faces)
{
  if (! gimp_layer_is_decoration (item))
    faces_layer_changed (faces, item);
}

static void
faces_free (Faces *faces)
{
  g_clear_handle_id (&faces->refresh_id, g_source_remove);
  faces_clear_below (faces);
  g_clear_object (&faces->step);
  g_clear_pointer (&faces->faces, g_array_unref);
  g_free (faces->states);
  g_free (faces);
}

static Faces *
faces_get (GimpImage *image)
{
  Faces *faces = g_object_get_data (G_OBJECT (image), "gimpcraft-faces");

  if (! faces)
    {
      GimpContainer *layers = gimp_image_get_layers (image);

      faces = g_new0 (Faces, 1);

      faces->image = image;
      faces->stale = TRUE;

      g_object_set_data_full (G_OBJECT (image), "gimpcraft-faces", faces,
                              (GDestroyNotify) faces_free);

      gimp_container_add_handler (layers, "update",
                                  G_CALLBACK (faces_layer_update), faces);
      gimp_container_add_handler (layers, "active-changed",
                                  G_CALLBACK (faces_layer_active), faces);
      g_signal_connect_after (layers, "add",
                              G_CALLBACK (faces_layer_added), faces);
      g_signal_connect_after (layers, "remove",
                              G_CALLBACK (faces_layer_removed), faces);
      g_signal_connect_swapped (layers, "reorder",
                                G_CALLBACK (faces_invalidated), faces);
      g_signal_connect_swapped (image, "colormap-changed",
                                G_CALLBACK (faces_invalidated), faces);
      g_signal_connect_swapped (image, "size-changed-detailed",
                                G_CALLBACK (faces_invalidated), faces);
      g_signal_connect_swapped (image, "mode-changed",
                                G_CALLBACK (faces_invalidated), faces);
    }

  return faces;
}

/*  The photo itself, if nothing else is below the effects. Without @colors it
 *  does not matter whether some of them were changed.
 */
static GeglBuffer *
get_only_photo (GimpImage *image,
                gboolean   colors)
{
  GimpContainer *layers = gimp_image_get_layers (image);
  GimpLayer     *layer  = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FACES);
  gint           index;
  gint           x, y;

  index = (layer ?
           gimp_item_get_index (GIMP_ITEM (layer)) + 1 :
           gimp_image_get_portrait_index (image));

  if (! colors)
    while (GIMP_IS_ADJUSTMENT_LAYER (gimp_container_get_child_by_index (layers, index)))
      index++;

  if (index != gimp_container_get_n_children (layers) - 1)
    return NULL;

  layer = GIMP_LAYER (gimp_container_get_last_child (layers));
  gimp_item_get_offset (GIMP_ITEM (layer), &x, &y);

  if (gimp_viewable_get_children (GIMP_VIEWABLE (layer))         ||
      gimp_layer_get_mask (layer)                                ||
      gimp_drawable_has_visible_filters (GIMP_DRAWABLE (layer))  ||
      ! gimp_item_get_visible (GIMP_ITEM (layer))                ||
      gimp_layer_get_opacity (layer) < GIMP_OPACITY_OPAQUE       ||
      gimp_layer_get_mode (layer) != GIMP_LAYER_MODE_NORMAL      ||
      ! gimp_image_get_component_visible (image, GIMP_CHANNEL_RED)   ||
      ! gimp_image_get_component_visible (image, GIMP_CHANNEL_GREEN) ||
      ! gimp_image_get_component_visible (image, GIMP_CHANNEL_BLUE)  ||
      gimp_image_get_base_type (image) != GIMP_RGB               ||
      x != 0 || y != 0                                           ||
      gimp_item_get_width  (GIMP_ITEM (layer)) != gimp_image_get_width  (image) ||
      gimp_item_get_height (GIMP_ITEM (layer)) != gimp_image_get_height (image))
    return NULL;

  /*  the pixels are shared until one of them is changed  */
  return gegl_buffer_dup (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)));
}

/*  Everything which is below the effects, or only @part of it. With some colors
 *  and a large photo all of it takes a second, for lips that would be a waste.
 */
static GeglBuffer *
get_below (Faces               *faces,
           const GeglRectangle *part)
{
  GimpImage             *image = faces->image;
  GimpImage             *copy;
  GimpLayer             *layer;
  GeglBuffer            *source;
  GList                 *layers;
  GList                 *list;
  cairo_region_t        *missing;
  cairo_rectangle_int_t  rect = { 0, 0, gimp_image_get_width  (image),
                                        gimp_image_get_height (image) };
  gint                   index;
  gint                   i;

  if (faces->below && ! faces->drawn)
    return faces->below;

  if (! faces->below)
    {
      faces->below = get_only_photo (image, TRUE);

      if (faces->below)
        return faces->below;
    }

  if (part)
    {
      cairo_rectangle_int_t place = { part->x, part->y,
                                      part->width, part->height };
      cairo_region_t       *region = cairo_region_create_rectangle (&rect);

      cairo_region_intersect_rectangle (region, &place);
      cairo_region_get_extents (region, &rect);
      cairo_region_destroy (region);
    }

  missing = cairo_region_create_rectangle (&rect);
  if (faces->drawn)
    cairo_region_subtract (missing, faces->drawn);

  if (faces->below && cairo_region_is_empty (missing))
    {
      cairo_region_destroy (missing);
      return faces->below;
    }

  faces->busy++;

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FACES);
  index = (layer ?
           gimp_item_get_index (GIMP_ITEM (layer)) + 1 :
           gimp_image_get_portrait_index (image));

  if (index == 0)
    {
      /*  nothing is above, and this is what is on the screen already  */
      copy = g_object_ref (image);
    }
  else
    {
      copy = gimp_image_duplicate_to_read (image);

      gimp_image_undo_disable (copy);

      layers = g_list_copy (gimp_image_get_layer_iter (copy));

      for (list = layers; list && index > 0; list = g_list_next (list), index--)
        gimp_image_remove_layer (copy, list->data, FALSE, NULL);

      g_list_free (layers);
    }

  gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (copy)));
  source = gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (copy)));

  if (! faces->below)
    {
      faces->below = gegl_buffer_new (gegl_buffer_get_extent (source),
                                      gegl_buffer_get_format (source));
      faces->drawn = cairo_region_create ();
    }

  for (i = 0; i < cairo_region_num_rectangles (missing); i++)
    {
      GeglRectangle area;

      cairo_region_get_rectangle (missing, i, (cairo_rectangle_int_t *) &area);
      gimp_projection_draw_now (gimp_image_get_projection (copy), &area);
      gimp_gegl_buffer_copy (source, &area, GEGL_ABYSS_NONE,
                             faces->below, &area);
    }

  cairo_region_union (faces->drawn, missing);
  cairo_region_destroy (missing);

  if (cairo_region_contains_rectangle (faces->drawn, &(cairo_rectangle_int_t)
                                       { 0, 0, gimp_image_get_width  (image),
                                               gimp_image_get_height (image) }) ==
      CAIRO_REGION_OVERLAP_IN)
    g_clear_pointer (&faces->drawn, cairo_region_destroy);

  g_object_unref (copy);

  faces->busy--;

  return faces->below;
}

static void
get_center (const GimpFace *face,
            gdouble        *x,
            gdouble        *y)
{
  GimpFaceFrame frame;

  gimp_face_get_frame (face, &frame);

  *x = frame.x;
  *y = frame.y;
}

/*  One line for each face with effects: where it is, for 0 to 1 across the
 *  image, and then number=amount. What was moved also has number@x,y,turn,size,
 *  older versions skip that.
 */
static void
write_amounts (Faces     *faces,
               GimpLayer *layer,
               gboolean   push_undo)
{
  GString      *text = g_string_new ("1\n");
  GimpParasite *parasite;
  gchar         number[G_ASCII_DTOSTR_BUF_SIZE];
  guint         i;
  gint          e;

  for (i = 0; i < faces->faces->len; i++)
    {
      gdouble x, y;

      get_center (&g_array_index (faces->faces, GimpFace, i), &x, &y);

      g_string_append (text, g_ascii_formatd (number, sizeof (number), "%.5f",
                                              x / gimp_image_get_width (faces->image)));
      g_string_append_c (text, ' ');
      g_string_append (text, g_ascii_formatd (number, sizeof (number), "%.5f",
                                              y / gimp_image_get_height (faces->image)));

      for (e = 0; e < GIMP_FACE_N_EFFECTS; e++)
        if (faces->states[i].amounts[e] != 0.0f)
          {
            const GimpFacePlace *place = &faces->states[i].places[e];
            const gfloat         v[4]  = { place->x, place->y,
                                           place->turn, place->size };
            gint                 k;

            g_string_append_printf (text, " %d=%s", e,
                                    g_ascii_formatd (number, sizeof (number), "%.4f",
                                                     faces->states[i].amounts[e]));

            if (v[0] != 0.0f || v[1] != 0.0f || v[2] != 0.0f || v[3] != 0.0f)
              {
                g_string_append_printf (text, " %d@", e);
                for (k = 0; k < 4; k++)
                  g_string_append_printf (text, "%s%s", k ? "," : "",
                                          g_ascii_formatd (number, sizeof (number),
                                                           "%.4f", v[k]));
              }
          }

      g_string_append_c (text, '\n');
    }

  parasite = gimp_parasite_new (AMOUNTS_PARASITE,
                                GIMP_PARASITE_PERSISTENT |
                                GIMP_PARASITE_UNDOABLE,
                                text->len + 1, text->str);
  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, push_undo);
  gimp_parasite_free (parasite);
  g_string_free (text, TRUE);
}

static void
clamp_place (GimpFacePlace *place)
{
  place->x    = CLAMP (place->x, - GIMP_FACE_PLACE_MAX_DISTANCE,
                       GIMP_FACE_PLACE_MAX_DISTANCE);
  place->y    = CLAMP (place->y, - GIMP_FACE_PLACE_MAX_DISTANCE,
                       GIMP_FACE_PLACE_MAX_DISTANCE);
  place->turn = remainderf (place->turn, 2.0 * G_PI);
  place->size = CLAMP (place->size, - GIMP_FACE_PLACE_MAX_SIZE,
                       GIMP_FACE_PLACE_MAX_SIZE);
}

/*  The faces can be at other places now, or some of them can be gone  */
static void
read_amounts (Faces *faces)
{
  GimpLayer           *layer;
  const GimpParasite  *parasite = NULL;
  gchar               *text;
  gchar              **lines;
  const gchar         *data;
  guint32              size;
  gint                 n_lines  = 0;
  guint                n        = faces->faces->len;
  gint                 l;
  guint                i;

  layer = gimp_image_find_photo_job (faces->image, GIMP_PHOTO_JOB_FACES);
  if (layer)
    parasite = gimp_item_parasite_find (GIMP_ITEM (layer), AMOUNTS_PARASITE);
  if (! parasite)
    return;

  data  = gimp_parasite_get_data (parasite, &size);
  text  = g_strndup (data, size);
  lines = g_strsplit (text, "\n", -1);
  g_free (text);

  if (lines[0] && ! strcmp (lines[0], "1"))
    while (lines[n_lines + 1] && *lines[n_lines + 1])
      n_lines++;

  for (l = 0; l < n_lines; l++)
    {
      gchar   **words = g_strsplit (lines[l + 1], " ", -1);
      gint      n_words = g_strv_length (words);
      gint      found = -1;
      gint      w;

      if (n_lines == (gint) n)
        {
          found = l;
        }
      else if (n_words >= 2)
        {
          gdouble x    = (g_ascii_strtod (words[0], NULL) *
                          gimp_image_get_width (faces->image));
          gdouble y    = (g_ascii_strtod (words[1], NULL) *
                          gimp_image_get_height (faces->image));
          gdouble best = G_MAXDOUBLE;

          for (i = 0; i < n; i++)
            {
              GimpFaceFrame frame;
              gdouble       distance;

              gimp_face_get_frame (&g_array_index (faces->faces, GimpFace, i),
                                   &frame);
              distance = hypot (x - frame.x, y - frame.y) / frame.size;

              if (distance < MIN (best, 2.0))
                {
                  best  = distance;
                  found = i;
                }
            }
        }

      for (w = 2; found >= 0 && w < n_words; w++)
        {
          gchar  *end;
          gint64  e = g_ascii_strtoll (words[w], &end, 10);

          if (*end == '=' && e >= 0 && e < GIMP_FACE_N_EFFECTS)
            {
              gdouble amount = g_ascii_strtod (end + 1, NULL);

              if (isfinite (amount))
                faces->states[found].amounts[e] = CLAMP (amount, -1.0, 1.0);
            }
          else if (*end == '@' && e >= 0 && e < GIMP_FACE_N_EFFECTS)
            {
              gdouble  v[4] = { 0.0, };
              gint     k;

              for (k = 0; k < 4 && (*end == '@' || *end == ','); k++)
                v[k] = g_ascii_strtod (end + 1, &end);

              if (k == 4 && isfinite (v[0]) && isfinite (v[1]) &&
                  isfinite (v[2]) && isfinite (v[3]))
                {
                  GimpFacePlace place = { v[0], v[1], v[2], v[3] };

                  faces->states[found].places[e] = place;
                  clamp_place (&faces->states[found].places[e]);
                }
            }
        }

      g_strfreev (words);
    }

  g_strfreev (lines);
}

static gboolean
has_effects (const FaceState *state)
{
  gint e;

  for (e = 0; e < GIMP_FACE_N_EFFECTS; e++)
    if (state->amounts[e] != 0.0f)
      return TRUE;

  return FALSE;
}

static gboolean
get_area (Faces         *faces,
          gint           face,
          GeglRectangle *area)
{
  cairo_rectangle_int_t rect;

  gimp_face_effects_get_area (&g_array_index (faces->faces, GimpFace, face),
                              faces->states[face].amounts,
                              faces->states[face].places,
                              &rect);
  area->x      = rect.x;
  area->y      = rect.y;
  area->width  = rect.width;
  area->height = rect.height;

  return gegl_rectangle_intersect (area, area,
                                   GEGL_RECTANGLE (0, 0,
                                                   gimp_image_get_width  (faces->image),
                                                   gimp_image_get_height (faces->image)));
}

static guint64
add_to_key (guint64       key,
            gconstpointer data,
            gsize         size)
{
  const guint8 *bytes = data;

  while (size--)
    key = (key ^ *bytes++) * G_GUINT64_CONSTANT (1099511628211);

  return key;
}

static guint64
add_pixels_to_key (guint64     key,
                   GeglBuffer *buffer,
                   const Babl *format)
{
  const gint     width  = gegl_buffer_get_width  (buffer);
  const gint     height = gegl_buffer_get_height (buffer);
  const gdouble  scale  = MIN (1.0, 512.0 / MAX (width, height));
  GeglRectangle  area   = { gegl_buffer_get_x (buffer) * scale,
                            gegl_buffer_get_y (buffer) * scale,
                            MAX (1, (gint) (width  * scale)),
                            MAX (1, (gint) (height * scale)) };
  const gsize    size   = ((gsize) area.width * area.height *
                           babl_format_get_bytes_per_pixel (format));
  guchar        *pixels = g_malloc (size);

  gegl_buffer_get (buffer, &area, scale, format, pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
  key = add_to_key (key, pixels, size);
  g_free (pixels);

  return key;
}

/*  A number for what can have faces. It stays the same when only colors are
 *  changed, or what is behind somebody: everybody is where they were then. 0 if
 *  that can't be said.
 */
static guint64
get_looks (GimpImage *image)
{
  GimpLayer *layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FACES);
  GimpLayer *photo = gimp_image_get_photo (image);
  guint64    key   = G_GUINT64_CONSTANT (14695981039346656037);
  gint       index;
  GList     *list;

  index = (layer ?
           gimp_item_get_index (GIMP_ITEM (layer)) + 1 :
           gimp_image_get_portrait_index (image));

  if (gimp_image_get_base_type (image) != GIMP_RGB)
    return 0;

  for (list = g_list_nth (gimp_image_get_layer_iter (image), index);
       list;
       list = g_list_next (list))
    {
      GimpItem      *item = list->data;
      GimpLayerMask *mask = gimp_layer_get_mask (list->data);
      gint           place[4];
      gdouble        opacity;

      if (! gimp_item_get_visible (item)   ||
          GIMP_IS_ADJUSTMENT_LAYER (item)  ||
          gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BACKGROUND))
        continue;

      if (gimp_viewable_get_children (GIMP_VIEWABLE (item)) ||
          gimp_drawable_has_visible_filters (list->data))
        return 0;

      gimp_item_get_offset (item, &place[0], &place[1]);
      place[2] = gimp_item_get_width  (item);
      place[3] = gimp_item_get_height (item);
      opacity  = gimp_layer_get_opacity (list->data);

      key = add_to_key (key, place, sizeof (place));
      key = add_to_key (key, &opacity, sizeof (opacity));
      key = add_pixels_to_key (key, gimp_drawable_get_buffer (list->data),
                               babl_format ("R'G'B'A u8"));

      /*  the mask of the photo hides what is behind somebody  */
      if (mask && list->data != photo)
        key = add_pixels_to_key (key,
                                 gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                                 babl_format ("Y u8"));
    }

  return key;
}

/*  Was somebody cut away with the background?  */
static gboolean
is_face_hidden (Faces *faces)
{
  GimpLayer     *photo = gimp_image_get_photo (faces->image);
  GimpLayerMask *mask  = photo ? gimp_layer_get_mask (photo) : NULL;
  gint           x, y;
  guint          i;

  if (! mask || ! gimp_layer_get_apply_mask (photo))
    return FALSE;

  gimp_item_get_offset (GIMP_ITEM (photo), &x, &y);

  for (i = 0; i < faces->faces->len; i++)
    {
      const GimpFace *face  = &g_array_index (faces->faces, GimpFace, i);
      gfloat          value = 1.0f;

      gegl_buffer_sample (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                          face->points[1][0] - x, face->points[1][1] - y, NULL,
                          &value, babl_format ("Y float"),
                          GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);

      if (value < 0.5f)
        return TRUE;
    }

  return FALSE;
}

static void
faces_update (Faces *faces)
{
  guint64  looks;
  gboolean same;
  guint    i;

  if (! faces->stale)
    return;

  looks = get_looks (faces->image);
  same  = (looks && looks == faces->looks &&
           faces->faces && faces->faces->len);

  if (same && is_face_hidden (faces))
    {
      /*  who is gone may come back  */
      looks = 0;
      same  = FALSE;
    }

  faces_clear_below (faces);
  g_clear_object (&faces->step);
  g_free (faces->states);

  faces->busy++;
  if (! same)
    {
      g_clear_pointer (&faces->faces, g_array_unref);
      faces->faces = gimp_face_finder_find (get_below (faces, NULL));
      faces->looks = looks;
    }
  faces->states = g_new0 (FaceState, MAX (1, faces->faces->len));
  faces->busy--;

  read_amounts (faces);

  /*  what is moved next has to be erased where it is now  */
  for (i = 0; i < faces->faces->len; i++)
    if (has_effects (&faces->states[i]) &&
        ! get_area (faces, i, &faces->states[i].drawn))
      faces->states[i].drawn = *GEGL_RECTANGLE (0, 0, 0, 0);

  faces->draft = FALSE;
  faces->stale = FALSE;
  faces->serial++;
}

/*  Puts @over, which is transparent in most places, over @pixels. The colors are
 *  not multiplied with alpha.
 */
static void
put_over (gfloat       *pixels,
          const gfloat *over,
          gsize         n)
{
  gsize i;
  gint  c;

  for (i = 0; i < n; i++, pixels += 4, over += 4)
    {
      gfloat alpha = over[3] + pixels[3] * (1.0f - over[3]);

      if (over[3] <= 0.0f)
        continue;

      for (c = 0; c < 3; c++)
        pixels[c] = (over[c] * over[3] +
                     pixels[c] * pixels[3] * (1.0f - over[3])) / alpha;
      pixels[3] = alpha;
    }
}

/*  The effects of one face over what is there already. The photo is made smaller
 *  by @reduce first, that is faster.
 */
static void
render_face (Faces               *faces,
             gint                 index,
             GeglBuffer          *photo,
             const GeglRectangle *area,
             gint                 reduce,
             gfloat              *dest)
{
  const Babl *format = babl_format_with_space ("R'G'B'A float",
                                               gegl_buffer_get_format (photo));
  GimpFace    face   = g_array_index (faces->faces, GimpFace, index);
  gfloat     *src;

  if (reduce <= 1)
    {
      src = g_new (gfloat, 4 * (gsize) area->width * area->height);
      gegl_buffer_get (photo, area, 1.0, format, src,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
      gimp_face_effects_render (&face, faces->states[index].amounts,
                                faces->states[index].places, src, dest,
                                area->x, area->y, area->width, area->height);
    }
  else
    {
      gint           width  = MAX (1, area->width  / reduce);
      gint           height = MAX (1, area->height / reduce);
      gdouble        sx     = (gdouble) width  / area->width;
      gdouble        sy     = (gdouble) height / area->height;
      gfloat        *small;
      gint           i, x, y, c;

      for (i = 0; i < GIMP_FACE_N_POINTS; i++)
        {
          face.points[i][0] = (face.points[i][0] - area->x) * sx;
          face.points[i][1] = (face.points[i][1] - area->y) * sy;
        }
      for (i = 0; i < 2; i++)
        {
          face.iris[i][0] = (face.iris[i][0] - area->x) * sx;
          face.iris[i][1] = (face.iris[i][1] - area->y) * sy;
        }

      src   = g_new (gfloat, 4 * (gsize) width * height);
      small = g_new (gfloat, 4 * (gsize) width * height);

      for (y = 0; y < height; y++)
        {
          gfloat *line = g_new (gfloat, 4 * (gsize) area->width);

          gegl_buffer_get (photo,
                           GEGL_RECTANGLE (area->x, area->y + (gint) ((y + 0.5) / sy),
                                           area->width, 1),
                           1.0, format, line,
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
          for (x = 0; x < width; x++)
            memcpy (src + 4 * ((gsize) y * width + x),
                    line + 4 * (gint) ((x + 0.5) / sx), 4 * sizeof (gfloat));
          g_free (line);
        }

      gimp_face_effects_render (&face, faces->states[index].amounts,
                                faces->states[index].places, src, small,
                                0, 0, width, height);

      for (y = 0; y < area->height; y++)
        {
          gdouble v  = CLAMP ((y + 0.5) * sy - 0.5, 0.0, height - 1.0);
          gint    y0 = (gint) v;
          gint    y1 = MIN (y0 + 1, height - 1);
          gfloat  fy = v - y0;

          for (x = 0; x < area->width; x++)
            {
              gdouble       u  = CLAMP ((x + 0.5) * sx - 0.5, 0.0, width - 1.0);
              gint          x0 = (gint) u;
              gint          x1 = MIN (x0 + 1, width - 1);
              gfloat        fx = u - x0;
              const gfloat *p[4];
              const gfloat  w[4] = { (1.0f - fx) * (1.0f - fy), fx * (1.0f - fy),
                                     (1.0f - fx) * fy,          fx * fy };
              gfloat       *out  = dest + 4 * ((gsize) y * area->width + x);

              p[0] = small + 4 * ((gsize) y0 * width + x0);
              p[1] = small + 4 * ((gsize) y0 * width + x1);
              p[2] = small + 4 * ((gsize) y1 * width + x0);
              p[3] = small + 4 * ((gsize) y1 * width + x1);

              for (c = 0; c < 4; c++)
                out[c] = (w[0] * p[0][c] + w[1] * p[1][c] +
                          w[2] * p[2][c] + w[3] * p[3][c]);
            }
        }

      g_free (small);
    }

  g_free (src);
}

/*  Makes the layer again where @dirty faces are, and those that touch them  */
static void
render_layer (Faces     *faces,
              GimpLayer *layer,
              gboolean  *dirty,
              gboolean   draft)
{
  GeglBuffer    *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  GeglBuffer    *photo;
  const Babl    *format;
  gint           n      = faces->faces->len;
  GeglRectangle *areas  = g_new0 (GeglRectangle, MAX (1, n));
  GeglRectangle  needed = { 0, 0, 0, 0 };
  gboolean       more   = TRUE;
  gint           off_x, off_y;
  gint           i, k;

  gimp_item_get_offset (GIMP_ITEM (layer), &off_x, &off_y);

  for (i = 0; i < n; i++)
    get_area (faces, i, &areas[i]);

  while (more)
    {
      more = FALSE;

      for (i = 0; i < n; i++)
        for (k = 0; k < n; k++)
          if (dirty[i] && ! dirty[k] &&
              gegl_rectangle_intersect (NULL, &areas[i], &areas[k]))
            dirty[k] = more = TRUE;
    }

  faces->busy++;

  /*  only what is needed of the photo, with many effects all of it takes long  */
  for (i = 0; i < n; i++)
    if (dirty[i] && has_effects (&faces->states[i]))
      gegl_rectangle_bounding_box (&needed, &needed, &areas[i]);

  photo  = gegl_buffer_dup (get_below (faces, &needed));
  format = babl_format_with_space ("R'G'B'A float",
                                   gegl_buffer_get_format (photo));

  /*  what was there  */
  for (i = 0; i < n; i++)
    if (dirty[i])
      {
        GeglRectangle rect = (faces->states[i].drawn.width > 0 ?
                              faces->states[i].drawn : areas[i]);

        gegl_buffer_clear (buffer,
                           GEGL_RECTANGLE (rect.x - off_x, rect.y - off_y,
                                           rect.width, rect.height));
        gimp_drawable_update (GIMP_DRAWABLE (layer),
                              rect.x - off_x, rect.y - off_y,
                              rect.width, rect.height);
      }

  for (i = 0; i < n; i++)
    {
      FaceState     *state = &faces->states[i];
      GeglRectangle  area  = areas[i];
      GeglRectangle  used;
      gfloat        *dest;
      gfloat        *pixels;
      gint           reduce = 1;
      gint           x1, y1, x2, y2;
      gint           x, y;

      if (! dirty[i])
        continue;

      state->drawn = *GEGL_RECTANGLE (area.x, area.y, 1, 1);

      if (! has_effects (state) || area.width < 1 || area.height < 1)
        continue;

      if (draft)
        while ((gdouble) (area.width / reduce) * (area.height / reduce) > DRAFT_PIXELS)
          reduce++;

      dest = g_new0 (gfloat, 4 * (gsize) area.width * area.height);
      render_face (faces, i, photo, &area, reduce, dest);

      x1 = area.width;
      y1 = area.height;
      x2 = y2 = -1;

      for (y = 0; y < area.height; y++)
        for (x = 0; x < area.width; x++)
          if (dest[4 * ((gsize) y * area.width + x) + 3] > 0.0f)
            {
              x1 = MIN (x1, x);
              x2 = MAX (x2, x);
              y1 = MIN (y1, y);
              y2 = MAX (y2, y);
            }

      if (x2 >= 0)
        {
          used = *GEGL_RECTANGLE (area.x + x1, area.y + y1,
                                  x2 - x1 + 1, y2 - y1 + 1);

          for (y = 0; y < used.height; y++)
            memmove (dest + 4 * (gsize) y * used.width,
                     dest + 4 * ((gsize) (y + y1) * area.width + x1),
                     4 * sizeof (gfloat) * used.width);

          pixels = g_new (gfloat, 4 * (gsize) used.width * used.height);

          /*  the next face can be next to this one  */
          if (n > 1)
            {
              gegl_buffer_get (photo, &used, 1.0, format, pixels,
                               GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
              put_over (pixels, dest, (gsize) used.width * used.height);
              gegl_buffer_set (photo, &used, 0, format, pixels,
                               GEGL_AUTO_ROWSTRIDE);
            }

          gegl_buffer_get (buffer,
                           GEGL_RECTANGLE (used.x - off_x, used.y - off_y,
                                           used.width, used.height),
                           1.0, format, pixels,
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
          put_over (pixels, dest, (gsize) used.width * used.height);
          gegl_buffer_set (buffer,
                           GEGL_RECTANGLE (used.x - off_x, used.y - off_y,
                                           used.width, used.height),
                           0, format, pixels, GEGL_AUTO_ROWSTRIDE);

          gimp_drawable_update (GIMP_DRAWABLE (layer),
                                used.x - off_x, used.y - off_y,
                                used.width, used.height);

          state->drawn = used;
          g_free (pixels);
        }

      g_free (dest);
    }

  g_object_unref (photo);
  g_free (areas);

  faces->draft = draft;

  gimp_image_flush (faces->image);

  faces->busy--;
}

static void
render_all (Faces    *faces,
            gboolean  forget)
{
  GimpLayer *layer = gimp_image_find_photo_job (faces->image,
                                                GIMP_PHOTO_JOB_FACES);
  gint       n     = faces->faces->len;
  gboolean  *dirty;
  gint       i;

  if (! layer || ! n)
    return;

  dirty = g_new0 (gboolean, n);

  for (i = 0; i < n; i++)
    dirty[i] = forget || has_effects (&faces->states[i]);

  /*  the photo has moved, or another face is there now  */
  if (forget)
    {
      faces->busy++;
      gegl_buffer_clear (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL);
      gimp_drawable_update (GIMP_DRAWABLE (layer), 0, 0, -1, -1);
      faces->busy--;
    }

  render_layer (faces, layer, dirty, FALSE);
  g_free (dirty);
}

static gboolean
faces_refresh_timeout (gpointer data)
{
  Faces     *faces = data;
  GimpLayer *layer;
  gint       i;
  gboolean   any   = FALSE;

  faces->refresh_id = 0;

  layer = gimp_image_find_photo_job (faces->image, GIMP_PHOTO_JOB_FACES);

  if (! layer || ! faces->stale)
    return G_SOURCE_REMOVE;

  faces_update (faces);

  for (i = 0; i < (gint) faces->faces->len; i++)
    any |= has_effects (&faces->states[i]);

  /*  if the faces are gone keep what is there, nobody asked to remove it  */
  if (any)
    render_all (faces, TRUE);

  return G_SOURCE_REMOVE;
}

static GimpLayer *
add_layer (Faces *faces)
{
  GimpImage *image = faces->image;
  GimpLayer *layer;

  gimp_image_make_rgb (image);

  layer = gimp_layer_new (image,
                          gimp_image_get_width  (image),
                          gimp_image_get_height (image),
                          gimp_image_get_layer_format (image, TRUE),
                          _("Face effects"), GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_FACES);

  gimp_image_add_layer (image, layer, NULL,
                        gimp_image_get_portrait_index (image), TRUE);

  return layer;
}

/*  Gets the layer ready to be changed, in the group of an undo step  */
static GimpLayer *
begin_step (Faces       *faces,
            GimpContext *context,
            const gchar *name)
{
  GimpImage *image = faces->image;
  GimpLayer *layer;
  GList     *selected;
  gint       off_x, off_y;

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FACES);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD, name);

  if (! layer)
    {
      /*  tools go on with the photo, not with the effects  */
      selected = g_list_copy (gimp_image_get_selected_layers (image));
      layer    = add_layer (faces);
      if (selected)
        gimp_image_set_selected_layers (image, selected);
      g_list_free (selected);

      return layer;
    }

  gimp_item_get_offset (GIMP_ITEM (layer), &off_x, &off_y);

  if (off_x || off_y ||
      gimp_item_get_width  (GIMP_ITEM (layer)) != gimp_image_get_width  (image) ||
      gimp_item_get_height (GIMP_ITEM (layer)) != gimp_image_get_height (image))
    gimp_layer_resize_to_image (layer, context, GIMP_FILL_TRANSPARENT);

  gimp_drawable_push_undo (GIMP_DRAWABLE (layer), name, NULL, 0, 0,
                           gimp_item_get_width  (GIMP_ITEM (layer)),
                           gimp_item_get_height (GIMP_ITEM (layer)));

  return layer;
}

static void
end_step (Faces *faces)
{
  gimp_image_undo_group_end (faces->image);

  g_set_object (&faces->step,
                gimp_undo_stack_peek (gimp_image_get_undo_stack (faces->image)));
}


/*  public functions  */

gint
gimp_image_get_n_faces (GimpImage *image)
{
  Faces *faces;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), 0);

  faces = faces_get (image);
  faces_update (faces);

  return faces->faces->len;
}

gint
gimp_image_get_n_known_faces (GimpImage *image)
{
  Faces *faces;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), 0);

  faces = faces_get (image);

  if (! faces->faces)
    faces_update (faces);

  return faces->faces->len;
}

gint
gimp_image_get_faces_serial (GimpImage *image)
{
  gimp_image_get_n_faces (image);

  return faces_get (image)->serial;
}

const GimpFace *
gimp_image_get_face (GimpImage *image,
                     gint       face)
{
  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (face >= 0 && face < gimp_image_get_n_faces (image), NULL);

  return &g_array_index (faces_get (image)->faces, GimpFace, face);
}

gdouble
gimp_image_get_face_size (GimpImage *image,
                          gint       face)
{
  const GimpFace *f = gimp_image_get_face (image, face);
  GimpFaceFrame   frame;

  if (! f)
    return 0.0;

  gimp_face_get_frame (f, &frame);

  return frame.size;
}

gint
gimp_image_get_largest_face (GimpImage *image)
{
  gint    n        = gimp_image_get_n_faces (image);
  gint    largest  = 0;
  gdouble max_size = 0.0;
  gint    i;

  for (i = 0; i < n; i++)
    {
      gdouble size = gimp_image_get_face_size (image, i);

      if (size > max_size)
        {
          max_size = size;
          largest  = i;
        }
    }

  return largest;
}

gdouble
gimp_image_get_face_effect (GimpImage      *image,
                            gint            face,
                            GimpFaceEffect  effect)
{
  gint n = gimp_image_get_n_faces (image);

  g_return_val_if_fail (effect < GIMP_FACE_N_EFFECTS, 0.0);

  if (face == GIMP_ALL_FACES)
    face = 0;

  return face < n ? faces_get (image)->states[face].amounts[effect] : 0.0;
}

/*  Changes the amount, or the place, the other one is NULL  */
static void
change_effect (GimpImage           *image,
               GimpContext         *context,
               gint                 face,
               GimpFaceEffect       effect,
               const gdouble       *amount,
               const GimpFacePlace *place,
               gboolean             new_step,
               gboolean             draft)
{
  Faces     *faces;
  GimpLayer *layer;
  gboolean  *dirty;
  gint       n;
  gint       i;

  n     = gimp_image_get_n_faces (image);
  faces = faces_get (image);

  if (face >= n || n == 0)
    return;

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FACES);

  if (! faces->step ||
      faces->step != gimp_undo_stack_peek (gimp_image_get_undo_stack (image)))
    new_step = TRUE;

  faces->busy++;

  if (new_step || ! layer)
    {
      new_step = TRUE;
      layer    = begin_step (faces, context, C_("undo-type", "Face Effect"));
    }

  dirty = g_new0 (gboolean, n);

  for (i = 0; i < n; i++)
    if (face == GIMP_ALL_FACES || face == i)
      {
        if (amount)
          faces->states[i].amounts[effect] = *amount;
        if (place)
          faces->states[i].places[effect] = *place;

        /*  the next time it starts where it was found  */
        if (faces->states[i].amounts[effect] == 0.0f)
          memset (&faces->states[i].places[effect], 0, sizeof (GimpFacePlace));

        dirty[i] = TRUE;
      }

  write_amounts (faces, layer, new_step);

  if (new_step)
    end_step (faces);

  render_layer (faces, layer, dirty, draft);
  g_free (dirty);

  faces->busy--;
}

void
gimp_image_set_face_effect (GimpImage      *image,
                            GimpContext    *context,
                            gint            face,
                            GimpFaceEffect  effect,
                            gdouble         amount,
                            gboolean        new_step,
                            gboolean        draft)
{
  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (effect < GIMP_FACE_N_EFFECTS);

  amount = CLAMP (amount, effect < GIMP_FACE_N_SHAPES ? -1.0 : 0.0, 1.0);

  change_effect (image, context, face, effect, &amount, NULL, new_step, draft);
}

void
gimp_image_get_face_place (GimpImage      *image,
                           gint            face,
                           GimpFaceEffect  effect,
                           GimpFacePlace  *place)
{
  gint n = gimp_image_get_n_faces (image);

  g_return_if_fail (effect < GIMP_FACE_N_EFFECTS);
  g_return_if_fail (place != NULL);

  memset (place, 0, sizeof (GimpFacePlace));

  if (face == GIMP_ALL_FACES)
    face = 0;

  if (face < n)
    *place = faces_get (image)->states[face].places[effect];
}

void
gimp_image_set_face_place (GimpImage           *image,
                           GimpContext         *context,
                           gint                 face,
                           GimpFaceEffect       effect,
                           const GimpFacePlace *place,
                           gboolean             new_step,
                           gboolean             draft)
{
  GimpFacePlace allowed;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (gimp_face_effect_has_place (effect) ||
                    effect == GIMP_FACE_GAZE_LEFT       ||
                    effect == GIMP_FACE_GAZE_RIGHT);
  g_return_if_fail (place != NULL);

  allowed = *place;

  if (gimp_face_effect_has_place (effect))
    clamp_place (&allowed);
  else
    gimp_face_gaze_clamp (&allowed);

  change_effect (image, context, face, effect, NULL, &allowed, new_step, draft);
}

gboolean
gimp_image_get_face_gaze (GimpImage     *image,
                          gint           index,
                          gint           eye,
                          GimpFacePlace *gaze)
{
  Faces                *faces;
  GeglBuffer           *below;
  const GimpFace       *face;
  GimpFaceFrame         frame;
  GeglRectangle         area;
  GimpFacePlace         found;
  gfloat               *pixels;
  gdouble               reach;
  gboolean              open;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (eye == 0 || eye == 1, FALSE);

  if (index < 0 || index >= gimp_image_get_n_faces (image))
    return FALSE;

  faces = faces_get (image);
  face  = &g_array_index (faces->faces, GimpFace, index);

  gimp_face_get_frame (face, &frame);
  reach       = frame.size * 0.8;
  area.x      = floor (face->iris[eye][0] - reach);
  area.y      = floor (face->iris[eye][1] - reach);
  area.width  = ceil (2.0 * reach);
  area.height = area.width;

  if (! gegl_rectangle_intersect (&area, &area,
                                  GEGL_RECTANGLE (0, 0,
                                                  gimp_image_get_width  (image),
                                                  gimp_image_get_height (image))))
    return FALSE;

  below = get_below (faces, &area);

  pixels = g_new (gfloat, 4 * (gsize) area.width * area.height);
  gegl_buffer_get (below, &area, 1.0,
                   babl_format_with_space ("R'G'B'A float",
                                           gegl_buffer_get_format (below)),
                   pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  open = gimp_face_get_gaze (face, eye, pixels, area.x, area.y,
                             area.width, area.height, gaze ? gaze : &found);
  g_free (pixels);

  return open;
}

void
gimp_image_finish_face_effects (GimpImage *image)
{
  Faces *faces;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  faces = faces_get (image);

  if (faces->draft && ! faces->stale)
    render_all (faces, FALSE);

  g_clear_object (&faces->step);
}

void
gimp_image_clear_face_effects (GimpImage   *image,
                               GimpContext *context,
                               gint         face)
{
  Faces     *faces;
  GimpLayer *layer;
  gboolean  *dirty;
  gint       n;
  gint       i;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  layer = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_FACES);
  if (! layer)
    return;

  n     = gimp_image_get_n_faces (image);
  faces = faces_get (image);
  dirty = g_new0 (gboolean, MAX (1, n));

  faces->busy++;
  begin_step (faces, context, C_("undo-type", "Remove Face Effects"));

  for (i = 0; i < n; i++)
    if (face == GIMP_ALL_FACES || face == i)
      {
        gint e;

        /*  there are newer ones after the eyes  */
        for (e = 0; e < GIMP_FACE_N_EFFECTS; e++)
          if (e != GIMP_FACE_GAZE_LEFT && e != GIMP_FACE_GAZE_RIGHT)
            {
              faces->states[i].amounts[e] = 0.0f;
              memset (&faces->states[i].places[e], 0, sizeof (GimpFacePlace));
            }
        dirty[i] = TRUE;
      }

  write_amounts (faces, layer, TRUE);
  end_step (faces);
  g_clear_object (&faces->step);

  render_layer (faces, layer, dirty, FALSE);
  faces->busy--;

  g_free (dirty);
}

void
gimp_image_set_faces_live (GimpImage *image,
                           gboolean   live)
{
  Faces *faces;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  faces       = faces_get (image);
  faces->live = live;

  if (live && faces->stale)
    faces_invalidated (faces);
  else if (! live)
    g_clear_handle_id (&faces->refresh_id, g_source_remove);
}

GdkPixbuf *
gimp_image_get_face_preview (GimpImage      *image,
                             gint            index,
                             GimpFaceEffect  effect,
                             gdouble         amount,
                             gint            size)
{
  Faces         *faces;
  GeglBuffer    *below;
  GimpFace       face;
  GimpFaceFrame  frame;
  GdkPixbuf     *pixbuf;
  gfloat         amounts[GIMP_FACE_N_EFFECTS] = { 0.0f, };
  gfloat        *src;
  gfloat        *dest;
  guchar        *out;
  gdouble        reach, scale;
  gint           left, top;
  gint           x, y, c, i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (size > 0, NULL);

  if (index < 0 || index >= gimp_image_get_n_faces (image))
    return NULL;

  faces = faces_get (image);
  face  = g_array_index (faces->faces, GimpFace, index);

  gimp_face_get_frame (&face, &frame);

  /*  hats need some space above  */
  reach = frame.size * (effect < GIMP_FACE_N_EFFECTS ? 2.35 : 1.9);
  scale = size / (2.0 * reach);
  left  = (gint) floor ((frame.x + 0.25 * frame.down[0] - reach) * scale);
  top   = (gint) floor ((frame.y + 0.25 * frame.down[1] - reach) * scale);

  src  = g_new  (gfloat, 4 * (gsize) size * size);
  dest = g_new0 (gfloat, 4 * (gsize) size * size);

  /*  a little more, the pixels are mixed  */
  below = get_below (faces, GEGL_RECTANGLE (floor (left / scale) - 32,
                                            floor (top  / scale) - 32,
                                            ceil (size / scale) + 64,
                                            ceil (size / scale) + 64));

  gegl_buffer_get (below, GEGL_RECTANGLE (left, top, size, size), scale,
                   babl_format_with_space ("R'G'B'A float",
                                           gegl_buffer_get_format (below)),
                   src, GEGL_AUTO_ROWSTRIDE,
                   GEGL_ABYSS_CLAMP | GEGL_BUFFER_FILTER_BILINEAR);

  if (effect < GIMP_FACE_N_EFFECTS)
    {
      amounts[effect] = amount;

      for (i = 0; i < GIMP_FACE_N_POINTS; i++)
        {
          face.points[i][0] *= scale;
          face.points[i][1] *= scale;
        }
      for (i = 0; i < 2; i++)
        {
          face.iris[i][0] *= scale;
          face.iris[i][1] *= scale;
        }

      gimp_face_effects_render (&face, amounts, NULL, src, dest,
                                left, top, size, size);
      put_over (src, dest, (gsize) size * size);
    }

  pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8, size, size);
  out    = gdk_pixbuf_get_pixels (pixbuf);

  for (y = 0; y < size; y++)
    for (x = 0; x < size; x++)
      {
        const gfloat *p = src + 4 * ((gsize) y * size + x);

        for (c = 0; c < 3; c++)
          out[y * gdk_pixbuf_get_rowstride (pixbuf) + 3 * x + c] =
            (guchar) (CLAMP (p[c] * p[3] + 0.5f * (1.0f - p[3]), 0.0f, 1.0f) *
                      255.0f + 0.5f);
      }

  g_free (src);
  g_free (dest);

  return pixbuf;
}


/*  the masks of portraits  */

static const gint mesh_oval[]       = {  10, 338, 297, 332, 284, 251, 389, 356,
                                        454, 323, 361, 288, 397, 365, 379, 378,
                                        400, 377, 152, 148, 176, 149, 150, 136,
                                        172,  58, 132,  93, 234, 127, 162,  21,
                                         54, 103,  67, 109 };
static const gint mesh_lips_in[]    = {  78, 191,  80,  81,  82,  13, 312, 311,
                                        310, 415, 308, 324, 318, 402, 317,  14,
                                         87, 178,  88,  95 };
static const gint mesh_lips_out[]   = {  61, 185,  40,  39,  37,   0, 267, 269,
                                        270, 409, 291, 375, 321, 405, 314,  17,
                                         84, 181,  91, 146 };
/*  the upper lid from the one corner to the other, then the lower one back  */
static const gint mesh_eyes[2][16]  = { {  33, 246, 161, 160, 159, 158, 157, 173,
                                          133, 155, 154, 153, 145, 144, 163,   7 },
                                        { 362, 398, 384, 385, 386, 387, 388, 466,
                                          263, 249, 390, 373, 374, 380, 381, 382 } };
static const gint mesh_brows[2][10] = { { 107,  66, 105,  63,  70,  46,  53,  52,
                                           65,  55 },
                                        { 336, 296, 334, 293, 300, 276, 283, 282,
                                          295, 285 } };
static const gint mesh_cheeks[2][4] = { {  50, 101, 205,  36 },
                                        { 280, 330, 425, 266 } };

/*  @grow moves the points away from the middle, 1 is not at all  */
static void
add_ring (cairo_t        *cr,
          const GimpFace *face,
          const gint     *points,
          gint            n,
          gdouble         grow)
{
  gdouble x = 0.0;
  gdouble y = 0.0;
  gint    i;

  for (i = 0; i < n; i++)
    {
      x += face->points[points[i]][0] / n;
      y += face->points[points[i]][1] / n;
    }

  for (i = 0; i < n; i++)
    cairo_line_to (cr,
                   x + (face->points[points[i]][0] - x) * grow,
                   y + (face->points[points[i]][1] - y) * grow);

  cairo_close_path (cr);
}

/*  Returns how soft the edge has to be, in distances of the eyes. Less than 0 if
 *  nothing was drawn.
 */
static gdouble
draw_part (cairo_t             *cr,
           const GimpFace      *face,
           const GimpFaceFrame *frame,
           gint                 job)
{
  gint side, i;

  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 1.0);

  switch (job)
    {
    case GIMP_PORTRAIT_SMOOTH_SKIN:
    case GIMP_PORTRAIT_REDNESS:
    case GIMP_PORTRAIT_SHINE:
    case GIMP_PORTRAIT_FOUNDATION:
      add_ring (cr, face, mesh_oval, G_N_ELEMENTS (mesh_oval), 0.96);
      cairo_fill (cr);

      cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
      for (side = 0; side < 2; side++)
        {
          add_ring (cr, face, mesh_eyes[side],  16, 1.35);
          cairo_fill (cr);
          add_ring (cr, face, mesh_brows[side], 10, 1.15);
          cairo_fill (cr);
        }
      add_ring (cr, face, mesh_lips_out, G_N_ELEMENTS (mesh_lips_out), 1.12);
      cairo_fill (cr);
      return 0.05;

    case GIMP_PORTRAIT_DARK_CIRCLES:
      for (side = 0; side < 2; side++)
        {
          const gint *ring = mesh_eyes[side];

          for (i = 8; i <= 16; i++)
            {
              const gfloat *p = face->points[ring[i % 16]];

              cairo_line_to (cr, p[0] + 0.05 * frame->down[0],
                                 p[1] + 0.05 * frame->down[1]);
            }
          for (i = 16; i >= 8; i--)
            {
              const gfloat *p    = face->points[ring[i % 16]];
              /*  the darkest place is next to the nose  */
              gdouble       deep = 0.20 + 0.22 * sqrt (MAX (sin (G_PI * (i - 8) / 8.0), 0.0));

              cairo_line_to (cr, p[0] + deep * frame->down[0],
                                 p[1] + deep * frame->down[1]);
            }
          cairo_close_path (cr);
          cairo_fill (cr);
        }
      return 0.045;

    case GIMP_PORTRAIT_MASCARA:
      /*  from below the lashes down the cheeks, not over the nose  */
      for (side = 0; side < 2; side++)
        {
          const gint *ring = mesh_eyes[side];
          gdouble     out  = side ? 1.0 : -1.0;

          for (i = 8; i <= 16; i++)
            {
              const gfloat *p = face->points[ring[i % 16]];

              cairo_line_to (cr, p[0] + 0.05 * frame->down[0],
                                 p[1] + 0.05 * frame->down[1]);
            }
          for (i = 16; i >= 8; i--)
            {
              const gfloat *p     = face->points[ring[i % 16]];
              gdouble       round = sin (G_PI * (i - 8) / 8.0);
              gdouble       deep  = 0.70 + 0.50 * sqrt (MAX (round, 0.0));

              cairo_line_to (cr,
                             p[0] + deep * frame->down[0] +
                             0.12 * out * round * frame->right[0],
                             p[1] + deep * frame->down[1] +
                             0.12 * out * round * frame->right[1]);
            }
          cairo_close_path (cr);
          cairo_fill (cr);
        }

      cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
      add_ring (cr, face, mesh_lips_out, G_N_ELEMENTS (mesh_lips_out), 1.10);
      cairo_fill (cr);
      return 0.025;

    case GIMP_PORTRAIT_EYES:
      for (side = 0; side < 2; side++)
        {
          add_ring (cr, face, mesh_eyes[side], 16, 1.0);
          cairo_fill (cr);
        }
      return 0.012;

    case GIMP_PORTRAIT_TEETH:
      {
        const gfloat *top    = face->points[13];
        const gfloat *bottom = face->points[14];
        gdouble       open   = ((bottom[0] - top[0]) * frame->down[0] +
                                (bottom[1] - top[1]) * frame->down[1]) /
                               (frame->size * frame->size);

        if (open < 0.03)
          return -1.0;

        /*  a bit of the lips does not matter, only what looks like teeth gets
         *  whiter
         */
        add_ring (cr, face, mesh_lips_in, G_N_ELEMENTS (mesh_lips_in), 1.08);
        cairo_fill (cr);
      }
      return 0.012;

    case GIMP_PORTRAIT_LIPS:
      cairo_set_fill_rule (cr, CAIRO_FILL_RULE_EVEN_ODD);
      add_ring (cr, face, mesh_lips_out, G_N_ELEMENTS (mesh_lips_out), 1.0);
      add_ring (cr, face, mesh_lips_in,  G_N_ELEMENTS (mesh_lips_in),  0.98);
      cairo_fill (cr);
      return 0.018;

    case GIMP_PORTRAIT_BLUSH:
      for (side = 0; side < 2; side++)
        {
          gdouble x = 0.0;
          gdouble y = 0.0;

          for (i = 0; i < 4; i++)
            {
              x += face->points[mesh_cheeks[side][i]][0] / 4.0;
              y += face->points[mesh_cheeks[side][i]][1] / 4.0;
            }

          /*  a little toward the ear  */
          x += 0.04 * (side ? 1 : -1) * frame->right[0];
          y += 0.04 * (side ? 1 : -1) * frame->right[1];

          cairo_save (cr);
          cairo_translate (cr, x, y);
          cairo_rotate (cr, atan2 (frame->right[1], frame->right[0]) +
                            (side ? -0.45 : 0.45));
          cairo_scale (cr, 0.36 * frame->size, 0.23 * frame->size);
          cairo_arc (cr, 0.0, 0.0, 1.0, 0.0, 2.0 * G_PI);
          cairo_restore (cr);
          cairo_fill (cr);
        }
      return 0.13;

    default:
      return -1.0;
    }
}

/*  Three times the mean of the neighbors, that is nearly a Gaussian blur  */
static void
soften (gfloat  *pixels,
        gint     width,
        gint     height,
        gdouble  sigma)
{
  gint    radius = (gint) RINT (sigma);
  gfloat *tmp;
  gfloat *result;
  gint    i;

  if (radius < 1)
    return;

  tmp    = g_new (gfloat, (gsize) width * height);
  result = g_new (gfloat, (gsize) width * height);

  for (i = 0; i < 3; i++)
    {
      gimp_portrait_mean (pixels, result, tmp, width, height, radius);
      memcpy (pixels, result, sizeof (gfloat) * width * height);
    }

  g_free (tmp);
  g_free (result);
}

/*  Nothing next to the face gets a color, when it looks to the side  */
static void
keep_in_face (gfloat              *pixels,
              const GimpFace      *face,
              const GimpFaceFrame *frame,
              const GeglRectangle *area)
{
  cairo_surface_t *surface;
  cairo_t         *cr;
  const guchar    *drawn;
  gfloat          *oval;
  gint             stride;
  gint             x, y;

  surface = cairo_image_surface_create (CAIRO_FORMAT_A8,
                                        area->width, area->height);
  cr = cairo_create (surface);
  cairo_translate (cr, - area->x, - area->y);
  add_ring (cr, face, mesh_oval, G_N_ELEMENTS (mesh_oval), 0.93);
  cairo_fill (cr);
  cairo_destroy (cr);
  cairo_surface_flush (surface);

  drawn  = cairo_image_surface_get_data (surface);
  stride = cairo_image_surface_get_stride (surface);
  oval   = g_new0 (gfloat, (gsize) area->width * area->height);

  for (y = 0; y < area->height && drawn; y++)
    for (x = 0; x < area->width; x++)
      oval[(gsize) y * area->width + x] = drawn[y * stride + x] / 255.0f;

  soften (oval, area->width, area->height, 0.05 * frame->size);

  for (y = 0; y < area->height; y++)
    for (x = 0; x < area->width; x++)
      pixels[(gsize) y * area->width + x] *= oval[(gsize) y * area->width + x];

  g_free (oval);
  cairo_surface_destroy (surface);
}

gboolean
gimp_image_paint_face_mask (GimpImage *image,
                            GimpLayer *layer,
                            gint       index,
                            gint       portrait_job)
{
  Faces         *faces;
  GimpLayerMask *mask;
  gboolean       painted = FALSE;
  gint           n;
  gint           i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  mask = gimp_layer_get_mask (layer);
  n    = gimp_image_get_n_faces (image);

  if (! mask)
    return FALSE;

  faces = faces_get (image);

  for (i = 0; i < n; i++)
    {
      const GimpFace  *face = &g_array_index (faces->faces, GimpFace, i);
      const Babl      *format = babl_format ("Y float");
      GimpFaceFrame    frame;
      GeglRectangle    area;
      GeglRectangle    place;
      cairo_surface_t *surface;
      cairo_t         *cr;
      gfloat          *pixels;
      gfloat          *old;
      const guchar    *drawn;
      gdouble          softness;
      gsize            k;
      gint             off_x, off_y;
      gint             x, y;

      if ((index != GIMP_ALL_FACES && index != i) ||
          ! get_area (faces, i, &area))
        continue;

      gimp_face_get_frame (face, &frame);

      surface = cairo_image_surface_create (CAIRO_FORMAT_A8,
                                            area.width, area.height);
      cr = cairo_create (surface);
      cairo_translate (cr, - area.x, - area.y);
      softness = draw_part (cr, face, &frame, portrait_job);
      cairo_destroy (cr);
      cairo_surface_flush (surface);
      drawn = cairo_image_surface_get_data (surface);

      gimp_item_get_offset (GIMP_ITEM (mask), &off_x, &off_y);
      place    = area;
      place.x -= off_x;
      place.y -= off_y;

      if (softness >= 0.0 && drawn &&
          place.x >= 0 && place.y >= 0)
        {
          pixels = g_new (gfloat, (gsize) area.width * area.height);
          old    = g_new (gfloat, (gsize) area.width * area.height);

          for (y = 0; y < area.height; y++)
            for (x = 0; x < area.width; x++)
              pixels[(gsize) y * area.width + x] =
                drawn[y * cairo_image_surface_get_stride (surface) + x] / 255.0f;

          soften (pixels, area.width, area.height, softness * frame.size);
          if (portrait_job != GIMP_PORTRAIT_LIPS &&
              portrait_job != GIMP_PORTRAIT_TEETH)
            keep_in_face (pixels, face, &frame, &area);

          gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                           &place, 1.0, format, old,
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
          for (k = 0; k < (gsize) area.width * area.height; k++)
            pixels[k] = MAX (pixels[k], old[k]);

          gimp_drawable_push_undo (GIMP_DRAWABLE (mask),
                                   C_("undo-type", "Choose Area"), NULL,
                                   place.x, place.y, place.width, place.height);
          gegl_buffer_set (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                           &place, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);
          gimp_drawable_update (GIMP_DRAWABLE (mask),
                                place.x, place.y, place.width, place.height);

          g_free (pixels);
          g_free (old);
          painted = TRUE;
        }

      cairo_surface_destroy (surface);
    }

  return painted;
}

/*  Points in the hair, x and y are those of @face, from a point of its mesh. The
 *  second three are for short hair.
 */
#define N_HAIR_POINTS 6

static void
get_hair_points (const GimpFace *face,
                 gdouble        *points)
{
  static const struct
  {
    gint    index;
    gdouble right;
    gdouble down;
  }
  places[N_HAIR_POINTS] =
  {
    { 10, 0.0, -0.36 }, { 103, -0.12, -0.24 }, { 332, 0.12, -0.24 },
    { 10, 0.0, -0.06 }, { 103, -0.08, -0.02 }, { 332, 0.08, -0.02 }
  };
  GimpFaceFrame frame;
  gint          i, c;

  gimp_face_get_frame (face, &frame);

  for (i = 0; i < N_HAIR_POINTS; i++)
    for (c = 0; c < 2; c++)
      points[2 * i + c] = (face->points[places[i].index][c] +
                           places[i].right * frame.right[c] +
                           places[i].down  * frame.down[c]);
}

/*  Selects the hair or the clothes of one person, or of everyone  */
static gboolean
select_part (GimpImage      *image,
             gint            face,
             GimpPersonPart  part,
             const gchar    *undo_desc)
{
  Faces       *faces;
  GimpChannel *selection;
  GeglBuffer  *photo;
  gint         n     = gimp_image_get_n_faces (image);
  gboolean     found = FALSE;
  gint         i;

  faces     = faces_get (image);
  selection = gimp_image_get_mask (image);

  if (! gimp_object_finder_is_available ())
    return FALSE;

  /*  Red hair is where the brown hair was. The finder knows this photo already,
   *  and to look at another one takes seconds.
   */
  photo = get_only_photo (image, FALSE);

  for (i = 0; i < n; i++)
    {
      GeglRectangle  area;
      GeglBuffer    *mask;

      if (face != GIMP_ALL_FACES && face != i)
        continue;

      area = *GEGL_RECTANGLE (0, 0, gimp_image_get_width  (image),
                                    gimp_image_get_height (image));

      mask = gimp_person_part_find (photo ? photo : get_below (faces, &area),
                                    faces->faces, i, part, &area);

      if (! mask)
        continue;

      if (! found)
        gimp_channel_select_buffer (selection, undo_desc, mask,
                                    area.x, area.y, GIMP_CHANNEL_OP_REPLACE,
                                    FALSE, 0.0, 0.0);
      else
        gimp_channel_combine_buffer (selection, mask,
                                     GIMP_CHANNEL_OP_ADD, area.x, area.y);
      found = TRUE;

      g_object_unref (mask);
    }

  g_clear_object (&photo);

  return found;
}

/*  Looks for hair and clothes before somebody clicks on them. Only once for the
 *  same faces, and not in a crowd.
 */
void
gimp_image_prepare_person_parts (GimpImage *image)
{
  Faces      *faces;
  GeglBuffer *photo;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  faces = faces_get (image);

  if (! faces->faces || faces->faces->len < 1 || faces->faces->len > 2 ||
      ! faces->looks || faces->prepared == faces->looks                ||
      ! gimp_object_finder_is_available ())
    return;

  faces->prepared = faces->looks;

  photo = get_only_photo (image, FALSE);

  if (photo)
    {
      gimp_person_parts_prepare (photo, faces->faces);
      g_object_unref (photo);
    }
}

gboolean
gimp_image_select_hair (GimpImage   *image,
                        gint         face,
                        const gchar *undo_desc)
{
  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  return select_part (image, face, GIMP_PERSON_HAIR, undo_desc);
}

gboolean
gimp_image_select_clothes (GimpImage   *image,
                           gint         face,
                           const gchar *undo_desc)
{
  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  return select_part (image, face, GIMP_PERSON_CLOTHES, undo_desc);
}

/*  Every place belongs to the nearest face, compared with how large they are  */
static gint
get_nearest_face (Faces   *faces,
                  gdouble  x,
                  gdouble  y)
{
  gdouble best    = G_MAXDOUBLE;
  gint    nearest = 0;
  guint   i;

  for (i = 0; i < faces->faces->len; i++)
    {
      const GimpFace *face = &g_array_index (faces->faces, GimpFace, i);
      GimpFaceFrame   frame;
      gdouble         distance;

      gimp_face_get_frame (face, &frame);

      /*  from the nose, it is in the middle  */
      distance = hypot (x - face->points[1][0], y - face->points[1][1]) / frame.size;

      if (distance < best)
        {
          best    = distance;
          nearest = i;
        }
    }

  return nearest;
}

/*  How much of the face is in the mask, 1 is a square of one eye distance  */
static gdouble
get_face_weight (Faces     *faces,
                 GimpLayer *layer,
                 gint       index)
{
  const GimpFace *face   = &g_array_index (faces->faces, GimpFace, index);
  GimpLayerMask  *mask   = gimp_layer_get_mask (layer);
  GeglBuffer     *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (mask));
  GimpFaceFrame   frame;
  gfloat         *row;
  gdouble         x1 = G_MAXDOUBLE, x2 = - G_MAXDOUBLE;
  gdouble         y1 = G_MAXDOUBLE, y2 = - G_MAXDOUBLE;
  gdouble         sum = 0.0;
  gint            off_x, off_y;
  gint            left, width;
  gint            step;
  gint            i, x, y;

  gimp_face_get_frame (face, &frame);
  gimp_item_get_offset (GIMP_ITEM (mask), &off_x, &off_y);

  for (i = 0; i < G_N_ELEMENTS (mesh_oval); i++)
    {
      x1 = MIN (x1, face->points[mesh_oval[i]][0]);
      x2 = MAX (x2, face->points[mesh_oval[i]][0]);
      y1 = MIN (y1, face->points[mesh_oval[i]][1]);
      y2 = MAX (y2, face->points[mesh_oval[i]][1]);
    }

  left  = floor (x1);
  width = MAX (1, (gint) ceil (x2) - left);
  step  = MAX (1, (gint) (frame.size / 60.0));
  row   = g_new (gfloat, width);

  for (y = floor (y1); y < y2; y += step)
    {
      gegl_buffer_get (buffer, GEGL_RECTANGLE (left - off_x, y - off_y, width, 1),
                       1.0, babl_format ("Y float"), row,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (x = 0; x < width; x += step)
        if (row[x] > 0.0f &&
            get_nearest_face (faces, left + x, y) == index)
          sum += row[x];
    }

  g_free (row);

  return sum * step * step / (frame.size * frame.size);
}

gboolean
gimp_image_layer_has_face (GimpImage *image,
                           GimpLayer *layer,
                           gint       face,
                           gboolean  *others)
{
  Faces    *faces;
  gdouble  *weights;
  gdouble   most = 0.0;
  gboolean  has  = FALSE;
  gint      n;
  gint      i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  if (others)
    *others = FALSE;

  n     = gimp_image_get_n_known_faces (image);
  faces = faces_get (image);

  if (n == 0 || ! gimp_layer_get_mask (layer))
    return FALSE;

  weights = g_new (gdouble, n);

  for (i = 0; i < n; i++)
    {
      weights[i] = get_face_weight (faces, layer, i);
      most       = MAX (most, weights[i]);
    }

  /*  At least as much as the teeth of a small smile. And a brush can get a
   *  little over the edge of the face next to it.
   */
  for (i = 0; i < n; i++)
    if (weights[i] >= 0.005 && weights[i] > 0.05 * most)
      {
        if (i == face)
          has = TRUE;
        else if (others)
          *others = TRUE;
      }

  g_free (weights);

  return has;
}

gboolean
gimp_image_layer_has_hair (GimpImage *image,
                           GimpLayer *layer,
                           gint       face)
{
  Faces         *faces;
  GimpLayerMask *mask;
  gdouble        points[2 * N_HAIR_POINTS];
  gint           off_x, off_y;
  gint           i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  mask = gimp_layer_get_mask (layer);

  if (! mask || face < 0 || face >= gimp_image_get_n_known_faces (image))
    return FALSE;

  faces = faces_get (image);
  get_hair_points (&g_array_index (faces->faces, GimpFace, face), points);
  gimp_item_get_offset (GIMP_ITEM (mask), &off_x, &off_y);

  for (i = 0; i < N_HAIR_POINTS; i++)
    if (gimp_pickable_get_opacity_at (GIMP_PICKABLE (mask),
                                      (gint) points[2 * i]     - off_x,
                                      (gint) points[2 * i + 1] - off_y) > 0.4)
      return TRUE;

  return FALSE;
}

GimpLayer *
gimp_image_split_face_layer (GimpImage *image,
                             GimpLayer *layer,
                             gint       face)
{
  Faces         *faces;
  GimpLayer     *own;
  GimpLayerMask *old_mask;
  GimpLayerMask *own_mask;
  GeglBuffer    *old_buffer;
  GeglBuffer    *own_buffer;
  const Babl    *format = babl_format ("Y float");
  gfloat        *old_row;
  gfloat        *own_row;
  gboolean       shared;
  gint           off_x, off_y;
  gint           width, height;
  gint           x, y;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_LAYER (layer), NULL);
  g_return_val_if_fail (gimp_layer_get_mask (layer) != NULL, NULL);

  if (face < 0 || face >= gimp_image_get_n_faces (image))
    return layer;

  gimp_image_layer_has_face (image, layer, face, &shared);
  if (! shared)
    return layer;

  faces    = faces_get (image);
  old_mask = gimp_layer_get_mask (layer);

  own = GIMP_LAYER (gimp_item_duplicate (GIMP_ITEM (layer),
                                         G_TYPE_FROM_INSTANCE (layer)));
  gimp_object_set_name (GIMP_OBJECT (own), gimp_object_get_name (layer));
  own_mask = gimp_layer_get_mask (own);

  gimp_item_get_offset (GIMP_ITEM (old_mask), &off_x, &off_y);
  width  = gimp_item_get_width  (GIMP_ITEM (old_mask));
  height = gimp_item_get_height (GIMP_ITEM (old_mask));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               gimp_object_get_name (layer));

  gimp_drawable_push_undo (GIMP_DRAWABLE (old_mask),
                           C_("undo-type", "Choose Area"), NULL,
                           0, 0, width, height);

  old_buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (old_mask));
  own_buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (own_mask));
  old_row    = g_new (gfloat, width);
  own_row    = g_new (gfloat, width);

  for (y = 0; y < height; y++)
    {
      const GeglRectangle rect = { 0, y, width, 1 };

      gegl_buffer_get (old_buffer, &rect, 1.0, format, old_row,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (x = 0; x < width; x++)
        {
          own_row[x] = 0.0f;

          if (old_row[x] > 0.0f &&
              get_nearest_face (faces, x + off_x, y + off_y) == face)
            {
              own_row[x] = old_row[x];
              old_row[x] = 0.0f;
            }
        }

      gegl_buffer_set (old_buffer, &rect, 0, format, old_row, GEGL_AUTO_ROWSTRIDE);
      gegl_buffer_set (own_buffer, &rect, 0, format, own_row, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (old_row);
  g_free (own_row);

  gimp_drawable_update (GIMP_DRAWABLE (old_mask), 0, 0, -1, -1);

  gimp_image_add_layer (image, own, gimp_layer_get_parent (layer),
                        gimp_item_get_index (GIMP_ITEM (layer)), TRUE);

  gimp_image_undo_group_end (image);

  return own;
}

static gint
compare_floats (gconstpointer a,
                gconstpointer b)
{
  gfloat x = *(const gfloat *) a;
  gfloat y = *(const gfloat *) b;

  return (x > y) - (x < y);
}

GeglColor *
gimp_image_get_neck_color (GimpImage *image,
                           gint       index)
{
  enum { N = 24 };

  const GimpFace *face = gimp_image_get_face (image, index);
  Faces          *faces;
  GimpFaceFrame   frame;
  const Babl     *format = babl_format ("CIE Lab alpha float");
  GeglBuffer     *below;
  GeglColor      *color;
  gfloat          skin[3][N * N];
  gfloat          mean[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
  gint            n = 0;
  gint            row, column, c;

  if (! face)
    return NULL;

  faces = faces_get (image);
  gimp_face_get_frame (face, &frame);

  below = get_below (faces, GEGL_RECTANGLE (floor (face->points[152][0] - frame.size) - 1,
                                            floor (face->points[152][1] - frame.size) - 1,
                                            ceil (2.0 * frame.size) + 2,
                                            ceil (2.0 * frame.size) + 2));

  /*  points between the chin and the collar  */
  for (row = 0; row < N; row++)
    for (column = 0; column < N; column++)
      {
        gdouble across = 0.42 * (2.0 * column / (N - 1) - 1.0);
        gdouble down   = 0.22 + 0.38 * row / (N - 1);
        gdouble x      = (face->points[152][0] + across * frame.right[0] +
                          down * frame.down[0]);
        gdouble y      = (face->points[152][1] + across * frame.right[1] +
                          down * frame.down[1]);
        gfloat  lab[4];

        gegl_buffer_sample (below, x, y, NULL, lab, format,
                            GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);

        if (lab[3] < 0.9f || lab[0] < 12.0f || lab[0] > 96.0f ||
            gimp_portrait_is_skin (lab[1], lab[2]) < 0.6f)
          continue;

        for (c = 0; c < 3; c++)
          skin[c][n] = lab[c];
        n++;
      }

  /*  a scarf, a beard, or the edge of the photo  */
  if (n < N * N / 3)
    return NULL;

  for (c = 0; c < 3; c++)
    {
      qsort (skin[c], n, sizeof (gfloat), compare_floats);
      mean[c] = skin[c][n / 2];
    }

  color = gegl_color_new (NULL);
  gegl_color_set_pixel (color, format, mean);

  return color;
}
