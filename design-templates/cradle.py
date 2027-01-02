# Paints what belongs to a baby: the stork, a pram, a bottle, small clothes, toys, and a few things for the first birthday.
"""exports: stork, swaddled, pram, pacifier, bottle, onesie, bootees, rattle, footprints, mobile, duck, moon_bear, washing_line, rocking_horse,
         curl_and_scissors, dinosaur
used_by: paint-pictures.py
related: fauna.py has the bears, props.py clouds, stars and balloons, honors.py metal, watercolor.py Paint and its forms
rules:   x, y is the middle if nothing else is said, s about half of the size. No letters: words are texts
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | baby templates | created
"""

import math

from botanica import dark, light, mix, polar
from fauna import eye, teddy_sleeping
from honors import GOLD, SILVER, metal
from props import bow, cloud, heart, heart_points, quad, star
from watercolor import ring, spline

CREAM = '#fbf3e6'


def _q(x, y, s, turn=0):
    c, k = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    return lambda u, v: (x + (u * c - v * k) * s, y + (u * k + v * c) * s)


def hoop(a, points, width, color, opacity=1.0):
    """A ring of wire or plastic, the same width all around"""
    a.line(points + points[:2], width, color, opacity, False, False)


def _sleeping_face(a, x, y, s, skin='#f6d3bd', turn=0):
    q = _q(x, y, s, turn)
    a.wash(ring(x, y, s, s * .96), skin, '#dba58c', '#fff0e4', volume=.7, edge=.3, cloudy=.15)
    for k in (-1, 1):
        a.line([q(k * .4 + math.cos(math.radians(d)) * .17, .02 + math.sin(math.radians(d)) * .11) for d in (10, 50, 90, 130, 170)], s * .05, '#5a3d34', .9, False)
        a.glow(*q(k * .56, .3), s * .28, '#ee8f86', .6)
    a.wash(ring(*q(0, .2), s * .07, s * .05), '#e9ae97', volume=.4, edge=.4)
    a.line([q(-.13, .42), q(0, .49), q(.13, .42)], s * .05, '#b4605a', .9)
    a.line([q(-.02, -.9), q(.12, -.72), q(.02, -.62), q(-.08, -.72)], s * .05, '#a9795a', .85)


def _dotted(a, p, x, y, w, h, step, r, color):
    for j in range(int(h / step) + 1):
        for i in range(int(w / step) + 1):
            a.wash(ring(x + (i + (j % 2) * .5) * step, y + j * step, r), color, volume=.1, edge=.2, inside=p)


def swaddled(a, x, y, s, cloth='#f6c6c9', turn=0):
    """A sleeping baby in a blanket, 2 s high"""
    q = _q(x, y, s, turn)
    p = spline([q(0, -1), q(-.42, -.9), q(-.6, -.5), q(-.56, .1), q(-.36, .7), q(0, 1), q(.36, .7), q(.56, .1), q(.6, -.5), q(.42, -.9)])
    a.wash(p, cloth, dark(cloth, .3), light(cloth, .6), volume=.9, edge=.4, depth=s * .2)
    _dotted(a, p, x - s * .7, y - s, s * 1.4, s * 2, s * .2, s * .026, light(cloth, .7))
    a.wash(ring(*q(0, -.5), s * .44, s * .42), dark(cloth, .14), volume=-.4, edge=.3)
    _sleeping_face(a, *q(0, -.48), s * .36, turn=turn)
    a.wash(spline([q(-.58, -.3), q(-.2, .0), q(.3, .5), q(.34, .74), q(.02, .99), q(-.36, .7), q(-.56, .14)]), light(cloth, .16), dark(cloth, .28), light(cloth, .7), volume=.7, edge=.45)
    a.wash(spline([q(.58, -.28), q(.24, .02), q(-.14, .32), q(-.44, .5), q(-.3, .76), q(0, .98), q(.36, .7), q(.55, .14)]), cloth, dark(cloth, .3), light(cloth, .6), volume=.7, edge=.5)
    bow(a, *q(.02, .3), s * .2, light(cloth, .75), .9)


