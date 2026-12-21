/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995-1999 Spencer Kimball and Peter Mattis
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

#include "gimpselectionoptions.h"


#define GIMP_TYPE_FREE_SELECT_OPTIONS            (gimp_free_select_options_get_type ())
#define GIMP_FREE_SELECT_OPTIONS(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_FREE_SELECT_OPTIONS, GimpFreeSelectOptions))
#define GIMP_FREE_SELECT_OPTIONS_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), GIMP_TYPE_FREE_SELECT_OPTIONS, GimpFreeSelectOptionsClass))
#define GIMP_IS_FREE_SELECT_OPTIONS(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_FREE_SELECT_OPTIONS))
#define GIMP_IS_FREE_SELECT_OPTIONS_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), GIMP_TYPE_FREE_SELECT_OPTIONS))
#define GIMP_FREE_SELECT_OPTIONS_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), GIMP_TYPE_FREE_SELECT_OPTIONS, GimpFreeSelectOptionsClass))


typedef struct _GimpFreeSelectOptions GimpFreeSelectOptions;
typedef struct _GimpToolOptionsClass GimpFreeSelectOptionsClass;

struct _GimpFreeSelectOptions
{
  GimpSelectionOptions  parent_instance;

  gboolean              snap_to_edges;
  gdouble               snap_radius;
};


GType       gimp_free_select_options_get_type (void);

GtkWidget * gimp_free_select_options_gui      (GimpToolOptions *tool_options);
