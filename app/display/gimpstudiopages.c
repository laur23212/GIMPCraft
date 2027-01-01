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

/* gimpstudiopages.c — What the side panel of the Studio offers.
 *
 * exports: see gimpstudiopages.h
 * used_by: app/display/gimpeasypanel.c, gimpstudiohome.c, gimpstudiobar.c
 * related: app/widgets/gimpdesigns.c (the templates),
 *          app/display/gimpeasystickers.c, gimpeasytitles.c
 * rules:   One click puts it on the page, chosen and with handles. Nothing has
 *          to be drawn or placed first.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpthumb/gimpthumb.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"
#include "tools/tools-types.h"

#include "config/gimpcoreconfig.h"

#include "core/gimp.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpdocumentlist.h"
#include "core/gimpdrawable-fill.h"
#include "core/gimpfilloptions.h"
#include "core/gimpimage.h"
#include "core/gimpimage-auto-edit.h"
#include "core/gimpimage-duplicate.h"
#include "core/gimpimage-new.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-resize.h"
#include "core/gimpimage-scale.h"
#include "core/gimpimage-titles.h"
#include "core/gimpimage-undo.h"
#include "core/gimpimagefile.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimpsplitlayouts.h"
#include "core/gimpimage-split.h"
#include "core/gimptemplate.h"
#include "core/gimptoolinfo.h"

#include "file/file-open.h"

#include "menus/menus.h"

#include "path/gimppath.h"
#include "path/gimppath-import.h"
#include "path/gimpvectorlayer.h"
#include "path/gimpvectorlayeroptions.h"

#include "text/gimptextlayer.h"

#include "tools/gimptexttool.h"
#include "tools/tool_manager.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpdesigns.h"
#include "widgets/gimptextbuffer.h"
#include "widgets/gimpuimanager.h"
#include "widgets/gimpview.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpeasypanel.h"
#include "gimpeasystickers.h"
#include "gimpeasytitles.h"
#include "gimpeasywidgets.h"
#include "gimpdisplayshell-transform.h"
#include "gimpstudiopages.h"
#include "gimpstudiopictures.h"
#include "gimpstudioshowcase.h"

#include "gimp-intl.h"


#define COLUMN_WIDTH  132
#define SHAPE_SIZE    46
#define N_RECENT      24
#define BLANK_KEY     "gimp-studio-blank"
#define NAME_KEY      "gimp-studio-name"


typedef struct
{
  const gchar *name;
  const gchar *words;   /*  for the search, always English  */
  gdouble      width;   /*  of the page, 1.0 is all of it   */
  gdouble      ratio;   /*  height / width                  */
  const gchar *path;    /*  in a box of 100 x 100           */
} Shape;

static const Shape shapes[] =
{
  { N_("Square"),       "square rectangle box",  0.36, 1.0,
    "M0,0 L100,0 L100,100 L0,100 Z" },
  { N_("Rounded square"), "rounded square rectangle box", 0.36, 1.0,
    "M18,0 L82,0 C92,0 100,8 100,18 L100,82 C100,92 92,100 82,100 L18,100 "
    "C8,100 0,92 0,82 L0,18 C0,8 8,0 18,0 Z" },
  { N_("Circle"),       "circle round oval",     0.36, 1.0,
    "M50,0 C77.6,0 100,22.4 100,50 C100,77.6 77.6,100 50,100 "
    "C22.4,100 0,77.6 0,50 C0,22.4 22.4,0 50,0 Z" },
  { N_("Triangle"),     "triangle",              0.36, 0.87,
    "M50,0 L100,100 L0,100 Z" },
  { N_("Line"),         "line stroke divider",   0.6,  0.018,
    "M0,0 L100,0 L100,100 L0,100 Z" },
  { N_("Banner"),       "banner bar button label pill", 0.6, 0.2,
    "M10,0 L90,0 C95.5,0 100,22.4 100,50 C100,77.6 95.5,100 90,100 L10,100 "
    "C4.5,100 0,77.6 0,50 C0,22.4 4.5,0 10,0 Z" },
  { N_("Arrow"),        "arrow pointer",         0.4,  0.6,
    "M0,33 L60,33 L60,0 L100,50 L60,100 L60,67 L0,67 Z" },
  { N_("Star"),         "star",                  0.36, 0.95,
    "M50,0 L61.8,38.2 L100,38.2 L69.1,61.8 L80.9,100 L50,76.4 L19.1,100 "
    "L30.9,61.8 L0,38.2 L38.2,38.2 Z" },
  { N_("Heart"),        "heart love",            0.36, 0.9,
    "M50,100 C20,72 0,53 0,28 C0,11 12,0 27,0 C37,0 46,6 50,15 "
    "C54,6 63,0 73,0 C88,0 100,11 100,28 C100,53 80,72 50,100 Z" },
  { N_("Speech bubble"), "speech bubble talk chat", 0.4, 0.8,
    "M15,0 L85,0 C93,0 100,8 100,18 L100,57 C100,67 93,75 85,75 L45,75 "
    "L22,100 L25,75 L15,75 C7,75 0,67 0,57 L0,18 C0,8 7,0 15,0 Z" },
  { N_("Diamond"),      "diamond rhombus",       0.36, 1.0,
    "M50,0 L100,50 L50,100 L0,50 Z" },
  { N_("Hexagon"),      "hexagon",               0.36, 0.87,
    "M25,0 L75,0 L100,50 L75,100 L25,100 L0,50 Z" }
};

static const guint32 page_colors[] =
{
  0xffffff, 0xf5f0e8, 0xffe3e8, 0xe9e0ff, 0xdceeff, 0xdff5e3,
  0xfff2c2, 0xffd3b5, 0x7d2ae8, 0x1b6ef3, 0x00a08b, 0xe5484d,
  0xf59f00, 0x3a3f58, 0x5c4033, 0x121317
};


typedef struct
{
  const gchar *name;
  const gchar *svg;     /*  without <svg> and </svg>  */
} StudioBackground;

#include "gimpstudiobackgrounds.h"

#define BACKGROUND_WIDTH  1080
#define BACKGROUND_HEIGHT 1350
#define BACKGROUND_KEY    "gimp-studio-background"


/*  helpers  */

static GimpAction *
studio_find_action (Gimp        *gimp,
                    const gchar *name)
{
  return gimp_ui_manager_find_action (menus_get_image_manager_singleton (gimp),
                                      NULL, name);
}

static void
studio_action_clicked (GtkWidget   *button,
                       GimpContext *context)
{
  GimpAction *action =
    studio_find_action (context->gimp,
                        g_object_get_data (G_OBJECT (button), "action"));

  if (action)
    gimp_action_activate (action);
}

/*  NULL if there is no such action, like when Python is missing  */
static GtkWidget *
studio_action_button_new (GimpContext *context,
                          const gchar *action,
                          const gchar *icon,
                          const gchar *text,
                          gboolean     primary)
{
  GtkWidget *button;
  GtkWidget *box;

  if (! studio_find_action (context->gimp, action))
    return NULL;

  button = gtk_button_new ();
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               primary ? "studio-primary" : "studio-secondary");

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_widget_set_halign (box, GTK_ALIGN_CENTER);
  gtk_container_add (GTK_CONTAINER (button), box);
  gtk_box_pack_start (GTK_BOX (box),
                      gtk_image_new_from_icon_name (icon, GTK_ICON_SIZE_MENU),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), gtk_label_new (text), FALSE, FALSE, 0);

  g_object_set_data (G_OBJECT (button), "action", (gpointer) action);
  g_signal_connect_object (button, "clicked",
                           G_CALLBACK (studio_action_clicked), context, 0);

  return button;
}

static GtkWidget *
studio_search_new (const gchar *text)
{
  GtkWidget *entry = gtk_search_entry_new ();

  gtk_entry_set_placeholder_text (GTK_ENTRY (entry), text);
  gtk_style_context_add_class (gtk_widget_get_style_context (entry),
                               "studio-search");
  g_signal_connect (entry, "stop-search",
                    G_CALLBACK (gtk_entry_set_text), (gpointer) "");

  return entry;
}

