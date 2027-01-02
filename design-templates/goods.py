# Paints cakes and gifts, what one needs in a new home, and things that a shop sells.
"""exports: cake, cupcake, gift_box, wine, house_key, moving_box, monstera, cactus, armchair, floor_lamp, front_door, place_setting, perfume,
         cream_jar, serum, headphones, honey_jar, coffee_bag, candle_jar, watch, phone, chocolate, juice, handbag, balloon_bunch
used_by: paint-pictures.py
related: honors.py has metal(), props.py balloons, bows and houses, watercolor.py Paint and its forms
rules:   y is the foot of a thing that stands and the middle of everything else, s about half of the size. No letters and no brands:
         labels are empty, the words on them are texts of the template
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | birthdays, home and products | created
"""

import math

from botanica import dark, light, mix, polar
from cradle import hoop
from flora import blossom, leaf
from honors import GOLD, SILVER, metal
from props import balloon, bow, heart_points, quad, star
from watercolor import petal, ring, spline


def _q(x, y, s, turn=0):
    c, k = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    return lambda u, v: (x + (u * c - v * k) * s, y + (u * k + v * c) * s)


def _tall(a, p, color, **more):
    """Something with flat sides and light on its left"""
    a.wash(p, color, dark(color, .4), light(color, .55), **{**dict(volume=1.0, edge=.4, cloudy=.18, grain=.06), **more})


def _rod(q, u0, u1, v0, v1, curve=.06):
    """A cylinder seen a little from above: its outline"""
    m, r = (u0 + u1) / 2, (u1 - u0) / 2
    return [q(m + r * math.cos(math.radians(d)), v0 + curve * math.sin(math.radians(d))) for d in range(180, 361, 12)] + \
           [q(m + r * math.cos(math.radians(d)), v1 + curve * math.sin(math.radians(d))) for d in range(0, 181, 12)]


def _lid(q, u0, u1, v, curve=.06):
    m, r = (u0 + u1) / 2, (u1 - u0) / 2
    return [q(m + r * math.cos(math.radians(d)), v + curve * math.sin(math.radians(d))) for d in range(0, 360, 10)]


def _flame(a, x, y, s):
    a.glow(x, y - s * .3, s * 2.2, '#ffd98a', .5)
    a.wash(spline([(x, y - s * 1.3), (x + s * .4, y - s * .3), (x + s * .26, y + s * .3), (x, y + s * .4), (x - s * .26, y + s * .3), (x - s * .4, y - s * .3)]), '#ffb83d', '#ee7a24', '#fff3b0', volume=.7, edge=.3)
    a.wash(ring(x, y + s * .06, s * .14, s * .24), '#fffbe0', volume=0, edge=0, soft=1.2)


# ---- to celebrate ----

def cake(a, x, y, s, sponge='#f8c9cf', icing='#fff7ee', top='#e8707f', candles=5, layers=2, plate='#e6ebf0'):
    """y: the foot of its stand, 2 s wide"""
    q = _q(x, y, s)
    _tall(a, _rod(q, -.16, .16, -.3, -.06, .03), plate)
    _tall(a, _lid(q, -.5, .5, -.05, .07), plate)
    _tall(a, _rod(q, -.98, .98, -.4, -.34, .13), plate)
    a.wash(_lid(q, -.94, .94, -.4, .12), light(plate, .4), volume=.2)
    low = -.4
    for i in range(layers):
        r, h = .8 - i * .24, .62 - i * .08
        side = _rod(q, -r, r, low - h, low, .1 - i * .02)
        _tall(a, side, sponge, depth=s * .2)
        for k in range(13 - i * 3):
            u = -r + (k + .5) * 2 * r / (13 - i * 3)
            c = .1 * math.sqrt(max(0, 1 - (u / r) ** 2))
            a.wash(ring(*q(u, low + c - .02), s * .075), icing, dark(icing, .2), '#ffffff', volume=.8, edge=.35)
        drip = [q(-r - .01, low - h)]
        n = 9 - i * 2
        for k in range(n):
            u0, u1 = -r + k * 2 * r / n, -r + (k + 1) * 2 * r / n
            long = (.2, .34, .15, .28, .4, .18, .3, .24, .36)[(k + i * 4) % 9] * .8
            c = .1 * math.sqrt(max(0, 1 - (((u0 + u1) / 2) / r) ** 2))
            drip += [q(u0 + .02, low - h + c + .05), q(u0 + .035, low - h + c + long), q((u0 + u1) / 2, low - h + c + long + .05), q(u1 - .035, low - h + c + long), q(u1 - .02, low - h + c + .05)]
        drip += [q(r + .01, low - h)] + [q(r * math.cos(math.radians(d)), low - h - (.1 - i * .02) * math.sin(math.radians(d))) for d in range(10, 180, 12)]
        a.wash(spline(drip, tension=.42, n=6), icing, dark(icing, .24), '#ffffff', volume=.8, edge=.35)
        low -= h
    r = .8 - (layers - 1) * .24
    for k in range(candles):
        u = (k - (candles - 1) / 2) * r * 1.4 / max(1, candles - 1)
        v = low - .01 + .05 * (k % 2)
        c = (top, '#8fb9dc', '#f2c14e', '#9fc79a', '#b79ad6')[k % 5]
        _tall(a, _rod(q, u - .032, u + .032, v - .34, v, .012), c)
        for j in range(3):
            a.line([q(u - .03, v - .26 + j * .1), q(u + .03, v - .3 + j * .1)], s * .018, '#ffffff', .9, False, False)
        a.line([q(u, v - .34), q(u, v - .39)], s * .012, '#5a4438', 1, False, False)
        _flame(a, *q(u, v - .44), s * .075)
    for k in range(4):
        u = (k - 1.5) * r * .5
        a.wash(ring(*q(u, low + .06), s * .07), top, dark(top, .4), light(top, .6), volume=1.1, edge=.4)


