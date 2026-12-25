/* people.c — Portraits and funny faces, with the code of the desktop.
 *
 * exports: part_mask(), portrait(), neck(), look_of(), take_look(), face_fx(), fx_box(),
 *          eyes_open(), move_mask()
 * used_by: web/worker.js
 * related: app/core/gimpfaceeffects.c, app/operations/gimpportrait.h and the masks in
 *          app/core/gimpimage-faces.c: they are included, not copied
 * rules:   A face is a GimpFace: 468 points and two irises, in pixels of the picture.
 *          Only the part of a photo that changes may be converted to floats, a
 *          phone has not enough memory for all of it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android faces | created
 */
#include "engine.h"
#include <cairo.h>

#include "../../app/core/gimpfaceeffects.c"
#include "../../app/operations/gimpportrait.h"
#include "../../app/core/gimpmaskarea.h"
/*  the rings of points and draw_part(), taken out of gimpimage-faces.c by build.sh  */
#include "face-parts.h"

static void
soften (float *pixels, int w, int h, double sigma)
{
  int    radius = (int) rint (sigma), i;
  float *tmp, *result;

  if (radius < 1)
    return;

  tmp    = g_new (float, (size_t) w * h);
  result = g_new (float, (size_t) w * h);
  for (i = 0; i < 3; i++)
    {
      gimp_portrait_mean (pixels, result, tmp, w, h, radius);
      memcpy (pixels, result, sizeof (float) * w * h);
    }
  free (tmp); free (result);
}

/*  Where a job works in a face, softly. Returns 0 if there is nothing, like teeth
 *  behind closed lips.
 */
EXPORT (part_mask) int
part_mask (const GimpFace *face, int job, u8 *out, int x, int y, int w, int h)
{
  size_t           n = (size_t) w * h, i;
  GimpFaceFrame    frame;
  cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, w, h);
  cairo_t         *cr      = cairo_create (surface);
  double           softness;
  float           *pixels, *oval;

  gimp_face_get_frame (face, &frame);
  cairo_translate (cr, -x, -y);
  softness = draw_part (cr, face, &frame, job);
  cairo_destroy (cr);

  if (softness < 0.0)
    {
      cairo_surface_destroy (surface);
      memset (out, 0, n);
      return 0;
    }

  pixels = g_new (float, n);
  for (i = 0; i < n; i++) pixels[i] = (surface->data[i] >> 24) / 255.0f;
  soften (pixels, w, h, softness * frame.size);

  if (job != GIMP_PORTRAIT_LIPS && job != GIMP_PORTRAIT_TEETH)
    {
      memset (surface->data, 0, n * 4);
      cr = cairo_create (surface);
      cairo_translate (cr, -x, -y);
      cairo_set_source_rgba (cr, 1, 1, 1, 1);
      add_ring (cr, face, mesh_oval, G_N_ELEMENTS (mesh_oval), 0.93);
      cairo_fill (cr);
      cairo_destroy (cr);
      oval = g_new (float, n);
      for (i = 0; i < n; i++) oval[i] = (surface->data[i] >> 24) / 255.0f;
      soften (oval, w, h, 0.05 * frame.size);
      for (i = 0; i < n; i++) pixels[i] *= oval[i];
      free (oval);
    }

  for (i = 0; i < n; i++) out[i] = byte (pixels[i] * 255.0f);
  free (pixels);
  cairo_surface_destroy (surface);
  return 1;
}


/*  Moves, resizes and softens a mask, which has space for that around it. The values
 *  are those of a GimpMaskArea
 */
