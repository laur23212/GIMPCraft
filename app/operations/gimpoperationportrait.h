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

/* gimpoperationportrait.h — "gimp:portrait", used by the layers of Easy Mode.
 *
 * exports: GimpOperationPortrait
 * used_by: app/operations/gimp-operations.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | portrait jobs | created
 */

#pragma once

#include <gegl-plugin.h>


#define GIMP_TYPE_OPERATION_PORTRAIT (gimp_operation_portrait_get_type ())
#define GIMP_OPERATION_PORTRAIT(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_OPERATION_PORTRAIT, GimpOperationPortrait))


typedef struct _GimpOperationPortrait      GimpOperationPortrait;
typedef struct _GimpOperationPortraitClass GimpOperationPortraitClass;

struct _GimpOperationPortrait
{
  GeglOperationFilter       parent_instance;

  gint                      job;
  gint                      radius;
  gdouble                   strength;
  GeglColor                *color;
};

struct _GimpOperationPortraitClass
{
  GeglOperationFilterClass  parent_class;
};


GType   gimp_operation_portrait_get_type (void) G_GNUC_CONST;
