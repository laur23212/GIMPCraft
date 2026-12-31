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
/* gimpimage-split.c — Split screens: a page that is divided between photos.
 *
 * exports: see gimpimage-split.h
 * used_by: app/core/gimpimage-frames.c, app/display/gimpeasysplit.c,
 *          app/display/gimpstudiopages.c
 * related: app/core/gimpsplitlayouts.c has the shapes
 * rules:   Each place is a frame (gimpimage-frames.h) with another mask, so all that
 *          works with frames works here as well. Below them is one layer with the
 *          color, the paper or the film.
 *          When the layout is changed the frames stay, only their masks change. So
 *          no photo gets lost, and each is made from its original again.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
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

#include "gimpadjustmentlayer.h"
#include "gimpcontainer.h"
#include "gimpgrouplayer.h"
#include "gimpimage.h"
#include "gimpimage-frames.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimpitemstack.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimplayermask.h"
#include "gimpsplitlayouts.h"
#include "gimpimage-split.h"

#include "path/gimpvectorlayer.h"

#include "text/gimptextlayer.h"

#include "gimp-intl.h"


#define PAGE_PARASITE "gimpcraft-split"
#define CELL_PARASITE "gimpcraft-split-cell"
#define SPARE         1000   /*  the number of a photo without a place  */


typedef struct
{
  const GimpSplitLayout   *layout;
  const GimpSplitSettings *settings;
  gint                     width;
  gint                     height;
  cairo_surface_t        **surfaces;   /*  one for each cell  */
} Drawing;


/*  helpers  */

static void
write_parasite (GimpLayer   *layer,
                const gchar *name,
                const gchar *text,
                gboolean     push_undo)
{
  GimpParasite *parasite = gimp_parasite_new (name,
                                              GIMP_PARASITE_PERSISTENT |
                                              GIMP_PARASITE_UNDOABLE,
                                              strlen (text) + 1, text);

  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, push_undo);
  gimp_parasite_free (parasite);
}

static gchar *
read_parasite (GimpLayer   *layer,
               const gchar *name)
{
  const GimpParasite *parasite = gimp_item_parasite_find (GIMP_ITEM (layer), name);
  const gchar        *data;
  guint32             size;

  if (! parasite)
    return NULL;

  data = gimp_parasite_get_data (parasite, &size);

  return g_strndup (data, size);
}

/*  -1 if it is not a place of a split screen  */
static gint
get_cell (GimpLayer *layer)
{
  gchar *text;
  gint   cell;

  if (! gimp_layer_is_frame (layer) ||
      ! (text = read_parasite (layer, CELL_PARASITE)))
    return -1;

  cell = CLAMP (atoi (text), 0, 2 * SPARE);
  g_free (text);

  return cell;
}

static void
set_cell (GimpLayer *layer,
          gint       cell)
{
  gchar *text;

  if (get_cell (layer) == cell)
    return;

  text = g_strdup_printf ("%d", cell);
  write_parasite (layer, CELL_PARASITE, text, TRUE);
  g_free (text);
}

static GimpLayer *
find_page (GimpImage *image)
{
  GList *list;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_item_parasite_find (list->data, PAGE_PARASITE))
      return list->data;

  return NULL;
}

static void
write_page (GimpLayer               *page,
            const GimpSplitLayout   *layout,
            const GimpSplitSettings *settings,
            gboolean                 push_undo)
{
  gchar  gap[G_ASCII_DTOSTR_BUF_SIZE];
  gchar  edge[G_ASCII_DTOSTR_BUF_SIZE];
  gchar  round[G_ASCII_DTOSTR_BUF_SIZE];
  gchar *text;

  g_ascii_formatd (gap,   sizeof (gap),   "%.5f", settings->gap);
  g_ascii_formatd (edge,  sizeof (edge),  "%.5f", settings->edge);
  g_ascii_formatd (round, sizeof (round), "%.5f", settings->round);

  text = g_strdup_printf ("%s %s %s %s %06x", layout->id,
                          gap, edge, round, settings->color);
  write_parasite (page, PAGE_PARASITE, text, push_undo);
  g_free (text);
}

static gint
compare_cells (gconstpointer a,
               gconstpointer b)
{
  return get_cell ((GimpLayer *) a) - get_cell ((GimpLayer *) b);
}

