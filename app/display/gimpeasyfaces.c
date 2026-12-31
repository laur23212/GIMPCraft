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

/* gimpeasyfaces.c — The page with the face effects, in Easy Mode.
 *
 * exports: gimp_easy_faces_new()
 * used_by: app/display/gimpeasypanel.c
 * related: app/core/gimpimage-faces.h — does everything
 *          app/core/gimpfaceeffects.h — GimpFaceEffect
 * rules:   What is chosen is only kept in the image, so that undo changes it
 *          here too.
 *          Faces are only looked for while the page can be seen.
 *          Something to wear is moved on the photo with "gimp-face-item-tool",
 *          which is borrowed: the old tool is put back in easy_faces_stop().
 *          A new effect is one line in the tables.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | face effects | created
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpfacefinder.h"
#include "core/gimpimage.h"
#include "core/gimpimage-faces.h"
#include "core/gimptoolinfo.h"
#include "core/gimptooloptions.h"

#include "gimpaismile.h"
#include "gimpeasyfaces.h"
#include "gimpeasywidgets.h"
#include "gimpmouthbox.h"

#include "gimp-intl.h"


#define PREVIEW_SIZE  74
#define COLUMNS       3
#define FINISH_DELAY  220   /*  milliseconds after the last move of a slider  */
#define CHANGED_DELAY 450   /*  longer than the image needs to refresh        */


/*  Only one of each kind makes sense at the same time  */
typedef enum
{
  KIND_ANY,
  KIND_MOOD,
  KIND_HAT,
  KIND_EYES
} Kind;

typedef struct
{
  GimpFaceEffect  effect;
  const gchar    *title;
  Kind            kind;
  gdouble         amount;   /*  after a click  */
} Effect;

typedef struct
{
  const gchar  *title;
  const Effect *effects;
  gint          n_effects;
} Group;

typedef struct
{
  GimpContext   *context;
  GimpImage     *image;       /*  the one that is shown, can be NULL     */
  gint           serial;      /*  of its faces                           */

  GtkWidget     *box;
  GtkWidget     *status;
  GtkWidget     *content;
  GtkWidget     *mouths;      /*  pictures, also for animals             */
  GtkWidget     *smile;       /*  drawn by the AI, also for animals      */
  GtkWidget     *chooser;
  GList         *buttons;
  GtkWidget     *controls;    /*  moves below the effect that is changed */
  GtkWidget     *strength;
  GtkWidget     *strength_label;
  GtkAdjustment *strength_adj;
  GtkWidget     *arrange;     /*  only for what can be moved             */
  GtkAdjustment *size_adj;
  GtkWidget     *put_back;
  GimpToolInfo  *old_tool;    /*  while "gimp-face-item-tool" is used    */
  const Effect  *current;
  GtkAdjustment *shape_adj[GIMP_FACE_N_SHAPES];

  gboolean       updating;    /*  the widgets, not the user, change      */
  GList         *next_preview;
  guint          load_id;
  guint          preview_id;
  guint          finish_id;
} EasyFaces;


/*  as in life  */
static const Effect feelings[] =
{
  { GIMP_FACE_REAL_SMILE,     N_("Smile"),      KIND_MOOD, 0.8 },
  { GIMP_FACE_REAL_SURPRISED, N_("Surprised"),  KIND_MOOD, 0.8 },
  { GIMP_FACE_REAL_SAD,       N_("Sad"),        KIND_MOOD, 0.8 },
  { GIMP_FACE_REAL_ANGRY,     N_("Angry"),      KIND_MOOD, 0.8 }
};

static const Effect moods[] =
{
  { GIMP_FACE_SMILE,       N_("Smile"),         KIND_MOOD, 0.8 },
  { GIMP_FACE_SAD,         N_("Sad"),           KIND_MOOD, 0.8 },
  { GIMP_FACE_ANGRY,       N_("Angry"),         KIND_MOOD, 0.8 },
  { GIMP_FACE_SURPRISED,   N_("Surprised"),     KIND_MOOD, 0.8 },
  { GIMP_FACE_SMUG,        N_("Smug"),          KIND_MOOD, 0.8 },
  { GIMP_FACE_TEARS,       N_("Crying"),        KIND_ANY,  0.6 },
  { GIMP_FACE_PINOCCHIO,   N_("Liar's nose"),   KIND_ANY,  0.6 },
  { GIMP_FACE_BUG_EYES,    N_("Bug eyes"),      KIND_ANY,  0.6 },
  { GIMP_FACE_BIG_MOUTH,   N_("Big mouth"),     KIND_ANY,  0.6 },
  { GIMP_FACE_TINY,        N_("Tiny face"),     KIND_ANY,  0.6 },
  { GIMP_FACE_ALIEN,       N_("Alien"),         KIND_ANY,  0.6 },
  { GIMP_FACE_BALLOON,     N_("Balloon"),       KIND_ANY,  0.6 },
  { GIMP_FACE_SWIRL,       N_("Swirl"),         KIND_ANY,  0.6 },
  { GIMP_FACE_CHISELED,    N_("Strong jaw"),    KIND_ANY,  0.6 },
  { GIMP_FACE_ANIME,       N_("Anime"),         KIND_ANY,  0.7 },
  { GIMP_FACE_CUTOUT,      N_("Eyes and mouth"), KIND_ANY, 0.7 },
  { GIMP_FACE_MEWING,      N_("Mewing"),        KIND_ANY,  0.7 },
  { GIMP_FACE_JELLY,       N_("Jelly face"),    KIND_ANY,  0.7 },
  { GIMP_FACE_WIDE_MOUTH,  N_("Wide mouth"),    KIND_ANY,  0.7 },
  { GIMP_FACE_FISHEYE,     N_("Fisheye"),       KIND_ANY,  0.7 }
};

