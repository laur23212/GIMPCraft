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
/* gimpsplitlayouts.h — The split screens: how a page is divided between photos.
 *
 * exports: gimp_split_layouts_get(), gimp_split_layout_find(),
 *          gimp_split_layout_draw_cell(), gimp_split_layout_draw_page(),
 *          gimp_split_layout_get_cell_rect()
 * used_by: app/core/gimpimage-split.c, app/display/gimpeasysplit.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
 */

#pragma once


/*  Parts of the shorter side of the page  */
typedef struct
{
  gdouble gap;     /*  between the photos            */
  gdouble edge;    /*  around all of them            */
  gdouble round;   /*  the radius of the corners     */
  guint32 color;   /*  what is seen there, 0xrrggbb  */
} GimpSplitSettings;

typedef struct
{
  const gchar       *id;       /*  is saved in files, so it never changes  */
  const gchar       *name;
  gint               n_cells;
  gboolean           stylized;
  GimpSplitSettings  settings; /*  what looks best                         */
  gint               style;
  const gchar       *clip;
  const gchar       *cells;
} GimpSplitLayout;


const GimpSplitLayout * gimp_split_layouts_get     (gint                    *n_layouts);
const GimpSplitLayout * gimp_split_layout_find     (const gchar             *id);

/*  Paints where the photo of the cell is seen, with the source of @cr. The page
 *  begins at 0, 0
 */
void    gimp_split_layout_draw_cell     (const GimpSplitLayout   *layout,
                                         const GimpSplitSettings *settings,
                                         gint                     cell,
                                         cairo_t                 *cr,
                                         gint                     width,
                                         gint                     height);
/*  Paints what is below the photos: the color, paper, a film  */
void    gimp_split_layout_draw_page     (const GimpSplitLayout   *layout,
                                         const GimpSplitSettings *settings,
                                         cairo_t                 *cr,
                                         gint                     width,
                                         gint                     height);
/*  All that the cell can ever show with other settings, so that no part of it is
 *  empty when they are changed
 */
void    gimp_split_layout_get_cell_rect (const GimpSplitLayout   *layout,
                                         const GimpSplitSettings *settings,
                                         gint                     cell,
                                         gint                     width,
                                         gint                     height,
                                         GeglRectangle           *rect);
