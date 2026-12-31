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

/* gimpsubjectfinder.cc — Finds the subject of a photo, with soft hair.
 *
 * exports: gimp_subject_finder_get_model(), _get_place(),
 *          gimp_subject_finder_is_supported(), gimp_subject_finder_find_async(),
 *          gimp_subject_result_free()
 * used_by: app/dialogs/select-subject.c, app/tests/test-subject-finder.c
 * related: app/core/gimponnx.cc — loads ONNX Runtime
 * rules:   everything below find() runs in a thread: no GObject signals, and only
 *          buffers that nobody else writes to
 *          the model is not kept in memory, it is far too large for that
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | select-subject | created
 */

/*  The network is BEN2, whose input is 1024x1024:
 *
 *    M. Meyer, J. Spruyt, "BEN: Using Confidence-Guided Matting for Dichotomous
 *    Image Segmentation", 2025.
 *
 *  BiRefNet HR sees 2048x2048, but needs far more memory than most computers
 *  have. Looking a second time, only at what is around the subject, gives most
 *  of the difference.
 *
 *  It gives the coverage of each pixel, so hair needs no further matting. For
 *  images larger than its input, the detail that is missing in the coverage is
 *  taken from the image, with the local linear model of guided filters:
 *
 *    K. He, J. Sun, X. Tang, "Guided Image Filtering", ECCV 2010.
 *
 *  A guide, the rough mask of one object, tells which one is wanted. The network
 *  then only sees what is around it, at a higher resolution.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include <gegl.h>
#include <gio/gio.h>
#include <glib/gstdio.h>

#ifdef G_OS_WIN32
#include <windows.h>
#endif

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#ifdef HAVE_ONNXRUNTIME
#define BACKGROUND_PRIORITY 10  /*  as for nice  */
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
#endif

extern "C"
{
#include "core-types.h"

#include "gimp-parallel.h"
#include "gimpasync.h"
#include "gimpcancelable.h"
#include "gimponnx.h"
#include "gimponnxmodel.h"
#include "gimpsubjectfinder.h"
#include "gimpsubjectguess.h"
}

#include "gimponnxkeep.h"



#define DEFAULT_SIZE    1024
#define MAX_ASPECT      4       /* more is reduced before it is squeezed      */
#define GUIDE_MARGIN    0.15    /* what to see around the guide               */
#define GUIDE_REACH     0.06    /* how far hair may stick out of the guide    */
#define MIN_OVERLAP     0.5     /* less means that another object was found   */
#define MIN_AREA        0.0005  /* less is noise and not a subject            */
#define ZOOM_AREA       0.6     /* look again if the subject is smaller       */
#define SKETCH_SIZE     64      /* what is compared to know an image again    */
#define SKETCH_SAME     0.006f
#define MAX_FOUND       3       /* so many subjects are remembered            */
#define DETAIL_RADIUS   2
#define DETAIL_EPSILON  1e-3f
#define STRIP_HEIGHT    128

/*  Fine detail: the network looks at overlapping parts of the image, each this
 *  much larger than its input
 */
#define PART_SCALE      1.5
#define PART_OVERLAP    0.2
#define MAX_PARTS       9       /* larger parts if there would be more        */
#define PART_MARGIN     0.03    /* what to look at around the subject         */
#define PART_CELLS      192     /* the first result is reduced to this        */
#define PART_REACH      3       /* cells in which details may be added        */

/*  More threads don't help, they wait for the memory: on a processor with 8
 *  cores and 16 threads, 6 are as fast as all of them, for half of the work, and
 *  4 are slower. The others are free for the rest of GIMPCraft.
 */
#define MAX_THREADS     6

/*  What the network needs at its default size, on the processor  */
#define NEEDED_MEMORY   (G_GUINT64_CONSTANT (4) << 30)


#ifdef HAVE_ONNXRUNTIME

typedef std::vector<gfloat> FloatVector;

/*  Other files have types with the same names, the linker must not mix them  */
namespace
{

struct Job
{
  GeglBuffer                       *colors = NULL;
  GeglBuffer                       *guide  = NULL;
  gchar                            *model  = NULL;
  gboolean                          first  = FALSE;  /* only the first look */
  gboolean                          fine   = FALSE;
  gint                             *percent = NULL;
  std::shared_ptr<Ort::RunOptions>  options;

  ~Job ()
  {
    g_clear_object (&colors);
    g_clear_object (&guide);
    g_free (model);
  }
};

}


/*  0 if it is not known  */
static guint64
get_available_memory (void)
{
#ifdef G_OS_WIN32
  MEMORYSTATUSEX status;

  status.dwLength = sizeof (status);

  /*  including the page file, which Windows makes larger when needed  */
  if (GlobalMemoryStatusEx (&status))
    return status.ullAvailPageFile;
#else
  gchar   *text   = NULL;
  guint64  result = 0;

  if (g_file_get_contents ("/proc/meminfo", &text, NULL, NULL))
    {
      const gchar *available = strstr (text, "MemAvailable:");
      const gchar *swap      = strstr (text, "SwapFree:");

      if (available)
        result = g_ascii_strtoull (available + strlen ("MemAvailable:"),
                                   NULL, 10) * 1024;
      if (available && swap)
        result += g_ascii_strtoull (swap + strlen ("SwapFree:"),
                                    NULL, 10) * 1024;
      g_free (text);
    }

  return result;
#endif

  return 0;
}

/*  Scales in one direction, with a triangle filter which gets wider when making
 *  things smaller. This is the "bilinear" of most libraries for training.
 */
static void
resample (const gfloat *source,
          gint          n_source,
          gint          source_stride,
          gfloat       *dest,
          gint          n_dest,
          gint          dest_stride,
          gint          n_lines,
          gint          source_line,
          gint          dest_line)
{
  const gdouble step    = (gdouble) n_source / n_dest;
  const gdouble support = MAX (step, 1.0);

  for (gint i = 0; i < n_dest; i++)
    {
      const gdouble center = (i + 0.5) * step;
      const gint    first  = MAX (0, (gint) floor (center - support));
      const gint    last   = MIN (n_source - 1, (gint) ceil (center + support));
      FloatVector   weights;
      gdouble       total  = 0.0;

      for (gint j = first; j <= last; j++)
        {
          gdouble w = MAX (0.0, 1.0 - fabs (j + 0.5 - center) / support);

          weights.push_back (w);
          total += w;
        }

      for (gfloat &w : weights)
        w /= total;

      for (gint line = 0; line < n_lines; line++)
        {
          const gfloat *s   = source + (gsize) line * source_line +
                              (gsize) first * source_stride;
          gfloat        sum = 0.0f;

          for (gfloat w : weights)
            {
              sum += w * *s;
              s   += source_stride;
            }

          dest[(gsize) line * dest_line + (gsize) i * dest_stride] = sum;
        }
    }
}

