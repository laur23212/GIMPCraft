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

/* gimptitlestyle.c — The finished styles of titles, as math.
 *
 * exports: see gimptitlestyle.h
 * used_by: see gimptitlestyle.h
 * rules:   see gimptitlestyle.h. It runs for every letter that is typed, keep
 *          it fast: only what is around the text is calculated, in threads.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>

#include "libgimpmath/gimpmath.h"

#include "gimptitlestyle.h"


#define THREAD_COST 32.0
#define FAR_AWAY    1e10f


/*  A color, made from the one of the text  */
typedef struct
{
  gfloat hue;     /*  degrees to turn it                      */
  gfloat light;   /*  from -1, black, to 1, white             */
} Tint;

typedef struct
{
  GimpTitleStyleInfo info;

  Tint   top;              /*  the letters, from the top to the bottom  */
  Tint   middle;
  Tint   bottom;

  gfloat line;             /*  around the letters                       */
  Tint   line_tint;
  gfloat line2;            /*  around the first line                    */
  Tint   line2_tint;

  gfloat deep_x, deep_y;   /*  makes blocks out of the letters          */
  Tint   deep_tint;

  gfloat glow;             /*  how far the light goes                   */
  gfloat glow_strength;
  Tint   glow_tint;

  gfloat shadow_y;
  gfloat shadow_blur;
  gfloat shadow_strength;

  gfloat box;              /*  space between the letters and the box    */
} Style;

/*  what the threads work on  */
typedef struct
{
  const gfloat *src;
  gfloat       *dest;
  gint          width;
  gint          height;
  gfloat        a;
  gfloat        b;
} Job;


#define BLACK { 0.0f, -1.0f }
#define WHITE { 0.0f,  1.0f }

static const Style styles[GIMP_TITLE_N_STYLES] =
{
  /*  CLEAN  */
  { { "Montserrat Bold", 0.85f, 0.0f, 0xffffff },
    .shadow_y = 0.03f, .shadow_blur = 0.16f, .shadow_strength = 0.75f },
  /*  POP  */
  { { "Montserrat Black", 0.9f, 0.0f, 0xffffff },
    .line = 0.07f, .line_tint = BLACK,
    .shadow_y = 0.06f, .shadow_blur = 0.12f, .shadow_strength = 0.6f },
  /*  NEON  */
  { { "Coiny", 1.0f, 0.02f, 0xff39e4 },
    .top = { 0.0f, 0.88f }, .middle = { 0.0f, 0.8f }, .bottom = { 0.0f, 0.7f },
    .line = 0.025f, .line_tint = { 0.0f, 0.0f },
    .glow = 0.36f, .glow_strength = 1.25f, .glow_tint = { -18.0f, 0.0f },
    .shadow_y = 0.0f, .shadow_blur = 0.55f, .shadow_strength = 0.6f },
  /*  GOLD  */
  { { "EB Garamond Medium", 1.15f, 0.05f, 0xe2ab3f },
    .top = { 8.0f, 0.78f }, .middle = { 0.0f, 0.12f }, .bottom = { -6.0f, -0.2f },
    .line = 0.016f, .line_tint = { -6.0f, -0.78f },
    .glow = 0.22f, .glow_strength = 0.4f, .glow_tint = { 0.0f, 0.0f },
    .shadow_y = 0.04f, .shadow_blur = 0.12f, .shadow_strength = 0.75f },
  /*  SUNSET  */
  { { "Sigmar", 0.9f, 0.02f, 0xffb84d },
    .top = { 8.0f, 0.3f }, .middle = { -18.0f, 0.12f }, .bottom = { -68.0f, 0.2f },
    .line = 0.045f, .line_tint = { -126.0f, -0.3f },
    .deep_x = 0.045f, .deep_y = 0.085f, .deep_tint = { -126.0f, -0.45f },
    .shadow_y = 0.02f, .shadow_blur = 0.12f, .shadow_strength = 0.4f },
  /*  COMIC  */
  { { "Bangers", 1.2f, 0.02f, 0xffd92e },
    .top = { 0.0f, 0.15f }, .middle = { 0.0f, 0.0f }, .bottom = { -14.0f, 0.0f },
    .line = 0.035f, .line_tint = BLACK,
    .deep_x = 0.055f, .deep_y = 0.05f, .deep_tint = BLACK },
  /*  BRUSH  */
  { { "Kaushan Script", 1.15f, 0.0f, 0x2f8fd0 },
    .line = 0.05f, .line_tint = WHITE,
    .shadow_y = 0.04f, .shadow_blur = 0.12f, .shadow_strength = 0.5f },
  /*  LABEL  */
  { { "Montserrat Bold", 0.75f, 0.0f, 0xffe11a },
    .shadow_y = 0.04f, .shadow_blur = 0.14f, .shadow_strength = 0.35f,
    .box = 0.32f },
  /*  MOVIE  */
  { { "Bebas Neue", 1.15f, 0.14f, 0xffffff },
    .top = { 0.0f, 0.0f }, .middle = { 0.0f, 0.0f }, .bottom = { 0.0f, -0.28f },
    .shadow_y = 0.02f, .shadow_blur = 0.3f, .shadow_strength = 0.85f },
  /*  BLOCK  */
  { { "Montserrat Black", 0.95f, 0.01f, 0xff5547 },
    .top = { 6.0f, 0.3f }, .middle = { 0.0f, 0.0f }, .bottom = { 0.0f, 0.0f },
    .deep_x = -0.07f, .deep_y = 0.1f, .deep_tint = { -6.0f, -0.52f },
    .shadow_y = 0.06f, .shadow_blur = 0.16f, .shadow_strength = 0.5f },
  /*  BUBBLE  */
  { { "Coiny", 1.0f, 0.03f, 0xff6fae },
    .top = { 0.0f, 0.35f }, .middle = { 0.0f, 0.0f }, .bottom = { 14.0f, 0.0f },
    .line = 0.05f, .line_tint = WHITE,
    .line2 = 0.045f, .line2_tint = { 0.0f, -0.45f },
    .shadow_y = 0.05f, .shadow_blur = 0.1f, .shadow_strength = 0.35f },
  /*  ELEGANT  */
  { { "EB Garamond Medium", 1.1f, 0.08f, 0xffffff },
    .shadow_y = 0.02f, .shadow_blur = 0.2f, .shadow_strength = 0.8f }
};


