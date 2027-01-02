# Paints what belongs to a nursery, a kindergarten, a school and the desk of a student.
"""exports: backpack, school_bus, blackboard, hand_bell, rulers, stacking_rings, toy_train, chick, handprints, crayons, soap, cot, magnifier,
         light_bulb, telescope, notebook, laptop, school_house, lunch_plate, alarm_clock, calculator, paint_box
used_by: paint-pictures.py
related: scholar.py has the university, the owl and the laboratory, honors.py caps and blocks, props.py books, pencils, apple and globe
rules:   y is the foot of a thing that stands and the middle of everything else, s about half of the size. No letters and no numbers:
         they are texts of the template
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | school templates | created
"""

import math

from botanica import dark, light, mix, polar
from cradle import hoop
from goods import _flame, _lid, _q, _rod, _tall
from honors import GOLD, SILVER, metal
from props import apple, cloud, heart_points, pencil, quad, star
from watercolor import ring, spline


def _round(q, u0, v0, u1, v1, r):
    """A box with round corners"""
    p = []
    for cu, cv, t in ((u1 - r, v0 + r, -90), (u1 - r, v1 - r, 0), (u0 + r, v1 - r, 90), (u0 + r, v0 + r, 180)):
        p += [q(cu + r * math.cos(math.radians(t + d)), cv + r * math.sin(math.radians(t + d))) for d in range(0, 91, 15)]
    return p


def _eyes(a, q, u, v, gap, r, s, smile=True):
    for k in (-1, 1):
        a.wash(ring(*q(u + k * gap, v), s * r), '#3b2f35', volume=.3, edge=.2)
        a.wash(ring(*q(u + k * gap - r * .3, v - r * .35), s * r * .34), '#ffffff', volume=0, edge=0)
    if smile:
        a.line([q(u - gap * .45, v + r * 1.5), q(u, v + r * 2.5), q(u + gap * .45, v + r * 1.5)], s * r * .5, '#3b2f35', .9)


def backpack(a, x, y, s, color='#e0655a', second='#3f6f9a', flap='#f2b64a'):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y - s * .01, s * .86, s * .07), '#6a5a4a', s * .04, .3, .1)
    hoop(a, ring(*q(0, -1.94), s * .2, s * .17), s * .07, dark(second, .1))
    for k in (-1, 1):
        _tall(a, _round(q, k * .78 - .2, -.92, k * .78 + .2, -.1, .14), second, depth=s * .1)
    _tall(a, spline([q(-.74, -.06), q(-.78, -1.0), q(-.66, -1.62), q(-.34, -1.88), q(0, -1.92), q(.34, -1.88), q(.66, -1.62), q(.78, -1.0), q(.74, -.06), q(0, 0)], tension=.38), color, depth=s * .2)
    a.line([q(-.6, -1.2), q(-.5, -1.54), q(-.26, -1.72), q(0, -1.75), q(.26, -1.72), q(.5, -1.54), q(.6, -1.2)], s * .03, dark(color, .35), .8, False)
    _tall(a, _round(q, -.58, -.9, .58, -.12, .16), light(color, .12), depth=s * .12)
    _tall(a, spline([q(-.62, -.94), q(.62, -.94), q(.6, -.66), q(.3, -.5), q(0, -.46), q(-.3, -.5), q(-.6, -.66)], tension=.3), flap, depth=s * .08)
    metal(a, ring(*q(0, -.5), s * .065), GOLD)
    a.wash([polar(*q(0, -1.33), -90 + i * 36, s * (.2 if i % 2 == 0 else .095)) for i in range(10)], flap, dark(flap, .3), light(flap, .6), volume=.7, edge=.4)
    a.line([q(-.66, -1.1), q(-.66, -.3)], s * .05, '#ffffff', .4)