def stork(a, x, y, s, cloth='#f4b9c0'):
    """It stands, with a baby in a cloth. y: its feet. s: a third of its height"""
    q = _q(x, y, s)
    red, white = '#e9784a', '#fdfcf8'
    for k, f in ((-.12, 0), (.2, .06)):
        a.line([q(k, -1.1), q(k + .03, -.55), q(k, -.03 - f)], s * .07, red, 1, False, False)
        a.wash(ring(*q(k + .02, -.56 - f / 2), s * .06), red, volume=.6)
        for t in (-.22, -.05, .14):
            a.line([q(k, -.05 - f), q(k + t - .08, .03 - f)], s * .055, red, 1, False, False)
    a.wash(spline([q(.5, -1.5), q(1.02, -1.12), q(1.2, -.84), q(.86, -.92), q(.5, -1.1)]), '#3a4256', volume=.8, edge=.4)
    body = spline([q(-.62, -1.72), q(-.66, -1.34), q(-.4, -1.05), q(.1, -.98), q(.6, -1.08), q(.92, -1.1), q(.66, -1.5), q(.2, -1.84), q(-.3, -1.96)])
    a.wash(body, white, '#b4c2d4', '#ffffff', volume=.9, edge=.5, depth=s * .2)
    neck = spline([q(-.24, -1.7), q(-.66, -1.62), q(-.72, -1.98), q(-.48, -2.3), q(-.54, -2.6), q(-.78, -2.72), q(-.98, -2.58), q(-.96, -2.34), q(-.82, -2.22), q(-.92, -1.9), q(-.84, -1.5), q(-.5, -1.2), q(-.16, -1.4)])
    a.wash(neck, white, '#b4c2d4', '#ffffff', volume=.8, edge=.45, depth=s * .1)
    wing = spline([q(-.4, -1.7), q(.1, -1.78), q(.62, -1.46), q(1.02, -1.08), q(.6, -1.12), q(.1, -1.14), q(-.3, -1.32)])
    a.wash(wing, '#f2f4f7', '#9fb0c6', '#ffffff', volume=.9, edge=.5)
    for i, (u, v) in enumerate(((.98, -1.06), (.78, -1.05), (.56, -1.06), (.34, -1.08))):
        a.wash(spline([q(u - .5, v - .25), q(u - .2, v - .2), q(u + .03, v), q(u - .2, v + .02), q(u - .46, v - .08)]), '#39425a' if i < 3 else '#57627c', '#1f2536', '#7d8aa6', volume=.7, edge=.4)
    for i in range(3):
        a.line([q(-.24 + i * .2, -1.62 + i * .06), q(-.1 + i * .2, -1.5 + i * .06), q(.08 + i * .2, -1.5 + i * .08)], s * .022, '#9fb0c6', .7)
    a.wash(spline([q(-.9, -2.58), q(-.94, -2.42), q(-1.3, -2.24), q(-1.9, -2.02), q(-1.34, -2.4)], tension=.3), red, dark(red, .35), light(red, .5), volume=.8, edge=.4)
    a.line([q(-.94, -2.5), q(-1.34, -2.32), q(-1.84, -2.04)], s * .016, dark(red, .5), .7)
    eye(a, *q(-.76, -2.52), s * .05)
    a.glow(*q(-.66, -2.4), s * .11, '#f2a09a', .6)
    bx, by = q(-1.52, -1.3)
    a.wash(spline([q(-1.56, -2.2), q(-1.44, -2.22), q(-1.2, -1.5), q(-1.52, -1.34), q(-1.86, -1.5)]), cloth, dark(cloth, .3), light(cloth, .6), volume=.8, edge=.5)
    for u in (-1.66, -1.5, -1.36):
        a.line([q(-1.5, -2.1), q((u - 1.5) / 2, -1.86), q(u, -1.6)], s * .02, dark(cloth, .3), .6)
    p = spline([q(-2.0, -1.36), q(-1.84, -1.62), q(-1.5, -1.68), q(-1.16, -1.6), q(-1.02, -1.32), q(-1.2, -.96), q(-1.52, -.84), q(-1.84, -.98)])
    a.wash(p, cloth, dark(cloth, .32), light(cloth, .65), volume=1.0, edge=.45, depth=s * .2)
    _dotted(a, p, bx - s * .6, by - s * .4, s * 1.2, s, s * .17, s * .024, light(cloth, .7))
    _sleeping_face(a, bx, by - s * .1, s * .27)
    a.wash(spline([q(-2.0, -1.3), q(-1.76, -1.16), q(-1.5, -1.12), q(-1.24, -1.16), q(-1.02, -1.28), q(-1.2, -.95), q(-1.52, -.83), q(-1.84, -.97)]), light(cloth, .14), dark(cloth, .3), light(cloth, .7), volume=.7, edge=.4)


