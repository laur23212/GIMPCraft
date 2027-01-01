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


/* photo-template-dialog.c — Makes templates out of photos of cards, posters and bookmarks.
 *
 * exports: photo_template_dialog_new()
 * used_by: app/dialogs/dialogs-constructors.c
 * related: app/core/gimpcardfinder.c — finds the cards, and looks at them from the front
 *          app/core/gimpimage-editable.c — takes them apart into texts and elements
 * rules:   only one thing runs at a time, in a thread. A Task has all that the thread needs, so the window can be
 *          closed at any time: then the task is canceled, and nobody looks at what it found.
 *          remove_object_get_model() has no data for its function, that is why there is the_window.
 * agent:   claude-opus-5-6 | anthropic | 2027-01-01 | photo to template | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "dialogs-types.h"

#include "gegl/gimp-gegl-loops.h"

#include "core/gimp.h"
#include "core/gimp-gui.h"
#include "core/gimp-parallel.h"
#include "core/gimpasync.h"
#include "core/gimpcancelable.h"
#include "core/gimpcardfinder.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-editable.h"
#include "core/gimpimage-new.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimpobjectfinder.h"
#include "core/gimpphotofiller.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"
#include "core/gimptextfinder.h"

#include "file/file-open.h"

#include "widgets/gimpdesigns.h"
#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "display/gimpdisplay.h"
#include "display/gimpstudiopages.h"

#include "photo-template-dialog.h"
#include "remove-object.h"

#include "gimp-intl.h"


#define LONGEST_PHOTO   3600    /*  pixels, larger ones only take longer    */
#define LONGEST_PAGE    2400
#define PREVIEW         1100
#define THUMB           84
#define MARGIN          14
#define REACH           16      /*  how far from a corner one may click     */
#define SURE            0.7     /*  these are chosen from the beginning     */
#define PERHAPS         0.5     /*  these are only offered                  */
#define LARGE           0.03    /*  of the photo, smaller ones as well      */
#define PULSE_INTERVAL  150     /*  ms  */
#define AHEAD_DELAY     600     /*  ms, somebody may still drag a corner    */
#define MAX_AHEAD       8       /*  templates that wait in memory           */


typedef struct
{
  GimpCard card;
  gboolean chosen;
} Frame;

typedef struct
{
  gchar      *name;
  GeglBuffer *pixels;
  GdkPixbuf  *preview;
  gint        width;
  gint        height;
  GArray     *frames;     /*  Frame, NULL until somebody looked for them  */
} Photo;

/*  A card that becomes a template  */
typedef struct
{
  gchar      *name;
  GeglBuffer *pixels;
  GimpCard    card;
  GArray     *others;     /*  GimpCard, also this one                     */
  gboolean    even_light;
  gint        width;
  gint        height;
} Order;

typedef struct _PhotoDialog PhotoDialog;

/*  What runs now  */
typedef struct
{
  PhotoDialog *window;    /*  NULL when it was closed  */
  GimpAsync   *async;
  gint         percent;
  Photo       *photo;     /*  only to compare it       */
  GeglBuffer  *pixels;
  Order       *order;
  GimpImage   *image;
  gboolean     ahead;     /*  nobody asked for it yet  */
} Task;

struct _PhotoDialog
{
  GimpContext *context;
  GtkWidget   *dialog;
  GtkWidget   *thumbs;
  GtkWidget   *thumbs_window;
  GtkWidget   *area;
  GtkWidget   *tools;
  GtkWidget   *text;
  GtkWidget   *light;
  GtkWidget   *progress;

  GPtrArray   *photos;
  Photo       *photo;     /*  the one that is seen  */
  gint         frame;     /*  the one that was touched last, or -1  */
  gint         corner;    /*  while it is dragged, else -1          */
  gboolean     moved;

  Task        *task;
  GPtrArray   *ready;     /*  Task, templates that nobody asked for yet  */
  guint        ahead_id;
  gboolean     no_memory;
  guint        pulse_id;
  GQueue      *orders;
  gint         n_orders;
  gint         n_done;
  gint         n_flat;
  gboolean     making;
  gchar       *model;
};


static PhotoDialog *the_window = NULL;


static void   look_for_next (PhotoDialog *window);
static void   make_next     (PhotoDialog *window);
static void   plan_ahead    (PhotoDialog *window);
static void   update        (PhotoDialog *window);


/*  photos and orders  */

static void
photo_free (Photo *photo)
{
  g_free (photo->name);
  g_object_unref (photo->pixels);
  g_object_unref (photo->preview);
  g_clear_pointer (&photo->frames, g_array_unref);
  g_free (photo);
}

static void
order_free (Order *order)
{
  g_free (order->name);
  g_object_unref (order->pixels);
  g_array_unref (order->others);
  g_free (order);
}

/*  What GTK can not read, a plug-in may know  */
static GdkPixbuf *
read_picture (PhotoDialog  *window,
              GFile        *file,
              GError      **error)
{
  Gimp              *gimp   = window->context->gimp;
  GdkPixbuf         *pixbuf = NULL;
  GimpImage         *image;
  GimpPickable      *pickable;
  GimpPDBStatusType  status;

  if (g_file_peek_path (file))
    pixbuf = gdk_pixbuf_new_from_file (g_file_peek_path (file), NULL);

  if (pixbuf)
    {
      GdkPixbuf *turned = gdk_pixbuf_apply_embedded_orientation (pixbuf);

      g_object_unref (pixbuf);

      return turned;
    }

  image = file_open_image (gimp, window->context, NULL, file, 0, 0, TRUE,
                           FALSE, NULL, GIMP_RUN_NONINTERACTIVE, NULL,
                           &status, NULL, error);
  if (! image)
    return NULL;

  pickable = GIMP_PICKABLE (gimp_image_get_projection (image));
  gimp_pickable_flush (pickable);

  pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8,
                           gimp_image_get_width  (image),
                           gimp_image_get_height (image));
  if (pixbuf)
    gegl_buffer_get (gimp_pickable_get_buffer (pickable),
                     GEGL_RECTANGLE (0, 0,
                                     gimp_image_get_width  (image),
                                     gimp_image_get_height (image)),
                     1.0, babl_format ("R'G'B'A u8"),
                     gdk_pixbuf_get_pixels (pixbuf),
                     gdk_pixbuf_get_rowstride (pixbuf), GEGL_ABYSS_NONE);

  g_object_unref (image);

  return pixbuf;
}

static GdkPixbuf *
make_smaller (GdkPixbuf *pixbuf,
              gint       longest)
{
  gint    width  = gdk_pixbuf_get_width  (pixbuf);
  gint    height = gdk_pixbuf_get_height (pixbuf);
  gdouble scale  = (gdouble) longest / MAX (width, height);

  if (scale >= 1.0)
    return g_object_ref (pixbuf);

  return gdk_pixbuf_scale_simple (pixbuf,
                                  MAX (1, RINT (width  * scale)),
                                  MAX (1, RINT (height * scale)),
                                  GDK_INTERP_BILINEAR);
}

