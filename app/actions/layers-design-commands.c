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

/* layers-design-commands.c — Align layers, copy their styles, change texts.
 *
 * exports: see layers-design-commands.h
 * used_by: app/actions/layers-actions.c
 * rules:   Every command is one step to undo.
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "actions-types.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpcontainer.h"
#include "core/gimpdrawable-filters.h"
#include "core/gimpdrawablefilter.h"
#include "core/gimpdrawablefiltermask.h"
#include "core/gimpimage.h"
#include "core/gimpimage-match-light.h"
#include "core/gimpimage-undo.h"
#include "core/gimpimage-undo-push.h"
#include "core/gimpitem.h"
#include "core/gimplayer.h"
#include "core/gimplist.h"
#include "core/gimppickable.h"
#include "core/gimppickable-auto-shrink.h"

#include "text/gimptext.h"
#include "text/gimptextlayer.h"

#include "widgets/gimphelp-ids.h"

#include "actions.h"
#include "layers-design-commands.h"

#include "gimp-intl.h"


/*  align  */

typedef struct
{
  GimpItem *item;
  gdouble   x, y, width, height;
} Box;

/*  what can be seen of the layer, not its empty borders  */
static void
box_init (Box      *box,
          GimpItem *item)
{
  gint off_x, off_y;
  gint x = 0, y = 0;
  gint width  = gimp_item_get_width  (item);
  gint height = gimp_item_get_height (item);

  gimp_item_get_offset (item, &off_x, &off_y);

  if (gimp_drawable_has_alpha (GIMP_DRAWABLE (item)))
    {
      gint sx, sy, sw, sh;

      gimp_pickable_flush (GIMP_PICKABLE (item));

      if (gimp_pickable_auto_shrink (GIMP_PICKABLE (item),
                                     0, 0, width, height,
                                     &sx, &sy, &sw, &sh) == GIMP_AUTO_SHRINK_SHRINK)
        {
          x      = sx;
          y      = sy;
          width  = sw;
          height = sh;
        }
    }

  box->item   = item;
  box->x      = off_x + x;
  box->y      = off_y + y;
  box->width  = width;
  box->height = height;
}

static gint
box_compare_x (gconstpointer a,
               gconstpointer b)
{
  const Box *box_a = a;
  const Box *box_b = b;
  gdouble    diff  = ((box_a->x + box_a->width  / 2.0) -
                      (box_b->x + box_b->width  / 2.0));

  return diff < 0.0 ? -1 : diff > 0.0;
}

static gint
box_compare_y (gconstpointer a,
               gconstpointer b)
{
  const Box *box_a = a;
  const Box *box_b = b;
  gdouble    diff  = ((box_a->y + box_a->height / 2.0) -
                      (box_b->y + box_b->height / 2.0));

  return diff < 0.0 ? -1 : diff > 0.0;
}

static void
box_move (Box     *box,
          gdouble  x,
          gdouble  y)
{
  gint dx = (gint) RINT (x - box->x);
  gint dy = (gint) RINT (y - box->y);

  if (dx || dy)
    gimp_item_translate (box->item, dx, dy, TRUE);
}

