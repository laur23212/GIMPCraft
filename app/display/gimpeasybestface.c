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

/* gimpeasybestface.c — A square on every face, and its other shots below it.
 *
 * exports: gimp_easy_best_face_choose()
 * used_by: app/display/gimpeasypanel.c → easy_panel_better_face_chosen()
 * related: app/core/gimpimage-best-face.c finds the same person in the shots,
 *          and says who can be chosen
 * rules:   What is shown is what one gets: the preview draws the layers that
 *          are added at the end.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-29 | easy mode | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimpdrawable.h"
#include "core/gimplayer.h"

#include "gimpeasybestface.h"

#include "gimp-intl.h"


#define THUMB_SIZE  104
#define POPOVER_EDGE 40      /*  its arrow, its border and its shadow  */
#define PHOTO_SIZE  1800     /*  of the photo in the window, at most  */


typedef struct
{
  GtkWidget       *dialog;
  GtkWidget       *area;
  GtkWidget       *ok;
  GtkWidget       *popover;
  GtkWidget       *hint;

  GimpBestFaces   *faces;
  gint             n_faces;
  gint            *choices;        /*  -1 is the photo as it is    */
  cairo_surface_t **surfaces;      /*  of the chosen ones          */

  cairo_surface_t *photo;
  gdouble          reduced;        /*  size of that / of the photo */
  gint             hover;

  void         (* done) (gpointer data);
  gpointer         data;
} BestFace;


/*  private functions  */

/*  The face with its hair, a square  */
static void
get_square (const GimpFace *face,
            gdouble        *x,
            gdouble        *y,
            gdouble        *size)
{
  gdouble x1 = G_MAXDOUBLE,  y1 = G_MAXDOUBLE;
  gdouble x2 = -G_MAXDOUBLE, y2 = -G_MAXDOUBLE;
  gint    i;

  for (i = 0; i < GIMP_FACE_N_POINTS; i++)
    {
      x1 = MIN (x1, face->points[i][0]);
      x2 = MAX (x2, face->points[i][0]);
      y1 = MIN (y1, face->points[i][1]);
      y2 = MAX (y2, face->points[i][1]);
    }

  *size = 1.35 * MAX (x2 - x1, y2 - y1);
  *x    = (x1 + x2 - *size) / 2.0;
  *y    = (y1 + y2 - *size) / 2.0 - 0.06 * *size;
}

static gboolean
can_change (GimpBestFaces *faces,
            gint           face)
{
  return gimp_best_faces_get_n_choices (faces, face) > 0;
}

static cairo_surface_t *
new_surface (GeglBuffer *buffer,
             gdouble     x,
             gdouble     y,
             gdouble     w,
             gdouble     h,
             gdouble     scale)
{
  gint             width   = MAX (1, floor (w * scale));
  gint             height  = MAX (1, floor (h * scale));
  cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                                         width, height);

  cairo_surface_flush (surface);
  gegl_buffer_get (buffer,
                   GEGL_RECTANGLE (floor (x * scale), floor (y * scale),
                                   width, height),
                   scale, babl_format ("cairo-ARGB32"),
                   cairo_image_surface_get_data (surface),
                   cairo_image_surface_get_stride (surface), GEGL_ABYSS_CLAMP);
  cairo_surface_mark_dirty (surface);

  return surface;
}

static GtkWidget *
new_thumb (GeglBuffer     *photo,
           const GimpFace *face,
           gint            scale_factor)
{
  cairo_surface_t *surface;
  GtkWidget       *image;
  gdouble          x, y, size;

  get_square (face, &x, &y, &size);
  surface = new_surface (photo, x, y, size, size,
                         THUMB_SIZE * scale_factor / size);
  cairo_surface_set_device_scale (surface, scale_factor, scale_factor);
  image = gtk_image_new_from_surface (surface);
  cairo_surface_destroy (surface);

  return image;
}

