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

/* gimpeasyauto.c — One click for the whole photo, and sliders to change it.
 *
 * exports: gimp_easy_auto_new()
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpimage-auto-edit.c does the work,
 *          app/display/gimpeasylooks.c has the same kind of previews
 * rules:   everything is kept in the layer "light", nothing in here
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "display-types.h"

#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-auto-edit.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitemundo.h"
#include "core/gimplayer.h"
#include "core/gimpundostack.h"

#include "gimpeasyauto.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define PREVIEW_SIZE 74
#define STATS_SIZE   200
#define COLUMNS      3


typedef struct
{
  GimpContext    *context;
  GimpImage      *image;

  GtkWidget      *box;
  GtkWidget      *buttons[GIMP_AUTO_EDIT_N + 1];   /*  0 is "none"  */
  GtkWidget      *previews[GIMP_AUTO_EDIT_N + 1];
  GtkWidget      *strength;
  GtkAdjustment  *strength_adj;
  GtkAdjustment  *values[GIMP_LIGHT_N_VALUES];

  GimpPhotoStats  stats;
  GimpUndo       *step;       /*  of the slider that is dragged         */

  gboolean        updating;
  guint           load_id;
} EasyAuto;


static const gchar *titles[GIMP_AUTO_EDIT_N + 1] =
{
  N_("Original"),
  NC_("auto-edit", "Natural"),
  NC_("auto-edit", "People"),
  NC_("auto-edit", "Landscape"),
  NC_("auto-edit", "Food"),
  NC_("auto-edit", "Night"),
  NC_("auto-edit", "Punchy"),
  NC_("auto-edit", "Product"),
  NC_("auto-edit", "Old photo"),
  NC_("auto-edit", "Document")
};

static const gchar *tooltips[GIMP_AUTO_EDIT_N + 1] =
{
  N_("Without any edit"),
  N_("Repairs light and colors, and looks as if nothing was done"),
  N_("Soft light and warm skin"),
  N_("Blue skies, green trees, no haze"),
  N_("Fresh, warm and appetizing"),
  N_("Calms bright lamps and shows what is in the dark"),
  N_("Strong contrast and colors, for social networks"),
  N_("Light and clean, with true colors. For things you sell"),
  N_("Brings faded colors and contrast back"),
  N_("White paper and black letters, for notes and receipts")
};

/*  the sliders for beginners, in the order they are shown  */
static const struct
{
  GimpLightColorValue  value;
  const gchar         *title;
}
sliders[] =
{
  { GIMP_LIGHT_EXPOSURE,    N_("Darker or lighter")          },
  { GIMP_LIGHT_CONTRAST,    N_("Softer or more contrast")    },
  { GIMP_LIGHT_SHADOWS,     N_("Dark areas")                 },
  { GIMP_LIGHT_HIGHLIGHTS,  N_("Bright areas")               },
  { GIMP_LIGHT_TEMPERATURE, N_("Cooler or warmer")           },
  { GIMP_LIGHT_VIBRANCE,    N_("Paler or stronger colors")   },
  { GIMP_LIGHT_CLARITY,     N_("Softer or clearer details")  },
  { GIMP_LIGHT_DEHAZE,      N_("More or less haze")          }
};


/*  private functions  */

static const gchar *
get_title (gint i)
{
  return i == 0 ? gettext (titles[i]) : g_dpgettext2 (NULL, "auto-edit", titles[i]);
}

static void
easy_auto_sync (EasyAuto *self)
{
  GimpLightColorValues  values = { { 0.0, } };
  GimpLayer            *layer  = NULL;
  gint                  edit   = -1;
  gint                  i;

  if (self->image)
    layer = gimp_image_get_auto_edit (self->image, &edit, &values);

  self->updating = TRUE;

  for (i = 0; i <= GIMP_AUTO_EDIT_N; i++)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (self->buttons[i]),
                                  i == 0 ? layer == NULL :
                                           layer && edit == i - 1);

  if (layer)
    gtk_adjustment_set_value (self->strength_adj,
                              gimp_layer_get_opacity (layer));

  gtk_widget_set_sensitive (self->strength, layer != NULL);

  for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
    if (self->values[i])
      gtk_adjustment_set_value (self->values[i],
                                values.v[i] / gimp_light_color_get_limit (i));

  self->updating = FALSE;
}

