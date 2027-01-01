#!/usr/bin/env python3
"""generate-craft-stickers.py — the papercraft and hand-drawn stickers.

exports: app/display/gimpeasystickers-craft.h (arrays paper, wedding, doodles, pen)
used_by: app/display/gimpeasystickers.c
rules:   Run it again after changing a drawing: python3 tools/generate-craft-stickers.py
         All drawings are original, in a box from 0 to 100. The filters that
         make paper and ink out of them are shared, see PAPER, DOODLE and PEN.
         With a folder as argument it also writes every drawing as an SVG.
agent:   claude-opus-5-6 | anthropic | 2026-12-28 | craft stickers | created
"""
import math
import os
import re
import sys

# ------------------------------------------------------------------ shapes


def n(v):
    return ('%.1f' % v).rstrip('0').rstrip('.').replace('-0', '0') \
        if abs(v) < .05 else ('%.1f' % v).rstrip('0').rstrip('.')


def ell(x, y, rx, ry=None):
    ry = ry or rx
    return 'M%s %sa%s %s 0 1 0 %s 0a%s %s 0 1 0 -%s 0z' % (
        n(x - rx), n(y), n(rx), n(ry), n(2 * rx), n(rx), n(ry), n(2 * rx))


def poly(*p):
    return 'M' + 'L'.join('%s %s' % (n(a), n(b)) for a, b in zip(p[::2], p[1::2])) + 'z'


def box(x, y, w, h, r=0):
    if not r:
        return poly(x, y, x + w, y, x + w, y + h, x, y + h)
    return 'M%s %sh%sa%s %s 0 0 1 %s %sv%sa%s %s 0 0 1 -%s %sh-%sa%s %s 0 0 1 -%s -%sv-%sa%s %s 0 0 1 %s -%sz' % tuple(
        n(v) for v in (x + r, y, w - 2 * r, r, r, r, r, h - 2 * r, r, r, r, r, w - 2 * r, r, r, r, r, h - 2 * r, r, r, r, r))


def star(x, y, r, k=5, inner=.45, turn=0):
    p = []
    for i in range(2 * k):
        a = math.pi * i / k - math.pi / 2 + math.radians(turn)
        q = r if i % 2 == 0 else r * inner
        p += [x + q * math.cos(a), y + q * math.sin(a)]
    return poly(*p)


def heart(x, y, s):
    """x, y is the tip at the bottom, s about half of the width"""
    f = lambda *v: ' '.join(n(a * s + (x if i % 2 == 0 else y)) for i, a in enumerate(v))
    return 'M%sC%sC%sC%sC%sz' % (f(0, 0), f(-.4, -.4, -1, -.75, -1, -1.25),
                                f(-1, -1.95, -.25, -2, 0, -1.45),
                                f(.25, -2, 1, -1.95, 1, -1.25), f(1, -.75, .4, -.4, 0, 0))


def petal(x, y, length, width, angle):
    """starts at x, y"""
    a = math.radians(angle)
    c, s = math.cos(a), math.sin(a)
    f = lambda u, v: '%s %s' % (n(x + u * c - v * s), n(y + u * s + v * c))
    return 'M%sC%s %s %sC%s %s %sz' % (
        f(0, 0), f(length * .25, -width), f(length * .85, -width * .9), f(length, 0),
        f(length * .85, width * .9), f(length * .25, width), f(0, 0))


def leaf(x, y, length, width, angle):
    a = math.radians(angle)
    c, s = math.cos(a), math.sin(a)
    f = lambda u, v: '%s %s' % (n(x + u * c - v * s), n(y + u * s + v * c))
    return 'M%sQ%s %sQ%s %sz' % (f(0, 0), f(length * .45, -width * 1.6), f(length, 0),
                                f(length * .45, width * 1.6), f(0, 0))


def line(x, y, length, angle):
    a = math.radians(angle)
    return 'M%s %sL%s %s' % (n(x), n(y), n(x + length * math.cos(a)), n(y + length * math.sin(a)))


def flower(x, y, r, k, width, turn=0, hole=0):
    """hole: how far from the middle the petals start"""
    p = [math.radians(turn + 360 / k * i) for i in range(k)]
    return ''.join(petal(x + hole * math.cos(a), y + hole * math.sin(a), r - hole, width, math.degrees(a)) for a in p)


def arc(x, y, r, w):
    """half a ring, open below"""
    return 'M%s %sa%s %s 0 0 1 %s 0h-%sa%s %s 0 0 0 -%s 0z' % tuple(
        n(v) for v in (x - r, y, r, r, 2 * r, w, r - w, r - w, 2 * (r - w)))


def cloud(x, y, s):
    f = lambda *v: ' '.join(n(a * s) for a in v)
    return 'M%s %sa%s 0 0 1 %sa%s 0 0 1 %sa%s 0 0 1 %sa%s 0 0 1 %sz' % (
        n(x), n(y), f(11, 11), f(3, -21), f(16, 16), f(30, -6), f(12, 12),
        f(18, 9), f(9.5, 9.5), f(1, 18))


# ------------------------------------------- paths, as curves, and a hand
# The wobble is made here and not by a filter: filters are slow in large photos


def curves(d):
    """[[closed, start, [c1, c2, end], ...], ...]"""
    tok = re.findall(r'[A-Za-z]|-?(?:\d+\.\d*|\.\d+|\d+)', d)
    out, i, cmd, p, start, last = [], 0, '', (0, 0), (0, 0), None

    def num():
        nonlocal i
        i += 1
        return float(tok[i - 1])

    while i < len(tok):
        if tok[i].isalpha():
            cmd = tok[i]
            i += 1
        rel = cmd.islower()
        c = cmd.upper()
        pt = lambda: (num() + (p[0] if rel else 0), num() + (p[1] if rel else 0))
        straight = lambda q: [tuple(p[k] + (q[k] - p[k]) * f for k in (0, 1)) for f in (1 / 3, 2 / 3)] + [q]
        control = None
        if c == 'M':
            p = start = pt()
            out.append([False, p])
            cmd = 'l' if rel else 'L'
            last = None
            continue
        if c == 'Z':
            if math.dist(p, start) > .05:
                out[-1].append(straight(start))
            out[-1][0] = True
            p, last = start, None
            continue
        if len(out) == 0 or out[-1][0]:
            out.append([False, p])
        if c == 'L':
            seg = [straight(pt())]
        elif c == 'H':
            seg = [straight((num() + (p[0] if rel else 0), p[1]))]
        elif c == 'V':
            seg = [straight((p[0], num() + (p[1] if rel else 0)))]
        elif c == 'C':
            seg = [[pt(), pt(), pt()]]
            mirror = seg[0][1]
        elif c == 'S':
            seg = [[(2 * p[0] - mirror[0], 2 * p[1] - mirror[1]), pt(), pt()]]
            mirror = seg[0][1]
        elif c in 'QT':
            if c == 'Q':
                control = pt()
            else:
                control = (2 * p[0] - last[0], 2 * p[1] - last[1]) if last else p
            q = pt()
            seg = [[tuple(a[k] + (control[k] - a[k]) * 2 / 3 for k in (0, 1)) for a in (p, q)] + [q]]
        elif c == 'A':
            rx, ry, _, large, sweep = num(), num(), num(), num(), num()
            seg = ellipse(p, pt(), rx, ry, large, sweep)
        else:
            raise ValueError(cmd)
        out[-1] += seg
        p, last = seg[-1][2], control
    return out


def ellipse(p, q, rx, ry, large, sweep):
    x, y = (p[0] - q[0]) / 2 / rx, (p[1] - q[1]) / 2 / ry
    k = math.hypot(x, y)
    if k > 1:
        rx, ry, x, y = rx * k, ry * k, x / k, y / k
        k = 1
    f = math.sqrt(max(0, 1 / (k * k) - 1)) * (-1 if large == sweep else 1)
    cx, cy = f * y, -f * x
    a, b = math.atan2(y - cy, x - cx), math.atan2(-y - cy, -x - cx)
    turn = (b - a) % (2 * math.pi) if sweep else -((a - b) % (2 * math.pi))
    mx, my = (p[0] + q[0]) / 2 + cx * rx, (p[1] + q[1]) / 2 + cy * ry
    m = max(1, math.ceil(abs(turn) / (math.pi / 2) - 1e-6))
    h = 4 / 3 * math.tan(turn / m / 4)
    out = []
    for i in range(m):
        u, v = a + turn * i / m, a + turn * (i + 1) / m
        out.append([(mx + rx * (math.cos(u) - h * math.sin(u)), my + ry * (math.sin(u) + h * math.cos(u))),
                    (mx + rx * (math.cos(v) + h * math.sin(v)), my + ry * (math.sin(v) - h * math.cos(v))),
                    (mx + rx * math.cos(v), my + ry * math.sin(v))])
    return out


