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
 *          gimp_object_finder_find(), gimp_object_finder_find_between()
 * used_by: app/tools/gimppaintselecttool.c → gimp_paint_select_tool_select
 * related: app/core/gimpsegmentation.cc — moves the outline to the exact edges
 *          app/core/gimponnx.cc — loads ONNX Runtime
 * rules:   names of inputs and outputs are set by tools/export-object-model.py
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | object-selection | created
 *          claude-opus-5-6 | anthropic | 2026-12-23 | smarter-selection | SAM 2.1,
 *          a second look from close by, blocks of bad photos are smoothed
 * message: the encoder takes two seconds or so, once per image and once more for
 *          the look from close by. The decoder takes less than 0.1 s, but is
 *          asked several times
 */

/*  The network is SAM 2.1, in its small size:
 *
 *    N. Ravi et al., "SAM 2: Segment Anything in Images and Videos", 2024.
 *
 *  Colors alone do not tell that a face, a white shirt and a dark suit are one
 *  object, or that a dark suit in front of dark furniture is not. The network
 *  does, but its masks are only 256 pixels wide. So it says what the object
 *  is, and gimp_segmentation_snap_to_edges() says where exactly it ends.
 *
 *  Three things make it reliable for small details and for bad photos:
 *
 *  - It looks twice. What is small in the image is found roughly at first, and
 *    then once more in the part of the image around it, enlarged.
 *  - The squares of pixelated and of strongly compressed photos are edges to
 *    the network, so they are smoothed away before. See find_grid().
 *  - For one click it has three answers, such as sleeve, jacket and man, and it
 *    is bad at telling which one is best. A real object is found again when the
 *    network is given the rectangle around it. See rate_answer().
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

#include <gegl.h>
#include <gio/gio.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#ifdef HAVE_ONNXRUNTIME
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
#endif

extern "C"
{

#include "core-types.h"

#include "gimpasync.h"
#include "gimpcancelable.h"

}

#include "gimpobjectfinder.h"
#include "gimponnx.h"
#include "gimpsegmentation.h"


#define GRID_WINDOW 1024  /* the part of the image which is searched    */
#define GRID_MAX    40    /* the largest squares                        */

#define ROUNDING    1.05f /* of 255. A clear sky changes in steps of one, they
                           * are not the squares of a bad photo           */
#define GRID_KEY    "gimp-object-finder-grid"
#define SEEN_KEY    "gimp-object-finder-seen"


static gfloat * read_area (GeglBuffer          *colors,
                           const GeglRectangle *area,
                           gdouble              grid,
                           GeglRectangle       *roi);


#ifdef HAVE_ONNXRUNTIME

#define INPUT_SIZE  GIMP_OBJECT_FINDER_SIZE
#define MASK_SIZE   256   /* and gives masks of this size               */
#define MASK_PIXELS (MASK_SIZE * MASK_SIZE)
#define N_MASKS     3
#define MAX_POINTS  8
#define SPACING     64    /* closer points are taken for tiny details   */
#define MIN_SCORE   0.3f  /* how sure the network has to be about a part */
#define SCORE_RANGE 0.07f /* compared to what it is most sure about     */

#define SKETCH_SIZE 128   /* what is compared to know an image again      */
#define SKETCH_SAME 0.006f /* of its range. An image which is made of layers
                            * is not exactly the same as the only layer in it */
#define MAX_WHOLE   4     /* so many images are remembered, 17 MB each     */
#define MAX_CLOSE   3
#define MAX_FOUND   8

#define ZOOM_MARGIN 2.0   /* the second look, compared to the object    */
#define ZOOM_MIN    96.0  /* in pixels of the image                     */
#define ZOOM_AREA   0.6   /* larger parts of the image are not worth it */

typedef std::vector<gfloat> FloatVector;

/*  Other files have types with the same names, the linker must not mix them  */
namespace
{

/*  a part of the image, scaled to the input of the network  */
struct View
{
  GeglRectangle area;
  gdouble       scale_x;   /* from pixels of the image to its input */
  gdouble       scale_y;
  FloatVector   pixels;
};

/*  a question, and what was found  */
struct Found
{
  std::vector<gdouble> points;
  GimpObjectExtent     wanted;
  FloatVector          mask;
};

/*  what the network has seen in a view. Only @found changes later  */
struct Embedding
{
  FloatVector        sketch;      /* what the view looked like, to compare it */
  FloatVector        levels[3];

  std::mutex         lock;
  std::deque<Found>  found;       /* pointing at a thing asks the same as the
                                   * click which follows                      */
};

typedef std::shared_ptr<Embedding> Seen;

struct Network
{
  Ort::Env          env;
  Ort::Session      encoder { nullptr };
  Ort::Session      decoder { nullptr };

  std::mutex        looking;      /* one at a time, it uses all processors    */
  std::mutex        lock;         /* for what is below                        */
  std::deque<Seen>  whole;        /* the newest one is first                  */
  std::deque<Seen>  close;
};

struct Answer
{
  FloatVector masks;            /* positive values are in the object */
  gfloat      scores[N_MASKS];

  const gfloat * mask (gint m) const { return &masks[(gsize) m * MASK_PIXELS]; }
};

/*  the input of the decoder, in its coordinates  */
struct Prompt
{
  FloatVector       points;
  FloatVector       bounds;     /* x1, y1, x2, y2, or empty */
  std::vector<gint> seeds;      /* pixels of the mask which the user pointed at */
  gint             n_away = 0;   /*  so many of the last points are not on it  */
};

}