/*  What the photo is like, and a small one for the previews if @plain  */
static void
easy_auto_measure (EasyAuto  *self,
                   gfloat   **plain)
{
  GeglBuffer *photo  = gimp_image_render_plain_photo (self->image);
  const Babl *format = babl_format ("R'G'B'A float");
  gint        width  = gegl_buffer_get_width  (photo);
  gint        height = gegl_buffer_get_height (photo);
  gdouble     scale  = MIN (1.0, (gdouble) STATS_SIZE / MAX (width, height));
  gint        w      = MAX (1, (gint) (width  * scale));
  gint        h      = MAX (1, (gint) (height * scale));
  gfloat     *pixels = g_new (gfloat, w * h * 4);

  gegl_buffer_get (photo, GEGL_RECTANGLE (0, 0, w, h), scale, format, pixels,
                   GEGL_AUTO_ROWSTRIDE,
                   GEGL_ABYSS_CLAMP | GEGL_BUFFER_FILTER_BOX);
  gimp_photo_stats_get (pixels, w * h, &self->stats);
  g_free (pixels);

  if (plain)
    {
      gint size = MAX (1, MIN (width, height));
      gint x    = (width  - size) / 2;
      gint y    = (height - size) / 3;   /*  faces are rather above the middle  */

      *plain = g_new (gfloat, 4 * PREVIEW_SIZE * PREVIEW_SIZE);
      gegl_buffer_get (photo,
                       GEGL_RECTANGLE ((gint64) x * PREVIEW_SIZE / size,
                                       (gint64) y * PREVIEW_SIZE / size,
                                       PREVIEW_SIZE, PREVIEW_SIZE),
                       (gdouble) PREVIEW_SIZE / size, format, *plain,
                       GEGL_AUTO_ROWSTRIDE,
                       GEGL_ABYSS_CLAMP | GEGL_BUFFER_FILTER_BOX);
    }

  g_object_unref (photo);
}

static void
easy_auto_toggled (GtkWidget *button,
                   EasyAuto  *self)
{
  gint i;

  if (self->updating || ! self->image)
    return;

  for (i = 0; i <= GIMP_AUTO_EDIT_N; i++)
    if (self->buttons[i] == button)
      {
        if (i == 0)
          {
            gimp_image_set_auto_edit (self->image, -1, NULL);
          }
        else
          {
            GimpLightColorValues values;

            /*  the photo can have changed since the previews were made  */
            easy_auto_measure (self, NULL);
            gimp_auto_edit_get_values (i - 1, &self->stats, &values);
            gimp_image_set_auto_edit (self->image, i - 1, &values);
          }

        gimp_easy_select_photo (self->image);
        gimp_image_flush (self->image);
      }

  g_clear_object (&self->step);
  easy_auto_sync (self);
}

static void
easy_auto_strength_changed (GtkAdjustment *adjustment,
                            EasyAuto      *self)
{
  GimpLayer *layer;
  GimpUndo  *undo;

  if (self->updating || ! self->image)
    return;

  layer = gimp_image_get_auto_edit (self->image, NULL, NULL);
  if (! layer)
    return;

  /*  one step for the whole way of the slider  */
  undo = gimp_image_undo_can_compress (self->image, GIMP_TYPE_ITEM_UNDO,
                                       GIMP_UNDO_LAYER_OPACITY);

  gimp_layer_set_opacity (layer, gtk_adjustment_get_value (adjustment),
                          ! undo ||
                          GIMP_ITEM_UNDO (undo)->item != GIMP_ITEM (layer));
  gimp_image_flush (self->image);
}

