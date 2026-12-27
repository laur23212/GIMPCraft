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

"""Templates of "Create with AI" for shops, cafés and sales.

exports: DRAW
used_by: design_occasions.py
rules:   the same rules as in design_layouts.py: every format, no picture, only a title.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import design_shapes as ds
from design_page import BOLD, Text, mix, _light, _readable


def _awning(p):
    """A shop window under a striped awning"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.55, 0.52)
    pale = max((p.page, p.on_block, '#fbf8f1'), key=_light)
    deep, count = 15 * p.u, 2 * round(w / (22 * p.u)) + 1
    each, side = w / count, 5 * p.u
    foot = h - (p.margin if p.wide else 0)
    p.rect(x + side, y, w - 2 * side, foot, p.block, 'Block')
    p.picture(x + side + 2 * p.u, y + deep, w - 2 * side - 4 * p.u, foot - deep - 2 * p.u)
    p.rect(x + side - 2 * p.u, y + foot - 1.4 * p.u, w - 2 * side + 4 * p.u, 2.4 * p.u, p.block, 'Block')
    for odd, color in ((0, p.accent), (1, pale)):
        lines = []
        for i in range(odd, count, 2):
            lines += [ds.box(x + i * each, y, each, deep), ds.oval(x + (i + 0.5) * each, y + deep, each / 2, each * 0.42,
                                                                  0, 0.5)]
        p.shape(lines, color, 'Awning')
    left, width, top, end = place
    p.tell((left, width, top + (0 if p.wide else 2 * p.u), end), p.accent, p.ink, largest=44)


