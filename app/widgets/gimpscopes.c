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
/* gimpscopes.c — Waveform, parade, vectorscope and histogram of the picture, as it
 *                is seen.
 *
 * exports: see gimpscopes.h
 * related: app/widgets/gimphistogrameditor.c — numbers, but only of one layer
 * rules:   Only calculated while it can be seen, and only after the picture was
 *          drawn: it must never make painting slower.
 *          Brightness and colors are those of Rec. 709, as in video programs.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | scopes | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "widgets-types.h"

#include "core/gimp.h"
#include "core/gimpimage.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"

#include "gimpaction.h"
#include "gimpdocked.h"
#include "gimpscopes.h"
#include "gimpsessioninfo-aux.h"

#include "gimp-intl.h"


/*  so many pixels in a row are looked at, all of them show nothing more  */
#define MAX_COLUMNS   640
#define MAX_ROWS      480

/*  after the last change of the picture  */
#define UPDATE_DELAY  160  /* ms */

#define MARGIN        6
#define BACKGROUND    0.055, 0.055, 0.065
#define LABEL_SIZE    9.0

/*  how far the most saturated colors are from the middle, a little more  */
#define VECTOR_LIMIT  0.56

/*  Skin of all people is close to this line, only darker or paler  */
#define SKIN_ANGLE    (123.0 * G_PI / 180.0)


struct _GimpScopes
{
  GimpImageEditor  parent_instance;

  Gimp            *gimp;
  GimpProjection  *projection;   /*  that of the image, no reference  */

  GimpScope        scope;
  guchar          *pixels;       /*  NULL without an image            */
  gint             n_columns;
  gint             n_rows;

  cairo_surface_t *surface;      /*  the last drawing                 */
  cairo_surface_t *side_surface; /*  the vectorscope next to it       */
  guint            update_id;

  GtkWidget       *buttons[GIMP_N_SCOPES];
  GtkWidget       *area;
  GtkWidget       *clipped;
  gboolean         updating;
};


struct _GimpScopesClass
{
  GimpImageEditorClass  parent_class;
};


static void   gimp_scopes_docked_iface_init (GimpDockedInterface *iface);
static void   gimp_scopes_dispose           (GObject             *object);
static void   gimp_scopes_set_image         (GimpImageEditor     *editor,
                                             GimpImage           *image);
static void   gimp_scopes_schedule          (GimpScopes          *scopes);


G_DEFINE_TYPE_WITH_CODE (GimpScopes, gimp_scopes, GIMP_TYPE_IMAGE_EDITOR,
                         G_IMPLEMENT_INTERFACE (GIMP_TYPE_DOCKED,
                                                gimp_scopes_docked_iface_init))

#define parent_class gimp_scopes_parent_class

static GimpDockedInterface *parent_docked_iface = NULL;

static const struct
{
  const gchar *title;
  const gchar *tooltip;
}
scope_texts[GIMP_N_SCOPES] =
{
  { N_("Waveform"),
    N_("How bright each part of the picture is, from left to right. What touches "
       "the top or the bottom has no detail left") },
  { N_("Parade"),
    N_("Red, green and blue next to each other. If one is higher in what should "
       "be gray, the picture has a tint of it") },
  { N_("Vector"),
    N_("Which colors there are, and how strong. The middle is gray, skin is "
       "close to the line") },
  { N_("Histogram"),
    N_("How many dark, middle and bright pixels there are") }
};


static void
gimp_scopes_class_init (GimpScopesClass *klass)
{
  GObjectClass         *object_class = G_OBJECT_CLASS (klass);
  GimpImageEditorClass *editor_class = GIMP_IMAGE_EDITOR_CLASS (klass);

  object_class->dispose   = gimp_scopes_dispose;

  editor_class->set_image = gimp_scopes_set_image;
}


/*  calculation  */