static Photo *
photo_new (PhotoDialog  *window,
           GFile        *file,
           GError      **error)
{
  GdkPixbuf *pixbuf = read_picture (window, file, error);
  GdkPixbuf *smaller;
  Photo     *photo;
  gchar     *dot;

  if (! pixbuf)
    return NULL;

  smaller = make_smaller (pixbuf, LONGEST_PHOTO);
  g_object_unref (pixbuf);

  if (! smaller)
    return NULL;

  /*  on white paper, where one can see through it  */
  if (gdk_pixbuf_get_has_alpha (smaller))
    {
      pixbuf = gdk_pixbuf_composite_color_simple (smaller,
                                                  gdk_pixbuf_get_width  (smaller),
                                                  gdk_pixbuf_get_height (smaller),
                                                  GDK_INTERP_NEAREST, 255, 8,
                                                  0xffffff, 0xffffff);
      g_object_unref (smaller);
      smaller = pixbuf;
    }

  photo = g_new0 (Photo, 1);

  photo->width  = gdk_pixbuf_get_width  (smaller);
  photo->height = gdk_pixbuf_get_height (smaller);
  photo->pixels = gegl_buffer_new (GEGL_RECTANGLE (0, 0, photo->width,
                                                   photo->height),
                                   babl_format ("R'G'B'A u8"));
  gegl_buffer_set (photo->pixels, NULL, 0,
                   babl_format (gdk_pixbuf_get_has_alpha (smaller) ?
                                "R'G'B'A u8" : "R'G'B' u8"),
                   gdk_pixbuf_read_pixels (smaller),
                   gdk_pixbuf_get_rowstride (smaller));
  photo->preview = make_smaller (smaller, PREVIEW);
  photo->name    = g_file_get_basename (file);
  g_object_unref (smaller);

  dot = strrchr (photo->name, '.');
  if (dot && dot != photo->name)
    *dot = '\0';

  return photo;
}

static void
photo_add_frame (Photo    *photo,
                 gdouble   border,
                 gboolean  first)
{
  Frame   frame = { { { 0.0, }, }, TRUE };
  gdouble x     = border * photo->width;
  gdouble y     = border * photo->height;
  gdouble right = photo->width  - x;
  gdouble foot  = photo->height - y;
  gdouble c[8]  = { x, y, right, y, right, foot, x, foot };

  memcpy (frame.card.corners, c, sizeof (c));
  frame.card.fit   = 1.0;
  frame.card.score = 1.0;

  if (first)
    g_array_prepend_val (photo->frames, frame);
  else
    g_array_append_val (photo->frames, frame);
}

static gdouble
get_frame_area (const Frame *frame)
{
  const gdouble *c = frame->card.corners;

  return ABS ((c[4] - c[0]) * (c[7] - c[3]) -
              (c[5] - c[1]) * (c[6] - c[2])) / 2.0;
}

static gint
count_chosen (PhotoDialog *window)
{
  gint n = 0;
  gint i, j;

  for (i = 0; i < window->photos->len; i++)
    {
      Photo *photo = g_ptr_array_index (window->photos, i);

      for (j = 0; photo->frames && j < photo->frames->len; j++)
        if (g_array_index (photo->frames, Frame, j).chosen)
          n++;
    }

  return n;
}


/*  what runs in a thread  */

static void
task_free (Task *task)
{
  if (task->window && task->window->task == task)
    task->window->task = NULL;

  g_clear_object (&task->async);
  g_clear_object (&task->pixels);
  g_clear_object (&task->image);
  g_clear_pointer (&task->order, order_free);
  g_free (task);
}

static void
find_in_thread (GimpAsync *async,
                Task      *task)
{
  GArray *cards = gimp_card_finder_find (task->pixels, async, &task->percent);

  if (gimp_async_is_canceled (async))
    {
      g_array_unref (cards);
      gimp_async_abort (async);
    }
  else
    {
      gimp_async_finish_full (async, cards, (GDestroyNotify) g_array_unref);
    }
}

static void
scan_in_thread (GimpAsync *async,
                Task      *task)
{
  Order *order = task->order;

  gimp_async_finish_full (async,
                          gimp_card_scan (order->pixels, &order->card,
                                          order->others,
                                          order->width, order->height,
                                          order->even_light),
                          g_object_unref);
}

static void
task_cancel (PhotoDialog *window)
{
  if (window->task)
    {
      Task *task = window->task;

      /*  it frees itself when the thread is done  */
      task->window = NULL;
      window->task = NULL;
      gimp_cancelable_cancel (GIMP_CANCELABLE (task->async));
    }
}

static void
frames_found (GimpAsync *async,
              gpointer   data)
{
  Task        *task   = data;
  PhotoDialog *window = task->window;
  Photo       *photo  = task->photo;

  if (window && gimp_async_is_finished (async) &&
      ! gimp_async_is_canceled (async))
    {
      GArray *cards = gimp_async_get_result (async);
      gint    i;

      photo->frames = g_array_new (FALSE, TRUE, sizeof (Frame));

      for (i = 0; i < cards->len; i++)
        {
          Frame frame = { g_array_index (cards, GimpCard, i), FALSE };

          /*  a switch on the wall is no card  */
          frame.chosen = (frame.card.score > SURE &&
                          get_frame_area (&frame) >
                          LARGE * photo->width * photo->height);

          if (frame.card.score > PERHAPS)
            g_array_append_val (photo->frames, frame);
        }

      for (i = 0; i < photo->frames->len; i++)
        if (g_array_index (photo->frames, Frame, i).chosen)
          break;

      /*  a scan, or a screenshot: all of it is the card  */
      if (i == photo->frames->len)
        photo_add_frame (photo, 0.0, TRUE);

      if (photo == window->photo)
        window->frame = 0;
    }

  task_free (task);

  if (window)
    look_for_next (window);
}

/*  The photos that nobody has looked at yet, one after the other  */
static void
look_for_next (PhotoDialog *window)
{
  gint i;

  for (i = 0; i < window->photos->len; i++)
    {
      Photo *photo = g_ptr_array_index (window->photos, i);

      if (window->task && ! window->task->ahead)
        break;

      if (! photo->frames)
        {
          Task *task = g_new0 (Task, 1);

          /*  this is more urgent  */
          task_cancel (window);

          window->task = task;
          task->window = window;
          task->photo  = photo;
          task->pixels = g_object_ref (photo->pixels);
          task->async  =
            gimp_parallel_run_async_independent ((GimpRunAsyncFunc) find_in_thread,
                                                 task);
          gimp_async_add_callback (task->async, frames_found, task);
        }
    }

  update (window);
}


