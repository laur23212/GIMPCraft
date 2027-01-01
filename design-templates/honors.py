# Paints what belongs on a diploma: caps, medals, cups, rosettes, seals, scrolls, and a few things for contests.
"""exports: cap, medal, cup, rosette, wax_seal, laurels, scroll, rocket, chess_king, chess_knight, chef_hat, whisk, tent, palette,
         ringed_planet, abc_blocks, deck_chair, paw, plaster, GOLD, SILVER, BRONZE
used_by: paint-pictures.py
related: watercolor.py has Paint and its forms, flora.py and props.py the rest
rules:   x, y is the middle if nothing else is said, s about half of the size. No letters, except on the blocks: words are texts
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | diplomas | created
"""

import math

from botanica import dark, light, mix, polar
from flora import leaf
from props import bow, quad
from watercolor import blob, ring, spline

GOLD, SILVER, BRONZE = ('#e0ae45', '#9a6a1c', '#fdeeb4'), ('#c3cad2', '#7c8794', '#ffffff'), ('#c98350', '#7d4522', '#f6d2b0')


def metal(a, p, tones, **more):
    a.wash(p, tones[0], tones[1], tones[2], **{**dict(volume=1.0, edge=.45, cloudy=.16, grain=.05), **more})


def star(x, y, r, inner=.46, turn=0):
    p = [polar(x, y, turn - 90 + i * 36, r if i % 2 == 0 else r * inner) for i in range(10)]
    return quad(*p)


def cap(a, x, y, s, color='#2c3a63', tassel='#e0ae45', turn=0):
    """A graduation cap, its board is 2 s wide"""
    def q(u, v):
        t = math.radians(turn)
        return x + (u * math.cos(t) - v * math.sin(t)) * s, y + (u * math.sin(t) + v * math.cos(t)) * s
    low = spline([q(-.56, .1), q(-.55, .46), q(-.3, .62), q(0, .67), q(.3, .62), q(.55, .46), q(.56, .1)], False)
    a.wash(low, dark(color, .22), volume=.8, edge=.4)
    a.line([q(-.55, .47), q(-.3, .62), q(0, .67), q(.3, .62), q(.55, .47)], s * .05, tassel, .95, False)
    a.wash(quad(q(-1, .05), q(0, .5), q(1, .05), q(0, -.34)), dark(color, .45), volume=.1)
    a.wash(quad(q(-1, 0), q(0, .44), q(1, 0), q(0, -.4)), color, dark(color, .3), light(color, .34), volume=.5, edge=.3, cloudy=.3)
    a.line([q(-.96, .0), q(0, .42), q(.96, .0)], s * .022, light(color, .4), .7, False, False)
    a.line([q(0, 0), q(.4, .05), q(.74, .14), q(.77, .5)], s * .045, tassel, 1, False)
    a.line([q(0, .01), q(.4, .07), q(.74, .16)], s * .018, dark(tassel, .35), .6, False)
    metal(a, ring(*q(0, 0), s * .07, s * .045), GOLD)
    for i in range(9):
        k = (i - 4) / 4
        a.line([q(.77, .52), q(.77 + k * .05, .72), q(.77 + k * .1, .95)], s * .035, mix(tassel, '#9a6a1c', (i % 3) * .22), 1, False)
    metal(a, ring(*q(.77, .52), s * .062, s * .075), GOLD)


