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
/* gimpeasysplit.c — The page with the split screens: one click divides the page,
 * another one divides it in another way, and the photos stay.
 *
 * exports: gimp_easy_split_new()
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpimage-split.c does it, app/core/gimpsplitlayouts.c draws it
 * rules:   What the user has set (gap, color) is kept when another layout is chosen.
 *          Moving a slider is one step of Undo.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-color-profile.h"
#include "core/gimpimage-new.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimplist.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"
#include "core/gimpsplitlayouts.h"
#include "core/gimpimage-split.h"
#include "core/gimpundostack.h"

#include "file/file-open.h"

#include "widgets/gimpdesigns.h"

#include "gimpeasyphotos.h"
#include "gimpeasysplit.h"
#include "gimpeasywidgets.h"
#include "gimpstudiopages.h"

#include "gimp-intl.h"


#define COLUMNS    3
#define PICTURE    80     /*  the longer side of a preview         */
#define MAX_PHOTOS 9
#define ONE_STEP   1500   /*  ms, a slider that rests is done then  */

typedef struct
{
  GimpContext *context;
  GimpImage   *image;       /*  not owned, only compared              */
  GWeakRef     watched;

  GtkWidget   *box;
  GtkWidget   *stack;       /*  a hint, or what to do with a divided page  */
  GtkWidget   *colors;
  GtkWidget   *flows[2];
  GtkWidget   *headings[2];
  GtkAdjustment *gap;
  GtkAdjustment *edge;
  GtkAdjustment *round;

  GList       *buttons;
  gdouble      shape;       /*  width / height of the previews        */
  gint         n_photos;    /*  0 shows all                           */

  gboolean     updating;
  guint        change_id;
  guint        update_id;
  gint64       changed;     /*  when the last step of a slider was     */
  gpointer     undo;        /*  the step it belongs to                 */
} Split;

static const guint32 split_colors[] =
{
  0xffffff, 0xf6efe2, 0xffe9ec, 0xdcd2ee, 0xcfe3f2, 0xd5e8d4,
  0x101010, 0x7d8590, 0xffc629, 0xe4572e, 0x7d2ae8, 0x1f6f78
};


static void split_update (Split *split);


static GimpImage *
split_get_image (Split *split)
{
  return gimp_context_get_image (split->context);
}

/*  previews  */

static gboolean
split_preview_draw (GtkWidget *area,
                    cairo_t   *cr,
                    Split     *split)
{
  static const guint32   tones[] =
  {
    0x8b5cf6, 0xf59e8b, 0x5eb8c9, 0xf3c454, 0x6d83e8, 0xe58ac0,
    0x7fbf8e, 0xb79bf2, 0xf08a5d
  };
  const GimpSplitLayout *layout = g_object_get_data (G_OBJECT (area), "layout");
  cairo_surface_t       *picture;
  gint                   scale  = gtk_widget_get_scale_factor (area);
  gdouble                shape  = split->shape;
  gint                   width  = PICTURE;
  gint                   height = PICTURE;
  gdouble               *known;

  if (shape > 1.0)
    height = MAX (24, RINT (PICTURE / shape));
  else
    width = MAX (24, RINT (PICTURE * shape));

  picture = g_object_get_data (G_OBJECT (area), "picture");
  known   = g_object_get_data (G_OBJECT (area), "shape");

  if (! picture || ! known || *known != shape)
    {
      GimpSplitSettings  settings = layout->settings;
      cairo_t           *draw;
      gint               i;

      /*  the lines have to be seen  */
      if (settings.gap <= 0.0 && settings.edge <= 0.0)
        settings.gap = 0.03;

      picture = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                            width * scale * 2, height * scale * 2);
      draw = cairo_create (picture);
      gimp_split_layout_draw_page (layout, &settings, draw,
                                   width * scale * 2, height * scale * 2);

      for (i = 0; i < layout->n_cells; i++)
        {
          guint32 tone = tones[i % G_N_ELEMENTS (tones)];

          cairo_set_source_rgb (draw,
                                ((tone >> 16) & 0xff) / 255.0,
                                ((tone >> 8)  & 0xff) / 255.0,
                                ( tone        & 0xff) / 255.0);
          gimp_split_layout_draw_cell (layout, &settings, i, draw,
                                       width * scale * 2, height * scale * 2);
        }

      cairo_destroy (draw);

      known  = g_new (gdouble, 1);
      *known = shape;
      g_object_set_data_full (G_OBJECT (area), "picture", picture,
                              (GDestroyNotify) cairo_surface_destroy);
      g_object_set_data_full (G_OBJECT (area), "shape", known, g_free);
    }

  cairo_translate (cr,
                   (gtk_widget_get_allocated_width  (area) - width)  / 2,
                   (gtk_widget_get_allocated_height (area) - height) / 2);
  cairo_save (cr);
  cairo_scale (cr, 0.5 / scale, 0.5 / scale);
  cairo_set_source_surface (cr, picture, 0, 0);
  cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_GOOD);
  cairo_paint (cr);
  cairo_restore (cr);

  /*  white paper on a white panel  */
  cairo_set_source_rgba (cr, 0.5, 0.5, 0.5, 0.35);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr, 0.5, 0.5, width - 1, height - 1);
  cairo_stroke (cr);

  return TRUE;
}


