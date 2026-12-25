/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpretouchoptions.h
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

#include "gimppaintoptions.h"


#define GIMP_TYPE_RETOUCH_OPTIONS            (gimp_retouch_options_get_type ())
#define GIMP_RETOUCH_OPTIONS(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_RETOUCH_OPTIONS, GimpRetouchOptions))
#define GIMP_IS_RETOUCH_OPTIONS(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_RETOUCH_OPTIONS))


typedef struct _GimpPaintOptionsClass GimpRetouchOptionsClass;

/*  Shared by the retouch paint cores, each one uses only some of these  */
struct _GimpRetouchOptions
{
  GimpPaintOptions      parent_instance;

  /*  sponge  */
  GimpSpongeMode        sponge_mode;
  gdouble               flow;
  gboolean              vibrance;

  /*  color replacement  */
  GimpColorReplaceMode  replace_mode;

  /*  color replacement and background eraser  */
  GimpRetouchSampling   sampling;
  GimpRetouchLimits     limits;
  gdouble               tolerance;
  gboolean              protect_foreground;

  /*  history brush  */
  GimpHistorySource     history_source;

  /*  spot healing and remove  */
  gboolean              sample_merged;

  /*  remove  */
  gboolean              only_shadow;
};


GType   gimp_retouch_options_get_type (void);
