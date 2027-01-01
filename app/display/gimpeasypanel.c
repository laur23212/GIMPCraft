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
 *          app/display/gimpeasyauto.c,
 *          app/display/gimpeasyportrait.c, gimpeasyfaces.c, gimpeasylooks.c,
 *          gimpeasytitles.c, gimpeasyblur.c, gimpeasystickers.c,
 *          gimpreimaginebox.c —
 *          the pages which are more than cards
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

#include "tools/tools-enums.h"

#include "config/gimpdisplayconfig.h"

#include "gegl/gimp-gegl-loops.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpchannel-select.h"
#include "core/gimpimage-auto-edit.h"
#include "core/gimpimage-best-face.h"
#include "core/gimpimage-faces.h"
#include "core/gimpimage-frames.h"
#include "core/gimpimage-id-photo.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-scene.h"
#include "core/gimpimage-smart-size.h"
#include "core/gimpimage-titles.h"
#include "core/gimpimage-select-search.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayermask.h"
#include "core/gimplayermask.h"
#include "core/gimplayer-new.h"
#include "core/gimpobjectfinder.h"
#include "core/gimpsteps.h"
#include "core/gimpprogress.h"
#include "core/gimptoolinfo.h"
#include "core/gimptooloptions.h"
#include "core/gimpundostack.h"

#include "file/file-open.h"

#include "menus/menus.h"

#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpcontainerview.h"
#include "widgets/gimpitemtreeview.h"
#include "widgets/gimplayertreeview.h"
#include "widgets/gimpcolorpanel.h"
#include "widgets/gimpdesigns.h"
#include "widgets/gimppictureslink.h"
#include "widgets/gimppropwidgets.h"
#include "widgets/gimptooldemo.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-scale.h"
#include "gimpdisplayshell-selectionbar.h"
#include "tools/tools-types.h"
#include "tools/gimptool.h"
#include "tools/tool_manager.h"
#include "gimpeasybestface.h"
#include "gimpeasyblend.h"
#include "gimpeasyopen.h"
#include "gimpeasyauto.h"
#include "gimpeasyblur.h"
#include "gimpeasyfaces.h"
#include "gimpeasylooks.h"
#include "gimpeasypanel.h"
#include "gimpeasynames.h"
#include "gimpeasypetals.h"
#include "gimpeasyportrait.h"
#include "gimpeasyphotos.h"
#include "gimpeasysomeone.h"
#include "gimpeasysplit.h"
#include "gimpeasystickers.h"
#include "gimpeasytitles.h"
#include "gimpeasywidgets.h"
#include "gimpguidance.h"
#include "gimpimagewindow.h"
#include "gimpreimaginebox.h"
#include "gimpstudiopages.h"

#include "gimp-intl.h"


#define PANEL_WIDTH  272
#define LAYERS_WIDTH 256
#define LAYER_SIZE   48

#define SHAPE(width,height) ((width) << 8 | (height))


typedef enum
{
  JOB_END,
  JOB_HEADING,            /*  only the title                                  */
  JOB_TOOL,               /*  "name" is a tool, "option" is set to "value"    */
  JOB_TEXT,               /*  the text tool, "value" is 1/1000 of the height  */
  JOB_ACTION,             /*  "name" is an action                             */
  JOB_REMOVE_BACKGROUND,
  JOB_REMOVE_PERSON,      /*  a tool, and a button for what it has selected   */
  JOB_BLUR_BACKGROUND,
  JOB_NEW_BACKGROUND,     /*  a picture from a file                           */
  JOB_BACKGROUND_COLORS,  /*  a choice of colors                              */
  JOB_FILL_PICTURE,       /*  a picture from a file, where the selection is   */
  JOB_SHAPE,              /*  "value" is SHAPE (width, height)                */
  JOB_SMART_SHAPE,        /*  the same, but nothing is added                  */
  JOB_ID_PHOTO,           /*  "value" is a GimpIdPhotoSize                    */
  JOB_ID_SHEET,           /*  many of them on one paper                       */
  JOB_BORDER,             /*  "value" is TRUE for an instant photo            */
  JOB_STRAIGHTEN,
  JOB_MATCH_COLORS,       /*  a picture from a file                           */
  JOB_BETTER_FACE,        /*  the same                                        */
  JOB_SOMEONE,            /*  the same, only its subject is taken             */
  JOB_COLOR_POP,          /*  these need the subject                          */
  JOB_FRONT,
  JOB_STICKER,
  JOB_SCENE,              /*  "value" is a GimpScene, most need the subject   */
  JOB_WIDGET,             /*  "create" makes it                               */
  JOB_COLORS,             /*  a choice of colors                              */
  JOB_LANGUAGE,           /*  a choice of languages                           */
  JOB_PAGE,               /*  "name" is another page, in the Studio           */
  JOB_GRAB                /*  the subject becomes a picture of its own        */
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
  GtkWidget * (* create) (GimpContext *context);
} Job;

typedef struct
{
  const gchar *name;
  const gchar *icon;
  const gchar *title;
  const gchar *text;
  const Job   *jobs;
  gboolean     studio;    /*  only there, made when it is first shown  */
} Page;

/*  What is on the left of the Studio. The other pages are behind these.  */
typedef struct
{
  const gchar *page;
  const gchar *icon;
  const gchar *title;
  gboolean     always;    /*  also without a picture  */
} StudioTab;

/*  For who is new, see gimpguidance.h  */
typedef struct
{
  const gchar *page;
  const gchar *text;
  const gchar *more;
} PageTip;

typedef struct
{
  Gimp        *gimp;
  GimpContext *context;

  GtkWidget   *box;
  GtkWidget   *stack;
  GList       *tabs;          /*  the buttons of the pages       */
  GtkWidget   *rail;
  GtkWidget   *studio_rail;
  GtkWidget   *collapse;      /*  the arrow at the edge          */
  GtkWidget   *collapse_icon;
  GList       *studio_tabs;
  GList       *backs;         /*  from a page to where it was    */
  const gchar *studio_page;   /*  the tab that is open           */
  GHashTable  *studio_inside; /*  the page inside of each tab    */
  gboolean     studio;
  gboolean     studio_closed; /*  more space for the picture     */
  gboolean     updating;
  GList       *cards;         /*  the buttons of the tools       */
  GtkWidget   *second;        /*  the card for a second picture  */
  const Job   *current;       /*  the last one that was clicked  */

  GimpImage   *cut_out;       /*  waits for its subject          */
  GimpLayer   *cut_out_layer; /*  where it is looked for         */
  const Job   *cut_out_job;   /*  what happens then              */
  GFile       *cut_out_file;
  GeglColor   *cut_out_color;
  guint        cut_out_id;
  guint        select_id;     /*  waits until a file is open     */
  guint        move_id;
  const Job   *files_job;     /*  what the chosen file is for    */

  GimpImage   *live;          /*  its face effects are kept right  */
  GimpImage   *quiet;         /*  has no bar next to the selection */
} EasyPanel;


static const Job start_jobs[] =
{
  { JOB_ACTION, "file-open", GIMP_ICON_DOCUMENT_OPEN,
    N_("Open a photo"), N_("Choose a picture from your computer") },
  { JOB_ACTION, "python-fu-templates", "gimp-tool-artboard",
    N_("Templates"),
    N_("Choose a design, then change its words and pictures") },
  { JOB_ACTION, "image-template-from-photo", "gimp-photo-template",
    N_("Template from a photo"),
    N_("Photograph a card or a poster, then change its words") },
  { JOB_ACTION, "python-fu-create-with-ai", "gimp-reimagine",
    N_("Create with AI"),
    N_("A poster, a card or a post, from your words and pictures") },
  { JOB_PAGE, "split", "gimp-split",
    N_("Split screens and collages"),
    N_("Two to nine photos on one page, also torn, as a comic or a heart") },
  { JOB_ACTION, "image-new", GIMP_ICON_DOCUMENT_NEW,
    N_("Start with an empty page"), N_("For a drawing, a card or a poster") },
  { JOB_ACTION, "edit-paste-as-new-image", GIMP_ICON_EDIT_PASTE,
    N_("Use a copied picture"), N_("Opens what you copied somewhere else") },
  { JOB_ACTION, "file-open-as-layers", GIMP_ICON_LIST_ADD,
    N_("Add a second picture"), N_("Puts it on top of the one that is open") },
  { JOB_HEADING, NULL, NULL, N_("When you are done") },
  { JOB_ACTION, "file-export-as", GIMP_ICON_IMAGE,
    N_("Save as a photo"),
    N_("JPG, PNG or PDF, to share, print or upload") },
  { JOB_ACTION, "file-save", GIMP_ICON_DOCUMENT_SAVE,
    N_("Save to continue later"),
    N_("Keeps the layers and texts, so that you can change them again") },
  { JOB_ACTION, "image-save-as-template", "gimp-templates",
    N_("Save as my template"),
    N_("To use it again, or to send it to the creator of GIMPCraft") },
  { JOB_HEADING, NULL, NULL, N_("More features") },
  { JOB_ACTION, "dialogs-optional-features", "gimp-reimagine",
    N_("Optional features"),
    N_("Download the AI helpers you want, or remove them") },
  { JOB_ACTION, "python-fu-storage", "gimp-storage",
    N_("Storage"),
    N_("See what takes up room, delete templates or get them again") },
  { JOB_HEADING, NULL, NULL, N_("Language") },
  { JOB_LANGUAGE },
  { JOB_END }
};

static const Job design_jobs[] =
{
  { JOB_ACTION, "python-fu-templates", "gimp-collage",
    N_("Templates"),
    N_("Choose a design, then change its words and pictures") },
  { JOB_ACTION, "image-template-from-photo", "gimp-photo-template",
    N_("Template from a photo"),
    N_("Photograph a card or a poster, then change its words") },
  { JOB_ACTION, "python-fu-backgrounds", GIMP_ICON_IMAGE,
    N_("Backgrounds"),
    N_("Snow, a village, flowers or shapes that fit every page") },
  { JOB_ACTION, "python-fu-free-pictures", "edit-find",
    N_("Free pictures"),
    N_("Search photos, museum art, textures and icons") },
  { JOB_ACTION, "python-fu-qr-code", "gimp-qr-code",
    N_("QR code"),
    N_("Paste a link, the code is drawn for you") },
  { JOB_ACTION, "python-fu-create-with-ai", "gimp-reimagine",
    N_("Create with AI"),
    N_("A poster, a card or a post, from your words and pictures") },
  { JOB_HEADING, NULL, NULL, N_("The design that is open") },
  { JOB_ACTION, "python-fu-easy-edit", "gimp-tool-text",
    N_("Change words, pictures and colors"),
    N_("Also add or remove people and days, a logo or a QR code") },
  { JOB_ACTION, "python-fu-hue", "gimp-tool-hue-saturation",
    N_("Hue"),
    N_("Turns all colors at once, like from blue to green") },
  { JOB_ACTION, "image-save-as-template", "gimp-templates",
    N_("Save as a template"),
    N_("Keep it among your templates, or export it for the creator") },
  { JOB_END }
};

static const Job adjust_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_auto_new },
  { JOB_MATCH_COLORS, NULL, "gimp-tool-color-picker",
    N_("Copy the colors of a photo"),
    N_("Choose one you like, and yours gets its mood") },
  { JOB_HEADING, NULL, NULL, N_("One thing at a time") },
  { JOB_ACTION, "filters-brightness-contrast", "gimp-tool-brightness-contrast",
    N_("Brightness and contrast"), N_("Lighter, darker, softer or stronger") },
  { JOB_ACTION, "filters-shadows-highlights", "gimp-tool-shadows-highlights",
    N_("Rescue dark or bright areas"),
    N_("Shows what is hidden in shadows or in a bright sky") },
  { JOB_ACTION, "filters-saturation", "gimp-tool-hue-saturation",
    N_("Stronger or softer colors"), N_("From gray to very colorful") },
  { JOB_ACTION, "python-fu-hue", "gimp-tool-hue-saturation",
    N_("Hue"),
    N_("Turns all colors at once, like from blue to green") },
  { JOB_ACTION, "filters-hue-saturation", "gimp-tool-hue-saturation",
    N_("Change single colors"),
    N_("Only the blue of the sky, or the green of the grass") },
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
  { JOB_STRAIGHTEN, NULL, "gimp-tool-measure",
    N_("Straighten automatically"), N_("Finds the horizon or the walls") },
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
  { JOB_ACTION, "image-rotate-180", "gimp-rotate-180",
    N_("Upside down"), N_("For a photo that stands on its head") },
  { JOB_TOOL, "gimp-perspective-crop-tool", "gimp-tool-perspective",
    N_("Straighten a wall or a paper"),
    N_("For something that was photographed from the side"),
    N_("Click on its four corners, then press Enter.") },
  { JOB_ACTION, "image-scale", "gimp-scale",
    N_("Change the picture size"),
    N_("Smaller for the web or for an e-mail") },
  { JOB_ACTION, "image-resize", "gimp-resize",
    N_("Add space around it"), N_("A larger page, the picture stays as it is") },
  { JOB_HEADING, NULL, NULL, N_("Another shape, nobody is squashed") },
  { JOB_SMART_SHAPE, NULL, "gimp-tool-rect-select",
    N_("Square"), N_("The empty places get smaller, not the people"),
    NULL, NULL, SHAPE (1, 1) },
  { JOB_SMART_SHAPE, NULL, "gimp-portrait",
    N_("Portrait post"), N_("4:5, the largest in a feed"), NULL, NULL,
    SHAPE (4, 5) },
  { JOB_SMART_SHAPE, NULL, "gimp-share",
    N_("Story"), N_("9:16, fills the screen of a phone"), NULL, NULL,
    SHAPE (9, 16) },
  { JOB_SMART_SHAPE, NULL, "gimp-tool-frame",
    N_("Wide"), N_("16:9, for videos and screens"), NULL, NULL, SHAPE (16, 9) },
  { JOB_HEADING, NULL, NULL, N_("For a passport or an ID") },
  { JOB_ID_PHOTO, NULL, "gimp-portrait",
    N_("35 × 45 mm"), N_("Most countries. Finds the face and cuts it right"),
    NULL, NULL, GIMP_ID_PHOTO_35_45 },
  { JOB_ID_PHOTO, NULL, "gimp-portrait",
    N_("2 × 2 inches"), N_("For the USA"), NULL, NULL, GIMP_ID_PHOTO_2_INCH },
  { JOB_ID_SHEET, NULL, "gimp-duplicate",
    N_("Many on one paper"), N_("To print on 10 × 15 cm and cut out") },
  { JOB_HEADING, NULL, NULL, N_("Only one part of it") },
  { JOB_ACTION, "layers-align-both", GIMP_ICON_CENTER,
    N_("Put it in the middle"), N_("The text or picture that is chosen") },
  { JOB_TOOL, "gimp-move-tool", "gimp-tool-move",
    N_("Move"), N_("A text or a picture on top of another"),
    N_("Drag the thing you want to move."), "move-current", FALSE },
  { JOB_TOOL, "gimp-unified-transform-tool", "gimp-tool-unified-transform",
    N_("Resize or turn"), N_("A text or a picture on top of another"),
    N_("Drag a corner to resize, drag outside to turn. Enter finishes.") },
  { JOB_TOOL, "gimp-perspective-tool", "gimp-tool-perspective",
    N_("Lean it"), N_("So that it fits on a wall or a screen in the photo"),
    N_("Drag the corners, then press Enter.") },
  { JOB_END }
};