/*  private functions  */

static const Style *
get_style (gint style)
{
  return &styles[CLAMP (style, 0, GIMP_TITLE_N_STYLES - 1)];
}

static gfloat
get_brightness (const gfloat *color)
{
  return 0.3f * color[0] + 0.59f * color[1] + 0.11f * color[2];
}

static void
tint_color (const gfloat *color,
            const Tint   *tint,
            gfloat       *result)
{
  gfloat angle = tint->hue * G_PI / 180.0;
  gfloat c     = cosf (angle);
  gfloat s     = sinf (angle) / sqrtf (3.0f);
  gfloat k     = (1.0f - c) / 3.0f;
  gint   i;

  /*  around the axis of the grays  */
  for (i = 0; i < 3; i++)
    {
      gfloat value = (color[i]           * (c + k) +
                      color[(i + 1) % 3] * (k - s) +
                      color[(i + 2) % 3] * (k + s));

      value = CLAMP (value, 0.0f, 1.0f);

      if (tint->light > 0.0f)
        value += (1.0f - value) * tint->light;
      else
        value *= 1.0f + tint->light;

      result[i] = value;
    }
}

/*  A black line around black letters would not be seen, nor white on white  */
static void
get_line_color (const gfloat *color,
                const Tint   *tint,
                gfloat       *result)
{
  Tint other = *tint;

  if ((tint->light <= -1.0f && get_brightness (color) < 0.22f) ||
      (tint->light >=  1.0f && get_brightness (color) > 0.85f))
    other.light = -tint->light;

  tint_color (color, &other, result);
}

static void
run (gsize                           size,
     GeglParallelDistributeRangeFunc func,
     Job                            *job)
{
  gegl_parallel_distribute_range (size, THREAD_COST / MAX (1, job->width), func, job);
}

