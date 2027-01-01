# Paints what belongs to a university, and a few things for other diplomas.
"""exports: owl, quill, microscope, scales, stethoscope, university, flasks, dna, crest, torch, compass, doctor_cap, microphone,
         masks, camera, tooth
used_by: paint-pictures.py
related: honors.py has the caps, medals and seals, watercolor.py Paint and its forms
rules:   x, y is the middle if nothing else is said, s about half of the size. No letters: words are texts
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | academic diplomas | created
"""

import math

from botanica import dark, light, mix, polar
from honors import GOLD, SILVER, cap, metal
from props import books, heart_points, quad
from watercolor import ring, spline


def _bar(a, p, q, w, tones):
    """A rod from p to q"""
    d = math.degrees(math.atan2(q[1] - p[1], q[0] - p[0])) + 90
    metal(a, quad(polar(*p, d, w / 2), polar(*q, d, w / 2), polar(*q, d, -w / 2), polar(*p, d, -w / 2)), tones, volume=.9, depth=w * .3)


def owl(a, x, y, s, color='#a9795a', with_cap=True):
    """On a pile of books. y: the foot of the books"""
    books(a, x, y, s * 1.9, ('#2f5f8a', '#b8434a', '#4f8a68'), s * .26)
    y -= s * .86
    def q(u, v):
        return x + u * s, y + v * s
    for k in (-1, 1):
        for i in range(3):
            a.wash(ring(*q(k * (.16 + i * .1), .0), s * .055, s * .075), '#e3a33f', volume=.8)
    body = spline([q(0, -1.34), q(-.42, -1.26), q(-.62, -.86), q(-.58, -.36), q(-.34, -.03), q(0, .03), q(.34, -.03), q(.58, -.36), q(.62, -.86), q(.42, -1.26)])
    a.wash(body, color, dark(color, .42), light(color, .4), volume=.9, edge=.4, cloudy=.35, depth=s * .2)
    belly = spline([q(0, -.78), q(-.33, -.66), q(-.38, -.32), q(-.2, -.07), q(0, -.03), q(.2, -.07), q(.38, -.32), q(.33, -.66)])
    a.wash(belly, '#f1dcbd', '#c79d6f', '#fff6e4', volume=.5, edge=.2)
    for row in range(4):
        for i in range(-2 + row % 2, 3):
            u, v = (i - (row % 2) * .5) * .135, -.6 + row * .14
            a.line([q(u - .05, v), q(u, v + .05), q(u + .05, v)], s * .022, mix(color, '#7a4a2a', .3), .7, False)
    for k in (-1, 1):
        wing = spline([q(k * .5, -.9), q(k * .68, -.6), q(k * .64, -.25), q(k * .42, -.04), q(k * .36, -.3), q(k * .4, -.62)])
        a.wash(wing, dark(color, .2), dark(color, .5), color, volume=.8, edge=.4, cloudy=.3)
        for i in range(3):
            a.line([q(k * (.6 - i * .06), -.55 + i * .1), q(k * (.58 - i * .06), -.3 + i * .09), q(k * (.48 - i * .03), -.14 + i * .04)], s * .018, dark(color, .5), .6)
        a.wash(spline([q(k * .22, -1.24), q(k * .5, -1.52), q(k * .54, -1.1)], tension=.3), dark(color, .1), volume=.6)
        a.wash(ring(*q(k * .235, -.98), s * .25), '#f4e3c8', '#cda87c', '#fffaf0', volume=.5, edge=.35)
        for t in range(0, 360, 24):
            a.line([polar(*q(k * .235, -.98), t, s * .17), polar(*q(k * .235, -.98), t, s * .235)], s * .012, '#b98d62', .5)
        a.wash(ring(*q(k * .22, -.98), s * .135), '#f2b33d', '#b8741c', '#ffe29a', volume=.6, edge=.5)
        a.wash(ring(*q(k * .21, -.98), s * .082), '#241a18', volume=.2)
        a.wash(ring(*q(k * .21 - .03, -1.015), s * .027), '#ffffff', volume=0, edge=0)
    a.wash(spline([q(-.07, -.9), q(.07, -.9), q(0, -.7)], tension=.25), '#e0943a', '#a0601c', '#f8cf85', volume=.9)
    if with_cap:
        cap(a, *q(0, -1.42), s * .62, turn=-4)


