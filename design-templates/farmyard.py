# Paints animals of a farm and of the sea, food, and things of a trade or a hobby.
"""exports: cow, pig, sheep, hen, dog, cat, whale, octopus, fish, bee, caterpillar, pizza, ice_cream, jar, grapes, red_eggs, suitcase,
         bicycle, robot, violin, wheat, envelope, piggy_bank, watering_can, bucket, scissors_and_comb, fishing_rod, lantern, fir_tree, belt
used_by: paint-pictures.py
related: fauna.py has the animals with fur, goods.py food and things that a shop sells, classroom.py the chick and _eyes()
rules:   y is the foot of a thing that stands and the middle of everything else, s about half of the size. No letters and no brands:
         labels are empty, the words on them are texts of the template
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | templates for every category | created
"""

import math

from botanica import dark, light, mix, polar
from classroom import _eyes, _round
from cradle import hoop
from flora import leaf
from goods import _flame, _lid, _q, _rod, _tall
from honors import GOLD, SILVER, metal, star, wax_seal
from props import bow, daisy, heart_points, quad
from watercolor import petal, ring, spline

DARK = '#3b2f35'


def _cheeks(a, q, u, v, r, s, color='#f3866c'):
    for k in (-1, 1):
        a.glow(*q(k * u, v), s * r, color, .55)


# ---- heads of animals, x, y: the middle ----

def cow(a, x, y, s):
    q = _q(x, y, s)
    for k in (-1, 1):
        _tall(a, spline([q(k * .36, -.72), q(k * .62, -1.0), q(k * .56, -1.2), q(k * .74, -1.0), q(k * .6, -.66)]), '#e9d6ae')
        a.wash(petal(*q(k * .6, -.5), 0 if k > 0 else 180, s * .62, s * .36, .4), '#f7f1ea', '#b9a79c', volume=.8, edge=.4)
        a.wash(petal(*q(k * .68, -.5), 0 if k > 0 else 180, s * .42, s * .2, .4), '#f0b2b0', volume=.4, edge=.2)
    head = spline([q(0, -.86), q(-.5, -.74), q(-.7, -.3), q(-.6, .3), q(-.5, .76), q(0, .96), q(.5, .76), q(.6, .3), q(.7, -.3), q(.5, -.74)])
    a.wash(head, '#fbf7f1', '#c9b9ae', '#ffffff', volume=.9, edge=.35, depth=s * .22)
    a.wash(spline([q(.1, -.84), q(.5, -.74), q(.7, -.3), q(.62, .12), q(.3, .14), q(.1, -.2)]), '#5b4742', '#33262a', '#8d756d', volume=.8, edge=.3, depth=s * .2)
    a.wash(spline([q(0, .24), q(-.5, .36), q(-.58, .66), q(-.36, .96), q(0, 1.02), q(.36, .96), q(.58, .66), q(.5, .36)]), '#f3b5b0', '#cf7f80', '#ffdcd6', volume=.9, edge=.35, depth=s * .16)
    for k in (-1, 1):
        a.wash(ring(*q(k * .22, .56), s * .07, s * .1, k * 14), '#a85e62', volume=.3)
    a.line([q(-.2, .8), q(0, .88), q(.2, .8)], s * .04, '#8f4b50', .9)
    for k in (-1, 1):
        a.wash(ring(*q(k * .32, -.16), s * .125), '#fffdf8', volume=.1, edge=.1) if k > 0 else None
    _eyes(a, q, 0, -.16, .32, .09, s, False)
    a.wash(spline([q(-.22, -.78), q(-.1, -.98), q(.02, -.84), q(.14, -1.0), q(.24, -.78), q(.06, -.62), q(-.1, -.66)]), '#6a524b', volume=.8, edge=.3)


def pig(a, x, y, s, color='#f5b6b4'):
    q = _q(x, y, s)
    for k in (-1, 1):
        a.wash(spline([q(k * .3, -.66), q(k * .5, -1.06), q(k * .9, -.9), q(k * .78, -.34)]), dark(color, .06), dark(color, .35), light(color, .4), volume=.9, edge=.4)
        a.wash(spline([q(k * .44, -.64), q(k * .56, -.9), q(k * .78, -.8), q(k * .7, -.5)]), '#e58f92', volume=.3, edge=.2)
    a.wash(spline([q(0, -.8), q(-.6, -.66), q(-.9, -.1), q(-.74, .52), q(-.3, .84), q(.3, .84), q(.74, .52), q(.9, -.1), q(.6, -.66)]), color, '#d98588', '#ffe3df', volume=.9, edge=.35, depth=s * .26)
    a.wash(ring(*q(0, .22), s * .36, s * .27), '#f09c9c', '#c86c70', '#ffd3cd', volume=1.0, edge=.45)
    for k in (-1, 1):
        a.wash(ring(*q(k * .13, .22), s * .06, s * .095), '#9d4f55', volume=.3)
    _eyes(a, q, 0, -.2, .38, .085, s, False)
    _cheeks(a, q, .62, .2, .2, s)
    a.line([q(-.2, .6), q(0, .69), q(.2, .6)], s * .045, '#a5545a', .9)


def sheep(a, x, y, s, wool='#fbf6ee'):
    q = _q(x, y, s)
    for i in range(13):
        d = i * 360 / 13
        a.wash(ring(*polar(*q(0, -.1), d, s * .7), s * .3), wool, '#c8baa8', '#ffffff', volume=.9, edge=.3)
    a.wash(ring(*q(0, -.1), s * .74), wool, volume=.1, edge=0)
    for k in (-1, 1):
        a.wash(petal(*q(k * .42, -.1), 24 if k > 0 else 156, s * .58, s * .3, .2), '#e3b9a0', '#b07f68', volume=.8, edge=.4)
    a.wash(spline([q(0, -.5), q(-.4, -.38), q(-.48, .1), q(-.34, .6), q(0, .78), q(.34, .6), q(.48, .1), q(.4, -.38)]), '#f4d5c0', '#c99a82', '#fff3ea', volume=.9, edge=.35, depth=s * .18)
    for u, v, r in ((-.24, -.56, .22), (.04, -.66, .25), (.3, -.54, .2)):
        a.wash(ring(*q(u, v), s * r), wool, '#c8baa8', '#ffffff', volume=.9, edge=.3)
    _eyes(a, q, 0, .06, .22, .08, s, False)
    _cheeks(a, q, .3, .3, .16, s)
    a.wash(spline([q(-.1, .34), q(.1, .34), q(0, .46)]), '#c9757a', volume=.5)
    a.line([q(-.13, .56), q(0, .62), q(.13, .56)], s * .035, '#8f5450', .9)


