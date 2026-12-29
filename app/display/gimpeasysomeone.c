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

/* gimpeasysomeone.c — "Who do you want?": people are chosen with a click.
 *
 * exports: see gimpeasysomeone.h
 * used_by: app/display/gimpeasypanel.c → easy_panel_someone_chosen()
 * related: app/core/gimpobjectfinder.cc finds people and things,
 *          app/core/gimpfacefinder.cc finds the faces before that,
 *          app/core/gimpsegmentation.cc makes the hair right at the end
 * rules:   Whoever is found is shown with a sign on them, nobody has to guess
 *          where to click. A click on something else finds that.
 *          The threads only touch their job, never the window.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-28 | easy mode | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimpfacefinder.h"
#include "core/gimpobjectfinder.h"
#include "core/gimpsegmentation.h"

#include "gimpeasysomeone.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define MAX_PEOPLE   12
#define SIGN_SIZE    17.0
#define OUTLINE      3       /*  pixels of the small photo               */
#define MAX_RESULT   2400    /*  larger people are not needed in a photo  */


/*  Someone or something, in the coordinates of the small photo  */
typedef struct
{
  gfloat          *mask;
  cairo_surface_t *shape;
  cairo_surface_t *outline;
  gdouble          x, y;          /*  of the sign           */
  gdouble          face_size;
  gboolean         chosen;
} Thing;

typedef struct
{
  gdouble x, y;                   /*  between the eyes      */
  gdouble size;
  gdouble down[2];
} Face;

typedef struct
{
  GtkWidget           *dialog;    /*  NULL when it is closed  */
  GtkWidget           *title;
  GtkWidget           *area;
  GtkWidget           *bar;
  GtkWidget           *ok;

  GeglBuffer          *photo;
  GeglBuffer          *small;
  cairo_surface_t     *surface;
  gint                 width;     /*  of the small photo      */
  gint                 height;
  gdouble              reduced;   /*  small / large           */

  GArray              *faces;
  GPtrArray           *things;
  gint                 hover;

  gboolean             busy;
  gint                 n_looked;

  GimpEasySomeoneFunc  func;
  gpointer             data;
} Someone;

/*  What a thread has found  */
typedef struct
{
  Someone  *someone;
  Thing    *thing;                /*  or NULL                 */
  gboolean  last;
} Found;

typedef struct
{
  Someone *someone;
  gdouble  x, y;
} Click;


/*  private functions  */

static void
thing_free (Thing *thing)
{
  g_free (thing->mask);
  g_clear_pointer (&thing->shape,   cairo_surface_destroy);
  g_clear_pointer (&thing->outline, cairo_surface_destroy);
  g_free (thing);
}

static void
someone_clear (Someone *someone)
{
  g_clear_object (&someone->photo);
  g_clear_object (&someone->small);
  g_clear_pointer (&someone->surface, cairo_surface_destroy);
  g_clear_pointer (&someone->faces,   g_array_unref);
  g_clear_pointer (&someone->things,  g_ptr_array_unref);
}

static void
someone_unref (Someone *someone)
{
  g_atomic_rc_box_release_full (someone, (GDestroyNotify) someone_clear);
}

static gboolean
thing_is_at (Someone *someone,
             Thing   *thing,
             gdouble  x,
             gdouble  y)
{
  gint ix = floor (x);
  gint iy = floor (y);

  return (ix >= 0 && iy >= 0 && ix < someone->width && iy < someone->height &&
          thing->mask[iy * someone->width + ix] > 0.5f);
}

/*  finding, in a thread  */

static cairo_surface_t *
new_shape (const guchar *alpha,
           gint          width,
           gint          height)
{
  cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_A8,
                                                         width, height);
  gint             y;

  cairo_surface_flush (surface);
  for (y = 0; y < height; y++)
    memcpy (cairo_image_surface_get_data (surface) +
            y * cairo_image_surface_get_stride (surface),
            alpha + y * width, width);
  cairo_surface_mark_dirty (surface);

  return surface;
}

