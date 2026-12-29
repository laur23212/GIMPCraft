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
/* gimpreimaginebox.c — The controls of AI Reimagine: choose a layer and what it
 *                      should become, then pick a result.
 *
 * exports: gimp_reimagine_box_new()
 * used_by: app/display/gimpeasypanel.c, app/dialogs/reimagine-dialog.c
 * related: plug-ins/python/local-ai/ai_reimagine.py — does the work, and asks for
 *          the model if it is not on this computer yet
 *          app/core/gimpaicommand.c — what was meant by the description
 * rules:   RESULT_PARASITE and the names of the arguments are the same in
 *          ai_reimagine.py, the styles are the same in fill_engine.py.
 *          The image may be closed at any time while the plug-in works.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai reimagine | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpadjustmentlayer.h"
#include "core/gimpcontext.h"
#include "core/gimpfacefinder.h"
#include "core/gimpimage.h"
#include "core/gimpimage-ai-command.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimplayer.h"

#include "config/gimpdisplayconfig.h"

#include "menus/menus.h"

#include "widgets/gimpcontainerview.h"
#include "widgets/gimpitemtreeview.h"
#include "widgets/gimplayertreeview.h"

#include "gimpairesults.h"
#include "gimpairun.h"
#include "gimpeasywidgets.h"
#include "gimpguidance.h"
#include "gimpreimaginebox.h"

#include "gimp-intl.h"


#define REIMAGINE_PROCEDURE "python-fu-ai-reimagine"
#define MODEL_PROCEDURE     "python-fu-ai-fill"
#define RESULT_PARASITE     "gimpcraft-ai-reimagine"

#define LAYER_SIZE          32
#define LIST_HEIGHT         130
#define COLUMNS             3
#define PULSE_INTERVAL      150  /* ms */

/*  The AI draws about this many pixels, more only get larger  */
#define DRAWN_PIXELS        (1024 * 1024)

/*  How much around the features of a face belongs to it  */
#define FACE_MARGIN         0.08


typedef struct
{
  const gchar *name;
  const gchar *title;
  gboolean     photo;   /*  it stays one, so the faces should stay as well  */
} Style;

static const Style styles[] =
{
  { "fresh",      N_("Fresh version"),  TRUE  },
  { "sunset",     N_("Sunset"),         TRUE  },
  { "night",      N_("Night"),          TRUE  },
  { "winter",     N_("Winter"),         TRUE  },
  { "watercolor", N_("Watercolor"),     FALSE },
  { "oil",        N_("Oil painting"),   FALSE },
  { "pencil",     N_("Pencil"),         FALSE },
  { "anime",      N_("Anime"),          FALSE },
  { "comic",      N_("Comic"),          FALSE },
  { "3d",         N_("3D film"),        FALSE },
  { "clay",       N_("Clay"),           FALSE },
  { "neon",       N_("Neon city"),      TRUE  }
};

typedef struct
{
  const gchar *name;
  const gchar *title;
  const gchar *tooltip;
} Amount;

static const Amount amounts[] =
{
  { "little", NC_("ai-amount", "A little"), N_("Everything stays where it is") },
  { "medium", NC_("ai-amount", "Medium"),   N_("The same picture, drawn anew") },
  { "lot",    NC_("ai-amount", "A lot"),    N_("The AI is free to change things") }
};