def medal(a, x, y, r, tones=GOLD, ribbon='#c8333c', stripe='#fff6e6', sign='star', high=2.3):
    """x, y: the middle of the coin. high: how far the ribbon goes up, in r"""
    top = y - r * high
    for s in (1, -1):
        def band(u0, u1):
            return quad((x + s * r * (.95 + u0), top), (x + s * r * (.95 + u1), top), (x + s * r * u1 * .9, y - r * .86), (x + s * r * u0 * .9, y - r * .86))
        tone = ribbon if s < 0 else dark(ribbon, .18)
        a.wash(band(-.4, .4), tone, volume=.4, edge=.3, cloudy=.2)
        a.wash(band(-.12, .12), stripe, volume=.2, edge=.1)
    metal(a, ring(x, y - r * .98, r * .2, r * .17), tones)
    a.wash(ring(x, y - r * .98, r * .1, r * .08), dark(tones[1], .3), volume=.1)
    n = 44
    metal(a, [polar(x, y, i * 180 / n, r * (1.0 if i % 2 else .955)) for i in range(2 * n)], tones, volume=.9, depth=r * .16)
    metal(a, ring(x, y, r * .84), (mix(tones[0], tones[1], .28), tones[1], tones[0]), volume=-.9, depth=r * .1)
    a.outline(ring(x, y, r * .74), r * .022, tones[2], .8)
    if sign == 'star':
        metal(a, star(x, y + r * .02, r * .56), tones, volume=1.2, depth=r * .12)
    a.line([polar(x, y, d, r * .91) for d in (196, 215, 235, 255)], r * .05, '#ffffff', .65)


def cup(a, x, y, s, tones=GOLD, base='#5b3a2a'):
    """A prize cup, x is its middle and y its foot. s: half of the height"""
    for k in (-1, 1):
        h = [(x + k * s * .5, y - s * 1.72), (x + k * s * .92, y - s * 1.74), (x + k * s * .9, y - s * 1.2), (x + k * s * .36, y - s * .96)]
        a.line(h, s * .135, tones[1], 1, False)
        a.line(h, s * .1, tones[0], 1, False)
        a.line([(u - s * .018, v - s * .02) for u, v in h], s * .03, tones[2], .8)
    metal(a, quad((x - s * .1, y - s * .78), (x + s * .1, y - s * .78), (x + s * .13, y - s * .42), (x - s * .13, y - s * .42)), tones)
    metal(a, ring(x, y - s * .7, s * .17, s * .07), tones)
    metal(a, spline([(x - s * .36, y - s * .36), (x - s * .14, y - s * .5), (x + s * .14, y - s * .5), (x + s * .36, y - s * .36)], False), tones)
    a.wash(quad((x - s * .44, y - s * .37), (x + s * .44, y - s * .37), (x + s * .5, y), (x - s * .5, y)), base, volume=.7, edge=.4)
    metal(a, quad((x - s * .24, y - s * .27), (x + s * .24, y - s * .27), (x + s * .25, y - s * .1), (x - s * .25, y - s * .1)), tones, volume=.5)
    body = spline([(x - s * .6, y - s * 1.94), (x - s * .57, y - s * 1.5), (x - s * .4, y - s * 1.05), (x - s * .12, y - s * .78),
                   (x + s * .12, y - s * .78), (x + s * .4, y - s * 1.05), (x + s * .57, y - s * 1.5), (x + s * .6, y - s * 1.94)], False)
    metal(a, body, tones, volume=1.2, depth=s * .2)
    a.cloudlet(spline([(x - s * .42, y - s * 1.8), (x - s * .28, y - s * 1.8), (x - s * .24, y - s * 1.3), (x - s * .12, y - s * .98), (x - s * .3, y - s * 1.2)]), '#fffbe8', s * .03, .8, .2)
    metal(a, ring(x, y - s * 1.94, s * .64, s * .12), tones, volume=.8)
    a.wash(ring(x, y - s * 1.935, s * .55, s * .08), dark(tones[1], .25), tones[1], tones[0], volume=-.6)
    metal(a, star(x, y - s * 1.45, s * .25), (tones[2], tones[0], '#ffffff'), volume=.8, edge=.8)


