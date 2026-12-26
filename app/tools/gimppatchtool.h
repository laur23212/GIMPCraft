/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppatchtool.h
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


#pragma once

#include "gimpdrawtool.h"


#define GIMP_TYPE_PATCH_TOOL            (gimp_patch_tool_get_type ())
#define GIMP_PATCH_TOOL(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_PATCH_TOOL, GimpPatchTool))
#define GIMP_IS_PATCH_TOOL(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_PATCH_TOOL))
#define GIMP_PATCH_TOOL_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), GIMP_TYPE_PATCH_TOOL, GimpPatchToolClass))

#define GIMP_TYPE_CONTENT_MOVE_TOOL     (gimp_content_move_tool_get_type ())


typedef struct _GimpPatchTool      GimpPatchTool;
typedef struct _GimpPatchToolClass GimpPatchToolClass;

struct _GimpPatchTool
{
  GimpDrawTool    parent_instance;

  GimpLayer      *moving;        /*  a part moved before, dragged again  */
  gboolean        lasso;         /*  drawing a selection, or dragging it  */
  GimpChannelOps  operation;     /*  how to combine the lasso             */
  GArray         *points;

  gdouble         start_x;
  gdouble         start_y;
  gint            offset_x;
  gint            offset_y;

  GimpBoundSeg   *segs;
  gint            n_segs;
  GeglRectangle   bounds;        /*  of the selection, image coordinates  */
};

struct _GimpPatchToolClass
{
  GimpDrawToolClass  parent_class;

  const gchar       *status;

  /*  whether the preview shows the pixels under the outline at the place
   *  of the selection, or the selected pixels under the outline
   */
  gboolean        (* preview_at_selection) (GimpPatchTool *patch_tool);

  gboolean        (* apply)                (GimpPatchTool *patch_tool,
                                            GimpDrawable  *drawable);
};


GType   gimp_patch_tool_get_type          (void);
GType   gimp_content_move_tool_get_type   (void);

void    gimp_patch_tool_register          (GimpToolRegisterCallback  callback,
                                           gpointer                  data);
void    gimp_content_move_tool_register   (GimpToolRegisterCallback  callback,
                                           gpointer                  data);

/*  the checks that all retouch tools need  */
GimpDrawable * gimp_patch_tool_check_drawable (GimpTool    *tool,
                                               GimpDisplay *display);
