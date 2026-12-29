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
"""Gives what an AI has drawn the light and color of the photo around it, and hides from it what it is to take
away. Does not use GIMP.

exports: SIZE, correction(), HIDDEN_SIZE, surroundings(), changed(), same_skin()
used_by: ai_fill.py, ai_smile.py
rules:   Around the hole the AI should have left the photo as it was. How much it is off there tells how much it
         is off in the hole as well. What it has drawn in there is not compared with anything.
agent:   claude-opus-5-6 | anthropic | 2026-12-26 | match light | created
"""

import array
import math

SIZE = 64               # of the small pictures. A wrong light is never small
LIMIT = 0.15            # more is not a wrong light, but another picture
HIDDEN_SIZE = 256       # of the longer side of what covers something, it is only a blur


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


def same_skin(photo, drawn, mask, fix=None):
    """The same as correction(), for a face that is drawn again: its color must stay as well.

    Models like to make skin lighter and redder. The usual difference inside of the mask is that; what differs
    more, like teeth, is what was asked for. fix is what correction() has returned.
    """
    inside = [i for i, value in enumerate(mask) if value > 0.5]
    if not inside:
        return fix
    # From the colors themselves and not from the differences: a cheek is somewhere else in a face that smiles.
    shift = []
    for c in range(3):
        a, b = (sorted(values[3 * i + c] for i in inside) for values in (photo, drawn))
        low, high = len(inside) // 4, len(inside) - len(inside) // 4
        shift.append(max(-LIMIT, min(LIMIT, (sum(a[low:high]) - sum(b[low:high])) / (high - low))))
    return array.array('f', [(fix[i] if fix else 0.0) * (1 - mask[i // 3]) + shift[i % 3] * mask[i // 3]
                             for i in range(SIZE * SIZE * 3)])


def _cover(values, weights, width, height):
    """Fills what is not known from around it, for pictures of any shape."""
    if all(weight >= 1 for weight in weights) or (width == 1 and height == 1):
        return values
    half_width, half_height = (width + 1) // 2, (height + 1) // 2
    small, known = [0.0] * (half_width * half_height * 3), [0.0] * (half_width * half_height)
    for y in range(half_height):
        for x in range(half_width):
            cells = [j * width + i for j in range(2 * y, min(2 * y + 2, height))
                     for i in range(2 * x, min(2 * x + 2, width))]
            total = sum(weights[cell] for cell in cells)
            if total > 0:
                target = y * half_width + x
                known[target] = min(1.0, total)
                for c in range(3):
                    small[3 * target + c] = sum(values[3 * cell + c] * weights[cell] for cell in cells) / total
    small = _cover(small, known, half_width, half_height)
    filled = list(values)
    for y in range(height):
        v = min(max((y - 0.5) / 2, 0.0), half_height - 1.0)
        y0 = int(v)
        y1, v = min(y0 + 1, half_height - 1), v - y0
        for x in range(width):
            pixel = y * width + x
            if weights[pixel] >= 1:
                continue
            u = min(max((x - 0.5) / 2, 0.0), half_width - 1.0)
            x0 = int(u)
            x1, u = min(x0 + 1, half_width - 1), u - x0
            for c in range(3):
                top = small[3 * (y0 * half_width + x0) + c] * (1 - u) + small[3 * (y0 * half_width + x1) + c] * u
                low = small[3 * (y1 * half_width + x0) + c] * (1 - u) + small[3 * (y1 * half_width + x1) + c] * u
                filled[3 * pixel + c] = top * (1 - v) + low * v
    return filled


def surroundings(pixels, hole, width, height):
    """The picture with the hole blurred shut, from what is around it only.

    A model that is shown what it is to take away tends to draw it again. pixels is width * height * 3 floats,
    hole width * height, 0 to 1. Returns an array of floats, or None if there is nothing to go by.
    """
    weights = [0.0 if value > 0.02 else 1.0 for value in hole]
    if not any(weights):
        return None
    return array.array('f', _cover(list(pixels), weights, width, height))


def _blur(values, size, radius):
    """The average of what is around, twice, which is nearly round."""
    for _again in range(2):
        for step, line in ((1, size), (size, 1)):
            out = []
            for i in range(size):
                row = [values[i * line + j * step] for j in range(size)]
                for j in range(size):
                    part = row[max(0, j - radius):j + radius + 1]
                    out.append(sum(part) / len(part))
            values = out if step == 1 else [out[x * size + y] for y in range(size) for x in range(size)]
    return values


def _largest(near, size):
    """Only the largest place, and others which are nearly as large, like an eye beside a mouth."""
    places, seen = [], set()
    for start, value in enumerate(near):
        if value and start not in seen:
            seen.add(start)
            place = [start]
            for i in place:                     # it grows while it is read
                for j in ((i - 1) if i % size else -1, (i + 1) if (i + 1) % size else -1, i - size, i + size):
                    if 0 <= j < size * size and near[j] and j not in seen:
                        seen.add(j)
                        place.append(j)
            places.append(place)
    most = max(map(len, places), default=0)
    # What another one reaches at the edge is the light of the background, not the face.
    inner = range(2, size - 2)
    keep = {i for place in places if len(place) == most or (
        len(place) >= 0.4 * most and all(i % size in inner and i // size in inner for i in place)) for i in place}
    return [1.0 if i in keep else 0.0 for i in range(size * size)]


def changed(photo, drawn, around=None):
    """Where a model that was asked to change one thing has changed it, from 0 to 1 with soft edges.

    photo and drawn are SIZE * SIZE * 3 floats. A model draws everything again, so there are small differences
    everywhere, and a light that is wrong everywhere is no change. around: (x, y, half width, half height) of a face,
    0 to 1; what is further away does not belong to it. Returns SIZE * SIZE floats, or None if nothing has changed.
    """
    off = [a - b for a, b in zip(photo, drawn)]
    middle = [sorted(off[c::3])[SIZE * SIZE // 2] for c in range(3)]
    amount = [max(abs(off[3 * i + c] - middle[c]) for c in range(3)) for i in range(SIZE * SIZE)]
    amount = _blur(amount, SIZE, 1)
    usual = sorted(amount)[len(amount) // 2]
    limit = max(0.03, 1.8 * usual)
    near = [1.0 if value > limit else 0.0 for value in amount]
    if around:
        x, y, w, h = around
        far = [math.hypot((i % SIZE + 0.5) / SIZE - x, 0) / w for i in range(SIZE)]
        near = [value if math.hypot(far[i % SIZE], ((i // SIZE + 0.5) / SIZE - y) / h) < 1.15 else 0.0
                for i, value in enumerate(near)]
    # Single dots are noise; what is between two changed places belongs to them.
    near = [1.0 if value > 0.35 else 0.0 for value in _blur(near, SIZE, 1)]
    near = _largest(near, SIZE)
    if sum(near) < 6:
        return None
    near = [min(1.0, 4.0 * value) for value in _blur(near, SIZE, 2)]
    near = _blur(near, SIZE, 1)
    # nothing may end at the edge of the picture
    edge = [min(1.0, min(i, SIZE - 1 - i) / 3) for i in range(SIZE)]
    return array.array('f', [value * edge[i % SIZE] * edge[i // SIZE] for i, value in enumerate(near)])
