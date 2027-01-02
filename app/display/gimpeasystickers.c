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

/* gimpeasystickers.c — Word balloons and stickers, in Easy Mode.
 *
 * exports: gimp_easy_stickers_new()
 * used_by: app/display/gimpeasypanel.c
 * related: gimpeasystickers-data.h — the drawings, made by
 *          tools/generate-stickers.mjs from those of the Android version,
 *          gimpeasystickers-craft.h — the papercraft and hand-drawn ones, made
 *          by tools/generate-craft-stickers.py
 *          gimpeasystickers-botanica.h — flowers, branches and frames, made by
 *          tools/generate-botanica-stickers.py,
 *          gimpeasystickers-pictures.h — painted things, backgrounds and what
 *          was in the templates, made by design-templates/make-elements.py.
 *          Their pictures are in design-templates/elements
 * rules:   A sticker is a layer like any other. It is drawn as large as it is
 *          needed, and can be moved, resized and turned right away.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | stickers | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"
#include "widgets/gimpdesigns.h"

#include "tools/tools-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitem.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimptoolinfo.h"

#include "tools/tool_manager.h"

#include "gimpeasystickers.h"
#include "gimpstudiopages.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define THUMB_SIZE 48
#define COLUMNS    4
#define FEW        8     /*  so many of a group are shown at first  */

/*  on layers that are a background, to replace it with the next one. The same
 *  as in gimpstudiopages.c
 */
#define BACKGROUND_PARASITE "gimp-studio-background"


typedef enum
{
  STICKER_MIDDLE,
  STICKER_COVER,         /*  the whole page, below everything else    */
  STICKER_FILL,          /*  the same, but in the shape of the page:
                             something at all its edges               */
  STICKER_TOP_LEFT,
  STICKER_TOP,
  STICKER_TOP_RIGHT,
  STICKER_LEFT,
  STICKER_RIGHT,
  STICKER_BOTTOM_LEFT,
  STICKER_BOTTOM,
  STICKER_BOTTOM_RIGHT
} StickerPlace;

#define STICKER_IS_BACKGROUND(s) ((s)->file && ((s)->place == STICKER_COVER || \
                                                (s)->place == STICKER_FILL))

/*  a drawing, or a picture from a file. All after svg is only for these  */
typedef struct
{
  const gchar  *name;
  gint          width;
  gint          height;
  const gchar  *svg;
  const gchar  *file;
  gint          cell;    /*  of thumbs.webp                           */
  StickerPlace  place;
  gdouble       size;    /*  of the smaller side of the photo         */
} Sticker;

#include "gimpeasystickers-data.h"
#include "gimpeasystickers-craft.h"
#include "gimpeasystickers-botanica.h"
#include "gimpeasystickers-pictures.h"


