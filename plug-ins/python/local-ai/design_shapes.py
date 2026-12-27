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

"""Outlines for the templates of "Create with AI": arches, leaves, stars, crowns.

exports: oval, box, arch, ring, leaf, petal, star, cross, church, egg, tooth, crown, flame, cookie,
         stitches
used_by: design_culture.py, design_church.py, design_trade.py, design_family.py
rules:   each gives one list of (x, y), or a list of such lists. Nothing is drawn here. No GIMP import.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

from math import cos, pi, sin


def oval(x, y, across, down=None, start=0.0, end=1.0, steps=72):
    """Around the middle x, y. start and end: a part of it, 0 is on the right and 0.25 at the bottom"""
    down = across if down is None else down
    steps = max(6, round(steps * abs(end - start)))
    return [(x + across * cos(2 * pi * (start + (end - start) * i / steps)),
             y + down * sin(2 * pi * (start + (end - start) * i / steps))) for i in range(steps + 1)]


def box(x, y, w, h):
    return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]


def arch(x, y, w, h):
    """A round one, as in an Orthodox church"""
    half = min(w / 2, h)
    return [(x, y + h)] + oval(x + w / 2, y + half, w / 2, half, 0.5, 1.0) + [(x + w, y + h)]


def ring(x, y, radius, thick):
    """One outline with a hole: out along the circle, and back inside it"""
    return oval(x, y, radius) + oval(x, y, radius - thick)[::-1]


def _turned(points, x, y, turn):
    """points around 0, 0 turned by turn (1 is all the way round) and moved to x, y"""
    c, s = cos(2 * pi * turn), sin(2 * pi * turn)
    return [(x + a * c - b * s, y + a * s + b * c) for a, b in points]


def leaf(x, y, long, wide, turn):
    """It grows out of x, y"""
    side = [(long * i / 12, wide / 2 * sin(pi * (i / 12) ** 0.8)) for i in range(13)]
    return _turned(side + [(a, -b) for a, b in side[::-1]], x, y, turn)


def petal(x, y, long, wide, turn):
    """Like a leaf, but round at the outer end"""
    steps = [1 - (1 - i / 40) ** 2 for i in range(41)]          # closer together at the round end
    side = [(long * i, wide / 2 * max(0.0, sin(pi * i ** 2.2)) ** 0.6) for i in steps]
    return _turned(side + [(a, -b) for a, b in side[::-1]], x, y, turn)


def star(x, y, radius, inner, points, turn=-0.25):
    return [(x + r * cos(2 * pi * (turn + i / points / 2)), y + r * sin(2 * pi * (turn + i / points / 2)))
            for i in range(points * 2) for r in [radius if i % 2 == 0 else inner]]


def cross(x, y, size):
    """With arms that get wider, as on Byzantine work. size: from the middle to an end"""
    t, e = size * 0.12, size * 0.34
    arm = [(t, -t), (size, -e), (size, e), (t, t)]
    return [point for i in range(4) for point in _turned(arm, x, y, i / 4)]


def _roof_cross(x, foot, size):
    t = size * 0.09
    return [box(x - t, foot - size, 2 * t, size), box(x - size * 0.32, foot - size * 0.72, size * 0.64, 2 * t)]


def _eaves(x, y, half, high, top):
    """A steep roof that swings out at its foot. top: half its width at the upper end"""
    curve = [(1.0, 0.0), (0.80, 0.07), (0.62, 0.20), (0.44, 0.42), (0.24, 0.72), (0.0, 1.0)]
    side = [(top + (half - top) * a, high * b) for a, b in curve]
    return [(x - a, y - b) for a, b in side] + [(x + a, y - b) for a, b in side[::-1]]


def church(x, foot, w, h):
    """The outline of a church with three towers and steep roofs, as in northern Moldavia. Several outlines."""
    middle, lines = x + w / 2, []
    wall, roof = h * 0.25, h * 0.20
    lines.append(box(x + w * 0.09, foot - wall, w * 0.82, wall))
    lines.append(_eaves(middle, foot - wall, w * 0.5, roof, w * 0.30))
    for part, wide, drum, high, sign in ((0.5, 0.17, 0.21, 0.24, 0.10), (0.235, 0.11, 0.12, 0.17, 0.075),
                                         (0.765, 0.11, 0.12, 0.17, 0.075)):
        cx, half, base = x + w * part, w * wide / 2, foot - wall - roof + h * 0.03
        lines.append(box(cx - half * 1.22, base - h * 0.03, half * 2.44, h * 0.08))
        lines.append(box(cx - half, base - h * drum, 2 * half, h * drum + 1))
        lines.append(_eaves(cx, base - h * drum + 1, half * 1.5, h * high, w * 0.004))
        lines += _roof_cross(cx, base - h * (drum + high) + h * 0.012, h * sign)
    return lines


def egg(x, y, w, h):
    """In the box x, y, w, h, with the pointed end up"""
    points = oval(0, 0, 1)
    return [(x + w / 2 + w / 2 * a * (1 + 0.16 * b), y + h * 0.54 + h * (0.46 if b > 0 else 0.54) * b)
            for a, b in points]


def tooth(x, y, w, h, bite):
    """The edge of a stamp around the box x, y, w, h"""
    points = []
    across, down = max(3, round(w / bite / 2)), max(3, round(h / bite / 2))
    for i in range(across):
        points += [(x + w * i / across, y)] + [(a, b) for a, b in oval(x + w * (i + 0.5) / across, y, bite * 0.6,
                                                                      start=0.5, end=0.0, steps=16)]
    for i in range(down):
        points += [(x + w, y + h * i / down)] + oval(x + w, y + h * (i + 0.5) / down, bite * 0.6, start=0.75,
                                                     end=0.25, steps=16)
    for i in range(across):
        points += [(x + w - w * i / across, y + h)] + oval(x + w - w * (i + 0.5) / across, y + h, bite * 0.6,
                                                           start=1.0, end=0.5, steps=16)
    for i in range(down):
        points += [(x, y + h - h * i / down)] + oval(x, y + h - h * (i + 0.5) / down, bite * 0.6, start=0.25,
                                                     end=-0.25, steps=16)
    return points


def crown(x, foot, w):
    """A wedding crown of the Orthodox Church. Several outlines."""
    h = w * 0.62
    lines = [box(x - w / 2, foot - h * 0.24, w, h * 0.24)]
    for i in range(5):
        cx = x - w / 2 + w * (i + 0.5) / 5
        lines.append([(cx - w * 0.1, foot - h * 0.24), (cx - w * 0.07, foot - h * 0.5),
                      (cx, foot - h * (0.62 if i % 2 else 0.74)), (cx + w * 0.07, foot - h * 0.5), (cx + w * 0.1, foot - h * 0.24)])
        if i % 2:
            lines.append(oval(cx, foot - h * 0.68, w * 0.028, steps=20))
    lines.append(cross(x, foot - h * 0.86, w * 0.1))
    return lines


def flame(x, foot, h):
    half = [(0.0, 0.0), (0.13, 0.08), (0.20, 0.22), (0.19, 0.38), (0.12, 0.60), (0.04, 0.84), (0.0, 1.0)]
    return [(x + a * h, foot - b * h) for a, b in half] + [(x - a * h, foot - b * h) for a, b in half[::-1]]


def cookie(x, y, radius, waves=16, deep=0.05):
    """A circle with a wavy edge"""
    count = waves * 10
    return [(x + r * cos(2 * pi * i / count), y + r * sin(2 * pi * i / count)) for i in range(count)
            for r in [radius * (1 - deep + deep * cos(2 * pi * i * waves / count))]]


# Half of a motif of Romanian cross-stitch, mirrored to the right. Letters are the two threads.
_STITCHES = ('....a....', '...aba...', '..ab.ba..', '.ab.a.ba.', 'ab.aba.ba', '.ab.a.ba.', '..ab.ba..', '...aba...',
             '....a....')


def stitches(x, y, long, wide, down=False):
    """A band of embroidery: {'a': outlines, 'b': outlines}. down: it runs down instead of across"""
    rows = len(_STITCHES)
    cell = wide / rows
    count = max(1, round(long / (cell * (rows + 1))))
    step = long / count                                 # whole motifs from edge to edge
    found = {'a': [], 'b': []}

    def put(thread, along, over):
        gap = cell * 0.08
        a, b = (over, along) if down else (along, over)
        found[thread].append(box(x + a + gap, y + b + gap, cell - 2 * gap, cell - 2 * gap))

    for number in range(count):
        start = number * step + (step - rows * cell) / 2
        for row, line in enumerate(_STITCHES):
            for column, thread in enumerate(line):
                if thread != '.':
                    put(thread, start + column * cell, row * cell)
        between = number * step - cell / 2
        if number:
            for over in (3, 4, 5):
                put('b' if over == 4 else 'a', between, over * cell)
    return found
