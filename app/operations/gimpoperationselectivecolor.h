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

/* gimpoperationselectivecolor.h — "gimp:selective-color"
 *
 * exports: GimpOperationSelectiveColor
 * used_by: app/operations/gimp-operations.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#pragma once

#include "gimpoperationpointfilter.h"


enum
{
  GIMP_SELECTIVE_REDS,
  GIMP_SELECTIVE_YELLOWS,
  GIMP_SELECTIVE_GREENS,
  GIMP_SELECTIVE_CYANS,
  GIMP_SELECTIVE_BLUES,
  GIMP_SELECTIVE_MAGENTAS,
  GIMP_SELECTIVE_WHITES,
  GIMP_SELECTIVE_NEUTRALS,
  GIMP_SELECTIVE_BLACKS,

  GIMP_SELECTIVE_N_RANGES
};

enum
{
  GIMP_SELECTIVE_CYAN,
  GIMP_SELECTIVE_MAGENTA,
  GIMP_SELECTIVE_YELLOW,
  GIMP_SELECTIVE_BLACK,

  GIMP_SELECTIVE_N_INKS
};

gchar * gimp_selective_color_get_property (gint range,
                                           gint ink);


#define GIMP_TYPE_OPERATION_SELECTIVE_COLOR (gimp_operation_selective_color_get_type ())
#define GIMP_OPERATION_SELECTIVE_COLOR(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_OPERATION_SELECTIVE_COLOR, GimpOperationSelectiveColor))


typedef struct _GimpOperationSelectiveColor      GimpOperationSelectiveColor;
typedef struct _GimpOperationSelectiveColorClass GimpOperationSelectiveColorClass;

struct _GimpOperationSelectiveColor
{
  GimpOperationPointFilter  parent_instance;

  gdouble                   inks[GIMP_SELECTIVE_N_RANGES][GIMP_SELECTIVE_N_INKS];
  gboolean                  relative;
};

struct _GimpOperationSelectiveColorClass
{
  GimpOperationPointFilterClass  parent_class;
};


GType   gimp_operation_selective_color_get_type (void) G_GNUC_CONST;
