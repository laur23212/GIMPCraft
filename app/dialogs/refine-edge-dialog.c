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

/* refine-edge-dialog.c — Refine Edge, which shows its result on the image.
 *
 * exports: refine_edge_dialog_new()
 * used_by: app/actions/select-commands.c → select_refine_edge_cmd_callback
 * related: app/core/gimpsegmentation.cc → gimp_segmentation_refine_edges
 * rules:   nothing changes before OK: not the selection, not the preferences
 *          the preview runs on the main thread, as it needs GEGL operations. It
 *          has to stay small, and wait until the slider rests
 *          never hold a reference to the image: it would not close
 *          only hide the mask on the image if it is still the one from here
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 *          the dialog, with refine_edge_apply() from select-commands.c
 */

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "config/gimpdialogconfig.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimpmatte.h"
#include "core/gimppickable.h"
#include "core/gimpsegmentation.h"

#include "widgets/gimphelp-ids.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"

#include "refine-edge-dialog.h"

#include "gimp-intl.h"


#define PREVIEW_SIZE  800  /* pixels, takes less than half a second  */
#define PREVIEW_DELAY 150  /* ms                                     */


typedef struct
{
  GimpImage     *image;      /*  no reference, or "disconnect" never comes  */
  GimpDisplay   *display;    /*  weak  */

  GtkAdjustment *radius;
  GtkWidget     *toggle;
  guint          preview_id;

  GeglBuffer    *colors;     /*  small copies, NULL when they are outdated  */
  GeglBuffer    *selected;
  gdouble        scale;
  gint           x;
  gint           y;
  gint           width;      /*  of the original  */
  gint           height;

  GeglBuffer    *shown;
} RefineEdge;


/*  What to look at. With several layers, that is the whole image  */
static GeglBuffer *
refine_edge_get_colors (GimpImage *image,
                        gint      *x,
                        gint      *y)
{
  GimpPickable *pickable  = GIMP_PICKABLE (image);
  GList        *drawables = gimp_image_get_selected_drawables (image);

  *x = 0;
  *y = 0;

  if (g_list_length (drawables) == 1 &&
      ! gimp_viewable_get_children (drawables->data))
    {
      pickable = GIMP_PICKABLE (drawables->data);
      gimp_item_get_offset (GIMP_ITEM (pickable), x, y);
    }

  g_list_free (drawables);

  gimp_pickable_flush (pickable);

  return gimp_pickable_get_buffer_with_effects (pickable);
}

static void
refine_edge_apply (GimpImage *image,
                   gint       radius)
{
  GimpChannel *selection = gimp_image_get_mask (image);
  GeglBuffer  *selected  = gimp_drawable_get_buffer (GIMP_DRAWABLE (selection));
  GeglBuffer  *colors;
  GeglBuffer  *mask;
  GeglBuffer  *result;
  gint         x;
  gint         y;

  colors = refine_edge_get_colors (image, &x, &y);

  mask = gegl_buffer_new (gegl_buffer_get_extent (colors),
                          babl_format ("Y float"));
  gegl_buffer_copy (selected,
                    GEGL_RECTANGLE (x, y,
                                    gegl_buffer_get_width  (colors),
                                    gegl_buffer_get_height (colors)),
                    GEGL_ABYSS_NONE,
                    mask, NULL);

  gimp_set_busy (image->gimp);

  result = gimp_segmentation_refine_edges (colors, mask, radius);

  gimp_channel_select_buffer (selection, C_("undo-type", "Refine Edge"),
                              result, x, y,
                              GIMP_CHANNEL_OP_REPLACE,
                              FALSE, 0.0, 0.0);

  gimp_matte_remember (selection);

  gimp_unset_busy (image->gimp);

  g_object_unref (result);
  g_object_unref (mask);
  g_object_unref (colors);

  gimp_image_flush (image);
}


/*  the preview  */

