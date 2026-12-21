/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpretouchcore.c
 * Copyright (C) 2026 GIMPCraft contributors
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

#include "config.h"

#include <math.h>
#include <string.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"

#include "paint-types.h"

#include "core/gimp.h"
#include "core/gimpdrawable.h"
#include "core/gimpdrawable-retouch.h"
#include "core/gimpdynamics.h"
#include "core/gimperror.h"
#include "core/gimpimage.h"
#include "core/gimpsymmetry.h"

#include "gimpretouchcore.h"
#include "gimpretouchoptions.h"

#include "gimp-intl.h"


typedef GimpRetouchCore      GimpSponge;
typedef GimpRetouchCoreClass GimpSpongeClass;
typedef GimpRetouchCore      GimpHistoryBrush;
typedef GimpRetouchCoreClass GimpHistoryBrushClass;
typedef GimpRetouchCore      GimpColorReplace;
typedef GimpRetouchCoreClass GimpColorReplaceClass;
typedef GimpRetouchCore      GimpBackgroundEraser;
typedef GimpRetouchCoreClass GimpBackgroundEraserClass;


static void       gimp_retouch_core_finalize      (GObject             *object);

static gboolean   gimp_retouch_core_start         (GimpPaintCore       *paint_core,
                                                   GList               *drawables,
                                                   GimpPaintOptions    *paint_options,
                                                   const GimpCoords    *coords,
                                                   GError             **error);
static void       gimp_retouch_core_paint         (GimpPaintCore       *paint_core,
                                                   GList               *drawables,
                                                   GimpPaintOptions    *paint_options,
                                                   GimpSymmetry        *sym,
                                                   GimpPaintState       paint_state,
                                                   guint32              time);
static void       gimp_retouch_core_motion        (GimpPaintCore       *paint_core,
                                                   GimpDrawable        *drawable,
                                                   GimpPaintOptions    *paint_options,
                                                   GimpSymmetry        *sym);

static void       gimp_sponge_process             (GimpRetouchCore     *core,
                                                   GimpDrawable        *drawable,
                                                   GimpRetouchOptions  *options,
                                                   gfloat              *pixels,
                                                   const gfloat        *original,
                                                   const GeglRectangle *rect,
                                                   const GimpCoords    *coords);
static gboolean   gimp_history_brush_start        (GimpPaintCore       *paint_core,
                                                   GList               *drawables,
                                                   GimpPaintOptions    *paint_options,
                                                   const GimpCoords    *coords,
                                                   GError             **error);
static void       gimp_history_brush_process      (GimpRetouchCore     *core,
                                                   GimpDrawable        *drawable,
                                                   GimpRetouchOptions  *options,
                                                   gfloat              *pixels,
                                                   const gfloat        *original,
                                                   const GeglRectangle *rect,
                                                   const GimpCoords    *coords);
static void       gimp_color_replace_process      (GimpRetouchCore     *core,
                                                   GimpDrawable        *drawable,
                                                   GimpRetouchOptions  *options,
                                                   gfloat              *pixels,
                                                   const gfloat        *original,
                                                   const GeglRectangle *rect,
                                                   const GimpCoords    *coords);
static void       gimp_background_eraser_process  (GimpRetouchCore     *core,
                                                   GimpDrawable        *drawable,
                                                   GimpRetouchOptions  *options,
                                                   gfloat              *pixels,
                                                   const gfloat        *original,
                                                   const GeglRectangle *rect,
                                                   const GimpCoords    *coords);


G_DEFINE_ABSTRACT_TYPE (GimpRetouchCore, gimp_retouch_core,
                        GIMP_TYPE_BRUSH_CORE)
G_DEFINE_TYPE (GimpSponge, gimp_sponge, GIMP_TYPE_RETOUCH_CORE)
G_DEFINE_TYPE (GimpHistoryBrush, gimp_history_brush, GIMP_TYPE_RETOUCH_CORE)
G_DEFINE_TYPE (GimpColorReplace, gimp_color_replace, GIMP_TYPE_RETOUCH_CORE)
G_DEFINE_TYPE (GimpBackgroundEraser, gimp_background_eraser,
               GIMP_TYPE_RETOUCH_CORE)

