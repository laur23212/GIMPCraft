/* engine.c — What the Android app calculates, as WebAssembly.
 *
 * exports: mem(), release(), lut(), points(), gauss(), lens_blur(), motion(),
 *          pixelize(), unsharp(), denoise(), shadows(), paint(), lines(),
 *          remap(), newsprint(), tilt(), glow(), background(), refine(),
 *          histogram()
 * used_by: android/web/worker.js
 * rules:   Pictures are RGBA, 8 bits, not premultiplied. Where nothing changes,
 *          every pixel has to stay exactly the same.
 *          Sizes are given in pixels by the caller, as parts of the size of the
 *          photo, so that the preview looks like the saved picture.
 *          The looks come from the desktop, don't copy them here.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */

#include "engine.h"

#include "../../app/operations/gimpphotolook.h"

#define LUT_SIZE 1024
#define N_LUTS   16
#define STRIDE   16  /*  floats of an operation: kind, amount, values  */

enum { OP_LUT = 1, OP_MATRIX, OP_HSL, OP_LOOK, OP_VIGNETTE, OP_NOISE, OP_THRESHOLD, OP_COLORIZE, OP_MIX };

static float luts[N_LUTS][3][LUT_SIZE + 1];

EXPORT (mem)     void  *mem     (int size)  { return get (size); }
EXPORT (release) void   release (void *p)   { free (p); }
EXPORT (lut)     float *lut     (int index) { return luts[index][0]; }

static inline float lum  (const u8 *p) { return 0.30f * p[0] + 0.59f * p[1] + 0.11f * p[2]; }

static void
rgb_to_hsl (const float *c, float *h, float *s, float *l)
{
  float max = MAX (c[0], MAX (c[1], c[2])), min = MIN (c[0], MIN (c[1], c[2])), d = max - min;

  *l = (max + min) / 2.0f;
  *h = *s = 0.0f;

  if (d < 1e-6f)
    return;

  *s = *l > 0.5f ? d / (2.0f - max - min) : d / (max + min);

  if (max == c[0])      *h = (c[1] - c[2]) / d + (c[1] < c[2] ? 6.0f : 0.0f);
  else if (max == c[1]) *h = (c[2] - c[0]) / d + 2.0f;
  else                  *h = (c[0] - c[1]) / d + 4.0f;
  *h /= 6.0f;
}

static float
hue_part (float p, float q, float t)
{
  t -= floorf (t);
  if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
  if (t < 0.5f)        return q;
  if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
  return p;
}

static void
hsl_to_rgb (float h, float s, float l, float *c)
{
  float q = l < 0.5f ? l * (1.0f + s) : l + s - l * s, p = 2.0f * l - q;

  c[0] = hue_part (p, q, h + 1.0f / 3.0f);
  c[1] = hue_part (p, q, h);
  c[2] = hue_part (p, q, h - 1.0f / 3.0f);
}