def cupcake(a, x, y, s, cream='#f6b9c4', paper='#8fb9dc', top='#d8323c', candle=True):
    q = _q(x, y, s)
    p = quad(q(-.62, -.72), q(.62, -.72), q(.44, 0), q(-.44, 0))
    _tall(a, p, paper, depth=s * .16)
    for i in range(9):
        t = -.9 + i * .225
        a.line([q(t * .6, -.7), q(t * .43, -.02)], s * .035, light(paper, .5) if i % 2 else dark(paper, .2), .7, False, False)
    for v, r, h in ((-.76, .78, .2), (-1.02, .6, .2), (-1.26, .4, .18), (-1.46, .2, .14)):
        a.wash(spline([q(-r, v), q(-r * .8, v - h * .8), q(0, v - h), q(r * .8, v - h * .8), q(r, v), q(r * .6, v + h * .7), q(0, v + h * .9), q(-r * .6, v + h * .7)]), cream, dark(cream, .3), light(cream, .7), volume=1.0, edge=.4, depth=s * .1)
    for i in range(12):
        u, v = a.r.uniform(-.5, .5), a.r.uniform(-1.24, -.72)
        d = a.r.uniform(0, 180)
        a.line([q(u, v), polar(*q(u, v), d, s * .08)], s * .035, ('#f2c14e', '#6fb1a0', '#ffffff', '#8f7cc4')[i % 4], 1, False, False)
    if candle:
        _tall(a, _rod(q, -.04, .04, -1.98, -1.56, .014), '#f2c14e')
        _flame(a, *q(0, -2.08), s * .1)
    else:
        a.wash(ring(*q(0, -1.68), s * .15), top, dark(top, .4), light(top, .6), volume=1.1)


def gift_box(a, x, y, s, color='#e8707f', ribbon='#fff3dd'):
    q = _q(x, y, s)
    _tall(a, quad(q(-.82, -1.1), q(.82, -1.1), q(.78, 0), q(-.78, 0)), color, depth=s * .2)
    for u, v in [(i * .26 - .65, -.16 - j * .24) for i in range(6) for j in range(4)]:
        a.wash(ring(*q(u + (.13 if int(v * 100) % 2 else 0), v), s * .035), light(color, .4), volume=.1)
    a.wash(quad(q(-.15, -1.1), q(.15, -1.1), q(.15, 0), q(-.15, 0)), ribbon, dark(ribbon, .2), '#ffffff', volume=.5, edge=.4)
    _tall(a, quad(q(-.93, -1.38), q(.93, -1.38), q(.93, -1.06), q(-.93, -1.06)), light(color, .06), depth=s * .1)
    a.wash(quad(q(-.17, -1.38), q(.17, -1.38), q(.17, -1.06), q(-.17, -1.06)), ribbon, dark(ribbon, .2), '#ffffff', volume=.5, edge=.4)
    bow(a, *q(0, -1.5), s * .5, ribbon, .6)


def wine(a, x, y, s, glass='#3f5a45', label='#f6eddb', red='#8e2438'):
    """A bottle and a glass. y: their foot"""
    q = _q(x, y, s)
    b = spline([q(-.62, 0), q(-.66, -.4), q(-.66, -1.1), q(-.58, -1.34), q(-.38, -1.54), q(-.35, -1.96), q(-.13, -1.96), q(-.1, -1.54), q(.1, -1.34), q(.18, -1.1), q(.18, -.4), q(.14, 0)], tension=.38)
    _tall(a, b, glass, depth=s * .16)
    a.line([q(-.55, -1.1), q(-.56, -.3)], s * .07, '#ffffff', .35)
    _tall(a, quad(q(-.37, -2.0), q(-.11, -2.0), q(-.11, -1.68), q(-.37, -1.68)), red)
    _tall(a, quad(q(-.67, -.98), q(.19, -.98), q(.19, -.36), q(-.67, -.36)), label, volume=.6)
    a.outline(quad(q(-.58, -.91), q(.1, -.91), q(.1, -.43), q(-.58, -.43)), s * .018, '#b98a33', .9)
    for d, k in ((-90, .2), (-130, .16), (-50, .16)):
        leaf(a, *q(-.24, -.56), d, s * k * 1.2, '#8a9a5c')
    bowl = spline([q(.42, -1.24), q(.36, -.86), q(.5, -.62), q(.68, -.56), q(.86, -.62), q(1.0, -.86), q(.94, -1.24)], tension=.45)
    a.wash(bowl, '#eef3f5', '#b4c4cc', '#ffffff', volume=.5, edge=.6, opacity=.62)
    a.wash(spline([q(.385, -.98), q(.4, -.8), q(.5, -.66), q(.68, -.6), q(.86, -.66), q(.96, -.8), q(.975, -.98), q(.68, -.95)], tension=.45), red, dark(red, .4), light(red, .35), volume=.9, edge=.4)
    a.line([q(.68, -.56), q(.68, -.06)], s * .05, '#cfdae0', 1, False, False)
    a.wash(_lid(q, .42, .94, -.03, .05), '#e3eaee', '#a9bac3', '#ffffff', volume=.8, edge=.5)
    a.outline(_lid(q, .42, .94, -1.24, .05), s * .016, '#b4c4cc', .9)
    a.line([q(.46, -1.12), q(.44, -.9)], s * .04, '#ffffff', .8)


def balloon_bunch(a, x, y, s, colors=('#e0b04e', '#2b2b31', '#f3e6c8', '#c9923a', '#4b4b55'), ribbon='#e0b04e'):
    """y: where the strings meet"""
    for i, (u, v, r) in enumerate(((-.62, -1.7, .4), (.64, -1.74, .4), (-.24, -2.3, .4), (.34, -2.36, .4), (-.34, -1.44, .38), (.3, -1.46, .38), (.02, -1.86, .44))):
        balloon(a, x + u * s, y + v * s, r * s, colors[i % len(colors)], end=(x, y))
    bow(a, x, y, s * .2, ribbon, 1.2)


