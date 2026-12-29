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

/* gimpeasynames.c — Two lines for an occasion: friends, pets, a wedding...
 *
 * exports: gimp_easy_names_new()
 * used_by: app/display/gimpeasypanel.c, on the page "Text"
 * related: app/core/gimpimage-titles.c has the words and adds them
 * rules:   A photo can be about anything, so weddings are only one group.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-28 | easy mode | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpdatafactory.h"
#include "core/gimpimage.h"
#include "core/gimpimage-titles.h"
#include "core/gimptoolinfo.h"

#include "gimpeasynames.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define PREVIEW_WIDTH  116
#define PREVIEW_HEIGHT 54
#define COLUMNS        2


/*  as they are shown  */
static const struct
{
  const gchar *title;
  GimpNames    names[4];
  gint         n_names;
}
groups[] =
{
  { N_("Friends, family and pets"),
    { GIMP_NAMES_FRIENDS, GIMP_NAMES_PET,
      GIMP_NAMES_FAMILY, GIMP_NAMES_BABY }, 4 },
  { N_("Days to remember"),
    { GIMP_NAMES_BIRTHDAY, GIMP_NAMES_TRAVEL,
      GIMP_NAMES_CATCH, GIMP_NAMES_GRADUATION }, 4 },
  { N_("Couples and weddings"),
    { GIMP_NAMES_AND_DATE, GIMP_NAMES_JUST_MARRIED,
      GIMP_NAMES_SAVE_THE_DATE, GIMP_NAMES_THANK_YOU }, 4 }
};


/*  private functions  */

static void
easy_names_clicked (GtkWidget   *button,
                    GimpContext *context)
{
  GimpImage    *image = gimp_context_get_image (context);
  GimpToolInfo *tool  = gimp_get_tool_info (context->gimp, "gimp-move-tool");
  gint          kind  = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                            "kind"));

  if (! image)
    return;

  gimp_set_busy (context->gimp);
  gimp_image_add_names (image, context, kind);
  gimp_unset_busy (context->gimp);

  /*  a double-click on the words changes them then  */
  if (tool)
    {
      g_object_set (tool->tool_options, "move-current", FALSE, NULL);
      gimp_context_set_tool (context, tool);
    }

  gimp_image_flush (image);
}

static PangoLayout *
easy_names_new_line (PangoContext        *pango,
                     const GimpNamesInfo *info,
                     gint                 line,
                     gdouble              size)
{
  PangoLayout          *layout = pango_layout_new (pango);
  PangoFontDescription *font   = pango_font_description_from_string (info->font[line]);
  PangoAttrList        *attrs  = pango_attr_list_new ();

  pango_attr_list_insert (attrs,
                          pango_attr_letter_spacing_new (info->spacing[line] *
                                                         size * PANGO_SCALE));
  pango_font_description_set_absolute_size (font, size * PANGO_SCALE);
  pango_layout_set_attributes (layout, attrs);
  pango_layout_set_font_description (layout, font);
  pango_layout_set_text (layout, gettext (info->text[line]), -1);
  pango_attr_list_unref (attrs);
  pango_font_description_free (font);

  return layout;
}

static gboolean
easy_names_draw (GtkWidget *area,
                 cairo_t   *cr,
                 gpointer   kind)
{
  const GimpNamesInfo *info  = gimp_names_get_info (GPOINTER_TO_INT (kind));
  PangoContext        *pango = g_object_get_data (G_OBJECT (area), "pango");
  gdouble              w     = gtk_widget_get_allocated_width (area);
  gdouble              h     = gtk_widget_get_allocated_height (area);
  cairo_pattern_t     *night = cairo_pattern_create_linear (0, 0, 0, h);
  gdouble              y[2]  = { 0.40 * h, 0.76 * h };
  gint                 i;

  cairo_pattern_add_color_stop_rgb (night, 0.0, 0.17, 0.20, 0.29);
  cairo_pattern_add_color_stop_rgb (night, 1.0, 0.36, 0.30, 0.36);
  cairo_set_source (cr, night);
  cairo_paint (cr);
  cairo_pattern_destroy (night);

  if (! pango)
    return TRUE;

  cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);

  for (i = 0; i < 2; i++)
    {
      gdouble         size   = i == 0 ? 21.0 : 8.5;
      PangoLayout    *layout = easy_names_new_line (pango, info, i, size);
      PangoRectangle  ink;

      pango_layout_get_pixel_extents (layout, &ink, NULL);

      /*  long words, in other languages  */
      if (ink.width > w - 14.0)
        {
          size *= (w - 14.0) / ink.width;
          g_object_unref (layout);
          layout = easy_names_new_line (pango, info, i, size);
          pango_layout_get_pixel_extents (layout, &ink, NULL);
        }

      cairo_move_to (cr,
                     (w - ink.width) / 2.0 - ink.x,
                     y[i] - ink.height / 2.0 - ink.y);
      pango_cairo_show_layout (cr, layout);
      g_object_unref (layout);
    }

  return TRUE;
}