static const Effect dress_up[] =
{
  { GIMP_FACE_CAT,         N_("Cat"),           KIND_HAT,  0.6 },
  { GIMP_FACE_DOG,         N_("Dog"),           KIND_HAT,  0.6 },
  { GIMP_FACE_BUNNY,       N_("Bunny"),         KIND_HAT,  0.6 },
  { GIMP_FACE_FLOWERS,     N_("Flower crown"),  KIND_HAT,  0.6 },
  { GIMP_FACE_CROWN,       N_("Crown"),         KIND_HAT,  0.6 },
  { GIMP_FACE_ANGEL,       N_("Angel"),         KIND_HAT,  0.6 },
  { GIMP_FACE_DEVIL,       N_("Devil"),         KIND_HAT,  0.6 },
  { GIMP_FACE_SANTA,       N_("Santa"),         KIND_HAT,  0.6 },
  { GIMP_FACE_HEARTS,      N_("In love"),       KIND_ANY,  0.6 },
  { GIMP_FACE_SUNGLASSES,  N_("Sunglasses"),    KIND_EYES, 0.6 },
  { GIMP_FACE_HEART_EYES,  N_("Heart eyes"),    KIND_EYES, 0.6 },
  { GIMP_FACE_STAR_EYES,   N_("Star eyes"),     KIND_EYES, 0.6 },
  { GIMP_FACE_FRECKLES,    N_("Freckles"),      KIND_ANY,  0.6 },
  { GIMP_FACE_DOLL_CHEEKS, N_("Doll cheeks"),   KIND_ANY,  0.6 },
  { GIMP_FACE_CLOWN,       N_("Clown"),         KIND_ANY,  0.6 },
  { GIMP_FACE_MUSTACHE,    N_("Mustache"),      KIND_ANY,  0.6 },
  { GIMP_FACE_BEARD,       N_("Beard"),         KIND_ANY,  0.6 },
  { GIMP_FACE_PARTY,        N_("Party hat"),      KIND_HAT,  0.6 },
  { GIMP_FACE_WIZARD,       N_("Wizard"),         KIND_HAT,  0.6 },
  { GIMP_FACE_TOP_HAT,      N_("Top hat"),        KIND_HAT,  0.6 },
  { GIMP_FACE_COWBOY,       N_("Cowboy"),         KIND_HAT,  0.6 },
  { GIMP_FACE_PIRATE,       N_("Pirate"),         KIND_HAT,  0.6 },
  { GIMP_FACE_GRADUATE,     N_("Graduate"),       KIND_HAT,  0.6 },
  { GIMP_FACE_CHEF,         N_("Chef"),           KIND_HAT,  0.6 },
  { GIMP_FACE_VIKING,       N_("Viking"),         KIND_HAT,  0.6 },
  { GIMP_FACE_UNICORN,      N_("Unicorn"),        KIND_HAT,  0.6 },
  { GIMP_FACE_REINDEER,     N_("Reindeer"),       KIND_HAT,  0.6 },
  { GIMP_FACE_GLASSES,      N_("Round glasses"),  KIND_EYES, 0.6 },
  { GIMP_FACE_EYE_PATCH,    N_("Eye patch"),      KIND_EYES, 0.6 },
  { GIMP_FACE_HERO,         N_("Superhero"),      KIND_EYES, 0.6 },
  { GIMP_FACE_BUTTERFLIES,  N_("Butterflies"),    KIND_ANY,  0.6 },
  { GIMP_FACE_BOW_TIE,      N_("Bow tie"),        KIND_ANY,  0.6 }
};

static const Group groups[] =
{
  { N_("Real"),     feelings, G_N_ELEMENTS (feelings) },
  { N_("Funny"),    moods,    G_N_ELEMENTS (moods)    },
  { N_("Dress up"), dress_up, G_N_ELEMENTS (dress_up) }
};