/*  the templates  */

static void
stop_making (PhotoDialog *window)
{
  g_queue_foreach (window->orders, (GFunc) order_free, NULL);
  g_queue_clear (window->orders);
  g_clear_pointer (&window->model, g_free);
  window->making = FALSE;
}

/*  Everything is on layers now, and the scan is not needed any more  */
static void
show_template (PhotoDialog  *window,
               Task         *task,
               GimpEditable *editable)
{
  Gimp               *gimp  = window->context->gimp;
  GimpImage          *image = task->image;
  GimpLayer          *scan  = gimp_image_get_layer_iter (image)->data;
  GimpEditableResult  result;
  GimpParasite       *name;

  if (gimp_editable_apply (editable, image, window->context, &result))
    {
      GList *layers;

      gimp_image_remove_layer (image, scan, FALSE, NULL);

      layers = g_list_prepend (NULL, gimp_image_get_layer_iter (image)->data);
      gimp_image_set_selected_layers (image, layers);
      g_list_free (layers);
    }
  else
    {
      window->n_flat++;
    }

  gimp_image_undo_enable (image);
  gimp_image_clean_all (image);
  gimp_image_invalidate_all (image);
  gimp_image_flush (image);
  gimp_studio_image_set_name (image, task->order->name);

  /*  for save_template.py, a plug-in does not see the one above  */
  name = gimp_parasite_new ("gimpcraft-name", 0,
                            strlen (task->order->name) + 1, task->order->name);
  gimp_image_parasite_attach (image, name, FALSE);
  gimp_parasite_free (name);

  gimp_create_display (gimp, image, gimp_unit_pixel (), 1.0,
                       G_OBJECT (gimp_widget_get_monitor (window->dialog)));

  /*  it took a while to make: ask before it is thrown away  */
  gimp_image_dirty (image, GIMP_DIRTY_IMAGE);

  window->n_done++;
}

static void
taken_apart (GimpAsync *async,
             gpointer   data)
{
  Task        *task   = data;
  PhotoDialog *window = task->window;

  if (window && task->ahead)
    {
      window->task = NULL;

      if (gimp_async_is_finished (async) && ! gimp_async_is_canceled (async))
        g_ptr_array_add (window->ready, task);
      else
        task_free (task);

      plan_ahead (window);
      return;
    }

  if (window && gimp_async_is_finished (async) &&
      ! gimp_async_is_canceled (async))
    show_template (window, task, gimp_async_get_result (async));

  task_free (task);

  if (window)
    make_next (window);
}

static void
scanned (GimpAsync *async,
         gpointer   data)
{
  Task        *task   = data;
  PhotoDialog *window = task->window;
  GeglBuffer  *scan;
  GimpLayer   *layer;
  GimpAsync   *next;

  if (! window || ! gimp_async_is_finished (async))
    {
      task_free (task);
      return;
    }

  scan        = gimp_async_get_result (async);
  task->image = gimp_image_new (window->context->gimp,
                                task->order->width, task->order->height,
                                GIMP_RGB, GIMP_PRECISION_U8_NON_LINEAR);
  gimp_image_undo_disable (task->image);

  layer = gimp_layer_new_from_gegl_buffer (scan, task->image,
                                           gimp_image_get_layer_format (task->image,
                                                                        TRUE),
                                           _("Background"),
                                           GIMP_OPACITY_OPAQUE,
                                           GIMP_LAYER_MODE_NORMAL, NULL);
  gimp_image_add_layer (task->image, layer, NULL, 0, FALSE);

  task->percent = 0;
  next = gimp_editable_look_async (task->image, window->model, TRUE,
                                   &task->percent);

  if (! next && task->ahead)
    {
      window->no_memory = TRUE;
      task_free (task);
      return;
    }

  if (! next)
    {
      gimp_message_literal (window->context->gimp, G_OBJECT (window->dialog),
                            GIMP_MESSAGE_ERROR,
                            _("There is not enough free memory for this "
                              "picture."));
      task_free (task);
      stop_making (window);
      update (window);
      return;
    }

  g_object_unref (task->async);
  task->async = next;
  gimp_async_add_callback (next, taken_apart, task);
}

static void
all_made (PhotoDialog *window)
{
  Gimp  *gimp = window->context->gimp;
  gchar *text;

  text = g_strdup_printf (ngettext ("%d template is open now.",
                                    "%d templates are open now, each in its "
                                    "own tab.", window->n_done),
                          window->n_done);

  gimp_message (gimp, NULL, GIMP_MESSAGE_INFO,
                "%s %s\n\n%s", text,
                window->n_flat == 0 ?
                _("Click on a text to write something else, and compare the "
                  "words with your photo: small ones may have been misread.") :
                _("No texts or elements were found in some of them, these are "
                  "still one picture."),
                _("To find it again under \"My templates\", or to send it to "
                  "the creator of GIMPCraft, choose File > Save as a "
                  "Template."));
  g_free (text);

  gtk_widget_destroy (window->dialog);
}

static gboolean
order_is_same (const Order *a,
               const Order *b)
{
  gint i;

  if (a->pixels != b->pixels || a->even_light != b->even_light ||
      a->width  != b->width  || a->height     != b->height     ||
      a->others->len != b->others->len                         ||
      memcmp (a->card.corners, b->card.corners, sizeof (a->card.corners)))
    return FALSE;

  /*  a part of another card is not taken for a part of this one  */
  for (i = 0; i < a->others->len; i++)
    if (memcmp (g_array_index (a->others, GimpCard, i).corners,
                g_array_index (b->others, GimpCard, i).corners,
                sizeof (a->card.corners)))
      return FALSE;

  return TRUE;
}

static GList *
find_order (GQueue      *orders,
            const Order *order)
{
  GList *iter;

  for (iter = orders->head; iter; iter = g_list_next (iter))
    if (order_is_same (iter->data, order))
      break;

  return iter;
}

/*  The template for @order, if it was made ahead. The caller frees it  */
static Task *
take_ready (PhotoDialog *window,
            const Order *order)
{
  gint i;

  for (i = 0; i < window->ready->len; i++)
    {
      Task *task = g_ptr_array_index (window->ready, i);

      if (order_is_same (task->order, order))
        {
          g_ptr_array_steal_index (window->ready, i);
          return task;
        }
    }

  return NULL;
}

static void
start_order (PhotoDialog *window,
             Order       *order,
             gboolean     ahead)
{
  Task *task = window->task = g_new0 (Task, 1);

  task->window = window;
  task->order  = order;
  task->ahead  = ahead;
  task->async  =
    gimp_parallel_run_async_independent ((GimpRunAsyncFunc) scan_in_thread,
                                         task);
  gimp_async_add_callback (task->async, scanned, task);
}

