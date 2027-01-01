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

/*  of a preview that moves  */
#define PLAY_SECONDS   2.4
#define PLAY_PAUSE     40

/*  the light on metal and glass is too fine for such small letters  */
#define FINER          3


typedef struct
{
  GimpContext *context;
  GimpImage   *image;

  GtkWidget   *box;
  GtkWidget   *buttons[GIMP_TITLE_N_STYLES];
  GtkWidget   *previews[GIMP_TITLE_N_STYLES];
  GtkWidget   *reset;

  PangoContext *pango;

  gint         playing;     /*  the preview that moves, or -1  */
  guint        play_id;
  gint64       play_start;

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
  NC_("title-style", "Elegant"),
  NC_("title-style", "Sticker"),
  NC_("title-style", "Paper"),
  NC_("title-style", "Scrapbook"),
  NC_("title-style", "Torn paper"),
  NC_("title-style", "Ribbon"),
  NC_("title-style", "Marker"),
  NC_("title-style", "Chalk"),
  NC_("title-style", "Doodle"),
  NC_("title-style", "Seventies"),
  NC_("title-style", "Candy"),
  NC_("title-style", "Chrome"),
  NC_("title-style", "Rose gold"),
  NC_("title-style", "Frost"),
  NC_("title-style", "Glitch"),
  NC_("title-style", "Rainbow"),
  NC_("title-style", "Stamp"),
  NC_("title-style", "Carved gold"),
  NC_("title-style", "Gold foil"),
  NC_("title-style", "Liquid metal"),
  NC_("title-style", "Emerald"),
  NC_("title-style", "Glass"),
  NC_("title-style", "Hologram"),
  NC_("title-style", "Marble"),
  NC_("title-style", "Glitter"),
  NC_("title-style", "Galaxy"),
  NC_("title-style", "Lava"),
  NC_("title-style", "Neon sign"),
  NC_("title-style", "Outline"),
  NC_("title-style", "Editorial"),
  NC_("title-style", "Statement"),
  NC_("title-style", "Champagne"),
  NC_("title-style", "Odyssey"),
  NC_("title-style", "Window"),
  NC_("title-style", "Engraved"),
  NC_("title-style", "Contour"),
  NC_("title-style", "Invitation"),
  NC_("title-style", "Horizon"),
  NC_("title-style", "Dusk"),
  NC_("title-style", "Spotlight"),
  NC_("title-style", "Sunbeams"),
  NC_("title-style", "Velocity"),
  NC_("title-style", "Rise"),
  NC_("title-style", "Focus"),
  NC_("title-style", "Stardust"),
  NC_("title-style", "Split"),
  NC_("title-style", "Echo"),
  NC_("title-style", "Tide"),
  NC_("title-style", "Prism"),
  NC_("title-style", "Sparkler"),
  NC_("title-style", "Breeze"),
  NC_("title-style", "Splice"),
  NC_("title-style", "Long shadow"),
  NC_("title-style", "Comic dots"),
  NC_("title-style", "Misprint"),
  NC_("title-style", "Balloon"),
  NC_("title-style", "Varsity"),
  NC_("title-style", "Embroidery"),
  NC_("title-style", "Cross stitch"),
  NC_("title-style", "Pixel"),
  NC_("title-style", "Watercolor"),
  NC_("title-style", "Letterpress"),
  NC_("title-style", "Paper cut"),
  NC_("title-style", "Fluffy"),
  NC_("title-style", "Aura"),
  NC_("title-style", "Light bulbs"),
  NC_("title-style", "Dripping paint"),
  NC_("title-style", "Sketch"),
  NC_("title-style", "Striped sunset"),
  NC_("title-style", "Cookie"),
  NC_("title-style", "Spray paint")
};


