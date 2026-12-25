/* fix.c — Retouching: takes things away, copies, lightens, blurs, erases, pushes.
 *
 * exports: cut(), stamp(), heal(), finish(), smeared(), grow(), mark(), copy(),
 *          push(), smudge(), unshade()
 * used_by: web/worker.js
 * related: app/core/gimpinpaint.c and gimpfilldetail.h are included, not copied
 * rules:   A mask covers only the part of the picture that changes: mx, my, mw, mh.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android retouch | created
 */
#include "engine.h"
#include <glib.h>

#include "../../app/core/gimpinpaint.c"
#include "../../app/core/gimpfilldetail.h"
#include "../../app/operations/gimpportrait.h"

/*  A part of a picture in another size: the mean when it gets smaller, smooth when
 *  it gets larger. The corners are places in the source, and may be outside.
 */
static void
resample (const float *src, int w, int h, float x0, float y0, float x1, float y1, float *dst, int dw, int dh)
{
  float *tmp = get ((size_t) dw * h * 4 * sizeof (float));
  int    axis;

  for (axis = 0; axis < 2; axis++)
    {
      int          n = axis ? h : w, m = axis ? dh : dw, lines = axis ? dw : h, i, l, k, c;
      size_t       in_step  = axis ? (size_t) dw * 4 : 4, in_next  = axis ? 4 : (size_t) w * 4;
      size_t       out_step = axis ? (size_t) dw * 4 : 4, out_next = axis ? 4 : (size_t) dw * 4;
      const float *in = axis ? tmp : src;
      float       *out = axis ? dst : tmp;
      float        start = axis ? y0 : x0, scale = (axis ? y1 - y0 : x1 - x0) / m;
      int         *at     = get (sizeof (int) * (size_t) ((int) scale + 6));
      float       *weight = get (sizeof (float) * (size_t) ((int) scale + 6));

      for (i = 0; i < m; i++)
        {
          int parts = 0;

          if (scale > 1.0f)
            {
              float low = start + i * scale, high = low + scale;

              for (k = (int) floorf (low); k < high; k++)
                {
                  float share = (MIN (high, k + 1.0f) - MAX (low, (float) k)) / scale;

                  if (share > 0.0f) { at[parts] = CLAMP (k, 0, n - 1); weight[parts++] = share; }
                }
            }
          else
            {
              float p = start + (i + 0.5f) * scale - 0.5f, t = p - floorf (p);
              float q[4] = { ((-0.5f * t + 1.0f) * t - 0.5f) * t, (1.5f * t - 2.5f) * t * t + 1.0f,
                             ((-1.5f * t + 2.0f) * t + 0.5f) * t, (0.5f * t - 0.5f) * t * t };

              for (k = 0; k < 4; k++) { at[k] = CLAMP ((int) floorf (p) + k - 1, 0, n - 1); weight[k] = q[k]; }
              parts = 4;
            }

          for (l = 0; l < lines; l++)
            {
              float *o = out + l * out_next + i * out_step, s[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

              for (k = 0; k < parts; k++)
                {
                  const float *p = in + l * in_next + at[k] * in_step;

                  for (c = 0; c < 4; c++) s[c] += weight[k] * p[c];
                }
              memcpy (o, s, sizeof (s));
            }
        }
      free (at); free (weight);
    }
  free (tmp);
}

/*  multiplied with alpha, 0..1  */
static float *
to_floats (const u8 *src, int w, int x, int y, int cw, int ch)
{
  float *f = get ((size_t) cw * ch * 4 * sizeof (float)), *d = f;
  int    i, k;

  for (k = 0; k < ch; k++)
    {
      const u8 *p = src + 4 * ((size_t) (y + k) * w + x);

      for (i = 0; i < cw; i++, p += 4, d += 4)
        {
          float a = p[3] / 255.0f;

          d[0] = p[0] / 255.0f * a; d[1] = p[1] / 255.0f * a; d[2] = p[2] / 255.0f * a; d[3] = a;
        }
    }
  return f;
}
static void
to_bytes (const float *f, u8 *out, size_t n)
{
  for (; n; n--, f += 4, out += 4)
    {
      float k = f[3] > 1e-4f ? 255.0f / f[3] : 0.0f;

      out[0] = byte (f[0] * k); out[1] = byte (f[1] * k); out[2] = byte (f[2] * k); out[3] = byte (f[3] * 255.0f);
    }
}

/*  a part of the picture, in another size  */
EXPORT (cut) void
cut (const u8 *image, int w, int h, int x, int y, int cw, int ch, u8 *out, int dw, int dh)
{
  float *f = to_floats (image, w, x, y, cw, ch), *d;

  if (cw == dw && ch == dh) { to_bytes (f, out, (size_t) dw * dh); free (f); return; }
  d = get ((size_t) dw * dh * 4 * sizeof (float));
  resample (f, cw, ch, 0, 0, cw, ch, d, dw, dh);
  to_bytes (d, out, (size_t) dw * dh);
  free (d); free (f);
}

/*  puts a patch over the picture, at x, y, as large as pw * k  */
EXPORT (stamp) void
stamp (u8 *image, int w, int h, const u8 *patch, int pw, int ph, float x, float y, float k)
{
  int    x1 = MAX (0, (int) floorf (x + 1e-3f)), y1 = MAX (0, (int) floorf (y + 1e-3f));
  int    x2 = MIN (w, (int) ceilf (x + pw * k - 1e-3f)), y2 = MIN (h, (int) ceilf (y + ph * k - 1e-3f)), dw = x2 - x1, dh = y2 - y1, i, j, c;
  float *f, *d;

  if (dw < 1 || dh < 1) return;
  f = to_floats (patch, pw, 0, 0, pw, ph);
  if (k == 1.0f && dw == pw && dh == ph) d = f;
  else
    {
      d = get ((size_t) dw * dh * 4 * sizeof (float));
      resample (f, pw, ph, (x1 - x) / k, (y1 - y) / k, (x2 - x) / k, (y2 - y) / k, d, dw, dh);
    }

  for (j = 0; j < dh; j++)
    for (i = 0; i < dw; i++)
      {
        u8          *p = image + 4 * ((size_t) (j + y1) * w + i + x1);
        const float *s = d + 4 * ((size_t) j * dw + i);

        if (s[3] > 0.002f)
          for (c = 0; c < 3; c++) p[c] = byte (s[c] * 255.0f + p[c] * (1.0f - MIN (s[3], 1.0f)));
      }
  if (d != f) free (d);
  free (f);
}

/*  Continues the surroundings into the hole, at the size it has here  */
EXPORT (heal) void
heal (u8 *image, const u8 *hole, int w, int h)
{
  float *f = to_floats (image, w, 0, 0, w, h);

  gimp_inpaint_fill (f, hole, w, h, 3, w * 31 + h);
  to_bytes (f, image, (size_t) w * h);
  free (f);
}

/*  Makes a patch of @image: what was drawn for the hole gets its size, its fine
 *  detail and a soft edge. Everything else is transparent afterwards.
 */
EXPORT (finish) void
finish (u8 *image, const u8 *hole, int w, int h, const u8 *drawn, int dw, int dh)
{
  size_t n = (size_t) w * h, i;
  float *small = to_floats (drawn, dw, 0, 0, dw, dh), *large = get (n * 4 * sizeof (float));
  float *pixels = get (n * 3 * sizeof (float)), *cover = get (n * 3 * sizeof (float));
  float  scale = (float) MAX (w, h) / MAX (dw, dh);
  int    c;

  resample (small, dw, dh, 0, 0, dw, dh, large, w, h);
  free (small);
  for (i = 0; i < n; i++)
    for (c = 0; c < 3; c++)
      {
        pixels[3 * i + c] = hole[i] ? unit (large[4 * i + c]) : image[4 * i + c] / 255.0f;
        cover[3 * i + c]  = hole[i] ? 1.0f : 0.0f;
      }
  gimp_fill_detail_blur (cover, w, h, 1);
  if (scale > 1.15f)
    gimp_fill_detail (pixels, hole, w, h, scale, NULL, NULL);

  for (i = 0; i < n; i++)
    {
      float a = hole[i] ? 1.0f : MIN (1.0f, cover[3 * i] * 1.5f);

      for (c = 0; c < 3; c++) image[4 * i + c] = byte ((hole[i] ? pixels[3 * i + c] : large[4 * i + c]) * 255.0f);
      image[4 * i + 3] = byte (a * 255.0f);
    }
  free (large); free (pixels); free (cover);
}

/*  In small and strongly compressed photos the colors of a thing reach far over its
 *  edge. The same as is_smeared() in gimpphotofiller.cc.
 */
EXPORT (smeared) int
smeared (const u8 *image, int w, int h)
{
  int    x0 = MAX (0, (w - 1024) / 2), y0 = MAX (0, (h - 1024) / 2), W = MIN (w, 1024), H = MIN (h, 1024), x, y, a, k;
  double next[2] = { 0, 0 }, away[2] = { 0, 0 };

  for (y = 0; y < H - 8; y++)
    for (x = 0; x < W - 8; x++)
      {
        const u8 *here = image + 4 * ((size_t) (y + y0) * w + x + x0);

        for (a = 0; a < 2; a++)
          for (k = 1; k <= 8; k += 7)
            {
              const u8 *there = here + (a ? (size_t) w * 4 : 4) * k;
              double   *sums  = k == 1 ? next : away;

              sums[0] += abs ((here[2] - here[1]) - (there[2] - there[1]));
              sums[1] += abs (here[1] - there[1]);
            }
      }
  if (away[0] < 0.05 * away[1]) return next[1] < 0.25 * away[1];
  return next[0] < 0.26 * away[0];
}

/*  makes what is in the mask larger, by a round shape  */
EXPORT (grow) void
grow (u8 *mask, int w, int h, float radius)
{
  int    r = (int) ceilf (radius), x, y, k;
  int   *down = get (sizeof (int) * (size_t) w * h);
  float  most = radius * radius;

  for (x = 0; x < w; x++)
    {
      int d = 9999;

      for (y = 0; y < h; y++)      { d = mask[(size_t) y * w + x] > 127 ? 0 : d + 1; down[(size_t) y * w + x] = d; }
      for (d = 9999, y = h; y--; ) { d = mask[(size_t) y * w + x] > 127 ? 0 : d + 1; down[(size_t) y * w + x] = MIN (d, down[(size_t) y * w + x]); }
    }
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++)
      {
        const int *d = down + (size_t) y * w;
        int        in = 0;

        for (k = MAX (0, x - r); k <= MIN (w - 1, x + r) && ! in; k++)
          in = d[k] <= r && (float) (k - x) * (k - x) + (float) d[k] * d[k] <= most;
        mask[(size_t) y * w + x] = in ? 255 : 0;
      }
  free (down);
}