static void
make_next (PhotoDialog *window)
{
  Order *order;

  while ((order = g_queue_pop_head (window->orders)))
    {
      Task *task = take_ready (window, order);

      if (! task)
        {
          start_order (window, order, FALSE);
          update (window);
          return;
        }

      /*  the number in the name depends on what else was chosen  */
      g_free (task->order->name);
      task->order->name = g_steal_pointer (&order->name);
      order_free (order);

      show_template (window, task, gimp_async_get_result (task->async));
      task_free (task);
    }

  window->making = FALSE;
  all_made (window);
}

/*  All cards with a green frame  */
static void
list_orders (PhotoDialog *window,
             GQueue      *orders)
{
  gint i, j;

  for (i = 0; i < window->photos->len; i++)
    {
      Photo  *photo = g_ptr_array_index (window->photos, i);
      GArray *cards;
      gint    n     = 0;
      gint    of    = 0;

      if (! photo->frames)
        continue;

      cards = g_array_new (FALSE, TRUE, sizeof (GimpCard));

      for (j = 0; j < photo->frames->len; j++)
        {
          const Frame *frame = &g_array_index (photo->frames, Frame, j);

          if (frame->chosen)
            {
              g_array_append_val (cards, frame->card);
              of++;
            }
        }

      for (j = 0; j < cards->len; j++)
        {
          Order   *order = g_new0 (Order, 1);
          gdouble  scale;

          order->card   = g_array_index (cards, GimpCard, j);
          order->others = g_array_ref (cards);
          order->even_light =
            gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (window->light));
          order->pixels = g_object_ref (photo->pixels);
          order->name   = (of > 1 ?
                           g_strdup_printf ("%s %d", photo->name, ++n) :
                           g_strdup (photo->name));

          gimp_card_get_size (&order->card, photo->width, photo->height,
                              &order->width, &order->height);
          scale = (gdouble) LONGEST_PAGE / MAX (order->width, order->height);
          if (scale < 1.0)
            {
              order->width  = MAX (1, RINT (order->width  * scale));
              order->height = MAX (1, RINT (order->height * scale));
            }

          g_queue_push_tail (orders, order);
        }

      g_array_unref (cards);
    }
}

/*  Most people look at the frames for a while. What is chosen then is made
 *  meanwhile, so that they do not have to wait later
 */
static gboolean
work_ahead (gpointer data)
{
  PhotoDialog *window = data;
  GQueue       orders = G_QUEUE_INIT;
  Order       *order;
  gint         i;

  window->ahead_id = 0;

  if (window->making || window->no_memory || (window->task && ! window->task->ahead))
    return G_SOURCE_REMOVE;

  if (! window->model)
    window->model = remove_object_find_model ();

  /*  it has to ask first  */
  if (! window->model)
    return G_SOURCE_REMOVE;

  list_orders (window, &orders);

  /*  what has changed is not needed any more  */
  for (i = window->ready->len - 1; i >= 0; i--)
    {
      Task *task = g_ptr_array_index (window->ready, i);

      if (! find_order (&orders, task->order))
        g_ptr_array_remove_index (window->ready, i);
    }

  if (window->task && ! find_order (&orders, window->task->order))
    task_cancel (window);

  while (! window->task && window->ready->len < MAX_AHEAD &&
         (order = g_queue_pop_head (&orders)))
    {
      for (i = 0; i < window->ready->len; i++)
        if (order_is_same (((Task *) g_ptr_array_index (window->ready, i))->order,
                           order))
          break;

      if (i == window->ready->len)
        start_order (window, order, TRUE);
      else
        order_free (order);
    }

  g_queue_foreach (&orders, (GFunc) order_free, NULL);
  g_queue_clear (&orders);

  return G_SOURCE_REMOVE;
}

static void
plan_ahead (PhotoDialog *window)
{
  g_clear_handle_id (&window->ahead_id, g_source_remove);

  if (! window->making)
    window->ahead_id = g_timeout_add (AHEAD_DELAY, work_ahead, window);
}

/*  What was behind the texts is drawn by this model. It may be NULL, then it
 *  only continues the surroundings
 */
static void
start_making (GimpDisplay *display,
              const gchar *model)
{
  PhotoDialog *window = the_window;
  GList       *same;

  /*  it asked before a download, and the window was closed or used meanwhile  */
  if (! window || window->making || (window->task && ! window->task->ahead))
    return;

  g_clear_handle_id (&window->ahead_id, g_source_remove);
  list_orders (window, window->orders);
  window->n_orders = g_queue_get_length (window->orders);

  if (! window->n_orders)
    return;

  g_free (window->model);
  window->model  = g_strdup (model);
  window->making = TRUE;
  window->n_done = window->n_flat = 0;

  /*  one that was begun only has to be finished  */
  if (window->task)
    {
      Task *task = window->task;

      same = find_order (window->orders, task->order);

      if (same)
        {
          Order *order = same->data;

          g_free (task->order->name);
          task->order->name = g_steal_pointer (&order->name);
          task->ahead       = FALSE;
          order_free (order);
          g_queue_delete_link (window->orders, same);
          update (window);
          return;
        }

      task_cancel (window);
    }

  make_next (window);
}


/*  what is seen  */

static void
update (PhotoDialog *window)
{
  gint      chosen  = count_chosen (window);
  gboolean  busy    = (window->task && ! window->task->ahead);
  gboolean  looking = (busy && ! window->making);
  gchar    *text;

  gtk_widget_set_sensitive (window->area,   ! window->making);
  gtk_widget_set_sensitive (window->thumbs, ! window->making);
  gtk_widget_set_sensitive (window->light,  ! window->making);
  gtk_widget_set_sensitive (window->tools,  ! window->making);
  gtk_widget_set_visible (window->thumbs_window, window->photos->len > 1);
  gtk_widget_set_visible (window->tools, window->photo && window->photo->frames);
  gtk_widget_set_visible (window->progress, busy);

  if (! window->photo)
    text = g_strdup (_("Photos, scans and pictures from a shop all work, also "
                       "when the card lies at an angle."));
  else if (! window->photo->frames)
    text = g_strdup (_("Looking for cards, posters and bookmarks…"));
  else
    text = g_strdup (_("What has a green frame becomes a template. Click in a "
                       "frame to leave it out, and drag its corners if they "
                       "are not right."));

  gtk_label_set_text (GTK_LABEL (window->text), text);
  g_free (text);

  text = (chosen > 1 ?
          g_strdup_printf (ngettext ("_Make %d Template", "_Make %d Templates",
                                     chosen), chosen) :
          g_strdup (_("_Make the Template")));
  gtk_button_set_label (GTK_BUTTON (gtk_dialog_get_widget_for_response (GTK_DIALOG (window->dialog),
                                                                        GTK_RESPONSE_OK)),
                        text);
  g_free (text);

  gtk_dialog_set_response_sensitive (GTK_DIALOG (window->dialog),
                                     GTK_RESPONSE_OK,
                                     chosen > 0 && ! looking && ! window->making);

  gtk_widget_queue_draw (window->area);
  plan_ahead (window);
}

