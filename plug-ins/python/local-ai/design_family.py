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

"""Templates of "Create with AI" for weddings, baptisms, birthdays, greeting cards and postcards.

exports: DRAW
used_by: design_occasions.py
rules:   the same rules as in design_layouts.py: every format, no picture, only a title.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import random

import design_shapes as ds
from design_page import mix, _light, _readable


# ---- Weddings, baptisms and birthdays ---------------------------------------

def _wreath(p):
    """Leaves around a round picture"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.55, 0.5)
    r = min(w * 0.33, (h - p.margin) * 0.34)
    cx, cy = x + w / 2, y + (h + (0 if p.wide else p.margin)) / 2
    leaves, others, count = [], [], 34
    for i in range(count):
        turn = i / count
        a, b = ds.oval(cx, cy, r * 1.13, steps=count)[i]
        size = r * (0.34, 0.27, 0.31)[i % 3]
        leaves.append(ds.leaf(a, b, size, size * 0.42, turn + 0.17))
        others.append(ds.leaf(a, b, size * 0.8, size * 0.34, turn + 0.33))
    p.shape([ds.ring(cx, cy, r * 1.14, r * 0.02)], mix(p.ink, p.page, 0.3), 'Leaves')
    p.shape(others, mix(p.accent, p.page, 0.35), 'Leaves')
    p.shape(leaves, p.ink, 'Leaves')
    p.picture(cx - r, cy - r, 2 * r, 2 * r, 'circle')
    p.tell(place, p.accent, p.ink, 'left' if p.wide else 'center', 26)