typedef struct
{
  GimpContext   *context;
  GimpImage     *image;       /*  NULL if none is open                 */
  gboolean       closed;      /*  while the plug-in worked for it      */

  GtkWidget     *box;
  GtkWidget     *styles[G_N_ELEMENTS (styles)];
  GtkWidget     *amounts[G_N_ELEMENTS (amounts)];
  GtkWidget     *entry;
  GtkWidget     *faces;       /*  NULL if faces can't be found          */
  gboolean       faces_set;   /*  by the user, the style must not do it */
  gboolean       style_set;   /*  the same, the description must not    */
  gboolean       amount_set;
  GtkWidget     *controls;
  GtkWidget     *count;
  GtkWidget     *generate;
  GtkWidget     *instead;     /*  a tool that only changes this         */
  GtkWidget     *working;
  GtkWidget     *bar;
  GtkWidget     *stop;
  GtkWidget     *results_place;
  GtkWidget     *hint;

  GimpAiRun     *run;         /*  NULL while nothing is done  */
  GimpLayer     *layer;       /*  what it is for              */
  gchar         *keep;        /*  the faces                   */
  gdouble        value;
  gboolean       choosing;    /*  it only asks for the model  */
  guint          pulse_id;
  gchar         *error;       /*  shown until something is changed  */
  GimpAiCommand  command;     /*  what needs no AI                  */
  gboolean       updating;

  GimpAiResults *results;     /*  NULL without an image  */
} ReimagineBox;


static void   reimagine_box_update    (ReimagineBox *box);
static void   reimagine_box_set_image (ReimagineBox *box,
                                       GimpImage    *image);


/*  what was chosen  */

static const Style *
reimagine_box_get_style (ReimagineBox *box)
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (styles); i++)
    if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (box->styles[i])))
      return &styles[i];

  return NULL;
}

static const gchar *
reimagine_box_get_amount (ReimagineBox *box)
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (amounts); i++)
    if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (box->amounts[i])))
      return amounts[i].name;

  return "medium";
}

static gboolean
reimagine_box_has_description (ReimagineBox *box)
{
  gchar    *text = g_strdup (gtk_entry_get_text (GTK_ENTRY (box->entry)));
  gboolean  has  = *g_strstrip (text) != '\0';

  g_free (text);

  return has;
}

/*  The chosen layer. For one of the results it is what they were made from, so
 *  that a second try does not start from the first one.
 */
static GimpLayer *
reimagine_box_get_layer (ReimagineBox *box)
{
  GList     *layers;
  GimpLayer *layer;

  layers = box->image ? gimp_image_get_selected_layers (box->image) : NULL;

  if (! layers || layers->next)
    return NULL;

  layer = layers->data;

  if (gimp_ai_results_has_layer (box->results, layer))
    {
      layer = gimp_ai_results_get_original (box->results);

      if (! layer || ! gimp_item_is_attached (GIMP_ITEM (layer)))
        return NULL;
    }

  return GIMP_IS_ADJUSTMENT_LAYER (layer) ? NULL : layer;
}

/*  Something like "make my hair green", or "brighter", for the photo. It needs no
 *  AI, and nothing else changes.
 */
static gboolean
reimagine_box_can_do_it (ReimagineBox *box)
{
  GimpLayer *layer = reimagine_box_get_layer (box);

  return (layer && box->command.type != GIMP_AI_COMMAND_NONE &&
          layer == gimp_image_get_photo (box->image)         &&
          ! gimp_ai_command_get_missing (&box->command, box->image));
}

/*  "x,y,width,height;..." of an ellipse around each face, in pixels of the layer  */
static gchar *
reimagine_box_find_faces (GimpLayer *layer)
{
  GString *text  = g_string_new (NULL);
  GArray  *faces = gimp_face_finder_find (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)));
  guint    i;
  gint     p, c;

  for (i = 0; i < faces->len; i++)
    {
      const GimpFace *face   = &g_array_index (faces, GimpFace, i);
      gdouble         min[2] = {  G_MAXDOUBLE,  G_MAXDOUBLE };
      gdouble         max[2] = { -G_MAXDOUBLE, -G_MAXDOUBLE };
      gchar           number[G_ASCII_DTOSTR_BUF_SIZE];

      for (p = 0; p < GIMP_FACE_N_POINTS; p++)
        for (c = 0; c < 2; c++)
          {
            min[c] = MIN (min[c], face->points[p][c]);
            max[c] = MAX (max[c], face->points[p][c]);
          }

      for (c = 0; c < 2; c++)
        {
          gdouble margin = FACE_MARGIN * (max[c] - min[c]);

          min[c] -= margin;
          max[c] += margin;
        }

      /*  never with a decimal comma  */
      g_string_append (text, g_ascii_formatd (number, sizeof (number), "%.1f", min[0]));
      g_string_append_c (text, ',');
      g_string_append (text, g_ascii_formatd (number, sizeof (number), "%.1f", min[1]));
      g_string_append_c (text, ',');
      g_string_append (text, g_ascii_formatd (number, sizeof (number), "%.1f", max[0] - min[0]));
      g_string_append_c (text, ',');
      g_string_append (text, g_ascii_formatd (number, sizeof (number), "%.1f", max[1] - min[1]));
      g_string_append_c (text, ';');
    }

  g_array_unref (faces);

  return g_string_free (text, FALSE);
}


