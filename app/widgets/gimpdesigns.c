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
 * rules:   Every design is a compressed XCF file with a PNG of the same name next
 *          to it. Its photos are in "pictures" and not in the XCF: whoever opens
 *          a design has to use gimp_design_open().
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <lzma.h>

#ifdef HAVE_LIBWEBP
#include <webp/decode.h>
#endif

#include "libgimpbase/gimpbase.h"

#include "widgets-types.h"

#include "core/gimp.h"
#include "core/gimpcontext.h"
#include "core/gimpdrawable.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitem.h"

#include "gegl/gimp-gegl-loops.h"

#include "file/file-open.h"

#include "xcf/xcf.h"

#include "gimpdesigns.h"

#include "gimp-intl.h"


#define UNPACK_SIZE      (1 << 20)
#define DESIGNS_DIR      "design-templates"
/*  on a layer, the name of the file in "pictures" that belongs into it  */
#define PICTURE_PARASITE "gimpcraft-picture"


static const gchar * const purposes[] =
{
  N_("All"),
  N_("Weddings"),
  N_("Celebrate and thank"),
  N_("Show my photos"),
  N_("Sell and shop"),
  N_("Announce an event"),
  N_("Social media"),
  N_("Videos"),
  N_("Work and school"),
  N_("Logos and business cards"),
  N_("For the wall"),
  N_("My templates")
};

/*  Other words that people look for, in the order of GimpDesignPurpose.
 *  Translators: any number of words, they are never shown.
 */
