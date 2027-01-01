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

/* gimptextfinder.cc — Finds and reads the texts in a picture.
 *
 * exports: see gimptextfinder.h
 * used_by: see gimptextfinder.h
 * related: app/core/gimpfacefinder.cc uses networks in the same way
 * rules:   see gimptextfinder.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | editable pictures | created
 */

/* The first network says for every pixel if it is inside of a line of text. The
 * smallest box around each such area, made a little larger, is a line. The
 * second one goes along the line and says which letter is at each place.
 */

#include "config.h"

#include <algorithm>
#include <mutex>
#include <cmath>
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

#include "gimponnx.h"
#include "gimptextfinder.h"
}


#ifdef HAVE_ONNXRUNTIME

#define FIND_SIZE   1280    /* pixels of the longer side, a multiple of 32    */
#define FIND_LEVEL  0.3f    /* more than this is inside of a line             */
#define FIND_SCORE  0.5f
#define FIND_GROW   1.6f    /* the areas are smaller than the letters         */
#define READ_HEIGHT 48
#define READ_MAX    2400    /* pixels, a line can't be longer                 */
#define MAX_LINES   120

typedef std::vector<gfloat> FloatVector;

/*  Other files have types with the same names, the linker must not mix them  */
namespace
{

struct Point
{
  gdouble x, y;
};

struct Network
{
  Ort::Env                 env    { ORT_LOGGING_LEVEL_ERROR, "gimp" };
  Ort::Session             finder { nullptr };
  Ort::Session             reader { nullptr };
  std::vector<std::string> letters;    /*  the first one is "nothing"  */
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
      Network                         *n = new Network;
      Ort::AllocatorWithDefaultOptions allocator;

      n->finder = load_model (n->env, "text-detector.onnx");
      n->reader = load_model (n->env, "text-reader.onnx");

      auto letters = n->reader.GetModelMetadata ().LookupCustomMetadataMapAllocated ("character",
                                                                                     allocator);
      if (! letters)
        throw std::runtime_error ("the letters are missing");

      n->letters.push_back ("");

      for (const gchar *p = letters.get (); ; )
        {
          const gchar *end = strchr (p, '\n');

          if (! end)
            {
              n->letters.push_back (p);
              break;
            }

          n->letters.push_back (std::string (p, end - p));
          p = end + 1;
        }

      network = n;
    }
  catch (const std::exception &e)
    {
      g_printerr ("Text finder: %s\n", e.what ());
    }

  return network;
}

/*  The first output, of the size @shape  */
static FloatVector
run (Ort::Session         &session,
     FloatVector          &input,
     gint                  width,
     gint                  height,
     std::vector<int64_t> &shape)
{
  Ort::MemoryInfo                  info = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator,
                                                                      OrtMemTypeDefault);
  Ort::AllocatorWithDefaultOptions allocator;
  const int64_t                    in_shape[4] = { 1, 3, height, width };
  auto                             in_name     = session.GetInputNameAllocated (0, allocator);
  auto                             out_name    = session.GetOutputNameAllocated (0, allocator);
  const char                      *in_names[]  = { in_name.get () };
  const char                      *out_names[] = { out_name.get () };

  Ort::Value tensor = Ort::Value::CreateTensor<gfloat> (info,
                                                        input.data (), input.size (),
                                                        in_shape, 4);
  auto outputs = session.Run (Ort::RunOptions { nullptr },
                              in_names, &tensor, 1, out_names, 1);
  auto type    = outputs[0].GetTensorTypeAndShapeInfo ();

  shape = type.GetShape ();

  const gfloat *data = outputs[0].GetTensorData<gfloat> ();

  return FloatVector (data, data + type.GetElementCount ());
}

/*  Both networks want blue first, from -1 to 1. What is transparent is gray  */
static inline void
set_input (FloatVector  &input,
           gsize         n,
           gsize         i,
           const gfloat *p)
{
  const gfloat a = CLAMP (p[3], 0.0f, 1.0f);

  for (gint c = 0; c < 3; c++)
    input[(2 - c) * n + i] = (CLAMP (p[c], 0.0f, 1.0f) * 2.0f - 1.0f) * a;
}

