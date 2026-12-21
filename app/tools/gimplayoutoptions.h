/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimplayoutoptions.h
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

#include "core/gimptooloptions.h"


#define GIMP_TYPE_LAYOUT_OPTIONS            (gimp_layout_options_get_type ())
#define GIMP_LAYOUT_OPTIONS(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_LAYOUT_OPTIONS, GimpLayoutOptions))
#define GIMP_IS_LAYOUT_OPTIONS(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_LAYOUT_OPTIONS))

#define GIMP_LAYOUT_TOOL_GET_OPTIONS(t)     (GIMP_LAYOUT_OPTIONS (gimp_tool_get_options (GIMP_TOOL (t))))


typedef struct _GimpLayoutOptions    GimpLayoutOptions;
typedef struct _GimpToolOptionsClass GimpLayoutOptionsClass;

/*  Shared by the artboard, frame, perspective crop, count and pen tools, each
 *  one uses only some of these
 */
struct _GimpLayoutOptions
{
  GimpToolOptions  parent_instance;

  gint             artboard_width;
  gint             artboard_height;
  gboolean         artboard_white;
  gboolean         frame_ellipse;
  gboolean         frame_selected_layer;
  gint             crop_width;
  gint             crop_height;
  gboolean         show_grid;
  gdouble          curve_fit;
  gdouble          label_size;
};


GType       gimp_layout_options_get_type         (void) G_GNUC_CONST;

GtkWidget * gimp_artboard_options_gui            (GimpToolOptions *tool_options);
GtkWidget * gimp_frame_options_gui               (GimpToolOptions *tool_options);
GtkWidget * gimp_perspective_crop_options_gui    (GimpToolOptions *tool_options);
GtkWidget * gimp_count_options_gui               (GimpToolOptions *tool_options);
GtkWidget * gimp_freeform_pen_options_gui        (GimpToolOptions *tool_options);
