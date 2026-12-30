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
 *          tools/generate-botanica-stickers.py
 * rules:   A sticker is a layer like any other. It is drawn as large as it is
 *          needed, and can be moved, resized and turned right away.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | stickers | created
 */

#include "config.h"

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


typedef struct
{
  const gchar *name;
  gint         width;
  gint         height;
  const gchar *svg;
} Sticker;

#include "gimpeasystickers-data.h"
#include "gimpeasystickers-craft.h"
#include "gimpeasystickers-botanica.h"


static const struct
{
  const gchar   *title;
  const Sticker *stickers;
  gint           n_stickers;
  gdouble        size;       /*  of the smaller side of the photo  */
}
groups[] =
{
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

static GdkPixbuf *
easy_sticker_render (const Sticker *sticker,
                     gint           width,
                     gint           height)
{
  GInputStream *stream;
  GdkPixbuf    *pixbuf;
  GError       *error = NULL;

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

  size   = groups[group].size * MIN (gimp_image_get_width  (image),
                                     gimp_image_get_height (image));
  size   = MAX (size, 24.0);

  /*  paper in a large photo takes a second  */
  gimp_set_busy (context->gimp);
  pixbuf = easy_sticker_render (sticker, (gint) size, -1);
  gimp_unset_busy (context->gimp);

  if (! pixbuf)
    return;

  pixbuf = easy_sticker_trim (pixbuf);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Sticker"));
  gimp_image_make_rgb (image);

  layer = gimp_layer_new_from_pixbuf (pixbuf, image,
                                      gimp_image_get_layer_format (image, TRUE),
                                      g_dpgettext2 (NULL, "sticker", sticker->name),
                                      GIMP_OPACITY_OPAQUE,
                                      gimp_image_get_default_new_layer_mode (image));
  gimp_item_set_offset (GIMP_ITEM (layer),
                        (gimp_image_get_width  (image) -
                         gdk_pixbuf_get_width  (pixbuf)) / 2,
                        (gimp_image_get_height (image) -
                         gdk_pixbuf_get_height (pixbuf)) / 2);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_STICKER);
  g_object_unref (pixbuf);

  gimp_image_add_layer (image, layer, NULL, 0, TRUE);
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
  GList *list;

  g_signal_handlers_disconnect_by_func (box, easy_stickers_map, images);

  for (list = images; list; list = g_list_next (list))
    {
      const Sticker *sticker = g_object_get_data (list->data, "sticker");
      gint           scale   = gtk_widget_get_scale_factor (box);
      GdkPixbuf     *pixbuf  = easy_sticker_render (sticker, THUMB_SIZE * scale,
                                                    THUMB_SIZE * scale);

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

      g_object_set_data (G_OBJECT (grid), "heading", heading);
      gtk_box_pack_start (GTK_BOX (box), heading, FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (box), grid, FALSE, FALSE, 0);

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

  return box;
}

/*  Shows only those with @text in their name, in English or in the language that
 *  is used. All with an empty @text. Returns how many there are.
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
      gchar         *known;
      gchar         *folded;

      if (g_object_get_data (G_OBJECT (button), "grid") != grid)
        {
          grid = g_object_get_data (G_OBJECT (button), "grid");
          n    = 0;
        }

      if (gtk_widget_get_parent (button))
        gtk_container_remove (GTK_CONTAINER (grid), button);

      known  = g_strjoin (" ", sticker->name,
                          g_dpgettext2 (NULL, "sticker", sticker->name),
                          groups[group].title, gettext (groups[group].title),
                          NULL);
      folded = g_utf8_casefold (known, -1);

      if (strstr (folded, text))
        {
          gtk_grid_attach (GTK_GRID (grid), button,
                           n % COLUMNS, n / COLUMNS, 1, 1);
          n++;
          total++;
        }

      g_free (folded);
      g_free (known);

      gtk_widget_set_visible (grid, n > 0);
      gtk_widget_set_visible (g_object_get_data (G_OBJECT (grid), "heading"),
                              n > 0);
    }

  return total;
}
