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

/* gimpfontmatch.c — Finds the font of letters in a picture, in a moment.
 *
 * exports: gimp_font_matcher_new(), gimp_font_matcher_free(),
 *          gimp_font_matcher_find(), gimp_font_matcher_write()
 * used_by: app/core/gimpimage-editable.c
 * rules:   each entry is only touched by one thread at a time; what belongs to the
 *          library needs its lock
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | fast-studio | created
 */

#include "config.h"

#include <math.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <hb.h>
#include <hb-ft.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "text-types.h"

#include "core/gimpcontainer.h"

#include "gimpfont.h"
#include "gimpfontmatch.h"


#define MATCH_HEIGHT 40     /*  pixels, to compare letters  */
#define MATCH_WIDTH  640
#define MAX_WRONG    0.35   /*  how much wider or narrower, as a logarithm  */
#define MAX_THREADS  6


typedef enum
{
  MOVE,
  LINE,
  CURVE,
  CLOSE
} Step;

typedef struct
{
  Step   step;
  gint   letter;    /*  which one it belongs to, for the space between them  */
  gfloat p[6];
} Stroke;

typedef struct
{
  GimpFont  *font;
  gchar     *file;
  gint       index;
  gboolean   alias;    /*  "Sans-serif" and the like, for another font  */

  FT_Face    face;
  gboolean   failed;

  /*  the outlines of the last text, in a font of the size 1.0. Down is positive  */
  gchar     *string;
  GArray    *strokes;
  gint       n_letters;
  gdouble    x1, y1, x2, y2;
} Entry;

struct _GimpFontMatcher
{
  FT_Library  library;
  GMutex      lock;
  GArray     *entries;
};

typedef struct
{
  GimpFontMatcher *matcher;
  const gchar     *string;
  const gfloat    *letters;
  gint             width;
  gdouble          ratio;
  gdouble         *scores;
  gint             next;
} Search;


/*  private functions  */

static void
entry_forget (Entry *entry)
{
  g_clear_pointer (&entry->string,  g_free);
  g_clear_pointer (&entry->strokes, g_array_unref);
}

static void
add_stroke (Entry        *entry,
            Step          step,
            const gfloat *points,
            gint          n)
{
  Stroke stroke = { step, entry->n_letters, { 0.0f, } };
  gint   i;

  for (i = 0; i < 2 * n; i++)
    stroke.p[i] = points[i];

  g_array_append_val (entry->strokes, stroke);
}

typedef struct
{
  Entry   *entry;
  gdouble  x, y, scale;
  gfloat   last[2];
  gboolean open;
} Pen;

static void
pen_at (const Pen       *pen,
        const FT_Vector *v,
        gfloat          *p)
{
  p[0] = (pen->x + v->x) * pen->scale;
  p[1] = - (pen->y + v->y) * pen->scale;
}

static int
pen_move (const FT_Vector *to,
          void            *data)
{
  Pen *pen = data;

  if (pen->open)
    add_stroke (pen->entry, CLOSE, NULL, 0);

  pen_at (pen, to, pen->last);
  add_stroke (pen->entry, MOVE, pen->last, 1);
  pen->open = TRUE;

  return 0;
}

static int
pen_line (const FT_Vector *to,
          void            *data)
{
  Pen *pen = data;

  pen_at (pen, to, pen->last);
  add_stroke (pen->entry, LINE, pen->last, 1);

  return 0;
}

static int
pen_conic (const FT_Vector *control,
           const FT_Vector *to,
           void            *data)
{
  Pen    *pen = data;
  gfloat  c[2], t[2], p[6];
  gint    i;

  pen_at (pen, control, c);
  pen_at (pen, to, t);

  for (i = 0; i < 2; i++)
    {
      p[i]     = pen->last[i] + (c[i] - pen->last[i]) * 2.0f / 3.0f;
      p[2 + i] = t[i]         + (c[i] - t[i])         * 2.0f / 3.0f;
      p[4 + i] = t[i];
      pen->last[i] = t[i];
    }

  add_stroke (pen->entry, CURVE, p, 3);

  return 0;
}

static int
pen_cubic (const FT_Vector *a,
           const FT_Vector *b,
           const FT_Vector *to,
           void            *data)
{
  Pen    *pen = data;
  gfloat  p[6];

  pen_at (pen, a,  p);
  pen_at (pen, b,  p + 2);
  pen_at (pen, to, p + 4);
  pen->last[0] = p[4];
  pen->last[1] = p[5];

  add_stroke (pen->entry, CURVE, p, 3);

  return 0;
}

