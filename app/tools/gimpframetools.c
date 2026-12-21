/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpframetools.c
 * Copyright (C) 2026 GIMPCraft contributors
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

#include "config.h"

#include <math.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "core/gimp.h"
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-frames.h"
#include "core/gimplayer.h"
#include "core/gimpprogress.h"
#include "core/gimptoolinfo.h"

#include "file/file-open.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimpframetools.h"
#include "gimplayoutoptions.h"
#include "gimpoverlaytool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


#define ARTBOARD_GAP 100
#define MIN_DRAG     4.0    /*  pixels on the screen  */


typedef struct
{
  GimpOverlayTool  parent_instance;

  gboolean         dragging;
  gdouble          x1, y1;
  gdouble          x2, y2;
} GimpFrameTool;

typedef GimpOverlayToolClass GimpFrameToolClass;

typedef GimpFrameTool        GimpArtboardTool;
typedef GimpFrameToolClass   GimpArtboardToolClass;


static void   gimp_frame_tool_button_press      (GimpTool              *tool,
                                                 const GimpCoords      *coords,
                                                 guint32                time,
                                                 GdkModifierType        state,
                                                 GimpButtonPressType    press_type,
                                                 GimpDisplay           *display);
static void   gimp_frame_tool_button_release    (GimpTool              *tool,
                                                 const GimpCoords      *coords,
                                                 guint32                time,
                                                 GdkModifierType        state,
                                                 GimpButtonReleaseType  release_type,
                                                 GimpDisplay           *display);
static void   gimp_frame_tool_motion            (GimpTool              *tool,
                                                 const GimpCoords      *coords,
                                                 guint32                time,
                                                 GdkModifierType        state,
                                                 GimpDisplay           *display);
static void   gimp_frame_tool_draw              (GimpDrawTool          *draw_tool);

static void   gimp_artboard_tool_button_release (GimpTool              *tool,
                                                 const GimpCoords      *coords,
                                                 guint32                time,
                                                 GdkModifierType        state,
                                                 GimpButtonReleaseType  release_type,
                                                 GimpDisplay           *display);
static void   gimp_artboard_tool_draw           (GimpDrawTool          *draw_tool);

static void   gimp_frame_tool_choose_image      (GimpTool              *tool,
                                                 GimpDisplay           *display,
                                                 GimpLayer             *frame);


G_DEFINE_TYPE (GimpFrameTool, gimp_frame_tool, GIMP_TYPE_OVERLAY_TOOL)
G_DEFINE_TYPE (GimpArtboardTool, gimp_artboard_tool,
               gimp_frame_tool_get_type ())


/*  frame  */

void
gimp_frame_tool_register (GimpToolRegisterCallback  callback,
                          gpointer                  data)
{
  (* callback) (gimp_frame_tool_get_type (),
                GIMP_TYPE_LAYOUT_OPTIONS,
                gimp_frame_options_gui,
                0,
                "gimp-frame-tool",
                C_("tool", "Frame"),
                _("Frame Tool: Draw a frame and place an image in it"),
                N_("_Frame"), "K",
                NULL, GIMP_HELP_TOOL_FRAME,
                "gimp-tool-frame",
                data);
}

static void
gimp_frame_tool_class_init (GimpFrameToolClass *klass)
{
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  tool_class->button_press   = gimp_frame_tool_button_press;
  tool_class->button_release = gimp_frame_tool_button_release;
  tool_class->motion         = gimp_frame_tool_motion;

  draw_tool_class->draw      = gimp_frame_tool_draw;

  klass->status = _("Drag to draw a frame, click a frame to change its image");
}

static void
gimp_frame_tool_init (GimpFrameTool *frame_tool)
{
  GimpTool *tool = GIMP_TOOL (frame_tool);

  gimp_tool_control_set_precision   (tool->control,
                                     GIMP_CURSOR_PRECISION_PIXEL_BORDER);
  gimp_tool_control_set_cursor      (tool->control,
                                     GIMP_CURSOR_CROSSHAIR_SMALL);
  gimp_tool_control_set_tool_cursor (tool->control, GIMP_TOOL_CURSOR_NONE);
}

