/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpimage-marks.c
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

#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "gimperror.h"
#include "gimpguide.h"
#include "gimpimage.h"
#include "gimpimage-guides.h"
#include "gimpimage-marks.h"
#include "gimpimage-undo.h"
#include "gimppickable.h"
#include "gimpprojection.h"

#include "gimp-intl.h"


static const gchar * const parasite_names[GIMP_N_MARK_TYPES] =
{
  "gimpcraft-notes",
  "gimpcraft-count",
  "gimpcraft-slices"
};


GimpMark *
gimp_mark_new (gdouble      x,
               gdouble      y,
               gdouble      width,
               gdouble      height,
               const gchar *text)
{
  GimpMark *mark = g_new (GimpMark, 1);

  mark->x      = x;
  mark->y      = y;
  mark->width  = width;
  mark->height = height;
  mark->text   = g_strdup (text ? text : "");

  return mark;
}

void
gimp_mark_free (GimpMark *mark)
{
  g_free (mark->text);
  g_free (mark);
}

/*  One line per mark: four numbers, and the text with C escapes  */
GPtrArray *
gimp_image_get_marks (GimpImage    *image,
                      GimpMarkType  type)
{
  GPtrArray          *marks;
  const GimpParasite *parasite;
  const gchar        *data;
  guint32             size;
  gchar              *string;
  gchar             **lines;
  gint                i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (type < GIMP_N_MARK_TYPES, NULL);

  marks = g_ptr_array_new_with_free_func ((GDestroyNotify) gimp_mark_free);

  parasite = gimp_image_parasite_find (image, parasite_names[type]);

  if (! parasite)
    return marks;

  data   = gimp_parasite_get_data (parasite, &size);
  string = g_strndup (data, size);
  lines  = g_strsplit (string, "\n", -1);

  for (i = 0; lines[i]; i++)
    {
      gdouble  values[4];
      gchar   *pos = lines[i];
      gchar   *text;
      gint     k;

      for (k = 0; k < 4; k++)
        {
          gchar *end;

          values[k] = g_ascii_strtod (pos, &end);

          if (end == pos || *end != ' ' || ! isfinite (values[k]))
            break;

          pos = end + 1;
        }

      if (k < 4)
        continue;

      text = g_strcompress (pos);

      if (g_utf8_validate (text, -1, NULL))
        g_ptr_array_add (marks, gimp_mark_new (values[0], values[1],
                                               MAX (values[2], 0.0),
                                               MAX (values[3], 0.0), text));
      g_free (text);
    }

  g_strfreev (lines);
  g_free (string);

  return marks;
}

void
gimp_image_set_marks (GimpImage    *image,
                      GimpMarkType  type,
                      GPtrArray    *marks,
                      const gchar  *undo_desc)
{
  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (type < GIMP_N_MARK_TYPES);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC, undo_desc);

  if (marks && marks->len > 0)
    {
      GString      *string = g_string_new (NULL);
      GimpParasite *parasite;
      guint         i;

      for (i = 0; i < marks->len; i++)
        {
          const GimpMark *mark      = g_ptr_array_index (marks, i);
          gdouble         values[4] = { mark->x,     mark->y,
                                        mark->width, mark->height };
          gchar          *text      = g_strescape (mark->text, NULL);
          gint            k;

          for (k = 0; k < 4; k++)
            {
              gchar buffer[G_ASCII_DTOSTR_BUF_SIZE];

              g_string_append (string,
                               g_ascii_formatd (buffer, sizeof (buffer),
                                                "%.4f", values[k]));
              g_string_append_c (string, ' ');
            }

          g_string_append (string, text);
          g_string_append_c (string, '\n');
          g_free (text);
        }

      parasite = gimp_parasite_new (parasite_names[type],
                                    GIMP_PARASITE_PERSISTENT |
                                    GIMP_PARASITE_UNDOABLE,
                                    string->len, string->str);
      gimp_image_parasite_attach (image, parasite, TRUE);
      gimp_parasite_free (parasite);
      g_string_free (string, TRUE);
    }
  else if (gimp_image_parasite_find (image, parasite_names[type]))
    {
      gimp_image_parasite_detach (image, parasite_names[type], TRUE);
    }

  gimp_image_undo_group_end (image);
}

