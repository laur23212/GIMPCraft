/* GIMP - The GNU Image Manipulation Program
 * Copyright (C) 1995 Spencer Kimball and Peter Mattis
 *
 * gimpstudiopictures.c -- Search free photos in the Pictures page
 *
 * exports: gimp_studio_pictures_new()
 * used_by: app/display/gimpstudiopages.c
 * related: plug-ins/python/local-ai/picture_search.py -- asks the websites
 * rules:   see gimpstudiopictures.h
 * agent:   claude-opus-5-6 | anthropic | 2026-12-31 | search in the page | created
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

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <json-glib/json-glib.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"

#include "widgets/gimpdesigns.h"

#include "gimpeasywidgets.h"
#include "gimpstudiopages.h"
#include "gimpstudiopictures.h"

#include "gimp-intl.h"


#define THUMB_WIDTH  138
#define THUMB_HEIGHT 96
#define COUNT        24
#define MOST         96


typedef struct
{
  const gchar *kind;      /*  as in photo_sources.py  */
  const gchar *label;
  const gchar *topics[8]; /*  what is searched is the same word in English  */
} Kind;

static const Kind kinds[] =
{
  { "photo", N_("Photos"),
    { N_("Flowers"), N_("Mountains"), N_("Sea"), N_("Coffee"), N_("Cat"),
      N_("City"), N_("Food"), NULL } },
  { "art", N_("Museum art"),
    { N_("Flowers"), N_("Angel"), N_("Landscape"), N_("Portrait"), N_("Sea"),
      N_("Music"), NULL } },
  { "texture", N_("Textures"),
    { N_("Wood"), N_("Stone"), N_("Marble"), N_("Fabric"), N_("Metal"),
      N_("Leaves"), NULL } },
  { "icon", N_("Icons"),
    { N_("Heart"), N_("Star"), N_("Phone"), N_("Calendar"), N_("Music"),
      N_("Gift"), NULL } }
};

typedef struct
{
  GimpContext        *context;
  GimpStudioCutFunc   cut;

  GSubprocess        *process;     /*  from the first search on       */
  GDataInputStream   *input;
  GCancellable       *cancellable;

  gint                kind;
  gchar              *words;
  gchar              *language;    /*  of the words                   */
  gint                count;
  gint                last_id;
  gint                search_id;   /*  older answers do not count     */
  gint                n_new;       /*  pictures of this answer        */
  GHashTable         *known;       /*  the ids that are shown         */
  GHashTable         *waiting;     /*  id of a download → its button  */

  GtkWidget          *box;
  GtkWidget          *entry;
  GtkWidget          *kinds_box;
  GtkWidget          *topics;
  GtkWidget          *spinner;
  GtkWidget          *status;
  GtkWidget          *cards;
  GtkWidget          *more;
  GtkWidget          *clear;
  GtkWidget          *note;
  GtkWidget          *others;
} Pictures;


static void   pictures_read   (Pictures *pictures);
static void   pictures_search (Pictures *pictures,
                               gboolean  further);


/*  private functions  */

static gchar *
pictures_get_script (void)
{
  gchar *path = g_build_filename (gimp_plug_in_directory (), "plug-ins",
                                  "local-ai", "picture_search.py", NULL);

  if (! g_file_test (path, G_FILE_TEST_IS_REGULAR))
    g_clear_pointer (&path, g_free);

  return path;
}

static void
pictures_say (Pictures    *pictures,
              const gchar *text,
              gboolean     busy)
{
  gtk_label_set_text (GTK_LABEL (pictures->status), text ? text : "");
  gtk_widget_set_visible (pictures->status, text != NULL);
  gtk_widget_set_visible (pictures->spinner, busy);

  if (busy)
    gtk_spinner_start (GTK_SPINNER (pictures->spinner));
  else
    gtk_spinner_stop (GTK_SPINNER (pictures->spinner));
}

static void
pictures_stop (Pictures *pictures)
{
  if (pictures->cancellable)
    g_cancellable_cancel (pictures->cancellable);

  /*  it ends when nobody talks to it any more  */
  if (pictures->process)
    g_output_stream_close (g_subprocess_get_stdin_pipe (pictures->process),
                           NULL, NULL);

  g_clear_object (&pictures->cancellable);
  g_clear_object (&pictures->input);
  g_clear_object (&pictures->process);
}

