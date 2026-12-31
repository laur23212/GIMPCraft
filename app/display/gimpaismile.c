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

/* gimpaismile.c — The buttons for a smile with teeth, in Easy Mode.
 *
 * exports: gimp_ai_smile_new(), gimp_ai_smile_set_faces()
 * used_by: app/display/gimpeasyfaces.c
 * related: plug-ins/python/local-ai/ai_smile.py — draws it, on this computer
 * rules:   "who" and "how" are those of SMILES in fill_engine.py.
 *          The photo is kept: the result is a layer of its own, one undo step.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-29 | ai smile | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpchannel.h"
#include "core/gimpcontext.h"
#include "core/gimpfacefinder.h"
#include "core/gimpimage.h"
#include "core/gimpimage-faces.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimplayer.h"

#include "gimpairun.h"
#include "gimpaismile.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define SMILE_PROCEDURE "python-fu-ai-smile"
#define PULSE_INTERVAL  150   /*  milliseconds                       */
#define FACE_MARGIN     0.12  /*  of its size, the points end inside  */


typedef struct
{
  const gchar *who;
  const gchar *how;
  const gchar *title;
} Smile;

typedef struct
{
  GimpContext *context;
  GimpImage   *image;     /*  the one that is worked on, or NULL  */

  GtkWidget   *people;
  GtkWidget   *buttons;
  GtkWidget   *working;
  GtkWidget   *bar;
  GtkWidget   *stop;
  GtkWidget   *hint;

  const Smile *smile;
  gchar       *areas;
  GimpAiRun   *run;
  gdouble      value;
  guint        pulse_id;
} SmileBox;


static const Smile people[] =
{
  { "person", "small", N_("Gentle smile") },
  { "person", "big",   N_("Big smile")    }
};

static const Smile animals[] =
{
  { "animal", "small", N_("Smug grin")    },
  { "animal", "big",   N_("Big grin")     }
};


/*  "x,y,width,height;..." of the chosen faces, in pixels of the image  */
static gchar *
smile_box_get_faces (GimpImage *image)
{
  GimpLayer *photo  = gimp_image_get_photo (image);
  GString   *text   = g_string_new (NULL);
  gint       chosen = gimp_easy_get_face (image);
  gint       n      = gimp_image_get_n_faces (image);
  gint       offset[2] = { 0, 0 };
  gint       i, p, c;

  if (photo)
    gimp_item_get_offset (GIMP_ITEM (photo), &offset[0], &offset[1]);

  for (i = 0; i < n; i++)
    {
      const GimpFace *face   = gimp_image_get_face (image, i);
      gdouble         min[2] = {  G_MAXDOUBLE,  G_MAXDOUBLE };
      gdouble         max[2] = { -G_MAXDOUBLE, -G_MAXDOUBLE };
      gdouble         area[4];

      if (! face || (chosen != GIMP_ALL_FACES && chosen != i))
        continue;

      for (p = 0; p < GIMP_FACE_N_POINTS; p++)
        for (c = 0; c < 2; c++)
          {
            min[c] = MIN (min[c], face->points[p][c]);
            max[c] = MAX (max[c], face->points[p][c]);
          }

      for (c = 0; c < 2; c++)
        {
          gdouble margin = FACE_MARGIN * (max[c] - min[c]);

          area[c]     = min[c] - margin + offset[c];
          area[c + 2] = max[c] - min[c] + 2 * margin;
        }

      /*  never with a decimal comma  */
      for (c = 0; c < 4; c++)
        {
          gchar number[G_ASCII_DTOSTR_BUF_SIZE];

          g_string_append (text, g_ascii_formatd (number, sizeof (number),
                                                  "%.1f", area[c]));
          g_string_append_c (text, c < 3 ? ',' : ';');
        }
    }

  return g_string_free (text, FALSE);
}

static void
smile_box_set_hint (SmileBox    *box,
                    const gchar *hint)
{
  if (g_strcmp0 (hint, gtk_label_get_text (GTK_LABEL (box->hint))))
    gtk_label_set_text (GTK_LABEL (box->hint), hint);
}

static void
smile_box_update (SmileBox *box)
{
  gboolean working = (box->run != NULL);

  gtk_widget_set_sensitive (box->buttons, ! working);
  gtk_widget_set_visible (box->working, working);

  if (! working)
    smile_box_set_hint (box,
                        _("This changes the whole face and takes a few minutes. "
                          "It is drawn on this computer, as a new layer. For an "
                          "animal that is small in the photo, select its head "
                          "first."));
}

static void
smile_box_set_argument (const gchar *name,
                        GValue      *value,
                        gpointer     data)
{
  SmileBox *box = data;

  if (! strcmp (name, "image"))
    g_value_set_object (value, box->image);
  else if (! strcmp (name, "who"))
    g_value_set_string (value, box->smile->who);
  else if (! strcmp (name, "how"))
    g_value_set_string (value, box->smile->how);
  else if (! strcmp (name, "areas"))
    g_value_set_string (value, box->areas);
  else if (! strcmp (name, "window"))
    g_value_set_static_string (value, "ask");
  else if (GIMP_VALUE_HOLDS_CORE_OBJECT_ARRAY (value))
    {
      GObject *none[] = { NULL };

      g_value_set_boxed (value, none);
    }
}

static void
smile_box_set_progress (gdouble  value,
                        gpointer data)
{
  SmileBox *box = data;

  box->value = value;

  if (value > 0.0 && value < 1.0)
    gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), value);
}

