#!/usr/bin/env python3
"""Draws the ready-made backgrounds of the Studio: cloth, stripes, waves, flowers.

exports: app/display/gimpstudiobackgrounds.h
used_by: run it by hand after a change: python3 tools/generate-studio-backgrounds.py [folder for the SVG files]
related: design-templates/botanica.py, app/display/gimpstudiopages.c shows them
rules:   1080 x 1350, but it fills pages of any shape: what matters must not be at the edges. Calm enough for
         text on top.
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio templates | created
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'design-templates'))
from botanica import Art, dark, light, polar, smooth  # noqa: E402

W, H = 1080, 1350


def paper(a, color):
    a.add('<path d="M-20 -20H%dV%dH-20Z" fill="%s"/>' % (W + 20, H + 20, color))


def pattern(a, size_x, size_y, body, turn=0):
    """The same small drawing everywhere."""
    a.defs.append('<pattern id="p" width="%g" height="%g" patternUnits="userSpaceOnUse"%s>%s</pattern>' % (
        size_x, size_y, ' patternTransform="rotate(%d)"' % turn if turn else '', body))
    a.add('<path d="M0 0H%dV%dH0Z" fill="url(#p)"/>' % (W, H))


def gingham(color, back):
    def made(a):
        paper(a, back)
        pattern(a, 90, 90, '<path d="M0 0H45V90H0Z" fill="%s" opacity=".5"/><path d="M0 0V45H90V0Z" fill="%s" opacity=".5"/>' % (color, color))
    return made


def stripes(one, two, width=90, turn=0):
    def made(a):
        paper(a, two)
        pattern(a, 2 * width, 60, '<path d="M0 0H%dV60H0Z" fill="%s"/>' % (width, one), turn)
    return made


def dots(color, back):
    def made(a):
        paper(a, back)
        pattern(a, 90, 90, '<circle cx="22.5" cy="22.5" r="11" fill="%s"/><circle cx="67.5" cy="67.5" r="11" fill="%s"/>' % (color, color))
    return made


def squared(a):
    paper(a, '#fdfaf2')
    pattern(a, 54, 54, '<path d="M54 0H0V54" fill="none" stroke="#c9d8e8" stroke-width="2.4"/>')


def scales(a):
    paper(a, '#dcebe4')
    ring = ''.join('<circle cx="%g" cy="%g" r="%g" fill="%s" stroke="#7fae9e" stroke-width="3"/>' % (x, y, r, c)
                   for y in (0, 45, 90, 135) for x in ((0, 90) if y % 90 == 0 else (45, 135, -45))
                   for r, c in ((45, '#dcebe4'), (30, '#c4dfd4'), (15, '#a7cfc0')))
    pattern(a, 90, 90, ring)


def checks(a):
    paper(a, '#fdf6e7')
    pattern(a, 216, 216, '<path d="M0 0H108V108H0ZM108 108H216V216H108Z" fill="#f5cf6b"/>')


def waves(a):
    paper(a, '#ffe9cf')
    for i in range(15):
        y = -40 + i * 100
        line = [(x, y + 34 * math.sin(x / 172 + i * .5)) for x in range(-60, 1200, 60)]
        a.path(smooth(line) + 'L1200 1500L-60 1500Z', ('#ffe9cf', '#ffc9a3', '#f99f7f', '#ef7f72')[i % 4])


def rays(a):
    paper(a, '#fbe3b9')
    n = 22
    for i in range(n):
        p = polar(W / 2, H * .62, i * 360 / n, 1700), polar(W / 2, H * .62, (i + .5) * 360 / n, 1700)
        a.path('M540 837L%.0f %.0fL%.0f %.0fZ' % (*p[0], *p[1]), '#f6cf90')


def terrazzo(a):
    paper(a, '#faf3ea')
    placed = []
    for _ in range(900):
        x, y, s = a.r.uniform(0, W), a.r.uniform(0, H), a.r.uniform(16, 46)
        if any(math.dist((x, y), (u, v)) < s + t + 12 for u, v, t in placed):
            continue
        placed.append((x, y, s))
        n = a.r.choice((4, 5, 6))
        turn = a.r.uniform(0, 360)
        p = [polar(x, y, turn + k * 360 / n + a.r.uniform(-16, 16), s * a.r.uniform(.6, 1)) for k in range(n)]
        a.path('M' + 'L'.join('%.0f %.0f' % q for q in p) + 'Z', a.r.choice(('#e29578', '#83c5be', '#f1c27a', '#5a7d8c', '#eab8b0')))


def shapes(a):
    paper(a, '#f6efe3')
    for points, color in (
            (((-60, -40), (380, -60), (470, 150), (260, 330), (60, 300), (-60, 380)), '#e7b7a1'),
            (((1140, 60), (900, -40), (760, 90), (850, 280), (1010, 330), (1140, 440)), '#a9bfa5'),
            (((-60, 1390), (-60, 960), (120, 900), (260, 1050), (240, 1230), (420, 1390)), '#d9a94f'),
            (((1140, 1400), (1140, 1010), (980, 960), (800, 1090), (760, 1260), (600, 1400)), '#6f8fa6')):
        a.shape(points, color)
    a.leaf(910, 1300, -118, 300, '#e7b7a1', .34)
    a.leaf(960, 1330, -78, 300, '#f6efe3', .30)
    a.sprig([(60, -20), (190, 90), (260, 250)], '#8c5b4a', 70, 8, thick=6)


def glow(back, spots):
    def made(a):
        paper(a, back)
        for i, (x, y, r, color) in enumerate(spots):
            a.defs.append('<radialGradient id="g%d" gradientUnits="userSpaceOnUse" cx="%d" cy="%d" r="%d"><stop offset="0" stop-color="%s"/>'
                          '<stop offset=".45" stop-color="%s" stop-opacity=".6"/><stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>' % (
                              i, x, y, r, color, color, color))
            a.add('<path d="M0 0H1080V1350H0Z" fill="url(#g%d)"/>' % i)
    return made


def hills(a):
    a.defs.append('<linearGradient id="s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#f9d9c0"/><stop offset=".7" stop-color="#fbeedd"/></linearGradient>')
    a.add('<path d="M-20 -20H1100V1370H-20Z" fill="url(#s)"/>')
    a.path('M640 700a120 120 0 1 0 240 0a120 120 0 1 0 -240 0', '#f3a683')
    for i, (y, color) in enumerate(((840, '#c9b7c4'), (940, '#a3a4bd'), (1050, '#7486a4'), (1170, '#4d6a86'))):
        a.shape([(-60, y + 40), (150, y - 50 + 26 * (i % 2)), (400, y + 30), (660, y - 70 + 40 * (i % 2)), (900, y + 10), (1140, y - 40), (1140, 1420), (-60, 1420)], color)


def retro(a):
    paper(a, '#fff3e2')
    colors = ('#f28f6b', '#f3bd4e', '#8fb8a8', '#e58ba0')
    for j in range(8):
        for i in range(7):
            x, y = i * 190 + (95 if j % 2 else 0) - 30, j * 190 + 10
            color = colors[(i + 2 * j) % 4]
            for k in range(6):
                a.add('<circle cx="%.0f" cy="%.0f" r="25" fill="%s"/>' % (*polar(x, y, k * 60 + 10 * i, 32), color))
            a.add('<circle cx="%d" cy="%d" r="17" fill="#fff3e2"/>' % (x, y))


def liberty(a):
    """Small flowers close to each other, like printed cotton."""
    paper(a, '#f3f1e4')
    placed = []
    for _ in range(420):
        x, y = a.r.uniform(-10, W + 10), a.r.uniform(-10, H + 10)
        if any(math.dist((x, y), q) < 104 for q in placed):
            continue
        placed.append((x, y))
    for i, (x, y) in enumerate(placed):
        for t in (a.r.uniform(0, 120), a.r.uniform(150, 290)):
            a.leaf(x, y, t, 66, a.r.choice(('#90a583', '#a9b998')), .34, half=False)
        kind = i % 4
        if kind == 0:
            a.petals(x, y, 6, 0, 30, .8, '#e2a4a0')
        elif kind == 1:
            a.petals(x, y, 5, 0, 28, .9, '#8ea6cf')
        elif kind == 2:
            a.petals(x, y, 7, 0, 26, .62, '#ffffff')
        else:
            a.petals(x, y, 5, 0, 24, .95, '#e7bd6b')
        a.dot(x, y, 7, '#c98a3c' if kind != 3 else '#a4533f')


def leaves(a):
    paper(a, '#23463c')
    for j in range(6):
        for i in range(5):
            x, y = i * 270 + (135 if j % 2 else 0) - 40, j * 270 + 60
            t = (-50, -130)[(i + j) % 2] + a.r.uniform(-14, 14)
            p = [polar(x, y, t + 180, 105), polar(x, y, t + 90, 12), polar(x, y, t, 105)]
            a.sprig(p, ('#3f6b5b', '#4f7f6c')[i % 2], 74, 9, .32, 44, thick=5)


def stars(a):
    a.defs.append('<linearGradient id="s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#141a45"/><stop offset="1" stop-color="#3a3f86"/></linearGradient>')
    a.add('<path d="M-20 -20H1100V1370H-20Z" fill="url(#s)"/>')
    for i in range(150):
        a.add('<circle cx="%.0f" cy="%.0f" r="%.1f" fill="#fff" opacity="%.2f"/>' % (
            a.r.uniform(0, W), a.r.uniform(0, H), a.r.uniform(1.4, 4.4), a.r.uniform(.35, 1)))
    for i in range(12):
        x, y, s = a.r.uniform(40, W - 40), a.r.uniform(40, H - 40), a.r.uniform(14, 26)
        p = [polar(x, y, k * 45 - 90, s if k % 2 == 0 else s * .22) for k in range(8)]
        a.path('M' + 'L'.join('%.1f %.1f' % q for q in p) + 'Z', '#ffd98f')


def confetti(a):
    paper(a, '#fffaf3')
    for i in range(170):
        x, y = a.r.uniform(0, W), a.r.uniform(0, H)
        # less in the middle, there is the text
        if abs(x - W / 2) < 330 and abs(y - H / 2) < 430 and a.r.random() < .86:
            continue
        c, t = a.r.choice(('#ef6461', '#3aa6a0', '#f4b740', '#6c63b5', '#f59fb3')), a.r.uniform(0, 180)
        if i % 3 == 0:
            a.add('<circle cx="%.0f" cy="%.0f" r="%.0f" fill="%s"/>' % (x, y, a.r.uniform(7, 14), c))
        elif i % 3 == 1:
            a.add('<rect x="-9" y="-16" width="18" height="32" fill="%s" transform="translate(%.0f %.0f) rotate(%.0f)"/>' % (c, x, y, t))
        else:
            a.path(smooth([polar(x, y, t, -34), polar(*polar(x, y, t, -12), t + 90, 13), polar(*polar(x, y, t, 12), t - 90, 13), polar(x, y, t, 34)]), 'none', c, 7)


# name, how much the hand trembles, drawing
ALL = (
    ("Pink checked cloth", 0, gingham('#ee9fae', '#fff7f5')),
    ("Blue checked cloth", 0, gingham('#8fb0dd', '#fbfcff')),
    ("Yellow checks", 0, checks),
    ("Red stripes", 0, stripes('#de5a48', '#fff6ea', 72)),
    ("Soft stripes", 0, stripes('#efe3d0', '#faf4e8', 54, 45)),
    ("Dots", 0, dots('#ffffff', '#a9c9b8')),
    ("Squared paper", 0, squared),
    ("Scales", 0, scales),
    ("Waves", 0, waves),
    ("Sun rays", 0, rays),
    ("Terrazzo", 0, terrazzo),
    ("Cut paper", 0, shapes),
    ("Peach glow", 0, glow('#fff1e8', ((180, 200, 760, '#ffb199'), (980, 520, 760, '#ffd6a5'), (300, 1250, 820, '#f6a6c1')))),
    ("Blue glow", 0, glow('#eef3ff', ((900, 160, 800, '#a5c8ff'), (120, 640, 760, '#cdb4f6'), (900, 1260, 820, '#9be7dc')))),
    ("Hills in the mist", 0, hills),
    ("Seventies flowers", 0, retro),
    ("Flower print", 0, liberty),
    ("Dark leaves", 0, leaves),
    ("Starry sky", 0, stars),
    ("Confetti", 0, confetti),
)


def main():
    quote = lambda s: '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
    out = ['/* The ready-made backgrounds of the Studio.',
           ' * Made by tools/generate-studio-backgrounds.py, do not change it here.', ' */', '',
           '/*  what is inside of an <svg>, for a page of %d x %d  */' % (W, H),
           'static const StudioBackground backgrounds[] =', '{']
    size = 0
    for i, (name, hand, draw) in enumerate(ALL):
        a = Art(W, H, 40 + i, hand)
        draw(a)
        whole = a.svg()
        svg = whole[whole.index('>') + 1:whole.rindex('</svg>')]
        size += len(svg)
        text = '\n    '.join(quote(svg[k:k + 900]) for k in range(0, len(svg), 900))
        out.append('  { NC_("background", %s),\n    %s }%s' % (quote(name), text, ',' if i < len(ALL) - 1 else ''))
        if len(sys.argv) > 1:
            with open(os.path.join(sys.argv[1], '%02d-%s.svg' % (i, name.replace(' ', '_'))), 'w') as f:
                f.write(whole)
    out += ['};', '']
    with open(os.path.join(HERE, '..', 'app', 'display', 'gimpstudiobackgrounds.h'), 'w', newline='\n') as f:
        f.write('\n'.join(out))
    print(len(ALL), 'backgrounds,', size // 1024, 'KB')


main()