def school_bus(a, x, y, s, color='#f5b832'):
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * 1.26, s * .07), '#5a5a5a', s * .04, .35, .1)
    _tall(a, spline([q(-1.2, -.2), q(-1.22, -1.1), q(-1.1, -1.28), q(.62, -1.28), q(.76, -1.16), q(.84, -.76), q(1.16, -.68), q(1.26, -.5), q(1.24, -.2)], tension=.22), color, depth=s * .16)
    for i in range(4):
        u = -1.08 + i * .41
        a.wash(_round(q, u, -1.08, u + .33, -.74, .05), '#cfe6f0', '#8fb4c6', '#ffffff', volume=.5, edge=.55)
        if i in (0, 2, 3):
            skin, hair = (('#f3cdb2', '#6a3f2a'), None, ('#c98d66', '#2f2320'), ('#f6d6bf', '#d9973f'))[i]
            w = _round(q, u, -1.08, u + .33, -.74, .05)
            a.wash(ring(*q(u + .165, -.85), s * .115), hair, volume=.5, inside=w)
            a.wash(ring(*q(u + .165, -.81), s * .09), skin, volume=.4, inside=w)
            _eyes(a, q, u + .165, -.82, .035, .014, s)
    a.wash(quad(q(.6, -1.1), q(.68, -1.06), q(.76, -.74), q(.6, -.74)), '#cfe6f0', '#8fb4c6', '#ffffff', volume=.4, edge=.5)
    for v in (-.58, -.46):
        a.line([q(-1.18, v), q(.72, v)], s * .035, '#3a3431', .9, False, False)
    a.wash(ring(*q(1.16, -.46), s * .07), '#fff3c4', '#e0a93a', '#ffffff', volume=.6, edge=.6)
    _tall(a, _round(q, -1.24, -.28, 1.3, -.17, .05), '#4b4643')
    for u in (-.74, .74):
        a.wash(ring(*q(u, -.2), s * .22), '#3f3b3c', '#1d1b1d', '#7a7577', volume=.9, edge=.3)
        metal(a, ring(*q(u, -.2), s * .1), SILVER)
    a.wash(_round(q, -.98, -1.36, -.84, -1.26, .03), '#d8473c')
    a.wash(_round(q, .4, -1.36, .54, -1.26, .03), '#d8473c')


def blackboard(a, x, y, s, wood='#c08a55', board='#33594d'):
    """Empty, with a ledge, chalk and a sponge. x, y: its middle, 1.5 : 1"""
    q = _q(x, y, s)
    _tall(a, _round(q, -1.5, -1, 1.5, 1, .06), wood, depth=s * .07)
    a.wash(_round(q, -1.38, -.88, 1.38, .86, .02), board, dark(board, .3), light(board, .2), volume=.25, edge=.5, cloudy=.5, grain=.2)
    for _ in range(9):
        u, v = a.r.uniform(-1.1, .8), a.r.uniform(-.7, .6)
        a.cloudlet([q(u, v), q(u + .5, v - .06), q(u + .55, v + .1), q(u + .05, v + .14)], '#dfe9e2', s * .06, .12, .6)
    _tall(a, _round(q, -1.56, .92, 1.56, 1.06, .04), dark(wood, .06), depth=s * .05)
    for u, c in ((-.9, '#ffffff'), (-.66, '#f6c6cf'), (-.42, '#f8e08a')):
        _tall(a, _round(q, u, .86, u + .19, .93, .03), c)
    _tall(a, _round(q, .7, .8, 1.06, .93, .03), '#f0c25a')


def hand_bell(a, x, y, s, turn=-16, wood='#8a5638'):
    q = _q(x, y, s, turn)
    a.wash(ring(*q(0, .82), s * .14), GOLD[1], volume=1.0)
    metal(a, spline([q(-.2, -.3), q(-.42, -.02), q(-.5, .42), q(-.72, .72), q(0, .8), q(.72, .72), q(.5, .42), q(.42, -.02), q(.2, -.3), q(0, -.36)], tension=.42), GOLD, depth=s * .18)
    a.line([q(-.7, .68), q(0, .76), q(.7, .68)], s * .05, GOLD[1], .9)
    a.line([q(-.3, -.02), q(-.38, .48)], s * .07, '#fffbe6', .8)
    metal(a, ring(*q(0, -.36), s * .15, s * .09, turn), GOLD)
    _tall(a, spline([q(-.1, -.4), q(-.15, -.72), q(-.11, -1.02), q(0, -1.1), q(.11, -1.02), q(.15, -.72), q(.1, -.4)]), wood, depth=s * .08)
    for k in (-1, 1):
        for r in (.92, 1.1):
            a.line([polar(*q(0, .3), turn + 90 - 90 * k + d, s * r) for d in (-16, 0, 16)], s * .035, '#e0ae45', .8)