#define parent_class gimp_retouch_core_parent_class


/*  the base class  */

static void
gimp_retouch_core_class_init (GimpRetouchCoreClass *klass)
{
  GObjectClass       *object_class     = G_OBJECT_CLASS (klass);
  GimpPaintCoreClass *paint_core_class = GIMP_PAINT_CORE_CLASS (klass);
  GimpBrushCoreClass *brush_core_class = GIMP_BRUSH_CORE_CLASS (klass);

  object_class->finalize  = gimp_retouch_core_finalize;

  paint_core_class->start = gimp_retouch_core_start;
  paint_core_class->paint = gimp_retouch_core_paint;

  brush_core_class->handles_changing_brush = TRUE;

  klass->always_incremental = FALSE;
  klass->process            = NULL;
}

static void
gimp_retouch_core_init (GimpRetouchCore *core)
{
}

static void
gimp_retouch_core_finalize (GObject *object)
{
  g_clear_object (&GIMP_RETOUCH_CORE (object)->history);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static gboolean
gimp_retouch_core_start (GimpPaintCore     *paint_core,
                         GList             *drawables,
                         GimpPaintOptions  *paint_options,
                         const GimpCoords  *coords,
                         GError           **error)
{
  GimpRetouchCore *core    = GIMP_RETOUCH_CORE (paint_core);
  GimpContext     *context = GIMP_CONTEXT (paint_options);
  const Babl      *format;

  if (! GIMP_PAINT_CORE_CLASS (parent_class)->start (paint_core, drawables,
                                                     paint_options, coords,
                                                     error))
    {
      return FALSE;
    }

  if (gimp_drawable_is_indexed (drawables->data))
    {
      g_set_error_literal (error, GIMP_ERROR, GIMP_FAILED,
                           _("This tool does not operate on indexed layers."));
      return FALSE;
    }

  format = babl_format_with_space ("R'G'B'A float",
                                   gimp_drawable_get_format (drawables->data));

  gegl_color_get_pixel (gimp_context_get_foreground (context), format,
                        core->foreground);
  gegl_color_get_pixel (gimp_context_get_background (context), format,
                        core->background);

  core->have_sample = FALSE;

  return TRUE;
}

static void
gimp_retouch_core_paint (GimpPaintCore    *paint_core,
                         GList            *drawables,
                         GimpPaintOptions *paint_options,
                         GimpSymmetry     *sym,
                         GimpPaintState    paint_state,
                         guint32           time)
{
  g_return_if_fail (g_list_length (drawables) == 1);

  switch (paint_state)
    {
    case GIMP_PAINT_STATE_INIT:
      break;

    case GIMP_PAINT_STATE_MOTION:
      gimp_retouch_core_motion (paint_core, drawables->data, paint_options,
                                sym);
      break;

    case GIMP_PAINT_STATE_FINISH:
      g_clear_object (&GIMP_RETOUCH_CORE (paint_core)->history);
      break;
    }
}

static void
gimp_retouch_core_motion (GimpPaintCore    *paint_core,
                          GimpDrawable     *drawable,
                          GimpPaintOptions *paint_options,
                          GimpSymmetry     *sym)
{
  GimpRetouchCoreClass     *klass      = GIMP_RETOUCH_CORE_GET_CLASS (paint_core);
  GimpBrushCore            *brush_core = GIMP_BRUSH_CORE (paint_core);
  GimpContext              *context    = GIMP_CONTEXT (paint_options);
  GimpDynamics             *dynamics   = brush_core->dynamics;
  GimpImage                *image      = gimp_item_get_image (GIMP_ITEM (drawable));
  GimpPaintApplicationMode  mode       = paint_options->application_mode;
  const Babl               *format;
  GeglBuffer               *orig_buffer;
  GeglBuffer               *src_buffer;
  gdouble                   fade_point;
  gdouble                   opacity;
  gdouble                   force;
  GimpCoords                coords;
  gint                      off_x, off_y;
  gint                      n_strokes;
  gint                      i;

  if (klass->always_incremental)
    mode = GIMP_PAINT_INCREMENTAL;

  fade_point = gimp_paint_options_get_fade (paint_options, image,
                                            paint_core->pixel_dist);

  gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);
  coords = *(gimp_symmetry_get_origin (sym));
  coords.x -= off_x;
  coords.y -= off_y;
  gimp_symmetry_set_origin (sym, drawable, &coords);

  opacity = gimp_dynamics_get_linear_value (dynamics,
                                            GIMP_DYNAMICS_OUTPUT_OPACITY,
                                            &coords,
                                            paint_options,
                                            fade_point);
  if (opacity == 0.0)
    return;

  orig_buffer = gimp_paint_core_get_orig_image (paint_core, drawable);

  if (mode == GIMP_PAINT_CONSTANT)
    src_buffer = orig_buffer;
  else
    src_buffer = gimp_drawable_get_buffer (drawable);

  format = babl_format_with_space ("R'G'B'A float",
                                   gimp_drawable_get_format (drawable));

  gimp_brush_core_eval_transform_dynamics (brush_core,
                                           image,
                                           paint_options,
                                           &coords);

  n_strokes = gimp_symmetry_get_size (sym);
  for (i = 0; i < n_strokes; i++)
    {
      GeglBuffer    *paint_buffer;
      GeglRectangle  rect;
      gfloat        *pixels;
      gfloat        *original;
      gsize          size;
      gint           paint_width, paint_height;

      coords = *(gimp_symmetry_get_coords (sym, i));

      gimp_brush_core_eval_transform_symmetry (brush_core, sym, i);

      paint_buffer = gimp_paint_core_get_paint_buffer (paint_core, drawable,
                                                       paint_options,
                                                       GIMP_LAYER_MODE_NORMAL,
                                                       &coords,
                                                       &rect.x, &rect.y,
                                                       &paint_width,
                                                       &paint_height);
      if (! paint_buffer)
        continue;

      rect.width  = gegl_buffer_get_width  (paint_buffer);
      rect.height = gegl_buffer_get_height (paint_buffer);

      size     = (gsize) rect.width * rect.height * 4;
      pixels   = g_new (gfloat, size);
      original = g_new (gfloat, size);

      gegl_buffer_get (orig_buffer, &rect, 1.0, format, original,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      if (src_buffer == orig_buffer)
        memcpy (pixels, original, size * sizeof (gfloat));
      else
        gegl_buffer_get (src_buffer, &rect, 1.0, format, pixels,
                         GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      GIMP_RETOUCH_CORE (paint_core)->stroke_index = i;

      klass->process (GIMP_RETOUCH_CORE (paint_core), drawable,
                      GIMP_RETOUCH_OPTIONS (paint_options),
                      pixels, original, &rect, &coords);

      gegl_buffer_set (paint_buffer,
                       GEGL_RECTANGLE (0, 0, rect.width, rect.height),
                       0, format, pixels, GEGL_AUTO_ROWSTRIDE);

      g_free (original);
      g_free (pixels);

      if (gimp_dynamics_is_output_enabled (dynamics, GIMP_DYNAMICS_OUTPUT_FORCE))
        force = gimp_dynamics_get_linear_value (dynamics,
                                                GIMP_DYNAMICS_OUTPUT_FORCE,
                                                &coords,
                                                paint_options,
                                                fade_point);
      else
        force = paint_options->brush_force;

      gimp_brush_core_replace_canvas (brush_core, drawable,
                                      &coords,
                                      MIN (opacity, GIMP_OPACITY_OPAQUE),
                                      gimp_context_get_opacity (context),
                                      gimp_paint_options_get_brush_mode (paint_options),
                                      force,
                                      mode);
    }
}


/*  colors  */

static inline gfloat
luminance (const gfloat *c)
{
  return 0.30f * c[0] + 0.59f * c[1] + 0.11f * c[2];
}

static inline gfloat
saturation (const gfloat *c)
{
  return MAX (c[0], MAX (c[1], c[2])) - MIN (c[0], MIN (c[1], c[2]));
}

/* The non-separable blend modes of the PDF specification  */
static inline void
set_luminance (gfloat *c,
               gfloat  lum)
{
  gfloat d = lum - luminance (c);
  gfloat min, max;
  gint   k;

  for (k = 0; k < 3; k++)
    c[k] += d;

  min = MIN (c[0], MIN (c[1], c[2]));
  max = MAX (c[0], MAX (c[1], c[2]));

  if (min < 0.0f && lum > min)
    for (k = 0; k < 3; k++)
      c[k] = lum + (c[k] - lum) * MAX (lum, 0.0f) / (lum - min);

  if (max > 1.0f && max > lum)
    for (k = 0; k < 3; k++)
      c[k] = lum + (c[k] - lum) * MAX (1.0f - lum, 0.0f) / (max - lum);
}

static inline void
set_saturation (gfloat *c,
                gfloat  sat)
{
  gfloat min = MIN (c[0], MIN (c[1], c[2]));
  gfloat old = saturation (c);
  gint   k;

  for (k = 0; k < 3; k++)
    c[k] = old > 1e-4f ? (c[k] - min) * sat / old : 0.0f;
}

static inline gfloat
similarity (const gfloat *a,
            const gfloat *b,
            gfloat        tolerance)
{
  gfloat d = MAX (fabsf (a[0] - b[0]),
                  MAX (fabsf (a[1] - b[1]), fabsf (a[2] - b[2])));

  return CLAMP ((tolerance - d) / (0.4f * tolerance), 0.0f, 1.0f);
}

/* Finds the pixels that are similar to the sampled color. Returns NULL when
 * there is no color to compare with.
 */
static gfloat *
get_similar (GimpRetouchCore     *core,
             GimpRetouchOptions  *options,
             const gfloat        *original,
             const GeglRectangle *rect,
             const GimpCoords    *coords)
{
  gint     cx        = (gint) floor (coords->x) - rect->x;
  gint     cy        = (gint) floor (coords->y) - rect->y;
  gint     n         = rect->width * rect->height;
  gboolean inside    = (cx >= 0 && cx < rect->width &&
                        cy >= 0 && cy < rect->height);
  gfloat   tolerance = options->tolerance / 100.0;
  gfloat  *result;
  gint     i;

  switch (options->sampling)
    {
    case GIMP_RETOUCH_SAMPLING_BACKGROUND:
      memcpy (core->sample, core->background, sizeof (core->sample));
      break;

    case GIMP_RETOUCH_SAMPLING_ONCE:
      if (core->have_sample)
        break;
      /*  fallthrough  */

    case GIMP_RETOUCH_SAMPLING_CONTINUOUS:
      if (! inside || original[(cy * rect->width + cx) * 4 + 3] <= 0.0f)
        return NULL;

      memcpy (core->sample, original + (cy * rect->width + cx) * 4,
              sizeof (core->sample));
      core->have_sample = TRUE;
      break;
    }

  result = g_new (gfloat, n);

  for (i = 0; i < n; i++)
    result[i] = similarity (original + i * 4, core->sample, tolerance);

  if (options->limits == GIMP_RETOUCH_LIMITS_CONTIGUOUS)
    {
      guchar *connected = g_new0 (guchar, n);
      gint   *stack     = g_new (gint, n);
      gint    n_stack   = 0;

      if (inside && result[cy * rect->width + cx] > 0.0f)
        {
          stack[n_stack++]                = cy * rect->width + cx;
          connected[cy * rect->width + cx] = TRUE;
        }

      while (n_stack > 0)
        {
          gint p = stack[--n_stack];
          gint x = p % rect->width;
          gint y = p / rect->width;

#define VISIT(cond, q)                                                \
          if ((cond) && ! connected[q] && result[q] > 0.0f)           \
            {                                                         \
              connected[q]     = TRUE;                                \
              stack[n_stack++] = q;                                   \
            }

          VISIT (x > 0,                p - 1)
          VISIT (x < rect->width - 1,  p + 1)
          VISIT (y > 0,                p - rect->width)
          VISIT (y < rect->height - 1, p + rect->width)

#undef VISIT
        }

      for (i = 0; i < n; i++)
        if (! connected[i])
          result[i] = 0.0f;

      g_free (stack);
      g_free (connected);
    }

  return result;
}


/*  sponge  */

void
gimp_sponge_register (Gimp                      *gimp,
                      GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                gimp_sponge_get_type (),
                GIMP_TYPE_RETOUCH_OPTIONS,
                "gimp-sponge",
                _("Sponge"),
                "gimp-tool-sponge");
}

static void
gimp_sponge_class_init (GimpSpongeClass *klass)
{
  klass->process = gimp_sponge_process;
}

static void
gimp_sponge_init (GimpSponge *sponge)
{
}

static void
gimp_sponge_process (GimpRetouchCore     *core,
                     GimpDrawable        *drawable,
                     GimpRetouchOptions  *options,
                     gfloat              *pixels,
                     const gfloat        *original,
                     const GeglRectangle *rect,
                     const GimpCoords    *coords)
{
  gfloat flow = options->flow / 100.0;
  gint   n    = rect->width * rect->height;
  gint   i, k;

  for (i = 0; i < n; i++)
    {
      gfloat *p      = pixels + i * 4;
      gfloat  lum    = luminance (p);
      gfloat  amount = flow;
      gfloat  scale;

      if (options->sponge_mode == GIMP_SPONGE_SATURATE)
        {
          if (options->vibrance)
            amount *= 1.0f - CLAMP (saturation (p), 0.0f, 1.0f);

          scale = 1.0f + amount;
        }
      else
        {
          if (options->vibrance)
            amount *= 0.5f + 0.5f * CLAMP (saturation (p), 0.0f, 1.0f);

          scale = 1.0f - amount;
        }

      for (k = 0; k < 3; k++)
        p[k] = lum + (p[k] - lum) * scale;

      /*  brings the color back into the gamut  */
      set_luminance (p, lum);
    }
}


/*  history brush  */

void
gimp_history_brush_register (Gimp                      *gimp,
                             GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                gimp_history_brush_get_type (),
                GIMP_TYPE_RETOUCH_OPTIONS,
                "gimp-history-brush",
                _("History Brush"),
                "gimp-tool-history-brush");
}