static const Job cut_out_jobs[] =
{
  { JOB_REMOVE_BACKGROUND, "select-subject", "gimp-tool-foreground-select",
    N_("Remove the background"),
    N_("One click: finds the main subject and hides everything else") },
  { JOB_HEADING, NULL, NULL, N_("Change the background") },
  { JOB_BLUR_BACKGROUND, NULL, "gimp-tool-blur",
    N_("Blur the background"), N_("Like with an expensive camera") },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_blur_new },
  { JOB_NEW_BACKGROUND, NULL, GIMP_ICON_IMAGE,
    N_("Another background"), N_("A picture from your computer") },
  { JOB_BACKGROUND_COLORS },
  { JOB_STICKER, NULL, "gimp-tool-cage",
    N_("Make a sticker"), N_("The subject with a white edge. Save it as PNG") },
  { JOB_HEADING, NULL, NULL, N_("Or choose something yourself") },
  { JOB_TOOL, "gimp-object-select-tool", "gimp-tool-object-select",
    N_("Click on a thing"), N_("A person, a car, a flower"),
    N_("Point at something. When it turns blue, click. Click or paint on more "
       "to add it. To take something away, hold Ctrl and paint over it. For "
       "a small part, like the eyes, choose “Add to the selection”."),
    "simple", GIMP_PAINT_SELECT_SIMPLE_THINGS },
  { JOB_TOOL, "gimp-paint-select-tool", GIMP_ICON_SELECTION_ADD,
    N_("Add to the selection"),
    N_("It grows while you drag. Also for small parts, like the eyes or the hair"),
    N_("Drag over what you want, little by little. The selection grows while you "
       "drag, and stops at edges. For small things, zoom in or make the brush "
       "smaller."), "operation", GIMP_CHANNEL_OP_ADD },
  { JOB_TOOL, "gimp-paint-select-tool", GIMP_ICON_SELECTION_SUBTRACT,
    N_("Reduce the selection"), N_("It shrinks while you drag"),
    N_("Drag over what should not be selected. Only what is around the brush is "
       "taken away."), "operation", GIMP_CHANNEL_OP_SUBTRACT },
  { JOB_TOOL, "gimp-rect-select-tool", "gimp-tool-rect-select",
    N_("Draw a box"), N_("A simple rectangle"),
    N_("Drag from one corner to the other.") },
  { JOB_HEADING, NULL, NULL, N_("Then decide what happens to it") },
  { JOB_ACTION, "layers-mask-from-selection", "gimp-layer-mask",
    N_("Keep only this"), N_("Hides everything else") },
  { JOB_FILL_PICTURE, NULL, GIMP_ICON_IMAGE,
    N_("Put a picture in there"), N_("For a new sky, or a screen") },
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

/*  Only from the bar of the Studio  */
static const Job grab_job = { JOB_GRAB };

static const Job portrait_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_portrait_new },
  { JOB_HEADING, NULL, NULL, N_("Closed eyes?") },
  { JOB_BETTER_FACE, NULL, "gimp-portrait",
    N_("Better faces from other shots"),
    N_("Click on a face in your group photo and choose its best shot") },
  { JOB_HEADING, NULL, NULL, N_("Small repairs") },
  { JOB_TOOL, "gimp-spot-heal-tool", "gimp-tool-heal",
    N_("Pimples and spots"), N_("One click for each"),
    N_("Click on a spot. The circle should be a little larger than it.") },
  { JOB_TOOL, "gimp-remove-tool", "gimp-tool-remove",
    N_("Stray hairs, straps, tags"), N_("Whatever should not be there"),
    N_("Paint over it completely, then let go."),
    "only-shadow", FALSE },
  { JOB_TOOL, "gimp-warp-tool", "gimp-tool-warp",
    N_("Push into shape"), N_("How clothes fit, a lock of hair"),
    N_("Push gently with a large circle, then press Enter."),
    "behavior", GIMP_WARP_BEHAVIOR_MOVE },
  { JOB_END }
};

static const Job face_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_faces_new },
  { JOB_END }
};

static const Job share_jobs[] =
{
  { JOB_HEADING, NULL, NULL, N_("The right shape, nothing is cut off") },
  { JOB_SHAPE, NULL, "gimp-tool-rect-select",
    N_("Square"), N_("1:1, fits everywhere"), NULL, NULL, SHAPE (1, 1) },
  { JOB_SHAPE, NULL, "gimp-portrait",
    N_("Portrait post"), N_("4:5, the largest in a feed"), NULL, NULL,
    SHAPE (4, 5) },
  { JOB_SHAPE, NULL, "gimp-share",
    N_("Story"), N_("9:16, fills the screen of a phone"), NULL, NULL,
    SHAPE (9, 16) },
  { JOB_SHAPE, NULL, "gimp-tool-frame",
    N_("Wide"), N_("16:9, for videos and screens"), NULL, NULL, SHAPE (16, 9) },
  { JOB_HEADING, NULL, NULL, N_("A border") },
  { JOB_BORDER, NULL, "gimp-tool-frame",
    N_("White border"), N_("Calm and tidy") },
  { JOB_BORDER, NULL, "gimp-instant-photo",
    N_("Instant photo"), N_("With space for a few words below"), NULL, NULL,
    TRUE },
  { JOB_HEADING, NULL, NULL, N_("Several photos") },
  { JOB_ACTION, "dialogs-steps", "media-record",
    N_("Do the same to other photos"),
    N_("Record what you do once, repeat it with one click") },
  { JOB_ACTION, "plug-in-process-photos", "gimp-duplicate",
    N_("Many photos at once"),
    N_("Improve, resize and sign a whole folder") },
  { JOB_ACTION, "plug-in-logo-on-photos", "gimp-tool-clone",
    N_("My logo on many photos"),
    N_("For photographers: your logo in the same place on all of them") },
  { JOB_PAGE, "split", "gimp-split",
    N_("Split screens and collages"),
    N_("Two to nine photos on one page, also torn, as a comic or a heart") },
  { JOB_HEADING, NULL, NULL, N_("When you are done") },
  { JOB_ACTION, "image-pixel-check", "gimp-tool-align",
    N_("Check every edge"),
    N_("Finds lines and gaps you may have missed, and fixes them") },
  { JOB_ACTION, "file-export-as", GIMP_ICON_IMAGE,
    N_("Save as a photo"),
    N_("JPG, PNG or PDF, to share, print or upload") },
  { JOB_END }
};

static const Job retouch_jobs[] =
{
  { JOB_REMOVE_PERSON, "gimp-object-select-tool", "gimp-tool-object-select",
    N_("Remove a person"), N_("Also from group photos, and large things"),
    N_("Click on the person. Is something missing, like a shadow? Hold the "
       "mouse button and paint over it. Too much? Hold Ctrl and paint over "
       "that. Then:"), "simple", GIMP_PAINT_SELECT_SIMPLE_PEOPLE },
  { JOB_ACTION, "edit-ai-fill", "gimp-tool-bucket-fill",
    N_("AI Fill"),
    N_("Say or show with a picture what should be there, an AI draws it") },
  { JOB_ACTION, "edit-ask-qwen", "gimp-chat",
    N_("Ask Qwen"),
    N_("Say what should change. It uses the tools here, nothing is made up") },
  { JOB_TOOL, "gimp-remove-tool", "gimp-tool-remove",
    N_("Remove something small"), N_("Wires, litter, what is left over"),
    N_("Paint over it completely, then let go."),
    "only-shadow", FALSE },
  { JOB_TOOL, "gimp-content-move-tool", "gimp-tool-content-move",
    N_("Move it somewhere else"), N_("The place where it was is filled"),
    N_("Draw a line around it, not too close. Then drag it to its new place.") },
  { JOB_TOOL, "gimp-remove-tool", "gimp-tool-shadows-highlights",
    N_("Erase a shadow"), N_("What is below it stays, only brighter"),
    N_("Paint over the whole shadow, and a little more. Then let go."),
    "only-shadow", TRUE },
  { JOB_HEADING, NULL, NULL, N_("Repair") },
  { JOB_TOOL, "gimp-spot-heal-tool", "gimp-tool-heal",
    N_("Fix small spots"), N_("Pimples, dust and scratches"),
    N_("Click on a spot. The circle should be a little larger than it.") },
  { JOB_TOOL, "gimp-clone-tool", "gimp-tool-clone",
    N_("Copy from another place"), N_("Paints with a part of the picture"),
    N_("Hold Ctrl and click on the good place, then paint over the bad one.") },
  { JOB_TOOL, "gimp-heal-tool", "gimp-tool-heal",
    N_("Copy and blend in"), N_("The same, but light and color are matched"),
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
  { JOB_TOOL, "gimp-convolve-tool", "gimp-tool-blur",
    N_("Sharpen a place"), N_("Eyes, or letters that can hardly be read"),
    N_("Paint over it, but not too often."),
    "type", GIMP_CONVOLVE_SHARPEN },
  { JOB_TOOL, "gimp-sponge-tool", "gimp-tool-sponge",
    N_("More color"), N_("Lips, flowers or a pale sky"),
    N_("Paint over it. More often is stronger."),
    "sponge-mode", GIMP_SPONGE_SATURATE },
  { JOB_TOOL, "gimp-sponge-tool", "gimp-tool-sponge",
    N_("Less color"), N_("For what should not be noticed"),
    N_("Paint over it. More often is stronger."),
    "sponge-mode", GIMP_SPONGE_DESATURATE },
  { JOB_HEADING, NULL, NULL, N_("Change its shape") },
  { JOB_TOOL, "gimp-smudge-tool", "gimp-tool-smudge",
    N_("Smudge"), N_("Like with a finger in wet paint"),
    N_("Drag in the direction where the colors should go.") },
  { JOB_TOOL, "gimp-warp-tool", "gimp-tool-warp",
    N_("Push into shape"), N_("How clothes fit, a lock of hair"),
    N_("Push gently with a large circle, then press Enter."),
    "behavior", GIMP_WARP_BEHAVIOR_MOVE },
  { JOB_TOOL, "gimp-warp-tool", "gimp-tool-warp",
    N_("Make a place larger"), N_("Eyes, muscles, or a small fish"),
    N_("Hold the mouse button on it, then press Enter."),
    "behavior", GIMP_WARP_BEHAVIOR_GROW },
  { JOB_TOOL, "gimp-warp-tool", "gimp-tool-warp",
    N_("Make a place smaller"), N_("Only this, not what is around it"),
    N_("Hold the mouse button on it, then press Enter."),
    "behavior", GIMP_WARP_BEHAVIOR_SHRINK },
  { JOB_HEADING, NULL, NULL, N_("Take away, bring back") },
  { JOB_TOOL, "gimp-history-brush-tool", "gimp-tool-history-brush",
    N_("Bring back"), N_("The photo as it was when you opened it"),
    N_("Paint over what should be as before.") },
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
    N_("Fill an area"), N_("A wall, a shirt or a drawn shape"),
    N_("Click on what should get this color.") },
  { JOB_TOOL, "gimp-color-picker-tool", "gimp-tool-color-picker",
    N_("Take a color from the picture"), N_("To paint with the same one"),
    N_("Click on the color you like.") },
  { JOB_TOOL, "gimp-eraser-tool", "gimp-tool-eraser",
    N_("Erase"), N_("Rubs parts away"),
    N_("Paint over what should go.") },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_blend_new },
  { JOB_END }
};

static const Job text_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_names_new },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_titles_new },
  { JOB_HEADING, NULL, NULL, N_("Color") },
  { JOB_COLORS },
  { JOB_HEADING, NULL, NULL, N_("Plain text") },
  { JOB_TEXT, "gimp-text-tool", "gimp-tool-text",
    N_("Add a title"), N_("Large text"),
    N_("Click where it should start, and type."), NULL, 110 },
  { JOB_TEXT, "gimp-text-tool", "gimp-tool-text",
    N_("Add a subtitle"), N_("Medium text"),
    N_("Click where it should start, and type."), NULL, 60 },
  { JOB_TEXT, "gimp-text-tool", "gimp-tool-text",
    N_("Add small text"), N_("For a date, a name or a few lines"),
    N_("Click where it should start, and type."), NULL, 32 },
  { JOB_HEADING, NULL, NULL, N_("More") },
  { JOB_ACTION, "layers-make-editable", "gimp-tool-text",
    N_("Change the texts of a poster"),
    N_("Reads a flat picture. Its texts and elements can be changed then") },
  { JOB_FRONT, NULL, "go-up",
    N_("Put the text behind the person"),
    N_("Add a text first. Like on the cover of a magazine") },
  { JOB_TOOL, "gimp-shape-tool", "gimp-tool-shape",
    N_("Shapes"), N_("Boxes, circles and lines"),
    N_("Drag to draw the shape.") },
  { JOB_TOOL, "gimp-move-tool", "gimp-tool-move",
    N_("Move"), N_("A text or a shape"),
    N_("Drag the thing you want to move."), "move-current", FALSE },
  { JOB_ACTION, "filters-dropshadow", "gimp-layer",
    N_("Add a shadow"), N_("Makes a text easier to read") },
  { JOB_END }
};

static const Job effect_jobs[] =
{
  { JOB_HEADING, NULL, NULL, N_("Photo tricks") },
  { JOB_SCENE, NULL, "gimp-tool-clone",
    N_("Clones"), N_("The same person again and again, side by side"),
    NULL, NULL, GIMP_SCENE_CLONES },
  { JOB_SCENE, NULL, "gimp-tool-exposure",
    N_("Flash at night"), N_("Day becomes night, and a flash lights the person"),
    NULL, NULL, GIMP_SCENE_NIGHT_FLASH },
  { JOB_SCENE, NULL, "gimp-shape-circle",
    N_("Fisheye"), N_("Round, as through the hole in a door"),
    NULL, NULL, GIMP_SCENE_FISHEYE },
  { JOB_SCENE, NULL, "gimp-tool-smudge",
    N_("Ghosts"), N_("Blurred copies float around the person"),
    NULL, NULL, GIMP_SCENE_PHANTOM },
  { JOB_HEADING, NULL, NULL, N_("Looks") },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_looks_new },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_petals_new },
  { JOB_HEADING, NULL, NULL, N_("More effects") },
  { JOB_COLOR_POP, NULL, "gimp-tool-desaturate",
    N_("Only the subject in color"), N_("Everything around it becomes gray") },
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
  { JOB_ACTION, "filters-focus-blur", "gimp-tool-blur",
    N_("Tilt-shift"), N_("Everything looks like a small model") },
  { JOB_ACTION, "filters-photocopy", "gimp-tool-pencil",
    N_("Pencil sketch"), N_("Gray lines on white paper") },
  { JOB_ACTION, "filters-newsprint", "gimp-grid",
    N_("Newspaper"), N_("Printed with dots") },
  { JOB_ACTION, "filters-edge-neon", "gimp-tool-path",
    N_("Neon lines"), N_("Glowing edges on black") },
  { JOB_ACTION, "filters-emboss", "gimp-tool-shape",
    N_("Relief"), N_("As if it was pressed into metal") },
  { JOB_ACTION, "filters-motion-blur-linear", "gimp-tool-airbrush",
    N_("Movement"), N_("As if it was driving past") },
  { JOB_ACTION, "filters-motion-blur-zoom", "gimp-tool-zoom",
    N_("Rush"), N_("Everything flies towards you") },
  { JOB_ACTION, "filters-whirl-pinch", "gimp-tool-warp",
    N_("Whirl"), N_("Turns the middle like water in a sink") },
  { JOB_ACTION, "filters-kaleidoscope", "gimp-shape-diamond",
    N_("Kaleidoscope"), N_("Mirrors itself again and again") },
  { JOB_ACTION, "filters-little-planet", "gimp-shape-circle",
    N_("Little planet"), N_("Best with a wide landscape") },
  { JOB_END }
};