static FloatVector
scale_plane (const FloatVector &source,
             gint               width,
             gint               height,
             gint               new_width,
             gint               new_height)
{
  FloatVector rows ((gsize) new_width * height);
  FloatVector dest ((gsize) new_width * new_height);

  resample (source.data (), width, 1,
            rows.data (), new_width, 1,
            height, width, new_width);
  resample (rows.data (), height, new_width,
            dest.data (), new_height, new_width,
            new_width, 1, 1);

  return dest;
}

/*  Reads the colors in @roi, stretched to a square, as three planes from 0 to 1.
 *  Transparent pixels look like a gray background.
 */
static void
read_colors (GeglBuffer          *colors,
             const GeglRectangle *roi,
             gint                 size,
             FloatVector         *planes)
{
  gdouble       reduce;
  GeglRectangle reduced;

  /*  gegl averages the pixels, and does not read all of a huge image at once  */
  reduce = (gdouble) size / MIN (roi->width, roi->height);
  reduce = MIN (reduce, (gdouble) size * MAX_ASPECT /
                        MAX (roi->width, roi->height));
  reduce = MIN (reduce, 1.0);

  reduced.x      = floor (roi->x * reduce);
  reduced.y      = floor (roi->y * reduce);
  reduced.width  = MAX (1, ROUND (roi->width  * reduce));
  reduced.height = MAX (1, ROUND (roi->height * reduce));

  const gsize n = (gsize) reduced.width * reduced.height;
  FloatVector pixels (n * 4);

  gegl_buffer_get (colors, &reduced, reduce,
                   babl_format_with_space ("R'G'B'A float", babl_space ("sRGB")),
                   pixels.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

  for (gint c = 0; c < 3; c++)
    {
      FloatVector plane (n);

      for (gsize i = 0; i < n; i++)
        plane[i] = 0.5f + (CLAMP (pixels[4 * i + c], 0.0f, 1.0f) - 0.5f) *
                          CLAMP (pixels[4 * i + 3], 0.0f, 1.0f);

      planes[c] = scale_plane (plane, reduced.width, reduced.height, size, size);
    }
}

/*  Sets @roi to what is around the guide. Returns FALSE if it is empty.  */
static gboolean
get_guide_region (GeglBuffer    *guide,
                  gdouble        margin_ratio,
                  GeglRectangle *roi,
                  gint          *object_size)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (guide);
  FloatVector          row (extent->width);
  gint                 x1 = G_MAXINT, y1 = G_MAXINT;
  gint                 x2 = G_MININT, y2 = G_MININT;
  gint                 margin;

  for (gint y = extent->y; y < extent->y + extent->height; y++)
    {
      gegl_buffer_get (guide, GEGL_RECTANGLE (extent->x, y, extent->width, 1),
                       1.0, babl_format ("Y float"), row.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint x = 0; x < extent->width; x++)
        if (row[x] > 0.5f)
          {
            x1 = MIN (x1, extent->x + x);
            x2 = MAX (x2, extent->x + x + 1);
            y1 = MIN (y1, y);
            y2 = MAX (y2, y + 1);
          }
    }

  if (x1 > x2)
    return FALSE;

  *object_size = MAX (x2 - x1, y2 - y1);
  margin       = MAX (16, ROUND (*object_size * margin_ratio));

  gegl_rectangle_intersect (roi, extent,
                            GEGL_RECTANGLE (x1 - margin, y1 - margin,
                                            x2 - x1 + 2 * margin,
                                            y2 - y1 + 2 * margin));

  return TRUE;
}

/*  Removes what is too far from the guide to be a part of the object. Returns
 *  FALSE if the network found something else than the guide.
 */
