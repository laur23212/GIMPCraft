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

/* gimplayoutchooser.c — Pictures of the layouts to choose from, and their
 *                       colors.
 *
 * exports: gimp_layout_chooser_new()
 * used_by: app/dialogs/welcome-dialog.c, app/display/gimpstudioheader.c
 * related: app/config/gimpguiconfig.c (what is stored), themes/
 * rules:   Every click can be seen at once behind it, there is no "Apply". The
 *          colors are those of the layout that is chosen, the others keep
 *          theirs.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "config/gimpguiconfig.h"

#include "core/gimp.h"

#include "gimplayoutchooser.h"

#include "gimp-intl.h"


typedef struct
{
  GimpLayoutKind  layout;
  const gchar    *name;
  const gchar    *text;
} LayoutInfo;

static const LayoutInfo layouts[] =
{
  { GIMP_LAYOUT_STUDIO,  N_("Studio"),
    N_("For designs. Templates, text and pictures on a page, like on a design "
       "website") },
  { GIMP_LAYOUT_EASY,    N_("Easy Mode"),
    N_("For photos. Big buttons for everyday jobs, in plain words") },
  { GIMP_LAYOUT_CLASSIC, N_("Classic"),
    N_("For professionals. All menus, tools and panels") }
};

typedef struct
{
  const gchar *theme;     /*  a folder in "themes"  */
  const gchar *name;
  guint32      color;
  guint32      second;
} ThemeInfo;

static const ThemeInfo themes[] =
{
  { "GIMPCraft", N_("GIMPCraft"), 0x2680eb, 0x525252 },
  { "Violet",    N_("Violet"),    0x7d2ae8, 0x13b6c4 },
  { "Ocean",     N_("Ocean"),     0x0b74d1, 0x14c3b2 },
  { "Forest",    N_("Forest"),    0x1f7a4d, 0xa3c644 },
  { "Rose",      N_("Rose"),      0xd6336c, 0xff9e7a },
  { "Sunset",    N_("Sunset"),    0xd9480f, 0xffc145 },

  /*  calm around the picture, for work with colors  */
  { "Graphite",  N_("Graphite"),  0x3c3c3c, 0xb4b4b4 },
  { "Cherry",    N_("Cherry"),    0xc92a3a, 0x5a5a5a },
  { "Gold",      N_("Gold"),      0xb8820f, 0x4a4a4a },
  { "Midnight",  N_("Midnight"),  0x16203a, 0x5b7cff },
  { "Coffee",    N_("Coffee"),    0x4a3428, 0xd8a878 },
  { "Contrast",  N_("High contrast"), 0x000000, 0xffffff }
};

static const struct
{
  GimpThemeScheme  scheme;
  const gchar     *name;
}
schemes[] =
{
  { GIMP_THEME_LIGHT, N_("Light") },
  { GIMP_THEME_GRAY,  N_("Gray")  },
  { GIMP_THEME_DARK,  N_("Dark")  }
};

static const struct
{
  GimpStartLayout  start;
  const gchar     *name;
}
starts[] =
{
  { GIMP_START_LAYOUT_LAST,    N_("Last used") },
  { GIMP_START_LAYOUT_STUDIO,  N_("Studio")    },
  { GIMP_START_LAYOUT_EASY,    N_("Easy Mode") },
  { GIMP_START_LAYOUT_CLASSIC, N_("Classic")   }
};

typedef struct
{
  GimpGuiConfig *config;
  GtkWidget     *box;
  GtkWidget     *layouts[G_N_ELEMENTS (layouts)];
  GtkWidget     *themes[G_N_ELEMENTS (themes)];
  GtkWidget     *schemes[G_N_ELEMENTS (schemes)];
  GtkWidget     *starts[G_N_ELEMENTS (starts)];
  gboolean       updating;
} Chooser;


/*  the pictures  */

static void
draw_box (cairo_t *cr,
          gdouble  x,
          gdouble  y,
          gdouble  width,
          gdouble  height,
          gdouble  radius,
          guint32  rgb)
{
  if (radius > 0.0)
    {
      cairo_new_sub_path (cr);
      cairo_arc (cr, x + width - radius, y + radius, radius,
                 -G_PI / 2.0, 0.0);
      cairo_arc (cr, x + width - radius, y + height - radius, radius,
                 0.0, G_PI / 2.0);
      cairo_arc (cr, x + radius, y + height - radius, radius,
                 G_PI / 2.0, G_PI);
      cairo_arc (cr, x + radius, y + radius, radius, G_PI, 1.5 * G_PI);
      cairo_close_path (cr);
    }
  else
    {
      cairo_rectangle (cr, x, y, width, height);
    }

  cairo_set_source_rgb (cr,
                        ((rgb >> 16) & 0xff) / 255.0,
                        ((rgb >>  8) & 0xff) / 255.0,
                        (rgb         & 0xff) / 255.0);
  cairo_fill (cr);
}