static const struct
{
  const gchar   *title;
  const Sticker *stickers;
  gint           n_stickers;
  gdouble        size;       /*  of the smaller side of the photo  */
}
groups[] =
{
  { N_("Painted flowers"), painted, G_N_ELEMENTS (painted), 0.34 },
  { N_("Flowers for corners and edges"), corners, G_N_ELEMENTS (corners), 0.6 },
  { N_("Wreaths and frames"), wreaths, G_N_ELEMENTS (wreaths), 0.8 },
  { N_("Diplomas and prizes"), honors, G_N_ELEMENTS (honors), 0.36 },
  { N_("University and science"), university, G_N_ELEMENTS (university), 0.36 },
  { N_("Babies"), babies, G_N_ELEMENTS (babies), 0.36 },
  { N_("Birthdays and new homes"), parties, G_N_ELEMENTS (parties), 0.36 },
  { N_("School and kindergarten"), school, G_N_ELEMENTS (school), 0.36 },
  { N_("Products to sell"), goods, G_N_ELEMENTS (goods), 0.36 },
  { N_("Backgrounds"), scenes, G_N_ELEMENTS (scenes), 1.0 },
  { N_("Painted animals and fairies"), animals, G_N_ELEMENTS (animals), 0.4 },
  { N_("Painted things"), things, G_N_ELEMENTS (things), 0.36 },
  { N_("Folk patterns and hearts"), folk, G_N_ELEMENTS (folk), 0.4 },
  { N_("Cheerful drawings"), drawings, G_N_ELEMENTS (drawings), 0.44 },
  { N_("Cut out of photos and old paintings"), real, G_N_ELEMENTS (real), 0.42 },
  { N_("Flowers and more"),  botanica, G_N_ELEMENTS (botanica), 0.34 },
  { N_("Frames and labels"), frames,   G_N_ELEMENTS (frames),   0.86 },
  { N_("Weddings and love"), wedding, G_N_ELEMENTS (wedding), 0.34 },
  { N_("Papercraft"),    paper,    G_N_ELEMENTS (paper),    0.32 },
  { N_("Hand drawn"),    doodles,  G_N_ELEMENTS (doodles),  0.32 },
  { N_("White pen"),     pen,      G_N_ELEMENTS (pen),      0.40 },
  { N_("Word balloons"), balloons, G_N_ELEMENTS (balloons), 0.45 },
  { N_("More stickers"), stickers, G_N_ELEMENTS (stickers), 0.25 },
  { N_("Props"),         props,    G_N_ELEMENTS (props),    0.35 }
};


/*  private functions  */

/*  As large as @width, or so that it covers @width x @height if there are both
 */
static GdkPixbuf *
easy_sticker_load (const Sticker *sticker,
                   gint           width,
                   gint           height)
{
  GdkPixbuf *pixbuf;
  GdkPixbuf *scaled;
  gchar     *name = g_strconcat (sticker->file, ".webp", NULL);
  gdouble    scale;
  gint       w, h;

  pixbuf = gimp_designs_load_element (name);
  g_free (name);

  if (! pixbuf)
    {
      g_printerr ("%s: no picture %s\n", sticker->name, sticker->file);
      return NULL;
    }

  w = gdk_pixbuf_get_width  (pixbuf);
  h = gdk_pixbuf_get_height (pixbuf);

  scale = (gdouble) width / w;
  if (height > 0)
    scale = MAX (scale, (gdouble) height / h);

  if (sticker->place == STICKER_FILL && height > 0)
    {
      scaled = gdk_pixbuf_scale_simple (pixbuf, width, height,
                                        GDK_INTERP_BILINEAR);
      g_object_unref (pixbuf);

      return scaled;
    }

  scaled = gdk_pixbuf_scale_simple (pixbuf,
                                    MAX (1, (gint) ceil (w * scale - 0.001)),
                                    MAX (1, (gint) ceil (h * scale - 0.001)),
                                    GDK_INTERP_BILINEAR);
  g_object_unref (pixbuf);

  if (scaled && height > 0)
    {
      GdkPixbuf *part;

      w = gdk_pixbuf_get_width  (scaled);
      h = gdk_pixbuf_get_height (scaled);

      /*  the ground is at the foot of a scene, and more important than its sky
       */
      part = gdk_pixbuf_new_subpixbuf (scaled,
                                       (w - width) / 2,
                                       (h - height) * 7 / 10,
                                       width, height);
      g_object_unref (scaled);
      scaled = gdk_pixbuf_copy (part);
      g_object_unref (part);
    }

  return scaled;
}

static GdkPixbuf *
easy_sticker_render (const Sticker *sticker,
                     gint           width,
                     gint           height)
{
  GInputStream *stream;
  GdkPixbuf    *pixbuf;
  GError       *error = NULL;

  if (sticker->file)
    return easy_sticker_load (sticker, width, height);

  stream = g_memory_input_stream_new_from_data (sticker->svg,
                                                strlen (sticker->svg), NULL);
  pixbuf = gdk_pixbuf_new_from_stream_at_scale (stream, width, height, TRUE,
                                                NULL, &error);
  g_object_unref (stream);

  if (! pixbuf)
    {
      g_printerr ("%s: %s\n", sticker->name, error->message);
      g_clear_error (&error);
    }

  return pixbuf;
}