/*  Gets the outlines of the text. FALSE if the font has not all of the letters  */
static gboolean
entry_shape (GimpFontMatcher *matcher,
             Entry           *entry,
             const gchar     *string)
{
  static const FT_Outline_Funcs funcs = { pen_move, pen_line, pen_conic,
                                          pen_cubic, 0, 0 };
  hb_buffer_t         *buffer;
  hb_font_t           *font;
  hb_glyph_info_t     *infos;
  hb_glyph_position_t *places;
  guint                n, i;
  gdouble              x = 0.0;
  gdouble              y = 0.0;
  gboolean             complete = TRUE;

  if (entry->failed)
    return FALSE;

  if (! g_strcmp0 (entry->string, string))
    return entry->strokes->len > 0;

  if (! entry->face)
    {
      gboolean opened;

      g_mutex_lock (&matcher->lock);
      opened = ! FT_New_Face (matcher->library, entry->file, entry->index,
                              &entry->face);
      g_mutex_unlock (&matcher->lock);

      /*  letters that are only pixels have no outlines  */
      if (! opened || ! FT_IS_SCALABLE (entry->face) ||
          FT_Set_Char_Size (entry->face, entry->face->units_per_EM * 64, 0, 72, 72))
        {
          entry->failed = TRUE;
          return FALSE;
        }
    }

  entry_forget (entry);
  entry->string    = g_strdup (string);
  entry->strokes   = g_array_new (FALSE, FALSE, sizeof (Stroke));
  entry->n_letters = 0;

  font = hb_ft_font_create_referenced (entry->face);
  hb_ft_font_set_load_flags (font, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP);

  buffer = hb_buffer_create ();
  hb_buffer_add_utf8 (buffer, string, -1, 0, -1);
  hb_buffer_guess_segment_properties (buffer);
  hb_shape (font, buffer, NULL, 0);

  infos  = hb_buffer_get_glyph_infos     (buffer, &n);
  places = hb_buffer_get_glyph_positions (buffer, &n);

  for (i = 0; i < n && complete; i++)
    {
      Pen pen = { entry, x + places[i].x_offset, y + places[i].y_offset,
                  1.0 / (64.0 * entry->face->units_per_EM), { 0.0f, 0.0f }, FALSE };

      if (infos[i].codepoint == 0 ||
          FT_Load_Glyph (entry->face, infos[i].codepoint,
                         FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP) ||
          entry->face->glyph->format != FT_GLYPH_FORMAT_OUTLINE)
        {
          complete = FALSE;
          break;
        }

      FT_Outline_Decompose (&entry->face->glyph->outline, &funcs, &pen);
      if (pen.open)
        add_stroke (entry, CLOSE, NULL, 0);

      x += places[i].x_advance;
      y += places[i].y_advance;
      entry->n_letters++;
    }

  hb_buffer_destroy (buffer);
  hb_font_destroy (font);

  if (! complete)
    g_array_set_size (entry->strokes, 0);

  return entry->strokes->len > 0;
}

static void
entry_draw (const Entry *entry,
            cairo_t     *cr,
            gdouble      space)   /*  in a font of the size 1.0  */
{
  gint i;

  for (i = 0; i < entry->strokes->len; i++)
    {
      const Stroke *s = &g_array_index (entry->strokes, Stroke, i);
      gdouble       x = s->letter * space;

      switch (s->step)
        {
        case MOVE:
          cairo_move_to (cr, x + s->p[0], s->p[1]);
          break;
        case LINE:
          cairo_line_to (cr, x + s->p[0], s->p[1]);
          break;
        case CURVE:
          cairo_curve_to (cr, x + s->p[0], s->p[1], x + s->p[2], s->p[3],
                          x + s->p[4], s->p[5]);
          break;
        case CLOSE:
          cairo_close_path (cr);
          break;
        }
    }
}

