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


"""QR codes: the squares that a phone reads.

exports: matrix, MOST
used_by: design_extras.py
rules:   ISO/IEC 18004, only bytes (UTF-8) and error correction M: 15 percent may be dirty or folded.
         No GIMP import, so that it can be tested.
agent:   claude-opus-5-6 | anthropic | 2026-12-29 | created
"""

# For each version from 1: (error correction words of a block, [data words of each block])
_BLOCKS = ((10, [16]), (16, [28]), (26, [44]), (18, [32] * 2), (24, [43] * 2), (16, [27] * 4), (18, [31] * 4),
           (22, [38] * 2 + [39] * 2), (22, [36] * 3 + [37] * 2), (26, [43] * 4 + [44]), (30, [50] + [51] * 4),
           (22, [36] * 6 + [37] * 2), (22, [37] * 8 + [38]), (24, [40] * 4 + [41] * 5), (24, [41] * 5 + [42] * 5))
_MARKS = ((), (6, 18), (6, 22), (6, 26), (6, 30), (6, 34), (6, 22, 38), (6, 24, 42), (6, 26, 46), (6, 28, 50), (6, 30, 54),
          (6, 32, 58), (6, 34, 62), (6, 26, 46, 66), (6, 26, 48, 70))
MOST = sum(_BLOCKS[-1][1]) - 3          # bytes

_power, _log = [1] * 512, [0] * 256
for _i in range(1, 512):
    _power[_i] = _power[_i - 1] << 1 ^ (0x11d if _power[_i - 1] & 128 else 0)
for _i in range(255):
    _log[_power[_i]] = _i


def _times(a, b):
    return _power[_log[a] + _log[b]] if a and b else 0


def _correction(data, count):
    """The Reed-Solomon words"""
    factors = [1]
    for i in range(count):
        factors = [a ^ _times(b, _power[i]) for a, b in zip(factors + [0], [0] + factors)]
    rest = list(data) + [0] * count
    for i in range(len(data)):
        first = rest[i]
        for j, factor in enumerate(factors):
            rest[i + j] ^= _times(factor, first)
    return rest[-count:]


def _words(data, version):
    """Everything that is written into the code"""
    count, blocks = _BLOCKS[version - 1]
    room = sum(blocks)
    bits = '0100' + format(len(data), '08b' if version < 10 else '016b') + ''.join(format(byte, '08b') for byte in data)
    bits += '0' * min(4, room * 8 - len(bits))
    bits += '0' * (-len(bits) % 8)
    words = [int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)]
    words += [(0xec, 0x11)[i % 2] for i in range(room - len(words))]
    parts, start = [], 0
    for size in blocks:
        parts.append(words[start:start + size])
        start += size
    checks = [_correction(part, count) for part in parts]
    return ([part[i] for i in range(max(blocks)) for part in parts if i < len(part)] +
            [check[i] for i in range(count) for check in checks])


def _remainder(value, divisor, bits):
    rest = value << bits
    while rest.bit_length() > bits:
        rest ^= divisor << (rest.bit_length() - divisor.bit_length())
    return value << bits | rest


_MASKS = (lambda r, c: (r + c) % 2, lambda r, c: r % 2, lambda r, c: c % 3, lambda r, c: (r + c) % 3,
          lambda r, c: (r // 2 + c // 3) % 2, lambda r, c: r * c % 2 + r * c % 3, lambda r, c: (r * c % 2 + r * c % 3) % 2,
          lambda r, c: ((r + c) % 2 + r * c % 3) % 2)


def _frame(version):
    """The parts that are the same in every code of this size. None is where the words go."""
    size = 17 + 4 * version
    grid = [[None] * size for _ in range(size)]
    for top, left in ((0, 0), (0, size - 7), (size - 7, 0)):
        for r in range(-1, 8):
            for c in range(-1, 8):
                if 0 <= top + r < size and 0 <= left + c < size:
                    ring = max(abs(r - 3), abs(c - 3))
                    grid[top + r][left + c] = ring in (0, 1, 3)
    for r in _MARKS[version - 1]:
        for c in _MARKS[version - 1]:
            if grid[r][c] is None:
                for a in range(-2, 3):
                    for b in range(-2, 3):
                        grid[r + a][c + b] = max(abs(a), abs(b)) != 1
    for i in range(8, size - 8):
        grid[6][i] = grid[i][6] = i % 2 == 0
    if version > 6:
        bits = _remainder(version, 0x1f25, 12)
        for i in range(18):
            grid[i // 3][size - 11 + i % 3] = grid[size - 11 + i % 3][i // 3] = bool(bits >> i & 1)
    _format(grid, 0)
    return grid


def _format(grid, mask):
    size, bits = len(grid), _remainder(mask, 0x537, 10) ^ 0x5412        # 00 in front: error correction M
    around = [0, 1, 2, 3, 4, 5, 7, 8]
    for i in range(15):
        on = bool(bits >> i & 1)
        if i < 8:
            grid[around[i]][8] = grid[8][size - 1 - i] = on
        else:
            grid[8][around[14 - i]] = grid[size - 15 + i][8] = on
    grid[size - 8][8] = True


def _penalty(grid):
    """How hard it is to read"""
    size, total = len(grid), 0
    for lines in (grid, list(zip(*grid))):
        for line in lines:
            text = ''.join('1' if on else '0' for on in line)
            run = 1
            for one, other in zip(text, text[1:] + 'x'):
                if one == other:
                    run += 1
                else:
                    total += run - 2 if run > 4 else 0
                    run = 1
            total += 40 * sum(text.startswith(('10111010000', '00001011101'), i) for i in range(size - 10))
    total += 3 * sum(grid[r][c] == grid[r][c + 1] == grid[r + 1][c] == grid[r + 1][c + 1]
                     for r in range(size - 1) for c in range(size - 1))
    dark = sum(map(sum, grid)) / size / size
    return total + 10 * int(abs(dark - 0.5) * 20)


def matrix(text, mask=None):
    """Rows of True (dark) and False. It needs an edge of four empty squares around it."""
    data = text.encode()
    version = next((number for number, (_count, blocks) in enumerate(_BLOCKS, 1)
                    if sum(blocks) * 8 >= 4 + (8 if number < 10 else 16) + 8 * len(data)), None)
    if not data or version is None:
        raise ValueError(len(data))
    empty = _frame(version)
    size, bits = len(empty), ''.join(format(word, '08b') for word in _words(data, version))
    places, up = [], True
    for right in [c for c in range(size - 1, 0, -2) if c > 6] + [5, 3, 1]:
        for r in (range(size - 1, -1, -1) if up else range(size)):
            places += [(r, c) for c in (right, right - 1) if empty[r][c] is None]
        up = not up
    best = None
    for number in range(8) if mask is None else (mask,):
        grid = [list(row) for row in empty]
        for place, (r, c) in enumerate(places):
            grid[r][c] = (place < len(bits) and bits[place] == '1') != (_MASKS[number](r, c) == 0)
        _format(grid, number)
        score = _penalty(grid)
        if best is None or score < best[0]:
            best = score, grid
    return best[1]
