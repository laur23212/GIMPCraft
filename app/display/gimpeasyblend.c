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

/* gimpeasyblend.c — Two colors softly over the photo, with one click.
 *
 * exports: gimp_easy_blend_new()
 * used_by: app/display/gimpeasypanel.c, on the page "Draw"
 * related: app/core/gimpimage-blend.c — draws them
 * rules:   It is always the same layer that changes. Nothing here paints on
 *          the photo, that is what the Gradient tool of Classic Layout does.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-28 | easy mode | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-blend.h"

#include "gimpeasyblend.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define THUMB_SIZE 48
#define COLUMNS    4


typedef struct
{
  GimpContext    *context;
  GimpImage      *image;

  GtkWidget      *colors[2];
  GtkWidget      *places[GIMP_BLEND_N_PLACES];
  GtkWidget      *slider;
  GtkAdjustment  *amount;
  GtkWidget      *remove;

  guint32         from;
  guint32         to;
  GimpBlendPlace  place;

  gboolean        updating;
} EasyBlend;


static const struct
{
  const gchar *name;
  guint32      from;
  guint32      to;
}
blends[] =
{
  { NC_("blend", "Sunset"),        0xff5f6d, 0xffc371 },
  { NC_("blend", "Golden hour"),   0xf7871e, 0xffd86b },
  { NC_("blend", "Cherry blossom"), 0xff8fab, 0xffe0ea },
  { NC_("blend", "Lavender"),      0x7f6bd6, 0xf3b7e6 },
  { NC_("blend", "Sea"),           0x0f7fa8, 0x8fe3e0 },
  { NC_("blend", "Forest"),        0x14533f, 0xa3cf7a },
  { NC_("blend", "Like a film"),   0x0d5c6b, 0xf0893a },
  { NC_("blend", "Night"),         0x101a3d, 0x6a4c9c }
};

static const gchar *place_names[GIMP_BLEND_N_PLACES] =
{
  NC_("blend", "Everywhere"),
  NC_("blend", "From the top"),
  NC_("blend", "From the bottom"),
  NC_("blend", "From the left"),
  NC_("blend", "From the right")
};


/*  private functions  */

static guint32
easy_blend_get_rgb (GtkWidget *button)
{
  GeglColor *color = gimp_color_button_get_color (GIMP_COLOR_BUTTON (button));
  guchar     p[3];

  gegl_color_get_pixel (color, babl_format ("R'G'B' u8"), p);
  g_object_unref (color);

  return (p[0] << 16) | (p[1] << 8) | p[2];
}

/*  Shows what the image has  */
static void
easy_blend_sync (EasyBlend *blend)
{
  gdouble  amount = 0.0;
  gboolean there;
  gint     i;

  there = (blend->image &&
           gimp_image_get_blend (blend->image, &blend->from, &blend->to,
                                 &blend->place, &amount));

  blend->updating = TRUE;

  for (i = 0; i < 2; i++)
    {
      GeglColor *color = gimp_easy_color_new (i ? blend->to : blend->from);

      gimp_color_button_set_color (GIMP_COLOR_BUTTON (blend->colors[i]), color);
      g_object_unref (color);
    }

  for (i = 0; i < GIMP_BLEND_N_PLACES; i++)
    {
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (blend->places[i]),
                                    there && i == blend->place);
      gtk_widget_queue_draw (blend->places[i]);
    }

  if (there)
    gtk_adjustment_set_value (blend->amount, amount);

  gtk_widget_set_visible (blend->slider, there);
  gtk_widget_set_visible (blend->remove, there);

  blend->updating = FALSE;
}

static void
easy_blend_set (EasyBlend *blend)
{
  if (blend->updating || ! blend->image)
    return;

  gimp_set_busy (blend->context->gimp);
  gimp_image_set_blend (blend->image, blend->from, blend->to, blend->place);
  gimp_unset_busy (blend->context->gimp);

  /*  what is clicked next is for the photo  */
  gimp_easy_select_photo (blend->image);
  gimp_image_flush (blend->image);

  easy_blend_sync (blend);
}

