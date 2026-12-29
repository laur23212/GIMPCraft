#!/usr/bin/env python3
"""Tests for qr_code.py. It reads the codes back, as a phone does.

used_by: meson.build
agent:   claude-opus-5-6 | anthropic | 2026-12-29 | created
"""

import os
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import qr_code


def read(grid):
    """The text of a code, from nothing but its squares"""
    size = len(grid)
    version = (size - 17) // 4
    bits = [grid[row][8] for row in (0, 1, 2, 3, 4, 5, 7, 8)] + [grid[8][column] for column in (7, 5, 4, 3, 2, 1, 0)]
    value = sum(on << i for i, on in enumerate(bits)) ^ 0x5412
    assert value >> 13 == 0                         # error correction M
    mask = value >> 10 & 7
    empty = qr_code._frame(version)
    found, up = '', True
    column = size - 1
    while column > 0:
        if column == 6:
            column -= 1
        for row in (range(size - 1, -1, -1) if up else range(size)):
            for c in (column, column - 1):
                if empty[row][c] is None:
                    found += '1' if grid[row][c] != (qr_code._MASKS[mask](row, c) == 0) else '0'
        up, column = not up, column - 2
    words = [int(found[i:i + 8], 2) for i in range(0, len(found) - 7, 8)]
    count, blocks = qr_code._BLOCKS[version - 1]
    parts, place = [[] for _ in blocks], 0
    for i in range(max(blocks)):
        for part, length in zip(parts, blocks):
            if i < length:
                part.append(words[place])
                place += 1
    checks = [words[place + number::len(blocks)][:count] for number in range(len(blocks))]
    for part, check in zip(parts, checks):
        value = part + check                        # a right block is zero at every root
        for root in range(count):
            total = 0
            for word in value:
                total = qr_code._times(total, qr_code._power[root]) ^ word
            assert total == 0
    text = ''.join(format(word, '08b') for part in parts for word in part)
    assert text[:4] == '0100'
    long = 8 if version < 10 else 16
    length = int(text[4:4 + long], 2)
    return bytes(int(text[4 + long + 8 * i:12 + long + 8 * i], 2) for i in range(length)).decode()


class Codes(unittest.TestCase):
    def test_what_is_written_can_be_read(self):
        for length in list(range(1, 60, 7)) + [84, 106, 122, 152, 180, 213, 251, 287, 331, 362, qr_code.MOST]:
            text = ('https://example.org/' + 'conference-2027/' * 40)[:length]
            self.assertEqual(read(qr_code.matrix(text)), text)
        self.assertEqual(read(qr_code.matrix('Înscriere: ștefan')), 'Înscriere: ștefan')

    def test_every_mask_can_be_read(self):
        for mask in range(8):
            self.assertEqual(read(qr_code.matrix('https://example.org', mask)), 'https://example.org')

    def test_too_much_is_refused(self):
        self.assertRaises(ValueError, qr_code.matrix, 'x' * (qr_code.MOST + 1))
        self.assertRaises(ValueError, qr_code.matrix, '')

    def test_same_as_another_program(self):
        try:
            import qrcode
        except ImportError:
            self.skipTest('python3-qrcode is not installed')
        for length in (5, 20, 60, 100, 150, 210, 330, qr_code.MOST):
            text = ('https://example.org/' + 'Physics-and-theology/' * 40)[:length]
            for mask in (0, 3, 7):
                other = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_M, border=0, mask_pattern=mask)
                other.add_data(qrcode.util.QRData(text.encode(), mode=qrcode.util.MODE_8BIT_BYTE))
                other.make()
                self.assertEqual(qr_code.matrix(text, mask), [list(map(bool, row)) for row in other.modules], (length, mask))


if __name__ == '__main__':
    unittest.main()