/*  as they are shown  */
static const struct
{
  const gchar    *title;
  const gchar    *hint;
  gboolean        night;     /*  larger, on something dark  */
  GimpTitleStyle  styles[12];
  gint            n_styles;
}
groups[] =
{
  { N_("Cinema and magazine"), NULL, TRUE,
    { GIMP_TITLE_STYLE_EDITORIAL, GIMP_TITLE_STYLE_ODYSSEY,
      GIMP_TITLE_STYLE_CHAMPAGNE, GIMP_TITLE_STYLE_STATEMENT,
      GIMP_TITLE_STYLE_WINDOW,   GIMP_TITLE_STYLE_INVITATION,
      GIMP_TITLE_STYLE_DUSK,     GIMP_TITLE_STYLE_CONTOUR,
      GIMP_TITLE_STYLE_HORIZON,  GIMP_TITLE_STYLE_ENGRAVED }, 10 },
  { N_("Sewn, baked and made by hand"), NULL, TRUE,
    { GIMP_TITLE_STYLE_BALLOON, GIMP_TITLE_STYLE_EMBROIDERY,
      GIMP_TITLE_STYLE_VARSITY, GIMP_TITLE_STYLE_CROSS_STITCH,
      GIMP_TITLE_STYLE_COOKIE, GIMP_TITLE_STYLE_FLUFFY,
      GIMP_TITLE_STYLE_PAPERCUT, GIMP_TITLE_STYLE_LETTERPRESS }, 8 },
  { N_("Posters and street"), NULL, TRUE,
    { GIMP_TITLE_STYLE_MARQUEE, GIMP_TITLE_STYLE_AURA,
      GIMP_TITLE_STYLE_STRIPES, GIMP_TITLE_STYLE_SPLICE,
      GIMP_TITLE_STYLE_HALFTONE, GIMP_TITLE_STYLE_MISPRINT,
      GIMP_TITLE_STYLE_SPRAY, GIMP_TITLE_STYLE_DRIP,
      GIMP_TITLE_STYLE_LONG_SHADOW, GIMP_TITLE_STYLE_PIXEL,
      GIMP_TITLE_STYLE_WATERCOLOR, GIMP_TITLE_STYLE_SKETCH }, 12 },
  { N_("In motion"),
    N_("Click on one, then choose the moment you like with the slider below "
       "the photo."), TRUE,
    { GIMP_TITLE_STYLE_SPOTLIGHT, GIMP_TITLE_STYLE_SUNBEAMS,
      GIMP_TITLE_STYLE_VELOCITY, GIMP_TITLE_STYLE_RISE,
      GIMP_TITLE_STYLE_FOCUS,    GIMP_TITLE_STYLE_STARDUST,
      GIMP_TITLE_STYLE_SPLIT,    GIMP_TITLE_STYLE_ECHO,
      GIMP_TITLE_STYLE_TIDE,     GIMP_TITLE_STYLE_PRISM,
      GIMP_TITLE_STYLE_SPARKLER, GIMP_TITLE_STYLE_BREEZE }, 12 },
  { N_("Clean and bold"), NULL, FALSE,
    { GIMP_TITLE_STYLE_CLEAN,    GIMP_TITLE_STYLE_POP,
      GIMP_TITLE_STYLE_ELEGANT,  GIMP_TITLE_STYLE_MOVIE,
      GIMP_TITLE_STYLE_OUTLINE,  GIMP_TITLE_STYLE_LABEL,
      GIMP_TITLE_STYLE_BLOCK,    GIMP_TITLE_STYLE_COMIC,
      GIMP_TITLE_STYLE_SEVENTIES, GIMP_TITLE_STYLE_GLITCH }, 10 },
  { N_("Paper and hand drawn"), NULL, FALSE,
    { GIMP_TITLE_STYLE_STICKER,  GIMP_TITLE_STYLE_PAPER,
      GIMP_TITLE_STYLE_TORN,     GIMP_TITLE_STYLE_RIBBON,
      GIMP_TITLE_STYLE_SCRAPBOOK, GIMP_TITLE_STYLE_STAMP,
      GIMP_TITLE_STYLE_DOODLE,   GIMP_TITLE_STYLE_CHALK,
      GIMP_TITLE_STYLE_MARKER,   GIMP_TITLE_STYLE_BRUSH }, 10 },
  { N_("Bright and glowing"), NULL, FALSE,
    { GIMP_TITLE_STYLE_NEON_SIGN, GIMP_TITLE_STYLE_NEON,
      GIMP_TITLE_STYLE_FROST,    GIMP_TITLE_STYLE_GOLD,
      GIMP_TITLE_STYLE_CANDY,    GIMP_TITLE_STYLE_BUBBLE,
      GIMP_TITLE_STYLE_SUNSET,   GIMP_TITLE_STYLE_RAINBOW }, 8 },
  { N_("Metal, stone and sparkle"), NULL, TRUE,
    { GIMP_TITLE_STYLE_ROYAL,    GIMP_TITLE_STYLE_LIQUID,
      GIMP_TITLE_STYLE_GLASS,    GIMP_TITLE_STYLE_HOLOGRAPHIC,
      GIMP_TITLE_STYLE_FOIL,     GIMP_TITLE_STYLE_MARBLE,
      GIMP_TITLE_STYLE_CHROME,   GIMP_TITLE_STYLE_ROSE_GOLD,
      GIMP_TITLE_STYLE_CRYSTAL,  GIMP_TITLE_STYLE_GLITTER,
      GIMP_TITLE_STYLE_GALAXY,   GIMP_TITLE_STYLE_MOLTEN }, 12 }
};


/*  private functions  */

static const gchar *
get_name (gint i)
{
  return g_dpgettext2 (NULL, "title-style", names[i]);
}

