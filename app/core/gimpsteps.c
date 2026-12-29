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

/* gimpsteps.c — Remembers what is done to a photo, to do it again with others.
 *
 * exports: see gimpsteps.h
 * used_by: see gimpsteps.h
 * related: app/core/gimpimage-photo-jobs.c — the layers of Easy Mode
 * rules:   What changes the photo itself is remembered when it is done, in this
 *          order. What is a layer of its own, like a look, a text or a logo, is
 *          taken from the photo at the end: so it is how it was in the end, and
 *          not how it was on the way there.
 *          What can't be done again is said, by the name of its undo step. Never
 *          leave it out silently.
 *          The file is an XCF with these layers, and the steps in a parasite.
 *          The photo itself is not in it.
 */

#include "config.h"

#include <string.h>

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gegl.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpmath/gimpmath.h"

#include "core-types.h"

#include "operations/gimp-operation-config.h"
#include "operations/gimpoperationsettings.h"
#include "operations/gimpportrait.h"

#include "xcf/xcf.h"

#include "gimp.h"
#include "gimpadjustmentlayer.h"
#include "gimpcontext.h"
#include "gimpdrawable.h"
#include "gimpdrawable-operation.h"
#include "gimpdrawablefilter.h"
#include "gimpgrouplayer.h"
#include "gimpimage.h"
#include "gimpimage-auto-edit.h"
#include "gimpimage-crop.h"
#include "gimpimage-duplicate.h"
#include "gimpimage-faces.h"
#include "gimpimage-id-photo.h"
#include "gimpimage-metadata.h"
#include "gimpimage-petals.h"
#include "gimpimage-photo-jobs.h"
#include "gimpimage-scale.h"
#include "gimpimage-smart-size.h"
#include "gimpimage-undo.h"
#include "gimpimage-undo-push.h"
#include "gimplayer.h"
#include "gimplayermask.h"
#include "gimpsteps.h"
#include "gimpundo.h"
#include "gimpundostack.h"

#include "gimp-intl.h"


#define STEPS_PARASITE "gimpcraft-steps"
#define STATS_SIZE     320


typedef struct
{
  gchar    *kind;           /*  NULL if it can't be done again         */
  gchar    *label;
  gchar    *data;
  GimpUndo *undo;           /*  only to compare, NULL if it is gone    */
  gboolean  placed;         /*  is it known which undo step it is?     */
  gboolean  undone;
} Step;

/*  what is recorded now, there is only one  */
static struct
{
  GimpImage  *image;
  GList      *steps;        /*  of Step                                        */
  GHashTable *known;        /*  layers that are not taken along                */
  GHashTable *own;          /*  those that are                                 */
  gchar      *state;        /*  of these, to see if they have changed          */
  gchar      *pushed;       /*  the undo step for which nothing was told yet   */
  gboolean    told;
  guint       idle_id;
} rec = { NULL, };

static GimpStepsFunc watch_func = NULL;
static gpointer      watch_data = NULL;
static gint          playing    = 0;


static void
step_free (Step *step)
{
  g_free (step->kind);
  g_free (step->label);
  g_free (step->data);
  g_free (step);
}

static void
tell (void)
{
  if (watch_func)
    watch_func (watch_data);
}

/*  "Gaussian _Blur..." is for menus  */
static gchar *
clean_label (const gchar *label)
{
  gchar *clean = gimp_strip_uline (label);

  if (g_str_has_suffix (clean, "..."))
    clean[strlen (clean) - 3] = '\0';
  else if (g_str_has_suffix (clean, "…"))
    clean[strlen (clean) - strlen ("…")] = '\0';

  return clean;
}

static void
add_step (const gchar *kind,
          const gchar *label,
          const gchar *data)
{
  Step *step = g_new0 (Step, 1);

  step->kind  = g_strdup (kind);
  step->label = clean_label (label);
  step->data  = g_strdup (data);

  rec.steps = g_list_append (rec.steps, step);
}

static GeglNode *
get_layer_node (GimpLayer *layer)
{
  GimpDrawableFilter *filter = NULL;

  if (GIMP_IS_ADJUSTMENT_LAYER (layer))
    filter = gimp_adjustment_layer_get_filter (GIMP_ADJUSTMENT_LAYER (layer));

  return filter ? gimp_drawable_filter_get_operation (filter) : NULL;
}

/*  These are made again for every photo, from its own faces and colors  */
static gboolean
is_made_again (GimpLayer *layer)
{
  return (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_LIGHT)    ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_PORTRAIT) ||
          gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_PETALS));
}

