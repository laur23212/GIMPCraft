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

/* gimpoperationcolorlookup.h — "gimp:color-lookup"
 *
 * exports: GimpOperationColorLookup
 * used_by: app/operations/gimp-operations.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#pragma once

#include "gimpoperationpointfilter.h"
#include "gimpcolorlookup.h"


#define GIMP_TYPE_OPERATION_COLOR_LOOKUP (gimp_operation_color_lookup_get_type ())
#define GIMP_OPERATION_COLOR_LOOKUP(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_OPERATION_COLOR_LOOKUP, GimpOperationColorLookup))


typedef struct _GimpOperationColorLookup      GimpOperationColorLookup;
typedef struct _GimpOperationColorLookupClass GimpOperationColorLookupClass;

struct _GimpOperationColorLookup
{
  GimpOperationPointFilter  parent_instance;

  gchar                    *name;
  gchar                    *table;
  GimpColorLookup          *lookup;
};

struct _GimpOperationColorLookupClass
{
  GimpOperationPointFilterClass  parent_class;
};


GType   gimp_operation_color_lookup_get_type (void) G_GNUC_CONST;