void
layers_align_cmd_callback (GimpAction *action,
                           GVariant   *value,
                           gpointer    data)
{
  GimpImage   *image;
  GList       *layers;
  GList       *iter;
  GArray      *boxes;
  LayersAlign  align = g_variant_get_int32 (value);
  gdouble      x1 = 0.0, y1 = 0.0, x2, y2;
  gint         sel_x, sel_y, sel_width, sel_height;
  gint         i;
  return_if_no_layers (image, layers, data);

  boxes = g_array_new (FALSE, FALSE, sizeof (Box));

  for (iter = layers; iter; iter = iter->next)
    {
      GList *other;
      Box    box;

      /*  it moves with its group  */
      for (other = layers; other; other = other->next)
        if (gimp_viewable_is_ancestor (other->data, iter->data))
          break;

      if (other || gimp_item_is_position_locked (iter->data, NULL))
        continue;

      box_init (&box, iter->data);
      g_array_append_val (boxes, box);
    }

  x2 = gimp_image_get_width  (image);
  y2 = gimp_image_get_height (image);

  if (gimp_item_bounds (GIMP_ITEM (gimp_image_get_mask (image)),
                        &sel_x, &sel_y, &sel_width, &sel_height))
    {
      x1 = sel_x;
      y1 = sel_y;
      x2 = x1 + sel_width;
      y2 = y1 + sel_height;
    }
  else if (boxes->len > 1)
    {
      x1 = y1 =   G_MAXDOUBLE;
      x2 = y2 = - G_MAXDOUBLE;

      for (i = 0; i < boxes->len; i++)
        {
          Box *box = &g_array_index (boxes, Box, i);

          x1 = MIN (x1, box->x);
          y1 = MIN (y1, box->y);
          x2 = MAX (x2, box->x + box->width);
          y2 = MAX (y2, box->y + box->height);
        }
    }

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_ITEM_DISPLACE,
                               C_("undo-type", "Align Layers"));

  if (align == LAYERS_DISTRIBUTE_HORIZONTAL ||
      align == LAYERS_DISTRIBUTE_VERTICAL)
    {
      gboolean horizontal = (align == LAYERS_DISTRIBUTE_HORIZONTAL);

      if (boxes->len > 2)
        {
          gdouble gap = horizontal ? x2 - x1 : y2 - y1;
          gdouble pos = horizontal ? x1 : y1;

          g_array_sort (boxes, horizontal ? box_compare_x : box_compare_y);

          for (i = 0; i < boxes->len; i++)
            {
              Box *box = &g_array_index (boxes, Box, i);

              gap -= horizontal ? box->width : box->height;
            }
          gap /= boxes->len - 1;

          for (i = 0; i < boxes->len; i++)
            {
              Box *box = &g_array_index (boxes, Box, i);

              box_move (box,
                        horizontal ? pos : box->x,
                        horizontal ? box->y : pos);
              pos += gap + (horizontal ? box->width : box->height);
            }
        }
    }
  else
    {
      for (i = 0; i < boxes->len; i++)
        {
          Box     *box = &g_array_index (boxes, Box, i);
          gdouble  x   = box->x;
          gdouble  y   = box->y;

          if (align == LAYERS_ALIGN_LEFT)
            x = x1;
          else if (align == LAYERS_ALIGN_RIGHT)
            x = x2 - box->width;
          else if (align == LAYERS_ALIGN_CENTER || align == LAYERS_ALIGN_BOTH)
            x = (x1 + x2 - box->width) / 2.0;

          if (align == LAYERS_ALIGN_TOP)
            y = y1;
          else if (align == LAYERS_ALIGN_BOTTOM)
            y = y2 - box->height;
          else if (align == LAYERS_ALIGN_MIDDLE || align == LAYERS_ALIGN_BOTH)
            y = (y1 + y2 - box->height) / 2.0;

          box_move (box, x, y);
        }
    }

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);

  g_array_free (boxes, TRUE);
}


/*  texts  */

typedef gchar * (* TextFunc) (const gchar *text,
                              gpointer     data);

