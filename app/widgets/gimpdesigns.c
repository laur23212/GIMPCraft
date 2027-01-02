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
 *          Releases only have the previews. The other files are in a folder of
 *          the user, where they can be deleted, see template_store.py. One that
 *          is not there is downloaded when it is opened.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio layout | created
 */

#include "config.h"

#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>
#include <json-glib/json-glib.h>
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

#include "pdb/gimppdb.h"
#include "pdb/gimpprocedure.h"

#include "file/file-open.h"

#include "xcf/xcf.h"

#include "gimpdesigns.h"

#include "gimp-intl.h"


#define UNPACK_SIZE      (1 << 20)
#define DESIGNS_DIR      "design-templates"
/*  one path in each line, in the folder of the user  */
#define DELETED_FILE     "deleted.txt"
/*  next to an own template, what it is  */
#define NOTE_ENDING      ".json"
#define LISTENER_KEY     "gimp-designs-changed"
#define GET_PROCEDURE    "python-fu-get-templates"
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
  N_("Work and documents"),
  N_("Logos and business cards"),
  N_("For the wall"),
  N_("Bookmarks"),
  N_("Books, magazines and music"),
  N_("Tickets and labels"),
  N_("Banners and wallpapers"),
  N_("Calendars and planners"),
  N_("Diplomas and certificates"),
  N_("University diplomas"),
  N_("Conferences"),
  N_("Seating plans and table numbers"),
  N_("Baby and christening"),
  N_("Nursery and kindergarten"),
  N_("Primary, middle and high school"),
  N_("University and teachers"),
  N_("My templates")
};

/*  Other words that people look for, in the order of GimpDesignPurpose.
 *  Translators: any number of words, they are never shown.
 */
static const gchar * const other_words[] =
{
  "",
  N_("wedding marriage bride groom married engagement"),
  N_("birthday party invitation greeting card present love"),
  N_("photo picture collage album family"),
  N_("sale shop business price menu restaurant cafe advertisement"),
  N_("event poster flyer concert festival show"),
  N_("instagram facebook post story quote"),
  N_("video youtube thumbnail channel"),
  N_("job work office company document presentation report plan"),
  N_("logo brand company business card"),
  N_("poster picture print room"),
  N_("bookmark book reading page library"),
  N_("cover book novel cookbook notebook magazine album podcast playlist"),
  N_("ticket voucher coupon label tag badge sticker"),
  N_("banner header channel wallpaper background stream youtube "
     "facebook linkedin email"),
  N_("calendar planner plan week month day habit budget"),
  N_("diploma certificate award prize "
     "medal winner contest graduation school"),
  N_("university academic degree diploma bachelor "
     "master doctor professor student scholarship conference"),
  N_("conference congress symposium seminar summit "
     "speaker participation certificate poster program"),
  N_("seating chart plan table number guest list "
     "wedding christening party dinner"),
  N_("baby birth newborn girl boy gender reveal shower "
     "pregnancy christening baptism first year haircut"),
  N_("kindergarten nursery children toddler group teacher "
     "alphabet numbers worksheet education pedagogy"),
  N_("school class classroom lesson pupil timetable exam "
     "worksheet homework graduation education pedagogy"),
  N_("university college student teacher professor course "
     "thesis exam research lesson education pedagogy"),
  ""
};