static gboolean
apply_guide (GeglBuffer          *guide,
             const GeglRectangle *roi,
             gint                 object_size,
             gint                 size,
             FloatVector         &alpha)
{
  const gsize   n     = (gsize) roi->width * roi->height;
  const gfloat  dx    = (gfloat) roi->width  / size;
  const gfloat  dy    = (gfloat) roi->height / size;
  const gfloat  dd    = hypotf (dx, dy);
  const gfloat  reach = MAX (4.0f, object_size * GUIDE_REACH);
  FloatVector   distance;
  gdouble       both  = 0.0;
  gdouble       area  = 0.0;

  {
    FloatVector full (n);

    gegl_buffer_get (guide, roi, 1.0, babl_format ("Y float"), full.data (),
                     GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
    distance = scale_plane (full, roi->width, roi->height, size, size);
  }

  for (gsize i = 0; i < distance.size (); i++)
    {
      both += MIN (distance[i], alpha[i]);
      area += distance[i];

      distance[i] = distance[i] > 0.5f ? 0.0f : 1e9f;
    }

  if (both < area * MIN_OVERLAP)
    return FALSE;

  auto at = [&] (gint x, gint y) -> gfloat
    {
      return (x < 0 || y < 0 || x >= size || y >= size) ?
             1e9f : distance[(gsize) y * size + x];
    };

  for (gint y = 0; y < size; y++)
    for (gint x = 0; x < size; x++)
      {
        gfloat &d = distance[(gsize) y * size + x];

        d = MIN (d, MIN (at (x - 1, y) + dx, at (x, y - 1) + dy));
        d = MIN (d, MIN (at (x - 1, y - 1), at (x + 1, y - 1)) + dd);
      }

  for (gint y = size - 1; y >= 0; y--)
    for (gint x = size - 1; x >= 0; x--)
      {
        gfloat &d = distance[(gsize) y * size + x];

        d = MIN (d, MIN (at (x + 1, y) + dx, at (x, y + 1) + dy));
        d = MIN (d, MIN (at (x + 1, y + 1), at (x - 1, y + 1)) + dd);
      }

  for (gsize i = 0; i < alpha.size (); i++)
    alpha[i] *= CLAMP (2.0f - 2.0f * distance[i] / reach, 0.0f, 1.0f);

  return TRUE;
}

static void
box_blur (FloatVector &plane,
          gint         size,
          gint         radius)
{
  FloatVector line (size);

  for (gint pass = 0; pass < 2; pass++)
    for (gint l = 0; l < size; l++)
      {
        gfloat  *p      = pass ? &plane[l] : &plane[(gsize) l * size];
        gsize    stride = pass ? size : 1;
        gdouble  sum    = 0.0;

        for (gint i = 0; i < size; i++)
          line[i] = p[i * stride];

        for (gint i = - radius; i <= radius; i++)
          sum += line[CLAMP (i, 0, size - 1)];

        for (gint i = 0; i < size; i++)
          {
            p[i * stride] = sum / (2 * radius + 1);
            sum += line[MIN (i + radius + 1, size - 1)];
            sum -= line[MAX (i - radius, 0)];
          }
      }
}

/*  How the coverage depends on the color around each pixel: three planes  */
static void
fit_detail (const FloatVector *planes,
            const FloatVector &alpha,
            gint               size,
            FloatVector       *slope)
{
  const gsize n = alpha.size ();
  FloatVector mean[3];
  FloatVector mean_alpha = alpha;
  FloatVector covariance[3];
  FloatVector variance[6];

  box_blur (mean_alpha, size, DETAIL_RADIUS);

  for (gint c = 0; c < 3; c++)
    {
      mean[c] = planes[c];
      box_blur (mean[c], size, DETAIL_RADIUS);

      covariance[c].resize (n);
      for (gsize i = 0; i < n; i++)
        covariance[c][i] = planes[c][i] * alpha[i];
      box_blur (covariance[c], size, DETAIL_RADIUS);
    }

  for (gint a = 0, v = 0; a < 3; a++)
    for (gint b = a; b < 3; b++, v++)
      {
        variance[v].resize (n);
        for (gsize i = 0; i < n; i++)
          variance[v][i] = planes[a][i] * planes[b][i];
        box_blur (variance[v], size, DETAIL_RADIUS);
      }

  for (gint c = 0; c < 3; c++)
    slope[c].assign (n, 0.0f);

  for (gsize i = 0; i < n; i++)
    {
      const gfloat r = mean[0][i], g = mean[1][i], b = mean[2][i];
      const gfloat p = mean_alpha[i];

      /*  nothing changes inside and outside of the subject  */
      if (p < 0.004f || p > 0.996f)
        continue;

      const gdouble rr = variance[0][i] - r * r + DETAIL_EPSILON;
      const gdouble rg = variance[1][i] - r * g;
      const gdouble rb = variance[2][i] - r * b;
      const gdouble gg = variance[3][i] - g * g + DETAIL_EPSILON;
      const gdouble gb = variance[4][i] - g * b;
      const gdouble bb = variance[5][i] - b * b + DETAIL_EPSILON;
      const gdouble cr = covariance[0][i] - r * p;
      const gdouble cg = covariance[1][i] - g * p;
      const gdouble cb = covariance[2][i] - b * p;

      const gdouble i00 = gg * bb - gb * gb;
      const gdouble i01 = rb * gb - rg * bb;
      const gdouble i02 = rg * gb - rb * gg;
      const gdouble i11 = rr * bb - rb * rb;
      const gdouble i12 = rb * rg - rr * gb;
      const gdouble i22 = rr * gg - rg * rg;
      const gdouble det = rr * i00 + rg * i01 + rb * i02;

      if (det < 1e-12)
        continue;

      slope[0][i] = (i00 * cr + i01 * cg + i02 * cb) / det;
      slope[1][i] = (i01 * cr + i11 * cg + i12 * cb) / det;
      slope[2][i] = (i02 * cr + i12 * cg + i22 * cb) / det;
    }

  for (gint c = 0; c < 3; c++)
    box_blur (slope[c], size, DETAIL_RADIUS);
}

/*  Brings the coverage to the size of the image  */
static GeglBuffer *
render_mask (GeglBuffer          *colors,
             const GeglRectangle *roi,
             const FloatVector   *planes,
             const FloatVector   &alpha,
             gint                 size)
{
  const Babl *format = babl_format ("Y float");
  GeglBuffer *result = gegl_buffer_new (gegl_buffer_get_extent (colors), format);

  if (roi->width <= size && roi->height <= size)
    {
      FloatVector mask = scale_plane (alpha, size, size, roi->width, roi->height);

      gegl_buffer_set (result, roi, 0, format, mask.data (), GEGL_AUTO_ROWSTRIDE);

      return result;
    }

  FloatVector slope[3];

  fit_detail (planes, alpha, size, slope);

  for (gint top = 0; top < roi->height; top += STRIP_HEIGHT)
    {
      const gint    height = MIN (STRIP_HEIGHT, roi->height - top);
      GeglRectangle strip  = { roi->x, roi->y + top, roi->width, height };
      FloatVector   pixels ((gsize) roi->width * height * 4);
      FloatVector   mask   ((gsize) roi->width * height);

      gegl_buffer_get (colors, &strip, 1.0,
                       babl_format_with_space ("R'G'B'A float",
                                               babl_space ("sRGB")),
                       pixels.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint y = 0; y < height; y++)
        {
          const gdouble sy = CLAMP ((top + y + 0.5) * size / roi->height - 0.5,
                                    0.0, size - 1.0);
          const gint    y0 = sy;
          const gint    y1 = MIN (y0 + 1, size - 1);
          const gfloat  fy = sy - y0;

          for (gint x = 0; x < roi->width; x++)
            {
              const gdouble sx = CLAMP ((x + 0.5) * size / roi->width - 0.5,
                                        0.0, size - 1.0);
              const gint    x0 = sx;
              const gint    x1 = MIN (x0 + 1, size - 1);
              const gfloat  fx = sx - x0;
              const gsize   i  = (gsize) y * roi->width + x;
              const gsize   index[4]  = { (gsize) y0 * size + x0,
                                          (gsize) y0 * size + x1,
                                          (gsize) y1 * size + x0,
                                          (gsize) y1 * size + x1 };
              const gfloat  weight[4] = { (1 - fx) * (1 - fy), fx * (1 - fy),
                                          (1 - fx) * fy,       fx * fy };

              auto sample = [&] (const FloatVector &plane) -> gfloat
                {
                  return (weight[0] * plane[index[0]] +
                          weight[1] * plane[index[1]] +
                          weight[2] * plane[index[2]] +
                          weight[3] * plane[index[3]]);
                };

              gfloat value = sample (alpha);

              /*  what the network could not see: the difference between the
               *  color here and in its input
               */
              if (value > 0.004f && value < 0.996f)
                {
                  const gfloat opacity = CLAMP (pixels[4 * i + 3], 0.0f, 1.0f);

                  for (gint c = 0; c < 3; c++)
                    {
                      gfloat color = 0.5f + opacity *
                        (CLAMP (pixels[4 * i + c], 0.0f, 1.0f) - 0.5f);

                      value += sample (slope[c]) * (color - sample (planes[c]));
                    }
                }

              mask[i] = CLAMP (value, 0.0f, 1.0f);
            }
        }

      gegl_buffer_set (result, &strip, 0, format, mask.data (),
                       GEGL_AUTO_ROWSTRIDE);
    }

  return result;
}

namespace
{

/*  Loads the model  */
struct Network
{
  Ort::Env      env { ORT_LOGGING_LEVEL_ERROR, "GIMPCraft" };
  Ort::Session  session { nullptr };
  gint          size = DEFAULT_SIZE;

  Network (const gchar *model)
  {
    Ort::SessionOptions options;

    /*  leave the processor to the rest of GIMPCraft between two steps  */
    options.AddConfigEntry ("session.intra_op.allow_spinning", "0");
    options.SetIntraOpNumThreads (CLAMP ((gint) g_get_num_processors () - 1,
                                         1, MAX_THREADS));
    options.DisableCpuMemArena ();
    options.SetLogSeverityLevel (ORT_LOGGING_LEVEL_ERROR);

    GError *error = NULL;

    std::unique_ptr<GBytes, decltype (&g_bytes_unref)>
      bytes (gimp_onnx_model_read (model, &error), g_bytes_unref);

    if (! bytes)
      {
        std::string message = error->message;

        g_clear_error (&error);
        throw std::runtime_error (message);
      }

    gsize       length;
    const void *data = g_bytes_get_data (bytes.get (), &length);

    session = Ort::Session (env, data, length, options);

    auto type  = session.GetInputTypeInfo (0);
    auto shape = type.GetTensorTypeAndShapeInfo ().GetShape ();

    if (shape.size () == 4 && shape[3] > 0)
      size = shape[3];
  }
};

}

/*  Gives the coverage in @roi, stretched to the square size of the network, and
 *  the colors that it saw. Empty if there is nothing. A @part of something
 *  which was found is taken as it is: it may be all or nothing of it.
 */
static FloatVector
run_network (Network             &network,
             const Job           &job,
             const GeglRectangle *roi,
             FloatVector         *planes,
             gboolean             part = FALSE)
{
  const gint  size = network.size;
  const gsize n    = (gsize) size * size;

  read_colors (job.colors, roi, size, planes);

  FloatVector input;

  input.reserve (3 * n);
  for (gint c = 0; c < 3; c++)
    input.insert (input.end (), planes[c].begin (), planes[c].end ());

  Ort::AllocatorWithDefaultOptions allocator;

  auto          input_name  = network.session.GetInputNameAllocated  (0, allocator);
  auto          output_name = network.session.GetOutputNameAllocated (0, allocator);
  const int64_t dims[]      = { 1, 3, size, size };
  const char   *inputs[]    = { input_name.get () };
  const char   *outputs[]   = { output_name.get () };

  auto info   = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
  auto tensor = Ort::Value::CreateTensor<float> (info, input.data (),
                                                 input.size (), dims, 4);
  auto output = network.session.Run (*job.options, inputs, &tensor, 1,
                                     outputs, 1);

  auto output_info = output[0].GetTensorTypeAndShapeInfo ();

  if (output_info.GetElementCount () != n)
    throw std::runtime_error ("the model gives a mask of an unexpected size");

  FloatVector   data  (n);
  FloatVector   alpha (n);
  gfloat        min  = 1.0f;
  gfloat        max  = 0.0f;
  gsize         area = 0;

  /*  BEN2 takes float, but answers with half. Nothing checks this for us.  */
  switch (output_info.GetElementType ())
    {
    case ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT:
      std::copy_n (output[0].GetTensorData<float> (), n, data.begin ());
      break;

    case ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16:
      {
        const Ort::Float16_t *half = output[0].GetTensorData<Ort::Float16_t> ();

        for (gsize i = 0; i < n; i++)
          data[i] = half[i].ToFloat ();
      }
      break;

    default:
      throw std::runtime_error ("the model gives numbers of an unexpected type");
    }

  /*  written like this, it is 0 for values which are not numbers  */
  for (gsize i = 0; i < n; i++)
    {
      alpha[i] = data[i] > 0.0f ? MIN (data[i], 1.0f) : 0.0f;

      min = MIN (min, alpha[i]);
      max = MAX (max, alpha[i]);
      area += alpha[i] > 0.5f;
    }

  if (part)
    return alpha;

  if (area < MAX (1.0, n * MIN_AREA))
    return FloatVector ();

  /*  What is surely inside or outside is not exactly 1 or 0. The authors
   *  stretch it like this, but an image that only has the subject has no
   *  outside.
   */
  min = MIN (min, 0.1f);

  for (gfloat &a : alpha)
    a = CLAMP ((a - min) / (max - min), 0.0f, 1.0f);

  return alpha;
}

static GimpSubjectResult *
new_result (GimpSubjectStatus  status,
            GeglBuffer        *mask,
            const gchar       *message)
{
  GimpSubjectResult *result = g_new0 (GimpSubjectResult, 1);

  result->status  = status;
  result->mask    = mask;
  result->message = g_strdup (message);

  return result;
}

static void
set_percent (const Job &job,
             gint       percent)
{
  if (job.percent)
    g_atomic_int_set (job.percent, percent);
}


/*  fine detail  */

namespace
{

/*  The first result, reduced: what is surely outside, and surely inside  */
struct Certain
{
  GeglRectangle roi;
  gint          width;
  gint          height;
  FloatVector   nearness;  /*  0 where nothing of the subject is around  */
  FloatVector   core;      /*  1 where nothing else is around            */

  /*  smooth, as the cells are much larger than pixels  */
  static gfloat
  sample (const FloatVector &plane,
          gint               width,
          gint               height,
          gdouble            x,
          gdouble            y)
  {
    x = CLAMP (x, 0.0, width  - 1.0);
    y = CLAMP (y, 0.0, height - 1.0);

    const gint   x0 = x;
    const gint   y0 = y;
    const gint   x1 = MIN (x0 + 1, width  - 1);
    const gint   y1 = MIN (y0 + 1, height - 1);
    const gfloat fx = x - x0;
    const gfloat fy = y - y0;

    return ((1 - fy) * ((1 - fx) * plane[(gsize) y0 * width + x0] +
                        fx       * plane[(gsize) y0 * width + x1]) +
            fy       * ((1 - fx) * plane[(gsize) y1 * width + x0] +
                        fx       * plane[(gsize) y1 * width + x1]));
  }

  /*  the lowest or highest value around each cell  */
  static void
  spread (FloatVector &plane,
          gint         width,
          gint         height,
          gint         radius,
          gboolean     highest)
  {
    for (gint pass = 0; pass < 2; pass++)
      {
        const FloatVector source = plane;

        for (gint y = 0; y < height; y++)
          for (gint x = 0; x < width; x++)
            {
              gfloat value = source[(gsize) y * width + x];

              for (gint i = - radius; i <= radius; i++)
                {
                  const gint   sx = CLAMP (pass ? x : x + i, 0, width  - 1);
                  const gint   sy = CLAMP (pass ? y + i : y, 0, height - 1);
                  const gfloat v  = source[(gsize) sy * width + sx];

                  value = highest ? MAX (value, v) : MIN (value, v);
                }

              plane[(gsize) y * width + x] = value;
            }
      }
  }

  Certain (GeglBuffer          *mask,
           const GeglRectangle &region,
           gdouble              cell) :
    roi (region)
  {
    std::vector<gdouble> sum;
    std::vector<guint>   count;
    FloatVector          row (roi.width);

    width  = MAX (1, (gint) ceil (roi.width  / cell));
    height = MAX (1, (gint) ceil (roi.height / cell));

    sum.resize   ((gsize) width * height);
    count.resize ((gsize) width * height);

    for (gint y = 0; y < roi.height; y++)
      {
        const gsize line = (gsize) MIN ((gint) ((gint64) y * height / roi.height),
                                        height - 1) * width;

        gegl_buffer_get (mask, GEGL_RECTANGLE (roi.x, roi.y + y, roi.width, 1),
                         1.0, babl_format ("Y float"), row.data (),
                         GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

        for (gint x = 0; x < roi.width; x++)
          {
            const gsize i = line + (gint64) x * width / roi.width;

            sum[i] += row[x];
            count[i]++;
          }
      }

    nearness.resize (sum.size ());
    for (gsize i = 0; i < sum.size (); i++)
      nearness[i] = count[i] ? sum[i] / count[i] : 0.0;

    core = nearness;
    spread (nearness, width, height, PART_REACH, TRUE);
    spread (core, width, height, PART_REACH, FALSE);
  }

  gfloat
  get_near (gint x,
            gint y) const
  {
    return CLAMP (4.0f * sample (nearness, width, height,
                                 (x - roi.x + 0.5) * width  / roi.width  - 0.5,
                                 (y - roi.y + 0.5) * height / roi.height - 0.5),
                  0.0f, 1.0f);
  }

  gfloat
  get_core (gint x,
            gint y) const
  {
    return CLAMP (4.0f * sample (core, width, height,
                                 (x - roi.x + 0.5) * width  / roi.width  - 0.5,
                                 (y - roi.y + 0.5) * height / roi.height - 0.5) -
                  3.0f, 0.0f, 1.0f);
  }
};

}

/*  Where parts of @size start which cover @length pixels from @start on, in an
 *  image which goes from @min to @max
 */
static std::vector<gint>
split (gint start,
       gint length,
       gint size,
       gint min,
       gint max)
{
  std::vector<gint> result;

  if (length <= size)
    {
      result.push_back (CLAMP (start + length / 2 - size / 2,
                               min, MAX (min, max - size)));
    }
  else
    {
      const gdouble step = size * (1.0 - PART_OVERLAP);
      const gint    n    = ceil ((length - size) / step) + 1;

      for (gint i = 0; i < n; i++)
        result.push_back (start + (gint64) i * (length - size) / (n - 1));
    }

  return result;
}

/*  Is there something in @part which is neither inside nor outside?  */
static gboolean
has_edges (GeglBuffer          *mask,
           const GeglRectangle *part)
{
  FloatVector row (part->width);
  gsize       soft = 0;

  for (gint y = 0; y < part->height; y++)
    {
      gegl_buffer_get (mask,
                       GEGL_RECTANGLE (part->x, part->y + y, part->width, 1),
                       1.0, babl_format ("Y float"), row.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gfloat value : row)
        soft += value > 0.05f && value < 0.95f;
    }

  return soft > MIN_AREA * part->width * part->height;
}

/*  How much a part counts: less near its sides, so that no seams are seen  */
static inline gfloat
get_part_weight (gint position,
                 gint size)
{
  return MIN (1.0, MIN (position + 1, size - position) / (size * PART_OVERLAP));
}

/*  Looks at the edges of what is in @mask again, in parts which the network sees
 *  almost at full size. A part alone does not show what the subject is, so only
 *  what is close to the edges in @mask changes.
 *
 *  Returns FALSE if it was canceled.
 */
static gboolean
add_fine_detail (GimpAsync  *async,
                 const Job  &job,
                 Network    &network,
                 GeglBuffer *mask)
{
  const Babl                 *format = babl_format ("Y float");
  const GeglRectangle         extent = *gegl_buffer_get_extent (mask);
  std::vector<GeglRectangle>  parts;
  GeglRectangle               roi;
  gint                        object_size;
  gint                        size   = ROUND (network.size * PART_SCALE);

  if (! get_guide_region (mask, PART_MARGIN, &roi, &object_size) ||
      MAX (roi.width, roi.height) <= network.size)
    return TRUE;

  while (TRUE)
    {
      const gint width  = MIN (size, extent.width);
      const gint height = MIN (size, extent.height);

      parts.clear ();

      for (gint y : split (roi.y, roi.height, height,
                           extent.y, extent.y + extent.height))
        for (gint x : split (roi.x, roi.width, width,
                             extent.x, extent.x + extent.width))
          {
            GeglRectangle part = { x, y, width, height };

            if (has_edges (mask, &part))
              parts.push_back (part);
          }

      if (parts.size () <= MAX_PARTS)
        break;

      size = ceil (size * 1.1);
    }

  const Certain  certain (mask, roi, MAX (1.0, (gdouble) size / PART_CELLS));
  GeglBuffer    *sum    = gegl_buffer_new (&extent, format);
  GeglBuffer    *weight = gegl_buffer_new (&extent, format);

  try
    {
      for (gsize i = 0; i < parts.size (); i++)
        {
          const GeglRectangle &part = parts[i];
          FloatVector          planes[3];
          FloatVector          alpha;
          GeglBuffer          *detail;
          FloatVector          row[3];

          set_percent (job, 100 * (i + 1) / (parts.size () + 1));

          if (gimp_async_is_canceled (async))
            break;

          alpha  = run_network (network, job, &part, planes, TRUE);
          detail = render_mask (job.colors, &part, planes, alpha, network.size);

          for (FloatVector &r : row)
            r.resize (part.width);

          for (gint y = 0; y < part.height; y++)
            {
              const GeglRectangle line = { part.x, part.y + y, part.width, 1 };
              const gfloat        wy   = get_part_weight (y, part.height);

              gegl_buffer_get (detail, &line, 1.0, format, row[0].data (),
                               GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
              gegl_buffer_get (sum, &line, 1.0, format, row[1].data (),
                               GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
              gegl_buffer_get (weight, &line, 1.0, format, row[2].data (),
                               GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

              for (gint x = 0; x < part.width; x++)
                {
                  const gfloat w = wy * get_part_weight (x, part.width);

                  row[1][x] += w * row[0][x];
                  row[2][x] += w;
                }

              gegl_buffer_set (sum, &line, 0, format, row[1].data (),
                               GEGL_AUTO_ROWSTRIDE);
              gegl_buffer_set (weight, &line, 0, format, row[2].data (),
                               GEGL_AUTO_ROWSTRIDE);
            }

          g_object_unref (detail);
        }
    }
  catch (...)
    {
      g_object_unref (sum);
      g_object_unref (weight);
      throw;
    }

  if (! gimp_async_is_canceled (async))
    {
      FloatVector row[3];

      for (FloatVector &r : row)
        r.resize (roi.width);

      for (gint y = roi.y; y < roi.y + roi.height; y++)
        {
          const GeglRectangle line = { roi.x, y, roi.width, 1 };

          gegl_buffer_get (mask, &line, 1.0, format, row[0].data (),
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
          gegl_buffer_get (sum, &line, 1.0, format, row[1].data (),
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
          gegl_buffer_get (weight, &line, 1.0, format, row[2].data (),
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

          for (gint x = 0; x < roi.width; x++)
            {
              const gfloat w = row[2][x];

              /*  no part was here  */
              if (w <= 0.0f)
                continue;

              const gfloat trust = MIN (1.0f, 2.0f * w);
              const gfloat value = (trust * row[1][x] / w +
                                    (1.0f - trust) * row[0][x]);

              row[0][x] = MAX (value * certain.get_near (roi.x + x, y),
                               certain.get_core (roi.x + x, y));
            }

          gegl_buffer_set (mask, &line, 0, format, row[0].data (),
                           GEGL_AUTO_ROWSTRIDE);
        }
    }

  g_object_unref (sum);
  g_object_unref (weight);

  return ! gimp_async_is_canceled (async);
}

namespace
{

/*  what was found in an image with the first look  */
struct First
{
  std::string                 model;
  GeglRectangle               extent;
  FloatVector                 sketch;    /*  what it looked like          */
  std::shared_ptr<GeglBuffer> mask;      /*  empty if there is no subject */
};

/*  what was found in the last images, the newest one is first  */
static std::deque<First>  found_first;
static std::mutex         found_lock;

}

/*  the averages of small squares of what the network sees  */
static FloatVector
get_sketch (const FloatVector *planes,
            gint               size)
{
  FloatVector sketch (3 * SKETCH_SIZE * SKETCH_SIZE, 0.0f);
  FloatVector count  (SKETCH_SIZE * SKETCH_SIZE, 0.0f);

  for (gint y = 0; y < size; y++)
    for (gint x = 0; x < size; x++)
      {
        const gsize to = (y * SKETCH_SIZE / size) * SKETCH_SIZE +
                         x * SKETCH_SIZE / size;

        count[to] += 1.0f;

        for (gint c = 0; c < 3; c++)
          sketch[3 * to + c] += planes[c][(gsize) y * size + x];
      }

  for (gsize i = 0; i < sketch.size (); i++)
    sketch[i] /= MAX (count[i / 3], 1.0f);

  return sketch;
}

/*  whether the subject of the image is known already  */
static gboolean
remember_first (const First                 &first,
                std::shared_ptr<GeglBuffer> &mask)
{
  std::lock_guard<std::mutex> guard (found_lock);

  for (const First &old : found_first)
    if (old.model == first.model                          &&
        gegl_rectangle_equal (&old.extent, &first.extent) &&
        std::equal (old.sketch.begin (), old.sketch.end (),
                    first.sketch.begin (),
                    [] (gfloat a, gfloat b)
                    {
                      return fabsf (a - b) < SKETCH_SAME;
                    }))
      {
        mask = old.mask;
        return TRUE;
      }

  return FALSE;
}

/*  The answer of the small network, which takes a second instead of ten. Returns
 *  NULL if it is not certain, unless @alone: nobody else can be asked then
 */
static GimpSubjectResult *
find_fast (const Job &job,
           gboolean   alone)
{
  const GeglRectangle  extent = *gegl_buffer_get_extent (job.colors);
  GimpSubjectResult   *result;
  GeglBuffer          *mask;
  gdouble              certain;

  if (gegl_rectangle_is_empty (&extent))
    return NULL;

  if (! alone)
    {
      std::shared_ptr<GeglBuffer> known;
      FloatVector                 planes[3];
      First                       first;

      read_colors (job.colors, &extent, DEFAULT_SIZE, planes);

      first.model  = job.model;
      first.extent = extent;
      first.sketch = get_sketch (planes, DEFAULT_SIZE);

      /*  the better answer is there already  */
      if (remember_first (first, known))
        return NULL;
    }

  mask = gimp_subject_guess (job.colors, &certain);

  if (! mask)
    return NULL;

  if (certain < (alone ? GIMP_SUBJECT_GUESS_FAIR : GIMP_SUBJECT_GUESS_SURE))
    {
      g_object_unref (mask);
      return NULL;
    }

  result = new_result (GIMP_SUBJECT_FOUND, mask, NULL);
  result->better = ! alone;

  return result;
}

/*  The first look at an image. It is remembered: the subject may be searched as
 *  soon as it is likely that somebody wants it, and a second time after an undo.
 *  Returns FALSE when it was canceled, and an empty @mask if there is no subject.
 */
static gboolean
find_first (GimpAsync                   *async,
            const Job                   &job,
            Network                     &network,
            std::shared_ptr<GeglBuffer> &mask)
{
  static std::timed_mutex  looking;

  const GeglRectangle      extent = *gegl_buffer_get_extent (job.colors);
  FloatVector              planes[3];
  First                    first;

  read_colors (job.colors, &extent, network.size, planes);

  first.model  = job.model;
  first.extent = extent;
  first.sketch = get_sketch (planes, network.size);

  /*  somebody else may be looking at the same image just now  */
  std::unique_lock<std::timed_mutex> guard (looking, std::defer_lock);

  while (! guard.try_lock_for (std::chrono::milliseconds (50)))
    if (gimp_async_is_canceled (async))
      return FALSE;

  if (remember_first (first, mask))
    return TRUE;

  FloatVector alpha = run_network (network, job, &extent, planes);

  if (gimp_async_is_canceled (async))
    return FALSE;

  if (! alpha.empty ())
    first.mask.reset (render_mask (job.colors, &extent, planes, alpha,
                                   network.size),
                      g_object_unref);

  {
    std::lock_guard<std::mutex> lock (found_lock);

    found_first.push_front (first);

    if (found_first.size () > MAX_FOUND)
      found_first.pop_back ();
  }

  mask = first.mask;

  return TRUE;
}

static GimpSubjectResult *
find (GimpAsync *async,
      const Job &job)
{
  const GeglRectangle  extent = *gegl_buffer_get_extent (job.colors);
  GeglRectangle        roi    = extent;
  gint                 object_size = 0;
  FloatVector          planes[3];
  FloatVector          alpha;
  GeglBuffer          *mask;

  if (gegl_rectangle_is_empty (&extent) ||
      (job.guide && ! get_guide_region (job.guide, GUIDE_MARGIN, &roi, &object_size)))
    return new_result (GIMP_SUBJECT_NOTHING, NULL, NULL);

  /*  never freed, threads may still use it when the program ends  */
  static auto *keep = new GimpOnnxKeep<Network>;

  std::shared_ptr<Network> kept =
    keep->get (job.model, [&] { return new Network (job.model); });
  Network &network = *kept;

  gboolean closer = FALSE;

  if (gimp_async_is_canceled (async))
    return NULL;

  if (job.guide)
    {
      alpha = run_network (network, job, &roi, planes);

      if (alpha.empty () ||
          ! apply_guide (job.guide, &roi, object_size, network.size, alpha))
        return new_result (GIMP_SUBJECT_NOTHING, NULL, NULL);

      mask = render_mask (job.colors, &roi, planes, alpha, network.size);
    }
  else
    {
      std::shared_ptr<GeglBuffer> first;

      if (! find_first (async, job, network, first))
        return NULL;

      if (! first)
        return new_result (GIMP_SUBJECT_NOTHING, NULL, NULL);

      /*  the other one is remembered  */
      mask = gegl_buffer_dup (first.get ());

      closer = (MAX (extent.width, extent.height) > network.size         &&
                get_guide_region (mask, GUIDE_MARGIN, &roi, &object_size) &&
                (gdouble) roi.width * roi.height <
                ZOOM_AREA * extent.width * extent.height);

      if (job.first)
        {
          GimpSubjectResult *result = new_result (GIMP_SUBJECT_FOUND, mask, NULL);

          result->better = (closer ||
                            (job.fine &&
                             MAX (extent.width, extent.height) > 1.5 * network.size));

          return result;
        }
    }

  /*  Look again from closer, if that shows more: the first result is the guide
   *  then.
   */
  if (closer)
    {
      try
        {
          alpha = run_network (network, job, &roi, planes);

          if (! alpha.empty () &&
              apply_guide (mask, &roi, object_size, network.size, alpha))
            {
              GeglBuffer *closer;

              closer = render_mask (job.colors, &roi, planes, alpha,
                                    network.size);
              g_object_unref (mask);
              mask = closer;
            }
        }
      catch (...)
        {
          g_object_unref (mask);
          throw;
        }
    }

  if (job.fine)
    {
      gboolean done;

      try
        {
          done = add_fine_detail (async, job, network, mask);
        }
      catch (...)
        {
          g_object_unref (mask);
          throw;
        }

      if (! done)
        {
          g_object_unref (mask);
          return NULL;
        }
    }

  return new_result (GIMP_SUBJECT_FOUND, mask, NULL);
}

static void
find_in_thread (GimpAsync *async,
                const Job &job)
{
  GimpSubjectResult *result = NULL;
  const guint64      memory = get_available_memory ();
  GStatBuf           info;

  if (job.first && ! job.guide)
    {
      try
        {
          result = find_fast (job, ! g_file_test (job.model, G_FILE_TEST_EXISTS));
        }
      catch (const std::exception &e)
        {
          /*  the other network is there for that  */
        }
    }

  /*  Linux ends programs which take too much instead of telling them. Small
   *  models, as in the tests, are fine.
   */
  if (result)
    {
      /*  nothing else to do  */
    }
  else if (memory > 0 && memory < NEEDED_MEMORY &&
      g_stat (job.model, &info) == 0 && info.st_size > (100 << 20))
    {
      result = new_result (GIMP_SUBJECT_NO_MEMORY, NULL, NULL);
    }
  else
    {
      try
        {
          result = find (async, job);
        }
      catch (const std::bad_alloc &e)
        {
          result = new_result (GIMP_SUBJECT_NO_MEMORY, NULL, NULL);
        }
      catch (const std::exception &e)
        {
          /*  stopping the network is an error as well  */
          if (! gimp_async_is_canceled (async))
            result = new_result (strstr (e.what (), "llocate memory") ||
                                 strstr (e.what (), "bad allocation") ?
                                 GIMP_SUBJECT_NO_MEMORY : GIMP_SUBJECT_FAILED,
                                 NULL, e.what ());
        }
    }

  if (result && ! gimp_async_is_canceled (async))
    {
      gimp_async_finish_full (async, result,
                              (GDestroyNotify) gimp_subject_result_free);
    }
  else
    {
      gimp_subject_result_free (result);
      gimp_async_abort (async);
    }
}

static void
stop_network (GimpCancelable                   *cancelable,
              std::shared_ptr<Ort::RunOptions> *options)
{
  try
    {
      (*options)->SetTerminate ();
    }
  catch (const std::exception &e)
    {
      g_printerr ("Select Subject: %s\n", e.what ());
    }
}

#endif /* HAVE_ONNXRUNTIME */


/*  public functions  */

gboolean
gimp_subject_finder_is_supported (void)
{
  return gimp_onnx_init ();
}

gchar *
gimp_subject_finder_get_place (void)
{
  return g_build_filename (g_get_user_data_dir (), "GIMPCraft", "models",
                           GIMP_SUBJECT_MODEL_FILE, NULL);
}

/*  Its checksum was compared when it got this name  */
gchar *
gimp_subject_finder_get_model (void)
{
  gchar    *path = gimp_subject_finder_get_place ();
  GStatBuf  info;

  if (g_stat (path, &info) == 0 && info.st_size == GIMP_SUBJECT_MODEL_SIZE)
    return path;

  g_free (path);

  return NULL;
}

static GimpAsync *
start (GeglBuffer  *colors,
       GeglBuffer  *guide,
       const gchar *model,
       gboolean     first,
       gboolean     fine,
       gint        *percent)
{
#ifdef HAVE_ONNXRUNTIME
  auto       job = std::make_shared<Job> ();
  GimpAsync *async;

  /*  the user may go on painting. Copies share what is not changed  */
  job->colors  = gegl_buffer_dup (colors);
  job->guide   = guide ? gegl_buffer_dup (guide) : NULL;
  job->model   = g_strdup (model);
  job->first   = first;
  job->fine    = fine;
  job->percent = percent;
  job->options = std::make_shared<Ort::RunOptions> ();

  /*  It uses all processors, also after the user went on. What is drawn on the
   *  screen comes first then, and if there is nothing else it is as fast as before.
   */
  async = gimp_parallel_run_async_independent_full (
    BACKGROUND_PRIORITY,
    [job] (GimpAsync *async)
    {
      find_in_thread (async, *job);
    });

  g_signal_connect_data (async, "cancel",
                         G_CALLBACK (stop_network),
                         new std::shared_ptr<Ort::RunOptions> (job->options),
                         [] (gpointer data, GClosure *closure)
                         {
                           delete (std::shared_ptr<Ort::RunOptions> *) data;
                         },
                         (GConnectFlags) 0);

  return async;
#else
  return NULL;
#endif
}

/**
 * gimp_subject_finder_find_async:
 * @colors: the image
 * @guide:  (nullable): a rough mask of the object to find, with the extent of
 *          @colors. %NULL finds the main subject of the image
 * @model:  the file name of the model
 * @fine:   whether to look at the edges once more in parts, for thin things in
 *          large images. Takes several times as long
 * @percent: (nullable): how much is done, or 0 as long as this isn't known. Read
 *          it with g_atomic_int_get(). It must stay valid until the #GimpAsync
 *          has stopped
 *
 * Only call this if gimp_subject_finder_is_supported().
 *
 * Returns: (transfer full): a #GimpAsync, which is aborted if it is canceled
 *          and gives a #GimpSubjectResult otherwise.
 **/
GimpAsync *
gimp_subject_finder_find_async (GeglBuffer  *colors,
                                GeglBuffer  *guide,
                                const gchar *model,
                                gboolean     fine,
                                gint        *percent)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (guide == NULL || GEGL_IS_BUFFER (guide), NULL);
  g_return_val_if_fail (model != NULL, NULL);
  g_return_val_if_fail (gimp_subject_finder_is_supported (), NULL);

  return start (colors, guide, model, FALSE, fine, percent);
}

gboolean
gimp_subject_finder_is_same (GeglBuffer *a,
                             GeglBuffer *b,
                             gint        b_x,
                             gint        b_y)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (a);
  const Babl          *format = babl_format ("Y float");
  const gint           size   = 160;
  gdouble              both   = 0.0;
  gdouble              all    = 0.0;

  g_return_val_if_fail (GEGL_IS_BUFFER (a), FALSE);
  g_return_val_if_fail (GEGL_IS_BUFFER (b), FALSE);

  /*  every hundredth line is enough to see that  */
  std::vector<gfloat> line_a (extent->width);
  std::vector<gfloat> line_b (extent->width);

  for (gint i = 0; i < MIN (size, extent->height); i++)
    {
      const gint y = extent->y + (gint) ((gint64) i * extent->height /
                                         MIN (size, extent->height));

      gegl_buffer_get (a, GEGL_RECTANGLE (extent->x, y, extent->width, 1), 1.0,
                       format, line_a.data (), GEGL_AUTO_ROWSTRIDE,
                       GEGL_ABYSS_NONE);
      gegl_buffer_get (b,
                       GEGL_RECTANGLE (extent->x + b_x, y + b_y, extent->width, 1),
                       1.0, format, line_b.data (), GEGL_AUTO_ROWSTRIDE,
                       GEGL_ABYSS_NONE);

      for (gint x = 0; x < extent->width; x++)
        {
          both += MIN (line_a[x], line_b[x]);
          all  += MAX (line_a[x], line_b[x]);
        }
    }

  return all > 0.0 && both / all > 0.75;
}

/**
 * gimp_subject_finder_find_first_async:
 * @colors: the image
 * @model:  the file name of the model
 * @fine:   what gimp_subject_finder_find_async() would be called with
 *
 * Finds the main subject at once if it is clear, see gimpsubjectguess.c, and
 * otherwise with one look at the whole image. That is remembered, so
 * it takes no time when it is called again, and gimp_subject_finder_find_async()
 * goes on from there. The "better" of the result is %TRUE if that would find more
 * detail.
 *
 * Returns: (transfer full): like gimp_subject_finder_find_async()
 **/
GimpAsync *
gimp_subject_finder_find_first_async (GeglBuffer  *colors,
                                      const gchar *model,
                                      gboolean     fine)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (model != NULL, NULL);
  g_return_val_if_fail (gimp_subject_finder_is_supported (), NULL);

  return start (colors, NULL, model, TRUE, fine, NULL);
}

void
gimp_subject_result_free (GimpSubjectResult *result)
{
  if (result)
    {
      g_clear_object (&result->mask);
      g_free (result->message);
      g_free (result);
    }
}