def rulers(a, x, y, s, wood='#f0c368', glass='#8fc4dc'):
    """A ruler, a set square and a pair of scissors' friend: the eraser"""
    q = _q(x, y, s, -32)
    _tall(a, quad(q(-1.1, -.1), q(1.1, -.1), q(1.1, .16), q(-1.1, .16)), wood, volume=.5)
    for i in range(41):
        u = -1.04 + i * .052
        a.line([q(u, -.095), q(u, -.095 + (.12 if i % 5 == 0 else .06))], s * .012, '#5a4028', .9, False, False)
    k = _q(x - s * .1, y + s * .1, s, 8)
    outer, inner = [k(-.72, -.82), k(-.72, .7), k(.86, .7)], [k(-.5, -.2), k(-.5, .46), k(.2, .46)]
    a.wash(outer + [outer[0]] + [inner[0], inner[2], inner[1], inner[0]], glass, dark(glass, .3), '#ffffff', volume=.4, edge=.7, opacity=.72)
    for i in range(27):
        a.line([k(-.66 + i * .05, .7), k(-.66 + i * .05, .7 - (.1 if i % 5 == 0 else .05))], s * .011, '#2c5a72', .9, False, False)
    e = _q(x + s * .62, y + s * .1, s, 24)
    _tall(a, _round(e, -.3, -.16, .3, .16, .05), '#f6f1ec')
    _tall(a, _round(e, -.06, -.17, .31, .17, .05), '#e0708a')


def stacking_rings(a, x, y, s):
    q = _q(x, y, s)
    _tall(a, _rod(q, -.7, .7, -.14, -.05, .08), '#e9cfa4', depth=s * .08)
    _tall(a, _rod(q, -.07, .07, -1.7, -.2, .02), '#e9cfa4')
    for i, (c, r) in enumerate((('#5f97d4', .68), ('#5fb39a', .59), ('#f7c548', .5), ('#f2975a', .41), ('#ee6b5f', .32))):
        v = -.3 - i * .25
        _tall(a, _round(q, -r, v - .14, r, v + .14, .139), c, depth=s * .12)
        a.line([q(-r * .7, v - .06), q(r * .1, v - .07)], s * .04, '#ffffff', .6)
    _tall(a, ring(*q(0, -1.68), s * .19), '#b583cf', depth=s * .1)
    a.wash(ring(*q(-.06, -1.75), s * .05), '#ffffff', volume=0, edge=0, opacity=.7)


def toy_train(a, x, y, s):
    """An engine and two wagons of wood. s: a third of its length"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * 1.6, s * .05), '#6a5a4a', s * .03, .3, .1)
    for u in (-.56, .34):
        a.line([q(u - .05, -.24), q(u + .1, -.24)], s * .05, '#6a5040', 1, False, False)
    for u, c, load in ((-1.52, '#5fb39a', 0), (-.6, '#f7c548', 1)):
        if load:
            _tall(a, _round(q, u + .1, -.94, u + .4, -.6, .03), '#5f97d4')
            _tall(a, [q(u + .46, -.6), q(u + .62, -.98), q(u + .78, -.6)], '#ee6b5f')
        else:
            for i, t in enumerate(('#ee6b5f', '#b583cf', '#f2975a')):
                _tall(a, ring(*q(u + .18 + i * .24, -.72 - (i % 2) * .05), s * .15), t)
        _tall(a, _round(q, u, -.64, u + .86, -.22, .05), c, depth=s * .08)
    _tall(a, _round(q, .36, -1.1, .84, -.22, .05), '#ee6b5f', depth=s * .08)
    a.wash(_round(q, .46, -.98, .74, -.7, .04), '#dff0f5', '#9cc0cf', '#ffffff', volume=.3, edge=.5)
    _tall(a, _round(q, .28, -1.22, .92, -1.08, .05), '#5f97d4')
    _tall(a, _round(q, .8, -.74, 1.5, -.22, .12), '#5f97d4', depth=s * .12)
    _tall(a, quad(q(1.1, -1.06), q(1.36, -1.06), q(1.3, -.72), q(1.16, -.72)), '#f7c548')
    a.wash(ring(*q(1.5, -.48), s * .07), '#fff3c4', volume=.5)
    for u, v, r in ((1.28, -1.28, .12), (1.1, -1.48, .16), (.84, -1.64, .2)):
        a.wash(ring(*q(u, v), s * r), '#f1ece6', '#cfc8c2', '#ffffff', volume=.7, edge=.25, opacity=.9)
    for u, r in ((-1.32, .15), (-.86, .15), (-.4, .15), (.06, .15), (.6, .21), (1.06, .15), (1.38, .15)):
        _tall(a, ring(*q(u, -r), s * r), '#c98d52', depth=s * .06)
        a.wash(ring(*q(u, -r), s * r * .36), '#f6e2c0', volume=.5)


def chick(a, x, y, s, color='#fbd250', egg=True):
    """Out of its egg. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * .7, s * .06), '#6a5a4a', s * .03, .3, .1)
    for k in (-1, 1):
        a.wash(spline([q(k * .5, -.98), q(k * .84, -1.16), q(k * .8, -.86), q(k * .56, -.72)]), dark(color, .06), volume=.7, edge=.3)
    body = spline([q(0, -1.76), q(-.42, -1.64), q(-.6, -1.24), q(-.6, -.6), q(0, -.3), q(.6, -.6), q(.6, -1.24), q(.42, -1.64)])
    a.wash(body, color, '#e59a2c', '#fff3b4', volume=.8, edge=.3, cloudy=.3, depth=s * .2)
    a.fur(body, '#e9a93a', s * .07, s * .01, 260, 80, 40, .4)
    for d in (-112, -90, -68):
        a.line([q(0, -1.72), polar(*q(0, -1.72), d, s * .2)], s * .05, color, 1, 'end')
    _eyes(a, q, 0, -1.28, .2, .06, s, False)
    a.wash(spline([q(-.11, -1.18), q(0, -1.25), q(.11, -1.18), q(0, -1.04)]), '#f08a3c', volume=.7, edge=.4)
    for k in (-1, 1):
        a.glow(*q(k * .35, -1.1), s * .15, '#f3866c', .6)
    if egg:
        zig = [q(-.72 + i * .18, -.74 + (.1 if i % 2 else -.1)) for i in range(9)]
        shell = zig + [q(.72 * math.cos(math.radians(d)), -.7 + .72 * math.sin(math.radians(d))) for d in range(4, 180, 8)]
        a.wash(shell, '#f7efe2', '#cdbba4', '#ffffff', volume=.8, edge=.4, depth=s * .2)
        for u, v, c in ((-.38, -.34, '#8fc4dc'), (.06, -.2, '#f2b6bd'), (.4, -.42, '#b7d3a0'), (-.08, -.5, '#f5cf74')):
            a.wash(ring(*q(u, v), s * .075), c, volume=.3, opacity=.9)


