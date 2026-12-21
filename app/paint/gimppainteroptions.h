/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppainteroptions.h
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

#include "gimpretouchoptions.h"


#define GIMP_TYPE_PAINTER_OPTIONS            (gimp_painter_options_get_type ())
#define GIMP_PAINTER_OPTIONS(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_PAINTER_OPTIONS, GimpPainterOptions))
#define GIMP_IS_PAINTER_OPTIONS(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_PAINTER_OPTIONS))


typedef GimpRetouchOptionsClass GimpPainterOptionsClass;

/*  Shared by the brushes in gimppainterbrushes.c  */
struct _GimpPainterOptions
{
  GimpRetouchOptions   parent_instance;

  /*  mixer brush, in percent  */
  gdouble              wet;
  gdouble              load;
  gdouble              mix;
  gdouble              mix_flow;
  gboolean             load_brush;
  gboolean             clean_brush;

  /*  adjustment brush  */
  gdouble              exposure;     /*  in stops             */
  gdouble              contrast;     /*  these from -100..100 */
  gdouble              saturation;
  gdouble              temperature;

  /*  art history brush  */
  GimpArtHistoryStyle  style;
  gdouble              area;         /*  in pixels            */
  gdouble              difference;   /*  in percent           */
};


GType   gimp_painter_options_get_type (void) G_GNUC_CONST;
