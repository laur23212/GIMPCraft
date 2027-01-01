# Draws flowers, leaves, frames and other decorations as SVG, for the design templates.
#
# All of it is drawn here, from curves: nothing is traced, copied or made by an image AI. Every
# plant is a little different each time, as if by hand, but the same seed gives the same drawing.
# What stationers do, and what this follows: few colors, thin stems, much air, and plants that
# grow from somewhere instead of lying around as clip art.
"""exports: Art, INK styles through the methods of Art, frames: wavy(), scallop(), notched(), rough_frame()
used_by: make-wedding-templates.py, make-social-templates.py
rules:   coordinates are pixels of the finished design, y goes down, angles are in degrees and 0 is to the
         right, -90 is up. Does not use GIMP.
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio templates | created
"""

import math
import random


def rgb(value):
    return tuple(int(value[i:i + 2], 16) for i in (1, 3, 5))


def mix(a, b, t):
    a, b = rgb(a), rgb(b)
    return '#%02x%02x%02x' % tuple(int(round(p + (q - p) * t)) for p, q in zip(a, b))


def light(color, t):
    return mix(color, '#ffffff', t)


def dark(color, t):
    return mix(color, '#1a1414', t)


def polar(x, y, angle, length):
    a = math.radians(angle)
    return x + math.cos(a) * length, y + math.sin(a) * length


def smooth(points, closed=False):
    """A soft curve through all of the points."""
    n = len(points)
    if n < 3 and not closed:
        return 'M%.1f %.1fL%.1f %.1f' % (*points[0], *points[-1])
    out = ['M%.1f %.1f' % points[0]]
    for i in range(n if closed else n - 1):
        p0 = points[(i - 1) % n] if closed or i > 0 else points[0]
        p1, p2 = points[i], points[(i + 1) % n]
        p3 = points[(i + 2) % n] if closed or i + 2 < n else points[-1]
        out.append('C%.1f %.1f %.1f %.1f %.1f %.1f' % (
            p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6,
            p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6, *p2))
    return ''.join(out) + ('Z' if closed else '')


def along(points, n):
    """n + 1 points on the soft curve, with the direction there."""
    dense = []
    count = len(points)
    for i in range(count - 1):
        p0, p1, p2, p3 = (points[max(0, i - 1)], points[i], points[i + 1], points[min(count - 1, i + 2)])
        for k in range(24):
            t = k / 24
            dense.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t +
                                      (3 * b - a - 3 * c + d) * t ** 3)
                               for a, b, c, d in zip(p0, p1, p2, p3)))
    dense.append(points[-1])
    lengths = [0.0]
    for a, b in zip(dense, dense[1:]):
        lengths.append(lengths[-1] + math.dist(a, b))
    out, j = [], 0
    for i in range(n + 1):
        target = lengths[-1] * i / n
        while j < len(dense) - 2 and lengths[j + 1] < target:
            j += 1
        span = lengths[j + 1] - lengths[j] or 1
        t = (target - lengths[j]) / span
        a, b = dense[j], dense[j + 1]
        out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t,
                    math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))))
    return out


