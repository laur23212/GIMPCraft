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

/* gimpeasygaze.c — Where the eyes look, in Easy Mode.
 *
 * exports: gimp_easy_gaze_new(), gimp_easy_gaze_update(), gimp_easy_gaze_remove()
 * used_by: app/display/gimpeasyportrait.c
 * related: app/core/gimpfacegaze.h — how it is done
 *          android/web/people.js, gazeSheet() — the same for the phone
 * rules:   The first click looks into the camera, then everyone decides on their
 *          own. The direction is only kept with the faces of the image.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | eye direction | created
 */

#include "config.h"

#include <math.h>

#include <gdk/gdkkeysyms.h>
#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "display-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpimage.h"
#include "core/gimpimage-faces.h"

#include "gimpeasygaze.h"
#include "gimpeasywidgets.h"

#include "gimp-intl.h"


#define PAD_HEIGHT 104
#define EYE_WIDTH  88.0
#define EYE_APART  58.0   /*  from the middle of the pad  */
#define IRIS       17.0
#define KEY_STEP   0.05


typedef enum
{
  BOTH_EYES,
  LEFT_EYE,
  RIGHT_EYE,
  N_CHOICES
} EyeChoice;

typedef struct
{
  GimpContext   *context;
  GimpImage     *image;

  GtkWidget     *box;
  GtkWidget     *card;
  GtkWidget     *controls;
  GtkWidget     *pad;
  GtkWidget     *camera;
  GtkWidget     *choices[N_CHOICES];

  EyeChoice      choice;
  gboolean       dragging;
  gint           dragged;      /*  the eye below the pointer          */
  gboolean       new_step;     /*  the next change is a step to undo  */
  gboolean       changing;
} EasyGaze;


/*  private functions  */

static gint
get_face (EasyGaze *gaze)
{
  gint n = gaze->image ? gimp_image_get_n_known_faces (gaze->image) : 0;

  return n > 1 ? gimp_easy_get_face (gaze->image) : 0;
}

static gboolean
has_gaze (GimpImage *image,
          gint       face)
{
  return (gimp_image_get_face_effect (image, face, GIMP_FACE_GAZE_LEFT)  > 0.0 ||
          gimp_image_get_face_effect (image, face, GIMP_FACE_GAZE_RIGHT) > 0.0);
}

static gboolean
is_used (EasyGaze *gaze)
{
  gint n = gaze->image ? gimp_image_get_n_known_faces (gaze->image) : 0;
  gint face;
  gint i;

  if (n == 0)
    return FALSE;

  face = get_face (gaze);

  for (i = 0; i < n; i++)
    if ((face == GIMP_ALL_FACES || face == i) && has_gaze (gaze->image, i))
      return TRUE;

  return FALSE;
}

/*  The first one who has it tells what the pad shows  */
static void
get_places (EasyGaze      *gaze,
            GimpFacePlace *places)
{
  gint n    = gaze->image ? gimp_image_get_n_known_faces (gaze->image) : 0;
  gint face = get_face (gaze);
  gint i;

  memset (places, 0, 2 * sizeof (GimpFacePlace));

  for (i = 0; i < n; i++)
    if ((face == GIMP_ALL_FACES || face == i) && has_gaze (gaze->image, i))
      {
        gimp_image_get_face_place (gaze->image, i, GIMP_FACE_GAZE_LEFT,
                                   &places[0]);
        gimp_image_get_face_place (gaze->image, i, GIMP_FACE_GAZE_RIGHT,
                                   &places[1]);
        return;
      }
}

static void
easy_gaze_sync (EasyGaze *gaze)
{
  GtkStyleContext *style = gtk_widget_get_style_context (gaze->card);
  gboolean         used  = is_used (gaze);
  GimpFacePlace    places[2];

  if (used)
    gtk_style_context_add_class (style, "used");
  else
    gtk_style_context_remove_class (style, "used");

  if (! used)
    gtk_widget_hide (gaze->controls);

  if (gtk_widget_get_visible (gaze->controls))
    gtk_style_context_add_class (style, "active");
  else
    gtk_style_context_remove_class (style, "active");

  get_places (gaze, places);
  gtk_widget_set_sensitive (gaze->camera,
                            places[0].x != 0.0f || places[0].y != 0.0f ||
                            places[1].x != 0.0f || places[1].y != 0.0f);
  gtk_widget_queue_draw (gaze->pad);
}