# ---- at home ----

def house_key(a, x, y, s, color='#e9a06a', ribbon='#c8433c'):
    """A golden key with a small wooden house on its ring"""
    k = _q(x - s * .3, y + s * .12, s, 38)
    hoop(a, ring(*k(0, -.52), s * .25, s * .27), s * .13, GOLD[0], 1)
    hoop(a, ring(*k(-.02, -.53), s * .25, s * .27), s * .035, GOLD[2], .9)
    metal(a, quad(k(-.07, -.22), k(.07, -.22), k(.07, .92), k(-.07, .92)), GOLD)
    for v, l in ((.56, .24), (.72, .17), (.86, .27)):
        metal(a, quad(k(.04, v - .055), k(.04 + l, v - .055), k(.04 + l, v + .055), k(.04, v + .055)), GOLD)
    for v in (-.19, -.08):
        metal(a, quad(k(-.12, v - .035), k(.12, v - .035), k(.12, v + .035), k(-.12, v + .035)), GOLD)
    h = _q(x + s * .5, y + s * .34, s, -9)
    hoop(a, ring(x + s * .24, y - s * .36, s * .2), s * .035, SILVER[1], 1)
    a.line([(x + s * .36, y - s * .22), h(0, -.44)], s * .035, ribbon, 1, False, False)
    _tall(a, quad(h(-.34, -.12), h(.34, -.12), h(.34, .5), h(-.34, .5)), '#f3dcb9', depth=s * .1)
    _tall(a, quad(h(0, -.52), h(.48, -.08), h(-.48, -.08)), color, depth=s * .1)
    _tall(a, quad(h(-.1, .18), h(.12, .18), h(.12, .5), h(-.1, .5)), ribbon)
    a.wash(heart_points(*h(0, .03), s * .075, -9), ribbon, volume=.5)
    a.wash(ring(*h(0, -.35), s * .035), '#8a6a4a', volume=.2)


def moving_box(a, x, y, s, color='#d8a875'):
    """An open one with a plant, a lamp and books in it"""
    q = _q(x, y, s)
    for d, l in ((-118, .9), (-100, 1.1), (-80, 1.05), (-64, .84), (-136, .7)):
        leaf(a, *q(-.34, -.9), d, s * l, '#7fa36f', .34, bend=.1)
    a.line([q(.34, -.9), q(.36, -1.5)], s * .06, '#b98a4c', 1, False, False)
    _tall(a, quad(q(.16, -1.96), q(.54, -1.96), q(.74, -1.46), q(-.02, -1.46)), '#f2d79b')
    for i, (c, h) in enumerate((('#b8434a', .5), ('#3f6f9a', .42))):
        _tall(a, quad(q(.66 + i * .13, -.9 - h), q(.77 + i * .13, -.9 - h), q(.77 + i * .13, -.7), q(.66 + i * .13, -.7)), c)
    for k in (-1, 1):
        _tall(a, quad(q(k * .9, -.98), q(k * 1.28, -1.2), q(k * 1.24, -.98), q(k * .9, -.72)), light(color, .16))
    _tall(a, quad(q(-.92, -.98), q(.92, -.98), q(.88, 0), q(-.88, 0)), color, depth=s * .2, volume=.7)
    _tall(a, quad(q(-.92, -.98), q(.92, -.98), q(1.02, -.72), q(-1.02, -.72)), light(color, .24), volume=.6)
    a.wash(quad(q(-.13, -.72), q(.13, -.72), q(.13, -.36), q(-.13, -.36)), '#eed9b4', volume=.2, edge=.3, opacity=.85)
    a.wash(heart_points(*q(.5, -.32), s * .13), '#c8433c', volume=.4, edge=.5)


def monstera(a, x, y, s, pot='#e9dccb', green='#4f8a5f'):
    """A plant with large leaves with holes. y: the foot of its pot"""
    q = _q(x, y, s)
    for i, (u, v, t, r) in enumerate(((-.66, -1.5, -150, .46), (.7, -1.56, -28, .48), (-.3, -2.06, -112, .5), (.34, -2.16, -66, .52), (.02, -1.5, -84, .46), (-.8, -1.02, 172, .34), (.82, -1.06, 6, .36))):
        c = mix(green, ('#7fb07a', '#2f6a4a')[i % 2], .35)
        a.line([q(0, -.7), q(u * .4, -1.05 + v * .12), q(u, v)], s * .035, '#6f9a62', 1, False)
        cx, cy = q(u, v)
        w = s * r
        p = []
        for d in range(-150, 151, 6):
            k = 1.0 - .16 * (abs(d) / 150) ** 2
            if abs(d) > 24 and abs(d) < 138 and (abs(d) - 24) % 30 > 20:
                k *= .52
            p.append(polar(cx, cy, t + d, w * k * (1.12 if abs(d) < 14 else 1)))
        p.append(polar(cx, cy, t + 180, w * .24))
        a.wash(spline(p, n=5, tension=.3), c, dark(c, .4), light(c, .35), volume=.7, edge=.45, cloudy=.35)
        tip = polar(cx, cy, t, w)
        a.line([polar(cx, cy, t + 180, w * .24), tip], s * .018, light(c, .4), .8)
        for d in (-96, -62, -32, 32, 62, 96):
            a.line([polar(cx, cy, t, w * .1 * (1 - abs(d) / 60)), polar(cx, cy, t + d, w * .8)], s * .01, light(c, .36), .6)
    _tall(a, quad(q(-.42, -.76), q(.42, -.76), q(.32, 0), q(-.32, 0)), pot, depth=s * .14)
    _tall(a, quad(q(-.47, -.88), q(.47, -.88), q(.47, -.7), q(-.47, -.7)), light(pot, .2), depth=s * .07)


