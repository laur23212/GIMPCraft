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
/* test-ai-command.c — What people ask an AI for, and what GIMPCraft does itself.
 *
 * related: app/core/gimpaicommand.c, app/core/gimpimage-ai-command.c
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | smart commands | created
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "core/core-types.h"

#include "core/gimp.h"
#include "core/gimpaicommand.h"
#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpcontext.h"
#include "core/gimpdrawable.h"
#include "core/gimpfacefinder.h"
#include "core/gimpimage.h"
#include "core/gimpimage-ai-command.h"
#include "core/gimpimage-assistant.h"
#include "core/gimpimage-auto-edit.h"
#include "core/gimpimage-photo-jobs.h"
#include "core/gimpimage-undo.h"
#include "core/gimplayer.h"
#include "core/gimplayer-new.h"
#include "core/gimplayermask.h"
#include "core/gimpobjectfinder.h"
#include "core/gimppickable.h"
#include "core/gimpprojection.h"

#include "tests.h"


static Gimp *gimp = NULL;


#define C(name) GIMP_AI_COMMAND_##name

static const struct
{
  const gchar       *text;
  GimpAiCommandType  type;
} sentences[] =
{
  /*  the same in both languages  */
  { "remove the light switch",                        C (REMOVE) },
  { "Can you remove the light switch from the wall?", C (REMOVE) },
  { "șterge întrerupătorul",                          C (REMOVE) },
  { "Elimină te rog întrerupătorul de pe perete",     C (REMOVE) },
  { "sterge intrerupatorul",                          C (REMOVE) },
  { "scoate cablurile",                               C (REMOVE) },
  { "get rid of the red car",                         C (REMOVE) },
  { "remove the man in the background",               C (REMOVE) },
  { "delete this",                                    C (REMOVE) },
  { "remove the shadow",                              C (REMOVE_SHADOW) },
  { "șterge umbra",                                   C (REMOVE_SHADOW) },
  { "remove the background",                          C (REMOVE_BACKGROUND) },
  { "elimină fundalul",                               C (REMOVE_BACKGROUND) },
  { "blur the background",                            C (BLUR_BACKGROUND) },
  { "estompează fundalul puțin",                      C (BLUR_BACKGROUND) },
  { "make the background white",                      C (COLOR_BACKGROUND) },
  { "fă fundalul alb",                                C (COLOR_BACKGROUND) },

  { "can you color my hair green",                    C (HAIR_COLOR) },
  { "color my hair green, but don't change the haircut", C (HAIR_COLOR) },
  { "make her hair dark blue and keep the hairstyle", C (HAIR_COLOR) },
  { "vopsește-mi părul verde",                        C (HAIR_COLOR) },
  { "fă părul albastru închis, fără să schimbi tunsoarea", C (HAIR_COLOR) },
  { "blonde hair",                                    C (HAIR_COLOR) },
  { "red lips",                                       C (LIP_COLOR) },
  { "fă buzele roșii",                                C (LIP_COLOR) },
  { "make my teeth whiter",                           C (TEETH) },
  { "whiten the teeth",                               C (TEETH) },
  { "albește dinții",                                 C (TEETH) },
  { "dinți mai albi",                                 C (TEETH) },
  { "remove the dark circles under my eyes",          C (DARK_CIRCLES) },
  { "elimină cearcănele",                             C (DARK_CIRCLES) },
  { "brighten the eyes",                              C (EYES) },
  { "smooth my skin",                                 C (SKIN) },
  { "netezește pielea",                               C (SKIN) },
  { "remove the redness",                             C (REDNESS) },
  { "less shine on the face",                         C (SHINE) },

  { "make it red",                                    C (RECOLOR) },
  { "paint the wall light blue",                      C (RECOLOR) },
  { "make the red car blue",                          C (RECOLOR) },
  { "vopsește mașina în albastru",                    C (RECOLOR) },
  { "fă rochia roșie",                                C (RECOLOR) },
  { "make it black and white",                        C (BLACK_WHITE) },
  { "fă poza alb-negru",                              C (BLACK_WHITE) },
  { "brighter",                                       C (LIGHT) },
  { "make it a bit darker",                           C (LIGHT) },
  { "mai luminos",                                    C (LIGHT) },
  { "fă poza mai caldă",                              C (LIGHT) },
  { "more contrast",                                  C (LIGHT) },
  { "remove the haze",                                C (LIGHT) },
  { "blur this",                                      C (BLUR) },
  { "make it sharper",                                C (SHARPEN) },
  { "mai clar",                                       C (SHARPEN) },

  /*  these are for the AI  */
  { "",                                               C (NONE) },
  { "a red car",                                      C (NONE) },
  { "a red vase with yellow flowers",                 C (NONE) },
  { "replace the light switch with a painting",       C (NONE) },
  { "înlocuiește întrerupătorul cu un tablou",        C (NONE) },
  { "remove the switch and put a clock there",        C (NONE) },
  { "remove the switch and paint the wall blue",      C (NONE) },
  { "change the haircut",                             C (NONE) },
  { "long green hair",                                C (NONE) },
  { "make her hair longer",                           C (NONE) },
  { "remove his glasses",                             C (NONE) },
  { "scoate-i ochelarii",                             C (NONE) },
  { "make my eyes blue",                              C (NONE) },
  { "add a sunset",                                   C (NONE) },
  { "a dark sky full of bright stars and a moon",     C (NONE) },
  { "turn the car into a truck",                      C (NONE) },
  { "make it a red truck",                            C (NONE) },
  { "adaugă o pisică neagră",                         C (NONE) },
  { "don't remove anything",                          C (NONE) },
  { "a cat",                                          C (NONE) }
};

