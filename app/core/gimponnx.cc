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

/* gimponnx.cc — Loads ONNX Runtime, which runs neural networks.
 *
 * exports: gimp_onnx_init()
 * used_by: app/core/gimpobjectfinder.cc, app/core/gimpsubjectfinder.cc
 * rules:   load it when it is needed, never link to it: GIMPCraft has to start
 *          on computers where it is missing or does not run
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | moved here
 *          from gimpobjectfinder.cc, which is no longer the only one to need it
 */

#include "config.h"

#include <string.h>

#include <gio/gio.h>
#include <gmodule.h>

#include "libgimpbase/gimpbase.h"

#ifdef HAVE_ONNXRUNTIME
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
#endif

#include "gimponnx.h"


#ifdef HAVE_ONNXRUNTIME

static const OrtApi *
load_runtime (void)
{
  typedef const OrtApiBase * (ORT_API_CALL * GetApiBase) (void);

  GModule    *module = NULL;
  GetApiBase  get_api_base;

#ifdef G_OS_WIN32
  /*  The name depends on who has built it. Do not search in the system: some
   *  versions of Windows have an old one.
   */
  gchar *folder = g_build_filename (gimp_installation_directory (), "bin", NULL);
  GDir  *dir    = g_dir_open (folder, 0, NULL);

  if (dir)
    {
      const gchar *name;

      while (! module && (name = g_dir_read_name (dir)))
        {
          if (strstr (name, "onnxruntime")  &&
              ! strstr (name, "providers")  &&
              g_str_has_suffix (name, ".dll"))
            {
              gchar *path = g_build_filename (folder, name, NULL);

              module = g_module_open (path, G_MODULE_BIND_LAZY);
              g_free (path);
            }
        }

      g_dir_close (dir);
    }

  g_free (folder);
#elif defined (PLATFORM_OSX)
  module = g_module_open ("libonnxruntime.dylib", G_MODULE_BIND_LAZY);
#else
  /*  the AppImage has its own  */
  gchar *path = g_build_filename (gimp_installation_directory (), "lib",
                                  "libonnxruntime.so.1", NULL);

  if (g_file_test (path, G_FILE_TEST_EXISTS))
    module = g_module_open (path, G_MODULE_BIND_LAZY);

  g_free (path);

  if (! module)
    module = g_module_open ("libonnxruntime.so.1", G_MODULE_BIND_LAZY);

  if (! module)
    module = g_module_open ("libonnxruntime.so", G_MODULE_BIND_LAZY);
#endif

  if (! module)
    return NULL;

  if (! g_module_symbol (module, "OrtGetApiBase", (gpointer *) &get_api_base) ||
      ! get_api_base)
    {
      g_module_close (module);
      return NULL;
    }

  g_module_make_resident (module);

  /*  NULL if it is older than what this was built with  */
  return get_api_base ()->GetApi (ORT_API_VERSION);
}

#endif /* HAVE_ONNXRUNTIME */


/*  public functions  */

/**
 * gimp_onnx_init:
 *
 * Returns: whether neural networks can run on this computer.
 **/
gboolean
gimp_onnx_init (void)
{
#ifdef HAVE_ONNXRUNTIME
  static gsize    tried     = 0;
  static gboolean available = FALSE;

  /*  other threads wait here until it is known  */
  if (! g_once_init_enter (&tried))
    return available;

#if defined (G_OS_WIN32) && defined (__x86_64__)
  /*  The one of MSYS2 is built for these processors  */
  __builtin_cpu_init ();

  if (! __builtin_cpu_supports ("avx2") || ! __builtin_cpu_supports ("fma"))
    {
      g_once_init_leave (&tried, 1);
      return FALSE;
    }
#endif

  const OrtApi *api = load_runtime ();

  if (api)
    {
      Ort::InitApi (api);
      available = TRUE;
    }

  g_once_init_leave (&tried, 1);

  return available;
#else
  return FALSE;
#endif
}
