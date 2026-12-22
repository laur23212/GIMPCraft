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

/* gimpoperationreplacecolor.h — Replaces a color, and keeps light and shadow.
 *
 * exports: GimpOperationReplaceColor, "gimp:replace-color"
 * used_by: app/operations/gimp-operations.c, app/actions/filters-actions.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#pragma once

#include "gimpoperationpointfilter.h"


#define GIMP_TYPE_OPERATION_REPLACE_COLOR            (gimp_operation_replace_color_get_type ())
#define GIMP_OPERATION_REPLACE_COLOR(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_OPERATION_REPLACE_COLOR, GimpOperationReplaceColor))
#define GIMP_OPERATION_REPLACE_COLOR_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass),  GIMP_TYPE_OPERATION_REPLACE_COLOR, GimpOperationReplaceColorClass))
#define GIMP_IS_OPERATION_REPLACE_COLOR(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_OPERATION_REPLACE_COLOR))
#define GIMP_IS_OPERATION_REPLACE_COLOR_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass),  GIMP_TYPE_OPERATION_REPLACE_COLOR))
#define GIMP_OPERATION_REPLACE_COLOR_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj),  GIMP_TYPE_OPERATION_REPLACE_COLOR, GimpOperationReplaceColorClass))


typedef struct _GimpOperationReplaceColor      GimpOperationReplaceColor;
typedef struct _GimpOperationReplaceColorClass GimpOperationReplaceColorClass;

struct _GimpOperationReplaceColor
{
  GimpOperationPointFilter  parent_instance;

  GeglColor                *from_color;
  GeglColor                *to_color;
  gdouble                   fuzziness;
};

struct _GimpOperationReplaceColorClass
{
  GimpOperationPointFilterClass  parent_class;
};


GType   gimp_operation_replace_color_get_type (void) G_GNUC_CONST;