def _wheel(a, x, y, r, tire='#5b5f6d'):
    hoop(a, ring(x, y, r * .9), r * .2, tire, 1)
    for i in range(8):
        a.line([(x, y), polar(x, y, i * 45 + 10, r * .84)], r * .05, '#b9bec9', 1, False, False)
    hoop(a, ring(x, y, r * .78), r * .05, '#dfe2e8', 1)
    metal(a, ring(x, y, r * .2), SILVER)


def pram(a, x, y, s, color='#8fb0cf', lining=CREAM):
    """y: the foot of its wheels"""
    q = _q(x, y, s)
    for k in (-1, 1):
        a.line([q(-k * .5, -.72), q(k * .46, -.3)], s * .06, '#a9afbb', 1, False, False)
    a.line([q(.78, -1.0), q(1.06, -1.3), q(1.3, -1.42)], s * .06, '#a9afbb', 1, False)
    a.line([q(1.2, -1.38), q(1.42, -1.47)], s * .1, '#8a5f43', 1, False, False)
    hood = [q(-.1, -1.05)] + [polar(*q(-.1, -1.05), d, s * .86) for d in range(180, 289, 6)]
    a.wash(hood, color, dark(color, .36), light(color, .5), volume=.9, edge=.45, depth=s * .2)
    for d in (205, 230, 255):
        a.line([q(-.1, -1.05), polar(*q(-.1, -1.05), d, s * .85)], s * .022, dark(color, .35), .6, False, False)
    for d in range(184, 288, 13):
        a.wash(ring(*polar(*q(-.1, -1.05), d, s * .87), s * .085), lining, dark(lining, .16), '#ffffff', volume=.6, edge=.35)
    tub = spline([q(-.97, -1.08), q(-.9, -.7), q(-.6, -.44), q(0, -.38), q(.56, -.46), q(.8, -.72), q(.86, -1.08), q(.3, -1.04), q(-.4, -1.04)], tension=.45)
    a.wash(tub, color, dark(color, .36), light(color, .5), volume=.9, edge=.45, depth=s * .2)
    _dotted(a, tub, x - s * .9, y - s * .98, s * 1.8, s * .6, s * .2, s * .03, light(color, .65))
    for i in range(12):
        a.wash(ring(*q(-.92 + i * .16, -1.07), s * .09, s * .08), lining, dark(lining, .16), '#ffffff', volume=.6, edge=.35)
    bow(a, *q(-.1, -.72), s * .17, lining, .8)
    for k in (-.55, .5):
        _wheel(a, *q(k, -.3), s * .3)


def pacifier(a, x, y, s, color='#f2b3a8', turn=-18):
    q = _q(x, y, s, turn)
    hoop(a, ring(*q(0, .52), s * .36), s * .12, dark(color, .12), 1)
    hoop(a, [(u - s * .02, v - s * .02) for u, v in ring(*q(0, .52), s * .36)], s * .035, light(color, .6), .9)
    teat = spline([q(-.14, -.16), q(-.15, -.42), q(-.27, -.68), q(-.16, -.94), q(0, -1.0), q(.16, -.94), q(.27, -.68), q(.15, -.42), q(.14, -.16)])
    a.wash(teat, '#f3dcb9', '#cfa675', '#fffaf0', volume=1.0, edge=.4, opacity=.95)
    shield = spline([q(-.86, .0), q(-.7, -.24), q(-.34, -.26), q(0, -.17), q(.34, -.26), q(.7, -.24), q(.86, 0), q(.66, .27), q(.3, .28), q(0, .2), q(-.3, .28), q(-.66, .27)])
    a.wash(shield, color, dark(color, .32), light(color, .65), volume=1.0, edge=.4, depth=s * .1)
    for k in (-1, 1):
        a.wash(heart_points(*q(k * .55, .01), s * .1, turn), light(color, .75), volume=.2)
    a.wash(ring(*q(0, .12), s * .2, s * .17, turn), light(color, .25), dark(color, .25), '#ffffff', volume=1.0, edge=.4)


