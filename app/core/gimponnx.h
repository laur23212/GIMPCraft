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

/* gimponnx.h — Loads ONNX Runtime, which runs neural networks.
 *
 * exports: gimp_onnx_init()
 * used_by: app/core/gimpobjectfinder.cc → get_network
 *          app/core/gimpsubjectfinder.cc → gimp_subject_finder_is_supported
 * rules:   C++ files define ORT_API_MANUAL_INIT before the header of ONNX
 *          Runtime, and only use it after this returned TRUE
 *          only call it from the main thread
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | created
 */

#pragma once

G_BEGIN_DECLS


gboolean   gimp_onnx_init (void);


G_END_DECLS