static gboolean
pictures_start (Pictures *pictures)
{
  gchar  *script;
  gchar  *folder;
  GError *error = NULL;

  if (pictures->process)
    return TRUE;

  script = pictures_get_script ();
  folder = g_build_filename (gimp_directory (), "local-ai", "create", NULL);

  if (script)
    pictures->process = g_subprocess_new (G_SUBPROCESS_FLAGS_STDIN_PIPE |
                                          G_SUBPROCESS_FLAGS_STDOUT_PIPE,
                                          &error,
                                          "python3", script, folder, NULL);

  g_free (script);
  g_free (folder);

  if (! pictures->process)
    {
      if (error)
        g_printerr ("The search for pictures does not start: %s\n",
                    error->message);
      g_clear_error (&error);

      return FALSE;
    }

  pictures->cancellable = g_cancellable_new ();
  pictures->input = g_data_input_stream_new (g_subprocess_get_stdout_pipe (pictures->process));
  pictures_read (pictures);

  return TRUE;
}

/*  @builder is an object without its end  */
static gint
pictures_ask (Pictures    *pictures,
              JsonBuilder *builder)
{
  JsonGenerator *generator;
  JsonNode      *root;
  gchar         *line;
  gchar         *text;
  gboolean       ok = FALSE;

  json_builder_set_member_name (builder, "id");
  json_builder_add_int_value (builder, ++pictures->last_id);
  json_builder_end_object (builder);

  root      = json_builder_get_root (builder);
  generator = json_generator_new ();
  json_generator_set_root (generator, root);
  line = json_generator_to_data (generator, NULL);
  text = g_strconcat (line, "\n", NULL);

  /*  a line is much shorter than what the pipe holds  */
  if (pictures_start (pictures))
    ok = g_output_stream_write_all (g_subprocess_get_stdin_pipe (pictures->process),
                                    text, strlen (text), NULL, NULL, NULL);

  g_free (text);
  g_free (line);
  json_node_unref (root);
  g_object_unref (generator);

  return ok ? pictures->last_id : 0;
}

static void
pictures_card_busy (GtkWidget *button,
                    gboolean   busy)
{
  GtkWidget *spinner = g_object_get_data (G_OBJECT (button), "spinner");

  gtk_widget_set_visible (spinner, busy);
  if (busy)
    gtk_spinner_start (GTK_SPINNER (spinner));
  else
    gtk_spinner_stop (GTK_SPINNER (spinner));
}

static void
pictures_use (Pictures  *pictures,
              GtkWidget *button)
{
  gboolean cut = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "cut"));

  g_object_set_data (G_OBJECT (button), "use", NULL);

  gimp_studio_add_picture (pictures->context,
                           g_object_get_data (G_OBJECT (button), "file"));
  gimp_studio_move_to_drop (button, pictures->context);

  if (cut && pictures->cut)
    pictures->cut (pictures->box);
}

/*  Gets the large picture, once  */
static void
pictures_fetch (Pictures  *pictures,
                GtkWidget *button)
{
  JsonNode    *picture = g_object_get_data (G_OBJECT (button), "picture");
  JsonBuilder *builder;
  gint         id;

  if (g_object_get_data (G_OBJECT (button), "file") ||
      g_object_get_data (G_OBJECT (button), "asked"))
    return;

  builder = json_builder_new ();
  json_builder_begin_object (builder);
  json_builder_set_member_name (builder, "do");
  json_builder_add_string_value (builder, "get");
  json_builder_set_member_name (builder, "picture");
  json_builder_add_value (builder, json_node_copy (picture));
  id = pictures_ask (pictures, builder);
  g_object_unref (builder);

  if (id)
    {
      g_object_set_data (G_OBJECT (button), "asked", GINT_TO_POINTER (1));
      g_hash_table_insert (pictures->waiting, GINT_TO_POINTER (id),
                           g_object_ref (button));
      pictures_card_busy (button, TRUE);
    }
}

