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

/* gimponnxmodel.h — Reads the file of a neural network.
 *
 * exports: gimp_onnx_model_read()
 * used_by: app/core/gimpsubjectfinder.cc → get_network
 * related: app/core/gimponnx.h — loads what runs it
 * rules:   does not need ONNX Runtime
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | half floats | created
 */

#pragma once

G_BEGIN_DECLS


/*  A network with numbers of 16 bits is a small download, but processors
 *  calculate with 32 bits. Newer versions of ONNX Runtime still calculate with 16
 *  bits, more than ten times slower. So all numbers get 32 bits here.
 */
GBytes * gimp_onnx_model_read (const gchar  *path,
                               GError      **error);


G_END_DECLS
