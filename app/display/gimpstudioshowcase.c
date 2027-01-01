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

/* gimpstudioshowcase.c — "Replace": another picture in the place of this one.
 *
 * exports: see gimpstudioshowcase.h
 * used_by: app/display/gimpstudiobar.c (the button, and the tools afterwards),
 *          app/display/gimpstudiopages.c (a click on a picture)
 * related: app/core/gimpimage-showcase.c — makes the new picture look like the
 *          old one
 * rules:   One at a time. The picture is there at once, the subject is searched
 *          while it can be seen. Everything is one step to undo.
 *          What takes longer than a moment runs in a thread, the last wish wins.
 *          "Effects" also opens this for a picture that was replaced earlier:
 *          its photo is still in the layer. Nothing is drawn until something is
 *          changed.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | replace pictures | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "gegl/gimp-gegl-apply-operation.h"

#include "core/gimp.h"
#include "core/gimp-parallel.h"
#include "core/gimpasync.h"
#include "core/gimpcancelable.h"
#include "core/gimpcontext.h"
#include "core/gimpcontainer.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-filters.h"
#include "core/gimpdrawablefilter.h"
#include "core/gimpfacefinder.h"
#include "core/gimpimage.h"
#include "core/gimpimage-showcase.h"
#include "core/gimpimage-undo.h"
#include "core/gimpimage-undo-push.h"
#include "core/gimplayer.h"
#include "core/gimplist.h"
#include "core/gimpsubjectfinder.h"
#include "core/gimpundo.h"
#include "core/gimpundostack.h"

#include "file/file-open.h"

#include "widgets/gimpdesigns.h"

#include "gimpeasypanel.h"
#include "gimpeasywidgets.h"
#include "gimpstudiopages.h"
#include "gimpstudioshowcase.h"

#include "gimp-intl.h"


#define MAX_SIZE     2600   /*  a larger photo only makes everything slow  */
#define PREVIEW_SIZE 92


typedef enum
{
  STATE_CHOOSE,     /*  no new picture yet     */
  STATE_CUTTING,    /*  the subject is searched  */
  STATE_READY
} State;

typedef struct
{
  GimpContext  *context;
  GimpImage    *image;       /*  weak  */
  GimpLayer    *layer;       /*  weak  */
  State         state;

  GimpShowcase  was;         /*  the old picture  */
  GimpShowcase  now;

  GeglBuffer   *photo;
  GeglBuffer   *mask;
  gchar        *name;
  gboolean      kept;        /*  the photo is in the layer already  */
  gboolean      reopened;    /*  it was replaced earlier            */
  gboolean      edited;      /*  and changed since then             */
  gboolean      show_effects;
  gboolean      placed;      /*  the part was chosen by the user  */

  GimpAsync    *finding;
  GimpAsync    *rendering;
  gboolean      again;       /*  something changed since that began  */

  GimpUndo     *undo;        /*  not owned, only to compare  */
  gboolean      applying;
} Session;

typedef struct
{
  GeglBuffer   *photo;
  GeglBuffer   *mask;
  GimpShowcase  look;
  gboolean      pack;
  GBytes       *packed;
  GeglBuffer   *result;
  gint          x;
  gint          y;
} RenderJob;

typedef struct
{
  GtkWidget *panel;
  GtkWidget *hint;
  GtkWidget *another;
  GtkWidget *cut_out;
  GtkWidget *whole;
  GtkWidget *looks;
  GtkWidget *looks_label;
  GtkWidget *checks;        /*  one for each effect of the design  */
  GtkWidget *edited;
  GtkWidget *grid;
  GtkWidget *place;
  GtkWidget *sliders[3];
  GtkWidget *spinner;
  GtkWidget *done;
  gboolean   updating;
} Tools;

typedef struct
{
  GObject                *owner;
  GimpStudioShowcaseFunc  func;
  gpointer                data;
} Watcher;


static Session *session  = NULL;
static GList   *watchers = NULL;


static void   showcase_render (void);


/*  who wants to know  */

static void
showcase_changed (void)
{
  GList *list = watchers;

  while (list)
    {
      Watcher *watcher = list->data;

      list = g_list_next (list);
      watcher->func (watcher->data);
    }
}

static void
showcase_owner_gone (gpointer  data,
                     GObject  *owner)
{
  watchers = g_list_remove (watchers, data);
  g_free (data);
}

void
gimp_studio_showcase_watch (GObject                *owner,
                            GimpStudioShowcaseFunc  func,
                            gpointer                data)
{
  Watcher *watcher = g_new0 (Watcher, 1);

  watcher->owner = owner;
  watcher->func  = func;
  watcher->data  = data;

  watchers = g_list_append (watchers, watcher);
  g_object_weak_ref (owner, showcase_owner_gone, watcher);
}


/*  begin and end  */

static void
showcase_cancel (GimpAsync **async)
{
  if (*async)
    {
      gimp_cancelable_cancel (GIMP_CANCELABLE (*async));
      g_clear_object (async);
    }
}

/*  Another layer was chosen, or undo took the new picture away  */
static void
showcase_check (void)
{
  GList *layers;

  if (! session || session->applying)
    return;

  layers = session->image ? gimp_image_get_selected_layers (session->image) : NULL;

  if (! session->layer                                      ||
      ! gimp_item_is_attached (GIMP_ITEM (session->layer))  ||
      ! layers || layers->next                              ||
      layers->data != session->layer                        ||
      gimp_context_get_image (session->context) != session->image)
    gimp_studio_showcase_stop ();
}

