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

/* gimpstudiohome.c — The start page of the Studio.
 *
 * exports: see gimpstudiohome.h
 * used_by: app/display/gimpimagewindow.c, gimpstudioheader.c
 * related: app/widgets/gimpdesigns.c, app/display/gimpstudiopages.c
 * rules:   Shown while no picture is open, and with the button with the house.
 *          Everything on it needs one click.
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
#include "core/gimpcontainer.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimagefile.h"
#include "core/gimplist.h"

#include "file/file-open.h"

#include "menus/menus.h"

#include "widgets/gimpaction.h"
#include "widgets/gimpdesigns.h"
#include "widgets/gimpuimanager.h"
#include "widgets/gimpview.h"
#include "widgets/gimpwidgets-utils.h"

#include "gimpeasypanel.h"
#include "gimpeasywidgets.h"
#include "gimplayoutchooser.h"
#include "gimpstudiohome.h"
#include "gimpstudiopages.h"

#include "gimp-intl.h"


#define SHELF_HEIGHT  170
#define RECENT_WIDTH  190
#define RECENT_HEIGHT 128
#define N_RECENT      12


static const GimpStudioFormat formats[] =
{
  { N_("Instagram post"), N_("1080 × 1350"), "gimp-instant-photo",
    1080, 1350, 96.0, 0xd6336c },
  { N_("Square post"),    N_("1080 × 1080"), "gimp-tool-rect-select",
    1080, 1080, 96.0, 0xe8590c },
  { N_("Story"),          N_("1080 × 1920"), "gimp-share",
    1080, 1920, 96.0, 0x9c36b5 },
  { N_("Video thumbnail"), N_("1280 × 720"), "gimp-tool-frame",
    1280, 720, 96.0, 0xe03131 },
  { N_("Presentation"),   N_("1920 × 1080"), "gimp-pictures",
    1920, 1080, 96.0, 0xf08c00 },
  { N_("Poster"),         N_("A3, to print"), "gimp-templates",
    3508, 4961, 300.0, 0x1971c2 },
  { N_("Flyer"),          N_("A5, to print"), "gimp-collage",
    1748, 2480, 300.0, 0x0c8599 },
  { N_("Page"),           N_("A4, to print"), "document-new",
    2480, 3508, 300.0, 0x4263eb },
  { N_("Invitation"),     N_("5 × 7 inches"), "gimp-elements",
    1500, 2100, 300.0, 0xc2255c },
  { N_("Business card"),  N_("85 × 55 mm"),  "gimp-portrait",
    1004, 650, 300.0, 0x2f9e44 },
  { N_("Cover picture"),  N_("1640 × 624"),  "gimp-tool-perspective",
    1640, 624, 96.0, 0x364fc7 },
  { N_("Logo"),           N_("1000 × 1000"), "gimp-tool-path",
    1000, 1000, 96.0, 0x6741d9 }
};

/*  not among those above, because a design cannot be copied to this "size"  */
static const GimpStudioFormat collage =
{
  N_("Photo collage"), N_("Split screens"), "gimp-split", 1080, 1350, 96.0, 0x7048e8
};

typedef struct
{
  GimpContext *context;
  GtkWidget   *easy_panel;
  GtkWidget   *box;
  GtkWidget   *back;
  GtkWidget   *search;
  GtkWidget   *found;         /*  the results, in place of the shelves  */
  GtkWidget   *found_text;
  GtkWidget   *flow;
  GtkWidget   *shelves;
  GtkWidget   *recent_label;
  GtkWidget   *recent;
} Home;


const GimpStudioFormat *
gimp_studio_get_formats (gint *n_formats)
{
  g_return_val_if_fail (n_formats != NULL, NULL);

  *n_formats = G_N_ELEMENTS (formats);

  return formats;
}


/*  shelves: one line of things, as many as there are  */

