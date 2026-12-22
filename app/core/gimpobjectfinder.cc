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

/* gimpobjectfinder.cc — Finds objects with a neural network.
 *
 * exports: gimp_object_finder_reduce(), gimp_object_finder_prepare(),
 *          gimp_object_finder_find()
 * used_by: app/tools/gimppaintselecttool.c → gimp_paint_select_tool_select
 * related: app/core/gimpsegmentation.cc — moves the outline to the exact edges
 *          app/core/gimponnx.cc — loads ONNX Runtime
 * rules:   names of inputs and outputs are set by tools/export-object-model.py
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | object-selection | created
 * message: the encoder takes a second or two, but only once per image. The
 *          decoder takes less than 0.1 s, for each selection
 */

/*  The network is MobileSAM:
 *
 *    C. Zhang et al., "Faster Segment Anything: Towards Lightweight SAM for
 *    Mobile Applications", 2023.
 *
 *  Colors alone do not tell that a face, a white shirt and a dark suit are one
 *  object, or that a dark suit in front of dark furniture is not. The network
 *  does, but its masks are only 256 pixels wide. So it says what the object
 *  is, and gimp_segmentation_snap_to_edges() says where exactly it ends.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include <gegl.h>
#include <gio/gio.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#ifdef HAVE_ONNXRUNTIME
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
#endif

#include "gimpobjectfinder.h"
#include "gimponnx.h"
#include "gimpsegmentation.h"


#ifdef HAVE_ONNXRUNTIME

#define INPUT_SIZE  GIMP_OBJECT_FINDER_SIZE
#define MASK_SIZE   256   /* and gives masks of this size              */
#define N_MASKS     4     /* the first one is for unambiguous prompts  */
#define MAX_POINTS  8
#define SPACING     64    /* closer points are taken for tiny details  */
#define MIN_SCORE   0.75f /* how sure the network has to be about a part */
#define SCORE_RANGE 0.07f /* compared to what it is most sure about    */

enum
{
  LABEL_NOTHING      = -1,
  LABEL_OBJECT       = 1,
  LABEL_TOP_LEFT     = 2,
  LABEL_BOTTOM_RIGHT = 3
};

typedef std::vector<gfloat> FloatVector;

struct Network
{
  Ort::Env     env;
  Ort::Session encoder { nullptr };
  Ort::Session decoder { nullptr };

  gchar       *digest = NULL;  /* of the image which embedding belongs to */
  FloatVector  embedding;
};

/*  the image, scaled to fit the input of the network  */
struct Input
{
  gint        width;
  gint        height;
  gint        mask_width;   /* the part of the masks which has the image */
  gint        mask_height;
  gdouble     scale;
  FloatVector pixels;
};


static Ort::Session
load_model (Ort::Env    &env,
            const gchar *name)
{
  Ort::SessionOptions  options;
  gchar               *path  = g_build_filename (gimp_data_directory (),
                                                 "models", name, NULL);
  gchar               *data  = NULL;
  gsize                size  = 0;
  GError              *error = NULL;

  /*  give the memory back, objects are not searched all the time  */
  options.DisableCpuMemArena ();
  options.SetLogSeverityLevel (ORT_LOGGING_LEVEL_ERROR);

  /*  read it here, for file names in any language  */
  if (! g_file_get_contents (path, &data, &size, &error))
    {
      std::string message = error->message;

      g_clear_error (&error);
      g_free (path);

      throw Ort::Exception (std::move (message), ORT_NO_SUCHFILE);
    }

  g_free (path);

  std::vector<gchar> model (data, data + size);

  g_free (data);

  return Ort::Session (env, model.data (), model.size (), options);
}