def bounds(d):
    p = [q for s in curves(d) for q in [s[1]] + [r for c in s[2:] for r in c]]
    return min(x for x, _ in p), min(y for _, y in p), max(x for x, _ in p), max(y for _, y in p)


def wobble(d, seed, much=1.4, wide=13):
    def value(i, j, k):
        h = (i * 374761393 + j * 668265263 + (seed * 7 + k) * 2147483647) & 0xffffffff
        h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
        return ((h ^ (h >> 16)) & 0xffff) / 32767.5 - 1

    def noise(x, y, k):
        i, j = math.floor(x), math.floor(y)
        u, v = x - i, y - j
        u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
        a = value(i, j, k) * (1 - u) + value(i + 1, j, k) * u
        b = value(i, j + 1, k) * (1 - u) + value(i + 1, j + 1, k) * u
        return a * (1 - v) + b * v

    def move(q):
        x, y = q[0] / wide, q[1] / wide
        return [q[k] + much * (noise(x, y, k) + .35 * noise(2.7 * x, 2.7 * y, k + 2)) for k in (0, 1)]

    def handle(q, c):
        """turns it like the line at q, else there would be corners"""
        a = move(q)
        b = move([q[k] + (c[k] - q[k]) * .01 for k in (0, 1)])
        return text([a[k] + (b[k] - a[k]) * 100 for k in (0, 1)])

    def text(q):
        return n(q[0]) + ' ' + n(q[1])

    out = ''
    for closed, start, *segs in curves(d):
        out += 'M' + text(move(start))
        p = start
        for a, b, q in segs:
            m = max(1, round(math.dist(p, q) / 11))
            for i in range(m):   # a part of the curve, by de Casteljau
                u, v = i / m, (i + 1) / m
                at = lambda r, s, w: tuple(
                    p[k] * (1 - r) * (1 - s) * (1 - w) + a[k] * (r * (1 - s) * (1 - w) + s * (1 - r) * (1 - w) + w * (1 - r) * (1 - s)) +
                    b[k] * (r * s * (1 - w) + r * w * (1 - s) + s * w * (1 - r)) + q[k] * r * s * w for k in (0, 1))
                out += 'C%s %s %s' % (handle(at(u, u, u), at(u, u, v)), handle(at(v, v, v), at(u, v, v)), text(move(at(v, v, v))))
            p = q
        out += 'z' if closed else ''
    return out.replace(' -', '-')


# Parts of a drawing: a sheet of paper, something flat on it, or a line
def L(color, *d): return ('sheet', ''.join(d), color, 0)
def F(color, *d): return ('flat', ''.join(d), color, 0)
def S(color, w, *d): return ('line', ''.join(d), color, w)


INK = '#4a3b38'
CREAM = '#fff6e4'


def eyes(x, y, gap, r=1.7, cheeks='#f08a7c', smile=True):
    out = [F(INK, ell(x - gap, y, r), ell(x + gap, y, r))]
    if cheeks:
        out.append(('soft', ell(x - gap * 1.65, y + 3.6, 2.6, 1.8) + ell(x + gap * 1.65, y + 3.6, 2.6, 1.8), cheeks, 0))
    if smile:
        out.append(S(INK, 1.3, 'M%s %sq%s %s %s 0' % (n(x - gap * .45), n(y + 2), n(gap * .45), n(gap * .5), n(gap * .9))))
    return out


# ------------------------------------------------------------- papercraft

R, O, Y, G, T, B, V, PK = '#e2574c', '#f0934a', '#f6c453', '#7aa862', '#3f9c91', '#5b93c7', '#8d79b8', '#f0a3ad'

