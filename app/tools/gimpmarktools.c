/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpmarktools.c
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
#include "core/gimpimage-marks.h"
#include "core/gimptoolinfo.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimplayoutoptions.h"
#include "gimpmarktools.h"
#include "gimpoverlaytool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


#define NOTE_SIZE  15    /*  pixels on the screen  */
#define COUNT_SIZE 9
#define REACH      7.0

/*  what a drag changes  */
enum
{
  DRAG_NONE   = 0,
  DRAG_LEFT   = 1 << 0,
  DRAG_RIGHT  = 1 << 1,
  DRAG_TOP    = 1 << 2,
  DRAG_BOTTOM = 1 << 3,
  DRAG_MOVE   = 1 << 4,
  DRAG_NEW    = 1 << 5
};


typedef struct _GimpMarkTool      GimpMarkTool;
typedef struct _GimpMarkToolClass GimpMarkToolClass;

struct _GimpMarkTool
{
  GimpOverlayTool  parent_instance;

  GPtrArray       *marks;      /*  only while dragging                    */
  gint             selected;   /*  index, or -1                           */
  gint             drag;
  gboolean         moved;
  gboolean         edit;       /*  open the dialog on button release      */
  gdouble          start_x;
  gdouble          start_y;
  GeglRectangle    start_rect;

  GtkWidget       *dialog;
};

struct _GimpMarkToolClass
{
  GimpOverlayToolClass  parent_class;

  GimpMarkType          type;
  const gchar          *undo_add;
  const gchar          *undo_change;
  const gchar          *undo_remove;
};

typedef GimpMarkTool      GimpNoteTool;
typedef GimpMarkToolClass GimpNoteToolClass;
typedef GimpMarkTool      GimpCountTool;
typedef GimpMarkToolClass GimpCountToolClass;
typedef GimpMarkTool      GimpSliceTool;
typedef GimpMarkToolClass GimpSliceToolClass;

#define MARK_TOOL_GET_CLASS(obj) \
  (G_TYPE_INSTANCE_GET_CLASS ((obj), gimp_mark_tool_get_type (), GimpMarkToolClass))


static GType      gimp_mark_tool_get_type       (void) G_GNUC_CONST;

static void       gimp_mark_tool_dispose        (GObject               *object);
static void       gimp_mark_tool_control        (GimpTool              *tool,
                                                 GimpToolAction         action,
                                                 GimpDisplay           *display);
static void       gimp_mark_tool_button_press   (GimpTool              *tool,
                                                 const GimpCoords      *coords,
                                                 guint32                time,
                                                 GdkModifierType        state,
                                                 GimpButtonPressType    press_type,
                                                 GimpDisplay           *display);
static void       gimp_mark_tool_button_release (GimpTool              *tool,
                                                 const GimpCoords      *coords,
                                                 guint32                time,
                                                 GdkModifierType        state,
                                                 GimpButtonReleaseType  release_type,
                                                 GimpDisplay           *display);
static void       gimp_mark_tool_motion         (GimpTool              *tool,
                                                 const GimpCoords      *coords,
                                                 guint32                time,
                                                 GdkModifierType        state,
                                                 GimpDisplay           *display);
static gboolean   gimp_mark_tool_key_press      (GimpTool              *tool,
                                                 GdkEventKey           *kevent,
                                                 GimpDisplay           *display);
static void       gimp_mark_tool_cursor_update  (GimpTool              *tool,
                                                 const GimpCoords      *coords,
                                                 GdkModifierType        state,
                                                 GimpDisplay           *display);
static void       gimp_mark_tool_draw           (GimpDrawTool          *draw_tool);

static void       gimp_mark_tool_edit_text      (GimpMarkTool          *mark_tool,
                                                 GimpDisplay           *display,
                                                 gint                   index);


G_DEFINE_ABSTRACT_TYPE (GimpMarkTool, gimp_mark_tool, GIMP_TYPE_OVERLAY_TOOL)
G_DEFINE_TYPE (GimpNoteTool,  gimp_note_tool,  gimp_mark_tool_get_type ())
G_DEFINE_TYPE (GimpCountTool, gimp_count_tool, gimp_mark_tool_get_type ())
G_DEFINE_TYPE (GimpSliceTool, gimp_slice_tool, gimp_mark_tool_get_type ())

