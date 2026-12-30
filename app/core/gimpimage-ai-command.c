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
/* gimpimage-ai-command.c — Does what gimpaicommand.c has understood.
 *
 * exports: see gimpimage-ai-command.h
 * related: app/display/gimpeasyportrait.c — the same jobs, one click for each
 *          app/core/gimpdrawable-retouch.c — repairs from the surroundings
 * rules:   The photo itself is never changed, there is always a layer to delete.
 *          For the background, the selection is what is in front of it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | smart commands | created
 */

#include "config.h"

#include <cairo.h>
#include <gegl.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpcolor/gimpcolor.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "operations/gimpportrait.h"

#include "gimp.h"
#include "gimpadjustmentlayer.h"
#include "gimpchannel.h"
#include "gimpdrawable.h"
#include "gimpdrawable-retouch.h"
#include "gimpdrawablefilter.h"
#include "gimpimage.h"
#include "gimpimage-ai-command.h"
#include "gimpimage-faces.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-undo.h"
#include "gimplayer.h"
#include "gimplayer-new.h"
#include "gimplayermask.h"

#include "gimp-intl.h"


/*  a larger part of the longer side of the photo is for the neural network  */
#define SMALL_SIZE    0.14

/*  what the repair may learn from, around the selection. In its sizes  */
#define PATCH_AROUND  3.0
#define PATCH_MIN     160


/*  For a job on a face: what to do, and what it is called  */
typedef struct
{
  GimpAiCommandType  type;
  gint               job;
  gdouble            opacity;
  const gchar       *icon_name;
  const gchar       *name;
  const gchar       *text;
} FaceJob;

/*  as in Easy Mode, see gimpeasyportrait.c  */
static const FaceJob face_jobs[] =
{
  { GIMP_AI_COMMAND_HAIR_COLOR, GIMP_PORTRAIT_HAIR, 0.9, "gimp-hair",
    N_("Hair color"),
    N_("Only the color of the hair changes, the haircut stays.") },
  { GIMP_AI_COMMAND_LIP_COLOR, GIMP_PORTRAIT_LIPS, 0.7, "gimp-lips",
    N_("Lip color"), N_("Only the color of the lips changes.") },
  { GIMP_AI_COMMAND_SKIN, GIMP_PORTRAIT_SMOOTH_SKIN, 0.7, "gimp-tool-blur",
    N_("Smooth skin"), N_("The skin gets softer, the face stays the same.") },
  { GIMP_AI_COMMAND_REDNESS, GIMP_PORTRAIT_REDNESS, 0.7, "gimp-tool-color-balance",
    N_("Less redness"), N_("Calms red places, the face stays the same.") },
  { GIMP_AI_COMMAND_SHINE, GIMP_PORTRAIT_SHINE, 0.7, "gimp-tool-exposure",
    N_("Less shine"), N_("Like powder, the face stays the same.") },
  { GIMP_AI_COMMAND_DARK_CIRCLES, GIMP_PORTRAIT_DARK_CIRCLES, 0.6, "gimp-visible",
    N_("Fewer dark circles"), N_("Below the eyes, the face stays the same.") },
  { GIMP_AI_COMMAND_EYES, GIMP_PORTRAIT_EYES, 0.7, "gimp-visible",
    N_("Brighter eyes"), N_("Clear and awake, the eyes keep their color.") },
  { GIMP_AI_COMMAND_TEETH, GIMP_PORTRAIT_TEETH, 0.7, "gimp-tooth",
    N_("Whiter teeth"), N_("Takes the yellow away, the smile stays.") }
};

/*  How much 1.0 is  */
static const gdouble light_amounts[GIMP_LIGHT_N_VALUES] =
{
  [GIMP_LIGHT_EXPOSURE]    = 0.6,
  [GIMP_LIGHT_CONTRAST]    = 30.0,
  [GIMP_LIGHT_TEMPERATURE] = 28.0,
  [GIMP_LIGHT_SATURATION]  = 35.0,
  [GIMP_LIGHT_DEHAZE]      = 45.0
};


/*  private functions  */

static const FaceJob *
get_face_job (const GimpAiCommand *command)
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (face_jobs); i++)
    if (face_jobs[i].type == command->type)
      return &face_jobs[i];

  return NULL;
}

static gboolean
has_selection (GimpImage *image)
{
  return ! gimp_channel_is_empty (gimp_image_get_mask (image));
}

static void
select_nothing (GimpImage *image)
{
  if (has_selection (image))
    gimp_channel_clear (gimp_image_get_mask (image), NULL, TRUE);
}

