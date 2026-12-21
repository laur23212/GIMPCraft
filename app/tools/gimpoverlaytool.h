/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpoverlaytool.h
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


/*  A base class for tools that show something on the canvas as soon as the
 *  pointer is over it, not only after a click.
 */
#define GIMP_TYPE_OVERLAY_TOOL            (gimp_overlay_tool_get_type ())
#define GIMP_OVERLAY_TOOL(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_OVERLAY_TOOL, GimpOverlayTool))
#define GIMP_IS_OVERLAY_TOOL(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_OVERLAY_TOOL))


typedef struct _GimpOverlayTool      GimpOverlayTool;
typedef struct _GimpOverlayToolClass GimpOverlayToolClass;

struct _GimpOverlayTool
{
  GimpDrawTool  parent_instance;

  GimpCoords    hover;        /*  the last position of the pointer  */
};

struct _GimpOverlayToolClass
{
  GimpDrawToolClass  parent_class;

  const gchar       *status;  /*  the text in the status bar        */
};


GType      gimp_overlay_tool_get_type  (void) G_GNUC_CONST;

/*  Call these from button_press() and button_release()  */
void       gimp_overlay_tool_begin     (GimpOverlayTool  *overlay,
                                        const GimpCoords *coords,
                                        GimpDisplay      *display);
void       gimp_overlay_tool_end       (GimpOverlayTool  *overlay);

/*  A number of pixels on the screen, in image pixels  */
gdouble    gimp_overlay_tool_get_reach (GimpOverlayTool  *overlay,
                                        gdouble           pixels);