static const Job reimagine_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_reimagine_box_new },
  { JOB_HEADING, NULL, NULL, N_("Only a part of it?") },
  { JOB_ACTION, "edit-ai-fill", "gimp-tool-bucket-fill",
    N_("AI Fill"),
    N_("Say or show with a picture what should be there, an AI draws it") },
  { JOB_ACTION, "edit-ask-qwen", "gimp-chat",
    N_("Ask Qwen"),
    N_("Say what should change. It uses the tools here, nothing is made up") },
  { JOB_END }
};

static const Job sticker_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_petals_new },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_stickers_new },
  { JOB_HEADING, NULL, NULL, N_("Your own") },
  { JOB_SOMEONE, NULL, "gimp-portrait",
    N_("Someone from another photo"),
    N_("Choose the photo, then click on who you want") },
  { JOB_ACTION, "file-open-as-layers", GIMP_ICON_IMAGE,
    N_("Add a picture"), N_("All of it, on top of this one") },
  { JOB_ACTION, "python-fu-free-pictures", "edit-find",
    N_("Free pictures"),
    N_("Search photos, museum art, textures and icons") },
  { JOB_ACTION, "python-fu-qr-code", "gimp-qr-code",
    N_("QR code"),
    N_("Paste a link, the code is drawn for you") },
  { JOB_HEADING, NULL, NULL, N_("Arrange") },
  { JOB_TOOL, "gimp-move-tool", "gimp-tool-move",
    N_("Move"), N_("A sticker or a picture"),
    N_("Drag the thing you want to move."), "move-current", FALSE },
  { JOB_TOOL, "gimp-unified-transform-tool", "gimp-tool-unified-transform",
    N_("Resize or turn"), N_("A sticker or a picture"),
    N_("Drag a corner to resize, drag outside to turn. Enter finishes.") },
  { JOB_ACTION, "layers-delete", "edit-delete",
    N_("Delete"), N_("The one that is chosen") },
  { JOB_END }
};

static const Job layer_jobs[] =
{
  { JOB_TOOL, "gimp-move-tool", "gimp-tool-move",
    N_("Move it"), N_("The layer which is chosen on the right"),
    N_("Drag it to its new place."), "move-current", TRUE },
  { JOB_TOOL, "gimp-unified-transform-tool", "gimp-tool-unified-transform",
    N_("Resize or turn"), N_("The layer which is chosen on the right"),
    N_("Drag a corner to resize, drag outside to turn. Enter finishes.") },
  { JOB_ACTION, "layers-align-both", GIMP_ICON_CENTER,
    N_("Put it in the middle"), N_("The layer which is chosen on the right") },
  { JOB_ACTION, "image-flatten", "gimp-layer",
    N_("Merge everything onto the photo"),
    N_("Makes one flat picture. Undo brings the layers back.") },
  { JOB_ACTION, "layers-make-editable", "gimp-tool-text",
    N_("Take a poster apart"),
    N_("Makes texts and layers out of a flat picture") },
  { JOB_END }
};

/*  The Studio: what can be put on a page comes first, and the pages for photos
 *  are together in one place
 */
static const Job studio_templates_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0,
    gimp_studio_templates_new },
  { JOB_END }
};

static const Job split_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_easy_split_new },
  { JOB_END }
};

static const Job studio_elements_jobs[] =
{
  { JOB_PAGE, "split", "gimp-split",
    N_("Split screens and collages"),
    N_("Two to nine photos on one page, also torn, as a comic or a heart") },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0,
    gimp_studio_elements_new },
  { JOB_END }
};

static const Job studio_text_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0, gimp_studio_text_new },
  { JOB_HEADING, NULL, NULL, N_("More") },
  { JOB_ACTION, "layers-make-editable", "gimp-tool-text",
    N_("Change the texts of a poster"),
    N_("Reads a flat picture. Its texts and elements can be changed then") },
  { JOB_FRONT, NULL, "go-up",
    N_("Put the text behind the person"),
    N_("Add a text first. Like on the cover of a magazine") },
  { JOB_END }
};

static const Job studio_uploads_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0,
    gimp_studio_uploads_new },
  { JOB_HEADING, NULL, NULL, N_("More") },
  { JOB_SOMEONE, NULL, "gimp-portrait",
    N_("Someone from another photo"),
    N_("Choose the photo, then click on who you want") },
  { JOB_PAGE, "split", "gimp-split",
    N_("Split screens and collages"),
    N_("Two to nine photos on one page, also torn, as a comic or a heart") },
  { JOB_END }
};

static const Job studio_photo_jobs[] =
{
  { JOB_REMOVE_BACKGROUND, "select-subject", "gimp-tool-foreground-select",
    N_("Remove the background"),
    N_("One click: finds the main subject and hides everything else") },
  { JOB_PAGE, "adjust", "gimp-tool-brightness-contrast",
    N_("Light and colors"), N_("Automatic, or one thing at a time") },
  { JOB_PAGE, "effects", "gimp-effects",
    N_("Filters and effects"), N_("Give it another look") },
  { JOB_PAGE, "retouch", "gimp-tool-heal",
    N_("Erase and repair"), N_("People, things, spots and shadows") },
  { JOB_PAGE, "portrait", "gimp-portrait",
    N_("Faces"), N_("Skin, eyes, teeth, makeup and hair") },
  { JOB_PAGE, "faces", "gimp-face-fun",
    N_("Fun Faces"), N_("Moods, and things to wear") },
  { JOB_PAGE, "cut-out", "gimp-tool-object-select",
    N_("Cut Out"), N_("Take a part of it, or change what is behind it") },
  { JOB_PAGE, "size", "gimp-tool-crop",
    N_("Crop & Size"), N_("Cut, turn and resize") },
  { JOB_END }
};

static const Job studio_background_jobs[] =
{
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0,
    gimp_studio_page_colors_new },
  { JOB_HEADING, NULL, NULL, N_("Painted") },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0,
    gimp_easy_backgrounds_new },
  { JOB_HEADING, NULL, NULL, N_("Patterns and pictures") },
  { JOB_WIDGET, NULL, NULL, NULL, NULL, NULL, NULL, 0,
    gimp_studio_backgrounds_new },
  { JOB_ACTION, "python-fu-backgrounds", GIMP_ICON_IMAGE,
    N_("Backgrounds"),
    N_("Snow, a village, flowers or shapes that fit every page") },
  { JOB_ACTION, "python-fu-free-pictures", "edit-find",
    N_("Free pictures"),
    N_("Search photos, museum art, textures and icons") },
  { JOB_HEADING, NULL, NULL, N_("Behind the person in a photo") },
  { JOB_REMOVE_BACKGROUND, "select-subject", "gimp-tool-foreground-select",
    N_("Remove the background"),
    N_("One click: finds the main subject and hides everything else") },
  { JOB_BLUR_BACKGROUND, NULL, "gimp-tool-blur",
    N_("Blur the background"), N_("Like with an expensive camera") },
  { JOB_NEW_BACKGROUND, NULL, GIMP_ICON_IMAGE,
    N_("Another background"), N_("A picture from your computer") },
  { JOB_END }
};

static const Job studio_ai_jobs[] =
{
  { JOB_ACTION, "python-fu-create-with-ai", "gimp-reimagine",
    N_("Create with AI"),
    N_("A poster, a card or a post, from your words and pictures") },
  { JOB_ACTION, "edit-ai-fill", "gimp-tool-bucket-fill",
    N_("AI Fill"),
    N_("Say or show with a picture what should be there, an AI draws it") },
  { JOB_ACTION, "edit-ask-qwen", "gimp-chat",
    N_("Ask Qwen"),
    N_("Say what should change. It uses the tools here, nothing is made up") },
  { JOB_PAGE, "reimagine", "gimp-reimagine",
    N_("Reimagine"), N_("The whole picture in another style") },
  { JOB_ACTION, "layers-make-editable", "gimp-tool-text",
    N_("Take a poster apart"),
    N_("Makes texts and layers out of a flat picture") },
  { JOB_ACTION, "dialogs-optional-features", "gimp-reimagine",
    N_("Optional features"),
    N_("Download the AI helpers you want, or remove them") },
  { JOB_ACTION, "python-fu-storage", "gimp-storage",
    N_("Storage"),
    N_("See what takes up room, delete templates or get them again") },
  { JOB_END }
};

static const Job studio_more_jobs[] =
{
  { JOB_PAGE, "share", "gimp-share",
    N_("Share"), N_("Borders, collages, and many photos at once") },
  { JOB_PAGE, "layers", "gimp-layers",
    N_("Arrange"), N_("Move, resize and merge the layers") },
  { JOB_ACTION, "python-fu-easy-edit", "gimp-tool-text",
    N_("Change words, pictures and colors"),
    N_("All of a design in one list, with new colors for all of it") },
  { JOB_ACTION, "image-template-from-photo", "gimp-photo-template",
    N_("Template from a photo"),
    N_("Photograph a card or a poster, then change its words") },
  { JOB_ACTION, "image-save-as-template", "gimp-templates",
    N_("Save as my template"),
    N_("To use it again, or to send it to the creator of GIMPCraft") },
  { JOB_ACTION, "python-fu-hue", "gimp-tool-hue-saturation",
    N_("Hue"),
    N_("Turns all colors at once, like from blue to green") },
  { JOB_ACTION, "image-pixel-check", "gimp-tool-align",
    N_("Check every edge"),
    N_("Finds lines and gaps you may have missed, and fixes them") },
  { JOB_ACTION, "dialogs-action-search", "edit-find",
    N_("Find Anything"),
    N_("Type what you want to do. All tools and effects can be found here") },
  { JOB_ACTION, "python-fu-storage", "gimp-storage",
    N_("Storage"),
    N_("See what takes up room, delete templates or get them again") },
  { JOB_HEADING, NULL, NULL, N_("Language") },
  { JOB_LANGUAGE },
  { JOB_END }
};

static const StudioTab studio_tabs[] =
{
  { "studio-templates",  "gimp-templates",        N_("Templates"), TRUE },
  { "studio-elements",   "gimp-elements",         N_("Elements") },
  { "studio-text",       "gimp-tool-text",        N_("Text") },
  { "studio-uploads",    "gimp-pictures",         N_("Pictures"),  TRUE },
  { "studio-photo",      "gimp-tool-brightness-contrast",
    N_("Edit Photo") },
  { "studio-background", "gimp-background", N_("Background") },
  { "draw",              "gimp-tool-paintbrush",  N_("Draw") },
  { "studio-ai",         "gimp-reimagine",        N_("AI") },
  { "studio-more",       "gimp-more",             N_("More"),      TRUE }
};

static const Page pages[] =
{
  { "start",   "go-home",          N_("Start"),
    N_("What do you want to work on?"), start_jobs },
  { "design",  "gimp-collage",     N_("Design"),
    N_("Posters, cards and posts"), design_jobs },
  { "adjust",  "gimp-tool-brightness-contrast", N_("Adjust"),
    N_("Better light and colors"), adjust_jobs },
  { "portrait", "gimp-portrait",   N_("Portrait"),
    N_("One click for each. Everything can be changed or taken away later."),
    portrait_jobs },
  { "faces",   "gimp-face-fun",    N_("Fun Faces"),
    N_("Click on what you like. Several work together."), face_jobs },
  { "effects", "gimp-effects",     N_("Looks"),
    N_("Give it another look"), effect_jobs },
  { "reimagine", "gimp-reimagine", N_("Reimagine"),
    N_("An AI draws a layer again, in another style or as you describe it"),
    reimagine_jobs },
  { "retouch", "gimp-tool-heal",   N_("Retouch"),
    N_("Repair and clean up"), retouch_jobs },
  { "cut-out", "gimp-tool-object-select", N_("Cut Out"),
    N_("Separate something from the rest, or change what is behind it"), cut_out_jobs },
  { "size",    "gimp-tool-crop",   N_("Crop & Size"),
    N_("Cut, turn and resize"), size_jobs },
  { "split",   "gimp-split",       N_("Split"),
    N_("Several photos on one page"), split_jobs },
  { "text",    "gimp-tool-text",   N_("Text"),
    N_("Click on a style and type. If a text is chosen, it gets the style."),
    text_jobs },
  { "stickers", "gimp-tool-shape", N_("Stickers"),
    N_("Click on one, then drag it to its place"), sticker_jobs },
  { "draw",    "gimp-tool-paintbrush", N_("Draw"),
    N_("Paint with a color"), draw_jobs },
  { "share",   "gimp-share",       N_("Share"),
    N_("Get it ready for others"), share_jobs },
  { "layers",  "gimp-layers",      N_("Arrange"),
    N_("Move, resize and merge the layers. The list is always on the right."),
    layer_jobs },

  { "studio-templates",  NULL, N_("Templates"),  NULL,
    studio_templates_jobs,  TRUE },
  { "studio-elements",   NULL, N_("Elements"),   NULL,
    studio_elements_jobs,   TRUE },
  { "studio-text",       NULL, N_("Text"),       NULL,
    studio_text_jobs,       TRUE },
  { "studio-uploads",    NULL, N_("Pictures"),   NULL,
    studio_uploads_jobs,    TRUE },
  { "studio-photo",      NULL, N_("Edit Photo"),
    N_("Everything can be changed or taken away later."),
    studio_photo_jobs,      TRUE },
  { "studio-background", NULL, N_("Background"),
    N_("A color for the whole page"),
    studio_background_jobs, TRUE },
  { "studio-ai",         NULL, N_("AI"),
    N_("On your computer. Your pictures are not sent anywhere."),
    studio_ai_jobs,         TRUE },
  { "studio-more",       NULL, N_("More"),       NULL,
    studio_more_jobs,       TRUE }
};

static const PageTip page_tips[] =
{
  { "adjust",
    N_("Start here with most photos: click on a small picture, then move \"How much\"."),
    N_("A little is often enough. Hold \"Before\" at the top to compare with the "
       "photo as it was. Nothing is lost: Undo goes back step by step.") },
  { "portrait",
    N_("The faces are found for you. One click is enough, then make it weaker."),
    N_("If it did not catch everything, open the card and paint over what is "
       "missing. With several people you can choose who it is for.") },
  { "effects",
    N_("A look changes all of the photo. Try several, only the last one stays."),
    NULL },
  { "retouch",
    N_("For small things paint a little over their edge, also over their shadow."),
    N_("\"Remove something small\" continues what is around it and is quick. "
       "\"Remove a person\" is for large things. \"AI Fill\" is "
       "the only one that lets an AI draw something new.") },
  { "cut-out",
    N_("Select the person or thing first, then choose what happens to the rest."),
    N_("\"Remove the background\" does both at once. Is an edge not right? Paint "
       "over it, and hold Ctrl to take away what is too much.") },
  { "size",
    N_("Cut the edges before you change the size: small photos can't get sharp "
       "again."), NULL },
  { "text",
    N_("A text stays a text. Click on it later to change the words or the color."),
    NULL },
  { "layers",
    N_("If nothing happens when you paint or move, another layer is chosen. Look "
       "which one is marked on the right."), NULL }
};

static const guint32 background_colors[] =
{
  0xffffff, 0xf3e9dc, 0xf7d6dc, 0xdcd2ee, 0xcfe3f2, 0xd5e8d4,
  0x1c1c1e, 0x7d8590, 0xc25b6e, 0x5a4a8a, 0x2f5f8f, 0x4d7a5a
};