def rosette(a, x, y, r, color='#2f5fa8', second='#f7f1e4', tails=True, tones=GOLD):
    """A pleated ribbon. Its middle is empty, for a number"""
    if tails:
        for d, l in ((112, 2.3), (68, 2.3), (97, 2.15), (83, 2.15)):
            c = second if 80 < d < 100 else color
            p, q = polar(x, y, d, r * .6), polar(x, y, d, r * l)
            n = d + 90
            w = r * .25
            a.wash(quad(polar(*p, n, w * .8), polar(*p, n, -w * .8), polar(*q, n, -w), polar(*polar(x, y, d, r * (l - .24)), n, 0), polar(*q, n, w)), dark(c, .08), volume=.45, edge=.35)
    for reach, c, n, shift in ((1.0, color, 26, 0), (.8, second, 22, 7)):
        for i in range(n):
            d = shift + i * 360 / n
            half = 180 / n * 1.24
            p = [polar(x, y, d - half * .5, r * reach * .4), polar(x, y, d - half, r * reach * .94), polar(x, y, d, r * reach * 1.03), polar(x, y, d + half, r * reach * .94), polar(x, y, d + half * .5, r * reach * .4)]
            a.wash(quad(*p), c, dark(c, .36), light(c, .35), volume=.9, edge=.35, depth=r * .05)
            a.line([polar(x, y, d + half * .9, r * reach * .5), polar(x, y, d + half * .95, r * reach * .93)], r * .016, dark(c, .45), .5, False, False)
    metal(a, ring(x, y, r * .6), tones, volume=.9, depth=r * .07)
    a.wash(ring(x, y, r * .52), second, dark(second, .16), '#ffffff', volume=.35, edge=.3)


def wax_seal(a, x, y, r, color='#a3262e', sign='star'):
    p = blob(a.r, x, y, r, rough=.07, n=13)
    a.wash([(u + r * .03, v + r * .07) for u, v in p], '#3a1414', volume=.1, edge=0, opacity=.28, soft=r * .035)
    a.wash(p, color, dark(color, .42), light(color, .5), volume=1.25, edge=.3, cloudy=.14, depth=r * .13)
    a.wash(ring(x, y, r * .72), dark(color, .12), dark(color, .5), light(color, .3), volume=-1.1, edge=.2, cloudy=.12, depth=r * .06)
    lit = (light(color, .08), dark(color, .5), light(color, .45))
    if sign == 'star':
        metal(a, star(x, y + r * .02, r * .44), lit, volume=1.2, edge=.3, depth=r * .08)
    else:
        for side in (-1, 1):
            for i in range(6):
                d = 90 + side * (22 + i * 25)
                u, v = polar(x, y, d, r * .48)
                e = petal_form(u, v, d + side * 62, r * .27, r * .13)
                metal(a, e, lit, volume=1.1, edge=.3, depth=r * .04)
    a.line([polar(x, y, d, r * .87) for d in (200, 220, 240, 262)], r * .05, '#ffe9e4', .5)


def petal_form(x, y, angle, length, width):
    """A pointed leaf around x, y"""
    p0, p1 = polar(x, y, angle, -length / 2), polar(x, y, angle, length / 2)
    return spline([p0, polar(x, y, angle + 90, width / 2), p1], False) + spline([p1, polar(x, y, angle - 90, width / 2), p0], False)


def laurels(a, x, y, r, tones=GOLD, n=11, size=.34, gap=16, closed=158):
    """Two branches which meet at the foot and are open at the top"""
    for side in (-1, 1):
        stem = [polar(x, y, 90 + side * (4 + (closed - 4) * i / 10), r) for i in range(11)]
        a.line(stem, r * .035, tones[1], 1, 'end')
        for i in range(n):
            t = i / (n - 1)
            d = 90 + side * (gap + (closed - gap) * t)
            q = polar(x, y, d, r)
            l = r * size * (1 - .36 * t)
            for out in (1, -1):
                angle = d + side * 90 - side * out * 36
                u, v = polar(*q, angle, l * .5)
                metal(a, petal_form(u, v, angle, l, l * .42), tones, volume=.9, edge=.5, depth=l * .1)
                a.line([q, polar(*q, angle, l * .84)], r * .009, tones[1], .6, False, False)
        d = 90 + side * (closed + 5)
        q = polar(x, y, d, r)
        metal(a, petal_form(*polar(*q, d + side * 90, r * size * .25), d + side * 90, r * size * .62, r * size * .26), tones, volume=.9, edge=.5, depth=r * .03)


