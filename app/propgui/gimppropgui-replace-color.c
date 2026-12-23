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

/* gimppropgui-replace-color.c — The options of Replace Color.
 *
 * exports: _gimp_prop_gui_new_replace_color()
 * used_by: app/propgui/gimppropgui.c → gui_new_funcs
 * agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "propgui-types.h"

#include "operations/gimpoperationreplacecolor.h"

#include "core/gimpcontext.h"

#include "widgets/gimppropwidgets.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimppropgui.h"
#include "gimppropgui-replace-color.h"

#include "gimp-intl.h"


#define SWATCHES_PER_ROW 10


/*  what a click in the image does with the color  */
typedef enum
{
  PICK_REPLACE = 1,  /*  replace this color, and forget the others  */
  PICK_ADD,          /*  replace this color, too                    */
  PICK_LEAVE         /*  leave this color as it is                  */
} PickMode;


static gboolean
has_color (GObject *config)
{
  GeglColor *color;
  gdouble    rgba[4];

  g_object_get (config, "from-color", &color, NULL);
  gegl_color_get_pixel (color, babl_format ("R'G'B'A double"), rgba);
  g_object_unref (color);

  return rgba[3] > 0.0;
}

static void
color_picked (GObject    *config,
              gpointer    identifier,
              gdouble     x,
              gdouble     y,
              const Babl *sample_format,
              GeglColor  *picked_color)
{
  GimpColorPickState  state;
  GdkModifierType     modifiers = 0;
  PickMode            mode;
  gchar              *before;
  gdouble             rgba[4];

  gegl_color_get_pixel (picked_color, babl_format ("R'G'B'A double"), rgba);

  /*  there is no color where the layer is transparent  */
  if (rgba[3] <= 0.0)
    return;

  /*  A drag moves the newest sample: every step starts from the samples which
   *  were there before the click.
   */
  state = GPOINTER_TO_INT (g_object_get_data (config, "gimp-pick-state"));

  if (state == GIMP_COLOR_PICK_STATE_START ||
      ! g_object_get_data (config, "replace-color-mode"))
    {
      mode = GPOINTER_TO_INT (identifier);

      gtk_get_current_event_state (&modifiers);

      if (modifiers & gimp_get_extend_selection_mask ())
        mode = PICK_ADD;
      else if (modifiers & (gimp_get_toggle_behavior_mask () | GDK_MOD1_MASK))
        mode = PICK_LEAVE;

      /*  the others need a color to begin with  */
      if (! has_color (config))
        mode = PICK_REPLACE;

      g_object_get (config, "samples", &before, NULL);
      g_object_set_data_full (config, "replace-color-before",
                              before ? before : g_strdup (""), g_free);
      g_object_set_data (config, "replace-color-mode", GINT_TO_POINTER (mode));
    }

  mode   = GPOINTER_TO_INT (g_object_get_data (config, "replace-color-mode"));
  before = g_object_get_data (config, "replace-color-before");

  if (mode == PICK_REPLACE)
    {
      GeglColor *color = gegl_color_duplicate (picked_color);

      gimp_color_set_alpha (color, 1.0);

      g_object_set (config,
                    "from-color", color,
                    "samples",    "",
                    NULL);

      g_object_unref (color);
    }
  else
    {
      gchar  *samples;
      gfloat  lab[3];

      gegl_color_get_pixel (picked_color, babl_format ("CIE Lab float"), lab);

      samples = gimp_replace_color_samples_pick (before, lab,
                                                 mode == PICK_LEAVE);
      g_object_set (config, "samples", samples, NULL);
      g_free (samples);
    }

  if (state == GIMP_COLOR_PICK_STATE_END)
    g_object_set_data (config, "replace-color-mode", NULL);
}

