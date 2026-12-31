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

/* gimpfacefinder.cc — Finds faces in photos, and where everything in them is.
 *
 * exports: gimp_face_finder_is_available(), gimp_face_finder_find()
 * used_by: app/core/gimpimage-faces.c
 * related: app/core/gimponnx.cc
 *          data/models/README.md — where the two networks come from
 * rules:   photos must be made smaller by averaging. With anything else faces
 *          are not found in pixelated photos
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | face effects | created
 */

/* YuNet finds boxes around faces, in the whole photo. The face mesh of MediaPipe
 * then finds 468 points in each, and tells if it really is a face.
 */

#include "config.h"

#include <algorithm>
#include <mutex>
#include <cmath>
#include <map>
#include <stdexcept>
#include <string>
#include <string.h>
#include <vector>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#ifdef HAVE_ONNXRUNTIME
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
#endif

extern "C"
{
#include "core-types.h"

#include "gimpfacefinder.h"
#include "gimponnx.h"
}


#ifdef HAVE_ONNXRUNTIME

#define DETECT_SIZE  640     /* pixels, what YuNet sees                       */
#define DETECT_SCORE 0.6f
#define ANIMAL_SCORE 0.42f   /* it was made for people                        */
#define OVERLAP      0.3f    /* more than this is the same face               */
#define MESH_SIZE    192     /* pixels, what the face mesh sees               */
#define MESH_SCALE   1.5f    /* of the box around the face                    */
#define MIN_SIZE     24.0f   /* pixels, there is nothing to change in smaller */

typedef std::vector<gfloat> FloatVector;

/*  Other files have types with the same names, the linker must not mix them  */
namespace
{

/*  R'G'B', 0..1  */
struct Picture
{
  gint        width  = 0;
  gint        height = 0;
  FloatVector pixels;
};

struct Box
{
  gfloat score;
  gfloat x, y, width, height;
  gfloat eyes[2][2];
  gfloat mouth[2][2];             /*  its corners, the left one is first  */
};

struct Network
{
  Ort::Env     env      { ORT_LOGGING_LEVEL_ERROR, "gimp" };
  Ort::Session detector { nullptr };
  Ort::Session mesh     { nullptr };
};

}


/*  private functions  */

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
  static std::mutex           lock;
  std::lock_guard<std::mutex> guard (lock);

  if (tried)
    return network;

  tried = TRUE;

  if (! gimp_onnx_init ())
    return NULL;

  try
    {
      Network *n = new Network;

      n->detector = load_model (n->env, "face-detector.onnx");
      n->mesh     = load_model (n->env, "face-mesh.onnx");

      network = n;
    }
  catch (const std::exception &e)
    {
      g_printerr ("Face finder: %s\n", e.what ());
    }

  return network;
}

/*  The part of the photo, made smaller by averaging if @width and @height are
 *  smaller than it. Reads a few rows at a time, photos can be very large.
 */