static void
home_shelf_move (GtkWidget *button,
                 GtkWidget *scrolled)
{
  GtkAdjustment *adjustment;
  gint           step = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                            "step"));

  adjustment = gtk_scrolled_window_get_hadjustment (GTK_SCROLLED_WINDOW (scrolled));
  gtk_adjustment_set_value (adjustment,
                            gtk_adjustment_get_value (adjustment) +
                            step * 0.8 *
                            gtk_adjustment_get_page_size (adjustment));
}

static void
home_shelf_changed (GtkAdjustment *adjustment,
                    GtkWidget     *arrows)
{
  gdouble value = gtk_adjustment_get_value (adjustment);
  gdouble end   = (gtk_adjustment_get_upper (adjustment) -
                   gtk_adjustment_get_page_size (adjustment));
  GList  *children = gtk_container_get_children (GTK_CONTAINER (arrows));

  gtk_widget_set_opacity (arrows, end > 1.0 ? 1.0 : 0.0);
  gtk_widget_set_sensitive (children->data,       value > 1.0);
  gtk_widget_set_sensitive (children->next->data, value < end - 1.0);

  g_list_free (children);
}

/*  The wheel moves the page, not the shelf the pointer happens to be on  */
static gboolean
home_shelf_scroll (GtkWidget      *scrolled,
                   GdkEventScroll *event,
                   Home           *home)
{
  GdkScrollDirection direction;
  gdouble            dx, dy;

  if (gdk_event_get_scroll_deltas ((GdkEvent *) event, &dx, &dy))
    {
      if (ABS (dx) > ABS (dy))
        return FALSE;
    }
  else if (gdk_event_get_scroll_direction ((GdkEvent *) event, &direction) &&
           (direction == GDK_SCROLL_LEFT || direction == GDK_SCROLL_RIGHT ||
            (event->state & GDK_SHIFT_MASK)))
    {
      return FALSE;
    }

  gtk_propagate_event (home->box, (GdkEvent *) event);

  return TRUE;
}

/*  Returns the box for what is on it, @vbox gets the title and the shelf  */
static GtkWidget *
home_shelf_new (Home        *home,
                GtkWidget   *vbox,
                const gchar *title,
                GtkWidget  **header)
{
  GtkWidget *line   = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *arrows = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  GtkWidget *scrolled;
  GtkWidget *box;
  GtkWidget *label;
  gint       i;

  label = gtk_label_new (title);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "studio-shelf-title");
  gtk_box_pack_start (GTK_BOX (line), label, FALSE, FALSE, 0);
  gtk_box_pack_end (GTK_BOX (line), arrows, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox), line, FALSE, FALSE, 0);

  scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
  gtk_box_pack_start (GTK_BOX (vbox), scrolled, FALSE, FALSE, 0);
  g_signal_connect (scrolled, "scroll-event",
                    G_CALLBACK (home_shelf_scroll), home);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_container_add (GTK_CONTAINER (scrolled), box);

  for (i = 0; i < 2; i++)
    {
      GtkWidget *button =
        gtk_button_new_from_icon_name (i ? GIMP_ICON_GO_NEXT :
                                           GIMP_ICON_GO_PREVIOUS,
                                       GTK_ICON_SIZE_MENU);

      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_widget_set_tooltip_text (button, i ? _("More") : _("Back"));
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-arrow");
      g_object_set_data (G_OBJECT (button), "step",
                         GINT_TO_POINTER (i ? 1 : -1));
      g_signal_connect (button, "clicked",
                        G_CALLBACK (home_shelf_move), scrolled);
      gtk_box_pack_start (GTK_BOX (arrows), button, FALSE, FALSE, 0);
    }

  g_signal_connect_object (gtk_scrolled_window_get_hadjustment (GTK_SCROLLED_WINDOW (scrolled)),
                           "changed", G_CALLBACK (home_shelf_changed),
                           arrows, 0);
  g_signal_connect_object (gtk_scrolled_window_get_hadjustment (GTK_SCROLLED_WINDOW (scrolled)),
                           "value-changed", G_CALLBACK (home_shelf_changed),
                           arrows, 0);

  if (header)
    *header = line;

  return box;
}


