/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpsegmentation.cc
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

/*  Finds the outline of objects.
 *
 *  An image is split in object and background by a minimum cut, with a
 *  mixture of Gaussians in CIE Lab as color model of either side, which is
 *  estimated again from the result of each cut:
 *
 *    C. Rother, V. Kolmogorov, A. Blake, "GrabCut: Interactive foreground
 *    extraction using iterated graph cuts", SIGGRAPH 2004.
 *
 *  Growing a selection from a brush stroke follows the same idea as the
 *  "gegl:paint-select" operation by Thomas Manni:
 *
 *    J. Liu, J. Sun, H.-Y. Shum, "Paint selection", SIGGRAPH 2009.
 *
 *  Large images are cut at a low resolution first. The outline is then
 *  located again in a narrow band around it at each higher resolution. This
 *  gives pixel exact outlines in a time which mostly depends on the length
 *  of the outline and not on the size of the image.
 *
 *  Finally, the pixels which are crossed by the outline get the coverage
 *  that best explains their color as a mix of the colors on either side.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <vector>
#include <algorithm>

#include <gegl.h>

#include "maxflow/graph.cpp"

#include "gimpsegmentation.h"


#define COARSE_PIXELS     160000  /* size of the image for the first cut      */
#define MAX_SAMPLES       12000   /* pixels a color model is estimated from   */
#define N_COMPONENTS      5       /* Gaussians in a color model               */
#define N_EM_ITERATIONS   4
#define MIN_VARIANCE      4.0f    /* in CIE Lab units                         */
#define GAMMA             30.0f   /* weight of the outline against the colors */
#define MAX_UNARY         8.0f    /* limits the certainty of a color model    */
#define HARD_CAPACITY     1e6f
#define DISTANCE_BIAS     3.0f    /* keeps strokes from reaching far away      */
#define BAND_RADIUS       3       /* half width of the refined band           */
#define MATTE_WINDOW      5       /* where to look for colors of either side  */
#define MATTE_TILE_SIZE   256
#define MAX_MATTE_COST    8e6     /* pixels * radius, takes some seconds      */


typedef enum
{
  SEED_UNKNOWN,
  SEED_OBJECT,
  SEED_BACKGROUND,
  SEED_IGNORE,    /* not part of the image as far as the cut is concerned */
} Seed;

typedef maxflow::Graph<gfloat, gfloat, gdouble> CutGraph;

typedef std::vector<gfloat> FloatVector;
typedef std::vector<guint8> ByteVector;


/*  color model  */

/*  Other files have types with the same names, the linker must not mix them  */
namespace
{

struct Gaussian
{
  gfloat weight;
  gfloat mean[3];
  gfloat inverse[6];  /* xx xy xz yy yz zz */
  gfloat log_norm;
};

class ColorModel
{
public:
  bool   empty    (void) const { return n == 0; }

  void   estimate (const FloatVector &samples);

  gfloat cost     (const gfloat      *color) const
  {
    gfloat best = -1e10f;
    gfloat sum  = 0.0f;
    gfloat l[N_COMPONENTS];

    for (gint k = 0; k < n; k++)
      {
        l[k] = log_density (gaussians[k], color);
        best = MAX (best, l[k]);
      }

    for (gint k = 0; k < n; k++)
      if (l[k] > best - 10.0f)
        sum += expf (l[k] - best);

    return - (best + logf (sum));
  }

private:
  Gaussian gaussians[N_COMPONENTS];
  gint     n = 0;

  static gfloat log_density (const Gaussian &g,
                             const gfloat   *color)
  {
    gfloat x = color[0] - g.mean[0];
    gfloat y = color[1] - g.mean[1];
    gfloat z = color[2] - g.mean[2];

    return g.log_norm - 0.5f * (g.inverse[0] * x * x +
                                g.inverse[3] * y * y +
                                g.inverse[5] * z * z +
                                2.0f * (g.inverse[1] * x * y +
                                        g.inverse[2] * x * z +
                                        g.inverse[4] * y * z));
  }

  static void set_gaussian (Gaussian      &g,
                            gdouble        weight,
                            const gdouble *mean,
                            const gdouble *cov)
  {
    gdouble a = cov[0] + MIN_VARIANCE;
    gdouble b = cov[1];
    gdouble c = cov[2];
    gdouble d = cov[3] + MIN_VARIANCE;
    gdouble e = cov[4];
    gdouble f = cov[5] + MIN_VARIANCE;
    gdouble det;

    det = (a * (d * f - e * e) - b * (b * f - c * e) + c * (b * e - c * d));
    det = MAX (det, 1e-6);

    g.weight     = weight;
    g.mean[0]    = mean[0];
    g.mean[1]    = mean[1];
    g.mean[2]    = mean[2];
    g.inverse[0] = (d * f - e * e) / det;
    g.inverse[1] = (c * e - b * f) / det;
    g.inverse[2] = (b * e - c * d) / det;
    g.inverse[3] = (a * f - c * c) / det;
    g.inverse[4] = (b * c - a * e) / det;
    g.inverse[5] = (a * d - b * b) / det;
    g.log_norm   = log (MAX (weight, 1e-6)) - 0.5 * log (det);
  }
};

}