def bottle(a, x, y, s, color='#9cc3dc', milk='#fffaf0', turn=0):
    """2 s high"""
    q = _q(x, y, s, turn)
    teat = spline([q(-.15, -.52), q(-.15, -.68), q(-.08, -.78), q(-.08, -.92), q(0, -1.0), q(.08, -.92), q(.08, -.78), q(.15, -.68), q(.15, -.52)])
    a.wash(teat, '#f3dcb9', '#cfa675', '#fffaf0', volume=1.0, edge=.4)
    glass = spline([q(-.26, -.34), q(-.38, -.16), q(-.36, .3), q(-.38, .78), q(-.3, .97), q(0, 1.0), q(.3, .97), q(.38, .78), q(.36, .3), q(.38, -.16), q(.26, -.34)], tension=.4)
    a.wash(glass, '#e6f0f4', '#a7c0cc', '#ffffff', volume=.8, edge=.55)
    full = spline([q(-.345, .02), q(-.33, .3), q(-.345, .76), q(-.27, .92), q(0, .95), q(.27, .92), q(.345, .76), q(.33, .3), q(.345, .02), q(0, .05)], tension=.4)
    a.wash(full, milk, '#dcc9a8', '#ffffff', volume=.7, edge=.3)
    for i in range(5):
        a.line([q(.1, .14 + i * .15), q(.26 if i % 2 == 0 else .2, .14 + i * .15)], s * .024, color, 1, False, False)
    a.wash(heart_points(*q(-.1, .5), s * .12, turn), color, volume=.5)
    a.line([q(-.28, -.1), q(-.29, .3), q(-.28, .7)], s * .05, '#ffffff', .8)
    a.wash(quad(q(-.31, -.56), q(.31, -.56), q(.33, -.32), q(-.33, -.32)), color, dark(color, .35), light(color, .6), volume=1.0, edge=.45, depth=s * .09)
    for i in range(7):
        a.line([q(-.24 + i * .08, -.53), q(-.25 + i * .083, -.36)], s * .018, dark(color, .3), .5, False, False)


def _onesie(a, x, y, s, color='#f4c3c8', sign='heart', turn=0, second=CREAM):
    q = _q(x, y, s, turn)
    p = spline([q(-.3, -.9), q(-.56, -.78), q(-.98, -.36), q(-.72, -.08), q(-.52, -.24), q(-.5, .3), q(-.52, .54), q(-.26, .7), q(-.16, .92), q(.16, .92), q(.26, .7), q(.52, .54), q(.5, .3), q(.52, -.24), q(.72, -.08), q(.98, -.36), q(.56, -.78), q(.3, -.9), q(0, -.72)], tension=.32)
    a.wash(p, color, dark(color, .28), light(color, .6), volume=.7, edge=.5, depth=s * .14)
    for r in (((-.97, -.34), (-.73, -.1)), ((.97, -.34), (.73, -.1)), ((-.5, .55), (-.19, .89)), ((.5, .55), (.19, .89))):
        a.line([q(*r[0]), q(*r[1])], s * .07, second, 1, False, False)
    a.line([q(-.32, -.89), q(-.16, -.73), q(0, -.68), q(.16, -.73), q(.32, -.89)], s * .07, second, 1, False)
    for k in (-.09, 0, .09):
        a.wash(ring(*q(k, .84), s * .025), '#ffffff', '#99aaaa', volume=.6)
    if sign == 'heart':
        a.wash(heart_points(*q(0, .0), s * .2, turn), second, dark(second, .2), '#ffffff', volume=.6, edge=.5)
    elif sign == 'star':
        star(a, *q(0, .0), s * .24, '#f0cf7e', turn)
    elif sign == 'stripes':
        for i in range(5):
            a.line([q(-.49, -.3 + i * .2), q(0, -.27 + i * .2), q(.49, -.3 + i * .2)], s * .045, second, .9, False, inside=p)


def onesie(a, x, y, s, color='#f4c3c8', sign='heart', turn=0, second=CREAM):
    _onesie(a, x, y, s, color, sign, turn, second)


def _sock(a, x, y, s, color, flip=1, turn=0, band=CREAM):
    q0 = _q(x, y, s, turn)
    def q(u, v):
        return q0(u * flip, v)
    p = spline([q(-.4, -.8), q(-.38, -.1), q(-.5, .4), q(-.3, .76), q(.2, .78), q(.74, .74), q(.9, .44), q(.66, .14), q(.3, .04), q(.22, -.3), q(.26, -.8)], tension=.42)
    a.wash(p, color, dark(color, .3), light(color, .55), volume=.9, edge=.45, depth=s * .18)
    for i in range(7):
        a.line([q(-.34 + i * .18, .62 - (i % 2) * .05), q(-.26 + i * .18, .68), q(-.18 + i * .18, .62)], s * .03, light(color, .6), .8)
    a.wash(spline([q(-.46, -.96), q(.32, -.96), q(.34, -.62), q(-.48, -.62)], tension=.3), band, dark(band, .18), '#ffffff', volume=.7, edge=.4)
    for i in range(6):
        a.line([q(-.38 + i * .13, -.9), q(-.39 + i * .13, -.68)], s * .025, dark(band, .16), .7, False, False)