def scroll(a, x, y, s, paper='#f6e9cb', ribbon='#b8323c', turn=-14):
    """A rolled diploma with a ribbon around it, 2 s long"""
    def q(u, v):
        t = math.radians(turn)
        return x + (u * math.cos(t) - v * math.sin(t)) * s, y + (u * math.sin(t) + v * math.cos(t)) * s
    body = spline([q(-.96, -.24), q(-.5, -.215), q(0, -.21), q(.5, -.215), q(.96, -.24)], False) + spline([q(.96, .24), q(.5, .215), q(0, .21), q(-.5, .215), q(-.96, .24)], False)
    a.wash(body, paper, '#b28f58', '#fffaf0', volume=1.0, edge=.4, depth=s * .12)
    a.line([q(-.9, .08), q(0, .1), q(.9, .07)], s * .016, '#b28f58', .5)
    for u in (-.96, .96):
        oval = [q(u + .085 * math.cos(t / 24 * math.pi), .245 * math.sin(t / 24 * math.pi)) for t in range(48)]
        a.wash(oval, mix(paper, '#c9a46a', .35), '#a07c46', paper, volume=.4, edge=.5)
        for k in (.66, .34):
            a.outline([q(u + .085 * k * math.cos(t / 24 * math.pi), .245 * k * math.sin(t / 24 * math.pi)) for t in range(48)], s * .014, '#9a7440', .8)
    a.wash(quad(q(-.1, -.225), q(.1, -.225), q(.1, .225), q(-.1, .225)), ribbon, volume=.7, edge=.3, depth=s * .07)
    bow(a, *q(0, -.02), s * .42, ribbon, .9)


def rocket(a, x, y, s, color='#f4f1ea', accent='#e2504a', window='#7cc3e6', turn=24):
    """s: half of its height"""
    def q(u, v):
        t = math.radians(turn)
        return x + (u * math.cos(t) - v * math.sin(t)) * s, y + (u * math.sin(t) + v * math.cos(t)) * s
    for c, w, l in (('#f6a13c', .25, .72), ('#fbd65a', .16, .52), ('#fff6cf', .08, .32)):
        a.wash(spline([q(-w, .62), q(-w * 1.05, .62 + l * .35), q(0, .62 + l), q(w * 1.05, .62 + l * .35), q(w, .62)]), c, volume=.3, edge=.2)
    for k in (-1, 1):
        a.wash(spline([q(k * .28, .1), q(k * .62, .42), q(k * .66, .86), q(k * .3, .62)]), accent, volume=.8, edge=.4)
    a.wash(quad(q(-.22, .58), q(.22, .58), q(.18, .7), q(-.18, .7)), '#6b7386', volume=.6)
    body = spline([q(0, -1), q(.28, -.58), q(.38, -.05), (q(.27, .6)), q(-.27, .6), q(-.38, -.05), q(-.28, -.58)])
    a.wash(body, color, '#a8b0c2', '#ffffff', volume=.9, edge=.4, depth=s * .16)
    a.wash(spline([q(0, -1.02), q(.29, -.56), q(0, -.48), q(-.29, -.56)]), accent, volume=.9, edge=.3, inside=body, depth=s * .1)
    a.wash(spline([q(0, .18), q(.07, .44), q(0, .84), q(-.07, .44)]), accent, volume=.8)
    metal(a, ring(*q(0, -.14), s * .2), SILVER, depth=s * .04)
    a.wash(ring(*q(0, -.14), s * .145), window, dark(window, .4), '#ffffff', volume=.9, edge=.3)


def _turned(a, x, y, s, color, parts):
    """Turned wood: parts are (height, half of the width), from the foot up"""
    right = [(x + w * s, y - h * s) for h, w in parts]
    left = [(x - w * s, y - h * s) for h, w in reversed(parts)]
    a.wash(spline(right, False, 8) + spline(left, False, 8), color, dark(color, .5), light(color, .55), volume=1.1, edge=.4, cloudy=.2, depth=s * .1)


CHESS_FOOT = [(0, .46), (.1, .48), (.2, .44), (.26, .36), (.32, .36), (.36, .27)]


