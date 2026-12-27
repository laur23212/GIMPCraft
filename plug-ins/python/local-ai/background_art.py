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

"""Backgrounds that fit every page: a JSON file says what is on them, this lays it out.

exports: ART, load, read, settings_of, arrange, room, stroke, apart, oval, shape, to_svg, path_data, BackgroundError
used_by: design_builder.py, design_layouts.py, background_window.py, test-background-art.py
rules:   no GIMP import. All sizes in the files are hundredths of the short side of the page, so a card and
         a banner get elements that look equally large, and a long page gets more of them. The same settings
         and page always give the same result. Files can come from anybody: read() checks everything.
         backgrounds/README.md describes the files, keep it in step.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import json
import os
import random
import re
from math import cos, hypot, pi, sin

HERE = os.path.dirname(os.path.abspath(__file__))
SLIDERS = {'amount': (0.0, 2.0, 1.0), 'size': (0.5, 2.0, 1.0), 'free': (0.0, 1.0, 0.5)}
MOST = 700              # elements of one layer
K = 0.5522847           # a quarter of a circle as a curve


class BackgroundError(Exception):
    """Something in a file that cannot be used"""


# ---- Paths ------------------------------------------------------------------
# A path is a list of ('M', x, y), ('L', x, y), ('C', x1, y1, x2, y2, x, y) and ('Z',)

def _moved(path, x=0.0, y=0.0, size=1.0, turn=0.0, flip=False):
    a, result = 2 * pi * turn, []
    co, si, mirror = cos(a) * size, sin(a) * size, -1 if flip else 1
    for step in path:
        points = step[1:]
        new = [step[0]]
        for i in range(0, len(points), 2):
            px, py = points[i] * mirror, points[i + 1]
            new += [x + px * co - py * si, y + px * si + py * co]
        result.append(tuple(new))
    return result


def _line(*points):
    return [('M',) + points[0]] + [('L',) + point for point in points[1:]]


def shape(*points):
    return _line(*points) + [('Z',)]


def oval(x, y, a, b=None):
    b = a if b is None else b
    return [('M', x + a, y), ('C', x + a, y + K * b, x + K * a, y + b, x, y + b),
            ('C', x - K * a, y + b, x - a, y + K * b, x - a, y), ('C', x - a, y - K * b, x - K * a, y - b, x, y - b),
            ('C', x + K * a, y - b, x + a, y - K * b, x + a, y), ('Z',)]


def _leaf(x, y, long, wide, turn):
    return _moved([('M', 0, 0), ('C', long * 0.3, -wide * 0.75, long * 0.75, -wide * 0.6, long, 0),
                   ('C', long * 0.75, wide * 0.6, long * 0.3, wide * 0.75, 0, 0), ('Z',)], x, y, turn=turn)


def _smooth(points):
    """A curve through the points"""
    path = [('M',) + points[0]]
    for i in range(len(points) - 1):
        before, one = points[max(0, i - 1)], points[i]
        two, after = points[i + 1], points[min(len(points) - 1, i + 2)]
        path.append(('C', one[0] + (two[0] - before[0]) / 6, one[1] + (two[1] - before[1]) / 6,
                     two[0] - (after[0] - one[0]) / 6, two[1] - (after[1] - one[1]) / 6, two[0], two[1]))
    return path


def path_data(path, digits=2):
    return ' '.join(step[0] + ' '.join('%.*f' % (digits, value) for value in step[1:]) for step in path)


# ---- What can be on a background ---------------------------------------------
# Each gives parts (number of its color, width of the line or 0 to fill it, path). A shape of 'scatter' has a
# radius of 1 around 0, 0. One that stands has its foot at 0, 0 and is 1 high.

def _six(*arms):
    path = []
    for i in range(6):
        for arm in arms:
            path += _moved(arm, turn=i / 6)
    return path


def _twigs(where, long, angle=1 / 6):
    path = []
    for at, size in zip(where, long):
        for side in (-1, 1):
            path += _line((at, 0), (at + size * cos(2 * pi * angle), side * size * sin(2 * pi * angle)))
    return path


def _flake(rng):
    return [(0, 0.075, _six(_line((0, 0), (0.96, 0)) + _twigs((0.45, 0.70), (0.30, 0.22))))]


def _flake_diamond(rng):
    ring = []
    for i in range(6):
        a, b, c = 2 * pi * i / 6, 2 * pi * (i + 0.5) / 6, 2 * pi * (i + 1) / 6
        ring += _line((0.55 * cos(a), 0.55 * sin(a)), (0.33 * cos(b), 0.33 * sin(b)), (0.55 * cos(c), 0.55 * sin(c)))
    dots = []
    for i in range(6):
        a = 2 * pi * (i + 0.5) / 6
        dots += oval(0.66 * cos(a), 0.66 * sin(a), 0.06)
    return [(0, 0.075, _six(_line((0, 0), (0.96, 0)) + _twigs((0.72,), (0.24,))) + ring), (0, 0, dots)]


def _flake_fine(rng):
    tips = _six(_moved(shape((0, 0), (0.07, -0.05), (0.14, 0), (0.07, 0.05)), 0.86))
    return [(0, 0.028, _six(_line((0, 0), (0.88, 0)) + _twigs((0.22, 0.38, 0.54, 0.70), (0.20, 0.27, 0.22, 0.14)))),
            (0, 0, tips)]


def _flake_fern(rng):
    """Leaves in place of lines. One line goes around all of it, so that nothing overlaps."""
    side = [(0.16, 0.035)]
    for at, size in ((0.27, 0.27), (0.47, 0.25), (0.66, 0.17)):
        a, b = size * 0.66, size * 0.74
        side += [(at, 0.036), (at + a * 0.30, b * 0.62), (at + a, b), (at + a * 0.86, b * 0.42), (at + 0.10, 0.032)]
    side += [(0.88, 0.055), (1.0, 0.0)]
    outline = []
    for i in range(6):
        turn = 2 * pi * i / 6
        for x, y in [(x, -y) for x, y in side] + side[-2::-1]:
            outline.append((x * cos(turn) - y * sin(turn), x * sin(turn) + y * cos(turn)))
    return [(0, 0, shape(*outline))]


def _dot(rng):
    return [(0, 0, oval(0, 0, 1))]


def _star_points(tips, inner, turn=0.0):
    return shape(*[(cos(2 * pi * (i / tips / 2 + turn)) * (inner if i % 2 else 1),
                     sin(2 * pi * (i / tips / 2 + turn)) * (inner if i % 2 else 1)) for i in range(2 * tips)])


def _spark(rng):
    path = [('M', 1, 0)]
    for i in range(4):
        a = 2 * pi * (i + 1) / 4
        b = a - pi / 4
        path.append(('C', 0.13 * cos(b), 0.13 * sin(b), 0.13 * cos(b), 0.13 * sin(b), cos(a), sin(a)))
    return [(0, 0, path + [('Z',)])]


def _blossom(rng):
    petals, turn = [], rng.random()
    for i in range(5):
        petals += _moved([('M', 0.12, 0), ('C', 0.30, -0.52, 0.86, -0.50, 0.94, -0.14), ('L', 0.84, 0),
                          ('L', 0.94, 0.14), ('C', 0.86, 0.50, 0.30, 0.52, 0.12, 0), ('Z',)], turn=turn + i / 5)
    hairs, ends = [], []
    for i in range(7):
        a = 2 * pi * (i / 7 + 0.05)
        hairs += _line((0, 0), (0.34 * cos(a), 0.34 * sin(a)))
        ends += oval(0.36 * cos(a), 0.36 * sin(a), 0.045)
    return [(0, 0, petals), (1, 0.03, hairs), (1, 0, ends)]


def _petal(rng):
    return [(0, 0, _moved([('M', -1, 0), ('C', -0.4, -0.9, 0.7, -0.7, 0.9, -0.2), ('L', 0.7, 0), ('L', 0.9, 0.2),
                           ('C', 0.7, 0.7, -0.4, 0.9, -1, 0), ('Z',)]))]


def _swallow(rng):
    return [(0, 0, [('M', 0, 0.10), ('C', -0.25, -0.35, -0.65, -0.45, -1, -0.30), ('C', -0.62, -0.30, -0.36, -0.10, -0.20, 0.16),
                    ('L', -0.42, 0.52), ('L', -0.06, 0.32), ('L', 0.02, 0.58), ('L', 0.12, 0.24),
                    ('C', 0.40, 0.02, 0.62, -0.26, 0.92, -0.42), ('C', 0.55, -0.44, 0.24, -0.26, 0.10, 0.02), ('Z',)])]


def _cloud(rng):
    return [(0, 0, [('M', -1, 0.22), ('C', -0.96, 0.02, -0.72, -0.04, -0.58, 0.02), ('C', -0.52, -0.30, -0.14, -0.40, 0.04, -0.16),
                    ('C', 0.20, -0.32, 0.50, -0.22, 0.52, 0.02), ('C', 0.72, -0.04, 0.96, 0.04, 1, 0.22), ('Z',)])]


def _fir(rng):
    steps, side = 5, []
    for i in range(steps):
        top, foot = i / steps, (i + 1) / steps
        out = 0.07 + 0.25 * foot
        side += [(out, 0.94 * foot + 0.02), (out * 0.52, 0.94 * foot - 0.02)]
    right = [(x, y - 1) for x, y in side[:-1]]
    trunk = [(0.035, -0.04), (0.035, 0)]
    half = [(0, -1)] + right + trunk
    return [(0, 0, shape(*(half + [(-x, y) for x, y in half[:0:-1]])))]


def _fir_plain(rng):
    """Two halves, one in the shade"""
    lit = [('M', 0, -1), ('C', 0.06, -0.72, 0.16, -0.36, 0.24, -0.09), ('C', 0.16, -0.05, 0.08, -0.04, 0, -0.04), ('Z',)]
    return [(1, 0.035, _line((0, -0.10), (0, 0))), (0, 0, _moved(lit, flip=True)), (1, 0, lit)]


def _tree(rng):
    twigs = _line((0, 0), (0, -0.66)) + _line((0, -0.30), (0.13, -0.50)) + _line((0, -0.38), (-0.12, -0.58))
    return [(0, 0, oval(0, -0.64, 0.27, 0.36)), (1, 0.025, twigs)]


def _bare(rng):
    """A tree in winter"""
    lines = []

    def grow(x, y, angle, long, left):
        a, b = x + long * cos(angle), y + long * sin(angle)
        lines.append((left, _line((x, y), (a, b))))
        if left:
            for turn in ((-0.45, 0.42) if left % 2 else (-0.38, 0.08, 0.5)):
                grow(a, b, angle + turn + rng.uniform(-0.12, 0.12), long * rng.uniform(0.62, 0.76), left - 1)
    grow(0, 0, -pi / 2, 0.31, 4)
    parts = []
    for left, width in ((4, 0.05), (3, 0.032), (2, 0.021), (1, 0.013), (0, 0.009)):
        parts.append((0, width, [step for number, line in lines if number == left for step in line]))
    return parts


def _house(rng):
    """Walls, roof, light"""
    w, wall = rng.uniform(0.62, 0.80), 0.50
    side = rng.random() < 0.5
    chimney = 0.18 * (1 if side else -1)
    walls = shape((-w / 2, 0), (-w / 2, -wall), (w / 2, -wall), (w / 2, 0))
    roof = shape((-w / 2 - 0.08, -wall + 0.03), (-w * 0.26, -0.92), (w * 0.26, -0.92), (w / 2 + 0.08, -wall + 0.03))
    windows = []
    for i in (-1, 1):
        x = i * w * 0.24
        windows += shape((x - 0.06, -0.18), (x - 0.06, -0.36), (x + 0.06, -0.36), (x + 0.06, -0.18))
    return [(0, 0, shape((chimney - 0.045, -0.8), (chimney - 0.045, -1), (chimney + 0.045, -1), (chimney + 0.045, -0.8))),
            (0, 0, walls), (1, 0, roof), (2, 0, windows)]


def _church(rng):
    """A wooden church of Maramureș: walls, shingles, light. The slim tower is most of it."""
    cross = _line((0, -1.0), (0, -0.90)) + _line((-0.028, -0.97), (0.028, -0.97))
    tower = shape((-0.075, -0.34), (-0.075, -0.56), (0.075, -0.56), (0.075, -0.34))
    walls = shape((-0.27, 0), (-0.27, -0.17), (0.30, -0.17), (0.30, 0))
    roof = [('M', -0.36, -0.13), ('C', -0.24, -0.17, -0.18, -0.28, -0.14, -0.38), ('L', 0.20, -0.38),
            ('C', 0.25, -0.28, 0.30, -0.17, 0.39, -0.13), ('Z',)]
    spire = [('M', -0.125, -0.54), ('C', -0.07, -0.58, -0.03, -0.74, 0, -0.91), ('C', 0.03, -0.74, 0.07, -0.58, 0.125, -0.54),
             ('Z',)]
    light = []
    for x in (-0.15, 0.02, 0.18):
        light += [('M', x - 0.022, -0.04), ('L', x - 0.022, -0.09), ('C', x - 0.022, -0.125, x + 0.022, -0.125, x + 0.022, -0.09),
                  ('L', x + 0.022, -0.04), ('Z',)]
    light += shape((-0.025, -0.42), (-0.025, -0.50), (0.025, -0.50), (0.025, -0.42))
    return [(1, 0.013, cross), (0, 0, walls), (0, 0, tower), (1, 0, roof), (1, 0, spire), (2, 0, light)]


def _along(bend, count, first=0.12, last=1.0):
    """Points of a bent twig from 0, 0 to about 1, 0, with the direction there"""
    for i in range(count):
        t = first + (last - first) * i / max(1, count - 1)
        yield t, bend * sin(pi * t) * -1, -bend * pi * cos(pi * t) / (2 * pi)


def _twig(bend):
    return _smooth([(0.0, 0.0)] + [(x, y) for x, y, _turn in _along(bend, 6)])


def _berries(rng):
    stems, red, shine, leaves = _twig(0.10), [], [], []
    for number, (x, y, turn) in enumerate(_along(0.10, 6, 0.30)):
        side = 1 if number % 2 else -1
        long = 0.21 - 0.02 * number
        a, b = x + long * 0.8, y + side * long
        stems += [('M', x, y), ('C', x + long * 0.4, y + side * long * 0.1, a, y + side * long * 0.5, a, b)]
        red += oval(a, b, 0.062)
        shine += oval(a - 0.02, b - 0.024, 0.014)
        if number % 2 == 0 and number < 5:
            leaves += _leaf(x, y, 0.17, 0.085, turn - side * 0.17)
    return [(1, 0.018, stems), (2, 0, leaves), (0, 0, red), (3, 0, shine)]


def _leafy(rng):
    leaves = []
    for number, (x, y, turn) in enumerate(_along(0.08, 9, 0.16)):
        long = 0.34 - 0.022 * number
        for side in (-1, 1):
            leaves += _leaf(x, y, long, long * 0.30, turn + side * 0.13)
    leaves += _leaf(0.98, 0, 0.16, 0.05, 0.0)
    return [(0, 0, leaves), (1, 0.010, _twig(0.08))]


def _willow(rng):
    """The twigs that Romanians carry on Palm Sunday"""
    buds, caps = [], []
    for number, (x, y, turn) in enumerate(_along(0.07, 10, 0.16, 0.98)):
        side = 1 if number % 2 else -1
        bud = _moved(oval(0.055, 0, 0.056, 0.030), x, y + side * 0.012, turn=turn + side * 0.09)
        buds += bud
        caps += _moved(oval(0.006, 0, 0.018, 0.020), x, y + side * 0.012, turn=turn + side * 0.09)
    return [(1, 0.014, _twig(0.07)), (0, 0, buds), (1, 0, caps)]


def _bough(rng):
    """A flowering branch"""
    parts = [(2, 0.022, _twig(0.09) + _line((0.42, -0.085), (0.62, -0.25)) + _line((0.60, -0.085), (0.80, 0.07)))]
    for x, y, size in ((0.30, -0.11, 0.095), (0.48, -0.06, 0.12), (0.63, -0.26, 0.10), (0.72, -0.08, 0.085),
                       (0.82, 0.08, 0.11), (0.99, -0.02, 0.095)):
        for color, width, path in _blossom(rng):
            parts.append((color, width * size, _moved(path, x, y, size)))
    buds = []
    for x, y in ((0.55, -0.165), (0.71, 0.005), (0.20, -0.06), (0.90, -0.045)):
        buds += oval(x, y, 0.022, 0.026)
    parts.append((0, 0, buds))
    return parts


def _star(rng):
    """The star of the Nativity, with a long lower ray"""
    rays = _star_points(8, 0.36)
    lower = shape((-0.17, 0.2), (0.17, 0.2), (0, 2.3))
    return [(0, 0, lower), (0, 0, rays), (1, 0, oval(0, 0, 0.24))]


def _fir_twig(rng):
    needles = []
    for x, y, turn in _along(0.06, 22, 0.08):
        long = 0.20 * (1.05 - 0.62 * x)
        for side in (-1, 1):
            a = 2 * pi * (turn + side * 0.12)
            needles += _line((x, y), (x + long * cos(a), y + long * sin(a)))
    return [(0, 0.016, needles), (1, 0.018, _twig(0.06))]


def _plum(rng):
    """A white blossom from the front: light petals, the ones behind them, stamens, their ends"""
    turn, back, front = rng.random(), [], []
    for i in range(5):
        petal = [('M', 0.06, 0), ('C', 0.18, -0.42, 0.52, -0.60, 0.80, -0.42), ('C', 0.98, -0.30, 1.0, -0.08, 0.90, 0.02),
                 ('C', 1.0, 0.12, 0.95, 0.34, 0.78, 0.43), ('C', 0.50, 0.58, 0.18, 0.40, 0.06, 0), ('Z',)]
        size = rng.uniform(0.92, 1.04)
        (back if i in (1, 3) else front).extend(_moved(petal, size=size, turn=turn + i / 5 + rng.uniform(-0.012, 0.012)))
    folds, hairs, ends = [], [], []
    for i in range(5):
        for side in (-0.022, 0.024):
            a = 2 * pi * (turn + i / 5 + side)
            folds += _line((0.30 * cos(a), 0.30 * sin(a)), (0.62 * cos(a * 1.0), 0.62 * sin(a)))
    for i in range(13):
        a, long = 2 * pi * (i / 13 + rng.uniform(-0.015, 0.015)), rng.uniform(0.28, 0.46)
        hairs += _line((0, 0), (long * cos(a), long * sin(a)))
        ends += oval(long * cos(a), long * sin(a), 0.036)
    return [(1, 0, back), (0, 0, front), (1, 0.022, folds), (2, 0.020, hairs), (2, 0, ends), (3, 0, oval(0, 0, 0.10))]


def _half_leaf(x, y, long, wide, turn):
    """The side of a leaf that is in the shade"""
    return _moved([('M', 0, 0), ('C', long * 0.3, wide * 0.75, long * 0.75, wide * 0.6, long, 0),
                   ('C', long * 0.66, wide * 0.06, long * 0.33, wide * 0.08, 0, 0), ('Z',)], x, y, turn=turn)


def _orchard(rng):
    """A long branch with white blossoms and leaves, from 0, 0 to 1, 0.
    Petals, petals behind, stamens, heart, wood, leaves, their shade"""
    bend = rng.uniform(0.02, 0.05)
    wood = _smooth([(-0.04, 0.0)] + [(x, y + rng.uniform(-0.006, 0.006)) for x, y, _turn in _along(bend, 7)])
    leaves, shade, side, thin = [], [], rng.choice((-1, 1)), []
    for x, y, turn in _along(bend, 9, 0.05, 1.0):
        side = -side
        long, angle = rng.uniform(0.10, 0.15), turn + side * rng.uniform(0.05, 0.13)
        leaves += _leaf(x, y, long, long * 0.42, angle)
        shade += _half_leaf(x, y, long, long * 0.42, angle)
    parts = [(4, 0.012, wood)]
    blossoms = []
    for number, (x, y, _turn) in enumerate(_along(bend, 7, 0.08, 0.94)):
        up = (-1 if number % 2 else 1) * rng.uniform(0.028, 0.075)
        blossoms.append((x + rng.uniform(-0.02, 0.02), y + up, rng.uniform(0.052, 0.078)))
        thin += _line((x, y), blossoms[-1][:2])
    parts += [(4, 0.006, thin), (5, 0, leaves), (6, 0, shade)]
    layers = {}
    for x, y, size in blossoms:
        for order, (color, width, path) in enumerate(_plum(rng)):
            layers.setdefault((order, color, width), []).extend(_moved(path, x, y, size))
    buds = []
    for x, y, _turn in _along(bend, 4, 0.22, 1.03):
        buds += oval(x, y - 0.022, 0.012, 0.015)
    parts += [(0, 0, buds)]
    return parts + [(color, width * 0.065, path) for (_order, color, width), path in sorted(layers.items())]


def _ring(count, r, deep, turn, rng):
    """A round of petals as one outline"""
    path = []
    for i in range(count):
        a, b = 2 * pi * (turn + i / count), 2 * pi * (turn + (i + 1) / count)
        out = r * rng.uniform(1.10, 1.24)
        if not path:
            path.append(('M', (r - deep) * cos(a), (r - deep) * sin(a)))
        c, d = a + (b - a) * 0.12, b - (b - a) * 0.12
        path.append(('C', out * cos(c), out * sin(c), out * cos(d), out * sin(d), (r - deep) * cos(b), (r - deep) * sin(b)))
    return path + [('Z',)]


def _rose(rng):
    """A full flower: light petals, their shade, the heart"""
    parts, turn = [], rng.random()
    for number, (count, r) in enumerate(((7, 0.90), (7, 0.74), (6, 0.58), (5, 0.42), (4, 0.27))):
        parts.append((number % 2, 0, _ring(count, r, 0.07 * r + 0.03, turn, rng)))
        turn += 0.5 / count + rng.uniform(-0.03, 0.03)
    parts.append((2, 0, _ring(3, 0.13, 0.02, turn, rng)))
    return parts


def _tulip(rng):
    """From the side, with its stem to the left: petals, their shade, stem"""
    stem = [('M', -1.5, 0.30), ('C', -1.1, 0.22, -0.8, 0.02, -0.40, 0)]
    cup = [('M', -0.45, 0), ('C', -0.42, -0.52, 0.10, -0.62, 0.62, -0.50), ('C', 0.50, -0.36, 0.60, -0.30, 0.86, -0.22),
           ('C', 0.70, -0.08, 0.74, 0.06, 0.88, 0.20), ('C', 0.62, 0.28, 0.52, 0.38, 0.62, 0.52),
           ('C', 0.10, 0.62, -0.42, 0.50, -0.45, 0), ('Z',)]
    middle = [('M', -0.36, 0.0), ('C', -0.16, -0.36, 0.36, -0.34, 0.80, -0.02), ('C', 0.36, 0.30, -0.16, 0.36, -0.36, 0), ('Z',)]
    folds = _line((-0.10, 0), (0.50, -0.01)) + _line((-0.02, -0.10), (0.36, -0.13)) + _line((-0.02, 0.10), (0.36, 0.11))
    return [(2, 0.10, stem), (0, 0, cup), (1, 0, middle), (0, 0.022, folds)]


def _eucalyptus(rng):
    """Round grey leaves on a twig: leaves, their shade, twig"""
    leaves, shade = [], []
    for number, (x, y, turn) in enumerate(_along(0.10, 6, 0.14, 0.92)):
        for side in (-1, 1):
            long, angle = (0.34 - 0.03 * number) * rng.uniform(0.9, 1.1), turn + side * rng.uniform(0.13, 0.19)
            leaf = [('M', 0, 0), ('C', long * 0.12, -long * 0.42, long * 0.80, -long * 0.46, long, 0),
                    ('C', long * 0.80, long * 0.46, long * 0.12, long * 0.42, 0, 0), ('Z',)]
            half = [('M', 0, 0), ('C', long * 0.12, long * 0.42, long * 0.80, long * 0.46, long, 0), ('Z',)]
            leaves += _moved(leaf, x, y, turn=angle)
            shade += _moved(half, x, y, turn=angle)
    tip = _leaf(0.96, -0.02, 0.22, 0.17, -0.02)
    return [(2, 0.014, _twig(0.10)), (0, 0, leaves + tip), (1, 0, shade)]


def _daisy_head(rng, x=0.0, y=0.0, size=1.0, flat=1.0):
    """(petals, heart, its shade)"""
    petals, count, turn = [], 15, rng.random()
    for i in range(count):
        long = rng.uniform(0.86, 1.04)
        petals += _moved([('M', 0.20, -0.05), ('C', 0.45, -0.17, 0.80, -0.20, long, -0.07), ('C', long + 0.04, 0, long + 0.02, 0.05, long - 0.02, 0.08),
                          ('C', 0.80, 0.19, 0.45, 0.16, 0.20, 0.05), ('Z',)], turn=turn + (i + rng.uniform(-0.2, 0.2)) / count)
    result = []
    for path in (petals, oval(0, 0, 0.27), oval(0.04, 0.05, 0.17)):
        result.append([(step[0],) + tuple(value * size * (flat if k % 2 else 1) + (y if k % 2 else x)
                                          for k, value in enumerate(step[1:])) for step in path])
    return result


def _daisy(rng):
    """It stands: petals, heart, its shade, stem"""
    lean, size = rng.uniform(-0.10, 0.10), rng.uniform(0.15, 0.20)
    stem = [('M', 0, 0), ('C', 0, -0.35, lean * 0.4, -0.6, lean, -0.82)]
    leaves = _leaf(0.0, -0.22, 0.20, 0.05, -0.17) + _leaf(0.01, -0.36, 0.16, 0.045, -0.35)
    petals, heart, shade = _daisy_head(rng, lean, -0.82, size, rng.uniform(0.72, 0.98))
    return [(3, 0.017, stem), (3, 0, leaves), (0, 0, petals), (1, 0, heart), (2, 0, shade)]


def _grass(rng):
    blades = []
    for i in range(5):
        x, lean, high = (i - 2) * 0.07, rng.uniform(-0.24, 0.24), rng.uniform(0.6, 1.0)
        blades += [('M', x - 0.013, 0), ('C', x - 0.01, -high * 0.5, x + lean * 0.4, -high * 0.8, x + lean, -high),
                   ('C', x + lean * 0.4 + 0.02, -high * 0.76, x + 0.02, -high * 0.5, x + 0.016, 0), ('Z',)]
    return [(0, 0, blades)]


def _lobed(x, y, size, turn):
    """A leaf like a hand: (leaf, shaded parts, veins). It begins at x, y."""
    tips = ((-0.36, 0.60), (-0.19, 0.86), (0.0, 1.0), (0.19, 0.86), (0.36, 0.60))
    outline = [(0.0, 0.0)]
    for number, (at, long) in enumerate(tips):
        a = 2 * pi * at
        for off, part in ((-0.075, 0.66), (-0.045, 0.80), (-0.038, 0.86), (-0.018, 0.93), (0, 1.0), (0.018, 0.93), (0.038, 0.86),
                          (0.045, 0.80), (0.075, 0.66)):
            b = a + 2 * pi * off
            outline.append((0.12 + part * long * cos(b) * 0.88, part * long * sin(b) * 0.88))
    outline.append((0.0, 0.0))
    leaf = _smooth(outline) + [('Z',)]
    shade, veins = [], []
    for at, long in tips:
        a = 2 * pi * at
        tip = (0.12 + 0.86 * long * cos(a), 0.86 * long * sin(a))
        side = (0.12 + 0.60 * long * cos(a + 0.36), 0.60 * long * sin(a + 0.36))
        shade += [('M', 0.05, 0), ('C', 0.05 + (side[0] - 0.05) * 0.5, side[1] * 0.5) + side + tip, ('L', 0.05, 0), ('Z',)]
        veins += _line((0.0, 0.0), tip)
        for part in (0.42, 0.64):
            for turned in (-0.42, 0.42):
                foot = (0.12 * part + tip[0] * part * 0.9, tip[1] * part)
                veins += _line(foot, (foot[0] + 0.17 * long * cos(a + turned), foot[1] + 0.17 * long * sin(a + turned)))
    return [_moved(path, x, y, size, turn) for path in (leaf, shade, veins)]


def _mallow_flower(x, y, size, turn, rng):
    """(petals, petals behind, veins, eye, column)"""
    back, front, veins = [], [], []
    for i in range(5):
        petal = [('M', 0.04, 0), ('C', 0.20, -0.30, 0.50, -0.62, 0.86, -0.46), ('C', 1.02, -0.36, 0.98, -0.12, 0.92, -0.02),
                 ('C', 1.03, 0.08, 1.02, 0.34, 0.84, 0.46), ('C', 0.50, 0.60, 0.20, 0.30, 0.04, 0), ('Z',)]
        at, long = turn + i / 5, rng.uniform(0.95, 1.04)
        (back if i in (1, 3) else front).extend(_moved(petal, size=long, turn=at))
        for off, far in ((-0.062, 0.70), (-0.034, 0.80), (0, 0.80), (0.034, 0.80), (0.062, 0.70)):
            a, b = 2 * pi * (at + off * 0.6), 2 * pi * (at + off)
            veins += [('M', 0.12 * cos(a), 0.12 * sin(a)), ('C', 0.35 * cos(a), 0.35 * sin(a), 0.55 * cos(b), 0.55 * sin(b),
                                                           far * cos(b), far * sin(b))]
    eye = _star_points(5, 0.42, turn)
    eye = _moved(eye, size=0.26)
    column = []
    for i in range(9):
        column += oval(0.05 * i * 0.62 + rng.uniform(-0.03, 0.03), -0.05 * i * 0.42 + rng.uniform(-0.05, 0.05), 0.052)
    return [_moved(path, x, y, size) for path in (front, back, veins, eye, column)]


def _mallow(rng):
    """A flowering stem as in an old book of plants, about 1 high around 0, 0.
    Petals, petals behind, veins, column, leaves, their shade, stem"""
    stem = _smooth([(-0.36, 0.52), (-0.25, 0.34), (-0.13, 0.14), (-0.02, -0.04), (0.10, -0.20), (0.22, -0.34), (0.30, -0.45)])
    twigs = (_smooth([(-0.08, 0.06), (-0.17, -0.06), (-0.28, -0.10)]) + _smooth([(0.02, -0.10), (0.13, -0.07), (0.19, 0.01)]) +
             _smooth([(0.17, -0.28), (0.13, -0.34), (0.06, -0.37)]) + _smooth([(-0.24, 0.32), (-0.31, 0.26), (-0.33, 0.20)]) +
             _smooth([(-0.17, 0.21), (-0.07, 0.23), (-0.01, 0.27)]) + _smooth([(0.26, -0.40), (0.33, -0.38), (0.38, -0.35)]))
    leaves, shade, veins = [], [], []
    for x, y, size, turn in ((-0.27, -0.10, 0.29, 0.44), (0.18, 0.0, 0.32, 0.10), (0.07, -0.37, 0.22, 0.56), (0.29, -0.44, 0.22, 0.80),
                             (0.36, -0.36, 0.19, 0.06)):
        for whole, path in zip((leaves, shade, veins), _lobed(x, y, size, turn)):
            whole += path
    buds, cups = [], []
    for x, y, turn in ((-0.335, 0.19, -0.27), (0.0, 0.275, 0.05), (0.32, -0.49, -0.20)):
        buds += _moved(oval(0.030, 0, 0.034, 0.020), x, y, turn=turn)
        cups += _moved([('M', -0.012, 0), ('C', -0.005, -0.034, 0.025, -0.032, 0.050, -0.020), ('L', 0.030, 0), ('L', 0.050, 0.020),
                        ('C', 0.025, 0.032, -0.005, 0.034, -0.012, 0), ('Z',)], x, y, turn=turn)
    parts = [(6, 0.010, twigs), (6, 0.019, stem), (4, 0, leaves), (5, 0, shade), (6, 0.0035, veins), (0, 0, buds), (4, 0, cups)]
    flowers = [_mallow_flower(x, y, size, turn, rng) for x, y, size, turn in ((0.02, -0.13, 0.155, 0.05), (-0.19, 0.29, 0.165, 0.13))]
    for number, (color, width) in enumerate(((1, 0), (0, 0), (2, 0.004), (2, 0), (3, 0))):
        path = [step for flower in flowers for step in flower[(1, 0, 2, 3, 4)[number]]]
        parts.append((color, width, path))
    return parts


ART = {'flake': _flake, 'flake-diamond': _flake_diamond, 'flake-fine': _flake_fine, 'flake-fern': _flake_fern,
       'dot': _dot, 'spark': _spark, 'blossom': _blossom, 'petal': _petal, 'swallow': _swallow, 'cloud': _cloud,
       'fir': _fir, 'fir-plain': _fir_plain, 'tree': _tree, 'bare-tree': _bare, 'house': _house, 'church': _church,
       'berries': _berries, 'leaves': _leafy, 'willow': _willow, 'bough': _bough, 'star': _star, 'fir-twig': _fir_twig,
       'plum': _plum, 'orchard': _orchard, 'rose': _rose, 'tulip': _tulip, 'eucalyptus': _eucalyptus, 'daisy': _daisy,
       'grass': _grass, 'mallow': _mallow}


# ---- Reading the files -------------------------------------------------------

NUMBERS = {'size', 'amount', 'gap', 'opacity', 'height', 'wave', 'length', 'at', 'turn', 'band', 'sink', 'width',
           'spread', 'angle', 'fade', 'inset', 'round', 'reach'}
KINDS = {'gradient', 'scatter', 'hills', 'row', 'place', 'disc', 'border', 'brush', 'rays', 'blocks', 'garland'}
WHERE = {'edges', 'everywhere', 'sky', 'left'}


def _check(value, wanted, what):
    if not wanted:
        raise BackgroundError(what)
    return value


def read(text):
    """The background in a JSON text. Raises BackgroundError if anything is not as it should be."""
    try:
        data = json.loads(text)
    except ValueError as error:
        raise BackgroundError(str(error))
    _check(data, isinstance(data, dict) and data.get('version') == 1, 'version')
    _check(data, isinstance(data.get('id'), str) and re.fullmatch(r'[a-z0-9-]{1,40}', data['id']), 'id')
    _check(data, _is_name(data.get('name')), 'name')
    looks = data.get('looks')
    _check(looks, isinstance(looks, list) and 0 < len(looks) <= 12, 'looks')
    for look in looks:
        _check(look, isinstance(look, dict) and _is_name(look.get('name')) and isinstance(look.get('colors'), dict), 'looks')
        _check(look, set(look['colors']) == set(looks[0]['colors']) and 'words' in look['colors'] and
               'page' in look['colors'], 'colors')
        for color in look['colors'].values():
            _check(color, isinstance(color, str) and re.fullmatch('#[0-9a-fA-F]{6}', color), 'color %r' % (color,))
    colors = set(looks[0]['colors'])
    _check(data, data.get('room') in ('middle', 'sky', 'disc'), 'room')
    _check(data, isinstance(data.get('sliders'), list) and set(data['sliders']) <= set(SLIDERS), 'sliders')
    layers = data.get('layers')
    _check(layers, isinstance(layers, list) and 0 < len(layers) <= 30, 'layers')
    hills = set()
    for layer in layers:
        _check(layer, isinstance(layer, dict) and layer.get('kind') in KINDS and _is_name(layer.get('name')), 'layer')
        kind = layer['kind']
        for key in NUMBERS & set(layer):
            values = layer[key] if isinstance(layer[key], list) else [layer[key]]
            _check(values, 0 < len(values) <= 2 and all(isinstance(v, (int, float)) and not isinstance(v, bool)
                                                        and -400 <= v <= 400 for v in values), '%s: %s' % (kind, key))
        used = layer.get('colors', [])
        _check(used, isinstance(used, list) and (0 < len(used) <= 8 or kind == 'garland') and all(color in colors for color in used),
               '%s: colors' % kind)
        if kind in ('scatter', 'row', 'place'):
            shapes = layer.get('shapes')
            _check(shapes, isinstance(shapes, list) and 0 < len(shapes) <= 12 and all(name in ART for name in shapes),
                   '%s: shapes' % kind)
            _check(layer, isinstance(layer.get('size'), list) and len(layer['size']) == 2 and
                   0.05 <= layer['size'][0] <= layer['size'][1], '%s: size' % kind)
        if kind == 'garland':
            _check(layer, layer.get('edge') in ('top', 'bottom') and isinstance(layer.get('reach'), (int, float)), 'garland: edge')
            things = layer.get('things')
            _check(things, isinstance(things, list) and 0 < len(things) <= 12, 'garland: things')
            for thing in things:
                _check(thing, isinstance(thing, dict) and thing.get('shape') in ART, 'garland: shape')
                used = thing.get('colors')
                _check(used, isinstance(used, list) and 0 < len(used) <= 8 and all(color in colors for color in used), 'garland: colors')
                for key, least in (('size', 0.05), ('at', -100), ('turn', -1)):
                    pair = thing.get(key, [1, 1])
                    _check(pair, isinstance(pair, list) and len(pair) == 2 and all(isinstance(v, (int, float)) and
                           not isinstance(v, bool) and least <= v <= 400 for v in pair) and pair[0] <= pair[1], 'garland: %s' % key)
        if kind == 'scatter':
            _check(layer, layer.get('where') in WHERE and isinstance(layer.get('amount'), (int, float)), 'scatter: where')
        if kind == 'hills':
            hills.add(layer.get('id'))
        if kind == 'row':
            _check(layer, layer.get('on') in hills, 'row: on')
        if kind == 'place':
            _check(layer, isinstance(layer.get('at'), list) and len(layer['at']) == 2, 'place: at')
    return data


def _is_name(value):
    return (isinstance(value, dict) and isinstance(value.get('en'), str) and
            all(isinstance(text, str) and 0 < len(text) <= 60 for text in value.values()))


def load(folders=()):
    """All backgrounds: those of the program, then those the person has put in a folder. Bad files are skipped."""
    result = {}
    for folder in (os.path.join(HERE, 'backgrounds'),) + tuple(folders):
        try:
            names = sorted(name for name in os.listdir(folder) if name.endswith('.json'))
        except OSError:
            continue
        for name in names:
            path = os.path.join(folder, name)
            try:
                if os.path.getsize(path) > 200000:
                    continue
                with open(path, encoding='utf-8') as file:
                    data = read(file.read())
            except (OSError, UnicodeDecodeError, BackgroundError):
                continue
            result.setdefault(data['id'], data)
    return sorted(result.values(), key=lambda data: (data.get('order', 100) if isinstance(data.get('order', 100), int) else 100,
                                                     data['id']))


def settings_of(data, saved=None):
    """{'colors', 'fill', 'amount', 'size', 'free', 'seed'}: what the person can change, checked"""
    saved = saved if isinstance(saved, dict) else {}
    start = data['start'] if isinstance(data.get('start'), dict) else {}     # of a file that a person has saved
    colors = dict(data['looks'][0]['colors'])
    given = saved.get('colors')
    for name, color in (given.items() if isinstance(given, dict) else ()):
        if name in colors and isinstance(color, str) and re.fullmatch('#[0-9a-fA-F]{6}', color):
            colors[name] = color
    result = {'colors': colors, 'seed': saved['seed'] if isinstance(saved.get('seed'), int) else data.get('seed', 1)}
    clear = saved.get('clear')              # [left, top, right, bottom] in parts of the page: nothing falls there
    if (isinstance(clear, (list, tuple)) and len(clear) == 4 and
            all(isinstance(part, (int, float)) and -1 <= part <= 2 for part in clear)):
        result['clear'] = list(clear)
    result['fill'] = saved.get('fill') is not False      # False: without the color of the page, over a picture
    for name, (least, most, usual) in SLIDERS.items():
        value = saved.get(name, start.get(name))
        result[name] = min(most, max(least, value)) if isinstance(value, (int, float)) else usual
    return result


# ---- Laying it out -----------------------------------------------------------

class _Page:
    def __init__(self, data, width, height, settings):
        self.data, self.w, self.h, self.set = data, float(width), float(height), settings
        self.u = min(width, height) / 100
        self.marks, self.placed, self.hills = [], [], {}

    def color(self, layer, number=0):
        names = layer['colors']
        return self.set['colors'][names[min(number, len(names) - 1)]]

    def mark(self, layer, color, path, width=0.0, opacity=None, part='', holes=False):
        if path:
            opacity = layer.get('opacity', 100) if opacity is None else opacity
            self.marks.append({'kind': 'path', 'name': layer['name'], 'color': color, 'path': path, 'width': width,
                               'opacity': opacity if not isinstance(opacity, list) else opacity[0], 'group': id(layer),
                               'part': part, 'holes': holes})

    def draw(self, layer, spots, rng):
        """spots: (shape, x, y, size, turn, flip, first color). Things of the same color become one mark, or every
        thing gets its own marks if the layer says "single", to be moved by hand."""
        together = {}
        for number, (shape, x, y, size, turn, flip, first) in enumerate(spots):
            for order, (color, width, path) in enumerate(ART[shape](rng)):
                value = self.color(layer, color + first)
                moved = _moved(path, x, y, size, turn, flip)
                if layer.get('single'):
                    self.mark(layer, value, moved, width * size, part=number)
                    continue
                # Lines of nearly the same width need only one mark
                width_step = round(width * size / self.u * 5) / 5 * self.u if width else 0
                if width and not width_step:
                    width_step = 0.1 * self.u
                together.setdefault((order if len(layer['colors']) > 1 else bool(width), value, width_step), []).extend(moved)
        for (_order, value, width), path in sorted(together.items(), key=lambda entry: entry[0][0]):
            self.mark(layer, value, path, width)


def _band(page, layer):
    """How far the edge reaches into the page"""
    return min(layer.get('band', 26) * (1.5 - page.set['free']), 40) * page.u


def _depth(page, x, y, band):
    """How deep inside the free middle a point is, 0 or less outside of it"""
    round_ = 18 * page.u
    a, b = abs(x - page.w / 2) - (page.w / 2 - band - round_), abs(y - page.h / 2) - (page.h / 2 - band - round_)
    outside = hypot(max(a, 0), max(b, 0)) + min(max(a, b), 0)
    return round_ - outside


def _ground(page):
    """How high the highest hill is, from the bottom"""
    tops = [layer['height'] for layer in page.data['layers'] if layer['kind'] == 'hills']
    return min(max(tops, default=0) * page.u, page.h * 0.45)


def _scatter(page, layer, rng):
    u, where = page.u, layer['where']
    small, large = (value * u * page.set['size'] for value in layer['size'])
    band, fade = _band(page, layer), layer.get('fade', 0)
    gap = layer.get('gap', 1.1)
    foot = page.h - _ground(page) if where == 'sky' else page.h

    left, top, right, low = page.set.get('clear') or (2, 2, 2, 2)

    def allowed(x, y, r):
        if left * page.w - r < x < right * page.w + r and top * page.h - r < y < low * page.h + r:
            return False
        if where == 'edges':
            depth = _depth(page, x, y, band)
            if fade and 0 < depth < fade * u and r < 2 * u:
                return rng.random() < 0.3 * (1 - depth / (fade * u))
            return depth + 0.5 * r <= 0
        if where == 'left':
            return x + 0.6 * r < band * 1.3 * (0.75 + 0.25 * cos(y / page.h * 9))
        return True

    inside = sum(allowed(rng.random() * page.w, rng.random() * foot, small) for _i in range(600)) / 600
    count = min(MOST, round(inside * page.w * foot / (100 * u * u) * layer['amount'] * page.set['amount']))
    spots, mine = [], []
    for number in range(count):
        r = small + (large - small) * (1 - number / count) ** layer.get('spread', 1.6)
        for _try in range(40):
            x, y = rng.uniform(-0.3 * r, page.w + 0.3 * r), rng.uniform(-0.3 * r, foot + (0.3 * r if foot == page.h else 0))
            if not allowed(x, y, r):
                continue
            if any((x - a) ** 2 + (y - b) ** 2 < (gap * (r + c)) ** 2 for a, b, c in (page.placed if gap else ())):
                continue
            break
        else:
            continue
        turn = rng.uniform(-1, 1) * layer.get('turn', 1)
        spots.append((rng.choice(layer['shapes']), x, y, r, turn, False,
                      number % len(layer['colors']) if layer.get('mix') else 0))
        mine.append((x, y, r))
        if gap:
            page.placed.append((x, y, r))
    page.draw(layer, spots, rng)


def _hill(page, layer, rng):
    u = page.u
    high = min(layer['height'] * u, page.h * 0.45 * layer['height'] * u / max(1e-6, max(
        entry['height'] for entry in page.data['layers'] if entry['kind'] == 'hills') * u))
    wave, length = layer.get('wave', 5) * u, layer.get('length', 90) * u
    a, b, c = rng.random(), rng.random(), rng.uniform(1.7, 2.3)
    sharp = layer.get('round', 1) == 0

    def top(x):
        if sharp:                               # mountains
            total = 0
            for part, step in ((1, 1), (0.45, 2.3), (0.2, 5.1)):
                t = (x / length * step + a * step) % 1
                total += part * (1 - 2 * abs(t - 0.5) * 1.0)
            return page.h - high - wave * (total - 0.8)
        return page.h - high - wave * 0.5 * (sin(2 * pi * (x / length + a)) + 0.4 * sin(2 * pi * (x / length * c + b)))
    step = length / (40 if sharp else 10)
    count = max(4, min(400, round(page.w / step) + 2))
    points = [(-2 * u + (page.w + 4 * u) * i / count, 0) for i in range(count + 1)]
    points = [(x, top(x)) for x, _y in points]
    path = _line(*points) if sharp else _smooth(points)
    page.hills[layer.get('id')] = top
    page.mark(layer, page.color(layer), path + [('L', page.w + 2 * u, page.h + 2 * u), ('L', -2 * u, page.h + 2 * u), ('Z',)])


def _row(page, layer, rng):
    top, u = page.hills[layer['on']], page.u
    small, large = (value * u * page.set['size'] for value in layer['size'])
    gap, sink = layer.get('gap', 0.8), layer.get('sink', 0.04)
    spots, x, number = [], rng.uniform(0, large * gap), 0
    if 'at' in layer:                           # one thing at one place
        x, size = page.w * (layer['at'][0] if isinstance(layer['at'], list) else layer['at']), large
        page.draw(layer, [(layer['shapes'][0], x, top(x) + sink * size, size, 0, False, 0)], rng)
        page.placed.append((x, top(x), size * 0.42))
        return
    amount = max(0.05, page.set['amount'])
    while x < page.w + large * 0.3 and number < MOST:
        size = rng.uniform(small, large)
        busy = any(abs(x - a) < c + size * 0.3 for a, _b, c in page.placed)
        if not busy and page.set['amount']:
            lowest = max(top(x - size * 0.2), top(x + size * 0.2))
            spots.append((rng.choice(layer['shapes']), x, lowest + sink * size, size, 0, rng.random() < 0.5, 0))
        x += size * gap * rng.uniform(0.75, 1.5) / amount
        number += 1
    page.draw(layer, spots, rng)


def _place(page, layer, rng):
    """At a part of the page: [0, 0] is the top left corner, [1, 1] the bottom right one. Or "around" the disc."""
    size = layer['size'][1] * page.u * page.set['size']
    x, y = page.w * layer['at'][0], page.h * layer['at'][1]
    if layer.get('around'):                     # the disc, [1, 0] is its right edge
        a, b, r = _disc_box(page)
        x, y, size = a + r * layer['at'][0], b + r * layer['at'][1], size * r / (36 * page.u)
    page.draw(layer, [(layer['shapes'][0], x, y, size, layer.get('turn', 0), bool(layer.get('flip')), 0)], rng)


def _garland(page, layer, rng):
    """Different things one after the other along an edge, as many as the page needs. Each keeps its colors."""
    u, low, order, x, number = page.u, layer['edge'] == 'bottom', [], None, 0
    gap = layer.get('gap', 1.0) / max(0.25, page.set['amount'])
    while page.set['amount'] and number < 200:
        if not order:                           # all of them before one comes again
            order = list(layer['things'])
            rng.shuffle(order)
        thing = order.pop()
        small, large = (value * u * page.set['size'] for value in thing['size'])
        size, room = rng.uniform(small, large), thing.get('room', 1.0)
        x = rng.uniform(-0.2, 0.3) * size if x is None else x + size * room * gap
        if x > page.w + 0.4 * size:
            break
        deep = rng.uniform(*thing.get('at', [0, 0])) * u * page.set['size']
        turn = rng.uniform(*thing.get('turn', [0, 0]))
        y, number = page.h - deep if low else deep, number + 1
        parts = [(color, width * size, _moved(path, x, y, size, -turn if low else turn))
                 for color, width, path in ART[thing['shape']](rng)]
        if page.set.get('clear'):               # nothing falls on the words, a smaller thing may fit there
            left, top, right, foot = page.set['clear']
            across, down = ([value for _color, _width, path in parts for step in path for value in step[first::2]]
                            for first in (1, 2))
            if (min(across) < right * page.w and max(across) > left * page.w and
                    min(down) < foot * page.h and max(down) > top * page.h):
                x -= 0.5 * size * room * gap
                continue
        for color, width, path in parts:
            names = thing['colors']
            page.mark(layer, page.set['colors'][names[min(color, len(names) - 1)]], path, width, part=number)
        x += size * room * gap


def _disc_box(page, layer=None):
    layer = layer or next((entry for entry in page.data['layers'] if entry['kind'] == 'disc'), {'size': [30, 30]})
    size = layer['size'][1] if isinstance(layer['size'], list) else layer['size']
    r = size * page.u * (0.7 + 0.6 * page.set['free'])
    at = layer.get('at', [0.5, 0.45])
    r = min(r, page.w * 0.47, page.h * 0.47)
    return page.w * at[0], page.h * at[1], r


def _disc(page, layer, rng):
    x, y, r = _disc_box(page, layer)
    if len(layer['colors']) > 1:
        page.mark(layer, page.color(layer, 1), oval(x + 0.05 * r, y + 0.03 * r, r))
    page.mark(layer, page.color(layer), oval(x, y, r))


def _border(page, layer, rng):
    a, width = layer.get('inset', 4) * page.u, layer.get('width', 0.4) * page.u
    page.mark(layer, page.color(layer), shape((a, a), (page.w - a, a), (page.w - a, page.h - a), (a, page.h - a)), width)


def _brush(page, layer, rng):
    """Strokes of a dry brush: many thin strips that do not begin and end together"""
    wide, long = layer.get('width', 30) * page.u, hypot(page.w, page.h)
    x, y = page.w * layer['at'][0], page.h * layer['at'][1]
    part = layer.get('length', 100) / 100
    path = []
    paint, gaps, specks = stroke(rng, long * part, wide, page.u)
    for line in [paint] + gaps + specks:
        path += _moved(shape(*line), x, y, turn=layer.get('angle', 0) / 360)
    page.mark(layer, page.color(layer), path, holes=True)


def stroke(rng, long, wide, u):
    """One dry stroke along x around 0, 0: (the paint with its torn ends, [gaps in it], [specks beside it]).
    The gaps turn the other way round. Nothing crosses."""
    gaps, specks, y, hairs = [], [], -wide / 2, []
    while y < wide / 2:
        thick = min(rng.uniform(0.35, 1.7) * u, wide / 2 - y + 0.01 * u)
        hairs.append((y, y + thick))
        y += thick
    ends = [[], []]
    for side in (0, 1):
        slow = 0.0
        for a, b in hairs:
            out = abs(a + b) / wide
            slow = 0.72 * slow + rng.uniform(0, 0.055) * long
            jump = rng.uniform(0, 0.05) * long + (rng.random() < 0.2) * rng.uniform(0.02, 0.10) * long
            ends[side].append(long / 2 - slow - jump - 0.20 * long * out ** 4)
    outline = []
    for (a, b), end in zip(hairs, ends[1]):         # down the right side, up the left side
        third = (b - a) / 3
        outline += [(end - 0.8 * u, a), (end, a + third), (end - 0.3 * u, b - third)]
    outline.append((outline[-1][0] - u, wide / 2))
    for (a, b), end in zip(hairs[::-1], ends[0][::-1]):
        third = (b - a) / 3
        outline += [(-end + 0.8 * u, b), (-end, b - third), (-end + 0.3 * u, a + third)]
    outline.append((outline[-1][0] + u, -wide / 2))
    for number, (a, b) in enumerate(hairs):
        if number % 2 or b - a < 0.45 * u:
            continue
        middle, deep = (a + b) / 2, (b - a) * 0.30
        for side in (0, 1):
            if rng.random() < 0.75:                 # the paint gets thin before the end
                size = rng.uniform(0.04, 0.20) * long
                near = min(ends[side][max(0, number - 1):number + 2]) - rng.uniform(1.5, 5) * u
                far, sign = near - size, 1 if side else -1
                gap = [(near * sign, middle)]
                steps = max(3, round(size / (2.5 * u)))
                upper = [((near + (far - near) * k / steps) * sign, middle - deep * rng.uniform(0.45, 1)) for k in range(1, steps)]
                lower = [((near + (far - near) * k / steps) * sign, middle + deep * rng.uniform(0.45, 1)) for k in range(1, steps)]
                gap += upper + [(far * sign, middle)] + lower[::-1]
                gaps.append(gap if side else gap[::-1])
            if rng.random() < 0.6:                  # specks
                sign = 1 if side else -1
                x = ends[side][number] + rng.uniform(1.2, 6) * u
                size = rng.uniform(0.6, 3.2) * u
                specks.append([(x * sign, middle), ((x + size * 0.4) * sign, middle - deep), ((x + size) * sign, middle),
                              ((x + size * 0.5) * sign, middle + deep)])
    return outline, gaps, specks


def _rays(page, layer, rng):
    """Circles inside each other around a point"""
    x, y = page.w * layer['at'][0], page.h * layer['at'][1]
    small, large = layer['size']
    count = max(1, len(layer['colors']))
    for i in range(count):
        r = (large - (large - small) * i / count) * page.u
        page.mark(layer, page.color(layer, i), oval(x, y, r))


def _blocks(page, layer, rng):
    """Tiles along two edges: squares, quarters of a circle and arcs"""
    small = layer['size'][0] if isinstance(layer['size'], list) else layer['size']
    cell = small * page.u * page.set['size']
    columns, rows = max(3, round(page.w / cell)), max(3, round(page.h / cell))
    a, b = page.w / columns, page.h / rows
    band = max(1, round(_band(page, layer) / min(a, b)))
    paths = {}
    for row in range(rows):
        for column in range(columns):
            edge = min(columns - 1 - column, rows - 1 - row)
            if edge >= band or rng.random() > (0.95 - 0.28 * edge) * min(1, 0.4 + 0.6 * page.set['amount']):
                continue
            x, y, color = column * a, row * b, rng.randrange(len(layer['colors']))
            kind, turn = rng.choice(('box', 'quarter', 'arc', 'half', 'circle')), rng.randrange(4)
            one = {'box': [('M', -.5, -.5), ('L', .5, -.5), ('L', .5, .5), ('L', -.5, .5), ('Z',)],
                   'quarter': [('M', -.5, -.5), ('C', -.5 + K, -.5, .5, .5 - K, .5, .5), ('L', -.5, .5), ('Z',)],
                   'half': [('M', -.5, .5), ('C', -.5, -.5 - (K - .5) * 0, .5, -.5, .5, .5), ('Z',)],
                   'circle': oval(0, 0, 0.5),
                   'arc': [('M', -.5, -.5), ('C', -.5 + K, -.5, .5, .5 - K, .5, .5), ('L', .1, .5),
                           ('C', .1, .5 - .6 * K, -.5 + .6 * K, -.1, -.5, -.1), ('Z',)]}[kind]
            placed = []
            for step in _moved(one, turn=turn / 4):
                values = list(step[1:])
                for i in range(0, len(values), 2):
                    values[i], values[i + 1] = x + (values[i] + .5) * a, y + (values[i + 1] + .5) * b
                placed.append((step[0],) + tuple(values))
            paths.setdefault(color, []).extend(placed)
    for color, path in sorted(paths.items()):
        page.mark(layer, page.color(layer, color), path)


def _gradient(page, layer, rng):
    page.marks.append({'kind': 'gradient', 'name': layer['name'], 'opacity': 100, 'group': id(layer), 'part': '',
                       'colors': [page.color(layer, i) for i in range(len(layer['colors']))]})


DRAW = {'gradient': _gradient, 'scatter': _scatter, 'hills': _hill, 'row': _row, 'place': _place, 'disc': _disc,
        'border': _border, 'brush': _brush, 'rays': _rays, 'blocks': _blocks, 'garland': _garland}


def arrange(data, width, height, saved=None):
    """What to draw, from the back to the front: {'kind': 'gradient', 'colors'} for the whole page, evenly from the
    top to the bottom, or {'kind': 'path', 'path', 'color', 'width' (0: filled), 'opacity', 'holes'}. Those with the same
    'group' belong to one layer of the file, with the same 'part' to one thing in it."""
    page = _Page(data, width, height, settings_of(data, saved))
    for number, layer in enumerate(data['layers']):
        if layer['kind'] == 'gradient' and not page.set['fill']:
            continue
        # Each layer has its own dice, so that a slider for one does not move the others
        DRAW[layer['kind']](page, layer, random.Random('%d %d' % (page.set['seed'], number)))
    return page.marks


def room(data, width, height, saved=None):
    """Where words can stand: (x, y, width, height)"""
    page = _Page(data, width, height, settings_of(data, saved))
    if data['room'] == 'disc':
        x, y, r = _disc_box(page)
        return x - r * 0.74, y - r * 0.60, r * 1.48, r * 1.20
    if data['room'] == 'sky':
        ground = _ground(page) + max([layer['size'][1] for layer in data['layers'] if layer['kind'] == 'row'] + [0]) \
            * page.u * page.set['size'] * 0.8
        margin = 7 * page.u
        return margin, margin, page.w - 2 * margin, max(page.h * 0.3, page.h - margin - min(ground, page.h * 0.62))
    bands = [_band(page, layer) for layer in data['layers'] if layer.get('where') == 'edges' or layer['kind'] == 'blocks']
    band = max(bands, default=8 * page.u)
    if any(layer['kind'] == 'blocks' for layer in data['layers']):
        return 7 * page.u, 7 * page.u, page.w - band - 10 * page.u, page.h - band - 10 * page.u
    garlands = [layer for layer in data['layers'] if layer['kind'] == 'garland']
    if garlands:
        top, low = (max([layer['reach'] for layer in garlands if layer['edge'] == edge], default=7) * page.u *
                    (page.set['size'] if any(layer['edge'] == edge for layer in garlands) else 1) for edge in ('top', 'bottom'))
        most = page.h * 0.7
        if top + low > most:
            top, low = top * most / (top + low), low * most / (top + low)
        return 8 * page.u, top, page.w - 16 * page.u, page.h - top - low
    band = max(band, 7 * page.u)
    return band, band, page.w - 2 * band, page.h - 2 * band


def _points(path):
    """The closed parts of a path, each as (its steps, [(x, y)], box)"""
    parts, steps, points = [], [], []
    for step in path:
        if step[0] == 'M' and steps:
            parts.append((steps, points))
            steps, points = [], []
        steps.append(step)
        if step[0] == 'C':
            (a, b), (c, d, e, f, g, h) = points[-1], step[1:]
            for i in range(1, 7):
                t, r = i / 6, 1 - i / 6
                points.append((r ** 3 * a + 3 * r * r * t * c + 3 * r * t * t * e + t ** 3 * g,
                               r ** 3 * b + 3 * r * r * t * d + 3 * r * t * t * f + t ** 3 * h))
        elif step[0] != 'Z':
            points.append(step[1:])
    if steps:
        parts.append((steps, points))
    return [(steps, points, (min(x for x, _y in points), min(y for _x, y in points),
                             max(x for x, _y in points), max(y for _x, y in points))) for steps, points in parts]


def _inside(point, line):
    x, y, found = point[0], point[1], False
    for (a, b), (c, d) in zip(line, line[1:] + line[:1]):
        if (b > y) != (d > y) and x < (c - a) * (y - b) / (d - b) + a:
            found = not found
    return found


def _overlap(one, two):
    if one[2][0] >= two[2][2] or two[2][0] >= one[2][2] or one[2][1] >= two[2][3] or two[2][1] >= one[2][3]:
        return False
    if any(_inside(point, two[1]) for point in one[1]) or any(_inside(point, one[1]) for point in two[1]):
        return True

    def side(a, b, c):
        return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    for a, b in zip(one[1], one[1][1:] + one[1][:1]):
        for c, d in zip(two[1], two[1][1:] + two[1][:1]):
            if side(a, b, c) * side(a, b, d) < 0 and side(c, d, a) * side(c, d, b) < 0:
                return True
    return False


def apart(mark):
    """The path of a mark in pieces of which no two parts overlap. The program leaves a hole where parts of the
    same path do."""
    if mark['width'] or mark['holes']:
        return [mark['path']]
    piles = []
    for part in _points(mark['path']):
        for pile in piles:
            if not any(_overlap(part, other) for other in pile):
                pile.append(part)
                break
        else:
            piles.append([part])
    return [[step for part in pile for step in part[0]] for pile in piles]


def to_svg(marks, width, height, scale=1.0):
    """The same as a picture, for previews"""
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %g %g">'
             % (max(1, round(width * scale)), max(1, round(height * scale)), width, height)]
    for number, mark in enumerate(marks):
        if mark['kind'] == 'gradient':
            colors = mark['colors']
            stops = ''.join('<stop offset="%g" stop-color="%s"/>' % (i / max(1, len(colors) - 1), color)
                            for i, color in enumerate(colors))
            lines.append('<linearGradient id="g%d" x1="0" y1="0" x2="0" y2="1">%s</linearGradient>'
                         '<rect width="%g" height="%g" fill="url(#g%d)"/>' % (number, stops, width, height, number))
            continue
        paint = ('fill="none" stroke="%s" stroke-width="%.2f" stroke-linecap="round" stroke-linejoin="round"'
                 % (mark['color'], mark['width']) if mark['width'] else 'fill="%s" fill-rule="nonzero"' % mark['color'])
        lines.append('<path %s opacity="%g" d="%s"/>' % (paint, mark['opacity'] / 100, path_data(mark['path'])))
    return '\n'.join(lines + ['</svg>'])
