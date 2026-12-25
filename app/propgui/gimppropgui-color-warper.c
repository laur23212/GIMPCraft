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

/* gimppropgui-color-warper.c — The window of the color warper.
 *
 * exports: _gimp_prop_gui_new_color_warper()
 * used_by: app/propgui/gimppropgui.c → gui_new_funcs
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | color-warper | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "propgui-types.h"

#include "operations/gimpcolorwarp.h"

#include "core/gimp.h"
#include "core/gimpadjustmentlayer.h"
#include "core/gimpcontext.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"

#include "widgets/gimpcolorwarpview.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimppropgui.h"
#include "gimppropgui-color-warper.h"

#include "gimp-intl.h"


#define VIEW_SIZE     270

/*  how many pixels of the image are shown as dots, and looked at for that  */
#define CLOUD_SIDE    128
#define CLOUD_PIXELS  (12 * 1000 * 1000)


typedef struct
{
  GimpColorWarpView *view;

  GtkWidget         *readout;
  GtkWidget         *lock_toggle;
  GtkWidget         *lock_scale;
  GtkWidget         *across_combo;
  GtkWidget         *up_combo;
  GtkWidget         *axis_combo;
  GtkWidget         *model_combo;
  GtkWidget         *selection_box;
  GtkWidget         *pin_toggle;
  GtkWidget         *ring_button;
  GtkWidget         *spoke_button;
  GtkAdjustment     *lum;
  GtkWidget         *lum_scale;

  /*  while the widgets are set, they are not asked  */
  gboolean           updating;

  /*  a drag in the image  */
  gint               pick_x;
  gint               pick_y;
} WarperGui;