/*  in the order of their places, the ones without a place are last  */
static GList *
get_frames (GimpImage *image)
{
  GList *frames = NULL;
  GList *list;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (get_cell (list->data) >= 0)
      frames = g_list_prepend (frames, list->data);

  return g_list_sort (frames, compare_cells);
}

/*  the layer that is seen in the frame, or NULL if there are several  */
static GimpLayer *
get_photo (GimpLayer *frame)
{
  GimpContainer *children = gimp_viewable_get_children (GIMP_VIEWABLE (frame));
  GList         *iter     = gimp_item_stack_get_item_iter (GIMP_ITEM_STACK (children));

  return iter && ! iter->next ? iter->data : NULL;
}

static gboolean
is_empty (GimpLayer *frame)
{
  GimpContainer *children = gimp_viewable_get_children (GIMP_VIEWABLE (frame));
  GimpLayer     *photo    = get_photo (frame);

  return (gimp_container_is_empty (children) ||
          (photo && gimp_layer_is_empty_frame (photo)));
}

/*  The drawings have no transparency, so this is only another order of the bytes.
 *  GEGL takes ten times as long for it
 */
static void
copy_drawing (cairo_surface_t *surface,
              GeglBuffer      *buffer)
{
  gint    width  = cairo_image_surface_get_width  (surface);
  gint    height = cairo_image_surface_get_height (surface);
  gint    stride = cairo_image_surface_get_stride (surface);
  guchar *data;
  gint    x, y;

  cairo_surface_flush (surface);
  data = cairo_image_surface_get_data (surface);

  for (y = 0; y < height; y++)
    {
      guint32 *pixel = (guint32 *) (data + (gsize) y * stride);

      for (x = 0; x < width; x++, pixel++)
        {
          guint32  value = *pixel;
          guint8  *bytes = (guint8 *) pixel;

          bytes[0] = value >> 16;
          bytes[1] = value >> 8;
          bytes[2] = value;
          bytes[3] = 255;
        }
    }

  gegl_buffer_set (buffer, GEGL_RECTANGLE (0, 0, width, height), 0,
                   babl_format ("R'G'B'A u8"), data, stride);
}

/*  what a place looks like that waits for a photo  */
static GimpLayer *
new_placeholder (GimpImage           *image,
                 const GeglRectangle *rect,
                 gint                 cell)
{
  static const gdouble tints[3][3] =
  {
    { 0.86, 0.84, 0.91 }, { 0.80, 0.78, 0.87 }, { 0.90, 0.89, 0.94 }
  };
  const gdouble   *tint = tints[cell % 3];
  GimpLayer       *layer;
  cairo_surface_t *surface;
  cairo_t         *cr;
  gdouble          size = MIN (rect->width, rect->height) * 0.13;

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                        rect->width, rect->height);
  cr = cairo_create (surface);
  cairo_set_source_rgb (cr, tint[0], tint[1], tint[2]);
  cairo_paint (cr);

  /*  a plus says that a click adds something  */
  cairo_translate (cr, rect->width / 2.0, rect->height / 2.0);
  cairo_set_source_rgb (cr, 0.49, 0.16, 0.91);
  cairo_arc (cr, 0, 0, size, 0, 2 * G_PI);
  cairo_fill (cr);
  cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
  cairo_set_line_width (cr, size * 0.17);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_move_to (cr, -size * 0.45, 0);
  cairo_line_to (cr,  size * 0.45, 0);
  cairo_move_to (cr, 0, -size * 0.45);
  cairo_line_to (cr, 0,  size * 0.45);
  cairo_stroke (cr);
  cairo_destroy (cr);

  layer = gimp_layer_new (image, rect->width, rect->height,
                          gimp_image_get_layer_format (image, TRUE),
                          _("Empty Frame"), GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));
  copy_drawing (surface, gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)));
  gimp_item_set_offset (GIMP_ITEM (layer), rect->x, rect->y);

  cairo_surface_destroy (surface);

  return layer;
}

/*  Another place for the photo: what was in the middle stays there, and what was
 *  made larger stays larger
 */