/*  These are parts of the photo  */
static gboolean
is_of_photo (GimpLayer *layer)
{
  static const gchar * const jobs[] =
  {
    GIMP_PHOTO_JOB_EDGE, GIMP_PHOTO_JOB_BORDER, GIMP_PHOTO_JOB_FRONT,
    GIMP_PHOTO_JOB_FACES, GIMP_PHOTO_JOB_BETTER_FACE, GIMP_PHOTO_JOB_CLOTHES,
    GIMP_PHOTO_JOB_COLOR_POP, GIMP_PHOTO_JOB_BACKGROUND, GIMP_PHOTO_JOB_MATCH,
    GIMP_PHOTO_JOB_DRAWING
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (jobs); i++)
    if (gimp_layer_has_photo_job (layer, jobs[i]))
      return TRUE;

  return FALSE;
}

/*  Pixels as large as the picture were made from this photo, or painted  */
static gboolean
is_new_photo (GimpLayer *layer)
{
  return (G_TYPE_FROM_INSTANCE (layer) == GIMP_TYPE_LAYER    &&
          ! gimp_layer_has_photo_job (layer, NULL)           &&
          gimp_item_get_width  (GIMP_ITEM (layer)) >=
          gimp_image_get_width  (rec.image) * 0.95           &&
          gimp_item_get_height (GIMP_ITEM (layer)) >=
          gimp_image_get_height (rec.image) * 0.95);
}

static gchar *
get_state (void)
{
  GString *state = g_string_new (NULL);
  GList   *list;

  for (list = gimp_image_get_layer_iter (rec.image); list; list = g_list_next (list))
    if (g_hash_table_contains (rec.own, list->data))
      {
        GeglNode *node = get_layer_node (list->data);

        g_string_append_printf (state, "%p %s %g %d\n", list->data,
                                gimp_object_get_name (list->data),
                                gimp_layer_get_opacity (list->data),
                                gimp_layer_get_mode (list->data));

        if (node)
          {
            const gchar  *operation = gegl_node_get_operation (node);
            GParamSpec  **pspecs;
            guint         n;
            guint         i;

            pspecs = gegl_operation_list_properties (operation, &n);

            for (i = 0; i < n; i++)
              {
                GValue  value = G_VALUE_INIT;
                gchar  *text;

                g_value_init (&value, pspecs[i]->value_type);
                gegl_node_get_property (node, pspecs[i]->name, &value);
                text = g_strdup_value_contents (&value);
                g_string_append (state, text);
                g_free (text);
                g_value_unset (&value);
              }

            g_free (pspecs);
          }
      }

  return g_string_free (state, FALSE);
}

/*  Is it only about a layer that is taken along anyway?  */
static gboolean
is_about_own_layer (void)
{
  GList *layers = gimp_image_get_selected_layers (rec.image);
  GList *list;

  for (list = layers; list; list = g_list_next (list))
    if (! g_hash_table_contains (rec.own, list->data))
      return FALSE;

  return layers != NULL;
}

/*  Everything that belongs to the last thing that was done is there now  */
static gboolean
look_at_it (gpointer data)
{
  gboolean  added = FALSE;
  GimpUndo *top;
  gchar    *state;
  GList    *list;

  rec.idle_id = 0;

  if (! rec.image)
    return G_SOURCE_REMOVE;

  for (list = gimp_image_get_layer_iter (rec.image); list; list = g_list_next (list))
    if (! g_hash_table_contains (rec.known, list->data) &&
        ! g_hash_table_contains (rec.own,   list->data))
      {
        /*  a step makes its layers again itself  */
        if (rec.told || is_of_photo (list->data) || is_new_photo (list->data))
          {
            g_hash_table_add (rec.known, g_object_ref (list->data));
          }
        else
          {
            g_hash_table_add (rec.own, g_object_ref (list->data));
            added = TRUE;
          }
      }

  state = get_state ();

  if (rec.pushed && ! rec.told && ! added &&
      ! g_strcmp0 (state, rec.state) && ! is_about_own_layer ())
    add_step (NULL, rec.pushed, NULL);

  g_free (rec.state);
  rec.state = state;

  top = gimp_undo_stack_peek (gimp_image_get_undo_stack (rec.image));
  for (list = rec.steps; list; list = g_list_next (list))
    {
      Step *step = list->data;

      if (! step->placed)
        step->undo = top;
      step->placed = TRUE;
    }

  g_clear_pointer (&rec.pushed, g_free);
  rec.told = FALSE;

  tell ();

  return G_SOURCE_REMOVE;
}

static void
look_soon (void)
{
  if (! rec.idle_id)
    rec.idle_id = g_idle_add (look_at_it, NULL);
}