static gboolean
pulse (gpointer data)
{
  PhotoDialog    *window = data;
  GtkProgressBar *bar    = GTK_PROGRESS_BAR (window->progress);
  Task           *task   = window->task;
  gint            percent;

  if (! task || task->ahead)
    return G_SOURCE_CONTINUE;

  percent = g_atomic_int_get (&task->percent);

  if (window->making)
    {
      const gchar *what;
      gchar       *text;

      what = (! task->image ? _("Turning it to the front") :
              percent < 30  ? _("Reading the texts")       :
              percent < 65  ? _("Looking for elements")    :
                              _("Cutting out the elements"));
      text = (window->n_orders > 1 ?
              /* TRANSLATORS: what it does now, and which of how many  */
              g_strdup_printf (_("%s (%d of %d)"), what, window->n_done + 1,
                               window->n_orders) :
              g_strdup (what));

      gtk_progress_bar_set_text (bar, text);
      gtk_progress_bar_set_fraction (bar,
                                     CLAMP ((window->n_done + percent / 100.0) /
                                            window->n_orders, 0.0, 1.0));
      g_free (text);
    }
  else
    {
      gtk_progress_bar_set_text (bar, _("Looking for cards, posters and "
                                        "bookmarks…"));
      gtk_progress_bar_set_fraction (bar, CLAMP (percent / 100.0, 0.0, 1.0));
    }

  return G_SOURCE_CONTINUE;
}

/*  Where the photo is in the area  */
static gdouble
get_place (PhotoDialog *window,
           gdouble     *x,
           gdouble     *y)
{
  gint    width  = gtk_widget_get_allocated_width  (window->area);
  gint    height = gtk_widget_get_allocated_height (window->area);
  gdouble scale;

  scale = MIN ((width  - 2.0 * MARGIN) / window->photo->width,
               (height - 2.0 * MARGIN) / window->photo->height);
  scale = MAX (scale, 0.001);

  *x = (width  - scale * window->photo->width)  / 2.0;
  *y = (height - scale * window->photo->height) / 2.0;

  return scale;
}

static void
draw_text (GtkWidget   *widget,
           cairo_t     *cr,
           const gchar *text,
           gdouble      x,
           gdouble      y)
{
  PangoLayout *layout = gtk_widget_create_pango_layout (widget, text);
  gint         width, height;

  pango_layout_get_pixel_size (layout, &width, &height);
  cairo_move_to (cr, x - width / 2.0, y - height / 2.0);
  pango_cairo_show_layout (cr, layout);
  g_object_unref (layout);
}

static void
draw_frame (PhotoDialog *window,
            cairo_t     *cr,
            const Frame *frame,
            gboolean     touched,
            gdouble      scale)
{
  const gdouble *c      = frame->card.corners;
  const gdouble  dash[] = { 6.0, 5.0 };
  gint           k;

  for (k = 0; k < 4; k++)
    cairo_line_to (cr, scale * c[2 * k], scale * c[2 * k + 1]);
  cairo_close_path (cr);

  /*  dark below, so that it is seen on every photo  */
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.55);
  cairo_set_line_width (cr, frame->chosen ? 5.0 : 3.5);
  cairo_stroke_preserve (cr);

  if (frame->chosen)
    {
      cairo_set_source_rgb (cr, 0.20, 0.85, 0.45);
      cairo_set_line_width (cr, 3.0);
    }
  else
    {
      cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
      cairo_set_line_width (cr, 1.5);
      cairo_set_dash (cr, dash, 2, 0.0);
    }

  cairo_stroke (cr);
  cairo_set_dash (cr, NULL, 0, 0.0);

  if (! frame->chosen)
    return;

  for (k = 0; k < 4; k++)
    {
      cairo_arc (cr, scale * c[2 * k], scale * c[2 * k + 1],
                 touched ? 7.0 : 5.0, 0.0, 2.0 * G_PI);
      cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
      cairo_fill_preserve (cr);
      cairo_set_source_rgb (cr, 0.05, 0.5, 0.25);
      cairo_set_line_width (cr, 2.0);
      cairo_stroke (cr);
    }

  /*  which side is up, for a card that lies on its side  */
  {
    gdouble x = scale * (c[0] + c[2]) / 2.0;
    gdouble y = scale * (c[1] + c[3]) / 2.0;
    gdouble a = atan2 (c[3] - c[1], c[2] - c[0]);

    cairo_save (cr);
    cairo_translate (cr, x, y);
    cairo_rotate (cr, a);
    cairo_move_to (cr, -9.0,  6.0);
    cairo_line_to (cr,  0.0, -8.0);
    cairo_line_to (cr,  9.0,  6.0);
    cairo_close_path (cr);
    cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
    cairo_fill_preserve (cr);
    cairo_set_source_rgb (cr, 0.05, 0.5, 0.25);
    cairo_stroke (cr);
    cairo_restore (cr);
  }
}

static gboolean
area_draw (GtkWidget   *area,
           cairo_t     *cr,
           PhotoDialog *window)
{
  gint    width  = gtk_widget_get_allocated_width  (area);
  gint    height = gtk_widget_get_allocated_height (area);
  gdouble x, y, scale;
  gint    i;

  cairo_set_source_rgba (cr, 0.5, 0.5, 0.5, 0.18);
  cairo_paint (cr);

  if (! window->photo)
    {
      const gdouble  dash[] = { 8.0, 6.0 };
      GdkRGBA        color;

      gtk_style_context_get_color (gtk_widget_get_style_context (area),
                                   gtk_widget_get_state_flags (area), &color);
      gdk_cairo_set_source_rgba (cr, &color);
      draw_text (area, cr, _("Drop photos here, or click to choose them"),
                 width / 2.0, height / 2.0);

      color.alpha *= 0.4;
      gdk_cairo_set_source_rgba (cr, &color);
      cairo_set_dash (cr, dash, 2, 0.0);
      cairo_set_line_width (cr, 2.0);
      cairo_rectangle (cr, MARGIN, MARGIN,
                       width - 2 * MARGIN, height - 2 * MARGIN);
      cairo_stroke (cr);

      return TRUE;
    }

  scale = get_place (window, &x, &y);
  cairo_translate (cr, x, y);

  cairo_save (cr);
  cairo_scale (cr,
               scale * window->photo->width  /
               gdk_pixbuf_get_width  (window->photo->preview),
               scale * window->photo->height /
               gdk_pixbuf_get_height (window->photo->preview));
  gdk_cairo_set_source_pixbuf (cr, window->photo->preview, 0.0, 0.0);
  cairo_paint (cr);
  cairo_restore (cr);

  if (window->photo->frames)
    for (i = window->photo->frames->len - 1; i >= 0; i--)
      draw_frame (window, cr,
                  &g_array_index (window->photo->frames, Frame, i),
                  i == window->frame, scale);

  return TRUE;
}