static void
point_row (float *row, int n, int y, int w, int h, const float *op)
{
  const float *v = op + 2;
  float        amount = op[1], before[3];
  int          i, c;

  if ((int) op[0] == OP_LOOK && amount >= 1.0f)
    {
      gimp_photo_look_apply ((GimpPhotoLook) (int) v[0], row, n, 0, y, w, h);
      return;
    }

  for (i = 0; i < n; i++, row += 4)
    {
      float r[4] = { row[0], row[1], row[2], 1.0f }, hue, s, l;

      memcpy (before, row, sizeof (before));

      switch ((int) op[0])
        {
        case OP_LUT:
          for (c = 0; c < 3; c++)
            {
              float p = unit (r[c]) * LUT_SIZE;
              int   k = MIN ((int) p, LUT_SIZE - 1);
              const float *t = luts[(int) v[0]][c];

              row[c] = t[k] + (t[k + 1] - t[k]) * (p - k);
            }
          break;

        case OP_MATRIX:
          for (c = 0; c < 3; c++)
            row[c] = v[c * 4] * r[0] + v[c * 4 + 1] * r[1] + v[c * 4 + 2] * r[2] + v[c * 4 + 3];
          break;

        case OP_MIX: /* every color for itself: how strong, which, how bright */
          {
            static const float at[9] = { 0, 30, 60, 120, 180, 225, 275, 320, 360 };
            float k = 0.0f, deg;

            rgb_to_hsl (r, &hue, &s, &l);
            deg = hue * 360.0f;
            for (c = 0; c < 8; c++)
              if (deg >= at[c] && deg <= at[c + 1])
                {
                  float t = (deg - at[c]) / (at[c + 1] - at[c]);

                  t = t * t * (3.0f - 2.0f * t);
                  k = v[1 + c] * (1.0f - t) + v[1 + (c + 1) % 8] * t;
                }
            /*  grays have no color, only a hue by chance  */
            k *= unit ((s * (1.0f - fabsf (2.0f * l - 1.0f)) - 0.02f) * 10.0f);
            if (v[0] < 0.5f)      s = unit (k > 0.0f ? s + (1.0f - s) * s * k * 1.6f : s * (1.0f + k));
            else if (v[0] < 1.5f) hue += k / 8.0f;
            else                  l = unit (l + k * 0.45f * l * (1.0f - l) * 2.0f);
            hsl_to_rgb (hue, s, l, row);
          }
          break;

        case OP_HSL:
          for (c = 0; c < 3; c++) r[c] = unit (r[c]);
          rgb_to_hsl (r, &hue, &s, &l);
          s = v[1] > 0.0f ? s + (1.0f - s) * s * v[1] : s * (1.0f + v[1]);
          l = v[2] > 0.0f ? l + (1.0f - l) * v[2] : l * (1.0f + v[2]);
          hsl_to_rgb (hue + v[0], unit (s), l, row);
          break;

        case OP_COLORIZE:
          l = unit (0.30f * r[0] + 0.59f * r[1] + 0.11f * r[2]);
          l = v[2] > 0.0f ? l + (1.0f - l) * v[2] : l * (1.0f + v[2]);
          hsl_to_rgb (v[0], v[1], l, row);
          break;

        case OP_LOOK:
          /*  one pixel at a time, only to mix it  */
          {
            float one[4] = { row[0], row[1], row[2], 1.0f };

            gimp_photo_look_apply ((GimpPhotoLook) (int) v[0], one, 1, i, y, w, h);
            memcpy (row, one, sizeof (before));
          }
          break;

        case OP_VIGNETTE:
          /*  dark, size, softness, roundness  */
          {
            float dx = (2.0f * (i + 0.5f) - w) / (w + (MIN (w, h) - w) * v[3]);
            float dy = (2.0f * (y + 0.5f) - h) / (h + (MIN (w, h) - h) * v[3]);
            float d  = unit ((sqrtf ((dx * dx + dy * dy) / 2.0f) - v[1]) / MAX (v[2], 0.01f));

            d = 1.0f - v[0] * d * d * (3.0f - 2.0f * d);
            for (c = 0; c < 3; c++) row[c] *= d;
          }
          break;

        case OP_NOISE:
          for (c = 0; c < 3; c++)
            row[c] += v[0] * gimp_photo_look_noise (i + (v[1] > 0.0f ? c * 7919 : 0), y);
          break;

        case OP_THRESHOLD:
          l = 0.30f * r[0] + 0.59f * r[1] + 0.11f * r[2];
          row[0] = row[1] = row[2] = l >= v[0] && l <= v[1] ? 1.0f : 0.0f;
          break;
        }

      if (amount < 1.0f)
        for (c = 0; c < 3; c++)
          row[c] = before[c] + (row[c] - before[c]) * amount;
    }
}

/*  All that changes a pixel without looking at the others, without rounding in between  */
EXPORT (points) void
points (u8 *image, int w, int h, const float *ops, int n_ops)
{
  float *row = get (sizeof (float) * 4 * w);
  int    x, y, i;

  for (y = 0; y < h; y++, image += 4 * w)
    {
      for (x = 0; x < 4 * w; x++)
        row[x] = image[x] / 255.0f;

      for (i = 0; i < n_ops; i++)
        point_row (row, w, y, w, h, ops + i * STRIDE);

      for (x = 0; x < 4 * w; x++)
        if ((x & 3) != 3)
          image[x] = byte (row[x] * 255.0f);
    }

  free (row);
}

