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

/* gimpphotofiller.cc — Fills holes in photos with a neural network.
 *
 * exports: gimp_photo_filler_is_supported(), gimp_photo_filler_fill_async(),
 *          gimp_photo_fill_free()
 * used_by: app/dialogs/remove-object.c
 * related: app/core/gimpfilldetail.h — makes large photos sharp again
 *          app/core/gimpphotodreamer.cc — draws something new, for large holes
 *          app/core/gimpsubjectfinder.cc — works in the same way
 * rules:   everything but gimp_photo_filler_is_supported() may run in a thread,
 *          so nothing here touches a GimpImage
 *          the model has the inputs "image" (R'G'B', 0..1) and "mask" (1 is
 *          what to fill), and gives R'G'B' of 0..255
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | remove people | created
 */

/* The network is LaMa: Suvorov et al., "Resolution-robust Large Mask Inpainting
 * with Fourier Convolutions". It sees 512x512 pixels. Holes which are far from
 * each other are filled one by one, so that it sees each as large as possible.
 */

#include "config.h"

#include <algorithm>
#include <random>
#include <cmath>
#include <memory>
#include <new>
#include <stdexcept>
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

#include "gimp-parallel.h"
#include "gimpasync.h"
#include "gimpcancelable.h"
#include "gimpfilldetail.h"
#include "gimponnx.h"
#include "gimpphotofiller.h"
}

#ifdef HAVE_ONNXRUNTIME
#include "gimponnxkeep.h"
#include "gimpphotodreamer.h"
#endif


#define SIZE          512
#define THRESHOLD     0.15f  /* less selected than this is not in the hole     */
#define GROW          180    /* the hole grows by 1 / GROW of the photo: edges
                              * of a selection leave a rim of the person       */
#define GROW_SMEARED  7      /* and more, in pixels, if the photo is poor        */
#define SURROUNDINGS  0.5    /* what to look at around the hole                */
#define JOIN          0.15   /* holes this close are filled together           */
#define MAX_HOLES     12     /* more than that is filled all at once           */
#define MAX_ISLAND    0.01   /* a gap this small in the hole was missed        */
#define SOFT_EDGE     1.5f   /* pixels                                         */
#define MAX_GRAIN     0.06f  /* more is not grain                              */
#define MATCH         24     /* colors are matched this far from the hole, as a
                              * part of the picture                           */

#define PROGRESS_KEY  "gimp-photo-filler-progress"


#ifdef HAVE_ONNXRUNTIME

typedef std::vector<gfloat> FloatVector;
typedef std::vector<guchar> ByteVector;

/*  Other files have types with the same names, the linker must not mix them  */
namespace
{

struct Job
{
  GeglBuffer                       *photo  = NULL;
  GeglBuffer                       *mask   = NULL;
  gint                              mask_x = 0;
  gint                              mask_y = 0;
  gchar                            *model  = NULL;
  gchar                            *folder = NULL;  /*  to draw something new  */
  std::shared_ptr<gint>             progress;       /*  1/1000, atomic         */
  std::shared_ptr<Ort::RunOptions>  options;

  ~Job ()
  {
    g_clear_object (&photo);
    g_clear_object (&mask);
    g_free (model);
    g_free (folder);
  }
};

}


/*  private functions  */

static GimpPhotoFill *
new_fill (GimpPhotoFillStatus  status,
          GeglBuffer          *pixels,
          const gchar         *message)
{
  GimpPhotoFill *fill = g_new0 (GimpPhotoFill, 1);

  fill->status  = status;
  fill->pixels  = pixels;
  fill->message = g_strdup (message);

  return fill;
}

/*  Grows what is set by a square  */
static void
grow (ByteVector &hole,
      gint        width,
      gint        height,
      gint        radius)
{
  ByteVector line (MAX (width, height));

  for (gint axis = 0; axis < 2; axis++)
    {
      const gint  n     = axis ? height : width;
      const gint  lines = axis ? width : height;
      const gsize step  = axis ? width : 1;
      const gsize next  = axis ? 1 : width;

      for (gint l = 0; l < lines; l++)
        {
          guchar *p    = hole.data () + l * next;
          gint    last = -radius - 1;

          for (gint i = 0; i < n; i++)
            line[i] = p[i * step];

          for (gint i = 0; i < n; i++)
            {
              if (line[i])
                last = i;
              if (i - last <= radius)
                p[i * step] = TRUE;
            }

          last = n + radius;
          for (gint i = n - 1; i >= 0; i--)
            {
              if (line[i])
                last = i;
              if (last - i <= radius)
                p[i * step] = TRUE;
            }
        }
    }
}