/*  Calls @func for the words in @markup, not for its tags  */
static gchar *
change_markup (const gchar *markup,
               TextFunc     func,
               gpointer     data)
{
  static const struct { const gchar *entity; gchar c; } entities[] =
  {
    { "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' },
    { "&quot;", '"' }, { "&apos;", '\'' }, { "&#39;", '\'' }
  };
  GString     *result = g_string_new (NULL);
  const gchar *p      = markup;

  while (*p)
    {
      if (*p == '<')
        {
          const gchar *end = strchr (p, '>');

          if (! end)
            end = p + strlen (p) - 1;

          g_string_append_len (result, p, end + 1 - p);
          p = end + 1;
        }
      else
        {
          GString *words = g_string_new (NULL);
          gchar   *changed;
          gchar   *escaped;

          while (*p && *p != '<')
            {
              gint i;

              for (i = 0; i < G_N_ELEMENTS (entities); i++)
                if (g_str_has_prefix (p, entities[i].entity))
                  break;

              if (i < G_N_ELEMENTS (entities))
                {
                  g_string_append_c (words, entities[i].c);
                  p += strlen (entities[i].entity);
                }
              else
                {
                  g_string_append_c (words, *p++);
                }
            }

          changed = func (words->str, data);
          escaped = g_markup_escape_text (changed, -1);
          g_string_append (result, escaped);

          g_free (escaped);
          g_free (changed);
          g_string_free (words, TRUE);
        }
    }

  return g_string_free (result, FALSE);
}

static gboolean
change_text (GimpTextLayer *layer,
             const gchar   *undo_desc,
             TextFunc       func,
             gpointer       data)
{
  GimpText *text   = gimp_text_layer_get_text (layer);
  gboolean  markup = text->markup != NULL;
  gchar    *before = g_strdup (markup ? text->markup : text->text);
  gchar    *after;
  gboolean  changed;

  if (! before)
    return FALSE;

  after   = markup ? change_markup (before, func, data) : func (before, data);
  changed = strcmp (before, after) != 0;

  if (changed)
    gimp_text_layer_set (layer, undo_desc,
                         markup ? "markup" : "text", after,
                         NULL);

  g_free (before);
  g_free (after);

  return changed;
}

static gchar *
text_upper (const gchar *text,
            gpointer     data)
{
  return g_utf8_strup (text, -1);
}

static gchar *
text_lower (const gchar *text,
            gpointer     data)
{
  return g_utf8_strdown (text, -1);
}

static gchar *
text_title (const gchar *text,
            gpointer     data)
{
  GString  *result = g_string_new (NULL);
  gboolean  inside = FALSE;

  for (; *text; text = g_utf8_next_char (text))
    {
      gunichar c = g_utf8_get_char (text);

      g_string_append_unichar (result,
                               inside ?
                               g_unichar_tolower (c) : g_unichar_totitle (c));

      inside = (g_unichar_isalnum (c) || g_unichar_ismark (c) ||
                c == '\'' || c == 0x2019);
    }

  return g_string_free (result, FALSE);
}

void
layers_text_change_cmd_callback (GimpAction *action,
                                 GVariant   *value,
                                 gpointer    data)
{
  GimpImage        *image;
  GList            *layers;
  GList            *iter;
  LayersTextChange  change = g_variant_get_int32 (value);
  return_if_no_layers (image, layers, data);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_TEXT,
                               C_("undo-type", "Change Text"));

  for (iter = layers; iter; iter = iter->next)
    {
      GimpTextLayer *layer;
      GimpText      *text;
      const gchar   *desc = C_("undo-type", "Change Text");
      gdouble        size;

      if (! gimp_item_is_text_layer (iter->data))
        continue;

      layer = iter->data;
      text  = gimp_text_layer_get_text (layer);
      size  = text->font_size;

      switch (change)
        {
        case LAYERS_TEXT_UPPER:
          change_text (layer, desc, text_upper, NULL);
          break;

        case LAYERS_TEXT_LOWER:
          change_text (layer, desc, text_lower, NULL);
          break;

        case LAYERS_TEXT_TITLE:
          change_text (layer, desc, text_title, NULL);
          break;

        case LAYERS_TEXT_LARGER:
          size = size + MAX (1.0, RINT (size * 0.05));
          gimp_text_layer_set (layer, desc, "font-size", MIN (size, 8192.0), NULL);
          break;

        case LAYERS_TEXT_SMALLER:
          size = size - MAX (1.0, RINT (size * 0.05));
          gimp_text_layer_set (layer, desc, "font-size", MAX (size, 1.0), NULL);
          break;

        case LAYERS_TEXT_LEFT:
          gimp_text_layer_set (layer, desc,
                               "justify", GIMP_TEXT_JUSTIFY_LEFT, NULL);
          break;

        case LAYERS_TEXT_CENTER:
          gimp_text_layer_set (layer, desc,
                               "justify", GIMP_TEXT_JUSTIFY_CENTER, NULL);
          break;

        case LAYERS_TEXT_RIGHT:
          gimp_text_layer_set (layer, desc,
                               "justify", GIMP_TEXT_JUSTIFY_RIGHT, NULL);
          break;

        case LAYERS_TEXT_FILL:
          gimp_text_layer_set (layer, desc,
                               "justify", GIMP_TEXT_JUSTIFY_FILL, NULL);
          break;
        }
    }

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);
}