static inline void
get_vector (gdouble  r,
            gdouble  g,
            gdouble  b,
            gdouble *cb,
            gdouble *cr)
{
  gdouble luma = 0.2126 * r + 0.7152 * g + 0.0722 * b;

  *cb = (b - luma) / 1.8556;
  *cr = (r - luma) / 1.5748;
}

/*  Many pixels at one place are brighter, but one alone can still be seen  */
static inline gint
get_intensity (gfloat count,
               gfloat gain)
{
  return count > 0.0f ? (gint) (255.0f * (1.0f - expf (- count * gain))) : 0;
}

/*  Spreads @n values with gaps of @stride over @to_n places. What falls between
 *  two of them goes to both, or there would be a pattern of lines
 */
static void
spread (const gfloat *from,
        gint          n,
        gint          stride,
        gfloat       *to,
        gint          to_n,
        gint          to_stride)
{
  gfloat size = (gfloat) to_n / n;
  gint   i;

  for (i = 0; i < n; i++)
    {
      gfloat value = from[(gsize) i * stride];
      gfloat start = i * size;
      gfloat end   = start + size;
      gint   at;

      if (value == 0.0f)
        continue;

      for (at = (gint) start; at < to_n && at < end; at++)
        to[(gsize) at * to_stride] += value * (MIN (end, at + 1) - MAX (start, at)) / size;
    }
}

static void
render_waves (const guchar *pixels,
              gint          n_columns,
              gint          n_rows,
              guint32      *result,
              gint          width,
              gint          height,
              gboolean      parade)
{
  gfloat *raw    = g_new0 (gfloat, (gsize) 3 * n_columns * 256);
  gfloat *rows   = g_new0 (gfloat, (gsize) 3 * n_columns * height);
  gfloat *counts = g_new0 (gfloat, (gsize) 3 * width * height);
  gint    panel  = parade ? width / 3 : width;
  gfloat  gain   = 9.0f * panel * height / ((gfloat) n_columns * n_rows * 60.0f);
  gint    x, y, c;
  gsize   i;

  for (y = 0; y < n_rows; y++)
    for (x = 0; x < n_columns; x++)
      {
        const guchar *p = pixels + 4 * ((gsize) y * n_columns + x);

        if (p[3] >= 128)
          for (c = 0; c < 3; c++)
            raw[3 * ((gsize) (255 - p[c]) * n_columns + x) + c] += 1.0f;
      }

  for (x = 0; x < 3 * n_columns; x++)
    spread (raw + x, 256, 3 * n_columns, rows + x, height, 3 * n_columns);

  for (y = 0; y < height; y++)
    for (c = 0; c < 3; c++)
      spread (rows + 3 * (gsize) y * n_columns + c, n_columns, 3,
              counts + 3 * ((gsize) y * width + (parade ? c * panel : 0)) + c,
              panel, 3);

  g_free (raw);
  g_free (rows);

  for (i = 0; i < (gsize) width * height; i++)
    {
      gint r = get_intensity (counts[3 * i + 0], gain);
      gint g = get_intensity (counts[3 * i + 1], gain);
      gint b = get_intensity (counts[3 * i + 2], gain);

      if (parade)
        {
          /*  pure blue can hardly be seen on black  */
          gint most = MAX (r, MAX (g, b));

          r = MAX (r, most * 70 / 255);
          g = MAX (g, most * (b == most ? 120 : 70) / 255);
          b = MAX (b, most * 70 / 255);
        }

      result[i] = r << 16 | g << 8 | b;
    }

  g_free (counts);
}