static Picture
read_part (GeglBuffer          *photo,
           const GeglRectangle &part,
           gint                 width,
           gint                 height)
{
  const gint    ROWS   = 32;
  const Babl   *format = babl_format ("R'G'B'A float");
  const gdouble sx     = (gdouble) part.width  / width;
  const gdouble sy     = (gdouble) part.height / height;
  Picture       result;

  result.width  = width;
  result.height = height;
  result.pixels.assign ((gsize) width * height * 3, 0.0f);

  /*  every row of the result has its own rows of the photo  */
  gegl_parallel_distribute_range (
    height, 65536.0 / (part.width * MAX (1.0, sy)),
    [&] (gint offset, gint size)
    {
      const gint  first = CLAMP ((gint) floor (offset * sy), 0, part.height - 1);
      const gint  last  = CLAMP ((gint) ceil ((offset + size) * sy),
                                 first + 1, part.height);
      FloatVector rows ((gsize) part.width * ROWS * 4);
      FloatVector line ((gsize) width * 3);
      FloatVector weights ((gsize) height);

      for (gint top = first; top < last; top += ROWS)
        {
          const gint n = MIN (ROWS, last - top);

          gegl_buffer_get (photo,
                           GEGL_RECTANGLE (part.x, part.y + top, part.width, n),
                           1.0, format, rows.data (),
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

          for (gint r = 0; r < n; r++)
            {
              const gfloat *in = rows.data () + (gsize) r * part.width * 4;
              const gint    y  = top + r;

              for (gint x = 0; x < width; x++)
                {
                  const gdouble low  = x * sx;
                  const gdouble high = low + sx;
                  gfloat        sum[3] = { 0.0f, 0.0f, 0.0f };

                  for (gint i = (gint) low; i < part.width && i < high; i++)
                    {
                      const gfloat *p = in + 4 * i;
                      const gfloat  w = (MIN (high, i + 1.0) -
                                         MAX (low, (gdouble) i)) / sx;
                      const gfloat  a = CLAMP (p[3], 0.0f, 1.0f);

                      /*  what was cut out is gray  */
                      for (gint c = 0; c < 3; c++)
                        sum[c] += w * (CLAMP (p[c], 0.0f, 1.0f) * a +
                                       0.5f * (1.0f - a));
                    }

                  for (gint c = 0; c < 3; c++)
                    line[3 * x + c] = sum[c];
                }

              for (gint o = MAX (offset, (gint) (y / sy));
                   o < offset + size && o * sy < y + 1.0; o++)
                {
                  const gfloat  w   = (MIN ((o + 1) * sy, y + 1.0) -
                                       MAX (o * sy, (gdouble) y));
                  gfloat       *out = (result.pixels.data () +
                                       (gsize) o * width * 3);

                  if (w <= 0.0f)
                    continue;

                  weights[o] += w;
                  for (gint i = 0; i < width * 3; i++)
                    out[i] += w * line[i];
                }
            }
        }

      for (gint y = offset; y < offset + size; y++)
        for (gint i = 0; i < width * 3; i++)
          result.pixels[(gsize) y * width * 3 + i] /= MAX (weights[y], 1e-6f);
    });

  return result;
}

static void
get_pixel (const Picture &picture,
           gfloat         x,
           gfloat         y,
           gfloat        *rgb)
{
  x = CLAMP (x - 0.5f, 0.0f, picture.width  - 1.0f);
  y = CLAMP (y - 0.5f, 0.0f, picture.height - 1.0f);

  const gint    x0 = (gint) x;
  const gint    y0 = (gint) y;
  const gint    x1 = MIN (x0 + 1, picture.width  - 1);
  const gint    y1 = MIN (y0 + 1, picture.height - 1);
  const gfloat  fx = x - x0;
  const gfloat  fy = y - y0;
  const gfloat *p  = picture.pixels.data ();

  for (gint c = 0; c < 3; c++)
    {
      auto at = [&] (gint px, gint py)
        {
          return p[((gsize) py * picture.width + px) * 3 + c];
        };

      rgb[c] = (at (x0, y0) * (1.0f - fx) + at (x1, y0) * fx) * (1.0f - fy) +
               (at (x0, y1) * (1.0f - fx) + at (x1, y1) * fx) * fy;
    }
}

/*  Softens the squares of pixelated photos  */
static void
blur (Picture &picture,
      gfloat   sigma)
{
  const gint  radius = (gint) ceilf (sigma * 2.5f);
  FloatVector kernel;
  gfloat      sum = 0.0f;

  for (gint i = -radius; i <= radius; i++)
    {
      kernel.push_back (expf (-0.5f * i * i / (sigma * sigma)));
      sum += kernel.back ();
    }

  for (gint axis = 0; axis < 2; axis++)
    {
      FloatVector from = picture.pixels;

      gegl_parallel_distribute_range (
        picture.height, 16.0,
        [&] (gint offset, gint size)
        {
          for (gint y = offset; y < offset + size; y++)
            for (gint x = 0; x < picture.width; x++)
              for (gint c = 0; c < 3; c++)
                {
                  gfloat value = 0.0f;

                  for (gint i = -radius; i <= radius; i++)
                    {
                      const gint px = axis ? x : CLAMP (x + i, 0, picture.width  - 1);
                      const gint py = axis ? CLAMP (y + i, 0, picture.height - 1) : y;

                      value += kernel[i + radius] *
                               from[((gsize) py * picture.width + px) * 3 + c];
                    }

                  picture.pixels[((gsize) y * picture.width + x) * 3 + c] = value / sum;
                }
        });
    }
}

static std::map<std::string, Ort::Value>
run (Ort::Session &session,
     FloatVector  &input,
     gint          size)
{
  Ort::MemoryInfo                info  = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator,
                                                                     OrtMemTypeDefault);
  Ort::AllocatorWithDefaultOptions allocator;
  const gint64                   shape[4] = { 1, 3, size, size };
  Ort::AllocatedStringPtr        name  = session.GetInputNameAllocated (0, allocator);
  const char                    *names[1] = { name.get () };
  std::vector<std::string>       output_names;
  std::vector<const char *>      wanted;
  std::map<std::string, Ort::Value> result;

  for (gsize i = 0; i < session.GetOutputCount (); i++)
    output_names.push_back (session.GetOutputNameAllocated (i, allocator).get ());
  for (auto &output : output_names)
    wanted.push_back (output.c_str ());

  Ort::Value tensor = Ort::Value::CreateTensor<gfloat> (info,
                                                        input.data (), input.size (),
                                                        shape, 4);
  std::vector<Ort::Value> outputs = session.Run (Ort::RunOptions { nullptr },
                                                 names, &tensor, 1,
                                                 wanted.data (), wanted.size ());

  for (gsize i = 0; i < outputs.size (); i++)
    result.emplace (output_names[i], std::move (outputs[i]));

  return result;
}