static const guint32 colors[] =
{
  0x000000, 0x5f6368, 0xffffff, 0xd93025, 0xf57c00, 0xfbc02d,
  0x2e7d32, 0x00acc1, 0x1a73e8, 0x5e35b1, 0xd81b60, 0x795548
};


/*  local function prototypes  */

static void   easy_panel_open_page        (EasyPanel   *panel,
                                           const gchar *page);
static void   easy_panel_click_selects    (EasyPanel   *panel);
static void   easy_panel_studio_back      (GtkWidget   *button,
                                           EasyPanel   *panel);
static void   easy_panel_cut_out_selected (GimpImage *image,
                                           EasyPanel *panel);


/*  private functions  */

static GimpAction *
easy_find_action (Gimp        *gimp,
                  const gchar *name)
{
  GAction *action = g_action_map_lookup_action (G_ACTION_MAP (gimp->app), name);

  return GIMP_IS_ACTION (action) ? GIMP_ACTION (action) : NULL;
}

/*  "Remove it" is in the panel, the other next steps would only confuse  */
static void
easy_panel_set_quiet (EasyPanel *panel,
                      GimpImage *image)
{
  if (image == panel->quiet)
    return;

  if (panel->quiet)
    gimp_selection_bar_set_quiet (panel->quiet, FALSE);

  g_set_weak_pointer (&panel->quiet, image);

  if (image)
    gimp_selection_bar_set_quiet (image, TRUE);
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

  /*  the bar on the picture can turn "Add" into "Reduce"  */
  if (panel->current && ! g_strcmp0 (panel->current->option, "operation"))
    panel->current = NULL;

  easy_panel_set_quiet (panel,
                        panel->current &&
                        panel->current->type == JOB_REMOVE_PERSON ?
                        gimp_context_get_image (panel->context) : NULL);

  for (list = panel->cards; list; list = g_list_next (list))
    {
      GtkWidget       *card   = list->data;
      const Job       *job    = g_object_get_data (G_OBJECT (card), "job");
      GtkWidget       *text   = g_object_get_data (G_OBJECT (card), "text");
      GtkWidget       *extra  = g_object_get_data (G_OBJECT (card), "extra");
      GtkStyleContext *style  = gtk_widget_get_style_context (card);
      gboolean         active = ! g_strcmp0 (job->name, tool);

      /*  several jobs can use the same tool, with other settings  */
      if (panel->current)
        active = (job == panel->current);
      else if (job->type == JOB_TEXT || job->type == JOB_REMOVE_PERSON)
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

      if (extra)
        gtk_widget_set_visible (extra, active);
    }
}

static void
easy_panel_cut_out_stop (EasyPanel *panel)
{
  g_clear_handle_id (&panel->cut_out_id, g_source_remove);

  if (panel->cut_out)
    {
      g_signal_handlers_disconnect_by_func (panel->cut_out,
                                            easy_panel_cut_out_selected,
                                            panel);
      g_clear_weak_pointer (&panel->cut_out);
    }

  g_clear_weak_pointer (&panel->cut_out_layer);
  g_clear_object (&panel->cut_out_file);
  g_clear_object (&panel->cut_out_color);
  panel->cut_out_job = NULL;
}

/*  Shows the whole picture after its size has changed  */
static void
easy_panel_show_all_of_it (EasyPanel *panel)
{
  GimpAction *action = easy_find_action (panel->gimp, "view-zoom-fit-in");

  if (action)
    gimp_action_activate (action);
}

/*  A picture as a layer for the image, which is not added yet  */
static GimpLayer *
easy_panel_load_layer (EasyPanel *panel,
                       GimpImage *image,
                       GFile     *file)
{
  GimpPDBStatusType  status;
  GError            *error = NULL;
  GimpLayer         *layer = NULL;
  GList             *layers;

  layers = file_open_layers (panel->gimp, panel->context, NULL,
                             image, TRUE, FALSE,
                             file, GIMP_RUN_NONINTERACTIVE, NULL,
                             &status, &error);

  if (layers)
    layer = layers->data;
  else if (error)
    gimp_message (panel->gimp, G_OBJECT (panel->box), GIMP_MESSAGE_ERROR,
                  _("This picture could not be opened: %s"), error->message);

  g_clear_error (&error);
  g_list_free (layers);

  return layer;
}

/*  The changed background is on top of the photo, and it has a hole where the
 *  subject is. So the subject can only be found, or worked on, in the photo.
 */
static void
easy_panel_select_subject_layer (GimpImage *image)
{
  GimpLayer *photo = gimp_image_get_photo (image);

  if (photo)
    {
      GList *layers = g_list_prepend (NULL, photo);

      gimp_image_set_selected_layers (image, layers);
      g_list_free (layers);
    }
}

/*  While a text is drawn the program is busy, and keeps its tool  */
static gboolean
easy_panel_move_idle (gpointer data)
{
  EasyPanel    *panel = data;
  GimpToolInfo *move  = gimp_get_tool_info (panel->gimp, "gimp-move-tool");

  panel->move_id = 0;

  /*  the text, wherever it is dragged, and never the photo  */
  if (move)
    {
      g_object_set (move->tool_options, "move-current", TRUE, NULL);
      gimp_context_set_tool (panel->context, move);
    }

  return G_SOURCE_REMOVE;
}

/*  So that it can be dragged right away  */
static void
easy_panel_choose_text (EasyPanel *panel,
                        GimpImage *image)
{
  GList *list;

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    if (gimp_item_is_text_layer (list->data) && gimp_item_get_visible (list->data))
      {
        GList *layers = g_list_prepend (NULL, list->data);

        gimp_image_set_selected_layers (image, layers);
        g_list_free (layers);

        if (! panel->move_id)
          panel->move_id = g_idle_add (easy_panel_move_idle, panel);
        return;
      }

  easy_panel_select_subject_layer (image);
}

/*  What can be seen through @mask. A soft edge ends somewhere far away in what
 *  nobody can see
 */
static gboolean
easy_panel_get_seen (GimpLayerMask *mask,
                     gint          *x,
                     gint          *y,
                     gint          *width,
                     gint          *height)
{
  GeglBuffer         *buffer = gimp_drawable_get_buffer (GIMP_DRAWABLE (mask));
  GeglBufferIterator *iter;
  gint                x1     = G_MAXINT;
  gint                y1     = G_MAXINT;
  gint                x2     = -1;
  gint                y2     = -1;
  gint                margin;

  iter = gegl_buffer_iterator_new (buffer, NULL, 0, babl_format ("Y u8"),
                                   GEGL_ACCESS_READ, GEGL_ABYSS_NONE, 1);

  while (gegl_buffer_iterator_next (iter))
    {
      const guchar        *data = iter->items[0].data;
      const GeglRectangle *roi  = &iter->items[0].roi;

      for (gint row = 0; row < roi->height; row++, data += roi->width)
        {
          gint first = 0;
          gint last  = roi->width - 1;

          while (first <= last && data[first] < 10)
            first++;
          if (first > last)
            continue;
          while (data[last] < 10)
            last--;

          x1 = MIN (x1, roi->x + first);
          x2 = MAX (x2, roi->x + last);
          y1 = MIN (y1, roi->y + row);
          y2 = MAX (y2, roi->y + row);
        }
    }

  if (x2 < 0)
    return FALSE;

  /*  the finer edges, which come later, may need a little more  */
  margin  = 1 + MAX (x2 - x1, y2 - y1) / 50;

  *x      = MAX (0, x1 - margin);
  *y      = MAX (0, y1 - margin);
  *width  = MIN (gegl_buffer_get_width  (buffer), x2 + 1 + margin) - *x;
  *height = MIN (gegl_buffer_get_height (buffer), y2 + 1 + margin) - *y;

  return TRUE;
}

/*  The subject is selected now, or it was cut out before  */
static void
easy_panel_trim_layer (EasyPanel *panel,
                       GimpLayer *layer)
{
  gint x, y, width, height;

  if (gimp_layer_get_mask (layer) &&
      easy_panel_get_seen (gimp_layer_get_mask (layer),
                           &x, &y, &width, &height))
    {
      gimp_item_resize (GIMP_ITEM (layer), panel->context,
                        GIMP_FILL_TRANSPARENT, width, height, -x, -y);
      gimp_layer_set_edit_mask (layer, FALSE);
    }
}

/*  Not the photo at the bottom, which is the page then  */
static void
easy_panel_trim_picture (EasyPanel *panel,
                         GimpImage *image)
{
  GList *layers = gimp_image_get_selected_layers (image);

  if (layers && ! layers->next && layers->data !=
      g_list_last (gimp_image_get_layer_iter (image))->data)
    {
      easy_panel_trim_layer (panel, layers->data);

      if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
        gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

      easy_panel_click_selects (panel);
    }
}

/*  The subject can be moved then, and the place where it was is filled  */
static void
easy_panel_grab (EasyPanel *panel,
                 GimpImage *image)
{
  GimpAction *copy   = easy_find_action (panel->gimp, "layers-via-copy");
  GimpAction *fill   = easy_find_action (panel->gimp, "edit-remove-object");
  GList      *layers = gimp_image_get_selected_layers (image);
  GimpLayer  *photo;
  GimpLayer  *subject;
  GimpItem   *selection;
  GList      *list;

  if (! copy || ! layers || layers->next)
    return;

  photo     = layers->data;
  selection = gimp_item_duplicate (GIMP_ITEM (gimp_image_get_mask (image)),
                                   GIMP_TYPE_CHANNEL);
  g_object_ref_sink (selection);

  gimp_action_activate (copy);

  layers  = gimp_image_get_selected_layers (image);
  subject = layers ? layers->data : NULL;

  if (subject && subject != photo)
    {
      gimp_item_rename (GIMP_ITEM (subject), _("Subject"), NULL);

      if (fill)
        {
          /*  this goes on in the background, and clears the selection  */
          gimp_channel_select_channel (gimp_image_get_mask (image),
                                       C_("undo-type", "Grab the Subject"),
                                       GIMP_CHANNEL (selection), 0, 0,
                                       GIMP_CHANNEL_OP_REPLACE,
                                       FALSE, 0.0, 0.0);

          list = g_list_prepend (NULL, photo);
          gimp_image_set_selected_layers (image, list);
          g_list_free (list);

          gimp_action_activate (fill);
        }

      list = g_list_prepend (NULL, subject);
      gimp_image_set_selected_layers (image, list);
      g_list_free (list);

      easy_panel_click_selects (panel);
    }

  g_object_unref (selection);
  gimp_image_flush (image);
}

static void
easy_panel_cut_out_finish (EasyPanel *panel,
                           GimpImage *image)
{
  GimpAction *action;
  GimpLayer  *layer;

  switch (panel->cut_out_job->type)
    {
    case JOB_REMOVE_BACKGROUND:
      action = easy_find_action (panel->gimp, "layers-mask-from-selection");
      layer  = gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BACKGROUND);

      gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                                   _("Remove the background"));

      /*  the one that was put there before  */
      if (layer)
        {
          gimp_image_remove_layer (image, layer, TRUE, NULL);
          easy_panel_select_subject_layer (image);
        }

      if (action)
        gimp_action_activate (action);

      /*  a picture on a page is moved next, by what can be seen of it  */
      if (panel->studio)
        easy_panel_trim_picture (panel, image);

      gimp_image_undo_group_end (image);
      gimp_image_flush (image);
      return;

    case JOB_BLUR_BACKGROUND:
      gimp_image_blur_background (image, GIMP_BACKGROUND_BLUR_DEFAULT);
      break;

    case JOB_NEW_BACKGROUND:
      layer = easy_panel_load_layer (panel, image, panel->cut_out_file);
      if (layer)
        gimp_image_replace_background (image, panel->context, layer);
      break;

    case JOB_BACKGROUND_COLORS:
      gimp_image_color_background (image, panel->cut_out_color);
      break;

    case JOB_COLOR_POP:
      gimp_image_color_pop (image);
      break;

    case JOB_SOMEONE:
      {
        GimpToolInfo *tool = gimp_get_tool_info (panel->gimp, "gimp-move-tool");

        GList        *layers;

        action = easy_find_action (panel->gimp, "layers-mask-from-selection");
        layers = gimp_image_get_selected_layers (image);
        layer  = layers ? layers->data : NULL;

        if (! layer || ! action)
          return;

        gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                                     _("Someone from another photo"));
        gimp_action_activate (action);

        /*  the frame of the next tool fits to the person, and moves all of it  */
        easy_panel_trim_layer (panel, layer);

        if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
          gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

        gimp_image_undo_group_end (image);
        gimp_image_flush (image);

        if (tool)
          {
            g_object_set (tool->tool_options, "move-current", FALSE, NULL);
            gimp_context_set_tool (panel->context, tool);
          }
      }
      return;

    case JOB_FRONT:
      if (gimp_image_bring_to_front (image))
        easy_panel_choose_text (panel, image);
      gimp_image_flush (image);
      return;

    case JOB_STICKER:
      gimp_image_make_sticker (image);
      gimp_image_flush (image);
      return;

    case JOB_SCENE:
      if (! gimp_image_set_scene (image, panel->cut_out_job->value))
        gimp_message_literal (panel->gimp,
                              G_OBJECT (gimp_context_get_display (panel->context)),
                              GIMP_MESSAGE_INFO,
                              _("There is no room next to the person. Choose a photo "
                                "in which the person is smaller, or make the "
                                "picture larger first."));
      gimp_easy_select_photo (image);
      gimp_image_flush (image);
      return;

    case JOB_GRAB:
      easy_panel_grab (panel, image);
      return;

    default:
      break;
    }

  easy_panel_select_subject_layer (image);
  gimp_image_flush (image);
}

/*  Finds the subject first, if nothing was chosen  */
static void
easy_panel_cut_out_start (EasyPanel *panel,
                          const Job *job,
                          GFile     *file,
                          GeglColor *color)
{
  GimpImage  *image  = gimp_context_get_image (panel->context);
  GimpAction *action = easy_find_action (panel->gimp, "select-subject");
  GList      *layers;

  /*  the subject of another picture is on its way  */
  if (panel->cut_out && image == panel->cut_out &&
      gimp_progress_is_active (GIMP_PROGRESS (gimp_context_get_display (panel->context))))
    {
      gimp_message_literal (panel->gimp,
                            G_OBJECT (gimp_context_get_display (panel->context)),
                            GIMP_MESSAGE_INFO,
                            _("One moment, the last picture is still being cut out."));
      return;
    }

  easy_panel_cut_out_stop (panel);

  if (! image)
    return;

  /*  what was clicked before is selected first, and is not taken for the subject  */
  gimp_select_search_finish ();

  gimp_easy_select_photo (image);

  if ((job->type != JOB_REMOVE_BACKGROUND && job->type != JOB_GRAB) ||
      gimp_image_find_photo_job (image, GIMP_PHOTO_JOB_BACKGROUND))
    easy_panel_select_subject_layer (image);

  panel->cut_out_job = job;
  g_set_object (&panel->cut_out_file,  file);
  g_set_object (&panel->cut_out_color, color);

  if (job->type != JOB_REMOVE_BACKGROUND &&
      ((job->type != JOB_GRAB &&
        gimp_image_photo_is_cut_out (image)) ||
       ((job->type == JOB_COLOR_POP || job->type == JOB_FRONT ||
         job->type == JOB_STICKER   || job->type == JOB_SCENE) &&
        gimp_image_has_subject (image)) ||
       ! gimp_channel_is_empty (gimp_image_get_mask (image))))
    {
      easy_panel_cut_out_finish (panel, image);
      easy_panel_cut_out_stop (panel);
    }
  else if (action)
    {
      layers = gimp_image_get_selected_layers (image);

      g_set_weak_pointer (&panel->cut_out, image);
      g_set_weak_pointer (&panel->cut_out_layer,
                          layers && ! layers->next ? layers->data : NULL);
      g_signal_connect_after (image, "mask-changed",
                              G_CALLBACK (easy_panel_cut_out_selected),
                              panel);
      gimp_action_activate (action);
    }
}

