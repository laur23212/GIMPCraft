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
/* gimpdisplayshell-tip.c — What a tool does, below the picture, for who is new to
 *                          the Legacy mode.
 *
 * exports: see gimpdisplayshell-tip.h
 * related: app/display/gimpguidance.c — remembers what was shown
 *          app/display/gimpeasypanel.c — says the same on its cards
 * rules:   Each tool only gets it the first two times it is chosen, and it leaves
 *          with the first click into the picture. No focus, no click needed.
 *          Not in Easy Mode, and never on top of the AI Fill box.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | guidance | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimptoolinfo.h"

#include "widgets/gimpoverlaybox.h"
#include "widgets/gimpoverlayframe.h"

#include "gimpdisplay.h"
#include "gimpdisplayshell.h"
#include "gimpdisplayshell-tip.h"
#include "gimpguidance.h"

#include "gimp-intl.h"


#define TIMES_SHOWN 2


typedef struct
{
  const gchar *tool;
  const gchar *text;
} ToolTip;

static const ToolTip tips[] =
{
  { "gimp-move-tool",
    N_("Drag to move a layer. If the wrong one moves, choose the right one in the "
       "Layers panel first.") },
  { "gimp-unified-transform-tool",
    N_("Drag a corner to resize, drag outside to turn. Enter finishes.") },
  { "gimp-crop-tool",
    N_("Drag the edges of the frame, then press Enter. Drag outside of the "
       "frame to turn the picture.") },
  { "gimp-rect-select-tool",
    N_("Drag a box. What you do next only changes what is inside. Shift adds "
       "another one, Ctrl takes away.") },
  { "gimp-ellipse-select-tool",
    N_("Drag a circle. What you do next only changes what is inside. Shift adds "
       "another one, Ctrl takes away.") },
  { "gimp-free-select-tool",
    N_("Draw around something, or click from corner to corner. Enter finishes.") },
  { "gimp-paint-select-tool",
    N_("Paint over what you want, the edges are found for you. Hold Ctrl to take "
       "away.") },
  { "gimp-object-select-tool",
    N_("Point at a person or a thing, and click when it turns blue. Click on more "
       "to add it.") },
  { "gimp-fuzzy-select-tool",
    N_("Click on a color. All of it around that place is selected, good for plain "
       "backgrounds.") },
  { "gimp-paintbrush-tool",
    N_("This paints on the chosen layer. Make a new layer first, then the photo "
       "stays as it is.") },
  { "gimp-pencil-tool",
    N_("This paints on the chosen layer. Make a new layer first, then the photo "
       "stays as it is.") },
  { "gimp-eraser-tool",
    N_("Erased is gone from this layer. A layer mask only hides it, so you can "
       "bring it back.") },
  { "gimp-bucket-fill-tool",
    N_("Click into an area to fill it with the chosen color.") },
  { "gimp-gradient-tool",
    N_("Drag in the direction of the blend, then press Enter.") },
  { "gimp-clone-tool",
    N_("Hold Ctrl and click on the good place, then paint over the bad one.") },
  { "gimp-heal-tool",
    N_("Hold Ctrl and click on the good place, then paint over the bad one.") },
  { "gimp-spot-heal-tool",
    N_("Click on a spot. The circle should be a little larger than it.") },
  { "gimp-remove-tool",
    N_("Paint over it completely, then let go.") },
  { "gimp-patch-tool",
    N_("Draw a line around the bad place, then drag it to a good one.") },
  { "gimp-dodge-burn-tool",
    N_("Paint over a place to make it lighter, or darker while you hold Ctrl.") },
  { "gimp-warp-tool",
    N_("Push gently with a large circle, then press Enter.") },
  { "gimp-text-tool",
    N_("Click where it should start, and type.") },
  { "gimp-path-tool",
    N_("Click for corners, click and drag for curves. A click on the first point "
       "closes it.") },
  { "gimp-color-picker-tool",
    N_("Click on the color you like.") }
};


/*  private functions  */

static gchar *
tip_get_name (const gchar *tool)
{
  return g_strdup_printf ("tool-%s", tool);
}

