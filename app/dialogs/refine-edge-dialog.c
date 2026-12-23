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
 *          app/core/gimpmaskedges.c → gimp_mask_edges_adjust
 *          app/core/gimpsheer.cc → gimp_sheer_refine_mask
 * rules:   nothing changes before OK: not the selection, not the preferences
 *          the preview runs on the main thread, as it needs GEGL operations. It
 *          has to stay small, and wait until the slider rests
 *          never hold a reference to the image: it would not close
 *          only hide the mask on the image if it is still the one from here
 *          while the brush is on, the tool must not see the pointer, but moving
 *          and zooming the image has to work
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
#include "core/gimpmaskedges.h"
#include "core/gimpmatte.h"
#include "core/gimppickable.h"
#include "core/gimpsegmentation.h"
#include "core/gimpsheer.h"

#include "widgets/gimphelp-ids.h"

#include "display/gimpcanvasarc.h"
#include "display/gimpcanvasitem.h"
#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimpdisplayshell-cursor.h"
#include "display/gimpdisplayshell-items.h"
#include "display/gimpdisplayshell-transform.h"

#include "refine-edge-dialog.h"

#include "gimp-intl.h"


#define PREVIEW_SIZE  800  /* pixels, takes less than half a second  */
#define PREVIEW_DELAY 150  /* ms                                     */
#define PAINT_DELAY   40   /* ms, for all but the search for hair    */
#define FEATHER       0.15 /* of the size of the brush               */


typedef struct
{
  GimpImage     *image;      /*  no reference, or "disconnect" never comes  */
  GimpDisplay   *display;    /*  weak  */

  GtkAdjustment *radius;
  GtkAdjustment *smooth;
  GtkAdjustment *feather;
  GtkAdjustment *contrast;   /*  percent  */
  GtkAdjustment *shift;
  GtkWidget     *toggle;
  guint          preview_id;

  GeglBuffer    *colors;     /*  small copies, NULL when they are outdated  */
  GeglBuffer    *selected;
  gdouble        scale;
  gint           x;
  gint           y;
  gint           width;      /*  of the original  */
  gint           height;

  GeglBuffer    *refined;    /*  the small result of the search for hair    */
  GeglBuffer    *adjusted;   /*  the same, with smooth, feather and so on   */
  GeglBuffer    *shown;

  /*  the brush for see-through cloth  */
  GtkWidget     *brush;
  GtkAdjustment *brush_size;
  GtkWidget     *clear;
  GtkWidget     *notice;
  GeglBuffer    *painted;    /*  in the image, NULL if there is nothing     */
  GtkWidget     *canvas;     /*  weak, only while the brush is on           */
  GimpCanvasItem *outline;
  gboolean       painting;
  gboolean       erasing;
  gdouble        last_x;
  gdouble        last_y;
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

/*  What is painted, with the extent of @colors, which start at @x, @y  */
static GeglBuffer *
refine_edge_get_painted (GeglBuffer *painted,
                         GeglBuffer *colors,
                         gint        x,
                         gint        y)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (colors);
  GeglBuffer          *result;
  GeglRectangle        area   = *extent;

  area.x += x;
  area.y += y;

  result = gegl_buffer_new (extent, babl_format ("Y u8"));
  gegl_buffer_copy (painted, &area, GEGL_ABYSS_NONE, result, extent);

  return result;
}

