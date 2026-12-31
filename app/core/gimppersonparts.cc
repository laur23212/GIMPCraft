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

/* gimppersonparts.cc — Finds the hair and the clothes of a person.
 *
 * exports: gimp_person_part_find()
 * used_by: app/core/gimpimage-faces.c
 * related: app/core/gimpobjectfinder.cc — the network that is asked
 * rules:   everything is done in small masks of 256 x 256
 *          distances are in sizes of the face, see GimpFaceFrame
 *          the numbers were tried on photos of thirteen people, change them only
 *          with photos at hand
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | long hair, clothes | created
 */

/*  The network knows what belongs together, but not what hair is. So it gets
 *  points from the face, and its answer shows what this hair looks like. Where
 *  more of that is below, on the shoulders for example, it is asked again.
 *
 *  Clothes are what is left of a person without hair and skin. A sleeve behind a
 *  Christmas tree is not joined to the rest: it has the same color, and it is
 *  next to the hair or to a hand. A flag that is only next to the clothes is not
 *  part of them.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <list>
#include <mutex>
#include <numeric>
#include <vector>

#include <gegl.h>
#include <gio/gio.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

extern "C"
{
#include "core-types.h"

#include "gegl/gimp-gegl-loops.h"

#include "gimp-parallel.h"
#include "gimpasync.h"
#include "gimpcancelable.h"
#include "gimpobjectfinder.h"
#include "gimppersonparts.h"
#include "gimpwaitable.h"
}


#define GRID    GIMP_OBJECT_FINDER_MASK_SIZE
#define PIXELS  (GRID * GRID)
#define ANSWERS GIMP_OBJECT_FINDER_ANSWERS

#define NOSE    1
#define CHIN    152
#define TOP     10

/*  how far below the eyes hair is looked for first, in sizes of the face  */
#define HAIR_BELOW 4.6

typedef std::vector<guint8> Mask;

namespace
{

struct Point
{
  gdouble x, y;
};

struct Lab
{
  gfloat c[3];
};

typedef std::vector<Point> Points;

/*  the part of the photo around a person  */
static std::atomic<bool> exiting (false);

struct Scene
{
  Scene () = default;
  Scene (const Scene &) = delete;    /*  it owns its buffers  */

  GeglRectangle     area;
  GeglBuffer       *colors  = NULL;
  GeglBuffer       *reduced = NULL;
  GimpFaceFrame     frame;
  Point             nose;
  gdouble           chin;       /*  below the eyes                     */
  gdouble           unit;       /*  pixels of the mask in a square with
                                 *  the size of the face               */
  std::vector<Lab>  lab;
  std::vector<gfloat> right;    /*  where every pixel is, from the eyes */
  std::vector<gfloat> down;

  gfloat            scores[ANSWERS];
  std::vector<gfloat> answers;

  ~Scene ()
  {
    g_clear_object (&colors);
    g_clear_object (&reduced);
  }

  Point
  at (gdouble r, gdouble d) const
  {
    Point p = { frame.x + r * frame.right[0] + d * frame.down[0] - area.x,
                frame.y + r * frame.right[1] + d * frame.down[1] - area.y };

    return clamp (p);
  }

  Point
  clamp (Point p) const
  {
    p.x = CLAMP (p.x, 1.0, area.width  - 2.0);
    p.y = CLAMP (p.y, 1.0, area.height - 2.0);

    return p;
  }

  gint
  index (const Point &p) const
  {
    gint x = CLAMP ((gint) (p.x * GRID / area.width),  0, GRID - 1);
    gint y = CLAMP ((gint) (p.y * GRID / area.height), 0, GRID - 1);

    return y * GRID + x;
  }

  Point
  point (gint i) const
  {
    Point p = { (i % GRID + 0.5) * area.width  / GRID,
                (i / GRID + 0.5) * area.height / GRID };

    return p;
  }

  /*  between two pixels of the mask, in sizes of the face  */
  gdouble
  distance (gint a, gint b) const
  {
    Point p = point (a);
    Point q = point (b);

    return hypot (p.x - q.x, p.y - q.y) / frame.size;
  }

  gboolean
  ask (const Points &on, const Points &away)
  {
    std::vector<gdouble> points;
    GeglRectangle        extent = { 0, 0, area.width, area.height };

    for (const Point &p : on)   { points.push_back (p.x); points.push_back (p.y); }
    for (const Point &p : away) { points.push_back (p.x); points.push_back (p.y); }

    answers.resize ((gsize) ANSWERS * PIXELS);

    if (exiting)
      return FALSE;

    return gimp_object_finder_ask (reduced, &extent, points.data (),
                                   on.size (), away.size (),
                                   scores, answers.data ());
  }

  Mask
  answer (gint m) const
  {
    Mask mask (PIXELS);

    for (gint i = 0; i < PIXELS; i++)
      mask[i] = answers[(gsize) m * PIXELS + i] > 0.0f;

    return mask;
  }
};

}