/*  A small photo: a sky, a sun and hills  */
static void
draw_photo (cairo_t *cr,
            gdouble  x,
            gdouble  y,
            gdouble  width,
            gdouble  height)
{
  draw_box (cr, x, y, width, height, 0.0, 0x9cc9ea);
  cairo_arc (cr, x + width * 0.74, y + height * 0.3, height * 0.12,
             0.0, 2.0 * G_PI);
  cairo_set_source_rgb (cr, 1.0, 0.87, 0.45);
  cairo_fill (cr);
  cairo_move_to (cr, x, y + height);
  cairo_line_to (cr, x, y + height * 0.72);
  cairo_line_to (cr, x + width * 0.34, y + height * 0.42);
  cairo_line_to (cr, x + width * 0.6, y + height * 0.76);
  cairo_line_to (cr, x + width * 0.8, y + height * 0.58);
  cairo_line_to (cr, x + width, y + height * 0.8);
  cairo_line_to (cr, x + width, y + height);
  cairo_close_path (cr);
  cairo_set_source_rgb (cr, 0.27, 0.48, 0.42);
  cairo_fill (cr);
}

static gboolean
chooser_draw_layout (GtkWidget *area,
                     cairo_t   *cr,
                     gpointer   data)
{
  const LayoutInfo *info = data;
  gint              i;

  /*  all sizes are for 150 x 92  */
  cairo_scale (cr,
               gtk_widget_get_allocated_width  (area) / 150.0,
               gtk_widget_get_allocated_height (area) / 92.0);

  switch (info->layout)
    {
    case GIMP_LAYOUT_STUDIO:
      {
        cairo_pattern_t *header = cairo_pattern_create_linear (0, 0, 150, 0);

        draw_box (cr, 0, 0, 150, 92, 6, 0xeef0f5);
        cairo_pattern_add_color_stop_rgb (header, 0.0, 0.07, 0.71, 0.77);
        cairo_pattern_add_color_stop_rgb (header, 1.0, 0.49, 0.16, 0.91);
        cairo_save (cr);
        cairo_rectangle (cr, 0, 0, 150, 11);
        cairo_clip (cr);
        draw_box (cr, 0, 0, 150, 92, 6, 0xffffff);
        cairo_new_sub_path (cr);
        cairo_rectangle (cr, 0, 3, 150, 8);
        cairo_rectangle (cr, 3, 0, 144, 3);
        cairo_set_source (cr, header);
        cairo_fill (cr);
        cairo_restore (cr);
        cairo_pattern_destroy (header);

        draw_box (cr, 127, 3, 18, 5, 2, 0xffffff);
        draw_box (cr, 0, 11, 48, 75, 0, 0xffffff);
        for (i = 0; i < 5; i++)
          draw_box (cr, 4, 16 + i * 14, 7, 7, 2,
                    i == 0 ? 0x7d2ae8 : 0xc9ccd6);
        draw_box (cr, 17, 16, 27, 6, 3, 0xe6e8ef);
        draw_box (cr, 17, 25, 12, 16, 2, 0xffb3c1);
        draw_box (cr, 32, 25, 12, 11, 2, 0xa5d8ff);
        draw_box (cr, 17, 44, 12, 12, 2, 0xffe066);
        draw_box (cr, 32, 39, 12, 18, 2, 0xb2f2bb);
        draw_box (cr, 17, 59, 12, 18, 2, 0xd0bfff);
        draw_box (cr, 32, 60, 12, 13, 2, 0xffd8a8);
        draw_box (cr, 74, 14, 50, 6, 3, 0xffffff);
        draw_box (cr, 78, 24, 42, 54, 0, 0xffffff);
        draw_photo (cr, 78, 24, 42, 28);
        draw_box (cr, 84, 57, 30, 5, 1, 0x7d2ae8);
        draw_box (cr, 88, 66, 22, 3, 1, 0xb9bdc9);
      }
      break;

    case GIMP_LAYOUT_EASY:
      draw_box (cr, 0, 0, 150, 92, 6, 0x525252);
      draw_box (cr, 4, 3, 14, 4, 1, 0x8a8a8a);
      draw_box (cr, 21, 3, 14, 4, 1, 0x8a8a8a);
      draw_box (cr, 38, 3, 18, 4, 1, 0x2680eb);
      draw_box (cr, 48, 11, 74, 75, 0, 0x272727);
      for (i = 0; i < 5; i++)
        draw_box (cr, 3, 14 + i * 14, 9, 11, 2,
                  i == 1 ? 0x2680eb : 0x6d6d6d);
      for (i = 0; i < 5; i++)
        draw_box (cr, 15, 14 + i * 14, 30, 11, 2, 0x707070);
      draw_photo (cr, 54, 24, 62, 46);
      for (i = 0; i < 3; i++)
        draw_box (cr, 125, 16 + i * 12, 22, 9, 1, 0x6d6d6d);
      break;

    case GIMP_LAYOUT_CLASSIC:
      draw_box (cr, 0, 0, 150, 92, 6, 0x525252);
      for (i = 0; i < 7; i++)
        draw_box (cr, 5 + i * 11, 3, 8, 3, 1, 0xa0a0a0);
      draw_box (cr, 4, 9, 142, 5, 1, 0x5f5f5f);
      draw_box (cr, 12, 17, 94, 69, 0, 0x272727);
      for (i = 0; i < 9; i++)
        draw_box (cr, 3, 18 + i * 7.5, 5, 5, 1, 0x9a9a9a);
      draw_photo (cr, 22, 27, 74, 48);
      draw_box (cr, 109, 17, 38, 20, 0, 0x1d1d1d);
      for (i = 0; i < 9; i++)
        draw_box (cr, 111 + i * 4, 33 - ((i * 7) % 12), 3,
                  3 + ((i * 7) % 12), 0, 0x4fae6b);
      for (i = 0; i < 6; i++)
        draw_box (cr, 109, 41 + i * 8, 38, 6, 1, i == 3 ? 0x2680eb : 0x656565);
      break;
    }

  return TRUE;
}

