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

/* gimpdisplayshell-momentbar.c — Which moment of a moving title is seen.
 *
 * exports: see gimpdisplayshell-momentbar.h
 * used_by: app/display/gimpdisplayshell-selectionbar.c
 * related: app/core/gimpimage-titles.c → gimp_layer_set_title_moment(),
 *          app/operations/gimptitlemotion.h draws the moments
 * rules:   One drag is one step of the undo history. Playing is none, only
 *          when it is stopped before its end.
 *          Never take the keyboard focus, the text is typed meanwhile.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-28 | title motion | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimpchannel.h"
#include "core/gimpimage.h"
#include "core/gimpimage-titles.h"
#include "core/gimplayer.h"

#include "widgets/gimpoverlaybox.h"
#include "widgets/gimpoverlayframe.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-momentbar.h"
#include "gimpdisplayshell-selectionbar.h"

#include "gimp-intl.h"


#define SLIDER_WIDTH 260
#define PLAY_SECONDS 3.0
#define PLAY_PAUSE   40      /*  milliseconds between two pictures  */

/*  changes that follow each other so fast are one step  */
#define SAME_STEP    (G_USEC_PER_SEC)


typedef struct
{
  GtkWidget     *frame;
  GtkWidget     *play;
  GtkAdjustment *adjustment;

  GimpLayer     *layer;       /*  a weak pointer                  */
  gboolean       updating;
  gboolean       dragging;
  gboolean       pushed;      /*  the undo step of this drag      */
  gint64         last_change;

  guint          play_id;
  gint64         play_start;
  gdouble        chosen;      /*  to go back to after playing     */
} MomentBar;


/*  private functions  */

static void
moment_bar_show (MomentBar *bar,
                 gdouble    moment)
{
  bar->updating = TRUE;
  gtk_adjustment_set_value (bar->adjustment, moment);
  bar->updating = FALSE;
}

static void
moment_bar_set (MomentBar *bar,
                gdouble    moment,
                gboolean   push_undo)
{
  if (bar->layer && gimp_item_is_attached (GIMP_ITEM (bar->layer)))
    {
      gimp_layer_set_title_moment (bar->layer, moment, push_undo);
      gimp_image_flush (gimp_item_get_image (GIMP_ITEM (bar->layer)));
    }
}

static void
moment_bar_show_play (MomentBar *bar)
{
  gtk_button_set_image (GTK_BUTTON (bar->play),
                        gtk_image_new_from_icon_name (bar->play_id ?
                                                      "media-playback-pause" :
                                                      "media-playback-start",
                                                      GTK_ICON_SIZE_MENU));
  gimp_help_set_help_data (bar->play,
                           bar->play_id ?
                           _("Stop, and keep this moment") :
                           _("Show the whole motion. Click again to stop at a "
                             "moment you like"),
                           NULL);
}

/*  With @keep, the moment that is seen now is the chosen one  */
static void
moment_bar_stop (MomentBar *bar,
                 gboolean   keep)
{
  gdouble moment = gtk_adjustment_get_value (bar->adjustment);

  if (! bar->play_id)
    return;

  g_clear_handle_id (&bar->play_id, g_source_remove);

  moment_bar_set (bar, bar->chosen, FALSE);

  if (keep)
    moment_bar_set (bar, moment, TRUE);
  else
    moment_bar_show (bar, bar->chosen);

  moment_bar_show_play (bar);
}

static gboolean
moment_bar_play (gpointer data)
{
  MomentBar *bar    = data;
  gdouble    moment = ((g_get_monotonic_time () - bar->play_start) /
                       (PLAY_SECONDS * G_USEC_PER_SEC));

  if (! bar->layer || moment >= 1.0)
    {
      /*  the source is removed there  */
      moment_bar_stop (bar, FALSE);

      return G_SOURCE_REMOVE;
    }

  moment_bar_show (bar, moment);
  moment_bar_set (bar, moment, FALSE);

  return G_SOURCE_CONTINUE;
}

static void
moment_bar_play_clicked (GtkWidget *button,
                         MomentBar *bar)
{
  if (bar->play_id)
    {
      moment_bar_stop (bar, TRUE);
      return;
    }

  if (! bar->layer || ! gimp_layer_get_title_moment (bar->layer, &bar->chosen))
    return;

  bar->play_start = g_get_monotonic_time ();

  /*  after the picture is drawn, a slow computer shows fewer of them  */
  bar->play_id = g_timeout_add_full (G_PRIORITY_LOW, PLAY_PAUSE,
                                     moment_bar_play, bar, NULL);
  moment_bar_show_play (bar);
}

static void
moment_bar_changed (GtkAdjustment *adjustment,
                    MomentBar     *bar)
{
  gint64   now = g_get_monotonic_time ();
  gboolean push;

  if (bar->updating)
    return;

  if (bar->play_id)
    {
      gdouble moment = gtk_adjustment_get_value (adjustment);

      moment_bar_stop (bar, FALSE);
      moment_bar_show (bar, moment);
    }

  push = (bar->dragging ? ! bar->pushed : now - bar->last_change > SAME_STEP);

  bar->pushed      = TRUE;
  bar->last_change = now;

  moment_bar_set (bar, gtk_adjustment_get_value (adjustment), push);
}

static gboolean
moment_bar_button (GtkWidget      *scale,
                   GdkEventButton *event,
                   MomentBar      *bar)
{
  bar->dragging = (event->type == GDK_BUTTON_PRESS);
  bar->pushed   = FALSE;

  return FALSE;
}

