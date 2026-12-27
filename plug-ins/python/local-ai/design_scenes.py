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

"""Templates of "Create with AI" with a drawn background, and the one with a photo in a stroke of paint.

exports: DRAW
used_by: design_occasions.py
rules:   see design_page.py. The colors of a background come from the palette, so that every palette gives
         another picture. Words stand in the room that background_art.py keeps free.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import random
from math import cos, pi, sin

import background_art
from design_page import mix, _light, _readable

_loaded = {}


def _background(p, name, colors, **settings):
    """Draws it and returns the free room: (x, y, width, height)"""
    if name not in _loaded:
        _loaded.update((data['id'], data) for data in background_art.load())
    data = _loaded[name]
    settings = dict(settings, colors=colors)
    p.items.append({'type': 'background', 'name': 'Background', 'x': 0, 'y': 0, 'width': p.w, 'height': p.h,
                    'color': colors['page'], 'data': data, 'settings': settings})
    return background_art.room(data, p.w, p.h, settings)


def _words(p, room, ink, accent, largest=30, middle=0.5):
    """All the words in the room, centered"""
    x, y, w, h = room
    before = len(p.items)
    begin, end = p.flow(['kicker', 'title', 'subtitle', 'when', 'where', 'details', 'credit'], x + w / 2, w, y, y + h,
                        [accent, ink, ink, accent, ink, ink, ink], 'center', 2.8, largest=largest, share=0.42)
    for item in p.items[before:]:
        item['y'] += (y + h - end) * middle
    _clear(p, before)


def _clear(p, before):
    """No snow and no stars on the words that were put on since then"""
    scene = next((item for item in p.items[:before] if item['type'] == 'background'), None)
    boxes = []
    for item in p.items[before:]:
        left = item['x'] - {'left': 0, 'center': item['width'] / 2, 'right': item['width']}[item['align']]
        boxes.append((left, item['y'], left + item['width'], item['y'] + item['height']))
    if scene and boxes:
        near = 1.2 * p.u
        scene['settings']['clear'] = [round(value, 4) for value in (
            (min(box[0] for box in boxes) - near) / p.w, (min(box[1] for box in boxes) - near) / p.h,
            (max(box[2] for box in boxes) + near) / p.w, (max(box[3] for box in boxes) + near) / p.h)]


def _snowfall(p):
    room = _background(p, 'gold-snow', {'page': p.page, 'flakes': p.accent, 'dust': mix(p.accent, p.page, 0.2),
                                        'words': p.ink})
    _words(p, room, p.ink, p.accent)


def _village(p):
    dark = _light(p.page) < 0.2
    white = '#ffffff'
    low = mix(p.page, white, 0.10 if dark else 0.45)
    walls = mix(p.page, '#000000', 0.35) if dark else mix(p.page, p.ink, 0.72)
    colors = {'page': p.page, 'low': low, 'far': mix(p.page, white, 0.18) if dark else mix(p.page, p.ink, 0.14),
              'firs': mix(p.page, white, 0.10) if dark else mix(p.page, p.ink, 0.38), 'walls': walls,
              'roofs': mix(white, p.page, 0.16 if dark else 0.05), 'light': '#ffd06a',
              'ground': mix(white, p.page, 0.10 if dark else 0.02), 'snow': white, 'words': p.ink}
    room = _background(p, 'village', colors, amount=0.8)
    _words(p, room, p.ink, p.accent if dark else _readable(p.accent, low, 4.5), middle=0.42)


def _nativity(p):
    dark, light = sorted((p.page, p.ink), key=_light)
    dark = mix(dark, '#000000', 0.15)
    star = _readable(p.accent, dark, 6)
    low = mix(dark, '#7a63b8', 0.42)
    colors = {'page': dark, 'low': low, 'star': star, 'core': mix(star, '#ffffff', 0.75), 'hills': mix(dark, low, 0.5),
              'near': mix(dark, '#000000', 0.35), 'walls': mix(dark, light, 0.16), 'roofs': mix(dark, light, 0.34),
              'light': '#ffd06a', 'words': light}
    x, y, w, h = _background(p, 'nativity', colors, amount=0.7)
    top = p.h * 0.17 + 29 * p.u                     # below the ray of the star
    foot = p.h - 47 * p.u
    if foot - top < 40 * p.u:                      # beside it
        left = x
        w = p.w / 2 - 14 * p.u - left
        fields = ['kicker', 'title', 'subtitle'], ['when', 'where', 'details', 'credit']
        first = len(p.items)
        for number, (names, place) in enumerate(zip(fields, (left, p.w / 2 + 14 * p.u))):
            before = len(p.items)
            tall = p.h * 0.72 - y
            begin, end = p.flow(names, place, w, y, y + tall, [star, light, light] if not number else
                                [star, light, light, light], 'left', 2.8, largest=22)
            for item in p.items[before:]:
                item['y'] += (y + tall - end) * 0.4
        _clear(p, first)
        return
    _words(p, (x, top, w, foot - top), light, star, middle=0.3)


def _willow(p):
    bright = _light(p.page) > 0.75
    colors = {'page': mix(p.page, p.block, 0.07) if bright else p.page, 'buds': '#ffffff' if bright else mix('#ffffff', p.page, 0.08),
              'twigs': mix('#7b5a3d', p.ink, 0.2), 'leaves': mix(p.page, mix(p.block, '#6f8f4f', 0.6), 0.55),
              'line': mix(p.page, p.ink, 0.35), 'words': p.ink}
    x, y, w, h = _background(p, 'palm-sunday', colors, size=0.8 if p.wide else 0.60)
    if p.wide:
        x, w = p.w * 0.27, p.w * 0.46
        y, h = 9 * p.u, p.h - 18 * p.u
    else:
        x, w = 12 * p.u, p.w - 24 * p.u
        y, h = 46 * p.u, p.h - 104 * p.u
        if h < 52 * p.u:
            x, w, y, h = 21 * p.u, p.w - 42 * p.u, p.h * 0.27, p.h * 0.50
    _words(p, (x, y, w, h), p.ink, _readable(p.accent, colors['page'], 4.5), largest=24)


def _blossom(p):
    middle = 0.25 < _light(p.page) < 0.75           # pink on light and dark pages, white on colored ones
    petals = '#fff3ee' if middle else mix('#f0a6b0', p.accent, 0.12)
    colors = {'page': p.page, 'petals': petals, 'hearts': _readable(p.accent, petals, 2.5),
              'wood': mix('#6b4a3c', p.ink, 0.25), 'words': p.ink}
    _background(p, 'blossom', colors, size=0.9 if p.wide else 0.78)
    if p.wide:
        x, w, y, h = p.w * 0.30, p.w * 0.42, 9 * p.u, p.h - 18 * p.u
    else:
        x, w = 10 * p.u, p.w - 20 * p.u
        y, h = 58 * p.u, p.h - 58 * p.u - 36 * p.u
        if h < 46 * p.u:
            y, h = p.h * 0.40, p.h * 0.36
    _words(p, (x, y, w, h), p.ink, p.accent, largest=26)


# ---- The photo in a stroke of paint -------------------------------------------

def _strokes(p, x, y, w, h, upright=False):
    """Four strokes that lie over each other, nearly level or nearly upright. (outlines, gaps in them)"""
    rng, count = random.Random(7), 4
    along, across = (h, w) if upright else (w, h)
    wide, angle = across / count * 1.18, (0.03 if upright else -0.05) * pi
    paint, holes, specks = [], [], []
    for i, (long, shift) in enumerate(((0.80, 0.10), (1.02, 0.02), (1.0, -0.03), (0.74, -0.10))):
        middle = across * (i + 0.5) / count
        one, gaps, spots = background_art.stroke(rng, along * long, wide, p.u)

        def placed(line, middle=middle, shift=shift):
            points = [(along * (0.5 + shift) + a * cos(angle) - b * sin(angle), middle + a * sin(angle) + b * cos(angle))
                      for a, b in line]
            return [(x + b, y + h - a) if upright else (x + a, y + b) for a, b in points]
        paint.append(placed(one))
        # The middle stays whole, there the gaps would be scratches in the picture
        holes += [placed(line) for line in gaps if min(abs(a) for a, _b in line) > 0.33 * along * long]
        specks += [placed(line) for line in spots]
    return paint + specks, holes


def _paint(p, box, limits, upright=False):
    """The picture in the paint, in one color. Nothing of it gets outside of limits, where the words are."""
    paint, holes = _strokes(p, *box, upright)
    left, top, right, foot = max(0, limits[0]), max(0, limits[1]), min(p.w, limits[2]), min(p.h, limits[3])
    p.cut([[(min(right, max(left, a)), min(foot, max(top, b))) for a, b in line] for line in paint])
    p.items[-1]['holes'] = holes
    p.items.append({'type': 'tint', 'name': 'One color', 'x': 0, 'y': 0, 'width': p.w, 'height': p.h,
                    'dark': mix(p.accent, '#000000', 0.88), 'light': mix(p.accent, '#ffffff', 0.5)})


def _crosses(p, right):
    """Small crosses, as on a printed sheet"""
    marks = []
    for i in range(3):
        x0, y0, size, thin = right - (1 + 3.6 * i) * p.u, p.h - p.margin - 0.6 * p.u, 1.1 * p.u, 0.2 * p.u
        for turn in (1, -1):
            marks.append([(x0 - size - thin * turn, y0 - size * turn + thin), (x0 - size + thin * turn, y0 - size * turn - thin),
                          (x0 + size + thin * turn, y0 + size * turn - thin), (x0 + size - thin * turn, y0 + size * turn + thin)])
    p.shape(marks, p.accent, 'Shape')


def _brush(p):
    if p.wide:
        return _brush_side(p, True)
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    foot, inner, end = p.h - p.margin - 1.5 * p.u, p.w - 2 * p.margin, p.h * 0.47
    _paint(p, (-4 * p.u, 10 * p.u, p.w + 2 * p.u, end - 16 * p.u), (0, 0, p.w, end))
    start = p.beside([['when'], ['where'], ['details']], p.margin, inner, p.h * 0.77, foot - 3 * p.u,
                     [p.ink, p.accent, p.ink, p.ink], low=True, line=p.accent, size=0.9)
    p.flow(['kicker', 'title', 'subtitle'], p.margin, inner, end + 3 * p.u, start - 4 * p.u, [p.accent, p.ink, p.ink])
    _crosses(p, p.w - p.margin)
    p.sign(mix(p.ink, p.page, 0.25), width=inner - 12 * p.u)


def _brush_side(p, right):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    foot, part = p.h - p.margin - 1.5 * p.u, 0.53 if p.wide else 0.45
    edge = p.w * (1 - part) if right else p.w * part            # between the picture and the words
    if p.wide:
        box = (edge + (0 if right else -p.w * 0.58), 11 * p.u, p.w * 0.58, p.h - 22 * p.u)
    else:
        box = (edge if right else -0.06 * p.w, 0.03 * p.h, p.w * (part + 0.06), p.h * 0.94)
    _paint(p, box, (edge, 0, p.w, p.h) if right else (0, 0, edge, p.h), not p.wide)
    x = p.margin if right else edge + 0.7 * p.margin
    inner = (edge - 0.7 * p.margin if right else p.w - p.margin) - x
    columns = [['when', 'where'], ['details']]
    if p.wide:
        start = p.beside(columns, x, inner, p.h * 0.60, foot - 3 * p.u, [p.ink, p.accent, p.ink, p.ink], low=True,
                         line=p.accent, size=0.9)
    else:
        start = p.flow(['when', 'where', 'details'], x, inner, p.h * 0.60, foot - 4 * p.u, [p.accent, p.ink, p.ink],
                       low=True, gap=2.4)[0] - 3 * p.u
        p.rect(x, start, inner, 0.35 * p.u, p.accent, 'Line')
    p.flow(['kicker', 'title', 'subtitle'], x, inner, p.margin if p.wide else p.margin * 1.4, start - 4 * p.u,
           [p.accent, p.ink, p.ink], gap=3)
    if not p.wide:
        _crosses(p, x + inner)
    p.sign(mix(p.ink, p.page, 0.25), x, width=inner)


DRAW = {'brush': _brush, 'brushleft': lambda p: _brush_side(p, False), 'brushright': lambda p: _brush_side(p, True),
        'snowfall': _snowfall, 'village': _village, 'nativity': _nativity, 'willow': _willow,
        'blossom': _blossom}