/*  the plug-in  */

static void
reimagine_box_set_argument (const gchar *name,
                            GValue      *value,
                            gpointer     data)
{
  ReimagineBox *box   = data;
  const Style  *style = reimagine_box_get_style (box);

  if (! strcmp (name, "image"))
    {
      g_value_set_object (value, box->image);
    }
  else if (! strcmp (name, "style"))
    {
      g_value_set_string (value, style ? style->name : "");
    }
  else if (! strcmp (name, "prompt"))
    {
      g_value_set_string (value, gtk_entry_get_text (GTK_ENTRY (box->entry)));
    }
  else if (! strcmp (name, "amount"))
    {
      g_value_set_string (value, reimagine_box_get_amount (box));
    }
  else if (! strcmp (name, "keep"))
    {
      g_value_set_string (value, box->keep ? box->keep : "");
    }
  else if (! strcmp (name, "variations"))
    {
      g_value_set_int (value, gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (box->count)));
    }
  else if (! strcmp (name, "window"))
    {
      g_value_set_string (value, box->choosing ? "model" : "ask");
    }
  else if (GIMP_VALUE_HOLDS_CORE_OBJECT_ARRAY (value))
    {
      GObject *drawables[] = { box->choosing ? NULL : G_OBJECT (box->layer), NULL };

      g_value_set_boxed (value, drawables);
    }
}

static void
reimagine_box_set_progress (gdouble  value,
                            gpointer data)
{
  ReimagineBox *box = data;

  box->value = value;

  gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (box->bar),
                                  value > 0.0 && value < 1.0);

  if (value > 0.0 && value < 1.0)
    gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), value);
}

static gboolean
reimagine_box_pulse (gpointer data)
{
  ReimagineBox *box = data;

  if (! box->choosing)
    {
      gchar *hint = gimp_ai_run_get_hint (box->run);

      if (strcmp (hint, gtk_label_get_text (GTK_LABEL (box->hint))))
        gtk_label_set_text (GTK_LABEL (box->hint), hint);

      g_free (hint);
    }

  /*  nobody knows how long it takes to load the model  */
  if (box->value <= 0.0 || box->value >= 1.0)
    gtk_progress_bar_pulse (GTK_PROGRESS_BAR (box->bar));

  return G_SOURCE_CONTINUE;
}

/*  In whatever way: it may also be canceled, or have crashed  */
static void
reimagine_box_finished (const gchar *error,
                        gpointer     data)
{
  ReimagineBox *box = data;

  g_clear_handle_id (&box->pulse_id, g_source_remove);
  g_clear_pointer (&box->run, gimp_ai_run_free);
  g_clear_pointer (&box->keep, g_free);
  g_clear_object (&box->layer);

  g_free (box->error);
  box->error = box->closed ? NULL : g_strdup (error);
  box->closed = FALSE;

  if (box->results)
    gimp_ai_results_end (box->results);

  /*  another one may be active by now  */
  reimagine_box_set_image (box, gimp_context_get_image (box->context));
}

