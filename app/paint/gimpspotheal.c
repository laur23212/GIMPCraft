/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpspotheal.c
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

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"

#include "paint-types.h"

#include "gegl/gimp-gegl-loops.h"

#include "core/gimp.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-retouch.h"
#include "core/gimperror.h"
#include "core/gimpimage.h"
#include "core/gimpsymmetry.h"

#include "gimpretouchoptions.h"
#include "gimpspotheal.h"

#include "gimp-intl.h"


#define OVERLAY_OPACITY 0.5


typedef GimpSpotHeal      GimpRemove;
typedef GimpSpotHealClass GimpRemoveClass;


static gboolean   gimp_spot_heal_start  (GimpPaintCore     *paint_core,
                                         GList             *drawables,
                                         GimpPaintOptions  *paint_options,
                                         const GimpCoords  *coords,
                                         GError           **error);
static void       gimp_spot_heal_paint  (GimpPaintCore     *paint_core,
                                         GList             *drawables,
                                         GimpPaintOptions  *paint_options,
                                         GimpSymmetry      *sym,
                                         GimpPaintState     paint_state,
                                         guint32            time);
static void       gimp_spot_heal_motion (GimpPaintCore     *paint_core,
                                         GimpDrawable      *drawable,
                                         GimpPaintOptions  *paint_options,
                                         GimpSymmetry      *sym);
static void       gimp_spot_heal_finish (GimpPaintCore     *paint_core,
                                         GimpDrawable      *drawable,
                                         GimpPaintOptions  *paint_options);


G_DEFINE_TYPE (GimpSpotHeal, gimp_spot_heal, GIMP_TYPE_BRUSH_CORE)
G_DEFINE_TYPE (GimpRemove, gimp_remove, GIMP_TYPE_SPOT_HEAL)

#define parent_class gimp_spot_heal_parent_class


void
gimp_spot_heal_register (Gimp                      *gimp,
                         GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                GIMP_TYPE_SPOT_HEAL,
                GIMP_TYPE_RETOUCH_OPTIONS,
                "gimp-spot-heal",
                _("Spot Healing"),
                "gimp-tool-spot-heal");
}

void
gimp_remove_register (Gimp                      *gimp,
                      GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                gimp_remove_get_type (),
                GIMP_TYPE_RETOUCH_OPTIONS,
                "gimp-remove",
                _("Remove"),
                "gimp-tool-remove");
}

static void
gimp_spot_heal_class_init (GimpSpotHealClass *klass)
{
  GimpPaintCoreClass *paint_core_class = GIMP_PAINT_CORE_CLASS (klass);
  GimpBrushCoreClass *brush_core_class = GIMP_BRUSH_CORE_CLASS (klass);

  paint_core_class->start = gimp_spot_heal_start;
  paint_core_class->paint = gimp_spot_heal_paint;

  brush_core_class->handles_changing_brush = TRUE;

  klass->search_far = FALSE;
}

static void
gimp_spot_heal_init (GimpSpotHeal *spot_heal)
{
}

static void
gimp_remove_class_init (GimpRemoveClass *klass)
{
  klass->search_far = TRUE;
}

static void
gimp_remove_init (GimpRemove *remove)
{
}

static gboolean
gimp_spot_heal_start (GimpPaintCore     *paint_core,
                      GList             *drawables,
                      GimpPaintOptions  *paint_options,
                      const GimpCoords  *coords,
                      GError           **error)
{
  GimpRetouchOptions *options = GIMP_RETOUCH_OPTIONS (paint_options);

  if (! GIMP_PAINT_CORE_CLASS (parent_class)->start (paint_core, drawables,
                                                     paint_options, coords,
                                                     error))
    {
      return FALSE;
    }

  if (gimp_drawable_is_indexed (drawables->data))
    {
      g_set_error_literal (error, GIMP_ERROR, GIMP_FAILED,
                           _("This tool does not operate on indexed layers."));
      return FALSE;
    }

  /*  the image without the overlay  */
  paint_core->use_saved_proj = options->sample_merged;

  return TRUE;
}

static void
gimp_spot_heal_paint (GimpPaintCore    *paint_core,
                      GList            *drawables,
                      GimpPaintOptions *paint_options,
                      GimpSymmetry     *sym,
                      GimpPaintState    paint_state,
                      guint32           time)
{
  g_return_if_fail (g_list_length (drawables) == 1);

  switch (paint_state)
    {
    case GIMP_PAINT_STATE_INIT:
      break;

    case GIMP_PAINT_STATE_MOTION:
      gimp_spot_heal_motion (paint_core, drawables->data, paint_options, sym);
      break;

    case GIMP_PAINT_STATE_FINISH:
      gimp_spot_heal_finish (paint_core, drawables->data, paint_options);
      break;
    }
}

