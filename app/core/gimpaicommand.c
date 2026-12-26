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
/* gimpaicommand.c — Understands what someone asks an AI for, when GIMPCraft has a
 *                   tool that does exactly this.
 *
 * exports: see gimpaicommand.h
 * related: app/tests/test-ai-command.c — add what was misunderstood there
 * rules:   The words are without accents. "vops*" also is what goes on after it.
 *          A word that fits to nothing makes it more likely that it is something
 *          to draw, see n_unknown.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-26 | smart commands | created
 */

#include "config.h"

#include <string.h>

#include <gio/gio.h>
#include <gegl.h>

#include "core-types.h"

#include "gimpaicommand.h"


#define MAX_WORDS 40
#define WHITE     0xe8e6e0


typedef struct
{
  const gchar *name;
  guint32      color;
} ColorName;

/*  What people mean by it in a photo, not the color of a screen  */
static const ColorName color_names[] =
{
  { "red",       0xc0282d }, { "rosu",       0xc0282d }, { "rosie",      0xc0282d },
  { "rosii",     0xc0282d }, { "crimson",    0x9c1c30 }, { "burgundy",   0x6e1a2b },
  { "visiniu",   0x6e1a2b }, { "visinie",    0x6e1a2b }, { "bordo",      0x6e1a2b },
  { "orange",    0xe07a2e }, { "portocaliu", 0xe07a2e }, { "portocalie", 0xe07a2e },
  { "portocalii",0xe07a2e }, { "yellow",     0xe5c04a }, { "galben",     0xe5c04a },
  { "galbena",   0xe5c04a }, { "galbene",    0xe5c04a }, { "gold",       0xc9a13b },
  { "golden",    0xc9a13b }, { "auriu",      0xc9a13b }, { "aurie",      0xc9a13b },
  { "aurii",     0xc9a13b }, { "blond",      0xd9b070 }, { "blonde",     0xd9b070 },
  { "blonda",    0xd9b070 }, { "ginger",     0xb8552a }, { "roscat",     0xb8552a },
  { "roscata",   0xb8552a }, { "auburn",     0x8c2f1c },
  { "green",     0x3f8f4a }, { "verde",      0x3f8f4a }, { "verzi",      0x3f8f4a },
  { "olive",     0x6f7435 }, { "mint",       0x8fcfb0 }, { "teal",       0x2f8f94 },
  { "turquoise", 0x3bb5b5 }, { "turcoaz",    0x3bb5b5 }, { "cyan",       0x3aa9c9 },
  { "blue",      0x2b5fb0 }, { "albastru",   0x2b5fb0 }, { "albastra",   0x2b5fb0 },
  { "albastri",  0x2b5fb0 }, { "albastre",   0x2b5fb0 }, { "navy",       0x1f2f5c },
  { "bleumarin", 0x1f2f5c }, { "bleu",       0x7fb2e0 },
  { "purple",    0x6a4a9c }, { "violet",     0x7a4fb5 }, { "violeta",    0x7a4fb5 },
  { "mov",       0x7a4fb5 }, { "lila",       0xb49ad6 }, { "lilac",      0xb49ad6 },
  { "magenta",   0xc23a94 }, { "pink",       0xd96a94 }, { "roz",        0xd96a94 },
  { "brown",     0x6b4630 }, { "maro",       0x6b4630 }, { "brunette",   0x3b2a20 },
  { "brunet",    0x3b2a20 }, { "bruneta",    0x3b2a20 }, { "saten",      0x6b4630 },
  { "satena",    0x6b4630 }, { "beige",      0xd2b993 }, { "bej",        0xd2b993 },
  { "cream",     0xe8dcc0 }, { "crem",       0xe8dcc0 },
  { "black",     0x1e1a1a }, { "negru",      0x1e1a1a }, { "neagra",     0x1e1a1a },
  { "negri",     0x1e1a1a }, { "negre",      0x1e1a1a },
  { "white",     0xe8e6e0 }, { "alb",        0xe8e6e0 }, { "alba",       0xe8e6e0 },
  { "albi",      0xe8e6e0 }, { "albe",       0xe8e6e0 },
  { "gray",      0x7a7d84 }, { "grey",       0x7a7d84 }, { "gri",        0x7a7d84 },
  { "silver",    0x9a9a9e }, { "argintiu",   0x9a9a9e }, { "argintie",   0x9a9a9e }
};