static void
easy_auto_value_changed (GtkAdjustment *adjustment,
                         EasyAuto      *self)
{
  GimpUndoStack *stack;
  gboolean       added;
  gboolean       same;
  gint           i;

  if (self->updating || ! self->image)
    return;

  stack = gimp_image_get_undo_stack (self->image);
  added = gimp_image_get_auto_edit (self->image, NULL, NULL) == NULL;
  same  = (self->step && self->step == gimp_undo_stack_peek (stack) &&
           g_object_get_data (G_OBJECT (self->step), "easy-slider") == adjustment);

  for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
    if (self->values[i] == adjustment)
      gimp_image_set_light_value (self->image, i,
                                  gtk_adjustment_get_value (adjustment) *
                                  gimp_light_color_get_limit (i),
                                  ! same);

  if (! same)
    {
      g_set_object (&self->step, gimp_undo_stack_peek (stack));
      if (self->step)
        g_object_set_data (G_OBJECT (self->step), "easy-slider", adjustment);
    }

  if (added)
    {
      gimp_easy_select_photo (self->image);
      easy_auto_sync (self);
    }

  gimp_image_flush (self->image);
}

/*  The photo itself with every edit  */
static gboolean
easy_auto_load (gpointer data)
{
  EasyAuto *self  = data;
  gfloat   *plain = NULL;
  gint      i, x, y, c;

  self->load_id = 0;

  if (! self->image)
    return G_SOURCE_REMOVE;

  easy_auto_measure (self, &plain);

  for (i = 0; i <= GIMP_AUTO_EDIT_N; i++)
    {
      GdkPixbuf *pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8,
                                          PREVIEW_SIZE, PREVIEW_SIZE);
      gfloat    *pixels = g_memdup2 (plain, 4 * PREVIEW_SIZE * PREVIEW_SIZE *
                                            sizeof (gfloat));

      if (i > 0)
        {
          GimpLightColorValues values;

          gimp_auto_edit_get_values (i - 1, &self->stats, &values);
          gimp_light_color_apply (&values, PREVIEW_SIZE, PREVIEW_SIZE,
                                  pixels, PREVIEW_SIZE, PREVIEW_SIZE);
        }

      for (y = 0; y < PREVIEW_SIZE; y++)
        {
          const gfloat *p   = pixels + 4 * PREVIEW_SIZE * y;
          guchar       *out = gdk_pixbuf_get_pixels (pixbuf) +
                              y * gdk_pixbuf_get_rowstride (pixbuf);

          for (x = 0; x < PREVIEW_SIZE; x++)
            for (c = 0; c < 3; c++)
              {
                gfloat a = CLAMP (p[4 * x + 3], 0.0f, 1.0f);
                gfloat v = CLAMP (p[4 * x + c], 0.0f, 1.0f);

                out[3 * x + c] = (guchar) ((v * a + 0.5f * (1.0f - a)) *
                                           255.0f + 0.5f);
              }
        }

      gtk_image_set_from_pixbuf (GTK_IMAGE (self->previews[i]), pixbuf);
      g_object_unref (pixbuf);
      g_free (pixels);
    }

  g_free (plain);

  easy_auto_sync (self);

  return G_SOURCE_REMOVE;
}

static void
easy_auto_undo_event (GimpImage     *image,
                      GimpUndoEvent  event,
                      GimpUndo      *undo,
                      EasyAuto      *self)
{
  if (event == GIMP_UNDO_EVENT_UNDO || event == GIMP_UNDO_EVENT_REDO)
    {
      g_clear_object (&self->step);
      easy_auto_sync (self);
    }
}

static void
easy_auto_set_image (EasyAuto  *self,
                     GimpImage *image)
{
  if (image != self->image && self->image)
    {
      g_signal_handlers_disconnect_by_data (self->image, self);
      g_clear_weak_pointer (&self->image);
      g_clear_object (&self->step);
    }

  if (image && ! self->image)
    {
      g_set_weak_pointer (&self->image, image);
      g_signal_connect (image, "undo-event",
                        G_CALLBACK (easy_auto_undo_event),
                        self);
    }

  g_clear_handle_id (&self->load_id, g_source_remove);

  if (image && gtk_widget_get_mapped (self->box))
    self->load_id = g_timeout_add (180, easy_auto_load, self);
}