EXPORT (move_mask) void
move_mask (u8 *mask, int w, int h, float x, float y, float size, float soft, float unit)
{
  GimpMaskArea area = { x, y, size, soft };
  size_t       n = (size_t) w * h, i;
  float       *src = get (n * sizeof (float)), *dest = get (n * sizeof (float));

  for (i = 0; i < n; i++) src[i] = mask[i] / 255.0f;
  gimp_mask_area_apply (src, dest, w, h, &area, unit);
  for (i = 0; i < n; i++) mask[i] = byte (dest[i] * 255.0f);
  free (src); free (dest);
}
EXPORT (mask_reach) int
mask_reach (float x, float y, float size, float soft, float unit, int large)
{
  GimpMaskArea area = { x, y, size, soft };

  return gimp_mask_area_get_reach (&area, unit, large);
}


/*  CIE Lab with the white of D50, like babl  */

static float linear[256];

static inline float lab_f (float t) { return t > 0.008856452f ? cbrtf (t) : 7.787037f * t + 0.13793103f; }
static inline float lab_i (float t) { return t > 0.20689656f ? t * t * t : (t - 0.13793103f) / 7.787037f; }

static void
to_lab (const u8 *p, float *lab)
{
  float r, g, b, x, y, z;
  int   i;

  if (linear[255] == 0.0f)
    for (i = 0; i < 256; i++)
      linear[i] = i <= 10 ? i / 255.0f / 12.92f : powf ((i / 255.0f + 0.055f) / 1.055f, 2.4f);

  r = linear[p[0]]; g = linear[p[1]]; b = linear[p[2]];
  x = lab_f ((0.43606567f * r + 0.38514709f * g + 0.14307613f * b) / 0.96420288f);
  y = lab_f (0.22248840f * r + 0.71687317f * g + 0.06060791f * b);
  z = lab_f ((0.01391602f * r + 0.09707642f * g + 0.71409607f * b) / 0.82490540f);
  lab[0] = 116.0f * y - 16.0f;
  lab[1] = 500.0f * (x - y);
  lab[2] = 200.0f * (y - z);
}

static inline float to_gamma (float v) { return v <= 0.0031308f ? 12.92f * v : 1.055f * powf (v, 1.0f / 2.4f) - 0.055f; }

static void
from_lab (float L, float a, float b, float *rgb)
{
  float fy = (L + 16.0f) / 116.0f, x = lab_i (fy + a / 500.0f) * 0.96420288f, y = lab_i (fy), z = lab_i (fy - b / 200.0f) * 0.82490540f;

  rgb[0] = to_gamma (MAX (0.0f,  3.13385637f * x - 1.61686710f * y - 0.49061460f * z));
  rgb[1] = to_gamma (MAX (0.0f, -0.97876846f * x + 1.91614150f * y + 0.03345411f * z));
  rgb[2] = to_gamma (MAX (0.0f,  0.07194530f * x - 0.22899140f * y + 1.40524267f * z));
}