static const gfloat *
get_output (std::map<std::string, Ort::Value> &outputs,
            const std::string                 &name,
            gsize                              size)
{
  auto found = outputs.find (name);

  if (found == outputs.end () ||
      found->second.GetTensorTypeAndShapeInfo ().GetElementCount () != size)
    throw std::runtime_error ("wrong output " + name);

  return found->second.GetTensorData<gfloat> ();
}

/*  @scale is what the coordinates of @picture are multiplied with  */
static void
detect (Network          *network,
        const Picture    &picture,
        gfloat            scale,
        std::vector<Box> &boxes,
        gfloat            min_score = DETECT_SCORE)
{
  FloatVector input ((gsize) 3 * DETECT_SIZE * DETECT_SIZE);

  /*  blue is first, and values go to 255  */
  for (gint y = 0; y < MIN (picture.height, DETECT_SIZE); y++)
    for (gint x = 0; x < MIN (picture.width, DETECT_SIZE); x++)
      for (gint c = 0; c < 3; c++)
        input[((gsize) (2 - c) * DETECT_SIZE + y) * DETECT_SIZE + x] =
          255.0f * picture.pixels[((gsize) y * picture.width + x) * 3 + c];

  auto outputs = run (network->detector, input, DETECT_SIZE);

  for (gint stride = 8; stride <= 32; stride *= 2)
    {
      const std::string end  = "_" + std::to_string (stride);
      const gint        n    = DETECT_SIZE / stride;
      const gfloat     *cls  = get_output (outputs, "cls"  + end, n * n);
      const gfloat     *obj  = get_output (outputs, "obj"  + end, n * n);
      const gfloat     *bbox = get_output (outputs, "bbox" + end, 4 * n * n);
      const gfloat     *kps  = get_output (outputs, "kps"  + end, 10 * n * n);

      for (gint i = 0; i < n * n; i++)
        {
          const gfloat  score = sqrtf (CLAMP (cls[i], 0.0f, 1.0f) *
                                       CLAMP (obj[i], 0.0f, 1.0f));
          const gfloat  unit  = stride * scale;
          const gint    row   = i / n;
          const gint    col   = i % n;
          const gfloat *b     = bbox + 4 * i;
          const gfloat *k     = kps  + 10 * i;
          Box           box;

          if (! (score > min_score))
            continue;

          box.score  = score;
          box.width  = expf (b[2]) * unit;
          box.height = expf (b[3]) * unit;
          box.x      = (col + b[0]) * unit - box.width  / 2.0f;
          box.y      = (row + b[1]) * unit - box.height / 2.0f;

          for (gint eye = 0; eye < 2; eye++)
            {
              box.eyes[eye][0] = (k[2 * eye]     + col) * unit;
              box.eyes[eye][1] = (k[2 * eye + 1] + row) * unit;
              box.mouth[eye][0] = (k[2 * eye + 6] + col) * unit;
              box.mouth[eye][1] = (k[2 * eye + 7] + row) * unit;
            }

          boxes.push_back (box);
        }
    }
}

static gfloat
get_overlap (const Box &a,
             const Box &b)
{
  const gfloat w = MIN (a.x + a.width,  b.x + b.width)  - MAX (a.x, b.x);
  const gfloat h = MIN (a.y + a.height, b.y + b.height) - MAX (a.y, b.y);
  gfloat       both;

  if (w <= 0.0f || h <= 0.0f)
    return 0.0f;

  both = w * h;

  return both / (a.width * a.height + b.width * b.height - both);
}