def quill(a, x, y, s, color='#f3efe6', ink='#2c3a63'):
    """A feather in an inkwell. y: the foot of the inkwell"""
    def q(u, v):
        return x + u * s, y + v * s
    spine = [q(-.3, -.5), q(-.1, -.95), q(.22, -1.4), q(.72, -1.92)]
    left = [q(-.2, -.72), q(-.34, -1.0), q(-.22, -1.36), q(.1, -1.7), q(.46, -1.9), q(.78, -2.0)]
    right = [q(.74, -1.78), q(.58, -1.5), q(.3, -1.2), q(.02, -.94), q(-.16, -.72)]
    f = spline(left, False) + spline(right, False)
    a.wash(f, color, mix(color, '#8798b4', .55), '#ffffff', volume=.6, edge=.4, cloudy=.25)
    for i in range(22):
        t = .12 + i * .04
        k = spline(spine, False)
        px, py = k[int(t * (len(k) - 1))]
        for d, l in ((196, .34), (24, .24)):
            a.line([(px, py), polar(px, py, d + 20 - t * 30, s * l * (1 - abs(t - .5) * .7))], s * .008, '#8a97ad', .4, inside=f)
    a.line(spine, s * .03, '#cdb98f', 1, 'end')
    well = spline([q(-.62, -.34), q(-.56, -.08), q(-.4, 0), q(0, .02), q(.1, -.06), q(.06, -.34), q(-.12, -.44), q(-.44, -.44)], tension=.4)
    a.wash(well, ink, dark(ink, .5), light(ink, .5), volume=1.1, edge=.4, depth=s * .1)
    metal(a, quad(q(-.45, -.58), q(-.11, -.58), q(-.1, -.42), q(-.46, -.42)), GOLD)
    metal(a, ring(*q(-.28, -.58), s * .18, s * .05), GOLD)
    a.wash(ring(*q(-.28, -.58), s * .13, s * .03), dark(ink, .6), volume=0)
    a.line([q(-.3, -.5), q(-.25, -.6)], s * .03, '#cdb98f', 1, False)
    a.line([q(-.5, -.3), q(-.46, -.12)], s * .05, '#ffffff', .5)


def microscope(a, x, y, s, color='#e9ecf0', second='#35507c'):
    """y: its foot"""
    def q(u, v):
        return x + u * s, y + v * s
    white = (color, '#8693a6', '#ffffff')
    blue = (second, dark(second, .5), light(second, .5))
    metal(a, spline([q(-.62, 0), q(-.6, -.15), q(-.3, -.2), q(.5, -.2), q(.62, -.1), q(.62, 0)], False), blue, edge=.4)
    arm = spline([q(.2, -.18), q(.52, -.5), q(.6, -.95), q(.42, -1.35), q(.12, -1.55)], False)
    a.line(arm, s * .27, dark(color, .3), 1, False)
    a.line([(u - s * .01, v - s * .01) for u, v in arm], s * .22, color, 1, False)
    a.line([(u - s * .05, v - s * .03) for u, v in arm], s * .05, '#ffffff', .8)
    metal(a, quad(q(-.6, -.68), q(.38, -.68), q(.38, -.57), q(-.6, -.57)), blue)
    metal(a, quad(q(-.34, -.72), q(-.02, -.72), q(-.02, -.68), q(-.34, -.68)), ('#a9dbe8', '#5a9fb4', '#ffffff'))
    metal(a, quad(q(-.3, -.5), q(-.06, -.5), q(-.0, -.22), q(-.36, -.22)), SILVER)
    def tube(u0, u1, v0, v1, tones, n=-24):
        cx, cy = q(-.02, -1.38)
        t = math.radians(n + 14)
        def r(u, v):
            return cx + (u * math.cos(t) - v * math.sin(t)) * s, cy + (u * math.sin(t) + v * math.cos(t)) * s
        metal(a, quad(r(u0, v0), r(u1, v0), r(u1, v1), r(u0, v1)), tones, volume=1.1, depth=s * .07)
    tube(-.09, .09, .3, .62, SILVER)
    tube(-.14, .14, .2, .34, blue)
    tube(-.18, .18, -.42, .24, white)
    tube(-.19, .19, -.08, .0, blue)
    tube(-.13, .13, -.66, -.42, SILVER)
    tube(-.17, .17, -.74, -.64, blue)
    for v, r in ((-.62, .15), (-.95, .1)):
        metal(a, ring(*q(.56, v), s * r), SILVER)
        metal(a, ring(*q(.56, v), s * r * .6), blue)