static void
understands (void)
{
  gboolean right = TRUE;
  gint     i;

  for (i = 0; i < G_N_ELEMENTS (sentences); i++)
    {
      GimpAiCommand command;
      gboolean      found = gimp_ai_command_parse (sentences[i].text, &command);

      g_assert_cmpint (found, ==, command.type != C (NONE));

      if (command.type != sentences[i].type)
        {
          g_printerr ("\"%s\": %d instead of %d\n", sentences[i].text,
                      command.type, sentences[i].type);
          right = FALSE;
        }
    }

  g_assert_true (right);
}

static void
details (void)
{
  GimpAiCommand a;
  GimpAiCommand b;

  /*  the last color is the new one  */
  gimp_ai_command_parse ("make the red car blue", &a);
  gimp_ai_command_parse ("make the car blue",     &b);
  g_assert_cmpuint (a.color, ==, b.color);

  gimp_ai_command_parse ("make the car dark blue", &a);
  g_assert_cmpuint (a.color & 0xff, <, b.color & 0xff);
  gimp_ai_command_parse ("vopseste masina albastru deschis", &a);
  g_assert_cmpuint (a.color & 0xff, >, b.color & 0xff);

  gimp_ai_command_parse ("a bit brighter", &a);
  g_assert_cmpint (a.light, ==, GIMP_LIGHT_EXPOSURE);
  g_assert_cmpfloat (a.amount, ==, 0.5);

  gimp_ai_command_parse ("much darker", &a);
  g_assert_cmpfloat (a.amount, <, -1.0);

  gimp_ai_command_parse ("less contrast", &a);
  g_assert_cmpint (a.light, ==, GIMP_LIGHT_CONTRAST);
  g_assert_cmpfloat (a.amount, <, 0.0);

  gimp_ai_command_parse ("mai rece", &a);
  g_assert_cmpint (a.light, ==, GIMP_LIGHT_TEMPERATURE);
  g_assert_cmpfloat (a.amount, <, 0.0);
}