static void
fit_photo (GimpLayer           *photo,
           const GeglRectangle *was,
           const GeglRectangle *rect)
{
  gint    x, y;
  gdouble width  = gimp_item_get_width  (GIMP_ITEM (photo));
  gdouble height = gimp_item_get_height (GIMP_ITEM (photo));
  gdouble zoom, scale;
  gdouble mid_x, mid_y;
  gint    new_x, new_y, new_width, new_height;

  gimp_item_get_offset (GIMP_ITEM (photo), &x, &y);

  mid_x = CLAMP ((was->x + was->width  / 2.0 - x) / width,  0.0, 1.0);
  mid_y = CLAMP ((was->y + was->height / 2.0 - y) / height, 0.0, 1.0);
  zoom  = MIN (width / was->width, height / was->height);
  zoom  = CLAMP (zoom, 1.0, 8.0);

  /*  rounded to a pixel it is not larger  */
  if (zoom < 1.01)
    zoom = 1.0;

  scale      = zoom * MAX (rect->width / width, rect->height / height);
  new_width  = MAX (rect->width,  (gint) ceil (width  * scale - 0.01));
  new_height = MAX (rect->height, (gint) ceil (height * scale - 0.01));
  new_x      = RINT (rect->x + rect->width  / 2.0 - mid_x * new_width);
  new_y      = RINT (rect->y + rect->height / 2.0 - mid_y * new_height);
  new_x      = CLAMP (new_x, rect->x + rect->width  - new_width,  rect->x);
  new_y      = CLAMP (new_y, rect->y + rect->height - new_height, rect->y);

  if (new_width != width || new_height != height)
    gimp_frame_scale_photo (photo, new_width, new_height, new_x, new_y);
  else if (new_x != x || new_y != y)
    gimp_item_translate (GIMP_ITEM (photo), new_x - x, new_y - y, TRUE);
}

static void
draw_cells (gint     index,
            gint     n,
            gpointer data)
{
  Drawing *drawing = data;
  gint     i;

  for (i = index; i < drawing->layout->n_cells; i += n)
    {
      cairo_t *cr;

      drawing->surfaces[i] = cairo_image_surface_create (CAIRO_FORMAT_A8,
                                                         drawing->width,
                                                         drawing->height);
      cr = cairo_create (drawing->surfaces[i]);
      cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
      gimp_split_layout_draw_cell (drawing->layout, drawing->settings, i, cr,
                                   drawing->width, drawing->height);
      cairo_destroy (cr);
      cairo_surface_flush (drawing->surfaces[i]);
    }
}

static void
set_mask (GimpLayer       *frame,
          cairo_surface_t *surface,
          gboolean         push_undo)
{
  GimpDrawable  *mask   = GIMP_DRAWABLE (gimp_layer_get_mask (frame));
  gint           width  = gimp_item_get_width  (GIMP_ITEM (mask));
  gint           height = gimp_item_get_height (GIMP_ITEM (mask));
  gint           stride = cairo_image_surface_get_stride (surface);
  const guchar  *data   = cairo_image_surface_get_data   (surface);
  GeglBuffer    *buffer;
  GeglRectangle  rect;
  gint           x, y;

  gimp_item_get_offset (GIMP_ITEM (mask), &x, &y);

  buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                            gimp_drawable_get_format (mask));

  if (gegl_rectangle_intersect (&rect,
                                GEGL_RECTANGLE (x, y, width, height),
                                GEGL_RECTANGLE (0, 0,
                                                cairo_image_surface_get_width  (surface),
                                                cairo_image_surface_get_height (surface))))
    gegl_buffer_set (buffer,
                     GEGL_RECTANGLE (rect.x - x, rect.y - y, rect.width, rect.height),
                     0, babl_format ("Y u8"),
                     data + (gsize) rect.y * stride + rect.x, stride);

  gimp_drawable_set_buffer (mask, push_undo, _("Split Screen"), buffer);
  g_object_unref (buffer);
}