def bootees(a, x, y, s, color='#a9c7de'):
    """A pair of knitted ones. y: their soles"""
    _sock(a, x + s * .42, y - s * .9, s * .72, dark(color, .06), 1, 6)
    bow(a, x + s * .5, y - s * 1.08, s * .19, CREAM, .8)
    _sock(a, x - s * .4, y - s * .58, s * .74, color, 1, 0)
    bow(a, x - s * .32, y - s * .74, s * .2, CREAM, .8)


def rattle(a, x, y, s, color='#f0cf7e', second='#9fc4b4', turn=32):
    q = _q(x, y, s, turn)
    hoop(a, ring(*q(0, .78), s * .2), s * .09, second, 1)
    a.wash(quad(q(-.09, -.12), q(.09, -.12), q(.08, .6), q(-.08, .6)), '#e6c08c', '#a9794a', '#fdf0d6', volume=1.1, edge=.4)
    for v, c in ((.02, color), (.2, second), (.38, color)):
        a.wash(ring(*q(0, v), s * .14, s * .085, turn), c, volume=1.0, edge=.4)
    p = ring(*q(0, -.5), s * .44)
    a.wash(p, color, dark(color, .34), light(color, .65), volume=1.1, edge=.4, depth=s * .16)
    a.wash([q(-.5, -.62), q(.5, -.62), q(.5, -.38), q(-.5, -.38)], CREAM, '#d8c5a6', '#ffffff', volume=.3, edge=.2, inside=p)
    for k in (-.28, 0, .28):
        a.wash(heart_points(*q(k, -.5), s * .08, turn), second, volume=.4)
    a.glow(*q(-.16, -.76), s * .16, '#ffffff', .7)
    for d in (-58, -30, 196, 224):
        p0 = _q(*q(0, -.5), s, 0)(0, 0)
        a.line([polar(*p0, d, s * .56), polar(*p0, d, s * .7)], s * .035, dark(color, .15), .8, False, False)


def footprints(a, x, y, s, color='#f0a9b2'):
    for k in (-1, 1):
        q0 = _q(x + k * s * .5, y + (s * .1 if k > 0 else -s * .06), s, k * 9)
        def q(u, v):
            return q0(u * k, v)
        sole = spline([q(-.1, -.4), q(-.3, -.28), q(-.3, .02), q(-.19, .34), q(-.2, .66), q(-.02, .86), q(.17, .76), q(.2, .48), q(.18, .16), q(.28, -.14), q(.17, -.38)])
        a.wash(sole, color, dark(color, .25), light(color, .5), volume=.5, edge=.55, cloudy=.5)
        for u, v, r in ((-.24, -.57, .125), (-.03, -.66, .095), (.12, -.63, .08), (.24, -.54, .07), (.33, -.42, .058)):
            a.wash(ring(*q(u, v), s * r * .92, s * r * 1.1), color, dark(color, .25), light(color, .5), volume=.5, edge=.55, cloudy=.5)


def mobile(a, x, y, s, blue='#a9c3de', pink='#f3bcc0'):
    """It hangs: y is its upper end, 2 s wide"""
    q = _q(x, y, s)
    a.line([q(0, 0), q(0, .36)], s * .02, '#b79b76', 1, False, False)
    for k in (-1, 1):
        a.line([q(0, .3), q(k * .5, .42), q(k * .96, .62)], s * .05, '#c9a273', 1, False)
        a.wash(ring(*q(k * .97, .63), s * .045), '#e0bf8d', volume=.8)
    a.wash(ring(*q(0, .3), s * .09), '#e0bf8d', '#a07444', '#fdf0d6', volume=1.0)
    for u, top, low in ((-.94, .64, 1.16), (-.48, .42, 1.5), (0, .38, 1.02), (.48, .42, 1.46), (.94, .64, 1.1)):
        a.line([q(u, top), q(u, low)], s * .012, '#b79b76', .9, False, False)
        for t in (.35, .62):
            a.wash(ring(*q(u, top + (low - top) * t), s * .03), (pink, '#f0cf7e', blue)[int(abs(u) * 10 + t * 10) % 3], volume=.8)
    star(a, *q(-.94, 1.3), s * .17)
    cloud(a, *q(-.48, 1.62), s * .22, '#e9f0f7')
    moon = [polar(*q(0, 1.24), d, s * .26) for d in range(50, 311, 8)] + [polar(*q(.1, 1.2), d, s * .2) for d in range(306, 52, -8)]
    a.wash(moon, '#f0cf7e', '#c2953c', '#fff3cb', volume=.9, edge=.45, depth=s * .07)
    a.wash(heart_points(*q(.48, 1.6), s * .17), pink, volume=.9, edge=.45)
    star(a, *q(.94, 1.24), s * .17, blue)