/*  What was just added is chosen and can be dragged at once  */
void
gimp_studio_choose_layer (GimpContext *context,
                          GimpImage   *image,
                          GimpLayer   *layer)
{
  GimpToolInfo *tool   = gimp_get_tool_info (context->gimp, "gimp-move-tool");
  GList        *layers = g_list_prepend (NULL, layer);

  gimp_image_set_selected_layers (image, layers);
  g_list_free (layers);

  if (tool)
    {
      g_object_set (tool->tool_options, "move-current", FALSE, NULL);
      gimp_context_set_tool (context, tool);
    }

  /*  the handles are seen at once, not when the mouse comes  */
  if (gimp_context_get_display (context))
    {
      GimpCoords coords = GIMP_COORDS_DEFAULT_VALUES;

      tool_manager_oper_update_active (context->gimp, &coords, 0, TRUE,
                                       gimp_context_get_display (context));
    }

  gimp_image_flush (image);
}

/*  What is added a second time must not hide the first one  */
static void
studio_place (GimpImage *image,
              GimpLayer *layer)
{
  GList *list;
  gint   step = MIN (gimp_image_get_width  (image),
                     gimp_image_get_height (image)) / 25;
  gint   x    = (gimp_image_get_width  (image) -
                 gimp_item_get_width  (GIMP_ITEM (layer))) / 2;
  gint   y    = (gimp_image_get_height (image) -
                 gimp_item_get_height (GIMP_ITEM (layer))) / 2;
  gint   n;

  for (n = 0; n < 8; n++)
    {
      gboolean taken = FALSE;

      for (list = gimp_image_get_layer_iter (image); list; list = list->next)
        {
          gint other_x, other_y;

          if (list->data == layer)
            continue;

          gimp_item_get_offset (list->data, &other_x, &other_y);

          if (ABS (other_x - x) < 3 && ABS (other_y - y) < 3)
            taken = TRUE;
        }

      if (! taken)
        break;

      x += step;
      y += step;
    }

  gimp_item_set_offset (GIMP_ITEM (layer), x, y);
}


/*  the page itself  */

GimpLayer *
gimp_studio_get_plain_page (GimpImage  *image,
                            GeglColor **color)
{
  GList         *last;
  GimpItem      *item;
  GeglRectangle  rect;
  guchar         pixels[16 * 16 * 4];
  gdouble        scale;
  gint           x, y;
  gint           width, height;
  gint           i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  if (color)
    *color = NULL;

  last = g_list_last (gimp_image_get_layer_iter (image));

  if (! last ||
      gimp_viewable_get_children (last->data) ||
      gimp_item_is_text_layer (last->data)    ||
      gimp_item_is_vector_layer (last->data)  ||
      gimp_layer_get_mask (last->data))
    return NULL;

  item = last->data;
  gimp_item_get_offset (item, &x, &y);
  width  = gimp_item_get_width  (item);
  height = gimp_item_get_height (item);

  if (x > 0 || y > 0                                ||
      x + width  < gimp_image_get_width  (image) ||
      y + height < gimp_image_get_height (image))
    return NULL;

  /*  a look at a small version is enough, and quick in large pictures  */
  scale       = MIN (1.0, 16.0 / MAX (width, height));
  rect.x      = 0;
  rect.y      = 0;
  rect.width  = CLAMP ((gint) (width  * scale), 1, 16);
  rect.height = CLAMP ((gint) (height * scale), 1, 16);

  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (item)),
                   &rect, scale, babl_format ("R'G'B'A u8"),
                   pixels, rect.width * 4, GEGL_ABYSS_CLAMP);

  for (i = 1; i < rect.width * rect.height; i++)
    {
      gint c;

      for (c = 0; c < 4; c++)
        if (ABS (pixels[4 * i + c] - pixels[c]) > 1)
          return NULL;
    }

  if (color)
    {
      *color = gegl_color_new (NULL);
      gegl_color_set_pixel (*color, babl_format ("R'G'B'A u8"), pixels);
    }

  return GIMP_LAYER (item);
}

gchar *
gimp_studio_get_design_name (GimpImage *image)
{
  GFile       *file;
  const gchar *name;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  file = gimp_image_get_any_file (image);

  if (file)
    {
      gchar *base = g_file_get_basename (file);
      gchar *dot  = strrchr (base, '.');

      if (dot && dot != base)
        *dot = '\0';

      return base;
    }

  name = g_object_get_data (G_OBJECT (image), NAME_KEY);

  return g_strdup (name ? name : _("Untitled design"));
}

void
gimp_studio_image_set_name (GimpImage   *image,
                            const gchar *name)
{
  g_return_if_fail (GIMP_IS_IMAGE (image));

  /*  a name of a template is never freed, and this is the same key  */
  g_object_set_data (G_OBJECT (image), NAME_KEY,
                     (gpointer) g_intern_string (name));
}

void
gimp_studio_new_page (GimpContext *context,
                      gint         width,
                      gint         height,
                      gdouble      resolution,
                      const gchar *name)
{
  GimpTemplate *template;
  GimpImage    *image;
  GimpDisplay  *display;
  GList        *layers;

  g_return_if_fail (GIMP_IS_CONTEXT (context));

  template = g_object_new (GIMP_TYPE_TEMPLATE,
                           "name",        name,
                           "width",       width,
                           "height",      height,
                           "xresolution", resolution,
                           "yresolution", resolution,
                           "image-type",  GIMP_RGB,
                           "precision",   GIMP_PRECISION_U8_NON_LINEAR,
                           "fill-type",   GIMP_FILL_WHITE,
                           "comment",     NULL,
                           NULL);
  image = gimp_image_new_from_template (context->gimp, template, context);
  g_object_unref (template);

  layers = gimp_image_get_layer_iter (image);
  if (layers)
    gimp_object_set_name (layers->data, _("Page"));

  g_object_set_data (G_OBJECT (image), BLANK_KEY, GINT_TO_POINTER (TRUE));

  display = gimp_create_display (context->gimp, image, gimp_unit_pixel (), 1.0,
                                 NULL);
  g_object_unref (image);

  if (display)
    gimp_context_set_display (context, display);
}

static gboolean
studio_is_blank (GimpImage *image)
{
  return (image                                             &&
          g_object_get_data (G_OBJECT (image), BLANK_KEY) &&
          ! gimp_image_is_dirty (image)                     &&
          ! gimp_image_get_file (image));
}

void
gimp_studio_resize_copy (GimpContext *context,
                         gint         width,
                         gint         height)
{
  GimpImage *image;
  GimpImage *copy;
  GimpLayer *bottom = NULL;
  GList     *last;
  gdouble    scale;
  gint       new_width, new_height;

  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (width > 0 && height > 0);

  image = gimp_context_get_image (context);
  if (! image)
    return;

  gimp_set_busy (context->gimp);

  copy = gimp_image_duplicate (image);
  gimp_image_undo_disable (copy);
  gimp_image_make_rgb (copy);

  scale      = MIN ((gdouble) width  / gimp_image_get_width  (copy),
                    (gdouble) height / gimp_image_get_height (copy));
  new_width  = MAX (1, RINT (gimp_image_get_width  (copy) * scale));
  new_height = MAX (1, RINT (gimp_image_get_height (copy) * scale));

  /*  what fills the page now also has to fill the new one  */
  last = g_list_last (gimp_image_get_layer_iter (copy));
  if (last && ! gimp_viewable_get_children (last->data) &&
      ! gimp_item_is_text_layer (last->data))
    {
      gint x, y;

      gimp_item_get_offset (last->data, &x, &y);

      if (x <= 0 && y <= 0 &&
          x + gimp_item_get_width  (last->data) >= gimp_image_get_width  (copy) &&
          y + gimp_item_get_height (last->data) >= gimp_image_get_height (copy))
        bottom = last->data;
    }

  gimp_image_scale (copy, new_width, new_height,
                    context->gimp->config->interpolation_type, NULL);
  gimp_image_resize (copy, context, width, height,
                     (width - new_width) / 2, (height - new_height) / 2, NULL);

  if (bottom)
    {
      gdouble cover = MAX ((gdouble) width  / gimp_item_get_width  (GIMP_ITEM (bottom)),
                           (gdouble) height / gimp_item_get_height (GIMP_ITEM (bottom)));
      gint    w     = ceil (gimp_item_get_width  (GIMP_ITEM (bottom)) * cover);
      gint    h     = ceil (gimp_item_get_height (GIMP_ITEM (bottom)) * cover);

      gimp_item_scale (GIMP_ITEM (bottom), w, h,
                       (width - w) / 2, (height - h) / 2,
                       context->gimp->config->interpolation_type, NULL);
    }

  gimp_image_undo_enable (copy);

  gimp_unset_busy (context->gimp);

  gimp_create_display (context->gimp, copy, gimp_unit_pixel (), 1.0, NULL);
  g_object_unref (copy);
}


