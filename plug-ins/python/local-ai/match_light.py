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
"""Gives what an AI has drawn the light and color of the photo around it. Does not use GIMP.

exports: SIZE, correction()
used_by: ai_fill.py
rules:   Around the hole the AI should have left the photo as it was. How much it is off there tells how much it
         is off in the hole as well. What it has drawn in there is not compared with anything.
agent:   claude-opus-5-6 | anthropic | 2026-12-26 | match light | created
"""

import array

SIZE = 64               # of the small pictures. A wrong light is never small
LIMIT = 0.15            # more is not a wrong light, but another picture


def _halve(values, weights, size):
    """Averages of 2 x 2, only of what is known."""
    half = size // 2
    small, known = [0.0] * (half * half * 3), [0.0] * (half * half)
    for y in range(half):
        for x in range(half):
            cells = [(2 * y + j) * size + 2 * x + i for j in (0, 1) for i in (0, 1)]
            total = sum(weights[cell] for cell in cells)
            if total > 0:
                target = y * half + x
                known[target] = min(1.0, total)
                for c in range(3):
                    small[3 * target + c] = sum(values[3 * cell + c] * weights[cell] for cell in cells) / total
    return small, known


def _sample(values, size, x, y, c):
    """Between the pixels."""
    x, y = min(max(x, 0.0), size - 1.0), min(max(y, 0.0), size - 1.0)
    x0, y0 = int(x), int(y)
    x1, y1 = min(x0 + 1, size - 1), min(y0 + 1, size - 1)
    x, y = x - x0, y - y0
    return ((values[3 * (y0 * size + x0) + c] * (1 - x) + values[3 * (y0 * size + x1) + c] * x) * (1 - y) +
            (values[3 * (y1 * size + x0) + c] * (1 - x) + values[3 * (y1 * size + x1) + c] * x) * y)


def _spread(values, weights, size):
    """Fills what is not known, smoothly, from what is known around it."""
    if size == 1:
        return values
    half = size // 2
    small = _spread(*_halve(values, weights, size), half)
    filled = list(values)
    for y in range(size):
        for x in range(size):
            pixel = y * size + x
            weight = weights[pixel]
            if weight < 1:
                for c in range(3):
                    filled[3 * pixel + c] = (weight * values[3 * pixel + c] + (1 - weight) *
                                             _sample(small, half, (x - 0.5) / 2, (y - 0.5) / 2, c))
    return filled


def _smooth(values, size):
    """The steps between known and filled places must not be seen."""
    for step in (3, 1):
        out = list(values)
        for y in range(size):
            for x in range(size):
                for c in range(3):
                    out[3 * (y * size + x) + c] = (2 * _sample(values, size, x, y, c) +
                                                   _sample(values, size, x - step, y, c) +
                                                   _sample(values, size, x + step, y, c) +
                                                   _sample(values, size, x, y - step, c) +
                                                   _sample(values, size, x, y + step, c)) / 6
        values = out
    return values


def correction(photo, drawn, mask):
    """What to add to the drawn picture. photo and drawn are SIZE * SIZE * 3 floats, mask SIZE * SIZE, 0 to 1.

    Returns an array of floats, or None if there is nothing to correct or to go by.
    """
    weights = [0.0 if value > 0.02 else 1.0 for value in mask]
    if sum(weights) < SIZE:
        return None
    values = [max(-LIMIT, min(LIMIT, a - b)) if weights[i // 3] else 0.0 for i, (a, b) in enumerate(zip(photo, drawn))]
    if max(map(abs, values)) < 0.004:
        return None
    return array.array('f', _smooth(_spread(values, weights, SIZE), SIZE))