/*  Without the empty space around it, so that the handles are at its edges  */
static GdkPixbuf *
easy_sticker_trim (GdkPixbuf *pixbuf)
{
  const guchar *pixels = gdk_pixbuf_read_pixels (pixbuf);
  gint          stride = gdk_pixbuf_get_rowstride (pixbuf);
  gint          width  = gdk_pixbuf_get_width (pixbuf);
  gint          height = gdk_pixbuf_get_height (pixbuf);
  gint          x1 = width, y1 = height, x2 = -1, y2 = -1;
  gint          x, y;
  GdkPixbuf    *part;

  if (! gdk_pixbuf_get_has_alpha (pixbuf))
    return pixbuf;

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      if (pixels[(gsize) y * stride + 4 * x + 3] > 0)
        {
          x1 = MIN (x1, x);
          x2 = MAX (x2, x);
          y1 = MIN (y1, y);
          y2 = MAX (y2, y);
        }

  if (x2 < 0)
    return pixbuf;

  part = gdk_pixbuf_new_subpixbuf (pixbuf, x1, y1, x2 - x1 + 1, y2 - y1 + 1);
  g_object_unref (pixbuf);

  /*  a copy, its rows are next to each other  */
  pixbuf = gdk_pixbuf_copy (part);
  g_object_unref (part);

  return pixbuf;
}

/*  Takes the background of before away. Returns where the new one belongs: in
 *  its place, or above the lowest layer, which is the page or the photo
 */
static gint
easy_sticker_background_position (GimpImage *image)
{
  GList *iter;

  for (iter = gimp_image_get_layer_iter (image); iter; iter = g_list_next (iter))
    if (gimp_item_parasite_find (iter->data, BACKGROUND_PARASITE))
      {
        gint position = gimp_item_get_index (iter->data);

        gimp_image_remove_layer (image, iter->data, TRUE, NULL);

        return position;
      }

  return MAX (0, gimp_image_get_n_layers (image) - 1);
}

