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

/* gimpphotodreamer.cc — Draws what could be in a hole of a photo.
 *
 * exports: gimp_photo_dreamer_draw(), gimp_photo_dreamer_size()
 * used_by: app/core/gimpphotofiller.cc → fill
 * related: data/models/dream-*.onnx — the networks without their numbers, made
 *          by tools/make-dream-models.py
 *          app/dialogs/remove-object.c — downloads the numbers
 * rules:   only one of the networks is in memory at a time, they are large
 *          the numbers are read right out of the downloaded files, at fixed
 *          places. Other versions of these files do not work
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | reimagine | created
 */

/*  Other ways to fill a hole continue what is around it. That is not enough
 *  when a person covered half of the photo: something new has to be invented.
 *
 *  This is Stable Diffusion 1.5 for inpainting (Rombach et al., "High-Resolution
 *  Image Synthesis with Latent Diffusion Models", 2022). It starts with noise and
 *  takes away what does not look like a photo, step by step. "LCM-LoRA" by Luo et
 *  al., 2023, brings that from fifty steps down to a few, so that it can be done
 *  without a graphics card.
 *
 *  It does not get a description from the user. What it was told is always the
 *  same, and part of the network file: an empty place without people. That alone
 *  does not help, it likes to draw a new person into a hole that looks like one.
 *  So the network was changed: the hole only looks at what is around it, see
 *  LookAround in tools/make-dream-models.py.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <random>

#include <gio/gio.h>

#include "libgimpbase/gimpbase.h"

#ifdef HAVE_ONNXRUNTIME
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
#include <onnxruntime_session_options_config_keys.h>

#include "gimpphotodreamer.h"


#define AREA        (512 * 512)  /* what the network was trained with         */
#define MULTIPLE    64           /* sides it can work with                    */
#define CELL        8            /* it works with cells of 8 x 8 pixels ...   */
#define CHANNELS    4            /* ... with four numbers each                */
#define SCALE       0.18215f     /* which are this much smaller               */

#define STEPS       8
#define TRAIN_STEPS 1000
#define LCM_STEPS   50
#define BETA_START  0.00085
#define BETA_END    0.012

#define SEED        7            /* the same photo gives the same result      */


typedef std::vector<gfloat> FloatVector;


/*  private functions  */

static Ort::Session
load_network (Ort::Env    &env,
              const gchar *name,
              const gchar *folder)
{
  gchar               *path  = g_build_filename (gimp_data_directory (),
                                                 "models", name, nullptr);
  gchar               *data  = NULL;
  gsize                size  = 0;
  GError              *error = NULL;
  Ort::SessionOptions  options;

  g_file_get_contents (path, &data, &size, &error);
  g_free (path);

  std::unique_ptr<gchar, decltype (&g_free)> free_data (data, g_free);

  if (! data)
    {
      std::string message = error->message;

      g_error_free (error);
      throw std::runtime_error (message);
    }

  /*  leave the processor to the rest of GIMPCraft between two steps  */
  options.AddConfigEntry (kOrtSessionOptionsConfigAllowIntraOpSpinning, "0");
  options.AddConfigEntry (kOrtSessionOptionsModelExternalInitializersFileFolderPath,
                          folder);
  options.DisableCpuMemArena ();
  options.SetLogSeverityLevel (ORT_LOGGING_LEVEL_ERROR);

  return Ort::Session (env, data, size, options);
}

static FloatVector
run_network (Ort::Session                        &session,
             const Ort::RunOptions               &run_options,
             FloatVector                         &input,
             const std::vector<int64_t>          &dims,
             gsize                                n_wanted,
             gfloat                               time = -1.0f)
{
  const char    *inputs[]    = { "input", "time" };
  const char    *outputs[]   = { "output" };
  const int64_t  time_dims[] = { 1 };
  auto           info        = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator,
                                                           OrtMemTypeDefault);

  std::vector<Ort::Value> tensors;

  tensors.push_back (Ort::Value::CreateTensor<float> (info,
                                                      input.data (), input.size (),
                                                      dims.data (), dims.size ()));
  if (time >= 0.0f)
    tensors.push_back (Ort::Value::CreateTensor<float> (info, &time, 1,
                                                        time_dims, 1));

  auto output      = session.Run (run_options, inputs,
                                  tensors.data (), tensors.size (), outputs, 1);
  auto output_info = output[0].GetTensorTypeAndShapeInfo ();

  if (output_info.GetElementCount () != n_wanted ||
      output_info.GetElementType () != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT)
    throw std::runtime_error ("the network gives something of an unexpected size");

  const gfloat *data = output[0].GetTensorData<float> ();

  return FloatVector (data, data + n_wanted);
}


/*  public functions  */

void
gimp_photo_dreamer_size (gint  width,
                         gint  height,
                         gint *new_width,
                         gint *new_height)
{
  const gdouble scale = sqrt ((gdouble) AREA / ((gdouble) width * height));

  *new_width  = CLAMP ((gint) rint (width  * scale / MULTIPLE), 4, 16) * MULTIPLE;
  *new_height = CLAMP ((gint) rint (height * scale / MULTIPLE), 4, 16) * MULTIPLE;
}