void
ColorModel::estimate (const FloatVector &samples)
{
  const gint          n_samples = samples.size () / 3;
  std::vector<gfloat> resp (n_samples * N_COMPONENTS, 0.0f);
  gfloat              centers[N_COMPONENTS][3];
  std::vector<gfloat> nearest (n_samples, 1e10f);
  gint                index = 0;

  n = 0;

  if (n_samples == 0)
    return;

  /*  the initial centers are spread out as in k-means++, but always choosing
   *  the most distant sample would pick outliers: use a high quantile instead
   */
  n = MIN (N_COMPONENTS, n_samples);

  for (gint k = 0; k < n; k++)
    {
      memcpy (centers[k], &samples[3 * index], 3 * sizeof (gfloat));

      std::vector<std::pair<gfloat, gint>> order (n_samples);

      for (gint i = 0; i < n_samples; i++)
        {
          gfloat dx = samples[3 * i + 0] - centers[k][0];
          gfloat dy = samples[3 * i + 1] - centers[k][1];
          gfloat dz = samples[3 * i + 2] - centers[k][2];

          nearest[i] = MIN (nearest[i], dx * dx + dy * dy + dz * dz);
          order[i]   = std::make_pair (nearest[i], i);
        }

      auto nth = order.begin () + (gint) (0.95 * (n_samples - 1));

      std::nth_element (order.begin (), nth, order.end ());
      index = nth->second;
    }

  for (gint iter = 0; iter < N_EM_ITERATIONS + 4; iter++)
    {
      gdouble weight[N_COMPONENTS]  = { 0.0, };
      gdouble mean[N_COMPONENTS][3] = { { 0.0, }, };
      gdouble cov[N_COMPONENTS][6]  = { { 0.0, }, };
      gboolean kmeans               = iter < 4;

      for (gint i = 0; i < n_samples; i++)
        {
          const gfloat *s = &samples[3 * i];
          gfloat        r[N_COMPONENTS] = { 0.0f, };

          if (kmeans)
            {
              gfloat best = 1e10f;
              gint   b    = 0;

              for (gint k = 0; k < n; k++)
                {
                  gfloat dx = s[0] - centers[k][0];
                  gfloat dy = s[1] - centers[k][1];
                  gfloat dz = s[2] - centers[k][2];
                  gfloat d  = dx * dx + dy * dy + dz * dz;

                  if (d < best)
                    {
                      best = d;
                      b    = k;
                    }
                }

              r[b] = 1.0f;
            }
          else
            {
              gfloat best = -1e10f;
              gfloat sum  = 0.0f;

              for (gint k = 0; k < n; k++)
                {
                  r[k] = log_density (gaussians[k], s);
                  best = MAX (best, r[k]);
                }

              for (gint k = 0; k < n; k++)
                {
                  r[k] = expf (MAX (r[k] - best, -50.0f));
                  sum += r[k];
                }

              for (gint k = 0; k < n; k++)
                r[k] /= sum;
            }

          for (gint k = 0; k < n; k++)
            {
              if (r[k] <= 1e-4f)
                continue;

              weight[k] += r[k];

              for (gint c = 0; c < 3; c++)
                mean[k][c] += r[k] * s[c];

              cov[k][0] += r[k] * s[0] * s[0];
              cov[k][1] += r[k] * s[0] * s[1];
              cov[k][2] += r[k] * s[0] * s[2];
              cov[k][3] += r[k] * s[1] * s[1];
              cov[k][4] += r[k] * s[1] * s[2];
              cov[k][5] += r[k] * s[2] * s[2];
            }
        }

      for (gint k = 0; k < n; k++)
        {
          if (weight[k] > 0.0)
            {
              for (gint c = 0; c < 3; c++)
                mean[k][c] /= weight[k];

              for (gint c = 0; c < 6; c++)
                cov[k][c] /= weight[k];

              cov[k][0] -= mean[k][0] * mean[k][0];
              cov[k][1] -= mean[k][0] * mean[k][1];
              cov[k][2] -= mean[k][0] * mean[k][2];
              cov[k][3] -= mean[k][1] * mean[k][1];
              cov[k][4] -= mean[k][1] * mean[k][2];
              cov[k][5] -= mean[k][2] * mean[k][2];

              for (gint c = 0; c < 3; c++)
                centers[k][c] = mean[k][c];
            }

          set_gaussian (gaussians[k], weight[k] / n_samples, mean[k], cov[k]);
        }
    }
}


/*  an image at one resolution  */

namespace
{

struct Level
{
  gint        width;
  gint        height;
  FloatVector colors;   /* CIE Lab */
  ByteVector  seeds;
  ByteVector  object;   /* the result: 1 inside, 0 outside */

  gfloat      beta;     /* contrast of the image */
};

}

static const gint neighbor_x[4] = { 1, 0, 1, -1 };
static const gint neighbor_y[4] = { 0, 1, 1,  1 };

static inline gfloat
color_distance2 (const gfloat *a,
                 const gfloat *b)
{
  gfloat x = a[0] - b[0];
  gfloat y = a[1] - b[1];
  gfloat z = a[2] - b[2];

  return x * x + y * y + z * z;
}

static void
level_init_contrast (Level &level)
{
  gdouble sum   = 0.0;
  gint64  count = 0;
  gint    step  = MAX (1, level.height / 512);

  for (gint y = 0; y < level.height - 1; y += step)
    for (gint x = 0; x < level.width - 1; x++)
      {
        gsize i = (gsize) y * level.width + x;

        sum += color_distance2 (&level.colors[3 * i], &level.colors[3 * (i + 1)]);
        sum += color_distance2 (&level.colors[3 * i],
                                &level.colors[3 * (i + level.width)]);
        count += 2;
      }

  level.beta = count ? 1.0 / (2.0 * MAX (sum / count, 0.5)) : 1.0;
}

static void
level_get_samples (const Level      &level,
                   const ByteVector &classes,
                   guint8            value,
                   FloatVector      &samples)
{
  gsize count = std::count (classes.begin (), classes.end (), value);
  gsize step  = MAX ((gsize) 1, count / MAX_SAMPLES);
  gsize n     = 0;

  samples.clear ();

  for (gsize i = 0; i < classes.size (); i++)
    if (classes[i] == value && level.seeds[i] != SEED_IGNORE)
      {
        /*  scatter the samples, or they line up with the pixel grid  */
        if ((n + (n / step) * 7) % step == 0)
          samples.insert (samples.end (),
                          &level.colors[3 * i], &level.colors[3 * i] + 3);
        n++;
      }
}

/*  Computes the cut, but only for the pixels where @active is set. The other
 *  ones keep what they are in level.object.
 */
static void
level_cut (Level            &level,
           const ByteVector &active,
           const ColorModel &object_model,
           const ColorModel &background_model,
           const gfloat     *bias)
{
  const gint        w = level.width;
  const gint        h = level.height;
  std::vector<gint> nodes (active.size (), -1);
  gint              n_nodes = 0;

  for (gsize i = 0; i < active.size (); i++)
    if (active[i] && level.seeds[i] != SEED_IGNORE)
      nodes[i] = n_nodes++;

  if (n_nodes == 0)
    return;

  CutGraph graph (n_nodes, n_nodes * 4);

  graph.add_node (n_nodes);

  for (gint y = 0; y < h; y++)
    for (gint x = 0; x < w; x++)
      {
        gsize         i  = (gsize) y * w + x;
        gint          id = nodes[i];
        const gfloat *c  = &level.colors[3 * i];

        if (id >= 0)
          {
            if (level.seeds[i] == SEED_OBJECT)
              {
                graph.add_tweights (id, HARD_CAPACITY, 0.0f);
              }
            else if (level.seeds[i] == SEED_BACKGROUND)
              {
                graph.add_tweights (id, 0.0f, HARD_CAPACITY);
              }
            else if (! object_model.empty () && ! background_model.empty ())
              {
                gfloat d = background_model.cost (c) - object_model.cost (c);

                d = CLAMP (d, -MAX_UNARY, MAX_UNARY);

                if (bias)
                  d -= bias[i];

                if (d > 0.0f)
                  graph.add_tweights (id, d, 0.0f);
                else
                  graph.add_tweights (id, 0.0f, -d);
              }
          }

        for (gint k = 0; k < 4; k++)
          {
            gint  nx = x + neighbor_x[k];
            gint  ny = y + neighbor_y[k];
            gsize j;
            gint  id2;

            if (nx < 0 || nx >= w || ny >= h)
              continue;

            j   = (gsize) ny * w + nx;
            id2 = nodes[j];

            if ((id < 0 && id2 < 0)              ||
                level.seeds[i] == SEED_IGNORE    ||
                level.seeds[j] == SEED_IGNORE)
              continue;

            gfloat weight = expf (- level.beta *
                                  color_distance2 (c, &level.colors[3 * j]));

            weight = GAMMA * (weight + 0.02f);

            if (k > 1)
              weight *= (gfloat) (1.0 / G_SQRT2);

            if (id >= 0 && id2 >= 0)
              {
                graph.add_edge (id, id2, weight, weight);
              }
            else
              {
                /*  the pixel on the other side is fixed  */
                gint     node   = id >= 0 ? id : id2;
                gboolean object = level.object[id >= 0 ? j : i];

                graph.add_tweights (node,
                                    object ? weight : 0.0f,
                                    object ? 0.0f   : weight);
              }
          }
      }

  graph.maxflow ();

  for (gsize i = 0; i < nodes.size (); i++)
    if (nodes[i] >= 0)
      level.object[i] = (graph.what_segment (nodes[i]) == CutGraph::SOURCE);
}