/*  Everyone who was chosen looks there, with the eyes that were chosen  */
static void
easy_gaze_set (EasyGaze *gaze,
               gdouble   x,
               gdouble   y,
               gboolean  draft)
{
  gint n = gimp_image_get_n_known_faces (gaze->image);
  gint face;
  gint i, eye;

  if (gaze->changing)
    return;

  gaze->changing = TRUE;
  face           = get_face (gaze);

  for (i = 0; i < n; i++)
    for (eye = 0; eye < 2; eye++)
      {
        GimpFaceEffect effect = GIMP_FACE_GAZE_LEFT + eye;
        GimpFacePlace  place  = { x, y, 0.0f, 0.0f };

        if ((face != GIMP_ALL_FACES && face != i)                   ||
            (gaze->choice == LEFT_EYE  && eye != 0)                 ||
            (gaze->choice == RIGHT_EYE && eye != 1)                 ||
            ! gimp_image_get_face_gaze (gaze->image, i, eye, NULL))
          continue;

        if (gimp_image_get_face_effect (gaze->image, i, effect) <= 0.0)
          {
            gimp_image_set_face_effect (gaze->image, gaze->context, i, effect,
                                        1.0, gaze->new_step, TRUE);
            gaze->new_step = FALSE;
          }

        gimp_image_set_face_place (gaze->image, gaze->context, i, effect, &place,
                                   gaze->new_step, TRUE);
        gaze->new_step = FALSE;
      }

  if (! draft)
    gimp_image_finish_face_effects (gaze->image);

  gimp_image_flush (gaze->image);
  gaze->changing = FALSE;

  easy_gaze_sync (gaze);
}

static void
easy_gaze_card_clicked (GtkWidget *card,
                        EasyGaze  *gaze)
{
  const gchar *text = NULL;

  if (! gaze->image)
    return;

  if (gtk_widget_get_visible (gaze->controls))
    {
      gtk_widget_hide (gaze->controls);
      easy_gaze_sync (gaze);
      return;
    }

  gimp_set_busy (gaze->context->gimp);

  if (gimp_image_get_n_faces (gaze->image) == 0)
    {
      text = _("No face was found in this photo.");
    }
  else if (! is_used (gaze))
    {
      gaze->choice   = BOTH_EYES;
      gaze->new_step = TRUE;
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (gaze->choices[BOTH_EYES]),
                                    TRUE);
      easy_gaze_set (gaze, 0.0, 0.0, FALSE);
      gimp_easy_select_photo (gaze->image);

      if (! is_used (gaze))
        text = _("The eyes are closed, or they are too small to be changed.");
    }

  gimp_unset_busy (gaze->context->gimp);

  if (text)
    gimp_message_literal (gaze->context->gimp, G_OBJECT (card),
                          GIMP_MESSAGE_WARNING, text);
  else
    gtk_widget_show (gaze->controls);

  easy_gaze_sync (gaze);
}

static void
easy_gaze_camera_clicked (GtkWidget *button,
                          EasyGaze  *gaze)
{
  EyeChoice choice = gaze->choice;

  if (! gaze->image)
    return;

  gaze->choice   = BOTH_EYES;
  gaze->new_step = TRUE;
  easy_gaze_set (gaze, 0.0, 0.0, FALSE);
  gaze->choice   = choice;
}

static void
easy_gaze_remove_clicked (GtkWidget *button,
                          EasyGaze  *gaze)
{
  gimp_easy_gaze_remove (gaze->box);
}

static void
easy_gaze_choice_toggled (GtkToggleButton *button,
                          EasyGaze        *gaze)
{
  gint i;

  if (gtk_toggle_button_get_active (button))
    for (i = 0; i < N_CHOICES; i++)
      if (gaze->choices[i] == GTK_WIDGET (button))
        gaze->choice = i;

  gtk_widget_queue_draw (gaze->pad);
}

static gdouble
get_eye_x (GtkWidget *pad,
           gint       eye)
{
  return (gtk_widget_get_allocated_width (pad) / 2.0 +
          (eye ? EYE_APART : - EYE_APART));
}