static GeglColor *
get_color (const GimpAiCommand *command)
{
  GeglColor *color = gegl_color_new (NULL);
  guchar     rgb[3];

  rgb[0] = (command->color >> 16) & 0xff;
  rgb[1] = (command->color >> 8)  & 0xff;
  rgb[2] = command->color         & 0xff;

  gegl_color_set_pixel (color, babl_format ("R'G'B' u8"), rgb);

  return color;
}

/*  The one whose head is selected, or everyone. -2 if no face was found  */
static gint
find_face (GimpImage *image)
{
  gint n = gimp_image_get_n_faces (image);
  gint x, y, width, height;
  gint i;

  if (n == 0)
    return -2;

  if (n == 1 || ! has_selection (image) ||
      ! gimp_item_bounds (GIMP_ITEM (gimp_image_get_mask (image)),
                          &x, &y, &width, &height))
    return GIMP_ALL_FACES;

  for (i = 0; i < n; i++)
    {
      GimpFaceFrame frame;

      gimp_face_get_frame (gimp_image_get_face (image, i), &frame);

      if (gegl_rectangle_contains (GEGL_RECTANGLE (x, y, width, height),
                                   GEGL_RECTANGLE (frame.x, frame.y, 1, 1)))
        return i;
    }

  return GIMP_ALL_FACES;
}

/*  A job on a face. Its place comes from the face, or else it is the selection  */
static gboolean
run_face_job (const GimpAiCommand  *command,
              const FaceJob        *job,
              GimpImage            *image,
              gint                  face,
              gchar               **message)
{
  GimpLayer *layer;
  GeglColor *color  = NULL;
  gint       radius = MIN (gimp_image_get_width  (image),
                           gimp_image_get_height (image)) / 90;
  gboolean   found  = FALSE;

  if (face == GIMP_AI_COMMAND_FACE_SELECTED)
    face = find_face (image);

  if (face >= GIMP_ALL_FACES)
    radius = RINT (0.06 * gimp_image_get_face_size (image, MAX (0, face)));

  if (command->type == GIMP_AI_COMMAND_HAIR_COLOR ||
      command->type == GIMP_AI_COMMAND_LIP_COLOR)
    color = get_color (command);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               gettext (job->name));

  if (face >= GIMP_ALL_FACES)
    {
      if (job->job == GIMP_PORTRAIT_HAIR)
        found = gimp_image_select_hair (image, face, gettext (job->name));
      else
        select_nothing (image);
    }

  if (! found && ! has_selection (image) && face < GIMP_ALL_FACES)
    {
      gimp_image_undo_group_end (image);
      g_clear_object (&color);
      *message = g_strdup (_("No face was found. Select the place, then try "
                             "again."));
      return FALSE;
    }

  layer = gimp_image_add_portrait_layer (image, gettext (job->name),
                                         job->icon_name, job->job,
                                         CLAMP (radius, 2, 80), color,
                                         CLAMP (job->opacity *
                                                (0.4 + 0.6 * ABS (command->amount)),
                                                0.1, 1.0));

  if (job->job != GIMP_PORTRAIT_HAIR && face >= GIMP_ALL_FACES)
    found = gimp_image_paint_face_mask (image, layer, face, job->job);

  select_nothing (image);

  gimp_image_undo_group_end (image);
  g_clear_object (&color);

  if (found)
    *message = g_strdup_printf (_("Done: %s. It is a layer, so you can make it "
                                  "paler or delete it."), gettext (job->name));
  else if (face >= GIMP_ALL_FACES && job->job != GIMP_PORTRAIT_HAIR)
    *message = g_strdup (_("Nothing to change was found in the face. Undo it, or "
                           "paint white on the mask of the new layer."));
  else
    *message = g_strdup (_("No face was found, so all of the selection was "
                           "changed."));

  return TRUE;
}

/*  Repairs a copy of what is around the selection, and keeps only the selection
 *  of it. Its light and texture come from the sides.
 */