static void
render_vectors (const guchar *pixels,
                gint          n_columns,
                gint          n_rows,
                guint32      *result,
                gint          width,
                gint          height)
{
  gfloat  *counts = g_new0 (gfloat, (gsize) width * height);
  gdouble  radius = MIN (width, height) / 2.0;
  gdouble  scale  = radius / VECTOR_LIMIT;
  gfloat   gain   = 14.0f * radius * radius / ((gfloat) n_columns * n_rows * 60.0f);
  gint     x, y;
  gsize    i;

  for (i = 0; i < (gsize) n_columns * n_rows; i++)
    {
      const guchar *p = pixels + 4 * i;
      gdouble       cb, cr;

      if (p[3] < 128)
        continue;

      get_vector (p[0] / 255.0, p[1] / 255.0, p[2] / 255.0, &cb, &cr);

      x = (gint) (width  / 2.0 + cb * scale);
      y = (gint) (height / 2.0 - cr * scale);

      if (x >= 0 && x < width && y >= 0 && y < height)
        counts[(gsize) y * width + x] += 1.0f;
    }

  /*  each place in its own color  */
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      {
        gint    value = get_intensity (counts[(gsize) y * width + x], gain);
        gdouble cb, cr, r, g, b;

        if (! value)
          {
            result[(gsize) y * width + x] = 0;
            continue;
          }

        cb = (x - width  / 2.0) / scale;
        cr = (height / 2.0 - y) / scale;
        r  = 0.62 + 1.5748 * cr;
        g  = 0.62 - 0.1873 * cb - 0.4681 * cr;
        b  = 0.62 + 1.8556 * cb;

        value = MAX (value, 105);

        result[(gsize) y * width + x] =
          (guint32) (CLAMP (r, 0.12, 1.0) * value) << 16 |
          (guint32) (CLAMP (g, 0.12, 1.0) * value) << 8  |
          (guint32) (CLAMP (b, 0.12, 1.0) * value);
      }

  g_free (counts);
}

static void
render_histogram (const guchar *pixels,
                  gint          n_columns,
                  gint          n_rows,
                  guint32      *result,
                  gint          width,
                  gint          height)
{
  gdouble values[3][256] = { { 0.0, }, };
  gdouble most           = 1.0;
  gint    x, y, c, v;
  gsize   i;

  for (i = 0; i < (gsize) n_columns * n_rows; i++)
    if (pixels[4 * i + 3] >= 128)
      for (c = 0; c < 3; c++)
        values[c][pixels[4 * i + c]]++;

  /*  a white sky must not press all the rest flat  */
  for (c = 0; c < 3; c++)
    for (v = 1; v < 255; v++)
      most = MAX (most, (values[c][v - 1] * (v > 1) + 2.0 * values[c][v] +
                         values[c][v + 1] * (v < 254)) / 4.0);

  for (x = 0; x < width; x++)
    {
      gdouble at = x * 255.0 / MAX (1, width - 1);
      gint    top[3];

      v = (gint) at;

      for (c = 0; c < 3; c++)
        {
          gdouble value = values[c][v] + (values[c][MIN (v + 1, 255)] - values[c][v]) * (at - v);

          top[c] = height - (gint) (MIN (1.0, sqrt (value / most)) * (height - 2));
        }

      for (y = 0; y < height; y++)
        {
          guint32 pixel = 0;

          for (c = 0; c < 3; c++)
            {
              gint shift = 16 - 8 * c;

              if (y >= top[c])
                pixel |= (guint32) (y == top[c] ? 255 : 150) << shift;
              else
                pixel |= (guint32) 0 << shift;
            }

          result[(gsize) y * width + x] = pixel;
        }
    }
}

void
gimp_scopes_render (GimpScope     scope,
                    const guchar *pixels,
                    gint          n_columns,
                    gint          n_rows,
                    guint32      *result,
                    gint          width,
                    gint          height)
{
  g_return_if_fail (pixels != NULL && n_columns > 0 && n_rows > 0);
  g_return_if_fail (result != NULL && width >= 3 && height >= 2);

  switch (scope)
    {
    case GIMP_SCOPE_VECTORSCOPE:
      render_vectors (pixels, n_columns, n_rows, result, width, height);
      break;

    case GIMP_SCOPE_HISTOGRAM:
      render_histogram (pixels, n_columns, n_rows, result, width, height);
      break;

    default:
      memset (result, 0, sizeof (guint32) * width * height);
      render_waves (pixels, n_columns, n_rows, result, width, height,
                    scope == GIMP_SCOPE_PARADE);
      break;
    }
}


