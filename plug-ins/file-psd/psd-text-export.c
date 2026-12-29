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

/* psd-text-export.c — Texts in PSD files stay texts.
 *
 * exports: see psd-text-export.h
 * related: psd-load.c — reads the same
 * rules:   The pixels of the layer are always in the file too. Other programs
 *          show them until somebody changes the words.
 *          Photoshop counts the letters as UTF-16, and a line ends with \r.
 *          The text ends with one more \r than can be seen.
 *          Numbers and names of the engine data must stay as they are, also
 *          those that seem to do nothing: Photoshop looks for them.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <fontconfig/fontconfig.h>
#include <pango/pangocairo.h>
#include <pango/pangofc-font.h>

#include <libgimp/gimp.h>
#include <libgimp/gimpui.h>

#include "psd-text-export.h"

#include "libgimp/stdplugins-intl.h"


typedef struct
{
  gint     length;          /*  in UTF-16  */
  gint     font;
  gdouble  size;
  gdouble  color[3];
  gdouble  leading;
  gdouble  tracking;
  gboolean bold;            /*  the font has no letters for these two  */
  gboolean italic;
  gboolean underline;
  gboolean strikethrough;
} Run;

typedef struct
{
  gchar      *text;
  GByteArray *data;         /*  what is in the file after the length  */
} PsdText;


static GHashTable *texts = NULL;    /*  of PsdText, by the ID of the layer  */


static void
psd_text_free (PsdText *text)
{
  g_free (text->text);
  if (text->data)
    g_byte_array_unref (text->data);
  g_free (text);
}


/*  binary  */

static void
put_bytes (GByteArray  *data,
           const gchar *bytes,
           gint         length)
{
  g_byte_array_append (data, (const guint8 *) bytes, length);
}

static void
put_int16 (GByteArray *data,
           gint16      value)
{
  value = GINT16_TO_BE (value);
  put_bytes (data, (const gchar *) &value, 2);
}

static void
put_int32 (GByteArray *data,
           gint32      value)
{
  value = GINT32_TO_BE (value);
  put_bytes (data, (const gchar *) &value, 4);
}

static void
put_double (GByteArray *data,
            gdouble     value)
{
  union { gdouble d; guint64 i; } bits;

  bits.d = value;
  bits.i = GUINT64_TO_BE (bits.i);
  put_bytes (data, (const gchar *) &bits.i, 8);
}

/*  with a zero at the end, and also counted  */
static void
put_string (GByteArray  *data,
            const gchar *text)
{
  glong      length = 0;
  gunichar2 *utf16  = g_utf8_to_utf16 (text, -1, NULL, &length, NULL);
  glong      i;

  put_int32 (data, length + 1);
  for (i = 0; i < length; i++)
    put_int16 (data, utf16[i]);
  put_int16 (data, 0);

  g_free (utf16);
}

/*  names with four letters have no length  */
static void
put_key (GByteArray  *data,
         const gchar *key)
{
  gint length = strlen (key);

  put_int32 (data, length == 4 ? 0 : length);
  put_bytes (data, key, length);
}

static void
put_descriptor (GByteArray  *data,
                const gchar *class_id,
                gint         n_items)
{
  put_string (data, "");
  put_key (data, class_id);
  put_int32 (data, n_items);
}

static void
put_enum (GByteArray  *data,
          const gchar *key,
          const gchar *type,
          const gchar *value)
{
  put_key (data, key);
  put_bytes (data, "enum", 4);
  put_key (data, type);
  put_key (data, value);
}

static void
put_number (GByteArray  *data,
            const gchar *key,
            gdouble      value)
{
  put_key (data, key);
  put_bytes (data, "doub", 4);
  put_double (data, value);
}

static void
put_bounds (GByteArray    *data,
            const gchar   *key,
            const gdouble *bounds)
{
  static const gchar * const names[] = { "Left", "Top ", "Rght", "Btom" };
  gint i;

  put_key (data, key);
  put_bytes (data, "Objc", 4);
  put_descriptor (data, key, 4);

  for (i = 0; i < 4; i++)
    {
      put_key (data, names[i]);
      put_bytes (data, "UntF", 4);
      put_bytes (data, "#Pnt", 4);
      put_double (data, bounds[i]);
    }
}


/*  engine data: it looks like the inside of a PDF  */

