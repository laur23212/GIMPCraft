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

"""The layouts of "Create with AI": where the words and the pictures go.

exports: FORMATS, LAYOUTS, PALETTES, LETTERINGS, FIELDS, arrange, contrast, palette_from_colors
used_by: create_ai.py, design_ai.py, design_builder.py, design_jobs.py, test-design-layouts.py
rules:   an AI never says where something goes, it only fills in a layout. Every text is measured
         here and made to fit, so words cannot run over each other or off the page.
         A layout must work for every format, without a picture and with only a title.
         No GIMP import, so that this can be tested without GIMP.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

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

# (id, name, for the AI: when it is right, most pictures it shows)
# The names of the layers, for the translators. design_builder.py translates them.
LAYER_NAMES = (N_("Background"), N_("Shape"), N_("Shade"), N_("Picture"), N_("Block"), N_("Line"), N_("One color"),
               N_("Title"), N_("Kicker"), N_("Subtitle"), N_("When"), N_("Where"), N_("Details"), N_("Picture credit"))

LAYOUTS = (
    ('full',      N_("Big picture"),   "one strong photo fills the page, words on it. Nature, travel, concerts, films", 1),
    ('gallery',   N_("Gallery"),       "one framed picture with calm space around it. Art, books, exhibitions, music", 1),
    ('block',     N_("Color block"),   "picture above, a strong block of color with the words below. Works for everything", 1),
    ('headline',  N_("Huge title"),    "a very large short title, the picture below it. Festivals, sales, sport", 1),
    ('arch',      N_("Arch"),          "picture in a round arch, centered words. Weddings, food, fashion, invitations", 1),
    ('side',      N_("Side by side"),  "a narrow column of words beside a tall picture. Talks, portraits, workshops", 1),
    ('tint',      N_("One color"),     "the photo in a single color behind large words. Music, theatre, night events", 1),
    ('programme', N_("Programme"),     "mostly words in clear lines, a small picture. Conferences with many details", 1),
    ('collage',   N_("Collage"),       "several pictures in a grid. Family, trips, products. Best with 3 to 5 pictures", 5),
    ('card',      N_("Greeting"),      "photo with a white border and handwritten words. Postcards, greetings, thanks", 1),
)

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
    ('paper',   N_("Paper"),   '#ffffff', '#111111', '#c01f2e', '#111111', '#ffffff'),
)

# (id, name, title font, its line distance, capitals)
LETTERINGS = (
    ('poster',  N_("Tall"),        'Bebas Neue Regular',     0.90, True),
    ('book',    N_("Classic"),     'EB Garamond Medium',     0.92, False),
    ('modern',  N_("Strong"),      'Montserrat Black',       1.00, False),
    ('hand',    N_("Handwritten"), 'Kaushan Script Regular', 1.06, False),
)
TEXT, BOLD = 'Montserrat Medium', 'Montserrat Bold'

# Height of a capital letter, for a font size of 1
CAPITALS = {'Bebas Neue Regular': 0.70, 'EB Garamond Medium': 0.654, 'Kaushan Script Regular': 0.742}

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

    def __init__(self, page, text, font, size, width, most, spacing, smallest=0.5, name='Text'):
        self.page, self.font, self.name, self.text = page, font, name, text
        self.spacing, self.size = spacing, size
        smallest *= size
        while True:
            self.lines, fits = self._wrap(width)
            if (fits and self.height <= most) or self.size <= smallest:
                break
            self.size = max(smallest, self.size * 0.96)
        while self.height > most and len(self.lines) > 1:
            self.lines = self.lines[:-1]
            self.lines[-1] = self.lines[-1].rstrip(' ,.;:') + '…'
        self.width = max(map(self._length, self.lines), default=0)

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
        if len(lines) == 2 and '\n' not in self.text and len(lines[1]) < 0.6 * len(lines[0]) and ' ' in lines[0]:
            words = (lines[0] + ' ' + lines[1]).split()
            options = [(' '.join(words[:i]), ' '.join(words[i:])) for i in range(1, len(words))]
            lines = list(min(options, key=lambda pair: max(map(self._length, pair))))
        return lines, fits

    @property
    def cap(self):
        return CAPITALS.get(self.font, 0.70) * self.size

    @property
    def height(self):
        return self.cap + (len(self.lines) - 1) * self.spacing * self.size

    @property
    def tail(self):
        """How far g and p reach below"""
        return {'Bebas Neue Regular': 0.14, 'Kaushan Script Regular': 0.36}.get(self.font, 0.24) * self.size

    def draw(self, x, y, color, align='left'):
        """y is the top of the capitals"""
        self.page.items.append({
            'type': 'text', 'name': self.name, 'text': '\n'.join(self.lines), 'font': self.font,
            'size': round(self.size, 2), 'line': self.spacing * self.size, 'cap': self.cap,
            'x': x, 'y': y, 'width': self.width, 'height': self.height, 'color': color, 'align': align})
        return y + self.height + self.tail


class Page:
    def __init__(self, width, height, words, pictures, palette, lettering, measure):
        self.w, self.h, self.measure = width, height, measure
        self.u = min(width, height) / 100
        self.margin = 6 * self.u
        self.wide = width > height * 1.1
        self.words = {field[0]: (words.get(field[0]) or '').strip() for field in FIELDS}
        self.words['title'] = self.words['title'] or ' '
        self.credit = (words.get('credit') or '').strip()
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


# ---- The layouts ------------------------------------------------------------

def _full(p):
    dark, light = sorted((p.page, p.ink), key=_light)
    accent = _readable(p.accent, dark, 8)
    inner = p.w - 2 * p.margin
    p.rect(0, 0, p.w, p.h, dark, 'Background')
    p.picture(0, 0, p.w, p.h)
    columns = inner * (0.72 if p.wide else 1)
    parts = p.fitted(lambda k: [p.kicker(columns, 3.4 * k), p.title(columns, p.h * (0.36 if p.wide else 0.3) * k, 34),
                                p.subtitle(columns, 4.2 * k)] + p.info(columns, 3.0 * k),
                     p.h - 2 * p.margin - 2.5 * p.u, 2.6)
    height = stack_height(parts, 2.6 * p.u)
    top = p.h - p.margin - 2.5 * p.u - height
    start = max(0, top - 0.3 * p.h)
    p.shade(0, start, p.w, max(top + 0.12 * p.h, start + 1) - start, dark, 0.86)
    p.rect(0, top + 0.12 * p.h, p.w, p.h - top - 0.12 * p.h, dark, 'Shade', opacity=86)
    p.stack(parts, p.margin, top, [accent, light, light] + [accent, light, light],
            gap=2.6)
    p.sign(mix(light, dark, 0.3))


def _gallery(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    foot = p.h - p.margin - 1.5 * p.u
    if p.wide:
        side = p.h - 2 * p.margin
        x = p.w - p.margin - min(side, p.w * 0.46)
        p.picture(x, p.margin, p.w - p.margin - x, side)
        inner = x - 2.4 * p.margin
        p.column(p.margin, inner, p.margin, foot, 22, (3.4, 3.8, 2.9), [p.accent, p.ink, p.ink])
        p.sign(mix(p.ink, p.page, 0.25), width=inner)
        return
    inner, center = p.w - 2 * p.margin, p.w / 2
    head = p.fitted(lambda k: [p.kicker(inner, 3.4 * k), p.title(inner, p.h * 0.2 * k, 24),
                               p.subtitle(inner * 0.86, 3.8 * k)], p.h * 0.33, 3)
    y = p.stack(head, center, p.margin * 1.2, [p.accent, p.ink, p.ink], 'center', 3)
    info = p.fitted(lambda k: p.info(inner * 0.9, 2.8 * k), p.h * 0.24, 1.7)
    bottom = foot - stack_height(info, 1.7 * p.u)
    p.stack(info, center, bottom, [p.accent, p.ink, p.ink], 'center')
    top, end = y + 4 * p.u, bottom - 5 * p.u
    width = min(inner, (end - top) * 1.5)
    p.picture(center - width / 2, top, width, end - top)
    p.sign(mix(p.ink, p.page, 0.25), center, 'center')


def _block(p):
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    if p.wide:
        cut = p.w * 0.5
        p.picture(0, 0, cut, p.h)
        x, inner, top = cut + p.margin, p.w - cut - 2 * p.margin, p.margin
    else:
        cut = p.h * 0.52
        p.picture(0, 0, p.w, cut)
        x, inner, top = p.margin, p.w - 2 * p.margin, cut + p.margin
    foot = p.h - p.margin - 2 * p.u
    p.column(x, inner, top, foot, 40, (3.4, 3.6, 2.8), [p.on_block] * 3)
    p.sign(p.on_block_soft, x, width=inner)


def _headline(p):
    inner = p.w - 2 * p.margin
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    head = p.fitted(lambda k: [p.kicker(inner, 3.4 * k), p.title(inner, p.h * (0.34 if p.wide else 0.3) * k, 78)],
                    p.h * 0.42, 2.6)
    y = p.stack(head, p.margin, p.margin, [p.accent, p.ink], gap=2.6) + 3 * p.u
    foot = p.h - p.margin - 1.5 * p.u
    half = (inner - 4 * p.u) / 2
    left = p.fitted(lambda k: [p.subtitle(half, 3.8 * k), p.small('when', half, 3.6 * k, font=BOLD)], p.h * 0.28, 2)
    right = p.fitted(lambda k: [p.small('where', half, 2.9 * k), p.small('details', half, 2.9 * k)], p.h * 0.28, 2)
    if not any(left):
        left, right = right, []
    height = max(stack_height(left, 2 * p.u), stack_height(right, 2 * p.u))
    bottom = foot - height
    p.picture(0, y, p.w, max(1, bottom - 4 * p.u - y))
    p.stack(left, p.margin, bottom, [p.ink, p.accent], gap=2)
    p.stack(right, p.margin + half + 4 * p.u, bottom, [p.ink, p.ink], gap=2)
    p.sign(mix(p.ink, p.page, 0.25))


def _arch(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    foot = p.h - p.margin - 2 * p.u
    if p.wide:
        width = min(p.w * 0.4, (p.h - 2 * p.margin) * 0.86)
        p.picture(p.w - 1.5 * p.margin - width, p.margin, width, p.h - 2 * p.margin, 'arch')
        inner = p.w - 3.5 * p.margin - width
        center, top = p.margin + inner / 2, p.margin
        room, share = p.h - 2 * p.margin - 3 * p.u, 0.3
    else:
        inner, center = p.w - 2 * p.margin, p.w / 2
        room, share = p.h * 0.5, 0.17
    parts = p.fitted(lambda k: [p.kicker(inner, 3.2 * k), p.title(inner, p.h * share * k, 24),
                                p.subtitle(inner * 0.92, 3.6 * k)] + p.info(inner, 2.8 * k), room, 2.4)
    colors = [p.accent, p.ink, p.ink] + [p.accent, p.ink, p.ink]
    height = stack_height(parts, 2.4 * p.u)
    if p.wide:
        p.stack(parts, center, max(top, (p.h - height) / 2), colors, 'center', 2.4)
    else:
        y = foot - height
        top = p.margin * 1.1
        tall = y - 5 * p.u - top
        width = min(inner * 0.86, tall * 0.92)
        p.picture(center - width / 2, top, width, tall, 'arch')
        p.stack(parts, center, y, colors, 'center', 2.4)
    p.sign(mix(p.ink, p.page, 0.25), center, 'center', inner)


def _side(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    inner = p.w - 2 * p.margin
    foot = p.h - p.margin - 1.5 * p.u
    column = (0.36 if p.wide else 0.38) * p.w
    # The title goes over the whole width, above the two columns
    head = p.fitted(lambda k: [p.kicker(inner, 3.4 * k), p.title(inner, p.h * (0.26 if p.wide else 0.24) * k, 40)],
                    p.h * 0.36, 2.6)
    y = p.stack(head, p.margin, p.margin, [p.accent, p.ink], gap=2.6) + 4 * p.u
    p.picture(column, y, p.w - column, p.h - y)
    p.rect(0, y, column, p.h - y, p.block, 'Block')
    width = column - p.margin - 3 * p.u
    room = foot - y - 5 * p.u
    subtitle = p.fitted(lambda k: [p.subtitle(width, 3.6 * k)], room * 0.4, 0)
    p.stack(subtitle, p.margin, y + 5 * p.u, [p.on_block])
    info = p.fitted(lambda k: p.info(width, 2.7 * k), room - stack_height(subtitle, 0) - 4 * p.u, 1.7)
    p.stack(info, p.margin, foot - stack_height(info, 1.7 * p.u), [p.on_block] * 3)
    p.sign(p.on_block_soft, width=width)


def _tint(p):
    # The lightest part of the picture stays dark enough for the words, or light enough
    other = '#000000' if _light(p.on_block) > _light(p.block) else '#ffffff'
    strong = p.block
    for step in range(20):
        strong = mix(p.block, other, step / 20)
        if contrast(strong, p.on_block) >= 7:
            break
    weak = p.block
    for step in range(20):
        weak = mix(p.block, p.on_block, 0.4 - step / 50)
        if contrast(weak, p.on_block) >= 3.4:
            break
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    p.picture(0, 0, p.w, p.h)
    dark, light = sorted((strong, weak), key=_light)
    p.items.append({'type': 'tint', 'name': 'One color', 'x': 0, 'y': 0, 'width': p.w, 'height': p.h,
                    'dark': dark, 'light': light})
    inner = p.w - 2 * p.margin
    foot = p.h - p.margin - 2 * p.u
    columns = inner * (0.7 if p.wide else 1)
    info = p.fitted(lambda k: p.info(columns, 3.0 * k), p.h * 0.28, 1.7)
    head = p.fitted(lambda k: [p.kicker(inner, 3.4 * k), p.title(inner, p.h * (0.36 if p.wide else 0.44) * k, 70),
                               p.subtitle(columns, 4 * k)],
                    foot - p.margin - stack_height(info, 1.7 * p.u) - 4 * p.u, 3)
    p.stack(head, p.margin, p.margin, [p.on_block] * 3, gap=3)
    p.stack(info, p.margin, foot - stack_height(info, 1.7 * p.u), [p.on_block] * 3)
    p.sign(p.on_block, width=inner)


def _programme(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    inner = p.w - 2 * p.margin
    foot = p.h - p.margin - 1.5 * p.u
    line = 0.35 * p.u
    head = p.fitted(lambda k: [p.kicker(inner, 3.4 * k), p.title(inner, p.h * (0.27 if p.wide else 0.25) * k, 34)],
                    p.h * 0.36, 2.6)
    y = p.stack(head, p.margin, p.margin, [p.accent, p.ink], gap=2.6) + 3.5 * p.u
    p.rect(p.margin, y, inner, line, p.ink, 'Line')
    y += line + 3.5 * p.u
    gap = 5 * p.u
    if p.wide:
        left = inner * 0.32
        p.picture(p.margin, y, left, foot - y)
        x, width = p.margin + left + gap, inner - left - gap
        parts = p.fitted(lambda k: [p.subtitle(width, 3.6 * k)] + p.info(width, 3.2 * k), foot - y, 2.4)
        p.stack(parts, x, y, [p.ink, p.accent, p.ink, p.ink], gap=2.4)
    else:
        half = (inner - gap) / 2
        below = p.fitted(lambda k: [p.subtitle(inner, 4 * k), p.small('details', inner, 3.6 * k)], (foot - y) * 0.55, 3)
        need = stack_height(below, 3 * p.u)
        tall = min(half * 1.6, foot - y - need - (7 * p.u + line if need else 0))
        p.picture(p.margin + half + gap, y, half, tall)
        head = p.fitted(lambda k: [p.small('when', half, 4.6 * k, font=BOLD), p.small('where', half, 3.0 * k)], tall, 2.4)
        if any(head):
            p.stack(head, p.margin, y, [p.accent, p.ink], gap=2.4)
        y += tall + 3.5 * p.u
        if need:
            p.rect(p.margin, y, inner, line, p.ink, 'Line')
            p.stack(below, p.margin, y + line + 3.5 * p.u, [p.ink, p.ink], gap=3)
    p.sign(mix(p.ink, p.page, 0.25))


def _collage(p):
    count = max(1, min(5, p.pictures))
    gap = 1.2 * p.u
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    # The words get a tile of their own, the pictures share the rest
    if p.wide:
        words = (0, 0, p.w * 0.38, p.h)
        area = (p.w * 0.38 + gap, 0, p.w * 0.62 - gap, p.h)
    else:
        words = (0, p.h * 0.6, p.w, p.h * 0.4)
        area = (0, 0, p.w, p.h * 0.6 - gap)
    x, y, w, h = area
    rows = {1: [1], 2: [2] if w > h * 0.9 else [1, 1], 3: [1, 2], 4: [2, 2], 5: [2, 3]}[count]
    number, tall = 0, (h - gap * (len(rows) - 1)) / len(rows)
    for row, columns in enumerate(rows):
        width = (w - gap * (columns - 1)) / columns
        for column in range(columns):
            p.picture(x + column * (width + gap), y + row * (tall + gap), width, tall, number=number)
            number += 1
    x, y, w, h = words
    p.rect(x, y, w, h, p.block, 'Block')
    inner, foot = w - 2 * p.margin, y + h - p.margin - 1.5 * p.u
    p.column(x + p.margin, inner, y + p.margin, foot, 30, (3, 3.4, 2.6), [p.on_block] * 3)
    p.sign(p.on_block_soft, x + p.margin, width=inner)


def _card(p):
    paper = p.page if _light(p.page) > 0.7 else '#fbf8f1'
    ink = p.ink if contrast(p.ink, paper) >= 7 else _readable(p.page, paper, 7)
    accent = _readable(p.accent, paper, 4.5)
    border = 4 * p.u
    inner, center = p.w - 2 * p.margin, p.w / 2
    p.rect(0, 0, p.w, p.h, paper, 'Background')
    foot = p.h - 2.8 * p.u - (3 * p.u if p.credit else border * 0.6)
    lettering = p.lettering
    p.lettering = LETTERINGS[3] if lettering[0] == 'poster' else lettering      # it is a card, not a poster
    parts = p.fitted(lambda k: [p.kicker(inner, 2.8 * k), p.title(inner, p.h * 0.17 * k, 17),
                                p.subtitle(inner * 0.9, 3.4 * k)] + p.info(inner * 0.9, 2.6 * k), p.h * 0.5, 2.2)
    p.lettering = lettering
    y = foot - stack_height(parts, 2.2 * p.u)
    p.picture(border, border, p.w - 2 * border, y - 4 * p.u - border)
    p.stack(parts, center, y, [accent, ink, ink, accent, ink, ink], 'center', 2.2)
    p.sign(mix(ink, paper, 0.25), center, 'center')


_DRAW = {'full': _full, 'gallery': _gallery, 'block': _block, 'headline': _headline, 'arch': _arch,
         'side': _side, 'tint': _tint, 'programme': _programme, 'collage': _collage, 'card': _card}


def find(table, name):
    """The entry with this id, or the first one"""
    return next((entry for entry in table if entry[0] == name), table[0])


def arrange(layout, width, height, words, pictures, palette, lettering, measure):
    """What to draw, from the back to the front.

    words:    {field: text}, also "credit"
    pictures: how many there are
    palette:  an entry of PALETTES, or of palette_from_colors()
    measure:  function (text, font) -> its width at a font size of 1
    """
    page = Page(width, height, words, pictures, palette, lettering, measure)
    _DRAW[find(LAYOUTS, layout)[0]](page)
    return page.items
