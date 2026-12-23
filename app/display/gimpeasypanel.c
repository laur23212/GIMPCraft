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

/* gimpeasypanel.c — The panel and the file bar of Easy Mode.
 *
 * exports: gimp_easy_panel_new(), gimp_easy_file_bar_new()
 * used_by: app/display/gimpimagewindow.c
 * related: app/display/gimptooloptionsbar.c (shows fewer options in Easy Mode)
 * rules:   This is only another way to reach the same tools and actions, on the
 *          same image and with the same undo. Never keep a state of its own.
 *          Every text says what the user gets, in words that need no knowledge
 *          of graphics programs. A new job is one line in the tables below.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | easy mode | created
 */

#include "config.h"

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
#include "core/gimpimage-undo.h"
#include "core/gimptoolinfo.h"
#include "core/gimptooloptions.h"
#include "core/gimpundostack.h"

#include "menus/menus.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpcontainerview.h"
#include "widgets/gimpitemtreeview.h"
#include "widgets/gimplayertreeview.h"
#include "widgets/gimppropwidgets.h"
#include "widgets/gimptooldemo.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimpeasypanel.h"

#include "gimp-intl.h"


#define PANEL_WIDTH  272
#define LAYER_SIZE   48


typedef enum
{
  JOB_END,
  JOB_HEADING,            /*  only the title                                  */
  JOB_TOOL,               /*  "name" is a tool, "option" is set to "value"    */
  JOB_TEXT,               /*  the text tool, "value" is 1/1000 of the height  */
  JOB_ACTION,             /*  "name" is an action                             */
  JOB_REMOVE_BACKGROUND,
  JOB_COLORS,             /*  a choice of colors                              */
  JOB_LAYERS              /*  the list of layers                              */
} JobType;

typedef struct
{
  JobType      type;
  const gchar *name;
  const gchar *icon;
  const gchar *title;
  const gchar *text;    /*  what it is good for                         */
  const gchar *how;     /*  what to do now, shown while a tool is used  */
  const gchar *option;
  gint         value;
} Job;

typedef struct
{
  const gchar *name;
  const gchar *icon;
  const gchar *title;
  const gchar *text;
  const Job   *jobs;
} Page;

typedef struct
{
  Gimp        *gimp;
  GimpContext *context;

  GtkWidget   *box;
  GtkWidget   *stack;
  GList       *tabs;          /*  the buttons of the pages       */
  GList       *cards;         /*  the buttons of the tools       */
  GtkWidget   *second;        /*  the card for a second picture  */
  const Job   *current;       /*  the last one that was clicked  */

  GimpImage   *cut_out;       /*  waits for its subject          */
  guint        cut_out_id;
} EasyPanel;


static const Job start_jobs[] =
{
  { JOB_ACTION, "file-open", GIMP_ICON_DOCUMENT_OPEN,
    N_("Open a photo"), N_("Choose a picture from your computer") },
  { JOB_ACTION, "image-new", GIMP_ICON_DOCUMENT_NEW,
    N_("Start with an empty page"), N_("For a drawing, a card or a poster") },
  { JOB_ACTION, "edit-paste-as-new-image", GIMP_ICON_EDIT_PASTE,
    N_("Use a copied picture"), N_("Opens what you copied somewhere else") },
  { JOB_ACTION, "file-open-as-layers", GIMP_ICON_LIST_ADD,
    N_("Add a second picture"), N_("Puts it on top of the one that is open") },
  { JOB_HEADING, NULL, NULL, N_("When you are done") },
  { JOB_ACTION, "file-export-as", GIMP_ICON_IMAGE,
    N_("Save as a photo"),
    N_("JPG or PNG, to share, print or upload") },
  { JOB_ACTION, "file-save", GIMP_ICON_DOCUMENT_SAVE,
    N_("Save to continue later"),
    N_("Keeps the layers and texts, so that you can change them again") },
  { JOB_END }
};

static const Job adjust_jobs[] =
{
  { JOB_ACTION, "drawable-levels-stretch", "gimp-tool-levels",
    N_("Improve automatically"), N_("One click for better light and colors") },
  { JOB_ACTION, "filters-brightness-contrast", "gimp-tool-brightness-contrast",
    N_("Brightness and contrast"), N_("Lighter, darker, softer or stronger") },
  { JOB_ACTION, "filters-shadows-highlights", "gimp-tool-shadows-highlights",
    N_("Rescue dark or bright areas"),
    N_("Shows what is hidden in shadows or in a bright sky") },
  { JOB_ACTION, "filters-saturation", "gimp-tool-hue-saturation",
    N_("Stronger or softer colors"), N_("From gray to very colorful") },
  { JOB_ACTION, "filters-color-temperature", "gimp-tool-color-temperature",
    N_("Warmer or cooler"), N_("More golden, or more blue") },
  { JOB_ACTION, "filters-desaturate", "gimp-tool-desaturate",
    N_("Black and white"), N_("Takes the colors away") },
  { JOB_ACTION, "filters-unsharp-mask", "gimp-tool-exposure",
    N_("Make it sharper"), N_("Clearer edges for a soft photo") },
  { JOB_ACTION, "filters-noise-reduction", "gimp-tool-blur",
    N_("Remove grain"), N_("Smooths the dots of photos taken in the dark") },
  { JOB_END }
};