#define parent_class gimp_mark_tool_parent_class


static void
gimp_mark_tool_class_init (GimpMarkToolClass *klass)
{
  GObjectClass      *object_class    = G_OBJECT_CLASS (klass);
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  object_class->dispose      = gimp_mark_tool_dispose;

  tool_class->control        = gimp_mark_tool_control;
  tool_class->button_press   = gimp_mark_tool_button_press;
  tool_class->button_release = gimp_mark_tool_button_release;
  tool_class->motion         = gimp_mark_tool_motion;
  tool_class->key_press      = gimp_mark_tool_key_press;
  tool_class->cursor_update  = gimp_mark_tool_cursor_update;

  draw_tool_class->draw      = gimp_mark_tool_draw;
}

static void
gimp_mark_tool_init (GimpMarkTool *mark_tool)
{
  GimpTool *tool = GIMP_TOOL (mark_tool);

  mark_tool->selected = -1;

  gimp_tool_control_set_wants_double_click (tool->control, TRUE);
  gimp_tool_control_set_tool_cursor        (tool->control,
                                            GIMP_TOOL_CURSOR_NONE);
  gimp_tool_control_set_cursor             (tool->control,
                                            GIMP_CURSOR_CROSSHAIR_SMALL);
}

static void
gimp_mark_tool_dispose (GObject *object)
{
  GimpMarkTool *mark_tool = (GimpMarkTool *) object;

  if (mark_tool->dialog)
    {
      GtkWidget *dialog = mark_tool->dialog;

      g_clear_weak_pointer (&mark_tool->dialog);
      gtk_widget_destroy (dialog);
    }

  g_clear_pointer (&mark_tool->marks, g_ptr_array_unref);

  G_OBJECT_CLASS (parent_class)->dispose (object);
}

static void
gimp_mark_tool_control (GimpTool       *tool,
                        GimpToolAction  action,
                        GimpDisplay    *display)
{
  GimpMarkTool *mark_tool = (GimpMarkTool *) tool;

  if (action == GIMP_TOOL_ACTION_HALT)
    {
      mark_tool->selected = -1;
      mark_tool->drag     = DRAG_NONE;

      g_clear_pointer (&mark_tool->marks, g_ptr_array_unref);
    }

  GIMP_TOOL_CLASS (parent_class)->control (tool, action, display);
}

/*  Returns the topmost mark at the position, and what a drag there does  */
static gint
gimp_mark_tool_pick (GimpMarkTool     *mark_tool,
                     GPtrArray        *marks,
                     const GimpCoords *coords,
                     gint             *drag)
{
  GimpMarkType type  = MARK_TOOL_GET_CLASS (mark_tool)->type;
  gdouble      reach = gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (mark_tool),
                                                    REACH);
  gint         i;

  *drag = DRAG_NONE;

  for (i = (gint) marks->len - 1; i >= 0; i--)
    {
      const GimpMark *mark = g_ptr_array_index (marks, i);
      gdouble         x    = coords->x - mark->x;
      gdouble         y    = coords->y - mark->y;

      if (type != GIMP_MARK_SLICE)
        {
          if (MAX (fabs (x), fabs (y)) <= reach * 1.3)
            {
              *drag = DRAG_MOVE;
              return i;
            }

          continue;
        }

      if (x < -reach || x > mark->width  + reach ||
          y < -reach || y > mark->height + reach)
        continue;

      if (i == mark_tool->selected)
        {
          /*  the inside of a small slice still moves it  */
          gdouble rx = MIN (reach, mark->width  / 4.0);
          gdouble ry = MIN (reach, mark->height / 4.0);

          if (x < rx)
            *drag |= DRAG_LEFT;
          else if (x > mark->width - rx)
            *drag |= DRAG_RIGHT;

          if (y < ry)
            *drag |= DRAG_TOP;
          else if (y > mark->height - ry)
            *drag |= DRAG_BOTTOM;

          if (*drag == DRAG_NONE)
            *drag = DRAG_MOVE;

          return i;
        }

      if (x >= 0 && x <= mark->width && y >= 0 && y <= mark->height)
        {
          *drag = DRAG_MOVE;
          return i;
        }
    }

  return -1;
}