def hen(a, x, y, s, color='#f4ede2'):
    """She looks to the left. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * .7, s * .06), '#6a5a4a', s * .03, .3, .1)
    for u in (-.14, .2):
        a.line([q(u, -.34), q(u, -.03)], s * .06, '#e8973a', 1, False, False)
        for d in (150, 180, 20):
            a.line([q(u, -.05), polar(*q(u, -.05), d, s * .16)], s * .05, '#e8973a', 1, False, False)
    for d, l, c in ((-62, 1.02, '#c65b3c'), (-44, 1.06, '#a8472f'), (-28, .98, '#d97b47'), (-12, .84, '#c65b3c')):
        a.wash(petal(*q(.38, -.92), d, s * l * .84, s * .36, .2, 0, .16), c, dark(c, .4), light(c, .5), volume=.8, edge=.45)
    body = spline([q(-.56, -1.62), q(-.76, -1.36), q(-.8, -.8), q(-.5, -.34), q(.1, -.22), q(.62, -.46), q(.86, -1.0), q(.52, -1.06), q(.1, -1.02), q(-.14, -1.3), q(-.26, -1.6)])
    a.wash(body, color, '#bda58c', '#ffffff', volume=.9, edge=.35, depth=s * .24)
    for i in range(3):
        a.wash(petal(*q(-.2, -.84 + i * .03), 14 + i * 16, s * (.84 - i * .12), s * .4, .3), light('#d9b48c', i * .2), '#a8825e', volume=.8, edge=.45)
    for u, v, r in ((-.6, -1.72, .11), (-.44, -1.82, .13), (-.27, -1.74, .11)):
        a.wash(ring(*q(u, v), s * r), '#d8383a', '#9a1f28', '#f58a80', volume=.9, edge=.4)
    a.wash(ring(*q(-.44, -1.52), s * .25), color, '#bda58c', '#ffffff', volume=.6, edge=.2)
    a.wash(spline([q(-.64, -1.56), q(-.94, -1.46), q(-.64, -1.38)]), '#f2a63c', '#c8741c', volume=.8, edge=.4)
    a.wash(spline([q(-.66, -1.4), q(-.58, -1.16), q(-.5, -1.38)]), '#d8383a', volume=.8, edge=.4)
    a.wash(ring(*q(-.5, -1.58), s * .052), DARK, volume=.3)
    a.wash(ring(*q(-.515, -1.6), s * .018), '#ffffff', volume=0, edge=0)


def dog(a, x, y, s, color='#e3b074', ear='#9c633c'):
    q = _q(x, y, s)
    head = spline([q(0, -.8), q(-.54, -.66), q(-.76, -.16), q(-.64, .44), q(-.3, .82), q(.3, .82), q(.64, .44), q(.76, -.16), q(.54, -.66)])
    a.wash(head, color, dark(color, .35), light(color, .5), volume=.9, edge=.35, depth=s * .24)
    a.wash(spline([q(0, -.76), q(-.14, -.4), q(-.16, .1), q(-.46, .34), q(-.34, .76), q(0, .86), q(.34, .76), q(.46, .34), q(.16, .1), q(.14, -.4)]), '#fdf6ea', '#d8c2a6', volume=.6, edge=.15, soft=1.4)
    for k in (-1, 1):
        a.wash(spline([q(k * .44, -.78), q(k * .84, -.72), q(k * 1.02, -.1), q(k * .92, .36), q(k * .7, .3), q(k * .62, -.2)]), ear, dark(ear, .4), light(ear, .4), volume=.9, edge=.4, depth=s * .12)
    _eyes(a, q, 0, -.1, .32, .095, s, False)
    a.wash(spline([q(-.17, .2), q(0, .15), q(.17, .2), q(.1, .34), q(0, .4), q(-.1, .34)]), DARK, '#1c1518', '#a08d90', volume=.9)
    a.wash(spline([q(-.13, .56), q(.13, .56), q(.12, .8), q(0, .9), q(-.12, .8)]), '#ee8489', '#bf5058', volume=.7, edge=.4)
    a.line([q(-.28, .5), q(-.12, .58), q(0, .46), q(.12, .58), q(.28, .5)], s * .045, DARK, .9)


def cat(a, x, y, s, color='#a9a7ad'):
    q = _q(x, y, s)
    for k in (-1, 1):
        a.wash(spline([q(k * .74, -.3), q(k * .8, -1.02), q(k * .22, -.68)], tension=.24), color, dark(color, .35), light(color, .4), volume=.8, edge=.4)
        a.wash(spline([q(k * .66, -.46), q(k * .7, -.84), q(k * .36, -.64)], tension=.24), '#f0b2b0', volume=.3, edge=.2)
    a.wash(spline([q(0, -.74), q(-.54, -.66), q(-.86, -.14), q(-.74, .44), q(-.32, .76), q(.32, .76), q(.74, .44), q(.86, -.14), q(.54, -.66)]), color, dark(color, .35), light(color, .55), volume=.9, edge=.35, depth=s * .24)
    for u, l in ((-.2, .24), (0, .32), (.2, .24)):
        a.line([q(u, -.7), q(u * .8, -.7 + l)], s * .08, dark(color, .35), .8, 'end')
    for k in (-1, 1):
        a.wash(ring(*q(k * .15, .36), s * .22, s * .18), '#fbf8f4', '#cfc8c6', volume=.5, edge=.15, soft=1.2)
        for j in (-1, 0, 1):
            a.line([q(k * .36, .34 + j * .05), q(k * .98, .28 + j * .14)], s * .018, '#ffffff', .9, False, False)
        a.wash(ring(*q(k * .34, -.08), s * .16, s * .17), '#dfe08a', '#a8a84a', volume=.4, edge=.5)
        a.wash(ring(*q(k * .34, -.08), s * .075, s * .145), '#221c22', volume=.2)
        a.wash(ring(*q(k * .34 - .05, -.14), s * .03), '#ffffff', volume=0, edge=0)
    a.wash(spline([q(-.09, .2), q(.09, .2), q(0, .31)]), '#e0858c', volume=.6, edge=.4)
    a.line([q(-.18, .42), q(-.07, .44), q(0, .34), q(.07, .44), q(.18, .42)], s * .035, DARK, .9)


# ---- of the sea and of the garden ----

def whale(a, x, y, s, color='#5f93c4'):
    """It swims to the left"""
    q = _q(x, y, s)
    a.wash(spline([q(.6, .2), q(1.0, -.06), q(1.24, -.42), q(1.02, -.66), q(.98, -.92), q(1.3, -.82), q(1.42, -.58), q(1.6, -.78), q(1.92, -.78), q(1.8, -.52), q(1.5, -.36), q(1.36, .1), q(.9, .5)]), color, dark(color, .35), light(color, .4), volume=.9, edge=.35, depth=s * .1)
    body = spline([q(-1.16, .02), q(-1.02, -.48), q(-.5, -.74), q(.1, -.68), q(.6, -.34), q(1.06, .1), q(.8, .5), q(.2, .7), q(-.5, .7), q(-1.0, .46)])
    a.wash(body, color, dark(color, .4), light(color, .5), volume=.9, edge=.35, depth=s * .3)
    belly = spline([q(-1.12, .18), q(-.6, .26), q(0, .3), q(.5, .36), q(.84, .44), q(.2, .69), q(-.5, .69), q(-1.0, .45)])
    a.wash(belly, '#f3f6f6', '#b8cbd6', volume=.5, edge=.25)
    for i in range(5):
        a.line([q(-.94 + i * .3, .28 + i * .02), q(-.8 + i * .3, .58)], s * .022, '#a9c0ce', .8, False, False)
    a.wash(petal(*q(-.1, .3), 62, s * .6, s * .28, .4), dark(color, .12), dark(color, .45), light(color, .3), volume=.8, edge=.4)
    _eyes(a, _q(x - s * .74, y - s * .04, s), 0, 0, 0, .065, s, False)
    a.glow(*q(-.62, .12), s * .16, '#f3a0a0', .6)
    a.line([q(-1.1, .14), q(-.96, .18), q(-.84, .12)], s * .035, dark(color, .6), .9)
    for d, l in ((-116, .5), (-96, .6), (-74, .5)):
        p = polar(*q(-.4, -.72), d, s * l)
        a.line([q(-.4, -.74), polar(*q(-.4, -.74), d, s * l * .6), p], s * .05, '#a8d3ea', .9, 'end')
        a.wash(ring(*p, s * .07, s * .085), '#a8d3ea', '#6fa9cc', '#ffffff', volume=.7)


def octopus(a, x, y, s, color='#e88a78'):
    q = _q(x, y, s)
    for u0, pts in ((-.4, [(-.5, .4), (-.94, .46), (-1.06, .12)]), (.4, [(.5, .4), (.94, .46), (1.06, .12)]), (-.26, [(-.36, .6), (-.66, .9), (-.98, .78)]), (.26, [(.36, .6), (.66, .9), (.98, .78)]), (-.08, [(-.12, .7), (-.26, 1.06), (-.52, 1.1)]), (.08, [(.12, .7), (.26, 1.06), (.52, 1.1)])):
        p = spline([q(u0, .2)] + [q(*v) for v in pts], False, 12)
        for i, (px, py) in enumerate(p):
            if i % 2 == 0:
                a.wash(ring(px, py, s * (.17 - .1 * i / len(p))), color, volume=.08, edge=.05)
    a.wash(spline([q(0, -1.0), q(-.5, -.84), q(-.7, -.36), q(-.54, .16), q(-.4, .44), q(0, .52), q(.4, .44), q(.54, .16), q(.7, -.36), q(.5, -.84)]), color, dark(color, .32), light(color, .55), volume=.9, edge=.3, depth=s * .26)
    for u, v, r in ((-.3, -.7, .07), (-.1, -.82, .045), (.36, -.62, .055)):
        a.wash(ring(*q(u, v), s * r), light(color, .4), volume=.1, edge=.1)
    _eyes(a, q, 0, -.06, .24, .1, s)
    _cheeks(a, q, .42, .1, .16, s, '#f2564e')


def fish(a, x, y, s, color='#f2a03c', second='#fff4e0'):
    """It swims to the left"""
    q = _q(x, y, s)
    a.wash(spline([q(.5, 0), q(1.0, -.48), q(1.16, -.3), q(1.0, 0), q(1.16, .3), q(1.0, .48)], tension=.4), dark(color, .06), dark(color, .4), light(color, .5), volume=.8, edge=.45)
    a.wash(spline([q(-.3, -.46), q(0, -.84), q(.4, -.7), q(.42, -.3)]), dark(color, .08), volume=.7, edge=.45)
    a.wash(spline([q(-.14, .44), q(.1, .74), q(.34, .6), q(.3, .34)]), dark(color, .08), volume=.7, edge=.45)
    body = spline([q(-.92, .02), q(-.6, -.42), q(0, -.56), q(.44, -.3), q(.68, 0), q(.44, .32), q(0, .54), q(-.6, .44)])
    a.wash(body, color, dark(color, .35), light(color, .5), volume=.9, edge=.35, depth=s * .22)
    for u in (-.3, .14):
        h = .5 if u < 0 else .46
        a.line([q(u, -h), q(u - .08, 0), q(u, h)], s * .14, second, .95, False, inside=body)
    a.wash(petal(*q(-.04, .1), 20, s * .36, s * .26, .2), light(color, .2), dark(color, .3), volume=.7, edge=.45)
    a.wash(ring(*q(-.6, -.1), s * .11), '#ffffff', volume=.1)
    a.wash(ring(*q(-.62, -.1), s * .062), DARK, volume=.3)
    a.line([q(-.88, .12), q(-.78, .16), q(-.7, .12)], s * .035, dark(color, .6), .9)


def bee(a, x, y, s):
    """It flies to the left"""
    q = _q(x, y, s, -8)
    for d, l in ((-104, .92), (-66, .84)):
        a.wash(petal(*q(.1, -.36), d, s * l, s * .52, 0), '#dcecf5', '#9fc0d4', '#ffffff', volume=.5, edge=.5, opacity=.85)
    body = spline([q(-.62, 0), q(-.4, -.44), q(.14, -.52), q(.62, -.3), q(.86, .04), q(.62, .32), q(.1, .48), q(-.4, .42)])
    a.wash(body, '#f7c23c', '#d08a1c', '#fff0b0', volume=.9, edge=.35, depth=s * .2)
    for u, h in ((.02, .5), (.34, .44), (.64, .28)):
        a.line([q(u, -h), q(u + .09, 0), q(u, h)], s * .14, '#4a3728', .95, False, inside=body)
    a.wash(ring(*q(-.56, -.02), s * .36), '#f9cf5a', '#d9982c', '#fff3c0', volume=.8, edge=.3)
    for k, t in ((-.66, -120), (-.44, -84)):
        p = polar(*q(k, -.34), t, s * .36)
        a.line([q(k, -.32), p], s * .035, '#4a3728', 1, False, False)
        a.wash(ring(*p, s * .05), '#4a3728', volume=.5)
    _eyes(a, _q(*q(-.62, -.06), s, -8), 0, 0, .13, .06, s)
    _cheeks(a, _q(*q(-.6, .1), s), .2, 0, .1, s)


def caterpillar(a, x, y, s, colors=('#ee6b5f', '#f2975a', '#f7c548', '#7fb868', '#5fb3c4', '#5f97d4', '#9a7fd0')):
    """Seven rings and a head at the left. y: the foot, s: a quarter of its length"""
    q = _q(x, y, s)
    for i in range(6, -1, -1):
        u, v = -1.02 + i * .46, -.42 - (.1 if i % 2 else 0)
        for k in (-.1, .1):
            a.line([q(u + k, v + .26), q(u + k, -.02)], s * .07, '#6a4a3a', 1, False, False)
        a.wash(ring(*q(u, v), s * .34), colors[i % 7], dark(colors[i % 7], .35), light(colors[i % 7], .55), volume=.95, edge=.35)
    for k, d in ((-1.66, -112), (-1.38, -66)):
        p = polar(*q(k, -1.06), d, s * .34)
        a.line([q(k, -1.02), p], s * .045, '#5a7a3c', 1, False, False)
        a.wash(ring(*p, s * .075), '#ee6b5f', volume=.9)
    a.wash(ring(*q(-1.52, -.72), s * .48), '#a8cf6a', '#6f9a3c', '#e6f4b8', volume=.9, edge=.35)
    e = _q(x - s * 1.56, y - s * .76, s)
    _eyes(a, e, 0, 0, .17, .07, s)
    _cheeks(a, e, .3, .14, .12, s)


# ---- to eat ----

def pizza(a, x, y, s):
    """From above, one piece is a little apart"""
    gap0, gap1 = -62, -14

    def wedge(r, d0, d1, cx, cy):
        return [(cx, cy)] + [polar(cx, cy, d0 + (d1 - d0) * i / 40, r) for i in range(41)]
    a.cloudlet(ring(x + s * .03, y + s * .06, s * 1.02), '#4a3a2c', s * .05, .35, .1)
    c1 = polar(x, y, (gap0 + gap1) / 2, s * .17)
    for d0, d1, c, tops in ((gap1, gap0 + 360, (x, y), ((20, .58), (66, .34), (76, .72), (128, .56), (176, .7), (190, .3), (232, .6), (272, .74), (284, .4))), (gap0, gap1, c1, ((-36, .62),))):
        a.wash(wedge(s, d0, d1, *c), '#e0a255', '#a8682a', '#f7d79a', volume=1.0, edge=.5, depth=s * .07)
        a.wash(wedge(s * .87, d0 + .6, d1 - .6, *c), '#d9482f', '#a82c1c', volume=.3, edge=.3)
        cheese = wedge(s * .83, d0 + 1, d1 - 1, *c)
        a.wash(cheese, '#f9d98a', '#e3a848', '#fff4cc', volume=.5, edge=.3, cloudy=.6)
        for d, r in tops:
            p = polar(*c, d, s * r)
            a.wash(ring(*p, s * .125), '#cf4434', '#932418', '#ee8a70', volume=.7, edge=.5)
            for k in range(3):
                a.wash(ring(*polar(*p, d + k * 120, s * .05), s * .016), '#f2a28c', volume=0, edge=0)
        for i in range(3 if d1 - d0 < 90 else 13):
            d, r = d0 + (d1 - d0) * (i + .5) / (3 if d1 - d0 < 90 else 13), s * (.24 + .5 * ((i * 7) % 5) / 5)
            p = polar(*c, d + 6, r)
            if all(math.hypot(p[0] - polar(*c, e, s * f)[0], p[1] - polar(*c, e, s * f)[1]) > s * .17 for e, f in tops):
                if i % 2:
                    leaf(a, *p, d * 3, s * .17, '#5f9440', .55)
                else:
                    hoop(a, ring(*p, s * .06), s * .032, '#4a4038')


def ice_cream(a, x, y, s, scoops=('#f6b3bd', '#fdf3dc', '#8f5f46')):
    """y: the tip of the cone, 2.6 s high"""
    q = _q(x, y, s)
    cone = [q(-.52, -1.3), q(.52, -1.3), q(.05, -.02), q(-.05, -.02)]
    _tall(a, quad(*cone), '#e3ab62', depth=s * .2)
    for i in range(-4, 7):
        a.line([q(-.6 + i * .2, -1.36), q(-.1 + i * .2 + .26, -.1)], s * .024, '#b0742e', .7, False, False, inside=cone)
        a.line([q(.6 - i * .2, -1.36), q(.1 - i * .2 - .26, -.1)], s * .024, '#b0742e', .7, False, False, inside=cone)
    for (u, v, r), c in zip(((-.3, -1.5, .42), (.3, -1.52, .42), (0, -2.06, .46)), (scoops[1], scoops[2], scoops[0])):
        base = spline([q(u + r * math.cos(math.radians(d)), v + r * math.sin(math.radians(d)) * (1 if d > 180 else .7) + (.05 if (d // 30) % 2 and d < 180 else 0)) for d in range(0, 360, 30)])
        a.wash(base, c, dark(c, .28), light(c, .6), volume=.95, edge=.3, cloudy=.35, depth=s * .16)
    _tall(a, _round(q, -.58, -1.36, .58, -1.18, .07), '#eebb78')
    for i in range(12):
        u, v, d = a.r.uniform(-.3, .3), a.r.uniform(-2.34, -1.92), a.r.uniform(0, 180)
        a.line([q(u, v), polar(*q(u, v), d, s * .08)], s * .035, ('#f7c548', '#5fb3c4', '#ffffff', '#ee6b5f')[i % 4], 1, False, False)
    a.line([q(.02, -2.6), q(.1, -2.86)], s * .03, '#6a8a3c', 1, False)
    a.wash(ring(*q(0, -2.54), s * .14), '#d52f3c', '#8f1622', '#ff9a92', volume=1.1, edge=.4)


def jar(a, x, y, s, fill='#d9642c', cloth='#d8434a', label='#fff8ea'):
    """Something preserved for the winter, with a checkered cloth on its lid. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * .8, s * .06), '#5a4a3a', s * .04, .35, .1)
    p = spline([q(-.66, -.04), q(-.72, -.3), q(-.72, -1.1), q(-.56, -1.34), q(.56, -1.34), q(.72, -1.1), q(.72, -.3), q(.66, -.04), q(0, .02)], tension=.36)
    a.wash(p, fill, dark(fill, .4), light(fill, .5), volume=.95, edge=.5, cloudy=.55, depth=s * .18)
    for i in range(26):
        u, v = a.r.uniform(-.6, .6), a.r.uniform(-1.14, -.1)
        a.wash(ring(*q(u, v), s * a.r.uniform(.03, .07), s * .03, a.r.uniform(0, 180)), light(fill, .35) if i % 2 else dark(fill, .25), volume=.4, opacity=.7)
    a.line([q(-.6, -1.06), q(-.6, -.3)], s * .07, '#ffffff', .55)
    _tall(a, _round(q, -.46, -.94, .46, -.3, .08), label, volume=.35)
    a.outline(_round(q, -.4, -.88, .4, -.36, .05), s * .016, '#b98a5a', .8)
    lace_ = [q(-.66 + i * .11, -1.2 - (.07 if i % 2 else 0)) for i in range(13)]
    cap = spline([q(-.56, -1.56), q(-.5, -1.66), q(0, -1.72), q(.5, -1.66), q(.56, -1.56), q(.56, -1.46)] + lace_[::-1] + [q(-.56, -1.46)], tension=.3, n=6)
    a.wash(cap, '#fffaf2', '#cbb8a8', volume=.8, edge=.4, depth=s * .1)
    for i in range(7):
        a.line([q(-.48 + i * .16, -1.7), q(-.6 + i * .2, -1.18)], s * .07, cloth, .7, False, False, inside=cap)
    for v in (-1.62, -1.48, -1.3):
        a.line([q(-.7, v), q(.7, v)], s * .06, cloth, .6, False, False, inside=cap)
    a.line([q(-.57, -1.43), q(0, -1.39), q(.57, -1.43)], s * .055, '#b98a5a', 1, False)
    bow(a, *q(.1, -1.4), s * .2, '#b98a5a', .6)