static void
pictures_card_clicked (GtkWidget *button,
                       Pictures  *pictures)
{
  if (g_object_get_data (G_OBJECT (button), "file"))
    {
      pictures_use (pictures, button);
    }
  else
    {
      g_object_set_data (G_OBJECT (button), "use", GINT_TO_POINTER (1));
      pictures_fetch (pictures, button);
    }
}

/*  so that it is mostly there at the drop  */
static void
pictures_card_dragged (GtkWidget      *button,
                       GdkDragContext *drag,
                       Pictures       *pictures)
{
  pictures_fetch (pictures, button);
}

static void
pictures_plain_clicked (GtkWidget *button,
                        Pictures  *pictures)
{
  g_object_set_data (G_OBJECT (button), "cut", NULL);
  pictures_card_clicked (button, pictures);
}

static void
pictures_cut_clicked (GtkWidget *scissors,
                      Pictures  *pictures)
{
  GtkWidget *button = g_object_get_data (G_OBJECT (scissors), "card");

  g_object_set_data (G_OBJECT (button), "cut", GINT_TO_POINTER (1));
  pictures_card_clicked (button, pictures);
}

/*  All cards are the same size, the middle of the picture is seen  */
static GdkPixbuf *
pictures_load_thumb (const gchar *path,
                     gint         scale,
                     gboolean     whole)
{
  GdkPixbuf *pixbuf;
  GdkPixbuf *part;
  gint       width  = THUMB_WIDTH  * scale;
  gint       height = THUMB_HEIGHT * scale;
  gint       w, h;
  gdouble    factor;

  if (whole)
    return gdk_pixbuf_new_from_file_at_size (path, width - 24 * scale,
                                             height - 24 * scale, NULL);

  if (! gdk_pixbuf_get_file_info (path, &w, &h) || w < 1 || h < 1)
    return NULL;

  factor = MAX ((gdouble) width / w, (gdouble) height / h);
  pixbuf = gdk_pixbuf_new_from_file_at_scale (path,
                                              MAX (width,  (gint) (w * factor + 0.5)),
                                              MAX (height, (gint) (h * factor + 0.5)),
                                              FALSE, NULL);
  if (! pixbuf)
    return NULL;

  part = gdk_pixbuf_new_subpixbuf (pixbuf,
                                   (gdk_pixbuf_get_width  (pixbuf) - width)  / 2,
                                   (gdk_pixbuf_get_height (pixbuf) - height) / 2,
                                   width, height);
  g_object_unref (pixbuf);

  return part;
}

