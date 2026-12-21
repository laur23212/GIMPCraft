/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpperspectivecroptool.c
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

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "core/gimp-transform-utils.h"
#include "core/gimp.h"
#include "core/gimpimage.h"
#include "core/gimpimage-transform.h"
#include "core/gimpprogress.h"

#include "display/gimpdisplay.h"

#include "widgets/gimphelp-ids.h"

#include "gimplayoutoptions.h"
#include "gimpoverlaytool.h"
#include "gimpperspectivecroptool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


#define REACH      8.0    /*  pixels on the screen  */
#define GRID_LINES 3

/*  what a drag moves: a corner (0 to 3), a side, or everything  */
enum
{
  DRAG_NONE = -1,
  DRAG_SIDE = 4,
  DRAG_ALL  = 8,
  DRAG_NEW  = 9
};


typedef struct
{
  GimpOverlayTool  parent_instance;

  /*  top left, top right, bottom right, bottom left  */
  GimpVector2      points[4];
  gint             n_points;
  gint             drag;
  gboolean         adding;       /*  this click adds a corner  */
  GimpVector2      start;
  GimpVector2      start_points[4];
} GimpPerspectiveCropTool;

typedef GimpOverlayToolClass GimpPerspectiveCropToolClass;


static void       gimp_perspective_crop_tool_control        (GimpTool              *tool,
                                                             GimpToolAction         action,
                                                             GimpDisplay           *display);
static void       gimp_perspective_crop_tool_button_press   (GimpTool              *tool,
                                                             const GimpCoords      *coords,
                                                             guint32                time,
                                                             GdkModifierType        state,
                                                             GimpButtonPressType    press_type,
                                                             GimpDisplay           *display);
static void       gimp_perspective_crop_tool_button_release (GimpTool              *tool,
                                                             const GimpCoords      *coords,
                                                             guint32                time,
                                                             GdkModifierType        state,
                                                             GimpButtonReleaseType  release_type,
                                                             GimpDisplay           *display);
static void       gimp_perspective_crop_tool_motion         (GimpTool              *tool,
                                                             const GimpCoords      *coords,
                                                             guint32                time,
                                                             GdkModifierType        state,
                                                             GimpDisplay           *display);
static gboolean   gimp_perspective_crop_tool_key_press      (GimpTool              *tool,
                                                             GdkEventKey           *kevent,
                                                             GimpDisplay           *display);
static void       gimp_perspective_crop_tool_oper_update    (GimpTool              *tool,
                                                             const GimpCoords      *coords,
                                                             GdkModifierType        state,
                                                             gboolean               proximity,
                                                             GimpDisplay           *display);
static void       gimp_perspective_crop_tool_cursor_update  (GimpTool              *tool,
                                                             const GimpCoords      *coords,
                                                             GdkModifierType        state,
                                                             GimpDisplay           *display);
static void       gimp_perspective_crop_tool_options_notify (GimpTool              *tool,
                                                             GimpToolOptions       *options,
                                                             const GParamSpec      *pspec);
static void       gimp_perspective_crop_tool_draw           (GimpDrawTool          *draw_tool);

static void       gimp_perspective_crop_tool_commit         (GimpPerspectiveCropTool *crop);


G_DEFINE_TYPE (GimpPerspectiveCropTool, gimp_perspective_crop_tool,
               GIMP_TYPE_OVERLAY_TOOL)

#define parent_class gimp_perspective_crop_tool_parent_class


void
gimp_perspective_crop_tool_register (GimpToolRegisterCallback  callback,
                                     gpointer                  data)
{
  (* callback) (gimp_perspective_crop_tool_get_type (),
                GIMP_TYPE_LAYOUT_OPTIONS,
                gimp_perspective_crop_options_gui,
                0,
                "gimp-perspective-crop-tool",
                _("Perspective Crop"),
                _("Perspective Crop Tool: Crop to a tilted rectangle, such as "
                  "a sign or a sheet of paper, and straighten it"),
                N_("Perspective Cr_op"), NULL,
                NULL, GIMP_HELP_TOOL_PERSPECTIVE_CROP,
                "gimp-tool-perspective-crop",
                data);
}