/*  The points of the mesh which the first ones of output_left_eye and
 *  output_right_eye are
 */
#define EYE_POINTS 32

static const gint eye_points[2][EYE_POINTS] =
{
  { 33, 7, 163, 144, 145, 153, 154, 155, 133, 246, 161, 160, 159, 158, 157, 173,
    130, 25, 110, 24, 23, 22, 26, 112, 243, 247, 30, 29, 27, 28, 56, 190 },
  { 263, 249, 390, 373, 374, 380, 381, 382, 362, 466, 388, 387, 386, 385, 384, 398,
    359, 255, 339, 254, 253, 252, 256, 341, 463, 467, 260, 259, 257, 258, 286, 414 }
};

/*  The box around the points, for a second look. The first box comes from another
 *  network, and the points are exact only when the face is where this one expects
 *  it
 */
static Box
get_box (const GimpFace &face)
{
  const gfloat *left   = face.points[33];
  const gfloat *right  = face.points[263];
  const gfloat  angle  = atan2f (right[1] - left[1], right[0] - left[0]);
  const gfloat  dx     = cosf (angle);
  const gfloat  dy     = sinf (angle);
  gfloat        min[2] = {  G_MAXFLOAT,  G_MAXFLOAT };
  gfloat        max[2] = { -G_MAXFLOAT, -G_MAXFLOAT };
  Box           box    = {};

  for (gint i = 0; i < GIMP_FACE_N_POINTS; i++)
    {
      const gfloat u = face.points[i][0] * dx + face.points[i][1] * dy;
      const gfloat v = face.points[i][1] * dx - face.points[i][0] * dy;

      min[0] = MIN (min[0], u);
      max[0] = MAX (max[0], u);
      min[1] = MIN (min[1], v);
      max[1] = MAX (max[1], v);
    }

  const gfloat u = (min[0] + max[0]) / 2.0f;
  const gfloat v = (min[1] + max[1]) / 2.0f;

  box.width  = max[0] - min[0];
  box.height = max[1] - min[1];
  box.x      = u * dx - v * dy - box.width  / 2.0f;
  box.y      = u * dy + v * dx - box.height / 2.0f;

  for (gint c = 0; c < 2; c++)
    {
      box.eyes[0][c] = left[c];
      box.eyes[1][c] = right[c];
    }

  return box;
}

