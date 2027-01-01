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

/* gimpstudiobar.c — The bar above the picture, in the Studio.
 *
 * exports: gimp_studio_bar_new()
 * used_by: app/display/gimpimagewindow.c
 * related: app/tools/gimpmovetool-adjust.c (the handles around what is chosen),
 *          app/display/gimptooloptionsbar.c (while another tool is used)
 * rules:   Only shows what makes sense for what is chosen. Every change is one
 *          step of Undo, also while a slider is dragged.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"
#include "tools/tools-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimpadjustmentlayer.h"
#include "core/gimpcontext.h"
#include "core/gimpfilloptions.h"
#include "core/gimpdrawablefilterundo.h"
#include "core/gimpimage.h"
#include "core/gimpimage-auto-edit.h"
#include "core/gimpimage-match-light.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-showcase.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitemundo.h"
#include "core/gimplayer.h"
#include "core/gimptoolinfo.h"

#include "menus/menus.h"

#include "path/gimpvectorlayer.h"
#include "path/gimpvectorlayeroptions.h"

#include "text/gimpfont.h"
#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "tools/gimptool.h"
#include "tools/gimptoolcontrol.h"
#include "tools/tool_manager.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpcolorpanel.h"
#include "widgets/gimpdesigns.h"
#include "widgets/gimpuimanager.h"
#include "widgets/gimpviewablebox.h"

#include "gimpeasypanel.h"
#include "gimpstudiobar.h"
#include "gimpstudiopages.h"
#include "gimpstudioshowcase.h"
#include "gimptooloptionsbar.h"

#include "gimp-intl.h"


typedef enum
{
  CHOSEN_NOTHING = 0,
  CHOSEN_TEXT    = 1 << 0,
  CHOSEN_SHAPE   = 1 << 1,
  CHOSEN_PICTURE = 1 << 2,   /*  on top of the page             */
  CHOSEN_PHOTO   = 1 << 3,   /*  the photo at the bottom        */
  CHOSEN_PAGE    = 1 << 4,   /*  the page, all of one color     */
  CHOSEN_SEVERAL = 1 << 5,
  CHOSEN_STICKER = 1 << 6    /*  a drawing, not a photo         */
} Chosen;

#define CHOSEN_THING   (CHOSEN_TEXT | CHOSEN_SHAPE | CHOSEN_PICTURE)
#define CHOSEN_IMAGE   (CHOSEN_PICTURE | CHOSEN_PHOTO)
#define CHOSEN_MOVABLE (CHOSEN_THING | CHOSEN_SEVERAL | CHOSEN_STICKER)

typedef enum
{
  ITEM_FONT,
  ITEM_SIZE,
  ITEM_COLOR,
  ITEM_STYLE,        /*  "name" is the tag of the markup  */
  ITEM_ALIGN,
  ITEM_CASE,
  ITEM_REPLACE,      /*  by another picture, the look stays  */
  ITEM_EFFECTS,      /*  of the design, on a replaced one    */
  ITEM_PAGE,         /*  "name" is a page of the panel    */
  ITEM_ACTION,
  ITEM_BACKGROUND,   /*  takes it away                    */
  ITEM_GRAB,         /*  the subject                      */
  ITEM_LIGHT,        /*  of what is behind it             */
  ITEM_RECOLOR,      /*  a drawing                        */
  ITEM_COPY,
  ITEM_CROP,
  ITEM_OPACITY,
  ITEM_POSITION,
  ITEM_SEPARATOR
} ItemType;

typedef struct
{
  ItemType     type;
  Chosen       chosen;    /*  for what it is shown     */
  const gchar *name;
  const gchar *icon;
  const gchar *label;     /*  next to the icon         */
  const gchar *tooltip;
} BarItem;

static const BarItem bar_items[] =
{
  { ITEM_FONT,       CHOSEN_TEXT },
  { ITEM_SIZE,       CHOSEN_TEXT },
  { ITEM_COLOR,      CHOSEN_TEXT | CHOSEN_SHAPE | CHOSEN_PAGE, NULL, NULL,
    NULL, N_("Color") },
  { ITEM_STYLE,      CHOSEN_TEXT, "b", GIMP_ICON_FORMAT_TEXT_BOLD, NULL,
    N_("Bold") },
  { ITEM_STYLE,      CHOSEN_TEXT, "i", GIMP_ICON_FORMAT_TEXT_ITALIC, NULL,
    N_("Italic") },
  { ITEM_STYLE,      CHOSEN_TEXT, "u", GIMP_ICON_FORMAT_TEXT_UNDERLINE, NULL,
    N_("Underline") },
  { ITEM_CASE,       CHOSEN_TEXT, NULL, NULL, "aA",
    N_("Capital letters, and back") },
  { ITEM_ALIGN,      CHOSEN_TEXT, NULL, NULL, NULL,
    N_("Left, middle or right") },
  { ITEM_PAGE,       CHOSEN_TEXT, "studio-text", NULL, N_("Effects"),
    N_("Neon, gold, shadows and more") },

  { ITEM_REPLACE,    CHOSEN_IMAGE | CHOSEN_STICKER, NULL, NULL, N_("Replace"),
    N_("Another picture in this place, with the same look") },
  { ITEM_EFFECTS,    CHOSEN_IMAGE | CHOSEN_STICKER, NULL, NULL, N_("Effects"),
    N_("What the design does to your photo: keep it, take it away or change it") },
  { ITEM_PAGE,       CHOSEN_IMAGE, "studio-photo", NULL, N_("Edit Photo"),
    N_("Light, colors, faces, filters and repairs") },
  { ITEM_BACKGROUND, CHOSEN_IMAGE, NULL, NULL, N_("Remove Background"),
    N_("One click: finds the main subject and hides everything else") },
  { ITEM_GRAB,       CHOSEN_IMAGE, NULL, NULL, N_("Grab"),
    N_("Finds the main subject, so that you can move it. The place where it was "
       "is filled") },
  { ITEM_LIGHT,      CHOSEN_PICTURE, NULL, NULL, N_("Match Light"),
    N_("Gives the picture the light and the colors of the design behind it") },
  { ITEM_PAGE,       CHOSEN_PHOTO, "effects", NULL, N_("Filters"),
    N_("Give it another look") },
  { ITEM_CROP,       CHOSEN_IMAGE, NULL, "gimp-tool-crop", NULL,
    N_("Crop") },
  { ITEM_RECOLOR,    CHOSEN_STICKER, NULL, NULL, N_("Colors"),
    N_("Give the drawing other colors") },
  { ITEM_ACTION,     CHOSEN_PICTURE | CHOSEN_SHAPE | CHOSEN_STICKER,
    "drawable-flip-horizontal",
    GIMP_ICON_OBJECT_FLIP_HORIZONTAL, NULL, N_("Mirror") },
  { ITEM_ACTION,     CHOSEN_PHOTO, "image-flip-horizontal",
    GIMP_ICON_OBJECT_FLIP_HORIZONTAL, NULL, N_("Mirror") },

  { ITEM_PAGE,       CHOSEN_PAGE, "studio-background", NULL, N_("Background"),
    N_("Colors and pictures for the whole page") },
  { ITEM_PAGE,       CHOSEN_PAGE, "studio-templates", NULL, N_("Templates"),
    N_("Start with a finished design") },

  { ITEM_SEPARATOR,  CHOSEN_MOVABLE },
  { ITEM_OPACITY,    CHOSEN_MOVABLE, NULL, "gimp-transparency", NULL,
    N_("Transparency") },
  { ITEM_POSITION,   CHOSEN_MOVABLE, NULL, NULL, N_("Position"),
    N_("In front, behind, left, right or in the middle") },
  { ITEM_SEPARATOR,  CHOSEN_MOVABLE },
  { ITEM_COPY,       CHOSEN_MOVABLE, NULL, "gimp-duplicate",
    NULL, N_("Make a copy (Ctrl+D)") },
  { ITEM_ACTION,     CHOSEN_MOVABLE, "layers-delete", "edit-delete",
    NULL, N_("Delete") }
};