/*  find and replace  */

typedef struct
{
  GWeakRef   image;
  GtkWidget *find;
  GtkWidget *replace;
  GtkWidget *match_case;
  GtkWidget *result;
} Replace;

typedef struct
{
  GRegex      *regex;
  const gchar *with;
  gint         count;
} ReplaceData;

static gchar *
text_replace (const gchar *text,
              gpointer     data)
{
  ReplaceData *replace = data;
  GMatchInfo  *info;
  gchar       *result;

  if (g_regex_match (replace->regex, text, 0, &info))
    do
      replace->count++;
    while (g_match_info_next (info, NULL));

  g_match_info_free (info);

  result = g_regex_replace_literal (replace->regex, text, -1, 0,
                                    replace->with, 0, NULL);

  return result ? result : g_strdup (text);
}

static void
replace_changed (Replace *replace)
{
  GtkWidget *dialog = gtk_widget_get_toplevel (replace->find);

  gtk_dialog_set_response_sensitive (GTK_DIALOG (dialog), GTK_RESPONSE_OK,
                                     *gtk_entry_get_text (GTK_ENTRY (replace->find)) != '\0');
  gtk_label_set_text (GTK_LABEL (replace->result), "");
}

static void
replace_response (GtkWidget *dialog,
                  gint       response,
                  Replace   *replace)
{
  GimpImage   *image;
  GList       *layers;
  GList       *iter;
  gchar       *find;
  gchar       *text;
  gint         flags = 0;
  ReplaceData  data = { 0, };

  if (response != GTK_RESPONSE_OK)
    {
      gtk_widget_destroy (dialog);
      return;
    }

  image = g_weak_ref_get (&replace->image);
  if (! image)
    {
      gtk_widget_destroy (dialog);
      return;
    }

  if (! gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (replace->match_case)))
    flags |= G_REGEX_CASELESS;

  find       = g_regex_escape_string (gtk_entry_get_text (GTK_ENTRY (replace->find)), -1);
  data.regex = g_regex_new (find, flags, 0, NULL);
  data.with  = gtk_entry_get_text (GTK_ENTRY (replace->replace));
  g_free (find);

  if (data.regex)
    {
      gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_TEXT,
                                   C_("undo-type", "Replace Text"));

      layers = gimp_image_get_layer_list (image);

      for (iter = layers; iter; iter = iter->next)
        if (gimp_item_is_text_layer (iter->data) &&
            ! gimp_item_is_content_locked (iter->data, NULL))
          change_text (iter->data, C_("undo-type", "Replace Text"),
                       text_replace, &data);

      g_list_free (layers);
      g_regex_unref (data.regex);

      gimp_image_undo_group_end (image);
      gimp_image_flush (image);
    }

  if (data.count)
    text = g_strdup_printf (ngettext ("Replaced once",
                                      "Replaced %d times",
                                      data.count), data.count);
  else
    text = g_strdup (_("Not found in any text of this picture"));

  gtk_label_set_text (GTK_LABEL (replace->result), text);
  g_free (text);

  g_object_unref (image);
}

static void
replace_free (Replace *replace)
{
  g_weak_ref_clear (&replace->image);
  g_free (replace);
}