def grapes(a, x, y, s, color='#6a4a8f'):
    q = _q(x, y, s)
    a.line([q(.04, -1.1), q(0, -.7), q(0, 0)], s * .07, '#8a6a42', 1, False)
    leaf(a, *q(.02, -.86), -20, s * .7, '#7fa04c', .8)
    leaf(a, *q(0, -.84), 205, s * .6, '#8fb05a', .8)
    rows = ((-.56, 4), (-.3, 5), (-.04, 4), (.22, 4), (.48, 3), (.72, 2), (.94, 1))
    for v, n in rows:
        for i in range(n):
            u = (i - (n - 1) / 2) * .29 + a.r.uniform(-.03, .03)
            c = mix(color, '#a874b8', a.r.uniform(0, .5))
            a.wash(ring(*q(u, v + a.r.uniform(-.03, .03)), s * .17), c, dark(c, .45), light(c, .6), volume=1.1, edge=.4)
            a.wash(ring(*q(u - .05, v - .06), s * .03), '#ffffff', volume=0, edge=0, opacity=.7)


def red_eggs(a, x, y, s, colors=('#c9262e', '#b51f2c', '#d4383a', '#c02a30', '#a81c28')):
    """Romanian ones, with a white sign, in a woven basket. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * 1.1, s * .07), '#5a4a3a', s * .04, .35, .1)
    hoop(a, [q(1.0 * math.cos(math.radians(d)), -.72 + 1.02 * math.sin(math.radians(d))) for d in range(182, 359, 8)], s * .11, '#b9854c')
    for i, (u, v, t) in enumerate(((-.52, -.92, -18), (.5, -.9, 20), (-.02, -1.06, 4), (-.28, -.76, -8), (.26, -.74, 12))):
        e = _q(*q(u, v), s * .42, t)
        c = colors[i]
        a.wash(spline([e(0, -1.0), e(-.58, -.5), e(-.72, .2), e(-.4, .8), e(.4, .8), e(.72, .2), e(.58, -.5)]), c, dark(c, .45), light(c, .5), volume=1.1, edge=.35)
        for k in range(8):
            a.wash(petal(*e(0, -.06), k * 45, s * .15, s * .055, .6), '#fff3df', volume=.1, edge=.1)
        a.line([e(-.64, .38), e(0, .5), e(.64, .38)], s * .022, '#fff3df', .95, False)
    for i in range(16):
        leaf(a, *q(-.86 + i * .115, -.58), -90 + a.r.uniform(-40, 40), s * .28, ('#7fa85a', '#98bf6c')[i % 2], .24, veins=False)
    b = spline([q(-1.02, -.64), q(1.02, -.64), q(.8, -.02), q(0, .04), q(-.8, -.02)], tension=.26)
    a.wash(b, '#c99656', '#8a5a2a', '#eecb92', volume=.8, edge=.45, depth=s * .16)
    for j in range(4):
        for i in range(14 - j):
            u = -.95 + j * .05 + i * (1.9 - j * .1) / (13.5 - j)
            a.line([q(u, -.52 + j * .14), q(u + .06, -.56 + j * .14), q(u + .12, -.52 + j * .14)], s * .045, '#e6bd80' if (i + j) % 2 else '#a06c34', .9, False, inside=b)
    hoop(a, [q(-1.03, -.64), q(1.03, -.64)], s * .11, '#b9854c')


# ---- to travel and to make ----

def suitcase(a, x, y, s, color='#d9793f'):
    """With stickers from other places. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * 1.0, s * .06), '#5a4a3a', s * .04, .35, .1)
    hoop(a, [q(-.26, -1.32), q(-.24, -1.56), q(.24, -1.56), q(.26, -1.32)], s * .09, '#5a3c2a')
    _tall(a, _round(q, -1.0, -1.36, 1.0, 0, .16), color, depth=s * .2)
    for k in (-1, 1):
        _tall(a, _round(q, k * .62 - .08, -1.36, k * .62 + .08, 0, .02), '#7a4a2c')
        metal(a, _round(q, k * .62 - .1, -.94, k * .62 + .1, -.76, .03), GOLD)
    for cu, cv in ((-1, -1.36), (1, -1.36), (-1, 0), (1, 0)):
        su, sv = (-1 if cu > 0 else 1), (1 if cv < -1 else -1)
        a.wash(spline([q(cu, cv + sv * .3), q(cu, cv + sv * .08), q(cu + su * .08, cv), q(cu + su * .3, cv), q(cu + su * .2, cv + sv * .2)], tension=.3), '#7a4a2c', volume=.7, edge=.4)
    a.wash(ring(*q(-.1, -.94), s * .2), '#5fa8cf', volume=.4, edge=.4)
    a.wash(spline([q(-.26, -.86), q(-.14, -1.02), q(-.06, -.92), q(.0, -1.0), q(.08, -.86)], tension=.2), '#ffffff', volume=.3)
    a.wash(quad(q(.12, -.6), q(.44, -.68), q(.5, -.36), q(.18, -.28)), '#f7d774', volume=.3, edge=.4)
    a.wash(heart_points(*q(.31, -.46), s * .1, -10), '#d8434a', volume=.5)
    a.wash(star(*q(-.3, -.38), s * .17), '#fff3dc', volume=.4, edge=.3)


