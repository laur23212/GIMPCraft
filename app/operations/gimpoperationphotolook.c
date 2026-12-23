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

/* gimpoperationphotolook.c — Gives a photo a finished look.
 *
 * exports: GimpOperationPhotoLook, "gimp:photo-look"
 * used_by: app/operations/gimp-operations.c, app/core/gimpimage-photo-jobs.c
 * related: app/operations/gimpphotolook.h has the math
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | photo looks | created
 */

#include "config.h"

#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>
#include <gegl-plugin.h>
#include <gegl-paramspecs.h>

#include "libgimpcolor/gimpcolor.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "operations-types.h"

#include "gimpoperationphotolook.h"
#include "gimpphotolook.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_LOOK
};


static void     gimp_operation_photo_look_get_property (GObject             *object,
                                                        guint                property_id,
                                                        GValue              *value,
                                                        GParamSpec          *pspec);
static void     gimp_operation_photo_look_set_property (GObject             *object,
                                                        guint                property_id,
                                                        const GValue        *value,
                                                        GParamSpec          *pspec);

static void     gimp_operation_photo_look_prepare      (GeglOperation       *operation);
static gboolean gimp_operation_photo_look_process      (GeglOperation       *operation,
                                                        void                *in_buf,
                                                        void                *out_buf,
                                                        glong                samples,
                                                        const GeglRectangle *roi,
                                                        gint                 level);


G_DEFINE_TYPE (GimpOperationPhotoLook, gimp_operation_photo_look,
               GIMP_TYPE_OPERATION_POINT_FILTER)


static void
gimp_operation_photo_look_class_init (GimpOperationPhotoLookClass *klass)
{
  GObjectClass                  *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass            *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationPointFilterClass *point_class     = GEGL_OPERATION_POINT_FILTER_CLASS (klass);

  object_class->set_property = gimp_operation_photo_look_set_property;
  object_class->get_property = gimp_operation_photo_look_get_property;

  operation_class->prepare   = gimp_operation_photo_look_prepare;

  point_class->process       = gimp_operation_photo_look_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:photo-look",
                                 "title",       _("Photo Look"),
                                 "categories",  "color",
                                 "description", _("Give a photo a finished "
                                                  "look"),
                                 NULL);

  GIMP_CONFIG_PROP_INT (object_class, PROP_LOOK,
                        "look",
                        _("Look"),
                        _("The number of the look"),
                        0, GIMP_PHOTO_N_LOOKS - 1, GIMP_PHOTO_LOOK_BRIGHT,
                        GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_operation_photo_look_init (GimpOperationPhotoLook *self)
{
}

static void
gimp_operation_photo_look_get_property (GObject    *object,
                                        guint       property_id,
                                        GValue     *value,
                                        GParamSpec *pspec)
{
  GimpOperationPhotoLook *self = GIMP_OPERATION_PHOTO_LOOK (object);

  switch (property_id)
    {
    case PROP_LOOK:
      g_value_set_int (value, self->look);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_photo_look_set_property (GObject      *object,
                                        guint         property_id,
                                        const GValue *value,
                                        GParamSpec   *pspec)
{
  GimpOperationPhotoLook *self = GIMP_OPERATION_PHOTO_LOOK (object);

  switch (property_id)
    {
    case PROP_LOOK:
      self->look = g_value_get_int (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_photo_look_prepare (GeglOperation *operation)
{
  const Babl *space  = gegl_operation_get_source_space (operation, "input");
  const Babl *format = babl_format_with_space ("R'G'B'A float", space);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static gboolean
gimp_operation_photo_look_process (GeglOperation       *operation,
                                   void                *in_buf,
                                   void                *out_buf,
                                   glong                samples,
                                   const GeglRectangle *roi,
                                   gint                 level)
{
  GimpOperationPhotoLook *self   = GIMP_OPERATION_PHOTO_LOOK (operation);
  const GeglRectangle    *bounds = gegl_operation_source_get_bounding_box (operation,
                                                                           "input");
  GeglRectangle           photo  = *roi;
  gfloat                 *dest   = out_buf;
  gint                    y;

  if (bounds && ! gegl_rectangle_is_infinite_plane (bounds) &&
      bounds->width > 0 && bounds->height > 0)
    photo = *bounds;

  if (out_buf != in_buf)
    memcpy (out_buf, in_buf, samples * 4 * sizeof (gfloat));

  for (y = 0; y < roi->height; y++, dest += 4 * roi->width)
    gimp_photo_look_apply (self->look, dest, roi->width,
                           roi->x - photo.x, roi->y + y - photo.y,
                           photo.width, photo.height);

  return TRUE;
}