/*  Some are made for capitals  */
static gchar *
get_text (gint         style,
          const gchar *text)
{
  if (gimp_title_style_get_info (style)->capitals)
    return g_utf8_strup (text, -1);

  return g_strdup (text);
}

static gboolean
is_for_the_night (gint style)
{
  gint g, i;

  for (g = 0; g < G_N_ELEMENTS (groups); g++)
    for (i = 0; i < groups[g].n_styles; i++)
      if (groups[g].styles[i] == style)
        return groups[g].night;

  return FALSE;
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
            gchar *text = get_text (i, _("Your title"));

            layer = gimp_image_add_title (titles->image, titles->context,
                                          i, get_name (i), text);
            g_free (text);

            if (layer)
              gimp_easy_start_typing (titles->context, layer);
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
easy_titles_draw (PangoContext *context,
                  gint          style,
                  gint          scale,
                  gboolean      night_time,
                  gdouble       moment)
{
  const GimpTitleStyleInfo *info     = gimp_title_style_get_info (style);
  gint                      width    = PREVIEW_WIDTH  * scale;
  gint                      height   = PREVIEW_HEIGHT * scale;
  gdouble                   size     = (FONT_SIZE * scale * info->size *
                                         (night_time ? 1.2 : 1.0));
  gfloat                   *pixels   = g_new (gfloat, (gsize) width * height * 4);
  GdkPixbuf                *pixbuf;
  PangoLayout              *layout;
  PangoFontDescription     *font;
  PangoAttrList            *attrs;
  PangoRectangle            ink;
  cairo_surface_t          *surface;
  cairo_t                  *cr;
  gchar                    *text;
  gint                      x, y, c;

  surface = cairo_image_surface_create (CAIRO_FORMAT_A8, width, height);
  cr      = cairo_create (surface);
  layout  = pango_layout_new (context);
  font    = pango_font_description_from_string (info->font);
  attrs   = pango_attr_list_new ();

  pango_attr_list_insert (attrs,
                          pango_attr_letter_spacing_new (info->spacing * size *
                                                         PANGO_SCALE));
  pango_layout_set_attributes (layout, attrs);
  text = get_text (style, get_name (style));
  pango_layout_set_text (layout, text, -1);
  g_free (text);

  /*  long names, in other languages  */
  do
    {
      pango_font_description_set_absolute_size (font, size * PANGO_SCALE);
      pango_layout_set_font_description (layout, font);
      pango_layout_get_pixel_extents (layout, &ink, NULL);
      size *= 0.92;
    }
  while (ink.width > (night_time ? 0.88 : 0.78) * width && size > 4.0);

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

  gimp_title_style_render (style, size, moment, pixels, width, height);

  /*  above something like a photo in the evening  */
  pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8, width, height);

  for (y = 0; y < height; y++)
    {
      static const gfloat  evening[2][3] = { { 0.24f, 0.28f, 0.40f },
                                             { 0.42f, 0.36f, 0.42f } };
      static const gfloat  night[2][3]   = { { 0.07f, 0.08f, 0.13f },
                                             { 0.20f, 0.19f, 0.28f } };
      const gfloat        *top    = night_time ? night[0] : evening[0];
      const gfloat        *bottom = night_time ? night[1] : evening[1];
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

/*  @finer is how many times larger it is drawn first  */
static void
easy_titles_show (EasyTitles *titles,
                  gint        style,
                  gint        finer,
                  gdouble     moment)
{
  gint             scale = gtk_widget_get_scale_factor (titles->box);
  GdkPixbuf       *large;
  GdkPixbuf       *pixbuf;
  cairo_surface_t *surface;

  large  = easy_titles_draw (titles->pango, style, scale * finer,
                             is_for_the_night (style), moment);
  pixbuf = gdk_pixbuf_scale_simple (large,
                                    PREVIEW_WIDTH  * scale,
                                    PREVIEW_HEIGHT * scale,
                                    GDK_INTERP_HYPER);
  g_object_unref (large);

  surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);
  gtk_image_set_from_surface (GTK_IMAGE (titles->previews[style]), surface);

  cairo_surface_destroy (surface);
  g_object_unref (pixbuf);
}

static void
easy_titles_draw_all (EasyTitles *titles)
{
  PangoFontMap *fontmap;
  gint          i;

  /*  the fonts of GIMPCraft are known when they are loaded  */
  gimp_data_factory_data_wait (titles->context->gimp->font_factory);

  /*  the font map of the widgets is older, and doesn't have them  */
  fontmap = pango_cairo_font_map_new_for_font_type (CAIRO_FONT_TYPE_FT);
  if (! fontmap)
    fontmap = g_object_ref (pango_cairo_font_map_get_default ());
  titles->pango = pango_font_map_create_context (fontmap);
  g_object_unref (fontmap);

  for (i = 0; i < GIMP_TITLE_N_STYLES; i++)
    easy_titles_show (titles, i, FINER, gimp_title_style_get_info (i)->moment);

  titles->drawn = TRUE;
}

static gboolean
easy_titles_play (gpointer data)
{
  EasyTitles *titles = data;
  gdouble     moment = ((g_get_monotonic_time () - titles->play_start) /
                        (PLAY_SECONDS * G_USEC_PER_SEC));

  easy_titles_show (titles, titles->playing, 2, moment - floor (moment));

  return G_SOURCE_CONTINUE;
}

/*  A look at the whole motion, before one is chosen  */
static gboolean
easy_titles_crossed (GtkWidget        *button,
                     GdkEventCrossing *event,
                     EasyTitles       *titles)
{
  gint i;

  if (titles->play_id)
    {
      g_clear_handle_id (&titles->play_id, g_source_remove);
      easy_titles_show (titles, titles->playing, FINER,
                        gimp_title_style_get_info (titles->playing)->moment);
    }

  if (event->type == GDK_ENTER_NOTIFY && titles->drawn)
    for (i = 0; i < GIMP_TITLE_N_STYLES; i++)
      if (titles->buttons[i] == button)
        {
          titles->playing    = i;
          titles->play_start = g_get_monotonic_time ();
          titles->play_id    = g_timeout_add_full (G_PRIORITY_LOW, PLAY_PAUSE,
                                                   easy_titles_play, titles,
                                                   NULL);
        }

  return FALSE;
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
  g_clear_handle_id (&titles->play_id, g_source_remove);
  g_signal_handlers_disconnect_by_data (titles->context, titles);
  easy_titles_set_image (titles, NULL);
}

static void
easy_titles_free (EasyTitles *titles)
{
  g_clear_object (&titles->pango);
  g_object_unref (titles->context);
  g_free (titles);
}


/*  public functions  */

GtkWidget *
gimp_easy_titles_new (GimpContext *context)
{
  EasyTitles *titles;
  gint        g, i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  titles = g_new0 (EasyTitles, 1);

  titles->context = g_object_ref (context);
  titles->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  g_object_set_data_full (G_OBJECT (titles->box), "gimp-easy-titles", titles,
                          (GDestroyNotify) easy_titles_free);

  for (g = 0; g < G_N_ELEMENTS (groups); g++)
    {
      GtkWidget *grid = gtk_grid_new ();

      gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
      gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
      gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
      gtk_box_pack_start (GTK_BOX (titles->box),
                          gimp_easy_label_new (gettext (groups[g].title),
                                               "heading"),
                          FALSE, FALSE, 0);
      if (groups[g].hint)
        gtk_box_pack_start (GTK_BOX (titles->box),
                            gimp_easy_label_new (gettext (groups[g].hint), NULL),
                            FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (titles->box), grid, FALSE, FALSE, 0);

      for (i = 0; i < groups[g].n_styles; i++)
        {
          GimpTitleStyle  style  = groups[g].styles[i];
          GtkWidget      *button = gtk_toggle_button_new ();

          gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
          gtk_widget_set_focus_on_click (button, FALSE);
          gtk_widget_set_tooltip_text (button, get_name (style));
          gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                       "thumb");

          titles->buttons[style]  = button;
          titles->previews[style] = gtk_image_new ();
          gtk_widget_set_size_request (titles->previews[style],
                                       PREVIEW_WIDTH, PREVIEW_HEIGHT);
          gtk_container_add (GTK_CONTAINER (button), titles->previews[style]);
          gtk_grid_attach (GTK_GRID (grid), button,
                           i % COLUMNS, i / COLUMNS, 1, 1);

          g_signal_connect (button, "toggled",
                            G_CALLBACK (easy_titles_toggled),
                            titles);

          if (gimp_title_style_get_info (style)->moment > 0.0f)
            {
              g_signal_connect (button, "enter-notify-event",
                                G_CALLBACK (easy_titles_crossed),
                                titles);
              g_signal_connect (button, "leave-notify-event",
                                G_CALLBACK (easy_titles_crossed),
                                titles);
            }
        }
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

/*  Its text is selected, so that typing replaces it  */
void
gimp_easy_start_typing (GimpContext *context,
                        GimpLayer   *layer)
{
  Gimp         *gimp      = context->gimp;
  GimpToolInfo *tool_info = gimp_get_tool_info (gimp, "gimp-text-tool");
  GimpDisplay  *display   = gimp_context_get_display (context);
  GimpTool     *tool;

  if (! tool_info || ! display)
    return;

  gimp_context_set_tool (context, tool_info);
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
