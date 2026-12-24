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

/* gimpeasyportrait.c — Skin, makeup, hair and clothes in one click, in Easy Mode.
 *
 * exports: gimp_easy_portrait_new()
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpimage-photo-jobs.h — the layers
 *          app/core/gimpimage-faces.h — finds where the lips, the eyes ... are
 *          app/operations/gimpportrait.h — what happens to them
 * rules:   A click has to be enough. Painting is only for what was missed.
 *          Every job is a layer with a mask, so it can be changed at any time.
 *          While a job is open the paintbrush is borrowed: everything about it is
 *          put back in easy_portrait_close().
 *          A new job is one line in the table.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | portrait jobs | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "display-types.h"

#include "operations/gimpportrait.h"

#include "core/gimp.h"
#include "core/gimpbrushgenerated.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-faces.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitemundo.h"
#include "core/gimplayer.h"
#include "core/gimplayermask.h"
#include "core/gimptoolinfo.h"
#include "core/gimptooloptions.h"
#include "core/gimpundostack.h"

#include "gimpdisplayshell-selectionbar.h"
#include "gimpeasyportrait.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define LOAD_DELAY      200   /*  milliseconds  */
#define SELECTION_DELAY 120


typedef struct
{
  const gchar   *title;    /*  only this: a heading                  */
  const gchar   *text;
  const gchar   *icon;
  gint           job;      /*  GimpPortraitJob                       */
  gdouble        opacity;
  gdouble        brush;    /*  in distances of the eyes              */
  const guint32 *colors;
  gint           n_colors;
  const gchar   *how;      /*  to paint over, if it is not in a face */
  gboolean       clothes;
} PortraitJob;

typedef struct
{
  GimpContext       *context;
  GimpImage         *image;

  GtkWidget         *box;
  GtkWidget         *chooser;
  gint               serial;      /*  of the faces in the chooser     */
  GList             *cards;

  GtkWidget         *controls;    /*  moves below the card that is open */
  GtkWidget         *card;
  GtkWidget         *scroll_to;   /*  this card                       */
  GtkWidget         *hint;
  GtkWidget         *colors;
  GtkWidget         *strength;
  GtkAdjustment     *strength_adj;
  GtkWidget         *paint_row;
  GtkWidget         *paint_more;
  GtkWidget         *paint_away;

  const PortraitJob *job;         /*  the open one                    */
  GimpLayer         *layer;       /*  NULL until it is known where    */
  GimpUndo          *added;       /*  the step that added the layer   */
  GeglColor         *color;

  gboolean           painting;
  GimpToolInfo      *old_tool;
  GeglColor         *old_color;
  GimpBrush         *old_brush;
  GValue            *old_values;

  gboolean           updating;
  gboolean           closing;
  guint              load_id;
  guint              selection_id;
} EasyPortrait;


static const guint32 lip_colors[] =
{
  0xb5303c, 0xd64550, 0xd9707a, 0xc97b6f, 0x9c4a4a, 0x7a2436,
  0xe0457b, 0xb03a86, 0x8d5a4c, 0xe8896a, 0x5b1f3a, 0xd98a94
};

static const guint32 blush_colors[] =
{
  0xe8808a, 0xf09a80, 0xd9667a, 0xe0a08a, 0xc85a5a, 0xd980a8
};

static const guint32 hair_colors[] =
{
  0x1e1a1a, 0x3b2a20, 0x6b4630, 0x9c6a3c, 0xd9b070, 0xe8dcc0,
  0x8c2f1c, 0xb8552a, 0xd95f9c, 0x7a4fb5, 0x3a6fc4, 0x9a9a9e
};

static const guint32 clothes_colors[] =
{
  0x22242a, 0x7a7d84, 0xe8e6e0, 0xb3262e, 0xe07a2e, 0xe5c04a,
  0x3f7d4a, 0x2f8f94, 0x2b4f9c, 0x6a4a9c, 0xd96a94, 0x7a5540
};