static void
showcase_undo_event (GimpImage     *image,
                     GimpUndoEvent  event,
                     GimpUndo      *undo)
{
  if (session && ! session->applying &&
      (event == GIMP_UNDO_EVENT_UNDO || event == GIMP_UNDO_EVENT_REDO))
    gimp_studio_showcase_stop ();
}

void
gimp_studio_showcase_stop (void)
{
  Session *old = g_steal_pointer (&session);

  if (! old)
    return;

  showcase_cancel (&old->finding);
  showcase_cancel (&old->rendering);

  if (old->image)
    {
      g_signal_handlers_disconnect_by_func (old->image, showcase_check, NULL);
      g_signal_handlers_disconnect_by_func (old->image, showcase_undo_event, NULL);
    }
  g_signal_handlers_disconnect_by_func (old->context, showcase_check, NULL);

  g_clear_weak_pointer (&old->image);
  g_clear_weak_pointer (&old->layer);
  g_clear_object (&old->photo);
  g_clear_object (&old->mask);
  g_object_unref (old->context);
  g_free (old->name);
  g_free (old);

  showcase_changed ();
}

gboolean
gimp_studio_showcase_is_active (GimpImage *image)
{
  return session && image && session->image == image;
}

void
gimp_studio_showcase_start (GimpContext *context,
                            GimpLayer   *layer)
{
  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (GIMP_IS_LAYER (layer));

  gimp_studio_showcase_stop ();

  session = g_new0 (Session, 1);

  session->context = g_object_ref (context);
  g_set_weak_pointer (&session->layer, layer);
  g_set_weak_pointer (&session->image, gimp_item_get_image (GIMP_ITEM (layer)));

  gimp_showcase_examine (layer, &session->was);
  session->now = session->was;

  g_signal_connect_data (session->image, "selected-layers-changed",
                         G_CALLBACK (showcase_check), NULL, NULL,
                         G_CONNECT_SWAPPED);
  g_signal_connect (session->image, "undo-event",
                    G_CALLBACK (showcase_undo_event), NULL);
  g_signal_connect_data (context, "image-changed",
                         G_CALLBACK (showcase_check), NULL, NULL,
                         G_CONNECT_SWAPPED | G_CONNECT_AFTER);

  showcase_changed ();
}

/*  The look of a picture that was replaced earlier  */
void
gimp_studio_showcase_reopen (GimpContext *context,
                             GimpLayer   *layer)
{
  GeglBuffer *photo;

  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (GIMP_IS_LAYER (layer));

  photo = gimp_showcase_get_photo (layer);

  if (! photo)
    return;

  gimp_studio_showcase_start (context, layer);

  session->photo        = photo;
  session->state        = STATE_READY;
  session->kept         = TRUE;
  session->reopened     = TRUE;
  session->placed       = TRUE;
  session->show_effects = TRUE;

  gimp_showcase_get_now (layer, photo, &session->now, &session->edited);

  showcase_changed ();
}


/*  the new picture  */

static void
render_job_free (RenderJob *job)
{
  g_clear_pointer (&job->packed, g_bytes_unref);
  g_clear_object (&job->photo);
  g_clear_object (&job->mask);
  g_clear_object (&job->result);
  g_free (job);
}

static void
showcase_render_thread (GimpAsync *async,
                        gpointer   data)
{
  RenderJob *job = data;

  job->result = gimp_showcase_render (job->photo, job->mask, &job->look,
                                      &job->x, &job->y);
  if (job->pack)
    job->packed = gimp_showcase_pack_photo (job->photo);

  gimp_async_finish_full (async, job, (GDestroyNotify) render_job_free);
}

static void
showcase_rendered (GimpAsync *async,
                   gpointer   data)
{
  RenderJob *job;
  gboolean   first;

  if (! session || session->rendering != async)
    return;

  g_clear_object (&session->rendering);

  if (! gimp_async_is_finished (async) || ! session->layer)
    return;

  job   = gimp_async_get_result (async);
  first = (! session->undo ||
           gimp_undo_stack_peek (gimp_image_get_undo_stack (session->image)) !=
           session->undo);

  session->applying = TRUE;

  /*  another photo may have been chosen while this one was drawn  */
  gimp_showcase_apply (session->layer, &session->was, &job->look,
                       job->packed, job->result,
                       job->x, job->y, session->name, first);
  if (job->packed && job->photo == session->photo)
    session->kept = TRUE;
  if (first)
    session->undo = gimp_undo_stack_peek (gimp_image_get_undo_stack (session->image));

  gimp_image_flush (session->image);
  session->applying = FALSE;

  if (session->again)
    showcase_render ();

  showcase_changed ();
}

static void
showcase_render (void)
{
  RenderJob *job;

  if (! session || ! session->photo || ! session->layer)
    return;

  if (session->rendering)
    {
      session->again = TRUE;
      return;
    }

  session->again = FALSE;

  /*  it may have been moved or resized with its handles  */
  if (session->undo && ! session->was.whole)
    {
      gimp_showcase_examine (session->layer, &session->was);
      session->now.box    = session->was.box;
    }

  job = g_new0 (RenderJob, 1);
  job->photo = g_object_ref (session->photo);
  job->mask  = session->mask ? g_object_ref (session->mask) : NULL;
  job->look  = session->now;
  job->pack  = ! session->kept;

  session->rendering = gimp_parallel_run_async_independent (showcase_render_thread,
                                                            job);
  gimp_async_add_callback (session->rendering, showcase_rendered, NULL);
}