/*  drawing  */

static void
draw_text (cairo_t     *cr,
           const gchar *text,
           gdouble      x,
           gdouble      y)
{
  cairo_text_extents_t extents;

  cairo_text_extents (cr, text, &extents);
  cairo_move_to (cr, x - extents.width / 2.0 - extents.x_bearing,
                 y - extents.height / 2.0 - extents.y_bearing);
  cairo_show_text (cr, text);
}

static void
draw_vector_lines (cairo_t *cr,
                   gint     width,
                   gint     height)
{
  static const struct
  {
    const gchar *name;
    gdouble      color[3];
  }
  targets[] =
  {
    { "R",  { 1, 0, 0 } }, { "Yl", { 1, 1, 0 } }, { "G",  { 0, 1, 0 } },
    { "Cy", { 0, 1, 1 } }, { "B",  { 0, 0, 1 } }, { "Mg", { 1, 0, 1 } }
  };

  gdouble radius = MIN (width, height) / 2.0;
  gdouble scale  = radius / VECTOR_LIMIT;
  gdouble x      = width  / 2.0;
  gdouble y      = height / 2.0;
  gint    i;

  cairo_set_source_rgba (cr, 1, 1, 1, 0.20);

  for (i = 1; i <= 4; i++)
    {
      cairo_new_sub_path (cr);
      cairo_arc (cr, x, y, (radius - 1.0) * i / 4.0, 0.0, 2.0 * G_PI);
      cairo_stroke (cr);
    }

  cairo_move_to (cr, x - radius, y);
  cairo_line_to (cr, x + radius, y);
  cairo_move_to (cr, x, y - radius);
  cairo_line_to (cr, x, y + radius);
  cairo_stroke (cr);

  cairo_set_source_rgba (cr, 1.0, 0.78, 0.62, 0.75);
  cairo_move_to (cr, x, y);
  cairo_line_to (cr, x + radius * cos (SKIN_ANGLE), y - radius * sin (SKIN_ANGLE));
  cairo_stroke (cr);

  for (i = 0; i < G_N_ELEMENTS (targets); i++)
    {
      const gdouble *color = targets[i].color;
      gdouble        cb, c;

      /*  as strong as in the usual test picture, 75%  */
      get_vector (0.75 * color[0], 0.75 * color[1], 0.75 * color[2], &cb, &c);

      cairo_set_source_rgba (cr, 0.45 + 0.55 * color[0], 0.45 + 0.55 * color[1],
                             0.45 + 0.55 * color[2], 0.9);
      cairo_rectangle (cr, x + cb * scale - 4.0, y - c * scale - 4.0, 8.0, 8.0);
      cairo_stroke (cr);
      draw_text (cr, targets[i].name, x + cb * scale * 1.26, y - c * scale * 1.26);
    }
}

