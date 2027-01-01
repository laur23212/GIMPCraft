# Books, cups, toys and houses of the watercolor templates, painted with watercolor.py and with a line of ink around.
"""exports: form, books, pencil_cup, mesh_cup, daisies, apple, smiling_sun, paper_plane, pencil, globe, open_book, glasses,
           mug, steam, heart, hearts_rays, balloon, heart_balloon, cloud, bunting, star, gold_dust, house, fence, flutes ...
used_by: paint-pictures.py
related: flora.py, fauna.py
rules:   x, y is the middle of the foot of a thing that stands, and the middle of everything else
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | watercolor templates | created
"""

import math

from botanica import dark, light, mix, polar
from watercolor import blob, petal, ring, spline

INK = '#3a2c2c'


def form(a, p, color, ink=INK, w=2.4, **more):
    a.wash(p, color, **{**dict(volume=.5, edge=.35, cloudy=.26), **more})
    if ink:
        a.outline(p, w, ink, .85)


def quad(*p):
    """Straight sides, with corners that are a little round"""
    out = []
    n = len(p)
    for i in range(n):
        (x0, y0), (x1, y1), (x2, y2) = p[i - 1], p[i], p[(i + 1) % n]
        for t in (.06, .02):
            out.append((x1 + (x0 - x1) * t, y1 + (y0 - y1) * t))
        for t in (.02, .06):
            out.append((x1 + (x2 - x1) * t, y1 + (y2 - y1) * t))
    full = []
    for i in range(len(out)):
        (x0, y0), (x1, y1) = out[i], out[(i + 1) % len(out)]
        full += [(x0 + (x1 - x0) * k / 6, y0 + (y1 - y0) * k / 6) for k in range(6)]
    return full


def heart_points(x, y, s, turn=0, lean=0.0):
    """lean: how much its foot goes to one side"""
    p = [(0, .95), (-.5, .46), (-.93, -.06), (-.94, -.52), (-.55, -.84), (-.16, -.68), (0, -.4),
         (.16, -.68), (.55, -.84), (.94, -.52), (.93, -.06), (.5, .46)]
    p = [(u + lean * (v + .84) * .3, v) for u, v in p]
    left, right = spline(p[:7], False), spline(p[6:] + p[:1], False)
    c, q = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    return [(x + (u * c - v * q) * s, y + (u * q + v * c) * s) for u, v in left + right]


def heart(a, x, y, s, color, ink=INK, w=2.4, turn=0, fill=True):
    p = heart_points(x, y, s, turn)
    if fill:
        form(a, p, color, ink, w)
    else:
        a.outline(p, w, color, .95)


def rays(a, x, y, r0, r1, color, angles, w=3):
    for d in angles:
        a.line([polar(x, y, d, r0), polar(x, y, d, r1)], w, color, .9, False)


def face(a, x, y, s, ink=INK, cheeks='#f08a8a', closed=True):
    for k in (-1, 1):
        if closed:
            a.line([polar(x + k * s * .42, y, d, s * .15) for d in (200, 235, 270, 305, 340)], s * .065, ink, .95, False)
        else:
            a.wash(ring(x + k * s * .42, y, s * .09, s * .12), ink, volume=.2)
            a.wash(ring(x + k * s * .42 - s * .03, y - s * .045, s * .034), '#ffffff', volume=0, edge=0)
        a.glow(x + k * s * .66, y + s * .24, s * .2, cheeks, .7)
    a.line([(x - s * .17, y + s * .16), (x - s * .09, y + s * .29), (x + s * .09, y + s * .29), (x + s * .17, y + s * .16)], s * .065, ink, .95, False)


def books(a, x, y, w, colors, h=34, turn=0, ink=INK):
    """A pile, the first color lies at the bottom. x, y: the middle of its foot. Returns how high it is"""
    top = y
    for i, c in enumerate(colors):
        k = w * (1 - .035 * i) * a.r.uniform(.97, 1.0)
        dx = a.r.uniform(-.03, .03) * w
        x0, x1, t = x + dx - k / 2, x + dx + k / 2, h * a.r.uniform(.92, 1.08)
        y1, y0 = top, top - t
        slope = w * .06
        last = i == len(colors) - 1
        if last:       # one sees the cover of the one on top
            form(a, quad((x0 + 6, y0), (x0 + k * .2, y0 - slope * 2.1), (x1 + k * .05, y0 - slope * 2.1), (x1 - 2, y0)), c, ink, lit=light(c, .55), volume=.25)
        # the pages, between two covers. The back is round, on the left
        form(a, quad((x0 + 10, y0 + t * .15), (x1 - 6, y0 + t * .15), (x1 - 6, y1 - t * .15), (x0 + 10, y1 - t * .15)), '#fbf1dc', ink, 1.6, volume=.1)
        for j in range(4):
            yy = y0 + t * (.28 + j * .15)
            a.line([(x0 + k * .46, yy), (x1 - 8, yy + a.r.uniform(-1, 1))], 1.1, '#c9b28c', .7, False)
        for yy in (y0, y1 - t * .17):
            form(a, quad((x0 + 4, yy), (x1, yy), (x1, yy + t * .17), (x0 + 4, yy + t * .17)), c, ink, 1.8, volume=.15)
        back = spline([(x0 + 8, y0), (x0 + k * .42, y0 - 1), (x0 + k * .44, (y0 + y1) / 2), (x0 + k * .42, y1 + 1), (x0 + 8, y1), (x0 - 4, (y0 + y1) / 2)])
        form(a, back, c, ink, 2.2, volume=.55, lit=light(c, .55), depth=t * .24)
        for u in (.12, .32):
            a.line([(x0 + k * u, y0 + 1), (x0 + k * (u - .008), (y0 + y1) / 2), (x0 + k * u, y1 - 1)], 3, light(c, .6), .85, False)
        top = y0
    return y - top


