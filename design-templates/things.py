# Draws things, places, animals and patterns as SVG, for the design templates.
#
# As in botanica.py all of it is made here from curves and flat colors, nothing is traced, copied or
# made by an image AI. Flat colors also keep the files small.
"""exports: patterns (checker, stripes, halftone ...), paper (torn, tape, sheet ...), food, animals, things for
           feasts, icons. Each gets an Art, or what a page draws with, and says where it goes
used_by: make-more-templates.py
related: botanica.py has the plants, the frames and Art
rules:   coordinates are pixels of the finished design, y goes down. x, y is the middle of a thing and s about
         half of its height, if nothing else is said. Does not use GIMP.
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""

import math

from botanica import dark, light, mix, polar, smooth


# ---- the simplest shapes ----

def ring_path(x, y, rx, ry=None):
    ry = rx if ry is None else ry
    return 'M%.1f %.1fa%.1f %.1f 0 1 0 %.1f 0a%.1f %.1f 0 1 0 -%.1f 0Z' % (x - rx, y, rx, ry, 2 * rx, rx, ry, 2 * rx)


def disc(a, x, y, r, fill, stroke=None, width=0, ry=None, opacity=1.0):
    a.path(ring_path(x, y, r, ry), fill, stroke, width, opacity)


def box_path(x, y, w, h, r=0):
    if not r:
        return 'M%.1f %.1fh%.1fv%.1fh-%.1fZ' % (x, y, w, h, w)
    r = min(r, w / 2, h / 2)
    return ('M%.1f %.1fh%.1fa%.1f %.1f 0 0 1 %.1f %.1fv%.1fa%.1f %.1f 0 0 1 -%.1f %.1fh-%.1fa%.1f %.1f 0 0 1 -%.1f -%.1f'
            'v-%.1fa%.1f %.1f 0 0 1 %.1f -%.1fZ' % (x + r, y, w - 2 * r, r, r, r, r, h - 2 * r, r, r, r, r, w - 2 * r,
                                                    r, r, r, r, h - 2 * r, r, r, r, r))


def box(a, x, y, w, h, fill, r=0, stroke=None, width=0, opacity=1.0, turn=0):
    if turn:
        a.group(lambda: a.path(box_path(x, y, w, h, r), fill, stroke, width, opacity),
                'rotate(%.1f %.1f %.1f)' % (turn, x + w / 2, y + h / 2))
    else:
        a.path(box_path(x, y, w, h, r), fill, stroke, width, opacity)


def poly(a, points, fill, stroke=None, width=0, opacity=1.0):
    a.path('M' + 'L'.join('%.1f %.1f' % tuple(p) for p in points) + 'Z', fill, stroke, width, opacity)


def stroke(a, points, color, width, opacity=1.0, dash=None, soft=True):
    d = smooth(points) if soft else 'M' + 'L'.join('%.1f %.1f' % tuple(p) for p in points)
    a.path(d, 'none', color, width, opacity, dash=dash)


def at(a, x, y, draw, s=1.0, turn=0, flip=False):
    """Draws around 0, 0 and puts it there."""
    a.group(draw, 'translate(%.1f %.1f) rotate(%.1f) scale(%.4f %.4f)' % (x, y, turn, -s if flip else s, s))


def clipped(a, d, draw):
    """Only what is inside of the shape d."""
    name = 'clip%d' % len(a.defs)
    a.defs.append('<clipPath id="%s"><path d="%s"/></clipPath>' % (name, d))
    parts, a.parts = a.parts, []
    draw()
    parts.append('<g clip-path="url(#%s)">%s</g>' % (name, ''.join(a.parts)))
    a.parts = parts


def gradient(a, colors, turn=90, box_=None):
    """A fill. colors: evenly spread. turn: 90 is from the top down"""
    name = 'fill%d' % len(a.defs)
    w, h = a.w, a.h
    x, y, w, h = box_ or (0, 0, w, h)
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    half = (abs(w * c) + abs(h * s)) / 2
    mx, my = x + w / 2, y + h / 2
    stops = ''.join('<stop offset="%.3f" stop-color="%s"/>' % (i / (len(colors) - 1), v) for i, v in enumerate(colors))
    a.defs.append('<linearGradient id="%s" gradientUnits="userSpaceOnUse" x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f">%s'
                  '</linearGradient>' % (name, mx - c * half, my - s * half, mx + c * half, my + s * half, stops))
    return 'url(#%s)' % name


def glow(a, x, y, r, color, strength=.8, ry=None):
    """A soft light that ends in nothing."""
    name = 'glow%d' % len(a.defs)
    a.defs.append('<radialGradient id="%s"><stop offset="0" stop-color="%s" stop-opacity="%.2f"/><stop offset=".5" stop-color="%s" '
                  'stop-opacity="%.2f"/><stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>' % (
                      name, color, strength, color, strength * .38, color))
    disc(a, x, y, r, 'url(#%s)' % name, ry=ry)


# ---- signs ----

def star_path(x, y, r, inner=.45, n=5, turn=0):
    return 'M' + 'L'.join('%.1f %.1f' % polar(x, y, turn + i * 180 / n - 90, r if i % 2 == 0 else r * inner)
                          for i in range(2 * n)) + 'Z'


def twinkle(a, x, y, r, color, thin=.12):
    """A star with four soft points."""
    k = r * thin
    a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1fZ' % (
        x, y - r, x + k, y - k, x + r * .78, y, x + k, y + k, x, y + r, x - k, y + k, x - r * .78, y, x - k, y - k, x, y - r), color)


def burst_path(x, y, n, inner, outer, turn=0):
    return 'M' + 'L'.join('%.1f %.1f' % polar(x, y, turn + i * 180 / n, outer if i % 2 else inner) for i in range(2 * n)) + 'Z'


def petal_path(x, y, n, r, deep=.24, turn=0):
    return smooth([polar(x, y, turn + i * 360 / (n * 6), r * (1 - deep + deep * math.cos(math.radians(i * 60)))) for i in range(n * 6)],
                  True)


def heart_path(x, y, s, turn=0):
    p = [(0, .92), (-.52, .46), (-.95, -.06), (-.94, -.52), (-.55, -.82), (-.18, -.7), (0, -.42),
         (.18, -.7), (.55, -.82), (.94, -.52), (.95, -.06), (.52, .46)]
    c, q = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    p = [(x + (u * c - v * q) * s, y + (u * q + v * c) * s) for u, v in p]
    # sharp at its foot and in the middle of the top
    return smooth(p[:7]) + smooth(p[6:] + p[:1]).replace('M', 'L', 1) + 'Z'


def bolt(a, x, y, s, fill, edge=None, width=0):
    p = [(.18, -1), (-.46, .12), (-.04, .12), (-.2, 1), (.48, -.22), (.06, -.22), (.42, -1)]
    poly(a, [(x + u * s, y + v * s) for u, v in p], fill, edge, width)


def arrow(a, points, color, width, head=None):
    """Drawn by hand, with an open head."""
    stroke(a, points, color, width)
    (x0, y0), (x1, y1) = points[-2], points[-1]
    t = math.degrees(math.atan2(y1 - y0, x1 - x0))
    head = head or width * 4.2
    stroke(a, [polar(x1, y1, t + 180 - 36, head), (x1, y1), polar(x1, y1, t + 180 + 36, head)], color, width, soft=False)


def squiggle(a, x, y, w, high, n, color, width):
    stroke(a, [(x + w * i / n, y + (high if i % 2 else -high)) for i in range(n + 1)], color, width)


def loops(a, x, y, w, high, n, color, width):
    """Like a spring."""
    p = []
    for i in range(n * 10 + 1):
        t = i / 10
        p.append((x + w * t / n + math.sin(t * 6.283) * w / n * .55, y - math.cos(t * 6.283) * high))
    stroke(a, p, color, width)


# ---- patterns ----

def checker(a, x, y, nx, ny, size, color):
    for j in range(ny):
        for i in range(nx):
            if (i + j) % 2 == 0:
                box(a, x + i * size, y + j * size, size + .3, size + .3, color)


def stripes(a, x, y, w, h, n, color, down=True):
    """n colored ones, with as wide a gap between them."""
    step = (w if down else h) / (2 * n - 1)
    for i in range(n):
        if down:
            box(a, x + 2 * i * step, y, step, h, color)
        else:
            box(a, x, y + 2 * i * step, w, step, color)


def hazard(a, x, y, w, h, color, wide=60):
    def draw():
        for i in range(-2, int(w / wide / 2) + 3):
            poly(a, [(x + i * 2 * wide, y + h), (x + i * 2 * wide + h, y), (x + i * 2 * wide + h + wide, y), (x + i * 2 * wide + wide, y + h)], color)
    clipped(a, box_path(x, y, w, h), draw)


def halftone(a, x, y, w, h, step, color, angle=0, biggest=.62):
    """Dots which get smaller to where angle points: 0 is to the right."""
    c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
    d = []
    for j in range(int(h / step) + 1):
        for i in range(int(w / step) + 1):
            px, py = i * step + (step / 2 if j % 2 else 0), j * step
            t = ((px / w - .5) * c + (py / h - .5) * s) + .5
            r = step * biggest * (1 - t)
            if r > step * .08:
                d.append(ring_path(x + px, y + py, r))
    a.path(''.join(d), color)


def dots(a, x, y, nx, ny, step, r, color):
    a.path(''.join(ring_path(x + i * step, y + j * step, r) for i in range(nx) for j in range(ny)), color)


def grid(a, x, y, w, h, step, color, width=2):
    d = ''.join('M%.1f %.1fv%.1f' % (x + i * step, y, h) for i in range(int(w / step) + 1))
    d += ''.join('M%.1f %.1fh%.1f' % (x, y + i * step, w) for i in range(int(h / step) + 1))
    a.path(d, 'none', color, width)


def sunrays(a, x, y, n, inner, outer, color, width=.5, turn=0):
    d = ''
    for i in range(n):
        t, half = turn + i * 360 / n, 180 / n * width
        p = [polar(x, y, t - half, inner), polar(x, y, t - half, outer), polar(x, y, t + half, outer), polar(x, y, t + half, inner)]
        d += 'M' + 'L'.join('%.1f %.1f' % q for q in p) + 'Z'
    a.path(d, color)


def arcs(a, x, y, first, step, n, colors, width, from_=0, to=360):
    """Rings, or parts of them, around one point."""
    for i in range(n):
        r = first + i * step
        color = colors[i % len(colors)] if not isinstance(colors, str) else colors
        if to - from_ >= 360:
            a.path(ring_path(x, y, r), 'none', color, width)
        else:
            p, q = polar(x, y, from_, r), polar(x, y, to, r)
            a.path('M%.1f %.1fA%.1f %.1f 0 %d 1 %.1f %.1f' % (*p, r, r, to - from_ > 180, *q), 'none', color, width, cap='butt')


def confetti(a, colors, n, x, y, w, h, size=22, keep=None):
    """keep: x, y, w, h where none may fall"""
    r = a.r
    done = 0
    while done < n:
        px, py = x + r.random() * w, y + r.random() * h
        if keep and keep[0] < px < keep[0] + keep[2] and keep[1] < py < keep[1] + keep[3]:
            continue
        done += 1
        color, s, t = r.choice(colors), size * r.uniform(.7, 1.3), r.uniform(0, 180)
        kind = r.randrange(4)
        if kind == 0:
            disc(a, px, py, s * .42, color)
        elif kind == 1:
            box(a, px - s * .7, py - s * .25, s * 1.4, s * .5, color, turn=t)
        elif kind == 2:
            p = [polar(px, py, t, -s), polar(*polar(px, py, t, -s * .3), t + 90, s * .5), polar(*polar(px, py, t, s * .3), t - 90, s * .5),
                 polar(px, py, t, s)]
            stroke(a, p, color, s * .3)
        else:
            a.path(star_path(px, py, s * .7, .45, 5, t), color)


# ---- paper ----

def torn(a, x, y, w, h, color, edge='#ffffff', rough=9, sides='tb', seed=None):
    """A piece of paper with torn edges. sides: which ones, of t b l r"""
    r = a.r

    def side(x0, y0, x1, y1, ragged, out):
        n = max(4, int(math.dist((x0, y0), (x1, y1)) / 19)) if ragged else 1
        nx, ny = (y1 - y0) / math.dist((x0, y0), (x1, y1)), -(x1 - x0) / math.dist((x0, y0), (x1, y1))
        wave = r.uniform(0, 6)
        points = []
        for i in range(n):
            t = i / n
            off = (r.uniform(-1, 1) * rough * .7 + math.sin(wave + t * n / 5) * rough) + out if ragged else 0
            points.append((x0 + (x1 - x0) * t + nx * off, y0 + (y1 - y0) * t + ny * off))
        return points
    for out, tone in ((rough * .9, edge), (0, color)):
        state = r.getstate()
        p = (side(x, y, x + w, y, 't' in sides, out) + side(x + w, y, x + w, y + h, 'r' in sides, out) +
             side(x + w, y + h, x, y + h, 'b' in sides, out) + side(x, y + h, x, y, 'l' in sides, out))
        if out:
            r.setstate(state)
        poly(a, p, tone)


def tape(a, x, y, w, h, color, turn=0, opacity=.8):
    def draw():
        n = 6
        left = [(-w / 2 + (h * .09 if i % 2 else 0), -h / 2 + h * i / n) for i in range(n + 1)]
        right = [(w / 2 - (h * .09 if i % 2 else 0), h / 2 - h * i / n) for i in range(n + 1)]
        poly(a, left + right, color, opacity=opacity)
        box(a, -w / 2 + h * .1, -h * .28, w - h * .2, h * .12, light(color, .5), opacity=opacity * .5)
    at(a, x, y, draw, 1, turn)


def shade(a, x, y, w, h, r=0, down=14, strength=.16):
    """A soft shadow for what is drawn on it next, from flat layers."""
    for i in range(4):
        k = (3 - i) * 7
        box(a, x - k, y - k + down, w + 2 * k, h + 2 * k, '#1a1414', r + k, opacity=strength / 4 * (1 + i * .5))


def note(a, x, y, w, h, color, turn=0, fold=.2):
    """A sticky note with a lifted corner."""
    def draw():
        k = min(w, h) * fold
        poly(a, [(-w / 2 + 6, -h / 2 + 12), (w / 2 + 6, -h / 2 + 12), (w / 2 + 2, h / 2 + 10), (-w / 2 + 6, h / 2 + 12)], '#1a1414', opacity=.13)
        poly(a, [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2 - k), (w / 2 - k, h / 2), (-w / 2, h / 2)], color)
        poly(a, [(w / 2, h / 2 - k), (w / 2 - k, h / 2), (w / 2 - k * .92, h / 2 - k * .9)], dark(color, .16))
    at(a, x, y, draw, 1, turn)


def pushpin(a, x, y, s, color):
    disc(a, x + s * .3, y + s * .36, s * .8, '#1a1414', opacity=.16)
    disc(a, x, y, s, dark(color, .2))
    disc(a, x - s * .08, y - s * .12, s * .74, color)
    disc(a, x - s * .3, y - s * .34, s * .2, light(color, .7))


def clip_(a, x, y, s, color, turn=0):
    """A paper clip, s is its length."""
    def draw():
        a.path('M-14 40V-30A14 14 0 0 1 14 -30V44A22 22 0 0 1 -30 44V-34A30 30 0 0 1 30 -34V34', 'none', color, 6)
    at(a, x, y, draw, s / 130, turn)


def ribbon_banner(a, x, y, w, h, color, fold=None):
    """Flat, for a line of text, with folded ends."""
    fold = fold or dark(color, .3)
    e = h * .9
    for side in (-1, 1):
        q = x + side * (w / 2 - e * .35)
        poly(a, [(q, y - h * .28), (q + side * e * 1.25, y - h * .28), (q + side * e * .92, y + h * .22), (q + side * e * 1.25, y + h * .72), (q, y + h * .72)],
             mix(color, fold, .45))
        poly(a, [(q, y + h * .5), (q + side * e * .35, y + h * .5), (q, y + h * .72)], fold)
    box(a, x - w / 2, y - h / 2, w, h, color)


# ---- frames ----

def flourish(a, x, y, s, color, width, flip=(1, 1)):
    """A corner of old print: x, y is the corner."""
    fx, fy = flip

    def p(*points):
        return [(x + fx * u * s, y + fy * v * s) for u, v in points]
    for swap in (False, True):
        def q(*points):
            return p(*[(v, u) if swap else (u, v) for u, v in points])
        a.line(q((.16, .16), (.42, .08), (.7, .16), (.82, .05), (1.25, 0)), width * 1.9, width * .5, color)
        a.line(q((.7, .16), (.64, .34), (.46, .34), (.44, .2), (.54, .18)), width * 1.4, width * .8, color)
        a.line(q((.82, .05), (.98, .16), (1.12, .13), (1.1, .05)), width, width * .7, color)
        a.leaf(*q((.42, .1))[0], math.degrees(math.atan2(fy * (-.18 if not swap else .22), fx * (.22 if not swap else -.18))), s * .2, color, .4, .1, half=False, vein=color)
    a.path(petal_path(x + fx * s * .13, y + fy * s * .13, 4, s * .13, .3, 45), color)


def guilloche(a, x, y, rx, ry, color, n=26, waves=9, width=1.2, depth=.2):
    """The fine lines of banknotes."""
    d = []
    for k in range(n):
        p = [(x + rx * (1 - depth + depth * math.cos(math.radians(t * waves + k * 360 / n))) * math.cos(math.radians(t)),
              y + ry * (1 - depth + depth * math.cos(math.radians(t * waves + k * 360 / n))) * math.sin(math.radians(t))) for t in range(0, 360, 5)]
        d.append(smooth(p, True))
    a.path(''.join(d), 'none', color, width)


def seal(a, x, y, r, color, ribbon=None):
    """A medal, empty in the middle."""
    if ribbon:
        for t in (62, 118):
            p, q = polar(x, y, t, r * .5), polar(x, y, t, r * 2.05)
            n = t + 90
            poly(a, [polar(*p, n, r * .34), polar(*p, n, -r * .34), polar(*q, n, -r * .34), polar(*polar(x, y, t, r * 1.8), n, 0), polar(*q, n, r * .34)], ribbon)
            poly(a, [polar(*p, n, r * .1), polar(*p, n, -r * .1), polar(*q, n, -r * .1), polar(*polar(x, y, t, r * 1.8), n, 0), polar(*q, n, r * .1)], light(ribbon, .25))
    a.path(burst_path(x, y, 30, r * .92, r), dark(color, .12))
    disc(a, x, y, r * .84, color)
    disc(a, x, y, r * .74, 'none', light(color, .55), r * .025)
    disc(a, x, y, r * .68, dark(color, .1))
    a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1f' % (*polar(x, y, 200, r * .79), r * .79, r * .79, *polar(x, y, 290, r * .79)), 'none', light(color, .75), r * .035)


def laurel(a, x, y, r, color, n=9, from_=100, to=230, size=.34):
    for side in (1, -1):
        def draw():
            p = [polar(0, 0, from_ + (to - from_) * i / 8, r) for i in range(9)]
            a.sprig(p, color, r * size, n, .4, 36, stem=color, thick=r * .035, pairs=True, shrink=.65)
        a.group(draw, 'translate(%.1f %.1f) scale(%d 1)' % (x, y, side))


# ---- land and sky ----

def hills(a, y, high, color, n=5, foot=None, phase=0.0, rough=0):
    """From the left to the right edge."""
    foot = foot or a.h + 40
    p = []
    m = n * 6
    for i in range(m + 1):
        t = i / m
        p.append((-50 + (a.w + 100) * t, y + high * math.sin(phase + t * n) * .6 + high * .4 * math.sin(phase * 2 + t * n * 2.3) + a.r.uniform(-1, 1) * rough))
    a.path(smooth(p) + 'L%.1f %.1fL-50 %.1fZ' % (a.w + 50, foot, foot), color)


def peaks(a, points, foot, color, snow=None, side=None):
    """Mountains. points: the tops. side: the color of the half in the shadow"""
    for x, y, half in points:
        r = a.r
        left, right = (x - half, foot), (x + half * r.uniform(.9, 1.15), foot)
        mid = [(x, y), (x + half * .08, y + (foot - y) * .2), (x - half * .06, y + (foot - y) * .4), (x + half * .1, y + (foot - y) * .68), (x - half * .05, foot)]
        poly(a, [left, (x - half * .42, y + (foot - y) * .45), (x - half * .3, y + (foot - y) * .36), (x, y), (x + half * .34, y + (foot - y) * .4), right], color)
        if side:
            poly(a, mid + [right, (x + half * .34, y + (foot - y) * .4)], side)
        if snow:
            k = (foot - y) * .27
            poly(a, [(x, y), (x - half * .22, y + k), (x - half * .13, y + k * .84), (x - half * .06, y + k * 1.2), (x + half * .03, y + k * .82),
                     (x + half * .1, y + k * 1.12), (x + half * .16, y + k * .78), (x + half * .235, y + k)], snow)


def fir(a, x, y, s, color, snow=None):
    """x, y is its foot, s its height"""
    box(a, x - s * .035, y - s * .12, s * .07, s * .12, '#6b4a35')
    for i, (half, top, low) in enumerate(((.33, .52, .1), (.26, .76, .34), (.18, 1.0, .58))):
        p = [(x, y - s * top), (x + s * half * .62, y - s * (low + .09)), (x + s * half, y - s * low), (x + s * half * .4, y - s * (low + .015)), (x, y - s * (low - .02)),
             (x - s * half * .4, y - s * (low + .015)), (x - s * half, y - s * low), (x - s * half * .62, y - s * (low + .09))]
        poly(a, p, mix(color, light(color, .3), i * .3))
        if snow:
            poly(a, [(x, y - s * top), (x + s * half * .5, y - s * (top - (top - low) * .52)), (x + s * half * .2, y - s * (top - (top - low) * .44)), (x, y - s * (top - (top - low) * .56)),
                     (x - s * half * .22, y - s * (top - (top - low) * .42)), (x - s * half * .5, y - s * (top - (top - low) * .52))], snow)


def snowflake(a, x, y, r, color, width=None):
    width = width or r * .09
    d = ''
    for i in range(6):
        t = i * 60 + 30
        d += 'M%.1f %.1fL%.1f %.1f' % (x, y, *polar(x, y, t, r))
        for u, k in ((.45, .28), (.7, .22)):
            q = polar(x, y, t, r * u)
            for side in (-50, 50):
                d += 'M%.1f %.1fL%.1f %.1f' % (*q, *polar(*q, t + side, r * k))
    a.path(d, 'none', color, width)


def house(a, x, y, w, h, wall, roof, window='#ffd98a', snow=None, door=None, floors=1):
    """x, y is the middle of its foot"""
    box(a, x - w / 2, y - h, w, h, wall)
    box(a, x + w * .2, y - h - w * .42, w * .1, w * .3, dark(wall, .25))
    poly(a, [(x - w * .6, y - h), (x, y - h - w * .46), (x + w * .6, y - h)], roof)
    if snow:
        poly(a, [(x - w * .6, y - h), (x, y - h - w * .46), (x + w * .6, y - h), (x + w * .5, y - h - w * .01), (x, y - h - w * .36), (x - w * .5, y - h - w * .01)], snow)
    disc(a, x, y - h - w * .13, w * .07, window)
    dw = w * .2
    a.path('M%.1f %.1fv-%.1fa%.1f %.1f 0 0 1 %.1f 0v%.1fZ' % (x - dw / 2, y, w * .28, dw / 2, dw / 2, dw, w * .28), door or dark(roof, .2))
    for f in range(floors):
        for side in (-1, 1):
            wx, wy, s = x + side * w * .29 - w * .09, y - h + (h * .16) + f * h * .4, w * .18
            box(a, wx, wy, s, s * 1.2, window)
            a.path('M%.1f %.1fv%.1fM%.1f %.1fh%.1f' % (wx + s / 2, wy, s * 1.2, wx, wy + s * .6, s), 'none', dark(wall, .3), max(2, w * .012))


# ---- eating and drinking ----

def burger(a, x, y, s, cheese=True):
    """s is half of its width"""
    def u(points):
        return [(x + p * s, y + q * s) for p, q in points]
    bun, crust = '#e59a45', '#c9752c'
    disc(a, x, y + s * .74, s * .98, '#1a1414', ry=s * .09, opacity=.22)
    a.shape(u([(-.94, .42), (-.5, .38), (0, .37), (.5, .38), (.94, .42), (.9, .62), (.62, .72), (0, .74), (-.62, .72), (-.9, .62)]), bun)
    a.shape(u([(-.92, .54), (0, .6), (.92, .54), (.88, .64), (.6, .72), (0, .74), (-.6, .72), (-.88, .64)]), crust)
    leaf = [(-1.04 + 2.08 * i / 16, .36 + (.09 if i % 2 else -.02)) for i in range(17)]
    a.shape(u(leaf + [(1.0, .2), (0, .16), (-1.0, .2)]), '#86b84a')
    a.shape(u([(-1.0 + 2.0 * i / 12, .30 + (.05 if i % 2 else 0)) for i in range(13)] + [(.96, .18), (0, .14), (-.96, .18)]), '#a5cf62')
    a.shape(u([(-.96, .02), (-.5, -.04), (0, -.05), (.5, -.04), (.96, .02), (.98, .15), (.88, .25), (0, .27), (-.88, .25), (-.98, .15)]), '#6b3820')
    a.shape(u([(-.95, .14), (0, .19), (.95, .14), (.86, .25), (0, .27), (-.86, .25)]), '#4f2713')
    for i in range(16):
        a.dot(x + a.r.uniform(-.85, .85) * s, y + a.r.uniform(.0, .12) * s, s * .018, '#935433')
    if cheese:
        poly(a, u([(-1.0, -.06), (1.0, -.06), (.72, .03), (.52, .2), (.36, .04), (-.1, .03), (-.3, .13), (-.46, .03), (-.8, .02)]), '#ffc531')
    for i in range(4):
        q = -.68 + i * .45
        a.shape(u([(q - .25, -.12), (q, -.17), (q + .25, -.12), (q + .22, -.03), (q, 0), (q - .22, -.03)]), '#d8402f')
        stroke(a, u([(q - .16, -.12), (q + .1, -.13)]), '#f0806a', s * .02)
    a.shape(u([(-.95, -.17), (-.93, -.42), (-.72, -.68), (-.36, -.83), (0, -.87), (.36, -.83), (.72, -.68), (.93, -.42), (.95, -.17), (.5, -.12), (0, -.11), (-.5, -.12)]), bun)
    a.shape(u([(-.95, -.17), (-.93, -.34), (-.5, -.24), (0, -.21), (.5, -.24), (.93, -.34), (.95, -.17), (.5, -.12), (0, -.11), (-.5, -.12)]), crust)
    a.shape(u([(-.66, -.52), (-.5, -.68), (-.24, -.77), (-.2, -.7), (-.44, -.6), (-.6, -.44)]), '#f7c487')
    for i in range(17):
        q, v = a.r.uniform(-.72, .72), a.r.random()
        top = -.8 + .5 * q * q
        a.leaf(x + q * s, y + (top + v * .32) * s, a.r.uniform(0, 180), s * .075, '#fff0cf', .55, 0, half=False)


def drink(a, x, y, s, kind='coupe', wine='#f2a65a', glass='#ffffff', ink=None, w=0):
    """x, y is the middle of its foot, s its height. kind: coupe, tall, wine, martini"""
    line = ink or glass
    w = w or s * .016
    if kind == 'tall':
        a.path('M%.1f %.1fL%.1f %.1fH%.1fL%.1f %.1fZ' % (x - s * .2, y - s * .72, x - s * .15, y - s * .02, x + s * .15, x + s * .2, y - s * .72), wine)
        poly(a, [(x - s * .24, y - s), (x + s * .24, y - s), (x + s * .17, y), (x - s * .17, y)], glass if not ink else 'none', line, w, .28 if not ink else 1)
        for dx, dy, t in ((-.07, -.6, 12), (.07, -.48, -18), (-.03, -.34, 30)):
            box(a, x + dx * s - s * .06, y + dy * s - s * .06, s * .12, s * .12, '#ffffff', s * .02, opacity=.5, turn=t)
        stroke(a, [(x + s * .02, y - s * .1), (x + s * .26, y - s * 1.2)], '#e8503a', s * .035)
        return
    top, half, low = {'coupe': (1.0, .36, .62), 'wine': (1.0, .24, .46), 'martini': (1.0, .4, .5)}[kind]
    if kind == 'martini':
        poly(a, [(x - s * half * .82, y - s * .91), (x + s * half * .82, y - s * .91), (x, y - s * low)], wine)
        bowl = 'M%.1f %.1fL%.1f %.1fL%.1f %.1f' % (x - s * half, y - s * top, x, y - s * low, x + s * half, y - s * top)
    else:
        k = .14 if kind == 'coupe' else .34
        a.path('M%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fZ' % (
            x - s * half * .97, y - s * (top - .1), x - s * half * .9, y - s * (top - k - .1), x - s * half * .5, y - s * low, x, y - s * low,
            x + s * half * .5, y - s * low, x + s * half * .9, y - s * (top - k - .1), x + s * half * .97, y - s * (top - .1)), wine)
        bowl = 'M%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1f' % (
            x - s * half, y - s * top, x - s * half, y - s * (top - k - .1), x - s * half * .5, y - s * low, x, y - s * low,
            x + s * half * .5, y - s * low, x + s * half, y - s * (top - k - .1), x + s * half, y - s * top)
    a.path(bowl + 'Z', 'none', line, w)
    a.path('M%.1f %.1fV%.1fM%.1f %.1fH%.1f' % (x, y - s * low, y, x - s * .19, y, x + s * .19), 'none', line, w * 1.3)


def cupcake(a, x, y, s, cream, paper, cherry='#d8323c'):
    poly(a, [(x - s * .62, y + s * .1), (x + s * .62, y + s * .1), (x + s * .44, y + s), (x - s * .44, y + s)], paper)
    for i in range(5):
        t = -.4 + i * .2
        poly(a, [(x + (t - .045) * s * 1.3, y + s * .1), (x + (t + .045) * s * 1.3, y + s * .1), (x + (t + .035) * s, y + s), (x + (t - .035) * s, y + s)], dark(paper, .14))
    for half, top, low in ((.78, -.18, .26), (.6, -.5, .02), (.38, -.78, -.3)):
        a.shape([(x - s * half, y + s * (top + low) / 2), (x - s * half * .72, y + s * top), (x, y + s * (top - .1)), (x + s * half * .72, y + s * top), (x + s * half, y + s * (top + low) / 2),
                 (x + s * half * .68, y + s * low), (x, y + s * (low + .05)), (x - s * half * .68, y + s * low)], cream)
        stroke(a, [(x - s * half * .84, y + s * (top + low) / 2 + s * .05), (x, y + s * (low - .05)), (x + s * half * .84, y + s * (top + low) / 2 - s * .02)], dark(cream, .13), s * .035)
    disc(a, x, y - s * .98, s * .17, cherry)
    disc(a, x - s * .05, y - s * 1.03, s * .045, light(cherry, .7))
    for i in range(9):
        px, py = x + a.r.uniform(-.5, .5) * s, y + a.r.uniform(-.55, .1) * s
        box(a, px, py, s * .1, s * .03, a.r.choice(('#ffffff', '#ffd23f', '#5fb7ff', '#ff7aa8')), s * .015, turn=a.r.uniform(0, 180))


def mug(a, x, y, s, color, coffee='#4a2818', steam=None):
    """A cup on its saucer. s is half of the width of the cup"""
    disc(a, x, y + s * .86, s * 1.35, dark(color, .12), ry=s * .16)
    disc(a, x, y + s * .82, s * 1.3, light(color, .15), ry=s * .14)
    a.path('M%.1f %.1fc%.1f %.1f %.1f %.1f %.1f %.1f' % (x + s * .88, y - s * .3, s * .62, -s * .16, s * .5, s * .72, -s * .14, s * .7), 'none', color, s * .17)
    a.path('M%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fH%.1fC%.1f %.1f %.1f %.1f %.1f %.1fZ' % (
        x - s, y - s * .5, x - s, y + s * .3, x - s * .72, y + s * .78, x - s * .36, y + s * .8, x + s * .36, x + s * .72, y + s * .78, x + s, y + s * .3, x + s, y - s * .5), color)
    disc(a, x, y - s * .5, s, light(color, .3), ry=s * .2)
    disc(a, x, y - s * .48, s * .88, coffee, ry=s * .155)
    if steam:
        for dx in (-.34, 0, .34):
            a.line([(x + dx * s, y - s * .8), (x + (dx - .13) * s, y - s * 1.08), (x + (dx + .1) * s, y - s * 1.36), (x + (dx - .04) * s, y - s * 1.66)], s * .07, s * .03, steam)


def popcorn(a, x, y, s, red='#d8262c', cream='#fff3dc'):
    r = a.r
    for i in range(20):
        px, py = x + r.uniform(-.62, .62) * s, y - s * r.uniform(.32, .82) * (1 - .3 * abs(r.uniform(-1, 1)))
        a.path(petal_path(px, py, r.choice((4, 5)), s * r.uniform(.15, .2), .22, r.uniform(0, 90)), r.choice(('#fff8e6', '#ffe9b0', '#ffdf94')))
        disc(a, px, py + s * .02, s * .04, '#eab65a')
    n = 7
    for i in range(n):
        t0, t1 = -1 + 2 * i / n, -1 + 2 * (i + 1) / n
        poly(a, [(x + t0 * s * .72, y - s * .32), (x + t1 * s * .72, y - s * .32), (x + t1 * s * .52, y + s), (x + t0 * s * .52, y + s)], red if i % 2 == 0 else cream)
    for i in range(n):
        disc(a, x + (-1 + (2 * i + 1) / n) * s * .72, y - s * .32, s * .103, red if i % 2 == 0 else cream)


# ---- machines ----

def gamepad(a, x, y, s, body, dark_, accent=('#ff5c7a', '#ffd23f', '#39d98a', '#4fa3ff')):
    """s is half of its width"""
    def u(points):
        return [(x + p * s, y + q * s) for p, q in points]
    a.shape(u([(-.56, -.5), (-.3, -.46), (0, -.44), (.3, -.46), (.56, -.5), (.8, -.32), (.98, .24), (.94, .6), (.72, .62), (.46, .26), (.2, .2), (0, .2), (-.2, .2),
               (-.46, .26), (-.72, .62), (-.94, .6), (-.98, .24), (-.8, -.32)]), dark(body, .25))
    a.shape(u([(-.56, -.54), (-.3, -.5), (0, -.48), (.3, -.5), (.56, -.54), (.8, -.36), (.96, .18), (.92, .54), (.72, .55), (.47, .2), (.2, .14), (0, .14), (-.2, .14),
               (-.47, .2), (-.72, .55), (-.92, .54), (-.96, .18), (-.8, -.36)]), body)
    for r0, r1 in (((.105, .33), (.33, .105)),):
        box(a, x - s * .55 - s * .055, y - s * .36, s * .11, s * .33, dark_, s * .025)
        box(a, x - s * .55 - s * .165, y - s * .25, s * .33, s * .11, dark_, s * .025)
    for (dx, dy), color in zip(((0, .12), (.13, 0), (0, -.12), (-.13, 0)), accent):
        disc(a, x + (.55 + dx) * s, y + (-.2 + dy) * s, s * .062, color)
    for q in (-.27, .27):
        disc(a, x + q * s, y + s * .02, s * .145, dark_)
        disc(a, x + q * s, y - s * .005, s * .1, light(dark_, .22))
    box(a, x - s * .12, y - s * .34, s * .24, s * .12, dark_, s * .06)


def microphone(a, x, y, s, metal, body, ink):
    """An old one on a stand. s is half of its height"""
    box(a, x - s * .045, y + s * .3, s * .09, s * .6, ink)
    a.path('M%.1f %.1fa%.1f %.1f 0 0 1 %.1f 0Z' % (x - s * .34, y + s, s * .34, s * .16, s * .68), ink)
    a.path('M%.1f %.1fV%.1fa%.1f %.1f 0 0 0 %.1f 0V%.1f' % (x - s * .5, y - s * .3, y - s * .1, s * .5, s * .5, s, y - s * .3), 'none', ink, s * .07)
    shape = box_path(x - s * .36, y - s, s * .72, s * 1.26, s * .36)
    a.path(shape, metal)

    def inside():
        for i in range(7):
            box(a, x - s * .4, y - s * .88 + i * s * .1, s * .8, s * .042, dark(metal, .32))
        box(a, x - s * .4, y - s * .2, s * .8, s * .12, body)
        for i in range(4):
            box(a, x - s * .24 + i * s * .14, y + s * .0, s * .06, s * .2, dark(metal, .32), s * .03)
        box(a, x - s * .28, y - s, s * .09, s * 1.3, '#ffffff', opacity=.28)
    clipped(a, shape, inside)


def wave_bars(a, x, y, w, high, n, color, played=None, share=.4):
    """The sound of a recording. played: the color of what was heard already"""
    step = w / n
    for i in range(n):
        t = i / n
        h = high * (.18 + .82 * abs(math.sin(t * 17) * math.cos(t * 5.3)) * a.r.uniform(.6, 1))
        box(a, x + i * step + step * .22, y - h / 2, step * .56, h, (played or color) if t < share else color, step * .28)


def camera(a, x, y, s, body, dark_, lens='#7cc6fe'):
    box(a, x - s, y - s * .55, 2 * s, s * 1.3, body, s * .2)
    box(a, x - s * .42, y - s * .82, s * .84, s * .4, body, s * .1)
    box(a, x - s, y - s * .22, 2 * s, s * .62, dark_)
    disc(a, x, y + s * .1, s * .54, light(body, .5))
    disc(a, x, y + s * .1, s * .44, dark(dark_, .3))
    disc(a, x, y + s * .1, s * .3, lens)
    disc(a, x - s * .1, y, s * .09, '#ffffff', opacity=.85)
    disc(a, x + s * .72, y - s * .38, s * .09, '#ffd23f')


def clapper(a, x, y, s, turn=-12):
    def draw():
        box(a, -100, -20, 200, 128, '#22222a', 8)
        for i in range(6):
            poly(a, [(-96 + i * 34, 10), (-80 + i * 34, -20), (-63 + i * 34, -20), (-79 + i * 34, 10)], '#ffffff')
        a.path('M-84 40H84M-84 72H84M-20 40V72M34 40V72', 'none', '#ffffff', 4)

        def top():
            box(a, -100, -54, 200, 30, '#22222a', 5)
            for i in range(6):
                poly(a, [(-96 + i * 34, -54), (-80 + i * 34, -24), (-63 + i * 34, -24), (-79 + i * 34, -54)], '#ffffff')
        a.group(top, 'rotate(-14 -96 -26)')
    at(a, x, y, draw, s / 100, turn)


def vinyl(a, x, y, r, label, ink='#17171c', line=None):
    disc(a, x, y, r, ink)
    arcs(a, x, y, r * .45, r * .075, 7, line or light(ink, .14), max(1.5, r * .008))
    for t in (-52, 128):
        poly(a, [polar(x, y, t - 9, r * .38), polar(x, y, t - 9, r * .97), polar(x, y, t + 9, r * .97), polar(x, y, t + 9, r * .38)], '#ffffff', opacity=.09)
    disc(a, x, y, r * .36, label)
    disc(a, x, y, r * .05, ink)


def ball(a, x, y, r, white='#ffffff', black='#17171c', turn=0, edge=None):
    """A football."""
    d = ring_path(x, y, r)
    a.path(d, white)

    def inside():
        middle = [polar(x, y, turn + i * 72 - 90, r * .34) for i in range(5)]
        a.path('M' + 'L'.join('%.1f %.1f' % p for p in middle) + 'Z', black, black, r * .02)
        for i in range(5):
            t = turn + i * 72 - 90
            stroke(a, [polar(x, y, t, r * .32), polar(x, y, t, r * .68)], black, r * .045)
            q = polar(x, y, t, r * .98)
            poly(a, [polar(x, y, t - 19, r * .8), polar(x, y, t, r * .66), polar(x, y, t + 19, r * .8), polar(*q, t + 40, r * .5), polar(*q, t - 40, r * .5)], black)
            stroke(a, [polar(x, y, t + 19, r * .8), polar(x, y, t + 36, r * .75), polar(x, y, t + 53, r * .8)], black, r * .045)
    clipped(a, d, inside)
    a.path(d, 'none', edge or black, r * .055)


# ---- feasts ----

def balloon(a, x, y, s, color, string=None, long=2.4, shine=True):
    if string:
        a.line([(x, y + s * 1.18), (x + s * .12, y + s * (1.1 + long * .33)), (x - s * .1, y + s * (1.1 + long * .7)), (x + s * .04, y + s * (1.1 + long))], s * .045, s * .035, string)
    a.shape([(x, y - s), (x + s * .62, y - s * .72), (x + s * .84, y), (x + s * .5, y + s * .72), (x, y + s * 1.1), (x - s * .5, y + s * .72), (x - s * .84, y), (x - s * .62, y - s * .72)], color)
    poly(a, [(x - s * .13, y + s * 1.22), (x, y + s * 1.02), (x + s * .13, y + s * 1.22)], dark(color, .15))
    if shine:
        a.line([(x - s * .52, y - s * .12), (x - s * .44, y - s * .46), (x - s * .2, y - s * .7)], s * .1, s * .07, light(color, .55))


def bunting(a, x0, y0, x1, y1, sag, n, colors, line, size=60, width=5):
    p = [(x0 + (x1 - x0) * t / 20, y0 + (y1 - y0) * t / 20 + sag * 4 * (t / 20) * (1 - t / 20)) for t in range(21)]
    for i in range(n):
        t = (i + .5) / n
        px, py = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + sag * 4 * t * (1 - t)
        slope = math.degrees(math.atan2((y1 - y0) + sag * 4 * (1 - 2 * t), x1 - x0))
        l, r = polar(px, py, slope, -size * .5), polar(px, py, slope, size * .5)
        poly(a, [l, r, polar(px, py, slope + 90, size * 1.15)], colors[i % len(colors)])
    stroke(a, p, line, width)


def light_chain(a, x0, y0, x1, y1, sag, n, colors, wire, size=20, width=5):
    p = [(x0 + (x1 - x0) * t / 20, y0 + (y1 - y0) * t / 20 + sag * 4 * (t / 20) * (1 - t / 20)) for t in range(21)]
    stroke(a, p, wire, width)
    for i in range(n):
        t = (i + .5) / n
        px, py = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + sag * 4 * t * (1 - t)
        color = colors[i % len(colors)]
        box(a, px - size * .32, py, size * .64, size * .6, wire, size * .1)
        a.shape([(px - size * .3, py + size * .55), (px + size * .3, py + size * .55), (px + size * .56, py + size * 1.15), (px, py + size * 1.9), (px - size * .56, py + size * 1.15)], color)
        disc(a, px - size * .18, py + size * 1.05, size * .12, light(color, .7))


def bauble(a, x, y, r, color, string=0, band=None, cap='#d9a441'):
    if string:
        stroke(a, [(x, y - r - string), (x, y - r)], cap, max(2, r * .05))
    box(a, x - r * .2, y - r * 1.2, r * .4, r * .3, cap, r * .06)
    d = ring_path(x, y, r)
    a.path(d, color)
    if band:
        def inside():
            box(a, x - r, y - r * .24, 2 * r, r * .48, band)
            squiggle(a, x - r, y, 2 * r, r * .1, 9, color, r * .07)
        clipped(a, d, inside)
    a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1f' % (*polar(x, y, 195, r * .74), r * .74, r * .74, *polar(x, y, 262, r * .74)), 'none', light(color, .6), r * .1)


def gift(a, x, y, w, h, color, ribbon):
    """x, y is the middle of its foot"""
    box(a, x - w / 2, y - h * .8, w, h * .8, color, w * .02)
    box(a, x - w * .54, y - h, w * 1.08, h * .24, light(color, .12), w * .02)
    box(a, x - w * .09, y - h, w * .18, h, ribbon)
    for side in (-1, 1):
        a.shape([(x, y - h), (x + side * w * .16, y - h - w * .24), (x + side * w * .36, y - h - w * .22), (x + side * w * .32, y - h - w * .03)], ribbon)
        a.shape([(x + side * w * .06, y - h - w * .03), (x + side * w * .17, y - h - w * .15), (x + side * w * .28, y - h - w * .14), (x + side * w * .25, y - h - w * .05)], dark(ribbon, .25))
    disc(a, x, y - h - w * .02, w * .07, dark(ribbon, .12))


def mirror_ball(a, x, y, r, dark_='#4b4f77', lights=('#c9ccff', '#8d92d8', '#ffffff', '#6a6fae'), rows=11):
    d = ring_path(x, y, r)
    a.path(d, dark_)

    def inside():
        for j in range(rows):
            t0, t1 = math.pi * j / rows, math.pi * (j + 1) / rows
            y0, y1 = y - r * math.cos(t0), y - r * math.cos(t1)
            half0, half1 = r * math.sin(t0), r * math.sin(t1)
            n = max(4, int(rows * 1.35 * math.sin((t0 + t1) / 2)) + 2)
            for i in range(n):
                u0, u1 = -math.cos(math.pi * i / n), -math.cos(math.pi * (i + 1) / n)
                gap = r * .008
                nearness = 1 - min(1, math.dist((x + (u0 + u1) / 2 * half0, y0), (x - r * .35, y - r * .4)) / (1.35 * r))
                tone = mix(a.r.choice(lights), dark_, .75 - .75 * nearness)
                poly(a, [(x + u0 * half0 + gap, y0 + gap), (x + u1 * half0 - gap, y0 + gap), (x + u1 * half1 - gap, y1 - gap), (x + u0 * half1 + gap, y1 - gap)], tone)
    clipped(a, d, inside)


def firework(a, x, y, r, color, n=22, core=None):
    for i in range(n):
        t = i * 360 / n + a.r.uniform(-3, 3)
        far = r * a.r.uniform(.72, 1)
        p, q = polar(x, y, t, r * .2), polar(x, y, t, far)
        a.line([p, ((p[0] + q[0]) / 2, (p[1] + q[1]) / 2 + r * .01), (q[0], q[1] + r * .04)], r * .008, r * .024, color)
        disc(a, q[0], q[1] + r * .04, r * .02, core or light(color, .5))
        if i % 2:
            disc(a, *polar(x, y, t + 7, far * .6), r * .012, core or light(color, .5))


def pumpkin(a, x, y, s, color='#ee7f2d', face=None):
    for dx, half in ((-.6, .42), (.6, .42), (-.3, .46), (.3, .46), (0, .42)):
        a.shape([(x + dx * s, y - s * .68), (x + (dx + half) * s, y - s * .4), (x + (dx + half * 1.1) * s, y + s * .1), (x + (dx + half * .8) * s, y + s * .62), (x + dx * s, y + s * .74),
                 (x + (dx - half * .8) * s, y + s * .62), (x + (dx - half * 1.1) * s, y + s * .1), (x + (dx - half) * s, y - s * .4)], mix(color, dark(color, .3), abs(dx) * .8))
    a.line([(x, y - s * .6), (x + s * .04, y - s * .84), (x + s * .2, y - s * .98)], s * .2, s * .12, '#5c7a3a')
    if face:
        for side in (-1, 1):
            poly(a, [(x + side * s * .2, y - s * .06), (x + side * s * .52, y - s * .1), (x + side * s * .38, y - s * .36)], face)
        poly(a, [(x - s * .55, y + s * .16), (x - s * .3, y + s * .26), (x - s * .22, y + s * .18), (x - s * .1, y + s * .3), (x + s * .1, y + s * .3), (x + s * .22, y + s * .18), (x + s * .3, y + s * .26),
                 (x + s * .55, y + s * .16), (x + s * .36, y + s * .46), (x + s * .14, y + s * .52), (x + s * .07, y + s * .42), (x - s * .07, y + s * .42), (x - s * .14, y + s * .52), (x - s * .36, y + s * .46)], face)


def bat(a, x, y, s, color):
    def u(points, side):
        return [(x + side * p * s, y + q * s) for p, q in points]
    half = [(0, -.12), (.07, -.24), (.12, -.1), (.3, -.22), (.62, -.34), (1.0, -.2), (.84, -.02), (.76, .14), (.6, .04), (.46, .18), (.3, .08), (.12, .28), (0, .36)]
    poly(a, u(half, 1) + u(half[::-1], -1), color)


def egg(a, x, y, s, color, bands, turn=0):
    """bands: colors of the patterns, from the top down"""
    def draw():
        p = [(0, -1), (.42, -.72), (.7, -.14), (.72, .36), (.46, .78), (0, .94), (-.46, .78), (-.72, .36), (-.7, -.14), (-.42, -.72)]
        d = smooth([(u * 100, v * 100) for u, v in p], True)
        a.path(d, color)

        def inside():
            for i, tone in enumerate(bands):
                q = -46 + i * 118 / max(1, len(bands) - 1) if len(bands) > 1 else 10
                kind = i % 3
                if kind == 0:
                    squiggle(a, -90, q, 180, 9, 12, tone, 9)
                elif kind == 1:
                    dots(a, -84, q, 8, 1, 24, 7, tone)
                else:
                    box(a, -90, q - 8, 180, 16, tone)
            a.shape([(-46, -30), (-30, -62), (-16, -66), (-30, -34), (-38, 0)], '#ffffff', opacity=.35)
        clipped(a, d, inside)
    at(a, x, y, draw, s / 100, turn)


def tiered_cake(a, x, y, s, colors, cream, candle='#5fb7ff', candles=5):
    """x, y is the middle of its foot, s its height without the candles"""
    top = y
    for i, (half, high) in enumerate(((.62, .38), (.46, .34), (.3, .28))):
        half, high = half * s, high * s
        box(a, x - half, top - high, 2 * half, high, colors[i % len(colors)], s * .03)
        n = 6 - i
        drip = [(x - half, top - high)]
        for k in range(n):
            u = 2 * half / n
            deep = high * a.r.uniform(.22, .46)
            drip += [(x - half + k * u + u * .1, top - high + deep), (x - half + k * u + u * .5, top - high + deep * 1.12), (x - half + k * u + u * .85, top - high + high * .1)]
        a.path(smooth(drip + [(x + half, top - high)]) + 'Z', cream)
        box(a, x - half - s * .012, top - high - s * .03, 2 * half + s * .024, s * .06, cream, s * .03)
        for k in range(n + 2):
            disc(a, x - half + (k + .5) * 2 * half / (n + 2), top - s * .035, s * .024, light(cream, .4))
        top -= high
    for k in range(candles):
        px = x + (k - (candles - 1) / 2) * s * .105
        box(a, px - s * .013, top - s * .2, s * .026, s * .18, candle if k % 2 else light(candle, .55), s * .008)
        a.shape([(px, top - s * .29), (px + s * .024, top - s * .235), (px, top - s * .205), (px - s * .024, top - s * .235)], '#ffb52e')
    box(a, x - s * .74, y - s * .01, 1.48 * s, s * .05, dark(cream, .15), s * .025)


def air_balloon(a, x, y, s, colors, basket='#b98252', rope='#7a5a44'):
    """s is half of its width"""
    d = 'M%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fL%.1f %.1fH%.1fL%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fZ' % (
        x, y - s, x + s * .62, y - s, x + s, y - s * .55, x + s, y - s * .02, x + s, y + s * .5, x + s * .56, y + s * .8, x + s * .26, y + s * 1.16,
        x + s * .22, y + s * 1.24, x - s * .22, x - s * .26, y + s * 1.16, x - s * .56, y + s * .8, x - s, y + s * .5, x - s, y - s * .02)
    # the last piece has to come back over the left side
    d = d[:-1] + 'C%.1f %.1f %.1f %.1f %.1f %.1fZ' % (x - s, y - s * .55, x - s * .62, y - s, x, y - s)
    a.path(d, colors[0])

    def inside():
        for i, k in enumerate((.98, .62, .24)):
            disc(a, x, y + s * .06, s * k, colors[(i + 1) % len(colors)] if i % 2 == 0 else colors[0], ry=s * 1.3)
        box(a, x - s, y + s * 1.08, 2 * s, s * .2, dark(colors[0], .2))
    clipped(a, d, inside)
    for q in (-1, 1):
        stroke(a, [(x + q * s * .2, y + s * 1.24), (x + q * s * .16, y + s * 1.52)], rope, s * .025)
    box(a, x - s * .19, y + s * 1.5, s * .38, s * .3, basket, s * .05)
    box(a, x - s * .22, y + s * 1.48, s * .44, s * .08, dark(basket, .2), s * .03)


def cloud(a, x, y, s, color):
    """Flat below, s is half of its width"""
    d = 'M%.1f %.1fH%.1f' % (x - s * .74, y + s * .3, x + s * .74)
    for x1, y1, r in ((.98, -.04, .24), (.62, -.34, .28), (.0, -.44, .42), (-.52, -.3, .36), (-.96, .0, .26), (-.74, .3, .22)):
        d += 'A%.1f %.1f 0 0 0 %.1f %.1f' % (r * s, r * s, x + x1 * s, y + y1 * s)
    a.path(d + 'Z', color)


# ---- animals. x, y is the middle of the head, s half of its width ----

def _eyes(a, x, y, s, ink, apart=.36, r=.085, shine=True):
    for side in (-1, 1):
        disc(a, x + side * apart * s, y, r * s, ink, ry=r * s * 1.2)
        if shine:
            disc(a, x + side * apart * s - r * s * .25, y - r * s * .45, r * s * .34, '#ffffff')


def _smile(a, x, y, s, ink, wide=.14):
    for side in (-1, 1):
        a.path('M%.1f %.1fa%.1f %.1f 0 0 %d %.1f 0' % (x, y, wide * s * .5, wide * s * .5, side < 0, side * wide * s), 'none', ink, s * .045)


def lion(a, x, y, s, ink='#4a3024'):
    a.path(petal_path(x, y, 12, s * 1.42, .09), '#c9702f')
    a.path(petal_path(x, y, 12, s * 1.24, .09, 15), '#db8639')
    for side in (-1, 1):
        disc(a, x + side * s * .78, y - s * .72, s * .24, '#f3b95c')
        disc(a, x + side * s * .78, y - s * .72, s * .13, '#e08f4b')
    disc(a, x, y, s, '#f6c26a', ry=s * .92)
    disc(a, x, y + s * .36, s * .46, '#fff1d4', ry=s * .34)
    a.shape([(x - s * .17, y + s * .12), (x, y + s * .09), (x + s * .17, y + s * .12), (x, y + s * .3)], ink)
    stroke(a, [(x, y + s * .28), (x, y + s * .38)], ink, s * .045)
    _smile(a, x, y + s * .38, s, ink, .2)
    _eyes(a, x, y - s * .1, s, ink, .42)
    for side in (-1, 1):
        disc(a, x + side * s * .66, y + s * .22, s * .13, '#f0906a', opacity=.7)


def bear(a, x, y, s, color='#a9714b', ink='#3d2a22'):
    for side in (-1, 1):
        disc(a, x + side * s * .72, y - s * .72, s * .32, color)
        disc(a, x + side * s * .72, y - s * .7, s * .18, light(color, .4))
    disc(a, x, y, s, color, ry=s * .9)
    disc(a, x, y + s * .3, s * .44, light(color, .62), ry=s * .34)
    disc(a, x, y + s * .16, s * .15, ink, ry=s * .105)
    stroke(a, [(x, y + s * .24), (x, y + s * .36)], ink, s * .04)
    _smile(a, x, y + s * .36, s, ink, .17)
    _eyes(a, x, y - s * .08, s, ink, .4)
    for side in (-1, 1):
        disc(a, x + side * s * .66, y + s * .22, s * .13, '#f08f8f', opacity=.55)


def rabbit(a, x, y, s, color='#f4ece4', inner='#f3b7bd', ink='#4a3540'):
    for side, t in ((-1, -104), (1, -74)):
        p = polar(x + side * s * .36, y - s * .6, t, s * .9)
        for k, tone in ((1, color), (.62, inner)):
            a.group(lambda k=k, tone=tone, p=p: disc(a, p[0], p[1], s * .27 * k, tone, ry=s * .9 * k), 'rotate(%.1f %.1f %.1f)' % (t + 90, *p))
    disc(a, x, y, s, color, ry=s * .86)
    disc(a, x, y + s * .16, s * .09, '#e58792', ry=s * .07)
    stroke(a, [(x, y + s * .22), (x, y + s * .32)], ink, s * .035)
    _smile(a, x, y + s * .32, s, ink, .15)
    _eyes(a, x, y - s * .04, s, ink, .4, .08)
    for side in (-1, 1):
        disc(a, x + side * s * .62, y + s * .24, s * .15, inner, opacity=.8)


def elephant(a, x, y, s, color='#9fb1c4', ink='#3d4656'):
    for side in (-1, 1):
        a.shape([(x + side * s * .5, y - s * .7), (x + side * s * 1.2, y - s * .86), (x + side * s * 1.62, y - s * .3), (x + side * s * 1.4, y + s * .42), (x + side * s * .7, y + s * .46)], color)
        a.shape([(x + side * s * .7, y - s * .5), (x + side * s * 1.16, y - s * .6), (x + side * s * 1.4, y - s * .22), (x + side * s * 1.24, y + s * .24), (x + side * s * .74, y + s * .3)], '#f0b9bd')
    disc(a, x, y - s * .06, s * .86, light(color, .1), ry=s * .84)
    p = [(x, y + s * .1), (x, y + s * .6), (x + s * .06, y + s * 1.0), (x + s * .34, y + s * 1.14), (x + s * .5, y + s * .94)]
    stroke(a, p, light(color, .1), s * .38)
    for i in range(3):
        stroke(a, [(x - s * .15, y + s * (.5 + i * .16)), (x + s * .12, y + s * (.53 + i * .16))], dark(color, .16), s * .035)
    _eyes(a, x, y - s * .02, s, ink, .42, .08)


def giraffe(a, x, y, s, neck=0, ink='#4a3024'):
    """neck: how far down it goes"""
    fur, spot = '#f5c95f', '#c47f35'
    if neck:
        poly(a, [(x - s * .36, y), (x + s * .36, y), (x + s * .56, y + neck), (x - s * .56, y + neck)], fur)
        n = int(neck / s * 2.2)
        for i in range(n):
            q = y + s * .85 + i * (neck - s * .8) / n
            for dx in ((-.22, .3) if i % 2 else (-.34, .12)):
                a.shape([polar(x + dx * s, q, k * 60, s * a.r.uniform(.12, .17)) for k in range(6)], spot)
    for side in (-1, 1):
        stroke(a, [(x + side * s * .26, y - s * .7), (x + side * s * .32, y - s * 1.2)], fur, s * .12)
        disc(a, x + side * s * .32, y - s * 1.24, s * .13, spot)
        a.leaf(x + side * s * .5, y - s * .5, -20 if side > 0 else 200, s * .74, fur, .5, 0, half=False)
    a.shape([(x - s * .6, y - s * .6), (x, y - s * .84), (x + s * .6, y - s * .6), (x + s * .6, y), (x + s * .5, y + s * .5), (x, y + s * .84), (x - s * .5, y + s * .5), (x - s * .6, y)], fur)
    a.shape([(x - s * .46, y + s * .36), (x, y + s * .18), (x + s * .46, y + s * .36), (x + s * .4, y + s * .74), (x, y + s * .9), (x - s * .4, y + s * .74)], '#fff0cf')
    for side in (-1, 1):
        disc(a, x + side * s * .14, y + s * .44, s * .04, ink)
    a.path('M%.1f %.1fq%.1f %.1f %.1f 0' % (x - s * .18, y + s * .62, s * .18, s * .13, s * .36), 'none', ink, s * .045)
    _eyes(a, x, y - s * .16, s, ink, .38, .08)
    for dx, dy in ((-.1, -.6), (.2, -.52), (-.34, -.48)):
        a.shape([polar(x + dx * s, y + dy * s, k * 60, s * .1) for k in range(6)], spot)


def cat(a, x, y, s, color='#f2a35a', ink='#33262b'):
    for side in (-1, 1):
        poly(a, [(x + side * s * .92, y - s * .2), (x + side * s * .84, y - s * 1.12), (x + side * s * .2, y - s * .72)], color)
        poly(a, [(x + side * s * .8, y - s * .4), (x + side * s * .76, y - s * .92), (x + side * s * .38, y - s * .68)], '#f4b9b2')
    disc(a, x, y, s, color, ry=s * .84)
    for t in (-.2, 0, .2):
        stroke(a, [(x + t * s, y - s * .78), (x + t * s * .8, y - s * .5)], dark(color, .25), s * .07)
    disc(a, x, y + s * .3, s * .4, light(color, .7), ry=s * .28)
    a.shape([(x - s * .09, y + s * .14), (x + s * .09, y + s * .14), (x, y + s * .25)], '#d9707a')
    _smile(a, x, y + s * .28, s, ink, .17)
    _eyes(a, x, y - s * .04, s, ink, .42, .1)
    for side in (-1, 1):
        for k in (-1, 1):
            stroke(a, [(x + side * s * .5, y + s * (.24 + k * .05)), (x + side * s * 1.1, y + s * (.2 + k * .13))], ink, s * .02)


def party_hat(a, x, y, s, color, dots_, ball_='#ffffff', turn=0):
    """x, y is the middle of its foot"""
    def draw():
        d = 'M-46 0L0 -120L46 0Q0 18 -46 0Z'
        a.path(d, color)
        clipped(a, d, lambda: [disc(a, px, py, 8, dots_) for px, py in ((-24, -10), (6, -14), (30, -12), (-10, -44), (16, -50), (0, -82), (-32, -36))])
        a.path(petal_path(0, -122, 8, 19, .16), ball_)
    at(a, x, y, draw, s / 100, turn)


# ---- little signs: x, y is the middle, s half of the height ----

def icon(a, kind, x, y, s, color, back=None):
    w = s * .2
    if kind == 'phone':
        a.path('M%.1f %.1fc%.1f %.1f %.1f %.1f %.1f %.1f' % (x - s * .55, y - s * .6, -s * .1, s * .9, s * .5, s * 1.3, s * 1.2, s * 1.15), 'none', color, w * 1.3)
        stroke(a, [(x - s * .62, y - s * .62), (x - s * .4, y - s * .26)], color, w * 2)
        stroke(a, [(x + s * .3, y + s * .4), (x + s * .66, y + s * .6)], color, w * 2)
    elif kind == 'mail':
        box(a, x - s * .9, y - s * .62, s * 1.8, s * 1.24, 'none', s * .12, color, w)
        stroke(a, [(x - s * .8, y - s * .5), (x, y + s * .14), (x + s * .8, y - s * .5)], color, w, soft=False)
    elif kind == 'pin':
        a.path('M%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fA%.1f %.1f 0 1 1 %.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fZ' % (
            x, y + s, x - s * .2, y + s * .5, x - s * .64, y + s * .2, x - s * .64, y - s * .34, s * .64, s * .64, x + s * .64, y - s * .34, x + s * .64, y + s * .2, x + s * .2, y + s * .5, x, y + s), color)
        disc(a, x, y - s * .34, s * .25, back or '#ffffff')
    elif kind == 'web':
        disc(a, x, y, s * .86, 'none', color, w * .8)
        disc(a, x, y, s * .38, 'none', color, w * .8, ry=s * .86)
        a.path('M%.1f %.1fH%.1f' % (x - s * .86, y, x + s * .86), 'none', color, w * .8)
    elif kind == 'bed':
        box(a, x - s * .95, y - s * .05, s * 1.9, s * .5, color, s * .1)
        box(a, x - s * .72, y - s * .5, s * .62, s * .36, color, s * .1)
        box(a, x + s * .1, y - s * .5, s * .62, s * .36, color, s * .1)
        a.path('M%.1f %.1fv%.1fM%.1f %.1fv%.1f' % (x - s * .8, y + s * .4, s * .3, x + s * .8, y + s * .4, s * .3), 'none', color, w)
    elif kind == 'bath':
        a.path('M%.1f %.1fH%.1fV%.1fa%.1f %.1f 0 0 1 -%.1f %.1fH%.1fa%.1f %.1f 0 0 1 -%.1f -%.1fZ' % (
            x - s, y, x + s, y + s * .2, s * .5, s * .5, s * .5, s * .5, x - s * .5, s * .5, s * .5, s * .5, s * .5), color)
        a.path('M%.1f %.1fV%.1fa%.1f %.1f 0 0 1 %.1f 0' % (x - s * .75, y, y - s * .6, s * .24, s * .24, s * .48), 'none', color, w)
    elif kind == 'car':
        a.shape([(x - s, y + s * .3), (x - s * .92, y - s * .06), (x - s * .5, y - s * .16), (x - s * .3, y - s * .56), (x + s * .36, y - s * .56), (x + s * .62, y - s * .14), (x + s * .96, y), (x + s, y + s * .3)], color)
        for q in (-.52, .52):
            disc(a, x + q * s, y + s * .36, s * .25, color, back or '#ffffff', w * .5)
    elif kind == 'area':
        box(a, x - s * .7, y - s * .7, s * 1.4, s * 1.4, 'none', 0, color, w)
        arrow(a, [(x - s * .3, y + s * .3), (x + s * .3, y - s * .3)], color, w * .8, s * .34)
    elif kind == 'check':
        stroke(a, [(x - s * .6, y), (x - s * .15, y + s * .5), (x + s * .7, y - s * .5)], color, w * 1.4, soft=False)
    elif kind == 'play':
        a.path('M%.1f %.1fL%.1f %.1fL%.1f %.1fZ' % (x - s * .45, y - s * .7, x + s * .75, y, x - s * .45, y + s * .7), color, color, w)
    elif kind == 'clock':
        disc(a, x, y, s * .84, 'none', color, w)
        stroke(a, [(x, y - s * .48), (x, y), (x + s * .34, y + s * .2)], color, w, soft=False)