static gboolean
find_points (Network             *network,
             GeglBuffer          *photo,
             const GeglRectangle &extent,
             const Box           &box,
             GimpFace            *face)
{
  const gfloat  size  = MAX (box.width, box.height) * MESH_SCALE;
  const gfloat  angle = atan2f (box.eyes[1][1] - box.eyes[0][1],
                                box.eyes[1][0] - box.eyes[0][0]);
  const gfloat  dx    = cosf (angle);
  const gfloat  dy    = sinf (angle);
  const gfloat  cx    = box.x + box.width  / 2.0f;
  const gfloat  cy    = box.y + box.height / 2.0f;
  const gint    reach = (gint) ceilf (size * 0.5f * (fabsf (dx) + fabsf (dy))) + 1;
  FloatVector   input ((gsize) 3 * MESH_SIZE * MESH_SIZE);
  GeglRectangle part  = { (gint) floorf (cx) - reach, (gint) floorf (cy) - reach,
                          2 * reach + 1, 2 * reach + 1 };
  gfloat        scale;

  if (! gegl_rectangle_intersect (&part, &part, &extent) ||
      part.width < 4 || part.height < 4)
    return FALSE;

  scale = MIN (1.0f, MESH_SIZE / size);

  const gint    width   = MAX (4, (gint) lrintf (part.width  * scale));
  const gint    height  = MAX (4, (gint) lrintf (part.height * scale));
  const Picture picture = read_part (photo, part, width, height);

  for (gint y = 0; y < MESH_SIZE; y++)
    for (gint x = 0; x < MESH_SIZE; x++)
      {
        const gfloat u = ((x + 0.5f) / MESH_SIZE - 0.5f) * size;
        const gfloat v = ((y + 0.5f) / MESH_SIZE - 0.5f) * size;
        gfloat       rgb[3];

        get_pixel (picture,
                   (cx + u * dx - v * dy - part.x) * width  / part.width,
                   (cy + u * dy + v * dx - part.y) * height / part.height,
                   rgb);

        for (gint c = 0; c < 3; c++)
          input[((gsize) c * MESH_SIZE + y) * MESH_SIZE + x] = rgb[c];
      }

  auto          outputs = run (network->mesh, input, MESH_SIZE);
  const gfloat *flag    = get_output (outputs, "conv_faceflag", 1);
  const gfloat *points  = get_output (outputs, "output_mesh_identity",
                                      3 * GIMP_FACE_N_POINTS);
  const gfloat *iris[2] = { get_output (outputs, "output_left_iris",  10),
                            get_output (outputs, "output_right_iris", 10) };

  /*  more than one half, after the sigmoid  */
  if (! (flag[0] > 0.0f))
    return FALSE;

  auto to_photo = [&] (gfloat x, gfloat y, gfloat *out)
    {
      const gfloat u = ((x + 0.5f) / MESH_SIZE - 0.5f) * size;
      const gfloat v = ((y + 0.5f) / MESH_SIZE - 0.5f) * size;

      out[0] = cx + u * dx - v * dy;
      out[1] = cy + u * dy + v * dx;
    };

  for (gint i = 0; i < GIMP_FACE_N_POINTS; i++)
    to_photo (points[3 * i], points[3 * i + 1], face->points[i]);

  /*  the network looks at the eyes again, more exactly  */
  for (gint eye = 0; eye < 2; eye++)
    {
      const gfloat *fine = get_output (outputs, eye ? "output_right_eye" :
                                                      "output_left_eye", 142);
      gint          side = 0;

      if (hypotf (fine[0] - points[3 * eye_points[1][0]],
                  fine[1] - points[3 * eye_points[1][0] + 1]) <
          hypotf (fine[0] - points[3 * eye_points[0][0]],
                  fine[1] - points[3 * eye_points[0][0] + 1]))
        side = 1;

      for (gint i = 0; i < EYE_POINTS; i++)
        to_photo (fine[2 * i], fine[2 * i + 1], face->points[eye_points[side][i]]);
    }

  /*  "left" can be the one of the person  */
  {
    auto         middle = [&] (gint eye, gint axis)
      {
        gfloat sum = 0.0f;

        for (gint i = 0; i < 5; i++)
          sum += iris[eye][2 * i + axis];

        return sum / 5.0f;
      };
    const gint   first = middle (0, 0) <= middle (1, 0) ? 0 : 1;

    to_photo (middle (first, 0),     middle (first, 1),     face->iris[0]);
    to_photo (middle (1 - first, 0), middle (1 - first, 1), face->iris[1]);
  }

  for (gint i = 0; i < GIMP_FACE_N_POINTS; i++)
    if (! std::isfinite (face->points[i][0]) || ! std::isfinite (face->points[i][1]))
      return FALSE;

  return hypotf (face->iris[1][0] - face->iris[0][0],
                 face->iris[1][1] - face->iris[0][1]) > 4.0f;
}

static std::vector<GimpFace>
find_faces (Network    *network,
            GeglBuffer *photo)
{
  const GeglRectangle   extent = *gegl_buffer_get_extent (photo);
  std::vector<GimpFace> faces;
  std::vector<Box>      boxes;
  std::vector<Box>      kept;

  if (extent.width < 16 || extent.height < 16)
    return faces;

  Picture whole;

  /*  all of it, the same without the squares of bad photos, and very near faces  */
  for (gint pass = 0; pass < 3; pass++)
    {
      const gint    size    = pass < 2 ? DETECT_SIZE : DETECT_SIZE / 2;
      const gfloat  scale   = (gfloat) MAX (extent.width, extent.height) / size;
      const gint    width   = CLAMP ((gint) lrintf (extent.width  / scale), 1, size);
      const gint    height  = CLAMP ((gint) lrintf (extent.height / scale), 1, size);
      Picture       picture = (pass == 1 ? whole :
                               read_part (photo, extent, width, height));

      if (pass == 0)
        whole = picture;
      else if (pass == 1)
        blur (picture, 2.5f);

      detect (network, picture, scale, boxes);
    }

  std::stable_sort (boxes.begin (), boxes.end (),
                    [] (const Box &a, const Box &b) { return a.score > b.score; });

  for (const Box &box : boxes)
    if (MIN (box.width, box.height) >= MIN_SIZE &&
        std::all_of (kept.begin (), kept.end (),
                     [&] (const Box &other)
                     { return get_overlap (box, other) < OVERLAP; }))
      kept.push_back (box);

  /*  the largest ones, when it is a crowd  */
  std::stable_sort (kept.begin (), kept.end (),
                    [] (const Box &a, const Box &b)
                    { return a.width * a.height > b.width * b.height; });

  for (Box box : kept)
    {
      GimpFace face;

      box.x          += extent.x;
      box.y          += extent.y;
      box.eyes[0][0] += extent.x;
      box.eyes[1][0] += extent.x;
      box.eyes[0][1] += extent.y;
      box.eyes[1][1] += extent.y;

      if (find_points (network, photo, extent, box, &face))
        {
          GimpFace again;

          if (find_points (network, photo, extent, get_box (face), &again))
            face = again;

          faces.push_back (face);
        }

      if (faces.size () == GIMP_FACE_FINDER_MAX_FACES)
        break;
    }

  std::stable_sort (faces.begin (), faces.end (),
                    [] (const GimpFace &a, const GimpFace &b)
                    { return a.points[1][0] < b.points[1][0]; });

  return faces;
}