static void
draw_level_lines (cairo_t   *cr,
                  gint       width,
                  gint       height,
                  GimpScope  scope)
{
  gint i;

  for (i = 0; i <= 4; i++)
    {
      gchar text[8];

      cairo_set_source_rgba (cr, 1, 1, 1, i % 4 == 0 ? 0.36 : 0.18);

      if (scope == GIMP_SCOPE_HISTOGRAM)
        {
          gdouble x = 0.5 + rint ((width - 1) * i / 4.0);

          cairo_move_to (cr, x, 0);
          cairo_line_to (cr, x, height);
          cairo_stroke (cr);
          continue;
        }

      cairo_move_to (cr, 0,     0.5 + rint ((height - 1) * i / 4.0));
      cairo_line_to (cr, width, 0.5 + rint ((height - 1) * i / 4.0));
      cairo_stroke (cr);

      g_snprintf (text, sizeof (text), "%d", 100 - 25 * i);
      cairo_set_source_rgba (cr, 1, 1, 1, 0.6);
      draw_text (cr, text, 12.0,
                 CLAMP ((height - 1) * i / 4.0, 7.0, height - 7.0) +
                 (i > 0 && i < 4 ? -6.0 : 0.0));
    }

  if (scope == GIMP_SCOPE_PARADE)
    for (i = 1; i < 3; i++)
      {
        cairo_set_source_rgba (cr, 1, 1, 1, 0.18);
        cairo_move_to (cr, 0.5 + width * i / 3, 0);
        cairo_line_to (cr, 0.5 + width * i / 3, height);
        cairo_stroke (cr);
      }
}

static void
draw_scope (GimpScopes       *scopes,
            cairo_t          *cr,
            GimpScope         scope,
            cairo_surface_t **surface,
            gint              x,
            gint              y,
            gint              width,
            gint              height)
{
  cairo_save (cr);
  cairo_translate (cr, x, y);

  if (scopes->pixels)
    {
      if (*surface &&
          (cairo_image_surface_get_width  (*surface) != width ||
           cairo_image_surface_get_height (*surface) != height))
        g_clear_pointer (surface, cairo_surface_destroy);

      if (! *surface)
        {
          /*  the rows of this format have no gaps  */
          *surface = cairo_image_surface_create (CAIRO_FORMAT_RGB24, width, height);
          cairo_surface_flush (*surface);
          gimp_scopes_render (scope,
                              scopes->pixels, scopes->n_columns, scopes->n_rows,
                              (guint32 *) cairo_image_surface_get_data (*surface),
                              width, height);
          cairo_surface_mark_dirty (*surface);
        }

      cairo_set_operator (cr, CAIRO_OPERATOR_ADD);
      cairo_set_source_surface (cr, *surface, 0, 0);
      cairo_paint (cr);
      cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
    }

  cairo_set_line_width (cr, 1.0);
  cairo_set_font_size (cr, LABEL_SIZE);

  if (scope == GIMP_SCOPE_VECTORSCOPE)
    draw_vector_lines (cr, width, height);
  else
    draw_level_lines (cr, width, height, scope);

  cairo_restore (cr);
}

static void
draw_hint (GtkWidget *area,
           cairo_t   *cr,
           gint       width,
           gint       height)
{
  PangoLayout *layout;
  gint         text_width, text_height;

  layout = gtk_widget_create_pango_layout (area,
                                           _("Open a picture to see its light and colors"));
  pango_layout_set_width (layout, MAX (60, width - 60) * PANGO_SCALE);
  pango_layout_set_alignment (layout, PANGO_ALIGN_CENTER);
  pango_layout_get_pixel_size (layout, &text_width, &text_height);

  cairo_set_source_rgb (cr, BACKGROUND);
  cairo_rectangle (cr, MARGIN + (width - text_width) / 2 - 6,
                   MARGIN + (height - text_height) / 2 - 4,
                   text_width + 12, text_height + 8);
  cairo_fill (cr);

  cairo_set_source_rgba (cr, 1, 1, 1, 0.62);
  cairo_move_to (cr, MARGIN + (width - MAX (60, width - 60)) / 2,
                 MARGIN + (height - text_height) / 2);
  pango_cairo_show_layout (cr, layout);
  g_object_unref (layout);
}