FloatVector
gimp_photo_dreamer_draw (const gchar                         *folder,
                         const Ort::RunOptions               &run_options,
                         const FloatVector                   &photo,
                         const FloatVector                   &hole,
                         gint                                 width,
                         gint                                 height,
                         const std::function<void (gdouble)> &progress)
{
  const gsize n       = (gsize) width * height;
  const gint  columns = width  / CELL;
  const gint  rows    = height / CELL;
  const gsize cells   = (gsize) columns * rows;
  const gsize size    = CHANNELS * cells;

  Ort::Env                         env { ORT_LOGGING_LEVEL_ERROR, "GIMPCraft" };
  std::mt19937                     generator (SEED);
  std::normal_distribution<gfloat> normal;
  FloatVector                      around;
  FloatVector                      current (size);
  FloatVector                      cell_mask (cells);

  /*  a cell with a bit of the hole in it is part of it  */
  for (gint y = 0; y < height; y++)
    for (gint x = 0; x < width; x++)
      if (hole[(gsize) y * width + x] > 0.0f)
        cell_mask[(gsize) (y / CELL) * columns + x / CELL] = 1.0f;

  {
    Ort::Session session = load_network (env, "dream-encoder.onnx", folder);
    FloatVector  input (3 * n);

    progress (0.05);

    for (gsize i = 0; i < n; i++)
      for (gint c = 0; c < 3; c++)
        input[c * n + i] = (hole[i] > 0.0f ? 0.0f :
                            CLAMP (photo[3 * i + c], 0.0f, 1.0f) * 2.0f - 1.0f);

    around = run_network (session, run_options, input,
                          { 1, 3, height, width }, size);

    for (gfloat &value : around)
      value *= SCALE;
  }

  progress (0.1);

  {
    Ort::Session         session = load_network (env, "dream-unet.onnx", folder);
    std::vector<gdouble> kept (TRAIN_STEPS);   /*  how much is not noise  */
    std::vector<gint>    times;
    FloatVector          input (2 * size + cells);

    progress (0.25);

    for (gint i = 0; i < TRAIN_STEPS; i++)
      {
        const gdouble t    = i / (TRAIN_STEPS - 1.0);
        const gdouble beta = pow (sqrt (BETA_START) +
                                  t * (sqrt (BETA_END) - sqrt (BETA_START)), 2.0);

        kept[i] = (i ? kept[i - 1] : 1.0) * (1.0 - beta);
      }

    for (gint i = 0; i < STEPS; i++)
      times.push_back ((LCM_STEPS - i * LCM_STEPS / STEPS) *
                       (TRAIN_STEPS / LCM_STEPS) - 1);

    for (gsize i = 0; i < size; i++)
      current[i] = normal (generator);

    for (gint step = 0; step < STEPS; step++)
      {
        const gdouble signal = sqrt (kept[times[step]]);
        const gdouble noise  = sqrt (1.0 - kept[times[step]]);
        const gdouble scaled = times[step] * 10.0;
        const gdouble skip   = 0.25 / (scaled * scaled + 0.25);
        const gdouble keep   = scaled / sqrt (scaled * scaled + 0.25);

        std::copy (current.begin (),   current.end (),   input.begin ());
        std::copy (cell_mask.begin (), cell_mask.end (), input.begin () + size);
        std::copy (around.begin (),    around.end (),    input.begin () + size + cells);

        FloatVector found = run_network (session, run_options, input,
                                         { 1, 2 * CHANNELS + 1, rows, columns },
                                         size, times[step]);

        for (gsize i = 0; i < size; i++)
          {
            const gdouble clean = (current[i] - noise * found[i]) / signal;
            const gdouble next  = keep * clean + skip * current[i];

            if (step < STEPS - 1)
              current[i] = (sqrt (kept[times[step + 1]]) * next +
                            sqrt (1.0 - kept[times[step + 1]]) * normal (generator));
            else
              current[i] = next;
          }

        progress (0.25 + 0.65 * (step + 1) / STEPS);
      }
  }

  {
    Ort::Session session = load_network (env, "dream-decoder.onnx", folder);
    FloatVector  result (3 * n);

    for (gfloat &value : current)
      value /= SCALE;

    FloatVector drawn = run_network (session, run_options, current,
                                     { 1, CHANNELS, rows, columns }, 3 * n);

    /*  written like this, it is 0 for values which are not numbers  */
    for (gsize i = 0; i < n; i++)
      for (gint c = 0; c < 3; c++)
        {
          const gfloat value = drawn[c * n + i] * 0.5f + 0.5f;

          result[3 * i + c] = value > 0.0f ? MIN (value, 1.0f) : 0.0f;
        }

    progress (1.0);

    return result;
  }
}

#endif /* HAVE_ONNXRUNTIME */
