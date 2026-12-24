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

/* gimpselectpreview.c — Finds what would be selected, while the pointer moves.
 *
 * exports: GimpSelectPreview, gimp_select_preview_*()
 * used_by: app/tools/gimppaintselecttool.c, app/tests/test-select-preview.c
 * related: app/core/gimpobjectfinder.cc, app/core/gimpsegmentation.cc
 * rules:   it has to find the same as gimp_paint_select_tool_select(), only
 *          with fewer pixels: change both of them
 *          one search at a time, only the newest request waits for its turn
 *          the thread never touches GimpSelectPreview, nor any buffer that
 *          something else writes to
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "tools-types.h"

#include "core/gimp.h"
#include "core/gimp-parallel.h"
#include "core/gimpasync.h"
#include "core/gimpobjectfinder.h"
#include "core/gimpsegmentation.h"
#include "core/gimpstrokereach.h"
#include "core/gimpwaitable.h"

#include "gimpselectpreview.h"


typedef struct
{
  GimpSelectPreview *preview;     /*  only for the main thread  */
  guint              generation;

  GeglBuffer        *reduced;
  GeglBuffer        *selection;
  GimpChannelOps     operation;
  GimpVector2       *points;      /*  NULL to only prepare the image  */
  gint               n_points;
  gdouble            stroke_width;
  GimpObjectExtent   wanted;
} Job;

struct _GimpSelectPreview
{
  gint                   ref_count;   /*  the owner and the running job  */

  Gimp                  *gimp;
  GimpSelectPreviewFunc  func;
  gpointer               data;

  GeglBuffer            *reduced;
  GeglBuffer            *selection;
  GimpChannelOps         operation;

  guint                  generation;  /*  older results are not wanted  */
  GimpAsync             *running;
  Job                   *waiting;
};


static void   gimp_select_preview_start (GimpSelectPreview *preview,
                                         Job               *job);


/*  the work, on a thread  */

/*  The same circles as gimp_paint_select_tool_paint_scribble() paints  */
static GeglBuffer *
paint_stroke (const Job *job)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (job->reduced);
  gint                 width  = extent->width;
  gint                 height = extent->height;
  gdouble              radius = MAX (job->stroke_width / 2.0, 0.5);
  gfloat              *pixels = g_new0 (gfloat, (gsize) width * height);

  for (gint i = 0; i < job->n_points; i++)
    {
      GimpVector2 from  = job->points[MAX (i - 1, 0)];
      GimpVector2 to    = job->points[i];
      gint        steps = 1 + ceil (hypot (to.x - from.x, to.y - from.y) /
                                    MAX (radius / 2.0, 1.0));

      for (gint step = 1; step <= steps; step++)
        {
          gdouble cx = from.x + (to.x - from.x) * step / steps;
          gdouble cy = from.y + (to.y - from.y) * step / steps;
          gint    x1 = CLAMP (floor (cx - radius), 0, width);
          gint    x2 = CLAMP (ceil  (cx + radius), 0, width);
          gint    y1 = CLAMP (floor (cy - radius), 0, height);
          gint    y2 = CLAMP (ceil  (cy + radius), 0, height);

          for (gint y = y1; y < y2; y++)
            for (gint x = x1; x < x2; x++)
              if (hypot (x + 0.5 - cx, y + 0.5 - cy) <= radius ||
                  (x == (gint) floor (cx) && y == (gint) floor (cy)))
                pixels[(gsize) y * width + x] = 1.0f;
        }
    }

  return gegl_buffer_linear_new_from_data (pixels, babl_format ("Y float"),
                                           extent, GEGL_AUTO_ROWSTRIDE,
                                           g_free, pixels);
}

