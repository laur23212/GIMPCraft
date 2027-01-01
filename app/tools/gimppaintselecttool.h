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

#pragma once

#include "gimpdrawtool.h"


#define GIMP_TYPE_PAINT_SELECT_TOOL            (gimp_paint_select_tool_get_type ())
#define GIMP_PAINT_SELECT_TOOL(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_PAINT_SELECT_TOOL, GimpPaintSelectTool))
#define GIMP_PAINT_SELECT_TOOL_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), GIMP_TYPE_PAINT_SELECT_TOOL, GimpPaintSelectToolClass))
#define GIMP_IS_PAINT_SELECT_TOOL(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_PAINT_SELECT_TOOL))
#define GIMP_IS_PAINT_SELECT_TOOL_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), GIMP_TYPE_PAINT_SELECT_TOOL))
#define GIMP_PAINT_SELECT_TOOL_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), GIMP_TYPE_PAINT_SELECT_TOOL, GimpPaintSelectToolClass))

#define GIMP_PAINT_SELECT_TOOL_GET_OPTIONS(t)  (GIMP_PAINT_SELECT_OPTIONS (gimp_tool_get_options (GIMP_TOOL (t))))


typedef struct _GimpPaintSelectTool      GimpPaintSelectTool;
typedef struct _GimpPaintSelectToolClass GimpPaintSelectToolClass;

struct _GimpPaintSelectTool
{
  GimpDrawTool           parent_instance;

  GimpChannelOps         saved_op;       /*  selection mode before modifier press */

  GimpChannelOps         painting_op;    /*  selection mode at start of painting. */
  gboolean               rectangle;      /*  whether a rectangle is being drawn   */
  gboolean               simple;         /*  see GimpPaintSelectSimple            */
  gint                   size;           /*  of the brush, in pixels of the image */

  GeglBuffer            *colors;         /*  where the objects are searched       */
  gint                   colors_x;
  gint                   colors_y;
  GeglBuffer            *stroke;         /*  what the user painted so far         */
  GeglBuffer            *scribble;       /*  the shape of the brush               */

  GArray                *path;           /*  the points of the stroke             */

  GimpVector2            start_pos;
  GimpVector2            last_pos;

  struct _GimpSelectPreview *preview;    /*  searches while the pointer moves    */

  GeglBuffer            *reduced;        /*  a small copy of the image, for it   */
  gdouble                reduced_scale;
  gint                   reduced_x;
  gint                   reduced_y;
  GimpImage             *reduced_image;  /*  weak  */
  gpointer               reduced_source; /*  only to compare it  */

  struct _GimpSelectDrops *drops;        /*  what is painted on, while it is     */
  GeglBuffer            *live_before;    /*  the selection before that           */
  GeglBuffer            *live_outline;   /*  the selection now, as it is seen    */
  GeglBuffer            *live_tint;      /*  what has changed in it              */
  GeglRectangle          live_area;      /*  of both, in pixels of the screen    */
  gdouble                live_scale;
  GeglRectangle          live_changed;   /*  not shown yet, in the image         */
  guint                  live_id;

  GimpBoundSeg          *segs;           /*  the outline while painting          */
  gint                   n_segs;

  guint                  hover_id;
  GimpDisplay           *hover_display;  /*  weak  */
  GimpVector2            hover_pos;

  GeglBuffer            *shown_mask;     /*  on top of the image  */
  GimpDisplay           *shown_display;  /*  weak  */
};

struct _GimpPaintSelectToolClass
{
  GimpDrawToolClass  parent_class;

  /*  Select whole objects, with a click or a rectangle, instead of painting  */
  gboolean           whole_objects;
};


void    gimp_paint_select_tool_register (GimpToolRegisterCallback  callback,
                                         gpointer                  data);

GType   gimp_paint_select_tool_get_type (void);
