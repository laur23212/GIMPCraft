/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995-1999 Spencer Kimball and Peter Mattis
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

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "widgets/gimppropwidgets.h"

#include "gimpiscissorstool.h"
#include "gimpfreeselectoptions.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_SNAP_TO_EDGES,
  PROP_SNAP_RADIUS
};


static void   gimp_free_select_options_set_property (GObject      *object,
                                                   guint         property_id,
                                                   const GValue *value,
                                                   GParamSpec   *pspec);
static void   gimp_free_select_options_get_property (GObject      *object,
                                                   guint         property_id,
                                                   GValue       *value,
                                                   GParamSpec   *pspec);


G_DEFINE_TYPE (GimpFreeSelectOptions, gimp_free_select_options,
               GIMP_TYPE_SELECTION_OPTIONS)

#define parent_class gimp_free_select_options_parent_class


static void
gimp_free_select_options_class_init (GimpFreeSelectOptionsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = gimp_free_select_options_set_property;
  object_class->get_property = gimp_free_select_options_get_property;

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_SNAP_TO_EDGES,
                            "snap-to-edges",
                            _("Snap to edges"),
                            _("Move the outline to the edges in the image "
                              "that are close to it"),
                            FALSE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_SNAP_RADIUS,
                           "snap-radius",
                           _("Distance"),
                           _("How far the outline may be moved, in pixels"),
                           1.0, 200.0, 12.0,
                           GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_free_select_options_init (GimpFreeSelectOptions *options)
{
}

static void
gimp_free_select_options_set_property (GObject      *object,
                                     guint         property_id,
                                     const GValue *value,
                                     GParamSpec   *pspec)
{
  GimpFreeSelectOptions *options = GIMP_FREE_SELECT_OPTIONS (object);

  switch (property_id)
    {
    case PROP_SNAP_TO_EDGES:
      options->snap_to_edges = g_value_get_boolean (value);
      break;

    case PROP_SNAP_RADIUS:
      options->snap_radius = g_value_get_double (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_free_select_options_get_property (GObject    *object,
                                     guint       property_id,
                                     GValue     *value,
                                     GParamSpec *pspec)
{
  GimpFreeSelectOptions *options = GIMP_FREE_SELECT_OPTIONS (object);

  switch (property_id)
    {
    case PROP_SNAP_TO_EDGES:
      g_value_set_boolean (value, options->snap_to_edges);
      break;

    case PROP_SNAP_RADIUS:
      g_value_set_double (value, options->snap_radius);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

GtkWidget *
gimp_free_select_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config  = G_OBJECT (tool_options);
  GtkWidget *vbox    = gimp_selection_options_gui (tool_options);
  GtkWidget *frame;
  GtkWidget *scale;

  scale = gimp_prop_spin_scale_new (config, "snap-radius",
                                    1.0, 10.0, 0);
  gimp_spin_scale_set_scale_limits (GIMP_SPIN_SCALE (scale), 1.0, 50.0);

  frame = gimp_prop_expanding_frame_new (config, "snap-to-edges", NULL,
                                         scale, NULL);
  gtk_box_pack_start (GTK_BOX (vbox), frame, FALSE, FALSE, 0);

  return vbox;
}