/*  Takes @mask. NULL if there is almost nothing in it  */
static Thing *
thing_new (Someone    *someone,
           GeglBuffer *mask,
           gdouble     x,
           gdouble     y)
{
  gint    w     = someone->width;
  gint    h     = someone->height;
  Thing  *thing = g_new0 (Thing, 1);
  guchar *alpha;
  guchar *line;
  gdouble sum = 0.0;
  gint    i, j, dx, dy;

  thing->mask = g_new (gfloat, (gsize) w * h);
  gegl_buffer_get (mask, GEGL_RECTANGLE (0, 0, w, h), 1.0,
                   babl_format ("Y float"), thing->mask,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  g_object_unref (mask);

  alpha = g_new (guchar, (gsize) w * h);
  line  = g_new0 (guchar, (gsize) w * h);

  for (i = 0; i < w * h; i++)
    {
      gfloat v = CLAMP (thing->mask[i], 0.0f, 1.0f);

      alpha[i]  = v * 255.0f + 0.5f;
      sum      += v;
    }

  if (sum < 0.0008 * w * h)
    {
      g_free (alpha);
      g_free (line);
      thing_free (thing);
      return NULL;
    }

  /*  a line around it  */
  for (j = 0; j < h; j++)
    for (i = 0; i < w; i++)
      {
        gboolean in = alpha[j * w + i] > 127;

        if (in && ((i > 0     && alpha[j * w + i - 1] < 128)   ||
                   (i < w - 1 && alpha[j * w + i + 1] < 128)   ||
                   (j > 0     && alpha[(j - 1) * w + i] < 128) ||
                   (j < h - 1 && alpha[(j + 1) * w + i] < 128)))
          for (dy = -OUTLINE; dy <= OUTLINE; dy++)
            for (dx = -OUTLINE; dx <= OUTLINE; dx++)
              {
                gint   px = i + dx;
                gint   py = j + dy;
                gfloat a  = (OUTLINE - 0.5f - sqrtf (dx * dx + dy * dy)) * 255.0f;

                if (px >= 0 && py >= 0 && px < w && py < h && a > 0.0f)
                  line[py * w + px] = MAX (line[py * w + px],
                                           (guchar) MIN (a, 255.0f));
              }
      }

  thing->shape   = new_shape (alpha, w, h);
  thing->outline = new_shape (line,  w, h);
  thing->x       = x;
  thing->y       = y;

  g_free (alpha);
  g_free (line);

  return thing;
}

static gfloat
get_at (GeglBuffer *mask,
        gdouble     x,
        gdouble     y)
{
  gfloat v = 0.0f;

  gegl_buffer_sample (mask, x, y, NULL, &v, babl_format ("Y float"),
                      GEGL_SAMPLER_NEAREST, GEGL_ABYSS_NONE);

  return v;
}

static gboolean
has_other_face (Someone    *someone,
                GeglBuffer *mask,
                gint        face)
{
  gint i;

  for (i = 0; i < someone->faces->len; i++)
    if (i != face)
      {
        Face *f = &g_array_index (someone->faces, Face, i);

        if (get_at (mask, f->x, f->y) > 0.5f)
          return TRUE;
      }

  return FALSE;
}

/*  One person, also if someone else is close to them  */
static GeglBuffer *
find_person (Someone *someone,
             gint     face)
{
  Face       *f        = &g_array_index (someone->faces, Face, face);
  gdouble     points[2 * (MAX_PEOPLE + 2)];
  gint        n_on     = 1;
  gint        n_away   = 0;
  gdouble     chest_x  = f->x + 3.4 * f->down[0];
  gdouble     chest_y  = f->y + 3.4 * f->down[1];
  GeglBuffer *mask;
  gint        i;

  points[0] = f->x + 0.5 * f->down[0];
  points[1] = f->y + 0.5 * f->down[1];

  if (chest_x > 1 && chest_y > 1 &&
      chest_x < someone->width - 1 && chest_y < someone->height - 1)
    {
      points[2] = chest_x;
      points[3] = chest_y;
      n_on      = 2;
    }

  mask = gimp_object_finder_find (someone->small, someone->small, NULL,
                                  points, n_on, GIMP_OBJECT_LARGEST, FALSE);

  if (mask && ! has_other_face (someone, mask, face) &&
      get_at (mask, f->x, f->y) > 0.5f)
    return mask;

  g_clear_object (&mask);

  for (i = 0; i < someone->faces->len && n_away < MAX_PEOPLE; i++)
    if (i != face)
      {
        Face *other = &g_array_index (someone->faces, Face, i);

        points[2 * (n_on + n_away)]     = other->x;
        points[2 * (n_on + n_away) + 1] = other->y;
        n_away++;
      }

  if (n_away)
    mask = gimp_object_finder_find_between (someone->small, points, n_on, n_away);

  if (mask && get_at (mask, f->x, f->y) > 0.5f &&
      ! has_other_face (someone, mask, face))
    return mask;

  g_clear_object (&mask);

  mask = gimp_object_finder_find (someone->small, someone->small, NULL,
                                  points, 1, GIMP_OBJECT_WHOLE, FALSE);

  if (mask && get_at (mask, f->x, f->y) <= 0.5f)
    g_clear_object (&mask);

  return mask;
}

static gboolean someone_found (gpointer data);

static void
send_found (Someone  *someone,
            Thing    *thing,
            gboolean  last)
{
  Found *found = g_new (Found, 1);

  found->someone = g_atomic_rc_box_acquire (someone);
  found->thing   = thing;
  found->last    = last;
  g_idle_add (someone_found, found);
}

static gpointer
find_people_thread (gpointer data)
{
  Someone *someone = data;
  gint     i;

  gimp_object_finder_prepare (someone->small);

  for (i = 0; i < someone->faces->len; i++)
    {
      Face       *f     = &g_array_index (someone->faces, Face, i);
      GeglBuffer *mask  = NULL;
      Thing      *thing = NULL;

      /*  the window is closed  */
      if (g_atomic_pointer_get (&someone->dialog))
        mask = find_person (someone, i);

      if (mask)
        thing = thing_new (someone, mask,
                           f->x + 2.3 * f->down[0], f->y + 2.3 * f->down[1]);
      if (thing)
        {
          thing->face_size = f->size;
          thing->x = CLAMP (thing->x, SIGN_SIZE, someone->width  - SIGN_SIZE);
          thing->y = CLAMP (thing->y, SIGN_SIZE, someone->height - SIGN_SIZE);
        }

      send_found (someone, thing, FALSE);
    }

  send_found (someone, NULL, TRUE);
  someone_unref (someone);

  return NULL;
}

static gpointer
find_click_thread (gpointer data)
{
  Click      *click    = data;
  Someone    *someone  = click->someone;
  gdouble     point[2] = { click->x, click->y };
  GeglBuffer *mask;
  Thing      *thing    = NULL;

  mask = gimp_object_finder_find (someone->small, someone->small, NULL,
                                  point, 1, GIMP_OBJECT_LARGEST, FALSE);
  if (mask)
    thing = thing_new (someone, mask, click->x, click->y);

  if (thing)
    thing->chosen = TRUE;

  send_found (someone, thing, TRUE);
  someone_unref (someone);
  g_free (click);

  return NULL;
}

/*  the result, also in a thread  */

static gfloat
sample (const gfloat *mask,
        gint          w,
        gint          h,
        gdouble       x,
        gdouble       y)
{
  gint    x0 = CLAMP ((gint) floor (x), 0, w - 1);
  gint    y0 = CLAMP ((gint) floor (y), 0, h - 1);
  gint    x1 = MIN (x0 + 1, w - 1);
  gint    y1 = MIN (y0 + 1, h - 1);
  gfloat  fx = CLAMP (x - x0, 0.0, 1.0);
  gfloat  fy = CLAMP (y - y0, 0.0, 1.0);

  return ((mask[y0 * w + x0] * (1 - fx) + mask[y0 * w + x1] * fx) * (1 - fy) +
          (mask[y1 * w + x0] * (1 - fx) + mask[y1 * w + x1] * fx) * fy);
}

static gboolean
someone_finished (gpointer data)
{
  GTask           *task    = data;
  Someone         *someone = g_task_get_task_data (task);
  GimpEasySomeone *result  = g_task_propagate_pointer (task, NULL);

  if (someone->dialog && result)
    {
      GimpEasySomeoneFunc func      = someone->func;
      gpointer            func_data = someone->data;

      /*  the window goes away first, then the person appears  */
      gtk_widget_destroy (someone->dialog);
      func (result, func_data);
    }

  if (result)
    {
      g_clear_object (&result->colors);
      g_clear_object (&result->mask);
      g_free (result);
    }

  g_object_unref (task);

  return G_SOURCE_REMOVE;
}

static void
finish_thread (GTask        *task,
               gpointer      source,
               gpointer      data,
               GCancellable *cancellable)
{
  Someone         *someone = data;
  GimpEasySomeone *result  = g_new0 (GimpEasySomeone, 1);
  gint             w       = someone->width;
  gint             h       = someone->height;
  gfloat          *mask    = g_new0 (gfloat, (gsize) w * h);
  gint             x1 = w, y1 = h, x2 = -1, y2 = -1;
  gint             n_faces = 0;
  gint             at_edge = 0;
  gint             i, x, y;
  gdouble          scale, margin;
  gdouble          left, top, right, bottom;
  gint             width, height;
  gfloat          *row;
  GeglBuffer      *rough;

  for (i = 0; i < someone->things->len; i++)
    {
      Thing *thing = g_ptr_array_index (someone->things, i);

      if (! thing->chosen)
        continue;

      for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
          {
            gfloat v = thing->mask[y * w + x];

            if (v > 0.2f)
              {
                x1 = MIN (x1, x);
                x2 = MAX (x2, x);
                y1 = MIN (y1, y);
                y2 = MAX (y2, y);
              }
            mask[y * w + x] = MAX (mask[y * w + x], v);
          }

      if (thing->face_size > 0.0)
        {
          result->face_size += thing->face_size;
          n_faces++;
        }
    }

  for (x = 0; x < w; x++)
    at_edge += mask[(h - 2) * w + x] > 0.5f;
  result->is_cut_off = at_edge > 0.2 * MAX (1, x2 - x1);

  /*  hair is finer than the network can see  */
  margin = 0.02 * MAX (w, h);
  left   = MAX (0.0, x1 - margin)     / someone->reduced;
  top    = MAX (0.0, y1 - margin)     / someone->reduced;
  right  = MIN (w, x2 + 1.0 + margin) / someone->reduced;
  bottom = MIN (h, y2 + 1.0 + margin) / someone->reduced;

  scale  = MIN (1.0, MAX_RESULT / MAX (right - left, bottom - top));
  width  = MAX (1, floor ((right - left) * scale));
  height = MAX (1, floor ((bottom - top) * scale));

  if (n_faces)
    result->face_size *= scale / (n_faces * someone->reduced);

  result->colors = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                                    gegl_buffer_get_format (someone->photo));
  rough          = gegl_buffer_new (GEGL_RECTANGLE (0, 0, width, height),
                                    babl_format ("Y float"));

  {
    const Babl *format = babl_format_with_space ("R'G'B'A float",
                                                 gegl_buffer_get_format (someone->photo));

    row = g_new (gfloat, (gsize) width * 4 * 64);

    for (y = 0; y < height; y += 64)
      {
        GeglRectangle rect = { 0, y, width, MIN (64, height - y) };
        GeglRectangle from = { floor (left * scale), floor (top * scale) + y,
                               width, rect.height };

        gegl_buffer_get (someone->photo, &from, scale, format, row,
                         GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
        gegl_buffer_set (result->colors, &rect, 0, format, row,
                         GEGL_AUTO_ROWSTRIDE);
      }
  }

  for (y = 0; y < height; y++)
    {
      for (x = 0; x < width; x++)
        row[x] = sample (mask, w, h,
                         (left + (x + 0.5) / scale) * someone->reduced - 0.5,
                         (top  + (y + 0.5) / scale) * someone->reduced - 0.5);

      gegl_buffer_set (rough, GEGL_RECTANGLE (0, y, width, 1), 0,
                       babl_format ("Y float"), row, GEGL_AUTO_ROWSTRIDE);
    }

  g_free (row);
  g_free (mask);

  result->mask = gimp_segmentation_refine_edges (result->colors, rough,
                                                 CLAMP (MAX (width, height) / 110,
                                                        3, 14));
  if (result->mask)
    g_object_unref (rough);
  else
    result->mask = rough;

  g_task_return_pointer (task, result, NULL);
}

static void
someone_finished_ready (GObject      *source,
                        GAsyncResult *result,
                        gpointer      data)
{
  someone_finished (g_object_ref (result));
}

/*  the window  */

static gint
get_n_chosen (Someone *someone)
{
  gint n = 0;
  gint i;

  for (i = 0; i < someone->things->len; i++)
    n += ((Thing *) g_ptr_array_index (someone->things, i))->chosen;

  return n;
}

static void
someone_update (Someone *someone)
{
  gint         n_things = someone->things->len;
  gint         n_chosen = get_n_chosen (someone);
  const gchar *text;

  if (! someone->dialog)
    return;

  if (someone->busy)
    text = NULL;
  else if (n_chosen)
    text = _("Good! Click on more people, or put them into your photo.");
  else if (n_things)
    text = _("Click on the person you want. You can choose several.");
  else
    text = _("Click on what you want: a person, an animal or a thing.");

  if (text)
    gtk_label_set_text (GTK_LABEL (someone->title), text);

  gtk_widget_set_opacity (someone->bar, someone->busy ? 1.0 : 0.0);
  gtk_widget_set_sensitive (someone->ok, n_chosen > 0 && ! someone->busy);
  gtk_widget_queue_draw (someone->area);
}

static void
someone_set_busy (Someone     *someone,
                  const gchar *text)
{
  someone->busy = TRUE;
  gtk_label_set_text (GTK_LABEL (someone->title), text);
  gtk_progress_bar_set_text (GTK_PROGRESS_BAR (someone->bar), NULL);
  someone_update (someone);
}

static gboolean
someone_pulse (gpointer data)
{
  Someone *someone = data;

  if (! someone->dialog)
    return G_SOURCE_REMOVE;

  /*  otherwise it shows how many were looked for  */
  if (someone->busy && someone->n_looked < 0)
    gtk_progress_bar_pulse (GTK_PROGRESS_BAR (someone->bar));

  return G_SOURCE_CONTINUE;
}

static gboolean
someone_found (gpointer data)
{
  Found   *found   = data;
  Someone *someone = found->someone;
  Thing   *thing   = found->thing;

  if (thing && someone->dialog)
    g_ptr_array_add (someone->things, thing);
  else if (thing)
    thing_free (thing);

  if (someone->dialog)
    {
      if (! found->last && someone->n_looked >= 0)
        {
          someone->n_looked++;
          gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (someone->bar),
                                         (1.0 + someone->n_looked) /
                                         (1.0 + someone->faces->len));
        }

      if (found->last)
        {
          gboolean first = someone->n_looked >= 0;

          someone->busy     = FALSE;
          someone->n_looked = -1;

          /*  nobody else can be meant  */
          if (first && someone->things->len == 1)
            ((Thing *) g_ptr_array_index (someone->things, 0))->chosen = TRUE;
        }

      someone_update (someone);

      if (found->last && ! thing && someone->things->len && ! get_n_chosen (someone))
        gtk_widget_queue_draw (someone->area);
    }

  someone_unref (someone);
  g_free (found);

  return G_SOURCE_REMOVE;
}

