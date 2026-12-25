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

/* gimpcolorlookup.c — Reads and applies .cube files.
 *
 * exports: see gimpcolorlookup.h
 * used_by: see gimpcolorlookup.h
 * rules:   The files come from anywhere: check every size and number.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gio/gio.h>

#include "gimpcolorlookup.h"

#include "gimp-intl.h"


#define MAX_SIZE_3D 129
#define MAX_SIZE_1D 65536


struct _GimpColorLookup
{
  gboolean  cube;       /*  or a curve for each channel  */
  gint      size;
  gfloat    min[3];
  gfloat    max[3];
  gfloat   *values;
};


static gboolean
parse_floats (const gchar *line,
              gfloat      *values)
{
  gint i;

  for (i = 0; i < 3; i++)
    {
      gchar *end;

      values[i] = g_ascii_strtod (line, &end);

      if (end == line || ! isfinite (values[i]))
        return FALSE;

      line = end;
    }

  return TRUE;
}

GimpColorLookup *
gimp_color_lookup_parse (const gchar  *text,
                         GError      **error)
{
  GimpColorLookup *lookup;
  gsize            n      = 0;
  gsize            needed = 0;
  gboolean         good   = TRUE;

  g_return_val_if_fail (text != NULL, NULL);

  lookup = g_new0 (GimpColorLookup, 1);
  lookup->max[0] = lookup->max[1] = lookup->max[2] = 1.0f;

  while (*text && good)
    {
      gsize  length = strcspn (text, "\r\n");
      gchar *line   = g_strstrip (g_strndup (text, length));

      if (*line == '\0' || *line == '#' || g_str_has_prefix (line, "TITLE"))
        {
          /*  nothing to do  */
        }
      else if (g_str_has_prefix (line, "LUT_3D_SIZE") ||
               g_str_has_prefix (line, "LUT_1D_SIZE"))
        {
          gint64 size = g_ascii_strtoll (line + strlen ("LUT_3D_SIZE"), NULL, 10);

          lookup->cube = (line[4] == '3');

          good = (! lookup->values && size >= 2 &&
                  size <= (lookup->cube ? MAX_SIZE_3D : MAX_SIZE_1D));

          if (good)
            {
              lookup->size   = size;
              needed         = lookup->cube ? size * size * size : size;
              lookup->values = g_new (gfloat, needed * 3);
            }
        }
      else if (g_str_has_prefix (line, "DOMAIN_MIN"))
        {
          good = parse_floats (line + strlen ("DOMAIN_MIN"), lookup->min);
        }
      else if (g_str_has_prefix (line, "DOMAIN_MAX"))
        {
          good = parse_floats (line + strlen ("DOMAIN_MAX"), lookup->max);
        }
      else if (g_ascii_isalpha (*line))
        {
          /*  something of another program, does not matter  */
        }
      else
        {
          good = (n < needed && parse_floats (line, lookup->values + 3 * n));
          n++;
        }

      g_free (line);
      text += length;
      text += strspn (text, "\r\n");
    }

  if (! good || needed == 0 || n != needed ||
      lookup->max[0] <= lookup->min[0] ||
      lookup->max[1] <= lookup->min[1] ||
      lookup->max[2] <= lookup->min[2])
    {
      g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                           _("This is not a complete .cube file"));
      gimp_color_lookup_free (lookup);

      return NULL;
    }

  return lookup;
}

void
gimp_color_lookup_free (GimpColorLookup *lookup)
{
  g_free (lookup->values);
  g_free (lookup);
}

/*  Between the four corners of the tetrahedron around the color. That keeps
 *  grays gray, eight corners of a box do not.
 */
static void
apply_cube (const GimpColorLookup *lookup,
            const gfloat          *place,
            gfloat                *result)
{
  const gsize   step[3] = { 3, 3 * (gsize) lookup->size,
                            3 * (gsize) lookup->size * lookup->size };
  const gfloat *corner  = lookup->values;
  gfloat        part[3];
  gint          order[3] = { 0, 1, 2 };
  gint          i, c;

#define SWAP(a,b) if (part[order[a]] < part[order[b]]) \
  { gint t = order[a]; order[a] = order[b]; order[b] = t; }

  for (i = 0; i < 3; i++)
    {
      gint index = MIN ((gint) place[i], lookup->size - 2);

      part[i]  = place[i] - index;
      corner  += index * step[i];
    }

  SWAP (0, 1)
  SWAP (1, 2)
  SWAP (0, 1)

#undef SWAP

  for (c = 0; c < 3; c++)
    result[c] = corner[c] * (1.0f - part[order[0]]);

  for (i = 0; i < 3; i++)
    {
      gfloat weight = part[order[i]] - (i < 2 ? part[order[i + 1]] : 0.0f);

      corner += step[order[i]];
      for (c = 0; c < 3; c++)
        result[c] += corner[c] * weight;
    }
}

void
gimp_color_lookup_apply (const GimpColorLookup *lookup,
                         const gfloat          *src,
                         gfloat                *dest,
                         glong                  samples)
{
  gint c;

  while (samples--)
    {
      gfloat place[3];
      gfloat result[3];

      for (c = 0; c < 3; c++)
        {
          gfloat value = (src[c] - lookup->min[c]) / (lookup->max[c] - lookup->min[c]);

          /*  also when it is not a number  */
          value    = value > 0.0f ? MIN (value, 1.0f) : 0.0f;
          place[c] = value * (lookup->size - 1);
        }

      if (lookup->cube)
        {
          apply_cube (lookup, place, result);
        }
      else
        {
          for (c = 0; c < 3; c++)
            {
              gint   index = MIN ((gint) place[c], lookup->size - 2);
              gfloat part  = place[c] - index;

              result[c] = (lookup->values[3 * index + c]       * (1.0f - part) +
                           lookup->values[3 * (index + 1) + c] * part);
            }
        }

      dest[0] = result[0];
      dest[1] = result[1];
      dest[2] = result[2];
      dest[3] = src[3];

      src  += 4;
      dest += 4;
    }
}