/*  The square of the distance to the next letter: first in the columns ...  */
static void
distance_columns (gsize    offset,
                  gsize    size,
                  gpointer data)
{
  Job     *job  = data;
  gint     n    = size;
  gint    *last = g_new (gint, n);
  gint     x, y;

  for (x = 0; x < n; x++)
    last[x] = -1;

  for (y = 0; y < job->height; y++)
    {
      const gfloat *s = job->src  + (gsize) y * job->width + offset;
      gfloat       *d = job->dest + (gsize) y * job->width + offset;

      for (x = 0; x < n; x++)
        {
          if (s[x] >= 0.5f)
            last[x] = y;

          d[x] = last[x] < 0 ? FAR_AWAY : SQR ((gfloat) (y - last[x]));
        }
    }

  for (x = 0; x < n; x++)
    last[x] = -1;

  for (y = job->height - 1; y >= 0; y--)
    {
      const gfloat *s = job->src  + (gsize) y * job->width + offset;
      gfloat       *d = job->dest + (gsize) y * job->width + offset;

      for (x = 0; x < n; x++)
        {
          if (s[x] >= 0.5f)
            last[x] = y;

          if (last[x] >= 0)
            d[x] = MIN (d[x], SQR ((gfloat) (last[x] - y)));
        }
    }

  g_free (last);
}

/*  ... then in the rows, see "Distance Transforms of Sampled Functions" by
 *  Felzenszwalb and Huttenlocher
 */
static void
distance_rows (gsize    offset,
               gsize    size,
               gpointer data)
{
  Job    *job = data;
  gint    w   = job->width;
  gfloat *f   = g_new (gfloat, w);
  gint   *v   = g_new (gint, w);
  gfloat *z   = g_new (gfloat, w + 1);
  gsize   y;
  gint    q;

  for (y = offset; y < offset + size; y++)
    {
      gfloat *d = job->dest + y * w;
      gint    k = -1;

      memcpy (f, d, w * sizeof (gfloat));

      for (q = 0; q < w; q++)
        {
          gfloat start = -FAR_AWAY;

          if (f[q] >= FAR_AWAY)
            continue;

          while (k >= 0)
            {
              start = ((f[q] + (gfloat) q * q) - (f[v[k]] + (gfloat) v[k] * v[k])) /
                      (2.0f * (q - v[k]));
              if (start > z[k])
                break;
              k--;
              start = -FAR_AWAY;
            }

          k++;
          v[k]     = q;
          z[k]     = start;
          z[k + 1] = FAR_AWAY;
        }

      if (k < 0)
        continue;

      for (q = 0, k = 0; q < w; q++)
        {
          while (z[k + 1] < q)
            k++;

          d[q] = SQR ((gfloat) (q - v[k])) + f[v[k]];
        }
    }

  g_free (f);
  g_free (v);
  g_free (z);
}

/*  "a" is how far to go  */
static void
grow_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  Job   *job = data;
  gsize  i;

  for (i = offset * job->width; i < (offset + size) * job->width; i++)
    {
      gfloat d = job->src[i];

      d = d >= SQR (job->a + 1.0f) ? 0.0f : job->a + 1.0f - sqrtf (d);
      job->dest[i] = CLAMP (d, 0.0f, 1.0f);
    }
}

/*  "a" and "b" are how far to pull it  */
static void
pull_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  Job  *job   = data;
  gint  steps = MAX (1, (gint) ceilf (MAX (fabsf (job->a), fabsf (job->b))));
  gint  w     = job->width;
  gint  y, x, i;

  for (y = offset; y < (gint) (offset + size); y++)
    {
      gfloat *d = job->dest + (gsize) y * w;

      memset (d, 0, w * sizeof (gfloat));

      for (i = 0; i <= steps; i++)
        {
          gint dx = RINT (job->a * i / steps);
          gint dy = RINT (job->b * i / steps);

          if (y - dy < 0 || y - dy >= job->height)
            continue;

          for (x = MAX (0, dx); x < MIN (w, w + dx); x++)
            d[x] = MAX (d[x], job->src[(gsize) (y - dy) * w + x - dx]);
        }
    }
}

/*  "a" is the radius  */
static void
blur_rows (gsize    offset,
           gsize    size,
           gpointer data)
{
  Job   *job = data;
  gint   w   = job->width;
  gint   r   = job->a;
  gfloat f   = 1.0f / (2 * r + 1);
  gsize  y;
  gint   x;

  for (y = offset; y < offset + size; y++)
    {
      const gfloat *s   = job->src  + y * w;
      gfloat       *d   = job->dest + y * w;
      gdouble       sum = 0.0;

      for (x = 0; x < r && x < w; x++)
        sum += s[x];

      for (x = 0; x < w; x++)
        {
          if (x + r < w)
            sum += s[x + r];
          if (x - r - 1 >= 0)
            sum -= s[x - r - 1];

          d[x] = sum * f;
        }
    }
}