static void
easy_panel_select_layer (GimpImage *image,
                         GimpLayer *layer)
{
  GList *layers = g_list_prepend (NULL, layer);

  gimp_image_set_selected_layers (image, layers);
  g_list_free (layers);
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
      GimpLayer *layer  = panel->cut_out_layer;
      GList     *chosen = g_list_copy (gimp_image_get_selected_layers (image));
      gboolean   other  = (layer && ! g_list_find (chosen, layer) &&
                           gimp_item_is_attached (GIMP_ITEM (layer)));

      /*  something else was chosen while it took its time  */
      if (other)
        easy_panel_select_layer (image, layer);

      easy_panel_cut_out_finish (panel, image);

      if (other)
        {
          gimp_image_set_selected_layers (image, chosen);
          gimp_image_flush (image);
        }

      g_list_free (chosen);
    }

  easy_panel_cut_out_stop (panel);

  return G_SOURCE_REMOVE;
}

static void
easy_panel_cut_out_selected (GimpImage *image,
                             EasyPanel *panel)
{
  /*  The edge of what was selected before got finer, see
   *  gimpimage-select-search.c. That is not a choice of the user.
   */
  if (! gimp_image_undo_is_enabled (image))
    return;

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

  gimp_easy_select_photo (image);

  panel->current = job;

  if (job->option)
    g_object_set (tool_info->tool_options, job->option, job->value, NULL);

  /*  the brush, not the rectangle  */
  if (! strcmp (job->name, "gimp-paint-select-tool"))
    g_object_set (tool_info->tool_options, "mode", 0, NULL);

  /*  what is moved keeps its colors, only what was around it fits in  */
  if (! strcmp (job->name, "gimp-content-move-tool"))
    g_object_set (tool_info->tool_options,
                  "adaptation", 0.1,
                  "onto-layer", TRUE,
                  NULL);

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
easy_panel_background_chosen (GSList   *files,
                              gpointer  data)
{
  EasyPanel *panel = data;

  easy_panel_cut_out_start (panel, panel->files_job, files->data, NULL);
}

static void
easy_panel_background_color (GeglColor *color,
                             gpointer   data)
{
  static const Job job = { JOB_BACKGROUND_COLORS };

  easy_panel_cut_out_start (data, &job, NULL, color);
}

static void
easy_panel_fill_chosen (GSList   *files,
                        gpointer  data)
{
  EasyPanel *panel = data;
  GimpImage *image = gimp_context_get_image (panel->context);
  GimpLayer *layer;

  if (! image || gimp_channel_is_empty (gimp_image_get_mask (image)))
    return;

  layer = easy_panel_load_layer (panel, image, files->data);

  if (layer)
    {
      gimp_image_fill_with_picture (image, panel->context, layer);
      gimp_image_flush (image);
    }
}

/*  The pixels of a picture from a file, without adding it to the image  */
static GeglBuffer *
easy_panel_load_buffer (EasyPanel *panel,
                        GimpImage *image,
                        GFile     *file)
{
  GimpLayer  *layer  = easy_panel_load_layer (panel, image, file);
  GeglBuffer *buffer = NULL;

  if (layer)
    {
      g_object_ref_sink (layer);
      buffer = g_object_ref (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)));
      g_object_unref (layer);
    }

  return buffer;
}

/*  In the photo where nobody stands, but not half outside of it  */
static gint
easy_panel_find_space (GimpImage *image,
                       gint       width)
{
  gint    image_width = gimp_image_get_width (image);
  gint    n_faces     = gimp_image_get_n_faces (image);
  gdouble best        = -1.0;
  gint    place       = (image_width - width) / 2;
  gint    i, j;

  if (! n_faces || width >= image_width)
    return place;

  for (i = 0; i <= 20; i++)
    {
      gint    x     = (image_width - width) * i / 20;
      gdouble space = image_width;

      for (j = 0; j < n_faces; j++)
        {
          GimpFaceFrame frame;

          gimp_face_get_frame (gimp_image_get_face (image, j), &frame);
          space = MIN (space, fabs (x + width / 2.0 - frame.x));
        }

      /*  a little better in the middle  */
      space -= 0.05 * fabs (x + width / 2.0 - image_width / 2.0);

      if (space > best)
        {
          best  = space;
          place = x;
        }
    }

  return place;
}

/*  Puts them on top of the photo, as large as the people there  */
static void
easy_panel_add_someone (const GimpEasySomeone *someone,
                        gpointer               data)
{
  EasyPanel     *panel   = data;
  GimpImage     *image   = gimp_context_get_image (panel->context);
  GimpToolInfo  *tool    = gimp_get_tool_info (panel->gimp, "gimp-move-tool");
  GimpLayer     *layer;
  GimpLayerMask *mask;
  GList         *layers;
  gdouble        face    = 0.0;
  gdouble        scale;
  gint           image_width, image_height;
  gint           width, height;
  gint           n_faces;
  gint           i, x, y;

  if (! image)
    return;

  gimp_set_busy (panel->gimp);

  image_width  = gimp_image_get_width  (image);
  image_height = gimp_image_get_height (image);
  width        = gegl_buffer_get_width  (someone->colors);
  height       = gegl_buffer_get_height (someone->colors);
  n_faces      = gimp_image_get_n_faces (image);

  for (i = 0; i < n_faces; i++)
    face += gimp_image_get_face_size (image, i) / n_faces;

  scale = 0.75 * image_height / height;

  if (face > 0.0 && someone->face_size > 0.0)
    scale = MAX (face / someone->face_size, 0.15 * image_height / height);

  scale  = MIN (scale, 1.02 * image_height / height);
  scale  = MIN (scale, 0.95 * image_width  / width);
  width  = MAX (1, (gint) RINT (width  * scale));
  height = MAX (1, (gint) RINT (height * scale));

  x = easy_panel_find_space (image, width);
  y = image_height - height;

  /*  who is seen down to the shoes stands in the photo, not on its edge  */
  if (! someone->is_cut_off && y > 0)
    y -= MIN (y, image_height * 3 / 100);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               _("Someone from another photo"));

  if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
    gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

  gimp_image_make_rgb (image);

  layer = gimp_layer_new_from_gegl_buffer (someone->colors, image,
                                           gimp_image_get_layer_format (image,
                                                                        TRUE),
                                           _("Someone from another photo"),
                                           GIMP_OPACITY_OPAQUE,
                                           gimp_image_get_default_new_layer_mode (image),
                                           NULL);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_STICKER);
  gimp_image_add_layer (image, layer, NULL, 0, TRUE);

  mask = gimp_layer_create_mask (layer, GIMP_ADD_MASK_WHITE, NULL);
  gimp_gegl_buffer_copy (someone->mask, NULL, GEGL_ABYSS_NONE,
                         gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)), NULL);
  gimp_layer_add_mask (layer, mask, FALSE, TRUE, NULL);
  gimp_layer_set_edit_mask (layer, FALSE);

  gimp_item_scale (GIMP_ITEM (layer), width, height, x, y,
                   GIMP_INTERPOLATION_LOHALO, NULL);

  gimp_image_undo_group_end (image);

  layers = g_list_prepend (NULL, layer);
  gimp_image_set_selected_layers (image, layers);
  g_list_free (layers);
  gimp_image_flush (image);

  /*  now it can be dragged, or made larger at its corners  */
  if (tool)
    {
      g_object_set (tool->tool_options, "move-current", FALSE, NULL);
      gimp_context_set_tool (panel->context, tool);
    }

  gimp_unset_busy (panel->gimp);
}

/*  Only the person or the thing in this picture, on top of the photo  */
static void
easy_panel_someone_chosen (GSList   *files,
                           gpointer  data)
{
  EasyPanel  *panel  = data;
  GimpImage  *image  = gimp_context_get_image (panel->context);
  GimpAction *action = easy_find_action (panel->gimp, "select-subject");
  GimpLayer  *layer;
  GList      *layers;
  gdouble     scale;
  gint        width, height;

  if (image && gimp_object_finder_is_available ())
    {
      GeglBuffer *photo;

      gimp_set_busy (panel->gimp);
      photo = easy_panel_load_buffer (panel, image, files->data);
      gimp_unset_busy (panel->gimp);

      if (photo)
        {
          gimp_easy_someone_choose (panel->box, photo,
                                    easy_panel_add_someone, panel);
          g_object_unref (photo);
        }
      return;
    }

  /*  without the network, the largest person is taken  */
  if (! image || ! action)
    return;

  easy_panel_cut_out_stop (panel);
  layer = easy_panel_load_layer (panel, image, files->data);

  if (! layer)
    return;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               _("Someone from another photo"));

  if (! gimp_channel_is_empty (gimp_image_get_mask (image)))
    gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);

  width  = gimp_item_get_width  (GIMP_ITEM (layer));
  height = gimp_item_get_height (GIMP_ITEM (layer));
  scale  = MIN ((gdouble) gimp_image_get_width  (image) / width,
                (gdouble) gimp_image_get_height (image) / height);
  width  = MAX (1, (gint) RINT (width  * scale));
  height = MAX (1, (gint) RINT (height * scale));

  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_STICKER);
  gimp_image_add_layer (image, layer, NULL, 0, TRUE);
  gimp_item_scale (GIMP_ITEM (layer), width, height,
                   (gimp_image_get_width (image) - width) / 2,
                   gimp_image_get_height (image) - height,
                   GIMP_INTERPOLATION_LOHALO, NULL);

  gimp_image_undo_group_end (image);

  layers = g_list_prepend (NULL, layer);
  gimp_image_set_selected_layers (image, layers);
  g_list_free (layers);
  gimp_image_flush (image);

  panel->cut_out_job = panel->files_job;
  g_set_weak_pointer (&panel->cut_out, image);
  g_signal_connect_after (image, "mask-changed",
                          G_CALLBACK (easy_panel_cut_out_selected),
                          panel);
  gimp_action_activate (action);
}

static void
easy_panel_match_chosen (GSList   *files,
                         gpointer  data)
{
  EasyPanel  *panel = data;
  GimpImage  *image = gimp_context_get_image (panel->context);
  GeglBuffer *other;
  gchar      *name;

  if (! image)
    return;

  gimp_set_busy (panel->gimp);

  other = easy_panel_load_buffer (panel, image, files->data);

  if (other)
    {
      name = g_path_get_basename (gimp_file_get_utf8_name (files->data));
      gimp_image_match_colors (image, other, name);
      g_free (name);
      g_object_unref (other);

      gimp_easy_select_photo (image);
      gimp_image_flush (image);
    }

  gimp_unset_busy (panel->gimp);
}

static void
easy_panel_better_face_done (EasyPanel *panel)
{
  GimpImage *image = gimp_context_get_image (panel->context);

  if (image)
    {
      gimp_easy_select_photo (image);
      gimp_image_flush (image);
    }
}

static void
easy_panel_better_face_chosen (GSList   *files,
                               gpointer  data)
{
  EasyPanel          *panel = data;
  GimpImage          *image = gimp_context_get_image (panel->context);
  GimpBestFaces      *faces;
  GtkWidget          *progress;
  GSList             *list;
  const gchar        *text   = NULL;
  GimpBestFaceResult  result = GIMP_BEST_FACE_NO_FACE;
  gint                n      = g_slist_length (files);
  gint                n_good = 0;
  gint                i      = 0;

  if (! image)
    return;

  progress = gimp_easy_progress_new (panel->box, _("Looking for the same faces"));
  if (n > 3)
    gimp_easy_progress_add_stop (progress, _("Enough, show me these"));
  gimp_easy_progress_set (progress, 0.02, _("In your photo"));
  gimp_set_busy (panel->gimp);

  faces = gimp_best_faces_new (image);

  if (gimp_best_faces_get_n_faces (faces) > 0)
    for (list = files; list; list = g_slist_next (list), i++)
      {
        GeglBuffer *shot;
        GFile      *own  = gimp_image_get_any_file (image);
        gchar      *what = g_strdup_printf (_("Shot %d of %d"), i + 1, n);

        gimp_easy_progress_set (progress, (i + 0.5) / n, what);
        g_free (what);

        if (gimp_easy_progress_is_stopped (progress))
          break;

        /*  a whole folder has the photo itself too  */
        if (n > 1 && own && g_file_equal (own, list->data))
          continue;

        shot = easy_panel_load_buffer (panel, image, list->data);

        if (shot)
          {
            GimpBestFaceResult r = gimp_best_faces_add_shot (faces, shot,
                                                             list->data);

            if (r == GIMP_BEST_FACE_DONE)
              n_good++;
            result = r;
            g_object_unref (shot);
          }
      }

  gimp_unset_busy (panel->gimp);
  gtk_widget_destroy (progress);

  if (n_good)
    {
      gimp_easy_best_face_choose (panel->box, faces,
                                  G_CALLBACK (easy_panel_better_face_done),
                                  panel);
      return;
    }

  if (gimp_best_faces_get_n_faces (faces) == 0)
    text = _("No face was found in this photo.");
  else if (result == GIMP_BEST_FACE_OTHER_SCENE)
    text = _("These photos do not show the same moment. Choose other shots "
             "from the same series, taken from the same place.");
  else
    text = _("Nobody of your photo was found at the same place in the others.");

  gimp_best_faces_free (faces);

  gimp_message_literal (panel->gimp, G_OBJECT (panel->box),
                        GIMP_MESSAGE_INFO, text);
}

static void
easy_panel_straighten (EasyPanel *panel,
                       GimpImage *image)
{
  gdouble  angle;
  gboolean found;

  gimp_set_busy (panel->gimp);

  found = gimp_image_find_tilt (image, &angle);

  if (found && ABS (angle) >= 0.15)
    {
      gimp_image_straighten (image, panel->context, angle);
      gimp_steps_record (image, GIMP_STEP_STRAIGHTEN, _("Straighten"), "%d", 1);
      gimp_image_flush (image);
      easy_panel_show_all_of_it (panel);
    }

  gimp_unset_busy (panel->gimp);

  if (! found)
    gimp_message_literal (panel->gimp, G_OBJECT (panel->box),
                          GIMP_MESSAGE_INFO,
                          _("No clear horizon or wall was found. Use \"Crop\" "
                            "and drag outside of the frame to turn the photo."));
  else if (ABS (angle) < 0.15)
    gimp_message_literal (panel->gimp, G_OBJECT (panel->box),
                          GIMP_MESSAGE_INFO,
                          _("This photo is straight already."));
}