static void
showcase_reset_place (void)
{
  session->now.zoom = 1.0;
  session->now.x    = 0.0;
  session->now.y    = 0.0;
}

/*  A narrow place shows a part of a photo: the eyes, if there are some  */
static void
showcase_find_place (void)
{
  const GimpShowcase *s      = &session->now;
  gint                width  = gegl_buffer_get_width  (session->photo);
  gint                height = gegl_buffer_get_height (session->photo);
  gdouble             scale  = MAX ((gdouble) s->box.width  / width,
                                    (gdouble) s->box.height / height);
  gdouble             free_x = width  - s->box.width  / scale;
  gdouble             free_y = height - s->box.height / scale;
  gdouble             x      = width  / 2.0;
  gdouble             y      = height / 2.0;
  gboolean            found  = FALSE;
  GArray             *faces;

  if (session->placed || MAX (free_x / width, free_y / height) < 0.08)
    return;

  faces = (gimp_face_finder_is_available () ?
           gimp_face_finder_find (session->photo) : NULL);

  if (faces && faces->len)
    {
      gdouble sum_x = 0.0, sum_y = 0.0;
      guint   i;

      for (i = 0; i < faces->len; i++)
        {
          const GimpFace *face = &g_array_index (faces, GimpFace, i);

          sum_x += (face->iris[0][0] + face->iris[1][0]) / 2.0;
          sum_y += (face->iris[0][1] + face->iris[1][1]) / 2.0;
        }

      x     = sum_x / faces->len;
      y     = sum_y / faces->len;
      found = TRUE;
    }
  else if (session->mask)
    {
      /*  An animal: the head is at the top. Something small fits as a whole  */
      GeglBuffer *mask  = session->mask;
      gfloat     *small = g_new (gfloat, 64 * 64);
      gint        x0 = 64, y0 = 64, x1 = 0, y1 = 0, px, py;

      for (py = 0; py < 64; py++)
        for (px = 0; px < 64; px++)
          {
            gegl_buffer_get (mask,
                             GEGL_RECTANGLE (px * width / 64, py * height / 64, 1, 1),
                             1.0, babl_format ("Y float"), small + py * 64 + px,
                             GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
            if (small[py * 64 + px] > 0.5f)
              {
                x0 = MIN (x0, px); x1 = MAX (x1, px + 1);
                y0 = MIN (y0, py); y1 = MAX (y1, py + 1);
              }
          }
      g_free (small);

      if (x1 > x0 && y1 > y0)
        {
          gdouble high = (y1 - y0) * height / 64.0;

          x = (x0 + x1) * width / 128.0;
          y = y0 * height / 64.0 +
              (high > s->box.height / scale ? 0.3 * high : 0.5 * high);
          found = TRUE;
        }
    }

  if (faces)
    g_array_unref (faces);

  if (found)
    {
      if (free_x > 1.0)
        session->now.x = CLAMP ((x - width / 2.0) / (free_x / 2.0), -1.0, 1.0);
      if (free_y > 1.0)
        session->now.y = CLAMP ((y - height / 2.0) / (free_y / 2.0), -1.0, 1.0);
    }
}

/*  The first answer comes in a second. Hair and fur look better after this one  */
static void
showcase_found_finer (GimpAsync *async,
                      gpointer   data)
{
  const GimpSubjectResult *result;

  if (! session || session->finding != async)
    return;

  g_clear_object (&session->finding);

  if (! gimp_async_is_finished (async))
    return;

  result = gimp_async_get_result (async);

  if (result->status == GIMP_SUBJECT_FOUND && result->mask &&
      gimp_subject_finder_is_same (result->mask, session->mask, 0, 0))
    {
      g_set_object (&session->mask, result->mask);

      if (session->now.cut_out)
        showcase_render ();
    }
}

static void
showcase_found (GimpAsync *async,
                gpointer   data)
{
  const GimpSubjectResult *result;

  if (! session || session->finding != async)
    return;

  g_clear_object (&session->finding);
  session->state = STATE_READY;

  if (gimp_async_is_finished (async))
    {
      result = gimp_async_get_result (async);

      if (result->status == GIMP_SUBJECT_FOUND && result->mask)
        {
          gchar *model = gimp_subject_finder_get_model ();

          g_set_object (&session->mask, result->mask);

          if (result->better && model)
            {
              session->finding =
                gimp_subject_finder_find_async (session->photo, NULL, model,
                                                FALSE, NULL);
              gimp_async_add_callback (session->finding,
                                       showcase_found_finer, NULL);
            }

          g_free (model);
        }
      else
        {
          /*  the whole photo is there already, it can stay like that  */
          session->now.cut_out = FALSE;
        }
    }

  if (! session->now.cut_out)
    showcase_find_place ();
  else if (! session->placed)
    showcase_reset_place ();

  showcase_render ();
  showcase_changed ();
}

static void
showcase_find (void)
{
  gchar *model;

  if (session->mask || session->finding || ! session->photo)
    return;

  if (! gimp_subject_finder_is_supported ())
    {
      session->now.cut_out = FALSE;
      return;
    }

  model = gimp_subject_finder_get_place ();

  session->state   = STATE_CUTTING;
  session->finding = gimp_subject_finder_find_first_async (session->photo, model,
                                                           FALSE);
  g_free (model);

  gimp_async_add_callback (session->finding, showcase_found, NULL);
}

/*  Something was changed in the bar  */
static void
showcase_update (void)
{
  if (session->now.cut_out)
    {
      showcase_find ();

      /*  It is cut out already. The whole photo would only flash up until the
       *  subject is found again, that draws it
       */
      if (session->reopened && session->state == STATE_CUTTING)
        {
          showcase_changed ();
          return;
        }
    }

  showcase_render ();
  showcase_changed ();
}

static void
showcase_set_style (GimpShowcaseStyle style)
{
  session->now.style = style;

  /*  these two are nothing without the outline  */
  if (style == GIMP_SHOWCASE_SHAPE || style == GIMP_SHOWCASE_STICKER)
    session->now.cut_out = TRUE;
}

static void
showcase_set_cut_out (gboolean cut_out)
{
  if (session->now.cut_out == cut_out)
    return;

  session->now.cut_out = cut_out;
  session->placed      = FALSE;

  showcase_reset_place ();

  if (! cut_out)
    {
      if (session->now.style == GIMP_SHOWCASE_STICKER ||
          session->now.style == GIMP_SHOWCASE_SHAPE)
        session->now.style = GIMP_SHOWCASE_PLAIN;

      showcase_find_place ();
    }
}

/*  Like a shadow. These belong to the layer, not to the pixels. Free the list  */
static GList *
showcase_get_filters (void)
{
  GList *filters = NULL;
  GList *list;

  if (! session || ! session->layer)
    return NULL;

  for (list = GIMP_LIST (gimp_drawable_get_filters (GIMP_DRAWABLE (session->layer)))->queue->head;
       list;
       list = g_list_next (list))
    if (GIMP_IS_DRAWABLE_FILTER (list->data) &&
        ! gimp_drawable_filter_get_temporary (list->data))
      filters = g_list_prepend (filters, list->data);

  return filters;
}

static void
showcase_set_filter (GimpFilter *filter,
                     gboolean    active)
{
  GimpDrawable *drawable = GIMP_DRAWABLE (session->layer);

  if (gimp_filter_get_active (filter) == active)
    return;

  gimp_image_undo_push_filter_visibility (session->image, _("Filter visibility"),
                                          drawable,
                                          GIMP_DRAWABLE_FILTER (filter));
  gimp_filter_set_active (filter, active);

  gimp_drawable_update (drawable, 0, 0, -1, -1);
  gimp_image_flush (session->image);
}

gboolean
gimp_studio_showcase_take (GimpContext *context,
                           GFile       *file)
{
  GimpPDBStatusType  status;
  GError            *error = NULL;
  GList             *layers;
  GeglBuffer        *buffer;
  GimpLayer         *layer;
  gint               width, height;
  gdouble            scale;
  gchar             *base;
  gchar             *dot;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), FALSE);
  g_return_val_if_fail (G_IS_FILE (file), FALSE);

  if (! session || gimp_context_get_image (context) != session->image)
    return FALSE;

  gimp_set_busy (context->gimp);
  layers = file_open_layers (context->gimp, context, NULL,
                             session->image, TRUE, FALSE,
                             file, GIMP_RUN_NONINTERACTIVE, NULL,
                             &status, &error);
  gimp_unset_busy (context->gimp);

  if (! layers)
    {
      gimp_message (context->gimp, NULL, GIMP_MESSAGE_ERROR,
                    _("This picture could not be opened: %s"),
                    error ? error->message : "");
      g_clear_error (&error);
      return TRUE;
    }

  layer = layers->data;
  g_object_ref_sink (layer);
  g_list_free (layers);

  buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (layer));
  width  = gegl_buffer_get_width  (buffer);
  height = gegl_buffer_get_height (buffer);
  scale  = MIN (1.0, (gdouble) MAX_SIZE / MAX (width, height));

  showcase_cancel (&session->finding);
  g_clear_object (&session->mask);
  g_clear_object (&session->photo);

  if (scale < 1.0)
    {
      gint w = MAX (1, RINT (width  * scale));
      gint h = MAX (1, RINT (height * scale));

      session->photo = gegl_buffer_new (GEGL_RECTANGLE (0, 0, w, h),
                                        babl_format_with_space ("R'G'B'A u8",
                                                                gegl_buffer_get_format (buffer)));
      gimp_gegl_apply_scale (buffer, NULL, NULL, session->photo,
                             GIMP_INTERPOLATION_LINEAR,
                             (gdouble) w / width, (gdouble) h / height);
    }
  else
    {
      session->photo = gegl_buffer_dup (buffer);
    }
  g_object_unref (layer);

  base = g_file_get_basename (file);
  dot  = strrchr (base, '.');
  if (dot && dot != base)
    *dot = '\0';
  g_free (session->name);
  session->name = g_filename_display_name (base);
  g_free (base);

  session->state    = STATE_READY;
  session->placed   = FALSE;
  session->kept     = FALSE;
  session->reopened = FALSE;
  session->edited   = FALSE;
  showcase_reset_place ();

  /*  a wish of before this picture counts, if it is the second one  */
  if (session->now.cut_out)
    showcase_find ();
  else
    showcase_find_place ();

  showcase_render ();
  showcase_changed ();

  return TRUE;
}


