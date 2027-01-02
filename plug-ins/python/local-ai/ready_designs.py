#   This program is free software: you can redistribute it and/or modify
#   it under the terms of the GNU General Public License as published by
#   the Free Software Foundation; either version 3 of the License, or
#   (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with this program.  If not, see <https://www.gnu.org/licenses/>.

"""The templates that are finished files: those of design-templates, and those that people saved themselves.

exports: READY, KINDS, WEBSITES, Ready, store, known, ready, own, categories, open_ready, add_own,
         own_path, save_own, export, delete_own
used_by: templates.py, storage_window.py, save_template.py
rules:   the same files as in the gallery of app/dialogs/template-gallery-dialog.c, which is only used without Python.
         The preview is a PNG of the same name, for the own ones the whole name plus ".png".
         Next to these is also a ".json" with the category. gimpdesigns.c reads it, and waits for it: write it last.
agent:   claude-opus-5-6 | anthropic | 2026-12-28 | created
"""

import json
import os
import tempfile
import threading

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Gegl', '0.4')
from gi.repository import GdkPixbuf, Gegl, Gimp, Gio, GLib

import design_builder
import design_occasions as occasions
import template_package
import template_store

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

FOLDER = 'design-templates'
PREVIEW = 360
PICTURE = 'gimpcraft-picture'
OWN = 'own'

# Next to the occasions of design_occasions.py
KINDS = (('wedding', N_("Weddings")), ('photos', N_("My photos")), ('social', N_("Social media")), ('video', N_("Videos")),
         ('work', N_("Work and documents")), ('brand', N_("Logos and business cards")), ('wall', N_("For the wall")),
         ('bookmarks', N_("Bookmarks")), ('covers', N_("Books, magazines and music")), ('tickets', N_("Tickets and labels")),
         ('banners', N_("Banners and wallpapers")), ('plans', N_("Calendars and planners")),
         ('diplomas', N_("Diplomas and certificates")),
         ('degrees', N_("University diplomas")),
         ('seating', N_("Seating plans and table numbers")),
         ('baby', N_("Baby and christening")),
         ('nursery', N_("Nursery and kindergarten")),
         ('school', N_("Primary, middle and high school")),
         ('campus', N_("University and teachers")))

