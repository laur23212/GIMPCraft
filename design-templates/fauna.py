# The animals and the fairies of the watercolor templates, painted with watercolor.py.
"""exports: bear_head, teddy_sitting, teddy_hanging, teddy_sleeping, teddy_pilot, elephant_sitting, dressed, fairy, butterfly,
           dove
used_by: paint-pictures.py
related: flora.py, props.py
rules:   they are our own characters. s is the size of the whole figure: about half of its height
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | watercolor templates | created
"""

import math

from botanica import dark, light, mix, polar
from watercolor import blob, petal, ring, spline
from flora import blossom, branch, leaf
from props import bow, cloud, quad, star

EYE = '#2f2522'


class Turned:
    """Points around x, y, in parts of s, turned"""
    def __init__(self, x, y, s, turn=0, flip=1):
        self.x, self.y, self.s, self.flip = x, y, s, flip
        self.c, self.q = math.cos(math.radians(turn)), math.sin(math.radians(turn))

    def __call__(self, u, v):
        u *= self.flip
        return self.x + (u * self.c - v * self.q) * self.s, self.y + (u * self.q + v * self.c) * self.s

    def all(self, *points):
        return [self(*p) for p in points]

    def ring(self, u, v, rx, ry=None, turn=0):
        return self.all(*ring(u, v, rx, ry, turn))

    def blob(self, *points, **more):
        return spline(self.all(*points), **more)