static void
easy_sticker_clicked (GtkWidget   *button,
                      GimpContext *context)
{
  const Sticker *sticker = g_object_get_data (G_OBJECT (button), "sticker");
  gint           group   = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                               "group"));
  GimpImage     *image   = gimp_context_get_image (context);
  GimpToolInfo  *tool;
  GimpLayer     *layer;
  GdkPixbuf     *pixbuf;
  GList         *layers;
  gdouble        size;
  gint           width;
  gint           height;
  gint           position = 0;
  gint           x, y;
  gint64         now     = g_get_monotonic_time () / 1000;
  gint64        *last    = g_object_get_data (G_OBJECT (button), "last-click");
  gint           quick;

  if (! image)
    return;

  /*  a double-click is meant as one: two of them exactly on top of each other
   *  look like one, until it is moved
   */
  g_object_get (gtk_widget_get_settings (button),
                "gtk-double-click-time", &quick, NULL);
  if (last && now - *last < quick)
    return;

  last  = g_new (gint64, 1);
  *last = now;
  g_object_set_data_full (G_OBJECT (button), "last-click", last, g_free);

  width  = gimp_image_get_width  (image);
  height = gimp_image_get_height (image);

  size   = (sticker->file ? sticker->size : groups[group].size) * MIN (width, height);
  size   = MAX (size, 24.0);

  /*  along the whole edge, not only as far as the smaller side goes  */
  if (sticker->file && sticker->size >= 1.0)
    size = width;

  /*  paper in a large photo takes a second  */
  gimp_set_busy (context->gimp);
  if (STICKER_IS_BACKGROUND (sticker))
    pixbuf = easy_sticker_render (sticker, width, height);
  else
    pixbuf = easy_sticker_render (sticker, (gint) size, -1);
  gimp_unset_busy (context->gimp);

  if (! pixbuf)
    return;

  if (! sticker->file)
    pixbuf = easy_sticker_trim (pixbuf);

  x = (width  - gdk_pixbuf_get_width  (pixbuf)) / 2;
  y = (height - gdk_pixbuf_get_height (pixbuf)) / 2;

  switch (sticker->place)
    {
    case STICKER_TOP_LEFT:
    case STICKER_LEFT:
    case STICKER_BOTTOM_LEFT:
      x = 0;
      break;

    case STICKER_TOP_RIGHT:
    case STICKER_RIGHT:
    case STICKER_BOTTOM_RIGHT:
      x = width - gdk_pixbuf_get_width (pixbuf);
      break;

    default:
      break;
    }

  switch (sticker->place)
    {
    case STICKER_TOP_LEFT:
    case STICKER_TOP:
    case STICKER_TOP_RIGHT:
      y = 0;
      break;

    case STICKER_BOTTOM_LEFT:
    case STICKER_BOTTOM:
    case STICKER_BOTTOM_RIGHT:
      y = height - gdk_pixbuf_get_height (pixbuf);
      break;

    default:
      break;
    }

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Sticker"));
  gimp_image_make_rgb (image);

  layer = gimp_layer_new_from_pixbuf (pixbuf, image,
                                      gimp_image_get_layer_format (image, TRUE),
                                      g_dpgettext2 (NULL, "sticker", sticker->name),
                                      GIMP_OPACITY_OPAQUE,
                                      gimp_image_get_default_new_layer_mode (image));
  gimp_item_set_offset (GIMP_ITEM (layer), x, y);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_STICKER);
  g_object_unref (pixbuf);

  if (STICKER_IS_BACKGROUND (sticker))
    {
      GimpParasite *parasite = gimp_parasite_new (BACKGROUND_PARASITE,
                                                  GIMP_PARASITE_PERSISTENT,
                                                  2, "1");

      gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, FALSE);
      gimp_parasite_free (parasite);

      /*  it stays there when something in front of it is dragged  */
      gimp_item_set_lock_position (GIMP_ITEM (layer), TRUE, FALSE);

      position = easy_sticker_background_position (image);
    }

  gimp_image_add_layer (image, layer, NULL, position, TRUE);
  gimp_image_undo_group_end (image);

  layers = g_list_prepend (NULL, layer);
  gimp_image_set_selected_layers (image, layers);
  g_list_free (layers);

  /*  it has handles there, and what is clicked next is not turned or pushed
   *  away
   */
  tool = gimp_get_tool_info (context->gimp, "gimp-move-tool");
  if (tool)
    {
      g_object_set (tool->tool_options, "move-current", FALSE, NULL);
      gimp_context_set_tool (context, tool);
    }

  /*  its handles are seen at once, not when the mouse comes  */
  if (gimp_context_get_display (context))
    {
      GimpCoords coords = GIMP_COORDS_DEFAULT_VALUES;

      tool_manager_oper_update_active (context->gimp, &coords, 0, TRUE,
                                       gimp_context_get_display (context));
    }

  gimp_image_flush (image);
}