static const Job size_jobs[] =
{
  { JOB_TOOL, "gimp-crop-tool", "gimp-tool-crop",
    N_("Crop"), N_("Cut away the edges"),
    N_("Drag the edges of the frame, then press Enter. Drag outside of the "
       "frame to straighten the picture.") },
  { JOB_ACTION, "image-rotate-270", "object-rotate-left",
    N_("Turn left"), N_("The whole picture, by a quarter") },
  { JOB_ACTION, "image-rotate-90", "object-rotate-right",
    N_("Turn right"), N_("The whole picture, by a quarter") },
  { JOB_ACTION, "image-flip-horizontal", "object-flip-horizontal",
    N_("Mirror"), N_("Swaps left and right") },
  { JOB_ACTION, "image-scale", "gimp-scale",
    N_("Change the picture size"),
    N_("Smaller for the web or for an e-mail") },
  { JOB_ACTION, "image-resize", "gimp-resize",
    N_("Add space around it"), N_("A larger page, the picture stays as it is") },
  { JOB_HEADING, NULL, NULL, N_("Only one part of it") },
  { JOB_TOOL, "gimp-move-tool", "gimp-tool-move",
    N_("Move"), N_("A text or a picture on top of another"),
    N_("Drag the thing you want to move.") },
  { JOB_TOOL, "gimp-unified-transform-tool", "gimp-tool-unified-transform",
    N_("Resize or turn"), N_("A text or a picture on top of another"),
    N_("Drag a corner to resize, drag outside to turn. Enter finishes.") },
  { JOB_END }
};

static const Job cut_out_jobs[] =
{
  { JOB_REMOVE_BACKGROUND, "select-subject", "gimp-tool-foreground-select",
    N_("Remove the background"),
    N_("One click: finds the main subject and hides everything else") },
  { JOB_HEADING, NULL, NULL, N_("Or first choose something") },
  { JOB_TOOL, "gimp-object-select-tool", "gimp-tool-object-select",
    N_("Click on a thing"), N_("A person, a car, a flower"),
    N_("Point at something. When it turns blue, click. Hold Shift to add more, "
       "Ctrl to take something away.") },
  { JOB_TOOL, "gimp-paint-select-tool", "gimp-tool-paint-select",
    N_("Paint over it"), N_("The edges are found for you"),
    N_("Paint roughly over what you want. Paint again to add more.") },
  { JOB_TOOL, "gimp-rect-select-tool", "gimp-tool-rect-select",
    N_("Draw a box"), N_("A simple rectangle"),
    N_("Drag from one corner to the other.") },
  { JOB_HEADING, NULL, NULL, N_("Then decide what happens to it") },
  { JOB_ACTION, "layers-mask-from-selection", "gimp-layer-mask",
    N_("Keep only this"), N_("Hides everything else") },
  { JOB_ACTION, "layers-via-copy", "gimp-duplicate",
    N_("Copy it"), N_("Puts a copy on top that you can move") },
  { JOB_ACTION, "layers-adjustment-hue-saturation", "gimp-tool-hue-saturation",
    N_("Change its color"), N_("The photo itself stays unchanged") },
  { JOB_ACTION, "select-invert", "gimp-invert",
    N_("Choose the rest instead"), N_("Swaps inside and outside") },
  { JOB_ACTION, "select-none", "gimp-selection-none",
    N_("Choose nothing"), N_("To work on the whole picture again") },
  { JOB_END }
};