static const gchar *shapes[GIMP_FACE_N_SHAPES] =
{
  N_("Shorter nose or longer nose"),
  N_("Smaller nose or bigger nose"),
  N_("Smaller eyes or bigger eyes"),
  N_("Smaller mouth or bigger mouth"),
  N_("Thinner lips or fuller lips"),
  N_("Slimmer face or wider face"),
  N_("Shorter chin or longer chin"),
  N_("Lower forehead or higher forehead")
};


/*  private functions  */

static GimpToolInfo *
get_arrange_tool (EasyFaces *faces)
{
  return gimp_get_tool_info (faces->context->gimp, "gimp-face-item-tool");
}

static gboolean
easy_faces_is_arranging (EasyFaces *faces)
{
  return gimp_context_get_tool (faces->context) == get_arrange_tool (faces);
}

/*  The handles fit to the item again. With @start they appear on the photo  */
static void
easy_faces_arrange (EasyFaces *faces,
                    gboolean   start)
{
  GimpToolInfo *tool = get_arrange_tool (faces);

  if (! tool || ! faces->image || ! faces->current ||
      ! gimp_face_effect_has_place (faces->current->effect))
    return;

  if (! start && ! easy_faces_is_arranging (faces))
    return;

  g_object_set (tool->tool_options,
                "face",   gimp_easy_get_face (faces->image),
                "effect", faces->current->effect,
                NULL);

  if (! easy_faces_is_arranging (faces))
    {
      g_set_object (&faces->old_tool, gimp_context_get_tool (faces->context));
      gimp_context_set_tool (faces->context, tool);
    }
}

/*  Gives the tool back which was used before  */
static void
easy_faces_stop (EasyFaces *faces)
{
  GimpToolInfo *old = g_steal_pointer (&faces->old_tool);

  if (easy_faces_is_arranging (faces))
    {
      g_object_set (get_arrange_tool (faces)->tool_options, "effect", -1, NULL);

      if (! old)
        g_set_object (&old, gimp_get_tool_info (faces->context->gimp,
                                                "gimp-move-tool"));
      if (old)
        gimp_context_set_tool (faces->context, old);
    }

  g_clear_object (&old);
}

static void
easy_faces_sync (EasyFaces *faces)
{
  GimpImage *image = faces->image;
  GList     *list;
  gint       face;
  gint       i;

  if (! image || ! gimp_image_get_n_faces (image))
    return;

  face = gimp_easy_get_face (image);

  faces->updating = TRUE;

  for (list = faces->buttons; list; list = g_list_next (list))
    {
      const Effect *effect = g_object_get_data (list->data, "effect");
      gboolean      active;

      active = gimp_image_get_face_effect (image, face, effect->effect) > 0.0;
      gtk_toggle_button_set_active (list->data, active);

      if (effect == faces->current && ! active)
        faces->current = NULL;
    }

  for (i = 0; i < GIMP_FACE_N_SHAPES; i++)
    gtk_adjustment_set_value (faces->shape_adj[i],
                              gimp_image_get_face_effect (image, face, i));

  if (faces->current)
    {
      gboolean arrange = gimp_face_effect_has_place (faces->current->effect);

      if (arrange)
        {
          GimpFacePlace place;

          gimp_image_get_face_place (image, face, faces->current->effect, &place);
          gtk_adjustment_set_value (faces->size_adj, place.size);
          gtk_widget_set_sensitive (faces->put_back,
                                    place.x    != 0.0f || place.y    != 0.0f ||
                                    place.turn != 0.0f || place.size != 0.0f);
        }
      else
        {
          gchar *text = g_strdup_printf (_("How much: %s"),
                                         gettext (faces->current->title));

          gtk_label_set_text (GTK_LABEL (faces->strength_label), text);
          g_free (text);
          gtk_widget_set_sensitive (faces->put_back, TRUE);
          gtk_adjustment_set_value (faces->strength_adj,
                                    gimp_image_get_face_effect (image, face,
                                                                faces->current->effect));
        }

      gtk_widget_set_visible (faces->strength, ! arrange);
      gtk_widget_set_visible (faces->arrange,  arrange);
      gtk_button_set_label (GTK_BUTTON (faces->put_back),
                            arrange ? _("Automatic place") : _("Reset"));
      gtk_widget_set_tooltip_text (faces->put_back,
                                   arrange ?
                                   _("Puts it back where it was found to fit") :
                                   _("Starts this effect again, as it was at first"));
    }

  gtk_widget_set_visible (faces->controls, faces->current != NULL);

  faces->updating = FALSE;

  if (faces->current && gimp_face_effect_has_place (faces->current->effect))
    easy_faces_arrange (faces, FALSE);
  else
    easy_faces_stop (faces);
}