/*  Groups of words. A list ends with NULL  */

#define WORDS(name, ...) \
  static const gchar * const name[] = { __VA_ARGS__, NULL }

WORDS (REMOVE,     "remove*", "delete*", "erase*", "eliminate*", "rid", "sterg*",
                   "elimin*", "scoate*", "scoti", "scot", "scap*", "indepart*",
                   "inlatur*", "dispara");
WORDS (DRAW,       "replace*", "add", "adds", "adding", "put", "place", "insert*",
                   "instead", "into", "transform*", "generate*", "draw", "create*",
                   "reimagine*", "swap*", "cover*", "wear*", "holding", "inlocui*",
                   "adaug*", "pune*", "pui", "loc", "insere*", "desen*", "genere*",
                   "creea*", "acoper*", "poarta", "like", "with", "cu", "ca");
WORDS (CHANGE,     "make*", "color*", "colour*", "paint*", "change*", "turn*", "dye*",
                   "recolor*", "recolour*", "tint*", "fa", "faci", "faceti", "vops*",
                   "color*", "schimb*", "fac", "pict*", "modific*", "want*", "vreau",
                   "should", "sa", "fie", "devina");
WORDS (HAIR,       "hair", "hairs", "par", "parul", "parului", "suvit*");
WORDS (HAIRCUT,    "haircut*", "hairstyle*", "long*", "short*", "curly", "straight",
                   "bald", "beard*", "wig", "bangs", "ponytail", "lung*", "scurt*",
                   "cret", "drept", "tuns*", "coafur*", "barba", "barbii", "chel",
                   "peruca", "breton");
/*  What was behind it can't be continued from the sides  */
WORDS (WORN,       "hair", "beard*", "mustache", "moustache", "glasses", "sunglasses",
                   "makeup", "lipstick", "mask", "hat", "cap", "shirt", "clothes",
                   "tattoo*", "par", "parul", "barba", "mustat*", "ochelar*",
                   "machiaj*", "ruj*", "masca", "palari*", "sapca", "sapc*",
                   "haine*", "tatuaj*");
WORDS (LIPS,       "lip", "lips", "lipstick", "buze", "buzele", "buzelor", "ruj",
                   "rujul");
WORDS (TEETH,      "teeth", "tooth", "smile", "dinti", "dintii", "dintilor", "dinte",
                   "dintele", "zambet*");
WORDS (EYES,       "eye", "eyes", "ochi", "ochii", "ochilor");
WORDS (SKIN,       "skin", "face", "complexion", "piele", "pielea", "pielii", "fata",
                   "fetei", "ten", "tenul");
WORDS (WHITEN,     "whiten*", "whiter", "albes*", "albire*", "inalb*");
WORDS (SMOOTH,     "smooth*", "soft*", "retouch*", "netez*", "fin", "fina", "finut",
                   "moale", "catifelat*", "retus*");
WORDS (REDNESS,    "redness", "blush", "roseata", "roseti", "rosetile");
WORDS (SHINE,      "shine", "shiny", "oily", "glare", "luciu*", "lucios", "lucioasa",
                   "luceste", "uleios*");
WORDS (CIRCLES,    "circles", "bags", "eyebags", "cearcan*", "pungi", "pungile");
WORDS (SHADOW,     "shadow*", "umbra", "umbrei", "umbre", "umbrele");
WORDS (BACKGROUND, "background*", "backdrop*", "fundal*");
WORDS (BLUR,       "blur*", "unfocus*", "defocus*", "bokeh", "blureaz*", "blurat*",
                   "estomp*", "neclar*", "incetos*");
WORDS (SHARPEN,    "sharp*", "crisp*", "clearer", "ascut*", "clar", "clara", "claritate*",
                   "claritatea");
WORDS (BRIGHT,     "bright*", "light", "lighter", "lighten*", "luminos", "luminoasa",
                   "luminosi", "luminoase", "lumineaz*", "luminez*", "luminozit*",
                   "deschis", "deschisa", "deschide*", "expose*", "exposure");
WORDS (DARK,       "dark", "darker", "darken*", "dim*", "intunec*", "inchis",
                   "inchisa", "inchisi", "inchide*");
WORDS (CONTRAST,   "contrast*");
WORDS (WARM,       "warm*", "cald", "calda", "calde", "calzi", "incalz*");
WORDS (COOL,       "cool*", "cold*", "rece", "reci", "raceste*");
WORDS (VIVID,      "vivid", "vibran*", "saturat*", "colorful", "colourful", "intense",
                   "viu", "vie", "vii", "satur*", "intens*", "colorat*");