/*  what the clicks do  */

/*  A photo with edits above it can not be moved into a place without them. So the
 *  collage gets a copy of what is seen, and the photo stays as it is
 */
static GimpImage *
split_get_page (Split *split)
{
  GimpImage *image = split_get_image (split);
  gboolean   edited = FALSE;
  gboolean   design = FALSE;
  GList     *list;

  if (! image)
    {
      gimp_studio_new_page (split->context, 1080, 1350, 72.0, _("Collage"));

      return split_get_image (split);
    }

  if (gimp_image_get_split (image, NULL))
    return image;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    {
      if (gimp_layer_is_decoration (list->data) ||
          gimp_viewable_get_children (list->data))
        design = TRUE;
      else if (gimp_item_parasite_find (list->data, "gimpcraft-photo-job"))
        edited = TRUE;
    }

  if (edited && ! design)
    {
      GimpImage *copy;
      GimpLayer *layer;

      gimp_pickable_flush (GIMP_PICKABLE (gimp_image_get_projection (image)));

      copy  = gimp_create_image (split->context->gimp,
                                 gimp_image_get_width  (image),
                                 gimp_image_get_height (image),
                                 GIMP_RGB, GIMP_PRECISION_U8_NON_LINEAR, FALSE);
      layer = gimp_layer_new_from_gegl_buffer (gimp_pickable_get_buffer (GIMP_PICKABLE (gimp_image_get_projection (image))),
                                               copy,
                                               gimp_image_get_layer_format (copy, TRUE),
                                               _("Photo"), GIMP_OPACITY_OPAQUE,
                                               gimp_image_get_default_new_layer_mode (copy),
                                               gimp_image_get_color_profile (image));
      gimp_image_add_layer (copy, layer, NULL, 0, FALSE);
      gimp_create_display (split->context->gimp, copy, gimp_unit_pixel (), 1.0,
                           G_OBJECT (gimp_widget_get_monitor (split->box)));
      g_object_unref (copy);

      return split_get_image (split);
    }

  return image;
}

static void
split_set_layout (Split                 *split,
                  GimpImage             *image,
                  const GimpSplitLayout *layout)
{
  GimpSplitSettings      settings = layout->settings;
  GimpSplitSettings      now;
  const GimpSplitLayout *old      = gimp_image_get_split (image, &now);

  if (old)
    {
      if (fabs (now.gap - old->settings.gap) > 1e-4)
        settings.gap = now.gap;
      if (fabs (now.edge - old->settings.edge) > 1e-4)
        settings.edge = now.edge;
      if (fabs (now.round - old->settings.round) > 1e-4)
        settings.round = now.round;
      if (now.color != old->settings.color)
        settings.color = now.color;
    }

  gimp_image_set_split (image, layout, &settings, TRUE);
}

static void
split_layout_clicked (GtkWidget *button,
                      Split     *split)
{
  const GimpSplitLayout *layout = g_object_get_data (G_OBJECT (button), "layout");
  GimpImage             *image;

  if (split->updating)
    return;

  image = split_get_page (split);

  if (image && gimp_image_get_split (image, NULL) != layout)
    {
      split_set_layout (split, image, layout);
      gimp_image_flush (image);
    }

  split_update (split);
}

static gint
split_count_photos (GimpImage *image)
{
  const GimpSplitLayout *layout = gimp_image_get_split (image, NULL);
  GList                 *list;
  gint                   n      = 0;

  if (! layout)
    {
      for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
        n += gimp_image_split_is_photo (list->data);
    }

  return n;
}