static gboolean
easy_faces_finish (gpointer data)
{
  EasyFaces *faces = data;

  faces->finish_id = 0;

  if (faces->image)
    gimp_image_finish_face_effects (faces->image);

  return G_SOURCE_REMOVE;
}

static void
easy_faces_finish_now (EasyFaces *faces)
{
  if (faces->finish_id)
    {
      g_source_remove (faces->finish_id);
      easy_faces_finish (faces);
    }
}

static void
easy_faces_drag (EasyFaces      *faces,
                 GimpFaceEffect  effect,
                 gdouble         amount)
{
  if (faces->updating || ! faces->image)
    return;

  /*  it sticks to the middle, where nothing is changed  */
  if (effect < GIMP_FACE_N_SHAPES && ABS (amount) < 0.03)
    amount = 0.0;

  gimp_image_set_face_effect (faces->image, faces->context,
                              gimp_easy_get_face (faces->image),
                              effect, amount, FALSE, TRUE);

  g_clear_handle_id (&faces->finish_id, g_source_remove);
  faces->finish_id = g_timeout_add (FINISH_DELAY, easy_faces_finish, faces);
}

static void
easy_faces_strength_changed (GtkAdjustment *adjustment,
                             EasyFaces     *faces)
{
  /*  at 0 it would be gone, and the slider with it  */
  if (faces->current)
    easy_faces_drag (faces, faces->current->effect,
                     MAX (0.02, gtk_adjustment_get_value (adjustment)));
}

static void
easy_faces_size_changed (GtkAdjustment *adjustment,
                         EasyFaces     *faces)
{
  GimpFacePlace place;
  gint          face;

  if (faces->updating || ! faces->image || ! faces->current)
    return;

  face = gimp_easy_get_face (faces->image);
  gimp_image_get_face_place (faces->image, face, faces->current->effect, &place);

  /*  it sticks to the size that was found  */
  place.size = gtk_adjustment_get_value (adjustment);
  if (ABS (place.size) < 0.06)
    place.size = 0.0;

  gimp_image_set_face_place (faces->image, faces->context, face,
                             faces->current->effect, &place, FALSE, TRUE);
  gtk_widget_set_sensitive (faces->put_back, TRUE);
  easy_faces_arrange (faces, FALSE);

  g_clear_handle_id (&faces->finish_id, g_source_remove);
  faces->finish_id = g_timeout_add (FINISH_DELAY, easy_faces_finish, faces);
}

static void
easy_faces_shape_changed (GtkAdjustment *adjustment,
                          EasyFaces     *faces)
{
  gint i;

  for (i = 0; i < GIMP_FACE_N_SHAPES; i++)
    if (faces->shape_adj[i] == adjustment)
      easy_faces_drag (faces, i, gtk_adjustment_get_value (adjustment));
}

/*  Turns it on, and others which do not fit together with it off, as one step.
 *  Before the first one nothing of an older step may be open.
 */
static void
easy_faces_set (EasyFaces    *faces,
                const Effect *effect,
                gdouble       amount)
{
  gint face = gimp_easy_get_face (faces->image);
  gint g, i;

  if (amount > 0.0 && effect->kind != KIND_ANY)
    for (g = 0; g < G_N_ELEMENTS (groups); g++)
      for (i = 0; i < groups[g].n_effects; i++)
        {
          const Effect *other = &groups[g].effects[i];

          if (other != effect && other->kind == effect->kind &&
              gimp_image_get_face_effect (faces->image, face, other->effect) > 0.0)
            gimp_image_set_face_effect (faces->image, faces->context, face,
                                        other->effect, 0.0, FALSE, TRUE);
        }

  gimp_image_set_face_effect (faces->image, faces->context, face,
                              effect->effect, amount, FALSE, FALSE);
}

/*  Puts the slider into the row below the button  */
static void
easy_faces_choose (EasyFaces *faces,
                   GtkWidget *button)
{
  const Effect *effect = g_object_get_data (G_OBJECT (button), "effect");
  GtkWidget    *grid   = g_object_get_data (G_OBJECT (button), "grid");
  gint          row    = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                                             "row"));

  faces->current = effect;

  g_object_ref (faces->controls);
  if (gtk_widget_get_parent (faces->controls))
    gtk_container_remove (GTK_CONTAINER (gtk_widget_get_parent (faces->controls)),
                          faces->controls);
  gtk_grid_attach (GTK_GRID (grid), faces->controls, 0, row + 1, COLUMNS, 1);
  g_object_unref (faces->controls);
}