/*  Two eyes, which look where the ones in the photo do  */
static gboolean
easy_gaze_pad_draw (GtkWidget *pad,
                    cairo_t   *cr,
                    EasyGaze  *gaze)
{
  GtkStyleContext *style = gtk_widget_get_style_context (pad);
  gdouble          y     = PAD_HEIGHT / 2.0;
  GimpFacePlace    places[2];
  GdkRGBA          color;
  gint             eye;

  gtk_style_context_get_color (style, gtk_style_context_get_state (style), &color);
  get_places (gaze, places);

  for (eye = 0; eye < 2; eye++)
    {
      gdouble  x      = get_eye_x (pad, eye);
      gdouble  w      = EYE_WIDTH / 2.0;
      gdouble  dx     = places[eye].x / GIMP_FACE_GAZE_MAX_SIDE * (w - IRIS - 6.0);
      gdouble  dy     = places[eye].y / GIMP_FACE_GAZE_MAX_UP   * 13.0;
      gdouble  lid    = 34.0 - 0.5 * dy;
      gboolean moving = (gaze->choice == BOTH_EYES ||
                         gaze->choice == (eye ? RIGHT_EYE : LEFT_EYE));

      cairo_save (cr);

      cairo_move_to (cr, x - w, y + 3.0);
      cairo_curve_to (cr, x - w * 0.5, y - lid, x + w * 0.5, y - lid,
                      x + w, y + 3.0);
      cairo_curve_to (cr, x + w * 0.5, y + 30.0, x - w * 0.5, y + 30.0,
                      x - w, y + 3.0);
      cairo_set_source_rgb (cr, 0.96, 0.96, 0.95);
      cairo_fill_preserve (cr);
      cairo_save (cr);
      cairo_clip_preserve (cr);
      cairo_new_path (cr);

      cairo_arc (cr, x + dx, y + dy, IRIS, 0.0, 2.0 * G_PI);
      cairo_set_source_rgb (cr, 0.22, 0.52, 0.80);
      cairo_fill (cr);
      cairo_arc (cr, x + dx, y + dy, IRIS * 0.45, 0.0, 2.0 * G_PI);
      cairo_set_source_rgb (cr, 0.05, 0.06, 0.08);
      cairo_fill (cr);
      cairo_arc (cr, x + dx - 5.0, y + dy - 6.0, 3.2, 0.0, 2.0 * G_PI);
      cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
      cairo_fill (cr);
      cairo_restore (cr);

      cairo_new_path (cr);
      cairo_move_to (cr, x - w, y + 3.0);
      cairo_curve_to (cr, x - w * 0.5, y - lid, x + w * 0.5, y - lid,
                      x + w, y + 3.0);
      cairo_curve_to (cr, x + w * 0.5, y + 30.0, x - w * 0.5, y + 30.0,
                      x - w, y + 3.0);
      if (! moving)
        color.alpha *= 0.35;
      gdk_cairo_set_source_rgba (cr, &color);
      cairo_set_line_width (cr, moving ? 2.5 : 1.5);
      cairo_stroke (cr);
      if (! moving)
        color.alpha /= 0.35;

      cairo_restore (cr);
    }

  if (gtk_widget_has_visible_focus (pad))
    gtk_render_focus (style, cr, 0, 0, gtk_widget_get_allocated_width (pad),
                      gtk_widget_get_allocated_height (pad));

  return FALSE;
}

static void
easy_gaze_drag_to (EasyGaze *gaze,
                   gdouble   x,
                   gdouble   y,
                   gboolean  draft)
{
  x = ((x - get_eye_x (gaze->pad, gaze->dragged)) /
       (EYE_WIDTH / 2.0 - IRIS - 6.0) * GIMP_FACE_GAZE_MAX_SIDE);
  y = (y - PAD_HEIGHT / 2.0) / 13.0 * GIMP_FACE_GAZE_MAX_UP;

  easy_gaze_set (gaze, x, y, draft);
}

static gboolean
easy_gaze_pad_button (GtkWidget      *pad,
                      GdkEventButton *event,
                      EasyGaze       *gaze)
{
  if (! gaze->image || event->button != 1)
    return FALSE;

  if (event->type == GDK_BUTTON_PRESS)
    {
      gtk_widget_grab_focus (pad);

      gaze->dragging = TRUE;
      gaze->new_step = TRUE;
      gaze->dragged  = event->x > gtk_widget_get_allocated_width (pad) / 2.0;
      easy_gaze_drag_to (gaze, event->x, event->y, TRUE);

      return TRUE;
    }
  else if (event->type == GDK_BUTTON_RELEASE && gaze->dragging)
    {
      gaze->dragging = FALSE;
      gimp_image_finish_face_effects (gaze->image);
      gimp_image_flush (gaze->image);

      return TRUE;
    }

  return FALSE;
}

static gboolean
easy_gaze_pad_motion (GtkWidget      *pad,
                      GdkEventMotion *event,
                      EasyGaze       *gaze)
{
  if (! gaze->dragging || ! gaze->image)
    return FALSE;

  easy_gaze_drag_to (gaze, event->x, event->y, TRUE);

  return TRUE;
}

