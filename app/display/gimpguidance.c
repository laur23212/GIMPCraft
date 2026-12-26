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
/* gimpguidance.c — Short tips for those who are new. They are read once, and then
 *                  they are out of the way.
 *
 * exports: see gimpguidance.h
 * related: "show-guidance" and "guidance-seen" in app/config/gimpdisplayconfig.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | guidance | created
 */

#include "config.h"

#include <stdlib.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "config/gimpdisplayconfig.h"

#include "gimpguidance.h"

#include "gimp-intl.h"


typedef struct
{
  GimpDisplayConfig *config;
  gchar             *name;

  GtkWidget         *box;
  GtkWidget         *tip;     /*  one of these two is shown  */
  GtkWidget         *small;
  GtkWidget         *more;
  GtkWidget         *how;     /*  NULL without more to tell  */
  gboolean           opened;  /*  with the small button      */
} Guidance;


/*  private functions  */

static void
guidance_update (Guidance *guidance)
{
  gboolean show = (guidance->opened ||
                   (guidance->config->show_guidance &&
                    gimp_guidance_get_count (guidance->config, guidance->name) <
                    GIMP_GUIDANCE_READ));

  gtk_widget_set_visible (guidance->tip,   show);
  gtk_widget_set_visible (guidance->small, ! show);
}

static void
guidance_config_changed (GimpDisplayConfig *config,
                         const GParamSpec  *pspec,
                         GtkWidget         *box)
{
  guidance_update (g_object_get_data (G_OBJECT (box), "gimp-guidance"));
}

static void
guidance_got_it (GtkWidget *button,
                 Guidance  *guidance)
{
  guidance->opened = FALSE;

  if (guidance->how)
    {
      gtk_widget_hide (guidance->more);
      gtk_widget_show (guidance->how);
    }

  gimp_guidance_set_count (guidance->config, guidance->name, GIMP_GUIDANCE_READ);
  guidance_update (guidance);
}

static void
guidance_open (GtkWidget *button,
               Guidance  *guidance)
{
  guidance->opened = TRUE;

  guidance_update (guidance);
}

static void
guidance_show_more (GtkWidget *button,
                    Guidance  *guidance)
{
  gtk_widget_show (guidance->more);
  gtk_widget_hide (button);
}

static void
guidance_free (Guidance *guidance)
{
  g_free (guidance->name);
  g_free (guidance);
}

static GtkWidget *
guidance_label_new (const gchar *text)
{
  GtkWidget *label = gtk_label_new (text);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 32);

  return label;
}

static GtkWidget *
guidance_button_new (const gchar *text,
                     GCallback    callback,
                     Guidance    *guidance)
{
  GtkWidget *button = gtk_button_new_with_label (text);

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (button, FALSE);
  g_signal_connect (button, "clicked", callback, guidance);

  return button;
}


/*  public functions  */

GtkWidget *
gimp_guidance_new (GimpDisplayConfig *config,
                   const gchar       *name,
                   const gchar       *text,
                   const gchar       *more)
{
  Guidance  *guidance;
  GtkWidget *row;

  g_return_val_if_fail (GIMP_IS_DISPLAY_CONFIG (config), NULL);
  g_return_val_if_fail (name != NULL && text != NULL, NULL);

  guidance = g_new0 (Guidance, 1);

  guidance->config = config;
  guidance->name   = g_strdup (name);
  guidance->box    = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  g_object_set_data_full (G_OBJECT (guidance->box), "gimp-guidance", guidance,
                          (GDestroyNotify) guidance_free);

  guidance->tip = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  gtk_style_context_add_class (gtk_widget_get_style_context (guidance->tip),
                               "guidance");
  gtk_box_pack_start (GTK_BOX (guidance->box), guidance->tip, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (guidance->tip), guidance_label_new (text),
                      FALSE, FALSE, 0);

  if (more)
    {
      guidance->more = guidance_label_new (more);
      gtk_box_pack_start (GTK_BOX (guidance->tip), guidance->more,
                          FALSE, FALSE, 4);
    }

  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_pack_start (GTK_BOX (guidance->tip), row, FALSE, FALSE, 0);

  if (more)
    {
      guidance->how = guidance_button_new (_("Tell me more"),
                                           G_CALLBACK (guidance_show_more),
                                           guidance);
      gtk_box_pack_start (GTK_BOX (row), guidance->how, FALSE, FALSE, 0);
    }

  gtk_box_pack_end (GTK_BOX (row),
                    guidance_button_new (_("Got it"),
                                         G_CALLBACK (guidance_got_it), guidance),
                    FALSE, FALSE, 0);

  guidance->small = guidance_button_new (_("Tip"), G_CALLBACK (guidance_open),
                                         guidance);
  gtk_widget_set_tooltip_text (guidance->small, _("Show the tip again"));
  gtk_widget_set_halign (guidance->small, GTK_ALIGN_START);
  gtk_style_context_add_class (gtk_widget_get_style_context (guidance->small),
                               "guidance-small");
  gtk_box_pack_start (GTK_BOX (guidance->box), guidance->small, FALSE, FALSE, 0);

  /*  gtk_widget_show_all() must not show what is hidden  */
  gtk_widget_show_all (guidance->box);
  if (more)
    gtk_widget_hide (guidance->more);
  gtk_widget_set_no_show_all (guidance->box, TRUE);

  g_signal_connect_object (config, "notify::show-guidance",
                           G_CALLBACK (guidance_config_changed),
                           guidance->box, 0);
  g_signal_connect_object (config, "notify::guidance-seen",
                           G_CALLBACK (guidance_config_changed),
                           guidance->box, 0);

  guidance_update (guidance);

  return guidance->box;
}