static void
refine_edge_apply (GimpImage           *image,
                   gint                 radius,
                   const GimpMaskEdges *edges,
                   GeglBuffer          *painted,
                   gint                 feather)
{
  GimpChannel *selection = gimp_image_get_mask (image);
  GeglBuffer  *selected  = gimp_drawable_get_buffer (GIMP_DRAWABLE (selection));
  GeglBuffer  *colors;
  GeglBuffer  *mask;
  GeglBuffer  *refined;
  GeglBuffer  *result;
  GeglBuffer  *cleaned    = NULL;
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

  refined = gimp_segmentation_refine_edges (colors, mask, radius);
  result  = gimp_mask_edges_adjust (refined, edges, 1.0);

  if (painted)
    {
      GeglBuffer *zone  = refine_edge_get_painted (painted, colors, x, y);
      GeglBuffer *sheer = gimp_sheer_refine_mask (colors, refined, result,
                                                  zone, feather, &cleaned);

      if (sheer)
        {
          g_object_unref (result);
          result = sheer;
        }

      g_object_unref (zone);
    }

  gimp_channel_select_buffer (selection, C_("undo-type", "Refine Edge"),
                              result, x, y,
                              GIMP_CHANNEL_OP_REPLACE,
                              FALSE, 0.0, 0.0);

  gimp_matte_remember (selection, gimp_mask_edges_keep_place (edges),
                       cleaned, x, y);

  gimp_unset_busy (image->gimp);

  g_clear_object (&cleaned);
  g_object_unref (result);
  g_object_unref (refined);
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

static gint
refine_edge_get_feather (RefineEdge *refine,
                         gdouble     scale)
{
  return ROUND (gtk_adjustment_get_value (refine->brush_size) * FEATHER * scale);
}

static void
refine_edge_get_edges (RefineEdge    *refine,
                       GimpMaskEdges *edges)
{
  edges->smooth   = gtk_adjustment_get_value (refine->smooth);
  edges->feather  = gtk_adjustment_get_value (refine->feather);
  edges->contrast = gtk_adjustment_get_value (refine->contrast) / 100.0;
  edges->shift    = gtk_adjustment_get_value (refine->shift);
}

static void
refine_edge_forget_refined (RefineEdge *refine)
{
  g_clear_object (&refine->refined);
  g_clear_object (&refine->adjusted);
}

static void
refine_edge_forget_colors (RefineEdge *refine)
{
  g_clear_object (&refine->colors);
  refine_edge_forget_refined (refine);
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

  /*  takes most of the time, and painting does not change it  */
  if (! refine->refined)
    {
      radius = ROUND (gtk_adjustment_get_value (refine->radius) * refine->scale);
      refine->refined = gimp_segmentation_refine_edges (refine->colors,
                                                        refine->selected,
                                                        MAX (radius, 1));
    }

  if (! refine->adjusted)
    {
      GimpMaskEdges edges;

      refine_edge_get_edges (refine, &edges);
      refine->adjusted = gimp_mask_edges_adjust (refine->refined, &edges,
                                                 refine->scale);
    }

  result = g_object_ref (refine->adjusted);

  if (refine->painted)
    {
      GeglBuffer *zone;
      GeglBuffer *sheer;

      zone  = refine_edge_reduce (refine, refine->painted,
                                  refine->x, refine->y, babl_format ("Y u8"));
      sheer = gimp_sheer_refine_mask (refine->colors, refine->refined, result,
                                      zone,
                                      refine_edge_get_feather (refine,
                                                               refine->scale),
                                      NULL);

      gtk_widget_set_visible (refine->notice, sheer == NULL);

      if (sheer)
        {
          g_object_unref (result);
          result = sheer;
        }

      g_object_unref (zone);
    }
  else
    {
      gtk_widget_set_visible (refine->notice, FALSE);
    }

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
refine_edge_radius_changed (RefineEdge *refine)
{
  refine_edge_forget_refined (refine);
  refine_edge_queue_preview (refine);
}

/*  Is quick, so that the image follows while the slider moves  */
static void
refine_edge_edges_changed (RefineEdge *refine)
{
  g_clear_object (&refine->adjusted);

  if (! refine->preview_id)
    refine->preview_id = g_timeout_add (PAINT_DELAY, refine_edge_preview, refine);
}

static void
refine_edge_image_changed (GimpImage     *image,
                           GimpDirtyMask  dirty_mask,
                           RefineEdge    *refine)
{
  if (dirty_mask & ~GIMP_DIRTY_SELECTION)
    {
      refine_edge_forget_colors (refine);
      refine_edge_queue_preview (refine);
    }
}

static void
refine_edge_layers_changed (GimpImage  *image,
                            RefineEdge *refine)
{
  refine_edge_forget_colors (refine);
  refine_edge_queue_preview (refine);
}

static void
refine_edge_selection_changed (GimpImage  *image,
                               RefineEdge *refine)
{
  g_clear_object (&refine->selected);
  refine_edge_forget_refined (refine);
  refine_edge_queue_preview (refine);
}


/*  the brush  */

static void
refine_edge_hide_outline (RefineEdge *refine)
{
  if (refine->outline)
    {
      if (refine->display)
        gimp_display_shell_remove_tool_item (gimp_display_get_shell (refine->display),
                                             refine->outline);

      g_clear_object (&refine->outline);
    }
}

static void
refine_edge_show_outline (RefineEdge *refine,
                          gdouble     x,
                          gdouble     y)
{
  gdouble radius = gtk_adjustment_get_value (refine->brush_size) / 2.0;

  if (refine->outline)
    {
      gimp_canvas_item_begin_change (refine->outline);
      gimp_canvas_arc_set (refine->outline, x, y, radius, radius,
                           0.0, 2.0 * G_PI);
      gimp_canvas_item_end_change (refine->outline);
    }
  else
    {
      GimpDisplayShell *shell = gimp_display_get_shell (refine->display);

      refine->outline = gimp_canvas_arc_new (shell, x, y, radius, radius,
                                             0.0, 2.0 * G_PI, FALSE);
      gimp_display_shell_add_tool_item (shell, refine->outline);
    }
}

/*  Draws a line with round ends from the last position  */
static void
refine_edge_paint (RefineEdge *refine,
                   gdouble     x,
                   gdouble     y)
{
  const gdouble  radius = MAX (0.5, gtk_adjustment_get_value (refine->brush_size) / 2.0);
  const gdouble  dx     = x - refine->last_x;
  const gdouble  dy     = y - refine->last_y;
  const gdouble  length = dx * dx + dy * dy;
  GeglRectangle  area;
  guint8        *pixels;

  if (! refine->painted)
    {
      if (refine->erasing)
        return;

      refine->painted =
        gegl_buffer_new (GEGL_RECTANGLE (0, 0,
                                         gimp_image_get_width  (refine->image),
                                         gimp_image_get_height (refine->image)),
                         babl_format ("Y u8"));
    }

  area.x      = floor (MIN (x, refine->last_x) - radius) - 1;
  area.y      = floor (MIN (y, refine->last_y) - radius) - 1;
  area.width  = ceil (MAX (x, refine->last_x) + radius) + 1 - area.x;
  area.height = ceil (MAX (y, refine->last_y) + radius) + 1 - area.y;

  if (gegl_rectangle_intersect (&area, &area,
                                gegl_buffer_get_extent (refine->painted)))
    {
      pixels = g_malloc ((gsize) area.width * area.height);
      gegl_buffer_get (refine->painted, &area, 1.0, babl_format ("Y u8"),
                       pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint py = 0; py < area.height; py++)
        for (gint px = 0; px < area.width; px++)
          {
            const gdouble cx = area.x + px + 0.5 - refine->last_x;
            const gdouble cy = area.y + py + 0.5 - refine->last_y;
            const gdouble t  = (length > 0.0 ?
                                CLAMP ((cx * dx + cy * dy) / length, 0.0, 1.0) :
                                0.0);

            if (hypot (cx - t * dx, cy - t * dy) <= radius)
              pixels[(gsize) py * area.width + px] = refine->erasing ? 0 : 255;
          }

      gegl_buffer_set (refine->painted, &area, 0, babl_format ("Y u8"),
                       pixels, GEGL_AUTO_ROWSTRIDE);
      g_free (pixels);
    }

  refine->last_x = x;
  refine->last_y = y;

  gtk_widget_set_sensitive (refine->clear, TRUE);

  /*  goes on while the pointer moves, unlike with the slider  */
  if (! refine->preview_id)
    refine->preview_id = g_timeout_add (PAINT_DELAY, refine_edge_preview, refine);
}

/*  Comes before the canvas gives the events to the tool. TRUE hides them  */
static gboolean
refine_edge_canvas_event (GtkWidget  *canvas,
                          GdkEvent   *event,
                          RefineEdge *refine)
{
  GimpDisplayShell *shell;
  GdkModifierType   state = 0;
  gdouble           x;
  gdouble           y;

  if (! refine->display ||
      gimp_display_get_image (refine->display) != refine->image)
    return FALSE;

  shell = gimp_display_get_shell (refine->display);

  /*  the image is being moved  */
  if (! refine->painting &&
      (shell->space_release_pending ||
       shell->mod_action != GIMP_MODIFIER_ACTION_NONE))
    {
      refine_edge_hide_outline (refine);
      return FALSE;
    }

  /*  from something on top of the canvas  */
  if (event->any.window != gtk_widget_get_window (canvas))
    return FALSE;

  if (gdk_event_get_coords (event, &x, &y))
    gimp_display_shell_untransform_xy_f (shell, x, y, &x, &y);

  gdk_event_get_state (event, &state);

  switch (event->type)
    {
    case GDK_BUTTON_PRESS:
      if (event->button.button != 1)
        return FALSE;

      gtk_widget_grab_focus (canvas);

      refine->painting = TRUE;
      refine->erasing  = (state & GDK_CONTROL_MASK) != 0;
      refine->last_x   = x;
      refine->last_y   = y;
      refine_edge_paint (refine, x, y);
      return TRUE;

    case GDK_2BUTTON_PRESS:
    case GDK_3BUTTON_PRESS:
      return event->button.button == 1;

    case GDK_MOTION_NOTIFY:
      refine_edge_show_outline (refine, x, y);

      /*  the release was not seen  */
      if (! (state & GDK_BUTTON1_MASK))
        refine->painting = FALSE;

      if (refine->painting)
        refine_edge_paint (refine, x, y);

      /*  tells that the next motion is wanted  */
      gdk_event_request_motions (&event->motion);

      return ! (state & (GDK_BUTTON2_MASK | GDK_BUTTON3_MASK));

    case GDK_BUTTON_RELEASE:
      if (event->button.button != 1 || ! refine->painting)
        return FALSE;

      refine->painting = FALSE;
      return TRUE;

    case GDK_ENTER_NOTIFY:
      return TRUE;

    case GDK_LEAVE_NOTIFY:
      if (! refine->painting)
        refine_edge_hide_outline (refine);
      return FALSE;

    default:
      return FALSE;
    }
}

static void
refine_edge_stop_brush (RefineEdge *refine)
{
  refine_edge_hide_outline (refine);
  refine->painting = FALSE;

  if (refine->canvas)
    {
      g_signal_handlers_disconnect_by_func (refine->canvas,
                                            refine_edge_canvas_event, refine);
      g_clear_weak_pointer (&refine->canvas);

      if (refine->display)
        gimp_display_shell_unset_override_cursor (gimp_display_get_shell (refine->display));
    }
}

static void
refine_edge_brush_toggled (GtkWidget  *button,
                           RefineEdge *refine)
{
  refine_edge_stop_brush (refine);

  if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (button)) &&
      refine->display)
    {
      GimpDisplayShell *shell = gimp_display_get_shell (refine->display);

      g_set_weak_pointer (&refine->canvas, shell->canvas);
      g_signal_connect (shell->canvas, "event",
                        G_CALLBACK (refine_edge_canvas_event), refine);

      gimp_display_shell_set_override_cursor (shell,
                                              (GimpCursorType) GDK_CROSSHAIR);
    }
}

