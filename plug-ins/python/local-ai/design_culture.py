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

"""Templates of "Create with AI" for exhibitions, theatre and the community.

exports: DRAW
used_by: design_occasions.py
rules:   the same rules as in design_layouts.py: every format, no picture, only a title.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import design_shapes as ds
from design_page import mix, _light, _readable


# ---- Exhibitions and theatre ------------------------------------------------

def _frame(p):
    """A picture on the wall of a museum, with the label beside it"""
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    paper = max((p.page, p.ink, '#fbf8f1'), key=_light)
    (x, y, w, h), (left, width, top, foot) = p.parts(0.6, 0.5)
    edge, mat = 1.8 * p.u, 5 * p.u
    x, y, w, h = x + (0 if p.wide else 2 * p.margin), y + 1.3 * p.margin, w - (1.4 if p.wide else 4) * p.margin, \
        h - (2.6 if p.wide else 1.6) * p.margin
    p.rect(x + 1.4 * p.u, y + 1.8 * p.u, w, h, mix(p.block, '#000000', 0.4), 'Shade')
    p.rect(x, y, w, h, p.on_block if p.on_block != paper else p.accent, 'Shape')
    p.rect(x + edge, y + edge, w - 2 * edge, h - 2 * edge, paper, 'Shape')
    p.picture(x + edge + mat, y + edge + mat, w - 2 * (edge + mat), h - 2 * (edge + mat))
    ink = min((p.page, p.ink, '#17110f'), key=_light)
    info = [field for field in ('when', 'where', 'details') if p.words[field]]
    card = width if p.wide else width * 0.42
    head, end = width, foot
    if info:
        pad, place = 3 * p.u, len(p.items)
        begin, finish = p.flow(info, (left if p.wide else left + width - card) + pad, card - 2 * pad,
                               top + (foot - top) * (0.55 if p.wide else 0) + pad, foot - pad, [ink] * 3, low=p.wide,
                               gap=1.6, size=0.9)
        p.behind(place, left if p.wide else left + width - card, begin - pad, card, finish - begin + 2 * pad, paper)
        head, end = (width, begin - pad - 3 * p.u) if p.wide else (width - card - 4 * p.u, foot)
    p.flow(['kicker', 'title', 'subtitle'], left, head, top, end, [p.on_block] * 3)
    p.sign(p.on_block_soft, width=width)


def _slice(p):
    """The page is cut across"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    _art, (left, width, top, foot) = p.parts(0.58, 0.5)
    if p.wide:
        a, b, band = p.w * 0.66, p.w * 0.52, 3.5 * p.u
        p.shape([[(a - band, 0), (p.w, 0), (p.w, p.h), (b - band, p.h)]], p.block, 'Block')
        p.cut([[(a, 0), (p.w, 0), (p.w, p.h), (b, p.h)]])
        width = b - band - left - 3 * p.u
    else:
        a, b, band = p.h * 0.56, p.h * 0.42, 3.5 * p.u
        p.shape([[(0, 0), (p.w, 0), (p.w, b + band), (0, a + band)]], p.block, 'Block')
        p.cut([[(0, 0), (p.w, 0), (p.w, b), (0, a)]])
        top = a + band + 3 * p.u
    p.tell((left, width, top, foot), p.accent, p.ink, largest=44)


def _geometry(p):
    """Simple shapes in a grid, and the picture is seen through some of them"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    if p.wide:
        rows, columns = 3, 3 if p.w > 1.6 * p.h else 2
        c = p.h / rows
        x, y, place = p.w - columns * c, 0, (p.margin, p.w - columns * c - 1.8 * p.margin, p.margin,
                                             p.h - p.margin - 1.5 * p.u)
    else:
        columns = 3
        c = p.w / columns
        rows = 3 if p.h > 1.6 * p.w else 2
        x, y, place = 0, 0, (p.margin, p.w - 2 * p.margin, rows * c + 4.5 * p.u, p.h - p.margin - 1.5 * p.u)
    first, second, seen = [], [], []
    for number in range(rows * columns):
        a, b = x + number % columns * c, y + number // columns * c
        kind = (number + number // columns * (columns == 2)) % 6
        if kind == 0:
            seen.append(ds.oval(a + c / 2, b + c / 2, c / 2))
        elif kind == 1:
            first.append(ds.box(a, b, c, c))
        elif kind == 2:
            second.append([(a, b)] + ds.oval(a, b, c, start=0, end=0.25))
        elif kind == 3:
            second.append([(a, b + c), (a + c, b), (a + c, b + c)])
        elif kind == 4:
            seen.append(ds.box(a, b, c, c))
        else:
            first.append(ds.oval(a + c / 2, b + c, c / 2, start=0.5, end=1.0))
    p.shape(first, p.block, 'Block')
    p.shape(second, p.accent)
    p.cut(seen)
    p.tell(place, p.accent, p.ink)


def _curtain(p):
    """A stage between two curtains"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.54, 0.54)
    red, dark = p.block, mix(p.block, '#000000', 0.28)
    side, folds = w * 0.19, 5
    fold = side / folds
    p.rect(x, y, w, h, mix(p.block, '#000000', 0.6), 'Shape')
    p.picture(x + side, y, w - 2 * side, h - (0 if p.wide else 3 * p.u))
    light, shaded = [], []
    for left in (x, x + w - side):
        for i in range(folds):
            line = ds.box(left + i * fold, y, fold, h - fold / 2)
            hem = ds.oval(left + (i + 0.5) * fold, y + h - fold / 2, fold / 2, start=0, end=0.5)
            (shaded if i % 2 else light).extend([line, hem])
    p.shape(light, red, 'Curtain')
    p.shape(shaded, dark, 'Curtain')
    count, deep = 7, h * 0.09
    each = w / count
    top = [ds.box(x, y, w, deep)] + [ds.oval(x + (i + 0.5) * each, y + deep, each / 2, deep * 0.75, 0, 0.5)
                                     for i in range(count)]
    p.shape(top, dark, 'Curtain')
    p.shape([ds.oval(x + (i + 0.5) * each, y + deep * 0.8, each * 0.42, deep * 0.62, 0, 0.5) for i in range(count)]
            + [ds.box(x, y, w, deep * 0.8)], red, 'Curtain')
    p.tell(place, p.accent, p.ink, 'center', 44)