static gboolean
run_repair (GimpImage  *image,
            gboolean    shadow,
            gchar     **message)
{
  GimpChannel   *selection = gimp_image_get_mask (image);
  GimpLayer     *layer;
  GeglBuffer    *photo;
  GeglRectangle  bounds;
  GeglRectangle  around;
  GeglRectangle  place;
  GeglBufferIterator *iter;
  const Babl    *format;
  const gchar   *name = shadow ? _("Without the shadow") : _("Removed");
  gint           margin;
  gboolean       changed;

  gimp_item_bounds (GIMP_ITEM (selection),
                    &bounds.x, &bounds.y, &bounds.width, &bounds.height);

  margin = MAX (PATCH_MIN, PATCH_AROUND * MAX (bounds.width, bounds.height));
  around = *GEGL_RECTANGLE (bounds.x - margin, bounds.y - margin,
                            bounds.width + 2 * margin, bounds.height + 2 * margin);
  gegl_rectangle_intersect (&around, &around,
                            GEGL_RECTANGLE (0, 0,
                                            gimp_image_get_width  (image),
                                            gimp_image_get_height (image)));

  photo = gimp_image_render_photo (image);

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD, name);

  layer = gimp_layer_new (image, around.width, around.height,
                          gimp_image_get_layer_format (image, TRUE),
                          name, GIMP_OPACITY_OPAQUE,
                          gimp_image_get_default_new_layer_mode (image));
  gegl_buffer_copy (photo, &around, GEGL_ABYSS_NONE,
                    gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                    GEGL_RECTANGLE (0, 0, around.width, around.height));
  g_object_unref (photo);

  gimp_item_set_offset (GIMP_ITEM (layer), around.x, around.y);
  gimp_image_add_layer (image, layer, NULL,
                        gimp_image_get_portrait_index (image), TRUE);

  place    = bounds;
  place.x -= around.x;
  place.y -= around.y;

  if (shadow)
    {
      gint i;

      changed = gimp_drawable_erase_shadow (GIMP_DRAWABLE (layer), NULL, &place,
                                            FALSE, FALSE, NULL);
      /*  what is left of its rim goes away with the next ones  */
      for (i = 0; changed && i < 2; i++)
        gimp_drawable_erase_shadow (GIMP_DRAWABLE (layer), NULL, &place,
                                    TRUE, FALSE, NULL);
    }
  else
    {
      changed = gimp_drawable_inpaint (GIMP_DRAWABLE (layer), NULL, &place,
                                       NULL, 0, 0, TRUE, FALSE, NULL);
    }

  /*  Soft edges are mixed already, so what was selected at all stays opaque  */
  format = babl_format ("R'G'B'A float");
  iter   = gegl_buffer_iterator_new (gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)),
                                     GEGL_RECTANGLE (0, 0, around.width, around.height),
                                     0, format,
                                     GEGL_ACCESS_READWRITE, GEGL_ABYSS_NONE, 2);
  gegl_buffer_iterator_add (iter,
                            gimp_drawable_get_buffer (GIMP_DRAWABLE (selection)),
                            &around, 0, babl_format ("Y float"),
                            GEGL_ACCESS_READ, GEGL_ABYSS_NONE);

  while (gegl_buffer_iterator_next (iter))
    {
      gfloat       *pixel    = iter->items[0].data;
      const gfloat *selected = iter->items[1].data;
      gint          i;

      for (i = 0; i < iter->length; i++)
        if (selected[i] <= 0.0f)
          pixel[4 * i + 3] = 0.0f;
    }

  gimp_item_resize (GIMP_ITEM (layer), gimp_get_user_context (image->gimp),
                    GIMP_FILL_TRANSPARENT,
                    bounds.width, bounds.height, - place.x, - place.y);
  gimp_drawable_update (GIMP_DRAWABLE (layer), 0, 0, -1, -1);

  gimp_image_undo_group_end (image);

  if (! changed)
    {
      gimp_image_undo (image);
      *message = g_strdup (_("There is nothing around it to continue from. "
                             "Select a smaller place."));
      return FALSE;
    }

  *message = g_strdup (_("Done. If a trace of it is left, select a little more "
                         "than the thing itself, also its shadow."));

  return TRUE;
}

static GimpLayer *
add_adjustment (GimpImage   *image,
                const gchar *name,
                const gchar *operation,
                const gchar *icon_name)
{
  /*  above the photo, also after a text was added  */
  GimpLayer *photo = gimp_image_get_photo (image);

  if (photo && ! has_selection (image))
    {
      GList *layers = g_list_prepend (NULL, photo);

      gimp_image_set_selected_layers (image, layers);
      g_list_free (layers);
    }

  return gimp_adjustment_layer_add_new (image, name, operation, icon_name);
}

static GeglNode *
get_node (GimpLayer *layer)
{
  return gimp_drawable_filter_get_operation (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer)));
}