/*  what the buttons do  */

static void
home_format_clicked (GtkWidget *button,
                     Home      *home)
{
  const GimpStudioFormat *format = g_object_get_data (G_OBJECT (button), "format");

  gimp_studio_new_page (home->context, format->width, format->height,
                        format->resolution, gettext (format->name));

  if (format == &collage)
    gimp_easy_panel_open (home->easy_panel, "split");
}

static void
home_action_clicked (GtkWidget  *button,
                     GimpAction *action)
{
  gimp_action_activate (action);
}

static void
home_recent_clicked (GtkWidget *button,
                     Home      *home)
{
  GFile             *file   = g_object_ref (g_object_get_data (G_OBJECT (button), "file"));
  GimpPDBStatusType  status;
  GError            *error  = NULL;

  if (! file_open_with_display (home->context->gimp, home->context, NULL,
                                file, FALSE,
                                G_OBJECT (gimp_widget_get_monitor (button)),
                                &status, &error) &&
      status != GIMP_PDB_CANCEL)
    gimp_message (home->context->gimp, G_OBJECT (home->box), GIMP_MESSAGE_ERROR,
                  _("Opening '%s' failed:\n\n%s"),
                  gimp_file_get_utf8_name (file), error ? error->message : "");

  g_clear_error (&error);
  g_object_unref (file);
}

static void
home_fill_recent (Home *home)
{
  GList *list;
  gint   n = 0;

  gtk_container_foreach (GTK_CONTAINER (home->recent),
                         (GtkCallback) gtk_widget_destroy, NULL);

  for (list = GIMP_LIST (home->context->gimp->documents)->queue->head;
       list && n < N_RECENT &&
       home->context->gimp->config->save_document_history;
       list = g_list_next (list))
    {
      GFile     *file = gimp_imagefile_get_file (list->data);
      GtkWidget *button;
      GtkWidget *vbox;
      GtkWidget *label;
      gchar     *name;

      /*  what was deleted or is on a disk that is not there  */
      if (! file || ! g_file_is_native (file) ||
          ! g_file_query_exists (file, NULL))
        continue;

      button = gtk_button_new ();
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-recent");

      vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
      gtk_container_add (GTK_CONTAINER (button), vbox);
      gtk_box_pack_start (GTK_BOX (vbox),
                          gimp_view_new_full (home->context, list->data,
                                              RECENT_WIDTH, RECENT_HEIGHT, 0,
                                              FALSE, FALSE, FALSE),
                          FALSE, FALSE, 0);

      name  = g_file_get_basename (file);
      label = gtk_label_new (name);
      gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_MIDDLE);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 20);
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
      gtk_widget_set_tooltip_text (button, gimp_file_get_utf8_name (file));
      g_free (name);

      g_object_set_data_full (G_OBJECT (button), "file", g_object_ref (file),
                              g_object_unref);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (home_recent_clicked), home);
      gtk_box_pack_start (GTK_BOX (home->recent), button, FALSE, FALSE, 0);
      n++;
    }

  gtk_widget_show_all (home->recent);
  gtk_widget_set_visible (home->recent_label, n > 0);
  gtk_widget_set_visible (gtk_widget_get_ancestor (home->recent,
                                                   GTK_TYPE_SCROLLED_WINDOW),
                          n > 0);
}

static void
home_search (Home *home)
{
  const gchar      *text = gtk_entry_get_text (GTK_ENTRY (home->search));
  GPtrArray        *designs;
  gint              n;
  gint              i;

  gtk_container_foreach (GTK_CONTAINER (home->flow),
                         (GtkCallback) gtk_widget_destroy, NULL);

  gtk_widget_set_visible (home->found,   *text != '\0');
  gtk_widget_set_visible (home->shelves, *text == '\0');

  if (! *text)
    return;

  designs = gimp_designs_find (text);
  n       = designs->len;

  for (i = 0; i < n; i++)
    gtk_container_add (GTK_CONTAINER (home->flow),
                       gimp_studio_design_button_new (home->context,
                                                      g_ptr_array_index (designs, i),
                                                      -1, SHELF_HEIGHT));

  g_ptr_array_unref (designs);

  gtk_widget_show_all (home->flow);

  if (n)
    {
      gchar *message = g_strdup_printf (ngettext ("%d template",
                                                  "%d templates", n), n);

      gtk_label_set_text (GTK_LABEL (home->found_text), message);
      g_free (message);
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (home->found_text),
                          _("Nothing was found. Try one word, like: card, "
                            "sale, photos."));
    }
}