def chess_king(a, x, y, s, color='#3a2c26'):
    """x: its middle, y: its foot, s: half of its height"""
    a.wash(quad((x - s * .04, y - s * 2), (x + s * .04, y - s * 2), (x + s * .05, y - s * 1.7), (x - s * .05, y - s * 1.7)), color, volume=.9)
    a.wash(quad((x - s * .13, y - s * 1.92), (x + s * .13, y - s * 1.92), (x + s * .13, y - s * 1.82), (x - s * .13, y - s * 1.82)), color, volume=.9)
    _turned(a, x, y, s, color, CHESS_FOOT + [(.6, .18), (.95, .15), (1.12, .17), (1.16, .28), (1.22, .28), (1.26, .2), (1.34, .22), (1.58, .33), (1.62, .31), (1.7, .1)])
    for h, w in ((.3, .36), (1.19, .27), (1.58, .31)):
        a.line([(x - w * s, y - h * s), (x, y - h * s + s * .035), (x + w * s, y - h * s)], s * .028, light(color, .45), .7)


def chess_knight(a, x, y, s, color='#3a2c26'):
    head = [(.3, .36), (.3, .62), (.18, .84), (.27, 1.12), (.22, 1.42), (.02, 1.62), (-.08, 1.78), (-.14, 1.6), (-.26, 1.48), (-.4, 1.26), (-.56, 1.08),
            (-.57, .94), (-.46, .88), (-.34, .96), (-.2, 1.0), (-.12, .96), (-.2, .8), (-.32, .58), (-.32, .36)]
    _turned(a, x, y, s, color, CHESS_FOOT)
    a.wash(spline([(x + u * s, y - v * s) for u, v in head]), color, dark(color, .5), light(color, .5), volume=1.0, edge=.4, cloudy=.2, depth=s * .12)
    for i in range(6):
        t = i / 5
        a.line([(x + s * (.07 + .09 * math.sin(t * 3)), y - s * (1.52 - t * .72)), (x + s * (.25 - .06 * t), y - s * (1.38 - t * .62))], s * .03, light(color, .4), .75)
    a.wash(ring(x - s * .2, y - s * 1.32, s * .045, s * .035), light(color, .8), volume=.1)
    a.line([(x - s * .34, y - s * .36), (x, y - s * .32), (x + s * .34, y - s * .36)], s * .03, light(color, .45), .7)


def chef_hat(a, x, y, s, color='#fbf8f2', band='#f1ebe0'):
    """x: its middle, y: its foot"""
    shade = '#b9b4c0'
    for u, v, r in ((-.5, -1.02, .4), (.5, -1.02, .4), (-.2, -1.3, .42), (.24, -1.3, .42), (0, -1.0, .5)):
        a.wash(ring(x + u * s, y + v * s, r * s, r * s * .92), color, shade, '#ffffff', volume=.9, edge=.5, cloudy=.14, depth=s * .12)
    a.wash(spline([(x - s * .6, y - s * .9), (x, y - s * 1.1), (x + s * .6, y - s * .9), (x + s * .54, y - s * .3), (x - s * .54, y - s * .3)]), color, shade, '#ffffff', volume=.5, edge=0, cloudy=.14)
    a.wash(spline([(x - s * .58, y - s * .44), (x, y - s * .36), (x + s * .58, y - s * .44)], False) + spline([(x + s * .55, y - s * .05), (x, y + s * .03), (x - s * .55, y - s * .05)], False), band, shade, '#ffffff', volume=.6, edge=.5)
    for u in (-.34, -.12, .12, .34):
        a.line([(x + u * s, y - s * .5), (x + u * s * 1.12, y - s * .72), (x + u * s * 1.3, y - s * .92)], s * .022, shade, .8)