def sticks(a, x, y, spread, tall, colors, w=11, ink=INK):
    """Colored pencils in a cup, x, y: where they come out of it"""
    n = len(colors)
    for i in sorted(range(n), key=lambda i: -abs(i - (n - 1) / 2)):
        t = (i - (n - 1) / 2) / max(1, (n - 1) / 2)
        d = -90 + t * 17
        foot = (x + t * spread, y + 30)
        l = tall * a.r.uniform(.84, 1.08)
        def s(u, v):
            return polar(*polar(*foot, d, u), d + 90, v)
        c = colors[i]
        form(a, quad(s(0, -w / 2), s(l, -w / 2), s(l, w / 2), s(0, w / 2)), c, ink, 1.7, volume=.5)
        a.line([s(0, w * .12), s(l, w * .12)], 1.3, light(c, .6), .8, False)
        form(a, [s(l, -w / 2), s(l + w * 1.5, 0), s(l, w / 2)], '#f2d2a2', ink, 1.6, volume=.2)
        form(a, [s(l + w * 1.0, -w * .18), s(l + w * 1.6, 0), s(l + w * 1.0, w * .18)], c, None)


RAINBOW = ('#e0574f', '#f08a3c', '#f5c842', '#7fb04f', '#3f9f8f', '#4a86c8', '#7a62b4', '#d8659a')


def pencil_cup(a, x, y, w, h, color='#f6c15a', colors=RAINBOW, smile=True, ink=INK):
    sticks(a, x, y - h + 6, w * .36, h * .78, colors, w * .1, ink)
    hp = spline([(x + w * .44, y - h * .78), (x + w * .8, y - h * .76), (x + w * .82, y - h * .34), (x + w * .42, y - h * .22)], False)
    a.line(hp, w * .16, ink, .9, False, False)
    a.line(hp, w * .115, color, 1, False, False)
    p = spline([(x - w * .5, y - h), (x, y - h + 5), (x + w * .5, y - h), (x + w * .49, y - h * .5), (x + w * .4, y - h * .06), (x + w * .2, y), (x - w * .2, y), (x - w * .4, y - h * .06), (x - w * .49, y - h * .5)])
    form(a, p, color, ink, 2.6, volume=.7)
    form(a, ring(x, y - h, w * .5, h * .05), light(color, .3), ink, 1.8, volume=.1)
    if smile:
        face(a, x, y - h * .52, w * .42, ink)


def mesh_cup(a, x, y, w, h, color='#3c5a86', colors=RAINBOW, ink=INK):
    sticks(a, x, y - h + 6, w * .36, h * .72, colors, w * .1, ink)
    p = quad((x - w / 2, y - h), (x + w / 2, y - h), (x + w * .44, y), (x - w * .44, y))
    a.wash(p, light(color, .5), volume=.3, opacity=.55)
    for i in range(-7, 14):
        for s in (-1, 1):
            u = x + (i - 3) * w * .14
            a.line([(u, y - h), (u + s * h * .7, y)], 1.5, color, .9, False, inside=p)
    form(a, quad((x - w * .52, y - h - 5), (x + w * .52, y - h - 5), (x + w * .52, y - h + 8), (x - w * .52, y - h + 8)), color, ink, 1.8)
    form(a, quad((x - w * .46, y - 9), (x + w * .46, y - 9), (x + w * .45, y + 2), (x - w * .45, y + 2)), color, ink, 1.8)