/*  Finds what is connected and has the value @value. Calls @found with the
 *  pixels of each.
 */
template <class Found>
static void
for_each_piece (const ByteVector &hole,
                gint              width,
                gint              height,
                guchar            value,
                Found             found)
{
  ByteVector        seen (hole.size ());
  std::vector<gint> piece;

  for (gsize start = 0; start < hole.size (); start++)
    {
      if (seen[start] || (hole[start] != 0) != value)
        continue;

      piece.clear ();
      piece.push_back (start);
      seen[start] = TRUE;

      for (gsize i = 0; i < piece.size (); i++)
        {
          const gint at = piece[i];
          const gint x  = at % width;
          const gint y  = at / width;

          auto visit = [&] (gint other)
            {
              if (! seen[other] && (hole[other] != 0) == value)
                {
                  seen[other] = TRUE;
                  piece.push_back (other);
                }
            };

          if (x > 0)          visit (at - 1);
          if (x < width - 1)  visit (at + 1);
          if (y > 0)          visit (at - width);
          if (y < height - 1) visit (at + width);
        }

      found (piece);
    }
}

static GeglRectangle
get_bounds (const std::vector<gint> &piece,
            gint                     width)
{
  gint x1 = G_MAXINT, y1 = G_MAXINT, x2 = -1, y2 = -1;

  for (gint at : piece)
    {
      x1 = MIN (x1, at % width);
      x2 = MAX (x2, at % width);
      y1 = MIN (y1, at / width);
      y2 = MAX (y2, at / width);
    }

  return { x1, y1, x2 - x1 + 1, y2 - y1 + 1 };
}

/*  Gaps between an arm and the body, and what the selection left out  */
static void
fill_islands (ByteVector &hole,
              gint        width,
              gint        height)
{
  const gsize       area = std::count (hole.begin (), hole.end (), TRUE);
  std::vector<gint> islands;

  for_each_piece (hole, width, height, FALSE,
                  [&] (const std::vector<gint> &piece)
                  {
                    if (piece.size () < area * MAX_ISLAND)
                      islands.insert (islands.end (), piece.begin (), piece.end ());
                  });

  for (gint at : islands)
    hole[at] = TRUE;
}

/*  Gives the areas to fill, one after the other  */
static std::vector<GeglRectangle>
find_holes (const ByteVector &hole,
            gint              width,
            gint              height)
{
  std::vector<GeglRectangle> holes;

  for_each_piece (hole, width, height, TRUE,
                  [&] (const std::vector<gint> &piece)
                  {
                    holes.push_back (get_bounds (piece, width));
                  });

  for (gboolean joined = TRUE; joined; )
    {
      joined = FALSE;

      for (gsize i = 0; i < holes.size (); i++)
        for (gsize k = holes.size () - 1; k > i; k--)
          {
            const gint reach = JOIN * MAX (MAX (holes[i].width, holes[i].height),
                                           MAX (holes[k].width, holes[k].height)) + 8;
            GeglRectangle wide = { holes[i].x - reach, holes[i].y - reach,
                                   holes[i].width  + 2 * reach,
                                   holes[i].height + 2 * reach };

            if (holes.size () > MAX_HOLES ||
                gegl_rectangle_intersect (NULL, &wide, &holes[k]))
              {
                gegl_rectangle_bounding_box (&holes[i], &holes[i], &holes[k]);
                holes.erase (holes.begin () + k);
                joined = TRUE;
              }
          }
    }

  return holes;
}

static void
get_span (gint  low,
          gint  high,
          gint  wanted,
          gint  limit,
          gint *start,
          gint *size)
{
  *size  = MIN (wanted, limit);
  *start = CLAMP ((low + high - *size) / 2, 0, limit - *size);
}