static void
gimp_mark_tool_remove (GimpMarkTool *mark_tool,
                       GimpImage    *image,
                       gint          index)
{
  GimpMarkToolClass *klass = MARK_TOOL_GET_CLASS (mark_tool);
  GPtrArray         *marks = gimp_image_get_marks (image, klass->type);

  if (index >= 0 && index < marks->len)
    {
      gimp_draw_tool_pause (GIMP_DRAW_TOOL (mark_tool));

      g_ptr_array_remove_index (marks, index);
      gimp_image_set_marks (image, klass->type, marks,
                            gettext (klass->undo_remove));
      mark_tool->selected = -1;

      gimp_draw_tool_resume (GIMP_DRAW_TOOL (mark_tool));

      gimp_image_flush (image);
    }

  g_ptr_array_unref (marks);
}

static void
gimp_mark_tool_button_press (GimpTool            *tool,
                             const GimpCoords    *coords,
                             guint32              time,
                             GdkModifierType      state,
                             GimpButtonPressType  press_type,
                             GimpDisplay         *display)
{
  GimpMarkTool      *mark_tool = (GimpMarkTool *) tool;
  GimpMarkToolClass *klass     = MARK_TOOL_GET_CLASS (tool);
  GimpImage         *image     = gimp_display_get_image (display);
  GPtrArray         *marks;
  gint               index;
  gint               drag;

  /*  this follows a normal press, whose drag is still going on  */
  if (press_type == GIMP_BUTTON_PRESS_DOUBLE)
    {
      if (mark_tool->drag != DRAG_NONE && mark_tool->drag != DRAG_NEW &&
          klass->type == GIMP_MARK_SLICE)
        mark_tool->edit = TRUE;

      return;
    }

  gimp_overlay_tool_begin (GIMP_OVERLAY_TOOL (tool), coords, display);

  mark_tool->edit = FALSE;

  marks = gimp_image_get_marks (image, klass->type);
  index = gimp_mark_tool_pick (mark_tool, marks, coords, &drag);

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  /*  Alt or Ctrl and a click removes  */
  if (state & (GDK_MOD1_MASK | gimp_get_toggle_behavior_mask ()))
    {
      if (index >= 0)
        gimp_mark_tool_remove (mark_tool, image, index);

      g_ptr_array_unref (marks);

      mark_tool->drag = DRAG_NONE;
    }
  else
    {
      GimpMark *mark;

      if (index < 0)
        {
          gchar *text = NULL;

          if (klass->type == GIMP_MARK_SLICE)
            text = g_strdup_printf (_("Slice %d"), marks->len + 1);

          g_ptr_array_add (marks, gimp_mark_new (coords->x, coords->y,
                                                 0, 0, text));
          g_free (text);

          index = marks->len - 1;
          drag  = DRAG_NEW;
        }

      mark = g_ptr_array_index (marks, index);

      g_clear_pointer (&mark_tool->marks, g_ptr_array_unref);

      mark_tool->marks             = marks;
      mark_tool->selected          = index;
      mark_tool->drag              = drag;
      mark_tool->moved             = FALSE;
      mark_tool->start_x           = coords->x;
      mark_tool->start_y           = coords->y;
      mark_tool->start_rect.x      = RINT (mark->x);
      mark_tool->start_rect.y      = RINT (mark->y);
      mark_tool->start_rect.width  = RINT (mark->width);
      mark_tool->start_rect.height = RINT (mark->height);

      if (klass->type != GIMP_MARK_SLICE)
        {
          /*  keep the distance between the pointer and the mark  */
          mark_tool->start_x -= mark->x;
          mark_tool->start_y -= mark->y;
        }
    }

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_mark_tool_motion (GimpTool         *tool,
                       const GimpCoords *coords,
                       guint32           time,
                       GdkModifierType   state,
                       GimpDisplay      *display)
{
  GimpMarkTool  *mark_tool = (GimpMarkTool *) tool;
  GimpImage     *image     = gimp_display_get_image (display);
  gint           width     = gimp_image_get_width  (image);
  gint           height    = gimp_image_get_height (image);
  GeglRectangle *start     = &mark_tool->start_rect;
  GimpMark      *mark;

  if (! mark_tool->marks || mark_tool->drag == DRAG_NONE)
    return;

  if (! mark_tool->moved &&
      hypot (coords->x - GIMP_OVERLAY_TOOL (tool)->hover.x,
             coords->y - GIMP_OVERLAY_TOOL (tool)->hover.y) <
      gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (tool), 3.0))
    return;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  mark_tool->moved = TRUE;
  mark = g_ptr_array_index (mark_tool->marks, mark_tool->selected);

  if (MARK_TOOL_GET_CLASS (tool)->type != GIMP_MARK_SLICE)
    {
      mark->x = CLAMP (coords->x - mark_tool->start_x, 0, width);
      mark->y = CLAMP (coords->y - mark_tool->start_y, 0, height);
    }
  else if (mark_tool->drag == DRAG_MOVE)
    {
      mark->x = CLAMP (start->x + RINT (coords->x - mark_tool->start_x),
                       0, width  - start->width);
      mark->y = CLAMP (start->y + RINT (coords->y - mark_tool->start_y),
                       0, height - start->height);
    }
  else
    {
      gdouble x1 = start->x;
      gdouble y1 = start->y;
      gdouble x2 = start->x + start->width;
      gdouble y2 = start->y + start->height;
      gdouble cx = CLAMP (RINT (coords->x), 0, width);
      gdouble cy = CLAMP (RINT (coords->y), 0, height);

      if (mark_tool->drag & DRAG_LEFT)
        x1 = cx;
      if (mark_tool->drag & (DRAG_RIGHT | DRAG_NEW))
        x2 = cx;
      if (mark_tool->drag & DRAG_TOP)
        y1 = cy;
      if (mark_tool->drag & (DRAG_BOTTOM | DRAG_NEW))
        y2 = cy;

      x1 = CLAMP (x1, 0, width);
      y1 = CLAMP (y1, 0, height);

      mark->x      = MIN (x1, x2);
      mark->y      = MIN (y1, y2);
      mark->width  = fabs (x2 - x1);
      mark->height = fabs (y2 - y1);
    }

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_mark_tool_button_release (GimpTool              *tool,
                               const GimpCoords      *coords,
                               guint32                time,
                               GdkModifierType        state,
                               GimpButtonReleaseType  release_type,
                               GimpDisplay           *display)
{
  GimpMarkTool      *mark_tool = (GimpMarkTool *) tool;
  GimpMarkToolClass *klass     = MARK_TOOL_GET_CLASS (tool);
  GimpImage         *image     = gimp_display_get_image (display);
  GPtrArray         *marks     = mark_tool->marks;
  gint               edit      = -1;

  if (! gimp_tool_control_is_active (tool->control))
    return;

  gimp_overlay_tool_end (GIMP_OVERLAY_TOOL (tool));

  if (! marks)
    return;

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  if (release_type != GIMP_BUTTON_RELEASE_CANCEL)
    {
      GimpMark *mark    = g_ptr_array_index (marks, mark_tool->selected);
      gboolean  changed = mark_tool->moved;
      gboolean  added   = (mark_tool->drag == DRAG_NEW);

      if (klass->type == GIMP_MARK_SLICE)
        {
          if (mark->width < 1.0 || mark->height < 1.0)
            {
              changed             = FALSE;
              mark_tool->selected = added ? -1 : mark_tool->selected;
            }
        }
      else if (added)
        {
          changed = (mark->x >= 0 && mark->x <= gimp_image_get_width  (image) &&
                     mark->y >= 0 && mark->y <= gimp_image_get_height (image));
        }

      if (klass->type == GIMP_MARK_NOTE && (added ? changed : ! changed))
        {
          /*  a new note only exists once it has a text  */
          edit = mark_tool->selected;
          changed = FALSE;
        }

      if (mark_tool->edit && ! changed)
        edit = mark_tool->selected;

      if (changed)
        {
          gimp_image_set_marks (image, klass->type, marks,
                                gettext (added ?
                                         klass->undo_add : klass->undo_change));
          gimp_image_flush (image);
        }
    }
  else if (mark_tool->drag == DRAG_NEW)
    {
      mark_tool->selected = -1;
    }

  mark_tool->drag = DRAG_NONE;
  mark_tool->edit = FALSE;

  if (edit < 0)
    g_clear_pointer (&mark_tool->marks, g_ptr_array_unref);

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

  if (klass->type == GIMP_MARK_COUNT)
    {
      marks = gimp_image_get_marks (image, klass->type);
      gimp_tool_replace_status (tool, display,
                                ngettext ("%d object counted",
                                          "%d objects counted", marks->len),
                                marks->len);
      g_ptr_array_unref (marks);
    }

  if (edit >= 0)
    gimp_mark_tool_edit_text (mark_tool, display, edit);
}

static gboolean
gimp_mark_tool_key_press (GimpTool    *tool,
                          GdkEventKey *kevent,
                          GimpDisplay *display)
{
  GimpMarkTool *mark_tool = (GimpMarkTool *) tool;

  if (display == tool->display && mark_tool->selected >= 0 &&
      mark_tool->drag == DRAG_NONE)
    {
      switch (kevent->keyval)
        {
        case GDK_KEY_Delete:
        case GDK_KEY_KP_Delete:
        case GDK_KEY_BackSpace:
          gimp_mark_tool_remove (mark_tool, gimp_display_get_image (display),
                                 mark_tool->selected);
          return TRUE;

        case GDK_KEY_Return:
        case GDK_KEY_KP_Enter:
          if (MARK_TOOL_GET_CLASS (tool)->type != GIMP_MARK_COUNT)
            {
              gimp_mark_tool_edit_text (mark_tool, display,
                                        mark_tool->selected);
              return TRUE;
            }
          break;
        }
    }

  return GIMP_TOOL_CLASS (parent_class)->key_press (tool, kevent, display);
}

static void
gimp_mark_tool_cursor_update (GimpTool         *tool,
                              const GimpCoords *coords,
                              GdkModifierType   state,
                              GimpDisplay      *display)
{
  GimpMarkTool       *mark_tool = (GimpMarkTool *) tool;
  GPtrArray          *marks;
  GimpCursorType      cursor   = GIMP_CURSOR_CROSSHAIR_SMALL;
  GimpCursorModifier  modifier = GIMP_CURSOR_MODIFIER_NONE;
  gint                drag;

  marks = gimp_image_get_marks (gimp_display_get_image (display),
                                MARK_TOOL_GET_CLASS (tool)->type);

  if (gimp_mark_tool_pick (mark_tool, marks, coords, &drag) >= 0)
    {
      if (state & (GDK_MOD1_MASK | gimp_get_toggle_behavior_mask ()))
        modifier = GIMP_CURSOR_MODIFIER_MINUS;
      else if (drag == DRAG_MOVE)
        cursor = GIMP_CURSOR_MOVE;
      else if (drag == (DRAG_LEFT | DRAG_TOP))
        cursor = GIMP_CURSOR_CORNER_TOP_LEFT;
      else if (drag == (DRAG_RIGHT | DRAG_TOP))
        cursor = GIMP_CURSOR_CORNER_TOP_RIGHT;
      else if (drag == (DRAG_LEFT | DRAG_BOTTOM))
        cursor = GIMP_CURSOR_CORNER_BOTTOM_LEFT;
      else if (drag == (DRAG_RIGHT | DRAG_BOTTOM))
        cursor = GIMP_CURSOR_CORNER_BOTTOM_RIGHT;
      else if (drag == DRAG_LEFT)
        cursor = GIMP_CURSOR_SIDE_LEFT;
      else if (drag == DRAG_RIGHT)
        cursor = GIMP_CURSOR_SIDE_RIGHT;
      else if (drag == DRAG_TOP)
        cursor = GIMP_CURSOR_SIDE_TOP;
      else if (drag == DRAG_BOTTOM)
        cursor = GIMP_CURSOR_SIDE_BOTTOM;
    }

  g_ptr_array_unref (marks);

  gimp_tool_control_set_cursor          (tool->control, cursor);
  gimp_tool_control_set_cursor_modifier (tool->control, modifier);

  GIMP_TOOL_CLASS (parent_class)->cursor_update (tool, coords, state, display);
}

static void
gimp_mark_tool_draw_note (GimpDrawTool   *draw_tool,
                          const GimpMark *mark,
                          gdouble         px,
                          gboolean        selected)
{
  gdouble s = NOTE_SIZE * px / 2.0;
  gint    i;

  /*  a sheet of paper with three lines  */
  gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                mark->x - s, mark->y - s, 2 * s, 2 * s);

  for (i = -1; i <= 1; i++)
    gimp_draw_tool_add_line (draw_tool,
                             mark->x - s * 0.55, mark->y + i * s * 0.5,
                             mark->x + s * (i == 1 ? 0.1 : 0.55),
                             mark->y + i * s * 0.5);

  if (selected)
    gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                  mark->x - s * 1.4, mark->y - s * 1.4,
                                  s * 2.8, s * 2.8);
}