static void
reimagine_box_run (ReimagineBox *box,
                   gboolean      choose_model)
{
  g_clear_pointer (&box->error, g_free);

  box->choosing = choose_model;
  box->value    = 0.0;

  gtk_widget_set_sensitive (box->stop, TRUE);
  gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), 0.0);
  box->pulse_id = g_timeout_add (PULSE_INTERVAL, reimagine_box_pulse, box);

  box->run = gimp_ai_run_new (box->context->gimp,
                              gimp_context_get_display (box->context),
                              choose_model ? MODEL_PROCEDURE : REIMAGINE_PROCEDURE,
                              reimagine_box_set_argument,
                              reimagine_box_set_progress,
                              reimagine_box_finished,
                              box);
  reimagine_box_update (box);
}

static void
reimagine_box_generate (GtkWidget    *widget,
                        ReimagineBox *box)
{
  GimpLayer *layer = reimagine_box_get_layer (box);

  if (box->run || ! layer ||
      (! reimagine_box_get_style (box) && ! reimagine_box_has_description (box)))
    return;

  g_set_object (&box->layer, layer);

  if (box->faces && gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (box->faces)))
    {
      gimp_set_busy (box->context->gimp);
      box->keep = reimagine_box_find_faces (layer);
      gimp_unset_busy (box->context->gimp);
    }

  /*  For another layer, the results stay as they are  */
  if (gimp_ai_results_get_original (box->results) != layer)
    gimp_ai_results_forget (box->results);

  gimp_ai_results_begin (box->results);
  gimp_ai_results_set_original (box->results, layer);

  reimagine_box_run (box, FALSE);
}

static void
reimagine_box_instead_clicked (GtkWidget    *button,
                               ReimagineBox *box)
{
  gchar *message = NULL;

  if (box->run || ! reimagine_box_can_do_it (box))
    return;

  gimp_set_busy (box->context->gimp);
  gimp_ai_command_run (&box->command, box->image, &message);
  gimp_unset_busy (box->context->gimp);

  /*  the photo is the one to go on with  */
  gimp_easy_select_photo (box->image);

  g_free (box->error);
  box->error = message;

  reimagine_box_update (box);
}

static void
reimagine_box_stop_clicked (GtkWidget    *button,
                            ReimagineBox *box)
{
  if (box->run)
    gimp_ai_run_cancel (box->run);

  gtk_widget_set_sensitive (button, FALSE);
}

static void
reimagine_box_model_clicked (GtkWidget    *button,
                             ReimagineBox *box)
{
  if (! box->run && box->image)
    reimagine_box_run (box, TRUE);
}


/*  the image  */

static void
reimagine_box_results_changed (gpointer data)
{
  reimagine_box_update (data);
}

static void
reimagine_box_layers_changed (GimpImage    *image,
                              ReimagineBox *box)
{
  if (! box->run)
    g_clear_pointer (&box->error, g_free);

  reimagine_box_update (box);
}

/*  It is closed  */
static void
reimagine_box_image_disconnect (GimpImage    *image,
                                ReimagineBox *box)
{
  if (box->run)
    {
      box->closed = TRUE;
      gimp_ai_run_cancel (box->run);
    }

  g_signal_handlers_disconnect_by_data (image, box);
  g_clear_pointer (&box->results, gimp_ai_results_free);
  box->image = NULL;

  reimagine_box_update (box);
}

static void
reimagine_box_set_image (ReimagineBox *box,
                         GimpImage    *image)
{
  /*  what is made belongs to the old one, this is called again after it  */
  if (image != box->image && ! box->run)
    {
      if (box->image)
        {
          g_signal_handlers_disconnect_by_data (box->image, box);
          g_clear_pointer (&box->results, gimp_ai_results_free);
        }

      box->image = image;

      if (image)
        {
          box->results = gimp_ai_results_new (image, RESULT_PARASITE,
                                              reimagine_box_results_changed,
                                              box);
          gtk_box_pack_start (GTK_BOX (box->results_place),
                              gimp_ai_results_create_row (box->results, TRUE),
                              FALSE, FALSE, 0);

          g_signal_connect (image, "selected-layers-changed",
                            G_CALLBACK (reimagine_box_layers_changed),
                            box);
          g_signal_connect (image, "disconnect",
                            G_CALLBACK (reimagine_box_image_disconnect),
                            box);
        }
    }

  reimagine_box_update (box);
}

