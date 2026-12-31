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

/* gimponnxkeep.h — Keeps a neural network for a while after it was used.
 *
 * exports: GimpOnnxKeep
 * used_by: app/core/gimpsubjectfinder.cc, app/core/gimpphotofiller.cc
 * rules:   C++ only. Any thread can call get()
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <string>

#include <glib.h>


/*  To load a network takes seconds, and who uses one often does so again soon. They
 *  need hundreds of MB, so nobody has to pay for them for the rest of the day.
 */
#define GIMP_ONNX_KEEP_SECONDS 150


template <class Network>
class GimpOnnxKeep
{
public:

  /*  Returns the network of the file @name, which @load makes if it is not there
   *  anymore
   */
  std::shared_ptr<Network>
  get (const std::string                          &name,
       const std::function<Network * (void)>      &load)
  {
    std::lock_guard<std::mutex> guard (lock);

    if (! network || name != kept_name)
      {
        network.reset ();
        network.reset (load ());
        kept_name = name;
      }

    if (timeout)
      g_source_remove (timeout);

    timeout = g_timeout_add_seconds (GIMP_ONNX_KEEP_SECONDS, drop, this);

    return network;
  }

private:

  static gboolean
  drop (gpointer data)
  {
    GimpOnnxKeep                *keep = (GimpOnnxKeep *) data;
    std::shared_ptr<Network>     old;
    std::unique_lock<std::mutex> guard (keep->lock, std::try_to_lock);

    /*  it is being loaded  */
    if (! guard.owns_lock ())
      return G_SOURCE_CONTINUE;

    /*  somebody still works with it  */
    if (keep->network.use_count () > 1)
      return G_SOURCE_CONTINUE;

    old.swap (keep->network);
    keep->timeout = 0;

    return G_SOURCE_REMOVE;
  }

  std::mutex                lock;
  std::shared_ptr<Network>  network;
  std::string               kept_name;
  guint                     timeout = 0;
};