/*  pictures  */

void
gimp_studio_add_picture (GimpContext *context,
                         GFile       *file)
{
  GimpImage         *image;
  GimpPDBStatusType  status;
  GError            *error = NULL;
  GList             *layers;
  GimpLayer         *layer;

  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (G_IS_FILE (file));

  /*  "Replace" was clicked before  */
  if (gimp_studio_showcase_take (context, file))
    return;

  image = gimp_context_get_image (context);

  gimp_set_busy (context->gimp);

  if (! image)
    {
      file_open_with_display (context->gimp, context, NULL, file, FALSE,
                              NULL, &status, &error);
      gimp_unset_busy (context->gimp);
    }
  else
    {
      layers = file_open_layers (context->gimp, context, NULL,
                                 image, TRUE, FALSE,
                                 file, GIMP_RUN_NONINTERACTIVE, NULL,
                                 &status, &error);
      gimp_unset_busy (context->gimp);

      if (layers)
        {
          gdouble scale;
          gint    index;

          layer = layers->data;

          if (gimp_image_get_empty_split_frame (image))
            {
              gimp_image_fill_split (image, layers);
              gimp_studio_choose_layer (context, image, layer);
              g_list_free (layers);
              return;
            }

          /*  a photo of a phone is much larger than a post  */
          scale = MIN (1.0,
                       MIN (0.8 * gimp_image_get_width  (image) /
                            gimp_item_get_width  (GIMP_ITEM (layer)),
                            0.8 * gimp_image_get_height (image) /
                            gimp_item_get_height (GIMP_ITEM (layer))));

          gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                                       C_("undo-type", "Add Picture"));

          index = gimp_image_get_index_above_effects (image);
          gimp_image_add_layer (image, layer, NULL, MAX (index, 0), TRUE);

          if (scale < 1.0)
            gimp_item_scale_by_origin (GIMP_ITEM (layer),
                                       MAX (1, RINT (scale * gimp_item_get_width  (GIMP_ITEM (layer)))),
                                       MAX (1, RINT (scale * gimp_item_get_height (GIMP_ITEM (layer)))),
                                       context->gimp->config->interpolation_type,
                                       NULL, FALSE);

          studio_place (image, layer);
          gimp_image_undo_group_end (image);

          gimp_studio_choose_layer (context, image, layer);
          g_list_free (layers);
        }
    }

  if (error)
    {
      gimp_message (context->gimp, NULL, GIMP_MESSAGE_ERROR,
                    _("This picture could not be opened: %s"), error->message);
      g_clear_error (&error);
    }
}

typedef struct
{
  GimpContext *context;
  GtkWidget   *box;
  GtkWidget   *cut;    /*  what can be done with the chosen picture  */
  GtkWidget   *own;    /*  not seen while there are results          */
  GtkWidget   *note;   /*  what a click does, while one is replaced  */
  GtkWidget   *grid;
  GtkWidget   *none;
} Uploads;

static gboolean
studio_is_picture (GimpImagefile *imagefile)
{
  static const gchar * const endings[] =
  {
    ".jpg", ".jpeg", ".png", ".webp", ".gif", ".svg", ".heic", ".heif",
    ".avif", ".tif", ".tiff", ".bmp", ".jxl"
  };

  gchar    *name  = g_ascii_strdown (gimp_object_get_name (imagefile), -1);
  gboolean  found = FALSE;
  gint      i;

  for (i = 0; i < G_N_ELEMENTS (endings) && ! found; i++)
    found = g_str_has_suffix (name, endings[i]);

  g_free (name);

  if (found)
    {
      GFile *file = gimp_imagefile_get_file (imagefile);

      found = file && g_file_is_native (file) &&
              g_file_query_exists (file, NULL);
    }

  return found;
}

static void
uploads_picture_clicked (GtkWidget *button,
                         Uploads   *uploads)
{
  gimp_studio_add_picture (uploads->context,
                           g_object_get_data (G_OBJECT (button), "file"));
}

static void
uploads_picture_loaded (GObject      *stream,
                        GAsyncResult *result,
                        gpointer      data)
{
  GtkImage  *image  = data;
  GdkPixbuf *loaded = gdk_pixbuf_new_from_stream_finish (result, NULL);

  if (loaded)
    {
      GdkPixbuf       *pixbuf = gdk_pixbuf_apply_embedded_orientation (loaded);
      gint             scale  = gtk_widget_get_scale_factor (GTK_WIDGET (image));
      cairo_surface_t *surface;

      surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);
      gtk_image_set_from_surface (image, surface);

      cairo_surface_destroy (surface);
      g_object_unref (pixbuf);
      g_object_unref (loaded);
    }

  g_object_unref (image);
}

/*  Pictures which came from a camera or the web have no preview yet  */
static GtkWidget *
uploads_view_new (Uploads       *uploads,
                  GimpImagefile *imagefile)
{
  GimpThumbnail    *thumbnail = gimp_imagefile_get_thumbnail (imagefile);
  GFile            *file      = gimp_imagefile_get_file (imagefile);
  GFileInputStream *stream;
  GtkWidget        *image;
  gint              scale;

  if (gimp_thumbnail_peek_thumb (thumbnail, GIMP_THUMB_SIZE_LARGE) ==
      GIMP_THUMB_STATE_OK                                    ||
      g_str_has_suffix (gimp_object_get_name (imagefile), ".xcf") ||
      ! g_file_is_native (file)                              ||
      ! (stream = g_file_read (file, NULL, NULL)))
    {
      return gimp_view_new_full (uploads->context, GIMP_VIEWABLE (imagefile),
                                 COLUMN_WIDTH - 12, 84, 0, FALSE, FALSE, FALSE);
    }

  image = gtk_image_new_from_icon_name ("gimp-image", GTK_ICON_SIZE_DND);
  gtk_widget_set_size_request (image, COLUMN_WIDTH - 12, 84);
  scale = gtk_widget_get_scale_factor (uploads->grid);

  /*  this reads the picture in another thread  */
  gdk_pixbuf_new_from_stream_at_scale_async (G_INPUT_STREAM (stream),
                                             (COLUMN_WIDTH - 12) * scale,
                                             84 * scale, TRUE, NULL,
                                             uploads_picture_loaded,
                                             g_object_ref_sink (image));
  g_object_unref (stream);

  return image;
}

static void
uploads_fill (Uploads *uploads)
{
  Gimp  *gimp = uploads->context->gimp;
  GList *list;
  gint   n    = 0;

  gtk_container_foreach (GTK_CONTAINER (uploads->grid),
                         (GtkCallback) gtk_widget_destroy, NULL);

  for (list = GIMP_LIST (gimp->documents)->queue->head;
       list && n < N_RECENT;
       list = g_list_next (list))
    {
      GtkWidget *button;
      gchar     *name;

      if (! studio_is_picture (list->data))
        continue;

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "thumb");

      name = g_path_get_basename (gimp_file_get_utf8_name (gimp_imagefile_get_file (list->data)));
      gtk_widget_set_tooltip_text (button, name);
      g_free (name);

      gtk_container_add (GTK_CONTAINER (button),
                         uploads_view_new (uploads, list->data));

      g_object_set_data_full (G_OBJECT (button), "file",
                              g_object_ref (gimp_imagefile_get_file (list->data)),
                              g_object_unref);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (uploads_picture_clicked), uploads);
      gimp_studio_make_draggable (button, uploads->context);

      gtk_grid_attach (GTK_GRID (uploads->grid), button, n % 2, n / 2, 1, 1);
      n++;
    }

  gtk_widget_show_all (uploads->grid);
  gtk_widget_set_visible (uploads->none, n == 0);
}

static void
uploads_chosen (GSList   *files,
                gpointer  data)
{
  Uploads *uploads = data;
  GSList  *list;

  for (list = files; list; list = g_slist_next (list))
    {
      GimpImagefile *imagefile;

      gimp_studio_add_picture (uploads->context, list->data);

      /*  so that it can be used again, like everything that was opened  */
      imagefile = gimp_document_list_add_file (GIMP_DOCUMENT_LIST (uploads->context->gimp->documents),
                                               list->data, NULL);
      if (imagefile)
        gimp_imagefile_create_thumbnail_weak (imagefile, uploads->context, NULL,
                                              256, TRUE);
    }

  uploads_fill (uploads);
}