def _crowns(p):
    """The two crowns of an Orthodox wedding"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.57, 0.5)
    gold = _readable(p.accent, p.page, 3)
    size = 23 * p.u
    cx, top = x + w / 2, y + p.margin
    down = top + size * 0.78
    p.shape(ds.crown(cx - size * 0.56, down, size) + ds.crown(cx + size * 0.56, down, size), gold, 'Crowns')
    top, foot = down + 3.5 * p.u, h - (p.margin if p.wide else 0)
    wide = min(w - 2 * p.margin, (foot - top) * 0.86)
    p.shape([ds.arch(cx - wide / 2 - 1.6 * p.u, top, wide + 3.2 * p.u, foot - top)], gold, 'Shape')
    p.shape([ds.arch(cx - wide / 2 - 1.1 * p.u, top + 0.5 * p.u, wide + 2.2 * p.u, foot - top - 1 * p.u)], p.page,
            'Shape')
    p.cut([ds.arch(cx - wide / 2, top + 1.6 * p.u, wide, foot - top - 3.2 * p.u)])
    p.tell(place, p.accent, p.ink, 'left' if p.wide else 'center', 26)


def _confetti(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.56, 0.52)
    r = min(w * 0.36, (h - p.margin) * 0.44)
    cx, cy = x + w / 2, y + (h + (0 if p.wide else p.margin * 0.6)) / 2
    dice, papers = random.Random(8), [[], [], []]        # always the same, or the preview would not be the result
    for number in range(150):
        a, b = x + dice.random() * w, y + dice.random() * h
        if ((a - cx) ** 2 + (b - cy) ** 2) ** 0.5 < r * 1.1 or b > y + h - 2 * p.u:
            continue
        size, turn = p.u * (1 + dice.random()), dice.random()
        kind = number % 3
        shape = (ds.oval(a, b, size * 0.8, steps=24) if kind == 0 else ds.star(a, b, size, size * 0.707, 2, turn)
                 if kind == 1 else ds.leaf(a, b, size * 3, size * 0.9, turn))
        papers[number // 3 % 3].append(shape)
    for lines, color in zip(papers, (p.accent, p.block if p.block != p.accent else mix(p.accent, p.page, 0.45),
                                     mix(p.accent, p.page, 0.45))):
        if lines:
            p.shape(lines, color, 'Confetti')
    p.shape([ds.cookie(cx, cy, r * 1.04)], p.accent, 'Shape')
    p.cut([ds.cookie(cx, cy, r)])
    p.tell(place, p.accent, p.ink, 'left' if p.wide else 'center', 44)


def _balloons(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.58, 0.52)
    size, cx, foot = min(w * 0.23, h * 0.27), x + w / 2, y + h
    pale = mix(p.accent, p.page, 0.45)
    strings, tails = [], {}
    big = (cx, y + h * 0.43, size * 1.02, None)
    group = [(cx - size * 1.45, y + h * 0.30, size * 0.62, p.accent), (cx + size * 1.45, y + h * 0.25, size * 0.66, p.block),
             (cx - size * 1.30, y + h * 0.62, size * 0.5, p.block), (cx + size * 1.42, y + h * 0.58, size * 0.54, pale)]
    for a, b, r, color in group + [big]:
        knot = b + r * 1.2
        strings.append([(a - 0.15 * p.u, knot), (a + 0.15 * p.u, knot), (cx + 0.15 * p.u, foot), (cx - 0.15 * p.u, foot)])
        tails.setdefault(color or p.accent, []).append([(a, knot - r * 0.08), (a + r * 0.12, knot + r * 0.1),
                                                        (a - r * 0.12, knot + r * 0.1)])
    p.shape(strings, mix(p.ink, p.page, 0.4), 'Line')
    for color, lines in tails.items():
        p.shape(lines + [ds.oval(a, b, r, r * 1.2) for a, b, r, own in group if own == color], color, 'Balloon')
    a, b, r, _color = big
    p.cut([ds.oval(a, b, r, r * 1.2)])
    p.shape([ds.leaf(q - s * 0.55, t - s * 0.35, s * 0.5, s * 0.16, -0.17) for q, t, s, _own in group], p.page, 'Shine',
            opacity=60)
    p.tell(place, p.accent, p.ink, 'left' if p.wide else 'center', 44)


def _envelope(p):
    """A card that comes out of its envelope"""
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    paper = p.page if _light(p.page) > 0.4 else '#fbf8f1'
    ink, accent = (p.ink if _light(p.page) > 0.4 else _readable(p.page, paper, 7)), _readable(p.accent, paper, 4.5)
    body = mix(p.accent, '#ffffff', 0.12) if p.accent != p.block else mix(p.accent, '#000000', 0.25)
    top = p.h * (0.80 if p.wide else 0.79)
    x, w = p.margin, p.w - 2 * p.margin
    card, wide, high = x + 3.5 * p.u, w - 7 * p.u, 5 * p.u
    p.rect(x, top, w, p.h - top, mix(body, '#000000', 0.45), 'Envelope')
    p.rect(card, high, wide, p.h * 0.93 - high, paper, 'Paper')
    pad, foot = 4.5 * p.u, top - 2 * p.u
    if p.wide:
        side = wide * 0.36
        p.picture(card + pad, high + pad, side, foot - high - pad)
        p.flow(['when', 'where', 'details', 'credit'], *_words(p, card + 2 * pad + side, wide - side - 3 * pad,
                                                               high + pad, foot, accent, ink))
    else:
        tall = p.h * 0.27
        p.picture(card + pad, high + pad, wide - 2 * pad, tall)
        middle, inner, begin = p.w / 2, wide - 2 * pad, high + pad + tall + 4 * p.u
        start = p.flow(['when', 'where', 'details', 'credit'], middle, inner, begin + (foot - begin) * 0.54, foot,
                       [accent, ink, ink, ink], 'center', 1.6, low=True)[0]
        p.flow(['kicker', 'title', 'subtitle'], middle, inner, begin, start - 2.5 * p.u, [accent, ink, ink], 'center',
               largest=26)
    middle, deep = p.w / 2, (p.h - top) * 0.62
    p.shape([[(x, top), (middle, top + deep), (x, p.h)], [(x + w, top), (middle, top + deep), (x + w, p.h)]], body,
            'Envelope')
    p.shape([[(x, p.h), (middle, top + deep * 0.86), (x + w, p.h)]], mix(body, '#000000', 0.14), 'Envelope')


def _words(p, x, width, top, foot, accent, ink):
    """The title goes above. Returns what flow() needs for the rest."""
    end = p.flow(['kicker', 'title', 'subtitle'], x, width, top, top + (foot - top) * 0.55, [accent, ink, ink],
                 largest=30)[1]
    return x, width, end + 2.5 * p.u, foot, [accent, ink, ink, ink], 'left', 1.6, True


# ---- Greeting cards and postcards -------------------------------------------

def _eggs(p):
    """Easter eggs, the largest one holds the picture"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.57, 0.52)
    red = '#b3122e' if _light(p.page) > 0.2 else '#c8203a'
    light = '#f7ead3'
    foot = y + h - (p.margin if p.wide else 0)
    tall = min(h - (2 if p.wide else 1) * p.margin, w * 0.92)
    wide, cx = tall * 0.76, x + w / 2
    small = tall * 0.44
    lines, marks = [], []
    for side in (-1, 1):
        for out, size in ((0.62, small), (0.90, small * 0.8)):
            a, b = cx + side * wide * out, size * 0.76
            if a - b / 2 < x or a + b / 2 > x + w:
                continue
            lines.append(ds.egg(a - b / 2, foot - size, b, size))
            middle = foot - size * 0.44
            marks += [ds.star(a, middle, b * 0.26, b * 0.10, 8), ds.box(a - b * 0.40, foot - size * 0.72, b * 0.8, 0.4 * p.u),
                      ds.box(a - b * 0.40, foot - size * 0.17, b * 0.8, 0.4 * p.u)]
    if lines:
        p.shape(lines, red, 'Eggs')
        p.shape(marks, light, 'Eggs')
    p.shape([ds.egg(cx - wide / 2, foot - tall, wide, tall)], p.page, 'Shape')
    p.shape([ds.egg(cx - wide / 2 + p.u, foot - tall + 1.2 * p.u, wide - 2 * p.u, tall - 1.2 * p.u)], red, 'Eggs')
    p.cut([ds.egg(cx - wide / 2 + 2.4 * p.u, foot - tall + 3 * p.u, wide - 4.8 * p.u, tall - 4.6 * p.u)])
    p.rect(x + (0 if p.wide else p.margin), foot, w - (1 if p.wide else 2) * p.margin, 0.6 * p.u, p.ink, 'Line')
    p.tell(place, p.accent, p.ink, 'left' if p.wide else 'center', 26)


