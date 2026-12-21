/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpretouchcore.h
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


/*  The base class of brushes that change the pixels under them. It takes care
 *  of the brush, dynamics, symmetry and application mode, subclasses only look
 *  at the pixels.
 */
#define GIMP_TYPE_RETOUCH_CORE            (gimp_retouch_core_get_type ())
#define GIMP_RETOUCH_CORE(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_RETOUCH_CORE, GimpRetouchCore))
#define GIMP_RETOUCH_CORE_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), GIMP_TYPE_RETOUCH_CORE, GimpRetouchCoreClass))
#define GIMP_IS_RETOUCH_CORE(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_RETOUCH_CORE))
#define GIMP_RETOUCH_CORE_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), GIMP_TYPE_RETOUCH_CORE, GimpRetouchCoreClass))


typedef struct _GimpRetouchCoreClass GimpRetouchCoreClass;

struct _GimpRetouchCore
{
  GimpBrushCore  parent_instance;

  /*  the colors when the stroke started, and the color to look for  */
  gfloat         foreground[4];
  gfloat         background[4];
  gfloat         sample[4];
  gboolean       have_sample;

  /*  the pixels to paint with, for the history brush  */
  GeglBuffer    *history;
  gint           history_offset_x;
  gint           history_offset_y;

  /*  which of the symmetric strokes the dab belongs to  */
  gint           stroke_index;
};

struct _GimpRetouchCoreClass
{
  GimpBrushCoreClass  parent_class;

  /*  whether each dab has to see the result of the last one  */
  gboolean            always_incremental;

  /*  Changes @pixels in place. @original has the same pixels as they were
   *  before the stroke. Both are R'G'B'A float and cover @rect, in drawable
   *  coordinates.
   */
  void (* process) (GimpRetouchCore     *core,
                    GimpDrawable        *drawable,
                    GimpRetouchOptions  *options,
                    gfloat              *pixels,
                    const gfloat        *original,
                    const GeglRectangle *rect,
                    const GimpCoords    *coords);
};


GType   gimp_retouch_core_get_type      (void);

GType   gimp_sponge_get_type            (void);
GType   gimp_history_brush_get_type     (void);
GType   gimp_color_replace_get_type     (void);
GType   gimp_background_eraser_get_type (void);

void    gimp_sponge_register            (Gimp                      *gimp,
                                         GimpPaintRegisterCallback  callback);
void    gimp_history_brush_register     (Gimp                      *gimp,
                                         GimpPaintRegisterCallback  callback);
void    gimp_color_replace_register     (Gimp                      *gimp,
                                         GimpPaintRegisterCallback  callback);
void    gimp_background_eraser_register (Gimp                      *gimp,
                                         GimpPaintRegisterCallback  callback);