static void
swatch_clicked (GtkWidget *button,
                GObject   *config)
{
  GimpReplaceColorSample  samples[GIMP_REPLACE_COLOR_MAX_SAMPLES];
  gchar                  *text;
  gint                    index;
  gint                    n;

  index = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "sample"));

  g_object_get (config, "samples", &text, NULL);
  n = gimp_replace_color_samples_parse (text, samples);
  g_free (text);

  if (index < n)
    {
      memmove (samples + index, samples + index + 1,
               (n - index - 1) * sizeof (GimpReplaceColorSample));

      text = gimp_replace_color_samples_format (samples, n - 1);
      g_object_set (config, "samples", text, NULL);
      g_free (text);
    }
}

/*  Shows the samples of one kind, or nothing if there are none  */
static void
swatches_update (GObject    *config,
                 GParamSpec *pspec,
                 GtkWidget  *row)
{
  GimpReplaceColorSample  samples[GIMP_REPLACE_COLOR_MAX_SAMPLES];
  GtkWidget              *grid  = g_object_get_data (G_OBJECT (row), "grid");
  gboolean                leave = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (row),
                                                                      "leave"));
  gchar                  *text;
  gint                    n_shown = 0;
  gint                    n;
  gint                    i;

  g_object_get (config, "samples", &text, NULL);
  n = gimp_replace_color_samples_parse (text, samples);
  g_free (text);

  gtk_container_foreach (GTK_CONTAINER (grid),
                         (GtkCallback) gtk_widget_destroy, NULL);

  for (i = 0; i < n; i++)
    {
      GeglColor *color;
      GtkWidget *button;
      GtkWidget *area;

      if ((samples[i].leave != 0) != leave)
        continue;

      color = gegl_color_new (NULL);
      gegl_color_set_pixel (color, babl_format ("CIE Lab float"),
                            samples[i].lab);

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gimp_help_set_help_data (button, _("Click to remove this color"), NULL);
      g_object_set_data (G_OBJECT (button), "sample", GINT_TO_POINTER (i));
      g_signal_connect (button, "clicked",
                        G_CALLBACK (swatch_clicked),
                        config);

      area = gimp_color_area_new (color, GIMP_COLOR_AREA_FLAT, 0);
      gtk_widget_set_size_request (area, 18, 18);
      gtk_container_add (GTK_CONTAINER (button), area);
      gtk_widget_set_visible (area, TRUE);

      gtk_grid_attach (GTK_GRID (grid), button,
                       n_shown % SWATCHES_PER_ROW, n_shown / SWATCHES_PER_ROW,
                       1, 1);
      gtk_widget_set_visible (button, TRUE);
      n_shown++;

      g_object_unref (color);
    }

  gtk_widget_set_visible (row, n_shown > 0);
}

static void
swatches_new (GtkWidget   *vbox,
              GObject     *config,
              const gchar *text,
              gboolean     leave)
{
  GtkWidget *row;
  GtkWidget *label;
  GtkWidget *grid;

  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), row, FALSE, FALSE, 0);

  label = gtk_label_new (text);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_pack_start (GTK_BOX (row), label, FALSE, FALSE, 0);
  gtk_widget_set_visible (label, TRUE);

  grid = gtk_grid_new ();
  gtk_box_pack_start (GTK_BOX (row), grid, FALSE, FALSE, 0);
  gtk_widget_set_visible (grid, TRUE);

  g_object_set_data (G_OBJECT (row), "grid", grid);
  g_object_set_data (G_OBJECT (row), "leave", GINT_TO_POINTER (leave));

  g_signal_connect_object (config, "notify::samples",
                           G_CALLBACK (swatches_update),
                           row, 0);
  swatches_update (config, NULL, row);
}

static GtkWidget *
color_row_new (GtkWidget   *vbox,
               GObject     *config,
               const gchar *property_name,
               const gchar *text)
{
  GtkWidget *hbox;
  GtkWidget *label;
  GtkWidget *button;

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);
  gtk_widget_set_visible (hbox, TRUE);

  label = gtk_label_new_with_mnemonic (text);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_pack_start (GTK_BOX (hbox), label, TRUE, TRUE, 0);
  gtk_widget_set_visible (label, TRUE);

  button = gimp_prop_color_button_new (config, property_name, NULL, FALSE,
                                       64, 24, GIMP_COLOR_AREA_SMALL_CHECKS);
  gimp_color_button_set_update (GIMP_COLOR_BUTTON (button), TRUE);
  gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);
  gtk_widget_set_visible (button, TRUE);

  gtk_label_set_mnemonic_widget (GTK_LABEL (label), button);

  return hbox;
}