def duck(a, x, y, s, color='#f9cf4d'):
    """A rubber duck. y: its foot"""
    q = _q(x, y, s)
    body = spline([q(-.9, -.72), q(-.94, -.3), q(-.62, 0), q(0, .04), q(.6, -.02), q(.92, -.34), q(1.1, -.92), q(.72, -.8), q(.3, -.78), q(-.3, -.86)])
    a.wash(body, color, '#dc9420', '#fff3b8', volume=1.1, edge=.35, depth=s * .24)
    head = ring(*q(-.42, -1.22), s * .52)
    a.wash(head, color, '#dc9420', '#fff3b8', volume=1.0, edge=.3, depth=s * .2)
    a.glow(*q(-.4, -.84), s * .36, color, .9, s * .2)
    a.wash(spline([q(-.02, -.62), q(.44, -.62), q(.84, -.6), q(.6, -.3), q(.2, -.2), q(-.06, -.36)]), mix(color, '#f0b02f', .5), '#c9811a', '#ffeaa0', volume=.9, edge=.5)
    a.wash(spline([q(-.84, -1.2), q(-1.1, -1.24), q(-1.3, -1.14), q(-1.12, -1.0), q(-.84, -1.0)]), '#f0813a', '#b4501c', '#ffc38f', volume=1.0, edge=.4)
    a.line([q(-.86, -1.1), q(-1.06, -1.1), q(-1.24, -1.13)], s * .025, '#a04a1c', .8)
    eye(a, *q(-.6, -1.32), s * .075)
    a.glow(*q(-.56, -1.1), s * .16, '#f08a5a', .55)
    a.glow(*q(-.5, -1.52), s * .2, '#ffffff', .7)
    a.line([q(-.42, -1.72), q(-.34, -1.88), q(-.22, -1.84)], s * .06, color, 1)


def moon_bear(a, x, y, s, color='#f2d58c'):
    """A bear that sleeps on the moon"""
    moon = [polar(x, y, d, s) for d in range(32, 293, 5)] + [polar(x + s * .34, y - s * .24, d, s * .8) for d in range(283, 41, -5)]
    a.wash(moon, color, '#c99c48', '#fff6d8', volume=.9, edge=.4, depth=s * .2, cloudy=.35)
    for u, v, r in ((-.72, .1, .08), (-.5, .55, .1), (-.66, -.3, .055), (-.05, .84, .06)):
        a.wash(ring(x + u * s, y + v * s, r * s), dark(color, .12), volume=-.5, edge=.3, opacity=.7)
    teddy_sleeping(a, x + s * .2, y + s * .58, s * .5)
    for u, v, r in ((.5, -.62, .1), (.86, -.3, .07), (.2, -.84, .06)):
        star(a, x + u * s, y + v * s, r * s)


def washing_line(a, x, y, s, colors=('#f4c3c8', '#a9c7de', '#f3dfae')):
    """Small clothes on a rope, 2 s wide. y: where the rope begins"""
    def rope(t):
        return x - s + 2 * s * t, y + s * .1 * 4 * t * (1 - t)
    a.line([rope(i / 20) for i in range(21)], s * .012, '#b79b76', 1, False, False)
    things = ((.13, 'sock', colors[1]), (.35, 'onesie', colors[0]), (.58, 'bib', colors[2]), (.78, 'onesie', colors[1]), (.94, 'sock', colors[0]))
    for i, (t, kind, c) in enumerate(things):
        u, v = rope(t)
        if kind == 'onesie':
            _onesie(a, u, v + s * .19, s * .21, c, 'heart' if i == 1 else 'star')
            pegs = (-.085, .085)
        elif kind == 'sock':
            _sock(a, u, v + s * .1, s * .105, c, 1)
            pegs = (-.01,)
        else:
            p = spline([(u - s * .07, v), (u - s * .13, v + s * .08), (u - s * .12, v + s * .24), (u, v + s * .31), (u + s * .12, v + s * .24), (u + s * .13, v + s * .08), (u + s * .07, v), (u, v + s * .08)], tension=.4)
            a.wash(p, c, dark(c, .28), light(c, .5), volume=.6, edge=.5)
            a.wash(ring(u, v + s * .19, s * .045), '#ffffff', volume=.3)
            pegs = (-.075, .075)
        for k in pegs:
            a.wash(quad((u + k * s - s * .011, v - s * .035), (u + k * s + s * .011, v - s * .035), (u + k * s + s * .013, v + s * .03), (u + k * s - s * .013, v + s * .03)), '#d9ab74', '#9a6a3a', '#f7e2c0', volume=.8, edge=.5)