static void
easy_faces_toggled (GtkToggleButton *button,
                    EasyFaces       *faces)
{
  const Effect *effect = g_object_get_data (G_OBJECT (button), "effect");
  gboolean      active = gtk_toggle_button_get_active (button);

  if (faces->updating || ! faces->image)
    return;

  easy_faces_finish_now (faces);

  /*  The first click on something that is there already only chooses it, to
   *  change or arrange it. The next one takes it away.
   */
  if (! active &&
      (effect != faces->current ||
       (gimp_face_effect_has_place (effect->effect) &&
        ! easy_faces_is_arranging (faces))))
    {
      easy_faces_choose (faces, GTK_WIDGET (button));
      easy_faces_sync (faces);
      easy_faces_arrange (faces, TRUE);
      return;
    }

  if (active)
    easy_faces_choose (faces, GTK_WIDGET (button));

  easy_faces_set (faces, effect, active ? effect->amount : 0.0);
  gimp_image_finish_face_effects (faces->image);
  easy_faces_sync (faces);
  easy_faces_arrange (faces, TRUE);
}

/*  To the place that was found, or as strong as after the first click  */
static void
easy_faces_put_back (GtkWidget *button,
                     EasyFaces *faces)
{
  GimpFacePlace place = { 0.0f, };

  if (! faces->image || ! faces->current)
    return;

  easy_faces_finish_now (faces);

  if (gimp_face_effect_has_place (faces->current->effect))
    gimp_image_set_face_place (faces->image, faces->context,
                               gimp_easy_get_face (faces->image),
                               faces->current->effect, &place, TRUE, FALSE);
  else
    gimp_image_set_face_effect (faces->image, faces->context,
                                gimp_easy_get_face (faces->image),
                                faces->current->effect, faces->current->amount,
                                TRUE, FALSE);

  gimp_image_finish_face_effects (faces->image);
  easy_faces_sync (faces);
}

static void
easy_faces_take_away (GtkWidget *button,
                      EasyFaces *faces)
{
  if (! faces->image || ! faces->current)
    return;

  easy_faces_finish_now (faces);
  easy_faces_set (faces, faces->current, 0.0);
  gimp_image_finish_face_effects (faces->image);
  easy_faces_sync (faces);
}

/*  It was moved on the photo  */
static void
easy_faces_arranged (GObject          *options,
                     const GParamSpec *pspec,
                     EasyFaces        *faces)
{
  if (! faces->updating && faces->image && faces->current &&
      gimp_face_effect_has_place (faces->current->effect))
    {
      GimpFacePlace place;

      gimp_image_get_face_place (faces->image, gimp_easy_get_face (faces->image),
                                 faces->current->effect, &place);

      faces->updating = TRUE;
      gtk_adjustment_set_value (faces->size_adj, place.size);
      gtk_widget_set_sensitive (faces->put_back,
                                place.x    != 0.0f || place.y    != 0.0f ||
                                place.turn != 0.0f || place.size != 0.0f);
      faces->updating = FALSE;
    }
}

static void
easy_faces_clear (GtkWidget *button,
                  EasyFaces *faces)
{
  if (! faces->image)
    return;

  easy_faces_finish_now (faces);
  gimp_image_clear_face_effects (faces->image, faces->context,
                                 gimp_easy_get_face (faces->image));
  easy_faces_sync (faces);
}

/*  Something to wear, and most of the time a mood too  */
static void
easy_faces_surprise (GtkWidget *button,
                     EasyFaces *faces)
{
  const Effect *wear;
  const Effect *mood;
  GList        *list;
  gint          face;
  gint          g, i;

  if (! faces->image || ! gimp_image_get_n_faces (faces->image))
    return;

  easy_faces_finish_now (faces);
  face = gimp_easy_get_face (faces->image);

  do
    wear = &dress_up[g_random_int_range (0, G_N_ELEMENTS (dress_up))];
  while (gimp_image_get_face_effect (faces->image, face, wear->effect) > 0.0);

  do
    mood = &moods[g_random_int_range (0, G_N_ELEMENTS (moods))];
  while (gimp_image_get_face_effect (faces->image, face, mood->effect) > 0.0);

  for (g = 0; g < G_N_ELEMENTS (groups); g++)
    for (i = 0; i < groups[g].n_effects; i++)
      if (gimp_image_get_face_effect (faces->image, face,
                                      groups[g].effects[i].effect) > 0.0)
        gimp_image_set_face_effect (faces->image, faces->context, face,
                                    groups[g].effects[i].effect, 0.0,
                                    FALSE, TRUE);

  if (g_random_int_range (0, 4) > 0)
    gimp_image_set_face_effect (faces->image, faces->context, face,
                                mood->effect, mood->amount, FALSE, TRUE);

  gimp_image_set_face_effect (faces->image, faces->context, face,
                              wear->effect, wear->amount, FALSE, FALSE);
  gimp_image_finish_face_effects (faces->image);

  /*  ready to be moved, if it is not at the right place  */
  for (list = faces->buttons; list; list = g_list_next (list))
    if (g_object_get_data (list->data, "effect") == wear)
      easy_faces_choose (faces, list->data);
  easy_faces_sync (faces);
  easy_faces_arrange (faces, TRUE);
}