static void
reimagine_box_image_changed (GimpContext  *context,
                             GimpImage    *image,
                             ReimagineBox *box)
{
  reimagine_box_set_image (box, image);
}


/*  the controls  */

static void
reimagine_box_update (ReimagineBox *box)
{
  GimpLayer   *layer   = reimagine_box_get_layer (box);
  gboolean     working = (box->run != NULL);
  gboolean     wanted  = (reimagine_box_get_style (box) != NULL ||
                          reimagine_box_has_description (box));
  gboolean     instead = ! working && reimagine_box_can_do_it (box);
  gchar       *does    = NULL;
  const gchar *hint;

  if (box->error)
    hint = box->error;
  else if (instead)
    hint = does = gimp_ai_command_describe (&box->command, box->image);
  else if (box->command.type == GIMP_AI_COMMAND_REMOVE && ! working && layer)
    hint = _("To remove one thing, use \"AI Fill\" and mark it. "
             "Here all of the layer is drawn anew.");
  else if (working && box->choosing)
    hint = _("Choose a model in the window.");
  else if (working)
    hint = does = gimp_ai_run_get_hint (box->run);
  else if (! box->image)
    hint = _("Open a picture first.");
  else if (! layer)
    hint = _("Choose one layer with a picture in the list.");
  else if (! wanted)
    hint = _("Choose a style, or describe what you want.");
  else if ((gdouble) gimp_item_get_width  (GIMP_ITEM (layer)) *
           (gdouble) gimp_item_get_height (GIMP_ITEM (layer)) > 2.0 * DRAWN_PIXELS)
    hint = _("This layer is large. The AI draws about one megapixel, so the "
             "result is less sharp than the original.");
  else
    hint = _("The layer itself is kept, below the result. It runs on this "
             "computer and nothing is uploaded.");

  gtk_label_set_text (GTK_LABEL (box->hint), hint);
  g_free (does);

  gtk_widget_set_visible (box->instead, instead);
  if (instead)
    gtk_style_context_remove_class (gtk_widget_get_style_context (box->generate),
                                    "suggested-action");
  else
    gtk_style_context_add_class (gtk_widget_get_style_context (box->generate),
                                 "suggested-action");

  gtk_widget_set_sensitive (box->controls, ! working && box->image != NULL);
  gtk_widget_set_sensitive (box->generate, layer != NULL && wanted);
  gtk_widget_set_visible (box->working, working);

  if (box->results)
    gimp_ai_results_update (box->results, ! working);
}

/*  Enter does what the most visible button does  */
static void
reimagine_box_entry_activated (GtkWidget    *entry,
                               ReimagineBox *box)
{
  if (gtk_widget_get_visible (box->instead))
    gtk_button_clicked (GTK_BUTTON (box->instead));
  else
    gtk_button_clicked (GTK_BUTTON (box->generate));
}

static void
reimagine_box_style_toggled (GtkToggleButton *button,
                             ReimagineBox    *box)
{
  const Style *style;
  gint         i;

  if (box->updating)
    return;

  box->updating  = TRUE;
  box->style_set = TRUE;

  /*  one or none, for only the description  */
  if (gtk_toggle_button_get_active (button))
    for (i = 0; i < G_N_ELEMENTS (styles); i++)
      if (box->styles[i] != GTK_WIDGET (button))
        gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->styles[i]), FALSE);

  style = reimagine_box_get_style (box);

  /*  a real face in a painting looks odd  */
  if (box->faces && ! box->faces_set)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->faces),
                                  ! style || style->photo);

  box->updating = FALSE;

  g_clear_pointer (&box->error, g_free);
  reimagine_box_update (box);
}