def rocking_horse(a, x, y, s, color='#e9cfae', mane='#a9744a', saddle='#8fb0cf'):
    """y: its foot"""
    q = _q(x, y, s)
    wood = '#c98f58'
    for u0, u1 in ((-.5, -.56), (.44, .5), (-.3, -.22), (.3, .24)):
        a.line([q(u0, -.86), q(u1, -.14)], s * .17, dark(color, .1 if abs(u0) < .4 else 0), 1, False, False)
        a.line([q(u1, -.26), q(u1 * 1.01, -.14)], s * .18, mane, 1, False, False)
    a.line([q(-1.1, -.34), q(-.7, -.1), q(0, .0), q(.7, -.1), q(1.1, -.34)], s * .11, dark(wood, .15), 1, False)
    a.line([q(-1.1, -.37), q(-.7, -.13), q(0, -.03), q(.7, -.13), q(1.1, -.37)], s * .045, light(wood, .35), .9, False)
    for i in range(3):
        a.line([q(.72, -1.14), q(1.02 + i * .05, -1.16 + i * .08), q(1.08 - i * .02, -.74 + i * .05)], s * .11, mix(mane, '#7a4a2a', i * .3), 1, 'end')
    body = spline([q(-.66, -1.2), q(-.7, -.9), q(-.4, -.76), q(.3, -.76), q(.66, -.82), q(.78, -1.08), q(.5, -1.26), q(0, -1.2), q(-.3, -1.28)])
    a.wash(body, color, dark(color, .32), light(color, .6), volume=1.0, edge=.4, depth=s * .18)
    neck = spline([q(-.26, -1.1), q(-.34, -1.6), q(-.5, -1.9), q(-.62, -2.1), q(-.74, -1.92), q(-1.08, -1.6), q(-1.12, -1.44), q(-.94, -1.38), q(-.72, -1.5), q(-.7, -1.2), q(-.6, -.94)])
    a.wash(neck, color, dark(color, .32), light(color, .6), volume=.9, edge=.4, depth=s * .13)
    for i in range(7):
        u, v = -.52 + i * .05, -2.02 + i * .14
        a.line([q(u - .1, v - .02), q(u + .1, v + .02), q(u + .16, v + .2)], s * .13, mix(mane, '#7a4a2a', (i % 2) * .3), 1, 'end')
    a.line([q(-.66, -1.98), q(-.78, -1.9), q(-.8, -1.78)], s * .09, mane, 1, 'end')
    eye(a, *q(-.76, -1.74), s * .045)
    a.glow(*q(-.84, -1.56), s * .12, '#ef9a86', .6)
    a.wash(spline([q(-.3, -1.3), q(.0, -1.2), q(.34, -1.3), q(.36, -.98), q(.02, -.88), q(-.3, -.98)], tension=.4), saddle, dark(saddle, .35), light(saddle, .5), volume=.8, edge=.5)
    a.line([q(-.28, -.99), q(.02, -.9), q(.35, -.99)], s * .04, CREAM, 1, False)
    a.wash(heart_points(*q(.03, -1.08), s * .08), CREAM, volume=.4)
    a.line([q(-.98, -1.64), q(-.84, -1.44)], s * .035, saddle, 1, False, False)
    a.line([q(-.9, -1.52), q(-.6, -1.4), q(-.26, -1.24)], s * .03, saddle, 1, False)


