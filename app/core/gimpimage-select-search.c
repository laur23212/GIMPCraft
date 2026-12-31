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

/* gimpimage-select-search.c — Selects what a click or a stroke points at, on
 * another thread.
 *
 * exports: see gimpimage-select-search.h
 * used_by: app/tools/gimppaintselecttool.c, app/widgets/gimpaction.c
 * rules:   answer() and combine() run on a thread and see the selection only
 *          as the copy they get
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

/*  The first answer comes from what the network has seen in the whole image. It
 *  takes a moment, and is selected at once. Small things in large images have a
 *  better outline after a second look from close by. That takes about two
 *  seconds, so it is done when nothing else is to do, and replaces the first
 *  answer unless the user went on with something else.
 */

#include "config.h"

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gegl/gimp-gegl-mask-combine.h"

#include "gimp-parallel.h"
#include "gimpasync.h"
#include "gimpcancelable.h"
#include "gimpchannel.h"
#include "gimpchannel-select.h"
#include "gimpimage.h"
#include "gimpimage-select-search.h"
#include "gimpimage-undo.h"
#include "gimpobjectfinder.h"
#include "gimpsegmentation.h"
#include "gimpstrokereach.h"
#include "gimpwaitable.h"


#define SEARCH_KEY     "gimp-image-select-search"

#define COMPLETE_MAX   8.0  /* how much larger than the stroke what it is
                             * completed with can be                         */
#define BACKGROUND_MIN 0.4  /* what fills this much of the image is not what
                             * is missing from something selected           */


typedef struct
{
  GimpImage  *image;        /*  owns this  */

  GQueue      waiting;      /*  of questions                                  */
  GimpAsync  *running;      /*  the one that is answered now                  */

  GeglBuffer *base;         /*  the selection before all of @steps            */
  GQueue      steps;        /*  questions, answered but not looked at closely */
  gboolean    closer;       /*  whether that would help with one of them      */
  GimpAsync  *refining;

  gboolean    applying;     /*  the selection is changed from here            */
} Search;

typedef struct
{
  GimpImage  *image;        /*  weak  */

  GimpSelectQuestion **questions;     /*  the ones of the search  */
  gint                 n_questions;
  gboolean             closer;

  GeglBuffer *selection;    /*  a copy  */

  GeglBuffer *result;       /*  what to add, or the whole selection  */
  gboolean    recognized;
  gboolean    better;       /*  a second look would help  */
} Job;


static GList *busy = NULL;  /*  searches with clicks which are not answered  */


static void   search_next   (Search *search);
static void   search_refine (Search *search);
static void   search_forget (Search *search);


/*  questions  */

GimpSelectQuestion *
gimp_select_question_new (void)
{
  return g_new0 (GimpSelectQuestion, 1);
}

static void
question_free (GimpSelectQuestion *question)
{
  g_clear_object (&question->colors);
  g_clear_object (&question->reduced);
  g_clear_object (&question->stroke);
  g_clear_pointer (&question->path, g_array_unref);
  g_free (question->undo_desc);

  if (question->user_data_destroy)
    question->user_data_destroy (question->user_data);

  g_free (question);
}


/*  the work, on a thread  */

/*  Only the difference to the selection, or smooth edges which are selected twice
 *  add up to hard ones.
 */