static void
easy_auto_image_changed (GimpContext *context,
                         GimpImage   *image,
                         EasyAuto    *self)
{
  easy_auto_set_image (self, image);
}

static void
easy_auto_map (GtkWidget *box,
               EasyAuto  *self)
{
  easy_auto_set_image (self, gimp_context_get_image (self->context));
}

static void
easy_auto_destroy (GtkWidget *box,
                   EasyAuto  *self)
{
  g_signal_handlers_disconnect_by_data (self->context, self);
  easy_auto_set_image (self, NULL);
}

static void
easy_auto_free (EasyAuto *self)
{
  g_clear_handle_id (&self->load_id, g_source_remove);
  g_clear_object (&self->step);
  g_object_unref (self->context);
  g_free (self);
}


/*  public functions  */

GtkWidget *
gimp_easy_auto_new (GimpContext *context)
{
  EasyAuto  *self;
  GtkWidget *grid;
  GtkWidget *expander;
  GtkWidget *vbox;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  self = g_new0 (EasyAuto, 1);

  self->context = g_object_ref (context);
  self->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  g_object_set_data_full (G_OBJECT (self->box), "gimp-easy-auto", self,
                          (GDestroyNotify) easy_auto_free);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
  gtk_box_pack_start (GTK_BOX (self->box), grid, FALSE, FALSE, 0);

  for (i = 0; i <= GIMP_AUTO_EDIT_N; i++)
    {
      GtkWidget *button = gtk_toggle_button_new ();
      GtkWidget *box    = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
      GtkWidget *label  = gtk_label_new (get_title (i));

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_widget_set_tooltip_text (button, gettext (tooltips[i]));
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "thumb");
      gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 9);

      self->buttons[i]  = button;
      self->previews[i] = gtk_image_new ();
      gtk_widget_set_size_request (self->previews[i], PREVIEW_SIZE, PREVIEW_SIZE);

      gtk_box_pack_start (GTK_BOX (box), self->previews[i], FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);
      gtk_container_add (GTK_CONTAINER (button), box);
      gtk_grid_attach (GTK_GRID (grid), button, i % COLUMNS, i / COLUMNS, 1, 1);

      g_signal_connect (button, "toggled",
                        G_CALLBACK (easy_auto_toggled),
                        self);
    }

  self->strength = gimp_easy_slider_new (_("How much"), 0.0, 1.0,
                                         &self->strength_adj);
  gtk_box_pack_start (GTK_BOX (self->box), self->strength, FALSE, FALSE, 0);
  g_signal_connect (self->strength_adj, "value-changed",
                    G_CALLBACK (easy_auto_strength_changed),
                    self);

  expander = gtk_expander_new (_("Change it yourself"));
  gtk_box_pack_start (GTK_BOX (self->box), expander, FALSE, FALSE, 0);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  gtk_container_add (GTK_CONTAINER (expander), vbox);

  for (i = 0; i < G_N_ELEMENTS (sliders); i++)
    {
      GtkAdjustment *adjustment;
      GtkWidget     *slider;

      slider = gimp_easy_slider_new (gettext (sliders[i].title), -1.0, 1.0,
                                     &adjustment);
      gimp_easy_slider_add_mark (slider, 0.0, NULL);
      gtk_box_pack_start (GTK_BOX (vbox), slider, FALSE, FALSE, 0);

      self->values[sliders[i].value] = adjustment;
      g_signal_connect (adjustment, "value-changed",
                        G_CALLBACK (easy_auto_value_changed),
                        self);
    }

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_auto_image_changed),
                    self);
  g_signal_connect_after (self->box, "map",
                          G_CALLBACK (easy_auto_map),
                          self);
  g_signal_connect (self->box, "destroy",
                    G_CALLBACK (easy_auto_destroy),
                    self);

  gtk_widget_show_all (self->box);
  easy_auto_sync (self);

  return self->box;
}