static const Job retouch_jobs[] =
{
  { JOB_TOOL, "gimp-remove-tool", "gimp-tool-remove",
    N_("Remove something"), N_("People, wires, litter"),
    N_("Paint over it completely, then let go.") },
  { JOB_TOOL, "gimp-spot-heal-tool", "gimp-tool-heal",
    N_("Fix small spots"), N_("Pimples, dust and scratches"),
    N_("Click on a spot. The circle should be a little larger than it.") },
  { JOB_TOOL, "gimp-clone-tool", "gimp-tool-clone",
    N_("Copy from another place"), N_("Paints with a part of the picture"),
    N_("Hold Ctrl and click on the good place, then paint over the bad one.") },
  { JOB_TOOL, "gimp-red-eye-tool", "gimp-tool-red-eye",
    N_("Remove red eyes"), N_("From photos with flash"),
    N_("Click on every red eye.") },
  { JOB_TOOL, "gimp-dodge-burn-tool", "gimp-tool-dodge",
    N_("Make a place lighter"), N_("Faces in the shadow, teeth, eyes"),
    N_("Paint over it. More often is lighter."),
    "type", GIMP_DODGE_BURN_TYPE_DODGE },
  { JOB_TOOL, "gimp-dodge-burn-tool", "gimp-tool-exposure",
    N_("Make a place darker"), N_("Bright skies and reflections"),
    N_("Paint over it. More often is darker."),
    "type", GIMP_DODGE_BURN_TYPE_BURN },
  { JOB_TOOL, "gimp-convolve-tool", "gimp-tool-blur",
    N_("Blur a place"), N_("Hides details, or calms the background"),
    N_("Paint over it. More often is stronger."),
    "type", GIMP_CONVOLVE_BLUR },
  { JOB_TOOL, "gimp-eraser-tool", "gimp-tool-eraser",
    N_("Erase"), N_("Rubs parts away"),
    N_("Paint over what should go.") },
  { JOB_END }
};

static const Job draw_jobs[] =
{
  { JOB_COLORS },
  { JOB_TOOL, "gimp-paintbrush-tool", "gimp-tool-paintbrush",
    N_("Brush"), N_("Soft lines"),
    N_("Drag to paint. Hold Shift for a straight line.") },
  { JOB_TOOL, "gimp-pencil-tool", "gimp-tool-pencil",
    N_("Pencil"), N_("Hard lines"),
    N_("Drag to draw. Hold Shift for a straight line.") },
  { JOB_TOOL, "gimp-bucket-fill-tool", "gimp-tool-bucket-fill",
    N_("Fill an area"), N_("With the chosen color"),
    N_("Click into the area.") },
  { JOB_TOOL, "gimp-gradient-tool", "gimp-tool-gradient",
    N_("Blend of colors"), N_("From one color to another"),
    N_("Drag in the direction of the blend, then press Enter.") },
  { JOB_TOOL, "gimp-color-picker-tool", "gimp-tool-color-picker",
    N_("Take a color from the picture"), N_("To paint with the same one"),
    N_("Click on the color you like.") },
  { JOB_TOOL, "gimp-eraser-tool", "gimp-tool-eraser",
    N_("Erase"), N_("Rubs parts away"),
    N_("Paint over what should go.") },
  { JOB_END }
};

static const Job text_jobs[] =
{
  { JOB_TEXT, "gimp-text-tool", "gimp-tool-text",
    N_("Add a title"), N_("Large text"),
    N_("Click where it should start, and type."), NULL, 110 },
  { JOB_TEXT, "gimp-text-tool", "gimp-tool-text",
    N_("Add a subtitle"), N_("Medium text"),
    N_("Click where it should start, and type."), NULL, 60 },
  { JOB_TEXT, "gimp-text-tool", "gimp-tool-text",
    N_("Add small text"), N_("For a date, a name or a few lines"),
    N_("Click where it should start, and type."), NULL, 32 },
  { JOB_HEADING, NULL, NULL, N_("Color") },
  { JOB_COLORS },
  { JOB_HEADING, NULL, NULL, N_("More") },
  { JOB_TOOL, "gimp-shape-tool", "gimp-tool-shape",
    N_("Shapes"), N_("Boxes, circles and lines"),
    N_("Drag to draw the shape.") },
  { JOB_TOOL, "gimp-move-tool", "gimp-tool-move",
    N_("Move"), N_("A text or a shape"),
    N_("Drag the thing you want to move.") },
  { JOB_ACTION, "filters-dropshadow", "gimp-layer",
    N_("Add a shadow"), N_("Makes a text easier to read") },
  { JOB_END }
};

static const Job effect_jobs[] =
{
  { JOB_ACTION, "filters-gaussian-blur", "gimp-tool-blur",
    N_("Blur"), N_("Everything, or only what you have chosen") },
  { JOB_ACTION, "filters-vignette", "gimp-shape-circle",
    N_("Dark corners"), N_("Leads the eye to the middle") },
  { JOB_ACTION, "filters-sepia", "gimp-tool-colorize",
    N_("Old photo"), N_("Brown, like a hundred years ago") },
  { JOB_ACTION, "filters-softglow", "gimp-tool-dodge",
    N_("Soft glow"), N_("Dreamy light") },
  { JOB_ACTION, "filters-cartoon", "gimp-tool-posterize",
    N_("Cartoon"), N_("Black outlines, like in a comic") },
  { JOB_ACTION, "filters-oilify", "gimp-tool-mypaint-brush",
    N_("Oil painting"), N_("As if it was painted") },
  { JOB_ACTION, "filters-pixelize", "gimp-grid",
    N_("Big pixels"), N_("Also hides faces and number plates") },
  { JOB_END }
};