/*  After the photo is on the screen: this takes a moment, and can only be done
 *  here
 */
static gboolean
someone_start (gpointer data)
{
  Someone *someone = data;
  GArray  *faces;
  gint     i;

  if (! someone->dialog)
    return G_SOURCE_REMOVE;

  faces = (gimp_face_finder_is_available () ?
           gimp_face_finder_find (someone->photo) : NULL);

  for (i = 0; faces && i < MIN (faces->len, MAX_PEOPLE); i++)
    {
      GimpFaceFrame frame;
      Face          face;

      gimp_face_get_frame (&g_array_index (faces, GimpFace, i), &frame);
      face.x       = frame.x       * someone->reduced;
      face.y       = frame.y       * someone->reduced;
      face.size    = frame.size    * someone->reduced;
      face.down[0] = frame.down[0] * someone->reduced;
      face.down[1] = frame.down[1] * someone->reduced;
      g_array_append_val (someone->faces, face);
    }

  g_clear_pointer (&faces, g_array_unref);

  gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (someone->bar),
                                 1.0 / (1.0 + someone->faces->len));

  g_thread_unref (g_thread_new ("find-people", find_people_thread,
                                g_atomic_rc_box_acquire (someone)));

  return G_SOURCE_REMOVE;
}

/*  Where the photo is in the window  */
static gdouble
someone_get_place (Someone *someone,
                   gdouble *x,
                   gdouble *y)
{
  gdouble w     = gtk_widget_get_allocated_width  (someone->area);
  gdouble h     = gtk_widget_get_allocated_height (someone->area);
  gdouble scale = MIN (w / someone->width, h / someone->height);

  *x = (w - someone->width  * scale) / 2.0;
  *y = (h - someone->height * scale) / 2.0;

  return scale;
}

