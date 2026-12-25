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

/* gimpimage-pixel-check.c — Finds what is one, two or three pixels off.
 *
 * exports: see gimpimage-pixel-check.h
 * used_by: see gimpimage-pixel-check.h
 * rules:   see gimpimage-pixel-check.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pixel accuracy | created
 */

#include "config.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "text/gimptextlayer.h"

#include "gimpadjustmentlayer.h"
#include "gimpcontainer.h"
#include "gimpcontext.h"
#include "gimpimage.h"
#include "gimpimage-pixel-check.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayermask.h"

#include "gimp-intl.h"


#define MAX_OFF     3      /*  pixels, more than this is meant               */
#define VISIBLE     5      /*  of 255                                        */
#define FULL        250
#define MAX_STRAY   6      /*  pixels in one place                           */
#define MAX_PLACES  40     /*  more of them are a texture                    */


/*  What is in a layer. The box is where something can be seen  */
typedef struct
{
  GimpLayer *layer;
  gboolean   text;
  gboolean   movable;
  guchar    *pixels;     /*  R'G'B'A u8, of the whole layer                  */
  gint       width;
  gint       height;
  gint       off_x;
  gint       off_y;
  gint       x1, y1;     /*  in the layer                                    */
  gint       x2, y2;
} Content;


/*  private functions  */

static const gchar *
get_side_name (GimpPixelSide side)
{
  switch (side)
    {
    case GIMP_PIXEL_SIDE_LEFT:
      return C_("pixel-check", "on the left");
    case GIMP_PIXEL_SIDE_RIGHT:
      return C_("pixel-check", "on the right");
    case GIMP_PIXEL_SIDE_TOP:
      return C_("pixel-check", "at the top");
    default:
      return C_("pixel-check", "at the bottom");
    }
}

static void
problem_free (gpointer data)
{
  GimpPixelProblem *problem = data;

  g_object_unref (problem->layer);
  g_free (problem->text);
  g_free (problem);
}

/*  takes @text  */
static GimpPixelProblem *
add_problem (GPtrArray            *problems,
             GimpPixelProblemType  type,
             const Content        *content,
             GimpPixelSide         side,
             gint                  amount,
             gint                  x,
             gint                  y,
             gchar                *text)
{
  GimpPixelProblem *problem = g_new0 (GimpPixelProblem, 1);

  problem->type   = type;
  problem->layer  = g_object_ref (content->layer);
  problem->side   = side;
  problem->amount = amount;
  problem->x      = x;
  problem->y      = y;
  problem->text   = text;

  g_ptr_array_add (problems, problem);

  return problem;
}

static void
content_free (gpointer data)
{
  Content *content = data;

  g_free (content->pixels);
  g_free (content);
}

