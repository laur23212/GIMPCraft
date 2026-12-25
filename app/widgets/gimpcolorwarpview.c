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

/* gimpcolorwarpview.c — The grid of the color warper, to look at and to drag.
 *
 * exports: see gimpcolorwarpview.h
 * used_by: app/propgui/gimppropgui-color-warper.c
 * rules:   the text property is the only state which counts, "warp" follows it
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | color-warper | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "widgets-types.h"

#include "operations/gimpcolorwarp.h"

#include "gimpcolorwarpview.h"
#include "gimpwidgets-utils.h"



#define GROUND_SIZE 128
#define WEB_REACH   0.92  /*  the outer ring, of half the width  */
#define TONE_MARGIN 7.0   /*  the tone grid has points at its edge  */
#define DRAG_START  2.0   /*  pixels before a press is a drag    */


enum
{
  SELECTION_CHANGED,
  LAST_SIGNAL
};


struct _GimpColorWarpView
{
  GtkDrawingArea     parent_instance;

  GObject           *config;
  gchar             *property_name;

  GimpColorWarp      warp;
  gboolean           tone;
  gint               lock;

  gboolean           selected[GIMP_COLOR_WARP_MAX_NODES];
  gint               lead;

  gdouble           *samples;
  gint               n_samples;

  cairo_surface_t   *ground;
  cairo_surface_t   *cloud;

  /*  the drag  */
  gboolean           pressed;
  gboolean           dragging;
  gdouble            press_x;
  gdouble            press_y;
  GimpColorWarpGrid  start;
  gdouble            weights[GIMP_COLOR_WARP_MAX_NODES];
};


static void     gimp_color_warp_view_finalize       (GObject           *object);
static gboolean gimp_color_warp_view_draw           (GtkWidget         *widget,
                                                     cairo_t           *cr);
static void     gimp_color_warp_view_size_allocate  (GtkWidget         *widget,
                                                     GtkAllocation     *allocation);
static gboolean gimp_color_warp_view_button_press   (GtkWidget         *widget,
                                                     GdkEventButton    *event);
static gboolean gimp_color_warp_view_button_release (GtkWidget         *widget,
                                                     GdkEventButton    *event);
static gboolean gimp_color_warp_view_motion_notify  (GtkWidget         *widget,
                                                     GdkEventMotion    *event);
static gboolean gimp_color_warp_view_key_press      (GtkWidget         *widget,
                                                     GdkEventKey       *event);

static void     gimp_color_warp_view_config_notify  (GObject           *config,
                                                     GParamSpec        *pspec,
                                                     GimpColorWarpView *view);


G_DEFINE_TYPE (GimpColorWarpView, gimp_color_warp_view, GTK_TYPE_DRAWING_AREA)

#define parent_class gimp_color_warp_view_parent_class

static guint view_signals[LAST_SIGNAL] = { 0 };


static void
gimp_color_warp_view_class_init (GimpColorWarpViewClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  view_signals[SELECTION_CHANGED] =
    g_signal_new ("selection-changed",
                  G_TYPE_FROM_CLASS (klass),
                  G_SIGNAL_RUN_FIRST,
                  0, NULL, NULL, NULL,
                  G_TYPE_NONE, 0);

  object_class->finalize             = gimp_color_warp_view_finalize;

  widget_class->draw                 = gimp_color_warp_view_draw;
  widget_class->size_allocate        = gimp_color_warp_view_size_allocate;
  widget_class->button_press_event   = gimp_color_warp_view_button_press;
  widget_class->button_release_event = gimp_color_warp_view_button_release;
  widget_class->motion_notify_event  = gimp_color_warp_view_motion_notify;
  widget_class->key_press_event      = gimp_color_warp_view_key_press;
}

