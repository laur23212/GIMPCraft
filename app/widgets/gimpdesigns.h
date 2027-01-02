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

/* gimpdesigns.h — see gimpdesigns.c */

#pragma once


/*  What someone wants to do with it, not how large the page is  */
typedef enum
{
  GIMP_DESIGN_ALL,
  GIMP_DESIGN_WEDDING,
  GIMP_DESIGN_CELEBRATE,
  GIMP_DESIGN_PHOTOS,
  GIMP_DESIGN_SELL,
  GIMP_DESIGN_EVENT,
  GIMP_DESIGN_SOCIAL,
  GIMP_DESIGN_VIDEO,
  GIMP_DESIGN_WORK,
  GIMP_DESIGN_BRAND,
  GIMP_DESIGN_WALL,
  GIMP_DESIGN_BOOKMARK,
  GIMP_DESIGN_COVER,
  GIMP_DESIGN_TICKET,
  GIMP_DESIGN_BANNER,
  GIMP_DESIGN_PLAN,
  GIMP_DESIGN_DIPLOMA,
  GIMP_DESIGN_UNIVERSITY,
  GIMP_DESIGN_CONFERENCE,
  GIMP_DESIGN_SEATING,
  GIMP_DESIGN_BABY,
  GIMP_DESIGN_NURSERY,
  GIMP_DESIGN_SCHOOL,
  GIMP_DESIGN_CAMPUS,
  GIMP_DESIGN_OWN,
  GIMP_DESIGN_N_PURPOSES
} GimpDesignPurpose;

typedef struct
{
  const gchar       *path;      /*  without the extension  */
  const gchar       *name;      /*  not translated yet     */
  const gchar       *format;
  GimpDesignPurpose  purpose;
  gboolean           own;       /*  the user made it, @path is a file  */
} GimpDesign;


/*  a picture of the folder "elements"  */
GdkPixbuf        * gimp_designs_load_element    (const gchar       *name);

const GimpDesign * gimp_designs_get             (gint              *n_designs);
/*  Those to show: what the user made, then all that were not deleted  */
GPtrArray        * gimp_designs_list            (void);
GPtrArray        * gimp_designs_find            (const gchar       *text);
gboolean           gimp_designs_has_text        (const gchar       *known,
                                                 const gchar       *text);
/*  translated  */
const gchar      * gimp_design_purpose_get_name (GimpDesignPurpose  purpose);

/*  calls @changed (@object) when other templates are there now  */
void               gimp_designs_connect         (GCallback           changed,
                                                 GObject            *object);
gboolean           gimp_design_is_deleted       (const GimpDesign  *design);

GFile            * gimp_design_get_file         (const GimpDesign  *design);
GFile            * gimp_design_get_preview      (const GimpDesign  *design);
GimpImage        * gimp_design_load             (const GimpDesign  *design,
                                                 GimpContext       *context,
                                                 gboolean          *complete,
                                                 GError           **error);
GimpImage        * gimp_design_open             (const GimpDesign  *design,
                                                 GimpContext       *context,
                                                 GObject           *monitor,
                                                 GimpPDBStatusType *status,
                                                 GError           **error);
gboolean           gimp_design_matches          (const GimpDesign  *design,
                                                 const gchar       *text);
