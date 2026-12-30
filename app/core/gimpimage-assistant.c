/* GIMP - The GNU Image Manipulation Program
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

/* gimpimage-assistant.c — The tools of Easy Mode, for an assistant that is told
 *                         in words what to do.
 *
 * exports: see gimpimage-assistant.h
 * used_by: pdb/groups/assistant.pdb, tests/test-ai-command.c
 * related: app/core/gimpimage-ai-command.c — does most of the jobs
 *          plug-ins/python/local-ai/gimp_ops.py — tells Qwen about them
 * rules:   Every call is one step to undo. The photo itself is never changed.
 *          The errors are for the assistant, so they say what it can do instead,
 *          and are not translated.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | ask qwen | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <glib/gstdio.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "operations/gimplightcolor.h"
#include "operations/gimpphotolook.h"

#include "gimp.h"
#include "gimpadjustmentlayer.h"
#include "gimpasync.h"
#include "gimpchannel.h"
#include "gimpchannel-combine.h"
#include "gimpchannel-select.h"
#include "gimpcontext.h"
#include "gimpdrawablefilter.h"
#include "gimpimage.h"
#include "gimpimage-ai-command.h"
#include "gimpimage-assistant.h"
#include "gimpimage-auto-edit.h"
#include "gimpimage-faces.h"
#include "gimpimage-match-light.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayermask.h"
#include "gimpmatte.h"
#include "gimpobjectfinder.h"
#include "gimppickable.h"
#include "gimpsubjectfinder.h"
#include "gimpwaitable.h"

#include "gimp-intl.h"


/*  compared with the largest one  */
#define SMALL_FACE    0.4
#define WAIT_INTERVAL (G_TIME_SPAN_MILLISECOND * 40)


typedef enum
{
  JOB_COMMAND,     /*  value is a GimpAiCommandType  */
  JOB_FACE,        /*  value is a GimpFaceEffect     */
  JOB_LOOK,        /*  value is a GimpPhotoLook      */
  JOB_IMPROVE,     /*  value is a GimpAutoEdit       */
  JOB_STRAIGHTEN
} JobKind;

typedef struct
{
  const gchar *name;
  JobKind      kind;
  gint         value;
  const gchar *needs;    /*  what is selected first  */
} Job;

