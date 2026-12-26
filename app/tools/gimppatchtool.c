/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppatchtool.c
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

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimp-utils.h"
#include "core/gimpboundary.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-retouch.h"
#include "core/gimpimage.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-pick-item.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitem.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimppickable.h"

#include "display/gimpcanvasbufferpreview.h"
#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimpdisplayshell-selection.h"

#include "widgets/gimphelp-ids.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimppatchoptions.h"
#include "gimppatchtool.h"
#include "gimptoolcontrol.h"
#include "gimptools-utils.h"

#include "gimp-intl.h"


/*  larger selections are dragged as an outline only  */
#define MAX_PREVIEW_PIXELS (2048 * 2048)


typedef GimpPatchTool      GimpContentMoveTool;
typedef GimpPatchToolClass GimpContentMoveToolClass;


static void     gimp_patch_tool_finalize       (GObject               *object);

static void     gimp_patch_tool_control        (GimpTool              *tool,
                                                GimpToolAction         action,
                                                GimpDisplay           *display);
static void     gimp_patch_tool_button_press   (GimpTool              *tool,
                                                const GimpCoords      *coords,
                                                guint32                time,
                                                GdkModifierType        state,
                                                GimpButtonPressType    press_type,
                                                GimpDisplay           *display);
static void     gimp_patch_tool_button_release (GimpTool              *tool,
                                                const GimpCoords      *coords,
                                                guint32                time,
                                                GdkModifierType        state,
                                                GimpButtonReleaseType  release_type,
                                                GimpDisplay           *display);
static void     gimp_patch_tool_motion         (GimpTool              *tool,
                                                const GimpCoords      *coords,
                                                guint32                time,
                                                GdkModifierType        state,
                                                GimpDisplay           *display);
static void     gimp_patch_tool_oper_update    (GimpTool              *tool,
                                                const GimpCoords      *coords,
                                                GdkModifierType        state,
                                                gboolean               proximity,
                                                GimpDisplay           *display);
static void     gimp_patch_tool_cursor_update  (GimpTool              *tool,
                                                const GimpCoords      *coords,
                                                GdkModifierType        state,
                                                GimpDisplay           *display);
static void     gimp_patch_tool_draw           (GimpDrawTool          *draw_tool);

static gboolean gimp_patch_tool_preview_at_selection
                                               (GimpPatchTool         *patch_tool);
static gboolean gimp_patch_tool_apply          (GimpPatchTool         *patch_tool,
                                                GimpDrawable          *drawable);

static gboolean gimp_content_move_tool_preview_at_selection
                                               (GimpPatchTool         *patch_tool);
static gboolean gimp_content_move_tool_apply   (GimpPatchTool         *patch_tool,
                                                GimpDrawable          *drawable);


G_DEFINE_TYPE (GimpPatchTool, gimp_patch_tool, GIMP_TYPE_DRAW_TOOL)
G_DEFINE_TYPE (GimpContentMoveTool, gimp_content_move_tool, GIMP_TYPE_PATCH_TOOL)

#define parent_class gimp_patch_tool_parent_class


void
gimp_patch_tool_register (GimpToolRegisterCallback  callback,
                          gpointer                  data)
{
  (* callback) (GIMP_TYPE_PATCH_TOOL,
                GIMP_TYPE_PATCH_OPTIONS,
                gimp_patch_options_gui,
                0,
                "gimp-patch-tool",
                _("Patch"),
                _("Patch Tool: Select a flaw and drag it onto pixels that "
                  "should replace it"),
                N_("Pa_tch"), NULL,
                NULL, GIMP_HELP_TOOL_PATCH,
                "gimp-tool-patch",
                data);
}