typedef struct
{
  const gchar *action;
  const gchar *label;
} PositionItem;

static const PositionItem orders[] =
{
  { "layers-raise",           N_("Forward")   },
  { "layers-lower",           N_("Backward")  },
  { "layers-raise-to-top",    N_("To front")  },
  { "layers-lower-to-bottom", N_("To back")   }
};

static const PositionItem places[] =
{
  { "layers-align-top",    N_("Top")    },
  { "layers-align-left",   N_("Left")   },
  { "layers-align-middle", N_("Middle") },
  { "layers-align-center", N_("Center") },
  { "layers-align-bottom", N_("Bottom") },
  { "layers-align-right",  N_("Right")  }
};

typedef struct
{
  Gimp        *gimp;
  GimpContext *context;
  GtkWidget   *easy_panel;

  GtkWidget   *box;
  GtkWidget   *stack;
  GtkWidget   *items;         /*  for what is chosen             */
  GtkWidget   *tool_items;    /*  while another tool is in use   */
  GtkWidget   *done;
  GtkWidget   *showcase;      /*  while a picture is replaced    */

  GimpImage   *image;
  GimpLayer   *layer;         /*  not owned, only to compare     */
  Chosen       chosen;
  guint        idle_id;
  gboolean     narrow;        /*  not much room for the bar      */
  gboolean     updating;      /*  the widgets, not the picture   */

  GimpContext *font_context;
  GtkWidget   *size;
  GtkWidget   *color;
  GtkWidget   *align_icon;
  GtkWidget   *opacity;
  GtkWidget   *lock;
  GtkWidget   *light;         /*  how strong                     */
  GtkWidget   *light_off;
  GtkWidget   *effects;       /*  only for a replaced picture    */
  GtkWidget   *recolor[3];    /*  hue, strong, light             */
  GList       *styles;
} StudioBar;


static void   studio_bar_queue_update (StudioBar *bar);


/*  what is chosen  */

static GimpLayer *
studio_bar_get_layer (StudioBar *bar)
{
  GList *layers = bar->image ? gimp_image_get_selected_layers (bar->image) : NULL;

  return layers && ! layers->next ? layers->data : NULL;
}

static Chosen
studio_bar_get_chosen (StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);
  GimpItem  *item  = GIMP_ITEM (layer);
  GeglColor *color = NULL;
  gint       x, y;

  if (! bar->image)
    return CHOSEN_NOTHING;

  if (! layer)
    return gimp_image_get_selected_layers (bar->image) ? CHOSEN_SEVERAL :
                                                         CHOSEN_NOTHING;

  if (gimp_item_is_text_layer (item))
    return CHOSEN_TEXT;

  if (gimp_item_is_vector_layer (item))
    return CHOSEN_SHAPE;

  if (GIMP_IS_ADJUSTMENT_LAYER (layer))
    return CHOSEN_PHOTO;

  if (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER))
    return CHOSEN_STICKER;

  /*  what fills the page is not something on it  */
  gimp_item_get_offset (item, &x, &y);

  if (! gimp_layer_get_parent (layer)                                    &&
      layer == g_list_last (gimp_image_get_layer_iter (bar->image))->data &&
      x <= 0 && y <= 0                                                   &&
      x + gimp_item_get_width  (item) >= gimp_image_get_width  (bar->image) &&
      y + gimp_item_get_height (item) >= gimp_image_get_height (bar->image))
    {
      if (gimp_studio_get_plain_page (bar->image, &color))
        {
          g_object_unref (color);
          return CHOSEN_PAGE;
        }

      return CHOSEN_PHOTO;
    }

  return CHOSEN_PICTURE;
}

static GimpText *
studio_bar_get_text (StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  return layer && gimp_item_is_text_layer (GIMP_ITEM (layer)) ?
         gimp_text_layer_get_text (GIMP_TEXT_LAYER (layer)) : NULL;
}

/*  Without the outer tags. @found gets a letter for each of them.  */
static gchar *
markup_strip (GimpText *text,
              gchar     found[4])
{
  gchar *body;
  gint   n = 0;

  found[0] = '\0';

  if (text->markup)
    {
      const gchar *start = text->markup;
      gsize        length;

      if (g_str_has_prefix (start, "<markup>"))
        start += strlen ("<markup>");

      length = strlen (start);
      if (g_str_has_suffix (start, "</markup>"))
        length -= strlen ("</markup>");

      body = g_strndup (start, length);
    }
  else
    {
      body = g_markup_escape_text (text->text ? text->text : "", -1);
    }

  while (n < 3)
    {
      gsize length = strlen (body);

      if (length >= 7 && body[0] == '<' && body[2] == '>' &&
          strchr ("biu", body[1])                         &&
          body[length - 4] == '<' && body[length - 3] == '/' &&
          body[length - 2] == body[1]                     &&
          ! strchr (found, body[1]))
        {
          gchar  close[] = { '<', '/', body[1], '>', '\0' };
          gchar *inside;

          /*  "<b>one</b> and <b>two</b>" is not all bold  */
          if (strstr (body, close) != body + length - 4)
            break;

          found[n++] = body[1];
          found[n]   = '\0';

          inside = g_strndup (body + 3, length - 7);
          g_free (body);
          body = inside;
        }
      else
        {
          break;
        }
    }

  return body;
}