static void
draw_sign (cairo_t  *cr,
           gdouble   x,
           gdouble   y,
           gboolean  chosen,
           gboolean  hover)
{
  gdouble r = SIGN_SIZE * (hover ? 1.15 : 1.0);

  cairo_arc (cr, x, y + 1.5, r + 1.5, 0.0, 2.0 * G_PI);
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.35);
  cairo_fill (cr);

  cairo_arc (cr, x, y, r, 0.0, 2.0 * G_PI);
  if (chosen)
    cairo_set_source_rgb (cr, 0.13, 0.48, 0.95);
  else
    cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
  cairo_fill_preserve (cr);
  cairo_set_line_width (cr, 2.0);
  cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
  cairo_stroke (cr);

  cairo_set_line_width (cr, 3.0);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);

  if (chosen)
    {
      cairo_move_to (cr, x - 0.42 * r, y + 0.02 * r);
      cairo_line_to (cr, x - 0.10 * r, y + 0.36 * r);
      cairo_line_to (cr, x + 0.45 * r, y - 0.32 * r);
    }
  else
    {
      cairo_set_source_rgb (cr, 0.13, 0.48, 0.95);
      cairo_move_to (cr, x - 0.45 * r, y);
      cairo_line_to (cr, x + 0.45 * r, y);
      cairo_move_to (cr, x, y - 0.45 * r);
      cairo_line_to (cr, x, y + 0.45 * r);
    }

  cairo_stroke (cr);
}

