/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppentools.c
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
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "core/gimpimage.h"
#include "core/gimpimage-undo-push.h"

#include "path/gimpanchor.h"
#include "path/gimppath.h"
#include "path/gimppath-fit.h"
#include "path/gimpstroke.h"

#include "display/gimpdisplay.h"

#include "widgets/gimphelp-ids.h"

#include "gimplayoutoptions.h"
#include "gimpoverlaytool.h"
#include "gimppentools.h"
#include "gimptoolcontrol.h"
#include "gimptools-utils.h"

#include "gimp-intl.h"


#define REACH 8.0    /*  pixels on the screen  */


/*  common functions  */

/*  Returns the selected path, or a new one. NULL if it can't be changed.  */
static GimpPath *
get_path_for_drawing (GimpTool    *tool,
                      GimpDisplay *display)
{
  GimpImage *image = gimp_display_get_image (display);
  GList     *paths = gimp_image_get_selected_paths (image);
  GimpItem  *locked;
  GimpPath  *path;

  if (g_list_length (paths) != 1)
    {
      path = gimp_path_new (image, _("Path"));
      gimp_item_set_visible (GIMP_ITEM (path), TRUE, FALSE);
      gimp_image_add_path (image, path, GIMP_IMAGE_ACTIVE_PARENT, -1, TRUE);

      return path;
    }

  path = paths->data;

  if (gimp_item_is_content_locked  (GIMP_ITEM (path), &locked) ||
      gimp_item_is_position_locked (GIMP_ITEM (path), &locked))
    {
      gimp_tool_message_literal (tool, display,
                                 _("The selected path is locked."));
      gimp_tools_blink_lock_box (display->gimp,
                                 locked ? locked : GIMP_ITEM (path));
      return NULL;
    }

  if (! gimp_item_get_visible (GIMP_ITEM (path)))
    gimp_item_set_visible (GIMP_ITEM (path), TRUE, FALSE);

  return path;
}


/*  freeform pen  */

typedef struct
{
  GimpOverlayTool  parent_instance;

  GArray          *points;    /*  GimpCoords  */
} GimpFreeformPenTool;

typedef GimpOverlayToolClass GimpFreeformPenToolClass;

G_DEFINE_TYPE (GimpFreeformPenTool, gimp_freeform_pen_tool,
               GIMP_TYPE_OVERLAY_TOOL)

void
gimp_freeform_pen_tool_register (GimpToolRegisterCallback  callback,
                                 gpointer                  data)
{
  (* callback) (gimp_freeform_pen_tool_get_type (),
                GIMP_TYPE_LAYOUT_OPTIONS,
                gimp_freeform_pen_options_gui,
                0,
                "gimp-freeform-pen-tool",
                _("Freeform Pen"),
                _("Freeform Pen Tool: Draw a path by hand"),
                N_("Freefor_m Pen"), NULL,
                NULL, GIMP_HELP_TOOL_FREEFORM_PEN,
                "gimp-tool-freeform-pen",
                data);
}

static void
gimp_freeform_pen_tool_finalize (GObject *object)
{
  g_array_free (((GimpFreeformPenTool *) object)->points, TRUE);

  G_OBJECT_CLASS (gimp_freeform_pen_tool_parent_class)->finalize (object);
}

/*  whether the pointer is back where it started  */
static gboolean
gimp_freeform_pen_tool_is_closed (GimpFreeformPenTool *pen)
{
  const GimpCoords *first;
  const GimpCoords *last;
  gdouble           reach;
  guint             i;

  if (pen->points->len < 8)
    return FALSE;

  reach = gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (pen), REACH);
  first = &g_array_index (pen->points, GimpCoords, 0);
  last  = &g_array_index (pen->points, GimpCoords, pen->points->len - 1);

  if (hypot (last->x - first->x, last->y - first->y) > reach)
    return FALSE;

  /*  a short line that never got away from its start is not a shape  */
  for (i = 0; i < pen->points->len; i++)
    {
      const GimpCoords *c = &g_array_index (pen->points, GimpCoords, i);

      if (hypot (c->x - first->x, c->y - first->y) > 3.0 * reach)
        return TRUE;
    }

  return FALSE;
}