/*  changes  */

static void
studio_bar_text_style_toggled (GtkToggleButton *button,
                               StudioBar       *bar)
{
  const BarItem *item = g_object_get_data (G_OBJECT (button), "item");
  GimpText      *text = studio_bar_get_text (bar);
  gchar          found[4];
  gchar         *body;
  GString       *markup;
  const gchar   *all = "biu";
  gint           i;

  if (bar->updating || ! text)
    return;

  body   = markup_strip (text, found);
  markup = g_string_new (body);
  g_free (body);

  for (i = 2; i >= 0; i--)
    {
      gboolean active = strchr (found, all[i]) != NULL;

      if (all[i] == item->name[0])
        active = gtk_toggle_button_get_active (button);

      if (active)
        {
          gchar tag[8];

          g_snprintf (tag, sizeof (tag), "<%c>", all[i]);
          g_string_prepend (markup, tag);
          g_snprintf (tag, sizeof (tag), "</%c>", all[i]);
          g_string_append (markup, tag);
        }
    }

  g_string_prepend (markup, "<markup>");
  g_string_append  (markup, "</markup>");

  gimp_text_layer_set (GIMP_TEXT_LAYER (studio_bar_get_layer (bar)),
                       C_("undo-type", "Change Text"),
                       "markup", markup->str, NULL);
  gimp_image_flush (bar->image);

  g_string_free (markup, TRUE);
}

static void
studio_bar_font_changed (GimpContext *context,
                         GimpFont    *font,
                         StudioBar   *bar)
{
  GimpText *text = studio_bar_get_text (bar);

  if (bar->updating || ! text || ! font || text->font == font)
    return;

  gimp_text_layer_set (GIMP_TEXT_LAYER (studio_bar_get_layer (bar)),
                       C_("undo-type", "Change Font"),
                       "font", font, NULL);
  gimp_image_flush (bar->image);
}

static void
studio_bar_size_changed (GtkSpinButton *button,
                         StudioBar     *bar)
{
  GimpText *text = studio_bar_get_text (bar);
  gdouble   size = gtk_spin_button_get_value (button);

  if (bar->updating || ! text || fabs (text->font_size - size) < 0.05)
    return;

  gimp_text_layer_set (GIMP_TEXT_LAYER (studio_bar_get_layer (bar)),
                       C_("undo-type", "Change Text"),
                       "font-size", size, NULL);
  gimp_image_flush (bar->image);
}

static void
studio_bar_case_clicked (GtkWidget *widget,
                         StudioBar *bar)
{
  GimpText    *text = studio_bar_get_text (bar);
  GimpAction  *action;
  gchar       *plain = NULL;
  gchar       *upper;

  if (! text)
    return;

  if (text->text)
    plain = g_strdup (text->text);
  else if (text->markup)
    pango_parse_markup (text->markup, -1, 0, NULL, &plain, NULL, NULL);

  if (! plain)
    return;

  upper  = g_utf8_strup (plain, -1);
  action = gimp_ui_manager_find_action (menus_get_image_manager_singleton (bar->gimp),
                                        NULL,
                                        strcmp (plain, upper) ?
                                        "layers-text-upper" :
                                        "layers-text-title");
  g_free (upper);
  g_free (plain);

  if (action)
    gimp_action_activate (action);
}

static const gchar *
align_get_icon (GimpTextJustification justify)
{
  switch (justify)
    {
    case GIMP_TEXT_JUSTIFY_RIGHT:
      return GIMP_ICON_FORMAT_JUSTIFY_RIGHT;
    case GIMP_TEXT_JUSTIFY_CENTER:
      return GIMP_ICON_FORMAT_JUSTIFY_CENTER;
    case GIMP_TEXT_JUSTIFY_FILL:
      return GIMP_ICON_FORMAT_JUSTIFY_FILL;
    default:
      return GIMP_ICON_FORMAT_JUSTIFY_LEFT;
    }
}

static void
studio_bar_align_clicked (GtkWidget *widget,
                          StudioBar *bar)
{
  GimpText              *text = studio_bar_get_text (bar);
  GimpTextJustification  next;

  if (! text)
    return;

  next = (text->justify == GIMP_TEXT_JUSTIFY_LEFT   ? GIMP_TEXT_JUSTIFY_CENTER :
          text->justify == GIMP_TEXT_JUSTIFY_CENTER ? GIMP_TEXT_JUSTIFY_RIGHT  :
                                                      GIMP_TEXT_JUSTIFY_LEFT);

  gimp_text_layer_set (GIMP_TEXT_LAYER (studio_bar_get_layer (bar)),
                       C_("undo-type", "Change Text"),
                       "justify", next, NULL);
  gimp_image_flush (bar->image);
}

static void
studio_bar_color_changed (GimpColorButton *button,
                          StudioBar       *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);
  GeglColor *color;

  if (bar->updating || ! layer)
    return;

  color = gimp_color_button_get_color (button);

  switch (bar->chosen)
    {
    case CHOSEN_TEXT:
      gimp_text_layer_set (GIMP_TEXT_LAYER (layer), _("Text Color"),
                           "color", color, NULL);
      break;

    case CHOSEN_SHAPE:
      {
        GimpVectorLayer *shape = GIMP_VECTOR_LAYER (layer);
        GimpFillOptions *fill  = NULL;

        g_object_get (gimp_vector_layer_get_options (shape),
                      "fill-options", &fill, NULL);

        if (fill)
          {
            GimpFillOptions *changed = gimp_config_duplicate (GIMP_CONFIG (fill));

            gimp_fill_options_set_style (changed, GIMP_FILL_STYLE_FG_COLOR);
            gimp_context_set_foreground (GIMP_CONTEXT (changed), color);
            gimp_vector_layer_set (shape, C_("undo-type", "Shape Color"),
                                   "enable-fill",  TRUE,
                                   "fill-options", changed,
                                   NULL);
            gimp_vector_layer_refresh (shape);
            g_object_unref (changed);
            g_object_unref (fill);
          }
      }
      break;

    case CHOSEN_PAGE:
      gimp_studio_set_page_color (bar->context, color);
      break;

    default:
      break;
    }

  gimp_image_flush (bar->image);
  g_object_unref (color);
}

