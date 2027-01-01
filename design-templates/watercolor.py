# A small watercolor painter: washes with soft volume, a darker wet edge, paper grain and pencil lines.
#
# Nothing is traced, copied or made by an image AI: every form is a curve written here or in paint-*.py, and the
# paint is arithmetic on its mask.
"""exports: Paint, blob, petal, ring, spline
used_by: paint-pictures.py
related: botanica.py draws the same kind of things flat. more-page.py places the finished pictures: Board.place()
rules:   no GIMP in here, only numpy, Pillow and cairo. Coordinates are pixels of the picture, y goes down.
         The same seed gives the same picture.
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | watercolor templates | created
"""

import math
import random

import cairo
import numpy as np
from PIL import Image, ImageFilter

from botanica import dark, light, mix, polar, rgb


def spline(points, closed=True, n=14, tension=.5):
    """Catmull-Rom through the points, as many small steps."""
    p = [tuple(map(float, q)) for q in points]
    m = len(p)
    out = []
    for i in range(m if closed else m - 1):
        if closed:
            a, b, c, d = p[i - 1], p[i], p[(i + 1) % m], p[(i + 2) % m]
        else:
            a, b, c, d = p[max(0, i - 1)], p[i], p[i + 1], p[min(m - 1, i + 2)]
        for k in range(n):
            t = k / n
            h1, h2 = 2 * t ** 3 - 3 * t ** 2 + 1, -2 * t ** 3 + 3 * t ** 2
            h3, h4 = t ** 3 - 2 * t ** 2 + t, t ** 3 - t ** 2
            out.append(tuple(h1 * b[j] + h2 * c[j] + tension * (h3 * (c[j] - a[j]) + h4 * (d[j] - b[j])) for j in (0, 1)))
    if not closed:
        out.append(p[-1])
    return out


def ring(x, y, rx, ry=None, turn=0, n=40):
    ry = rx if ry is None else ry
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    return [(x + rx * math.cos(i * 2 * math.pi / n) * c - ry * math.sin(i * 2 * math.pi / n) * s,
             y + rx * math.cos(i * 2 * math.pi / n) * s + ry * math.sin(i * 2 * math.pi / n) * c) for i in range(n)]


def blob(r, x, y, rx, ry=None, rough=.1, n=9, turn=0):
    ry = rx if ry is None else ry
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    out = []
    for i in range(n):
        k = r.uniform(1 - rough, 1 + rough)
        u, v = rx * k * math.cos(i * 2 * math.pi / n), ry * k * math.sin(i * 2 * math.pi / n)
        out.append((x + u * c - v * s, y + u * s + v * c))
    return spline(out)


def petal(x, y, angle, length, width, tip=.0, notch=0.0, bend=0.0):
    """From x, y outwards. tip: 0 is round, 1 is pointed. notch: how deep the middle of the end goes in."""
    def at(u, v):
        bx = bend * length * u * u
        px, py = polar(x, y, angle, length * u)
        return polar(px, py, angle + 90, width * v + bx)
    e = .5 - .42 * tip
    p = [at(0, 0), at(.28, .28 + .04 * tip), at(.62, .5), at(.88, e * .84), at(1, .13 * (1 - tip)), at(1 - notch, 0),
         at(1, -.13 * (1 - tip)), at(.88, -e * .84), at(.62, -.5), at(.28, -.28 - .04 * tip)]
    return spline(p)


