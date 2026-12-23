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

/* gimplayouttransition.c — Panels slide in and out when the layout changes.
 *
 * exports: gimp_layout_transition_new(), gimp_layout_transition_run()
 * used_by: app/display/gimpimagewindow.c
 * rules:   Never move the real widgets step by step: every step would lay out
 *          all panels and draw the picture again, which stutters. Only two
 *          pictures of the window move, on top of the finished new layout.
 *          The change itself always happens, with or without the animation.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | easy mode | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpmath/gimpmath.h"

#include "display-types.h"

#include "gimplayouttransition.h"


#define DURATION     340  /*  milliseconds                                 */
#define SETTLE_STEPS 3    /*  redraws until the new layout is in its place  */


typedef struct
{
  GtkWidget             *content;
  GtkWidget             *area;

  cairo_surface_t       *before;
  cairo_surface_t       *after;
  GimpLayoutPlaces       places_before;
  GimpLayoutPlaces       places_after;

  GimpLayoutMeasureFunc  measure;
  GimpLayoutChangeFunc   settle;
  gpointer               data;

  gint                   steps;
  gint64                 start;
  gdouble                progress;
  guint                  tick_id;
} Transition;


/*  private functions  */

/*  Gives all widgets their size now, not with the next redraw  */
static void
transition_allocate (Transition *transition)
{
  GtkAllocation allocation;

  gtk_widget_get_preferred_size (transition->content, NULL, NULL);
  gtk_widget_get_allocation (transition->content, &allocation);
  gtk_widget_size_allocate (transition->content, &allocation);
}

static cairo_surface_t *
transition_take_picture (Transition *transition)
{
  GtkWidget       *content = transition->content;
  cairo_surface_t *surface;
  cairo_t         *cr;

  transition_allocate (transition);

  surface = gdk_window_create_similar_surface (gtk_widget_get_window (content),
                                               CAIRO_CONTENT_COLOR,
                                               gtk_widget_get_allocated_width (content),
                                               gtk_widget_get_allocated_height (content));
  cr = cairo_create (surface);
  gtk_widget_draw (content, cr);
  cairo_destroy (cr);

  return surface;
}

static void
transition_stop (Transition *transition)
{
  if (transition->tick_id)
    {
      gtk_widget_remove_tick_callback (transition->area, transition->tick_id);
      transition->tick_id = 0;
    }

  g_clear_pointer (&transition->before, cairo_surface_destroy);
  g_clear_pointer (&transition->after,  cairo_surface_destroy);

  gtk_widget_hide (transition->area);
}

static void
transition_free (Transition *transition)
{
  g_clear_pointer (&transition->before, cairo_surface_destroy);
  g_clear_pointer (&transition->after,  cairo_surface_destroy);

  g_free (transition);
}

/*  Paints a part of a picture, moved by @shift  */
static void
transition_paint (cairo_t         *cr,
                  cairo_surface_t *surface,
                  gint             x,
                  gint             y,
                  gint             width,
                  gint             height,
                  gdouble          shift,
                  gdouble          opacity)
{
  if (width <= 0 || height <= 0 || opacity <= 0.0)
    return;

  /*  whole pixels are faster, and stay sharp  */
  shift = RINT (shift);

  cairo_save (cr);
  cairo_rectangle (cr, x + shift, y, width, height);
  cairo_clip (cr);
  cairo_set_source_surface (cr, surface, shift, 0);

  if (opacity < 1.0)
    cairo_paint_with_alpha (cr, opacity);
  else
    cairo_paint (cr);

  cairo_restore (cr);
}

static gdouble
transition_between (gdouble before,
                    gdouble after,
                    gdouble progress)
{
  return before + (after - before) * progress;
}