static void
undo_event (GimpImage     *image,
            GimpUndoEvent  event,
            GimpUndo      *undo)
{
  GList *list;
  GList *next;

  if (playing)
    return;

  switch (event)
    {
    case GIMP_UNDO_EVENT_UNDO_PUSHED:
      g_free (rec.pushed);
      rec.pushed = g_strdup (gimp_object_get_name (undo));
      look_soon ();
      break;

    case GIMP_UNDO_EVENT_UNDO:
    case GIMP_UNDO_EVENT_REDO:
      for (list = rec.steps; list; list = g_list_next (list))
        {
          Step *step = list->data;

          if (step->undo == undo)
            step->undone = (event == GIMP_UNDO_EVENT_UNDO);
        }
      look_soon ();
      break;

    case GIMP_UNDO_EVENT_UNDO_EXPIRED:
      for (list = rec.steps; list; list = g_list_next (list))
        {
          Step *step = list->data;

          if (step->undo == undo)
            step->undo = NULL;
        }
      break;

    case GIMP_UNDO_EVENT_REDO_EXPIRED:
      for (list = rec.steps; list; list = next)
        {
          Step *step = list->data;

          next = g_list_next (list);

          if (step->undone && step->undo == undo)
            {
              rec.steps = g_list_delete_link (rec.steps, list);
              step_free (step);
            }
        }
      break;

    default:
      break;
    }
}

static void
clear (void)
{
  if (rec.image)
    g_signal_handlers_disconnect_by_func (rec.image, undo_event, NULL);

  g_clear_handle_id (&rec.idle_id, g_source_remove);
  g_clear_weak_pointer (&rec.image);
  g_list_free_full (rec.steps, (GDestroyNotify) step_free);
  g_clear_pointer (&rec.known, g_hash_table_unref);
  g_clear_pointer (&rec.own,   g_hash_table_unref);
  g_clear_pointer (&rec.state,  g_free);
  g_clear_pointer (&rec.pushed, g_free);
  memset (&rec, 0, sizeof (rec));
}

static void
image_closed (GimpImage *image)
{
  if (rec.image == image)
    {
      clear ();
      tell ();
    }
}


/*  public functions: to record  */

void
gimp_steps_start (GimpImage *image)
{
  GList *list;

  g_return_if_fail (GIMP_IS_IMAGE (image));

  clear ();

  g_set_weak_pointer (&rec.image, image);
  /*  a removed layer must not lend its address to a new one  */
  rec.known = g_hash_table_new_full (NULL, NULL, g_object_unref, NULL);
  rec.own   = g_hash_table_new_full (NULL, NULL, g_object_unref, NULL);
  rec.state = g_strdup ("");

  for (list = gimp_image_get_layer_iter (image); list; list = g_list_next (list))
    g_hash_table_add (rec.known, g_object_ref (list->data));

  g_signal_connect (image, "undo-event",
                    G_CALLBACK (undo_event),
                    NULL);
  g_signal_handlers_disconnect_by_func (image, image_closed, NULL);
  g_signal_connect (image, "disconnect",
                    G_CALLBACK (image_closed),
                    NULL);

  tell ();
}

void
gimp_steps_watch (GimpStepsFunc func,
                  gpointer      data)
{
  watch_func = func;
  watch_data = data;
}

GimpImage *
gimp_steps_get_image (void)
{
  return rec.image;
}

GList *
gimp_steps_list (void)
{
  GList *result = NULL;
  GList *list;

  if (! rec.image)
    return NULL;

  for (list = rec.steps; list; list = g_list_next (list))
    {
      Step *step = list->data;

      if (! step->undone)
        {
          GimpStepInfo *info = g_new0 (GimpStepInfo, 1);

          info->label    = g_strdup (step->label);
          info->repeated = step->kind != NULL;
          result = g_list_prepend (result, info);
        }
    }

  for (list = g_list_last (gimp_image_get_layer_iter (rec.image));
       list;
       list = g_list_previous (list))
    if (g_hash_table_contains (rec.own, list->data))
      {
        GimpStepInfo *info = g_new0 (GimpStepInfo, 1);

        info->label    = g_strdup (gimp_object_get_name (list->data));
        info->repeated = TRUE;
        result = g_list_prepend (result, info);
      }

  return g_list_reverse (result);
}

void
gimp_step_info_free (GimpStepInfo *info)
{
  g_free (info->label);
  g_free (info);
}

void
gimp_steps_cancel (void)
{
  clear ();
  tell ();
}