static void
gimp_history_brush_class_init (GimpHistoryBrushClass *klass)
{
  GimpPaintCoreClass *paint_core_class = GIMP_PAINT_CORE_CLASS (klass);

  paint_core_class->start = gimp_history_brush_start;

  klass->process          = gimp_history_brush_process;
}

static void
gimp_history_brush_init (GimpHistoryBrush *history_brush)
{
}

static gboolean
gimp_history_brush_start (GimpPaintCore     *paint_core,
                          GList             *drawables,
                          GimpPaintOptions  *paint_options,
                          const GimpCoords  *coords,
                          GError           **error)
{
  GimpRetouchCore    *core    = GIMP_RETOUCH_CORE (paint_core);
  GimpRetouchOptions *options = GIMP_RETOUCH_OPTIONS (paint_options);
  GimpImage          *image   = gimp_item_get_image (drawables->data);
  gboolean            marked;

  if (! GIMP_PAINT_CORE_CLASS (gimp_history_brush_parent_class)->start (paint_core,
                                                                        drawables,
                                                                        paint_options,
                                                                        coords,
                                                                        error))
    {
      return FALSE;
    }

  marked = (options->history_source == GIMP_HISTORY_SOURCE_MARKED);

  if (marked && ! gimp_image_has_history_source (image))
    {
      g_set_error_literal (error, GIMP_ERROR, GIMP_FAILED,
                           _("No state is marked in this image. Mark one in "
                             "the tool options first."));
      return FALSE;
    }

  g_clear_object (&core->history);

  core->history = gimp_drawable_get_history_state (drawables->data, marked,
                                                   &core->history_offset_x,
                                                   &core->history_offset_y);

  return TRUE;
}