static void
moment_bar_free (MomentBar *bar)
{
  g_clear_handle_id (&bar->play_id, g_source_remove);
  g_clear_weak_pointer (&bar->layer);
  g_free (bar);
}

static MomentBar *
moment_bar_new (GimpDisplayShell *shell)
{
  MomentBar *bar = g_new0 (MomentBar, 1);
  GtkWidget *box;
  GtkWidget *scale;

  bar->frame = gimp_overlay_frame_new ();
  gtk_container_set_border_width (GTK_CONTAINER (bar->frame), 6);
  g_object_set_data_full (G_OBJECT (bar->frame), "moment-bar", bar,
                          (GDestroyNotify) moment_bar_free);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_container_add (GTK_CONTAINER (bar->frame), box);

  bar->play = gtk_button_new ();
  gtk_button_set_relief (GTK_BUTTON (bar->play), GTK_RELIEF_NONE);
  gtk_button_set_always_show_image (GTK_BUTTON (bar->play), TRUE);
  gtk_widget_set_can_focus (bar->play, FALSE);
  gtk_widget_set_focus_on_click (bar->play, FALSE);
  gtk_box_pack_start (GTK_BOX (box), bar->play, FALSE, FALSE, 0);
  g_signal_connect (bar->play, "clicked",
                    G_CALLBACK (moment_bar_play_clicked), bar);
  moment_bar_show_play (bar);

  gtk_box_pack_start (GTK_BOX (box), gtk_label_new (_("Moment")),
                      FALSE, FALSE, 0);

  bar->adjustment = gtk_adjustment_new (0.5, 0.0, 1.0, 0.01, 0.1, 0.0);
  scale = gtk_scale_new (GTK_ORIENTATION_HORIZONTAL, bar->adjustment);
  gtk_scale_set_draw_value (GTK_SCALE (scale), FALSE);
  gtk_widget_set_size_request (scale, SLIDER_WIDTH, -1);
  gtk_widget_set_can_focus (scale, FALSE);
  gimp_help_set_help_data (scale,
                           _("Drag to choose the part of the motion that is "
                             "seen in the photo"),
                           NULL);
  gtk_box_pack_start (GTK_BOX (box), scale, TRUE, TRUE, 0);
  g_signal_connect (scale, "button-press-event",
                    G_CALLBACK (moment_bar_button), bar);
  g_signal_connect (scale, "button-release-event",
                    G_CALLBACK (moment_bar_button), bar);
  g_signal_connect (bar->adjustment, "value-changed",
                    G_CALLBACK (moment_bar_changed), bar);

  gtk_widget_show_all (box);

  shell->moment_bar = bar->frame;
  g_signal_connect (shell->moment_bar, "destroy",
                    G_CALLBACK (gtk_widget_destroyed),
                    &shell->moment_bar);
  gimp_overlay_box_add_child (GIMP_OVERLAY_BOX (shell->canvas),
                              shell->moment_bar, 0.0, 0.0);
  gimp_overlay_box_set_child_opacity (GIMP_OVERLAY_BOX (shell->canvas),
                                      shell->moment_bar, 0.95);

  return bar;
}

/*  The title that is chosen, if it moves  */
static GimpLayer *
get_moving_title (GimpImage *image,
                  gdouble   *moment)
{
  GList *layers;

  if (! image || ! gimp_channel_is_empty (gimp_image_get_mask (image)))
    return NULL;

  layers = gimp_image_get_selected_layers (image);

  if (layers && ! layers->next                  &&
      gimp_item_get_visible (layers->data)      &&
      gimp_layer_get_title_moment (layers->data, moment))
    return layers->data;

  return NULL;
}


/*  public functions  */

gboolean
gimp_display_shell_moment_bar_place (GimpDisplayShell   *shell,
                                     const GdkRectangle *picture)
{
  MomentBar      *bar = NULL;
  GimpLayer      *layer;
  GtkRequisition  size;
  gdouble         moment;
  gint            x, y;

  g_return_val_if_fail (GIMP_IS_DISPLAY_SHELL (shell), FALSE);

  if (shell->moment_bar)
    bar = g_object_get_data (G_OBJECT (shell->moment_bar), "moment-bar");

  layer = picture ? get_moving_title (gimp_display_get_image (shell->display),
                                      &moment) : NULL;

  if (bar && bar->layer != layer)
    {
      moment_bar_stop (bar, FALSE);
      g_set_weak_pointer (&bar->layer, NULL);
      bar->last_change = 0;
    }

  if (! layer)
    {
      if (bar)
        gtk_widget_hide (shell->moment_bar);

      return FALSE;
    }

  if (! bar)
    bar = moment_bar_new (shell);

  g_set_weak_pointer (&bar->layer, layer);

  if (! bar->play_id && ! bar->dragging)
    moment_bar_show (bar, moment);

  /*  hidden widgets have no size  */
  gtk_widget_show (shell->moment_bar);
  gtk_widget_get_preferred_size (shell->moment_bar, &size, NULL);

  if (! gimp_selection_bar_place (picture,
                                  shell->disp_width, shell->disp_height,
                                  size.width, size.height,
                                  &x, &y))
    {
      gtk_widget_hide (shell->moment_bar);
      return FALSE;
    }

  gimp_overlay_box_set_child_position (GIMP_OVERLAY_BOX (shell->canvas),
                                       shell->moment_bar, x, y);

  return TRUE;
}

void
gimp_display_shell_moment_bar_free (GimpDisplayShell *shell)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  g_clear_pointer (&shell->moment_bar, gtk_widget_destroy);
}