static void
add_line (GString     *engine,
          gint        *level,
          const gchar *line)
{
  gint i;

  if (g_str_has_prefix (line, ">>") || g_str_has_prefix (line, "]"))
    (*level)--;

  for (i = 0; i < *level; i++)
    g_string_append_c (engine, '\t');
  g_string_append (engine, line);
  g_string_append_c (engine, '\n');

  if (g_str_has_suffix (line, "<<") || g_str_has_suffix (line, "["))
    (*level)++;
}

/*  Several lines, only to have the text of this file readable  */
static void
add_lines (GString     *engine,
           gint        *level,
           const gchar *text)
{
  gchar **lines = g_strsplit (text, "\n", -1);
  gint    i;

  for (i = 0; lines[i]; i++)
    if (*lines[i])
      add_line (engine, level, lines[i]);

  g_strfreev (lines);
}

static const gchar *
number (gchar   *buffer,
        gdouble  value)
{
  gchar *end;

  g_ascii_formatd (buffer, G_ASCII_DTOSTR_BUF_SIZE, "%.5f", value);

  /*  12.50000 is 12.5, and 12.00000 is 12.0  */
  end = buffer + strlen (buffer) - 1;
  while (*end == '0' && end[-1] != '.')
    *end-- = '\0';

  return buffer;
}

static void
add_number (GString     *engine,
            gint        *level,
            const gchar *key,
            gdouble      value)
{
  gchar  buffer[G_ASCII_DTOSTR_BUF_SIZE];
  gchar *line = g_strdup_printf ("/%s %s", key, number (buffer, value));

  add_line (engine, level, line);
  g_free (line);
}

static void
add_int (GString     *engine,
         gint        *level,
         const gchar *key,
         gint         value)
{
  gchar *line = g_strdup_printf ("/%s %d", key, value);

  add_line (engine, level, line);
  g_free (line);
}

static void
add_string (GString     *engine,
            gint        *level,
            const gchar *key,
            const gchar *text)
{
  glong      length = 0;
  gunichar2 *utf16  = g_utf8_to_utf16 (text, -1, NULL, &length, NULL);
  glong      i;
  gint       j;

  for (i = 0; i < *level; i++)
    g_string_append_c (engine, '\t');

  g_string_append_printf (engine, "/%s (\xfe\xff", key);

  for (i = 0; i < length; i++)
    for (j = 8; j >= 0; j -= 8)
      {
        gchar byte = (utf16[i] >> j) & 0xff;

        if (byte == '(' || byte == ')' || byte == '\\')
          g_string_append_c (engine, '\\');
        g_string_append_c (engine, byte);
      }

  g_string_append (engine, ")\n");
  g_free (utf16);
}

static void
add_color (GString       *engine,
           gint          *level,
           const gchar   *key,
           const gdouble *color)
{
  gchar  b[3][G_ASCII_DTOSTR_BUF_SIZE];
  gchar *line;

  line = g_strdup_printf ("/%s\n<<\n/Type 1\n/Values [ 1.0 %s %s %s ]\n>>", key,
                          number (b[0], color[0]), number (b[1], color[1]),
                          number (b[2], color[2]));
  add_lines (engine, level, line);
  g_free (line);
}

static void
add_style (GString   *engine,
           gint      *level,
           const Run *run)
{
  static const gdouble black[3] = { 0.0, 0.0, 0.0 };

  add_lines (engine, level, "/StyleSheetData\n<<");
  add_int    (engine, level, "Font",     run->font);
  add_number (engine, level, "FontSize", run->size);
  add_line   (engine, level, run->bold   ? "/FauxBold true"   : "/FauxBold false");
  add_line   (engine, level, run->italic ? "/FauxItalic true" : "/FauxItalic false");
  add_line   (engine, level, "/AutoLeading false");
  add_number (engine, level, "Leading",  run->leading);
  add_lines  (engine, level, "/HorizontalScale 1.0\n/VerticalScale 1.0");
  add_int    (engine, level, "Tracking", (gint) RINT (run->tracking));
  add_lines  (engine, level,
              "/AutoKerning true\n/Kerning 0\n/BaselineShift 0.0\n/FontCaps 0\n"
              "/FontBaseline 0");
  add_line   (engine, level, run->underline     ? "/Underline true" :
                                                  "/Underline false");
  add_line   (engine, level, run->strikethrough ? "/Strikethrough true" :
                                                  "/Strikethrough false");
  add_lines  (engine, level,
              "/Ligatures true\n/DLigatures false\n/BaselineDirection 2\n"
              "/Tsume 0.0\n/StyleRunAlignment 2\n/Language 0\n/NoBreak false");
  add_color  (engine, level, "FillColor",   run->color);
  add_color  (engine, level, "StrokeColor", black);
  add_lines  (engine, level,
              "/FillFlag true\n/StrokeFlag false\n/FillFirst true\n"
              "/YUnderline 1\n/OutlineWidth 1.0\n/CharacterDirection 0\n"
              "/HindiNumbers false\n/Kashida 1\n/DiacriticPos 2\n>>");
}