void
layers_text_replace_cmd_callback (GimpAction *action,
                                  GVariant   *value,
                                  gpointer    data)
{
  GimpImage *image;
  GtkWidget *widget;
  GtkWidget *dialog;
  GtkWidget *grid;
  Replace   *replace;
  return_if_no_image (image, data);
  return_if_no_widget (widget, data);

  replace = g_new0 (Replace, 1);
  g_weak_ref_init (&replace->image, image);

  dialog = gimp_dialog_new (_("Find and Replace Text"), "gimp-text-replace",
                            gtk_widget_get_toplevel (widget),
                            GTK_DIALOG_DESTROY_WITH_PARENT,
                            gimp_standard_help_func, GIMP_HELP_TOOL_TEXT,
                            _("_Close"),       GTK_RESPONSE_CLOSE,
                            _("_Replace All"), GTK_RESPONSE_OK,
                            NULL);
  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
  gtk_window_set_resizable (GTK_WINDOW (dialog), FALSE);
  g_object_set_data_full (G_OBJECT (dialog), "gimp-replace", replace,
                          (GDestroyNotify) replace_free);

  grid = gtk_grid_new ();
  gtk_container_set_border_width (GTK_CONTAINER (grid), 12);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 6);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 8);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))),
                      grid, TRUE, TRUE, 0);

  replace->find       = gtk_entry_new ();
  replace->replace    = gtk_entry_new ();
  replace->match_case = gtk_check_button_new_with_mnemonic (_("_Match case"));
  replace->result     = gtk_label_new ("");

  gtk_entry_set_width_chars (GTK_ENTRY (replace->find), 32);
  gtk_entry_set_activates_default (GTK_ENTRY (replace->find), TRUE);
  gtk_entry_set_activates_default (GTK_ENTRY (replace->replace), TRUE);
  gtk_label_set_xalign (GTK_LABEL (replace->result), 0.0);

  gimp_grid_attach_aligned (GTK_GRID (grid), 0, 0, _("_Find:"),
                            0.0, 0.5, replace->find, 1);
  gimp_grid_attach_aligned (GTK_GRID (grid), 0, 1, _("Replace _with:"),
                            0.0, 0.5, replace->replace, 1);
  gtk_grid_attach (GTK_GRID (grid), replace->match_case, 1, 2, 1, 1);
  gtk_grid_attach (GTK_GRID (grid), replace->result, 1, 3, 1, 1);
  gtk_widget_show_all (grid);

  g_signal_connect_swapped (replace->find, "changed",
                            G_CALLBACK (replace_changed), replace);
  g_signal_connect (dialog, "response",
                    G_CALLBACK (replace_response), replace);

  replace_changed (replace);
  gtk_window_present (GTK_WINDOW (dialog));
}


/*  styles  */

typedef struct
{
  gchar                  *name;
  gchar                  *icon_name;
  GeglNode               *node;
  gdouble                 opacity;
  GimpLayerMode           mode;
  GimpLayerColorSpace     blend_space;
  GimpLayerColorSpace     composite_space;
  GimpLayerCompositeMode  composite_mode;
  GimpFilterRegion        region;
  gboolean                clip;
  gboolean                add_alpha;
  gboolean                active;
} Style;

#define TITLE_STYLE "gimp:title-style"

/*  the last one is the lowest  */
static GList *copied_styles = NULL;

static gboolean
is_style (gpointer filter)
{
  static const gchar *operations[] =
  {
    "gegl:styles", TITLE_STYLE, "gegl:dropshadow", "gegl:long-shadow"
  };
  const gchar *operation;
  GeglNode    *node;
  gint         i;

  if (! GIMP_IS_DRAWABLE_FILTER (filter) ||
      gimp_drawable_filter_get_temporary (filter))
    return FALSE;

  node      = gimp_drawable_filter_get_operation (filter);
  operation = node ? gegl_node_get_operation (node) : NULL;

  for (i = 0; operation && i < G_N_ELEMENTS (operations); i++)
    if (! strcmp (operation, operations[i]))
      return TRUE;

  return FALSE;
}

static GeglNode *
copy_node (GeglNode *source)
{
  const gchar  *operation = gegl_node_get_operation (source);
  GeglNode     *node      = gegl_node_new ();
  GParamSpec  **pspecs;
  guint         n_pspecs;
  guint         i;

  gegl_node_set (node, "operation", operation, NULL);

  pspecs = gegl_operation_list_properties (operation, &n_pspecs);

  for (i = 0; i < n_pspecs; i++)
    {
      GValue value = G_VALUE_INIT;

      g_value_init (&value, pspecs[i]->value_type);
      gegl_node_get_property (source, pspecs[i]->name, &value);

      /*  not the same color object for both  */
      if (G_VALUE_HOLDS (&value, GEGL_TYPE_COLOR) && g_value_get_object (&value))
        g_value_take_object (&value,
                             gegl_color_duplicate (g_value_get_object (&value)));

      gegl_node_set_property (node, pspecs[i]->name, &value);
      g_value_unset (&value);
    }

  g_free (pspecs);

  return node;
}

