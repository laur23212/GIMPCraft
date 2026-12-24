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

/* gimpphotodreamer.h — Draws what could be in a hole of a photo.
 *
 * exports: GimpPhotoDreamer, gimp_photo_dreamer_size()
 * used_by: app/core/gimpphotofiller.cc → fill
 * rules:   C++ only, include it after onnxruntime_cxx_api.h
 *          throws what ONNX Runtime throws, and std::bad_alloc
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | reimagine | created
 */

#pragma once

#include <atomic>
#include <functional>
#include <vector>


/*  The size to draw at, for a part of a photo with this size  */
void gimp_photo_dreamer_size (gint  width,
                              gint  height,
                              gint *new_width,
                              gint *new_height);

/*  @folder:   where the downloaded files are
 *  @photo:    R'G'B', three to a pixel, 0..1
 *  @hole:     1 where something new is wanted, 0 elsewhere
 *  @progress: is called with 0..1, from the same thread
 *
 *  Returns the whole picture, also a little different outside of the hole.
 */
std::vector<gfloat>
     gimp_photo_dreamer_draw (const gchar                        *folder,
                              const Ort::RunOptions              &run_options,
                              const std::vector<gfloat>          &photo,
                              const std::vector<gfloat>          &hole,
                              gint                                width,
                              gint                                height,
                              const std::function<void (gdouble)> &progress);