def whisk(a, x, y, s, turn=0, handle='#b87a4a'):
    def q(u, v):
        t = math.radians(turn)
        return x + (u * math.cos(t) - v * math.sin(t)) * s, y + (u * math.sin(t) + v * math.cos(t)) * s
    for w in (.36, .24, .1):
        p = [q(-.03, .02), q(-w, -.42), q(-w * .8, -.82), q(0, -1), q(w * .8, -.82), q(w, -.42), q(.03, .02)]
        a.line(p, s * .034, '#7f8894', 1, False)
        a.line([(u - s * .006, v - s * .006) for u, v in p], s * .012, '#ffffff', .7, False)
    metal(a, quad(q(-.07, -.06), q(.07, -.06), q(.07, .1), q(-.07, .1)), SILVER)
    a.wash(spline([q(-.07, .08), q(.07, .08), q(.1, .5), q(.07, .92), q(-.07, .92), q(-.1, .5)]), handle, volume=1.0, edge=.4)


def tent(a, x, y, s, color='#e8894a', second='#f6d38a', fire=True):
    """x: its middle, y: the ground"""
    a.cloudlet(ring(x, y, s * 1.5, s * .13), '#7c9a5e', s * .05, .55)
    a.wash(quad((x + s * .1, y - s * 1.22), (x + s * .62, y - s * 1.1), (x + s * 1.3, y - s * .04), (x + s * .86, y)), dark(color, .24), volume=.5, edge=.4)
    a.wash(quad((x, y - s * 1.24), (x + s * .9, y), (x - s * .9, y)), color, volume=.6, edge=.4, cloudy=.3)
    a.wash(quad((x, y - s * .98), (x + s * .32, y), (x - s * .32, y)), '#4a3430', volume=.3)
    for k in (-1, 1):
        a.wash(spline([(x, y - s * 1.0), (x + k * s * .2, y - s * .5), (x + k * s * .52, y - s * .02), (x + k * s * .3, y), (x + k * s * .1, y - s * .5)]), second, volume=.6, edge=.35)
    a.line([(x - s * .06, y - s * 1.34), (x + s * .06, y - s * 1.16)], s * .035, '#7a5238', 1, False)
    if fire:
        fx = x - s * 1.4
        for t in (-16, 16):
            a.wash(quad(*[polar(fx, y - s * .04, t + d, l) for d, l in ((-6, s * .3), (6, s * .3), (174, s * .3), (186, s * .3))]), '#8a5a3a', volume=.8)
        for c, w, h in (('#ef7f34', .21, .62), ('#fbc246', .14, .42), ('#fff3c0', .07, .22)):
            a.wash(spline([(fx - w * s, y - s * .14), (fx - w * s * .7, y - s * (.1 + h * .5)), (fx + w * s * .1, y - s * (.1 + h)), (fx + w * s * .8, y - s * (.1 + h * .45)), (fx + w * s, y - s * .14), (fx, y - s * .04)]), c, volume=.3, edge=.2)


def palette(a, x, y, s, wood='#d9a871', colors=('#e2504a', '#f6a13c', '#f7d24e', '#6fb36a', '#4f9bd6', '#8f6cc4', '#f2f0ea')):
    form = spline([(x - s, y + s * .06), (x - s * .78, y - s * .5), (x - s * .1, y - s * .72), (x + s * .62, y - s * .56), (x + s, y - s * .06), (x + s * .82, y + s * .36),
                   (x + s * .42, y + s * .3), (x + s * .2, y + s * .42), (x + s * .16, y + s * .66), (x - s * .4, y + s * .64), (x - s * .84, y + s * .44)])
    a.wash([(u + s * .03, v + s * .05) for u, v in form], dark(wood, .5), volume=.1)
    a.wash(form, wood, dark(wood, .3), light(wood, .45), volume=.5, edge=.4, cloudy=.4)
    a.wash(ring(x + s * .58, y + s * .02, s * .13, s * .1, 20), dark(wood, .62), volume=.4)
    for c, (u, v) in zip(colors, ((-.72, .0), (-.58, -.36), (-.2, -.5), (.2, -.48), (.56, -.32), (-.5, .36), (-.12, .44))):
        a.wash(blob(a.r, x + u * s, y + v * s, s * .145, s * .115, .14, 8), c, dark(c, .25), light(c, .7), volume=1.0, edge=.4, depth=s * .03)
    brush_end = (x + s * .98, y - s * 1.0)
    a.line([(x - s * .12, y + s * .08), brush_end], s * .075, '#3f6fae', 1, False, False)
    a.line([(x - s * .12, y + s * .08), (x + s * .08, y - s * .12)], s * .1, '#c3cad2', 1, False, False)
    a.wash(spline([(x - s * .08, y - s * .02), (x + s * .0, y + s * .08), (x - s * .2, y + s * .2), (x - s * .34, y + s * .26), (x - s * .24, y + s * .06)]), '#e2504a', volume=.7)