static const PortraitJob jobs[] =
{
  { N_("Skin") },
  { N_("Smooth skin"), N_("Softer, but the skin still looks real"),
    "gimp-tool-blur", GIMP_PORTRAIT_SMOOTH_SKIN, 0.7, 0.35 },
  { N_("Less redness"), N_("Calms red cheeks and noses"),
    "gimp-tool-color-balance", GIMP_PORTRAIT_REDNESS, 0.7, 0.35 },
  { N_("Less shine"), N_("Like powder on the forehead and the nose"),
    "gimp-tool-exposure", GIMP_PORTRAIT_SHINE, 0.7, 0.35 },
  { N_("Fewer dark circles"), N_("Below the eyes. Looks rested, also after a long night"),
    "gimp-visible", GIMP_PORTRAIT_DARK_CIRCLES, 0.7, 0.18 },

  { N_("Eyes and smile") },
  { N_("Brighter eyes"), N_("Clear and awake"),
    "gimp-visible", GIMP_PORTRAIT_EYES, 0.7, 0.12 },
  { N_("Whiter teeth"), N_("Takes the yellow away"),
    "gimp-tooth", GIMP_PORTRAIT_TEETH, 0.7, 0.10 },

  { N_("Makeup") },
  { N_("Lip color"), N_("Twelve lipsticks, or any other color"),
    "gimp-lips", GIMP_PORTRAIT_LIPS, 0.7, 0.10,
    lip_colors, G_N_ELEMENTS (lip_colors) },
  { N_("Blush"), N_("A little color on the cheeks"),
    "gimp-portrait", GIMP_PORTRAIT_BLUSH, 0.5, 0.35,
    blush_colors, G_N_ELEMENTS (blush_colors) },
  { N_("Smudged mascara"), N_("Takes black traces off the cheeks"),
    "gimp-tool-smudge", GIMP_PORTRAIT_MASCARA, 0.9, 0.15 },
  { N_("Less foundation"), N_("The skin gets its own color and texture back"),
    "gimp-tool-heal", GIMP_PORTRAIT_FOUNDATION, 0.7, 0.35 },

  { N_("Hair and clothes") },
  { N_("Hair color"), N_("Try another one, without regrets"),
    "gimp-hair", GIMP_PORTRAIT_HAIR, 0.9, 0.30,
    hair_colors, G_N_ELEMENTS (hair_colors),
    N_("Paint roughly over the hair, the edges are found for you.") },
  { N_("Color of clothes"), N_("The folds and shadows stay"),
    "gimp-clothes", GIMP_PORTRAIT_HAIR, 1.0, 0.40,
    clothes_colors, G_N_ELEMENTS (clothes_colors),
    N_("Paint roughly over the piece of clothing, the edges are found for you."),
    TRUE },
  { N_("Fewer wrinkles in clothes"), N_("Like after ironing"),
    "gimp-tool-smudge", GIMP_PORTRAIT_WRINKLES, 0.8, 0.40, NULL, 0,
    N_("Paint roughly over the piece of clothing, the edges are found for you.") }
};

/*  what is changed in the options of the paintbrush  */
static const gchar *brush_options[] =
{
  "brush-size", "brush-aspect-ratio", "brush-angle", "brush-spacing",
  "brush-hardness", "brush-force", "brush-lock-to-view", "application-mode",
  "hard", "use-jitter", "expand-use", "dynamics-enabled", "opacity",
  "paint-mode"
};


/*  local function prototypes  */

static void   easy_portrait_close (EasyPortrait *portrait);


/*  private functions  */

static GimpLayer *
find_layer (GimpImage         *image,
            const PortraitJob *job)
{
  if (job->clothes)
    return gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_CLOTHES);

  return gimp_image_find_portrait_layer (image, job->job);
}

static void
easy_portrait_update_cards (EasyPortrait *portrait)
{
  GList *list;

  for (list = portrait->cards; list; list = g_list_next (list))
    {
      const PortraitJob *job   = g_object_get_data (list->data, "job");
      GtkStyleContext   *style = gtk_widget_get_style_context (list->data);

      if (job == portrait->job)
        gtk_style_context_add_class (style, "active");
      else
        gtk_style_context_remove_class (style, "active");

      if (portrait->image && find_layer (portrait->image, job))
        gtk_style_context_add_class (style, "used");
      else
        gtk_style_context_remove_class (style, "used");
    }
}

static GimpToolInfo *
get_brush (EasyPortrait *portrait)
{
  return gimp_get_tool_info (portrait->context->gimp, "gimp-paintbrush-tool");
}