void
gimp_content_move_tool_register (GimpToolRegisterCallback  callback,
                                 gpointer                  data)
{
  (* callback) (GIMP_TYPE_CONTENT_MOVE_TOOL,
                GIMP_TYPE_PATCH_OPTIONS,
                gimp_content_move_options_gui,
                0,
                "gimp-content-move-tool",
                _("Content-Aware Move"),
                _("Content-Aware Move Tool: Move a part of the image and "
                  "fill the place it came from"),
                N_("Content-A_ware Move"), NULL,
                NULL, GIMP_HELP_TOOL_CONTENT_MOVE,
                "gimp-tool-content-move",
                data);
}

static void
gimp_patch_tool_class_init (GimpPatchToolClass *klass)
{
  GObjectClass      *object_class    = G_OBJECT_CLASS (klass);
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  object_class->finalize      = gimp_patch_tool_finalize;

  tool_class->control         = gimp_patch_tool_control;
  tool_class->button_press    = gimp_patch_tool_button_press;
  tool_class->button_release  = gimp_patch_tool_button_release;
  tool_class->motion          = gimp_patch_tool_motion;
  tool_class->oper_update     = gimp_patch_tool_oper_update;
  tool_class->cursor_update   = gimp_patch_tool_cursor_update;

  draw_tool_class->draw       = gimp_patch_tool_draw;

  klass->status               = N_("Click-Drag to patch the selected area");
  klass->preview_at_selection = gimp_patch_tool_preview_at_selection;
  klass->apply                = gimp_patch_tool_apply;
}

static void
gimp_patch_tool_init (GimpPatchTool *patch_tool)
{
  GimpTool *tool = GIMP_TOOL (patch_tool);

  gimp_tool_control_set_tool_cursor (tool->control, GIMP_TOOL_CURSOR_HEAL);

  patch_tool->points = g_array_new (FALSE, FALSE, sizeof (GimpVector2));
}

static void
gimp_content_move_tool_class_init (GimpContentMoveToolClass *klass)
{
  klass->status               = N_("Click-Drag to move the selected area");
  klass->preview_at_selection = gimp_content_move_tool_preview_at_selection;
  klass->apply                = gimp_content_move_tool_apply;
}

static void
gimp_content_move_tool_init (GimpContentMoveTool *move_tool)
{
  GimpTool *tool = GIMP_TOOL (move_tool);

  gimp_tool_control_set_tool_cursor (tool->control, GIMP_TOOL_CURSOR_MOVE);
}

static void
gimp_patch_tool_finalize (GObject *object)
{
  GimpPatchTool *patch_tool = GIMP_PATCH_TOOL (object);

  g_clear_pointer (&patch_tool->points, g_array_unref);
  g_clear_pointer (&patch_tool->segs, g_free);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gimp_patch_tool_clear (GimpPatchTool *patch_tool)
{
  g_array_set_size (patch_tool->points, 0);
  g_clear_pointer (&patch_tool->segs, g_free);
  patch_tool->n_segs   = 0;
  patch_tool->moving   = NULL;
  patch_tool->offset_x = 0;
  patch_tool->offset_y = 0;
}

static void
gimp_patch_tool_halt (GimpPatchTool *patch_tool)
{
  GimpTool *tool = GIMP_TOOL (patch_tool);

  if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
    gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

  gimp_patch_tool_clear (patch_tool);

  tool->display = NULL;
  g_clear_pointer (&tool->drawables, g_list_free);
}

static void
gimp_patch_tool_control (GimpTool       *tool,
                         GimpToolAction  action,
                         GimpDisplay    *display)
{
  switch (action)
    {
    case GIMP_TOOL_ACTION_PAUSE:
    case GIMP_TOOL_ACTION_RESUME:
    case GIMP_TOOL_ACTION_COMMIT:
      break;

    case GIMP_TOOL_ACTION_HALT:
      gimp_patch_tool_halt (GIMP_PATCH_TOOL (tool));
      break;
    }

  GIMP_TOOL_CLASS (parent_class)->control (tool, action, display);
}

static gboolean
is_in_selection (GimpImage        *image,
                 const GimpCoords *coords)
{
  GimpChannel *mask = gimp_image_get_mask (image);
  gint         x    = floor (coords->x);
  gint         y    = floor (coords->y);

  if (gimp_channel_is_empty (mask)       ||
      x < 0                              ||
      y < 0                              ||
      x >= gimp_image_get_width  (image) ||
      y >= gimp_image_get_height (image))
    return FALSE;

  return gimp_pickable_get_opacity_at (GIMP_PICKABLE (mask), x, y) > 0.0;
}

/*  The part moved before which is below the pointer, or NULL  */
static GimpLayer *
pick_part (GimpImage        *image,
           const GimpCoords *coords)
{
  GimpLayer *layer = gimp_image_pick_layer (image, coords->x, coords->y, NULL);

  if (layer &&
      gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_STICKER) &&
      ! gimp_item_is_position_locked (GIMP_ITEM (layer), NULL))
    return layer;

  return NULL;
}