/*  A gaussian blur of floats, with the weight in the fourth one  */
static void
blur_floats (float *p, int w, int h, float sigma)
{
  int    r = MAX (1, (int) ceilf (sigma * 2.8f)), i, x, y, c;
  float *k = get (sizeof (float) * (r + 1)), sum = 0.0f;
  float *line = get (sizeof (float) * 4 * (MAX (w, h) + 2 * r));
  float *ring;

  for (i = 0; i <= r; i++)
    {
      k[i] = expf (- i * i / (2.0f * sigma * sigma));
      sum += i ? 2.0f * k[i] : k[i];
    }
  for (i = 0; i <= r; i++) k[i] /= sum;

  for (y = 0; y < h; y++)
    {
      float *row = p + (size_t) 4 * w * y;

      for (x = -r; x < w + r; x++)
        memcpy (line + 4 * (x + r), row + 4 * CLAMP (x, 0, w - 1), 4 * sizeof (float));

      for (x = 0; x < w; x++)
        {
          const float *m = line + 4 * (x + r);
          float        s[4];

          for (c = 0; c < 4; c++) s[c] = m[c] * k[0];
          for (i = 1; i <= r; i++)
            for (c = 0; c < 4; c++) s[c] += (m[c - 4 * i] + m[c + 4 * i]) * k[i];
          memcpy (row + 4 * x, s, sizeof (s));
        }
    }

  /*  the rows above are needed as they were, the ones below still are  */
  ring = get (sizeof (float) * 4 * w * (r + 1));

  for (y = 0; y < h; y++)
    {
      float *row = p + (size_t) 4 * w * y;
      float *now = ring + (size_t) 4 * w * (y % (r + 1));

      memcpy (now, row, sizeof (float) * 4 * w);
      for (x = 0; x < 4 * w; x++) row[x] = now[x] * k[0];
      for (i = 1; i <= r; i++)
        {
          const float *a = ring + (size_t) 4 * w * (MAX (y - i, 0) % (r + 1));
          const float *b = y == h - 1 ? now : p + (size_t) 4 * w * MIN (y + i, h - 1);

          for (x = 0; x < 4 * w; x++) row[x] += (a[x] + b[x]) * k[i];
        }
    }

  free (ring); free (line); free (k);
}

/*  A smaller and blurred copy: large blurs don't need every pixel  */
static float *
small_blur (const u8 *src, const u8 *weight, int w, int h, float sigma, int *sw, int *sh, int *step)
{
  int    f = MAX (1, (int) (sigma / 2.5f)), x, y, c;
  int    W = (w + f - 1) / f, H = (h + f - 1) / f;
  float *p = get_empty ((size_t) W * H * 4, sizeof (float));

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, src += 4)
      {
        float *d = p + 4 * ((size_t) (y / f) * W + x / f);
        float  k = weight ? *weight++ / 255.0f + 1e-4f : 1.0f;

        for (c = 0; c < 3; c++) d[c] += src[c] * k;
        d[3] += k;
      }

  if (! weight)
    for (y = 0; y < W * H; y++)
      {
        for (c = 0; c < 3; c++) p[4 * y + c] /= p[4 * y + 3];
        p[4 * y + 3] = 1.0f;
      }

  blur_floats (p, W, H, sigma / f);
  *sw = W; *sh = H; *step = f;
  return p;
}

static inline void
sample_small (const float *p, int W, int H, int f, float x, float y, float *out)
{
  float fx = CLAMP ((x + 0.5f) / f - 0.5f, 0.0f, W - 1.0f), fy = CLAMP ((y + 0.5f) / f - 0.5f, 0.0f, H - 1.0f);
  int   ix = MIN ((int) fx, MAX (W - 2, 0)), iy = MIN ((int) fy, MAX (H - 2, 0)), c;
  int   dx = W > 1 ? 4 : 0, dy = H > 1 ? 4 * W : 0;
  const float *a = p + 4 * ((size_t) iy * W + ix);
  float k;

  fx -= ix; fy -= iy;
  for (c = 0; c < 4; c++)
    out[c] = (a[c] * (1 - fx) + a[c + dx] * fx) * (1 - fy) + (a[c + dy] * (1 - fx) + a[c + dy + dx] * fx) * fy;
  k = out[3] > 1e-6f ? 1.0f / out[3] : 0.0f;
  for (c = 0; c < 3; c++) out[c] *= k;
}

EXPORT (gauss) void
gauss (u8 *image, int w, int h, float sigma, float amount)
{
  int    W, H, f, x, y, c;
  float *p, s[4];

  if (sigma < 0.2f) return;
  p = small_blur (image, NULL, w, h, sigma, &W, &H, &f);
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, image += 4)
      {
        sample_small (p, W, H, f, x, y, s);
        for (c = 0; c < 3; c++) image[c] = byte (image[c] + (s[c] - image[c]) * amount);
      }
  free (p);
}

/*  kind 0: the subject stays, the background is blurred. 1: it becomes gray.
 *  2: a color. 3: the picture in "other". 4: transparent  */
