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

exports: READY, KINDS, WEBSITES, Ready, ready, own, open_ready, add_own, delete_own
used_by: templates.py
rules:   the same files as in the gallery of app/dialogs/template-gallery-dialog.c, which is only used without Python.
         The preview is a PNG of the same name, for the own ones the whole name plus ".png".
agent:   claude-opus-5-6 | anthropic | 2026-12-28 | created
"""

import json
import os

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import GdkPixbuf, Gimp, Gio, GLib

import design_builder

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

FOLDER = 'design-templates'
PREVIEW = 360
OWN = 'own'

# Next to the occasions of design_occasions.py
KINDS = (('wedding', N_("Weddings")), ('photos', N_("My photos")), ('social', N_("Social media")))

# (file, name, what it is, occasion, later: after those that can have any size and color)
READY = (
    ('card/meadow-invitation', N_("Meadow invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/ribbon-invitation', N_("Ribbon invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/lemon-invitation', N_("Lemon invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/ink-invitation', N_("Bouquet invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/olive-invitation', N_("Olive invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/candlelight-invitation', N_("Candlelight invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
    ('card/editorial-invitation', N_("Magazine invitation"), N_("Card, 5 × 7 inches"), 'wedding', False),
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
    ('sign/olive-seating', N_("Seating plan"), N_("Large sign"), 'wedding', False),
    ('sign/lemon-bar', N_("Drinks sign"), N_("Large sign"), 'wedding', False),
    ('card/ribbon-table-number', N_("Table number with a bow"), N_("Table card"), 'wedding', False),
    ('card/lemon-table-number', N_("Table number with lemons"), N_("Table card"), 'wedding', False),
    ('card/olive-table-number', N_("Table number with olives"), N_("Table card"), 'wedding', False),
    ('card/meadow-place-card', N_("Meadow place card"), N_("Name card"), 'wedding', False),
    ('card/ink-place-card', N_("Place card in ink"), N_("Name card"), 'wedding', False),
    ('card/ink-thank-you', N_("Thank you in ink"), N_("Wide card"), 'wedding', False),
    ('instagram-post/good-bread', N_("Good bread"), N_("Instagram post"), 'social', False),
    ('instagram-post/five-tips', N_("Five tips"), N_("Instagram post"), 'social', False),
    ('story/first-coffee', N_("First coffee"), N_("Story"), 'social', False),
    ('instagram-post/ink-quote', N_("Quote with a flower"), N_("Instagram post"), 'social', False),
    ('instagram-post/lemonade', N_("Recipe"), N_("Instagram post"), 'social', False),
    ('story/this-or-that', N_("This or that"), N_("Story"), 'social', False),
    ('instagram-post/big-thank-you', N_("Thank you, everybody"), N_("Instagram post"), 'social', False),
    ('instagram-post/come-work-here', N_("Come work here"), N_("Instagram post"), 'social', False),
    ('instagram-post/spring-sale', N_("Spring sale"), N_("Instagram post"), 'shop', False),
    ('instagram-post/new-in', N_("New in the shop"), N_("Instagram post"), 'shop', False),
    ('story/only-24-hours', N_("Only 24 hours"), N_("Story"), 'shop', False),
    ('instagram-post/happy-customer', N_("Happy customer"), N_("Instagram post"), 'shop', False),
    ('business/restaurant-menu', N_("Restaurant menu"), N_("A4 page"), 'shop', False),
    ('business/gift-voucher', N_("Gift voucher"), N_("Wide card"), 'shop', False),
    ('business/thanks-for-your-order', N_("Thanks for your order"), N_("Small card"), 'shop', False),
    ('poster/jazz-night', N_("Jazz night"), N_("Poster"), 'concert', False),
    ('poster/saturday-market', N_("Saturday market"), N_("Poster"), 'community', False),
    ('poster/films-under-the-stars', N_("Films under the stars"), N_("Poster"), 'community', False),
    ('poster/summer-all-day', N_("Summer festival"), N_("Poster"), 'concert', False),
    ('poster/flower-workshop', N_("Flower workshop"), N_("Poster"), 'community', False),
    ('poster/yoga-in-the-park', N_("Yoga in the park"), N_("Poster"), 'community', False),
    ('poster/paper-exhibition', N_("Exhibition"), N_("Poster"), 'community', False),
    ('card/forty', N_("Birthday with cake"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/kids-party', N_("Kids party"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/baby-shower', N_("Baby shower"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/christening', N_("Christening"), N_("Card, 5 × 7 inches"), 'party', False),
    ('card/for-mum', N_("For Mum"), N_("Card, 5 × 7 inches"), 'greeting', False),
    ('card/birthday-invitation', N_("Birthday invitation"), N_("A5 card"), 'party', False),
    ('card/wedding-invitation', N_("Wedding invitation"), N_("A5 card"), 'wedding', False),
    ('card/save-the-date', N_("Save the date"), N_("A5 card"), 'wedding', False),
    ('card/wedding-thank-you', N_("Wedding thank you"), N_("A6 card"), 'wedding', False),
    ('card/wedding-menu', N_("Wedding menu"), N_("Tall card"), 'wedding', False),
    ('collage/love-story', N_("Love story"), N_("Photos and a title"), 'photos', False),
    ('card/thank-you', N_("Thank you"), N_("A6 card"), 'greeting', False),
    ('card/christmas-card', N_("Christmas card"), N_("A5 card"), 'greeting', False),
    ('collage/two-photos', N_("Two photos"), N_("Square"), 'photos', False),
    ('collage/four-photos', N_("Four photos"), N_("Square"), 'photos', False),
    ('collage/six-photos', N_("Six photos"), N_("Wide"), 'photos', False),
    ('collage/before-and-after', N_("Before and after"), N_("Square"), 'photos', False),
    ('collage/photo-wall', N_("Photo wall"), N_("Wide"), 'photos', False),
    ('business/for-sale', N_("For sale"), N_("A4 page"), 'shop', False),
    ('business/price-list', N_("Price list"), N_("A4 page"), 'shop', False),
    ('business/business-card', N_("Business card"), N_("Small card"), 'shop', False),
    ('instagram-post/summer-sale', N_("Summer sale"), N_("Instagram post"), 'shop', True),
    ('instagram-post/new-product', N_("New product"), N_("Instagram post"), 'shop', True),
    ('sign/wifi-cafe', N_("Wifi cafe"), N_("Sign"), 'shop', True),
    ('sign/wifi-classic', N_("Wifi classic"), N_("Sign"), 'shop', True),
    ('sign/wifi-night', N_("Wifi night"), N_("Sign"), 'shop', True),
    ('instagram-post/quote', N_("Quote"), N_("Instagram post"), 'social', True),
    ('story/new-video', N_("New video"), N_("Story"), 'social', True),
    ('story/questions', N_("Questions"), N_("Story"), 'social', True),
    ('story/opening', N_("Opening"), N_("Story"), 'social', True),
    ('thumbnail/travel', N_("Travel"), N_("Video thumbnail"), 'social', True),
    ('thumbnail/tutorial', N_("Tutorial"), N_("Video thumbnail"), 'social', True),
    ('thumbnail/comparison', N_("Comparison"), N_("Video thumbnail"), 'social', True),
    ('poster/live-music', N_("Live music"), N_("Poster"), 'concert', True),
    ('poster/flea-market', N_("Flea market"), N_("Poster"), 'community', True),
    ('poster/open-day', N_("Open day"), N_("Poster"), 'community', True),
    ('poster/open-school', N_("Open school"), N_("Poster"), 'community', True),
    ('poster/wellness-day', N_("Wellness day"), N_("Poster"), 'community', True),
    ('poster/cooking-workshop', N_("Cooking workshop"), N_("Poster"), 'community', True),
    ('poster/photography-workshop', N_("Photography workshop"), N_("Poster"), 'community', True),
    ('poster/business-day', N_("Business day"), N_("Poster"), 'conference', True),
    ('poster/leadership-workshop', N_("Leadership workshop"), N_("Poster"), 'conference', True),
    ('poster/health-forum', N_("Health forum"), N_("Poster"), 'conference', True),
    ('poster/marketing-conference', N_("Marketing conference"), N_("Poster"), 'conference', True),
    ('poster/online-conference', N_("Online conference"), N_("Poster"), 'conference', True),
)

WEBSITES = (('PSDFreebies', 'https://www.psdfreebies.com/'),
            ('Free PSD Templates', 'https://free-psd-templates.com/'),
            ('Resource Boy', 'https://resourceboy.com/flyers/'),
            ('Elegantflyer', 'https://www.elegantflyer.com/'),
            ('Vecteezy', 'https://www.vecteezy.com/free-psd/template-psd-free'))


class Ready(tuple):
    """(id, name, what it is, occasion, later), and where its files are"""
    file = preview = None


def _make(file, preview, *entry):
    made = Ready(entry)
    made.file, made.preview = file, preview
    return made


def ready():
    found = []
    for name, *rest in READY:
        path = os.path.join(Gimp.data_directory(), FOLDER, *name.split('/'))
        if os.path.isfile(path + '.xcf'):
            found.append(_make(path + '.xcf', path + '.png', 'file:' + name, *rest))
    return found


def own_folder():
    return os.path.join(Gimp.directory(), FOLDER)


def own():
    """Those that somebody saved with "Save to Template Gallery" or added here"""
    try:
        names = sorted(os.listdir(own_folder()), key=str.casefold)
    except OSError:
        return []
    return [_make(os.path.join(own_folder(), name), os.path.join(own_folder(), name + '.png'),
                  'own:' + name, os.path.splitext(name)[0], N_("My templates"), OWN, False)
            for name in names if not name.startswith('.') and not name.endswith('.png')]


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


def open_ready(entry):
    """Shows a copy that has no file yet, so that saving asks for a name and the template stays as it is"""
    loaded = _load(entry.file)
    image = loaded.duplicate()
    loaded.delete()
    note_texts(image)
    image.clean_all()
    Gimp.Display.new(image)
    Gimp.displays_flush()
    return image


def add_own(path):
    """A PSD or XCF file becomes a template. Returns its id"""
    os.makedirs(own_folder(), exist_ok=True)
    name, number = os.path.splitext(os.path.basename(path))[0], 1
    file = name + '.xcf'
    while os.path.exists(os.path.join(own_folder(), file)):
        number += 1
        file = '%s %d.xcf' % (name, number)
    target = os.path.join(own_folder(), file)
    image = _load(path)
    try:
        Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, image, Gio.File.new_for_path(target), None)
        scale = min(1, PREVIEW / max(image.get_width(), image.get_height()))
        small = image.get_thumbnail(max(1, round(image.get_width() * scale)), max(1, round(image.get_height() * scale)),
                                    Gimp.PixbufTransparency.KEEP_ALPHA)
        small.savev(target + '.png', 'png', [], [])
    finally:
        image.delete()
    return 'own:' + file


def delete_own(entry):
    for path in (entry.file, entry.preview):
        if os.path.dirname(path) == own_folder() and os.path.isfile(path):
            os.remove(path)


def picture(entry, width, height):
    """Its preview, or None"""
    try:
        return GdkPixbuf.Pixbuf.new_from_file_at_size(entry.preview, width, height)
    except GLib.Error:
        return None