static Network *
get_network (void)
{
  static Network  *network = NULL;
  static gboolean  tried   = FALSE;

  if (tried)
    return network;

  tried = TRUE;

  if (! gimp_onnx_init ())
    {
      g_printerr ("Object selection: ONNX Runtime was not found, "
                  "only colors will be used.\n");
      return NULL;
    }

  try
    {
      Network *n = new Network;

      n->encoder = load_model (n->env, "object-encoder.onnx");
      n->decoder = load_model (n->env, "object-decoder.onnx");

      network = n;
    }
  catch (const std::exception &e)
    {
      g_printerr ("Object selection: %s\n", e.what ());
    }

  return network;
}

/*  @reduced is what gimp_object_finder_reduce() returns  */
static void
read_input (GeglBuffer *reduced,
            Input      &input)
{
  static const gfloat mean[3]      = { 123.675f, 116.28f, 103.53f };
  static const gfloat deviation[3] = { 58.395f, 57.12f, 57.375f };

  const GeglRectangle roi = *gegl_buffer_get_extent (reduced);

  input.scale  = (gdouble) INPUT_SIZE / MAX (roi.width, roi.height);
  input.width  = CLAMP (ROUND (roi.width  * input.scale), 1, INPUT_SIZE);
  input.height = CLAMP (ROUND (roi.height * input.scale), 1, INPUT_SIZE);

  input.mask_width  = (input.width  * MASK_SIZE + INPUT_SIZE - 1) / INPUT_SIZE;
  input.mask_height = (input.height * MASK_SIZE + INPUT_SIZE - 1) / INPUT_SIZE;

  FloatVector source ((gsize) roi.width * roi.height * 4);

  gegl_buffer_get (reduced, &roi, 1.0,
                   babl_format_with_space ("R'G'B'A float", babl_space ("sRGB")),
                   source.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  input.pixels.assign ((gsize) 3 * INPUT_SIZE * INPUT_SIZE, 0.0f);

  for (gint y = 0; y < input.height; y++)
    for (gint x = 0; x < input.width; x++)
      {
        gdouble sx = CLAMP ((x + 0.5) * roi.width  / input.width  - 0.5,
                            0.0, roi.width  - 1.0);
        gdouble sy = CLAMP ((y + 0.5) * roi.height / input.height - 0.5,
                            0.0, roi.height - 1.0);
        gint    x0 = sx;
        gint    y0 = sy;
        gint    x1 = MIN (x0 + 1, roi.width  - 1);
        gint    y1 = MIN (y0 + 1, roi.height - 1);
        gfloat  fx = sx - x0;
        gfloat  fy = sy - y0;

        const gfloat *p[4] = { &source[4 * ((gsize) y0 * roi.width + x0)],
                               &source[4 * ((gsize) y0 * roi.width + x1)],
                               &source[4 * ((gsize) y1 * roi.width + x0)],
                               &source[4 * ((gsize) y1 * roi.width + x1)] };
        const gfloat  w[4] = { (1 - fx) * (1 - fy), fx * (1 - fy),
                               (1 - fx) * fy,       fx * fy };

        for (gint c = 0; c < 3; c++)
          {
            gfloat value = 0.0f;

            /*  transparent pixels look like a gray background  */
            for (gint i = 0; i < 4; i++)
              value += w[i] * (0.5f + (CLAMP (p[i][c], 0.0f, 1.0f) - 0.5f) *
                                      CLAMP (p[i][3], 0.0f, 1.0f));

            input.pixels[((gsize) c * INPUT_SIZE + y) * INPUT_SIZE + x] =
              (255.0f * value - mean[c]) / deviation[c];
          }
      }
}

static Ort::Value
wrap (FloatVector                 &values,
      const std::vector<int64_t>  &shape)
{
  static Ort::MemoryInfo info =
    Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);

  return Ort::Value::CreateTensor<float> (info,
                                          values.data (), values.size (),
                                          shape.data (), shape.size ());
}