/*  the colors of the layer, as dots  */
static void
warper_set_samples (WarperGui   *gui,
                    GimpContext *context)
{
  GimpImage     *image;
  GList         *drawables;
  GeglBuffer    *buffer;
  GeglRectangle  rect;
  gfloat        *pixels;
  gdouble       *rgb;
  gdouble        scale;
  gint           n = 0;
  gint           i, c;

  /*  the options of a tool, which "context" is, have no image  */
  image = gimp_context_get_image (gimp_get_user_context (context->gimp));

  if (! image)
    return;

  drawables = gimp_image_get_selected_drawables (image);

  if (! drawables)
    return;

  if (GIMP_IS_ADJUSTMENT_LAYER (drawables->data))
    {
      gint width  = gimp_image_get_width  (image);
      gint height = gimp_image_get_height (image);

      /*  The picture below it has to be made for this. In a huge one, the
       *  middle has to do.
       */
      scale = MIN (1.0, sqrt (CLOUD_PIXELS / ((gdouble) width * height)));

      rect.width  = MAX (1, width  * scale);
      rect.height = MAX (1, height * scale);
      rect.x      = (width  - rect.width)  / 2;
      rect.y      = (height - rect.height) / 2;

      buffer = gimp_adjustment_layer_render_backdrop (drawables->data, &rect);
    }
  else
    {
      buffer = g_object_ref (gimp_drawable_get_buffer (drawables->data));
      rect   = *gegl_buffer_get_extent (buffer);
    }

  g_list_free (drawables);

  scale = MIN (1.0, (gdouble) CLOUD_SIDE / MAX (rect.width, rect.height));

  rect.x      = floor (rect.x * scale);
  rect.y      = floor (rect.y * scale);
  rect.width  = MAX (1, floor (rect.width  * scale));
  rect.height = MAX (1, floor (rect.height * scale));

  pixels = g_new (gfloat,  rect.width * rect.height * 4);
  rgb    = g_new (gdouble, rect.width * rect.height * 3);

  gegl_buffer_get (buffer, &rect, scale, babl_format ("R'G'B'A float"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < rect.width * rect.height; i++)
    if (pixels[4 * i + 3] > 0.01f)
      {
        for (c = 0; c < 3; c++)
          rgb[3 * n + c] = CLAMP (pixels[4 * i + c], 0.0f, 1.0f);
        n++;
      }

  gimp_color_warp_view_set_samples (gui->view, rgb, n);

  g_free (rgb);
  g_free (pixels);
  g_object_unref (buffer);
}

static void
combo_set (GtkWidget *combo,
           gint       value)
{
  /*  a size which is not in the list can come from a file  */
  if (! gimp_int_combo_box_set_active (GIMP_INT_COMBO_BOX (combo), value))
    {
      GtkTreeModel *model = gtk_combo_box_get_model (GTK_COMBO_BOX (combo));
      GtkTreeIter   iter;
      gchar        *label = g_strdup_printf ("%d", value);

      gtk_list_store_append (GTK_LIST_STORE (model), &iter);
      gtk_list_store_set (GTK_LIST_STORE (model), &iter,
                          GIMP_INT_STORE_VALUE, value,
                          GIMP_INT_STORE_LABEL, label,
                          -1);
      g_free (label);

      gimp_int_combo_box_set_active (GIMP_INT_COMBO_BOX (combo), value);
    }
}

static void
warper_update (GimpColorWarpView *view,
               WarperGui         *gui)
{
  GimpColorWarpSelection  selection;
  gboolean                tone = gimp_color_warp_view_get_tone (view);
  gchar                  *text;
  gint                    across, up, axis, model;

  gui->updating = TRUE;

  gimp_color_warp_view_get_grid (view, &across, &up, &axis, &model);
  gimp_color_warp_view_get_selection (view, &selection);

  combo_set (gui->across_combo, across);
  combo_set (gui->up_combo,     up);
  gimp_int_combo_box_set_active (GIMP_INT_COMBO_BOX (gui->axis_combo),  axis);
  gimp_int_combo_box_set_active (GIMP_INT_COMBO_BOX (gui->model_combo), model);
  gtk_widget_set_visible (gui->axis_combo, tone);

  gtk_widget_set_sensitive (gui->selection_box, selection.n_selected > 0);
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (gui->pin_toggle),
                                selection.pinned);
  gtk_button_set_label (GTK_BUTTON (gui->ring_button),
                        tone ? _("Row")    : _("Ring"));
  gtk_button_set_label (GTK_BUTTON (gui->spoke_button),
                        tone ? _("Column") : _("Spoke"));
  gtk_adjustment_set_value (gui->lum, selection.lum * 100.0);
  gtk_widget_set_visible (gui->lum_scale, ! tone);

  if (selection.n_selected == 0)
    text = g_strdup (_("Drag a point to move its colors. Right-click pins it."));
  else if (tone)
    text = g_strdup_printf (_("Color %+.2f → %+.2f, brightness %.2f → %.2f"),
                            selection.from[0], selection.to[0],
                            selection.from[1], selection.to[1]);
  else
    text = g_strdup_printf (_("Hue %.0f° → %.0f°, saturation %.2f → %.2f"),
                            selection.from[0], selection.to[0],
                            selection.from[1], selection.to[1]);

  gtk_label_set_text (GTK_LABEL (gui->readout), text);
  g_free (text);

  gui->updating = FALSE;
}

static void
warper_tone_toggled (GtkToggleButton *button,
                     WarperGui       *gui)
{
  gimp_color_warp_view_set_tone (gui->view, gtk_toggle_button_get_active (button));
}

static void
warper_lock_changed (GtkWidget *widget,
                     WarperGui *gui)
{
  gboolean lock;
  gint     steps;

  lock  = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (gui->lock_toggle));
  steps = RINT (gtk_spin_button_get_value (GTK_SPIN_BUTTON (gui->lock_scale)));

  gtk_widget_set_sensitive (gui->lock_scale, lock);
  gimp_color_warp_view_set_lock (gui->view, lock ? steps : 0);
}

static void
warper_grid_changed (GtkWidget *combo,
                     WarperGui *gui)
{
  gint across, up, axis, model;

  if (gui->updating                                                              ||
      ! gimp_int_combo_box_get_active (GIMP_INT_COMBO_BOX (gui->across_combo), &across) ||
      ! gimp_int_combo_box_get_active (GIMP_INT_COMBO_BOX (gui->up_combo),     &up))
    return;

  gimp_color_warp_view_set_grid (gui->view, across, up);

  if (gimp_int_combo_box_get_active (GIMP_INT_COMBO_BOX (gui->axis_combo), &axis))
    gimp_color_warp_view_set_axis (gui->view, axis);

  if (gimp_int_combo_box_get_active (GIMP_INT_COMBO_BOX (gui->model_combo), &model))
    gimp_color_warp_view_set_model (gui->view, model);
}

