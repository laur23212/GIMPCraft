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

/* gimpoperationreplacecolor.c — Replaces a color, and keeps light and shadow.
 *
 * exports: GimpOperationReplaceColor, "gimp:replace-color"
 * used_by: app/operations/gimp-operations.c, app/actions/filters-actions.c
 * rules:   pixels which do not match stay exactly as they are
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <gegl-paramspecs.h>

#include "libgimpcolor/gimpcolor.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "operations-types.h"

#include "gimpoperationreplacecolor.h"
#include "gimpreplacecolor.h"

#include "gimp-intl.h"


#define CHUNK_SIZE 256

/*  colors which are as near as this are the same, in CIE Lab  */
#define SAME_COLOR 5.0


enum
{
  PROP_0,
  PROP_FROM_COLOR,
  PROP_FUZZINESS,
  PROP_TO_COLOR,
  PROP_SAMPLES,
  PROP_SHOW_MATCH
};


static void     gimp_operation_replace_color_finalize     (GObject             *object);
static void     gimp_operation_replace_color_get_property (GObject             *object,
                                                           guint                property_id,
                                                           GValue              *value,
                                                           GParamSpec          *pspec);
static void     gimp_operation_replace_color_set_property (GObject             *object,
                                                           guint                property_id,
                                                           const GValue        *value,
                                                           GParamSpec          *pspec);

static void     gimp_operation_replace_color_prepare      (GeglOperation       *operation);
static gboolean gimp_operation_replace_color_process      (GeglOperation       *operation,
                                                           void                *in_buf,
                                                           void                *out_buf,
                                                           glong                samples,
                                                           const GeglRectangle *roi,
                                                           gint                 level);


G_DEFINE_TYPE (GimpOperationReplaceColor, gimp_operation_replace_color,
               GIMP_TYPE_OPERATION_POINT_FILTER)

#define parent_class gimp_operation_replace_color_parent_class


static void
gimp_operation_replace_color_class_init (GimpOperationReplaceColorClass *klass)
{
  GObjectClass                  *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass            *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationPointFilterClass *point_class     = GEGL_OPERATION_POINT_FILTER_CLASS (klass);
  GeglColor                     *none            = gegl_color_new ("rgba(0.0, 0.0, 0.0, 0.0)");
  GeglColor                     *blue            = gegl_color_new ("#2a6fdb");
  GParamSpec                    *to_color;

  object_class->finalize     = gimp_operation_replace_color_finalize;
  object_class->set_property = gimp_operation_replace_color_set_property;
  object_class->get_property = gimp_operation_replace_color_get_property;

  operation_class->prepare   = gimp_operation_replace_color_prepare;

  point_class->process       = gimp_operation_replace_color_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:replace-color",
                                 "title",       _("Replace Color"),
                                 "categories",  "color",
                                 "description", _("Replace a color by another "
                                                  "one, and keep its light and "
                                                  "shadow"),
                                 NULL);

  g_object_class_install_property (object_class, PROP_FROM_COLOR,
                                   gimp_param_spec_color ("from-color",
                                                          _("From color"),
                                                          _("The color to replace. "
                                                            "Nothing changes "
                                                            "while it is "
                                                            "transparent."),
                                                          TRUE, none,
                                                          GIMP_CONFIG_PARAM_FLAGS |
                                                          G_PARAM_CONSTRUCT));

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_FUZZINESS,
                           "fuzziness",
                           _("Fuzziness"),
                           _("How different the colors to replace can be"),
                           0.0, 200.0, 40.0,
                           GIMP_PARAM_STATIC_STRINGS);

  to_color = gimp_param_spec_color ("to-color",
                                    _("To color"),
                                    _("The new color"),
                                    FALSE, blue,
                                    GIMP_CONFIG_PARAM_FLAGS |
                                    G_PARAM_CONSTRUCT);

  /*  Start with the foreground color, so that a click has a visible result  */
  gegl_param_spec_set_property_key (to_color, "role", "color-primary");

  g_object_class_install_property (object_class, PROP_TO_COLOR, to_color);

  GIMP_CONFIG_PROP_STRING (object_class, PROP_SAMPLES,
                           "samples",
                           _("More samples"),
                           _("More colors to replace, and colors which stay as "
                             "they are"),
                           "",
                           GIMP_PARAM_STATIC_STRINGS);

  /*  only a help while choosing, so this is never saved  */
  g_object_class_install_property (object_class, PROP_SHOW_MATCH,
                                   g_param_spec_boolean ("show-match",
                                                         _("Show what will change"),
                                                         _("Turn everything gray "
                                                           "which stays as it is"),
                                                         FALSE,
                                                         G_PARAM_READWRITE |
                                                         G_PARAM_CONSTRUCT |
                                                         GIMP_PARAM_STATIC_STRINGS));

  g_object_unref (none);
  g_object_unref (blue);
}