def handprints(a, x, y, s, colors=('#ee6b5f', '#5f97d4', '#f7c548', '#5fb39a')):
    for i, (u, v, t) in enumerate(((-.62, -.3, -18), (.16, -.52, 6), (.74, .12, 24), (-.1, .46, -6))[:len(colors)]):
        q, c = _q(x + u * s, y + v * s, s * .46, t), colors[i]
        palm = spline([q(-.36, -.1), q(-.3, .34), q(0, .5), q(.3, .34), q(.36, -.1), q(0, -.24)])
        for d, l, w, r in ((-122, .86, .2, .3), (-101, 1.02, .21, .22), (-82, 1.04, .21, .22), (-62, .9, .2, .3), (-14, .74, .22, .2)):
            p0, p1 = polar(0, .04, d, r), polar(0, .04, d, l)
            a.line([q(*p0), q(*p1)], s * .46 * w, c, .9, False, False)
        a.wash(palm, c, dark(c, .2), light(c, .4), volume=.1, edge=.3, cloudy=.7, grain=.4, opacity=.95)
        a.splash(*q(0, -.1), s * .6, c, 5, s * .016, .5)


def crayons(a, x, y, s, colors=('#ee6b5f', '#f2975a', '#f7c548', '#7fb868', '#5f97d4', '#8f74c4'), card='#f3c64e'):
    """A paper box. y: its foot"""
    q = _q(x, y, s)
    for i, c in enumerate(colors):
        u = -.6 + i * .24
        h = -1.62 - (.14, 0, .2, .06, .18, .02)[i]
        _tall(a, quad(q(u - .1, h + .24), q(u + .1, h + .24), q(u + .1, -.7), q(u - .1, -.7)), c)
        _tall(a, [q(u - .1, h + .24), q(u - .045, h), q(u + .045, h), q(u + .1, h + .24)], light(c, .1))
        a.line([q(u - .1, h + .36), q(u + .1, h + .36)], s * .03, dark(c, .4), .8, False, False)
    _tall(a, spline([q(-.8, -1.0), q(-.3, -1.0), q(0, -.8), q(.3, -1.0), q(.8, -1.0), q(.78, 0), q(-.78, 0)], tension=.06), card, depth=s * .14, volume=.7)
    a.wash(_round(q, -.56, -.62, .56, -.16, .22), '#fff8e6', volume=.2, edge=.4)
    for i, c in enumerate(colors[::2]):
        a.wash(ring(*q(-.28 + i * .28, -.39), s * .09), c, volume=.5)