static Ort::Session
load_model (Ort::Env    &env,
            const gchar *name)
{
  Ort::SessionOptions  options;
  gchar               *path  = g_build_filename (gimp_data_directory (),
                                                 "models", name, nullptr);
  gchar               *data  = NULL;
  gsize                size  = 0;
  GError              *error = NULL;

  /*  give the memory back, objects are not searched all the time  */
  options.DisableCpuMemArena ();
  /*  leave the processor to the rest of GIMPCraft between two steps  */
  options.AddConfigEntry ("session.intra_op.allow_spinning", "0");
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
  static Network    *network = NULL;
  static gboolean    tried   = FALSE;
  static std::mutex  lock;

  std::lock_guard<std::mutex> guard (lock);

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

/*  Scales the pixels of @roi, which show @area, to the input of the network  */
static void
fill_view (const gfloat        *source,
           const GeglRectangle *roi,
           const GeglRectangle *area,
           View                &view)
{
  static const gfloat mean[3]      = { 123.675f, 116.28f, 103.53f };
  static const gfloat deviation[3] = { 58.395f, 57.12f, 57.375f };

  view.area    = *area;
  view.scale_x = (gdouble) INPUT_SIZE / area->width;
  view.scale_y = (gdouble) INPUT_SIZE / area->height;

  view.pixels.resize ((gsize) 3 * INPUT_SIZE * INPUT_SIZE);

  /*  the network was trained with images which are stretched to a square  */
  for (gint y = 0; y < INPUT_SIZE; y++)
    for (gint x = 0; x < INPUT_SIZE; x++)
      {
        gdouble sx = CLAMP ((x + 0.5) * roi->width  / INPUT_SIZE - 0.5,
                            0.0, roi->width  - 1.0);
        gdouble sy = CLAMP ((y + 0.5) * roi->height / INPUT_SIZE - 0.5,
                            0.0, roi->height - 1.0);
        gint    x0 = sx;
        gint    y0 = sy;
        gint    x1 = MIN (x0 + 1, roi->width  - 1);
        gint    y1 = MIN (y0 + 1, roi->height - 1);
        gfloat  fx = sx - x0;
        gfloat  fy = sy - y0;

        const gfloat *p[4] = { &source[4 * ((gsize) y0 * roi->width + x0)],
                               &source[4 * ((gsize) y0 * roi->width + x1)],
                               &source[4 * ((gsize) y1 * roi->width + x0)],
                               &source[4 * ((gsize) y1 * roi->width + x1)] };
        const gfloat  w[4] = { (1 - fx) * (1 - fy), fx * (1 - fy),
                               (1 - fx) * fy,       fx * fy };

        for (gint c = 0; c < 3; c++)
          {
            gfloat value = 0.0f;

            /*  transparent pixels look like a gray background  */
            for (gint i = 0; i < 4; i++)
              value += w[i] * (0.5f + (CLAMP (p[i][c], 0.0f, 1.0f) - 0.5f) *
                                      CLAMP (p[i][3], 0.0f, 1.0f));

            view.pixels[((gsize) c * INPUT_SIZE + y) * INPUT_SIZE + x] =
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

/*  the averages of small squares  */
static FloatVector
get_sketch (const View &view)
{
  const gint  square = INPUT_SIZE / SKETCH_SIZE;
  FloatVector sketch ((gsize) 3 * SKETCH_SIZE * SKETCH_SIZE, 0.0f);

  for (gint c = 0; c < 3; c++)
    for (gint y = 0; y < INPUT_SIZE; y++)
      {
        const gfloat *in  = &view.pixels[((gsize) c * INPUT_SIZE + y) * INPUT_SIZE];
        gfloat       *out = &sketch[((gsize) c * SKETCH_SIZE + y / square) *
                                    SKETCH_SIZE];

        for (gint x = 0; x < INPUT_SIZE; x++)
          out[x / square] += in[x];
      }

  for (gfloat &value : sketch)
    value /= square * square;

  return sketch;
}

/*  what was seen before in the same image, it becomes the newest one  */
static Seen
remember (Network           &network,
          std::deque<Seen>  &seen,
          const FloatVector &sketch)
{
  /*  the input of the network goes from about -2.1 to 2.6  */
  const gfloat                 same = SKETCH_SAME * 4.7f;
  std::lock_guard<std::mutex>  guard (network.lock);

  for (auto i = seen.begin (); i != seen.end (); i++)
    {
      const FloatVector &other = (*i)->sketch;

      if (std::equal (sketch.begin (), sketch.end (), other.begin (),
                      [same] (gfloat a, gfloat b)
                      {
                        return fabsf (a - b) < same;
                      }))
        {
          Seen found = *i;

          seen.erase (i);
          seen.push_front (found);

          return found;
        }
    }

  return Seen ();
}

/*  The slow part, about two seconds. @options can end it from another thread  */
static Seen
encode (Network          &network,
        View             &view,
        gboolean          close,
        Ort::RunOptions  *options = NULL)
{
  static const char *input_names[]  = { "pixel_values" };
  static const char *output_names[] = { "image_embeddings.0",
                                        "image_embeddings.1",
                                        "image_embeddings.2" };

  std::deque<Seen> &seen   = close ? network.close : network.whole;
  FloatVector       sketch = get_sketch (view);
  Seen              result = remember (network, seen, sketch);

  if (result)
    return result;

  std::lock_guard<std::mutex> guard (network.looking);

  /*  somebody else may have just looked at the same one  */
  result = remember (network, seen, sketch);

  if (result)
    return result;

  Ort::Value image  = wrap (view.pixels, { 1, 3, INPUT_SIZE, INPUT_SIZE });
  const Ort::RunOptions none { nullptr };
  auto       output = network.encoder.Run (options ? *options : none,
                                           input_names, &image, 1,
                                           output_names, 3);

  result = std::make_shared<Embedding> ();
  result->sketch.swap (sketch);

  for (gint i = 0; i < 3; i++)
    {
      const gfloat *data = output[i].GetTensorData<float> ();

      result->levels[i].assign (data, data +
                                output[i].GetTensorTypeAndShapeInfo ().GetElementCount ());
    }

  std::lock_guard<std::mutex> lock (network.lock);

  seen.push_front (result);

  while (seen.size () > (close ? MAX_CLOSE : MAX_WHOLE))
    seen.pop_back ();

  return result;
}

/*  Asks the network what is at @prompt, in what it has seen with encode()  */
static void
decode (Network      &network,
        Embedding    &embedding,
        const Prompt &prompt,
        Answer       &answer)
{
  static const char *input_names[]  = { "input_points", "input_labels",
                                        "input_boxes",
                                        "image_embeddings.0",
                                        "image_embeddings.1",
                                        "image_embeddings.2" };
  static const char *output_names[] = { "iou_scores", "pred_masks" };

  const int64_t            n         = prompt.points.size () / 2;
  const int64_t            n_bounds  = prompt.bounds.size () / 4;
  FloatVector              points    = prompt.points;
  FloatVector              bounds    = prompt.bounds;
  std::vector<int64_t>     labels (n, 1);
  const int64_t            labels_shape[] = { 1, 1, n };
  std::vector<Ort::Value>  inputs;

  /*  there must be an address, even of nothing  */
  points.reserve (1);
  bounds.reserve (1);
  labels.reserve (1);

  for (gint i = 0; i < prompt.n_away; i++)
    labels[n - 1 - i] = 0;

  inputs.push_back (wrap (points, { 1, 1, n, 2 }));
  inputs.push_back (Ort::Value::CreateTensor<int64_t> (
                      Ort::MemoryInfo::CreateCpu (OrtArenaAllocator,
                                                  OrtMemTypeDefault),
                      labels.data (), labels.size (), labels_shape, 3));
  inputs.push_back (wrap (bounds, { 1, n_bounds, 4 }));
  inputs.push_back (wrap (embedding.levels[0], { 1, 32, 256, 256 }));
  inputs.push_back (wrap (embedding.levels[1], { 1, 64, 128, 128 }));
  inputs.push_back (wrap (embedding.levels[2], { 1, 256, 64, 64 }));

  auto output = network.decoder.Run (Ort::RunOptions { nullptr },
                                     input_names, inputs.data (), inputs.size (),
                                     output_names, 2);

  const gfloat *scores = output[0].GetTensorData<float> ();
  const gfloat *masks  = output[1].GetTensorData<float> ();

  if (output[1].GetTensorTypeAndShapeInfo ().GetElementCount () !=
      (gsize) N_MASKS * MASK_PIXELS)
    throw Ort::Exception ("Unexpected masks", ORT_FAIL);

  std::copy (scores, scores + N_MASKS, answer.scores);
  answer.masks.assign (masks, masks + (gsize) N_MASKS * MASK_PIXELS);
}

static gint
most_certain (const Answer &answer)
{
  return (std::max_element (answer.scores, answer.scores + N_MASKS) -
          answer.scores);
}

/*  the area which two masks have in common, compared to the area of both  */
static gfloat
similarity (const gfloat *a,
            const gfloat *b)
{
  gsize both = 0;
  gsize any  = 0;

  for (gint i = 0; i < MASK_PIXELS; i++)
    {
      both += (a[i] > 0.0f && b[i] > 0.0f);
      any  += (a[i] > 0.0f || b[i] > 0.0f);
    }

  return any ? (gfloat) both / any : 0.0f;
}

/*  the pixels x1, y1 to x2, y2 of a mask, or FALSE if there is nothing  */
static gboolean
mask_bounds (const gfloat *mask,
             gint          bounds[4])
{
  bounds[0] = bounds[1] = MASK_SIZE;
  bounds[2] = bounds[3] = 0;

  for (gint y = 0; y < MASK_SIZE; y++)
    for (gint x = 0; x < MASK_SIZE; x++)
      if (mask[y * MASK_SIZE + x] > 0.0f)
        {
          bounds[0] = MIN (bounds[0], x);
          bounds[1] = MIN (bounds[1], y);
          bounds[2] = MAX (bounds[2], x + 1);
          bounds[3] = MAX (bounds[3], y + 1);
        }

  return bounds[2] > 0;
}

/*  Returns how much answer @m looks like a whole object, higher is better. The
 *  weights were fitted to outlines drawn by people, in good and in bad copies
 *  of photos. @mask becomes the answer, made better by the second opinion.
 */
static gfloat
rate_answer (Network      &network,
             Embedding    &look,
             const Prompt &prompt,
             const Answer &answer,
             gint          m,
             gboolean      largest,
             FloatVector  &mask)
{
  /*  A click on a shoe is found to be a shoe otherwise. On people, half of the
   *  wrong answers for heads and feet become right with this.
   */
  static const gfloat size_bias[2][N_MASKS] = { { -1.9f, 0.3f, 1.6f },
                                                { -1.9f, 0.3f, 3.0f } };

  const gfloat *first  = answer.mask (m);
  Prompt        again  = prompt;
  Answer        second;
  gint          bounds[4];
  gsize         area   = 0;
  gsize         inner  = 0;
  gsize         outer  = 0;
  gint          best;

  if (! mask_bounds (first, bounds))
    return - G_MAXFLOAT;

  again.bounds.clear ();
  for (gint i = 0; i < 4; i++)
    again.bounds.push_back (bounds[i] * (gfloat) INPUT_SIZE / MASK_SIZE);

  decode (network, look, again, second);
  best = most_certain (second);

  mask.resize (MASK_PIXELS);

  for (gint i = 0; i < MASK_PIXELS; i++)
    {
      area  += first[i] >  0.0f;
      inner += first[i] >  1.0f;
      outer += first[i] > -1.0f;

      mask[i] = (first[i] + second.mask (best)[i]) / 2.0f;
    }

  return (1.9f  * answer.scores[m]                          +
          4.4f  * inner / MAX (outer, 1)                    +
          4.8f  * similarity (first, second.mask (best))    +
          (largest ? 1.0f : 0.22f) *
          logf ((gfloat) area / MASK_PIXELS + 1e-4f) +
          size_bias[largest ? 1 : 0][m]);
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

/*  Returns which pixels of @view are in the object, positive ones are. Empty if
 *  there is no object. @expected is what was found before, or empty.
 */
static FloatVector
predict_mask (Network             &network,
              Embedding           &look,
              const View          &view,
              const GeglRectangle *bounds,
              const gdouble       *points,
              gint                 n_points,
              GimpObjectExtent     wanted,
              const FloatVector   &expected)
{
  const gdouble  to_mask = (gdouble) MASK_SIZE / INPUT_SIZE;
  Prompt         prompt;
  Answer         answer;
  FloatVector    found;

  if (bounds)
    {
      prompt.bounds.push_back ((bounds->x - view.area.x) * view.scale_x);
      prompt.bounds.push_back ((bounds->y - view.area.y) * view.scale_y);
      prompt.bounds.push_back ((bounds->x + bounds->width  - view.area.x) *
                               view.scale_x);
      prompt.bounds.push_back ((bounds->y + bounds->height - view.area.y) *
                               view.scale_y);
    }

  for (gint i = 0; i < n_points; i++)
    {
      gint mx = floor ((points[2 * i]     - view.area.x) * view.scale_x * to_mask);
      gint my = floor ((points[2 * i + 1] - view.area.y) * view.scale_y * to_mask);

      if (mx >= 0 && mx < MASK_SIZE && my >= 0 && my < MASK_SIZE)
        prompt.seeds.push_back (my * MASK_SIZE + mx);
    }

  if (! bounds && prompt.seeds.empty ())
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
          return hypot ((points[2 * i + 2] - points[2 * i])     * view.scale_x,
                        (points[2 * i + 3] - points[2 * i + 1]) * view.scale_y);
        };

      for (gint i = 0; i < n_points - 1; i++)
        length += step (i);

      n_used = CLAMP ((gint) (length / SPACING), 1, MAX_POINTS);

      /*  in the middle of parts of the same length  */
      for (gint i = 0; i < n_used; i++)
        {
          gdouble goal = length * (i + 0.5) / n_used;

          while (p < n_points - 1 && at + step (p) / 2.0 < goal)
            at += step (p++);

          prompt.points.push_back ((points[2 * p]     - view.area.x) * view.scale_x);
          prompt.points.push_back ((points[2 * p + 1] - view.area.y) * view.scale_y);
        }
    }

  decode (network, look, prompt, answer);

  if (bounds)
    {
      const gfloat *mask = answer.mask (most_certain (answer));

      found.assign (mask, mask + MASK_PIXELS);
    }
  else
    {
      const gint n_seeds   = prompt.seeds.size ();
      gfloat     best      = - G_MAXFLOAT;
      gfloat     min_score = answer.scores[most_certain (answer)];

      min_score = MAX (MIN_SCORE, min_score - SCORE_RANGE);

      /*  A point on a sleeve may mean the sleeve, the jacket or the man: there
       *  is a mask for each. Take the best one for a whole object, but the
       *  smallest good one which has all that the user painted on otherwise.
       */
      for (gint m = 0; m < N_MASKS; m++)
        {
          const gfloat *mask = answer.mask (m);
          FloatVector   better;
          gint          hits = 0;
          gfloat        rating;

          for (gint seed : prompt.seeds)
            hits += (mask[seed] > 0.0f);

          if (hits * 10 < n_seeds * 9)
            continue;

          if (wanted != GIMP_OBJECT_PART)
            {
              rating = rate_answer (network, look, prompt, answer, m,
                                    wanted == GIMP_OBJECT_LARGEST, better);

              if (! expected.empty ())
                rating += 3.0f * similarity (mask, expected.data ());
            }
          else
            {
              better.assign (mask, mask + MASK_PIXELS);

              if (! expected.empty ())
                rating = similarity (mask, expected.data ());
              else if (answer.scores[m] >= min_score)
                rating = - (gfloat) std::count_if (mask, mask + MASK_PIXELS,
                                                   [] (gfloat value)
                                                   {
                                                     return value > 0.0f;
                                                   });
              else
                continue;
            }

          if (rating > best)
            {
              best = rating;
              found.swap (better);
            }
        }

      /*  The stroke goes over several objects: take all of them  */
      if (found.empty () && n_points > 1)
        {
          const gint  half   = n_points / 2;
          FloatVector first  = predict_mask (network, look, view, NULL,
                                             points, half,
                                             wanted, expected);
          FloatVector second = predict_mask (network, look, view, NULL,
                                             points + 2 * half, n_points - half,
                                             wanted, expected);

          if (first.empty ())
            return second;

          for (gsize i = 0; i < second.size (); i++)
            first[i] = MAX (first[i], second[i]);

          return first;
        }
    }

  if (found.empty ())
    return found;

  std::vector<guint8> inside (MASK_PIXELS);

  for (gint i = 0; i < MASK_PIXELS; i++)
    inside[i] = found[i] > 0.0f;

  clean_mask (inside, MASK_SIZE, MASK_SIZE, prompt.seeds);

  if (std::count (inside.begin (), inside.end (), 1) == 0)
    return FloatVector ();

  for (gint i = 0; i < MASK_PIXELS; i++)
    if (inside[i] != (found[i] > 0.0f))
      found[i] = inside[i] ? 1.0f : -1.0f;

  return found;
}

/*  Interpolates the mask of @view at a pixel of the image  */
static inline gfloat
sample_mask (const View        &view,
             const FloatVector &mask,
             gdouble            x,
             gdouble            y)
{
  gdouble mx = (x - view.area.x) * MASK_SIZE / view.area.width  - 0.5;
  gdouble my = (y - view.area.y) * MASK_SIZE / view.area.height - 0.5;
  gint    x0, y0, x1, y1;
  gfloat  fx, fy;

  mx = CLAMP (mx, 0.0, MASK_SIZE - 1.0);
  my = CLAMP (my, 0.0, MASK_SIZE - 1.0);
  x0 = mx;
  y0 = my;
  x1 = MIN (x0 + 1, MASK_SIZE - 1);
  y1 = MIN (y0 + 1, MASK_SIZE - 1);
  fx = mx - x0;
  fy = my - y0;

  return ((1 - fy) * ((1 - fx) * mask[y0 * MASK_SIZE + x0] +
                      fx       * mask[y0 * MASK_SIZE + x1]) +
          fy       * ((1 - fx) * mask[y1 * MASK_SIZE + x0] +
                      fx       * mask[y1 * MASK_SIZE + x1]));
}

/*  Returns whether to look again at the part of the image around what was found,
 *  and at which one. Not if that is most of the image.
 */
static gboolean
get_close_area (const GeglRectangle *extent,
                gdouble              grid,
                const GeglRectangle *bounds,
                const View          &view,
                const FloatVector   &mask,
                GeglRectangle       &area)
{
  gint    b[4];
  gdouble x1, y1, x2, y2;
  gdouble size;

  if (mask.empty () || ! mask_bounds (mask.data (), b))
    return FALSE;

  /*  the first look has seen all there is  */
  if (MAX (extent->width, extent->height) <= 1.1 * INPUT_SIZE * MAX (grid, 1.0))
    return FALSE;

  x1 = view.area.x + (gdouble) b[0] * view.area.width  / MASK_SIZE;
  y1 = view.area.y + (gdouble) b[1] * view.area.height / MASK_SIZE;
  x2 = view.area.x + (gdouble) b[2] * view.area.width  / MASK_SIZE;
  y2 = view.area.y + (gdouble) b[3] * view.area.height / MASK_SIZE;

  if (bounds)
    {
      x1 = MIN (x1, bounds->x);
      y1 = MIN (y1, bounds->y);
      x2 = MAX (x2, bounds->x + bounds->width);
      y2 = MAX (y2, bounds->y + bounds->height);
    }

  size = MAX (ZOOM_MARGIN * MAX (x2 - x1, y2 - y1), ZOOM_MIN);

  area.width  = MIN (ceil (size), extent->width);
  area.height = MIN (ceil (size), extent->height);
  area.x      = CLAMP (floor ((x1 + x2 - area.width) / 2.0), extent->x,
                       extent->x + extent->width - area.width);
  area.y      = CLAMP (floor ((y1 + y2 - area.height) / 2.0), extent->y,
                       extent->y + extent->height - area.height);

  return ((gdouble) area.width * area.height <=
          ZOOM_AREA * extent->width * extent->height);
}

/*  Replaces @view and @mask if it finds the same thing again from close by  */
static void
look_closer (Network             &network,
             GeglBuffer          *colors,
             gdouble              grid,
             const GeglRectangle *bounds,
             const gdouble       *points,
             gint                 n_points,
             GimpObjectExtent     wanted,
             Ort::RunOptions     *options,
             View                &view,
             FloatVector         &mask)
{
  GeglRectangle  area;
  GeglRectangle  roi;
  View           close;
  FloatVector    expected (MASK_PIXELS);
  FloatVector    found;
  gfloat        *pixels;

  if (! get_close_area (gegl_buffer_get_extent (colors), grid, bounds,
                        view, mask, area))
    return;

  pixels = read_area (colors, &area, grid, &roi);
  fill_view (pixels, &roi, &area, close);
  g_free (pixels);

  Seen seen = encode (network, close, TRUE, options);

  for (gint y = 0; y < MASK_SIZE; y++)
    for (gint x = 0; x < MASK_SIZE; x++)
      expected[y * MASK_SIZE + x] =
        sample_mask (view, mask,
                     area.x + (x + 0.5) * area.width  / MASK_SIZE,
                     area.y + (y + 0.5) * area.height / MASK_SIZE);

  found = predict_mask (network, *seen, close, bounds, points, n_points,
                        wanted, expected);

  /*  Something else is not what the user was shown while pointing at it  */
  if (found.empty () || similarity (found.data (), expected.data ()) < 0.3f)
    return;

  view.area = close.area;
  mask.swap (found);
}

/*  Brings the mask to the size of the image, and its outline to the edges  */
static GeglBuffer *
render_mask (GeglBuffer        *colors,
             const View        &view,
             const FloatVector &mask,
             gboolean           smooth_edges)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (colors);
  const gdouble        size   = MAX (view.area.width, view.area.height);

  GeglBuffer    *rough;
  GeglBuffer    *result;
  GeglRectangle  area = { extent->x, extent->y, 1, 1 };
  FloatVector    pixels;
  gint           b[4];

  /*  only where the object is, most of a large photo is something else  */
  if (mask_bounds (mask.data (), b))
    {
      const gdouble sx = (gdouble) view.area.width  / MASK_SIZE;
      const gdouble sy = (gdouble) view.area.height / MASK_SIZE;

      area.x      = view.area.x + floor ((b[0] - 1) * sx);
      area.y      = view.area.y + floor ((b[1] - 1) * sy);
      area.width  = view.area.x + ceil  ((b[2] + 1) * sx) - area.x;
      area.height = view.area.y + ceil  ((b[3] + 1) * sy) - area.y;

      gegl_rectangle_intersect (&area, &area, &view.area);
    }

  /*  new buffers are empty  */
  rough = gegl_buffer_new (&area, babl_format ("Y float"));
  pixels.resize ((gsize) area.width * area.height);

  gegl_parallel_distribute_range (
    area.height, 65536.0 / area.width,
    [&] (gint offset, gint size)
    {
      for (gint y = offset; y < offset + size; y++)
        for (gint x = 0; x < area.width; x++)
          pixels[(gsize) y * area.width + x] =
            sample_mask (view, mask,
                         area.x + x + 0.5,
                         area.y + y + 0.5) > 0.0f ? 1.0f : 0.0f;
    });

  gegl_buffer_set (rough, &area, 0, babl_format ("Y float"), pixels.data (),
                   GEGL_AUTO_ROWSTRIDE);

  /*  half a pixel of the mask is how wrong its outline usually is  */
  result = gimp_segmentation_snap_to_edges (colors, rough,
                                            CLAMP (ROUND (0.5 * size / MASK_SIZE),
                                                   2, 16),
                                            smooth_edges);
  g_object_unref (rough);

  return result;
}

/*  @reduced is what gimp_object_finder_reduce() returns  */
static void
whole_view (GeglBuffer *reduced,
            View       &view)
{
  const GeglRectangle roi = *gegl_buffer_get_extent (reduced);
  FloatVector         source ((gsize) roi.width * roi.height * 4);

  gegl_buffer_get (reduced, &roi, 1.0,
                   babl_format_with_space ("R'G'B'A float", babl_space ("sRGB")),
                   source.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  fill_view (source.data (), &roi, &roi, view);
}

/*  What the network sees in @reduced. It stays with the copy, because to read it
 *  and to compare it takes longer than to answer a question about it.
 */
static Seen
look_at (Network         &network,
         GeglBuffer      *reduced,
         Ort::RunOptions *options = NULL)
{
  static GMutex  lock;
  Seen          *kept;
  Seen           seen;
  View           view;

  g_mutex_lock (&lock);
  kept = (Seen *) g_object_get_data (G_OBJECT (reduced), SEEN_KEY);
  if (kept)
    seen = *kept;
  g_mutex_unlock (&lock);

  if (seen)
    return seen;

  whole_view (reduced, view);
  seen = encode (network, view, FALSE, options);

  g_mutex_lock (&lock);
  g_object_set_data_full (G_OBJECT (reduced), SEEN_KEY, new Seen (seen),
                          [] (gpointer data) { delete (Seen *) data; });
  g_mutex_unlock (&lock);

  return seen;
}

/*  Like predict_mask() in the whole image. The last answers are remembered  */
static FloatVector
predict_whole (Network             &network,
               Embedding           &seen,
               const View          &view,
               const GeglRectangle *bounds,
               const gdouble       *points,
               gint                 n_points,
               GimpObjectExtent     wanted)
{
  Found question;

  if (! bounds)
    {
      /*  a pointer that does not move is still not at the same fraction of a
       *  pixel, after it was scaled
       */
      for (gint i = 0; i < n_points; i++)
        {
          question.points.push_back (rint ((points[2 * i]     - view.area.x) *
                                           view.scale_x));
          question.points.push_back (rint ((points[2 * i + 1] - view.area.y) *
                                           view.scale_y));
        }

      question.wanted = wanted;

      std::lock_guard<std::mutex> guard (seen.lock);

      for (const Found &found : seen.found)
        if (found.wanted == wanted && found.points == question.points)
          return found.mask;
    }

  question.mask = predict_mask (network, seen, view, bounds, points, n_points,
                                wanted, FloatVector ());

  if (! bounds)
    {
      std::lock_guard<std::mutex> guard (seen.lock);

      seen.found.push_front (question);

      if (seen.found.size () > MAX_FOUND)
        seen.found.pop_back ();
    }

  return question.mask;
}

/*  the coordinates of the image, for what was seen in the small copy  */
static void
set_view (View                &view,
          const GeglRectangle *extent)
{
  view.area    = *extent;
  view.scale_x = (gdouble) INPUT_SIZE / extent->width;
  view.scale_y = (gdouble) INPUT_SIZE / extent->height;
}

static gdouble
get_grid (GeglBuffer *reduced)
{
  const gdouble *grid = (const gdouble *) g_object_get_data (G_OBJECT (reduced),
                                                             GRID_KEY);

  return grid ? *grid : 0.0;
}

/*  @options: to stop it. @closer: whether to look twice at small things, and
 *  afterwards whether that would find a better outline.
 */
static GeglBuffer *
find_object (GeglBuffer          *colors,
             GeglBuffer          *reduced,
             const GeglRectangle *bounds,
             const gdouble       *points,
             gint                 n_points,
             GimpObjectExtent     wanted,
             gboolean             smooth_edges,
             Ort::RunOptions     *options,
             gboolean            *closer)
{
  const GeglRectangle *extent  = gegl_buffer_get_extent (colors);
  Network             *network = get_network ();
  GeglRectangle        area;
  View                 view;
  FloatVector          mask;

  if (! network || gegl_rectangle_is_empty (extent))
    {
      *closer = FALSE;
      return NULL;
    }

  if (reduced)
    g_object_ref (reduced);
  else
    reduced = gimp_object_finder_reduce (colors);

  try
    {
      Seen seen = look_at (*network, reduced, options);

      set_view (view, extent);

      mask = predict_whole (*network, *seen, view,
                            bounds, points, n_points, wanted);

      if (*closer)
        {
          look_closer (*network, colors, get_grid (reduced),
                       bounds, points, n_points, wanted, options, view, mask);
          *closer = FALSE;
        }
      else
        *closer = get_close_area (extent, get_grid (reduced), bounds,
                                  view, mask, area);
    }
  catch (const std::exception &e)
    {
      *closer = FALSE;

      /*  stopping it is an error as well  */
      if (! options)
        g_printerr ("Object selection: %s\n", e.what ());
      mask.clear ();
    }

  g_object_unref (reduced);

  return mask.empty () ? NULL : render_mask (colors, view, mask, smooth_edges);
}

static void
stop_looking (GimpCancelable                   *cancelable,
              std::shared_ptr<Ort::RunOptions> *options)
{
  try
    {
      (*options)->SetTerminate ();
    }
  catch (const std::exception &e)
    {
      g_printerr ("Object selection: %s\n", e.what ());
    }
}

#endif /* HAVE_ONNXRUNTIME */


/*  Blurs with a box of any width, there and back in both directions  */
static void
smooth (gfloat  *pixels,
        gint     width,
        gint     height,
        gdouble  size)
{
  std::vector<gfloat> line (4 * (gsize) MAX (width, height));
  gint        reach;
  gfloat      edge;
  gfloat      norm;

  if (size <= 1.0)
    return;

  reach = (gint) ceil ((size - 1.0) / 2.0);
  edge  = (size - 1.0) / 2.0 - (reach - 1);
  norm  = 1.0 / size;

  for (gint pass = 0; pass < 2; pass++)
    {
      const gint  n      = pass ? height : width;
      const gint  lines  = pass ? width  : height;
      const gsize step   = 4 * (gsize) (pass ? width : 1);
      const gsize stride = 4 * (gsize) (pass ? 1 : width);

      for (gint l = 0; l < lines; l++)
        {
          gfloat *start = pixels + l * stride;

          for (gint i = 0; i < n; i++)
            for (gint c = 0; c < 4; c++)
              {
                gfloat sum = 0.0f;

                for (gint k = -reach; k <= reach; k++)
                  sum += start[CLAMP (i + k, 0, n - 1) * step + c] *
                         (ABS (k) == reach ? edge : 1.0f);

                line[4 * i + c] = sum * norm;
              }

          for (gint i = 0; i < n; i++)
            memcpy (start + i * step, &line[4 * i], 4 * sizeof (gfloat));
        }
    }
}

/*  Reads @area with at most GIMP_OBJECT_FINDER_SIZE pixels in each direction. @grid is what
 *  find_grid() returned.
 */
static gfloat *
read_area (GeglBuffer          *colors,
           const GeglRectangle *area,
           gdouble              grid,
           GeglRectangle       *roi)
{
  const Babl *format = babl_format_with_space ("R'G'B'A float",
                                               babl_space ("sRGB"));
  gdouble     scale;
  gfloat     *pixels;

  scale = MIN (1.0, (gdouble) GIMP_OBJECT_FINDER_SIZE / MAX (1, MAX (area->width,
                                                        area->height)));

  roi->x      = floor (area->x * scale);
  roi->y      = floor (area->y * scale);
  roi->width  = MAX (1, ROUND (area->width  * scale));
  roi->height = MAX (1, ROUND (area->height * scale));

  pixels = g_new (gfloat, (gsize) roi->width * roi->height * 4);

  gegl_buffer_get (colors, roi, scale, format,
                   pixels, GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  smooth (pixels, roi->width, roi->height, grid * scale);

  return pixels;
}

/*  Returns the size of the squares if there are columns (or rows) where nothing
 *  changes, at regular distances, or 0.0. @steps is how much each column differs
 *  from the next one.
 */
static gdouble
find_squares (const std::vector<gfloat> &steps)
{
  const gint n       = steps.size ();
  gint       last    = -1;
  gint       first   = -1;
  gint       n_gaps  = 0;
  gint       regular = 0;
  gdouble    size;

  auto is_step = [&] (gint i)
    {
      gfloat around = 0.0f;
      gint   from   = MAX (0, i - 8);
      gint   to     = MIN (n - 1, i + 8);

      for (gint k = from; k <= to; k++)
        around = MAX (around, steps[k]);

      return steps[i] > 0.25f * around;
    };

  for (gint i = 0; i < n; i++)
    if (is_step (i))
      {
        if (first < 0)
          first = i;
        else
          n_gaps++;

        last = i;
      }

  if (n_gaps < 8)
    return 0.0;

  size = (gdouble) (last - first) / n_gaps;

  if (size < 1.4)
    return 0.0;

  /*  Lines of a drawing are not at the same distances. The size does not need
   *  to be a whole number: 2.5 gives distances of 2 and 3.
   */
  last = first;
  for (gint i = first + 1; i < n; i++)
    if (is_step (i))
      {
        regular += fabs (i - last - size) <= 1.0;
        last     = i;
      }

  return regular >= 0.9 * n_gaps ? size : 0.0;
}

/*  Pixelated photos have squares of one color, and strongly compressed ones have
 *  steps between squares of 8 pixels, or of a multiple of it after they were
 *  enlarged. Both have more steps in every n-th column and row than between them.
 *
 *  Returns the size of the box to smooth with so that they are gone, in pixels of
 *  the image, or 0.0 if the photo has none.
 */
static gdouble
find_grid (GeglBuffer *colors)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (colors);
  GeglRectangle        roi;
  std::vector<gfloat>  pixels;
  std::vector<gfloat>  steps[2];
  gfloat               strength[GRID_MAX + 1] = { 0.0f, };
  gfloat               inside[GRID_MAX + 1]   = { 0.0f, };
  gdouble              squares[2];
  gdouble              all    = 0.0;
  gdouble              clear  = 0.0;
  gfloat               most   = 0.0f;
  gint                 period = 0;

  roi.width  = MIN (extent->width,  GRID_WINDOW);
  roi.height = MIN (extent->height, GRID_WINDOW);
  roi.x      = extent->x + (extent->width  - roi.width)  / 2;
  roi.y      = extent->y + (extent->height - roi.height) / 2;

  if (roi.width < 32 || roi.height < 32)
    return 0.0;

  pixels.resize ((gsize) roi.width * roi.height);
  gegl_buffer_get (colors, &roi, 1.0, babl_format ("Y' float"),
                   pixels.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  steps[0].assign (roi.width  - 1, 0.0f);
  steps[1].assign (roi.height - 1, 0.0f);

  for (gint y = 0; y < roi.height; y++)
    for (gint x = 0; x < roi.width; x++)
      {
        const gfloat *p = &pixels[(gsize) y * roi.width + x];

        if (x < roi.width - 1)
          {
            gfloat step = fabsf (p[1] - p[0]) * 255.0f;

            all += step;
            if (step > ROUNDING)
              {
                clear       += step;
                steps[0][x] += step / roi.height;
              }
          }
        if (y < roi.height - 1)
          {
            gfloat step = fabsf (p[roi.width] - p[0]) * 255.0f;

            all += step;
            if (step > ROUNDING)
              {
                clear       += step;
                steps[1][y] += step / roi.width;
              }
          }
      }

  if (clear < all / 2.0)
    return 0.0;

  squares[0] = find_squares (steps[0]);
  squares[1] = find_squares (steps[1]);

  if (MIN (squares[0], squares[1]) > 0.0 &&
      MAX (squares[0], squares[1]) < 1.3 * MIN (squares[0], squares[1]))
    return (squares[0] + squares[1]) / 2.0;

  for (gint p = 2; p <= GRID_MAX; p++)
    {
      gfloat weakest = G_MAXFLOAT;

      for (gint direction = 0; direction < 2; direction++)
        {
          const std::vector<gfloat> &s = steps[direction];
          const gint                 n = s.size ();
          std::vector<gfloat>        phase (p, 0.0f);
          std::vector<gint>          lines (p, 0);
          gint                       best    = 0;
          gfloat                     highest = 0.0f;
          gfloat                     total   = 0.0f;
          gfloat                     others;

          if (n < 12 * p)
            {
              weakest = 0.0f;
              break;
            }

          /*  compared to what is around, or some busy corner decides  */
          for (gint i = 0; i < n; i++)
            {
              gfloat around = 0.0f;
              gint   from   = MAX (0, i - p);
              gint   to     = MIN (n - 1, i + p);

              for (gint k = from; k <= to; k++)
                around += s[k];

              around = around / (to - from + 1);

              phase[i % p] += (s[i] + 0.02f) / (around + 0.02f) /
                              ((n - 1 - i % p) / p + 1);

              if (s[i] > around)
                lines[i % p]++;
            }

          for (gint k = 0; k < p; k++)
            {
              total += phase[k];

              if (phase[k] > highest)
                {
                  highest = phase[k];
                  best    = k;
                }
            }

          /*  A grid is everywhere. The two sides of one thing in front of a
           *  plain wall are not a grid.
           */
          if (lines[best] < 0.4 * n / p)
            {
              weakest = 0.0f;
              break;
            }

          others = (total - highest) / (p - 1);

          if (highest / MAX (others, 0.01f) < weakest)
            {
              weakest   = highest / MAX (others, 0.01f);
              inside[p] = others / highest;
            }
        }

      strength[p] = weakest;

      if (weakest > most)
        {
          most   = weakest;
          period = p;
        }
    }

  if (most < 1.2f)
    return 0.0;

  /*  its multiples look like a grid as well  */
  for (gint p = 2; p < period; p++)
    if (period % p == 0 &&
        strength[p] - 1.0f >= (period % 8 ? 0.35f : 0.7f) * (most - 1.0f))
      period = p;

  /*  Squares which were compressed afterwards. A box of their size makes the
   *  same of them as enlarging the small photo smoothly.
   */
  if (inside[period] < (period % 8 ? 0.6f : 0.2f))
    return period;

  if (period % 8 == 0)
    return 1.0 + 0.3 * period * MIN (1.0, (most - 1.0) / 0.8) / 2.0;

  return 0.0;
}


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
  available = (get_network () != NULL);
#endif

  return available;
}

/**
 * gimp_object_finder_reduce:
 * @colors: the image
 *
 * Copies @colors to at most %GIMP_OBJECT_FINDER_SIZE pixels in each direction.
 * That is what the network looks at first. The squares of pixelated and strongly
 * compressed photos are smoothed. Nothing changes the copy later, so other
 * threads can use it.
 *
 * Returns: (transfer full): the copy, which starts at 0, 0.
 **/
GeglBuffer *
gimp_object_finder_reduce (GeglBuffer *colors)
{
  GeglBuffer    *reduced;
  GeglRectangle  roi;
  gdouble       *grid;
  gfloat        *pixels;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);

  grid   = g_new (gdouble, 1);
  *grid  = find_grid (colors);
  pixels = read_area (colors, gegl_buffer_get_extent (colors), *grid, &roi);

  reduced =
    gegl_buffer_linear_new_from_data (pixels,
                                      babl_format_with_space ("R'G'B'A float",
                                                              babl_space ("sRGB")),
                                      GEGL_RECTANGLE (0, 0,
                                                      roi.width, roi.height),
                                      GEGL_AUTO_ROWSTRIDE,
                                      g_free, pixels);

  g_object_set_data_full (G_OBJECT (reduced), GRID_KEY, grid, g_free);

  return reduced;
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
  Network *network = get_network ();

  if (network)
    {
      try
        {
          look_at (*network, reduced);

          success = TRUE;
        }
      catch (const std::exception &e)
        {
          g_printerr ("Object selection: %s\n", e.what ());
        }
    }
#endif

  return success;
}

/**
 * gimp_object_finder_find_between:
 * @colors:  the image, or better only the part of it around the object
 * @points:  x and y of points on the object, then of points which are not on it
 * @n_on:    the number of points on it
 * @n_away:  the number of the others
 *
 * For what is not an object of its own, such as hair: the face next to it has to
 * be left out. Takes a second or two. Can be called from any thread.
 *
 * Returns: (transfer full) (nullable): the mask, with the extent of @colors, or
 *          %NULL if nothing can be said about it.
 **/
GeglBuffer *
gimp_object_finder_find_between (GeglBuffer    *colors,
                                 const gdouble *points,
                                 gint           n_on,
                                 gint           n_away)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (points != NULL && n_on > 0 && n_away >= 0, NULL);

#ifdef HAVE_ONNXRUNTIME
  const GeglRectangle *extent = gegl_buffer_get_extent (colors);
  GeglBuffer          *reduced;
  View                 view;
  FloatVector          mask;

  if (gegl_rectangle_is_empty (extent))
    return NULL;

  reduced = gimp_object_finder_reduce (colors);

  Network *network = get_network ();

  if (network)
    {
      try
        {
          Prompt prompt;
          Answer answer;
          Seen   seen = look_at (*network, reduced);

          set_view (view, extent);

          for (gint i = 0; i < n_on + n_away; i++)
            {
              prompt.points.push_back ((points[2 * i]     - view.area.x) * view.scale_x);
              prompt.points.push_back ((points[2 * i + 1] - view.area.y) * view.scale_y);
            }
          prompt.n_away = n_away;

          decode (*network, *seen, prompt, answer);

          const gfloat *best = answer.mask (most_certain (answer));

          mask.assign (best, best + MASK_PIXELS);
        }
      catch (const std::exception &e)
        {
          g_printerr ("Object selection: %s\n", e.what ());
          mask.clear ();
        }
    }

  g_object_unref (reduced);

  if (! mask.empty ())
    return render_mask (colors, view, mask, TRUE);
#endif

  return NULL;
}

/**
 * gimp_object_finder_find:
 * @colors:       the image
 * @reduced:        (nullable): what gimp_object_finder_reduce() returned for the
 *                same image, to not do it again
 * @bounds:       (nullable): a rectangle around the object
 * @points:       (nullable): x and y of points on the object
 * @n_points:     the number of points
 * @wanted:       whether to prefer whole objects to the part of them which has
 *                the points
 * @smooth_edges: whether to compute the coverage of the pixels on the outline
 *
 * Finds the object that the user points at. If it is small, the network looks a
 * second time from close by, but not if @colors is @reduced. All coordinates are the ones of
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
                         GimpObjectExtent     wanted,
                         gboolean             smooth_edges)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (reduced == NULL || GEGL_IS_BUFFER (reduced), NULL);
  g_return_val_if_fail (bounds != NULL || n_points > 0, NULL);
  g_return_val_if_fail (points != NULL || n_points == 0, NULL);

#ifdef HAVE_ONNXRUNTIME
  /*  not while the user only points at things, that must be quick  */
  gboolean closer = (colors != reduced);

  return find_object (colors, reduced, bounds, points, n_points,
                      wanted, smooth_edges, NULL, &closer);
#else
  return NULL;
#endif
}