static void
wishes (void)
{
  GimpAiWishes w;

  gimp_ai_wishes_parse ("turn it into a watercolor, but keep my face", &w);
  g_assert_cmpstr (w.style, ==, "watercolor");
  g_assert_cmpint (w.keep_faces, ==, TRUE);
  g_assert_null (w.amount);

  gimp_ai_wishes_parse ("ca o acuarelă, dar nu schimba fața", &w);
  g_assert_cmpstr (w.style, ==, "watercolor");
  g_assert_cmpint (w.keep_faces, ==, TRUE);

  gimp_ai_wishes_parse ("slightly more like an oil painting", &w);
  g_assert_cmpstr (w.style, ==, "oil");
  g_assert_cmpstr (w.amount, ==, "little");

  gimp_ai_wishes_parse ("a snowy night", &w);
  g_assert_null (w.style);

  gimp_ai_wishes_parse ("a castle", &w);
  g_assert_null (w.style);
  g_assert_cmpint (w.keep_faces, ==, -1);
}

/*  doing it  */

static GimpImage *
new_image (GeglBuffer *pixels)
{
  gint       width  = gegl_buffer_get_width  (pixels);
  gint       height = gegl_buffer_get_height (pixels);
  GimpImage *image  = gimp_image_new (gimp, width, height, GIMP_RGB,
                                      GIMP_PRECISION_U8_NON_LINEAR);
  GimpLayer *layer  = gimp_layer_new (image, width, height,
                                      babl_format ("R'G'B' u8"), "photo", 1.0,
                                      GIMP_LAYER_MODE_NORMAL);

  gegl_buffer_copy (pixels, NULL, GEGL_ABYSS_NONE,
                    gimp_drawable_get_buffer (GIMP_DRAWABLE (layer)), NULL);
  gimp_image_add_layer (image, layer, NULL, 0, FALSE);
  g_object_unref (pixels);

  return image;
}

static guchar *
get_picture (GimpImage   *image,
             const gchar *name)
{
  GimpPickable *projection = GIMP_PICKABLE (gimp_image_get_projection (image));
  gint          width      = gimp_image_get_width  (image);
  gint          height     = gimp_image_get_height (image);
  guchar       *pixels     = g_new (guchar, (gsize) 3 * width * height);

  gimp_pickable_flush (projection);
  gegl_buffer_get (gimp_pickable_get_buffer (projection), NULL, 1.0,
                   babl_format ("R'G'B' u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  /*  to look at them  */
  if (g_getenv ("AI_COMMAND_PICTURES"))
    {
      gchar     *path   = g_strdup_printf ("%s/%s.png",
                                           g_getenv ("AI_COMMAND_PICTURES"), name);
      GdkPixbuf *pixbuf = gdk_pixbuf_new_from_data (pixels, GDK_COLORSPACE_RGB,
                                                    FALSE, 8, width, height,
                                                    3 * width, NULL, NULL);

      gdk_pixbuf_save (pixbuf, path, "png", NULL, NULL);
      g_object_unref (pixbuf);
      g_free (path);
    }

  return pixels;
}

static gint
difference (const guchar *a,
            const guchar *b,
            gint          width,
            gint          x,
            gint          y)
{
  const guchar *p = a + 3 * ((gsize) y * width + x);
  const guchar *q = b + 3 * ((gsize) y * width + x);

  return MAX (ABS (p[0] - q[0]), MAX (ABS (p[1] - q[1]), ABS (p[2] - q[2])));
}

static void
select_box (GimpImage *image,
            gint       x,
            gint       y,
            gint       width,
            gint       height)
{
  gimp_channel_select_rectangle (gimp_image_get_mask (image), x, y, width, height,
                                 GIMP_CHANNEL_OP_REPLACE, FALSE, 0.0, 0.0, TRUE);
}

static void
run (GimpImage   *image,
     const gchar *text)
{
  GimpAiCommand  command;
  gchar         *message = NULL;
  gint           n       = gimp_image_get_n_layers (image);

  g_assert_true (gimp_ai_command_parse (text, &command));

  g_free (gimp_ai_command_describe (&command, image));
  g_assert_true (gimp_ai_command_run (&command, image, &message));
  g_assert_nonnull (message);
  g_free (message);

  /*  a layer more, which one step takes away. The photo is still there.  */
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, n + 1);
  g_assert_true (gimp_image_undo (image));
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, n);
  g_assert_true (gimp_image_redo (image));
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, n + 1);
}

