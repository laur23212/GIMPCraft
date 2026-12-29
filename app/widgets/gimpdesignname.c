/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpdesignname.c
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

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets-types.h"

#include "core/gimpimage.h"
#include "core/gimpitem.h"

#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "gimpdesignname.h"


/*  Templates leave a note on their texts, see design_builder.py  */
#define NOTE     "gimpcraft-text"
#define IS_TITLE "\"name\": \"Title\""
#define LONGEST  80


static gchar *
design_title (GimpImage *image)
{
  GList *layers = gimp_image_get_layer_list (image);
  GList *list;
  gchar *title  = NULL;

  for (list = layers; list && ! title; list = g_list_next (list))
    {
      const GimpParasite *note;
      const gchar        *data;
      guint32             size;
      GimpText           *text;
      gchar              *string;

      if (! gimp_item_is_text_layer (list->data) ||
          ! gimp_item_is_visible (list->data))
        continue;

      note = gimp_item_parasite_find (list->data, NOTE);
      if (! note)
        continue;

      data = gimp_parasite_get_data (note, &size);
      if (! data || ! g_strstr_len (data, size, IS_TITLE))
        continue;

      text = gimp_text_layer_get_text (list->data);
      g_object_get (text, "text", &string, NULL);
      title = string;
    }

  g_list_free (layers);

  return title;
}

/**
 * gimp_design_get_name_file:
 * @image: an image which has no file yet
 *
 * Returns: (transfer none): a file with the title of a design as its name,
 *          "Faith and science", or the usual "Untitled"
 */
GFile *
gimp_design_get_name_file (GimpImage *image)
{
  gchar   *title;
  GString *name;
  gchar   *c;
  gint     length = 0;
  GFile   *file;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  title = design_title (image);
  name  = g_string_new (NULL);

  /*  No signs that a system does not allow, and no dot, after that one comes
   *  the type of the file
   */
  for (c = title; c && *c && length < LONGEST; c = g_utf8_next_char (c))
    {
      gunichar letter = g_utf8_get_char (c);

      if (g_unichar_isspace (letter) || g_unichar_iscntrl (letter) ||
          (letter < 128 && strchr ("\\/:*?\"<>|.", letter)))
        {
          if (name->len > 0 && name->str[name->len - 1] != ' ')
            g_string_append_c (name, ' ');
        }
      else
        {
          g_string_append_unichar (name, letter);
          length++;
        }
    }

  g_free (title);
  g_strchomp (name->str);

  if (! *name->str)
    {
      g_string_free (name, TRUE);
      return gimp_image_get_untitled_file (image);
    }

  file = g_file_new_for_path (name->str);
  g_string_free (name, TRUE);

  g_object_set_data_full (G_OBJECT (image), "gimp-design-name-file", file,
                          (GDestroyNotify) g_object_unref);

  return file;
}