/*  The shelves. What is looked for most comes first, and the pages without a
 *  purpose never
 */
static const GimpDesignPurpose purposes[] =
{
  GIMP_DESIGN_OWN,      /*  all of them, also those with a purpose  */
  GIMP_DESIGN_SOCIAL, GIMP_DESIGN_WEDDING, GIMP_DESIGN_CELEBRATE,
  GIMP_DESIGN_BABY, GIMP_DESIGN_NURSERY, GIMP_DESIGN_SCHOOL,
  GIMP_DESIGN_CAMPUS, GIMP_DESIGN_SEATING, GIMP_DESIGN_EVENT,
  GIMP_DESIGN_CONFERENCE, GIMP_DESIGN_DIPLOMA, GIMP_DESIGN_UNIVERSITY,
  GIMP_DESIGN_VIDEO,
  GIMP_DESIGN_BOOKMARK, GIMP_DESIGN_COVER, GIMP_DESIGN_SELL,
  GIMP_DESIGN_TICKET, GIMP_DESIGN_WORK, GIMP_DESIGN_PLAN, GIMP_DESIGN_WALL,
  GIMP_DESIGN_BANNER, GIMP_DESIGN_BRAND, GIMP_DESIGN_PHOTOS
};

/*  One shelf for each purpose, without those where everything was deleted  */
static void
home_fill_shelves (Home *home)
{
  GPtrArray *designs;
  gint       i, p;

  gtk_container_foreach (GTK_CONTAINER (home->shelves),
                         (GtkCallback) gtk_widget_destroy, NULL);

  designs = gimp_designs_list ();

  for (p = 0; p < G_N_ELEMENTS (purposes); p++)
    {
      GtkWidget *box = NULL;

      for (i = 0; i < designs->len; i++)
        {
          const GimpDesign *design = g_ptr_array_index (designs, i);

          if (design->purpose != purposes[p] &&
              ! (design->own && purposes[p] == GIMP_DESIGN_OWN))
            continue;

          if (! box)
            box = home_shelf_new (home, home->shelves,
                                  gimp_design_purpose_get_name (purposes[p]),
                                  NULL);

          gtk_box_pack_start (GTK_BOX (box),
                              gimp_studio_design_button_new (home->context,
                                                             design,
                                                             -1, SHELF_HEIGHT),
                              FALSE, FALSE, 0);
        }
    }

  g_ptr_array_unref (designs);

  gtk_container_foreach (GTK_CONTAINER (home->shelves),
                         (GtkCallback) gtk_widget_show_all, NULL);
}

static void
home_designs_changed (GtkWidget *box)
{
  Home *home = g_object_get_data (G_OBJECT (box), "home");

  home_fill_shelves (home);
  home_search (home);
}