/*  brushes that change what is there  */

enum { MARK_LIGHT, MARK_DARK, MARK_COLOR, MARK_GRAY, MARK_BLUR, MARK_SHARP, MARK_ERASE, MARK_RED };

EXPORT (mark) void
mark (u8 *image, int w, int h, const u8 *mask, int mx, int my, int mw, int mh, int kind, float amount, float size)
{
  u8   *other = NULL;
  int   ox = 0, oy = 0, ow = 0, x, y, c, i;
  float table[256];

  if (kind == MARK_LIGHT || kind == MARK_DARK)
    for (i = 0; i < 256; i++)
      table[i] = 255.0f * powf (i / 255.0f, kind == MARK_LIGHT ? 1.0f / (1.0f + 1.5f * amount) : 1.0f + 1.8f * amount);

  if (kind == MARK_BLUR || kind == MARK_SHARP)
    {
      int margin = (int) ceilf (size * 3.0f) + 1, oh;

      ox = MAX (0, mx - margin); oy = MAX (0, my - margin);
      ow = MIN (w, mx + mw + margin) - ox; oh = MIN (h, my + mh + margin) - oy;
      other = get ((size_t) ow * oh * 4);
      for (y = 0; y < oh; y++) memcpy (other + (size_t) y * ow * 4, image + 4 * ((size_t) (y + oy) * w + ox), (size_t) ow * 4);
      if (kind == MARK_BLUR) gauss (other, ow, oh, size, 1.0f); else unsharp (other, ow, oh, size, amount * 2.2f, 1.0f);
    }

  for (y = MAX (0, my); y < MIN (h, my + mh); y++)
    for (x = MAX (0, mx); x < MIN (w, mx + mw); x++)
      {
        float m = mask[(size_t) (y - my) * mw + x - mx] / 255.0f, l;
        u8   *p = image + 4 * ((size_t) y * w + x);

        if (m <= 0.0f) continue;
        switch (kind)
          {
          case MARK_LIGHT:
          case MARK_DARK:
            for (c = 0; c < 3; c++) p[c] = byte (p[c] + m * (table[p[c]] - p[c]));
            break;
          case MARK_COLOR:
          case MARK_GRAY:
            l = 0.30f * p[0] + 0.59f * p[1] + 0.11f * p[2];
            m *= kind == MARK_COLOR ? amount : - amount;
            for (c = 0; c < 3; c++) p[c] = byte (p[c] + m * (p[c] - l));
            break;
          case MARK_BLUR:
          case MARK_SHARP:
            for (c = 0; c < 3; c++) p[c] = byte (p[c] + m * (other[4 * ((size_t) (y - oy) * ow + x - ox) + c] - p[c]));
            break;
          case MARK_ERASE:
            p[3] = byte (p[3] * (1.0f - m));
            break;
          case MARK_RED:
            {
              /*  as in the red eye removal of GEGL  */
              float r = p[0] * 0.5133333f, b = p[2] * 0.1933333f, t = (amount - 0.4f) * 2.0f * 255.0f;

              if (r >= p[1] - t && r >= b - t)
                p[0] = byte (p[0] + m * (MIN ((p[1] + b) / (2.0f * 0.5133333f), 255.0f) - p[0]));
            }
            break;
          }
      }
  free (other);
}