def _keyhole(p):
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    (x, y, w, h), place = p.parts(0.58, 0.46)
    top, tall = y + p.margin * 1.2, h - p.margin * (2.4 if p.wide else 1.2)
    r, cx = min(tall * 0.31, w * 0.34), x + w / 2
    p.cut([ds.oval(cx, top + r, r),
           [(cx - r * 0.42, top + r * 1.6), (cx + r * 0.42, top + r * 1.6), (cx + r * 0.95, top + tall),
            (cx - r * 0.95, top + tall)]])
    p.tell(place, p.on_block, p.on_block, 'left' if p.wide else 'center', 44, soft=p.on_block_soft)


# ---- The community ----------------------------------------------------------

def _houses(p):
    """A street at the foot of the page, the picture is the largest house"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    if p.wide:
        x, w, foot, tall = p.w * 0.5, p.w * 0.5, p.h, p.h * 0.86
        place = (p.margin, p.w * 0.5 - 1.8 * p.margin, p.margin, p.h - p.margin - 1.5 * p.u)
    else:
        x, w, foot, tall = 0, p.w, p.h, p.h * 0.46
        place = (p.margin, p.w - 2 * p.margin, p.margin, p.h - tall - 3 * p.u)
    third = mix(p.accent, p.page, 0.35)
    groups, windows = {}, []
    for left, wide, wall, roof, color in ((0.00, 0.17, 0.52, 0.14, p.block), (0.17, 0.16, 0.36, 0.12, third),
                                          (0.67, 0.15, 0.44, 0.13, third), (0.82, 0.18, 0.60, 0.14, p.accent)):
        a, b = x + left * w, wide * w
        groups.setdefault(color, []).append(
            [(a, foot), (a, foot - wall * tall), (a + b / 2, foot - (wall + roof) * tall), (a + b, foot - wall * tall),
             (a + b, foot)])
        size = b * 0.2
        for row in range(int(wall * tall / (size * 2.6))):
            for column in (0.22, 0.58):
                windows.append(ds.box(a + column * b, foot - wall * tall + size * (0.7 + 2.4 * row), size, size * 1.3))
    for color, lines in groups.items():
        p.shape(lines, color, 'House')
    p.shape(windows, p.page, 'House')
    a, b = x + 0.33 * w, 0.34 * w
    p.cut([[(a, foot), (a, foot - 0.7 * tall), (a + b / 2, foot - tall), (a + b, foot - 0.7 * tall), (a + b, foot)]])
    left, width, top, end = place
    if p.wide:
        p.tell(place, p.accent, p.ink)
        return
    end = p.flow(['credit'], left, width, top, end, [p.ink], low=True)[0] - 2 * p.u
    start = p.beside([['when', 'where'], ['details']], left, width, top + (end - top) * 0.6, end,
                     [p.ink, p.accent, p.ink, p.ink], low=True)
    p.flow(['kicker', 'title', 'subtitle'], left, width, top, start - 3 * p.u, [p.accent, p.ink, p.ink])


def _bunting(p):
    """Little flags on a string"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    colors = [p.accent, p.block if p.block != p.ink else mix(p.accent, p.page, 0.5), p.ink]
    flags, strings = [[], [], []], []
    count = 11 if p.wide else 8
    size = p.w / count
    for row, high in enumerate((0, size * 0.95)):
        sag = size * 0.7

        def at(part, high=high, sag=sag):
            return part * p.w, high + 4 * sag * part * (1 - part)
        steps = 40
        line = [at(i / steps) for i in range(steps + 1)]
        strings.append(line + [(a, b + 0.4 * p.u) for a, b in line[::-1]])
        for i in range(count):
            (a, b), (c, d) = at((i + 0.12) / count), at((i + 0.88) / count)
            flags[(i + row) % 3].append([(a, b), (c, d), ((a + c) / 2, (b + d) / 2 + size * 0.8)])
    down = size * 2.55
    for lines, color in zip(flags, colors):
        p.shape(lines, color, 'Flags')
    p.shape(strings, p.ink, 'Line')
    foot = p.h - p.margin - 1.5 * p.u
    if p.wide:
        p.picture(p.w * 0.56, down, p.w * 0.44 - p.margin, p.h - down - p.margin)
        p.tell((p.margin, p.w * 0.56 - 1.8 * p.margin, down, foot), p.accent, p.ink)
    else:
        tall = p.h * 0.56 - down
        p.picture(p.margin, down, p.w - 2 * p.margin, tall)
        p.tell((p.margin, p.w - 2 * p.margin, p.h * 0.56 + 4 * p.u, foot), p.accent, p.ink)