/*  1 is the same, less is worse  */
static gdouble
entry_compare (GimpFontMatcher *matcher,
               Entry           *entry,
               const Search    *search)
{
  cairo_surface_t *surface;
  cairo_t         *cr;
  const guchar    *data;
  gint             stride;
  gdouble          x1, y1, x2, y2;
  gdouble          wrong;
  gint             both = 0;
  gint             any  = 0;
  gint             x, y;

  if (! entry_shape (matcher, entry, search->string))
    return -1.0;

  surface = cairo_image_surface_create (CAIRO_FORMAT_A8,
                                        search->width, MATCH_HEIGHT);
  cr      = cairo_create (surface);

  /*  cairo measures in steps of 1/256  */
  cairo_scale (cr, MATCH_HEIGHT, MATCH_HEIGHT);
  entry_draw (entry, cr, 0.0);
  cairo_path_extents (cr, &x1, &y1, &x2, &y2);

  if (x2 - x1 < 1e-3 || y2 - y1 < 1e-3 ||
      (wrong = fabs (log ((x2 - x1) / (y2 - y1) / search->ratio))) >= MAX_WRONG)
    {
      cairo_destroy (cr);
      cairo_surface_destroy (surface);
      return -1.0;
    }

  /*  as large as the letters in the picture, in both directions  */
  cairo_new_path (cr);
  cairo_identity_matrix (cr);
  cairo_scale (cr, search->width / (x2 - x1), MATCH_HEIGHT / (y2 - y1));
  cairo_translate (cr, -x1, -y1);
  entry_draw (entry, cr, 0.0);
  cairo_fill (cr);
  cairo_destroy (cr);
  cairo_surface_flush (surface);

  data   = cairo_image_surface_get_data (surface);
  stride = cairo_image_surface_get_stride (surface);

  for (y = 0; y < MATCH_HEIGHT; y++)
    for (x = 0; x < search->width; x++)
      {
        gint a = data[y * stride + x];
        gint b = search->letters[y * search->width + x] * 255.0f;

        both += MIN (a, b);
        any  += MAX (a, b);
      }

  cairo_surface_destroy (surface);

  return (gdouble) both / MAX (any, 1) - 0.8 * wrong;
}

static gpointer
search_thread (gpointer data)
{
  Search *search = data;
  gint    i;

  while ((i = g_atomic_int_add (&search->next, 1)) < search->matcher->entries->len)
    search->scores[i] =
      entry_compare (search->matcher,
                     &g_array_index (search->matcher->entries, Entry, i), search);

  return NULL;
}

/*  Makes them @width wide and MATCH_HEIGHT high  */
static gfloat *
resize_letters (const gfloat        *mask,
                gint                 mask_width,
                const GeglRectangle *rect,
                gint                 width)
{
  gfloat *letters = g_new (gfloat, (gsize) width * MATCH_HEIGHT);
  gint    x, y, i, j;

  for (y = 0; y < MATCH_HEIGHT; y++)
    for (x = 0; x < width; x++)
      {
        gdouble left   = (gdouble) x       * rect->width  / width;
        gdouble right  = (gdouble) (x + 1) * rect->width  / width;
        gdouble top    = (gdouble) y       * rect->height / MATCH_HEIGHT;
        gdouble bottom = (gdouble) (y + 1) * rect->height / MATCH_HEIGHT;
        gdouble sum    = 0.0;

        for (j = top; j < bottom && j < rect->height; j++)
          for (i = left; i < right && i < rect->width; i++)
            sum += (mask[(gsize) (rect->y + j) * mask_width + rect->x + i] *
                    (MIN (right,  i + 1.0) - MAX (left, (gdouble) i)) *
                    (MIN (bottom, j + 1.0) - MAX (top,  (gdouble) j)));

        letters[y * width + x] = sum / ((right - left) * (bottom - top));
      }

  return letters;
}


/*  public functions  */

GimpFontMatcher *
gimp_font_matcher_new (GimpContainer *fonts,
                       const gchar   *folder)
{
  GimpFontMatcher *matcher;
  FT_Library       library;
  gint             i;

  g_return_val_if_fail (GIMP_IS_CONTAINER (fonts), NULL);

  if (FT_Init_FreeType (&library))
    return NULL;

  matcher = g_new0 (GimpFontMatcher, 1);
  matcher->library = library;
  matcher->entries = g_array_new (FALSE, TRUE, sizeof (Entry));
  g_mutex_init (&matcher->lock);

  for (i = 0; i < gimp_container_get_n_children (fonts); i++)
    {
      GimpFont    *font  = (GimpFont *) gimp_container_get_child_by_index (fonts, i);
      Entry        entry = { 0, };
      const gchar *file  = gimp_font_get_file (font, &entry.index);

      if (! file || (folder && ! g_str_has_prefix (file, folder)))
        continue;

      entry.font  = g_object_ref (font);
      entry.file  = g_strdup (file);
      entry.alias = gimp_font_get_lookup_name (font) == NULL;
      g_array_append_val (matcher->entries, entry);
    }

  if (folder && ! matcher->entries->len)
    {
      gimp_font_matcher_free (matcher);
      return gimp_font_matcher_new (fonts, NULL);
    }

  return matcher;
}