static const gchar * const other_words[] =
{
  "",
  N_("wedding marriage bride groom married engagement"),
  N_("birthday party invitation greeting card present love baby"),
  N_("photo picture collage album family"),
  N_("sale shop business price menu restaurant cafe advertisement"),
  N_("event poster flyer concert festival show"),
  N_("instagram facebook post story quote"),
  N_("video youtube thumbnail channel"),
  N_("school class teacher job document presentation plan calendar"),
  N_("logo brand company business card"),
  N_("poster picture print room"),
  ""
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
  { "card/orange-invitation",
    N_("Orange invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/orange-menu",
    N_("Orange menu"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "card/orange-thank-you",
    N_("Thank you with oranges"), N_("Wide card"), GIMP_DESIGN_WEDDING },
  { "card/shell-wedding",
    N_("Wedding by the sea"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/wildflower-wedding",
    N_("Wedding with wild flowers"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/folk-invitation",
    N_("Embroidered invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/folk-thank-you",
    N_("Embroidered thank you"), N_("Wide card"), GIMP_DESIGN_WEDDING },
  { "card/tile-invitation",
    N_("Blue tiles invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/tile-menu",
    N_("Blue tiles menu"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "card/tile-table-number",
    N_("Table number with blue tiles"), N_("Table card"), GIMP_DESIGN_WEDDING },
  { "card/villa-invitation",
    N_("House in Tuscany"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/gold-invitation",
    N_("Black and gold invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/gold-menu",
    N_("Black and gold menu"), N_("Tall card"), GIMP_DESIGN_WEDDING },
  { "card/gold-place-card",
    N_("Black and gold place card"), N_("Name card"), GIMP_DESIGN_WEDDING },
  { "card/camellia-invitation",
    N_("Camellia invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/white-flower-save-the-date",
    N_("Save the date with a white flower"), N_("Wide card"), GIMP_DESIGN_WEDDING },
  { "document/wedding-newspaper",
    N_("Wedding newspaper"), N_("A4 page"), GIMP_DESIGN_WEDDING },
  { "card/boarding-pass",
    N_("Boarding pass"), N_("Wide card"), GIMP_DESIGN_WEDDING },
  { "card/seventies-wedding",
    N_("Seventies wedding"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/winter-wedding",
    N_("Winter wedding"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/day-in-pictures",
    N_("The day in small pictures"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/bridesmaid",
    N_("Will you be my bridesmaid?"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/just-married",
    N_("Just married"), N_("Wide card"), GIMP_DESIGN_WEDDING },
  { "sign/unplugged-ceremony",
    N_("Phones away, please"), N_("Large sign"), GIMP_DESIGN_WEDDING },
  { "sign/cards-and-gifts",
    N_("Cards and gifts"), N_("Sign"), GIMP_DESIGN_WEDDING },
  { "sign/photo-guest-book",
    N_("Photos for the guest book"), N_("Large sign"), GIMP_DESIGN_WEDDING },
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
  { "story/lock-screen",
    N_("Messages at midnight"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/new-album",
    N_("New album"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/happy-birthday",
    N_("Happy birthday to you"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/venice-by-night",
    N_("A city by night"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/slow-summer",
    N_("Slow summer"), N_("Album cover"), GIMP_DESIGN_SOCIAL },
  { "story/camera-screen",
    N_("Before the photo"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/echoes",
    N_("Echoes"), N_("Album cover"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/morning-light",
    N_("Morning light"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/ask-me-anything",
    N_("Ask me anything"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/pile-of-prints",
    N_("A pile of prints"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/new-roots",
    N_("New roots"), N_("Album cover"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/first-sip",
    N_("First sip"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/long-way-home",
    N_("Long way home"), N_("Album cover"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/selected-shots",
    N_("Selected shots"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/mood-board",
    N_("Mood board"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/new-post",
    N_("I have a new post"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/to-be-read",
    N_("To be read"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/birthday-story",
    N_("Birthday story"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/rest-is-work",
    N_("Rest is work too"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/small-reminder",
    N_("A small reminder"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/desk-notes",
    N_("Notes from my desk"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/new-episode",
    N_("New episode"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/no-excuses",
    N_("No excuses"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/small-cup",
    N_("A small cup"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/daily-coffee",
    N_("Daily coffee"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/win-this",
    N_("Win this"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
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
  { "instagram-post/quote",
    N_("Quote"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/new-video",
    N_("New video"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "story/questions",
    N_("Questions"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "story/opening",
    N_("Opening"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "thumbnail/game-review",
    N_("Game review"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/versus",
    N_("One against the other"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/top-ten",
    N_("Top ten"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/lets-play",
    N_("Let’s play"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/did-you-hear",
    N_("Did you hear that?"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/worth-it",
    N_("Is it worth it?"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/old-vs-new",
    N_("Old camera, new phone"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/thirty-days",
    N_("Thirty days"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/fix-it",
    N_("How to fix it"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/movie-night",
    N_("About a film"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/podcast-talk",
    N_("Podcast talk"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/travel-diary",
    N_("Travel diary"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/taste-test",
    N_("Taste test"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/travel",
    N_("Travel"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/tutorial",
    N_("Tutorial"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/comparison",
    N_("Comparison"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "poster/unplugged",
    N_("Unplugged"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/the-fox-who-stayed",
    N_("A film with a fox"), N_("Movie poster"), GIMP_DESIGN_EVENT },
  { "poster/game-day",
    N_("Game day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "instagram-post/admit-one",
    N_("Admit one"), N_("Instagram post"), GIMP_DESIGN_EVENT },
  { "poster/nevermore",
    N_("Nevermore"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/bloom",
    N_("In bloom"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/live-tonight",
    N_("Live tonight"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/kyoto",
    N_("Kyoto"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/birds",
    N_("A talk about birds"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/on-air",
    N_("On air"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/wild",
    N_("Wild animals"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/look-up",
    N_("Look up"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/wild-flowers",
    N_("Wild flowers"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/slow-photos",
    N_("Slow photos"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/write-it-down",
    N_("Write it down"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/plant-something",
    N_("Plant something"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/spring-fair",
    N_("Spring fair"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/bake-sale",
    N_("Bake sale"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/stand-up",
    N_("Stand-up comedy"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/book-club",
    N_("Book club"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/boo",
    N_("Boo!"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/carols",
    N_("Carols by candlelight"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "instagram-post/egg-hunt",
    N_("Egg hunt"), N_("Instagram post"), GIMP_DESIGN_EVENT },
  { "poster/lost-cat",
    N_("Lost cat"), N_("Poster"), GIMP_DESIGN_EVENT },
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
  { "instagram-post/walk-it-off",
    N_("Walk it off"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/pasta-thursday",
    N_("Pasta Thursday"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/spritz-oclock",
    N_("Spritz o’clock"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/ripe-today",
    N_("Ripe today"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/handmade-soap",
    N_("Handmade soap"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/lift-something",
    N_("Come and lift something"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/big-sale",
    N_("Big sale"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "story/weekend-sale",
    N_("Weekend sale"), N_("Story"), GIMP_DESIGN_SELL },
  { "instagram-post/served-cold",
    N_("Served cold"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/just-listed",
    N_("Just listed"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "instagram-post/we-are-open",
    N_("We are open"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "poster/kind-of-cool",
    N_("Kind of cool"), N_("Poster"), GIMP_DESIGN_SELL },
  { "sign/open",
    N_("Open, come in"), N_("Sign"), GIMP_DESIGN_SELL },
  { "sign/closed",
    N_("Closed for today"), N_("Sign"), GIMP_DESIGN_SELL },
  { "sign/reserved",
    N_("Reserved table"), N_("Sign"), GIMP_DESIGN_SELL },
  { "sign/close-the-gate",
    N_("Close the gate"), N_("Large sign"), GIMP_DESIGN_SELL },
  { "business/bistro-menu",
    N_("Bistro menu"), N_("A4 page"), GIMP_DESIGN_SELL },
  { "business/bar-menu",
    N_("Bar menu"), N_("A4 page"), GIMP_DESIGN_SELL },
  { "business/honey-label",
    N_("Honey label"), N_("Label"), GIMP_DESIGN_SELL },
  { "poster/street-cup",
    N_("Coffee on the street"), N_("Poster"), GIMP_DESIGN_SELL },
  { "poster/grand-opening",
    N_("Grand opening"), N_("Poster"), GIMP_DESIGN_SELL },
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
  { "business/for-sale",
    N_("For sale"), N_("A4 page"), GIMP_DESIGN_SELL },
  { "business/price-list",
    N_("Price list"), N_("A4 page"), GIMP_DESIGN_SELL },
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
  { "card/grandmas-recipe",
    N_("Recipe card"), N_("Card"), GIMP_DESIGN_CELEBRATE },
  { "card/comic-birthday",
    N_("Comic birthday"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/animal-party",
    N_("Animal party"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/cherry-picnic",
    N_("Cherry picnic"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/forest-party",
    N_("Party in the forest"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/eighth-of-march",
    N_("Mimosa for 8 March"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/martisor",
    N_("First day of spring"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/sunshine",
    N_("You are sunshine"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/tea-at-four",
    N_("Tea at four"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/fig-dinner",
    N_("Figs and wine"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/cocktail-evening",
    N_("Cocktail evening"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/disco-thirty",
    N_("Disco birthday"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/football-birthday",
    N_("Football birthday"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/striped-birthday",
    N_("Striped birthday"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/pink-bows",
    N_("Pink bows"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/midsummer-supper",
    N_("Midsummer supper"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/graduation",
    N_("Graduation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/hello-little-one",
    N_("Hello, little one"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/we-moved",
    N_("We moved"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/still-you",
    N_("Still you"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/wildflower-thank-you",
    N_("Thank you with wild flowers"), N_("Wide card"), GIMP_DESIGN_CELEBRATE },
  { "card/little-thank-you",
    N_("A little thank you"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/easter-wreath",
    N_("Easter wreath"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/winter-wreath",
    N_("Winter wreath"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "poster/merry-and-bright",
    N_("Merry and bright"), N_("Poster"), GIMP_DESIGN_CELEBRATE },
  { "poster/hello-new-year",
    N_("Hello, new year"), N_("Poster"), GIMP_DESIGN_CELEBRATE },
  { "document/poppy-letter",
    N_("Letter with poppies"), N_("A4 page"), GIMP_DESIGN_CELEBRATE },
  { "document/winter-letter",
    N_("Winter letter"), N_("A4 page"), GIMP_DESIGN_CELEBRATE },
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
  { "card/thank-you",
    N_("Thank you"), N_("A6 card"), GIMP_DESIGN_CELEBRATE },
  { "card/christmas-card",
    N_("Christmas card"), N_("A5 card"), GIMP_DESIGN_CELEBRATE },
  { "poster/in-our-class",
    N_("In our class"), N_("Poster"), GIMP_DESIGN_WORK },
  { "presentation/science-project",
    N_("Science project"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/big-plan",
    N_("A big plan"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/three-numbers",
    N_("Three numbers"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/quiet-places",
    N_("Quiet places"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/one-quote",
    N_("A quote on a slide"), N_("Slide"), GIMP_DESIGN_WORK },
  { "document/cv-green",
    N_("Résumé with a photo"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/cv-plain",
    N_("Plain résumé"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/diploma",
    N_("Diploma"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/certificate",
    N_("Certificate"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/star-of-the-week",
    N_("Star of the week"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/week-plan",
    N_("Plan for the week"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/month-plan",
    N_("Plan for the month"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/to-do-list",
    N_("To-do list"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "poster/what-goes-where",
    N_("What goes where"), N_("Poster"), GIMP_DESIGN_WORK },
  { "business/slow-magazine",
    N_("Magazine cover with a face"), N_("Magazine cover"), GIMP_DESIGN_WORK },
  { "business/table-magazine",
    N_("Food magazine cover"), N_("Magazine cover"), GIMP_DESIGN_WORK },
  { "poster/contact-sheet",
    N_("Contact sheet"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "story/photo-booth",
    N_("Photo booth"), N_("Story"), GIMP_DESIGN_PHOTOS },
  { "poster/vision-board",
    N_("Vision board"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "poster/greetings-by-post",
    N_("Postage stamps"), N_("Poster"), GIMP_DESIGN_PHOTOS },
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
  { "story/scrapbook",
    N_("Scrapbook"), N_("Story"), GIMP_DESIGN_PHOTOS },
  { "story/month-in-photos",
    N_("A month in photos"), N_("Story"), GIMP_DESIGN_PHOTOS },
  { "poster/faces",
    N_("Three faces"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "poster/sunday-drive",
    N_("Sunday drive"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "logo/bakehouse",
    N_("Bakery logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/slow-radio",
    N_("Radio logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/casa-verde",
    N_("Plant shop logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/highline",
    N_("Architect logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/mellow",
    N_("Soft round logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/signature",
    N_("Signature logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "business/card-flowers",
    N_("Business card with flowers"), N_("Small card"), GIMP_DESIGN_BRAND },
  { "business/card-hills",
    N_("Business card with hills"), N_("Small card"), GIMP_DESIGN_BRAND },
  { "business/card-monogram",
    N_("Business card with a letter"), N_("Small card"), GIMP_DESIGN_BRAND },
  { "business/card-script",
    N_("Handwritten business card"), N_("Small card"), GIMP_DESIGN_BRAND },
  { "business/loyalty-card",
    N_("Tenth coffee is free"), N_("Small card"), GIMP_DESIGN_BRAND },
  { "business/business-card",
    N_("Business card"), N_("Small card"), GIMP_DESIGN_BRAND },
  { "poster/four-moods",
    N_("Four moods"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/our-song",
    N_("Our song"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/cat-not-impressed",
    N_("In the museum"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/good-day-receipt",
    N_("One good day"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/slow-down",
    N_("Slow down"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/mountain-travel",
    N_("Go to the mountains"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/sea-you-soon",
    N_("Sea you soon"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/but-first-coffee",
    N_("But first, coffee"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/good-boy",
    N_("Good boy"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/read-more-books",
    N_("Read more books"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/i-saw-that",
    N_("I saw that"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/loud",
    N_("Loud"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/rain-again",
    N_("Rain again"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/kitchen-rules",
    N_("Kitchen rules"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/night-train",
    N_("Night train"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/front-page",
    N_("Front page"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/wanted",
    N_("Wanted poster"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/delta",
    N_("The Delta"), N_("Poster"), GIMP_DESIGN_WALL }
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

  return design_get_file (design, ".xcf.xz");
}

GFile *
gimp_design_get_preview (const GimpDesign *design)
{
  g_return_val_if_fail (design != NULL, NULL);

  return design_get_file (design, ".png");
}

/*  A template is an XCF file inside of an XZ file. Plug-ins could open it, and its
 *  photos, but each of them is a program that has to be started first, which takes
 *  longer than all the rest
 */
static GBytes *
design_unpack (GFile   *file,
               GError **error)
{
  lzma_stream  stream = LZMA_STREAM_INIT;
  GByteArray  *result;
  gchar       *data;
  gsize        size;
  guint8      *buffer;
  lzma_ret     state;

  if (! g_file_load_contents (file, NULL, &data, &size, NULL, error))
    return NULL;

  if (lzma_stream_decoder (&stream, UINT64_MAX, LZMA_CONCATENATED) != LZMA_OK)
    {
      g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_NOMEM,
                           _("There is not enough memory."));
      g_free (data);
      return NULL;
    }

  result = g_byte_array_new ();
  buffer = g_malloc (UNPACK_SIZE);

  stream.next_in  = (const guint8 *) data;
  stream.avail_in = size;

  do
    {
      stream.next_out  = buffer;
      stream.avail_out = UNPACK_SIZE;

      state = lzma_code (&stream, LZMA_FINISH);

      g_byte_array_append (result, buffer, UNPACK_SIZE - stream.avail_out);
    }
  while (state == LZMA_OK);

  lzma_end (&stream);
  g_free (buffer);
  g_free (data);

  if (state != LZMA_STREAM_END)
    {
      g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                           _("The file is damaged."));
      g_byte_array_unref (result);
      return NULL;
    }

  return g_byte_array_free_to_bytes (result);
}

typedef struct
{
  GimpDrawable *drawable;
  GFile        *file;
  guchar       *pixels;      /*  one of these two is set, if it worked  */
  GdkPixbuf    *pixbuf;
  gint          width;
  gint          height;
} DesignPicture;

/*  On another thread  */
static void
design_picture_decode (DesignPicture *picture,
                       gpointer       data)
{
  gchar *path = g_file_get_path (picture->file);

  if (! path)
    return;

#ifdef HAVE_LIBWEBP
  if (g_str_has_suffix (path, ".webp"))
    {
      gchar *contents;
      gsize  size;

      if (g_file_get_contents (path, &contents, &size, NULL))
        {
          picture->pixels = WebPDecodeRGBA ((const guint8 *) contents, size,
                                            &picture->width, &picture->height);
          g_free (contents);
        }
    }
  else
#endif
    {
      picture->pixbuf = gdk_pixbuf_new_from_file (path, NULL);

      if (picture->pixbuf)
        {
          picture->width  = gdk_pixbuf_get_width  (picture->pixbuf);
          picture->height = gdk_pixbuf_get_height (picture->pixbuf);
        }
    }

  g_free (path);
}

/*  Into its layer. If it could not be read above, a plug-in may know how  */
static gboolean
design_picture_insert (DesignPicture *picture,
                       GimpContext   *context)
{
  GeglBuffer    *buffer = gimp_drawable_get_buffer (picture->drawable);
  GeglRectangle  rect   = { 0, 0, picture->width, picture->height };

  if (picture->pixels)
    {
      gegl_buffer_set (buffer, &rect, 0, babl_format ("R'G'B'A u8"),
                       picture->pixels, GEGL_AUTO_ROWSTRIDE);
    }
  else if (picture->pixbuf)
    {
      gegl_buffer_set (buffer, &rect, 0,
                       babl_format (gdk_pixbuf_get_has_alpha (picture->pixbuf) ?
                                    "R'G'B'A u8" : "R'G'B' u8"),
                       gdk_pixbuf_read_pixels (picture->pixbuf),
                       gdk_pixbuf_get_rowstride (picture->pixbuf));
    }
  else
    {
      GimpImage         *image;
      GimpPDBStatusType  status;

      image = file_open_image (context->gimp, context, NULL,
                               picture->file, 0, 0, TRUE, FALSE, NULL,
                               GIMP_RUN_NONINTERACTIVE, NULL,
                               &status, NULL, NULL);
      if (! image)
        return FALSE;

      gimp_gegl_buffer_copy (gimp_drawable_get_buffer (gimp_image_get_layer_iter (image)->data),
                             NULL, GEGL_ABYSS_NONE, buffer, NULL);
      g_object_unref (image);
    }

  gimp_drawable_update_all (picture->drawable);

  return TRUE;
}

/*  Puts the photos into a design that was just opened. It returns whether all
 *  of them were there, without one its place stays empty.
 */
static gboolean
design_add_pictures (GimpImage   *image,
                     GimpContext *context)
{
  GThreadPool *pool;
  GList       *layers;
  GList       *pictures = NULL;
  GList       *iter;
  gboolean     complete = TRUE;

  layers = gimp_image_get_layer_list (image);

  for (iter = layers; iter; iter = g_list_next (iter))
    {
      const GimpParasite *parasite = gimp_item_parasite_find (iter->data,
                                                              PICTURE_PARASITE);
      const gchar        *data;
      gchar              *name;
      gchar              *base;
      guint32             size;

      if (! parasite)
        continue;

      /*  not in one line: size could be read before it is set  */
      data = gimp_parasite_get_data (parasite, &size);
      name = g_strndup (data, size);
      base = g_path_get_basename (name);

      if (! strcmp (name, base))
        {
          DesignPicture *picture = g_new0 (DesignPicture, 1);

          picture->drawable = iter->data;
          picture->file     = gimp_data_directory_file (DESIGNS_DIR,
                                                        "pictures", name, NULL);
          pictures = g_list_prepend (pictures, picture);
        }
      else
        {
          complete = FALSE;
        }

      g_free (base);
      g_free (name);
    }

  g_list_free (layers);

  /*  threads of its own, shared ones would be waited for a second longer  */
  pool = g_thread_pool_new ((GFunc) design_picture_decode, NULL,
                            CLAMP (g_get_num_processors (), 1, 6), TRUE, NULL);
  for (iter = pictures; iter; iter = g_list_next (iter))
    g_thread_pool_push (pool, iter->data, NULL);

  /*  waits for all of them  */
  g_thread_pool_free (pool, FALSE, TRUE);

  for (iter = pictures; iter; iter = g_list_next (iter))
    {
      DesignPicture *picture = iter->data;

      if (design_picture_insert (picture, context))
        gimp_item_parasite_detach (GIMP_ITEM (picture->drawable),
                                   PICTURE_PARASITE, FALSE);
      else
        complete = FALSE;

#ifdef HAVE_LIBWEBP
      if (picture->pixels)
        WebPFree (picture->pixels);
#endif
      g_clear_object (&picture->pixbuf);
      g_object_unref (picture->file);
      g_free (picture);
    }

  g_list_free (pictures);

  return complete;
}

/*  As a new image, so that saving never overwrites the template. @complete:
 *  whether all of its photos were there
 */
GimpImage *
gimp_design_load (const GimpDesign  *design,
                  GimpContext       *context,
                  gboolean          *complete,
                  GError           **error)
{
  GimpImage    *image;
  GInputStream *stream;
  GBytes       *bytes;
  GFile        *file;
  gboolean      all;

  g_return_val_if_fail (design != NULL, NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (error == NULL || *error == NULL, NULL);

  file  = gimp_design_get_file (design);
  bytes = design_unpack (file, error);
  g_object_unref (file);

  if (! bytes)
    return NULL;

  stream = g_memory_input_stream_new_from_bytes (bytes);
  image  = xcf_load_stream (context->gimp, stream, NULL, NULL, error);
  g_object_unref (stream);
  g_bytes_unref (bytes);

  if (! image)
    {
      if (error && ! *error)
        g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                             _("The file is damaged."));
      return NULL;
    }

  all = design_add_pictures (image, context);

  if (complete)
    *complete = all;

  gimp_image_undo_free (image);

  while (! gimp_image_undo_is_enabled (image))
    gimp_image_undo_thaw (image);

  gimp_image_clean_all (image);
  gimp_image_invalidate_all (image);
  gimp_image_flush (image);

  return image;
}

/*  It is only shown when its photos are in it  */
GimpImage *
gimp_design_open (const GimpDesign   *design,
                  GimpContext        *context,
                  GObject            *monitor,
                  GimpPDBStatusType  *status,
                  GError            **error)
{
  GimpImage *image;
  gboolean   complete;

  g_return_val_if_fail (design != NULL, NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (status != NULL, NULL);

  image = gimp_design_load (design, context, &complete, error);

  *status = image ? GIMP_PDB_SUCCESS : GIMP_PDB_EXECUTION_ERROR;

  if (! image)
    return NULL;

  if (! complete)
    g_printerr ("A photo of the template '%s' is missing.\n", design->path);

  /*  the display owns the image then  */
  if (gimp_create_display (context->gimp, image, gimp_unit_pixel (), 1.0,
                           monitor))
    g_object_unref (image);

  return image;
}

static gchar *
get_plain (const gchar *text)
{
  gchar *folded = g_utf8_casefold (text, -1);
  gchar *plain  = g_str_to_ascii (folded, NULL);

  /*  a script that has no letters for this stays as it is  */
  if (strchr (plain, '?') && ! strchr (folded, '?'))
    {
      g_free (plain);
      return folded;
    }

  g_free (folded);

  return plain;
}

/*  Whether a word begins with @word: "ring" is not looked for in "spring"  */
static gboolean
has_word (const gchar *text,
          const gchar *word)
{
  const gchar *found = text;

  while ((found = strstr (found, word)))
    {
      if (found == text ||
          ! g_unichar_isalnum (g_utf8_get_char (g_utf8_prev_char (found))))
        return TRUE;

      found = g_utf8_next_char (found);
    }

  return FALSE;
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

  /*  English words work as well, whatever the language is, and so do words
   *  without their accents
   */
  known  = g_strjoin (" ",
                      gettext (design->name), design->name,
                      gettext (design->format), design->format,
                      gettext (purposes[design->purpose]), design->path,
                      *other_words[design->purpose] ?
                      gettext (other_words[design->purpose]) : "",
                      other_words[design->purpose], NULL);
  folded = get_plain (known);
  wanted = get_plain (text);
  words  = g_strsplit_set (wanted, " \t", -1);

  for (i = 0; words[i] && matches; i++)
    matches = has_word (folded, words[i]);

  g_strfreev (words);
  g_free (wanted);
  g_free (folded);
  g_free (known);

  return matches;
}