typedef enum
{
  NOTHING,
  SWITCH,
  SHADOW
} OnTheWall;

/*  A wall with light from the left and from above, and some grain  */
static GeglBuffer *
new_wall (OnTheWall what)
{
  GeglBuffer *wall   = gegl_buffer_new (GEGL_RECTANGLE (0, 0, 900, 600),
                                        babl_format ("R'G'B' u8"));
  guchar     *pixels = g_new (guchar, 3 * 900 * 600);
  GRand      *grain  = g_rand_new_with_seed (4);
  gint        x, y, c;

  for (y = 0; y < 600; y++)
    for (x = 0; x < 900; x++)
      {
        guchar  *p     = pixels + 3 * (y * 900 + x);
        gdouble  light = 232.0 - 0.14 * x - 0.07 * y + g_rand_double_range (grain, -3, 3);

        for (c = 0; c < 3; c++)
          p[c] = light - 9 * c;

        if (what == SHADOW)
          {
            gdouble far = hypot (x - 530, y - 300);

            for (c = 0; c < 3; c++)
              p[c] *= 1.0 - 0.4 * CLAMP ((60.0 - far) / 12.0, 0.0, 1.0);
          }

        if (what == SWITCH && x >= 500 && x < 560 && y >= 260 && y < 340)
          for (c = 0; c < 3; c++)
            p[c] = (x > 518 && x < 542 && y > 282 && y < 318) ? 250 : 205;
      }

  gegl_buffer_set (wall, NULL, 0, babl_format ("R'G'B' u8"), pixels,
                   GEGL_AUTO_ROWSTRIDE);
  g_rand_free (grain);
  g_free (pixels);

  return wall;
}

/*  Where the light switch was, the light of the wall goes on  */
static void
light_switch (void)
{
  GimpImage *empty = new_image (new_wall (NOTHING));
  GimpImage *image = new_image (new_wall (SWITCH));
  GimpImage *shade = new_image (new_wall (SHADOW));
  guchar    *wall;
  guchar    *before;
  guchar    *after;
  gint       worst = 0;
  gint       x, y;

  wall   = get_picture (empty, "wall");
  before = get_picture (image, "switch-before");

  select_box (image, 494, 254, 72, 92);
  run (image, "remove the light switch");
  after = get_picture (image, "switch-after");

  for (y = 0; y < 600; y++)
    for (x = 0; x < 900; x++)
      if (x >= 494 && x < 566 && y >= 254 && y < 346)
        worst = MAX (worst, difference (after, wall, 900, x, y));
      else
        g_assert_cmpint (difference (after, before, 900, x, y), ==, 0);

  g_assert_cmpint (worst, <, 16);

  /*  and also where only a shadow was  */
  g_free (after);
  g_assert_cmpint (difference (get_picture (shade, "shadow-before"), wall,
                               900, 530, 300), >, 50);
  select_box (shade, 460, 230, 140, 140);
  run (shade, "șterge umbra");
  after = get_picture (shade, "shadow-after");
  g_assert_cmpint (difference (after, wall, 900, 530, 300), <, 25);
  g_assert_cmpint (difference (after, wall, 900, 470, 300), <, 25);
  g_object_unref (shade);

  g_free (wall);
  g_free (before);
  g_free (after);
  g_object_unref (empty);
  g_object_unref (image);
}

static void
other_commands (void)
{
  static const gchar * const texts[] =
  {
    "paint it blue", "mai luminos", "black and white", "blur this", "make it sharper",
    "blur the background", "make the background green"
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (texts); i++)
    {
      GimpImage *image  = new_image (new_wall (SWITCH));
      guchar    *before = get_picture (image, "before");
      guchar    *after;
      gboolean   around = (i >= 5);   /*  the background is the rest  */
      gint       inside = 0;
      gint       x, y;

      select_box (image, 440, 220, 180, 160);
      run (image, texts[i]);
      after = get_picture (image, texts[i]);

      for (y = 225; y < 375; y++)
        for (x = 445; x < 615; x++)
          inside = MAX (inside, difference (after, before, 900, x, y));

      if (around)
        {
          g_assert_cmpint (inside, <=, 1);
          g_assert_cmpint (difference (after, before, 900, 40, 40), >, i == 6 ? 40 : -1);
        }
      else
        {
          g_assert_cmpint (inside, >, 4);
          g_assert_cmpint (difference (after, before, 900, 40, 40), ==, 0);
        }

      g_free (before);
      g_free (after);
      g_object_unref (image);
    }
}