/*  Averages when it gets smaller, and is smooth when it gets larger  */
static FloatVector
resize (const gfloat *from,
        gint          width,
        gint          height,
        gint          channels,
        gint          new_width,
        gint          new_height)
{
  FloatVector current (from, from + (gsize) width * height * channels);

  for (gint axis = 0; axis < 2; axis++)
    {
      const gint    n     = axis ? height : width;
      const gint    new_n = axis ? new_height : new_width;
      const gint    lines = axis ? new_width : height;
      const gsize   step  = axis ? (gsize) new_width * channels : channels;
      const gsize   nexti = axis ? channels : (gsize) width * channels;
      const gsize   nexto = axis ? channels : (gsize) new_width * channels;
      const gdouble scale = (gdouble) n / new_n;
      FloatVector   result ((gsize) new_width * (axis ? new_height : height) * channels);

      for (gint i = 0; i < new_n; i++)
        {
          std::vector<std::pair<gint, gfloat>> parts;

          if (scale > 1.0)
            {
              const gdouble low  = i * scale;
              const gdouble high = low + scale;

              for (gint k = (gint) low; k < n && k < high; k++)
                parts.push_back ({ k, (gfloat) ((MIN (high, k + 1.0) -
                                                 MAX (low, (gdouble) k)) / scale) });
            }
          else
            {
              const gdouble at   = (i + 0.5) * scale - 0.5;
              const gint    base = (gint) floor (at);
              const gfloat  t    = at - base;
              const gfloat  c[4] = { ((-0.5f * t + 1.0f) * t - 0.5f) * t,
                                     (1.5f * t - 2.5f) * t * t + 1.0f,
                                     ((-1.5f * t + 2.0f) * t + 0.5f) * t,
                                     (0.5f * t - 0.5f) * t * t };

              for (gint k = 0; k < 4; k++)
                parts.push_back ({ CLAMP (base + k - 1, 0, n - 1), c[k] });
            }

          for (gint l = 0; l < lines; l++)
            for (auto &part : parts)
              {
                const gfloat *in  = current.data () + l * nexti + part.first * step;
                gfloat       *out = result.data  () + l * nexto + i * step;

                for (gint c = 0; c < channels; c++)
                  out[c] += part.second * in[c];
              }
        }

      current = std::move (result);
    }

  return current;
}

static Ort::Session *
load_network (const gchar *model)
{
  /*  never freed, a thread may still load one when the program ends  */
  static Ort::Env    &env = *new Ort::Env (ORT_LOGGING_LEVEL_ERROR, "GIMPCraft");
  Ort::SessionOptions options;

  /*  leave the processor to the rest of GIMPCraft between two steps  */
  options.AddConfigEntry ("session.intra_op.allow_spinning", "0");
  options.DisableCpuMemArena ();
  options.SetLogSeverityLevel (ORT_LOGGING_LEVEL_ERROR);

#ifdef G_OS_WIN32
  std::unique_ptr<gunichar2, decltype (&g_free)>
    path (g_utf8_to_utf16 (model, -1, NULL, NULL, NULL), g_free);

  return new Ort::Session (env, (const wchar_t *) path.get (), options);
#else
  return new Ort::Session (env, model, options);
#endif
}