def scales(a, x, y, s, tones=GOLD):
    """Of justice. y: the foot"""
    def q(u, v):
        return x + u * s, y + v * s
    metal(a, spline([q(-.44, 0), q(-.42, -.08), q(-.2, -.16), q(.2, -.16), q(.42, -.08), q(.44, 0)], False), tones)
    metal(a, quad(q(-.09, -.15), q(.09, -.15), q(.04, -1.66), q(-.04, -1.66)), tones, volume=1.1)
    for v, r in ((-.24, .12), (-.9, .09), (-1.5, .1)):
        metal(a, ring(*q(0, v), s * r, s * r * .6), tones)
    beam = [q(-.84, -1.46), q(-.45, -1.66), q(0, -1.58), q(.45, -1.66), q(.84, -1.46)]
    a.line(beam, s * .1, tones[1], 1, False)
    a.line([(u, v - s * .012) for u, v in beam], s * .07, tones[0], 1, False)
    a.line([(u, v - s * .03) for u, v in beam], s * .02, tones[2], .9)
    metal(a, ring(*q(0, -1.76), s * .11), tones)
    for k in (-1, 1):
        for u in (-.34, 0, .34):
            a.line([q(k * .84, -1.44), q(k * .84 + u, -.72)], s * .014, tones[1], .9, False, False)
        metal(a, ring(*q(k * .84, -1.46), s * .05), tones)
        bowl = spline([q(k * .84 - .4, -.73), q(k * .84 - .26, -.56), q(k * .84, -.5), q(k * .84 + .26, -.56), q(k * .84 + .4, -.73)], False)
        metal(a, bowl, tones, volume=1.1, depth=s * .1)
        metal(a, ring(*q(k * .84, -.73), s * .4, s * .05), (tones[0], tones[1], tones[2]))
        a.wash(ring(*q(k * .84, -.727), s * .34, s * .03), dark(tones[1], .2), volume=.2)


def stethoscope(a, x, y, s, color='#2f7f8c'):
    """Its tube makes a heart"""
    def q(u, v):
        return x + u * s, y + v * s
    heart = spline([q(-.1, .92), q(-.66, .34), q(-.86, -.2), q(-.62, -.62), q(-.24, -.62), q(0, -.28), q(.24, -.62), q(.62, -.62), q(.86, -.2), q(.66, .3), q(.3, .66)], False)
    for w, c, o in ((.13, dark(color, .4), 1), (.1, color, 1)):
        a.line(heart, s * w, c, o, False)
    a.line([(u - s * .015, v - s * .02) for u, v in heart], s * .025, light(color, .6), .8)
    a.line([q(-.1, .92), q(.1, 1.12), q(.34, 1.02)], s * .1, color, 1, False)
    for k in (-1, 1):
        t = [q(.0, -.3), q(k * .1, -.72), q(k * .34, -1.12), q(k * .22, -1.36)]
        a.line(t, s * .07, SILVER[1], 1, False)
        a.line(t, s * .045, SILVER[0], 1, False)
        metal(a, ring(*q(k * .2, -1.38), s * .09, s * .07), ('#3d4550', '#14181d', '#8b95a1'))
    a.line([q(0, -.34), q(0, -.14)], s * .12, dark(color, .2), 1, False)
    metal(a, ring(*q(.5, .9), s * .27), SILVER, depth=s * .07)
    metal(a, ring(*q(.5, .9), s * .19), ('#eef1f4', '#9aa5b2', '#ffffff'), volume=-.7)
    metal(a, ring(*q(.5, .9), s * .06), SILVER)