static void
add_paragraph (GString *engine,
               gint    *level,
               gint     justification)
{
  add_lines (engine, level, "/Properties\n<<");
  add_int   (engine, level, "Justification", justification);
  add_lines (engine, level,
             "/FirstLineIndent 0.0\n/StartIndent 0.0\n/EndIndent 0.0\n"
             "/SpaceBefore 0.0\n/SpaceAfter 0.0\n/AutoHyphenate false\n"
             "/HyphenatedWordSize 6\n/PreHyphen 2\n/PostHyphen 2\n"
             "/ConsecutiveHyphens 8\n/Zone 36.0\n"
             "/WordSpacing [ 0.8 1.0 1.33 ]\n"
             "/LetterSpacing [ 0.0 0.0 0.0 ]\n"
             "/GlyphSpacing [ 1.0 1.0 1.0 ]\n"
             "/AutoLeading 1.2\n/LeadingType 0\n/Hanging false\n"
             "/Burasagari false\n/KinsokuOrder 0\n/EveryLineComposer false\n>>");
}

static void
add_resources (GString     *engine,
               gint        *level,
               const gchar *key,
               GPtrArray   *fonts,
               const Run   *run,
               gboolean     effects)
{
  guint i;

  add_line   (engine, level, key);
  add_lines  (engine, level, "<<\n/KinsokuSet [\n<<");
  add_string (engine, level, "Name",    "None");
  add_string (engine, level, "NoStart", "");
  add_string (engine, level, "NoEnd",   "");
  add_string (engine, level, "Keep",    "");
  add_string (engine, level, "Hanging", "");
  add_lines  (engine, level, ">>\n]\n/MojiKumiSet [\n<<");
  add_string (engine, level, "InternalName", "Photoshop6MojiKumiSet1");
  add_lines  (engine, level,
              ">>\n]\n/TheNormalStyleSheet 0\n/TheNormalParagraphSheet 0\n"
              "/ParagraphSheetSet [\n<<");
  add_string (engine, level, "Name", "Normal RGB");
  add_line   (engine, level, "/DefaultStyleSheet 0");
  add_paragraph (engine, level, 0);
  add_lines  (engine, level, ">>\n]\n/StyleSheetSet [\n<<");
  add_string (engine, level, "Name", effects ? PSD_TEXT_WITH_EFFECTS : "Normal RGB");
  add_style  (engine, level, run);
  add_lines  (engine, level, ">>\n]\n/FontSet [");
  for (i = 0; i < fonts->len; i++)
    {
      add_line   (engine, level, "<<");
      add_string (engine, level, "Name", g_ptr_array_index (fonts, i));
      add_lines  (engine, level, "/Script 0\n/FontType 1\n/Synthetic 0\n>>");
    }
  add_lines  (engine, level,
              "]\n/SuperscriptSize 0.583\n/SuperscriptPosition 0.333\n"
              "/SubscriptSize 0.583\n/SubscriptPosition 0.333\n"
              "/SmallCapSize 0.7\n>>");
}