/*  Copies the part of @buffer which starts at @x, @y  */
static GeglBuffer *
refine_edge_reduce (RefineEdge *refine,
                    GeglBuffer *buffer,
                    gint        x,
                    gint        y,
                    const Babl *format)
{
  GeglRectangle  extent = { 0, 0,
                            MAX (1, ROUND (refine->width  * refine->scale)),
                            MAX (1, ROUND (refine->height * refine->scale)) };
  GeglRectangle  area   = extent;
  guchar        *pixels;

  area.x = floor (x * refine->scale);
  area.y = floor (y * refine->scale);

  pixels = g_malloc ((gsize) extent.width * extent.height *
                     babl_format_get_bytes_per_pixel (format));

  gegl_buffer_get (buffer, &area, refine->scale, format, pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  return gegl_buffer_linear_new_from_data (pixels, format, &extent,
                                           GEGL_AUTO_ROWSTRIDE,
                                           g_free, pixels);
}

static void
refine_edge_hide_preview (RefineEdge *refine)
{
  if (refine->shown && refine->display)
    {
      GimpDisplayShell *shell = gimp_display_get_shell (refine->display);

      if (shell && shell->mask == refine->shown)
        gimp_display_shell_set_mask (shell, NULL, 0, 0, NULL, FALSE);
    }

  g_clear_object (&refine->shown);
}

static gboolean
refine_edge_preview (gpointer data)
{
  RefineEdge  *refine = data;
  GimpChannel *selection;
  GeglBuffer  *result;
  GeglColor   *color;
  gint         radius;

  refine->preview_id = 0;

  selection = gimp_image_get_mask (refine->image);

  if (! refine->display                                             ||
      gimp_display_get_image (refine->display) != refine->image     ||
      gimp_channel_is_empty (selection)                             ||
      ! gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (refine->toggle)))
    {
      refine_edge_hide_preview (refine);
      return G_SOURCE_REMOVE;
    }

  if (! refine->colors)
    {
      GeglBuffer          *colors = refine_edge_get_colors (refine->image,
                                                            &refine->x,
                                                            &refine->y);
      const GeglRectangle *extent = gegl_buffer_get_extent (colors);

      refine->width  = extent->width;
      refine->height = extent->height;
      refine->scale  = MIN (1.0, (gdouble) PREVIEW_SIZE /
                                 MAX (1, MAX (extent->width, extent->height)));

      refine->colors = refine_edge_reduce (refine, colors,
                                           extent->x, extent->y,
                                           babl_format ("R'G'B'A float"));
      g_clear_object (&refine->selected);
      g_object_unref (colors);
    }

  if (! refine->selected)
    refine->selected =
      refine_edge_reduce (refine,
                          gimp_drawable_get_buffer (GIMP_DRAWABLE (selection)),
                          refine->x, refine->y,
                          babl_format ("Y float"));

  radius = ROUND (gtk_adjustment_get_value (refine->radius) * refine->scale);
  result = gimp_segmentation_refine_edges (refine->colors, refine->selected,
                                           MAX (radius, 1));

  /*  what is not selected turns red, like with the quick mask  */
  color = gegl_color_new ("red");
  gimp_color_set_alpha (color, 0.5);

  gimp_display_shell_set_reduced_mask (gimp_display_get_shell (refine->display),
                                       result, refine->scale,
                                       refine->x, refine->y,
                                       color, TRUE);
  g_object_unref (color);

  g_set_object (&refine->shown, result);
  g_object_unref (result);

  return G_SOURCE_REMOVE;
}

/*  Starts to wait again each time  */
static void
refine_edge_queue_preview (RefineEdge *refine)
{
  g_clear_handle_id (&refine->preview_id, g_source_remove);

  refine->preview_id = g_timeout_add (PREVIEW_DELAY,
                                      refine_edge_preview, refine);
}

static void
refine_edge_image_changed (GimpImage     *image,
                           GimpDirtyMask  dirty_mask,
                           RefineEdge    *refine)
{
  if (dirty_mask & ~GIMP_DIRTY_SELECTION)
    {
      g_clear_object (&refine->colors);
      refine_edge_queue_preview (refine);
    }
}

static void
refine_edge_layers_changed (GimpImage  *image,
                            RefineEdge *refine)
{
  g_clear_object (&refine->colors);
  refine_edge_queue_preview (refine);
}

static void
refine_edge_selection_changed (GimpImage  *image,
                               RefineEdge *refine)
{
  g_clear_object (&refine->selected);
  refine_edge_queue_preview (refine);
}


/*  the dialog  */

static void
refine_edge_stop (RefineEdge *refine)
{
  g_clear_handle_id (&refine->preview_id, g_source_remove);

  g_signal_handlers_disconnect_by_data (refine->image, refine);

  refine_edge_hide_preview (refine);
}

