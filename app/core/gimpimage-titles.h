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

/* gimpimage-titles.h — Titles with a finished style.
 *
 * exports: see below
 * used_by: app/display/gimpeasytitles.c, app/text/gimptextlayer.c,
 *          app/text/gimptextundo.c, app/tools/gimptexttool.c,
 *          app/tests/test-photo-jobs.c
 * related: app/operations/gimptitlestyle.h
 * rules:   A title is a text layer with the effect "gimp:title-style", the text
 *          can always be changed.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-24 | title styles | created
 */

#pragma once


/*  The style of a text layer, or -1  */
gint        gimp_layer_get_title_style  (GimpLayer   *layer);
/*  @style can be -1, for none. @name is for the effect.  */
void        gimp_layer_set_title_style  (GimpLayer   *layer,
                                         gint         style,
                                         const gchar *name);
/*  Some styles are a moment of a motion, from 0 to 1. FALSE if it stands still  */
gboolean    gimp_layer_get_title_moment (GimpLayer   *layer,
                                         gdouble     *moment);
void        gimp_layer_set_title_moment (GimpLayer   *layer,
                                         gdouble      moment,
                                         gboolean     push_undo);
/*  After the font size has changed  */
void        gimp_layer_sync_title_style (GimpLayer   *layer);

/*  What a template says about one of its texts: how wide it can become, how
 *  large its letters should be, and which side stays in its place: 0 the left
 *  one, 0.5 the middle, 1 the right one. FALSE if it is not from a template.
 */
gboolean    gimp_layer_get_text_place   (GimpLayer   *layer,
                                         gdouble     *max_width,
                                         gdouble     *font_size,
                                         gdouble     *anchor);
/*  After other words have made it wider or narrower. The way back is the same,
 *  so Undo of the words is enough.
 */
void        gimp_layer_keep_text_place  (GimpLayer   *layer,
                                         gint         old_width);

typedef enum
{
  GIMP_NAMES_AND_DATE,
  GIMP_NAMES_JUST_MARRIED,
  GIMP_NAMES_SAVE_THE_DATE,
  GIMP_NAMES_THANK_YOU,
  GIMP_NAMES_FRIENDS,
  GIMP_NAMES_PET,
  GIMP_NAMES_CATCH,
  GIMP_NAMES_BIRTHDAY,
  GIMP_NAMES_FAMILY,
  GIMP_NAMES_BABY,
  GIMP_NAMES_TRAVEL,
  GIMP_NAMES_GRADUATION,
  GIMP_NAMES_N_KINDS
} GimpNames;

typedef struct
{
  const gchar *text[2];         /*  not translated yet          */
  const gchar *font[2];
  gdouble      size[2];         /*  parts of the smaller side   */
  gdouble      spacing[2];
} GimpNamesInfo;

const GimpNamesInfo *
            gimp_names_get_info         (GimpNames    kind);

/*  Two texts that belong together, below the faces, or above them if there is
 *  no space. Returns the larger one.
 */
GimpLayer * gimp_image_add_names        (GimpImage   *image,
                                         GimpContext *context,
                                         GimpNames    kind);

typedef enum
{
  GIMP_PLAIN_TEXT_HEADING,
  GIMP_PLAIN_TEXT_SUBHEADING,
  GIMP_PLAIN_TEXT_BODY
} GimpPlainText;

/*  In the middle, or below the last one that was added like this. Without any
 *  effect, black or white, whatever can be read there.
 */
GimpLayer * gimp_image_add_plain_text   (GimpImage     *image,
                                         GimpContext   *context,
                                         GimpPlainText  kind,
                                         const gchar   *string);

/*  In the middle, where there is no other text yet  */
GimpLayer * gimp_image_add_title        (GimpImage   *image,
                                         GimpContext *context,
                                         gint         style,
                                         const gchar *name,
                                         const gchar *text);