/*  One after the other, so that nothing gets stuck  */
static gboolean
easy_faces_preview (gpointer data)
{
  EasyFaces    *faces  = data;
  GtkWidget    *button;
  const Effect *effect;
  GdkPixbuf    *pixbuf;

  if (! faces->next_preview || ! faces->image ||
      faces->serial != gimp_image_get_faces_serial (faces->image))
    {
      faces->preview_id = 0;
      return G_SOURCE_REMOVE;
    }

  button = faces->next_preview->data;
  effect = g_object_get_data (G_OBJECT (button), "effect");
  pixbuf = gimp_image_get_face_preview (faces->image,
                                        MAX (0, gimp_easy_get_face (faces->image)),
                                        effect->effect, effect->amount,
                                        PREVIEW_SIZE);

  gtk_image_set_from_pixbuf (g_object_get_data (G_OBJECT (button), "image"),
                             pixbuf);
  g_clear_object (&pixbuf);

  faces->next_preview = g_list_next (faces->next_preview);

  return G_SOURCE_CONTINUE;
}

static void
easy_faces_start_previews (EasyFaces *faces)
{
  faces->next_preview = faces->buttons;

  if (! faces->preview_id)
    faces->preview_id = g_idle_add_full (G_PRIORITY_LOW, easy_faces_preview,
                                         faces, NULL);
}

static void
easy_faces_face_chosen (gpointer data)
{
  EasyFaces *faces = data;

  easy_faces_finish_now (faces);
  faces->current = NULL;
  easy_faces_sync (faces);
  easy_faces_start_previews (faces);
}

static gboolean
easy_faces_load (gpointer data)
{
  EasyFaces *faces = data;
  gint       serial;
  gint       n;

  faces->load_id = 0;

  if (! faces->image)
    return G_SOURCE_REMOVE;

  n      = gimp_image_get_n_faces (faces->image);
  serial = gimp_image_get_faces_serial (faces->image);

  gtk_widget_set_visible (faces->content, n > 0);
  gtk_widget_set_visible (faces->status, n == 0);
  gimp_ai_smile_set_faces (faces->smile, n > 0);
  gtk_widget_show (faces->smile);

  if (n == 0)
    gtk_label_set_text (GTK_LABEL (faces->status),
                        gimp_face_finder_is_available () ?
                        _("No face of a person was found in this photo. It works "
                          "best with people who look at the camera and are not "
                          "too small.") :
                        _("Faces can not be found on this computer, a part of "
                          "GIMPCraft is missing."));

  if (serial != faces->serial)
    {
      faces->serial = serial;
      gimp_easy_face_chooser_update (faces->chooser, faces->image);
      easy_faces_start_previews (faces);
    }

  easy_faces_sync (faces);

  return G_SOURCE_REMOVE;
}

static void
easy_faces_queue_load (EasyFaces *faces,
                       guint      delay)
{
  g_clear_handle_id (&faces->load_id, g_source_remove);

  if (faces->image && gtk_widget_get_mapped (faces->box))
    faces->load_id = g_timeout_add (delay, easy_faces_load, faces);
}

static void
easy_faces_undo_event (GimpImage     *image,
                       GimpUndoEvent  event,
                       GimpUndo      *undo,
                       EasyFaces     *faces)
{
  easy_faces_queue_load (faces, CHANGED_DELAY);
}

static void
easy_faces_set_image (EasyFaces *faces,
                      GimpImage *image)
{
  if (image == faces->image)
    return;

  easy_faces_finish_now (faces);
  easy_faces_stop (faces);

  if (faces->image)
    {
      g_signal_handlers_disconnect_by_data (faces->image, faces);
      g_clear_weak_pointer (&faces->image);
    }

  g_clear_handle_id (&faces->load_id, g_source_remove);
  faces->serial  = -1;
  faces->current = NULL;
  gimp_easy_face_chooser_update (faces->chooser, NULL);

  if (image)
    {
      g_set_weak_pointer (&faces->image, image);
      g_signal_connect (image, "undo-event",
                        G_CALLBACK (easy_faces_undo_event),
                        faces);

      gtk_label_set_text (GTK_LABEL (faces->status), _("Looking for faces…"));
      gtk_widget_show (faces->status);
      gtk_widget_hide (faces->content);
      gtk_widget_hide (faces->smile);
    }
}

static void
easy_faces_image_changed (GimpContext *context,
                          GimpImage   *image,
                          EasyFaces   *faces)
{
  if (gtk_widget_get_mapped (faces->box))
    {
      easy_faces_set_image (faces, image);
      easy_faces_queue_load (faces, 50);
    }
  else
    {
      easy_faces_set_image (faces, NULL);
    }
}

