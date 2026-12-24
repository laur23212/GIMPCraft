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

/* gimpobjectselecttool.c — Object Selection tool: click or drag a rectangle.
 *
 * exports: gimp_object_select_tool_register()
 * used_by: app/tools/gimp-tools.c → gimp_tools_init
 * rules:   everything but the way to point at objects and the options is in
 *          gimppaintselecttool.c, which checks klass->whole_objects
 * agent:   claude-opus-5-6 | anthropic | 2026-12-22 | object-selection | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "widgets/gimphelp-ids.h"

#include "gimpobjectselecttool.h"
#include "gimppaintselectoptions.h"
#include "gimppaintselecttool.h"
#include "gimpselectionoptions.h"
#include "gimptoolcontrol.h"
#include "gimptooloptions-gui.h"

#include "gimp-intl.h"


/*  options  */

enum
{
  PROP_0,
  PROP_OPERATION,
  PROP_BEST_QUALITY,
  PROP_SIMPLE
};

typedef GimpPaintSelectOptions      GimpObjectSelectOptions;
typedef GimpPaintSelectOptionsClass GimpObjectSelectOptionsClass;

typedef GimpPaintSelectTool         GimpObjectSelectTool;
typedef GimpPaintSelectToolClass    GimpObjectSelectToolClass;


static GType   gimp_object_select_options_get_type     (void) G_GNUC_CONST;
static GType   gimp_object_select_tool_get_type        (void) G_GNUC_CONST;

static void    gimp_object_select_options_set_property (GObject      *object,
                                                        guint         property_id,
                                                        const GValue *value,
                                                        GParamSpec   *pspec);
static void    gimp_object_select_options_get_property (GObject      *object,
                                                        guint         property_id,
                                                        GValue       *value,
                                                        GParamSpec   *pspec);


G_DEFINE_TYPE (GimpObjectSelectOptions, gimp_object_select_options,
               GIMP_TYPE_PAINT_SELECT_OPTIONS)

G_DEFINE_TYPE (GimpObjectSelectTool, gimp_object_select_tool,
               GIMP_TYPE_PAINT_SELECT_TOOL)


static void
gimp_object_select_options_class_init (GimpObjectSelectOptionsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = gimp_object_select_options_set_property;
  object_class->get_property = gimp_object_select_options_get_property;

  /*  a new selection each time, unlike painting  */
  GIMP_CONFIG_PROP_ENUM (object_class, PROP_OPERATION,
                         "operation",
                         NULL, NULL,
                         GIMP_TYPE_CHANNEL_OPS,
                         GIMP_CHANNEL_OP_REPLACE,
                         GIMP_PARAM_STATIC_STRINGS);

  GIMP_CONFIG_PROP_BOOLEAN (object_class, PROP_BEST_QUALITY,
                            "best-quality",
                            _("Best quality (slower)"),
                            _("Soft edges for hair and fur, which can take "
                              "a minute"),
                            FALSE,
                            GIMP_PARAM_STATIC_STRINGS);

  /*  not saved, the next start may be without Easy Mode  */
  g_object_class_install_property (object_class, PROP_SIMPLE,
                                   g_param_spec_int ("simple", NULL, NULL,
                                                     GIMP_PAINT_SELECT_SIMPLE_OFF,
                                                     GIMP_PAINT_SELECT_SIMPLE_PEOPLE,
                                                     GIMP_PAINT_SELECT_SIMPLE_OFF,
                                                     GIMP_PARAM_READWRITE));
}

static void
gimp_object_select_options_init (GimpObjectSelectOptions *options)
{
}

static void
gimp_object_select_options_set_property (GObject      *object,
                                         guint         property_id,
                                         const GValue *value,
                                         GParamSpec   *pspec)
{
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_OPTIONS (object);

  switch (property_id)
    {
    case PROP_OPERATION:
      options->operation = g_value_get_enum (value);
      break;

    case PROP_BEST_QUALITY:
      options->best_quality = g_value_get_boolean (value);
      break;

    case PROP_SIMPLE:
      options->simple = g_value_get_int (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_object_select_options_get_property (GObject    *object,
                                         guint       property_id,
                                         GValue     *value,
                                         GParamSpec *pspec)
{
  GimpPaintSelectOptions *options = GIMP_PAINT_SELECT_OPTIONS (object);

  switch (property_id)
    {
    case PROP_OPERATION:
      g_value_set_enum (value, options->operation);
      break;

    case PROP_BEST_QUALITY:
      g_value_set_boolean (value, options->best_quality);
      break;

    case PROP_SIMPLE:
      g_value_set_int (value, options->simple);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static GtkWidget *
gimp_object_select_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_tool_options_gui (tool_options);
  GtkWidget *widget;

  widget = gimp_selection_options_get_mode_box (tool_options, 0, 0);
  gtk_box_pack_start (GTK_BOX (vbox), widget, FALSE, FALSE, 0);
  gtk_widget_set_visible (widget, TRUE);

  widget = gimp_prop_check_button_new (config, "antialias", NULL);
  gtk_box_pack_start (GTK_BOX (vbox), widget, FALSE, FALSE, 0);

  widget = gimp_prop_check_button_new (config, "best-quality", NULL);
  gtk_box_pack_start (GTK_BOX (vbox), widget, FALSE, FALSE, 0);

  widget = gimp_prop_check_button_new (config, "sample-merged", NULL);
  gtk_box_pack_start (GTK_BOX (vbox), widget, FALSE, FALSE, 0);

  return vbox;
}


/*  tool  */

void
gimp_object_select_tool_register (GimpToolRegisterCallback  callback,
                                  gpointer                  data)
{
  (* callback) (gimp_object_select_tool_get_type (),
                gimp_object_select_options_get_type (),
                gimp_object_select_options_gui,
                0,
                "gimp-object-select-tool",
                _("Object Selection"),
                _("Object Selection Tool: Click on an object, or draw a "
                  "rectangle around it, to select it"),
                N_("_Object Selection"), NULL,
                NULL, GIMP_HELP_TOOL_OBJECT_SELECT,
                "gimp-tool-object-select",
                data);
}

static void
gimp_object_select_tool_class_init (GimpObjectSelectToolClass *klass)
{
  klass->whole_objects = TRUE;
}

static void
gimp_object_select_tool_init (GimpObjectSelectTool *tool)
{
  gimp_tool_control_set_tool_cursor     (GIMP_TOOL (tool)->control,
                                         GIMP_TOOL_CURSOR_RECT_SELECT);
  gimp_tool_control_set_cursor_modifier (GIMP_TOOL (tool)->control,
                                         GIMP_CURSOR_MODIFIER_NONE);
}