WORDS (PALE,       "pale*", "desatur*", "muted", "faded", "pal", "palid*", "sters");
WORDS (HAZE,       "haze", "hazy", "fog", "foggy", "mist", "dehaze*", "ceata", "cetei");
WORDS (LESS,       "less", "reduce*", "lower*", "decrease*", "fewer", "putina",
                   "reduc*", "scad*", "micsor*");
WORDS (MORE,       "more", "increase*", "boost*", "mai", "creste*");
WORDS (SLIGHTLY,   "slightly", "little", "bit", "subtle", "subtly", "gently",
                   "somewhat", "putin", "usor", "pic", "discret", "subtil");
WORDS (STRONGLY,   "very", "much", "lot", "really", "strongly", "completely",
                   "totally", "extremely", "foarte", "mult", "complet", "tare",
                   "puternic", "total");
WORDS (COLORS,     "color", "colors", "colour", "colours", "culoare*", "culori*",
                   "culorile", "culoarea");
/*  Say nothing, wherever they are  */
WORDS (FILLER,     "the", "a", "an", "my", "his", "her", "their", "its", "our", "your",
                   "this", "that", "these", "those", "it", "them", "me", "i", "you",
                   "please", "just", "only", "can", "could", "would", "to", "of", "in",
                   "on", "from", "for", "be", "is", "and", "some", "all", "more",
                   "here", "photo", "picture", "image", "everything", "get", "take",
                   "out", "away", "off", "up", "go", "give", "under", "below", "s",
                   "area", "part", "selected", "selection", "look", "looks",
                   "mi", "imi", "te", "rog", "va", "ma", "se", "si", "o", "un", "pe",
                   "la", "din", "de", "ale", "al", "ai", "lui", "ei", "lor", "asta",
                   "acest*", "aceasta", "acesta", "aia", "ala", "doar", "numai", "poti",
                   "puteti", "mai", "tot", "toata", "toate", "toti", "poza*", "imagin*",
                   "fotografi*", "ii", "il", "le", "i", "l", "sub", "aici", "zona*",
                   "mea", "meu", "mei", "mele", "lumina", "arate", "sunt", "este");
/*  What comes after these is not wanted. "but keep the haircut"  */
WORDS (NEGATION,   "not", "don", "dont", "doesn", "without", "never", "keep*",
                   "nu", "fara", "pastra*", "pastre*", "lasa*", "leave*");

typedef struct
{
  gchar *words[MAX_WORDS];
  gint   n_words;
} Text;


/*  words  */

static gboolean
word_is (const gchar        *word,
         const gchar * const *group)
{
  gint i;

  for (i = 0; group[i]; i++)
    {
      gsize length = strlen (group[i]);

      if (group[i][length - 1] == '*' ?
          ! strncmp (word, group[i], length - 1) :
          ! strcmp  (word, group[i]))
        return TRUE;
    }

  return FALSE;
}

static const ColorName *
word_get_color (const gchar *word)
{
  gint i;

  for (i = 0; i < G_N_ELEMENTS (color_names); i++)
    if (! strcmp (word, color_names[i].name))
      return &color_names[i];

  return NULL;
}

/*  Lower case and without accents, in both ways to write "ș" and "ț"  */
static gchar *
simplify (const gchar *text)
{
  gchar   *normal = g_utf8_normalize (text, -1, G_NORMALIZE_NFKD);
  GString *plain  = g_string_new (NULL);
  gchar   *p;

  for (p = normal; p && *p; p = g_utf8_next_char (p))
    {
      gunichar c = g_unichar_tolower (g_utf8_get_char (p));

      if (g_unichar_ismark (c))
        continue;

      g_string_append_unichar (plain, c);
    }

  g_free (normal);

  return g_string_free (plain, FALSE);
}