PAPER_ART = {
    'Paper heart': [L('#c9403f', heart(50, 90, 41)), L(R, heart(50, 81, 32)), L('#f0857a', heart(50, 72, 22)), L('#fbc4b8', heart(50, 63, 12))],
    'Folded star': [L('#e3a02f', star(50, 53, 45, 5, .46)),
                    F('#f9d97c', *[poly(50, 53, 50 + 45 * math.cos(a), 53 + 45 * math.sin(a), 50 + 20.7 * math.cos(a + math.pi / 5), 53 + 20.7 * math.sin(a + math.pi / 5))
                                   for a in [math.radians(72 * i - 90) for i in range(5)]])],
    'Paper sun': [L('#f0934a', star(50, 50, 45, 14, .72)), L(Y, star(50, 50, 37, 14, .78, 13)), L('#fbe08d', ell(50, 50, 23))] + eyes(50, 48, 8, 2),
    'Paper moon': [L('#e9b04a', 'M62 8A43 43 0 1 0 92 66A36 36 0 0 1 62 8z'), L('#f9dc86', 'M52 17A35 35 0 1 0 77 76A39 39 0 0 1 52 17z'),
                   L('#fbe9b4', star(76, 32, 12)), L(Y, star(91, 47, 6))],
    'Smiling cloud': [L('#a9cfe4', cloud(20, 80, 1.24)), L('#ffffff', cloud(23, 73, 1.1))] + eyes(48, 58, 9, 2),
    'Rainy cloud': [L(B, petal(28, 90, 15, 5, -75), petal(48, 96, 15, 5, -75), petal(68, 90, 15, 5, -75)),
                    L('#8fb3cf', cloud(20, 66, 1.24)), L('#d8e8f2', cloud(24, 59, 1.08))],
    'Paper rainbow': [L(R, arc(50, 72, 42, 9)), L(O, arc(50, 72, 34, 9)), L(Y, arc(50, 72, 26, 9)), L(T, arc(50, 72, 18, 8)),
                      L('#ffffff', cloud(6, 85, .56)), L('#ffffff', cloud(62, 85, .56))],
    'Layered flower': [L('#c94f62', flower(50, 50, 44, 8, 13)), L('#ec8391', flower(50, 50, 34, 8, 11, 22)), L('#f9bfc0', flower(50, 50, 22, 8, 8)),
                       L(Y, ell(50, 50, 9)), F('#d99a2b', *[ell(50 + 5 * math.cos(i), 50 + 5 * math.sin(i), 1) for i in range(0, 7)])],
    'Daisy': [L('#ffffff', flower(50, 50, 44, 12, 9)), L('#eef1ea', flower(50, 50, 32, 12, 7, 15)), L(Y, ell(50, 50, 13)), L('#f9dc86', ell(49, 49, 8))],
    'Tulip': [S('#5d8a4c', 5, 'M50 46Q53 70 50 93'), L(G, 'M50 92Q22 86 18 52Q42 62 50 92z'), L('#8fbd74', 'M50 92Q80 88 85 58Q58 66 50 92z'),
              L('#d9484b', 'M28 12Q24 48 50 51Q76 48 72 12Q60 18 50 30Q40 18 28 12z'), L('#f0776d', 'M50 6Q30 30 39 49Q50 54 61 49Q70 30 50 6z')],
    'Rose': [L(G, leaf(38, 72, 36, 10, 150), leaf(62, 72, 36, 10, 30)), L('#b93545', ell(50, 44, 35, 34)), L('#d14b58', 'M18 40Q36 76 72 70Q34 92 18 60z', 'M84 40Q82 70 56 78Q92 80 86 44z'),
             L('#e0626b', ell(50, 40, 25, 24)), L('#ec8088', 'M50 18A20 20 0 1 1 31 42Q44 58 60 48Q72 34 50 18z'), L('#c23f4d', ell(51, 38, 9, 8)), S('#f3a5a7', 1.8, 'M46 38q5 -6 9 0q-1 6 -7 4')],
    'Leafy branch': [S('#4f7c50', 2.6, 'M22 92Q48 62 74 12')] + [L(c, leaf(x, y, l, 6.5, a)) for c, x, y, l, a in (
        ('#5b8f62', 31, 81, 27, -175), ('#86b57c', 35, 77, 30, -12), ('#5b8f62', 45, 63, 28, -168), ('#86b57c', 49, 58, 29, -10),
        ('#5b8f62', 57, 45, 25, -160), ('#86b57c', 61, 38, 24, -14), ('#5b8f62', 67, 27, 19, -150), ('#a4cb92', 72, 18, 17, -62))],
    'Paper butterfly': [L('#d9643f', 'M49 48Q22 2 6 18Q0 46 47 56z', 'M51 48Q78 2 94 18Q100 46 53 56z'), L('#e9a03f', 'M48 54Q10 58 20 84Q38 96 50 62z', 'M52 54Q90 58 80 84Q62 96 50 62z'),
                        L('#f8c46a', 'M44 45Q26 18 14 25Q14 42 44 50z', 'M56 45Q74 18 86 25Q86 42 56 50z'), L('#fbe2a6', 'M45 60Q24 64 28 79Q38 82 47 64z', 'M55 60Q76 64 72 79Q62 82 53 64z'),
                        L('#4c3a3a', ell(50, 56, 3.6, 19)), S('#4c3a3a', 1.6, 'M49 38Q44 24 37 22M51 38Q56 24 63 22')],
    'Songbird': [L('#3f7fb0', 'M70 56L97 40L93 58L98 70L72 68z'), L(B, 'M16 46A25 25 0 0 1 62 34Q84 44 80 62Q70 88 42 84Q16 80 16 46z'), L('#fbe3c0', 'M20 56Q22 82 46 81Q62 78 58 62Q40 66 20 56z'),
                 L('#2f6c9c', 'M44 48Q66 44 84 60Q66 78 48 68Q40 58 44 48z'), L(O, poly(17, 43, 3, 50, 18, 55)), F(INK, ell(31, 42, 2.8)), F('#ffffff', ell(32, 41, 1)), S(INK, 2, 'M42 84v10M52 83v11')],
    'Little fox': [L('#d9682f', 'M14 8L44 28H56L86 8Q92 48 74 70L50 92L26 70Q8 48 14 8z'), L('#f0934a', 'M20 30Q50 24 80 30Q78 56 50 88Q22 56 20 30z'), L(CREAM, 'M12 46Q34 48 48 84L50 91L26 70Q14 58 12 46z', 'M88 46Q66 48 52 84L50 91L74 70Q86 58 88 46z'),
                   F('#5a3a30', poly(20, 17, 34, 27, 22, 34), poly(80, 17, 66, 27, 78, 34)), F(INK, ell(35, 52, 3), ell(65, 52, 3)), L(INK, ell(50, 86, 5, 4))],
    'Bunny': [L('#d8c3ae', petal(40, 44, 40, 9, -102), petal(60, 44, 40, 9, -78)), F('#f2aeb0', petal(39, 38, 27, 4.5, -102), petal(61, 38, 27, 4.5, -78)), L('#ecdcc9', ell(50, 64, 31, 28)), L('#fff8ec', ell(50, 74, 15, 11))]
             + eyes(50, 60, 13, 2.6, smile=False) + [L('#e98f92', ell(50, 69, 3.6, 2.6)), S(INK, 1.3, 'M50 71v3M45 76q2.500 2 5 -2q2.500 4 5 2')],
    'Sleepy cat': [L('#6f6a78', 'M14 14L38 28H62L86 14Q92 46 84 66Q72 88 50 88Q28 88 16 66Q8 46 14 14z'), F('#e7a6a6', poly(20, 24, 33, 31, 22, 40), poly(80, 24, 67, 31, 78, 40)), L('#f4ece0', ell(43, 70, 10, 8), ell(57, 70, 10, 8)),
                   S(INK, 2.4, 'M25 54q7 6 14 0M61 54q7 6 14 0'), L('#e98f92', poly(46, 62, 54, 62, 50, 67)), S('#ffffff', 1.3, 'M27 68L10 64M27 72L10 75M73 68L90 64M73 72L90 75')],
    'Whale': [S('#8cc2dd', 3.4, 'M42 30Q42 14 30 14M42 30Q42 14 54 14'), L('#3f78a8', 'M78 54Q74 36 88 28Q90 38 98 36Q98 52 84 62z'), L(B, 'M8 56Q10 32 40 32Q66 32 74 54Q80 62 88 56Q86 86 50 87Q10 88 8 56z'),
              L('#dcebf3', 'M9 64Q36 74 62 70Q56 87 40 87Q14 86 9 64z'), S('#a9c8da', 1.5, 'M20 72l3 11M31 74l2 12M42 75v11'), F(INK, ell(27, 54, 2.8)), L('#3f78a8', 'M46 66Q62 64 66 78Q52 80 46 66z')],
    'Hot-air balloon': [S('#8a6a4c', 1.6, 'M38 62L43 80M62 62L57 80'), L(R, 'M50 5C20 5 12 36 38 64H62C88 36 80 5 50 5z'), L(Y, 'M50 5C32 8 28 38 43 64H57C72 38 68 8 50 5z'), L(T, 'M50 5C44 14 43 44 48 64H52C57 44 56 14 50 5z'),
                        L('#fbe3c0', 'M20 34Q50 48 80 34L77 42Q50 56 23 42z'), L('#b07a4a', box(41, 78, 18, 15, 3)), S('#8a5a34', 1.3, 'M41 84h18M41 88h18')],
    'Paper plane': [L('#cfe0ec', poly(94, 12, 36, 58, 42, 88, 53, 68)), L('#ffffff', poly(94, 12, 6, 44, 36, 58)), L('#e8f0f5', poly(94, 12, 46, 62, 74, 80)), F('#a9c3d4', poly(42, 88, 46, 62, 55, 68))],
    'Paper boat': [L('#a9d3e3', 'M4 80q8 -8 15 0t15 0t15 0t15 0t15 0t17 0v10h-92z'), L('#f4f1e8', poly(50, 14, 78, 60, 22, 60)), L('#dcd6c6', poly(50, 14, 50, 60, 22, 60)), L(R, 'M6 54L26 82H74L94 54L50 62z'), L('#c9403f', 'M50 62L94 54L74 82H50z'),
                   L('#7fbdd3', 'M2 86q8 -7 16 0t16 0t16 0t16 0t16 0t16 0v8h-96z')],
    'Gift box': [L('#c9403f', box(15, 44, 70, 46, 2)), L(R, box(10, 32, 80, 17, 2)), L(Y, box(43, 32, 14, 58)), L('#f9dc86', 'M50 32Q20 34 22 16Q34 4 50 32z', 'M50 32Q80 34 78 16Q66 4 50 32z'), F('#d99a2b', 'M46 28Q30 28 29 19Q36 14 46 28z', 'M54 28Q70 28 71 19Q64 14 54 28z'), L('#f2b43c', box(44, 24, 12, 12, 4))],
    'Birthday cake': [L('#d8e8f2', ell(50, 88, 43, 6)), L('#e98f9b', box(14, 56, 72, 31, 4)), L('#fff1dc', 'M14 58Q14 52 20 52H80Q86 52 86 58V64Q80 72 74 64Q68 72 62 64Q56 74 50 64Q44 72 38 64Q32 74 26 64Q20 72 14 64z'),
                      L('#f6b9bd', box(26, 34, 48, 20, 4)), L('#fff1dc', 'M26 36Q26 31 31 31H69Q74 31 74 36V40Q68 47 62 40Q56 48 50 40Q44 47 38 40Q32 47 26 40z'), L(T, box(35, 17, 5, 15, 1)), L(B, box(47.5, 14, 5, 18, 1)), L(V, box(60, 17, 5, 15, 1)),
                      L(Y, petal(37.5, 17, 10, 3.2, -90), petal(50, 14, 10, 3.2, -90), petal(62.5, 17, 10, 3.2, -90))],
    'Balloons': [S('#7d6a5c', 1.4, 'M28 50Q38 76 49 95M52 42Q50 70 50 95M75 54Q62 78 51 95'), L(B, ell(28, 34, 18, 21), poly(28, 53, 23, 60, 33, 60)), L(Y, ell(74, 37, 18, 21), poly(74, 56, 69, 63, 79, 63)), L(R, ell(51, 26, 19, 22), poly(51, 46, 45, 53, 57, 53)),
                 F('#ffffff', ell(43, 17, 3, 5.5)), F('#cfe2f0', ell(20, 26, 2.6, 5)), F('#fdeebd', ell(67, 28, 2.6, 5))],
    'Paper crown': [L('#d99a2b', 'M8 26L28 50L50 12L72 50L92 26L84 84H16z'), L(Y, 'M15 40L30 58L50 25L70 58L85 40L79 76H21z'), L('#d99a2b', box(15, 74, 70, 12, 3)), L(R, ell(50, 80, 4.500)), L(T, ell(30, 80, 3.6), ell(70, 80, 3.6)), L(R, ell(8, 25, 4.6), ell(92, 25, 4.6)), L(T, ell(50, 11, 5.4))],
    'Mountains': [L('#f3c98f', ell(50, 50, 45)), L('#e8734f', ell(66, 32, 11)), L('#8fa8b8', 'M8 66L34 26L62 70A46 46 0 0 1 8 66z'), F('#ffffff', poly(34, 26, 43, 40, 37, 38, 33, 43, 28, 37, 25, 40)),
                  L('#5b8291', 'M26 74L62 36L94 60A45 45 0 0 1 24 86z'), F('#ffffff', poly(62, 36, 73, 45, 66, 45, 61, 51, 55, 43)), L('#3f6b5c', 'M7 64Q40 58 58 74T92 66A45 45 0 0 1 7 64z')],
    'Pine tree': [L('#8a5a34', box(44, 78, 12, 16, 1)), L('#2f6b57', poly(50, 40, 86, 82, 14, 82)), L('#3f8468', poly(50, 24, 79, 62, 21, 62)), L('#5b9f7c', poly(50, 8, 71, 42, 29, 42)), F('#ffffff', *[ell(x, y, 1.7) for x, y in ((50, 30), (40, 52), (60, 54), (30, 74), (50, 72), (70, 74))]), L(Y, star(50, 11, 9))],
    'Toadstool': [L('#f6ead2', 'M38 50Q42 74 34 88Q50 95 66 88Q58 74 62 50z'), L('#e3d2b2', 'M30 52Q50 66 70 52L66 58Q50 70 34 58z'), L(R, 'M6 54Q10 10 50 10Q90 10 94 54Q50 66 6 54z'), L('#fff6e4', ell(34, 32, 7.500), ell(62, 26, 6), ell(76, 44, 5.500), ell(50, 46, 5), ell(20, 47, 4)), L(G, 'M20 94Q22 80 27 80Q29 88 32 82Q36 86 36 94z', 'M64 94Q66 84 70 86Q73 80 76 84Q80 88 80 94z')],
    'Cactus': [L('#4f8f6a', 'M38 74V24Q38 8 50 8Q62 8 62 24V74z'), L('#5fa57c', 'M40 58H28Q14 58 14 42V36Q14 30 20 30T26 36V42Q26 46 30 46H40z', 'M60 50H70Q74 50 74 46V32Q74 26 80 26T86 32V46Q86 62 72 62H60z'), S('#dff0df', 1.4, 'M45 20v6M45 34v6M45 48v6M55 26v6M55 40v6M55 54v6M20 38v5M80 36v5'),
               L('#ec8391', flower(50, 9, 9, 6, 3.4)), L(O, box(28, 70, 44, 9, 2)), L('#d9682f', poly(31, 79, 69, 79, 64, 95, 36, 95))],
    'Coffee cup': [S('#ffffff', 3, 'M40 26q-6 -6 0 -11t0 -10M56 26q-6 -6 0 -11t0 -10'), L('#d8c3ae', ell(46, 88, 40, 6)), L(T, 'M72 42H82Q96 44 94 58Q90 74 68 74V66Q84 66 85 57Q85 50 78 50H72z'), L('#4fb0a4', 'M14 34H78Q80 84 60 86H32Q12 84 14 34z'), L('#6b4630', ell(46, 35, 31, 6)), L('#fbe3c0', heart(46, 74, 12))],
    'Love letter': [L('#e9d6b8', box(8, 24, 84, 58, 3)), L('#ffffff', box(17, 12, 66, 50, 2)), S('#c9b9a4', 1.6, 'M25 22h50M25 30h50M25 38h36'), L('#f7e6c9', 'M8 32L50 62L92 32V80Q92 82 90 82H10Q8 82 8 80z'), L(R, heart(50, 77, 13))],
    'Camera': [L('#4f7f8f', box(8, 28, 84, 56, 8), box(34, 17, 32, 18, 5)), L('#f4ece0', box(8, 42, 84, 26)), L('#3c4650', ell(50, 55, 23)), L('#6d8ea0', ell(50, 55, 16)), L('#27313a', ell(50, 55, 9)), F('#ffffff', ell(45, 49, 3)), L(Y, box(72, 33, 13, 7, 2)), L(R, ell(20, 27, 5, 3.500))],
    'Snowflake': [L('#7fb4d6', *[poly(*[c for q in ((-3, 0), (-3, -20), (-14, -29), (-11, -33), (-3, -27), (-3, -45), (3, -45), (3, -27), (11, -33), (14, -29), (3, -20), (3, 0)) for c in (50 + q[0] * math.cos(a) - q[1] * math.sin(a), 50 + q[0] * math.sin(a) + q[1] * math.cos(a))]) for a in [math.pi / 3 * i for i in range(6)]]),
                  L('#d9edf7', star(50, 50, 24, 6, .5)), L('#ffffff', ell(50, 50, 6))],
    'Pumpkin': [L('#5d8a4c', 'M45 30Q44 14 56 8L63 13Q54 18 56 30z'), L('#d9682f', ell(28, 60, 22, 28), ell(72, 60, 22, 28)), L('#ec7f3a', ell(38, 60, 20, 31), ell(62, 60, 20, 31)), L('#f7994f', ell(50, 60, 17, 33)), L('#7aa862', leaf(56, 28, 28, 8, 12))] + eyes(50, 58, 11, 2.6, '#c9403f'),
    'Snowman': [L('#ffffff', ell(50, 70, 27, 25)), L('#ffffff', ell(50, 36, 19)), L('#3c4650', box(33, 6, 34, 16, 2), box(26, 19, 48, 6, 2)), F(R, box(33, 15, 34, 4)), L(R, 'M32 48Q50 58 68 48L70 55Q50 65 31 55z', poly(58, 56, 68, 56, 72, 76, 61, 77)), F(INK, ell(43, 34, 2.2), ell(57, 34, 2.2), ell(50, 70, 2), ell(50, 80, 2)), L(O, poly(49, 38, 66, 42, 49, 45))],
    'Rocket': [L('#f0934a', petal(50, 76, 20, 8, 90)), L(Y, petal(50, 76, 13, 5, 90)), L(R, 'M34 52Q18 58 18 80L36 72z', 'M66 52Q82 58 82 80L64 72z'), L('#f4ece0', 'M50 4Q74 26 66 74H34Q26 26 50 4z'), L(R, 'M50 4Q61 14 65 27H35Q39 14 50 4z'), L('#3f78a8', ell(50, 42, 10)), L('#a9d3e3', ell(50, 42, 6.500)), L('#c9403f', box(37, 70, 26, 7, 2))],
    'Little planet': [L('#e9b04a', ell(50, 50, 28)), L('#f3cb7c', 'M24 40Q50 50 76 40Q79 48 78 53Q50 62 22 53Q21 46 24 40z'), F('#d08f35', ell(40, 32, 4), ell(60, 67, 5, 3)), L('#8d79b8', 'M27 58Q6 72 6 78Q10 88 54 66Q96 42 94 32Q90 26 74 34Q84 34 84 37Q82 46 50 62Q22 74 18 72Q18 68 27 58z'), L('#fbe9b4', star(17, 22, 8), star(86, 80, 7))],
    'Garland': [S('#8a6a4c', 1.8, 'M3 24Q50 50 97 24')] + [L(c, poly(x, y, x + 15, y + d, x + 7.500 - d * .5, y + 27)) for c, x, y, d in ((R, 4, 25, 5), (Y, 22, 32, 2.500), (T, 42, 36, 0), (O, 62, 34, -2.500), (B, 80, 30, -5))],
    'Umbrella': [S('#8a5a34', 4, 'M50 48V82Q50 92 41 92Q33 92 33 84'), L('#c9403f', box(48, 5, 4, 12, 2)), L(R, 'M6 54Q10 12 50 12Q90 12 94 54Q86 45 79 54Q71 45 64 54Q57 45 50 54Q43 45 36 54Q29 45 21 54Q14 45 6 54z'),
                 L(Y, 'M50 12Q32 28 36 54Q43 45 50 54Q57 45 64 54Q68 28 50 12z')],
    'Ice cream': [L('#d99a4e', poly(28, 48, 72, 48, 50, 96)), S('#b97c36', 1.5, 'M36 49L58 78M50 49L64 66M64 49L42 78M50 49L36 66'), L('#ec8391', 'M22 44Q20 18 50 18Q80 18 78 44Q78 54 70 52Q66 62 60 53Q54 60 48 53Q42 64 36 53Q22 56 22 44z'),
                  L('#fff1dc', 'M30 32Q30 10 50 10Q70 10 70 32Q64 40 57 32Q50 42 43 32Q36 40 30 32z'), L(R, ell(50, 10, 6)), F(T, box(36, 22, 5, 1.8, .8), box(58, 18, 5, 1.8, .8)), F(Y, box(48, 24, 5, 1.8, .8), box(62, 27, 5, 1.8, .8))],
    'Push pin': [S('#9aa7b0', 3, 'M42 60L18 90'), L('#c9403f', 'M28 40Q50 38 66 72Q58 80 46 66Q26 56 28 40z'), L(R, 'M40 46L60 24L78 42L60 64Q48 62 40 46z'), L('#f0857a', 'M56 14Q66 4 82 20Q98 36 86 46Q76 50 64 38Q52 26 56 14z')],
    'Paper arrow': [L('#c9403f', 'M8 62Q34 24 66 34L62 16L94 42L66 70L65 52Q40 46 20 74z'), F('#f0857a', 'M14 62Q36 32 68 41L67 30L84 42L70 56L69 46Q40 40 20 66z')],
    'Tape': [('tape', 'M5 40l3 -4l-2 -4l3 -3l-2 -4L92 12l1 4l3 3l-1 4l2 4l-2 4L10 48l-1 -4z', '#f3d58a', 0)],
    'Striped tape': [('tape', 'M5 40l3 -4l-2 -4l3 -3l-2 -4L92 12l1 4l3 3l-1 4l2 4l-2 4L10 48l-1 -4z', '#f0a3ad', 0), ('tapeline', ''.join('M%s %sL%s %s' % (n(x), n(24.6 - (x - 8) * .148), n(x - 5), n(46.6 - (x - 8) * .148)) for x in range(20, 92, 9)), '#ffffff', 3)],
}