static void
gimp_mark_tool_draw (GimpDrawTool *draw_tool)
{
  GimpMarkTool *mark_tool = (GimpMarkTool *) draw_tool;
  GimpImage    *image     = gimp_display_get_image (draw_tool->display);
  GimpMarkType  type      = MARK_TOOL_GET_CLASS (draw_tool)->type;
  gdouble       px        = gimp_overlay_tool_get_reach (GIMP_OVERLAY_TOOL (draw_tool),
                                                         1.0);
  GPtrArray    *marks;
  gdouble       font_size = 11.0;
  guint         i;

  if (! image)
    return;

  if (mark_tool->marks)
    marks = g_ptr_array_ref (mark_tool->marks);
  else
    marks = gimp_image_get_marks (image, type);

  if (type == GIMP_MARK_COUNT)
    font_size = GIMP_LAYOUT_TOOL_GET_OPTIONS (draw_tool)->label_size;

  for (i = 0; i < marks->len; i++)
    {
      const GimpMark *mark     = g_ptr_array_index (marks, i);
      gboolean        selected = (i == mark_tool->selected);
      gchar          *text;

      switch (type)
        {
        case GIMP_MARK_NOTE:
          gimp_mark_tool_draw_note (draw_tool, mark, px, selected);
          break;

        case GIMP_MARK_COUNT:
          gimp_draw_tool_add_handle (draw_tool,
                                     selected ?
                                     GIMP_HANDLE_FILLED_CIRCLE :
                                     GIMP_HANDLE_CIRCLE,
                                     mark->x, mark->y, COUNT_SIZE, COUNT_SIZE,
                                     GIMP_HANDLE_ANCHOR_CENTER);

          text = g_strdup_printf ("%d", i + 1);
          gimp_draw_tool_add_text (draw_tool,
                                   mark->x + COUNT_SIZE * px * 0.8, mark->y,
                                   font_size, text);
          g_free (text);
          break;

        case GIMP_MARK_SLICE:
          gimp_draw_tool_add_rectangle (draw_tool, FALSE,
                                        mark->x, mark->y,
                                        mark->width, mark->height);
          gimp_draw_tool_add_text (draw_tool,
                                   mark->x + 4 * px, mark->y + 3 * px,
                                   font_size, mark->text);

          if (selected)
            {
              gint k;

              for (k = 0; k < 9; k++)
                if (k != 4)
                  gimp_draw_tool_add_handle (draw_tool,
                                             GIMP_HANDLE_FILLED_SQUARE,
                                             mark->x + (k % 3) * mark->width / 2.0,
                                             mark->y + (k / 3) * mark->height / 2.0,
                                             7, 7, GIMP_HANDLE_ANCHOR_CENTER);
            }
          break;

        default:
          break;
        }
    }

  g_ptr_array_unref (marks);
}