/*  Without the parts which say what should not happen, those go to @negated  */
static void
text_init (Text        *text,
           Text        *negated,
           const gchar *string)
{
  gchar    *plain = simplify (string);
  gchar    *p     = plain;
  gboolean  no    = FALSE;

  memset (text,    0, sizeof (Text));
  memset (negated, 0, sizeof (Text));

  while (*p)
    {
      gchar *start;
      gchar *word;
      Text  *target;

      /*  the next part of the sentence begins here  */
      while (*p && ! g_unichar_isalnum (g_utf8_get_char (p)))
        {
          if (strchr (",.;:!?\n", *p))
            no = FALSE;
          p = g_utf8_next_char (p);
        }

      start = p;
      while (*p && g_unichar_isalnum (g_utf8_get_char (p)))
        p = g_utf8_next_char (p);

      if (p == start)
        break;

      word = g_strndup (start, p - start);

      if (! strcmp (word, "but") || ! strcmp (word, "dar") || ! strcmp (word, "iar"))
        {
          no = FALSE;
          g_free (word);
          continue;
        }

      if (word_is (word, NEGATION))
        no = TRUE;

      target = no ? negated : text;

      if (target->n_words < MAX_WORDS)
        target->words[target->n_words++] = word;
      else
        g_free (word);
    }

  g_free (plain);
}

static void
text_clear (Text *text)
{
  gint i;

  for (i = 0; i < text->n_words; i++)
    g_free (text->words[i]);
}

static gboolean
has (const Text          *text,
     const gchar * const *group)
{
  gint i;

  for (i = 0; i < text->n_words; i++)
    if (word_is (text->words[i], group))
      return TRUE;

  return FALSE;
}

/*  Both, one after the other. "black and white", "alb-negru"  */
static gboolean
has_pair (const Text  *text,
          const gchar *first,
          const gchar *second)
{
  gint i;
  gint last = -10;

  for (i = 0; i < text->n_words; i++)
    {
      if (! strcmp (text->words[i], first))
        last = i;
      else if (! strcmp (text->words[i], second) && i - last <= 2)
        return TRUE;
    }

  return FALSE;
}


/*  public functions  */