static void
blur_columns (gsize    offset,
              gsize    size,
              gpointer data)
{
  Job     *job  = data;
  gint     w    = job->width;
  gint     h    = job->height;
  gint     r    = job->a;
  gfloat   f    = 1.0f / (2 * r + 1);
  gint     n    = size;
  gdouble *sums = g_new0 (gdouble, n);
  gint     x, y;

  for (y = 0; y < r && y < h; y++)
    for (x = 0; x < n; x++)
      sums[x] += job->src[(gsize) y * w + offset + x];

  for (y = 0; y < h; y++)
    {
      const gfloat *in  = (y + r < h ?
                           job->src + (gsize) (y + r) * w + offset : NULL);
      const gfloat *out = (y - r - 1 >= 0 ?
                           job->src + (gsize) (y - r - 1) * w + offset : NULL);
      gfloat       *d   = job->dest + (gsize) y * w + offset;

      if (in)
        for (x = 0; x < n; x++)
          sums[x] += in[x];
      if (out)
        for (x = 0; x < n; x++)
          sums[x] -= out[x];

      for (x = 0; x < n; x++)
        d[x] = sums[x] * f;
    }

  g_free (sums);
}

/*  Three times a mean is close to a real blur, it ends after @radius pixels  */
static void
blur (const gfloat *src,
      gfloat       *dest,
      gfloat       *tmp,
      gint          width,
      gint          height,
      gfloat        radius)
{
  Job  job = { src, tmp, width, height, 0.0f, 0.0f };
  gint i;

  job.a = MAX (1, (gint) (radius / 3.0f));

  for (i = 0; i < 3; i++)
    {
      job.src  = i == 0 ? src : dest;
      job.dest = tmp;
      run (height, blur_rows, &job);

      job.src  = tmp;
      job.dest = dest;
      gegl_parallel_distribute_range (width, THREAD_COST / MAX (1, height),
                                      blur_columns, &job);
    }
}

typedef struct
{
  gfloat       *pixels;
  const gfloat *mask;
  gint          width;
  gint          height;
  gint          shift_y;
  gfloat        strength;
  gfloat        color[3];
} Paint;

/*  Puts a color above what is there  */
static inline void
put (gfloat       *pixel,
     const gfloat *color,
     gfloat        alpha)
{
  gfloat rest = pixel[3] * (1.0f - alpha);
  gfloat sum  = alpha + rest;
  gint   c;

  if (alpha <= 0.0f)
    return;

  for (c = 0; c < 3; c++)
    pixel[c] = (color[c] * alpha + pixel[c] * rest) / sum;
  pixel[3] = sum;
}

static void
paint_rows (gsize    offset,
            gsize    size,
            gpointer data)
{
  Paint *paint = data;
  gint   y, x;

  for (y = offset; y < (gint) (offset + size); y++)
    {
      gfloat       *p = paint->pixels + (gsize) y * paint->width * 4;
      const gfloat *m;

      if (y - paint->shift_y < 0 || y - paint->shift_y >= paint->height)
        continue;

      m = paint->mask + (gsize) (y - paint->shift_y) * paint->width;

      for (x = 0; x < paint->width; x++, p += 4)
        put (p, paint->color, MIN (1.0f, m[x] * paint->strength));
    }
}

static void
paint_mask (gfloat       *pixels,
            const gfloat *mask,
            gint          width,
            gint          height,
            gint          shift_y,
            gfloat        strength,
            const gfloat *color)
{
  Paint paint = { pixels, mask, width, height, shift_y, strength,
                  { color[0], color[1], color[2] } };

  gegl_parallel_distribute_range (height, THREAD_COST / MAX (1, width),
                                  paint_rows, &paint);
}