def cactus(a, x, y, s, pot='#d98a68', green='#6f9f78'):
    q = _q(x, y, s)
    for p in (spline([q(-.26, -.7), q(-.3, -1.3), q(-.2, -1.72), q(0, -1.84), q(.2, -1.72), q(.3, -1.3), q(.26, -.7)]),):
        _tall(a, p, green, depth=s * .14)
    for k, v in ((-1, -1.06), (1, -1.24)):
        a.line([q(k * .24, v), q(k * .54, v - .02), q(k * .56, v - .36)], s * .22, dark(green, .1), 1, False)
        a.line([q(k * .22, v - .03), q(k * .5, v - .05), q(k * .52, v - .36)], s * .07, light(green, .35), .8, False)
    for u in (-.14, 0, .14):
        a.line([q(u, -.74), q(u * 1.15, -1.2), q(u * .7, -1.7)], s * .018, dark(green, .35), .6)
    for _ in range(26):
        u, v = a.r.uniform(-.2, .2), a.r.uniform(-1.66, -.8)
        a.line([q(u, v), q(u + a.r.uniform(-.05, .05), v - .06)], s * .012, '#fff8e0', .9, False, False)
    blossom(a, *q(0, -1.86), s * .17, '#f2a0ae')
    _tall(a, quad(q(-.44, -.62), q(.44, -.62), q(.32, 0), q(-.32, 0)), pot, depth=s * .14)
    _tall(a, quad(q(-.5, -.78), q(.5, -.78), q(.5, -.58), q(-.5, -.58)), light(pot, .14), depth=s * .08)


def armchair(a, x, y, s, color='#d99a5b', wood='#8a5f43', pillow='#f4e6cf'):
    q = _q(x, y, s)
    for u, t in ((-.72, -.06), (.72, .06), (-.42, -.03), (.42, .03)):
        a.line([q(u, -.34), q(u + t, -.02)], s * .08, wood, 1, 'end', False)
    _tall(a, spline([q(-.66, -.7), q(-.72, -1.5), q(-.5, -1.84), q(0, -1.92), q(.5, -1.84), q(.72, -1.5), q(.66, -.7)], tension=.45), color, depth=s * .24)
    for u in (-.36, 0, .36):
        a.line([q(u * .8, -1.84 + abs(u) * .1), q(u, -1.3), q(u, -.9)], s * .022, dark(color, .3), .6)
    a.wash(spline([q(-.32, -1.32), q(.3, -1.36), q(.34, -.84), q(-.3, -.8)], tension=.3), pillow, dark(pillow, .25), '#ffffff', volume=.8, edge=.45)
    for i in range(4):
        a.line([q(-.26 + i * .17, -1.28), q(-.24 + i * .17, -.86)], s * .03, '#c8705a', .7, False, False)
    _tall(a, spline([q(-.68, -.86), q(.68, -.86), q(.72, -.62), q(.66, -.46), q(-.66, -.46), q(-.72, -.62)], tension=.35), light(color, .1), depth=s * .12)
    for k in (-1, 1):
        _tall(a, spline([q(k * .6, -1.1), q(k * .84, -1.18), q(k * 1.0, -1.0), q(k * .96, -.34), q(k * .62, -.34)], tension=.35), dark(color, .04), depth=s * .12)
    _tall(a, quad(q(-.64, -.48), q(.64, -.48), q(.64, -.3), q(-.64, -.3)), dark(color, .12), depth=s * .08)


def floor_lamp(a, x, y, s, shade='#f4dfb2', wood='#a9744a'):
    q = _q(x, y, s)
    a.glow(*q(0, -1.5), s * .9, '#ffe2a0', .5)
    for k in (-.34, .34, .04):
        a.line([q(0, -1.3), q(k, 0)], s * .045, wood if k != .04 else dark(wood, .2), 1, False, False)
    _tall(a, quad(q(-.26, -2.0), q(.26, -2.0), q(.46, -1.3), q(-.46, -1.3)), shade, depth=s * .16)
    a.glow(*q(0, -1.5), s * .3, '#fffbe6', .8)


def front_door(a, x, y, s, color='#4f7a68', frame='#f5efe2'):
    """With steps, a wreath and two small trees. y: the foot of the steps"""
    q = _q(x, y, s)
    _tall(a, quad(q(-.72, -2.2), q(.72, -2.2), q(.72, -.16), q(-.72, -.16)), frame, volume=.5)
    _tall(a, quad(q(-.8, -2.34), q(.8, -2.34), q(.78, -2.16), q(-.78, -2.16)), frame, volume=.6)
    _tall(a, quad(q(-.56, -2.06), q(.56, -2.06), q(.56, -.18), q(-.56, -.18)), color, volume=.5, depth=s * .14)
    for u in (-.27, .27):
        for v0, v1 in ((-.86, -.34),):
            a.wash(quad(q(u - .18, v0), q(u + .18, v0), q(u + .18, v1), q(u - .18, v1)), dark(color, .08), volume=-.6, edge=.5)
    a.outline(ring(*q(0, -1.46), s * .3), s * .06, '#8a6a4a', .9)
    for i in range(22):
        px, py = polar(*q(0, -1.46), i * 360 / 22, s * .3)
        leaf(a, px, py, i * 360 / 22 + 70, s * .17, ('#8fae7a', '#a9bf8a')[i % 2], .4)
    for d, c in ((60, '#f2b3bd'), (90, '#fbf3e6'), (118, '#e8909c'), (35, '#fbf3e6')):
        blossom(a, *polar(*q(0, -1.46), d, s * .3), s * .085, c)
    metal(a, ring(*q(.44, -1.0), s * .05), GOLD)
    for i, r in ((0, .86), (1, 1.04)):
        _tall(a, quad(q(-r, -.18 + i * .09), q(r, -.18 + i * .09), q(r, -.08 + i * .09), q(-r, -.08 + i * .09)), '#d8d2c6', volume=.5)
    for k in (-1, 1):
        u = k * 1.12
        for v, r in ((-1.3, .17), (-1.06, .25), (-.78, .31)):
            a.wash(ring(*q(u, v), s * r, s * r * .9), '#7fa36f', '#4a6f4c', '#b9d0a0', volume=.9, edge=.4, cloudy=.5)
        _tall(a, quad(q(u - .24, -.56), q(u + .24, -.56), q(u + .18, 0), q(u - .18, 0)), '#d98a68')