/*  Moves the selection to a layer of its own, which can be dragged again later.
 *  Its edges are blended into the new place, as when it is moved on the photo,
 *  and the old place is filled.
 */
static gboolean
move_onto_layer (GimpPatchTool *patch_tool,
                 GimpDrawable  *drawable,
                 gdouble        adaptation)
{
  GimpImage     *image = gimp_item_get_image (GIMP_ITEM (drawable));
  GimpChannel   *mask  = gimp_image_get_mask (image);
  const gchar   *desc  = gimp_tool_get_undo_desc (GIMP_TOOL (patch_tool));
  gint           dx    = patch_tool->offset_x;
  gint           dy    = patch_tool->offset_y;
  GeglRectangle  bounds;
  GeglRectangle  dest;
  GeglRectangle  extent;
  GeglBuffer    *before;
  GeglBuffer    *part;
  GimpLayer     *layer;
  const Babl    *format;
  gfloat        *pixels;
  gfloat        *opacity;
  gint           off_x, off_y;
  gsize          n, i;

  if (! gimp_item_mask_intersect (GIMP_ITEM (drawable),
                                  &bounds.x, &bounds.y,
                                  &bounds.width, &bounds.height))
    return FALSE;

  gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);

  dest    = bounds;
  dest.x += dx;
  dest.y += dy;
  extent  = *gegl_buffer_get_extent (gimp_drawable_get_buffer (drawable));

  /*  what is at the new place now, it is put back below the part  */
  before = gegl_buffer_new (&dest, gimp_drawable_get_format (drawable));
  gegl_buffer_copy (gimp_drawable_get_buffer (drawable), &dest,
                    GEGL_ABYSS_NONE, before, &dest);

  if (! gimp_drawable_content_aware_move (drawable, dx, dy, TRUE, adaptation,
                                          desc))
    {
      g_object_unref (before);
      return FALSE;
    }

  n       = (gsize) bounds.width * bounds.height;
  format  = babl_format_with_space ("R'G'B'A float",
                                    gimp_drawable_get_format (drawable));
  pixels  = g_new (gfloat, n * 4);
  opacity = g_new (gfloat, n);

  gegl_buffer_get (gimp_drawable_get_buffer (drawable), &dest, 1.0, format,
                   pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                   GEGL_RECTANGLE (bounds.x + off_x, bounds.y + off_y,
                                   bounds.width, bounds.height),
                   1.0, babl_format ("Y float"), opacity,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < n; i++)
    pixels[i * 4 + 3] *= opacity[i];

  part = gegl_buffer_new (GEGL_RECTANGLE (0, 0, bounds.width, bounds.height),
                          format);
  gegl_buffer_set (part, NULL, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);
  g_free (opacity);
  g_free (pixels);

  if (gegl_rectangle_intersect (&extent, &extent, &dest))
    {
      gimp_drawable_push_undo (drawable, desc, NULL,
                               extent.x, extent.y,
                               extent.width, extent.height);
      gegl_buffer_copy (before, &extent, GEGL_ABYSS_NONE,
                        gimp_drawable_get_buffer (drawable), &extent);
      gimp_drawable_update (drawable,
                            extent.x, extent.y, extent.width, extent.height);
    }

  g_object_unref (before);

  gimp_drawable_inpaint (drawable, NULL, &bounds, NULL, 0, 0,
                         TRUE, TRUE, desc);

  layer = gimp_layer_new_from_gegl_buffer (part, image,
                                           gimp_image_get_layer_format (image, TRUE),
                                           _("Moved part"), GIMP_OPACITY_OPAQUE,
                                           gimp_image_get_default_new_layer_mode (image),
                                           NULL);
  g_object_unref (part);

  gimp_item_set_offset (GIMP_ITEM (layer), dest.x + off_x, dest.y + off_y);
  gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_STICKER);
  gimp_image_add_layer (image, layer,
                        gimp_layer_get_parent (GIMP_LAYER (drawable)),
                        gimp_item_get_index (GIMP_ITEM (drawable)), TRUE);

  /*  done: the next line can be drawn on the photo, or the part dragged again  */
  gimp_channel_clear (mask, NULL, TRUE);

  return TRUE;
}