static gdouble
cross (const Point &o,
       const Point &a,
       const Point &b)
{
  return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

/*  The smallest box around the points, one of its sides is one of the hull  */
static GimpTextLine
get_box (std::vector<Point> &points)
{
  GimpTextLine       best = { 0.0, };
  std::vector<Point> hull;
  gdouble            smallest = G_MAXDOUBLE;

  std::sort (points.begin (), points.end (),
             [] (const Point &a, const Point &b)
             { return a.x < b.x || (a.x == b.x && a.y < b.y); });

  for (gint pass = 0; pass < 2; pass++)
    {
      const gsize start = hull.size ();

      for (const Point &p : points)
        {
          while (hull.size () >= start + 2 &&
                 cross (hull[hull.size () - 2], hull.back (), p) <= 0.0)
            hull.pop_back ();
          hull.push_back (p);
        }

      hull.pop_back ();
      std::reverse (points.begin (), points.end ());
    }

  for (gsize i = 0; i < hull.size (); i++)
    {
      const Point  &a     = hull[i];
      const Point  &b     = hull[(i + 1) % hull.size ()];
      const gdouble size  = MAX (hypot (b.x - a.x, b.y - a.y), 1e-9);
      const gdouble ux    = (b.x - a.x) / size;
      const gdouble uy    = (b.y - a.y) / size;
      gdouble       u1    =  G_MAXDOUBLE, v1 =  G_MAXDOUBLE;
      gdouble       u2    = -G_MAXDOUBLE, v2 = -G_MAXDOUBLE;

      for (const Point &p : hull)
        {
          const gdouble u =  p.x * ux + p.y * uy;
          const gdouble v = -p.x * uy + p.y * ux;

          u1 = MIN (u1, u);
          u2 = MAX (u2, u);
          v1 = MIN (v1, v);
          v2 = MAX (v2, v);
        }

      if ((u2 - u1) * (v2 - v1) < smallest)
        {
          const gdouble u = (u1 + u2) / 2.0;
          const gdouble v = (v1 + v2) / 2.0;

          smallest    = (u2 - u1) * (v2 - v1);
          best.x      = u * ux - v * uy;
          best.y      = u * uy + v * ux;
          best.width  = u2 - u1;
          best.height = v2 - v1;
          best.angle  = gimp_rad_to_deg (atan2 (uy, ux));
        }
    }

  if (best.width < best.height)
    {
      std::swap (best.width, best.height);
      best.angle += 90.0;
    }

  while (best.angle > 90.0)
    best.angle -= 180.0;
  while (best.angle <= -90.0)
    best.angle += 180.0;

  return best;
}

static std::vector<GimpTextLine>
find_lines (Network    *network,
            GeglBuffer *picture)
{
  const GeglRectangle       *extent = gegl_buffer_get_extent (picture);
  const gdouble              scale  = MIN (1.0, (gdouble) FIND_SIZE /
                                                MAX (extent->width, extent->height));
  const gint                 width  = MAX (1, (gint) RINT (extent->width  * scale / 32.0)) * 32;
  const gint                 height = MAX (1, (gint) RINT (extent->height * scale / 32.0)) * 32;
  const gdouble              sx     = (gdouble) extent->width  / width;
  const gdouble              sy     = (gdouble) extent->height / height;
  const gsize                n      = (gsize) width * height;
  std::vector<GimpTextLine>  lines;
  std::vector<int64_t>       shape;
  FloatVector                input (3 * n);
  FloatVector                row;
  GeglSampler               *sampler;

  /*  the mean of what becomes one pixel  */
  sampler = gegl_buffer_sampler_new_at_level (picture, babl_format ("R'G'B'A float"),
                                              GEGL_SAMPLER_LINEAR, 0);

  for (gint y = 0; y < height; y++)
    for (gint x = 0; x < width; x++)
      {
        const gint steps = CLAMP ((gint) ceil (MAX (sx, sy)), 1, 4);
        gfloat     sum[4] = { 0.0f, };

        for (gint j = 0; j < steps; j++)
          for (gint i = 0; i < steps; i++)
            {
              gfloat p[4];

              gegl_sampler_get (sampler,
                                extent->x + (x + (i + 0.5) / steps) * sx,
                                extent->y + (y + (j + 0.5) / steps) * sy,
                                NULL, p, GEGL_ABYSS_CLAMP);
              for (gint c = 0; c < 4; c++)
                sum[c] += p[c] / (steps * steps);
            }

        set_input (input, n, (gsize) y * width + x, sum);
      }

  g_object_unref (sampler);

  FloatVector inside = run (network->finder, input, width, height, shape);

  if (inside.size () != n)
    throw std::runtime_error ("wrong size of the areas");

  std::vector<gchar> seen (n, 0);
  std::vector<gint>  todo;

  for (gsize start = 0; start < n; start++)
    {
      std::vector<Point> points;
      gdouble            sum   = 0.0;
      gint               count = 0;

      if (seen[start] || inside[start] <= FIND_LEVEL)
        continue;

      seen[start] = 1;
      todo.assign (1, (gint) start);

      while (! todo.empty ())
        {
          const gint i = todo.back ();
          const gint x = i % width;
          const gint y = i / width;

          todo.pop_back ();
          sum += inside[i];
          count++;

          /*  all four corners of the pixel, in the size of the picture  */
          for (gint k = 0; k < 4; k++)
            points.push_back ({ (x + k % 2) * sx, (y + k / 2) * sy });

          for (gint dy = -1; dy <= 1; dy++)
            for (gint dx = -1; dx <= 1; dx++)
              if (x + dx >= 0 && x + dx < width && y + dy >= 0 && y + dy < height)
                {
                  const gint other = i + dy * width + dx;

                  if (! seen[other] && inside[other] > FIND_LEVEL)
                    {
                      seen[other] = 1;
                      todo.push_back (other);
                    }
                }
        }

      if (sum / count < FIND_SCORE || count < 12)
        continue;

      GimpTextLine line = get_box (points);

      if (line.height < 3.0 * sy)
        continue;

      const gdouble grow = (line.width * line.height * FIND_GROW /
                            (2.0 * (line.width + line.height)));

      line.width  += 2.0 * grow;
      line.height += 2.0 * grow;
      line.x      += extent->x;
      line.y      += extent->y;

      lines.push_back (line);

      if (lines.size () == MAX_LINES)
        break;
    }

  return lines;
}

static void
read_line (Network      *network,
           GeglBuffer   *picture,
           GimpTextLine &line)
{
  const gdouble         c      = cos (gimp_deg_to_rad (line.angle));
  const gdouble         s      = sin (gimp_deg_to_rad (line.angle));
  const gint            width  = CLAMP ((gint) ceil (READ_HEIGHT * line.width / line.height),
                                        8, READ_MAX);
  const gdouble         step_x = line.width  / width;
  const gdouble         step_y = line.height / READ_HEIGHT;
  const gsize           n      = (gsize) width * READ_HEIGHT;
  const gint            steps  = CLAMP ((gint) ceil (step_y), 1, 6);
  FloatVector           input (3 * n);
  std::vector<int64_t>  shape;
  std::string           text;
  gdouble               sum   = 0.0;
  gint                  count = 0;
  int64_t               last  = 0;
  GeglSampler          *sampler;

  sampler = gegl_buffer_sampler_new_at_level (picture, babl_format ("R'G'B'A float"),
                                              GEGL_SAMPLER_LINEAR, 0);

  for (gint y = 0; y < READ_HEIGHT; y++)
    for (gint x = 0; x < width; x++)
      {
        gfloat pixel[4] = { 0.0f, };

        for (gint j = 0; j < steps; j++)
          for (gint i = 0; i < steps; i++)
            {
              const gdouble u = (x + (i + 0.5) / steps) * step_x - line.width  / 2.0;
              const gdouble v = (y + (j + 0.5) / steps) * step_y - line.height / 2.0;
              gfloat        p[4];

              gegl_sampler_get (sampler,
                                line.x + u * c - v * s,
                                line.y + u * s + v * c,
                                NULL, p, GEGL_ABYSS_CLAMP);
              for (gint k = 0; k < 4; k++)
                pixel[k] += p[k] / (steps * steps);
            }

        set_input (input, n, (gsize) y * width + x, pixel);
      }

  g_object_unref (sampler);

  FloatVector scores = run (network->reader, input, width, READ_HEIGHT, shape);

  if (shape.size () != 3 || shape[2] <= 1)
    throw std::runtime_error ("wrong size of the letters");

  for (int64_t place = 0; place < shape[1]; place++)
    {
      const gfloat *p    = scores.data () + place * shape[2];
      const int64_t best = std::max_element (p, p + shape[2]) - p;

      /*  the same letter again is one that is wide  */
      if (best != 0 && best != last)
        {
          text  += best < (int64_t) network->letters.size () ? network->letters[best] : " ";
          sum   += p[best];
          count++;
        }

      last = best;
    }

  line.text       = g_strstrip (g_strdup (text.c_str ()));
  line.confidence = count ? sum / count : 0.0;
}

#endif /* HAVE_ONNXRUNTIME */


static void
text_line_free (gpointer data)
{
  GimpTextLine *line = (GimpTextLine *) data;

  g_free (line->text);
  g_free (line);
}


/*  public functions  */

gboolean
gimp_text_finder_is_available (void)
{
#ifdef HAVE_ONNXRUNTIME
  return get_network () != NULL;
#else
  return FALSE;
#endif
}

GPtrArray *
gimp_text_finder_find (GeglBuffer *picture)
{
  GPtrArray *result = g_ptr_array_new_with_free_func (text_line_free);

  g_return_val_if_fail (GEGL_IS_BUFFER (picture), result);

#ifdef HAVE_ONNXRUNTIME
  Network *network = get_network ();

  if (network && ! gegl_rectangle_is_empty (gegl_buffer_get_extent (picture)))
    {
      try
        {
          std::vector<GimpTextLine> lines = find_lines (network, picture);

          std::stable_sort (lines.begin (), lines.end (),
                            [] (const GimpTextLine &a, const GimpTextLine &b)
                            { return a.y < b.y; });

          for (GimpTextLine &line : lines)
            {
              read_line (network, picture, line);

              if (line.text[0])
                g_ptr_array_add (result, g_memdup2 (&line, sizeof (line)));
              else
                g_free (line.text);
            }
        }
      catch (const std::exception &e)
        {
          g_printerr ("Text finder: %s\n", e.what ());
        }
    }
#endif

  return result;
}

gboolean
gimp_text_finder_read (GeglBuffer   *picture,
                       GimpTextLine *line)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (picture), FALSE);
  g_return_val_if_fail (line != NULL, FALSE);

  line->text = NULL;

#ifdef HAVE_ONNXRUNTIME
  Network *network = get_network ();

  if (network && line->width >= 2.0 && line->height >= 2.0)
    {
      try
        {
          read_line (network, picture, *line);
        }
      catch (const std::exception &e)
        {
          g_printerr ("Text finder: %s\n", e.what ());
        }
    }
#endif

  return line->text && line->text[0];
}