static void
uploads_clicked (GtkWidget *button,
                 Uploads   *uploads)
{
  gimp_easy_choose_picture (button, _("Choose a picture for your design"),
                            uploads_chosen, uploads);
}

static void
uploads_free (Uploads *uploads)
{
  g_object_unref (uploads->context);
  g_free (uploads);
}

static void
uploads_remove_background (GtkWidget *button)
{
  GtkWidget *widget;

  for (widget = button; widget; widget = gtk_widget_get_parent (widget))
    if (g_object_get_data (G_OBJECT (widget), "gimp-easy-panel"))
      {
        gimp_easy_panel_remove_background (widget);
        return;
      }
}

static void
uploads_select_subject (GtkWidget *button,
                        Uploads   *uploads)
{
  GimpImage  *image  = gimp_context_get_image (uploads->context);
  GimpAction *action = studio_find_action (uploads->context->gimp,
                                           "select-subject");

  if (! image || ! action)
    return;

  gimp_easy_select_photo (image);
  gimp_action_activate (action);
}

static void
uploads_update (gpointer data)
{
  Uploads   *uploads = data;
  GimpImage *image   = gimp_context_get_image (uploads->context);
  gboolean   replace = gimp_studio_showcase_is_active (image);

  gtk_widget_set_visible (uploads->cut,  image != NULL && ! replace);
  gtk_widget_set_visible (uploads->note, replace);
}

static void
uploads_image_changed (GimpContext *context,
                       GimpImage   *image,
                       GtkWidget   *box)
{
  uploads_update (g_object_get_data (G_OBJECT (box), "uploads"));
}

static GtkWidget *
uploads_cut_button_new (const gchar *text,
                        const gchar *tooltip)
{
  GtkWidget *button = gtk_button_new_with_label (text);

  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-secondary");
  gtk_widget_set_tooltip_text (button, tooltip);

  return button;
}

GtkWidget *
gimp_studio_uploads_new (GimpContext *context)
{
  Uploads   *uploads;
  GtkWidget *button;
  GtkWidget *box;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  uploads = g_new0 (Uploads, 1);
  uploads->context = g_object_ref (context);
  uploads->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  g_object_set_data_full (G_OBJECT (uploads->box), "uploads", uploads,
                          (GDestroyNotify) uploads_free);

  button = gtk_button_new ();
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-primary");
  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_widget_set_halign (box, GTK_ALIGN_CENTER);
  gtk_container_add (GTK_CONTAINER (button), box);
  gtk_box_pack_start (GTK_BOX (box),
                      gtk_image_new_from_icon_name (GIMP_ICON_DOCUMENT_OPEN,
                                                    GTK_ICON_SIZE_MENU),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), gtk_label_new (_("Add a picture")),
                      FALSE, FALSE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (uploads_clicked), uploads);
  gtk_box_pack_start (GTK_BOX (uploads->box), button, FALSE, FALSE, 0);

  uploads->note = gimp_studio_showcase_note_new ();
  gtk_box_pack_start (GTK_BOX (uploads->box), uploads->note, FALSE, FALSE, 0);

  /*  what one does most with a picture that was added  */
  uploads->cut = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_set_homogeneous (GTK_BOX (uploads->cut), TRUE);
  gtk_box_pack_start (GTK_BOX (uploads->box), uploads->cut, FALSE, FALSE, 0);

  button = uploads_cut_button_new (_("Remove background"),
                                   _("One click: finds the main subject of the chosen "
                                     "picture and hides everything else"));
  g_signal_connect (button, "clicked",
                    G_CALLBACK (uploads_remove_background), NULL);
  gtk_box_pack_start (GTK_BOX (uploads->cut), button, TRUE, TRUE, 0);

  button = uploads_cut_button_new (_("Select subject"),
                                   _("Selects the person, the animal or the thing in "
                                     "the chosen picture"));
  g_signal_connect (button, "clicked",
                    G_CALLBACK (uploads_select_subject), uploads);
  gtk_box_pack_start (GTK_BOX (uploads->cut), button, TRUE, TRUE, 0);

  gtk_widget_show_all (uploads->cut);
  gtk_widget_set_no_show_all (uploads->cut, TRUE);
  g_signal_connect_object (context, "image-changed",
                           G_CALLBACK (uploads_image_changed), uploads->box,
                           G_CONNECT_AFTER);
  gimp_studio_showcase_watch (G_OBJECT (uploads->box), uploads_update, uploads);
  uploads_update (uploads);

  uploads->own = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);

  button = gimp_studio_pictures_new (context, uploads->own,
                                     uploads_remove_background);
  if (button)
    gtk_box_pack_start (GTK_BOX (uploads->box), button, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (uploads->box), uploads->own, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (uploads->own),
                      gimp_easy_label_new (_("Your pictures"), "heading"),
                      FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (uploads->own),
                      gimp_easy_label_new (_("You can also drag pictures from a "
                                             "folder onto the page."),
                                           "page-text"),
                      FALSE, FALSE, 0);

  uploads->none = gimp_easy_label_new (_("What you use will be here, to use it "
                                         "again with one click."), "page-text");
  gtk_box_pack_start (GTK_BOX (uploads->own), uploads->none, FALSE, FALSE, 0);

  uploads->grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (uploads->grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (uploads->grid), 4);
  gtk_grid_set_row_spacing (GTK_GRID (uploads->grid), 4);
  gtk_box_pack_start (GTK_BOX (uploads->own), uploads->grid, FALSE, FALSE, 0);

  gtk_widget_show_all (uploads->box);

  g_signal_connect_swapped (uploads->box, "map",
                            G_CALLBACK (uploads_fill), uploads);

  return uploads->box;
}


/*  templates  */

static void
design_clicked (GtkWidget   *button,
                GimpContext *context)
{
  const GimpDesign  *design = g_object_get_data (G_OBJECT (button), "design");
  GimpDisplay       *display = gimp_context_get_display (context);
  GimpImage         *before  = gimp_context_get_image (context);
  gboolean           blank   = studio_is_blank (before);
  GimpPDBStatusType  status;
  GError            *error   = NULL;
  GimpImage         *image;

  gimp_set_busy (context->gimp);
  image = gimp_design_open (design, context,
                            G_OBJECT (gimp_widget_get_monitor (button)),
                            &status, &error);
  gimp_unset_busy (context->gimp);

  if (! image && status != GIMP_PDB_CANCEL)
    gimp_message (context->gimp, G_OBJECT (button), GIMP_MESSAGE_ERROR,
                  _("Opening '%s' failed:\n\n%s"),
                  gettext (design->name), error ? error->message : "");

  if (image)
    {
      g_object_set_data (G_OBJECT (image), NAME_KEY,
                         (gpointer) gettext (design->name));
      /*  the title of the window looks at the name again  */
      gimp_image_clean_all (image);
    }

  /*  the template takes the place of a page nothing was done on  */
  if (image && blank && display && gimp_display_get_image (display) == before)
    gimp_display_close (display);

  g_clear_error (&error);
}

static gboolean
design_load (gpointer data)
{
  GtkWidget        *image  = data;
  const GimpDesign *design = g_object_get_data (G_OBJECT (image), "design");
  gint              width  = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (image), "width"));
  gint              height = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (image), "height"));
  gint              scale  = gtk_widget_get_scale_factor (image);
  GFile            *file   = gimp_design_get_preview (design);
  GdkPixbuf        *pixbuf;

  pixbuf = gdk_pixbuf_new_from_file_at_scale (g_file_peek_path (file),
                                              width  > 0 ? width  * scale : -1,
                                              height > 0 ? height * scale : -1,
                                              TRUE, NULL);
  g_object_unref (file);

  if (pixbuf)
    {
      cairo_surface_t *surface =
        gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);

      gtk_image_set_from_surface (GTK_IMAGE (image), surface);
      cairo_surface_destroy (surface);
      g_object_unref (pixbuf);
    }

  return G_SOURCE_REMOVE;
}

/*  Only what is seen is drawn, and there are hundreds of them: the others are
 *  read when somebody scrolls to them.
 */