/*  the widgets  */

GtkWidget *
gimp_studio_showcase_note_new (void)
{
  GtkWidget *label = gimp_easy_label_new (_("Click a picture. It takes the place of "
                                            "the one in the design, and gets the "
                                            "same look. You can change that "
                                            "under Effects."), "page-text");

  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "studio-note");
  gtk_widget_set_no_show_all (label, TRUE);

  return label;
}

static const gchar *
look_get_title (GimpShowcaseStyle style)
{
  switch (style)
    {
    case GIMP_SHOWCASE_PLAIN:   return _("As it is");
    case GIMP_SHOWCASE_MONO:    return _("Black and white");
    case GIMP_SHOWCASE_DOTS:    return _("Newspaper");
    case GIMP_SHOWCASE_DUO:     return _("Two colors");
    case GIMP_SHOWCASE_COPY:    return _("Photocopy");
    case GIMP_SHOWCASE_SHAPE:   return _("Shadow play");
    case GIMP_SHOWCASE_STICKER: return _("Paper sticker");
    case GIMP_SHOWCASE_POP:     return _("Pop art");
    default:                    return "";
    }
}

static void
tools_look_clicked (GtkWidget *button,
                    Tools     *tools)
{
  if (! session || tools->updating)
    return;

  showcase_set_style (GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                          "style")));
  showcase_update ();
}