def daisy(a, x, y, s, color='#ffffff', heart_='#f4bd3f', ink=INK, n=9, squash=.92):
    for i in range(n):
        d = i * 360 / n + a.r.uniform(-4, 4)
        p = [(u, y + (v - y) * squash) for u, v in petal(x, y, d, s * a.r.uniform(.93, 1.06), s * .5, .12)]
        form(a, p, color, ink, 1.6, shade=mix(dark(color, .2), '#c9b8c8', .5), toward=(x, y, mix(color, heart_, .4), s * .5))
    form(a, blob(a.r, x, y, s * .27, s * .25, .05), heart_, ink, 1.6, volume=.7)
    for i in range(7):
        a.wash(ring(*polar(x, y, i * 51, s * .13), s * .025), dark(heart_, .35), volume=0)


def inked_leaf(a, x, y, d, l, color='#7fae62', width=.4, ink=INK, bend=.06):
    p = petal(x, y, d, l, l * width, .8, 0, bend)
    form(a, p, color, ink, 1.8, volume=.5, lit=light(color, .5))
    a.line([(x, y), polar(*polar(x, y, d, l * .5), d + 90, bend * l * .25), polar(*polar(x, y, d, l * .9), d + 90, bend * l * .8)], 1.3, dark(color, .35), .8, 'end')


def apple(a, x, y, s, color='#dd3a34', ink=INK):
    """x, y is its middle"""
    p = spline([(x, y - s * .74), (x + s * .42, y - s * .9), (x + s * .92, y - s * .56), (x + s * .96, y + s * .1), (x + s * .62, y + s * .78), (x + s * .24, y + s * .92), (x, y + s * .84),
                (x - s * .24, y + s * .92), (x - s * .62, y + s * .78), (x - s * .96, y + s * .1), (x - s * .92, y - s * .56), (x - s * .42, y - s * .9)])
    form(a, p, color, ink, 2.6, volume=.9, shade=dark(color, .4), lit=light(color, .45))
    a.glow(x - s * .42, y - s * .36, s * .34, '#ffffff', .75, s * .26)
    a.glow(x, y - s * .7, s * .3, dark(color, .5), .5, s * .12)
    a.line([(x, y - s * .7), (x + s * .03, y - s * 1.0), (x + s * .14, y - s * 1.26)], s * .11, '#6b4428', 1, False)
    inked_leaf(a, x + s * .08, y - s * .98, -24, s * .72, '#6fae4e', .46, ink)


def smiling_sun(a, x, y, s, color='#fbc540', ink='#7a4a1c'):
    for i in range(14):
        d = i * 360 / 14
        k = s * (1.5 if i % 2 else 1.36)
        form(a, [polar(x, y, d - 7.5, s * 1.1), polar(x, y, d, k), polar(x, y, d + 7.5, s * 1.1)], '#f9a93a', ink, 1.6, volume=.2)
    form(a, ring(x, y, s), color, ink, 2.4, volume=.6, lit=light(color, .6), shade='#f09a35')
    face(a, x, y - s * .04, s * .74, ink, '#f2804a', closed=False)


def paper_plane(a, x, y, s, color='#fbd04f', ink=INK, turn=0, trail=True):
    def q(u, v):
        d, l = math.degrees(math.atan2(v, u)) + turn, math.hypot(u, v) * s
        return polar(x, y, d, l)
    if trail:
        p = spline([q(-.9, .5), q(-1.5, .9), q(-2.1, .7), q(-2.0, .2), q(-1.6, .4), q(-2.0, 1.1), q(-2.9, 1.1), q(-3.6, .7)], False, 8)
        for i in range(0, len(p) - 2, 4):
            a.line(p[i:i + 3], 2.2, ink, .8, False, False)
    form(a, [q(1, -.75), q(-1, -.1), q(-.42, .12)], light(color, .3), ink, 2, volume=.1)
    form(a, [q(1, -.75), q(-.42, .12), q(-.36, .72), q(-.08, .28)], dark(color, .25), ink, 2, volume=.1)
    form(a, [q(1, -.75), q(-.1, .26), q(.42, .56)], color, ink, 2, volume=.1)


def pencil(a, x, y, l, w, color='#fbc540', turn=0, ink=INK):
    def s(u, v):
        return polar(*polar(x, y, turn, u), turn + 90, v)
    form(a, quad(s(-l * .5, -w / 2), s(-l * .41, -w / 2), s(-l * .41, w / 2), s(-l * .5, w / 2)), '#ee8f8f', ink, 2)
    form(a, quad(s(-l * .41, -w / 2), s(-l * .34, -w / 2), s(-l * .34, w / 2), s(-l * .41, w / 2)), '#c9ccd2', ink, 2)
    form(a, quad(s(-l * .34, -w / 2), s(l * .34, -w / 2), s(l * .34, w / 2), s(-l * .34, w / 2)), color, ink, 2, volume=.3)
    for v in (-.17, .17):
        a.line([s(-l * .33, w * v), s(l * .33, w * v)], 1.4, dark(color, .28), .8, False)
    form(a, [s(l * .34, -w / 2), s(l * .5, 0), s(l * .34, w / 2)], '#f6dcae', ink, 2, volume=.1)
    form(a, [s(l * .45, -w * .16), s(l * .5, 0), s(l * .45, w * .16)], '#3d3636', ink, 1)