static void
easy_panel_card_clicked (GtkWidget *card,
                         EasyPanel *panel)
{
  const Job  *job   = g_object_get_data (G_OBJECT (card), "job");
  GimpImage  *image = gimp_context_get_image (panel->context);
  GimpAction *action;

  easy_panel_cut_out_stop (panel);

  switch (job->type)
    {
    case JOB_PAGE:
      easy_panel_open_page (panel, job->name);
      return;

    case JOB_TOOL:
    case JOB_TEXT:
    case JOB_REMOVE_PERSON:
      easy_panel_choose_tool (panel, job);
      return;

    case JOB_BLUR_BACKGROUND:
      /*  it is blurred already, so only take the recommended amount again  */
      if (image && gimp_image_get_background_blur (image) >= 0.0 &&
          gimp_channel_is_empty (gimp_image_get_mask (image)))
        {
          gimp_image_set_background_blur (image, GIMP_BACKGROUND_BLUR_DEFAULT,
                                          TRUE);
          gimp_image_flush (image);
          return;
        }
      easy_panel_cut_out_start (panel, job, NULL, NULL);
      return;

    case JOB_REMOVE_BACKGROUND:
    case JOB_COLOR_POP:
    case JOB_FRONT:
    case JOB_STICKER:
      easy_panel_cut_out_start (panel, job, NULL, NULL);
      return;

    case JOB_SCENE:
      if (gimp_scene_needs_subject (job->value))
        {
          easy_panel_cut_out_start (panel, job, NULL, NULL);
        }
      else if (image)
        {
          gimp_image_set_scene (image, job->value);
          gimp_easy_select_photo (image);
          gimp_image_flush (image);
        }
      return;

    case JOB_STRAIGHTEN:
      if (image)
        easy_panel_straighten (panel, image);
      return;

    case JOB_MATCH_COLORS:
      gimp_easy_choose_picture (card, _("Choose a photo with colors you like"),
                                easy_panel_match_chosen, panel);
      return;

    case JOB_BETTER_FACE:
      gimp_easy_photos_choose (card,
                               _("Choose other shots of the same moment"),
                               _("Look at these (%d)"), 1, 500,
                               easy_panel_better_face_chosen, panel);
      return;

    case JOB_NEW_BACKGROUND:
      panel->files_job = job;
      gimp_easy_choose_picture (card, _("Choose the new background"),
                                easy_panel_background_chosen, panel);
      return;

    case JOB_SOMEONE:
      panel->files_job = job;
      gimp_easy_choose_picture (card, _("1 of 2: Choose the photo with the person"),
                                easy_panel_someone_chosen, panel);
      return;

    case JOB_FILL_PICTURE:
      gimp_easy_choose_picture (card, _("Choose a picture to put in there"),
                                easy_panel_fill_chosen, panel);
      return;

    case JOB_SHAPE:
      if (image)
        {
          gimp_image_fit_shape (image, panel->context,
                                job->value >> 8, job->value & 0xff);
          gimp_steps_record (image, GIMP_STEP_SHAPE, gettext (job->title),
                             "%d %d", job->value >> 8, job->value & 0xff);
          gimp_easy_select_photo (image);
          gimp_image_flush (image);
          easy_panel_show_all_of_it (panel);
        }
      return;

    case JOB_SMART_SHAPE:
      if (image)
        {
          gimp_set_busy (panel->gimp);
          gimp_image_smart_shape (image, panel->context,
                                  job->value >> 8, job->value & 0xff);
          gimp_steps_record (image, GIMP_STEP_SMART_SHAPE, gettext (job->title),
                             "%d %d", job->value >> 8, job->value & 0xff);
          gimp_unset_busy (panel->gimp);

          gimp_easy_select_photo (image);
          gimp_image_flush (image);
          easy_panel_show_all_of_it (panel);
        }
      return;

    case JOB_ID_PHOTO:
      if (image)
        {
          switch (gimp_image_make_id_photo (image, panel->context, job->value))
            {
            case GIMP_ID_PHOTO_NO_FACE:
              gimp_message_literal (panel->gimp, G_OBJECT (panel->box),
                                    GIMP_MESSAGE_INFO,
                                    _("No face was found. Use a photo of one "
                                      "person who looks straight into the "
                                      "camera."));
              return;

            case GIMP_ID_PHOTO_TOO_CLOSE:
              gimp_message_literal (panel->gimp, G_OBJECT (panel->box),
                                    GIMP_MESSAGE_INFO,
                                    _("The head is too close to the edge of "
                                      "this photo, so an office may not "
                                      "accept it. Better use one with more "
                                      "space around the head."));
              break;

            case GIMP_ID_PHOTO_OK:
              break;
            }

          gimp_steps_record (image, GIMP_STEP_ID_PHOTO, gettext (job->title),
                             "%d", job->value);

          gimp_image_flush (image);
          easy_panel_show_all_of_it (panel);
        }
      return;

    case JOB_ID_SHEET:
      if (image)
        {
          GimpImage *sheet = gimp_image_new_id_sheet (image);

          if (sheet)
            {
              gimp_create_display (panel->gimp, sheet, gimp_unit_pixel (), 1.0,
                                   NULL);
              g_object_unref (sheet);
            }
          else
            {
              gimp_message_literal (panel->gimp, G_OBJECT (panel->box),
                                    GIMP_MESSAGE_INFO,
                                    _("First click on one of the two sizes "
                                      "above."));
            }
        }
      return;

    case JOB_BORDER:
      if (image)
        {
          gimp_image_add_border (image, panel->context, job->value);
          gimp_steps_record (image, GIMP_STEP_BORDER, gettext (job->title),
                             "%d", job->value);
          gimp_easy_select_photo (image);
          gimp_image_flush (image);
          easy_panel_show_all_of_it (panel);
        }
      return;

    default:
      break;
    }

  action = easy_find_action (panel->gimp, job->name);
  if (! action)
    return;

  /*  the list of layers is where another one can be chosen  */
  if (strncmp (job->name, "layers-", 7))
    gimp_easy_select_photo (image);

  gimp_easy_open (panel->gimp, card, g_object_get_data (G_OBJECT (card), "text"), action);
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
  GtkWidget *label;
  gboolean   tool = (job->type == JOB_TOOL || job->type == JOB_TEXT ||
                     job->type == JOB_REMOVE_PERSON);

  if (job->name && job->type != JOB_PAGE &&
      (tool ? ! gimp_get_tool_info (panel->gimp, job->name) :
              ! easy_find_action (panel->gimp, job->name)))
    return NULL;

  card = gimp_easy_card_new (job->icon, gettext (job->title),
                             gettext (job->text), &label);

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
  else if (job->type == JOB_FILL_PICTURE)
    {
      /*  only with a selection  */
      g_object_bind_property (easy_find_action (panel->gimp, "edit-remove-object"),
                              "sensitive",
                              card, "sensitive",
                              G_BINDING_SYNC_CREATE);
    }
  else if (job->name && job->type != JOB_PAGE)
    {
      g_object_bind_property (easy_find_action (panel->gimp, job->name),
                              "sensitive",
                              card, "sensitive",
                              G_BINDING_SYNC_CREATE);

      /*  what is not installed is not there  */
      gtk_widget_show_all (card);
      gtk_widget_set_no_show_all (card, TRUE);
      g_object_bind_property (easy_find_action (panel->gimp, job->name),
                              "visible",
                              card, "visible",
                              G_BINDING_SYNC_CREATE);

      if (! strcmp (job->name, "file-open-as-layers"))
        panel->second = card;
    }

  return card;
}

static void
easy_panel_color_clicked (GeglColor *color,
                          gpointer   data)
{
  EasyPanel *panel = data;

  gimp_context_set_foreground (panel->context, color);
}

static GtkWidget *
easy_panel_add_action_button (EasyPanel   *panel,
                              GtkWidget   *box,
                              const gchar *action_name,
                              const gchar *text,
                              const gchar *tooltip)
{
  GimpAction *action = easy_find_action (panel->gimp, action_name);
  GtkWidget  *button = gtk_button_new_with_label (text);

  gtk_widget_set_tooltip_text (button, tooltip);
  gtk_widget_set_focus_on_click (button, FALSE);
  g_signal_connect_swapped (button, "clicked",
                            G_CALLBACK (gimp_action_activate),
                            action);
  g_object_bind_property (action, "sensitive",
                          button, "sensitive",
                          G_BINDING_SYNC_CREATE);
  gtk_box_pack_start (GTK_BOX (box), button, TRUE, TRUE, 0);
  gtk_widget_show (button);

  return button;
}

/*  Below the card, while the tool is used  */
static GtkWidget *
easy_panel_add_remove_buttons (EasyPanel *panel,
                               GtkWidget *card)
{
  GtkWidget *vbox  = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  GtkWidget *extra = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  GtkWidget *hbox  = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  GtkWidget *button;

  button = easy_panel_add_action_button (panel, extra, "edit-reimagine-object",
                                         _("Remove with AI"),
                                         _("Draws what could be behind it. Best "
                                           "for people and large things, takes a "
                                           "minute or two."));
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "suggested-action");

  gtk_box_pack_start (GTK_BOX (extra), hbox, FALSE, FALSE, 0);
  gtk_widget_show (hbox);

  easy_panel_add_action_button (panel, hbox, "edit-remove-object",
                                _("Remove quickly"),
                                _("Continues the surroundings. Quicker, and "
                               "good for simple backgrounds."));

  /*  every click adds, so there has to be a way back  */
  easy_panel_add_action_button (panel, hbox, "select-none",
                                _("Start over"),
                                _("Choose something else"));

  g_object_set_data (G_OBJECT (card), "extra", extra);

  gtk_box_pack_start (GTK_BOX (vbox), card,  FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox), extra, FALSE, FALSE, 4);
  gtk_widget_set_no_show_all (extra, TRUE);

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
  gtk_widget_set_size_request (view, -1, 200);
  gtk_widget_set_visible (view, TRUE);

  /*  gtk_widget_show_all() must not show what was hidden  */
  gtk_widget_set_no_show_all (view, TRUE);

  return view;
}

/*  Four small buttons right below the list, in place of four large cards  */
static GtkWidget *
easy_panel_add_layer_buttons (EasyPanel *panel)
{
  static const struct
  {
    const gchar *action;
    const gchar *icon;
    const gchar *label;
    const gchar *tooltip;
  }
  buttons[] =
  {
    { "layers-raise",     "go-up",
      NC_("layer-button", "Up"),     N_("Covers more of the others") },
    { "layers-lower",     "go-down",
      NC_("layer-button", "Down"),   N_("Is covered by more of the others") },
    { "layers-duplicate", "gimp-duplicate",
      NC_("layer-button", "Copy"),   N_("To try something without risk") },
    { "layers-delete",    GIMP_ICON_EDIT_DELETE,
      NC_("layer-button", "Delete"), N_("Removes the chosen layer") }
  };
  GtkWidget *grid = gtk_grid_new ();
  gint       i;

  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 4);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 4);

  for (i = 0; i < G_N_ELEMENTS (buttons); i++)
    {
      GimpAction *action = easy_find_action (panel->gimp, buttons[i].action);
      GtkWidget  *button;

      if (! action)
        continue;

      button = gtk_button_new_from_icon_name (buttons[i].icon,
                                              GTK_ICON_SIZE_BUTTON);
      gtk_button_set_label (GTK_BUTTON (button),
                            g_dpgettext2 (NULL, "layer-button",
                                          buttons[i].label));
      gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_widget_set_tooltip_text (button, gettext (buttons[i].tooltip));
      g_signal_connect_swapped (button, "clicked",
                                G_CALLBACK (gimp_action_activate),
                                action);
      g_object_bind_property (action, "sensitive",
                              button, "sensitive",
                              G_BINDING_SYNC_CREATE);
      gtk_grid_attach (GTK_GRID (grid), button, i % 2, i / 2, 1, 1);
      gtk_widget_show (button);
    }

  gtk_widget_show (grid);

  return grid;
}

static void
easy_panel_language_changed (GtkComboBox *combo,
                             GtkWidget   *hint)
{
  GObject     *config   = g_object_get_data (G_OBJECT (combo), "config");
  const gchar *language = gtk_combo_box_get_active_id (combo);

  g_object_set (config, "language", language, NULL);

  gtk_widget_set_visible (hint,
                          g_strcmp0 (language,
                                     g_object_get_data (G_OBJECT (combo),
                                                        "started-with")));
}

/*  The languages Easy Mode has texts in, each in its own words. All others are
 *  in the preferences.
 */
static GtkWidget *
easy_panel_add_language (EasyPanel *panel)
{
  GtkWidget   *vbox  = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  GtkWidget   *combo = gtk_combo_box_text_new ();
  GtkWidget   *hint;
  const gchar *language;

  language = GIMP_CORE_CONFIG (panel->gimp->config)->language;
  if (! language)
    language = "";
  else if (! strcmp (language, "en"))
    language = "en_US";
  else if (! strcmp (language, "ro_RO"))
    language = "ro";

  gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo), "",
                             _("The one of this computer"));
  gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo), "en_US", "English");
  gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo), "ro",    "Română");

  if (! gtk_combo_box_set_active_id (GTK_COMBO_BOX (combo), language))
    {
      gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo), language, language);
      gtk_combo_box_set_active_id (GTK_COMBO_BOX (combo), language);
    }

  /*  in both, whoever changes it may only understand one of them  */
  hint = gimp_easy_label_new ("Close and open GIMPCraft again to see it. "
                              "The first time that takes a minute or two.\n\n"
                              "Închide și redeschide GIMPCraft ca să o vezi. "
                              "Prima dată durează un minut sau două.",
                              NULL);
  gtk_widget_set_no_show_all (hint, TRUE);

  g_object_set_data (G_OBJECT (combo), "config", panel->gimp->config);
  g_object_set_data_full (G_OBJECT (combo), "started-with",
                          g_strdup (language), g_free);
  g_signal_connect (combo, "changed",
                    G_CALLBACK (easy_panel_language_changed),
                    hint);

  gtk_style_context_add_class (gtk_widget_get_style_context (vbox), "controls");
  gtk_box_pack_start (GTK_BOX (vbox), combo, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox), hint,  FALSE, FALSE, 0);

  return vbox;
}

