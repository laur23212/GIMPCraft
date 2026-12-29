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

/* gimpeasylooks.c — The looks of photos to choose from, in Easy Mode.
 *
 * exports: gimp_easy_looks_new()
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpimage-photo-jobs.h, app/operations/gimpphotolook.h
 * rules:   which look a photo has is only kept in its layer
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | photo looks | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "operations/gimpphotolook.h"

#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitemundo.h"
#include "core/gimplayer.h"

#include "gimpeasylooks.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define PREVIEW_SIZE 74
#define COLUMNS      3


typedef struct
{
  GimpContext   *context;
  GimpImage     *image;

  GtkWidget     *box;
  GtkWidget     *buttons[GIMP_PHOTO_N_LOOKS + 1];   /*  0 is "none"  */
  GtkWidget     *previews[GIMP_PHOTO_N_LOOKS + 1];
  GtkWidget     *strength;
  GtkAdjustment *strength_adj;

  gboolean       updating;
  guint          load_id;
} EasyLooks;


static const gchar *titles[GIMP_PHOTO_N_LOOKS + 1] =
{
  N_("Original"),
  NC_("photo-look", "Bright"),
  NC_("photo-look", "Pastel"),
  NC_("photo-look", "Rose"),
  NC_("photo-look", "Golden hour"),
  NC_("photo-look", "Light leak"),
  NC_("photo-look", "Film"),
  NC_("photo-look", "Vintage"),
  NC_("photo-look", "Moody"),
  NC_("photo-look", "Black & white"),
  NC_("photo-look", "Lomo"),
  NC_("photo-look", "Cross process"),
  NC_("photo-look", "Matte"),
  NC_("photo-look", "Cinema"),
  NC_("photo-look", "Summer"),
  NC_("photo-look", "Autumn"),
  NC_("photo-look", "Winter"),
  NC_("photo-look", "Moonlight"),
  NC_("photo-look", "Forest"),
  NC_("photo-look", "Peach"),
  NC_("photo-look", "Instant photo"),
  NC_("photo-look", "Vivid"),
  NC_("photo-look", "Nightlife"),
  NC_("photo-look", "Sepia"),
  NC_("photo-look", "Blueprint"),
  NC_("photo-look", "Noir"),
  NC_("photo-look", "Silver"),
  NC_("photo-look", "White dress"),
  NC_("photo-look", "Light and airy"),
  NC_("photo-look", "Blush"),
  NC_("photo-look", "Champagne"),
  NC_("photo-look", "Fine art"),
  NC_("photo-look", "Candlelight")
};

/*  as they are shown  */
static const struct
{
  const gchar *title;
  gint         first;      /*  numbers of buttons  */
  gint         last;
}
groups[] =
{
  { NULL,                         0, GIMP_PHOTO_LOOK_LIGHT_LEAK + 1 },
  { N_("Weddings and couples"),   GIMP_PHOTO_LOOK_DRESS + 1, GIMP_PHOTO_N_LOOKS },
  { N_("More looks"),             GIMP_PHOTO_LOOK_FILM + 1,  GIMP_PHOTO_LOOK_SILVER + 1 }
};


/*  private functions  */

static const gchar *
get_title (gint i)
{
  return i == 0 ? gettext (titles[i]) : g_dpgettext2 (NULL, "photo-look", titles[i]);
}

static void
easy_looks_sync (EasyLooks *looks)
{
  GimpLayer *layer = NULL;
  gint       look  = -1;
  gint       i;

  if (looks->image)
    look = gimp_image_get_photo_look (looks->image, &layer);

  looks->updating = TRUE;

  for (i = 0; i <= GIMP_PHOTO_N_LOOKS; i++)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (looks->buttons[i]),
                                  look == i - 1);

  if (layer)
    gtk_adjustment_set_value (looks->strength_adj,
                              gimp_layer_get_opacity (layer));

  gtk_widget_set_sensitive (looks->strength, layer != NULL);

  looks->updating = FALSE;
}

static void
easy_looks_toggled (GtkWidget *button,
                    EasyLooks *looks)
{
  gint i;

  if (looks->updating || ! looks->image)
    return;

  for (i = 0; i <= GIMP_PHOTO_N_LOOKS; i++)
    if (looks->buttons[i] == button)
      {
        gimp_image_set_photo_look (looks->image, i - 1, get_title (i));
        gimp_easy_select_photo (looks->image);
        gimp_image_flush (looks->image);
      }

  easy_looks_sync (looks);
}