def bicycle(a, x, y, s, color='#3f9a8c', flowers=True):
    """It goes to the right. y: the ground"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * 1.3, s * .05), '#5a5a5a', s * .04, .3, .1)
    for u in (-.76, .76):
        hoop(a, ring(*q(u, -.48), s * .45), s * .07, '#4a4650')
        hoop(a, ring(*q(u, -.48), s * .39), s * .022, '#c9ccd2')
        for d in range(0, 180, 20):
            a.line([polar(*q(u, -.48), d, s * .38), polar(*q(u, -.48), d + 180, s * .38)], s * .008, '#9aa0a8', .9, False, False)
        metal(a, ring(*q(u, -.48), s * .06), SILVER)
    w = s * .065
    for p in ([(-.76, -.48), (-.34, -1.1)], [(-.76, -.48), (-.1, -.46)], [(-.1, -.46), (-.38, -1.24)], [(-.1, -.46), (.5, -1.04)], [(-.32, -1.06), (.5, -1.1)], [(.76, -.48), (.46, -1.34)]):
        a.line([q(*v) for v in p], w, color, 1, False, False)
        a.line([q(v[0], v[1] - .014) for v in p], w * .3, light(color, .5), .7, False, False)
    a.wash(spline([q(-.66, -1.3), q(-.5, -1.38), q(-.2, -1.32), q(-.16, -1.26), q(-.4, -1.2), q(-.62, -1.2)]), '#8a5638', '#5a3420', '#c98d62', volume=.9, edge=.4)
    a.line([q(.46, -1.34), q(.44, -1.46), q(.28, -1.5), q(.18, -1.44)], s * .05, '#8a8f98', 1, False)
    a.line([q(.26, -1.5), q(.15, -1.42)], s * .085, '#8a5638', 1, False, False)
    metal(a, ring(*q(-.1, -.46), s * .12), SILVER)
    a.line([q(-.1, -.46), q(.02, -.22)], s * .035, '#6a707a', 1, False, False)
    _tall(a, _round(q, -.06, -.25, .12, -.19, .02), '#4a4650')
    b = quad(q(.52, -1.42), q(1.06, -1.42), q(.98, -1.02), q(.6, -1.02))
    if flowers:
        for i in range(7):
            leaf(a, *q(.6 + i * .06, -1.38), -130 + i * 14, s * .34, '#7fa85a', .34, veins=False)
        for u, v, c in ((.58, -1.56, '#ffffff'), (.78, -1.66, '#f6c1c9'), (.98, -1.54, '#ffffff'), (.7, -1.46, '#f7d774'), (.9, -1.45, '#f6c1c9')):
            daisy(a, *q(u, v), s * .12, c, ink='#b9a58c')
    a.wash(b, '#d9ae74', '#9a6c36', '#f3d6a8', volume=.8, edge=.45)
    for j in range(3):
        a.line([q(.55 + j * .02, -1.32 + j * .11), q(1.03 - j * .02, -1.32 + j * .11)], s * .02, '#9a6c36', .7, False, False)


def robot(a, x, y, s, color='#7fb8cf', accent='#f2975a'):
    """A friendly one that waves. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * .8, s * .07), '#5a5a5a', s * .04, .35, .1)
    for k in (-1, 1):
        _tall(a, _round(q, k * .28 - .12, -.44, k * .28 + .12, -.1, .03), '#aab4bd')
        _tall(a, _round(q, k * .28 - .22, -.18, k * .28 + .22, 0, .09), accent)
    for pts in ([(-.56, -.96), (-.86, -.8), (-.84, -.52)], [(.56, -.98), (.92, -1.14), (.94, -1.5)]):
        a.line([q(*p) for p in pts], s * .13, '#aab4bd', 1, False)
        a.wash(ring(*q(*pts[-1]), s * .14), accent, dark(accent, .35), light(accent, .5), volume=1.0, edge=.4)
    _tall(a, _round(q, -.6, -1.16, .6, -.38, .18), color, depth=s * .18)
    _tall(a, _round(q, -.36, -.98, .36, -.58, .08), '#f4f6f4', volume=.4)
    a.wash(heart_points(*q(-.14, -.78), s * .1), '#e0655a', volume=.7)
    for i, c in enumerate(('#f7c548', '#7fb868')):
        a.wash(ring(*q(.1 + i * .15, -.79), s * .05), c, volume=.9)
    _tall(a, _round(q, -.16, -1.28, .16, -1.12, .03), '#aab4bd')
    a.line([q(0, -2.0), q(0, -2.24)], s * .05, '#aab4bd', 1, False, False)
    a.glow(*q(0, -2.3), s * .26, '#ffd98a', .7)
    a.wash(ring(*q(0, -2.28), s * .1), '#f7c548', volume=1.0)
    for k in (-1, 1):
        _tall(a, _round(q, k * .78 - .09, -1.8, k * .78 + .09, -1.48, .05), accent)
    _tall(a, _round(q, -.74, -2.02, .74, -1.26, .24), color, depth=s * .18)
    a.wash(_round(q, -.56, -1.88, .56, -1.4, .18), '#2f4558', '#1c2c3c', '#5a7890', volume=.5, edge=.4)
    for k in (-1, 1):
        a.glow(*q(k * .24, -1.68), s * .18, '#9fe8ee', .6)
        a.wash(ring(*q(k * .24, -1.68), s * .085, s * .1), '#c8f6f4', volume=.2, edge=.1)
    a.line([q(-.14, -1.54), q(0, -1.48), q(.14, -1.54)], s * .045, '#c8f6f4', 1)