static void
studio_bar_opacity_changed (GtkRange  *range,
                            StudioBar *bar)
{
  gdouble   opacity = gtk_range_get_value (range) / 100.0;
  GList    *layers;
  GList    *list;
  GimpUndo *undo;
  gboolean  push_undo = TRUE;

  if (bar->updating || ! bar->image)
    return;

  layers = gimp_image_get_selected_layers (bar->image);

  if (! layers)
    return;

  if (! layers->next)
    {
      undo = gimp_image_undo_can_compress (bar->image, GIMP_TYPE_ITEM_UNDO,
                                           GIMP_UNDO_LAYER_OPACITY);

      if (undo && GIMP_ITEM_UNDO (undo)->item == layers->data)
        push_undo = FALSE;
    }

  for (list = layers; list; list = g_list_next (list))
    gimp_layer_set_opacity (list->data, opacity, push_undo);

  gimp_image_flush (bar->image);
}

static void
studio_bar_action_clicked (GtkWidget  *widget,
                           GimpAction *action)
{
  gimp_action_activate (action);
}

static void
studio_bar_page_clicked (GtkWidget *widget,
                         StudioBar *bar)
{
  const BarItem *item = g_object_get_data (G_OBJECT (widget), "item");

  gimp_easy_panel_open (bar->easy_panel, item->name);
}

static void
studio_bar_replace_clicked (GtkWidget *widget,
                            StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  if (layer && gimp_showcase_is_possible (layer))
    {
      GimpLayer *picture = gimp_showcase_find_picture (layer);

      /*  the paper was chosen, but it is the picture on it that is meant  */
      if (picture != layer)
        {
          GList *layers = g_list_prepend (NULL, picture);

          layer = picture;
          gimp_image_set_selected_layers (bar->image, layers);
          gimp_image_flush (bar->image);
          g_list_free (layers);
        }

      gimp_studio_showcase_start (bar->context, layer);
      gimp_easy_panel_open (bar->easy_panel, "studio-uploads");
    }
}

static void
studio_bar_effects_clicked (GtkWidget *widget,
                            StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  if (layer && gimp_showcase_is_possible (layer))
    gimp_studio_showcase_reopen (bar->context, layer);
}

static void
studio_bar_background_clicked (GtkWidget *widget,
                               StudioBar *bar)
{
  gimp_easy_panel_remove_background (bar->easy_panel);
}

static void
studio_bar_grab_clicked (GtkWidget *widget,
                         StudioBar *bar)
{
  gimp_easy_panel_grab_subject (bar->easy_panel);
}

/*  Again after it was moved: what is behind it now counts  */
static void
studio_bar_light_again (GtkWidget *widget,
                        StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  if (layer && gimp_layer_match_light (layer, -1.0))
    gimp_image_flush (bar->image);

  studio_bar_queue_update (bar);
}

/*  The first click on "Match Light" does it. The slider is there to change it  */
static void
studio_bar_light_shown (GtkWidget *popover,
                        StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  if (layer && ! gimp_layer_get_match_light_strength (layer, NULL))
    studio_bar_light_again (popover, bar);
}

static void
studio_bar_light_removed (GtkWidget *widget,
                          StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  gtk_popover_popdown (GTK_POPOVER (gtk_widget_get_ancestor (widget,
                                                             GTK_TYPE_POPOVER)));

  if (layer)
    {
      gimp_layer_unmatch_light (layer);
      gimp_image_flush (bar->image);
    }

  studio_bar_queue_update (bar);
}

static void
studio_bar_light_changed (GtkRange  *range,
                          StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  if (bar->updating || ! layer)
    return;

  /*  one step to undo for each time that the slider is used  */
  gimp_layer_set_match_light_strength (layer, gtk_range_get_value (range),
                                       ! gimp_image_undo_can_compress (bar->image,
                                                                       GIMP_TYPE_DRAWABLE_FILTER_UNDO,
                                                                       GIMP_UNDO_FILTER_MODIFIED));
  gimp_image_flush (bar->image);
}

static GtkWidget *
studio_bar_light_new (StudioBar *bar)
{
  GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *label;
  GtkWidget *button;

  label = gtk_label_new (_("How strong"));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);

  bar->light = gtk_scale_new_with_range (GTK_ORIENTATION_HORIZONTAL,
                                         0.0, 100.0, 1.0);
  gtk_scale_set_value_pos (GTK_SCALE (bar->light), GTK_POS_RIGHT);
  gtk_scale_set_digits (GTK_SCALE (bar->light), 0);
  gtk_widget_set_size_request (bar->light, 260, -1);
  gtk_box_pack_start (GTK_BOX (box), bar->light, FALSE, FALSE, 0);
  g_signal_connect (bar->light, "value-changed",
                    G_CALLBACK (studio_bar_light_changed), bar);

  gtk_box_pack_start (GTK_BOX (box), row, FALSE, FALSE, 0);

  button = gtk_button_new_with_label (_("Match again"));
  gtk_style_context_add_class (gtk_widget_get_style_context (button), "framed");
  gtk_widget_set_tooltip_text (button, _("After you have moved it, or changed "
                                         "what is behind it"));
  gtk_box_pack_start (GTK_BOX (row), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (studio_bar_light_again), bar);

  button = gtk_button_new_with_label (_("Take it away"));
  gtk_style_context_add_class (gtk_widget_get_style_context (button), "framed");
  gtk_box_pack_start (GTK_BOX (row), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (studio_bar_light_removed), bar);
  bar->light_off = button;

  return box;
}

static void
studio_bar_recolor_changed (GtkRange  *range,
                            StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  if (bar->updating || ! layer)
    return;

  gimp_layer_set_recolor (layer,
                          gtk_range_get_value (GTK_RANGE (bar->recolor[0])),
                          gtk_range_get_value (GTK_RANGE (bar->recolor[1])),
                          gtk_range_get_value (GTK_RANGE (bar->recolor[2])),
                          ! gimp_image_undo_can_compress (bar->image,
                                                          GIMP_TYPE_DRAWABLE_FILTER_UNDO,
                                                          GIMP_UNDO_FILTER_MODIFIED));
  gimp_image_flush (bar->image);
}

static void
studio_bar_recolor_reset (GtkWidget *widget,
                          StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  if (layer)
    {
      gimp_layer_set_recolor (layer, 0.0, 0.0, 0.0, TRUE);
      gimp_image_flush (bar->image);
    }

  studio_bar_queue_update (bar);
}