static gboolean
home_draw_icon (GtkWidget *area,
                cairo_t   *cr,
                gpointer   data)
{
  const GimpStudioFormat *format = data;
  gdouble                 size   = gtk_widget_get_allocated_width (area);
  gdouble                 radius = 14.0;
  gint                    scale  = gtk_widget_get_scale_factor (area);
  gdouble                 red    = ((format->color >> 16) & 0xff) / 255.0;
  gdouble                 green  = ((format->color >>  8) & 0xff) / 255.0;
  gdouble                 blue   = (format->color         & 0xff) / 255.0;
  GdkRGBA                 white  = { 1.0, 1.0, 1.0, 1.0 };
  cairo_pattern_t        *pattern;
  GtkIconInfo            *info;
  gchar                  *name;

  cairo_new_sub_path (cr);
  cairo_arc (cr, size - radius, radius, radius, -G_PI / 2.0, 0.0);
  cairo_arc (cr, size - radius, size - radius, radius, 0.0, G_PI / 2.0);
  cairo_arc (cr, radius, size - radius, radius, G_PI / 2.0, G_PI);
  cairo_arc (cr, radius, radius, radius, G_PI, 1.5 * G_PI);
  cairo_close_path (cr);

  pattern = cairo_pattern_create_linear (0.0, 0.0, size, size);
  cairo_pattern_add_color_stop_rgb (pattern, 0.0,
                                    red   + 0.22 * (1.0 - red),
                                    green + 0.22 * (1.0 - green),
                                    blue  + 0.22 * (1.0 - blue));
  cairo_pattern_add_color_stop_rgb (pattern, 1.0, red, green, blue);
  cairo_set_source (cr, pattern);
  cairo_fill (cr);
  cairo_pattern_destroy (pattern);

  name = g_strconcat (format->icon, "-symbolic", NULL);
  info = gtk_icon_theme_lookup_icon_for_scale (gtk_icon_theme_get_default (),
                                               name, 26, scale,
                                               GTK_ICON_LOOKUP_FORCE_SIZE);
  g_free (name);

  if (info)
    {
      GdkPixbuf *pixbuf = gtk_icon_info_load_symbolic (info, &white,
                                                       NULL, NULL, NULL,
                                                       NULL, NULL);

      if (pixbuf)
        {
          cairo_surface_t *surface =
            gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);

          cairo_set_source_surface (cr, surface,
                                    (size - 26.0) / 2.0, (size - 26.0) / 2.0);
          cairo_paint (cr);
          cairo_surface_destroy (surface);
          g_object_unref (pixbuf);
        }

      g_object_unref (info);
    }

  return TRUE;
}

static void
home_add_action (Home        *home,
                 GtkWidget   *box,
                 const gchar *action_name,
                 const gchar *icon,
                 const gchar *text)
{
  GimpAction *action =
    gimp_ui_manager_find_action (menus_get_image_manager_singleton (home->context->gimp),
                                 NULL, action_name);
  GtkWidget  *button;
  GtkWidget  *hbox;

  if (! action)
    return;

  button = gtk_button_new ();
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button),
                               "studio-chip");

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_container_add (GTK_CONTAINER (button), hbox);
  gtk_box_pack_start (GTK_BOX (hbox),
                      gtk_image_new_from_icon_name (icon, GTK_ICON_SIZE_MENU),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (hbox), gtk_label_new (text), FALSE, FALSE, 0);

  g_signal_connect (button, "clicked",
                    G_CALLBACK (home_action_clicked), action);
  gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
}

static void
home_map (Home *home)
{
  home_fill_recent (home);
  gtk_widget_set_visible (home->back,
                          gimp_context_get_image (home->context) != NULL);
}

/*  The other two ways to work are the first thing on the page: who came for
 *  them does not have to look for them.
 */
static void
home_door_clicked (GtkWidget *button,
                   Home      *home)
{
  gimp_gui_config_set_layout (GIMP_GUI_CONFIG (home->context->gimp->config),
                              GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                                  "layout")));
}