def violin(a, x, y, s, wood='#b5602c', turn=24):
    q = _q(x, y, s, turn)
    b = _q(x, y, s, turn - 34)
    a.line([b(.5, -1.1), b(.5, 1.14)], s * .045, '#7a4a2c', 1, False, False)
    a.line([b(.44, -1.0), b(.44, 1.04)], s * .02, '#f4efe4', 1, False, False)
    _tall(a, _round(b, .42, .94, .54, 1.12, .02), '#3a2c2a')
    _tall(a, _round(q, -.07, -1.1, .07, -.3, .02), '#3a2c2a')
    for v in (-1.2, -1.08):
        a.line([q(-.19, v), q(.19, v + .04)], s * .05, '#3a2c2a', 1, False, False)
    _tall(a, _round(q, -.07, -1.34, .07, -1.02, .05), wood)
    a.wash(ring(*q(0, -1.38), s * .1), wood, dark(wood, .5), light(wood, .5), volume=1.1, edge=.5)
    body = spline([q(0, -.52), q(-.3, -.5), q(-.4, -.28), q(-.34, -.06), q(-.24, .1), q(-.34, .26), q(-.5, .5), q(-.44, .84), q(-.16, 1.0), q(.16, 1.0), q(.44, .84), q(.5, .5), q(.34, .26), q(.24, .1), q(.34, -.06), q(.4, -.28), q(.3, -.5)])
    a.wash(body, wood, dark(wood, .5), light(wood, .55), volume=1.0, edge=.5, cloudy=.4, depth=s * .16)
    a.outline([((px - x) * .92 + x, (py - y) * .95 + y + s * .0) for px, py in body], s * .014, dark(wood, .6), .7)
    for k in (-1, 1):
        a.line([q(k * .19, .1), q(k * .15, .2), q(k * .2, .34), q(k * .16, .44)], s * .035, '#33201a', 1)
    _tall(a, quad(q(-.06, -.5), q(.06, -.5), q(.09, .14), q(-.09, .14)), '#3a2c2a')
    _tall(a, quad(q(-.06, .6), q(.06, .6), q(.1, .92), q(-.1, .92)), '#3a2c2a')
    _tall(a, _round(q, -.15, .34, .15, .39, .01), '#ecd2a0')
    for k in (-1.5, -.5, .5, 1.5):
        a.line([q(k * .024, -1.1), q(k * .046, .62)], s * .009, '#f6f1e6', 1, False, False)