/*  A box with round corners  */
static void
make_box (gfloat              *mask,
          gint                 width,
          gint                 height,
          const GeglRectangle *box)
{
  gfloat radius = 0.28f * box->height;
  gint   x, y;

  radius = MIN (radius, 0.5f * box->width);

  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gfloat dx = fabsf (x + 0.5f - box->x - 0.5f * box->width)  -
                    0.5f * box->width  + radius;
        gfloat dy = fabsf (y + 0.5f - box->y - 0.5f * box->height) -
                    0.5f * box->height + radius;
        gfloat d  = (hypotf (MAX (dx, 0.0f), MAX (dy, 0.0f)) +
                     MIN (MAX (dx, dy), 0.0f) - radius);

        mask[(gsize) y * width + x] = CLAMP (0.5f - d, 0.0f, 1.0f);
      }
}


/*  public functions  */

const GimpTitleStyleInfo *
gimp_title_style_get_info (gint style)
{
  return &get_style (style)->info;
}

gint
gimp_title_style_get_margin (gint    style,
                             gdouble font_size)
{
  const Style *s      = get_style (style);
  gfloat       shape  = s->line + s->line2 + s->box +
                        MAX (fabsf (s->deep_x), fabsf (s->deep_y));
  gfloat       around = MAX (s->glow, s->shadow_blur + s->shadow_y);

  return (gint) ceil ((shape + around) * font_size) + 4;
}