def place_setting(a, x, y, s, rim='#d8b25f', napkin='#9fb39a'):
    """A plate with a napkin, a fork and a knife, from above. x, y: its middle"""
    q = _q(x, y, s)
    a.cloudlet(ring(x + s * .04, y + s * .06, s * .72), '#8a7f78', s * .04, .28, .1)
    a.wash(ring(x, y, s * .7), '#fdfcf9', '#c9c6c0', '#ffffff', volume=.7, edge=.3, depth=s * .1)
    a.outline(ring(x, y, s * .66), s * .022, rim, .95)
    a.wash(ring(x, y, s * .47), '#fbf9f4', '#cfcbc3', '#ffffff', volume=-.5, edge=.25, depth=s * .06)
    a.outline(ring(x, y, s * .44), s * .01, rim, .8)
    f = (rim, dark(rim, .4), light(rim, .7))
    metal(a, quad(q(-.94, -.1), q(-.89, -.1), q(-.885, .66), q(-.945, .66)), f)
    metal(a, spline([q(-1.02, -.3), q(-.915, -.02), q(-.81, -.3), q(-.84, -.16), q(-.915, -.06), q(-.99, -.16)], tension=.4), f)
    for u in (-1.01, -.945, -.885, -.82):
        metal(a, quad(q(u - .014, -.64), q(u + .014, -.64), q(u + .018, -.24), q(u - .018, -.24)), f)
    metal(a, quad(q(.89, .02), q(.95, .02), q(.96, .66), q(.88, .66)), f)
    metal(a, spline([q(.89, .04), q(.88, -.5), q(.92, -.68), q(1.0, -.5), q(.98, .04)], tension=.4), SILVER)
    a.wash(quad(q(-.17, -.4), q(.17, -.4), q(.14, .44), q(-.14, .44)), napkin, dark(napkin, .25), light(napkin, .5), volume=.5, edge=.45)
    leaf(a, *q(-.02, .2), -112, s * .36, '#6f8f5c', .3)
    leaf(a, *q(.02, .2), -70, s * .4, '#8aa673', .3)
    a.line([q(-.16, .12), q(0, .15), q(.16, .12)], s * .04, rim, 1, False)


# ---- for a shop ----

def perfume(a, x, y, s, color='#f3bfae', cap='#2b2b31', label='#fffaf2'):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y - s * .02, s * .8, s * .07), dark(color, .5), s * .04, .35, .1)
    _tall(a, quad(q(-.68, -1.3), q(.68, -1.3), q(.68, 0), q(-.68, 0)), light(color, .6), depth=s * .12, volume=.8)
    _tall(a, quad(q(-.56, -1.1), q(.56, -1.1), q(.56, -.12), q(-.56, -.12)), color, depth=s * .2, volume=.9)
    a.wash(quad(q(-.55, -1.1), q(.55, -1.1), q(.55, -.96), q(-.55, -.96)), light(color, .55), volume=.3, edge=.2)
    metal(a, quad(q(-.2, -1.46), q(.2, -1.46), q(.2, -1.28), q(-.2, -1.28)), GOLD)
    _tall(a, quad(q(-.31, -1.98), q(.31, -1.98), q(.31, -1.44), q(-.31, -1.44)), cap, depth=s * .1)
    a.line([q(-.22, -1.9), q(-.22, -1.52)], s * .06, '#ffffff', .4, False, False)
    a.wash(quad(q(-.36, -.86), q(.36, -.86), q(.36, -.36), q(-.36, -.36)), label, dark(label, .14), '#ffffff', volume=.2, edge=.35)
    a.outline(quad(q(-.32, -.82), q(.32, -.82), q(.32, -.4), q(-.32, -.4)), s * .012, '#c79a41', .9)
    a.line([q(-.61, -1.2), q(-.61, -.1)], s * .05, '#ffffff', .8, False, False)
    a.line([q(.62, -1.2), q(.62, -.1)], s * .025, '#ffffff', .6, False, False)


def cream_jar(a, x, y, s, color='#f6f1e8', lid='#d9b18c'):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y + s * .05, s, s * .09), '#6a5a4a', s * .04, .32, .1)
    _tall(a, _rod(q, -.92, .92, -.86, -.06, .13), color, depth=s * .22)
    _tall(a, _rod(q, -.96, .96, -1.26, -.86, .13), lid, depth=s * .2)
    for i in range(23):
        d = 176 - i * 7.8
        u, c = .96 * math.cos(math.radians(d)), .13 * math.sin(math.radians(d))
        a.line([q(u, -1.2 + c), q(u, -.9 + c)], s * .012, dark(lid, .25), .5, False, False)
    a.wash(_lid(q, -.96, .96, -1.26, .13), light(lid, .3), dark(lid, .1), light(lid, .7), volume=.4, edge=.5)
    a.line([q(-.74, -.68), q(-.74, -.14)], s * .09, '#ffffff', .7)


