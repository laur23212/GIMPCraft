/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppainterbrushes.c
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
#include "libgimpmath/gimpmath.h"

#include "paint-types.h"

#include "core/gimp.h"
#include "core/gimpdrawable.h"
#include "core/gimpdynamics.h"
#include "core/gimpimage.h"
#include "core/gimpsymmetry.h"

#include "gimppainterbrushes.h"
#include "gimppainteroptions.h"

#include "gimp-intl.h"


#define PROCESS_ARGS GimpRetouchCore     *core,     \
                     GimpDrawable        *drawable, \
                     GimpRetouchOptions  *options,  \
                     gfloat              *pixels,   \
                     const gfloat        *original, \
                     const GeglRectangle *rect,     \
                     const GimpCoords    *coords


/*  The paint that a brush took from the image. The map moves with the brush,
 *  its center is the center of the brush. Colors are premultiplied, and an
 *  alpha below 0 means that this part of the brush is still clean.
 */
typedef struct
{
  gint    half;
  gfloat *paint;
} Pickup;

typedef struct
{
  GimpRetouchCore  parent_instance;

  GArray          *pickups;   /*  one for each symmetric stroke  */
} GimpMixerBrush;

typedef struct
{
  GimpRetouchCore  parent_instance;

  GRand           *rand;
  gdouble          last_dist;
} GimpArtHistory;

typedef GimpRetouchCore      GimpAdjustmentBrush;
typedef GimpRetouchCoreClass GimpMixerBrushClass;
typedef GimpRetouchCoreClass GimpAdjustmentBrushClass;
typedef GimpRetouchCoreClass GimpArtHistoryClass;


static void       gimp_mixer_brush_finalize      (GObject           *object);
static gboolean   gimp_mixer_brush_start         (GimpPaintCore     *paint_core,
                                                  GList             *drawables,
                                                  GimpPaintOptions  *paint_options,
                                                  const GimpCoords  *coords,
                                                  GError           **error);
static void       gimp_mixer_brush_process       (PROCESS_ARGS);

static void       gimp_adjustment_brush_process  (PROCESS_ARGS);

static void       gimp_art_history_finalize      (GObject           *object);
static gboolean   gimp_art_history_start         (GimpPaintCore     *paint_core,
                                                  GList             *drawables,
                                                  GimpPaintOptions  *paint_options,
                                                  const GimpCoords  *coords,
                                                  GError           **error);
static void       gimp_art_history_paint         (GimpPaintCore     *paint_core,
                                                  GList             *drawables,
                                                  GimpPaintOptions  *paint_options,
                                                  GimpSymmetry      *sym,
                                                  GimpPaintState     paint_state,
                                                  guint32            time);


G_DEFINE_TYPE (GimpMixerBrush, gimp_mixer_brush, GIMP_TYPE_RETOUCH_CORE)
G_DEFINE_TYPE (GimpAdjustmentBrush, gimp_adjustment_brush,
               GIMP_TYPE_RETOUCH_CORE)
G_DEFINE_TYPE (GimpArtHistory, gimp_art_history,
               gimp_history_brush_get_type ())


/*  mixer brush  */

void
gimp_mixer_brush_register (Gimp                      *gimp,
                           GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                gimp_mixer_brush_get_type (),
                GIMP_TYPE_PAINTER_OPTIONS,
                "gimp-mixer-brush",
                _("Mixer Brush"),
                "gimp-tool-mixer-brush");
}

static void
pickup_clear (gpointer data)
{
  g_free (((Pickup *) data)->paint);
}

static void
gimp_mixer_brush_class_init (GimpMixerBrushClass *klass)
{
  GObjectClass       *object_class     = G_OBJECT_CLASS (klass);
  GimpPaintCoreClass *paint_core_class = GIMP_PAINT_CORE_CLASS (klass);

  object_class->finalize    = gimp_mixer_brush_finalize;

  paint_core_class->start   = gimp_mixer_brush_start;

  klass->always_incremental = TRUE;
  klass->process            = gimp_mixer_brush_process;
}