class Paint:
    """Transparent paper. Everything is drawn twice as large and made smaller at the end."""

    # margin: room around the page, so that nothing is cut off there. The corner of the page stays at 0, 0
    def __init__(self, w, h, seed=1, over=2, light_from=(-.55, -.75), margin=0):
        self.w, self.h, self.k, self.m = int(w), int(h), over, margin
        self.W, self.H = (self.w + 2 * margin) * over, (self.h + 2 * margin) * over
        self.r = random.Random(seed)
        self.np = np.random.default_rng(seed)
        self.rgb = np.zeros((self.H, self.W, 3), np.float32)
        self.a = np.zeros((self.H, self.W), np.float32)
        self.light_from = light_from
        # two sizes of clouds for the pigment, and the tooth of the paper
        self.cloud = self._noise(90) * .6 + self._noise(28) * .4
        self.tooth = self._noise(2.2)

    # ---- helpers ----

    def _noise(self, size):
        """-1 to 1, soft clouds of this size in pixels of the picture"""
        s = size * self.k
        small = self.np.random((max(3, int(self.H / s) + 3), max(3, int(self.W / s) + 3))).astype(np.float32)
        big = Image.fromarray(small).resize((self.W, self.H), Image.BICUBIC)
        v = np.asarray(big, np.float32)
        return np.clip((v - v.mean()) / (v.std() * 2.2 + 1e-6), -1, 1)

    @staticmethod
    def _blur(mask, radius):
        """Three box blurs are nearly a gaussian one. In floats: with 8 bits one would see rings in the shades"""
        if radius < .4:
            return mask
        if radius < 2.5:
            img = Image.fromarray((np.clip(mask, 0, 1) * 255).astype(np.uint8))
            return np.asarray(img.filter(ImageFilter.GaussianBlur(radius)), np.float32) / 255
        r = max(1, int(round(radius)))
        out = mask.astype(np.float32)
        for axis in (0, 1):
            for _ in range(3):
                pad = [(0, 0), (0, 0)]
                pad[axis] = (r + 1, r)
                c = np.cumsum(np.pad(out, pad), axis, np.float64)
                n = out.shape[axis]
                out = ((c[2 * r + 1:2 * r + 1 + n] - c[:n]) if axis == 0 else (c[:, 2 * r + 1:2 * r + 1 + n] - c[:, :n])) / (2 * r + 1)
        return out.astype(np.float32)

    def _mask(self, box, draw):
        x0, y0, x1, y1 = box
        surface = cairo.ImageSurface(cairo.FORMAT_A8, x1 - x0, y1 - y0)
        c = cairo.Context(surface)
        c.translate(-x0, -y0)
        c.scale(self.k, self.k)
        c.translate(self.m, self.m)
        c.set_line_cap(cairo.LINE_CAP_ROUND)
        c.set_line_join(cairo.LINE_JOIN_ROUND)
        draw(c)
        surface.flush()
        data = np.frombuffer(surface.get_data(), np.uint8).reshape(y1 - y0, surface.get_stride())
        return data[:, :x1 - x0].astype(np.float32) / 255

    def _box(self, points, margin):
        xs, ys = [p[0] for p in points], [p[1] for p in points]
        k, m = self.k, self.m
        return (max(0, int((min(xs) - margin + m) * k)), max(0, int((min(ys) - margin + m) * k)),
                min(self.W, int((max(xs) + margin + m) * k) + 1), min(self.H, int((max(ys) + margin + m) * k) + 1))

    def _put(self, box, color, alpha):
        """color: one, or an array of them. Over what is there"""
        x0, y0, x1, y1 = box
        a0, c0 = self.a[y0:y1, x0:x1], self.rgb[y0:y1, x0:x1]
        out = alpha + a0 * (1 - alpha)
        top = color * alpha[..., None] + c0 * (a0 * (1 - alpha))[..., None]
        self.rgb[y0:y1, x0:x1] = top / np.maximum(out, 1e-5)[..., None]
        self.a[y0:y1, x0:x1] = out

    @staticmethod
    def _path(c, points, closed=True):
        c.move_to(*points[0])
        for p in points[1:]:
            c.line_to(*p)
        if closed:
            c.close_path()

    # ---- paint ----

    def wash(self, points, color, shade=None, lit=None, volume=.55, edge=.35, grain=.1, cloudy=.22, opacity=1.0,
             soft=.35, inside=None, toward=None, depth=None):
        """A form filled with paint.
        shade, lit: the colors of its dark and light side. volume: how round it looks. edge: how dark the wet edge is.
        soft: blur of the outline in pixels. inside: another form, it only gets paint there.
        toward: (x, y, color, reach) a second color that runs in from there. depth: how far the roundness reaches in"""
        if len(points) < 3:
            return
        box = self._box(points, 6)
        if box[2] - box[0] < 3 or box[3] - box[1] < 3:
            return
        k = self.k
        m = self._mask(box, lambda c: (self._path(c, points), c.fill()))
        if inside is not None:
            m = m * self._mask(box, lambda c: (self._path(c, inside), c.fill()))
        size = min(max(p[0] for p in points) - min(p[0] for p in points), max(p[1] for p in points) - min(p[1] for p in points))
        x0, y0, x1, y1 = box
        base = np.array(rgb(color), np.float32)
        low = np.array(rgb(shade or dark(color, .34)), np.float32)
        high = np.array(rgb(lit or light(color, .5)), np.float32)
        reach = (depth or size * .22) * k
        # roundness: the light comes from one side, so the blurred form minus itself moved is its slope
        wide = np.pad(m, int(reach * 2) + 2)
        b = self._blur(wide, reach)
        p = int(reach * 2) + 2
        gy, gx = np.gradient(b)
        slope = (gx * self.light_from[0] + gy * self.light_from[1]) * reach * 2.4
        slope = slope[p:-p, p:-p]
        tone = slope * volume * 1.5 + self.cloud[y0:y1, x0:x1] * cloudy + self.tooth[y0:y1, x0:x1] * grain
        # a little darker all around
        core = b[p:-p, p:-p]
        tone = tone + (1 - np.clip(core, 0, 1)) * volume * .35 - volume * .12
        down, up = np.clip(tone, 0, 1)[..., None], np.clip(-tone, 0, 1)[..., None]
        c = base + (low - base) * down + (high - base) * up
        if toward:
            tx, ty, tc, tr = toward
            yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32) / k - self.m
            far = np.sqrt((xx - tx) ** 2 + (yy - ty) ** 2) / tr + self.cloud[y0:y1, x0:x1] * .16
            t = np.clip(1 - far, 0, 1)[..., None]
            c = c + (np.array(rgb(tc), np.float32) - c) * t * t * (3 - 2 * t)
        if edge:
            rim = np.clip((m - self._blur(m, max(1.1, min(size * .018, 3.2)) * k)) * 2.3, 0, 1) * np.clip(.75 + .6 * self.cloud[y0:y1, x0:x1], 0, 1)
            c = c + (low - c) * (rim * edge)[..., None]
        self._put(box, np.clip(c, 0, 255), self._blur(m, soft * k) * opacity)

    def line(self, points, width, color, opacity=.9, taper=True, soft=True, inside=None, end=.25):
        """A brush or pencil line, thinner at its ends."""
        p = spline(points, False, 10) if soft and len(points) > 2 else points
        box = self._box(p, width + 4)
        if box[2] - box[0] < 2 or box[3] - box[1] < 2:
            return
        n = len(p)

        def draw(c):
            if not taper:
                c.set_line_width(width)
                self._path(c, p, False)
                c.stroke()
                return
            for i in range(n - 1):
                t = i / max(1, n - 1)
                w = width * ((end + (1 - end) * math.sin(math.pi * min(1, max(0, t))) ** .6) if taper is True else
                             (1 - (1 - end) * t) if taper == 'end' else 1)
                c.set_line_width(max(.3, w))
                c.move_to(*p[i])
                c.line_to(*p[i + 1])
                c.stroke()
        m = self._mask(box, draw)
        if inside is not None:
            m = m * self._mask(box, lambda c: (self._path(c, inside), c.fill()))
        x0, y0, x1, y1 = box
        m = m * np.clip(1 + self.tooth[y0:y1, x0:x1] * .3, 0, 1)
        self._put(box, np.array(rgb(color), np.float32), m * opacity)

    def outline(self, points, width, color, opacity=.7, closed=True):
        """The pencil around a form: it presses more and less."""
        p = points + points[:1] if closed else points
        box = self._box(p, width + 4)
        n = len(p)
        turn = self.r.random() * 6

        def draw(c):
            for i in range(n - 1):
                c.set_line_width(width * (.72 + .36 * math.sin(turn + i * 9 / n) + self.r.uniform(-.08, .08)))
                c.move_to(*p[i])
                c.line_to(*p[i + 1])
                c.stroke()
        m = self._mask(box, draw)
        x0, y0, x1, y1 = box
        self._put(box, np.array(rgb(color), np.float32), m * opacity * np.clip(1 + self.tooth[y0:y1, x0:x1] * .35, 0, 1))

    def fur(self, points, color, length=12, width=1.2, count=300, angle=90, spread=26, opacity=.45, inside=None):
        """Short hairs in a form"""
        xs, ys = [p[0] for p in points], [p[1] for p in points]
        inside = inside or points
        box = self._box(points, length + 3)
        def draw(c):
            c.set_line_width(width)
            for _ in range(count):
                x, y = self.r.uniform(min(xs), max(xs)), self.r.uniform(min(ys), max(ys))
                a = (angle(x, y) if callable(angle) else angle) + self.r.uniform(-spread, spread)
                l = length * self.r.uniform(.5, 1.15)
                q = polar(x, y, a, l)
                o = polar(*polar(x, y, a, l * .5), a + 90, l * .1)
                c.move_to(x, y)
                c.curve_to(*o, *o, *q)
                c.stroke()
        m = self._mask(box, draw) * self._mask(box, lambda c: (self._path(c, inside), c.fill()))
        self._put(box, np.array(rgb(color), np.float32), m * opacity)

    def glow(self, x, y, r, color, strength=.6, ry=None):
        ry = ry or r
        box = self._box([(x - r, y - ry), (x + r, y + ry)], 0)
        if box[2] <= box[0] or box[3] <= box[1]:
            return
        x0, y0, x1, y1 = box
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32) / self.k - self.m
        t = np.clip(1 - np.sqrt(((xx - x) / r) ** 2 + ((yy - y) / ry) ** 2), 0, 1)
        self._put(box, np.array(rgb(color), np.float32), t * t * (3 - 2 * t) * strength)

    def cloudlet(self, points, color, soft=10, opacity=.8, patchy=.5):
        """Wet in wet: a form without an edge"""
        box = self._box(points, soft * 3)
        x0, y0, x1, y1 = box
        if x1 <= x0 or y1 <= y0:
            return
        m = self._blur(self._mask(box, lambda c: (self._path(c, points), c.fill())), soft * self.k)
        m = m * np.clip(1 + self.cloud[y0:y1, x0:x1] * patchy, 0, 1.3)
        self._put(box, np.array(rgb(color), np.float32), np.clip(m, 0, 1) * opacity)

    def splash(self, x, y, r, color, count=12, size=4, opacity=.6):
        for _ in range(count):
            px, py = polar(x, y, self.r.uniform(0, 360), r * math.sqrt(self.r.random()))
            s = size * self.r.uniform(.3, 1.2)
            self.wash(blob(self.r, px, py, s, rough=.15, n=7), color, volume=.1, edge=.5, opacity=opacity * self.r.uniform(.5, 1))

    def over(self, other, x=0, y=0, opacity=1.0):
        """Another Paint on top of this one, its left upper corner at x, y"""
        X, Y = int((x + self.m - other.m) * self.k), int((y + self.m - other.m) * self.k)
        x0, y0, x1, y1 = max(0, X), max(0, Y), min(self.W, X + other.W), min(self.H, Y + other.H)
        if x1 > x0 and y1 > y0:
            part = (slice(y0 - Y, y1 - Y), slice(x0 - X, x1 - X))
            self._put((x0, y0, x1, y1), other.rgb[part], other.a[part] * opacity)

    def image(self, large=1):
        """large: how many times as large, at most as it was drawn"""
        k = self.k // large
        # colors weighted with their cover, else the edges get dark
        a = np.clip(self.a, 0, 1)
        pre = np.dstack([self.rgb * a[..., None], a * 255]).reshape(self.H // k, k, self.W // k, k, 4).mean((1, 3))
        cover = pre[..., 3:] / 255
        return Image.fromarray(np.dstack([np.clip(pre[..., :3] / np.maximum(cover, 1e-4), 0, 255), pre[..., 3:]]).round().astype(np.uint8), 'RGBA')

    def save(self, path, trim=True):
        picture = self.image()
        box = picture.getchannel('A').point(lambda v: 255 if v > 3 else 0).getbbox()
        if trim and box:
            picture = picture.crop(box)
        picture.save(path)
        return picture
