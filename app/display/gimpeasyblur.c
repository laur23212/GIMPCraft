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

/* gimpeasyblur.c — How much a background is blurred, in Easy Mode.
 *
 * exports: gimp_easy_blur_new()
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpimage-photo-jobs.h
 * rules:   Only visible while the photo has a blurred background. The amount is
 *          only kept in its layer.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | background blur | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimpundo.h"
#include "core/gimpundostack.h"

#include "gimpeasyblur.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define APPLY_DELAY 30   /*  milliseconds, the slider moves in between  */


typedef struct
{
  GimpContext   *context;
  GimpImage     *image;

  GtkWidget     *box;
  GtkWidget     *slider;
  GtkAdjustment *amount;

  GimpUndo      *step;       /*  of the slider that is dragged  */
  gboolean       updating;
  guint          sync_id;
  guint          apply_id;
} EasyBlur;


/*  private functions  */

static void
easy_blur_sync (EasyBlur *blur)
{
  gdouble amount = -1.0;

  /*  the slider knows better  */
  if (blur->apply_id)
    return;

  if (blur->image)
    amount = gimp_image_get_background_blur (blur->image);

  blur->updating = TRUE;

  if (amount >= 0.0)
    gtk_adjustment_set_value (blur->amount, amount);

  gtk_widget_set_visible (blur->slider, amount >= 0.0);

  blur->updating = FALSE;
}

static gboolean
easy_blur_sync_idle (gpointer data)
{
  EasyBlur *blur = data;

  blur->sync_id = 0;
  easy_blur_sync (blur);

  return G_SOURCE_REMOVE;
}

static gboolean
easy_blur_apply (gpointer data)
{
  EasyBlur *blur = data;
  gboolean  new_step;

  blur->apply_id = 0;

  if (! blur->image || gimp_image_get_background_blur (blur->image) < 0.0)
    return G_SOURCE_REMOVE;

  /*  one step for the whole way of the slider  */
  new_step = (! blur->step ||
              gimp_image_undo_can_compress (blur->image, GIMP_TYPE_UNDO,
                                            GIMP_UNDO_GROUP_MISC) != blur->step);

  gimp_image_set_background_blur (blur->image,
                                  gtk_adjustment_get_value (blur->amount),
                                  new_step);

  if (new_step)
    g_set_object (&blur->step,
                  gimp_undo_stack_peek (gimp_image_get_undo_stack (blur->image)));

  gimp_image_flush (blur->image);

  return G_SOURCE_REMOVE;
}

static void
easy_blur_amount_changed (GtkAdjustment *adjustment,
                          EasyBlur      *blur)
{
  if (! blur->updating && blur->image && ! blur->apply_id)
    blur->apply_id = g_timeout_add (APPLY_DELAY, easy_blur_apply, blur);
}

/*  Whatever adds or removes the background is a step to undo. It is not
 *  finished yet when this is called.
 */
static void
easy_blur_undo_event (GimpImage     *image,
                      GimpUndoEvent  event,
                      GimpUndo      *undo,
                      EasyBlur      *blur)
{
  if (! blur->sync_id)
    blur->sync_id = g_idle_add (easy_blur_sync_idle, blur);
}

static void
easy_blur_set_image (EasyBlur  *blur,
                     GimpImage *image)
{
  if (image == blur->image)
    return;

  g_clear_handle_id (&blur->sync_id,  g_source_remove);
  g_clear_handle_id (&blur->apply_id, g_source_remove);
  g_clear_object (&blur->step);

  if (blur->image)
    g_signal_handlers_disconnect_by_data (blur->image, blur);

  g_set_weak_pointer (&blur->image, image);

  if (image)
    g_signal_connect (image, "undo-event",
                      G_CALLBACK (easy_blur_undo_event),
                      blur);

  easy_blur_sync (blur);
}

static void
easy_blur_image_changed (GimpContext *context,
                         GimpImage   *image,
                         EasyBlur    *blur)
{
  easy_blur_set_image (blur, image);
}

static void
easy_blur_destroy (GtkWidget *box,
                   EasyBlur  *blur)
{
  g_signal_handlers_disconnect_by_data (blur->context, blur);
  g_signal_handlers_disconnect_by_data (blur->amount, blur);

  if (blur->image)
    g_signal_handlers_disconnect_by_data (blur->image, blur);

  g_clear_handle_id (&blur->sync_id,  g_source_remove);
  g_clear_handle_id (&blur->apply_id, g_source_remove);
  g_clear_object (&blur->step);
  g_clear_weak_pointer (&blur->image);
}

static void
easy_blur_free (EasyBlur *blur)
{
  g_object_unref (blur->context);
  g_free (blur);
}


/*  public functions  */

GtkWidget *
gimp_easy_blur_new (GimpContext *context)
{
  EasyBlur *blur;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  blur = g_new0 (EasyBlur, 1);

  blur->context = g_object_ref (context);
  blur->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  g_object_set_data_full (G_OBJECT (blur->box), "gimp-easy-blur", blur,
                          (GDestroyNotify) easy_blur_free);

  blur->slider = gimp_easy_slider_new (_("How much blur"), 0.0, 1.0,
                                       &blur->amount);
  gimp_easy_slider_add_mark (blur->slider, GIMP_BACKGROUND_BLUR_DEFAULT,
                             _("Recommended"));
  gtk_widget_set_no_show_all (blur->slider, TRUE);
  gtk_box_pack_start (GTK_BOX (blur->box), blur->slider, FALSE, FALSE, 0);

  g_signal_connect (blur->amount, "value-changed",
                    G_CALLBACK (easy_blur_amount_changed),
                    blur);
  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_blur_image_changed),
                    blur);
  g_signal_connect (blur->box, "destroy",
                    G_CALLBACK (easy_blur_destroy),
                    blur);

  easy_blur_set_image (blur, gimp_context_get_image (context));
  easy_blur_sync (blur);

  return blur->box;
}