/**
 * gimp_object_finder_find_cancelable:
 * @closer: (inout): whether to look a second time at small things, and afterwards
 *          whether that would find a better outline
 * @async:  the search ends at once when this is canceled
 *
 * The same as gimp_object_finder_find(), for a thread that may be stopped.
 *
 * Returns: (transfer full) (nullable): the mask, or %NULL if nothing was found or
 *          when it was stopped.
 **/
GeglBuffer *
gimp_object_finder_find_cancelable (GeglBuffer          *colors,
                                    GeglBuffer          *reduced,
                                    const GeglRectangle *bounds,
                                    const gdouble       *points,
                                    gint                 n_points,
                                    GimpObjectExtent     wanted,
                                    gboolean             smooth_edges,
                                    gboolean            *closer,
                                    GimpAsync           *async)
{
  GeglBuffer *mask = NULL;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (GIMP_IS_ASYNC (async), NULL);
  g_return_val_if_fail (closer != NULL, NULL);

#ifdef HAVE_ONNXRUNTIME
  if (gimp_object_finder_is_available ())
    {
      auto   options = std::make_shared<Ort::RunOptions> ();
      gulong handler;

      handler = g_signal_connect_data (async, "cancel",
                                       G_CALLBACK (stop_looking),
                                       new std::shared_ptr<Ort::RunOptions> (options),
                                       [] (gpointer data, GClosure *closure)
                                       {
                                         delete (std::shared_ptr<Ort::RunOptions> *) data;
                                       },
                                       (GConnectFlags) 0);

      if (! gimp_async_is_canceled (async))
        mask = find_object (colors, reduced, bounds, points, n_points,
                            wanted, smooth_edges, options.get (), closer);
      else
        *closer = FALSE;

      g_signal_handler_disconnect (async, handler);
    }
  else
#endif
    {
      *closer = FALSE;
    }

  return mask;
}

