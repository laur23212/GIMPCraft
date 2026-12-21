#!/usr/bin/env python3
"""Draw the GIMPCraft symbolic icons.

Every icon is original artwork, described below with a few drawing
helpers on a 24x24 grid.  GTK recolors symbolic icons by overriding the
fill of <path> elements and ignores strokes, so all strokes are turned
into filled outlines here.

Usage:  generate-icons.py [output directory]     (needs: shapely)

The generated files are committed; run this only after editing an icon.
"""

import math
import os
import sys

from shapely import affinity
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

ICONS = {}


# ---------------------------------------------------------------- helpers

def line(points, w=1.6, cap='round', join='round'):
    return LineString(points).buffer(
        w / 2, cap_style={'round': 1, 'flat': 2, 'square': 3}[cap],
        join_style={'round': 1, 'miter': 2, 'bevel': 3}[join])

def poly(*points, r=0.0):
    p = Polygon(points)
    return p.buffer(-r).buffer(r) if r else p

def disc(x, y, r):
    return Point(x, y).buffer(r, 32)

def ring(x, y, r, w=1.6):
    return disc(x, y, r + w / 2).difference(disc(x, y, r - w / 2))

def oval(x, y, rx, ry):
    return affinity.scale(disc(x, y, 1), rx, ry, origin=(x, y))

def rbox(x0, y0, x1, y1, r=1.0):
    return box(x0 + r, y0 + r, x1 - r, y1 - r).buffer(r) if r else box(x0, y0, x1, y1)

def frame(x0, y0, x1, y1, w=1.6, r=0.6):
    return rbox(x0 - w / 2, y0 - w / 2, x1 + w / 2, y1 + w / 2, r + w / 2) \
        .difference(rbox(x0 + w / 2, y0 + w / 2, x1 - w / 2, y1 - w / 2, 0.01))