static GimpChannelOps
get_operation (GdkModifierType state)
{
  gboolean add      = (state & gimp_get_extend_selection_mask ()) != 0;
  gboolean subtract = (state & gimp_get_modify_selection_mask ()) != 0 ||
                      (state & GDK_MOD1_MASK) != 0;

  if (add && subtract)
    return GIMP_CHANNEL_OP_INTERSECT;
  else if (add)
    return GIMP_CHANNEL_OP_ADD;
  else if (subtract)
    return GIMP_CHANNEL_OP_SUBTRACT;

  return GIMP_CHANNEL_OP_REPLACE;
}

static void
gimp_patch_tool_button_press (GimpTool            *tool,
                              const GimpCoords    *coords,
                              guint32              time,
                              GdkModifierType      state,
                              GimpButtonPressType  press_type,
                              GimpDisplay         *display)
{
  GimpPatchTool *patch_tool = GIMP_PATCH_TOOL (tool);
  GimpImage     *image      = gimp_display_get_image (display);
  GimpDrawable  *drawable;

  if (tool->display)
    gimp_patch_tool_halt (patch_tool);

  drawable = gimp_patch_tool_check_drawable (tool, display);

  if (! drawable)
    return;

  gimp_patch_tool_clear (patch_tool);

  /*  a part which was moved before is dragged again, without drawing around it  */
  if (GIMP_PATCH_TOOL_GET_OPTIONS (tool)->onto_layer &&
      get_operation (state) == GIMP_CHANNEL_OP_REPLACE &&
      gimp_channel_is_empty (gimp_image_get_mask (image)))
    {
      GimpLayer *layer = pick_part (image, coords);

      if (layer)
        {
          patch_tool->moving  = layer;
          patch_tool->lasso   = FALSE;
          patch_tool->start_x = coords->x;
          patch_tool->start_y = coords->y;

          tool->display   = display;
          tool->drawables = g_list_prepend (NULL, drawable);

          gimp_tool_control_activate (tool->control);
          return;
        }
    }

  patch_tool->operation = get_operation (state);
  patch_tool->lasso     = (patch_tool->operation != GIMP_CHANNEL_OP_REPLACE ||
                           ! is_in_selection (image, coords));
  patch_tool->start_x   = coords->x;
  patch_tool->start_y   = coords->y;

  if (patch_tool->lasso)
    {
      GimpVector2 point = { coords->x, coords->y };

      g_array_append_val (patch_tool->points, point);
    }
  else
    {
      GimpChannel        *mask = gimp_image_get_mask (image);
      const GimpBoundSeg *segs_in;
      const GimpBoundSeg *segs_out;
      gint                n_segs_in;
      gint                n_segs_out;

      gimp_channel_boundary (mask, &segs_in, &segs_out,
                             &n_segs_in, &n_segs_out, 0, 0, 0, 0);

      patch_tool->segs   = g_memdup2 (segs_in,
                                      n_segs_in * sizeof (GimpBoundSeg));
      patch_tool->n_segs = n_segs_in;

      gimp_item_bounds (GIMP_ITEM (mask),
                        &patch_tool->bounds.x,
                        &patch_tool->bounds.y,
                        &patch_tool->bounds.width,
                        &patch_tool->bounds.height);
    }

  tool->display   = display;
  tool->drawables = g_list_prepend (NULL, drawable);

  /*  the outline is drawn by the tool while dragging  */
  gimp_display_shell_selection_pause (gimp_display_get_shell (display));

  gimp_tool_control_activate (tool->control);

  if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
    gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

  gimp_draw_tool_start (GIMP_DRAW_TOOL (tool), display);
}

