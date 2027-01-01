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

/* gimpeasywidgets.c — Small parts that the pages of Easy Mode share.
 *
 * exports: see gimpeasywidgets.h
 * used_by: app/display/gimpeasypanel.c, gimpeasyfaces.c, gimpeasylooks.c,
 *          gimpeasyportrait.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | easy mode | created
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

#include "core/gimpadjustmentlayer.h"
#include "core/gimpimage.h"
#include "core/gimpimage-faces.h"
#include "core/gimpimage-auto-edit.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimplayer.h"

#include "path/gimpvectorlayer.h"

#include "text/gimptextlayer.h"

#include "widgets/gimpwidgets-utils.h"

#include "tools/gimpinktool.h"
#include "tools/gimpmybrushtool.h"
#include "tools/gimppaintbrushtool.h"

#include "gimpeasyphotos.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define FACE_KEY  "gimpcraft-easy-face"
#define FACE_SIZE 44
/*  the guests of a wedding  */
#define MANY_FACES      12
#define FACE_SIZE_MANY  28


typedef struct
{
  GimpEasyColorFunc func;
  gpointer          data;
  GtkWidget        *any_color;  /*  only its own one  */
} ColorCallback;

/*  public functions  */

GtkWidget *
gimp_easy_label_new (const gchar *text,
                     const gchar *style)
{
  GtkWidget *label = gtk_label_new (text);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 28);
  if (style)
    gtk_style_context_add_class (gtk_widget_get_style_context (label), style);

  return label;
}

GtkWidget *
gimp_easy_card_new (const gchar  *icon_name,
                    const gchar  *title,
                    const gchar  *text,
                    GtkWidget   **text_label)
{
  GtkWidget *card;
  GtkWidget *hbox;
  GtkWidget *vbox;
  GtkWidget *icon;
  GtkWidget *label;

  card = gtk_button_new ();
  gtk_button_set_relief (GTK_BUTTON (card), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (card, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (card), "card");

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_container_add (GTK_CONTAINER (card), hbox);

  icon = gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_LARGE_TOOLBAR);
  gtk_widget_set_valign (icon, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (hbox), icon, FALSE, FALSE, 0);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 1);
  gtk_widget_set_valign (vbox, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (hbox), vbox, TRUE, TRUE, 0);

  label = gimp_easy_label_new (title, "title");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  label = gimp_easy_label_new (text, "text");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  if (text_label)
    *text_label = label;

  return card;
}

GtkWidget *
gimp_easy_slider_new (const gchar    *title,
                      gdouble         lower,
                      gdouble         upper,
                      GtkAdjustment **adjustment)
{
  GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  GtkWidget *scale;

  *adjustment = gtk_adjustment_new (0.0, lower, upper, 0.01, 0.1, 0.0);
  scale = gtk_scale_new (GTK_ORIENTATION_HORIZONTAL, *adjustment);
  gtk_scale_set_draw_value (GTK_SCALE (scale), FALSE);
  gtk_scale_set_has_origin (GTK_SCALE (scale), lower >= 0.0);

  /*  both ways from the middle, where nothing is changed  */
  if (lower < 0.0)
    gtk_scale_add_mark (GTK_SCALE (scale), 0.0, GTK_POS_BOTTOM, NULL);

  gtk_style_context_add_class (gtk_widget_get_style_context (vbox), "slider");
  gtk_box_pack_start (GTK_BOX (vbox), gimp_easy_label_new (title, NULL),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
  g_object_set_data (G_OBJECT (vbox), "scale", scale);
  gtk_widget_show_all (vbox);

  return vbox;
}

void
gimp_easy_slider_add_mark (GtkWidget   *slider,
                           gdouble      value,
                           const gchar *text)
{
  gtk_scale_add_mark (g_object_get_data (G_OBJECT (slider), "scale"),
                      value, GTK_POS_BOTTOM, text);
}

GeglColor *
gimp_easy_color_new (guint32 rgb)
{
  GeglColor *color     = gegl_color_new (NULL);
  guchar     pixel[3];

  pixel[0] = (rgb >> 16) & 0xff;
  pixel[1] = (rgb >>  8) & 0xff;
  pixel[2] = rgb         & 0xff;
  gegl_color_set_pixel (color, babl_format ("R'G'B' u8"), pixel);

  return color;
}

static void
easy_color_changed (GimpColorButton *button,
                    ColorCallback   *callback)
{
  GeglColor *color = gimp_color_button_get_color (button);

  callback->func (color, callback->data);
  g_object_unref (color);
}

/*  Which color it is now  */
static void
easy_color_show (ColorCallback *callback,
                 GeglColor     *color)
{
  if (callback->any_color)
    {
      g_signal_handlers_block_by_func (callback->any_color,
                                       easy_color_changed, callback);
      gimp_color_button_set_color (GIMP_COLOR_BUTTON (callback->any_color),
                                   color);
      g_signal_handlers_unblock_by_func (callback->any_color,
                                         easy_color_changed, callback);
    }
}

static void
easy_color_clicked (GtkWidget     *button,
                    ColorCallback *callback)
{
  GeglColor *color = g_object_get_data (G_OBJECT (button), "color");

  easy_color_show (callback, color);
  callback->func (color, callback->data);
}

static gboolean
easy_color_draw (GtkWidget *area,
                 cairo_t   *cr,
                 gpointer   data)
{
  guint32 rgb  = GPOINTER_TO_UINT (data);
  gdouble w    = gtk_widget_get_allocated_width (area);
  gdouble h    = gtk_widget_get_allocated_height (area);
  gdouble size = MIN (w, h);
  GdkRGBA text;

  cairo_arc (cr, w / 2.0, h / 2.0, size / 2.0 - 1.0, 0.0, 2.0 * G_PI);
  cairo_set_source_rgb (cr,
                        ((rgb >> 16) & 0xff) / 255.0,
                        ((rgb >>  8) & 0xff) / 255.0,
                        (rgb         & 0xff) / 255.0);
  cairo_fill_preserve (cr);

  /*  white would not be seen on a white panel  */
  gtk_style_context_get_color (gtk_widget_get_style_context (area),
                               gtk_widget_get_state_flags (area), &text);
  if (text.red + text.green + text.blue < 1.5)
    cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.25);
  else
    cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.35);
  cairo_set_line_width (cr, 1.0);
  cairo_stroke (cr);

  return TRUE;
}