static void
warper_pin_toggled (GtkWidget *button,
                    WarperGui *gui)
{
  if (! gui->updating)
    gimp_color_warp_view_toggle_pins (gui->view);
}

static void
warper_ring_clicked (GtkWidget *button,
                     WarperGui *gui)
{
  gimp_color_warp_view_select_line (gui->view, TRUE);
}

static void
warper_spoke_clicked (GtkWidget *button,
                      WarperGui *gui)
{
  gimp_color_warp_view_select_line (gui->view, FALSE);
}

static void
warper_reset_clicked (GtkWidget *button,
                      WarperGui *gui)
{
  gimp_color_warp_view_reset_selected (gui->view);
}

static void
warper_lum_changed (GtkAdjustment *adjustment,
                    WarperGui     *gui)
{
  if (! gui->updating)
    gimp_color_warp_view_set_lum (gui->view,
                                  gtk_adjustment_get_value (adjustment) / 100.0);
}

static void
warper_get_pointer (WarperGui *gui,
                    gint      *x,
                    gint      *y)
{
  GdkDisplay *display = gtk_widget_get_display (GTK_WIDGET (gui->view));
  GdkSeat    *seat    = gdk_display_get_default_seat (display);

  gdk_device_get_position (gdk_seat_get_pointer (seat), NULL, x, y);
}

/*  Press on a color of the image and drag: its point of the grid comes along,
 *  as if it was dragged there.
 */
static void
warper_color_picked (WarperGui  *gui,
                     gpointer    identifier,
                     gdouble     x,
                     gdouble     y,
                     const Babl *sample_format,
                     GeglColor  *color)
{
  GObject            *config;
  GimpColorPickState  state;
  gdouble             rgba[4];
  gint                pointer_x, pointer_y;

  config = g_object_get_data (G_OBJECT (gui->view), "color-warper-config");
  state  = GPOINTER_TO_INT (g_object_get_data (config, "gimp-pick-state"));

  warper_get_pointer (gui, &pointer_x, &pointer_y);

  if (state == GIMP_COLOR_PICK_STATE_START)
    {
      gint c;

      gegl_color_get_pixel (color, babl_format ("R'G'B'A double"), rgba);

      /*  there is no color where the layer is transparent  */
      if (rgba[3] <= 0.0)
        return;

      for (c = 0; c < 3; c++)
        rgba[c] = CLAMP (rgba[c], 0.0, 1.0);

      gui->pick_x = pointer_x;
      gui->pick_y = pointer_y;

      gimp_color_warp_view_pick_start (gui->view, rgba);
    }
  else
    {
      gimp_color_warp_view_pick_move (gui->view,
                                      pointer_x - gui->pick_x,
                                      pointer_y - gui->pick_y);
    }

  if (state == GIMP_COLOR_PICK_STATE_END)
    gimp_color_warp_view_pick_end (gui->view);
}

static GtkWidget *
size_combo_new (const gint *sizes,
                gint        n_sizes)
{
  GtkWidget *combo = g_object_new (GIMP_TYPE_INT_COMBO_BOX, NULL);
  gint       i;

  for (i = 0; i < n_sizes; i++)
    {
      gchar *label = g_strdup_printf ("%d", sizes[i]);

      gimp_int_combo_box_append (GIMP_INT_COMBO_BOX (combo),
                                 GIMP_INT_STORE_VALUE, sizes[i],
                                 GIMP_INT_STORE_LABEL, label,
                                 -1);
      g_free (label);
    }

  return combo;
}

static GtkWidget *
row_new (GtkWidget *vbox)
{
  GtkWidget *hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);

  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);
  gtk_widget_set_visible (hbox, TRUE);

  return hbox;
}

static void
row_add (GtkWidget   *hbox,
         GtkWidget   *widget,
         gboolean     expand,
         const gchar *tooltip)
{
  gtk_box_pack_start (GTK_BOX (hbox), widget, expand, expand, 0);
  gtk_widget_set_visible (widget, TRUE);

  if (tooltip)
    gimp_help_set_help_data (widget, tooltip, NULL);
}