/**
 * gimp_object_finder_ask:
 * @reduced: what gimp_object_finder_reduce() returned
 * @extent:  the extent of the image it was made of, for the @points
 * @points:  x and y of points on the object, then of points which are not on it
 * @n_on:    the number of points on it
 * @n_away:  the number of the others
 * @scores:  (out): how sure the network is, three values
 * @masks:   (out): three masks of 256 x 256, positive values are on the object
 *
 * The same image is only looked at once, as long as nothing else is in between.
 *
 * Returns: %FALSE if there is no network.
 **/
gboolean
gimp_object_finder_ask (GeglBuffer          *reduced,
                        const GeglRectangle *extent,
                        const gdouble       *points,
                        gint                 n_on,
                        gint                 n_away,
                        gfloat              *scores,
                        gfloat              *masks)
{
  gboolean success = FALSE;

  g_return_val_if_fail (GEGL_IS_BUFFER (reduced), FALSE);
  g_return_val_if_fail (points != NULL && n_on > 0 && n_away >= 0, FALSE);

#ifdef HAVE_ONNXRUNTIME
  Network *network = get_network ();

  if (network)
    {
      try
        {
          Prompt prompt;
          Answer answer;
          Seen   seen = look_at (*network, reduced);

          for (gint i = 0; i < n_on + n_away; i++)
            {
              prompt.points.push_back ((points[2 * i]     - extent->x) *
                                       INPUT_SIZE / extent->width);
              prompt.points.push_back ((points[2 * i + 1] - extent->y) *
                                       INPUT_SIZE / extent->height);
            }
          prompt.n_away = n_away;

          decode (*network, *seen, prompt, answer);

          std::copy (answer.scores, answer.scores + N_MASKS, scores);
          std::copy (answer.masks.begin (), answer.masks.end (), masks);

          success = TRUE;
        }
      catch (const std::exception &e)
        {
          g_printerr ("Object selection: %s\n", e.what ());
        }
    }

#endif

  return success;
}