/*  Gives the paintbrush back as it was  */
static void
easy_portrait_stop_painting (EasyPortrait *portrait)
{
  GimpToolInfo *brush = get_brush (portrait);
  gint          i;

  if (! portrait->painting)
    return;

  portrait->painting = FALSE;

  for (i = 0; i < G_N_ELEMENTS (brush_options); i++)
    {
      g_object_set_property (G_OBJECT (brush->tool_options), brush_options[i],
                             &portrait->old_values[i]);
      g_value_unset (&portrait->old_values[i]);
    }
  g_clear_pointer (&portrait->old_values, g_free);

  if (portrait->old_brush)
    gimp_context_set_brush (GIMP_CONTEXT (brush->tool_options),
                            portrait->old_brush);
  g_clear_object (&portrait->old_brush);

  gimp_context_set_foreground (portrait->context, portrait->old_color);
  g_clear_object (&portrait->old_color);

  portrait->updating = TRUE;
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (portrait->paint_more), FALSE);
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (portrait->paint_away), FALSE);
  portrait->updating = FALSE;

  if (portrait->old_tool &&
      gimp_context_get_tool (portrait->context) == brush)
    gimp_context_set_tool (portrait->context, portrait->old_tool);
  g_clear_object (&portrait->old_tool);

  if (portrait->image)
    gimp_easy_select_photo (portrait->image);
}

static void
easy_portrait_paint (EasyPortrait *portrait,
                     gboolean      more)
{
  GimpImage       *image = portrait->image;
  GimpToolInfo    *brush = get_brush (portrait);
  GimpToolOptions *options;
  GeglColor       *color;
  GList           *layers;
  gdouble          unit;

  if (! portrait->layer || ! brush)
    return;

  options = brush->tool_options;

  if (! portrait->painting)
    {
      GimpToolInfo *tool = gimp_context_get_tool (portrait->context);
      GimpData     *soft;
      gint          i;

      portrait->old_values = g_new0 (GValue, G_N_ELEMENTS (brush_options));

      for (i = 0; i < G_N_ELEMENTS (brush_options); i++)
        {
          GParamSpec *pspec;

          pspec = g_object_class_find_property (G_OBJECT_GET_CLASS (options),
                                                brush_options[i]);
          g_value_init (&portrait->old_values[i], pspec->value_type);
          g_object_get_property (G_OBJECT (options), brush_options[i],
                                 &portrait->old_values[i]);
        }

      g_set_object (&portrait->old_brush,
                    gimp_context_get_brush (GIMP_CONTEXT (options)));
      portrait->old_color = gegl_color_duplicate (gimp_context_get_foreground (portrait->context));
      if (tool != brush)
        g_set_object (&portrait->old_tool, tool);

      portrait->painting = TRUE;

      gimp_context_set_tool (portrait->context, brush);

      soft = gimp_brush_generated_new ("Easy Mode", GIMP_BRUSH_GENERATED_CIRCLE,
                                       25.0, 2, 0.5, 1.0, 0.0);
      gimp_context_set_brush (GIMP_CONTEXT (options), GIMP_BRUSH (soft));
      g_object_unref (soft);

      if (gimp_image_get_n_faces (image) > 0)
        unit = gimp_image_get_face_size (image,
                                         MAX (0, gimp_easy_get_face (image)));
      else
        unit = MIN (gimp_image_get_width  (image),
                    gimp_image_get_height (image)) / 5.0;

      g_object_set (options,
                    "brush-size",         CLAMP (unit * portrait->job->brush, 4.0, 2000.0),
                    "brush-aspect-ratio", 0.0,
                    "brush-angle",        0.0,
                    "brush-spacing",      0.1,
                    "brush-hardness",     0.5,
                    "brush-force",        0.5,
                    "brush-lock-to-view", FALSE,
                    "application-mode",   GIMP_PAINT_CONSTANT,
                    "hard",               FALSE,
                    "use-jitter",         FALSE,
                    "expand-use",         FALSE,
                    "dynamics-enabled",   FALSE,
                    "opacity",            1.0,
                    "paint-mode",         GIMP_LAYER_MODE_NORMAL,
                    NULL);
    }

  layers = g_list_prepend (NULL, portrait->layer);
  gimp_image_set_selected_layers (image, layers);
  g_list_free (layers);
  gimp_layer_set_edit_mask (portrait->layer, TRUE);

  color = gegl_color_new (more ? "white" : "black");
  gimp_context_set_foreground (portrait->context, color);
  g_object_unref (color);

  portrait->updating = TRUE;
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (portrait->paint_more), more);
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (portrait->paint_away), ! more);
  portrait->updating = FALSE;
}

static void
easy_portrait_paint_toggled (GtkToggleButton *button,
                             EasyPortrait    *portrait)
{
  if (portrait->updating)
    return;

  if (gtk_toggle_button_get_active (button))
    easy_portrait_paint (portrait, GTK_WIDGET (button) == portrait->paint_more);
  else
    easy_portrait_stop_painting (portrait);
}