/*  Paints the canvas of a picture so that its image is at another place  */
static void
transition_paint_image (cairo_t                *cr,
                        cairo_surface_t        *surface,
                        const GimpLayoutPlaces *places,
                        gdouble                 x,
                        gdouble                 y,
                        gdouble                 scale,
                        gdouble                 opacity)
{
  const GdkRectangle *canvas = &places->canvas;

  cairo_save (cr);

  if (fabs (scale / places->scale - 1.0) > 0.0005)
    {
      cairo_translate (cr, x, y);
      cairo_scale (cr, scale / places->scale, scale / places->scale);
      cairo_translate (cr, - places->x, - places->y);
    }
  else
    {
      cairo_translate (cr, RINT (x - places->x), RINT (y - places->y));
    }

  cairo_rectangle (cr, canvas->x, canvas->y, canvas->width, canvas->height);
  cairo_clip (cr);
  cairo_set_source_surface (cr, surface, 0, 0);
  /*  it moves, nobody sees the difference, and it is much faster  */
  cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_FAST);
  cairo_paint_with_alpha (cr, opacity);

  cairo_restore (cr);
}

static void
transition_draw_canvas (Transition *transition,
                        cairo_t    *cr)
{
  const GimpLayoutPlaces *before = &transition->places_before;
  const GimpLayoutPlaces *after  = &transition->places_after;
  gdouble                 p      = transition->progress;
  gdouble                 x, y, scale;
  gdouble                 x1, y1, x2, y2;

  if (before->scale <= 0.0 || after->scale <= 0.0)
    return;

  x     = transition_between (before->x,     after->x,     p);
  y     = transition_between (before->y,     after->y,     p);
  scale = transition_between (before->scale, after->scale, p);

  x1 = transition_between (before->canvas.x, after->canvas.x, p);
  y1 = transition_between (before->canvas.y, after->canvas.y, p);
  x2 = transition_between (before->canvas.x + before->canvas.width,
                           after->canvas.x  + after->canvas.width, p);
  y2 = transition_between (before->canvas.y + before->canvas.height,
                           after->canvas.y  + after->canvas.height, p);

  /*  no traces of the image where it was, and where it will be  */
  cairo_set_source_rgb (cr, 0.153, 0.153, 0.153);
  gdk_cairo_rectangle (cr, &before->canvas);
  cairo_fill (cr);
  gdk_cairo_rectangle (cr, &after->canvas);
  cairo_fill (cr);

  cairo_save (cr);
  cairo_rectangle (cr, RINT (x1), RINT (y1),
                   RINT (x2) - RINT (x1), RINT (y2) - RINT (y1));
  cairo_clip (cr);

  transition_paint_image (cr, transition->before, before, x, y, scale, 1.0);
  transition_paint_image (cr, transition->after,  after,  x, y, scale, p);

  cairo_restore (cr);
}

static gboolean
transition_draw (GtkWidget  *area,
                 cairo_t    *cr,
                 Transition *transition)
{
  const GimpLayoutPlaces *before = &transition->places_before;
  const GimpLayoutPlaces *after  = &transition->places_after;
  gint                    width  = gtk_widget_get_allocated_width (area);
  gint                    height = gtk_widget_get_allocated_height (area);
  gdouble                 p      = transition->progress;

  if (! transition->before)
    return FALSE;

  if (! transition->after)
    {
      cairo_set_source_surface (cr, transition->before, 0, 0);
      cairo_paint (cr);

      return TRUE;
    }

  /*  like the surroundings of the picture  */
  cairo_set_source_rgb (cr, 0.153, 0.153, 0.153);
  cairo_paint (cr);

  transition_paint (cr, transition->before,
                    before->left, before->top,
                    width - before->left - before->right, height - before->top,
                    0.0, 1.0);
  transition_paint (cr, transition->after,
                    after->left, after->top,
                    width - after->left - after->right, height - after->top,
                    0.0, p);

  transition_draw_canvas (transition, cr);

  /*  the old panels leave, the new ones come  */
  transition_paint (cr, transition->before,
                    0, before->top, before->left, height - before->top,
                    - before->left * p, 1.0);
  transition_paint (cr, transition->after,
                    0, after->top, after->left, height - after->top,
                    - after->left * (1.0 - p), 1.0);
  transition_paint (cr, transition->before,
                    width - before->right, before->top,
                    before->right, height - before->top,
                    before->right * p, 1.0);
  transition_paint (cr, transition->after,
                    width - after->right, after->top,
                    after->right, height - after->top,
                    after->right * (1.0 - p), 1.0);

  /*  the bar on top changes in its place  */
  transition_paint (cr, transition->before,
                    0, 0, width, before->top, 0.0, 1.0);
  transition_paint (cr, transition->after,
                    0, 0, width, after->top, 0.0, p);

  return TRUE;
}