static GtkWidget *
easy_panel_add_page (EasyPanel  *panel,
                     const Page *page)
{
  GtkWidget *scrolled;
  GtkWidget *vbox;
  GtkWidget *label;
  const Job *job;
  gint       i;

  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  gtk_style_context_add_class (gtk_widget_get_style_context (vbox), "page");
  gtk_container_add (GTK_CONTAINER (scrolled), vbox);

  /*  only in the Studio, where this page is behind another one  */
  if (! page->studio)
    {
      GtkWidget *back = gtk_button_new_with_label (_("‹ Back"));

      gtk_button_set_relief (GTK_BUTTON (back), GTK_RELIEF_NONE);
      gtk_widget_set_halign (back, GTK_ALIGN_START);
      gtk_widget_set_focus_on_click (back, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (back),
                                   "studio-back");
      gtk_widget_show_all (back);
      gtk_widget_hide (back);
      gtk_widget_set_no_show_all (back, TRUE);
      g_signal_connect (back, "clicked",
                        G_CALLBACK (easy_panel_studio_back),
                        panel);
      gtk_box_pack_start (GTK_BOX (vbox), back, FALSE, FALSE, 0);

      g_object_set_data (G_OBJECT (back), "page", (gpointer) page->name);
      panel->backs = g_list_prepend (panel->backs, back);
    }

  label = gtk_label_new (gettext (page->title));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "page-title");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  label = gtk_label_new (page->text ? gettext (page->text) : NULL);
  gtk_widget_set_no_show_all (label, page->text == NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 32);
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "page-text");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (page_tips); i++)
    if (! strcmp (page_tips[i].page, page->name))
      {
        gchar *name = g_strdup_printf ("page-%s", page->name);

        gtk_box_pack_start (GTK_BOX (vbox),
                            gimp_guidance_new (GIMP_DISPLAY_CONFIG (panel->gimp->config),
                                               name, gettext (page_tips[i].text),
                                               page_tips[i].more ?
                                               gettext (page_tips[i].more) : NULL),
                            FALSE, FALSE, 0);
        g_free (name);
      }

  for (job = page->jobs; job->type != JOB_END; job++)
    {
      GtkWidget *widget;
      GtkWidget *button;

      switch (job->type)
        {
        case JOB_HEADING:
          widget = gimp_easy_label_new (gettext (job->title), "heading");
          break;

        case JOB_COLORS:
          button = gimp_prop_color_button_new (G_OBJECT (panel->context),
                                               "foreground",
                                               _("Choose any color"),
                                               TRUE, 60, 22,
                                               GIMP_COLOR_AREA_FLAT);
          gimp_color_panel_set_context (GIMP_COLOR_PANEL (button),
                                        panel->context);
          widget = gimp_easy_colors_new (colors, G_N_ELEMENTS (colors), button,
                                         easy_panel_color_clicked, panel);
          break;

        case JOB_BACKGROUND_COLORS:
          widget = gimp_easy_colors_new (background_colors,
                                         G_N_ELEMENTS (background_colors), NULL,
                                         easy_panel_background_color, panel);
          break;

        case JOB_WIDGET:
          widget = job->create (panel->context);
          break;

        case JOB_REMOVE_PERSON:
          widget = easy_panel_add_card (panel, job);
          if (widget)
            widget = easy_panel_add_remove_buttons (panel, widget);
          break;

        case JOB_LANGUAGE:
          widget = easy_panel_add_language (panel);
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

static void easy_panel_studio_image_changed (EasyPanel *panel,
                                             GimpImage *image);

static void
easy_panel_tab_toggled (GtkToggleButton *tab,
                        EasyPanel       *panel)
{
  if (gtk_toggle_button_get_active (tab))
    easy_panel_open_page (panel, g_object_get_data (G_OBJECT (tab), "page"));
}

static void
easy_panel_open_page (EasyPanel   *panel,
                      const gchar *page)
{
  /*  what was done with a selection stays, the next tool is for the whole
   *  picture again. Undo brings the selection back.
   */
  if (gtk_widget_get_mapped (panel->box))
    {
      GimpImage   *image   = gimp_context_get_image (panel->context);
      GimpDisplay *display = tool_manager_get_active (panel->gimp) ?
                             tool_manager_get_active (panel->gimp)->display :
                             NULL;

      /*  what a tool still waits with Enter for is done, as after Enter  */
      if (display)
        {
          tool_manager_control_active (panel->gimp, GIMP_TOOL_ACTION_COMMIT,
                                       display);
          tool_manager_control_active (panel->gimp, GIMP_TOOL_ACTION_HALT,
                                       display);
        }

      if (image && ! gimp_channel_is_empty (gimp_image_get_mask (image)))
        {
          gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);
          gimp_image_flush (image);
        }
    }

  /*  what is on these pages is for the photo, also after a text was added  */
  if (! strcmp (page, "adjust")   ||
      ! strcmp (page, "portrait") ||
      ! strcmp (page, "faces")    ||
      ! strcmp (page, "effects")  ||
      ! strcmp (page, "retouch")  ||
      ! strcmp (page, "cut-out")  ||
      ! strcmp (page, "studio-photo"))
    gimp_easy_leave_decoration (gimp_context_get_image (panel->context));

  gtk_stack_set_visible_child_name (GTK_STACK (panel->stack), page);

  /*  the tool of the page before would surprise: a drag cut, turned or pushed
   *  away what is in the picture
   */
  if (gtk_widget_get_mapped (panel->box))
    {
      GimpToolInfo *brush = gimp_get_tool_info (panel->gimp,
                                                "gimp-paintbrush-tool");

      panel->current = NULL;

      if (! strcmp (page, "draw") && brush &&
          gimp_context_get_image (panel->context))
        gimp_context_set_tool (panel->context, brush);
      else
        easy_panel_click_selects (panel);
    }
}

static void
easy_panel_show_page (EasyPanel   *panel,
                      const gchar *name)
{
  GList *list;

  if (panel->studio)
    {
      easy_panel_open_page (panel, name);
      return;
    }

  for (list = panel->tabs; list; list = g_list_next (list))
    if (! strcmp (g_object_get_data (list->data, "page"), name))
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (list->data), TRUE);
}

static gboolean
easy_panel_size_changed_idle (gpointer data)
{
  GtkWidget *box   = data;
  EasyPanel *panel = g_object_get_data (G_OBJECT (box), "gimp-easy-panel");

  if (panel && gtk_widget_get_mapped (box))
    easy_panel_show_all_of_it (panel);

  return G_SOURCE_REMOVE;
}

static void
easy_panel_size_changed (GtkWidget *box)
{
  /*  after all others know the new size  */
  g_idle_add_full (G_PRIORITY_LOW, easy_panel_size_changed_idle,
                   g_object_ref (box), g_object_unref);
}

/*  The effects of faces follow the photo below them, while Easy Mode is shown  */
static void
easy_panel_set_live (EasyPanel *panel,
                     GimpImage *image)
{
  if (image == panel->live)
    return;

  if (panel->live)
    {
      gimp_image_set_faces_live (panel->live, FALSE);
      g_signal_handlers_disconnect_by_func (panel->live,
                                            easy_panel_size_changed, panel);
    }

  g_set_weak_pointer (&panel->live, image);

  if (image)
    {
      gimp_image_set_faces_live (image, TRUE);

      /*  what is left after "Crop" is seen as large as it can be  */
      g_signal_connect_object (image, "size-changed",
                               G_CALLBACK (easy_panel_size_changed),
                               panel->box, G_CONNECT_SWAPPED);
    }
}

/*  The other layout has the usual keys and sizes, for who knows them  */
static void
easy_panel_set_easy_tools (EasyPanel *panel,
                           gboolean   easy)
{
  GimpToolInfo *paint  = gimp_get_tool_info (panel->gimp,
                                             "gimp-paint-select-tool");
  GimpToolInfo *object = gimp_get_tool_info (panel->gimp,
                                             "gimp-object-select-tool");
  GimpToolInfo *move   = gimp_get_tool_info (panel->gimp, "gimp-move-tool");
  GimpToolInfo *content = gimp_get_tool_info (panel->gimp,
                                              "gimp-content-move-tool");
  gint          simple = GIMP_PAINT_SELECT_SIMPLE_OFF;

  /*  only in Easy Mode, the other layout moves on the photo as it always did  */
  if (content && ! easy)
    g_object_set (content->tool_options, "onto-layer", FALSE, NULL);

  /*  only for a text which was just put behind someone  */
  if (move)
    g_object_set (move->tool_options, "move-current", FALSE, NULL);

  if (easy && panel->current && ! g_strcmp0 (panel->current->option, "simple"))
    simple = panel->current->value;

  /*  to zoom in makes the brush finer  */
  if (paint)
    g_object_set (paint->tool_options, "screen-size", easy, NULL);

  if (object)
    g_object_set (object->tool_options, "simple", simple, NULL);
}

/*  In Easy Mode a click chooses what was clicked, until something else is
 *  picked on a page
 */
static gboolean
easy_panel_click_selects_idle (gpointer data)
{
  EasyPanel *panel = data;

  if (panel->gimp->busy)
    return G_SOURCE_CONTINUE;

  panel->select_id = 0;
  easy_panel_click_selects (panel);

  return G_SOURCE_REMOVE;
}

static void
easy_panel_click_selects (EasyPanel *panel)
{
  GimpToolInfo *move = gimp_get_tool_info (panel->gimp, "gimp-move-tool");

  /*  no tool can be chosen while a file is opened  */
  if (panel->gimp->busy)
    {
      if (! panel->select_id)
        panel->select_id = g_timeout_add (50, easy_panel_click_selects_idle,
                                          panel);
      return;
    }

  if (move && gimp_context_get_image (panel->context))
    {
      g_object_set (move->tool_options, "move-current", FALSE, NULL);
      gimp_context_set_tool (panel->context, move);
    }
}

static void
easy_panel_map (GtkWidget *box,
                EasyPanel *panel)
{
  easy_panel_set_easy_tools (panel, TRUE);
  easy_panel_set_live (panel, gimp_context_get_image (panel->context));
  easy_panel_click_selects (panel);
}

static void
easy_panel_unmap (GtkWidget *box,
                  EasyPanel *panel)
{
  easy_panel_set_easy_tools (panel, FALSE);
  easy_panel_set_live (panel, NULL);
  easy_panel_set_quiet (panel, NULL);
}

/*  Without a picture one can only open one, or begin a design  */
/*  the Studio  */

/*  A picture that is shown as a whole stays in the middle when there is more or
 *  less space for it. One that is zoomed in stays where it is.
 */
static void
easy_panel_studio_keep_centered (EasyPanel *panel)
{
  GtkWidget        *window = gtk_widget_get_toplevel (panel->box);
  GimpDisplayShell *shell  = NULL;
  gint              width;
  gint              height;

  if (GIMP_IS_IMAGE_WINDOW (window))
    shell = gimp_image_window_get_active_shell (GIMP_IMAGE_WINDOW (window));

  if (! shell || ! shell->display || ! gimp_display_get_image (shell->display))
    return;

  gimp_display_shell_scale_get_image_size (shell, &width, &height);

  if (width <= shell->disp_width && height <= shell->disp_height)
    shell->size_allocate_center_image = TRUE;
}

static void
easy_panel_studio_sync (EasyPanel *panel)
{
  const gboolean  open = ! panel->studio || ! panel->studio_closed;
  GList          *list;

  panel->updating = TRUE;

  for (list = panel->studio_tabs; list; list = g_list_next (list))
    {
      const StudioTab *tab = g_object_get_data (list->data, "tab");

      gtk_toggle_button_set_active (list->data,
                                    ! panel->studio_closed &&
                                    ! g_strcmp0 (tab->page, panel->studio_page));
    }

  panel->updating = FALSE;

  if (panel->studio && open != gtk_widget_get_visible (panel->stack))
    easy_panel_studio_keep_centered (panel);

  gtk_widget_set_visible (panel->stack, open);
  gtk_image_set_from_icon_name (GTK_IMAGE (panel->collapse_icon),
                                panel->studio_closed ? "pan-end-symbolic" :
                                                       "pan-start-symbolic",
                                GTK_ICON_SIZE_MENU);
  gtk_widget_set_tooltip_text (panel->collapse,
                               panel->studio_closed ? _("Show the panel") :
                                                      _("Hide the panel"));
}

static void
easy_panel_studio_open_tab (EasyPanel   *panel,
                            const gchar *page)
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (studio_tabs); i++)
    if (! strcmp (studio_tabs[i].page, page))
      panel->studio_page = studio_tabs[i].page;

  panel->studio_closed = FALSE;
  easy_panel_open_page (panel, page);
  easy_panel_studio_sync (panel);
}

/*  A click on the tab that is open closes the panel  */
/*  Somebody who looks at another tab in between goes on where they were  */
static void
easy_panel_studio_remember (EasyPanel *panel)
{
  const gchar *page;

  if (! panel->studio_page)
    return;

  page = gtk_stack_get_visible_child_name (GTK_STACK (panel->stack));

  if (! panel->studio_inside)
    panel->studio_inside = g_hash_table_new_full (g_str_hash, g_str_equal,
                                                  NULL, g_free);

  if (page && strcmp (page, panel->studio_page))
    g_hash_table_replace (panel->studio_inside, (gpointer) panel->studio_page,
                          g_strdup (page));
  else
    g_hash_table_remove (panel->studio_inside, panel->studio_page);
}

static void
easy_panel_studio_tab_toggled (GtkToggleButton *button,
                               EasyPanel       *panel)
{
  const StudioTab *tab = g_object_get_data (G_OBJECT (button), "tab");

  if (panel->updating)
    return;

  if (! panel->studio_closed && ! g_strcmp0 (panel->studio_page, tab->page) &&
      ! g_strcmp0 (gtk_stack_get_visible_child_name (GTK_STACK (panel->stack)),
                   tab->page))
    {
      panel->studio_closed = TRUE;
      easy_panel_click_selects (panel);
      easy_panel_studio_sync (panel);
    }
  else
    {
      const gboolean  other = g_strcmp0 (panel->studio_page, tab->page) != 0;
      gchar          *inside = NULL;

      if (other)
        {
          easy_panel_studio_remember (panel);

          if (panel->studio_inside)
            inside = g_strdup (g_hash_table_lookup (panel->studio_inside,
                                                    tab->page));
        }

      easy_panel_studio_open_tab (panel, tab->page);

      if (inside)
        easy_panel_show_page (panel, inside);

      g_free (inside);
    }
}

static void
easy_panel_studio_back (GtkWidget *button,
                        EasyPanel *panel)
{
  easy_panel_studio_open_tab (panel, panel->studio_page);
}

static void
easy_panel_studio_collapse (GtkWidget *button,
                            EasyPanel *panel)
{
  panel->studio_closed = ! panel->studio_closed;
  easy_panel_studio_sync (panel);
}

/*  Someone who opens a photo wants to edit it, not to choose a template  */
static void
easy_panel_studio_image_changed (EasyPanel *panel,
                                 GimpImage *image)
{
  GList *list;

  if (panel->studio_inside)
    g_hash_table_remove_all (panel->studio_inside);

  for (list = panel->studio_tabs; list; list = g_list_next (list))
    {
      const StudioTab *tab = g_object_get_data (list->data, "tab");

      gtk_widget_set_sensitive (list->data, tab->always || image != NULL);
    }

  if (! image)
    {
      easy_panel_studio_open_tab (panel, "studio-templates");
    }
  else if (! g_object_get_data (G_OBJECT (image), "gimp-studio-seen"))
    {
      g_object_set_data (G_OBJECT (image), "gimp-studio-seen",
                         GINT_TO_POINTER (TRUE));

      if (gimp_image_get_n_layers (image) == 1 &&
          ! gimp_studio_get_plain_page (image, NULL))
        easy_panel_studio_open_tab (panel, "studio-photo");
      else if (gimp_image_get_n_layers (image) == 1 &&
               ! g_strcmp0 (panel->studio_page, "studio-photo"))
        easy_panel_studio_open_tab (panel, "studio-templates");
    }
}