static void
easy_looks_strength_changed (GtkAdjustment *adjustment,
                             EasyLooks     *looks)
{
  GimpLayer *layer = NULL;
  GimpUndo  *undo;

  if (looks->updating || ! looks->image)
    return;

  gimp_image_get_photo_look (looks->image, &layer);
  if (! layer)
    return;

  /*  one step for the whole way of the slider  */
  undo = gimp_image_undo_can_compress (looks->image, GIMP_TYPE_ITEM_UNDO,
                                       GIMP_UNDO_LAYER_OPACITY);

  gimp_layer_set_opacity (layer, gtk_adjustment_get_value (adjustment),
                          ! undo ||
                          GIMP_ITEM_UNDO (undo)->item != GIMP_ITEM (layer));
  gimp_image_flush (looks->image);
}

/*  The photo itself with every look  */
static gboolean
easy_looks_load (gpointer data)
{
  EasyLooks  *looks = data;
  GeglBuffer *photo;
  gfloat     *plain;
  gint        width, height, size;
  gint        x0, y0;
  gint        i, x, y, c;

  looks->load_id = 0;

  if (! looks->image)
    return G_SOURCE_REMOVE;

  photo  = gimp_image_render_photo (looks->image);
  width  = gegl_buffer_get_width  (photo);
  height = gegl_buffer_get_height (photo);
  size   = MAX (1, MIN (width, height));
  plain  = g_new (gfloat, 4 * PREVIEW_SIZE * PREVIEW_SIZE);
  x0     = (width  - size) / 2;
  y0     = (height - size) / 3;   /*  faces are rather above the middle  */

  gegl_buffer_get (photo,
                   GEGL_RECTANGLE (x0 * PREVIEW_SIZE / size,
                                   y0 * PREVIEW_SIZE / size,
                                   PREVIEW_SIZE, PREVIEW_SIZE),
                   (gdouble) PREVIEW_SIZE / size,
                   babl_format ("R'G'B'A float"), plain,
                   GEGL_AUTO_ROWSTRIDE,
                   GEGL_ABYSS_CLAMP | GEGL_BUFFER_FILTER_BILINEAR);
  g_object_unref (photo);

  for (i = 0; i <= GIMP_PHOTO_N_LOOKS; i++)
    {
      GdkPixbuf *pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8,
                                          PREVIEW_SIZE, PREVIEW_SIZE);
      gfloat     row[4 * PREVIEW_SIZE];

      for (y = 0; y < PREVIEW_SIZE; y++)
        {
          guchar *out = gdk_pixbuf_get_pixels (pixbuf) +
                        y * gdk_pixbuf_get_rowstride (pixbuf);

          memcpy (row, plain + 4 * PREVIEW_SIZE * y, sizeof (row));

          if (i > 0)
            gimp_photo_look_apply (i - 1, row, PREVIEW_SIZE, 0, y,
                                   PREVIEW_SIZE, PREVIEW_SIZE);

          for (x = 0; x < PREVIEW_SIZE; x++)
            for (c = 0; c < 3; c++)
              {
                gfloat a = CLAMP (row[4 * x + 3], 0.0f, 1.0f);
                gfloat v = CLAMP (row[4 * x + c], 0.0f, 1.0f);

                out[3 * x + c] = (guchar) ((v * a + 0.5f * (1.0f - a)) *
                                           255.0f + 0.5f);
              }
        }

      gtk_image_set_from_pixbuf (GTK_IMAGE (looks->previews[i]), pixbuf);
      g_object_unref (pixbuf);
    }

  g_free (plain);

  easy_looks_sync (looks);

  return G_SOURCE_REMOVE;
}

static void
easy_looks_undo_event (GimpImage     *image,
                       GimpUndoEvent  event,
                       GimpUndo      *undo,
                       EasyLooks     *looks)
{
  if (event == GIMP_UNDO_EVENT_UNDO || event == GIMP_UNDO_EVENT_REDO)
    easy_looks_sync (looks);
}