def skin(a, p, color, hair=None, length=9, angle=90, count=None, ink=None, w=1.6, **more):
    """A form with short fur"""
    xs, ys = [q[0] for q in p], [q[1] for q in p]
    area = (max(xs) - min(xs)) * (max(ys) - min(ys))
    a.wash(p, color, **{**dict(shade=dark(color, .36), lit=light(color, .6), volume=.85, edge=.45, cloudy=.3, depth=min(max(xs) - min(xs), max(ys) - min(ys)) * .22), **more})
    n = count if count is not None else int(min(2600, area / (length * 2.6))) if length else 0
    if n:
        a.fur(p, hair or dark(color, .3), length, max(.8, length * .1), n, angle, 24, .26)
        a.fur(p, light(color, .6), length, max(.8, length * .1), n // 2, angle, 24, .3)
    if ink is not False:
        a.outline(p, w, ink or dark(color, .55), .5)


def eye(a, x, y, r, color=EYE, closed=False, up=False, w=None):
    if closed:
        k = -1 if up else 1
        a.line([(x + r * 1.5 * math.cos(math.radians(d)), y + k * r * .9 * math.sin(math.radians(d))) for d in (12, 50, 90, 130, 168)], w or r * .5, color, .95, False)
        return
    a.glow(x, y, r * 2, color, .25)
    a.wash(ring(x, y, r, r * 1.08), color, '#120c0a', '#5a4438', volume=.5, edge=.5)
    a.wash(ring(x - r * .3, y - r * .38, r * .32), '#ffffff', volume=0, edge=0)
    a.wash(ring(x + r * .34, y + r * .34, r * .14), '#ffffff', volume=0, edge=0, opacity=.7)


# ---- the bear ----

def bear_head(a, x, y, s, color='#d9ad7c', turn=0, closed=False, look=0.0):
    """s: half of its width. look: to a side"""
    t = Turned(x, y, s, turn)
    inner = mix(light(color, .35), '#e9b9a4', .4)
    for k in (-1, 1):
        skin(a, t.ring(k * .72, -.62, .32), color, length=s * .09)
        a.wash(t.ring(k * .7, -.58, .18), inner, dark(inner, .25), volume=.5)
    skin(a, t.blob((-.98, .06), (-.84, -.5), (-.4, -.82), (0, -.88), (.4, -.82), (.84, -.5), (.98, .06), (.8, .56), (.4, .82), (0, .88), (-.4, .82), (-.8, .56)), color, length=s * .1, angle=lambda px, py: math.degrees(math.atan2(py - y, px - x)))
    u = look * .16
    a.wash(t.blob((-.44 + u, .34), (-.3 + u, .08), (u, .0), (.3 + u, .08), (.44 + u, .34), (.28 + u, .62), (u, .7), (-.28 + u, .62)), light(color, .68), mix(color, light(color, .5), .3), '#fffaf2', volume=.6, edge=.3, soft=1.2)
    for k in (-1, 1):
        a.glow(*t(k * .6 + u, .28), s * .22, '#ee9a80', .45)
        eye(a, *t(k * .4 + u * 1.2, -.08), s * .085, closed=closed, w=s * .045)
        a.line(t.all((k * .5 + u, -.36), (k * .4 + u, -.41), (k * .3 + u, -.38)), s * .035, dark(color, .5), .5)
    a.wash(t.blob((-.17 + u, .14), (u, .1), (.17 + u, .14), (.1 + u, .26), (u, .32), (-.1 + u, .26)), '#4a342c', '#241612', '#9a7a6a', volume=.9, edge=.5)
    a.line(t.all((u, .32), (u, .42)), s * .032, '#4a342c', .8, False)
    for k in (-1, 1):
        a.line(t.all((u, .42), (u + k * .09, .48), (u + k * .18, .43)), s * .034, '#4a342c', .8)


def limb(a, p0, p1, p2, w0, w1, color, length=8, paw=None):
    """An arm or a leg of a toy: p0 is at the body"""
    mid = spline([p0, p1, p2], False, 8)
    n = len(mid)
    left, right = [], []
    for i, (x, y) in enumerate(mid):
        q = mid[min(n - 1, i + 1)], mid[max(0, i - 1)]
        d = math.degrees(math.atan2(q[0][1] - q[1][1], q[0][0] - q[1][0]))
        w = (w0 + (w1 - w0) * i / (n - 1)) / 2
        left.append(polar(x, y, d - 90, w))
        right.append(polar(x, y, d + 90, w))
    end = [polar(*p2, d - 90 + k * 22.5, w1 / 2) for k in range(1, 8)]
    d0 = math.degrees(math.atan2(p1[1] - p0[1], p1[0] - p0[0]))
    begin = [polar(*p0, d0 + 90 + k * 22.5, w0 / 2) for k in range(1, 8)]
    p = left + end + right[::-1] + begin
    skin(a, p, color, length=length)
    if paw:
        a.wash(ring(*p2, w1 * .3, w1 * .33), paw, dark(paw, .2), volume=.5, edge=.4)


def body(a, t, color, length):
    skin(a, t.blob((-.36, -.1), (-.2, -.3), (.2, -.3), (.36, -.1), (.48, .34), (.34, .7), (0, .8), (-.34, .7), (-.48, .34)), color, length=length)
    a.wash(t.blob((-.24, .2), (0, .0), (.24, .2), (.27, .44), (0, .64), (-.27, .44)), light(color, .5), color, '#fffaf0', volume=.4, edge=.15, soft=2.5, opacity=.8)


def teddy_sitting(a, x, y, s, color='#dcb483', ribbon='#c98f6a', closed=False):
    """x, y: the middle of its seat"""
    t = Turned(x, y - s * .72, s)
    paw = light(color, .55)
    for k in (-1, 1):
        limb(a, t(k * .3, .0), t(k * .5, .24), t(k * .5, .42), s * .28, s * .26, color, s * .05)
    body(a, t, color, s * .05)
    for k in (-1, 1):
        skin(a, t.ring(k * .5, .58, .3, .27, k * 16), color, length=s * .05)
        a.wash(t.ring(k * .55, .6, .18, .18), paw, dark(paw, .2), volume=.5, edge=.4)
        limb(a, t(k * .32, -.1), t(k * .46, .1), t(k * .34, .28), s * .25, s * .23, color, s * .05)
    bear_head(a, x, y - s * 1.52, s * .62, color, closed=closed)
    bow(a, x, y - s * .98, s * .24, ribbon, .7)


def teddy_hanging(a, x, y, s, color='#d8a878', ribbon='#7d8b6c'):
    """It holds on with its right hand, on the left in the picture: that is at x, y"""
    t = Turned(x + s * .44, y + s * 1.32, s, 6)
    limb(a, t(.16, .56), t(.3, .9), t(.3, 1.14), s * .34, s * .3, color, s * .05)
    limb(a, t(-.2, .54), t(-.42, .74), t(-.5, .96), s * .34, s * .3, color, s * .05, light(color, .5))
    limb(a, t(.3, -.06), t(.54, .2), t(.6, .44), s * .25, s * .22, color, s * .05)
    body(a, t, color, s * .05)
    limb(a, t(-.26, -.1), ((x + t(-.26, -.1)[0]) / 2 - s * .05, (y + t(-.26, -.1)[1]) / 2), (x, y + s * .04), s * .26, s * .23, color, s * .05)
    bear_head(a, *t(.1, -.66), s * .58, color, 8, look=.3)
    bow(a, *t(.04, -.14), s * .26, ribbon, .9)


def teddy_sleeping(a, x, y, s, color='#cf9f6e'):
    """Lies on its arms, x, y: the middle of what it lies on"""
    skin(a, spline([(x - s * 1.06, y), (x - s * .98, y - s * .5), (x - s * .4, y - s * .86), (x + s * .5, y - s * .84), (x + s * 1.02, y - s * .46), (x + s * 1.06, y)]), dark(color, .06), length=s * .08)
    bear_head(a, x - s * .04, y - s * .72, s * .72, color, -5, closed=True)
    for k in (-1, 1):
        limb(a, (x + k * s * .86, y - s * .22), (x + k * s * .56, y - s * .02), (x + k * s * .2, y - s * .06), s * .36, s * .3, color, s * .07)
        for i in range(3):
            q = (x + k * s * (.08 + i * .075), y - s * .0)
            a.line([q, (q[0], q[1] - s * .09)], s * .022, dark(color, .5), .6)


def plane(a, x, y, s, color='#8fa07e', pilot=None):
    """A small biplane that flies to the right"""
    t = Turned(x, y, s, -5)
    wood, steel = '#a87d54', '#b9bcae'
    low = dict(volume=.6, edge=.6, cloudy=.34)
    # tail
    a.wash(t.blob((-1.16, -.1), (-1.3, -.5), (-1.12, -.58), (-.92, -.2)), dark(color, .06), **low)
    a.wash(t.blob((-1.42, -.1), (-.9, -.16), (-.84, -.05), (-1.38, .03)), light(color, .12), **low)
    # the wing behind
    a.wash(t.blob((-.3, -.44), (.5, -.52), (.56, -.45), (-.26, -.35)), dark(color, .12), **low)
    if pilot:
        pilot(t)
    hull = t.blob((-1.24, -.08), (-.6, -.2), (0, -.27), (.5, -.3), (.74, -.2), (.8, .04), (.72, .24), (.3, .34), (-.3, .26), (-.9, .08))
    a.wash(hull, color, dark(color, .42), light(color, .55), volume=.95, edge=.6, cloudy=.34, depth=s * .12)
    a.outline(hull, 1.6, dark(color, .6), .5)
    for u in (-.7, -.34, .3):
        a.line(t.all((u, -.2), (u + .03, .05), (u, .24)), 1.6, dark(color, .4), .5, inside=hull)
    a.wash(t.blob((.52, -.31), (.76, -.22), (.83, .02), (.76, .24), (.54, .29), (.58, 0)), light(color, .3), dark(color, .3), volume=.8, edge=.6)
    a.wash(t.ring(.79, .0, .1, .2), steel, dark(steel, .45), volume=.8, edge=.7)
    for i in range(7):
        a.line([t(.79, 0), t(.79 + .09 * math.cos(i * .9), .18 * math.sin(i * .9))], 1.5, dark(steel, .5), .7, False)
    # the propeller
    for k in (-1, 1):
        a.wash(t.blob((.88, 0), (.84, k * .24), (.9, k * .54), (.98, k * .5), (.96, k * .2)), wood, dark(wood, .4), light(wood, .4), volume=.8, edge=.6)
    a.wash(t.ring(.9, 0, .07), '#c9a25a', '#7a5a2a', volume=1, edge=.6)
    # wheels
    for u, v in ((.5, .6), (.12, .62)):
        a.line(t.all((u - .12, .26), (u, v)), s * .03, dark(color, .4), 1, False)
        a.wash(t.ring(u, v, .15), '#5f5a50', '#35312b', '#9a9486', volume=.8, edge=.6)
        a.wash(t.ring(u, v, .07), light(color, .4), dark(color, .3), volume=.8, edge=.6)
    # the wing in front, struts and wires
    a.wash(t.blob((-1.16, .2), (-.3, .1), (.36, .07), (.42, .15), (-.3, .25), (-1.1, .33)), color, dark(color, .4), light(color, .5), **low)
    for u in (-.86, -.2):
        a.line(t.all((u, .2), (u + .04, -.36)), s * .026, wood, 1, False)
    a.line(t.all((-.86, .2), (-.16, -.36)), 1.3, '#6a6a5c', .7, False)
    a.line(t.all((-.82, -.34), (-.2, .18)), 1.3, '#6a6a5c', .7, False)
    top = t.blob((-1.18, -.38), (-.3, -.5), (.4, -.55), (.47, -.47), (-.3, -.36), (-1.12, -.25))
    return t, top


def teddy_pilot(a, x, y, s, color='#d3a06c', paint='#8fa07e'):
    def pilot(t):
        limb(a, t(-.1, -.2), t(-.02, -.36), t(-.08, -.5), s * .4, s * .36, color, s * .04)
        for k in (-1, 1):
            a.wash(t.blob((-.08, -.5), (-.08 + k * .2, -.56), (-.08 + k * .24, -.42), (-.08 + k * .08, -.4)), light(paint, .25), dark(paint, .3), volume=.7, edge=.6)
    t, top = plane(a, x, y, s, paint, pilot)
    head = t(-.06, -.86)
    bear_head(a, *head, s * .36, color, -4, look=.5)
    h = Turned(*head, s * .36, -4)
    cap = h.blob((-.9, -.34), (-.7, -.72), (-.3, -.94), (.1, -.98), (.5, -.86), (.84, -.4), (.5, -.52), (0, -.58), (-.5, -.52))
    a.wash(cap, paint, dark(paint, .45), light(paint, .45), volume=.9, edge=.6)
    for k in (-1, 1):
        a.wash(h.ring(k * .25 + .06, -.66, .2, .16), '#dfe7e2', '#8f9f98', volume=.9, edge=.7)
        a.outline(h.ring(k * .25 + .06, -.66, .2, .16), s * .022, '#8a6a48', .95)
    limb(a, t(.12, -.2), t(.2, -.3), t(.26, -.26), s * .17, s * .15, color, s * .04)


# ---- the elephant ----

def elephant_sitting(a, x, y, s, color='#d9d8d6', pink='#f2b3a8', ribbon='#ef9aa6', ears=1.0):
    """x, y: the middle of its seat"""
    deep = '#8f8b8b'
    t = Turned(x, y - s * .6, s)
    more = dict(hair='#9a9696', shade=deep, lit='#ffffff', ink='#6a6464')
    a.line(t.all((.52, .36), (.8, .3), (.86, .06), (.78, -.02)), s * .05, deep, .9, False)
    skin(a, t.blob((-.42, -.2), (0, -.4), (.42, -.2), (.56, .26), (.44, .56), (0, .64), (-.44, .56), (-.56, .26)), color, length=s * .05, count=500, **more)
    for k in (-1, 1):            # the front feet
        skin(a, t.blob((k * .05, .1), (k * .32, .08), (k * .36, .4), (k * .34, .62), (k * .06, .62), (k * .03, .36)), color, length=s * .04, count=160, **more)
        for i in range(3):
            a.wash(t.ring(k * (.11 + i * .09), .585, .043, .034), pink, volume=.4, edge=.5)
    for k in (-1, 1):            # the hind feet, one sees them from below
        skin(a, t.ring(k * .66, .42, .28, .25, k * 20), color, length=s * .04, count=160, **more)
        for i in range(4):
            a.wash(t.ring(*polar(k * .7, .43, -90 + k * (18 + i * 34), .215), .046, .04), pink, volume=.4, edge=.5)
    h = Turned(x, y - s * 1.24, s * .62)
    for k in (-1, 1):
        ear = h.blob((k * .6, -.5), (k * 1.0, -.92), (k * 1.5, -.9), (k * 1.74, -.4), (k * 1.62, .2), (k * 1.2, .56), (k * .74, .4))
        skin(a, ear, color, length=s * .04, count=260, **more)
        a.wash(h.blob((k * .74, -.36), (k * 1.04, -.72), (k * 1.42, -.7), (k * 1.58, -.34), (k * 1.48, .1), (k * 1.16, .38), (k * .82, .26)), pink, dark(pink, .2), light(pink, .6), volume=.7, edge=.3, soft=1.5, cloudy=.4)
    skin(a, h.blob((-.9, -.1), (-.8, -.66), (-.36, -.98), (0, -1.02), (.36, -.98), (.8, -.66), (.9, -.1), (.74, .42), (.34, .66), (0, .7), (-.34, .66), (-.74, .42)), light(color, .12), length=s * .05, count=620, **more)
    trunk = h.blob((-.26, .14), (.16, .1), (.3, .44), (.42, .66), (.66, .64), (.72, .44), (.6, .3), (.72, .2), (.9, .36), (.9, .66), (.66, .92), (.3, .94), (.0, .76), (-.18, .5))
    skin(a, trunk, light(color, .16), length=s * .03, count=160, **more)
    for i in range(5):
        a.line(h.all((-.17 + i * .075, .3 + i * .115), (.0 + i * .075, .31 + i * .1), (.17 + i * .07, .24 + i * .1)), s * .011, '#7a7474', .5)
    for k in (-1, 1):
        a.glow(*h(k * .62, .24), s * .15, '#f08a72', .75)
        eye(a, *h(k * .44 + .0, -.02), s * .05)
        a.line(h.all((k * .58, -.26), (k * .46, -.31), (k * .36, -.27)), s * .014, '#6a6464', .6)
    if ribbon:
        bow(a, *h(-.06, -1.02), s * .24, ribbon, 0)


# ---- animals in clothes, they stand and look to the right ----

def boots(a, t, color, xs=(-.14, .2), y=.98):
    for i, u in enumerate(xs):
        p = t.blob((u - .11, y - .2), (u + .08, y - .2), (u + .1, y - .1), (u + .25, y - .03), (u + .26, y + .04), (u - .12, y + .04))
        a.wash(p, color, dark(color, .45), light(color, .5), volume=.9, edge=.6)
        a.outline(p, 1.8, dark(color, .65), .7)
        a.line(t.all((u - .12, y + .03), (u + .26, y + .03)), t.s * .025, dark(color, .55), .8, False)
        for k in range(3):
            a.line(t.all((u - .0 + k * .03, y - .15 + k * .035), (u + .09 + k * .03, y - .16 + k * .035)), t.s * .01, '#f3e3c3', .8, False)


def mouse_ear(a, h, c):
    skin(a, h.ring(-.52, -.42, .42, .5, -14), c, length=h.s * .07)
    a.wash(h.ring(-.51, -.39, .29, .36, -14), '#efbdb6', '#b9807c', volume=.8)


def head_of(a, kind, h, look):
    """The heads, turned to the right a little. h: points around its middle in parts of half of its width"""
    c, belly = look['fur'], look['belly']
    s = h.s
    line = dark(c, .55)
    out = lambda px, py: math.degrees(math.atan2(py - h.y, px - h.x)) + 20
    fur = dict(length=s * .12, angle=out)
    if kind == 'mouse':
        skin(a, h.ring(.3, -.74, .3, .34, 10), dark(c, .1), length=s * .07)
        a.wash(h.ring(.3, -.72, .19, .23, 10), '#e9b3ad', volume=.6)
        skin(a, h.blob((-.78, .1), (-.66, -.44), (-.2, -.68), (.3, -.5), (.72, -.1), (1.16, .16), (1.22, .3), (1.0, .42), (.5, .56), (-.1, .66), (-.6, .5)), c, **fur)
        if not look.get('hat'):
            mouse_ear(a, h, c)
        a.wash(h.blob((.5, .3), (.9, .24), (1.14, .32), (.9, .44), (.5, .5)), belly, volume=.3, edge=0, soft=2)
        nose, mouth = (1.2, .22, .085), ((1.06, .4), (.9, .46), (.74, .4))
        whisk, at = (.96, .32), (.42, -.04)
    elif kind == 'rabbit':
        for u, turn, k in ((.12, 12, .96), (-.36, -12, 1)):
            skin(a, h.ring(u, -1.16, .2, .62, turn), c if k == 1 else dark(c, .08), length=s * .08)
            a.wash(h.ring(u + .01, -1.12, .1, .46, turn), '#f0bdb8', volume=.6, edge=.2, soft=1.4)
        skin(a, h.blob((-.84, .06), (-.7, -.5), (-.2, -.76), (.34, -.66), (.74, -.3), (.92, .1), (.84, .44), (.4, .7), (-.1, .74), (-.62, .54)), c, **fur)
        a.wash(h.blob((.26, .3), (.56, .08), (.9, .16), (.92, .42), (.6, .6), (.3, .54)), belly, volume=.4, edge=.1, soft=2)
        nose, mouth = (.82, .14, .085), ((.8, .26), (.74, .42), (.58, .4))
        whisk, at = (.66, .32), (.3, -.1)
    elif kind == 'hedgehog':
        for i in range(260):
            d = a.r.uniform(95, 330)
            r = a.r.uniform(.5, 1.0)
            p0 = h(-.1 + .8 * r * math.cos(math.radians(d)), -.04 + .8 * r * math.sin(math.radians(d)))
            a.line([p0, polar(*p0, d + a.r.uniform(-14, 14), s * .36)], s * .034, mix('#7a5a42', a.r.choice(('#e3cba6', '#3f2c22', '#a88560')), a.r.random()), .9, 'end')
        skin(a, h.ring(-.3, -.36, .2, .22), dark(c, .1), length=s * .06)
        skin(a, h.blob((-.44, .2), (-.34, -.28), (.08, -.48), (.5, -.3), (.86, .02), (1.16, .1), (1.18, .26), (.86, .44), (.4, .6), (-.16, .58)), c, **fur)
        nose, mouth = (1.18, .12, .11), ((1.0, .36), (.82, .42), (.66, .34))
        whisk, at = None, (.38, .0)
    elif kind == 'squirrel':
        for u, k in ((.24, .9), (-.38, 1)):
            skin(a, h.blob((u - .2, -.5), (u - .1, -1.14), (u + .02, -1.3), (u + .24, -.56)), c if k == 1 else dark(c, .1), length=s * .09)
        skin(a, h.blob((-.84, .06), (-.7, -.5), (-.2, -.74), (.34, -.62), (.74, -.24), (1.0, .12), (.9, .42), (.4, .66), (-.1, .72), (-.62, .54)), c, **fur)
        a.wash(h.blob((.16, .36), (.5, .14), (.96, .18), (.9, .42), (.5, .62), (.2, .6)), belly, volume=.4, edge=.1, soft=2)
        nose, mouth = (.96, .12, .09), ((.86, .3), (.74, .42), (.58, .36))
        whisk, at = (.7, .32), (.34, -.1)
    elif kind == 'fox':
        for u, k in ((.34, .9), (-.44, 1)):
            skin(a, h.blob((u - .28, -.44), (u - .14, -1.16), (u - .02, -1.24), (u + .3, -.52)), c if k == 1 else dark(c, .12), length=s * .09)
            a.wash(h.blob((u - .14, -.54), (u - .08, -.98), (u + .14, -.58)), '#4a3330', volume=.3, edge=.2, soft=1.5)
        skin(a, h.blob((-.92, .1), (-.76, -.46), (-.24, -.74), (.34, -.62), (.74, -.22), (1.24, .2), (1.2, .34), (.8, .48), (.3, .7), (-.3, .74), (-.8, .5)), c, **fur)
        a.wash(h.blob((-.7, .34), (-.2, .3), (.3, .14), (.74, .12), (1.14, .28), (.8, .46), (.3, .68), (-.3, .7)), belly, dark(belly, .16), volume=.5, edge=.15, soft=2.5)
        nose, mouth = (1.22, .2, .1), ((1.06, .4), (.86, .46), (.66, .36))
        whisk, at = (.86, .32), (.38, -.1)
    else:                      # the cub of a bear
        for u, k in ((.42, .9), (-.56, 1)):
            skin(a, h.ring(u, -.64, .27), c if k == 1 else dark(c, .1), length=s * .08)
            a.wash(h.ring(u, -.6, .15), mix(light(c, .3), '#e9b9a4', .5), volume=.5, edge=.3)
        skin(a, h.blob((-.9, .06), (-.76, -.5), (-.24, -.8), (.34, -.74), (.8, -.34), (.96, .1), (.86, .5), (.4, .74), (-.1, .78), (-.66, .58)), c, **fur)
        a.wash(h.blob((.14, .3), (.36, .06), (.74, .0), (1.04, .18), (1.0, .46), (.62, .62), (.26, .56)), belly, dark(belly, .2), volume=.7, edge=.3, soft=1.5)
        nose, mouth = (.78, .1, .13), ((.9, .36), (.74, .46), (.56, .38))
        whisk, at = None, (.28, -.14)
    a.glow(*h(at[0] - .14, at[1] + .36), s * .24, '#ee8f80', .5)
    eye(a, *h(*at), s * .1)
    a.line(h.all((at[0] - .14, at[1] - .24), (at[0], at[1] - .3), (at[0] + .14, at[1] - .25)), s * .035, line, .5)
    if kind != 'mouse' and kind != 'hedgehog':           # the other eye, at the edge
        q = {'rabbit': (.72, -.12), 'squirrel': (.78, -.08), 'fox': (.78, -.06), 'bear': (.74, -.16)}[kind]
        a.wash(h.ring(*q, .05, .085), EYE, volume=.3)
    a.wash(h.ring(nose[0], nose[1], nose[2], nose[2] * .8), look.get('nose', '#4a342c'), '#241612', '#b99a8c', volume=.9, edge=.5)
    a.line(h.all(*mouth), s * .04, line, .8)
    if whisk:
        for i, d in enumerate((-24, -6, 12)):
            a.line([h(*whisk), polar(*h(whisk[0] + .3, whisk[1] + (i - 1) * .1), d, s * .42)], s * .014, '#5a4a44', .5, 'end')


def sleeve(a, p0, p1, p2, w0, w1, color, cuff, hand, ink=None, s=100):
    """An arm in a sleeve, with a paw at its end"""
    d = math.degrees(math.atan2(p2[1] - p1[1], p2[0] - p1[0]))
    q = polar(*p2, d, s * .1)
    skin(a, ring(*q, s * .085, s * .07, d), hand, length=s * .03)
    for k in (-26, 0, 26):
        a.line([polar(*q, d + k, s * .05), polar(*q, d + k, s * .1)], s * .01, dark(hand, .5), .6)
    mid = [tuple((1 - v / 20) ** 2 * p0[j] + 2 * (v / 20) * (1 - v / 20) * (1.5 * p1[j] - .25 * (p0[j] + p2[j])) + (v / 20) ** 2 * p2[j] for j in (0, 1)) for v in range(21)]
    n = len(mid)
    left, right = [], []
    for i, (x, y) in enumerate(mid):
        b, c = mid[min(n - 1, i + 1)], mid[max(0, i - 1)]
        e = math.degrees(math.atan2(b[1] - c[1], b[0] - c[0]))
        w = (w0 + (w1 - w0) * i / (n - 1)) / 2
        left.append(polar(x, y, e - 90, w))
        right.append(polar(x, y, e + 90, w))
    e0 = math.degrees(math.atan2(p1[1] - p0[1], p1[0] - p0[0]))
    p = left + right[::-1] + [polar(*p0, e0 + 90 + k * 22.5, w0 / 2) for k in range(1, 8)]
    a.wash(p, color, dark(color, .42), light(color, .5), volume=.9, edge=.55, cloudy=.34)
    a.outline(p, 1.8, dark(color, .6), .6)
    e1 = d
    c = [polar(*polar(*p2, e1, s * u), e1 + 90, v * w1 * .66) for u, v in ((-.04, -1), (.05, -1), (.05, 1), (-.04, 1))]
    a.wash(spline(c, tension=.3), cuff, dark(cuff, .25), '#ffffff', volume=.6, edge=.5)
    a.outline(spline(c, tension=.3), 1.4, dark(cuff, .5), .5)


def coat(a, t, color, trim=None, long=True, buttons='#3a2a26', pockets=True, belly=None):
    """A coat, or a short jacket"""
    foot = .62 if long else .34
    p = t.blob((-.26, -.36), (0, -.42), (.24, -.36), (.34, -.1), (.36, .2), (.42, foot), (.1, foot + .05), (-.2, foot + .05), (-.48, foot), (-.4, .2), (-.36, -.1))
    a.wash(p, color, dark(color, .45), light(color, .5), volume=.95, edge=.6, cloudy=.4, depth=t.s * .1)
    for u, v in ((-.24, .1), (-.1, .24), (.26, .16), (-.34, .3)):
        a.line(t.all((u, v), (u - .03, v + .18), (u - .05, foot)), t.s * .016, dark(color, .4), .45, inside=p)
        a.line(t.all((u + .04, v + .05), (u + .02, v + .2), (u + .0, foot)), t.s * .022, light(color, .45), .3, end=.05, inside=p)
    a.line(t.all((.08, -.38), (.12, 0), (.1, foot)), t.s * .014, dark(color, .55), .8, False, inside=p)
    a.outline(p, 2, dark(color, .62), .65)
    for i in range(4 if long else 3):
        a.wash(t.ring(.03, -.22 + i * .2, .026), buttons, volume=.9, edge=.5)
    if pockets and long:
        for u in (-.24, .24):
            q = quad(*t.all((u - .09, .22), (u + .09, .22), (u + .08, .4), (u - .08, .4)))
            a.wash(q, light(color, .12), dark(color, .4), volume=.4, edge=.6)
            a.outline(q, 1.5, dark(color, .6), .6)
            if trim:
                a.wash(quad(*t.all((u - .1, .19), (u + .1, .19), (u + .1, .25), (u - .1, .25))), trim, dark(trim, .2), volume=.5, edge=.5)
    if trim:
        e = t.blob((-.52, foot - .04), (-.2, foot + .01), (.1, foot + .01), (.45, foot - .04), (.46, foot + .08), (.1, foot + .13), (-.2, foot + .13), (-.53, foot + .08))
        a.wash(e, trim, '#a9b2bd', '#ffffff', volume=.8, edge=.5, cloudy=.5)
        a.fur(e, '#8f98a5', t.s * .05, 1.3, 90, 90, 60, .4)


def scarf(a, t, color, second=None, tail=True):
    if tail:
        q = t.blob((-.16, -.36), (-.02, -.34), (-.04, .1), (-.0, .24), (-.18, .24), (-.2, .0))
        a.wash(q, color, dark(color, .4), light(color, .4), volume=.7, edge=.6)
        if second:
            for v in (-.16, -.02, .12):
                a.line(t.all((-.2, v), (-.0, v + .01)), t.s * .04, second, .85, False, inside=q)
        a.outline(q, 1.6, dark(color, .6), .6)
        for i in range(5):
            a.line(t.all((-.17 + i * .04, .23), (-.17 + i * .04, .31)), t.s * .018, dark(color, .1), .9, False)
    p = t.blob((-.32, -.4), (0, -.34), (.3, -.42), (.32, -.53), (0, -.47), (-.32, -.52))
    a.wash(p, color, dark(color, .4), light(color, .4), volume=.7, edge=.6)
    if second:
        for u in (-.22, -.04, .14):
            a.line(t.all((u, -.52), (u + .04, -.34)), t.s * .045, second, .85, False, inside=p)
    a.outline(p, 1.6, dark(color, .6), .6)


def dressed(a, kind, x, y, s, look, arms=((.5, -.18, .62, -.46), (.34, .08, .5, .12)), wear=None, behind=None, held=None, hat=None):
    """x, y: where it stands. arms: elbow and hand of the far and the near arm.
    wear(t), behind(t), held(t, far hand, near hand), hat(h) paint what it has on"""
    t = Turned(x, y - s * .98, s)
    c = look['fur']
    if kind == 'mouse':
        a.line(t.all((-.3, .5), (-.6, .7), (-.62, .4), (-.84, .3)), s * .036, '#dba09a', .95, 'end')
    elif kind == 'fox':
        q = t.blob((-.2, .44), (-.5, .62), (-.86, .4), (-.98, 0), (-.86, -.24), (-.7, .06), (-.44, .26))
        skin(a, q, c, length=s * .07, angle=-120)
        a.wash(t.blob((-.98, 0), (-.86, -.26), (-.72, .04), (-.84, .12)), look['belly'], volume=.5, edge=.1, soft=3)
    elif kind == 'squirrel':
        q = t.blob((-.14, .5), (-.56, .6), (-.84, .2), (-.8, -.34), (-.52, -.66), (-.26, -.5), (-.4, -.24), (-.5, .04), (-.34, .3))
        skin(a, q, c, length=s * .09, angle=-100)
    elif kind == 'rabbit':
        skin(a, t.ring(-.44, .48, .15), '#fffaf4', length=s * .06)
    if behind:
        behind(t)
    far = t(*arms[0][2:])
    for u in (-.14, .2):        # legs
        skin(a, t.blob((u - .15, .4), (u + .14, .4), (u + .1, .82), (u - .1, .82)), dark(c, .06), length=s * .05)
    if look.get('boots'):
        boots(a, t, look['boots'])
    else:
        for u in (-.14, .2):
            skin(a, t.blob((u - .12, .86), (u + .06, .82), (u + .22, .92), (u + .2, 1.01), (u - .12, 1.01)), c, length=s * .04)
    sleeve(a, t(.2, -.26), t(*arms[0][:2]), far, s * .22, s * .18, dark(look['coat'], .1), look['cuff'], dark(c, .05), s=s)
    skin(a, t.blob((-.26, -.36), (.22, -.36), (.34, .1), (.34, .46), (0, .58), (-.36, .46), (-.34, .1)), c, length=s * .05)
    a.wash(t.blob((-.02, -.2), (.24, -.1), (.3, .2), (.18, .46), (-.04, .3)), look['belly'], volume=.3, edge=.1, soft=3)
    wear(t)
    near = t(*arms[1][2:])
    if held:
        held(t, far, near, False)
    sleeve(a, t(-.22, -.24), t(*arms[1][:2]), near, s * .25, s * .19, look['coat'], look['cuff'], c, s=s)
    h = Turned(*t(.0, -.72), s * look.get('head', .4), look.get('tilt', 0))
    head_of(a, kind, h, look)
    if hat:
        hat(h)
        if kind == 'mouse':
            mouse_ear(a, h, c)
    if held:
        held(t, far, near, True)


def santa_hat(a, h, color='#d8342c', trim='#fbfaf6'):
    p = h.blob((.62, -.36), (.44, -.92), (-.06, -1.22), (-.62, -1.16), (-1.06, -.74), (-1.22, -.2), (-1.04, -.16), (-.84, -.5), (-.56, -.62), (-.1, -.62))
    a.wash(p, color, dark(color, .45), light(color, .5), volume=.95, edge=.6, cloudy=.3)
    for q in (((-.1, -1.1), (-.4, -.84), (-.56, -.64)), ((.1, -1.0), (-.1, -.8), (-.16, -.64))):
        a.line(h.all(*q), h.s * .04, dark(color, .5), .5, inside=p)
    a.outline(p, 2, dark(color, .6), .6)
    a.wash(h.ring(-1.16, -.06, .19), trim, '#a9b2bd', '#ffffff', volume=.9, edge=.5)
    e = h.blob((-.7, -.6), (-.1, -.74), (.5, -.56), (.78, -.3), (.7, -.12), (.4, -.34), (-.1, -.5), (-.62, -.38))
    a.wash(e, trim, '#a9b2bd', '#ffffff', volume=.9, edge=.5, cloudy=.4)
    a.fur(e, '#8f98a5', h.s * .12, 1.3, 70, 90, 60, .4)


# ---- fairies and butterflies ----

def wing(a, x, y, d, l, w, color='#eadcb4', opacity=.8):
    p = spline([polar(*polar(x, y, d, l * u), d + 90, w * v) for u, v in ((0, 0), (.3, -.2), (.66, -.5), (.94, -.44), (1.0, -.1), (.86, .28), (.5, .36), (.2, .14))])
    a.wash(p, color, dark(color, .24), '#fffdf4', volume=.4, edge=.8, cloudy=.4, opacity=opacity)
    a.outline(p, max(1.1, l * .006), '#b59a5f', .7)
    for v, u in ((-.42, .9), (-.24, .97), (-.05, .97), (.14, .88), (.28, .62)):
        a.line([(x, y), polar(*polar(x, y, d, l * u * .5), d + 90, w * v * .5), polar(*polar(x, y, d, l * u), d + 90, w * v)], max(.9, l * .005), '#b59a5f', .6, 'end', inside=p)
    for i in range(7):
        a.wash(ring(*polar(*polar(x, y, d, l * a.r.uniform(.6, .9)), d + 90, w * a.r.uniform(-.38, .2)), l * .009), '#c9a850', volume=.2)


def _feathers(a, arm, angles, lengths, width, n, color, shade, ink, row=1.0):
    """One row of a wing, from the shoulder out. arm: where the feathers begin, angles and lengths: along it"""
    spots = spline(arm, False, 20)

    def along(values, t):
        k = t * (len(values) - 1)
        i = min(len(values) - 2, int(k))
        u = k - i
        u = u * u * (3 - 2 * u)
        return values[i] + (values[i + 1] - values[i]) * u
    for i in reversed(range(n)):
        t = i / (n - 1)
        x, y = spots[int(t * (len(spots) - 1))]
        d, l = along(angles, t), along(lengths, t) * row
        p = petal(x, y, d, l, width * (1.1 - .25 * t), .0, 0, .05)
        a.wash(p, mix(color, shade, .05 + .12 * ((i * 7) % 3) / 2), shade, '#ffffff', volume=.42, edge=.5, cloudy=.2)
        a.outline(p, 1.5, ink, .5)
        a.line([polar(x, y, d, l * .3), polar(x, y, d + 1.5, l * .9)], 1.5, ink, .32, 'end', inside=p)


def _edge(a, arm, width, color, shade, ink):
    """The front of a wing, where all its feathers begin"""
    line = spline(arm, False, 20)
    n = len(line) - 1
    left, right = [], []
    for i, (x, y) in enumerate(line):
        (x0, y0), (x1, y1) = line[max(0, i - 1)], line[min(n, i + 1)]
        d = math.degrees(math.atan2(y1 - y0, x1 - x0))
        w = width * (1 - .75 * (i / n) ** 2) * min(1, .2 + i / n * 5)
        left.append(polar(x, y, d - 90, w))
        right.append(polar(x, y, d + 90, w))
    p = left + right[::-1]
    a.wash(p, color, shade, '#ffffff', volume=.4, edge=.3, cloudy=.2)
    a.line(left, 1.6, ink, .45, True)


def dove(a, x, y, s, color='#fdfcf8', shade='#a9bcd0', ink='#7b90ab', sprig='#8d9f6d'):
    """A white dove that flies to the left, with an olive twig. x, y: the middle of its body, s: about half of its length"""
    def at(u, v):
        return x + u * s, y + v * s

    def all_(*q):
        return [at(*one) for one in q]
    k = s / 300
    far, far_shade = mix(color, shade, .22), dark(shade, .08)
    # the wing behind it
    arm = all_((-.42, -.1), (-.53, -.48), (-.5, -.8), (-.38, -1.02))
    for n, width, reach in ((13, 66, (.56, .74, .84, .84)), (12, 52, (.36, .46, .48, .42)), (12, 42, (.24, .28, .28, .24)), (13, 34, (.14, .15, .15, .13))):
        _feathers(a, arm, (-22, -50, -78, -100), [l * s for l in reach], width * k, n, far, far_shade, ink)
    _edge(a, arm, 15 * k, far, far_shade, ink)
    # tail
    for d in (36, -4, 29, 3, 22, 10, 16):
        p = petal(*at(.62, .2), d, .7 * s, 78 * k, .0)
        a.wash(p, mix(color, shade, .1), shade, '#ffffff', volume=.4, edge=.5)
        a.outline(p, 1.5, ink, .5)
        a.line([polar(*at(.62, .2), d, .2 * s), polar(*at(.62, .2), d, .68 * s)], 1.5, ink, .35, 'end', inside=p)
    # twig, held in the beak
    twig = all_((-1.0, -.1), (-1.12, .02), (-1.2, .2), (-1.22, .4))
    branch(a, twig, sprig, size=72 * k, count=8, width=.3, spread=50, stem='#7f7a4e', thick=4 * k)
    # beak, body with the head
    for p in (all_((-.9, -.17), (-1.04, -.115), (-.9, -.075)), all_((-.9, -.1), (-1.0, -.085), (-.88, -.045))):
        a.wash(p, '#eab08c', '#b87452', volume=.6, edge=.6)
    body = spline(all_((-.95, -.13), (-.9, -.25), (-.77, -.31), (-.62, -.25), (-.46, -.13), (-.1, -.06), (.34, .03), (.72, .14), (.76, .24),
                       (.4, .36), (.0, .42), (-.4, .34), (-.68, .14), (-.82, -.01), (-.93, -.06)))
    a.wash(body, color, shade, '#ffffff', volume=.75, edge=.4, cloudy=.25, depth=60 * k)
    a.outline(body, 1.8, ink, .5)
    # soft feathers of the breast
    for i in range(34):
        u, v = a.r.uniform(-.6, .3), a.r.uniform(.02, .34)
        q = at(u, v)
        a.line([polar(*q, 200, 11 * k), (q[0], q[1] + 5 * k), polar(*q, -10, 11 * k)], 1.6 * k, ink, .22, True, inside=body)
    e = at(-.815, -.165)
    a.wash(ring(*e, 9.5 * k), '#2f2a2c', volume=.2)
    a.wash(ring(e[0] - 3 * k, e[1] - 3.4 * k, 3 * k), '#ffffff', volume=0, edge=0)
    a.glow(*at(-.72, -.05), 26 * k, '#f3c4b4', .35)
    # the wing in front
    arm = all_((-.2, .1), (-.22, -.28), (-.13, -.68), (.1, -1.02))
    for n, width, reach in ((16, 74, (.84, .98, 1.06, 1.0)), (15, 60, (.6, .66, .64, .5)), (14, 48, (.42, .44, .4, .3)), (14, 40, (.27, .28, .25, .2)), (15, 34, (.15, .16, .14, .12))):
        _feathers(a, arm, (9, -12, -36, -62), [l * s for l in reach], width * k, n, color, shade, ink)
    _edge(a, arm, 12 * k, color, shade, ink)


def butterfly(a, x, y, s, color='#e8736f', second='#f6d5cf', turn=-20):
    ink = '#4a2c33'
    for k in (-1, 1):
        for d, l, w, c in ((-44, 1.0, .8, color), (34, .74, .74, second)):
            e = turn + (d if k > 0 else 180 - d)
            p = petal(x, y, e, s * l, s * w, .1)
            a.wash(p, c, mix(dark(c, .3), ink, .3), light(c, .55), volume=.5, edge=.8, toward=(*polar(x, y, e, s * l), mix(c, ink, .7), s * .36))
            a.outline(p, s * .02, ink, .8)
            for v in (-22, -8, 8, 22):
                a.line([(x, y), polar(x, y, e + v * .9, s * l * .9)], s * .012, ink, .6, 'end', inside=p)
            for v in (-24, -10, 6, 20):
                a.wash(ring(*polar(x, y, e + v, s * l * .88), s * .03), '#fff4ea', volume=.1, inside=p)
    up = turn - 90
    a.wash(ring(x, y, s * .05, s * .32, turn), ink, volume=.6)
    for k in (-1, 1):
        a.line([polar(x, y, up, s * .3), polar(x, y, up + k * 12, s * .52), polar(x, y, up + k * 20, s * .62)], s * .014, ink, .9, False)


def fairy(a, x, y, s, dress='#f0a3ad', hair='#b9814f', wings='#eadcb4', turn=0, flip=1, arms=((-.34, -.1, -.56, -.2), (.34, -.16, .6, -.3)), legs=((-.16, .62, -.34, 1.0), (.16, .6, .22, 1.02)),
          cut='long', skin_='#f3c9ab', look=0.0, closed=False, flowers=('#ffffff', '#f6c9cf')):
    """x, y: the middle of her waist. arms, legs: elbow and hand, knee and foot, in parts of s"""
    t = Turned(x, y, s, turn, flip)
    for d, l, w in ((-142, .98, .6), (-38, .98, .6), (158, .7, .46), (22, .7, .46)):
        q = t(0, -.3)
        wing(a, *q, (d if flip > 0 else 180 - d) + turn, s * l, s * w, wings)
    hd = t(look * .05, -.78)
    h = Turned(*hd, s * .25, turn + look * 6, flip)
    deep = dark(hair, .4)
    if cut == 'long':
        p = h.blob((-.86, -.5), (0, -1.1), (.86, -.5), (1.08, .3), (1.3, 1.3), (.9, 2.1), (.5, 1.3), (-.5, 1.3), (-1.0, 2.0), (-1.3, 1.2), (-1.08, .3))
    elif cut == 'wind':
        p = h.blob((.8, -.5), (0, -1.1), (-.9, -.7), (-1.8, -.2), (-2.7, .2), (-3.2, 1.0), (-2.5, .9), (-2.7, 1.6), (-1.9, 1.3), (-1.5, 1.7), (-.8, .9), (.6, .8))
    else:
        p = h.blob((-.9, -.5), (0, -1.12), (.9, -.5), (1.12, .3), (1.06, 1.05), (.5, 1.2), (-.5, 1.2), (-1.06, 1.05), (-1.12, .3))
    a.wash(p, hair, deep, light(hair, .45), volume=.8, edge=.6, cloudy=.4)
    for i in range(22):
        k = -1 + 2 * i / 21
        end = {'long': (k * 1.15, 1.7), 'wind': (-2.6 + abs(k) * .8, .1 + (k + 1) * .7), 'bob': (k * 1.05, 1.05)}[cut]
        a.line([h(k * .4, -.9), h((k * .9 + end[0]) / 2, (end[1] - .6) / 2), h(*end)], s * .008, deep if i % 2 else light(hair, .5), .5, inside=p)
    for (ku, kv, fu, fv) in legs:
        limb(a, t(ku * .5, .36), t(ku, kv), t(fu, fv), s * .1, s * .06, skin_, 0)
        d = math.degrees(math.atan2(fv - kv, fu - ku)) + turn
        q = t(fu, fv)
        e = (d if flip > 0 else 180 - d) - 24 * flip
        a.wash(petal(*polar(*q, e, -s * .03), e, s * .15, s * .07, .3), skin_, dark(skin_, .25), volume=.6, edge=.5)
    (eu, ev, hu, hv) = arms[0]
    limb(a, t(-.12, -.44), t(eu, ev - .1), t(hu, hv), s * .075, s * .05, skin_, 0)
    a.wash(quad(*t.all((-.045, -.62), (.045, -.62), (.06, -.44), (-.06, -.44))), dark(skin_, .08), volume=.3)
    top = t.blob((-.16, -.48), (0, -.43), (.16, -.48), (.15, -.2), (.12, 0), (-.12, 0), (-.15, -.2))
    a.wash(top, dress, dark(dress, .32), light(dress, .5), volume=.8, edge=.6)
    skirt = t.blob((-.12, -.03), (.12, -.03), (.3, .16), (.5, .42), (.34, .47), (.2, .43), (.06, .5), (-.1, .44), (-.24, .5), (-.38, .44), (-.5, .42), (-.3, .16))
    a.wash(skirt, dress, dark(dress, .32), light(dress, .55), volume=.8, edge=.6, cloudy=.34)
    for k in (-.38, -.24, -.1, .06, .2, .34):
        a.line(t.all((k * .24, .0), (k * .7, .22), (k, .46)), s * .012, dark(dress, .34), .5, 'end', inside=skirt)
        a.line(t.all((k * .24 + .02, .0), (k * .7 + .05, .22), (k + .07, .44)), s * .02, light(dress, .6), .5, 'end', inside=skirt)
    a.wash(quad(*t.all((-.125, -.05), (.125, -.05), (.13, .015), (-.13, .015))), dark(dress, .24), volume=.5, edge=.6)
    for k in (-1, 1):
        a.wash(t.blob((k * .1, -.47), (k * .2, -.5), (k * .24, -.4), (k * .17, -.34)), light(dress, .12), dark(dress, .3), volume=.7, edge=.6)
    (eu, ev, hu, hv) = arms[1]
    limb(a, t(.14, -.42), t(eu, ev - .1), t(hu, hv), s * .075, s * .05, skin_, 0)
    f = h.blob((-.74, -.1), (-.5, -.72), (0, -.9), (.5, -.72), (.74, -.1), (.56, .5), (.2, .84), (0, .88), (-.2, .84), (-.56, .5))
    a.wash(f, skin_, dark(skin_, .22), light(skin_, .5), volume=.5, edge=.5, cloudy=.12)
    u = look * .18
    fringe = h.blob((-.84, .1), (-.84, -.5), (-.4, -.98), (0, -1.08), (.4, -.98), (.84, -.5), (.84, .1), (.66, -.2), (.4, -.46), (.06 + u, -.62), (-.34, -.44), (-.66, -.14))
    a.wash(fringe, hair, deep, light(hair, .45), volume=.7, edge=.6, cloudy=.3)
    for i in range(12):
        k = -1 + 2 * i / 11
        a.line([h(u, -1.0), h(k * .6, -.7), h(k * .8, -.1)], s * .007, deep if i % 2 else light(hair, .5), .45, inside=fringe)
    for k in (-1, 1):
        eye(a, *h(k * .28 + u, .12), s * .016, '#4a3228', closed=closed, w=s * .009)
        a.glow(*h(k * .44 + u, .4), s * .06, '#ef8f88', .6)
        a.line(h.all((k * .4 + u, -.1), (k * .28 + u, -.15), (k * .18 + u, -.1)), s * .007, deep, .6)
    a.line(h.all((u - .03, .3), (u + .04, .32)), s * .007, dark(skin_, .4), .7, False)
    a.line(h.all((-.15 + u, .5), (u, .57), (.15 + u, .5)), s * .011, '#b9545a', .85)
    for i in range(7):            # a wreath in her hair
        k = -.78 + i * .26
        q = h(k, -.66 - .3 * math.cos(k * 1.5) + .06)
        leaf(a, *q, -90 + k * 60 + turn, s * .07, '#8ba37a', .45, 0, veins=False)
        if i % 2 == 0:
            blossom(a, *q, s * .045, flowers[(i // 2) % len(flowers)])
