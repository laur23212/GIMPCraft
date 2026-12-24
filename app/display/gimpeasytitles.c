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

/* gimpeasytitles.c — The finished titles on the text page of Easy Mode.
 *
 * exports: gimp_easy_titles_new()
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpimage-titles.c adds them,
 *          app/operations/gimptitlestyle.c draws them, also the previews
 * rules:   One click has to be enough: the title is there, and typing replaces
 *          its text.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"
#include "tools/tools-types.h"

#include "operations/gimptitlestyle.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpdatafactory.h"
#include "core/gimpimage.h"
#include "core/gimpimage-titles.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"

#include "text/gimptextlayer.h"

#include "tools/gimptexttool.h"
#include "tools/tool_manager.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpeasytitles.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define PREVIEW_WIDTH  116
#define PREVIEW_HEIGHT 54
#define FONT_SIZE      24.0
#define COLUMNS        2


typedef struct
{
  GimpContext *context;
  GimpImage   *image;

  GtkWidget   *box;
  GtkWidget   *buttons[GIMP_TITLE_N_STYLES];
  GtkWidget   *previews[GIMP_TITLE_N_STYLES];
  GtkWidget   *reset;

  gboolean     updating;
  gboolean     drawn;
} EasyTitles;


static const gchar *names[GIMP_TITLE_N_STYLES] =
{
  NC_("title-style", "Clean"),
  NC_("title-style", "Pop"),
  NC_("title-style", "Neon"),
  NC_("title-style", "Gold"),
  NC_("title-style", "Sunset"),
  NC_("title-style", "Comic"),
  NC_("title-style", "Brush"),
  NC_("title-style", "Label"),
  NC_("title-style", "Movie"),
  NC_("title-style", "Block"),
  NC_("title-style", "Bubble"),
  NC_("title-style", "Elegant")
};


/*  private functions  */

static const gchar *
get_name (gint i)
{
  return g_dpgettext2 (NULL, "title-style", names[i]);
}

/*  The text that is chosen, if it is only one  */
static GimpLayer *
get_selected_text (EasyTitles *titles)
{
  GList *layers;

  if (! titles->image)
    return NULL;

  layers = gimp_image_get_selected_layers (titles->image);

  if (layers && ! layers->next && gimp_item_is_text_layer (layers->data))
    return layers->data;

  return NULL;
}

static void
easy_titles_sync (EasyTitles *titles)
{
  GimpLayer *layer = get_selected_text (titles);
  gint       style = layer ? gimp_layer_get_title_style (layer) : -1;
  gint       i;

  titles->updating = TRUE;

  for (i = 0; i < GIMP_TITLE_N_STYLES; i++)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (titles->buttons[i]),
                                  i == style);

  gtk_widget_set_sensitive (titles->reset, style >= 0);

  titles->updating = FALSE;
}

/*  Its text is selected, so that typing replaces it  */
static void
easy_titles_start_typing (EasyTitles *titles,
                          GimpLayer  *layer)
{
  Gimp         *gimp      = titles->context->gimp;
  GimpToolInfo *tool_info = gimp_get_tool_info (gimp, "gimp-text-tool");
  GimpDisplay  *display   = gimp_context_get_display (titles->context);
  GimpTool     *tool;

  if (! tool_info || ! display)
    return;

  gimp_context_set_tool (titles->context, tool_info);
  tool = tool_manager_get_active (gimp);

  if (GIMP_IS_TEXT_TOOL (tool) &&
      gimp_text_tool_set_layer (GIMP_TEXT_TOOL (tool), layer))
    {
      GtkTextBuffer *buffer = GTK_TEXT_BUFFER (GIMP_TEXT_TOOL (tool)->buffer);
      GtkTextIter    start, end;

      gtk_text_buffer_get_bounds (buffer, &start, &end);
      gtk_text_buffer_select_range (buffer, &start, &end);

      gtk_widget_grab_focus (gimp_display_get_shell (display)->canvas);
    }
}

static void
easy_titles_toggled (GtkWidget  *button,
                     EasyTitles *titles)
{
  gint i;

  if (titles->updating || ! titles->image)
    return;

  for (i = 0; i < GIMP_TITLE_N_STYLES; i++)
    if (titles->buttons[i] == button)
      {
        GimpLayer *layer = get_selected_text (titles);

        if (layer)
          {
            gimp_layer_set_title_style (layer, i, get_name (i));
          }
        else
          {
            layer = gimp_image_add_title (titles->image, titles->context,
                                          i, get_name (i), _("Your title"));
            if (layer)
              easy_titles_start_typing (titles, layer);
          }

        gimp_image_flush (titles->image);
        break;
      }

  easy_titles_sync (titles);
}

