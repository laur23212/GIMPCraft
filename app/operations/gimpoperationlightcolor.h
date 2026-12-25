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

/* gimpoperationlightcolor.h — "gimp:light-color"
 *
 * exports: GimpOperationLightColor
 * used_by: app/operations/gimp-operations.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#pragma once

#include <gegl-plugin.h>

#include "gimplightcolor.h"


#define GIMP_TYPE_OPERATION_LIGHT_COLOR (gimp_operation_light_color_get_type ())
#define GIMP_OPERATION_LIGHT_COLOR(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_OPERATION_LIGHT_COLOR, GimpOperationLightColor))


typedef struct _GimpOperationLightColor      GimpOperationLightColor;
typedef struct _GimpOperationLightColorClass GimpOperationLightColorClass;

struct _GimpOperationLightColor
{
  GeglOperationFilter  parent_instance;

  GimpLightColorValues  values;
};

struct _GimpOperationLightColorClass
{
  GeglOperationFilterClass  parent_class;
};


GType   gimp_operation_light_color_get_type (void) G_GNUC_CONST;