static gboolean
smile_box_pulse (gpointer data)
{
  SmileBox *box  = data;
  gchar    *hint = gimp_ai_run_get_hint (box->run);

  if (box->value <= 0.0 || box->value >= 1.0)
    gtk_progress_bar_pulse (GTK_PROGRESS_BAR (box->bar));

  smile_box_set_hint (box, hint);
  g_free (hint);

  return G_SOURCE_CONTINUE;
}

static void
smile_box_finished (const gchar *error,
                    gpointer     data)
{
  SmileBox *box = data;

  g_clear_handle_id (&box->pulse_id, g_source_remove);
  g_clear_pointer (&box->run, gimp_ai_run_free);
  g_clear_pointer (&box->areas, g_free);

  smile_box_update (box);

  if (error)
    {
      smile_box_set_hint (box, error);
    }
  else if (box->image)
    {
      GimpLayer *photo = gimp_image_get_photo (box->image);

      /*  the photo is the one to go on with  */
      if (photo)
        {
          GList *layers = g_list_prepend (NULL, photo);

          gimp_image_set_selected_layers (box->image, layers);
          g_list_free (layers);
        }
    }

  g_clear_weak_pointer (&box->image);
}

static void
smile_box_clicked (GtkWidget *button,
                   SmileBox  *box)
{
  GimpImage *image = gimp_context_get_image (box->context);

  if (box->run || ! image)
    return;

  box->smile = g_object_get_data (G_OBJECT (button), "smile");
  box->value = 0.0;
  g_set_weak_pointer (&box->image, image);

  g_free (box->areas);

  /*  The face of an animal is only sometimes found, and the only face that was
   *  found may be the one of who holds it. Without a place, the plug-in takes
   *  the selection, or the whole picture.
   */
  if (! strcmp (box->smile->who, "person") ||
      (gimp_channel_is_empty (gimp_image_get_mask (image)) &&
       gimp_image_get_n_faces (image) > 1                  &&
       gimp_easy_is_face_chosen (image)))
    box->areas = smile_box_get_faces (image);
  else
    box->areas = g_strdup ("");

  gtk_widget_set_sensitive (box->stop, TRUE);
  gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (box->bar), 0.0);

  box->pulse_id = g_timeout_add (PULSE_INTERVAL, smile_box_pulse, box);
  box->run = gimp_ai_run_new (box->context->gimp,
                              gimp_context_get_display (box->context),
                              SMILE_PROCEDURE,
                              smile_box_set_argument,
                              smile_box_set_progress,
                              smile_box_finished,
                              box);
  smile_box_update (box);
}

static void
smile_box_stop_clicked (GtkWidget *button,
                        SmileBox  *box)
{
  if (box->run)
    gimp_ai_run_cancel (box->run);

  gtk_widget_set_sensitive (button, FALSE);
}

static void
smile_box_free (SmileBox *box)
{
  g_clear_handle_id (&box->pulse_id, g_source_remove);
  g_clear_pointer (&box->run, gimp_ai_run_free);
  g_clear_weak_pointer (&box->image);
  g_free (box->areas);
  g_object_unref (box->context);
  g_free (box);
}

static GtkWidget *
smile_box_add_row (SmileBox    *box,
                   const gchar *title,
                   const Smile *smiles,
                   gint         n_smiles)
{
  GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  GtkWidget *hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gint       i;

  gtk_box_pack_start (GTK_BOX (box->buttons), vbox, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox), gimp_easy_label_new (title, NULL),
                      FALSE, FALSE, 0);

  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (hbox), "buttons");
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);

  for (i = 0; i < n_smiles; i++)
    {
      GtkWidget *button = gtk_button_new_with_label (gettext (smiles[i].title));

      g_object_set_data (G_OBJECT (button), "smile", (gpointer) &smiles[i]);
      gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
      g_signal_connect (button, "clicked",
                        G_CALLBACK (smile_box_clicked),
                        box);
    }

  return vbox;
}


/*  public functions  */

GtkWidget *
gimp_ai_smile_new (GimpContext *context)
{
  SmileBox  *box;
  GtkWidget *vbox;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  box = g_new0 (SmileBox, 1);

  box->context = g_object_ref (context);

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  g_object_set_data_full (G_OBJECT (vbox), "gimp-ai-smile", box,
                          (GDestroyNotify) smile_box_free);

  box->buttons = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), box->buttons, FALSE, FALSE, 0);

  box->people = smile_box_add_row (box, _("Smile with teeth, drawn by the AI"),
                                   people, G_N_ELEMENTS (people));
  smile_box_add_row (box, _("Animal with human teeth, drawn by the AI"),
                     animals, G_N_ELEMENTS (animals));

  box->working = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (vbox), box->working, FALSE, FALSE, 0);

  box->bar = gtk_progress_bar_new ();
  gtk_widget_set_valign (box->bar, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (box->working), box->bar, TRUE, TRUE, 0);

  box->stop = gtk_button_new_with_label (_("Stop"));
  gtk_box_pack_start (GTK_BOX (box->working), box->stop, FALSE, FALSE, 0);
  g_signal_connect (box->stop, "clicked",
                    G_CALLBACK (smile_box_stop_clicked),
                    box);

  box->hint = gimp_easy_label_new ("", "page-text");
  gtk_box_pack_start (GTK_BOX (vbox), box->hint, FALSE, FALSE, 0);

  gtk_widget_show_all (vbox);
  gtk_widget_set_no_show_all (vbox, TRUE);
  smile_box_update (box);

  return vbox;
}

void
gimp_ai_smile_set_faces (GtkWidget *widget,
                         gboolean   has_faces)
{
  SmileBox *box = g_object_get_data (G_OBJECT (widget), "gimp-ai-smile");

  g_return_if_fail (box != NULL);

  gtk_widget_set_visible (box->people, has_faces);
}