GtkWidget *
gimp_easy_colors_new (const guint32     *colors,
                      gint               n_colors,
                      GtkWidget         *any_color,
                      GimpEasyColorFunc  func,
                      gpointer           data)
{
  ColorCallback *callback = g_new (ColorCallback, 1);
  GtkWidget     *vbox;
  GtkWidget     *grid;
  GtkWidget     *hbox;
  GtkWidget     *button;
  gint           i;

  callback->func = func;
  callback->data = data;
  callback->any_color = NULL;

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_style_context_add_class (gtk_widget_get_style_context (vbox), "colors");
  g_object_set_data_full (G_OBJECT (vbox), "callback", callback, g_free);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), grid, FALSE, FALSE, 0);

  for (i = 0; i < n_colors; i++)
    {
      GtkWidget *area = gtk_drawing_area_new ();

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_widget_set_size_request (area, 26, 26);
      gtk_container_add (GTK_CONTAINER (button), area);
      gtk_widget_set_hexpand (button, TRUE);
      gtk_grid_attach (GTK_GRID (grid), button, i % 6, i / 6, 1, 1);

      g_object_set_data_full (G_OBJECT (button), "color",
                              gimp_easy_color_new (colors[i]), g_object_unref);
      g_signal_connect (area, "draw",
                        G_CALLBACK (easy_color_draw),
                        GUINT_TO_POINTER (colors[i]));
      g_signal_connect (button, "clicked",
                        G_CALLBACK (easy_color_clicked),
                        callback);
    }

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (hbox), gtk_label_new (_("Your color:")),
                      FALSE, FALSE, 0);

  if (! any_color)
    {
      GeglColor *color = gimp_easy_color_new (colors[0]);

      any_color = gimp_color_button_new (_("Choose any color"), 60, 22, color,
                                         GIMP_COLOR_AREA_FLAT);
      g_object_unref (color);
      gimp_color_button_set_update (GIMP_COLOR_BUTTON (any_color), FALSE);
      g_signal_connect (any_color, "color-changed",
                        G_CALLBACK (easy_color_changed),
                        callback);
      callback->any_color = any_color;
    }

  gtk_widget_set_tooltip_text (any_color, _("Choose any color"));
  gtk_box_pack_start (GTK_BOX (hbox), any_color, TRUE, TRUE, 0);

  gtk_widget_show_all (vbox);

  return vbox;
}

void
gimp_easy_colors_set_color (GtkWidget *colors,
                            GeglColor *color)
{
  easy_color_show (g_object_get_data (G_OBJECT (colors), "callback"), color);
}