static void
easy_faces_map (GtkWidget *box,
                EasyFaces *faces)
{
  easy_faces_set_image (faces, gimp_context_get_image (faces->context));

  /*  let the page appear first  */
  easy_faces_queue_load (faces, 180);
}

static void
easy_faces_unmap (GtkWidget *box,
                  EasyFaces *faces)
{
  easy_faces_finish_now (faces);
  easy_faces_stop (faces);
  faces->current = NULL;
  gtk_widget_hide (faces->controls);
  g_clear_handle_id (&faces->load_id, g_source_remove);
  g_clear_handle_id (&faces->preview_id, g_source_remove);

  /*  make the missing previews next time  */
  if (faces->next_preview)
    faces->serial = -1;
}

static void
easy_faces_destroy (GtkWidget *box,
                    EasyFaces *faces)
{
  GimpToolInfo *tool = get_arrange_tool (faces);

  if (tool)
    g_signal_handlers_disconnect_by_data (tool->tool_options, faces);
  g_signal_handlers_disconnect_by_data (faces->context, faces);
  easy_faces_set_image (faces, NULL);
}

static void
easy_faces_free (EasyFaces *faces)
{
  g_clear_handle_id (&faces->load_id, g_source_remove);
  g_clear_handle_id (&faces->preview_id, g_source_remove);
  g_clear_handle_id (&faces->finish_id, g_source_remove);
  g_clear_object (&faces->controls);
  g_clear_object (&faces->old_tool);
  g_list_free (faces->buttons);
  g_object_unref (faces->context);
  g_free (faces);
}

static GtkWidget *
easy_faces_add_grid (EasyFaces   *faces,
                     const Group *group)
{
  GtkWidget *grid = gtk_grid_new ();
  gint       i;

  gtk_grid_set_column_homogeneous (GTK_GRID (grid), TRUE);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 2);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);

  for (i = 0; i < group->n_effects; i++)
    {
      const Effect *effect = &group->effects[i];
      GtkWidget    *button = gtk_toggle_button_new ();
      GtkWidget    *vbox   = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
      GtkWidget    *image  = gtk_image_new ();
      GtkWidget    *label  = gtk_label_new (gettext (effect->title));
      gint          row    = 2 * (i / COLUMNS);

      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "thumb");
      gtk_widget_set_size_request (image, PREVIEW_SIZE, PREVIEW_SIZE);
      gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
      gtk_label_set_max_width_chars (GTK_LABEL (label), 9);
      gtk_widget_set_tooltip_text (button, gettext (effect->title));

      gtk_box_pack_start (GTK_BOX (vbox), image, FALSE, FALSE, 0);
      gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
      gtk_container_add (GTK_CONTAINER (button), vbox);

      g_object_set_data (G_OBJECT (button), "effect", (gpointer) effect);
      g_object_set_data (G_OBJECT (button), "image",  image);
      g_object_set_data (G_OBJECT (button), "grid",   grid);
      g_object_set_data (G_OBJECT (button), "row",    GINT_TO_POINTER (row));
      g_signal_connect (button, "toggled",
                        G_CALLBACK (easy_faces_toggled),
                        faces);

      gtk_grid_attach (GTK_GRID (grid), button, i % COLUMNS, row, 1, 1);
      faces->buttons = g_list_append (faces->buttons, button);
    }

  return grid;
}


/*  public functions  */