/*  One job, where @mask is, which starts at mx, my. The color is sRGB, or -1  */
EXPORT (portrait) void
portrait (u8 *image, int w, int h, const u8 *mask, int mx, int my, int mw, int mh,
          int job, int radius, float amount, int rgb)
{
  int   scale, margin, tile, tx, ty;
  float color[3] = { 0.0f, 0.0f, 0.0f };

  radius = MAX (radius, 1);
  scale  = gimp_portrait_get_scale (radius);
  margin = gimp_portrait_get_margin (job, radius);
  tile   = MAX (1024, 2 * margin) / scale * scale;

  if (rgb >= 0)
    {
      u8 c[3] = { rgb >> 16, rgb >> 8, rgb };

      to_lab (c, color);
    }

  /*  the pieces around are needed as they were  */
  u8 *before = NULL;
  int kx = MAX (0, mx - margin - scale), ky = MAX (0, my - margin - scale), kw = MIN (w, mx + mw + margin) - kx, kh = MIN (h, my + mh + margin) - ky;

  if (mw > tile || mh > tile)
    {
      before = get ((size_t) kw * kh * 4);
      for (ty = 0; ty < kh; ty++) memcpy (before + (size_t) ty * kw * 4, image + 4 * ((size_t) (ty + ky) * w + kx), (size_t) kw * 4);
    }

  for (ty = my; ty < my + mh; ty += tile)
    for (tx = mx; tx < mx + mw; tx += tile)
      {
        int    x2 = MIN (tx + tile, mx + mw), y2 = MIN (ty + tile, my + mh), x, y;
        int    ax = MAX (0, tx - margin) / scale * scale, ay = MAX (0, ty - margin) / scale * scale;
        int    bw = MIN (w, x2 + margin) - ax, bh = MIN (h, y2 + margin) - ay;
        size_t n = (size_t) bw * bh;
        float *lab;
        int    any = 0;

        for (y = ty; y < y2 && ! any; y++)
          for (x = tx; x < x2 && ! any; x++)
            any = mask[(size_t) (y - my) * mw + x - mx];
        if (! any) continue;

        lab = g_new (float, n * 3);
        for (y = 0; y < bh; y++)
          {
            const u8 *p = before ? before + 4 * ((size_t) (y + ay - ky) * kw + ax - kx) : image + 4 * ((size_t) (y + ay) * w + ax);

            for (x = 0; x < bw; x++, p += 4)
              {
                float  v[3];
                size_t o = (size_t) y * bw + x;

                to_lab (p, v);
                lab[o] = v[0]; lab[o + n] = v[1]; lab[o + 2 * n] = v[2];
              }
          }

        if (! gimp_portrait_process (lab, bw, bh, tx - ax, ty - ay, x2 - tx, y2 - ty, job, radius, job == GIMP_PORTRAIT_DARK_CIRCLES ? 2.0f : 1.0f, color))
          __builtin_trap ();

        for (y = ty; y < y2; y++)
          for (x = tx; x < x2; x++)
            {
              float  m = mask[(size_t) (y - my) * mw + x - mx] / 255.0f * amount, v[3];
              size_t o = (size_t) (y - ay) * bw + x - ax;
              u8    *p = image + 4 * ((size_t) y * w + x);
              int    c;

              if (m <= 0.0f) continue;
              from_lab (lab[o], lab[o + n], lab[o + 2 * n], v);
              for (c = 0; c < 3; c++) p[c] = byte (p[c] + m * (v[c] * 255.0f - p[c]));
            }
        free (lab);
      }
  free (before);
}

static int
compare_floats (const void *a, const void *b)
{
  float x = *(const float *) a, y = *(const float *) b;

  return (x > y) - (x < y);
}

/*  The color of the skin between the chin and the collar, as sRGB. -1 if there is a
 *  scarf, a beard, or the edge of the photo. Like gimp_image_get_neck_color().
 */
EXPORT (neck) int
neck (const u8 *image, int w, int h, const GimpFace *face)
{
  enum { N = 24 };
  GimpFaceFrame frame;
  float         skin[3][N * N], v[3];
  int           n = 0, row, column, c;

  gimp_face_get_frame (face, &frame);
  for (row = 0; row < N; row++)
    for (column = 0; column < N; column++)
      {
        double    across = 0.42 * (2.0 * column / (N - 1) - 1.0), down = 0.22 + 0.38 * row / (N - 1);
        int       x = (int) floor (face->points[152][0] + across * frame.right[0] + down * frame.down[0]);
        int       y = (int) floor (face->points[152][1] + across * frame.right[1] + down * frame.down[1]);
        const u8 *p = image + 4 * ((size_t) y * w + x);
        float     lab[3];

        if (x < 0 || y < 0 || x >= w || y >= h || p[3] < 230) continue;
        to_lab (p, lab);
        if (lab[0] < 12.0f || lab[0] > 96.0f || gimp_portrait_is_skin (lab[1], lab[2]) < 0.6f) continue;
        for (c = 0; c < 3; c++) skin[c][n] = lab[c];
        n++;
      }
  if (n < N * N / 3) return -1;

  for (c = 0; c < 3; c++) qsort (skin[c], n, sizeof (float), compare_floats);
  from_lab (skin[0][n / 2], skin[1][n / 2], skin[2][n / 2], v);
  return byte (v[0] * 255.0f) << 16 | byte (v[1] * 255.0f) << 8 | byte (v[2] * 255.0f);
}