static void
gimp_history_brush_process (GimpRetouchCore     *core,
                            GimpDrawable        *drawable,
                            GimpRetouchOptions  *options,
                            gfloat              *pixels,
                            const gfloat        *original,
                            const GeglRectangle *rect,
                            const GimpCoords    *coords)
{
  gint off_x, off_y;

  if (! core->history)
    return;

  gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);

  gegl_buffer_get (core->history,
                   GEGL_RECTANGLE (rect->x + off_x - core->history_offset_x,
                                   rect->y + off_y - core->history_offset_y,
                                   rect->width, rect->height),
                   1.0,
                   babl_format_with_space ("R'G'B'A float",
                                           gimp_drawable_get_format (drawable)),
                   pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
}


/*  color replacement  */

void
gimp_color_replace_register (Gimp                      *gimp,
                             GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                gimp_color_replace_get_type (),
                GIMP_TYPE_RETOUCH_OPTIONS,
                "gimp-color-replace",
                _("Color Replacement"),
                "gimp-tool-color-replace");
}

static void
gimp_color_replace_class_init (GimpColorReplaceClass *klass)
{
  klass->always_incremental = TRUE;
  klass->process            = gimp_color_replace_process;
}

static void
gimp_color_replace_init (GimpColorReplace *color_replace)
{
}