static void
draw_page (GimpLayer               *page,
           const GimpSplitLayout   *layout,
           const GimpSplitSettings *settings,
           gboolean                 push_undo)
{
  GimpImage       *image  = gimp_item_get_image (GIMP_ITEM (page));
  gint             width  = gimp_image_get_width  (image);
  gint             height = gimp_image_get_height (image);
  cairo_surface_t *surface;
  cairo_t         *cr;
  GeglBuffer      *buffer;

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
  cr      = cairo_create (surface);
  gimp_split_layout_draw_page (layout, settings, cr, width, height);
  cairo_destroy (cr);

  buffer = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                            gimp_drawable_get_format (GIMP_DRAWABLE (page)));
  copy_drawing (surface, buffer);

  gimp_drawable_set_buffer_full (GIMP_DRAWABLE (page), push_undo,
                                 _("Split Screen"), buffer,
                                 GEGL_RECTANGLE (0, 0, 0, 0), TRUE);

  g_object_unref (buffer);
  cairo_surface_destroy (surface);
}

static gboolean
is_plain (GimpLayer *layer)
{
  GeglBuffer    *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  gdouble        scale  = MIN (1.0, 16.0 / MAX (gegl_buffer_get_width  (buffer),
                                                gegl_buffer_get_height (buffer)));
  GeglRectangle  rect   = { 0, 0, };
  guchar         pixels[16 * 16 * 4];
  gint           i;

  rect.width  = CLAMP ((gint) (gegl_buffer_get_width  (buffer) * scale), 1, 16);
  rect.height = CLAMP ((gint) (gegl_buffer_get_height (buffer) * scale), 1, 16);

  gegl_buffer_get (buffer, &rect, scale, babl_format ("R'G'B'A u8"),
                   pixels, rect.width * 4, GEGL_ABYSS_CLAMP);

  for (i = 0; i < rect.width * rect.height * 4; i++)
    if (ABS (pixels[i] - pixels[i % 4]) > 2)
      return FALSE;

  return TRUE;
}

/*  a cut-out figure belongs on the page, not into a rectangle  */
static gboolean
is_opaque (GimpLayer *layer)
{
  GeglBuffer    *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  gdouble        scale  = MIN (1.0, 32.0 / MAX (gegl_buffer_get_width  (buffer),
                                                gegl_buffer_get_height (buffer)));
  GeglRectangle  rect   = { 0, 0, };
  gfloat         alpha[32 * 32];
  gdouble        sum    = 0.0;
  gint           i;

  rect.width  = CLAMP ((gint) (gegl_buffer_get_width  (buffer) * scale), 1, 32);
  rect.height = CLAMP ((gint) (gegl_buffer_get_height (buffer) * scale), 1, 32);

  gegl_buffer_get (buffer, &rect, scale, babl_format ("A float"),
                   alpha, rect.width * sizeof (gfloat), GEGL_ABYSS_CLAMP);

  for (i = 0; i < rect.width * rect.height; i++)
    sum += alpha[i];

  return sum > 0.93 * rect.width * rect.height;
}

/*  all that has to be done after the places were given to the frames  */
static void
update_frames (GimpImage               *image,
               GimpLayer               *page,
               const GimpSplitLayout   *layout,
               const GimpSplitSettings *settings,
               gboolean                 fit,
               gboolean                 push_undo)
{
  GList   *frames  = get_frames (image);
  Drawing  drawing = { layout, settings, };
  GList   *list;
  gint     i;

  drawing.width    = gimp_image_get_width  (image);
  drawing.height   = gimp_image_get_height (image);
  drawing.surfaces = g_new0 (cairo_surface_t *, layout->n_cells);

  gegl_parallel_distribute (layout->n_cells, draw_cells, &drawing);

  draw_page (page, layout, settings, push_undo);

  for (list = frames; list; list = g_list_next (list))
    {
      GimpLayer *frame = list->data;
      gint       cell  = get_cell (frame);

      if (cell >= layout->n_cells)
        {
          if (gimp_item_get_visible (GIMP_ITEM (frame)))
            gimp_item_set_visible (GIMP_ITEM (frame), FALSE, push_undo);
          continue;
        }

      if (fit)
        {
          GimpLayer     *photo = get_photo (frame);
          GeglRectangle  was;
          GeglRectangle  rect;

          gimp_split_layout_get_cell_rect (layout, settings, cell,
                                           drawing.width, drawing.height, &rect);

          gimp_group_layer_suspend_resize (GIMP_GROUP_LAYER (frame), TRUE);

          if (is_empty (frame))
            {
              gimp_image_add_layer (image, new_placeholder (image, &rect, cell),
                                    frame, 0, TRUE);
              if (photo)
                gimp_image_remove_layer (image, photo, TRUE, NULL);
            }
          else if (photo && gimp_frame_get_rect (frame, &was))
            {
              fit_photo (photo, &was, &rect);
            }

          gimp_group_layer_resume_resize (GIMP_GROUP_LAYER (frame), TRUE);
        }

      set_mask (frame, drawing.surfaces[cell], push_undo);

      if (! gimp_item_get_visible (GIMP_ITEM (frame)))
        gimp_item_set_visible (GIMP_ITEM (frame), TRUE, push_undo);
    }

  for (i = 0; i < layout->n_cells; i++)
    cairo_surface_destroy (drawing.surfaces[i]);

  g_free (drawing.surfaces);
  g_list_free (frames);
}