static gboolean
design_draw (GtkWidget *image)
{
  g_signal_handlers_disconnect_by_func (image, design_draw, NULL);

  g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, design_load,
                   g_object_ref (image), g_object_unref);

  return FALSE;
}

GtkWidget *
gimp_studio_design_button_new (GimpContext      *context,
                               const GimpDesign *design,
                               gint              width,
                               gint              height)
{
  GtkWidget *button;
  GtkWidget *image;
  GFile     *file;
  gchar     *text;
  gint       w, h;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (design != NULL, NULL);

  file = gimp_design_get_preview (design);

  /*  its place is known before it is read, so nothing jumps  */
  if (gdk_pixbuf_get_file_info (g_file_peek_path (file), &w, &h) && w && h)
    {
      if (width < 0)
        width = MAX (1, height * w / h);
      else if (height < 0)
        height = MAX (1, width * h / w);
    }
  g_object_unref (file);

  image = gtk_image_new ();
  gtk_widget_set_size_request (image, width, height);
  g_object_set_data (G_OBJECT (image), "design", (gpointer) design);
  g_object_set_data (G_OBJECT (image), "width",  GINT_TO_POINTER (width));
  g_object_set_data (G_OBJECT (image), "height", GINT_TO_POINTER (height));
  g_signal_connect (image, "draw", G_CALLBACK (design_draw), NULL);

  button = gtk_button_new ();
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_START);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-design");
  gtk_container_add (GTK_CONTAINER (button), image);

  text = g_strdup_printf ("%s · %s", gettext (design->name),
                          gettext (design->format));
  gtk_widget_set_tooltip_text (button, text);
  atk_object_set_name (gtk_widget_get_accessible (button), text);
  g_free (text);

  g_object_set_data (G_OBJECT (button), "design", (gpointer) design);
  g_object_set_data (G_OBJECT (button), "image-height", GINT_TO_POINTER (height));
  g_signal_connect_object (button, "clicked",
                           G_CALLBACK (design_clicked), context, 0);

  return button;
}

typedef struct
{
  GimpContext *context;
  GtkWidget   *search;
  /*  first those that have the shape of the page, then all others  */
  GtkWidget   *titles[2];
  GtkWidget   *columns[2][2];
  GtkWidget   *none;
  gdouble      shape;         /*  of the page that they are sorted for  */
} Templates;

/*  0.0 without a page  */
static gdouble
templates_get_shape (Templates *templates)
{
  GimpImage *image = gimp_context_get_image (templates->context);

  return image ? ((gdouble) gimp_image_get_width (image) /
                  gimp_image_get_height (image)) : 0.0;
}

/*  Two columns, the next one always goes into the shorter one  */
static void
templates_fill (Templates *templates)
{
  const gchar      *text = gtk_entry_get_text (GTK_ENTRY (templates->search));
  GPtrArray        *designs;
  gint              heights[2][2] = { { 0, 0 }, { 0, 0 } };
  gint              found[2]      = { 0, 0 };
  gint              i, p;

  for (p = 0; p < 2; p++)
    for (i = 0; i < 2; i++)
      gtk_container_foreach (GTK_CONTAINER (templates->columns[p][i]),
                             (GtkCallback) gtk_widget_destroy, NULL);

  templates->shape = templates_get_shape (templates);
  designs          = gimp_designs_find (text);

  for (i = 0; i < designs->len; i++)
    {
      const GimpDesign *design = g_ptr_array_index (designs, i);
      GtkWidget        *button;
      gint              height;
      gint              column;

      button = gimp_studio_design_button_new (templates->context, design,
                                              COLUMN_WIDTH - 8, -1);
      height = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                   "image-height"));

      p = (templates->shape > 0.0 && height > 0 &&
           ABS (log ((COLUMN_WIDTH - 8.0) / height / templates->shape)) < 0.12) ? 0 : 1;

      column = heights[p][1] < heights[p][0] ? 1 : 0;
      heights[p][column] += height + 8;
      gtk_box_pack_start (GTK_BOX (templates->columns[p][column]), button,
                          FALSE, FALSE, 0);
      gtk_widget_show_all (button);
      found[p]++;
    }

  g_ptr_array_unref (designs);

  gtk_widget_set_visible (templates->titles[0], found[0] > 0);
  gtk_widget_set_visible (templates->titles[1], found[0] > 0 && found[1] > 0);
  gtk_widget_set_visible (templates->none, found[0] + found[1] == 0);
}

static void
templates_free (Templates *templates)
{
  g_object_unref (templates->context);
  g_free (templates);
}

/*  Some were deleted, are there again, or are new  */
static void
templates_changed (GtkWidget *box)
{
  Templates *templates = g_object_get_data (G_OBJECT (box), "templates");

  if (gtk_widget_get_mapped (box))
    templates_fill (templates);
  else
    templates->shape = -1.0;
}

/*  Again only for a page with another shape  */
static void
templates_map (GtkWidget *box,
               Templates *templates)
{
  if (templates->shape < 0.0 ||
      ABS (templates->shape - templates_get_shape (templates)) > 0.02)
    templates_fill (templates);
}

GtkWidget *
gimp_studio_templates_new (GimpContext *context)
{
  Templates *templates;
  GtkWidget *vbox;
  GtkWidget *hbox;
  GtkWidget *button;
  gint       i, p;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  templates = g_new0 (Templates, 1);
  templates->context = g_object_ref (context);
  templates->shape   = -1.0;

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  g_object_set_data_full (G_OBJECT (vbox), "templates", templates,
                          (GDestroyNotify) templates_free);

  templates->search = studio_search_new (_("Search templates"));
  gtk_box_pack_start (GTK_BOX (vbox), templates->search, FALSE, FALSE, 0);
  g_signal_connect_swapped (templates->search, "search-changed",
                            G_CALLBACK (templates_fill), templates);

  button = studio_action_button_new (context, "python-fu-templates",
                                     "gimp-collage",
                                     _("More templates, any size and color"),
                                     FALSE);
  if (button)
    gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);

  button = studio_action_button_new (context, "image-template-from-photo",
                                     "gimp-photo-template",
                                     _("Make one from a photo"), FALSE);
  if (button)
    gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);

  gimp_designs_connect (G_CALLBACK (templates_changed), G_OBJECT (vbox));

  templates->none =
    gimp_easy_label_new (_("Nothing was found. Try one word, like: card, "
                           "sale, photos."), "page-text");
  gtk_widget_set_no_show_all (templates->none, TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), templates->none, FALSE, FALSE, 0);

  for (p = 0; p < 2; p++)
    {
      templates->titles[p] = gimp_easy_label_new (p == 0 ?
                                                  _("For the shape of your page") :
                                                  _("Other shapes"),
                                                  "page-heading");
      gtk_widget_set_no_show_all (templates->titles[p], TRUE);
      gtk_box_pack_start (GTK_BOX (vbox), templates->titles[p],
                          FALSE, FALSE, 0);

      hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
      gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);

      for (i = 0; i < 2; i++)
        {
          templates->columns[p][i] = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
          gtk_box_pack_start (GTK_BOX (hbox), templates->columns[p][i],
                              TRUE, TRUE, 0);
        }
    }

  gtk_widget_show_all (vbox);
  g_signal_connect (vbox, "map", G_CALLBACK (templates_map), templates);

  return vbox;
}


/*  elements  */

typedef struct
{
  GimpContext *context;
  GtkWidget   *search;
  GtkWidget   *heading;
  GtkWidget   *grid;
  GtkWidget   *buttons[G_N_ELEMENTS (shapes)];
  GtkWidget   *stickers;
  GtkWidget   *none;
} Elements;

static gchar *
shape_get_svg (const Shape *shape,
               gdouble      x,
               gdouble      y,
               gdouble      width,
               gdouble      height,
               gint         page_width,
               gint         page_height,
               const gchar *color)
{
  gchar  numbers[4][G_ASCII_DTOSTR_BUF_SIZE];
  gchar *svg;

  g_ascii_formatd (numbers[0], sizeof (numbers[0]), "%.4f", x);
  g_ascii_formatd (numbers[1], sizeof (numbers[1]), "%.4f", y);
  g_ascii_formatd (numbers[2], sizeof (numbers[2]), "%.6f", width  / 100.0);
  g_ascii_formatd (numbers[3], sizeof (numbers[3]), "%.6f", height / 100.0);

  svg = g_strdup_printf ("<svg xmlns=\"http://www.w3.org/2000/svg\" "
                         "width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\">"
                         "<g transform=\"translate(%s %s) scale(%s %s)\">"
                         "<path fill=\"%s\" d=\"%s\"/></g></svg>",
                         page_width, page_height, page_width, page_height,
                         numbers[0], numbers[1], numbers[2], numbers[3],
                         color, shape->path);

  return svg;
}