static void
home_add_doors (Home      *home,
                GtkWidget *body)
{
  static const struct
  {
    GimpLayoutKind  layout;
    const gchar    *title;
    const gchar    *text;
  }
  doors[] =
  {
    { GIMP_LAYOUT_CLASSIC,
      N_("Professional tools"),
      N_("Every tool for photos and graphics, with layers, masks and menus. "
         "For people who know Photoshop or GIMP") },
    { GIMP_LAYOUT_EASY,
      N_("Quick photo edit"),
      N_("Better light, smooth skin, another background. A few clicks, no "
         "experience needed") }
  };

  GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 14);
  gint       i;

  gtk_box_set_homogeneous (GTK_BOX (row), TRUE);
  gtk_widget_set_halign (row, GTK_ALIGN_START);
  gtk_widget_set_margin_start (row, 4);
  gtk_box_pack_start (GTK_BOX (body), row, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (doors); i++)
    {
      GtkWidget *button = gtk_button_new ();
      GtkWidget *hbox   = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 14);
      GtkWidget *vbox   = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
      GtkWidget *label;

      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-door");
      gtk_container_add (GTK_CONTAINER (button), hbox);
      gtk_box_pack_start (GTK_BOX (hbox),
                          gimp_layout_preview_new (doors[i].layout, 137, 84),
                          FALSE, FALSE, 0);

      gtk_widget_set_valign (vbox, GTK_ALIGN_CENTER);
      gtk_box_pack_start (GTK_BOX (hbox), vbox, TRUE, TRUE, 0);

      label = gtk_label_new (gettext (doors[i].title));
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                   "studio-shelf-title");
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

      label = gtk_label_new (gettext (doors[i].text));
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
      gtk_label_set_width_chars (GTK_LABEL (label), 38);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 38);
      gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                   "studio-row-text");
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

      g_object_set_data (G_OBJECT (button), "layout",
                         GINT_TO_POINTER (doors[i].layout));
      g_signal_connect (button, "clicked",
                        G_CALLBACK (home_door_clicked), home);
      gtk_box_pack_start (GTK_BOX (row), button, TRUE, TRUE, 0);
    }
}

static void
home_free (Home *home)
{
  g_object_unref (home->context);
  g_free (home);
}


/*  public functions  */