def serum(a, x, y, s, color='#b9733c', cap='#f4efe6', label='#fbf6ec'):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y + s * .02, s * .5, s * .06), '#6a5a4a', s * .04, .32, .1)
    _tall(a, spline([q(-.13, -1.56), q(-.12, -1.84), q(0, -1.98), q(.12, -1.84), q(.13, -1.56)]), cap)
    _tall(a, _rod(q, -.2, .2, -1.58, -1.22, .03), GOLD[0], volume=1.1)
    for i in range(9):
        a.line([q(-.17 + i * .043, -1.53), q(-.17 + i * .043, -1.22)], s * .012, GOLD[1], .6, False, False)
    _tall(a, spline([q(-.2, -1.22), q(-.44, -1.08), q(-.46, -.9), q(-.46, -.1), q(-.4, .0), q(.4, .0), q(.46, -.1), q(.46, -.9), q(.44, -1.08), q(.2, -1.22)], tension=.35), color, depth=s * .14)
    a.wash(quad(q(-.46, -.86), q(.46, -.86), q(.46, -.2), q(-.46, -.2)), label, dark(label, .22), '#ffffff', volume=.6, edge=.3, depth=s * .1)
    a.line([q(-.37, -1.0), q(-.38, -.1)], s * .06, '#ffffff', .5)


def headphones(a, x, y, s, color='#e9e4dc', soft='#3a3d48', accent='#e0764a'):
    band = [polar(x, y, d, s * .78) for d in range(184, 357, 6)]
    a.line(band, s * .17, dark(color, .25), 1, False, False)
    a.line([(u - s * .01, v - s * .01) for u, v in band], s * .13, color, 1, False, False)
    a.line([polar(x, y, d, s * .71) for d in range(216, 325, 6)], s * .09, soft, 1, False, False)
    a.line([polar(x, y, d, s * .81) for d in range(200, 262, 6)], s * .03, '#ffffff', .8)
    for k in (-1, 1):
        q = _q(x + k * s * .76, y + s * .26, s, k * -7)
        metal(a, quad(q(-.035, -.5), q(.035, -.5), q(.035, -.1), q(-.035, -.1)), SILVER)
        _tall(a, spline([q(-k * .04, -.42), q(-k * .25, -.32), q(-k * .27, .32), q(-k * .04, .42)], tension=.4), soft, depth=s * .1)
        _tall(a, spline([q(-k * .08, -.44), q(k * .14, -.38), q(k * .25, 0), q(k * .14, .38), q(-k * .08, .44)], tension=.45), color, depth=s * .13)
        a.line([q(k * .1, -.3), q(k * .18, 0), q(k * .1, .3)], s * .03, accent, 1)


def honey_jar(a, x, y, s, honey='#eda52c', lid='#f3e6c8'):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y + s * .02, s * .86, s * .08), '#7a5a2a', s * .04, .32, .1)
    _tall(a, spline([q(-.6, -1.36), q(-.8, -1.16), q(-.84, -.6), q(-.78, -.1), q(-.6, .02), q(.6, .02), q(.78, -.1), q(.84, -.6), q(.8, -1.16), q(.6, -1.36)], tension=.42), honey, depth=s * .24)
    a.glow(*q(.3, -.3), s * .5, '#ffd766', .7)
    a.line([q(-.68, -1.1), q(-.71, -.6), q(-.66, -.18)], s * .09, '#ffffff', .6)
    _tall(a, _rod(q, -.64, .64, -1.66, -1.36, .05), lid)
    cloth = [q(-.78, -1.3), q(-.66, -1.62), q(-.58, -1.84), q(-.2, -1.95), q(.2, -1.95), q(.58, -1.84), q(.66, -1.62), q(.78, -1.3), q(.56, -1.38), q(.36, -1.26), q(.14, -1.36), q(-.08, -1.25), q(-.32, -1.36), q(-.54, -1.27)]
    p = spline(cloth, tension=.4)
    a.wash(p, lid, dark(lid, .28), '#ffffff', volume=.7, edge=.4)
    for i in range(-4, 5):
        a.line([q(i * .2, -2), q(i * .22, -1.2)], s * .03, '#d98a4a', .55, False, False, inside=p)
    for j in range(5):
        a.line([q(-.9, -1.9 + j * .15), q(.9, -1.9 + j * .15)], s * .03, '#d98a4a', .55, False, False, inside=p)
    a.line([q(-.66, -1.52), q(0, -1.46), q(.66, -1.52)], s * .05, '#a9744a', 1, False)
    bow(a, *q(.1, -1.46), s * .17, '#a9744a', 1)
    d = _q(*q(1.02, -.5), s, 24)
    metal(a, quad(d(-.045, -1.2), d(.045, -1.2), d(.045, .1), d(-.045, .1)), ('#c98f58', '#7d5128', '#f3d3a4'))
    for i in range(5):
        a.wash(ring(*d(0, .06 + i * .1), s * (.13, .17, .19, .17, .12)[i], s * .05, 24), '#c98f58', '#7d5128', '#f3d3a4', volume=1.0, edge=.5)
    a.line([d(0, .5), d(.05, .62)], s * .05, honey, .95)


