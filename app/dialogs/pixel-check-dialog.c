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

/* pixel-check-dialog.c — Shows what is a few pixels off, and fixes it.
 *
 * exports: see pixel-check-dialog.h
 * used_by: see pixel-check-dialog.h
 * rules:   see app/core/gimpimage-pixel-check.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pixel accuracy | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-pixel-check.h"
#include "core/gimpitem.h"
#include "core/gimplayer.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpviewabledialog.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimpdisplayshell-scale.h"
#include "display/gimpdisplayshell-scroll.h"

#include "pixel-check-dialog.h"

#include "gimp-intl.h"


enum
{
  RESPONSE_CHECK = 1,
  RESPONSE_FIX_ALL
};

typedef struct
{
  GimpImage   *image;
  GimpContext *context;
  GimpDisplay *display;     /*  NULL when it was closed  */

  GtkWidget   *dialog;
  GtkWidget   *label;
  GtkWidget   *list;
  GPtrArray   *problems;
} PixelDialog;


static void   check (PixelDialog *pixel);


static void
pixel_dialog_free (gpointer data)
{
  PixelDialog *pixel = data;

  g_clear_weak_pointer (&pixel->display);
  g_clear_pointer (&pixel->problems, g_ptr_array_unref);
  g_object_unref (pixel->context);
  g_free (pixel);
}

static const GimpPixelProblem *
get_problem (GtkWidget *widget)
{
  return g_object_get_data (G_OBJECT (widget), "problem");
}

/*  So large that one can count the pixels  */
static void
show_place (PixelDialog            *pixel,
            const GimpPixelProblem *problem)
{
  GList *layers;

  if (gimp_item_is_attached (GIMP_ITEM (problem->layer)))
    {
      layers = g_list_prepend (NULL, problem->layer);
      gimp_image_set_selected_layers (pixel->image, layers);
      g_list_free (layers);
      gimp_image_flush (pixel->image);
    }

  if (pixel->display && gimp_display_get_image (pixel->display) == pixel->image)
    {
      GimpDisplayShell *shell = gimp_display_get_shell (pixel->display);

      gimp_display_shell_scale (shell, GIMP_ZOOM_TO, 12.0,
                                GIMP_ZOOM_FOCUS_IMAGE_CENTER);
      gimp_display_shell_scroll_center_image_xy (shell, problem->x, problem->y);
    }
}

static void
row_activated (GtkListBox    *list,
               GtkListBoxRow *row,
               PixelDialog   *pixel)
{
  show_place (pixel, get_problem (GTK_WIDGET (row)));
}

static void
fix_clicked (GtkWidget   *button,
             PixelDialog *pixel)
{
  const GimpPixelProblem *problem = get_problem (button);

  gimp_image_fix_pixel_problem (pixel->image, pixel->context, problem);
  gimp_image_flush (pixel->image);
  check (pixel);
}

static void
check (PixelDialog *pixel)
{
  GList *children = gtk_container_get_children (GTK_CONTAINER (pixel->list));
  gchar *text;
  gint   i;

  g_list_free_full (children, (GDestroyNotify) gtk_widget_destroy);
  g_clear_pointer (&pixel->problems, g_ptr_array_unref);

  gimp_set_busy (pixel->image->gimp);
  pixel->problems = gimp_image_check_pixels (pixel->image);
  gimp_unset_busy (pixel->image->gimp);

  for (i = 0; i < pixel->problems->len; i++)
    {
      GimpPixelProblem *problem = g_ptr_array_index (pixel->problems, i);
      GtkWidget        *row     = gtk_list_box_row_new ();
      GtkWidget        *hbox    = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
      GtkWidget        *label   = gtk_label_new (problem->text);
      GtkWidget        *button  = gtk_button_new_with_label (_("Fix"));

      gtk_container_set_border_width (GTK_CONTAINER (hbox), 6);
      gtk_container_add (GTK_CONTAINER (row), hbox);

      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 46);
      gtk_box_pack_start (GTK_BOX (hbox), label, TRUE, TRUE, 0);

      gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
      gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);

      g_object_set_data (G_OBJECT (row),    "problem", problem);
      g_object_set_data (G_OBJECT (button), "problem", problem);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (fix_clicked),
                        pixel);

      gtk_widget_show_all (row);
      gtk_list_box_insert (GTK_LIST_BOX (pixel->list), row, -1);
    }

  if (pixel->problems->len)
    text = g_strdup_printf (ngettext ("%d thing is not exact. Click on it to see "
                                      "the place.",
                                      "%d things are not exact. Click on one to "
                                      "see the place.", pixel->problems->len),
                            pixel->problems->len);
  else
    text = g_strdup (_("Every edge is where it should be."));

  gtk_label_set_text (GTK_LABEL (pixel->label), text);
  g_free (text);

  gtk_dialog_set_response_sensitive (GTK_DIALOG (pixel->dialog),
                                     RESPONSE_FIX_ALL, pixel->problems->len > 0);
}