def globe(a, x, y, s, ink=INK, sea='#58aee0', land='#7cb955', stand='#c98a45'):
    """x, y: the foot. s: the radius of the ball"""
    cx, cy = x, y - s * 1.75
    arc = [polar(cx, cy, d, s * 1.17) for d in range(-66, 128, 8)]
    a.line(arc, s * .15, ink, .95, False, False)
    a.line(arc, s * .1, stand, 1, False, False)
    form(a, quad((x - s * .09, y - s * .62), (x + s * .09, y - s * .62), (x + s * .12, y - s * .14), (x - s * .12, y - s * .14)), stand, ink, 2)
    form(a, spline([(x - s * .62, y), (x - s * .5, y - s * .14), (x, y - s * .2), (x + s * .5, y - s * .14), (x + s * .62, y)]), stand, ink, 2.2)
    ball = ring(cx, cy, s)
    form(a, ball, sea, None, volume=.8, lit=light(sea, .6))
    for pts in ([(-.5, -.78), (-.1, -.82), (.06, -.5), (-.12, -.3), (-.2, -.06), (-.42, -.12), (-.6, -.34), (-.82, -.42)],
                [(-.24, .02), (.06, .06), (.22, .26), (.06, .54), (-.06, .86), (-.2, .6), (-.3, .28)],
                [(.42, -.74), (.76, -.56), (.94, -.2), (.9, .2), (.66, .46), (.5, .2), (.36, .04), (.34, -.3)]):
        form(a, spline([(cx + u * s, cy + v * s) for u, v in pts]), land, dark(land, .5), 1.5, inside=ball, volume=.4)
    a.outline(ball, 2.6, ink, .9)
    a.glow(cx - s * .4, cy - s * .46, s * .4, '#ffffff', .55)


def open_book(a, x, y, w, color='#3f6fae', ink=INK):
    """x, y: the middle of its lower edge"""
    h = w * .34
    form(a, quad((x - w * .53, y - h * .12), (x + w * .53, y - h * .12), (x + w * .44, y - h * .98), (x - w * .44, y - h * .98)), color, ink, 2.4, volume=.2)
    for s in (-1, 1):
        for j in range(3):
            k = 1 - j * .012
            o = j * h * .05
            edge = [(x, y - o), (x + s * w * .12, y - h * .16 - o), (x + s * w * .32, y - h * .2 - o), (x + s * w * .5 * k, y - h * .12 - o)]
            far = [(x + s * w * .42 * k, y - h * 1.0 - o), (x + s * w * .28, y - h * 1.1 - o), (x + s * w * .1, y - h * 1.05 - o), (x, y - h * .84 - o)]
            form(a, spline(edge, False) + spline(far, False), '#fffaf0', ink, 1.6, volume=.3, shade='#d8c8ae', depth=w * .03)
        for j in range(6):
            t = .2 + j * .125
            a.line([(x + s * w * (.06 + .0 * t), y - h * (.06 + t * .84) - h * .12), (x + s * w * .2, y - h * (.2 + t * .84) - h * .1), (x + s * w * (.45 - t * .06), y - h * (.14 + t * .84) - h * .1)], 1.4, '#9aa6b8', .8, False)
    a.line([(x, y - h * .1), (x, y - h * .94)], 2.4, ink, .7, False)


def glasses(a, x, y, s, color='#3b3f66', turn=0):
    def q(u, v):
        return polar(x, y, math.degrees(math.atan2(v, u)) + turn, math.hypot(u, v) * s)
    for k in (-1, 1):
        p = [q(k * .55 + .4 * math.cos(t / 20 * math.pi), .36 * math.sin(t / 20 * math.pi)) for t in range(40)]
        a.wash(p, '#dbe8f4', volume=.2, opacity=.55)
        a.outline(p, s * .085, color, 1)
        a.line([q(k * .93, -.08), q(k * 1.3, -.3), q(k * 1.44, -.16)], s * .075, color, 1, False)
    a.line([q(-.16, -.05), q(0, -.16), q(.16, -.05)], s * .08, color, 1, False)


def steam(a, x, y, s, color='#d8c6d8', hearts=False, opacity=.7):
    if hearts:
        a.outline(heart_points(x - s * .2, y - s * .5, s * .34, -12), s * .05, color, opacity)
        a.outline(heart_points(x + s * .3, y - s * 1.1, s * .24, 14), s * .045, color, opacity)
        return
    for k in (-.34, 0, .34):
        a.line([(x + k * s, y), (x + (k + .12) * s, y - s * .3), (x + (k - .1) * s, y - s * .62), (x + (k + .06) * s, y - s)], s * .07, color, opacity)