static const Job jobs[] =
{
  { "hair-color",        JOB_COMMAND, GIMP_AI_COMMAND_HAIR_COLOR },
  { "clothes-color",     JOB_COMMAND, GIMP_AI_COMMAND_RECOLOR, "clothes" },
  { "recolor",           JOB_COMMAND, GIMP_AI_COMMAND_RECOLOR },
  { "lip-color",         JOB_COMMAND, GIMP_AI_COMMAND_LIP_COLOR },
  { "smooth-skin",       JOB_COMMAND, GIMP_AI_COMMAND_SKIN },
  { "less-redness",      JOB_COMMAND, GIMP_AI_COMMAND_REDNESS },
  { "less-shine",        JOB_COMMAND, GIMP_AI_COMMAND_SHINE },
  { "less-dark-circles", JOB_COMMAND, GIMP_AI_COMMAND_DARK_CIRCLES },
  { "brighter-eyes",     JOB_COMMAND, GIMP_AI_COMMAND_EYES },
  { "whiter-teeth",      JOB_COMMAND, GIMP_AI_COMMAND_TEETH },
  { "remove-background", JOB_COMMAND, GIMP_AI_COMMAND_REMOVE_BACKGROUND, "subject" },
  { "blur-background",   JOB_COMMAND, GIMP_AI_COMMAND_BLUR_BACKGROUND,   "subject" },
  { "color-background",  JOB_COMMAND, GIMP_AI_COMMAND_COLOR_BACKGROUND,  "subject" },
  { "erase",             JOB_COMMAND, GIMP_AI_COMMAND_REMOVE },
  { "erase-shadow",      JOB_COMMAND, GIMP_AI_COMMAND_REMOVE_SHADOW },
  { "black-and-white",   JOB_COMMAND, GIMP_AI_COMMAND_BLACK_WHITE },

  { "improve",           JOB_IMPROVE, GIMP_AUTO_EDIT_NATURAL },
  { "improve-people",    JOB_IMPROVE, GIMP_AUTO_EDIT_PEOPLE },
  { "improve-landscape", JOB_IMPROVE, GIMP_AUTO_EDIT_LANDSCAPE },
  { "improve-food",      JOB_IMPROVE, GIMP_AUTO_EDIT_FOOD },
  { "improve-night",     JOB_IMPROVE, GIMP_AUTO_EDIT_NIGHT },
  { "improve-old-photo", JOB_IMPROVE, GIMP_AUTO_EDIT_OLD_PHOTO },
  { "straighten",        JOB_STRAIGHTEN },

  { "smile",          JOB_FACE, GIMP_FACE_REAL_SMILE },
  { "sad",            JOB_FACE, GIMP_FACE_REAL_SAD },
  { "angry",          JOB_FACE, GIMP_FACE_REAL_ANGRY },
  { "surprised",      JOB_FACE, GIMP_FACE_REAL_SURPRISED },
  { "larger-eyes",    JOB_FACE, GIMP_FACE_EYES_SIZE },
  { "face-width",     JOB_FACE, GIMP_FACE_WIDTH },
  { "nose-size",      JOB_FACE, GIMP_FACE_NOSE_SIZE },
  { "fuller-lips",    JOB_FACE, GIMP_FACE_LIPS },
  { "sunglasses",     JOB_FACE, GIMP_FACE_SUNGLASSES },
  { "glasses",        JOB_FACE, GIMP_FACE_GLASSES },
  { "santa-hat",      JOB_FACE, GIMP_FACE_SANTA },
  { "party-hat",      JOB_FACE, GIMP_FACE_PARTY },
  { "cowboy-hat",     JOB_FACE, GIMP_FACE_COWBOY },
  { "top-hat",        JOB_FACE, GIMP_FACE_TOP_HAT },
  { "wizard-hat",     JOB_FACE, GIMP_FACE_WIZARD },
  { "crown",          JOB_FACE, GIMP_FACE_CROWN },
  { "flower-crown",   JOB_FACE, GIMP_FACE_FLOWERS },
  { "cat-ears",       JOB_FACE, GIMP_FACE_CAT },
  { "dog-ears",       JOB_FACE, GIMP_FACE_DOG },
  { "bunny-ears",     JOB_FACE, GIMP_FACE_BUNNY },
  { "reindeer",       JOB_FACE, GIMP_FACE_REINDEER },
  { "pirate",         JOB_FACE, GIMP_FACE_PIRATE },
  { "mustache",       JOB_FACE, GIMP_FACE_MUSTACHE },
  { "beard",          JOB_FACE, GIMP_FACE_BEARD },

  { "look-bright",    JOB_LOOK, GIMP_PHOTO_LOOK_BRIGHT },
  { "look-pastel",    JOB_LOOK, GIMP_PHOTO_LOOK_PASTEL },
  { "look-golden",    JOB_LOOK, GIMP_PHOTO_LOOK_GOLDEN },
  { "look-film",      JOB_LOOK, GIMP_PHOTO_LOOK_FILM },
  { "look-vintage",   JOB_LOOK, GIMP_PHOTO_LOOK_VINTAGE },
  { "look-moody",     JOB_LOOK, GIMP_PHOTO_LOOK_MOODY },
  { "look-cinema",    JOB_LOOK, GIMP_PHOTO_LOOK_CINEMA },
  { "look-summer",    JOB_LOOK, GIMP_PHOTO_LOOK_SUMMER },
  { "look-autumn",    JOB_LOOK, GIMP_PHOTO_LOOK_AUTUMN },
  { "look-winter",    JOB_LOOK, GIMP_PHOTO_LOOK_WINTER },
  { "look-sepia",     JOB_LOOK, GIMP_PHOTO_LOOK_SEPIA },
  { "look-noir",      JOB_LOOK, GIMP_PHOTO_LOOK_NOIR }
};

typedef struct
{
  const gchar *kind;
  const gchar *operation;
  const gchar *icon_name;
  const gchar *title;
} Adjustment;

static const Adjustment adjustments[] =
{
  { "light",    "gimp:light-color",     "gimp-tool-exposure",
    N_("Light and Color") },
  { "hue",      "gegl:hue-chroma",      "gimp-tool-hue-saturation",
    N_("Colors") },
  { "blur",     "gegl:gaussian-blur",   "gimp-tool-blur",
    N_("Blur") },
  { "sharpen",  "gegl:unsharp-mask",    "gimp-effects",
    N_("Sharpen") },
  { "grain",    "gegl:noise-reduction", "gimp-tool-blur",
    N_("Less grain") },
  { "vignette", "gegl:vignette",        "gimp-tool-exposure",
    N_("Dark corners") }
};