/*  the text of a note, or the name of a slice  */

static void
text_dialog_response (GtkWidget    *dialog,
                      gint          response,
                      GimpMarkTool *mark_tool)
{
  GimpMarkToolClass *klass = MARK_TOOL_GET_CLASS (mark_tool);
  GimpImage         *image = g_object_get_data (G_OBJECT (dialog), "image");
  GtkWidget         *entry = g_object_get_data (G_OBJECT (dialog), "entry");
  GPtrArray         *marks = mark_tool->marks;
  gint               index = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (dialog),
                                                                 "index"));

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (mark_tool));

  if (marks && index < marks->len)
    {
      GimpMark *mark    = g_ptr_array_index (marks, index);
      gboolean  is_new  = (klass->type == GIMP_MARK_NOTE && ! *mark->text);
      gchar    *text    = NULL;

      if (response == GTK_RESPONSE_OK)
        {
          if (GTK_IS_ENTRY (entry))
            {
              text = g_strdup (gtk_entry_get_text (GTK_ENTRY (entry)));
            }
          else
            {
              GtkTextBuffer *buffer = gtk_text_view_get_buffer (GTK_TEXT_VIEW (entry));
              GtkTextIter    start, end;

              gtk_text_buffer_get_bounds (buffer, &start, &end);
              text = gtk_text_buffer_get_text (buffer, &start, &end, FALSE);
            }
        }

      if (response == GTK_RESPONSE_REJECT || (text && ! *text))
        {
          g_ptr_array_remove_index (marks, index);
          mark_tool->selected = -1;

          if (! is_new)
            gimp_image_set_marks (image, klass->type, marks,
                                  gettext (klass->undo_remove));
        }
      else if (text && strcmp (text, mark->text))
        {
          g_free (mark->text);
          mark->text = g_strdup (text);

          gimp_image_set_marks (image, klass->type, marks,
                                gettext (is_new ?
                                         klass->undo_add : klass->undo_change));
        }
      else if (is_new)
        {
          mark_tool->selected = -1;
        }

      g_free (text);

      gimp_image_flush (image);
    }

  g_clear_pointer (&mark_tool->marks, g_ptr_array_unref);

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (mark_tool));

  g_clear_weak_pointer (&mark_tool->dialog);
  gtk_widget_destroy (dialog);
}