/*  in the order in which they are shown  */
static const GimpDesign designs[] =
{
  { "card/magnolia-wedding",
    N_("Magnolia wedding"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/spring-wedding",
    N_("Spring wedding"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/summer-wedding",
    N_("Summer wedding"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/autumn-wedding",
    N_("Autumn wedding"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/passport-wedding",
    N_("Wedding invitation like a passport"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/firefly-wedding",
    N_("Wedding invitation with fireflies"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/letter-wedding",
    N_("Wedding invitation with a sealed letter"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/ask-godparents",
    N_("Will you be our godparents?"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/wedding-reply",
    N_("Reply card for the wedding"), N_("Wide card"), GIMP_DESIGN_WEDDING },
  { "card/winter-wedding-roses",
    N_("Winter wedding"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/champagne-wishes",
    N_("Champagne wishes"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "card/wildflower-arch",
    N_("Wildflower arch"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_WEDDING },
  { "story/boho-phone-invitation",
    N_("Boho invitation for the phone"), N_("Phone, tall"), GIMP_DESIGN_WEDDING },
  { "sign/welcome-white-roses",
    N_("Welcome sign, white roses"), N_("Large sign"), GIMP_DESIGN_WEDDING },
  { "sign/welcome-peach-peonies",
    N_("Welcome sign, peach peonies"), N_("Large sign"), GIMP_DESIGN_WEDDING },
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
  { "sign/seating-peonies",
    N_("Seating plan with peonies"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-arch",
    N_("Seating plan, green arch"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-black-gold",
    N_("Seating plan, black and gold"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-hanging-cards",
    N_("Seating plan on hanging cards"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-fireflies",
    N_("Seating plan with fireflies"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "card/table-firefly",
    N_("Table number with fireflies"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "sign/seating-vineyard",
    N_("Seating plan from the vineyard"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "card/table-violin",
    N_("Table number with a violin"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "document/place-cards-page",
    N_("Place cards to cut out"), N_("A4 page"), GIMP_DESIGN_SEATING },
  { "sign/seating-floor-plan",
    N_("Plan of the room with tables"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-alphabet",
    N_("Guests from A to Z"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-departures",
    N_("Seating plan, departures board"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-teddy",
    N_("Christening seating plan"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-lavender",
    N_("Seating plan with lavender"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/seating-conference-dinner",
    N_("Conference dinner tables"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "card/table-peonies",
    N_("Table number with flowers"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-deco",
    N_("Table number, green and gold"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-eucalyptus",
    N_("Table number in a wreath"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-tall-number",
    N_("Very large table number"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-wine-label",
    N_("Table number, wine label"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-old-book",
    N_("Table number, old book"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-starry",
    N_("Table number, starry night"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-city-postcard",
    N_("Table number, postcard"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-teddy",
    N_("Table number with a teddy"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-autumn",
    N_("Table number, autumn"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/table-modern",
    N_("Table with the names of guests"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "document/table-numbers-page",
    N_("Four table numbers to cut out"), N_("A4 page"), GIMP_DESIGN_SEATING },
  { "card/tile-table-number",
    N_("Table number with blue tiles"), N_("Table card"), GIMP_DESIGN_SEATING },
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
    N_("Seating plan"), N_("Large sign"), GIMP_DESIGN_SEATING },
  { "sign/lemon-bar",
    N_("Drinks sign"), N_("Large sign"), GIMP_DESIGN_WEDDING },
  { "card/ribbon-table-number",
    N_("Table number with a bow"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/lemon-table-number",
    N_("Table number with lemons"), N_("Table card"), GIMP_DESIGN_SEATING },
  { "card/olive-table-number",
    N_("Table number with olives"), N_("Table card"), GIMP_DESIGN_SEATING },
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
  { "instagram-post/myth-or-truth",
    N_("Myth or truth"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/monday-bingo",
    N_("Monday bingo"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/inner-weather",
    N_("Weather of my mood"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/search-bar",
    N_("What everybody searches for"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/phone-note",
    N_("Shopping note on a phone"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/camera-screen",
    N_("Before the photo"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/morning-light",
    N_("Morning light"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/ask-me-anything",
    N_("Ask me anything"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/pile-of-prints",
    N_("A pile of prints"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/first-sip",
    N_("First sip"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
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
  { "instagram-post/no",
    N_("No is a whole sentence"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/be-soft",
    N_("Be soft"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/free-stuff",
    N_("Free stuff"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/note-to-everyone",
    N_("Note to everyone"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/still-here",
    N_("Five stars"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/tonight",
    N_("Tonight, in a glow"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "instagram-post/today-menu",
    N_("Menu on a blackboard"), N_("Instagram post"), GIMP_DESIGN_SOCIAL },
  { "story/link-in-bio-sunny",
    N_("Sunny links"), N_("Link page"), GIMP_DESIGN_SOCIAL },
  { "story/link-in-bio-night",
    N_("Night links"), N_("Link page"), GIMP_DESIGN_SOCIAL },
  { "story/pin-lemon-pie",
    N_("Lemon pie"), N_("Pinterest pin"), GIMP_DESIGN_SOCIAL },
  { "story/pin-weekend-bag",
    N_("Weekend bag"), N_("Pinterest pin"), GIMP_DESIGN_SOCIAL },
  { "story/pin-warm-room",
    N_("Warm room"), N_("Pinterest pin"), GIMP_DESIGN_SOCIAL },
  { "story/three-days",
    N_("Three days left"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "story/now-playing",
    N_("Now playing"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "story/too-early-for-cake",
    N_("Too early for cake"), N_("Story"), GIMP_DESIGN_SOCIAL },
  { "thumbnail/game-review",
    N_("Game review"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/versus",
    N_("One against the other"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/top-ten",
    N_("Top ten"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/lets-play",
    N_("Let’s play"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/piggy-savings",
    N_("Saving money"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/room-makeover",
    N_("Room before and after"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/cold-case",
    N_("Unsolved case"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/ten-minute-workout",
    N_("Ten minutes of exercise"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/robots-explained",
    N_("AI for grandmothers"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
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
  { "thumbnail/seven-mistakes",
    N_("Seven mistakes"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/cheap-coffee",
    N_("Cheap or expensive"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "thumbnail/ten-hours",
    N_("Ten hours of sleep"), N_("Video thumbnail"), GIMP_DESIGN_VIDEO },
  { "document/storyboard",
    N_("Storyboard"), N_("Wide A4 page"), GIMP_DESIGN_VIDEO },
  { "poster/unplugged",
    N_("Unplugged"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/the-fox-who-stayed",
    N_("A film with a fox"), N_("Movie poster"), GIMP_DESIGN_EVENT },
  { "poster/game-day",
    N_("Game day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "instagram-post/admit-one",
    N_("Admit one"), N_("Instagram post"), GIMP_DESIGN_EVENT },
  { "poster/museum-night",
    N_("Night of the museums"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/harvest-day",
    N_("Harvest day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/city-run",
    N_("City run"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/christmas-market",
    N_("Christmas market"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/forest-cleanup",
    N_("Cleaning up the forest"), N_("Poster"), GIMP_DESIGN_EVENT },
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
  { "diploma/conference-blue-waves",
    N_("Certificate with blue waves"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "diploma/keynote-speaker",
    N_("Keynote speaker"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "diploma/medical-congress-certificate",
    N_("Medical congress"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "diploma/byzantine-symposium",
    N_("Byzantine symposium"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "ticket/conference-badge",
    N_("Conference badge"), N_("Badge"), GIMP_DESIGN_CONFERENCE },
  { "instagram-post/speaker-announcement",
    N_("This is our speaker"), N_("Instagram post"), GIMP_DESIGN_CONFERENCE },
  { "sign/room-directions",
    N_("Signpost to the rooms"), N_("Large sign"), GIMP_DESIGN_CONFERENCE },
  { "poster/psychology-conference",
    N_("Psychology conference"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/farming-forum",
    N_("Forum for young farmers"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "diploma/tech-summit-certificate",
    N_("Technology summit"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "diploma/best-poster-award",
    N_("Best poster award"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "diploma/organizer-thanks",
    N_("Thanks to the organizers"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "diploma/session-moderator",
    N_("Session moderator"), N_("A4 page"), GIMP_DESIGN_CONFERENCE },
  { "diploma/teachers-conference",
    N_("Teachers' conference"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "poster/history-symposium",
    N_("History symposium"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/heart-congress",
    N_("Cardiology congress"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/thinking-machines",
    N_("Artificial intelligence conference"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/climate-conference",
    N_("Climate conference"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/education-conference",
    N_("Education conference"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/women-who-lead",
    N_("Women who lead"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/architecture-talks",
    N_("Architecture talks"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/literature-colloquium",
    N_("Literature colloquium"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/startup-summit",
    N_("Startup summit"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/call-for-papers",
    N_("Call for papers"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/conference-programme",
    N_("Conference program"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/business-day",
    N_("Business day"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "document/nursery-day-sheet",
    N_("My day at the nursery"), N_("A4 page"), GIMP_DESIGN_NURSERY },
  { "document/class-timetable",
    N_("School timetable"), N_("Wide A4 page"), GIMP_DESIGN_SCHOOL },
  { "poster/multiplication-table",
    N_("Multiplication table"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/alphabet-poster",
    N_("The alphabet with pictures"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "poster/research-poster",
    N_("Research poster"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "document/teacher-week",
    N_("Week of a teacher"), N_("Wide A4 page"), GIMP_DESIGN_CAMPUS },
  { "poster/solar-system",
    N_("Solar system"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "document/exam-countdown",
    N_("Study plan for the final exam"), N_("A4 page"), GIMP_DESIGN_SCHOOL },
  { "poster/periodic-table",
    N_("Periodic table"), N_("Wide A4 page"), GIMP_DESIGN_SCHOOL },
  { "poster/punctuation-marks",
    N_("Punctuation marks"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/figures-of-speech",
    N_("Figures of speech"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/roman-numerals",
    N_("Roman numerals"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/food-plate",
    N_("Healthy plate"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/literary-genres",
    N_("Literary genres"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/units-staircase",
    N_("Units of length on stairs"), N_("Wide A4 page"), GIMP_DESIGN_SCHOOL },
  { "poster/nursery-routine",
    N_("Our day at the nursery"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "sign/group-door-sign",
    N_("Name of the group on the door"), N_("Large sign"), GIMP_DESIGN_NURSERY },
  { "poster/farm-sounds",
    N_("What the animals say"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "poster/week-caterpillar",
    N_("Days of the week with a caterpillar"), N_("Wide A4 page"), GIMP_DESIGN_NURSERY },
  { "poster/four-seasons",
    N_("The four seasons"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "document/scissors-practice",
    N_("Cutting along the line"), N_("Worksheet"), GIMP_DESIGN_NURSERY },
  { "document/shadow-match",
    N_("Find the shadow"), N_("Worksheet"), GIMP_DESIGN_NURSERY },
  { "document/color-the-castle",
    N_("Castle to color"), N_("Worksheet"), GIMP_DESIGN_NURSERY },
  { "document/color-cards",
    N_("Color cards to cut out"), N_("A4 page"), GIMP_DESIGN_NURSERY },
  { "document/settling-in-guide",
    N_("First week at the nursery"), N_("A4 page"), GIMP_DESIGN_NURSERY },
  { "poster/nursery-enrolment",
    N_("Nursery enrolment"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "poster/counting-poster",
    N_("Counting to ten"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "poster/shapes-poster",
    N_("Friendly shapes"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "poster/feelings-poster",
    N_("How do you feel today?"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "sign/today-board",
    N_("Today is... calendar for the class"), N_("Large sign"), GIMP_DESIGN_NURSERY },
  { "poster/class-helpers",
    N_("Helpers of the day"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "document/coat-hook-labels",
    N_("Labels for the coat hooks"), N_("A4 page"), GIMP_DESIGN_NURSERY },
  { "card/kindergarten-show",
    N_("Kindergarten show"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_NURSERY },
  { "document/letter-tracing",
    N_("Tracing letters"), N_("Worksheet"), GIMP_DESIGN_NURSERY },
  { "poster/hand-washing",
    N_("Washing hands in six steps"), N_("Poster"), GIMP_DESIGN_NURSERY },
  { "sign/first-school-day",
    N_("First day of school"), N_("Sign"), GIMP_DESIGN_SCHOOL },
  { "document/reading-journal",
    N_("Reading journal"), N_("A4 page"), GIMP_DESIGN_SCHOOL },
  { "poster/star-path-chart",
    N_("Path of stars for good deeds"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/parts-of-speech",
    N_("Parts of speech"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "document/sums-worksheet",
    N_("Sums up to twenty"), N_("Worksheet"), GIMP_DESIGN_SCHOOL },
  { "instagram-post/parents-meeting",
    N_("Parents' meeting"), N_("Instagram post"), GIMP_DESIGN_SCHOOL },
  { "poster/class-birthdays",
    N_("Birthdays of the class"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/telling-time",
    N_("What time is it?"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/write-it-right",
    N_("Spelling with a hyphen"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "sign/water-cycle",
    N_("Water cycle"), N_("Large sign"), GIMP_DESIGN_SCHOOL },
  { "poster/fractions-poster",
    N_("Fractions with pizza"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "document/book-report",
    N_("Book report"), N_("A4 page"), GIMP_DESIGN_SCHOOL },
  { "poster/stop-bullying",
    N_("Stop bullying"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "sign/romania-timeline",
    N_("Romanian history timeline"), N_("Large sign"), GIMP_DESIGN_SCHOOL },
  { "poster/lab-rules",
    N_("Rules in the laboratory"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/geometry-formulas",
    N_("Areas and perimeters"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "document/essay-in-five",
    N_("Essay in five steps"), N_("A4 page"), GIMP_DESIGN_SCHOOL },
  { "poster/career-day",
    N_("Career day"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/freshers-ball",
    N_("Freshers' ball"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "card/graduation-ceremony",
    N_("Graduation ceremony"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_SCHOOL },
  { "document/notes-page",
    N_("Page for class notes"), N_("A4 page"), GIMP_DESIGN_SCHOOL },
  { "document/school-magazine",
    N_("School magazine"), N_("A4 page"), GIMP_DESIGN_SCHOOL },
  { "presentation/thesis-defense",
    N_("Thesis defense"), N_("Slide"), GIMP_DESIGN_CAMPUS },
  { "presentation/research-results",
    N_("Research results"), N_("Slide"), GIMP_DESIGN_CAMPUS },
  { "document/practice-journal",
    N_("Journal of teaching practice"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "poster/citation-guide",
    N_("How to cite sources"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "document/thesis-plan",
    N_("Plan for the bachelor thesis"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "poster/learning-cycle",
    N_("Learning by experience"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "document/portfolio-cover",
    N_("Cover of a portfolio"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "poster/student-clubs-fair",
    N_("Fair of the student clubs"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "document/course-outline",
    N_("Course outline"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "poster/public-lecture",
    N_("Public lecture"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "poster/admission-poster",
    N_("University admission"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "document/thesis-cover",
    N_("Cover of a thesis"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "story/exam-session",
    N_("Exam session"), N_("Story"), GIMP_DESIGN_CAMPUS },
  { "poster/semester-abroad",
    N_("Questions about a semester abroad"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "document/attendance-sheet",
    N_("Attendance sheet"), N_("Wide A4 page"), GIMP_DESIGN_CAMPUS },
  { "document/grading-rubric",
    N_("Grading rubric"), N_("Wide A4 page"), GIMP_DESIGN_CAMPUS },
  { "document/notes-for-home",
    N_("Notes for the parents"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "document/exit-tickets",
    N_("Exit tickets"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "document/lesson-observation",
    N_("Lesson observation"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "poster/bloom-pyramid",
    N_("Bloom's taxonomy"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "document/know-want-learned",
    N_("I know, I want to know, I learned"), N_("Wide A4 page"), GIMP_DESIGN_CAMPUS },
  { "poster/active-methods",
    N_("Six active teaching methods"), N_("Poster"), GIMP_DESIGN_CAMPUS },
  { "poster/open-school",
    N_("Open school"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "poster/wellness-day",
    N_("Wellness day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/cooking-workshop",
    N_("Cooking workshop"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/leadership-workshop",
    N_("Leadership workshop"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/photography-workshop",
    N_("Photography workshop"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/health-forum",
    N_("Health forum"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/marketing-conference",
    N_("Marketing conference"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/online-conference",
    N_("Online conference"), N_("Poster"), GIMP_DESIGN_CONFERENCE },
  { "poster/variety-show",
    N_("Variety show"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/sunset-cinema",
    N_("Cinema under the stars"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/print-fair",
    N_("Print fair"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/street-art",
    N_("Street art festival"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/paint-and-wine",
    N_("Paint and wine"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/cookie-day",
    N_("Cookie day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/craft-club",
    N_("Craft club"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/sports-day",
    N_("Sports day"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/paper-night",
    N_("Paper night"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/big-idea",
    N_("Big idea"), N_("Poster"), GIMP_DESIGN_EVENT },
  { "poster/perfume-poster",
    N_("Perfume"), N_("Poster"), GIMP_DESIGN_SELL },
  { "instagram-post/serum-benefits",
    N_("Face serum with benefits"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "poster/headphones-poster",
    N_("Headphones"), N_("Poster"), GIMP_DESIGN_SELL },
  { "poster/sneakers-poster",
    N_("Sneakers on sale"), N_("Poster"), GIMP_DESIGN_SELL },
  { "poster/pizza-poster",
    N_("Pizza poster"), N_("Poster"), GIMP_DESIGN_SELL },
  { "instagram-post/black-friday",
    N_("Black Friday"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "poster/ice-cream-poster",
    N_("Ice cream poster"), N_("Poster"), GIMP_DESIGN_SELL },
  { "business/lunch-menu",
    N_("Lunch menu for the week"), N_("A4 page"), GIMP_DESIGN_SELL },
  { "business/salon-prices",
    N_("Price list of a hair salon"), N_("A4 page"), GIMP_DESIGN_SELL },
  { "sign/back-soon",
    N_("Back in a few minutes"), N_("Sign"), GIMP_DESIGN_SELL },
  { "poster/honey-poster",
    N_("Honey from the beekeeper"), N_("Poster"), GIMP_DESIGN_SELL },
  { "poster/coffee-bag-poster",
    N_("Coffee beans"), N_("Poster"), GIMP_DESIGN_SELL },
  { "instagram-post/candle-post",
    N_("Scented candle"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "poster/watch-poster",
    N_("Wrist watch"), N_("Poster"), GIMP_DESIGN_SELL },
  { "poster/phone-launch",
    N_("New phone"), N_("Poster"), GIMP_DESIGN_SELL },
  { "poster/chocolate-poster",
    N_("Chocolate"), N_("Poster"), GIMP_DESIGN_SELL },
  { "instagram-post/handbag-post",
    N_("Handbag"), N_("Instagram post"), GIMP_DESIGN_SELL },
  { "poster/juice-poster",
    N_("Fresh juice"), N_("Poster"), GIMP_DESIGN_SELL },
  { "instagram-post/armchair-sale",
    N_("Armchair on sale"), N_("Instagram post"), GIMP_DESIGN_SELL },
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
  { "poster/home-for-sale",
    N_("Home for sale"), N_("Flyer"), GIMP_DESIGN_SELL },
  { "poster/we-clean",
    N_("We clean"), N_("Flyer"), GIMP_DESIGN_SELL },
  { "poster/guitar-lessons",
    N_("Guitar lessons"), N_("Flyer"), GIMP_DESIGN_SELL },
  { "document/bakery-invoice",
    N_("Warm invoice"), N_("Invoice"), GIMP_DESIGN_SELL },
  { "document/invoice",
    N_("Simple invoice"), N_("Invoice"), GIMP_DESIGN_SELL },
  { "document/brochure-outside",
    N_("Brochure, outside"), N_("Folded brochure"), GIMP_DESIGN_SELL },
  { "document/brochure-inside",
    N_("Brochure, inside"), N_("Folded brochure"), GIMP_DESIGN_SELL },
  { "shirt/nap-enthusiast",
    N_("Nap enthusiast"), N_("T-shirt print"), GIMP_DESIGN_SELL },
  { "shirt/not-a-morning-person",
    N_("Not a morning person"), N_("T-shirt print"), GIMP_DESIGN_SELL },
  { "card/neon-eighteen",
    N_("Neon eighteen"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/vinyl-thirty",
    N_("Thirty on vinyl"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/forty-label",
    N_("Forty, limited edition"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/golden-fifty",
    N_("Golden fifty"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/red-eggs-easter",
    N_("Easter card with red eggs"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/christmas-window",
    N_("Christmas at the window"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "document/love-coupons",
    N_("Love coupons"), N_("A4 page"), GIMP_DESIGN_CELEBRATE },
  { "card/silver-wedding",
    N_("Silver wedding"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/gone-fishing",
    N_("Birthday of a fisherman"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/under-the-sea",
    N_("Birthday under the sea"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/pizza-party",
    N_("Pizza party"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/sixty-in-the-garden",
    N_("Sixty in the garden"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/seventy-with-photo",
    N_("Seventy with a photo"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/wine-birthday",
    N_("Birthday with wine"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/sunset-lunch",
    N_("Birthday at sunset"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/big-birthday-cake",
    N_("Birthday with a large cake"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "story/phone-birthday",
    N_("Birthday invitation for the phone"), N_("Phone, tall"), GIMP_DESIGN_CELEBRATE },
  { "card/blue-bow-birthday",
    N_("Birthday with a blue bow"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/dinosaur-birthday",
    N_("Dinosaur birthday"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/space-birthday",
    N_("Birthday in space"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/key-to-our-home",
    N_("The key to our home"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/plants-housewarming",
    N_("Housewarming with plants"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/boxes-everywhere",
    N_("We have moved"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/home-blessing",
    N_("House blessing"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/blueprint-housewarming",
    N_("Housewarming, building plan"), N_("Wide card"), GIMP_DESIGN_CELEBRATE },
  { "poster/home-rules",
    N_("Rules of our home"), N_("Poster"), GIMP_DESIGN_CELEBRATE },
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
  { "card/its-a-girl",
    N_("It's a girl"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/its-a-boy",
    N_("It's a boy"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/boy-or-girl",
    N_("Girl or boy? Invitation"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "instagram-post/reveal-vote",
    N_("Girl or boy? Vote"), N_("Instagram post"), GIMP_DESIGN_BABY },
  { "card/be-my-godparent",
    N_("Will you be my godmother?"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/whale-shower",
    N_("Baby shower with a whale"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/christening-thanks",
    N_("Thanks after the christening"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "document/baby-day-log",
    N_("Day of a baby, hour by hour"), N_("A4 page"), GIMP_DESIGN_BABY },
  { "document/my-first-times",
    N_("My first times"), N_("A4 page"), GIMP_DESIGN_BABY },
  { "card/shower-in-the-clouds",
    N_("Baby shower on the moon"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/shower-washing-line",
    N_("Baby shower, tiny clothes"), N_("Wide card"), GIMP_DESIGN_BABY },
  { "instagram-post/we-are-expecting",
    N_("We are expecting"), N_("Instagram post"), GIMP_DESIGN_BABY },
  { "poster/birth-poster",
    N_("Birth poster with numbers"), N_("Poster"), GIMP_DESIGN_BABY },
  { "card/twins-birth",
    N_("Twins were born"), N_("Wide card"), GIMP_DESIGN_BABY },
  { "sign/welcome-home-baby",
    N_("Welcome home, baby"), N_("Large sign"), GIMP_DESIGN_BABY },
  { "document/milestone-cards",
    N_("Month cards to cut out"), N_("A4 page"), GIMP_DESIGN_BABY },
  { "instagram-post/month-by-month",
    N_("Month by month"), N_("Instagram post"), GIMP_DESIGN_BABY },
  { "document/first-year-photos",
    N_("Photos of the first year"), N_("A4 page"), GIMP_DESIGN_BABY },
  { "card/turning-one",
    N_("First birthday"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/first-haircut-invitation",
    N_("First haircut"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/christening-pram",
    N_("Christening with a pram"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/christening-menu",
    N_("Christening menu"), N_("Tall card"), GIMP_DESIGN_BABY },
  { "document/favour-tags",
    N_("Thank-you tags for favors"), N_("A4 page"), GIMP_DESIGN_BABY },
  { "ticket/baby-sleeping",
    N_("Baby is sleeping"), N_("Door hanger"), GIMP_DESIGN_BABY },
  { "poster/name-poster",
    N_("Name for the nursery"), N_("Poster"), GIMP_DESIGN_BABY },
  { "card/hello-little-one",
    N_("Hello, little one"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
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
    N_("Baby shower"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/christening",
    N_("Christening"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/new-home",
    N_("We moved into a new home"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/balloon-teddy-christening",
    N_("Christening, teddy with balloons"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/pilot-teddy-christening",
    N_("Christening, teddy in a plane"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/heart-balloon-christening",
    N_("Christening, heart balloons"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/elephant-christening",
    N_("Christening, elephant"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/fairy-christening",
    N_("Christening, fairies"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/blossom-christening",
    N_("Christening, blossom trees"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_BABY },
  { "card/for-mum",
    N_("For Mum"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/birthday-invitation",
    N_("Birthday invitation"), N_("A5 card"), GIMP_DESIGN_CELEBRATE },
  { "card/thank-you",
    N_("Thank you"), N_("A6 card"), GIMP_DESIGN_CELEBRATE },
  { "card/christmas-card",
    N_("Christmas card"), N_("A5 card"), GIMP_DESIGN_CELEBRATE },
  { "card/butter-half",
    N_("My butter half"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/hello-world",
    N_("Hello, world"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/did-the-homework",
    N_("Graduation with a photo"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/fifty-years",
    N_("Fifty years together"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/boo-party",
    N_("Halloween party"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/come-hungry",
    N_("Come hungry"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/some-bunny",
    N_("Easter lunch"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/fix-anything",
    N_("You can fix anything"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/get-well-soup",
    N_("Get well soup"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/with-you",
    N_("With you, quietly"), N_("Card, 5 × 7 inches"), GIMP_DESIGN_CELEBRATE },
  { "card/recipe-card",
    N_("Recipe with a photo"), N_("Wide card"), GIMP_DESIGN_CELEBRATE },
  { "poster/in-our-class",
    N_("In our class"), N_("Poster"), GIMP_DESIGN_SCHOOL },
  { "presentation/science-project",
    N_("Science project"), N_("Slide"), GIMP_DESIGN_SCHOOL },
  { "presentation/big-plan",
    N_("A big plan"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/three-numbers",
    N_("Three numbers"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/quiet-places",
    N_("Quiet places"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/one-quote",
    N_("A quote on a slide"), N_("Slide"), GIMP_DESIGN_WORK },
  { "document/cv-sidebar",
    N_("CV with a blue side"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/cover-letter",
    N_("Cover letter"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/price-offer",
    N_("Offer with prices"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/meeting-notes",
    N_("Meeting notes"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/org-chart",
    N_("Organization chart"), N_("Wide A4 page"), GIMP_DESIGN_WORK },
  { "document/project-plan",
    N_("Project plan, week by week"), N_("Wide A4 page"), GIMP_DESIGN_WORK },
  { "document/cv-green",
    N_("Résumé with a photo"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/cv-plain",
    N_("Plain résumé"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "poster/what-goes-where",
    N_("What goes where"), N_("Poster"), GIMP_DESIGN_WORK },
  { "document/newsletter",
    N_("Newsletter"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/annual-report",
    N_("Annual report"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/proposal",
    N_("Proposal cover"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/media-kit",
    N_("Media kit"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/letterhead",
    N_("Letter paper"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "document/coffee-steps",
    N_("Coffee in five steps"), N_("Infographic"), GIMP_DESIGN_WORK },
  { "document/week-in-numbers",
    N_("A week in numbers"), N_("Infographic"), GIMP_DESIGN_WORK },
  { "presentation/agenda",
    N_("Agenda on a slide"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/timeline",
    N_("Timeline"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/team",
    N_("The team"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/pricing",
    N_("Three prices"), N_("Slide"), GIMP_DESIGN_WORK },
  { "presentation/into-the-woods",
    N_("Into the woods"), N_("Slide"), GIMP_DESIGN_WORK },
  { "document/lesson-plan",
    N_("Lesson plan"), N_("A4 page"), GIMP_DESIGN_CAMPUS },
  { "document/how-many",
    N_("Count and write"), N_("Worksheet"), GIMP_DESIGN_NURSERY },
  { "document/comic-page",
    N_("Comic page"), N_("A4 page"), GIMP_DESIGN_WORK },
  { "poster/contact-sheet",
    N_("Contact sheet"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "story/photo-booth",
    N_("Photo booth"), N_("Story"), GIMP_DESIGN_PHOTOS },
  { "poster/vision-board",
    N_("Vision board"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "poster/greetings-by-post",
    N_("Postage stamps"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "poster/heart-of-photos",
    N_("Heart made of photos"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "collage/our-year",
    N_("Our year in twelve photos"), N_("Wide"), GIMP_DESIGN_PHOTOS },
  { "poster/family-tree",
    N_("Family tree with photos"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "poster/royal-pet",
    N_("Royal portrait of a pet"), N_("Poster"), GIMP_DESIGN_PHOTOS },
  { "card/plane-windows",
    N_("Photos through the windows of a plane"), N_("Postcard"), GIMP_DESIGN_PHOTOS },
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
  { "card/postcard-sea",
    N_("Greetings from the sea"), N_("Postcard"), GIMP_DESIGN_PHOTOS },
  { "card/postcard-four-places",
    N_("Four places"), N_("Postcard"), GIMP_DESIGN_PHOTOS },
  { "card/postcard-back",
    N_("Back of a postcard"), N_("Postcard"), GIMP_DESIGN_PHOTOS },
  { "document/yearbook",
    N_("Yearbook page"), N_("A4 page"), GIMP_DESIGN_PHOTOS },
  { "logo/bakehouse",
    N_("Bakery logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/slow-radio",
    N_("Radio logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/casa-verde",
    N_("Plant shop logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/highline",
    N_("Architect logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/bee-house",
    N_("Beekeeper logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/clay-studio",
    N_("Pottery logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/happy-paw",
    N_("Vet logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/robot-club",
    N_("Robotics club logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "business/card-electrician",
    N_("Business card of an electrician"), N_("Small card"), GIMP_DESIGN_BRAND },
  { "business/card-dentist",
    N_("Business card of a dentist"), N_("Small card"), GIMP_DESIGN_BRAND },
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
  { "logo/sharp-and-kind",
    N_("Barber logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/tuesday-flowers",
    N_("Flower shop logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "logo/heavy-but-friendly",
    N_("Gym logo"), N_("Logo"), GIMP_DESIGN_BRAND },
  { "business/card-photo",
    N_("Business card with a photo"), N_("Business card"), GIMP_DESIGN_BRAND },
  { "poster/four-moods",
    N_("Four moods"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/our-song",
    N_("Our song"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/cat-not-impressed",
    N_("In the museum"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/good-day-receipt",
    N_("One good day"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/star-map",
    N_("Sky of that evening"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/our-town-map",
    N_("Map with our home"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/paper-shapes",
    N_("Shapes, clay and light"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/cocktail-guide",
    N_("Six cocktails to know by heart"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/coffee-guide",
    N_("Kinds of coffee"), N_("Poster"), GIMP_DESIGN_WALL },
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
    N_("The Delta"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/home-sampler",
    N_("Home in cross stitch"), N_("Poster"), GIMP_DESIGN_WALL },
  { "poster/less-but-better",
    N_("Less, pressed in paper"), N_("Poster"), GIMP_DESIGN_WALL },
  { "bookmark/quiet-fox",
    N_("Quiet fox"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/moon-phases",
    N_("Until the moon gets tired"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/old-tulip",
    N_("Old tulip"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/cat-on-books",
    N_("Cat on a pile of books"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/deep-whale",
    N_("Whale under the sea"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/reading-ruler",
    N_("Ruler for readers"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/rainy-window",
    N_("Rain at the window"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/stained-glass",
    N_("Stained glass window"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/reading-robot",
    N_("Robot that loads a story"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/film-strip",
    N_("Film strip bookmark"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/giraffe",
    N_("I am this far"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/once-upon-a-time",
    N_("Once upon a time"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/one-more-page",
    N_("One more page"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/library-receipt",
    N_("Library receipt"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/photo-strip",
    N_("Three photos and hearts"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/bouquet",
    N_("Bouquet with a name"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/reading-list",
    N_("Reading list"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/three-to-print",
    N_("Three travel bookmarks"), N_("Page with bookmarks"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-kindergarten-teacher",
    N_("For the kindergarten teacher"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/for-the-teacher",
    N_("For the primary school teacher"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/for-the-form-teacher",
    N_("For the form teacher"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-teacher",
    N_("Best teacher"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-mum",
    N_("Best mum"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-dad",
    N_("Best dad"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-husband",
    N_("Best husband"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-wife",
    N_("Best wife"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-friend",
    N_("Best friend"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-sister",
    N_("Best sister"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-brother",
    N_("Best brother"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-grandma",
    N_("Best grandma"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/best-grandpa",
    N_("Best grandpa"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/christmas-mouse",
    N_("Mouse with sparklers"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/winter-fox",
    N_("Winter fox"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/spring-squirrel",
    N_("Spring squirrel"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/easter-rabbit",
    N_("Easter rabbit with a basket"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/summer-bear",
    N_("Bear at the sea"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/holiday-mouse",
    N_("Happy holidays in the mountains"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/autumn-hedgehog",
    N_("Autumn hedgehog"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/stitch-chain",
    N_("Folk cross-stitch, spirals"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/stitch-butterflies",
    N_("Folk cross-stitch, butterflies"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/stitch-vine",
    N_("Folk cross-stitch, vine"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/stitch-hearts",
    N_("Folk cross-stitch, hearts"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/folk-have-a-book",
    N_("Proverb about books"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/folk-drop-by-drop",
    N_("Proverb: drop by drop"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/you-can-do-it",
    N_("You can do it"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/step-by-step",
    N_("Step by step"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/be-the-light",
    N_("Be the light"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/peace-of-god",
    N_("The peace of God"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/flower-calendar",
    N_("Calendar 2027 for the back"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/painted-tulips",
    N_("Painted tulips"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/painted-lavender",
    N_("Painted lavender"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/painted-magnolia",
    N_("Painted magnolia"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/field-flowers",
    N_("Field flowers"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/real-gerbera",
    N_("Gerbera photo"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/real-camellia",
    N_("Camellia photo"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/real-white-flower",
    N_("White flower photo"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/love-heart-dots",
    N_("Love you, dotted heart"), N_("Bookmark tag"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/love-heart-rings",
    N_("Love you, green heart"), N_("Bookmark tag"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/love-heart-folk",
    N_("Love you, heart with flowers"), N_("Bookmark tag"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/love-heart-leaves",
    N_("Love you, heart with leaves"), N_("Bookmark tag"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/love-heart-plain",
    N_("Love you, turquoise heart"), N_("Bookmark tag"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/love-heart-tape",
    N_("Love you, tape measure"), N_("Bookmark tag"), GIMP_DESIGN_BOOKMARK },
  { "bookmark/love-hearts-page",
    N_("Six love you tags"), N_("Page with bookmarks"), GIMP_DESIGN_BOOKMARK },
  { "cover/aloud-magazine",
    N_("Loud magazine"), N_("Magazine cover"), GIMP_DESIGN_COVER },
  { "cover/elsewhere-magazine",
    N_("Travel magazine"), N_("Magazine cover"), GIMP_DESIGN_COVER },
  { "cover/quiet-gardener",
    N_("Garden magazine"), N_("Magazine cover"), GIMP_DESIGN_COVER },
  { "cover/storm-novel",
    N_("Novel about the sea"), N_("Book cover"), GIMP_DESIGN_COVER },
  { "cover/room-twelve",
    N_("Crime novel"), N_("Book cover"), GIMP_DESIGN_COVER },
  { "cover/quiet-poems",
    N_("Cover for poems"), N_("Book cover"), GIMP_DESIGN_COVER },
  { "cover/travel-journal",
    N_("Travel journal"), N_("Notebook cover"), GIMP_DESIGN_COVER },
  { "cover/family-recipes",
    N_("Recipes of the family"), N_("Notebook cover"), GIMP_DESIGN_COVER },
  { "cover/night-drive",
    N_("Night drive album"), N_("Album cover"), GIMP_DESIGN_COVER },
  { "cover/star-novel",
    N_("Novel about the stars"), N_("Book cover"), GIMP_DESIGN_COVER },
  { "cover/garden-after-ten",
    N_("Garden at night"), N_("Book cover"), GIMP_DESIGN_COVER },
  { "cover/bear-and-moon",
    N_("Bear and moon"), N_("Children's book cover"), GIMP_DESIGN_COVER },
  { "cover/ripe-cookbook",
    N_("Cookbook with peaches"), N_("Book cover"), GIMP_DESIGN_COVER },
  { "cover/ideas-notebook",
    N_("Notebook for ideas"), N_("Notebook cover"), GIMP_DESIGN_COVER },
  { "cover/afterglow-album",
    N_("Afterglow"), N_("Album cover"), GIMP_DESIGN_COVER },
  { "cover/kitchen-playlist",
    N_("Kitchen playlist"), N_("Playlist cover"), GIMP_DESIGN_COVER },
  { "cover/awkward-podcast",
    N_("Awkward podcast"), N_("Podcast cover"), GIMP_DESIGN_COVER },
  { "instagram-post/slow-summer",
    N_("Slow summer"), N_("Album cover"), GIMP_DESIGN_COVER },
  { "instagram-post/echoes",
    N_("Echoes"), N_("Album cover"), GIMP_DESIGN_COVER },
  { "instagram-post/new-roots",
    N_("New roots"), N_("Album cover"), GIMP_DESIGN_COVER },
  { "instagram-post/long-way-home",
    N_("Long way home"), N_("Album cover"), GIMP_DESIGN_COVER },
  { "business/slow-magazine",
    N_("Magazine cover with a face"), N_("Magazine cover"), GIMP_DESIGN_COVER },
  { "business/table-magazine",
    N_("Food magazine cover"), N_("Magazine cover"), GIMP_DESIGN_COVER },
  { "ticket/concert-ticket",
    N_("Concert ticket"), N_("Ticket"), GIMP_DESIGN_TICKET },
  { "ticket/cinema-ticket",
    N_("Cinema ticket"), N_("Ticket"), GIMP_DESIGN_TICKET },
  { "ticket/raffle-ticket",
    N_("Raffle ticket"), N_("Ticket"), GIMP_DESIGN_TICKET },
  { "ticket/surprise-trip",
    N_("Surprise trip"), N_("Gift ticket"), GIMP_DESIGN_TICKET },
  { "document/pantry-labels",
    N_("Labels for jars"), N_("A4 page"), GIMP_DESIGN_TICKET },
  { "document/notebook-labels",
    N_("Labels for notebooks"), N_("A4 page"), GIMP_DESIGN_TICKET },
  { "ticket/museum-ticket",
    N_("Museum ticket"), N_("Ticket"), GIMP_DESIGN_TICKET },
  { "ticket/homemade-wine",
    N_("Label for homemade wine"), N_("Label"), GIMP_DESIGN_TICKET },
  { "ticket/luggage-tag",
    N_("Luggage tag"), N_("Label"), GIMP_DESIGN_TICKET },
  { "ticket/spa-voucher",
    N_("Spa voucher"), N_("Voucher"), GIMP_DESIGN_TICKET },
  { "ticket/please-coupon",
    N_("Coupon that says please"), N_("Voucher"), GIMP_DESIGN_TICKET },
  { "ticket/strawberry-jam",
    N_("Strawberry jam"), N_("Label"), GIMP_DESIGN_TICKET },
  { "ticket/candle-label",
    N_("Candle label"), N_("Label"), GIMP_DESIGN_TICKET },
  { "ticket/linen-tag",
    N_("Price tag"), N_("Label"), GIMP_DESIGN_TICKET },
  { "ticket/gift-tags",
    N_("Eight gift tags"), N_("Page with labels"), GIMP_DESIGN_TICKET },
  { "ticket/sticker-sheet",
    N_("Sheet of stickers"), N_("Page with stickers"), GIMP_DESIGN_TICKET },
  { "ticket/event-badge",
    N_("Badge with a photo"), N_("Badge"), GIMP_DESIGN_TICKET },
  { "ticket/do-not-disturb",
    N_("Do not disturb"), N_("Door hanger"), GIMP_DESIGN_TICKET },
  { "business/honey-label",
    N_("Honey label"), N_("Label"), GIMP_DESIGN_TICKET },
  { "banner/youtube-travel",
    N_("Travel channel"), N_("YouTube banner"), GIMP_DESIGN_BANNER },
  { "banner/youtube-kitchen",
    N_("Kitchen channel"), N_("YouTube banner"), GIMP_DESIGN_BANNER },
  { "banner/youtube-gaming",
    N_("Gaming channel"), N_("YouTube banner"), GIMP_DESIGN_BANNER },
  { "banner/facebook-market",
    N_("Market on Saturday"), N_("Facebook cover"), GIMP_DESIGN_BANNER },
  { "banner/youtube-science",
    N_("Science channel"), N_("YouTube banner"), GIMP_DESIGN_BANNER },
  { "banner/facebook-cakes",
    N_("Cover of a cake shop"), N_("Facebook cover"), GIMP_DESIGN_BANNER },
  { "banner/linkedin-teacher",
    N_("Banner of a teacher"), N_("LinkedIn banner"), GIMP_DESIGN_BANNER },
  { "banner/desktop-april",
    N_("Wallpaper with the calendar of April"), N_("Computer wallpaper"), GIMP_DESIGN_BANNER },
  { "banner/stream-thanks",
    N_("Thanks for watching"), N_("Stream screen"), GIMP_DESIGN_BANNER },
  { "story/phone-peonies",
    N_("Wallpaper with peonies"), N_("Phone wallpaper"), GIMP_DESIGN_BANNER },
  { "banner/linkedin-short",
    N_("Short and polite"), N_("LinkedIn banner"), GIMP_DESIGN_BANNER },
  { "banner/linkedin-studio",
    N_("Studio banner"), N_("LinkedIn banner"), GIMP_DESIGN_BANNER },
  { "banner/email-header",
    N_("Nice mail"), N_("Email header"), GIMP_DESIGN_BANNER },
  { "banner/starting-soon",
    N_("Starting soon"), N_("Stream screen"), GIMP_DESIGN_BANNER },
  { "banner/be-right-back",
    N_("Be right back"), N_("Stream screen"), GIMP_DESIGN_BANNER },
  { "banner/video-call-room",
    N_("Tidy room for calls"), N_("Video call background"), GIMP_DESIGN_BANNER },
  { "banner/tidy-desktop",
    N_("Tidy desktop"), N_("Computer wallpaper"), GIMP_DESIGN_BANNER },
  { "story/phone-breathe",
    N_("Breathe"), N_("Phone wallpaper"), GIMP_DESIGN_BANNER },
  { "poster/year-2027",
    N_("The year 2027"), N_("Poster"), GIMP_DESIGN_PLAN },
  { "document/calendar-march",
    N_("Month with a photo"), N_("Calendar page"), GIMP_DESIGN_PLAN },
  { "document/day-planner",
    N_("A good day"), N_("Planner page"), GIMP_DESIGN_PLAN },
  { "document/habit-tracker",
    N_("Small things, every day"), N_("Planner page"), GIMP_DESIGN_PLAN },
  { "poster/calendar-2028",
    N_("Calendar for 2028"), N_("Poster"), GIMP_DESIGN_PLAN },
  { "document/cleaning-plan",
    N_("Cleaning plan"), N_("A4 page"), GIMP_DESIGN_PLAN },
  { "document/trip-plan",
    N_("Plan for a trip"), N_("A4 page"), GIMP_DESIGN_PLAN },
  { "poster/garden-calendar",
    N_("Garden calendar"), N_("Poster"), GIMP_DESIGN_PLAN },
  { "document/family-week",
    N_("Week of the family"), N_("Wide A4 page"), GIMP_DESIGN_PLAN },
  { "document/savings-tracker",
    N_("Savings, coin by coin"), N_("A4 page"), GIMP_DESIGN_PLAN },
  { "document/meal-plan",
    N_("What is for dinner"), N_("Planner page"), GIMP_DESIGN_PLAN },
  { "document/budget",
    N_("Where did it go"), N_("Planner page"), GIMP_DESIGN_PLAN },
  { "document/week-plan",
    N_("Plan for the week"), N_("A4 page"), GIMP_DESIGN_PLAN },
  { "document/month-plan",
    N_("Plan for the month"), N_("A4 page"), GIMP_DESIGN_PLAN },
  { "document/to-do-list",
    N_("To-do list"), N_("A4 page"), GIMP_DESIGN_PLAN },
  { "diploma/merit-diploma",
    N_("Diploma of merit"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/class-of-2027",
    N_("Class of 2027"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/kindergarten-graduation",
    N_("Goodbye, kindergarten"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/first-prize-wreath",
    N_("First prize with a wreath"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/first-bike-ride",
    N_("First ride without training wheels"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/fisherman-of-the-year",
    N_("Fisherman of the year"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/karate-belt",
    N_("Black belt"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/robotics-contest",
    N_("Robotics contest"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/burgundy-honor",
    N_("Burgundy and gold"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/black-tie-excellence",
    N_("Excellence in black and gold"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/engraved-certificate",
    N_("Engraved certificate"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/old-parchment-diploma",
    N_("On old parchment"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/podium-sport",
    N_("First on the podium"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/top-scorer",
    N_("Top scorer"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/swimming-lanes",
    N_("Swimming diploma"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/chess-tournament",
    N_("Chess tournament"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/maths-olympiad",
    N_("Maths on the blackboard"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/alphabet-day",
    N_("We know the letters"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/little-scientist",
    N_("Little scientist"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/reader-of-the-year",
    N_("Reader of the year"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/drawing-contest",
    N_("Drawing contest"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/piano-contest",
    N_("Piano contest"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/dance-festival",
    N_("Dance festival"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/folk-festival",
    N_("Folk festival"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/best-primary-teacher",
    N_("The best teacher"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/white-roses-thanks",
    N_("Thank you with white roses"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/best-godparents",
    N_("The best godparents"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/best-grandmother",
    N_("The best grandmother"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/dad-of-the-year",
    N_("Dad of the year"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/happy-pensioner",
    N_("Happy pensioner"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/employee-of-the-month",
    N_("Employee of the month"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/volunteer-tree",
    N_("Tree of volunteers"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/friend-of-nature",
    N_("Friend of nature"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/facets-participation",
    N_("Certificate of participation"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/coding-course",
    N_("Coding course"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/pottery-workshop",
    N_("Pottery workshop"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/golden-chef",
    N_("Golden chef"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/artwork-authenticity",
    N_("Certificate of authenticity"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/baptism-certificate",
    N_("Baptism certificate"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/brave-patient",
    N_("Brave patient"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/summer-camp",
    N_("Summer camp diploma"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/santas-helper",
    N_("Santa's helper"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/pet-adoption",
    N_("Pet adoption"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/bachelor-degree",
    N_("Bachelor's degree"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/master-degree",
    N_("Master's degree"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/doctorate-diploma",
    N_("Doctorate"), N_("A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/honoris-causa",
    N_("Doctor Honoris Causa"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/conservatory-degree",
    N_("Degree of a music academy"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/postgraduate-course",
    N_("Postgraduate certificate"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/agronomy-degree",
    N_("Degree of an agronomist"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/pedagogy-graduate",
    N_("Graduate in education"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/summa-cum-laude",
    N_("Summa cum laude"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/professor-emeritus",
    N_("Professor emeritus"), N_("A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/deans-list",
    N_("Dean's list"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/best-thesis",
    N_("Best thesis"), N_("A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/best-paper-award",
    N_("Best paper award"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/conference-speaker",
    N_("Conference speaker"), N_("Wide A4 page"), GIMP_DESIGN_CONFERENCE },
  { "diploma/student-science-session",
    N_("Student science session"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/peer-reviewer",
    N_("Peer reviewer"), N_("A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/research-internship",
    N_("Research internship"), N_("A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/laboratory-practice",
    N_("Good laboratory practice"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/excellence-scholarship",
    N_("Excellence scholarship"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/student-mobility",
    N_("Semester abroad"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/academic-summer-school",
    N_("University summer school"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/language-certificate",
    N_("Language certificate"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/white-coat-ceremony",
    N_("White coat ceremony"), N_("A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/architecture-studio",
    N_("Architecture project"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/best-lecturer",
    N_("Professor of the year"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/moot-court",
    N_("Best plea in court"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/debate-champion",
    N_("Debate champion"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/hackathon-winner",
    N_("Hackathon winners"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/student-association",
    N_("Active student"), N_("A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/freshman-duckling",
    N_("Freshman duckling"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/exam-survivor",
    N_("Exam survivor"), N_("A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/class-reunion",
    N_("Class reunion"), N_("Wide A4 page"), GIMP_DESIGN_UNIVERSITY },
  { "diploma/singing-contest",
    N_("Singing contest"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/theatre-festival",
    N_("Theatre festival"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/photo-contest",
    N_("Photo contest"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/marathon-finisher",
    N_("Marathon finisher"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/first-aid-course",
    N_("First aid course"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/blood-donor",
    N_("Blood donor"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/years-of-service",
    N_("25 years of service"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/best-colleague",
    N_("Best colleague"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/best-mother",
    N_("Mother of the year"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/best-grandfather",
    N_("Best grandfather"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/first-milk-tooth",
    N_("First lost tooth"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "diploma/garden-of-the-year",
    N_("Garden of the year"), N_("Wide A4 page"), GIMP_DESIGN_DIPLOMA },
  { "document/diploma",
    N_("Diploma"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "document/certificate",
    N_("Certificate"), N_("A4 page"), GIMP_DESIGN_DIPLOMA },
  { "document/star-of-the-week",
    N_("Star of the week"), N_("A4 page"), GIMP_DESIGN_DIPLOMA }
};


static GFileMonitor *deleted_monitor = NULL;
static GFileMonitor *own_monitor     = NULL;
static GList        *listeners       = NULL;     /*  GObject  */
static GHashTable   *deleted_paths   = NULL;     /*  NULL if it was not read  */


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

static gchar *
designs_get_user_path (const gchar *name)
{
  return g_build_filename (g_get_user_data_dir (), "GIMPCraft", DESIGNS_DIR,
                           name, NULL);
}

/*  Where the user saves own ones, see ready_designs.py  */
static gchar *
designs_get_own_folder (void)
{
  return g_build_filename (gimp_directory (), DESIGNS_DIR, NULL);
}

/*  @name is below the folder of the designs. What the user has comes first  */
static GFile *
designs_find_file (const gchar *name)
{
  gchar *path = designs_get_user_path (name);
  GFile *file;

  if (g_file_test (path, G_FILE_TEST_IS_REGULAR))
    file = g_file_new_for_path (path);
  else
    file = gimp_data_directory_file (DESIGNS_DIR, name, NULL);

  g_free (path);

  return file;
}

static GFile *
design_get_file (const GimpDesign *design,
                 const gchar      *extension)
{
  gchar *name = g_strconcat (design->path, extension, NULL);
  GFile *file = designs_find_file (name);

  g_free (name);

  return file;
}

static void
designs_changed (GFileMonitor      *monitor,
                 GFile             *file,
                 GFile             *other,
                 GFileMonitorEvent  event)
{
  GList *list;
  GList *iter;

  if (event != G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT &&
      event != G_FILE_MONITOR_EVENT_DELETED)
    return;

  /*  Each own template has three files. The note is written last, so this is
   *  the one to wait for
   */
  if (monitor == own_monitor)
    {
      gchar    *name = g_file_get_basename (file);
      gboolean  note = g_str_has_suffix (name, NOTE_ENDING);

      g_free (name);

      if (! note)
        return;
    }

  g_clear_pointer (&deleted_paths, g_hash_table_unref);

  /*  who is told may destroy others  */
  list = g_list_copy_deep (listeners, (GCopyFunc) g_object_ref, NULL);

  for (iter = list; iter; iter = g_list_next (iter))
    {
      void (* changed) (GObject *) =
        g_object_get_data (iter->data, LISTENER_KEY);

      if (changed)
        changed (iter->data);
    }

  g_list_free_full (list, g_object_unref);
}

static GFileMonitor *
designs_watch (const gchar *path,
               gboolean     folder)
{
  GFile        *file = g_file_new_for_path (path);
  GFileMonitor *monitor;

  monitor = (folder ?
             g_file_monitor_directory (file, G_FILE_MONITOR_NONE, NULL, NULL) :
             g_file_monitor_file      (file, G_FILE_MONITOR_NONE, NULL, NULL));

  if (monitor)
    g_signal_connect (monitor, "changed", G_CALLBACK (designs_changed), NULL);

  g_object_unref (file);

  return monitor;
}

static void
designs_start_watching (void)
{
  if (! deleted_monitor)
    {
      gchar *folder = designs_get_user_path (NULL);
      gchar *path   = designs_get_user_path (DELETED_FILE);
      gchar *own    = designs_get_own_folder ();

      /*  a folder that is not there yet is only looked for now and then  */
      g_mkdir_with_parents (folder, 0755);
      g_mkdir_with_parents (own, 0700);

      deleted_monitor = designs_watch (path, FALSE);
      own_monitor     = designs_watch (own, TRUE);

      g_free (own);
      g_free (path);
      g_free (folder);
    }
}

static void
designs_forget (gpointer  data,
                GObject  *object)
{
  listeners = g_list_remove (listeners, object);
}

void
gimp_designs_connect (GCallback  changed,
                      GObject   *object)
{
  g_return_if_fail (changed != NULL);
  g_return_if_fail (G_IS_OBJECT (object));

  designs_start_watching ();

  g_object_set_data (object, LISTENER_KEY, (gpointer) changed);
  g_object_weak_ref (object, designs_forget, NULL);
  listeners = g_list_prepend (listeners, object);
}

/*  What save_template.py wrote about it: {"category": "wedding", ...}  */
static GimpDesignPurpose
designs_read_purpose (const gchar *path)
{
  /*  the categories of the window "Templates", which has more of them  */
  static const struct
  {
    const gchar       *name;
    GimpDesignPurpose  purpose;
  } categories[] =
  {
    { "wedding",    GIMP_DESIGN_WEDDING   }, { "photos",     GIMP_DESIGN_PHOTOS    },
    { "social",     GIMP_DESIGN_SOCIAL    }, { "video",      GIMP_DESIGN_VIDEO     },
    { "work",       GIMP_DESIGN_WORK      }, { "brand",      GIMP_DESIGN_BRAND     },
    { "wall",       GIMP_DESIGN_WALL      }, { "bookmarks",  GIMP_DESIGN_BOOKMARK  },
    { "covers",     GIMP_DESIGN_COVER     }, { "tickets",    GIMP_DESIGN_TICKET    },
    { "banners",    GIMP_DESIGN_BANNER    }, { "plans",      GIMP_DESIGN_PLAN      },
    { "party",      GIMP_DESIGN_CELEBRATE }, { "greeting",   GIMP_DESIGN_CELEBRATE },
    { "shop",       GIMP_DESIGN_SELL      }, { "book",       GIMP_DESIGN_EVENT     },
    { "conference", GIMP_DESIGN_CONFERENCE }, { "university", GIMP_DESIGN_WORK      },
    { "concert",    GIMP_DESIGN_EVENT     }, { "exhibition", GIMP_DESIGN_EVENT     },
    { "church",     GIMP_DESIGN_EVENT     }, { "community",  GIMP_DESIGN_EVENT     },
    { "diplomas",   GIMP_DESIGN_DIPLOMA   },
    { "degrees",    GIMP_DESIGN_UNIVERSITY },
    { "seating",    GIMP_DESIGN_SEATING   }, { "baby",       GIMP_DESIGN_BABY      },
    { "nursery",    GIMP_DESIGN_NURSERY   },
    { "school",     GIMP_DESIGN_SCHOOL    }, { "campus",     GIMP_DESIGN_CAMPUS    }
  };
  GimpDesignPurpose  purpose = GIMP_DESIGN_OWN;
  gchar             *note    = g_strconcat (path, NOTE_ENDING, NULL);
  JsonParser        *parser  = json_parser_new ();

  if (json_parser_load_from_file (parser, note, NULL))
    {
      JsonNode    *root = json_parser_get_root (parser);
      const gchar *name = NULL;
      gint         i;

      if (root && JSON_NODE_HOLDS_OBJECT (root))
        name = json_object_get_string_member_with_default (json_node_get_object (root),
                                                           "category", NULL);

      for (i = 0; name && i < G_N_ELEMENTS (categories); i++)
        if (! strcmp (name, categories[i].name))
          purpose = categories[i].purpose;
    }

  g_object_unref (parser);
  g_free (note);

  return purpose;
}

static gint
designs_compare (gconstpointer a,
                 gconstpointer b)
{
  return g_utf8_collate ((*(const GimpDesign **) a)->name,
                         (*(const GimpDesign **) b)->name);
}

GPtrArray *
gimp_designs_list (void)
{
  /*  buttons and menus keep a pointer to them, so they are never freed  */
  static GHashTable *known = NULL;
  GPtrArray         *list  = g_ptr_array_new ();
  gchar             *folder = designs_get_own_folder ();
  GDir              *dir    = g_dir_open (folder, 0, NULL);
  const gchar       *name;
  gint               i;

  if (! known)
    known = g_hash_table_new (g_str_hash, g_str_equal);

  while (dir && (name = g_dir_read_name (dir)))
    {
      GimpDesign *design;
      gchar      *path = g_build_filename (folder, name, NULL);

      if (name[0] == '.'                          ||
          g_str_has_suffix (name, ".png")         ||
          g_str_has_suffix (name, NOTE_ENDING)    ||
          ! g_file_test (path, G_FILE_TEST_IS_REGULAR))
        {
          g_free (path);
          continue;
        }

      design = g_hash_table_lookup (known, path);

      if (! design)
        {
          gchar *utf8 = g_filename_display_name (name);
          gchar *dot  = strrchr (utf8, '.');

          if (dot && dot != utf8)
            *dot = '\0';

          design = g_new0 (GimpDesign, 1);

          design->path   = g_strdup (path);
          design->name   = utf8;
          design->format = N_("My templates");
          design->own    = TRUE;
          g_hash_table_insert (known, (gchar *) design->path, design);
        }

      design->purpose = designs_read_purpose (path);
      g_ptr_array_add (list, design);
      g_free (path);
    }

  if (dir)
    g_dir_close (dir);
  g_free (folder);

  g_ptr_array_sort (list, designs_compare);

  for (i = 0; i < G_N_ELEMENTS (designs); i++)
    if (! gimp_design_is_deleted (&designs[i]))
      g_ptr_array_add (list, (gpointer) &designs[i]);

  return list;
}

/*  The user does not want to see it any more  */
gboolean
gimp_design_is_deleted (const GimpDesign *design)
{
  g_return_val_if_fail (design != NULL, FALSE);

  if (! deleted_paths)
    {
      gchar *path = designs_get_user_path (DELETED_FILE);
      gchar *text = NULL;

      designs_start_watching ();

      deleted_paths = g_hash_table_new_full (g_str_hash, g_str_equal,
                                             g_free, NULL);

      if (g_file_get_contents (path, &text, NULL, NULL))
        {
          gchar **lines = g_strsplit_set (text, "\r\n", -1);
          gint    i;

          for (i = 0; lines[i]; i++)
            if (*lines[i])
              g_hash_table_add (deleted_paths, g_strdup (lines[i]));

          g_strfreev (lines);
        }

      g_free (text);
      g_free (path);
    }

  return g_hash_table_contains (deleted_paths, design->path);
}

/*  Gets its files from the repository of GIMPCraft. This only returns when they
 *  are there, while the program goes on
 */
static gboolean
design_download (const GimpDesign  *design,
                 GimpContext       *context,
                 GError           **error)
{
  GimpProcedure  *procedure;
  GimpValueArray *args;
  GimpValueArray *values;
  gboolean        success;
  gint            i;

  procedure = gimp_pdb_lookup_procedure (context->gimp->pdb, GET_PROCEDURE);

  if (! procedure)
    {
      g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_NOENT,
                           _("The files of this template are missing."));
      return FALSE;
    }

  args = gimp_procedure_get_arguments (procedure);

  for (i = 0; i < procedure->num_args; i++)
    if (! strcmp (g_param_spec_get_name (procedure->args[i]), "names"))
      g_value_set_string (gimp_value_array_index (args, i), design->path);

  values = gimp_procedure_execute (procedure, context->gimp, context, NULL,
                                   args, error);
  gimp_value_array_unref (args);

  success = (g_value_get_enum (gimp_value_array_index (values, 0)) ==
             GIMP_PDB_SUCCESS);

  if (! success && error && ! *error)
    {
      const gchar *message = NULL;

      if (gimp_value_array_length (values) > 1 &&
          G_VALUE_HOLDS_STRING (gimp_value_array_index (values, 1)))
        message = g_value_get_string (gimp_value_array_index (values, 1));

      g_set_error_literal (error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                           message ? message :
                           _("The files of this template are missing."));
    }

  gimp_value_array_unref (values);

  return success;
}

GFile *
gimp_design_get_file (const GimpDesign *design)
{
  g_return_val_if_fail (design != NULL, NULL);

  if (design->own)
    return g_file_new_for_path (design->path);

  return design_get_file (design, ".xcf.xz");
}

GFile *
gimp_design_get_preview (const GimpDesign *design)
{
  g_return_val_if_fail (design != NULL, NULL);

  if (design->own)
    {
      gchar *path = g_strconcat (design->path, ".png", NULL);
      GFile *file = g_file_new_for_path (path);

      g_free (path);

      return file;
    }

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
          gchar         *path    = g_build_filename ("pictures", name, NULL);

          picture->drawable = iter->data;
          picture->file     = designs_find_file (path);
          pictures = g_list_prepend (pictures, picture);
          g_free (path);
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

static void
design_element_free (guchar   *pixels,
                     gpointer  data)
{
#ifdef HAVE_LIBWEBP
  WebPFree (pixels);
#endif
}

/*  One of the pictures in the folder "elements", or NULL. gimpeasystickers.c
 *  shows them
 */
GdkPixbuf *
gimp_designs_load_element (const gchar *name)
{
  DesignPicture  picture = { 0, };
  gchar         *path;

  g_return_val_if_fail (name != NULL, NULL);

  path = g_build_filename ("elements", name, NULL);
  picture.file = designs_find_file (path);
  g_free (path);

  design_picture_decode (&picture, NULL);
  g_object_unref (picture.file);

  if (picture.pixels)
    return gdk_pixbuf_new_from_data (picture.pixels, GDK_COLORSPACE_RGB, TRUE, 8,
                                     picture.width, picture.height,
                                     picture.width * 4,
                                     design_element_free, NULL);

  return picture.pixbuf;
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

/*  A copy without a file, as of all others. It may also be a PSD file  */
static GimpImage *
design_open_own (const GimpDesign   *design,
                 GimpContext        *context,
                 GObject            *monitor,
                 GimpPDBStatusType  *status,
                 GError            **error)
{
  GFile     *file = g_file_new_for_path (design->path);
  GimpImage *image;

  image = file_open_image (context->gimp, context, NULL, file, 0, 0, TRUE,
                           TRUE, NULL, GIMP_RUN_NONINTERACTIVE, NULL,
                           status, NULL, error);
  g_object_unref (file);

  if (image && gimp_create_display (context->gimp, image, gimp_unit_pixel (),
                                    1.0, monitor))
    g_object_unref (image);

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
  static gboolean  downloading = FALSE;
  GimpImage       *image       = NULL;
  GFile           *file;
  gboolean         complete    = FALSE;

  g_return_val_if_fail (design != NULL, NULL);
  g_return_val_if_fail (GIMP_IS_CONTEXT (context), NULL);
  g_return_val_if_fail (status != NULL, NULL);

  if (design->own)
    return design_open_own (design, context, monitor, status, error);

  /*  somebody was impatient  */
  if (downloading)
    {
      *status = GIMP_PDB_CANCEL;
      return NULL;
    }

  file = gimp_design_get_file (design);

  if (g_file_query_exists (file, NULL))
    image = gimp_design_load (design, context, &complete, NULL);

  g_object_unref (file);

  /*  the template or one of its photos is not on this computer  */
  if (! complete)
    {
      gboolean success;

      downloading = TRUE;
      success = design_download (design, context, image ? NULL : error);
      downloading = FALSE;

      if (success)
        {
          g_clear_object (&image);
          image = gimp_design_load (design, context, &complete, error);
        }
    }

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

/*  Whether @text is somewhere in @known, in capitals or not, with its accents or
 *  without them
 */
gboolean
gimp_designs_has_text (const gchar *known,
                       const gchar *text)
{
  gchar    *folded = g_utf8_casefold (known, -1);
  gchar    *wanted = g_utf8_casefold (text, -1);
  gboolean  found  = strstr (folded, wanted) != NULL;

  g_free (wanted);
  g_free (folded);

  if (! found)
    {
      folded = get_plain (known);
      wanted = get_plain (text);
      found  = strstr (folded, wanted) != NULL;

      g_free (wanted);
      g_free (folded);
    }

  return found;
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

/*  Whether all the words of @text are in @known  */
static gboolean
has_all_words (const gchar *known,
               const gchar *text)
{
  gchar     *folded  = get_plain (known);
  gchar     *wanted  = get_plain (text);
  gchar    **words   = g_strsplit_set (wanted, " \t", -1);
  gboolean   matches = TRUE;
  gint       i;

  for (i = 0; words[i] && matches; i++)
    matches = has_word (folded, words[i]);

  g_strfreev (words);
  g_free (wanted);
  g_free (folded);

  return matches;
}

/*  Those that match @text. First the ones that are called so: a word like
 *  "christening" also belongs to every other template for a celebration
 */
GPtrArray *
gimp_designs_find (const gchar *text)
{
  GPtrArray *designs = gimp_designs_list ();
  GPtrArray *found;
  GPtrArray *others;
  gint       i;

  if (! text || ! *text)
    return designs;

  found  = g_ptr_array_new ();
  others = g_ptr_array_new ();

  for (i = 0; i < designs->len; i++)
    {
      const GimpDesign *design = g_ptr_array_index (designs, i);
      gchar            *names;

      if (! gimp_design_matches (design, text))
        continue;

      names = g_strjoin (" ", gettext (design->name), design->name, NULL);
      g_ptr_array_add (has_all_words (names, text) ? found : others,
                       (gpointer) design);
      g_free (names);
    }

  g_ptr_array_extend_and_steal (found, others);
  g_ptr_array_unref (designs);

  return found;
}

/*  Whether all the words of @text are in what is known about it  */
gboolean
gimp_design_matches (const GimpDesign *design,
                     const gchar      *text)
{
  gchar    *known;
  gboolean  matches;

  g_return_val_if_fail (design != NULL, FALSE);

  if (! text || ! *text)
    return TRUE;

  /*  English words work as well, whatever the language is, and so do words
   *  without their accents
   */
  known = g_strjoin (" ",
                     gettext (design->name), design->name,
                     gettext (design->format), design->format,
                     gettext (purposes[design->purpose]), design->path,
                     *other_words[design->purpose] ?
                     gettext (other_words[design->purpose]) : "",
                     other_words[design->purpose], NULL);
  matches = has_all_words (known, text);
  g_free (known);

  return matches;
}
