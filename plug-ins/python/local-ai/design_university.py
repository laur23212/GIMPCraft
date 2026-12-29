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


"""Templates for universities and schools: talks, workshops and conferences, with the names of the people.

exports: DRAW, NAMED, MOST_PEOPLE, MOST_PARTS
used_by: design_layouts.py, design_occasions.py
rules:   people have a picture, a name and a role, and all of them get letters of the same size.
         No GIMP import, see design_page.py.
agent:   claude-opus-5-6 | anthropic | 2026-12-29 | created
"""

from math import cos, pi, sin, sqrt

from design_page import BOLD, TEXT, Text, mix, _light

NAMED = ('lineup', 'keynote', 'schedule')       # they say who somebody is, so the AI does not choose them
MOST_PEOPLE, MOST_PARTS = 8, 6


def _some(p, text, font, size, width, spacing, name, number):
    """A text that is there even if it is empty: then it has no height and is not seen"""
    text = text.strip()
    one = Text(p, text or '–', font, size, width, 1e9, spacing, 1.0, name)
    one.person, one.hidden = number, not text
    return one


def _tall(parts, gap):
    return sum(one.height + one.tail + gap for one in parts if not one.hidden)


def tell(parts, x, y, colors, align='center', gap=0.0):
    for one, color in zip(parts, colors):
        foot = one.draw(x, y, color, align) + gap
        y = y if one.hidden else foot
    return y


def people(p, count, width, size, room, gap=1.0):
    """[(name, role)] as Text, all as large as the longest one allows. room: how tall both can be"""
    known = (p.people + [('', '')] * count)[:count]
    shrink = 1.0
    while True:
        made = [(_some(p, name, BOLD, size * shrink * p.u, width, 1.2, 'Name', number),
                 _some(p, role, TEXT, size * 0.74 * shrink * p.u, width, 1.2, 'Role', number))
                for number, (name, role) in enumerate(known)]
        words = [one for pair in made for one in pair if not one.hidden]
        if shrink < 0.4 or (max([_tall(pair, gap * p.u) for pair in made], default=0) <= room and
                            all(one.width <= width and len(one.lines) < 3 for one in words)):
            break
        shrink *= 0.95
    for name, role in made:
        name.room = max(name.height + name.tail, room - _tall([role], gap * p.u))
        role.room = max(role.height + role.tail, room - _tall([name], gap * p.u))
    return made


def plan(p, x, y, w, h, day, ink, line, low=False):
    """What happens on each day or in each place, in as many columns as let the words be largest.
    Returns (where it begins, how large the words are)."""
    if not p.plan:
        return (y + h if low else y), 9
    parts = p.plan[:MOST_PARTS]
    gap, above, best = 4 * p.u, 2 * p.u, None
    for columns in range(1, min(len(parts), 4 if p.wide else 3) + 1):
        each = (w - gap * (columns - 1)) / columns
        if each < 24 * p.u and columns > 1:
            break
        size, first, chosen = 3.4, None, None
        while True:
            made = [(_some(p, name, BOLD, size * 1.12 * p.u, each, 1.2, 'Day', number),
                     _some(p, place, TEXT, size * 0.9 * p.u, each, 1.2, 'Place', number),
                     _some(p, lines, TEXT, size * p.u, each, 1.4, 'Programme', number))
                    for number, (name, place, lines) in enumerate(parts)]
            rows = [made[start:start + columns] for start in range(0, len(made), columns)]
            tall = [max(_tall(part, 0.9 * p.u) for part in row) + above for row in rows]
            whole = sum(tall) + 2.4 * p.u * (len(rows) - 1)
            fits = whole <= h and all(one.width <= each for part in made for one in part if not one.hidden)
            # Whole lines are easier to read than larger letters, but not at every price
            broken = _broken(made, parts)
            now = size * (1 if fits else 0.4) * 0.93 ** broken, size, each, rows, tall, whole
            if not first or now[0] > chosen[0]:     # none is taken instead of one that fits
                chosen = now
            first = first or (now if fits else None)
            if fits and not broken or size < 1.0 or first and size < 0.62 * first[1]:
                break
            size *= 0.95
        # Two columns of small words are not better than one of large ones, but as good ones use the page better
        good, size, each, rows, tall, whole = chosen
        good *= 0.92 if len(parts) % columns else 1
        if best is None or good * 1.12 > best[0]:
            best = (good, each, rows, tall, whole)
    good, each, rows, tall, whole = best
    begin = y + h - whole if low else y
    top = begin
    # More lines can be written where nothing is below
    tall[-1] += max(0, y + h - begin - whole)
    for row, height in zip(rows, tall):
        for number, part in enumerate(row):
            left = x + number * (each + gap)
            p.rect(left, top, each, 0.35 * p.u, line, 'Line')
            for one in part:
                others = _tall([other for other in part if other is not one], 0.9 * p.u)
                one.room = max(one.height + one.tail, height - above - others)
            tell(part, left, top + above, [day, ink, ink], 'left', 0.9 * p.u)
        top += height + 2.4 * p.u
    return begin, good


