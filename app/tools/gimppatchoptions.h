/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppatchoptions.h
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


#define GIMP_TYPE_PATCH_OPTIONS (gimp_patch_options_get_type ())
#define GIMP_PATCH_OPTIONS(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_PATCH_OPTIONS, GimpPatchOptions))

#define GIMP_PATCH_TOOL_GET_OPTIONS(t) (GIMP_PATCH_OPTIONS (gimp_tool_get_options (GIMP_TOOL (t))))


typedef struct _GimpPatchOptions     GimpPatchOptions;
typedef struct _GimpToolOptionsClass GimpPatchOptionsClass;

/*  Shared by the retouch tools that are not brushes, each one uses only some
 *  of these
 */
struct _GimpPatchOptions
{
  GimpToolOptions  parent_instance;

  /*  patch  */
  gboolean         to_destination;

  /*  content-aware move  */
  gboolean         keep_original;
  gboolean         onto_layer;    /*  Easy Mode: what is moved gets a layer  */

  /*  patch and content-aware move  */
  gdouble          adaptation;

  /*  red eye  */
  gdouble          red_threshold;
  gdouble          darken;

  /*  magic eraser  */
  gdouble          threshold;
  gboolean         antialias;
  gboolean         contiguous;
  gboolean         sample_merged;
};


GType       gimp_patch_options_get_type         (void);

GtkWidget * gimp_patch_options_gui              (GimpToolOptions *tool_options);
GtkWidget * gimp_content_move_options_gui       (GimpToolOptions *tool_options);
GtkWidget * gimp_red_eye_options_gui            (GimpToolOptions *tool_options);
GtkWidget * gimp_magic_eraser_options_gui       (GimpToolOptions *tool_options);