def _burst(p):
    """A star with the date on it, stuck on the picture"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), (left, width, top, foot) = p.parts(0.52, 0.52)
    p.picture(x, y, w, h)
    skip = ()
    if p.words['when']:
        skip = ('when',)
        r = 21 * p.u
        cx, cy = (x + r * 0.95, h - r * 1.2) if p.wide else (p.w - r * 1.15, h - r * 0.72)
        p.shape([ds.star(cx, cy, r, r * 0.86, 22)], p.accent, 'Star')
        words = Text(p, p.words['when'], BOLD, 6.2 * p.u, r * 1.28, r * 1.05, 1.15, 0.3, 'When')
        words.draw(cx, cy - words.height / 2, _readable(p.page, p.accent, 4.5), 'center')
        if p.wide:
            width = cx - r - left - 2 * p.u
        else:
            top += r * 0.28 - 2 * p.u
    p.tell((left, width, top, foot), p.accent, p.ink, largest=50, skip=skip)


def _menu(p):
    """A menu card: each line of the details is a dish"""
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    paper = p.page if _light(p.page) > 0.4 else '#fbf8f1'
    ink, accent = (p.ink if _light(p.page) > 0.4 else _readable(p.page, paper, 7)), _readable(p.accent, paper, 4.5)
    edge, pad = 4 * p.u, 7 * p.u
    p.rect(edge, edge, p.w - 2 * edge, p.h - 2 * edge, paper, 'Paper')
    line = 0.35 * p.u
    for box in ((0, 0, 1, 0), (0, 1, 1, 0), (0, 0, 0, 1), (1, 0, 0, 1)):
        a, w, h = edge + 2 * p.u, p.w - 2 * edge - 4 * p.u, p.h - 2 * edge - 4 * p.u
        p.rect(a + box[0] * (w - line), a + box[1] * (h - line), box[2] * w or line, box[3] * h or line, accent, 'Line')
    top, foot = edge + pad, p.h - edge - pad
    if p.wide:
        r = min((foot - top) / 2, p.w * 0.17)
        p.ellipse(edge + pad - p.u, p.h / 2 - r - p.u, 2 * r + 2 * p.u, 2 * r + 2 * p.u, accent)
        p.picture(edge + pad, p.h / 2 - r, 2 * r, 2 * r, 'circle')
        x = edge + pad + 2 * r + 6 * p.u
        width = p.w - x - edge - pad
    else:
        x, width = edge + pad, p.w - 2 * (edge + pad)
        tall = p.h * 0.22
        wide = min(width, tall * 1.7)
        p.ellipse(p.w / 2 - wide / 2 - p.u, top - p.u, wide + 2 * p.u, tall + 2 * p.u, accent)
        p.picture(p.w / 2 - wide / 2, top, wide, tall, 'circle')
        top += tall + 5 * p.u
    middle, room = x + width / 2, foot - top
    low = p.flow(['when', 'where', 'credit'], middle, width, top + room * 0.76, foot, [accent, ink, ink], 'center', 1.6,
                 low=True)[0]
    end = p.flow(['kicker', 'title', 'subtitle'], middle, width, top, top + room * (0.42 if p.words['details'] else 0.7),
                 [accent, ink, ink], 'center', largest=26)[1]
    if p.words['details']:
        p.rows(x, width, end + 3 * p.u, low - 3 * p.u, accent, ink)


def _plate(p):
    """A plate on a checked tablecloth"""
    pale = max((p.page, p.on_block), key=_light)
    pale = pale if _light(pale) > 0.5 else '#fbf8f1'
    cloth = p.accent if contrast_enough(p.accent, pale) else p.block
    p.rect(0, 0, p.w, p.h, pale, 'Background')
    (x, y, w, h), place = p.parts(0.57, 0.52)
    cell = 7.5 * p.u
    p.shape([ds.box(x + 2 * i * cell, y, cell, h) for i in range(int(w / cell / 2) + 1) if x + 2 * i * cell < p.w],
            cloth, 'Cloth', opacity=45)
    p.shape([ds.box(x, y + 2 * i * cell, w, cell) for i in range(int(h / cell / 2) + 1) if y + 2 * i * cell < h],
            cloth, 'Cloth', opacity=45)
    r = min(w, h) * 0.44
    cx, cy = x + w / 2, y + h / 2
    p.ellipse(cx - r + 1.2 * p.u, cy - r + 1.8 * p.u, 2 * r, 2 * r, mix(cloth, '#000000', 0.45), 'Shade')
    for part, color in ((1, '#ffffff'), (0.985, '#f1efe9'), (0.80, '#dcd9d0'), (0.785, '#ffffff')):
        p.ellipse(cx - r * part, cy - r * part, 2 * r * part, 2 * r * part, color, 'Plate')
    p.picture(cx - r * 0.72, cy - r * 0.72, r * 1.44, r * 1.44, 'circle')
    if p.wide:
        p.rect(0, 0, x, p.h, p.block, 'Block')
    else:
        p.rect(0, h, p.w, p.h - h, p.block, 'Block')
    p.tell(place, p.on_block, p.on_block, 'left' if p.wide else 'center', 40, soft=p.on_block_soft)


def contrast_enough(one, other):
    return abs(_light(one) - _light(other)) > 0.35


def _shelf(p):
    """Up to four things on shelves"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.57, 0.54)
    count = max(1, min(4, p.pictures))
    columns, rows = {1: (1, 1), 2: (2, 1), 3: (3, 1), 4: (2, 2)}[count]
    if count == 2 and p.h > 1.6 * p.w:
        columns, rows = 1, 2
    left, wide = x + (0 if p.wide else p.margin), w - (1 if p.wide else 2) * p.margin
    top, foot = y + p.margin, y + h - (p.margin if p.wide else 0)
    board, gap = 1.8 * p.u, 3.5 * p.u
    high = (foot - top - (rows - 1) * gap) / rows
    each = (wide - (columns + 1) * gap) / columns
    for number in range(count):
        column, row = number % columns, number // columns
        # Things on a shelf are not all as tall
        tall = (high - board) * (1, 0.88, 0.94, 0.82)[(number + row) % 4]
        p.picture(left + gap + column * (each + gap), top + row * (high + gap) + high - board - tall, each, tall,
                  number=number)
    p.shape([ds.box(left, top + row * (high + gap) + high - board, wide, board) for row in range(rows)]
            + [[(left + wide * part - 2 * p.u, top + row * (high + gap) + high),
                (left + wide * part + 2 * p.u, top + row * (high + gap) + high),
                (left + wide * part, top + row * (high + gap) + high + 2.6 * p.u)]
               for row in range(rows) for part in (0.12, 0.88)], p.accent, 'Shelf')
    left, width, top, end = place
    p.tell((left, width, top + (0 if p.wide else p.u), end), p.accent, p.ink, largest=44)


DRAW = {'awning': _awning, 'burst': _burst, 'menu': _menu, 'plate': _plate, 'shelf': _shelf}