gboolean
gimp_ai_command_parse (const gchar   *string,
                       GimpAiCommand *command)
{
  static const gchar * const * const known[] =
  {
    REMOVE, CHANGE, HAIR, LIPS, TEETH, WHITEN, MORE, EYES, SKIN, SMOOTH, REDNESS, SHINE, CIRCLES,
    SHADOW, BACKGROUND, BLUR, SHARPEN, BRIGHT, DARK, CONTRAST, WARM, COOL, VIVID,
    PALE, HAZE, LESS, SLIGHTLY, STRONGLY, COLORS, FILLER
  };

  Text             text;
  Text             negated;
  const ColorName *color     = NULL;
  gboolean         last      = FALSE;  /*  is the color the last word?       */
  gint             n_unknown = 0;
  gint             n_content = 0;
  gboolean         remove;
  gboolean         change;
  gdouble          less;
  gint             i, j;

  g_return_val_if_fail (string != NULL, FALSE);
  g_return_val_if_fail (command != NULL, FALSE);

  memset (command, 0, sizeof (GimpAiCommand));
  command->amount = 1.0;

  text_init (&text, &negated, string);

  for (i = 0; i < text.n_words; i++)
    {
      const ColorName *name = word_get_color (text.words[i]);
      gboolean         found = FALSE;

      if (name)
        {
          color = name;
          last  = TRUE;
          n_content++;
          continue;
        }

      for (j = 0; j < G_N_ELEMENTS (known) && ! found; j++)
        found = word_is (text.words[i], known[j]);

      if (! found)
        n_unknown++;

      if (! word_is (text.words[i], FILLER))
        {
          n_content++;

          if (! word_is (text.words[i], SLIGHTLY) &&
              ! word_is (text.words[i], STRONGLY) &&
              ! word_is (text.words[i], BRIGHT)   &&
              ! word_is (text.words[i], DARK)     &&
              ! word_is (text.words[i], COLORS))
            last = FALSE;
        }
    }

  remove = has (&text, REMOVE);
  change = has (&text, CHANGE);
  less   = has (&text, LESS) ? -1.0 : 1.0;

  if (has (&text, SLIGHTLY))
    command->amount = 0.5;
  else if (has (&text, STRONGLY))
    command->amount = 1.6;

  /*  something new, or nothing at all  */
  if (n_content == 0 || has (&text, DRAW))
    goto done;

  /*  before the colors, "white teeth" is not about paint  */
  if (has (&text, TEETH) && ! has (&text, LIPS) &&
      (has (&text, BRIGHT) || ! g_strcmp0 (color ? color->name : NULL, "yellow") ||
       has (&text, WHITEN) || (color && (color->color == WHITE || remove))))
    {
      command->type = GIMP_AI_COMMAND_TEETH;
      goto done;
    }

  if (has_pair (&text, "black", "white") || has_pair (&text, "alb", "negru") ||
      has (&text, (const gchar * const []) { "monochrome", "grayscale", "greyscale",
                                             "monocrom*", NULL }))
    {
      if (! has (&text, HAIR) && n_unknown <= 1)
        command->type = GIMP_AI_COMMAND_BLACK_WHITE;
      goto done;
    }

  if (remove || (less < 0.0 && ! color))
    {
      if (has (&text, CIRCLES))
        command->type = GIMP_AI_COMMAND_DARK_CIRCLES;
      else if (has (&text, REDNESS))
        command->type = GIMP_AI_COMMAND_REDNESS;
      else if (has (&text, SHINE))
        command->type = GIMP_AI_COMMAND_SHINE;

      if (command->type)
        goto done;
    }

  if (remove)
    {
      /*  two wishes at once are for the AI  */
      if (change && color)
        goto done;

      if (has (&text, HAZE))
        {
          command->type  = GIMP_AI_COMMAND_LIGHT;
          command->light = GIMP_LIGHT_DEHAZE;
        }
      else if (has (&text, BACKGROUND))
        {
          /*  "the man in the background" is not all of it  */
          if (n_unknown == 0)
            command->type = GIMP_AI_COMMAND_REMOVE_BACKGROUND;
          else
            command->type = GIMP_AI_COMMAND_REMOVE;
        }
      else if (has (&text, COLORS) && n_unknown == 0 && ! color)
        {
          command->type = GIMP_AI_COMMAND_BLACK_WHITE;
        }
      else if (has (&text, SHADOW) && n_unknown == 0)
        {
          command->type = GIMP_AI_COMMAND_REMOVE_SHADOW;
        }
      else if (! has (&text, WORN) && ! has (&text, BLUR) &&
               ! (has (&text, EYES) && color))
        {
          command->type = GIMP_AI_COMMAND_REMOVE;
        }

      goto done;
    }

  if (color)
    {
      gboolean recolor = change && last && ! has (&text, HAIRCUT);

      command->color = color->color;

      if (has (&text, HAIR))
        {
          if (! has (&text, HAIRCUT) && n_unknown <= 2)
            command->type = GIMP_AI_COMMAND_HAIR_COLOR;
        }
      else if (has (&text, LIPS))
        {
          if (n_unknown <= 1)
            command->type = GIMP_AI_COMMAND_LIP_COLOR;
        }
      else if (has (&text, BACKGROUND))
        {
          if (n_unknown == 0 && (last || n_content <= 2))
            command->type = GIMP_AI_COMMAND_COLOR_BACKGROUND;
        }
      else if (recolor && ! has (&text, EYES) && ! has (&text, SKIN) && n_unknown <= 3)
        {
          command->type = GIMP_AI_COMMAND_RECOLOR;
        }

      /*  "dark blue", "albastru deschis"  */
      if (command->type && (has (&text, DARK) || has (&text, BRIGHT)))
        {
          gint shift = has (&text, DARK) ? 0 : 255;
          gint c;

          for (c = 0; c < 24; c += 8)
            {
              gint value = (command->color >> c) & 0xff;

              value = (value * 58 + shift * 42) / 100;
              command->color = (command->color & ~(0xffu << c)) | ((guint32) value << c);
            }
        }

      goto done;
    }

  if (has (&text, BACKGROUND))
    {
      if (has (&text, BLUR) && n_unknown <= 1)
        command->type = GIMP_AI_COMMAND_BLUR_BACKGROUND;
      goto done;
    }

  if (has (&text, SKIN) && has (&text, SMOOTH))
    {
      if (n_unknown <= 1)
        command->type = GIMP_AI_COMMAND_SKIN;
      goto done;
    }

  if (has (&text, EYES) && has (&text, BRIGHT))
    {
      if (n_unknown <= 1)
        command->type = GIMP_AI_COMMAND_EYES;
      goto done;
    }

  /*  the rest is about all of what is selected. A sentence with more words in it
   *  tells about something else, like "darker sky with stars"
   */
  if (n_unknown > 2 || has (&text, HAIRCUT))
    goto done;

  command->amount *= less;

  if (has (&text, BLUR) && less > 0.0)
    {
      command->type = GIMP_AI_COMMAND_BLUR;
    }
  else if (has (&text, CONTRAST))
    {
      command->type  = GIMP_AI_COMMAND_LIGHT;
      command->light = GIMP_LIGHT_CONTRAST;
    }
  else if (has (&text, SHARPEN) && less > 0.0)
    {
      command->type = GIMP_AI_COMMAND_SHARPEN;
    }
  else if (has (&text, WARM) || has (&text, COOL))
    {
      command->type    = GIMP_AI_COMMAND_LIGHT;
      command->light   = GIMP_LIGHT_TEMPERATURE;
      command->amount *= has (&text, COOL) ? -1.0 : 1.0;
    }
  else if (has (&text, VIVID) || has (&text, PALE))
    {
      command->type    = GIMP_AI_COMMAND_LIGHT;
      command->light   = GIMP_LIGHT_SATURATION;
      command->amount *= has (&text, PALE) ? -1.0 : 1.0;
    }
  else if (has (&text, BRIGHT) || has (&text, DARK))
    {
      command->type    = GIMP_AI_COMMAND_LIGHT;
      command->light   = GIMP_LIGHT_EXPOSURE;
      command->amount *= has (&text, DARK) ? -1.0 : 1.0;
    }
  else if (has (&text, COLORS) && (less < 0.0 || has (&text, MORE)) &&
           n_unknown == 0)
    {
      command->type  = GIMP_AI_COMMAND_LIGHT;
      command->light = GIMP_LIGHT_SATURATION;
    }

 done:
  text_clear (&text);
  text_clear (&negated);

  return command->type != GIMP_AI_COMMAND_NONE;
}