def university(a, x, y, s, wall='#efe2c8', roof='#8a5a4a', stone='#fbf5e8', sky=None):
    """An old one with columns, 4 s wide. y: the ground"""
    def q(u, v):
        return x + u * s, y + v * s
    def block(u0, v0, u1, v1, c, **more):
        a.wash(quad(q(u0, v0), q(u1, v0), q(u1, v1), q(u0, v1)), c, **{**dict(volume=.25, edge=.3, cloudy=.2), **more})
    glass = '#6f8ea6'
    for k in (-1, 1):
        u0, u1 = sorted((k * .84, k * 1.94))
        block(u0, -1.06, u1, -.1, wall)
        a.wash(quad(q(u0 - .05, -1.04), q(u1 + .05, -1.04), q(u1 - .12, -1.34), q(u0 + .12, -1.34)), roof, volume=.35)
        block(u0 - .05, -1.1, u1 + .05, -1.02, stone)
        for i in range(4):
            c = u0 + .16 + i * .26
            for v, h in ((-.92, .3), (-.48, .28)):
                block(c - .07, v, c + .07, v + h, stone, edge=.5)
                block(c - .05, v + .02, c + .05, v + h - .02, glass, volume=.5)
                a.line([q(c, v + .02), q(c, v + h - .02)], s * .01, stone, 1, False, False)
    # the tower with its dome
    block(-.3, -2.0, .3, -1.5, wall)
    for i in (-1, 0, 1):
        a.wash(spline([q(i * .17 - .05, -1.6), q(i * .17 - .05, -1.84), q(i * .17, -1.9), q(i * .17 + .05, -1.84), q(i * .17 + .05, -1.6)], False), glass, volume=.5)
    block(-.36, -2.06, .36, -1.98, stone)
    a.wash(spline([q(-.31, -2.05), q(-.27, -2.32), q(0, -2.52), q(.27, -2.32), q(.31, -2.05)], False), '#7fa598', '#456a60', '#cfe3d6', volume=1.0)
    for u in (-.14, 0, .14):
        a.line([q(u * 1.5, -2.06), q(u * 1.2, -2.3), q(0, -2.5)], s * .012, '#4f7568', .6, False)
    a.line([q(0, -2.5), q(0, -2.78)], s * .03, '#b98a33', 1, False)
    metal(a, ring(*q(0, -2.56), s * .05), GOLD)
    # the front
    block(-.86, -1.26, .86, -.1, mix(wall, '#c7ae86', .35))
    block(-.16, -.72, .16, -.1, '#6a4636', volume=.6)
    a.line([q(0, -.72), q(0, -.1)], s * .012, '#3f281e', .8, False, False)
    for u in (-.56, -.34, .34, .56):
        block(u - .06, -.92, u + .06, -.4, glass, volume=.5)
    for i in range(6):
        u = -.75 + i * .3
        block(u - .06, -1.16, u + .06, -.16, stone, volume=.9, edge=.5)
        for o in (-.022, .012):
            a.line([q(u + o, -1.12), q(u + o, -.2)], s * .008, '#c9b894', .6, False, False)
        block(u - .09, -1.2, u + .09, -1.14, stone, edge=.5)
        block(u - .09, -.18, u + .09, -.1, stone, edge=.5)
    block(-.94, -1.3, .94, -1.18, stone, edge=.5)
    a.wash(quad(q(-1.0, -1.3), q(0, -1.66), q(1.0, -1.3)), stone, '#c9b48c', volume=.3, edge=.5)
    a.wash(quad(q(-.78, -1.34), q(0, -1.6), q(.78, -1.34)), wall, '#bfa577', volume=-.4, edge=.3)
    metal(a, ring(*q(0, -1.43), s * .08), GOLD)
    for i in range(3):
        block(-1.0 - i * .07, -.11 + i * .037, 1.0 + i * .07, -.07 + i * .037, stone, edge=.6)
    for u, h in ((-1.86, .5), (-1.14, .36), (1.14, .36), (1.86, .5)):
        for i in range(7):
            a.cloudlet(ring(*q(u + a.r.uniform(-.13, .13), -a.r.uniform(.05, h)), s * .11), mix('#6f9460', '#a5bf7c', a.r.random()), s * .02, .85, .4)