static void
encode (Network &network,
        Input   &input)
{
  static const char *input_names[]  = { "image" };
  static const char *output_names[] = { "embedding" };

  gchar *digest;

  /*  The buffer is the same one after the image was changed, so compare what
   *  is in it.
   */
  digest = g_compute_checksum_for_data (G_CHECKSUM_SHA1,
                                        (const guchar *) input.pixels.data (),
                                        input.pixels.size () * sizeof (gfloat));

  if (! g_strcmp0 (digest, network.digest))
    {
      g_free (digest);
      return;
    }

  g_clear_pointer (&network.digest, g_free);

  try
    {
      Ort::Value image  = wrap (input.pixels, { 1, 3, INPUT_SIZE, INPUT_SIZE });
      auto       output = network.encoder.Run (Ort::RunOptions { nullptr },
                                               input_names, &image, 1,
                                               output_names, 1);

      const gfloat *data = output[0].GetTensorData<float> ();

      network.embedding.assign (data, data + 256 * 64 * 64);
      network.digest = digest;
    }
  catch (...)
    {
      g_free (digest);
      throw;
    }
}

/*  Removes islands without any of the points, and fills pinholes  */
static void
clean_mask (std::vector<guint8>     &inside,
            gint                     width,
            gint                     height,
            const std::vector<gint> &seeds)
{
  std::vector<guint8> visited (inside.size (), 0);
  std::vector<gint>   area;
  gsize               total = std::count (inside.begin (), inside.end (), 1);

  for (gint start = 0; start < width * height; start++)
    {
      if (visited[start])
        continue;

      guint8   value = inside[start];
      gboolean edge  = FALSE;

      area.assign (1, start);
      visited[start] = 1;

      for (gsize n = 0; n < area.size (); n++)
        {
          gint i = area[n];
          gint x = i % width;
          gint y = i / width;

          gint next[4] = { x > 0          ? i - 1     : -1,
                           x < width - 1  ? i + 1     : -1,
                           y > 0          ? i - width : -1,
                           y < height - 1 ? i + width : -1 };

          for (gint j : next)
            {
              if (j < 0)
                edge = TRUE;
              else if (! visited[j] && inside[j] == value)
                {
                  visited[j] = 1;
                  area.push_back (j);
                }
            }
        }

      gboolean keep;

      if (value)
        {
          keep = area.size () * 20 >= total;

          for (gint seed : seeds)
            keep = keep || std::find (area.begin (), area.end (), seed) != area.end ();
        }
      else
        {
          keep = edge || area.size () * 500 > total;
        }

      if (! keep)
        for (gint i : area)
          inside[i] = ! value;
    }
}

/*  Returns which pixels are in the object, positive ones are, for the part of
 *  the low resolution mask that has the image. Empty if there is no object.
 */