# ------------------------------------------------------------- hand drawn
# color parts first, then the lines of ink

DOODLE_ART = {
    'Doodle heart': [F('#ef5a5f', heart(50, 86, 38)), S(INK, 3.2, heart(50, 86, 38)), S('#ffffff', 3.4, 'M24 38Q24 26 34 24')],
    'Two hearts': [F('#ef5a5f', heart(38, 78, 29)), F('#f7a6b4', heart(73, 92, 20)), S(INK, 3, heart(38, 78, 29), heart(73, 92, 20)), S('#ffffff', 2.8, 'M18 41Q18 33 25 31')],
    'Doodle star': [F('#ffd04a', star(50, 54, 44, 5, .5)), S(INK, 3.2, star(50, 54, 44, 5, .5))] + eyes(50, 52, 8, 2),
    'Shooting star': [F('#ffd04a', star(66, 36, 28, 5, .5, 12)), S(INK, 3, star(66, 36, 28, 5, .5, 12), 'M42 48Q22 60 8 80M52 60Q36 72 26 90M36 34Q20 40 8 54')],
    'Doodle sun': [F('#ffc93c', ell(50, 50, 24)), S(INK, 3, ell(50, 50, 24), *[line(50 + 31 * math.cos(math.radians(a)), 50 + 31 * math.sin(math.radians(a)), 11 if a % 60 else 15, a) for a in range(0, 360, 30)])] + eyes(50, 48, 8, 2),
    'Doodle cloud': [F('#cfe8f7', cloud(20, 78, 1.22)), S(INK, 3, cloud(20, 78, 1.22))] + eyes(47, 58, 9, 2),
    'Doodle rainbow': [F('#ef6a5f', arc(50, 74, 42, 9)), F('#ffd04a', arc(50, 74, 33, 9)), F('#63b7a8', arc(50, 74, 24, 9)), S(INK, 2.6, 'M8 74a42 42 0 0 1 84 0M17 74a33 33 0 0 1 66 0M26 74a24 24 0 0 1 48 0M35 74a15 15 0 0 1 30 0'), F('#ffffff', cloud(4, 86, .5), cloud(66, 86, .5)), S(INK, 2.6, cloud(4, 86, .5), cloud(66, 86, .5))],
    'Doodle flower': [S('#5d8a4c', 4, 'M50 56Q54 76 50 95'), F('#8cc07a', leaf(51, 84, 26, 7, -28)), F('#f79ab0', flower(50, 36, 30, 6, 11.500, 30)), F('#ffd04a', ell(50, 36, 8.500)), S(INK, 2.6, flower(50, 36, 30, 6, 11.500, 30, 8.500), ell(50, 36, 8.500), leaf(51, 84, 26, 7, -28))],
    'Doodle crown': [F('#ffd04a', 'M12 30L31 54L50 18L69 54L88 30L81 82H19z'), S(INK, 3.2, 'M12 30L31 54L50 18L69 54L88 30L81 82H19z', 'M18 71H82'), F('#ef5a5f', ell(12, 26, 4.500), ell(50, 13, 5), ell(88, 26, 4.500)), S(INK, 2.4, ell(12, 26, 4.500), ell(50, 13, 5), ell(88, 26, 4.500))],
    'Doodle lightning': [F('#ffd04a', poly(60, 6, 20, 56, 46, 56, 36, 94, 80, 40, 53, 40)), S(INK, 3.2, poly(60, 6, 20, 56, 46, 56, 36, 94, 80, 40, 53, 40))],
    'Red arrow': [('bold', 'M10 30Q20 74 78 66M58 46L82 66L62 88', '#e8453c', 7)],
    'Loop arrow': [('bold', 'M8 62C26 22 60 14 60 40C60 64 32 62 40 42C48 24 76 30 88 66M70 60L89 68L94 47', '#2f7fc4', 6)],
    'Red circle': [('bold', 'M70 14C30 4 4 30 8 56C12 88 62 96 84 72C102 48 88 14 44 14C36 14 28 17 22 21', '#e8453c', 5)],
    'Yellow underline': [('bold', 'M6 42Q50 32 94 38Q40 44 18 56Q50 50 80 54', '#ffcf33', 6)],
    'Check mark': [('bold', 'M12 54Q26 64 36 84Q52 40 90 14', '#3fa364', 9)],
    'Red cross': [('bold', 'M18 16Q48 46 84 86M82 16Q50 46 16 84', '#e8453c', 9)],
    'Doodle wow': [F('#ffd04a', star(50, 50, 46, 12, .72)), S(INK, 3, star(50, 50, 46, 12, .72)), F('#ef5a5f', 'M44 22H57L54 58H47z', ell(50.5, 70, 5.500)), S(INK, 2.4, 'M44 22H57L54 58H47z', ell(50.5, 70, 5.500))],
    'Doodle question': [F('#7cc4e8', 'M26 34Q28 8 52 8Q78 10 76 34Q74 50 58 56V68H44V50Q60 44 60 34Q60 24 51 24Q42 24 41 36z', ell(51, 84, 8.500)), S(INK, 3, 'M26 34Q28 8 52 8Q78 10 76 34Q74 50 58 56V68H44V50Q60 44 60 34Q60 24 51 24Q42 24 41 36z', ell(51, 84, 8.500))],
    'Music notes': [F('#8d79d0', ell(26, 78, 12, 9), ell(68, 70, 12, 9)), S(INK, 3.6, ell(26, 78, 12, 9), ell(68, 70, 12, 9), 'M38 76V24L80 14V68M38 36L80 26')],
    'Doodle coffee': [F('#ffffff', 'M16 40H72Q74 88 44 88Q14 88 16 40z'), F('#a86f4a', ell(44, 40, 28, 7)), F('#f7a6b4', heart(44, 78, 11)), S(INK, 3, 'M16 40Q14 88 44 88T72 40', ell(44, 40, 28, 7), 'M72 48Q92 46 90 60Q86 72 68 72', heart(44, 78, 11), 'M34 26q-6 -6 0 -11t0 -8M50 26q-6 -6 0 -11t0 -8')],
    'Doodle cat': [F('#f5b05a', 'M18 14L38 30H62L82 14Q90 46 82 66Q70 86 50 86T18 66Q10 46 18 14z'), S(INK, 3, 'M18 14L38 30H62L82 14Q90 46 82 66Q70 86 50 86T18 66Q10 46 18 14z', 'M30 66L8 62M30 71L9 76M70 66L92 62M70 71L91 76'), F('#f28a8a', poly(46, 60, 54, 60, 50, 65))] + eyes(50, 53, 13, 2.8, smile=False) + [S(INK, 2, 'M42 70q4 4 8 -4q4 8 8 4')],
    'Doodle ghost': [F('#ffffff', 'M20 88V46Q20 10 50 10T80 46V88Q74 78 66 88Q58 78 50 88Q42 78 34 88Q26 78 20 88z'), S(INK, 3.2, 'M20 88V46Q20 10 50 10T80 46V88Q74 78 66 88Q58 78 50 88Q42 78 34 88Q26 78 20 88z'), F(INK, ell(40, 42, 3.4, 4.600), ell(60, 42, 3.4, 4.600), ell(50, 58, 4.500, 6)), ('soft', ell(31, 52, 4, 2.6) + ell(69, 52, 4, 2.6), '#f7a6b4', 0)],
    'Doodle bow': [F('#f28aa5', 'M50 42Q18 12 10 28Q6 60 16 66Q30 66 50 52z', 'M50 42Q82 12 90 28Q94 60 84 66Q70 66 50 52z', 'M46 52Q38 74 24 88L40 84L50 56z', 'M54 52Q62 74 76 88L60 84L50 56z'), F('#e2577c', box(42, 37, 16, 19, 6)), S(INK, 3, 'M44 42Q18 12 10 28Q6 60 16 66Q30 66 43 53', 'M56 42Q82 12 90 28Q94 60 84 66Q70 66 57 53', 'M45 56Q38 74 24 88L40 84L49 60', 'M55 56Q62 74 76 88L60 84L51 60', box(42, 37, 16, 19, 6), 'M22 36Q30 42 40 45M78 36Q70 42 60 45')],
    'Cherries': [S(INK, 3, 'M30 62Q34 30 62 12M70 66Q72 34 62 12'), F('#8cc07a', leaf(62, 13, 32, 9, 12)), F('#e8453c', ell(28, 74, 17), ell(70, 78, 16)), S(INK, 3, leaf(62, 13, 32, 9, 12), ell(28, 74, 17), ell(70, 78, 16)), S('#ffffff', 2.8, 'M18 72Q19 65 25 64M60 76Q61 69 67 68')],
    'Doodle flame': [F('#f58a3c', 'M50 6Q58 28 72 40Q88 60 76 78Q66 94 48 94Q24 92 20 68Q18 50 32 38Q34 50 42 50Q36 26 50 6z'), F('#ffd04a', 'M52 52Q68 66 62 80Q56 90 48 89Q36 86 36 74Q36 66 44 60Q46 66 50 66Q48 58 52 52z'), S(INK, 3.2, 'M50 6Q58 28 72 40Q88 60 76 78Q66 94 48 94Q24 92 20 68Q18 50 32 38Q34 50 42 50Q36 26 50 6z')],
    'Doodle balloon': [F('#ffffff', 'M50 10C80 10 94 24 94 42S78 74 52 74Q44 74 38 73L18 90L22 67Q6 58 6 42C6 24 22 10 50 10z'), S(INK, 3.2, 'M50 10C80 10 94 24 94 42S78 74 52 74Q44 74 38 73L18 90L22 67Q6 58 6 42C6 24 22 10 50 10z')],
    'Thumbs up': [F('#ffc93c', 'M38 44Q52 32 50 12Q66 8 64 38H82Q92 42 86 50Q94 56 86 62Q92 70 82 74Q84 84 74 86H50Q42 84 36 80z'), F('#5b9bd5', box(12, 42, 22, 44, 3)), S(INK, 3.2, 'M38 44Q52 32 50 12Q66 8 64 38H82Q92 42 86 50Q94 56 86 62Q92 70 82 74Q84 84 74 86H50Q42 84 36 80', box(12, 42, 22, 44, 3), 'M70 50H85M72 62H85M70 74H80')],
    'Plant in a pot': [F('#8cc07a', petal(50, 60, 46, 9, -90), petal(50, 60, 42, 8, -130), petal(50, 60, 42, 8, -50)), F('#e98b5a', 'M26 60H74V68H70L65 93H35L30 68H26z'), S(INK, 3, petal(50, 60, 46, 9, -90), petal(50, 60, 42, 8, -130), petal(50, 60, 42, 8, -50), 'M26 60H74V68H26z', 'M30 68L35 93H65L70 68', 'M50 58V26')],
}