def wheat(a, x, y, s, color='#e0b04a', ribbon='#c8433c'):
    """A sheaf with a ribbon. y: the foot"""
    q = _q(x, y, s)
    for i in range(13):
        t = (i - 6) / 6
        top = q(t * .82, -2.0 + abs(t) * .36)
        a.line([q(t * -.38, 0), q(0, -.8), top], s * .026, '#c99a3c', 1, False)
        d0 = math.degrees(math.atan2(top[1] - q(0, -.8)[1], top[0] - q(0, -.8)[0]))
        c = (color, light(color, .15), dark(color, .1))[i % 3]
        for j in range(5):
            p = polar(*top, d0 + 180, s * j * .105)
            for k in (-1, 1):
                a.wash(petal(*p, d0 + k * 28, s * .2, s * .085, .7), c, dark(c, .35), light(c, .5), volume=.8, edge=.4)
        a.wash(petal(*top, d0, s * .2, s * .08, .7), c, dark(c, .35), light(c, .5), volume=.8, edge=.4)
        for k in (-16, 0, 16):
            a.line([top, polar(*top, d0 + k, s * .42)], s * .01, '#c99a3c', .8, 'end', False)
    _tall(a, quad(q(-.16, -.9), q(.16, -.9), q(.17, -.72), q(-.17, -.72)), ribbon)
    bow(a, *q(0, -.8), s * .4, ribbon, .8)