static void
gimp_mixer_brush_init (GimpMixerBrush *mixer)
{
  mixer->pickups = g_array_new (FALSE, TRUE, sizeof (Pickup));
  g_array_set_clear_func (mixer->pickups, pickup_clear);
}

static void
gimp_mixer_brush_finalize (GObject *object)
{
  g_array_unref (((GimpMixerBrush *) object)->pickups);

  G_OBJECT_CLASS (gimp_mixer_brush_parent_class)->finalize (object);
}

static gboolean
gimp_mixer_brush_start (GimpPaintCore     *paint_core,
                        GList             *drawables,
                        GimpPaintOptions  *paint_options,
                        const GimpCoords  *coords,
                        GError           **error)
{
  GimpMixerBrush *mixer = (GimpMixerBrush *) paint_core;

  if (! GIMP_PAINT_CORE_CLASS (gimp_mixer_brush_parent_class)->start
          (paint_core, drawables, paint_options, coords, error))
    return FALSE;

  if (GIMP_PAINTER_OPTIONS (paint_options)->clean_brush)
    g_array_set_size (mixer->pickups, 0);

  return TRUE;
}

/*  Returns the pickup map of a stroke, large enough for @half pixels on each
 *  side of the center
 */
static Pickup *
get_pickup (GimpMixerBrush *mixer,
            gint            index,
            gint            half)
{
  Pickup *pickup;

  if (index >= mixer->pickups->len)
    g_array_set_size (mixer->pickups, index + 1);

  pickup = &g_array_index (mixer->pickups, Pickup, index);

  if (! pickup->paint || pickup->half < half)
    {
      gint    size     = 2 * half + 1;
      gint    old_size = 2 * pickup->half + 1;
      gint    shift    = half - pickup->half;
      gfloat *paint    = g_new (gfloat, (gsize) size * size * 4);
      gsize   i;
      gint    y;

      for (i = 0; i < (gsize) size * size * 4; i++)
        paint[i] = -1.0f;

      if (pickup->paint)
        for (y = 0; y < old_size; y++)
          memcpy (paint + ((gsize) (y + shift) * size + shift) * 4,
                  pickup->paint + (gsize) y * old_size * 4,
                  sizeof (gfloat) * old_size * 4);

      g_free (pickup->paint);

      pickup->paint = paint;
      pickup->half  = half;
    }

  return pickup;
}