EXPORT (background) void
background (u8 *image, const u8 *mask, const u8 *other, int w, int h, int kind, float amount, int color)
{
  int    W = 0, H = 0, f = 1, x, y, c;
  float *p = NULL, s[4];

  if (kind == 0)
    {
      size_t n = (size_t) w * h, i;
      u8    *away = get (n);

      if (amount < 0.2f) { free (away); return; }
      for (i = 0; i < n; i++) away[i] = 255 - mask[i];
      p = small_blur (image, away, w, h, amount, &W, &H, &f);
      free (away);
    }

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, image += 4, mask++)
      {
        float k = *mask / 255.0f;

        if (kind == 4)      { image[3] = image[3] * *mask / 255; continue; }
        if (kind == 0)      sample_small (p, W, H, f, x, y, s);
        else if (kind == 1) { float l = lum (image); for (c = 0; c < 3; c++) s[c] = image[c] + (l - image[c]) * amount; }
        else if (kind == 2) for (c = 0; c < 3; c++) s[c] = (color >> (16 - 8 * c)) & 255;
        else                { for (c = 0; c < 3; c++) s[c] = other[c]; other += 4; }

        if (*mask < 255)
          for (c = 0; c < 3; c++) image[c] = byte (s[c] + (image[c] - s[c]) * k);
      }
  free (p);
}

/*  The mask is small. Its edge is moved to the edge that is in the photo, with
 *  a guided filter (He, Sun and Tang) whose last step has the size of the photo.  */
EXPORT (refine) void
refine (const u8 *small, int sw, int sh, const u8 *image, u8 *out, int w, int h, float radius, float grow, float soft)
{
  size_t n = (size_t) sw * sh, i;
  float *a = get (n * 4 * sizeof (float)), *b = get (n * 4 * sizeof (float)), s[4];
  float  fx = (float) w / sw, fy = (float) h / sh;
  int    x, y;

  for (y = 0; y < sh; y++)
    for (x = 0; x < sw; x++)
      {
        const u8 *p = image + 4 * ((size_t) MIN ((int) ((y + 0.5f) * fy), h - 1) * w + MIN ((int) ((x + 0.5f) * fx), w - 1));
        float     g = lum (p) / 255.0f, m = small[(size_t) y * sw + x] / 255.0f;
        float    *d = a + 4 * ((size_t) y * sw + x);

        d[0] = g; d[1] = m; d[2] = g * m; d[3] = g * g;
      }

  blur_floats (a, sw, sh, radius);
  for (i = 0; i < n; i++)
    {
      float *d = a + 4 * i, *e = b + 4 * i;

      e[0] = (d[2] - d[0] * d[1]) / (d[3] - d[0] * d[0] + 0.0008f);
      e[1] = d[1] - e[0] * d[0];
      e[2] = d[1];
      e[3] = 1.0f;
    }
  blur_floats (b, sw, sh, radius);

  soft = MAX (soft, 0.02f);
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, image += 4, out++)
      {
        float sx = (x + 0.5f) / fx - 0.5f, sy = (y + 0.5f) / fy - 0.5f, m;

        sample_small (b, sw, sh, 1, sx, sy, s);
        /*  far from the edge only the mask counts  */
        m = s[2] <= 0.004f ? 0.0f : s[2] >= 0.996f ? 1.0f : s[0] * lum (image) / 255.0f + s[1];
        m = (m - 0.5f + grow) / (2.0f * soft) + 0.5f;
        *out = byte (unit (m) * 255.0f);
      }
  free (a); free (b);
}

EXPORT (unsharp) void
unsharp (u8 *image, int w, int h, float sigma, float amount, float threshold)
{
  int    W, H, f, x, y, c;
  float *p = small_blur (image, NULL, w, h, MAX (sigma, 0.4f), &W, &H, &f), s[4];

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, image += 4)
      {
        sample_small (p, W, H, f, x, y, s);
        for (c = 0; c < 3; c++)
          if (fabsf (image[c] - s[c]) >= threshold)
            image[c] = byte (image[c] + (image[c] - s[c]) * amount);
      }
  free (p);
}

