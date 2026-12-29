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

exports: LAYOUTS, arrange, and what is in design_page.py
used_by: create_ai.py, design_ai.py, design_builder.py, design_jobs.py, test-design-layouts.py
rules:   an AI never says where something goes, it only fills in a layout.
         A layout must work for every format, without a picture and with only a title.
         The ones for an occasion, like a concert, are in design_occasions.py.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import design_occasions as occasions
from design_page import (ACCENTS, BOLD, FIELDS, FORMATS, LAYER_NAMES, LETTERINGS, PALETTES, Page, contrast, find, mix,  # noqa: F401
                         palette_from_colors, stack_height, _light, _readable)

import design_university

def N_(message): return message


# (id, name, for the AI: when it is right, most pictures it shows)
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
) + occasions.TEMPLATES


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


def holds(layout):
    """(fewest pictures, most pictures, the number of the picture of the first person or None, most days or places)"""
    layout, most = (lambda entry: (entry[0], entry[3]))(find(LAYOUTS, layout))
    return (min(1, most), most, {'lineup': 0, 'schedule': 1, 'keynote': 0}.get(layout),
            design_university.MOST_PARTS if layout in ('lineup', 'schedule') else 0)


_DRAW = {'full': _full, 'gallery': _gallery, 'block': _block, 'headline': _headline, 'arch': _arch,
         'side': _side, 'tint': _tint, 'programme': _programme, 'collage': _collage, 'card': _card, **occasions.DRAW}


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