void
gimp_image_transform_marks (GimpImage         *image,
                            const GimpMatrix3 *matrix)
{
  gint width, height;
  gint type;

  g_return_if_fail (GIMP_IS_IMAGE (image));
  g_return_if_fail (matrix != NULL);

  width  = gimp_image_get_width  (image);
  height = gimp_image_get_height (image);

  for (type = 0; type < GIMP_N_MARK_TYPES; type++)
    {
      GPtrArray *marks;
      guint      i;

      if (! gimp_image_parasite_find (image, parasite_names[type]))
        continue;

      marks = gimp_image_get_marks (image, type);

      for (i = 0; i < marks->len; )
        {
          GimpMark *mark = g_ptr_array_index (marks, i);
          gdouble   x1   = G_MAXDOUBLE;
          gdouble   y1   = G_MAXDOUBLE;
          gdouble   x2   = -G_MAXDOUBLE;
          gdouble   y2   = -G_MAXDOUBLE;
          gint      k;

          for (k = 0; k < 4; k++)
            {
              gdouble x = mark->x + ((k & 1) ? mark->width  : 0.0);
              gdouble y = mark->y + ((k & 2) ? mark->height : 0.0);

              gimp_matrix3_transform_point (matrix, x, y, &x, &y);

              x1 = MIN (x1, x);
              y1 = MIN (y1, y);
              x2 = MAX (x2, x);
              y2 = MAX (y2, y);
            }

          if (type == GIMP_MARK_SLICE)
            {
              x1 = RINT (CLAMP (x1, 0, width));
              y1 = RINT (CLAMP (y1, 0, height));
              x2 = RINT (CLAMP (x2, 0, width));
              y2 = RINT (CLAMP (y2, 0, height));
            }

          if ((type == GIMP_MARK_SLICE && (x2 - x1 < 1.0 || y2 - y1 < 1.0)) ||
              x1 < 0.0 || x1 > width || y1 < 0.0 || y1 > height)
            {
              g_ptr_array_remove_index (marks, i);
              continue;
            }

          mark->x      = x1;
          mark->y      = y1;
          mark->width  = x2 - x1;
          mark->height = y2 - y1;

          i++;
        }

      gimp_image_set_marks (image, type, marks, NULL);
      g_ptr_array_unref (marks);
    }
}

static gint
compare_positions (gconstpointer a,
                   gconstpointer b)
{
  return *(const gint *) a - *(const gint *) b;
}

GPtrArray *
gimp_image_get_slices_from_guides (GimpImage *image)
{
  GPtrArray *marks;
  GArray    *pos[2];
  GList     *list;
  gint       size[2];
  guint      i, j;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  marks   = g_ptr_array_new_with_free_func ((GDestroyNotify) gimp_mark_free);
  size[0] = gimp_image_get_width  (image);
  size[1] = gimp_image_get_height (image);

  for (i = 0; i < 2; i++)
    {
      gint zero = 0;

      pos[i] = g_array_new (FALSE, FALSE, sizeof (gint));
      g_array_append_val (pos[i], zero);
      g_array_append_val (pos[i], size[i]);
    }

  for (list = gimp_image_get_guides (image); list; list = g_list_next (list))
    {
      gint axis = (gimp_guide_get_orientation (list->data) ==
                   GIMP_ORIENTATION_VERTICAL) ? 0 : 1;
      gint p    = gimp_guide_get_position (list->data);

      if (p > 0 && p < size[axis])
        g_array_append_val (pos[axis], p);
    }

  g_array_sort (pos[0], compare_positions);
  g_array_sort (pos[1], compare_positions);

  for (j = 0; j + 1 < pos[1]->len; j++)
    for (i = 0; i + 1 < pos[0]->len; i++)
      {
        gint   x1 = g_array_index (pos[0], gint, i);
        gint   x2 = g_array_index (pos[0], gint, i + 1);
        gint   y1 = g_array_index (pos[1], gint, j);
        gint   y2 = g_array_index (pos[1], gint, j + 1);

        if (x2 > x1 && y2 > y1)
          {
            gchar *name = g_strdup_printf (_("Slice %d"), marks->len + 1);

            g_ptr_array_add (marks, gimp_mark_new (x1, y1, x2 - x1, y2 - y1,
                                                   name));
            g_free (name);
          }
      }

  g_array_free (pos[0], TRUE);
  g_array_free (pos[1], TRUE);

  return marks;
}

