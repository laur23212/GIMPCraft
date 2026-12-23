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

#pragma once


/*  Where everything is, in pixels  */
typedef struct
{
  gint         left;    /*  the space of the panels  */
  gint         right;
  gint         top;

  GdkRectangle canvas;
  gdouble      x;       /*  the corner of the image  */
  gdouble      y;
  gdouble      scale;   /*  0.0 without an image     */
} GimpLayoutPlaces;

typedef void (* GimpLayoutMeasureFunc) (GimpLayoutPlaces *places,
                                        gpointer          data);
typedef void (* GimpLayoutChangeFunc)  (gpointer          data);


GtkWidget * gimp_layout_transition_new (GtkWidget             *content);

void        gimp_layout_transition_run (GtkWidget             *transition,
                                        GimpLayoutMeasureFunc  measure,
                                        GimpLayoutChangeFunc   change,
                                        GimpLayoutChangeFunc   settle,
                                        gpointer               data);