static const Job layer_jobs[] =
{
  { JOB_LAYERS },
  { JOB_ACTION, "layers-raise", "go-up",
    N_("Bring forward"), N_("Covers more of the others") },
  { JOB_ACTION, "layers-lower", "go-down",
    N_("Send back"), N_("Is covered by more of the others") },
  { JOB_ACTION, "layers-duplicate", "gimp-duplicate",
    N_("Make a copy"), N_("To try something without risk") },
  { JOB_ACTION, "layers-delete", GIMP_ICON_EDIT_DELETE,
    N_("Delete"), N_("Removes the chosen layer") },
  { JOB_END }
};

static const Page pages[] =
{
  { "start",   "go-home",          N_("Start"),
    N_("What do you want to work on?"), start_jobs },
  { "adjust",  "gimp-tool-brightness-contrast", N_("Adjust"),
    N_("Better light and colors"), adjust_jobs },
  { "size",    "gimp-tool-crop",   N_("Crop & Size"),
    N_("Cut, turn and resize"), size_jobs },
  { "cut-out", "gimp-tool-object-select", N_("Cut Out"),
    N_("Separate something from the rest"), cut_out_jobs },
  { "retouch", "gimp-tool-heal",   N_("Retouch"),
    N_("Repair and clean up"), retouch_jobs },
  { "draw",    "gimp-tool-paintbrush", N_("Draw"),
    N_("Paint with a color"), draw_jobs },
  { "text",    "gimp-tool-text",   N_("Text"),
    N_("Write on the picture"), text_jobs },
  { "effects", "gimp-effects",     N_("Effects"),
    N_("Give it another look"), effect_jobs },
  { "layers",  "gimp-layers",      N_("Layers"),
    N_("Everything you add lies on its own sheet, on top of the others. Click "
       "on one to work on it, click on the eye to hide it."), layer_jobs }
};

static const guint32 colors[] =
{
  0x000000, 0x5f6368, 0xffffff, 0xd93025, 0xf57c00, 0xfbc02d,
  0x2e7d32, 0x00acc1, 0x1a73e8, 0x5e35b1, 0xd81b60, 0x795548
};


/*  private functions  */

static GimpAction *
easy_find_action (Gimp        *gimp,
                  const gchar *name)
{
  GAction *action = g_action_map_lookup_action (G_ACTION_MAP (gimp->app), name);

  return GIMP_IS_ACTION (action) ? GIMP_ACTION (action) : NULL;
}

/*  Shows which tool is in use, and what to do with it  */
static void
easy_panel_update_cards (EasyPanel *panel)
{
  GimpToolInfo *tool_info = gimp_context_get_tool (panel->context);
  const gchar  *tool      = tool_info ? gimp_object_get_name (tool_info) : NULL;
  GList        *list;

  /*  another one was chosen, with a key for example  */
  if (panel->current && g_strcmp0 (panel->current->name, tool))
    panel->current = NULL;

  for (list = panel->cards; list; list = g_list_next (list))
    {
      GtkWidget       *card   = list->data;
      const Job       *job    = g_object_get_data (G_OBJECT (card), "job");
      GtkWidget       *text   = g_object_get_data (G_OBJECT (card), "text");
      GtkStyleContext *style  = gtk_widget_get_style_context (card);
      gboolean         active = ! g_strcmp0 (job->name, tool);

      /*  several jobs can use the same tool, with other settings  */
      if (active && panel->current &&
          (panel->current->value != job->value ||
           g_strcmp0 (panel->current->option, job->option)))
        active = FALSE;

      if (active && ! panel->current && job->type == JOB_TEXT)
        active = FALSE;

      if (active && ! panel->current && job->option)
        {
          gint value = -1;

          g_object_get (tool_info->tool_options, job->option, &value, NULL);
          active = (value == job->value);
        }

      if (active)
        gtk_style_context_add_class (style, "active");
      else
        gtk_style_context_remove_class (style, "active");

      gtk_label_set_text (GTK_LABEL (text),
                          gettext (active ? job->how : job->text));
    }
}

static void
easy_panel_cut_out_stop (EasyPanel *panel)
{
  g_clear_handle_id (&panel->cut_out_id, g_source_remove);

  if (panel->cut_out)
    {
      g_signal_handlers_disconnect_by_data (panel->cut_out, panel);
      g_clear_weak_pointer (&panel->cut_out);
    }
}