/*  The drawings are only made when the page is seen the first time  */
static void
easy_stickers_map (GtkWidget *box,
                   GList     *images)
{
  GList     *list;
  GdkPixbuf *thumbs = gimp_designs_load_element ("thumbs.webp");

  g_signal_handlers_disconnect_by_func (box, easy_stickers_map, images);

  for (list = images; list; list = g_list_next (list))
    {
      const Sticker *sticker = g_object_get_data (list->data, "sticker");
      gint           scale   = gtk_widget_get_scale_factor (box);
      GdkPixbuf     *pixbuf  = NULL;

      if (! sticker->file)
        {
          pixbuf = easy_sticker_render (sticker, THUMB_SIZE * scale,
                                        THUMB_SIZE * scale);
        }
      else if (thumbs &&
               (sticker->cell / PICTURE_COLUMNS + 1) * PICTURE_CELL <=
               gdk_pixbuf_get_height (thumbs))
        {
          GdkPixbuf *cell =
            gdk_pixbuf_new_subpixbuf (thumbs,
                                      sticker->cell % PICTURE_COLUMNS * PICTURE_CELL,
                                      sticker->cell / PICTURE_COLUMNS * PICTURE_CELL,
                                      PICTURE_CELL, PICTURE_CELL);

          pixbuf = gdk_pixbuf_scale_simple (cell, THUMB_SIZE * scale,
                                            THUMB_SIZE * scale,
                                            GDK_INTERP_BILINEAR);
          g_object_unref (cell);
        }

      if (pixbuf)
        {
          cairo_surface_t *surface =
            gdk_cairo_surface_create_from_pixbuf (pixbuf, scale,
                                                  gtk_widget_get_window (box));

          gtk_image_set_from_surface (GTK_IMAGE (list->data), surface);
          cairo_surface_destroy (surface);
          g_object_unref (pixbuf);
        }
    }

  g_clear_object (&thumbs);
}

/*  The rest of a group, or only the first ones of it again  */
static void
easy_stickers_more_clicked (GtkWidget *more,
                            GtkWidget *grid)
{
  gboolean open = ! g_object_get_data (G_OBJECT (grid), "open");

  g_object_set_data (G_OBJECT (grid), "open", GINT_TO_POINTER (open));
  gimp_easy_stickers_filter (g_object_get_data (G_OBJECT (grid), "stickers"),
                             "");
}

/*  Pages, in the shape that the other backgrounds of Studio have  */
static void
easy_backgrounds_map (GtkWidget *grid,
                      GList     *images)
{
  GdkPixbuf *thumbs = gimp_designs_load_element ("thumbs.webp");
  GList     *list;

  g_signal_handlers_disconnect_by_func (grid, easy_backgrounds_map, images);

  for (list = images; thumbs && list; list = g_list_next (list))
    {
      const Sticker   *sticker = g_object_get_data (list->data, "sticker");
      gint             scale   = gtk_widget_get_scale_factor (grid);
      gint             width   = PICTURE_CELL * 5 / 8;
      gint             height  = width * 5 / 4;
      GdkPixbuf       *cell;
      GdkPixbuf       *pixbuf;
      cairo_surface_t *surface;

      if ((sticker->cell / PICTURE_COLUMNS + 1) * PICTURE_CELL >
          gdk_pixbuf_get_height (thumbs))
        continue;

      /*  there is a page of 3 x 4 in the middle of the cell  */
      cell = gdk_pixbuf_new_subpixbuf (thumbs,
                                       sticker->cell % PICTURE_COLUMNS * PICTURE_CELL +
                                       (PICTURE_CELL - width) / 2,
                                       sticker->cell / PICTURE_COLUMNS * PICTURE_CELL +
                                       (PICTURE_CELL - height) / 2,
                                       width, height);
      pixbuf  = gdk_pixbuf_scale_simple (cell, 80 * scale, 100 * scale,
                                         GDK_INTERP_BILINEAR);
      surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);

      gtk_image_set_from_surface (GTK_IMAGE (list->data), surface);
      cairo_surface_destroy (surface);
      g_object_unref (pixbuf);
      g_object_unref (cell);
    }

  g_clear_object (&thumbs);
}

static void
easy_stickers_free_buttons (GList *buttons)
{
  g_list_free_full (buttons, g_object_unref);
}


/*  public functions  */