static void
gimp_color_warp_view_init (GimpColorWarpView *view)
{
  GtkWidget *widget = GTK_WIDGET (view);

  view->lead = -1;
  gimp_color_warp_init (&view->warp);

  gtk_widget_set_can_focus (widget, TRUE);
  gtk_widget_add_events (widget,
                         GDK_BUTTON_PRESS_MASK   |
                         GDK_BUTTON_RELEASE_MASK |
                         GDK_BUTTON_MOTION_MASK  |
                         GDK_KEY_PRESS_MASK);
}

static void
gimp_color_warp_view_finalize (GObject *object)
{
  GimpColorWarpView *view = GIMP_COLOR_WARP_VIEW (object);

  g_clear_object (&view->config);
  g_clear_pointer (&view->property_name, g_free);
  g_clear_pointer (&view->samples, g_free);
  g_clear_pointer (&view->ground, cairo_surface_destroy);
  g_clear_pointer (&view->cloud, cairo_surface_destroy);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}


/*  places  */

static GimpColorWarpGrid *
view_grid (GimpColorWarpView *view)
{
  return view->tone ? &view->warp.tone : &view->warp.web;
}

static void
view_get_size (GimpColorWarpView *view,
               gdouble           *width,
               gdouble           *height)
{
  *width  = MAX (1, gtk_widget_get_allocated_width  (GTK_WIDGET (view)));
  *height = MAX (1, gtk_widget_get_allocated_height (GTK_WIDGET (view)));
}

/*  a distance on the screen as a distance on the grid  */
static GimpColorWarpPoint
view_to_grid (GimpColorWarpView *view,
              gdouble            dx,
              gdouble            dy)
{
  GimpColorWarpPoint p;
  gdouble            width, height;

  view_get_size (view, &width, &height);

  if (view->tone)
    {
      p.x =  dx / MAX (1.0, width  - 2.0 * TONE_MARGIN);
      p.y = -dy / MAX (1.0, height - 2.0 * TONE_MARGIN);

      return p;
    }

  p.x =  dx / (MIN (width, height) / 2.0 * WEB_REACH);
  p.y = -dy / (MIN (width, height) / 2.0 * WEB_REACH);

  return gimp_color_warp_view_to_web (p);
}

static GimpColorWarpPoint
grid_to_view (GimpColorWarpView  *view,
              GimpColorWarpPoint  p)
{
  gdouble width, height;

  view_get_size (view, &width, &height);

  if (view->tone)
    {
      p.x = TONE_MARGIN + p.x         * (width  - 2.0 * TONE_MARGIN);
      p.y = TONE_MARGIN + (1.0 - p.y) * (height - 2.0 * TONE_MARGIN);
    }
  else
    {
      p = gimp_color_warp_web_to_view (p);

      p.x = width  / 2.0 + p.x * MIN (width, height) / 2.0 * WEB_REACH;
      p.y = height / 2.0 - p.y * MIN (width, height) / 2.0 * WEB_REACH;
    }

  return p;
}

static gint
view_nearest (GimpColorWarpView *view,
              gdouble            x,
              gdouble            y)
{
  GimpColorWarpPoint at;
  gdouble            width, height;

  view_get_size (view, &width, &height);

  if (view->tone)
    at = view_to_grid (view, x - TONE_MARGIN, y - (height - TONE_MARGIN));
  else
    at = view_to_grid (view, x - width / 2.0, y - height / 2.0);

  return gimp_color_warp_nearest (view_grid (view), at);
}


/*  changes  */

static void
view_selection_changed (GimpColorWarpView *view)
{
  gtk_widget_queue_draw (GTK_WIDGET (view));
  g_signal_emit (view, view_signals[SELECTION_CHANGED], 0);
}

static void
view_select_none (GimpColorWarpView *view)
{
  memset (view->selected, 0, sizeof (view->selected));
  view->lead = -1;
}

static void
view_publish (GimpColorWarpView *view)
{
  gchar *text = gimp_color_warp_format (&view->warp);

  g_object_set (view->config, view->property_name, text, NULL);
  g_free (text);

  view_selection_changed (view);
}