/*  the choice of a face  */

gint
gimp_easy_get_face (GimpImage *image)
{
  gint face = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (image), FACE_KEY));
  gint n    = gimp_image_get_n_faces (image);

  /*  1 is everyone, 2 the first face, 0 nothing was chosen. That is everyone
   *  too: nobody in a photo of two should be forgotten
   */
  if (n > 1 && face < 2)
    return GIMP_ALL_FACES;

  return face >= 2 && face - 2 < n ? face - 2 : gimp_image_get_largest_face (image);
}

gboolean
gimp_easy_is_face_chosen (GimpImage *image)
{
  return (g_object_get_data (G_OBJECT (image), FACE_KEY) != NULL ||
          gimp_image_get_n_faces (image) < 2);
}

static void
easy_face_toggled (GtkToggleButton *button,
                   GtkWidget       *chooser)
{
  GimpImage *image = g_object_get_data (G_OBJECT (chooser), "image");
  void    (* changed) (gpointer) = g_object_get_data (G_OBJECT (chooser), "changed");
  gpointer   face  = g_object_get_data (G_OBJECT (button), "face");

  if (gtk_toggle_button_get_active (button) && image)
    {
      g_object_set_data (G_OBJECT (image), FACE_KEY, face);
      changed (g_object_get_data (G_OBJECT (chooser), "changed-data"));
    }
}

/*  "All" is there from the start, but clicking on it is a choice  */
static void
easy_face_clicked (GtkToggleButton *button,
                   GtkWidget       *chooser)
{
  GimpImage *image = g_object_get_data (G_OBJECT (chooser), "image");

  if (image && ! g_object_get_data (G_OBJECT (image), FACE_KEY))
    easy_face_toggled (button, chooser);
}

GtkWidget *
gimp_easy_face_chooser_new (GCallback changed,
                            gpointer  data)
{
  GtkWidget *chooser = gtk_flow_box_new ();

  gtk_flow_box_set_selection_mode (GTK_FLOW_BOX (chooser), GTK_SELECTION_NONE);
  gtk_flow_box_set_min_children_per_line (GTK_FLOW_BOX (chooser), 4);
  gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (chooser), 4);
  gtk_style_context_add_class (gtk_widget_get_style_context (chooser), "faces");
  gtk_widget_set_no_show_all (chooser, TRUE);

  g_object_set_data (G_OBJECT (chooser), "changed",      changed);
  g_object_set_data (G_OBJECT (chooser), "changed-data", data);

  return chooser;
}

void
gimp_easy_face_chooser_update (GtkWidget *chooser,
                               GimpImage *image)
{
  GtkWidget *first = NULL;
  gint       n     = image ? gimp_image_get_n_faces (image) : 0;
  gint       face;
  gint       size;
  gint       i;

  /*  the buttons must not report anything while they go away  */
  g_object_set_data (G_OBJECT (chooser), "image", NULL);
  gtk_container_foreach (GTK_CONTAINER (chooser),
                         (GtkCallback) gtk_widget_destroy, NULL);
  gtk_widget_set_visible (chooser, n > 1);

  if (n < 2)
    return;

  face = gimp_easy_get_face (image);
  size = n < MANY_FACES ? FACE_SIZE : FACE_SIZE_MANY;

  gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (chooser),
                                          n < MANY_FACES ? 4 : 6);
  gtk_flow_box_set_min_children_per_line (GTK_FLOW_BOX (chooser),
                                          n < MANY_FACES ? 4 : 6);

  for (i = GIMP_ALL_FACES; i < n; i++)
    {
      GtkWidget *button = gtk_radio_button_new_from_widget (GTK_RADIO_BUTTON (first));
      GtkWidget *child;

      if (! first)
        first = button;

      if (i == GIMP_ALL_FACES)
        {
          child = gtk_label_new (_("All"));
        }
      else
        {
          GdkPixbuf *pixbuf = gimp_image_get_face_preview (image, i,
                                                           GIMP_FACE_N_EFFECTS,
                                                           0.0, size);

          child = gtk_image_new_from_pixbuf (pixbuf);
          g_object_unref (pixbuf);
        }

      gtk_widget_set_size_request (child, size, size);
      gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (button), FALSE);
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_widget_set_halign (button, GTK_ALIGN_CENTER);
      gtk_widget_set_tooltip_text (button, i == GIMP_ALL_FACES ?
                                   _("Change everyone") :
                                   _("Change only this person"));
      gtk_container_add (GTK_CONTAINER (button), child);
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), i == face);
      g_object_set_data (G_OBJECT (button), "face", GINT_TO_POINTER (i + 2));
      g_signal_connect (button, "toggled",
                        G_CALLBACK (easy_face_toggled),
                        chooser);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (easy_face_clicked),
                        chooser);
      gtk_container_add (GTK_CONTAINER (chooser), button);
      gtk_widget_show_all (button);
      gtk_widget_set_can_focus (gtk_widget_get_parent (button), FALSE);
      gtk_widget_show (gtk_widget_get_parent (button));
    }

  g_object_set_data (G_OBJECT (chooser), "image", image);
}