static FloatVector
run_network (Ort::Session      &session,
             const Job         &job,
             const FloatVector &pixels,
             const ByteVector  &hole,
             gint               width,
             gint               height)
{
  const gsize n     = (gsize) SIZE * SIZE;
  FloatVector small = resize (pixels.data (), width, height, 3, SIZE, SIZE);
  FloatVector image (3 * n);
  FloatVector mask  (n);

  for (gsize i = 0; i < n; i++)
    for (gint c = 0; c < 3; c++)
      image[c * n + i] = CLAMP (small[3 * i + c], 0.0f, 1.0f);

  /*  whatever has a bit of the person in it is part of the hole  */
  if (width > SIZE || height > SIZE)
    {
      for (gint y = 0; y < height; y++)
        for (gint x = 0; x < width; x++)
          if (hole[(gsize) y * width + x])
            mask[((gsize) y * SIZE / height) * SIZE + (gsize) x * SIZE / width] = 1.0f;
    }
  if (width < SIZE || height < SIZE)
    {
      for (gint y = 0; y < SIZE; y++)
        for (gint x = 0; x < SIZE; x++)
          if (hole[((gsize) y * height / SIZE) * width + (gsize) x * width / SIZE])
            mask[(gsize) y * SIZE + x] = 1.0f;
    }
  if (width == SIZE && height == SIZE)
    std::copy (hole.begin (), hole.end (), mask.begin ());

  const int64_t  image_dims[] = { 1, 3, SIZE, SIZE };
  const int64_t  mask_dims[]  = { 1, 1, SIZE, SIZE };
  const char    *inputs[]     = { "image", "mask" };
  const char    *outputs[]    = { "output" };
  auto           info         = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator,
                                                            OrtMemTypeDefault);
  Ort::Value     tensors[]    =
    {
      Ort::Value::CreateTensor<float> (info, image.data (), image.size (), image_dims, 4),
      Ort::Value::CreateTensor<float> (info, mask.data  (), mask.size  (), mask_dims,  4)
    };

  auto output      = session.Run (*job.options, inputs, tensors, 2, outputs, 1);
  auto output_info = output[0].GetTensorTypeAndShapeInfo ();

  if (output_info.GetElementCount () != 3 * n ||
      output_info.GetElementType () != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT)
    throw std::runtime_error ("the model gives a picture of an unexpected size");

  const gfloat *data = output[0].GetTensorData<float> ();

  /*  written like this, it is 0 for values which are not numbers  */
  for (gsize i = 0; i < n; i++)
    for (gint c = 0; c < 3; c++)
      {
        const gfloat value = data[c * n + i] / 255.0f;

        small[3 * i + c] = value > 0.0f ? MIN (value, 1.0f) : 0.0f;
      }

  return resize (small.data (), SIZE, SIZE, 3, width, height);
}

/*  The colors of what was drawn are a little different, everywhere. That can be
 *  seen where it meets the photo, so it is measured there and taken away.
 */
static void
match_colors (FloatVector       &drawn,
              const FloatVector &photo,
              const ByteVector  &hole,
              gint               width,
              gint               height)
{
  const gint  radius = MAX (2, MAX (width, height) / MATCH);
  FloatVector change (drawn.size ());
  FloatVector weight (drawn.size ());

  for (gsize i = 0; i < drawn.size (); i++)
    if (! hole[i / 3])
      {
        change[i] = photo[i] - drawn[i];
        weight[i] = 1.0f;
      }

  gimp_fill_detail_blur (change.data (), width, height, radius);
  gimp_fill_detail_blur (weight.data (), width, height, radius);

  for (gsize i = 0; i < drawn.size (); i++)
    drawn[i] = CLAMP (drawn[i] + change[i] / MAX (weight[i], 0.02f), 0.0f, 1.0f);
}

/*  How strong the grain is, for pixels where @hole is @value  */
static gfloat
get_grain (const FloatVector &pixels,
           const ByteVector  &hole,
           guchar             value,
           gint               width,
           gint               height)
{
  std::vector<gfloat> changes;

  for (gint y = 1; y < height - 1; y++)
    for (gint x = 1; x < width - 1; x++)
      {
        const gsize   i = (gsize) y * width + x;
        const gfloat *p = &pixels[3 * i + 1];

        if ((hole[i] != 0) == value)
          changes.push_back (fabsf (p[0] - (p[-3] + p[3] +
                                            p[-3 * width] + p[3 * width]) / 4.0f));
      }

  if (changes.empty ())
    return 0.0f;

  /*  what changes least are smooth places, all that is left there is grain. A
   *  quarter of normal numbers is less than 0.32 away from 0, and taking the
   *  neighbors away makes them 1.12 times as large.
   */
  auto quarter = changes.begin () + changes.size () / 4;

  std::nth_element (changes.begin (), quarter, changes.end ());

  return *quarter / (0.32f * 1.12f);
}

/*  What was drawn is smooth when it had to be enlarged. In a photo with grain
 *  that can be seen.
 */