gboolean
gimp_steps_stop (GFile   *file,
                 GError **error)
{
  GimpImage     *copy;
  GimpParasite  *parasite;
  GKeyFile      *steps;
  GFile         *folder;
  GOutputStream *output;
  GList         *mine;
  GList         *theirs;
  GList         *list;
  GList         *list2;
  gchar         *text;
  gchar         *group;
  gboolean       success = FALSE;
  gint           n       = 0;

  g_return_val_if_fail (G_IS_FILE (file), FALSE);
  g_return_val_if_fail (rec.image != NULL, FALSE);

  g_clear_handle_id (&rec.idle_id, g_source_remove);
  look_at_it (NULL);

  /*  the layers which are taken along, without the photo  */
  copy = gimp_image_duplicate (rec.image);
  gimp_image_undo_disable (copy);
  gimp_image_set_metadata (copy, NULL, FALSE);

  mine   = g_list_copy (gimp_image_get_layer_iter (rec.image));
  theirs = g_list_copy (gimp_image_get_layer_iter (copy));

  for (list = mine, list2 = theirs;
       list && list2;
       list = g_list_next (list), list2 = g_list_next (list2))
    if (! g_hash_table_contains (rec.own, list->data))
      gimp_image_remove_layer (copy, list2->data, FALSE, NULL);

  g_list_free (mine);
  g_list_free (theirs);

  steps = g_key_file_new ();

  for (list = rec.steps; list; list = g_list_next (list))
    {
      Step *step = list->data;

      if (! step->kind || step->undone)
        continue;

      group = g_strdup_printf ("step-%03d", n++);
      g_key_file_set_string (steps, group, "kind",  step->kind);
      g_key_file_set_string (steps, group, "label", step->label);
      g_key_file_set_string (steps, group, "data",  step->data);
      g_free (group);
    }

  text = g_key_file_to_data (steps, NULL, NULL);
  parasite = gimp_parasite_new (STEPS_PARASITE, GIMP_PARASITE_PERSISTENT,
                                strlen (text) + 1, text);
  gimp_image_parasite_attach (copy, parasite, FALSE);
  gimp_parasite_free (parasite);
  g_key_file_unref (steps);
  g_free (text);

  folder = g_file_get_parent (file);
  g_file_make_directory_with_parents (folder, NULL, NULL);
  g_object_unref (folder);

  output = G_OUTPUT_STREAM (g_file_replace (file, NULL, FALSE,
                                            G_FILE_CREATE_NONE, NULL, error));
  if (output)
    {
      success = xcf_save_stream (copy->gimp, copy, output, file, NULL, error);
      g_object_unref (output);
    }

  g_object_unref (copy);

  clear ();
  tell ();

  return success;
}

void
gimp_steps_record (GimpImage   *image,
                   const gchar *kind,
                   const gchar *label,
                   const gchar *format,
                   ...)
{
  gchar   *data;
  va_list  args;

  if (! rec.image || rec.image != image || playing)
    return;

  va_start (args, format);
  data = g_strdup_vprintf (format, args);
  va_end (args);

  add_step (kind, label, data);
  g_free (data);

  rec.told = TRUE;
  g_clear_pointer (&rec.pushed, g_free);
  look_soon ();
}

void
gimp_steps_record_action (Gimp        *gimp,
                          const gchar *name,
                          const gchar *label)
{
  static const gchar * const not_again[] =
  {
    /*  windows, or what came from somewhere else  */
    "python-fu-", "plug-in-", "script-fu-", "file-", "edit-paste", "edit-named",
    "edit-ai", "edit-undo", "edit-redo", "edit-strong", "tools-", "context-",
    /*  adjustment layers and texts are taken along as layers  */
    "layers-adjustment-", "layers-new", "layers-make-editable", "layers-text-",
    "select-subject"
  };
  gint i;

  if (! rec.image || playing ||
      gimp_context_get_image (gimp_get_user_context (gimp)) != rec.image)
    return;

  /*  it has changed nothing, or only opened a window  */
  if (! rec.pushed || rec.told)
    return;

  for (i = 0; i < G_N_ELEMENTS (not_again); i++)
    if (g_str_has_prefix (name, not_again[i]))
      return;

  /*  for example the shadow of a text  */
  if (g_str_has_prefix (name, "image-") || ! is_about_own_layer ())
    gimp_steps_record (rec.image, GIMP_STEP_ACTION, label, "%s", name);
}

void
gimp_steps_record_filter (GimpDrawable *drawable,
                          const gchar  *label,
                          const gchar  *operation,
                          GObject      *config,
                          gboolean      non_destructive)
{
  GimpImage *image = gimp_item_get_image (GIMP_ITEM (drawable));
  gchar     *text;

  if (! rec.image || rec.image != image || playing || ! config)
    return;

  if (! GIMP_IS_LAYER (drawable) || g_hash_table_contains (rec.own, drawable))
    return;

  text = gimp_config_serialize_to_string (GIMP_CONFIG (config), NULL);
  gimp_steps_record (image, GIMP_STEP_FILTER, label, "%s\n%d\n%s",
                     operation, non_destructive, text);
  g_free (text);
}

