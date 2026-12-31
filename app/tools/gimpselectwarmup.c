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

/* gimpselectwarmup.c — Looks at a photo as soon as it is opened.
 *
 * exports: gimp_select_warm_up_init(), gimp_select_warm_up_exit()
 * used_by: app/tools/gimp-tools.c
 * rules:   must never be noticed: one short job per photo, on a thread
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

/*  Before objects can be found in a photo, the network has to look at it. That
 *  takes about two seconds, but only once, see gimpobjectfinder.cc. Nobody selects
 *  something in the first two seconds, so this is the time to do it. The first
 *  click is as quick as the others then.
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "tools-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimp-parallel.h"
#include "core/gimpasync.h"
#include "core/gimpcancelable.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimplayer.h"
#include "core/gimpobjectfinder.h"
#include "core/gimpsubjectfinder.h"
#include "core/gimpwaitable.h"

#include "text/gimptextlayer.h"

#include "gimpselectwarmup.h"


#define DELAY     700   /* ms, first the image has to appear                  */
#define MIN_SIZE  200   /* icons and brushes are not photos                   */
#define MIN_PROCESSORS 8  /* others have enough to do                         */
#define DONE_KEY  "gimp-select-warm-up"


typedef struct
{
  GeglBuffer *colors;
  gchar      *model;   /*  to look for the subject as well, or NULL  */
} WarmUp;


static guint      timeout = 0;
static GimpAsync *running = NULL;
static gboolean   exiting = FALSE;


static void
warm_up_run (GimpAsync *async,
             gpointer   data)
{
  WarmUp     *warm_up = data;
  GeglBuffer *reduced = gimp_object_finder_reduce (warm_up->colors);

  gimp_object_finder_prepare (reduced);

  g_object_unref (reduced);

  gimp_async_finish (async, NULL);
}

static void
warm_up_subject_done (GimpAsync *async,
                      gpointer   data)
{
  if (running == async)
    g_clear_object (&running);
}

static void
warm_up_done (GimpAsync *async,
              gpointer   data)
{
  WarmUp *warm_up = data;

  if (running == async)
    g_clear_object (&running);

  /*  The background of a photo is what is removed most often, at least in the
   *  layouts which are not for professionals. This one takes ten seconds.
   */
  if (warm_up->model && ! exiting)
    {
      running = gimp_subject_finder_find_first_async (warm_up->colors,
                                                      warm_up->model, FALSE);
      gimp_async_add_callback (running, warm_up_subject_done, NULL);
    }

  g_object_unref (warm_up->colors);
  g_free (warm_up->model);
  g_free (warm_up);
}

static gboolean
warm_up_timeout (gpointer data)
{
  Gimp          *gimp  = data;
  GimpImage     *image = gimp_context_get_image (gimp_get_user_context (gimp));
  GimpContainer *layers;
  GimpGuiConfig *config = GIMP_GUI_CONFIG (gimp->config);
  GimpItem      *layer;
  WarmUp        *warm_up;

  timeout = 0;

  if (! image || running || g_object_get_data (G_OBJECT (image), DONE_KEY))
    return G_SOURCE_REMOVE;

  layers = gimp_image_get_layers (image);

  /*  A design has many layers, and those are what is moved in it  */
  if (gimp_container_get_n_children (layers) != 1)
    return G_SOURCE_REMOVE;

  layer = GIMP_ITEM (gimp_container_get_first_child (layers));

  if (gimp_viewable_get_children (GIMP_VIEWABLE (layer)) ||
      gimp_item_is_text_layer (layer)                    ||
      gimp_item_get_width  (layer) < MIN_SIZE            ||
      gimp_item_get_height (layer) < MIN_SIZE)
    return G_SOURCE_REMOVE;

  g_object_set_data (G_OBJECT (image), DONE_KEY, GINT_TO_POINTER (TRUE));

  warm_up = g_new0 (WarmUp, 1);

  /*  the copy shares its memory with the layer  */
  warm_up->colors = gegl_buffer_dup (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)));

  if ((config->easy_layout || config->studio_layout) &&
      g_get_num_processors () >= MIN_PROCESSORS       &&
      gimp_subject_finder_is_supported ())
    warm_up->model = gimp_subject_finder_get_model ();

  running = gimp_parallel_run_async_independent_full (10, warm_up_run, warm_up);
  gimp_async_add_callback (running, warm_up_done, warm_up);

  return G_SOURCE_REMOVE;
}

static void
warm_up_image_changed (GimpContext *context,
                       GimpImage   *image,
                       Gimp        *gimp)
{
  g_clear_handle_id (&timeout, g_source_remove);

  if (image)
    timeout = g_timeout_add_full (G_PRIORITY_LOW, DELAY, warm_up_timeout,
                                  gimp, NULL);
}


/*  public functions  */

void
gimp_select_warm_up_init (Gimp *gimp)
{
  g_return_if_fail (GIMP_IS_GIMP (gimp));

  g_signal_connect (gimp_get_user_context (gimp), "image-changed",
                    G_CALLBACK (warm_up_image_changed), gimp);
}

void
gimp_select_warm_up_exit (Gimp *gimp)
{
  g_return_if_fail (GIMP_IS_GIMP (gimp));

  g_signal_handlers_disconnect_by_func (gimp_get_user_context (gimp),
                                        warm_up_image_changed, gimp);
  g_clear_handle_id (&timeout, g_source_remove);

  /*  don't pull GEGL away from under the thread  */
  exiting = TRUE;

  if (running)
    {
      GimpAsync *async = g_object_ref (running);

      gimp_async_cancel_and_wait (async);
      g_object_unref (async);
    }
}