static GString *
get_engine_data (const gchar *text,
                 GArray      *runs,
                 GPtrArray   *fonts,
                 gint         justification,
                 gboolean     box,
                 gint         width,
                 gint         height,
                 gboolean     antialias,
                 gboolean     effects)
{
  GString   *engine = g_string_new ("\n\n");
  GString   *lengths;
  const Run *first  = &g_array_index (runs, Run, 0);
  gchar     *line;
  gint       total  = 0;
  gint       level  = 0;
  guint      i;

  lengths = g_string_new ("/RunLengthArray [");
  for (i = 0; i < runs->len; i++)
    {
      g_string_append_printf (lengths, " %d", g_array_index (runs, Run, i).length);
      total += g_array_index (runs, Run, i).length;
    }
  g_string_append (lengths, " ]");

  add_lines  (engine, &level, "<<\n/EngineDict\n<<\n/Editor\n<<");
  line = g_strconcat (text, "\r", NULL);
  add_string (engine, &level, "Text", line);
  g_free (line);

  add_lines  (engine, &level,
              ">>\n/ParagraphRun\n<<\n/DefaultRunData\n<<\n/ParagraphSheet\n<<\n"
              "/DefaultStyleSheet 0\n/Properties\n<<\n>>\n>>\n/Adjustments\n<<\n"
              "/Axis [ 1.0 0.0 1.0 ]\n/XY [ 0.0 0.0 ]\n>>\n>>\n"
              "/RunArray [\n<<\n/ParagraphSheet\n<<\n/DefaultStyleSheet 0");
  add_paragraph (engine, &level, justification);
  add_lines  (engine, &level,
              ">>\n/Adjustments\n<<\n/Axis [ 1.0 0.0 1.0 ]\n/XY [ 0.0 0.0 ]\n"
              ">>\n>>\n]");
  line = g_strdup_printf ("/RunLengthArray [ %d ]", total);
  add_line   (engine, &level, line);
  g_free (line);

  add_lines  (engine, &level,
              "/IsJoinable 1\n>>\n/StyleRun\n<<\n/DefaultRunData\n<<\n"
              "/StyleSheet\n<<\n/StyleSheetData\n<<\n>>\n>>\n>>\n/RunArray [");
  for (i = 0; i < runs->len; i++)
    {
      add_lines (engine, &level, "<<\n/StyleSheet\n<<");
      add_style (engine, &level, &g_array_index (runs, Run, i));
      add_lines (engine, &level, ">>\n>>");
    }
  add_line   (engine, &level, "]");
  add_line   (engine, &level, lengths->str);
  add_lines  (engine, &level,
              "/IsJoinable 2\n>>\n/GridInfo\n<<\n/GridIsOn false\n"
              "/ShowGrid false\n/GridSize 18.0\n/GridLeading 22.0\n"
              "/GridColor\n<<\n/Type 1\n/Values [ 0.0 0.0 0.0 1.0 ]\n>>\n"
              "/GridLeadingFillColor\n<<\n/Type 1\n/Values [ 0.0 0.0 0.0 1.0 ]\n"
              ">>\n/AlignLineHeightToGridFlags false\n>>");
  add_int    (engine, &level, "AntiAlias", antialias ? 4 : 0);
  add_lines  (engine, &level,
              "/UseFractionalGlyphWidths true\n/Rendered\n<<\n/Version 1\n"
              "/Shapes\n<<\n/WritingDirection 0\n/Children [\n<<");
  add_int    (engine, &level, "ShapeType", box);
  add_lines  (engine, &level,
              "/Procession 0\n/Lines\n<<\n/WritingDirection 0\n/Children [ ]\n"
              ">>\n/Cookie\n<<\n/Photoshop\n<<");
  add_int    (engine, &level, "ShapeType", box);
  if (box)
    {
      line = g_strdup_printf ("/BoxBounds [ 0.0 0.0 %d.0 %d.0 ]", width, height);
      add_line (engine, &level, line);
      g_free (line);
    }
  else
    {
      add_line (engine, &level, "/PointBase [ 0.0 0.0 ]");
    }
  add_lines  (engine, &level, "/Base\n<<");
  add_int    (engine, &level, "ShapeType", box);
  add_lines  (engine, &level,
              "/TransformPoint0 [ 1.0 0.0 ]\n/TransformPoint1 [ 0.0 1.0 ]\n"
              "/TransformPoint2 [ 0.0 0.0 ]\n>>\n>>\n>>\n>>\n]\n>>\n>>\n>>");

  add_resources (engine, &level, "/ResourceDict",      fonts, first, effects);
  add_resources (engine, &level, "/DocumentResources", fonts, first, effects);

  /*  this one has no newline at the end  */
  g_string_append (engine, ">>");

  g_string_free (lengths, TRUE);

  return engine;
}


/*  the text of a layer  */

static PangoContext *
get_pango_context (void)
{
  static PangoContext *context = NULL;

  /*  the names of fonts are only in those of fontconfig  */
  if (! context)
    context =
      pango_font_map_create_context (pango_cairo_font_map_new_for_font_type (CAIRO_FONT_TYPE_FT));

  return context;
}