/*  The hair, and not the face, also when all of the head is selected  */
static void
green_hair (void)
{
  GimpImage  *image;
  GdkPixbuf  *face;
  GeglBuffer *photo;
  gchar      *path;
  guchar     *before;
  guchar     *after;
  gint        width, height;

  if (! gimp_face_finder_is_available () || ! gimp_object_finder_is_available ())
    {
      g_test_skip ("There is no neural network");
      return;
    }

  path = g_build_filename (g_getenv ("GIMP_TESTING_ABS_TOP_SRCDIR"),
                           "app", "tests", "files", "drawn-face.png", NULL);
  face = gdk_pixbuf_new_from_file (path, NULL);
  g_assert_nonnull (face);
  g_free (path);

  photo = gegl_buffer_new (GEGL_RECTANGLE (0, 0, gdk_pixbuf_get_width (face),
                                           gdk_pixbuf_get_height (face)),
                           babl_format ("R'G'B' u8"));
  gegl_buffer_set (photo, NULL, 0,
                   gdk_pixbuf_get_has_alpha (face) ? babl_format ("R'G'B'A u8") :
                                                     babl_format ("R'G'B' u8"),
                   gdk_pixbuf_get_pixels (face), gdk_pixbuf_get_rowstride (face));
  g_object_unref (face);

  image  = new_image (photo);
  width  = gimp_image_get_width  (image);
  height = gimp_image_get_height (image);
  before = get_picture (image, "hair-before");

  select_box (image, width / 6, height / 20, width * 2 / 3, height * 4 / 5);
  run (image, "can you color my hair green, but don't change the haircut");
  after = get_picture (image, "hair-after");

  /*  the top of the head, and then the nose, the background and the clothes  */
  g_assert_cmpint (difference (after, before, width, width / 2, height * 0.15), >, 20);
  g_assert_cmpint (difference (after, before, width, width / 2, height * 0.52), <, 6);
  g_assert_cmpint (difference (after, before, width, 8, 8), ==, 0);
  g_assert_cmpint (difference (after, before, width, width / 2, height - 6), <, 6);

  g_free (before);
  g_free (after);
  g_object_unref (image);
}

static void
what_is_missing (void)
{
  GimpImage     *image = new_image (new_wall (SWITCH));
  GimpAiCommand  command;
  gchar         *message = NULL;

  gimp_ai_command_parse ("remove this", &command);
  g_assert_nonnull (gimp_ai_command_get_missing (&command, image));
  g_assert_false (gimp_ai_command_run (&command, image, &message));
  g_assert_nonnull (message);
  g_clear_pointer (&message, g_free);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);

  select_box (image, 100, 100, 60, 60);
  g_assert_null (gimp_ai_command_get_missing (&command, image));
  g_assert_false (gimp_ai_command_is_large (&command, image));
  select_box (image, 100, 100, 400, 60);
  g_assert_true (gimp_ai_command_is_large (&command, image));

  /*  nobody is in the picture, and nothing is selected  */
  gimp_channel_clear (gimp_image_get_mask (image), NULL, FALSE);
  gimp_ai_command_parse ("whiten my teeth", &command);
  g_assert_false (gimp_ai_command_run (&command, image, &message));
  g_clear_pointer (&message, g_free);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);

  /*  this works for all of the picture  */
  gimp_ai_command_parse ("brighter", &command);
  g_assert_true (gimp_ai_command_run (&command, image, &message));
  g_free (message);

  g_object_unref (image);
}