static void
tools_style_toggled (GtkToggleButton *button,
                     Tools           *tools)
{
  if (! session || tools->updating)
    return;

  showcase_set_style (gtk_toggle_button_get_active (button) ?
                      session->was.style : GIMP_SHOWCASE_PLAIN);
  showcase_update ();
}

static void
tools_cut_out_toggled (GtkToggleButton *button,
                       Tools           *tools)
{
  if (! session || tools->updating)
    return;

  showcase_set_cut_out (gtk_toggle_button_get_active (button));
  showcase_update ();
}

static void
tools_filter_toggled (GtkToggleButton *button,
                      Tools           *tools)
{
  GimpFilter *filter = g_object_get_data (G_OBJECT (button), "filter");

  if (! session || ! session->layer || tools->updating)
    return;

  showcase_set_filter (filter, gtk_toggle_button_get_active (button));
  showcase_changed ();
}

/*  all of them on, or all of them off  */
static void
tools_all_clicked (GtkWidget *button,
                   Tools     *tools)
{
  gboolean  active = g_object_get_data (G_OBJECT (button), "active") != NULL;
  GList    *filters;
  GList    *list;

  if (! session || ! session->layer)
    return;

  filters = showcase_get_filters ();
  for (list = filters; list; list = g_list_next (list))
    showcase_set_filter (list->data, active);
  g_list_free (filters);

  showcase_set_cut_out (active && session->was.cut_out);
  showcase_set_style (active ? session->was.style : GIMP_SHOWCASE_PLAIN);
  showcase_update ();
}

static GtkWidget *
tools_check_new (Tools       *tools,
                 const gchar *text,
                 const gchar *kind,
                 GCallback    callback)
{
  GtkWidget *check = gtk_check_button_new_with_label (text);

  gtk_widget_set_can_focus (check, FALSE);
  g_object_set_data (G_OBJECT (check), "kind", (gpointer) kind);
  g_signal_connect (check, "toggled", callback, tools);
  gtk_box_pack_start (GTK_BOX (tools->checks), check, FALSE, FALSE, 0);

  return check;
}

/*  What the design does to its picture. Each of it can be taken away  */
static void
tools_checks_fill (Tools *tools)
{
  GList    *filters;
  GList    *list;
  gboolean  any;

  gtk_container_foreach (GTK_CONTAINER (tools->checks),
                         (GtkCallback) gtk_widget_destroy, NULL);

  if (session->was.style != GIMP_SHOWCASE_PLAIN)
    tools_check_new (tools, look_get_title (session->was.style), "style",
                     G_CALLBACK (tools_style_toggled));

  if (session->was.cut_out)
    tools_check_new (tools, _("Only the subject"), "cut-out",
                     G_CALLBACK (tools_cut_out_toggled));

  filters = showcase_get_filters ();
  any     = (filters || session->was.cut_out ||
             session->was.style != GIMP_SHOWCASE_PLAIN);
  for (list = filters; list; list = g_list_next (list))
    {
      const gchar *name = gimp_object_get_name (list->data);
      GtkWidget   *check;

      /*  the templates were made in English  */
      check = tools_check_new (tools, name && *name ? gettext (name) : _("Effect"),
                               "filter", G_CALLBACK (tools_filter_toggled));
      g_object_set_data_full (G_OBJECT (check), "filter",
                              g_object_ref (list->data), g_object_unref);
    }
  g_list_free (filters);

  if (! any)
    {
      gtk_box_pack_start (GTK_BOX (tools->checks),
                          gimp_easy_label_new (_("The design does not change its "
                                                 "picture."), "page-text"),
                          FALSE, FALSE, 0);
    }
  else
    {
      GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
      GtkWidget *button;

      gtk_widget_set_margin_top (row, 4);
      gtk_box_pack_start (GTK_BOX (tools->checks), row, FALSE, FALSE, 0);

      button = gtk_button_new_with_label (_("Remove all"));
      gtk_style_context_add_class (gtk_widget_get_style_context (button), "framed");
      gtk_widget_set_tooltip_text (button, _("Only your photo, as it is"));
      g_signal_connect (button, "clicked", G_CALLBACK (tools_all_clicked), tools);
      gtk_box_pack_start (GTK_BOX (row), button, TRUE, TRUE, 0);

      button = gtk_button_new_with_label (_("As in the design"));
      gtk_style_context_add_class (gtk_widget_get_style_context (button), "framed");
      g_object_set_data (G_OBJECT (button), "active", GINT_TO_POINTER (TRUE));
      g_signal_connect (button, "clicked", G_CALLBACK (tools_all_clicked), tools);
      gtk_box_pack_start (GTK_BOX (row), button, TRUE, TRUE, 0);
    }

  gtk_widget_show_all (tools->checks);
  gtk_widget_set_visible (tools->edited, session->edited);
}