/*  Copies from dx, dy away. @blend: with the light and the color of the new place  */
EXPORT (copy) void
copy (u8 *image, int w, int h, const u8 *mask, int mx, int my, int mw, int mh, int dx, int dy, int blend)
{
  size_t n = (size_t) mw * mh;
  u8    *from = get (n * 4);
  float *more = NULL;
  int    f = 1, W = 0, H = 0, x, y, c;

  for (y = 0; y < mh; y++)
    for (x = 0; x < mw; x++)
      memcpy (from + 4 * ((size_t) y * mw + x),
              image + 4 * ((size_t) CLAMP (my + y + dy, 0, h - 1) * w + CLAMP (mx + x + dx, 0, w - 1)), 4);

  if (blend)
    {
      /*  the difference changes slowly, a small picture of it is enough  */
      u8    *hole;
      float *d;
      int   *count;

      f = MAX (1, MAX (mw, mh) / 260);
      W = (mw + f - 1) / f; H = (mh + f - 1) / f;
      hole  = get_empty ((size_t) W * H, 1);
      d     = get_empty ((size_t) W * H * 4, sizeof (float));
      count = get_empty ((size_t) W * H, sizeof (int));
      for (y = 0; y < mh; y++)
        for (x = 0; x < mw; x++)
          {
            size_t    s = (size_t) (y / f) * W + x / f, o = (size_t) y * mw + x;
            const u8 *p = image + 4 * ((size_t) CLAMP (my + y, 0, h - 1) * w + CLAMP (mx + x, 0, w - 1));

            if (mask[o] > 25) hole[s] = 1;
            for (c = 0; c < 3; c++) d[4 * s + c] += p[c] - from[4 * o + c];
            count[s]++;
          }
      for (x = 0; x < W * H; x++)
        for (c = 0; c < 4; c++) d[4 * x + c] = hole[x] ? 0.0f : d[4 * x + c] / count[x];
      if (memchr (hole, 0, (size_t) W * H)) { gimp_inpaint_membrane (d, hole, W, H); more = d; } else free (d);
      free (hole); free (count);
    }

  for (y = MAX (0, -my); y < MIN (mh, h - my); y++)
    for (x = MAX (0, -mx); x < MIN (mw, w - mx); x++)
      {
        size_t    o = (size_t) y * mw + x;
        float     m = mask[o] / 255.0f, add[3] = { 0.0f, 0.0f, 0.0f };
        const u8 *s = from + 4 * o;
        u8       *p = image + 4 * ((size_t) (y + my) * w + x + mx);

        if (m <= 0.0f) continue;
        if (more)
          {
            float gx = CLAMP ((x + 0.5f) / f - 0.5f, 0.0f, W - 1.0f), gy = CLAMP ((y + 0.5f) / f - 0.5f, 0.0f, H - 1.0f);
            int   ix = (int) gx, iy = (int) gy, jx = MIN (ix + 1, W - 1), jy = MIN (iy + 1, H - 1);

            gx -= ix; gy -= iy;
            for (c = 0; c < 3; c++)
              add[c] = (more[4 * (iy * W + ix) + c] * (1 - gx) + more[4 * (iy * W + jx) + c] * gx) * (1 - gy) +
                       (more[4 * (jy * W + ix) + c] * (1 - gx) + more[4 * (jy * W + jx) + c] * gx) * gy;
          }
        for (c = 0; c < 3; c++) p[c] = byte (p[c] + m * (CLAMP (s[c] + add[c], 0.0f, 255.0f) - p[c]));
        if (! blend) p[3] = byte (p[3] + m * (s[3] - p[3]));
      }
  free (more); free (from);
}