static void
reimagine_box_faces_toggled (GtkToggleButton *button,
                             ReimagineBox    *box)
{
  if (! box->updating)
    box->faces_set = TRUE;
}

static void
reimagine_box_amount_toggled (GtkToggleButton *button,
                              ReimagineBox    *box)
{
  if (! box->updating)
    box->amount_set = TRUE;
}

/*  Chooses what the description says, where it can be seen. What was clicked
 *  before stays as it is.
 */
static void
reimagine_box_entry_changed (GtkEntry     *entry,
                             ReimagineBox *box)
{
  gboolean     described = reimagine_box_has_description (box);
  GimpAiWishes wishes;
  gint         i;

  gimp_ai_command_parse (gtk_entry_get_text (entry), &box->command);
  gimp_ai_wishes_parse  (gtk_entry_get_text (entry), &wishes);

  box->updating = TRUE;

  if (! box->style_set)
    for (i = 0; i < G_N_ELEMENTS (styles); i++)
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->styles[i]),
                                    wishes.style ?
                                    ! strcmp (styles[i].name, wishes.style) :
                                    ! described && i == 0);

  if (! box->amount_set)
    for (i = 0; i < G_N_ELEMENTS (amounts); i++)
      if (! strcmp (amounts[i].name, wishes.amount ? wishes.amount : "medium"))
        gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->amounts[i]), TRUE);

  if (box->faces && ! box->faces_set)
    {
      const Style *style = reimagine_box_get_style (box);

      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->faces),
                                    wishes.keep_faces >= 0 ? wishes.keep_faces :
                                    ! style || style->photo);
    }

  box->updating = FALSE;

  g_clear_pointer (&box->error, g_free);
  reimagine_box_update (box);
}

static void
reimagine_box_destroy (GtkWidget    *widget,
                       ReimagineBox *box)
{
  if (! box->context)
    return;

  g_signal_handlers_disconnect_by_data (box->context, box);

  g_clear_pointer (&box->run, gimp_ai_run_free);
  g_clear_handle_id (&box->pulse_id, g_source_remove);

  if (box->image)
    {
      g_signal_handlers_disconnect_by_data (box->image, box);
      g_clear_pointer (&box->results, gimp_ai_results_free);
      box->image = NULL;
    }

  g_clear_object (&box->layer);
  g_clear_pointer (&box->keep, g_free);
  g_clear_pointer (&box->error, g_free);
  g_clear_object (&box->context);
}

static GtkWidget *
reimagine_box_create_list (ReimagineBox *box)
{
  GtkWidget *view;

  view = gimp_item_tree_view_new (GIMP_TYPE_LAYER_TREE_VIEW,
                                  LAYER_SIZE, 2, FALSE,
                                  gimp_context_get_image (box->context),
                                  menus_get_global_menu_factory (box->context->gimp),
                                  "<Layers>", "/layers-popup");
  gimp_layer_tree_view_set_simple (GIMP_LAYER_TREE_VIEW (view));
  gimp_container_view_set_context (GIMP_CONTAINER_VIEW (view), box->context);
  gtk_widget_set_size_request (view, -1, LIST_HEIGHT);
  gtk_widget_set_visible (view, TRUE);

  /*  gtk_widget_show_all() must not show what was hidden  */
  gtk_widget_set_no_show_all (view, TRUE);

  return view;
}


/*  public functions  */