/* Paints an overlay, so that one can see what will be replaced. The canvas
 * buffer of the paint core collects the shape of the stroke.
 */
static void
gimp_spot_heal_motion (GimpPaintCore    *paint_core,
                       GimpDrawable     *drawable,
                       GimpPaintOptions *paint_options,
                       GimpSymmetry     *sym)
{
  GimpBrushCore *brush_core = GIMP_BRUSH_CORE (paint_core);
  GimpImage     *image      = gimp_item_get_image (GIMP_ITEM (drawable));
  GeglColor     *overlay    = gegl_color_new ("rgb(0.9, 0.2, 0.45)");
  GimpCoords     coords;
  gint           off_x, off_y;
  gint           n_strokes;
  gint           i;

  gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);
  coords = *(gimp_symmetry_get_origin (sym));
  coords.x -= off_x;
  coords.y -= off_y;
  gimp_symmetry_set_origin (sym, drawable, &coords);

  gimp_brush_core_eval_transform_dynamics (brush_core,
                                           image,
                                           paint_options,
                                           &coords);

  n_strokes = gimp_symmetry_get_size (sym);
  for (i = 0; i < n_strokes; i++)
    {
      GeglBuffer *paint_buffer;
      gint        paint_buffer_x, paint_buffer_y;
      gint        paint_width, paint_height;

      coords = *(gimp_symmetry_get_coords (sym, i));

      gimp_brush_core_eval_transform_symmetry (brush_core, sym, i);

      paint_buffer = gimp_paint_core_get_paint_buffer (paint_core, drawable,
                                                       paint_options,
                                                       GIMP_LAYER_MODE_NORMAL,
                                                       &coords,
                                                       &paint_buffer_x,
                                                       &paint_buffer_y,
                                                       &paint_width,
                                                       &paint_height);
      if (! paint_buffer)
        continue;

      gegl_buffer_set_color (paint_buffer, NULL, overlay);

      gimp_brush_core_paste_canvas (brush_core, drawable,
                                    &coords,
                                    GIMP_OPACITY_OPAQUE,
                                    OVERLAY_OPACITY,
                                    GIMP_LAYER_MODE_NORMAL,
                                    gimp_paint_options_get_brush_mode (paint_options),
                                    paint_options->brush_force,
                                    GIMP_PAINT_CONSTANT);
    }

  g_object_unref (overlay);
}

static void
gimp_spot_heal_finish (GimpPaintCore    *paint_core,
                       GimpDrawable     *drawable,
                       GimpPaintOptions *paint_options)
{
  GimpRetouchOptions *options = GIMP_RETOUCH_OPTIONS (paint_options);
  GeglBuffer         *orig    = gimp_paint_core_get_orig_image (paint_core,
                                                                drawable);
  GeglBuffer         *src     = NULL;
  GeglRectangle       bounds;
  gint                off_x   = 0;
  gint                off_y   = 0;

  bounds = *GEGL_RECTANGLE (paint_core->x1, paint_core->y1,
                            paint_core->x2 - paint_core->x1,
                            paint_core->y2 - paint_core->y1);

  if (! gegl_rectangle_intersect (&bounds, &bounds,
                                  gegl_buffer_get_extent (orig)))
    return;

  /*  remove the overlay  */
  gimp_gegl_buffer_copy (orig, &bounds, GEGL_ABYSS_NONE,
                         gimp_drawable_get_buffer (drawable), &bounds);
  gimp_drawable_update (drawable,
                        bounds.x, bounds.y, bounds.width, bounds.height);

  if (options->only_shadow &&
      GIMP_SPOT_HEAL_GET_CLASS (paint_core)->search_far)
    {
      gint i;

      /*  what is left of its rim goes away with the next ones  */
      for (i = 0; i < 3; i++)
        gimp_drawable_erase_shadow (drawable, paint_core->canvas_buffer, &bounds,
                                    i > 0, FALSE, NULL);
      return;
    }

  if (options->sample_merged)
    {
      src = gimp_paint_core_get_orig_proj (paint_core);

      gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);
    }

  /*  the paint core pushes the undo step  */
  gimp_drawable_inpaint (drawable, paint_core->canvas_buffer, &bounds,
                         src, off_x, off_y,
                         GIMP_SPOT_HEAL_GET_CLASS (paint_core)->search_far,
                         FALSE, NULL);
}