static void
gimp_patch_tool_motion (GimpTool         *tool,
                        const GimpCoords *coords,
                        guint32           time,
                        GdkModifierType   state,
                        GimpDisplay      *display)
{
  GimpPatchTool *patch_tool = GIMP_PATCH_TOOL (tool);

  if (patch_tool->moving)
    {
      gint offset_x = RINT (coords->x - patch_tool->start_x);
      gint offset_y = RINT (coords->y - patch_tool->start_y);

      /*  shown while it is dragged, the undo step comes at the end  */
      gimp_item_translate (GIMP_ITEM (patch_tool->moving),
                           offset_x - patch_tool->offset_x,
                           offset_y - patch_tool->offset_y, FALSE);
      patch_tool->offset_x = offset_x;
      patch_tool->offset_y = offset_y;
      gimp_image_flush (gimp_display_get_image (display));
      return;
    }

  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));

  if (patch_tool->lasso)
    {
      GimpVector2 point = { coords->x, coords->y };

      g_array_append_val (patch_tool->points, point);
    }
  else
    {
      gdouble dx = coords->x - patch_tool->start_x;
      gdouble dy = coords->y - patch_tool->start_y;

      /*  shift keeps the drag horizontal, vertical, or diagonal  */
      if (state & gimp_get_extend_selection_mask ())
        gimp_constrain_line (0.0, 0.0, &dx, &dy,
                             GIMP_CONSTRAIN_LINE_45_DEGREES, 0.0, 1.0, 1.0);

      patch_tool->offset_x = RINT (dx);
      patch_tool->offset_y = RINT (dy);
    }

  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));
}

