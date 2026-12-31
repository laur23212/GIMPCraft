#!/usr/bin/env python3
"""Makes the photos for make-more-moments.py from those that are in ../pictures and here: some in two or four colors.

exports: the files in the folder that is given, for PHOTOS
used_by: make-more-moments.py
rules:   only our own free photos, see ../pictures/SOURCES.md. The results are not committed, the templates are
agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
"""

import glob
import os
import sys

from PIL import Image, ImageFilter, ImageOps

here, out = os.path.dirname(os.path.abspath(__file__)), sys.argv[1]
os.makedirs(out, exist_ok=True)


def find(name):
    return next(f for e in ('jpg', 'webp') for f in (os.path.join(here, '..', 'pictures', name + '.' + e), os.path.join(here, name + '.' + e))
                if os.path.exists(f))


def colors(value):
    return tuple(int(value[i:i + 2], 16) for i in (1, 3, 5))


def tones(name, *steps, flat=False, cut=2):
    """From the darkest to the lightest color. flat: nothing in between"""
    photo = ImageOps.autocontrast(Image.open(find(name)).convert('L'), cutoff=cut)
    if flat:
        photo = ImageOps.autocontrast(photo.filter(ImageFilter.MedianFilter(7)), cutoff=cut)
    table = []
    for c in range(3):
        for v in range(256):
            t = v / 255 * (len(steps) - 1)
            i = min(int(v / 256 * len(steps)), len(steps) - 1) if flat else min(int(t), len(steps) - 2)
            a = colors(steps[i])[c]
            table.append(a if flat else round(a + (colors(steps[i + 1])[c] - a) * (t - i)))
    return Image.merge('RGB', [photo.point(table[c * 256:c * 256 + 256]) for c in range(3)])


for path in glob.glob(os.path.join(here, '..', 'pictures', '*-[0-9]*.*')) + glob.glob(os.path.join(here, '*.jpg')):
    target = os.path.join(out, os.path.basename(path))
    if not os.path.exists(target):
        os.symlink(os.path.abspath(path), target)

for i, steps in enumerate((('#1b1464', '#f2388f', '#ffd400', '#fff6c9'), ('#3a0b2e', '#ff5a1f', '#7fe0d0', '#f3fff9'),
                           ('#0d3b2e', '#1fa97a', '#ff9ec4', '#fff0f6'), ('#2a0a52', '#3d6bff', '#ff7a4d', '#ffeedd')), 1):
    tones('lost-cat-1', *steps, flat=True).save(os.path.join(out, 'pop-cat-%d.png' % i))
tones('plant-something-1', '#0d1207', '#c9f23c').save(os.path.join(out, 'acid-meadow.png'))