def soap(a, x, y, s, color='#8fc9d8'):
    """A bottle with a pump, and foam. y: the foot"""
    q = _q(x, y, s)
    _tall(a, _round(q, -.5, -1.26, .5, 0, .16), color, depth=s * .16)
    a.wash(_round(q, -.34, -.96, .34, -.3, .1), '#fffdf6', volume=.2, edge=.35)
    a.wash(spline([q(0, -.82), q(.16, -.56), q(.13, -.43), q(0, -.38), q(-.13, -.43), q(-.16, -.56)]), '#5fa8cf', volume=.8, edge=.4)
    _tall(a, _round(q, -.2, -1.44, .2, -1.24, .04), '#f4f1ea')
    _tall(a, _round(q, -.06, -1.7, .06, -1.42, .02), '#dcd8d0')
    _tall(a, spline([q(-.44, -1.84), q(.2, -1.86), q(.24, -1.7), q(-.2, -1.68), q(-.36, -1.6)], tension=.3), '#f4f1ea')
    for u, v, r in ((-.68, -.12, .16), (-.9, -.08, .11), (.66, -.14, .19), (.94, -.09, .12), (.78, -.42, .1), (-.82, -.38, .08), (-.62, -1.3, .1), (.74, -1.06, .07), (.58, -1.52, .11)):
        a.wash(ring(*q(u, v), s * r), '#e6f4f8', '#9cc6d8', '#ffffff', volume=.5, edge=.6, opacity=.8)
        a.wash(ring(*q(u - r * .35, v - r * .35), s * r * .24), '#ffffff', volume=0, edge=0)


def cot(a, x, y, s, wood='#e3c398', blanket='#a9c7de'):
    """A bed with bars, a pillow and a blanket. y: the foot"""
    q = _q(x, y, s)
    for u in (-1.06, 1.06):
        _tall(a, _round(q, u - .07, -1.4 if u < 0 else -1.14, u + .07, 0, .06), wood)
    a.wash(_round(q, -1.0, -.78, 1.0, -.5, .06), '#fbf7ee', volume=.5)
    _tall(a, spline([q(-.94, -.78), q(-.9, -1.02), q(-.66, -1.08), q(-.42, -1.0), q(-.4, -.78)]), '#fffdf6', depth=s * .08)
    a.wash(ring(*q(-.62, -1.04), s * .17), '#b98a5f', volume=.7)
    for k in (-1, 1):
        a.wash(ring(*q(-.62 + k * .13, -1.19), s * .065), '#b98a5f', volume=.7)
    a.line([q(-.7, -1.05), q(-.66, -1.03)], s * .025, '#3b2f35')
    a.line([q(-.58, -1.03), q(-.54, -1.05)], s * .025, '#3b2f35')
    a.wash(ring(*q(-.62, -.97), s * .07, s * .05), '#ecd3b0', volume=.3)
    _tall(a, spline([q(-.42, -.56), q(-.44, -.9), q(0, -1.02), q(.6, -.96), q(1.0, -.84), q(1.0, -.5), q(.2, -.5)]), blanket, depth=s * .12)
    for i in range(7):
        a.wash([polar(*q(-.22 + i * .19, -.74 + (i % 2) * .12), -90 + k * 36, s * (.055 if k % 2 == 0 else .025)) for k in range(10)], '#fff6d8', volume=.1)
    for v in (-.62, -.16):
        _tall(a, _round(q, -1.06, v - .05, 1.06, v + .05, .03), wood)
    for i in range(9):
        u = -.88 + i * .22
        _tall(a, _round(q, u - .028, -.6, u + .028, -.16, .02), light(wood, .12))


def magnifier(a, x, y, s, rim='#3f6f9a', wood='#b9733c', turn=42):
    q = _q(x - s * .24, y - s * .24, s, turn - 90)
    _tall(a, _round(q, -.1, .74, .1, 1.5, .09), wood, depth=s * .08)
    metal(a, quad(q(-.07, .58), q(.07, .58), q(.07, .8), q(-.07, .8)), SILVER)
    a.wash(ring(*q(0, 0), s * .6), '#dff1f7', '#9fc4d4', '#ffffff', volume=-.5, edge=.5, opacity=.66)
    hoop(a, ring(*q(0, 0), s * .6), s * .11, rim, 1)
    hoop(a, ring(*q(-.01, -.01), s * .62), s * .025, light(rim, .5), .8)
    a.line([(x - s * .24 + s * .42 * math.cos(math.radians(d)), y - s * .24 + s * .42 * math.sin(math.radians(d))) for d in range(190, 261, 14)], s * .07, '#ffffff', .9)