/*  @x and @y in the area. @corner is -1 if it is only inside of the frame  */
static gint
get_frame_at (PhotoDialog *window,
              gdouble      x,
              gdouble      y,
              gint        *corner)
{
  GArray  *frames = window->photo ? window->photo->frames : NULL;
  gdouble  scale, left, top;
  gdouble  nearest  = REACH;
  gdouble  smallest = G_MAXDOUBLE;
  gint     found    = -1;
  gint     i, k;

  *corner = -1;

  if (! frames)
    return -1;

  scale = get_place (window, &left, &top);

  for (i = 0; i < frames->len; i++)
    {
      const Frame *frame = &g_array_index (frames, Frame, i);

      for (k = 0; frame->chosen && k < 4; k++)
        {
          gdouble away = hypot (left + scale * frame->card.corners[2 * k]     - x,
                                top  + scale * frame->card.corners[2 * k + 1] - y);

          if (away < nearest)
            {
              nearest = away;
              *corner = k;
              found   = i;
            }
        }
    }

  if (found >= 0)
    return found;

  x = (x - left) / scale;
  y = (y - top)  / scale;

  for (i = 0; i < frames->len; i++)
    {
      const gdouble *c      = g_array_index (frames, Frame, i).card.corners;
      gboolean       inside = FALSE;
      gdouble        size   = get_frame_area (&g_array_index (frames, Frame, i));
      gint           j;

      for (k = 0, j = 3; k < 4; j = k++)
        {
          if ((c[2 * k + 1] > y) != (c[2 * j + 1] > y) &&
              x < ((c[2 * j] - c[2 * k]) * (y - c[2 * k + 1]) /
                   (c[2 * j + 1] - c[2 * k + 1]) + c[2 * k]))
            inside = ! inside;
        }

      /*  one on top of another is the smaller one  */
      if (inside && size < smallest)
        {
          smallest = size;
          found    = i;
        }
    }

  return found;
}

/*  Whether it goes around in one direction, without a dent  */
static gboolean
is_good_shape (const gdouble *c)
{
  gint k;

  for (k = 0; k < 4; k++)
    {
      const gdouble *p = c + 2 * k;
      const gdouble *q = c + 2 * ((k + 1) % 4);
      const gdouble *r = c + 2 * ((k + 2) % 4);

      if ((q[0] - p[0]) * (r[1] - q[1]) - (q[1] - p[1]) * (r[0] - q[0]) < 64.0)
        return FALSE;
    }

  return TRUE;
}


static void   choose_photos (PhotoDialog *window);

static gboolean
area_button_press (GtkWidget      *area,
                   GdkEventButton *event,
                   PhotoDialog    *window)
{
  if (event->type != GDK_BUTTON_PRESS || event->button != GDK_BUTTON_PRIMARY)
    return FALSE;

  if (! window->photo)
    {
      choose_photos (window);
      return TRUE;
    }

  window->frame = get_frame_at (window, event->x, event->y, &window->corner);
  window->moved = FALSE;
  gtk_widget_queue_draw (area);

  return TRUE;
}

static gboolean
area_motion (GtkWidget      *area,
             GdkEventMotion *event,
             PhotoDialog    *window)
{
  if (window->photo && window->corner >= 0 && window->frame >= 0)
    {
      GimpCard *card = &g_array_index (window->photo->frames, Frame,
                                       window->frame).card;
      gdouble   corners[8];
      gdouble   scale, left, top;

      scale = get_place (window, &left, &top);

      memcpy (corners, card->corners, sizeof (corners));
      corners[2 * window->corner]     = CLAMP ((event->x - left) / scale,
                                               0.0, window->photo->width);
      corners[2 * window->corner + 1] = CLAMP ((event->y - top) / scale,
                                               0.0, window->photo->height);

      if (is_good_shape (corners))
        {
          memcpy (card->corners, corners, sizeof (corners));
          window->moved = TRUE;
          gtk_widget_queue_draw (area);
        }
    }
  else
    {
      GdkCursor *cursor = NULL;
      gint       corner;
      gint       found  = get_frame_at (window, event->x, event->y, &corner);

      if (corner >= 0)
        cursor = gdk_cursor_new_from_name (gtk_widget_get_display (area), "grab");
      else if (found >= 0 || ! window->photo)
        cursor = gdk_cursor_new_from_name (gtk_widget_get_display (area), "pointer");

      gdk_window_set_cursor (gtk_widget_get_window (area), cursor);
      g_clear_object (&cursor);
    }

  return TRUE;
}

static gboolean
area_button_release (GtkWidget      *area,
                     GdkEventButton *event,
                     PhotoDialog    *window)
{
  if (window->photo && window->frame >= 0 && window->corner < 0 &&
      event->button == GDK_BUTTON_PRIMARY)
    {
      Frame *frame = &g_array_index (window->photo->frames, Frame,
                                     window->frame);

      frame->chosen = ! frame->chosen;
    }

  window->corner = -1;
  update (window);

  return TRUE;
}

static void
add_frame_clicked (PhotoDialog *window)
{
  if (window->photo && window->photo->frames)
    {
      photo_add_frame (window->photo, 0.2, FALSE);
      window->frame = window->photo->frames->len - 1;
      update (window);
    }
}

/*  What is at the left now is at the top then  */
static void
turn_clicked (PhotoDialog *window)
{
  GArray *frames = window->photo ? window->photo->frames : NULL;
  gint    i;

  if (! frames)
    return;

  /*  without a click before, the first that is chosen  */
  for (i = 0; window->frame < 0 && i < frames->len; i++)
    if (g_array_index (frames, Frame, i).chosen)
      window->frame = i;

  if (window->frame >= 0)
    {
      gdouble *c = g_array_index (frames, Frame, window->frame).card.corners;
      gdouble  last[2] = { c[6], c[7] };

      memmove (c + 2, c, 6 * sizeof (gdouble));
      c[0] = last[0];
      c[1] = last[1];
      update (window);
    }
}