static void
gimp_patch_tool_button_release (GimpTool              *tool,
                                const GimpCoords      *coords,
                                guint32                time,
                                GdkModifierType        state,
                                GimpButtonReleaseType  release_type,
                                GimpDisplay           *display)
{
  GimpPatchTool      *patch_tool = GIMP_PATCH_TOOL (tool);
  GimpPatchToolClass *klass      = GIMP_PATCH_TOOL_GET_CLASS (tool);
  GimpImage          *image      = gimp_display_get_image (display);
  GimpChannel        *mask       = gimp_image_get_mask (image);

  gimp_tool_control_halt (tool->control);

  if (patch_tool->moving)
    {
      GimpItem *item = GIMP_ITEM (patch_tool->moving);

      gimp_item_translate (item, -patch_tool->offset_x, -patch_tool->offset_y,
                           FALSE);

      if (release_type != GIMP_BUTTON_RELEASE_CANCEL &&
          (patch_tool->offset_x || patch_tool->offset_y))
        gimp_item_translate (item, patch_tool->offset_x, patch_tool->offset_y,
                             TRUE);

      gimp_image_flush (image);
      gimp_patch_tool_halt (patch_tool);
      return;
    }

  gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

  gimp_display_shell_selection_resume (gimp_display_get_shell (display));

  if (release_type != GIMP_BUTTON_RELEASE_CANCEL)
    {
      if (patch_tool->lasso)
        {
          if (patch_tool->points->len > 2 &&
              release_type != GIMP_BUTTON_RELEASE_CLICK)
            {
              gimp_channel_select_polygon (mask,
                                           C_("command", "Free Select"),
                                           patch_tool->points->len,
                                           (GimpVector2 *) patch_tool->points->data,
                                           patch_tool->operation,
                                           TRUE, FALSE, 0.0, 0.0, TRUE);
              gimp_image_flush (image);
            }
          else if (patch_tool->operation == GIMP_CHANNEL_OP_REPLACE &&
                   ! gimp_channel_is_empty (mask))
            {
              gimp_channel_clear (mask, NULL, TRUE);
              gimp_image_flush (image);
            }
        }
      else if (patch_tool->offset_x || patch_tool->offset_y)
        {
          gboolean changed;

          gimp_set_busy (display->gimp);

          gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_PAINT,
                                       gimp_tool_get_undo_desc (tool));

          changed = klass->apply (patch_tool, tool->drawables->data);

          gimp_image_undo_group_end (image);

          gimp_unset_busy (display->gimp);

          if (! changed)
            gimp_tool_message_literal (tool, display,
                                       _("The selection does not cover any "
                                         "pixels of the layer."));

          gimp_image_flush (image);
        }
    }

  gimp_patch_tool_halt (patch_tool);
}

static void
gimp_patch_tool_oper_update (GimpTool         *tool,
                             const GimpCoords *coords,
                             GdkModifierType   state,
                             gboolean          proximity,
                             GimpDisplay      *display)
{
  GimpImage   *image = gimp_display_get_image (display);
  const gchar *status;

  gimp_tool_pop_status (tool, display);

  if (proximity)
    {
      switch (get_operation (state))
        {
        case GIMP_CHANNEL_OP_ADD:
          status = _("Click-Drag to add to the current selection");
          break;
        case GIMP_CHANNEL_OP_SUBTRACT:
          status = _("Click-Drag to subtract from the current selection");
          break;
        case GIMP_CHANNEL_OP_INTERSECT:
          status = _("Click-Drag to intersect with the current selection");
          break;
        default:
          if (is_in_selection (image, coords))
            status = _(GIMP_PATCH_TOOL_GET_CLASS (tool)->status);
          else
            status = _("Click-Drag to draw around an area");
          break;
        }

      gimp_tool_push_status (tool, display, "%s", status);
    }

  GIMP_TOOL_CLASS (parent_class)->oper_update (tool, coords, state, proximity,
                                               display);
}

static void
gimp_patch_tool_cursor_update (GimpTool         *tool,
                               const GimpCoords *coords,
                               GdkModifierType   state,
                               GimpDisplay      *display)
{
  GimpImage          *image    = gimp_display_get_image (display);
  GimpCursorModifier  modifier = GIMP_CURSOR_MODIFIER_NONE;

  switch (get_operation (state))
    {
    case GIMP_CHANNEL_OP_ADD:
      modifier = GIMP_CURSOR_MODIFIER_PLUS;
      break;
    case GIMP_CHANNEL_OP_SUBTRACT:
      modifier = GIMP_CURSOR_MODIFIER_MINUS;
      break;
    case GIMP_CHANNEL_OP_INTERSECT:
      modifier = GIMP_CURSOR_MODIFIER_INTERSECT;
      break;
    default:
      if (is_in_selection (image, coords))
        modifier = GIMP_CURSOR_MODIFIER_MOVE;
      break;
    }

  gimp_tool_control_set_cursor_modifier (tool->control, modifier);

  GIMP_TOOL_CLASS (parent_class)->cursor_update (tool, coords, state, display);
}

/* The pixels at the distance (@from_x, @from_y) of the selection, with the
 * selection as opacity, at the distance (@to_x, @to_y).
 */