static void
gimp_mark_tool_edit_text (GimpMarkTool *mark_tool,
                          GimpDisplay  *display,
                          gint          index)
{
  GimpMarkToolClass *klass = MARK_TOOL_GET_CLASS (mark_tool);
  GimpImage         *image = gimp_display_get_image (display);
  GimpMark          *mark;
  GtkWidget         *dialog;
  GtkWidget         *entry;
  GtkWidget         *widget;
  gboolean           note  = (klass->type == GIMP_MARK_NOTE);

  if (mark_tool->dialog)
    return;

  if (! mark_tool->marks)
    mark_tool->marks = gimp_image_get_marks (image, klass->type);

  if (index >= mark_tool->marks->len)
    return;

  mark = g_ptr_array_index (mark_tool->marks, index);

  dialog = gimp_dialog_new (note ? _("Note") : _("Slice Name"),
                            note ? "gimp-note" : "gimp-slice-name",
                            gtk_widget_get_toplevel (GTK_WIDGET (gimp_display_get_shell (display))),
                            GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                            gimp_standard_help_func,
                            GIMP_TOOL (mark_tool)->tool_info->help_id,

                            _("_Delete"), GTK_RESPONSE_REJECT,
                            _("_Cancel"), GTK_RESPONSE_CANCEL,
                            _("_OK"),     GTK_RESPONSE_OK,

                            NULL);

  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
  gimp_dialog_set_alternative_button_order (GTK_DIALOG (dialog),
                                            GTK_RESPONSE_OK,
                                            GTK_RESPONSE_REJECT,
                                            GTK_RESPONSE_CANCEL,
                                            -1);

  if (note)
    {
      widget = gtk_scrolled_window_new (NULL, NULL);
      gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (widget),
                                           GTK_SHADOW_IN);
      gtk_widget_set_size_request (widget, 320, 160);

      entry = gtk_text_view_new ();
      gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (entry), GTK_WRAP_WORD_CHAR);
      gtk_text_buffer_set_text (gtk_text_view_get_buffer (GTK_TEXT_VIEW (entry)),
                                mark->text, -1);
      gtk_container_add (GTK_CONTAINER (widget), entry);
    }
  else
    {
      widget = entry = gtk_entry_new ();
      gtk_entry_set_text (GTK_ENTRY (entry), mark->text);
      gtk_entry_set_activates_default (GTK_ENTRY (entry), TRUE);
    }

  g_object_set (widget,
                "margin-start",  12,
                "margin-end",    12,
                "margin-top",    12,
                "margin-bottom", 12,
                NULL);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                      widget, TRUE, TRUE, 0);
  gtk_widget_show_all (widget);

  g_object_set_data      (G_OBJECT (dialog), "entry", entry);
  g_object_set_data      (G_OBJECT (dialog), "index", GINT_TO_POINTER (index));
  g_object_set_data_full (G_OBJECT (dialog), "image", g_object_ref (image),
                          g_object_unref);

  g_signal_connect_object (dialog, "response",
                           G_CALLBACK (text_dialog_response),
                           mark_tool, 0);

  g_set_weak_pointer (&mark_tool->dialog, dialog);
  gtk_widget_grab_focus (entry);
  gtk_window_present (GTK_WINDOW (dialog));
}