static gboolean
transition_tick (GtkWidget     *area,
                 GdkFrameClock *clock,
                 gpointer       data)
{
  Transition *transition = data;
  gint64      now        = gdk_frame_clock_get_frame_time (clock);
  gdouble     t;

  if (! transition->after)
    {
      if (++transition->steps < SETTLE_STEPS)
        return G_SOURCE_CONTINUE;

      transition->settle (transition->data);
      transition->after = transition_take_picture (transition);
      transition->measure (&transition->places_after, transition->data);
      transition->start = 0;

      return G_SOURCE_CONTINUE;
    }

  /*  start counting after the picture was taken, that takes a moment  */
  if (! transition->start)
    transition->start = now;

  t = (now - transition->start) / (DURATION * 1000.0);

  if (t >= 1.0)
    {
      transition->tick_id = 0;
      transition_stop (transition);

      return G_SOURCE_REMOVE;
    }

  /*  fast at first, then softly to the end  */
  transition->progress = 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);
  gtk_widget_queue_draw (area);

  return G_SOURCE_CONTINUE;
}


/*  public functions  */

GtkWidget *
gimp_layout_transition_new (GtkWidget *content)
{
  GtkWidget  *overlay;
  Transition *transition;

  g_return_val_if_fail (GTK_IS_WIDGET (content), NULL);

  overlay    = gtk_overlay_new ();
  transition = g_new0 (Transition, 1);

  gtk_container_add (GTK_CONTAINER (overlay), content);

  transition->content = content;
  transition->area    = gtk_drawing_area_new ();
  gtk_overlay_add_overlay (GTK_OVERLAY (overlay), transition->area);

  g_signal_connect (transition->area, "draw",
                    G_CALLBACK (transition_draw),
                    transition);
  g_object_set_data_full (G_OBJECT (overlay), "gimp-layout-transition",
                          transition, (GDestroyNotify) transition_free);

  return overlay;
}

/**
 * gimp_layout_transition_run:
 * @transition: what gimp_layout_transition_new() returned
 * @measure:    tells how much space the panels take
 * @change:     changes the layout, at once
 * @settle:     called when all widgets have their new size
 * @data:       for all functions
 *
 * Calls @change, and lets it look like the panels slide.
 **/
void
gimp_layout_transition_run (GtkWidget             *widget,
                            GimpLayoutMeasureFunc  measure,
                            GimpLayoutChangeFunc   change,
                            GimpLayoutChangeFunc   settle,
                            gpointer               data)
{
  Transition *transition;
  gboolean    animate = TRUE;

  g_return_if_fail (GTK_IS_OVERLAY (widget));
  g_return_if_fail (measure != NULL && change != NULL && settle != NULL);

  transition = g_object_get_data (G_OBJECT (widget), "gimp-layout-transition");

  /*  clicked again at once, finish the last change first  */
  if (transition->before && ! transition->after)
    {
      transition_allocate (transition);
      transition->settle (transition->data);
    }

  transition_stop (transition);

  g_object_get (gtk_widget_get_settings (widget),
                "gtk-enable-animations", &animate,
                NULL);

  if (! animate || ! gtk_widget_get_mapped (transition->content))
    {
      change (data);
      transition_allocate (transition);
      settle (data);
      return;
    }

  transition->measure  = measure;
  transition->settle   = settle;
  transition->data     = data;
  transition->before   = transition_take_picture (transition);
  measure (&transition->places_before, data);
  transition->steps    = 0;
  transition->progress = 0.0;

  gtk_widget_show (transition->area);
  transition->tick_id = gtk_widget_add_tick_callback (transition->area,
                                                      transition_tick,
                                                      transition, NULL);

  change (data);
}