/*  A color that can be seen on the page: the accent of most designs is violet
 *  or blue, but not on a page of the same kind
 */
static GeglColor *
shape_get_color (GimpImage *image)
{
  GeglColor *page  = NULL;
  guint32    rgb   = 0x7d2ae8;

  if (gimp_studio_get_plain_page (image, &page))
    {
      gdouble pixel[4];

      gegl_color_get_pixel (page, babl_format ("R'G'B'A double"), pixel);

      if (0.3 * pixel[0] + 0.59 * pixel[1] + 0.11 * pixel[2] < 0.5)
        rgb = 0xffd23f;
    }

  g_clear_object (&page);

  return gimp_easy_color_new (rgb);
}

static void
shape_clicked (GtkWidget *button,
               Elements  *elements)
{
  const Shape *shape = g_object_get_data (G_OBJECT (button), "shape");
  GimpImage   *image = gimp_context_get_image (elements->context);
  GList       *paths = NULL;
  gchar       *svg;
  gdouble      side;
  gdouble      width, height;

  if (! image)
    return;

  side   = MIN (gimp_image_get_width  (image), gimp_image_get_height (image));
  width  = MAX (4.0, RINT (side * shape->width));
  height = MAX (2.0, RINT (width * shape->ratio));

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Shape"));
  gimp_image_make_rgb (image);

  svg = shape_get_svg (shape,
                       RINT ((gimp_image_get_width  (image) - width)  / 2.0),
                       RINT ((gimp_image_get_height (image) - height) / 2.0),
                       width, height,
                       gimp_image_get_width  (image),
                       gimp_image_get_height (image), "black");

  if (gimp_path_import_buffer (image, svg, -1, TRUE, FALSE,
                               NULL, 0, &paths, NULL) && paths)
    {
      GimpPath               *path  = paths->data;
      GimpVectorLayer        *layer;
      GimpVectorLayerOptions *options;
      GimpFillOptions        *fill;
      GeglColor              *color = shape_get_color (image);
      gint                    index;

      gimp_object_set_name (GIMP_OBJECT (path), gettext (shape->name));

      layer = gimp_vector_layer_new (image, path, elements->context);
      index = gimp_image_get_index_above_effects (image);
      gimp_image_add_layer (image, GIMP_LAYER (layer), NULL,
                            MAX (index, 0), TRUE);

      fill = gimp_fill_options_new (elements->context->gimp, NULL, FALSE);
      gimp_fill_options_set_style (fill, GIMP_FILL_STYLE_FG_COLOR);
      gimp_context_set_foreground (GIMP_CONTEXT (fill), color);

      options = gimp_vector_layer_get_options (layer);
      g_object_set (options, "fill-options", fill, NULL);
      gimp_vector_layer_set (layer, NULL,
                             "enable-fill",   TRUE,
                             "enable-stroke", FALSE,
                             NULL);
      gimp_vector_layer_refresh (layer);

      g_object_unref (fill);
      g_object_unref (color);
      g_list_free (paths);

      gimp_image_undo_group_end (image);
      gimp_studio_choose_layer (elements->context, image, GIMP_LAYER (layer));
    }
  else
    {
      gimp_image_undo_group_end (image);
    }

  g_free (svg);
}

static void
shape_draw_icon (GtkWidget *image)
{
  const Shape  *shape  = g_object_get_data (G_OBJECT (image), "shape");
  gint          scale  = gtk_widget_get_scale_factor (image);
  gint          size   = SHAPE_SIZE * scale;
  gdouble       width  = size * 0.86;
  gdouble       height = MAX (width * shape->ratio, 3.0 * scale);
  GdkRGBA       color;
  gchar        *name;
  gchar        *svg;
  GInputStream *stream;
  GdkPixbuf    *pixbuf;

  if (height > width)
    {
      width  *= width / height;
      height  = size * 0.86;
    }

  gtk_style_context_get_color (gtk_widget_get_style_context (image),
                               gtk_widget_get_state_flags (image), &color);
  name = g_strdup_printf ("#%02x%02x%02x",
                          (gint) (color.red   * 255.0),
                          (gint) (color.green * 255.0),
                          (gint) (color.blue  * 255.0));
  svg  = shape_get_svg (shape, (size - width) / 2.0, (size - height) / 2.0,
                        width, height, size, size, name);
  g_free (name);

  stream = g_memory_input_stream_new_from_data (svg, strlen (svg), g_free);
  pixbuf = gdk_pixbuf_new_from_stream (stream, NULL, NULL);
  g_object_unref (stream);

  if (pixbuf)
    {
      cairo_surface_t *surface =
        gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);

      gtk_image_set_from_surface (GTK_IMAGE (image), surface);
      cairo_surface_destroy (surface);
      g_object_unref (pixbuf);
    }
}

static gboolean
shape_matches (const Shape *shape,
               const gchar *text)
{
  gchar    *known  = g_strconcat (shape->words, " ", gettext (shape->name), NULL);
  gchar    *folded = g_utf8_casefold (known, -1);
  gboolean  found  = strstr (folded, text) != NULL;

  g_free (folded);
  g_free (known);

  return found;
}

static void
elements_search (Elements *elements)
{
  gchar *text = g_utf8_casefold (gtk_entry_get_text (GTK_ENTRY (elements->search)), -1);
  gint   n    = 0;
  gint   found;
  gint   i;

  g_strstrip (text);

  for (i = 0; i < G_N_ELEMENTS (shapes); i++)
    if (gtk_widget_get_parent (elements->buttons[i]))
      gtk_container_remove (GTK_CONTAINER (elements->grid),
                            elements->buttons[i]);

  for (i = 0; i < G_N_ELEMENTS (shapes); i++)
    if (shape_matches (&shapes[i], text))
      {
        gtk_grid_attach (GTK_GRID (elements->grid), elements->buttons[i],
                         n % 4, n / 4, 1, 1);
        n++;
      }

  gtk_widget_set_visible (elements->heading, n > 0);
  gtk_widget_set_visible (elements->grid,    n > 0);

  found = gimp_easy_stickers_filter (elements->stickers, text);
  gtk_widget_set_visible (elements->none, n + found == 0);

  g_free (text);
}

static void
elements_free (Elements *elements)
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (shapes); i++)
    g_object_unref (elements->buttons[i]);

  g_object_unref (elements->context);
  g_free (elements);
}

GtkWidget *
gimp_studio_elements_new (GimpContext *context)
{
  Elements  *elements;
  GtkWidget *vbox;
  GtkWidget *button;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  elements = g_new0 (Elements, 1);
  elements->context = g_object_ref (context);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  g_object_set_data_full (G_OBJECT (vbox), "elements", elements,
                          (GDestroyNotify) elements_free);

  elements->search = studio_search_new (_("Search elements"));
  gtk_box_pack_start (GTK_BOX (vbox), elements->search, FALSE, FALSE, 0);

  elements->none =
    gimp_easy_label_new (_("Nothing was found here. The free pictures below "
                           "have much more."), "page-text");
  gtk_widget_set_no_show_all (elements->none, TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), elements->none, FALSE, FALSE, 0);

  elements->heading = gimp_easy_label_new (_("Shapes"), "heading");
  gtk_box_pack_start (GTK_BOX (vbox), elements->heading, FALSE, FALSE, 0);

  elements->grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (elements->grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (elements->grid), 2);
  gtk_grid_set_row_spacing (GTK_GRID (elements->grid), 2);
  gtk_box_pack_start (GTK_BOX (vbox), elements->grid, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (shapes); i++)
    {
      GtkWidget *image = gtk_image_new ();

      gtk_widget_set_size_request (image, SHAPE_SIZE, SHAPE_SIZE);
      g_object_set_data (G_OBJECT (image), "shape", (gpointer) &shapes[i]);
      g_signal_connect_after (image, "map",
                              G_CALLBACK (shape_draw_icon), NULL);
      g_signal_connect_after (image, "style-updated",
                              G_CALLBACK (shape_draw_icon), NULL);

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "thumb");
      gtk_widget_set_tooltip_text (button, gettext (shapes[i].name));
      gtk_container_add (GTK_CONTAINER (button), image);
      gtk_widget_show_all (button);

      g_object_set_data (G_OBJECT (button), "shape", (gpointer) &shapes[i]);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (shape_clicked), elements);
      gimp_studio_make_draggable (button, context);

      elements->buttons[i] = g_object_ref_sink (button);
    }

  elements->stickers = gimp_easy_stickers_new (context);
  gtk_box_pack_start (GTK_BOX (vbox), elements->stickers, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_easy_label_new (_("More"), "heading"),
                      FALSE, FALSE, 0);

  button = studio_action_button_new (context, "python-fu-free-pictures",
                                     GIMP_ICON_EDIT_FIND,
                                     _("Search free pictures"), FALSE);
  if (button)
    gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);

  button = studio_action_button_new (context, "python-fu-qr-code",
                                     "gimp-qr-code", _("QR code"), FALSE);
  if (button)
    gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);

  gtk_widget_show_all (vbox);
  elements_search (elements);
  g_signal_connect_swapped (elements->search, "search-changed",
                            G_CALLBACK (elements_search), elements);

  return vbox;
}