/*  What was chosen stays so, if it can be seen. Takes the list @selected  */
static void
select_again (GimpImage *image,
              GList     *selected,
              GList     *frames)
{
  GList *list;

  for (list = selected; list; )
    {
      GList *next = g_list_next (list);

      if (! gimp_item_is_attached (list->data)               ||
          ! gimp_item_is_visible (list->data)                ||
          gimp_item_parasite_find (list->data, PAGE_PARASITE))
        selected = g_list_delete_link (selected, list);

      list = next;
    }

  if (! selected && frames)
    {
      GimpLayer *photo = get_photo (frames->data);

      selected = g_list_prepend (NULL, photo ? photo : frames->data);
    }

  gimp_image_set_selected_layers (image, selected);
  g_list_free (selected);
}

/*  the photos of the page that wait for a place, the lowest one is first  */
static GList *
find_photos (GimpImage *image)
{
  GList *photos = NULL;
  GList *list;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_image_split_is_photo (list->data))
      photos = g_list_prepend (photos, list->data);

  return photos;
}


/*  public functions  */

gboolean
gimp_image_split_is_photo (GimpLayer *layer)
{
  g_return_val_if_fail (GIMP_IS_LAYER (layer), FALSE);

  return (gimp_item_is_visible (GIMP_ITEM (layer))                              &&
          ! gimp_viewable_get_children (GIMP_VIEWABLE (layer))                  &&
          ! GIMP_IS_ADJUSTMENT_LAYER (layer)                                    &&
          ! gimp_item_is_text_layer (GIMP_ITEM (layer))                         &&
          ! gimp_item_is_vector_layer (GIMP_ITEM (layer))                       &&
          ! gimp_layer_get_mask (layer)                                         &&
          ! gimp_item_parasite_find (GIMP_ITEM (layer), "gimpcraft-photo-job") &&
          ! gimp_item_parasite_find (GIMP_ITEM (layer), PAGE_PARASITE)          &&
          ! gimp_item_parasite_find (GIMP_ITEM (layer), "gimpcraft-picture")    &&
          ! is_plain (layer)                                                    &&
          is_opaque (layer));
}

const GimpSplitLayout *
gimp_image_get_split (GimpImage         *image,
                      GimpSplitSettings *settings)
{
  const GimpSplitLayout *layout = NULL;
  GimpLayer             *page;
  gchar                 *text;
  gchar                **parts;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  page = find_page (image);

  if (! page)
    return NULL;

  text  = read_parasite (page, PAGE_PARASITE);
  parts = g_strsplit (text, " ", -1);

  if (g_strv_length (parts) >= 5)
    {
      layout = gimp_split_layout_find (parts[0]);

      if (layout && settings)
        {
          settings->gap   = CLAMP (g_ascii_strtod (parts[1], NULL), 0.0, 0.3);
          settings->edge  = CLAMP (g_ascii_strtod (parts[2], NULL), 0.0, 0.3);
          settings->round = CLAMP (g_ascii_strtod (parts[3], NULL), 0.0, 0.5);
          settings->color = g_ascii_strtoull (parts[4], NULL, 16) & 0xffffff;
        }
    }

  g_strfreev (parts);
  g_free (text);

  return layout;
}