static void
best_face_choose (BestFace *best,
                  gint      face,
                  gint      choice)
{
  const gchar *hint = NULL;
  gint         i, n = 0;

  best->choices[face] = choice;
  g_clear_pointer (&best->surfaces[face], cairo_surface_destroy);

  if (choice >= 0)
    {
      GimpLayer *layer = gimp_best_faces_get_layer (best->faces, face, choice);

      if (layer)
        best->surfaces[face] =
          new_surface (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                       0, 0,
                       gimp_item_get_width  (GIMP_ITEM (layer)),
                       gimp_item_get_height (GIMP_ITEM (layer)), 1.0);
      else
        best->choices[face] = -1;

      if (! layer)
        hint = _("Another face is in the way in this shot. Try another one.");
      else if (! gimp_best_faces_choice_is_exact (best->faces, face, choice))
        hint = _("Look closely around this head. If you see an edge, try "
                 "another shot.");
    }

  gtk_label_set_text (GTK_LABEL (best->hint),
                      hint ? hint : _("Click on a face, then on the shot where "
                                      "it looks best."));

  for (i = 0; i < best->n_faces; i++)
    n += best->choices[i] >= 0;

  gtk_widget_set_sensitive (best->ok, n > 0);
  gtk_widget_queue_draw (best->area);
}

/*  Where the photo is in the window  */
static gdouble
best_face_get_place (BestFace *best,
                     gdouble  *x,
                     gdouble  *y)
{
  gdouble w      = gtk_widget_get_allocated_width  (best->area);
  gdouble h      = gtk_widget_get_allocated_height (best->area);
  gdouble width  = cairo_image_surface_get_width  (best->photo) / best->reduced;
  gdouble height = cairo_image_surface_get_height (best->photo) / best->reduced;
  gdouble scale  = MIN (w / width, h / height);

  *x = (w - width  * scale) / 2.0;
  *y = (h - height * scale) / 2.0;

  return scale;
}

static void
best_face_get_rect (BestFace     *best,
                    gint          face,
                    GdkRectangle *rect)
{
  gdouble px, py, x, y, size;
  gdouble scale = best_face_get_place (best, &px, &py);

  get_square (gimp_best_faces_get_face (best->faces, face), &x, &y, &size);

  rect->x      = RINT (px + x * scale);
  rect->y      = RINT (py + y * scale);
  rect->width  = MAX (16, RINT (size * scale));
  rect->height = rect->width;
}

static void
add_round_rect (cairo_t *cr,
                gdouble  x,
                gdouble  y,
                gdouble  w,
                gdouble  h,
                gdouble  r)
{
  cairo_new_sub_path (cr);
  cairo_arc (cr, x + w - r, y + r,     r, -G_PI / 2, 0);
  cairo_arc (cr, x + w - r, y + h - r, r, 0,         G_PI / 2);
  cairo_arc (cr, x + r,     y + h - r, r, G_PI / 2,  G_PI);
  cairo_arc (cr, x + r,     y + r,     r, G_PI,      G_PI * 1.5);
  cairo_close_path (cr);
}