/*  How large it is and where, so that it fits to photos of any size. The shape
 *  stays.
 */
void
gimp_steps_record_crop (GimpImage *image,
                        gdouble    x,
                        gdouble    y,
                        gdouble    width,
                        gdouble    height)
{
  gdouble image_width  = gimp_image_get_width  (image);
  gdouble image_height = gimp_image_get_height (image);
  gdouble largest      = MIN (image_width, image_height * width / height);
  gdouble values[4];
  gchar   text[4][G_ASCII_DTOSTR_BUF_SIZE];
  gint    i;

  values[0] = width / height;
  values[1] = MIN (1.0, width / largest);
  values[2] = image_width  - width  >= 1.0 ? x / (image_width  - width)  : 0.5;
  values[3] = image_height - height >= 1.0 ? y / (image_height - height) : 0.5;

  for (i = 0; i < 4; i++)
    g_ascii_dtostr (text[i], G_ASCII_DTOSTR_BUF_SIZE, values[i]);

  gimp_steps_record (image, GIMP_STEP_CROP, _("Crop"), "%s %s %s %s",
                     text[0], text[1], text[2], text[3]);
}

GFile *
gimp_steps_get_folder (void)
{
  return gimp_directory_file ("steps", NULL);
}


/*  to do it again  */

static GimpImage *
load (Gimp      *gimp,
      GFile     *file,
      GKeyFile **steps,
      GError   **error)
{
  const GimpParasite *parasite = NULL;
  GInputStream       *input;
  GimpImage          *image;

  input = G_INPUT_STREAM (g_file_read (file, NULL, error));
  if (! input)
    return NULL;

  image = xcf_load_stream (gimp, input, file, NULL, error);
  g_object_unref (input);

  if (! image)
    return NULL;

  gimp_image_undo_disable (image);

  *steps   = g_key_file_new ();
  parasite = gimp_image_parasite_find (image, STEPS_PARASITE);

  if (parasite)
    {
      guint32      size;
      const gchar *text = gimp_parasite_get_data (parasite, &size);

      if (size > 1)
        g_key_file_load_from_data (*steps, text, size - 1, G_KEY_FILE_NONE, NULL);
    }

  return image;
}

static void
play_filter (Gimp         *gimp,
             GimpDrawable *drawable,
             const gchar  *label,
             const gchar  *data)
{
  gchar   **parts = g_strsplit (data, "\n", 3);
  GObject  *config;

  if (g_strv_length (parts) == 3 && gegl_has_operation (parts[0]))
    {
      config = g_object_new (gimp_operation_config_get_type (gimp, parts[0], NULL,
                                                             GIMP_TYPE_OPERATION_SETTINGS),
                             NULL);

      if (gimp_config_deserialize_string (GIMP_CONFIG (config), parts[2], -1,
                                          NULL, NULL))
        {
          if (atoi (parts[1]))
            {
              GimpDrawableFilter *filter;
              GeglNode           *node;

              node = gegl_node_new_child (NULL, "operation", parts[0], NULL);
              gimp_operation_config_sync_node (config, node);
              filter = gimp_drawable_filter_new (drawable, label, node, NULL);
              gimp_operation_settings_sync_drawable_filter (GIMP_OPERATION_SETTINGS (config),
                                                            filter);
              gimp_drawable_filter_apply (filter, NULL);
              gimp_drawable_filter_layer_mask_freeze (filter);
              gimp_drawable_filter_commit (filter, TRUE, NULL, FALSE);
              gimp_image_undo_push_filter_add (gimp_item_get_image (GIMP_ITEM (drawable)),
                                               label, drawable, filter);
              g_object_unref (filter);
              g_object_unref (node);
            }
          else
            {
              gimp_drawable_apply_operation_by_name (drawable, NULL, label,
                                                     parts[0], config);
            }
        }

      g_object_unref (config);
    }

  g_strfreev (parts);
}

static void
play_crop (GimpImage   *image,
           GimpContext *context,
           const gchar *data)
{
  gchar   **parts        = g_strsplit (data, " ", 4);
  gint      image_width  = gimp_image_get_width  (image);
  gint      image_height = gimp_image_get_height (image);

  if (g_strv_length (parts) == 4)
    {
      gdouble shape  = g_ascii_strtod (parts[0], NULL);
      gdouble width  = (MIN (image_width, image_height * shape) *
                        g_ascii_strtod (parts[1], NULL));
      gint    w      = CLAMP ((gint) RINT (width),         1, image_width);
      gint    h      = CLAMP ((gint) RINT (width / shape), 1, image_height);
      gint    x      = RINT ((image_width  - w) * g_ascii_strtod (parts[2], NULL));
      gint    y      = RINT ((image_height - h) * g_ascii_strtod (parts[3], NULL));

      gimp_image_crop (image, context, GIMP_FILL_TRANSPARENT,
                       CLAMP (x, 0, image_width  - w),
                       CLAMP (y, 0, image_height - h), w, h, TRUE);
    }

  g_strfreev (parts);
}