static void
gimp_color_replace_process (GimpRetouchCore     *core,
                            GimpDrawable        *drawable,
                            GimpRetouchOptions  *options,
                            gfloat              *pixels,
                            const gfloat        *original,
                            const GeglRectangle *rect,
                            const GimpCoords    *coords)
{
  gfloat *similar = get_similar (core, options, original, rect, coords);
  gint    n       = rect->width * rect->height;
  gint    i, k;

  if (! similar)
    return;

  for (i = 0; i < n; i++)
    {
      const gfloat *o = original + i * 4;
      gfloat       *p = pixels   + i * 4;
      gfloat        c[3];

      if (similar[i] <= 0.0f)
        continue;

      switch (options->replace_mode)
        {
        case GIMP_COLOR_REPLACE_COLOR:
          memcpy (c, core->foreground, sizeof (c));
          set_luminance (c, luminance (o));
          break;

        case GIMP_COLOR_REPLACE_HUE:
          memcpy (c, core->foreground, sizeof (c));
          set_saturation (c, saturation (o));
          set_luminance (c, luminance (o));
          break;

        case GIMP_COLOR_REPLACE_SATURATION:
          memcpy (c, o, sizeof (c));
          set_saturation (c, saturation (core->foreground));
          set_luminance (c, luminance (o));
          break;

        case GIMP_COLOR_REPLACE_LUMINOSITY:
          memcpy (c, o, sizeof (c));
          set_luminance (c, luminance (core->foreground));
          break;
        }

      for (k = 0; k < 3; k++)
        p[k] += similar[i] * (c[k] - p[k]);
    }

  g_free (similar);
}