/*  The fonts of GIMPCraft are known when they are loaded  */
static void
easy_names_map (GtkWidget   *box,
                GimpContext *context)
{
  GList        *areas = g_object_get_data (G_OBJECT (box), "areas");
  PangoFontMap *fontmap;
  PangoContext *pango;
  GList        *list;

  if (g_object_get_data (G_OBJECT (areas->data), "pango"))
    return;

  gimp_data_factory_data_wait (context->gimp->font_factory);

  fontmap = pango_cairo_font_map_new_for_font_type (CAIRO_FONT_TYPE_FT);
  if (! fontmap)
    fontmap = g_object_ref (pango_cairo_font_map_get_default ());
  pango = pango_font_map_create_context (fontmap);

  for (list = areas; list; list = g_list_next (list))
    {
      g_object_set_data_full (list->data, "pango",
                              g_object_ref (pango), g_object_unref);
      gtk_widget_queue_draw (list->data);
    }

  g_object_unref (pango);
  g_object_unref (fontmap);
}


/*  public functions  */

GtkWidget *
gimp_easy_names_new (GimpContext *context)
{
  GtkWidget *box;
  GList     *areas = NULL;
  gint       g, i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_box_pack_start (GTK_BOX (box),
                      gimp_easy_label_new (_("Names and dates"), "heading"),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box),
                      gimp_easy_label_new (_("Double-click on the words in the "
                                             "photo to write your own."), NULL),
                      FALSE, FALSE, 0);

  for (g = 0; g < G_N_ELEMENTS (groups); g++)
    {
      GtkWidget *grid = gtk_grid_new ();

      gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
      gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
      gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
      gtk_box_pack_start (GTK_BOX (box),
                          gimp_easy_label_new (gettext (groups[g].title), NULL),
                          FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (box), grid, FALSE, FALSE, 0);

      for (i = 0; i < groups[g].n_names; i++)
        {
          GtkWidget *button = gtk_button_new ();
          GtkWidget *area   = gtk_drawing_area_new ();
          gint       kind   = groups[g].names[i];

          gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
          gtk_widget_set_focus_on_click (button, FALSE);
          gtk_widget_set_tooltip_text (button,
                                       gettext (gimp_names_get_info (kind)->text[0]));
          gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                       "thumb");
          gtk_widget_set_size_request (area, PREVIEW_WIDTH, PREVIEW_HEIGHT);
          gtk_widget_set_halign (area, GTK_ALIGN_CENTER);
          gtk_container_add (GTK_CONTAINER (button), area);
          gtk_grid_attach (GTK_GRID (grid), button,
                           i % COLUMNS, i / COLUMNS, 1, 1);
          areas = g_list_prepend (areas, area);

          g_object_set_data (G_OBJECT (button), "kind", GINT_TO_POINTER (kind));
          g_signal_connect (area, "draw",
                            G_CALLBACK (easy_names_draw),
                            GINT_TO_POINTER (kind));
          g_signal_connect_object (button, "clicked",
                                   G_CALLBACK (easy_names_clicked),
                                   context, 0);
        }
    }

  g_object_set_data_full (G_OBJECT (box), "areas", areas,
                          (GDestroyNotify) g_list_free);
  g_signal_connect_object (box, "map",
                           G_CALLBACK (easy_names_map),
                           context, G_CONNECT_AFTER);

  gtk_widget_show_all (box);

  return box;
}