/*  Another layout of the same kind with @n places  */
static const GimpSplitLayout *
split_find_layout (const GimpSplitLayout *like,
                   gint                   n)
{
  const GimpSplitLayout *layouts;
  const GimpSplitLayout *best = NULL;
  gint                   n_layouts;
  gint                   i;

  layouts = gimp_split_layouts_get (&n_layouts);

  for (i = 0; i < n_layouts; i++)
    {
      const GimpSplitLayout *l = &layouts[i];

      if (l->n_cells < n)
        continue;

      /*  the first letters say what kind it is: "torn-3"  */
      if (! best || l->n_cells < best->n_cells ||
          (l->n_cells == best->n_cells && like && l->style == like->style &&
           l->stylized && best->style != like->style))
        best = l;
    }

  return best;
}

static void
split_photos_chosen (GSList   *files,
                     gpointer  data)
{
  Split                 *split = data;
  Gimp                  *gimp  = split->context->gimp;
  const GimpSplitLayout *layout;
  GimpImage             *image;
  GtkWidget             *progress;
  GList                 *layers = NULL;
  GSList                *list;
  gint                   n      = g_slist_length (files);
  gint                   n_free = 0;
  gint                   i      = 0;
  gint                   n_used;

  image = split_get_page (split);

  if (! image)
    return;

  progress = gimp_easy_progress_new (split->box, _("Adding your photos"));
  gimp_set_busy (gimp);

  for (list = files; list; list = g_slist_next (list), i++)
    {
      GimpPDBStatusType  status;
      GList             *opened;
      gchar             *text = g_strdup_printf (_("Photo %d of %d"), i + 1, n);

      gimp_easy_progress_set (progress, (i + 0.5) / (n + 1), text);
      g_free (text);

      opened = file_open_layers (gimp, split->context, NULL, image, TRUE, FALSE,
                                 list->data, GIMP_RUN_NONINTERACTIVE, NULL,
                                 &status, NULL);
      layers = g_list_concat (layers, opened);
    }

  n      = g_list_length (layers);
  layout = gimp_image_get_split (image, NULL);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Pictures"));

  /*  a page that was not divided yet, or one with too few places  */
  if (layout)
    n_free = gimp_image_count_split_places (image, &n_used);
  else
    n_used = split_count_photos (image);

  if (n_free < n)
    {
      const GimpSplitLayout *other;

      other = split_find_layout (layout, MIN (n + n_used, MAX_PHOTOS));

      if (other && other != layout &&
          (! layout || other->n_cells > layout->n_cells))
        split_set_layout (split, image, other);
    }

  i = gimp_image_fill_split (image, layers);
  gimp_image_undo_group_end (image);

  for (; i > 0 && layers; i--)
    layers = g_list_delete_link (layers, layers);

  if (layers)
    gimp_message (gimp, G_OBJECT (split->box), GIMP_MESSAGE_INFO,
                  _("There was no more room for %d of the photos."),
                  g_list_length (layers));

  /*  nobody has them yet  */
  for (; layers; layers = g_list_delete_link (layers, layers))
    {
      g_object_ref_sink (layers->data);
      g_object_unref (layers->data);
    }

  gimp_image_flush (image);
  gimp_unset_busy (gimp);
  gtk_widget_destroy (progress);

  split_update (split);
}

static void
split_photos_clicked (GtkWidget *button,
                      Split     *split)
{
  gimp_easy_photos_choose (button, _("Choose one to nine photos"),
                           _("Add them (%d)"), 1, MAX_PHOTOS,
                           split_photos_chosen, split);
}

static void
split_shuffle_clicked (GtkWidget *button,
                       Split     *split)
{
  GimpImage *image = split_get_image (split);

  if (image)
    {
      gimp_image_shuffle_split (image);
      gimp_image_flush (image);
    }
}

/*  settings  */

static gboolean
split_change (gpointer data)
{
  Split                 *split = data;
  GimpImage             *image = split_get_image (split);
  const GimpSplitLayout *layout;
  GimpSplitSettings      settings;
  gint64                 now   = g_get_monotonic_time ();
  gboolean               again;

  split->change_id = 0;

  if (! image || ! (layout = gimp_image_get_split (image, &settings)))
    return G_SOURCE_REMOVE;

  settings.gap   = gtk_adjustment_get_value (split->gap);
  settings.edge  = gtk_adjustment_get_value (split->edge);
  settings.round = gtk_adjustment_get_value (split->round);

  /*  the step before was of the same slider, and nothing happened since  */
  again = (split->image == image                    &&
           now - split->changed < ONE_STEP * 1000   &&
           split->undo                              &&
           split->undo == gimp_undo_stack_peek (gimp_image_get_undo_stack (image)));

  gimp_image_set_split (image, layout, &settings, ! again);
  gimp_image_flush (image);

  split->image   = image;
  split->undo    = gimp_undo_stack_peek (gimp_image_get_undo_stack (image));
  split->changed = g_get_monotonic_time ();

  return G_SOURCE_REMOVE;
}