/*  files  */

void
gimp_easy_choose_picture (GtkWidget         *widget,
                          const gchar       *title,
                          GimpEasyFilesFunc  func,
                          gpointer           data)
{
  gimp_easy_photos_choose (widget, title, _("Use this photo"), 1, 1, func, data);
}

void
gimp_easy_select_photo (GimpImage *image)
{
  GList *layers;
  GList *list;

  if (! image)
    return;

  layers = gimp_image_get_selected_layers (image);

  for (list = layers; list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_PORTRAIT) ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_CLOTHES)  ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_FACES)    ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BETTER_FACE) ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_LIGHT)    ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_MATCH)    ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_COLOR_POP) ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_FRONT)    ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_LOOK)     ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BLEND)    ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_PETALS)   ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_EDGE)     ||
        gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_BORDER)   ||
        gimp_layer_is_scene (list->data))
      {
        GimpLayer *photo = gimp_image_get_photo (image);

        if (photo)
          {
            list = g_list_prepend (NULL, photo);
            gimp_image_set_selected_layers (image, list);
            g_list_free (list);
          }
        return;
      }
}

static void
easy_select_layer (GimpImage *image,
                   GimpLayer *layer)
{
  GList *layers = g_list_prepend (NULL, layer);

  gimp_image_set_selected_layers (image, layers);
  g_list_free (layers);
}

void
gimp_easy_leave_decoration (GimpImage *image)
{
  GList     *layers;
  GimpLayer *photo;

  if (! image)
    return;

  layers = gimp_image_get_selected_layers (image);

  if (! layers || layers->next || ! gimp_layer_is_decoration (layers->data))
    return;

  photo = gimp_image_get_photo (image);

  if (photo)
    easy_select_layer (image, photo);
}

static gboolean
easy_is_decorated (GimpImage *image)
{
  GList *list;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_layer_is_decoration (list->data) &&
        gimp_item_is_visible (list->data))
      return TRUE;

  return FALSE;
}

/*  A brush paints on its own layer above a text, which can still be changed.
 *  What repairs or erases works on the photo.
 */
void
gimp_easy_prepare_layer (GimpImage       *image,
                         GimpTool        *tool,
                         GdkModifierType  state)
{
  GList     *drawables;
  GimpLayer *layer;

  if (! GIMP_TOOL_GET_CLASS (tool)->is_destructive ||
      /*  takes a color, or the place to copy from  */
      (state & gimp_get_all_modifiers_mask () & ~GDK_SHIFT_MASK))
    return;

  /*  this is the mask, while one is painted on  */
  drawables = gimp_image_get_selected_drawables (image);
  layer     = (drawables && ! drawables->next && GIMP_IS_LAYER (drawables->data) ?
               drawables->data : NULL);
  g_list_free (drawables);

  if (! layer)
    return;

  /*  what is painted goes over the stickers and texts, not behind them  */
  if (GIMP_IS_PAINTBRUSH_TOOL (tool)               &&
      layer == gimp_image_get_photo (image)        &&
      easy_is_decorated (image))
    {
      easy_select_layer (image, gimp_image_get_drawing_layer (image));
      return;
    }

  if (gimp_item_is_text_layer (GIMP_ITEM (layer))   ||
      gimp_item_is_vector_layer (GIMP_ITEM (layer)) ||
      GIMP_IS_ADJUSTMENT_LAYER (layer)              ||
      gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER) ||
      gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_FACES))
    {
      if (GIMP_IS_PAINTBRUSH_TOOL (tool) ||
          GIMP_IS_INK_TOOL (tool)        ||
          GIMP_IS_MYBRUSH_TOOL (tool))
        layer = gimp_image_get_drawing_layer (image);
      else
        layer = gimp_image_get_photo (image);

      if (layer)
        easy_select_layer (image, layer);
    }
}