static void
gimp_frame_tool_button_press (GimpTool            *tool,
                              const GimpCoords    *coords,
                              guint32              time,
                              GdkModifierType      state,
                              GimpButtonPressType  press_type,
                              GimpDisplay         *display)
{
  GimpFrameTool *frame_tool = (GimpFrameTool *) tool;

  gimp_overlay_tool_begin (GIMP_OVERLAY_TOOL (tool), coords, display);

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  frame_tool->dragging = TRUE;
  frame_tool->x1       = frame_tool->x2 = RINT (coords->x);
  frame_tool->y1       = frame_tool->y2 = RINT (coords->y);

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_frame_tool_motion (GimpTool         *tool,
                        const GimpCoords *coords,
                        guint32           time,
                        GdkModifierType   state,
                        GimpDisplay      *display)
{
  GimpFrameTool *frame_tool = (GimpFrameTool *) tool;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  frame_tool->x2 = RINT (coords->x);
  frame_tool->y2 = RINT (coords->y);

  /*  Shift makes it square  */
  if (state & gimp_get_extend_selection_mask ())
    {
      gdouble size = MAX (fabs (frame_tool->x2 - frame_tool->x1),
                          fabs (frame_tool->y2 - frame_tool->y1));

      frame_tool->x2 = frame_tool->x1 + (frame_tool->x2 < frame_tool->x1 ?
                                         -size : size);
      frame_tool->y2 = frame_tool->y1 + (frame_tool->y2 < frame_tool->y1 ?
                                         -size : size);
    }

  gimp_tool_replace_status (tool, display, "%d × %d",
                            (gint) fabs (frame_tool->x2 - frame_tool->x1),
                            (gint) fabs (frame_tool->y2 - frame_tool->y1));

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

/*  Returns FALSE if it was a click  */
static gboolean
gimp_frame_tool_finish (GimpTool      *tool,
                        GeglRectangle *rect)
{
  GimpFrameTool *frame_tool = (GimpFrameTool *) tool;
  gdouble        min;

  min = gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (tool), MIN_DRAG);

  gimp_overlay_tool_end (GIMP_OVERLAY_TOOL (tool));

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
  frame_tool->dragging = FALSE;
  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

  rect->x      = MIN  (frame_tool->x1, frame_tool->x2);
  rect->y      = MIN  (frame_tool->y1, frame_tool->y2);
  rect->width  = fabs (frame_tool->x2 - frame_tool->x1);
  rect->height = fabs (frame_tool->y2 - frame_tool->y1);

  return rect->width > min && rect->height > min;
}

static void
gimp_frame_tool_button_release (GimpTool              *tool,
                                const GimpCoords      *coords,
                                guint32                time,
                                GdkModifierType        state,
                                GimpButtonReleaseType  release_type,
                                GimpDisplay           *display)
{
  GimpLayoutOptions *options = GIMP_LAYOUT_TOOL_GET_OPTIONS (tool);
  GimpImage         *image   = gimp_display_get_image (display);
  GimpLayer         *frame   = NULL;
  GeglRectangle      rect;
  gboolean           drag;

  drag = gimp_frame_tool_finish (tool, &rect);

  if (release_type == GIMP_BUTTON_RELEASE_CANCEL)
    return;

  if (drag && options->frame_selected_layer)
    {
      GList *layers = gimp_image_get_selected_layers (image);

      if (g_list_length (layers) != 1 || gimp_layer_is_floating_sel (layers->data))
        {
          gimp_tool_message_literal (tool, display,
                                     _("Select the one layer that belongs in "
                                       "the frame."));
          return;
        }

      gimp_image_add_frame (image, &rect, options->frame_ellipse,
                            layers->data);
      gimp_image_flush (image);
      return;
    }

  if (drag)
    {
      frame = gimp_image_add_frame (image, &rect, options->frame_ellipse, NULL);
      gimp_image_flush (image);
    }
  else
    {
      frame = gimp_image_pick_frame (image, floor (coords->x),
                                     floor (coords->y));
    }

  if (frame)
    gimp_frame_tool_choose_image (tool, display, frame);
}

static void
gimp_frame_tool_draw (GimpDrawTool *draw_tool)
{
  GimpFrameTool *frame_tool = (GimpFrameTool *) draw_tool;
  gdouble        x, y, w, h;

  if (! frame_tool->dragging)
    return;

  x = MIN  (frame_tool->x1, frame_tool->x2);
  y = MIN  (frame_tool->y1, frame_tool->y2);
  w = fabs (frame_tool->x2 - frame_tool->x1);
  h = fabs (frame_tool->y2 - frame_tool->y1);

  if (GIMP_LAYOUT_TOOL_GET_OPTIONS (draw_tool)->frame_ellipse &&
      G_OBJECT_TYPE (draw_tool) == gimp_frame_tool_get_type ())
    {
      gimp_draw_tool_add_arc (draw_tool, FALSE, x, y, w, h, 0.0, 2.0 * G_PI);
    }
  else
    {
      gimp_draw_tool_add_rectangle (draw_tool, FALSE, x, y, w, h);
    }

  /*  the usual cross of an empty frame  */
  if (G_OBJECT_TYPE (draw_tool) == gimp_frame_tool_get_type () &&
      ! GIMP_LAYOUT_TOOL_GET_OPTIONS (draw_tool)->frame_ellipse)
    {
      gimp_draw_tool_add_line (draw_tool, x, y, x + w, y + h);
      gimp_draw_tool_add_line (draw_tool, x + w, y, x, y + h);
    }
}

static void
frame_image_response (GtkWidget   *dialog,
                      gint         response,
                      GimpDisplay *display)
{
  GimpLayer *frame = g_object_get_data (G_OBJECT (dialog), "frame");
  GFile     *file  = NULL;

  if (response == GTK_RESPONSE_OK)
    file = gtk_file_chooser_get_file (GTK_FILE_CHOOSER (dialog));

  gtk_widget_set_visible (dialog, FALSE);

  if (file && gimp_item_is_attached (GIMP_ITEM (frame)))
    {
      GimpImage         *image  = gimp_item_get_image (GIMP_ITEM (frame));
      Gimp              *gimp   = image->gimp;
      GError            *error  = NULL;
      GimpPDBStatusType  status = GIMP_PDB_EXECUTION_ERROR;
      GList             *layers;

      layers = file_open_layers (gimp, gimp_get_user_context (gimp),
                                 GIMP_PROGRESS (display),
                                 image, TRUE, FALSE, file,
                                 GIMP_RUN_INTERACTIVE, NULL,
                                 &status, &error);

      if (layers)
        {
          gimp_frame_set_contents (frame, layers);
          gimp_image_flush (image);

          g_list_free (layers);
        }
      else if (status != GIMP_PDB_CANCEL)
        {
          gimp_message (gimp, G_OBJECT (display), GIMP_MESSAGE_ERROR,
                        _("Opening '%s' failed:\n\n%s"),
                        gimp_file_get_utf8_name (file),
                        error ? error->message : "");
        }

      g_clear_error (&error);
    }

  g_clear_object (&file);
  gtk_widget_destroy (dialog);
}

static void
gimp_frame_tool_choose_image (GimpTool    *tool,
                              GimpDisplay *display,
                              GimpLayer   *frame)
{
  GtkWidget     *dialog;
  GtkFileFilter *filter;

  dialog =
    gtk_file_chooser_dialog_new (_("Place Image in Frame"),
                                 GTK_WINDOW (gtk_widget_get_toplevel (GTK_WIDGET (gimp_display_get_shell (display)))),
                                 GTK_FILE_CHOOSER_ACTION_OPEN,

                                 _("_Leave Empty"), GTK_RESPONSE_CANCEL,
                                 _("_Place"),       GTK_RESPONSE_OK,

                                 NULL);

  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
  gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
  gtk_window_set_destroy_with_parent (GTK_WINDOW (dialog), TRUE);

  filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (filter, _("Images"));
  gtk_file_filter_add_pixbuf_formats (filter);
  gtk_file_filter_add_mime_type (filter, "image/*");
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (dialog), filter);

  filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (filter, _("All files"));
  gtk_file_filter_add_pattern (filter, "*");
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (dialog), filter);

  g_object_set_data_full (G_OBJECT (dialog), "frame", g_object_ref (frame),
                          g_object_unref);

  g_signal_connect_object (dialog, "response",
                           G_CALLBACK (frame_image_response),
                           display, 0);

  gtk_window_present (GTK_WINDOW (dialog));
}