class Art:
    # hand: how much the lines tremble, in pixels
    def __init__(self, width, height, seed=1, hand=2.0, grain=True):
        self.w, self.h, self.hand, self.grain = int(width), int(height), hand, grain
        self.r = random.Random(seed)
        self.parts, self.defs = [], []

    # ---- basics ----

    def add(self, text):
        self.parts.append(text)
        return self

    def path(self, d, fill='none', stroke=None, width=0, opacity=1.0, cap='round', dash=None):
        self.add('<path d="%s" fill="%s"%s%s%s/>' % (
            d, fill,
            ' stroke="%s" stroke-width="%.2f" stroke-linecap="%s" stroke-linejoin="round"' % (
                stroke, width, cap) if stroke else '',
            ' opacity="%.2f"' % opacity if opacity < 1 else '',
            ' stroke-dasharray="%s"' % dash if dash else ''))

    def shape(self, points, fill, **more):
        self.path(smooth(points, True), fill, **more)

    def dot(self, x, y, r, fill, opacity=1.0):
        n = 7
        turn = self.r.random() * 6
        self.shape([(x + math.cos(turn + i * 6.2832 / n) * r * self.r.uniform(.9, 1.1),
                     y + math.sin(turn + i * 6.2832 / n) * r * self.r.uniform(.9, 1.1)) for i in range(n)],
                   fill, opacity=opacity)

    def line(self, points, w0, w1, color, opacity=1.0, swell=0.0):
        """Like with a pen: thick at one end, thin at the other. swell: thicker in the middle."""
        n = max(6, 5 * len(points))
        left, right = [], []
        for i, (x, y, a) in enumerate(along(points, n)):
            t = i / n
            w = (w0 + (w1 - w0) * t + swell * math.sin(math.pi * t)) / 2 * self.r.uniform(.88, 1.12)
            left.append(polar(x, y, a - 90, w))
            right.append(polar(x, y, a + 90, w))
        self.shape(left + right[::-1], color, opacity=opacity)

    def group(self, inner, transform):
        """What inner draws, turned over or moved."""
        parts, self.parts = self.parts, []
        inner()
        parts.append('<g transform="%s">%s</g>' % (transform, ''.join(self.parts)))
        self.parts = parts

    def mirrored(self, inner):
        """Once on the left and once on the right."""
        inner()
        self.group(inner, 'translate(%d 0) scale(-1 1)' % self.w)

    # margin: around the page, what trembles needs something to take from there
    def svg(self, margin=0):
        filters = ''
        if self.hand:
            size = max(self.w, self.h)
            filters = ('<filter id="hand" x="-2%%" y="-2%%" width="104%%" height="104%%" '
                       'color-interpolation-filters="sRGB">'
                       '<feTurbulence type="fractalNoise" baseFrequency="%.5f" numOctaves="2" seed="%d" result="n"/>'
                       '<feDisplacementMap in="SourceGraphic" in2="n" scale="%.1f" xChannelSelector="R" '
                       'yChannelSelector="G"/></filter>' % (0.018 if size < 1600 else 0.012,
                                                            self.r.randrange(99), self.hand * 3))
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="%d %d %d %d"><defs>%s%s'
                '</defs><g%s>%s</g></svg>' % (
                    self.w + 2 * margin, self.h + 2 * margin, -margin, -margin,
                    self.w + 2 * margin, self.h + 2 * margin, filters, ''.join(self.defs),
                                              ' filter="url(#hand)"' if self.hand else '', ''.join(self.parts)))

    def save(self, path):
        with open(path, 'w') as f:
            f.write(self.svg())

    # ---- leaves ----

    def leaf(self, x, y, angle, length, color, width=0.32, bend=0.12, vein=None, ink=None, half=True):
        """ink: only the outline, in this color and with this width."""
        r = self.r
        width *= r.uniform(.85, 1.15) * length
        bend *= length * r.choice((-1, 1)) * r.uniform(.4, 1.2)
        spine = []
        for t in (0, .25, .5, .75, 1):
            px, py = polar(x, y, angle, length * t)
            spine.append(polar(px, py, angle + 90, bend * math.sin(math.pi * t)))
        profile = (0, .78, 1, .62, 0)
        left = [polar(*spine[i], angle - 90, width / 2 * profile[i] * r.uniform(.92, 1.08)) for i in range(5)]
        right = [polar(*spine[i], angle + 90, width / 2 * profile[i] * r.uniform(.92, 1.08)) for i in range(5)]
        outline = left[:4] + [spine[4]] + right[3:0:-1]
        if ink:
            self.path(smooth(outline, True), color or 'none', ink[0], ink[1])
            self.line(spine[:4], ink[1], ink[1] * .4, ink[0])
            return
        self.shape(outline, color)
        if half and length > 26:
            self.shape(spine[:1] + right[1:4] + [spine[4]] + spine[3:0:-1], dark(color, .13), opacity=.75)
        if vein or length > 40:
            self.line([spine[0], spine[2], spine[3]], max(1.2, length * .02), .6, vein or light(color, .38),
                      opacity=.8)

    def sprig(self, points, color, leaf=70, count=9, width=0.32, spread=48, stem=None, thick=5, tip=True,
              shrink=.55, pairs=False, ink=None, start=.12, bend=.12):
        """A stem with leaves, from its foot to its tip."""
        stem = stem or dark(color, .12)
        self.line(points, thick, thick * .35, ink[0] if ink else stem)
        spots = along(points, 100)
        for i in range(count):
            t = start + (1 - start) * (i + .3) / count
            x, y, a = spots[min(100, int(t * 100))]
            size = leaf * (1 - (1 - shrink) * t) * self.r.uniform(.86, 1.12)
            tone = mix(color, self.r.choice((light(color, .22), dark(color, .16))), self.r.random() * .8)
            for side in ((-1, 1) if pairs else ((-1,) if i % 2 else (1,))):
                self.leaf(x, y, a + side * spread * self.r.uniform(.8, 1.2), size, None if ink else tone, width,
                          bend, ink=ink)
        if tip:
            x, y, a = spots[100]
            self.leaf(x, y, a, leaf * shrink, None if ink else color, width, bend, ink=ink)

    def eucalyptus(self, points, color, size=60, count=8, stem='#9a8f7d', thick=5):
        self.line(points, thick, thick * .4, stem)
        spots = along(points, 100)
        for i in range(count):
            t = .1 + .9 * i / (count - 1)
            x, y, a = spots[int(t * 100)]
            s = size * (1 - .5 * t) * self.r.uniform(.9, 1.1)
            tone = mix(color, self.r.choice((light(color, .3), dark(color, .12))), self.r.random() * .8)
            for side in (-1, 1):
                b = a + side * self.r.uniform(48, 74)
                cx, cy = polar(x, y, b, s * .55)
                pts = [polar(cx, cy, b + k * 45, s * (.52 if k % 4 else .56) * self.r.uniform(.93, 1.07) *
                             (.9 if k in (2, 6) else 1)) for k in range(8)]
                self.shape(pts, tone)
                self.line([(x, y), polar(cx, cy, b, s * .3)], 2.4, .8, light(tone, .4), opacity=.8)

    def olive(self, points, color, fruit, leaf=80, count=9, thick=5, ink=None):
        spots = along(points, 100)
        for i in range(1, count, 2):
            x, y, a = spots[int((.12 + .8 * i / count) * 100)]
            side = self.r.choice((-1, 1))
            fx, fy = polar(x, y, a + side * 70, leaf * .42)
            self.line([(x, y), (fx, fy)], 2.5, 2, ink[0] if ink else dark(color, .1))
            pts = [(fx + math.cos(k * .785) * leaf * .14 * self.r.uniform(.95, 1.05),
                    fy + math.sin(k * .785) * leaf * .19) for k in range(8)]
            if ink:
                self.path(smooth(pts, True), 'none', ink[0], ink[1])
            else:
                self.shape(pts, fruit)
                self.dot(fx - leaf * .04, fy - leaf * .07, leaf * .03, light(fruit, .5), .8)
        self.sprig(points, color, leaf, count, .17, 34, thick=thick, pairs=True, shrink=.7, ink=ink, bend=.06)

    def fern(self, points, color, size=70, count=16, thick=4):
        self.line(points, thick, 1, dark(color, .12))
        spots = along(points, 100)
        for i in range(count):
            t = .1 + .9 * i / count
            x, y, a = spots[int(t * 100)]
            s = size * math.sin(math.pi * (.22 + .74 * t)) + 6
            for side in (-1, 1):
                self.leaf(x, y, a + side * 58, s, color if i % 3 else light(color, .1), .2, .1, half=False)

    def grass(self, points, color, count=11, size=26, thick=3):
        """An ear of a wild grass."""
        self.line(points, thick, 1.2, color)
        spots = along(points, 100)
        for i in range(count):
            x, y, a = spots[int(55 + 45 * i / count)]
            for side in (-1, 1):
                self.leaf(x, y, a + side * 24, size * (1 - .4 * i / count), color, .26, .05, half=False)

    # ---- flowers ----

    def petals(self, x, y, n, inner, outer, width, color, turn=0, notch=.0, squash=1.0, tilt=0, line=None,
               vary=.09):
        """Around the middle. squash, tilt: seen from the side."""
        for i in range(n):
            a = turn + i * 360 / n + self.r.uniform(-5, 5)
            size = outer * self.r.uniform(1 - vary, 1 + vary)
            w = width * size
            tone = mix(color, self.r.choice((light(color, .24), dark(color, .10))), self.r.random() * .75)
            pts = [polar(0, 0, a, inner), polar(*polar(0, 0, a, size * .45), a - 90, w * .40),
                   polar(*polar(0, 0, a, size * .82), a - 90, w * .5),
                   polar(*polar(0, 0, a, size), a - 90, w * .22),
                   polar(0, 0, a, size * (1 - notch)),
                   polar(*polar(0, 0, a, size * .98), a + 90, w * .24),
                   polar(*polar(0, 0, a, size * .8), a + 90, w * .5),
                   polar(*polar(0, 0, a, size * .45), a + 90, w * .38)]
            pts = [self._tilt(px, py, squash, tilt, x, y) for px, py in pts]
            self.shape(pts, tone)
            if line:
                for off in (-14, 0, 14):
                    self.line([self._tilt(*polar(0, 0, a + off * .3, inner + size * .12), squash, tilt, x, y),
                               self._tilt(*polar(0, 0, a + off * .7, size * self.r.uniform(.55, .74)), squash, tilt, x, y)],
                              max(1.2, size * .022), .5, line, opacity=.55)

    @staticmethod
    def _tilt(px, py, squash, tilt, x, y):
        py *= squash
        a = math.radians(tilt)
        return x + px * math.cos(a) - py * math.sin(a), y + px * math.sin(a) + py * math.cos(a)

    def middle(self, x, y, size, seed_color, dust, squash=1.0, tilt=0, rays=16):
        """The dark button with its ring of stamens."""
        for i in range(rays):
            a = i * 360 / rays + self.r.uniform(-8, 8)
            far = size * self.r.uniform(1.5, 2.1)
            p = self._tilt(*polar(0, 0, a, size * .7), squash, tilt, x, y)
            q = self._tilt(*polar(0, 0, a, far), squash, tilt, x, y)
            self.line([p, q], max(1, size * .08), max(.8, size * .06), dust)
            self.dot(*q, max(1.6, size * .15), dust)
        self.shape([self._tilt(*polar(0, 0, k * 45, size * self.r.uniform(.92, 1.06)), squash, tilt, x, y)
                    for k in range(8)], seed_color)
        for i in range(7):
            p = self._tilt(*polar(0, 0, self.r.uniform(0, 360), size * self.r.uniform(.1, .7)), squash, tilt, x, y)
            self.dot(*p, size * .09, light(seed_color, .35), .8)

    def anemone(self, x, y, size, color, heart='#2c2a3a', dust=None, squash=.9, tilt=0):
        turn = self.r.uniform(0, 60)
        self.petals(x, y, 6, 0, size, 1.02, dark(color, .06), turn + 30, .05, squash, tilt)
        self.petals(x, y, 6, 0, size * .86, .98, light(color, .12), turn, .06, squash, tilt, dark(color, .22))
        self.middle(x, y, size * .17, heart, dust or heart, squash, tilt)

    def cosmos(self, x, y, size, color, heart='#e2b04a', squash=.8, tilt=0):
        self.petals(x, y, 8, size * .1, size, .52, color, self.r.uniform(0, 45), .1, squash, tilt, dark(color, .2))
        for i in range(16):
            p = self._tilt(*polar(0, 0, i * 22.5, size * self.r.uniform(.05, .19)), squash, tilt, x, y)
            self.dot(*p, size * .045, mix(heart, dark(heart, .3), self.r.random()))

    def daisy(self, x, y, size, color='#fffdf7', heart='#e6b23c', squash=.8, tilt=0):
        self.petals(x, y, 15, size * .16, size, .26, color, self.r.uniform(0, 24), 0, squash, tilt, dark(color, .15))
        self.shape([self._tilt(*polar(0, 0, k * 45, size * .24), squash, tilt, x, y) for k in range(8)], heart)
        self.shape([self._tilt(*polar(size * .03, size * .05, k * 45, size * .15), squash, tilt, x, y)
                    for k in range(8)], dark(heart, .16), opacity=.6)

    def rose(self, x, y, size, color, squash=.94, tilt=0):
        """A garden rose or a peony: large petals outside, a tight spiral inside."""
        deep = dark(color, .28)
        self.petals(x, y, 7, 0, size, .98, dark(color, .10), self.r.uniform(0, 50), .02, squash, tilt)
        self.petals(x, y, 6, 0, size * .82, 1.0, color, self.r.uniform(0, 50), .03, squash, tilt)
        self.petals(x, y, 5, 0, size * .62, 1.02, light(color, .16), self.r.uniform(0, 50), .02, squash, tilt)
        self.shape([self._tilt(*polar(0, 0, k * 45, size * .43), squash, tilt, x, y) for k in range(8)],
                   mix(color, deep, .22))
        turn = self.r.uniform(0, 360)
        for ring, (radius, tone) in enumerate(((.42, .34), (.33, .05), (.25, .3), (.17, 0), (.1, .3))):
            for i in range(3 if radius > .15 else 2):
                a = turn + ring * 47 + i * (120 if radius > .15 else 180)
                reach = 74
                outer = [self._tilt(*polar(0, 0, a + d, size * radius * (1 - .1 * abs(d) / reach)), squash, tilt, x, y)
                         for d in (-reach, -reach / 2, 0, reach / 2, reach)]
                inner = [self._tilt(*polar(0, 0, a + d, size * radius * .62), squash, tilt, x, y)
                         for d in (reach * .72, 0, -reach * .72)]
                self.shape(outer + inner, light(color, .1 + tone) if ring % 2 == 0 else mix(color, deep, .30))

    def ranunculus(self, x, y, size, color, heart='#7f8f4e', squash=.95, tilt=0):
        """Many thin rings of petals."""
        deep = dark(color, .22)
        n = 7
        self.shape([self._tilt(*polar(0, 0, k * 45, size * .6), squash, tilt, x, y) for k in range(8)], deep)
        for ring in range(n):
            radius = size * (1 - ring * .125)
            count = 7 - ring // 2
            turn = self.r.uniform(0, 90)
            tone = mix(light(color, .26), deep, (ring % 2) * .28 + ring / n * .42)
            for i in range(count):
                a = turn + i * 360 / count
                reach = 360 / count * .62
                pts = [self._tilt(*polar(0, 0, a + d, radius * self.r.uniform(.96, 1.03) * (1 - .05 * abs(d) / reach)),
                                  squash, tilt, x, y) for d in (-reach, -reach / 2, 0, reach / 2, reach)]
                pts.append(self._tilt(*polar(0, 0, a, radius * .5), squash, tilt, x, y))
                self.shape(pts, mix(tone, self.r.choice((light(tone, .15), tone)), self.r.random()))
                self.line(pts[:5], .8, .8, deep, opacity=.35, swell=max(1, size * .012))
        self.dot(x, y, size * .13, heart)
        self.dot(x, y, size * .06, dark(heart, .3))

    def poppy(self, x, y, size, color, angle=-90, heart='#33303c'):
        """From the side, open to where angle points."""
        for spread, tone, reach in ((0, dark(color, .18), 1.0), (-34, color, .96), (34, light(color, .08), .96)):
            a = angle + spread
            w = size * .62
            base = (x, y)
            pts = [base, polar(*polar(x, y, a, size * .35 * reach), a - 90, w * .74),
                   polar(*polar(x, y, a, size * .86 * reach), a - 90, w * .72),
                   polar(*polar(x, y, a, size * 1.02 * reach), a - 90, w * .25),
                   polar(*polar(x, y, a, size * .94 * reach), a + 90, w * .1),
                   polar(*polar(x, y, a, size * 1.0 * reach), a + 90, w * .42),
                   polar(*polar(x, y, a, size * .78 * reach), a + 90, w * .76),
                   polar(*polar(x, y, a, size * .3 * reach), a + 90, w * .66)]
            self.shape(pts, tone)
            for off in (-22, -8, 8, 22):
                self.line([polar(x, y, a + off * .5, size * .2), polar(x, y, a + off, size * .72)],
                          max(1.2, size * .02), .6, dark(color, .3), opacity=.45)

    def bud(self, x, y, size, color, angle, green):
        self.shape([(x, y), polar(*polar(x, y, angle, size * .5), angle - 90, size * .3),
                    polar(x, y, angle, size), polar(*polar(x, y, angle, size * .5), angle + 90, size * .3)], color)
        self.shape([(x, y), polar(*polar(x, y, angle, size * .5), angle + 90, size * .3),
                    polar(x, y, angle, size), polar(x, y, angle, size * .4)], dark(color, .14), opacity=.7)
        for side in (-26, 0, 26):
            self.leaf(x, y, angle + side, size * .52, green, .3, .03, half=False)

    def cornflower(self, x, y, size, color, angle=-90, green='#7c8f63'):
        for i in range(11):
            a = angle + (i - 5) * 15 + self.r.uniform(-4, 4)
            far = size * self.r.uniform(.8, 1.06) * (1 - .012 * abs(i - 5) ** 2)
            w = size * .13
            tone = mix(color, self.r.choice((light(color, .3), dark(color, .2))), self.r.random() * .8)
            b = polar(x, y, a, size * .16)
            self.shape([b, polar(*polar(x, y, a, far * .6), a - 90, w * .5), polar(x, y, a - 9, far),
                        polar(x, y, a - 3, far * .84), polar(x, y, a, far * 1.05), polar(x, y, a + 3, far * .84),
                        polar(x, y, a + 9, far), polar(*polar(x, y, a, far * .6), a + 90, w * .5)], tone)
        for i in range(6):
            a = angle + self.r.uniform(-36, 36)
            self.line([polar(x, y, a, size * .2), polar(x, y, a, size * self.r.uniform(.45, .62))], 2.2, 2.6,
                      dark(color, .42))
        hx, hy = polar(x, y, angle, -size * .1)
        self.shape([polar(hx, hy, angle + 180, size * .2), polar(hx, hy, angle + 118, size * .24),
                    polar(hx, hy, angle + 40, size * .26), polar(hx, hy, angle - 40, size * .26),
                    polar(hx, hy, angle - 118, size * .24)], green)
        for i in range(3):
            for k in (-1, 0, 1):
                px, py = polar(*polar(hx, hy, angle, size * (.12 - .12 * i)), angle + 90, k * size * .12)
                self.dot(px, py, size * .035, dark(green, .28), .7)

    def spike(self, points, color, green, count=22, size=24, thick=4):
        """Lavender, delphinium, foxglove: small flowers up the stem."""
        self.line(points, thick, 1.4, green)
        spots = along(points, 100)
        for i in range(count):
            t = .38 + .62 * i / count
            x, y, a = spots[int(t * 100)]
            s = size * (1.15 - .75 * (t - .38) / .62)
            for side in (-1, 1, 0) if i % 2 else (-1, 1):
                bx, by = polar(x, y, a + side * 80, s * .55 * abs(side))
                b = a + side * self.r.uniform(30, 55)
                tone = mix(color, self.r.choice((light(color, .35), dark(color, .2))), self.r.random() * .8)
                self.shape([(bx, by), polar(*polar(bx, by, b, s * .5), b - 90, s * .3), polar(bx, by, b, s),
                            polar(*polar(bx, by, b, s * .5), b + 90, s * .3)], tone)

    def berries(self, points, color, green, count=9, size=11, thick=3.5, leaf=0):
        self.line(points, thick, 1.4, green)
        spots = along(points, 100)
        for i in range(count):
            t = .3 + .7 * i / (count - 1)
            x, y, a = spots[int(t * 100)]
            b = a + (1 if i % 2 else -1) * self.r.uniform(30, 55) * (0 if i == count - 1 else 1)
            far = size * self.r.uniform(2.2, 3.6)
            if leaf and i % 3 == 0:
                self.leaf(x, y, b + 20, leaf, green, .32)
            self.line([(x, y), polar(x, y, b, far)], 2, 1.4, green)
            p = polar(x, y, b, far + size * .6)
            self.dot(*p, size * self.r.uniform(.85, 1.1), color)
            self.dot(p[0] - size * .28, p[1] - size * .32, size * .22, light(color, .6), .8)

    def stem(self, x0, y0, x1, y1, bend=0.0, color='#7c8f63', w0=6, w1=3):
        """Returns the points, and the direction at the end."""
        mx, my = (x0 + x1) / 2, (y0 + y1) / 2
        a = math.degrees(math.atan2(y1 - y0, x1 - x0))
        length = math.dist((x0, y0), (x1, y1))
        points = [(x0, y0), polar(*polar(mx, my, a + 90, bend * length), a, -length * .02), (x1, y1)]
        if color:
            self.line(points, w0, w1, color)
        return points, along(points, 40)[-1][2]

    # ---- flowers with a pen ----

    def ink_flower(self, x, y, size, ink, w, fill=None, squash=.85, tilt=0, petals=5):
        """An open flower in a few lines. fill: a loose spot of color, a little beside the lines."""
        turn = self.r.uniform(0, 70)
        if fill:
            pts = [self._tilt(*polar(0, 0, k * 40, size * self.r.uniform(.72, .98)), squash, tilt,
                              x + size * .09, y + size * .07) for k in range(9)]
            self.shape(pts, fill)
        for i in range(petals):
            a = turn + i * 360 / petals
            half = 180 / petals * 1.12
            far = size * self.r.uniform(.92, 1.08)
            pts = [polar(0, 0, a - half * .55, size * .2), polar(0, 0, a - half * .95, far * .7),
                   polar(0, 0, a - half * .45, far * 1.0), polar(0, 0, a + self.r.uniform(-4, 4), far * .93),
                   polar(0, 0, a + half * .5, far * 1.02), polar(0, 0, a + half * .95, far * .68),
                   polar(0, 0, a + half * .5, size * .22)]
            self.line([self._tilt(px, py, squash, tilt, x, y) for px, py in pts], w * .7, w * .7, ink, swell=w * .6)
            for off in (-.2, .15):
                self.line([self._tilt(*polar(0, 0, a + off * half, size * .32), squash, tilt, x, y),
                           self._tilt(*polar(0, 0, a + off * half * 1.3, size * self.r.uniform(.5, .66)), squash, tilt, x, y)],
                          w * .6, w * .3, ink)
        for i in range(11):
            a = i * 33 + self.r.uniform(-8, 8)
            q = self._tilt(*polar(0, 0, a, size * self.r.uniform(.14, .24)), squash, tilt, x, y)
            self.dot(*q, w * .75, ink)

    def ink_tulip(self, x, y, size, ink, w, fill=None, angle=-90):
        def at(u, v):
            return polar(*polar(x, y, angle, u * size), angle + 90, v * size)
        if fill:
            self.shape([at(.02, .1), at(.3, .42), at(.75, .44), at(1.0, .3), at(.84, .1), at(1.0, -.14), at(.7, -.3),
                        at(.3, -.26)], fill)
        self.line([at(0, 0), at(.25, -.34), at(.66, -.36), at(1.0, -.2), at(.78, -.05)], w * .8, w * .6, ink, swell=w * .6)
        self.line([at(0, 0), at(.25, .34), at(.66, .37), at(1.0, .24), at(.78, .06)], w * .8, w * .6, ink, swell=w * .6)
        self.line([at(.72, -.2), at(.98, -.06), at(1.06, .02), at(.94, .12), at(.7, .2)], w * .6, w * .6, ink, swell=w * .4)
        self.line([at(.72, -.2), at(.4, -.17), at(.12, 0)], w * .6, w * .3, ink)
        self.line([at(.7, .2), at(.42, .19), at(.2, .06)], w * .6, w * .3, ink)

    def ink_leaf(self, x, y, angle, length, ink, w, fill=None, width=.36):
        if fill:
            fx, fy = x + length * .03, y + length * .03
            self.leaf(fx, fy, angle, length, fill, width, .08, half=False, vein=fill)
        self.leaf(x, y, angle, length, None, width, .08, ink=(ink, w))

    # ---- other things ----

    def bow(self, x, y, size, color, tails=1.0, ink=None):
        """A ribbon with two loops and two long tails. ink: only drawn with a pen."""
        def band(points, w0, w1, tone):
            n = 26
            up, down = [], []
            for i, (px, py, a) in enumerate(along(points, n)):
                t = i / n
                w = (w0 + (w1 - w0) * t) * (1 + .12 * math.sin(t * 9))
                up.append(polar(px, py, a - 90, w / 2))
                down.append(polar(px, py, a + 90, w / 2))
            if ink:
                self.path(smooth(up + down[::-1], True), ink[2] if len(ink) > 2 else 'none', ink[0], ink[1])
            else:
                self.shape(up + down[::-1], tone)
        s = size
        for side in (-1, 1):
            long = tails * s * (1.5 if side < 0 else 1.32)
            band([(x, y), (x + side * s * .22, y + long * .3), (x + side * s * .1, y + long * .62),
                  (x + side * s * .4, y + long)], s * .07, s * .17, dark(color, .1))
        for side in (-1, 1):
            band([(x, y), (x + side * s * .5, y + s * .3), (x + side * s * .98, y + s * .12), (x + side * s * .8, y - s * .28)],
                 s * .1, s * .23, dark(color, .2))
            band([(x + side * s * .8, y - s * .28), (x + side * s * .62, y - s * .42), (x + side * s * .3, y - s * .22), (x, y)],
                 s * .23, s * .11, light(color, .1))
        pts = [(x - s * .1, y - s * .1), (x, y - s * .125), (x + s * .1, y - s * .1), (x + s * .12, y + s * .02),
               (x + s * .09, y + s * .12), (x, y + s * .14), (x - s * .09, y + s * .12), (x - s * .12, y + s * .02)]
        if ink:
            self.path(smooth(pts, True), ink[2] if len(ink) > 2 else 'none', ink[0], ink[1])
        else:
            self.shape(pts, color)
            self.line([(x - s * .04, y - s * .08), (x - s * .02, y + s * .1)], 2.4, 1, dark(color, .3))
            self.line([(x + s * .05, y - s * .08), (x + s * .04, y + s * .1)], 2.4, 1, dark(color, .3))

    def coupe(self, x, y, size, ink, w, wine=None):
        """A champagne glass. x, y is the middle of its foot."""
        s = size
        if wine:
            self.shape([(x - s * .33, y - s * .84), (x + s * .35, y - s * .84), (x + s * .24, y - s * .66),
                        (x, y - s * .58), (x - s * .22, y - s * .66)], wine)
        self.line([(x - s * .4, y - s), (x - s * .36, y - s * .78), (x - s * .2, y - s * .62), (x, y - s * .56),
                   (x + s * .2, y - s * .62), (x + s * .36, y - s * .78), (x + s * .4, y - s)], w, w, ink)
        self.path('M%.1f %.1fa%.1f %.1f 0 1 0 %.1f 0a%.1f %.1f 0 1 0 -%.1f 0' % (
            x - s * .4, y - s, s * .4, s * .055, s * .8, s * .4, s * .055, s * .8), 'none', ink, w * .8)
        self.line([(x, y - s * .56), (x + 1, y - s * .3), (x, y - s * .04)], w * 1.2, w * 1.1, ink)
        self.path('M%.1f %.1fa%.1f %.1f 0 1 0 %.1f 0a%.1f %.1f 0 1 0 -%.1f 0' % (
            x - s * .24, y, s * .24, s * .045, s * .48, s * .24, s * .045, s * .48), 'none', ink, w * .9)
        for i in range(5):
            self.dot(x + self.r.uniform(-.2, .2) * s, y - s * self.r.uniform(.68, .8), w * .8, ink)

    def dove(self, x, y, size, ink, w, fill=None, flip=1):
        """It flies to the left. x, y: the middle of its body, size: a little less than its length"""
        def at(u, v):
            return x + flip * u * size, y + v * size

        def feather(u, v, angle, length, width):
            a = math.radians(angle)
            c, s = math.cos(a), math.sin(a)
            self.path(smooth([at(u + length * p * c - width * q * s, v + length * p * s + width * q * c)
                              for p, q in ((0, 0), (.4, -.42), (.8, -.48), (1, 0), (.8, .48), (.4, .42))], True),
                      fill or 'none', ink, w * .8)
        for i in range(5):                                      # the wing behind
            feather(-.24 - .01 * i, -.1 - .1 * i, -46 - 15 * i, .5 + .05 * i, .2)
        for angle in (34, -2, 25, 7, 16):                       # tail
            feather(.42, .11, angle, .46, .15)
        self.path(smooth([at(-.62, -.1), at(-.56, -.2), at(-.44, -.21), at(-.3, -.11), at(.05, -.03), at(.44, .06), at(.5, .15),
                          at(.2, .25), at(-.12, .25), at(-.38, .12), at(-.52, -.03)], True), fill or 'none', ink, w)
        for i in range(7):                                      # the wing in front, and its short feathers
            feather(.06 - .045 * i, .06 - .1 * i, 4 - 12.5 * i, .58 + .03 * i, .2)
        for i in range(6):
            feather(.02 - .045 * i, .05 - .1 * i, 2 - 12.5 * i, .28, .17)
        self.line([at(-.61, -.13), at(-.7, -.085), at(-.6, -.06)], w * .9, w * .8, ink)
        self.dot(*at(-.5, -.12), w * .95, ink)

    def candle(self, x, y, width, height, color, flame='#f2b34a', drip=True):
        self.path('M%.1f %.1fL%.1f %.1fL%.1f %.1fL%.1f %.1fZ' % (
            x - width / 2, y, x - width / 2 * .92, y - height, x + width / 2 * .92, y - height, x + width / 2, y), color)
        self.path('M%.1f %.1fL%.1f %.1fL%.1f %.1fL%.1f %.1fZ' % (
            x + width * .18, y, x + width * .17, y - height, x + width / 2 * .92, y - height, x + width / 2, y),
            dark(color, .12), opacity=.7)
        self.line([(x, y - height), (x + 1, y - height - width * .4)], 3, 2, '#4a4038')
        fy = y - height - width * .3
        self.shape([(x, fy), (x - width * .28, fy - width * .5), (x - width * .04, fy - width * 1.35),
                    (x + width * .26, fy - width * .55)], flame)
        self.shape([(x, fy), (x - width * .13, fy - width * .34), (x, fy - width * .74), (x + width * .13, fy - width * .36)],
                   light(flame, .6))

    def lemon(self, x, y, size, color='#f0c541', angle=20, slice_=False):
        if slice_:
            self.shape([polar(x, y, k * 45, size * .5) for k in range(8)], dark(color, .04))
            self.shape([polar(x, y, k * 45, size * .44) for k in range(8)], '#fff8dc')
            for k in range(8):
                a = k * 45 + 10
                self.shape([polar(x, y, a, size * .07), polar(x, y, a - 15, size * .36), polar(x, y, a, size * .39),
                            polar(x, y, a + 15, size * .36)], light(color, .12))
            return
        def at(u, v):
            return polar(*polar(x, y, angle, u * size), angle + 90, v * size)
        self.shape([at(-.62, 0), at(-.46, -.13), at(-.3, -.33), at(.05, -.4), at(.36, -.28), at(.5, -.1), at(.64, 0),
                    at(.5, .12), at(.34, .3), at(0, .4), at(-.32, .31), at(-.48, .12)], color)
        self.shape([at(-.4, .16), at(0, .28), at(.36, .16), at(.5, .06), at(.34, .3), at(0, .4), at(-.32, .31)],
                   dark(color, .14), opacity=.7)
        self.line([at(-.26, -.2), at(-.02, -.28), at(.18, -.24)], size * .03, size * .02, light(color, .65), opacity=.9)
        for i in range(12):
            self.dot(*at(self.r.uniform(-.35, .35), self.r.uniform(-.22, .24)), size * .012, dark(color, .22), .7)