static FloatVector
predict_mask (Network             &network,
              const Input         &input,
              const GeglRectangle *extent,
              const GeglRectangle *bounds,
              const gdouble       *points,
              gint                 n_points,
              gboolean             whole_object)
{
  static const char *input_names[]  = { "embedding", "points", "labels" };
  static const char *output_names[] = { "masks", "scores" };

  const gdouble     scale  = input.scale * MASK_SIZE / INPUT_SIZE;
  const gint        width  = input.mask_width;
  const gint        height = input.mask_height;
  FloatVector       coords;
  FloatVector       labels;
  std::vector<gint> seeds;

  auto add = [&] (gdouble x, gdouble y, gint label)
    {
      coords.push_back ((x - extent->x) * input.scale);
      coords.push_back ((y - extent->y) * input.scale);
      labels.push_back (label);
    };

  if (bounds)
    {
      add (bounds->x, bounds->y, LABEL_TOP_LEFT);
      add (bounds->x + bounds->width, bounds->y + bounds->height,
           LABEL_BOTTOM_RIGHT);
    }

  for (gint i = 0; i < n_points; i++)
    {
      gdouble x  = points[2 * i];
      gdouble y  = points[2 * i + 1];
      gint    mx = floor ((x - extent->x) * scale);
      gint    my = floor ((y - extent->y) * scale);

      if (mx >= 0 && mx < width && my >= 0 && my < height)
        seeds.push_back (my * width + mx);
    }

  if (! bounds && seeds.empty ())
    return FloatVector ();

  /*  a few points along the stroke say more than all of them  */
  if (n_points > 0)
    {
      gdouble length = 0.0;
      gint    n_used;
      gint    p      = 0;
      gdouble at     = 0.0;

      auto step = [&] (gint i)
        {
          return hypot (points[2 * i + 2] - points[2 * i],
                        points[2 * i + 3] - points[2 * i + 1]);
        };

      for (gint i = 0; i < n_points - 1; i++)
        length += step (i);

      n_used = CLAMP ((gint) (length * input.scale / SPACING), 1, MAX_POINTS);

      /*  in the middle of parts of the same length  */
      for (gint i = 0; i < n_used; i++)
        {
          gdouble goal = length * (i + 0.5) / n_used;

          while (p < n_points - 1 && at + step (p) / 2.0 < goal)
            at += step (p++);

          add (points[2 * p], points[2 * p + 1], LABEL_OBJECT);
        }
    }

  /*  the network was trained to get this when there is no rectangle  */
  if (! bounds)
    {
      coords.insert (coords.end (), 2, 0.0f);
      labels.push_back (LABEL_NOTHING);
    }

  std::vector<Ort::Value> inputs;
  const int64_t           n = labels.size ();

  inputs.push_back (wrap (network.embedding, { 1, 256, 64, 64 }));
  inputs.push_back (wrap (coords, { 1, n, 2 }));
  inputs.push_back (wrap (labels, { 1, n }));

  auto output = network.decoder.Run (Ort::RunOptions { nullptr },
                                     input_names, inputs.data (), 3,
                                     output_names, 2);

  const gfloat *masks  = output[0].GetTensorData<float> ();
  const gfloat *scores = output[1].GetTensorData<float> ();
  gint          best   = -1;

  if (bounds)
    {
      best = 0;
    }
  else
    {
      gsize  best_area = G_MAXSIZE;
      gfloat min_score = *std::max_element (scores, scores + N_MASKS);

      min_score = MAX (MIN_SCORE, min_score - SCORE_RANGE);

      /*  A point on a sleeve may mean the sleeve, the jacket or the man: there
       *  is a mask for each. Take the best one for a whole object, but the
       *  smallest good one which has all that the user painted on otherwise.
       */
      for (gint m = 0; m < N_MASKS; m++)
        {
          const gfloat *mask = masks + (gsize) m * MASK_SIZE * MASK_SIZE;
          gsize         hits = 0;
          gsize         area = 0;

          for (gint seed : seeds)
            if (mask[(seed / width) * MASK_SIZE + seed % width] > 0.0f)
              hits++;

          if (hits * 10 < seeds.size () * 9)
            continue;

          for (gint y = 0; y < height; y++)
            for (gint x = 0; x < width; x++)
              area += (mask[y * MASK_SIZE + x] > 0.0f);

          if (whole_object)
            {
              if (m > 0 && (best < 0 || scores[m] > scores[best]))
                best = m;
            }
          else if (scores[m] >= min_score && area < best_area)
            {
              best      = m;
              best_area = area;
            }
        }
    }

  if (best < 0)
    {
      /*  The stroke goes over several objects: take all of them  */
      if (n_points > 1)
        {
          const gint  half   = n_points / 2;
          FloatVector first  = predict_mask (network, input, extent, NULL,
                                             points, half, whole_object);
          FloatVector second = predict_mask (network, input, extent, NULL,
                                             points + 2 * half, n_points - half,
                                             whole_object);

          if (first.empty ())
            return second;

          for (gsize i = 0; i < second.size (); i++)
            first[i] = MAX (first[i], second[i]);

          return first;
        }

      return FloatVector ();
    }

  const gfloat        *mask = masks + (gsize) best * MASK_SIZE * MASK_SIZE;
  std::vector<guint8>  inside ((gsize) width * height);
  FloatVector          logits (inside.size ());

  for (gint y = 0; y < height; y++)
    for (gint x = 0; x < width; x++)
      {
        logits[y * width + x] = mask[y * MASK_SIZE + x];
        inside[y * width + x] = mask[y * MASK_SIZE + x] > 0.0f;
      }

  clean_mask (inside, width, height, seeds);

  if (std::count (inside.begin (), inside.end (), 1) == 0)
    return FloatVector ();

  for (gsize i = 0; i < logits.size (); i++)
    if (inside[i] != (logits[i] > 0.0f))
      logits[i] = inside[i] ? 1.0f : -1.0f;

  return logits;
}