/*  NULL if it is empty  */
static Content *
content_new (GimpLayer *layer)
{
  Content       *content = g_new0 (Content, 1);
  GimpLayerMask *mask    = gimp_layer_get_mask (layer);
  gsize          n;
  gint           x, y;

  content->layer   = layer;
  content->text    = gimp_item_is_text_layer (GIMP_ITEM (layer));
  content->movable = ! gimp_item_is_position_locked (GIMP_ITEM (layer), NULL);
  content->width   = gimp_item_get_width  (GIMP_ITEM (layer));
  content->height  = gimp_item_get_height (GIMP_ITEM (layer));
  gimp_item_get_offset (GIMP_ITEM (layer), &content->off_x, &content->off_y);

  n               = (gsize) content->width * content->height;
  content->pixels = g_try_new (guchar, n * 4);

  if (! content->pixels)
    {
      content_free (content);
      return NULL;
    }

  gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                   GEGL_RECTANGLE (0, 0, content->width, content->height), 1.0,
                   babl_format ("R'G'B'A u8"), content->pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  if (mask && gimp_layer_get_apply_mask (layer))
    {
      guchar *values = g_new (guchar, n);
      gsize   i;

      gegl_buffer_get (gimp_drawable_get_buffer (GIMP_DRAWABLE (mask)),
                       GEGL_RECTANGLE (0, 0, content->width, content->height),
                       1.0, babl_format ("Y u8"), values,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      for (i = 0; i < n; i++)
        content->pixels[4 * i + 3] = content->pixels[4 * i + 3] * values[i] / 255;
      g_free (values);
    }

  content->x1 = content->width;
  content->y1 = content->height;

  for (y = 0; y < content->height; y++)
    for (x = 0; x < content->width; x++)
      if (content->pixels[4 * ((gsize) y * content->width + x) + 3] > VISIBLE)
        {
          content->x1 = MIN (content->x1, x);
          content->y1 = MIN (content->y1, y);
          content->x2 = MAX (content->x2, x + 1);
          content->y2 = MAX (content->y2, y + 1);
        }

  if (content->x2 <= content->x1)
    {
      content_free (content);
      return NULL;
    }

  return content;
}

/*  How long the side of the box is, across it for the left and the right one  */
static gint
get_length (const Content *content,
            GimpPixelSide  side)
{
  return (side <= GIMP_PIXEL_SIDE_RIGHT ?
          content->y2 - content->y1 : content->x2 - content->x1);
}

static gint
get_depth (const Content *content,
           GimpPixelSide  side)
{
  return (side <= GIMP_PIXEL_SIDE_RIGHT ?
          content->x2 - content->x1 : content->y2 - content->y1);
}

/*  The pixel @i along the side, @line pixels away from it to the inside  */
static guchar *
get_pixel (const Content *content,
           GimpPixelSide  side,
           gint           line,
           gint           i)
{
  gint x, y;

  switch (side)
    {
    case GIMP_PIXEL_SIDE_LEFT:
      x = content->x1 + line;
      y = content->y1 + i;
      break;
    case GIMP_PIXEL_SIDE_RIGHT:
      x = content->x2 - 1 - line;
      y = content->y1 + i;
      break;
    case GIMP_PIXEL_SIDE_TOP:
      x = content->x1 + i;
      y = content->y1 + line;
      break;
    default:
      x = content->x1 + i;
      y = content->y2 - 1 - line;
      break;
    }

  return content->pixels + 4 * ((gsize) y * content->width + x);
}

/*  How far the side of the box is from the one of the canvas, less than 0 when
 *  it is outside
 */
static gint
get_distance (const Content *content,
              GimpImage     *image,
              GimpPixelSide  side)
{
  switch (side)
    {
    case GIMP_PIXEL_SIDE_LEFT:
      return content->off_x + content->x1;
    case GIMP_PIXEL_SIDE_RIGHT:
      return gimp_image_get_width (image) - content->off_x - content->x2;
    case GIMP_PIXEL_SIDE_TOP:
      return content->off_y + content->y1;
    default:
      return gimp_image_get_height (image) - content->off_y - content->y2;
    }
}

/*  The middle of a side, in the image  */
static void
get_place (const Content *content,
           GimpPixelSide  side,
           gint          *x,
           gint          *y)
{
  *x = content->off_x + (content->x1 + content->x2) / 2;
  *y = content->off_y + (content->y1 + content->y2) / 2;

  if (side == GIMP_PIXEL_SIDE_LEFT)
    *x = content->off_x + content->x1;
  else if (side == GIMP_PIXEL_SIDE_RIGHT)
    *x = content->off_x + content->x2 - 1;
  else if (side == GIMP_PIXEL_SIDE_TOP)
    *y = content->off_y + content->y1;
  else
    *y = content->off_y + content->y2 - 1;
}

/*  How much of the line has an opacity between these  */
static gdouble
get_share (const Content *content,
           GimpPixelSide  side,
           gint           line,
           gint           low,
           gint           high)
{
  gint length = get_length (content, side);
  gint n      = 0;
  gint i;

  for (i = 0; i < length; i++)
    {
      gint alpha = get_pixel (content, side, line, i)[3];

      n += alpha >= low && alpha <= high;
    }

  return (gdouble) n / length;
}

static gboolean
is_straight (const Content *content,
             GimpPixelSide  side)
{
  return (get_depth (content, side) > 1 &&
          get_share (content, side, 0, VISIBLE + 1, 255) > 0.9 &&
          get_share (content, side, 1, FULL, 255) > 0.9);
}

static gint
compare_ints (gconstpointer a,
              gconstpointer b)
{
  return *(const gint *) a - *(const gint *) b;
}

/*  How different two lines are, for most of their pixels  */
static gint
compare_lines (const Content *content,
               GimpPixelSide  side,
               gint           line1,
               gint           line2)
{
  gint  length = get_length (content, side);
  gint *values = g_new (gint, length);
  gint  result;
  gint  i, c;

  for (i = 0; i < length; i++)
    {
      const guchar *p = get_pixel (content, side, line1, i);
      const guchar *q = get_pixel (content, side, line2, i);

      values[i] = 0;
      for (c = 0; c < 3; c++)
        values[i] = MAX (values[i], abs (p[c] - q[c]));
    }

  qsort (values, length, sizeof (gint), compare_ints);
  result = values[length / 3];
  g_free (values);

  return result;
}

/*  Does the line have only one color?  */
static gboolean
is_plain (const Content *content,
          GimpPixelSide  side,
          gint           line)
{
  gint length = get_length (content, side);
  gint sum[3] = { 0, };
  gint far    = 0;
  gint i, c;

  for (i = 0; i < length; i++)
    for (c = 0; c < 3; c++)
      sum[c] += get_pixel (content, side, line, i)[c];

  for (i = 0; i < length; i++)
    for (c = 0; c < 3; c++)
      if (abs (get_pixel (content, side, line, i)[c] - sum[c] / length) > 12)
        {
          far++;
          break;
        }

  return far < 0.05 * length;
}

/*  At the edge of the canvas  */
static void
check_canvas (GPtrArray     *problems,
              GimpImage     *image,
              const Content *content)
{
  const gchar      *name   = gimp_object_get_name (content->layer);
  gint              width  = gimp_image_get_width  (image);
  gint              height = gimp_image_get_height (image);
  GimpPixelProblem *problem;
  gint              lines[4];
  gint              gaps[4];
  gint              side, k;
  gint              x, y;

  if (content->text)
    return;

  if (content->width == width && content->height == height &&
      (content->off_x || content->off_y) &&
      abs (content->off_x) <= MAX_OFF && abs (content->off_y) <= MAX_OFF)
    {
      if (content->movable)
        {
          problem = add_problem (problems, GIMP_PIXEL_PROBLEM_SHIFTED, content,
                                 GIMP_PIXEL_SIDE_LEFT,
                                 MAX (abs (content->off_x), abs (content->off_y)),
                                 content->off_x > 0 ? 0 : width - 1,
                                 content->off_y > 0 ? 0 : height - 1,
                                 g_strdup_printf (_("“%s” is as large as the image, "
                                                    "but moved by %d × %d pixels"),
                                                  name,
                                                  content->off_x, content->off_y));
          problem->dx = - content->off_x;
          problem->dy = - content->off_y;
        }

      return;
    }

  for (side = 0; side < 4; side++)
    gaps[side] = get_distance (content, image, side);

  /*  the same everywhere is a frame that somebody wants  */
  if (! (gaps[0] > 0 && gaps[0] == gaps[1] && gaps[0] == gaps[2] &&
         gaps[0] == gaps[3]))
    for (side = 0; side < 4; side++)
      if (gaps[side] > 0 && gaps[side] <= MAX_OFF &&
          get_length (content, side) > 0.3 * (side <= GIMP_PIXEL_SIDE_RIGHT ?
                                              height : width))
        {
          get_place (content, side, &x, &y);
          problem = add_problem (problems, GIMP_PIXEL_PROBLEM_SHORT, content,
                                 side, gaps[side], x, y,
                                 g_strdup_printf (ngettext ("“%s” ends %d pixel "
                                                            "before the edge of "
                                                            "the image %s",
                                                            "“%s” ends %d pixels "
                                                            "before the edge of "
                                                            "the image %s",
                                                            gaps[side]),
                                                  name, gaps[side],
                                                  get_side_name (side)));

          /*  there is something left over on the other side  */
          if (gaps[side ^ 1] <= - gaps[side] && content->movable)
            {
              gint move = side & 1 ? gaps[side] : - gaps[side];

              if (side <= GIMP_PIXEL_SIDE_RIGHT)
                problem->dx = move;
              else
                problem->dy = move;
            }
        }

  /*  a line that was left from a scan, or from a crop  */
  for (side = 0; side < 4; side++)
    {
      lines[side] = 0;

      if (gaps[side] < 0 || gaps[side] > MAX_OFF ||
          get_depth (content, side) < 4 * MAX_OFF ||
          get_length (content, side) < 0.9 * (side <= GIMP_PIXEL_SIDE_RIGHT ?
                                              height : width) ||
          get_share (content, side, 0, FULL, 255) < 0.9)
        continue;

      for (k = MAX_OFF; k >= 1 && ! lines[side]; k--)
        {
          gint normal = MAX (compare_lines (content, side, k,     k + 1),
                             compare_lines (content, side, k + 1, k + 2));
          gint i;

          if (compare_lines (content, side, k - 1, k) < MAX (20, 4 * normal))
            continue;

          for (i = 0; i < k; i++)
            if (! is_plain (content, side, i))
              break;

          if (i == k)
            lines[side] = k;
        }
    }

  if (lines[0] && lines[0] == lines[1] && lines[0] == lines[2] &&
      lines[0] == lines[3])
    return;

  for (side = 0; side < 4; side++)
    if (lines[side])
      {
        get_place (content, side, &x, &y);
        add_problem (problems, GIMP_PIXEL_PROBLEM_LINE, content, side,
                     lines[side], x, y,
                     g_strdup_printf (ngettext ("“%s” has a line of another color, "
                                                "%d pixel wide, %s",
                                                "“%s” has a line of another color, "
                                                "%d pixels wide, %s",
                                                lines[side]),
                                      name, lines[side], get_side_name (side)));
      }
}

/*  Straight edges that are not on a whole pixel look blurred  */
static void
check_soft_edges (GPtrArray     *problems,
                  const Content *content)
{
  gint side;
  gint x, y;

  if (content->text)
    return;

  for (side = 0; side < 4; side++)
    if (get_depth (content, side) > 3 && get_length (content, side) > 7 &&
        get_share (content, side, 0, VISIBLE + 1, FULL - 1) > 0.8 &&
        get_share (content, side, 1, FULL, 255) > 0.8)
      {
        get_place (content, side, &x, &y);
        add_problem (problems, GIMP_PIXEL_PROBLEM_SOFT_EDGE, content, side, 1,
                     x, y,
                     g_strdup_printf (_("The edge of “%s” %s is between two "
                                        "pixels, so it looks blurred"),
                                      gimp_object_get_name (content->layer),
                                      get_side_name (side)));
      }
}

/*  Calls it for each place with only a few pixels. Returns the number of them, or
 *  0 if there are so many that they are meant. @erase can be NULL.
 */
static gint
find_stray (const Content *content,
            guchar        *erase,
            gint          *place_x,
            gint          *place_y)
{
  gsize   n        = (gsize) content->width * content->height;
  guchar *seen     = g_new0 (guchar, n);
  GArray *todo     = g_array_new (FALSE, FALSE, sizeof (gint));
  gint    n_small  = 0;
  gint    n_places = 0;
  gsize   start;

  for (start = 0; start < n && n_places <= 200; start++)
    {
      gint first = start;
      gint most  = 0;
      gint i;

      if (seen[start] || content->pixels[4 * start + 3] == 0)
        continue;

      g_array_set_size (todo, 0);
      g_array_append_val (todo, first);
      seen[start] = 1;

      for (i = 0; i < todo->len; i++)
        {
          gint index = g_array_index (todo, gint, i);
          gint x     = index % content->width;
          gint y     = index / content->width;
          gint dx, dy;

          most = MAX (most, content->pixels[4 * (gsize) index + 3]);

          for (dy = -1; dy <= 1; dy++)
            for (dx = -1; dx <= 1; dx++)
              {
                gint other = index + dy * content->width + dx;

                if (x + dx < 0 || x + dx >= content->width ||
                    y + dy < 0 || y + dy >= content->height ||
                    seen[other] || content->pixels[4 * (gsize) other + 3] == 0)
                  continue;

                seen[other] = 1;
                g_array_append_val (todo, other);
              }
        }

      n_places++;

      if (todo->len <= MAX_STRAY || most <= VISIBLE)
        {
          n_small++;

          if (place_x)
            *place_x = first % content->width;
          if (place_y)
            *place_y = first / content->width;

          for (i = 0; erase && i < todo->len; i++)
            erase[g_array_index (todo, gint, i)] = 1;
        }
    }

  g_array_unref (todo);
  g_free (seen);

  /*  only small things, or a texture  */
  if (n_small == n_places || n_small > MAX_PLACES || n_places > 200)
    return 0;

  return n_small;
}

static void
check_stray (GPtrArray     *problems,
             const Content *content)
{
  gint x = 0;
  gint y = 0;
  gint n;

  if (content->text || gimp_layer_get_mask (content->layer))
    return;

  n = find_stray (content, NULL, &x, &y);

  if (n > 0)
    add_problem (problems, GIMP_PIXEL_PROBLEM_STRAY, content,
                 GIMP_PIXEL_SIDE_LEFT, n,
                 content->off_x + x, content->off_y + y,
                 g_strdup_printf (ngettext ("“%s” has forgotten pixels in %d place",
                                            "“%s” has forgotten pixels in %d places",
                                            n),
                                  gimp_object_get_name (content->layer), n));
}

/*  @a is on the left of @b, or above it  */
static void
check_slit (GPtrArray     *problems,
            const Content *a,
            const Content *b,
            gboolean       above)
{
  gint           gap, from, to, smaller;
  GimpPixelSide  side = above ? GIMP_PIXEL_SIDE_BOTTOM : GIMP_PIXEL_SIDE_RIGHT;

  if (a->text || b->text)
    return;

  if (above)
    {
      gap     = b->off_y + b->y1 - a->off_y - a->y2;
      from    = MAX (a->off_x + a->x1, b->off_x + b->x1);
      to      = MIN (a->off_x + a->x2, b->off_x + b->x2);
      smaller = MIN (a->x2 - a->x1, b->x2 - b->x1);
    }
  else
    {
      gap     = b->off_x + b->x1 - a->off_x - a->x2;
      from    = MAX (a->off_y + a->y1, b->off_y + b->y1);
      to      = MIN (a->off_y + a->y2, b->off_y + b->y2);
      smaller = MIN (a->y2 - a->y1, b->y2 - b->y1);
    }

  if (gap < 1 || gap > 2 || smaller < 8 || to - from < 0.6 * smaller ||
      ! is_straight (a, side) || ! is_straight (b, side ^ 1))
    return;

  add_problem (problems, GIMP_PIXEL_PROBLEM_SLIT, a, side, gap,
               above ? (from + to) / 2 : a->off_x + a->x2,
               above ? a->off_y + a->y2 : (from + to) / 2,
               g_strdup_printf (ngettext ("There is a gap of %d pixel between "
                                          "“%s” and “%s”",
                                          "There is a gap of %d pixels between "
                                          "“%s” and “%s”", gap),
                                gap, gimp_object_get_name (a->layer),
                                gimp_object_get_name (b->layer)));
}

/*  Returns how far to move @content, 0 if it is right or far from it. @other is
 *  NULL for the middle of the image.
 */
static gint
get_offset (const Content *content,
            const Content *other,
            gint           size,
            gboolean       vertical)
{
  gint a1, a2, b1, b2;
  gint best = 0;

  a1 = vertical ? content->off_y + content->y1 : content->off_x + content->x1;
  a2 = vertical ? content->off_y + content->y2 : content->off_x + content->x2;

  if (! other)
    {
      gint twice = size - a1 - a2;

      /*  half a pixel can't be better  */
      if (a2 - a1 < 0.98 * size && abs (twice) > 1 && abs (twice) <= 2 * MAX_OFF)
        return twice / 2;

      return 0;
    }

  b1 = vertical ? other->off_y + other->y1 : other->off_x + other->x1;
  b2 = vertical ? other->off_y + other->y2 : other->off_x + other->x2;

  /*  the first letter of a text never starts exactly where its line does  */
  if (content->text && other->text && ! vertical)
    {
      a1 = content->off_x;
      a2 = a1 + content->width;
      b1 = other->off_x;
      b2 = b1 + other->width;
    }
  else if (content->text || other->text)
    {
      gint twice = b1 + b2 - a1 - a2;

      return abs (twice) > 1 && abs (twice) <= 4 ? twice / 2 : 0;
    }

  /*  one of them is enough to be aligned  */
  if (a1 == b1 || a2 == b2 || abs (b1 + b2 - a1 - a2) <= 1)
    return 0;

  if (abs (b1 - a1) <= 2)
    best = b1 - a1;
  if (abs (b2 - a2) <= 2 && (best == 0 || abs (b2 - a2) < abs (best)))
    best = b2 - a2;
  if (abs (b1 + b2 - a1 - a2) <= 4 && best == 0)
    best = (b1 + b2 - a1 - a2) / 2;

  return best;
}

static void
check_alignment (GPtrArray *problems,
                 GimpImage *image,
                 GPtrArray *contents)
{
  gint width  = gimp_image_get_width  (image);
  gint height = gimp_image_get_height (image);
  gint i, j;

  for (i = 0; i < contents->len; i++)
    {
      const Content *content = g_ptr_array_index (contents, i);
      gint           vertical;

      if (! content->movable ||
          content->x2 - content->x1 < 8 || content->y2 - content->y1 < 8)
        continue;

      for (vertical = 0; vertical < 2; vertical++)
        {
          gint              size  = vertical ? height : width;
          gint              move  = get_offset (content, NULL, size, vertical);
          const Content    *other = NULL;
          GimpPixelProblem *problem;
          gchar            *text;
          gint              x, y;

          /*  next to an edge something else is wrong  */
          if (vertical ?
              (content->off_y + content->y1 <= MAX_OFF ||
               content->off_y + content->y2 >= height - MAX_OFF) :
              (content->off_x + content->x1 <= MAX_OFF ||
               content->off_x + content->x2 >= width - MAX_OFF))
            continue;

          /*  only the ones below it, so that not both of them move  */
          for (j = i + 1; j < contents->len && ! move; j++)
            {
              other = g_ptr_array_index (contents, j);

              if (other->x2 - other->x1 < 8 || other->y2 - other->y1 < 8 ||
                  other->x2 - other->x1 > 0.98 * width ||
                  other->y2 - other->y1 > 0.98 * height)
                continue;

              move = get_offset (content, other, size, vertical);
            }

          if (! move)
            continue;

          if (! other)
            text = g_strdup_printf (vertical ?
                                    ngettext ("“%s” is %d pixel away from the "
                                              "middle of the height",
                                              "“%s” is %d pixels away from the "
                                              "middle of the height", abs (move)) :
                                    ngettext ("“%s” is %d pixel away from the "
                                              "middle of the width",
                                              "“%s” is %d pixels away from the "
                                              "middle of the width", abs (move)),
                                    gimp_object_get_name (content->layer),
                                    abs (move));
          else
            text = g_strdup_printf (ngettext ("“%s” is %d pixel off from “%s”",
                                              "“%s” is %d pixels off from “%s”",
                                              abs (move)),
                                    gimp_object_get_name (content->layer),
                                    abs (move),
                                    gimp_object_get_name (other->layer));

          get_place (content, vertical ? GIMP_PIXEL_SIDE_TOP : GIMP_PIXEL_SIDE_LEFT,
                     &x, &y);
          problem = add_problem (problems, GIMP_PIXEL_PROBLEM_NOT_ALIGNED, content,
                                 GIMP_PIXEL_SIDE_LEFT, abs (move), x, y, text);
          if (vertical)
            problem->dy = move;
          else
            problem->dx = move;
        }
    }
}

/*  Repeats the last line of what is in the layer @amount times to the outside, or
 *  the one after @amount lines to the inside. Makes the layer larger if it has to.
 */
static void
repeat_line (GimpImage     *image,
             GimpContext   *context,
             Content       *content,
             GimpPixelSide  side,
             gint           amount,
             gboolean       outside)
{
  GimpDrawable *drawable = GIMP_DRAWABLE (content->layer);
  gint          length   = get_length (content, side);
  gint          room     = 0;
  gint          i;
  gint          x, y;

  if (outside)
    {
      switch (side)
        {
        case GIMP_PIXEL_SIDE_LEFT:   room = content->x1;                   break;
        case GIMP_PIXEL_SIDE_RIGHT:  room = content->width  - content->x2; break;
        case GIMP_PIXEL_SIDE_TOP:    room = content->y1;                   break;
        case GIMP_PIXEL_SIDE_BOTTOM: room = content->height - content->y2; break;
        }

      if (room < amount)
        {
          gint more = amount - room;

          gimp_item_resize (GIMP_ITEM (content->layer), context,
                            GIMP_FILL_TRANSPARENT,
                            content->width  + (side <= GIMP_PIXEL_SIDE_RIGHT ? more : 0),
                            content->height + (side >= GIMP_PIXEL_SIDE_TOP   ? more : 0),
                            side == GIMP_PIXEL_SIDE_LEFT ? more : 0,
                            side == GIMP_PIXEL_SIDE_TOP  ? more : 0);

          if (side == GIMP_PIXEL_SIDE_LEFT)
            {
              content->x1 += more;
              content->x2 += more;
            }
          else if (side == GIMP_PIXEL_SIDE_TOP)
            {
              content->y1 += more;
              content->y2 += more;
            }

          content->width  = gimp_item_get_width  (GIMP_ITEM (content->layer));
          content->height = gimp_item_get_height (GIMP_ITEM (content->layer));
        }
    }

  /*  from there, and to where  */
  {
    GimpLayerMask *mask = gimp_layer_get_mask (content->layer);
    GeglRectangle  from;
    GeglRectangle  to;
    gint           pass;

    x = (side == GIMP_PIXEL_SIDE_RIGHT)  ? content->x2 - 1 : content->x1;
    y = (side == GIMP_PIXEL_SIDE_BOTTOM) ? content->y2 - 1 : content->y1;

    for (pass = 0; pass < (mask ? 2 : 1); pass++)
      {
        GeglBuffer *buffer;
        const Babl *format;
        guchar     *line;

        if (pass == 1)
          drawable = GIMP_DRAWABLE (mask);

        buffer = gimp_drawable_get_buffer (drawable);
        format = gegl_buffer_get_format (buffer);
        line   = g_malloc ((gsize) length * babl_format_get_bytes_per_pixel (format));

        for (i = 0; i <= amount; i++)
          {
            /*  the first one is read, it is the farthest inside  */
            gint step  = outside ? i : amount - i;
            gint sign  = (side & 1) ? 1 : -1;
            gint shift = outside ? sign * step : - sign * step;

            to = *GEGL_RECTANGLE (x, y, 1, 1);
            if (side <= GIMP_PIXEL_SIDE_RIGHT)
              {
                to.x     += shift;
                to.height = length;
              }
            else
              {
                to.y    += shift;
                to.width = length;
              }

            if (i == 0)
              {
                from = to;
                gegl_buffer_get (buffer, &from, 1.0, format, line,
                                 GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
              }
            else
              {
                gimp_drawable_push_undo (drawable, NULL, NULL,
                                         to.x, to.y, to.width, to.height);
                gegl_buffer_set (buffer, &to, 0, format, line,
                                 GEGL_AUTO_ROWSTRIDE);
              }
          }

        g_free (line);
        gimp_drawable_update (drawable, 0, 0, -1, -1);
      }
  }
}

/*  Each pixel of the line is there, or not  */
static void
make_sharp (Content       *content,
            GimpPixelSide  side)
{
  GimpDrawable  *drawable = GIMP_DRAWABLE (content->layer);
  gint           length   = get_length (content, side);
  GeglRectangle  rect     = { content->x1, content->y1, 1, 1 };
  gfloat        *line     = g_new (gfloat, length * 4);
  gboolean       keep     = get_share (content, side, 0, 128, 255) >= 0.5;
  gint           i;

  if (side == GIMP_PIXEL_SIDE_RIGHT)
    rect.x = content->x2 - 1;
  if (side == GIMP_PIXEL_SIDE_BOTTOM)
    rect.y = content->y2 - 1;
  if (side <= GIMP_PIXEL_SIDE_RIGHT)
    rect.height = length;
  else
    rect.width = length;

  gegl_buffer_get (gimp_drawable_get_buffer (drawable), &rect, 1.0,
                   babl_format ("R'G'B'A float"), line,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (i = 0; i < length; i++)
    {
      /*  a corner that is not there stays so  */
      gint next = get_pixel (content, side, 1, i)[3];

      if (next >= FULL)
        line[4 * i + 3] = keep;
    }

  gimp_drawable_push_undo (drawable, NULL, NULL,
                           rect.x, rect.y, rect.width, rect.height);
  gegl_buffer_set (gimp_drawable_get_buffer (drawable), &rect, 0,
                   babl_format ("R'G'B'A float"), line, GEGL_AUTO_ROWSTRIDE);
  gimp_drawable_update (drawable, rect.x, rect.y, rect.width, rect.height);

  g_free (line);
}

static void
erase_stray (Content *content)
{
  GimpDrawable *drawable = GIMP_DRAWABLE (content->layer);
  GeglBuffer   *buffer   = gimp_drawable_get_buffer (drawable);
  gsize         n        = (gsize) content->width * content->height;
  guchar       *erase    = g_new0 (guchar, n);
  gint          x1       = content->width;
  gint          y1       = content->height;
  gint          x2       = 0;
  gint          y2       = 0;
  gint          x, y;

  if (find_stray (content, erase, NULL, NULL))
    {
      for (y = 0; y < content->height; y++)
        for (x = 0; x < content->width; x++)
          if (erase[(gsize) y * content->width + x])
            {
              x1 = MIN (x1, x);
              y1 = MIN (y1, y);
              x2 = MAX (x2, x + 1);
              y2 = MAX (y2, y + 1);
            }

      gimp_drawable_push_undo (drawable, NULL, NULL, x1, y1, x2 - x1, y2 - y1);

      for (y = y1; y < y2; y++)
        for (x = x1; x < x2; x++)
          if (erase[(gsize) y * content->width + x])
            gegl_buffer_clear (buffer, GEGL_RECTANGLE (x, y, 1, 1));

      gimp_drawable_update (drawable, x1, y1, x2 - x1, y2 - y1);
    }

  g_free (erase);
}


/*  public functions  */

GPtrArray *
gimp_image_check_pixels (GimpImage *image)
{
  GPtrArray *problems = g_ptr_array_new_with_free_func (problem_free);
  GPtrArray *contents = g_ptr_array_new_with_free_func (content_free);
  GList     *layers;
  GList     *list;
  gint       i, j;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), problems);

  layers = gimp_image_get_layer_list (image);

  for (list = layers; list; list = g_list_next (list))
    {
      Content *content;

      if (! gimp_item_is_visible (list->data)              ||
          gimp_viewable_get_children (list->data)          ||
          GIMP_IS_ADJUSTMENT_LAYER (list->data)            ||
          gimp_layer_is_floating_sel (list->data))
        continue;

      content = content_new (list->data);

      if (! content)
        continue;

      g_ptr_array_add (contents, content);

      check_canvas (problems, image, content);

      if (! gimp_item_is_content_locked (list->data, NULL))
        {
          check_soft_edges (problems, content);
          check_stray (problems, content);
        }
    }

  g_list_free (layers);

  for (i = 0; i < contents->len; i++)
    for (j = 0; j < contents->len; j++)
      if (i != j)
        {
          check_slit (problems, g_ptr_array_index (contents, i),
                      g_ptr_array_index (contents, j), FALSE);
          check_slit (problems, g_ptr_array_index (contents, i),
                      g_ptr_array_index (contents, j), TRUE);
        }

  check_alignment (problems, image, contents);

  g_ptr_array_unref (contents);

  return problems;
}

void
gimp_image_fix_pixel_problem (GimpImage              *image,
                              GimpContext            *context,
                              const GimpPixelProblem *problem)
{
  Content *content;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (GIMP_IS_CONTEXT (context));
  g_return_if_fail (problem != NULL);

  /*  it may be gone in the meantime  */
  if (! gimp_item_is_attached (GIMP_ITEM (problem->layer)))
    return;

  if (problem->dx || problem->dy)
    {
      gimp_item_translate (GIMP_ITEM (problem->layer),
                           problem->dx, problem->dy, TRUE);
      return;
    }

  if (gimp_item_is_content_locked (GIMP_ITEM (problem->layer), NULL))
    return;

  content = content_new (problem->layer);
  if (! content)
    return;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                               C_("undo-type", "Fix Pixels"));

  switch (problem->type)
    {
    case GIMP_PIXEL_PROBLEM_SHORT:
    case GIMP_PIXEL_PROBLEM_SLIT:
      if (! gimp_drawable_has_alpha (GIMP_DRAWABLE (content->layer)))
        gimp_layer_add_alpha (content->layer);
      repeat_line (image, context, content, problem->side, problem->amount, TRUE);
      break;

    case GIMP_PIXEL_PROBLEM_LINE:
      repeat_line (image, context, content, problem->side, problem->amount, FALSE);
      break;

    case GIMP_PIXEL_PROBLEM_SOFT_EDGE:
      make_sharp (content, problem->side);
      break;

    case GIMP_PIXEL_PROBLEM_STRAY:
      erase_stray (content);
      break;

    default:
      break;
    }

  gimp_image_undo_group_end (image);

  content_free (content);
}

gint
gimp_image_fix_all_pixels (GimpImage   *image,
                           GimpContext *context)
{
  GHashTable *done = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
  gboolean    more = TRUE;
  gint        n    = 0;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), 0);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), 0);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                               C_("undo-type", "Fix Pixels"));

  /*  One of them changes where others are, so look again after each. But never
   *  twice at the same one, two layers must not push each other around.
   */
  while (more && n < 100)
    {
      GPtrArray *problems = gimp_image_check_pixels (image);
      gint       i;

      more = FALSE;

      for (i = 0; i < problems->len && ! more; i++)
        {
          const GimpPixelProblem *problem = g_ptr_array_index (problems, i);
          gchar                  *key;

          key = g_strdup_printf ("%p %d %d", problem->layer, problem->type,
                                 problem->type == GIMP_PIXEL_PROBLEM_NOT_ALIGNED ?
                                 problem->dx != 0 : problem->side);

          if (g_hash_table_add (done, key))
            {
              gimp_image_fix_pixel_problem (image, context, problem);
              more = TRUE;
              n++;
            }
        }

      g_ptr_array_unref (problems);
    }

  gimp_image_undo_group_end (image);
  g_hash_table_unref (done);

  return n;
}