static void
refine_edge_clear (GtkWidget  *button,
                   RefineEdge *refine)
{
  g_clear_object (&refine->painted);
  gtk_widget_set_sensitive (refine->clear, FALSE);
  refine_edge_queue_preview (refine);
}


/*  the dialog  */

static void
refine_edge_stop (RefineEdge *refine)
{
  g_clear_handle_id (&refine->preview_id, g_source_remove);

  g_signal_handlers_disconnect_by_data (refine->image, refine);

  refine_edge_stop_brush (refine);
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
  refine_edge_forget_refined (refine);
  g_clear_object (&refine->painted);

  g_free (refine);
}

static void
refine_edge_response (GtkWidget  *dialog,
                      gint        response_id,
                      RefineEdge *refine)
{
  if (response_id == GTK_RESPONSE_OK)
    {
      gdouble       radius = ROUND (gtk_adjustment_get_value (refine->radius));
      GimpMaskEdges edges;

      refine_edge_get_edges (refine, &edges);

      gtk_widget_set_visible (dialog, FALSE);
      refine_edge_stop (refine);

      g_object_set (refine->image->gimp->config,
                    "selection-refine-radius", radius,
                    NULL);

      if (! gimp_channel_is_empty (gimp_image_get_mask (refine->image)))
        refine_edge_apply (refine->image, radius, &edges, refine->painted,
                           refine_edge_get_feather (refine, 1.0));
    }

  gtk_widget_destroy (dialog);
}

