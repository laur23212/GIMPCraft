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
/* gimpaicommand.h — Understands what someone asks an AI for, when GIMPCraft has a
 *                   tool that does exactly this.
 *
 * exports: see below
 * used_by: app/core/gimpimage-ai-command.c, app/display/gimpdisplayshell-fillbox.c,
 *          gimpreimaginebox.c
 * rules:   In doubt it is GIMP_AI_COMMAND_NONE: then the AI draws, as before.
 *          English and Romanian. Needs no AI, and is fast enough for every key.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | smart commands | created
 */

#pragma once

#include "operations/gimplightcolor.h"


typedef enum
{
  GIMP_AI_COMMAND_NONE,

  GIMP_AI_COMMAND_REMOVE,
  GIMP_AI_COMMAND_REMOVE_SHADOW,
  GIMP_AI_COMMAND_REMOVE_BACKGROUND,
  GIMP_AI_COMMAND_BLUR_BACKGROUND,
  GIMP_AI_COMMAND_COLOR_BACKGROUND,

  GIMP_AI_COMMAND_HAIR_COLOR,
  GIMP_AI_COMMAND_LIP_COLOR,
  GIMP_AI_COMMAND_SKIN,
  GIMP_AI_COMMAND_REDNESS,
  GIMP_AI_COMMAND_SHINE,
  GIMP_AI_COMMAND_DARK_CIRCLES,
  GIMP_AI_COMMAND_EYES,
  GIMP_AI_COMMAND_TEETH,

  GIMP_AI_COMMAND_RECOLOR,
  GIMP_AI_COMMAND_LIGHT,
  GIMP_AI_COMMAND_BLACK_WHITE,
  GIMP_AI_COMMAND_BLUR,
  GIMP_AI_COMMAND_SHARPEN
} GimpAiCommandType;

typedef struct
{
  GimpAiCommandType   type;
  guint32             color;   /*  0xrrggbb, if it is about one  */
  GimpLightColorValue light;   /*  for GIMP_AI_COMMAND_LIGHT     */
  gdouble             amount;  /*  1.0 is the usual, negative for less  */
} GimpAiCommand;

/*  For drawing anew. Unset values are NULL or -1  */
typedef struct
{
  const gchar *style;          /*  a name from gimpreimaginebox.c  */
  const gchar *amount;         /*  "little" or "lot"               */
  gint         keep_faces;
} GimpAiWishes;


/*  Returns FALSE if it is something to draw  */
gboolean   gimp_ai_command_parse (const gchar   *text,
                                  GimpAiCommand *command);
void       gimp_ai_wishes_parse  (const gchar   *text,
                                  GimpAiWishes  *wishes);
