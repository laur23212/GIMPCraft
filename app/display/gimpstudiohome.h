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

/* gimpstudiohome.h — see gimpstudiohome.c */

#pragma once


/*  The usual sizes, in the order in which they are needed most  */
typedef struct
{
  const gchar *name;
  const gchar *text;
  const gchar *icon;
  gint         width;
  gint         height;
  gdouble      resolution;
  guint32      color;
} GimpStudioFormat;


const GimpStudioFormat * gimp_studio_get_formats (gint        *n_formats);

/*  @back is called by the button that leaves it  */
GtkWidget              * gimp_studio_home_new    (GimpContext *context,
                                                  GtkWidget   *easy_panel,
                                                  GCallback    back,
                                                  gpointer     back_data);