/*  the look of another photo: the mean and the spread of its light and colors  */

EXPORT (look_of) void
look_of (const u8 *image, int w, int h, float *out)
{
  double sum[3] = { 0 }, square[3] = { 0 }, n = 0;
  size_t i, all = (size_t) w * h, step = MAX (1, all / 200000);
  int    c;

  for (i = 0; i < all; i += step)
    {
      float v[3];

      if (image[4 * i + 3] < 128) continue;
      to_lab (image + 4 * i, v);
      for (c = 0; c < 3; c++) { sum[c] += v[c]; square[c] += v[c] * v[c]; }
      n++;
    }
  for (c = 0; c < 3; c++)
    {
      out[c]     = n ? sum[c] / n : 0.0;
      out[c + 3] = n ? sqrt (MAX (square[c] / n - out[c] * out[c], 0.0)) : 1.0;
    }
}

/*  after Reinhard et al., "Color Transfer between Images", but not so far that skin gets blue  */
EXPORT (take_look) void
take_look (u8 *image, int w, int h, float amount, float L, float a, float b, float sL, float sa, float sb)
{
  float  own[6], to[6] = { L, a, b, sL, sa, sb }, k[3], add[3];
  size_t i, n = (size_t) w * h;
  int    c;

  look_of (image, w, h, own);
  for (c = 0; c < 3; c++)
    {
      k[c]   = CLAMP (to[c + 3] / MAX (own[c + 3], 1.0f), c ? 0.55f : 0.7f, c ? 1.7f : 1.4f);
      add[c] = CLAMP (to[c] - own[c], c ? -16.0f : -18.0f, c ? 16.0f : 18.0f);
    }
  for (i = 0; i < n; i++, image += 4)
    {
      float v[3], o[3];

      to_lab (image, v);
      for (c = 0; c < 3; c++) o[c] = (v[c] - own[c]) * k[c] + own[c] + add[c];
      /*  black stays black and white stays white  */
      c = 0;
      {
        float edge = unit (v[0] / 12.0f) * unit ((100.0f - v[0]) / 6.0f);

        o[0] = v[0] + (o[0] - v[0]) * edge;
        o[1] = v[1] + (o[1] - v[1]) * (0.3f + 0.7f * edge);
        o[2] = v[2] + (o[2] - v[2]) * (0.3f + 0.7f * edge);
      }
      from_lab (CLAMP (o[0], 0.0f, 100.0f), o[1], o[2], o);
      for (c = 0; c < 3; c++) image[c] = byte (image[c] + amount * (o[c] * 255.0f - image[c]));
    }
}


/*  funny faces  */

/*  The place of something to wear: around which point it turns, and its box  */
EXPORT (fx_box) int
fx_box (const GimpFace *face, int effect, float amount, float *out)
{
  Head              head;
  Point             anchor;
  cairo_rectangle_t box;

  if (! gimp_face_effect_get_box (face, effect, amount, &box))
    return 0;
  head_init (&head, face, NULL, NULL);
  anchor = get_anchor (&head, effect);
  out[0] = anchor.x; out[1] = anchor.y;
  out[2] = box.x; out[3] = box.y; out[4] = box.width; out[5] = box.height;
  return 1;
}

static inline void
sample_bytes (const u8 *src, int w, int h, double x, double y, float *color)
{
  int       x0, y0, x1, y1, c;
  float     fx, fy;
  const u8 *a, *b;

  x  = CLAMP (x, 0.0, w - 1.0);
  y  = CLAMP (y, 0.0, h - 1.0);
  x0 = (int) x; y0 = (int) y;
  x1 = MIN (x0 + 1, w - 1) - x0; y1 = MIN (y0 + 1, h - 1);
  fx = x - x0; fy = y - y0;
  a = src + 4 * ((size_t) y0 * w + x0);
  b = src + 4 * ((size_t) y1 * w + x0);
  for (c = 0; c < 4; c++)
    color[c] = ((a[c] * (1 - fx) + a[4 * x1 + c] * fx) * (1 - fy) + (b[c] * (1 - fx) + b[4 * x1 + c] * fx) * fy) / 255.0f;
}