/*  Made when it is needed: who never goes there does not wait for it  */
static void
easy_panel_build_studio (EasyPanel *panel)
{
  gint i;

  if (panel->studio_tabs)
    return;

  for (i = 0; i < G_N_ELEMENTS (pages); i++)
    if (pages[i].studio)
      gtk_stack_add_named (GTK_STACK (panel->stack),
                           easy_panel_add_page (panel, &pages[i]),
                           pages[i].name);

  for (i = 0; i < G_N_ELEMENTS (studio_tabs); i++)
    {
      GtkWidget *tab = gtk_toggle_button_new ();
      GtkWidget *vbox;

      gtk_button_set_relief (GTK_BUTTON (tab), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (tab, FALSE);

      vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
      gtk_container_add (GTK_CONTAINER (tab), vbox);
      gtk_box_pack_start (GTK_BOX (vbox),
                          gtk_image_new_from_icon_name (studio_tabs[i].icon,
                                                        GTK_ICON_SIZE_LARGE_TOOLBAR),
                          FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (vbox),
                          gtk_label_new (gettext (studio_tabs[i].title)),
                          FALSE, FALSE, 0);

      g_object_set_data (G_OBJECT (tab), "tab", (gpointer) &studio_tabs[i]);
      g_signal_connect (tab, "toggled",
                        G_CALLBACK (easy_panel_studio_tab_toggled),
                        panel);
      gtk_box_pack_start (GTK_BOX (panel->studio_rail), tab, FALSE, FALSE, 0);
      gtk_widget_show_all (tab);

      panel->studio_tabs = g_list_append (panel->studio_tabs, tab);
    }
}

static void
easy_panel_image_changed (GimpContext *context,
                          GimpImage   *image,
                          EasyPanel   *panel)
{
  const gchar *page;
  GList       *list;

  page = gtk_stack_get_visible_child_name (GTK_STACK (panel->stack));

  /*  the Studio still shows its start page then, and is there right after  */
  if (gtk_widget_get_mapped (panel->box) || panel->studio)
    {
      easy_panel_set_live (panel, image);
      easy_panel_click_selects (panel);
    }

  for (list = panel->tabs; list; list = g_list_next (list))
    {
      const gchar *name  = g_object_get_data (list->data, "page");
      gboolean     start = ! strcmp (name, "start") || ! strcmp (name, "design");

      gtk_widget_set_sensitive (list->data, start || image != NULL);
    }

  /*  the action itself also works without an image  */
  if (panel->second)
    gtk_widget_set_sensitive (panel->second, image != NULL);

  if (panel->studio)
    {
      easy_panel_studio_image_changed (panel, image);
      return;
    }

  if (! image)
    easy_panel_show_page (panel, "start");
  else if (! g_strcmp0 (page, "start"))
    easy_panel_show_page (panel, "adjust");
}

/*  The color on the text page is for the chosen text, and for the next one. The
 *  text tool has a color of its own.
 */
static void
easy_panel_color_changed (GimpContext *context,
                          GeglColor   *color,
                          EasyPanel   *panel)
{
  GimpToolInfo *tool_info = gimp_get_tool_info (panel->gimp, "gimp-text-tool");
  GimpImage    *image     = gimp_context_get_image (context);
  GList        *layers;
  GimpText     *text;

  if (! color || ! tool_info || ! gtk_widget_get_mapped (panel->box) ||
      g_strcmp0 (gtk_stack_get_visible_child_name (GTK_STACK (panel->stack)),
                 "text"))
    return;

  /*  while the text is edited, this is enough  */
  g_object_set (tool_info->tool_options, "foreground", color, NULL);

  layers = image ? gimp_image_get_selected_layers (image) : NULL;

  if (! layers || layers->next || ! gimp_item_is_text_layer (layers->data) ||
      gimp_context_get_tool (context) == tool_info)
    return;

  text = gimp_text_layer_get_text (layers->data);

  if (! gimp_color_is_perceptually_identical (text->color, color))
    {
      gimp_text_layer_set (layers->data, _("Text Color"), "color", color, NULL);
      gimp_image_flush (image);
    }
}

static void
easy_panel_operation_changed (GObject          *options,
                              const GParamSpec *pspec,
                              GtkWidget        *box)
{
  easy_panel_update_cards (g_object_get_data (G_OBJECT (box), "gimp-easy-panel"));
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
  easy_panel_set_easy_tools (panel, FALSE);
  easy_panel_cut_out_stop (panel);
  g_clear_handle_id (&panel->move_id, g_source_remove);
  g_clear_handle_id (&panel->select_id, g_source_remove);
  easy_panel_set_live (panel, NULL);
  easy_panel_set_quiet (panel, NULL);
  g_signal_handlers_disconnect_by_data (panel->context, panel);
}

static void
easy_panel_free (EasyPanel *panel)
{
  g_list_free (panel->tabs);
  g_list_free (panel->studio_tabs);
  g_list_free (panel->backs);
  g_list_free (panel->cards);
  g_clear_pointer (&panel->studio_inside, g_hash_table_unref);
  g_object_unref (panel->context);
  g_free (panel);
}


/*  public functions  */

GtkWidget *
gimp_easy_panel_new (GimpContext *context)
{
  EasyPanel *panel;
  GtkWidget *scrolled;
  GtkWidget *rail;
  GtkWidget *both;
  GtkWidget *first = NULL;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  panel = g_new0 (EasyPanel, 1);

  panel->gimp    = context->gimp;
  panel->context = g_object_ref (context);
  panel->box     = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_widget_set_name (panel->box, "gimp-easy-panel");
  g_object_set_data (G_OBJECT (panel->box), "gimp-easy-panel", panel);
  /*  what is inside must not take space from the picture  */
  gtk_widget_set_hexpand (panel->box, FALSE);

  rail = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gtk_style_context_add_class (gtk_widget_get_style_context (rail), "rail");
  gtk_widget_show (rail);

  panel->rail        = rail;
  panel->studio_rail = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gtk_style_context_add_class (gtk_widget_get_style_context (panel->studio_rail),
                               "studio-rail");
  gtk_widget_set_no_show_all (panel->studio_rail, TRUE);

  both = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_pack_start (GTK_BOX (both), rail, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (both), panel->studio_rail, FALSE, FALSE, 0);

  /*  the screens of small laptops are too low for all of them  */
  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_container_add (GTK_CONTAINER (scrolled), both);
  gtk_box_pack_start (GTK_BOX (panel->box), scrolled, FALSE, FALSE, 0);
  gtk_widget_show_all (scrolled);

  panel->stack = gtk_stack_new ();
  gtk_stack_set_transition_type (GTK_STACK (panel->stack),
                                 GTK_STACK_TRANSITION_TYPE_CROSSFADE);
  gtk_stack_set_transition_duration (GTK_STACK (panel->stack), 140);
  gtk_widget_set_size_request (panel->stack, PANEL_WIDTH, -1);
  gtk_box_pack_start (GTK_BOX (panel->box), panel->stack, FALSE, FALSE, 0);
  gtk_widget_show (panel->stack);

  panel->collapse = gtk_button_new ();
  gtk_widget_set_focus_on_click (panel->collapse, FALSE);
  gtk_widget_set_valign (panel->collapse, GTK_ALIGN_CENTER);
  gtk_style_context_add_class (gtk_widget_get_style_context (panel->collapse),
                               "studio-collapse");
  panel->collapse_icon = gtk_image_new ();
  gtk_container_add (GTK_CONTAINER (panel->collapse), panel->collapse_icon);
  gtk_widget_show (panel->collapse_icon);
  g_signal_connect (panel->collapse, "clicked",
                    G_CALLBACK (easy_panel_studio_collapse),
                    panel);
  gtk_box_pack_start (GTK_BOX (panel->box), panel->collapse, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (pages); i++)
    {
      GtkWidget *tab;
      GtkWidget *vbox;
      GtkWidget *icon;
      GtkWidget *label;

      if (pages[i].studio)
        continue;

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
  g_signal_connect (context, "foreground-changed",
                    G_CALLBACK (easy_panel_color_changed),
                    panel);
  g_signal_connect_after (context, "tool-changed",
                          G_CALLBACK (easy_panel_tool_changed),
                          panel);

  /*  "Add" and "Reduce", also from the bar on the picture or with Ctrl  */
  if (gimp_get_tool_info (context->gimp, "gimp-paint-select-tool"))
    g_signal_connect_object (gimp_get_tool_info (context->gimp,
                                                 "gimp-paint-select-tool")->tool_options,
                             "notify::operation",
                             G_CALLBACK (easy_panel_operation_changed),
                             panel->box, 0);
  g_signal_connect_after (panel->box, "map",
                          G_CALLBACK (easy_panel_map),
                          panel);
  g_signal_connect (panel->box, "unmap",
                    G_CALLBACK (easy_panel_unmap),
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

/**
 * gimp_easy_panel_set_studio:
 * @easy_panel: the panel
 * @studio:     whether it is the one of the Studio
 *
 * The same pages and jobs, with other tabs in front of them.
 **/
void
gimp_easy_panel_set_studio (GtkWidget *easy_panel,
                            gboolean   studio)
{
  EasyPanel *panel;
  GList     *list;

  panel = g_object_get_data (G_OBJECT (easy_panel), "gimp-easy-panel");

  g_return_if_fail (panel != NULL);

  if (studio == panel->studio)
    return;

  if (studio)
    easy_panel_build_studio (panel);

  panel->studio = studio;

  gtk_widget_set_visible (panel->rail,        ! studio);
  gtk_widget_set_visible (panel->studio_rail, studio);
  gtk_widget_set_visible (panel->collapse,    studio);

  /*  "Draw" is a tab there as well, all others are behind one  */
  for (list = panel->backs; list; list = g_list_next (list))
    gtk_widget_set_visible (list->data,
                            studio &&
                            strcmp (g_object_get_data (list->data, "page"),
                                    "draw"));

  if (studio)
    {
      GimpImage *image = gimp_context_get_image (panel->context);

      if (! panel->studio_page)
        panel->studio_page = studio_tabs[0].page;

      easy_panel_studio_open_tab (panel, panel->studio_page);
      easy_panel_studio_image_changed (panel, image);
    }
  else
    {
      easy_panel_studio_sync (panel);

      /*  the tab that was open there before  */
      for (list = panel->tabs; list; list = g_list_next (list))
        if (gtk_toggle_button_get_active (list->data))
          easy_panel_open_page (panel, g_object_get_data (list->data, "page"));
    }
}

/*  From the bar above the picture  */
void
gimp_easy_panel_open (GtkWidget   *easy_panel,
                      const gchar *page)
{
  EasyPanel *panel;

  panel = g_object_get_data (G_OBJECT (easy_panel), "gimp-easy-panel");

  g_return_if_fail (panel != NULL);
  g_return_if_fail (page != NULL);

  if (panel->studio)
    {
      const gchar *tab = page;

      if (! strcmp (page, "size")    || ! strcmp (page, "effects") ||
          ! strcmp (page, "cut-out") || ! strcmp (page, "adjust"))
        tab = "studio-photo";

      easy_panel_studio_open_tab (panel, tab);
    }

  if (! panel->studio || g_strcmp0 (panel->studio_page, page))
    easy_panel_show_page (panel, page);
}

/*  The same as its card, which may not have been seen yet  */
void
gimp_easy_panel_remove_background (GtkWidget *easy_panel)
{
  EasyPanel *panel;

  panel = g_object_get_data (G_OBJECT (easy_panel), "gimp-easy-panel");

  g_return_if_fail (panel != NULL);

  easy_panel_cut_out_stop (panel);
  easy_panel_cut_out_start (panel, &cut_out_jobs[0], NULL, NULL);
}


void
gimp_easy_panel_grab_subject (GtkWidget *easy_panel)
{
  EasyPanel *panel;

  panel = g_object_get_data (G_OBJECT (easy_panel), "gimp-easy-panel");

  g_return_if_fail (panel != NULL);

  easy_panel_cut_out_stop (panel);
  easy_panel_cut_out_start (panel, &grab_job, NULL, NULL);
}


/*  the layers, always there on the right  */

static void
easy_layers_more_toggled (GtkToggleButton   *button,
                          GimpLayerTreeView *view)
{
  gimp_layer_tree_view_set_more (view, gtk_toggle_button_get_active (button));
}

GtkWidget *
gimp_easy_layers_new (GtkWidget *easy_panel)
{
  EasyPanel *panel;
  GtkWidget *column;
  GtkWidget *vbox;
  GtkWidget *label;
  GtkWidget *view;
  GtkWidget *more;

  panel = g_object_get_data (G_OBJECT (easy_panel), "gimp-easy-panel");

  g_return_val_if_fail (panel != NULL, NULL);

  column = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gtk_widget_set_name (column, "gimp-easy-panel");
  gtk_widget_set_hexpand (column, FALSE);
  gtk_widget_set_size_request (column, LAYERS_WIDTH, -1);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_style_context_add_class (gtk_widget_get_style_context (vbox), "page");
  gtk_box_pack_start (GTK_BOX (column), vbox, TRUE, TRUE, 0);

  label = gtk_label_new (_("Layers"));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "page-title");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  label = gtk_label_new (_("What is higher covers what is lower. Click to "
                           "choose, click the eye to hide, drag to reorder."));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 28);
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "page-text");
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

  view = easy_panel_add_layers (panel);
  gtk_box_pack_start (GTK_BOX (vbox), view, TRUE, TRUE, 0);

  gtk_box_pack_start (GTK_BOX (vbox), easy_panel_add_layer_buttons (panel),
                      FALSE, FALSE, 0);

  /*  blend mode, opacity and locks, for who wants them  */
  more = gtk_check_button_new_with_label (_("More: blending and locks"));
  gtk_widget_set_focus_on_click (more, FALSE);
  g_signal_connect (more, "toggled",
                    G_CALLBACK (easy_layers_more_toggled),
                    view);
  gtk_box_pack_start (GTK_BOX (vbox), more, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (vbox), gimp_pictures_link_new (panel->gimp),
                      FALSE, FALSE, 0);

  gtk_widget_show_all (column);
  gtk_widget_hide (column);

  return column;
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
  { "file-export-as", GIMP_ICON_DOCUMENT_SAVE, N_("Save Photo"),
    N_("Save as JPG, PNG or PDF, to share, print or upload") },
  { "file-save", GIMP_ICON_DOCUMENT_SAVE_AS, N_("Save for Later"),
    N_("Save to continue later. Keeps the layers and texts") },
  { "dialogs-action-search", GIMP_ICON_EDIT_FIND, N_("Find Anything"),
    N_("Type what you want to do. All tools and effects can be found here") }
};

static void
easy_file_bar_clicked (GtkWidget  *button,
                       GimpAction *action)
{
  gimp_action_activate (action);
}

/*  Shows the photo without the edits, as long as the button is held  */
static void
easy_file_bar_before (GtkWidget   *button,
                      GimpContext *context)
{
  GimpImage *image = gimp_context_get_image (context);

  if (image)
    {
      g_object_set_data_full (G_OBJECT (button), "before",
                              g_object_ref (image), g_object_unref);
      gimp_image_show_before (image, TRUE);
    }
}

static void
easy_file_bar_after (GtkWidget *button)
{
  GimpImage *image = g_object_steal_data (G_OBJECT (button), "before");

  if (image)
    {
      gimp_image_show_before (image, FALSE);
      g_object_unref (image);
    }
}

static void
easy_file_bar_image_changed (GimpContext *context,
                             GimpImage   *image,
                             GtkWidget   *button)
{
  easy_file_bar_after (button);
  gtk_widget_set_sensitive (button, image != NULL);
}

GtkWidget *
gimp_easy_file_bar_new (GimpContext *context)
{
  GtkWidget *box;
  GtkWidget *before;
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

      /*  who only looks for what stands out gets a file that opens everywhere  */
      if (! strcmp (bar_items[i].action, "file-export-as"))
        {
          gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NORMAL);
          gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                       "suggested-action");
        }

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

  before = gtk_button_new ();
  {
    GtkWidget *hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 5);

    gtk_container_add (GTK_CONTAINER (before), hbox);
    gtk_box_pack_start (GTK_BOX (hbox),
                        gtk_image_new_from_icon_name (GIMP_ICON_VISIBLE,
                                                      GTK_ICON_SIZE_MENU),
                        FALSE, FALSE, 0);
    gtk_box_pack_start (GTK_BOX (hbox), gtk_label_new (_("Before")),
                        FALSE, FALSE, 0);
  }
  gtk_button_set_relief (GTK_BUTTON (before), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (before, FALSE);
  gtk_widget_set_tooltip_text (before, _("Hold it down to see the photo without "
                                         "your edits"));
  gtk_box_pack_start (GTK_BOX (box), before, FALSE, FALSE, 0);
  g_signal_connect (before, "pressed",
                    G_CALLBACK (easy_file_bar_before),
                    context);
  g_signal_connect (before, "released",
                    G_CALLBACK (easy_file_bar_after),
                    NULL);
  g_signal_connect (before, "unmap",
                    G_CALLBACK (easy_file_bar_after),
                    NULL);
  g_signal_connect_object (context, "image-changed",
                           G_CALLBACK (easy_file_bar_image_changed),
                           before, 0);
  gtk_widget_set_sensitive (before, gimp_context_get_image (context) != NULL);

  gtk_widget_show_all (box);

  return box;
}