/*  Every place comes from somewhere else: @field has x and y, as parts of the width  */
EXPORT (push) void
push (const u8 *src, u8 *dst, int w, int h, const float *field, int fw, int fh)
{
  int x, y, c;

  for (y = 0; y < h; y++)
    {
      float        gy = CLAMP ((y + 0.5f) * fh / h - 0.5f, 0.0f, fh - 1.0f);
      int          iy = (int) gy;
      const float *a = field + 2 * (size_t) iy * fw, *b = field + 2 * (size_t) MIN (iy + 1, fh - 1) * fw;

      gy -= iy;
      for (x = 0; x < w; x++, dst += 4)
        {
          float gx = CLAMP ((x + 0.5f) * fw / w - 0.5f, 0.0f, fw - 1.0f), d[2];
          int   ix = (int) gx, jx = MIN (ix + 1, fw - 1);

          gx -= ix;
          for (c = 0; c < 2; c++)
            d[c] = ((a[2 * ix + c] * (1 - gx) + a[2 * jx + c] * gx) * (1 - gy) + (b[2 * ix + c] * (1 - gx) + b[2 * jx + c] * gx) * gy) * w;

          if (fabsf (d[0]) < 0.02f && fabsf (d[1]) < 0.02f)
            memcpy (dst, src + 4 * ((size_t) y * w + x), 4);
          else
            {
              float     X = CLAMP (x + d[0], 0.0f, w - 1.0f), Y = CLAMP (y + d[1], 0.0f, h - 1.0f);
              int       x0 = (int) X, y0 = (int) Y, x1 = MIN (x0 + 1, w - 1) - x0;
              const u8 *p = src + 4 * ((size_t) y0 * w + x0), *q = src + 4 * ((size_t) MIN (y0 + 1, h - 1) * w + x0);

              X -= x0; Y -= y0;
              for (c = 0; c < 4; c++)
                dst[c] = byte ((p[c] * (1 - X) + p[4 * x1 + c] * X) * (1 - Y) + (q[c] * (1 - X) + q[4 * x1 + c] * X) * Y);
            }
        }
    }
}