def flasks(a, x, y, s):
    """Three glasses of a laboratory. y: the table"""
    def q(u, v):
        return x + u * s, y + v * s
    def vessel(outline, level, color, rim):
        a.wash(outline, '#e8f3f6', '#9dbcc8', '#ffffff', volume=.5, edge=.6, opacity=.75)
        top = y + level * s
        a.wash(quad((x - 3 * s, top), (x + 3 * s, top), (x + 3 * s, y + s), (x - 3 * s, y + s)), color, dark(color, .35), light(color, .5), volume=0, edge=.2, inside=outline, cloudy=.3, opacity=.9)
        a.outline(outline, s * .025, '#6f93a3', .85)
        a.line([q(*rim[0]), q(*rim[1])], s * .06, '#a9c6d1', 1, False)
    cone = spline([q(-.13, -1.5), q(-.13, -.95), q(-.56, -.14), q(-.5, 0), q(.5, 0), q(.56, -.14), q(.13, -.95), q(.13, -1.5)], False, tension=.16)
    vessel(cone, -.55, '#3fa7a0', ((-.18, -1.5), (.18, -1.5)))
    ball = [polar(*q(1.12, -.42), t, s * .42) for t in range(-72, 253, 6)] + [q(.99, -1.16), q(1.25, -1.16)]
    vessel(ball, -.4, '#f0a13f', ((.94, -1.16), (1.3, -1.16)))
    tube = spline([q(-1.12, -1.2), q(-1.12, -.16), q(-.98, 0), q(-.84, -.16), q(-.84, -1.2)], False, tension=.3)
    vessel(tube, -.72, '#d9536f', ((-1.17, -1.2), (-.79, -1.2)))
    for u, v, r in ((-.1, -.3, .07), (.16, -.42, .05), (.02, -.72, .05), (.05, -1.1, .045), (-.03, -1.7, .05), (.08, -1.9, .07), (1.05, -.22, .06), (1.26, -.3, .045), (-.98, -.5, .04)):
        a.wash(ring(*q(u, v), s * r), '#ffffff', volume=.3, edge=.3, opacity=.55)
        a.outline(ring(*q(u, v), s * r), s * .01, '#ffffff', .9)
    for p in (((-.36, -.34), (-.16, -.74)), ((.84, -.52), (.94, -.68)), ((-1.05, -1.0), (-1.05, -.3))):
        a.line([q(*p[0]), q(*p[1])], s * .04, '#ffffff', .75)