gint
gimp_image_export_marks (GimpImage  *image,
                         GPtrArray  *marks,
                         GFile      *folder,
                         GError    **error)
{
  GimpPickable *pickable;
  gchar        *path;
  gint          n_files = 0;
  guint         i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), -1);
  g_return_val_if_fail (marks != NULL, -1);
  g_return_val_if_fail (G_IS_FILE (folder), -1);
  g_return_val_if_fail (error == NULL || *error == NULL, -1);

  path = g_file_get_path (folder);

  if (! path)
    {
      g_set_error_literal (error, GIMP_ERROR, GIMP_FAILED,
                           _("Files can only be saved in a folder on this "
                             "computer."));
      return -1;
    }

  pickable = GIMP_PICKABLE (gimp_image_get_projection (image));
  gimp_pickable_flush (pickable);

  for (i = 0; i < marks->len; i++)
    {
      const GimpMark *mark = g_ptr_array_index (marks, i);
      GeglRectangle   rect;
      GdkPixbuf      *pixbuf;
      gchar          *name;
      gchar          *filename;
      gint            n;
      gboolean        success;

      rect.x      = RINT (mark->x);
      rect.y      = RINT (mark->y);
      rect.width  = RINT (mark->width);
      rect.height = RINT (mark->height);

      if (! gegl_rectangle_intersect (&rect, &rect,
                                      GEGL_RECTANGLE (0, 0,
                                                      gimp_image_get_width  (image),
                                                      gimp_image_get_height (image))))
        continue;

      pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8,
                               rect.width, rect.height);

      if (! pixbuf)
        {
          g_set_error_literal (error, GIMP_ERROR, GIMP_FAILED,
                               _("There is not enough memory."));
          g_free (path);
          return -1;
        }

      gegl_buffer_get (gimp_pickable_get_buffer (pickable), &rect, 1.0,
                       babl_format ("R'G'B'A u8"),
                       gdk_pixbuf_get_pixels (pixbuf),
                       gdk_pixbuf_get_rowstride (pixbuf), GEGL_ABYSS_NONE);

      name = g_strstrip (g_strdup (mark->text));
      g_strdelimit (name, "/\\:*?\"<>|\n\r\t", '-');

      if (! *name || *name == '.')
        {
          g_free (name);
          name = g_strdup_printf ("%d", i + 1);
        }

      filename = NULL;

      for (n = 1; ; n++)
        {
          gchar *base = (n == 1 ?
                         g_strdup_printf ("%s.png", name) :
                         g_strdup_printf ("%s-%d.png", name, n));

          g_free (filename);
          filename = g_build_filename (path, base, NULL);
          g_free (base);

          if (! g_file_test (filename, G_FILE_TEST_EXISTS))
            break;
        }

      success = gdk_pixbuf_save (pixbuf, filename, "png", error, NULL);

      g_free (filename);
      g_free (name);
      g_object_unref (pixbuf);

      if (! success)
        {
          g_free (path);
          return -1;
        }

      n_files++;
    }

  g_free (path);

  return n_files;
}