# ------------------------------------------------------- white pen, only lines

PEN_ART = {
    'White heart': ['M50 88Q8 58 10 34Q14 10 34 14Q46 18 50 34Q56 14 70 13Q90 14 90 36Q88 60 46 90'],
    'White crown': ['M14 80Q10 54 8 26Q22 42 31 54Q40 34 50 14Q60 34 69 54Q80 40 92 26Q88 56 86 80Q50 74 14 80', 'M16 88Q50 82 85 88'],
    'White wings': ['M46 40Q34 12 6 14Q4 24 14 32Q6 34 10 44Q14 50 22 50Q16 56 22 62Q28 68 34 63Q34 72 40 74Q46 72 46 60', 'M54 40Q66 12 94 14Q96 24 86 32Q94 34 90 44Q86 50 78 50Q84 56 78 62Q72 68 66 63Q66 72 60 74Q54 72 54 60', 'M14 32Q26 34 36 42M22 50Q30 48 38 52M86 32Q74 34 64 42M78 50Q70 48 62 52'],
    'White halo': ['M50 34C18 34 6 44 8 52C10 66 34 70 52 70C78 70 94 62 92 50C90 38 68 34 44 34', 'M50 20V8M24 24L16 14M76 24L84 14'],
    'White sparkles': ['M40 10Q42 38 66 42Q42 46 40 76Q38 46 14 42Q38 38 40 10z', 'M78 58Q79 72 92 75Q79 78 78 94Q77 78 64 75Q77 72 78 58z', 'M80 12V30M71 21H89'],
    'White stars': ['M38 10L46 34L70 34L51 49L58 73L38 59L18 73L25 49L6 34L30 34z', 'M78 58L82 70L94 70L85 78L88 91L78 84L68 91L71 78L62 70L74 70z'],
    'White arrow': ['M8 22Q18 76 84 72', 'M62 52Q76 62 88 72Q76 80 66 92'],
    'White loop arrow': ['M6 70C20 20 58 10 60 38C60 60 34 60 38 40C46 18 78 26 86 72', 'M68 62Q78 68 87 76Q92 64 96 54'],
    'White circle': ['M66 13C28 6 6 30 8 54C12 88 60 96 82 74C100 50 90 14 46 13C36 13 28 16 20 22'],
    'White underline': ['M6 44Q50 34 94 38Q42 46 20 58Q50 52 78 56'],
    'White rays': [line(50 + r * math.cos(math.radians(a)), 50 + r * math.sin(math.radians(a)), l, a) for a, r, l in [(15 * i, 30 if i % 2 else 26, 10 if i % 2 else 19) for i in range(24)]],
    'White flowers': [flower(34, 34, 28, 6, 9, 0, 7), ell(34, 34, 6), flower(76, 74, 20, 6, 6.5, 20, 5), ell(76, 74, 4.2)],
    'White branch': ['M14 92Q44 60 82 10'] + [leaf(x, y, l, 6, a) for x, y, l, a in ((27, 78, 24, -170), (33, 71, 28, -6), (43, 59, 25, -165), (49, 51, 27, -8), (57, 41, 22, -160), (64, 32, 22, -10), (70, 25, 16, -150))],
    'White butterfly': ['M50 46Q26 8 10 18Q4 46 48 54', 'M50 46Q74 8 90 18Q96 46 52 54', 'M48 54Q14 60 26 82Q42 90 50 60Q58 90 74 82Q86 60 52 54', 'M50 40V76M50 40Q46 28 38 24M50 40Q54 28 62 24'],
    'White hearts': [heart(34, 60, 24), heart(74, 46, 15), heart(68, 92, 19)],
    'White swirl': ['M52 52C50 44 62 42 64 52C66 66 46 70 38 58C28 38 50 24 68 32C92 44 84 82 52 86C22 88 6 64 14 38C20 20 38 8 58 10'],
}