static gboolean
chooser_draw_theme (GtkWidget *area,
                    cairo_t   *cr,
                    gpointer   data)
{
  const ThemeInfo *info   = data;
  gdouble          width  = gtk_widget_get_allocated_width  (area);
  gdouble          height = gtk_widget_get_allocated_height (area);
  gdouble          radius = MIN (width, height) / 2.0 - 1.0;
  cairo_pattern_t *pattern;

  pattern = cairo_pattern_create_linear (width / 2.0 - radius,
                                         height / 2.0 - radius,
                                         width / 2.0 + radius,
                                         height / 2.0 + radius);
  cairo_pattern_add_color_stop_rgb (pattern, 0.15,
                                    ((info->second >> 16) & 0xff) / 255.0,
                                    ((info->second >>  8) & 0xff) / 255.0,
                                    (info->second         & 0xff) / 255.0);
  cairo_pattern_add_color_stop_rgb (pattern, 0.85,
                                    ((info->color >> 16) & 0xff) / 255.0,
                                    ((info->color >>  8) & 0xff) / 255.0,
                                    (info->color         & 0xff) / 255.0);

  cairo_arc (cr, width / 2.0, height / 2.0, radius, 0.0, 2.0 * G_PI);
  cairo_set_source (cr, pattern);
  cairo_fill (cr);
  cairo_pattern_destroy (pattern);

  return TRUE;
}


/*  what is chosen  */

static void
chooser_sync (Chooser *chooser)
{
  GimpLayoutKind   layout = gimp_gui_config_get_layout (chooser->config);
  GimpThemeScheme  scheme;
  const gchar     *theme;
  gint             i;

  theme = gimp_gui_config_get_theme (chooser->config, &scheme);

  chooser->updating = TRUE;

  for (i = 0; i < G_N_ELEMENTS (layouts); i++)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (chooser->layouts[i]),
                                  layouts[i].layout == layout);

  for (i = 0; i < G_N_ELEMENTS (themes); i++)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (chooser->themes[i]),
                                  ! g_strcmp0 (themes[i].theme, theme));

  for (i = 0; i < G_N_ELEMENTS (schemes); i++)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (chooser->schemes[i]),
                                  schemes[i].scheme == scheme);

  for (i = 0; i < G_N_ELEMENTS (starts); i++)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (chooser->starts[i]),
                                  starts[i].start ==
                                  chooser->config->start_layout);

  chooser->updating = FALSE;
}