static void
take_difference (const GimpSelectQuestion *question,
                 GeglBuffer               *selection,
                 GeglBuffer               *mask)
{
  GeglBufferIterator *iter;
  GeglRectangle       extent = *gegl_buffer_get_extent (mask);
  GeglRectangle       area   = extent;
  gboolean            subtract;

  subtract = (question->operation == GIMP_CHANNEL_OP_SUBTRACT);

  area.x += question->colors_x;
  area.y += question->colors_y;

  iter = gegl_buffer_iterator_new (mask, &extent, 0, babl_format ("Y float"),
                                   GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter, selection, &area, 0, babl_format ("Y float"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat       *found    = iter->items[0].data;
      const gfloat *selected = iter->items[1].data;

      for (gint i = 0; i < iter->length; i++)
        {
          if (subtract)
            found[i] = MAX (0.0f, selected[i] - (1.0f - found[i]));
          else
            found[i] = MAX (0.0f, found[i] - selected[i]);
        }
    }
}

/*  A click adds the object there. A stroke adds what was painted on, and the
 *  object below it as well when that is what was missing: an arm for example, but
 *  not the whole sky behind a hat. Returns what of @mask to use, or NULL.
 */
static GeglBuffer *
use_simple (const GimpSelectQuestion *question,
            GeglBuffer               *selection,
            GeglBuffer               *mask)
{
  GeglBufferIterator *iter;
  GeglRectangle       extent   = *gegl_buffer_get_extent (mask);
  GeglRectangle       area     = extent;
  gdouble             painted  = 0.0;
  gdouble             inside   = 0.0;
  gdouble             added    = 0.0;
  gdouble             selected = 0.0;
  gboolean            use;

  area.x += question->colors_x;
  area.y += question->colors_y;

  iter = gegl_buffer_iterator_new (mask, &extent, 0, babl_format ("Y float"),
                                   GEGL_ACCESS_READ, GEGL_ABYSS_NONE, 3);
  gegl_buffer_iterator_add (iter, question->stroke, &extent, 0,
                            babl_format ("Y float"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);
  gegl_buffer_iterator_add (iter, selection, &area, 0, babl_format ("Y float"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      const gfloat *object = iter->items[0].data;
      const gfloat *stroke = iter->items[1].data;
      const gfloat *old    = iter->items[2].data;

      for (gint i = 0; i < iter->length; i++)
        {
          painted  += stroke[i];
          added    += object[i];
          selected += old[i];
          inside   += stroke[i] * MIN (1.0f, object[i] + old[i]);
        }
    }

  if (question->click)
    use = (added > painted / 4.0 &&
           (selected <= 0.0 ||
            added < BACKGROUND_MIN * extent.width * extent.height));
  else
    use = (inside > painted / 2.0 &&
           (selected <= 0.0 || added < COMPLETE_MAX * painted));

  if (! use)
    {
      g_object_unref (mask);
      return NULL;
    }

  if (! question->click)
    {
      iter = gegl_buffer_iterator_new (mask, &extent, 0, babl_format ("Y float"),
                                       GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 2);
      gegl_buffer_iterator_add (iter, question->stroke, &extent, 0,
                                babl_format ("Y float"),
                                GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

      while (gegl_buffer_iterator_next (iter))
        {
          gfloat       *object = iter->items[0].data;
          const gfloat *stroke = iter->items[1].data;

          for (gint i = 0; i < iter->length; i++)
            object[i] = MAX (object[i], stroke[i]);
        }
    }

  return mask;
}

/*  what only the colors say  */
static GeglBuffer *
use_colors (const GimpSelectQuestion *question,
            GeglBuffer               *selection)
{
  GeglBuffer *nothing = NULL;
  GeglBuffer *result;

  if (question->has_bounds)
    return gimp_segmentation_select_object (question->colors, &question->bounds,
                                            question->antialias);

  /*  what is selected does not matter when it is replaced  */
  if (question->operation == GIMP_CHANNEL_OP_REPLACE ||
      question->operation == GIMP_CHANNEL_OP_INTERSECT)
    nothing = gegl_buffer_new (gegl_buffer_get_extent (selection),
                               babl_format ("Y float"));

  result = gimp_segmentation_grow_stroke (question->colors,
                                          nothing ? nothing : selection,
                                          question->colors_x,
                                          question->colors_y,
                                          question->stroke,
                                          question->operation ==
                                          GIMP_CHANNEL_OP_SUBTRACT,
                                          question->antialias);
  g_clear_object (&nothing);

  return result;
}

/*  Returns the mask to select with the operation of the question  */
static GeglBuffer *
answer (const GimpSelectQuestion *question,
        GeglBuffer               *selection,
        gboolean                  closer,
        GimpAsync                *async,
        gboolean                 *better,
        gboolean                 *recognized)
{
  GArray     *points;
  GeglBuffer *result;

  *recognized = TRUE;

  /*  with Ctrl, exactly what was painted on is taken away  */
  if (question->simple && question->operation != GIMP_CHANNEL_OP_ADD)
    return g_object_ref (question->stroke);

  points = g_array_new (FALSE, FALSE, sizeof (GimpVector2));

  if (! question->has_bounds)
    for (guint i = 0; i < question->path->len; i++)
      {
        GimpVector2 point = g_array_index (question->path, GimpVector2, i);

        point.x -= question->colors_x;
        point.y -= question->colors_y;

        g_array_append_val (points, point);
      }

  result = gimp_object_finder_find_cancelable (question->colors,
                                               question->reduced,
                                               question->has_bounds ?
                                               &question->bounds : NULL,
                                               points->len ?
                                               &g_array_index (points,
                                                               GimpVector2, 0).x :
                                               NULL,
                                               points->len,
                                               question->extent,
                                               question->antialias,
                                               &closer, async);
  g_array_unref (points);

  *better     = *better || closer;
  *recognized = (result != NULL);

  /*  this one is only the guide for the slow network  */
  if (question->best && result)
    return result;

  if (result &&
      (question->operation == GIMP_CHANNEL_OP_ADD ||
       question->operation == GIMP_CHANNEL_OP_SUBTRACT))
    take_difference (question, selection, result);

  if (! result && ! question->simple)
    result = use_colors (question, selection);

  if (result && question->limit)
    gimp_stroke_reach_limit (question->colors, question->stroke,
                             question->size, result);

  if (result && question->simple)
    result = use_simple (question, selection, result);

  return result ? result : g_object_ref (question->stroke);
}

static void
job_free (Job *job)
{
  g_clear_weak_pointer (&job->image);
  g_clear_object (&job->selection);
  g_clear_object (&job->result);
  g_free (job->questions);
  g_free (job);
}

static void
job_run (GimpAsync *async,
         gpointer   data)
{
  Job *job = data;

  if (! job->closer)
    {
      job->result = answer (job->questions[0], job->selection, FALSE, async,
                            &job->better, &job->recognized);
    }
  else
    {
      GeglBuffer *selection = job->selection;

      for (gint i = 0; i < job->n_questions; i++)
        {
          const GimpSelectQuestion *question = job->questions[i];
          GeglBuffer               *mask;

          if (gimp_async_is_canceled (async))
            break;

          mask = answer (question, selection, TRUE, async,
                         &job->better, &job->recognized);

          if (question->operation == GIMP_CHANNEL_OP_REPLACE)
            gegl_buffer_clear (selection, NULL);

          gimp_gegl_mask_combine_buffer (selection, mask,
                                         question->operation ==
                                         GIMP_CHANNEL_OP_REPLACE ?
                                         GIMP_CHANNEL_OP_ADD :
                                         question->operation,
                                         question->colors_x,
                                         question->colors_y);
          g_object_unref (mask);
        }

      job->result = g_object_ref (selection);
    }

  if (gimp_async_is_canceled (async))
    gimp_async_abort (async);
  else
    gimp_async_finish (async, NULL);
}

static Job *
job_new (Search   *search,
         gboolean  closer)
{
  GimpChannel *mask = gimp_image_get_mask (search->image);
  Job         *job  = g_new0 (Job, 1);

  g_set_weak_pointer (&job->image, search->image);
  job->closer = closer;

  /*  copies share what is not changed  */
  job->selection =
    gegl_buffer_dup (closer ?
                     search->base :
                     gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)));

  return job;
}


/*  the main thread  */

static void
search_mask_changed (GimpImage *image,
                     Search    *search)
{
  if (! search->applying)
    search_forget (search);
}

static void
search_dirty (GimpImage     *image,
              GimpDirtyMask  dirty_mask,
              Search        *search)
{
  if (! search->applying && (dirty_mask & ~GIMP_DIRTY_SELECTION))
    search_forget (search);
}

static void
search_free (Search *search)
{
  /*  only called when the image goes away, and its signals with it  */
  busy = g_list_remove (busy, search);

  /*  they have what they need, and drop it when they see that the image is
   *  gone
   */
  if (search->running)
    {
      gimp_async_cancel_and_wait (search->running);
      g_clear_object (&search->running);
    }

  search_forget (search);

  g_queue_clear_full (&search->waiting, (GDestroyNotify) question_free);
  g_free (search);
}

static Search *
search_get (GimpImage *image,
            gboolean   create)
{
  Search *search = g_object_get_data (G_OBJECT (image), SEARCH_KEY);

  if (! search && create)
    {
      search = g_new0 (Search, 1);

      search->image = image;

      g_signal_connect (image, "mask-changed",
                        G_CALLBACK (search_mask_changed), search);
      g_signal_connect (image, "dirty",
                        G_CALLBACK (search_dirty), search);
      g_signal_connect (image, "clean",
                        G_CALLBACK (search_dirty), search);

      g_object_set_data_full (G_OBJECT (image), SEARCH_KEY, search,
                              (GDestroyNotify) search_free);
    }

  return search;
}

/*  Something else is selected now, or the image is another one  */
static void
search_forget (Search *search)
{
  if (search->refining)
    {
      GimpAsync *refining = g_steal_pointer (&search->refining);

      /*  it uses the steps  */
      gimp_async_cancel_and_wait (refining);
      g_object_unref (refining);
    }

  g_queue_clear_full (&search->steps, (GDestroyNotify) question_free);
  g_clear_object (&search->base);
  search->closer = FALSE;
}

static void
search_apply (Search         *search,
              const gchar    *undo_desc,
              GeglBuffer     *result,
              gint            x,
              gint            y,
              GimpChannelOps  operation)
{
  search->applying = TRUE;

  gimp_channel_select_buffer (gimp_image_get_mask (search->image),
                              undo_desc, result, x, y, operation,
                              FALSE, 0.0, 0.0);
  gimp_image_flush (search->image);

  search->applying = FALSE;
}

static void
search_refined (GimpAsync *async,
                gpointer   data)
{
  Job    *job    = data;
  Search *search = job->image ? search_get (job->image, FALSE) : NULL;

  if (search && search->refining == async)
    {
      g_clear_object (&search->refining);

      if (gimp_async_is_finished (async) && ! gimp_async_is_canceled (async))
        {
          /*  the step of the first answer brings back what was before it  */
          gimp_image_undo_freeze (search->image);
          search_apply (search, "", job->result, 0, 0, GIMP_CHANNEL_OP_REPLACE);
          gimp_image_undo_thaw (search->image);

          search_forget (search);
        }
    }

  job_free (job);
}

/*  Looks from close by at everything since @base  */
static void
search_refine (Search *search)
{
  Job   *job;
  GList *list;
  gint   i = 0;

  if (! search->closer || search->refining || ! search->base)
    return;

  job = job_new (search, TRUE);

  job->n_questions = search->steps.length;
  job->questions   = g_new (GimpSelectQuestion *, job->n_questions);

  for (list = search->steps.head; list; list = list->next)
    job->questions[i++] = list->data;

  search->refining = gimp_parallel_run_async_independent (job_run, job);
  gimp_async_add_callback (search->refining, search_refined, job);
}

static void
search_answered (GimpAsync *async,
                 gpointer   data)
{
  Job                *job    = data;
  Search             *search = job->image ? search_get (job->image, FALSE) : NULL;
  GimpSelectQuestion *question;
  gboolean            keep   = FALSE;

  if (! search || search->running != async)
    {
      job_free (job);
      return;
    }

  g_clear_object (&search->running);
  question = g_queue_pop_head (&search->waiting);

  if (gimp_async_is_finished (async) && job->result)
    {
      gboolean best = (question->best && job->recognized);

      if (! best)
        {
          if (! search->base)
            search->base = g_object_ref (job->selection);

          search_apply (search, question->undo_desc, job->result,
                        question->colors_x, question->colors_y,
                        question->operation);

          search->closer |= job->better;
          keep            = TRUE;
        }

      if (question->func)
        question->func (search->image, question, best ? job->result : NULL,
                        job->recognized, question->user_data);
    }

  if (keep && search->base)
    g_queue_push_tail (&search->steps, question);
  else
    question_free (question);

  if (search->base && ! search->closer)
    search_forget (search);

  job_free (job);

  search_next (search);
}

static void
search_next (Search *search)
{
  Job *job;

  if (search->running)
    return;

  if (g_queue_is_empty (&search->waiting))
    {
      busy = g_list_remove (busy, search);

      search_refine (search);
      return;
    }

  job = job_new (search, FALSE);

  job->n_questions  = 1;
  job->questions    = g_new (GimpSelectQuestion *, 1);
  job->questions[0] = search->waiting.head->data;

  search->running = gimp_parallel_run_async_independent (job_run, job);
  gimp_async_add_callback (search->running, search_answered, job);
}


/*  public functions  */

void
gimp_image_select_search (GimpImage          *image,
                          GimpSelectQuestion *question)
{
  Search *search;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (question != NULL);
  g_return_if_fail (GEGL_IS_BUFFER (question->colors));
  g_return_if_fail (GEGL_IS_BUFFER (question->stroke));
  g_return_if_fail (question->path != NULL);

  search = search_get (image, TRUE);

  /*  what it found from close by so far is remembered, it goes on later  */
  if (search->refining)
    {
      GimpAsync *refining = g_steal_pointer (&search->refining);

      gimp_async_cancel_and_wait (refining);
      g_object_unref (refining);
    }

  if (! g_list_find (busy, search))
    busy = g_list_prepend (busy, search);

  g_queue_push_tail (&search->waiting, question);

  search_next (search);
}

gboolean
gimp_image_select_search_is_busy (GimpImage *image)
{
  Search *search;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  search = search_get (image, FALSE);

  return search && search->running;
}

void
gimp_select_search_finish (void)
{
  while (busy)
    {
      Search    *search  = busy->data;
      GimpAsync *running = search->running;

      if (! running)
        {
          busy = g_list_remove (busy, search);
          continue;
        }

      /*  calls search_answered()  */
      g_object_ref (running);
      gimp_waitable_wait (GIMP_WAITABLE (running));
      g_object_unref (running);
    }
}

void
gimp_image_select_search_finish_all (GimpImage *image)
{
  Search *search;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  gimp_select_search_finish ();

  search = search_get (image, FALSE);

  if (search && search->refining)
    {
      GimpAsync *refining = g_object_ref (search->refining);

      gimp_waitable_wait (GIMP_WAITABLE (refining));
      g_object_unref (refining);
    }
}