# ---------------------------------------------------------------- the looks

# ------------------------------------------------------------- weddings

def small_rose(x, y, r, dark='#d9748a', mid='#eb9aa9', light='#f7c3ca'):
    return [L(dark, flower(x, y, r, 7, r * .42)), L(mid, flower(x, y, r * .76, 6, r * .36, 20)),
            L(light, flower(x, y, r * .5, 5, r * .28)), F('#c25a72', ell(x, y, r * .13))]


def around(cx, cy, r, angles):
    return [(cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a)), a) for a in angles]


GOLD, GOLD_DARK, GOLD_LIGHT = '#e2b04a', '#b98429', '#f8dc93'
SAGE, SAGE_DARK = '#9dbb8e', '#6f9670'


def ring(x, y, r, w, color):
    return L(color, ell(x, y, r) + 'M%s %sa%s %s 0 1 1 %s 0a%s %s 0 1 1 -%s 0z' % tuple(
        n(v) for v in (x - r + w, y, r - w, r - w, 2 * (r - w), r - w, r - w, 2 * (r - w))))


WEDDING_ART = {
    'Wedding rings': [ring(36, 60, 28, 7, GOLD_DARK), ring(36, 59, 27, 4.500, GOLD), ring(64, 60, 28, 7, GOLD_DARK), ring(64, 59, 27, 4.500, GOLD_LIGHT),
                      L('#a9d8ea', poly(54, 22, 74, 22, 80, 28, 64, 42, 48, 28)), F('#e8f8fd', poly(58, 24, 70, 24, 64, 29), poly(52, 28, 61, 30, 63, 38))],
    'Bouquet': [L(SAGE_DARK, *[leaf(50, 56, 42, 8, a) for a in (-168, -138, -108, -72, -42, -12)]), L(SAGE, *[leaf(50, 54, 38, 6, a) for a in (-153, -90, -27)]),
                L('#8fb07f', poly(41, 60, 59, 60, 64, 94, 36, 94))] + small_rose(30, 42, 16) + small_rose(70, 42, 16, '#e3b4a4', '#f1d0c0', '#fbe9dd')
               + small_rose(50, 28, 16, '#e8d3c0', '#f6e9da', '#ffffff') + small_rose(50, 53, 17)
               + [L('#fff6e4', 'M37 70Q50 76 63 70L64 78Q50 84 36 78z'), L('#f3a9b5', petal(50, 76, 17, 6, 150), petal(50, 76, 17, 6, 30)), L('#e2849a', ell(50, 76, 4))],
    'Champagne': [L('#f3e6c0', 'M20 12L44 6L42 40Q38 52 30 50Q22 48 20 12z'), L(GOLD_LIGHT, 'M21 24L43 19L42 40Q38 52 30 50Q23 47 21 24z'), L('#f3e6c0', 'M80 12L56 6L58 40Q62 52 70 50Q78 48 80 12z'),
                  L(GOLD_LIGHT, 'M79 24L57 19L58 40Q62 52 70 50Q77 47 79 24z'), S('#d8c48c', 3.6, 'M32 50L28 86M68 50L72 86'), L('#e6d49c', ell(27, 88, 13, 4), ell(73, 88, 13, 4)),
                  F('#ffffff', ell(29, 32, 1.8), ell(35, 27, 1.4), ell(33, 39, 1.5), ell(66, 30, 1.8), ell(72, 36, 1.4), ell(64, 40, 1.4)), L('#ef8a9a', heart(50, 18, 7))],
    'Wedding cake': [L('#e6d9c8', ell(50, 91, 43, 5)), L('#fff9f0', box(14, 62, 72, 28, 4)), L('#fdeee6', box(25, 38, 50, 25, 4)), L('#fff9f0', box(35, 18, 30, 21, 4)),
                     S(GOLD, 1.8, 'M15 86H85M26 59H74M36 35H64'), S('#f0b6be', 2.2, 'M15 67q6 7 12 0t12 0t12 0t12 0t12 0t10 0'), L('#e2788c', heart(50, 17, 8))]
                    + small_rose(30, 62, 8) + small_rose(68, 40, 7) + small_rose(41, 19, 6) + [L(SAGE, leaf(37, 64, 13, 3.500, 10), leaf(61, 42, 12, 3.500, 170))],
    'White dove': [L('#dbe3ea', *(petal(36 - i * .5, 53 - i * 3, 34 + i, 5.5, -62 - i * 16) for i in range(4))),
                   L('#eaf0f4', *(petal(66, 65, 28, 5.5, a) for a in (-8, 8, 24))),
                   L('#ffffff', 'M11 47Q12 36 22 36Q30 37 37 46Q52 53 72 60Q77 65 69 70Q46 78 31 68Q22 61 19 54Q13 53 11 47z'),
                   L('#eef3f6', *(petal(46 - i * 2, 61 - i * 4.5, 40 - i * .5, 6, -8 - i * 14) for i in range(5))),
                   L('#ffffff', *(petal(44 - i * 2, 61 - i * 4.5, 22, 5.5, -8 - i * 14) for i in range(5))),
                   F(INK, ell(20, 44, 1.8)), F('#eda15a', poly(2, 47, 12, 43, 12, 49)), S(SAGE_DARK, 1.8, 'M7 48Q11 60 8 72'), L(SAGE, leaf(9, 55, 9, 3.500, 30), leaf(9, 61, 7, 3.500, 150), leaf(8, 67, 9, 3.500, 40))],
    'Wedding bells': [L(GOLD_DARK, ell(26, 80, 5), ell(74, 80, 5)), L(GOLD, 'M40 26Q58 34 52 56Q50 72 56 78Q36 88 6 70Q18 62 20 46Q22 26 40 26z'), L(GOLD_LIGHT, 'M60 26Q42 34 48 56Q50 72 44 78Q64 88 94 70Q82 62 80 46Q78 26 60 26z'),
                      L('#ffffff', petal(50, 26, 30, 11, 200), petal(50, 26, 30, 11, -20), leaf(50, 28, 30, 5, 120), leaf(50, 28, 30, 5, 60)), L('#f3dfe0', ell(50, 25, 6, 5))],
    'Satin bow': [L('#e39aa6', leaf(50, 44, 48, 6, 118), leaf(50, 44, 48, 6, 62)), L('#f2b9c2', petal(50, 42, 44, 17, 195), petal(50, 42, 44, 17, -15)), L('#e39aa6', petal(50, 42, 27, 7, 192), petal(50, 42, 27, 7, -12)), L('#f7d0d5', box(42, 33, 16, 18, 6))],
    'Flower wreath': [S(SAGE_DARK, 2.4, ell(50, 50, 35))] + [L(SAGE if i % 2 else SAGE_DARK, leaf(x, y, 15, 4, a + (55 if i % 2 else 115))) for i, (x, y, a) in enumerate(around(50, 50, 35, range(0, 360, 20)))]
                     + small_rose(25, 74, 12) + small_rose(41, 84, 10, '#e8d3c0', '#f6e9da', '#ffffff') + small_rose(16, 58, 8, '#e3b4a4', '#f1d0c0', '#fbe9dd') + small_rose(75, 25, 9),
    'Flower corner': [S(SAGE_DARK, 2.2, 'M12 92Q10 50 20 20Q50 8 92 12')] + [L(SAGE if i % 2 else SAGE_DARK, leaf(x, y, l, 5, a)) for i, (x, y, l, a) in enumerate((
                      (12, 88, 16, 60), (12, 74, 18, 20), (12, 72, 12, 160), (13, 58, 19, 35), (15, 46, 12, 165), (88, 12, 16, 30), (74, 11, 18, 70), (72, 11, 11, -70), (58, 11, 19, 55), (46, 13, 12, -75)))]
                     + small_rose(24, 24, 18) + small_rose(46, 18, 11, '#e8d3c0', '#f6e9da', '#ffffff') + small_rose(17, 46, 11, '#e3b4a4', '#f1d0c0', '#fbe9dd') + small_rose(62, 15, 7) + small_rose(14, 62, 7, '#e8d3c0', '#f6e9da', '#ffffff'),
    'Heart garland': [S('#b89a74', 1.6, 'M4 30Q50 66 96 30')] + [L(c, heart(x, y, s)) for c, x, y, s in (
                      ('#e2788c', 14, 56, 8), ('#f7c3ca', 32, 66, 9), ('#d9607a', 50, 72, 11), ('#f7c3ca', 68, 66, 9), ('#e2788c', 86, 56, 8))],
    'Love letter': [L('#f7ede0', box(8, 28, 84, 56, 3)), L('#efdfcc', poly(8, 82, 42, 54, 58, 54, 92, 82)), L('#fdf6ec', 'M8 30L46 60Q50 63 54 60L92 30z'), L('#d9607a', ell(50, 58, 10)), F('#f7c3ca', heart(50, 63.500, 5))],
    'Two hearts': [L('#d9607a', heart(38, 78, 28)), L('#ef93a3', heart(38, 71, 20)), L('#f7c3ca', heart(66, 90, 24)), L('#fde4e6', heart(66, 83, 16))]
}