/*  Brings the mask to the size of the image, and its outline to the edges  */
static GeglBuffer *
render_mask (GeglBuffer        *colors,
             const Input       &input,
             const FloatVector &logits,
             gboolean           smooth_edges)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (colors);
  const gdouble        scale  = input.scale * MASK_SIZE / INPUT_SIZE;
  const gint           width  = input.mask_width;
  const gint           height = input.mask_height;

  GeglBuffer  *rough = gegl_buffer_new (extent, babl_format ("Y float"));
  GeglBuffer  *result;
  FloatVector  row (extent->width);

  for (gint y = 0; y < extent->height; y++)
    {
      gdouble sy = CLAMP ((y + 0.5) * scale - 0.5, 0.0, height - 1.0);
      gint    y0 = sy;
      gint    y1 = MIN (y0 + 1, height - 1);
      gfloat  fy = sy - y0;

      for (gint x = 0; x < extent->width; x++)
        {
          gdouble sx = CLAMP ((x + 0.5) * scale - 0.5, 0.0, width - 1.0);
          gint    x0 = sx;
          gint    x1 = MIN (x0 + 1, width - 1);
          gfloat  fx = sx - x0;
          gfloat  value;

          value = ((1 - fy) * ((1 - fx) * logits[y0 * width + x0] +
                               fx       * logits[y0 * width + x1]) +
                   fy       * ((1 - fx) * logits[y1 * width + x0] +
                               fx       * logits[y1 * width + x1]));

          row[x] = value > 0.0f ? 1.0f : 0.0f;
        }

      gegl_buffer_set (rough,
                       GEGL_RECTANGLE (extent->x, extent->y + y,
                                       extent->width, 1),
                       0, babl_format ("Y float"), row.data (),
                       GEGL_AUTO_ROWSTRIDE);
    }

  /*  half a pixel of the mask is how wrong its outline usually is  */
  result = gimp_segmentation_snap_to_edges (colors, rough,
                                            CLAMP (ROUND (0.5 / scale), 2, 16),
                                            smooth_edges);
  g_object_unref (rough);

  return result;
}

/*  Only one thread at a time may use the network and its embedding  */
G_LOCK_DEFINE_STATIC (network);

#endif /* HAVE_ONNXRUNTIME */


/*  public functions  */

/**
 * gimp_object_finder_is_available:
 *
 * Returns: whether the network runs on this computer. The first call loads it.
 **/
gboolean
gimp_object_finder_is_available (void)
{
  gboolean available = FALSE;

#ifdef HAVE_ONNXRUNTIME
  G_LOCK (network);
  available = (get_network () != NULL);
  G_UNLOCK (network);
#endif

  return available;
}

/**
 * gimp_object_finder_reduce:
 * @colors: the image
 *
 * Copies @colors to at most %GIMP_OBJECT_FINDER_SIZE pixels in each direction.
 * That is all that the network looks at. Nothing changes the copy later, so
 * other threads can use it.
 *
 * Returns: (transfer full): the copy, which starts at 0, 0.
 **/