static void
pictures_add_card (Pictures *pictures,
                   JsonNode *node)
{
  JsonObject      *picture = json_node_get_object (node);
  const gchar     *id      = json_object_get_string_member_with_default (picture, "id", "");
  const gchar     *small   = json_object_get_string_member_with_default (picture, "small", "");
  gint             scale   = gtk_widget_get_scale_factor (pictures->box);
  gboolean         icon    = ! strcmp (kinds[pictures->kind].kind, "icon");
  GdkPixbuf       *pixbuf;
  cairo_surface_t *surface;
  GtkWidget       *card;
  GtkWidget       *button;
  GtkWidget       *image;
  GtkWidget       *spinner;
  gchar           *text;
  gint             n = g_hash_table_size (pictures->known);

  if (g_hash_table_contains (pictures->known, id))
    return;

  pixbuf = pictures_load_thumb (small, scale, icon);
  if (! pixbuf)
    return;

  g_hash_table_add (pictures->known, g_strdup (id));
  pictures->n_new++;

  surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);
  image   = gtk_image_new_from_surface (surface);
  cairo_surface_destroy (surface);
  g_object_unref (pixbuf);
  gtk_widget_set_size_request (image, THUMB_WIDTH, THUMB_HEIGHT);

  button = gtk_button_new ();
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button), "thumb");
  gtk_container_add (GTK_CONTAINER (button), image);

  text = g_strdup_printf ("%s\n%s",
                          json_object_get_string_member_with_default (picture, "title", ""),
                          json_object_get_string_member_with_default (picture, "credit", ""));
  gtk_widget_set_tooltip_text (button, text);
  atk_object_set_name (gtk_widget_get_accessible (button), text);
  g_free (text);

  g_object_set_data_full (G_OBJECT (button), "picture", json_node_copy (node),
                          (GDestroyNotify) json_node_unref);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (pictures_plain_clicked), pictures);
  gimp_studio_make_draggable (button, pictures->context);
  g_signal_connect (button, "drag-begin",
                    G_CALLBACK (pictures_card_dragged), pictures);

  card = gtk_overlay_new ();
  gtk_container_add (GTK_CONTAINER (card), button);

  spinner = gtk_spinner_new ();
  gtk_widget_set_size_request (spinner, 28, 28);
  gtk_widget_set_halign (spinner, GTK_ALIGN_CENTER);
  gtk_widget_set_valign (spinner, GTK_ALIGN_CENTER);
  gtk_widget_set_no_show_all (spinner, TRUE);
  gtk_overlay_add_overlay (GTK_OVERLAY (card), spinner);
  gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (card), spinner, TRUE);
  g_object_set_data (G_OBJECT (button), "spinner", spinner);

  /*  icons and textures have no background to take away  */
  if (pictures->cut && ! icon && strcmp (kinds[pictures->kind].kind, "texture"))
    {
      GtkWidget *scissors = gtk_button_new_from_icon_name (GIMP_ICON_EDIT_CUT,
                                                           GTK_ICON_SIZE_MENU);

      gtk_widget_set_focus_on_click (scissors, FALSE);
      gtk_widget_set_halign (scissors, GTK_ALIGN_END);
      gtk_widget_set_valign (scissors, GTK_ALIGN_END);
      gtk_widget_set_margin_end (scissors, 8);
      gtk_widget_set_margin_bottom (scissors, 8);
      gtk_style_context_add_class (gtk_widget_get_style_context (scissors),
                                   "studio-on-thumb");
      gtk_widget_set_tooltip_text (scissors,
                                   _("Add it without its background"));
      atk_object_set_name (gtk_widget_get_accessible (scissors),
                           _("Add it without its background"));
      g_object_set_data (G_OBJECT (scissors), "card", button);
      g_signal_connect (scissors, "clicked",
                        G_CALLBACK (pictures_cut_clicked), pictures);
      gtk_overlay_add_overlay (GTK_OVERLAY (card), scissors);
    }

  gtk_widget_show_all (card);
  gtk_grid_attach (GTK_GRID (pictures->cards), card, n % 2, n / 2, 1, 1);
}

static void
pictures_done (Pictures *pictures,
               gboolean  failed)
{
  gint n = g_hash_table_size (pictures->known);

  if (n > 0)
    {
      pictures_say (pictures, NULL, FALSE);
      gtk_widget_show (pictures->note);
    }
  else if (failed)
    {
      pictures_say (pictures,
                    _("The picture websites do not answer. Check the internet "
                      "connection, or try again in a few minutes."), FALSE);
    }
  else
    {
      pictures_say (pictures,
                    _("Nothing was found. Try one simple word, like “flower”."),
                    FALSE);
    }

  gtk_widget_set_visible (pictures->more,
                          pictures->n_new >= COUNT / 3 &&
                          pictures->count < MOST);
}

static void
pictures_got_file (Pictures   *pictures,
                   gint        id,
                   JsonObject *answer)
{
  GtkWidget   *button = g_hash_table_lookup (pictures->waiting, GINT_TO_POINTER (id));
  const gchar *path   = json_object_get_string_member_with_default (answer, "file", NULL);

  if (! button)
    return;

  g_object_ref (button);
  g_hash_table_remove (pictures->waiting, GINT_TO_POINTER (id));

  /*  there was another search in the meantime, but it was clicked  */
  if (gtk_widget_get_parent (button))
    pictures_card_busy (button, FALSE);

  g_object_set_data (G_OBJECT (button), "asked", NULL);

  if (path)
    {
      g_object_set_data_full (G_OBJECT (button), "file", g_file_new_for_path (path),
                              g_object_unref);
      if (g_object_get_data (G_OBJECT (button), "use"))
        pictures_use (pictures, button);
    }
  else
    {
      pictures_say (pictures,
                    _("This picture could not be downloaded. Try again, or choose "
                      "another one."), FALSE);
    }

  g_object_unref (button);
}