static gboolean
best_face_draw (GtkWidget *area,
                cairo_t   *cr,
                BestFace  *best)
{
  gdouble x, y;
  gdouble scale = best_face_get_place (best, &x, &y);
  gint    i;

  cairo_save (cr);
  cairo_translate (cr, x, y);
  cairo_scale (cr, scale, scale);
  cairo_save (cr);
  cairo_scale (cr, 1.0 / best->reduced, 1.0 / best->reduced);
  cairo_set_source_surface (cr, best->photo, 0, 0);
  cairo_paint (cr);
  cairo_restore (cr);

  for (i = 0; i < best->n_faces; i++)
    if (best->surfaces[i])
      {
        GimpLayer *layer = gimp_best_faces_get_layer (best->faces, i,
                                                      best->choices[i]);

        cairo_set_source_surface (cr, best->surfaces[i],
                                  gimp_item_get_offset_x (GIMP_ITEM (layer)),
                                  gimp_item_get_offset_y (GIMP_ITEM (layer)));
        cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_GOOD);
        cairo_paint (cr);
      }

  cairo_restore (cr);

  for (i = 0; i < best->n_faces; i++)
    {
      gboolean     possible = can_change (best->faces, i);
      gboolean     chosen   = best->choices[i] >= 0;
      gboolean     hover    = i == best->hover && possible;
      GdkRectangle r;
      gdouble      cx, cy;

      best_face_get_rect (best, i, &r);

      /*  a dark line under the light one, for any photo  */
      add_round_rect (cr, r.x + 0.5, r.y + 0.5, r.width, r.height, 6);
      cairo_set_source_rgba (cr, 0, 0, 0, possible ? 0.45 : 0.2);
      cairo_set_line_width (cr, hover ? 6.0 : 4.5);
      cairo_stroke_preserve (cr);

      if (chosen)
        cairo_set_source_rgb (cr, 0.20, 0.55, 1.0);
      else
        cairo_set_source_rgba (cr, 1, 1, 1, possible ? 1.0 : 0.35);
      cairo_set_line_width (cr, hover ? 3.5 : 2.0);
      cairo_stroke (cr);

      if (! possible)
        continue;

      /*  there is a menu below it  */
      cx = r.x + r.width / 2.0;
      cy = r.y + r.height;
      cairo_arc (cr, cx, cy, 9.5, 0, 2 * G_PI);
      cairo_set_source_rgba (cr, 0, 0, 0, 0.35);
      cairo_fill (cr);
      cairo_arc (cr, cx, cy, 8.5, 0, 2 * G_PI);
      if (chosen)
        cairo_set_source_rgb (cr, 0.20, 0.55, 1.0);
      else
        cairo_set_source_rgb (cr, 1, 1, 1);
      cairo_fill (cr);

      if (chosen)
        cairo_set_source_rgb (cr, 1, 1, 1);
      else
        cairo_set_source_rgb (cr, 0.13, 0.15, 0.2);
      cairo_set_line_width (cr, 2.2);
      cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
      cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
      if (chosen)
        {
          cairo_move_to (cr, cx - 3.8, cy + 0.2);
          cairo_line_to (cr, cx - 1.0, cy + 3.0);
          cairo_line_to (cr, cx + 4.0, cy - 2.8);
        }
      else
        {
          cairo_move_to (cr, cx - 3.8, cy - 1.6);
          cairo_line_to (cr, cx,       cy + 2.4);
          cairo_line_to (cr, cx + 3.8, cy - 1.6);
        }
      cairo_stroke (cr);
    }

  return TRUE;
}

static gint
best_face_get_at (BestFace *best,
                  gdouble   x,
                  gdouble   y)
{
  gint    found   = -1;
  gdouble closest = G_MAXDOUBLE;
  gint    i;

  for (i = 0; i < best->n_faces; i++)
    {
      GdkRectangle r;
      gdouble      distance;

      best_face_get_rect (best, i, &r);
      distance = hypot (x - r.x - r.width / 2.0, y - r.y - r.height / 2.0);

      /*  with the small sign below it  */
      if (x >= r.x && y >= r.y && x < r.x + r.width && y < r.y + r.height + 10 &&
          distance < closest)
        {
          found   = i;
          closest = distance;
        }
    }

  return found;
}

static gboolean
best_face_motion (GtkWidget      *area,
                  GdkEventMotion *event,
                  BestFace       *best)
{
  gint hover = best_face_get_at (best, event->x, event->y);

  if (hover != best->hover)
    {
      gboolean possible = hover >= 0 && can_change (best->faces, hover);

      best->hover = hover;
      gtk_widget_set_tooltip_text (area,
                                   hover < 0 ? NULL :
                                   possible ? _("Click to see the other shots") :
                                   gimp_best_faces_get_n_left_out (best->faces, hover) ?
                                   _("From the other shots this head would look "
                                     "cut out") :
                                   _("This face was not found in the other shots"));
      gtk_widget_queue_draw (area);
    }

  return FALSE;
}

static void
best_face_thumb_clicked (GtkWidget *button,
                         BestFace  *best)
{
  gint face   = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "face"));
  gint choice = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "choice")) - 1;

  best_face_choose (best, face, choice);
  gtk_popover_popdown (GTK_POPOVER (best->popover));
}