static void
gimp_operation_replace_color_init (GimpOperationReplaceColor *self)
{
}

static void
gimp_operation_replace_color_finalize (GObject *object)
{
  GimpOperationReplaceColor *self = GIMP_OPERATION_REPLACE_COLOR (object);

  g_clear_object (&self->from_color);
  g_clear_object (&self->to_color);
  g_clear_pointer (&self->samples, g_free);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gimp_operation_replace_color_get_property (GObject    *object,
                                           guint       property_id,
                                           GValue     *value,
                                           GParamSpec *pspec)
{
  GimpOperationReplaceColor *self = GIMP_OPERATION_REPLACE_COLOR (object);

  switch (property_id)
    {
    case PROP_FROM_COLOR:
      g_value_set_object (value, self->from_color);
      break;

    case PROP_FUZZINESS:
      g_value_set_double (value, self->fuzziness);
      break;

    case PROP_TO_COLOR:
      g_value_set_object (value, self->to_color);
      break;

    case PROP_SAMPLES:
      g_value_set_string (value, self->samples);
      break;

    case PROP_SHOW_MATCH:
      g_value_set_boolean (value, self->show_match);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_replace_color_set_property (GObject      *object,
                                           guint         property_id,
                                           const GValue *value,
                                           GParamSpec   *pspec)
{
  GimpOperationReplaceColor *self = GIMP_OPERATION_REPLACE_COLOR (object);

  switch (property_id)
    {
    case PROP_FROM_COLOR:
      g_clear_object (&self->from_color);
      self->from_color = gegl_color_duplicate (g_value_get_object (value));
      break;

    case PROP_FUZZINESS:
      self->fuzziness = g_value_get_double (value);
      break;

    case PROP_TO_COLOR:
      g_clear_object (&self->to_color);
      self->to_color = gegl_color_duplicate (g_value_get_object (value));
      break;

    case PROP_SAMPLES:
      g_free (self->samples);
      self->samples  = g_value_dup_string (value);
      self->n_parsed = gimp_replace_color_samples_parse (self->samples,
                                                         self->parsed);
      break;

    case PROP_SHOW_MATCH:
      self->show_match = g_value_get_boolean (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_replace_color_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("RGBA float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static gboolean
gimp_operation_replace_color_process (GeglOperation       *operation,
                                      void                *in_buf,
                                      void                *out_buf,
                                      glong                samples,
                                      const GeglRectangle *roi,
                                      gint                 level)
{
  GimpOperationReplaceColor *self   = GIMP_OPERATION_REPLACE_COLOR (operation);
  const Babl                *format = gegl_operation_get_format (operation, "input");
  const Babl                *lab    = babl_format_with_space ("CIE Lab alpha float", format);
  const Babl                *to_lab;
  const Babl                *from_lab;
  const gfloat              *src    = in_buf;
  gfloat                    *dest   = out_buf;
  GimpReplaceColors          rcs;
  gfloat                     from[4];
  gfloat                     to[4];
  gint                       s;

  if (dest != src)
    memcpy (dest, src, samples * 4 * sizeof (gfloat));

  if (! self->from_color || ! self->to_color)
    return TRUE;

  gegl_color_get_pixel (self->from_color, lab, from);
  gegl_color_get_pixel (self->to_color,   lab, to);

  /*  no color was picked yet  */
  if (from[3] <= 0.0f)
    return TRUE;

  gimp_replace_colors_init (&rcs, from, to, self->fuzziness);

  for (s = 0; s < self->n_parsed; s++)
    gimp_replace_colors_add (&rcs, &self->parsed[s], to, self->fuzziness);

  to_lab   = babl_fish (format, lab);
  from_lab = babl_fish (lab, format);

  while (samples > 0)
    {
      gfloat colors[CHUNK_SIZE * 4];
      gfloat pixels[CHUNK_SIZE * 4];
      gfloat match[CHUNK_SIZE];
      gint   n   = MIN (samples, CHUNK_SIZE);
      gfloat any = 0.0f;
      gint   i, c;

      babl_process (to_lab, dest, colors, n);

      for (i = 0; i < n; i++)
        {
          gfloat old[2];

          match[i] = gimp_replace_colors_match (&rcs, colors + 4 * i, old);

          if (match[i] > 0.0f)
            {
              gimp_replace_colors_apply (&rcs, old, colors + 4 * i);
              any = 1.0f;
            }
        }

      if (self->show_match)
        {
          for (i = 0; i < n; i++)
            {
              gfloat *p    = dest + 4 * i;
              gfloat  gray = 0.2f * (0.21f * p[0] + 0.72f * p[1] + 0.07f * p[2]);

              for (c = 0; c < 3; c++)
                p[c] = gray + match[i] * (p[c] - gray);
            }
        }
      else if (any > 0.0f)
        {
          babl_process (from_lab, colors, pixels, n);

          for (i = 0; i < n; i++)
            if (match[i] > 0.0f)
              for (c = 0; c < 3; c++)
                dest[4 * i + c] += match[i] * (pixels[4 * i + c] -
                                               dest[4 * i + c]);
        }

      dest    += 4 * n;
      samples -= n;
    }

  return TRUE;
}


/*  public functions  */

gint
gimp_replace_color_samples_parse (const gchar            *text,
                                  GimpReplaceColorSample *samples)
{
  gint n = 0;

  while (text && n < GIMP_REPLACE_COLOR_MAX_SAMPLES &&
         (*text == '+' || *text == '-'))
    {
      gint i;

      samples[n].leave = (*text++ == '-');

      for (i = 0; i < 3; i++)
        {
          gchar   *end;
          gdouble  value = g_ascii_strtod (text, &end);

          /*  it can come from a file, so don't trust it  */
          if (end == text || ! isfinite (value) || fabs (value) > 1000.0)
            return n;

          samples[n].lab[i] = value;
          text = end;
        }

      n++;

      if (*text != ';')
        break;

      text++;
    }

  return n;
}

gchar *
gimp_replace_color_samples_format (const GimpReplaceColorSample *samples,
                                   gint                          n_samples)
{
  GString *text = g_string_new (NULL);
  gint     i, j;

  for (i = 0; i < n_samples; i++)
    {
      if (i > 0)
        g_string_append_c (text, ';');

      g_string_append_c (text, samples[i].leave ? '-' : '+');

      for (j = 0; j < 3; j++)
        {
          gchar number[G_ASCII_DTOSTR_BUF_SIZE];

          /*  the same text in every language  */
          g_ascii_formatd (number, sizeof (number), "%.2f", samples[i].lab[j]);

          if (j > 0)
            g_string_append_c (text, ' ');

          g_string_append (text, number);
        }
    }

  return g_string_free (text, FALSE);
}

gchar *
gimp_replace_color_samples_pick (const gchar  *text,
                                 const gfloat *lab,
                                 gboolean      leave)
{
  GimpReplaceColorSample samples[GIMP_REPLACE_COLOR_MAX_SAMPLES + 1];
  gint                   n = gimp_replace_color_samples_parse (text, samples);
  gint                   n_kept = 0;
  gint                   i;

  /*  the newest click counts  */
  for (i = 0; i < n; i++)
    {
      const gfloat *old = samples[i].lab;

      if (sqrt (SQR (old[0] - lab[0]) +
                SQR (old[1] - lab[1]) +
                SQR (old[2] - lab[2])) > SAME_COLOR)
        samples[n_kept++] = samples[i];
    }

  for (i = 0; i < 3; i++)
    samples[n_kept].lab[i] = lab[i];
  samples[n_kept].leave = leave;
  n_kept++;

  /*  no room is left, forget the oldest  */
  i = MAX (0, n_kept - GIMP_REPLACE_COLOR_MAX_SAMPLES);

  return gimp_replace_color_samples_format (samples + i, n_kept - i);
}
