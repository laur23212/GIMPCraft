/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpinpaint.h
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


/*  All functions work on tightly packed RGBA float pixels with
 *  premultiplied alpha, in a perceptual space.  Masks have one byte per
 *  pixel, nonzero meaning "inside the hole".
 */

gboolean   gimp_inpaint_fill     (gfloat       *pixels,
                                  const guchar *hole,
                                  gint          width,
                                  gint          height,
                                  gint          patch_radius,
                                  guint32       seed);

void       gimp_inpaint_membrane (gfloat       *pixels,
                                  const guchar *hole,
                                  gint          width,
                                  gint          height);

void       gimp_inpaint_blend    (gfloat       *dest,
                                  const gfloat *src,
                                  const guchar *hole,
                                  gint          width,
                                  gint          height,
                                  gdouble       adaptation);