static void
gimp_color_warp_view_config_notify (GObject           *config,
                                    GParamSpec        *pspec,
                                    GimpColorWarpView *view)
{
  const GimpColorWarpGrid *grid = view_grid (view);
  gint                     across = grid->across;
  gint                     up     = grid->up;
  gchar                   *text;

  g_clear_pointer (&view->cloud, cairo_surface_destroy);

  /*  The text keeps four digits. While dragging, "warp" is more exact.  */
  if (! view->dragging)
    {
      gdouble axis = view->warp.tone.axis;

      g_object_get (config, view->property_name, &text, NULL);
      gimp_color_warp_parse (text, &view->warp);
      g_free (text);

      if (grid->across != across || grid->up != up)
        view_select_none (view);

      if (view->warp.tone.axis != axis)
        g_clear_pointer (&view->ground, cairo_surface_destroy);
    }

  view_selection_changed (view);
}

static void
view_take (GimpColorWarpView *view,
           gint               node,
           gboolean           more)
{
  if (more)
    {
      view->selected[node] = ! view->selected[node];

      if (view->selected[node])
        {
          view->lead = node;
        }
      else if (view->lead == node)
        {
          gint k;

          view->lead = -1;

          for (k = 0; k < view_grid (view)->n_nodes; k++)
            if (view->selected[k])
              view->lead = k;
        }
    }
  else
    {
      /*  a drag of one of several selected points moves all of them  */
      if (! view->selected[node])
        view_select_none (view);

      view->selected[node] = TRUE;
      view->lead           = node;
    }

  view_selection_changed (view);
}

static void
view_drag_start (GimpColorWarpView *view)
{
  view->start = *view_grid (view);

  gimp_color_warp_weights (&view->start, view->selected, view->lock,
                           view->weights);
}

static void
view_drag (GimpColorWarpView *view,
           gdouble            dx,
           gdouble            dy)
{
  GimpColorWarpPoint d = view_to_grid (view, dx, dy);

  view->dragging = TRUE;

  gimp_color_warp_drag (view_grid (view), &view->start, view->weights, d.x, d.y);
  view_publish (view);
}

static void
view_drag_end (GimpColorWarpView *view)
{
  view->pressed  = FALSE;
  view->dragging = FALSE;
}


/*  drawing  */

static cairo_surface_t *
view_create_ground (GimpColorWarpView *view)
{
  cairo_surface_t *surface;
  guchar          *data;
  gint             stride;
  gint             x, y;

  surface = cairo_image_surface_create (CAIRO_FORMAT_RGB24,
                                        GROUND_SIZE, GROUND_SIZE);
  cairo_surface_flush (surface);
  data   = cairo_image_surface_get_data (surface);
  stride = cairo_image_surface_get_stride (surface);

  for (y = 0; y < GROUND_SIZE; y++)
    {
      guint32 *line = (guint32 *) (data + y * stride);

      for (x = 0; x < GROUND_SIZE; x++)
        {
          gdouble          fx = (x + 0.5) / GROUND_SIZE * 2.0 - 1.0;
          gdouble          fy = 1.0 - (y + 0.5) / GROUND_SIZE * 2.0;
          gdouble          rgb[3];
          GimpColorWarpHsb hsb;

          if (view->tone)
            {
              hsb.hue    = (view->warp.tone.axis + (fx < 0.0 ? 180.0 : 0.0)) / 360.0;
              hsb.sat    = fabs (fx) * 0.55;
              hsb.bright = 0.08 + 0.19 * (fy + 1.0);
            }
          else
            {
              GimpColorWarpPoint p = { fx / WEB_REACH, fy / WEB_REACH };
              gdouble            r;

              p = gimp_color_warp_view_to_web (p);
              r = MIN (hypot (p.x, p.y), 1.0);

              hsb.hue    = atan2 (p.y, p.x) / (2.0 * G_PI);
              hsb.sat    = 0.35 + 0.6  * r;
              hsb.bright = 0.08 + 0.42 * r;
            }

          gimp_color_warp_from_hsb (&hsb, GIMP_COLOR_WARP_HSV, rgb);

          line[x] = ((guint32) (rgb[0] * 255.0) << 16 |
                     (guint32) (rgb[1] * 255.0) << 8  |
                     (guint32) (rgb[2] * 255.0));
        }
    }

  cairo_surface_mark_dirty (surface);

  return surface;
}