static void
remove_photo_clicked (PhotoDialog *window)
{
  Photo *photo = window->photo;
  guint  i;

  /*  one that is being looked at has no frames yet  */
  if (! photo || ! photo->frames ||
      ! g_ptr_array_find (window->photos, photo, &i))
    return;

  window->photo = NULL;
  window->frame = window->corner = -1;

  gtk_widget_destroy (GTK_WIDGET (gtk_flow_box_get_child_at_index (GTK_FLOW_BOX (window->thumbs),
                                                                   i)));
  g_ptr_array_remove_index (window->photos, i);

  if (window->photos->len)
    {
      i = MIN (i, window->photos->len - 1);
      window->photo = g_ptr_array_index (window->photos, i);
      gtk_flow_box_select_child (GTK_FLOW_BOX (window->thumbs),
                                 gtk_flow_box_get_child_at_index (GTK_FLOW_BOX (window->thumbs),
                                                                  i));
    }

  update (window);
}

static void
thumb_chosen (GtkFlowBox  *thumbs,
              PhotoDialog *window)
{
  GList *chosen = gtk_flow_box_get_selected_children (thumbs);

  if (chosen)
    {
      gint i = gtk_flow_box_child_get_index (chosen->data);

      if (i < window->photos->len)
        {
          window->photo  = g_ptr_array_index (window->photos, i);
          window->frame  = -1;
          window->corner = -1;
          update (window);
        }

      g_list_free (chosen);
    }
}

static void
add_photos (PhotoDialog *window,
            GSList      *files)
{
  GSList  *iter;
  GString *problems = g_string_new (NULL);
  gint     first    = window->photos->len;

  if (window->making)
    {
      g_string_free (problems, TRUE);
      return;
    }

  /*  opening a file may run the main loop: the window must stay  */
  g_object_ref (window->dialog);
  gimp_set_busy (window->context->gimp);

  for (iter = files; iter; iter = g_slist_next (iter))
    {
      GError *error = NULL;
      Photo  *photo = photo_new (window, iter->data, &error);

      if (photo)
        {
          GdkPixbuf *small = make_smaller (photo->preview, THUMB);
          GtkWidget *image = gtk_image_new_from_pixbuf (small);

          g_object_unref (small);
          gtk_widget_set_tooltip_text (image, photo->name);
          g_ptr_array_add (window->photos, photo);
          gtk_container_add (GTK_CONTAINER (window->thumbs), image);
          gtk_widget_show_all (window->thumbs);
        }
      else
        {
          g_string_append_printf (problems, "%s%s: %s",
                                  problems->len ? "\n" : "",
                                  gimp_file_get_utf8_name (iter->data),
                                  error ? error->message :
                                  _("The file could not be read."));
        }

      g_clear_error (&error);
    }

  gimp_unset_busy (window->context->gimp);

  if (window->photos->len > first)
    gtk_flow_box_select_child (GTK_FLOW_BOX (window->thumbs),
                               gtk_flow_box_get_child_at_index (GTK_FLOW_BOX (window->thumbs),
                                                                first));

  if (problems->len)
    gimp_message_literal (window->context->gimp, G_OBJECT (window->dialog),
                          GIMP_MESSAGE_ERROR, problems->str);

  g_string_free (problems, TRUE);

  look_for_next (window);
  g_object_unref (window->dialog);
}

static void
chooser_response (GtkNativeDialog *chooser,
                  gint             response,
                  PhotoDialog     *window)
{
  GSList *files = NULL;

  if (response == GTK_RESPONSE_ACCEPT)
    files = gtk_file_chooser_get_files (GTK_FILE_CHOOSER (chooser));

  g_object_set_data (G_OBJECT (window->dialog), "chooser", NULL);

  if (files)
    add_photos (window, files);

  g_slist_free_full (files, g_object_unref);
}

static void
choose_photos (PhotoDialog *window)
{
  GtkFileChooserNative *chooser;
  GtkFileFilter        *filter;
  const gchar          *folder;

  if (g_object_get_data (G_OBJECT (window->dialog), "chooser"))
    return;

  chooser = gtk_file_chooser_native_new (_("Choose Photos"),
                                         GTK_WINDOW (window->dialog),
                                         GTK_FILE_CHOOSER_ACTION_OPEN,
                                         _("_Add"), NULL);
  gtk_native_dialog_set_modal (GTK_NATIVE_DIALOG (chooser), TRUE);
  gtk_file_chooser_set_select_multiple (GTK_FILE_CHOOSER (chooser), TRUE);

  folder = g_get_user_special_dir (G_USER_DIRECTORY_PICTURES);
  if (folder)
    gtk_file_chooser_set_current_folder (GTK_FILE_CHOOSER (chooser), folder);

  filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (filter, _("Pictures"));
  gtk_file_filter_add_mime_type (filter, "image/*");
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (chooser), filter);

  /*  it goes away with the window  */
  g_object_set_data_full (G_OBJECT (window->dialog), "chooser", chooser,
                          g_object_unref);
  g_signal_connect (chooser, "response",
                    G_CALLBACK (chooser_response), window);
  gtk_native_dialog_show (GTK_NATIVE_DIALOG (chooser));
}

static void
photos_dropped (GtkWidget        *widget,
                GdkDragContext   *context,
                gint              x,
                gint              y,
                GtkSelectionData *data,
                guint             info,
                guint             time,
                PhotoDialog      *window)
{
  gchar  **uris  = gtk_selection_data_get_uris (data);
  GSList  *files = NULL;
  gint     i;

  for (i = 0; uris && uris[i]; i++)
    files = g_slist_append (files, g_file_new_for_uri (uris[i]));

  if (files)
    add_photos (window, files);

  g_slist_free_full (files, g_object_unref);
  g_strfreev (uris);
}

static void
dialog_response (GtkWidget   *dialog,
                 gint         response,
                 PhotoDialog *window)
{
  Gimp        *gimp = window->context->gimp;
  GimpDisplay *display;

  if (response != GTK_RESPONSE_OK)
    {
      /*  the first click only stops the work  */
      if (window->making)
        {
          task_cancel (window);
          stop_making (window);
          update (window);
        }
      else
        {
          gtk_widget_destroy (dialog);
        }
      return;
    }

  display = gimp_context_get_display (window->context);

  if (! display && gimp_get_display_iter (gimp))
    display = gimp_get_display_iter (gimp)->data;

  /*  this asks before it downloads something  */
  if (display)
    remove_object_get_model (display, window->dialog, start_making);
  else
    start_making (NULL, NULL);
}

static void
photo_dialog_free (PhotoDialog *window)
{
  task_cancel (window);
  stop_making (window);
  g_clear_handle_id (&window->pulse_id, g_source_remove);
  g_clear_handle_id (&window->ahead_id, g_source_remove);
  g_ptr_array_unref (window->ready);

  if (the_window == window)
    the_window = NULL;

  g_queue_free (window->orders);
  g_ptr_array_unref (window->photos);
  g_object_unref (window->context);
  g_free (window);
}