static void
chooser_sync_notify (GtkWidget *box)
{
  chooser_sync (g_object_get_data (G_OBJECT (box), "chooser"));
}

static void
chooser_layout_toggled (GtkWidget *button,
                        Chooser   *chooser)
{
  gint i;

  if (chooser->updating)
    return;

  for (i = 0; i < G_N_ELEMENTS (layouts); i++)
    if (chooser->layouts[i] == button)
      gimp_gui_config_set_layout (chooser->config, layouts[i].layout);

  chooser_sync (chooser);
}

static void
chooser_theme_toggled (GtkWidget *button,
                       Chooser   *chooser)
{
  gboolean studio = (gimp_gui_config_get_layout (chooser->config) ==
                     GIMP_LAYOUT_STUDIO);
  gint     i;

  if (chooser->updating)
    return;

  for (i = 0; i < G_N_ELEMENTS (themes); i++)
    if (chooser->themes[i] == button)
      g_object_set (chooser->config,
                    studio ? "studio-theme" : "theme", themes[i].theme,
                    NULL);

  chooser_sync (chooser);
}

static void
chooser_scheme_toggled (GtkWidget *button,
                        Chooser   *chooser)
{
  gboolean studio = (gimp_gui_config_get_layout (chooser->config) ==
                     GIMP_LAYOUT_STUDIO);
  gint     i;

  if (chooser->updating)
    return;

  for (i = 0; i < G_N_ELEMENTS (schemes); i++)
    if (chooser->schemes[i] == button)
      g_object_set (chooser->config,
                    studio ? "studio-theme-color-scheme" : "theme-color-scheme",
                    schemes[i].scheme,
                    NULL);

  chooser_sync (chooser);
}

static void
chooser_start_toggled (GtkWidget *button,
                       Chooser   *chooser)
{
  gint i;

  if (chooser->updating)
    return;

  for (i = 0; i < G_N_ELEMENTS (starts); i++)
    if (chooser->starts[i] == button)
      g_object_set (chooser->config, "start-layout", starts[i].start, NULL);

  chooser_sync (chooser);
}

/*  A few choices side by side, at the end of @row  */
static GtkWidget *
chooser_add_choice (Chooser     *chooser,
                    GtkWidget   *row,
                    const gchar *text)
{
  GtkWidget *label  = gtk_label_new (text);
  GtkWidget *choice = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);

  gtk_box_pack_start (GTK_BOX (chooser->box), row, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (row), label, FALSE, FALSE, 0);

  gtk_style_context_add_class (gtk_widget_get_style_context (choice),
                               "linked");
  gtk_widget_set_valign (choice, GTK_ALIGN_CENTER);
  gtk_box_pack_end (GTK_BOX (row), choice, FALSE, FALSE, 0);

  return choice;
}

static void
chooser_free (Chooser *chooser)
{
  g_object_unref (chooser->config);
  g_free (chooser);
}


/*  public functions  */