def mug(a, x, y, w, h, color='#fdf7f0', ink=INK, sign='#a88ad0', drink='#6b4028', kind='heart', saucer=False):
    """kind: heart, smile, moustache or None"""
    if saucer:
        form(a, ring(x, y - h * .02, w * .84, h * .13), color, ink, 2.2)
    hp = spline([(x + w * .44, y - h * .82), (x + w * .8, y - h * .8), (x + w * .8, y - h * .34), (x + w * .38, y - h * .26)], False)
    a.line(hp, w * .17, ink, .9, False, False)
    a.line(hp, w * .12, color, 1, False, False)
    p = spline([(x - w * .5, y - h), (x, y - h + 4), (x + w * .5, y - h), (x + w * .48, y - h * .5), (x + w * .36, y - h * .08), (x + w * .16, y), (x - w * .16, y), (x - w * .36, y - h * .08), (x - w * .48, y - h * .5)])
    form(a, p, color, ink, 2.6, volume=.7, shade=mix(dark(color, .2), '#b9a8c8', .4))
    form(a, ring(x, y - h, w * .5, h * .11), light(color, .3), ink, 2, volume=.1)
    form(a, ring(x, y - h + 2, w * .43, h * .08), drink, None, volume=.3)
    if kind == 'heart':
        heart(a, x, y - h * .48, w * .2, sign, None)
    elif kind == 'smile':
        face(a, x, y - h * .5, w * .42, ink)
    elif kind == 'moustache':
        for s in (-1, 1):
            a.wash(spline([(x, y - h * .5), (x + s * w * .14, y - h * .6), (x + s * w * .26, y - h * .48), (x + s * w * .36, y - h * .6), (x + s * w * .28, y - h * .36), (x + s * w * .1, y - h * .38)]), sign, volume=.3)


# ---- balloons, clouds and what hangs in the air ----

def balloon(a, x, y, s, color, string=None, wave=.06, ink=None, ry=1.14, end=None):
    """x, y: its middle. string: how long, or end: where it goes"""
    if string or end:
        to = end or (x, y + s * ry + string)
        mid = ((x + to[0]) / 2 + s * wave * 3, (y + s * ry + to[1]) / 2)
        a.line([(x, y + s * ry), mid, to], max(1.3, s * .02), '#8a7f78', .85, False)
    p = spline([(x, y - s * ry), (x + s * .72, y - s * ry * .68), (x + s, y - s * .06), (x + s * .68, y + s * .68), (x + s * .1, y + s * ry), (x - s * .1, y + s * ry), (x - s * .68, y + s * .68), (x - s, y - s * .06), (x - s * .72, y - s * ry * .68)])
    a.wash([(x, y + s * ry * .97), (x + s * .11, y + s * ry * 1.12), (x - s * .11, y + s * ry * 1.12)], dark(color, .16), volume=.2)
    a.wash(p, color, dark(color, .3), light(color, .72), volume=1.0, edge=.55, cloudy=.22, depth=s * .34)
    a.glow(x - s * .36, y - s * .5, s * .4, '#ffffff', .6, s * .5)
    a.line([polar(x, y, d, s * .82) for d in (20, 40, 60, 80)], s * .05, light(color, .7), .45)
    if ink:
        a.outline(p, 2, ink, .7)


def heart_balloon(a, x, y, s, color, end, turn=0):
    foot = polar(x, y, 90 + turn, s * .95)
    a.line([foot, ((foot[0] + end[0]) / 2 + s * .12, (foot[1] + end[1]) / 2), end], max(1.3, s * .016), dark(mix(color, '#9a6a6a', .5), .1), .85, False)
    p = heart_points(x, y, s, turn)
    a.wash([foot, polar(*foot, 70 + turn, s * .1), polar(*foot, 110 + turn, s * .1)], dark(color, .2), volume=.1)
    a.wash(p, color, dark(mix(color, '#b98a86', .35), .16), light(color, .8), volume=1.0, edge=.7, cloudy=.24, depth=s * .3)
    a.outline(p, max(1, s * .01), mix(dark(color, .3), '#a87a76', .5), .5)
    for k in (-.48, .46):
        q = polar(*polar(x, y, turn, k * s), turn - 90, s * .5)
        a.glow(*q, s * .3, '#ffffff', .6, s * .22)