static gboolean
someone_draw (GtkWidget *area,
              cairo_t   *cr,
              Someone   *someone)
{
  gdouble  x, y;
  gdouble  scale  = someone_get_place (someone, &x, &y);
  gint     chosen = get_n_chosen (someone);
  gint     i;

  cairo_save (cr);
  cairo_translate (cr, x, y);
  cairo_scale (cr, scale, scale);
  cairo_rectangle (cr, 0, 0, someone->width, someone->height);
  cairo_clip (cr);
  cairo_set_source_surface (cr, someone->surface, 0, 0);
  cairo_paint (cr);

  /*  what stays behind gets darker  */
  if (chosen)
    {
      cairo_push_group (cr);
      cairo_set_source_rgba (cr, 0.05, 0.06, 0.08, 1.0);
      cairo_paint (cr);
      cairo_set_operator (cr, CAIRO_OPERATOR_DEST_OUT);
      cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 1.0);

      for (i = 0; i < someone->things->len; i++)
        {
          Thing *thing = g_ptr_array_index (someone->things, i);

          if (thing->chosen)
            cairo_mask_surface (cr, thing->shape, 0, 0);
        }

      cairo_pop_group_to_source (cr);
      cairo_paint_with_alpha (cr, 0.66);
    }

  for (i = 0; i < someone->things->len; i++)
    {
      Thing *thing = g_ptr_array_index (someone->things, i);

      if (thing->chosen)
        cairo_set_source_rgb (cr, 0.20, 0.55, 1.0);
      else if (i == someone->hover)
        cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
      else
        continue;

      cairo_mask_surface (cr, thing->outline, 0, 0);
    }

  cairo_restore (cr);

  for (i = 0; i < someone->things->len; i++)
    {
      Thing *thing = g_ptr_array_index (someone->things, i);

      draw_sign (cr, x + thing->x * scale, y + thing->y * scale,
                 thing->chosen, i == someone->hover);
    }

  return TRUE;
}