static void
add_grain (FloatVector       &drawn,
           const FloatVector &photo,
           const ByteVector  &hole,
           gint               width,
           gint               height)
{
  const gfloat wanted = get_grain (photo, hole, FALSE, width, height);
  const gfloat there  = get_grain (drawn, hole, TRUE,  width, height);

  if (wanted > there)
    {
      std::mt19937                     generator (width);
      std::normal_distribution<gfloat> normal (0.0f,
                                               MIN (MAX_GRAIN,
                                                    sqrtf (wanted * wanted -
                                                           there  * there)));

      for (gsize i = 0; i < hole.size (); i++)
        {
          const gfloat grain = normal (generator);

          for (gint c = 0; c < 3; c++)
            drawn[3 * i + c] = CLAMP (drawn[3 * i + c] + grain, 0.0f, 1.0f);
        }
    }
}

/*  Draws something new  */
static FloatVector
dream (const Job         &job,
       const FloatVector &photo,
       const ByteVector  &hole,
       gint               width,
       gint               height,
       gdouble            done,
       gdouble            part)
{
  FloatVector mask (hole.begin (), hole.end ());
  FloatVector drawn;
  gint        w, h;

  gimp_photo_dreamer_size (width, height, &w, &h);

  drawn = gimp_photo_dreamer_draw (job.folder, *job.options,
                                   resize (photo.data (), width, height, 3, w, h),
                                   resize (mask.data (),  width, height, 1, w, h),
                                   w, h,
                                   [&] (gdouble progress)
                                   {
                                     g_atomic_int_set (job.progress.get (),
                                                       (gint) (1000 * (done + part * progress)));
                                   });
  drawn = resize (drawn.data (), w, h, 3, width, height);

  match_colors (drawn, photo, hole, width, height);
  add_grain (drawn, photo, hole, width, height);

  return drawn;
}

static gboolean
is_canceled (gpointer async)
{
  return gimp_async_is_canceled (GIMP_ASYNC (async));
}

/*  In small and strongly compressed photos the colors of a thing reach far over
 *  its edge. What is left of them would be continued into the hole. In sharp
 *  photos a neighbor should not lose more than necessary.
 */