static void
easy_portrait_set_hint (EasyPortrait *portrait,
                        const gchar  *text)
{
  gtk_label_set_text (GTK_LABEL (portrait->hint), text);
  gtk_widget_set_visible (portrait->hint, text != NULL);
}

static void
easy_portrait_sync_controls (EasyPortrait *portrait)
{
  gboolean ready = (portrait->layer != NULL);

  portrait->updating = TRUE;

  if (ready)
    gtk_adjustment_set_value (portrait->strength_adj,
                              gimp_layer_get_opacity (portrait->layer));

  portrait->updating = FALSE;

  /*  more controls than before  */
  if (ready && ! gtk_widget_get_visible (portrait->strength))
    portrait->scroll_to = portrait->card;

  gtk_widget_set_visible (portrait->strength,  ready);
  gtk_widget_set_visible (portrait->paint_row, ready);
}

/*  Adds the layer of the open job. Its area comes from the faces, or from the
 *  selection. Returns FALSE if it is still empty.
 */
static gboolean
easy_portrait_add_layer (EasyPortrait *portrait)
{
  const PortraitJob *job     = portrait->job;
  GimpImage         *image   = portrait->image;
  gint               width   = gimp_image_get_width  (image);
  gint               height  = gimp_image_get_height (image);
  gboolean           painted = TRUE;
  gint               face    = 0;
  gint               radius;
  gint               n_faces = 0;

  if (! job->how)
    n_faces = gimp_image_get_n_faces (image);

  if (n_faces)
    {
      face   = gimp_easy_get_face (image);
      radius = RINT (0.06 * gimp_image_get_face_size (image, MAX (0, face)));
    }
  else
    {
      radius = MIN (width, height) / 90;
    }

  /*  the neck shows the color without it. The layer has only one, so with
   *  several people everyone keeps their own, only paler
   */
  if (job->job == GIMP_PORTRAIT_FOUNDATION)
    {
      g_clear_object (&portrait->color);
      if (n_faces == 1 || face != GIMP_ALL_FACES)
        portrait->color = n_faces ? gimp_image_get_neck_color (image, face) : NULL;
      if (! portrait->color)
        portrait->color = gegl_color_new ("black");
    }

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               gettext (job->title));

  portrait->layer = gimp_image_add_portrait_layer (image, gettext (job->title),
                                                   job->icon, job->job,
                                                   CLAMP (radius, 2, 80),
                                                   portrait->color,
                                                   job->opacity);
  if (job->clothes)
    gimp_layer_set_photo_job (portrait->layer, GIMP_PHOTO_JOB_CLOTHES);

  if (! job->how)
    painted = n_faces && gimp_image_paint_face_mask (image, portrait->layer,
                                                     face, job->job);

  gimp_image_undo_group_end (image);

  g_object_ref (portrait->layer);
  g_set_object (&portrait->added,
                gimp_undo_stack_peek (gimp_image_get_undo_stack (image)));

  /*  the other tools go on with the photo  */
  gimp_easy_select_photo (image);
  gimp_image_flush (image);

  return painted;
}

static void
easy_portrait_color_chosen (GeglColor *color,
                            gpointer   data)
{
  EasyPortrait *portrait = data;

  if (! portrait->job)
    return;

  g_set_object (&portrait->color, color);

  if (portrait->layer)
    {
      gimp_portrait_layer_set_color (portrait->layer, color);
      gimp_image_flush (portrait->image);
    }
}

static void
easy_portrait_strength_changed (GtkAdjustment *adjustment,
                                EasyPortrait  *portrait)
{
  GimpUndo *undo;

  if (portrait->updating || ! portrait->layer)
    return;

  /*  one step for the whole way of the slider  */
  undo = gimp_image_undo_can_compress (portrait->image, GIMP_TYPE_ITEM_UNDO,
                                       GIMP_UNDO_LAYER_OPACITY);

  gimp_layer_set_opacity (portrait->layer, gtk_adjustment_get_value (adjustment),
                          ! undo ||
                          GIMP_ITEM_UNDO (undo)->item != GIMP_ITEM (portrait->layer));
  gimp_image_flush (portrait->image);
}

