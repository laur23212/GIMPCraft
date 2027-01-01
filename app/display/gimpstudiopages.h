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

/* gimpstudiopages.h — see gimpstudiopages.c */

#pragma once


GtkWidget * gimp_studio_templates_new       (GimpContext       *context);
GtkWidget * gimp_studio_elements_new        (GimpContext       *context);
GtkWidget * gimp_studio_text_new            (GimpContext       *context);
GtkWidget * gimp_studio_uploads_new         (GimpContext       *context);
GtkWidget * gimp_studio_page_colors_new     (GimpContext       *context);
GtkWidget * gimp_studio_backgrounds_new     (GimpContext       *context);

/*  @width or @height is -1, that side is as long as the picture needs. The
 *  picture is only read when it is seen.
 */
GtkWidget * gimp_studio_design_button_new   (GimpContext       *context,
                                             const GimpDesign  *design,
                                             gint               width,
                                             gint               height);

/*  What the Studio calls it while it has no file  */
void        gimp_studio_image_set_name     (GimpImage         *image,
                                            const gchar       *name);

/*  A new white page, which goes away again if a template is chosen instead  */
void        gimp_studio_new_page            (GimpContext       *context,
                                             gint               width,
                                             gint               height,
                                             gdouble            resolution,
                                             const gchar       *name);
/*  Selects it and shows its handles, so that it can be dragged at once  */
void        gimp_studio_choose_layer        (GimpContext       *context,
                                             GimpImage         *image,
                                             GimpLayer         *layer);
/*  Puts a picture on the page, not larger than the page  */
/*  What a click on the button adds can also be dragged to a place on the page  */
void        gimp_studio_make_draggable      (GtkWidget         *button,
                                             GimpContext       *context);
/*  Where it was dropped, if what is added came later than that  */
void        gimp_studio_move_to_drop        (GtkWidget         *button,
                                             GimpContext       *context);
/*  Of the file, of the template that it began with, or "Untitled design". Free it  */
gchar     * gimp_studio_get_design_name     (GimpImage         *image);
/*  A little beside it, so that it is seen that there are two  */
void        gimp_studio_duplicate           (GimpContext       *context);
void        gimp_studio_add_picture         (GimpContext       *context,
                                             GFile             *file);

/*  A copy of the design in another size, everything keeps its proportions  */
void        gimp_studio_resize_copy         (GimpContext       *context,
                                             gint               width,
                                             gint               height);

/*  With a photo, what is seen where its background was taken away  */
void        gimp_studio_set_page_color      (GimpContext       *context,
                                             GeglColor         *color);

/*  The layer at the bottom, if it is all of one color  */
GimpLayer * gimp_studio_get_plain_page      (GimpImage         *image,
                                             GeglColor        **color);
