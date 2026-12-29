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

"""What every layout of "Create with AI" is made of: formats, colors, and words that fit.

exports: FORMATS, PALETTES, LETTERINGS, FIELDS, LAYER_NAMES, Text, Page, stack_height, find, mix, contrast,
         palette_from_colors
used_by: design_layouts.py, design_occasions.py
rules:   every text is measured here and made to fit, so words cannot run over each other or off the page.
         No GIMP import, so that this can be tested without GIMP.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import re
import unicodedata
from math import atan2, cos, hypot, radians, sin

def N_(message): return message


# (id, name, width, height, pixels per inch)
FORMATS = (
    ('poster',   N_("Poster"),         2480, 3508, 212),        # A3
    ('flyer',    N_("Flyer"),          1748, 2480, 300),        # A5
    ('postcard', N_("Postcard"),       1748, 1240, 300),        # A6
    ('post',     N_("Instagram post"), 1080, 1350, 72),
    ('story',    N_("Story"),          1080, 1920, 72),
    ('banner',   N_("Wide banner"),    1920, 1080, 72),
)

# The names of the layers, for the translators. design_builder.py translates them.
LAYER_NAMES = (N_("Background"), N_("Shape"), N_("Shade"), N_("Picture"), N_("Block"), N_("Line"), N_("One color"),
               N_("Title"), N_("Kicker"), N_("Subtitle"), N_("When"), N_("Where"), N_("Details"), N_("Picture credit"),
               N_("Record"), N_("Ticket"),
               N_("Curtain"), N_("House"), N_("Flags"), N_("Paper"), N_("Pin"), N_("Embroidery"), N_("Candles"),
               N_("Ornament"), N_("Rays"), N_("Awning"), N_("Star"), N_("Cloth"), N_("Plate"), N_("Shelf"), N_("Leaves"),
               N_("Crowns"), N_("Confetti"), N_("Balloon"), N_("Shine"), N_("Envelope"), N_("Eggs"), N_("Snow"),
               N_("Petals"), N_("Postmark"), N_("Tape"), N_("Flowers"), N_("Name"), N_("Role"), N_("Day"), N_("Place"), N_("Programme"))

# (id, name, page, words on it, second color on it, block, words on the block)
PALETTES = (
    ('tomato',  N_("Tomato"),  '#f7ead3', '#17110f', '#c2331d', '#e5412b', '#17110f'),
    ('sun',     N_("Sun"),     '#ffc02b', '#2b1812', '#8c2a10', '#2b1812', '#ffc02b'),
    ('peach',   N_("Peach"),   '#f4b9a2', '#3e241c', '#92291b', '#3e241c', '#f4b9a2'),
    ('tulip',   N_("Tulip"),   '#f3ecdc', '#1e4a3c', '#b3122e', '#1e4a3c', '#f3ecdc'),
    ('sea',     N_("Sea"),     '#e9ece6', '#141b1d', '#2a5f70', '#17343f', '#e9ece6'),
    ('lilac',   N_("Lilac"),   '#dccfeb', '#2a1b3d', '#7d2a6c', '#2a1b3d', '#dccfeb'),
    ('gold',    N_("Gold"),    '#0c0e12', '#eeeadf', '#e2a93b', '#e2a93b', '#0c0e12'),
    ('night',   N_("Night"),   '#14213d', '#f5f1e6', '#f2c14e', '#f5f1e6', '#14213d'),
    ('mint',    N_("Mint"),    '#03033c', '#ffffff', '#62dca4', '#62dca4', '#03033c'),
    ('sage',    N_("Sage"),    '#3b5a51', '#fff6e0', '#ffdb96', '#fff6e0', '#2f4a42'),
    ('olive',   N_("Olive"),   '#f2f1ec', '#333d1a', '#5e690c', '#5c6812', '#f7f6ee'),
    ('paper',   N_("Paper"),   '#ffffff', '#111111', '#c01f2e', '#111111', '#ffffff'),
)

# (id, name, title font, its line distance, capitals)
LETTERINGS = (
    ('poster',  N_("Tall"),        'Bebas Neue Regular',     0.90, True),
    ('book',    N_("Classic"),     'EB Garamond Medium',     0.92, False),
    ('modern',  N_("Strong"),      'Montserrat Black',       1.04, False),
    ('hand',    N_("Handwritten"), 'Kaushan Script Regular', 1.06, False),
)
TEXT, BOLD = 'Montserrat Medium', 'Montserrat Bold'

# Height of a capital letter, for a font size of 1
CAPITALS = {'Bebas Neue Regular': 0.70, 'EB Garamond Medium': 0.654, 'Kaushan Script Regular': 0.742}
# How far an accent, as on Â, is above it, and how far g and the comma of ș are below the line
ACCENTS = {'Bebas Neue Regular': 0.15, 'EB Garamond Medium': 0.19, 'Kaushan Script Regular': 0.15}
TAILS = {'Bebas Neue Regular': 0.18, 'EB Garamond Medium': 0.29, 'Kaushan Script Regular': 0.37}

# What a person or the AI can fill in: (id, name, hint for the person)
FIELDS = (
    ('kicker',   N_("Small line above"), N_("For example: Book launch")),
    ('title',    N_("Title"),            N_("A few words")),
    ('subtitle', N_("Below the title"),  N_("One short sentence")),
    ('when',     N_("When"),             N_("Day and time")),
    ('where',    N_("Where"),            N_("Place and address")),
    ('details',  N_("Details"),          N_("Names, prices, a website. One on each line")),
)


# ---- Colors -----------------------------------------------------------------

def _rgb(value):
    return [int(value[i:i + 2], 16) for i in (1, 3, 5)]


def _hex(rgb):
    return '#%02x%02x%02x' % tuple(max(0, min(255, round(c))) for c in rgb)


def mix(one, other, part):
    return _hex([a + (b - a) * part for a, b in zip(_rgb(one), _rgb(other))])


def _light(value):
    parts = [c / 255 / 12.92 if c <= 10 else ((c / 255 + 0.055) / 1.055) ** 2.4 for c in _rgb(value)]
    return 0.2126 * parts[0] + 0.7152 * parts[1] + 0.0722 * parts[2]


def contrast(one, other):
    """1..21, words need 4.5"""
    a, b = sorted((_light(one), _light(other)))
    return (b + 0.05) / (a + 0.05)


def _readable(color, page, wanted):
    """color, made darker or lighter until it can be read on page"""
    end = '#000000' if _light(page) > 0.18 else '#ffffff'
    for step in range(21):
        moved = mix(color, end, step / 20)
        if contrast(moved, page) >= wanted:
            return moved
    return end


def palette_from_colors(colors):
    """(id, name, ...) like in PALETTES from [(share of the picture, '#rrggbb')], or None"""
    if not colors:
        return None

    def strength(color):
        rgb = _rgb(color)
        return (max(rgb) - min(rgb)) / 255

    colors = sorted(colors, reverse=True)
    page = colors[0][1]
    # A page of a middle gray tone is hard to read on whatever the words are
    page = mix(page, '#ffffff', 0.55) if 0.12 < _light(page) < 0.55 else page
    ink = max((color for _share, color in colors), key=lambda color: contrast(color, page))
    ink = _readable(ink, page, 7)
    accent = max((color for _share, color in colors), key=strength)
    block = accent if contrast(accent, page) >= 1.6 else ink
    on_block = max((page, ink, '#ffffff', '#111111'), key=lambda color: (contrast(color, block) >= 4.5,
                                                                        color in (page, ink),
                                                                        contrast(color, block)))
    return ('reference', N_("Your reference"), page, ink, _readable(accent, page, 4.5), block,
            _readable(on_block, block, 4.5))


# ---- Words ------------------------------------------------------------------

class Text:
    """Words with a size at which they fit. height is from the top of the capitals to the last line."""

    person = room = None                        # of which person or day it is, 0 is the first one, and how tall it may get
    hidden = False                              # nothing was written, but there is a place for it

    def __init__(self, page, text, font, size, width, most, spacing, smallest=0.5, name='Text'):
        self.page, self.font, self.name, self.text = page, font, name, text
        self.spacing, self.size, self.limit = spacing, size, width
        if text.isupper() and re.search('[ȘȚŞŢ]', text) and re.search('[ĂÂÎ]', text):
            self.spacing += 0.1                 # the comma of one line would touch the accent of the next
        elif name == 'Title' and re.search('[șțşţ]', text):
            self.spacing += 0.08                # the same with a letter as tall as l
        smallest *= size
        while True:
            self.lines, fits = self._wrap(width)
            if (fits and self.height <= most) or self.size <= smallest:
                break
            self.size = max(smallest, self.size * 0.96)
        if name == 'Title' and self._alone(self.lines):
            # Smaller, if that keeps "a" or "La" from standing on a line of its own
            size, lines = self.size, self.lines
            while self.size > max(smallest, size * 0.7) and self._alone(self.lines):
                self.size *= 0.97
                self.lines, fits = self._wrap(width)
            if self._alone(self.lines) or not fits or self.height > most:
                self.size, self.lines = size, lines
        if name != 'Title' and self._forlorn():
            # The same with "1" of "Register until September 1"
            size, lines = self.size, self.lines
            while self.size > max(smallest, size * 0.86) and self._forlorn():
                self.size *= 0.985
                self.lines, fits = self._wrap(width)
            if self._forlorn():
                self.size, self.lines = size, lines
        while self.height > most and len(self.lines) > 1:
            self.lines = self.lines[:-1]
            self.lines[-1] = self.lines[-1].rstrip(' ,.;:') + '…'
        self.width = max(map(self._length, self.lines), default=0)

    def _forlorn(self):
        """One or two letters on a line, which were not written like that"""
        written = {' '.join(line.split()) for line in self.text.split('\n')}
        return any(0 < len(line) < 3 and line not in written for line in self.lines)

    @staticmethod
    def _alone(lines):
        return len(lines) > 1 and any(len(line) < 4 for line in lines)

    @staticmethod
    def _loose(line):
        return len(line.split()[-1]) < 3

    def _length(self, line):
        return self.page.measure(line, self.font) * self.size

    def _wrap(self, width):
        lines, fits = [], True
        for paragraph in self.text.split('\n'):
            line = ''
            for word in paragraph.split():
                longer = '%s %s' % (line, word) if line else word
                if line and self._length(longer) > width:
                    lines.append(line)
                    line = word
                else:
                    line = longer
                fits = fits and self._length(line) <= width
            lines.append(line)
        # One or two words alone on the last line look forgotten
        # and "a" at the end of the first line belongs to the next one: "Hristos / a înviat!"
        if len(lines) == 2 and '\n' not in self.text and ' ' in lines[0] and (
                len(lines[1]) < 0.6 * len(lines[0]) or (self.name == 'Title' and self._loose(lines[0]))):
            words = (lines[0] + ' ' + lines[1]).split()
            options = [(' '.join(words[:i]), ' '.join(words[i:])) for i in range(1, len(words))]
            options = [pair for pair in options if max(map(self._length, pair)) <= width] or [tuple(lines)]
            lines = list(min(options, key=lambda pair: max(map(self._length, pair)) * (1.3 if self._loose(pair[0]) else 1)))
        # "Saturday, May 22, / 8 pm" and not "Saturday, May / 22, 8 pm"
        if len(lines) == 2 and '\n' not in self.text and self.name == 'When':
            words = ' '.join(lines).split()
            options = [(' '.join(words[:i]), ' '.join(words[i:])) for i in range(1, len(words)) if words[i - 1][-1] in ',;']
            options = [pair for pair in options if max(map(self._length, pair)) <= width]
            if options:
                lines = list(min(options, key=lambda pair: max(map(self._length, pair))))
        return lines, fits

    @property
    def cap(self):
        return CAPITALS.get(self.font, 0.70) * self.size

    @property
    def height(self):
        return self.rise + self.cap + (len(self.lines) - 1) * self.spacing * self.size

    @property
    def rise(self):
        """How far the accent of a capital, as in Înapoi, reaches above it"""
        first = self.lines[0] if self.lines else ''
        accents = any(letter.isupper() and any(unicodedata.combining(part) == 230
                                               for part in unicodedata.normalize('NFD', letter)) for letter in first)
        return ACCENTS.get(self.font, 0.23) * self.size if accents else 0

    @property
    def tail(self):
        """How far g and p reach below"""
        return TAILS.get(self.font, 0.27) * self.size

    def draw(self, x, y, color, align='left'):
        """y is the top of the capitals, or of the accents on them"""
        y += self.rise
        self.page.items.append({
            'type': 'text', 'name': self.name, 'text': '\n'.join(self.lines), 'font': self.font,
            'size': round(self.size, 2), 'line': self.spacing * self.size, 'cap': self.cap,
            'x': x, 'y': y, 'width': self.width, 'height': self.height - self.rise, 'color': color, 'align': align,
            'limit': self.limit, 'spacing': self.spacing, 'written': self.text, 'person': self.person, 'room': self.room,
            'hidden': self.hidden})
        return y - self.rise + self.height + self.tail


class Page:
    def __init__(self, width, height, words, pictures, palette, lettering, measure):
        self.w, self.h, self.measure = width, height, measure
        self.u = min(width, height) / 100
        self.margin = 6 * self.u
        self.wide = width > height * 1.1
        self.words = {field[0]: (words.get(field[0]) or '').strip() for field in FIELDS}
        self.words['title'] = self.words['title'] or ' '
        self.credit = (words.get('credit') or '').strip()
        self.people = [tuple(person) for person in words.get('people') or ()]       # (name, role) for each picture
        self.plan = [tuple(part) for part in words.get('plan') or ()]               # (day, place, lines) for each day or place
        self.code = words.get('code')               # whether there is a QR code, some layouts keep a place for it
        self.pictures = pictures
        _id, _name, self.page, self.ink, self.accent, self.block, self.on_block = palette
        self.on_block_soft = mix(self.on_block, self.block, 0.12)
        self.lettering = lettering
        self.items = []

    # -- Shapes

    def rect(self, x, y, w, h, color, name='Shape', **more):
        self.items.append(dict({'type': 'rect', 'name': name, 'x': x, 'y': y, 'width': w, 'height': h,
                                'color': color}, **more))

    def picture(self, x, y, w, h, shape='rect', number=0):
        self.items.append({'type': 'picture', 'name': 'Picture', 'number': number, 'x': x, 'y': y,
                           'width': w, 'height': h, 'shape': shape, 'color': mix(self.page, self.ink, 0.22),
                           'line': mix(self.page, self.ink, 0.45)})

    def space(self, x, y, size):
        """Nothing is drawn here, a QR code comes to this place"""
        self.items.append({'type': 'space', 'name': 'QR code', 'x': x, 'y': y, 'width': size, 'height': size})

    def ellipse(self, x, y, w, h, color, name='Shape'):
        self.items.append({'type': 'ellipse', 'name': name, 'x': x, 'y': y, 'width': w, 'height': h, 'color': color})

    def shape(self, outlines, color, name='Shape', **more):
        """One layer with one or more closed outlines, each a list of (x, y)"""
        self.items.append(dict({'type': 'polygon', 'name': name, 'outlines': outlines, 'color': color},
                               **self._around(outlines), **more))

    def cut(self, outlines, number=0):
        """A picture that is seen through outlines, each a list of (x, y)"""
        self.picture(0, 0, 1, 1, number=number)
        self.items[-1].update(self._around(outlines), shape='outline', outlines=outlines)

    def _around(self, outlines):
        """The part of the page that they cover"""
        across, down = [x for line in outlines for x, _y in line], [y for line in outlines for _x, y in line]
        left, top = max(0, min(across)), max(0, min(down))
        return {'x': left, 'y': top, 'width': max(1, min(self.w, max(across)) - left),
                'height': max(1, min(self.h, max(down)) - top)}

    def behind(self, place, x, y, w, h, color, name='Block'):
        """A rectangle under the items that were drawn since there were place of them"""
        self.items.insert(place, {'type': 'rect', 'name': name, 'x': x, 'y': y, 'width': w, 'height': h,
                                  'color': color})

    def parts(self, tall, wide):
        """The page in two: (x, y, width, height) for the picture and (x, width, top, foot) for the words.
        The picture is above, or on the right side when the page is wide."""
        foot = self.h - self.margin - 1.5 * self.u
        if self.wide:
            left = self.w * (1 - wide)
            return (left, 0, self.w * wide, self.h), (self.margin, left - 1.8 * self.margin, self.margin, foot)
        return ((0, 0, self.w, self.h * tall),
                (self.margin, self.w - 2 * self.margin, self.h * tall + 4.5 * self.u, foot))

    def tell(self, place, accent, ink, align='left', largest=34, skip=(), soft=None):
        """All the words: the title at the top of place and when, where and details at its foot"""
        x, width, top, foot = place
        room = foot - top
        info = [field for field in ('when', 'where', 'details') if field not in skip]
        if align == 'center':
            start = self.flow(info, x + width / 2, width, top + room * 0.56, foot,
                              [accent if field == 'when' else ink for field in info], 'center', 1.8, low=True)[0]
            x += width / 2
        else:
            start = self.beside([[field for field in info if field != 'details'],
                                 ['details'] if 'details' in info else []], x, width, top + room * 0.56, foot,
                                [ink, accent, ink, ink], low=True)
        head = [field for field in ('kicker', 'title', 'subtitle') if field not in skip]
        self.flow(head, x, width, top, start - 3 * self.u, [ink if field != 'kicker' else accent for field in head],
                  align, 2.4, largest=largest)
        self.sign(soft or ink, x, align, width)

    def windows(self, boxes):
        """One picture that is seen through several boxes"""
        left, top = min(box[0] for box in boxes), min(box[1] for box in boxes)
        self.picture(left, top, max(box[0] + box[2] for box in boxes) - left,
                     max(box[1] + box[3] for box in boxes) - top)
        self.items[-1].update(shape='windows', windows=boxes)

    def shade(self, x, y, w, h, color, strength=1.0):
        """Nothing at the top, color at the bottom"""
        self.rect(x, y, w, h, color, 'Shade', shade=strength)

    # -- Words

    def fitted(self, build, room, gap):
        """The parts that build(1) makes, or smaller ones, and shorter ones if nothing else helps"""
        shrink = 1.0
        while True:
            parts = build(shrink)
            if stack_height(parts, gap * self.u) <= room:
                return parts
            if shrink < 0.45:
                break
            shrink *= 0.95
        for part in reversed([part for part in parts if part and part.name != 'Title']):
            while stack_height(parts, gap * self.u) > room and len(part.lines) > 1:
                part.lines = part.lines[:-1]
                part.lines[-1] = part.lines[-1].rstrip(' ,.;:…') + '…'
            if stack_height(parts, gap * self.u) > room:
                parts[parts.index(part)] = None
        return parts

    def title(self, width, most, largest=60, smallest=0.04):
        _id, _name, font, spacing, capitals = self.lettering
        text = self.words['title'].upper() if capitals else self.words['title']
        return Text(self, text, font, largest * self.u, width, most, spacing, smallest, 'Title')

    def small(self, field, width, size, most=None, font=TEXT, name=None):
        if not self.words[field]:
            return None
        return Text(self, self.words[field], font, size * self.u, width, most or 1e9, 1.32, 0.55,
                    name or field.capitalize())

    def kicker(self, width, size=3.4):
        return self.small('kicker', width, size, 9 * self.u, BOLD)

    def subtitle(self, width, size=4.2, most=None):
        return self.small('subtitle', width, size, most or 22 * self.u)

    def info(self, width, size=3.0):
        """When, where and the details, as a list of Text or None"""
        return [self.small('when', width, size * 1.25, font=BOLD), self.small('where', width, size),
                self.small('details', width, size)]

    def stack(self, parts, x, y, colors, align='left', gap=1.7):
        for part, color in zip(parts, colors):
            if part:
                y = part.draw(x, y, color, align) + gap * self.u
        return y - gap * self.u

    def flow(self, fields, x, width, top, foot, colors, align='left', gap=2.4, low=False, size=1.0, largest=34,
             share=0.6):
        """Fields below each other between top and foot, as large as they fit. low: they stand on the foot.
        Returns where they begin and end."""
        room = foot - top

        def build(k):
            sizes = {'kicker': 3.4, 'subtitle': 4.0, 'when': 3.7, 'where': 3.0, 'details': 2.9}
            parts = []
            for field in fields:
                if field == 'title':
                    parts.append(self.title(width, room * share * k, largest))
                elif field == 'credit':
                    parts.append(Text(self, self.credit, TEXT, 1.35 * self.u, width, 3 * self.u, 1.2, 0.6,
                                      'Picture credit') if self.credit else None)
                else:
                    parts.append(self.small(field, width, sizes[field] * size * k,
                                            font=BOLD if field in ('kicker', 'when') else TEXT))
            return parts

        parts = self.fitted(build, room, gap)
        if not any(parts):
            return (foot, foot) if low else (top, top)
        height = stack_height(parts, gap * self.u)
        y = foot - height if low else top
        self.stack(parts, x, y, colors, align, gap)
        return y, y + height

    def beside(self, columns, x, width, top, foot, colors, low=False, size=1.0, line=None, gap=4):
        """Lists of fields next to each other. Without a field that is empty, the others get its place.
        line: the color of a line above each. Returns where they begin."""
        columns = [[field for field in fields if self.words[field]] for fields in columns]
        columns = [fields for fields in columns if fields]
        if not columns:
            return foot if low else top
        each = (width - gap * self.u * (len(columns) - 1)) / len(columns)
        above = 2.4 * self.u if line else 0
        table = dict(zip(('subtitle', 'when', 'where', 'details'), colors))

        def place(start):
            for number, fields in enumerate(columns):
                left = x + number * (each + gap * self.u)
                if line:
                    self.rect(left, start, each, 0.35 * self.u, line, 'Line')
                self.flow(fields, left, each, start + above, foot, [table[field] for field in fields], gap=1.7,
                          size=size)

        if low:
            # How tall they are is only known when they are there
            before, tallest = len(self.items), 0
            for fields in columns:
                begin, end = self.flow(fields, x, each, top + above, foot, ['#000000'] * 4, gap=1.7, size=size)
                tallest = max(tallest, end - begin)
            del self.items[before:]
            top = foot - tallest - above - 0.01
        place(top)
        return top

    def rows(self, x, width, top, foot, line, ink, low=True):
        """The details, with a line above each. Returns where they begin."""
        lines = [text for text in self.words['details'].split('\n') if text.strip()]
        words, pad = dict(self.words), 2.1 * self.u

        def build(k):
            parts = []
            for text in lines:
                self.words['details'] = text
                parts.append(self.small('details', width, 3.4 * k))
            return parts

        rows = [row for row in self.fitted(build, foot - top - 2 * pad * len(lines), 0) if row]
        self.words = words
        height = sum(row.height + row.tail + 2 * pad for row in rows)
        start = y = foot - height if low else top
        for row in rows:
            self.rect(x, y, width, 0.35 * self.u, line if row is rows[0] else ink, 'Line')
            y = row.draw(x, y + pad + 0.4 * row.tail, ink) + pad - 0.4 * row.tail
        return start

    def column(self, x, width, top, foot, largest, sizes, colors):
        """Title at the top and info at the bottom of the same column, whatever there is to say"""
        room = foot - top
        info = self.fitted(lambda k: self.info(width, sizes[2] * k), room * 0.42, 1.7)
        room -= stack_height(info, 1.7 * self.u) + 4 * self.u

        def head(k):
            around = [self.kicker(width, sizes[0] * k), self.subtitle(width, sizes[1] * k)]
            # With k, or a short title would stay as large and push the subtitle out
            most = (room - stack_height(around, 3 * self.u) - 7 * self.u) * k
            return [around[0], self.title(width, max(6 * self.u * k, most), largest), around[1]]

        self.stack(self.fitted(head, room, 3), x, top, colors, gap=3)
        self.stack(info, x, foot - stack_height(info, 1.7 * self.u), colors)

    def sign(self, color, x=None, align='left', width=None):
        """Who made the picture, small, on the lower edge"""
        if self.credit:
            text = Text(self, self.credit, TEXT, 1.35 * self.u, width or self.w - 2 * self.margin,
                        2 * self.u, 1.2, 0.6, 'Picture credit')
            x = self.margin if x is None else x
            text.draw(x, self.h - 2.4 * self.u - text.cap, color, align)


def stack_height(parts, gap):
    parts = [part for part in parts if part]
    return sum(part.height + part.tail for part in parts) + gap * max(0, len(parts) - 1)


def find(table, name):
    """The entry with this id, or the first one"""
    return next((entry for entry in table if entry[0] == name), table[0])


# ---- Another hue ---------------------------------------------------------------

def _linear(value):
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


def _to_lab(color):
    """Oklab: the same lightness there looks equally light in every hue"""
    r, g, b = (_linear(int(color[i:i + 2], 16) / 255) for i in (1, 3, 5))
    l, m, s = ((0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b) ** (1 / 3),
               (0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b) ** (1 / 3),
               (0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b) ** (1 / 3))
    return (0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s)


def _from_lab(light, a, b):
    l, m, s = ((light + 0.3963377774 * a + 0.2158037573 * b) ** 3, (light - 0.1055613458 * a - 0.0638541728 * b) ** 3,
               (light - 0.0894841775 * a - 1.2914855480 * b) ** 3)
    return (4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s, -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)


def turned(color, angle):
    """The color with another hue, as light as before, so that words can still be read on it"""
    if not angle:
        return color
    light, a, b = _to_lab(color)
    strong, hue = hypot(a, b), atan2(b, a) + radians(angle)
    for _try in range(40):                          # less strong, until the screen can show it
        rgb = _from_lab(light, strong * cos(hue), strong * sin(hue))
        if all(-0.002 <= part <= 1.002 for part in rgb):
            break
        strong *= 0.95
    rgb = [min(1, max(0, part)) for part in rgb]
    return '#' + ''.join('%02x' % round(255 * (12.92 * part if part <= 0.0031308 else 1.055 * part ** (1 / 2.4) - 0.055))
                         for part in rgb)


def strongest(colors):
    """The one with the most color in it, or a red one"""
    return max((color for color in colors if hypot(*_to_lab(color)[1:]) > 0.05), key=lambda color: hypot(*_to_lab(color)[1:]),
               default='#d9584a')
