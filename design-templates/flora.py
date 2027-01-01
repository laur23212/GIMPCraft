# The flowers and leaves of the watercolor templates, painted with watercolor.py.
"""exports: leaf, branch, rose, peony, magnolia, magnolia_bud, tulip, blossom, blossom_twig, pansy, orchid, cosmos, pampas,
           palm, fern, lavender, babys_breath, eucalyptus, twig_ring
used_by: paint-pictures.py
related: watercolor.py is the paint
rules:   x, y is the middle of a flower, or the foot of a stem. s is about half of the width of a flower. Angles: -90 is up
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | watercolor templates | created
"""

import math

from botanica import dark, light, mix, polar
from watercolor import blob, petal, ring, spline


def _along(points, n=60):
    p = spline(points, False, 20)
    out = []
    for i in range(n + 1):
        j = min(len(p) - 2, int(i / n * (len(p) - 1)))
        (x0, y0), (x1, y1) = p[j], p[j + 1]
        out.append((x0, y0, math.degrees(math.atan2(y1 - y0, x1 - x0))))
    return out


def leaf(a, x, y, angle, length, color, width=.38, bend=.08, tip=.85, veins=True, second=None, opacity=1.0, edge=.4):
    """second: a color that runs in from its tip"""
    w = length * width
    p = petal(x, y, angle, length, w, tip, 0, bend)
    end = polar(x, y, angle, length)
    a.wash(p, color, dark(color, .42), light(color, .5), volume=.35, edge=edge, cloudy=.34, opacity=opacity,
           toward=(*end, second or mix(light(color, .35), '#d8c98a', .25), length * .62))
    # one half lies in the shade
    mid = [(*polar(*polar(x, y, angle, length * t), angle + 90, bend * length * t * t),) for t in (0, .25, .5, .75, 1)]
    half = spline(mid, False) + [q for q in p[:len(p) // 2]][::-1]
    a.wash(half, dark(color, .22), volume=.1, edge=0, opacity=.28 * opacity, inside=p, soft=1.2)
    if veins:
        a.line(mid, max(.9, length * .014), light(color, .62), .8 * opacity, 'end', inside=p)
        for i in range(2, 9):
            t = i / 10
            q = polar(*polar(x, y, angle, length * t), angle + 90, bend * length * t * t)
            for side in (-1, 1):
                a.line([q, polar(*polar(*q, angle + side * 40, w * .3), angle + side * 32, w * .26)], max(.6, length * .006), dark(color, .3), .3 * opacity, 'end', inside=p)


def branch(a, points, color, size=70, count=9, width=.36, spread=46, stem='#8a7a5c', thick=4, tip=True, shrink=.6, pairs=False,
           opacity=1.0, second=None, veins=True):
    a.line(points, thick, stem, .9 * opacity, 'end', end=.35)
    spots = _along(points)
    for i in range(count):
        t = .14 + .84 * (i + .3) / count
        x, y, d = spots[int(t * 60)]
        s = size * (1 - (1 - shrink) * t) * a.r.uniform(.85, 1.12)
        tone = mix(color, a.r.choice((light(color, .3), dark(color, .2), mix(color, '#c9b36a', .4))), a.r.random() * .7)
        for side in ((-1, 1) if pairs else ((-1,) if i % 2 else (1,))):
            leaf(a, x, y, d + side * spread * a.r.uniform(.8, 1.2), s, tone, width, side * a.r.uniform(.02, .12), opacity=opacity, second=second, veins=veins)
    if tip:
        x, y, d = spots[-1]
        leaf(a, x, y, d, size * shrink, color, width, .04, opacity=opacity, second=second, veins=veins)


def eucalyptus(a, points, color, size=36, count=9, opacity=1.0, stem='#9a8f7d'):
    a.line(points, 3.2, stem, .9 * opacity, 'end')
    spots = _along(points)
    for i in range(count):
        t = .1 + .88 * i / (count - 1)
        x, y, d = spots[int(t * 60)]
        s = size * (1 - .5 * t) * a.r.uniform(.9, 1.1)
        tone = mix(color, a.r.choice((light(color, .35), dark(color, .2))), a.r.random() * .8)
        for side in (-1, 1):
            b = d + side * a.r.uniform(50, 76)
            c = polar(x, y, b, s * .62)
            p = blob(a.r, *c, s * .6, s * .52, .06, 9, b)
            a.wash(p, tone, dark(tone, .4), volume=.4, edge=.5, cloudy=.34, opacity=opacity)
            a.line([(x, y), polar(*c, b, s * .4)], 1.1, light(tone, .6), .7 * opacity, 'end')


def _veined(a, x, y, angle, length, width, p, line, n=5, opacity=.35, thick=1.0):
    for i in range(n):
        off = (i - (n - 1) / 2) / max(1, n - 1) * 2
        q = [polar(x, y, angle, length * .12), polar(*polar(x, y, angle, length * .5), angle + 90, width * .26 * off),
             polar(*polar(x, y, angle, length * a.r.uniform(.74, .92)), angle + 90, width * .36 * off)]
        a.line(q, thick, line, opacity, 'end', inside=p)


def _stamens(a, x, y, s, color='#d8a33a', core='#b5792c', n=18, squash=1.0):
    a.glow(x, y, s * 1.3, dark(core, .2), .45, s * 1.3 * squash)
    for i in range(n):
        d = i * 360 / n + a.r.uniform(-9, 9)
        q = polar(0, 0, d, s * a.r.uniform(.7, 1.15))
        q = (x + q[0], y + q[1] * squash)
        a.line([(x, y), q], max(.8, s * .05), light(color, .25), .8, False)
        a.wash(ring(*q, s * .1), color, dark(color, .4), volume=.3, edge=.6)
    a.wash(blob(a.r, x, y, s * .34, s * .34 * squash), core, volume=.6, edge=.6, grain=.3)


def rose(a, x, y, s, color, heart=None, squash=.95, turn=0, stamens=False):
    """A garden rose, full, seen from above"""
    heart = heart or mix(dark(color, .25), '#d9a25a', .35)
    shade = mix(dark(color, .36), heart, .35)
    for count, far, wide, tone in ((6, 1.0, .98, 0), (6, .82, .84, .05), (5, .64, .74, .12), (5, .48, .6, .2), (4, .34, .5, .32)):
        start = a.r.uniform(0, 360)
        for i in range(count):
            d = turn + start + i * 360 / count + a.r.uniform(-9, 9)
            l = s * far * a.r.uniform(.93, 1.06)
            o = polar(x, y, d, l * .08)
            p = petal(*o, d, l, s * wide * a.r.uniform(.9, 1.1), 0, a.r.uniform(.0, .07), a.r.uniform(-.06, .06))
            p = [(u, y + (v - y) * squash) for u, v in p]
            c = mix(color, heart, tone)
            a.wash(p, c, mix(shade, heart, tone * .7), light(color, .6), volume=.6, edge=.5, cloudy=.2, toward=(x, y, mix(shade, heart, .5), l * .78), depth=s * .12)
            if far > .6:
                _veined(a, x, y, d, l, s * wide, p, shade, 4, .2)
    # rolled up in the middle
    for i in range(5):
        r = s * (.27 - i * .05)
        d = turn + i * 77
        p = ring(x + a.r.uniform(-1, 1) * s * .02, y + a.r.uniform(-1, 1) * s * .02, r, r * .86, d)
        a.wash(p, mix(color, heart, .35 + i * .1), mix(shade, heart, .6), light(color, .4), volume=.7, edge=.7, depth=r * .4)
    for i in range(3):
        r = s * (.2 - i * .055)
        a.line([polar(x, y, turn + i * 90 + k * 28, r * (1 - k * .02)) for k in range(8)], s * .03, dark(heart, .25), .5)
    if stamens:
        _stamens(a, x, y, s * .24, squash=squash)


def peony(a, x, y, s, color, heart=None, squash=.88, turn=0, stamens=True):
    """Many ruffled petals"""
    heart = heart or dark(color, .3)
    shade = mix(dark(color, .3), heart, .5)
    for count, far, wide in ((8, 1.0, .66), (8, .84, .6), (7, .66, .52), (7, .5, .44), (6, .36, .34)):
        start = a.r.uniform(0, 360)
        for i in range(count):
            d = turn + start + i * 360 / count + a.r.uniform(-10, 10)
            l = s * far * a.r.uniform(.88, 1.08)
            w = s * wide * a.r.uniform(.9, 1.15)
            base = [(0, 0), (.34, .3), (.7, .52), (.9, .44), (.98, .24), (.92, .1), (1.0, -.04), (.93, -.18), (.97, -.32), (.84, -.46), (.66, -.5), (.32, -.28)]
            p = []
            for u, v in base:
                q = polar(*polar(x, y, d, l * u * (1 + a.r.uniform(-.03, .03))), d + 90, w * v)
                p.append((q[0], y + (q[1] - y) * squash))
            p = spline(p)
            tone = mix(color, a.r.choice((light(color, .35), heart)), a.r.random() * .28)
            a.wash(p, tone, shade, light(color, .65), volume=.6, edge=.55, cloudy=.22, toward=(x, y, heart, l * .75), depth=s * .1)
            _veined(a, x, y, d, l, w, p, heart, 5, .2, max(.7, s * .006))
    if stamens:
        _stamens(a, x, y, s * .2, squash=squash)


def magnolia(a, x, y, s, color='#eab9c2', turn=0, squash=.9, heart='#7a3f35'):
    """Open, with broad petals: pale at the tip and pink at the foot"""
    deep = dark(mix(color, '#c0506e', .4), .12)
    for count, far, off in ((5, 1.0, 0), (4, .8, 40)):
        for i in range(count):
            d = turn + off + i * 360 / count + a.r.uniform(-7, 7)
            l = s * far * a.r.uniform(.92, 1.06)
            w = s * (.66 if far == 1 else .56)
            p = [(u, y + (v - y) * squash) for u, v in petal(x, y, d, l, w, .5, 0, a.r.uniform(-.1, .1))]
            a.wash(p, color, deep, light(color, .66), volume=.6, edge=.55, cloudy=.24, toward=(x, y, deep, l * .8), depth=s * .14)
            _veined(a, x, y, d, l, w, p, deep, 9, .34, max(.8, s * .007))
            a.outline(p, max(.8, s * .006), dark(deep, .2), .35)
    a.glow(x, y, s * .3, dark(deep, .3), .5)
    a.wash(blob(a.r, x, y, s * .17, s * .15), '#c99a4a', heart, volume=.7, edge=.7, grain=.4)
    for i in range(46):
        q = polar(x, y, a.r.uniform(0, 360), s * .2 * math.sqrt(a.r.random()))
        a.wash(ring(*q, s * .018), a.r.choice(('#e2b65c', heart, '#a05a3a', '#f0d08a')), volume=.2, edge=.4)


def magnolia_bud(a, x, y, angle, s, color='#eab9c2'):
    """x, y is its foot"""
    deep = dark(mix(color, '#c0506e', .5), .1)
    for off, w, l in ((-13, .42, .94), (14, .42, .97), (0, .46, 1.0)):
        p = petal(x, y, angle + off, s * l, s * w, .7, 0, off * .004)
        a.wash(p, color, deep, light(color, .6), volume=.6, edge=.55, toward=(x, y, deep, s * .8), depth=s * .1)
        _veined(a, x, y, angle + off, s * l, s * w, p, deep, 7, .34)
    for off in (-24, 22):
        leaf(a, x, y, angle + off, s * .3, '#8d8a52', .5, 0, veins=False)


def tulip(a, x, y, s, color='#e9a9b6', angle=-90, open_=.5, deep=None):
    """x, y is where the stem begins. A cup of broad petals, the front ones cover the others"""
    deep = deep or dark(mix(color, '#b83a5a', .45), .1)
    l = s * 1.9

    def at(u, v):
        """u: up along the flower, v: to its side, both parts of its length"""
        return polar(*polar(x, y, angle, l * u), angle + 90, l * v)
    o = .05 * open_
    #      the outline of each petal, foot first, then around by its right side
    shapes = (
        ([(.1, -.1), (.1, .1), (.5, .26), (.84, .24), (1.0, .1 + o), (.9, 0), (.97, -.12), (.8, -.22), (.5, -.26)], .34, (.98, 0)),
        ([(.02, -.02), (.06, -.22), (.3, -.41), (.62, -.43 - o), (.88, -.36 - 2 * o), (1.0, -.24 - 2 * o), (.9, -.12), (.6, -.04), (.25, .02)], .14, (1, -.24 - 2 * o)),
        ([(.02, .02), (.06, .22), (.3, .41), (.6, .44 + o), (.84, .4 + 2 * o), (.97, .29 + 2 * o), (.88, .14), (.6, .05), (.25, -.02)], .18, (.97, .29 + 2 * o)),
        ([(0, 0), (.02, -.2), (.2, -.34), (.46, -.34), (.7, -.2), (.86, .0), (.72, .19), (.48, .3), (.2, .3), (.03, .18)], 0, (.86, 0)))
    for base, tone, tip in shapes:
        p = spline([at(u, v) for u, v in base])
        c = mix(color, deep, tone)
        a.wash(p, c, deep, light(color, .78), volume=.7, edge=.5, cloudy=.24, toward=(x, y, mix(deep, '#e8d9a0', .45), l * .34), depth=s * .24)
        foot, width = (.02, 0), max(v for _, v in base) - min(v for _, v in base)
        middle = (max(v for _, v in base) + min(v for _, v in base)) / 2
        for i in range(17):
            t = (i - 8) / 8
            q = [at(foot[0] + (tip[0] - foot[0]) * u, (middle * math.sin(math.pi * u) + tip[1] * u * u) * (1 if tone else .3) + width * .47 * t * math.sin(math.pi * (.1 + .84 * u)) * 1.02) for u in (.06, .3, .55, .8, .95)]
            a.line(q, max(.8, s * .009), a.r.choice((deep, light(color, .55), deep)), .3, 'end', inside=p)
        a.outline(p, max(.9, s * .008), dark(deep, .15), .42)


def tulip_leaf(a, points, width, color='#7f9f72'):
    """A long leaf along points"""
    spots = _along(points, 40)
    left, right = [], []
    for i, (x, y, d) in enumerate(spots):
        t = i / 40
        w = width * (math.sin(math.pi * min(1, .16 + t * .84)) ** .8) * (1 if t < .97 else .3)
        left.append(polar(x, y, d - 90, w * .5))
        right.append(polar(x, y, d + 90, w * .5))
    p = left + right[::-1]
    a.wash(p, color, dark(color, .42), light(color, .6), volume=.7, edge=.45, cloudy=.3, toward=(*spots[0][:2], '#dfe29a', width * 2.4), depth=width * .2)
    a.wash([q[:2] for q in spots] + right[::-1], dark(color, .3), volume=.1, edge=0, opacity=.3, inside=p, soft=2)
    for t in (-.8, -.6, -.4, -.2, 0, .2, .4, .6, .8):
        a.line([(spots[i][0] * (1 - abs(t)) + (right if t > 0 else left)[i][0] * abs(t), spots[i][1] * (1 - abs(t)) + (right if t > 0 else left)[i][1] * abs(t)) for i in (2, 12, 22, 32, 39)],
               1.1, light(color, .6) if round(t * 5) % 2 else dark(color, .3), .3, True, inside=p)


def blossom(a, x, y, s, color='#f2b9bd', turn=None, squash=1.0, heart='#b4564f', petals=5, center='#e6b95a', notch=.1):
    turn = a.r.uniform(0, 72) if turn is None else turn
    deep = mix(dark(color, .25), heart, .35)
    for i in range(petals):
        d = turn + i * 360 / petals + a.r.uniform(-5, 5)
        l = s * a.r.uniform(.93, 1.06)
        w = s * 3.9 / petals
        p = [(u, y + (v - y) * squash) for u, v in petal(x, y, d, l, w, 0, notch * a.r.uniform(.4, 1.3))]
        a.wash(p, mix(color, light(color, .4), a.r.random() * .5), deep, light(color, .65), volume=.45, edge=.55, cloudy=.34, toward=(x, y, deep, l * .6), opacity=.95)
        _veined(a, x, y, d, l, w, p, deep, 3, .25, max(.6, s * .012))
    for i in range(9):
        d = i * 40 + a.r.uniform(-12, 12)
        q = polar(0, 0, d, s * a.r.uniform(.2, .4))
        a.line([(x, y), (x + q[0], y + q[1] * squash)], max(.6, s * .018), heart, .7, False)
        a.wash(ring(x + q[0], y + q[1] * squash, max(.9, s * .035)), center, heart, volume=.2, edge=.5)
    a.wash(ring(x, y, s * .09), center, heart, volume=.5, edge=.6)


def blossom_bud(a, x, y, angle, s, color='#f2b9bd', green='#9fae8a'):
    for off in (-22, 22, 0):
        a.wash(petal(x, y, angle + off, s, s * .56, .25), color, dark(color, .24), volume=.5, edge=.55)
    for off in (-30, 30):
        a.wash(petal(x, y, angle + off, s * .4, s * .2, .8), green, volume=.3)


def blossom_twig(a, points, colors, size=24, count=7, stem='#a08a74', thick=3, leaves=None, buds=True):
    """Fruit blossom along a twig. leaves: their color"""
    a.line(points, thick, stem, .85, 'end', end=.3)
    spots = _along(points)
    for i in range(count):
        t = .2 + .8 * i / max(1, count - 1)
        x, y, d = spots[min(60, int(t * 60))]
        side = 1 if i % 2 else -1
        b = d + side * a.r.uniform(25, 60)
        q = polar(x, y, b, size * a.r.uniform(.6, 1.5))
        a.line([(x, y), polar(*polar(x, y, b, size * .6), b + 90, size * .1), q], max(1, thick * .45), stem, .8, 'end')
        kind = a.r.random()
        if leaves and kind < .3:
            leaf(a, *q, b, size * 1.2, leaves, .55, .05, .5, veins=size > 20)
        elif buds and kind < .5:
            blossom_bud(a, *q, b, size * .62, a.r.choice(colors))
        else:
            blossom(a, *q, size * a.r.uniform(.72, 1.1), a.r.choice(colors), squash=a.r.uniform(.75, 1))


def cosmos(a, x, y, s, color='#d9c9e6', heart='#e0a53f', petals=8, turn=None, squash=.95, tip=.15, deep=None):
    turn = a.r.uniform(0, 45) if turn is None else turn
    deep = deep or dark(color, .3)
    for i in range(petals):
        d = turn + i * 360 / petals + a.r.uniform(-4, 4)
        l = s * a.r.uniform(.92, 1.06)
        w = s * 4.4 / petals
        p = [(u, y + (v - y) * squash) for u, v in petal(x, y, d, l, w, tip, .05)]
        a.wash(p, mix(color, light(color, .4), a.r.random() * .5), deep, light(color, .65), volume=.5, edge=.55, cloudy=.3, toward=(x, y, deep, l * .6), depth=s * .07)
        _veined(a, x, y, d, l, w, p, deep, 5, .32, max(.6, s * .009))
    a.glow(x, y, s * .26, dark(heart, .5), .4)
    a.wash(blob(a.r, x, y, s * .17, s * .16 * squash), heart, dark(heart, .45), volume=.7, edge=.7, grain=.5)
    for i in range(18):
        q = polar(0, 0, i * 20 + a.r.uniform(-8, 8), s * a.r.uniform(.14, .21))
        a.wash(ring(x + q[0], y + q[1] * squash, max(.8, s * .018)), a.r.choice((light(heart, .4), dark(heart, .4))), volume=.1, edge=.3)


def pansy(a, x, y, s, colors=('#8f7cc4', '#f0c64e', '#6b4a9a'), turn=0):
    top, low, deep = colors
    for d, l, w, c in ((-128, .96, .92, top), (-52, .96, .92, top), (172, .88, .86, mix(top, low, .4)), (8, .88, .86, mix(top, low, .4)), (90, .92, 1.16, low)):
        p = petal(x, y, d + turn, s * l, s * w, 0, .06)
        a.wash(p, c, mix(dark(c, .3), deep, .4), light(c, .5), volume=.5, edge=.55, toward=(x, y, deep, s * .55), cloudy=.3)
        _veined(a, x, y, d + turn, s * l, s * w, p, deep, 7, .5, max(.8, s * .016))
    a.wash(ring(x, y + s * .04, s * .1), '#f4cf52', '#b5792c', volume=.4, edge=.6)


def orchid(a, x, y, s, color='#f7f4ef', turn=0, lip='#e3b078'):
    deep = dark(mix(color, '#b9a79a', .55), .1)
    for d, l, w in ((-90, .9, .6), (34, .9, .58), (146, .9, .58), (-168, 1.0, 1.05), (-12, 1.0, 1.05)):
        p = petal(x, y, d + turn, s * l, s * w, .1)
        a.wash(p, color, deep, '#ffffff', volume=.55, edge=.6, cloudy=.18, toward=(x, y, mix(deep, lip, .3), s * .5))
        _veined(a, x, y, d + turn, s * l, s * w, p, deep, 5, .28, max(.6, s * .012))
    a.wash(petal(x, y, 90 + turn, s * .42, s * .36, .3), lip, dark(lip, .35), volume=.5, edge=.6)
    a.wash(ring(x, y, s * .1), light(lip, .5), dark(lip, .3), volume=.5, edge=.6)


def pampas(a, points, color='#d8b48c', size=60, count=150, opacity=.5):
    """A plume of soft hairs"""
    a.line(points, 3, dark(color, .25), .8, 'end')
    spots = _along(points)
    for layer, (tone, k) in enumerate(((dark(color, .22), .7), (color, 1.0), (light(color, .45), .9))):
        for i in range(count):
            t = .3 + .7 * a.r.random()
            x, y, d = spots[int(t * 60)]
            l = size * k * (1.25 - .75 * abs(t - .55) * 2) * a.r.uniform(.55, 1.15)
            b = d + a.r.choice((-1, 1)) * a.r.uniform(8, 44)
            q = polar(x, y, b, l * .55)
            a.line([(x, y), q, polar(*q, b + a.r.uniform(-10, 26), l * .5)], a.r.uniform(.8, 1.7), mix(tone, '#ffffff', a.r.random() * .25), opacity, 'end')


def palm(a, x, y, angle, s, color='#efe6da', rays=13, spread=130):
    """A dried fan palm"""
    for i in range(rays):
        d = angle - spread / 2 + spread * i / (rays - 1)
        l = s * (1 - .16 * abs(i / (rays - 1) - .5) * 2) * a.r.uniform(.96, 1.03)
        p = petal(x, y, d, l, s * .2, .55)
        a.wash(p, color, dark(color, .24), light(color, .6), volume=.5, edge=.5, opacity=.92)
        a.line([polar(x, y, d, l * .1), polar(x, y, d, l * .94)], max(.8, s * .007), dark(color, .28), .5, 'end')


def fern(a, points, color='#8c5a3c', size=46, count=15, width=.2, thick=2.6):
    a.line(points, thick, dark(color, .1), .9, 'end')
    spots = _along(points)
    for i in range(count):
        t = .12 + .86 * i / count
        x, y, d = spots[int(t * 60)]
        l = size * math.sin(math.pi * (.2 + .76 * t)) + size * .1
        for side in (-1, 1):
            leaf(a, x, y, d + side * 50, l, mix(color, light(color, .3), a.r.random() * .7), width, side * .05, .9, veins=False)
    leaf(a, *spots[-1], size * .4, color, width, 0, .9, veins=False)


def lavender(a, points, color='#a08cc4', size=11, count=13, stem='#8c9f78'):
    a.line(points, 2.2, stem, .9, 'end')
    spots = _along(points)
    for i in range(count):
        t = .46 + .54 * i / count
        x, y, d = spots[int(t * 60)]
        k = size * (1.1 - .5 * i / count)
        for off in (-58, 58, -14, 14):
            tone = mix(color, a.r.choice((light(color, .4), dark(color, .3))), a.r.random() * .8)
            a.wash(petal(x, y, d + off, k * a.r.uniform(.9, 1.3), k * .62, .2), tone, volume=.4, edge=.5)


def babys_breath(a, points, color='#fbf6ec', size=7, count=16, stem='#a9b294', center='#e0c27a'):
    a.line(points, 1.8, stem, .8, 'end')
    spots = _along(points)
    for i in range(count):
        t = .3 + .7 * i / count
        x, y, d = spots[int(t * 60)]
        b = d + (1 if i % 2 else -1) * a.r.uniform(20, 62)
        q = polar(x, y, b, size * a.r.uniform(2, 6) * (1.2 - t * .6))
        a.line([(x, y), q], 1, stem, .7, 'end')
        for k in range(5):
            a.wash(ring(*polar(*q, k * 72 + i * 20, size * .42), size * .4), color, '#c9bfae', volume=.3, edge=.6)
        a.wash(ring(*q, size * .18), center, volume=.1)


def berries(a, points, color='#c9a227', size=8, count=9, stem='#8c8a5c'):
    a.line(points, 2, stem, .85, 'end')
    spots = _along(points)
    for i in range(count):
        t = .25 + .75 * i / count
        x, y, d = spots[int(t * 60)]
        b = d + (1 if i % 2 else -1) * a.r.uniform(30, 60)
        q = polar(x, y, b, size * a.r.uniform(1.6, 3))
        a.line([(x, y), q], 1.1, stem, .8, False)
        a.wash(ring(*q, size * a.r.uniform(.8, 1.15)), color, dark(color, .4), light(color, .7), volume=.9, edge=.5)


def twig_ring(a, x, y, r, color='#9c7355', from_=-60, to=200, strands=5, thick=6, wild=.045):
    """A wreath of thin branches, open where the flowers go"""
    for j in range(strands):
        phase, amp = a.r.uniform(0, 6), a.r.uniform(.5, 1) * wild * r
        rr = r * a.r.uniform(.965, 1.035)
        s0, s1 = from_ + a.r.uniform(-14, 14), to + a.r.uniform(-14, 14)
        p = []
        for i in range(28):
            d = s0 + (s1 - s0) * i / 27
            p.append(polar(x, y, d, rr + amp * math.sin(phase + i * .62) + a.r.uniform(-.006, .006) * r))
        tone = mix(color, a.r.choice((light(color, .3), dark(color, .3))), a.r.random() * .7)
        t = thick * a.r.uniform(.6, 1.15)
        a.line([(u + 1.5, v + 2.5) for u, v in p], t, dark(color, .5), .5, 'end', end=.5)
        a.line(p, t, tone, 1, 'end', end=.5)
        a.line([(u - t * .2, v - t * .24) for u, v in p], t * .3, light(tone, .5), .5, 'end', end=.5)
        for i in range(3):
            q = p[a.r.randrange(4, 26)]
            d = math.degrees(math.atan2(q[1] - y, q[0] - x)) + a.r.choice((50, -40))
            a.line([q, polar(*q, d, r * a.r.uniform(.05, .1))], t * .5, tone, .9, 'end')