static void
best_face_popup (BestFace *best,
                 gint      face)
{
  GdkRectangle  rect;
  GtkWidget    *box;
  GtkWidget    *scrolled;
  GtkWidget    *flow;
  GtkWidget    *label;
  gint          n     = gimp_best_faces_get_n_choices (best->faces, face);
  gint          scale = gtk_widget_get_scale_factor (best->area);
  gint          top, below, above;
  gint          columns;
  gint          row, rows, texts, width;
  GString      *notes;
  gboolean      heads = FALSE;
  gboolean      edges = FALSE;
  gint          i;

  g_clear_pointer (&best->popover, gtk_widget_destroy);

  best_face_get_rect (best, face, &rect);
  rect.height += 8;

  best->popover = gtk_popover_new (best->area);
  gtk_popover_set_pointing_to (GTK_POPOVER (best->popover), &rect);

  columns = CLAMP (gtk_widget_get_allocated_width (best->dialog) /
                   (THUMB_SIZE + 26) - 1, 2, 5);

  /*  it would lie on the menu  */
  gtk_widget_set_tooltip_text (best->area, NULL);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width (GTK_CONTAINER (box), 8);
  gtk_container_add (GTK_CONTAINER (best->popover), box);

  label = gtk_label_new (_("Which one looks best?"));
  gimp_label_set_attributes (GTK_LABEL (label),
                             PANGO_ATTR_WEIGHT, PANGO_WEIGHT_BOLD, -1);
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);

  notes = g_string_new (NULL);

  for (i = 0; i < n; i++)
    {
      heads |= ! gimp_best_faces_choice_fits (best->faces, face, i);
      edges |= ! gimp_best_faces_choice_is_exact (best->faces, face, i);
    }

  if (heads)
    g_string_append (notes, _("\342\234\261 The head is turned another way there, so "
                              "all of it is taken, with the hair."));
  if (edges)
    g_string_append_printf (notes, "%s\342\232\240\357\270\216 %s", notes->len ? "\n" : "",
                            _("There you may see an edge around the head."));

  i = gimp_best_faces_get_n_left_out (best->faces, face);
  if (i > 0)
    {
      if (notes->len)
        g_string_append_c (notes, '\n');
      g_string_append_printf (notes,
                              ngettext ("%d more shot is not here, the head would "
                                        "look cut out.",
                                        "%d more shots are not here, the head would "
                                        "look cut out.", i), i);
    }

  if (notes->len)
    {
      label = gtk_label_new (notes->str);
      gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
      gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_CENTER);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 44);
      gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);
    }

  g_string_free (notes, TRUE);

  flow = gtk_grid_new ();
  gtk_grid_set_row_spacing (GTK_GRID (flow), 4);
  gtk_grid_set_column_spacing (GTK_GRID (flow), 4);

  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_propagate_natural_height (GTK_SCROLLED_WINDOW (scrolled),
                                                    TRUE);
  gtk_scrolled_window_set_overlay_scrolling (GTK_SCROLLED_WINDOW (scrolled),
                                             FALSE);
  gtk_container_add (GTK_CONTAINER (scrolled), flow);
  gtk_box_pack_start (GTK_BOX (box), scrolled, FALSE, FALSE, 0);

  for (i = -1; i < n; i++)
    {
      GeglBuffer     *photo = gimp_best_faces_get_photo (best->faces);
      const GimpFace *there;
      GtkWidget      *button = gtk_button_new ();
      GtkWidget      *vbox   = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
      gchar          *text;

      if (i < 0)
        {
          there = gimp_best_faces_get_face (best->faces, face);
          text  = g_strdup (_("As it is"));
        }
      else
        {
          there = gimp_best_faces_get_choice (best->faces, face, i, &photo);
          text  = (gimp_best_faces_choice_fits (best->faces, face, i) ?
                   g_strdup_printf (_("Shot %d"), i + 1) :
                   /*  the signs are explained above  */
                   gimp_best_faces_choice_is_exact (best->faces, face, i) ?
                   g_strdup_printf (_("Shot %d \342\234\261"), i + 1) :
                   g_strdup_printf (_("Shot %d \342\232\240\357\270\216"), i + 1));
        }

      gtk_box_pack_start (GTK_BOX (vbox), new_thumb (photo, there, scale),
                          FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (vbox), gtk_label_new (text), FALSE, FALSE, 0);
      gtk_container_add (GTK_CONTAINER (button), vbox);
      g_free (text);

      if (i != best->choices[face])
        gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      else
        gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                     "suggested-action");

      g_object_set_data (G_OBJECT (button), "face",   GINT_TO_POINTER (face));
      g_object_set_data (G_OBJECT (button), "choice", GINT_TO_POINTER (i + 1));
      g_signal_connect (button, "clicked",
                        G_CALLBACK (best_face_thumb_clicked), best);
      gtk_grid_attach (GTK_GRID (flow), button, (i + 1) % columns, (i + 1) / columns, 1, 1);
    }

  gtk_widget_show_all (box);

  /*  The menu can not be larger than the window. Its texts can have any size, so
   *  everything is measured. At most two rows and a half, then one sees that
   *  there are more.
   */
  gtk_widget_get_preferred_height (gtk_grid_get_child_at (GTK_GRID (flow), 0, 0),
                                   NULL, &row);
  row += 4;
  gtk_widget_get_preferred_height (flow, NULL, &rows);
  rows = MIN (rows, row * 5 / 2);

  gtk_widget_hide (scrolled);
  gtk_widget_get_preferred_width (flow, NULL, &width);
  gtk_widget_get_preferred_height_for_width (box, width, NULL, &texts);
  gtk_widget_show (scrolled);
  texts += 6 + POPOVER_EDGE;

  gtk_widget_translate_coordinates (best->area, best->dialog, 0, rect.y,
                                    NULL, &top);
  above = top - texts;
  below = (gtk_widget_get_allocated_height (best->dialog) -
           top - rect.height - texts);

  if (below < rows && above > below && above >= row)
    {
      gtk_popover_set_position (GTK_POPOVER (best->popover), GTK_POS_TOP);
      rows = MIN (rows, above);
    }
  else
    {
      gtk_popover_set_position (GTK_POPOVER (best->popover), GTK_POS_BOTTOM);

      /*  better a part of the face is covered than a part of the menu  */
      if (below < rows)
        {
          gint cover = CLAMP (rows - below, 0, rect.height / 3);

          cover = MAX (cover, MIN (rows, row) - below);
          cover = MIN (cover, rect.height - 1);

          rect.height -= cover;
          rows         = MAX (MIN (rows, below + cover), 40);
          gtk_popover_set_pointing_to (GTK_POPOVER (best->popover), &rect);
        }
    }

  gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (scrolled),
                                              rows);
  gtk_popover_popup (GTK_POPOVER (best->popover));
}