static void
gimp_freeform_pen_tool_control (GimpTool       *tool,
                                GimpToolAction  action,
                                GimpDisplay    *display)
{
  if (action == GIMP_TOOL_ACTION_HALT)
    g_array_set_size (((GimpFreeformPenTool *) tool)->points, 0);

  GIMP_TOOL_CLASS (gimp_freeform_pen_tool_parent_class)->control (tool, action,
                                                                  display);
}

static void
gimp_freeform_pen_tool_button_press (GimpTool            *tool,
                                     const GimpCoords    *coords,
                                     guint32              time,
                                     GdkModifierType      state,
                                     GimpButtonPressType  press_type,
                                     GimpDisplay         *display)
{
  GimpFreeformPenTool *pen = (GimpFreeformPenTool *) tool;

  gimp_overlay_tool_begin (GIMP_OVERLAY_TOOL (tool), coords, display);

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
  g_array_set_size (pen->points, 0);
  g_array_append_val (pen->points, *coords);
  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_freeform_pen_tool_motion (GimpTool         *tool,
                               const GimpCoords *coords,
                               guint32           time,
                               GdkModifierType   state,
                               GimpDisplay      *display)
{
  GimpFreeformPenTool *pen = (GimpFreeformPenTool *) tool;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
  g_array_append_val (pen->points, *coords);
  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_freeform_pen_tool_button_release (GimpTool              *tool,
                                       const GimpCoords      *coords,
                                       guint32                time,
                                       GdkModifierType        state,
                                       GimpButtonReleaseType  release_type,
                                       GimpDisplay           *display)
{
  GimpFreeformPenTool *pen    = (GimpFreeformPenTool *) tool;
  GimpImage           *image  = gimp_display_get_image (display);
  gboolean             closed = gimp_freeform_pen_tool_is_closed (pen);
  GimpPath            *path;

  gimp_overlay_tool_end (GIMP_OVERLAY_TOOL (tool));

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  if (release_type != GIMP_BUTTON_RELEASE_CANCEL &&
      release_type != GIMP_BUTTON_RELEASE_CLICK  &&
      pen->points->len > 1                       &&
      (path = get_path_for_drawing (tool, display)))
    {
      GimpStroke *stroke;

      stroke =
        gimp_bezier_stroke_new_fitted ((GimpCoords *) pen->points->data,
                                       pen->points->len,
                                       GIMP_LAYOUT_TOOL_GET_OPTIONS (tool)->curve_fit,
                                       closed);

      gimp_image_undo_push_path_mod (image, _("Draw Path"), path);

      gimp_path_freeze (path);
      gimp_path_stroke_add (path, stroke);
      gimp_path_thaw (path);

      g_object_unref (stroke);

      gimp_image_flush (image);
    }

  g_array_set_size (pen->points, 0);

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_freeform_pen_tool_draw (GimpDrawTool *draw_tool)
{
  GimpFreeformPenTool *pen    = (GimpFreeformPenTool *) draw_tool;
  GArray              *points = pen->points;

  if (points->len > 1)
    {
      const GimpCoords *first = &g_array_index (points, GimpCoords, 0);

      gimp_draw_tool_add_strokes (draw_tool, first, points->len, NULL, FALSE);

      if (gimp_freeform_pen_tool_is_closed (pen))
        gimp_draw_tool_add_handle (draw_tool, GIMP_HANDLE_CIRCLE,
                                   first->x, first->y, 13, 13,
                                   GIMP_HANDLE_ANCHOR_CENTER);
    }
}

static void
gimp_freeform_pen_tool_class_init (GimpFreeformPenToolClass *klass)
{
  GObjectClass      *object_class    = G_OBJECT_CLASS (klass);
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  object_class->finalize     = gimp_freeform_pen_tool_finalize;

  tool_class->control        = gimp_freeform_pen_tool_control;
  tool_class->button_press   = gimp_freeform_pen_tool_button_press;
  tool_class->button_release = gimp_freeform_pen_tool_button_release;
  tool_class->motion         = gimp_freeform_pen_tool_motion;

  draw_tool_class->draw      = gimp_freeform_pen_tool_draw;

  klass->status = _("Drag to draw a path, end where you started to close it");
}

static void
gimp_freeform_pen_tool_init (GimpFreeformPenTool *pen)
{
  GimpTool *tool = GIMP_TOOL (pen);

  pen->points = g_array_new (FALSE, FALSE, sizeof (GimpCoords));

  gimp_tool_control_set_motion_mode (tool->control, GIMP_MOTION_MODE_EXACT);
  gimp_tool_control_set_wants_click (tool->control, TRUE);
  gimp_tool_control_set_precision   (tool->control,
                                     GIMP_CURSOR_PRECISION_SUBPIXEL);
  gimp_tool_control_set_tool_cursor (tool->control, GIMP_TOOL_CURSOR_PATHS);
}


/*  curvature pen  */

typedef struct
{
  GimpOverlayTool  parent_instance;

  /*  the curve that is being edited  */
  GimpPath        *path;
  gint             stroke;     /*  its position in the path               */
  GArray          *points;     /*  GimpCoords                             */
  GArray          *corners;    /*  gboolean                               */
  gboolean         closed;

  gboolean         drawing;    /*  whether a click adds to the end        */
  gint             selected;   /*  a point, or -1                         */
  gboolean         dragging;
  gboolean         undo_pushed;
  GimpCoords       start;
} GimpCurvaturePenTool;

typedef GimpOverlayToolClass GimpCurvaturePenToolClass;

G_DEFINE_TYPE (GimpCurvaturePenTool, gimp_curvature_pen_tool,
               GIMP_TYPE_OVERLAY_TOOL)

#define POINT(pen,i)  g_array_index ((pen)->points, GimpCoords, i)
#define CORNER(pen,i) g_array_index ((pen)->corners, gboolean, i)

void
gimp_curvature_pen_tool_register (GimpToolRegisterCallback  callback,
                                  gpointer                  data)
{
  (* callback) (gimp_curvature_pen_tool_get_type (),
                GIMP_TYPE_LAYOUT_OPTIONS,
                NULL,
                0,
                "gimp-curvature-pen-tool",
                _("Curvature Pen"),
                _("Curvature Pen Tool: Click points to draw a smooth path "
                  "through them"),
                N_("C_urvature Pen"), NULL,
                NULL, GIMP_HELP_TOOL_CURVATURE_PEN,
                "gimp-tool-curvature-pen",
                data);
}

static void
gimp_curvature_pen_tool_reset (GimpCurvaturePenTool *pen)
{
  g_clear_weak_pointer (&pen->path);

  g_array_set_size (pen->points, 0);
  g_array_set_size (pen->corners, 0);

  pen->stroke   = -1;
  pen->selected = -1;
  pen->closed   = FALSE;
  pen->drawing  = FALSE;
  pen->dragging = FALSE;
}

static void
gimp_curvature_pen_tool_dispose (GObject *object)
{
  gimp_curvature_pen_tool_reset ((GimpCurvaturePenTool *) object);

  G_OBJECT_CLASS (gimp_curvature_pen_tool_parent_class)->dispose (object);
}

static void
gimp_curvature_pen_tool_finalize (GObject *object)
{
  GimpCurvaturePenTool *pen = (GimpCurvaturePenTool *) object;

  g_array_free (pen->points, TRUE);
  g_array_free (pen->corners, TRUE);

  G_OBJECT_CLASS (gimp_curvature_pen_tool_parent_class)->finalize (object);
}

static GimpStroke *
get_stroke (GimpPath *path,
            gint      index)
{
  GimpStroke *stroke = NULL;

  if (index < 0)
    return NULL;

  while ((stroke = gimp_path_stroke_get_next (path, stroke)) && index-- > 0);

  return stroke;
}

/*  Reads the points of a stroke. A point is a corner if it has no handles.  */
static void
read_stroke (GimpStroke *stroke,
             GArray     *points,
             GArray     *corners,
             gboolean   *closed)
{
  GArray *anchors = gimp_stroke_control_points_get (stroke, closed);
  guint   i;

  g_array_set_size (points, 0);
  g_array_set_size (corners, 0);

  for (i = 0; anchors && i < anchors->len; i++)
    {
      const GimpAnchor *anchor = &g_array_index (anchors, GimpAnchor, i);

      if (anchor->type == GIMP_ANCHOR_ANCHOR)
        {
          gboolean corner = TRUE;
          gint     k;

          for (k = (gint) i - 1; k <= (gint) i + 1; k += 2)
            if (k >= 0 && k < anchors->len)
              {
                const GimpAnchor *control = &g_array_index (anchors,
                                                            GimpAnchor, k);

                if (hypot (control->position.x - anchor->position.x,
                           control->position.y - anchor->position.y) > 0.01)
                  corner = FALSE;
              }

          g_array_append_val (points, anchor->position);
          g_array_append_val (corners, corner);
        }
    }

  if (anchors)
    g_array_free (anchors, TRUE);

  /*  with two points there are no handles, that does not make them corners  */
  if (! *closed && corners->len <= 2)
    for (i = 0; i < corners->len; i++)
      g_array_index (corners, gboolean, i) = FALSE;
}

/*  Undo or another tool can change the path at any time, so look at it again
 *  before using the points.
 */
static void
gimp_curvature_pen_tool_sync (GimpCurvaturePenTool *pen,
                              GimpImage            *image)
{
  GimpStroke *stroke;
  GArray     *points;
  GArray     *corners;
  gboolean    closed;
  gboolean    same;
  guint       i;

  if (! pen->path)
    return;

  if (! gimp_item_is_attached (GIMP_ITEM (pen->path)) ||
      gimp_item_get_image (GIMP_ITEM (pen->path)) != image ||
      ! g_list_find (gimp_image_get_selected_paths (image), pen->path))
    {
      gimp_curvature_pen_tool_reset (pen);
      return;
    }

  points  = g_array_new (FALSE, FALSE, sizeof (GimpCoords));
  corners = g_array_new (FALSE, FALSE, sizeof (gboolean));
  stroke  = get_stroke (pen->path, pen->stroke);

  if (! stroke)
    {
      gimp_curvature_pen_tool_reset (pen);
    }
  else
    {
      read_stroke (stroke, points, corners, &closed);

      same = (closed == pen->closed && points->len == pen->points->len);

      for (i = 0; same && i < points->len; i++)
        {
          const GimpCoords *c = &g_array_index (points, GimpCoords, i);

          same = hypot (c->x - POINT (pen, i).x, c->y - POINT (pen, i).y) < 0.01;
        }

      if (! same)
        {
          g_array_set_size (pen->points, 0);
          g_array_set_size (pen->corners, 0);
          g_array_append_vals (pen->points, points->data, points->len);
          g_array_append_vals (pen->corners, corners->data, corners->len);

          pen->closed   = closed;
          pen->selected = -1;

          if (closed)
            pen->drawing = FALSE;
        }
    }

  g_array_free (points, TRUE);
  g_array_free (corners, TRUE);
}

/*  Makes the stroke of @path that has a point at the position the current one,
 *  or the one whose line goes through it
 */
static void
gimp_curvature_pen_tool_pick_stroke (GimpCurvaturePenTool *pen,
                                     GimpPath             *path,
                                     const GimpCoords     *coords,
                                     gdouble               reach)
{
  GimpStroke *stroke = NULL;
  GimpStroke *found  = NULL;
  gint        index  = 0;
  gint        found_index = -1;
  gdouble     best   = reach;

  while ((stroke = gimp_path_stroke_get_next (path, stroke)))
    {
      GimpCoords  nearest;
      GimpAnchor *start, *end;
      gdouble     pos;
      gdouble     distance;

      distance = gimp_stroke_nearest_point_get (stroke, coords, 0.5,
                                                &nearest, &start, &end, &pos);

      if (distance >= 0.0 && distance <= best)
        {
          best        = distance;
          found       = stroke;
          found_index = index;
        }

      index++;
    }

  if (found)
    {
      gimp_curvature_pen_tool_reset (pen);

      g_set_weak_pointer (&pen->path, path);
      pen->stroke = found_index;

      read_stroke (found, pen->points, pen->corners, &pen->closed);
    }
}

/*  Replaces the stroke in the path  */
static void
gimp_curvature_pen_tool_update_path (GimpCurvaturePenTool *pen,
                                     const gchar          *undo_desc)
{
  GimpImage  *image = gimp_item_get_image (GIMP_ITEM (pen->path));
  GimpStroke *old   = get_stroke (pen->path, pen->stroke);

  if (undo_desc)
    gimp_image_undo_push_path_mod (image, undo_desc, pen->path);

  gimp_path_freeze (pen->path);

  if (old)
    gimp_path_stroke_remove (pen->path, old);

  if (pen->points->len > 0)
    {
      GimpStroke *stroke;

      stroke = gimp_bezier_stroke_new_smooth ((GimpCoords *) pen->points->data,
                                              (gboolean *) pen->corners->data,
                                              pen->points->len,
                                              pen->closed);
      gimp_path_stroke_add (pen->path, stroke);
      g_object_unref (stroke);

      pen->stroke = gimp_path_get_n_strokes (pen->path) - 1;
    }

  gimp_path_thaw (pen->path);

  if (pen->points->len == 0)
    gimp_curvature_pen_tool_reset (pen);

  gimp_image_flush (image);
}

static gint
gimp_curvature_pen_tool_pick_point (GimpCurvaturePenTool *pen,
                                    const GimpCoords     *coords,
                                    gdouble               reach)
{
  gint    found = -1;
  gdouble best  = reach;
  guint   i;

  for (i = 0; i < pen->points->len; i++)
    {
      gdouble distance = hypot (POINT (pen, i).x - coords->x,
                                POINT (pen, i).y - coords->y);

      if (distance <= best)
        {
          best  = distance;
          found = i;
        }
    }

  return found;
}

/*  Returns the point before the place where the line goes through the
 *  position, or -1
 */
static gint
gimp_curvature_pen_tool_pick_segment (GimpCurvaturePenTool *pen,
                                      const GimpCoords     *coords,
                                      gdouble               reach)
{
  GimpStroke *stroke;
  GimpCoords  nearest;
  GimpAnchor *start = NULL;
  GimpAnchor *end   = NULL;
  gdouble     pos;
  gdouble     distance;
  guint       i;

  if (! pen->path || pen->points->len < 2 ||
      ! (stroke = get_stroke (pen->path, pen->stroke)))
    return -1;

  distance = gimp_stroke_nearest_point_get (stroke, coords, 0.5,
                                            &nearest, &start, &end, &pos);

  if (distance < 0.0 || distance > reach || ! start)
    return -1;

  for (i = 0; i < pen->points->len; i++)
    if (hypot (POINT (pen, i).x - start->position.x,
               POINT (pen, i).y - start->position.y) < 0.01)
      return i;

  return -1;
}

static void
gimp_curvature_pen_tool_control (GimpTool       *tool,
                                 GimpToolAction  action,
                                 GimpDisplay    *display)
{
  if (action == GIMP_TOOL_ACTION_HALT)
    gimp_curvature_pen_tool_reset ((GimpCurvaturePenTool *) tool);

  GIMP_TOOL_CLASS (gimp_curvature_pen_tool_parent_class)->control (tool, action,
                                                                   display);
}

static void
gimp_curvature_pen_tool_button_press (GimpTool            *tool,
                                      const GimpCoords    *coords,
                                      guint32              time,
                                      GdkModifierType      state,
                                      GimpButtonPressType  press_type,
                                      GimpDisplay         *display)
{
  GimpCurvaturePenTool *pen   = (GimpCurvaturePenTool *) tool;
  GimpImage            *image = gimp_display_get_image (display);
  GList                *paths;
  gboolean              corner = (state & GDK_MOD1_MASK) != 0;
  gdouble               reach;
  gint                  index;

  gimp_overlay_tool_begin (GIMP_OVERLAY_TOOL (tool), coords, display);

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  reach = gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (tool), REACH);

  gimp_curvature_pen_tool_sync (pen, image);

  index = gimp_curvature_pen_tool_pick_point (pen, coords, reach);

  if (press_type == GIMP_BUTTON_PRESS_DOUBLE)
    {
      if (index >= 0)
        {
          CORNER (pen, index) = ! CORNER (pen, index);
          gimp_curvature_pen_tool_update_path (pen, _("Change Corner"));
        }

      gimp_overlay_tool_end (GIMP_OVERLAY_TOOL (tool));
      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
      return;
    }

  pen->dragging    = FALSE;
  pen->undo_pushed = FALSE;
  pen->start       = *coords;

  /*  not drawing: other parts of the path can be picked  */
  paths = gimp_image_get_selected_paths (image);

  if (index < 0 && ! pen->drawing && g_list_length (paths) == 1 &&
      gimp_curvature_pen_tool_pick_segment (pen, coords, reach) < 0)
    {
      gimp_curvature_pen_tool_pick_stroke (pen, paths->data, coords, reach);
      index = gimp_curvature_pen_tool_pick_point (pen, coords, reach);
    }

  if (index == 0 && pen->drawing && ! pen->closed && pen->points->len > 2)
    {
      /*  back at the first point  */
      pen->closed   = TRUE;
      pen->drawing  = FALSE;
      pen->selected = 0;
      gimp_curvature_pen_tool_update_path (pen, _("Close Path"));
      pen->undo_pushed = TRUE;
    }
  else if (index >= 0)
    {
      pen->selected = index;

      /*  the end of an open curve goes on from there  */
      if (! pen->closed && index == pen->points->len - 1)
        pen->drawing = TRUE;

      if (corner)
        {
          CORNER (pen, index) = ! CORNER (pen, index);
          gimp_curvature_pen_tool_update_path (pen, _("Change Corner"));
          pen->undo_pushed = TRUE;
        }
    }
  else
    {
      gint after = gimp_curvature_pen_tool_pick_segment (pen, coords, reach);

      if (after < 0 && ! pen->drawing)
        {
          GimpPath *path;

          gimp_curvature_pen_tool_reset (pen);

          path = get_path_for_drawing (tool, display);

          if (! path)
            {
              gimp_overlay_tool_end (GIMP_OVERLAY_TOOL (tool));
              gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
              return;
            }

          g_set_weak_pointer (&pen->path, path);
          pen->drawing = TRUE;
        }

      index = (after < 0) ? pen->points->len : after + 1;

      g_array_insert_val (pen->points, index, *coords);
      g_array_insert_val (pen->corners, index, corner);

      pen->selected = index;
      gimp_curvature_pen_tool_update_path (pen, _("Add Point"));
      pen->undo_pushed = TRUE;
    }

  pen->dragging = (pen->selected >= 0);

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_curvature_pen_tool_motion (GimpTool         *tool,
                                const GimpCoords *coords,
                                guint32           time,
                                GdkModifierType   state,
                                GimpDisplay      *display)
{
  GimpCurvaturePenTool *pen = (GimpCurvaturePenTool *) tool;

  if (! pen->dragging || ! pen->path || pen->selected >= pen->points->len)
    return;

  /*  a click should not move the point  */
  if (hypot (coords->x - pen->start.x, coords->y - pen->start.y) <
      gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (tool), 3.0))
    return;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  POINT (pen, pen->selected) = *coords;

  gimp_curvature_pen_tool_update_path (pen,
                                       pen->undo_pushed ?
                                       NULL : _("Move Point"));
  pen->undo_pushed = TRUE;

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_curvature_pen_tool_button_release (GimpTool              *tool,
                                        const GimpCoords      *coords,
                                        guint32                time,
                                        GdkModifierType        state,
                                        GimpButtonReleaseType  release_type,
                                        GimpDisplay           *display)
{
  if (! gimp_tool_control_is_active (tool->control))
    return;

  gimp_overlay_tool_end (GIMP_OVERLAY_TOOL (tool));

  ((GimpCurvaturePenTool *) tool)->dragging = FALSE;
}

static gboolean
gimp_curvature_pen_tool_key_press (GimpTool    *tool,
                                   GdkEventKey *kevent,
                                   GimpDisplay *display)
{
  GimpCurvaturePenTool *pen = (GimpCurvaturePenTool *) tool;

  if (display == tool->display && pen->path)
    {
      switch (kevent->keyval)
        {
        case GDK_KEY_Return:
        case GDK_KEY_KP_Enter:
        case GDK_KEY_ISO_Enter:
        case GDK_KEY_Escape:
          gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
          gimp_curvature_pen_tool_reset (pen);
          gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
          return TRUE;

        case GDK_KEY_Delete:
        case GDK_KEY_KP_Delete:
        case GDK_KEY_BackSpace:
          gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

          gimp_curvature_pen_tool_sync (pen, gimp_display_get_image (display));

          if (pen->path && pen->selected >= 0 &&
              pen->selected < pen->points->len)
            {
              g_array_remove_index (pen->points,  pen->selected);
              g_array_remove_index (pen->corners, pen->selected);

              if (pen->points->len < 3)
                pen->closed = FALSE;

              pen->selected = MIN (pen->selected, (gint) pen->points->len - 1);

              gimp_curvature_pen_tool_update_path (pen, _("Remove Point"));
            }

          gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
          return TRUE;
        }
    }

  return GIMP_TOOL_CLASS (gimp_curvature_pen_tool_parent_class)->key_press
    (tool, kevent, display);
}

static void
gimp_curvature_pen_tool_draw (GimpDrawTool *draw_tool)
{
  GimpCurvaturePenTool *pen   = (GimpCurvaturePenTool *) draw_tool;
  GimpImage            *image = gimp_display_get_image (draw_tool->display);
  guint                 i;

  if (! image)
    return;

  if (! pen->dragging)
    gimp_curvature_pen_tool_sync (pen, image);

  if (! pen->path)
    return;

  /*  what the next click would do  */
  if (pen->drawing && ! pen->dragging && ! pen->closed && pen->points->len > 0)
    {
      GArray     *points  = g_array_copy (pen->points);
      GArray     *corners = g_array_copy (pen->corners);
      GimpCoords  hover   = GIMP_OVERLAY_TOOL (pen)->hover;
      GimpCoords  last    = POINT (pen, pen->points->len - 1);
      gboolean    no      = FALSE;
      gboolean    closed;
      GimpStroke *stroke;
      GArray     *line;

      /*  right after a click, the pointer still is at the last point  */
      if (hypot (hover.x - last.x, hover.y - last.y) >
          gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (pen), REACH))
        {
          g_array_append_val (points,  hover);
          g_array_append_val (corners, no);
        }

      stroke = gimp_bezier_stroke_new_smooth ((GimpCoords *) points->data,
                                              (gboolean *) corners->data,
                                              points->len, FALSE);
      line = gimp_stroke_interpolate (stroke, 1.0, &closed);

      if (line)
        {
          gimp_draw_tool_add_strokes (draw_tool, (GimpCoords *) line->data,
                                      line->len, NULL, FALSE);
          g_array_free (line, TRUE);
        }

      g_object_unref (stroke);
      g_array_free (points, TRUE);
      g_array_free (corners, TRUE);
    }

  for (i = 0; i < pen->points->len; i++)
    {
      gboolean selected = (i == pen->selected);

      gimp_draw_tool_add_handle (draw_tool,
                                 CORNER (pen, i) ?
                                 (selected ? GIMP_HANDLE_FILLED_SQUARE :
                                             GIMP_HANDLE_SQUARE) :
                                 (selected ? GIMP_HANDLE_FILLED_CIRCLE :
                                             GIMP_HANDLE_CIRCLE),
                                 POINT (pen, i).x, POINT (pen, i).y,
                                 9, 9, GIMP_HANDLE_ANCHOR_CENTER);
    }
}

static void
gimp_curvature_pen_tool_class_init (GimpCurvaturePenToolClass *klass)
{
  GObjectClass      *object_class    = G_OBJECT_CLASS (klass);
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  object_class->dispose      = gimp_curvature_pen_tool_dispose;
  object_class->finalize     = gimp_curvature_pen_tool_finalize;

  tool_class->control        = gimp_curvature_pen_tool_control;
  tool_class->button_press   = gimp_curvature_pen_tool_button_press;
  tool_class->button_release = gimp_curvature_pen_tool_button_release;
  tool_class->motion         = gimp_curvature_pen_tool_motion;
  tool_class->key_press      = gimp_curvature_pen_tool_key_press;

  draw_tool_class->draw      = gimp_curvature_pen_tool_draw;

  klass->status = _("Click to add a point, double-click one to make it a "
                    "corner, Enter ends the path");
}

static void
gimp_curvature_pen_tool_init (GimpCurvaturePenTool *pen)
{
  GimpTool *tool = GIMP_TOOL (pen);

  pen->points   = g_array_new (FALSE, FALSE, sizeof (GimpCoords));
  pen->corners  = g_array_new (FALSE, FALSE, sizeof (gboolean));
  pen->stroke   = -1;
  pen->selected = -1;

  gimp_tool_control_set_wants_double_click (tool->control, TRUE);
  gimp_tool_control_set_precision          (tool->control,
                                            GIMP_CURSOR_PRECISION_SUBPIXEL);
  gimp_tool_control_set_tool_cursor        (tool->control,
                                            GIMP_TOOL_CURSOR_PATHS);
}