static void
easy_portrait_choose_area_tool (EasyPortrait *portrait)
{
  GimpToolInfo *tool = gimp_get_tool_info (portrait->context->gimp,
                                           "gimp-paint-select-tool");

  if (tool)
    {
      if (gimp_context_get_tool (portrait->context) != tool)
        g_set_object (&portrait->old_tool,
                      gimp_context_get_tool (portrait->context));
      gimp_context_set_tool (portrait->context, tool);
    }
}

static gboolean
easy_portrait_selection_timeout (gpointer data)
{
  EasyPortrait *portrait = data;
  GimpImage    *image    = portrait->image;

  portrait->selection_id = 0;

  if (! image || ! portrait->job || ! portrait->job->how ||
      gimp_channel_is_empty (gimp_image_get_mask (image)))
    return G_SOURCE_REMOVE;

  if (portrait->layer)
    gimp_portrait_layer_set_area (portrait->layer, FALSE);
  else
    easy_portrait_add_layer (portrait);

  easy_portrait_sync_controls (portrait);
  easy_portrait_update_cards (portrait);

  return G_SOURCE_REMOVE;
}

static void
easy_portrait_mask_changed (GimpImage    *image,
                            EasyPortrait *portrait)
{
  if (portrait->closing || ! portrait->job || ! portrait->job->how ||
      portrait->painting)
    return;

  g_clear_handle_id (&portrait->selection_id, g_source_remove);
  portrait->selection_id = g_timeout_add (SELECTION_DELAY,
                                          easy_portrait_selection_timeout,
                                          portrait);
}

/*  The controls have to be seen, also at the bottom of the panel  */
static void
easy_portrait_controls_allocated (GtkWidget     *controls,
                                  GtkAllocation *allocation,
                                  EasyPortrait  *portrait)
{
  if (portrait->scroll_to)
    {
      GtkWidget     *viewport;
      GtkAdjustment *adjustment;
      gint           top, bottom;

      viewport = gtk_widget_get_ancestor (controls, GTK_TYPE_VIEWPORT);

      if (! viewport ||
          ! gtk_widget_translate_coordinates (portrait->scroll_to,
                                              gtk_bin_get_child (GTK_BIN (viewport)),
                                              0, 0, NULL, &top) ||
          ! gtk_widget_translate_coordinates (controls,
                                              gtk_bin_get_child (GTK_BIN (viewport)),
                                              0, allocation->height, NULL, &bottom))
        return;

      adjustment = gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (viewport));
      gtk_adjustment_clamp_page (adjustment, top, bottom);
      portrait->scroll_to = NULL;
    }
}

/*  Shows the controls below the card  */
static void
easy_portrait_show_controls (EasyPortrait *portrait,
                             GtkWidget    *card)
{
  const PortraitJob *job    = portrait->job;
  gint               index;

  g_clear_pointer (&portrait->colors, gtk_widget_destroy);

  if (job->colors)
    {
      portrait->colors = gimp_easy_colors_new (job->colors, job->n_colors, NULL,
                                               easy_portrait_color_chosen,
                                               portrait);
      gtk_box_pack_start (GTK_BOX (portrait->controls), portrait->colors,
                          FALSE, FALSE, 0);
      gtk_box_reorder_child (GTK_BOX (portrait->controls), portrait->colors, 1);
    }

  gtk_box_reorder_child (GTK_BOX (portrait->box), portrait->controls, -1);
  gtk_container_child_get (GTK_CONTAINER (portrait->box), card,
                           "position", &index,
                           NULL);
  gtk_box_reorder_child (GTK_BOX (portrait->box), portrait->controls, index + 1);
  portrait->card = portrait->scroll_to = card;
  gtk_widget_show (portrait->controls);
}

