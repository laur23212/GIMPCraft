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

/* gimpdesigns.c — The designs that come with GIMPCraft, to start from.
 *
 * exports: see gimpdesigns.h
 * used_by: app/dialogs/template-gallery-dialog.c, app/display/gimpstudio*.c
 * related: plug-ins/python/local-ai/ready_designs.py has the same list
 * rules:   Every design is an XCF file with a PNG of the same name next to it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"

#include "widgets-types.h"

#include "gimpdesigns.h"

#include "gimp-intl.h"


#define DESIGNS_DIR "design-templates"


static const gchar * const purposes[] =
{
  N_("All"),
  N_("Weddings"),
  N_("Celebrate and thank"),
  N_("Show my photos"),
  N_("Sell and shop"),
  N_("Announce an event"),
  N_("Social media"),
  N_("My templates")
};

/*  in the order in which they are shown  */
static const GimpDesign designs[] =
{
  { "card/meadow-invitation",
    N_("Meadow invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/ribbon-invitation",
    N_("Ribbon invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/lemon-invitation",
    N_("Lemon invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/ink-invitation",
    N_("Bouquet invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/olive-invitation",
    N_("Olive invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/candlelight-invitation",
    N_("Candlelight invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/editorial-invitation",
    N_("Magazine invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/meadow-menu",
    N_("Meadow menu"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "card/ribbon-menu",
    N_("Ribbon menu"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "card/lemon-menu",
    N_("Lemon menu"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "card/ink-menu",
    N_("Dinner in ink"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "card/candlelight-menu",
    N_("Candlelight menu"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "card/ribbon-save-the-date",
    N_("Save the date with a bow"), N_("Wide card"), GIMP_DESIGN_WEDDING },
  { "card/editorial-save-the-date",
    N_("Save the date with a photo"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/ribbon-reply",
    N_("Reply card"), N_("Small card"), GIMP_DESIGN_WEDDING },
  { "card/olive-details",
    N_("Good to know"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/editorial-order-of-the-day",
    N_("Order of the day"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "sign/meadow-welcome",
    N_("Welcome sign"), N_("Large sign"), GIMP_DESIGN_WEDDING },
  { "sign/olive-seating",
    N_("Seating plan"), N_("Large sign"), GIMP_DESIGN_WEDDING },
  { "sign/lemon-bar",
    N_("Drinks sign"), N_("Large sign"), GIMP_DESIGN_WEDDING },
  { "card/ribbon-table-number",
    N_("Table number with a bow"), N_("Table card"), GIMP_DESIGN_WEDDING },
  { "card/lemon-table-number",
    N_("Table number with lemons"), N_("Table card"), GIMP_DESIGN_WEDDING },
  { "card/olive-table-number",
    N_("Table number with olives"), N_("Table card"), GIMP_DESIGN_WEDDING },
  { "card/meadow-place-card",
    N_("Meadow place card"), N_("Name card"), GIMP_DESIGN_WEDDING },
  { "card/ink-place-card",
    N_("Place card in ink"), N_("Name card"), GIMP_DESIGN_WEDDING },
  { "card/ink-thank-you",
    N_("Thank you in ink"), N_("Wide card"), GIMP_DESIGN_WEDDING },
  { "instagram-post/good-bread",
    N_("Good bread"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/five-tips",
    N_("Five tips"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/first-coffee",
    N_("First coffee"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/ink-quote",
    N_("Quote with a flower"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/lemonade",
    N_("Recipe"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/this-or-that",
    N_("This or that"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/big-thank-you",
    N_("Thank you, everybody"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/come-work-here",
    N_("Come work here"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/spring-sale",
    N_("Spring sale"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/new-in",
    N_("New in the shop"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "story/only-24-hours",
    N_("Only 24 hours"), N_("Story"), GIMP_DESIGN_SELL },
  { "instagram-post/happy-customer",
    N_("Happy customer"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "business/restaurant-menu",
    N_("Restaurant menu"), N_("A4 page"), GIMP_DESIGN_SELL },
  { "business/gift-voucher",
    N_("Gift voucher"), N_("Wide card"), GIMP_DESIGN_SELL },
  { "business/thanks-for-your-order",
    N_("Thanks for your order"), N_("Small card"), GIMP_DESIGN_SELL },
  { "poster/jazz-night",
    N_("Jazz night"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/saturday-market",
    N_("Saturday market"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/films-under-the-stars",
    N_("Films under the stars"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/summer-all-day",
    N_("Summer festival"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/flower-workshop",
    N_("Flower workshop"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/yoga-in-the-park",
    N_("Yoga in the park"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/paper-exhibition",
    N_("Exhibition"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "card/forty",
    N_("Birthday with cake"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/kids-party",
    N_("Kids party"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/baby-shower",
    N_("Baby shower"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/christening",
    N_("Christening"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/for-mum",
    N_("For Mum"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/birthday-invitation",
    N_("Birthday invitation"), N_("A5 card"), GIMP_DESIGN_CELEBRATE },
  { "card/wedding-invitation",
    N_("Wedding invitation"), N_("A5 card"), GIMP_DESIGN_WEDDING },
  { "card/save-the-date",
    N_("Save the date"), N_("A5 card"), GIMP_DESIGN_WEDDING },
  { "card/wedding-thank-you",
    N_("Wedding thank you"), N_("A6 card"), GIMP_DESIGN_WEDDING },
  { "card/wedding-menu",
    N_("Wedding menu"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "collage/love-story",
    N_("Love story"), N_("Photos and a title"), GIMP_DESIGN_WEDDING },
  { "card/thank-you",
    N_("Thank you"), N_("A6 card"), GIMP_DESIGN_CELEBRATE },
  { "card/christmas-card",
    N_("Christmas card"), N_("A5 card"), GIMP_DESIGN_CELEBRATE },
  { "collage/two-photos",
    N_("Two photos"), N_("Square"), GIMP_DESIGN_PHOTOS },
  { "collage/four-photos",
    N_("Four photos"), N_("Square"), GIMP_DESIGN_PHOTOS },
  { "collage/six-photos",
    N_("Six photos"), N_("Wide"), GIMP_DESIGN_PHOTOS },
  { "collage/before-and-after",
    N_("Before and after"), N_("Square"), GIMP_DESIGN_PHOTOS },
  { "collage/photo-wall",
    N_("Photo wall"), N_("Wide"), GIMP_DESIGN_PHOTOS },
  { "business/for-sale",
    N_("For sale"), N_("A4 page"), GIMP_DESIGN_SELL },
  { "business/price-list",
    N_("Price list"), N_("A4 page"), GIMP_DESIGN_SELL },
  { "business/business-card",
    N_("Business card"), N_("Small card"), GIMP_DESIGN_SELL },
  { "instagram-post/summer-sale",
    N_("Summer sale"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/new-product",
    N_("New product"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "sign/wifi-cafe",
    N_("Wifi cafe"), N_("Sign"), GIMP_DESIGN_SELL },
  { "sign/wifi-classic",
    N_("Wifi classic"), N_("Sign"), GIMP_DESIGN_SELL },
  { "sign/wifi-night",
    N_("Wifi night"), N_("Sign"), GIMP_DESIGN_SELL },
  { "poster/flea-market",
    N_("Flea market"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/live-music",
    N_("Live music"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/open-day",
    N_("Open day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/business-day",
    N_("Business day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/open-school",
    N_("Open school"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/wellness-day",
    N_("Wellness day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/cooking-workshop",
    N_("Cooking workshop"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/leadership-workshop",
    N_("Leadership workshop"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/photography-workshop",
    N_("Photography workshop"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/health-forum",
    N_("Health forum"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/marketing-conference",
    N_("Marketing conference"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/online-conference",
    N_("Online conference"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "instagram-post/quote",
    N_("Quote"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/new-video",
    N_("New video"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "story/questions",
    N_("Questions"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "story/opening",
    N_("Opening"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "thumbnail/travel",
    N_("Travel"), N_("Video thumbnail"), GIMP_DESIGN_SOCIAL },
  { "thumbnail/tutorial",
    N_("Tutorial"), N_("Video thumbnail"), GIMP_DESIGN_SOCIAL },
  { "thumbnail/comparison",
    N_("Comparison"), N_("Video thumbnail"), GIMP_DESIGN_SOCIAL }
};


/*  public functions  */

const GimpDesign *
gimp_designs_get (gint *n_designs)
{
  g_return_val_if_fail (n_designs != NULL, NULL);

  *n_designs = G_N_ELEMENTS (designs);

  return designs;
}

const gchar *
gimp_design_purpose_get_name (GimpDesignPurpose purpose)
{
  g_return_val_if_fail (purpose < G_N_ELEMENTS (purposes), NULL);

  return gettext (purposes[purpose]);
}

static GFile *
design_get_file (const GimpDesign *design,
                 const gchar      *extension)
{
  gchar *path = g_strconcat (DESIGNS_DIR "/", design->path, extension, NULL);
  GFile *file = gimp_data_directory_file (path, NULL);

  g_free (path);

  return file;
}

GFile *
gimp_design_get_file (const GimpDesign *design)
{
  g_return_val_if_fail (design != NULL, NULL);

  return design_get_file (design, ".xcf");
}

GFile *
gimp_design_get_preview (const GimpDesign *design)
{
  g_return_val_if_fail (design != NULL, NULL);

  return design_get_file (design, ".png");
}

/*  Whether all the words of @text are in what is known about it  */
gboolean
gimp_design_matches (const GimpDesign *design,
                     const gchar      *text)
{
  gchar     *known;
  gchar     *folded;
  gchar     *wanted;
  gchar    **words;
  gboolean   matches = TRUE;
  gint       i;

  g_return_val_if_fail (design != NULL, FALSE);

  if (! text || ! *text)
    return TRUE;

  /*  English words work as well, whatever the language is  */
  known  = g_strjoin (" ",
                      gettext (design->name), design->name,
                      gettext (design->format), design->format,
                      gettext (purposes[design->purpose]), design->path, NULL);
  folded = g_utf8_casefold (known, -1);
  wanted = g_utf8_casefold (text, -1);
  words  = g_strsplit_set (wanted, " \t", -1);

  for (i = 0; words[i] && matches; i++)
    matches = strstr (folded, words[i]) != NULL;

  g_strfreev (words);
  g_free (wanted);
  g_free (folded);
  g_free (known);

  return matches;
}