def coffee_bag(a, x, y, s, color='#2f4a42', label='#f3e6cf', beans=True):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y + s * .01, s * .8, s * .07), '#3a2a20', s * .04, .35, .1)
    p = spline([q(-.6, -1.84), q(-.62, -1.5), q(-.7, -1.1), q(-.7, -.3), q(-.62, 0), q(0, .03), q(.62, 0), q(.7, -.3), q(.7, -1.1), q(.62, -1.5), q(.6, -1.84)], tension=.3)
    _tall(a, p, color, depth=s * .2, volume=.8, cloudy=.3)
    for k in (-1, 1):
        a.line([q(k * .6, -1.5), q(k * .5, -.9), q(k * .56, -.1)], s * .03, light(color, .3), .5)
        a.line([q(k * .46, -1.44), q(k * .1, -1.36)], s * .025, dark(color, .4), .6)
    _tall(a, quad(q(-.63, -1.98), q(.63, -1.98), q(.62, -1.66), q(-.62, -1.66)), dark(color, .1))
    metal(a, quad(q(-.67, -1.78), q(.67, -1.78), q(.67, -1.7), q(-.67, -1.7)), GOLD)
    a.wash(quad(q(-.45, -1.24), q(.45, -1.24), q(.45, -.34), q(-.45, -.34)), label, dark(label, .16), '#ffffff', volume=.25, edge=.35)
    if beans:
        for u, v, t in ((-.92, .0, 30), (-.66, .1, -20), (.72, .1, 10), (.98, -.02, 60), (.86, .2, -40), (-.84, .22, 80)):
            bx, by = q(u, v - .08)
            a.wash(ring(bx, by, s * .12, s * .085, t), '#6b3f26', '#35190c', '#b98258', volume=1.1, edge=.5)
            a.line([polar(bx, by, t, s * .1), polar(bx, by, t + 70, s * .02), polar(bx, by, t + 180, s * .1)], s * .02, '#2a140a', .9)


def candle_jar(a, x, y, s, color='#efe3d2', label='#fffaf2'):
    q = _q(x, y, s)
    a.glow(*q(0, -1.3), s * 1.2, '#ffd98a', .45)
    a.cloudlet(ring(x, y + s * .03, s * .74, s * .08), '#6a5a4a', s * .04, .32, .1)
    _tall(a, _rod(q, -.66, .66, -1.3, -.06, .1), light(color, .5), depth=s * .16, volume=.7)
    _tall(a, _rod(q, -.6, .6, -.96, -.1, .09), color, depth=s * .2)
    a.wash(_lid(q, -.6, .6, -.96, .09), mix(light(color, .5), '#ffe3a0', .5), volume=.2, edge=.3)
    a.outline(_lid(q, -.66, .66, -1.3, .1), s * .022, '#d5cdbf', 1)
    a.line([q(0, -.95), q(0, -1.08)], s * .03, '#4a3a30', 1, False, False)
    _flame(a, *q(0, -1.2), s * .13)
    a.wash(quad(q(-.4, -.76), q(.4, -.76), q(.4, -.22), q(-.4, -.22)), label, dark(label, .14), '#ffffff', volume=.3, edge=.4)
    a.line([q(-.54, -1.16), q(-.55, -.14)], s * .06, '#ffffff', .7)


def watch(a, x, y, s, strap='#8a5638', face_='#fbf8f0', tones=GOLD):
    q = _q(x, y, s)
    for k in (-1, 1):
        _tall(a, spline([q(-.3, k * .4), q(-.26, k * .95), q(-.2, k * 1.0), q(.2, k * 1.0), q(.26, k * .95), q(.3, k * .4)], tension=.2), strap, depth=s * .1)
        for u in (-.2, .2):
            for i in range(6):
                a.line([q(u * (1 - i * .03), k * (.58 + i * .07)), q(u * (1 - i * .03), k * (.61 + i * .07))], s * .016, light(strap, .5), .9, False, False)
    for v in (.68, .78, .88):
        a.wash(ring(*q(0, v), s * .022), dark(strap, .6), volume=0)
    metal(a, quad(q(.5, -.07), q(.62, -.07), q(.62, .07), q(.5, .07)), tones)
    metal(a, ring(x, y, s * .54), tones, depth=s * .1)
    metal(a, ring(x, y, s * .47), (tones[1], dark(tones[1], .3), tones[0]), volume=-.6)
    a.wash(ring(x, y, s * .44), face_, dark(face_, .2), '#ffffff', volume=-.3, edge=.3)
    for i in range(12):
        a.line([polar(x, y, i * 30, s * (.33 if i % 3 == 0 else .37)), polar(x, y, i * 30, s * .41)], s * (.026 if i % 3 == 0 else .014), tones[1], 1, False, False)
    a.line([(x, y), polar(x, y, -150, s * .22)], s * .034, '#2b2b31', 1, False, False)
    a.line([(x, y), polar(x, y, -42, s * .33)], s * .024, '#2b2b31', 1, False, False)
    a.line([polar(x, y, 92, -s * .08), polar(x, y, 92, s * .35)], s * .01, '#c8433c', 1, False, False)
    metal(a, ring(x, y, s * .03), tones)
    a.line([polar(x, y, d, s * .38) for d in (196, 215, 235)], s * .035, '#ffffff', .7)


def phone(a, x, y, s, color='#2b2f3b', screen=('#7a5cff', '#ff7aa8'), turn=-12):
    q = _q(x, y, s, turn)
    r = .09
    def plate(w, h, k):
        out = []
        for cx, cy, d in ((w - k, -h + k, 270), (w - k, h - k, 0), (-w + k, h - k, 90), (-w + k, -h + k, 180)):
            out += [q(cx + k * math.cos(math.radians(d + i * 15)), cy + k * math.sin(math.radians(d + i * 15))) for i in range(7)]
        return out
    a.cloudlet([(u + s * .05, v + s * .07) for u, v in plate(.5, 1, r)], '#20222c', s * .05, .35, .1)
    _tall(a, plate(.5, 1.0, .13), color, depth=s * .05)
    a.wash(plate(.455, .955, r), screen[0], screen[0], screen[0], volume=0, edge=0, cloudy=.1, toward=(*q(.3, .7), screen[1], s * 1.7))
    a.glow(*q(-.2, -.5), s * .5, '#ffffff', .28)
    a.wash(plate(.12, .028, .027), '#14161d', volume=0, edge=0) if False else a.wash([q(u, v - .86) for u, v in ((-.12, 0), (-.1, -.028), (.1, -.028), (.12, 0), (.1, .028), (-.1, .028))], '#14161d', volume=0, edge=0)
    a.line([q(-.47, -.8), q(-.47, .8)], s * .012, '#ffffff', .6, False, False)