static GtkWidget *
studio_bar_recolor_new (StudioBar *bar)
{
  static const struct
  {
    const gchar *label;
    gdouble      limit;
  }
  sliders[] =
  {
    { N_("Color"),     180.0 },
    { N_("Strength"),  100.0 },
    { N_("Lightness"), 100.0 }
  };

  GtkWidget *grid = gtk_grid_new ();
  GtkWidget *button;
  gint       i;

  gtk_grid_set_column_spacing (GTK_GRID (grid), 8);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 4);

  for (i = 0; i < G_N_ELEMENTS (sliders); i++)
    {
      GtkWidget *label = gtk_label_new (gettext (sliders[i].label));
      GtkWidget *scale = gtk_scale_new_with_range (GTK_ORIENTATION_HORIZONTAL,
                                                   - sliders[i].limit,
                                                   sliders[i].limit, 1.0);

      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_scale_set_draw_value (GTK_SCALE (scale), FALSE);
      gtk_scale_add_mark (GTK_SCALE (scale), 0.0, GTK_POS_BOTTOM, NULL);
      gtk_widget_set_size_request (scale, 230, -1);
      gtk_range_set_value (GTK_RANGE (scale), 0.0);
      g_signal_connect (scale, "value-changed",
                        G_CALLBACK (studio_bar_recolor_changed), bar);

      gtk_grid_attach (GTK_GRID (grid), label, 0, i, 1, 1);
      gtk_grid_attach (GTK_GRID (grid), scale, 1, i, 1, 1);
      bar->recolor[i] = scale;
    }

  button = gtk_button_new_with_label (_("As it was"));
  gtk_style_context_add_class (gtk_widget_get_style_context (button), "framed");
  g_signal_connect (button, "clicked",
                    G_CALLBACK (studio_bar_recolor_reset), bar);
  gtk_grid_attach (GTK_GRID (grid), button, 0, i, 2, 1);

  return grid;
}

static void
studio_bar_copy_clicked (GtkWidget *widget,
                         StudioBar *bar)
{
  gimp_studio_duplicate (bar->context);
}

static void
studio_bar_crop_clicked (GtkWidget *widget,
                         StudioBar *bar)
{
  GimpToolInfo *tool = gimp_get_tool_info (bar->gimp, "gimp-crop-tool");

  if (tool)
    {
      gimp_context_set_tool (bar->context, tool);

      /*  only the picture that is chosen, not the whole page. The tool sets this
       *  itself when it starts.
       */
      g_object_set (tool->tool_options,
                    "layer-only", bar->chosen == CHOSEN_PICTURE, NULL);
    }
}

static void
studio_bar_done_clicked (GtkWidget *widget,
                         StudioBar *bar)
{
  GimpToolInfo *tool    = gimp_get_tool_info (bar->gimp, "gimp-move-tool");
  GimpTool     *active  = tool_manager_get_active (bar->gimp);
  GimpDisplay  *display = active ? active->display : NULL;

  /*  what it waits with Enter for is done  */
  if (display)
    {
      tool_manager_control_active (bar->gimp, GIMP_TOOL_ACTION_COMMIT, display);
      tool_manager_control_active (bar->gimp, GIMP_TOOL_ACTION_HALT, display);
    }

  if (tool)
    {
      g_object_set (tool->tool_options, "move-current", FALSE, NULL);
      gimp_context_set_tool (bar->context, tool);
    }
}


/*  the widgets  */

static GtkWidget *
studio_bar_button_new (const BarItem *item,
                       gboolean       toggle)
{
  GtkWidget *button = toggle ? gtk_toggle_button_new () : gtk_button_new ();
  GtkWidget *child;

  if (item->icon)
    child = gtk_image_new_from_icon_name (item->icon, GTK_ICON_SIZE_MENU);
  else
    child = gtk_label_new (item->label ? gettext (item->label) : NULL);

  gtk_container_add (GTK_CONTAINER (button), child);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);

  if (item->tooltip)
    {
      gtk_widget_set_tooltip_text (button, gettext (item->tooltip));
      atk_object_set_name (gtk_widget_get_accessible (button),
                           gettext (item->tooltip));
    }

  g_object_set_data (G_OBJECT (button), "item", (gpointer) item);

  return button;
}

/*  A button that opens @content below it  */
/*  The tooltip would cover what has just opened  */
static void
studio_bar_popover_toggled (GtkToggleButton *button,
                            gpointer         data)
{
  gtk_widget_set_has_tooltip (GTK_WIDGET (button),
                              ! gtk_toggle_button_get_active (button));
}

static GtkWidget *
studio_bar_popover_new (const BarItem *item,
                        GtkWidget     *content)
{
  GtkWidget *button = gtk_menu_button_new ();
  GtkWidget *popover;
  GtkWidget *child;

  child = gtk_bin_get_child (GTK_BIN (button));
  if (child)
    gtk_widget_destroy (child);

  if (item->icon)
    child = gtk_image_new_from_icon_name (item->icon, GTK_ICON_SIZE_MENU);
  else
    child = gtk_label_new (gettext (item->label));
  gtk_container_add (GTK_CONTAINER (button), child);

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text (button, gettext (item->tooltip));

  popover = gtk_popover_new (button);
  gtk_style_context_add_class (gtk_widget_get_style_context (popover),
                               "studio-popover");
  g_object_set (content, "margin", 10, NULL);
  gtk_container_add (GTK_CONTAINER (popover), content);
  gtk_widget_show_all (content);
  gtk_menu_button_set_popover (GTK_MENU_BUTTON (button), popover);
  g_signal_connect (button, "toggled",
                    G_CALLBACK (studio_bar_popover_toggled), NULL);

  return button;
}

static void
studio_bar_add_position (StudioBar          *bar,
                         GtkWidget          *grid,
                         const PositionItem *items,
                         gint                n_items,
                         gint                row)
{
  gint i;

  for (i = 0; i < n_items; i++)
    {
      GimpAction *action =
        gimp_ui_manager_find_action (menus_get_image_manager_singleton (bar->gimp),
                                     NULL, items[i].action);
      GtkWidget  *button;
      GtkWidget  *box;

      if (! action)
        continue;

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_can_focus (button, FALSE);

      box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
      gtk_container_add (GTK_CONTAINER (button), box);
      if (gimp_action_get_icon_name (action))
        gtk_box_pack_start (GTK_BOX (box),
                            gtk_image_new_from_icon_name (gimp_action_get_icon_name (action),
                                                          GTK_ICON_SIZE_MENU),
                            FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (box),
                          gtk_label_new (gettext (items[i].label)),
                          FALSE, FALSE, 0);

      g_object_bind_property (action, "sensitive",
                              button, "sensitive",
                              G_BINDING_SYNC_CREATE);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (studio_bar_action_clicked),
                        action);

      gtk_grid_attach (GTK_GRID (grid), button, i % 2, row + i / 2, 1, 1);
    }
}