GtkWidget *
gimp_easy_faces_new (GimpContext *context)
{
  EasyFaces *faces;
  GtkWidget *hbox;
  GtkWidget *switcher;
  GtkWidget *stack;
  GtkWidget *vbox;
  GtkWidget *button;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  faces = g_new0 (EasyFaces, 1);

  faces->context = g_object_ref (context);
  faces->serial  = -1;
  faces->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  g_object_set_data_full (G_OBJECT (faces->box), "gimp-easy-faces", faces,
                          (GDestroyNotify) easy_faces_free);

  faces->status = gimp_easy_label_new ("", "page-text");
  gtk_widget_set_no_show_all (faces->status, TRUE);
  gtk_box_pack_start (GTK_BOX (faces->box), faces->status, FALSE, FALSE, 0);

  faces->content = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_box_pack_start (GTK_BOX (faces->box), faces->content, FALSE, FALSE, 0);

  faces->chooser = gimp_easy_face_chooser_new (G_CALLBACK (easy_faces_face_chosen),
                                               faces);
  gtk_box_pack_start (GTK_BOX (faces->content), faces->chooser, FALSE, FALSE, 0);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (hbox), "buttons");
  gtk_box_pack_start (GTK_BOX (faces->content), hbox, FALSE, FALSE, 0);

  button = gtk_button_new_with_label (_("Surprise me"));
  gtk_widget_set_tooltip_text (button, _("Something different with every click"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (easy_faces_surprise),
                    faces);

  button = gtk_button_new_with_label (_("Back to normal"));
  gtk_widget_set_tooltip_text (button, _("Takes all face effects away"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (easy_faces_clear),
                    faces);

  stack = gtk_stack_new ();
  gtk_stack_set_vhomogeneous (GTK_STACK (stack), FALSE);
  switcher = gtk_stack_switcher_new ();
  gtk_stack_switcher_set_stack (GTK_STACK_SWITCHER (switcher), GTK_STACK (stack));
  gtk_box_set_homogeneous (GTK_BOX (switcher), TRUE);
  gtk_box_pack_start (GTK_BOX (faces->content), switcher, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (faces->content), stack, FALSE, FALSE, 0);

  for (i = 0; i < G_N_ELEMENTS (groups); i++)
    gtk_stack_add_titled (GTK_STACK (stack),
                          easy_faces_add_grid (faces, &groups[i]),
                          groups[i].title, gettext (groups[i].title));

  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  for (i = 0; i < GIMP_FACE_N_SHAPES; i++)
    {
      gtk_box_pack_start (GTK_BOX (vbox),
                          gimp_easy_slider_new (gettext (shapes[i]), -1.0, 1.0,
                                                &faces->shape_adj[i]),
                          FALSE, FALSE, 0);
      g_signal_connect (faces->shape_adj[i], "value-changed",
                        G_CALLBACK (easy_faces_shape_changed),
                        faces);
    }
  gtk_stack_add_titled (GTK_STACK (stack), vbox, "shape", _("Shape"));

  faces->controls = g_object_ref_sink (gtk_box_new (GTK_ORIENTATION_VERTICAL, 4));
  gtk_style_context_add_class (gtk_widget_get_style_context (faces->controls),
                               "controls");

  faces->strength = gimp_easy_slider_new ("", 0.0, 1.0, &faces->strength_adj);
  gtk_box_pack_start (GTK_BOX (faces->controls), faces->strength, FALSE, FALSE, 0);
  {
    GList *children = gtk_container_get_children (GTK_CONTAINER (faces->strength));

    faces->strength_label = children->data;
    g_list_free (children);
  }

  faces->arrange = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_box_pack_start (GTK_BOX (faces->controls), faces->arrange, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (faces->arrange),
                      gimp_easy_label_new (_("Drag it on the photo to move it. Drag "
                                             "a corner to resize it, or next to it "
                                             "to turn it."), NULL),
                      FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (faces->arrange),
                      gimp_easy_slider_new (_("Smaller or bigger"),
                                            - GIMP_FACE_PLACE_MAX_SIZE,
                                            GIMP_FACE_PLACE_MAX_SIZE,
                                            &faces->size_adj),
                      FALSE, FALSE, 0);
  g_signal_connect (faces->size_adj, "value-changed",
                    G_CALLBACK (easy_faces_size_changed),
                    faces);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (hbox), "buttons");
  gtk_box_pack_start (GTK_BOX (faces->controls), hbox, FALSE, FALSE, 0);

  faces->put_back = button = gtk_button_new_with_label (_("Automatic place"));
  gtk_widget_set_tooltip_text (button, _("Puts it back where it was found to fit"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (easy_faces_put_back),
                    faces);

  button = gtk_button_new_with_label (_("Take it away"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (easy_faces_take_away),
                    faces);

  gtk_widget_show_all (faces->controls);
  gtk_widget_hide (faces->controls);
  gtk_widget_set_no_show_all (faces->controls, TRUE);

  if (get_arrange_tool (faces))
    g_signal_connect (get_arrange_tool (faces)->tool_options, "notify::effect",
                      G_CALLBACK (easy_faces_arranged),
                      faces);

  g_signal_connect (faces->strength_adj, "value-changed",
                    G_CALLBACK (easy_faces_strength_changed),
                    faces);

  faces->mouths = gimp_mouth_box_new (context);
  gtk_box_pack_start (GTK_BOX (faces->box), faces->mouths, FALSE, FALSE, 6);

  faces->smile = gimp_ai_smile_new (context);
  gtk_box_pack_start (GTK_BOX (faces->box), faces->smile, FALSE, FALSE, 6);
  gtk_widget_hide (faces->smile);

  gtk_widget_show_all (faces->content);
  gtk_widget_hide (faces->content);
  gtk_widget_set_no_show_all (faces->content, TRUE);
  gtk_widget_show (faces->box);

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_faces_image_changed),
                    faces);
  g_signal_connect_after (faces->box, "map",
                          G_CALLBACK (easy_faces_map),
                          faces);
  g_signal_connect (faces->box, "unmap",
                    G_CALLBACK (easy_faces_unmap),
                    faces);
  g_signal_connect (faces->box, "destroy",
                    G_CALLBACK (easy_faces_destroy),
                    faces);

  return faces->box;
}