static void
play_step (Gimp        *gimp,
           GimpImage   *image,
           GimpContext *context,
           const gchar *kind,
           const gchar *label,
           const gchar *data)
{
  gint a = 0;
  gint b = 0;

  sscanf (data, "%d %d", &a, &b);

  if (! strcmp (kind, GIMP_STEP_ACTION))
    {
      GAction *action = g_action_map_lookup_action (G_ACTION_MAP (gimp->app), data);

      /*  some look at what is there now, before they allow it  */
      gimp_image_flush (image);

      if (action)
        g_action_activate (action, NULL);
    }
  else if (! strcmp (kind, GIMP_STEP_FILTER))
    {
      GList *layers = g_list_copy (gimp_image_get_selected_layers (image));
      GList *list;

      for (list = layers; list; list = g_list_next (list))
        play_filter (gimp, list->data, label, data);

      g_list_free (layers);
    }
  else if (! strcmp (kind, GIMP_STEP_CROP))
    {
      play_crop (image, context, data);
    }
  else if (! strcmp (kind, GIMP_STEP_SCALE) && a > 0 && b >= 0)
    {
      gint width  = gimp_image_get_width  (image);
      gint height = gimp_image_get_height (image);

      /*  only the longer side was told, the shape stays  */
      if (b == 0)
        {
          gdouble scale = (gdouble) a / MAX (width, height);

          a = MAX (1, (gint) RINT (width  * scale));
          b = MAX (1, (gint) RINT (height * scale));
        }

      if (a != width || b != height)
        gimp_image_scale (image, a, b, GIMP_INTERPOLATION_NOHALO, NULL);
    }
  else if (! strcmp (kind, GIMP_STEP_SMART_SIZE) && a > 0 && b > 0)
    {
      gimp_image_smart_size (image, context, a, b);
    }
  else if (! strcmp (kind, GIMP_STEP_SMART_SHAPE) && a > 0 && b > 0)
    {
      gimp_image_smart_shape (image, context, a, b);
    }
  else if (! strcmp (kind, GIMP_STEP_SHAPE) && a > 0 && b > 0)
    {
      gimp_image_fit_shape (image, context, a, b);
    }
  else if (! strcmp (kind, GIMP_STEP_BORDER))
    {
      gimp_image_add_border (image, context, a);
    }
  else if (! strcmp (kind, GIMP_STEP_ID_PHOTO) &&
           a >= 0 && a < GIMP_ID_PHOTO_N_SIZES)
    {
      gimp_image_make_id_photo (image, context, a);
    }
  else if (! strcmp (kind, GIMP_STEP_STRAIGHTEN))
    {
      gdouble angle;

      if (gimp_image_find_tilt (image, &angle))
        gimp_image_straighten (image, context, angle);
    }
}

/*  The light of this photo, and not that of the other one  */
static void
play_light (GimpImage *image,
            GimpImage *source)
{
  GimpLightColorValues  values;
  GimpLayer            *layer;
  GimpLayer            *added;
  gint                  edit;

  layer = gimp_image_get_auto_edit (source, &edit, &values);
  if (! layer)
    return;

  if (edit >= 0 && edit < GIMP_AUTO_EDIT_N)
    {
      GimpPhotoStats  stats;
      GeglBuffer     *photo  = gimp_image_render_plain_photo (image);
      gint            width  = gegl_buffer_get_width  (photo);
      gint            height = gegl_buffer_get_height (photo);
      gdouble         scale  = MIN (1.0, (gdouble) STATS_SIZE / MAX (width, height));
      gint            w      = MAX (1, (gint) (width  * scale));
      gint            h      = MAX (1, (gint) (height * scale));
      gfloat         *pixels = g_new (gfloat, w * h * 4);

      gegl_buffer_get (photo, GEGL_RECTANGLE (0, 0, w, h), scale,
                       babl_format ("R'G'B'A float"), pixels,
                       GEGL_AUTO_ROWSTRIDE,
                       GEGL_ABYSS_CLAMP | GEGL_BUFFER_FILTER_BOX);
      gimp_photo_stats_get (pixels, w * h, &stats);
      gimp_auto_edit_get_values (edit, &stats, &values);

      g_free (pixels);
      g_object_unref (photo);
    }

  added = gimp_image_set_auto_edit (image, edit, &values);
  if (added)
    gimp_layer_set_opacity (added, gimp_layer_get_opacity (layer), TRUE);
}