GtkWidget *
_gimp_prop_gui_new_replace_color (GObject                  *config,
                                  GParamSpec              **param_specs,
                                  guint                     n_param_specs,
                                  GeglRectangle            *area,
                                  GimpContext              *context,
                                  GimpCreatePickerFunc      create_picker_func,
                                  GimpCreateControllerFunc  create_controller_func,
                                  gpointer                  creator)
{
  GtkWidget *vbox;
  GtkWidget *hint;
  GtkWidget *hbox;
  GtkWidget *scale;
  GtkWidget *toggle;
  gchar     *text;

  g_return_val_if_fail (G_IS_OBJECT (config), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

  /* TRANSLATORS: the %s are names of keys, such as "Shift" and "Ctrl"  */
  text = g_strdup_printf (_("Click the color to replace in the image, then "
                            "choose the new one. %s-click replaces one more "
                            "color, %s-click leaves a color as it is."),
                          gimp_get_mod_string (gimp_get_extend_selection_mask ()),
                          gimp_get_mod_string (gimp_get_toggle_behavior_mask ()));
  hint = gtk_label_new (text);
  g_free (text);
  gtk_label_set_xalign (GTK_LABEL (hint), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (hint), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (hint), 40);
  gtk_box_pack_start (GTK_BOX (vbox), hint, FALSE, FALSE, 0);
  gtk_widget_set_visible (hint, TRUE);

  hbox = color_row_new (vbox, config, "from-color", _("Color to _replace:"));

  if (create_picker_func)
    {
      const struct
      {
        PickMode     mode;
        const gchar *icon_name;
        const gchar *tooltip;
      }
      pickers[] =
      {
        { PICK_REPLACE, GIMP_ICON_COLOR_PICKER_GRAY,
          _("Pick the color to replace from the image") },
        { PICK_ADD,     GIMP_ICON_LIST_ADD,
          _("Pick one more color to replace") },
        { PICK_LEAVE,   GIMP_ICON_LIST_REMOVE,
          _("Pick a color which stays as it is") }
      };
      gint i;

      for (i = 0; i < G_N_ELEMENTS (pickers); i++)
        {
          GtkWidget *button;

          button = create_picker_func (creator,
                                       GINT_TO_POINTER (pickers[i].mode),
                                       pickers[i].icon_name,
                                       pickers[i].tooltip,
                                       /* pick_abyss = */ FALSE,
                                       (GimpPickerCallback) color_picked,
                                       config);

          /*  not from the preview, where it has the new color already  */
          g_object_set_data (G_OBJECT (button),
                             "picker-original", GINT_TO_POINTER (TRUE));

          gtk_box_pack_start (GTK_BOX (hbox), button, FALSE, FALSE, 0);
          gtk_widget_set_visible (button, TRUE);

          /*  picking is the first thing to do  */
          if (pickers[i].mode == PICK_REPLACE && ! has_color (config))
            gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), TRUE);
        }
    }

  swatches_new (vbox, config, _("Also replace:"), FALSE);
  swatches_new (vbox, config, _("Leave as it is:"), TRUE);

  scale = gimp_prop_spin_scale_new (config, "fuzziness", 1.0, 10.0, 0);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);
  gtk_widget_set_visible (scale, TRUE);

  toggle = gimp_prop_check_button_new (config, "show-match",
                                       _("_Show what will change"));
  gtk_box_pack_start (GTK_BOX (vbox), toggle, FALSE, FALSE, 0);
  gtk_widget_set_visible (toggle, TRUE);

  color_row_new (vbox, config, "to-color", _("_New color:"));

  return vbox;
}