/*  small masks  */

static gint
count (const Mask &mask)
{
  return std::accumulate (mask.begin (), mask.end (), 0);
}

static gint
count_both (const Mask &a,
            const Mask &b)
{
  gint n = 0;

  for (gint i = 0; i < PIXELS; i++)
    n += a[i] && b[i];

  return n;
}

static Mask
grow (Mask     mask,
      gint     times,
      gboolean larger = TRUE)
{
  while (times-- > 0)
    {
      const Mask old = mask;

      for (gint i = 0; i < PIXELS; i++)
        {
          const gint x = i % GRID;
          const gint y = i / GRID;

          if (old[i] == larger)
            continue;

          /*  outside of the picture nothing is on it  */
          if ((x > 0        ? old[i - 1]    == larger : ! larger) ||
              (x < GRID - 1 ? old[i + 1]    == larger : ! larger) ||
              (y > 0        ? old[i - GRID] == larger : ! larger) ||
              (y < GRID - 1 ? old[i + GRID] == larger : ! larger))
            mask[i] = larger;
        }
    }

  return mask;
}

static inline Mask
shrink (const Mask &mask,
        gint        times)
{
  return grow (mask, times, FALSE);
}

/*  takes thin lines and single pixels away  */
static inline Mask
open_mask (const Mask &mask)
{
  return grow (shrink (mask, 1), 1);
}

/*  how far it is to the next pixel which is not in @mask  */
static std::vector<gfloat>
get_depth (const Mask &mask)
{
  std::vector<gfloat> depth (PIXELS);

  for (gint i = 0; i < PIXELS; i++)
    depth[i] = mask[i] ? 1e6f : 0.0f;

  auto look = [&] (gint i, gint x, gint y, gfloat step)
    {
      if (x >= 0 && x < GRID && y >= 0 && y < GRID)
        depth[i] = MIN (depth[i], depth[y * GRID + x] + step);
    };

  for (gint i = 0; i < PIXELS; i++)
    {
      const gint x = i % GRID, y = i / GRID;

      look (i, x - 1, y, 1.0f);
      look (i, x, y - 1, 1.0f);
      look (i, x - 1, y - 1, 1.414f);
      look (i, x + 1, y - 1, 1.414f);
    }

  for (gint i = PIXELS - 1; i >= 0; i--)
    {
      const gint x = i % GRID, y = i / GRID;

      look (i, x + 1, y, 1.0f);
      look (i, x, y + 1, 1.0f);
      look (i, x + 1, y + 1, 1.414f);
      look (i, x - 1, y + 1, 1.414f);
    }

  return depth;
}

/*  Numbers the islands of @mask from 1. Returns how large they are, [0] is not
 *  used.
 */
static std::vector<gint>
get_islands (const Mask        &mask,
             std::vector<gint> &number)
{
  std::vector<gint> sizes (1, 0);
  std::vector<gint> todo;

  number.assign (PIXELS, 0);

  for (gint start = 0; start < PIXELS; start++)
    {
      if (! mask[start] || number[start])
        continue;

      const gint n = sizes.size ();

      sizes.push_back (0);
      number[start] = n;
      todo.assign (1, start);

      while (! todo.empty ())
        {
          const gint i = todo.back ();
          const gint x = i % GRID, y = i / GRID;

          todo.pop_back ();
          sizes[n]++;

          const gint next[4] = { x > 0        ? i - 1    : -1,
                                 x < GRID - 1 ? i + 1    : -1,
                                 y > 0        ? i - GRID : -1,
                                 y < GRID - 1 ? i + GRID : -1 };

          for (gint j : next)
            if (j >= 0 && mask[j] && ! number[j])
              {
                number[j] = n;
                todo.push_back (j);
              }
        }
    }

  return sizes;
}

static gfloat
get_median (std::vector<gfloat> &values)
{
  if (values.empty ())
    return 0.0f;

  std::nth_element (values.begin (), values.begin () + values.size () / 2,
                    values.end ());

  return values[values.size () / 2];
}

/*  The usual color in @mask, and how much it varies  */
static void
get_color (const Scene &scene,
           const Mask  &mask,
           gfloat       factor,
           const Lab   &least,
           Lab         *color,
           Lab         *range)
{
  for (gint c = 0; c < 3; c++)
    {
      std::vector<gfloat> values;

      for (gint i = 0; i < PIXELS; i++)
        if (mask[i])
          values.push_back (scene.lab[i].c[c]);

      color->c[c] = get_median (values);
      for (gfloat &value : values)
        value = fabsf (value - color->c[c]);
      range->c[c] = MAX (get_median (values) * factor, least.c[c]);
    }
}

static inline gboolean
is_color (const Lab &pixel,
          const Lab &color,
          const Lab &range,
          gfloat     limit)
{
  return (fabsf (pixel.c[0] - color.c[0]) < limit * range.c[0] &&
          fabsf (pixel.c[1] - color.c[1]) < limit * range.c[1] &&
          fabsf (pixel.c[2] - color.c[2]) < limit * range.c[2]);
}