def arc(x, y, r, a0, a1, w=1.6, cap='round'):
    n = max(8, int(abs(a1 - a0) / 5))
    pts = [(x + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
            y + r * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
           for i in range(n + 1)]
    return line(pts, w, cap)

def bez(p0, p1, p2, p3, n=24):
    return [tuple((1 - t) ** 3 * a + 3 * (1 - t) ** 2 * t * b +
                  3 * (1 - t) * t * t * c + t ** 3 * d
                  for a, b, c, d in zip(p0, p1, p2, p3))
            for t in (i / n for i in range(n + 1))]

def dashed(points, on, off, w=1.5, start=0.0):
    ls = LineString(points)
    out, d = [], start
    while d < ls.length - 0.05:
        a, b = max(d, 0), min(d + on, ls.length)
        if b > a:
            k = max(2, int((b - a) / 0.3))
            out.append(line([ls.interpolate(a + (b - a) * i / k).coords[0]
                             for i in range(k + 1)], w, 'flat'))
        d += on + off
    return unary_union(out)

def circle_points(x, y, rx, ry=None, n=96):
    ry = ry or rx
    return [(x + rx * math.cos(2 * math.pi * i / n),
             y + ry * math.sin(2 * math.pi * i / n)) for i in range(n + 1)]

def marquee(x0, y0, x1, y1, w=1.5):
    """Dashed rectangle with solid corners."""
    parts = []
    c = 2.4
    for x, sx in ((x0, 1), (x1, -1)):
        for y, sy in ((y0, 1), (y1, -1)):
            parts.append(line([(x + sx * c, y), (x, y), (x, y + sy * c)],
                              w, 'flat', 'miter'))
    def mids(a, b):
        span = b - a - 2 * c
        n = max(1, round((span - 1.6) / 4.2))
        gap = (span - n * 2.6) / (n + 1)
        return [a + c + gap + i * (2.6 + gap) for i in range(n)]
    for m in mids(x0, x1):
        for y in (y0, y1):
            parts.append(line([(m, y), (m + 2.6, y)], w, 'flat'))
    for m in mids(y0, y1):
        for x in (x0, x1):
            parts.append(line([(x, m), (x, m + 2.6)], w, 'flat'))
    return unary_union(parts)

def U(*g):
    return unary_union(g)

def rot(g, a, o=(12, 12)):
    return affinity.rotate(g, a, origin=o)

def move(g, dx, dy):
    return affinity.translate(g, dx, dy)

def scale(g, s, o=(12, 12)):
    return affinity.scale(g, s, s, origin=o)

def cut(g, hole, gap=1.0):
    """Remove hole, plus some air around it, from g."""
    return g.difference(hole.buffer(gap))

def arrowhead(x, y, a, s=3.0):
    return rot(poly((x, y), (x - s, y - s * 0.8), (x - s, y + s * 0.8)), a, (x, y))

def icon(name, *layers):
    """Each layer is a geometry or a (geometry, opacity) pair."""
    ICONS[name] = [l if isinstance(l, tuple) else (l, 1.0) for l in layers]


# ---------------------------------------------------------- shared pieces

def brush(tip=(3.2, 20.8)):
    handle = poly((20.9, 3.1), (21.3, 3.6), (13.4, 15.0), (10.0, 12.0), (20.4, 2.8), r=0.2)
    hair = Polygon(bez((9.0, 13.0), (5.6, 13.2), (6.2, 17.8), (2.9, 19.9)) +
                   bez((2.9, 19.9), (7.4, 21.4), (12.2, 20.2), (12.4, 16.0)))
    g = U(handle, hair)
    return move(g, tip[0] - 3.2, tip[1] - 20.8)

def pointer(x, y, s=1.0):
    g = poly((0, 0), (0, 11), (2.6, 8.7), (4.5, 12.6), (6.4, 11.7), (4.6, 7.9), (8.0, 7.6))
    return affinity.translate(affinity.scale(g, s, s, origin=(0, 0)), x, y)

def bandage(cx=12, cy=12, s=1.0):
    g = rbox(3.2, 8.4, 20.8, 15.6, 3.5)
    holes = U(*[disc(12 + dx, 12 + dy, 0.75) for dx in (-1.7, 1.7) for dy in (-1.5, 1.5)],
              disc(12, 12, 0.75))
    g = rot(g.difference(holes), -45)
    return affinity.translate(scale(g, s), cx - 12, cy - 12)

def nib():
    body = poly((14.6, 3.6), (20.4, 9.4), (18.4, 11.4), (12.6, 5.6), r=0.5)
    shell = Polygon([(12.4, 6.8)] + bez((12.4, 6.8), (8.0, 8.2), (6.0, 9.6), (5.2, 12.4)) +
                    [(3.0, 21.0)] + bez((11.6, 18.8), (14.4, 18.0), (15.8, 16.0), (17.2, 11.6)))
    inner = shell.buffer(-1.5)
    return U(body, shell.difference(inner), line([(4.4, 19.6), (9.6, 14.4)], 1.3),
             disc(10.6, 13.4, 1.7))

def drop(cx, top, bottom, r):
    cy = bottom - r
    return Polygon(bez((cx, top), (cx + 1.2, top + 4), (cx + r, cy - r * 0.9), (cx + r, cy)) +
                   [(cx + r * math.cos(t / 20 * math.pi), cy + r * math.sin(t / 20 * math.pi))
                    for t in range(21)] +
                   bez((cx - r, cy), (cx - r, cy - r * 0.9), (cx - 1.2, top + 4), (cx, top)))

def sparkle(x, y, r):
    k = 0.28
    pts = []
    for i in range(8):
        a = math.radians(45 * i - 90)
        rr = r if i % 2 == 0 else r * k
        pts.append((x + rr * math.cos(a), y + rr * math.sin(a)))
    return Polygon(pts)

def stamp():
    return U(disc(12, 6.2, 3.3), poly((10.9, 8.5), (13.1, 8.5), (13.7, 14.0), (10.3, 14.0)),
             rbox(4.2, 13.2, 19.8, 17.6, 1.8), rbox(5.4, 19.2, 18.6, 20.7, 0.7))

def half_circle(cx, cy, r, w=1.3):
    d = disc(cx, cy, r - w * 1.3)
    clip = poly((cx - 9, cy + 9), (cx + 9, cy - 9), (cx + 9, cy + 9))
    return U(ring(cx, cy, r - w / 2, w), d.intersection(clip))

def magnifier(cx=10.2, cy=10.2, r=6.2):
    return U(ring(cx, cy, r, 1.7), line([(cx + r * .74, cy + r * .74), (20.4, 20.4)], 2.3))

def letter_t(x=12, y=4, w=14, h=16):
    return U(line([(x - w/2 + .9, y + 3.2), (x - w/2 + .9, y + 1), (x + w/2 - .9, y + 1),
                   (x + w/2 - .9, y + 3.2)], 1.9, 'round'),
             box(x - 1.1, y + 1, x + 1.1, y + h - 1), line([(x - 2.8, y + h - 1), (x + 2.8, y + h - 1)], 1.8))

def handles(pts, s=1.9):
    return U(*[box(x - s, y - s, x + s, y + s) for x, y in pts])

def rotate_arrow(cx, cy, r, a0, a1, w=1.7, s=3.4):
    end = math.radians(a1)
    x, y = cx + r * math.cos(end), cy + r * math.sin(end)
    d = 1 if a1 > a0 else -1
    head = arrowhead(x + d * -math.sin(end) * s * .8, y + d * math.cos(end) * s * .8, a1 + d * 90, s)
    return U(arc(cx, cy, r, a0, a1, w, 'flat'), head)

def padlock(x=12, y=12, s=1.0, body=True):
    shackle = U(arc(12, 8.4, 3.6, 180, 360, 1.7, 'flat'), box(7.55, 8.3, 9.25, 12), box(14.75, 8.3, 16.45, 12))
    b = rbox(5.6, 11, 18.4, 20.6, 1.4)
    b = b.difference(U(disc(12, 15, 1.3), box(11.4, 15, 12.6, 18)))
    return affinity.translate(scale(U(shackle, b), s), x - 12, y - 12)

FULL = [(4, 4), (20, 4), (20, 20), (4, 20)]


# ------------------------------------------------------------------ tools

def four_arrows():
    g = [line([(12, 5), (12, 19)], 1.7, 'flat'), line([(5, 12), (19, 12)], 1.7, 'flat')]
    for a in (0, 90, 180, 270):
        g.append(rot(arrowhead(21.4, 12, 0, 3.4), a))
    return U(*g)

icon('gimp-tool-move', four_arrows())
icon('gimp-tool-align', U(box(3.2, 3, 4.8, 21), rbox(7, 5.2, 20.6, 10, .6), rbox(7, 14, 16, 18.8, .6)))
icon('gimp-tool-rect-select', marquee(3.6, 5.4, 20.4, 18.6))
icon('gimp-tool-ellipse-select', dashed(circle_points(12, 12, 8.8), 3.3, 55.29 / 11 - 3.3, 1.5))

lasso_loop = oval(12.4, 9.6, 8.6, 6.2)
lasso_loop = lasso_loop.difference(oval(12.4, 9.6, 7.0, 4.6))
icon('gimp-tool-free-select',
     U(lasso_loop, ring(7.0, 15.4, 1.9, 1.4),
       line(bez((6.6, 17.2), (8.6, 18.6), (6.8, 20.6), (4.4, 20.8)), 1.5)))
icon('gimp-tool-iscissors',
     U(line([(9.6, 18.6), (4.2, 20.2), (7.8, 11.6), (3.8, 4.6), (12.0, 7.6), (19.6, 3.8)], 1.5),
       cut(U(arc(16.4, 14.6, 3.4, -45, -315, 2.7, 'flat')), Point(0, 0)),
       rot(U(box(20.0, 10.9, 21.6, 13.6)), 0)))
_obj = box(8.2, 8.0, 15.6, 16.2)
_ptr = pointer(12.6, 10.4, 0.92)
icon('gimp-tool-foreground-select', cut(U(marquee(3.6, 3.6, 19.4, 19.4), _obj), _ptr, .9), _ptr)
icon('gimp-tool-paint-select',
     cut(dashed(circle_points(10.4, 12.4, 7.6), 2.6, 47.75 / 11 - 2.6, 1.4), brush((6.4, 20.4)), .8),
     brush((6.4, 20.4)))
icon('gimp-tool-fuzzy-select',
     U(line([(3.8, 20.2), (13.4, 10.6)], 2.6), line([(14.7, 9.3), (16.2, 7.8)], 2.6),
       sparkle(19.6, 12.6, 2.4), sparkle(11.2, 4.8, 2.6), sparkle(20.0, 4.2, 2.0)))
icon('gimp-tool-by-color-select',
     U(line([(8.8, 20.4), (16.0, 13.2)], 2.4), line([(17.2, 12.0), (18.4, 10.8)], 2.4), sparkle(20.4, 16.8, 2.0)),
     U(rbox(3.4, 3.4, 8.4, 8.4, .6), rbox(3.4, 10.6, 8.4, 15.6, .6)), (rbox(10.6, 3.4, 15.6, 8.4, .6), .5))
icon('gimp-tool-crop',
     U(line([(6.6, 2.8), (6.6, 17.4), (21.2, 17.4)], 2.1, 'flat', 'miter'),
       line([(2.8, 6.6), (17.4, 6.6), (17.4, 21.2)], 2.1, 'flat', 'miter')))

def picker():
    glass = LineString([(4.6, 19.4), (13.6, 10.4)]).buffer(2.4)
    glass = glass.difference(LineString([(5.2, 18.8), (13.6, 10.4)]).buffer(1.0))
    collar = line([(11.4, 7.6), (16.4, 12.6)], 2.4)
    bulb = LineString([(14.6, 9.4), (18.6, 5.4)]).buffer(2.5)
    return U(glass.difference(poly((10.8, 7), (17, 13.2), (22, 8), (16, 2))), collar, bulb)
icon('gimp-tool-color-picker', picker())
_ruler = rbox(2.6, 7.6, 21.4, 16.4, .9)
icon('gimp-tool-measure', _ruler.difference(U(*[box(x - .65, 7, x + .65, 7.6 + h) for x, h in
     ((6.2, 5), (9.1, 3.2), (12, 5), (14.9, 3.2), (17.8, 5))])))
_band = bandage(13.2, 13.2, .92)
icon('gimp-tool-heal', cut(dashed(circle_points(9.0, 9.0, 5.8), 2.5, 36.44 / 9 - 2.5, 1.4), _band, .7), _band)
icon('gimp-tool-seamless-clone', cut(U(sparkle(7, 6.4, 3.8), sparkle(4.8, 13.4, 2.0)), _band, .3), _band)
icon('gimp-tool-paintbrush', brush())
_pencil = U(poly((3.0, 21.0), (4.6, 15.4), (8.6, 19.4), r=0),
            poly((5.6, 14.4), (14.6, 5.4), (18.6, 9.4), (9.6, 18.4)),
            LineString([(17.0, 7.0), (18.4, 5.6)]).buffer(2.75, cap_style=1).intersection(
                poly((15.7, 4.3), (19.7, 8.3), (24, 4), (20, 0))))
icon('gimp-tool-pencil', _pencil)
icon('gimp-tool-airbrush',
     U(rot(rbox(9.0, 8.6, 20.0, 13.2, 1.6), -35, (14.5, 11)), line([(8.6, 15.2), (6.6, 16.6)], 1.8),
       line(bez((18.2, 10.6), (22, 14), (17, 17), (20.4, 21)), 1.4)),
     (U(*[disc(x, y, .85) for x, y in ((5.2, 19.6), (2.8, 17.2), (3.0, 21.2), (7.6, 20.8), (3.4, 14))]), .85))
icon('gimp-tool-ink', U(scale(nib(), .82, (21, 3)), line([(3, 21.2), (13.6, 21.2)], 1.5)))
_mix = brush((6.4, 20.8))
icon('gimp-tool-mypaint-brush', _mix, cut(drop(5.6, 3.2, 12.0, 3.0), _mix, .8))
icon('gimp-tool-clone', stamp())
icon('gimp-tool-perspective-clone',
     U(scale(stamp(), .74, (3, 21)), frame(14.4, 3.4, 20.6, 9.6, 1.4), line([(17.5, 3.4), (17.5, 9.6)], 1.1),
       line([(14.4, 6.5), (20.6, 6.5)], 1.1)))
def eraser():
    b = poly((13.4, 3.6), (20.6, 9.2), (12.0, 19.2), (7.6, 19.2), (3.4, 15.6), r=.8)
    hollow = poly((8.7, 9.2), (15.6, 14.6), (11.4, 19.2), (7.6, 19.2), (3.4, 15.6), r=.6).buffer(-1.4)
    return U(b.difference(hollow), line([(10.4, 19.6), (20.8, 19.6)], 1.6))
icon('gimp-tool-eraser', eraser())
icon('gimp-tool-gradient', frame(3.6, 5.0, 20.4, 19.0, 1.4),
     *[(box(4.3 + i * 1.925, 5.7, 4.3 + (i + 1) * 1.925 + .02, 18.3), 0.92 - i * .125) for i in range(8)])
icon('gimp-tool-bucket-fill',
     U(poly((10.2, 4.0), (18.8, 12.4), (10.6, 20.4), (2.4, 12.2), r=.8).difference(
         poly((10.3, 6.4), (15.4, 11.4), (5.4, 11.4))), line([(7.4, 2.8), (11.8, 7.2)], 1.6),
       drop(20.4, 13.6, 20.8, 2.1)))
icon('gimp-tool-blur', drop(12, 2.8, 21.2, 6.3))
def finger():
    return U(Polygon([(8.2, 3.6), (17.6, 3.6)] + bez((17.6, 3.6), (20.4, 6), (20.2, 10.6), (16.4, 13.0)) +
                     [(9.0, 20.2)] + bez((9.0, 20.2), (7.2, 21.8), (4.6, 19.8), (6.0, 17.6)) +
                     [(9.6, 12.4), (8.4, 11.0), (6.4, 12.6)] +
                     bez((6.4, 12.6), (4.8, 13.6), (3.2, 11.8), (4.4, 10.4)) + [(8.2, 3.6)]).buffer(0))
icon('gimp-tool-smudge', finger().difference(U(line([(12.2, 9.6), (15.0, 12.0)], .9), line([(9.8, 5.6), (12.0, 7.2)], .9))))
icon('gimp-tool-dodge', U(disc(14.6, 8.8, 6.0), line([(10.4, 13.2), (3.8, 20.2)], 2.0)))
icon('gimp-tool-path', nib())
icon('gimp-tool-text', letter_t())
icon('gimp-tool-shape', frame(3.6, 5.4, 20.4, 18.6, 1.5), (box(4.2, 6, 19.8, 18), .35))
def hand():
    f = [line([(8.0, 13.6), (5.9, 6.6)], 2.4), line([(10.6, 12), (9.9, 4.0)], 2.4),
         line([(13.4, 12), (14.2, 4.0)], 2.4), line([(16.0, 13.6), (18.1, 6.8)], 2.3),
         line([(8.4, 17.6), (3.9, 12.8)], 2.4)]
    palm = Polygon([(6.8, 12.4), (17.4, 12.4)] + bez((17.4, 12.4), (17.6, 16), (16.6, 21.4), (12.4, 21.4)) +
                   bez((12.4, 21.4), (9.0, 21.4), (8.0, 19.4), (6.6, 16.6)))
    return U(palm, *f)
icon('gimp-tool-hand', hand())
icon('gimp-tool-zoom', magnifier())
_box = [(5, 5), (19, 5), (19, 19), (5, 19)]
icon('gimp-tool-unified-transform', cut(frame(5, 5, 19, 19, 1.3, 0), handles(_box + [(12, 5), (12, 19), (5, 12), (19, 12)], 1.5), .5),
     handles(_box + [(12, 5), (12, 19), (5, 12), (19, 12)], 1.6))
icon('gimp-tool-scale',
     U(frame(3.6, 11.6, 12.4, 20.4, 1.5), line([(12.8, 11.2), (18.0, 6.0)], 1.7, 'flat'), arrowhead(20.8, 3.2, -45, 4.6)),
     (dashed([(3.6, 8.6), (3.6, 3.6), (14, 3.6)], 2.4, 1.6, 1.4), .7))
icon('gimp-tool-rotate', U(rotate_arrow(12, 12.6, 7.6, -30, -320), disc(12, 12.6, 1.8)))
icon('gimp-tool-shear', U(poly((8.0, 6), (21.4, 6), (16.0, 18), (2.6, 18)).difference(poly((9.0, 7.5), (19.1, 7.5), (15.0, 16.5), (4.9, 16.5)))))
icon('gimp-tool-flip', U(box(11.3, 2.8, 12.7, 21.2), poly((9.4, 6.4), (9.4, 18.6), (2.8, 18.6))),
     poly((14.6, 6.4), (14.6, 18.6), (21.2, 18.6)).difference(poly((16.0, 11.2), (16.0, 17.2), (19.0, 17.2))))
icon('gimp-tool-perspective', U(poly((7.4, 4), (16.6, 4), (21, 20), (3, 20)).difference(poly((8.5, 5.4), (15.5, 5.4), (19.2, 18.6), (4.8, 18.6))),
     line([(12, 5), (12, 19)], 1.2), line([(6.0, 11.4), (18.0, 11.4)], 1.2)))
icon('gimp-tool-transform-3d', U(line([(12, 2.9), (20, 7.4), (20, 16.6), (12, 21.1), (4, 16.6), (4, 7.4), (12, 2.9)], 1.5),
     line([(4, 7.4), (12, 11.9), (20, 7.4)], 1.5), line([(12, 11.9), (12, 21.1)], 1.5)))
icon('gimp-tool-handle-transform', U(line([(5, 18.4), (9.2, 5.6), (19.2, 13.4), (5, 18.4)], 1.3), handles([(5, 18.4), (9.2, 5.6), (19.2, 13.4)], 2.2)))
icon('gimp-tool-warp', U(*[line(bez((3.4, y), (8.4, y - 4.4), (15.6, y + 4.4), (20.6, y)), 1.3) for y in (5.6, 12, 18.4)],
     *[line(bez((x, 4.0), (x + 2.2, 9), (x - 2.2, 15), (x, 20)), 1.3) for x in (4.6, 12, 19.4)]))
icon('gimp-tool-cage', U(line([(4.4, 8.4), (11.4, 4.2), (19.6, 8.6), (17.6, 18.8), (6.8, 19.4), (4.4, 8.4)], 1.3),
     *[disc(x, y, 2) for x, y in ((4.4, 8.4), (11.4, 4.2), (19.6, 8.6), (17.6, 18.8), (6.8, 19.4))]))
icon('gimp-tool-n-point-deformation', U(line([(12, 21), (12, 10)], 1.8), disc(12, 7, 4.2), line([(7, 21), (17, 21)], 1.6)))
icon('gimp-tool-offset', U(frame(3.6, 3.6, 14.4, 14.4, 1.4), line([(10, 10), (17.4, 17.4)], 1.7), arrowhead(20.8, 20.8, 45, 4.6)))


# ------------------------------------------------- adjustments and panels

icon('gimp-tool-brightness-contrast', U(disc(12, 12, 4), *[rot(line([(12, 2.9), (12, 5.4)], 1.7), a) for a in range(0, 360, 45)]))
_f = frame(3.8, 3.8, 20.2, 20.2, 1.5)
icon('gimp-tool-levels', U(*[line([(x, 19.4), (x, y)], 1.9, 'flat') for x, y in
     ((4.8, 15), (7.7, 11), (10.6, 5.4), (13.5, 8), (16.4, 12.6), (19.3, 16))], line([(3, 20.4), (21, 20.4)], 1.4)))
icon('gimp-tool-curves', _f, line(bez((5.4, 18.6), (12.4, 17.4), (11.4, 6.8), (18.6, 5.4)), 1.7))
icon('gimp-tool-threshold', _f, (poly((4, 20), (20, 4), (20, 20))))
icon('gimp-tool-posterize', _f, (box(4, 4, 9.4, 20), .3), (box(9.4, 4, 14.7, 20), .6), (box(14.7, 4, 20, 20), 1.0))
icon('gimp-tool-hue-saturation', *[(rbox(3.4, y, 20.6, y + 4.4, .7), o) for y, o in ((3.6, 1), (9.8, .7), (16.0, .42))])
icon('gimp-tool-exposure', _f, U(line([(6.4, 8.6), (11, 8.6)], 1.4), line([(8.7, 6.3), (8.7, 10.9)], 1.4), line([(13.4, 15.8), (18, 15.8)], 1.4), line([(5.6, 18.4), (18.4, 5.6)], 1.2)))
icon('gimp-tool-color-balance', U(line([(12, 3.6), (12, 19.6)], 1.5), line([(4.6, 6.4), (19.4, 6.4)], 1.5), line([(8, 20), (16, 20)], 1.6),
     *[U(arc(x, 13, 3.2, 0, 180, 1.4), line([(x - 3.2, 13), (x + 3.2, 13)], 1.3), line([(x - 3, 13), (x, 6.6), (x + 3, 13)], 1.0)) for x in (5.6, 18.4)]))
_m = frame(3.4, 5.4, 20.6, 18.6, 1.5)
icon('gimp-layer-mask', rbox(2.6, 4.6, 21.4, 19.4, 1.4).difference(disc(12, 12, 4.3)))
icon('gimp-layers', U(poly((12, 3.2), (21.4, 8.4), (12, 13.6), (2.6, 8.4)), line([(3.4, 12.2), (12, 17.0), (20.6, 12.2)], 1.6), line([(3.4, 16.0), (12, 20.8), (20.6, 16.0)], 1.6)))
icon('gimp-channels', U(*[ring(x, y, 4.9, 1.5) for x, y in ((12, 8.2), (8.4, 14.6), (15.6, 14.6))]))
icon('gimp-paths', U(line(bez((4.6, 18.4), (5.4, 8), (18.6, 16), (19.4, 5.6)), 1.6), handles([(4.6, 18.4), (19.4, 5.6)], 2.2)))
icon('gimp-tool-options', U(*[U(line([(3.4, y), (20.6, y)], 1.5)).difference(disc(x, y, 3.4)).union(ring(x, y, 2.1, 1.5)) for x, y in ((8.6, 5.6), (15.6, 12), (7.6, 18.4))]))
icon('gimp-undo-history', U(rotate_arrow(12.6, 12.4, 7.6, 130, -165), line([(12.6, 7.8), (12.6, 12.8), (16, 14.8)], 1.6)))
icon('gimp-histogram', ICONS['gimp-tool-levels'][0])
icon('gimp-navigation', four_arrows())
icon('gimp-effects', U(line(bez((3.6, 20.2), (7.2, 21.6), (7.2, 4.0), (12.0, 4.4)), 1.8), line([(4.6, 10.4), (11.4, 10.4)], 1.7),
     line([(13.4, 10.6), (20.6, 18.6)], 1.8), line([(20.6, 10.6), (13.0, 18.6)], 1.6)))
icon('gimp-visible', Polygon(bez((1.8, 12), (6.4, 4.4), (17.6, 4.4), (22.2, 12)) + bez((22.2, 12), (17.6, 19.6), (6.4, 19.6), (1.8, 12)))
     .difference(disc(12, 12, 4.6)).union(disc(12, 12, 2.7)))
def link(broken=False):
    a = LineString([(8, 8), (11, 11)]).buffer(4.2).difference(LineString([(8, 8), (11, 11)]).buffer(2.5))
    b = move(a, 5, 5)
    g = U(a, b)
    return g
icon('gimp-linked', link())
icon('gimp-lock', padlock())
icon('gimp-lock-alpha', _f, U(*[box(4.6 + 3.7 * i, 4.6 + 3.7 * j, 4.6 + 3.7 * (i + 1), 4.6 + 3.7 * (j + 1)) for i in range(4) for j in range(4) if (i + j) % 2 == 0]))
icon('gimp-lock-content', brush())
icon('gimp-lock-position', four_arrows())
icon('gimp-lock-path', scale(nib(), .95))
icon('gimp-lock-multi', padlock())

_folder = Polygon([(2.8, 5), (9.4, 5), (11.4, 7.4), (21.2, 7.4), (21.2, 19.4), (2.8, 19.4)]).buffer(-.6).buffer(.6)
icon('folder-new', _folder)
icon('gimp-group-layer', _folder)
icon('document-new', U(frame(3.9, 3.9, 20.1, 20.1, 1.6, 1.0), line([(12, 7.6), (12, 16.4)], 1.7), line([(7.6, 12), (16.4, 12)], 1.7)))
icon('edit-delete', U(line([(4, 6.2), (20, 6.2)], 1.7), line([(9.2, 5.6), (9.6, 3.4), (14.4, 3.4), (14.8, 5.6)], 1.5),
     poly((5.4, 8.2), (18.6, 8.2), (17.6, 21), (6.4, 21), r=.5).difference(U(*[line([(x, 10.8), (x, 18.4)], 1.4) for x in (9.2, 12, 14.8)]))))
_dup = rbox(8.4, 8.4, 20.8, 20.8, 1.2)
icon('gimp-duplicate', cut(rbox(3.2, 3.2, 15.6, 15.6, 1.2), _dup, 1.2), _dup)
icon('gimp-merge-down', U(line([(12, 3), (12, 12)], 1.8, 'flat'), arrowhead(12, 16.6, 90, 5), line([(3.6, 20), (20.4, 20)], 1.8)))
icon('gimp-anchor', U(ring(12, 5.2, 2, 1.5), line([(12, 7.4), (12, 20.4)], 1.7), line([(8, 10.4), (16, 10.4)], 1.6), arc(12, 12.4, 8, 10, 170, 1.7)))
for n, a in (('up', 0), ('down', 180)):
    icon('go-' + n, rot(line([(5, 15.4), (12, 8.4), (19, 15.4)], 2.0), a))
icon('go-top', U(line([(5, 18), (12, 11), (19, 18)], 2.0), line([(5, 6), (19, 6)], 2.0)))
icon('go-bottom', U(line([(5, 6), (12, 13), (19, 6)], 2.0), line([(5, 18), (19, 18)], 2.0)))
icon('go-previous', line([(15.4, 5), (8.4, 12), (15.4, 19)], 2.0))
icon('go-next', line([(8.6, 5), (15.6, 12), (8.6, 19)], 2.0))
icon('go-home', U(poly((12, 3), (21.8, 11.6), (20.4, 13.0), (12, 5.8), (3.6, 13.0), (2.2, 11.6)), poly((5.2, 13.4), (12, 7.6), (18.8, 13.4), (18.8, 20.8), (14, 20.8), (14, 15), (10, 15), (10, 20.8), (5.2, 20.8))))
icon('edit-find', magnifier())
icon('list-add', U(line([(12, 4.6), (12, 19.4)], 1.9), line([(4.6, 12), (19.4, 12)], 1.9)))
icon('list-remove', line([(4.6, 12), (19.4, 12)], 1.9))
icon('gimp-close', U(line([(6.4, 6.4), (17.6, 17.6)], 1.8), line([(17.6, 6.4), (6.4, 17.6)], 1.8)))
_menu = U(*[line([(4.4, y), (19.6, y)], 1.6) for y in (7, 12, 17)])
icon('gimp-menu-left', _menu)
icon('gimp-menu-right', _menu)
icon('gimp-default-colors', cut(rbox(9.6, 9.6, 20.6, 20.6, .8), rbox(3.4, 3.4, 14.4, 14.4, .8), 1.0), rbox(3.4, 3.4, 14.4, 14.4, .8).difference(box(5, 5, 12.8, 12.8)))
icon('gimp-swap-colors', U(arc(7.6, 16.4, 8.4, -90, 0, 2.2, 'flat'), arrowhead(3.0, 8.0, 180, 4.6), arrowhead(16.0, 21.0, 90, 4.6)))
icon('edit-undo', U(arc(12.4, 13.6, 6.4, -120, 90, 1.8, 'flat'), line([(12.4, 20), (7.4, 20)], 1.8, 'flat'), arrowhead(4.4, 8.0, 175, 5.2)))
icon('edit-redo', affinity.scale(ICONS['edit-undo'][0][0], -1, 1, origin=(12, 12)))

_a, _b = box(3.4, 3.4, 14.6, 14.6), box(9.4, 9.4, 20.6, 20.6)
def outline(g, w=1.4): return g.difference(g.buffer(-w, join_style=2))
icon('gimp-selection-replace', box(5.4, 5.4, 18.6, 18.6))
icon('gimp-selection-add', U(_a, _b))
icon('gimp-selection-subtract', _a.difference(_b.buffer(.6, join_style=2)), outline(_b))
icon('gimp-selection-intersect', _a.intersection(_b), outline(U(_a, _b)))


# ----------------------------------------------------------------- output

def path_data(geometry):
    out = []
    geometry = geometry.simplify(0.012)
    for p in getattr(geometry, 'geoms', [geometry]):
        if p.geom_type != 'Polygon' or p.area < 0.02:
            continue
        for r in [p.exterior, *p.interiors]:
            c = list(r.coords)[:-1]
            out.append('M' + 'L'.join('%g %g' % (round(x, 2), round(y, 2)) for x, y in c) + 'Z')
    return ''.join(out)

def main():
    out = sys.argv[1] if len(sys.argv) > 1 else \
        os.path.join(os.path.dirname(os.path.abspath(__file__)), 'scalable')
    os.makedirs(out, exist_ok=True)
    for name, layers in sorted(ICONS.items()):
        with open(os.path.join(out, name + '-symbolic.svg'), 'w') as f:
            f.write('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">\n')
            for g, opacity in layers:
                extra = '' if opacity == 1 else ' fill-opacity="%g"' % opacity
                f.write('<path fill="#bebebe" fill-rule="evenodd"%s d="%s"/>\n' % (extra, path_data(g)))
            f.write('</svg>\n')
    print(len(ICONS), 'icons')

if __name__ == '__main__':
    main()