GtkWidget *
gimp_easy_stickers_new (GimpContext *context)
{
  GtkWidget *box;
  GList     *images = NULL;
  GList     *all    = NULL;
  gint       g, i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);

  for (g = 0; g < G_N_ELEMENTS (groups); g++)
    {
      GtkWidget *grid    = gtk_grid_new ();
      GtkWidget *heading = gimp_easy_label_new (gettext (groups[g].title),
                                                "heading");

      gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
      gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
      gtk_grid_set_row_spacing (GTK_GRID (grid), 2);

      g_object_set_data (G_OBJECT (grid), "heading",  heading);
      g_object_set_data (G_OBJECT (grid), "stickers", box);
      gtk_box_pack_start (GTK_BOX (box), heading, FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (box), grid, FALSE, FALSE, 0);

      if (groups[g].n_stickers > FEW)
        {
          GtkWidget *more = gtk_button_new_with_label ("");

          gtk_button_set_relief (GTK_BUTTON (more), GTK_RELIEF_NONE);
          gtk_widget_set_focus_on_click (more, FALSE);
          gtk_widget_set_halign (more, GTK_ALIGN_START);
          gtk_style_context_add_class (gtk_widget_get_style_context (more),
                                       "more");
          g_object_set_data (G_OBJECT (grid), "more", more);
          g_signal_connect_object (more, "clicked",
                                   G_CALLBACK (easy_stickers_more_clicked),
                                   grid, 0);
          gtk_box_pack_start (GTK_BOX (box), more, FALSE, FALSE, 0);
        }

      for (i = 0; i < groups[g].n_stickers; i++)
        {
          const Sticker *sticker = &groups[g].stickers[i];
          GtkWidget     *button  = gtk_button_new ();
          GtkWidget     *image   = gtk_image_new ();

          gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
          gtk_widget_set_focus_on_click (button, FALSE);
          gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                       "thumb");
          gtk_widget_set_tooltip_text (button,
                                       g_dpgettext2 (NULL, "sticker",
                                                     sticker->name));
          gtk_widget_set_size_request (image, THUMB_SIZE, THUMB_SIZE);
          gtk_container_add (GTK_CONTAINER (button), image);
          gtk_grid_attach (GTK_GRID (grid), button, i % COLUMNS, i / COLUMNS, 1, 1);

          g_object_set_data (G_OBJECT (image),  "sticker", (gpointer) sticker);
          g_object_set_data (G_OBJECT (button), "sticker", (gpointer) sticker);
          g_object_set_data (G_OBJECT (button), "group",   GINT_TO_POINTER (g));
          g_object_set_data_full (G_OBJECT (button), "grid",
                                  g_object_ref (grid), g_object_unref);
          all = g_list_prepend (all, g_object_ref (button));
          g_signal_connect_object (button, "clicked",
                                   G_CALLBACK (easy_sticker_clicked),
                                   context, 0);
          gimp_studio_make_draggable (button, context);

          images = g_list_prepend (images, image);
        }
    }

  images = g_list_reverse (images);
  g_object_set_data_full (G_OBJECT (box), "images", images,
                          (GDestroyNotify) g_list_free);
  g_object_set_data_full (G_OBJECT (box), "buttons", g_list_reverse (all),
                          (GDestroyNotify) easy_stickers_free_buttons);
  g_signal_connect_after (box, "map",
                          G_CALLBACK (easy_stickers_map),
                          images);

  gtk_widget_show_all (box);
  gimp_easy_stickers_filter (box, "");

  return box;
}