/*  They start at zero, which changes nothing  */
static GtkAdjustment *
refine_edge_add_slider (RefineEdge  *refine,
                        GtkWidget   *box,
                        const gchar *label,
                        const gchar *help,
                        gdouble      lower,
                        gdouble      upper,
                        gint         digits,
                        gdouble      gamma)
{
  GtkAdjustment *adjustment;
  GtkWidget     *scale;

  adjustment = gtk_adjustment_new (0.0, lower, upper,
                                   digits ? 0.5 : 1.0, 5.0, 0.0);

  scale = gimp_spin_scale_new (adjustment, label, digits);
  gimp_spin_scale_set_gamma (GIMP_SPIN_SCALE (scale), gamma);
  gimp_help_set_help_data (scale, help, NULL);
  gtk_box_pack_start (GTK_BOX (box), scale, FALSE, FALSE, 0);
  gtk_widget_set_visible (scale, TRUE);

  g_signal_connect_swapped (adjustment, "value-changed",
                            G_CALLBACK (refine_edge_edges_changed), refine);

  return adjustment;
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
  GtkWidget        *box;
  GtkWidget        *label;
  gint              size;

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

  /*  the outline  */
  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_box_pack_start (GTK_BOX (vbox), box, FALSE, FALSE, 0);
  gtk_widget_set_visible (box, TRUE);

  refine->smooth =
    refine_edge_add_slider (refine, box, _("Smooth (px)"),
                            _("Round bumps and jagged edges. High values "
                              "remove fine hair as well."),
                            0.0, 100.0, 1, 2.0);
  refine->feather =
    refine_edge_add_slider (refine, box, _("Feather (px)"),
                            _("Make the edge soft"),
                            0.0, 250.0, 1, 2.0);
  refine->contrast =
    refine_edge_add_slider (refine, box, _("Contrast (%)"),
                            _("Make soft edges harder"),
                            0.0, 100.0, 0, 1.0);
  refine->shift =
    refine_edge_add_slider (refine, box, _("Shift edge (px)"),
                            _("Move the edge inwards or outwards. One pixel "
                              "inwards often removes a rest of the old "
                              "background."),
                            -50.0, 50.0, 1, 1.0);

  /*  see-through cloth  */
  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), box, FALSE, FALSE, 0);
  gtk_widget_set_visible (box, TRUE);

  refine->brush = gtk_toggle_button_new_with_mnemonic (_("Paint Over _See-Through Cloth"));
  gimp_help_set_help_data (refine->brush,
                           _("Paint over a veil, lace or thin sleeve on the "
                             "image, and a little beyond its edges. It becomes "
                             "as see-through as it is. This needs a plain "
                             "background. Hold Ctrl to erase."),
                           NULL);
  gtk_box_pack_start (GTK_BOX (box), refine->brush, TRUE, TRUE, 0);
  gtk_widget_set_visible (refine->brush, TRUE);

  refine->clear = gtk_button_new_with_mnemonic (_("C_lear"));
  gimp_help_set_help_data (refine->clear,
                           _("Forget everything that was painted"), NULL);
  gtk_widget_set_sensitive (refine->clear, FALSE);
  gtk_box_pack_start (GTK_BOX (box), refine->clear, FALSE, FALSE, 0);
  gtk_widget_set_visible (refine->clear, TRUE);

  size = MAX (gimp_image_get_width  (refine->image),
              gimp_image_get_height (refine->image));

  refine->brush_size = gtk_adjustment_new (CLAMP (size / 30, 5, 1000),
                                           1.0, 1000.0, 1.0, 10.0, 0.0);

  scale = gimp_spin_scale_new (refine->brush_size, _("Brush size"), 0);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
  gtk_widget_set_visible (scale, TRUE);
  g_object_bind_property (refine->brush, "active",
                          scale,         "sensitive",
                          G_BINDING_SYNC_CREATE);

  label = gtk_label_new (_("No background was found next to what you painted. "
                           "Some of it has to be visible and not selected."));
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 40);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
  refine->notice = label;

  g_signal_connect (refine->brush, "toggled",
                    G_CALLBACK (refine_edge_brush_toggled), refine);
  g_signal_connect (refine->clear, "clicked",
                    G_CALLBACK (refine_edge_clear), refine);

  refine->toggle = gtk_check_button_new_with_mnemonic (_("_Preview"));
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (refine->toggle), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), refine->toggle, FALSE, FALSE, 0);
  gtk_widget_set_visible (refine->toggle, TRUE);

  g_signal_connect_swapped (refine->radius, "value-changed",
                            G_CALLBACK (refine_edge_radius_changed), refine);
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