def cloud(a, x, y, s, color='#f3dcd6', opacity=.95, lit='#ffffff', edge=.5):
    """s: half of its width"""
    parts = ((-.62, .12, .36), (.64, .12, .34), (-.3, -.16, .4), (.28, -.2, .44), (0, .1, .46), (-.08, -.4, .3))
    p = []
    # the outline of all of these circles together
    for i in range(160):
        d = math.radians(i * 2.25)
        best = 0
        for u, v, r in parts:
            b = u * math.cos(d) + v * math.sin(d)
            q = b * b - (u * u + v * v - r * r)
            if q >= 0:
                best = max(best, b + math.sqrt(q))
        px, py = best * math.cos(d), best * math.sin(d)
        p.append((x + px * s, y + min(py, .44) * s))
    a.wash(p, color, dark(color, .2), lit, volume=.9, edge=edge, cloudy=.4, opacity=opacity, depth=s * .2, soft=.8)
    for u, v, r in parts[2:4]:
        a.glow(x + (u - .06) * s, y + (v - .1) * s, r * s * .8, lit, .75)


def bunting(a, x0, y0, x1, y1, sag, colors, n=5, size=80, rope='#b99a6a', dots=None):
    def at(t):
        return x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + sag * 4 * t * (1 - t)
    a.line([at(i / 24) for i in range(25)], 3, rope, .9, False, False)
    for i in range(n):
        t0, t1 = (i + .12) / n, (i + .88) / n
        (ax, ay), (bx, by) = at(t0), at(t1)
        c = colors[i % len(colors)]
        foot = ((ax + bx) / 2 + (by - ay) * -.3, max(ay, by) + size)
        p = quad((ax, ay), (bx, by), foot)
        a.wash(p, c, dark(c, .28), light(c, .5), volume=.4, edge=.5, cloudy=.4)
        if dots and i % 2 == 0:
            for _ in range(13):
                u, v = a.r.random(), a.r.random() ** 1.4
                u = (u - .5) * (1 - v) * .8 + .5
                q = (ax + (bx - ax) * u + (foot[0] - (ax + bx) / 2) * v, ay + (by - ay) * u + (foot[1] - (ay + by) / 2) * v)
                a.wash(ring(*q, size * a.r.uniform(.035, .06)), dots, volume=.1, inside=p)


def star(a, x, y, s, color='#eecb83', turn=0):
    p = [polar(x, y, turn - 90 + i * 36, s if i % 2 == 0 else s * .5) for i in range(10)]
    a.wash(spline(p, tension=.16), color, dark(color, .3), light(color, .6), volume=.6, edge=.6)


def sparkle(a, x, y, s, color='#eccb78'):
    """A star with four points"""
    p = []
    for i in range(4):
        q0, q1, m = polar(x, y, i * 90 - 90, s), polar(x, y, i * 90, s), polar(x, y, i * 90 - 45, s * .24)
        for k in range(12):
            t = k / 12
            p.append(tuple((1 - t) ** 2 * q0[j] + 2 * t * (1 - t) * m[j] + t * t * q1[j] for j in (0, 1)))
    a.wash(p, color, dark(color, .28), light(color, .65), volume=.5, edge=.55, cloudy=.45)


def gold_dust(a, x, y, w, h, n=120, size=3.4, where=None, colors=('#d8b04f', '#f0d78c', '#b98a2e', '#e8c566')):
    for _ in range(n):
        px, py = x + w * a.r.random(), y + h * a.r.random()
        if where and not where(px, py):
            continue
        s = size * a.r.uniform(.3, 1.2)
        a.wash(blob(a.r, px, py, s, rough=.2, n=6), a.r.choice(colors), volume=.5, edge=.6)


# ---- house and garden ----

def fence(a, x, y, w, h, n=5, color='#fbf7ee'):
    step = w / n
    for v in (.34, .68):
        a.wash(quad((x, y - h * v - 5), (x + w, y - h * v - 5), (x + w, y - h * v + 5), (x, y - h * v + 5)), color, '#c9bda8', volume=.4, edge=.6)
    for i in range(n):
        u = x + step * (i + .2)
        t = step * .58
        p = [(u, y), (u, y - h * .84), (u + t / 2, y - h * a.r.uniform(.97, 1.03)), (u + t, y - h * .84), (u + t, y)]
        a.wash(quad(*p), color, '#c4b7a2', '#ffffff', volume=.5, edge=.7)


def grass(a, x, y, w, h, color='#8fae6c', n=260):
    for i in range(n):
        u = x + w * a.r.random()
        l = h * a.r.uniform(.4, 1.1)
        d = -90 + a.r.uniform(-30, 30)
        c = mix(color, a.r.choice((light(color, .45), dark(color, .3), '#b9c27a')), a.r.random() * .8)
        a.line([(u, y + a.r.uniform(-h * .1, h * .2)), polar(u, y, d, l * .6), polar(*polar(u, y, d, l * .6), d + a.r.uniform(-16, 16), l * .4)], a.r.uniform(1.6, 3.6), c, .75, 'end')