static GeglBuffer *
create_preview (GimpPatchTool *patch_tool,
                GimpDrawable  *drawable,
                gint           from_x,
                gint           from_y,
                gint           to_x,
                gint           to_y)
{
  GimpImage           *image  = gimp_item_get_image (GIMP_ITEM (drawable));
  GimpChannel         *mask   = gimp_image_get_mask (image);
  const GeglRectangle *bounds = &patch_tool->bounds;
  const Babl          *format;
  GeglBuffer          *preview;
  gfloat              *pixels;
  gfloat              *opacity;
  gint                 off_x, off_y;
  gsize                n, i;

  n = (gsize) bounds->width * bounds->height;

  if (n == 0 || n > MAX_PREVIEW_PIXELS)
    return NULL;

  gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);

  format  = babl_format_with_space ("R'G'B'A float",
                                    gimp_drawable_get_format (drawable));
  pixels  = g_new (gfloat, n * 4);
  opacity = g_new (gfloat, n);

  gegl_buffer_get (gimp_drawable_get_buffer (drawable),
                   GEGL_RECTANGLE (bounds->x + from_x - off_x,
                                   bounds->y + from_y - off_y,
                                   bounds->width, bounds->height),
                   1.0, format, pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)), bounds,
                   1.0, babl_format ("Y float"), opacity,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < n; i++)
    pixels[i * 4 + 3] *= opacity[i];

  preview = gegl_buffer_new (GEGL_RECTANGLE (bounds->x + to_x,
                                             bounds->y + to_y,
                                             bounds->width, bounds->height),
                             format);
  gegl_buffer_set (preview, NULL, 0, format, pixels, GEGL_AUTO_ROWSTRIDE);

  g_free (opacity);
  g_free (pixels);

  return preview;
}

static void
gimp_patch_tool_draw (GimpDrawTool *draw_tool)
{
  GimpPatchTool      *patch_tool = GIMP_PATCH_TOOL (draw_tool);
  GimpPatchToolClass *klass      = GIMP_PATCH_TOOL_GET_CLASS (draw_tool);
  GimpTool           *tool       = GIMP_TOOL (draw_tool);

  if (patch_tool->lasso)
    {
      if (patch_tool->points->len > 1)
        gimp_draw_tool_add_lines (draw_tool,
                                  (GimpVector2 *) patch_tool->points->data,
                                  patch_tool->points->len,
                                  NULL, FALSE);
    }
  else if (patch_tool->n_segs > 0 && tool->drawables)
    {
      gint        dx          = patch_tool->offset_x;
      gint        dy          = patch_tool->offset_y;
      gboolean    at_original = klass->preview_at_selection (patch_tool);
      GeglBuffer *preview;

      preview = create_preview (patch_tool, tool->drawables->data,
                                at_original ? dx : 0, at_original ? dy : 0,
                                at_original ? 0 : dx, at_original ? 0 : dy);

      if (preview)
        {
          GimpDisplayShell *shell = gimp_display_get_shell (draw_tool->display);
          GimpCanvasItem   *item  = gimp_canvas_buffer_preview_new (shell,
                                                                    preview);

          gimp_draw_tool_add_preview (draw_tool, item);

          g_object_unref (item);
          g_object_unref (preview);
        }

      gimp_draw_tool_add_boundary (draw_tool,
                                   patch_tool->segs, patch_tool->n_segs,
                                   NULL, 0, 0);

      if (dx || dy)
        gimp_draw_tool_add_boundary (draw_tool,
                                     patch_tool->segs, patch_tool->n_segs,
                                     NULL, dx, dy);
    }
}


/*  patch  */

static gboolean
gimp_patch_tool_preview_at_selection (GimpPatchTool *patch_tool)
{
  return ! GIMP_PATCH_TOOL_GET_OPTIONS (patch_tool)->to_destination;
}