/*  background eraser  */

void
gimp_background_eraser_register (Gimp                      *gimp,
                                 GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                gimp_background_eraser_get_type (),
                GIMP_TYPE_RETOUCH_OPTIONS,
                "gimp-background-eraser",
                _("Background Eraser"),
                "gimp-tool-background-eraser");
}

static void
gimp_background_eraser_class_init (GimpBackgroundEraserClass *klass)
{
  klass->always_incremental = TRUE;
  klass->process            = gimp_background_eraser_process;
}

static void
gimp_background_eraser_init (GimpBackgroundEraser *background_eraser)
{
}

static void
gimp_background_eraser_process (GimpRetouchCore     *core,
                                GimpDrawable        *drawable,
                                GimpRetouchOptions  *options,
                                gfloat              *pixels,
                                const gfloat        *original,
                                const GeglRectangle *rect,
                                const GimpCoords    *coords)
{
  gfloat *similar   = get_similar (core, options, original, rect, coords);
  gfloat  tolerance = options->tolerance / 100.0;
  gint    n         = rect->width * rect->height;
  gint    i, k;

  if (! similar)
    return;

  for (i = 0; i < n; i++)
    {
      const gfloat *o     = original + i * 4;
      gfloat       *p     = pixels   + i * 4;
      gfloat        erase = similar[i];
      gfloat        alpha;

      if (options->protect_foreground)
        erase *= 1.0f - similarity (o, core->foreground, tolerance / 2.0f);

      if (erase <= 0.0f)
        continue;

      alpha = o[3] * (1.0f - erase);

      /*  repeated dabs must not eat into the edges  */
      if (alpha >= p[3])
        continue;

      p[3] = alpha;

      /*  An edge pixel is a mixture of the object and the background. Take
       *  the background out of its color, or it would leave a fringe.
       */
      if (erase < 1.0f)
        for (k = 0; k < 3; k++)
          p[k] = CLAMP ((o[k] - erase * core->sample[k]) / (1.0f - erase),
                        0.0f, 1.0f);
    }

  g_free (similar);
}