static gboolean
gimp_scopes_draw (GtkWidget  *area,
                  cairo_t    *cr,
                  GimpScopes *scopes)
{
  gint width  = gtk_widget_get_allocated_width  (area) - 2 * MARGIN;
  gint height = gtk_widget_get_allocated_height (area) - 2 * MARGIN;
  gint main_width;

  if (width < 40 || height < 40)
    return TRUE;

  cairo_set_source_rgb (cr, BACKGROUND);
  cairo_paint (cr);

  main_width = width;

  /*  Where there is room, light and colors can be seen together  */
  if (scopes->scope != GIMP_SCOPE_VECTORSCOPE && width >= 1.8 * height)
    {
      main_width -= height + 2 * MARGIN;
      draw_scope (scopes, cr, GIMP_SCOPE_VECTORSCOPE, &scopes->side_surface,
                  MARGIN + width - height, MARGIN, height, height);
    }

  draw_scope (scopes, cr, scopes->scope, &scopes->surface,
              MARGIN, MARGIN, main_width, height);

  if (! scopes->pixels)
    draw_hint (area, cr, main_width, height);

  return TRUE;
}


/*  the picture  */

static void
gimp_scopes_show_clipped (GimpScopes *scopes)
{
  gint   dark   = 0;
  gint   bright = 0;
  gint   n      = 0;
  gchar *text;
  gsize  i;

  if (! scopes->pixels)
    {
      gtk_label_set_text (GTK_LABEL (scopes->clipped), NULL);
      return;
    }

  for (i = 0; i < (gsize) scopes->n_columns * scopes->n_rows; i++)
    {
      const guchar *p = scopes->pixels + 4 * i;

      if (p[3] < 128)
        continue;

      n++;
      if (MAX (p[0], MAX (p[1], p[2])) <= 1)
        dark++;
      else if (MIN (p[0], MIN (p[1], p[2])) >= 254)
        bright++;
    }

  text = g_strdup_printf (_("Black %.1f%%   White %.1f%%"),
                          100.0 * dark / MAX (1, n), 100.0 * bright / MAX (1, n));
  gtk_label_set_text (GTK_LABEL (scopes->clipped), text);
  g_free (text);
}

static void
gimp_scopes_look (GimpScopes *scopes)
{
  GimpImage *image = GIMP_IMAGE_EDITOR (scopes)->image;

  g_clear_pointer (&scopes->pixels,       g_free);
  g_clear_pointer (&scopes->surface,      cairo_surface_destroy);
  g_clear_pointer (&scopes->side_surface, cairo_surface_destroy);

  if (image)
    {
      GeglBuffer *buffer = gimp_pickable_get_buffer (GIMP_PICKABLE (scopes->projection));
      gint        width  = gimp_image_get_width  (image);
      gint        height = gimp_image_get_height (image);
      gdouble     scale;

      scale = MIN (1.0, MIN ((gdouble) MAX_COLUMNS / width,
                             (gdouble) MAX_ROWS    / height));

      scopes->n_columns = MAX (1, (gint) (width  * scale));
      scopes->n_rows    = MAX (1, (gint) (height * scale));
      scopes->pixels    = g_new (guchar,
                                 (gsize) 4 * scopes->n_columns * scopes->n_rows);

      gegl_buffer_get (buffer,
                       GEGL_RECTANGLE (0, 0, scopes->n_columns, scopes->n_rows),
                       scale, babl_format ("R'G'B'A u8"), scopes->pixels,
                       GEGL_AUTO_ROWSTRIDE,
                       GEGL_ABYSS_CLAMP | GEGL_BUFFER_FILTER_NEAREST);
    }

  gimp_scopes_show_clipped (scopes);
  gtk_widget_queue_draw (scopes->area);
}

static gboolean
gimp_scopes_timeout (gpointer data)
{
  GimpScopes *scopes = data;

  scopes->update_id = 0;

  if (gtk_widget_get_mapped (scopes->area))
    gimp_scopes_look (scopes);

  return G_SOURCE_REMOVE;
}