static PangoLayout *
get_layout (const PangoFontDescription *desc,
            gdouble                     size,
            const gchar                *text)
{
  PangoLayout          *layout = pango_layout_new (get_pango_context ());
  PangoFontDescription *copy   = pango_font_description_copy (desc);

  pango_font_description_set_absolute_size (copy, size * PANGO_SCALE);
  pango_layout_set_font_description (layout, copy);
  pango_layout_set_text (layout, text, -1);
  pango_font_description_free (copy);

  return layout;
}

static gchar *
get_font_name (const PangoFontDescription *desc,
               gdouble                     size,
               gboolean                   *bold,
               gboolean                   *italic)
{
  PangoContext         *context = get_pango_context ();
  PangoFontDescription *copy    = pango_font_description_copy (desc);
  PangoFont            *font;
  gchar                *name    = NULL;

  *bold = *italic = FALSE;

  pango_font_description_set_absolute_size (copy, size * PANGO_SCALE);
  font = pango_font_map_load_font (pango_context_get_font_map (context), context,
                                   copy);

  if (PANGO_IS_FC_FONT (font))
    {
      FcPattern *pattern  = pango_fc_font_get_pattern (PANGO_FC_FONT (font));
      FcChar8   *value;
      FcMatrix  *matrix;
      FcBool     embolden = FcFalse;

      if (FcPatternGetString (pattern, FC_POSTSCRIPT_NAME, 0, &value) == FcResultMatch)
        name = g_strdup ((const gchar *) value);

      /*  thicker and slanted by the computer, there is no such font file  */
      FcPatternGetBool (pattern, FC_EMBOLDEN, 0, &embolden);
      *bold   = embolden;
      *italic = (pango_font_description_get_style (desc) != PANGO_STYLE_NORMAL &&
                 FcPatternGetMatrix (pattern, FC_MATRIX, 0, &matrix) == FcResultMatch &&
                 matrix->xy != 0.0);
    }

  g_clear_object (&font);
  pango_font_description_free (copy);

  return name;
}

static gint
find_font (GPtrArray *fonts,
           gchar     *name)
{
  guint i;

  if (! name)
    name = g_strdup ("ArialMT");

  for (i = 0; i < fonts->len; i++)
    if (! strcmp (g_ptr_array_index (fonts, i), name))
      {
        g_free (name);
        return i;
      }

  g_ptr_array_add (fonts, name);

  return fonts->len - 1;
}

static gint
count_utf16 (const gchar *start,
             const gchar *end)
{
  gint n = 0;

  for (; start < end; start = g_utf8_next_char (start))
    n += g_utf8_get_char (start) > 0xffff ? 2 : 1;

  return n;
}

/*  Parts of the text can have their own font, size and color  */
static GArray *
get_runs (const gchar                *text,
          PangoAttrList              *attrs,
          const PangoFontDescription *desc,
          gdouble                     size,
          const gdouble              *color,
          gdouble                     line_spacing,
          gdouble                     letter_spacing,
          GPtrArray                  *fonts)
{
  GArray            *runs   = g_array_new (FALSE, FALSE, sizeof (Run));
  PangoAttrIterator *iter   = attrs ? pango_attr_list_get_iterator (attrs) : NULL;
  gint               length = strlen (text);
  gint               start  = 0;

  do
    {
      PangoFontDescription *run_desc = pango_font_description_copy (desc);
      Run                   run      = { 0, };
      gdouble               spacing  = letter_spacing;
      gdouble               height;
      gdouble               baseline;
      gint                  end      = length;

      run.size = size;
      memcpy (run.color, color, sizeof (run.color));

      if (iter)
        {
          PangoFontDescription *part = pango_font_description_new ();
          PangoAttribute       *attr;
          GSList               *list = NULL;
          GSList               *other;

          pango_attr_iterator_range (iter, &start, &end);
          start = MIN (start, length);
          end   = MIN (end, length);

          pango_attr_iterator_get_font (iter, part, NULL, &list);

          if (pango_font_description_get_set_fields (part) & PANGO_FONT_MASK_SIZE)
            {
              gint part_size = pango_font_description_get_size (part);

              if (part_size > 0)
                run.size = (gdouble) part_size / PANGO_SCALE;
            }
          pango_font_description_unset_fields (part, PANGO_FONT_MASK_SIZE);
          pango_font_description_merge (run_desc, part, TRUE);
          pango_font_description_free (part);

          for (other = list; other; other = g_slist_next (other))
            {
              attr = other->data;

              switch (attr->klass->type)
                {
                case PANGO_ATTR_FOREGROUND:
                  {
                    PangoColor *value = &((PangoAttrColor *) attr)->color;

                    run.color[0] = value->red   / 65535.0;
                    run.color[1] = value->green / 65535.0;
                    run.color[2] = value->blue  / 65535.0;
                  }
                  break;
                case PANGO_ATTR_UNDERLINE:
                  run.underline = ((PangoAttrInt *) attr)->value != PANGO_UNDERLINE_NONE;
                  break;
                case PANGO_ATTR_STRIKETHROUGH:
                  run.strikethrough = ((PangoAttrInt *) attr)->value;
                  break;
                case PANGO_ATTR_LETTER_SPACING:
                  spacing = (gdouble) ((PangoAttrInt *) attr)->value / PANGO_SCALE;
                  break;
                default:
                  break;
                }
            }

          g_slist_free_full (list, (GDestroyNotify) pango_attribute_destroy);
        }

      if (end > start)
        {
          run.font     = find_font (fonts, get_font_name (run_desc, run.size,
                                                          &run.bold, &run.italic));
          run.tracking = spacing / run.size * 1000.0;
          run.length   = count_utf16 (text + start, text + end);

          g_free (psd_text_get_metrics (run_desc, run.size, &height, &baseline));
          run.leading = MAX (0.01, height + line_spacing);

          g_array_append_val (runs, run);
        }

      pango_font_description_free (run_desc);
    }
  while (iter && pango_attr_iterator_next (iter));

  if (iter)
    pango_attr_iterator_destroy (iter);

  /*  for the last \r  */
  if (runs->len)
    g_array_index (runs, Run, runs->len - 1).length++;

  return runs;
}