def envelope(a, x, y, s, color='#e9dcc8', seal='#a3262e'):
    """Closed with a seal"""
    q = _q(x, y, s)
    a.cloudlet(_round(_q(x + s * .02, y + s * .05, s), -1.0, -.66, 1.0, .68, .04), '#5a4a3a', s * .05, .4, .1)
    _tall(a, _round(q, -1.0, -.66, 1.0, .66, .03), color, volume=.35)
    for k in (-1, 1):
        a.wash([q(k * 1.0, -.62), q(k * 1.0, .64), q(k * .02, .02)], dark(color, .03), dark(color, .2), volume=.3, edge=.4)
    a.wash([q(-.98, .66), q(.98, .66), q(.08, -.06), q(-.08, -.06)], light(color, .15), dark(color, .22), volume=.4, edge=.5)
    a.wash([q(-1.0, -.66), q(1.0, -.66), q(.1, .2), q(0, .24), q(-.1, .2)], light(color, .3), dark(color, .25), volume=.5, edge=.6)
    wax_seal(a, *q(0, .18), s * .23, seal, 'heart')


def piggy_bank(a, x, y, s, color='#f3a9b0'):
    """With a coin above it, it looks to the left. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * .9, s * .07), '#5a4a4a', s * .04, .35, .1)
    for u in (-.46, .5):
        _tall(a, _round(q, u - .14, -.4, u + .14, 0, .07), dark(color, .1))
    a.line([q(.9, -.82), q(1.08, -.94), q(1.14, -.78), q(1.02, -.76), q(1.16, -.66)], s * .05, dark(color, .18), 1, False)
    a.wash(spline([q(-.92, -.72), q(-.7, -1.2), q(-.1, -1.4), q(.56, -1.24), q(.94, -.78), q(.74, -.34), q(.1, -.16), q(-.56, -.24)]), color, dark(color, .32), light(color, .6), volume=1.0, edge=.3, depth=s * .3)
    a.wash(spline([q(-.6, -1.1), q(-.58, -1.44), q(-.24, -1.26)]), dark(color, .1), volume=.8, edge=.4)
    a.wash(ring(*q(-.9, -.7), s * .17, s * .22), dark(color, .08), dark(color, .4), light(color, .5), volume=1.0, edge=.45)
    for v in (-.06, .07):
        a.wash(ring(*q(-.95, -.7 + v), s * .032, s * .04), '#a5545a', volume=.3)
    a.wash(ring(*q(-.58, -.86), s * .065), DARK, volume=.3)
    a.wash(ring(*q(-.6, -.88), s * .022), '#ffffff', volume=0, edge=0)
    a.glow(*q(-.48, -.66), s * .17, '#f0606a', .5)
    a.line([q(-.06, -1.37), q(.34, -1.32)], s * .06, '#8f4b55', 1, False, False)
    c = q(.16, -1.66)
    metal(a, ring(*c, s * .23), GOLD)
    hoop(a, ring(*c, s * .17), s * .018, '#9a6a1c')
    metal(a, star(*c, s * .11), GOLD)


def watering_can(a, x, y, s, color='#6fa8a0'):
    """With flowers in it, its spout is at the left. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * .8, s * .06), '#5a5a4a', s * .04, .35, .1)
    for i in range(9):
        leaf(a, *q(.1 + (i - 4) * .05, -1.1), -148 + i * 14.5, s * (.72 + .1 * (i % 2)), ('#6f9a54', '#8fb56c')[i % 2], .3, veins=False)
    for u, v, c, r in ((-.24, -1.72, '#ffffff', .2), (.14, -1.94, '#f6b3bd', .22), (.48, -1.7, '#f7d774', .2), (-.02, -1.46, '#f6b3bd', .17), (.34, -1.4, '#ffffff', .18)):
        daisy(a, *q(u, v), s * r, c, ink='#b9a58c')
    a.line([q(.5, -1.0), q(.9, -1.06), q(1.04, -.66), q(.84, -.3), q(.54, -.24)], s * .1, dark(color, .12), 1, False)
    a.wash(quad(q(-.44, -.5), q(-.44, -.26), q(-1.0, -1.0), q(-.9, -1.08)), color, dark(color, .4), light(color, .5), volume=.9, edge=.4)
    a.wash(quad(q(-1.16, -.96), q(-.86, -1.24), q(-.8, -1.12), q(-1.04, -.9)), dark(color, .06), volume=.8, edge=.4)
    _tall(a, _rod(q, -.5, .6, -1.1, -.04, .09), color, depth=s * .18)
    a.wash(_lid(q, -.46, .56, -1.1, .07), dark(color, .5), volume=.3)
    for i in range(4):
        leaf(a, *q(.0 + i * .1, -1.06), -130 + i * 26, s * .36, '#7fa85a', .4, veins=False)
    for v in (-.9, -.2):
        a.line([q(-.49, v), q(.05, v + .085), q(.59, v)], s * .035, light(color, .45), .8, False)