static gboolean
easy_panel_cut_out_idle (gpointer data)
{
  EasyPanel *panel = data;
  GimpImage *image = panel->cut_out;
  GimpUndo  *undo;

  panel->cut_out_id = 0;

  if (! image || image != gimp_context_get_image (panel->context))
    {
      easy_panel_cut_out_stop (panel);
      return G_SOURCE_REMOVE;
    }

  /*  the search for the subject can be canceled, do not take another selection
   *  for it which was made later
   */
  undo = gimp_undo_stack_peek (gimp_image_get_undo_stack (image));

  if (undo && ! g_strcmp0 (gimp_object_get_name (undo),
                           C_("undo-type", "Select Subject")))
    {
      GimpAction *action;

      action = easy_find_action (panel->gimp, "layers-mask-from-selection");
      if (action)
        gimp_action_activate (action);
    }

  easy_panel_cut_out_stop (panel);

  return G_SOURCE_REMOVE;
}

static void
easy_panel_cut_out_selected (GimpImage *image,
                             EasyPanel *panel)
{
  /*  let the selection finish first  */
  if (! panel->cut_out_id)
    panel->cut_out_id = g_idle_add (easy_panel_cut_out_idle, panel);
}

static void
easy_panel_choose_tool (EasyPanel *panel,
                        const Job *job)
{
  GimpToolInfo *tool_info = gimp_get_tool_info (panel->gimp, job->name);
  GimpImage    *image     = gimp_context_get_image (panel->context);

  if (! tool_info)
    return;

  panel->current = job;

  if (job->option)
    g_object_set (tool_info->tool_options, job->option, job->value, NULL);

  /*  a size that can be read, on small and on large pictures  */
  if (job->type == JOB_TEXT && image)
    g_object_set (tool_info->tool_options,
                  "font-size-unit", gimp_unit_pixel (),
                  "font-size",      MAX (8.0, RINT (gimp_image_get_height (image) *
                                                    job->value / 1000.0)),
                  NULL);

  gimp_context_set_tool (panel->context, tool_info);
  easy_panel_update_cards (panel);
}

static void
easy_panel_card_clicked (GtkWidget *card,
                         EasyPanel *panel)
{
  const Job  *job = g_object_get_data (G_OBJECT (card), "job");
  GimpAction *action;

  easy_panel_cut_out_stop (panel);

  if (job->type == JOB_TOOL || job->type == JOB_TEXT)
    {
      easy_panel_choose_tool (panel, job);
      return;
    }

  action = easy_find_action (panel->gimp, job->name);
  if (! action)
    return;

  if (job->type == JOB_REMOVE_BACKGROUND)
    {
      g_set_weak_pointer (&panel->cut_out,
                          gimp_context_get_image (panel->context));
      if (panel->cut_out)
        g_signal_connect_after (panel->cut_out, "mask-changed",
                                G_CALLBACK (easy_panel_cut_out_selected),
                                panel);
    }

  gimp_action_activate (action);
}

/*  What a tool does can be seen, like in the toolbox  */
static gboolean
easy_panel_card_tooltip (GtkWidget  *card,
                         gint        x,
                         gint        y,
                         gboolean    keyboard_mode,
                         GtkTooltip *tooltip,
                         const Job  *job)
{
  GtkWidget *box = g_object_get_data (G_OBJECT (card), "tooltip-box");

  if (! box)
    {
      GtkWidget *label = gtk_label_new (gettext (job->how));
      GtkWidget *demo  = gimp_tool_demo_new (job->name);

      box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
      gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 34);
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);
      gtk_widget_show (label);

      if (demo)
        gtk_box_pack_start (GTK_BOX (box), demo, FALSE, FALSE, 0);

      gtk_widget_show (box);
      g_object_set_data_full (G_OBJECT (card), "tooltip-box",
                              g_object_ref_sink (box), g_object_unref);
    }

  gtk_tooltip_set_custom (tooltip, box);

  return TRUE;
}