static void
studio_bar_lock_toggled (GtkToggleButton *button,
                         StudioBar       *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);

  if (bar->updating || ! layer)
    return;

  gimp_item_set_lock_position (GIMP_ITEM (layer),
                               gtk_toggle_button_get_active (button), TRUE);
  gimp_image_flush (bar->image);
}

static GtkWidget *
studio_bar_position_new (StudioBar *bar)
{
  GtkWidget *grid = gtk_grid_new ();
  GtkWidget *label;
  GtkWidget *check;

  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 4);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);

  studio_bar_add_position (bar, grid, orders, G_N_ELEMENTS (orders), 0);

  label = gtk_label_new (_("On the page"));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_style_context_add_class (gtk_widget_get_style_context (label), "heading");
  gtk_grid_attach (GTK_GRID (grid), label, 0, 2, 2, 1);

  studio_bar_add_position (bar, grid, places, G_N_ELEMENTS (places), 3);

  /*  the frames and backgrounds of templates are  */
  check = gtk_check_button_new_with_label (_("Stays where it is"));
  gtk_widget_set_tooltip_text (check, _("It can not be dragged away by accident"));
  gtk_widget_set_margin_top (check, 8);
  gtk_grid_attach (GTK_GRID (grid), check, 0, 7, 2, 1);
  g_signal_connect (check, "toggled",
                    G_CALLBACK (studio_bar_lock_toggled), bar);
  bar->lock = check;

  check = gtk_check_button_new_with_label (_("List of all layers"));
  g_object_bind_property (bar->gimp->config, "studio-layers",
                          check, "active",
                          G_BINDING_SYNC_CREATE | G_BINDING_BIDIRECTIONAL);
  gtk_grid_attach (GTK_GRID (grid), check, 0, 8, 2, 1);

  return grid;
}

static GtkWidget *
studio_bar_item_new (StudioBar     *bar,
                     const BarItem *item)
{
  GtkWidget *widget = NULL;

  switch (item->type)
    {
    case ITEM_FONT:
      widget = gimp_font_box_new (NULL, bar->font_context, NULL, 2);
      gimp_tool_options_bar_widen_entry (widget, NULL);
      gtk_widget_set_valign (widget, GTK_ALIGN_CENTER);
      gtk_widget_set_tooltip_text (widget, _("Font"));
      break;

    case ITEM_SIZE:
      widget = gtk_spin_button_new_with_range (1.0, 8000.0, 1.0);
      gtk_spin_button_set_digits (GTK_SPIN_BUTTON (widget), 0);
      gtk_entry_set_width_chars (GTK_ENTRY (widget), 4);
      gtk_widget_set_valign (widget, GTK_ALIGN_CENTER);
      gtk_widget_set_tooltip_text (widget, _("Size of the letters"));
      g_signal_connect (widget, "value-changed",
                        G_CALLBACK (studio_bar_size_changed), bar);
      bar->size = widget;
      break;

    case ITEM_COLOR:
      {
        GeglColor *black = gegl_color_new ("black");

        widget = gimp_color_panel_new (_("Choose any color"), black,
                                       GIMP_COLOR_AREA_FLAT, 34, 22);
        gimp_color_panel_set_context (GIMP_COLOR_PANEL (widget), bar->context);
        gimp_color_button_set_update (GIMP_COLOR_BUTTON (widget), FALSE);
        gtk_widget_set_valign (widget, GTK_ALIGN_CENTER);
        gtk_widget_set_tooltip_text (widget, gettext (item->tooltip));
        gtk_style_context_add_class (gtk_widget_get_style_context (widget),
                                     "color");
        g_signal_connect (widget, "color-changed",
                          G_CALLBACK (studio_bar_color_changed), bar);
        g_object_unref (black);
        bar->color = widget;
      }
      break;

    case ITEM_STYLE:
      widget = studio_bar_button_new (item, TRUE);
      g_signal_connect (widget, "toggled",
                        G_CALLBACK (studio_bar_text_style_toggled), bar);
      bar->styles = g_list_prepend (bar->styles, widget);
      break;

    case ITEM_CASE:
      widget = studio_bar_button_new (item, FALSE);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_case_clicked), bar);
      break;

    case ITEM_ALIGN:
      widget = studio_bar_button_new (item, FALSE);
      gtk_widget_destroy (gtk_bin_get_child (GTK_BIN (widget)));
      bar->align_icon = gtk_image_new ();
      gtk_container_add (GTK_CONTAINER (widget), bar->align_icon);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_align_clicked), bar);
      break;

    case ITEM_PAGE:
      widget = studio_bar_button_new (item, FALSE);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_page_clicked), bar);
      break;

    case ITEM_REPLACE:
      widget = studio_bar_button_new (item, FALSE);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_replace_clicked), bar);
      break;

    case ITEM_EFFECTS:
      widget = studio_bar_button_new (item, FALSE);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_effects_clicked), bar);
      bar->effects = widget;
      break;

    case ITEM_BACKGROUND:
      widget = studio_bar_button_new (item, FALSE);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_background_clicked), bar);
      break;

    case ITEM_GRAB:
      widget = studio_bar_button_new (item, FALSE);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_grab_clicked), bar);
      break;

    case ITEM_LIGHT:
      widget = studio_bar_popover_new (item, studio_bar_light_new (bar));
      g_signal_connect (gtk_menu_button_get_popover (GTK_MENU_BUTTON (widget)),
                        "show",
                        G_CALLBACK (studio_bar_light_shown), bar);
      break;

    case ITEM_RECOLOR:
      widget = studio_bar_popover_new (item, studio_bar_recolor_new (bar));
      break;

    case ITEM_COPY:
      widget = studio_bar_button_new (item, FALSE);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_copy_clicked), bar);
      break;

    case ITEM_CROP:
      widget = studio_bar_button_new (item, FALSE);
      g_signal_connect (widget, "clicked",
                        G_CALLBACK (studio_bar_crop_clicked), bar);
      break;

    case ITEM_ACTION:
      {
        GimpAction *action =
          gimp_ui_manager_find_action (menus_get_image_manager_singleton (bar->gimp),
                                       NULL, item->name);

        if (! action)
          return NULL;

        widget = studio_bar_button_new (item, FALSE);
        g_object_bind_property (action, "sensitive",
                                widget, "sensitive",
                                G_BINDING_SYNC_CREATE);
        g_signal_connect (widget, "clicked",
                          G_CALLBACK (studio_bar_action_clicked), action);
      }
      break;

    case ITEM_OPACITY:
      {
        GtkWidget *scale = gtk_scale_new_with_range (GTK_ORIENTATION_HORIZONTAL,
                                                     0.0, 100.0, 1.0);

        gtk_scale_set_value_pos (GTK_SCALE (scale), GTK_POS_RIGHT);
        gtk_scale_set_digits (GTK_SCALE (scale), 0);
        gtk_widget_set_size_request (scale, 220, -1);
        g_signal_connect (scale, "value-changed",
                          G_CALLBACK (studio_bar_opacity_changed), bar);
        bar->opacity = scale;
        widget = studio_bar_popover_new (item, scale);
      }
      break;

    case ITEM_POSITION:
      widget = studio_bar_popover_new (item, studio_bar_position_new (bar));
      break;

    case ITEM_SEPARATOR:
      widget = gtk_separator_new (GTK_ORIENTATION_VERTICAL);
      break;
    }

  return widget;
}