/*  private functions  */

static gboolean
fail (GError      **error,
      const gchar  *message)
{
  g_set_error_literal (error, GIMP_ASSISTANT_ERROR, 0, message);

  return FALSE;
}

static gboolean
has_selection (GimpImage *image)
{
  return ! gimp_channel_is_empty (gimp_image_get_mask (image));
}

static void
select_mask (GimpImage   *image,
             GeglBuffer  *mask,
             const gchar *undo_desc)
{
  gimp_channel_select_buffer (gimp_image_get_mask (image), undo_desc, mask,
                              0, 0, GIMP_CHANNEL_OP_REPLACE, FALSE, 0.0, 0.0);
}

/*  The one of the user, see select-subject.c. The window stays alive while this
 *  works, and nobody else may take the image away
 */
static gboolean
select_subject_with_model (GimpImage   *image,
                           const gchar *model,
                           GeglBuffer  *photo,
                           GError     **error)
{
  const GimpSubjectResult *result;
  GimpAsync               *async;
  gint                     percent = 0;
  gboolean                 success = FALSE;

  async = gimp_subject_finder_find_async (photo, NULL, model, FALSE, &percent);

  while (! gimp_waitable_wait_for (GIMP_WAITABLE (async), WAIT_INTERVAL))
    while (g_main_context_iteration (NULL, FALSE));

  if (gimp_async_is_finished (async))
    {
      result = gimp_async_get_result (async);

      if (result->status == GIMP_SUBJECT_FOUND &&
          gegl_buffer_get_width  (photo) == gimp_image_get_width  (image) &&
          gegl_buffer_get_height (photo) == gimp_image_get_height (image))
        {
          select_mask (image, result->mask, C_("undo-type", "Select Subject"));
          gimp_matte_remember (gimp_image_get_mask (image), TRUE, NULL, 0, 0);
          success = TRUE;
        }
      else if (result->status == GIMP_SUBJECT_NO_MEMORY)
        {
          fail (error, "There is not enough free memory to find the subject.");
        }
    }

  if (! success && error && ! *error)
    fail (error, "No clear subject was found. Select it as an object, with a "
                 "box around it.");

  g_object_unref (async);

  return success;
}

/*  Without that model: everyone whose face can be seen, with all they wear  */
static gboolean
select_people (GimpImage  *image,
               GeglBuffer *photo,
               GError    **error)
{
  GeglBuffer *reduced;
  gint        n       = gimp_image_get_n_faces (image);
  gint        largest = gimp_image_get_largest_face (image);
  gboolean    found   = FALSE;
  gint        i;

  if (n == 0 || ! gimp_object_finder_is_available ())
    return fail (error, "The model for Select Subject is not downloaded, and "
                        "there is no face. Select it as an object, with a box "
                        "around it.");

  reduced = gimp_object_finder_reduce (photo);

  for (i = 0; i < n; i++)
    {
      GimpFaceFrame  frame;
      GeglBuffer    *mask;
      gdouble        points[4];

      if (gimp_image_get_face_size (image, i) <
          SMALL_FACE * gimp_image_get_face_size (image, largest))
        continue;

      gimp_face_get_frame (gimp_image_get_face (image, i), &frame);

      /*  the face, and the chest if it is in the photo  */
      points[0] = frame.x;
      points[1] = frame.y;
      points[2] = frame.x;
      points[3] = MIN (gimp_image_get_height (image) - 2.0,
                       frame.y + 3.4 * gimp_image_get_face_size (image, i));

      mask = gimp_object_finder_find (photo, reduced, NULL, points, 2,
                                      GIMP_OBJECT_LARGEST, TRUE);
      if (! mask)
        continue;

      if (found)
        gimp_channel_combine_buffer (gimp_image_get_mask (image), mask,
                                     GIMP_CHANNEL_OP_ADD, 0, 0);
      else
        select_mask (image, mask, C_("undo-type", "Select Subject"));

      found = TRUE;
      g_object_unref (mask);
    }

  g_object_unref (reduced);

  return found || fail (error, "The subject was not found. Select it as an "
                               "object, with a box around it.");
}

static gboolean
select_subject (GimpImage  *image,
                GError    **error)
{
  GeglBuffer *photo   = gimp_image_render_plain_photo (image);
  gchar      *model   = gimp_subject_finder_get_model ();
  gboolean    success;

  if (model && gimp_subject_finder_is_supported ())
    success = select_subject_with_model (image, model, photo, error);
  else
    success = select_people (image, photo, error);

  g_free (model);
  g_object_unref (photo);

  return success;
}