BIG = 'x="-6" y="-6" width="112" height="112" filterUnits="userSpaceOnUse" color-interpolation-filters="sRGB"'
OPEN = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="-4 -4 108 108" width="108" height="108"><defs>'

PAPER = (OPEN +
         # one sheet: its shadow, and light on the edge where it was cut
         ''.join('<filter id="%s" x="-%s%%" y="-%s%%" width="%s%%" height="%s%%" color-interpolation-filters="sRGB">' % (i, m, m, 100 + 2 * m, 100 + 2 * m) +
         '<feGaussianBlur in="SourceAlpha" stdDeviation="1"/><feOffset dx=".5" dy="1.1"/>'
         '<feColorMatrix values="0 0 0 0 .16 0 0 0 0 .1 0 0 0 0 .08 0 0 0 .5 0" result="a"/>'
         '<feOffset in="SourceAlpha" dx=".6" dy=".7" result="b"/><feFlood flood-color="#fff" flood-opacity=".5"/>'
         '<feComposite in2="SourceAlpha" operator="in"/><feComposite in2="b" operator="out" result="c"/>'
         '<feMerge><feMergeNode in="a"/><feMergeNode in="SourceGraphic"/><feMergeNode in="c"/></feMerge></filter>' for i, m in (('s', 12), ('t', 60))) +
         # all of it: fibers
         '<filter id="p" ' + BIG + '><feTurbulence type="fractalNoise" baseFrequency="1.5 .9" numOctaves="1" seed="4"/>'
         '<feColorMatrix values="0 0 0 0 .2 0 0 0 0 .13 0 0 0 0 .1 .32 0 0 0 -.125" result="d"/>'
         '<feTurbulence type="fractalNoise" baseFrequency=".12" numOctaves="2" seed="9"/>'
         '<feColorMatrix values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 .5 0 0 0 -.21" result="e"/>'
         '<feMerge result="f"><feMergeNode in="d"/><feMergeNode in="e"/></feMerge><feComposite in="f" in2="SourceAlpha" operator="in" result="g"/>'
         '<feMerge><feMergeNode in="SourceGraphic"/><feMergeNode in="g"/></feMerge></filter>'
         '<filter id="o" ' + BIG + '><feGaussianBlur in="SourceAlpha" stdDeviation="1.3"/><feOffset dx=".5" dy="1.4"/>'
         '<feColorMatrix values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 .5 0" result="a"/>'
         '<feMerge><feMergeNode in="a"/><feMergeNode in="SourceGraphic"/></feMerge></filter>'
         '<filter id="b" ' + BIG + '><feGaussianBlur stdDeviation=".7"/></filter></defs>'
         '<g filter="url(#p)" stroke-linecap="round" stroke-linejoin="round" fill="none">')