/*  kind 0: light areas shine. 1: pencil on paper. 2: only the details  */
EXPORT (glow) void
glow (u8 *image, int w, int h, float sigma, float amount, int kind)
{
  int    W, H, f, x, y, c;
  float *p = small_blur (image, NULL, w, h, sigma, &W, &H, &f), s[4];

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, image += 4)
      {
        sample_small (p, W, H, f, x, y, s);
        if (kind == 0)
          for (c = 0; c < 3; c++)
            image[c] = byte (image[c] + (255.0f - (255.0f - image[c]) * (255.0f - s[c]) / 255.0f - image[c]) * amount);
        else if (kind == 1)
          {
            float l = lum (image), m = 0.30f * s[0] + 0.59f * s[1] + 0.11f * s[2];
            float d = MIN (255.0f, l * 255.0f / MAX (m, 1.0f));

            d = 255.0f * powf (d / 255.0f, 1.0f + 5.0f * amount);
            image[0] = image[1] = image[2] = byte (d);
          }
        else
          for (c = 0; c < 3; c++) image[c] = byte (128.0f + (image[c] - s[c]) * (1.0f + 4.0f * amount));
      }
  free (p);
}

/*  Dark areas become lighter and light ones darker, what is next to each other stays different  */
EXPORT (shadows) void
shadows (u8 *image, int w, int h, float sigma, float dark, float light)
{
  int    W, H, f, x, y, c;
  float *p = small_blur (image, NULL, w, h, sigma, &W, &H, &f), s[4];

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, image += 4)
      {
        float l = lum (image) / 255.0f, m, gain, wide;

        sample_small (p, W, H, f, x, y, s);
        wide = (0.30f * s[0] + 0.59f * s[1] + 0.11f * s[2]) / 255.0f;
        /*  where the pixel is not like its surroundings, it counts itself: no halos  */
        m    = wide + (l - wide) * unit (fabsf (l - wide) * 3.0f);
        gain = 1.0f + dark * 1.7f * powf (1.0f - unit (m), 3.0f) + light * 0.55f * unit (m) * unit (m);
        for (c = 0; c < 3; c++)
          {
            float v = image[c] / 255.0f * gain;

            if (gain > 1.0f && v > 0.8f) v = 0.8f + 0.2f * (1.0f - expf (- (v - 0.8f) / 0.2f));
            if (gain > 1.0f) v = MAX (v, image[c] / 255.0f);
            image[c] = byte (v * 255.0f);
          }
      }
  free (p);
}

EXPORT (denoise) void
denoise (const u8 *src, u8 *dst, int w, int h, int r, float strength)
{
  float range[256];
  int   x, y, i, j, c;

  for (i = 0; i < 256; i++) range[i] = expf (- i * i / (2.0f * strength * strength));

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, dst += 4)
      {
        const u8 *m = src + 4 * ((size_t) y * w + x);
        float     s[3] = { 0, 0, 0 }, sum = 0;

        for (j = MAX (-r, -y); j <= MIN (r, h - 1 - y); j++)
          for (i = MAX (-r, -x); i <= MIN (r, w - 1 - x); i++)
            {
              const u8 *p = m + 4 * ((ptrdiff_t) j * w + i);
              float     k = range[(abs (p[0] - m[0]) + 2 * abs (p[1] - m[1]) + abs (p[2] - m[2])) >> 2];

              for (c = 0; c < 3; c++) s[c] += p[c] * k;
              sum += k;
            }
        for (c = 0; c < 3; c++) dst[c] = byte (s[c] / sum);
        dst[3] = m[3];
      }
}

/*  A round spot instead of every pixel, bright ones shine through  */
EXPORT (lens_blur) void
lens_blur (const u8 *src, u8 *dst, int w, int h, int r, float shine)
{
  double *sum = get (sizeof (double) * 4 * (w + 1));
  float  *out = get_empty ((size_t) w * h * 4, sizeof (float)), gamma[256];
  int     x, y, j, c;

  for (x = 0; x < 256; x++) gamma[x] = powf (x / 255.0f, 1.0f + 3.0f * shine);

  for (y = 0; y < h; y++)
    {
      const u8 *p = src + (size_t) 4 * w * y;

      memset (sum, 0, sizeof (double) * 4);
      for (x = 0; x < w; x++)
        for (c = 0; c < 3; c++) sum[4 * (x + 1) + c] = sum[4 * x + c] + gamma[p[4 * x + c]];

      for (j = MAX (-r, -y); j <= MIN (r, h - 1 - y); j++)
        {
          int    half = (int) sqrtf (r * r + r * 0.8f - j * j);
          float *o = out + (size_t) 4 * w * (y + j);

          for (x = 0; x < w; x++, o += 4)
            {
              int a = MAX (0, x - half), b = MIN (w, x + half + 1);

              for (c = 0; c < 3; c++) o[c] += (float) (sum[4 * b + c] - sum[4 * a + c]);
              o[3] += b - a;
            }
        }
    }
  for (x = 0; x < w * h; x++)
    {
      for (c = 0; c < 3; c++)
        dst[4 * x + c] = byte (255.0f * powf (out[4 * x + c] / out[4 * x + 3], 1.0f / (1.0f + 3.0f * shine)));
      dst[4 * x + 3] = src[4 * x + 3];
    }
  free (out); free (sum);
}