def chocolate(a, x, y, s, wrap='#c8433c', foil_=SILVER, bar='#6b3f26', turn=-14):
    q = _q(x, y, s, turn)
    a.cloudlet([(u + s * .03, v + s * .05) for u, v in quad(q(-.5, -1), q(.5, -1), q(.5, 1), q(-.5, 1))], '#3a2418', s * .05, .35, .1)
    _tall(a, quad(q(-.46, -1.0), q(.46, -1.0), q(.46, .2), q(-.46, .2)), bar, volume=.5)
    for i in range(3):
        for j in range(3):
            u, v = -.305 + i * .305, -.84 + j * .3
            _tall(a, quad(q(u - .13, v - .125), q(u + .13, v - .125), q(u + .13, v + .125), q(u - .13, v + .125)), light(bar, .08), volume=1.2, depth=s * .04)
    edge = [q(-.53, -.02), q(-.4, -.16), q(-.27, -.06), q(-.12, -.18), q(.02, -.07), q(.18, -.2), q(.3, -.08), q(.42, -.17), q(.53, -.04), q(.53, .3), q(-.53, .3)]
    metal(a, edge, foil_, volume=.9)
    _tall(a, quad(q(-.54, .08), q(.54, .08), q(.54, 1.02), q(-.54, 1.02)), wrap, depth=s * .1, volume=.7)
    metal(a, quad(q(-.54, .18), q(.54, .18), q(.54, .22), q(-.54, .22)), GOLD)
    metal(a, quad(q(-.54, .88), q(.54, .88), q(.54, .92), q(-.54, .92)), GOLD)
    a.wash(quad(q(-.38, .34), q(.38, .34), q(.38, .76), q(-.38, .76)), '#fbf1de', volume=.2, edge=.35)


def juice(a, x, y, s, color='#f29a3a', label='#fffaf0', cap='#4f8a5f'):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y + s * .01, s * .6, s * .06), '#6a4a20', s * .04, .32, .1)
    p = spline([q(-.19, -1.72), q(-.2, -1.5), q(-.44, -1.22), q(-.48, -.9), q(-.48, -.12), q(-.4, 0), q(.4, 0), q(.48, -.12), q(.48, -.9), q(.44, -1.22), q(.2, -1.5), q(.19, -1.72)], tension=.38)
    _tall(a, p, light(color, .75), depth=s * .14, volume=.6)
    f = spline([q(-.17, -1.44), q(-.4, -1.2), q(-.44, -.9), q(-.44, -.14), q(-.37, -.04), q(.37, -.04), q(.44, -.14), q(.44, -.9), q(.4, -1.2), q(.17, -1.44)], tension=.38)
    _tall(a, f, color, depth=s * .16)
    a.line([q(-.34, -1.16), q(-.38, -.8), q(-.37, -.16)], s * .06, '#ffffff', .6)
    _tall(a, _rod(q, -.22, .22, -1.94, -1.7, .03), cap)
    a.wash(quad(q(-.48, -.84), q(.48, -.84), q(.48, -.3), q(-.48, -.3)), label, dark(label, .2), '#ffffff', volume=.5, edge=.3, depth=s * .1)
    ox, oy = q(.66, -.24)
    a.wash(ring(ox, oy, s * .26), '#f6a437', '#c9661a', '#ffd98a', volume=.8, edge=.4)
    a.wash(ring(ox, oy, s * .215), '#fff0cf', volume=.1, edge=.1)
    for i in range(9):
        a.wash(petal(ox, oy, i * 40, s * .2, s * .125, .1), '#f7ae45', '#e07a1f', '#ffdf9a', volume=.5, edge=.3)
    leaf(a, ox - s * .1, oy + s * .2, 20, s * .34, '#6f9f5c')


def handbag(a, x, y, s, color='#c8705a', tones=GOLD):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y + s * .01, s * .96, s * .08), '#4a3028', s * .04, .32, .1)
    for w, c in ((.12, dark(color, .25)), (.07, light(color, .12))):
        a.line([q(-.48, -1.06), q(-.44, -1.6), q(0, -1.84), q(.44, -1.6), q(.48, -1.06)], s * w, c, 1, False)
    _tall(a, spline([q(-.74, -1.14), q(-.9, -.5), q(-.9, -.06), q(-.7, 0), q(.7, 0), q(.9, -.06), q(.9, -.5), q(.74, -1.14)], tension=.32), color, depth=s * .2)
    flap = spline([q(-.77, -1.18), q(-.86, -.8), q(-.7, -.56), q(0, -.42), q(.7, -.56), q(.86, -.8), q(.77, -1.18)], tension=.36)
    _tall(a, flap, light(color, .1), depth=s * .14)
    st = spline([q(-.8, -.8), q(-.66, -.61), q(0, -.48), q(.66, -.61), q(.8, -.8)], False, tension=.4)
    for i in range(0, len(st) - 3, 5):
        a.line([st[i], st[i + 2]], s * .014, light(color, .6), .9, False, False)
    for k in (-.48, .48):
        metal(a, ring(*q(k, -1.06), s * .075), tones)
    metal(a, quad(q(-.13, -.58), q(.13, -.58), q(.13, -.34), q(-.13, -.34)), tones)
    a.wash(ring(*q(0, -.46), s * .035), dark(tones[1], .3), volume=0)
    a.line([q(.56, -1.0), q(.6, -.66)], s * .022, tones[0], 1, False, False)
    _tall(a, quad(q(.53, -.68), q(.68, -.68), q(.7, -.36), q(.51, -.36)), '#f4e6cf')