static void
style_free (Style *style)
{
  g_free (style->name);
  g_free (style->icon_name);
  g_object_unref (style->node);
  g_free (style);
}

static void
remove_styles (GimpImage *image,
               GimpLayer *layer)
{
  GimpContainer *filters = gimp_drawable_get_filters (GIMP_DRAWABLE (layer));
  GList         *list    = g_list_copy (GIMP_LIST (filters)->queue->head);
  GList         *iter;

  for (iter = list; iter; iter = iter->next)
    if (is_style (iter->data))
      {
        gimp_image_undo_push_filter_remove (image,
                                            C_("undo-type", "Clear Layer Style"),
                                            GIMP_DRAWABLE (layer), iter->data);
        gimp_drawable_filter_abort (iter->data);
      }

  g_list_free (list);
}

static void
add_style (GimpImage *image,
           GimpLayer *layer,
           Style     *style)
{
  GimpDrawableFilter     *filter;
  GimpDrawableFilterMask *mask;
  GeglNode               *node = copy_node (style->node);

  /*  it is as large as the letters  */
  if (! strcmp (gegl_node_get_operation (node), TITLE_STYLE))
    {
      GimpText *text = gimp_text_layer_get_text (GIMP_TEXT_LAYER (layer));
      gdouble   xres, yres;

      gimp_image_get_resolution (image, &xres, &yres);
      gegl_node_set (node,
                     "size", CLAMP (gimp_units_to_pixels (text->font_size,
                                                          text->unit, yres),
                                    1.0, 8192.0),
                     NULL);
    }

  filter = gimp_drawable_filter_new (GIMP_DRAWABLE (layer), style->name, node,
                                     style->icon_name);
  g_object_unref (node);

  /*  what is selected does not matter for a style  */
  mask = gimp_drawable_filter_mask_new (image,
                                        gimp_image_get_width  (image),
                                        gimp_image_get_height (image));
  gimp_channel_clear (GIMP_CHANNEL (mask), NULL, FALSE);
  g_object_ref_sink (mask);
  g_object_set (filter, "mask", mask, NULL);
  g_object_unref (mask);

  gimp_image_undo_push_filter_add (image, C_("undo-type", "Paste Layer Style"),
                                   GIMP_DRAWABLE (layer), filter);

  gimp_drawable_filter_set_region    (filter, style->region);
  gimp_drawable_filter_set_clip      (filter, style->clip);
  gimp_drawable_filter_set_add_alpha (filter, style->add_alpha);
  gimp_drawable_filter_set_opacity   (filter, style->opacity);
  gimp_drawable_filter_set_mode      (filter, style->mode,
                                      style->blend_space,
                                      style->composite_space,
                                      style->composite_mode);
  gimp_filter_set_active (GIMP_FILTER (filter), style->active);

  gimp_drawable_filter_apply (filter, NULL);
  gimp_drawable_filter_commit (filter, TRUE, NULL, FALSE);
  gimp_drawable_filter_layer_mask_freeze (filter);

  g_object_unref (filter);
}

/*  Again after it was moved: what is behind it now counts  */
void
layers_match_light_cmd_callback (GimpAction *action,
                                 GVariant   *value,
                                 gpointer    data)
{
  GimpImage *image;
  GList     *layers;
  GList     *list;
  gboolean   matched = FALSE;
  return_if_no_layers (image, layers, data);

  layers = g_list_copy (layers);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                               C_("undo-type", "Match Light"));

  for (list = layers; list; list = g_list_next (list))
    if (gimp_layer_match_light (list->data, -1.0))
      matched = TRUE;

  gimp_image_undo_group_end (image);
  g_list_free (layers);

  if (matched)
    gimp_image_flush (image);
  else
    gimp_message_literal (image->gimp, G_OBJECT (action_data_get_widget (data)),
                          GIMP_MESSAGE_INFO,
                          _("There is nothing behind it yet. Put it on a page or "
                            "on another photo first."));
}