static void
gimp_perspective_crop_tool_class_init (GimpPerspectiveCropToolClass *klass)
{
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  tool_class->control        = gimp_perspective_crop_tool_control;
  tool_class->button_press   = gimp_perspective_crop_tool_button_press;
  tool_class->button_release = gimp_perspective_crop_tool_button_release;
  tool_class->motion         = gimp_perspective_crop_tool_motion;
  tool_class->key_press      = gimp_perspective_crop_tool_key_press;
  tool_class->oper_update    = gimp_perspective_crop_tool_oper_update;
  tool_class->cursor_update  = gimp_perspective_crop_tool_cursor_update;
  tool_class->options_notify = gimp_perspective_crop_tool_options_notify;

  draw_tool_class->draw      = gimp_perspective_crop_tool_draw;
}

static void
gimp_perspective_crop_tool_init (GimpPerspectiveCropTool *crop)
{
  GimpTool *tool = GIMP_TOOL (crop);

  crop->drag = DRAG_NONE;

  gimp_tool_control_set_wants_double_click (tool->control, TRUE);
  gimp_tool_control_set_precision          (tool->control,
                                            GIMP_CURSOR_PRECISION_SUBPIXEL);
  gimp_tool_control_set_tool_cursor        (tool->control,
                                            GIMP_TOOL_CURSOR_CROP);
}

static void
gimp_perspective_crop_tool_control (GimpTool       *tool,
                                    GimpToolAction  action,
                                    GimpDisplay    *display)
{
  GimpPerspectiveCropTool *crop = (GimpPerspectiveCropTool *) tool;

  switch (action)
    {
    case GIMP_TOOL_ACTION_HALT:
      crop->n_points = 0;
      crop->drag     = DRAG_NONE;
      break;

    case GIMP_TOOL_ACTION_COMMIT:
      gimp_perspective_crop_tool_commit (crop);
      break;

    default:
      break;
    }

  GIMP_TOOL_CLASS (parent_class)->control (tool, action, display);
}

static gboolean
is_convex (const GimpVector2 *p)
{
  /*  this function wants the corners line by line  */
  return gimp_transform_polygon_is_convex (p[0].x, p[0].y, p[1].x, p[1].y,
                                           p[3].x, p[3].y, p[2].x, p[2].y);
}

/*  Four clicks can come in any order. Go around the center clockwise,
 *  beginning with the corner nearest to the top left.
 */
static void
sort_points (GimpVector2 *p)
{
  GimpVector2 center = { 0.0, 0.0 };
  GimpVector2 sorted[4];
  gdouble     angle[4];
  gint        first = 0;
  gint        i, j;

  for (i = 0; i < 4; i++)
    {
      center.x += p[i].x / 4.0;
      center.y += p[i].y / 4.0;
    }

  for (i = 0; i < 4; i++)
    angle[i] = atan2 (p[i].y - center.y, p[i].x - center.x);

  for (i = 0; i < 3; i++)
    for (j = i + 1; j < 4; j++)
      if (angle[j] < angle[i])
        {
          gdouble     a = angle[i];
          GimpVector2 v = p[i];

          angle[i] = angle[j];
          angle[j] = a;
          p[i]     = p[j];
          p[j]     = v;
        }

  for (i = 1; i < 4; i++)
    if (p[i].x + p[i].y < p[first].x + p[first].y)
      first = i;

  for (i = 0; i < 4; i++)
    sorted[i] = p[(first + i) % 4];

  memcpy (p, sorted, sizeof (sorted));
}

static gboolean
is_inside (const GimpVector2 *p,
           gdouble            x,
           gdouble            y)
{
  gboolean inside = FALSE;
  gint     i, j;

  for (i = 0, j = 3; i < 4; j = i++)
    if ((p[i].y > y) != (p[j].y > y) &&
        x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x)
      inside = ! inside;

  return inside;
}

static gint
gimp_perspective_crop_tool_pick (GimpPerspectiveCropTool *crop,
                                 const GimpCoords        *coords)
{
  gdouble reach = gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (crop), REACH);
  gint    i;

  for (i = 0; i < crop->n_points; i++)
    if (hypot (coords->x - crop->points[i].x,
               coords->y - crop->points[i].y) <= reach)
      return i;

  if (crop->n_points < 4)
    return DRAG_NONE;

  for (i = 0; i < 4; i++)
    {
      const GimpVector2 *a = &crop->points[i];
      const GimpVector2 *b = &crop->points[(i + 1) % 4];

      if (hypot (coords->x - (a->x + b->x) / 2.0,
                 coords->y - (a->y + b->y) / 2.0) <= reach)
        return DRAG_SIDE + i;
    }

  return is_inside (crop->points, coords->x, coords->y) ? DRAG_ALL : DRAG_NONE;
}