static void
run_adjustment (const GimpAiCommand *command,
                GimpImage           *image)
{
  GimpLayer *layer;
  gdouble    size = MIN (gimp_image_get_width  (image),
                         gimp_image_get_height (image));
  gdouble    amount;

  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                               C_("undo-type", "Add Adjustment Layer"));
  gimp_image_make_rgb (image);

  switch (command->type)
    {
    case GIMP_AI_COMMAND_LIGHT:
      layer  = add_adjustment (image, _("Light and Color"), "gimp:light-color",
                               "gimp-tool-exposure");
      amount = command->amount * light_amounts[command->light];
      gegl_node_set (get_node (layer),
                     gimp_light_color_get_name (command->light), amount, NULL);
      break;

    case GIMP_AI_COMMAND_BLACK_WHITE:
      layer = add_adjustment (image, _("Black and white"), "gimp:light-color",
                              "gimp-tool-desaturate");
      gegl_node_set (get_node (layer), "saturation", -100.0, NULL);
      break;

    case GIMP_AI_COMMAND_BLUR:
      layer  = add_adjustment (image, _("Blur"), "gegl:gaussian-blur",
                               "gimp-tool-blur");
      amount = CLAMP (size * 0.008 * command->amount, 1.0, 60.0);
      gegl_node_set (get_node (layer),
                     "std-dev-x", amount, "std-dev-y", amount, NULL);
      break;

    default:
      layer = add_adjustment (image, _("Sharpen"), "gegl:unsharp-mask",
                              "gimp-effects");
      gegl_node_set (get_node (layer),
                     "std-dev", CLAMP (size / 1200.0, 0.8, 4.0),
                     "scale",   0.8 * command->amount,
                     NULL);
      break;
    }

  gimp_drawable_filter_apply (gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer)),
                              NULL);
  gimp_image_undo_group_end (image);
}


/*  public functions  */

gchar *
gimp_ai_command_describe (const GimpAiCommand *command,
                          GimpImage           *image)
{
  const FaceJob *job;

  g_return_val_if_fail (command != NULL, NULL);

  job = get_face_job (command);

  if (job)
    return g_strdup_printf ("%s: %s", gettext (job->name), gettext (job->text));

  switch (command->type)
    {
    case GIMP_AI_COMMAND_REMOVE:
      if (image && gimp_ai_command_is_large (command, image))
        return g_strdup (_("Remove from Photo: continues what is behind it, "
                           "nothing else is drawn."));
      return g_strdup (_("Repair: continues the wall, the grass or what else is "
                         "around it, with its light. Takes a moment."));

    case GIMP_AI_COMMAND_REMOVE_SHADOW:
      return g_strdup (_("Erase Shadow: what is below the shadow stays, only "
                         "brighter."));

    case GIMP_AI_COMMAND_REMOVE_BACKGROUND:
      return g_strdup (_("Remove the background: what you selected stays."));

    case GIMP_AI_COMMAND_BLUR_BACKGROUND:
      return g_strdup (_("Blur the background: what you selected stays sharp."));

    case GIMP_AI_COMMAND_COLOR_BACKGROUND:
      return g_strdup (_("Another background: one color, what you selected "
                         "stays."));

    case GIMP_AI_COMMAND_RECOLOR:
      return g_strdup (_("Change its color: folds, light and shadows stay."));

    case GIMP_AI_COMMAND_LIGHT:
    case GIMP_AI_COMMAND_BLACK_WHITE:
      return g_strdup (_("Light and color: nothing is drawn anew. It is a layer, "
                         "so you can change it later."));

    case GIMP_AI_COMMAND_BLUR:
      return g_strdup (_("Blur: nothing is drawn anew."));

    case GIMP_AI_COMMAND_SHARPEN:
      return g_strdup (_("Sharpen: clearer edges, nothing is drawn anew."));

    default:
      return NULL;
    }
}

const gchar *
gimp_ai_command_get_missing (const GimpAiCommand *command,
                             GimpImage           *image)
{
  g_return_val_if_fail (command != NULL, NULL);
  g_return_val_if_fail (GIMP_IS_IMAGE (image), NULL);

  if (has_selection (image))
    return NULL;

  switch (command->type)
    {
    case GIMP_AI_COMMAND_REMOVE:
    case GIMP_AI_COMMAND_REMOVE_SHADOW:
      return _("Select what should go, then try again.");

    case GIMP_AI_COMMAND_RECOLOR:
      return _("Select what should get the color, then try again.");

    case GIMP_AI_COMMAND_REMOVE_BACKGROUND:
    case GIMP_AI_COMMAND_COLOR_BACKGROUND:
    case GIMP_AI_COMMAND_BLUR_BACKGROUND:
      if (gimp_image_photo_is_cut_out (image) &&
          command->type != GIMP_AI_COMMAND_REMOVE_BACKGROUND)
        return NULL;

      return _("Select the person or thing in front first, then try again.");

    default:
      return NULL;
    }
}