/*  the colors of the image, where they are now  */
static cairo_surface_t *
view_create_cloud (GimpColorWarpView *view)
{
  GimpColorWarper *warper = gimp_color_warper_new (&view->warp);
  cairo_surface_t *surface;
  guchar          *data;
  gint             stride;
  gint             width  = gtk_widget_get_allocated_width  (GTK_WIDGET (view));
  gint             height = gtk_widget_get_allocated_height (GTK_WIDGET (view));
  gint             i, c;

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
  cairo_surface_flush (surface);
  data   = cairo_image_surface_get_data (surface);
  stride = cairo_image_surface_get_stride (surface);

  for (i = 0; data && i < view->n_samples; i++)
    {
      const gdouble      *in = view->samples + 3 * i;
      gdouble             rgb[3];
      GimpColorWarpHsb    hsb;
      GimpColorWarpPoint  p;
      guint32            *pixel;
      guint32             value = 0xff000000;
      gint                x, y;

      if (! gimp_color_warper_apply (warper, in, rgb))
        memcpy (rgb, in, sizeof (rgb));

      gimp_color_warp_to_hsb (rgb, view->warp.model, &hsb);
      p = grid_to_view (view, gimp_color_warp_place (view_grid (view), &hsb));

      x = CLAMP ((gint) p.x, 0, width  - 1);
      y = CLAMP ((gint) p.y, 0, height - 1);

      /*  halfway to white, so that dark colors can be seen, too  */
      for (c = 0; c < 3; c++)
        value |= (guint32) (127.5 + 127.5 * CLAMP (rgb[c], 0.0, 1.0)) << (16 - 8 * c);

      pixel  = (guint32 *) (data + y * stride) + x;
      *pixel = value;
    }

  cairo_surface_mark_dirty (surface);
  gimp_color_warper_free (warper);

  return surface;
}

static void
view_draw_lines (GimpColorWarpView        *view,
                 cairo_t                  *cr,
                 const GimpColorWarpPoint *at,
                 gboolean                  moved)
{
  const GimpColorWarpGrid *grid = view_grid (view);
  gint                     k, n;

  for (k = view->tone ? 0 : 1; k < grid->n_nodes; k++)
    {
      gint i       = gimp_color_warp_node_i (grid, k);
      gint j       = gimp_color_warp_node_j (grid, k);
      gint next[2] = { -1, -1 };

      if (! view->tone)
        {
          next[0] = gimp_color_warp_node (grid, i + 1, j);
          next[1] = gimp_color_warp_node (grid, i, j - 1);
        }
      else
        {
          if (i < grid->across)
            next[0] = gimp_color_warp_node (grid, i + 1, j);
          if (j < grid->up)
            next[1] = gimp_color_warp_node (grid, i, j + 1);
        }

      for (n = 0; n < 2; n++)
        {
          const GimpColorWarpNode *a = &grid->nodes[k];
          const GimpColorWarpNode *b;
          gboolean                 is_moved;

          if (next[n] < 0)
            continue;

          b        = &grid->nodes[next[n]];
          is_moved = (a->dx != 0.0 || a->dy != 0.0 ||
                      b->dx != 0.0 || b->dy != 0.0);

          if (is_moved != moved)
            continue;

          cairo_move_to (cr, at[k].x,       at[k].y);
          cairo_line_to (cr, at[next[n]].x, at[next[n]].y);
        }
    }

  cairo_set_line_width (cr, 1.0);

  if (moved)
    cairo_set_source_rgba (cr, 1.0, 0.42, 0.24, 0.9);
  else
    cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.55);

  cairo_stroke (cr);
}