static void
easy_blend_clicked (GtkWidget *button,
                    EasyBlend *blend)
{
  gint i = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "number"));

  blend->from = blends[i].from;
  blend->to   = blends[i].to;
  easy_blend_set (blend);
}

static void
easy_blend_place_toggled (GtkWidget *button,
                          EasyBlend *blend)
{
  if (blend->updating)
    return;

  blend->place = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                     "number"));
  easy_blend_set (blend);

  /*  also if there is no image  */
  easy_blend_sync (blend);
}

static void
easy_blend_color_changed (GimpColorButton *button,
                          EasyBlend       *blend)
{
  if (blend->updating)
    return;

  blend->from = easy_blend_get_rgb (blend->colors[0]);
  blend->to   = easy_blend_get_rgb (blend->colors[1]);
  easy_blend_set (blend);
}

static void
easy_blend_amount_changed (GtkAdjustment *adjustment,
                           EasyBlend     *blend)
{
  if (blend->updating || ! blend->image)
    return;

  gimp_image_set_blend_amount (blend->image,
                               gtk_adjustment_get_value (adjustment));
  gimp_image_flush (blend->image);
}

static void
easy_blend_remove (GtkWidget *button,
                   EasyBlend *blend)
{
  if (! blend->image)
    return;

  gimp_image_remove_blend (blend->image);
  gimp_easy_select_photo (blend->image);
  gimp_image_flush (blend->image);
  easy_blend_sync (blend);
}

static void
add_color (cairo_pattern_t *pattern,
           gdouble          at,
           guint32          rgb,
           gdouble          alpha)
{
  cairo_pattern_add_color_stop_rgba (pattern, at,
                                     ((rgb >> 16) & 0xff) / 255.0,
                                     ((rgb >>  8) & 0xff) / 255.0,
                                     (rgb         & 0xff) / 255.0,
                                     alpha);
}

static gboolean
easy_blend_draw (GtkWidget *area,
                 cairo_t   *cr,
                 gpointer   data)
{
  gint             i       = GPOINTER_TO_INT (data);
  gdouble          w       = gtk_widget_get_allocated_width (area);
  gdouble          h       = gtk_widget_get_allocated_height (area);
  cairo_pattern_t *pattern = cairo_pattern_create_linear (0, 0, w, h);

  add_color (pattern, 0.1, blends[i].from, 1.0);
  add_color (pattern, 0.9, blends[i].to,   1.0);

  cairo_arc (cr, w / 2.0, h / 2.0, MIN (w, h) / 2.0 - 2.0, 0.0, 2.0 * G_PI);
  cairo_set_source (cr, pattern);
  cairo_fill (cr);
  cairo_pattern_destroy (pattern);

  return TRUE;
}