def curl_and_scissors(a, x, y, s, ribbon='#a9c7de'):
    """For the first haircut"""
    q = _q(x, y, s)
    for k in (-1, 1):
        t = _q(*q(-.1, -.1), s, k * 17 - 30)
        a.wash(spline([t(-k * .05, .05), t(k * .02, -.5), t(k * .0, -1.05), t(k * .07, -.5), t(k * .08, .05)], tension=.3), SILVER[0], SILVER[1], SILVER[2], volume=1.2, edge=.45)
        hoop(a, ring(*t(-k * .17, .5), s * .19, s * .25, k * 17 - 30), s * .085, GOLD[0], 1)
        hoop(a, ring(*t(-k * .17 - .02, .48), s * .19, s * .25, k * 17 - 30), s * .025, GOLD[2], .9)
        a.line([t(k * .02, .0), t(-k * .09, .27)], s * .09, GOLD[0], 1, False, False)
    metal(a, ring(*q(-.1, -.1), s * .06), GOLD)
    for i in range(6):
        k = (i - 2.5) * .035
        c = ('#b9854f', '#d9ab6c', '#a06f3e')[i % 3]
        a.line([q(.98 + k, -.56), q(1.06 + k, -.24), q(.88 + k * 1.2, .04), q(1.1 + k * 1.4, .32), q(.9 + k * 1.2, .58), q(1.04 + k * .5, .76), q(1.16 + k * .4, .66)], s * .035, c, 1, 'end')
    bow(a, *q(1.02, -.34), s * .22, ribbon, .8)


def dinosaur(a, x, y, s, color='#8fc08a', spikes='#f2a65a'):
    """A friendly one that sits. y: its foot"""
    q = _q(x, y, s)
    a.wash(spline([q(.3, -.62), q(.84, -.42), q(1.3, -.5), q(1.5, -.72), q(1.44, -.3), q(1.0, -.02), q(.3, 0)]), color, dark(color, .34), light(color, .5), volume=.9, edge=.4)
    for u, v, t, r in ((-.36, -2.1, -66, .2), (-.02, -1.94, -40, .23), (.2, -1.62, -16, .24), (.36, -1.22, -6, .26), (.56, -.82, -20, .24), (.86, -.4, -74, .2), (1.16, -.42, -88, .16)):
        p = [polar(*q(u, v), t - 100, s * r * .7), polar(*q(u, v), t, s * r * 1.5), polar(*q(u, v), t + 100, s * r * .7)]
        a.wash(spline(p, tension=.35), spikes, dark(spikes, .3), light(spikes, .5), volume=.8, edge=.4)
    a.wash(spline([q(-.5, -1.44), q(-.62, -.8), q(-.56, -.2), q(-.1, 0), q(.4, -.04), q(.6, -.5), q(.44, -1.1), q(.14, -1.7)]), color, dark(color, .34), light(color, .5), volume=1.0, edge=.4, depth=s * .25)
    a.wash(spline([q(-.44, -1.2), q(-.54, -.7), q(-.4, -.22), q(-.06, -.12), q(.12, -.5), q(.02, -1.05)]), '#f6efc9', '#cdbf84', '#fffdf0', volume=.6, edge=.25)
    for i in range(4):
        a.line([q(-.46 + i * .01, -.98 + i * .2), q(-.2, -.93 + i * .2), q(.04, -.97 + i * .2)], s * .022, '#cdbf84', .8)
    a.wash(spline([q(-.98, -1.76), q(-.86, -2.1), q(-.46, -2.3), q(.02, -2.16), q(.16, -1.78), q(-.02, -1.46), q(-.46, -1.36), q(-.88, -1.46)]), color, dark(color, .34), light(color, .5), volume=1.0, edge=.35, depth=s * .2)
    for u, v in ((-.1, -2.0), (.0, -1.86), (.28, -1.0), (.34, -.76), (.14, -1.3)):
        a.wash(ring(*q(u, v), s * .06, s * .05), dark(color, .2), volume=.3, edge=.3)
    eye(a, *q(-.5, -1.94), s * .085)
    a.glow(*q(-.42, -1.7), s * .15, '#f08a7a', .6)
    a.wash(ring(*q(-.88, -1.8), s * .025), dark(color, .5), volume=0)
    a.line([q(-.9, -1.6), q(-.7, -1.52), q(-.5, -1.56), q(-.42, -1.64)], s * .035, dark(color, .55), .9)
    for k, u in ((-1, -.42), (1, .28)):
        a.wash(ring(*q(u, -.1), s * .3, s * .17), light(color, .06), dark(color, .34), light(color, .5), volume=.9, edge=.45)
        for i in (-1, 0, 1):
            a.wash(ring(*q(u - .16 + i * .09, -.02), s * .035), '#fffaf0', volume=.3)
    a.line([q(-.36, -1.04), q(-.7, -.9)], s * .17, dark(color, .14), 1, False, False)
    a.line([q(.14, -1.02), q(-.2, -.84)], s * .19, dark(color, .2), 1, False, False)
    a.line([q(.13, -1.04), q(-.2, -.86)], s * .15, light(color, .04), 1, False, False)