static gboolean
gimp_color_warp_view_draw (GtkWidget *widget,
                           cairo_t   *cr)
{
  GimpColorWarpView       *view = GIMP_COLOR_WARP_VIEW (widget);
  const GimpColorWarpGrid *grid = view_grid (view);
  GimpColorWarpPoint       at[GIMP_COLOR_WARP_MAX_NODES];
  gdouble                  width, height;
  gdouble                  radius;
  gint                     k;

  view_get_size (view, &width, &height);

  if (! view->ground)
    view->ground = view_create_ground (view);

  if (! view->cloud && view->n_samples > 0)
    view->cloud = view_create_cloud (view);

  cairo_save (cr);

  if (view->tone)
    {
      cairo_scale (cr, width / GROUND_SIZE, height / GROUND_SIZE);
    }
  else
    {
      gdouble side = MIN (width, height);

      cairo_translate (cr, (width - side) / 2.0, (height - side) / 2.0);
      cairo_scale (cr, side / GROUND_SIZE, side / GROUND_SIZE);
    }

  cairo_set_source_surface (cr, view->ground, 0, 0);
  cairo_pattern_set_extend (cairo_get_source (cr), CAIRO_EXTEND_PAD);
  cairo_paint (cr);
  cairo_restore (cr);

  if (view->cloud)
    {
      cairo_set_source_surface (cr, view->cloud, 0, 0);
      cairo_paint_with_alpha (cr, 0.75);
    }

  for (k = 0; k < grid->n_nodes; k++)
    at[k] = grid_to_view (view, gimp_color_warp_target (grid, k));

  view_draw_lines (view, cr, at, FALSE);
  view_draw_lines (view, cr, at, TRUE);

  /*  many points need small dots  */
  radius = 0.22 * (view->tone ? MIN (width / grid->across, height / grid->up)
                              : MIN (width, height) / (2.0 * grid->up));
  radius = CLAMP (radius, 1.5, 4.0);

  for (k = 0; k < grid->n_nodes; k++)
    {
      const GimpColorWarpNode *node  = &grid->nodes[k];
      gboolean                 moved = (node->dx  != 0.0 || node->dy != 0.0 ||
                                        node->lum != 0.0);
      gdouble                  r     = radius;

      if (view->selected[k])
        r += 1.5;
      else if (! moved && ! node->pinned)
        r *= 0.75;

      if (view->selected[k] && moved)
        {
          GimpColorWarpPoint home;
          gdouble            dash = 2.0;

          /*  where it came from  */
          home = grid_to_view (view, gimp_color_warp_home (grid, k));

          cairo_save (cr);
          cairo_set_dash (cr, &dash, 1, 0.0);
          cairo_move_to (cr, home.x,  home.y);
          cairo_line_to (cr, at[k].x, at[k].y);
          cairo_set_line_width (cr, 1.0);
          cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.7);
          cairo_stroke (cr);
          cairo_restore (cr);
        }

      /*  a pinned point is a square  */
      if (node->pinned)
        cairo_rectangle (cr, at[k].x - r, at[k].y - r, 2.0 * r, 2.0 * r);
      else
        cairo_arc (cr, at[k].x, at[k].y, r, 0.0, 2.0 * G_PI);

      if (view->selected[k] || (moved && ! node->pinned))
        cairo_set_source_rgb (cr, 1.0, 0.42, 0.24);
      else if (node->pinned)
        cairo_set_source_rgb (cr, 0.0, 0.0, 0.0);
      else
        cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);

      cairo_fill_preserve (cr);

      if (view->selected[k] || node->pinned)
        {
          cairo_set_line_width (cr, 1.5);
          cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
          cairo_stroke (cr);
        }

      cairo_new_path (cr);
    }

  return TRUE;
}

static void
gimp_color_warp_view_size_allocate (GtkWidget     *widget,
                                    GtkAllocation *allocation)
{
  GimpColorWarpView *view = GIMP_COLOR_WARP_VIEW (widget);

  g_clear_pointer (&view->cloud, cairo_surface_destroy);

  GTK_WIDGET_CLASS (parent_class)->size_allocate (widget, allocation);
}