static void
studio_bar_build (StudioBar *bar)
{
  gint i;

  bar->size       = NULL;
  bar->color      = NULL;
  bar->align_icon = NULL;
  bar->opacity    = NULL;
  bar->light      = NULL;
  bar->lock       = NULL;
  bar->light_off  = NULL;
  bar->effects    = NULL;
  bar->recolor[0] = NULL;
  g_clear_pointer (&bar->styles, g_list_free);

  gtk_container_foreach (GTK_CONTAINER (bar->items),
                         (GtkCallback) gtk_widget_destroy, NULL);

  for (i = 0; i < G_N_ELEMENTS (bar_items); i++)
    if (bar_items[i].chosen & bar->chosen)
      {
        GtkWidget *widget = studio_bar_item_new (bar, &bar_items[i]);

        if (widget)
          {
            gtk_box_pack_start (GTK_BOX (bar->items), widget, FALSE, FALSE, 0);
            gtk_widget_show_all (widget);
          }
      }
}

static void
studio_bar_sync (StudioBar *bar)
{
  GimpLayer *layer = studio_bar_get_layer (bar);
  GimpText  *text  = studio_bar_get_text (bar);
  GeglColor *color = NULL;

  bar->updating = TRUE;

  if (text)
    {
      gchar  found[4];
      GList *list;

      g_free (markup_strip (text, found));

      for (list = bar->styles; list; list = g_list_next (list))
        {
          const BarItem *item = g_object_get_data (list->data, "item");

          gtk_toggle_button_set_active (list->data,
                                        strchr (found, item->name[0]) != NULL);
        }

      if (text->font)
        gimp_context_set_font (bar->font_context, text->font);
      if (bar->size)
        gtk_spin_button_set_value (GTK_SPIN_BUTTON (bar->size),
                                   text->font_size);
      if (bar->align_icon)
        gtk_image_set_from_icon_name (GTK_IMAGE (bar->align_icon),
                                      align_get_icon (text->justify),
                                      GTK_ICON_SIZE_MENU);
      color = g_object_ref (text->color);
    }
  else if (bar->chosen == CHOSEN_SHAPE)
    {
      GimpFillOptions *fill = NULL;

      g_object_get (gimp_vector_layer_get_options (GIMP_VECTOR_LAYER (layer)),
                    "fill-options", &fill, NULL);
      if (fill)
        {
          color = g_object_ref (gimp_context_get_foreground (GIMP_CONTEXT (fill)));
          g_object_unref (fill);
        }
    }
  else if (bar->chosen == CHOSEN_PAGE)
    {
      gimp_studio_get_plain_page (bar->image, &color);
    }

  if (color)
    {
      if (bar->color)
        gimp_color_button_set_color (GIMP_COLOR_BUTTON (bar->color), color);
      g_object_unref (color);
    }

  if (bar->opacity && bar->image && gimp_image_get_selected_layers (bar->image))
    gtk_range_set_value (GTK_RANGE (bar->opacity),
                         100.0 * gimp_layer_get_opacity (gimp_image_get_selected_layers (bar->image)->data));

  if (bar->lock)
    {
      gtk_widget_set_sensitive (bar->lock, layer != NULL);
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (bar->lock),
                                    layer && gimp_item_get_lock_position (GIMP_ITEM (layer)));
    }

  if (bar->effects)
    gtk_widget_set_visible (bar->effects,
                            layer && gimp_showcase_is_possible (layer) &&
                            gimp_showcase_has_photo (layer));

  if (bar->recolor[0] && layer)
    {
      gdouble values[3];
      gint    i;

      gimp_layer_get_recolor (layer, &values[0], &values[1], &values[2]);

      for (i = 0; i < 3; i++)
        gtk_range_set_value (GTK_RANGE (bar->recolor[i]), values[i]);
    }

  if (bar->light && layer)
    {
      gdouble  strength = 0.0;
      gboolean matched  = gimp_layer_get_match_light_strength (layer, &strength);

      gtk_range_set_value (GTK_RANGE (bar->light), strength);
      gtk_widget_set_sensitive (bar->light,     matched);
      gtk_widget_set_sensitive (bar->light_off, matched);
    }

  bar->updating = FALSE;
}

static gboolean
studio_bar_update_idle (gpointer data)
{
  StudioBar    *bar    = data;
  GimpToolInfo *tool   = gimp_context_get_tool (bar->context);
  gboolean      moves  = (tool && ! strcmp (gimp_object_get_name (tool),
                                            "gimp-move-tool"));
  Chosen        chosen;

  bar->idle_id = 0;

  /*  1280 or 1366 pixels, or a large screen with large letters  */
  if (bar->narrow)
    gtk_style_context_add_class (gtk_widget_get_style_context (bar->stack),
                                 "narrow");
  else
    gtk_style_context_remove_class (gtk_widget_get_style_context (bar->stack),
                                    "narrow");
  gtk_box_set_spacing (GTK_BOX (bar->items), bar->narrow ? 1 : 3);

  if (! gtk_widget_get_mapped (bar->box))
    return G_SOURCE_REMOVE;

  chosen = studio_bar_get_chosen (bar);

  if (chosen != bar->chosen)
    {
      bar->chosen = chosen;
      studio_bar_build (bar);
    }

  studio_bar_sync (bar);

  gtk_stack_set_visible_child (GTK_STACK (bar->stack),
                               gimp_studio_showcase_is_active (bar->image) ?
                               bar->showcase :
                               moves ? bar->items :
                                       gtk_widget_get_parent (bar->done));

  /*  an empty bar is only a line that disturbs  */
  gtk_widget_set_opacity (bar->stack,
                          bar->image && (! moves || chosen) ? 1.0 : 0.0);

  return G_SOURCE_REMOVE;
}