void
gimp_font_matcher_free (GimpFontMatcher *matcher)
{
  gint i;

  if (! matcher)
    return;

  for (i = 0; i < matcher->entries->len; i++)
    {
      Entry *entry = &g_array_index (matcher->entries, Entry, i);

      entry_forget (entry);
      if (entry->face)
        FT_Done_Face (entry->face);
      g_object_unref (entry->font);
      g_free (entry->file);
    }

  g_array_unref (matcher->entries);
  FT_Done_FreeType (matcher->library);
  g_mutex_clear (&matcher->lock);
  g_free (matcher);
}

GimpFont *
gimp_font_matcher_find (GimpFontMatcher     *matcher,
                        const gchar         *string,
                        const gfloat        *mask,
                        gint                 mask_width,
                        const GeglRectangle *rect,
                        GList               *prefer,
                        gdouble             *score)
{
  Search    search = { matcher, string, };
  GThread  *threads[MAX_THREADS];
  GimpFont *best   = NULL;
  gfloat   *letters;
  gint      n_threads;
  gint      i;

  *score = -1.0;

  if (rect->width < 1 || rect->height < 1 || ! matcher->entries->len)
    return NULL;

  search.width   = CLAMP (MATCH_HEIGHT * rect->width / rect->height, 4, MATCH_WIDTH);
  search.ratio   = (gdouble) rect->width / rect->height;
  letters        = resize_letters (mask, mask_width, rect, search.width);
  search.letters = letters;
  search.scores  = g_new (gdouble, matcher->entries->len);

  n_threads = CLAMP ((gint) g_get_num_processors () - 2, 1, MAX_THREADS);

  for (i = 1; i < n_threads; i++)
    threads[i] = g_thread_new ("fonts", search_thread, &search);
  search_thread (&search);
  for (i = 1; i < n_threads; i++)
    g_thread_join (threads[i]);

  for (i = 0; i < matcher->entries->len; i++)
    {
      const Entry *entry = &g_array_index (matcher->entries, Entry, i);

      if (search.scores[i] - (entry->alias ? 0.002 : 0.0) > *score)
        {
          *score = search.scores[i];
          best   = entry->font;
        }
    }

  for (; prefer && best; prefer = g_list_next (prefer))
    for (i = 0; i < matcher->entries->len; i++)
      if (g_array_index (matcher->entries, Entry, i).font == prefer->data &&
          search.scores[i] > *score - 0.03)
        {
          best   = prefer->data;
          prefer = g_list_last (prefer);
          break;
        }

  g_free (search.scores);
  g_free (letters);

  return best;
}

gfloat *
gimp_font_matcher_write (GimpFontMatcher *matcher,
                         GimpFont        *font,
                         const gchar     *string,
                         gdouble          size,
                         gdouble          space,
                         gint            *width,
                         gint            *height)
{
  Entry           *entry = NULL;
  cairo_surface_t *surface;
  cairo_t         *cr;
  const guchar    *data;
  gfloat          *mask;
  gdouble          x1, y1, x2, y2;
  gint             stride;
  gint             x, y, i;

  for (i = 0; i < matcher->entries->len && ! entry; i++)
    if (g_array_index (matcher->entries, Entry, i).font == font)
      entry = &g_array_index (matcher->entries, Entry, i);

  if (! entry || size <= 0.0 || ! entry_shape (matcher, entry, string))
    return NULL;

  surface = cairo_image_surface_create (CAIRO_FORMAT_A8, 1, 1);
  cr      = cairo_create (surface);
  cairo_scale (cr, size, size);
  entry_draw (entry, cr, space / size);
  cairo_path_extents (cr, &x1, &y1, &x2, &y2);
  cairo_destroy (cr);
  cairo_surface_destroy (surface);

  /*  a text layer has its letters on whole pixels, from top to bottom  */
  x1 = floor (x1 * size + 0.02);
  y1 = floor (y1 * size + 0.02);
  *width  = ceil (x2 * size - 0.02) - x1;
  *height = ceil (y2 * size - 0.02) - y1;

  if (*width < 1 || *height < 1 || *width > 32000 || *height > 8000)
    return NULL;

  surface = cairo_image_surface_create (CAIRO_FORMAT_A8, *width, *height);
  cr      = cairo_create (surface);
  cairo_translate (cr, -x1, -y1);
  cairo_scale (cr, size, size);
  entry_draw (entry, cr, space / size);
  cairo_fill (cr);
  cairo_destroy (cr);
  cairo_surface_flush (surface);

  data   = cairo_image_surface_get_data (surface);
  stride = cairo_image_surface_get_stride (surface);
  mask   = g_new0 (gfloat, (gsize) *width * *height);

  for (y = 0; data && y < *height; y++)
    for (x = 0; x < *width; x++)
      mask[(gsize) y * *width + x] = data[(gsize) y * stride + x] / 255.0f;

  cairo_surface_destroy (surface);

  return mask;
}