/*  events  */

static gboolean
gimp_color_warp_view_button_press (GtkWidget      *widget,
                                   GdkEventButton *event)
{
  GimpColorWarpView *view = GIMP_COLOR_WARP_VIEW (widget);
  gint               node = view_nearest (view, event->x, event->y);
  gboolean           more;

  gtk_widget_grab_focus (widget);

  if (event->type == GDK_2BUTTON_PRESS && event->button == 1)
    {
      view_drag_end (view);
      gimp_color_warp_view_reset_selected (view);

      return TRUE;
    }

  if (event->type != GDK_BUTTON_PRESS)
    return TRUE;

  if (event->button == 3)
    {
      view_take (view, node, FALSE);
      gimp_color_warp_view_toggle_pins (view);
    }
  else if (event->button == 1)
    {
      more = (event->state & (gimp_get_extend_selection_mask () |
                              gimp_get_toggle_behavior_mask ())) != 0;

      view_take (view, node, more);

      if (! more)
        {
          view->pressed = TRUE;
          view->press_x = event->x;
          view->press_y = event->y;
          view_drag_start (view);
        }
    }

  return TRUE;
}

static gboolean
gimp_color_warp_view_motion_notify (GtkWidget      *widget,
                                    GdkEventMotion *event)
{
  GimpColorWarpView *view = GIMP_COLOR_WARP_VIEW (widget);
  gdouble            dx   = event->x - view->press_x;
  gdouble            dy   = event->y - view->press_y;

  if (view->pressed && (view->dragging || hypot (dx, dy) >= DRAG_START))
    view_drag (view, dx, dy);

  return TRUE;
}

static gboolean
gimp_color_warp_view_button_release (GtkWidget      *widget,
                                     GdkEventButton *event)
{
  if (event->button == 1)
    view_drag_end (GIMP_COLOR_WARP_VIEW (widget));

  return TRUE;
}

static gboolean
gimp_color_warp_view_key_press (GtkWidget   *widget,
                                GdkEventKey *event)
{
  GimpColorWarpView *view = GIMP_COLOR_WARP_VIEW (widget);
  gdouble            step = 1.0;
  gdouble            dx   = 0.0;
  gdouble            dy   = 0.0;

  if (event->state & gimp_get_extend_selection_mask ())
    step = 10.0;

  switch (event->keyval)
    {
    case GDK_KEY_Left:  dx = -step; break;
    case GDK_KEY_Right: dx =  step; break;
    case GDK_KEY_Up:    dy = -step; break;
    case GDK_KEY_Down:  dy =  step; break;

    case GDK_KEY_Delete:
    case GDK_KEY_BackSpace:
      gimp_color_warp_view_reset_selected (view);
      return TRUE;

    default:
      return GTK_WIDGET_CLASS (parent_class)->key_press_event (widget, event);
    }

  if (view->lead >= 0)
    {
      view_drag_start (view);
      view_drag (view, dx, dy);
      view_drag_end (view);
    }

  return TRUE;
}


/*  public functions  */

GtkWidget *
gimp_color_warp_view_new (GObject     *config,
                          const gchar *property_name)
{
  GimpColorWarpView *view;
  gchar             *signal_name;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (property_name != NULL, NULL);

  view = g_object_new (GIMP_TYPE_COLOR_WARP_VIEW, NULL);

  view->config        = g_object_ref (config);
  view->property_name = g_strdup (property_name);

  signal_name = g_strconcat ("notify::", property_name, NULL);
  g_signal_connect_object (config, signal_name,
                           G_CALLBACK (gimp_color_warp_view_config_notify),
                           view, 0);
  g_free (signal_name);

  gimp_color_warp_view_config_notify (config, NULL, view);

  return GTK_WIDGET (view);
}