static inline void
sample (const u8 *src, int w, int h, float x, float y, float *out)
{
  int   ix, iy, c, dx, dy;
  const u8 *p;

  x = CLAMP (x, 0.0f, w - 1.0f); y = CLAMP (y, 0.0f, h - 1.0f);
  ix = (int) x; iy = (int) y; x -= ix; y -= iy;
  dx = ix < w - 1 ? 4 : 0; dy = iy < h - 1 ? 4 * w : 0;
  p  = src + 4 * ((size_t) iy * w + ix);
  for (c = 0; c < 4; c++)
    out[c] = (p[c] * (1 - x) + p[c + dx] * x) * (1 - y) + (p[c + dy] * (1 - x) + p[c + dy + dx] * x) * y;
}

/*  kind 0: straight, 1: around the middle, 2: toward the middle  */
EXPORT (motion) void
motion (const u8 *src, u8 *dst, int w, int h, float length, float angle, int kind)
{
  float cx = w / 2.0f, cy = h / 2.0f, far = hypotf (cx, cy), s[4];
  float reach = kind == 0 ? length : length / far;
  int   x, y, i, c, n = CLAMP ((int) (length / 2.0f), 2, 64);

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, dst += 4)
      {
        float sum[4] = { 0, 0, 0, 0 };

        /*  near the middle the way is short  */
        if (kind) n = CLAMP ((int) (hypotf (x - cx, y - cy) * fabsf (reach) / 2.0f), 2, 64);
        for (i = 0; i < n; i++)
          {
            float t = reach * (i / (n - 1.0f) - 0.5f), dx = x - cx, dy = y - cy;

            if (kind == 0)      sample (src, w, h, x + cosf (angle) * t, y + sinf (angle) * t, s);
            else if (kind == 1) sample (src, w, h, cx + dx * cosf (t) - dy * sinf (t), cy + dx * sinf (t) + dy * cosf (t), s);
            else                sample (src, w, h, cx + dx * (1 + t), cy + dy * (1 + t), s);
            for (c = 0; c < 4; c++) sum[c] += s[c];
          }
        for (c = 0; c < 4; c++) dst[c] = byte (sum[c] / n);
      }
}

EXPORT (pixelize) void
pixelize (u8 *image, int w, int h, int bw, int bh)
{
  int bx, by, x, y, c;

  for (by = 0; by < h; by += bh)
    for (bx = 0; bx < w; bx += bw)
      {
        int      x1 = MIN (bx + bw, w), y1 = MIN (by + bh, h);
        uint32_t s[4] = { 0, 0, 0, 0 }, n = (x1 - bx) * (y1 - by);

        for (y = by; y < y1; y++)
          for (x = bx; x < x1; x++)
            for (c = 0; c < 4; c++) s[c] += image[4 * ((size_t) y * w + x) + c];
        for (y = by; y < y1; y++)
          for (x = bx; x < x1; x++)
            for (c = 0; c < 4; c++) image[4 * ((size_t) y * w + x) + c] = (s[c] + n / 2) / n;
      }
}