/*  Each part of the picture that was drawn moves it further away  */
static void
gimp_scopes_schedule (GimpScopes *scopes)
{
  g_clear_handle_id (&scopes->update_id, g_source_remove);

  if (gtk_widget_get_mapped (scopes->area))
    scopes->update_id = g_timeout_add_full (G_PRIORITY_LOW, UPDATE_DELAY,
                                            gimp_scopes_timeout, scopes, NULL);
}

static void
gimp_scopes_set_image (GimpImageEditor *editor,
                       GimpImage       *image)
{
  GimpScopes *scopes = GIMP_SCOPES (editor);

  if (scopes->projection)
    {
      g_signal_handlers_disconnect_by_func (scopes->projection,
                                            gimp_scopes_schedule, scopes);
      scopes->projection = NULL;
    }

  GIMP_IMAGE_EDITOR_CLASS (parent_class)->set_image (editor, image);

  if (image)
    {
      scopes->projection = gimp_image_get_projection (image);
      g_signal_connect_object (scopes->projection, "update",
                               G_CALLBACK (gimp_scopes_schedule),
                               scopes, G_CONNECT_SWAPPED);
    }

  if (! scopes->area)
    return;

  if (image)
    gimp_scopes_schedule (scopes);
  else
    gimp_scopes_look (scopes);
}


/*  the panel  */

static void
gimp_scopes_choose (GimpScopes *scopes,
                    GimpScope   scope)
{
  scopes->scope = scope;

  scopes->updating = TRUE;
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (scopes->buttons[scope]), TRUE);
  scopes->updating = FALSE;

  g_clear_pointer (&scopes->surface, cairo_surface_destroy);
  gtk_widget_queue_draw (scopes->area);
}

static void
gimp_scopes_button_toggled (GtkToggleButton *button,
                            GimpScopes      *scopes)
{
  gint i;

  if (scopes->updating || ! gtk_toggle_button_get_active (button))
    return;

  for (i = 0; i < GIMP_N_SCOPES; i++)
    if (scopes->buttons[i] == GTK_WIDGET (button))
      gimp_scopes_choose (scopes, i);
}

/*  What helps when the scope shows that something is wrong  */
static void
gimp_scopes_add_action (GimpScopes  *scopes,
                        GtkWidget   *row,
                        const gchar *name,
                        const gchar *text)
{
  GAction   *action = g_action_map_lookup_action (G_ACTION_MAP (scopes->gimp->app),
                                                  name);
  GtkWidget *button;

  if (! GIMP_IS_ACTION (action))
    return;

  button = gtk_button_new_with_label (text);
  gtk_widget_set_tooltip_text (button, gimp_action_get_tooltip (GIMP_ACTION (action)));
  gtk_widget_set_focus_on_click (button, FALSE);
  g_signal_connect_swapped (button, "clicked",
                            G_CALLBACK (gimp_action_activate), action);
  g_object_bind_property (action, "sensitive", button, "sensitive",
                          G_BINDING_SYNC_CREATE);
  gtk_box_pack_end (GTK_BOX (row), button, FALSE, FALSE, 0);
}

static void
gimp_scopes_init (GimpScopes *scopes)
{
}

static void
gimp_scopes_dispose (GObject *object)
{
  GimpScopes *scopes = GIMP_SCOPES (object);

  g_clear_handle_id (&scopes->update_id, g_source_remove);

  G_OBJECT_CLASS (parent_class)->dispose (object);

  g_clear_pointer (&scopes->pixels,       g_free);
  g_clear_pointer (&scopes->surface,      cairo_surface_destroy);
  g_clear_pointer (&scopes->side_surface, cairo_surface_destroy);
}

static void
gimp_scopes_set_aux_info (GimpDocked *docked,
                          GList      *aux_info)
{
  GimpScopes *scopes = GIMP_SCOPES (docked);
  GList      *list;

  parent_docked_iface->set_aux_info (docked, aux_info);

  for (list = aux_info; list; list = g_list_next (list))
    {
      GimpSessionInfoAux *aux = list->data;

      if (! strcmp (aux->name, "scope"))
        gimp_scopes_choose (scopes, CLAMP (g_ascii_strtoll (aux->value, NULL, 10),
                                           0, GIMP_N_SCOPES - 1));
    }
}