void
gimp_color_warp_view_set_samples (GimpColorWarpView *view,
                                  const gdouble     *rgb,
                                  gint               n_samples)
{
  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  g_free (view->samples);
  view->samples   = g_memdup2 (rgb, n_samples * 3 * sizeof (gdouble));
  view->n_samples = n_samples;

  g_clear_pointer (&view->cloud, cairo_surface_destroy);
  gtk_widget_queue_draw (GTK_WIDGET (view));
}

void
gimp_color_warp_view_set_tone (GimpColorWarpView *view,
                               gboolean           tone)
{
  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  if (tone == view->tone)
    return;

  view_drag_end (view);
  view->tone = tone;
  view_select_none (view);

  g_clear_pointer (&view->ground, cairo_surface_destroy);
  g_clear_pointer (&view->cloud, cairo_surface_destroy);

  view_selection_changed (view);
}

gboolean
gimp_color_warp_view_get_tone (GimpColorWarpView *view)
{
  g_return_val_if_fail (GIMP_IS_COLOR_WARP_VIEW (view), FALSE);

  return view->tone;
}

void
gimp_color_warp_view_set_lock (GimpColorWarpView *view,
                               gint               lock)
{
  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  view->lock = lock;
}

void
gimp_color_warp_view_get_grid (GimpColorWarpView *view,
                               gint              *across,
                               gint              *up,
                               gint              *axis,
                               gint              *model)
{
  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  *across = view_grid (view)->across;
  *up     = view_grid (view)->up;
  *axis   = RINT (view->warp.tone.axis);
  *model  = view->warp.model;
}

void
gimp_color_warp_view_set_grid (GimpColorWarpView *view,
                               gint               across,
                               gint               up)
{
  GimpColorWarpGrid *grid;

  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  grid = view_grid (view);

  if (grid->across == across && grid->up == up)
    return;

  gimp_color_warp_resample (grid, across, up);
  view_select_none (view);
  view_publish (view);
}

void
gimp_color_warp_view_set_axis (GimpColorWarpView *view,
                               gint               axis)
{
  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  if (axis == (gint) RINT (view->warp.tone.axis))
    return;

  view->warp.tone.axis = axis;
  g_clear_pointer (&view->ground, cairo_surface_destroy);
  view_publish (view);
}

void
gimp_color_warp_view_set_model (GimpColorWarpView *view,
                                gint               model)
{
  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  if (model == (gint) view->warp.model)
    return;

  view->warp.model = model;
  view_publish (view);
}

void
gimp_color_warp_view_get_selection (GimpColorWarpView      *view,
                                    GimpColorWarpSelection *selection)
{
  const GimpColorWarpGrid *grid;
  GimpColorWarpPoint       from;
  GimpColorWarpPoint       to;
  gint                     k;

  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));
  g_return_if_fail (selection != NULL);

  memset (selection, 0, sizeof (GimpColorWarpSelection));

  grid = view_grid (view);

  for (k = 0; k < grid->n_nodes; k++)
    selection->n_selected += view->selected[k] ? 1 : 0;

  if (view->lead < 0)
    return;

  from = gimp_color_warp_home   (grid, view->lead);
  to   = gimp_color_warp_target (grid, view->lead);

  selection->pinned = grid->nodes[view->lead].pinned;
  selection->lum    = grid->nodes[view->lead].lum;

  if (view->tone)
    {
      selection->from[0] = from.x * 2.0 - 1.0;
      selection->from[1] = from.y;
      selection->to[0]   = to.x * 2.0 - 1.0;
      selection->to[1]   = to.y;
    }
  else
    {
      selection->from[0] = fmod (atan2 (from.y, from.x) / G_PI * 180.0 + 360.0, 360.0);
      selection->from[1] = hypot (from.x, from.y);
      selection->to[0]   = fmod (atan2 (to.y, to.x) / G_PI * 180.0 + 360.0, 360.0);
      selection->to[1]   = hypot (to.x, to.y);
    }
}