def _star(p):
    """The star of the carol singers at Christmas, with an icon in the middle"""
    dark = min((p.page, p.ink, p.block), key=_light)
    light = max((p.page, p.ink, p.block), key=_light)
    gold = _readable(p.accent, dark, 5)
    p.rect(0, 0, p.w, p.h, dark, 'Background')
    (x, y, w, h), place = p.parts(0.58, 0.54)
    r = min(w * 0.46, (h - p.margin) * 0.48)
    cx, cy = x + w / 2, y + (h + (0 if p.wide else p.margin * 0.8)) / 2
    dice, snow = random.Random(3), []
    for _number in range(90):
        a, b = x + dice.random() * w, y + dice.random() * (h - 2 * p.u)
        if ((a - cx) ** 2 + (b - cy) ** 2) ** 0.5 > r * 1.04:
            snow.append(ds.oval(a, b, p.u * (0.25 + 0.5 * dice.random()), steps=14))
    if snow:
        p.shape(snow, light, 'Snow')
    p.shape([ds.star(cx, cy, r, r * 0.62, 8)], gold, 'Star')
    red = '#b3202c'
    p.shape([ds.star(cx, cy, r * 0.9, r * 0.56, 8)], red, 'Star')
    p.shape([ds.leaf(*ds.oval(cx, cy, r * 0.56, steps=8)[i], r * 0.27, r * 0.10, i / 8) for i in range(8)]
            + [ds.oval(cx, cy, r * 0.535)], gold, 'Star')
    p.picture(cx - r * 0.5, cy - r * 0.5, r, r, 'circle')
    p.tell(place, gold, light, 'left' if p.wide else 'center', 26)