static void
gimp_mixer_brush_process (PROCESS_ARGS)
{
  GimpPainterOptions *painter = GIMP_PAINTER_OPTIONS (options);
  gint                cx      = (gint) floor (coords->x);
  gint                cy      = (gint) floor (coords->y);
  gfloat              wet     = painter->wet      / 100.0;
  gfloat              mix     = painter->mix      / 100.0;
  gfloat              flow    = painter->mix_flow / 100.0;
  gdouble             load    = painter->load     / 100.0;
  gfloat              dryness = 0.0f;
  gfloat              rate;
  Pickup             *pickup;
  gint                half;
  gint                x, y, k;

  /*  a dry brush does not touch the paint of the image  */
  if (wet <= 0.0f)
    mix = 0.0f;

  /*  a wet brush keeps what it picked up for longer  */
  rate = 1.0f - 0.95f * wet;

  /*  the paint on the brush lasts for a number of brush diameters  */
  if (load < 1.0)
    dryness = (GIMP_PAINT_CORE (core)->pixel_dist /
               (60.0 * load * load *
                MAX (GIMP_PAINT_OPTIONS (options)->brush_size, 1.0)));

  half = MAX (MAX (cx - rect->x, rect->x + rect->width  - cx),
              MAX (cy - rect->y, rect->y + rect->height - cy));
  half = MAX (half, 0);

  pickup = get_pickup ((GimpMixerBrush *) core, core->stroke_index, half);

  for (y = 0; y < rect->height; y++)
    for (x = 0; x < rect->width; x++)
      {
        gint    px     = rect->x + x - cx + pickup->half;
        gint    py     = rect->y + y - cy + pickup->half;
        gfloat *p      = pixels + ((gsize) y * rect->width + x) * 4;
        gfloat *brush  = pickup->paint +
                         ((gsize) py * (2 * pickup->half + 1) + px) * 4;
        gfloat  canvas[4];
        gfloat  result[4];
        gfloat  own    = 0.0f;
        gfloat  taken  = mix;

        for (k = 0; k < 3; k++)
          canvas[k] = p[k] * p[3];
        canvas[3] = p[3];

        if (brush[3] < 0.0f)
          memcpy (brush, canvas, sizeof (canvas));

        if (painter->load_brush)
          {
            /*  the bristles do not run dry all at the same time  */
            guint32 bristle = (guint32) px * 73856093u ^ (guint32) py * 19349663u;
            gfloat  amount;

            bristle = (bristle ^ (bristle >> 13)) * 1274126177u;
            amount  = (1.5f + ((bristle >> 16) & 0xff) / 255.0f -
                       2.5f * dryness);

            own = (1.0f - mix) * CLAMP (amount, 0.0f, 1.0f);
          }
        else if (wet > 0.0f)
          {
            taken = 1.0f;
          }

        for (k = 0; k < 4; k++)
          {
            gfloat color = (k < 3) ? core->foreground[k] : 1.0f;

            result[k] = (canvas[k] * (1.0f - flow * (own + taken)) +
                         flow * (own * color + taken * brush[k]));

            brush[k] += (canvas[k] - brush[k]) * rate;
          }

        if (result[3] > 0.0f)
          for (k = 0; k < 3; k++)
            p[k] = result[k] / result[3];

        p[3] = result[3];
      }
}


/*  adjustment brush  */

void
gimp_adjustment_brush_register (Gimp                      *gimp,
                                GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                gimp_adjustment_brush_get_type (),
                GIMP_TYPE_PAINTER_OPTIONS,
                "gimp-adjustment-brush",
                _("Adjustment Brush"),
                "gimp-tool-adjustment-brush");
}

static void
gimp_adjustment_brush_class_init (GimpAdjustmentBrushClass *klass)
{
  klass->process = gimp_adjustment_brush_process;
}

static void
gimp_adjustment_brush_init (GimpAdjustmentBrush *brush)
{
}

static void
gimp_adjustment_brush_process (PROCESS_ARGS)
{
  GimpPainterOptions *painter  = GIMP_PAINTER_OPTIONS (options);
  gfloat              gain     = pow (2.0, painter->exposure / 2.2);
  gfloat              contrast = 1.0 + painter->contrast   / 100.0;
  gfloat              color    = 1.0 + painter->saturation / 100.0;
  gfloat              warmth   = painter->temperature / 100.0 * 0.25;
  gint                n        = rect->width * rect->height;
  gint                i, k;

  for (i = 0; i < n; i++)
    {
      gfloat *p = pixels + i * 4;
      gfloat  lum;

      /*  the exposure is a factor in linear light, and this is about the same
       *  factor in the gamma of the image
       */
      for (k = 0; k < 3; k++)
        p[k] *= gain;

      if (warmth != 0.0f)
        {
          gfloat before = 0.30f * p[0] + 0.59f * p[1] + 0.11f * p[2];
          gfloat after;

          p[0] *= 1.0f + warmth;
          p[2] *= 1.0f - warmth;

          after = 0.30f * p[0] + 0.59f * p[1] + 0.11f * p[2];

          if (after > 0.0f && before > 0.0f)
            for (k = 0; k < 3; k++)
              p[k] *= before / after;
        }

      for (k = 0; k < 3; k++)
        p[k] = 0.5f + (p[k] - 0.5f) * contrast;

      lum = 0.30f * p[0] + 0.59f * p[1] + 0.11f * p[2];

      for (k = 0; k < 3; k++)
        p[k] = MAX (lum + (p[k] - lum) * color, 0.0f);
    }
}