/*  the tools  */

void
gimp_note_tool_register (GimpToolRegisterCallback  callback,
                         gpointer                  data)
{
  (* callback) (gimp_note_tool_get_type (),
                GIMP_TYPE_LAYOUT_OPTIONS,
                NULL,
                0,
                "gimp-note-tool",
                _("Note"),
                _("Note Tool: Attach notes to the image"),
                N_("_Note"), NULL,
                NULL, GIMP_HELP_TOOL_NOTE,
                "gimp-tool-note",
                data);
}

static void
gimp_note_tool_class_init (GimpNoteToolClass *klass)
{
  klass->type                = GIMP_MARK_NOTE;
  klass->undo_add            = N_("Add Note");
  klass->undo_change         = N_("Change Note");
  klass->undo_remove         = N_("Remove Note");
  ((GimpOverlayToolClass *) klass)->status = _("Click to add a note or to open one, drag to "
                                 "move it, Alt-click to remove it");
}

static void
gimp_note_tool_init (GimpNoteTool *tool)
{
}

void
gimp_count_tool_register (GimpToolRegisterCallback  callback,
                          gpointer                  data)
{
  (* callback) (gimp_count_tool_get_type (),
                GIMP_TYPE_LAYOUT_OPTIONS,
                gimp_count_options_gui,
                0,
                "gimp-count-tool",
                C_("tool", "Count"),
                _("Count Tool: Count objects by clicking them"),
                N_("C_ount"), NULL,
                NULL, GIMP_HELP_TOOL_COUNT,
                "gimp-tool-count",
                data);
}