/*  Oil painting: every pixel gets the calmest of the four areas around it (Kuwahara)  */
EXPORT (paint) void
paint (const u8 *src, u8 *dst, int w, int h, int r)
{
  int       rows = 2 * r + 2, W = w + 1, x, y, c, k;
  double   *sat = get (sizeof (double) * 5 * W * rows), *acc = get_empty (5 * (size_t) W, sizeof (double));
  int       done = -1;

#define SAT(yy) (sat + (size_t) 5 * W * ((yy) % rows))
  /*  SAT (y) is the sum of all rows above y  */
  memset (SAT (0), 0, sizeof (double) * 5 * W);
  for (y = 0; y < h; y++)
    {
      int last = MIN (h - 1, y + r);

      while (done < last)
        {
          double run[5] = { 0, 0, 0, 0, 0 }, *to = SAT (done + 2);
          const u8 *p = src + (size_t) 4 * w * (++done);

          for (x = 0; x < w; x++, p += 4)
            {
              float l = lum (p);

              run[0] += p[0]; run[1] += p[1]; run[2] += p[2]; run[3] += l; run[4] += l * l;
              for (c = 0; c < 5; c++) acc[5 * (x + 1) + c] += run[c];
            }
          memcpy (to, acc, sizeof (double) * 5 * W);
        }

      for (x = 0; x < w; x++, dst += 4)
        {
          double best = 1e30;

          for (k = 0; k < 4; k++)
            {
              int     x0 = k & 1 ? x : MAX (0, x - r), x1 = (k & 1 ? MIN (w - 1, x + r) : x) + 1;
              int     y0 = k & 2 ? y : MAX (0, y - r), y1 = (k & 2 ? last : y) + 1;
              double *a = SAT (y0), *b = SAT (y1), s[5], n = (double) (x1 - x0) * (y1 - y0), var;

              for (c = 0; c < 5; c++) s[c] = (b[5 * x1 + c] - b[5 * x0 + c] - a[5 * x1 + c] + a[5 * x0 + c]) / n;
              var = s[4] - s[3] * s[3];
              if (var < best)
                {
                  best = var;
                  for (c = 0; c < 3; c++) dst[c] = byte (s[c]);
                }
            }
          dst[3] = src[4 * ((size_t) y * w + x) + 3];
        }
    }
#undef SAT
  free (sat); free (acc);
}

/*  kind 0: the edges, 1: neon, 2: emboss, 3: black lines on the photo  */
EXPORT (lines) void
lines (const u8 *src, u8 *dst, int w, int h, int step, float amount, float angle, int kind)
{
  int x, y, c;

#define AT(i, j) (src + 4 * ((size_t) CLAMP (y + (j), 0, h - 1) * w + CLAMP (x + (i), 0, w - 1)))
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, dst += 4)
      {
        const u8 *m = AT (0, 0);
        float     most = 0.0f, gx = 0.0f, gy = 0.0f, v[3];

        for (c = 0; c < 3; c++)
          {
            gx = (AT (step, -step)[c] + 2 * AT (step, 0)[c] + AT (step, step)[c] - AT (-step, -step)[c] - 2 * AT (-step, 0)[c] - AT (-step, step)[c]) / 4.0f;
            gy = (AT (-step, step)[c] + 2 * AT (0, step)[c] + AT (step, step)[c] - AT (-step, -step)[c] - 2 * AT (0, -step)[c] - AT (step, -step)[c]) / 4.0f;
            v[c] = sqrtf (gx * gx + gy * gy);
            most = MAX (most, v[c]);
          }
        for (c = 0; c < 3; c++)
          {
            if (kind == 0)      dst[c] = byte (v[c] * (0.5f + 3.0f * amount));
            else if (kind == 1) dst[c] = byte (powf (unit (v[c] * (0.5f + 4.0f * amount) / 255.0f), 0.7f) * 255.0f);
            else if (kind == 2) dst[c] = byte (128.0f + (cosf (angle) * gx + sinf (angle) * gy) * (0.5f + 2.0f * amount));
            else                dst[c] = byte (m[c] * (1.0f - unit ((most - 34.0f) / 60.0f) * amount));
          }
        dst[3] = m[3];
      }
#undef AT
}

EXPORT (tilt) void
tilt (u8 *image, int w, int h, float sigma, float middle, float height)
{
  int    W, H, f, x, y, c;
  float *p, s[4];

  if (sigma < 0.3f) return;
  p = small_blur (image, NULL, w, h, sigma, &W, &H, &f);
  for (y = 0; y < h; y++)
    {
      float k = unit ((fabsf ((y + 0.5f) / h - middle) - height / 2.0f) / 0.22f);

      k = k * k * (3.0f - 2.0f * k);
      if (k <= 0.0f) { image += 4 * w; continue; }
      for (x = 0; x < w; x++, image += 4)
        {
          sample_small (p, W, H, f, x, y, s);
          for (c = 0; c < 3; c++) image[c] = byte (image[c] + (s[c] - image[c]) * k);
        }
    }
  free (p);
}

EXPORT (newsprint) void
newsprint (u8 *image, int w, int h, float cell, int color)
{
  static const float angles[3] = { 0.26f, 1.31f, 0.0f };
  int x, y, c;

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, image += 4)
      {
        float l = lum (image);

        for (c = 0; c < 3; c++)
          {
            float a = color ? angles[c] : 0.785f, v = (color ? image[c] : l) / 255.0f;
            float u = (x * cosf (a) + y * sinf (a)) / cell, t = (y * cosf (a) - x * sinf (a)) / cell;
            float d = (cosf (u * 6.2832f) + cosf (t * 6.2832f)) / 4.0f + 0.5f;

            image[c] = byte (unit ((v - d) * cell * 0.55f + 0.5f) * 255.0f);
          }
      }
}