static gboolean
easy_gaze_pad_key (GtkWidget   *pad,
                   GdkEventKey *event,
                   EasyGaze    *gaze)
{
  GimpFacePlace places[2];
  gdouble       x = 0.0;
  gdouble       y = 0.0;
  gint          eye;

  switch (event->keyval)
    {
    case GDK_KEY_Left:  x = - KEY_STEP; break;
    case GDK_KEY_Right: x =   KEY_STEP; break;
    case GDK_KEY_Up:    y = - KEY_STEP; break;
    case GDK_KEY_Down:  y =   KEY_STEP; break;
    default:
      return FALSE;
    }

  if (! gaze->image)
    return FALSE;

  eye = gaze->choice == RIGHT_EYE ? 1 : 0;
  get_places (gaze, places);
  gaze->new_step = TRUE;
  easy_gaze_set (gaze, places[eye].x + x, places[eye].y + y, FALSE);

  return TRUE;
}

static void
easy_gaze_undo_event (GimpImage     *image,
                      GimpUndoEvent  event,
                      GimpUndo      *undo,
                      EasyGaze      *gaze)
{
  if (event == GIMP_UNDO_EVENT_UNDO || event == GIMP_UNDO_EVENT_REDO)
    gtk_widget_queue_draw (gaze->pad);
}

static void
easy_gaze_set_image (EasyGaze  *gaze,
                     GimpImage *image)
{
  if (image == gaze->image)
    return;

  if (gaze->image)
    {
      g_signal_handlers_disconnect_by_data (gaze->image, gaze);
      g_clear_weak_pointer (&gaze->image);
    }

  gaze->dragging = FALSE;

  if (image)
    {
      g_set_weak_pointer (&gaze->image, image);
      g_signal_connect_after (image, "undo-event",
                              G_CALLBACK (easy_gaze_undo_event),
                              gaze);
    }

  easy_gaze_sync (gaze);
}

static void
easy_gaze_image_changed (GimpContext *context,
                         GimpImage   *image,
                         EasyGaze    *gaze)
{
  easy_gaze_set_image (gaze, gtk_widget_get_mapped (gaze->box) ? image : NULL);
}

static void
easy_gaze_map (GtkWidget *box,
               EasyGaze  *gaze)
{
  easy_gaze_set_image (gaze, gimp_context_get_image (gaze->context));
}

static void
easy_gaze_unmap (GtkWidget *box,
                 EasyGaze  *gaze)
{
  if (gaze->dragging && gaze->image)
    gimp_image_finish_face_effects (gaze->image);

  easy_gaze_set_image (gaze, NULL);
}

static void
easy_gaze_destroy (GtkWidget *box,
                   EasyGaze  *gaze)
{
  g_signal_handlers_disconnect_by_data (gaze->context, gaze);

  if (gaze->image)
    {
      g_signal_handlers_disconnect_by_data (gaze->image, gaze);
      g_clear_weak_pointer (&gaze->image);
    }
}

static void
easy_gaze_free (EasyGaze *gaze)
{
  g_object_unref (gaze->context);
  g_free (gaze);
}


/*  public functions  */

