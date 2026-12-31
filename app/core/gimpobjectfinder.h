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

/* gimpobjectfinder.h — Finds objects with a neural network.
 *
 * exports: gimp_object_finder_reduce(), gimp_object_finder_prepare(),
 *          gimp_object_finder_find(), gimp_object_finder_is_available()
 *          gimp_object_finder_find_cancelable()
 *          gimp_object_finder_ask(), gimp_object_finder_render()
 *          gimp_object_finder_get_features()
 * used_by: app/core/gimpimage-select-search.c → answer
 *          app/core/gimppersonparts.cc — hair and clothes
 *          app/tools/gimpselectpreview.c
 * rules:   returns NULL when there is no network, callers need a fallback
 *          any thread can call it. It remembers the last images, so to ask
 *          again about one of them takes a moment only
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | object-selection | created
 */

#pragma once

G_BEGIN_DECLS


/*  the network looks at images of this size  */
#define GIMP_OBJECT_FINDER_SIZE 1024


/*  A click on a sleeve can mean each of these  */
typedef enum
{
  GIMP_OBJECT_PART,     /*  the smallest thing that was pointed at           */
  GIMP_OBJECT_WHOLE,    /*  what looks most like an object                   */
  GIMP_OBJECT_LARGEST   /*  a person with clothes, shoes and what they hold  */
} GimpObjectExtent;


gboolean     gimp_object_finder_is_available (void);
GeglBuffer * gimp_object_finder_reduce  (GeglBuffer          *colors);
gboolean     gimp_object_finder_prepare (GeglBuffer          *reduced);
GeglBuffer * gimp_object_finder_find    (GeglBuffer          *colors,
                                         GeglBuffer          *reduced,
                                         const GeglRectangle *bounds,
                                         const gdouble       *points,
                                         gint                 n_points,
                                         GimpObjectExtent     extent,
                                         gboolean             smooth_edges);
GeglBuffer * gimp_object_finder_find_cancelable
                                        (GeglBuffer          *colors,
                                         GeglBuffer          *reduced,
                                         const GeglRectangle *bounds,
                                         const gdouble       *points,
                                         gint                 n_points,
                                         GimpObjectExtent     extent,
                                         gboolean             smooth_edges,
                                         gboolean            *closer,
                                         GimpAsync           *async);
/*  @points are first @n_on ones which are on it, then @n_away ones which are not  */
GeglBuffer * gimp_object_finder_find_between
                                        (GeglBuffer          *colors,
                                         const gdouble       *points,
                                         gint                 n_on,
                                         gint                 n_away);


/*  For who wants to decide alone: all three answers, as they are  */
#define GIMP_OBJECT_FINDER_ANSWERS   3
#define GIMP_OBJECT_FINDER_MASK_SIZE 256

gboolean     gimp_object_finder_ask     (GeglBuffer          *reduced,
                                         const GeglRectangle *extent,
                                         const gdouble       *points,
                                         gint                 n_on,
                                         gint                 n_away,
                                         gfloat              *scores,
                                         gfloat              *masks);
/*  What the network knows about each of 64 x 64 parts of the image, 256 numbers
 *  for each. They are planes, one after the other
 */
#define GIMP_OBJECT_FINDER_FEATURES     256
#define GIMP_OBJECT_FINDER_FEATURE_SIZE 64

gboolean     gimp_object_finder_get_features
                                        (GeglBuffer          *reduced,
                                         gfloat              *features);
GeglBuffer * gimp_object_finder_render  (GeglBuffer          *colors,
                                         const gfloat        *mask);


G_END_DECLS