void
gimp_color_warp_view_set_lum (GimpColorWarpView *view,
                              gdouble            lum)
{
  GimpColorWarpGrid *web;
  gdouble            weights[GIMP_COLOR_WARP_MAX_NODES];
  gdouble            change;
  gint               k;

  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  web = &view->warp.web;

  if (view->tone || view->lead < 0)
    return;

  change = CLAMP (lum, -1.0, 1.0) - web->nodes[view->lead].lum;

  if (change == 0.0)
    return;

  gimp_color_warp_weights (web, view->selected, view->lock, weights);

  for (k = 0; k < web->n_nodes; k++)
    {
      web->nodes[k].lum += weights[k] * change;
      web->nodes[k].lum  = CLAMP (web->nodes[k].lum, -1.0, 1.0);
    }

  view_publish (view);
}

void
gimp_color_warp_view_toggle_pins (GimpColorWarpView *view)
{
  GimpColorWarpGrid *grid;
  gboolean           pinned;
  gint               k;

  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  if (view->lead < 0)
    return;

  grid   = view_grid (view);
  pinned = ! grid->nodes[view->lead].pinned;

  for (k = 0; k < grid->n_nodes; k++)
    if (view->selected[k])
      grid->nodes[k].pinned = pinned;

  view_publish (view);
}

void
gimp_color_warp_view_select_line (GimpColorWarpView *view,
                                  gboolean           ring)
{
  const GimpColorWarpGrid *grid;
  gint                     lead_i, lead_j;
  gint                     k;

  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  if (view->lead < 0)
    return;

  grid   = view_grid (view);
  lead_i = gimp_color_warp_node_i (grid, view->lead);
  lead_j = gimp_color_warp_node_j (grid, view->lead);

  for (k = 0; k < grid->n_nodes; k++)
    {
      if (ring)
        view->selected[k] = gimp_color_warp_node_j (grid, k) == lead_j;
      else
        view->selected[k] = (gimp_color_warp_node_i (grid, k) == lead_i &&
                             (view->tone || k > 0));
    }

  view->selected[view->lead] = TRUE;

  view_selection_changed (view);
}

void
gimp_color_warp_view_reset_selected (GimpColorWarpView *view)
{
  GimpColorWarpGrid *grid;
  gint               k;

  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  grid = view_grid (view);

  for (k = 0; k < grid->n_nodes; k++)
    if (view->selected[k])
      {
        grid->nodes[k].dx  = 0.0;
        grid->nodes[k].dy  = 0.0;
        grid->nodes[k].lum = 0.0;
      }

  view_publish (view);
}

void
gimp_color_warp_view_reset_grid (GimpColorWarpView *view)
{
  GimpColorWarpGrid *grid;

  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  grid = view_grid (view);

  memset (grid->nodes, 0, sizeof (grid->nodes));
  view_select_none (view);
  view_publish (view);
}

void
gimp_color_warp_view_pick_start (GimpColorWarpView *view,
                                 const gdouble     *rgb)
{
  GimpColorWarper  *warper;
  GimpColorWarpHsb  hsb;
  gdouble           now[3];

  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  view_drag_end (view);

  /*  the point which is there now, not the one which was there at first  */
  warper = gimp_color_warper_new (&view->warp);

  if (! gimp_color_warper_apply (warper, rgb, now))
    memcpy (now, rgb, sizeof (now));

  gimp_color_warper_free (warper);

  gimp_color_warp_to_hsb (now, view->warp.model, &hsb);

  view_take (view,
             gimp_color_warp_nearest (view_grid (view),
                                      gimp_color_warp_place (view_grid (view),
                                                             &hsb)),
             FALSE);
  view_drag_start (view);
}

void
gimp_color_warp_view_pick_move (GimpColorWarpView *view,
                                gdouble            dx,
                                gdouble            dy)
{
  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  if (view->lead >= 0 && (view->dragging || hypot (dx, dy) >= DRAG_START))
    view_drag (view, dx, dy);
}

void
gimp_color_warp_view_pick_end (GimpColorWarpView *view)
{
  g_return_if_fail (GIMP_IS_COLOR_WARP_VIEW (view));

  view_drag_end (view);
}