static gboolean
select_object (GimpImage            *image,
               const GeglRectangle  *box,
               GError              **error)
{
  GeglBuffer    *photo;
  GeglBuffer    *reduced;
  GeglBuffer    *mask = NULL;
  GeglRectangle  area = { 0, };

  if (! box ||
      ! gegl_rectangle_intersect (&area, box,
                                  GEGL_RECTANGLE (0, 0,
                                                  gimp_image_get_width  (image),
                                                  gimp_image_get_height (image))))
    return fail (error, "Tell where the object is, with a box around it.");

  if (! gimp_object_finder_is_available ())
    return fail (error, "This version can't find objects.");

  photo   = gimp_image_render_plain_photo (image);
  reduced = gimp_object_finder_reduce (photo);

  if (reduced)
    mask = gimp_object_finder_find (photo, reduced, &area, NULL, 0,
                                    GIMP_OBJECT_WHOLE, TRUE);

  if (mask)
    select_mask (image, mask, C_("undo-type", "Select Object"));

  g_clear_object (&mask);
  g_clear_object (&reduced);
  g_object_unref (photo);

  return has_selection (image) ||
         fail (error, "Nothing was found in this box.");
}

/*  A photo on the wall, or somebody far away, is not meant with "the hair"  */
static gint
get_everyone (GimpImage *image,
              gint       n)
{
  gint    largest = gimp_image_get_largest_face (image);
  gdouble size    = gimp_image_get_face_size (image, largest);
  gint    i;

  for (i = 0; i < n; i++)
    if (i != largest &&
        gimp_image_get_face_size (image, i) > SMALL_FACE * size)
      return GIMP_ALL_FACES;

  return largest;
}

/*  The settings of the page "Adjust", so that somebody can go on from there  */
static void
change_light (GimpImage                  *image,
              const GimpLightColorValues *change)
{
  GimpLightColorValues values = { { 0.0, } };
  gint                 i;

  gimp_image_get_auto_edit (image, NULL, &values);

  for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
    if (change->v[i] != 0.0)
      {
        gdouble limit = gimp_light_color_get_limit (i);

        gimp_image_set_light_value (image, i,
                                    CLAMP (values.v[i] + change->v[i],
                                           - limit, limit),
                                    TRUE);
      }
}

/*  "name=number;...", FALSE if one of them does not exist  */
static gboolean
set_settings (GeglNode     *node,
              const gchar  *settings,
              GError      **error)
{
  gchar    **parts   = g_strsplit (settings, ";", -1);
  gboolean   success = TRUE;
  gint       i;

  for (i = 0; parts[i] && success; i++)
    {
      gchar      *number = strchr (parts[i], '=');
      GParamSpec *pspec;
      GValue      value  = G_VALUE_INIT;
      GValue      real   = G_VALUE_INIT;

      if (! number)
        continue;

      *number++ = '\0';
      pspec     = gegl_node_find_property (node, parts[i]);

      if (! pspec ||
          ! g_value_type_transformable (G_TYPE_DOUBLE, pspec->value_type))
        {
          success = fail (error, "There is no such setting.");
          break;
        }

      g_value_init (&real, G_TYPE_DOUBLE);
      g_value_set_double (&real, g_ascii_strtod (number, NULL));
      g_value_init (&value, pspec->value_type);
      g_value_transform (&real, &value);
      g_param_value_validate (pspec, &value);
      gegl_node_set_property (node, parts[i], &value);

      g_value_unset (&value);
      g_value_unset (&real);
    }

  g_strfreev (parts);

  return success;
}

/*  Returns -2 if there is no such person  */
static gint
get_face (GimpImage  *image,
          gint        person,
          GError    **error)
{
  gint n = gimp_image_get_n_faces (image);

  if (n == 0)
    {
      fail (error, "There is no face of a person in this picture. Animals are "
                   "not found.");
      return -2;
    }

  if (person > n || person < 0)
    {
      g_set_error (error, GIMP_ASSISTANT_ERROR, 0,
                   "Only %d can be seen. The one on the left is 1, 0 is "
                   "everyone.", n);
      return -2;
    }

  return person == 0 ? get_everyone (image, n) : person - 1;
}

static const Job *
find_job (const gchar *name)
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (jobs); i++)
    if (! strcmp (jobs[i].name, name))
      return &jobs[i];

  return NULL;
}

