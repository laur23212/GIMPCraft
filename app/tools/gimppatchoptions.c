/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimppatchoptions.c
 * Copyright (C) 2026 GIMPCraft contributors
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

#include "gimppatchoptions.h"
#include "gimptooloptions-gui.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_TO_DESTINATION,
  PROP_KEEP_ORIGINAL,
  PROP_ONTO_LAYER,
  PROP_ADAPTATION,
  PROP_RED_THRESHOLD,
  PROP_DARKEN,
  PROP_THRESHOLD,
  PROP_ANTIALIAS,
  PROP_CONTIGUOUS,
  PROP_SAMPLE_MERGED
};


static void   gimp_patch_options_set_property (GObject      *object,
                                               guint         property_id,
                                               const GValue *value,
                                               GParamSpec   *pspec);
static void   gimp_patch_options_get_property (GObject      *object,
                                               guint         property_id,
                                               GValue       *value,
                                               GParamSpec   *pspec);


G_DEFINE_TYPE (GimpPatchOptions, gimp_patch_options, GIMP_TYPE_TOOL_OPTIONS)


static void
gimp_patch_options_class_init (GimpPatchOptionsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = gimp_patch_options_set_property;
  object_class->get_property = gimp_patch_options_get_property;

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_TO_DESTINATION,
                            "to-destination",
                            NULL, NULL,
                            FALSE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_KEEP_ORIGINAL,
                            "keep-original",
                            NULL, NULL,
                            FALSE,
                            GIMP_PARAM_STATIC_STRINGS);

  /*  only for this session, Easy Mode sets it  */
  g_object_class_install_property (object_class, PROP_ONTO_LAYER,
                                   g_param_spec_boolean ("onto-layer",
                                                         NULL, NULL, FALSE,
                                                         GIMP_PARAM_READWRITE));

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_ADAPTATION,
                           "adaptation",
                           _("Color adaptation"),
                           _("How much the moved pixels take on the colors "
                             "around their new place"),
                           0.0, 1.0, 1.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_RED_THRESHOLD,
                           "red-threshold",
                           _("Threshold"),
                           _("How red a pixel has to be to be part of "
                             "the pupil"),
                           0.05, 0.95, 0.35,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_DARKEN,
                           "darken",
                           _("Darken amount"),
                           _("How much to darken the pupil"),
                           0.0, 1.0, 0.5,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_THRESHOLD,
                           "threshold",
                           _("Tolerance"),
                           _("How different the colors can be"),
                           0.0, 255.0, 32.0,
                           GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_ANTIALIAS,
                            "antialias",
                            _("Antialiasing"),
                            _("Smooth edges"),
                            TRUE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_CONTIGUOUS,
                            "contiguous",
                            _("Contiguous"),
                            _("Erase only pixels that are connected to the "
                              "clicked one"),
                            TRUE,
                            GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_SAMPLE_MERGED,
                            "sample-merged",
                            _("Sample merged"),
                            _("Compare the colors of all visible layers"),
                            FALSE,
                            GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_patch_options_init (GimpPatchOptions *options)
{
}

static void
gimp_patch_options_set_property (GObject      *object,
                                 guint         property_id,
                                 const GValue *value,
                                 GParamSpec   *pspec)
{
  GimpPatchOptions *options = GIMP_PATCH_OPTIONS (object);

  switch (property_id)
    {
    case PROP_TO_DESTINATION:
      options->to_destination = g_value_get_boolean (value);
      break;
    case PROP_ONTO_LAYER:
      options->onto_layer = g_value_get_boolean (value);
      break;
    case PROP_KEEP_ORIGINAL:
      options->keep_original = g_value_get_boolean (value);
      break;
    case PROP_ADAPTATION:
      options->adaptation = g_value_get_double (value);
      break;
    case PROP_RED_THRESHOLD:
      options->red_threshold = g_value_get_double (value);
      break;
    case PROP_DARKEN:
      options->darken = g_value_get_double (value);
      break;
    case PROP_THRESHOLD:
      options->threshold = g_value_get_double (value);
      break;
    case PROP_ANTIALIAS:
      options->antialias = g_value_get_boolean (value);
      break;
    case PROP_CONTIGUOUS:
      options->contiguous = g_value_get_boolean (value);
      break;
    case PROP_SAMPLE_MERGED:
      options->sample_merged = g_value_get_boolean (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_patch_options_get_property (GObject    *object,
                                 guint       property_id,
                                 GValue     *value,
                                 GParamSpec *pspec)
{
  GimpPatchOptions *options = GIMP_PATCH_OPTIONS (object);

  switch (property_id)
    {
    case PROP_TO_DESTINATION:
      g_value_set_boolean (value, options->to_destination);
      break;
    case PROP_ONTO_LAYER:
      g_value_set_boolean (value, options->onto_layer);
      break;
    case PROP_KEEP_ORIGINAL:
      g_value_set_boolean (value, options->keep_original);
      break;
    case PROP_ADAPTATION:
      g_value_set_double (value, options->adaptation);
      break;
    case PROP_RED_THRESHOLD:
      g_value_set_double (value, options->red_threshold);
      break;
    case PROP_DARKEN:
      g_value_set_double (value, options->darken);
      break;
    case PROP_THRESHOLD:
      g_value_set_double (value, options->threshold);
      break;
    case PROP_ANTIALIAS:
      g_value_set_boolean (value, options->antialias);
      break;
    case PROP_CONTIGUOUS:
      g_value_set_boolean (value, options->contiguous);
      break;
    case PROP_SAMPLE_MERGED:
      g_value_set_boolean (value, options->sample_merged);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}


/*  tool options stuff  */

static void
add_percent_scale (GtkWidget   *vbox,
                   GObject     *config,
                   const gchar *property_name)
{
  GtkWidget *scale = gimp_prop_spin_scale_new (config, property_name,
                                               0.01, 0.1, 0);

  gimp_prop_widget_set_factor (scale, 100.0, 1.0, 10.0, 0);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
}

static void
add_check_button (GtkWidget   *vbox,
                  GObject     *config,
                  const gchar *property_name)
{
  GtkWidget *button = gimp_prop_check_button_new (config, property_name, NULL);

  gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 0);
}

GtkWidget *
gimp_patch_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);
  GtkWidget *frame;

  frame = gimp_prop_boolean_radio_frame_new (config, "to-destination",
                                             _("Patch"),
                                             _("Drag good pixels onto a flaw"),
                                             _("Drag a flaw onto good pixels"));
  gtk_box_pack_start (GTK_BOX (vbox), frame, FALSE, FALSE, 0);

  add_percent_scale (vbox, config, "adaptation");

  return vbox;
}

GtkWidget *
gimp_content_move_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);
  GtkWidget *frame;

  frame = gimp_prop_boolean_radio_frame_new (config, "keep-original",
                                             _("Mode"),
                                             _("Extend"),
                                             _("Move"));
  gtk_box_pack_start (GTK_BOX (vbox), frame, FALSE, FALSE, 0);

  add_percent_scale (vbox, config, "adaptation");

  return vbox;
}

GtkWidget *
gimp_red_eye_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);

  add_percent_scale (vbox, config, "red-threshold");
  add_percent_scale (vbox, config, "darken");

  return vbox;
}

GtkWidget *
gimp_magic_eraser_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);
  GtkWidget *scale;

  scale = gimp_prop_spin_scale_new (config, "threshold", 1.0, 16.0, 1);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);

  add_percent_scale (vbox, config, "opacity");
  add_check_button (vbox, config, "antialias");
  add_check_button (vbox, config, "contiguous");
  add_check_button (vbox, config, "sample-merged");

  return vbox;
}