static PsdText *
psd_text_new (GimpImage     *image,
              GimpTextLayer *layer)
{
  PsdText              *result;
  GimpFont             *font;
  GimpUnit             *unit      = NULL;
  GeglColor            *gegl_color;
  PangoFontDescription *desc;
  PangoAttrList        *attrs     = NULL;
  PangoLayout          *layout;
  GimpDrawableFilter  **filters;
  GArray               *runs;
  GPtrArray            *fonts;
  GString              *engine;
  GByteArray           *data;
  gchar                *text;
  gchar                *markup;
  gchar                *name;
  gdouble               size;
  gdouble               xres, yres;
  gdouble               color[3];
  gdouble               bounds[4];
  gdouble               height, baseline;
  gdouble               letter_spacing;
  gdouble               line_spacing;
  gdouble               tx, ty;
  gint                  x, y;
  gint                  layout_x  = 0;
  gint                  layout_y  = 0;
  gint                  layer_width;
  gint                  layer_height;
  gint                  width, lines;
  gint                  justification;
  gboolean              antialias;
  gboolean              effects;
  gboolean              box;
  gint                  i;

  text   = gimp_text_layer_get_text (layer);
  markup = gimp_text_layer_get_markup (layer);

  if (markup && *markup)
    {
      gchar *plain = NULL;

      if (pango_parse_markup (markup, -1, 0, &attrs, &plain, NULL, NULL))
        {
          g_free (text);
          text = plain;
        }
    }
  g_free (markup);

  if (! text || ! *text)
    {
      g_free (text);
      if (attrs)
        pango_attr_list_unref (attrs);
      return NULL;
    }

  font = gimp_text_layer_get_font (layer);
  if (! font)
    font = gimp_context_get_font ();
  desc = gimp_font_get_pango_font_description (font);

  gimp_image_get_resolution (image, &xres, &yres);
  size = gimp_text_layer_get_font_size (layer, &unit);
  if (unit && unit != gimp_unit_pixel ())
    size = gimp_units_to_pixels (size, unit, yres);
  size = MAX (size, 0.1);

  gegl_color = gimp_text_layer_get_color (layer);
  gegl_color_get_pixel (gegl_color,
                        babl_format_with_space ("R'G'B' double",
                                                gimp_drawable_get_format (GIMP_DRAWABLE (layer))),
                        color);
  g_object_unref (gegl_color);

  letter_spacing = gimp_text_layer_get_letter_spacing (layer);
  line_spacing   = gimp_text_layer_get_line_spacing (layer);
  antialias      = gimp_text_layer_get_antialias (layer);

  /*  an outline is not a part of the font  */
  filters = gimp_drawable_get_filters (GIMP_DRAWABLE (layer));
  effects = ((filters && filters[0]) ||
             gimp_text_layer_get_outline (layer) != GIMP_TEXT_OUTLINE_NONE);
  g_free (filters);

  fonts = g_ptr_array_new_with_free_func (g_free);
  runs  = get_runs (text, attrs, desc, size, color, line_spacing, letter_spacing,
                    fonts);

  gimp_drawable_get_offsets (GIMP_DRAWABLE (layer), &x, &y);
  layer_width  = gimp_drawable_get_width  (GIMP_DRAWABLE (layer));
  layer_height = gimp_drawable_get_height (GIMP_DRAWABLE (layer));
  gimp_text_layer_get_layout_offsets (layer, &layout_x, &layout_y);

  /*  Is it as large as its words, or a box in which they are wrapped?  */
  layout = get_layout (desc, size, text);
  if (! attrs)
    attrs = pango_attr_list_new ();
  pango_attr_list_insert_before (attrs,
                                 pango_attr_letter_spacing_new (letter_spacing *
                                                                PANGO_SCALE));
  pango_layout_set_attributes (layout, attrs);
  pango_layout_set_spacing (layout, line_spacing * PANGO_SCALE);
  pango_layout_get_pixel_size (layout, &width, NULL);
  lines = pango_layout_get_line_count (layout);
  g_object_unref (layout);

  name = psd_text_get_metrics (desc, size, &height, &baseline);
  g_free (name);

  box = (width > layer_width + size * 0.35 ||
         layer_width  > width + size * 0.8 ||
         layer_height > (lines + 0.9) * (height + MAX (0.0, line_spacing)));

  switch (gimp_text_layer_get_justification (layer))
    {
    case GIMP_TEXT_JUSTIFY_RIGHT:
      justification = 1;
      tx = x + layer_width;
      break;
    case GIMP_TEXT_JUSTIFY_CENTER:
      justification = 2;
      tx = x + layer_width / 2.0;
      break;
    case GIMP_TEXT_JUSTIFY_FILL:
      justification = box ? 3 : 0;
      tx = x + layout_x;
      break;
    default:
      justification = 0;
      tx = x + layout_x;
      break;
    }
  ty = y + layout_y + baseline;

  if (box)
    {
      tx = x;
      ty = y;
    }

  /*  as it is in the file  */
  for (i = 0; text[i]; i++)
    if (text[i] == '\n')
      text[i] = '\r';

  engine = get_engine_data (text, runs, fonts, justification, box, layer_width,
                            layer_height, antialias, effects);

  data = g_byte_array_new ();

  put_int16 (data, 1);
  put_double (data, 1.0);
  put_double (data, 0.0);
  put_double (data, 0.0);
  put_double (data, 1.0);
  put_double (data, tx);
  put_double (data, ty);

  put_int16 (data, 50);
  put_int32 (data, 16);
  put_descriptor (data, "TxLr", 8);

  put_key (data, "Txt ");
  put_bytes (data, "TEXT", 4);
  put_string (data, text);
  put_enum (data, "textGridding", "textGridding", "None");
  put_enum (data, "Ornt", "Ornt", "Hrzn");
  put_enum (data, "AntA", "Annt", antialias ? "antiAliasSharp" : "Anno");

  bounds[0] = x - tx;
  bounds[1] = y - ty;
  bounds[2] = bounds[0] + layer_width;
  bounds[3] = bounds[1] + layer_height;
  put_bounds (data, "bounds",      bounds);
  put_bounds (data, "boundingBox", bounds);

  put_key (data, "TextIndex");
  put_bytes (data, "long", 4);
  put_int32 (data, 0);

  put_key (data, "EngineData");
  put_bytes (data, "tdta", 4);
  put_int32 (data, engine->len);
  put_bytes (data, engine->str, engine->len);

  /*  it is not bent  */
  put_int16 (data, 1);
  put_int32 (data, 16);
  put_descriptor (data, "warp", 5);
  put_enum (data, "warpStyle", "warpStyle", "warpNone");
  put_number (data, "warpValue", 0.0);
  put_number (data, "warpPerspective", 0.0);
  put_number (data, "warpPerspectiveOther", 0.0);
  put_enum (data, "warpRotate", "Ornt", "Hrzn");

  for (i = 0; i < 4; i++)
    put_int32 (data, 0);

  while (data->len % 4)
    put_bytes (data, "\0", 1);

  result = g_new0 (PsdText, 1);
  result->text = text;
  result->data = data;

  g_string_free (engine, TRUE);
  g_array_free (runs, TRUE);
  g_ptr_array_unref (fonts);
  pango_attr_list_unref (attrs);
  pango_font_description_free (desc);

  return result;
}