GtkWidget *
gimp_reimagine_box_new (GimpContext *context)
{
  ReimagineBox *box;
  GtkWidget    *grid;
  GtkWidget    *row;
  GtkWidget    *button;
  gint          i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  box = g_new0 (ReimagineBox, 1);

  box->context = g_object_ref (context);
  box->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  /*  for the theme, see themes/GIMPCraft/common.css  */
  gtk_widget_set_name (box->box, "gimp-reimagine-box");
  g_object_set_data_full (G_OBJECT (box->box), "gimp-reimagine-box", box, g_free);

  gtk_box_pack_start (GTK_BOX (box->box),
                      gimp_guidance_new (GIMP_DISPLAY_CONFIG (context->gimp->config),
                                         "reimagine",
                                         _("All of the layer is drawn anew, so small "
                                           "things change as well: letters, hands, "
                                           "faces far away."),
                                         _("\342\200\242 To change only one thing, use the other "
                                           "pages or AI Fill.\n"
                                           "\342\200\242 Begin with \"A little\" for your own "
                                           "photos, and \"A lot\" for something new.\n"
                                           "\342\200\242 Say what you see, not only a mood: "
                                           "\"a castle in the snow, evening light\".\n"
                                           "\342\200\242 Make two or three results and compare "
                                           "them with the original.\n"
                                           "\342\200\242 It is fast with a graphics card. Without "
                                           "one it can take an hour. You can go on "
                                           "working meanwhile.")),
                      FALSE, FALSE, 0);

  box->controls = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_box_pack_start (GTK_BOX (box->box), box->controls, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (box->controls),
                      gimp_easy_label_new (_("Which layer?"), "heading"),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box->controls), reimagine_box_create_list (box),
                      FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (box->controls),
                      gimp_easy_label_new (_("What should it become?"), "heading"),
                      FALSE, FALSE, 0);

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
  gtk_style_context_add_class (gtk_widget_get_style_context (grid), "choices");
  gtk_box_pack_start (GTK_BOX (box->controls), grid, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (styles); i++)
    {
      GtkWidget *label = gtk_label_new (gettext (styles[i].title));

      button = box->styles[i] = gtk_toggle_button_new ();
      gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 13);
      gtk_label_set_width_chars (GTK_LABEL (label), 1);
      gtk_container_add (GTK_CONTAINER (button), label);
      gtk_widget_set_tooltip_text (button, gettext (styles[i].title));
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_grid_attach (GTK_GRID (grid), button, i % COLUMNS, i / COLUMNS, 1, 1);
    }

  box->entry = gtk_entry_new ();
  gtk_entry_set_placeholder_text (GTK_ENTRY (box->entry),
                                  _("Or say it in your own words"));
  gtk_widget_set_tooltip_text (box->entry,
                               _("Together with a style, or alone. English is "
                                 "understood best."));
  gtk_entry_set_width_chars (GTK_ENTRY (box->entry), 12);
  gtk_box_pack_start (GTK_BOX (box->controls), box->entry, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (box->controls),
                      gimp_easy_label_new (_("How much changes?"), "heading"),
                      FALSE, FALSE, 0);

  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_set_homogeneous (GTK_BOX (row), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (row), "linked");
  gtk_style_context_add_class (gtk_widget_get_style_context (row), "choices");
  gtk_box_pack_start (GTK_BOX (box->controls), row, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (amounts); i++)
    {
      button = gtk_radio_button_new_with_label_from_widget (i > 0 ? GTK_RADIO_BUTTON (box->amounts[0]) : NULL,
                                                            g_dpgettext2 (NULL, "ai-amount",
                                                                          amounts[i].title));
      box->amounts[i] = button;
      gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (button), FALSE);
      gtk_widget_set_tooltip_text (button, gettext (amounts[i].tooltip));
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_box_pack_start (GTK_BOX (row), button, TRUE, TRUE, 0);
    }

  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->amounts[1]), TRUE);

  for (i = 0; i < G_N_ELEMENTS (amounts); i++)
    g_signal_connect (box->amounts[i], "toggled",
                      G_CALLBACK (reimagine_box_amount_toggled),
                      box);

  if (gimp_face_finder_is_available ())
    {
      box->faces = gtk_check_button_new_with_label (_("Keep faces as they are"));
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->faces), TRUE);
      gtk_box_pack_start (GTK_BOX (box->controls), box->faces, FALSE, FALSE, 4);
      g_signal_connect (box->faces, "toggled",
                        G_CALLBACK (reimagine_box_faces_toggled),
                        box);
    }

  box->instead = gtk_button_new_with_label (_("Change Only This"));
  gtk_widget_set_tooltip_text (box->instead,
                               _("With a tool of GIMPCraft. Quick, and nothing is "
                                 "drawn anew"));
  gtk_style_context_add_class (gtk_widget_get_style_context (box->instead),
                               "suggested-action");
  gtk_box_pack_start (GTK_BOX (box->controls), box->instead, FALSE, FALSE, 0);
  g_signal_connect (box->instead, "clicked",
                    G_CALLBACK (reimagine_box_instead_clicked),
                    box);

  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_pack_start (GTK_BOX (box->controls), row, FALSE, FALSE, 0);

  box->generate = gtk_button_new_with_label (_("Reimagine"));
  gtk_style_context_add_class (gtk_widget_get_style_context (box->generate),
                               "suggested-action");
  gtk_box_pack_start (GTK_BOX (row), box->generate, TRUE, TRUE, 0);

  box->count = gtk_spin_button_new_with_range (1, 4, 1);
  gtk_spin_button_set_value (GTK_SPIN_BUTTON (box->count), 2);
  gtk_widget_set_tooltip_text (box->count,
                               _("How many results to choose from. Fewer are "
                                 "faster"));
  gtk_box_pack_start (GTK_BOX (row), box->count, FALSE, FALSE, 0);

  button = gtk_button_new_from_icon_name (GIMP_ICON_PREFERENCES_SYSTEM,
                                          GTK_ICON_SIZE_MENU);
  gtk_widget_set_tooltip_text (button, _("Choose or download the AI model"));
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_box_pack_start (GTK_BOX (row), button, FALSE, FALSE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (reimagine_box_model_clicked),
                    box);

  /*  while it works  */
  box->working = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_pack_start (GTK_BOX (box->box), box->working, FALSE, FALSE, 0);

  box->bar = gtk_progress_bar_new ();
  gtk_widget_set_valign (box->bar, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (box->working), box->bar, TRUE, TRUE, 0);

  box->stop = gtk_button_new_with_label (_("Stop"));
  gtk_box_pack_start (GTK_BOX (box->working), box->stop, FALSE, FALSE, 0);
  g_signal_connect (box->stop, "clicked",
                    G_CALLBACK (reimagine_box_stop_clicked),
                    box);

  box->results_place = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gtk_box_pack_start (GTK_BOX (box->box), box->results_place, FALSE, FALSE, 0);

  box->hint = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (box->hint), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (box->hint), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (box->hint), 32);
  gtk_style_context_add_class (gtk_widget_get_style_context (box->hint),
                               "page-text");
  gtk_box_pack_start (GTK_BOX (box->box), box->hint, FALSE, FALSE, 0);

  gtk_widget_show_all (box->box);
  gtk_widget_hide (box->working);
  gtk_widget_set_no_show_all (box->working, TRUE);
  gtk_widget_hide (box->instead);
  gtk_widget_set_no_show_all (box->instead, TRUE);

  for (i = 0; i < G_N_ELEMENTS (styles); i++)
    g_signal_connect (box->styles[i], "toggled",
                      G_CALLBACK (reimagine_box_style_toggled),
                      box);

  g_signal_connect (box->entry, "changed",
                    G_CALLBACK (reimagine_box_entry_changed),
                    box);
  g_signal_connect (box->entry, "activate",
                    G_CALLBACK (reimagine_box_entry_activated),
                    box);
  g_signal_connect (box->generate, "clicked",
                    G_CALLBACK (reimagine_box_generate),
                    box);
  g_signal_connect (context, "image-changed",
                    G_CALLBACK (reimagine_box_image_changed),
                    box);
  g_signal_connect (box->box, "destroy",
                    G_CALLBACK (reimagine_box_destroy),
                    box);

  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (box->styles[0]), TRUE);
  box->style_set = FALSE;
  reimagine_box_set_image (box, gimp_context_get_image (context));

  return box->box;
}
