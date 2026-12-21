/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * plug-in-menu-path.c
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

#include <gio/gio.h>

#include "libgimpbase/gimpbase.h"

#include "plug-in-types.h"

#include "plug-in-menu-path.h"


typedef struct _MenuPathMapping MenuPathMapping;

struct _MenuPathMapping
{
  const gchar *orig_path;
  const gchar *label;
  const gchar *mapped_path;
  gboolean     relocated;    /*  still a valid path, only our menu differs  */
};


static const MenuPathMapping menu_path_mappings[] =
{
  { "<Image>/File/Acquire",               NULL, "<Image>/File/Create/Acquire",      FALSE },
  { "<Image>/File/New",                   NULL, "<Image>/File/Create",              FALSE },
  { "<Image>/Image/Mode/Color Profile",   NULL, "<Image>/Image/Color Management",   FALSE },

  /*  The menus are arranged differently than in upstream GIMP, keep the
   *  paths used by existing plug-ins and GEGL operations working.
   */
  { "<Image>/Filters/Development",        NULL, "<Image>/Plugins",                  TRUE  },
  { "<Image>/Filters",                    NULL, "<Image>/Filter",                   TRUE  },
  { "<Image>/Colors",                     NULL, "<Image>/Image/Adjustments",        TRUE  },
  { "<Image>/Tools",                      NULL, "<Image>/Plugins",                  TRUE  },
  { "<Image>/Windows",                    NULL, "<Image>/Window",                   TRUE  },
  { "<Image>/Image/Transform",            NULL, "<Image>/Image/Image Rotation",     TRUE  },
  { "<Image>/Image/[Arrange]",            NULL, "<Image>/Layer/[Arrange]",          TRUE  },
  { "<Image>/Layer/Stack",                NULL, "<Image>/Layer/Arrange",            TRUE  },
  { "<Image>/Edit/Paste as",              NULL, "<Image>/Edit/Paste Special",       TRUE  },
  { "<Image>/Select/[Modify]",            NULL, "<Image>/Select/Modify",            TRUE  },
  { NULL, NULL, NULL, FALSE }
};


gchar *
plug_in_menu_path_map (const gchar *menu_path,
                       const gchar *menu_label)
{
  const MenuPathMapping *mapping;
  gchar                 *stripped_label = NULL;

  g_return_val_if_fail (menu_path != NULL, NULL);

  if (menu_label)
    stripped_label = gimp_strip_uline (menu_label);

  for (mapping = menu_path_mappings; mapping->orig_path; mapping++)
    {
      if (g_str_has_prefix (menu_path, mapping->orig_path))
        {
          gint   orig_len = strlen (mapping->orig_path);
          gchar *mapped_path;

          /*  if the mapping has a label, only map if the passed label
           *  is identical and the paths' lengths match exactly.
           */
          if (mapping->label &&
              (! stripped_label               ||
               strlen (menu_path) != orig_len ||
               strcmp (mapping->label, stripped_label)))
            {
              continue;
            }

          if (strlen (menu_path) > orig_len)
            mapped_path = g_strconcat (mapping->mapped_path,
                                       menu_path + orig_len,
                                       NULL);
          else
            mapped_path = g_strdup (mapping->mapped_path);

#if GIMP_UNSTABLE
          if (! mapping->relocated)
            {
              gchar *orig;
              gchar *mapped;

              if (menu_label)
                {
                  orig   = g_strdup_printf ("%s/%s", menu_path,   stripped_label);
                  mapped = g_strdup_printf ("%s/%s", mapped_path, stripped_label);
                }
              else
                {
                  orig   = g_strdup (menu_path);
                  mapped = g_strdup (mapped_path);
                }

              g_printerr (" mapped '%s' to '%s'\n", orig, mapped);

              g_free (orig);
              g_free (mapped);
            }
#endif

          g_free (stripped_label);

          return mapped_path;
        }
    }

  g_free (stripped_label);

  return g_strdup (menu_path);
}