static gboolean
best_face_press (GtkWidget      *area,
                 GdkEventButton *event,
                 BestFace       *best)
{
  gint face = best_face_get_at (best, event->x, event->y);

  if (event->type == GDK_BUTTON_PRESS && face >= 0 &&
      gimp_best_faces_get_n_choices (best->faces, face) > 0)
    best_face_popup (best, face);

  return TRUE;
}

static void
best_face_choose_all (GtkWidget *button,
                      BestFace  *best)
{
  gboolean usable = FALSE;
  gint     n      = 0;
  gint     i;

  for (i = 0; i < best->n_faces; i++)
    {
      gint choice = gimp_best_faces_get_best (best->faces, i);

      usable |= can_change (best->faces, i);

      if (choice >= 0)
        {
          best_face_choose (best, i, choice);
          n++;
        }
    }

  gtk_button_set_label (GTK_BUTTON (button),
                        n ? _("Done, look if you like them") :
                        usable ? _("No shot fits and has more open eyes") :
                        _("No other shot fits"));
}

static void
best_face_response (GtkWidget *dialog,
                    gint       response,
                    BestFace  *best)
{
  if (response == GTK_RESPONSE_OK)
    {
      void     (* done) (gpointer) = best->done;
      gpointer data                = best->data;

      gimp_best_faces_apply (best->faces, best->choices);
      gtk_widget_destroy (dialog);
      done (data);
      return;
    }

  gtk_widget_destroy (dialog);
}

static void
best_face_free (BestFace *best)
{
  gint i;

  for (i = 0; i < best->n_faces; i++)
    g_clear_pointer (&best->surfaces[i], cairo_surface_destroy);

  gimp_best_faces_free (best->faces);
  cairo_surface_destroy (best->photo);
  g_free (best->surfaces);
  g_free (best->choices);
  g_free (best);
}


/*  public functions  */