static void
easy_portrait_open (EasyPortrait      *portrait,
                    const PortraitJob *job,
                    GtkWidget         *card)
{
  GimpImage *image = portrait->image;
  GimpLayer *layer = find_layer (image, job);

  portrait->job = job;
  g_clear_object (&portrait->color);
  if (job->colors)
    portrait->color = gimp_easy_color_new (job->colors[0]);

  easy_portrait_show_controls (portrait, card);
  easy_portrait_set_hint (portrait, NULL);

  if (layer)
    {
      portrait->layer = g_object_ref (layer);

      if (job->how)
        {
          GimpLayerMask *mask = gimp_layer_get_mask (layer);

          gimp_selection_bar_set_quiet (image, TRUE);

          /*  what is painted now is added to what there was  */
          if (mask && gimp_channel_is_empty (gimp_image_get_mask (image)))
            {
              gimp_channel_select_channel (gimp_image_get_mask (image),
                                           gettext (job->title),
                                           GIMP_CHANNEL (mask), 0, 0,
                                           GIMP_CHANNEL_OP_REPLACE,
                                           FALSE, 0.0, 0.0);
              g_clear_handle_id (&portrait->selection_id, g_source_remove);
            }

          easy_portrait_set_hint (portrait, gettext (job->how));
          easy_portrait_choose_area_tool (portrait);
        }
    }
  else if (job->how)
    {
      gimp_selection_bar_set_quiet (image, TRUE);

      if (gimp_channel_is_empty (gimp_image_get_mask (image)))
        easy_portrait_set_hint (portrait, gettext (job->how));
      else
        easy_portrait_add_layer (portrait);

      easy_portrait_choose_area_tool (portrait);
    }
  else if (! easy_portrait_add_layer (portrait))
    {
      easy_portrait_set_hint (portrait,
                              gimp_image_get_n_faces (image) ?
                              _("This was not found in the face. Paint over the "
                                "place, it does not have to be exact.") :
                              _("No face was found. Paint over the place, it "
                                "does not have to be exact."));
      easy_portrait_paint (portrait, TRUE);
    }

  easy_portrait_sync_controls (portrait);
  easy_portrait_update_cards (portrait);
}

static void
easy_portrait_close (EasyPortrait *portrait)
{
  const PortraitJob *job = portrait->job;

  if (! job || portrait->closing)
    return;

  portrait->closing = TRUE;

  g_clear_handle_id (&portrait->selection_id, g_source_remove);
  easy_portrait_stop_painting (portrait);

  if (portrait->image)
    {
      GimpChannel   *selection = gimp_image_get_mask (portrait->image);
      GimpLayerMask *mask      = NULL;

      if (portrait->layer && gimp_item_is_attached (GIMP_ITEM (portrait->layer)))
        mask = gimp_layer_get_mask (portrait->layer);

      /*  nothing was painted, so nothing stays  */
      if (mask && gimp_channel_is_empty (GIMP_CHANNEL (mask)))
        {
          if (portrait->added &&
              portrait->added == gimp_undo_stack_peek (gimp_image_get_undo_stack (portrait->image)))
            gimp_image_undo (portrait->image);
          else
            gimp_image_remove_layer (portrait->image, portrait->layer, TRUE, NULL);
        }

      if (job->how && ! gimp_channel_is_empty (selection))
        gimp_channel_clear (selection, NULL, TRUE);

      gimp_selection_bar_set_quiet (portrait->image, FALSE);
      gimp_image_flush (portrait->image);
    }

  /*  painting has put it back already  */
  if (portrait->old_tool)
    {
      GimpToolInfo *tool = gimp_context_get_tool (portrait->context);

      if (tool && ! g_strcmp0 (gimp_object_get_name (tool), "gimp-paint-select-tool"))
        gimp_context_set_tool (portrait->context, portrait->old_tool);
      g_clear_object (&portrait->old_tool);
    }

  portrait->job = NULL;
  g_clear_object (&portrait->layer);
  g_clear_object (&portrait->added);
  gtk_widget_hide (portrait->controls);

  portrait->closing = FALSE;

  easy_portrait_update_cards (portrait);
}

static void
easy_portrait_card_clicked (GtkWidget    *card,
                            EasyPortrait *portrait)
{
  const PortraitJob *job = g_object_get_data (G_OBJECT (card), "job");
  gboolean           same = (job == portrait->job);

  easy_portrait_close (portrait);

  if (! same && portrait->image)
    easy_portrait_open (portrait, job, card);
}

static void
easy_portrait_done (GtkWidget    *button,
                    EasyPortrait *portrait)
{
  easy_portrait_close (portrait);
}

static void
easy_portrait_remove (GtkWidget    *button,
                      EasyPortrait *portrait)
{
  GimpImage *image = portrait->image;
  GimpLayer *layer = portrait->layer;

  if (layer)
    g_object_ref (layer);

  easy_portrait_close (portrait);

  if (layer)
    {
      if (image && gimp_item_is_attached (GIMP_ITEM (layer)))
        {
          gimp_image_remove_layer (image, layer, TRUE, NULL);
          gimp_easy_select_photo (image);
          gimp_image_flush (image);
        }
      g_object_unref (layer);
    }

  easy_portrait_update_cards (portrait);
}

