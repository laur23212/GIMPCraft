#!/usr/bin/env python3
"""Tests for match_light.py. Does not need GIMP: python3 test-match-light.py"""

import sys
import unittest

sys.dont_write_bytecode = True
import match_light as ml

S = ml.SIZE


def picture(color):
    return [value for y in range(S) for x in range(S) for value in color(x, y)]


def hole(x0, y0, x1, y1):
    return [float(x0 <= x < x1 and y0 <= y < y1) for y in range(S) for x in range(S)]


class Cover(unittest.TestCase):
    def test_nothing_of_what_is_in_the_hole_stays(self):
        width, height = 30, 50
        inside = [10 <= x < 20 and 10 <= y < 40 for y in range(height) for x in range(width)]
        pixels = [value for is_inside in inside for value in ((1.0, 0.0, 0.0) if is_inside else (0.5, 0.6, 0.7))]
        covered = ml.surroundings(pixels, [float(value) for value in inside], width, height)
        for i, value in enumerate(covered):
            self.assertAlmostEqual(value, (0.5, 0.6, 0.7)[i % 3], delta=0.001)

    def test_all_hole_leaves_nothing_to_go_by(self):
        self.assertIsNone(ml.surroundings([0.0] * 12, [1.0] * 4, 2, 2))


class Light(unittest.TestCase):
    def test_wrong_light_is_corrected_in_the_hole(self):
        """The wall gets darker to the right. The AI made everything a bit too bright and too blue."""
        wall = picture(lambda x, y: (0.8 - 0.004 * x,) * 3)
        drawn = picture(lambda x, y: (0.8 - 0.004 * x + 0.05, 0.8 - 0.004 * x + 0.03, 0.8 - 0.004 * x + 0.09))
        fix = ml.correction(wall, drawn, hole(20, 20, 44, 44))
        for i, (value, right) in enumerate(zip(drawn, wall)):
            self.assertAlmostEqual(value + fix[i], right, delta=0.004)

    def test_what_was_drawn_keeps_its_colors(self):
        """A red vase in the hole is not a wrong light."""
        wall = picture(lambda x, y: (0.6, 0.6, 0.6))
        drawn = picture(lambda x, y: (0.8, 0.1, 0.1) if 26 <= x < 38 and 26 <= y < 38 else (0.58, 0.58, 0.58))
        fix = ml.correction(wall, drawn, hole(20, 20, 44, 44))
        for c in range(3):
            self.assertAlmostEqual(fix[3 * (32 * S + 32) + c], 0.02, delta=0.004)

    def test_different_on_each_side(self):
        wall = picture(lambda x, y: (0.5, 0.5, 0.5))
        drawn = picture(lambda x, y: (0.5 + 0.1 * (x / S - 0.5),) * 3)
        fix = ml.correction(wall, drawn, hole(16, 16, 48, 48))
        middle = 3 * 32 * S
        self.assertGreater(fix[middle + 3 * 18], 0.004)
        self.assertLess(fix[middle + 3 * 46], -0.004)

    def test_nothing_to_do(self):
        wall = picture(lambda x, y: (0.5, 0.4, 0.3))
        self.assertIsNone(ml.correction(wall, wall, hole(20, 20, 44, 44)))
        self.assertIsNone(ml.correction(wall, picture(lambda x, y: (0, 0, 0)), hole(0, 0, S, S)))


if __name__ == '__main__':
    unittest.main()