def _notice(p):
    """A sheet on a notice board, with strips to tear off"""
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    paper = p.page if _light(p.page) > 0.4 else '#fbf8f1'
    ink, accent = (p.ink if _light(p.page) > 0.4 else _readable(p.page, paper, 7)), _readable(p.accent, paper, 4.5)
    x, y, w, h = 5 * p.u, 7 * p.u, p.w - 10 * p.u, p.h - 12 * p.u
    strip, count = 9 * p.u, round(p.w / (11 * p.u))
    p.rect(x + 1.2 * p.u, y + 1.6 * p.u, w, h - strip, mix(p.block, '#000000', 0.35), 'Shade')
    each = w / count
    p.shape([ds.box(x, y, w, h - strip)] + [ds.box(x + i * each + 0.25 * p.u, y + h - strip - 1, each - 0.5 * p.u,
                                                   strip * (0.55 if i == count - 2 else 1)) for i in range(count)],
            paper, 'Paper')
    p.shape([ds.box(x, y + h - strip - 0.15 * p.u, w, 0.3 * p.u)], mix(ink, paper, 0.5), 'Line')
    pad, foot = 5 * p.u, y + h - strip - 3.5 * p.u
    if p.wide:
        side = w * 0.36
        p.picture(x + pad, y + pad, side, foot - y - pad)
        place = (x + pad + side + pad, w - side - 3 * pad, y + pad, foot)
    else:
        tall = h * 0.36
        p.picture(x + pad, y + pad, w - 2 * pad, tall)
        place = (x + pad, w - 2 * pad, y + pad + tall + 4 * p.u, foot)
    left, width, top, foot = place
    start = p.beside([['when', 'where'], ['details']], left, width, top + (foot - top) * 0.55, foot,
                     [ink, accent, ink, ink], low=True)
    p.flow(['kicker', 'title', 'subtitle'], left, width, top, start - 3 * p.u, [accent, ink, ink])
    p.ellipse(p.w / 2 - 2.2 * p.u, y - 2 * p.u, 4.4 * p.u, 4.4 * p.u, accent, 'Pin')
    p.sign(p.on_block_soft)


def _embroidery(p):
    """Bands of Romanian cross-stitch"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    band = 11 * p.u
    second = p.ink if p.block in (p.ink, p.accent) else p.block
    if p.wide:
        lines = [ds.stitches(2 * p.u, 0, p.h, band, True), ds.stitches(p.w - band - 2 * p.u, 0, p.h, band, True)]
        x, w = band + 4 * p.u, p.w - 2 * band - 8 * p.u
        p.picture(x + w * 0.58, p.margin, w * 0.42 - 3 * p.u, p.h - 2 * p.margin)
        place = (x + 3 * p.u, w * 0.58 - 8 * p.u, p.margin, p.h - p.margin - 1.5 * p.u)
    else:
        lines = [ds.stitches(0, 2.5 * p.u, p.w, band), ds.stitches(0, p.h - band - 2.5 * p.u, p.w, band)]
        top, foot = band + 6 * p.u, p.h - band - 6 * p.u
        tall = (foot - top) * 0.44
        p.picture(p.margin, top, p.w - 2 * p.margin, tall)
        place = (p.margin, p.w - 2 * p.margin, top + tall + 4 * p.u, foot)
    for thread, color in (('a', p.accent), ('b', second)):
        p.shape([line for part in lines for line in part[thread]], color, 'Embroidery')
    if p.wide:
        p.tell(place, p.accent, p.ink)
        return
    left, width, top, foot = place
    start = p.flow(['when', 'where', 'details', 'credit'], p.w / 2, width, top + (foot - top) * 0.5, foot,
                   [p.accent, p.ink, p.ink, p.ink], 'center', 1.7, low=True)[0]
    p.flow(['kicker', 'title', 'subtitle'], p.w / 2, width, top, start - 3 * p.u, [p.accent, p.ink, p.ink], 'center',
           largest=30)


DRAW = {'frame': _frame, 'slice': _slice, 'geometry': _geometry, 'curtain': _curtain, 'keyhole': _keyhole,
        'houses': _houses, 'bunting': _bunting, 'notice': _notice, 'embroidery': _embroidery}