static void
split_slider_changed (GtkAdjustment *adjustment,
                      Split         *split)
{
  /*  after what the user sees of the slider  */
  if (! split->updating && ! split->change_id)
    split->change_id = g_idle_add_full (GDK_PRIORITY_REDRAW + 5,
                                        split_change, split, NULL);
}

static void
split_color_chosen (GeglColor *color,
                    gpointer   data)
{
  Split                 *split = data;
  GimpImage             *image = split_get_image (split);
  const GimpSplitLayout *layout;
  GimpSplitSettings      settings;
  guchar                 rgb[3];

  if (! image || ! (layout = gimp_image_get_split (image, &settings)))
    return;

  gegl_color_get_pixel (color, babl_format ("R'G'B' u8"), rgb);
  settings.color = (rgb[0] << 16) | (rgb[1] << 8) | rgb[2];

  gimp_image_set_split (image, layout, &settings, TRUE);
  gimp_image_flush (image);
}

static void
split_filter (Split *split)
{
  gint   found[2] = { 0, 0 };
  GList *list;
  gint   i;

  for (list = split->buttons; list; list = g_list_next (list))
    {
      const GimpSplitLayout *layout = g_object_get_data (list->data, "layout");
      gboolean               show;

      show = (split->n_photos == 0                 ||
              layout->n_cells == split->n_photos   ||
              (split->n_photos == 6 && layout->n_cells > 6));

      gtk_widget_set_visible (gtk_widget_get_parent (list->data), show);
      found[layout->stylized ? 0 : 1] += show;
    }

  for (i = 0; i < 2; i++)
    gtk_widget_set_visible (split->headings[i], found[i] > 0);
}

static void
split_chip_toggled (GtkToggleButton *chip,
                    Split           *split)
{
  if (gtk_toggle_button_get_active (chip))
    {
      split->n_photos = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (chip), "n"));
      split_filter (split);
    }
}

/*  shows what the page is like now  */
static void
split_update (Split *split)
{
  GimpImage             *image = split_get_image (split);
  const GimpSplitLayout *layout = NULL;
  GimpSplitSettings      settings;
  gdouble                shape = 0.8;
  GList                 *list;

  if (image)
    {
      layout = gimp_image_get_split (image, &settings);
      shape  = CLAMP ((gdouble) gimp_image_get_width (image) /
                      gimp_image_get_height (image), 0.4, 2.5);
    }

  split->updating = TRUE;

  if (fabs (shape - split->shape) > 0.01)
    {
      split->shape = shape;
      gtk_widget_queue_draw (split->box);
    }

  for (list = split->buttons; list; list = g_list_next (list))
    gtk_toggle_button_set_active (list->data,
                                  layout &&
                                  layout == g_object_get_data (list->data, "layout"));

  gtk_stack_set_visible_child_name (GTK_STACK (split->stack),
                                    layout ? "tools" : "hint");

  if (layout && ! split->change_id)
    {
      GeglColor *color = gimp_easy_color_new (settings.color);

      gtk_adjustment_set_value (split->gap,   settings.gap);
      gtk_adjustment_set_value (split->edge,  settings.edge);
      gtk_adjustment_set_value (split->round, settings.round);
      gimp_easy_colors_set_color (split->colors, color);
      g_object_unref (color);
    }

  split->updating = FALSE;
}

static gboolean
split_update_idle (gpointer data)
{
  Split *split = data;

  split->update_id = 0;

  if (gtk_widget_get_mapped (split->box))
    split_update (split);

  return G_SOURCE_REMOVE;
}

/*  Undo can bring back another layout  */
static void
split_undo_event (GimpImage     *image,
                  GimpUndoEvent  event,
                  GimpUndo      *undo,
                  GtkWidget     *box)
{
  Split *split = g_object_get_data (G_OBJECT (box), "split");

  if (! split->update_id)
    split->update_id = g_idle_add (split_update_idle, split);
}