static gboolean
is_smeared (GeglBuffer *photo)
{
  GeglRectangle area = *gegl_buffer_get_extent (photo);
  gdouble       next[2] = { 0.0, 0.0 };
  gdouble       away[2] = { 0.0, 0.0 };

  /*  a part of it is enough  */
  if (area.width > 1024)
    {
      area.x     += (area.width - 1024) / 2;
      area.width  = 1024;
    }
  if (area.height > 1024)
    {
      area.y      += (area.height - 1024) / 2;
      area.height  = 1024;
    }

  FloatVector pixels ((gsize) 3 * area.width * area.height);

  gegl_buffer_get (photo, &area, 1.0, babl_format ("R'G'B' float"),
                   pixels.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (gint y = 0; y < area.height - 8; y++)
    for (gint x = 0; x < area.width - 8; x++)
      {
        const gfloat *here     = &pixels[3 * ((gsize) y * area.width + x)];
        const gsize   steps[2] = { 3, (gsize) 3 * area.width };

        for (gsize step : steps)
          for (gint distance = 1; distance <= 8; distance += 7)
            {
              const gfloat *there = here + distance * step;
              gdouble      *sums  = distance == 1 ? next : away;

              sums[0] += fabs ((here[2] - here[1]) - (there[2] - there[1]));
              sums[1] += fabs (here[1] - there[1]);
            }
      }

  /*  black and white  */
  if (away[0] < 0.05 * away[1])
    return next[1] < 0.25 * away[1];

  return next[0] < 0.26 * away[0];
}

/*  The network of @model, which stays loaded for a while  */
static std::shared_ptr<Ort::Session>
get_network (const gchar *model)
{
  /*  never freed, threads may still use it when the program ends  */
  static auto *keep = new GimpOnnxKeep<Ort::Session>;

  return keep->get (model, [&] { return load_network (model); });
}

static GimpPhotoFill *
fill (GimpAsync *async,
      const Job &job)
{
  const GeglRectangle extent = *gegl_buffer_get_extent (job.photo);
  const gint          width  = extent.width;
  const gint          height = extent.height;
  ByteVector          hole   ((gsize) width * height);

  {
    FloatVector   row (width);
    GeglRectangle line = { extent.x + job.mask_x, 0, width, 1 };

    for (gint y = 0; y < height; y++)
      {
        line.y = extent.y + job.mask_y + y;
        gegl_buffer_get (job.mask, &line, 1.0, babl_format ("Y float"),
                         row.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

        for (gint x = 0; x < width; x++)
          hole[(gsize) y * width + x] = row[x] > THRESHOLD;
      }
  }

  if (! memchr (hole.data (), TRUE, hole.size ()))
    return new_fill (GIMP_PHOTO_FILL_NOTHING, NULL, NULL);

  grow (hole, width, height,
        MAX (3, MAX (width, height) / GROW) +
        (is_smeared (job.photo) ? GROW_SMEARED : 0));
  fill_islands (hole, width, height);

  if (std::count (hole.begin (), hole.end (), TRUE) > hole.size () * 0.95)
    return new_fill (GIMP_PHOTO_FILL_NOTHING, NULL, NULL);

  std::vector<GeglRectangle> holes = find_holes (hole, width, height);
  GeglRectangle              all   = holes[0];

  for (const GeglRectangle &bounds : holes)
    gegl_rectangle_bounding_box (&all, &all, &bounds);

  /*  room for the soft edge  */
  all.x      -= 4;
  all.y      -= 4;
  all.width  += 8;
  all.height += 8;
  gegl_rectangle_intersect (&all, &all, GEGL_RECTANGLE (0, 0, width, height));

  std::shared_ptr<Ort::Session> session;

  if (! job.folder)
    session = get_network (job.model);

  const Babl *format = babl_format ("R'G'B'A float");
  GeglRectangle at   = { extent.x + all.x, extent.y + all.y,
                         all.width, all.height };

  std::unique_ptr<GeglBuffer, decltype (&g_object_unref)>
    result (gegl_buffer_new (&at, format), g_object_unref);

  /*  a hole that comes later sees what was filled before  */
  std::unique_ptr<GeglBuffer, decltype (&g_object_unref)>
    photo (gegl_buffer_dup (job.photo), g_object_unref);

  for (const GeglRectangle &bounds : holes)
    {
      const gint    longest = MAX (bounds.width, bounds.height);
      const gint    wanted  = MAX (longest * (1.0 + 2.0 * SURROUNDINGS),
                                   MIN (SIZE, MIN (width, height)));
      GeglRectangle crop;

      get_span (bounds.x, bounds.x + bounds.width,  wanted, width,
                &crop.x, &crop.width);
      get_span (bounds.y, bounds.y + bounds.height, wanted, height,
                &crop.y, &crop.height);

      const gsize         n   = (gsize) crop.width * crop.height;
      const GeglRectangle roi = { extent.x + crop.x, extent.y + crop.y,
                                  crop.width, crop.height };
      FloatVector         pixels (3 * n);
      ByteVector          here   (n);

      gegl_buffer_get (photo.get (), &roi, 1.0, babl_format ("R'G'B' float"),
                       pixels.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint y = 0; y < crop.height; y++)
        memcpy (here.data () + (gsize) y * crop.width,
                hole.data () + (gsize) (crop.y + y) * width + crop.x,
                crop.width);

      FloatVector         drawn;
      gdouble             scale;

      if (job.folder)
        {
          drawn = dream (job, pixels, here, crop.width, crop.height,
                         (gdouble) (&bounds - holes.data ()) / holes.size (),
                         1.0 / holes.size ());

          /*  details of the photo would not fit to what is drawn  */
          scale = 1.0;
        }
      else
        {
          drawn = run_network (*session, job, pixels, here,
                               crop.width, crop.height);
          scale = (gdouble) MAX (crop.width, crop.height) / SIZE;
        }

      if (gimp_async_is_canceled (async))
        return NULL;

      /*  the soft edge is outside of the hole, where the network drew nearly
       *  the same as the photo
       */
      FloatVector coverage (3 * n);

      for (gsize i = 0; i < n; i++)
        {
          coverage[3 * i] = coverage[3 * i + 1] = coverage[3 * i + 2] = here[i];

          if (here[i])
            memcpy (&pixels[3 * i], &drawn[3 * i], 3 * sizeof (gfloat));
        }

      gimp_fill_detail_blur (coverage.data (), crop.width, crop.height, 1);

      if (scale > 1.15 &&
          ! gimp_fill_detail (pixels.data (), here.data (),
                              crop.width, crop.height, scale,
                              is_canceled, async))
        return NULL;

      FloatVector out (4 * n);

      gegl_buffer_get (result.get (), &roi, 1.0, format, out.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint y = 0; y < crop.height; y++)
        for (gint x = 0; x < crop.width; x++)
          {
            const gsize   i     = (gsize) y * crop.width + x;
            const gfloat  alpha = here[i] ? 1.0f :
                                  MIN (1.0f, coverage[3 * i] * SOFT_EDGE);
            const gfloat *color = here[i] ? &pixels[3 * i] : &drawn[3 * i];
            const gint    px    = crop.x + x;
            const gint    py    = crop.y + y;

            if (alpha > out[4 * i + 3] &&
                (here[i] == 0 ||
                 (px >= bounds.x && px < bounds.x + bounds.width &&
                  py >= bounds.y && py < bounds.y + bounds.height)))
              {
                memcpy (&out[4 * i], color, 3 * sizeof (gfloat));
                out[4 * i + 3] = alpha;
              }
          }

      gegl_buffer_set (result.get (), &roi, 0, format, out.data (),
                       GEGL_AUTO_ROWSTRIDE);
      gegl_buffer_set (photo.get (), &roi, 0, babl_format ("R'G'B' float"),
                       pixels.data (), GEGL_AUTO_ROWSTRIDE);

      for (gint y = bounds.y; y < bounds.y + bounds.height; y++)
        memset (hole.data () + (gsize) y * width + bounds.x, FALSE, bounds.width);
    }

  return new_fill (GIMP_PHOTO_FILL_DONE, result.release (), NULL);
}

static void
fill_in_thread (GimpAsync *async,
                const Job &job)
{
  GimpPhotoFill *result = NULL;

  try
    {
      result = fill (async, job);
    }
  catch (const std::bad_alloc &e)
    {
      result = new_fill (GIMP_PHOTO_FILL_NO_MEMORY, NULL, NULL);
    }
  catch (const std::exception &e)
    {
      /*  stopping the network is an error as well  */
      if (! gimp_async_is_canceled (async))
        result = new_fill (strstr (e.what (), "llocate memory") ||
                           strstr (e.what (), "bad allocation") ?
                           GIMP_PHOTO_FILL_NO_MEMORY : GIMP_PHOTO_FILL_FAILED,
                           NULL, e.what ());
    }

  if (result && ! gimp_async_is_canceled (async))
    {
      gimp_async_finish_full (async, result,
                              (GDestroyNotify) gimp_photo_fill_free);
    }
  else
    {
      gimp_photo_fill_free (result);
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
      g_printerr ("Remove: %s\n", e.what ());
    }
}

#endif /* HAVE_ONNXRUNTIME */


/*  public functions  */

gboolean
gimp_photo_filler_is_supported (void)
{
  return gimp_onnx_init ();
}

/**
 * gimp_photo_filler_fill_async:
 * @photo:  what to fill a hole in
 * @mask:   the hole
 * @mask_x: where the origin of @photo is in @mask
 * @mask_y: where the origin of @photo is in @mask
 * @model:  the file of the network that continues the surroundings, or %NULL
 * @folder: where the files of the networks are that draw something new, or %NULL
 *
 * Continues the surroundings of the hole into it, or draws something that fits
 * there, so that nobody can tell what was there. Needs one of @model and
 * @folder.
 *
 * Returns: (transfer full): gives a #GimpPhotoFill
 **/
GimpAsync *
gimp_photo_filler_fill_async (GeglBuffer  *photo,
                              GeglBuffer  *mask,
                              gint         mask_x,
                              gint         mask_y,
                              const gchar *model,
                              const gchar *folder)
{
  g_return_val_if_fail (GEGL_IS_BUFFER (photo), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (mask), NULL);
  g_return_val_if_fail (model != NULL || folder != NULL, NULL);
  g_return_val_if_fail (gimp_photo_filler_is_supported (), NULL);

#ifdef HAVE_ONNXRUNTIME
  auto       job = std::make_shared<Job> ();
  GimpAsync *async;

  /*  the user may go on painting. Copies share what is not changed  */
  job->photo   = gegl_buffer_dup (photo);
  job->mask    = gegl_buffer_dup (mask);
  job->mask_x  = mask_x;
  job->mask_y  = mask_y;
  job->model   = g_strdup (model);
  job->folder  = g_strdup (folder);
  job->options = std::make_shared<Ort::RunOptions> ();

  job->progress = std::make_shared<gint> (0);

  async = gimp_parallel_run_async_independent_full (
    0,
    [job] (GimpAsync *async)
    {
      fill_in_thread (async, *job);
    });

  g_object_set_data_full (G_OBJECT (async), PROGRESS_KEY,
                          new std::shared_ptr<gint> (job->progress),
                          [] (gpointer data)
                          {
                            delete (std::shared_ptr<gint> *) data;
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

/*  Loads the model, so that the next one who needs it does not have to wait. It can
 *  be called from any thread
 */
void
gimp_photo_filler_prepare (const gchar *model)
{
  g_return_if_fail (model != NULL);

#ifdef HAVE_ONNXRUNTIME
  if (gimp_photo_filler_is_supported ())
    {
      try
        {
          get_network (model);
        }
      catch (const std::exception &e)
        {
          /*  who needs it tells the user  */
        }
    }
#endif
}

/**
 * gimp_photo_filler_fill:
 * @photo: the photo
 * @mask:  "Y", what to remove, as large as the photo
 * @model: the file name of the model that continues the surroundings
 * @async: (nullable): it stops when this is canceled
 *
 * The same as gimp_photo_filler_fill_async(), for who is in a thread already.
 *
 * Returns: (transfer full) (nullable): %NULL if it was stopped.
 **/
GimpPhotoFill *
gimp_photo_filler_fill (GeglBuffer  *photo,
                        GeglBuffer  *mask,
                        const gchar *model,
                        GimpAsync   *async)
{
  GimpPhotoFill *result = NULL;

  g_return_val_if_fail (GEGL_IS_BUFFER (photo), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (mask), NULL);
  g_return_val_if_fail (model != NULL, NULL);

#ifdef HAVE_ONNXRUNTIME
  GimpAsync *mine    = async ? GIMP_ASYNC (g_object_ref (async)) : gimp_async_new ();
  gulong     handler;
  Job        job;

  job.photo    = gegl_buffer_dup (photo);
  job.mask     = gegl_buffer_dup (mask);
  job.model    = g_strdup (model);
  job.options  = std::make_shared<Ort::RunOptions> ();
  job.progress = std::make_shared<gint> (0);

  handler = g_signal_connect_data (mine, "cancel",
                                   G_CALLBACK (stop_network),
                                   new std::shared_ptr<Ort::RunOptions> (job.options),
                                   [] (gpointer data, GClosure *closure)
                                   {
                                     delete (std::shared_ptr<Ort::RunOptions> *) data;
                                   },
                                   (GConnectFlags) 0);

  try
    {
      result = fill (mine, job);
    }
  catch (const std::exception &e)
    {
      if (! gimp_async_is_canceled (mine))
        result = new_fill (GIMP_PHOTO_FILL_FAILED, NULL, e.what ());
    }

  g_signal_handler_disconnect (mine, handler);

  if (! async)
    gimp_async_abort (mine);
  g_object_unref (mine);
#endif

  return result;
}

/**
 * gimp_photo_filler_get_progress:
 * @async: what gimp_photo_filler_fill_async() returned
 *
 * Returns: 0.0 to 1.0. Only known when something new is drawn.
 **/
gdouble
gimp_photo_filler_get_progress (GimpAsync *async)
{
#ifdef HAVE_ONNXRUNTIME
  auto progress = (std::shared_ptr<gint> *) g_object_get_data (G_OBJECT (async),
                                                               PROGRESS_KEY);

  if (progress)
    return g_atomic_int_get (progress->get ()) / 1000.0;
#endif

  return 0.0;
}

void
gimp_photo_fill_free (GimpPhotoFill *fill)
{
  if (fill)
    {
      g_clear_object (&fill->pixels);
      g_free (fill->message);
      g_free (fill);
    }
}