/*  The number of who is there, or -1  */
static gint
someone_get_at (Someone *someone,
                gdouble  wx,
                gdouble  wy,
                gdouble *px,
                gdouble *py)
{
  gdouble x, y;
  gdouble scale = someone_get_place (someone, &x, &y);
  gint    i;

  *px = (wx - x) / scale;
  *py = (wy - y) / scale;

  /*  the signs are on top  */
  for (i = someone->things->len - 1; i >= 0; i--)
    {
      Thing *thing = g_ptr_array_index (someone->things, i);

      if (hypot (*px - thing->x, *py - thing->y) * scale < SIGN_SIZE + 3.0)
        return i;
    }

  for (i = someone->things->len - 1; i >= 0; i--)
    if (thing_is_at (someone, g_ptr_array_index (someone->things, i), *px, *py))
      return i;

  return -1;
}

static gboolean
someone_motion (GtkWidget      *area,
                GdkEventMotion *event,
                Someone        *someone)
{
  gdouble x, y;
  gint    hover = someone_get_at (someone, event->x, event->y, &x, &y);

  if (hover != someone->hover)
    {
      someone->hover = hover;
      gtk_widget_queue_draw (area);
    }

  return FALSE;
}

static gboolean
someone_leave (GtkWidget        *area,
               GdkEventCrossing *event,
               Someone          *someone)
{
  someone->hover = -1;
  gtk_widget_queue_draw (area);

  return FALSE;
}