/*  How many effects the picture has now, and which  */
static void
tools_effects_sync (Tools *tools)
{
  GList *filters = showcase_get_filters ();
  GList *list;
  gint   n       = 0;
  gchar *text;

  for (list = filters; list; list = g_list_next (list))
    n += gimp_filter_get_active (list->data);
  g_list_free (filters);

  n += session->now.style != GIMP_SHOWCASE_PLAIN;
  n += session->now.cut_out;

  text = n ? g_strdup_printf ("%s (%d)", _("Effects"), n) : g_strdup (_("Effects"));
  gtk_label_set_text (GTK_LABEL (tools->looks_label), text);
  g_free (text);

  list = gtk_container_get_children (GTK_CONTAINER (tools->checks));
  for (; list; list = g_list_delete_link (list, list))
    {
      const gchar *kind   = g_object_get_data (list->data, "kind");
      gboolean     active = FALSE;

      if (! kind)
        continue;

      if (! strcmp (kind, "style"))
        active = session->now.style == session->was.style;
      else if (! strcmp (kind, "cut-out"))
        active = session->now.cut_out;
      else
        active = gimp_filter_get_active (g_object_get_data (list->data, "filter"));

      gtk_toggle_button_set_active (list->data, active);
    }

  list = gtk_container_get_children (GTK_CONTAINER (tools->grid));
  for (; list; list = g_list_delete_link (list, list))
    gtk_toggle_button_set_active (list->data,
                                  GPOINTER_TO_INT (g_object_get_data (list->data,
                                                                      "style")) ==
                                  session->now.style);
}

/*  How the new picture would look like  */
static void
tools_looks_shown (GtkWidget *popover,
                   Tools     *tools)
{
  GeglBuffer *photo;
  GeglBuffer *mask = NULL;
  gint        width, height, w, h, i;
  gdouble     scale;

  gtk_container_foreach (GTK_CONTAINER (tools->grid),
                         (GtkCallback) gtk_widget_destroy, NULL);

  if (! session || ! session->photo)
    return;

  tools_checks_fill (tools);

  /*  one small copy, for all of them  */
  width  = gegl_buffer_get_width  (session->photo);
  height = gegl_buffer_get_height (session->photo);
  scale  = MIN (1.0, 2.5 * PREVIEW_SIZE / MIN (width, height));
  w      = MAX (1, RINT (width  * scale));
  h      = MAX (1, RINT (height * scale));

  photo = gegl_buffer_new (GEGL_RECTANGLE (0, 0, w, h),
                           gegl_buffer_get_format (session->photo));
  gimp_gegl_apply_scale (session->photo, NULL, NULL, photo,
                         GIMP_INTERPOLATION_LINEAR,
                         (gdouble) w / width, (gdouble) h / height);
  if (session->mask)
    {
      mask = gegl_buffer_new (GEGL_RECTANGLE (0, 0, w, h), babl_format ("Y float"));
      gimp_gegl_apply_scale (session->mask, NULL, NULL, mask,
                             GIMP_INTERPOLATION_LINEAR,
                             (gdouble) w / width, (gdouble) h / height);
    }

  for (i = 0; i < GIMP_SHOWCASE_N_STYLES; i++)
    {
      GimpShowcase  look = session->now;
      GeglBuffer   *buffer;
      GdkPixbuf    *pixbuf;
      GtkWidget    *button;
      GtkWidget    *box;
      GtkWidget    *image;
      GtkWidget    *label;
      gint          x, y;

      look.style   = i;
      look.whole   = FALSE;
      look.bottom  = FALSE;
      look.zoom    = 1.0;
      look.x       = look.y = 0.0;
      look.step    = 4.0;
      look.box     = *GEGL_RECTANGLE (0, 0, PREVIEW_SIZE, PREVIEW_SIZE);
      look.cut_out = (session->now.cut_out ||
                      i == GIMP_SHOWCASE_SHAPE || i == GIMP_SHOWCASE_STICKER);

      buffer = gimp_showcase_render (photo, mask, &look, &x, &y);

      pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8,
                               PREVIEW_SIZE, PREVIEW_SIZE);
      gegl_buffer_get (buffer,
                       GEGL_RECTANGLE ((gegl_buffer_get_width  (buffer) - PREVIEW_SIZE) / 2,
                                       (gegl_buffer_get_height (buffer) - PREVIEW_SIZE) / 2,
                                       PREVIEW_SIZE, PREVIEW_SIZE),
                       1.0, babl_format ("R'G'B'A u8"),
                       gdk_pixbuf_get_pixels (pixbuf),
                       gdk_pixbuf_get_rowstride (pixbuf), GEGL_ABYSS_NONE);
      g_object_unref (buffer);

      button = gtk_toggle_button_new ();
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button),
                                    i == session->now.style);
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_can_focus (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-look");

      box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 3);
      gtk_container_add (GTK_CONTAINER (button), box);

      image = gtk_image_new_from_pixbuf (pixbuf);
      g_object_unref (pixbuf);
      gtk_style_context_add_class (gtk_widget_get_style_context (image),
                                   "studio-look-picture");
      gtk_box_pack_start (GTK_BOX (box), image, FALSE, FALSE, 0);

      label = gtk_label_new (look_get_title (i));
      gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);

      if (i == session->was.style)
        {
          label = gtk_label_new (_("as in the design"));
          gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                       "studio-row-text");
          gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);
        }

      g_object_set_data (G_OBJECT (button), "style", GINT_TO_POINTER (i));
      g_signal_connect (button, "clicked",
                        G_CALLBACK (tools_look_clicked), tools);
      g_signal_connect_object (button, "clicked",
                               G_CALLBACK (gtk_popover_popdown), popover,
                               G_CONNECT_SWAPPED | G_CONNECT_AFTER);

      gtk_grid_attach (GTK_GRID (tools->grid), button, i % 4, i / 4, 1, 1);
    }

  gtk_widget_show_all (tools->grid);

  tools->updating = TRUE;
  tools_effects_sync (tools);
  tools->updating = FALSE;

  g_object_unref (photo);
  g_clear_object (&mask);
}