GeglBuffer *
gimp_object_finder_reduce (GeglBuffer *colors)
{
  const Babl          *format;
  const GeglRectangle *extent;
  GeglRectangle        roi;
  gdouble              scale;
  gfloat              *pixels;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);

  format = babl_format_with_space ("R'G'B'A float", babl_space ("sRGB"));
  extent = gegl_buffer_get_extent (colors);
  scale  = MIN (1.0, (gdouble) GIMP_OBJECT_FINDER_SIZE /
                     MAX (1, MAX (extent->width, extent->height)));

  roi.x      = floor (extent->x * scale);
  roi.y      = floor (extent->y * scale);
  roi.width  = MAX (1, ROUND (extent->width  * scale));
  roi.height = MAX (1, ROUND (extent->height * scale));

  pixels = g_new (gfloat, (gsize) roi.width * roi.height * 4);

  gegl_buffer_get (colors, &roi, scale, format,
                   pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  return gegl_buffer_linear_new_from_data (pixels, format,
                                           GEGL_RECTANGLE (0, 0,
                                                           roi.width,
                                                           roi.height),
                                           GEGL_AUTO_ROWSTRIDE,
                                           g_free, pixels);
}

/**
 * gimp_object_finder_prepare:
 * @reduced: what gimp_object_finder_reduce() returned
 *
 * Does the slow part of gimp_object_finder_find(), which is the same for all
 * objects in an image. Can be called from any thread.
 *
 * Returns: whether objects can be found.
 **/
gboolean
gimp_object_finder_prepare (GeglBuffer *reduced)
{
  gboolean success = FALSE;

  g_return_val_if_fail (GEGL_IS_BUFFER (reduced), FALSE);

#ifdef HAVE_ONNXRUNTIME
  G_LOCK (network);

  Network *network = get_network ();

  if (network)
    {
      try
        {
          Input input;

          read_input (reduced, input);
          encode (*network, input);

          success = TRUE;
        }
      catch (const std::exception &e)
        {
          g_printerr ("Object selection: %s\n", e.what ());
        }
    }

  G_UNLOCK (network);
#endif

  return success;
}

/**
 * gimp_object_finder_find:
 * @colors:       the image
 * @reduced:        (nullable): what gimp_object_finder_reduce() returned for the
 *                same image, to not do it again
 * @bounds:       (nullable): a rectangle around the object
 * @points:       (nullable): x and y of points on the object
 * @n_points:     the number of points
 * @whole_object: whether to prefer whole objects to the part of them which has
 *                the points
 * @smooth_edges: whether to compute the coverage of the pixels on the outline
 *
 * Finds the object that the user points at. All coordinates are the ones of
 * @colors. Can be called from any thread, with a buffer that no other one
 * writes to.
 *
 * Returns: (transfer full) (nullable): the mask of the object, with the extent
 *          of @colors, or %NULL if nothing can be said about it.
 **/
GeglBuffer *
gimp_object_finder_find (GeglBuffer          *colors,
                         GeglBuffer          *reduced,
                         const GeglRectangle *bounds,
                         const gdouble       *points,
                         gint                 n_points,
                         gboolean             whole_object,
                         gboolean             smooth_edges)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (reduced == NULL || GEGL_IS_BUFFER (reduced), NULL);
  g_return_val_if_fail (bounds != NULL || n_points > 0, NULL);
  g_return_val_if_fail (points != NULL || n_points == 0, NULL);

#ifdef HAVE_ONNXRUNTIME
  const GeglRectangle *extent = gegl_buffer_get_extent (colors);
  Input                input;
  FloatVector          mask;

  if (gegl_rectangle_is_empty (extent))
    return NULL;

  if (reduced)
    g_object_ref (reduced);
  else
    reduced = gimp_object_finder_reduce (colors);

  G_LOCK (network);

  Network *network = get_network ();

  if (network)
    {
      try
        {
          read_input (reduced, input);
          encode (*network, input);

          /*  the coordinates are not the ones of the copy  */
          input.scale = (gdouble) INPUT_SIZE / MAX (extent->width,
                                                    extent->height);

          mask = predict_mask (*network, input, extent,
                               bounds, points, n_points, whole_object);
        }
      catch (const std::exception &e)
        {
          g_printerr ("Object selection: %s\n", e.what ());
          mask.clear ();
        }
    }

  G_UNLOCK (network);

  g_object_unref (reduced);

  if (! mask.empty ())
    return render_mask (colors, input, mask, smooth_edges);
#endif

  return NULL;
}