static void
easy_titles_reset (GtkWidget  *button,
                   EasyTitles *titles)
{
  GimpLayer *layer = get_selected_text (titles);

  if (layer)
    {
      gimp_layer_set_title_style (layer, -1, NULL);
      gimp_image_flush (titles->image);
    }

  easy_titles_sync (titles);
}

/*  The name of the style, in this style  */
static GdkPixbuf *
easy_titles_draw (EasyTitles *titles,
                  gint        style,
                  gint        scale)
{
  const GimpTitleStyleInfo *info     = gimp_title_style_get_info (style);
  gint                      width    = PREVIEW_WIDTH  * scale;
  gint                      height   = PREVIEW_HEIGHT * scale;
  gdouble                   size     = FONT_SIZE * scale * info->size;
  gfloat                   *pixels   = g_new (gfloat, (gsize) width * height * 4);
  GdkPixbuf                *pixbuf;
  PangoLayout              *layout;
  PangoFontDescription     *font;
  PangoAttrList            *attrs;
  PangoRectangle            ink;
  cairo_surface_t          *surface;
  cairo_t                  *cr;
  gint                      x, y, c;

  surface = cairo_image_surface_create (CAIRO_FORMAT_A8, width, height);
  cr      = cairo_create (surface);
  layout  = gtk_widget_create_pango_layout (titles->box, get_name (style));
  font    = pango_font_description_from_string (info->font);
  attrs   = pango_attr_list_new ();

  pango_attr_list_insert (attrs,
                          pango_attr_letter_spacing_new (info->spacing * size *
                                                         PANGO_SCALE));
  pango_layout_set_attributes (layout, attrs);

  /*  long names, in other languages  */
  do
    {
      pango_font_description_set_absolute_size (font, size * PANGO_SCALE);
      pango_layout_set_font_description (layout, font);
      pango_layout_get_pixel_extents (layout, &ink, NULL);
      size *= 0.92;
    }
  while (ink.width > 0.78 * width && size > 4.0);

  size /= 0.92;

  cairo_move_to (cr,
                 (width  - ink.width)  / 2 - ink.x,
                 (height - ink.height) / 2 - ink.y);
  pango_cairo_show_layout (cr, layout);
  cairo_destroy (cr);
  cairo_surface_flush (surface);

  for (y = 0; y < height; y++)
    {
      const guchar *s = cairo_image_surface_get_data (surface) +
                        y * cairo_image_surface_get_stride (surface);
      gfloat       *p = pixels + (gsize) y * width * 4;

      for (x = 0; x < width; x++, p += 4)
        {
          for (c = 0; c < 3; c++)
            p[c] = ((info->color >> (16 - 8 * c)) & 0xff) / 255.0f;
          p[3] = s[x] / 255.0f;
        }
    }

  gimp_title_style_render (style, size, pixels, width, height);

  /*  above something like a photo in the evening  */
  pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8, width, height);

  for (y = 0; y < height; y++)
    {
      static const gfloat  top[3]    = { 0.24f, 0.28f, 0.40f };
      static const gfloat  bottom[3] = { 0.42f, 0.36f, 0.42f };
      const gfloat        *p = pixels + (gsize) y * width * 4;
      guchar              *d = gdk_pixbuf_get_pixels (pixbuf) +
                               y * gdk_pixbuf_get_rowstride (pixbuf);

      for (x = 0; x < width; x++, p += 4, d += 3)
        for (c = 0; c < 3; c++)
          {
            gfloat v = top[c] + (bottom[c] - top[c]) * y / height;

            v    = v * (1.0f - p[3]) + p[c] * p[3];
            d[c] = (guchar) (CLAMP (v, 0.0f, 1.0f) * 255.0f + 0.5f);
          }
    }

  pango_attr_list_unref (attrs);
  pango_font_description_free (font);
  g_object_unref (layout);
  cairo_surface_destroy (surface);
  g_free (pixels);

  return pixbuf;
}