/*  A small photo, with the colors where they would be  */
static gboolean
easy_blend_draw_place (GtkWidget *area,
                       cairo_t   *cr,
                       EasyBlend *blend)
{
  GimpBlendPlace   place = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (area),
                                                               "number"));
  gdouble          w = gtk_widget_get_allocated_width (area);
  gdouble          h = gtk_widget_get_allocated_height (area);
  cairo_pattern_t *pattern;

  cairo_set_source_rgb (cr, 0.80, 0.80, 0.82);
  cairo_paint (cr);

  /*  hills and a sun  */
  cairo_set_source_rgb (cr, 0.96, 0.96, 0.97);
  cairo_arc (cr, w * 0.68, h * 0.32, h * 0.13, 0.0, 2.0 * G_PI);
  cairo_fill (cr);
  cairo_set_source_rgb (cr, 0.55, 0.56, 0.60);
  cairo_move_to (cr, 0, h);
  cairo_line_to (cr, w * 0.34, h * 0.46);
  cairo_line_to (cr, w * 0.72, h);
  cairo_fill (cr);
  cairo_set_source_rgb (cr, 0.42, 0.43, 0.47);
  cairo_move_to (cr, w * 0.3, h);
  cairo_line_to (cr, w * 0.74, h * 0.6);
  cairo_line_to (cr, w * 1.2, h);
  cairo_fill (cr);

  switch (place)
    {
    case GIMP_BLEND_TOP:
      pattern = cairo_pattern_create_linear (0, 0, 0, h);
      break;
    case GIMP_BLEND_BOTTOM:
      pattern = cairo_pattern_create_linear (0, h, 0, 0);
      break;
    case GIMP_BLEND_LEFT:
      pattern = cairo_pattern_create_linear (0, 0, w, 0);
      break;
    case GIMP_BLEND_RIGHT:
      pattern = cairo_pattern_create_linear (w, 0, 0, 0);
      break;
    default:
      pattern = cairo_pattern_create_linear (0, 0, w, h);
      break;
    }

  add_color (pattern, 0.0, blend->from, place == GIMP_BLEND_ALL ? 0.6 : 1.0);
  add_color (pattern, place == GIMP_BLEND_ALL ? 1.0 : 0.7, blend->to,
             place == GIMP_BLEND_ALL ? 0.6 : 0.0);
  cairo_set_source (cr, pattern);
  cairo_paint (cr);
  cairo_pattern_destroy (pattern);

  return TRUE;
}

static void
easy_blend_undo_event (GimpImage     *image,
                       GimpUndoEvent  event,
                       GimpUndo      *undo,
                       EasyBlend     *blend)
{
  if (event == GIMP_UNDO_EVENT_UNDO || event == GIMP_UNDO_EVENT_REDO)
    easy_blend_sync (blend);
}

static void
easy_blend_set_image (EasyBlend *blend,
                      GimpImage *image)
{
  if (image == blend->image)
    return;

  if (blend->image)
    {
      g_signal_handlers_disconnect_by_data (blend->image, blend);
      g_clear_weak_pointer (&blend->image);
    }

  if (image)
    {
      g_set_weak_pointer (&blend->image, image);
      g_signal_connect (image, "undo-event",
                        G_CALLBACK (easy_blend_undo_event),
                        blend);
    }
}

static void
easy_blend_image_changed (GimpContext *context,
                          GimpImage   *image,
                          EasyBlend   *blend)
{
  easy_blend_set_image (blend, image);
  easy_blend_sync (blend);
}

static void
easy_blend_destroy (GtkWidget *box,
                    EasyBlend *blend)
{
  blend->updating = TRUE;
  g_signal_handlers_disconnect_by_data (blend->context, blend);
  easy_blend_set_image (blend, NULL);
}

static void
easy_blend_free (EasyBlend *blend)
{
  g_object_unref (blend->context);
  g_free (blend);
}

static GtkWidget *
easy_blend_new_thumb (GtkWidget   *button,
                      GtkWidget   *area,
                      const gchar *name,
                      gint         number,
                      gint         size)
{
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button), "thumb");
  gtk_widget_set_tooltip_text (button, g_dpgettext2 (NULL, "blend", name));
  gtk_widget_set_size_request (area, size, size);
  gtk_widget_set_halign (area, GTK_ALIGN_CENTER);
  gtk_container_add (GTK_CONTAINER (button), area);
  g_object_set_data (G_OBJECT (button), "number", GINT_TO_POINTER (number));
  g_object_set_data (G_OBJECT (area),   "number", GINT_TO_POINTER (number));

  return button;
}


/*  public functions  */