static void
split_image_changed (GimpContext *context,
                     GimpImage   *image,
                     GtkWidget   *box)
{
  Split     *split = g_object_get_data (G_OBJECT (box), "split");
  GimpImage *old   = g_weak_ref_get (&split->watched);

  if (old != image)
    {
      if (old)
        g_signal_handlers_disconnect_by_func (old, split_undo_event, box);

      if (image)
        g_signal_connect_object (image, "undo-event",
                                 G_CALLBACK (split_undo_event), box, 0);

      g_weak_ref_set (&split->watched, image);
    }

  g_clear_object (&old);

  if (! split->update_id)
    split->update_id = g_idle_add (split_update_idle, split);
}

static void
split_free (Split *split)
{
  g_clear_handle_id (&split->change_id, g_source_remove);
  g_clear_handle_id (&split->update_id, g_source_remove);
  g_weak_ref_clear (&split->watched);
  g_list_free (split->buttons);
  g_object_unref (split->context);
  g_free (split);
}

static GtkWidget *
split_button_new (Split                 *split,
                  const GimpSplitLayout *layout)
{
  GtkWidget *button = gtk_toggle_button_new ();
  GtkWidget *area   = gtk_drawing_area_new ();
  gchar     *text;

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button), "thumb");
  gtk_widget_set_size_request (area, PICTURE, PICTURE);
  gtk_container_add (GTK_CONTAINER (button), area);

  text = g_strdup_printf (ngettext ("%s, %d photo", "%s, %d photos", layout->n_cells),
                          gettext (layout->name), layout->n_cells);
  gtk_widget_set_tooltip_text (button, text);
  atk_object_set_name (gtk_widget_get_accessible (button), text);
  g_free (text);

  g_object_set_data (G_OBJECT (button), "layout", (gpointer) layout);
  g_object_set_data (G_OBJECT (area),   "layout", (gpointer) layout);

  g_signal_connect (area, "draw", G_CALLBACK (split_preview_draw), split);
  g_signal_connect (button, "clicked", G_CALLBACK (split_layout_clicked), split);

  split->buttons = g_list_append (split->buttons, button);

  return button;
}


/*  public functions  */