/*  art history brush  */

typedef struct
{
  gdouble  length;    /*  in brush sizes                      */
  gdouble  loose;     /*  random turns, in radians            */
  gdouble  curl;      /*  steady turn per brush size          */
  gint     n_strokes; /*  for each step of the pointer        */
} StrokeStyle;

static const StrokeStyle stroke_styles[] =
{
  { 2.0, 0.1, 0.0, 3 },  /*  GIMP_ART_HISTORY_TIGHT_SHORT   */
  { 4.0, 0.1, 0.0, 2 },  /*  GIMP_ART_HISTORY_TIGHT_MEDIUM  */
  { 8.0, 0.1, 0.0, 1 },  /*  GIMP_ART_HISTORY_TIGHT_LONG    */
  { 4.0, 0.7, 0.0, 2 },  /*  GIMP_ART_HISTORY_LOOSE_MEDIUM  */
  { 8.0, 0.7, 0.0, 1 },  /*  GIMP_ART_HISTORY_LOOSE_LONG    */
  { 0.0, 0.0, 0.0, 5 },  /*  GIMP_ART_HISTORY_DAB           */
  { 4.0, 0.1, 1.2, 2 },  /*  GIMP_ART_HISTORY_TIGHT_CURL    */
  { 7.0, 0.4, 0.8, 1 }   /*  GIMP_ART_HISTORY_LOOSE_CURL    */
};

void
gimp_art_history_register (Gimp                      *gimp,
                           GimpPaintRegisterCallback  callback)
{
  (* callback) (gimp,
                gimp_art_history_get_type (),
                GIMP_TYPE_PAINTER_OPTIONS,
                "gimp-art-history",
                _("Art History Brush"),
                "gimp-tool-art-history");
}

static void
gimp_art_history_class_init (GimpArtHistoryClass *klass)
{
  GObjectClass       *object_class     = G_OBJECT_CLASS (klass);
  GimpPaintCoreClass *paint_core_class = GIMP_PAINT_CORE_CLASS (klass);

  object_class->finalize  = gimp_art_history_finalize;

  paint_core_class->start = gimp_art_history_start;
  paint_core_class->paint = gimp_art_history_paint;
}

static void
gimp_art_history_init (GimpArtHistory *art)
{
  art->rand = g_rand_new_with_seed (1);
}

static void
gimp_art_history_finalize (GObject *object)
{
  g_rand_free (((GimpArtHistory *) object)->rand);

  G_OBJECT_CLASS (gimp_art_history_parent_class)->finalize (object);
}

static gboolean
gimp_art_history_start (GimpPaintCore     *paint_core,
                        GList             *drawables,
                        GimpPaintOptions  *paint_options,
                        const GimpCoords  *coords,
                        GError           **error)
{
  ((GimpArtHistory *) paint_core)->last_dist = -G_MAXDOUBLE;

  return GIMP_PAINT_CORE_CLASS (gimp_art_history_parent_class)->start
           (paint_core, drawables, paint_options, coords, error);
}

/*  The color of the earlier state at a place in the drawable  */
static void
get_history_pixel (GimpRetouchCore *core,
                   const Babl      *format,
                   gdouble          x,
                   gdouble          y,
                   gfloat          *pixel)
{
  gegl_buffer_get (core->history,
                   GEGL_RECTANGLE (floor (x) - core->history_offset_x,
                                   floor (y) - core->history_offset_y,
                                   1, 1),
                   1.0, format, pixel,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_CLAMP);
}