gboolean
gimp_ai_command_is_large (const GimpAiCommand *command,
                          GimpImage           *image)
{
  gint x, y, width, height;

  g_return_val_if_fail (command != NULL, FALSE);
  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);

  return (command->type == GIMP_AI_COMMAND_REMOVE                         &&
          gimp_item_bounds (GIMP_ITEM (gimp_image_get_mask (image)),
                            &x, &y, &width, &height)                      &&
          MAX (width, height) > SMALL_SIZE *
                                MAX (gimp_image_get_width  (image),
                                     gimp_image_get_height (image)));
}

gboolean
gimp_ai_command_run (const GimpAiCommand  *command,
                     GimpImage            *image,
                     gchar               **message)
{
  return gimp_ai_command_run_on_face (command, image,
                                      GIMP_AI_COMMAND_FACE_SELECTED, message);
}

gint
gimp_ai_command_get_portrait_job (const GimpAiCommand *command)
{
  const FaceJob *job;

  g_return_val_if_fail (command != NULL, -1);

  job = get_face_job (command);

  return job ? job->job : -1;
}

gboolean
gimp_ai_command_run_on_face (const GimpAiCommand  *command,
                             GimpImage            *image,
                             gint                  face,
                             gchar               **message)
{
  const FaceJob *job;
  const gchar   *missing;
  GeglColor     *color;
  GimpLayer     *layer;
  gboolean       success = TRUE;

  g_return_val_if_fail (command != NULL, FALSE);
  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (message != NULL && *message == NULL, FALSE);

  missing = gimp_ai_command_get_missing (command, image);
  if (missing)
    {
      *message = g_strdup (missing);
      return FALSE;
    }

  job = get_face_job (command);

  if (job)
    {
      success = run_face_job (command, job, image, face, message);
      gimp_image_flush (image);
      return success;
    }

  switch (command->type)
    {
    case GIMP_AI_COMMAND_REMOVE:
    case GIMP_AI_COMMAND_REMOVE_SHADOW:
      success = run_repair (image,
                            command->type == GIMP_AI_COMMAND_REMOVE_SHADOW,
                            message);
      break;

    case GIMP_AI_COMMAND_REMOVE_BACKGROUND:
      layer = gimp_image_get_photo (image);

      if (! layer || gimp_layer_get_mask (layer))
        {
          *message = g_strdup (_("The background is removed already."));
          success = FALSE;
          break;
        }

      gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC,
                                   _("Remove the background"));
      if (! gimp_drawable_has_alpha (GIMP_DRAWABLE (layer)))
        gimp_layer_add_alpha (layer);
      gimp_layer_add_mask (layer,
                           gimp_layer_create_mask (layer, GIMP_ADD_MASK_SELECTION,
                                                   NULL),
                           FALSE, TRUE, NULL);
      select_nothing (image);
      gimp_image_undo_group_end (image);
      break;

    case GIMP_AI_COMMAND_BLUR_BACKGROUND:
      gimp_image_blur_background (image,
                                  CLAMP (GIMP_BACKGROUND_BLUR_DEFAULT *
                                         command->amount, 0.1, 1.0));
      break;

    case GIMP_AI_COMMAND_COLOR_BACKGROUND:
      color = get_color (command);
      gimp_image_color_background (image, color);
      g_object_unref (color);
      break;

    case GIMP_AI_COMMAND_RECOLOR:
      gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_LAYER_ADD,
                                   _("Change its color"));
      color = get_color (command);
      layer = gimp_image_add_portrait_layer (image, _("Another color"),
                                             "gimp-clothes", GIMP_PORTRAIT_HAIR,
                                             CLAMP (MIN (gimp_image_get_width (image),
                                                         gimp_image_get_height (image)) / 90,
                                                    2, 80),
                                             color, 1.0);
      gimp_layer_set_photo_job (layer, GIMP_PHOTO_JOB_CLOTHES);
      select_nothing (image);
      g_object_unref (color);
      gimp_image_undo_group_end (image);
      break;

    default:
      run_adjustment (command, image);
      break;
    }

  if (success && ! *message)
    *message = g_strdup (_("Done. It is a layer of its own, so you can change or "
                           "delete it later."));

  gimp_image_flush (image);

  return success;
}