def dna(a, x, y, s, one='#3f7fb8', two='#e0655f', turns=2.2):
    """A tall strand, 2 s high"""
    n = 80
    def at(t, k):
        return x + math.sin(t * turns * 2 * math.pi + k * math.pi) * s * .32, y - s + 2 * s * t
    for i in range(2, 79, 4):
        t = i / n
        p, q = at(t, 0), at(t, 1)
        if abs(p[0] - q[0]) > s * .1:
            m = ((p[0] + q[0]) / 2, p[1])
            a.line([p, m], s * .034, ('#f2b33d', '#7fb86a')[i // 4 % 2], .95, False)
            a.line([m, q], s * .034, ('#9a7fc8', '#58b5b0')[i // 4 % 2], .95, False)
    bits = []
    for k, c in ((0, one), (1, two)):
        for i in range(0, n, 2):
            depth = math.cos((i + 1) / n * turns * 2 * math.pi + k * math.pi)
            bits.append((depth, c, [at(j / n, k) for j in (i - .4, i + 1, i + 2.4)]))
    for depth, c, p in sorted(bits, key=lambda b: b[0]):
        tone = mix(dark(c, .3), c, (depth + 1) / 2)
        a.line(p, s * (.085 + .02 * depth), dark(tone, .25), 1, False)
        a.line(p, s * (.06 + .02 * depth), tone, 1, False)
        if depth > -.2:
            a.line([(u - s * .012, v) for u, v in p], s * .014, light(c, .6), .8, False)


def crest(a, x, y, s, color='#27406f', second='#f4ead2', tones=GOLD):
    """A coat of arms with an open book, its four fields are empty enough for a letter"""
    def q(u, v):
        return x + u * s, y + v * s
    def form(k):
        half = [(0, -.92), (.38, -.84), (.78, -.92), (.8, -.2), (.66, .34), (.36, .74), (0, 1.0)]
        return spline([q(u * k, v * k) for u, v in half], False, tension=.3) + spline([q(-u * k, v * k) for u, v in reversed(half)], False, tension=.3)
    metal(a, form(1.0), tones, depth=s * .06)
    inner = form(.89)
    a.wash(inner, color, dark(color, .45), light(color, .35), volume=.5, edge=.3)
    a.wash(quad(q(0, -1.1), q(1.1, -1.1), q(1.1, .02), q(0, .02)), second, volume=.1, edge=.1, inside=inner)
    a.wash(quad(q(0, .02), q(-1.1, .02), q(-1.1, 1.1), q(0, 1.1)), second, volume=.1, edge=.1, inside=inner)
    for p in ((q(0, -.84), q(0, .88)), (q(-.7, .02), q(.7, .02))):
        a.line(p, s * .05, tones[0], 1, False, False)
    metal(a, ring(*q(0, .0), s * .34), tones, depth=s * .05)
    a.wash(ring(*q(0, .0), s * .29), dark(color, .15), volume=-.5)
    for k in (-1, 1):
        page = spline([q(0, -.1), q(k * .1, -.15), q(k * .22, -.11), q(k * .22, .12), q(k * .1, .09), q(0, .14)], tension=.2)
        a.wash(page, '#fffaf0', '#c9b48c', volume=.4, edge=.4)
        for i in range(3):
            a.line([q(k * .04, -.05 + i * .055), q(k * .11, -.08 + i * .055), q(k * .18, -.055 + i * .055)], s * .01, '#a08c68', .7, False, False)


def torch(a, x, y, s, tones=GOLD):
    """y: its foot, 2.4 s high"""
    def q(u, v):
        return x + u * s, y + v * s
    a.glow(*q(0, -1.84), s * .8, '#ffd27a', .35)
    for k, c in ((1, '#e2582f'), (.72, '#f59a35'), (.44, '#ffdf7a')):
        flame = spline([q(-.3 * k, -1.44), q(-.4 * k, -1.44 - .36 * k), q(-.14 * k, -1.44 - .6 * k), q(-.12 * k, -1.44 - .9 * k), q(.06 * k, -1.44 - 1.08 * k), q(.12 * k, -1.44 - .74 * k), q(.34 * k, -1.44 - .58 * k), q(.38 * k, -1.44 - .26 * k), q(.26 * k, -1.44)])
        a.wash(flame, c, dark(c, .2), light(c, .4), volume=.4, edge=.3, cloudy=.3)
    metal(a, quad(q(-.1, -1.1), q(.1, -1.1), q(.055, -.06), q(-.055, -.06)), tones, volume=1.1)
    for i in range(6):
        a.line([q(-.1 + i * .006, -.98 + i * .16), q(.1 - i * .006, -.9 + i * .16)], s * .022, tones[1], .7, False)
    metal(a, ring(*q(0, -.05), s * .09), tones)
    metal(a, spline([q(-.36, -1.46), q(-.3, -1.26), q(-.12, -1.1), q(.12, -1.1), q(.3, -1.26), q(.36, -1.46)], False), tones, volume=1.1)
    metal(a, ring(*q(0, -1.46), s * .38, s * .07), tones)
    metal(a, ring(*q(0, -1.1), s * .15, s * .05), tones)


def compass(a, x, y, s):
    """For drawing circles. y: where its points stand"""
    def q(u, v):
        return x + u * s, y + v * s
    _bar(a, q(0, -1.62), q(-.5, -.2), s * .12, SILVER)
    metal(a, quad(q(-.55, -.24), q(-.45, -.2), q(-.55, 0)), SILVER)
    _bar(a, q(0, -1.62), q(.47, -.3), s * .12, SILVER)
    _bar(a, q(.38, -.5), q(.52, -.12), s * .11, ('#e9a13b', '#a8641b', '#ffdf9a'))
    metal(a, quad(q(.47, -.14), q(.57, -.1), q(.56, 0)), ('#3b3f4a', '#1a1c22', '#8a8f9c'))
    arc = [polar(*q(0, -1.62), d, s * .78) for d in range(70, 111, 4)]
    a.line(arc, s * .05, GOLD[1], 1, False)
    a.line(arc, s * .03, GOLD[0], 1, False)
    metal(a, ring(*q(.0, -.84), s * .06, s * .08), GOLD)
    metal(a, quad(q(-.045, -2.0), q(.045, -2.0), q(.06, -1.72), q(-.06, -1.72)), SILVER)
    metal(a, ring(*q(0, -1.62), s * .16), GOLD)
    metal(a, ring(*q(0, -1.62), s * .07), SILVER)


def doctor_cap(a, x, y, s, color='#7c2036', tassel='#e0ae45'):
    """The soft round hat of a doctor"""
    def q(u, v):
        return x + u * s, y + v * s
    a.wash(ring(*q(0, .3), s * .98, s * .25), dark(color, .2), dark(color, .6), color, volume=.7, edge=.4)
    crown = spline([q(-.56, .26), q(-.64, -.1), q(-.56, -.4), q(-.2, -.52), q(.2, -.52), q(.56, -.4), q(.64, -.1), q(.56, .26), q(0, .4)])
    a.wash(crown, color, dark(color, .5), light(color, .32), volume=1.0, edge=.4, cloudy=.35, depth=s * .2)
    for u in (-.36, -.12, .14, .38):
        a.line([q(u * 1.1, .2), q(u * 1.25, -.1), q(u * .9, -.42)], s * .03, dark(color, .4), .5)
    band = [q(-.57, .2), q(-.3, .32), q(0, .36), q(.3, .32), q(.57, .2)]
    a.line(band, s * .1, dark(tassel, .3), 1, False)
    a.line(band, s * .075, tassel, 1, False)
    a.line([(u, v - s * .02) for u, v in band], s * .015, light(tassel, .6), .9)
    a.line([q(.34, .3), q(.52, .36), q(.7, .42), q(.76, .58)], s * .04, tassel, 1, False)
    metal(a, ring(*q(.76, .6), s * .06, s * .07), GOLD)
    for i in range(8):
        k = (i - 3.5) / 3.5
        a.line([q(.76 + k * .03, .64), q(.76 + k * .06, .8), q(.76 + k * .09, .98)], s * .03, mix(tassel, '#9a6a1c', (i % 3) * .22), 1, False)


def microphone(a, x, y, s, color='#2b2f3a', turn=28):
    """Held at an angle, 2 s long"""
    t = math.radians(turn)
    def q(u, v):
        return x + (u * math.cos(t) - v * math.sin(t)) * s, y + (u * math.sin(t) + v * math.cos(t)) * s
    a.wash(quad(q(-.17, -.28), q(.17, -.28), q(.1, .98), q(-.1, .98)), color, '#0d0f14', light(color, .5), volume=1.1, edge=.4, depth=s * .1)
    a.wash(quad(q(-.06, .1), q(.06, .1), q(.055, .34), q(-.055, .34)), '#c43d46', volume=.6)
    ball = [q(.36 * math.cos(i * math.pi / 20), -.6 + .38 * math.sin(i * math.pi / 20)) for i in range(40)]
    metal(a, ball, SILVER, volume=1.2, depth=s * .16)
    for i in range(-7, 8):
        for m in (.55, -.55):
            a.line([q(i * .09 - m * .8, -1.0), q(i * .09 + m * .8, -.2)], s * .012, '#6b7684', .55, False, False, inside=ball)
    metal(a, quad(q(-.34, -.42), q(.34, -.42), q(.3, -.3), q(-.3, -.3)), GOLD)


def masks(a, x, y, s, glad='#f2c14e', sad='#5b7fb5'):
    """Of the theatre, one laughs and one weeps"""
    for cx, cy, turn, c, k in ((.42, .16, 12, sad, -1), (-.36, -.1, -12, glad, 1)):
        t = math.radians(turn)
        def q(u, v):
            return x + (cx + u * math.cos(t) - v * math.sin(t)) * s, y + (cy + u * math.sin(t) + v * math.cos(t)) * s
        face = spline([q(-.54, -.6), q(0, -.5), q(.54, -.6), q(.56, .0), q(.34, .5), q(0, .7), q(-.34, .5), q(-.56, .0)], tension=.4)
        a.wash([(u + s * .03, v + s * .05) for u, v in face], '#2a2030', volume=0, edge=0, opacity=.2, soft=s * .03)
        a.wash(face, c, dark(c, .42), light(c, .5), volume=.9, edge=.4, cloudy=.2, depth=s * .14)
        ink = '#2c2230'
        for e in (-1, 1):
            p = [q(e * .38, -.16 + k * .05), q(e * .24, -.16 - k * .08), q(e * .1, -.16 + k * .05)]
            a.wash(spline(p, False) + [q(e * .24, -.16 + k * .03)], ink, volume=0)
            a.line(p, s * .04, ink, 1, False)
            a.line([q(e * .42, -.34 + (0 if k > 0 else .06)), q(e * .24, -.42), q(e * .09, -.36 - (0 if k > 0 else .07))], s * .035, dark(c, .55), 1)
        mouth = spline([q(-.3, .18), q(0, .25), q(.3, .18), q(.18, .42), q(0, .49), q(-.18, .42)], tension=.45) if k > 0 else spline([q(-.26, .44), q(-.14, .25), q(0, .19), q(.14, .25), q(.26, .44), q(0, .33)], tension=.45)
        a.wash(mouth, ink, volume=0)
        a.line([q(0, -.1), q(.03, .04), q(-.02, .09)], s * .025, dark(c, .4), .8)
        if k < 0:
            a.wash(spline([q(.27, -.04), q(.21, .1), q(.27, .16), q(.33, .1)]), '#d5ecfa', '#7fb0d6', '#ffffff', volume=.6)


def camera(a, x, y, s, color='#3a3f4a', leather='#a8643c'):
    def q(u, v):
        return x + u * s, y + v * s
    metal(a, quad(q(-.3, -.72), q(.3, -.72), q(.4, -.48), q(-.4, -.48)), SILVER)
    metal(a, quad(q(-.82, -.62), q(-.54, -.62), q(-.54, -.48), q(-.82, -.48)), SILVER)
    metal(a, quad(q(.56, -.6), q(.8, -.6), q(.8, -.48), q(.56, -.48)), ('#c43d46', '#7c1f28', '#f2a0a0'))
    body = spline([q(-.96, -.44), q(-.9, -.5), q(.9, -.5), q(.96, -.44), q(.96, .54), q(.9, .6), q(-.9, .6), q(-.96, .54)], tension=.3)
    metal(a, body, SILVER, depth=s * .08)
    a.wash(quad(q(-.95, -.26), q(.95, -.26), q(.95, .4), q(-.95, .4)), leather, dark(leather, .4), light(leather, .3), volume=.3, edge=.3, cloudy=.4)
    metal(a, quad(q(-.16, -.66), q(.16, -.66), q(.16, -.53), q(-.16, -.53)), ('#4b5a70', '#1f2733', '#b7cbe0'))
    metal(a, ring(*q(0, .08), s * .47), SILVER, depth=s * .08)
    a.wash(ring(*q(0, .08), s * .39), color, '#0c0e13', light(color, .4), volume=-.9)
    a.wash(ring(*q(0, .08), s * .29), '#26415f', '#070b12', '#5f8fc0', volume=1.0)
    a.wash(ring(*q(0, .08), s * .16), '#101826', volume=.3)
    a.wash(ring(*q(-.1, -.04), s * .07), '#ffffff', volume=0, edge=0, opacity=.85)
    a.wash(ring(*q(.1, .19), s * .035), '#bfe0ff', volume=0, edge=0, opacity=.7)
    metal(a, ring(*q(.74, -.38), s * .05), GOLD)


def tooth(a, x, y, s):
    """A milk tooth that is glad"""
    def q(u, v):
        return x + u * s, y + v * s
    form = spline([q(0, -.66), q(-.36, -.84), q(-.72, -.6), q(-.72, -.1), q(-.56, .34), q(-.46, .86), q(-.26, .9), q(-.14, .42), q(0, .28), q(.14, .42), q(.26, .9), q(.46, .86), q(.56, .34), q(.72, -.1), q(.72, -.6), q(.36, -.84)], tension=.45)
    a.wash(form, '#fbfaf4', '#a9bed0', '#ffffff', volume=.9, edge=.5, cloudy=.12, depth=s * .2)
    for k in (-1, 1):
        a.wash(ring(*q(k * .26, -.22), s * .07, s * .09), '#33303c', volume=0)
        a.wash(ring(*q(k * .26 - .02, -.26), s * .025), '#ffffff', volume=0, edge=0)
        a.cloudlet(ring(*q(k * .44, -.02), s * .1, s * .07), '#f5a3a3', s * .03, .7, .2)
    a.line([q(-.16, -.05), q(-.07, .05), q(.07, .05), q(.16, -.05)], s * .035, '#33303c', 1)
    a.cloudlet(spline([q(-.52, -.56), q(-.36, -.66), q(-.4, -.3), q(-.56, -.16)]), '#ffffff', s * .03, .9, .1)