static GtkWidget *
easy_panel_add_card (EasyPanel *panel,
                     const Job *job)
{
  GtkWidget *card;
  GtkWidget *hbox;
  GtkWidget *vbox;
  GtkWidget *icon;
  GtkWidget *label;
  gboolean   tool = (job->type == JOB_TOOL || job->type == JOB_TEXT);

  if (tool ? ! gimp_get_tool_info (panel->gimp, job->name) :
             ! easy_find_action (panel->gimp, job->name))
    return NULL;

  card = gtk_button_new ();
  gtk_button_set_relief (GTK_BUTTON (card), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (card, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (card), "card");

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_container_add (GTK_CONTAINER (card), hbox);

  icon = gtk_image_new_from_icon_name (job->icon, GTK_ICON_SIZE_LARGE_TOOLBAR);
  gtk_widget_set_valign (icon, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (hbox), icon, FALSE, FALSE, 0);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 1);
  gtk_widget_set_valign (vbox, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (hbox), vbox, TRUE, TRUE, 0);

  label = gtk_label_new (gettext (job->title));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (label), "title");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  label = gtk_label_new (gettext (job->text));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 28);
  gtk_style_context_add_class (gtk_widget_get_style_context (label), "text");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  g_object_set_data (G_OBJECT (card), "job",  (gpointer) job);
  g_object_set_data (G_OBJECT (card), "text", label);
  g_signal_connect (card, "clicked",
                    G_CALLBACK (easy_panel_card_clicked),
                    panel);

  if (tool)
    {
      panel->cards = g_list_prepend (panel->cards, card);

      gtk_widget_set_has_tooltip (card, TRUE);
      g_signal_connect (card, "query-tooltip",
                        G_CALLBACK (easy_panel_card_tooltip),
                        (gpointer) job);
    }
  else
    {
      g_object_bind_property (easy_find_action (panel->gimp, job->name),
                              "sensitive",
                              card, "sensitive",
                              G_BINDING_SYNC_CREATE);

      if (! strcmp (job->name, "file-open-as-layers"))
        panel->second = card;
    }

  return card;
}

static void
easy_panel_color_clicked (GtkWidget *button,
                          EasyPanel *panel)
{
  GeglColor *color = g_object_get_data (G_OBJECT (button), "color");

  gimp_context_set_foreground (panel->context, color);
}

static gboolean
easy_panel_color_draw (GtkWidget *area,
                       cairo_t   *cr,
                       gpointer   data)
{
  guint32 rgb  = GPOINTER_TO_UINT (data);
  gdouble w    = gtk_widget_get_allocated_width (area);
  gdouble h    = gtk_widget_get_allocated_height (area);
  gdouble size = MIN (w, h);

  cairo_arc (cr, w / 2.0, h / 2.0, size / 2.0 - 1.0, 0.0, 2.0 * G_PI);
  cairo_set_source_rgb (cr,
                        ((rgb >> 16) & 0xff) / 255.0,
                        ((rgb >>  8) & 0xff) / 255.0,
                        (rgb         & 0xff) / 255.0);
  cairo_fill_preserve (cr);
  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.35);
  cairo_set_line_width (cr, 1.0);
  cairo_stroke (cr);

  return TRUE;
}

static GtkWidget *
easy_panel_add_colors (EasyPanel *panel)
{
  GtkWidget *vbox;
  GtkWidget *grid;
  GtkWidget *hbox;
  GtkWidget *label;
  GtkWidget *button;
  gint       i;

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_style_context_add_class (gtk_widget_get_style_context (vbox), "colors");

  grid = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), grid, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (colors); i++)
    {
      GtkWidget *area  = gtk_drawing_area_new ();
      GeglColor *color = gegl_color_new (NULL);
      guchar     rgb[3];

      rgb[0] = (colors[i] >> 16) & 0xff;
      rgb[1] = (colors[i] >>  8) & 0xff;
      rgb[2] = colors[i]         & 0xff;
      gegl_color_set_pixel (color, babl_format ("R'G'B' u8"), rgb);

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_widget_set_size_request (area, 26, 26);
      gtk_container_add (GTK_CONTAINER (button), area);
      gtk_widget_set_hexpand (button, TRUE);
      gtk_grid_attach (GTK_GRID (grid), button, i % 6, i / 6, 1, 1);

      g_object_set_data_full (G_OBJECT (button), "color",
                              color, g_object_unref);
      g_signal_connect (area, "draw",
                        G_CALLBACK (easy_panel_color_draw),
                        GUINT_TO_POINTER (colors[i]));
      g_signal_connect (button, "clicked",
                        G_CALLBACK (easy_panel_color_clicked),
                        panel);
    }

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);

  label = gtk_label_new (_("Your color:"));
  gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);

  button = gimp_prop_color_button_new (G_OBJECT (panel->context), "foreground",
                                       _("Choose any color"), TRUE, 60, 22,
                                       GIMP_COLOR_AREA_FLAT);
  gtk_widget_set_tooltip_text (button, _("Choose any color"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);

  return vbox;
}

static GtkWidget *
easy_panel_add_layers (EasyPanel *panel)
{
  GtkWidget *view;

  view = gimp_item_tree_view_new (GIMP_TYPE_LAYER_TREE_VIEW,
                                  LAYER_SIZE, 2, TRUE,
                                  gimp_context_get_image (panel->context),
                                  menus_get_global_menu_factory (panel->gimp),
                                  "<Layers>", "/layers-popup");
  gimp_layer_tree_view_set_simple (GIMP_LAYER_TREE_VIEW (view));
  gimp_container_view_set_context (GIMP_CONTAINER_VIEW (view), panel->context);
  gtk_widget_set_size_request (view, -1, 300);
  gtk_widget_set_visible (view, TRUE);

  /*  gtk_widget_show_all() must not show what was hidden  */
  gtk_widget_set_no_show_all (view, TRUE);

  return view;
}