static void
tip_got_it (GtkWidget        *button,
            GimpDisplayShell *shell)
{
  gchar *name = tip_get_name (shell->tip_tool);

  gimp_guidance_set_count (shell->display->config, name, GIMP_GUIDANCE_READ);
  g_free (name);

  gimp_display_shell_tip_hide (shell);
  gtk_widget_grab_focus (shell->canvas);
}

static void
tip_no_more (GtkWidget        *button,
             GimpDisplayShell *shell)
{
  g_object_set (shell->display->config, "show-guidance", FALSE, NULL);

  gimp_display_shell_tip_hide (shell);
  gtk_widget_grab_focus (shell->canvas);
}

static void
tip_add_button (GimpDisplayShell *shell,
                GtkWidget        *row,
                const gchar      *text,
                const gchar      *tooltip,
                GCallback         callback)
{
  GtkWidget *button = gtk_button_new_with_label (text);

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_tooltip_text (button, tooltip);
  g_signal_connect (button, "clicked", callback, shell);
  gtk_box_pack_start (GTK_BOX (row), button, FALSE, FALSE, 0);
}

static void
tip_show (GimpDisplayShell *shell,
          const gchar      *text)
{
  GtkWidget *row   = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *label = gtk_label_new (text);

  shell->tip = gimp_overlay_frame_new ();
  gtk_container_set_border_width (GTK_CONTAINER (shell->tip), 6);
  g_signal_connect (shell->tip, "destroy",
                    G_CALLBACK (gtk_widget_destroyed),
                    &shell->tip);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 52);
  gtk_box_pack_start (GTK_BOX (row), label, FALSE, FALSE, 4);

  tip_add_button (shell, row, _("Got it"), _("Do not show this tip again"),
                  G_CALLBACK (tip_got_it));
  tip_add_button (shell, row, _("No tips"),
                  _("Do not show any tips. View > Show Tips brings them back"),
                  G_CALLBACK (tip_no_more));

  gtk_container_add (GTK_CONTAINER (shell->tip), row);
  gtk_widget_show_all (shell->tip);

  /*  not at the bottom, where the bar with the next steps is  */
  gimp_overlay_box_add_child (GIMP_OVERLAY_BOX (shell->canvas), shell->tip,
                              0.0, 0.0);
  gimp_overlay_box_set_child_opacity (GIMP_OVERLAY_BOX (shell->canvas),
                                      shell->tip, 0.95);
}

static void
tip_tool_changed (GimpContext      *context,
                  GimpToolInfo     *tool_info,
                  GimpDisplayShell *shell)
{
  GimpDisplayConfig *config = shell->display->config;
  const gchar       *tool;
  gint               i;

  gimp_display_shell_tip_hide (shell);

  if (! tool_info || ! config->show_guidance || shell->fill_box ||
      /*  not in the images in the back  */
      gimp_context_get_display (context) != shell->display      ||
      (GIMP_GUI_CONFIG (config)->easy_layout &&
       GIMP_GUI_CONFIG (config)->single_window_mode))
    return;

  tool = gimp_object_get_name (tool_info);

  for (i = 0; i < G_N_ELEMENTS (tips); i++)
    if (! strcmp (tips[i].tool, tool))
      {
        gchar *name  = tip_get_name (tool);
        gint   count = gimp_guidance_get_count (config, name);

        if (count < TIMES_SHOWN)
          {
            gimp_guidance_set_count (config, name, count + 1);

            g_set_str (&shell->tip_tool, tool);
            tip_show (shell, gettext (tips[i].text));
          }

        g_free (name);
      }
}


/*  public functions  */

void
gimp_display_shell_tip_connect (GimpDisplayShell *shell)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  g_signal_connect (gimp_get_user_context (shell->display->gimp), "tool-changed",
                    G_CALLBACK (tip_tool_changed),
                    shell);
}

void
gimp_display_shell_tip_disconnect (GimpDisplayShell *shell)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  g_signal_handlers_disconnect_by_func (gimp_get_user_context (shell->display->gimp),
                                        tip_tool_changed, shell);
  gimp_display_shell_tip_hide (shell);
  g_clear_pointer (&shell->tip_tool, g_free);
}

void
gimp_display_shell_tip_hide (GimpDisplayShell *shell)
{
  g_return_if_fail (GIMP_IS_DISPLAY_SHELL (shell));

  if (shell->tip)
    gtk_widget_destroy (shell->tip);
}