# (file, name, what it is, occasion, later: after those that can have any size and color)
READY = (
    ('card/magnolia-wedding', N_("Magnolia wedding"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/spring-wedding', N_("Spring wedding"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/summer-wedding', N_("Summer wedding"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/autumn-wedding', N_("Autumn wedding"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/passport-wedding', N_("Wedding invitation like a passport"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/firefly-wedding', N_("Wedding invitation with fireflies"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/letter-wedding', N_("Wedding invitation with a sealed letter"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/ask-godparents', N_("Will you be our godparents?"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/wedding-reply', N_("Reply card for the wedding"), N_("Wide card"), 'wedding', False),
    ('card/winter-wedding-roses', N_("Winter wedding"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/champagne-wishes', N_("Champagne wishes"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/wildflower-arch', N_("Wildflower arch"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('story/boho-phone-invitation', N_("Boho invitation for the phone"), N_("Phone, tall"), 'wedding', False),
    ('sign/welcome-white-roses', N_("Welcome sign, white roses"), N_("Large sign"), 'wedding', False),
    ('sign/welcome-peach-peonies', N_("Welcome sign, peach peonies"), N_("Large sign"), 'wedding', False),
    ('card/meadow-invitation', N_("Meadow invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/ribbon-invitation', N_("Ribbon invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/lemon-invitation', N_("Lemon invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/ink-invitation', N_("Bouquet invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/olive-invitation', N_("Olive invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/candlelight-invitation', N_("Candlelight invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/editorial-invitation', N_("Magazine invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/orange-invitation', N_("Orange invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/orange-menu', N_("Orange menu"), N_("Tall card"), 'wedding', False),
    ('card/orange-thank-you', N_("Thank you with oranges"), N_("Wide card"), 'wedding', False),
    ('card/shell-wedding', N_("Wedding by the sea"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/wildflower-wedding', N_("Wedding with wild flowers"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/folk-invitation', N_("Embroidered invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/folk-thank-you', N_("Embroidered thank you"), N_("Wide card"), 'wedding', False),
    ('card/tile-invitation', N_("Blue tiles invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/tile-menu', N_("Blue tiles menu"), N_("Tall card"), 'wedding', False),
    ('sign/seating-peonies', N_("Seating plan with peonies"), N_("Large sign"), 'seating', False),
    ('sign/seating-arch', N_("Seating plan, green arch"), N_("Large sign"), 'seating', False),
    ('sign/seating-black-gold', N_("Seating plan, black and gold"), N_("Large sign"), 'seating', False),
    ('sign/seating-hanging-cards', N_("Seating plan on hanging cards"), N_("Large sign"), 'seating', False),
    ('sign/seating-fireflies', N_("Seating plan with fireflies"), N_("Large sign"), 'seating', False),
    ('card/table-firefly', N_("Table number with fireflies"), N_("Table card"), 'seating', False),
    ('sign/seating-vineyard', N_("Seating plan from the vineyard"), N_("Large sign"), 'seating', False),
    ('card/table-violin', N_("Table number with a violin"), N_("Table card"), 'seating', False),
    ('document/place-cards-page', N_("Place cards to cut out"), N_("A4 page"), 'seating', False),
    ('sign/seating-floor-plan', N_("Plan of the room with tables"), N_("Large sign"), 'seating', False),
    ('sign/seating-alphabet', N_("Guests from A to Z"), N_("Large sign"), 'seating', False),
    ('sign/seating-departures', N_("Seating plan, departures board"), N_("Large sign"), 'seating', False),
    ('sign/seating-teddy', N_("Christening seating plan"), N_("Large sign"), 'seating', False),
    ('sign/seating-lavender', N_("Seating plan with lavender"), N_("Large sign"), 'seating', False),
    ('sign/seating-conference-dinner', N_("Conference dinner tables"), N_("Large sign"), 'seating', False),
    ('card/table-peonies', N_("Table number with flowers"), N_("Table card"), 'seating', False),
    ('card/table-deco', N_("Table number, green and gold"), N_("Table card"), 'seating', False),
    ('card/table-eucalyptus', N_("Table number in a wreath"), N_("Table card"), 'seating', False),
    ('card/table-tall-number', N_("Very large table number"), N_("Table card"), 'seating', False),
    ('card/table-wine-label', N_("Table number, wine label"), N_("Table card"), 'seating', False),
    ('card/table-old-book', N_("Table number, old book"), N_("Table card"), 'seating', False),
    ('card/table-starry', N_("Table number, starry night"), N_("Table card"), 'seating', False),
    ('card/table-city-postcard', N_("Table number, postcard"), N_("Table card"), 'seating', False),
    ('card/table-teddy', N_("Table number with a teddy"), N_("Table card"), 'seating', False),
    ('card/table-autumn', N_("Table number, autumn"), N_("Table card"), 'seating', False),
    ('card/table-modern', N_("Table with the names of guests"), N_("Table card"), 'seating', False),
    ('document/table-numbers-page', N_("Four table numbers to cut out"), N_("A4 page"), 'seating', False),
    ('card/tile-table-number', N_("Table number with blue tiles"), N_("Table card"), 'seating', False),
    ('card/villa-invitation', N_("House in Tuscany"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/gold-invitation', N_("Black and gold invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/gold-menu', N_("Black and gold menu"), N_("Tall card"), 'wedding', False),
    ('card/gold-place-card', N_("Black and gold place card"), N_("Name card"), 'wedding', False),
    ('card/camellia-invitation', N_("Camellia invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/white-flower-save-the-date', N_("Save the date with a white flower"), N_("Wide card"), 'wedding', False),
    ('document/wedding-newspaper', N_("Wedding newspaper"), N_("A4 page"), 'wedding', False),
    ('card/boarding-pass', N_("Boarding pass"), N_("Wide card"), 'wedding', False),
    ('card/seventies-wedding', N_("Seventies wedding"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/winter-wedding', N_("Winter wedding"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/day-in-pictures', N_("The day in small pictures"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/bridesmaid', N_("Will you be my bridesmaid?"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/just-married', N_("Just married"), N_("Wide card"), 'wedding', False),
    ('sign/unplugged-ceremony', N_("Phones away, please"), N_("Large sign"), 'wedding', False),
    ('sign/cards-and-gifts', N_("Cards and gifts"), N_("Sign"), 'wedding', False),
    ('sign/photo-guest-book', N_("Photos for the guest book"), N_("Large sign"), 'wedding', False),
    ('card/meadow-menu', N_("Meadow menu"), N_("Tall card"), 'wedding', False),
    ('card/ribbon-menu', N_("Ribbon menu"), N_("Tall card"), 'wedding', False),
    ('card/lemon-menu', N_("Lemon menu"), N_("Tall card"), 'wedding', False),
    ('card/ink-menu', N_("Dinner in ink"), N_("Tall card"), 'wedding', False),
    ('card/candlelight-menu', N_("Candlelight menu"), N_("Tall card"), 'wedding', False),
    ('card/ribbon-save-the-date', N_("Save the date with a bow"), N_("Wide card"), 'wedding', False),
    ('card/editorial-save-the-date', N_("Save the date with a photo"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/ribbon-reply', N_("Reply card"), N_("Small card"), 'wedding', False),
    ('card/olive-details', N_("Good to know"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/editorial-order-of-the-day', N_("Order of the day"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('sign/meadow-welcome', N_("Welcome sign"), N_("Large sign"), 'wedding', False),
    ('sign/olive-seating', N_("Seating plan"), N_("Large sign"), 'seating', False),
    ('sign/lemon-bar', N_("Drinks sign"), N_("Large sign"), 'wedding', False),
    ('card/ribbon-table-number', N_("Table number with a bow"), N_("Table card"), 'seating', False),
    ('card/lemon-table-number', N_("Table number with lemons"), N_("Table card"), 'seating', False),
    ('card/olive-table-number', N_("Table number with olives"), N_("Table card"), 'seating', False),
    ('card/meadow-place-card', N_("Meadow place card"), N_("Name card"), 'wedding', False),
    ('card/ink-place-card', N_("Place card in ink"), N_("Name card"), 'wedding', False),
    ('card/ink-thank-you', N_("Thank you in ink"), N_("Wide card"), 'wedding', False),
    ('card/wedding-invitation', N_("Wedding invitation"), N_("A5 card"), 'wedding', False),
    ('card/save-the-date', N_("Save the date"), N_("A5 card"), 'wedding', False),
    ('card/wedding-thank-you', N_("Wedding thank you"), N_("A6 card"), 'wedding', False),
    ('card/wedding-menu', N_("Wedding menu"), N_("Tall card"), 'wedding', False),
    ('collage/love-story', N_("Love story"), N_("Photos and a title"), 'photos', False),
    ('story/lock-screen', N_("Messages at midnight"), N_("Story"), 'social', False),
    ('instagram-post/new-album', N_("New album"), N_("Instagram post"), 'social', False),
    ('instagram-post/happy-birthday', N_("Happy birthday to you"), N_("Instagram post"), 'social', False),
    ('story/venice-by-night', N_("A city by night"), N_("Story"), 'social', False),
    ('instagram-post/myth-or-truth', N_("Myth or truth"), N_("Instagram post"), 'social', False),
    ('instagram-post/monday-bingo', N_("Monday bingo"), N_("Instagram post"), 'social', False),
    ('story/inner-weather', N_("Weather of my mood"), N_("Story"), 'social', False),
    ('instagram-post/search-bar', N_("What everybody searches for"), N_("Instagram post"), 'social', False),
    ('instagram-post/phone-note', N_("Shopping note on a phone"), N_("Instagram post"), 'social', False),
    ('story/camera-screen', N_("Before the photo"), N_("Story"), 'social', False),
    ('instagram-post/morning-light', N_("Morning light"), N_("Instagram post"), 'social', False),
    ('story/ask-me-anything', N_("Ask me anything"), N_("Story"), 'social', False),
    ('instagram-post/pile-of-prints', N_("A pile of prints"), N_("Instagram post"), 'social', False),
    ('instagram-post/first-sip', N_("First sip"), N_("Instagram post"), 'social', False),
    ('instagram-post/selected-shots', N_("Selected shots"), N_("Instagram post"), 'social', False),
    ('instagram-post/mood-board', N_("Mood board"), N_("Instagram post"), 'social', False),
    ('story/new-post', N_("I have a new post"), N_("Story"), 'social', False),
    ('instagram-post/to-be-read', N_("To be read"), N_("Instagram post"), 'social', False),
    ('story/birthday-story', N_("Birthday story"), N_("Story"), 'social', False),
    ('instagram-post/rest-is-work', N_("Rest is work too"), N_("Instagram post"), 'social', False),
    ('story/small-reminder', N_("A small reminder"), N_("Story"), 'social', False),
    ('instagram-post/desk-notes', N_("Notes from my desk"), N_("Instagram post"), 'social', False),
    ('instagram-post/new-episode', N_("New episode"), N_("Instagram post"), 'social', False),
    ('instagram-post/no-excuses', N_("No excuses"), N_("Instagram post"), 'social', False),
    ('instagram-post/small-cup', N_("A small cup"), N_("Instagram post"), 'social', False),
    ('instagram-post/daily-coffee', N_("Daily coffee"), N_("Instagram post"), 'social', False),
    ('instagram-post/win-this', N_("Win this"), N_("Instagram post"), 'social', False),
    ('instagram-post/good-bread', N_("Good bread"), N_("Instagram post"), 'social', False),
    ('instagram-post/five-tips', N_("Five tips"), N_("Instagram post"), 'social', False),
    ('story/first-coffee', N_("First coffee"), N_("Story"), 'social', False),
    ('instagram-post/ink-quote', N_("Quote with a flower"), N_("Instagram post"), 'social', False),
    ('instagram-post/lemonade', N_("Recipe"), N_("Instagram post"), 'social', False),
    ('story/this-or-that', N_("This or that"), N_("Story"), 'social', False),
    ('instagram-post/big-thank-you', N_("Thank you, everybody"), N_("Instagram post"), 'social', False),
    ('instagram-post/come-work-here', N_("Come work here"), N_("Instagram post"), 'social', False),
    ('instagram-post/quote', N_("Quote"), N_("Instagram post"), 'social', True),
    ('story/new-video', N_("New video"), N_("Story"), 'social', True),
    ('story/questions', N_("Questions"), N_("Story"), 'social', True),
    ('story/opening', N_("Opening"), N_("Story"), 'social', True),
    ('instagram-post/no', N_("No is a whole sentence"), N_("Instagram post"), 'social', False),
    ('instagram-post/be-soft', N_("Be soft"), N_("Instagram post"), 'social', False),
    ('instagram-post/free-stuff', N_("Free stuff"), N_("Instagram post"), 'social', False),
    ('instagram-post/note-to-everyone', N_("Note to everyone"), N_("Instagram post"), 'social', False),
    ('instagram-post/still-here', N_("Five stars"), N_("Instagram post"), 'social', False),
    ('instagram-post/tonight', N_("Tonight, in a glow"), N_("Instagram post"), 'social', False),
    ('instagram-post/today-menu', N_("Menu on a blackboard"), N_("Instagram post"), 'social', False),
    ('story/link-in-bio-sunny', N_("Sunny links"), N_("Link page"), 'social', False),
    ('story/link-in-bio-night', N_("Night links"), N_("Link page"), 'social', False),
    ('story/pin-lemon-pie', N_("Lemon pie"), N_("Pinterest pin"), 'social', False),
    ('story/pin-weekend-bag', N_("Weekend bag"), N_("Pinterest pin"), 'social', False),
    ('story/pin-warm-room', N_("Warm room"), N_("Pinterest pin"), 'social', False),
    ('story/three-days', N_("Three days left"), N_("Story"), 'social', False),
    ('story/now-playing', N_("Now playing"), N_("Story"), 'social', False),
    ('story/too-early-for-cake', N_("Too early for cake"), N_("Story"), 'social', False),
    ('thumbnail/game-review', N_("Game review"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/versus', N_("One against the other"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/top-ten', N_("Top ten"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/lets-play', N_("Let’s play"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/piggy-savings', N_("Saving money"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/room-makeover', N_("Room before and after"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/cold-case', N_("Unsolved case"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/ten-minute-workout', N_("Ten minutes of exercise"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/robots-explained', N_("AI for grandmothers"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/did-you-hear', N_("Did you hear that?"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/worth-it', N_("Is it worth it?"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/old-vs-new', N_("Old camera, new phone"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/thirty-days', N_("Thirty days"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/fix-it', N_("How to fix it"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/movie-night', N_("About a film"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/podcast-talk', N_("Podcast talk"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/travel-diary', N_("Travel diary"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/taste-test', N_("Taste test"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/travel', N_("Travel"), N_("Video thumbnail"), 'video', True),
    ('thumbnail/tutorial', N_("Tutorial"), N_("Video thumbnail"), 'video', True),
    ('thumbnail/comparison', N_("Comparison"), N_("Video thumbnail"), 'video', True),
    ('thumbnail/seven-mistakes', N_("Seven mistakes"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/cheap-coffee', N_("Cheap or expensive"), N_("Video thumbnail"), 'video', False),
    ('thumbnail/ten-hours', N_("Ten hours of sleep"), N_("Video thumbnail"), 'video', False),
    ('document/storyboard', N_("Storyboard"), N_("Wide A4 page"), 'video', False),
    ('poster/unplugged', N_("Unplugged"), N_("Poster"), 'concert', False),
    ('poster/the-fox-who-stayed', N_("A film with a fox"), N_("Movie poster"), 'community', False),
    ('poster/game-day', N_("Game day"), N_("Poster"), 'community', False),
    ('instagram-post/admit-one', N_("Admit one"), N_("Instagram post"), 'community', False),
    ('poster/nevermore', N_("Nevermore"), N_("Poster"), 'community', False),
    ('poster/museum-night', N_("Night of the museums"), N_("Poster"), 'community', False),
    ('poster/harvest-day', N_("Harvest day"), N_("Poster"), 'community', False),
    ('poster/city-run', N_("City run"), N_("Poster"), 'community', False),
    ('poster/christmas-market', N_("Christmas market"), N_("Poster"), 'community', False),
    ('poster/forest-cleanup', N_("Cleaning up the forest"), N_("Poster"), 'community', False),
    ('poster/bloom', N_("In bloom"), N_("Poster"), 'community', False),
    ('poster/live-tonight', N_("Live tonight"), N_("Poster"), 'concert', False),
    ('poster/kyoto', N_("Kyoto"), N_("Poster"), 'community', False),
    ('poster/birds', N_("A talk about birds"), N_("Poster"), 'community', False),
    ('poster/on-air', N_("On air"), N_("Poster"), 'community', False),
    ('poster/wild', N_("Wild animals"), N_("Poster"), 'community', False),
    ('poster/look-up', N_("Look up"), N_("Poster"), 'community', False),
    ('poster/wild-flowers', N_("Wild flowers"), N_("Poster"), 'community', False),
    ('poster/slow-photos', N_("Slow photos"), N_("Poster"), 'community', False),
    ('poster/write-it-down', N_("Write it down"), N_("Poster"), 'community', False),
    ('poster/plant-something', N_("Plant something"), N_("Poster"), 'community', False),
    ('poster/spring-fair', N_("Spring fair"), N_("Poster"), 'community', False),
    ('poster/bake-sale', N_("Bake sale"), N_("Poster"), 'community', False),
    ('poster/stand-up', N_("Stand-up comedy"), N_("Poster"), 'community', False),
    ('poster/book-club', N_("Book club"), N_("Poster"), 'community', False),
    ('poster/boo', N_("Boo!"), N_("Poster"), 'community', False),
    ('poster/carols', N_("Carols by candlelight"), N_("Poster"), 'community', False),
    ('instagram-post/egg-hunt', N_("Egg hunt"), N_("Instagram post"), 'community', False),
    ('poster/lost-cat', N_("Lost cat"), N_("Poster"), 'community', False),
    ('poster/jazz-night', N_("Jazz night"), N_("Poster"), 'concert', False),
    ('poster/saturday-market', N_("Saturday market"), N_("Poster"), 'community', False),
    ('poster/films-under-the-stars', N_("Films under the stars"), N_("Poster"), 'community', False),
    ('poster/summer-all-day', N_("Summer festival"), N_("Poster"), 'concert', False),
    ('poster/flower-workshop', N_("Flower workshop"), N_("Poster"), 'community', False),
    ('poster/yoga-in-the-park', N_("Yoga in the park"), N_("Poster"), 'community', False),
    ('poster/paper-exhibition', N_("Exhibition"), N_("Poster"), 'community', False),
    ('poster/flea-market', N_("Flea market"), N_("Poster"), 'community', True),
    ('poster/live-music', N_("Live music"), N_("Poster"), 'concert', True),
    ('poster/open-day', N_("Open day"), N_("Poster"), 'community', True),
    ('poster/business-day', N_("Business day"), N_("Poster"), 'conference', True),
    ('document/nursery-day-sheet', N_("My day at the nursery"), N_("A4 page"), 'nursery', False),
    ('document/class-timetable', N_("School timetable"), N_("Wide A4 page"), 'school', False),
    ('poster/multiplication-table', N_("Multiplication table"), N_("Poster"), 'school', False),
    ('poster/alphabet-poster', N_("The alphabet with pictures"), N_("Poster"), 'nursery', False),
    ('poster/research-poster', N_("Research poster"), N_("Poster"), 'campus', False),
    ('document/teacher-week', N_("Week of a teacher"), N_("Wide A4 page"), 'campus', False),
    ('poster/solar-system', N_("Solar system"), N_("Poster"), 'school', False),
    ('document/exam-countdown', N_("Study plan for the final exam"), N_("A4 page"), 'school', False),
    ('poster/periodic-table', N_("Periodic table"), N_("Wide A4 page"), 'school', False),
    ('poster/punctuation-marks', N_("Punctuation marks"), N_("Poster"), 'school', False),
    ('poster/figures-of-speech', N_("Figures of speech"), N_("Poster"), 'school', False),
    ('poster/roman-numerals', N_("Roman numerals"), N_("Poster"), 'school', False),
    ('poster/food-plate', N_("Healthy plate"), N_("Poster"), 'school', False),
    ('poster/literary-genres', N_("Literary genres"), N_("Poster"), 'school', False),
    ('poster/units-staircase', N_("Units of length on stairs"), N_("Wide A4 page"), 'school', False),
    ('poster/nursery-routine', N_("Our day at the nursery"), N_("Poster"), 'nursery', False),
    ('sign/group-door-sign', N_("Name of the group on the door"), N_("Large sign"), 'nursery', False),
    ('poster/farm-sounds', N_("What the animals say"), N_("Poster"), 'nursery', False),
    ('poster/week-caterpillar', N_("Days of the week with a caterpillar"), N_("Wide A4 page"), 'nursery', False),
    ('poster/four-seasons', N_("The four seasons"), N_("Poster"), 'nursery', False),
    ('document/scissors-practice', N_("Cutting along the line"), N_("Worksheet"), 'nursery', False),
    ('document/shadow-match', N_("Find the shadow"), N_("Worksheet"), 'nursery', False),
    ('document/color-the-castle', N_("Castle to color"), N_("Worksheet"), 'nursery', False),
    ('document/color-cards', N_("Color cards to cut out"), N_("A4 page"), 'nursery', False),
    ('document/settling-in-guide', N_("First week at the nursery"), N_("A4 page"), 'nursery', False),
    ('poster/nursery-enrolment', N_("Nursery enrolment"), N_("Poster"), 'nursery', False),
    ('poster/counting-poster', N_("Counting to ten"), N_("Poster"), 'nursery', False),
    ('poster/shapes-poster', N_("Friendly shapes"), N_("Poster"), 'nursery', False),
    ('poster/feelings-poster', N_("How do you feel today?"), N_("Poster"), 'nursery', False),
    ('sign/today-board', N_("Today is... calendar for the class"), N_("Large sign"), 'nursery', False),
    ('poster/class-helpers', N_("Helpers of the day"), N_("Poster"), 'nursery', False),
    ('document/coat-hook-labels', N_("Labels for the coat hooks"), N_("A4 page"), 'nursery', False),
    ('card/kindergarten-show', N_("Kindergarten show"), N_("Card, 5 × 7 inches"), 'nursery', False),
    ('document/letter-tracing', N_("Tracing letters"), N_("Worksheet"), 'nursery', False),
    ('poster/hand-washing', N_("Washing hands in six steps"), N_("Poster"), 'nursery', False),
    ('sign/first-school-day', N_("First day of school"), N_("Sign"), 'school', False),
    ('document/reading-journal', N_("Reading journal"), N_("A4 page"), 'school', False),
    ('poster/star-path-chart', N_("Path of stars for good deeds"), N_("Poster"), 'school', False),
    ('poster/parts-of-speech', N_("Parts of speech"), N_("Poster"), 'school', False),
    ('document/sums-worksheet', N_("Sums up to twenty"), N_("Worksheet"), 'school', False),
    ('instagram-post/parents-meeting', N_("Parents' meeting"), N_("Instagram post"), 'school', False),
    ('poster/class-birthdays', N_("Birthdays of the class"), N_("Poster"), 'school', False),
    ('poster/telling-time', N_("What time is it?"), N_("Poster"), 'school', False),
    ('poster/write-it-right', N_("Spelling with a hyphen"), N_("Poster"), 'school', False),
    ('sign/water-cycle', N_("Water cycle"), N_("Large sign"), 'school', False),
    ('poster/fractions-poster', N_("Fractions with pizza"), N_("Poster"), 'school', False),
    ('document/book-report', N_("Book report"), N_("A4 page"), 'school', False),
    ('poster/stop-bullying', N_("Stop bullying"), N_("Poster"), 'school', False),
    ('sign/romania-timeline', N_("Romanian history timeline"), N_("Large sign"), 'school', False),
    ('poster/lab-rules', N_("Rules in the laboratory"), N_("Poster"), 'school', False),
    ('poster/geometry-formulas', N_("Areas and perimeters"), N_("Poster"), 'school', False),
    ('document/essay-in-five', N_("Essay in five steps"), N_("A4 page"), 'school', False),
    ('poster/career-day', N_("Career day"), N_("Poster"), 'school', False),
    ('poster/freshers-ball', N_("Freshers' ball"), N_("Poster"), 'school', False),
    ('card/graduation-ceremony', N_("Graduation ceremony"), N_("Card, 5 × 7 inches"), 'school', False),
    ('document/notes-page', N_("Page for class notes"), N_("A4 page"), 'school', False),
    ('document/school-magazine', N_("School magazine"), N_("A4 page"), 'school', False),
    ('presentation/thesis-defense', N_("Thesis defense"), N_("Slide"), 'campus', False),
    ('presentation/research-results', N_("Research results"), N_("Slide"), 'campus', False),
    ('document/practice-journal', N_("Journal of teaching practice"), N_("A4 page"), 'campus', False),
    ('poster/citation-guide', N_("How to cite sources"), N_("Poster"), 'campus', False),
    ('document/thesis-plan', N_("Plan for the bachelor thesis"), N_("A4 page"), 'campus', False),
    ('poster/learning-cycle', N_("Learning by experience"), N_("Poster"), 'campus', False),
    ('document/portfolio-cover', N_("Cover of a portfolio"), N_("A4 page"), 'campus', False),
    ('poster/student-clubs-fair', N_("Fair of the student clubs"), N_("Poster"), 'campus', False),
    ('document/course-outline', N_("Course outline"), N_("A4 page"), 'campus', False),
    ('poster/public-lecture', N_("Public lecture"), N_("Poster"), 'campus', False),
    ('poster/admission-poster', N_("University admission"), N_("Poster"), 'campus', False),
    ('document/thesis-cover', N_("Cover of a thesis"), N_("A4 page"), 'campus', False),
    ('story/exam-session', N_("Exam session"), N_("Story"), 'campus', False),
    ('poster/semester-abroad', N_("Questions about a semester abroad"), N_("Poster"), 'campus', False),
    ('document/attendance-sheet', N_("Attendance sheet"), N_("Wide A4 page"), 'campus', False),
    ('document/grading-rubric', N_("Grading rubric"), N_("Wide A4 page"), 'campus', False),
    ('document/notes-for-home', N_("Notes for the parents"), N_("A4 page"), 'campus', False),
    ('document/exit-tickets', N_("Exit tickets"), N_("A4 page"), 'campus', False),
    ('document/lesson-observation', N_("Lesson observation"), N_("A4 page"), 'campus', False),
    ('poster/bloom-pyramid', N_("Bloom's taxonomy"), N_("Poster"), 'campus', False),
    ('document/know-want-learned', N_("I know, I want to know, I learned"), N_("Wide A4 page"), 'campus', False),
    ('poster/active-methods', N_("Six active teaching methods"), N_("Poster"), 'campus', False),
    ('poster/open-school', N_("Open school"), N_("Poster"), 'school', True),
    ('poster/wellness-day', N_("Wellness day"), N_("Poster"), 'community', True),
    ('poster/cooking-workshop', N_("Cooking workshop"), N_("Poster"), 'community', True),
    ('poster/leadership-workshop', N_("Leadership workshop"), N_("Poster"), 'conference', True),
    ('poster/photography-workshop', N_("Photography workshop"), N_("Poster"), 'community', True),
    ('poster/variety-show', N_("Variety show"), N_("Poster"), 'community', False),
    ('poster/sunset-cinema', N_("Cinema under the stars"), N_("Poster"), 'community', False),
    ('poster/print-fair', N_("Print fair"), N_("Poster"), 'community', False),
    ('poster/street-art', N_("Street art festival"), N_("Poster"), 'community', False),
    ('poster/paint-and-wine', N_("Paint and wine"), N_("Poster"), 'community', False),
    ('poster/cookie-day', N_("Cookie day"), N_("Poster"), 'community', False),
    ('poster/craft-club', N_("Craft club"), N_("Poster"), 'community', False),
    ('poster/sports-day', N_("Sports day"), N_("Poster"), 'community', False),
    ('poster/paper-night', N_("Paper night"), N_("Poster"), 'community', False),
    ('poster/big-idea', N_("Big idea"), N_("Poster"), 'community', False),
    ('poster/health-forum', N_("Health forum"), N_("Poster"), 'conference', True),
    ('poster/marketing-conference', N_("Marketing conference"), N_("Poster"), 'conference', True),
    ('ticket/conference-badge', N_("Conference badge"), N_("Badge"), 'conference', False),
    ('instagram-post/speaker-announcement', N_("This is our speaker"), N_("Instagram post"), 'conference', False),
    ('sign/room-directions', N_("Signpost to the rooms"), N_("Large sign"), 'conference', False),
    ('poster/psychology-conference', N_("Psychology conference"), N_("Poster"), 'conference', False),
    ('poster/farming-forum', N_("Forum for young farmers"), N_("Poster"), 'conference', False),
    ('poster/online-conference', N_("Online conference"), N_("Poster"), 'conference', True),
    ('poster/perfume-poster', N_("Perfume"), N_("Poster"), 'shop', False),
    ('instagram-post/serum-benefits', N_("Face serum with benefits"), N_("Instagram post"), 'shop', False),
    ('poster/headphones-poster', N_("Headphones"), N_("Poster"), 'shop', False),
    ('poster/sneakers-poster', N_("Sneakers on sale"), N_("Poster"), 'shop', False),
    ('poster/pizza-poster', N_("Pizza poster"), N_("Poster"), 'shop', False),
    ('instagram-post/black-friday', N_("Black Friday"), N_("Instagram post"), 'shop', False),
    ('poster/ice-cream-poster', N_("Ice cream poster"), N_("Poster"), 'shop', False),
    ('business/lunch-menu', N_("Lunch menu for the week"), N_("A4 page"), 'shop', False),
    ('business/salon-prices', N_("Price list of a hair salon"), N_("A4 page"), 'shop', False),
    ('sign/back-soon', N_("Back in a few minutes"), N_("Sign"), 'shop', False),
    ('poster/honey-poster', N_("Honey from the beekeeper"), N_("Poster"), 'shop', False),
    ('poster/coffee-bag-poster', N_("Coffee beans"), N_("Poster"), 'shop', False),
    ('instagram-post/candle-post', N_("Scented candle"), N_("Instagram post"), 'shop', False),
    ('poster/watch-poster', N_("Wrist watch"), N_("Poster"), 'shop', False),
    ('poster/phone-launch', N_("New phone"), N_("Poster"), 'shop', False),
    ('poster/chocolate-poster', N_("Chocolate"), N_("Poster"), 'shop', False),
    ('instagram-post/handbag-post', N_("Handbag"), N_("Instagram post"), 'shop', False),
    ('poster/juice-poster', N_("Fresh juice"), N_("Poster"), 'shop', False),
    ('instagram-post/armchair-sale', N_("Armchair on sale"), N_("Instagram post"), 'shop', False),
    ('instagram-post/walk-it-off', N_("Walk it off"), N_("Instagram post"), 'shop', False),
    ('instagram-post/pasta-thursday', N_("Pasta Thursday"), N_("Instagram post"), 'shop', False),
    ('instagram-post/spritz-oclock', N_("Spritz o’clock"), N_("Instagram post"), 'shop', False),
    ('instagram-post/ripe-today', N_("Ripe today"), N_("Instagram post"), 'shop', False),
    ('instagram-post/handmade-soap', N_("Handmade soap"), N_("Instagram post"), 'shop', False),
    ('instagram-post/lift-something', N_("Come and lift something"), N_("Instagram post"), 'shop', False),
    ('instagram-post/big-sale', N_("Big sale"), N_("Instagram post"), 'shop', False),
    ('story/weekend-sale', N_("Weekend sale"), N_("Story"), 'shop', False),
    ('instagram-post/served-cold', N_("Served cold"), N_("Instagram post"), 'shop', False),
    ('instagram-post/just-listed', N_("Just listed"), N_("Instagram post"), 'shop', False),
    ('instagram-post/we-are-open', N_("We are open"), N_("Instagram post"), 'shop', False),
    ('poster/kind-of-cool', N_("Kind of cool"), N_("Poster"), 'shop', False),
    ('sign/open', N_("Open, come in"), N_("Sign"), 'shop', False),
    ('sign/closed', N_("Closed for today"), N_("Sign"), 'shop', False),
    ('sign/reserved', N_("Reserved table"), N_("Sign"), 'shop', False),
    ('sign/close-the-gate', N_("Close the gate"), N_("Large sign"), 'shop', False),
    ('business/bistro-menu', N_("Bistro menu"), N_("A4 page"), 'shop', False),
    ('business/bar-menu', N_("Bar menu"), N_("A4 page"), 'shop', False),
    ('poster/street-cup', N_("Coffee on the street"), N_("Poster"), 'shop', False),
    ('poster/grand-opening', N_("Grand opening"), N_("Poster"), 'shop', False),
    ('instagram-post/spring-sale', N_("Spring sale"), N_("Instagram post"), 'shop', False),
    ('instagram-post/new-in', N_("New in the shop"), N_("Instagram post"), 'shop', False),
    ('story/only-24-hours', N_("Only 24 hours"), N_("Story"), 'shop', False),
    ('instagram-post/happy-customer', N_("Happy customer"), N_("Instagram post"), 'shop', False),
    ('business/restaurant-menu', N_("Restaurant menu"), N_("A4 page"), 'shop', False),
    ('business/gift-voucher', N_("Gift voucher"), N_("Wide card"), 'shop', False),
    ('business/thanks-for-your-order', N_("Thanks for your order"), N_("Small card"), 'shop', False),
    ('business/for-sale', N_("For sale"), N_("A4 page"), 'shop', False),
    ('business/price-list', N_("Price list"), N_("A4 page"), 'shop', False),
    ('instagram-post/summer-sale', N_("Summer sale"), N_("Instagram post"), 'shop', True),
    ('instagram-post/new-product', N_("New product"), N_("Instagram post"), 'shop', True),
    ('sign/wifi-cafe', N_("Wifi cafe"), N_("Sign"), 'shop', True),
    ('sign/wifi-classic', N_("Wifi classic"), N_("Sign"), 'shop', True),
    ('sign/wifi-night', N_("Wifi night"), N_("Sign"), 'shop', True),
    ('poster/home-for-sale', N_("Home for sale"), N_("Flyer"), 'shop', False),
    ('poster/we-clean', N_("We clean"), N_("Flyer"), 'shop', False),
    ('poster/guitar-lessons', N_("Guitar lessons"), N_("Flyer"), 'shop', False),
    ('document/bakery-invoice', N_("Warm invoice"), N_("Invoice"), 'shop', False),
    ('document/invoice', N_("Simple invoice"), N_("Invoice"), 'shop', False),
    ('document/brochure-outside', N_("Brochure, outside"), N_("Folded brochure"), 'shop', False),
    ('document/brochure-inside', N_("Brochure, inside"), N_("Folded brochure"), 'shop', False),
    ('shirt/nap-enthusiast', N_("Nap enthusiast"), N_("T-shirt print"), 'shop', False),
    ('shirt/not-a-morning-person', N_("Not a morning person"), N_("T-shirt print"), 'shop', False),
    ('card/neon-eighteen', N_("Neon eighteen"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/vinyl-thirty', N_("Thirty on vinyl"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/forty-label', N_("Forty, limited edition"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/golden-fifty', N_("Golden fifty"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/red-eggs-easter', N_("Easter card with red eggs"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/christmas-window', N_("Christmas at the window"), N_("Card, 5 × 7 inches"), 'party', False),
    ('document/love-coupons', N_("Love coupons"), N_("A4 page"), 'party', False),
    ('card/silver-wedding', N_("Silver wedding"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/gone-fishing', N_("Birthday of a fisherman"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/under-the-sea', N_("Birthday under the sea"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/pizza-party', N_("Pizza party"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/sixty-in-the-garden', N_("Sixty in the garden"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/seventy-with-photo', N_("Seventy with a photo"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/wine-birthday', N_("Birthday with wine"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/sunset-lunch', N_("Birthday at sunset"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/big-birthday-cake', N_("Birthday with a large cake"), N_("Card, 5 × 7 inches"), 'party', False),
    ('story/phone-birthday', N_("Birthday invitation for the phone"), N_("Phone, tall"), 'party', False),
    ('card/blue-bow-birthday', N_("Birthday with a blue bow"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/dinosaur-birthday', N_("Dinosaur birthday"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/space-birthday', N_("Birthday in space"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/key-to-our-home', N_("The key to our home"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/plants-housewarming', N_("Housewarming with plants"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/boxes-everywhere', N_("We have moved"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/home-blessing', N_("House blessing"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/blueprint-housewarming', N_("Housewarming, building plan"), N_("Wide card"), 'party', False),
    ('poster/home-rules', N_("Rules of our home"), N_("Poster"), 'party', False),
    ('card/grandmas-recipe', N_("Recipe card"), N_("Card"), 'party', False),
    ('card/comic-birthday', N_("Comic birthday"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/animal-party', N_("Animal party"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/cherry-picnic', N_("Cherry picnic"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/forest-party', N_("Party in the forest"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/eighth-of-march', N_("Mimosa for 8 March"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/martisor', N_("First day of spring"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/sunshine', N_("You are sunshine"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/tea-at-four', N_("Tea at four"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/fig-dinner', N_("Figs and wine"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/cocktail-evening', N_("Cocktail evening"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/disco-thirty', N_("Disco birthday"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/football-birthday', N_("Football birthday"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/striped-birthday', N_("Striped birthday"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/pink-bows', N_("Pink bows"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/midsummer-supper', N_("Midsummer supper"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/graduation', N_("Graduation"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/its-a-girl', N_("It's a girl"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/its-a-boy', N_("It's a boy"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/boy-or-girl', N_("Girl or boy? Invitation"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('instagram-post/reveal-vote', N_("Girl or boy? Vote"), N_("Instagram post"), 'baby', False),
    ('card/be-my-godparent', N_("Will you be my godmother?"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/whale-shower', N_("Baby shower with a whale"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/christening-thanks', N_("Thanks after the christening"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('document/baby-day-log', N_("Day of a baby, hour by hour"), N_("A4 page"), 'baby', False),
    ('document/my-first-times', N_("My first times"), N_("A4 page"), 'baby', False),
    ('card/shower-in-the-clouds', N_("Baby shower on the moon"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/shower-washing-line', N_("Baby shower, tiny clothes"), N_("Wide card"), 'baby', False),
    ('instagram-post/we-are-expecting', N_("We are expecting"), N_("Instagram post"), 'baby', False),
    ('poster/birth-poster', N_("Birth poster with numbers"), N_("Poster"), 'baby', False),
    ('card/twins-birth', N_("Twins were born"), N_("Wide card"), 'baby', False),
    ('sign/welcome-home-baby', N_("Welcome home, baby"), N_("Large sign"), 'baby', False),
    ('document/milestone-cards', N_("Month cards to cut out"), N_("A4 page"), 'baby', False),
    ('instagram-post/month-by-month', N_("Month by month"), N_("Instagram post"), 'baby', False),
    ('document/first-year-photos', N_("Photos of the first year"), N_("A4 page"), 'baby', False),
    ('card/turning-one', N_("First birthday"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/first-haircut-invitation', N_("First haircut"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/christening-pram', N_("Christening with a pram"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/christening-menu', N_("Christening menu"), N_("Tall card"), 'baby', False),
    ('document/favour-tags', N_("Thank-you tags for favors"), N_("A4 page"), 'baby', False),
    ('ticket/baby-sleeping', N_("Baby is sleeping"), N_("Door hanger"), 'baby', False),
    ('poster/name-poster', N_("Name for the nursery"), N_("Poster"), 'baby', False),
    ('card/hello-little-one', N_("Hello, little one"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/we-moved', N_("We moved"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/still-you', N_("Still you"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/wildflower-thank-you', N_("Thank you with wild flowers"), N_("Wide card"), 'greeting', False),
    ('card/little-thank-you', N_("A little thank you"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/easter-wreath', N_("Easter wreath"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/winter-wreath', N_("Winter wreath"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('poster/merry-and-bright', N_("Merry and bright"), N_("Poster"), 'greeting', False),
    ('poster/hello-new-year', N_("Hello, new year"), N_("Poster"), 'greeting', False),
    ('document/poppy-letter', N_("Letter with poppies"), N_("A4 page"), 'greeting', False),
    ('document/winter-letter', N_("Winter letter"), N_("A4 page"), 'greeting', False),
    ('card/forty', N_("Birthday with cake"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/kids-party', N_("Kids party"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/baby-shower', N_("Baby shower"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/christening', N_("Christening"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/new-home', N_("We moved into a new home"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/balloon-teddy-christening', N_("Christening, teddy with balloons"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/pilot-teddy-christening', N_("Christening, teddy in a plane"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/heart-balloon-christening', N_("Christening, heart balloons"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/elephant-christening', N_("Christening, elephant"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/fairy-christening', N_("Christening, fairies"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/blossom-christening', N_("Christening, blossom trees"), N_("Card, 5 × 7 inches"), 'baby', False),
    ('card/for-mum', N_("For Mum"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/birthday-invitation', N_("Birthday invitation"), N_("A5 card"), 'party', False),
    ('card/boo-party', N_("Halloween party"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/come-hungry', N_("Come hungry"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/some-bunny', N_("Easter lunch"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/thank-you', N_("Thank you"), N_("A6 card"), 'greeting', False),
    ('card/christmas-card', N_("Christmas card"), N_("A5 card"), 'greeting', False),
    ('card/butter-half', N_("My butter half"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/hello-world', N_("Hello, world"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/did-the-homework', N_("Graduation with a photo"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/fifty-years', N_("Fifty years together"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/fix-anything', N_("You can fix anything"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/get-well-soup', N_("Get well soup"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/with-you', N_("With you, quietly"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/recipe-card', N_("Recipe with a photo"), N_("Wide card"), 'greeting', False),
    ('poster/in-our-class', N_("In our class"), N_("Poster"), 'school', False),
    ('presentation/science-project', N_("Science project"), N_("Slide"), 'school', False),
    ('presentation/big-plan', N_("A big plan"), N_("Slide"), 'work', False),
    ('presentation/three-numbers', N_("Three numbers"), N_("Slide"), 'work', False),
    ('presentation/quiet-places', N_("Quiet places"), N_("Slide"), 'work', False),
    ('presentation/one-quote', N_("A quote on a slide"), N_("Slide"), 'work', False),
    ('document/cv-sidebar', N_("CV with a blue side"), N_("A4 page"), 'work', False),
    ('document/cover-letter', N_("Cover letter"), N_("A4 page"), 'work', False),
    ('document/price-offer', N_("Offer with prices"), N_("A4 page"), 'work', False),
    ('document/meeting-notes', N_("Meeting notes"), N_("A4 page"), 'work', False),
    ('document/org-chart', N_("Organization chart"), N_("Wide A4 page"), 'work', False),
    ('document/project-plan', N_("Project plan, week by week"), N_("Wide A4 page"), 'work', False),
    ('document/cv-green', N_("Résumé with a photo"), N_("A4 page"), 'work', False),
    ('document/cv-plain', N_("Plain résumé"), N_("A4 page"), 'work', False),
    ('poster/what-goes-where', N_("What goes where"), N_("Poster"), 'work', False),
    ('document/newsletter', N_("Newsletter"), N_("A4 page"), 'work', False),
    ('document/annual-report', N_("Annual report"), N_("A4 page"), 'work', False),
    ('document/proposal', N_("Proposal cover"), N_("A4 page"), 'work', False),
    ('document/media-kit', N_("Media kit"), N_("A4 page"), 'work', False),
    ('document/letterhead', N_("Letter paper"), N_("A4 page"), 'work', False),
    ('document/coffee-steps', N_("Coffee in five steps"), N_("Infographic"), 'work', False),
    ('document/week-in-numbers', N_("A week in numbers"), N_("Infographic"), 'work', False),
    ('presentation/agenda', N_("Agenda on a slide"), N_("Slide"), 'work', False),
    ('presentation/timeline', N_("Timeline"), N_("Slide"), 'work', False),
    ('presentation/team', N_("The team"), N_("Slide"), 'work', False),
    ('presentation/pricing', N_("Three prices"), N_("Slide"), 'work', False),
    ('presentation/into-the-woods', N_("Into the woods"), N_("Slide"), 'work', False),
    ('document/lesson-plan', N_("Lesson plan"), N_("A4 page"), 'campus', False),
    ('document/how-many', N_("Count and write"), N_("Worksheet"), 'nursery', False),
    ('document/comic-page', N_("Comic page"), N_("A4 page"), 'work', False),
    ('poster/contact-sheet', N_("Contact sheet"), N_("Poster"), 'photos', False),
    ('story/photo-booth', N_("Photo booth"), N_("Story"), 'photos', False),
    ('poster/vision-board', N_("Vision board"), N_("Poster"), 'photos', False),
    ('poster/heart-of-photos', N_("Heart made of photos"), N_("Poster"), 'photos', False),
    ('collage/our-year', N_("Our year in twelve photos"), N_("Wide"), 'photos', False),
    ('poster/family-tree', N_("Family tree with photos"), N_("Poster"), 'photos', False),
    ('poster/royal-pet', N_("Royal portrait of a pet"), N_("Poster"), 'photos', False),
    ('card/plane-windows', N_("Photos through the windows of a plane"), N_("Postcard"), 'photos', False),
    ('poster/greetings-by-post', N_("Postage stamps"), N_("Poster"), 'photos', False),
    ('collage/two-photos', N_("Two photos"), N_("Square"), 'photos', False),
    ('collage/four-photos', N_("Four photos"), N_("Square"), 'photos', False),
    ('collage/six-photos', N_("Six photos"), N_("Wide"), 'photos', False),
    ('collage/before-and-after', N_("Before and after"), N_("Square"), 'photos', False),
    ('collage/photo-wall', N_("Photo wall"), N_("Wide"), 'photos', False),
    ('story/scrapbook', N_("Scrapbook"), N_("Story"), 'photos', False),
    ('story/month-in-photos', N_("A month in photos"), N_("Story"), 'photos', False),
    ('poster/faces', N_("Three faces"), N_("Poster"), 'photos', False),
    ('poster/sunday-drive', N_("Sunday drive"), N_("Poster"), 'photos', False),
    ('card/postcard-sea', N_("Greetings from the sea"), N_("Postcard"), 'photos', False),
    ('card/postcard-four-places', N_("Four places"), N_("Postcard"), 'photos', False),
    ('card/postcard-back', N_("Back of a postcard"), N_("Postcard"), 'photos', False),
    ('document/yearbook', N_("Yearbook page"), N_("A4 page"), 'photos', False),
    ('logo/bakehouse', N_("Bakery logo"), N_("Logo"), 'brand', False),
    ('logo/slow-radio', N_("Radio logo"), N_("Logo"), 'brand', False),
    ('logo/casa-verde', N_("Plant shop logo"), N_("Logo"), 'brand', False),
    ('logo/highline', N_("Architect logo"), N_("Logo"), 'brand', False),
    ('logo/bee-house', N_("Beekeeper logo"), N_("Logo"), 'brand', False),
    ('logo/clay-studio', N_("Pottery logo"), N_("Logo"), 'brand', False),
    ('logo/happy-paw', N_("Vet logo"), N_("Logo"), 'brand', False),
    ('logo/robot-club', N_("Robotics club logo"), N_("Logo"), 'brand', False),
    ('business/card-electrician', N_("Business card of an electrician"), N_("Small card"), 'brand', False),
    ('business/card-dentist', N_("Business card of a dentist"), N_("Small card"), 'brand', False),
    ('logo/mellow', N_("Soft round logo"), N_("Logo"), 'brand', False),
    ('logo/signature', N_("Signature logo"), N_("Logo"), 'brand', False),
    ('business/card-flowers', N_("Business card with flowers"), N_("Small card"), 'brand', False),
    ('business/card-hills', N_("Business card with hills"), N_("Small card"), 'brand', False),
    ('business/card-monogram', N_("Business card with a letter"), N_("Small card"), 'brand', False),
    ('business/card-script', N_("Handwritten business card"), N_("Small card"), 'brand', False),
    ('business/loyalty-card', N_("Tenth coffee is free"), N_("Small card"), 'brand', False),
    ('business/business-card', N_("Business card"), N_("Small card"), 'brand', False),
    ('logo/sharp-and-kind', N_("Barber logo"), N_("Logo"), 'brand', False),
    ('logo/tuesday-flowers', N_("Flower shop logo"), N_("Logo"), 'brand', False),
    ('logo/heavy-but-friendly', N_("Gym logo"), N_("Logo"), 'brand', False),
    ('business/card-photo', N_("Business card with a photo"), N_("Business card"), 'brand', False),
    ('poster/four-moods', N_("Four moods"), N_("Poster"), 'wall', False),
    ('poster/our-song', N_("Our song"), N_("Poster"), 'wall', False),
    ('poster/cat-not-impressed', N_("In the museum"), N_("Poster"), 'wall', False),
    ('poster/good-day-receipt', N_("One good day"), N_("Poster"), 'wall', False),
    ('poster/star-map', N_("Sky of that evening"), N_("Poster"), 'wall', False),
    ('poster/our-town-map', N_("Map with our home"), N_("Poster"), 'wall', False),
    ('poster/paper-shapes', N_("Shapes, clay and light"), N_("Poster"), 'wall', False),
    ('poster/cocktail-guide', N_("Six cocktails to know by heart"), N_("Poster"), 'wall', False),
    ('poster/coffee-guide', N_("Kinds of coffee"), N_("Poster"), 'wall', False),
    ('poster/slow-down', N_("Slow down"), N_("Poster"), 'wall', False),
    ('poster/mountain-travel', N_("Go to the mountains"), N_("Poster"), 'wall', False),
    ('poster/sea-you-soon', N_("Sea you soon"), N_("Poster"), 'wall', False),
    ('poster/but-first-coffee', N_("But first, coffee"), N_("Poster"), 'wall', False),
    ('poster/good-boy', N_("Good boy"), N_("Poster"), 'wall', False),
    ('poster/read-more-books', N_("Read more books"), N_("Poster"), 'wall', False),
    ('poster/i-saw-that', N_("I saw that"), N_("Poster"), 'wall', False),
    ('poster/loud', N_("Loud"), N_("Poster"), 'wall', False),
    ('poster/rain-again', N_("Rain again"), N_("Poster"), 'wall', False),
    ('poster/kitchen-rules', N_("Kitchen rules"), N_("Poster"), 'wall', False),
    ('poster/night-train', N_("Night train"), N_("Poster"), 'wall', False),
    ('poster/front-page', N_("Front page"), N_("Poster"), 'wall', False),
    ('poster/wanted', N_("Wanted poster"), N_("Poster"), 'wall', False),
    ('poster/delta', N_("The Delta"), N_("Poster"), 'wall', False),
    ('poster/home-sampler', N_("Home in cross stitch"), N_("Poster"), 'wall', False),
    ('poster/less-but-better', N_("Less, pressed in paper"), N_("Poster"), 'wall', False),
    ('bookmark/quiet-fox', N_("Quiet fox"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/moon-phases', N_("Until the moon gets tired"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/old-tulip', N_("Old tulip"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/cat-on-books', N_("Cat on a pile of books"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/deep-whale', N_("Whale under the sea"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/reading-ruler', N_("Ruler for readers"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/rainy-window', N_("Rain at the window"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/stained-glass', N_("Stained glass window"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/reading-robot', N_("Robot that loads a story"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/film-strip', N_("Film strip bookmark"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/giraffe', N_("I am this far"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/once-upon-a-time', N_("Once upon a time"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/one-more-page', N_("One more page"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/library-receipt', N_("Library receipt"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/photo-strip', N_("Three photos and hearts"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/bouquet', N_("Bouquet with a name"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/reading-list', N_("Reading list"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/three-to-print', N_("Three travel bookmarks"), N_("Page with bookmarks"), 'bookmarks', False),
    ('bookmark/best-kindergarten-teacher', N_("For the kindergarten teacher"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/for-the-teacher', N_("For the primary school teacher"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/for-the-form-teacher', N_("For the form teacher"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-teacher', N_("Best teacher"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-mum', N_("Best mum"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-dad', N_("Best dad"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-husband', N_("Best husband"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-wife', N_("Best wife"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-friend', N_("Best friend"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-sister', N_("Best sister"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-brother', N_("Best brother"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-grandma', N_("Best grandma"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/best-grandpa', N_("Best grandpa"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/christmas-mouse', N_("Mouse with sparklers"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/winter-fox', N_("Winter fox"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/spring-squirrel', N_("Spring squirrel"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/easter-rabbit', N_("Easter rabbit with a basket"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/summer-bear', N_("Bear at the sea"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/holiday-mouse', N_("Happy holidays in the mountains"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/autumn-hedgehog', N_("Autumn hedgehog"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/stitch-chain', N_("Folk cross-stitch, spirals"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/stitch-butterflies', N_("Folk cross-stitch, butterflies"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/stitch-vine', N_("Folk cross-stitch, vine"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/stitch-hearts', N_("Folk cross-stitch, hearts"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/folk-have-a-book', N_("Proverb about books"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/folk-drop-by-drop', N_("Proverb: drop by drop"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/you-can-do-it', N_("You can do it"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/step-by-step', N_("Step by step"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/be-the-light', N_("Be the light"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/peace-of-god', N_("The peace of God"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/flower-calendar', N_("Calendar 2027 for the back"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/painted-tulips', N_("Painted tulips"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/painted-lavender', N_("Painted lavender"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/painted-magnolia', N_("Painted magnolia"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/field-flowers', N_("Field flowers"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/real-gerbera', N_("Gerbera photo"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/real-camellia', N_("Camellia photo"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/real-white-flower', N_("White flower photo"), N_("Bookmark"), 'bookmarks', False),
    ('bookmark/love-heart-dots', N_("Love you, dotted heart"), N_("Bookmark tag"), 'bookmarks', False),
    ('bookmark/love-heart-rings', N_("Love you, green heart"), N_("Bookmark tag"), 'bookmarks', False),
    ('bookmark/love-heart-folk', N_("Love you, heart with flowers"), N_("Bookmark tag"), 'bookmarks', False),
    ('bookmark/love-heart-leaves', N_("Love you, heart with leaves"), N_("Bookmark tag"), 'bookmarks', False),
    ('bookmark/love-heart-plain', N_("Love you, turquoise heart"), N_("Bookmark tag"), 'bookmarks', False),
    ('bookmark/love-heart-tape', N_("Love you, tape measure"), N_("Bookmark tag"), 'bookmarks', False),
    ('bookmark/love-hearts-page', N_("Six love you tags"), N_("Page with bookmarks"), 'bookmarks', False),
    ('cover/aloud-magazine', N_("Loud magazine"), N_("Magazine cover"), 'covers', False),
    ('cover/elsewhere-magazine', N_("Travel magazine"), N_("Magazine cover"), 'covers', False),
    ('cover/quiet-gardener', N_("Garden magazine"), N_("Magazine cover"), 'covers', False),
    ('cover/storm-novel', N_("Novel about the sea"), N_("Book cover"), 'covers', False),
    ('cover/room-twelve', N_("Crime novel"), N_("Book cover"), 'covers', False),
    ('cover/quiet-poems', N_("Cover for poems"), N_("Book cover"), 'covers', False),
    ('cover/travel-journal', N_("Travel journal"), N_("Notebook cover"), 'covers', False),
    ('cover/family-recipes', N_("Recipes of the family"), N_("Notebook cover"), 'covers', False),
    ('cover/night-drive', N_("Night drive album"), N_("Album cover"), 'covers', False),
    ('cover/star-novel', N_("Novel about the stars"), N_("Book cover"), 'covers', False),
    ('cover/garden-after-ten', N_("Garden at night"), N_("Book cover"), 'covers', False),
    ('cover/bear-and-moon', N_("Bear and moon"), N_("Children's book cover"), 'covers', False),
    ('cover/ripe-cookbook', N_("Cookbook with peaches"), N_("Book cover"), 'covers', False),
    ('cover/ideas-notebook', N_("Notebook for ideas"), N_("Notebook cover"), 'covers', False),
    ('cover/afterglow-album', N_("Afterglow"), N_("Album cover"), 'covers', False),
    ('cover/kitchen-playlist', N_("Kitchen playlist"), N_("Playlist cover"), 'covers', False),
    ('cover/awkward-podcast', N_("Awkward podcast"), N_("Podcast cover"), 'covers', False),
    ('instagram-post/slow-summer', N_("Slow summer"), N_("Album cover"), 'covers', False),
    ('instagram-post/echoes', N_("Echoes"), N_("Album cover"), 'covers', False),
    ('instagram-post/new-roots', N_("New roots"), N_("Album cover"), 'covers', False),
    ('instagram-post/long-way-home', N_("Long way home"), N_("Album cover"), 'covers', False),
    ('business/slow-magazine', N_("Magazine cover with a face"), N_("Magazine cover"), 'covers', False),
    ('business/table-magazine', N_("Food magazine cover"), N_("Magazine cover"), 'covers', False),
    ('ticket/concert-ticket', N_("Concert ticket"), N_("Ticket"), 'tickets', False),
    ('ticket/cinema-ticket', N_("Cinema ticket"), N_("Ticket"), 'tickets', False),
    ('ticket/raffle-ticket', N_("Raffle ticket"), N_("Ticket"), 'tickets', False),
    ('ticket/surprise-trip', N_("Surprise trip"), N_("Gift ticket"), 'tickets', False),
    ('document/pantry-labels', N_("Labels for jars"), N_("A4 page"), 'tickets', False),
    ('document/notebook-labels', N_("Labels for notebooks"), N_("A4 page"), 'tickets', False),
    ('ticket/museum-ticket', N_("Museum ticket"), N_("Ticket"), 'tickets', False),
    ('ticket/homemade-wine', N_("Label for homemade wine"), N_("Label"), 'tickets', False),
    ('ticket/luggage-tag', N_("Luggage tag"), N_("Label"), 'tickets', False),
    ('ticket/spa-voucher', N_("Spa voucher"), N_("Voucher"), 'tickets', False),
    ('ticket/please-coupon', N_("Coupon that says please"), N_("Voucher"), 'tickets', False),
    ('ticket/strawberry-jam', N_("Strawberry jam"), N_("Label"), 'tickets', False),
    ('ticket/candle-label', N_("Candle label"), N_("Label"), 'tickets', False),
    ('ticket/linen-tag', N_("Price tag"), N_("Label"), 'tickets', False),
    ('ticket/gift-tags', N_("Eight gift tags"), N_("Page with labels"), 'tickets', False),
    ('ticket/sticker-sheet', N_("Sheet of stickers"), N_("Page with stickers"), 'tickets', False),
    ('ticket/event-badge', N_("Badge with a photo"), N_("Badge"), 'tickets', False),
    ('ticket/do-not-disturb', N_("Do not disturb"), N_("Door hanger"), 'tickets', False),
    ('business/honey-label', N_("Honey label"), N_("Label"), 'tickets', False),
    ('banner/youtube-travel', N_("Travel channel"), N_("YouTube banner"), 'banners', False),
    ('banner/youtube-kitchen', N_("Kitchen channel"), N_("YouTube banner"), 'banners', False),
    ('banner/youtube-gaming', N_("Gaming channel"), N_("YouTube banner"), 'banners', False),
    ('banner/facebook-market', N_("Market on Saturday"), N_("Facebook cover"), 'banners', False),
    ('banner/youtube-science', N_("Science channel"), N_("YouTube banner"), 'banners', False),
    ('banner/facebook-cakes', N_("Cover of a cake shop"), N_("Facebook cover"), 'banners', False),
    ('banner/linkedin-teacher', N_("Banner of a teacher"), N_("LinkedIn banner"), 'banners', False),
    ('banner/desktop-april', N_("Wallpaper with the calendar of April"), N_("Computer wallpaper"), 'banners', False),
    ('banner/stream-thanks', N_("Thanks for watching"), N_("Stream screen"), 'banners', False),
    ('story/phone-peonies', N_("Wallpaper with peonies"), N_("Phone wallpaper"), 'banners', False),
    ('banner/linkedin-short', N_("Short and polite"), N_("LinkedIn banner"), 'banners', False),
    ('banner/linkedin-studio', N_("Studio banner"), N_("LinkedIn banner"), 'banners', False),
    ('banner/email-header', N_("Nice mail"), N_("Email header"), 'banners', False),
    ('banner/starting-soon', N_("Starting soon"), N_("Stream screen"), 'banners', False),
    ('banner/be-right-back', N_("Be right back"), N_("Stream screen"), 'banners', False),
    ('banner/video-call-room', N_("Tidy room for calls"), N_("Video call background"), 'banners', False),
    ('banner/tidy-desktop', N_("Tidy desktop"), N_("Computer wallpaper"), 'banners', False),
    ('story/phone-breathe', N_("Breathe"), N_("Phone wallpaper"), 'banners', False),
    ('poster/year-2027', N_("The year 2027"), N_("Poster"), 'plans', False),
    ('document/calendar-march', N_("Month with a photo"), N_("Calendar page"), 'plans', False),
    ('document/day-planner', N_("A good day"), N_("Planner page"), 'plans', False),
    ('document/habit-tracker', N_("Small things, every day"), N_("Planner page"), 'plans', False),
    ('poster/calendar-2028', N_("Calendar for 2028"), N_("Poster"), 'plans', False),
    ('document/cleaning-plan', N_("Cleaning plan"), N_("A4 page"), 'plans', False),
    ('document/trip-plan', N_("Plan for a trip"), N_("A4 page"), 'plans', False),
    ('poster/garden-calendar', N_("Garden calendar"), N_("Poster"), 'plans', False),
    ('document/family-week', N_("Week of the family"), N_("Wide A4 page"), 'plans', False),
    ('document/savings-tracker', N_("Savings, coin by coin"), N_("A4 page"), 'plans', False),
    ('document/meal-plan', N_("What is for dinner"), N_("Planner page"), 'plans', False),
    ('document/budget', N_("Where did it go"), N_("Planner page"), 'plans', False),
    ('document/week-plan', N_("Plan for the week"), N_("A4 page"), 'plans', False),
    ('document/month-plan', N_("Plan for the month"), N_("A4 page"), 'plans', False),
    ('document/to-do-list', N_("To-do list"), N_("A4 page"), 'plans', False),
    ('diploma/merit-diploma', N_("Diploma of merit"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/class-of-2027', N_("Class of 2027"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/kindergarten-graduation', N_("Goodbye, kindergarten"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/first-prize-wreath', N_("First prize with a wreath"), N_("A4 page"), 'diplomas', False),
    ('diploma/first-bike-ride', N_("First ride without training wheels"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/fisherman-of-the-year', N_("Fisherman of the year"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/karate-belt', N_("Black belt"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/robotics-contest', N_("Robotics contest"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/burgundy-honor', N_("Burgundy and gold"), N_("A4 page"), 'diplomas', False),
    ('diploma/black-tie-excellence', N_("Excellence in black and gold"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/engraved-certificate', N_("Engraved certificate"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/old-parchment-diploma', N_("On old parchment"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/podium-sport', N_("First on the podium"), N_("A4 page"), 'diplomas', False),
    ('diploma/top-scorer', N_("Top scorer"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/swimming-lanes', N_("Swimming diploma"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/chess-tournament', N_("Chess tournament"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/maths-olympiad', N_("Maths on the blackboard"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/alphabet-day', N_("We know the letters"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/little-scientist', N_("Little scientist"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/reader-of-the-year', N_("Reader of the year"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/drawing-contest', N_("Drawing contest"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/piano-contest', N_("Piano contest"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/dance-festival', N_("Dance festival"), N_("A4 page"), 'diplomas', False),
    ('diploma/folk-festival', N_("Folk festival"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/best-primary-teacher', N_("The best teacher"), N_("A4 page"), 'diplomas', False),
    ('diploma/white-roses-thanks', N_("Thank you with white roses"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/best-godparents', N_("The best godparents"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/best-grandmother', N_("The best grandmother"), N_("A4 page"), 'diplomas', False),
    ('diploma/dad-of-the-year', N_("Dad of the year"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/happy-pensioner', N_("Happy pensioner"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/employee-of-the-month', N_("Employee of the month"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/volunteer-tree', N_("Tree of volunteers"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/friend-of-nature', N_("Friend of nature"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/facets-participation', N_("Certificate of participation"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/coding-course', N_("Coding course"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/pottery-workshop', N_("Pottery workshop"), N_("A4 page"), 'diplomas', False),
    ('diploma/golden-chef', N_("Golden chef"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/artwork-authenticity', N_("Certificate of authenticity"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/baptism-certificate', N_("Baptism certificate"), N_("A4 page"), 'diplomas', False),
    ('diploma/brave-patient', N_("Brave patient"), N_("A4 page"), 'diplomas', False),
    ('diploma/summer-camp', N_("Summer camp diploma"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/santas-helper', N_("Santa's helper"), N_("A4 page"), 'diplomas', False),
    ('diploma/pet-adoption', N_("Pet adoption"), N_("A4 page"), 'diplomas', False),
    ('diploma/bachelor-degree', N_("Bachelor's degree"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/master-degree', N_("Master's degree"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/doctorate-diploma', N_("Doctorate"), N_("A4 page"), 'degrees', False),
    ('diploma/honoris-causa', N_("Doctor Honoris Causa"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/conservatory-degree', N_("Degree of a music academy"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/postgraduate-course', N_("Postgraduate certificate"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/agronomy-degree', N_("Degree of an agronomist"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/pedagogy-graduate', N_("Graduate in education"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/summa-cum-laude', N_("Summa cum laude"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/professor-emeritus', N_("Professor emeritus"), N_("A4 page"), 'degrees', False),
    ('diploma/deans-list', N_("Dean's list"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/best-thesis', N_("Best thesis"), N_("A4 page"), 'degrees', False),
    ('diploma/best-paper-award', N_("Best paper award"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/conference-blue-waves', N_("Certificate with blue waves"), N_("Wide A4 page"), 'conference', False),
    ('diploma/keynote-speaker', N_("Keynote speaker"), N_("Wide A4 page"), 'conference', False),
    ('diploma/medical-congress-certificate', N_("Medical congress"), N_("Wide A4 page"), 'conference', False),
    ('diploma/byzantine-symposium', N_("Byzantine symposium"), N_("Wide A4 page"), 'conference', False),
    ('diploma/tech-summit-certificate', N_("Technology summit"), N_("Wide A4 page"), 'conference', False),
    ('diploma/best-poster-award', N_("Best poster award"), N_("Wide A4 page"), 'conference', False),
    ('diploma/organizer-thanks', N_("Thanks to the organizers"), N_("Wide A4 page"), 'conference', False),
    ('diploma/session-moderator', N_("Session moderator"), N_("A4 page"), 'conference', False),
    ('diploma/teachers-conference', N_("Teachers' conference"), N_("Wide A4 page"), 'conference', False),
    ('poster/history-symposium', N_("History symposium"), N_("Poster"), 'conference', False),
    ('poster/heart-congress', N_("Cardiology congress"), N_("Poster"), 'conference', False),
    ('poster/thinking-machines', N_("Artificial intelligence conference"), N_("Poster"), 'conference', False),
    ('poster/climate-conference', N_("Climate conference"), N_("Poster"), 'conference', False),
    ('poster/education-conference', N_("Education conference"), N_("Poster"), 'conference', False),
    ('poster/women-who-lead', N_("Women who lead"), N_("Poster"), 'conference', False),
    ('poster/architecture-talks', N_("Architecture talks"), N_("Poster"), 'conference', False),
    ('poster/literature-colloquium', N_("Literature colloquium"), N_("Poster"), 'conference', False),
    ('poster/startup-summit', N_("Startup summit"), N_("Poster"), 'conference', False),
    ('poster/call-for-papers', N_("Call for papers"), N_("Poster"), 'conference', False),
    ('poster/conference-programme', N_("Conference program"), N_("Poster"), 'conference', False),
    ('diploma/conference-speaker', N_("Conference speaker"), N_("Wide A4 page"), 'conference', False),
    ('diploma/student-science-session', N_("Student science session"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/peer-reviewer', N_("Peer reviewer"), N_("A4 page"), 'degrees', False),
    ('diploma/research-internship', N_("Research internship"), N_("A4 page"), 'degrees', False),
    ('diploma/laboratory-practice', N_("Good laboratory practice"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/excellence-scholarship', N_("Excellence scholarship"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/student-mobility', N_("Semester abroad"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/academic-summer-school', N_("University summer school"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/language-certificate', N_("Language certificate"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/white-coat-ceremony', N_("White coat ceremony"), N_("A4 page"), 'degrees', False),
    ('diploma/architecture-studio', N_("Architecture project"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/best-lecturer', N_("Professor of the year"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/moot-court', N_("Best plea in court"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/debate-champion', N_("Debate champion"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/hackathon-winner', N_("Hackathon winners"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/student-association', N_("Active student"), N_("A4 page"), 'degrees', False),
    ('diploma/freshman-duckling', N_("Freshman duckling"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/exam-survivor', N_("Exam survivor"), N_("A4 page"), 'degrees', False),
    ('diploma/class-reunion', N_("Class reunion"), N_("Wide A4 page"), 'degrees', False),
    ('diploma/singing-contest', N_("Singing contest"), N_("A4 page"), 'diplomas', False),
    ('diploma/theatre-festival', N_("Theatre festival"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/photo-contest', N_("Photo contest"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/marathon-finisher', N_("Marathon finisher"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/first-aid-course', N_("First aid course"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/blood-donor', N_("Blood donor"), N_("A4 page"), 'diplomas', False),
    ('diploma/years-of-service', N_("25 years of service"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/best-colleague', N_("Best colleague"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/best-mother', N_("Mother of the year"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/best-grandfather', N_("Best grandfather"), N_("A4 page"), 'diplomas', False),
    ('diploma/first-milk-tooth', N_("First lost tooth"), N_("Wide A4 page"), 'diplomas', False),
    ('diploma/garden-of-the-year', N_("Garden of the year"), N_("Wide A4 page"), 'diplomas', False),
    ('document/diploma', N_("Diploma"), N_("A4 page"), 'diplomas', False),
    ('document/certificate', N_("Certificate"), N_("A4 page"), 'diplomas', False),
    ('document/star-of-the-week', N_("Star of the week"), N_("A4 page"), 'diplomas', False),
)

WEBSITES = (('PSDFreebies', 'https://www.psdfreebies.com/'),
            ('Free PSD Templates', 'https://free-psd-templates.com/'),
            ('Resource Boy', 'https://resourceboy.com/flyers/'),
            ('Elegantflyer', 'https://www.elegantflyer.com/'),
            ('Vecteezy', 'https://www.vecteezy.com/free-psd/template-psd-free'))


class Ready(tuple):
    """(id, name, what it is, occasion, later), and where its files are"""
    file = preview = None
    category = ''           # of an own one, next to "My templates"


def _make(file, preview, *entry):
    made = Ready(entry)
    made.file, made.preview = file, preview
    return made


def store():
    return template_store.Store(template_store.user_folder(GLib.get_user_data_dir()),
                                os.path.join(Gimp.data_directory(), FOLDER))


def categories():
    """(id, name) of all, in the order of the window"""
    return [entry[:2] for entry in occasions.OCCASIONS + KINDS]


def known(files):
    """All that there are, also those that are not on this computer. Their ids are those of catalogue.json"""
    found = []
    for name, *rest in READY:
        if name in files.templates:
            found.append(_make(files.find(name + '.xcf.xz'), os.path.join(files.packaged, *name.split('/')) + '.png', name, *rest))
    return found


def ready():
    """Those that nobody has deleted. One that is not on this computer yet has no file, open_ready() gets it"""
    files = store()
    deleted = files.deleted()
    return [_make(entry.file, entry.preview, 'file:' + entry[0], *entry[1:]) for entry in known(files)
            if entry[0] not in deleted]


def own_folder():
    return os.path.join(Gimp.directory(), FOLDER)


def own():
    """Those that somebody saved with "Save as a Template" or added here"""
    try:
        names = sorted(os.listdir(own_folder()), key=str.casefold)
    except OSError:
        return []
    found = []
    for name in names:
        if not name.startswith('.') and not name.endswith(('.png', '.json')):
            path = os.path.join(own_folder(), name)
            found.append(_make(path, path + '.png', 'own:' + name, os.path.splitext(name)[0], N_("My templates"), OWN, False))
            found[-1].category = template_package.read_note(path).get('category', '')
    return found


def _load(path):
    return Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))


# ---- The room that a text has ------------------------------------------------
# The same note as on the texts that design_builder.py makes: with it longer words get smaller letters, in Easy Edit
# and in the Text tool (gimp_layer_get_text_place), and centered ones stay in the middle.

def _box(layer):
    _ok, x, y = layer.get_offsets()
    return x, y, x + layer.get_width(), y + layer.get_height()


def _leaves(layers):
    """From the bottom to the top, without what is hidden. A frame is one thing."""
    for layer in reversed(layers):
        if layer.get_visible():
            if layer.is_group() and not layer.get_parasite(design_builder.FRAME):
                yield from _leaves(layer.get_children())
            else:
                yield layer


def note_texts(image):
    width, height = image.get_width(), image.get_height()
    layers = list(_leaves(image.get_layers()))
    boxes = [_box(layer) for layer in layers]
    for number, layer in enumerate(layers):
        if not layer.is_text_layer() or layer.get_parasite(design_builder.TEXT):
            continue
        left, top, right, foot = box = boxes[number]
        tall = foot - top

        def around(other):          # the box is on it. The box of a script is a little larger than its letters
            slack = 0.25 * tall
            return other[0] <= left + slack and other[1] <= top + slack and other[2] >= right - slack and other[3] >= foot - slack

        below = [boxes[i] for i in range(number) if not layers[i].is_text_layer() and around(boxes[i])]
        card = min(below + [(0, 0, width, height)], key=lambda other: (other[2] - other[0]) * (other[3] - other[1]))
        card = max(card[0], 0), max(card[1], 0), min(card[2], width), min(card[3], height)
        others = [boxes[i] for i in range(len(layers)) if i != number and not around(boxes[i]) and
                  (boxes[i][2] <= left or boxes[i][0] >= right or boxes[i][3] <= top + 0.3 * tall or boxes[i][1] >= foot - 0.3 * tall)]
        beside = [other for other in others if other[1] < foot - 0.2 * tall and other[3] > top + 0.2 * tall]
        gap = min(0.05 * (card[2] - card[0]), max(0, left - card[0]), max(0, card[2] - right))
        start = max([card[0] + gap] + [other[2] + gap for other in beside if other[2] <= left])
        end = min([card[2] - gap] + [other[0] - gap for other in beside if other[0] >= right])
        align = {Gimp.TextJustification.CENTER: 'center', Gimp.TextJustification.RIGHT: 'right'}.get(layer.get_justification(), 'left')
        middle = (left + right) / 2
        if align == 'left' and abs(middle - (card[0] + card[2]) / 2) < 0.015 * (card[2] - card[0]):
            align = 'center'
        limit = {'left': end - left, 'right': right - start, 'center': 2 * min(middle - start, end - middle)}[align]
        size = layer.get_font_size()[0]
        lines = max(1, (layer.get_text() or '').count('\n') + 1)
        under = [other[1] for other in others if other[1] >= foot - 0.3 * tall and other[0] < right and other[2] > left]
        note = {'name': 'Details' if lines > 1 else '', 'limit': max(limit, right - left), 'size': size, 'align': align, 'page': width,
                'spacing': tall / lines / size, 'room': max(tall, min(under + [card[3] - gap]) - top)}
        layer.attach_parasite(Gimp.Parasite.new(design_builder.TEXT, Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE,
                                                json.dumps(note).encode()))


def add_pictures(image):
    """The photos are next to the templates and not in them. The same as gimpdesigns.c does"""
    files = store()
    for layer in _all(image.get_layers()):
        note = layer.get_parasite(PICTURE)
        if not note:
            continue
        name = bytes(note.get_data()).rstrip(b'\0').decode()
        path = files.find('pictures/' + os.path.basename(name))
        if path:
            picture_ = _load(path)
            area = Gegl.Rectangle.new(0, 0, layer.get_width(), layer.get_height())
            target = layer.get_buffer()
            picture_.get_layers()[0].get_buffer().copy(area, Gegl.AbyssPolicy.NONE, target, area)
            target.flush()
            layer.update(0, 0, layer.get_width(), layer.get_height())
            layer.detach_parasite(PICTURE)
            picture_.delete()


def _all(layers):
    for layer in layers:
        yield layer
        if layer.is_group():
            yield from _all(layer.get_children())


def _get(name):
    """Downloads what is missing of it, while the window goes on"""
    files, problem, waiting = store(), [], GLib.MainLoop()
    if files.is_here(name):
        return files

    def work():
        try:
            files.get([name])
        except OSError as error:
            problem.append(error)
        GLib.idle_add(waiting.quit)
    threading.Thread(target=work, daemon=True).start()
    waiting.run()
    if problem:
        raise OSError(_("This template is downloaded when it is used for the first time, and that did not work. "
                        "Is there internet?\n\n%s") % problem[0])
    return files


def open_ready(entry):
    """Shows a copy that has no file yet, so that saving asks for a name and the template stays as it is"""
    kind, _colon, name = entry[0].partition(':')
    loaded = _load(_get(name).find(name + '.xcf.xz') if kind == 'file' else entry.file)
    add_pictures(loaded)
    image = loaded.duplicate()
    loaded.delete()
    note_texts(image)
    image.clean_all()
    Gimp.Display.new(image)
    Gimp.displays_flush()
    return image


def add_own(path):
    """A PSD or XCF file becomes a template. Returns its id"""
    name = template_package.clean_name(os.path.splitext(os.path.basename(path))[0])
    free, number = name, 1
    while os.path.exists(own_path(free)):
        number += 1
        free = '%s %d' % (name, number)
    image = _load(path)
    try:
        return save_own(image, free)
    finally:
        image.delete()


def own_path(name):
    return os.path.join(own_folder(), template_package.clean_name(name) + '.xcf')


def save_own(image, name, category=''):
    """A copy of it is a template then. One with this name is replaced. Returns its id"""
    os.makedirs(own_folder(), exist_ok=True)
    target, part = own_path(name), os.path.join(own_folder(), '.part.xcf')
    try:
        write_files(image, part, part + '.png')
        os.replace(part, target)
        os.replace(part + '.png', target + '.png')
    finally:
        for path in (part, part + '.png'):
            if os.path.exists(path):
                os.remove(path)
    template_package.write_note(target, category)       # the last one: gimpdesigns.c waits for it
    return 'own:' + os.path.basename(target)


def write_files(image, xcf, preview):
    """Of a copy, so that the image keeps its own file and its unsaved changes"""
    copy = image.duplicate()
    try:
        Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, copy, Gio.File.new_for_path(xcf), None)
        scale = min(1, PREVIEW / max(copy.get_width(), copy.get_height()))
        small = copy.get_thumbnail(max(1, round(copy.get_width() * scale)), max(1, round(copy.get_height() * scale)),
                                   Gimp.PixbufTransparency.KEEP_ALPHA)
        small.savev(preview, 'png', [], [])
    finally:
        copy.delete()


def export(image, name, category, path):
    """The file for the creator of GIMPCraft, see template_package.py"""
    texts = [layer for layer in _all(image.get_layers()) if layer.is_text_layer()]
    about = {'name': name, 'category': category, 'width': image.get_width(), 'height': image.get_height(),
             'fonts': sorted({layer.get_font().get_name() for layer in texts if layer.get_font()}),
             'texts': [layer.get_text() or '' for layer in texts]}
    with tempfile.TemporaryDirectory() as folder:
        xcf = os.path.join(folder, 'template.xcf')
        write_files(image, xcf, xcf + '.png')
        template_package.write(path, xcf, xcf + '.png', about)


def delete_own(entry):
    note = template_package.note_path(entry.file)
    if os.path.dirname(note) == own_folder():
        open(note, 'a').close()                         # older ones have none, and gimpdesigns.c waits for this
    for path in (entry.file, entry.preview, note):
        if os.path.dirname(path) == own_folder() and os.path.isfile(path):
            os.remove(path)


def picture(entry, width, height):
    """Its preview, or None"""
    try:
        return GdkPixbuf.Pixbuf.new_from_file_at_size(entry.preview, width, height)
    except GLib.Error:
        return None