static void
gimp_count_tool_class_init (GimpCountToolClass *klass)
{
  klass->type                = GIMP_MARK_COUNT;
  klass->undo_add            = N_("Add Count Mark");
  klass->undo_change         = N_("Move Count Mark");
  klass->undo_remove         = N_("Remove Count Mark");
  ((GimpOverlayToolClass *) klass)->status = _("Click each object to count it, Alt-click a "
                                 "mark to remove it");
}

static void
gimp_count_tool_init (GimpCountTool *tool)
{
  gimp_tool_control_set_wants_double_click (GIMP_TOOL (tool)->control, FALSE);
}

void
gimp_slice_tool_register (GimpToolRegisterCallback  callback,
                          gpointer                  data)
{
  (* callback) (gimp_slice_tool_get_type (),
                GIMP_TYPE_LAYOUT_OPTIONS,
                NULL,
                0,
                "gimp-slice-tool",
                _("Slice"),
                _("Slice Tool: Divide the image into parts that are exported "
                  "as separate files"),
                N_("S_lice"), NULL,
                NULL, GIMP_HELP_TOOL_SLICE,
                "gimp-tool-slice",
                data);
}

static void
gimp_slice_tool_class_init (GimpSliceToolClass *klass)
{
  klass->type                = GIMP_MARK_SLICE;
  klass->undo_add            = N_("Add Slice");
  klass->undo_change         = N_("Change Slice");
  klass->undo_remove         = N_("Remove Slice");
  ((GimpOverlayToolClass *) klass)->status = _("Drag to add a slice, double-click one to "
                                 "name it, Delete removes it");
}

static void
gimp_slice_tool_init (GimpSliceTool *tool)
{
  gimp_tool_control_set_precision (GIMP_TOOL (tool)->control,
                                   GIMP_CURSOR_PRECISION_PIXEL_BORDER);
}