/*  A mask of 256 x 256 in the size of @colors, with its outline at the edges  */
/**
 * gimp_object_finder_get_features:
 * @reduced:  what gimp_object_finder_reduce() returned
 * @features: (out): GIMP_OBJECT_FINDER_FEATURES planes of
 *            GIMP_OBJECT_FINDER_FEATURE_SIZE x GIMP_OBJECT_FINDER_FEATURE_SIZE
 *
 * Returns: %FALSE if there is no network.
 **/
gboolean
gimp_object_finder_get_features (GeglBuffer *reduced,
                                 gfloat     *features)
{
  gboolean success = FALSE;

  g_return_val_if_fail (GEGL_IS_BUFFER (reduced), FALSE);
  g_return_val_if_fail (features != NULL, FALSE);

#ifdef HAVE_ONNXRUNTIME
  Network *network = get_network ();

  if (network)
    {
      try
        {
          Seen        seen = look_at (*network, reduced);
          const gsize n    = ((gsize) GIMP_OBJECT_FINDER_FEATURES *
                              GIMP_OBJECT_FINDER_FEATURE_SIZE *
                              GIMP_OBJECT_FINDER_FEATURE_SIZE);

          if (seen && seen->levels[2].size () == n)
            {
              std::copy (seen->levels[2].begin (), seen->levels[2].end (),
                         features);
              success = TRUE;
            }
        }
      catch (const std::exception &e)
        {
          g_printerr ("Object selection: %s\n", e.what ());
        }
    }
#endif

  return success;
}

GeglBuffer *
gimp_object_finder_render (GeglBuffer   *colors,
                           const gfloat *mask)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);

#ifdef HAVE_ONNXRUNTIME
  View view;

  set_view (view, gegl_buffer_get_extent (colors));

  return render_mask (colors, view, FloatVector (mask, mask + MASK_PIXELS), TRUE);
#else
  return NULL;
#endif
}