static gboolean
someone_press (GtkWidget      *area,
               GdkEventButton *event,
               Someone        *someone)
{
  gdouble x, y;
  gint    i;

  if (event->type != GDK_BUTTON_PRESS || event->button != 1)
    return FALSE;

  i = someone_get_at (someone, event->x, event->y, &x, &y);

  if (i >= 0)
    {
      Thing *thing = g_ptr_array_index (someone->things, i);

      thing->chosen = ! thing->chosen;

      /*  found with a click, and not wanted  */
      if (! thing->chosen && thing->face_size == 0.0)
        {
          g_ptr_array_remove_index (someone->things, i);
          someone->hover = -1;
        }

      someone_update (someone);
    }
  else if (! someone->busy &&
           x >= 0 && y >= 0 && x < someone->width && y < someone->height)
    {
      Click *click = g_new (Click, 1);

      click->someone = g_atomic_rc_box_acquire (someone);
      click->x       = x;
      click->y       = y;

      someone_set_busy (someone, _("One moment, taking a closer look..."));
      g_thread_unref (g_thread_new ("find-thing", find_click_thread, click));
    }

  return TRUE;
}

static void
someone_response (GtkWidget *dialog,
                  gint       response,
                  Someone   *someone)
{
  GTask *task;

  if (response != GTK_RESPONSE_OK)
    {
      gtk_widget_destroy (dialog);
      return;
    }

  if (someone->busy || ! get_n_chosen (someone))
    return;

  someone_set_busy (someone, _("Cutting out, also the fine hair..."));
  gtk_widget_set_sensitive (someone->area, FALSE);

  task = g_task_new (NULL, NULL, someone_finished_ready, NULL);
  g_task_set_task_data (task, g_atomic_rc_box_acquire (someone),
                        (GDestroyNotify) someone_unref);
  g_task_run_in_thread (task, finish_thread);
  g_object_unref (task);
}

static void
someone_destroyed (GtkWidget *dialog,
                   Someone   *someone)
{
  g_atomic_pointer_set (&someone->dialog, NULL);
}

static cairo_surface_t *
new_surface (GeglBuffer *small,
             gint        width,
             gint        height)
{
  cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                                         width, height);

  cairo_surface_flush (surface);
  gegl_buffer_get (small, GEGL_RECTANGLE (0, 0, width, height), 1.0,
                   babl_format ("cairo-ARGB32"),
                   cairo_image_surface_get_data (surface),
                   cairo_image_surface_get_stride (surface), GEGL_ABYSS_NONE);
  cairo_surface_mark_dirty (surface);

  return surface;
}


/*  public functions  */