void
gimp_easy_best_face_choose (GtkWidget     *parent,
                            GimpBestFaces *faces,
                            GCallback      done,
                            gpointer       data)
{
  BestFace     *best;
  GtkWidget    *box;
  GtkWidget    *label;
  GtkWidget    *button;
  GeglBuffer   *photo;
  GdkRectangle  area;
  gdouble       scale;
  gint          width, height;
  gint          i;

  g_return_if_fail (GTK_IS_WIDGET (parent));
  g_return_if_fail (faces != NULL);

  photo  = gimp_best_faces_get_photo (faces);
  width  = gegl_buffer_get_width  (photo);
  height = gegl_buffer_get_height (photo);

  best = g_new0 (BestFace, 1);
  best->faces    = faces;
  best->n_faces  = gimp_best_faces_get_n_faces (faces);
  best->choices  = g_new (gint, best->n_faces);
  best->surfaces = g_new0 (cairo_surface_t *, best->n_faces);
  best->hover    = -1;
  best->done     = (void (*) (gpointer)) done;
  best->data     = data;
  best->reduced  = MIN (1.0, (gdouble) PHOTO_SIZE / MAX (width, height));
  best->photo    = new_surface (photo, 0, 0, width, height, best->reduced);

  for (i = 0; i < best->n_faces; i++)
    best->choices[i] = -1;

  best->dialog = gimp_dialog_new (_("Better faces from the other shots"),
                                  "gimp-easy-best-face",
                                  gtk_widget_get_toplevel (parent),
                                  GTK_DIALOG_MODAL |
                                  GTK_DIALOG_DESTROY_WITH_PARENT,
                                  NULL, NULL,
                                  _("_Cancel"),          GTK_RESPONSE_CANCEL,
                                  _("_Use these faces"), GTK_RESPONSE_OK,
                                  NULL);
  g_object_set_data_full (G_OBJECT (best->dialog), "gimp-easy-best-face",
                          best, (GDestroyNotify) best_face_free);
  best->ok = gtk_dialog_get_widget_for_response (GTK_DIALOG (best->dialog),
                                                 GTK_RESPONSE_OK);
  gtk_style_context_add_class (gtk_widget_get_style_context (best->ok),
                               "suggested-action");
  gtk_widget_set_sensitive (best->ok, FALSE);
  gtk_dialog_set_default_response (GTK_DIALOG (best->dialog),
                                   GTK_RESPONSE_OK);
  g_signal_connect (best->dialog, "response",
                    G_CALLBACK (best_face_response), best);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width (GTK_CONTAINER (box), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (best->dialog))),
                      box, TRUE, TRUE, 0);

  label = gtk_label_new (_("Click on a face, then on the shot where it looks "
                           "best."));
  best->hint = label;

  for (i = 0; i < best->n_faces && ! can_change (best->faces, i); i++);
  if (best->n_faces && i == best->n_faces)
    gtk_label_set_text (GTK_LABEL (label),
                        _("From these shots the heads would look cut out. Try "
                          "shots where people moved less."));
  gimp_label_set_attributes (GTK_LABEL (label),
                             PANGO_ATTR_WEIGHT, PANGO_WEIGHT_BOLD,
                             PANGO_ATTR_SCALE,  PANGO_SCALE_LARGE,
                             -1);
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);

  button = gtk_button_new_with_label (_("Open all closed eyes for me"));
  gtk_widget_set_halign (button, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (best_face_choose_all), best);

  gdk_monitor_get_workarea (gimp_widget_get_monitor (parent), &area);
  scale = MIN (area.width * 0.68 / width, area.height * 0.64 / height);

  best->area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (best->area,
                               MAX (360, width  * scale),
                               MAX (260, height * scale));
  gtk_widget_add_events (best->area,
                         GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK);
  gtk_box_pack_start (GTK_BOX (box), best->area, TRUE, TRUE, 0);
  g_signal_connect (best->area, "draw", G_CALLBACK (best_face_draw), best);
  g_signal_connect (best->area, "motion-notify-event",
                    G_CALLBACK (best_face_motion), best);
  g_signal_connect (best->area, "button-press-event",
                    G_CALLBACK (best_face_press), best);

  gtk_widget_show_all (box);
  gtk_widget_show (best->dialog);
}