def ringed_planet(a, x, y, r, color='#f0a05a', band='#d9713f', belt='#f7dca4', turn=-16):
    def half(from_, to, k):
        return [(x + math.cos(math.radians(turn)) * u - math.sin(math.radians(turn)) * v, y + math.sin(math.radians(turn)) * u + math.cos(math.radians(turn)) * v)
                for u, v in ((math.cos(math.radians(d)) * r * 1.75 * k, math.sin(math.radians(d)) * r * .42 * k) for d in range(from_, to + 1, 4))]
    a.wash(half(180, 360, 1) + half(180, 360, .78)[::-1], dark(belt, .12), volume=.3, edge=.4)
    body = ring(x, y, r)
    a.wash(body, color, dark(color, .5), light(color, .6), volume=1.1, edge=.4, cloudy=.35, depth=r * .34)
    for v, h in ((-.5, .1), (-.12, .15), (.42, .12)):
        p = [(x - r, y + (v - h * .5) * r), (x, y + (v - h * .2) * r), (x + r, y + (v - h * .7) * r)]
        a.wash(spline(p, False) + spline([(u, w + h * r * 1.2) for u, w in reversed(p)], False), band, volume=.3, edge=.1, opacity=.5, inside=body, soft=2)
    a.wash(half(0, 180, 1) + half(0, 180, .78)[::-1], belt, volume=.3, edge=.4)


LETTERS = {'A': [[(-.5, .6), (0, -.6), (.5, .6)], [(-.28, .16), (.28, .16)]],
           'B': [[(-.36, -.6), (-.36, .6)], [(-.36, -.6), (.1, -.58), (.3, -.32), (.1, -.04), (-.36, -.02)], [(-.36, -.02), (.2, 0), (.42, .3), (.2, .58), (-.36, .6)]],
           'C': [[(.44, -.36), (.1, -.6), (-.3, -.42), (-.46, 0), (-.3, .42), (.1, .6), (.44, .36)]]}


def abc_blocks(a, x, y, s, colors=('#e2605a', '#4f9bd6', '#f2b53c')):
    """Three wooden blocks, one on two. y is the ground"""
    def block(cx, foot, color, letter, turn):
        def q(u, v):
            t = math.radians(turn)
            return cx + (u * math.cos(t) - v * math.sin(t)) * s, foot - s * .5 + (u * math.sin(t) + v * math.cos(t)) * s
        a.wash(quad(q(.5, -.5), q(.7, -.66), q(.7, .32), q(.5, .5)), dark(color, .34), volume=.3, edge=.35)
        a.wash(quad(q(-.5, -.5), q(-.28, -.66), q(.7, -.66), q(.5, -.5)), light(color, .35), volume=.3, edge=.35)
        a.wash(quad(q(-.5, -.5), q(.5, -.5), q(.5, .5), q(-.5, .5)), color, volume=.35, edge=.4, cloudy=.3)
        a.wash(quad(q(-.37, -.37), q(.37, -.37), q(.37, .37), q(-.37, .37)), '#fff6e4', volume=.15, edge=.3)
        for part in LETTERS[letter]:
            soft = letter != 'A' and len(part) > 2
            a.line([q(u * .46, v * .46) for u, v in part], s * .1, dark(color, .1), 1, False, soft)
    block(x - s * .6, y, colors[0], 'A', 0)
    block(x + s * .6, y, colors[1], 'B', 0)
    block(x - s * .02, y - s * 1.06, colors[2], 'C', -7)