DOODLE = (OPEN +
          # crayon: the paper shows between the strokes
          '<filter id="c" ' + BIG + '><feTurbulence type="fractalNoise" baseFrequency=".05 .55" numOctaves="2" seed="5"/>'
          '<feColorMatrix values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 3 0 0 0 -1.45" result="n"/>'
          '<feComposite in="n" in2="SourceAlpha" operator="in" result="m"/>'
          '<feMerge><feMergeNode in="SourceGraphic"/><feMergeNode in="m"/></feMerge></filter>'
          '<filter id="o" ' + BIG + '><feGaussianBlur in="SourceAlpha" stdDeviation="1"/><feOffset dx=".3" dy=".9"/>'
          '<feColorMatrix values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 .45 0" result="a"/>'
          '<feMerge><feMergeNode in="a"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>'
          '<g stroke-linecap="round" stroke-linejoin="round" fill="none">')

PEN = (OPEN +
       '<filter id="o" ' + BIG + '><feGaussianBlur in="SourceAlpha" stdDeviation="1.4"/>'
       '<feColorMatrix values="0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 .45 0" result="a"/>'
       '<feMerge><feMergeNode in="a"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>'
       '<g stroke-linecap="round" stroke-linejoin="round" fill="none" stroke="#fff">')

END = '</g></svg>'


def path(d, **a):
    return '<path d="%s"%s/>' % (d, ''.join(' %s="%s"' % (k.replace('_', '-'), v) for k, v in a.items()))


def paper(parts):
    if parts[0][0] == 'tape':
        out = '<g filter="url(#o)" opacity=".88">'
        for kind, d, color, w in parts:
            out += path(d, fill=color) if kind == 'tape' else path(d, stroke=color, stroke_width=w, opacity='.75', stroke_linecap='butt')
        return out + '</g>'

    # the edge, like a sticker that was cut out
    out = '<g filter="url(#o)" stroke="%s" fill="%s">' % (CREAM, CREAM)
    for kind, d, color, w in parts:
        if kind == 'sheet':
            out += path(d, stroke_width=6)
        elif kind == 'line' and d and (w > 1.55):
            out += path(d, stroke_width=n(w + 5.5), fill='none')
    out += '</g>'
    for kind, d, color, w in parts:
        if kind == 'sheet':
            b = bounds(d)
            out += path(d, fill=color, filter='url(#%s)' % ('s' if min(b[2] - b[0], b[3] - b[1]) > 24 else 't'))
        elif kind == 'soft':
            out += path(d, fill=color, opacity='.75', filter='url(#b)')
        elif kind == 'flat':
            out += path(d, fill=color)
        else:
            out += path(d, stroke=color, stroke_width=w)
    return out


def doodle(parts):
    white = ''
    color = ''
    ink = ''
    again = ''
    for kind, d, c, w in parts:
        twice = wobble(d, 5, 1.9, 17)
        d = wobble(d, 2)
        if kind == 'flat':
            white += path(d, stroke_width=8, fill='#fff')
            if c == INK:
                ink += path(d, fill=c)
            else:
                color += path(d, fill=c)
        elif kind == 'soft':
            color += path(d, fill=c, opacity='.8')
        elif kind == 'line':
            if c != '#ffffff':
                white += path(d, stroke_width=n(w + 6))
            ink += path(d, stroke=c, stroke_width=w)
            if c == INK and w > 2.1:
                again += path(twice, stroke=c, stroke_width=n(w * .4))
        else:
            white += path(d, stroke_width=n(w + 6))
            color += path(d, stroke=c, stroke_width=w)
            again += path(twice, stroke=c, stroke_width=n(w * .3))
    return ('<g filter="url(#o)" stroke="#fff">%s</g><g filter="url(#c)">%s</g>%s' % (white, color, ink) +
            ('<g opacity=".75">%s</g>' % again if again else ''))


def pen(lines):
    d = ''.join(lines)
    return '<g filter="url(#o)">%s%s</g>' % (path(wobble(d, 5, 2.4, 17), stroke_width=1.3), path(wobble(d, 2), stroke_width=3.4))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = ['/* The papercraft and hand-drawn stickers.',
           ' * Made by tools/generate-craft-stickers.py, do not change it here.', ' */', '']
    q = lambda s: '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
    # some compilers do not like very long lines
    cut = lambda s: '\n    '.join(q(s[i:i + 900]) for i in range(0, len(s), 900))

    heads = {}
    for name, head, art, draw in (('paper', PAPER, PAPER_ART, paper), ('wedding', PAPER, WEDDING_ART, paper), ('doodles', DOODLE, DOODLE_ART, doodle), ('pen', PEN, PEN_ART, pen)):
        out += ['#define %s_HEAD \\' % name.upper(), '    ' + (cut(head).replace('\n', ' \\\n') if head not in heads else heads[head]), '',
                'static const Sticker %s[] =' % name, '{']
        heads.setdefault(head, name.upper() + '_HEAD')
        for title, parts in art.items():
            body = draw(parts) + END
            out.append('  { NC_("sticker", %s), 108, 108, %s_HEAD\n    %s },' % (q(title), name.upper(), cut(body)))
            if len(sys.argv) > 1:
                with open(os.path.join(sys.argv[1], '%s-%s.svg' % (name, title.replace(' ', '_'))), 'w') as f:
                    f.write(head + body)
        out[-1] = out[-1][:-1]
        out += ['};', '']

    with open(os.path.join(here, '..', 'app', 'display', 'gimpeasystickers-craft.h'), 'w', newline='\n') as f:
        f.write('\n'.join(out))
    print(len(PAPER_ART), len(WEDDING_ART), len(DOODLE_ART), len(PEN_ART))


main()