static gchar *
do_command (GimpImage  *image,
            const Job  *job,
            GeglColor  *color,
            gdouble     amount,
            gint        person,
            GError    **error)
{
  GimpAiCommand  command = { job->value, };
  gchar         *message = NULL;
  gint           face    = GIMP_AI_COMMAND_FACE_SELECTED;
  gint           portrait_job;

  command.amount = amount;

  if (color)
    {
      guchar rgb[3];

      gegl_color_get_pixel (color, babl_format ("R'G'B' u8"), rgb);
      command.color = (rgb[0] << 16) | (rgb[1] << 8) | rgb[2];
    }
  else if (strstr (job->name, "color"))
    {
      fail (error, "A color is needed for this.");
      return NULL;
    }

  portrait_job = gimp_ai_command_get_portrait_job (&command);

  if (portrait_job >= 0)
    {
      GimpLayer *old = gimp_image_find_portrait_layer (image, portrait_job);

      face = get_face (image, person, error);
      if (face == -2)
        return NULL;

      /*  "no, green": another color takes the place of the first  */
      if (old && person == 0)
        gimp_image_remove_layer (image, old, TRUE, NULL);
    }

  if (job->needs                                                    &&
      (! has_selection (image) || ! strcmp (job->needs, "clothes")) &&
      gimp_ai_command_get_missing (&command, image)                 &&
      ! gimp_image_assistant_select (image, job->needs, NULL, person, error))
    return NULL;

  if (gimp_ai_command_is_large (&command, image))
    {
      fail (error, "This is too large to repair it from its surroundings. It is "
                   "selected now: tell the person to choose \"Remove from "
                   "Photo\" in the Edit menu.");
      return NULL;
    }

  if (! gimp_ai_command_run_on_face (&command, image, face, &message))
    {
      fail (error, message);
      g_clear_pointer (&message, g_free);
    }

  return message;
}


/*  public functions  */

G_DEFINE_QUARK (gimp-assistant-error-quark, gimp_assistant_error)

gboolean
gimp_image_assistant_select (GimpImage            *image,
                             const gchar          *what,
                             const GeglRectangle  *box,
                             gint                  person,
                             GError              **error)
{
  gboolean success;
  gint     face;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (what != NULL, FALSE);
  g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

  g_object_ref (image);

  if (! strcmp (what, "subject"))
    {
      success = select_subject (image, error);
    }
  else if (! strcmp (what, "object"))
    {
      success = select_object (image, box, error);
    }
  else if (! strcmp (what, "hair") || ! strcmp (what, "clothes"))
    {
      gboolean hair = (what[0] == 'h');

      face = get_face (image, person, error);

      if (face == -2)
        success = FALSE;
      else if (hair)
        success = gimp_image_select_hair (image, face, _("Select hair"));
      else
        success = gimp_image_select_clothes (image, face, _("Select clothes"));

      if (! success && face != -2)
        fail (error, hair ? "No hair was found." : "No clothes were found.");
    }
  else
    {
      success = fail (error, "It must be subject, hair, clothes or object.");
    }

  gimp_image_flush (image);
  g_object_unref (image);

  return success;
}

gchar *
gimp_image_assistant_do (GimpImage    *image,
                         GimpContext  *context,
                         const gchar  *name,
                         GeglColor    *color,
                         gdouble       amount,
                         gint          person,
                         GError      **error)
{
  const Job *job;
  gchar     *message = NULL;
  gint       face;
  gint       i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (name != NULL, NULL);
  g_return_val_if_fail (error == NULL || *error == NULL, NULL);

  job = find_job (name);

  if (! job)
    {
      fail (error, "There is no such job.");
      return NULL;
    }

  g_object_ref (image);
  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC, _("Ask Qwen"));

  switch (job->kind)
    {
    case JOB_COMMAND:
      message = do_command (image, job, color, amount, person, error);
      break;

    case JOB_FACE:
      face = get_face (image, person, error);

      if (face == -2)
        break;

      if (amount < 0.0 && job->value >= GIMP_FACE_N_SHAPES)
        amount = 0.0;

      for (i = 0; i < gimp_image_get_n_known_faces (image); i++)
        if (face == GIMP_ALL_FACES || face == i)
          gimp_image_set_face_effect (image, context, i, job->value,
                                      CLAMP (0.6 * amount, -1.0, 1.0),
                                      TRUE, FALSE);

      gimp_image_finish_face_effects (image);
      message = g_strdup (_("Done."));
      break;

    case JOB_LOOK:
      gimp_image_set_photo_look (image, job->value, _("Look"));
      message = g_strdup (_("Done."));
      break;

    case JOB_IMPROVE:
      {
        GimpLightColorValues values;

        gimp_image_measure_auto_edit (image, job->value, &values);
        gimp_image_set_auto_edit (image, job->value, &values);
        message = g_strdup (_("Done."));
      }
      break;

    case JOB_STRAIGHTEN:
      {
        gdouble angle;

        if (gimp_image_find_tilt (image, &angle))
          {
            gimp_image_straighten (image, context, angle);
            message = g_strdup (_("Done."));
          }
        else
          {
            fail (error, "There is no horizon or wall to go by.");
          }
      }
      break;
    }

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);
  g_object_unref (image);

  return message;
}