static void
tools_part_toggled (GtkToggleButton *button,
                    Tools           *tools)
{
  gboolean cut_out = GTK_WIDGET (button) == tools->cut_out;

  if (tools->updating || ! session)
    return;

  showcase_set_cut_out (cut_out);
  showcase_update ();
}

static void
tools_place_changed (GtkRange *range,
                     Tools    *tools)
{
  if (tools->updating || ! session)
    return;

  session->now.zoom = gtk_range_get_value (GTK_RANGE (tools->sliders[0])) / 100.0;
  session->now.x    = gtk_range_get_value (GTK_RANGE (tools->sliders[1])) / 100.0;
  session->now.y    = gtk_range_get_value (GTK_RANGE (tools->sliders[2])) / 100.0;
  session->placed   = TRUE;

  /*  not the whole update, that would move the slider under the mouse  */
  if (session->reopened && session->now.cut_out && ! session->mask)
    showcase_update ();
  else
    showcase_render ();
}

static void
tools_another_clicked (GtkWidget *button,
                       Tools     *tools)
{
  gimp_easy_panel_open (tools->panel, "studio-uploads");
}

static void
tools_done_clicked (GtkWidget *button,
                    Tools     *tools)
{
  gimp_studio_showcase_stop ();
}

/*  The tooltip would cover what has just opened  */
static void
tools_popover_toggled (GtkToggleButton *button,
                       gpointer         data)
{
  gtk_widget_set_has_tooltip (GTK_WIDGET (button),
                              ! gtk_toggle_button_get_active (button));
}

static GtkWidget *
tools_popover_new (GtkWidget   *button,
                   GtkWidget   *content,
                   const gchar *text)
{
  GtkWidget *popover = gtk_popover_new (button);
  GtkWidget *child   = gtk_bin_get_child (GTK_BIN (button));

  if (child)
    gtk_widget_destroy (child);

  child = gtk_label_new (text);
  gtk_container_add (GTK_CONTAINER (button), child);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);

  gtk_style_context_add_class (gtk_widget_get_style_context (popover),
                               "studio-popover");
  g_object_set (content, "margin", 10, NULL);
  gtk_container_add (GTK_CONTAINER (popover), content);
  gtk_widget_show_all (content);
  gtk_menu_button_set_popover (GTK_MENU_BUTTON (button), popover);
  g_signal_connect (button, "toggled",
                    G_CALLBACK (tools_popover_toggled), NULL);

  return popover;
}

static gboolean
tools_show_effects (gpointer data)
{
  GtkWidget *button = data;

  if (session && session->show_effects && gtk_widget_get_mapped (button))
    {
      session->show_effects = FALSE;
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), TRUE);
    }

  return G_SOURCE_REMOVE;
}

/*  "Effects" was clicked for a picture of before: they open with this bar  */
static void
tools_looks_mapped (GtkWidget *button,
                    gpointer   data)
{
  if (session && session->show_effects)
    g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, tools_show_effects,
                     g_object_ref (button), g_object_unref);
}

static void
tools_update (gpointer data)
{
  Tools    *tools = data;
  gboolean  has_photo;

  if (! session)
    return;

  tools->updating = TRUE;

  gtk_button_set_label (GTK_BUTTON (tools->done),
                        session->photo ? _("Done") : _("Cancel"));

  has_photo = session->photo != NULL;

  gtk_widget_set_visible (tools->hint,    ! has_photo);
  gtk_widget_set_visible (tools->another, has_photo);
  gtk_widget_set_visible (tools->cut_out, has_photo && ! session->now.whole);
  gtk_widget_set_visible (tools->whole,   has_photo && ! session->now.whole);
  gtk_widget_set_visible (tools->looks,   has_photo);
  gtk_widget_set_visible (tools->place,   has_photo);
  gtk_widget_set_visible (tools->spinner, session->state == STATE_CUTTING);

  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (tools->cut_out),
                                session->now.cut_out);
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (tools->whole),
                                ! session->now.cut_out);

  gtk_range_set_range (GTK_RANGE (tools->sliders[0]),
                       session->now.cut_out ? 40.0 : 100.0, 300.0);
  gtk_range_set_value (GTK_RANGE (tools->sliders[0]), session->now.zoom * 100.0);
  gtk_range_set_value (GTK_RANGE (tools->sliders[1]), session->now.x * 100.0);
  gtk_range_set_value (GTK_RANGE (tools->sliders[2]), session->now.y * 100.0);

  tools_effects_sync (tools);

  tools->updating = FALSE;
}

