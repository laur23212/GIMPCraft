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

/* gimpfaceitemtool.c — Moves, resizes and turns what a face wears, on the photo.
 *
 * exports: gimp_face_item_tool_register()
 * used_by: app/tools/gimp-tools.c
 * related: app/core/gimpimage-faces.h — GimpFacePlace, does everything
 *          app/display/gimpeasyfaces.c — chooses what is arranged
 * rules:   The image is the only place where it is kept. The handles are made to
 *          fit to it after every change, so they never show what is not allowed.
 *          One drag is one undo step.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | arrange face items | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "core/gimp.h"
#include "core/gimpimage.h"
#include "core/gimpimage-faces.h"
#include "core/gimptoolinfo.h"

#include "display/gimpdisplay.h"
#include "display/gimpdisplayshell.h"
#include "display/gimptooltransformgrid.h"

#include "gimpfaceitemtool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


#define UPDATE_DELAY 400   /*  milliseconds, the image refreshes itself first  */


enum
{
  PROP_0,
  PROP_EFFECT,
  PROP_FACE
};

struct _GimpFaceItemOptions
{
  GimpToolOptions  parent_instance;

  gint             effect;   /*  GimpFaceEffect, or -1        */
  gint             face;     /*  or GIMP_ALL_FACES            */
};

struct _GimpFaceItemTool
{
  GimpDrawTool    parent_instance;

  GimpImage      *image;
  GimpToolWidget *widget;
  GimpToolWidget *grab_widget;
  gint            effect;     /*  the one that is dragged              */
  gint            face;
  GimpFacePlace   old_place;
  gboolean        moved;
  guint           update_id;
};


/*  local function prototypes  */

static void       gimp_face_item_options_set_property (GObject               *object,
                                                       guint                  property_id,
                                                       const GValue          *value,
                                                       GParamSpec            *pspec);
static void       gimp_face_item_options_get_property (GObject               *object,
                                                       guint                  property_id,
                                                       GValue                *value,
                                                       GParamSpec            *pspec);

static void       gimp_face_item_tool_finalize        (GObject               *object);

static gboolean   gimp_face_item_tool_initialize      (GimpTool              *tool,
                                                       GimpDisplay           *display,
                                                       GError               **error);
static void       gimp_face_item_tool_control         (GimpTool              *tool,
                                                       GimpToolAction         action,
                                                       GimpDisplay           *display);
static void       gimp_face_item_tool_button_press    (GimpTool              *tool,
                                                       const GimpCoords      *coords,
                                                       guint32                time,
                                                       GdkModifierType        state,
                                                       GimpButtonPressType    press_type,
                                                       GimpDisplay           *display);
static void       gimp_face_item_tool_button_release  (GimpTool              *tool,
                                                       const GimpCoords      *coords,
                                                       guint32                time,
                                                       GdkModifierType        state,
                                                       GimpButtonReleaseType  release_type,
                                                       GimpDisplay           *display);
static void       gimp_face_item_tool_motion          (GimpTool              *tool,
                                                       const GimpCoords      *coords,
                                                       guint32                time,
                                                       GdkModifierType        state,
                                                       GimpDisplay           *display);
static void       gimp_face_item_tool_options_notify  (GimpTool              *tool,
                                                       GimpToolOptions       *options,
                                                       const GParamSpec      *pspec);

static void       gimp_face_item_tool_update          (GimpFaceItemTool      *item);
static void       gimp_face_item_tool_halt            (GimpFaceItemTool      *item);


G_DEFINE_TYPE (GimpFaceItemOptions, gimp_face_item_options, GIMP_TYPE_TOOL_OPTIONS)

#define options_parent_class gimp_face_item_options_parent_class

G_DEFINE_TYPE (GimpFaceItemTool, gimp_face_item_tool, GIMP_TYPE_DRAW_TOOL)

#define parent_class gimp_face_item_tool_parent_class


void
gimp_face_item_tool_register (GimpToolRegisterCallback  callback,
                              gpointer                  data)
{
  (* callback) (GIMP_TYPE_FACE_ITEM_TOOL,
                GIMP_TYPE_FACE_ITEM_OPTIONS,
                NULL,
                0,
                "gimp-face-item-tool",
                _("Arrange"),
                _("Arrange Tool: Move, resize and turn what a face wears"),
                N_("_Arrange"), NULL,
                NULL, "gimp-tool-face-item",
                "gimp-face-fun",
                data);
}


/*  the options  */