gboolean
gimp_image_assistant_adjust (GimpImage    *image,
                             const gchar  *kind,
                             const gchar  *settings,
                             GError      **error)
{
  const Adjustment *adjustment = NULL;
  gboolean          success;
  gint              i;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (kind != NULL, FALSE);
  g_return_val_if_fail (settings != NULL, FALSE);
  g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

  for (i = 0; i < G_N_ELEMENTS (adjustments); i++)
    if (! strcmp (adjustments[i].kind, kind))
      adjustment = &adjustments[i];

  if (! adjustment)
    return fail (error, "There is no such adjustment.");

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               gettext (adjustment->title));

  if (! strcmp (kind, "light") && ! has_selection (image))
    {
      GimpLightColorValues  change;
      GeglNode             *node = gegl_node_new_child (NULL,
                                                        "operation",
                                                        adjustment->operation,
                                                        NULL);

      /*  as they are at the beginning, so only what is told is not zero  */
      success = set_settings (node, settings, error);

      for (i = 0; i < GIMP_LIGHT_N_VALUES; i++)
        gegl_node_get (node, gimp_light_color_get_name (i), &change.v[i], NULL);

      g_object_unref (node);

      if (success)
        change_light (image, &change);
    }
  else
    {
      GimpLayer *layer;
      GimpLayer *photo = gimp_image_get_photo (image);

      gimp_image_make_rgb (image);

      if (photo && ! has_selection (image))
        {
          GList *layers = g_list_prepend (NULL, photo);

          gimp_image_set_selected_layers (image, layers);
          g_list_free (layers);
        }

      layer = gimp_adjustment_layer_add_new (image, gettext (adjustment->title),
                                             adjustment->operation,
                                             adjustment->icon_name);
      success = (layer != NULL);

      if (layer)
        {
          GimpDrawableFilter *filter;

          filter  = gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer));
          success = set_settings (gimp_drawable_filter_get_operation (filter),
                                  settings, error);
          if (success)
            gimp_drawable_filter_apply (filter, NULL);
          else
            gimp_image_remove_layer (image, layer, TRUE, NULL);
        }
    }

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);

  return success;
}

gboolean
gimp_image_assistant_background (GimpImage    *image,
                                 GimpContext  *context,
                                 GimpLayer    *picture,
                                 GError      **error)
{
  GimpLayer *photo;
  gboolean   success = TRUE;

  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), FALSE);
  g_return_val_if_fail (GIMP_IS_LAYER (picture), FALSE);
  g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

  g_object_ref (image);
  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                               C_("undo-type", "Change Background"));

  /*  the photo gets the hole, so that its light can follow what is behind it  */
  if (! gimp_image_photo_is_cut_out (image))
    {
      gchar *message = gimp_image_assistant_do (image, context,
                                                "remove-background", NULL,
                                                1.0, 0, error);
      success = (message != NULL);
      g_free (message);
    }

  if (success)
    {
      gimp_image_replace_background (image, context, picture);

      photo = gimp_image_get_photo (image);

      if (photo && gimp_layer_get_mask (photo))
        gimp_layer_match_light (photo, -1.0);
    }

  gimp_image_undo_group_end (image);
  gimp_image_flush (image);
  g_object_unref (image);

  return success;
}

gchar *
gimp_image_assistant_get_jobs (void)
{
  GString *names = g_string_new (NULL);
  gint     i;

  for (i = 0; i < G_N_ELEMENTS (jobs); i++)
    g_string_append_printf (names, "%s%s", i ? " " : "", jobs[i].name);

  return g_string_free (names, FALSE);
}