static void
easy_looks_set_image (EasyLooks *looks,
                      GimpImage *image)
{
  if (image != looks->image && looks->image)
    {
      g_signal_handlers_disconnect_by_data (looks->image, looks);
      g_clear_weak_pointer (&looks->image);
    }

  if (image && ! looks->image)
    {
      g_set_weak_pointer (&looks->image, image);
      g_signal_connect (image, "undo-event",
                        G_CALLBACK (easy_looks_undo_event),
                        looks);
    }

  g_clear_handle_id (&looks->load_id, g_source_remove);

  if (image && gtk_widget_get_mapped (looks->box))
    looks->load_id = g_timeout_add (180, easy_looks_load, looks);
}

static void
easy_looks_image_changed (GimpContext *context,
                          GimpImage   *image,
                          EasyLooks   *looks)
{
  easy_looks_set_image (looks, image);
}

static void
easy_looks_map (GtkWidget *box,
                EasyLooks *looks)
{
  easy_looks_set_image (looks, gimp_context_get_image (looks->context));
}

static void
easy_looks_destroy (GtkWidget *box,
                    EasyLooks *looks)
{
  g_signal_handlers_disconnect_by_data (looks->context, looks);
  easy_looks_set_image (looks, NULL);
}

static void
easy_looks_free (EasyLooks *looks)
{
  g_clear_handle_id (&looks->load_id, g_source_remove);
  g_object_unref (looks->context);
  g_free (looks);
}


/*  public functions  */

GtkWidget *
gimp_easy_looks_new (GimpContext *context)
{
  EasyLooks *looks;
  GtkWidget *grid;
  gint       g, i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  looks = g_new0 (EasyLooks, 1);

  looks->context = g_object_ref (context);
  looks->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  g_object_set_data_full (G_OBJECT (looks->box), "gimp-easy-looks", looks,
                          (GDestroyNotify) easy_looks_free);

  for (g = 0; g < G_N_ELEMENTS (groups); g++)
    {
      if (groups[g].title)
        gtk_box_pack_start (GTK_BOX (looks->box),
                            gimp_easy_label_new (gettext (groups[g].title),
                                                 "heading"),
                            FALSE, FALSE, 0);

      grid = gtk_grid_new ();
      gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
      gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
      gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
      gtk_box_pack_start (GTK_BOX (looks->box), grid, FALSE, FALSE, 0);

      for (i = groups[g].first; i <= groups[g].last; i++)
        {
          GtkWidget *button = gtk_toggle_button_new ();
          GtkWidget *vbox   = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
          GtkWidget *label  = gtk_label_new (get_title (i));

          gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
          gtk_widget_set_focus_on_click (button, FALSE);
          gtk_widget_set_tooltip_text (button, get_title (i));
          gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                       "thumb");
          gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
          gtk_label_set_max_width_chars (GTK_LABEL (label), 9);

          looks->buttons[i]  = button;
          looks->previews[i] = gtk_image_new ();
          gtk_widget_set_size_request (looks->previews[i], PREVIEW_SIZE, PREVIEW_SIZE);

          gtk_box_pack_start (GTK_BOX (vbox), looks->previews[i], FALSE, FALSE, 0);
          gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
          gtk_container_add (GTK_CONTAINER (button), vbox);
          gtk_grid_attach (GTK_GRID (grid), button,
                           (i - groups[g].first) % COLUMNS,
                           (i - groups[g].first) / COLUMNS, 1, 1);

          g_signal_connect (button, "toggled",
                            G_CALLBACK (easy_looks_toggled),
                            looks);
        }
    }

  looks->strength = gimp_easy_slider_new (_("How much"), 0.0, 1.0,
                                          &looks->strength_adj);
  gtk_box_pack_start (GTK_BOX (looks->box), looks->strength, FALSE, FALSE, 0);
  g_signal_connect (looks->strength_adj, "value-changed",
                    G_CALLBACK (easy_looks_strength_changed),
                    looks);

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_looks_image_changed),
                    looks);
  g_signal_connect_after (looks->box, "map",
                          G_CALLBACK (easy_looks_map),
                          looks);
  g_signal_connect (looks->box, "destroy",
                    G_CALLBACK (easy_looks_destroy),
                    looks);

  gtk_widget_show_all (looks->box);
  easy_looks_sync (looks);

  return looks->box;
}