void
gimp_image_set_split (GimpImage               *image,
                      const GimpSplitLayout   *layout,
                      const GimpSplitSettings *settings,
                      gboolean                 push_undo)
{
  const GimpSplitLayout *old;
  GimpLayer             *page;
  GList                 *selected;
  GList                 *frames;
  GList                 *photos = NULL;
  GList                 *order  = NULL;
  GList                 *list;
  GimpItem              *below;
  gint                   index;
  gint                   i;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (layout != NULL);
  g_return_if_fail (settings != NULL);

  page = find_page (image);
  old  = gimp_image_get_split (image, NULL);

  if (page && old == layout &&
      gimp_item_get_width  (GIMP_ITEM (page)) == gimp_image_get_width  (image) &&
      gimp_item_get_height (GIMP_ITEM (page)) == gimp_image_get_height (image))
    {
      if (push_undo)
        gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC, _("Split Screen"));

      write_page (page, layout, settings, push_undo);
      update_frames (image, page, layout, settings, FALSE, push_undo);

      if (push_undo)
        gimp_image_undo_group_end (image);
      return;
    }

  g_return_if_fail (push_undo);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC, _("Split Screen"));

  selected = g_list_copy (gimp_image_get_selected_layers (image));

  /*  photos first, so that with fewer places it is the empty ones that go  */
  frames = get_frames (image);

  for (list = frames; list; list = g_list_next (list))
    if (! is_empty (list->data))
      order = g_list_append (order, list->data);

  if (! page)
    {
      GList *bottom = g_list_last (gimp_image_get_layer_iter (image));

      photos = find_photos (image);

      gimp_image_make_rgb (image);

      page  = gimp_layer_new (image,
                              gimp_image_get_width  (image),
                              gimp_image_get_height (image),
                              gimp_image_get_layer_format (image, TRUE),
                              _("Split Screen"), GIMP_OPACITY_OPAQUE,
                              gimp_image_get_default_new_layer_mode (image));
      index = gimp_image_get_n_layers (image);

      /*  the white of the page can stay below  */
      if (bottom &&
          ! gimp_viewable_get_children (bottom->data) &&
          ! gimp_item_is_text_layer (bottom->data)    &&
          is_plain (bottom->data))
        index = gimp_item_get_index (bottom->data);
      else
        index = bottom ? gimp_item_get_index (bottom->data) + 1 : 0;

      gimp_image_add_layer (image, page, NULL, index, TRUE);
    }

  index = gimp_item_get_index (GIMP_ITEM (page));

  for (list = photos; list; list = g_list_next (list))
    {
      GimpItem      *item = list->data;
      GeglRectangle  rect;
      GimpLayer     *frame;

      gimp_item_get_offset (item, &rect.x, &rect.y);
      rect.width  = gimp_item_get_width  (item);
      rect.height = gimp_item_get_height (item);

      frame = gimp_image_add_frame (image, &rect, FALSE, list->data);
      order = g_list_append (order, frame);
    }

  for (list = frames; list; list = g_list_next (list))
    if (is_empty (list->data))
      order = g_list_append (order, list->data);

  g_list_free (frames);
  frames = NULL;

  for (list = order, i = 0; list; list = g_list_next (list), i++)
    {
      if (i >= layout->n_cells && is_empty (list->data))
        {
          gimp_image_remove_layer (image, list->data, TRUE, NULL);
        }
      else
        {
          set_cell (list->data, i < layout->n_cells ? i : SPARE + i);
          frames = g_list_append (frames, list->data);
        }
    }

  for (; i < layout->n_cells; i++)
    {
      GeglRectangle  rect;
      GimpLayer     *frame;

      gimp_split_layout_get_cell_rect (layout, settings, i,
                                       gimp_image_get_width  (image),
                                       gimp_image_get_height (image), &rect);
      frame = gimp_image_add_frame (image, &rect, FALSE, NULL);
      set_cell (frame, i);
      frames = g_list_append (frames, frame);
    }

  /*  All of them are directly above the page, the last one is on top: a heart in
   *  the middle is the last one
   */
  for (list = frames, below = GIMP_ITEM (page); list; list = g_list_next (list))
    {
      GimpItem *item = list->data;

      index = gimp_item_get_index (below);

      /*  below it, everything moves up when it leaves its position  */
      if (gimp_item_get_parent (item) == NULL && gimp_item_get_index (item) < index)
        index--;

      gimp_image_reorder_item (image, item, NULL, index, TRUE, NULL);
      below = item;
    }

  gimp_item_set_offset (GIMP_ITEM (page), 0, 0);

  write_page (page, layout, settings, TRUE);
  update_frames (image, page, layout, settings, TRUE, TRUE);

  select_again (image, selected, frames);

  g_list_free (frames);
  g_list_free (photos);
  g_list_free (order);

  gimp_image_undo_group_end (image);
}