/*  artboard  */

void
gimp_artboard_tool_register (GimpToolRegisterCallback  callback,
                             gpointer                  data)
{
  (* callback) (gimp_artboard_tool_get_type (),
                GIMP_TYPE_LAYOUT_OPTIONS,
                gimp_artboard_options_gui,
                0,
                "gimp-artboard-tool",
                _("Artboard"),
                _("Artboard Tool: Keep several designs side by side in one "
                  "image"),
                N_("Art_board"), NULL,
                NULL, GIMP_HELP_TOOL_ARTBOARD,
                "gimp-tool-artboard",
                data);
}

static void
gimp_artboard_tool_class_init (GimpArtboardToolClass *klass)
{
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  tool_class->button_release = gimp_artboard_tool_button_release;

  draw_tool_class->draw      = gimp_artboard_tool_draw;

  klass->status = _("Drag to draw an artboard, or click to add one of the set "
                    "size beside the others");
}

static void
gimp_artboard_tool_init (GimpArtboardTool *tool)
{
}

static void
gimp_artboard_tool_button_release (GimpTool              *tool,
                                   const GimpCoords      *coords,
                                   guint32                time,
                                   GdkModifierType        state,
                                   GimpButtonReleaseType  release_type,
                                   GimpDisplay           *display)
{
  GimpLayoutOptions *options = GIMP_LAYOUT_TOOL_GET_OPTIONS (tool);
  GimpImage         *image   = gimp_display_get_image (display);
  GimpLayer         *artboard;
  GimpContainer     *children;
  GeglRectangle      rect;
  gboolean           drag;

  drag = gimp_frame_tool_finish (tool, &rect);

  if (release_type == GIMP_BUTTON_RELEASE_CANCEL)
    return;

  if (! drag)
    {
      GList *artboards = gimp_image_get_artboards (image);
      GList *list;

      rect.x      = gimp_image_get_width (image) + ARTBOARD_GAP;
      rect.y      = 0;
      rect.width  = options->artboard_width;
      rect.height = options->artboard_height;

      for (list = artboards; list; list = g_list_next (list))
        {
          GeglRectangle other;

          if (gimp_frame_get_rect (list->data, &other))
            rect.y = (list == artboards) ? other.y : MIN (rect.y, other.y);
        }

      g_list_free (artboards);
    }

  if (MAX ((gint64) rect.x + rect.width,  gimp_image_get_width  (image)) -
      MIN (rect.x, 0) > GIMP_MAX_IMAGE_SIZE ||
      MAX ((gint64) rect.y + rect.height, gimp_image_get_height (image)) -
      MIN (rect.y, 0) > GIMP_MAX_IMAGE_SIZE)
    {
      gimp_tool_message_literal (tool, display,
                                 _("The image would become too large."));
      return;
    }

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  artboard = gimp_image_add_artboard (image,
                                      gimp_get_user_context (display->gimp),
                                      &rect, options->artboard_white);

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

  /*  what is added next belongs on the artboard  */
  children = gimp_viewable_get_children (GIMP_VIEWABLE (artboard));

  if (children && gimp_container_get_n_children (children) > 0)
    {
      GList *selection;

      selection = g_list_prepend (NULL,
                                  gimp_container_get_first_child (children));
      gimp_image_set_selected_layers (image, selection);
      g_list_free (selection);
    }

  gimp_image_flush (image);
}

static void
gimp_artboard_tool_draw (GimpDrawTool *draw_tool)
{
  GimpImage *image = gimp_display_get_image (draw_tool->display);
  gdouble    px    = gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (draw_tool),
                                                  1.0);
  GList     *artboards;
  GList     *list;

  if (! image)
    return;

  artboards = gimp_image_get_artboards (image);

  for (list = artboards; list; list = g_list_next (list))
    {
      GeglRectangle rect;

      if (gimp_frame_get_rect (list->data, &rect))
        {
          gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                        rect.x, rect.y,
                                        rect.width, rect.height);
          gimp_draw_tool_add_text (draw_tool,
                                   rect.x + 4 * px, rect.y + 3 * px, 11.0,
                                   (gchar *) gimp_object_get_name (list->data));
        }
    }

  g_list_free (artboards);

  GIMP_DRAW_TOOL_CLASS (gimp_artboard_tool_parent_class)->draw (draw_tool);
}