void
gimp_ai_wishes_parse (const gchar  *string,
                      GimpAiWishes *wishes)
{
  WORDS (SUNSET,     "sunset*", "sunrise*", "apus*", "rasarit*", "dusk", "dawn");
  WORDS (NIGHT,      "night*", "midnight", "noapte*", "noptii");
  WORDS (WINTER,     "winter*", "snow*", "iarna", "iernii", "zapada", "ninsoare*",
                     "ninge", "inzapez*");
  WORDS (WATERCOLOR, "watercolor*", "watercolour*", "aquarel*", "acuarel*");
  WORDS (OIL,        "oil", "ulei");
  WORDS (PENCIL,     "pencil*", "sketch*", "creion*", "schita*", "schite*");
  WORDS (ANIME,      "anime*", "manga*");
  WORDS (COMIC,      "comic*", "bd", "benzi", "banda");
  WORDS (FILM,       "3d", "pixar*");
  WORDS (CLAY,       "clay*", "plasticine", "plastilin*", "lut");
  WORDS (NEON,       "neon*", "cyberpunk*", "futurist*");

  static const struct
  {
    const gchar         *name;
    const gchar * const *words;
  } styles[] =
  {
    { "sunset", SUNSET }, { "night",  NIGHT },  { "winter", WINTER },
    { "watercolor", WATERCOLOR },               { "oil",    OIL },
    { "pencil", PENCIL }, { "anime",  ANIME },  { "comic",  COMIC },
    { "3d",     FILM },   { "clay",   CLAY },   { "neon",   NEON }
  };

  WORDS (FACE, "face*", "person*", "people", "fata", "fetei", "fete", "fetele",
               "chip*", "persoan*", "oameni*");

  Text     text;
  Text     negated;
  gint     n_styles = 0;
  gint     i;

  g_return_if_fail (string != NULL);
  g_return_if_fail (wishes != NULL);

  wishes->style      = NULL;
  wishes->amount     = NULL;
  wishes->keep_faces = -1;

  text_init (&text, &negated, string);

  for (i = 0; i < G_N_ELEMENTS (styles); i++)
    if (has (&text, styles[i].words))
      {
        wishes->style = styles[i].name;
        n_styles++;
      }

  /*  "a snowy night" is better in their own words  */
  if (n_styles != 1)
    wishes->style = NULL;

  if (has (&text, SLIGHTLY))
    wishes->amount = "little";
  else if (has (&text, STRONGLY))
    wishes->amount = "lot";

  /*  "keep the face", "don't change my face"  */
  if (has (&negated, FACE))
    wishes->keep_faces = TRUE;
  else if (has (&text, FACE) && has (&text, CHANGE))
    wishes->keep_faces = FALSE;

  text_clear (&text);
  text_clear (&negated);
}