def bucket(a, x, y, s, color='#5f97c8'):
    """To clean with: foam, a brush and a cloth. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * .9, s * .06), '#5a5a5a', s * .04, .35, .1)
    a.line([q(.24, -1.0), q(.66, -2.2)], s * .09, '#d9a565', 1, False, False)
    a.wash(quad(q(.44, -2.16), q(.86, -2.02), q(.78, -1.8), q(.36, -1.94)), '#c98a4a', volume=.8, edge=.4)
    for i in range(9):
        t = i / 8
        a.line([q(.46 + t * .4, -2.16 + t * .14), q(.5 + t * .46, -2.44 + t * .14)], s * .05, '#f6e7c0', 1, False, False)
    a.line([q(-.66, -1.02), q(-.5, -1.5), q(0, -1.66), q(.5, -1.5), q(.66, -1.02)], s * .035, '#9aa0a8', 1, False)
    for u, v, r in ((-.5, -1.06, .2), (-.24, -1.18, .24), (.06, -1.14, .26), (.36, -1.14, .22), (.56, -1.04, .15), (-.06, -1.36, .16), (.2, -1.32, .14)):
        a.wash(ring(*q(u, v), s * r), '#f6fbfd', '#a9c6d6', '#ffffff', volume=.8, edge=.35)
    _tall(a, [q(-.72, -1.0), q(.72, -1.0), q(.54, -.02), q(.3, .03), q(-.3, .03), q(-.54, -.02)], color, depth=s * .18)
    _tall(a, _round(q, -.76, -1.06, .76, -.9, .06), light(color, .14))
    a.wash(spline([q(-.66, -1.06), q(-.2, -1.08), q(-.26, -.8), q(-.32, -.46), q(-.46, -.54), q(-.6, -.4), q(-.68, -.7)], tension=.3), '#f7d05a', '#cf9a26', '#fff0b0', volume=.8, edge=.4)
    for u, v, r in ((-.92, -.16, .12), (.84, -.12, .1), (.96, -1.5, .07), (-.8, -1.5, .09)):
        a.wash(ring(*q(u, v), s * r), '#e4f2f8', '#9fc4d8', '#ffffff', volume=.5, edge=.6, opacity=.8)


def scissors_and_comb(a, x, y, s, handle='#d9705f', comb='#3f5f78'):
    for side in (-1, 1):
        q = _q(x - s * .12, y - s * .1, s, side * 24)
        metal(a, spline([q(side * .05, .24), q(-side * .1, -.2), q(-side * .02, -1.0), q(side * .05, -.3)], tension=.3), SILVER)
        a.line([q(side * .0, .16), q(side * .1, .54)], s * .1, handle, 1, False, False)
        hoop(a, ring(*q(side * .16, .8), s * .2, s * .28), s * .095, handle)
    metal(a, ring(x - s * .12, y - s * .0, s * .05), GOLD)
    c = _q(x + s * .62, y + s * .06, s, 12)
    _tall(a, _round(c, .02, -.98, .2, .98, .08), comb)
    for i in range(24):
        v = -.9 + i * .078
        a.line([c(.04, v), c(-.24, v)], s * (.034 if i < 12 else .02), comb, 1, False, False)


def fishing_rod(a, x, y, s):
    """Bent over a small catch"""
    q = _q(x, y, s)
    a.line([q(-.98, .9), q(-.5, -.2), q(.0, -.86), q(.66, -1.0)], s * .05, '#a8682e', 1, 'end')
    a.line([q(-1.0, .94), q(-.76, .4)], s * .1, '#d9a565', 1, False, False)
    metal(a, ring(*q(-.68, .44), s * .13), SILVER)
    metal(a, ring(*q(-.68, .44), s * .05), GOLD)
    for u, v in ((-.5, -.2), (.0, -.86), (.64, -1.0)):
        hoop(a, ring(*q(u + .03, v + .03), s * .035), s * .014, '#7a828c')
    a.line([q(.66, -.98), q(.68, -.16)], s * .012, '#8a929c', 1, False, False)
    f = _q(x + s * .6, y + s * .3, s * .56, 0)
    fish(a, *f(.1, .1), s * .44, '#7fb0a6', '#e6f2ea')


def lantern(a, x, y, s, color='#7a5a3c'):
    """A jar with small lights in it, on a rope. y: the foot"""
    q = _q(x, y, s)
    a.glow(*q(0, -.8), s * 1.5, '#ffd98a', .55)
    a.line([q(-.52, -1.5), q(-.4, -2.0), q(0, -2.2), q(.4, -2.0), q(.52, -1.5)], s * .045, color, 1, False)
    p = spline([q(-.6, -.06), q(-.66, -.3), q(-.66, -1.06), q(-.5, -1.34), q(.5, -1.34), q(.66, -1.06), q(.66, -.3), q(.6, -.06), q(0, .0)], tension=.36)
    a.wash(p, '#f3e3b4', '#b99a5c', '#fffbe6', volume=.6, edge=.7, opacity=.6, depth=s * .16)
    for i in range(15):
        u, v = a.r.uniform(-.5, .5), a.r.uniform(-1.16, -.14)
        a.glow(*q(u, v), s * .17, '#ffcf5a', .8)
        a.wash(ring(*q(u, v), s * .035), '#fffbe0', volume=0, edge=0)
    a.line([q(-.55, -1.02), q(-.55, -.3)], s * .06, '#ffffff', .6)
    _tall(a, _round(q, -.54, -1.54, .54, -1.3, .05), '#b0b4b4')
    for v in (-1.47, -1.39):
        a.line([q(-.53, v), q(.53, v)], s * .018, '#7f8686', .8, False, False)
    a.line([q(-.55, -1.26), q(0, -1.22), q(.55, -1.26)], s * .06, color, 1, False)
    bow(a, *q(0, -1.23), s * .24, color, .8)


def fir_tree(a, x, y, s, color='#3f7a58'):
    """For Christmas, with baubles and lights. y: the foot of its pot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * .7, s * .05), '#5a4a3a', s * .04, .35, .1)
    _tall(a, _round(q, -.09, -.5, .09, -.2, .02), '#8a5a38')
    _tall(a, quad(q(-.3, -.32), q(.3, -.32), q(.24, 0), q(-.24, 0)), '#c8433c')
    for v, r, h in ((-.4, .86, .66), (-.84, .72, .62), (-1.24, .56, .56), (-1.6, .4, .5)):
        n = 7
        foot = []
        for i in range(n + 1):
            u = -r + 2 * r * i / n
            foot += [q(u, v + .07 * (1 - abs(u / r)) + .04)] + ([q(u + r / n, v - .05 + .07 * (1 - abs(u / r)))] if i < n else [])
        a.wash(spline([q(0, v - h)] + foot[::-1], tension=.3, n=6), color, dark(color, .45), light(color, .4), volume=.9, edge=.35, cloudy=.5, depth=s * .2)
        a.fur(spline([q(0, v - h * .9), q(r * .8, v - .04), q(-r * .8, v - .04)], tension=.2), light(color, .3), s * .09, s * .012, int(90 * r), 90, 40, .5)
    for v, r in ((-.56, .62), (-.98, .5), (-1.36, .36)):
        p = spline([q(-r, v - .1), q(-r * .3, v + .06), q(r * .4, v + .02), q(r, v - .18)], False, 8)
        for i, pt in enumerate(p[1:-1:3]):
            a.glow(*pt, s * .09, '#ffd98a', .7)
            a.wash(ring(*pt, s * .025), '#fff4c8', volume=0, edge=0)
    for i, (u, v) in enumerate(((-.5, -.5), (.06, -.46), (.56, -.52), (-.26, -.84), (.34, -.88), (-.36, -1.2), (.12, -1.18), (.0, -1.56), (-.66, -.36), (.3, -.34))):
        c = ('#d8383f', '#e8b748', '#f4efe4', '#5f97c8')[i % 4]
        a.wash(ring(*q(u, v), s * .075), c, dark(c, .4), light(c, .7), volume=1.2, edge=.4)
    a.glow(*q(0, -2.12), s * .3, '#ffe08a', .7)
    metal(a, star(*q(0, -2.12), s * .17), GOLD)


def belt(a, x, y, s, color='#2b2b33'):
    """Of a martial art, tied"""
    q = _q(x, y, s)
    for k in (-1, 1):
        a.wash(quad(q(k * .1, -.16), q(k * 1.06, -.22), q(k * 1.06, .1), q(k * .1, .14)), color, dark(color, .5), light(color, .35), volume=1.0, edge=.5)
        e = quad(q(k * .02, .06), q(k * .3, -.02), q(k * .7, .92), q(k * .38, 1.02))
        a.wash(e, color, dark(color, .5), light(color, .35), volume=1.0, edge=.5)
        for j in range(3):
            a.line([q(k * (.35 + j * .035), .66 + j * .08), q(k * (.6 + j * .035), .58 + j * .08)], s * .04, '#e0ae45', 1, False, False)
    for v in (-.13, -.02, .06):
        for k in (-1, 1):
            a.line([q(k * .28, v), q(k * 1.04, v - .05)], s * .012, light(color, .35), .5, False, False)
    a.wash(quad(q(-.2, -.24), q(.2, -.24), q(.25, .2), q(-.25, .2)), light(color, .06), dark(color, .5), light(color, .4), volume=1.1, edge=.5, depth=s * .1)
    a.line([q(-.19, -.1), q(.2, .1)], s * .016, light(color, .4), .6, False, False)