GtkWidget *
gimp_easy_blend_new (GimpContext *context)
{
  EasyBlend *blend;
  GtkWidget *box;
  GtkWidget *grid;
  GtkWidget *hbox;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  blend = g_new0 (EasyBlend, 1);
  blend->context = g_object_ref (context);
  blend->from    = blends[0].from;
  blend->to      = blends[0].to;

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  g_object_set_data_full (G_OBJECT (box), "gimp-easy-blend", blend,
                          (GDestroyNotify) easy_blend_free);

  gtk_box_pack_start (GTK_BOX (box),
                      gimp_easy_label_new (_("Blend of colors"), "heading"),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box),
                      gimp_easy_label_new (_("Lies softly over the photo. Click "
                                             "on one, then say where."), NULL),
                      FALSE, FALSE, 0);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_box_pack_start (GTK_BOX (box), grid, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (blends); i++)
    {
      GtkWidget *area   = gtk_drawing_area_new ();
      GtkWidget *button = easy_blend_new_thumb (gtk_button_new (), area,
                                                blends[i].name, i, THUMB_SIZE);

      gtk_grid_attach (GTK_GRID (grid), button, i % COLUMNS, i / COLUMNS, 1, 1);
      g_signal_connect (area, "draw",
                        G_CALLBACK (easy_blend_draw), GINT_TO_POINTER (i));
      g_signal_connect (button, "clicked",
                        G_CALLBACK (easy_blend_clicked), blend);
    }

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start (GTK_BOX (box), hbox, FALSE, FALSE, 4);
  gtk_box_pack_start (GTK_BOX (hbox), gtk_label_new (_("Your colors:")),
                      FALSE, FALSE, 0);

  for (i = 0; i < 2; i++)
    {
      GeglColor *color = gimp_easy_color_new (i ? blend->to : blend->from);

      blend->colors[i] = gimp_color_button_new (_("Choose any color"), 40, 22,
                                                color, GIMP_COLOR_AREA_FLAT);
      g_object_unref (color);
      gtk_widget_set_tooltip_text (blend->colors[i], _("Choose any color"));
      gimp_color_button_set_update (GIMP_COLOR_BUTTON (blend->colors[i]), FALSE);
      gtk_box_pack_start (GTK_BOX (hbox), blend->colors[i], TRUE, TRUE, 0);
      g_signal_connect (blend->colors[i], "color-changed",
                        G_CALLBACK (easy_blend_color_changed), blend);
    }

  gtk_box_pack_start (GTK_BOX (box), gimp_easy_label_new (_("Where"), NULL),
                      FALSE, FALSE, 0);
  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_box_pack_start (GTK_BOX (box), grid, FALSE, FALSE, 0);

  for (i = 0; i < GIMP_BLEND_N_PLACES; i++)
    {
      GtkWidget *area = gtk_drawing_area_new ();

      blend->places[i] = easy_blend_new_thumb (gtk_toggle_button_new (), area,
                                               place_names[i], i, 36);
      gtk_grid_attach (GTK_GRID (grid), blend->places[i], i, 0, 1, 1);
      g_signal_connect (area, "draw",
                        G_CALLBACK (easy_blend_draw_place), blend);
      g_signal_connect (blend->places[i], "toggled",
                        G_CALLBACK (easy_blend_place_toggled), blend);
    }

  blend->slider = gimp_easy_slider_new (_("How much"), 0.0, 1.0, &blend->amount);
  gtk_box_pack_start (GTK_BOX (box), blend->slider, FALSE, FALSE, 0);
  g_signal_connect (blend->amount, "value-changed",
                    G_CALLBACK (easy_blend_amount_changed), blend);

  blend->remove = gtk_button_new_with_label (_("Take the blend away"));
  gtk_widget_set_focus_on_click (blend->remove, FALSE);
  gtk_box_pack_start (GTK_BOX (box), blend->remove, FALSE, FALSE, 0);
  g_signal_connect (blend->remove, "clicked",
                    G_CALLBACK (easy_blend_remove), blend);

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_blend_image_changed), blend);
  g_signal_connect (box, "destroy",
                    G_CALLBACK (easy_blend_destroy), blend);

  gtk_widget_show_all (box);
  gtk_widget_set_no_show_all (blend->slider, TRUE);
  gtk_widget_set_no_show_all (blend->remove, TRUE);

  easy_blend_set_image (blend, gimp_context_get_image (context));
  easy_blend_sync (blend);

  return box;
}