GtkWidget *
gimp_guidance_button_new (const gchar *title,
                          const gchar *text)
{
  GtkWidget     *button  = gtk_menu_button_new ();
  GtkWidget     *popover = gtk_popover_new (button);
  GtkWidget     *box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  GtkWidget     *label;
  PangoAttrList *attrs   = pango_attr_list_new ();

  g_return_val_if_fail (title != NULL && text != NULL, NULL);

  gtk_container_set_border_width (GTK_CONTAINER (box), 12);
  gtk_container_add (GTK_CONTAINER (popover), box);

  label = guidance_label_new (title);
  pango_attr_list_insert (attrs, pango_attr_weight_new (PANGO_WEIGHT_BOLD));
  gtk_label_set_attributes (GTK_LABEL (label), attrs);
  pango_attr_list_unref (attrs);
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);

  label = guidance_label_new (text);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 52);
  gtk_box_pack_start (GTK_BOX (box), label, FALSE, FALSE, 0);
  gtk_widget_show_all (box);

  gtk_menu_button_set_popover (GTK_MENU_BUTTON (button), popover);
  gtk_container_foreach (GTK_CONTAINER (button),
                         (GtkCallback) gtk_widget_destroy, NULL);
  gtk_container_add (GTK_CONTAINER (button), gtk_label_new ("?"));
  gtk_widget_show_all (button);

  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_can_focus (button, FALSE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_widget_set_tooltip_text (button, title);

  return button;
}

/*  "page-adjust=9,tool-crop=1"  */
gint
gimp_guidance_get_count (GimpDisplayConfig *config,
                         const gchar       *name)
{
  gchar **parts;
  gsize   length;
  gint    count = 0;
  gint    i;

  g_return_val_if_fail (GIMP_IS_DISPLAY_CONFIG (config), 0);
  g_return_val_if_fail (name != NULL, 0);

  parts  = g_strsplit (config->guidance_seen ? config->guidance_seen : "", ",", -1);
  length = strlen (name);

  for (i = 0; parts[i]; i++)
    if (! strncmp (parts[i], name, length) && parts[i][length] == '=')
      count = atoi (parts[i] + length + 1);

  g_strfreev (parts);

  return count;
}

void
gimp_guidance_set_count (GimpDisplayConfig *config,
                         const gchar       *name,
                         gint               count)
{
  GString  *seen = g_string_new (NULL);
  gchar   **parts;
  gsize     length;
  gint      i;

  g_return_if_fail (GIMP_IS_DISPLAY_CONFIG (config));
  g_return_if_fail (name != NULL);

  parts  = g_strsplit (config->guidance_seen ? config->guidance_seen : "", ",", -1);
  length = strlen (name);

  for (i = 0; parts[i]; i++)
    if (*parts[i] &&
        ! (! strncmp (parts[i], name, length) && parts[i][length] == '='))
      g_string_append_printf (seen, "%s,", parts[i]);

  g_string_append_printf (seen, "%s=%d", name, count);

  g_object_set (config, "guidance-seen", seen->str, NULL);

  g_string_free (seen, TRUE);
  g_strfreev (parts);
}