GtkWidget *
gimp_layout_chooser_new (Gimp     *gimp,
                         gboolean  large)
{
  Chooser     *chooser;
  GtkWidget   *cards;
  GtkWidget   *row;
  GtkWidget   *choice;
  GtkWidget   *label;
  const gchar *properties[] = { "easy-layout", "studio-layout",
                                "single-window-mode", "start-layout",
                                "theme", "theme-color-scheme",
                                "studio-theme", "studio-theme-color-scheme" };
  gint         i;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);

  chooser = g_new0 (Chooser, 1);

  chooser->config = g_object_ref (GIMP_GUI_CONFIG (gimp->config));
  chooser->box    = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_widget_set_name (chooser->box, "gimp-layout-chooser");
  g_object_set_data_full (G_OBJECT (chooser->box), "chooser", chooser,
                          (GDestroyNotify) chooser_free);

  cards = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_set_homogeneous (GTK_BOX (cards), TRUE);
  gtk_box_pack_start (GTK_BOX (chooser->box), cards, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (layouts); i++)
    {
      GtkWidget *button = gtk_toggle_button_new ();
      GtkWidget *vbox   = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
      GtkWidget *area   = gtk_drawing_area_new ();

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "layout-card");
      gtk_container_add (GTK_CONTAINER (button), vbox);

      gtk_widget_set_size_request (area, large ? 150 : 105, large ? 92 : 64);
      gtk_widget_set_halign (area, GTK_ALIGN_CENTER);
      g_signal_connect (area, "draw",
                        G_CALLBACK (chooser_draw_layout),
                        (gpointer) &layouts[i]);
      gtk_box_pack_start (GTK_BOX (vbox), area, FALSE, FALSE, 0);

      label = gtk_label_new (gettext (layouts[i].name));
      gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                   "layout-name");
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

      if (large)
        {
          label = gtk_label_new (gettext (layouts[i].text));
          gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
          gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_CENTER);
          gtk_label_set_width_chars (GTK_LABEL (label), 20);
          gtk_label_set_max_width_chars (GTK_LABEL (label), 24);
          gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                       "layout-text");
          gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
        }
      else
        {
          gtk_widget_set_tooltip_text (button, gettext (layouts[i].text));
        }

      g_signal_connect (button, "toggled",
                        G_CALLBACK (chooser_layout_toggled), chooser);
      gtk_box_pack_start (GTK_BOX (cards), button, TRUE, TRUE, 0);
      chooser->layouts[i] = button;
    }

  choice = chooser_add_choice (chooser,
                               gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6),
                               _("Colors"));

  for (i = 0; i < G_N_ELEMENTS (schemes); i++)
    {
      GtkWidget *button =
        gtk_toggle_button_new_with_label (gettext (schemes[i].name));

      g_signal_connect (button, "toggled",
                        G_CALLBACK (chooser_scheme_toggled), chooser);
      gtk_box_pack_start (GTK_BOX (choice), button, FALSE, FALSE, 0);
      chooser->schemes[i] = button;
    }

  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_set_homogeneous (GTK_BOX (row), TRUE);
  gtk_box_pack_start (GTK_BOX (chooser->box), row, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (themes); i++)
    {
      GtkWidget *button = gtk_toggle_button_new ();
      GtkWidget *area   = gtk_drawing_area_new ();

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "theme-dot");
      gtk_widget_set_tooltip_text (button, gettext (themes[i].name));
      atk_object_set_name (gtk_widget_get_accessible (button),
                           gettext (themes[i].name));
      gtk_widget_set_size_request (area, 24, 24);
      g_signal_connect (area, "draw",
                        G_CALLBACK (chooser_draw_theme),
                        (gpointer) &themes[i]);
      gtk_container_add (GTK_CONTAINER (button), area);
      g_signal_connect (button, "toggled",
                        G_CALLBACK (chooser_theme_toggled), chooser);
      gtk_widget_set_halign (button, GTK_ALIGN_CENTER);
      gtk_box_pack_start (GTK_BOX (row), button, TRUE, TRUE, 0);
      chooser->themes[i] = button;
    }

  choice = chooser_add_choice (chooser,
                               gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6),
                               _("Start with"));

  for (i = 0; i < G_N_ELEMENTS (starts); i++)
    {
      GtkWidget *button =
        gtk_toggle_button_new_with_label (gettext (starts[i].name));

      g_signal_connect (button, "toggled",
                        G_CALLBACK (chooser_start_toggled), chooser);
      gtk_box_pack_start (GTK_BOX (choice), button, FALSE, FALSE, 0);
      chooser->starts[i] = button;
    }

  if (large)
    {
      label = gtk_label_new (_("You can change this at any time, with the "
                               "button at the top right."));
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
      gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                   "layout-text");
      gtk_box_pack_start (GTK_BOX (chooser->box), label, FALSE, FALSE, 0);
    }

  gtk_widget_show_all (chooser->box);

  for (i = 0; i < G_N_ELEMENTS (properties); i++)
    {
      gchar *signal = g_strconcat ("notify::", properties[i], NULL);

      g_signal_connect_object (chooser->config, signal,
                               G_CALLBACK (chooser_sync_notify), chooser->box,
                               G_CONNECT_SWAPPED);
      g_free (signal);
    }

  chooser_sync (chooser);

  return chooser->box;
}

GtkWidget *
gimp_layout_preview_new (gint layout,
                         gint width,
                         gint height)
{
  GtkWidget *area = gtk_drawing_area_new ();
  gint       i;

  gtk_widget_set_size_request (area, width, height);

  for (i = 0; i < G_N_ELEMENTS (layouts); i++)
    if (layouts[i].layout == (GimpLayoutKind) layout)
      g_signal_connect (area, "draw",
                        G_CALLBACK (chooser_draw_layout),
                        (gpointer) &layouts[i]);

  return area;
}