/*  Where every pixel comes from  */
EXPORT (remap) void
remap (const u8 *src, u8 *dst, int w, int h, int kind, float a, float b, float c0)
{
  float cx = (w - 1) / 2.0f, cy = (h - 1) / 2.0f, r = MIN (w, h) / 2.0f, big = MAX (w, h), s[4];
  int   x, y, c;

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++, dst += 4)
      {
        float dx = x - cx, dy = y - cy, u = x, v = y, d, t, k;

        switch (kind)
          {
          case 0: /* whirl and pinch */
            d = hypotf (dx * (w > h ? (float) h / w : 1), dy * (h > w ? (float) w / h : 1)) / (r * c0);
            if (d < 1.0f)
              {
                k = d > 0.0f ? powf (sinf (1.5708f * d), - b) : 1.0f;
                t = a * (1.0f - d) * (1.0f - d);
                u = cx + (dx * cosf (t) - dy * sinf (t)) * k; v = cy + (dx * sinf (t) + dy * cosf (t)) * k;
              }
            break;
          case 1: /* ripple */
            u = x + a * big * sinf (6.2832f * y / (b * big)); v = y + c0 * a * big * sinf (6.2832f * x / (b * big));
            break;
          case 2: /* waves from the middle */
            d = hypotf (dx, dy); k = d > 0.0f ? a * big * sinf (6.2832f * d / (b * big)) / d : 0.0f;
            u = x + dx * k; v = y + dy * k;
            break;
          case 3: /* sphere */
            d = hypotf (dx, dy) / r;
            if (d < 1.0f && d > 0.0f) { k = 1.0f + a * (asinf (d) / 1.5708f / d - 1.0f); u = cx + dx * k; v = cy + dy * k; }
            break;
          case 4: /* lens */
            d = (dx * dx + dy * dy) / (cx * cx + cy * cy); k = 1.0f + a * d - MAX (a, 0.0f) * b;
            u = cx + dx * k; v = cy + dy * k;
            break;
          case 5: /* kaleidoscope */
            d = hypotf (dx, dy); t = atan2f (dy, dx) - b; k = 6.2832f / a; t -= floorf (t / k) * k; t = fabsf (t - k / 2.0f) + b;
            u = cx + d * cosf (t); v = cy + d * sinf (t);
            u = fabsf (u); v = fabsf (v); if (u > w - 1) u = 2 * (w - 1) - u; if (v > h - 1) v = 2 * (h - 1) - v;
            break;
          case 6: /* little planet */
            d = hypotf (dx, dy) / (r * a); t = atan2f (dx, - dy) / 6.2832f + 0.5f + b; t -= floorf (t);
            u = t * (w - 1); v = (1.0f - unit (powf (d, 0.7f) * 0.75f)) * (h - 1);
            break;
          case 7: /* glass tiles */
            t = a * big; u = x + (x - (floorf (x / t) + 0.5f) * t) * b; v = y + (y - (floorf (y / t) + 0.5f) * t) * b;
            break;
          case 8: /* mirror */
            if (a < 0.5f ? x > cx : x < cx) u = w - 1 - x;
            break;
          case 10: /* leaning walls: a up and down, b to the sides. Always fills the picture */
            t = dx / cx; d = dy / cy; k = (1.0f - fabsf (a) - fabsf (b)) / (1.0f + a * d + b * t);
            u = cx + dx * k; v = cy + dy * k;
            break;
          case 9: /* polar coordinates */
            u = (atan2f (dx, - dy) / 6.2832f + 0.5f) * (w - 1); v = unit (hypotf (dx / cx, dy / cy) * a) * (h - 1);
            break;
          }
        sample (src, w, h, u, v, s);
        for (c = 0; c < 4; c++) dst[c] = byte (s[c]);
      }
}

/*  256 numbers for red, green, blue and brightness  */
EXPORT (histogram) void
histogram (const u8 *image, int w, int h, uint32_t *bins)
{
  size_t n = (size_t) w * h;

  memset (bins, 0, sizeof (uint32_t) * 1024);
  for (; n--; image += 4)
    {
      bins[image[0]]++; bins[256 + image[1]]++; bins[512 + image[2]]++; bins[768 + (int) lum (image)]++;
    }
}