static GtkWidget *
tools_toggle_new (Tools       *tools,
                  const gchar *text,
                  const gchar *tooltip)
{
  GtkWidget *button = gtk_toggle_button_new_with_label (text);

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text (button, tooltip);
  g_signal_connect (button, "toggled",
                    G_CALLBACK (tools_part_toggled), tools);

  return button;
}

GtkWidget *
gimp_studio_showcase_tools_new (GtkWidget *easy_panel)
{
  static const gchar * const places[] =
  {
    N_("Size"), N_("Left and right"), N_("Up and down")
  };

  Tools     *tools = g_new0 (Tools, 1);
  GtkWidget *hbox  = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 3);
  GtkWidget *grid;
  GtkWidget *box;
  GtkWidget *popover;
  GtkWidget *button;
  GtkWidget *row;
  gint       i;

  tools->panel = easy_panel;
  g_object_set_data_full (G_OBJECT (hbox), "tools", tools, g_free);

  tools->hint = gtk_label_new (_("Choose the new picture on the left"));
  gtk_widget_set_margin_start (tools->hint, 10);
  gtk_box_pack_start (GTK_BOX (hbox), tools->hint, FALSE, FALSE, 0);

  button = tools->another = gtk_button_new_with_label (_("Another picture"));
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text (button, _("Or only click another one on the left"));
  g_signal_connect (button, "clicked",
                    G_CALLBACK (tools_another_clicked), tools);
  gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);

  tools->cut_out = tools_toggle_new (tools, _("Only the subject"),
                                     _("The person, the animal or the thing, "
                                       "without what is behind it"));
  gtk_box_pack_start (GTK_BOX (hbox), tools->cut_out, FALSE, FALSE, 0);

  tools->whole = tools_toggle_new (tools, _("Whole photo"),
                                   _("With its background"));
  gtk_box_pack_start (GTK_BOX (hbox), tools->whole, FALSE, FALSE, 0);

  tools->grid = gtk_grid_new ();
  gtk_grid_set_column_spacing (GTK_GRID (tools->grid), 4);
  gtk_grid_set_row_spacing (GTK_GRID (tools->grid), 4);

  tools->checks = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  tools->edited = gimp_easy_label_new (_("This begins with your photo again. What "
                                         "you have changed in it since then goes "
                                         "away."), "page-text");
  gtk_widget_set_no_show_all (tools->edited, TRUE);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_box_pack_start (GTK_BOX (box),
                      gimp_easy_label_new (_("Effects of the design"), "page-heading"),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), tools->checks, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), tools->edited, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box),
                      gimp_easy_label_new (_("Or another look"), "page-heading"),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), tools->grid, FALSE, FALSE, 0);

  tools->looks = gtk_menu_button_new ();
  popover = tools_popover_new (tools->looks, box, _("Effects"));
  tools->looks_label = gtk_bin_get_child (GTK_BIN (tools->looks));
  gtk_widget_set_tooltip_text (tools->looks,
                               _("Keep what the design does to the picture, take "
                                 "it away, or choose something else"));
  g_signal_connect_after (tools->looks, "map",
                          G_CALLBACK (tools_looks_mapped), NULL);
  g_signal_connect (popover, "show", G_CALLBACK (tools_looks_shown), tools);
  gtk_box_pack_start (GTK_BOX (hbox), tools->looks, FALSE, FALSE, 0);

  grid = gtk_grid_new ();
  gtk_grid_set_column_spacing (GTK_GRID (grid), 8);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 4);

  for (i = 0; i < 3; i++)
    {
      GtkWidget *label = gtk_label_new (gettext (places[i]));
      GtkWidget *scale = gtk_scale_new_with_range (GTK_ORIENTATION_HORIZONTAL,
                                                   i ? -100.0 : 40.0,
                                                   i ?  100.0 : 300.0, 1.0);

      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_scale_set_draw_value (GTK_SCALE (scale), FALSE);
      gtk_widget_set_size_request (scale, 230, -1);
      g_signal_connect (scale, "value-changed",
                        G_CALLBACK (tools_place_changed), tools);

      gtk_grid_attach (GTK_GRID (grid), label, 0, i, 1, 1);
      gtk_grid_attach (GTK_GRID (grid), scale, 1, i, 1, 1);
      tools->sliders[i] = scale;
    }

  tools->place = gtk_menu_button_new ();
  tools_popover_new (tools->place, grid, _("Size and place"));
  gtk_box_pack_start (GTK_BOX (hbox), tools->place, FALSE, FALSE, 0);

  /*  a frame around both, so that they come and go together  */
  tools->spinner = gtk_event_box_new ();
  gtk_event_box_set_visible_window (GTK_EVENT_BOX (tools->spinner), FALSE);
  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_container_add (GTK_CONTAINER (tools->spinner), row);
  button = gtk_spinner_new ();
  gtk_spinner_start (GTK_SPINNER (button));
  gtk_box_pack_start (GTK_BOX (row), button, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (row), gtk_label_new (_("Cutting it out…")),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (hbox), tools->spinner, FALSE, FALSE, 0);

  button = tools->done = gtk_button_new_with_label (_("Done"));
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-done");
  g_signal_connect (button, "clicked",
                    G_CALLBACK (tools_done_clicked), tools);
  gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);

  gtk_widget_show_all (hbox);

  gimp_studio_showcase_watch (G_OBJECT (hbox), tools_update, tools);

  return hbox;
}