void
gimp_easy_someone_choose (GtkWidget           *parent,
                          GeglBuffer          *photo,
                          GimpEasySomeoneFunc  func,
                          gpointer             data)
{
  Someone      *someone;
  GtkWidget    *box;
  GdkRectangle  area;
  gdouble       scale;

  g_return_if_fail (GTK_IS_WIDGET (parent));
  g_return_if_fail (GEGL_IS_BUFFER (photo));
  g_return_if_fail (func != NULL);

  someone = g_atomic_rc_box_new0 (Someone);
  someone->photo   = g_object_ref (photo);
  someone->small   = gimp_object_finder_reduce (photo);
  someone->width   = gegl_buffer_get_width  (someone->small);
  someone->height  = gegl_buffer_get_height (someone->small);
  someone->reduced = (gdouble) someone->width / gegl_buffer_get_width (photo);
  someone->surface = new_surface (someone->small,
                                  someone->width, someone->height);
  someone->faces   = g_array_new (FALSE, FALSE, sizeof (Face));
  someone->things  = g_ptr_array_new_with_free_func ((GDestroyNotify) thing_free);
  someone->hover   = -1;
  someone->func    = func;
  someone->data    = data;

  someone->dialog = gimp_dialog_new (_("Who do you want?"), "gimp-easy-someone",
                                     gtk_widget_get_toplevel (parent),
                                     GTK_DIALOG_MODAL |
                                     GTK_DIALOG_DESTROY_WITH_PARENT,
                                     NULL, NULL,
                                     _("_Cancel"),              GTK_RESPONSE_CANCEL,
                                     _("_Put into my photo"),   GTK_RESPONSE_OK,
                                     NULL);
  someone->ok = gtk_dialog_get_widget_for_response (GTK_DIALOG (someone->dialog),
                                                    GTK_RESPONSE_OK);
  gtk_style_context_add_class (gtk_widget_get_style_context (someone->ok),
                               "suggested-action");
  g_object_set_data_full (G_OBJECT (someone->dialog), "gimp-easy-someone",
                          someone, (GDestroyNotify) someone_unref);
  gtk_dialog_set_default_response (GTK_DIALOG (someone->dialog),
                                   GTK_RESPONSE_OK);
  g_signal_connect (someone->dialog, "response",
                    G_CALLBACK (someone_response), someone);
  g_signal_connect (someone->dialog, "destroy",
                    G_CALLBACK (someone_destroyed), someone);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width (GTK_CONTAINER (box), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (someone->dialog))),
                      box, TRUE, TRUE, 0);

  someone->title = gtk_label_new (NULL);
  gimp_label_set_attributes (GTK_LABEL (someone->title),
                             PANGO_ATTR_WEIGHT, PANGO_WEIGHT_BOLD,
                             PANGO_ATTR_SCALE,  PANGO_SCALE_LARGE,
                             -1);
  gtk_box_pack_start (GTK_BOX (box), someone->title, FALSE, FALSE, 0);

  someone->bar = gtk_progress_bar_new ();
  gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (someone->bar), TRUE);
  gtk_box_pack_start (GTK_BOX (box), someone->bar, FALSE, FALSE, 0);

  /*  as large as the screen allows  */
  gdk_monitor_get_workarea (gimp_widget_get_monitor (parent), &area);
  scale = MIN (MIN (area.width  * 0.62 / someone->width,
                    area.height * 0.62 / someone->height), 1.2);

  someone->area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (someone->area,
                               MAX (360, someone->width  * scale),
                               MAX (260, someone->height * scale));
  gtk_widget_add_events (someone->area,
                         GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK |
                         GDK_LEAVE_NOTIFY_MASK);
  gtk_box_pack_start (GTK_BOX (box), someone->area, TRUE, TRUE, 0);
  g_signal_connect (someone->area, "draw",
                    G_CALLBACK (someone_draw), someone);
  g_signal_connect (someone->area, "motion-notify-event",
                    G_CALLBACK (someone_motion), someone);
  g_signal_connect (someone->area, "leave-notify-event",
                    G_CALLBACK (someone_leave), someone);
  g_signal_connect (someone->area, "button-press-event",
                    G_CALLBACK (someone_press), someone);

  gtk_widget_show_all (box);
  someone_set_busy (someone, _("Looking for people..."));
  gtk_widget_show (someone->dialog);

  g_timeout_add_full (G_PRIORITY_DEFAULT_IDLE, 90, someone_pulse,
                      g_atomic_rc_box_acquire (someone),
                      (GDestroyNotify) someone_unref);
  g_timeout_add_full (G_PRIORITY_LOW, 120, someone_start,
                      g_atomic_rc_box_acquire (someone),
                      (GDestroyNotify) someone_unref);
}