/*  The one the network is most sure of, whether it is a person or not  */
static gboolean
find_mouth (Network    *network,
            GeglBuffer *photo,
            gdouble     corners[2][2])
{
  const GeglRectangle extent = *gegl_buffer_get_extent (photo);
  std::vector<Box>    boxes;

  if (extent.width < 16 || extent.height < 16)
    return FALSE;

  /*  smaller is better for a face that fills the photo  */
  for (gint size = DETECT_SIZE; size >= DETECT_SIZE / 4; size /= 2)
    {
      const gfloat scale  = (gfloat) MAX (extent.width, extent.height) / size;
      const gint   width  = CLAMP ((gint) lrintf (extent.width  / scale), 1, size);
      const gint   height = CLAMP ((gint) lrintf (extent.height / scale), 1, size);

      detect (network, read_part (photo, extent, width, height), scale, boxes,
              ANIMAL_SCORE);
    }

  const Box *best = NULL;

  for (const Box &box : boxes)
    if (MIN (box.width, box.height) >= MIN_SIZE && (! best || box.score > best->score))
      best = &box;

  if (! best)
    return FALSE;

  for (gint i = 0; i < 2; i++)
    {
      corners[i][0] = extent.x + best->mouth[i][0];
      corners[i][1] = extent.y + best->mouth[i][1];
    }

  g_debug ("mouth: %.0f,%.0f to %.0f,%.0f, face %.0fx%.0f, sure %.2f",
           corners[0][0], corners[0][1], corners[1][0], corners[1][1],
           best->width, best->height, best->score);

  return corners[1][0] - corners[0][0] > 4.0;
}

#endif /* HAVE_ONNXRUNTIME */


/*  public functions  */

gboolean
gimp_face_finder_is_available (void)
{
#ifdef HAVE_ONNXRUNTIME
  return get_network () != NULL;
#else
  return FALSE;
#endif
}

/**
 * gimp_face_finder_find:
 * @photo: where to look
 *
 * Returns: (transfer full) (element-type GimpFace): the faces, in pixels of
 *          @photo. Empty if there are none.
 **/
GArray *
gimp_face_finder_find (GeglBuffer *photo)
{
  GArray *faces = g_array_new (FALSE, FALSE, sizeof (GimpFace));

  g_return_val_if_fail (GEGL_IS_BUFFER (photo), faces);

#ifdef HAVE_ONNXRUNTIME
  Network *network = get_network ();

  if (network)
    {
      try
        {
          for (const GimpFace &face : find_faces (network, photo))
            g_array_append_val (faces, face);
        }
      catch (const std::exception &e)
        {
          g_printerr ("Face finder: %s\n", e.what ());
        }
    }
#endif

  return faces;
}

/**
 * gimp_face_finder_find_mouth:
 * @photo:   where to look
 * @corners: (out): the left and the right end of the mouth, in pixels of @photo
 *
 * Also for animals, which gimp_face_finder_find() does not find. The place is only
 * a good start then.
 *
 * Returns: %FALSE if there is nothing like a face.
 **/
gboolean
gimp_face_finder_find_mouth (GeglBuffer *photo,
                             gdouble     corners[2][2])
{
  gboolean found = FALSE;

  g_return_val_if_fail (GEGL_IS_BUFFER (photo), FALSE);

#ifdef HAVE_ONNXRUNTIME
  Network *network = get_network ();

  if (network)
    {
      try
        {
          found = find_mouth (network, photo, corners);
        }
      catch (const std::exception &e)
        {
          g_printerr ("Face finder: %s\n", e.what ());
        }
    }
#endif

  return found;
}
