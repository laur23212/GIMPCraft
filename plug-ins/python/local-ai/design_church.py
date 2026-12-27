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

"""Templates of "Create with AI" for the Orthodox church: feasts, services, talks, pilgrimages.

exports: DRAW
used_by: design_occasions.py
rules:   the same rules as in design_layouts.py. Round arches and Byzantine crosses, nothing Gothic.
         Icons are shown whole where it is possible: no words and no shapes over them.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import design_shapes as ds
from design_page import mix, _light, _readable


def _iconostasis(p):
    """Up to three icons under round arches"""
    dark = min((p.page, p.ink, p.block), key=_light)
    light = max((p.page, p.ink, p.block), key=_light)
    gold = _readable(p.accent, dark, 4.5)
    p.rect(0, 0, p.w, p.h, dark, 'Background')
    (x, y, w, h), place = p.parts(0.56, 0.54)
    left, wide = x + (0 if p.wide else p.margin), w - (1 if p.wide else 2) * p.margin
    top, foot = y + p.margin, y + h - (p.margin if p.wide else 0)
    beam = 3 * p.u
    p.shape([ds.box(left, top + 9 * p.u, wide, beam), ds.box(left, foot - beam, wide, beam),
             ds.cross(left + wide / 2, top + 4 * p.u, 4 * p.u)], gold, 'Shape')
    p.shape([ds.oval(left + wide * (i + 0.5) / 15, top + 9 * p.u + beam / 2, 0.6 * p.u, steps=20) for i in range(15)],
            dark, 'Shape')
    top, foot = top + 9 * p.u + beam + 2 * p.u, foot - beam
    count = max(1, min(3, p.pictures))
    gap, edge = 2.4 * p.u, 1.1 * p.u
    each = (wide - gap * (count - 1)) / count
    arches = []
    for number in range(count):
        size = min(each, (foot - top) * 0.95)
        arches.append((left + number * (each + gap) + (each - size) / 2, size))
    p.shape([ds.arch(a, top, size, foot - top) for a, size in arches], gold, 'Shape')
    for number, (a, size) in enumerate(arches):
        p.cut([ds.arch(a + edge, top + edge, size - 2 * edge, foot - top - edge)], number)
    p.tell(place, gold, light, 'left' if p.wide else 'center')


def _icon(p):
    """One icon with a wide border and a red line, as they are painted"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    if p.wide:
        tall = p.h - 2 * p.margin
        width = tall * 0.78
        x, y = p.w - p.margin - width, p.margin
        place = (p.margin, x - 2.2 * p.margin, p.margin, p.h - p.margin - 1.5 * p.u)
    else:
        tall = p.h * 0.52
        width = min(tall * 0.78, p.w - 2 * p.margin)
        x, y = (p.w - width) / 2, p.margin
        place = (p.margin, p.w - 2 * p.margin, y + tall + 4.5 * p.u, p.h - p.margin - 1.5 * p.u)
    gold, red = '#d9a441', '#9c1f1f'
    p.rect(x + 1.2 * p.u, y + 1.2 * p.u, width, tall, mix(p.page, '#000000', 0.35), 'Shade')
    p.rect(x, y, width, tall, red, 'Shape')
    p.rect(x + 0.9 * p.u, y + 0.9 * p.u, width - 1.8 * p.u, tall - 1.8 * p.u, gold, 'Shape')
    border = 4.6 * p.u
    p.rect(x + border - 0.5 * p.u, y + border - 0.5 * p.u, width - 2 * border + p.u, tall - 2 * border + p.u, red,
           'Shape')
    p.picture(x + border, y + border, width - 2 * border, tall - 2 * border)
    p.tell(place, p.accent, p.ink, 'left' if p.wide else 'center', 26)