/*  The painted backgrounds among the elements, for the page "Background"  */
GtkWidget *
gimp_easy_backgrounds_new (GimpContext *context)
{
  GtkWidget *grid;
  GList     *images = NULL;
  gint       n      = 0;
  gint       g, i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);

  for (g = 0; g < G_N_ELEMENTS (groups); g++)
    for (i = 0; i < groups[g].n_stickers; i++)
      {
        const Sticker *sticker = &groups[g].stickers[i];
        const gchar   *name;
        GtkWidget     *button;
        GtkWidget     *image;

        if (! STICKER_IS_BACKGROUND (sticker))
          continue;

        name   = g_dpgettext2 (NULL, "sticker", sticker->name);
        button = gtk_button_new ();
        image  = gtk_image_new ();

        gtk_widget_set_size_request (image, 80, 100);
        gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
        gtk_widget_set_focus_on_click (button, FALSE);
        gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                     "studio-design");
        gtk_container_add (GTK_CONTAINER (button), image);
        gtk_widget_set_tooltip_text (button, name);
        atk_object_set_name (gtk_widget_get_accessible (button), name);

        g_object_set_data (G_OBJECT (image),  "sticker", (gpointer) sticker);
        g_object_set_data (G_OBJECT (button), "sticker", (gpointer) sticker);
        g_object_set_data (G_OBJECT (button), "group",   GINT_TO_POINTER (g));
        g_signal_connect_object (button, "clicked",
                                 G_CALLBACK (easy_sticker_clicked),
                                 context, 0);
        gtk_grid_attach (GTK_GRID (grid), button, n % 3, n / 3, 1, 1);

        images = g_list_prepend (images, image);
        n++;
      }

  images = g_list_reverse (images);
  g_object_set_data_full (G_OBJECT (grid), "images", images,
                          (GDestroyNotify) g_list_free);
  g_signal_connect (grid, "map", G_CALLBACK (easy_backgrounds_map), images);
  gtk_widget_show_all (grid);

  return grid;
}

/*  Shows only those with @text in their name, in English or in the language that
 *  is used. With an empty @text the first ones of each group, or all of it where
 *  this was asked for. Returns how many there are.
 */
gint
gimp_easy_stickers_filter (GtkWidget   *stickers,
                           const gchar *text)
{
  GtkWidget *grid  = NULL;
  GList     *list;
  gint       n     = 0;
  gint       total = 0;

  g_return_val_if_fail (GTK_IS_BOX (stickers), 0);
  g_return_val_if_fail (text != NULL, 0);

  for (list = g_object_get_data (G_OBJECT (stickers), "buttons");
       list;
       list = g_list_next (list))
    {
      GtkWidget     *button  = list->data;
      const Sticker *sticker = g_object_get_data (G_OBJECT (button), "sticker");
      gint           group   = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                                   "group"));
      GtkWidget     *more;
      gchar         *known;

      if (g_object_get_data (G_OBJECT (button), "grid") != grid)
        {
          grid = g_object_get_data (G_OBJECT (button), "grid");
          n    = 0;
        }

      if (gtk_widget_get_parent (button))
        gtk_container_remove (GTK_CONTAINER (grid), button);

      known = g_strjoin (" ", sticker->name,
                         g_dpgettext2 (NULL, "sticker", sticker->name),
                         groups[group].title, gettext (groups[group].title),
                         NULL);

      if (gimp_designs_has_text (known, text))
        {
          if (*text || n < FEW || g_object_get_data (G_OBJECT (grid), "open"))
            gtk_grid_attach (GTK_GRID (grid), button,
                             n % COLUMNS, n / COLUMNS, 1, 1);
          n++;
          total++;
        }

      g_free (known);

      gtk_widget_set_visible (grid, n > 0);
      gtk_widget_set_visible (g_object_get_data (G_OBJECT (grid), "heading"),
                              n > 0);

      more = g_object_get_data (G_OBJECT (grid), "more");
      if (more)
        {
          gchar *label =
            g_object_get_data (G_OBJECT (grid), "open") ?
            g_strdup (_("Show fewer")) :
            g_strdup_printf (_("Show all %d"), groups[group].n_stickers);

          gtk_button_set_label (GTK_BUTTON (more), label);
          gtk_widget_set_visible (more, ! *text);
          g_free (label);
        }
    }

  return total;
}