# ---- borders: the points of a closed line ----

def wavy(x, y, w, h, amplitude, length):
    """A ribbon of even waves around a rectangle, with a crest at each corner."""
    out = []
    nx, ny = max(2, int(round(w / length))), max(2, int(round(h / length)))
    corners = ((x, y, 1, 0, nx, w), (x + w, y, 0, 1, ny, h), (x + w, y + h, -1, 0, nx, w), (x, y + h, 0, -1, ny, h))
    for cx, cy, dx, dy, n, size in corners:
        # to the outside is to the left of the way
        ox, oy = dy, -dx
        px, py = -dx + ox, -dy + oy
        out.append((cx + px * amplitude * .8, cy + py * amplitude * .8))
        for i in range(2, 8 * n - 1):
            d = amplitude * math.cos(2 * math.pi * i / 8)
            t = size * i / (8 * n)
            out.append((cx + dx * t + ox * d, cy + dy * t + oy * d))
    return smooth(out, True)


def scallop(x, y, w, h, size):
    """Half circles that look outside."""
    nx, ny = max(2, int(round(w / size))), max(2, int(round(h / size)))
    sx, sy = w / nx, h / ny
    d = ['M%.1f %.1f' % (x, y)]
    for i in range(nx):
        d.append('A%.1f %.1f 0 0 1 %.1f %.1f' % (sx / 2, sx / 2, x + sx * (i + 1), y))
    for i in range(ny):
        d.append('A%.1f %.1f 0 0 1 %.1f %.1f' % (sy / 2, sy / 2, x + w, y + sy * (i + 1)))
    for i in range(nx):
        d.append('A%.1f %.1f 0 0 1 %.1f %.1f' % (sx / 2, sx / 2, x + w - sx * (i + 1), y + h))
    for i in range(ny):
        d.append('A%.1f %.1f 0 0 1 %.1f %.1f' % (sy / 2, sy / 2, x, y + h - sy * (i + 1)))
    return ''.join(d) + 'Z'