def light_bulb(a, x, y, s, color='#ffd452'):
    q = _q(x, y, s)
    a.glow(*q(0, -.24), s * 1.25, '#ffe590', .55)
    glass = spline([q(0, -.94), q(-.5, -.78), q(-.68, -.3), q(-.5, .12), q(-.26, .38), q(-.22, .58), q(.22, .58), q(.26, .38), q(.5, .12), q(.68, -.3), q(.5, -.78)])
    a.wash(glass, color, '#e39a24', '#fffbd6', volume=.8, edge=.4, depth=s * .24)
    a.line([q(-.1, .54), q(-.16, .0), q(-.28, -.22), q(-.14, -.3), q(0, -.12), q(.14, -.3), q(.28, -.22), q(.16, .0), q(.1, .54)], s * .035, '#a8641c', .9, False)
    a.line([q(-.48, -.44), q(-.38, -.66), q(-.2, -.78)], s * .08, '#ffffff', .85)
    for i in range(3):
        metal(a, _round(q, -.24 + i * .02, .58 + i * .11, .24 - i * .02, .7 + i * .11, .05), SILVER)
    a.wash(spline([q(-.13, .91), q(.13, .91), q(.07, 1.0), q(-.07, 1.0)]), '#4b4b50')
    for d in range(-180, 1, 30):
        a.line([polar(*q(0, -.24), d, s * .86), polar(*q(0, -.24), d, s * 1.06)], s * .05, '#f2b53c', .9)


def telescope(a, x, y, s, color='#3c5a8a', wood='#a9744a'):
    """On three legs. y: the foot"""
    q = _q(x, y, s)
    for u in (-.56, .56, .06):
        a.line([q(0, -1.02), q(u, 0)], s * .07, wood if u != .06 else dark(wood, .2), 1, False, False)
    metal(a, ring(*q(0, -1.04), s * .12), GOLD)
    t = _q(*q(.02, -1.22), s, -30)
    _tall(a, quad(t(-.36, -.15), t(.5, -.2), t(.5, .2), t(-.36, .15)), color, depth=s * .12)
    _tall(a, quad(t(.46, -.25), t(1.02, -.27), t(1.02, .27), t(.46, .25)), light(color, .1), depth=s * .14)
    metal(a, quad(t(.42, -.26), t(.52, -.26), t(.52, .26), t(.42, .26)), GOLD)
    metal(a, quad(t(.98, -.29), t(1.07, -.29), t(1.07, .29), t(.98, .29)), GOLD)
    _tall(a, quad(t(-.74, -.1), t(-.34, -.11), t(-.34, .11), t(-.74, .1)), dark(color, .1))
    metal(a, quad(t(-.84, -.12), t(-.72, -.12), t(-.72, .12), t(-.84, .12)), GOLD)
    for u, v, r in ((.5, -2.2, .09), (1.2, -2.06, .06), (.06, -2.0, .06), (1.24, -1.36, .05)):
        star(a, *q(u, v), s * r, '#f2c14e')


def notebook(a, x, y, s, cover='#4f8a78', turn=-8):
    """With a spiral, an empty label and a pencil"""
    q = _q(x, y, s, turn)
    a.wash(_round(q, -.66, -.9, .8, .96, .05), '#d9cdbb', volume=.2)
    a.wash(_round(q, -.68, -.93, .77, .92, .05), '#fffdf4', volume=.2)
    _tall(a, _round(q, -.72, -.96, .74, .9, .06), cover, volume=.5, depth=s * .1)
    a.wash(_round(q, -.3, -.66, .54, -.18, .05), '#fff8e8', volume=.15, edge=.4)
    for v in (-.5, -.34):
        a.line([q(-.2, v), q(.44, v)], s * .014, '#b9ab95', .9, False, False)
    _tall(a, quad(q(.54, -.96), q(.64, -.96), q(.64, .9), q(.54, .9)), '#f2b64a', volume=.4)
    for i in range(12):
        v = -.84 + i * .147
        a.wash(ring(*q(-.58, v), s * .03), dark(cover, .5), volume=0)
        a.line([q(-.58, v), q(-.72, v - .045), q(-.8, v), q(-.7, v + .03)], s * .034, '#aab2ba', 1, False)
    pencil(a, *q(.2, .42), s * 1.3, s * .13, '#f5b832', turn=-34)