def _church(p):
    """The picture is seen through the outline of a church"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    (x, y, w, h), place = p.parts(0.57, 0.52)
    wide = w - 2 * p.margin
    tall = min(h - p.margin * (2 if p.wide else 1), wide * 1.15)
    wide = min(wide, tall * 1.02)
    foot = h - (p.margin if p.wide else 0)
    left = x + (w - wide) / 2
    p.cut(ds.church(left, foot, wide, tall))
    p.shape([ds.box(x + (0 if p.wide else p.margin), foot, w - (1 if p.wide else 2) * p.margin, 0.9 * p.u)], p.accent,
            'Line')
    p.tell(place, p.accent, p.ink, 'left' if p.wide else 'center')


def _candles(p):
    """Thin candles, as they burn in front of the icons"""
    dark = min((p.page, p.ink, p.block), key=_light)
    light = max((p.page, p.ink, p.block), key=_light)
    glow = _readable(p.accent, dark, 6)
    wax, tip = '#e8c98a', '#fff3cf'
    p.rect(0, 0, p.w, p.h, dark, 'Background')
    (x, y, w, h), place = p.parts(0.6, 0.5)
    r = min(w * 0.3, h * 0.29)
    cx, cy = x + w / 2, y + p.margin + r
    p.ellipse(cx - r - 0.9 * p.u, cy - r - 0.9 * p.u, 2 * r + 1.8 * p.u, 2 * r + 1.8 * p.u, glow)
    p.picture(cx - r, cy - r, 2 * r, 2 * r, 'circle')
    foot = y + h - (p.margin if p.wide else 0)
    room = foot - (cy + r) - 2 * p.u
    count = 13
    candles, flames, cores = [], [], []
    across = w - (3 if p.wide else 2) * p.margin
    for i in range(count):
        a = cx - across / 2 + across * (i + 0.5) / count
        out = abs(i - count // 2) / (count // 2)
        # They have burned for different times. At the sides there is room beside the round picture.
        high = room * (0.52, 0.86, 0.68, 0.94, 0.60, 0.80, 0.48, 0.90, 0.66, 0.97, 0.56, 0.78, 0.62)[i]
        high *= 1 + 0.75 * (out > 0.8)
        size, beside = 6.4 * p.u, abs(a - cx)
        near = beside < r + 2.5 * p.u
        end = cy + max(0, r * r - beside * beside) ** 0.5 + 2.5 * p.u if near else y + p.margin
        high = min(high, foot - end - size * 0.6)               # a flame does not touch the picture
        candles.append(ds.box(a - 0.7 * p.u, foot - high + size * 0.6, 1.4 * p.u, high - size * 0.6))
        flames.append(ds.flame(a, foot - high + size * 0.5, size))
        cores.append(ds.flame(a, foot - high + size * 0.45, size * 0.55))
    p.shape(candles, wax, 'Candles')
    p.shape(flames, glow, 'Candles')
    p.shape(cores, tip, 'Candles')
    p.rect(x + (0 if p.wide else p.margin), foot, w - (1 if p.wide else 2) * p.margin, 1.1 * p.u, glow, 'Line')
    p.tell(place, glow, light, 'left' if p.wide else 'center')


def _headpiece(p):
    """An ornament above the text, as in old Romanian church books"""
    p.rect(0, 0, p.w, p.h, p.page, 'Background')
    line, pad = 0.6 * p.u, p.margin
    x, w = pad, p.w - 2 * pad
    band = 13 * p.u
    count = max(3, round(w / band))
    each = w / count
    p.rect(x, pad, w, band, p.accent, 'Ornament')
    p.rect(x + line, pad + line, w - 2 * line, band - 2 * line, p.page, 'Ornament')
    r, middle = min(each, band - 4 * line) / 2, pad + band / 2
    rings, inside = [], []
    for i in range(count):
        a = x + each * (i + 0.5)
        rings.append(ds.ring(a, middle, r * 0.96, r * 0.13))
        if i % 2 == 0:
            inside.append(ds.cross(a, middle, r * 0.68))
        else:
            inside += [ds.leaf(a, middle, r * 0.72, r * 0.42, k / 8) for k in range(8)]
        if i:
            a -= each / 2
            for up in (-1, 1):
                inside.append([(a, middle + up * r * 0.28), (a + r * 0.2, middle + up * r * 0.62),
                               (a, middle + up * r * 0.96), (a - r * 0.2, middle + up * r * 0.62)])
    p.shape(rings, p.ink, 'Ornament')
    p.shape(inside, p.accent, 'Ornament')
    top, foot = pad + band + 5 * p.u, p.h - pad - 1.5 * p.u
    if p.wide:
        side = p.w * 0.32
        p.picture(x, top, side, foot - top)
        p.tell((x + side + 5 * p.u, w - side - 5 * p.u, top, foot), p.accent, p.ink)
        return
    tall = (foot - top) * 0.42
    head = p.flow(['kicker', 'title', 'subtitle'], p.w / 2, w, top, top + (foot - top) * 0.36,
                  [p.accent, p.ink, p.ink], 'center', largest=26)[1]
    start = p.flow(['when', 'where', 'details'], p.w / 2, w, top + (foot - top) * 0.72, foot,
                   [p.accent, p.ink, p.ink], 'center', 1.8, low=True)[0]
    tall = start - head - 8 * p.u
    width = min(w, tall * 1.5)
    p.picture((p.w - width) / 2, head + 4 * p.u, width, tall)
    p.sign(mix(p.ink, p.page, 0.25), p.w / 2, 'center')


def _halo(p):
    """The picture in a ring of gold with rays, on a deep color. For the feast of a saint"""
    p.rect(0, 0, p.w, p.h, p.block, 'Background')
    (x, y, w, h), place = p.parts(0.57, 0.52)
    r = min(w * 0.33, (h - p.margin) * 0.36)
    cx, cy = x + w / 2, y + (h + (0 if p.wide else p.margin)) / 2
    glow = p.on_block
    rays = []
    for i in range(48):
        long = r * (1.34 if i % 2 else 1.24)
        a = ds.oval(cx, cy, long, steps=288)[i * 6]
        b, c = ds.oval(cx, cy, r * 1.09, steps=288)[i * 6 - 1], ds.oval(cx, cy, r * 1.09, steps=288)[i * 6 + 1]
        rays.append([b, a, c])
    p.shape(rays, glow, 'Rays')
    p.ellipse(cx - r * 1.06, cy - r * 1.06, r * 2.12, r * 2.12, glow, 'Shape')
    p.picture(cx - r, cy - r, 2 * r, 2 * r, 'circle')
    p.tell(place, p.on_block, p.on_block, 'left' if p.wide else 'center', soft=p.on_block_soft)


DRAW = {'iconostasis': _iconostasis, 'icon': _icon, 'church': _church, 'candles': _candles, 'headpiece': _headpiece,
        'halo': _halo}
