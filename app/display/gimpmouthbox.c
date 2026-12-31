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

/* gimpmouthbox.c — Pictures of mouths to click on, in Easy Mode.
 *
 * exports: gimp_mouth_box_new()
 * used_by: app/display/gimpeasyfaces.c
 * related: app/core/gimpimage-mouth.h — does everything
 * rules:   A click shows the result at once, whatever is in the photo.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | instant mouths | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-faces.h"
#include "core/gimpimage-mouth.h"
#include "core/gimplayer.h"

#include "widgets/gimpdesigns.h"

#include "gimpeasywidgets.h"
#include "gimpmouthbox.h"
#include "gimpstudiopages.h"

#include "gimp-intl.h"


#define COLUMNS      4
#define PREVIEW_SIZE 56


static void
mouth_box_clicked (GtkWidget   *button,
                   GimpContext *context)
{
  GimpImage       *image = gimp_context_get_image (context);
  const GimpMouth *mouth = g_object_get_data (G_OBJECT (button), "mouth");
  GimpLayer       *layer;
  gint             face  = -1;

  if (! image)
    return;

  if (gimp_image_get_n_faces (image) > 0)
    {
      face = gimp_easy_get_face (image);
      if (face < 0)
        face = gimp_image_get_largest_face (image);
    }

  layer = gimp_image_put_mouth (image, context, mouth, face);

  if (layer)
    gimp_studio_choose_layer (context, image, layer);
}

GtkWidget *
gimp_mouth_box_new (GimpContext *context)
{
  const GimpMouth *mouths;
  GtkWidget       *vbox;
  GtkWidget       *grid;
  gint             n_mouths;
  gint             n = 0;
  gint             i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_easy_label_new (_("Funny mouths, also for animals"), NULL),
                      FALSE, FALSE, 0);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
  gtk_box_pack_start (GTK_BOX (vbox), grid, FALSE, FALSE, 0);

  mouths = gimp_mouths_get (&n_mouths);

  for (i = 0; i < n_mouths; i++)
    {
      GdkPixbuf *pixbuf = gimp_mouth_load (&mouths[i], PREVIEW_SIZE);
      GtkWidget *button;
      GtkWidget *image;

      if (! pixbuf)
        continue;

      button = gtk_button_new ();
      image  = gtk_image_new_from_pixbuf (pixbuf);
      g_object_unref (pixbuf);

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button), "thumb");
      gtk_widget_set_size_request (image, PREVIEW_SIZE, PREVIEW_SIZE * 3 / 4);
      gtk_container_add (GTK_CONTAINER (button), image);
      gtk_widget_set_tooltip_text (button, gettext (mouths[i].title));
      atk_object_set_name (gtk_widget_get_accessible (button),
                           gettext (mouths[i].title));

      g_object_set_data (G_OBJECT (button), "mouth", (gpointer) &mouths[i]);
      g_signal_connect_object (button, "clicked",
                               G_CALLBACK (mouth_box_clicked),
                               context, 0);

      gtk_grid_attach (GTK_GRID (grid), button, n % COLUMNS, n / COLUMNS, 1, 1);
      n++;
    }

  gtk_box_pack_start (GTK_BOX (vbox),
                      gimp_easy_label_new (_("Drag it to the right place. A corner makes "
                                             "it larger or smaller. Another click here "
                                             "exchanges it."), "page-text"),
                      FALSE, FALSE, 0);

  gtk_widget_show_all (vbox);
  gtk_widget_set_no_show_all (vbox, TRUE);
  if (n == 0)
    gtk_widget_hide (vbox);

  return vbox;
}