/*  A finger in wet paint. The brush takes what it touches along  */
EXPORT (smudge) void
smudge (u8 *image, int w, int h, const float *points, int n, float radius, float amount)
{
  int    r = MAX (1, (int) ceilf (radius)), side = 2 * r + 1, i, x, y, c;
  float *wet = get_empty ((size_t) side * side * 3, sizeof (float)), step = MAX (1.0f, radius / 18.0f), left = 0.0f;
  int    fresh = 1;

  amount = powf (CLAMP (amount, 0.0f, 0.99f), step / MAX (radius / 3.0f, 1.0f));
  for (i = 0; i < n; i++)
    {
      float ax = points[2 * MAX (i - 1, 0)], ay = points[2 * MAX (i - 1, 0) + 1], bx = points[2 * i], by = points[2 * i + 1], l = hypotf (bx - ax, by - ay), t;

      for (t = left; t <= l; t += step)
        {
          int X = (int) rintf (ax + (l > 0 ? (bx - ax) * t / l : 0)), Y = (int) rintf (ay + (l > 0 ? (by - ay) * t / l : 0));

          for (y = -r; y <= r; y++)
            for (x = -r; x <= r; x++)
              {
                float  d = sqrtf ((float) (x * x + y * y)) / radius, m;
                float *k = wet + 3 * ((size_t) (y + r) * side + x + r);
                u8    *p = image + 4 * ((size_t) CLAMP (Y + y, 0, h - 1) * w + CLAMP (X + x, 0, w - 1));

                if (d >= 1.0f) continue;
                if (fresh) { for (c = 0; c < 3; c++) k[c] = p[c]; continue; }
                m = 1.0f - d * d;
                m = amount * m * m;
                for (c = 0; c < 3; c++) k[c] = p[c] + (k[c] - p[c]) * amount;
                if (X + x < 0 || Y + y < 0 || X + x >= w || Y + y >= h) continue;
                for (c = 0; c < 3; c++) p[c] = byte (p[c] + (k[c] - p[c]) * m);
              }
          fresh = 0;
        }
      left = l > 0 ? t - l : left;
    }
  free (wet);
}

