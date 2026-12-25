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

/* gimpoperationcolorwarper.h — Moves colors with a grid over them.
 *
 * exports: GimpOperationColorWarper, "gimp:color-warper"
 * used_by: app/operations/gimp-operations.c, app/actions/filters-actions.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | color-warper | created
 */

#pragma once

#include "gimpoperationpointfilter.h"
#include "gimpcolorwarp.h"


#define GIMP_TYPE_OPERATION_COLOR_WARPER            (gimp_operation_color_warper_get_type ())
#define GIMP_OPERATION_COLOR_WARPER(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_OPERATION_COLOR_WARPER, GimpOperationColorWarper))
#define GIMP_OPERATION_COLOR_WARPER_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass),  GIMP_TYPE_OPERATION_COLOR_WARPER, GimpOperationColorWarperClass))
#define GIMP_IS_OPERATION_COLOR_WARPER(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_OPERATION_COLOR_WARPER))
#define GIMP_IS_OPERATION_COLOR_WARPER_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass),  GIMP_TYPE_OPERATION_COLOR_WARPER))
#define GIMP_OPERATION_COLOR_WARPER_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj),  GIMP_TYPE_OPERATION_COLOR_WARPER, GimpOperationColorWarperClass))


typedef struct _GimpOperationColorWarper      GimpOperationColorWarper;
typedef struct _GimpOperationColorWarperClass GimpOperationColorWarperClass;

struct _GimpOperationColorWarper
{
  GimpOperationPointFilter  parent_instance;

  gchar                    *warp;  /*  see gimpcolorwarp.h  */
  GimpColorWarper          *warper;
};

struct _GimpOperationColorWarperClass
{
  GimpOperationPointFilterClass  parent_class;
};


GType   gimp_operation_color_warper_get_type (void) G_GNUC_CONST;