def _flower(p):
    """The picture is the middle of a flower"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.57, 0.52)
    r = min(w, h) * 0.62
    cx, cy = (x + w * 0.60, y + h * 0.42) if p.wide else (w * 0.60, h * 0.40)
    pale = mix(p.accent, p.page, 0.38)
    cut = y + h if not p.wide else p.h
    # The petals end above the words
    r = min(r, (cut - cy) * 0.98, (cx - x) if p.wide else r)
    back = [ds.petal(cx, cy, r, r * 0.62, (i + 0.5) / 9) for i in range(9)]
    front = [ds.petal(cx, cy, r * 0.92, r * 0.44, i / 9) for i in range(9)]
    p.shape(back, pale, 'Petals')
    p.shape(front, p.accent, 'Petals')
    p.ellipse(cx - r * 0.47, cy - r * 0.47, r * 0.94, r * 0.94, p.page)
    p.picture(cx - r * 0.44, cy - r * 0.44, r * 0.88, r * 0.88, 'circle')
    p.tell(place, p.accent, p.ink, largest=36)


def _stamp(p):
    """A large stamp with a postmark"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.58, 0.54)
    paper = '#ffffff' if _light(p.page) < 0.9 else '#f4efe4'
    left, top = x + p.margin * (0.4 if p.wide else 1.6), y + p.margin
    wide, tall = w - p.margin * (1.4 if p.wide else 3.2), h - p.margin * (2 if p.wide else 1)
    bite, edge = 2.2 * p.u, 4.2 * p.u
    p.shape([ds.tooth(left + 0.8 * p.u, top + p.u, wide, tall, bite)], mix(p.page, '#000000', 0.3), 'Shade')
    p.shape([ds.tooth(left, top, wide, tall, bite)], paper, 'Paper')
    p.picture(left + edge, top + edge, wide - 2 * edge, tall - 2 * edge)
    r, a, b = 11 * p.u, left + wide - 7 * p.u, top + 11 * p.u
    waves = []
    for row in range(4):
        points = [(a - r - 26 * p.u + 26 * p.u * i / 40, b - 5 * p.u + row * 3.4 * p.u + 0.8 * p.u * (1 if i // 5 % 2 else -1)
                   * (1 - abs(i % 5 - 2.5) / 2.5)) for i in range(41)]
        waves.append(points + [(q, t + 0.45 * p.u) for q, t in points[::-1]])
    p.shape([ds.ring(a, b, r, 0.6 * p.u), ds.ring(a, b, r * 0.68, 0.4 * p.u), ds.star(a, b, r * 0.4, r * 0.17, 5)]
            + waves, '#1b1b1b', 'Postmark', opacity=70)
    p.tell(place, p.accent, p.ink, largest=30)


def _snapshots(p):
    """Up to three instant photos"""
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    (x, y, w, h), place = p.parts(0.6, 0.56)
    count = max(1, min(3, p.pictures))
    left, wide = x + (0 if p.wide else p.margin), w - (1 if p.wide else 2) * p.margin
    top, tall = y + p.margin, h - p.margin * (2 if p.wide else 1)
    # (left, top, width) as parts, so that they overlap a little
    spots = {1: ((0.10, 0.02, 0.80),), 2: ((0.0, 0.0, 0.56), (0.44, 0.24, 0.56)),
             3: ((0.02, 0.0, 0.50), (0.50, 0.12, 0.48), (0.16, 0.50, 0.46))}[count]
    for number, (a, b, part) in enumerate(spots):
        size = min(wide * part, tall * (1 - b) / 1.2)
        q, t, edge = left + wide * a + (wide * part - size) / 2, top + tall * b, size * 0.06
        p.rect(q + 0.8 * p.u, t + 1.2 * p.u, size, size * 1.18, mix(p.block, '#000000', 0.4), 'Shade')
        p.rect(q, t, size, size * 1.18, '#fdfcf8', 'Paper')
        p.picture(q + edge, t + edge, size - 2 * edge, size - 2 * edge, number=number)
        p.rect(q + size * 0.36, t - 1.6 * p.u, size * 0.28, 3.6 * p.u, mix(p.accent, '#ffffff', 0.45), 'Tape')
    p.tell(place, p.on_block, p.on_block, largest=30, soft=p.on_block_soft)


DRAW = {'wreath': _wreath, 'crowns': _crowns, 'confetti': _confetti, 'balloons': _balloons, 'envelope': _envelope,
        'eggs': _eggs, 'star': _star, 'flower': _flower, 'stamp': _stamp, 'snapshots': _snapshots}