static GList *
gimp_scopes_get_aux_info (GimpDocked *docked)
{
  GimpScopes *scopes = GIMP_SCOPES (docked);
  gchar       value[8];

  g_snprintf (value, sizeof (value), "%d", scopes->scope);

  return g_list_append (parent_docked_iface->get_aux_info (docked),
                        gimp_session_info_aux_new ("scope", value));
}

static void
gimp_scopes_docked_iface_init (GimpDockedInterface *iface)
{
  parent_docked_iface = g_type_interface_peek_parent (iface);

  if (! parent_docked_iface)
    parent_docked_iface = g_type_default_interface_peek (GIMP_TYPE_DOCKED);

  iface->set_aux_info = gimp_scopes_set_aux_info;
  iface->get_aux_info = gimp_scopes_get_aux_info;
}


/*  public functions  */

GtkWidget *
gimp_scopes_new (Gimp *gimp)
{
  GimpScopes *scopes;
  GtkWidget  *row;
  gint        i;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  scopes = g_object_new (GIMP_TYPE_SCOPES, NULL);
  scopes->gimp = gimp;

  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_set_homogeneous (GTK_BOX (row), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (row), "linked");
  gtk_style_context_add_class (gtk_widget_get_style_context (row), "scope-choice");
  gtk_box_pack_start (GTK_BOX (scopes), row, FALSE, FALSE, 0);

  for (i = 0; i < GIMP_N_SCOPES; i++)
    {
      GtkWidget *button;

      button = gtk_radio_button_new_with_label_from_widget (i > 0 ? GTK_RADIO_BUTTON (scopes->buttons[0]) : NULL,
                                                            gettext (scope_texts[i].title));
      gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (button), FALSE);
      gtk_widget_set_tooltip_text (button, gettext (scope_texts[i].tooltip));
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_box_pack_start (GTK_BOX (row), button, TRUE, TRUE, 0);

      scopes->buttons[i] = button;
      g_signal_connect (button, "toggled",
                        G_CALLBACK (gimp_scopes_button_toggled),
                        scopes);
    }
  gtk_widget_show_all (row);

  scopes->area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (scopes->area, 120, 110);
  gtk_box_pack_start (GTK_BOX (scopes), scopes->area, TRUE, TRUE, 0);
  gtk_widget_show (scopes->area);

  g_signal_connect (scopes->area, "draw",
                    G_CALLBACK (gimp_scopes_draw),
                    scopes);
  g_signal_connect_object (scopes->area, "map",
                           G_CALLBACK (gimp_scopes_schedule),
                           scopes, G_CONNECT_SWAPPED | G_CONNECT_AFTER);

  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_style_context_add_class (gtk_widget_get_style_context (row), "scope-choice");
  gtk_box_pack_start (GTK_BOX (scopes), row, FALSE, FALSE, 0);

  scopes->clipped = gtk_label_new (NULL);
  gtk_label_set_ellipsize (GTK_LABEL (scopes->clipped), PANGO_ELLIPSIZE_END);
  gtk_label_set_xalign (GTK_LABEL (scopes->clipped), 0.0);
  gtk_widget_set_tooltip_text (scopes->clipped,
                               _("How much of the picture has no detail left"));
  gtk_box_pack_start (GTK_BOX (row), scopes->clipped, TRUE, TRUE, 4);

  gimp_scopes_add_action (scopes, row, "layers-adjustment-color-warper",
                          _("Color Warper"));
  gimp_scopes_add_action (scopes, row, "layers-adjustment-curves", _("Curves"));
  gtk_widget_show_all (row);

  gimp_scopes_show_clipped (scopes);

  return GTK_WIDGET (scopes);
}