def house(a, x, y, w, wall='#f4ece0', roof='#8a6f5c', door='#ee9aa6', trim='#f0aab2', glass='#bcd6d8'):
    """x, y: the middle of its foot"""
    h = w * .46
    top = y - h - w * .5
    form_ = dict(volume=.3, edge=.6, cloudy=.34)
    # chimney
    a.wash(quad((x + w * .24, y - h - w * .46), (x + w * .33, y - h - w * .46), (x + w * .33, y - h - w * .14), (x + w * .24, y - h - w * .2)), '#cdbda6', **form_)
    a.wash(quad((x + w * .22, y - h - w * .49), (x + w * .35, y - h - w * .49), (x + w * .35, y - h - w * .45), (x + w * .22, y - h - w * .45)), roof, **form_)
    body = quad((x - w * .43, y), (x - w * .43, y - h), (x, top + w * .04), (x + w * .43, y - h), (x + w * .43, y))
    a.wash(body, wall, '#cdbba2', '#fffdf8', volume=.35, edge=.7, cloudy=.5, depth=w * .05)
    for _ in range(46):            # single bricks that one sees through the plaster
        u, v = x + a.r.uniform(-.4, .4) * w, y - a.r.uniform(.02, .86) * (h + w * .44)
        v = y - round((y - v) / (w * .032)) * w * .032
        l = w * a.r.uniform(.03, .05)
        a.wash(quad((u, v), (u + l, v), (u + l, v + w * .02), (u, v + w * .02)), a.r.choice(('#dcc8ac', '#d2bb9e', '#e6d8c2')), volume=.1, edge=.7, opacity=.75, inside=body)
    for s in (-1, 1):              # the roof, two beams of boards
        p = quad((x - s * w * .012, top - w * .035), (x + s * w * .54, y - h + w * .065), (x + s * w * .5, y - h + w * .115), (x - s * w * .012, top + w * .045))
        a.wash(p, roof, dark(roof, .4), light(roof, .4), volume=.4, edge=.7, cloudy=.4)
        for k in range(3):
            t = .25 + k * .25
            a.line([(x, top - w * .035 + w * .08 * t), (x + s * w * .52, y - h + w * .065 + w * .05 * t)], 1.6, dark(roof, .4), .6, True, inside=p)
    def window(cx, cy, ww, hh, round_=False):
        frame = (spline([(cx - ww / 2, cy + hh / 2), (cx - ww / 2, cy - hh * .1), (cx, cy - hh * .56), (cx + ww / 2, cy - hh * .1), (cx + ww / 2, cy + hh / 2)], tension=.34) if round_
                 else quad((cx - ww / 2, cy - hh / 2), (cx + ww / 2, cy - hh / 2), (cx + ww / 2, cy + hh / 2), (cx - ww / 2, cy + hh / 2)))
        a.wash(frame, trim, volume=.3, edge=.7)
        k = .76
        pane = [(cx + (u - cx) * k, cy + (v - cy) * k) for u, v in frame]
        a.wash(pane, glass, '#8fb0b4', '#eef8f6', volume=.5, edge=.6, cloudy=.5)
        a.line([(cx, cy - hh * .44), (cx, cy + hh * .42)], ww * .07, trim, 1, False)
        for v in (-.1, .18):
            a.line([(cx - ww * .42, cy + hh * v), (cx + ww * .42, cy + hh * v)], ww * .05, trim, 1, False)
        a.wash(quad((cx - ww * .6, cy + hh * .5), (cx + ww * .6, cy + hh * .5), (cx + ww * .6, cy + hh * .6), (cx - ww * .6, cy + hh * .6)), '#a98a72', volume=.3, edge=.6)
    window(x - w * .28, y - h * .5, w * .15, w * .17)
    window(x + w * .28, y - h * .5, w * .15, w * .17)
    window(x, y - h - w * .2, w * .13, w * .17, True)
    # the door under its little roof
    a.wash(quad((x - w * .105, y), (x - w * .105, y - h * .76), (x + w * .105, y - h * .76), (x + w * .105, y)), '#f9f2e6', '#c9b79e', volume=.4, edge=.7)
    p = quad((x - w * .085, y), (x - w * .085, y - h * .72), (x + w * .085, y - h * .72), (x + w * .085, y))
    a.wash(p, door, dark(door, .3), light(door, .4), volume=.35, edge=.6, cloudy=.3)
    for i in range(1, 6):
        u = x - w * .085 + w * .17 * i / 6
        a.line([(u, y - h * .7), (u, y - 3)], 1.4, dark(door, .28), .6, False)
    a.wash(ring(x + w * .06, y - h * .34, w * .009), '#8a5a3a', volume=.4)
    a.wash(quad((x - w * .05, y - h * .6), (x + w * .05, y - h * .6), (x + w * .05, y - h * .54), (x - w * .05, y - h * .54)), '#fff4ea', volume=.1, edge=.7)
    p = quad((x - w * .13, y - h * .98), (x + w * .13, y - h * .98), (x + w * .17, y - h * .78), (x - w * .17, y - h * .78))
    a.wash(p, roof, dark(roof, .4), light(roof, .35), volume=.5, edge=.7, cloudy=.4)
    for i in range(1, 9):
        t = i / 9
        a.line([(x - w * .13 + w * .26 * t, y - h * .97), (x - w * .17 + w * .34 * t, y - h * .79)], 1.5, dark(roof, .45), .5, False)
    a.wash(quad((x - w * .13, y + w * .02), (x - w * .11, y - w * .012), (x + w * .11, y - w * .012), (x + w * .13, y + w * .02)), '#d8c9b2', volume=.3, edge=.6)