/*  Chessboard distance to the outline, up to @radius: 1 for the pixels which
 *  touch the outline, 0 for the pixels which are further away than @radius.
 */
static void
outline_distance (const ByteVector &object,
                  gint              width,
                  gint              height,
                  gint              radius,
                  ByteVector       &distance)
{
  std::vector<gsize> front;
  std::vector<gsize> next;

  distance.assign (object.size (), 0);

  for (gint y = 0; y < height; y++)
    for (gint x = 0; x < width; x++)
      {
        gsize i = (gsize) y * width + x;

        if ((x > 0          && object[i - 1]     != object[i]) ||
            (x < width - 1  && object[i + 1]     != object[i]) ||
            (y > 0          && object[i - width] != object[i]) ||
            (y < height - 1 && object[i + width] != object[i]))
          {
            distance[i] = 1;
            front.push_back (i);
          }
      }

  for (gint d = 2; d <= radius && ! front.empty (); d++)
    {
      next.clear ();

      for (gsize i : front)
        {
          gint x = i % width;
          gint y = i / width;

          for (gint ny = MAX (y - 1, 0); ny <= MIN (y + 1, height - 1); ny++)
            for (gint nx = MAX (x - 1, 0); nx <= MIN (x + 1, width - 1); nx++)
              {
                gsize j = (gsize) ny * width + nx;

                if (! distance[j])
                  {
                    distance[j] = d;
                    next.push_back (j);
                  }
              }
        }

      front.swap (next);
    }
}

/*  Labels the connected areas where level.object is @value and flips the ones
 *  which @keep refuses.
 */
template <typename Keep>
static void
level_filter_areas (Level  &level,
                    guint8  value,
                    Keep    keep)
{
  const gint         w = level.width;
  const gint         h = level.height;
  ByteVector         visited (level.object.size (), 0);
  std::vector<gsize> area;

  for (gsize start = 0; start < level.object.size (); start++)
    {
      if (visited[start] || level.object[start] != value)
        continue;

      area.clear ();
      area.push_back (start);
      visited[start] = 1;

      for (gsize n = 0; n < area.size (); n++)
        {
          gsize i = area[n];
          gint  x = i % w;
          gint  y = i / w;

#define VISIT(j)                                         \
          if (! visited[j] && level.object[j] == value) \
            {                                            \
              visited[j] = 1;                            \
              area.push_back (j);                        \
            }

          if (x > 0)     VISIT (i - 1);
          if (x < w - 1) VISIT (i + 1);
          if (y > 0)     VISIT (i - w);
          if (y < h - 1) VISIT (i + w);

#undef VISIT
        }

      if (! keep (area))
        for (gsize i : area)
          level.object[i] = ! value;
    }
}

/*  Removes what the matting found around the outline but is not connected to
 *  the inside of the object. It is a part of the background with a similar
 *  color.
 */
static void
remove_specks (FloatVector      &alpha,
               const ByteVector &object,
               const ByteVector &distance,
               gint              width,
               gint              height)
{
  const gfloat       min_alpha = 0.02f;
  ByteVector         visited (alpha.size (), 0);
  std::vector<gsize> area;

  for (gsize i = 0; i < alpha.size (); i++)
    if (object[i] && ! distance[i])
      {
        visited[i] = 1;
        area.push_back (i);
      }

  /*  everything is close to the outline of a thin object  */
  if (area.empty ())
    return;

  for (gsize n = 0; n < area.size (); n++)
    {
      gint x = area[n] % width;
      gint y = area[n] / width;

      for (gint ny = MAX (y - 1, 0); ny <= MIN (y + 1, height - 1); ny++)
        for (gint nx = MAX (x - 1, 0); nx <= MIN (x + 1, width - 1); nx++)
          {
            gsize j = (gsize) ny * width + nx;

            if (! visited[j])
              {
                /*  the faint border of what is connected stays, too  */
                visited[j] = 1;

                if (alpha[j] >= min_alpha)
                  area.push_back (j);
              }
          }
    }

  for (gsize i = 0; i < alpha.size (); i++)
    if (! visited[i])
      alpha[i] = 0.0f;
}

/*  Separates the unknown pixels of @tile, which are 0.5 in @known. @margin is
 *  how much of what is around @tile to look at.
 */