void
gimp_title_style_render (gint     style,
                         gdouble  font_size,
                         gfloat  *pixels,
                         gint     width,
                         gint     height)
{
  const Style   *s    = get_style (style);
  gsize          n    = (gsize) width * height;
  gfloat        *text = g_new (gfloat, n * 4);
  gfloat        *letters;
  gfloat        *distance;
  gfloat        *shape;       /*  everything but the shadow and the light  */
  gfloat        *mask;
  gfloat        *tmp;
  gfloat        *position;    /*  in the line, for the colors  */
  gfloat         color[3]     = { 0.0f, 0.0f, 0.0f };
  gfloat         tinted[3][3];
  gfloat         other[3];
  gdouble        sums[4]      = { 0.0, };
  GeglRectangle  box;
  gint           x1 = width, y1 = height, x2 = -1, y2 = -1;
  gint           start;
  gint           gap;
  gint           x, y, c;
  gsize          i;
  Job            job;
  gboolean       plain;

  memcpy (text, pixels, n * 4 * sizeof (gfloat));
  memset (pixels, 0, n * 4 * sizeof (gfloat));

  letters  = g_new (gfloat, n);
  distance = g_new (gfloat, n);
  shape    = g_new (gfloat, n);
  mask     = g_new (gfloat, n);
  tmp      = g_new (gfloat, MAX (n, (gsize) height));
  position = g_new0 (gfloat, height);

  for (y = 0, i = 0; y < height; y++)
    for (x = 0; x < width; x++, i++)
      {
        gfloat alpha = CLAMP (text[4 * i + 3], 0.0f, 1.0f);

        letters[i] = alpha;

        if (alpha > 0.0f)
          {
            for (c = 0; c < 3; c++)
              sums[c] += text[4 * i + c] * alpha;
            sums[3] += alpha;

            if (alpha >= 0.5f)
              {
                x1 = MIN (x1, x);
                x2 = MAX (x2, x);
                y1 = MIN (y1, y);
                y2 = MAX (y2, y);
                position[y] = 1.0f;
              }
          }
      }

  if (x2 < 0)
    goto out;

  for (c = 0; c < 3; c++)
    color[c] = CLAMP (sums[c] / sums[3], 0.0, 1.0);

  /*  every line of the text gets all the colors. Accents and the dot of the
   *  letter i belong to the line below them.
   */
  gap = MAX (1, (gint) (0.12 * font_size));

  for (y = y1, start = y1; y <= y2; y++)
    {
      gint next = y + 1;

      while (next <= y2 && position[next] == 0.0f)
        next++;

      if (next > y2 || (next - y > gap && y - start > 0.4 * font_size))
        {
          gint row;

          for (row = start; row < next && row < height; row++)
            tmp[row] = CLAMP ((row - start) / (gfloat) MAX (1, y - start),
                              0.0f, 1.0f);
          start = next;
        }

      y = next - 1;
    }

  for (y = 0; y < height; y++)
    position[y] = (y < y1 ? 0.0f : (y > y2 ? 1.0f : tmp[y]));

  job.width  = width;
  job.height = height;

  if (s->line > 0.0f)
    {
      job.src  = letters;
      job.dest = distance;
      gegl_parallel_distribute_range (width, THREAD_COST / height,
                                      distance_columns, &job);
      run (height, distance_rows, &job);
    }

  /*  the outside, for what is behind it  */
  if (s->box > 0.0f)
    {
      gint space = RINT (s->box * font_size);

      box.x      = x1 - space * 5 / 4;
      box.y      = y1 - space;
      box.width  = x2 + 1 - x1 + space * 5 / 2;
      box.height = y2 + 1 - y1 + space * 2;

      make_box (shape, width, height, &box);
    }
  else if (s->line > 0.0f)
    {
      job.src  = distance;
      job.dest = shape;
      job.a    = (s->line + s->line2) * font_size;
      run (height, grow_rows, &job);
    }
  else
    {
      memcpy (shape, letters, n * sizeof (gfloat));
    }

  if (s->deep_x != 0.0f || s->deep_y != 0.0f)
    {
      memcpy (tmp, shape, n * sizeof (gfloat));
      job.src  = tmp;
      job.dest = shape;
      job.a    = s->deep_x * font_size;
      job.b    = s->deep_y * font_size;
      run (height, pull_rows, &job);
    }

  if (s->shadow_strength > 0.0f)
    {
      static const gfloat black[3] = { 0.0f, 0.0f, 0.0f };

      blur (shape, mask, tmp, width, height, s->shadow_blur * font_size);
      paint_mask (pixels, mask, width, height,
                  RINT (s->shadow_y * font_size), s->shadow_strength, black);
    }

  if (s->glow > 0.0f)
    {
      tint_color (color, &s->glow_tint, other);
      blur (shape, mask, tmp, width, height, s->glow * font_size);
      paint_mask (pixels, mask, width, height, 0, s->glow_strength, other);

      blur (shape, mask, tmp, width, height, 0.4f * s->glow * font_size);
      paint_mask (pixels, mask, width, height, 0, 0.8f * s->glow_strength, color);
    }

  if (s->box > 0.0f)
    {
      paint_mask (pixels, shape, width, height, 0, 1.0f, color);

      /*  dark on light, light on dark  */
      color[0] = color[1] = color[2] =
        get_brightness (color) > 0.5f ? 0.07f : 1.0f;
    }

  if (s->deep_x != 0.0f || s->deep_y != 0.0f)
    {
      get_line_color (color, &s->deep_tint, other);
      paint_mask (pixels, shape, width, height, 0, 1.0f, other);
    }

  if (s->line2 > 0.0f)
    {
      tint_color (color, &s->line2_tint, other);
      job.src  = distance;
      job.dest = mask;
      job.a    = (s->line + s->line2) * font_size;
      run (height, grow_rows, &job);
      paint_mask (pixels, mask, width, height, 0, 1.0f, other);
    }

  if (s->line > 0.0f)
    {
      get_line_color (color, &s->line_tint, other);
      job.src  = distance;
      job.dest = mask;
      job.a    = s->line * font_size;
      run (height, grow_rows, &job);
      paint_mask (pixels, mask, width, height, 0, 1.0f, other);
    }

  tint_color (color, &s->top,    tinted[0]);
  tint_color (color, &s->middle, tinted[1]);
  tint_color (color, &s->bottom, tinted[2]);

  /*  letters with different colors keep them  */
  plain = (s->box == 0.0f &&
           s->top.hue    == 0.0f && s->top.light    == 0.0f &&
           s->middle.hue == 0.0f && s->middle.light == 0.0f &&
           s->bottom.hue == 0.0f && s->bottom.light == 0.0f);

  for (y = y1 > 0 ? y1 - 1 : 0; y <= MIN (y2 + 1, height - 1); y++)
    {
      gfloat        p    = 2.0f * position[y];
      const gfloat *from = tinted[p < 1.0f ? 0 : 1];
      const gfloat *to   = tinted[p < 1.0f ? 1 : 2];

      p = p < 1.0f ? p : p - 1.0f;

      for (c = 0; c < 3; c++)
        other[c] = from[c] + (to[c] - from[c]) * p;

      for (x = 0, i = (gsize) y * width; x < width; x++, i++)
        put (pixels + 4 * i, plain ? text + 4 * i : other, letters[i]);
    }

 out:
  g_free (position);
  g_free (tmp);
  g_free (mask);
  g_free (shape);
  g_free (distance);
  g_free (letters);
  g_free (text);
}