static void
pictures_got_line (GObject      *source,
                   GAsyncResult *result,
                   gpointer      data)
{
  Pictures   *pictures = data;
  JsonParser *parser;
  GError     *error = NULL;
  gchar      *line;

  line = g_data_input_stream_read_line_finish_utf8 (G_DATA_INPUT_STREAM (source),
                                                    result, NULL, &error);

  /*  the page is gone  */
  if (g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
    {
      g_error_free (error);
      return;
    }

  g_clear_error (&error);

  if (! line)
    {
      GHashTableIter iter;
      gpointer       button;

      /*  it has ended, the next search starts it again  */
      pictures_stop (pictures);
      g_hash_table_iter_init (&iter, pictures->waiting);
      while (g_hash_table_iter_next (&iter, NULL, &button))
        {
          g_object_set_data (G_OBJECT (button), "asked", NULL);
          g_object_set_data (G_OBJECT (button), "use", NULL);
          if (gtk_widget_get_parent (button))
            pictures_card_busy (button, FALSE);
        }
      g_hash_table_remove_all (pictures->waiting);
      pictures_done (pictures, TRUE);
      return;
    }

  parser = json_parser_new ();

  if (json_parser_load_from_data (parser, line, -1, NULL) &&
      JSON_NODE_HOLDS_OBJECT (json_parser_get_root (parser)))
    {
      JsonObject *answer = json_node_get_object (json_parser_get_root (parser));
      gint        id     = json_object_get_int_member_with_default (answer, "id", 0);

      if (g_hash_table_contains (pictures->waiting, GINT_TO_POINTER (id)))
        {
          pictures_got_file (pictures, id, answer);
        }
      else if (id == pictures->search_id)
        {
          if (json_object_has_member (answer, "picture"))
            pictures_add_card (pictures,
                               json_object_get_member (answer, "picture"));
          else
            pictures_done (pictures, json_object_has_member (answer, "error"));
        }
    }

  g_object_unref (parser);
  g_free (line);

  if (pictures->input)
    pictures_read (pictures);
}

static void
pictures_read (Pictures *pictures)
{
  g_data_input_stream_read_line_async (pictures->input, G_PRIORITY_DEFAULT_IDLE,
                                       pictures->cancellable,
                                       pictures_got_line, pictures);
}

static void
pictures_show_topics (Pictures *pictures)
{
  gboolean searched = pictures->words != NULL;

  gtk_widget_set_visible (pictures->topics, ! searched);
  gtk_widget_set_visible (pictures->clear, searched);
  gtk_widget_set_visible (pictures->others, ! searched);
}

static void
pictures_empty (Pictures *pictures)
{
  pictures->search_id = 0;
  pictures->n_new     = 0;
  g_hash_table_remove_all (pictures->known);
  gtk_container_foreach (GTK_CONTAINER (pictures->cards),
                         (GtkCallback) gtk_widget_destroy, NULL);
  gtk_widget_hide (pictures->more);
  gtk_widget_hide (pictures->note);
  pictures_say (pictures, NULL, FALSE);
}

static void
pictures_search (Pictures *pictures,
                 gboolean  further)
{
  JsonBuilder    *builder;
  GHashTableIter  iter;
  gpointer        id;

  if (! further)
    {
      pictures_empty (pictures);
      pictures->count = COUNT;
    }

  pictures->n_new = 0;
  gtk_widget_hide (pictures->more);
  pictures_show_topics (pictures);
  pictures_say (pictures, _("Looking for pictures…"), TRUE);

  builder = json_builder_new ();
  json_builder_begin_object (builder);
  json_builder_set_member_name (builder, "do");
  json_builder_add_string_value (builder, "search");
  json_builder_set_member_name (builder, "words");
  json_builder_add_string_value (builder, pictures->words);
  json_builder_set_member_name (builder, "kind");
  json_builder_add_string_value (builder, kinds[pictures->kind].kind);
  json_builder_set_member_name (builder, "count");
  json_builder_add_int_value (builder, pictures->count);
  json_builder_set_member_name (builder, "language");
  json_builder_add_string_value (builder, pictures->language);
  json_builder_set_member_name (builder, "known");
  json_builder_begin_array (builder);
  g_hash_table_iter_init (&iter, pictures->known);
  while (g_hash_table_iter_next (&iter, &id, NULL))
    json_builder_add_string_value (builder, id);
  json_builder_end_array (builder);

  pictures->search_id = pictures_ask (pictures, builder);
  g_object_unref (builder);

  if (! pictures->search_id)
    pictures_say (pictures, _("The search could not be started."), FALSE);
}

static void
pictures_search_for (Pictures    *pictures,
                     const gchar *words,
                     const gchar *language)
{
  gchar *copy = g_strstrip (g_strdup (words));

  g_free (pictures->words);
  g_free (pictures->language);

  pictures->words    = *copy ? copy : NULL;
  pictures->language = g_strdup (language);

  if (pictures->words)
    {
      pictures_search (pictures, FALSE);
    }
  else
    {
      g_free (copy);
      pictures_empty (pictures);
      pictures_show_topics (pictures);
    }
}

static void
pictures_activate (GtkEntry *entry,
                   Pictures *pictures)
{
  const gchar *language = g_get_language_names ()[0];
  gchar       *code     = g_strndup (language, 2);

  /*  the topics are known in English  */
  pictures_search_for (pictures, gtk_entry_get_text (entry), code);
  g_free (code);
}

static void
pictures_changed (GtkEntry *entry,
                  Pictures *pictures)
{
  /*  the cross in the field  */
  if (pictures->words && ! *gtk_entry_get_text (entry))
    pictures_search_for (pictures, "", "");
}

static void
pictures_clear_clicked (GtkWidget *button,
                        Pictures  *pictures)
{
  gtk_entry_set_text (GTK_ENTRY (pictures->entry), "");
}

static void
pictures_more_clicked (GtkWidget *button,
                       Pictures  *pictures)
{
  pictures->count = MIN (MOST, pictures->count + COUNT);
  pictures_search (pictures, TRUE);
}

static void
pictures_topic_clicked (GtkWidget *button,
                        Pictures  *pictures)
{
  const gchar *topic = g_object_get_data (G_OBJECT (button), "topic");

  /*  the text is there before "changed" looks at it  */
  gtk_entry_set_text (GTK_ENTRY (pictures->entry), gettext (topic));
  pictures_search_for (pictures, topic, "");
}

static void
pictures_fill_topics (Pictures *pictures)
{
  gint i;

  gtk_container_foreach (GTK_CONTAINER (pictures->topics),
                         (GtkCallback) gtk_widget_destroy, NULL);

  for (i = 0; kinds[pictures->kind].topics[i]; i++)
    {
      const gchar *topic  = kinds[pictures->kind].topics[i];
      GtkWidget   *button = gtk_button_new_with_label (gettext (topic));

      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-chip");
      g_object_set_data (G_OBJECT (button), "topic", (gpointer) topic);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (pictures_topic_clicked), pictures);
      gtk_container_add (GTK_CONTAINER (pictures->topics), button);
      gtk_widget_show_all (gtk_widget_get_parent (button));
    }
}