/*  light and shadow count less than another color  */
static inline gfloat
color_distance (const Lab &a,
                const Lab &b)
{
  return sqrtf (SQR (0.6f * (a.c[0] - b.c[0])) +
                SQR (a.c[1] - b.c[1]) + SQR (a.c[2] - b.c[2]));
}

/*  from the cheeks, the nose, the forehead and the chin  */
static Lab
get_skin (const Scene &scene)
{
  static const gdouble places[][2] =
  {
    { -0.45, 0.65 }, { 0.45, 0.65 }, { 0.0, 0.3 }, { -0.2, -0.6 }, { 0.2, -0.6 },
    { 0.0, 1.45 }
  };
  Lab skin;

  for (gint c = 0; c < 3; c++)
    {
      std::vector<gfloat> values;

      for (const auto &place : places)
        values.push_back (scene.lab[scene.index (scene.at (place[0], place[1]))].c[c]);

      std::sort (values.begin (), values.end ());
      skin.c[c] = (values[2] + values[3]) / 2.0f;
    }

  return skin;
}


/*  the photo  */

static gboolean
scene_init (Scene          &scene,
            GeglBuffer     *photo,
            const GimpFace *face,
            gdouble         side,
            gdouble         below)
{
  const Babl          *format = babl_format_with_space ("R'G'B' float",
                                                        babl_space ("sRGB"));
  const GeglRectangle *extent;
  GeglRectangle        small;

  g_clear_object (&scene.colors);
  g_clear_object (&scene.reduced);

  gimp_face_get_frame (face, &scene.frame);

  /*  The eyes of somebody who looks to the side are close to each other, but the
   *  face is as high as before
   */
  {
    const gdouble height = hypot (face->points[CHIN][0] - face->points[TOP][0],
                                  face->points[CHIN][1] - face->points[TOP][1]);
    const gdouble larger = CLAMP (0.52 * height / MAX (scene.frame.size, 1.0),
                                  1.0, 3.0);

    scene.frame.size *= larger;
    for (gint c = 0; c < 2; c++)
      {
        scene.frame.right[c] *= larger;
        scene.frame.down[c]  *= larger;
      }
  }

  scene.area.x      = floor (scene.frame.x - side * scene.frame.size);
  scene.area.y      = floor (scene.frame.y - 2.6  * scene.frame.size);
  scene.area.width  = ceil  (2.0 * side * scene.frame.size);
  scene.area.height = ceil  ((2.6 + below) * scene.frame.size);

  if (! gegl_rectangle_intersect (&scene.area, &scene.area,
                                  gegl_buffer_get_extent (photo)) ||
      scene.area.width < 16 || scene.area.height < 16)
    return FALSE;

  scene.colors = gegl_buffer_new (GEGL_RECTANGLE (0, 0, scene.area.width,
                                                  scene.area.height),
                                  gegl_buffer_get_format (photo));
  gimp_gegl_buffer_copy (photo, &scene.area, GEGL_ABYSS_NONE,
                         scene.colors, GEGL_RECTANGLE (0, 0, 0, 0));

  scene.reduced = gimp_object_finder_reduce (scene.colors);
  extent        = gegl_buffer_get_extent (scene.reduced);
  small         = *extent;

  scene.nose.x = face->points[NOSE][0] - scene.area.x;
  scene.nose.y = face->points[NOSE][1] - scene.area.y;
  scene.nose   = scene.clamp (scene.nose);
  scene.chin   = (((face->points[CHIN][0] - scene.frame.x) * scene.frame.down[0] +
                   (face->points[CHIN][1] - scene.frame.y) * scene.frame.down[1]) /
                  SQR (scene.frame.size));
  scene.unit   = (SQR (scene.frame.size * GRID) /
                  ((gdouble) scene.area.width * scene.area.height));

  /*  the mean color of every pixel of the mask  */
  std::vector<gfloat> pixels ((gsize) small.width * small.height * 3);
  std::vector<gfloat> means  ((gsize) PIXELS * 3);

  gegl_buffer_get (scene.reduced, &small, 1.0, format, pixels.data (),
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (gint y = 0; y < GRID; y++)
    for (gint x = 0; x < GRID; x++)
      {
        const gint x1 = x * small.width  / GRID;
        const gint y1 = y * small.height / GRID;
        const gint x2 = MIN (MAX ((x + 1) * small.width  / GRID, x1 + 1), small.width);
        const gint y2 = MIN (MAX ((y + 1) * small.height / GRID, y1 + 1), small.height);
        gfloat    *mean = &means[(gsize) (y * GRID + x) * 3];

        for (gint sy = y1; sy < y2; sy++)
          for (gint sx = x1; sx < x2; sx++)
            for (gint c = 0; c < 3; c++)
              mean[c] += pixels[((gsize) sy * small.width + sx) * 3 + c];

        for (gint c = 0; c < 3; c++)
          mean[c] /= MAX (1, (x2 - x1) * (y2 - y1));
      }

  scene.lab.resize (PIXELS);
  babl_process (babl_fish (format, babl_format ("CIE Lab float")),
                means.data (), scene.lab.data (), PIXELS);

  scene.right.resize (PIXELS);
  scene.down.resize (PIXELS);

  for (gint i = 0; i < PIXELS; i++)
    {
      const Point   p = scene.point (i);
      const gdouble x = p.x + scene.area.x - scene.frame.x;
      const gdouble y = p.y + scene.area.y - scene.frame.y;

      scene.right[i] = ((x * scene.frame.right[0] + y * scene.frame.right[1]) /
                        SQR (scene.frame.size));
      scene.down[i]  = ((x * scene.frame.down[0]  + y * scene.frame.down[1]) /
                        SQR (scene.frame.size));
    }

  return TRUE;
}

/*  the numbers of the answers, the largest one first  */
static std::vector<gint>
by_size (const Scene &scene)
{
  std::vector<gint> order (ANSWERS);
  gint              sizes[ANSWERS];

  for (gint m = 0; m < ANSWERS; m++)
    {
      order[m] = m;
      sizes[m] = count (scene.answer (m));
    }

  std::sort (order.begin (), order.end (),
             [&] (gint a, gint b) { return sizes[a] > sizes[b]; });

  return order;
}

static inline gint
most_certain (const Scene &scene)
{
  return std::max_element (scene.scores, scene.scores + ANSWERS) - scene.scores;
}

/*  it goes on below the part of the photo which was looked at  */
static gboolean
is_cut_off (const Scene &scene,
            const Mask  &mask,
            GeglBuffer  *photo)
{
  const GeglRectangle *extent = gegl_buffer_get_extent (photo);
  gint                 n      = 0;

  if (scene.area.y + scene.area.height >= extent->y + extent->height)
    return FALSE;

  for (gint i = PIXELS - GRID; i < PIXELS; i++)
    n += mask[i];

  return n > 4;
}

/*  the background, or a wall with everything on it  */
static gboolean
is_behind (const Mask &answer)
{
  const gint inset = GRID / 16;    /*  a painting has a frame  */
  gint       n     = 0;
  gint       all   = 0;

  /*  along the upper part of the edge  */
  for (gint k = inset; k < GRID - inset; k++)
    {
      n += answer[inset * GRID + k];
      all++;

      if (k < GRID / 2)
        {
          n   += answer[k * GRID + inset] + answer[k * GRID + GRID - 1 - inset];
          all += 2;
        }
    }

  return n > 0.6 * all || count (answer) > 0.92 * PIXELS;
}

/*  The whole person, as far as it can be seen. What is behind somebody is never
 *  hair or clothes.
 */
static gboolean
find_person (Scene &scene,
             Mask  &person)
{
  const gint nose = scene.index (scene.nose);
  gint       size = 0;

  for (const Points &points : { Points { scene.nose, scene.at (0.0, -0.75),
                                         scene.at (0.0, scene.chin + 0.9) },
                                Points { scene.nose, scene.at (0.0, 3.0) } })
    {
      if (! scene.ask (points, {}))
        return FALSE;

      for (gint m : by_size (scene))
        {
          const Mask answer = scene.answer (m);

          if (scene.scores[m] < 0.25f || ! answer[nose] || is_behind (answer))
            continue;

          if (count (answer) > size)
            {
              person = answer;
              size   = count (answer);
            }
          break;
        }
    }

  return size > 0;
}


/*  hair  */

struct Around
{
  gint     index;     /*  of a point at the edge of the face   */
  gdouble  distance;  /*  from there away from the face        */
  gboolean top;
};

static const Around around[] =
{
  { 10,  0.30, TRUE },  { 103, 0.26, TRUE },  { 332, 0.26, TRUE },
  { 10,  0.12, TRUE },  { 21,  0.24, TRUE },  { 251, 0.24, TRUE },
  { 234, 0.26, FALSE }, { 454, 0.26, FALSE },
  { 58,  0.32, FALSE }, { 288, 0.32, FALSE }
};

static Point
get_point (const Scene    &scene,
           const GimpFace *face,
           gint            index,
           gdouble         distance)
{
  const gdouble cx = (face->points[TOP][0] + face->points[CHIN][0]) / 2.0;
  const gdouble cy = (face->points[TOP][1] + face->points[CHIN][1]) / 2.0;
  const gdouble dx = face->points[index][0] - cx;
  const gdouble dy = face->points[index][1] - cy;
  const gdouble l  = MAX (hypot (dx, dy), 1.0);
  Point         p  = { face->points[index][0] +
                       dx / l * distance * scene.frame.size - scene.area.x,
                       face->points[index][1] +
                       dy / l * distance * scene.frame.size - scene.area.y };

  return scene.clamp (p);
}

/*  Asks at places around the face, one after the other. In every answer there may
 *  be the hair, and also a strand of it, the whole head or the wall. What most of
 *  the places are in, without the face, is the hair.
 */
static gboolean
find_hair (Scene          &scene,
           const GimpFace *face,
           Mask           &hair)
{
  static const gint inner[] = { 1, 9, 50, 280, 152, 199 };

  const Lab         skin  = get_skin (scene);
  const Lab         range = { { 12.0f, 6.0f, 7.0f } };
  Mask              person;
  std::vector<gint> ring;
  gfloat            best = 0.0f;

  if (! find_person (scene, person))
    return FALSE;

  const Mask near = grow (person, 2);

  for (const Around &place : around)
    {
      const gint i = scene.index (get_point (scene, face, place.index,
                                             place.distance));

      if (near[i] && ! is_color (scene.lab[i], skin, range, 1.0f))
        ring.push_back (i);
    }

  if (ring.empty ())
    return FALSE;

  auto look = [&] (const Points &points) -> gboolean
    {
      if (! scene.ask (points, { scene.nose }))
        return FALSE;

      for (gint m = 0; m < ANSWERS; m++)
        {
          const Mask answer  = scene.answer (m);
          const gint size    = count (answer);
          gint       in_face = 0;
          gint       covered = 0;
          gint       outside = 0;
          gint       bare    = 0;
          gfloat     value;

          for (gint k : inner)
            in_face += answer[scene.index (get_point (scene, face, k, 0.0))];

          if (scene.scores[m] < 0.4f || size < 0.1 * scene.unit || in_face > 1 ||
              answer[scene.index (scene.nose)] || is_behind (answer))
            continue;

          for (gint i : ring)
            covered += answer[i];

          for (gint i = 0; i < PIXELS; i++)
            if (answer[i])
              {
                outside += ! near[i];
                bare    += is_color (scene.lab[i], skin, range, 1.0f);
              }

          /*  an ear  */
          if (bare > 0.6 * size && outside + bare > 0.6 * size && size < 0.5 * scene.unit)
            continue;

          value = (scene.scores[m] + 0.7f * covered / ring.size () -
                   1.2f * outside / size - 0.8f * bare / size);

          if (value > best)
            {
              best = value;
              hair = answer;
            }
        }

      return TRUE;
    };

  /*  1.5 is nearly all of the places, and a sure answer  */
  for (gint i : ring)
    if (! look ({ scene.point (i) }) || best > 1.5f)
      break;

  return best > 0.6f;
}


/*  clothes  */

/*  the same mask in the part of the photo of another scene  */
static Mask
move_mask (const Mask  &mask,
           const Scene &from,
           const Scene &to)
{
  Mask moved (PIXELS, 0);

  for (gint i = 0; i < PIXELS; i++)
    {
      Point p = to.point (i);

      p.x += to.area.x - from.area.x;
      p.y += to.area.y - from.area.y;

      if (p.x >= 0 && p.y >= 0 && p.x < from.area.width && p.y < from.area.height)
        moved[i] = mask[from.index (p)];
    }

  return moved;
}

/*  Adds what is worn on the chest to the person. A white shirt is brighter than
 *  the rest of somebody, and is left out sometimes.
 */
static void
find_worn (Scene      &scene,
           const Mask &bare,
           const Mask &hair,
           Mask       &person)
{
  const gint nose = scene.index (scene.nose);

  for (const Point &p : { scene.at (0.0, 3.2), scene.at (-0.9, 3.0),
                          scene.at (0.9, 3.0), scene.at (0.0, 4.4) })
    {
      const gint i = scene.index (p);

      if (bare[i] || hair[i])
        continue;

      if (! scene.ask ({ p }, { scene.nose }))
        return;

      for (gint m : by_size (scene))
        {
          const Mask answer = scene.answer (m);
          const gint size   = count (answer);

          if (scene.scores[m] < 0.7f || answer[nose] || is_behind (answer) ||
              size > 0.6 * PIXELS                                          ||
              count_both (answer, bare) > 0.15 * size                      ||
              count_both (answer, hair) > 0.15 * size                      ||
              (count (person) > 0 && ! person[i] &&
               count_both (grow (answer, 2), person) < 8))
            continue;

          for (gint k = 0; k < PIXELS; k++)
            person[k] = person[k] || answer[k];
          break;
        }
    }
}

/*  Pieces which something in front of the person cuts off from the rest  */
static void
add_pieces (Scene          &scene,
            GArray         *faces,
            gint            face,
            const Mask     &person,
            const Mask     &hair,
            const Mask     &skin,
            Mask           &clothes)
{
  const Mask first      = clothes;
  const gint first_size = count (first);
  const gint nose       = scene.index (scene.nose);
  gint       x1 = GRID, x2 = 0;
  Mask       own (PIXELS);
  Mask       left (PIXELS);
  Mask       like (PIXELS);
  Mask       around (PIXELS);
  Lab        color, range;

  get_color (scene, first, 2.2f, { { 12.0f, 6.0f, 6.0f } }, &color, &range);

  for (gint i = 0; i < PIXELS; i++)
    {
      like[i] = ! skin[i] && is_color (scene.lab[i], color, range, 1.8f);
      own[i]  = skin[i] && person[i] && scene.down[i] > 1.3f;
      around[i] = first[i] || hair[i];

      if (first[i])
        {
          x1 = MIN (x1, i % GRID);
          x2 = MAX (x2, i % GRID + 1);
        }
    }

  own = open_mask (own);
  for (gint i = 0; i < PIXELS; i++)
    own[i] = own[i] || (hair[i] && scene.down[i] > 1.7f);

  const Mask wide = grow (around, 1);
  Mask       away (PIXELS);

  for (gint i = 0; i < PIXELS; i++)
    {
      left[i] = (like[i] && ! wide[i] &&
                 scene.down[i] > 0.4f && scene.down[i] < 7.0f &&
                 fabsf (scene.right[i]) < 4.6f);
      away[i] = ! around[i];
    }
  left = open_mask (left);

  const std::vector<gfloat> depth = get_depth (left);
  const std::vector<gfloat> far   = get_depth (away);
  const gdouble             pixel = (sqrt ((gdouble) scene.area.width *
                                           scene.area.height) /
                                     GRID / scene.frame.size);

  for (gint n = 0; n < 6; n++)
    {
      gint best = -1;

      for (gint i = 0; i < PIXELS; i++)
        if (left[i] && far[i] * pixel < 1.1 &&
            (best < 0 || depth[i] > depth[best]))
          best = i;

      if (best < 0 || depth[best] < 1.5f)
        break;

      for (gint i = 0; i < PIXELS; i++)
        if (scene.distance (i, best) < 0.45)
          left[i] = 0;

      if (! scene.ask ({ scene.point (best) }, { scene.nose }))
        break;

      for (gint m : by_size (scene))
        {
          const Mask answer = scene.answer (m);
          Mask       piece (PIXELS);
          gint       size = 0, good = 0, bottom = 0;
          gint       left_x = GRID, right_x = 0;
          gdouble    x = 0.0, y = 0.0, down = 0.0;
          gboolean   other = FALSE;

          if (scene.scores[m] < 0.6f || answer[nose] ||
              count (answer) > 0.7 * first_size)
            continue;

          for (gint i = 0; i < PIXELS; i++)
            {
              piece[i] = answer[i] && ! clothes[i] && ! hair[i];

              if (piece[i])
                {
                  const Point p = scene.point (i);

                  size++;
                  good   += like[i];
                  bottom += (i / GRID == GRID - 1);
                  left_x  = MIN (left_x,  i % GRID);
                  right_x = MAX (right_x, i % GRID + 1);
                  x      += p.x;
                  y      += p.y;
                  down   += scene.down[i];
                }
            }

          if (size < 4 || good < 0.75 * size || down / size < 1.7)
            continue;

          /*  a table, or the floor  */
          if (right_x - left_x > 1.05 * (x2 - x1) || bottom > 0.12 * GRID)
            continue;

          /*  somebody else, but not a face in a picture on the wall  */
          x = x / size + scene.area.x;
          y = y / size + scene.area.y;
          for (guint f = 0; f < faces->len; f++)
            {
              GimpFaceFrame frame;

              gimp_face_get_frame (&g_array_index (faces, GimpFace, f), &frame);

              if ((gint) f != face && frame.size > 0.5 * scene.frame.size &&
                  hypot (x - frame.x, y - frame.y) / frame.size <
                  hypot (x - scene.frame.x, y - scene.frame.y) / scene.frame.size)
                other = TRUE;
            }
          if (other)
            continue;

          /*  what is only next to the clothes may be a flag  */
          const gint touch = count_both (grow (piece, 4), own);
          const gint edge  = size - count (shrink (piece, 1));

          if (touch < 8 || touch < 0.12 * edge)
            continue;

          for (gint i = 0; i < PIXELS; i++)
            clothes[i] = clothes[i] || piece[i];
          break;
        }
    }
}

static gboolean
find_part (Scene          &scene,
           GeglBuffer     *photo,
           GArray         *faces,
           gint            face,
           GimpPersonPart  part,
           Mask           &mask);

static gboolean
find_clothes (Scene          &scene,
              GeglBuffer     *photo,
              GArray         *faces,
              gint            face,
              Mask           &clothes)
{
  const GimpFace *f = &g_array_index (faces, GimpFace, face);
  Mask            person;
  Mask            hair (PIXELS, 0);
  Mask            body (PIXELS);
  Mask            skin (PIXELS);
  gint            n_body = 0;
  gint            n_skin = 0;

  {
    /*  the same part as for the hair alone, so both fit together  */
    Scene close;
    Mask  found;

    if (scene_init (close, photo, f, 3.4, HAIR_BELOW) &&
        find_part (close, photo, faces, face, GIMP_PERSON_HAIR, found))
      hair = move_mask (found, close, scene);
  }

  if (! find_person (scene, person))
    return FALSE;

  /*  the face, and what is as bare as it: the neck, also in the shadow  */
  const Lab  color = get_skin (scene);
  const Lab  range = { { 26.0f, 9.0f, 11.0f } };
  const Lab  shade = { { 45.0f, 14.0f, 16.0f } };
  /*  in black and white everything has the color of skin  */
  const gboolean gray = hypot (color.c[1], color.c[2]) < 6.0;
  const gint     nose = scene.index (scene.nose);
  Mask           bare (PIXELS, 0);

  auto is_shade = [&] (gint i)
    {
      return (scene.lab[i].c[0] > 0.4f * color.c[0] &&
              is_color (scene.lab[i], color, shade, 1.0f));
    };

  if (scene.ask ({ scene.nose, scene.at (0.0, scene.chin + 0.25) }, {}))
    for (gint m : by_size (scene))
      {
        const Mask answer = scene.answer (m);
        gint       size   = 0;
        gint       like   = 0;

        for (gint i = 0; i < PIXELS; i++)
          if (answer[i] && ! hair[i])
            {
              size++;
              like += is_shade (i);
            }

        if (scene.scores[m] > 0.4f && answer[nose] && like > 0.8 * size &&
            (! gray || count (answer) < 0.4 * count (person)))
          {
            bare = answer;
            break;
          }
      }

  find_worn (scene, bare, hair, person);

  for (gint i = 0; i < PIXELS; i++)
    {
      gboolean neck;

      skin[i] = (is_color (scene.lab[i], color, range, 1.0f) ||
                 (bare[i] && is_shade (i)));
      /*  the shaded side of the neck  */
      neck    = (! gray && fabs (scene.right[i]) < 0.8 &&
                 scene.down[i] < scene.chin + 0.9 && is_shade (i));
      body[i] = (person[i] && ! hair[i] && ! bare[i] && ! neck &&
                 scene.down[i] > scene.chin + 0.05);

      n_body += body[i];
      n_skin += body[i] && skin[i];
    }

  /*  a beige coat is not skin  */
  clothes = body;
  if (n_skin < 0.5 * n_body && n_body - n_skin > 0.5 * scene.unit)
    for (gint i = 0; i < PIXELS; i++)
      clothes[i] = body[i] && ! skin[i];

  clothes = open_mask (clothes);

  std::vector<gint>       number;
  const std::vector<gint> sizes = get_islands (clothes, number);
  const gint              total = count (clothes);

  for (gint i = 0; i < PIXELS; i++)
    if (clothes[i] && sizes[number[i]] <= 0.04 * total)
      clothes[i] = 0;

  if (count (clothes) < 30)
    return FALSE;

  add_pieces (scene, faces, face, person, hair, skin, clothes);

  return TRUE;
}


/*  What was found is remembered: the hair is needed for the clothes too, and both
 *  are looked for before somebody asks for them.
 */
struct Remembered
{
  guint64        key;
  GimpPersonPart part;
  gboolean       found;
  Mask           mask;
};

#define MAX_REMEMBERED 24

static std::mutex            remembered_lock;
static std::mutex            looking[2];   /*  who asks for the same waits  */
static std::list<Remembered> remembered;

/*  The colors of the scene and where the face is  */
static guint64
get_key (const Scene &scene,
         GArray      *faces)
{
  const guint32 *colors = reinterpret_cast<const guint32 *> (scene.lab.data ());
  const gsize    n      = scene.lab.size () * sizeof (Lab) / sizeof (guint32);
  guint64        key    = 14695981039346656037ull;

  auto add = [&] (guint32 value) { key = (key ^ value) * 1099511628211ull; };

  for (gsize i = 0; i < n; i++)
    add (colors[i]);

  add (scene.index (scene.nose));
  add (scene.area.width);
  add (scene.area.height);
  add ((guint32) (scene.frame.size * 16.0));
  add (faces->len);

  return key;
}

static gboolean
find_part (Scene          &scene,
           GeglBuffer     *photo,
           GArray         *faces,
           gint            face,
           GimpPersonPart  part,
           Mask           &mask)
{
  std::lock_guard<std::mutex> one_at_a_time (looking[part]);
  const guint64               key = get_key (scene, faces);
  gboolean                    found;

  {
    std::lock_guard<std::mutex> guard (remembered_lock);

    for (const Remembered &r : remembered)
      if (r.key == key && r.part == part)
        {
          mask = r.mask;
          return r.found;
        }
  }

  if (part == GIMP_PERSON_HAIR)
    found = find_hair (scene, &g_array_index (faces, GimpFace, face), mask);
  else
    found = find_clothes (scene, photo, faces, face, mask);

  if (! exiting)
    {
      std::lock_guard<std::mutex> guard (remembered_lock);

      remembered.push_front ({ key, part, found, mask });
      if (remembered.size () > MAX_REMEMBERED)
        remembered.pop_back ();
    }

  return found;
}

/*  Looks at a larger part, if hair or clothes go on below  */
static Scene *
find_scene (Scene          &normal,
            Scene          &large,
            GeglBuffer     *photo,
            GArray         *faces,
            gint            face,
            GimpPersonPart  part,
            Mask           &mask)
{
  const GimpFace *f    = &g_array_index (faces, GimpFace, face);
  const gboolean  hair = (part == GIMP_PERSON_HAIR);
  Mask            more;

  if (! scene_init (normal, photo, f, hair ? 3.4 : 4.6, hair ? HAIR_BELOW : 7.5) ||
      ! find_part (normal, photo, faces, face, part, mask))
    return NULL;

  if (is_cut_off (normal, mask, photo) &&
      scene_init (large, photo, f, hair ? 4.6 : 7.0, hair ? 7.5 : 15.0) &&
      find_part (large, photo, faces, face, part, more))
    {
      mask = more;
      return &large;
    }

  return &normal;
}


/*  looking in advance  */

struct Prepare
{
  GeglBuffer *photo;
  GArray     *faces;
};

static GimpAsync *preparing = NULL;

static void
prepare_run (GimpAsync *async,
             gpointer   data)
{
  Prepare *prepare = (Prepare *) data;

  for (GimpPersonPart part : { GIMP_PERSON_HAIR, GIMP_PERSON_CLOTHES })
    for (guint i = 0; i < prepare->faces->len; i++)
      if (! exiting && ! gimp_async_is_canceled (async))
        {
          Scene normal;
          Scene large;
          Mask  mask;

          find_scene (normal, large, prepare->photo, prepare->faces, i, part,
                      mask);
        }

  gimp_async_finish (async, NULL);
}

static void
prepare_done (GimpAsync *async,
              gpointer   data)
{
  Prepare *prepare = (Prepare *) data;

  if (preparing == async)
    g_clear_object (&preparing);

  g_object_unref (prepare->photo);
  g_array_unref (prepare->faces);
  g_free (prepare);
}


/*  public functions  */

void
gimp_person_parts_prepare (GeglBuffer *photo,
                           GArray     *faces)
{
  Prepare *prepare;

  g_return_if_fail (GEGL_IS_BUFFER (photo));
  g_return_if_fail (faces != NULL);

  /*  a weak computer has enough to do  */
  if (faces->len == 0 || g_get_num_processors () < 8)
    return;

  if (preparing)
    {
      gimp_cancelable_cancel (GIMP_CANCELABLE (preparing));
      g_clear_object (&preparing);
    }

  prepare        = g_new0 (Prepare, 1);
  prepare->photo = GEGL_BUFFER (g_object_ref (photo));
  prepare->faces = g_array_copy (faces);

  preparing = gimp_parallel_run_async_independent_full (10, prepare_run, prepare);
  gimp_async_add_callback (preparing, prepare_done, prepare);
}

void
gimp_person_parts_exit (void)
{
  exiting = true;

  /*  don't pull GEGL away from under the thread  */
  if (preparing)
    {
      GimpAsync *async = GIMP_ASYNC (g_object_ref (preparing));

      gimp_cancelable_cancel (GIMP_CANCELABLE (async));
      gimp_waitable_wait (GIMP_WAITABLE (async));
      g_object_unref (async);
    }
}

GeglBuffer *
gimp_person_part_find (GeglBuffer     *photo,
                       GArray         *faces,
                       gint            face,
                       GimpPersonPart  part,
                       GeglRectangle  *area)
{
  Scene  normal;
  Scene  large;
  Scene *scene;
  Mask   mask;

  g_return_val_if_fail (GEGL_IS_BUFFER (photo), NULL);
  g_return_val_if_fail (faces != NULL && face >= 0 && face < (gint) faces->len,
                        NULL);

  scene = find_scene (normal, large, photo, faces, face, part, mask);

  if (! scene)
    return NULL;

  std::vector<gfloat> values (PIXELS);

  /*  a little soft, or the outline has the steps of the small mask  */
  for (gint i = 0; i < PIXELS; i++)
    {
      const gint x = i % GRID, y = i / GRID;
      gfloat     sum = 0.0f;
      gint       n   = 0;

      for (gint dy = -1; dy <= 1; dy++)
        for (gint dx = -1; dx <= 1; dx++)
          if (x + dx >= 0 && x + dx < GRID && y + dy >= 0 && y + dy < GRID)
            {
              const gint weight = (dx ? 1 : 2) * (dy ? 1 : 2);

              sum += weight * mask[i + dy * GRID + dx];
              n   += weight;
            }

      values[i] = sum / n - 0.5f;
    }

  *area = scene->area;

  return gimp_object_finder_render (scene->colors, values.data ());
}