def flute(a, x, y, s, turn=0, wine='#eac46a', level=.52, glass='#b9b2a2'):
    """A champagne glass. x, y: the middle of its foot, s: how tall"""
    def q(u, v):
        return polar(*polar(x, y, turn - 90, u * s), turn, v * s)
    def side(k):
        return [q(u, k * v) for u, v in ((.44, .012), (.47, .04), (.54, .085), (.66, .118), (.8, .124), (.92, .116), (1.0, .104))]
    bowl = spline(side(-1), False) + spline(side(1), False)[::-1]
    a.wash(bowl, '#f3f1ea', '#cfc9bb', '#ffffff', volume=.5, edge=.8, opacity=.5)
    full = [q(.44 + level * .56, -.121), q(.44 + level * .56, .121)]
    filled = [p for p in bowl if (p[0] - x) * math.cos(math.radians(turn - 90)) + (p[1] - y) * math.sin(math.radians(turn - 90)) < (.44 + level * .6) * s]
    a.wash(filled, wine, '#c08f34', '#fdf0c0', volume=.95, edge=.5, cloudy=.34, opacity=.92, depth=s * .035)
    mx, my = q(.44 + level * .6, 0)
    a.wash(ring(mx, my, s * .121, s * .02, turn), light(wine, .5), dark(wine, .2), volume=.3, edge=.8)
    for _ in range(46):
        u, v = a.r.uniform(.5, .44 + level * .56), a.r.uniform(-.09, .09)
        a.wash(ring(*q(u, v), s * a.r.uniform(.002, .0055)), '#fff6d8', volume=.3, edge=.7)
    a.wash(ring(*q(1.0, 0), s * .104, s * .018, turn), '#f6f4ee', volume=.2, edge=.9, opacity=.6)
    stem = [q(.45, -.014), q(.36, -.0085), q(.1, -.0085), q(.03, -.022), q(.03, .022), q(.1, .0085), q(.36, .0085), q(.45, .014)]
    a.wash(spline(stem), '#dcd5c6', '#9a9080', '#ffffff', volume=.9, edge=.8, opacity=.9)
    a.wash(ring(*q(.015, 0), s * .12, s * .03, turn), '#e9e4d8', '#a89e8c', '#ffffff', volume=.6, edge=.9, opacity=.9)
    a.outline(bowl, max(1, s * .0026), dark(glass, .35), .7, False)
    for k, o in ((-.085, .6), (.07, .35)):
        a.line([q(.56, k * .8), q(.72, k * 1.12), q(.94, k * 1.05)], s * .012, '#ffffff', o)


def bubbles(a, x, y, w, h, n=30, size=9, color='#dcb04e'):
    for _ in range(n):
        t = a.r.random()
        px, py = x + (a.r.random() - .5) * w * (.35 + t * .65), y - h * t
        s = size * a.r.uniform(.25, 1.1)
        a.wash(ring(px, py, s), color, dark(color, .35), light(color, .8), volume=1, edge=.8, opacity=.85)


def bow(a, x, y, s, color='#8a9a7c', tails=1.0, ink=None):
    for k in (-1, 1):
        if tails:
            p = spline([(x, y), (x + k * s * .2, y + s * .4 * tails), (x + k * s * .62, y + s * .95 * tails), (x + k * s * .3, y + s * .96 * tails), (x + k * s * .06, y + s * .5 * tails)], tension=.4)
            a.wash(p, dark(color, .08), volume=.5, edge=.6)
        p = spline([(x, y), (x + k * s * .42, y - s * .42), (x + k * s * .95, y - s * .44), (x + k * s * 1.02, y), (x + k * s * .9, y + s * .36), (x + k * s * .4, y + s * .26)])
        a.wash(p, color, dark(color, .4), light(color, .5), volume=.8, edge=.6, depth=s * .16)
        for v in (-.16, .04, .2):
            a.line([(x + k * s * .1, y + v * s * .3), (x + k * s * .5, y + v * s * 1.2)], s * .03, dark(color, .35), .6, 'end')
        if ink:
            a.outline(p, 2, ink, .8)
    p = ring(x, y, s * .17, s * .2)
    a.wash(p, color, dark(color, .4), light(color, .4), volume=.8, edge=.7)
    if ink:
        a.outline(p, 2, ink, .8)