gboolean
layers_has_style (GimpLayer *layer)
{
  GimpContainer *filters = gimp_drawable_get_filters (GIMP_DRAWABLE (layer));
  GList         *list;

  for (list = GIMP_LIST (filters)->queue->head; list; list = list->next)
    if (is_style (list->data))
      return TRUE;

  return FALSE;
}

gboolean
layers_style_is_copied (void)
{
  return copied_styles != NULL;
}

void
layers_style_copy_cmd_callback (GimpAction *action,
                                GVariant   *value,
                                gpointer    data)
{
  GimpImage *image;
  GList     *layers;
  GList     *list;
  return_if_no_layers (image, layers, data);

  if (! layers_has_style (layers->data))
    return;

  g_list_free_full (copied_styles, (GDestroyNotify) style_free);
  copied_styles = NULL;

  for (list = GIMP_LIST (gimp_drawable_get_filters (layers->data))->queue->tail;
       list;
       list = list->prev)
    if (is_style (list->data))
      {
        GimpDrawableFilter *filter = list->data;
        Style              *style  = g_new0 (Style, 1);

        g_object_get (filter,
                      "name",      &style->name,
                      "icon-name", &style->icon_name,
                      NULL);
        style->node            = copy_node (gimp_drawable_filter_get_operation (filter));
        style->opacity         = gimp_drawable_filter_get_opacity (filter);
        style->mode            = gimp_drawable_filter_get_paint_mode (filter);
        style->blend_space     = gimp_drawable_filter_get_blend_space (filter);
        style->composite_space = gimp_drawable_filter_get_composite_space (filter);
        style->composite_mode  = gimp_drawable_filter_get_composite_mode (filter);
        style->region          = gimp_drawable_filter_get_region (filter);
        style->clip            = gimp_drawable_filter_get_clip (filter);
        style->add_alpha       = gimp_drawable_filter_get_add_alpha (filter);
        style->active          = gimp_filter_get_active (GIMP_FILTER (filter));

        copied_styles = g_list_append (copied_styles, style);
      }

  gimp_image_flush (image);
}

void
layers_style_paste_cmd_callback (GimpAction *action,
                                 GVariant   *value,
                                 gpointer    data)
{
  GimpImage *image;
  GList     *layers;
  GList     *iter;
  GList     *list;
  return_if_no_layers (image, layers, data);

  if (! copied_styles)
    return;

  layers = g_list_copy (layers);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_DRAWABLE_MOD,
                               C_("undo-type", "Paste Layer Style"));

  for (iter = layers; iter; iter = iter->next)
    {
      GimpLayer *layer = iter->data;

      if (gimp_item_is_content_locked (GIMP_ITEM (layer), NULL))
        continue;

      remove_styles (image, layer);

      /*  a shadow around a photo needs an outside  */
      if (! gimp_viewable_get_children (GIMP_VIEWABLE (layer)) &&
          ! gimp_drawable_has_alpha (GIMP_DRAWABLE (layer)))
        gimp_layer_add_alpha (layer);

      for (list = copied_styles; list; list = list->next)
        {
          Style *style = list->data;

          if (! strcmp (gegl_node_get_operation (style->node), TITLE_STYLE) &&
              ! gimp_item_is_text_layer (GIMP_ITEM (layer)))
            continue;

          add_style (image, layer, style);
        }
    }

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);

  g_list_free (layers);
}

void
layers_style_clear_cmd_callback (GimpAction *action,
                                 GVariant   *value,
                                 gpointer    data)
{
  GimpImage *image;
  GList     *layers;
  GList     *iter;
  return_if_no_layers (image, layers, data);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_DRAWABLE_MOD,
                               C_("undo-type", "Clear Layer Style"));

  for (iter = layers; iter; iter = iter->next)
    remove_styles (image, iter->data);

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);
}
