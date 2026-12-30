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

/* gimpoperationmatchlight.h — "gimp:match-light"
 *
 * exports: GimpOperationMatchLight
 * used_by: app/operations/gimp-operations.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#pragma once

#include <gegl-plugin.h>

#include "gimpmatchlight.h"


#define GIMP_TYPE_OPERATION_MATCH_LIGHT (gimp_operation_match_light_get_type ())
#define GIMP_OPERATION_MATCH_LIGHT(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_OPERATION_MATCH_LIGHT, GimpOperationMatchLight))


typedef struct _GimpOperationMatchLight      GimpOperationMatchLight;
typedef struct _GimpOperationMatchLightClass GimpOperationMatchLightClass;

struct _GimpOperationMatchLight
{
  GeglOperationFilter   parent_instance;

  GimpMatchLightValues  values;
};

struct _GimpOperationMatchLightClass
{
  GeglOperationFilterClass  parent_class;
};


GType   gimp_operation_match_light_get_type (void) G_GNUC_CONST;
