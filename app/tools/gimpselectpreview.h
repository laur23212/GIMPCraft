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

/* gimpselectpreview.h — Finds what would be selected, while the pointer moves.
 *
 * exports: GimpSelectPreview, gimp_select_preview_*()
 * used_by: app/tools/gimppaintselecttool.c, app/tests/test-select-preview.c
 * rules:   only call it from the main thread, it calls back there as well
 *          all coordinates are the ones of the reduced image
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#pragma once

#include "core/gimpobjectfinder.h"


typedef struct _GimpSelectPreview GimpSelectPreview;

/*  @mask is a "Y float" buffer with the size of the reduced image, or NULL when
 *  nothing was found.
 */
typedef void (* GimpSelectPreviewFunc) (GeglBuffer *mask,
                                        gpointer    data);


GimpSelectPreview * gimp_select_preview_new           (Gimp                  *gimp,
                                                       GimpSelectPreviewFunc  func,
                                                       gpointer               data);
void                gimp_select_preview_free          (GimpSelectPreview     *preview);

void                gimp_select_preview_set_image     (GimpSelectPreview     *preview,
                                                       GeglBuffer            *reduced);
void                gimp_select_preview_set_selection (GimpSelectPreview     *preview,
                                                       GeglBuffer            *selection,
                                                       GimpChannelOps         operation);

void                gimp_select_preview_find          (GimpSelectPreview     *preview,
                                                       const GimpVector2     *points,
                                                       gint                   n_points,
                                                       gdouble                stroke_width,
                                                       GimpObjectExtent       wanted);
void                gimp_select_preview_cancel        (GimpSelectPreview     *preview);