def laptop(a, x, y, s, color='#cfd6de', screen='#3b5b8c'):
    """The screen is empty. y: the foot"""
    q = _q(x, y, s)
    a.cloudlet(ring(x, y, s * 1.24, s * .05), '#5a5a5a', s * .03, .35, .1)
    _tall(a, _round(q, -.9, -1.34, .9, -.14, .07), dark(color, .5), volume=.4)
    a.wash(quad(q(-.8, -1.24), q(.8, -1.24), q(.8, -.24), q(-.8, -.24)), screen, dark(screen, .2), light(screen, .35), volume=.3, edge=.3, cloudy=.5)
    a.wash([q(-.8, -1.24), q(-.1, -1.24), q(-.6, -.24), q(-.8, -.24)], '#ffffff', volume=0, edge=0, opacity=.12)
    _tall(a, [q(-.92, -.16), q(.92, -.16), q(1.22, -.04), q(1.18, 0), q(-1.18, 0), q(-1.22, -.04)], color, volume=.6)
    a.wash(quad(q(-.2, -.07), q(.2, -.07), q(.24, -.035), q(-.24, -.035)), dark(color, .2), volume=0)


def school_house(a, x, y, s, wall='#f3dcb4', roof='#c05a48', door='#3f6f9a'):
    """With a clock and a flag without a country. y: the ground"""
    q = _q(x, y, s)
    for u, r in ((-1.34, .32), (1.36, .36), (-1.1, .22), (1.12, .24)):
        a.line([q(u, 0), q(u, -.5)], s * .06, '#8a6548', 1, 'end', False)
        a.wash(ring(*q(u, -.58), s * r, s * r * 1.1), '#8fb573', '#5a8050', '#d3e2ae', volume=.8, edge=.3, cloudy=.6)
    _tall(a, quad(q(-1.06, -.94), q(1.06, -.94), q(1.06, 0), q(-1.06, 0)), wall, volume=.5, depth=s * .1)
    _tall(a, quad(q(-1.0, -1.26), q(1.0, -1.26), q(1.18, -.9), q(-1.18, -.9)), roof, volume=.6)
    a.line([q(0, -1.96), q(0, -2.36)], s * .03, '#7a6a5a', 1, False, False)
    a.wash(spline([q(.01, -2.36), q(.2, -2.32), q(.4, -2.37), q(.4, -2.14), q(.2, -2.1), q(.01, -2.15)], tension=.3), '#f2b64a', volume=.6, edge=.4)
    _tall(a, quad(q(-.36, -1.5), q(.36, -1.5), q(.36, 0), q(-.36, 0)), light(wall, .25), volume=.5)
    _tall(a, [q(-.46, -1.46), q(0, -1.98), q(.46, -1.46)], roof)
    a.wash(ring(*q(0, -1.3), s * .17), '#fffdf4', '#cfc3ae', volume=.3, edge=.6)
    hoop(a, ring(*q(0, -1.3), s * .17), s * .03, '#7a5a3c')
    a.line([q(0, -1.42), q(0, -1.3), q(.08, -1.26)], s * .025, '#3b2f35', 1, False, False)
    _tall(a, [q(-.2, 0), q(-.2, -.44)] + [q(.2 * math.cos(math.radians(d)), -.44 + .2 * math.sin(math.radians(d))) for d in range(180, 361, 15)] + [q(.2, 0)], door, volume=.5)
    a.line([q(0, -.62), q(0, 0)], s * .02, dark(door, .4), .9, False, False)
    for u in (-.86, -.6, .6, .86):
        a.wash(quad(q(u - .09, -.72), q(u + .09, -.72), q(u + .09, -.32), q(u - .09, -.32)), '#cfe4ee', '#8fb0c4', '#ffffff', volume=.4, edge=.6)
        a.line([q(u, -.72), q(u, -.32)], s * .018, '#fffdf4', 1, False, False)
        a.line([q(u - .09, -.52), q(u + .09, -.52)], s * .018, '#fffdf4', 1, False, False)
    _tall(a, quad(q(-.42, -.06), q(.42, -.06), q(.5, .03), q(-.5, .03)), '#d8d0c2', volume=.4)