static void
refine_edge_destroy (GtkWidget  *dialog,
                     RefineEdge *refine)
{
  refine_edge_stop (refine);

  g_clear_weak_pointer (&refine->display);
  g_clear_object (&refine->colors);
  g_clear_object (&refine->selected);

  g_free (refine);
}

static void
refine_edge_response (GtkWidget  *dialog,
                      gint        response_id,
                      RefineEdge *refine)
{
  if (response_id == GTK_RESPONSE_OK)
    {
      gdouble radius = ROUND (gtk_adjustment_get_value (refine->radius));

      gtk_widget_set_visible (dialog, FALSE);
      refine_edge_stop (refine);

      g_object_set (refine->image->gimp->config,
                    "selection-refine-radius", radius,
                    NULL);

      if (! gimp_channel_is_empty (gimp_image_get_mask (refine->image)))
        refine_edge_apply (refine->image, radius);
    }

  gtk_widget_destroy (dialog);
}

/**
 * refine_edge_dialog_new:
 * @display: a display with an image
 *
 * Returns: a dialog which refines the selection of the image, or leaves it as
 *          it is when it is cancelled.
 **/
GtkWidget *
refine_edge_dialog_new (GimpDisplay *display)
{
  RefineEdge       *refine;
  GimpDialogConfig *config;
  GtkWidget        *dialog;
  GtkWidget        *vbox;
  GtkWidget        *scale;

  g_return_val_if_fail (GIMP_IS_DISPLAY (display), NULL);
  g_return_val_if_fail (gimp_display_get_image (display) != NULL, NULL);

  refine = g_new0 (RefineEdge, 1);

  refine->image = gimp_display_get_image (display);
  g_set_weak_pointer (&refine->display, display);

  config = GIMP_DIALOG_CONFIG (refine->image->gimp->config);

  dialog = gimp_dialog_new (_("Refine Edge"), "gimp-selection-refine-edge",
                            GTK_WIDGET (gimp_display_get_shell (display)), 0,
                            gimp_standard_help_func,
                            GIMP_HELP_SELECTION_REFINE_EDGE,

                            _("_Cancel"), GTK_RESPONSE_CANCEL,
                            _("_OK"),     GTK_RESPONSE_OK,

                            NULL);

  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
  gimp_dialog_set_alternative_button_order (GTK_DIALOG (dialog),
                                            GTK_RESPONSE_OK,
                                            GTK_RESPONSE_CANCEL,
                                            -1);

  gtk_window_set_resizable (GTK_WINDOW (dialog), FALSE);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                      vbox, TRUE, TRUE, 0);
  gtk_widget_set_visible (vbox, TRUE);

  refine->radius = gtk_adjustment_new (config->selection_refine_radius,
                                       1.0, 250.0, 1.0, 10.0, 0.0);

  scale = gimp_spin_scale_new (refine->radius,
                               _("Look for hair and fine details within"), 0);
  gtk_widget_set_size_request (scale, 340, -1);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
  gtk_widget_set_visible (scale, TRUE);

  refine->toggle = gtk_check_button_new_with_mnemonic (_("_Preview"));
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (refine->toggle), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), refine->toggle, FALSE, FALSE, 0);
  gtk_widget_set_visible (refine->toggle, TRUE);

  g_signal_connect_swapped (refine->radius, "value-changed",
                            G_CALLBACK (refine_edge_queue_preview), refine);
  g_signal_connect_swapped (refine->toggle, "toggled",
                            G_CALLBACK (refine_edge_queue_preview), refine);

  g_signal_connect (refine->image, "dirty",
                    G_CALLBACK (refine_edge_image_changed), refine);
  g_signal_connect (refine->image, "clean",
                    G_CALLBACK (refine_edge_image_changed), refine);
  g_signal_connect (refine->image, "selected-layers-changed",
                    G_CALLBACK (refine_edge_layers_changed), refine);
  g_signal_connect (refine->image, "mask-changed",
                    G_CALLBACK (refine_edge_selection_changed), refine);

  /*  the image is closed  */
  g_signal_connect_object (refine->image, "disconnect",
                           G_CALLBACK (gtk_widget_destroy), dialog,
                           G_CONNECT_SWAPPED);

  g_signal_connect (dialog, "response",
                    G_CALLBACK (refine_edge_response), refine);
  g_signal_connect (dialog, "destroy",
                    G_CALLBACK (refine_edge_destroy), refine);

  refine_edge_queue_preview (refine);

  return dialog;
}