static void
play_portrait (GimpImage *image,
               GimpLayer *layer)
{
  GeglNode  *node  = get_layer_node (layer);
  GeglColor *color = NULL;
  GimpLayer *added;
  gchar     *icon  = NULL;
  gint       job;
  gint       radius;

  if (! node || gimp_image_get_n_faces (image) < 1)
    return;

  gegl_node_get (node, "job", &job, "color", &color, NULL);
  g_object_get (layer, "icon-name", &icon, NULL);

  radius = RINT (0.06 * gimp_image_get_face_size (image, 0));

  if (job == GIMP_PORTRAIT_FOUNDATION)
    {
      g_clear_object (&color);
      color = gimp_image_get_neck_color (image, gimp_image_get_largest_face (image));
      if (! color)
        color = gegl_color_new ("black");
    }

  added = gimp_image_add_portrait_layer (image, gimp_object_get_name (layer),
                                         icon, job, CLAMP (radius, 2, 80), color,
                                         gimp_layer_get_opacity (layer));

  /*  no teeth can be seen, for example  */
  if (! gimp_image_paint_face_mask (image, added, GIMP_ALL_FACES, job))
    gimp_image_remove_layer (image, added, TRUE, NULL);

  g_clear_object (&color);
  g_free (icon);
}

/*  A name in the corner stays in the corner, also if the photo has another shape */
static gdouble
get_place (gdouble position,
           gdouble size,
           gdouble old_length,
           gdouble new_length,
           gdouble scale)
{
  gdouble middle = position + size / 2.0;

  if (middle < old_length / 3.0)
    return position * scale;

  if (middle > old_length * 2.0 / 3.0)
    return new_length - (old_length - position) * scale;

  return middle / old_length * new_length - size * scale / 2.0;
}

static void
play_layer (GimpImage *image,
            GimpImage *source,
            GimpLayer *layer)
{
  GimpItem *item;
  gdouble   old_width  = gimp_image_get_width  (source);
  gdouble   old_height = gimp_image_get_height (source);
  gdouble   new_width  = gimp_image_get_width  (image);
  gdouble   new_height = gimp_image_get_height (image);
  gdouble   scale;
  gchar    *icon       = NULL;
  gint      x, y;
  gint      width, height;

  /*  there is only one of these  */
  if (gimp_layer_has_photo_job (layer, GIMP_PHOTO_JOB_LOOK))
    gimp_image_set_photo_look (image, -1, NULL);

  item = gimp_item_convert (GIMP_ITEM (layer), image, G_TYPE_FROM_INSTANCE (layer));
  if (! item)
    return;

  /*  a copy is called "... copy", and has the icon of its kind  */
  gimp_object_set_name (GIMP_OBJECT (item), gimp_object_get_name (layer));
  g_object_get (layer, "icon-name", &icon, NULL);
  gimp_viewable_set_icon_name (GIMP_VIEWABLE (item), icon);
  g_free (icon);

  gimp_image_add_layer (image, GIMP_LAYER (item), NULL, 0, TRUE);

  gimp_item_get_offset (item, &x, &y);
  width  = gimp_item_get_width  (item);
  height = gimp_item_get_height (item);

  if (width >= old_width * 0.95 && height >= old_height * 0.95)
    {
      gint x1 = RINT (x * new_width  / old_width);
      gint y1 = RINT (y * new_height / old_height);
      gint w  = MAX (1, (gint) RINT (width  * new_width  / old_width));
      gint h  = MAX (1, (gint) RINT (height * new_height / old_height));

      if (w != width || h != height)
        gimp_item_scale (item, w, h, x1, y1, GIMP_INTERPOLATION_NOHALO, NULL);
      return;
    }

  scale = MIN (new_width / old_width, new_height / old_height);

  /*  the same name on a portrait, as large as on a landscape  */
  if ((new_width > new_height) != (old_width > old_height))
    scale = MIN (new_width, new_height) / MIN (old_width, old_height);
  scale = MIN (scale, new_width / MAX (1, width));

  if (fabs (scale - 1.0) > 0.002)
    gimp_item_scale (item,
                     MAX (1, (gint) RINT (width  * scale)),
                     MAX (1, (gint) RINT (height * scale)),
                     (gint) RINT (get_place (x, width,  old_width,  new_width,  scale)),
                     (gint) RINT (get_place (y, height, old_height, new_height, scale)),
                     GIMP_INTERPOLATION_NOHALO, NULL);
  else
    gimp_item_translate (item,
                         RINT (get_place (x, width,  old_width,  new_width,  1.0)) - x,
                         RINT (get_place (y, height, old_height, new_height, 1.0)) - y,
                         TRUE);
}