static void
compute_matte (GeglBuffer          *image,
               GeglBuffer          *trimap,
               const GeglRectangle *tile,
               gint                 margin,
               gint                 levels,
               const FloatVector   &known,
               gint                 width,
               FloatVector         &values)
{
  GeglRectangle  area   = { tile->x - margin, tile->y - margin,
                            tile->width  + 2 * margin,
                            tile->height + 2 * margin };
  GeglBuffer    *alpha  = NULL;
  GeglBuffer    *tile_image;
  GeglBuffer    *tile_trimap;
  GeglNode      *graph;
  GeglNode      *image_node;
  GeglNode      *trimap_node;
  GeglNode      *matting_node;
  GeglNode      *output_node;
  FloatVector    row (tile->width);
  gboolean       any    = FALSE;

  for (gint y = tile->y; y < tile->y + tile->height && ! any; y++)
    for (gint x = tile->x; x < tile->x + tile->width && ! any; x++)
      any = (known[(gsize) y * width + x] == 0.5f);

  if (! any)
    return;

  gegl_rectangle_intersect (&area, &area, gegl_buffer_get_extent (image));

  GeglRectangle local = { 0, 0, area.width, area.height };

  tile_image  = gegl_buffer_new (&local, gegl_buffer_get_format (image));
  tile_trimap = gegl_buffer_new (&local, gegl_buffer_get_format (trimap));

  gegl_buffer_copy (image,  &area, GEGL_ABYSS_NONE, tile_image,  &local);
  gegl_buffer_copy (trimap, &area, GEGL_ABYSS_NONE, tile_trimap, &local);

  graph       = gegl_node_new ();
  image_node  = gegl_node_new_child (graph,
                                     "operation", "gegl:buffer-source",
                                     "buffer",    tile_image,
                                     NULL);
  trimap_node = gegl_node_new_child (graph,
                                     "operation", "gegl:buffer-source",
                                     "buffer",    tile_trimap,
                                     NULL);
  output_node = gegl_node_new_child (graph,
                                     "operation", "gegl:buffer-sink",
                                     "buffer",    &alpha,
                                     "format",    NULL,
                                     NULL);

  if (gegl_has_operation ("gegl:matting-levin"))
    {
      matting_node = gegl_node_new_child (graph,
                                          "operation",     "gegl:matting-levin",
                                          "levels",        levels,
                                          "active_levels", 1,
                                          NULL);
    }
  else
    {
      matting_node = gegl_node_new_child (graph,
                                          "operation",  "gegl:matting-global",
                                          "iterations", 5,
                                          NULL);
    }

  gegl_node_connect (image_node,   "output", matting_node, "input");
  gegl_node_connect (trimap_node,  "output", matting_node, "aux");
  gegl_node_connect (matting_node, "output", output_node,  "input");
  gegl_node_process (output_node);

  if (alpha)
    {
      for (gint y = 0; y < tile->height; y++)
        {
          gsize offset = (gsize) (tile->y + y) * width + tile->x;

          gegl_buffer_get (alpha,
                           GEGL_RECTANGLE (tile->x - area.x,
                                           tile->y - area.y + y,
                                           tile->width, 1),
                           1.0, babl_format ("Y' float"), row.data (),
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

          for (gint x = 0; x < tile->width; x++)
            if (known[offset + x] == 0.5f)
              values[offset + x] = CLAMP (row[x], 0.0f, 1.0f);
        }

      g_object_unref (alpha);
    }

  g_object_unref (graph);
  g_object_unref (tile_image);
  g_object_unref (tile_trimap);
}


/*  reading buffers  */

static void
read_colors (GeglBuffer          *colors,
             const GeglRectangle *roi,
             gint                 factor,
             Level               &level)
{
  const Babl *format = babl_format_with_space ("CIE Lab float", NULL);

  level.width  = (roi->width  + factor - 1) / factor;
  level.height = (roi->height + factor - 1) / factor;
  level.colors.assign ((gsize) level.width * level.height * 3, 0.0f);

  gegl_parallel_distribute_range (
    level.height, 65536.0 / ((gdouble) roi->width * factor),
    [&] (gint offset, gint size)
    {
      /*  plain averages of blocks of pixels, a strip at a time  */
      FloatVector strip (factor > 1 ? (gsize) roi->width * factor * 3 : 0);

      for (gint y = offset; y < offset + size; y++)
        {
          gint           rows = MIN (factor, roi->height - y * factor);
          GeglRectangle  rect = { roi->x, roi->y + y * factor, roi->width, rows };
          gfloat        *dest = &level.colors[(gsize) y * level.width * 3];

          if (factor == 1)
            {
              gegl_buffer_get (colors, &rect, 1.0, format, dest,
                               GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
              continue;
            }

          gegl_buffer_get (colors, &rect, 1.0, format, strip.data (),
                           GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);

          for (gint sy = 0; sy < rows; sy++)
            {
              const gfloat *src = &strip[(gsize) sy * roi->width * 3];

              for (gint sx = 0; sx < roi->width; sx++, src += 3)
                {
                  gfloat *d = dest + 3 * (sx / factor);

                  d[0] += src[0];
                  d[1] += src[1];
                  d[2] += src[2];
                }
            }

          for (gint x = 0; x < level.width; x++)
            {
              gfloat n = rows * MIN (factor, roi->width - x * factor);

              dest[3 * x + 0] /= n;
              dest[3 * x + 1] /= n;
              dest[3 * x + 2] /= n;
            }
        }
    });
}

static void
read_mask (GeglBuffer          *mask,
           const GeglRectangle *roi,
           ByteVector          &pixels)
{
  pixels.resize ((gsize) roi->width * roi->height);

  gegl_parallel_distribute_range (
    roi->height, 65536.0 / roi->width,
    [&] (gint offset, gint size)
    {
      FloatVector row (roi->width);

      for (gint y = offset; y < offset + size; y++)
        {
          GeglRectangle rect = { roi->x, roi->y + y, roi->width, 1 };

          gegl_buffer_get (mask, &rect, 1.0, babl_format ("Y float"),
                           row.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

          for (gint x = 0; x < roi->width; x++)
            pixels[(gsize) y * roi->width + x] = row[x] >= 0.5f;
        }
    });
}

static void
read_alpha_seeds (GeglBuffer          *colors,
                  const GeglRectangle *roi,
                  ByteVector          &seeds)
{
  /*  fully transparent pixels have no meaningful color, and are no object  */
  if (! babl_format_has_alpha (gegl_buffer_get_format (colors)))
    return;

  FloatVector row (roi->width);

  for (gint y = 0; y < roi->height; y++)
    {
      GeglRectangle rect = { roi->x, roi->y + y, roi->width, 1 };

      gegl_buffer_get (colors, &rect, 1.0, babl_format ("A float"), row.data (),
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint x = 0; x < roi->width; x++)
        if (row[x] <= 0.0f)
          seeds[(gsize) y * roi->width + x] = SEED_BACKGROUND;
    }
}

/*  A block of pixels is part of the object or of the background when all of
 *  its known pixels say so, and unknown otherwise. This way, no seed gets
 *  lost, however thin it is.
 */
static void
reduce_seeds (const ByteVector &seeds,
              gint              width,
              gint              height,
              gint              factor,
              Level            &level)
{
  level.seeds.assign ((gsize) level.width * level.height, SEED_UNKNOWN);

  for (gint y = 0; y < level.height; y++)
    for (gint x = 0; x < level.width; x++)
      {
        gint n[4] = { 0, };

        for (gint sy = y * factor; sy < MIN ((y + 1) * factor, height); sy++)
          for (gint sx = x * factor; sx < MIN ((x + 1) * factor, width); sx++)
            n[seeds[(gsize) sy * width + sx]]++;

        guint8 seed = SEED_UNKNOWN;

        if (n[SEED_OBJECT] && ! n[SEED_BACKGROUND])
          seed = SEED_OBJECT;
        else if (n[SEED_BACKGROUND] && ! n[SEED_OBJECT])
          seed = (n[SEED_UNKNOWN] ? SEED_UNKNOWN : SEED_BACKGROUND);
        else if (n[SEED_IGNORE] && ! n[SEED_UNKNOWN])
          seed = SEED_IGNORE;

        level.seeds[(gsize) y * level.width + x] = seed;
      }
}


/*  the outline at full resolution  */

/*  Reduces @roi, @seeds and @coarse to the surroundings of the object, so that
 *  the high resolutions of the rest of the image do not need to be looked at.
 */
static void
crop_to_object (GeglRectangle *roi,
                ByteVector    &seeds,
                Level         &coarse,
                gint           factor)
{
  const gint    margin = 8;
  Level         level;
  ByteVector    cropped;
  GeglRectangle rect;
  gint          x1 = coarse.width;
  gint          y1 = coarse.height;
  gint          x2 = 0;
  gint          y2 = 0;

  for (gint y = 0; y < coarse.height; y++)
    for (gint x = 0; x < coarse.width; x++)
      if (coarse.object[(gsize) y * coarse.width + x])
        {
          x1 = MIN (x1, x);
          y1 = MIN (y1, y);
          x2 = MAX (x2, x + 1);
          y2 = MAX (y2, y + 1);
        }

  if (x1 >= x2)
    x1 = y1 = 0, x2 = y2 = 1;

  x1 = MAX (x1 - margin, 0);
  y1 = MAX (y1 - margin, 0);
  x2 = MIN (x2 + margin, coarse.width);
  y2 = MIN (y2 + margin, coarse.height);

  level.width  = x2 - x1;
  level.height = y2 - y1;
  level.beta   = coarse.beta;

  for (gint y = y1; y < y2; y++)
    {
      auto row = coarse.object.begin () + (gsize) y * coarse.width;

      level.object.insert (level.object.end (), row + x1, row + x2);
    }

  rect.x      = x1 * factor;
  rect.y      = y1 * factor;
  rect.width  = MIN (x2 * factor, roi->width)  - rect.x;
  rect.height = MIN (y2 * factor, roi->height) - rect.y;

  cropped.reserve ((gsize) rect.width * rect.height);

  for (gint y = rect.y; y < rect.y + rect.height; y++)
    {
      auto row = seeds.begin () + (gsize) y * roi->width + rect.x;

      cropped.insert (cropped.end (), row, row + rect.width);
    }

  seeds.swap (cropped);
  std::swap (coarse, level);

  rect.x += roi->x;
  rect.y += roi->y;
  *roi    = rect;
}

/*  Follows the outline of @coarse, which is @factor times smaller, up to full
 *  resolution. @seeds are the full resolution seeds.
 */
static void
refine_outline (GeglBuffer          *colors,
                const GeglRectangle *roi,
                const ByteVector    &seeds,
                Level               &coarse,
                gint                 factor,
                const ColorModel    &object_model,
                const ColorModel    &background_model,
                Level               &full)
{
  Level level = coarse;

  while (factor > 1)
    {
      Level      finer;
      ByteVector distance;

      factor /= 2;

      read_colors (colors, roi, factor, finer);
      level_init_contrast (finer);

      if (factor == 1)
        finer.seeds = seeds;
      else
        reduce_seeds (seeds, roi->width, roi->height, factor, finer);

      finer.object.resize (finer.seeds.size ());

      for (gint y = 0; y < finer.height; y++)
        for (gint x = 0; x < finer.width; x++)
          {
            gsize  i = (gsize) y * finer.width + x;
            guint8 s = finer.seeds[i];

            if (s == SEED_OBJECT)
              finer.object[i] = 1;
            else if (s == SEED_BACKGROUND)
              finer.object[i] = 0;
            else
              finer.object[i] =
                level.object[(gsize) (y / 2) * level.width + x / 2];
          }

      outline_distance (finer.object, finer.width, finer.height,
                        BAND_RADIUS, distance);

      level_cut (finer, distance, object_model, background_model, NULL);

      std::swap (level, finer);
    }

  std::swap (full, level);
}

/*  Replaces the hard steps of level.object by the coverage of the pixels.  */
static void
compute_coverage (const Level &level,
                  FloatVector &coverage)
{
  const gint w = level.width;
  const gint h = level.height;
  ByteVector distance;

  coverage.assign (level.object.begin (), level.object.end ());

  outline_distance (level.object, w, h, MATTE_WINDOW + 1, distance);

  for (gint y = 0; y < h; y++)
    for (gint x = 0; x < w; x++)
      {
        gsize   i         = (gsize) y * w + x;
        gdouble sum[2][3] = { { 0.0, }, };
        gdouble weight[2] = { 0.0, 0.0 };
        gdouble smooth    = 0.0;
        gdouble n_smooth  = 0.0;

        if (distance[i] == 0 || distance[i] > 2)
          continue;

        for (gint ny = MAX (y - MATTE_WINDOW, 0);
             ny <= MIN (y + MATTE_WINDOW, h - 1);
             ny++)
          for (gint nx = MAX (x - MATTE_WINDOW, 0);
               nx <= MIN (x + MATTE_WINDOW, w - 1);
               nx++)
            {
              gsize   j    = (gsize) ny * w + nx;
              gint    side = level.object[j];
              gint    d2   = (nx - x) * (nx - x) + (ny - y) * (ny - y);
              gdouble g;

              if (level.seeds[j] == SEED_IGNORE)
                continue;

              if (d2 <= 2)
                {
                  g = (d2 == 0 ? 4.0 : d2 == 1 ? 2.0 : 1.0);

                  smooth   += g * side;
                  n_smooth += g;
                }

              /*  the pixels next to the outline may be mixed themselves  */
              if (distance[j] == 1 || distance[j] == 2)
                continue;

              g = 1.0 / (1.0 + d2);

              for (gint c = 0; c < 3; c++)
                sum[side][c] += g * level.colors[3 * j + c];

              weight[side] += g;
            }

        smooth = n_smooth > 0.0 ? smooth / n_smooth : level.object[i];

        if (weight[0] > 0.0 && weight[1] > 0.0)
          {
            gdouble dot    = 0.0;
            gdouble length = 0.0;
            gdouble rest   = 0.0;
            gdouble alpha;
            gdouble trust;

            for (gint c = 0; c < 3; c++)
              {
                gdouble b = sum[0][c] / weight[0];
                gdouble o = sum[1][c] / weight[1];

                dot    += (level.colors[3 * i + c] - b) * (o - b);
                length += (o - b) * (o - b);
              }

            alpha = CLAMP (dot / MAX (length, 1e-3), 0.0, 1.0);

            for (gint c = 0; c < 3; c++)
              {
                gdouble b = sum[0][c] / weight[0];
                gdouble o = sum[1][c] / weight[1];
                gdouble r = level.colors[3 * i + c] - (b + alpha * (o - b));

                rest += r * r;
              }

            /*  only trust the colors when both sides are clearly different
             *  and when the pixel really is a mix of them
             */
            trust = length / (length + 100.0 + 4.0 * rest);

            /*  a second pixel away from the outline, the mix only is
             *  plausible when it is close to what the pixel already is
             */
            if (distance[i] == 2 && fabs (alpha - level.object[i]) > 0.5)
              alpha = level.object[i];

            smooth = trust * alpha + (1.0 - trust) * smooth;
          }

        coverage[i] = smooth;
      }
}

static void
write_mask (GeglBuffer          *mask,
            const GeglRectangle *roi,
            const FloatVector   &coverage)
{
  gegl_buffer_set (mask, roi, 0, babl_format ("Y float"),
                   coverage.data (), GEGL_AUTO_ROWSTRIDE);
}

static void
write_level (GeglBuffer          *mask,
             const GeglRectangle *roi,
             const Level         &level,
             gboolean             smooth_edges)
{
  FloatVector coverage;

  if (smooth_edges)
    compute_coverage (level, coverage);
  else
    coverage.assign (level.object.begin (), level.object.end ());

  write_mask (mask, roi, coverage);
}

static gint
get_coarse_factor (const GeglRectangle *roi)
{
  gint factor = 1;

  while ((gdouble) (roi->width / factor) * (roi->height / factor) >
         COARSE_PIXELS)
    factor *= 2;

  return factor;
}

static GeglBuffer *
new_mask (GeglBuffer *colors)
{
  return gegl_buffer_new (gegl_buffer_get_extent (colors),
                          babl_format ("Y float"));
}


/*  public functions  */

/**
 * gimp_segmentation_grow_stroke:
 * @colors:       the image
 * @selection:    what is selected already
 * @selection_x:  position of @colors in @selection
 * @selection_y:  position of @colors in @selection
 * @stroke:       where the user painted
 * @subtract:     whether the user painted on what should not be selected
 * @smooth_edges: whether to compute the coverage of the pixels on the outline
 *
 * Extends a brush stroke to the object that it was painted on.
 *
 * Returns: (transfer full): the area to add to the selection, or to
 *          subtract from it.
 **/
GeglBuffer *
gimp_segmentation_grow_stroke (GeglBuffer *colors,
                               GeglBuffer *selection,
                               gint        selection_x,
                               gint        selection_y,
                               GeglBuffer *stroke,
                               gboolean    subtract,
                               gboolean    smooth_edges)
{
  GeglBuffer    *mask;
  GeglRectangle  roi;
  GeglRectangle  selection_roi;
  ByteVector     selected;
  ByteVector     painted;
  ByteVector     seeds;
  Level          coarse;
  Level          full;
  ColorModel     object_model;
  ColorModel     background_model;
  FloatVector    samples;
  gint           factor;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (selection), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (stroke), NULL);

  mask = new_mask (colors);
  roi  = *gegl_buffer_get_extent (colors);

  selection_roi    = roi;
  selection_roi.x += selection_x;
  selection_roi.y += selection_y;

  read_mask (selection, &selection_roi, selected);
  read_mask (stroke, &roi, painted);

  /*  "object" is what gets added or subtracted. The rest of the image can
   *  not change, but tells about the colors.
   */
  seeds.assign (painted.size (), SEED_UNKNOWN);

  read_alpha_seeds (colors, &roi, seeds);

  gboolean any = FALSE;

  for (gsize i = 0; i < seeds.size (); i++)
    {
      if (painted[i])
        {
          seeds[i] = SEED_OBJECT;

          if (! selected[i] == ! subtract)
            any = TRUE;
        }
      else if (! selected[i] == ! ! subtract)
        {
          seeds[i] = SEED_OBJECT;
        }
    }

  /*  nothing to do when only painting on what is selected already  */
  if (! any)
    return mask;

  factor = get_coarse_factor (&roi);

  read_colors (colors, &roi, factor, coarse);
  level_init_contrast (coarse);
  reduce_seeds (seeds, roi.width, roi.height, factor, coarse);

  coarse.object.assign (coarse.seeds.size (), 0);

  /*  the stroke at the coarse resolution  */
  ByteVector stroke_coarse (coarse.seeds.size (), 0);
  gint       x1 = coarse.width;
  gint       y1 = coarse.height;
  gint       x2 = 0;
  gint       y2 = 0;

  for (gint y = 0; y < roi.height; y++)
    for (gint x = 0; x < roi.width; x++)
      if (painted[(gsize) y * roi.width + x])
        {
          gint cx = x / factor;
          gint cy = y / factor;

          stroke_coarse[(gsize) cy * coarse.width + cx] = 1;

          x1 = MIN (x1, cx);
          y1 = MIN (y1, cy);
          x2 = MAX (x2, cx);
          y2 = MAX (y2, cy);
        }

  /*  the colors of the stroke, and of what it is connected to, matter. Areas
   *  which were selected before somewhere else do not.
   */
  level_get_samples (coarse, stroke_coarse, 1, samples);
  object_model.estimate (samples);

  /*  The farther away from the stroke, the more likely something is another
   *  object which happens to have the same colors.
   */
  FloatVector bias (coarse.seeds.size ());
  gfloat      reach = MAX (hypotf (x2 - x1 + 1, y2 - y1 + 1),
                           0.1f * hypotf (coarse.width, coarse.height));

  for (gint y = 0; y < coarse.height; y++)
    for (gint x = 0; x < coarse.width; x++)
      {
        gfloat dx = MAX (0, MAX (x1 - x, x - x2));
        gfloat dy = MAX (0, MAX (y1 - y, y - y2));

        bias[(gsize) y * coarse.width + x] = DISTANCE_BIAS * hypotf (dx, dy) / reach;
      }

  ByteVector active (coarse.seeds.size (), 1);

  for (gint iter = 0; iter < 3; iter++)
    {
      ByteVector classes (coarse.seeds.size ());

      for (gsize i = 0; i < classes.size (); i++)
        classes[i] = (coarse.object[i] || coarse.seeds[i] == SEED_OBJECT);

      level_get_samples (coarse, classes, 0, samples);
      background_model.estimate (samples);

      level_cut (coarse, active, object_model, background_model, bias.data ());

      /*  only keep what is connected to the stroke  */
      level_filter_areas (coarse, 1,
                          [&] (const std::vector<gsize> &area)
                          {
                            for (gsize i : area)
                              if (stroke_coarse[i])
                                return true;

                            return false;
                          });
    }

  /*  fill small holes  */
  gsize n_object = std::count (coarse.object.begin (), coarse.object.end (), 1);

  level_filter_areas (coarse, 0,
                      [&] (const std::vector<gsize> &area)
                      {
                        return area.size () > MAX (n_object / 200, (gsize) 4);
                      });

  crop_to_object (&roi, seeds, coarse, factor);

  if (factor == 1)
    {
      read_colors (colors, &roi, 1, coarse);
      coarse.seeds = seeds;
      full         = coarse;
    }
  else
    refine_outline (colors, &roi, seeds, coarse, factor,
                    object_model, background_model, full);

  FloatVector coverage;
  FloatVector row (roi.width);

  selection_roi    = roi;
  selection_roi.x += selection_x;
  selection_roi.y += selection_y;

  if (smooth_edges)
    compute_coverage (full, coverage);
  else
    coverage.assign (full.object.begin (), full.object.end ());

  /*  Only return the difference to the selection. Where strokes meet, the
   *  smooth edges would add up to a hard one otherwise.
   */
  for (gint y = 0; y < roi.height; y++)
    {
      GeglRectangle  rect = { selection_roi.x, selection_roi.y + y,
                              roi.width, 1 };
      gfloat        *c    = &coverage[(gsize) y * roi.width];

      gegl_buffer_get (selection, &rect, 1.0, babl_format ("Y float"),
                       row.data (), GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      for (gint x = 0; x < roi.width; x++)
        {
          if (subtract)
            c[x] = MAX (0.0f, row[x] - (1.0f - c[x]));
          else
            c[x] = MAX (0.0f, c[x] - row[x]);
        }
    }

  write_mask (mask, &roi, coverage);

  return mask;
}

/**
 * gimp_segmentation_select_object:
 * @colors:       the image
 * @bounds:       a rectangle around the object
 * @smooth_edges: whether to compute the coverage of the pixels on the outline
 *
 * Finds the object in a rectangle.
 *
 * Returns: (transfer full): the mask of the object.
 **/
GeglBuffer *
gimp_segmentation_select_object (GeglBuffer          *colors,
                                 const GeglRectangle *bounds,
                                 gboolean             smooth_edges)
{
  GeglBuffer    *mask;
  GeglRectangle  extent;
  GeglRectangle  rect;
  GeglRectangle  roi;
  ByteVector     seeds;
  Level          coarse;
  Level          full;
  ColorModel     object_model;
  ColorModel     background_model;
  FloatVector    samples;
  gint           factor;
  gint           margin;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (bounds != NULL, NULL);

  mask   = new_mask (colors);
  extent = *gegl_buffer_get_extent (colors);

  if (! gegl_rectangle_intersect (&rect, &extent, bounds))
    return mask;

  /*  only what is close to the object tells what its background looks like  */
  margin = MAX (rect.width, rect.height) / 3 + 8;

  roi.x      = rect.x - margin;
  roi.y      = rect.y - margin;
  roi.width  = rect.width  + 2 * margin;
  roi.height = rect.height + 2 * margin;

  gegl_rectangle_intersect (&roi, &extent, &roi);

  seeds.assign ((gsize) roi.width * roi.height, SEED_BACKGROUND);

  for (gint y = rect.y - roi.y; y < rect.y - roi.y + rect.height; y++)
    memset (&seeds[(gsize) y * roi.width + rect.x - roi.x], SEED_UNKNOWN,
            rect.width);

  /*  if the rectangle covers everything, its border has to be background  */
  if (gegl_rectangle_equal (&rect, &roi))
    {
      gint border = MAX (1, MIN (roi.width, roi.height) / 50);

      for (gint y = 0; y < roi.height; y++)
        for (gint x = 0; x < roi.width; x++)
          if (x < border || x >= roi.width  - border ||
              y < border || y >= roi.height - border)
            seeds[(gsize) y * roi.width + x] = SEED_BACKGROUND;
    }

  read_alpha_seeds (colors, &roi, seeds);

  factor = get_coarse_factor (&roi);

  read_colors (colors, &roi, factor, coarse);
  level_init_contrast (coarse);
  reduce_seeds (seeds, roi.width, roi.height, factor, coarse);

  coarse.object.resize (coarse.seeds.size ());

  for (gsize i = 0; i < coarse.seeds.size (); i++)
    coarse.object[i] = (coarse.seeds[i] == SEED_UNKNOWN);

  gsize n_unknown = std::count (coarse.object.begin (),
                                coarse.object.end (), 1);

  ByteVector active (coarse.seeds.size (), 1);

  for (gint iter = 0; iter < 6; iter++)
    {
      ByteVector before = coarse.object;

      level_get_samples (coarse, coarse.object, 1, samples);

      if (samples.empty ())
        return mask;

      object_model.estimate (samples);

      level_get_samples (coarse, coarse.object, 0, samples);
      background_model.estimate (samples);

      level_cut (coarse, active, object_model, background_model, NULL);

      if (before == coarse.object)
        break;

      /*  An object which almost disappears has colors that are common around
       *  it as well. The last outline is a better guess than nothing at all.
       */
      if ((gsize) std::count (coarse.object.begin (),
                              coarse.object.end (), 1) < n_unknown / 10)
        {
          coarse.object = before;
          break;
        }
    }

  gsize largest = 0;

  level_filter_areas (coarse, 1,
                      [&] (const std::vector<gsize> &area)
                      {
                        largest = MAX (largest, area.size ());
                        return true;
                      });
  level_filter_areas (coarse, 1,
                      [&] (const std::vector<gsize> &area)
                      {
                        return area.size () >= largest / 10;
                      });
  level_filter_areas (coarse, 0,
                      [&] (const std::vector<gsize> &area)
                      {
                        return area.size () > MAX (largest / 200, (gsize) 4);
                      });

  crop_to_object (&roi, seeds, coarse, factor);

  if (factor == 1)
    {
      read_colors (colors, &roi, 1, coarse);
      coarse.seeds = seeds;
      full         = coarse;
    }
  else
    refine_outline (colors, &roi, seeds, coarse, factor,
                    object_model, background_model, full);

  write_level (mask, &roi, full, smooth_edges);

  return mask;
}

/**
 * gimp_segmentation_snap_to_edges:
 * @colors:       the image
 * @mask:         a roughly drawn mask, in the coordinates of @colors
 * @radius:       how far the outline may move, in pixels
 * @smooth_edges: whether to compute the coverage of the pixels on the outline
 *
 * Moves the outline of @mask to the edges in the image that are next to it.
 *
 * Returns: (transfer full): the new mask.
 **/
GeglBuffer *
gimp_segmentation_snap_to_edges (GeglBuffer *colors,
                                 GeglBuffer *mask,
                                 gint        radius,
                                 gboolean    smooth_edges)
{
  GeglBuffer    *result;
  GeglRectangle  roi;
  ByteVector     distance;
  ByteVector     all;
  Level          level;
  gint           x1 = G_MAXINT;
  gint           y1 = G_MAXINT;
  gint           x2 = -1;
  gint           y2 = -1;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (mask), NULL);

  radius = CLAMP (radius, 1, 250);
  result = new_mask (colors);
  roi    = *gegl_buffer_get_extent (colors);

  /*  only look at the part of the image which has the object  */
  read_mask (mask, &roi, all);

  for (gint y = 0; y < roi.height; y++)
    for (gint x = 0; x < roi.width; x++)
      if (all[(gsize) y * roi.width + x])
        {
          x1 = MIN (x1, x);
          y1 = MIN (y1, y);
          x2 = MAX (x2, x);
          y2 = MAX (y2, y);
        }

  if (x2 < 0)
    return result;

  GeglRectangle part = { roi.x + x1 - 2 * radius - 8,
                         roi.y + y1 - 2 * radius - 8,
                         x2 - x1 + 1 + 4 * radius + 16,
                         y2 - y1 + 1 + 4 * radius + 16 };

  gegl_rectangle_intersect (&roi, &roi, &part);

  read_colors (colors, &roi, 1, level);
  read_mask (mask, &roi, level.object);
  level_init_contrast (level);

  outline_distance (level.object, level.width, level.height,
                    2 * radius, distance);

  level.seeds.assign (level.object.size (), SEED_UNKNOWN);

  /*  The colors differ along the outline of most objects, so one color model
   *  for the whole outline does not help much. Compare with the colors that
   *  are found on either side close by instead, on a grid of overlapping
   *  tiles.
   */
  const gint  tile   = MAX (4 * radius, 16);
  const gint  tiles_x = level.width  / tile + 2;
  const gint  tiles_y = level.height / tile + 2;

  std::vector<ColorModel> models ((gsize) tiles_x * tiles_y * 2);
  std::vector<gboolean>   used   ((gsize) tiles_x * tiles_y, FALSE);

  for (gint y = 0; y < level.height; y++)
    for (gint x = 0; x < level.width; x++)
      {
        gint d = distance[(gsize) y * level.width + x];

        if (d > 0 && d <= radius)
          used[(gsize) ((y + tile / 2) / tile) * tiles_x +
               (x + tile / 2) / tile] = TRUE;
      }

  std::vector<gint> tiles;

  for (gint t = 0; t < tiles_x * tiles_y; t++)
    if (used[t])
      tiles.push_back (t);

  /*  every tile only looks at its own pixels  */
  gegl_parallel_distribute_range (
    tiles.size (), 1.0,
    [&] (gint offset, gint size)
    {
      const gint step = MAX (1, tile / 48);

      for (gint n = offset; n < offset + size; n++)
        {
          const gint  tx = tiles[n] % tiles_x;
          const gint  ty = tiles[n] / tiles_x;
          FloatVector samples[2];

          for (gint y = MAX (0, (ty - 1) * tile);
               y < MIN (level.height, (ty + 1) * tile);
               y += step)
            for (gint x = MAX (0, (tx - 1) * tile);
                 x < MIN (level.width, (tx + 1) * tile);
                 x += step)
              {
                gsize i = (gsize) y * level.width + x;

                /*  close to the outline, nobody knows  */
                if (distance[i] > radius / 2 && distance[i] <= 2 * radius)
                  samples[level.object[i]].insert (samples[level.object[i]].end (),
                                                   &level.colors[3 * i],
                                                   &level.colors[3 * i] + 3);
              }

          models[2 * (gsize) tiles[n] + 0].estimate (samples[0]);
          models[2 * (gsize) tiles[n] + 1].estimate (samples[1]);
        }
    });

  /*  the local models are turned into a bias, there is no global one  */
  FloatVector bias (level.object.size (), 0.0f);
  ByteVector  active (level.object.size (), 0);
  ColorModel  neutral;

  neutral.estimate (FloatVector (3, 0.0f));

  gegl_parallel_distribute_range (
    level.height, 65536.0 / level.width,
    [&] (gint offset, gint size)
    {
      for (gint y = offset; y < offset + size; y++)
        for (gint x = 0; x < level.width; x++)
          {
            gsize  i = (gsize) y * level.width + x;
            gfloat position;
            gfloat d;

            if (distance[i] == 0 || distance[i] > radius)
              continue;

            active[i] = 1;

            const ColorModel *m = &models[2 * ((gsize) ((y + tile / 2) / tile) *
                                               tiles_x + (x + tile / 2) / tile)];

            if (! m[0].empty () && ! m[1].empty ())
              {
                d = (m[0].cost (&level.colors[3 * i]) -
                     m[1].cost (&level.colors[3 * i]));

                bias[i] = - CLAMP (d, -MAX_UNARY, MAX_UNARY);
              }

            /*  without any edge, stay where the user has drawn  */
            position = (gfloat) distance[i] / radius;
            position = 2.0f * position * position;

            bias[i] += level.object[i] ? - position : position;
          }
    });

  level_cut (level, active, neutral, neutral, bias.data ());

  write_level (result, &roi, level, smooth_edges);

  return result;
}

/**
 * gimp_segmentation_smooth_edges:
 * @colors: the image
 * @mask:   a mask with hard edges, in the coordinates of @colors
 *
 * Gives the pixels on the outline of @mask the coverage which explains their
 * color, and removes specks of noise.
 **/
void
gimp_segmentation_smooth_edges (GeglBuffer *colors,
                                GeglBuffer *mask)
{
  GeglRectangle roi;
  Level         level;
  FloatVector   coverage;

  g_return_if_fail (GEGL_IS_BUFFER (colors));
  g_return_if_fail (GEGL_IS_BUFFER (mask));

  roi = *gegl_buffer_get_extent (mask);

  gegl_rectangle_intersect (&roi, &roi, gegl_buffer_get_extent (colors));

  if (gegl_rectangle_is_empty (&roi))
    return;

  read_colors (colors, &roi, 1, level);
  read_mask (mask, &roi, level.object);

  level.seeds.assign (level.object.size (), SEED_UNKNOWN);

  for (gint value = 0; value < 2; value++)
    level_filter_areas (level, value,
                        [&] (const std::vector<gsize> &area)
                        {
                          return area.size () > 3;
                        });

  compute_coverage (level, coverage);
  write_mask (mask, &roi, coverage);
}

/**
 * gimp_segmentation_refine_edges:
 * @colors: the image
 * @mask:   a mask, in the coordinates of @colors
 * @radius: how far from the outline of @mask the object may be mixed with its
 *          background
 *
 * Separates hair, fur and other fine or blurred details from the background,
 * by matting everything that is closer to the outline than @radius.
 *
 * Returns: (transfer full): the new mask.
 **/
GeglBuffer *
gimp_segmentation_refine_edges (GeglBuffer *colors,
                                GeglBuffer *mask,
                                gint        radius)
{
  GeglBuffer    *result;
  GeglBuffer    *image;
  GeglBuffer    *trimap;
  GeglRectangle  roi;
  Level          level;
  ByteVector     distance;
  FloatVector    known;
  gsize          n_unknown = 0;
  gboolean       any       = FALSE;

  g_return_val_if_fail (GEGL_IS_BUFFER (colors), NULL);
  g_return_val_if_fail (GEGL_IS_BUFFER (mask), NULL);

  radius = CLAMP (radius, 1, 250);
  result = new_mask (colors);
  roi    = *gegl_buffer_get_extent (colors);

  gegl_buffer_copy (mask, &roi, GEGL_ABYSS_NONE, result, &roi);

  level.width  = roi.width;
  level.height = roi.height;
  level.beta   = 1.0f;
  read_mask (mask, &roi, level.object);

  for (guint8 object : level.object)
    any |= object;

  if (! any)
    return result;

  /*  the outline and what is around it  */
  ByteVector seeds (level.object.size (), SEED_UNKNOWN);

  crop_to_object (&roi, seeds, level, 1);

  GeglRectangle grown = { roi.x - radius, roi.y - radius,
                          roi.width + 2 * radius, roi.height + 2 * radius };

  gegl_rectangle_intersect (&roi, &grown, gegl_buffer_get_extent (colors));

  level.width  = roi.width;
  level.height = roi.height;
  read_mask (mask, &roi, level.object);

  outline_distance (level.object, level.width, level.height,
                    radius, distance);

  known.resize (level.object.size ());

  for (gsize i = 0; i < known.size (); i++)
    {
      known[i] = distance[i] ? 0.5f : level.object[i];

      if (distance[i])
        n_unknown++;
    }

  GeglRectangle local  = { 0, 0, roi.width, roi.height };
  FloatVector   values = known;

  image  = gegl_buffer_new (&local, babl_format ("R'G'B'A float"));
  trimap = gegl_buffer_new (&local, babl_format ("Y' float"));

  gegl_buffer_copy (colors, &roi, GEGL_ABYSS_NONE, image, &local);
  gegl_buffer_set (trimap, &local, 0, babl_format ("Y' float"),
                   known.data (), GEGL_AUTO_ROWSTRIDE);

  /*  Only solving the full resolution gives clean results, but what it costs
   *  grows faster than the area to solve. Go through the outline in tiles,
   *  which overlap so much that they see both sides of it. Around very large
   *  objects even that takes too long: derive the result from a smaller image
   *  then, which leaves some noise.
   */
  if ((gdouble) n_unknown * radius <= MAX_MATTE_COST)
    {
      const gint size   = MAX (MATTE_TILE_SIZE, 4 * radius);
      const gint margin = MAX (32, 2 * radius);

      for (gint y = 0; y < roi.height; y += size)
        for (gint x = 0; x < roi.width; x += size)
          {
            GeglRectangle tile = { x, y, size, size };

            gegl_rectangle_intersect (&tile, &tile, &local);
            compute_matte (image, trimap, &tile, margin, 1,
                           known, level.width, values);
          }
    }
  else
    {
      compute_matte (image, trimap, &local, 0, 3,
                     known, level.width, values);
    }

  g_object_unref (image);
  g_object_unref (trimap);

  /*  The further inside, the less likely it is that the background is seen
   *  there. It is rather a part of the object with a similar color.
   */
  for (gsize i = 0; i < values.size (); i++)
    if (distance[i] && level.object[i])
      values[i] = MIN (values[i] + 0.5f * distance[i] / radius, 1.0f);

  remove_specks (values, level.object, distance, level.width, level.height);

  write_mask (result, &roi, values);

  return result;
}