static void
collect (GimpImage  *image,
         GimpLayer **layers)
{
  gint i;

  for (i = 0; layers && layers[i]; i++)
    {
      if (gimp_item_is_group (GIMP_ITEM (layers[i])))
        {
          collect (image,
                   (GimpLayer **) gimp_item_get_children (GIMP_ITEM (layers[i])));
        }
      /*  someone has painted on the others, or turned them  */
      else if (GIMP_IS_TEXT_LAYER (layers[i]) &&
               ! gimp_rasterizable_is_rasterized (GIMP_RASTERIZABLE (layers[i])))
        {
          PsdText *text = psd_text_new (image, GIMP_TEXT_LAYER (layers[i]));

          if (text)
            g_hash_table_insert (texts,
                                 GINT_TO_POINTER (gimp_item_get_id (GIMP_ITEM (layers[i]))),
                                 text);
        }
    }

  g_free (layers);
}

/*  The copy has the same layers in the same places, but nothing else to find
 *  them by: also their tattoos are new
 */
static void
match (GimpLayer **layers,
       GimpLayer **copies,
       GHashTable *matched)
{
  gint n = 0;
  gint m = 0;
  gint i;

  while (layers && layers[n])
    n++;
  while (copies && copies[m])
    m++;

  for (i = 0; n == m && i < n; i++)
    {
      GimpItem *layer = GIMP_ITEM (layers[i]);
      GimpItem *copy  = GIMP_ITEM (copies[i]);
      gpointer  text  = NULL;

      if (gimp_item_is_group (layer))
        {
          if (gimp_item_is_group (copy))
            match ((GimpLayer **) gimp_item_get_children (layer),
                   (GimpLayer **) gimp_item_get_children (copy),
                   matched);
        }
      else if (g_hash_table_steal_extended (texts,
                                            GINT_TO_POINTER (gimp_item_get_id (layer)),
                                            NULL, &text))
        {
          g_hash_table_insert (matched, GINT_TO_POINTER (gimp_item_get_id (copy)),
                               text);
        }
    }

  g_free (layers);
  g_free (copies);
}