static gdouble
get_history_light (GimpRetouchCore *core,
                   const Babl      *format,
                   gdouble          x,
                   gdouble          y)
{
  gfloat p[4];

  get_history_pixel (core, format, x, y, p);

  return (0.30 * p[0] + 0.59 * p[1] + 0.11 * p[2]) * p[3];
}

/*  One stroke in a single color, that follows the shapes of the image  */
static void
gimp_art_history_stroke (GimpArtHistory     *art,
                         GimpDrawable       *drawable,
                         GimpPainterOptions *options,
                         const StrokeStyle  *style,
                         const GimpCoords   *start,
                         gdouble             opacity,
                         gint                off_x,
                         gint                off_y)
{
  GimpRetouchCore  *core          = GIMP_RETOUCH_CORE (art);
  GimpPaintCore    *paint_core    = GIMP_PAINT_CORE (art);
  GimpPaintOptions *paint_options = GIMP_PAINT_OPTIONS (options);
  GimpCoords        coords        = *start;
  const Babl       *format;
  gfloat            color[4];
  gdouble           size          = MAX (paint_options->brush_size, 1.0);
  gdouble           step          = MAX (size * 0.3, 1.0);
  gdouble           reach         = MAX (size * 0.4, 2.0);
  gdouble           angle;
  gdouble           curl;
  gint              n_dabs;
  gint              i;

  if (coords.x < 0 || coords.x >= gimp_item_get_width  (GIMP_ITEM (drawable)) ||
      coords.y < 0 || coords.y >= gimp_item_get_height (GIMP_ITEM (drawable)))
    return;

  format = babl_format_with_space ("R'G'B'A float",
                                   gimp_drawable_get_format (drawable));

  get_history_pixel (core, format, coords.x + off_x, coords.y + off_y, color);

  if (color[3] <= 0.0f)
    return;

  if (options->difference > 0.0)
    {
      gfloat now[4];

      gegl_buffer_get (gimp_drawable_get_buffer (drawable),
                       GEGL_RECTANGLE (floor (coords.x), floor (coords.y), 1, 1),
                       1.0, format, now,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

      if (now[3] > 0.0f &&
          MAX (fabsf (now[0] - color[0]),
               MAX (fabsf (now[1] - color[1]),
                    fabsf (now[2] - color[2]))) * 100.0f < options->difference)
        return;
    }

  color[3] = 1.0f;

  n_dabs = 1 + (gint) (style->length * size / step);
  angle  = g_rand_double_range (art->rand, 0.0, 2.0 * G_PI);
  curl   = (g_rand_boolean (art->rand) ? 1.0 : -1.0) * style->curl * step / size;

  for (i = 0; i < n_dabs; i++)
    {
      GeglBuffer *paint_buffer;
      gint        paint_x, paint_y;
      gint        paint_width, paint_height;
      gdouble     x = coords.x + off_x;
      gdouble     y = coords.y + off_y;
      gdouble     dx, dy;

      paint_buffer = gimp_paint_core_get_paint_buffer (paint_core, drawable,
                                                       paint_options,
                                                       GIMP_LAYER_MODE_NORMAL,
                                                       &coords,
                                                       &paint_x, &paint_y,
                                                       &paint_width,
                                                       &paint_height);
      if (! paint_buffer)
        break;

      gegl_buffer_set_color_from_pixel (paint_buffer, NULL, color, format);

      gimp_brush_core_paste_canvas (GIMP_BRUSH_CORE (art), drawable, &coords,
                                    MIN (opacity, GIMP_OPACITY_OPAQUE),
                                    gimp_context_get_opacity (GIMP_CONTEXT (options)),
                                    GIMP_LAYER_MODE_NORMAL,
                                    gimp_paint_options_get_brush_mode (paint_options),
                                    paint_options->brush_force,
                                    GIMP_PAINT_INCREMENTAL);

      if (i + 1 == n_dabs)
        break;

      /*  go on along the edges, not across them  */
      dx = (get_history_light (core, format, x + reach, y) -
            get_history_light (core, format, x - reach, y));
      dy = (get_history_light (core, format, x, y + reach) -
            get_history_light (core, format, x, y - reach));

      if (style->curl == 0.0 && hypot (dx, dy) > 0.02)
        {
          gdouble along = atan2 (dx, -dy);

          if (cos (along - angle) < 0.0)
            along += G_PI;

          angle = along;
        }

      angle += curl + g_rand_double_range (art->rand, -1.0, 1.0) * style->loose;

      coords.x += cos (angle) * step;
      coords.y += sin (angle) * step;
    }
}

static void
gimp_art_history_paint (GimpPaintCore    *paint_core,
                        GList            *drawables,
                        GimpPaintOptions *paint_options,
                        GimpSymmetry     *sym,
                        GimpPaintState    paint_state,
                        guint32           time)
{
  GimpArtHistory     *art        = (GimpArtHistory *) paint_core;
  GimpRetouchCore    *core       = GIMP_RETOUCH_CORE (paint_core);
  GimpBrushCore      *brush_core = GIMP_BRUSH_CORE (paint_core);
  GimpPainterOptions *options    = GIMP_PAINTER_OPTIONS (paint_options);
  const StrokeStyle  *style      = &stroke_styles[options->style];
  GimpDrawable       *drawable;
  GimpImage          *image;
  GimpCoords          coords;
  gdouble             size;
  gdouble             fade_point;
  gdouble             opacity;
  gint                off_x, off_y;
  gint                n_strokes;
  gint                i, j;

  if (paint_state != GIMP_PAINT_STATE_MOTION)
    {
      GIMP_PAINT_CORE_CLASS (gimp_art_history_parent_class)->paint
        (paint_core, drawables, paint_options, sym, paint_state, time);
      return;
    }

  g_return_if_fail (g_list_length (drawables) == 1);

  size = MAX (paint_options->brush_size, 1.0);

  /*  each step covers a whole area, so there is no need for many of them  */
  if (! core->history ||
      paint_core->pixel_dist - art->last_dist < size * 0.5)
    return;

  art->last_dist = paint_core->pixel_dist;

  drawable = drawables->data;
  image    = gimp_item_get_image (GIMP_ITEM (drawable));

  fade_point = gimp_paint_options_get_fade (paint_options, image,
                                            paint_core->pixel_dist);

  gimp_item_get_offset (GIMP_ITEM (drawable), &off_x, &off_y);
  coords = *(gimp_symmetry_get_origin (sym));
  coords.x -= off_x;
  coords.y -= off_y;
  gimp_symmetry_set_origin (sym, drawable, &coords);

  opacity = gimp_dynamics_get_linear_value (brush_core->dynamics,
                                            GIMP_DYNAMICS_OUTPUT_OPACITY,
                                            &coords, paint_options,
                                            fade_point);
  if (opacity == 0.0)
    return;

  gimp_brush_core_eval_transform_dynamics (brush_core, image, paint_options,
                                           &coords);

  n_strokes = style->n_strokes *
              CLAMP (options->area / (3.0 * size), 1.0, 3.0);

  for (i = 0; i < gimp_symmetry_get_size (sym); i++)
    {
      gimp_brush_core_eval_transform_symmetry (brush_core, sym, i);

      for (j = 0; j < n_strokes; j++)
        {
          gdouble angle  = g_rand_double_range (art->rand, 0.0, 2.0 * G_PI);
          gdouble radius = sqrt (g_rand_double (art->rand)) * options->area / 2.0;

          coords    = *(gimp_symmetry_get_coords (sym, i));
          coords.x += cos (angle) * radius;
          coords.y += sin (angle) * radius;

          gimp_art_history_stroke (art, drawable, options, style, &coords,
                                   opacity, off_x, off_y);
        }
    }
}
