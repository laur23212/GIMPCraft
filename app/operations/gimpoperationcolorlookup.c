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

/* gimpoperationcolorlookup.c — Applies a LUT, the way film looks are shared.
 *
 * exports: the operation "gimp:color-lookup"
 * used_by: app/operations/gimp-operations.c, the menus of adjustment layers
 * related: app/operations/gimpcolorlookup.c reads the files
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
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

#include "gimpoperationcolorlookup.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_NAME,
  PROP_TABLE
};


static void     gimp_operation_color_lookup_finalize     (GObject             *object);
static void     gimp_operation_color_lookup_get_property (GObject             *object,
                                                          guint                property_id,
                                                          GValue              *value,
                                                          GParamSpec          *pspec);
static void     gimp_operation_color_lookup_set_property (GObject             *object,
                                                          guint                property_id,
                                                          const GValue        *value,
                                                          GParamSpec          *pspec);

static void     gimp_operation_color_lookup_prepare      (GeglOperation       *operation);
static gboolean gimp_operation_color_lookup_process      (GeglOperation       *operation,
                                                          void                *in_buf,
                                                          void                *out_buf,
                                                          glong                samples,
                                                          const GeglRectangle *roi,
                                                          gint                 level);


G_DEFINE_TYPE (GimpOperationColorLookup, gimp_operation_color_lookup,
               GIMP_TYPE_OPERATION_POINT_FILTER)

#define parent_class gimp_operation_color_lookup_parent_class


static void
gimp_operation_color_lookup_class_init (GimpOperationColorLookupClass *klass)
{
  GObjectClass                  *object_class    = G_OBJECT_CLASS (klass);
  GeglOperationClass            *operation_class = GEGL_OPERATION_CLASS (klass);
  GeglOperationPointFilterClass *point_class     = GEGL_OPERATION_POINT_FILTER_CLASS (klass);

  object_class->finalize     = gimp_operation_color_lookup_finalize;
  object_class->set_property = gimp_operation_color_lookup_set_property;
  object_class->get_property = gimp_operation_color_lookup_get_property;

  operation_class->prepare   = gimp_operation_color_lookup_prepare;

  point_class->process       = gimp_operation_color_lookup_process;

  gegl_operation_class_set_keys (operation_class,
                                 "name",        "gimp:color-lookup",
                                 "title",       _("Color Lookup"),
                                 "categories",  "color",
                                 "description", _("Apply a color grade from a .cube file"),
                                 NULL);

  GIMP_CONFIG_PROP_STRING (object_class, PROP_NAME,
                           "name",
                           _("Name"),
                           _("What the grade is called"),
                           NULL, 0);

  /*  The whole file, so that the image looks the same on other computers  */
  GIMP_CONFIG_PROP_STRING (object_class, PROP_TABLE,
                           "table",
                           _("Table"),
                           _("What is in the .cube file"),
                           NULL, 0);
}

static void
gimp_operation_color_lookup_init (GimpOperationColorLookup *self)
{
}

static void
gimp_operation_color_lookup_finalize (GObject *object)
{
  GimpOperationColorLookup *self = GIMP_OPERATION_COLOR_LOOKUP (object);

  g_clear_pointer (&self->name, g_free);
  g_clear_pointer (&self->table, g_free);
  g_clear_pointer (&self->lookup, gimp_color_lookup_free);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gimp_operation_color_lookup_get_property (GObject    *object,
                                          guint       property_id,
                                          GValue     *value,
                                          GParamSpec *pspec)
{
  GimpOperationColorLookup *self = GIMP_OPERATION_COLOR_LOOKUP (object);

  switch (property_id)
    {
    case PROP_NAME:
      g_value_set_string (value, self->name);
      break;

    case PROP_TABLE:
      g_value_set_string (value, self->table);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_color_lookup_set_property (GObject      *object,
                                          guint         property_id,
                                          const GValue *value,
                                          GParamSpec   *pspec)
{
  GimpOperationColorLookup *self = GIMP_OPERATION_COLOR_LOOKUP (object);

  switch (property_id)
    {
    case PROP_NAME:
      g_set_str (&self->name, g_value_get_string (value));
      break;

    case PROP_TABLE:
      if (g_set_str (&self->table, g_value_get_string (value)))
        {
          g_clear_pointer (&self->lookup, gimp_color_lookup_free);
          if (self->table)
            self->lookup = gimp_color_lookup_parse (self->table, NULL);
        }
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_operation_color_lookup_prepare (GeglOperation *operation)
{
  /*  these files are made for sRGB  */
  const Babl *format = babl_format_with_space ("R'G'B'A float", NULL);

  gegl_operation_set_format (operation, "input",  format);
  gegl_operation_set_format (operation, "output", format);
}

static gboolean
gimp_operation_color_lookup_process (GeglOperation       *operation,
                                     void                *in_buf,
                                     void                *out_buf,
                                     glong                samples,
                                     const GeglRectangle *roi,
                                     gint                 level)
{
  GimpOperationColorLookup *self = GIMP_OPERATION_COLOR_LOOKUP (operation);
  const gfloat *src  = in_buf;
  gfloat       *dest = out_buf;

  if (! self->lookup)
    {
      if (in_buf != out_buf)
        memcpy (dest, src, samples * 4 * sizeof (gfloat));
      return TRUE;
    }

  gimp_color_lookup_apply (self->lookup, src, dest, samples);

  return TRUE;
}