/*  What is needed for the first photo is loaded while it is being chosen  */
static gpointer
get_ready_in_thread (gpointer model)
{
  gimp_object_finder_is_available ();
  gimp_text_finder_is_available ();

  if (model)
    gimp_photo_filler_prepare (model);

  g_free (model);

  return NULL;
}


/*  public functions  */

GtkWidget *
photo_template_dialog_new (GimpContext *context)
{
  PhotoDialog *window;
  GtkWidget   *dialog;
  GtkWidget   *vbox;
  GtkWidget   *hbox;
  GtkWidget   *button;
  GtkWidget   *label;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  window = the_window = g_new0 (PhotoDialog, 1);

  window->context = g_object_ref (context);
  window->photos  = g_ptr_array_new_with_free_func ((GDestroyNotify) photo_free);
  window->ready   = g_ptr_array_new_with_free_func ((GDestroyNotify) task_free);
  window->orders  = g_queue_new ();
  window->frame   = -1;
  window->corner  = -1;

  g_thread_unref (g_thread_new ("photo-template", get_ready_in_thread,
                                remove_object_find_model ()));

  window->dialog = dialog =
    gimp_dialog_new (_("Template from a Photo"), "gimp-photo-template",
                     NULL, 0,
                     gimp_standard_help_func, GIMP_HELP_FILE_NEW,

                     _("_Cancel"),            GTK_RESPONSE_CANCEL,
                     _("_Make the Template"), GTK_RESPONSE_OK,

                     NULL);

  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
  gimp_dialog_set_alternative_button_order (GTK_DIALOG (dialog),
                                            GTK_RESPONSE_OK,
                                            GTK_RESPONSE_CANCEL,
                                            -1);
  gtk_window_set_default_size (GTK_WINDOW (dialog), 880, 740);

  g_object_set_data_full (G_OBJECT (dialog), "gimp-photo-template", window,
                          (GDestroyNotify) photo_dialog_free);
  g_signal_connect (dialog, "response",
                    G_CALLBACK (dialog_response), window);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                      vbox, TRUE, TRUE, 0);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);

  window->text = gtk_label_new (NULL);
  gtk_label_set_line_wrap (GTK_LABEL (window->text), TRUE);
  gtk_label_set_xalign (GTK_LABEL (window->text), 0.0);
  gtk_label_set_width_chars (GTK_LABEL (window->text), 30);
  gtk_box_pack_start (GTK_BOX (hbox), window->text, TRUE, TRUE, 0);

  button = gtk_button_new_with_mnemonic (_("_Add Photos..."));
  gtk_widget_set_valign (button, GTK_ALIGN_START);
  g_signal_connect_swapped (button, "clicked",
                            G_CALLBACK (choose_photos), window);
  gtk_box_pack_end (GTK_BOX (hbox), button, FALSE, FALSE, 0);

  /*  all photos, when there is more than one  */
  window->thumbs_window = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (window->thumbs_window),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_widget_set_size_request (window->thumbs_window, -1, THUMB + 24);
  gtk_box_pack_start (GTK_BOX (vbox), window->thumbs_window, FALSE, FALSE, 0);

  window->thumbs = gtk_flow_box_new ();
  gtk_flow_box_set_selection_mode (GTK_FLOW_BOX (window->thumbs),
                                   GTK_SELECTION_BROWSE);
  gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (window->thumbs), 20);
  gtk_widget_set_valign (window->thumbs, GTK_ALIGN_START);
  gtk_container_add (GTK_CONTAINER (window->thumbs_window), window->thumbs);
  g_signal_connect (window->thumbs, "selected-children-changed",
                    G_CALLBACK (thumb_chosen), window);

  window->area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (window->area, 320, 240);
  gtk_widget_add_events (window->area,
                         GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK |
                         GDK_POINTER_MOTION_MASK);
  g_signal_connect (window->area, "draw",
                    G_CALLBACK (area_draw), window);
  g_signal_connect (window->area, "button-press-event",
                    G_CALLBACK (area_button_press), window);
  g_signal_connect (window->area, "button-release-event",
                    G_CALLBACK (area_button_release), window);
  g_signal_connect (window->area, "motion-notify-event",
                    G_CALLBACK (area_motion), window);
  gtk_box_pack_start (GTK_BOX (vbox), window->area, TRUE, TRUE, 0);

  gtk_drag_dest_set (dialog, GTK_DEST_DEFAULT_ALL, NULL, 0, GDK_ACTION_COPY);
  gtk_drag_dest_add_uri_targets (dialog);
  g_signal_connect (dialog, "drag-data-received",
                    G_CALLBACK (photos_dropped), window);

  window->tools = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), window->tools, FALSE, FALSE, 0);

  button = gtk_button_new_with_mnemonic (_("Add a _Frame"));
  gtk_widget_set_tooltip_text (button,
                               _("For a card that was not found. Drag its "
                                 "corners to those of the card"));
  g_signal_connect_swapped (button, "clicked",
                            G_CALLBACK (add_frame_clicked), window);
  gtk_box_pack_start (GTK_BOX (window->tools), button, FALSE, FALSE, 0);

  button = gtk_button_new_with_mnemonic (_("_Turn"));
  gtk_widget_set_tooltip_text (button,
                               _("The small arrow shows which side is up. "
                                 "This moves it to the next side"));
  g_signal_connect_swapped (button, "clicked",
                            G_CALLBACK (turn_clicked), window);
  gtk_box_pack_start (GTK_BOX (window->tools), button, FALSE, FALSE, 0);

  button = gtk_button_new_with_mnemonic (_("Remove _Photo"));
  g_signal_connect_swapped (button, "clicked",
                            G_CALLBACK (remove_photo_clicked), window);
  gtk_box_pack_end (GTK_BOX (window->tools), button, FALSE, FALSE, 0);

  window->light = gtk_check_button_new_with_mnemonic (_("_Remove shadows and "
                                                        "uneven light"));
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (window->light), TRUE);
  gtk_widget_set_margin_start (window->light, 12);
  g_signal_connect_swapped (window->light, "toggled",
                            G_CALLBACK (update), window);
  gtk_box_pack_start (GTK_BOX (window->tools), window->light, FALSE, FALSE, 0);

  window->progress = gtk_progress_bar_new ();
  gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (window->progress), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), window->progress, FALSE, FALSE, 0);

  label = gtk_label_new (_("Everything stays on this computer. Use designs "
                           "that you made, or that you may copy."));
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gimp_label_set_attributes (GTK_LABEL (label),
                             PANGO_ATTR_STYLE, PANGO_STYLE_ITALIC,
                             -1);
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  gtk_widget_show_all (vbox);
  update (window);

  window->pulse_id = g_timeout_add (PULSE_INTERVAL, pulse, window);

  return dialog;
}