GtkWidget *
gimp_easy_gaze_new (GimpContext *context)
{
  static const gchar *titles[N_CHOICES] =
  {
    NC_("eyes", "Both"), NC_("eyes", "Left"), NC_("eyes", "Right")
  };
  EasyGaze  *gaze;
  GtkWidget *hbox;
  GtkWidget *button;
  gint       i;

  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);

  gaze = g_new0 (EasyGaze, 1);

  gaze->context = g_object_ref (context);
  gaze->box     = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  g_object_set_data_full (G_OBJECT (gaze->box), "gimp-easy-gaze", gaze,
                          (GDestroyNotify) easy_gaze_free);

  gaze->card = gimp_easy_card_new ("gimp-visible", _("Eye direction"),
                                   _("Look into the camera, or anywhere else"),
                                   NULL);
  gtk_box_pack_start (GTK_BOX (gaze->box), gaze->card, FALSE, FALSE, 0);
  g_signal_connect (gaze->card, "clicked",
                    G_CALLBACK (easy_gaze_card_clicked),
                    gaze);

  gaze->controls = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_style_context_add_class (gtk_widget_get_style_context (gaze->controls),
                               "controls");
  gtk_box_pack_start (GTK_BOX (gaze->box), gaze->controls, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (gaze->controls),
                      gimp_easy_label_new (_("Drag the eyes below. The ones in "
                                             "the photo follow."), NULL),
                      FALSE, FALSE, 0);

  gaze->pad = gtk_drawing_area_new ();
  gtk_widget_set_size_request (gaze->pad, -1, PAD_HEIGHT);
  gtk_widget_set_can_focus (gaze->pad, TRUE);
  gtk_widget_add_events (gaze->pad,
                         GDK_BUTTON_PRESS_MASK   |
                         GDK_BUTTON_RELEASE_MASK |
                         GDK_BUTTON1_MOTION_MASK |
                         GDK_KEY_PRESS_MASK);
  gtk_box_pack_start (GTK_BOX (gaze->controls), gaze->pad, FALSE, FALSE, 0);
  g_signal_connect (gaze->pad, "draw",
                    G_CALLBACK (easy_gaze_pad_draw),
                    gaze);
  g_signal_connect (gaze->pad, "button-press-event",
                    G_CALLBACK (easy_gaze_pad_button),
                    gaze);
  g_signal_connect (gaze->pad, "button-release-event",
                    G_CALLBACK (easy_gaze_pad_button),
                    gaze);
  g_signal_connect (gaze->pad, "motion-notify-event",
                    G_CALLBACK (easy_gaze_pad_motion),
                    gaze);
  g_signal_connect (gaze->pad, "key-press-event",
                    G_CALLBACK (easy_gaze_pad_key),
                    gaze);

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (hbox), "linked");
  gtk_box_pack_start (GTK_BOX (gaze->controls), hbox, FALSE, FALSE, 0);

  for (i = 0; i < N_CHOICES; i++)
    {
      button = gtk_radio_button_new_with_label (NULL,
                                                g_dpgettext2 (NULL, "eyes",
                                                              titles[i]));
      if (i > 0)
        gtk_radio_button_join_group (GTK_RADIO_BUTTON (button),
                                     GTK_RADIO_BUTTON (gaze->choices[0]));
      gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (button), FALSE);
      gtk_widget_set_focus_on_click (button, FALSE);
      gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
      gaze->choices[i] = button;
      g_signal_connect (button, "toggled",
                        G_CALLBACK (easy_gaze_choice_toggled),
                        gaze);
    }

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_set_homogeneous (GTK_BOX (hbox), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (hbox), "buttons");
  gtk_box_pack_start (GTK_BOX (gaze->controls), hbox, FALSE, FALSE, 0);

  gaze->camera = button = gtk_button_new_with_label (_("To the camera"));
  gtk_widget_set_tooltip_text (button, _("The direction that is found by itself"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (easy_gaze_camera_clicked),
                    gaze);

  button = gtk_button_new_with_label (_("Take it away"));
  gtk_box_pack_start (GTK_BOX (hbox), button, TRUE, TRUE, 0);
  g_signal_connect (button, "clicked",
                    G_CALLBACK (easy_gaze_remove_clicked),
                    gaze);

  gtk_widget_show_all (gaze->box);
  gtk_widget_hide (gaze->controls);
  gtk_widget_set_no_show_all (gaze->controls, TRUE);

  g_signal_connect (context, "image-changed",
                    G_CALLBACK (easy_gaze_image_changed),
                    gaze);
  g_signal_connect_after (gaze->box, "map",
                          G_CALLBACK (easy_gaze_map),
                          gaze);
  g_signal_connect (gaze->box, "unmap",
                    G_CALLBACK (easy_gaze_unmap),
                    gaze);
  g_signal_connect (gaze->box, "destroy",
                    G_CALLBACK (easy_gaze_destroy),
                    gaze);

  return gaze->box;
}

void
gimp_easy_gaze_update (GtkWidget *widget)
{
  EasyGaze *gaze = g_object_get_data (G_OBJECT (widget), "gimp-easy-gaze");

  g_return_if_fail (gaze != NULL);

  easy_gaze_sync (gaze);
}

/*  The eyes look again where they do in the photo  */
void
gimp_easy_gaze_remove (GtkWidget *widget)
{
  EasyGaze *gaze = g_object_get_data (G_OBJECT (widget), "gimp-easy-gaze");
  gboolean  first = TRUE;
  gint      face;
  gint      n;
  gint      i, eye;

  g_return_if_fail (gaze != NULL);

  if (! is_used (gaze))
    return;

  n    = gimp_image_get_n_known_faces (gaze->image);
  face = get_face (gaze);

  for (i = 0; i < n; i++)
    for (eye = 0; eye < 2; eye++)
      if ((face == GIMP_ALL_FACES || face == i) && has_gaze (gaze->image, i))
        {
          gimp_image_set_face_effect (gaze->image, gaze->context, i,
                                      GIMP_FACE_GAZE_LEFT + eye, 0.0,
                                      first, TRUE);
          first = FALSE;
        }

  gimp_image_finish_face_effects (gaze->image);
  gimp_image_flush (gaze->image);
  gtk_widget_hide (gaze->controls);
  easy_gaze_sync (gaze);
}