def deck_chair(a, x, y, s, cloth='#e2605a', second='#fff4e2', shade='#4f9bd6'):
    """Under an umbrella, y is the ground"""
    wood = '#b98252'
    a.cloudlet(ring(x, y, s * 1.35, s * .12), '#e3c48c', s * .04, .8)
    a.line([(x + s * .5, y), (x + s * .36, y - s * 2.1)], s * .055, '#f3ead8', 1, False, False)
    top, n = (x + s * .35, y - s * 2.22), 8
    rim = [(x - s * .9 + s * 2.4 * i / n, y - s * 1.52 + s * .1 * math.sin(math.pi * i / n) - s * .1 * i / n) for i in range(n + 1)]
    for i in range(n):
        mid = ((rim[i][0] + rim[i + 1][0]) / 2, (rim[i][1] + rim[i + 1][1]) / 2 - s * .05)
        k = (i + .5) / n
        out = lambda p, b: ((top[0] + p[0]) / 2 + (p[0] - top[0]) * b, (top[1] + p[1]) / 2 - s * .17)
        a.wash(spline([top, out(rim[i], .16), rim[i]], False) + [mid] + spline([rim[i + 1], out(rim[i + 1], .16), top], False), shade if i % 2 else second, volume=.35, edge=.4)
    a.line([(x - s * 1.0, y), (x + s * .1, y - s * .92)], s * .06, wood, 1, False, False)
    a.line([(x + s * .24, y), (x - s * .78, y - s * .5)], s * .06, dark(wood, .2), 1, False, False)
    seat = [(x + s * .2, y - s * 1.04), (x - s * .1, y - s * .5), (x - s * .5, y - s * .24), (x - s * .96, y - s * .46)]
    low = [(u + s * .24, v + s * .1) for u, v in seat]
    for i in range(5):
        u, w = i / 5, (i + 1) / 5
        p = [(p0[0] + (p1[0] - p0[0]) * u, p0[1] + (p1[1] - p0[1]) * u) for p0, p1 in zip(seat, low)]
        q = [(p0[0] + (p1[0] - p0[0]) * w, p0[1] + (p1[1] - p0[1]) * w) for p0, p1 in zip(seat, low)]
        a.wash(spline(p, False) + spline(q[::-1], False), cloth if i % 2 == 0 else second, volume=.25, edge=.25)
    a.line([(x + s * .16, y - s * 1.06), (x + s * .48, y - s * .94)], s * .06, wood, 1, False, False)
    a.line([(x - s * 1.0, y - s * .48), (x - s * .68, y - s * .36)], s * .06, wood, 1, False, False)


def paw(a, x, y, s, color='#8a6a52', turn=0):
    def q(u, v):
        t = math.radians(turn)
        return x + (u * math.cos(t) - v * math.sin(t)) * s, y + (u * math.sin(t) + v * math.cos(t)) * s
    a.wash(spline([q(0, -.06), q(.34, .18), q(.56, .56), q(.3, .8), q(0, .68), q(-.3, .8), q(-.56, .56), q(-.34, .18)]), color, volume=.7, edge=.4, cloudy=.35)
    for u, v, d in ((-.68, -.02, -24), (-.27, -.48, -8), (.27, -.48, 8), (.68, -.02, 24)):
        a.wash(ring(*q(u, v), s * .19, s * .27, turn + d), color, volume=.7, edge=.4, cloudy=.35)


def plaster(a, x, y, s, turn=-24, color='#e7b184'):
    """A sticking plaster, 2 s long"""
    def q(u, v):
        t = math.radians(turn)
        return x + (u * math.cos(t) - v * math.sin(t)) * s, y + (u * math.sin(t) + v * math.cos(t)) * s
    a.wash(spline([q(-.9, -.3), q(0, -.3), q(.9, -.3), q(1.02, 0), q(.9, .3), q(0, .3), q(-.9, .3), q(-1.02, 0)]), color, volume=.5, edge=.45)
    a.wash(quad(q(-.3, -.27), q(.3, -.27), q(.3, .27), q(-.3, .27)), light(color, .5), volume=.2, edge=.3)
    for u in (-.72, -.5, .5, .72):
        for v in (-.12, .12):
            a.wash(ring(*q(u, v), s * .035), dark(color, .3), volume=.1)
