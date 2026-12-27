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

"""Templates of "Create with AI" for one occasion: book launches, conferences and concerts.

exports: TEMPLATES, DRAW, OCCASIONS, STYLES, recognize, templates, photo, first_line
used_by: design_layouts.py, design_ai.py, create_ai.py, design_jobs.py
rules:   each has a composition of its own, not only other colors. The same rules as in design_layouts.py.
         What the occasion is, is found with the words here. No model is needed for it.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import re

from design_page import BOLD, TEXT, contrast, mix, _light, _readable

def N_(message): return message


# (id, name, for the AI: when it is right, most pictures it shows)
TEMPLATES = (
    ('cover',     N_("Book cover"),  "book launch: the cover of the book stands in the middle", 1),
    ('label',     N_("Label"),       "book launch: a paper label on a picture that fills the page", 1),
    ('margin',    N_("Page margin"), "book launch: a calm page with a narrow picture at its edge", 1),
    ('spines',    N_("Book spines"), "book launch: the words are on a stack of books. For children and fairs too", 1),
    ('circle',    N_("Circle"),      "conference: a picture in a large circle, strong title, three columns", 1),
    ('bands',     N_("Bands"),       "conference: a picture cut in bands. Technology, science, architecture", 1),
    ('speakers',  N_("Speakers"),    "conference: up to four portraits in a row. Panels and debates", 4),
    ('agenda',    N_("Agenda"),      "conference: the details as a list with lines, the date very large", 1),
    ('sound',     N_("Sound bars"),  "concert: a picture seen through sound bars. Electronic, pop, festivals", 1),
    ('record',    N_("Record"),      "concert: a vinyl record with the picture on its label. Jazz, rock, soul, DJ", 1),
    ('ticket',    N_("Ticket"),      "concert: looks like a large ticket. Club nights, stand-up, cinema, theatre", 1),
    ('recital',   N_("Recital"),     "concert: a round picture in a fine frame, centered. Classical, choir, church", 1),
)

# (id, name, its templates, words and kind of a photo that was looked up and is there, {language: (how people say it, first line)})
OCCASIONS = (
    ('book', N_("Book launch"), ('cover', 'label', 'margin', 'spines'), ('old books', 'photo'),
     {'ro': (r'lans\w* (de |a )?(c[aă]r[tț]|volum|roman)|carte\b|c[aă]r[tț]i|volumul|romanul|scriito', 'Lansare de carte'),
      'en': (r'book|novel|author', 'Book launch')}),
    ('conference', N_("Conference"), ('circle', 'bands', 'speakers', 'agenda'), ('architecture photograph', 'art'),
     {'ro': (r'conferin[tț]|simpozion|congres|colocviu|seminar|prelegere|dezbatere', 'Conferință'),
      'en': (r'conference|symposium|summit|seminar|lecture|panel', 'Conference')}),
    ('concert', N_("Concert"), ('sound', 'record', 'ticket', 'recital'), ('concert stage', 'photo'),
     {'ro': (r'concert(ul|e|elor)?\b|recital|c[aâ]nt[aă]|muzic|trup[aă]|cor(ul)?\b', 'Concert'),
      'en': (r'concert|gig|live music|recital|band\b|choir|orchestra', 'Concert')}),
)

# The colors and the lettering that suit a template, as on its card
STYLES = {'cover': ('tulip', 'book'), 'label': ('peach', 'book'), 'margin': ('sea', 'book'),
          'spines': ('sun', 'modern'), 'circle': ('tomato', 'modern'), 'bands': ('night', 'modern'),
          'speakers': ('lilac', 'modern'), 'agenda': ('paper', 'modern'), 'sound': ('gold', 'poster'),
          'record': ('sun', 'poster'), 'ticket': ('tomato', 'poster'), 'recital': ('night', 'book')}


def _language(entry, brief):
    """The language in which brief names this occasion, and where it does"""
    found = [(match.start(), language) for language, (words, _line) in entry[4].items()
             for match in [re.search(r'\b(%s)' % words, brief, re.I)] if match]
    return min(found, default=None)


def recognize(brief):
    """The id of the occasion that is named first, or None"""
    found = [(_language(entry, brief), entry[0]) for entry in OCCASIONS if _language(entry, brief)]
    return min(found)[1] if found else None


def templates(occasion, own=0, avoid=()):
    """The ids of the templates for an occasion, or [] when it has none.  own: how many pictures the person gave"""
    entry = next((entry for entry in OCCASIONS if entry[0] == occasion), None)
    if not entry:
        return []
    names = list(entry[2])
    if own > 2:                             # all of them should be seen
        names = [name for name in names for template in TEMPLATES if template[0] == name and template[3] > 2]
    elif not own and 'speakers' in names:
        names.remove('speakers')            # a found portrait would be of somebody who does not speak there
    return [name for name in names if name not in avoid] or names


def photo(occasion):
    """(search words, kind) that find good pictures for it, or None"""
    return next((entry[3] for entry in OCCASIONS if entry[0] == occasion), None)


def first_line(occasion, brief):
    """What usually stands above the title, or '' if brief does not say it"""
    entry = next((entry for entry in OCCASIONS if entry[0] == occasion), None)
    found = entry and _language(entry, brief)
    return entry[4][found[1]][1] if found else ''


# ---- Book launches ----------------------------------------------------------

def _cover(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    foot = p.h - p.margin
    shadow = mix(p.block, '#000000', 0.35)
    if p.wide:
        split = p.w * 0.25
        p.rect(0, 0, split, p.h, p.block, 'Block')
        tall = p.h * 0.74
        width = min(tall * 0.68, p.w * 0.36)
        x, y = split - width * 0.42, (p.h - tall) / 2
        p.rect(x + 1.6 * p.u, y + 1.6 * p.u, width, tall, shadow, 'Shade')
        p.picture(x, y, width, tall)
        left = x + width + 1.3 * p.margin
        inner = p.w - left - p.margin
        end = p.flow(['kicker', 'title', 'subtitle'], left, inner, y, p.h * 0.6, [p.accent, p.ink, p.ink])[1]
        p.flow(['when', 'where', 'details', 'credit'], left, inner, end + 4 * p.u, foot,
               [p.accent, p.ink, p.ink, p.ink], low=True, gap=1.7)
        return
    inner, center = p.w - 2 * p.margin, p.w / 2
    end = p.flow(['kicker', 'title', 'subtitle'], center, inner, p.margin * 1.1, p.h * 0.32,
                 [p.accent, p.ink, p.ink], 'center')[1]
    top = end + 4.5 * p.u
    start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * 0.74, foot - 3 * p.u,
                     [p.on_block] * 4, low=True)
    tall = start - 5 * p.u - top
    width = min(tall * 0.68, inner)
    p.items.insert(1, {'type': 'rect', 'name': 'Block', 'x': 0, 'y': top + tall * 0.45, 'width': p.w,
                       'height': p.h - top - tall * 0.45, 'color': p.block})
    p.rect(center - width / 2 + 1.6 * p.u, top + 1.6 * p.u, width, tall, shadow, 'Shade')
    p.picture(center - width / 2, top, width, tall)
    p.sign(p.on_block_soft)


def _label(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    p.picture(0, 0, p.w, p.h)
    width = p.w * (0.52 if p.wide else 0.76)
    pad, line = 6 * p.u, 0.35 * p.u
    x = p.margin * 1.4 if p.wide else (p.w - width) / 2
    fields = ['kicker', 'title', 'subtitle', 'when', 'where', 'details', 'credit']
    before = len(p.items)
    begin, end = p.flow(fields, x + width / 2, width - 2 * pad, 0, p.h * (0.74 if p.wide else 0.64),
                        [p.accent, p.ink, p.ink, p.accent, p.ink, p.ink, p.ink], 'center', 3.2, share=0.36)
    words = p.items[before:]
    del p.items[before:]
    tall = end - begin + 2 * pad
    y = (p.h - tall) / 2 if p.wide else max(p.margin, (p.h - tall) * 0.38)
    p.rect(x, y, width, tall, p.page, 'Block')
    edge = 2 * p.u
    for box in ((edge, edge, width - 2 * edge, line), (edge, tall - edge - line, width - 2 * edge, line),
                (edge, edge, line, tall - 2 * edge), (width - edge - line, edge, line, tall - 2 * edge)):
        p.rect(x + box[0], y + box[1], box[2], box[3], p.accent, 'Line')
    for item in words:
        item['y'] += y + pad
    p.items += words


def _margin(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    strip = p.w * (0.3 if p.wide else 0.31)
    p.picture(0, 0, strip, p.h)
    p.rect(strip, 0, 1.6 * p.u, p.h, p.accent, 'Line')
    x = strip + 1.6 * p.u + p.margin
    inner, foot = p.w - x - p.margin, p.h - p.margin
    start = p.flow(['when', 'where', 'details', 'credit'], x, inner, p.h * 0.56, foot,
                   [p.accent, p.ink, p.ink, p.ink], low=True, gap=1.9)[0]
    p.flow(['kicker', 'title', 'subtitle'], x, inner, p.margin, start - 5 * p.u, [p.accent, p.ink, p.ink],
           gap=3.4, largest=19, share=0.66)


def _spines(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    foot = p.h - (5.5 if p.credit else 3.5) * p.u
    left, width = (p.w * 0.46, p.w * 0.54 - p.margin) if p.wide else (p.margin, p.w - 2 * p.margin)
    room = p.h * (0.84 if p.wide else 0.6)
    pale = mix(p.page, p.ink, 0.14)
    looks = [(p.block, p.on_block), (p.accent, _readable(p.page, p.accent, 4.5)), (pale, p.ink)]
    # How far each book sticks out on the left and on the right
    places = {'kicker': (9, 20), 'title': (0, 3), 'subtitle': (5, 0), 'when': (2, 9), 'where': (7, 4), 'details': (0, 1)}
    fields = [field for field in places if p.words[field].strip()]
    pad, side = 2.6 * p.u, 4.5 * p.u

    def build(k):
        parts = []
        for field in fields:
            inner = width - sum(places[field]) * p.u - 2 * side
            parts.append(p.title(inner, room * 0.34 * k, 26) if field == 'title' else p.small(
                field, inner, {'subtitle': 3.3, 'when': 3.6}.get(field, 2.9) * k, font=BOLD if field in ('kicker', 'when') else TEXT))
        return parts

    parts = p.fitted(build, room - 2 * pad * len(fields), 0)
    shown = [(field, part) for field, part in zip(fields, parts) if part]
    top = y = foot - sum(part.height + part.tail * 0.8 + 2 * pad for _field, part in shown)
    for number, (field, part) in enumerate(shown):
        block, words = looks[number % 3]
        x, tall = left + places[field][0] * p.u, part.height + part.tail * 0.8 + 2 * pad
        wide = width - sum(places[field]) * p.u
        p.rect(x, y, wide, tall, block, 'Block')
        p.rect(x + 1.6 * p.u, y, 0.5 * p.u, tall, words, 'Line')
        part.draw(x + side, y + pad + part.tail * 0.12, words)
        y += tall
    if p.wide:
        p.picture(p.margin, p.margin, p.w * 0.46 - 2 * p.margin, foot - p.margin)
    else:
        p.picture(left + 13 * p.u, p.margin, width - 26 * p.u, top - p.margin)
    p.sign(mix(p.ink, p.page, 0.2))


# ---- Conferences ------------------------------------------------------------

def _circle(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    foot = p.h - p.margin - 1.5 * p.u
    if p.wide:
        size = p.h * 1.08
        x, y = p.w * 0.87 - size / 2, -0.12 * p.h
        inner = x - 2 * p.margin
        p.picture(x, y, size, size, 'circle')
        p.ellipse(x - 2 * p.u, p.h - 24 * p.u, 17 * p.u, 17 * p.u, p.block)
        start = p.beside([['when', 'where'], ['details']], p.margin, inner - 2 * p.u, p.h * 0.62, foot,
                         [p.ink, p.accent, p.ink, p.ink], low=True, size=0.86, line=p.ink)
        p.flow(['kicker', 'title', 'subtitle'], p.margin, inner, p.margin, start - 4 * p.u, [p.accent, p.ink, p.ink])
    else:
        size = min(p.w * 0.88, p.h * 0.56)
        x, y = p.w - size * 0.86, -0.1 * size
        p.picture(x, y, size, size, 'circle')
        p.ellipse(x - 4 * p.u, y + size - 25 * p.u, 19 * p.u, 19 * p.u, p.block)
        inner = p.w - 2 * p.margin
        start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * 0.78, foot,
                         [p.ink, p.accent, p.ink, p.ink], low=True, line=p.ink)
        p.flow(['kicker', 'title', 'subtitle'], p.margin, inner, y + size + 4 * p.u, start - 4 * p.u,
               [p.accent, p.ink, p.ink])
    p.sign(mix(p.ink, p.page, 0.25), width=inner)


def _bands(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    foot = p.h - p.margin - 1.5 * p.u
    x, wide, tall = (p.w * 0.54, p.w * 0.46, p.h) if p.wide else (0, p.w, p.h * 0.46)
    # Thick at the top, thin at the bottom, as if the picture turned away
    bands = (25, 18, 13, 9, 6, 4, 2.4)
    gaps = (1.6, 2.2, 2.8, 3.4, 4.0, 4.6, 0)
    unit, y, boxes = tall / (sum(bands) + sum(gaps)), 0, []
    for band, gap in zip(bands, gaps):
        boxes.append((x, y, wide, band * unit))
        y += (band + gap) * unit
    p.windows(boxes)
    inner = (p.w * 0.54 if p.wide else p.w) - 2 * p.margin
    start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * (0.58 if p.wide else 0.76), foot,
                     [p.ink, p.accent, p.ink, p.ink], low=True)
    p.flow(['kicker', 'title', 'subtitle'], p.margin, inner, p.margin if p.wide else tall + 5 * p.u,
           start - 4 * p.u, [p.accent, p.ink, p.ink])
    p.sign(mix(p.ink, p.page, 0.25), width=inner)


def _speakers(p):
    count = max(1, min(4, p.pictures))
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    inner, foot = p.w - 2 * p.margin, p.h - p.margin - 1.5 * p.u
    end = p.flow(['kicker', 'title', 'subtitle'], p.margin, inner, p.margin, p.h * 0.42, [p.accent, p.ink, p.ink])[1]
    start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * 0.7, foot,
                     [p.ink, p.accent, p.ink, p.ink], low=True, size=0.9 if p.wide else 1.1)
    top, gap = end + 4 * p.u, 3 * p.u
    tall = start - 5 * p.u - top
    width = (inner - gap * (count - 1)) / count
    # A band of color behind them holds different portraits together
    p.rect(0, top + tall * 0.45, p.w, tall * 0.55, p.block, 'Block')
    for number in range(count):
        portrait = min(width, tall * 1.1)
        p.picture(p.margin + number * (width + gap) + (width - portrait) / 2, top, portrait, tall, 'arch', number)
    p.sign(mix(p.ink, p.page, 0.25))


def _agenda(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    side = p.w * (0.3 if p.wide else 0.35)
    foot = p.h - p.margin - 1.5 * p.u
    tall = min(p.h * 0.42, side * 1.25)
    p.rect(0, 0, side, p.h, p.block, 'Block')
    p.picture(0, 0, side, tall)
    narrow = side - p.margin - 3 * p.u
    p.flow(['when', 'where'], p.margin, narrow, tall + 5 * p.u, foot - 2 * p.u, [p.on_block] * 2, gap=3.4,
           size=1.1 if p.wide else 1.35)
    p.sign(p.on_block_soft, width=narrow)
    x = side + p.margin
    inner = p.w - x - p.margin
    lines = [line for line in p.words['details'].split('\n') if line.strip()]
    end = p.flow(['kicker', 'title', 'subtitle'], x, inner, p.margin, p.h * (0.56 if lines else 0.8),
                 [p.accent, p.ink, p.ink], gap=3)[1]
    if not lines:
        return
    top, words, pad = end + 5 * p.u, dict(p.words), 2.1 * p.u

    def build(k):
        rows = []
        for line in lines:
            p.words['details'] = line
            rows.append(p.small('details', inner, 3.4 * k))
        return rows

    rows = p.fitted(build, foot - top - 2 * pad * len(lines), 0)
    p.words = words
    y = foot - sum(row.height + row.tail + 2 * pad for row in rows if row)
    for row in rows:
        if row:
            p.rect(x, y, inner, 0.35 * p.u, p.accent if row is rows[0] else p.ink, 'Line')
            y = row.draw(x, y + pad + 0.4 * row.tail, p.ink) + 2 * pad - pad - 0.4 * row.tail


# ---- Concerts ---------------------------------------------------------------

def _sound(p):
    dark, light = sorted((p.page, p.ink), key=_light)
    accent = _readable(p.accent, dark, 4.5)
    p.rect(0, 0, p.w, p.h, dark, 'Background')
    foot = p.h - p.margin - 1.5 * p.u
    if p.wide:
        left, wide, top, tall, count = p.w * 0.5, p.w * 0.5 - p.margin, p.margin, p.h - 2 * p.margin, 9
    else:
        left, wide, top, tall, count = p.margin, p.w - 2 * p.margin, p.margin, p.h * 0.42, 11
    loud = (0.34, 0.62, 0.46, 0.86, 0.70, 1.0, 0.64, 0.92, 0.52, 0.76, 0.40)[:count]
    gap = 1.7 * p.u
    bar = (wide - gap * (count - 1)) / count
    p.windows([(left + i * (bar + gap), top + tall * (1 - part) / 2, bar, tall * part) for i, part in enumerate(loud)])
    inner = (left if p.wide else p.w) - 2 * p.margin
    start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * (0.6 if p.wide else 0.8), foot,
                     [light, accent, light, light], low=True)
    p.flow(['kicker', 'title', 'subtitle'], p.margin, inner, top if p.wide else top + tall + 5 * p.u, start - 3 * p.u,
           [accent, light, light], largest=62, share=0.7)
    p.sign(mix(light, dark, 0.3), width=inner)


def _record(p):
    vinyl = min((p.ink, p.page, p.block), key=_light)
    p.rect(0, 0, p.w, p.h, p.page if contrast(vinyl, p.page) > 1.5 else p.accent, 'Background')
    ink = p.ink if contrast(vinyl, p.page) > 1.5 else _readable(vinyl, p.accent, 4.5)
    accent = p.accent if contrast(vinyl, p.page) > 1.5 else ink
    if p.wide:
        size = min(p.h * 1.12, p.w * 0.6)
        cx, cy = max(p.w * 0.17, size * 0.24), p.h * 0.5
        x = cx + size / 2 + p.margin * 0.8
        inner, top, foot = p.w - x - p.margin, p.margin, p.h - p.margin
    else:
        size = min(p.w * 1.14, p.h * 0.78)
        cx, cy = p.w / 2, p.h - 0.27 * size
        x, inner, top, foot = p.margin, p.w - 2 * p.margin, p.margin, cy - size / 2 - 3 * p.u
    p.ellipse(cx - size / 2, cy - size / 2, size, size, vinyl, 'Record')
    for part in (0.93, 0.86, 0.79, 0.72, 0.65, 0.58):
        for ring, color in ((part, mix(vinyl, '#ffffff', 0.17)), (part - 0.006, vinyl)):
            p.ellipse(cx - size * ring / 2, cy - size * ring / 2, size * ring, size * ring, color, 'Record')
    p.ellipse(cx - size * 0.235, cy - size * 0.235, size * 0.47, size * 0.47, _readable(p.accent, vinyl, 3), 'Record')
    p.picture(cx - size * 0.215, cy - size * 0.215, size * 0.43, size * 0.43, 'circle')
    p.ellipse(cx - 1.4 * p.u, cy - 1.4 * p.u, 2.8 * p.u, 2.8 * p.u, vinyl, 'Record')
    if p.wide:
        start = p.flow(['when', 'where', 'details', 'credit'], x, inner, p.h * 0.56, foot,
                       [accent, ink, ink, ink], low=True, gap=1.9)[0]
    else:
        start = p.beside([['when', 'where'], ['details']], x, inner, top + (foot - top) * 0.7, foot,
                         [ink, accent, ink, ink], low=True, size=0.9)
    p.flow(['kicker', 'title', 'subtitle'], x, inner, top, start - 3 * p.u, [accent, ink, ink], largest=62, share=0.7)
    if not p.wide:
        p.sign(_readable(p.page, vinyl, 7), p.w / 2, 'center')


def _ticket(p):
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    edge, pad, hole = 5 * p.u, 4.5 * p.u, 7.5 * p.u
    x, y, w, h = edge, edge, p.w - 2 * edge, p.h - 2 * edge
    p.rect(x, y, w, h, p.page, 'Ticket')
    colors = [p.accent, p.ink, p.ink]
    if p.wide:
        tear = x + w * 0.7
        for top in (y - hole / 2, y + h - hole / 2):
            p.ellipse(tear - hole / 2, top, hole, hole, p.block, 'Ticket')
        dash = y + hole * 0.75
        while dash < y + h - hole * 0.75:
            p.rect(tear - 0.25 * p.u, dash, 0.5 * p.u, 1.8 * p.u, p.ink, 'Line')
            dash += 3.6 * p.u
        photo = w * 0.27
        p.picture(x, y, photo, h)
        p.flow(['kicker', 'title', 'subtitle', 'details'], x + photo + pad, tear - x - photo - 2 * pad, y + pad,
               y + h - pad, colors + [p.ink], largest=44)
        p.flow(['when', 'where', 'credit'], tear + pad, x + w - tear - 1.6 * pad, y + pad * 2, y + h - pad * 1.4,
               [p.accent, p.ink, p.ink], low=True, gap=3, size=1.15)
        return
    inner = w - 2 * pad
    stub = p.beside([['when', 'where'], ['details']], x + pad, inner, y + h * 0.77, y + h - pad - 2 * p.u,
                    [p.ink, p.accent, p.ink, p.ink], low=True, size=1.05)
    tear = min(stub - 6 * p.u, y + h * 0.86)
    for left in (x - hole / 2, x + w - hole / 2):
        p.ellipse(left, tear - hole / 2, hole, hole, p.block, 'Ticket')
    dash = x + hole * 0.75
    while dash < x + w - hole * 0.75:
        p.rect(dash, tear - 0.25 * p.u, 1.8 * p.u, 0.5 * p.u, p.ink, 'Line')
        dash += 3.6 * p.u
    start = p.flow(['kicker', 'title', 'subtitle'], x + pad, inner, y + h * 0.38, tear - 5 * p.u, colors, low=True,
                   largest=60, share=0.7)[0]
    p.picture(x, y, w, start - 5 * p.u - y)
    if p.credit:
        p.flow(['credit'], x + pad, inner, y + h - pad, y + h - 1.4 * p.u, [p.ink], low=True)


def _recital(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    for edge, line in ((3 * p.u, 0.6 * p.u), (4.6 * p.u, 0.2 * p.u)):
        for box in ((edge, edge, p.w - 2 * edge, line), (edge, p.h - edge - line, p.w - 2 * edge, line),
                    (edge, edge, line, p.h - 2 * edge), (p.w - edge - line, edge, line, p.h - 2 * edge)):
            p.rect(*box, p.accent, 'Line')
    margin = 10 * p.u
    if p.wide:
        size = min(p.w * 0.36, p.h - 2 * margin)
        p.ellipse(margin - p.u, (p.h - size) / 2 - p.u, size + 2 * p.u, size + 2 * p.u, p.accent)
        p.picture(margin, (p.h - size) / 2, size, size, 'circle')
        x = margin + size + 6 * p.u
        inner = p.w - x - margin
        before = len(p.items)
        begin, end = p.flow(['kicker', 'title', 'subtitle', 'when', 'where', 'details', 'credit'], x + inner / 2, inner,
                            margin, p.h - margin, [p.accent, p.ink, p.ink, p.accent, p.ink, p.ink, p.ink], 'center',
                            2.8, largest=20, share=0.4)
        for item in p.items[before:]:
            item['y'] += (p.h - margin - end) / 2
        return
    center, inner = p.w / 2, p.w - 2 * margin
    end = p.flow(['kicker', 'title', 'subtitle'], center, inner, margin * 1.1, p.h * 0.36, [p.accent, p.ink, p.ink],
                 'center', 3, largest=22)[1]
    start = p.flow(['when', 'where', 'details', 'credit'], center, inner, p.h * 0.72, p.h - margin,
                   [p.accent, p.ink, p.ink, p.ink], 'center', 2, low=True)[0]
    size = min(inner * 0.86, start - end - 12 * p.u)
    middle = (start + end) / 2
    p.ellipse(center - size / 2 - p.u, middle - size / 2 - p.u, size + 2 * p.u, size + 2 * p.u, p.accent)
    p.picture(center - size / 2, middle - size / 2, size, size, 'circle')


DRAW = {'cover': _cover, 'label': _label, 'margin': _margin, 'spines': _spines, 'circle': _circle, 'bands': _bands,
        'speakers': _speakers, 'agenda': _agenda, 'sound': _sound, 'record': _record, 'ticket': _ticket,
        'recital': _recital}