/*  The part of the photo an eye needs, as floats  */
static float *
get_eye (const u8 *image, int w, int h, const GimpFace *face, int i, int *x, int *y, int *W, int *H)
{
  const float *a = face->points[eye_points[i][0][0]], *b = face->points[eye_points[i][0][EYE_N_LID - 1]];
  float        reach = hypotf (b[0] - a[0], b[1] - a[1]) * 1.15f + 4.0f, *f;
  int          r, c;

  *x = MAX (0, (int) ((a[0] + b[0]) / 2 - reach)); *y = MAX (0, (int) ((a[1] + b[1]) / 2 - reach));
  *W = MIN (w, (int) ((a[0] + b[0]) / 2 + reach) + 1) - *x; *H = MIN (h, (int) ((a[1] + b[1]) / 2 + reach) + 1) - *y;
  if (*W < 4 || *H < 4) return NULL;
  f = get ((size_t) *W * *H * 4 * sizeof (float));
  for (r = 0; r < *H; r++)
    for (c = 0; c < *W * 4; c++) f[(size_t) r * *W * 4 + c] = image[4 * ((size_t) (r + *y) * w + *x) + c] / 255.0f;
  return f;
}

/*  1 for the left eye in the picture and 2 for the right one, when their direction can be changed  */
EXPORT (eyes_open) int
eyes_open (const u8 *image, int w, int h, const GimpFace *face)
{
  int i, x, y, W, H, found = 0;

  for (i = 0; i < 2; i++)
    {
      float *f = get_eye (image, w, h, face, i, &x, &y, &W, &H);
      Eye    eye;

      if (f && eye_init (&eye, face, i, f, x, y, W, H)) found |= 1 << i;
      free (f);
    }
  return found;
}

static void
turn_eyes (u8 *image, int w, int h, const GimpFace *face, const float *amounts, const GimpFacePlace *places)
{
  int i, x, y, W, H, r, c, k;

  for (i = 0; i < 2; i++)
    {
      int     e = GIMP_FACE_GAZE_LEFT + i;
      float  *f = amounts[e] > 0.0f ? get_eye (image, w, h, face, i, &x, &y, &W, &H) : NULL;
      guchar *touched;
      Eye     eye;

      if (! f) continue;
      touched = get_empty ((size_t) W * H, 1);
      if (eye_init (&eye, face, i, f, x, y, W, H))
        eye_turn (&eye, places[e].x, places[e].y, amounts[e], f, touched, W, H);
      for (r = 0; r < H; r++)
        for (c = 0; c < W; c++)
          if (touched[(size_t) r * W + c])
            for (k = 0; k < 3; k++) image[4 * ((size_t) (r + y) * w + c + x) + k] = byte (f[4 * ((size_t) r * W + c) + k] * 255.0f);
      free (touched); free (f);
    }
}

