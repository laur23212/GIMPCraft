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

/* gimpeasywidgets.h — Small parts that the pages of Easy Mode share.
 *
 * exports: see below
 * used_by: app/display/gimpeasypanel.c, gimpeasyfaces.c, gimpeasylooks.c,
 *          gimpeasyportrait.c, gimpdisplayshell-tool-events.c
 * rules:   what they look like is in themes/GIMPCraft/common.css
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | easy mode | created
 */

#pragma once

#include "tools/tools-types.h"


typedef void (* GimpEasyColorFunc) (GeglColor *color,
                                    gpointer   data);
typedef void (* GimpEasyFilesFunc) (GSList    *files,
                                    gpointer   data);

/*  @style is a class of the theme, or NULL  */
GtkWidget * gimp_easy_label_new         (const gchar       *text,
                                         const gchar       *style);

/*  @text_label is the second line, which can change  */
GtkWidget * gimp_easy_card_new          (const gchar       *icon_name,
                                         const gchar       *title,
                                         const gchar       *text,
                                         GtkWidget        **text_label);

GtkWidget * gimp_easy_slider_new        (const gchar       *title,
                                         gdouble            lower,
                                         gdouble            upper,
                                         GtkAdjustment    **adjustment);
/*  A mark with a text below, the handle stops there for a moment  */
void        gimp_easy_slider_add_mark   (GtkWidget         *slider,
                                         gdouble            value,
                                         const gchar       *text);

/*  @colors are 0xrrggbb. @any_color is the button for all the other ones, NULL
 *  makes one
 */
GtkWidget * gimp_easy_colors_new        (const guint32     *colors,
                                         gint               n_colors,
                                         GtkWidget         *any_color,
                                         GimpEasyColorFunc  func,
                                         gpointer           data);
/*  shows @color as the one in use, without calling @func  */
void        gimp_easy_colors_set_color  (GtkWidget         *colors,
                                         GeglColor         *color);
GeglColor * gimp_easy_color_new         (guint32            rgb);

/*  Whose face the jobs are for. Invisible if there is only one. The choice is
 *  kept with the image, so all pages have the same.
 */
GtkWidget * gimp_easy_face_chooser_new  (GCallback          changed,
                                         gpointer           data);
void        gimp_easy_face_chooser_update
                                        (GtkWidget         *chooser,
                                         GimpImage         *image);
gint        gimp_easy_get_face          (GimpImage         *image);
/*  or was it not said yet for whom it is, although there are several people?  */
gboolean    gimp_easy_is_face_chosen    (GimpImage         *image);

void        gimp_easy_choose_picture    (GtkWidget         *widget,
                                         const gchar       *title,
                                         GimpEasyFilesFunc  func,
                                         gpointer           data);

/*  Tools and filters work on the photo, not on what a job has added  */
void        gimp_easy_select_photo      (GimpImage         *image);
/*  The same for texts, shapes and drawings  */
void        gimp_easy_leave_decoration  (GimpImage         *image);
/*  Before a tool starts. Nobody has to know that a text has no pixels.  */
void        gimp_easy_prepare_layer     (GimpImage         *image,
                                         GimpTool          *tool,
                                         GdkModifierType    state);