static GtkWidget *
easy_panel_add_page (EasyPanel  *panel,
                     const Page *page)
{
  GtkWidget *scrolled;
  GtkWidget *vbox;
  GtkWidget *label;
  const Job *job;

  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  gtk_style_context_add_class (gtk_widget_get_style_context (vbox), "page");
  gtk_container_add (GTK_CONTAINER (scrolled), vbox);

  label = gtk_label_new (gettext (page->title));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "page-title");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  label = gtk_label_new (gettext (page->text));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 32);
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "page-text");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  for (job = page->jobs; job->type != JOB_END; job++)
    {
      GtkWidget *widget;

      switch (job->type)
        {
        case JOB_HEADING:
          widget = gtk_label_new (gettext (job->title));
          gtk_label_set_xalign (GTK_LABEL (widget), 0.0);
          gtk_style_context_add_class (gtk_widget_get_style_context (widget),
                                       "heading");
          break;

        case JOB_COLORS:
          widget = easy_panel_add_colors (panel);
          break;

        case JOB_LAYERS:
          widget = easy_panel_add_layers (panel);
          break;

        default:
          widget = easy_panel_add_card (panel, job);
          break;
        }

      if (widget)
        gtk_box_pack_start (GTK_BOX (vbox), widget, FALSE, FALSE, 0);
    }

  gtk_widget_show_all (scrolled);

  return scrolled;
}

static void
easy_panel_tab_toggled (GtkToggleButton *tab,
                        EasyPanel       *panel)
{
  if (gtk_toggle_button_get_active (tab))
    gtk_stack_set_visible_child_name (GTK_STACK (panel->stack),
                                      g_object_get_data (G_OBJECT (tab),
                                                         "page"));
}

static void
easy_panel_show_page (EasyPanel   *panel,
                      const gchar *name)
{
  GList *list;

  for (list = panel->tabs; list; list = g_list_next (list))
    if (! strcmp (g_object_get_data (list->data, "page"), name))
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (list->data), TRUE);
}

/*  Without a picture there is only one thing to do  */
static void
easy_panel_image_changed (GimpContext *context,
                          GimpImage   *image,
                          EasyPanel   *panel)
{
  const gchar *page;
  GList       *list;

  page = gtk_stack_get_visible_child_name (GTK_STACK (panel->stack));

  for (list = panel->tabs; list; list = g_list_next (list))
    {
      gboolean start = ! strcmp (g_object_get_data (list->data, "page"),
                                 "start");

      gtk_widget_set_sensitive (list->data, start || image != NULL);
    }

  /*  the action itself also works without an image  */
  if (panel->second)
    gtk_widget_set_sensitive (panel->second, image != NULL);

  if (! image)
    easy_panel_show_page (panel, "start");
  else if (! g_strcmp0 (page, "start"))
    easy_panel_show_page (panel, "adjust");
}

static void
easy_panel_tool_changed (GimpContext  *context,
                         GimpToolInfo *tool_info,
                         EasyPanel    *panel)
{
  easy_panel_update_cards (panel);
}

static void
easy_panel_destroy (GtkWidget *box,
                    EasyPanel *panel)
{
  easy_panel_cut_out_stop (panel);
  g_signal_handlers_disconnect_by_data (panel->context, panel);
}

static void
easy_panel_free (EasyPanel *panel)
{
  g_list_free (panel->tabs);
  g_list_free (panel->cards);
  g_object_unref (panel->context);
  g_free (panel);
}


/*  public functions  */