GtkWidget *
gimp_easy_split_new (GimpContext *context)
{
  const GimpSplitLayout *layouts;
  Split                 *split;
  GtkWidget             *button;
  GtkWidget             *hbox;
  GtkWidget             *vbox;
  GtkWidget             *popover;
  GtkWidget             *slider;
  GtkWidget             *chip = NULL;
  gint                   n_layouts;
  gint                   i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  split          = g_new0 (Split, 1);
  split->context = g_object_ref (context);
  split->shape   = 0.8;
  g_weak_ref_init (&split->watched, NULL);
  split->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  g_object_set_data_full (G_OBJECT (split->box), "split", split,
                          (GDestroyNotify) split_free);

  button = gtk_button_new_with_label (_("Add photos"));
  gtk_button_set_image (GTK_BUTTON (button),
                        gtk_image_new_from_icon_name ("gimp-pictures",
                                                      GTK_ICON_SIZE_BUTTON));
  gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-primary");
  gtk_widget_set_tooltip_text (button,
                               _("Choose several at once. Each of them gets a place."));
  g_signal_connect (button, "clicked", G_CALLBACK (split_photos_clicked), split);
  gtk_box_pack_start (GTK_BOX (split->box), button, FALSE, FALSE, 0);

  /*  These two take turns and are equally high. If the layouts moved down after the
   *  first click, the next one would hit something else
   */
  split->stack = gtk_stack_new ();
  gtk_box_pack_start (GTK_BOX (split->box), split->stack, FALSE, FALSE, 0);

  gtk_stack_add_named (GTK_STACK (split->stack),
                       gimp_easy_label_new (_("Click on a layout. Photos that are on "
                                              "the page move into it. A click on an "
                                              "empty place asks for a photo."),
                                            "page-text"),
                       "hint");

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_widget_set_valign (hbox, GTK_ALIGN_CENTER);
  gtk_stack_add_named (GTK_STACK (split->stack), hbox, "tools");

  button = gtk_button_new_with_label (_("Shuffle"));
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-secondary");
  gtk_widget_set_tooltip_text (button, _("Each photo goes to the next place"));
  g_signal_connect (button, "clicked", G_CALLBACK (split_shuffle_clicked), split);
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);

  button = gtk_menu_button_new ();
  gtk_container_add (GTK_CONTAINER (button), gtk_label_new (_("Space and color")));
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-secondary");
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);

  popover = gtk_popover_new (button);
  gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_BOTTOM);
  gtk_style_context_add_class (gtk_widget_get_style_context (popover),
                               "studio-popover");
  gtk_menu_button_set_popover (GTK_MENU_BUTTON (button), popover);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_container_set_border_width (GTK_CONTAINER (vbox), 12);
  gtk_widget_set_size_request (vbox, 250, -1);
  gtk_container_add (GTK_CONTAINER (popover), vbox);

  slider = gimp_easy_slider_new (_("Space between"), 0.0, 0.08, &split->gap);
  gtk_box_pack_start (GTK_BOX (vbox), slider, FALSE, FALSE, 0);
  slider = gimp_easy_slider_new (_("Space around"), 0.0, 0.12, &split->edge);
  gtk_box_pack_start (GTK_BOX (vbox), slider, FALSE, FALSE, 0);
  slider = gimp_easy_slider_new (_("Round corners"), 0.0, 0.12, &split->round);
  gtk_box_pack_start (GTK_BOX (vbox), slider, FALSE, FALSE, 0);

  g_signal_connect (split->gap,   "value-changed",
                    G_CALLBACK (split_slider_changed), split);
  g_signal_connect (split->edge,  "value-changed",
                    G_CALLBACK (split_slider_changed), split);
  g_signal_connect (split->round, "value-changed",
                    G_CALLBACK (split_slider_changed), split);

  split->colors = gimp_easy_colors_new (split_colors, G_N_ELEMENTS (split_colors),
                                        NULL, split_color_chosen, split);
  gtk_box_pack_start (GTK_BOX (vbox), split->colors, FALSE, FALSE, 0);
  gtk_widget_show_all (vbox);

  /*  how many photos  */
  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_pack_start (GTK_BOX (split->box), hbox, FALSE, FALSE, 0);

  for (i = 0; i <= 6; i++)
    {
      gchar *text;

      if (i == 1)
        continue;

      text = i == 0 ? g_strdup (C_("photos", "All")) :
                      g_strdup_printf (i == 6 ? "%d+" : "%d", i);
      chip = gtk_radio_button_new_with_label_from_widget (GTK_RADIO_BUTTON (chip),
                                                          text);
      g_free (text);

      gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (chip), FALSE);
      gtk_widget_set_focus_on_click (chip, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (chip),
                                   "studio-chip");
      gtk_widget_set_tooltip_text (chip, i == 0 ? _("All layouts") :
                                                  _("Layouts for so many photos"));
      g_object_set_data (G_OBJECT (chip), "n", GINT_TO_POINTER (i));
      g_signal_connect (chip, "toggled", G_CALLBACK (split_chip_toggled), split);
      gtk_box_pack_start (GTK_BOX (hbox), chip, TRUE, TRUE, 0);
    }

  for (i = 0; i < 2; i++)
    {
      split->headings[i] = gimp_easy_label_new (i == 0 ? _("With style") : _("Simple"),
                                                "page-heading");
      gtk_box_pack_start (GTK_BOX (split->box), split->headings[i], FALSE, FALSE, 0);

      split->flows[i] = gtk_flow_box_new ();
      gtk_flow_box_set_selection_mode (GTK_FLOW_BOX (split->flows[i]),
                                       GTK_SELECTION_NONE);
      gtk_flow_box_set_min_children_per_line (GTK_FLOW_BOX (split->flows[i]), COLUMNS);
      gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (split->flows[i]), COLUMNS);
      gtk_flow_box_set_homogeneous (GTK_FLOW_BOX (split->flows[i]), TRUE);
      gtk_box_pack_start (GTK_BOX (split->box), split->flows[i], FALSE, FALSE, 0);
    }

  layouts = gimp_split_layouts_get (&n_layouts);

  for (i = 0; i < n_layouts; i++)
    gtk_container_add (GTK_CONTAINER (split->flows[layouts[i].stylized ? 0 : 1]),
                       split_button_new (split, &layouts[i]));

  gtk_widget_show_all (split->box);

  g_signal_connect_object (context, "image-changed",
                           G_CALLBACK (split_image_changed), split->box, 0);
  g_signal_connect_swapped (split->box, "map", G_CALLBACK (split_update), split);

  split_image_changed (context, gimp_context_get_image (context), split->box);

  return split->box;
}