static void
easy_portrait_face_chosen (gpointer data)
{
  EasyPortrait *portrait = data;

  /*  also for this person  */
  if (portrait->job && ! portrait->job->how && portrait->layer)
    {
      gimp_image_undo_group_start (portrait->image, GIMP_UNDO_GROUP_MISC,
                                   gettext (portrait->job->title));
      gimp_image_paint_face_mask (portrait->image, portrait->layer,
                                  gimp_easy_get_face (portrait->image),
                                  portrait->job->job);
      if (portrait->job->job == GIMP_PORTRAIT_FOUNDATION)
        {
          GeglColor *own = gegl_color_new ("black");

          gimp_portrait_layer_set_color (portrait->layer, own);
          g_object_unref (own);
        }
      gimp_image_undo_group_end (portrait->image);
      gimp_image_flush (portrait->image);
    }
}

static gboolean
easy_portrait_load (gpointer data)
{
  EasyPortrait *portrait = data;
  gint          serial;

  portrait->load_id = 0;

  if (portrait->image)
    {
      serial = gimp_image_get_faces_serial (portrait->image);

      if (serial != portrait->serial)
        {
          portrait->serial = serial;
          gimp_easy_face_chooser_update (portrait->chooser, portrait->image);
        }

      easy_portrait_update_cards (portrait);
    }

  return G_SOURCE_REMOVE;
}

static void
easy_portrait_undo_event (GimpImage     *image,
                          GimpUndoEvent  event,
                          GimpUndo      *undo,
                          EasyPortrait  *portrait)
{
  if (event != GIMP_UNDO_EVENT_UNDO && event != GIMP_UNDO_EVENT_REDO)
    return;

  if (portrait->closing)
    return;

  /*  the job itself was taken back  */
  if (portrait->layer && ! gimp_item_is_attached (GIMP_ITEM (portrait->layer)))
    easy_portrait_close (portrait);
  else if (portrait->job)
    easy_portrait_sync_controls (portrait);

  easy_portrait_update_cards (portrait);
}

static void
easy_portrait_set_image (EasyPortrait *portrait,
                         GimpImage    *image)
{
  if (image == portrait->image)
    return;

  easy_portrait_close (portrait);
  g_clear_handle_id (&portrait->load_id, g_source_remove);

  if (portrait->image)
    {
      g_signal_handlers_disconnect_by_data (portrait->image, portrait);
      g_clear_weak_pointer (&portrait->image);
    }

  portrait->serial = -1;
  gimp_easy_face_chooser_update (portrait->chooser, NULL);

  if (image)
    {
      g_set_weak_pointer (&portrait->image, image);
      g_signal_connect (image, "undo-event",
                        G_CALLBACK (easy_portrait_undo_event),
                        portrait);
      g_signal_connect_after (image, "mask-changed",
                              G_CALLBACK (easy_portrait_mask_changed),
                              portrait);
      portrait->load_id = g_timeout_add (LOAD_DELAY, easy_portrait_load, portrait);
    }

  easy_portrait_update_cards (portrait);
}

static void
easy_portrait_image_changed (GimpContext  *context,
                             GimpImage    *image,
                             EasyPortrait *portrait)
{
  easy_portrait_set_image (portrait,
                           gtk_widget_get_mapped (portrait->box) ? image : NULL);
}

static void
easy_portrait_tool_changed (GimpContext  *context,
                            GimpToolInfo *tool,
                            EasyPortrait *portrait)
{
  if (portrait->painting && tool != get_brush (portrait))
    {
      /*  keep the tool that was chosen now  */
      g_clear_object (&portrait->old_tool);
      easy_portrait_stop_painting (portrait);
    }
}

static void
easy_portrait_map (GtkWidget    *box,
                   EasyPortrait *portrait)
{
  easy_portrait_set_image (portrait, gimp_context_get_image (portrait->context));
}

static void
easy_portrait_unmap (GtkWidget    *box,
                     EasyPortrait *portrait)
{
  easy_portrait_set_image (portrait, NULL);
}

static void
easy_portrait_destroy (GtkWidget    *box,
                       EasyPortrait *portrait)
{
  if (portrait->context)
    {
      g_signal_handlers_disconnect_by_data (portrait->context, portrait);
      easy_portrait_set_image (portrait, NULL);
      g_clear_object (&portrait->context);
    }
}

static void
easy_portrait_free (EasyPortrait *portrait)
{
  g_clear_handle_id (&portrait->load_id, g_source_remove);
  g_clear_handle_id (&portrait->selection_id, g_source_remove);
  g_clear_object (&portrait->color);
  g_list_free (portrait->cards);
  g_free (portrait);
}