GtkWidget *
gimp_easy_panel_new (GimpContext *context)
{
  EasyPanel *panel;
  GtkWidget *rail;
  GtkWidget *first = NULL;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  panel = g_new0 (EasyPanel, 1);

  panel->gimp    = context->gimp;
  panel->context = g_object_ref (context);
  panel->box     = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_widget_set_name (panel->box, "gimp-easy-panel");
  /*  what is inside must not take space from the picture  */
  gtk_widget_set_hexpand (panel->box, FALSE);

  rail = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gtk_style_context_add_class (gtk_widget_get_style_context (rail), "rail");
  gtk_box_pack_start (GTK_BOX (panel->box), rail, FALSE, FALSE, 0);
  gtk_widget_show (rail);

  panel->stack = gtk_stack_new ();
  gtk_stack_set_transition_type (GTK_STACK (panel->stack),
                                 GTK_STACK_TRANSITION_TYPE_CROSSFADE);
  gtk_stack_set_transition_duration (GTK_STACK (panel->stack), 140);
  gtk_widget_set_size_request (panel->stack, PANEL_WIDTH, -1);
  gtk_box_pack_start (GTK_BOX (panel->box), panel->stack, FALSE, FALSE, 0);
  gtk_widget_show (panel->stack);

  for (i = 0; i < G_N_ELEMENTS (pages); i++)
    {
      GtkWidget *tab;
      GtkWidget *vbox;
      GtkWidget *icon;
      GtkWidget *label;

      gtk_stack_add_named (GTK_STACK (panel->stack),
                           easy_panel_add_page (panel, &pages[i]),
                           pages[i].name);

      tab = gtk_radio_button_new_from_widget (GTK_RADIO_BUTTON (first));
      if (! first)
        first = tab;

      gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (tab), FALSE);
      gtk_button_set_relief (GTK_BUTTON (tab), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (tab, FALSE);

      vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 3);
      gtk_container_add (GTK_CONTAINER (tab), vbox);

      icon = gtk_image_new_from_icon_name (pages[i].icon,
                                           GTK_ICON_SIZE_LARGE_TOOLBAR);
      gtk_box_pack_start (GTK_BOX (vbox), icon, FALSE, FALSE, 0);

      label = gtk_label_new (gettext (pages[i].title));
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

      g_object_set_data (G_OBJECT (tab), "page", (gpointer) pages[i].name);
      g_signal_connect (tab, "toggled",
                        G_CALLBACK (easy_panel_tab_toggled),
                        panel);

      gtk_box_pack_start (GTK_BOX (rail), tab, FALSE, FALSE, 0);
      gtk_widget_show_all (tab);

      panel->tabs = g_list_append (panel->tabs, tab);
    }

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_panel_image_changed),
                    panel);
  g_signal_connect_after (context, "tool-changed",
                          G_CALLBACK (easy_panel_tool_changed),
                          panel);
  g_signal_connect (panel->box, "destroy",
                    G_CALLBACK (easy_panel_destroy),
                    panel);
  g_object_set_data_full (G_OBJECT (panel->box), "gimp-easy-panel", panel,
                          (GDestroyNotify) easy_panel_free);

  easy_panel_image_changed (context, gimp_context_get_image (context), panel);
  easy_panel_update_cards (panel);

  return panel->box;
}


/*  the file bar  */

typedef struct
{
  const gchar *action;
  const gchar *icon;
  const gchar *title;
  const gchar *tooltip;
} BarItem;

static const BarItem bar_items[] =
{
  { "file-open", GIMP_ICON_DOCUMENT_OPEN, N_("Open"),
    N_("Open a photo") },
  { "edit-undo", GIMP_ICON_EDIT_UNDO,     N_("Undo"),
    N_("Take the last step back. You can go back many steps") },
  { "edit-redo", GIMP_ICON_EDIT_REDO,     N_("Redo"),
    N_("Do again what you took back") },
  { "file-save", GIMP_ICON_DOCUMENT_SAVE, N_("Save"),
    N_("Save to continue later. Keeps the layers and texts") },
  { "file-export-as", GIMP_ICON_IMAGE,    N_("Save as Photo"),
    N_("Save as JPG or PNG, to share, print or upload") },
  { "dialogs-action-search", GIMP_ICON_EDIT_FIND, N_("Find Anything"),
    N_("Type what you want to do. All tools and effects can be found here") }
};

static void
easy_file_bar_clicked (GtkWidget  *button,
                       GimpAction *action)
{
  gimp_action_activate (action);
}

GtkWidget *
gimp_easy_file_bar_new (GimpContext *context)
{
  GtkWidget *box;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
  gtk_widget_set_name (box, "gimp-easy-file-bar");
  gtk_widget_set_valign (box, GTK_ALIGN_CENTER);

  for (i = 0; i < G_N_ELEMENTS (bar_items); i++)
    {
      GimpAction *action = easy_find_action (context->gimp,
                                             bar_items[i].action);
      GtkWidget  *button;
      GtkWidget  *hbox;

      if (! action)
        continue;

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_can_focus (button, FALSE);
      gtk_widget_set_tooltip_text (button, gettext (bar_items[i].tooltip));

      hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 5);
      gtk_container_add (GTK_CONTAINER (button), hbox);
      gtk_box_pack_start (GTK_BOX (hbox),
                          gtk_image_new_from_icon_name (bar_items[i].icon,
                                                        GTK_ICON_SIZE_MENU),
                          FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (hbox),
                          gtk_label_new (gettext (bar_items[i].title)),
                          FALSE, FALSE, 0);

      g_object_bind_property (action, "sensitive",
                              button, "sensitive",
                              G_BINDING_SYNC_CREATE);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (easy_file_bar_clicked),
                        action);

      gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
    }

  gtk_widget_show_all (box);

  return box;
}
