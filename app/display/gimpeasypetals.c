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

/* gimpeasypetals.c — The buttons for rose petals, confetti and light.
 *
 * exports: gimp_easy_petals_new()
 * used_by: app/display/gimpeasypanel.c, on two pages
 * related: app/core/gimpimage-petals.c — draws them
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-petals.h"

#include "gimpeasypetals.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define THUMB_SIZE 48
#define COLUMNS    4


static const gchar *titles[GIMP_PETALS_N_KINDS] =
{
  NC_("petals", "Rose petals"),
  NC_("petals", "Hearts"),
  NC_("petals", "Confetti"),
  NC_("petals", "Sparkles"),
  NC_("petals", "Soft lights"),
  NC_("petals", "Sunlight"),
  NC_("petals", "Soap bubbles"),
  NC_("petals", "Snow")
};


/*  private functions  */

static void
easy_petals_clicked (GtkWidget   *button,
                     GimpContext *context)
{
  GimpImage *image = gimp_context_get_image (context);
  gint       kind  = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                         "kind"));

  if (! image)
    return;

  gimp_set_busy (context->gimp);
  gimp_image_add_petals (image, kind,
                         g_dpgettext2 (NULL, "petals", titles[kind]));
  gimp_unset_busy (context->gimp);

  /*  what is clicked next is for the photo, the petals stay where they are  */
  gimp_easy_select_photo (image);
  gimp_image_flush (image);
}

static void
easy_petals_remove (GtkWidget   *button,
                    GimpContext *context)
{
  GimpImage *image = gimp_context_get_image (context);
  gint       i;

  if (! image)
    return;

  for (i = 0; i < GIMP_PETALS_N_KINDS; i++)
    if (gimp_image_find_petals (image, i))
      {
        gimp_image_remove_petals (image);
        gimp_easy_select_photo (image);
        gimp_image_flush (image);
        break;
      }
}

static gboolean
easy_petals_draw (GtkWidget *area,
                  cairo_t   *cr,
                  gpointer   kind)
{
  cairo_pattern_t *pattern = cairo_pattern_create_linear (0, 0, 0, THUMB_SIZE);

  /*  dark enough for light and snow, but not for a night  */
  cairo_pattern_add_color_stop_rgb (pattern, 0.0, 0.42, 0.40, 0.47);
  cairo_pattern_add_color_stop_rgb (pattern, 1.0, 0.27, 0.26, 0.33);
  cairo_set_source (cr, pattern);
  cairo_paint (cr);
  cairo_pattern_destroy (pattern);

  gimp_petals_draw_example (cr, GPOINTER_TO_INT (kind), THUMB_SIZE);

  return TRUE;
}


/*  public functions  */

GtkWidget *
gimp_easy_petals_new (GimpContext *context)
{
  GtkWidget *box;
  GtkWidget *grid;
  GtkWidget *button;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  box  = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);

  gtk_box_pack_start (GTK_BOX (box),
                      gimp_easy_label_new (_("Petals and light"), "heading"),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box),
                      gimp_easy_label_new (_("They keep off the faces. Click "
                                             "again for other places."), NULL),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), grid, FALSE, FALSE, 0);

  for (i = 0; i < GIMP_PETALS_N_KINDS; i++)
    {
      GtkWidget *area = gtk_drawing_area_new ();

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "thumb");
      gtk_widget_set_tooltip_text (button,
                                   g_dpgettext2 (NULL, "petals", titles[i]));
      gtk_widget_set_size_request (area, THUMB_SIZE, THUMB_SIZE);
      gtk_widget_set_halign (area, GTK_ALIGN_CENTER);
      gtk_container_add (GTK_CONTAINER (button), area);
      gtk_grid_attach (GTK_GRID (grid), button, i % COLUMNS, i / COLUMNS, 1, 1);

      g_object_set_data (G_OBJECT (button), "kind", GINT_TO_POINTER (i));
      g_signal_connect (area, "draw",
                        G_CALLBACK (easy_petals_draw),
                        GINT_TO_POINTER (i));
      g_signal_connect_object (button, "clicked",
                               G_CALLBACK (easy_petals_clicked),
                               context, 0);
    }

  button = gtk_button_new_with_label (_("Take petals and light away"));
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
  g_signal_connect_object (button, "clicked",
                           G_CALLBACK (easy_petals_remove),
                           context, 0);

  gtk_widget_show_all (box);

  return box;
}