/*  text  */

static const struct
{
  const gchar   *style;
  const gchar   *button;
  const gchar   *text;     /*  what is on the page then  */
  GimpPlainText  kind;
}
texts[] =
{
  { "studio-heading",    N_("Add a heading"),    N_("Your heading"),
    GIMP_PLAIN_TEXT_HEADING },
  { "studio-subheading", N_("Add a subheading"), N_("Your subheading"),
    GIMP_PLAIN_TEXT_SUBHEADING },
  { "studio-body",       N_("Add a little bit of body text"),
    N_("Your text"), GIMP_PLAIN_TEXT_BODY }
};

static void
text_clicked (GtkWidget   *button,
              GimpContext *context)
{
  GimpImage *image = gimp_context_get_image (context);
  gint       i     = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "text"));
  GimpLayer *layer;

  if (! image)
    return;

  layer = gimp_image_add_plain_text (image, context, texts[i].kind,
                                     gettext (texts[i].text));

  if (layer)
    {
      gimp_image_flush (image);
      gimp_easy_start_typing (context, layer);
    }
}

GtkWidget *
gimp_studio_text_new (GimpContext *context)
{
  GtkWidget *vbox;
  GtkWidget *button;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

  for (i = 0; i < G_N_ELEMENTS (texts); i++)
    {
      GtkWidget *label = gtk_label_new (gettext (texts[i].button));

      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);

      button = gtk_button_new ();
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_container_add (GTK_CONTAINER (button), label);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-text");
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   texts[i].style);
      g_object_set_data (G_OBJECT (button), "text", GINT_TO_POINTER (i));
      g_signal_connect_object (button, "clicked",
                               G_CALLBACK (text_clicked), context, 0);
      gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);
    }

  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_easy_label_new (_("Effects"), "heading"),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_easy_label_new (_("Click on one to add a title. If a "
                                             "text is chosen, it gets the "
                                             "effect."), "page-text"),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox), gimp_easy_titles_new (context),
                      FALSE, FALSE, 0);

  gtk_widget_show_all (vbox);

  return vbox;
}


/*  background  */

void
gimp_studio_set_page_color (GimpContext *context,
                            GeglColor   *color)
{
  GimpImage   *image   = gimp_context_get_image (context);
  GimpLayer   *page;

  if (! image)
    return;

  page = gimp_studio_get_plain_page (image, NULL);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_DRAWABLE,
                               C_("undo-type", "Page Color"));

  if (page)
    {
      gimp_image_make_rgb (image);

      /*  all of it, whatever is selected at the moment  */
      gimp_drawable_push_undo (GIMP_DRAWABLE (page), NULL, NULL,
                               0, 0,
                               gimp_item_get_width  (GIMP_ITEM (page)),
                               gimp_item_get_height (GIMP_ITEM (page)));
      gimp_drawable_fill_buffer (GIMP_DRAWABLE (page),
                                 gimp_drawable_get_buffer (GIMP_DRAWABLE (page)),
                                 color, NULL, 0, 0);
      gimp_drawable_update_all (GIMP_DRAWABLE (page));
    }
  else
    {
      GList     *selected = g_list_copy (gimp_image_get_selected_layers (image));
      GeglColor *old      = g_object_ref (gimp_context_get_foreground (context));

      /*  below everything: seen where the background was taken away  */
      gimp_image_make_rgb (image);
      page = gimp_layer_new (image,
                             gimp_image_get_width  (image),
                             gimp_image_get_height (image),
                             gimp_image_get_layer_format (image, FALSE),
                             _("Page"), GIMP_OPACITY_OPAQUE,
                             gimp_image_get_default_new_layer_mode (image));
      gimp_context_set_foreground (context, color);
      gimp_drawable_fill (GIMP_DRAWABLE (page), context, GIMP_FILL_FOREGROUND);
      gimp_context_set_foreground (context, old);
      g_object_unref (old);

      gimp_image_add_layer (image, page, NULL,
                            gimp_image_get_n_layers (image), TRUE);
      gimp_image_set_selected_layers (image, selected);
      g_list_free (selected);
    }

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);
}

static void
page_color_chosen (GeglColor *color,
                   gpointer   data)
{
  gimp_studio_set_page_color (data, color);
}

GtkWidget *
gimp_studio_page_colors_new (GimpContext *context)
{
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  return gimp_easy_colors_new (page_colors, G_N_ELEMENTS (page_colors), NULL,
                               page_color_chosen, context);
}


void
gimp_studio_duplicate (GimpContext *context)
{
  GimpImage  *image;
  GimpAction *action;
  GList      *list;
  gint        step;

  g_return_if_fail (GIMP_IS_CONTEXT (context));

  image  = gimp_context_get_image (context);
  action = studio_find_action (context->gimp, "layers-duplicate");

  if (! image || ! action || ! gimp_action_is_sensitive (action, NULL))
    return;

  step = MAX (4, MIN (gimp_image_get_width  (image),
                      gimp_image_get_height (image)) / 30);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Make a Copy"));
  gimp_action_activate (action);

  for (list = gimp_image_get_selected_layers (image);
       list;
       list = g_list_next (list))
    if (! gimp_item_is_position_locked (list->data, NULL))
      gimp_item_translate (list->data, step, step, TRUE);

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);
}


/*  drag from the panel  */

static void
studio_drag_begin (GtkWidget      *button,
                   GdkDragContext *drag,
                   gpointer        data)
{
  GtkWidget       *child  = gtk_bin_get_child (GTK_BIN (button));
  gint             width  = gtk_widget_get_allocated_width  (child);
  gint             height = gtk_widget_get_allocated_height (child);
  cairo_surface_t *surface;
  cairo_t         *cr;

  surface = gdk_window_create_similar_surface (gtk_widget_get_window (button),
                                               CAIRO_CONTENT_COLOR_ALPHA,
                                               width, height);
  cr = cairo_create (surface);
  gtk_widget_draw (child, cr);
  cairo_destroy (cr);

  cairo_surface_set_device_offset (surface, - width / 2.0, - height / 2.0);
  gtk_drag_set_icon_surface (drag, surface);
  cairo_surface_destroy (surface);
}

typedef struct
{
  GimpImage *image;
  gdouble    x;
  gdouble    y;
} StudioDrop;

static void
studio_drop_free (StudioDrop *drop)
{
  g_clear_weak_pointer (&drop->image);
  g_free (drop);
}

void
gimp_studio_move_to_drop (GtkWidget   *button,
                          GimpContext *context)
{
  StudioDrop *drop  = g_object_get_data (G_OBJECT (button), "drop");
  GimpImage  *image = gimp_context_get_image (context);
  GList      *layers;

  if (! drop)
    return;

  layers = image ? gimp_image_get_selected_layers (image) : NULL;

  if (image == drop->image && layers && ! layers->next &&
      ! gimp_studio_showcase_is_active (image)         &&
      ! gimp_item_is_position_locked (layers->data, NULL))
    {
      GimpItem *item = layers->data;
      gint      offset_x, offset_y;

      gimp_item_get_offset (item, &offset_x, &offset_y);
      gimp_item_translate (item,
                           RINT (drop->x - gimp_item_get_width  (item) / 2.0 - offset_x),
                           RINT (drop->y - gimp_item_get_height (item) / 2.0 - offset_y),
                           TRUE);
      gimp_image_flush (image);
    }

  g_object_set_data (G_OBJECT (button), "drop", NULL);
}