/*  What Qwen can ask for, see gimpimage-assistant.h  */
static void
assistant (void)
{
  GimpContext *context = gimp_get_user_context (gimp);
  GimpImage   *image   = new_image (new_wall (SWITCH));
  GeglColor   *color   = gegl_color_new ("#2b5fd9");
  GError      *error   = NULL;
  gchar       *text;
  gchar      **jobs;
  gint         i;

  /*  nobody is in this picture: it says so, and changes nothing  */
  g_assert_null (gimp_image_assistant_do (image, context, "hair-color", color,
                                          1.0, 0, &error));
  g_assert_nonnull (error);
  g_clear_error (&error);
  g_assert_null (gimp_image_assistant_do (image, context, "no-such-job", color,
                                          1.0, 0, &error));
  g_clear_error (&error);
  g_assert_false (gimp_image_assistant_select (image, "object", NULL, 0, &error));
  g_clear_error (&error);
  g_assert_false (gimp_image_assistant_adjust (image, "light", "nonsense=1",
                                               &error));
  g_clear_error (&error);
  g_assert_false (gimp_image_assistant_adjust (image, "hue", "nonsense=1",
                                               &error));
  g_clear_error (&error);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 1);

  /*  each of the light settings goes on from the one before  */
  g_assert_true (gimp_image_assistant_adjust (image, "light",
                                              "exposure=0.5;contrast=10", NULL));
  g_assert_true (gimp_image_assistant_adjust (image, "light",
                                              "exposure=0.25", NULL));
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 2);
  {
    GimpLightColorValues values;

    gimp_image_get_auto_edit (image, NULL, &values);
    g_assert_cmpfloat_with_epsilon (values.v[GIMP_LIGHT_EXPOSURE], 0.75, 0.001);
    g_assert_cmpfloat_with_epsilon (values.v[GIMP_LIGHT_CONTRAST], 10.0, 0.001);
  }

  g_assert_true (gimp_image_assistant_adjust (image, "blur",
                                              "std-dev-x=3;std-dev-y=3", NULL));
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 3);
  gimp_image_undo (image);
  g_assert_cmpint (gimp_image_get_n_layers (image), ==, 2);

  /*  what is in front is chosen by the selection, then the picture is behind it  */
  select_box (image, 100, 100, 60, 60);
  {
    GimpLayer *sky = gimp_layer_new (image, 40, 30,
                                     gimp_image_get_layer_format (image, FALSE),
                                     "sky", 1.0, GIMP_LAYER_MODE_NORMAL);

    g_assert_true (gimp_image_assistant_background (image, context, sky, NULL));
    g_assert_cmpint (gimp_item_get_width (GIMP_ITEM (sky)), >=,
                     gimp_image_get_width (image));
    g_assert_nonnull (gimp_layer_get_mask (gimp_image_get_photo (image)));
  }

  /*  all of them end, whether they find something or not  */
  text = gimp_image_assistant_get_jobs ();
  jobs = g_strsplit (text, " ", -1);
  g_assert_cmpint (g_strv_length (jobs), >, 40);

  for (i = 0; jobs[i]; i++)
    g_free (gimp_image_assistant_do (image, context, jobs[i], color, 1.0, 0,
                                     NULL));

  g_strfreev (jobs);
  g_free (text);
  g_object_unref (color);
  g_object_unref (image);
}

int
main (int    argc,
      char **argv)
{
  int result;

  g_test_init (&argc, &argv, NULL);

  gimp = gimp_init_for_testing ();

#define ADD_TEST(function) \
  g_test_add_func ("/gimp-ai-command/" #function, function)

  ADD_TEST (understands);
  ADD_TEST (details);
  ADD_TEST (wishes);
  ADD_TEST (light_switch);
  ADD_TEST (other_commands);
  ADD_TEST (green_hair);
  ADD_TEST (what_is_missing);
  ADD_TEST (assistant);

  result = g_test_run ();

  gimp_exit (gimp, TRUE);

  return result;
}