def _broken(made, parts):
    """How many lines of the programme, and names of days, had to be broken"""
    return sum(max(0, len(one.lines) - max(1, len(text.strip().splitlines())))
               for part, words in zip(made, parts) for one, text in zip(part, words) if one.name != 'Place')


def _rows(count, most):
    """How many people stand in each row"""
    lines = -(-count // most)
    return [count // lines + (1 if line < count % lines else 0) for line in range(lines)]


def _band(p, top_most):
    """When, where and the details at the foot, on a band of color. Returns where the band begins"""
    foot, inner, before = p.h - p.margin - 1.2 * p.u, p.w - 2 * p.margin, len(p.items)
    if not any(p.words[field] for field in ('when', 'where', 'details')):
        if p.code:
            p.space(p.margin, foot - 15 * p.u, 15 * p.u)
            foot -= 13 * p.u
        p.sign(mix(p.ink, p.page, 0.25))
        return foot - (p.margin if p.credit else 0)
    if p.code:
        inner -= 18 * p.u
    start = p.beside([['when', 'where'], ['details']], p.margin, inner, top_most + 4 * p.u, foot, [p.on_block] * 4, low=True)
    top = start - 4 * p.u
    if p.code:
        size = 15 * p.u
        # As much above it as beside it, the words stay at the foot
        top = min(top, p.h - size - 2 * 2.6 * p.u)
        p.space(p.w - p.margin - size + p.u, top + (p.h - top - size) / 2, size)
    p.behind(before, 0, top, p.w, p.h - top, p.block)
    p.sign(p.on_block_soft)
    return top


def _portraits(p, x, y, w, h, count, rows, ink, ring, first=0):
    """Round portraits with a name and a role under each, in the middle of x, y, w, h.
    first: the number of the first picture. Returns how large the names are, in parts of 2 for good ones"""
    most, gap = max(rows), 3 * p.u
    tall = (h - 3 * p.u * (len(rows) - 1)) / len(rows)
    each = min((w - gap * (most - 1)) / most, 46 * p.u)
    named = any(text.strip() for person in p.people[:count] for text in person)
    space = 2 * p.u if named else 0
    room = min(tall * 0.36, 15 * p.u)
    words = people(p, count, each, 3.3 if each > 24 * p.u else 2.7, room)
    below = max([_tall(pair, p.u) for pair in words]) if named else 0
    size = max(4 * p.u, min(each * 0.94, tall - below - space))
    used = len(rows) * (size + space + below) + 3 * p.u * (len(rows) - 1)
    number, top = 0, y + max(0, (h - used) / 2)
    for row in rows:
        left = x + (w - row * each - gap * (row - 1)) / 2
        for place in range(row):
            middle = left + place * (each + gap) + each / 2
            edge = min(0.7 * p.u, size * 0.03)
            p.ellipse(middle - size / 2, top, size, size, ring)
            p.picture(middle - size / 2 + edge, top + edge, size - 2 * edge, size - 2 * edge, 'circle', first + number)
            p.items[-1]['person'] = number
            tell(words[number], middle, top + size + space, [ink, ink], gap=p.u)
            number += 1
        top += size + space + below + 3 * p.u
    return min([one.size for pair in words for one in pair if not one.hidden and one.name == 'Name'], default=3 * p.u) / p.u * (
        min(1, size / (12 * p.u)))


def _best_rows(p, count, w, h):
    """The rows in which the portraits are largest, and wide enough for the names"""
    def size(rows):
        return min(w / max(rows) * 0.94, h / len(rows) * 0.66) + 0.6 * min(w / max(rows), 24 * p.u)
    return max((_rows(count, most) for most in range(1, count + 1)), key=lambda rows: (round(size(rows)), -len(rows)))


def _share(p, x, w, top, foot, count, first, people_first):
    """The people and the programme below each other, so that the words of both can be read well"""
    gap = 3 * p.u

    def draw(part):
        tall = (foot - top - gap) * part
        if people_first:
            begin, good = plan(p, x, top + tall + gap, w, foot - top - tall - gap, p.accent, p.ink, p.accent, low=True)
            head, end = top, begin - gap
        else:
            begin, good = plan(p, x, top, w, foot - top - tall - gap, p.accent, p.ink, p.accent)
            head, end = foot - tall, foot
        return min(2.3, good), min(2.3, _portraits(p, x, head, w, end - head, count, _best_rows(p, count, w, end - head),
                                                   p.ink, p.accent, first))
    if not count:
        plan(p, x, top, w, foot - top, p.accent, p.ink, p.accent)
    elif not p.plan:
        _portraits(p, x, top, w, foot - top, count, _best_rows(p, count, w, foot - top), p.ink, p.accent, first)
    else:
        before, best = len(p.items), None
        for step in range(5, 15):
            sizes = draw(step / 20)
            del p.items[before:]
            if best is None or (min(sizes), sum(sizes)) >= best[0]:     # as good, but with larger portraits
                best = (min(sizes), sum(sizes)), step / 20
        draw(best[1])


def _lineup(p):
    count = max(1, min(MOST_PEOPLE, p.pictures))
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    if p.wide:
        side = p.w * (0.34 if p.plan else 0.4)
        p.rect(0, 0, side, p.h, p.block, 'Block')
        p.column(p.margin, side - 2 * p.margin, p.margin, p.h - p.margin - 1.5 * p.u, 20, (3.2, 3.4, 2.8), [p.on_block] * 3)
        p.sign(p.on_block_soft, width=side - 2 * p.margin)
        x, w, top, foot = side + p.margin, p.w - side - 2 * p.margin, p.margin, p.h - p.margin
    else:
        x, w = p.margin, p.w - 2 * p.margin
        full = len(p.plan) > 3 or (p.plan and count > 4)
        top = p.flow(['kicker', 'title', 'subtitle'], x, w, p.margin * 1.2, p.h * (0.23 if full else 0.29 if p.plan else 0.34),
                     [p.accent, p.ink, p.ink], largest=20)[1] + 4 * p.u
        foot = _band(p, p.h * (0.78 if p.plan else 0.72)) - 3 * p.u
    _share(p, x, w, top, foot, count, 0, True)


def _schedule(p):
    """A picture, what happens each day or in each place, and the people if there are more pictures"""
    count = max(0, min(MOST_PEOPLE, p.pictures - 1))
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    if p.wide:
        side = p.w * 0.36
        p.rect(0, 0, side, p.h, p.block, 'Block')
        p.picture(0, 0, side, p.h * 0.36)
        p.column(p.margin, side - 1.6 * p.margin, p.h * 0.36 + 0.7 * p.margin, p.h - p.margin - p.u, 16, (3.0, 3.0, 2.5),
                 [p.on_block] * 3)
        p.sign(p.on_block_soft, width=side - 1.6 * p.margin)
        x, w, top, foot = side + p.margin, p.w - side - 2 * p.margin, p.margin, p.h - p.margin
    else:
        x, w = p.margin, p.w - 2 * p.margin
        full = len(p.plan) > 3
        tall = p.h * ((0.2 if count else 0.28) - (0.06 if full else 0))
        p.picture(0, 0, p.w, tall)
        p.rect(0, tall, p.w, 1.2 * p.u, p.accent, 'Line')
        top = p.flow(['kicker', 'title', 'subtitle'], x, w, tall + 5 * p.u, tall + p.h * (0.19 if full else 0.24),
                     [p.accent, p.ink, p.ink], largest=17)[1] + 4 * p.u
        foot = _band(p, p.h * 0.8) - 3 * p.u
    _share(p, x, w, top, foot, count, 1, False)


def _keynote(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    if p.wide:
        left = p.w * 0.6
        strip, tall = p.w - left, p.h * 0.76
        p.picture(left, 0, strip, tall)
        p.items[-1]['person'] = 0
        p.rect(left, tall, strip, p.h - tall, p.block, 'Block')
        room = p.h - tall - 5 * p.u
        pair = people(p, 1, strip - 2 * p.margin, 4, room)[0]
        tell(pair, left + p.margin, tall + 3.5 * p.u, [p.on_block] * 2, 'left', p.u)
        p.column(p.margin, left - 2 * p.margin, p.margin, p.h - p.margin - 1.5 * p.u, 24, (3.4, 3.6, 2.9), [p.accent, p.ink, p.ink])
        p.sign(mix(p.ink, p.page, 0.25), width=left - 2 * p.margin)
        return
    side, tall = p.w * 0.37, p.h * 0.47
    p.rect(0, 0, side, tall, p.block, 'Block')
    p.picture(side, 0, p.w - side, tall)
    p.items[-1]['person'] = 0
    width = side - 1.4 * p.margin
    p.flow(['kicker'], p.margin * 0.8, width, p.margin * 1.2, tall * 0.4, [p.on_block])
    pair = people(p, 1, width, 4.6, tall * 0.42)[0]
    tell(pair, p.margin * 0.8, tall - 3 * p.u - _tall(pair, p.u), [p.on_block] * 2, 'left', p.u)
    inner, foot = p.w - 2 * p.margin, p.h - p.margin - 1.5 * p.u
    start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * 0.76, foot, [p.ink, p.accent, p.ink, p.ink],
                     low=True, line=p.accent)
    p.flow(['title', 'subtitle'], p.margin, inner, tall + 5.5 * p.u, start - 4 * p.u, [p.ink, p.ink], largest=26, share=0.75)
    p.sign(mix(p.ink, p.page, 0.25))


def _hexagon(x, y, radius):
    return [(x + radius * sin(pi * i / 3), y - radius * cos(pi * i / 3)) for i in range(6)]


def _hexagons(p):
    """One picture seen through the cells of a honeycomb, some of them are only color"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    if p.wide:
        left, top, w, h, down = p.w * 0.56, 0, p.w * 0.44, p.h, 4
    else:
        left, top, w, h, down = 0, 0, p.w, p.h * 0.45, 3
    radius = h / (1.5 * down - 0.5)
    step = sqrt(3) * radius
    cells = []
    for row in range(down):
        x = left + (step / 2 if row % 2 else 0) + (step / 2 if p.wide else 0)
        while x < left + w + step / 2:
            cells.append((row, x, top + row * 1.5 * radius + radius * 0.5))
            x += step
    plain = {1, len(cells) - 1} if len(cells) > 6 else {len(cells) - 1}
    shown = [line for number, line in enumerate(cells) if number not in plain]
    small = radius * 0.955

    def inside(line):
        return [(min(p.w, max(left, x)), min(h, max(0, y))) for x, y in line]
    p.cut([inside(_hexagon(x, y, small)) for _row, x, y in shown])
    for number, place in enumerate(sorted(plain)):
        _row, x, y = cells[place]
        p.shape([inside(_hexagon(x, y, small))], (p.accent, p.block)[number % 2])
    inner = (left if p.wide else p.w) - 2 * p.margin
    foot = p.h - p.margin - 1.5 * p.u
    start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * (0.6 if p.wide else 0.8), foot,
                     [p.ink, p.accent, p.ink, p.ink], low=True)
    p.flow(['kicker', 'title', 'subtitle'], p.margin, inner, p.margin if p.wide else h + 6 * p.u, start - 4 * p.u,
           [p.accent, p.ink, p.ink], share=0.7)
    p.sign(mix(p.ink, p.page, 0.25), width=inner)


def _strip(p):
    """Portraits next to each other from edge to edge. In one color they belong together, wherever they come from"""
    count = max(1, min(8, p.pictures))
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    rows = [count] if count < 6 else [(count + 1) // 2, count // 2]
    left, w, h = (p.w * 0.5, p.w * 0.5, p.h) if p.wide else (0, p.w, p.h * 0.46)
    if p.wide and count > 3:
        rows = [(count + 1) // 2, count // 2]
    gap, number = 0.6 * p.u, 0
    tall = (h - gap * (len(rows) - 1)) / len(rows)
    dark, light = sorted((p.ink, p.page), key=_light)
    for line, row in enumerate(rows):
        wide = (w - gap * (row - 1)) / row
        for place in range(row):
            p.picture(left + place * (wide + gap), line * (tall + gap), wide, tall, number=number)
            p.items.append({'type': 'tint', 'name': 'One color', 'x': left + place * (wide + gap), 'y': line * (tall + gap),
                            'width': wide, 'height': tall, 'dark': mix(dark, '#000000', 0.25), 'light': mix(light, '#ffffff', 0.35)})
            number += 1
    inner = (left if p.wide else p.w) - 2 * p.margin
    foot = p.h - p.margin - 1.5 * p.u
    if not p.wide:
        p.rect(0, h, p.w, 1.6 * p.u, p.accent, 'Line')
    start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * (0.6 if p.wide else 0.8), foot,
                     [p.ink, p.accent, p.ink, p.ink], low=True)
    p.flow(['kicker', 'title', 'subtitle'], p.margin, inner, p.margin if p.wide else h + 7 * p.u, start - 4 * p.u,
           [p.accent, p.ink, p.ink], share=0.7)
    p.sign(mix(p.ink, p.page, 0.25), width=inner)


DRAW = {'lineup': _lineup, 'schedule': _schedule, 'keynote': _keynote, 'hexagons': _hexagons, 'strip': _strip}