def lunch_plate(a, x, y, s):
    """Peas, carrots, rice and a fish, as a face would like it. From above"""
    q = _q(x, y, s)
    a.cloudlet(ring(x + s * .04, y + s * .06, s * .86), '#8a7f78', s * .04, .3, .1)
    a.wash(ring(x, y, s * .84), '#f6c65a', '#cf9a30', '#fff0bf', volume=.7, edge=.35, depth=s * .1)
    a.wash(ring(x, y, s * .68), '#fffaf0', '#d8cdbb', '#ffffff', volume=-.5, edge=.3, depth=s * .06)
    for _ in range(46):
        u, v = a.r.gauss(-.28, .11), a.r.gauss(.22, .1)
        a.wash(ring(*q(u, v), s * .055), '#8bbf5a', '#5a8a3a', '#dcefb0', volume=.8, edge=.4)
    for i in range(9):
        u, v = .2 + (i % 3) * .15 + a.r.uniform(-.02, .02), .1 + (i // 3) * .15
        a.wash(ring(*q(u, v), s * .085), '#f08c3a', '#c8641e', '#ffc98a', volume=.6, edge=.4)
        a.wash(ring(*q(u, v), s * .03), '#ffb870', volume=.1)
    a.wash(spline([q(-.44, -.26), q(-.2, -.46), q(.14, -.44), q(.34, -.28), q(.52, -.42), q(.5, -.1), q(.34, -.22), q(.1, -.08), q(-.22, -.1)]), '#9fc0d4', '#6a90a8', '#f0f8fb', volume=.8, edge=.45, depth=s * .08)
    a.wash(ring(*q(-.28, -.3), s * .03), '#33404a')
    for u in (-.1, .02, .14):
        a.line([q(u, -.37), q(u + .05, -.27), q(u, -.17)], s * .018, '#6a90a8', .9)


def alarm_clock(a, x, y, s, color='#e0655a'):
    """Without numbers, at ten past ten. y: the foot"""
    q = _q(x, y, s)
    for k in (-1, 1):
        a.line([q(k * .4, -.3), q(k * .58, 0)], s * .12, dark(color, .2), 1, False, False)
        metal(a, spline([q(k * .16, -1.66), q(k * .36, -1.94), q(k * .68, -1.8), q(k * .74, -1.48)]), GOLD)
    a.line([q(0, -1.6), q(0, -1.84)], s * .07, '#8a8f98', 1, False, False)
    _tall(a, _round(q, -.1, -1.94, .1, -1.82, .04), '#8a8f98')
    _tall(a, ring(*q(0, -.88), s * .78), color, depth=s * .16)
    a.wash(ring(*q(0, -.88), s * .6), '#fffdf4', '#d9cdb8', '#ffffff', volume=-.4, edge=.5, depth=s * .06)
    for i in range(12):
        a.line([polar(*q(0, -.88), i * 30, s * (.44 if i % 3 == 0 else .48)), polar(*q(0, -.88), i * 30, s * .53)], s * (.045 if i % 3 == 0 else .025), '#4b4043', 1, False, False)
    a.line([q(0, -.88), polar(*q(0, -.88), -145, s * .3)], s * .065, '#3b3338', 1, False, False)
    a.line([q(0, -.88), polar(*q(0, -.88), -30, s * .42)], s * .045, '#3b3338', 1, False, False)
    a.wash(ring(*q(0, -.88), s * .055), color)


def calculator(a, x, y, s, color='#4a5568', turn=10):
    """The keys are empty"""
    q = _q(x, y, s, turn)
    _tall(a, _round(q, -.66, -.98, .66, .98, .1), color, depth=s * .12)
    a.wash(_round(q, -.52, -.84, .52, -.46, .05), '#c9dcc0', '#93ab8c', '#eef6e6', volume=-.3, edge=.5)
    for j in range(4):
        for i in range(4):
            u, v = -.4 + i * .267, -.22 + j * .29
            _tall(a, _round(q, u - .1, v - .1, u + .1, v + .1, .04), '#f2975a' if i == 3 else ('#e9edf2' if j < 3 or i else '#ee6b5f'))


def paint_box(a, x, y, s, colors=('#ee6b5f', '#f2975a', '#f7c548', '#7fb868', '#5f97d4', '#8f74c4')):
    """Twelve colors and a brush, from above"""
    q = _q(x, y, s, -6)
    _tall(a, _round(q, -1.0, -.56, 1.0, .56, .1), '#f6f3ec', depth=s * .08)
    for j in range(2):
        for i, c in enumerate(colors):
            c = light(c, .28) if j else c
            a.wash(ring(*q(-.78 + i * .312, -.24 + j * .44), s * .125), c, dark(c, .4), light(c, .5), volume=-.7, edge=.5)
    b = _q(x + s * .1, y + s * .62, s, -14)
    _tall(a, [b(-1.0, -.02), b(.3, -.05), b(.3, .05), b(-1.0, .02)], '#d98a4a')
    metal(a, quad(b(.28, -.055), b(.5, -.06), b(.5, .06), b(.28, .055)), SILVER)
    a.wash(spline([b(.48, -.06), b(.68, -.09), b(.96, 0), b(.68, .09), b(.48, .06)]), colors[4], volume=.7, edge=.4)
