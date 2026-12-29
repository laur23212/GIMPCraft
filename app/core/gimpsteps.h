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

/* gimpsteps.h — Remembers what is done to a photo, to do it again with others.
 *
 * exports: gimp_steps_*()
 * used_by: app/dialogs/steps-dialog.c — the window for it
 *          app/widgets/gimpaction-history.c, app/tools/gimpfiltertool.c,
 *          app/tools/gimpcroptool.c, app/actions/image-commands.c,
 *          app/display/gimpeasypanel.c — tell what was done
 * rules:   see the .c file
 */

#pragma once


/*  what can be told with gimp_steps_record()  */
#define GIMP_STEP_ACTION      "action"        /*  name                       */
#define GIMP_STEP_FILTER      "filter"        /*  gimp_steps_record_filter() */
#define GIMP_STEP_CROP        "crop"          /*  gimp_steps_record_crop()   */
#define GIMP_STEP_SCALE       "scale"         /*  width height               */
#define GIMP_STEP_SMART_SIZE  "smart-size"    /*  width height               */
#define GIMP_STEP_SMART_SHAPE "smart-shape"   /*  width height               */
#define GIMP_STEP_SHAPE       "shape"         /*  width height               */
#define GIMP_STEP_BORDER      "border"        /*  1 for an instant photo     */
#define GIMP_STEP_ID_PHOTO    "id-photo"      /*  size                       */
#define GIMP_STEP_STRAIGHTEN  "straighten"

typedef struct
{
  gchar    *label;
  gboolean  repeated;       /*  FALSE if only this photo has it  */
} GimpStepInfo;

typedef void (* GimpStepsFunc) (gpointer data);


void        gimp_steps_start         (GimpImage        *image);
/*  @func is called when there is something new to show  */
void        gimp_steps_watch         (GimpStepsFunc     func,
                                      gpointer          data);
/*  NULL if nothing is recorded  */
GimpImage * gimp_steps_get_image     (void);
/*  GimpStepInfo, free it with gimp_step_info_free()  */
GList     * gimp_steps_list          (void);
void        gimp_step_info_free      (GimpStepInfo     *info);
/*  Also stops when it could not be saved  */
gboolean    gimp_steps_stop          (GFile            *file,
                                      GError          **error);
void        gimp_steps_cancel        (void);

/*  These do nothing if this image is not recorded  */
void        gimp_steps_record        (GimpImage        *image,
                                      const gchar      *kind,
                                      const gchar      *label,
                                      const gchar      *format,
                                      ...) G_GNUC_PRINTF (4, 5);
void        gimp_steps_record_action (Gimp             *gimp,
                                      const gchar      *name,
                                      const gchar      *label);
void        gimp_steps_record_filter (GimpDrawable     *drawable,
                                      const gchar      *label,
                                      const gchar      *operation,
                                      GObject          *config,
                                      gboolean          non_destructive);
void        gimp_steps_record_crop   (GimpImage        *image,
                                      gdouble           x,
                                      gdouble           y,
                                      gdouble           width,
                                      gdouble           height);

GFile     * gimp_steps_get_folder    (void);
/*  "Brighter, Crop, Ana & Paul", for a list  */
gchar     * gimp_steps_describe      (Gimp             *gimp,
                                      GFile            *file);
/*  Is there a command that only works on a photo which can be seen?  */
gboolean    gimp_steps_need_display  (Gimp             *gimp,
                                      GFile            *file);
/*  One step to undo. The image must be the active one, as if someone did it.
 *  Returns FALSE if the file can't be read.
 */
gboolean    gimp_steps_play          (Gimp             *gimp,
                                      GFile            *file,
                                      GimpImage        *image,
                                      GimpContext      *context,
                                      GError          **error);