/*  public functions  */

void
psd_texts_collect (GimpImage *image)
{
  g_return_if_fail (GIMP_IS_IMAGE (image));

  psd_texts_free ();
  texts = g_hash_table_new_full (NULL, NULL, NULL,
                                 (GDestroyNotify) psd_text_free);
  collect (image, gimp_image_get_layers (image));
}

void
psd_texts_match (GimpImage *image,
                 GimpImage *copy)
{
  GHashTable *matched;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (GIMP_IS_IMAGE (copy));

  if (! texts || image == copy)
    return;

  matched = g_hash_table_new_full (NULL, NULL, NULL,
                                   (GDestroyNotify) psd_text_free);
  match (gimp_image_get_layers (image), gimp_image_get_layers (copy), matched);

  g_hash_table_unref (texts);
  texts = matched;
}

void
psd_texts_free (void)
{
  g_clear_pointer (&texts, g_hash_table_unref);
}

gboolean
psd_text_write (GOutputStream  *output,
                GimpLayer      *layer,
                GError        **error)
{
  PsdText *text;
  gint32   length;

  if (! texts)
    return TRUE;

  text = g_hash_table_lookup (texts,
                              GINT_TO_POINTER (gimp_item_get_id (GIMP_ITEM (layer))));
  if (! text)
    return TRUE;

  length = GINT32_TO_BE (text->data->len);

  return (g_output_stream_write_all (output, "8BIMTySh", 8, NULL, NULL, error) &&
          g_output_stream_write_all (output, &length, 4, NULL, NULL, error)    &&
          g_output_stream_write_all (output, text->data->data, text->data->len,
                                     NULL, NULL, error));
}

gchar *
psd_text_get_metrics (const PangoFontDescription *desc,
                      gdouble                     size,
                      gdouble                    *line_height,
                      gdouble                    *baseline)
{
  PangoLayout *layout = get_layout (desc, size, "Ag");
  gint         height;
  gboolean     bold;
  gboolean     italic;

  pango_layout_get_size (layout, NULL, &height);
  *line_height = (gdouble) height / PANGO_SCALE;
  *baseline    = (gdouble) pango_layout_get_baseline (layout) / PANGO_SCALE;
  g_object_unref (layout);

  return get_font_name (desc, size, &bold, &italic);
}