/*  Nothing takes what is dragged, so it always ends here. It is like a click
 *  then, and what was added comes to where the mouse is.
 */
static gboolean
studio_drag_failed (GtkWidget      *button,
                    GdkDragContext *drag,
                    GtkDragResult   result,
                    GimpContext    *context)
{
  GimpDisplay      *display = gimp_context_get_display (context);
  GimpImage        *image   = gimp_context_get_image (context);
  GimpDisplayShell *shell   = display ? gimp_display_get_shell (display) : NULL;
  GdkWindow        *window;
  StudioDrop       *drop;
  gint              x, y;
  gdouble           image_x, image_y;
  gint              n_layers;

  if (result == GTK_DRAG_RESULT_USER_CANCELLED || ! shell || ! image)
    return TRUE;

  window = gtk_widget_get_window (shell->canvas);
  if (! window)
    return TRUE;

  gdk_window_get_device_position (window, gdk_drag_context_get_device (drag),
                                  &x, &y, NULL);

  if (x < 0 || y < 0                                        ||
      x >= gtk_widget_get_allocated_width  (shell->canvas) ||
      y >= gtk_widget_get_allocated_height (shell->canvas))
    return TRUE;

  gimp_display_shell_untransform_xy_f (shell, x, y, &image_x, &image_y);

  n_layers = gimp_image_get_n_layers (image);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Drag to the Page"));

  drop    = g_new0 (StudioDrop, 1);
  drop->x = image_x;
  drop->y = image_y;
  g_object_set_data_full (G_OBJECT (button), "drop", drop,
                          (GDestroyNotify) studio_drop_free);
  g_set_weak_pointer (&drop->image, image);

  gtk_button_clicked (GTK_BUTTON (button));

  if (gimp_image_get_n_layers (image) > n_layers)
    gimp_studio_move_to_drop (button, context);

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);

  return TRUE;
}

void
gimp_studio_make_draggable (GtkWidget   *button,
                            GimpContext *context)
{
  static const GtkTargetEntry target =
  {
    "application/x-gimp-studio-item", GTK_TARGET_SAME_APP, 0
  };

  g_return_if_fail (GTK_IS_BUTTON (button));
  g_return_if_fail (GIMP_IS_CONTEXT (context));

  gtk_drag_source_set (button, GDK_BUTTON1_MASK, &target, 1, GDK_ACTION_COPY);
  g_signal_connect (button, "drag-begin",
                    G_CALLBACK (studio_drag_begin), NULL);
  g_signal_connect_object (button, "drag-failed",
                           G_CALLBACK (studio_drag_failed), context, 0);
}


/*  ready-made backgrounds  */

/*  Fills all of it, whatever its shape is: what does not fit is cut off  */
static GdkPixbuf *
background_render (const StudioBackground *background,
                   gint                    width,
                   gint                    height)
{
  GInputStream *stream;
  GdkPixbuf    *pixbuf;
  GError       *error = NULL;
  gchar        *svg;

  svg = g_strdup_printf ("<svg xmlns=\"http://www.w3.org/2000/svg\" "
                         "width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" "
                         "preserveAspectRatio=\"xMidYMid slice\">%s</svg>",
                         width, height, BACKGROUND_WIDTH, BACKGROUND_HEIGHT,
                         background->svg);
  stream = g_memory_input_stream_new_from_data (svg, strlen (svg), g_free);
  pixbuf = gdk_pixbuf_new_from_stream (stream, NULL, &error);
  g_object_unref (stream);

  if (! pixbuf)
    {
      g_printerr ("%s: %s\n", background->name, error->message);
      g_clear_error (&error);
    }

  return pixbuf;
}

/*  Takes the place of the one before it. The page is still below, "Delete"
 *  brings its color back.
 */
static void
background_clicked (GtkWidget   *button,
                    GimpContext *context)
{
  const StudioBackground *background = g_object_get_data (G_OBJECT (button),
                                                          "background");
  GimpImage              *image      = gimp_context_get_image (context);
  GimpLayer              *layer;
  GimpLayer              *old        = NULL;
  GdkPixbuf              *pixbuf;
  GimpParasite           *parasite;
  GList                  *list;
  gint                    index;

  if (! image)
    return;

  /*  a poster takes a moment  */
  gimp_set_busy (context->gimp);
  pixbuf = background_render (background,
                              gimp_image_get_width  (image),
                              gimp_image_get_height (image));
  gimp_unset_busy (context->gimp);

  if (! pixbuf)
    return;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_item_parasite_find (list->data, BACKGROUND_KEY))
      old = list->data;

  /*  right above the page, or below everything else  */
  index = gimp_image_get_n_layers (image) -
          (gimp_studio_get_plain_page (image, NULL) ? 1 : 0);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Page Background"));
  gimp_image_make_rgb (image);

  if (old)
    {
      index = gimp_item_get_index (GIMP_ITEM (old));
      gimp_image_remove_layer (image, old, TRUE, NULL);
    }

  layer = gimp_layer_new_from_pixbuf (pixbuf, image,
                                      gimp_image_get_layer_format (image, FALSE),
                                      g_dpgettext2 (NULL, "background",
                                                    background->name),
                                      GIMP_OPACITY_OPAQUE,
                                      gimp_image_get_default_new_layer_mode (image));
  g_object_unref (pixbuf);

  parasite = gimp_parasite_new (BACKGROUND_KEY, GIMP_PARASITE_PERSISTENT, 2, "1");
  gimp_item_parasite_attach (GIMP_ITEM (layer), parasite, FALSE);
  gimp_parasite_free (parasite);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_STICKER);

  /*  it stays there when something in front of it is dragged  */
  gimp_item_set_lock_position (GIMP_ITEM (layer), TRUE, FALSE);

  gimp_image_add_layer (image, layer, NULL, MAX (index, 0), TRUE);
  gimp_image_undo_group_end (image);

  gimp_studio_choose_layer (context, image, layer);
}

static void
backgrounds_map (GtkWidget *grid,
                 GList     *images)
{
  GList *list;

  g_signal_handlers_disconnect_by_func (grid, backgrounds_map, images);

  for (list = images; list; list = g_list_next (list))
    {
      gint       scale  = gtk_widget_get_scale_factor (grid);
      GdkPixbuf *pixbuf =
        background_render (g_object_get_data (list->data, "background"),
                           80 * scale, 100 * scale);

      if (pixbuf)
        {
          cairo_surface_t *surface =
            gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);

          gtk_image_set_from_surface (GTK_IMAGE (list->data), surface);
          cairo_surface_destroy (surface);
          g_object_unref (pixbuf);
        }
    }
}

GtkWidget *
gimp_studio_backgrounds_new (GimpContext *context)
{
  GtkWidget *grid;
  GList     *images = NULL;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);

  for (i = 0; i < G_N_ELEMENTS (backgrounds); i++)
    {
      GtkWidget   *button = gtk_button_new ();
      GtkWidget   *image  = gtk_image_new ();
      const gchar *name   = g_dpgettext2 (NULL, "background",
                                          backgrounds[i].name);

      gtk_widget_set_size_request (image, 80, 100);
      g_object_set_data (G_OBJECT (image), "background",
                         (gpointer) &backgrounds[i]);
      images = g_list_append (images, image);

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-design");
      gtk_container_add (GTK_CONTAINER (button), image);
      gtk_widget_set_tooltip_text (button, name);
      atk_object_set_name (gtk_widget_get_accessible (button), name);
      g_object_set_data (G_OBJECT (button), "background",
                         (gpointer) &backgrounds[i]);
      g_signal_connect_object (button, "clicked",
                               G_CALLBACK (background_clicked), context, 0);
      gtk_grid_attach (GTK_GRID (grid), button, i % 3, i / 3, 1, 1);
    }

  g_object_set_data_full (G_OBJECT (grid), "images", images,
                          (GDestroyNotify) g_list_free);
  g_signal_connect (grid, "map", G_CALLBACK (backgrounds_map), images);
  gtk_widget_show_all (grid);

  return grid;
}