/*  The same as gimp_face_effects_render(), in the bytes of the picture  */
EXPORT (face_fx) void
face_fx (u8 *image, int w, int h, const GimpFace *face, const float *amounts, const GimpFacePlace *places)
{
  Head                  head;
  cairo_rectangle_int_t area;
  u8                   *photo;
  int                   x1, y1, x2, y2, W, H, x, y, i, c, wear = 0, bend = 0;

  turn_eyes (image, w, h, face, amounts, places);
  for (i = 0; i < GIMP_FACE_GAZE_LEFT && amounts[i] == 0.0f; i++);
  if (i == GIMP_FACE_GAZE_LEFT) return;

  gimp_face_effects_get_area (face, amounts, places, &area);
  x1 = MAX (area.x, 0); y1 = MAX (area.y, 0);
  x2 = MIN (area.x + area.width, w); y2 = MIN (area.y + area.height, h);
  W = x2 - x1; H = y2 - y1;
  if (W < 2 || H < 2) return;

  head_init (&head, face, amounts, places);
  for (i = 0; i < GIMP_FACE_GAZE_LEFT; i++)
    if (amounts[i] != 0.0f)
      {
        wear |= i >= GIMP_FACE_ANIME;
        bend |= i <= GIMP_FACE_ANIME || i == GIMP_FACE_TEARS;
      }

  photo = get ((size_t) W * H * 4);
  for (y = 0; y < H; y++) memcpy (photo + (size_t) y * W * 4, image + 4 * ((size_t) (y + y1) * w + x1), (size_t) W * 4);

  if (wear)
    {
      cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, W, H);
      cairo_t         *cr      = cairo_create (surface);
      cairo_matrix_t   matrix;
      size_t           o;

      cairo_matrix_init (&matrix, head.frame.right[0], head.frame.right[1], head.frame.down[0], head.frame.down[1], head.frame.x - x1, head.frame.y - y1);
      cairo_transform (cr, &matrix);
      draw_beard (cr, &head, face);
      draw_wear  (cr, &head, face);
      cairo_destroy (cr);

      for (o = 0; o < (size_t) W * H; o++)
        {
          uint32_t v = surface->data[o];
          u8      *p = photo + 4 * o;
          float    a = (v >> 24) / 255.0f, under = p[3] / 255.0f * (1.0f - a), all = a + under;

          if (a <= 0.0f) continue;
          for (c = 0; c < 3; c++) p[c] = byte ((((v >> (16 - 8 * c)) & 255) + p[c] * under) / all);
          p[3] = byte (all * 255.0f);
        }
      cairo_surface_destroy (surface);
    }

  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++)
      {
        u8    *out = image + 4 * ((size_t) (y + y1) * w + x + x1);
        const u8 *in = photo + 4 * ((size_t) y * W + x);
        Point  p, q, from;
        double mx, my, dist, edge, m, light;
        float  color[4];

        if (! bend) { memcpy (out, in, 4); continue; }

        p    = to_face (&head, x + x1 + 0.5, y + y1 + 0.5);
        dist = MAX (fabs (p.x - head.middle.x), fabs (p.y + 0.1));
        if (dist >= 3.95) { memcpy (out, in, 4); continue; }
        q    = reshape (&head, p);
        edge = 1.0 - fade (3.2, 3.95, dist);
        mx   = ((q.x - p.x) * head.frame.right[0] + (q.y - p.y) * head.frame.down[0]) * edge;
        my   = ((q.x - p.x) * head.frame.right[1] + (q.y - p.y) * head.frame.down[1]) * edge;

        if (fabs (mx) > 0.01 || fabs (my) > 0.01)
          sample_bytes (photo, W, H, x + mx, y + my, color);
        else
          for (c = 0; c < 4; c++) color[c] = in[c] / 255.0f;
        shade (&head, q, color);

        if (amounts[GIMP_FACE_PINOCCHIO] > 0.0f && (m = long_nose (&head, p, amounts[GIMP_FACE_PINOCCHIO], &from, &light)) > 0.0)
          {
            float nose[4];

            sample_bytes (photo, W, H,
                          head.frame.x + from.x * head.frame.right[0] + from.y * head.frame.down[0] - x1 - 0.5,
                          head.frame.y + from.x * head.frame.right[1] + from.y * head.frame.down[1] - y1 - 0.5, nose);
            for (c = 0; c < 3; c++) color[c] = mix (color[c], CLAMP (nose[c] * light, 0.0, 1.0), m);
          }
        for (c = 0; c < 4; c++) out[c] = byte (color[c] * 255.0f);
      }
  free (photo);
}
