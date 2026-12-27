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
from design_page import Text, mix, _light, _readable

_loaded = {}


def _data(name):
    """A copy, that a template can change"""
    if name not in _loaded:
        _loaded.update((data['id'], data) for data in background_art.load())
    return dict(_loaded[name])


def _background(p, name, colors, **settings):
    """Draws it and returns the free room: (x, y, width, height)"""
    data = _data(name)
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


# ---- Flowers -------------------------------------------------------------------

def _green(p):
    """(leaves, their shade, stems) that are seen on the page"""
    light = _light(p.page)
    if light > 0.45:
        return '#71875d', '#566c49', '#454f36'
    return mix('#9db58a', p.page, 0.12), mix('#7f9a70', p.page, 0.12), mix('#c3cfa8', p.page, 0.15)


def _herbarium(p):
    """A flower from an old book of plants, grown through very large letters"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    _id, _name, font, spacing, _capitals = p.lettering
    foot = p.h - p.margin - 1.5 * p.u
    words = p.words['title'].upper().split() or [' ']
    halves = [' '.join(words[:i]) for i in range(1, len(words))], [' '.join(words[i:]) for i in range(1, len(words))]
    # "de" belongs to the word after it
    first, second = min(zip(*halves), key=lambda pair: max(map(len, pair)) + 4 * (len(pair[0].split()[-1]) < 3),
                        default=(words[0], ''))
    if p.wide:
        inner = p.w * 0.57 - p.margin
        start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * 0.62, foot - 3 * p.u,
                         [p.accent, p.accent, p.ink, p.ink], low=True, size=0.9)
        y = p.margin
        kicker = p.kicker(inner)
        if kicker:
            y = kicker.draw(p.margin, y, p.accent) + 2.4 * p.u
        subtitle = p.subtitle(inner, 3.8, 12 * p.u)
        room = start - 5 * p.u - y - (subtitle.height + subtitle.tail + 3 * p.u if subtitle else 0)
        for text in filter(None, (first, second)):
            part = Text(p, text, font, 34 * p.u, inner, room / (2.25 if second else 1), spacing, 0.1, 'Title')
            y = part.draw(p.margin, y, p.ink) - part.tail + 4.5 * p.u
        if subtitle:
            subtitle.draw(p.margin, y, p.ink)
        across, down, size = p.w * 0.80, p.h * 0.52, min(0.94 * p.h, 0.46 * p.w)
    else:
        inner, center = p.w - 2 * p.margin, p.w / 2
        y = p.margin
        kicker = p.kicker(inner)
        if kicker:
            y = kicker.draw(center, y, p.accent, 'center') + 1.6 * p.u
        one = Text(p, first, font, 48 * p.u, inner, p.h * 0.21, spacing, 0.08, 'Title')
        top = one.draw(center, y, p.ink, 'center') - one.tail
        start = p.beside([['when', 'where'], ['details']], p.margin, inner, p.h * 0.80, foot - 3 * p.u,
                         [p.accent, p.accent, p.ink, p.ink], low=True, size=0.9)
        subtitle = p.subtitle(inner, 3.8, 12 * p.u)
        if subtitle:
            start -= subtitle.height + subtitle.tail + 2.5 * p.u
            subtitle.draw(center, start, p.ink, 'center')
        low = start - 4 * p.u
        if second:
            two = Text(p, second, font, 48 * p.u, inner, p.h * 0.21, spacing, 0.08, 'Title')
            low -= two.height
            two.draw(center, low, p.ink, 'center')
            place = next(i for i, item in enumerate(p.items) if item['name'] == 'Title') + 1
            p.items.insert(place, p.items.pop())            # the title is read in one piece
        reach = min(4 * p.u, 0.2 * one.cap)
        size = min((low - top + (2 if second else 1.2) * reach) / 1.08, 0.98 * p.w)
        across, down = p.w * 0.51, (top + low) / 2 + 0.03 * size
    p.sign(mix(p.ink, p.page, 0.25), width=inner)
    leaves, shade, stem = _green(p)
    petals = p.accent if _light(p.page) > 0.45 else '#d23a68' if _light(p.page) > 0.03 else mix('#d23a68', p.accent, 0.7)
    data = _data('mallow')
    data['layers'] = [dict(data['layers'][1], at=[across / p.w, down / p.h], size=[size / p.u] * 2)]
    colors = {'page': p.page, 'petals': petals, 'deep': mix(petals, '#000000', 0.22), 'veins': mix(petals, '#000000', 0.5),
              'column': mix(petals, '#ffffff', 0.85), 'leaves': leaves, 'shade': shade, 'stem': stem, 'words': p.ink}
    p.items.append({'type': 'background', 'name': 'Flowers', 'x': 0, 'y': 0, 'width': p.w, 'height': p.h, 'color': petals,
                    'data': data, 'settings': {'colors': colors, 'fill': False}})


def _border(p):
    light = _light(p.page) > 0.45
    soft = mix(p.accent, '#ffffff', 0.62)
    leaves = _green(p)
    colors = {'page': p.page, 'blush': soft, 'blush2': mix(p.accent, '#ffffff', 0.48), 'blush3': mix(p.accent, '#ffffff', 0.15),
              'white': '#fffdf7', 'white2': '#e9e2d3', 'cream': '#d2c194', 'peach': mix('#f3b98e', p.accent, 0.15),
              'peach2': mix('#e8a074', p.accent, 0.15), 'peach3': mix('#c9774c', p.accent, 0.15), 'grey': '#9db3a7',
              'grey2': '#869d91', 'twig': '#7d7460' if light else '#b1a78e', 'green': '#93a668', 'leaf': leaves[0],
              'stamens': '#c9a54a', 'words': p.ink}
    x, y, w, h = _background(p, 'bouquet', colors, size=1.0 if p.wide else 1.15)
    _words(p, (x + 2 * p.u, y + 2 * p.u, w - 4 * p.u, h - 4 * p.u), p.ink, p.accent, largest=26)


def _orchard(p):
    dark = _light(p.page) < 0.2
    leaves = ('#4d7a63', '#38604d') if dark else ('#5f9455', '#47773f')
    low = mix(p.page, p.block if not dark else '#5f8fa0', 0.10)
    colors = {'page': p.page, 'low': low, 'petals': '#ffffff',
              'shade': mix('#dfe6e2', p.page, 0.25), 'stamens': '#b99a3c', 'hearts': mix('#a8743a', p.accent, 0.4),
              'wood': '#8a7060' if dark else '#6b4a3c', 'leaves': leaves[0], 'dark': leaves[1], 'words': p.ink}
    x, y, w, h = _background(p, 'orchard', colors, size=0.9 if p.wide else 1.15)
    _words(p, (x, y + 2 * p.u, w, h - 4 * p.u), p.ink, _readable(p.accent, low, 4.5), largest=30, middle=0.42)


# ---- Torn paper ----------------------------------------------------------------

def _torn(p, edge):
    """Paper from edge to the foot of the page, or to its right side if the page is wide, with a torn border"""
    rng, upright = random.Random(11), p.wide
    long = p.h if upright else p.w
    step, points, slow, jump = 0.55 * p.u, [], 0.0, 0.0
    for i in range(int(long / step) + 3):
        at = -step + i * step
        slow = 0.86 * slow + rng.uniform(-0.34, 0.34) * p.u
        wave = 1.7 * sin(at / (13 * p.u) + 0.7) + 1.1 * sin(at / (5.3 * p.u) + 2)
        jump = 0.6 * jump + rng.uniform(0.15, 0.75) * p.u
        points.append((at, wave * p.u + slow, 0.35 * p.u + jump))

    def paper(shift, part, color, name, **more):
        line = [(at, edge + deep - part * rough - shift) for at, deep, rough in points]
        far = (p.w if upright else p.h) + 2 * p.u
        line += [(line[-1][0], far), (line[0][0], far)]
        p.shape([[(b, a) for a, b in line] if upright else line], color, name, **more)
    light = _light(p.page) > 0.4
    paper(0.9 * p.u, 1.0, '#000000', 'Shade', opacity=18)
    paper(0, 1.0, mix(p.page, '#ffffff', 0.55) if light else mix(p.page, '#ffffff', 0.35), 'Paper')
    paper(-0.4 * p.u, 0.0, p.page, 'Paper')


def _on_paper(p, edge):
    foot = p.h - p.margin - 1.5 * p.u
    if p.wide:
        x, inner, top = edge + 5.5 * p.u, p.w - p.margin - edge - 5.5 * p.u, p.margin + 1 * p.u
    else:
        x, inner, top = p.margin, p.w - 2 * p.margin, edge + 6.5 * p.u
    start = p.beside([['when', 'where'], ['details']], x, inner, top + (foot - top) * 0.58, foot - 3 * p.u,
                     [p.accent, p.accent, p.ink, p.ink], low=True, size=0.9)
    fields = ['when', 'where', 'details']
    if any(p.words[field] for field in fields):
        start -= 3 * p.u
        p.rect(x, start, inner, 0.3 * p.u, p.accent, 'Line')
    p.rect(x, top, inner, 0.3 * p.u, p.accent, 'Line')
    top += 3.4 * p.u
    before = len(p.items)
    begin, end = p.flow(['kicker', 'title', 'subtitle'], x + inner / 2, inner, top, start - 3 * p.u, [p.ink, p.accent, p.ink],
                        'center', 2.4, largest=26)
    for item in p.items[before:]:
        item['y'] += max(0, start - 3 * p.u - end) / 2
    p.sign(mix(p.ink, p.page, 0.2), x, width=inner)


def _torn_picture(p):
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    edge = p.w * 0.50 if p.wide else p.h * 0.50
    if p.wide:
        p.picture(0, 0, edge + 4.5 * p.u, p.h)
    else:
        p.picture(0, 0, p.w, edge + 4.5 * p.u)
    _torn(p, edge)
    _on_paper(p, edge)


def _daisies(p):
    edge = p.w * 0.50 if p.wide else p.h * 0.56
    dark = _light(p.page) < 0.2
    sky = mix(p.page, '#5a6a96', 0.5) if dark else mix('#8fc9d3', p.accent, 0.06)
    colors = {'page': sky, 'low': mix(sky, '#ffffff', 0.12 if dark else 0.62), 'far': '#46688a' if dark else '#8db894',
              'middle': '#2f5570' if dark else '#5f9a6b', 'near': '#1f3f52' if dark else '#417c53', 'petals': '#ffffff',
              'hearts': '#f4c430', 'yolk': '#dd9c1c', 'words': p.ink}
    data = _data('meadow')
    if not p.wide:                              # the meadow stands on the paper
        high = min(0.45 * p.h, p.h - edge) / p.u
        heights = {'far': high, 'middle': high - 9, 'near': high - 18}
        data['layers'] = [dict(layer, height=heights[layer['id']]) if layer['kind'] == 'hills' else layer
                          for layer in data['layers']]
    p.items.append({'type': 'background', 'name': 'Background', 'x': 0, 'y': 0, 'width': p.w, 'height': p.h, 'color': sky,
                    'data': data, 'settings': {'colors': colors, 'size': 1.0 if p.wide else 1.2}})
    _torn(p, edge)
    _on_paper(p, edge)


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
        'blossom': _blossom, 'herbarium': _herbarium, 'border': _border, 'orchard': _orchard, 'torn': _torn_picture,
        'daisies': _daisies}