static void
easy_titles_draw_all (EasyTitles *titles)
{
  gint scale = gtk_widget_get_scale_factor (titles->box);
  gint i;

  /*  the fonts of GIMPCraft are known when they are loaded  */
  gimp_data_factory_data_wait (titles->context->gimp->font_factory);

  for (i = 0; i < GIMP_TITLE_N_STYLES; i++)
    {
      GdkPixbuf       *pixbuf = easy_titles_draw (titles, i, scale);
      cairo_surface_t *surface;

      surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);
      gtk_image_set_from_surface (GTK_IMAGE (titles->previews[i]), surface);

      cairo_surface_destroy (surface);
      g_object_unref (pixbuf);
    }

  titles->drawn = TRUE;
}

static void
easy_titles_layers_changed (GimpImage  *image,
                            EasyTitles *titles)
{
  easy_titles_sync (titles);
}

static void
easy_titles_undo_event (GimpImage     *image,
                        GimpUndoEvent  event,
                        GimpUndo      *undo,
                        EasyTitles    *titles)
{
  if (event == GIMP_UNDO_EVENT_UNDO || event == GIMP_UNDO_EVENT_REDO)
    easy_titles_sync (titles);
}

static void
easy_titles_set_image (EasyTitles *titles,
                       GimpImage  *image)
{
  if (image == titles->image)
    return;

  if (titles->image)
    {
      g_signal_handlers_disconnect_by_data (titles->image, titles);
      g_clear_weak_pointer (&titles->image);
    }

  if (image)
    {
      g_set_weak_pointer (&titles->image, image);
      g_signal_connect (image, "selected-layers-changed",
                        G_CALLBACK (easy_titles_layers_changed),
                        titles);
      g_signal_connect (image, "undo-event",
                        G_CALLBACK (easy_titles_undo_event),
                        titles);
    }
}

static void
easy_titles_image_changed (GimpContext *context,
                           GimpImage   *image,
                           EasyTitles  *titles)
{
  easy_titles_set_image (titles, image);
  easy_titles_sync (titles);
}

static void
easy_titles_map (GtkWidget  *box,
                 EasyTitles *titles)
{
  if (! titles->drawn)
    easy_titles_draw_all (titles);

  easy_titles_set_image (titles, gimp_context_get_image (titles->context));
  easy_titles_sync (titles);
}

static void
easy_titles_destroy (GtkWidget  *box,
                     EasyTitles *titles)
{
  g_signal_handlers_disconnect_by_data (titles->context, titles);
  easy_titles_set_image (titles, NULL);
}

static void
easy_titles_free (EasyTitles *titles)
{
  g_object_unref (titles->context);
  g_free (titles);
}


/*  public functions  */

GtkWidget *
gimp_easy_titles_new (GimpContext *context)
{
  EasyTitles *titles;
  GtkWidget  *grid;
  gint        i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  titles = g_new0 (EasyTitles, 1);

  titles->context = g_object_ref (context);
  titles->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  g_object_set_data_full (G_OBJECT (titles->box), "gimp-easy-titles", titles,
                          (GDestroyNotify) easy_titles_free);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
  gtk_box_pack_start (GTK_BOX (titles->box), grid, FALSE, FALSE, 0);

  for (i = 0; i < GIMP_TITLE_N_STYLES; i++)
    {
      GtkWidget *button = gtk_toggle_button_new ();

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_widget_set_tooltip_text (button, get_name (i));
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "thumb");

      titles->buttons[i]  = button;
      titles->previews[i] = gtk_image_new ();
      gtk_widget_set_size_request (titles->previews[i],
                                   PREVIEW_WIDTH, PREVIEW_HEIGHT);
      gtk_container_add (GTK_CONTAINER (button), titles->previews[i]);
      gtk_grid_attach (GTK_GRID (grid), button, i % COLUMNS, i / COLUMNS, 1, 1);

      g_signal_connect (button, "toggled",
                        G_CALLBACK (easy_titles_toggled),
                        titles);
    }

  titles->reset = gtk_button_new_with_label (_("Back to normal"));
  gtk_widget_set_tooltip_text (titles->reset,
                               _("Takes the style away, the text stays"));
  gtk_widget_set_focus_on_click (titles->reset, FALSE);
  gtk_box_pack_start (GTK_BOX (titles->box), titles->reset, FALSE, FALSE, 0);
  g_signal_connect (titles->reset, "clicked",
                    G_CALLBACK (easy_titles_reset),
                    titles);

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_titles_image_changed),
                    titles);
  g_signal_connect_after (titles->box, "map",
                          G_CALLBACK (easy_titles_map),
                          titles);
  g_signal_connect (titles->box, "destroy",
                    G_CALLBACK (easy_titles_destroy),
                    titles);

  gtk_widget_show_all (titles->box);
  easy_titles_sync (titles);

  return titles->box;
}