void
gimp_image_shuffle_split (GimpImage *image)
{
  const GimpSplitLayout *layout;
  GimpSplitSettings      settings;
  GList                 *frames;
  GList                 *list;
  GList                 *selected;
  gint                  *cells;
  gint                   n, i;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  layout = gimp_image_get_split (image, &settings);

  if (! layout)
    return;

  frames = get_frames (image);
  n      = g_list_length (frames);

  if (n < 2)
    {
      g_list_free (frames);
      return;
    }

  cells = g_new (gint, n);
  for (list = frames, i = 0; list; list = g_list_next (list), i++)
    cells[i] = get_cell (list->data);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC, _("Shuffle Photos"));

  for (list = frames, i = 0; list; list = g_list_next (list), i++)
    set_cell (list->data, cells[(i + 1) % n]);

  selected = g_list_copy (gimp_image_get_selected_layers (image));

  update_frames (image, find_page (image), layout, &settings, TRUE, TRUE);
  select_again (image, selected, frames);

  gimp_image_undo_group_end (image);

  g_free (cells);
  g_list_free (frames);
}

GimpLayer *
gimp_image_get_empty_split_frame (GimpImage *image)
{
  GimpLayer *result = NULL;
  GList     *frames;
  GList     *list;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  /*  the one that was chosen  */
  list = gimp_image_get_selected_layers (image);

  if (list)
    {
      GimpLayer *parent = gimp_layer_get_parent (list->data);

      if (get_cell (list->data) >= 0 && is_empty (list->data))
        return list->data;
      if (parent && get_cell (parent) >= 0 && is_empty (parent))
        return parent;
    }

  frames = get_frames (image);

  for (list = frames; list && ! result; list = g_list_next (list))
    if (gimp_item_is_visible (list->data) && is_empty (list->data))
      result = list->data;

  g_list_free (frames);

  return result;
}

gint
gimp_image_count_split_places (GimpImage *image,
                               gint      *n_used)
{
  GList *frames;
  GList *list;
  gint   n_empty = 0;
  gint   n       = 0;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), 0);

  frames = get_frames (image);

  for (list = frames; list; list = g_list_next (list))
    {
      if (is_empty (list->data))
        n_empty++;
      else
        n++;
    }

  g_list_free (frames);

  if (n_used)
    *n_used = n;

  return n_empty;
}

gint
gimp_image_fill_split (GimpImage *image,
                       GList     *layers)
{
  GimpLayer *frame;
  gint       n = 0;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), 0);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Pictures"));

  while (layers && (frame = gimp_image_get_empty_split_frame (image)))
    {
      GList one = { layers->data, NULL, NULL };

      gimp_frame_set_contents (frame, &one);
      gimp_image_set_selected_layers (image, &one);
      layers = g_list_next (layers);
      n++;
    }

  gimp_image_undo_group_end (image);

  return n;
}

gboolean
gimp_frame_get_split_rect (GimpLayer     *frame,
                           GeglRectangle *rect)
{
  const GimpSplitLayout *layout;
  GimpSplitSettings      settings;
  GimpImage             *image;
  GeglRectangle          now;
  gint                   cell;

  g_return_val_if_fail (GIMP_IS_LAYER (frame), FALSE);
  g_return_val_if_fail (rect != NULL, FALSE);

  cell  = get_cell (frame);
  image = gimp_item_get_image (GIMP_ITEM (frame));

  if (cell < 0 || ! gimp_frame_get_rect (frame, &now))
    return FALSE;

  layout = gimp_image_get_split (image, &settings);

  if (! layout || cell >= layout->n_cells)
    return FALSE;

  gimp_split_layout_get_cell_rect (layout, &settings, cell,
                                   gimp_image_get_width  (image),
                                   gimp_image_get_height (image), rect);

  /*  it was moved away, so it is a frame like others  */
  return gegl_rectangle_contains (rect, &now);
}