static void
studio_bar_queue_update (StudioBar *bar)
{
  if (! bar->idle_id)
    bar->idle_id = g_idle_add (studio_bar_update_idle, bar);
}

static void
studio_bar_size_allocate (GtkWidget     *box,
                          GtkAllocation *allocation,
                          StudioBar     *bar)
{
  /*  the bar itself is never smaller than what is in it  */
  gboolean narrow =
    gtk_widget_get_allocated_width (gtk_widget_get_toplevel (box)) < 1500;

  if (narrow != bar->narrow)
    {
      bar->narrow = narrow;
      studio_bar_queue_update (bar);
    }
}

static void
studio_bar_image_changed (GimpContext *context,
                          GimpImage   *image,
                          StudioBar   *bar)
{
  if (image != bar->image)
    {
      if (bar->image)
        {
          g_signal_handlers_disconnect_by_func (bar->image,
                                                studio_bar_queue_update, bar);
          g_clear_weak_pointer (&bar->image);
        }

      if (image)
        {
          g_set_weak_pointer (&bar->image, image);
          g_signal_connect_swapped (image, "selected-layers-changed",
                                    G_CALLBACK (studio_bar_queue_update), bar);
          g_signal_connect_swapped (image, "undo-event",
                                    G_CALLBACK (studio_bar_queue_update), bar);
        }
    }

  studio_bar_queue_update (bar);
}

static void
studio_bar_destroy (GtkWidget *box,
                    StudioBar *bar)
{
  studio_bar_image_changed (bar->context, NULL, bar);
  g_clear_handle_id (&bar->idle_id, g_source_remove);
  g_signal_handlers_disconnect_by_data (bar->context, bar);
  g_signal_handlers_disconnect_by_data (bar->font_context, bar);
}

static void
studio_bar_free (StudioBar *bar)
{
  g_list_free (bar->styles);
  g_object_unref (bar->font_context);
  g_object_unref (bar->context);
  g_free (bar);
}


/*  public functions  */

GtkWidget *
gimp_studio_bar_new (GimpContext   *context,
                     GimpUIManager *ui_manager,
                     GtkWidget     *easy_panel)
{
  StudioBar *bar;
  GtkWidget *hbox;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (GIMP_IS_UI_MANAGER (ui_manager), NULL);

  bar = g_new0 (StudioBar, 1);

  bar->gimp       = context->gimp;
  bar->context    = g_object_ref (context);
  bar->easy_panel = easy_panel;
  bar->box        = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_widget_set_name (bar->box, "gimp-studio-bar");
  g_object_set_data_full (G_OBJECT (bar->box), "gimp-studio-bar", bar,
                          (GDestroyNotify) studio_bar_free);

  bar->font_context = gimp_context_new (context->gimp, "Studio", context);
  gimp_context_define_property (bar->font_context, GIMP_CONTEXT_PROP_FONT, TRUE);
  g_signal_connect (bar->font_context, "font-changed",
                    G_CALLBACK (studio_bar_font_changed), bar);

  bar->stack = gtk_stack_new ();
  /*  the page must not jump when something else is chosen  */
  gtk_widget_set_size_request (bar->stack, -1, 44);
  gtk_stack_set_hhomogeneous (GTK_STACK (bar->stack), FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (bar->stack),
                               "studio-pill");
  gtk_widget_set_margin_top (bar->stack, 7);
  gtk_widget_set_margin_bottom (bar->stack, 7);
  gtk_widget_set_margin_start (bar->stack, 8);
  gtk_widget_set_margin_end (bar->stack, 8);
  gtk_box_set_center_widget (GTK_BOX (bar->box), bar->stack);

  bar->items = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 3);
  gtk_container_add (GTK_CONTAINER (bar->stack), bar->items);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_container_add (GTK_CONTAINER (bar->stack), hbox);

  bar->tool_items = gimp_tool_options_bar_new (context, ui_manager);
  gimp_tool_options_bar_set_studio (GIMP_TOOL_OPTIONS_BAR (bar->tool_items));
  gtk_box_pack_start (GTK_BOX (hbox), bar->tool_items, TRUE, TRUE, 0);

  bar->done = gtk_button_new_with_label (_("Done"));
  gtk_widget_set_can_focus (bar->done, FALSE);
  gtk_widget_set_valign (bar->done, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text (bar->done,
                               _("Finish this, and choose something else"));
  gtk_style_context_add_class (gtk_widget_get_style_context (bar->done),
                               "studio-done");
  g_signal_connect (bar->done, "clicked",
                    G_CALLBACK (studio_bar_done_clicked), bar);
  gtk_box_pack_start (GTK_BOX (hbox), bar->done, FALSE, FALSE, 0);

  bar->showcase = gimp_studio_showcase_tools_new (easy_panel);
  gtk_container_add (GTK_CONTAINER (bar->stack), bar->showcase);
  gimp_studio_showcase_watch (G_OBJECT (bar->box),
                              (GimpStudioShowcaseFunc) studio_bar_queue_update, bar);

  gtk_widget_show_all (bar->stack);

  /*  else it begins with the only one that was shown before, for replacing  */
  gtk_stack_set_visible_child (GTK_STACK (bar->stack), bar->items);

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (studio_bar_image_changed), bar);
  g_signal_connect_data (context, "tool-changed",
                         G_CALLBACK (studio_bar_queue_update), bar, NULL,
                         G_CONNECT_SWAPPED | G_CONNECT_AFTER);
  g_signal_connect_swapped (bar->box, "map",
                            G_CALLBACK (studio_bar_queue_update), bar);
  g_signal_connect (bar->box, "size-allocate",
                    G_CALLBACK (studio_bar_size_allocate), bar);
  g_signal_connect (bar->box, "destroy",
                    G_CALLBACK (studio_bar_destroy), bar);

  studio_bar_image_changed (context, gimp_context_get_image (context), bar);

  return bar->box;
}