/*  Turns what was found into what will be selected  */
static void
combine_with_selection (const Job  *job,
                        GeglBuffer *mask)
{
  const Babl          *format = babl_format ("Y float");
  const GeglRectangle *extent = gegl_buffer_get_extent (mask);
  gsize                n      = (gsize) extent->width * extent->height;
  gfloat              *found  = g_new (gfloat, n);
  gfloat              *old    = g_new (gfloat, n);

  gegl_buffer_get (mask, extent, 1.0, format, found,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  gegl_buffer_get (job->selection, extent, 1.0, format, old,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (gsize i = 0; i < n; i++)
    switch (job->operation)
      {
      case GIMP_CHANNEL_OP_ADD:
        found[i] = MAX (old[i], found[i]);
        break;
      case GIMP_CHANNEL_OP_SUBTRACT:
        found[i] = MIN (old[i], 1.0f - found[i]);
        break;
      case GIMP_CHANNEL_OP_INTERSECT:
        found[i] = MIN (old[i], found[i]);
        break;
      case GIMP_CHANNEL_OP_REPLACE:
        break;
      }

  gegl_buffer_set (mask, extent, 0, format, found, GEGL_AUTO_ROWSTRIDE);

  g_free (found);
  g_free (old);
}

static void
gimp_select_preview_run (GimpAsync *async,
                         gpointer   data)
{
  const Job  *job  = data;
  GeglBuffer *mask   = NULL;
  GeglBuffer *stroke = NULL;

  if (! job->points)
    {
      gimp_object_finder_prepare (job->reduced);
      gimp_async_finish (async, NULL);
      return;
    }

  mask = gimp_object_finder_find (job->reduced, job->reduced, NULL,
                                  &job->points->x, job->n_points,
                                  job->wanted, FALSE);

  /*  Colors alone find something for every stroke, but nothing that is worth
   *  to be shown while only pointing.
   */
  if (! mask && job->wanted == GIMP_OBJECT_PART)
    {
      GeglBuffer *selected = NULL;

      stroke = paint_stroke (job);

      /*  what is selected does not matter when it is replaced  */
      if (job->selection &&
          (job->operation == GIMP_CHANNEL_OP_ADD ||
           job->operation == GIMP_CHANNEL_OP_SUBTRACT))
        selected = g_object_ref (job->selection);
      else
        selected = gegl_buffer_new (gegl_buffer_get_extent (job->reduced),
                                    babl_format ("Y float"));

      mask = gimp_segmentation_grow_stroke (job->reduced, selected, 0, 0,
                                            stroke,
                                            job->operation ==
                                            GIMP_CHANNEL_OP_SUBTRACT,
                                            FALSE);
      g_object_unref (selected);
    }

  /*  a brush selects little by little, not all of it at once  */
  if (mask && job->wanted == GIMP_OBJECT_PART)
    {
      if (! stroke)
        stroke = paint_stroke (job);

      gimp_stroke_reach_limit (job->reduced, stroke, job->stroke_width, mask);
    }

  g_clear_object (&stroke);

  if (mask && job->selection)
    combine_with_selection (job, mask);

  if (mask)
    gimp_async_finish_full (async, mask, g_object_unref);
  else
    gimp_async_finish (async, NULL);
}


/*  the main thread  */

static void
gimp_select_preview_unref (GimpSelectPreview *preview)
{
  if (--preview->ref_count > 0)
    return;

  g_signal_handlers_disconnect_by_data (preview->gimp, preview);

  g_clear_object (&preview->reduced);
  g_clear_object (&preview->selection);

  g_free (preview);
}

static Job *
job_new (GimpSelectPreview *preview)
{
  Job *job = g_new0 (Job, 1);

  job->preview    = preview;
  job->generation = preview->generation;
  job->reduced    = g_object_ref (preview->reduced);
  job->operation  = preview->operation;

  if (preview->selection)
    job->selection = g_object_ref (preview->selection);

  return job;
}

static void
job_free (Job *job)
{
  g_clear_object (&job->reduced);
  g_clear_object (&job->selection);
  g_free (job->points);
  g_free (job);
}

static void
gimp_select_preview_done (GimpAsync *async,
                          gpointer   data)
{
  Job               *job     = data;
  GimpSelectPreview *preview = job->preview;
  Job               *next;

  g_clear_object (&preview->running);

  next = g_steal_pointer (&preview->waiting);

  if (next)
    gimp_select_preview_start (preview, next);

  if (job->points && job->generation == preview->generation && preview->func)
    preview->func (gimp_async_is_finished (async) ?
                   gimp_async_get_result (async) : NULL,
                   preview->data);

  job_free (job);
  gimp_select_preview_unref (preview);
}

static void
gimp_select_preview_start (GimpSelectPreview *preview,
                           Job               *job)
{
  if (preview->running)
    {
      g_clear_pointer (&preview->waiting, job_free);
      preview->waiting = job;
      return;
    }

  preview->ref_count++;

  /*  its own thread: the first search in an image takes a second or two, others
   *  must not wait for it
   */
  preview->running = gimp_parallel_run_async_independent (gimp_select_preview_run,
                                                          job);
  gimp_async_add_callback (preview->running, gimp_select_preview_done, job);
}

/*  Don't pull GEGL away from under the thread  */
static gboolean
gimp_select_preview_exit (Gimp              *gimp,
                          gboolean           force,
                          GimpSelectPreview *preview)
{
  g_clear_pointer (&preview->waiting, job_free);

  if (preview->running)
    {
      GimpAsync *running = g_object_ref (preview->running);

      /*  calls gimp_select_preview_done()  */
      gimp_waitable_wait (GIMP_WAITABLE (running));
      g_object_unref (running);
    }

  return FALSE;
}


/*  public functions  */

GimpSelectPreview *
gimp_select_preview_new (Gimp                  *gimp,
                         GimpSelectPreviewFunc  func,
                         gpointer               data)
{
  GimpSelectPreview *preview;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);
  g_return_val_if_fail (func != NULL, NULL);

  preview = g_new0 (GimpSelectPreview, 1);

  preview->ref_count = 1;
  preview->gimp      = gimp;
  preview->func      = func;
  preview->data      = data;
  preview->operation = GIMP_CHANNEL_OP_REPLACE;

  g_signal_connect (gimp, "exit",
                    G_CALLBACK (gimp_select_preview_exit),
                    preview);

  return preview;
}

/*  Never calls back after this, even when a search is still running  */
void
gimp_select_preview_free (GimpSelectPreview *preview)
{
  g_return_if_fail (preview != NULL);

  gimp_select_preview_cancel (preview);
  preview->func = NULL;

  gimp_select_preview_unref (preview);
}

/**
 * gimp_select_preview_set_image:
 * @preview: the preview
 * @reduced: (nullable): what gimp_object_finder_reduce() returned
 *
 * Sets where to search, and already does what takes the longest time.
 **/
void
gimp_select_preview_set_image (GimpSelectPreview *preview,
                               GeglBuffer        *reduced)
{
  g_return_if_fail (preview != NULL);
  g_return_if_fail (reduced == NULL || GEGL_IS_BUFFER (reduced));

  gimp_select_preview_cancel (preview);
  g_clear_object (&preview->selection);

  g_set_object (&preview->reduced, reduced);

  if (reduced)
    gimp_select_preview_start (preview, job_new (preview));
}

/**
 * gimp_select_preview_set_selection:
 * @preview:   the preview
 * @selection: (nullable): what is selected already, with the size of the
 *             reduced image. Nothing may write to it anymore.
 * @operation: what to do with it
 *
 * With a selection, the masks are what is selected in the end. Without one,
 * they are only the object.
 **/
void
gimp_select_preview_set_selection (GimpSelectPreview *preview,
                                   GeglBuffer        *selection,
                                   GimpChannelOps     operation)
{
  g_return_if_fail (preview != NULL);
  g_return_if_fail (selection == NULL || GEGL_IS_BUFFER (selection));

  g_set_object (&preview->selection, selection);
  preview->operation = operation;
}

void
gimp_select_preview_find (GimpSelectPreview *preview,
                          const GimpVector2 *points,
                          gint               n_points,
                          gdouble            stroke_width,
                          GimpObjectExtent   wanted)
{
  Job *job;

  g_return_if_fail (preview != NULL);
  g_return_if_fail (preview->reduced != NULL);
  g_return_if_fail (points != NULL && n_points > 0);

  job = job_new (preview);

  job->points       = g_memdup2 (points, n_points * sizeof (GimpVector2));
  job->n_points     = n_points;
  job->stroke_width = stroke_width;
  job->wanted       = wanted;

  gimp_select_preview_start (preview, job);
}

/*  Forgets all requests, but keeps the image  */
void
gimp_select_preview_cancel (GimpSelectPreview *preview)
{
  g_return_if_fail (preview != NULL);

  preview->generation++;
  g_clear_pointer (&preview->waiting, job_free);
}
