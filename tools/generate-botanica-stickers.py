#!/usr/bin/env python3
"""Draws the flowers, branches, frames and other decorations of the panel "Elements" and "Stickers".

exports: app/display/gimpeasystickers-botanica.h
used_by: run it by hand after a change: python3 tools/generate-botanica-stickers.py [folder for the SVG files]
related: design-templates/botanica.py draws them, also for the templates
rules:   the names are in the translations, and a drawing must be clear at 60 pixels
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio templates | created
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'design-templates'))
from botanica import Art, notched, polar, rough_frame, scallop, wavy, arch  # noqa: E402

GREEN, SAGE, INK = '#7d8f68', '#93a896', '#2e3350'


def stemmed(height, draw, bend=.05):
    def made(a):
        _, angle = a.stem(a.w / 2 - 14, a.h - 6, a.w / 2 + 4, a.h - height, bend, GREEN, 8, 5)
        x0, y0 = a.w / 2 - 4, a.h - height * .42
        a.leaf(x0, y0, -38, 92, GREEN, .26)
        a.leaf(x0 - 4, y0 + 34, -146, 84, GREEN, .26)
        draw(a, a.w / 2 + 4, a.h - height, angle)
    return made


def corner(a):
    a.eucalyptus([(30, 380), (90, 200), (205, 112), (346, 62)], SAGE, 54, 9, thick=5)
    a.sprig([(24, 390), (40, 230), (150, 60)], GREEN, 62, 10, thick=5)
    a.sprig([(10, 300), (150, 190), (330, 170)], '#a3b38c', 54, 9, thick=5)
    a.rose(92, 292, 82, '#e09a8d')
    a.anemone(196, 178, 66, '#fff8f2', '#3a2b3d')
    a.ranunculus(66, 160, 56, '#f2b98f')
    a.daisy(180, 296, 40)


def wreath(a):
    for side in (-1, 1):
        points = [polar(200, 200, 90 + side * t, 150) for t in (6, 50, 95, 140, 174)]
        a.sprig(points, GREEN, 50, 20, .3, 44, thick=4)
    for t, kind in ((62, 0), (88, 1), (112, 2), (205, 3), (228, 1), (330, 2), (350, 0)):
        x, y = polar(200, 200, t, 152)
        if kind == 0:
            a.rose(x, y, 40, '#e09a8d')
        elif kind == 1:
            a.anemone(x, y, 36, '#fff8f2', '#3a2b3d')
        elif kind == 2:
            a.ranunculus(x, y, 34, '#f2b98f')
        else:
            a.daisy(x, y, 28)


def garland(a):
    def half():
        for i in range(5):
            x = 30 + i * 62
            drop = 150 - i * 20
            points = [(x - 20, 10), (x + 4, 10 + drop * .5), (x + 22, 10 + drop)]
            (a.sprig(points, GREEN, 44, 8, thick=4) if i % 2 == 0 else a.berries(points, '#b5423c', GREEN, 8, 8, 3))
        for x, y, s, c in ((40, 48, 52, '#fff8f2'), (122, 36, 46, '#e8b4a4'), (204, 28, 42, '#fff8f2')):
            a.anemone(x, y, s, c, '#2b2f3a')
    a.mirrored(half)
    a.rose(a.w / 2, 34, 48, '#e09a8d')


def lemons(a):
    a.line([(20, 60), (140, 90), (270, 70), (372, 104)], 9, 4, '#8a6f4d')
    for x, y, turn, size in ((48, 66, -115, 62), (70, 72, 118, 84), (120, 84, -70, 90), (170, 88, 82, 80), (215, 80, -112, 88),
                             (262, 72, -58, 86), (300, 78, 60, 84), (345, 94, -50, 80), (368, 104, 30, 62)):
        a.leaf(x, y, turn, size, a.r.choice(('#6f8f57', '#5d8050', '#4f7048')), .36, .1)
    for x, y, s, turn in ((120, 160, 112, 74), (225, 170, 122, 98), (322, 172, 106, 66)):
        a.line([(x, y - 80), (x + 3, y - 46)], 4, 3, '#8a6f4d')
        a.lemon(x, y, s, '#f0c541', turn)


def bunch(a):
    w, knot = 5.5, (200, 385)
    heads = ((82, 140, 'tulip', '#f0a892'), (150, 84, 'flower', '#a9c3e4'), (232, 142, 'flower', '#f0a892'),
             (304, 78, 'tulip', '#f6d58c'), (322, 186, 'flower', '#f6d58c'))
    for x, y, kind, fill in heads:
        a.line([(x, y + 30), (200 + (x - 200) * .45, y * .5 + 170), knot], w * .8, w * .8, INK)
    for x, y, turn in ((140, 260, -160), (256, 262, -20), (176, 220, -120), (232, 222, -52)):
        a.ink_leaf(x, y, turn, 78, INK, w * .8, '#c3d6b4')
    for dx in (-60, -28, 0, 28, 60):
        a.line([knot, (200 + dx * .5, 440), (200 + dx, 492)], w * .8, w * .8, INK)
    for x, y, kind, fill in heads:
        if kind == 'tulip':
            a.ink_tulip(x, y + 34, 86, INK, w, fill, -90 + (x - 200) * .08)
        else:
            a.ink_flower(x, y, 56, INK, w, fill, .86)
    a.bow(200, 385, 76, '#f0a892', .9, (INK, w * .8, '#f0a892'))


def single(kind, fill):
    def made(a):
        a.line([(150, a.h - 6), (138, 300), (152, 190)], 7, 7, INK)
        a.ink_leaf(141, 340, -38, 110, INK, 6, '#c3d6b4')
        a.ink_leaf(139, 372, -146, 104, INK, 6, '#c3d6b4')
        if kind == 'tulip':
            a.ink_tulip(152, 196, 160, INK, 7, fill)
        else:
            a.ink_flower(152, 128, 112, INK, 7, fill, .88)
    return made


def outline(make, color, width, fill='none'):
    return lambda a: a.path(make(a), fill, color, width)


# name, width, height, seed, how much the hand trembles, drawing
ART = (
    ("White anemone", 300, 460, 3, 2, stemmed(330, lambda a, x, y, t: a.anemone(x, y, 122, '#fbf3f4'))),
    ("Pink cosmos", 300, 460, 4, 2, stemmed(330, lambda a, x, y, t: a.cosmos(x, y, 122, '#e59db0'))),
    ("Meadow daisy", 300, 460, 5, 2, stemmed(330, lambda a, x, y, t: a.daisy(x, y, 108))),
    ("Garden rose", 300, 460, 6, 2, stemmed(320, lambda a, x, y, t: a.rose(x, y, 128, '#e09a8d'))),
    ("Ranunculus", 300, 460, 7, 2, stemmed(320, lambda a, x, y, t: a.ranunculus(x, y, 122, '#f2b98f'))),
    ("Poppy", 320, 460, 8, 2, stemmed(290, lambda a, x, y, t: a.poppy(x, y, 148, '#d9583f', -84))),
    ("Cornflower", 300, 460, 9, 2, stemmed(300, lambda a, x, y, t: a.cornflower(x, y, 142, '#4a68ad', t))),
    ("Rosebud", 220, 460, 10, 2, stemmed(320, lambda a, x, y, t: a.bud(x, y, 118, '#e09a8d', t, GREEN))),
    ("Lavender", 160, 480, 11, 1.5, lambda a: a.spike([(76, 474), (84, 260), (92, 14)], '#8d83b8', GREEN, 24, 34, 7)),
    ("Leafy sprig", 260, 460, 12, 2, lambda a: a.sprig([(90, 454), (120, 240), (180, 60)], GREEN, 92, 11, thick=8)),
    ("Eucalyptus", 260, 460, 13, 2, lambda a: a.eucalyptus([(90, 454), (120, 240), (180, 50)], SAGE, 82, 8, thick=8)),
    ("Olive branch", 280, 460, 14, 2, lambda a: a.olive([(90, 454), (124, 240), (196, 70)], '#8a9a72', '#5a5b45', 92, 11, 8)),
    ("Fern", 280, 460, 15, 2, lambda a: a.fern([(90, 454), (130, 240), (200, 20)], '#6f8761', 100, 17, 7)),
    ("Wild grass", 170, 460, 16, 1.5, lambda a: a.grass([(60, 454), (76, 240), (112, 26)], '#c2a878', 13, 40, 5)),
    ("Red berries", 240, 460, 17, 2, lambda a: a.berries([(90, 454), (110, 260), (142, 96)], '#b0413e', GREEN, 10, 16, 6, 60)),
    ("Lemon branch", 420, 250, 18, 2, lemons),
    ("Lemon", 260, 190, 19, 2, lambda a: a.lemon(130, 95, 190, '#f0c541', 16)),
    ("Lemon slice", 220, 220, 20, 2, lambda a: a.lemon(110, 110, 200, '#f0c541', 0, True)),
    ("Corner with flowers", 400, 400, 21, 2, corner),
    ("Flower wreath", 400, 400, 22, 2, wreath),
    ("Flower garland", 600, 190, 23, 2, garland),
    ("Ribbon bow", 320, 300, 24, 1.5, lambda a: a.bow(160, 96, 136, '#7c1f33', .98)),
    ("Pink bow", 320, 300, 25, 1.5, lambda a: a.bow(160, 96, 136, '#eeb1b8', .98)),
    ("Flower in ink", 300, 480, 26, 2, single('flower', '#f0a892')),
    ("Tulip in ink", 300, 480, 27, 2, single('tulip', '#f6d58c')),
    ("Bouquet in ink", 400, 500, 28, 2, bunch),
    ("Champagne glass", 240, 320, 29, 2, lambda a: a.coupe(120, 300, 272, INK, 7, '#f3dba2')),
    ("Dove in ink", 340, 260, 30, 1.5, lambda a: a.dove(150, 178, 176, '#34548c', 7, '#ffffff')),
    ("Three candles", 260, 330, 31, 1.5, lambda a: [a.candle(x, 326, 46, h, '#f6eedd') for x, h in ((60, 150), (130, 214), (200, 124))]),
    ("Wavy frame", 500, 700, 32, 0, outline(lambda a: wavy(16, 16, 468, 668, 7, 32), '#7c1f33', 5)),
    ("Hand-drawn frame", 500, 700, 33, 1.5, lambda a: rough_frame(a, 18, 18, 464, 664, INK, 5)),
    ("Fine frame", 500, 700, 34, 0, lambda a: (a.path(notched(8, 8, 484, 684, 32), 'none', '#a98645', 4),
                                               a.path(notched(20, 20, 460, 660, 32), 'none', '#a98645', 1.8))),
    ("Arch", 500, 700, 35, 0, lambda a: (a.path(arch(6, 6, 488, 688), '#f4efe3', '#a98645', 4),
                                         a.path(arch(20, 20, 460, 660), 'none', '#a98645', 1.8))),
    ("Scalloped label", 600, 400, 36, 0, outline(lambda a: scallop(30, 30, 540, 340, 38), '#dc4a33', 5, '#fffaf0')),
)


def main():
    out = ['/* The flowers, branches and frames, drawn like for wedding cards.',
           ' * Made by tools/generate-botanica-stickers.py, do not change it here.', ' */']
    quote = lambda s: '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
    size = 0
    first = ('Wavy frame', 'White anemone')
    for i, (name, width, height, seed, hand, draw) in enumerate(ART):
        if name in first:
            out += ['', 'static const Sticker %s[] =' % ('frames' if name == first[0] else 'botanica'), '{']
        a = Art(width, height, seed, hand)
        draw(a)
        svg = a.svg()
        size += len(svg)
        # some compilers do not like very long lines
        text = '\n    '.join(quote(svg[k:k + 900]) for k in range(0, len(svg), 900))
        out.append('  { NC_("sticker", %s), %d, %d,\n    %s }%s' % (quote(name), width, height, text,
                                                                    ',' if i < len(ART) - 1 and ART[i + 1][0] not in first else ''))
        if i == len(ART) - 1 or ART[i + 1][0] in first:
            out.append('};')
        if len(sys.argv) > 1:
            with open(os.path.join(sys.argv[1], name.replace(' ', '_') + '.svg'), 'w') as f:
                f.write(svg)
    out.append('')
    with open(os.path.join(HERE, '..', 'app', 'display', 'gimpeasystickers-botanica.h'), 'w', newline='\n') as f:
        f.write('\n'.join(out))
    print(len(ART), 'drawings,', size // 1024, 'KB')


main()