static void
gimp_face_item_options_class_init (GimpFaceItemOptionsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = gimp_face_item_options_set_property;
  object_class->get_property = gimp_face_item_options_get_property;

  /*  not GIMP_CONFIG_PROP, they make no sense in another session  */
  g_object_class_install_property (object_class, PROP_EFFECT,
                                   g_param_spec_int ("effect", NULL, NULL,
                                                     -1, GIMP_FACE_N_EFFECTS - 1, -1,
                                                     GIMP_PARAM_READWRITE));
  g_object_class_install_property (object_class, PROP_FACE,
                                   g_param_spec_int ("face", NULL, NULL,
                                                     GIMP_ALL_FACES, G_MAXINT, 0,
                                                     GIMP_PARAM_READWRITE));
}

static void
gimp_face_item_options_init (GimpFaceItemOptions *options)
{
  options->effect = -1;
}

static void
gimp_face_item_options_set_property (GObject      *object,
                                     guint         property_id,
                                     const GValue *value,
                                     GParamSpec   *pspec)
{
  GimpFaceItemOptions *options = GIMP_FACE_ITEM_OPTIONS (object);

  switch (property_id)
    {
    case PROP_EFFECT:
      options->effect = g_value_get_int (value);
      break;
    case PROP_FACE:
      options->face = g_value_get_int (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_face_item_options_get_property (GObject    *object,
                                     guint       property_id,
                                     GValue     *value,
                                     GParamSpec *pspec)
{
  GimpFaceItemOptions *options = GIMP_FACE_ITEM_OPTIONS (object);

  switch (property_id)
    {
    case PROP_EFFECT:
      g_value_set_int (value, options->effect);
      break;
    case PROP_FACE:
      g_value_set_int (value, options->face);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}


/*  the tool  */

static void
gimp_face_item_tool_class_init (GimpFaceItemToolClass *klass)
{
  GObjectClass  *object_class = G_OBJECT_CLASS (klass);
  GimpToolClass *tool_class   = GIMP_TOOL_CLASS (klass);

  object_class->finalize     = gimp_face_item_tool_finalize;

  tool_class->initialize     = gimp_face_item_tool_initialize;
  tool_class->control        = gimp_face_item_tool_control;
  tool_class->button_press   = gimp_face_item_tool_button_press;
  tool_class->button_release = gimp_face_item_tool_button_release;
  tool_class->motion         = gimp_face_item_tool_motion;
  tool_class->options_notify = gimp_face_item_tool_options_notify;
}

static void
gimp_face_item_tool_init (GimpFaceItemTool *item)
{
  GimpTool *tool = GIMP_TOOL (item);

  gimp_tool_control_set_wants_click (tool->control, FALSE);
  gimp_tool_control_set_precision   (tool->control,
                                     GIMP_CURSOR_PRECISION_SUBPIXEL);
  gimp_tool_control_set_tool_cursor (tool->control, GIMP_TOOL_CURSOR_MOVE);

  gimp_draw_tool_set_default_status (GIMP_DRAW_TOOL (tool),
                                     _("Click on something to wear in Fun Faces"));
}

static void
gimp_face_item_tool_finalize (GObject *object)
{
  gimp_face_item_tool_halt (GIMP_FACE_ITEM_TOOL (object));

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

/*  Which face has the handles  */
static gint
get_face (GimpFaceItemTool *item,
          gint              face)
{
  if (face == GIMP_ALL_FACES)
    return gimp_image_get_largest_face (item->image);

  return face;
}

/*  Not while it is drawn, or the handles stay invisible  */
static void
set_widget (GimpFaceItemTool *item,
            GimpToolWidget   *widget)
{
  GimpDrawTool *draw_tool = GIMP_DRAW_TOOL (item);

  if (gimp_draw_tool_is_active (draw_tool))
    gimp_draw_tool_stop (draw_tool);

  gimp_draw_tool_set_widget (draw_tool, widget);
  gimp_draw_tool_start (draw_tool, GIMP_TOOL (item)->display);
}

/*  The box of the handles is measured in pixels, that of the item in distances
 *  of the eyes
 */
static void
get_transform (GimpFaceItemTool *item,
               gint              face,
               gint              effect,
               GimpMatrix3      *transform)
{
  GimpFacePlace  place;
  cairo_matrix_t m;
  gdouble        size = gimp_image_get_face_size (item->image, face);

  gimp_image_get_face_place (item->image, face, effect, &place);
  gimp_face_place_to_matrix (gimp_image_get_face (item->image, face), effect,
                             &place, &m);
  cairo_matrix_scale (&m, 1.0 / size, 1.0 / size);

  gimp_matrix3_identity (transform);
  transform->coeff[0][0] = m.xx;
  transform->coeff[0][1] = m.xy;
  transform->coeff[0][2] = m.x0;
  transform->coeff[1][0] = m.yx;
  transform->coeff[1][1] = m.yy;
  transform->coeff[1][2] = m.y0;
}

static void
gimp_face_item_tool_apply (GimpFaceItemTool *item)
{
  gint           face = get_face (item, item->face);
  gdouble        size = gimp_image_get_face_size (item->image, face);
  GimpMatrix3   *transform;
  GimpMatrix3    allowed;
  GimpFacePlace  place;
  cairo_matrix_t m;

  g_object_get (item->widget, "transform", &transform, NULL);

  cairo_matrix_init (&m,
                     transform->coeff[0][0], transform->coeff[1][0],
                     transform->coeff[0][1], transform->coeff[1][1],
                     transform->coeff[0][2], transform->coeff[1][2]);
  g_free (transform);
  cairo_matrix_scale (&m, size, size);

  gimp_face_place_from_matrix (gimp_image_get_face (item->image, face),
                               item->effect, &m, &place);
  gimp_image_set_face_place (item->image,
                             gimp_get_user_context (item->image->gimp),
                             item->face, item->effect, &place,
                             ! item->moved, TRUE);
  item->moved = TRUE;

  get_transform (item, face, item->effect, &allowed);
  g_object_set (item->widget, "transform", &allowed, NULL);
}

static gboolean
gimp_face_item_tool_update_timeout (gpointer data)
{
  GimpFaceItemTool *item = data;

  item->update_id = 0;
  gimp_face_item_tool_update (item);

  return G_SOURCE_REMOVE;
}

/*  The item can be gone now, or the face at another place  */
static void
gimp_face_item_tool_undo_event (GimpImage        *image,
                                GimpUndoEvent     event,
                                GimpUndo         *undo,
                                GimpFaceItemTool *item)
{
  if (item->grab_widget)
    return;

  g_clear_handle_id (&item->update_id, g_source_remove);
  item->update_id = g_timeout_add (UPDATE_DELAY,
                                   gimp_face_item_tool_update_timeout, item);
}

/*  Makes the handles fit to the item, or takes them away  */
static void
gimp_face_item_tool_update (GimpFaceItemTool *item)
{
  GimpTool            *tool    = GIMP_TOOL (item);
  GimpFaceItemOptions *options = GIMP_FACE_ITEM_OPTIONS (gimp_tool_get_options (tool));
  cairo_rectangle_t    box;
  GimpMatrix3          transform;
  gdouble              amount  = 0.0;
  gdouble              size;
  gint                 face    = 0;

  if (! tool->display || ! item->image || item->grab_widget)
    return;

  if (options->effect >= 0 && gimp_image_get_n_faces (item->image) > 0)
    {
      face   = get_face (item, options->face);
      amount = gimp_image_get_face_effect (item->image, face, options->effect);
    }

  if (amount <= 0.0 ||
      ! gimp_face_effect_get_box (gimp_image_get_face (item->image, face),
                                  options->effect, amount, &box))
    {
      if (item->widget)
        {
          set_widget (item, NULL);
          g_clear_object (&item->widget);
        }
      return;
    }

  size = gimp_image_get_face_size (item->image, face);
  get_transform (item, face, options->effect, &transform);

  if (! item->widget)
    {
      item->widget =
        gimp_tool_transform_grid_new (gimp_display_get_shell (tool->display),
                                      &transform,
                                      box.x * size, box.y * size,
                                      (box.x + box.width)  * size,
                                      (box.y + box.height) * size);

      /*  only what a place can be, so no sides and no perspective  */
      g_object_set (item->widget,
                    "inside-function",         GIMP_TRANSFORM_FUNCTION_MOVE,
                    "outside-function",        GIMP_TRANSFORM_FUNCTION_ROTATE,
                    "use-corner-handles",      TRUE,
                    "use-perspective-handles", FALSE,
                    "use-side-handles",        FALSE,
                    "use-shear-handles",       FALSE,
                    "use-center-handle",       FALSE,
                    "use-pivot-handle",        FALSE,
                    "constrain-scale",         TRUE,
                    NULL);

      set_widget (item, item->widget);
    }

  g_object_set (item->widget,
                "x1",        box.x * size,
                "y1",        box.y * size,
                "x2",        (box.x + box.width)  * size,
                "y2",        (box.y + box.height) * size,
                "pivot-x",   (box.x + box.width  / 2.0) * size,
                "pivot-y",   (box.y + box.height / 2.0) * size,
                "transform", &transform,
                NULL);
}

static void
gimp_face_item_tool_halt (GimpFaceItemTool *item)
{
  GimpTool *tool = GIMP_TOOL (item);

  g_clear_handle_id (&item->update_id, g_source_remove);

  if (item->image)
    {
      g_signal_handlers_disconnect_by_data (item->image, item);

      if (item->grab_widget)
        gimp_image_finish_face_effects (item->image);

      g_clear_weak_pointer (&item->image);
    }

  item->grab_widget = NULL;

  if (tool->display)
    gimp_tool_pop_status (tool, tool->display);

  if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
    gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

  gimp_draw_tool_set_widget (GIMP_DRAW_TOOL (tool), NULL);
  g_clear_object (&item->widget);

  tool->display = NULL;
}

static gboolean
gimp_face_item_tool_initialize (GimpTool     *tool,
                                GimpDisplay  *display,
                                GError      **error)
{
  GimpFaceItemTool *item = GIMP_FACE_ITEM_TOOL (tool);

  if (! GIMP_TOOL_CLASS (parent_class)->initialize (tool, display, error))
    return FALSE;

  if (display != tool->display)
    {
      gimp_face_item_tool_halt (item);

      tool->display = display;
      g_set_weak_pointer (&item->image, gimp_display_get_image (display));
      g_signal_connect (item->image, "undo-event",
                        G_CALLBACK (gimp_face_item_tool_undo_event),
                        item);

      gimp_draw_tool_start (GIMP_DRAW_TOOL (tool), display);
      gimp_face_item_tool_update (item);
    }

  return TRUE;
}

static void
gimp_face_item_tool_control (GimpTool       *tool,
                             GimpToolAction  action,
                             GimpDisplay    *display)
{
  if (action == GIMP_TOOL_ACTION_HALT)
    gimp_face_item_tool_halt (GIMP_FACE_ITEM_TOOL (tool));

  GIMP_TOOL_CLASS (parent_class)->control (tool, action, display);
}

static void
gimp_face_item_tool_button_press (GimpTool            *tool,
                                  const GimpCoords    *coords,
                                  guint32              time,
                                  GdkModifierType      state,
                                  GimpButtonPressType  press_type,
                                  GimpDisplay         *display)
{
  GimpFaceItemTool    *item    = GIMP_FACE_ITEM_TOOL (tool);
  GimpFaceItemOptions *options = GIMP_FACE_ITEM_OPTIONS (gimp_tool_get_options (tool));

  if (press_type != GIMP_BUTTON_PRESS_NORMAL)
    return;

  /*  the photo could have been changed since the handles were made  */
  gimp_face_item_tool_update (item);

  if (item->widget)
    {
      gimp_tool_widget_hover (item->widget, coords, state, TRUE);

      if (gimp_tool_widget_button_press (item->widget, coords, time, state,
                                         press_type))
        {
          item->grab_widget = item->widget;
          item->effect      = options->effect;
          item->face        = options->face;
          item->moved       = FALSE;
          gimp_image_get_face_place (item->image, get_face (item, item->face),
                                     item->effect, &item->old_place);
        }
    }

  gimp_tool_control_activate (tool->control);
}

static void
gimp_face_item_tool_motion (GimpTool         *tool,
                            const GimpCoords *coords,
                            guint32           time,
                            GdkModifierType   state,
                            GimpDisplay      *display)
{
  GimpFaceItemTool *item = GIMP_FACE_ITEM_TOOL (tool);

  if (item->grab_widget)
    {
      gimp_tool_widget_motion (item->grab_widget, coords, time, state);
      gimp_face_item_tool_apply (item);
    }
}

static void
gimp_face_item_tool_button_release (GimpTool              *tool,
                                    const GimpCoords      *coords,
                                    guint32                time,
                                    GdkModifierType        state,
                                    GimpButtonReleaseType  release_type,
                                    GimpDisplay           *display)
{
  GimpFaceItemTool *item = GIMP_FACE_ITEM_TOOL (tool);

  gimp_tool_control_halt (tool->control);

  if (! item->grab_widget)
    return;

  gimp_tool_widget_button_release (item->grab_widget, coords, time, state,
                                   release_type);
  item->grab_widget = NULL;

  if (item->moved)
    {
      if (release_type == GIMP_BUTTON_RELEASE_CANCEL)
        gimp_image_set_face_place (item->image,
                                   gimp_get_user_context (item->image->gimp),
                                   item->face, item->effect, &item->old_place,
                                   FALSE, TRUE);

      gimp_image_finish_face_effects (item->image);
    }

  /*  updates the handles, and the slider in Easy Mode  */
  g_object_notify (G_OBJECT (gimp_tool_get_options (tool)), "effect");
}

static void
gimp_face_item_tool_options_notify (GimpTool         *tool,
                                    GimpToolOptions  *options,
                                    const GParamSpec *pspec)
{
  GIMP_TOOL_CLASS (parent_class)->options_notify (tool, options, pspec);

  if (! g_strcmp0 (pspec->name, "effect") || ! g_strcmp0 (pspec->name, "face"))
    gimp_face_item_tool_update (GIMP_FACE_ITEM_TOOL (tool));
}