static void
select_photo (GimpImage *image)
{
  GimpLayer *photo = gimp_image_get_photo (image);

  if (photo)
    {
      GList *list = g_list_prepend (NULL, photo);

      gimp_image_set_selected_layers (image, list);
      g_list_free (list);
    }
}

gchar *
gimp_steps_describe (Gimp  *gimp,
                     GFile *file)
{
  GimpImage  *image;
  GKeyFile   *steps = NULL;
  GString    *text;
  GList      *list;
  gchar     **groups;
  gint        i;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), NULL);
  g_return_val_if_fail (G_IS_FILE (file), NULL);

  image = load (gimp, file, &steps, NULL);
  if (! image)
    return NULL;

  text   = g_string_new (NULL);
  groups = g_key_file_get_groups (steps, NULL);

  for (i = 0; groups[i]; i++)
    {
      gchar *label = g_key_file_get_string (steps, groups[i], "label", NULL);

      if (label)
        g_string_append_printf (text, "%s%s", text->len ? ", " : "", label);
      g_free (label);
    }

  for (list = g_list_last (gimp_image_get_layer_iter (image));
       list;
       list = g_list_previous (list))
    g_string_append_printf (text, "%s%s", text->len ? ", " : "",
                            gimp_object_get_name (list->data));

  g_strfreev (groups);
  g_key_file_unref (steps);
  g_object_unref (image);

  return g_string_free (text, FALSE);
}

gboolean
gimp_steps_need_display (Gimp  *gimp,
                         GFile *file)
{
  GimpImage  *image;
  GKeyFile   *steps  = NULL;
  gchar     **groups;
  gboolean    result = FALSE;
  gint        i;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), FALSE);
  g_return_val_if_fail (G_IS_FILE (file), FALSE);

  image = load (gimp, file, &steps, NULL);
  if (! image)
    return FALSE;

  groups = g_key_file_get_groups (steps, NULL);

  for (i = 0; groups[i] && ! result; i++)
    {
      gchar *kind = g_key_file_get_string (steps, groups[i], "kind", NULL);

      result = ! g_strcmp0 (kind, GIMP_STEP_ACTION);
      g_free (kind);
    }

  g_strfreev (groups);
  g_key_file_unref (steps);
  g_object_unref (image);

  return result;
}

gboolean
gimp_steps_play (Gimp         *gimp,
                 GFile        *file,
                 GimpImage    *image,
                 GimpContext  *context,
                 GError      **error)
{
  GimpImage  *source;
  GKeyFile   *steps = NULL;
  GList      *layers;
  GList      *list;
  gchar     **groups;
  gchar      *name;
  gint        i;

  g_return_val_if_fail (GIMP_IS_GIMP (gimp), FALSE);
  g_return_val_if_fail (G_IS_FILE (file), FALSE);
  g_return_val_if_fail (GIMP_IS_IMAGE (image), FALSE);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), FALSE);

  source = load (gimp, file, &steps, error);
  if (! source)
    return FALSE;

  playing++;

  name = g_path_get_basename (gimp_file_get_utf8_name (file));
  if (g_str_has_suffix (name, ".xcf"))
    name[strlen (name) - 4] = '\0';
  gimp_image_undo_group_start (image, GIMP_UNDO_GROUP_MISC, name);
  g_free (name);

  gimp_image_make_rgb (image);
  select_photo (image);

  groups = g_key_file_get_groups (steps, NULL);

  for (i = 0; groups[i]; i++)
    {
      gchar *kind  = g_key_file_get_string (steps, groups[i], "kind",  NULL);
      gchar *label = g_key_file_get_string (steps, groups[i], "label", NULL);
      gchar *data  = g_key_file_get_string (steps, groups[i], "data",  NULL);

      if (kind && label && data)
        play_step (gimp, image, context, kind, label, data);

      g_free (kind);
      g_free (label);
      g_free (data);
    }

  g_strfreev (groups);
  g_key_file_unref (steps);

  /*  from the lowest one up  */
  layers = g_list_reverse (g_list_copy (gimp_image_get_layer_iter (source)));

  play_light (image, source);

  for (list = layers; list; list = g_list_next (list))
    if (gimp_layer_has_photo_job (list->data, GIMP_PHOTO_JOB_PORTRAIT))
      play_portrait (image, list->data);

  for (list = layers; list; list = g_list_next (list))
    if (! is_made_again (list->data))
      play_layer (image, source, list->data);

  for (i = 0; i < GIMP_PETALS_N_KINDS; i++)
    {
      GimpLayer *petals = gimp_image_find_petals (source, i);

      if (petals)
        gimp_image_add_petals (image, i, gimp_object_get_name (petals));
    }

  g_list_free (layers);

  select_photo (image);

  gimp_image_undo_group_end (image);

  playing--;

  g_object_unref (source);

  return TRUE;
}