static void
pictures_kind_toggled (GtkToggleButton *button,
                       Pictures        *pictures)
{
  if (! gtk_toggle_button_get_active (button))
    return;

  pictures->kind = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "kind"));

  pictures_fill_topics (pictures);

  if (pictures->words)
    pictures_search (pictures, FALSE);
}

static void
pictures_free (Pictures *pictures)
{
  pictures_stop (pictures);

  g_hash_table_unref (pictures->known);
  g_hash_table_unref (pictures->waiting);
  g_object_unref (pictures->context);
  g_free (pictures->words);
  g_free (pictures->language);
  g_free (pictures);
}

static GtkWidget *
pictures_flow_new (void)
{
  GtkWidget *flow = gtk_flow_box_new ();

  gtk_flow_box_set_selection_mode (GTK_FLOW_BOX (flow), GTK_SELECTION_NONE);
  gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (flow), 4);
  gtk_flow_box_set_column_spacing (GTK_FLOW_BOX (flow), 2);
  gtk_flow_box_set_row_spacing (GTK_FLOW_BOX (flow), 2);

  return flow;
}


/*  public functions  */

GtkWidget *
gimp_studio_pictures_new (GimpContext       *context,
                          GtkWidget         *others,
                          GimpStudioCutFunc  cut)
{
  Pictures  *pictures;
  GtkWidget *first = NULL;
  gchar     *script;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (GTK_IS_WIDGET (others), NULL);

  script = pictures_get_script ();
  if (! script)
    return NULL;
  g_free (script);

  pictures = g_new0 (Pictures, 1);
  pictures->context = g_object_ref (context);
  pictures->cut     = cut;
  pictures->others  = others;
  pictures->known   = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
  pictures->waiting = g_hash_table_new_full (NULL, NULL, NULL, g_object_unref);

  pictures->box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  g_object_set_data_full (G_OBJECT (pictures->box), "pictures", pictures,
                          (GDestroyNotify) pictures_free);

  pictures->entry = gtk_search_entry_new ();
  gtk_entry_set_placeholder_text (GTK_ENTRY (pictures->entry),
                                  _("Search free photos"));
  gtk_style_context_add_class (gtk_widget_get_style_context (pictures->entry),
                               "studio-search");
  g_signal_connect (pictures->entry, "activate",
                    G_CALLBACK (pictures_activate), pictures);
  g_signal_connect (pictures->entry, "changed",
                    G_CALLBACK (pictures_changed), pictures);
  g_signal_connect (pictures->entry, "stop-search",
                    G_CALLBACK (gtk_entry_set_text), (gpointer) "");
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->entry, FALSE, FALSE, 0);

  pictures->kinds_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->kinds_box,
                      FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (kinds); i++)
    {
      GtkWidget *button =
        gtk_radio_button_new_with_label_from_widget (GTK_RADIO_BUTTON (first),
                                                     gettext (kinds[i].label));

      if (! first)
        first = button;

      gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (button), FALSE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "studio-chip");
      g_object_set_data (G_OBJECT (button), "kind", GINT_TO_POINTER (i));
      g_signal_connect (button, "toggled",
                        G_CALLBACK (pictures_kind_toggled), pictures);
      gtk_box_pack_start (GTK_BOX (pictures->kinds_box), button, TRUE, TRUE, 0);
    }

  pictures->topics = pictures_flow_new ();
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->topics, FALSE, FALSE, 0);
  pictures_fill_topics (pictures);

  pictures->spinner = gtk_spinner_new ();
  gtk_widget_set_size_request (pictures->spinner, 24, 24);
  gtk_widget_set_no_show_all (pictures->spinner, TRUE);
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->spinner, FALSE, FALSE, 0);

  pictures->status = gimp_easy_label_new ("", "page-text");
  gtk_widget_set_no_show_all (pictures->status, TRUE);
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->status, FALSE, FALSE, 0);

  pictures->cards = gtk_grid_new ();
  gtk_grid_set_column_homogeneous (GTK_GRID (pictures->cards), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (pictures->cards), 4);
  gtk_grid_set_row_spacing (GTK_GRID (pictures->cards), 4);
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->cards, FALSE, FALSE, 0);

  pictures->more = gtk_button_new_with_label (_("Show more pictures"));
  gtk_widget_set_focus_on_click (pictures->more, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (pictures->more),
                               "studio-secondary");
  gtk_widget_set_no_show_all (pictures->more, TRUE);
  g_signal_connect (pictures->more, "clicked",
                    G_CALLBACK (pictures_more_clicked), pictures);
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->more, FALSE, FALSE, 0);

  pictures->note =
    gimp_easy_label_new (_("Free to use, also on what you print or sell. Only your "
                           "search words go to the internet."), "page-text");
  gtk_widget_set_no_show_all (pictures->note, TRUE);
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->note, FALSE, FALSE, 0);

  pictures->clear = gtk_button_new_with_label (_("Back to your pictures"));
  gtk_widget_set_focus_on_click (pictures->clear, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (pictures->clear),
                               "studio-secondary");
  gtk_widget_set_no_show_all (pictures->clear, TRUE);
  g_signal_connect (pictures->clear, "clicked",
                    G_CALLBACK (pictures_clear_clicked), pictures);
  gtk_box_pack_start (GTK_BOX (pictures->box), pictures->clear, FALSE, FALSE, 0);

  gtk_widget_show_all (pictures->box);

  return pictures->box;
}