def notched(x, y, w, h, r):
    """The corners are cut out round, like on an old ticket."""
    return ('M%.1f %.1fH%.1fA%.1f %.1f 0 0 0 %.1f %.1fV%.1fA%.1f %.1f 0 0 0 %.1f %.1fH%.1fA%.1f %.1f 0 0 0 %.1f %.1fV%.1f'
            'A%.1f %.1f 0 0 0 %.1f %.1fZ' % (x + r, y, x + w - r, r, r, x + w, y + r, y + h - r, r, r, x + w - r, y + h,
                                             x + r, r, r, x, y + h - r, y + r, r, r, x + r, y))


def arch(x, y, w, h):
    """A door with a round top."""
    r = w / 2
    return 'M%.1f %.1fV%.1fA%.1f %.1f 0 0 1 %.1f %.1fV%.1fZ' % (x, y + h, y + r, r, r, x + w, y + r, y + h)


def rough_frame(art, x, y, w, h, color, width):
    """Four strokes with a pen, that cross at the corners."""
    o = width * 1.6
    j = lambda: art.r.uniform(-1, 1) * width * .5
    for a, b in (((x - o, y), (x + w + o, y)), ((x + w, y - o), (x + w, y + h + o)),
                 ((x + w + o, y + h), (x - o, y + h)), ((x, y + h + o), (x, y - o))):
        points = [(a[0] + (b[0] - a[0]) * t + j(), a[1] + (b[1] - a[1]) * t + j()) for t in (0, .2, .4, .6, .8, 1)]
        art.line(points, width, width * .85, color)