static gboolean
gimp_patch_tool_apply (GimpPatchTool *patch_tool,
                       GimpDrawable  *drawable)
{
  GimpPatchOptions *options = GIMP_PATCH_TOOL_GET_OPTIONS (patch_tool);
  gboolean          changed;

  changed = gimp_drawable_patch (drawable,
                                 patch_tool->offset_x,
                                 patch_tool->offset_y,
                                 options->to_destination,
                                 options->adaptation,
                                 gimp_tool_get_undo_desc (GIMP_TOOL (patch_tool)));

  /*  the same patch can then go to another place  */
  if (changed && options->to_destination)
    gimp_item_translate (GIMP_ITEM (gimp_image_get_mask (gimp_item_get_image (GIMP_ITEM (drawable)))),
                         patch_tool->offset_x, patch_tool->offset_y, TRUE);

  return changed;
}


/*  content-aware move  */

static gboolean
gimp_content_move_tool_preview_at_selection (GimpPatchTool *patch_tool)
{
  return FALSE;
}

static gboolean
gimp_content_move_tool_apply (GimpPatchTool *patch_tool,
                              GimpDrawable  *drawable)
{
  GimpPatchOptions *options = GIMP_PATCH_TOOL_GET_OPTIONS (patch_tool);
  gboolean          changed;

  if (options->onto_layer && ! options->keep_original)
    return move_onto_layer (patch_tool, drawable, options->adaptation);

  changed =
    gimp_drawable_content_aware_move (drawable,
                                      patch_tool->offset_x,
                                      patch_tool->offset_y,
                                      options->keep_original,
                                      options->adaptation,
                                      gimp_tool_get_undo_desc (GIMP_TOOL (patch_tool)));

  if (changed)
    gimp_item_translate (GIMP_ITEM (gimp_image_get_mask (gimp_item_get_image (GIMP_ITEM (drawable)))),
                         patch_tool->offset_x, patch_tool->offset_y, TRUE);

  return changed;
}


/*  public functions  */

/**
 * gimp_patch_tool_check_drawable:
 * @tool:    a tool that changes pixels
 * @display: the display it was used on
 *
 * Returns: (nullable) (transfer none): the only selected drawable, if its
 *          pixels can be changed. Otherwise tells the user why not.
 */
GimpDrawable *
gimp_patch_tool_check_drawable (GimpTool    *tool,
                                GimpDisplay *display)
{
  GimpImage     *image     = gimp_display_get_image (display);
  GimpGuiConfig *config    = GIMP_GUI_CONFIG (display->gimp->config);
  GList         *drawables = gimp_image_get_selected_drawables (image);
  GimpDrawable  *drawable  = NULL;
  GimpItem      *locked    = NULL;

  if (! drawables)
    {
      gimp_tool_message_literal (tool, display, _("No selected drawables."));
    }
  else if (drawables->next)
    {
      gimp_tool_message_literal (tool, display,
                                 _("Cannot paint on multiple layers. "
                                   "Select only one layer."));
    }
  else if (gimp_viewable_get_children (GIMP_VIEWABLE (drawables->data)))
    {
      gimp_tool_message_literal (tool, display,
                                 _("Cannot paint on layer groups."));
    }
  else if (gimp_drawable_is_indexed (drawables->data))
    {
      gimp_tool_message_literal (tool, display,
                                 _("This tool does not work on indexed "
                                   "layers."));
    }
  else if (! gimp_item_is_visible (drawables->data) &&
           ! config->edit_non_visible)
    {
      gimp_tool_message_literal (tool, display,
                                 _("A selected layer is not visible."));
    }
  else if (gimp_item_is_content_locked (drawables->data, &locked))
    {
      gimp_tool_message_literal (tool, display,
                                 _("The selected layer's pixels are locked."));
      gimp_tools_blink_lock_box (display->gimp, locked);
    }
  else
    {
      drawable = drawables->data;
    }

  g_list_free (drawables);

  return drawable;
}