static void
gimp_perspective_crop_tool_button_press (GimpTool            *tool,
                                         const GimpCoords    *coords,
                                         guint32              time,
                                         GdkModifierType      state,
                                         GimpButtonPressType  press_type,
                                         GimpDisplay         *display)
{
  GimpPerspectiveCropTool *crop = (GimpPerspectiveCropTool *) tool;
  gint                     i;

  if (press_type == GIMP_BUTTON_PRESS_DOUBLE)
    {
      if (tool->display == display && crop->n_points == 4 &&
          is_inside (crop->points, coords->x, coords->y))
        {
          /*  end the drag of the second press  */
          crop->drag = DRAG_NONE;
          gimp_overlay_tool_end (GIMP_OVERLAY_TOOL (tool));

          gimp_tool_control (tool, GIMP_TOOL_ACTION_COMMIT, display);
        }

      return;
    }

  gimp_overlay_tool_begin (GIMP_OVERLAY_TOOL (tool), coords, display);

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  crop->start.x = coords->x;
  crop->start.y = coords->y;
  crop->drag    = gimp_perspective_crop_tool_pick (crop, coords);

  crop->adding = (crop->drag == DRAG_NONE && crop->n_points < 4);

  if (crop->adding)
    {
      if (crop->n_points == 0)
        crop->drag = DRAG_NEW;
      else
        crop->drag = crop->n_points;

      crop->points[crop->n_points].x = coords->x;
      crop->points[crop->n_points].y = coords->y;
      crop->n_points++;
    }

  for (i = 0; i < 4; i++)
    crop->start_points[i] = crop->points[i];

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_perspective_crop_tool_motion (GimpTool         *tool,
                                   const GimpCoords *coords,
                                   guint32           time,
                                   GdkModifierType   state,
                                   GimpDisplay      *display)
{
  GimpPerspectiveCropTool *crop = (GimpPerspectiveCropTool *) tool;
  GimpVector2              points[4];
  gdouble                  dx   = coords->x - crop->start.x;
  gdouble                  dy   = coords->y - crop->start.y;
  gint                     i;

  if (crop->drag == DRAG_NONE)
    return;

  memcpy (points, crop->start_points, sizeof (points));

  if (crop->drag == DRAG_NEW)
    {
      gdouble x1 = MIN (coords->x, crop->start.x);
      gdouble y1 = MIN (coords->y, crop->start.y);
      gdouble x2 = MAX (coords->x, crop->start.x);
      gdouble y2 = MAX (coords->y, crop->start.y);
      gdouble min;

      min = gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (tool), 4.0);

      gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

      if (x2 - x1 > min && y2 - y1 > min)
        {
          for (i = 0; i < 4; i++)
            {
              crop->points[i].x = (i == 1 || i == 2) ? x2 : x1;
              crop->points[i].y = (i >= 2)           ? y2 : y1;
            }

          crop->n_points = 4;
        }
      else
        {
          crop->points[0] = crop->start;
          crop->n_points  = 1;
        }

      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
      return;
    }

  for (i = 0; i < crop->n_points; i++)
    if (crop->drag == DRAG_ALL ||
        crop->drag == i        ||
        (crop->drag >= DRAG_SIDE && crop->drag < DRAG_ALL &&
         (i == crop->drag - DRAG_SIDE ||
          i == (crop->drag - DRAG_SIDE + 1) % 4)))
      {
        points[i].x += dx;
        points[i].y += dy;
      }

  /*  never let the sides cross  */
  if (crop->n_points == 4 && crop->drag != DRAG_ALL &&
      is_convex (crop->points) && ! is_convex (points))
    return;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
  memcpy (crop->points, points, sizeof (points));
  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_perspective_crop_tool_button_release (GimpTool              *tool,
                                           const GimpCoords      *coords,
                                           guint32                time,
                                           GdkModifierType        state,
                                           GimpButtonReleaseType  release_type,
                                           GimpDisplay           *display)
{
  GimpPerspectiveCropTool *crop = (GimpPerspectiveCropTool *) tool;
  gboolean                 last_corner;

  if (! gimp_tool_control_is_active (tool->control))
    return;

  gimp_overlay_tool_end (GIMP_OVERLAY_TOOL (tool));

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  last_corner = (crop->adding && crop->drag == 3);

  if (release_type == GIMP_BUTTON_RELEASE_CANCEL)
    {
      if (crop->drag == DRAG_NEW)
        crop->n_points = 0;
      else
        memcpy (crop->points, crop->start_points, sizeof (crop->points));
    }
  else if (last_corner && ! is_convex (crop->points))
    {
      sort_points (crop->points);

      if (! is_convex (crop->points))
        {
          crop->n_points = 3;
          gimp_tool_message_literal (tool, display,
                                     _("This is not a rectangle in "
                                       "perspective. Click another place for "
                                       "the last corner."));
        }
    }
  else if (last_corner)
    {
      sort_points (crop->points);
    }

  crop->drag = DRAG_NONE;

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static gboolean
gimp_perspective_crop_tool_key_press (GimpTool    *tool,
                                      GdkEventKey *kevent,
                                      GimpDisplay *display)
{
  GimpPerspectiveCropTool *crop = (GimpPerspectiveCropTool *) tool;

  if (display == tool->display && crop->n_points > 0)
    {
      switch (kevent->keyval)
        {
        case GDK_KEY_Return:
        case GDK_KEY_KP_Enter:
        case GDK_KEY_ISO_Enter:
          if (crop->n_points == 4)
            gimp_tool_control (tool, GIMP_TOOL_ACTION_COMMIT, display);
          return TRUE;

        case GDK_KEY_Escape:
          gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, display);
          return TRUE;

        case GDK_KEY_BackSpace:
          if (crop->n_points < 4)
            {
              gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
              crop->n_points--;
              gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
            }
          return TRUE;
        }
    }

  return GIMP_TOOL_CLASS (parent_class)->key_press (tool, kevent, display);
}

static void
gimp_perspective_crop_tool_get_size (GimpPerspectiveCropTool *crop,
                                     gint                    *width,
                                     gint                    *height)
{
  GimpLayoutOptions *options = GIMP_LAYOUT_TOOL_GET_OPTIONS (crop);
  const GimpVector2 *p       = crop->points;
  gdouble            w, h;

  w = MAX (hypot (p[1].x - p[0].x, p[1].y - p[0].y),
           hypot (p[2].x - p[3].x, p[2].y - p[3].y));
  h = MAX (hypot (p[3].x - p[0].x, p[3].y - p[0].y),
           hypot (p[2].x - p[1].x, p[2].y - p[1].y));

  w = MAX (w, 1.0);
  h = MAX (h, 1.0);

  /*  one given side keeps the proportions  */
  if (options->crop_width > 0 && options->crop_height > 0)
    {
      w = options->crop_width;
      h = options->crop_height;
    }
  else if (options->crop_width > 0)
    {
      h *= options->crop_width / w;
      w  = options->crop_width;
    }
  else if (options->crop_height > 0)
    {
      w *= options->crop_height / h;
      h  = options->crop_height;
    }

  *width  = CLAMP (RINT (w), 1, GIMP_MAX_IMAGE_SIZE);
  *height = CLAMP (RINT (h), 1, GIMP_MAX_IMAGE_SIZE);
}

static void
gimp_perspective_crop_tool_oper_update (GimpTool         *tool,
                                        const GimpCoords *coords,
                                        GdkModifierType   state,
                                        gboolean          proximity,
                                        GimpDisplay      *display)
{
  GimpPerspectiveCropTool *crop = (GimpPerspectiveCropTool *) tool;

  /*  the area belongs to one display  */
  if (tool->display && tool->display != display)
    return;

  GIMP_TOOL_CLASS (parent_class)->oper_update (tool, coords, state, proximity,
                                               display);

  if (! proximity)
    return;

  if (crop->n_points == 4)
    {
      gint width, height;

      gimp_perspective_crop_tool_get_size (crop, &width, &height);
      gimp_tool_replace_status (tool, display,
                                _("Press Enter to crop to %d × %d pixels, "
                                  "Escape to cancel"),
                                width, height);
    }
  else
    {
      gimp_tool_replace_status (tool, display, "%s",
                                crop->n_points == 0 ?
                                _("Click the four corners, or drag a "
                                  "rectangle and move its corners") :
                                _("Click the next corner"));
    }
}

static void
gimp_perspective_crop_tool_cursor_update (GimpTool         *tool,
                                          const GimpCoords *coords,
                                          GdkModifierType   state,
                                          GimpDisplay      *display)
{
  GimpPerspectiveCropTool *crop = (GimpPerspectiveCropTool *) tool;

  gimp_tool_control_set_cursor (tool->control,
                                gimp_perspective_crop_tool_pick (crop, coords) ==
                                DRAG_NONE ?
                                GIMP_CURSOR_CROSSHAIR_SMALL :
                                GIMP_CURSOR_MOVE);

  GIMP_TOOL_CLASS (parent_class)->cursor_update (tool, coords, state, display);
}

static void
gimp_perspective_crop_tool_options_notify (GimpTool         *tool,
                                           GimpToolOptions  *options,
                                           const GParamSpec *pspec)
{
  if (! strcmp (pspec->name, "show-grid"))
    {
      gimp_draw_tool_pause  (GIMP_DRAW_TOOL (tool));
      gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
    }
}

static void
gimp_perspective_crop_tool_draw (GimpDrawTool *draw_tool)
{
  GimpPerspectiveCropTool *crop = (GimpPerspectiveCropTool *) draw_tool;
  const GimpVector2       *p    = crop->points;
  gint                     n    = crop->n_points;
  gint                     i;

  if (GIMP_TOOL (draw_tool)->display != draw_tool->display)
    return;

  for (i = 0; i + 1 < n; i++)
    gimp_draw_tool_add_line (draw_tool, p[i].x, p[i].y, p[i + 1].x, p[i + 1].y);

  if (n == 4)
    {
      GimpVector2 square[4] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
      GimpMatrix3 matrix;

      gimp_draw_tool_add_line (draw_tool, p[3].x, p[3].y, p[0].x, p[0].y);

      gimp_matrix3_identity (&matrix);

      if (GIMP_LAYOUT_TOOL_GET_OPTIONS (draw_tool)->show_grid &&
          is_convex (p) &&
          gimp_transform_matrix_generic (&matrix, square, p))
        {
          for (i = 1; i <= GRID_LINES; i++)
            {
              gdouble t = (gdouble) i / (GRID_LINES + 1);
              gdouble x1, y1, x2, y2;

              gimp_matrix3_transform_point (&matrix, t, 0.0, &x1, &y1);
              gimp_matrix3_transform_point (&matrix, t, 1.0, &x2, &y2);
              gimp_draw_tool_add_line (draw_tool, x1, y1, x2, y2);

              gimp_matrix3_transform_point (&matrix, 0.0, t, &x1, &y1);
              gimp_matrix3_transform_point (&matrix, 1.0, t, &x2, &y2);
              gimp_draw_tool_add_line (draw_tool, x1, y1, x2, y2);
            }
        }

      for (i = 0; i < 4; i++)
        gimp_draw_tool_add_handle (draw_tool, GIMP_HANDLE_FILLED_SQUARE,
                                   (p[i].x + p[(i + 1) % 4].x) / 2.0,
                                   (p[i].y + p[(i + 1) % 4].y) / 2.0,
                                   7, 7, GIMP_HANDLE_ANCHOR_CENTER);
    }
  else if (n > 0 && crop->drag == DRAG_NONE)
    {
      gimp_draw_tool_add_line (draw_tool,
                               p[n - 1].x, p[n - 1].y,
                               GIMP_OVERLAY_TOOL (crop)->hover.x,
                               GIMP_OVERLAY_TOOL (crop)->hover.y);
    }

  for (i = 0; i < n; i++)
    gimp_draw_tool_add_handle (draw_tool, GIMP_HANDLE_FILLED_SQUARE,
                               p[i].x, p[i].y, 11, 11,
                               GIMP_HANDLE_ANCHOR_CENTER);
}

static void
gimp_perspective_crop_tool_commit (GimpPerspectiveCropTool *crop)
{
  GimpTool    *tool    = GIMP_TOOL (crop);
  GimpDisplay *display = tool->display;
  GimpImage   *image;
  GimpVector2  points[4];
  gint         width, height;

  if (! display || crop->n_points < 4)
    return;

  image = gimp_display_get_image (display);

  memcpy (points, crop->points, sizeof (points));
  gimp_perspective_crop_tool_get_size (crop, &width, &height);

  gimp_tool_control (tool, GIMP_TOOL_ACTION_HALT, display);

  if (gimp_image_perspective_crop (image,
                                   gimp_get_user_context (display->gimp),
                                   points, width, height,
                                   GIMP_INTERPOLATION_CUBIC, NULL))
    gimp_image_flush (image);
  else
    gimp_tool_message_literal (tool, display,
                               _("This is not a rectangle in perspective."));
}