GtkWidget *
gimp_studio_home_new (GimpContext *context,
                      GtkWidget   *easy_panel,
                      GCallback    back,
                      gpointer     back_data)
{
  Home             *home;
  GtkWidget        *page;
  GtkWidget        *hero;
  GtkWidget        *body;
  GtkWidget        *box;
  GtkWidget        *label;
  gint              i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  home = g_new0 (Home, 1);

  home->context    = g_object_ref (context);
  home->easy_panel = easy_panel;
  home->box        = gtk_scrolled_window_new (NULL, NULL);
  gtk_widget_set_name (home->box, "gimp-studio-home");
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (home->box),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  g_object_set_data_full (G_OBJECT (home->box), "home", home,
                          (GDestroyNotify) home_free);

  page = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gtk_container_add (GTK_CONTAINER (home->box), page);

  /*  the colored part  */
  hero = gtk_box_new (GTK_ORIENTATION_VERTICAL, 14);
  gtk_style_context_add_class (gtk_widget_get_style_context (hero),
                               "studio-hero");
  gtk_box_pack_start (GTK_BOX (page), hero, FALSE, FALSE, 0);

  home->back = gtk_button_new_with_label (_("‹ Back to your design"));
  gtk_widget_set_halign (home->back, GTK_ALIGN_START);
  gtk_widget_set_focus_on_click (home->back, FALSE);
  gtk_widget_set_no_show_all (home->back, TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (home->back),
                               "studio-chip");
  g_signal_connect_swapped (home->back, "clicked", back, back_data);
  gtk_box_pack_start (GTK_BOX (hero), home->back, FALSE, FALSE, 0);

  label = gtk_label_new (_("What would you like to make?"));
  gtk_style_context_add_class (gtk_widget_get_style_context (label),
                               "studio-hero-title");
  gtk_box_pack_start (GTK_BOX (hero), label, FALSE, FALSE, 0);

  home->search = gtk_search_entry_new ();
  gtk_entry_set_placeholder_text (GTK_ENTRY (home->search),
                                  _("Search templates: birthday, menu, sale…"));
  gtk_widget_set_halign (home->search, GTK_ALIGN_CENTER);
  gtk_widget_set_size_request (home->search, 560, -1);
  gtk_style_context_add_class (gtk_widget_get_style_context (home->search),
                               "studio-hero-search");
  g_signal_connect_swapped (home->search, "search-changed",
                            G_CALLBACK (home_search), home);
  g_signal_connect (home->search, "stop-search",
                    G_CALLBACK (gtk_entry_set_text), (gpointer) "");
  gtk_box_pack_start (GTK_BOX (hero), home->search, FALSE, FALSE, 0);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_widget_set_halign (box, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (hero), box, FALSE, FALSE, 0);
  home_add_action (home, box, "file-open", "gimp-pictures",
                   _("Open a photo"));
  home_add_action (home, box, "python-fu-create-with-ai", "gimp-reimagine",
                   _("Create with AI"));
  home_add_action (home, box, "python-fu-templates", "gimp-templates",
                   _("All templates"));
  home_add_action (home, box, "image-template-from-photo",
                   "gimp-photo-template", _("Template from a photo"));
  home_add_action (home, box, "image-new", "document-new",
                   _("Custom size"));

  /*  what is below it is not wider than one can look at  */
  body = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
  gtk_style_context_add_class (gtk_widget_get_style_context (body),
                               "studio-body");
  gtk_box_pack_start (GTK_BOX (page), body, FALSE, FALSE, 0);

  home_add_doors (home, body);

  box = home_shelf_new (home, body, _("Design something, from an empty page"),
                        NULL);

  for (i = 0; i <= G_N_ELEMENTS (formats); i++)
    {
      const GimpStudioFormat *format = (i == 0) ? &collage : &formats[i - 1];

      GtkWidget *button = gtk_button_new ();
      GtkWidget *vbox   = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
      GtkWidget *area   = gtk_drawing_area_new ();

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-format");
      gtk_container_add (GTK_CONTAINER (button), vbox);

      gtk_widget_set_size_request (area, 58, 58);
      gtk_widget_set_halign (area, GTK_ALIGN_CENTER);
      gtk_widget_set_margin_bottom (area, 6);
      g_signal_connect (area, "draw",
                        G_CALLBACK (home_draw_icon), (gpointer) format);
      gtk_box_pack_start (GTK_BOX (vbox), area, FALSE, FALSE, 0);

      label = gtk_label_new (gettext (format->name));
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

      label = gtk_label_new (gettext (format->text));
      gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                   "studio-row-text");
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

      g_object_set_data (G_OBJECT (button), "format", (gpointer) format);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (home_format_clicked), home);
      gtk_box_pack_start (GTK_BOX (box), button, FALSE, FALSE, 0);
    }

  home->recent = home_shelf_new (home, body, _("Your last designs"),
                                 &home->recent_label);

  /*  the results of the search  */
  home->found = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_widget_set_no_show_all (home->found, TRUE);
  gtk_box_pack_start (GTK_BOX (body), home->found, FALSE, FALSE, 0);
  /*  right below the field, what was typed is above all others  */
  gtk_box_reorder_child (GTK_BOX (body), home->found, 0);

  home->found_text = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (home->found_text), 0.0);
  gtk_style_context_add_class (gtk_widget_get_style_context (home->found_text),
                               "studio-shelf-title");
  gtk_box_pack_start (GTK_BOX (home->found), home->found_text,
                      FALSE, FALSE, 0);
  gtk_widget_show (home->found_text);

  home->flow = gtk_flow_box_new ();
  gtk_flow_box_set_selection_mode (GTK_FLOW_BOX (home->flow),
                                   GTK_SELECTION_NONE);
  gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (home->flow), 12);
  gtk_box_pack_start (GTK_BOX (home->found), home->flow, FALSE, FALSE, 0);
  gtk_widget_show (home->flow);

  /*  the templates  */
  home->shelves = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
  gtk_box_pack_start (GTK_BOX (body), home->shelves, FALSE, FALSE, 0);

  home_fill_shelves (home);

  gimp_designs_connect (G_CALLBACK (home_designs_changed),
                        G_OBJECT (home->box));

  gtk_widget_show_all (page);
  gtk_widget_show (home->box);

  g_signal_connect_swapped (home->box, "map", G_CALLBACK (home_map), home);

  return home->box;
}