/*  Takes a shadow off a wall, a floor or a face. The light of the place around it goes
 *  on over it. What is finer than the shadow, like wood or grass, stays as it is.
 */
EXPORT (unshade) void
unshade (u8 *image, int w, int h, const u8 *mask, int mx, int my, int mw, int mh, float amount, int rest)
{
  int    margin = MAX (mw, mh) / 4 + 8;
  int    ox = MAX (0, mx - margin), oy = MAX (0, my - margin), ow = MIN (w, mx + mw + margin) - ox, oh = MIN (h, my + mh + margin) - oy;
  int    f = MAX (1, MAX (ow, oh) / 640), W = (ow + f - 1) / f, H = (oh + f - 1) / f, x, y, c;
  size_t n = (size_t) W * H, i;
  float *plane = get_empty (n * 3, sizeof (float)), *a = get (n * 3 * sizeof (float)), *b = get (n * 3 * sizeof (float)), *tmp = get (n * sizeof (float));
  float *light = get_empty (n * 4, sizeof (float));
  u8    *hole = get_empty (n, 1);
  int   *count = get_empty (n, sizeof (int));
  float  table[256];

  for (x = 0; x < 256; x++) table[x] = logf ((x + 2.0f) / 257.0f);

  for (y = 0; y < oh; y++)
    for (x = 0; x < ow; x++)
      {
        const u8 *p = image + 4 * ((size_t) (y + oy) * w + x + ox);
        int       u = x + ox - mx, v = y + oy - my;

        i = (size_t) (y / f) * W + x / f;
        for (c = 0; c < 3; c++) plane[c * n + i] += table[p[c]];
        count[i]++;
        if (u >= 0 && v >= 0 && u < mw && v < mh && mask[(size_t) v * mw + u] > 40) hole[i] = 1;
      }
  for (i = 0; i < n; i++) for (c = 0; c < 3; c++) plane[c * n + i] /= count[i];

  for (c = 0; c < 3; c++)
    {
      gimp_portrait_smooth (plane + c * n, a + c * n, b + c * n, tmp, W, H, MAX (2, MAX (W, H) / 60), 0.08f);
      for (i = 0; i < n; i++) if (! hole[i]) light[4 * i + c] = a[c * n + i] * plane[c * n + i] + b[c * n + i];
    }

  /*  A dark coat beside the shadow does not tell how bright the wall is. Only what is as
   *  bright as most of the surroundings does.
   */
  {
    int bins[256] = { 0 }, all = 0, k;

    for (i = 0; i < n; i++) if (! hole[i]) { bins[(int) CLAMP ((light[4 * i + 1] + 5.0f) * 51.0f, 0.0f, 255.0f)]++; all++; }
    for (k = 255, x = 0; k > 0 && x < all * 3 / 10; k--) x += bins[k];
    for (i = 0; i < n; i++) if (! hole[i] && light[4 * i + 1] < k / 51.0f - 5.0f - 0.3f) hole[i] = 1;
  }

  if (memchr (hole, 0, n))
    {
      gimp_inpaint_membrane (light, hole, W, H);

      for (y = MAX (0, my); y < MIN (h, my + mh); y++)
        for (x = MAX (0, mx); x < MIN (w, mx + mw); x++)
          {
            float m = mask[(size_t) (y - my) * mw + x - mx] / 255.0f * amount, gx, gy;
            u8   *p = image + 4 * ((size_t) y * w + x);
            int   ix, iy, jx, jy;

            if (m <= 0.0f) continue;
            gx = CLAMP ((x - ox + 0.5f) / f - 0.5f, 0.0f, W - 1.0f); gy = CLAMP ((y - oy + 0.5f) / f - 0.5f, 0.0f, H - 1.0f);
            ix = (int) gx; iy = (int) gy; jx = MIN (ix + 1, W - 1); jy = MIN (iy + 1, H - 1); gx -= ix; gy -= iy;
#define AT(q, s, o) ((q[(size_t) (iy * W + ix) * s + o] * (1 - gx) + q[(size_t) (iy * W + jx) * s + o] * gx) * (1 - gy) + (q[(size_t) (jy * W + ix) * s + o] * (1 - gx) + q[(size_t) (jy * W + jx) * s + o] * gx) * gy)
            {
              float d[3], most = 0.0f;

              for (c = 0; c < 3; c++)
                {
                  float low = AT (a, 1, c * n) * table[p[c]] + AT (b, 1, c * n);

                  d[c] = CLAMP (AT (light, 4, c) - low, 0.0f, 1.9f); most = MAX (most, d[c]);
                }
              /*  a shadow is not that dark, a black sleeve is. What is left of one is hardly dark  */
              m *= 1.0f - (rest ? gimp_portrait_step (0.35f, 0.70f, most) : gimp_portrait_step (1.25f, 1.60f, most));
              for (c = 0; c < 3; c++) p[c] = byte ((p[c] + 2.0f) * expf (m * d[c]) - 2.0f);
            }
#undef AT
          }
    }
  free (plane); free (a); free (b); free (tmp); free (light); free (hole); free (count);
}