static void
response (GtkWidget   *dialog,
          gint         response_id,
          PixelDialog *pixel)
{
  switch (response_id)
    {
    case RESPONSE_CHECK:
      check (pixel);
      break;

    case RESPONSE_FIX_ALL:
      gimp_set_busy (pixel->image->gimp);
      gimp_image_fix_all_pixels (pixel->image, pixel->context);
      gimp_unset_busy (pixel->image->gimp);
      gimp_image_flush (pixel->image);
      check (pixel);
      break;

    default:
      gtk_widget_destroy (dialog);
      break;
    }
}


/*  public functions  */

GtkWidget *
pixel_check_dialog_new (GimpImage   *image,
                        GimpContext *context,
                        GimpDisplay *display)
{
  PixelDialog *pixel;
  GtkWidget   *vbox;
  GtkWidget   *scrolled;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (GIMP_IS_DISPLAY (display), NULL);

  pixel = g_new0 (PixelDialog, 1);
  pixel->image   = image;
  pixel->context = g_object_ref (context);
  g_set_weak_pointer (&pixel->display, display);

  pixel->dialog = gimp_viewable_dialog_new (g_list_prepend (NULL, image), context,
                                            _("Pixel Check"), "gimp-pixel-check",
                                            GIMP_ICON_TOOL_ALIGN,
                                            _("Finds what is a few pixels off"),
                                            GTK_WIDGET (gimp_display_get_shell (display)),
                                            gimp_standard_help_func,
                                            GIMP_HELP_IMAGE_PIXEL_CHECK,

                                            _("Check _Again"), RESPONSE_CHECK,
                                            _("Fix _All"),     RESPONSE_FIX_ALL,
                                            _("_Close"),       GTK_RESPONSE_CLOSE,

                                            NULL);
  g_object_set_data_full (G_OBJECT (pixel->dialog), "pixel-check", pixel,
                          pixel_dialog_free);
  gtk_window_set_default_size (GTK_WINDOW (pixel->dialog), 480, 380);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (pixel->dialog))),
                      vbox, TRUE, TRUE, 0);

  pixel->label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (pixel->label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (pixel->label), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), pixel->label, FALSE, FALSE, 0);

  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolled),
                                       GTK_SHADOW_IN);
  gtk_box_pack_start (GTK_BOX (vbox), scrolled, TRUE, TRUE, 0);

  pixel->list = gtk_list_box_new ();
  gtk_list_box_set_activate_on_single_click (GTK_LIST_BOX (pixel->list), TRUE);
  gtk_container_add (GTK_CONTAINER (scrolled), pixel->list);

  gtk_widget_show_all (vbox);

  g_signal_connect (pixel->list, "row-activated",
                    G_CALLBACK (row_activated),
                    pixel);
  g_signal_connect (pixel->dialog, "response",
                    G_CALLBACK (response),
                    pixel);

  check (pixel);

  return pixel->dialog;
}