/*  public functions  */

GtkWidget *
gimp_easy_portrait_new (GimpContext *context)
{
  EasyPortrait *portrait;
  GtkWidget    *hbox;
  GtkWidget    *button;
  gint          i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  portrait = g_new0 (EasyPortrait, 1);

  portrait->context = g_object_ref (context);
  portrait->serial  = -1;
  portrait->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  g_object_set_data_full (G_OBJECT (portrait->box), "gimp-easy-portrait",
                          portrait, (GDestroyNotify) easy_portrait_free);

  portrait->chooser =
    gimp_easy_face_chooser_new (G_CALLBACK (easy_portrait_face_chosen), portrait);
  gtk_box_pack_start (GTK_BOX (portrait->box), portrait->chooser, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (jobs); i++)
    {
      GtkWidget *widget;

      if (! jobs[i].text)
        {
          widget = gimp_easy_label_new (gettext (jobs[i].title), "heading");
        }
      else
        {
          widget = gimp_easy_card_new (jobs[i].icon, gettext (jobs[i].title),
                                       gettext (jobs[i].text), NULL);
          g_object_set_data (G_OBJECT (widget), "job", (gpointer) &jobs[i]);
          g_signal_connect (widget, "clicked",
                            G_CALLBACK (easy_portrait_card_clicked),
                            portrait);
          portrait->cards = g_list_prepend (portrait->cards, widget);
        }

      gtk_box_pack_start (GTK_BOX (portrait->box), widget, FALSE, FALSE, 0);
    }

  portrait->controls = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_style_context_add_class (gtk_widget_get_style_context (portrait->controls),
                               "controls");
  gtk_box_pack_start (GTK_BOX (portrait->box), portrait->controls,
                      FALSE, FALSE, 0);

  g_signal_connect_after (portrait->controls, "size-allocate",
                          G_CALLBACK (easy_portrait_controls_allocated),
                          portrait);

  portrait->hint = gimp_easy_label_new (NULL, NULL);
  gtk_box_pack_start (GTK_BOX (portrait->controls), portrait->hint,
                      FALSE, FALSE, 0);

  portrait->strength = gimp_easy_slider_new (_("How much"), 0.0, 1.0,
                                             &portrait->strength_adj);
  gtk_box_pack_start (GTK_BOX (portrait->controls), portrait->strength,
                      FALSE, FALSE, 0);
  g_signal_connect (portrait->strength_adj, "value-changed",
                    G_CALLBACK (easy_portrait_strength_changed),
                    portrait);

  portrait->paint_row = hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (hbox), "buttons");
  gtk_box_pack_start (GTK_BOX (portrait->controls), hbox, FALSE, FALSE, 0);

  portrait->paint_more = button = gtk_toggle_button_new_with_label (_("Paint more"));
  gtk_widget_set_tooltip_text (button, _("Paint where something was missed"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "toggled",
                    G_CALLBACK (easy_portrait_paint_toggled),
                    portrait);

  portrait->paint_away = button = gtk_toggle_button_new_with_label (_("Rub away"));
  gtk_widget_set_tooltip_text (button, _("Paint where nothing should change"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "toggled",
                    G_CALLBACK (easy_portrait_paint_toggled),
                    portrait);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (hbox), "buttons");
  gtk_box_pack_start (GTK_BOX (portrait->controls), hbox, FALSE, FALSE, 0);

  button = gtk_button_new_with_label (_("Take it away"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (easy_portrait_remove),
                    portrait);

  button = gtk_button_new_with_label (_("Done"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (easy_portrait_done),
                    portrait);

  gtk_widget_show_all (portrait->box);
  gtk_widget_hide (portrait->controls);
  gtk_widget_set_no_show_all (portrait->controls, TRUE);

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_portrait_image_changed),
                    portrait);
  g_signal_connect_after (context, "tool-changed",
                          G_CALLBACK (easy_portrait_tool_changed),
                          portrait);
  g_signal_connect_after (portrait->box, "map",
                          G_CALLBACK (easy_portrait_map),
                          portrait);
  g_signal_connect (portrait->box, "unmap",
                    G_CALLBACK (easy_portrait_unmap),
                    portrait);
  g_signal_connect (portrait->box, "destroy",
                    G_CALLBACK (easy_portrait_destroy),
                    portrait);

  return portrait->box;
}
