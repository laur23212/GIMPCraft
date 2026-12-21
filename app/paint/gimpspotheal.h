/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpspotheal.h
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

#include "gimpbrushcore.h"


/*  Marks what the brush touches, and replaces it by texture that continues
 *  the surroundings when the stroke ends. GimpRemove does the same for whole
 *  objects, it looks for texture in a larger area.
 */
#define GIMP_TYPE_SPOT_HEAL            (gimp_spot_heal_get_type ())
#define GIMP_SPOT_HEAL(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_SPOT_HEAL, GimpSpotHeal))
#define GIMP_SPOT_HEAL_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), GIMP_TYPE_SPOT_HEAL, GimpSpotHealClass))
#define GIMP_IS_SPOT_HEAL(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_SPOT_HEAL))
#define GIMP_SPOT_HEAL_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), GIMP_TYPE_SPOT_HEAL, GimpSpotHealClass))


typedef struct _GimpSpotHealClass GimpSpotHealClass;

struct _GimpSpotHeal
{
  GimpBrushCore  parent_instance;
};

struct _GimpSpotHealClass
{
  GimpBrushCoreClass  parent_class;

  gboolean            search_far;
};


GType   gimp_spot_heal_get_type (void);
GType   gimp_remove_get_type    (void);

void    gimp_spot_heal_register (Gimp                      *gimp,
                                 GimpPaintRegisterCallback  callback);
void    gimp_remove_register    (Gimp                      *gimp,
                                 GimpPaintRegisterCallback  callback);