GtkWidget *
_gimp_prop_gui_new_color_warper (GObject                  *config,
                                 GParamSpec              **param_specs,
                                 guint                     n_param_specs,
                                 GeglRectangle            *area,
                                 GimpContext              *context,
                                 GimpCreatePickerFunc      create_picker_func,
                                 GimpCreateControllerFunc  create_controller_func,
                                 gpointer                  creator)
{
  static const gint  across_sizes[] = { 4, 6, 8, 12, 16, 24 };
  static const gint  up_sizes[]     = { 2, 3, 4, 6, 8, 12, 16 };
  WarperGui         *gui;
  GtkWidget         *vbox;
  GtkWidget         *hbox;
  GtkWidget         *button;
  GtkWidget         *tone_button;
  GtkWidget         *label;
  GtkWidget         *frame;
  GtkWidget         *view;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

  gui = g_new0 (WarperGui, 1);
  g_object_set_data_full (G_OBJECT (vbox), "color-warper-gui", gui, g_free);

  view      = gimp_color_warp_view_new (config, "warp");
  gui->view = GIMP_COLOR_WARP_VIEW (view);
  g_object_set_data (G_OBJECT (view), "color-warper-config", config);

  /*  which grid  */
  hbox = row_new (vbox);
  gtk_box_set_spacing (GTK_BOX (hbox), 0);
  gtk_style_context_add_class (gtk_widget_get_style_context (hbox), "linked");

  button = gtk_radio_button_new_with_label (NULL, _("Hue and saturation"));
  gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (button), FALSE);
  row_add (hbox, button, TRUE,
           _("Move colors to another hue or saturation"));

  tone_button =
    gtk_radio_button_new_with_label_from_widget (GTK_RADIO_BUTTON (button),
                                                 _("Color and brightness"));
  gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (tone_button), FALSE);
  row_add (hbox, tone_button, TRUE,
           _("Make one color darker or brighter, such as only the sky"));

  if (create_picker_func)
    {
      button = create_picker_func (creator, "color-warper",
                                   GIMP_ICON_COLOR_PICKER_GRAY,
                                   _("Press on a color in the image and drag"),
                                   /* pick_abyss = */ FALSE,
                                   (GimpPickerCallback) warper_color_picked,
                                   gui);

      /*  not from the preview, where it was moved already  */
      g_object_set_data (G_OBJECT (button),
                         "picker-original", GINT_TO_POINTER (TRUE));

      hbox = row_new (vbox);
      row_add (hbox, button, FALSE, NULL);

      label = gtk_label_new (_("Drag colors in the image, or here:"));
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      row_add (hbox, label, TRUE, NULL);

      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), TRUE);
    }

  /*  the grid  */
  frame = gtk_aspect_frame_new (NULL, 0.5, 0.5, 1.0, FALSE);
  gtk_frame_set_shadow_type (GTK_FRAME (frame), GTK_SHADOW_IN);
  gtk_box_pack_start (GTK_BOX (vbox), frame, TRUE, TRUE, 0);
  gtk_widget_set_visible (frame, TRUE);

  gtk_widget_set_size_request (view, VIEW_SIZE, VIEW_SIZE);
  gtk_container_add (GTK_CONTAINER (frame), view);
  gtk_widget_set_visible (view, TRUE);

  gui->readout = gtk_label_new (NULL);
  gtk_label_set_ellipsize (GTK_LABEL (gui->readout), PANGO_ELLIPSIZE_END);
  gtk_box_pack_start (GTK_BOX (vbox), gui->readout, FALSE, FALSE, 0);
  gtk_widget_set_visible (gui->readout, TRUE);

  /*  Auto Lock  */
  hbox = row_new (vbox);

  gui->lock_toggle = gtk_check_button_new_with_mnemonic (_("Auto _lock:"));
  row_add (hbox, gui->lock_toggle, FALSE,
           _("Keep the colors around the dragged point as they are. Without "
             "it, the grid is one piece, and nearby colors come along."));

  gui->lock_scale =
    gimp_spin_scale_new (gtk_adjustment_new (1.0, 1.0, 6.0, 1.0, 1.0, 0.0),
                         _("Points which move"), 0);
  gtk_widget_set_sensitive (gui->lock_scale, FALSE);
  row_add (hbox, gui->lock_scale, TRUE,
           _("1 is only the dragged point, 2 are its neighbors, too"));

  /*  the size of the grid  */
  hbox = row_new (vbox);

  label = gtk_label_new (_("Grid:"));
  row_add (hbox, label, FALSE, NULL);

  gui->across_combo = size_combo_new (across_sizes, G_N_ELEMENTS (across_sizes));
  row_add (hbox, gui->across_combo, FALSE,
           _("How many hues or colors have a point of their own"));

  label = gtk_label_new ("×");
  row_add (hbox, label, FALSE, NULL);

  gui->up_combo = size_combo_new (up_sizes, G_N_ELEMENTS (up_sizes));
  row_add (hbox, gui->up_combo, FALSE,
           _("How many steps of saturation or brightness have a point"));

  gui->axis_combo = gimp_int_combo_box_new (_("Yellow - blue"),   240,
                                            _("Orange - sky"),    210,
                                            _("Red - cyan"),      180,
                                            _("Green - magenta"), 300,
                                            NULL);
  row_add (hbox, gui->axis_combo, TRUE,
           _("The two colors at the ends of the grid"));

  gui->model_combo = gimp_int_combo_box_new ("HSP", GIMP_COLOR_WARP_HSP,
                                             "HSY", GIMP_COLOR_WARP_HSY,
                                             "HSV", GIMP_COLOR_WARP_HSV,
                                             NULL);
  row_add (hbox, gui->model_combo, FALSE,
           _("Which brightness stays the same: as the eye sees it (HSP), as "
             "in video (HSY), or the largest channel (HSV)"));

  /*  the selected points  */
  gui->selection_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), gui->selection_box, FALSE, FALSE, 0);
  gtk_widget_set_visible (gui->selection_box, TRUE);

  hbox = row_new (gui->selection_box);

  gui->pin_toggle = gtk_toggle_button_new_with_label (_("Pin"));
  row_add (hbox, gui->pin_toggle, TRUE,
           _("Pinned points stay when others are dragged"));

  gui->ring_button = gtk_button_new_with_label ("");
  row_add (hbox, gui->ring_button, TRUE,
           _("Select all colors which are as saturated, or as bright"));

  gui->spoke_button = gtk_button_new_with_label ("");
  row_add (hbox, gui->spoke_button, TRUE,
           _("Select all points of the same color"));

  button = gtk_button_new_with_label (_("Put back"));
  row_add (hbox, button, TRUE,
           _("Put the selected points back where they were"));
  g_signal_connect (button, "clicked",
                    G_CALLBACK (warper_reset_clicked), gui);

  gui->lum       = gtk_adjustment_new (0.0, -100.0, 100.0, 1.0, 10.0, 0.0);
  gui->lum_scale = gimp_spin_scale_new (gui->lum, _("Brightness"), 0);
  gtk_box_pack_start (GTK_BOX (gui->selection_box), gui->lum_scale,
                      FALSE, FALSE, 0);
  gimp_help_set_help_data (gui->lum_scale,
                           _("Make the selected colors brighter or darker"),
                           NULL);

  warper_set_samples (gui, context);
  warper_update (gui->view, gui);

  g_signal_connect (view, "selection-changed",
                    G_CALLBACK (warper_update), gui);
  g_signal_connect (tone_button, "toggled",
                    G_CALLBACK (warper_tone_toggled), gui);
  g_signal_connect (gui->lock_toggle, "toggled",
                    G_CALLBACK (warper_lock_changed), gui);
  g_signal_connect (gui->lock_scale, "value-changed",
                    G_CALLBACK (warper_lock_changed), gui);
  g_signal_connect (gui->across_combo, "changed",
                    G_CALLBACK (warper_grid_changed), gui);
  g_signal_connect (gui->up_combo, "changed",
                    G_CALLBACK (warper_grid_changed), gui);
  g_signal_connect (gui->axis_combo, "changed",
                    G_CALLBACK (warper_grid_changed), gui);
  g_signal_connect (gui->model_combo, "changed",
                    G_CALLBACK (warper_grid_changed), gui);
  g_signal_connect (gui->pin_toggle, "toggled",
                    G_CALLBACK (warper_pin_toggled), gui);
  g_signal_connect (gui->ring_button, "clicked",
                    G_CALLBACK (warper_ring_clicked), gui);
  g_signal_connect (gui->spoke_button, "clicked",
                    G_CALLBACK (warper_spoke_clicked), gui);
  g_signal_connect (gui->lum, "value-changed",
                    G_CALLBACK (warper_lum_changed), gui);

  return vbox;
}
