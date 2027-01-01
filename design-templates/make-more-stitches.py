# Bookmarks with Romanian cross-stitch. make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
rules:   the patterns are old ones that belong to everybody. Each is counted in stitches: column 0 is the middle, row 0 the top.
         Every color is a layer of its own, so that people can give it another one
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | templates of the user's wife | created
"""

CLOTH, THREAD_RED, THREAD_BLACK = '#ede3d2', '#cf1f2e', '#221d1f'
CELL = 18.5


def cloth(a, w, h, color=CLOTH):
    """Aida cloth, with threads that hang out above and below and a small step at each corner"""
    n, e = 46, 26
    poly(a, [(e, n), (w - e, n), (w - e, 4), (w - 4, 4), (w - 4, h - 4), (w - e, h - 4), (w - e, h - n), (e, h - n)][:0] or
         [(n, 30), (w - n, 30), (w - n, n + 14), (w - 12, n + 14), (w - 12, h - n - 14), (w - n, h - n - 14), (w - n, h - 30), (n, h - 30), (n, h - n - 14), (12, h - n - 14), (12, n + 14), (n, n + 14)], color)
    for i in range(int((w - 2 * n) / 5)):
        x = n + 2 + i * 5
        for y0, s in ((34, -1), (h - 34, 1)):
            stroke(a, [(x, y0), (x + a.r.uniform(-3, 3), y0 + s * a.r.uniform(18, 29))], a.r.choice((color, dark(color, .12), light(color, .4))), 3)
    for i in range(int((h - 2 * n - 40) / 6)):
        y = n + 20 + i * 6
        for x0, s in ((14, -1), (w - 14, 1)):
            stroke(a, [(x0, y), (x0 + s * a.r.uniform(5, 11), y + a.r.uniform(-2, 2))], a.r.choice((dark(color, .1), light(color, .4))), 3)
    # the weave, and the holes between its squares
    d = []
    x = w / 2 - CELL / 2 - 15 * CELL
    while x < w - 20:
        d.append('M%.1f %dV%d' % (x, n + 18, h - n - 18))
        x += CELL
    y = 74
    while y < h - 66:
        d.append('M18 %.1fH%d' % (y, w - 18))
        y += CELL
    a.path(''.join(d), 'none', light(color, .5), 5, .5)
    a.path(''.join(d), 'none', dark(color, .16), 1.3, .55)
    holes = []
    x = w / 2 - CELL / 2 - 15 * CELL
    while x < w - 20:
        y = 74
        while y < h - 66:
            holes.append('M%.1f %.1fh.1' % (x, y))
            y += CELL
        x += CELL
    a.path(''.join(holes), 'none', dark(color, .42), 3.4, .8)


def crosses(a, cells, color, w, top, shift=0.0):
    """cells: (column, row)"""
    under, over = [], []
    for c, r in sorted(set(cells)):
        x, y = w / 2 + (c + shift) * CELL, top + r * CELL
        k = CELL * .44
        j = lambda: a.r.uniform(-.8, .8)
        under.append('M%.1f %.1fL%.1f %.1f' % (x - k + j(), y - k + j(), x + k + j(), y + k + j()))
        over.append('M%.1f %.1fL%.1f %.1f' % (x + k + j(), y - k + j(), x - k + j(), y + k + j()))
    for d, tone in ((under, dark(color, .22)), (over, color)):
        a.path(''.join(d), 'none', dark(color, .5), 6.6, .35)
        a.path(''.join(d), 'none', tone, 5.4)
        a.path(''.join(d), 'none', light(color, .3), 1.3, .55)


def both(cells, axis=0):
    """The same on the other side"""
    return list(cells) + [(2 * axis - c if isinstance(axis, int) else int(2 * axis) - c, r) for c, r in cells]


def diamond(c, r, n, hole=False):
    return [(c + u, r + v) for u in range(-n, n + 1) for v in range(-n, n + 1) if abs(u) + abs(v) <= n and not (hole and u == v == 0)]


def stitched(name, red, black, rows, red_cloth=False, shift=0.0):
    d = Board(MARK, '#ffffff')
    w, h = MARK
    d.art('Cloth', lambda a: cloth(a, w, h), 0, seed=4)
    top = 74 - CELL / 2 + CELL * round((h - rows * CELL - 130) / 2 / CELL + 1)
    d.art('Red thread', lambda a: crosses(a, red, THREAD_RED, w, top, shift), 0, seed=5)
    d.art('Black thread', lambda a: crosses(a, black, THREAD_BLACK, w, top, shift), 0, seed=6)
    return d


def chain():
    """Coils in a band that crosses itself, with diamonds"""
    red, black = [], [(c, 0) for c in range(-3, 4)] + [(c, 76) for c in range(-3, 4)]
    side = []
    for k in range(4):
        side += [(-4 - k, 1 + k), (-4 - k, 75 - k)]
    for m in (10, 38, 66):
        red += diamond(0, m, 2, True)
        for s in (-1, 1):
            side += [(-7, m + s * v) for v in range(1, 7)]
            side += [(c, m + s) for c in range(-7, -2)]
            side += [(-2, m + s * 2), (-2, m + s * 3), (-2, m + s * 4), (-3, m + s * 5), (-4, m + s * 5), (-5, m + s * 5), (-5, m + s * 4), (-5, m + s * 3), (-4, m + s * 3)]
    for m in (24, 52):
        side += [(-k, m - k) for k in range(8)] + [(-k, m + k) for k in range(8)]
        red += diamond(0, m - 5, 3) + diamond(0, m + 5, 3) + diamond(-5, m, 3) + diamond(5, m, 3)
    red += [(c, r) for c in (-9, 9) for r in range(0, 77, 2)]
    return red, black + both(side), 77


def butterflies():
    half = {1: (-7, -6, -5, -4, -3, -2), 2: (-7, -6, -5, -4, -2), 3: (-6, -5, -3, -2), 4: (-5, -4, -3, -2), 5: (-5, -4, -3), 6: (-5, -4)}
    red, black = [], []
    for m in range(6, 76, 16):
        red += [(c - 1, m + s * k) for k, cs in half.items() for c in cs for s in (-1, 1)]
        if m + 4 < 76:
            red += [(1 - c, m + 4 + s * k) for k, cs in half.items() for c in cs for s in (-1, 1)]
    for r in range(2, 79):
        t = (r - 2) % 8
        black.append((2 - t if t <= 4 else t - 6, r))
    black += [(c, r) for c in (-10, 10) for r in range(0, 81, 2)]
    return red, black, 81


def vine():
    red, black = [], []
    for i, b in enumerate(range(8, 69, 12)):
        unit = [(-3, b + v) for v in range(-3, 3)] + [(-2, b + 3)]
        unit += [(-1, b + 2), (-1, b + 1), (-1, b), (0, b - 1), (1, b - 2), (2, b - 3), (3, b - 4), (4, b - 4), (5, b - 4), (6, b - 3), (7, b - 2), (7, b - 1), (7, b), (7, b + 1), (6, b + 2)]
        unit += [(-5, b + v) for v in range(-3, 3)] + [(-8, b + v) for v in range(-2, 2)]
        unit += [(-8, b - 6), (-7, b - 6), (-7, b - 5), (-6, b - 5), (-6, b - 4), (-7, b - 4), (-7, b - 3), (-7, b + 2), (-6, b + 3), (-5, b + 4), (-4, b + 4), (-3, b + 4), (-3, b + 5)]
        if i == 0:
            unit += [(-2, b - 4), (-1, b - 5), (0, b - 6), (1, b - 7), (2, b - 8), (3, b - 8)]
        if b < 68:
            unit += [(-1, b + 4), (-1, b + 5), (-1, b + 6), (0, b + 7), (1, b + 8)]
        ball = [(4 + u, b + v) for u in range(-2, 3) for v in range(-2, 3) if abs(u) + abs(v) < 4]
        if i % 2:
            unit, ball = [(-1 - c, r) for c, r in unit], [(-1 - c, r) for c, r in ball]
        black += unit
        red += ball
    red += [(c, r) for c in (-11, 10) for r in range(-2, 76, 2)]
    return [(c, r + 2) for c, r in red], [(c, r + 2) for c, r in black], 78


def hearts_folk():
    red, side = [], []
    heart_ = [(-2, 0), (-1, 0), (1, 0), (2, 0)] + [(c, 1) for c in range(-3, 4)] + [(c, 2) for c in range(-2, 3)] + [(-1, 3), (0, 3), (1, 3), (0, 4)]
    red += heart_ + [(c, 84 - r) for c, r in heart_]
    for m in (8, 42, 76):
        red += [(-1, m - 1), (1, m - 1), (0, m), (-1, m + 1), (1, m + 1)]
        for s in (-1, 1):
            side += [(-3, m + s), (-4, m + s), (-5, m + s * 2), (-5, m + s * 3), (-6, m + s * 3), (-6, m + s * 4)]
        side += [(-5, m), (-6, m), (-7, m)]
    for top, s in ((8, 1), (42, 1), (42, -1), (76, -1)):
        side += [(c, top + s * r) for c, r in ((-2, 2), (-1, 3), (-1, 4), (-1, 5), (-2, 6), (-3, 7), (-4, 8), (-5, 8), (-6, 8), (-7, 7), (-3, 9), (-7, 9), (-8, 10), (-9, 11), (-9, 12), (-9, 13), (-8, 14), (-7, 15), (-6, 16), (-6, 17), (-5, 17), (-5, 13), (-5, 14), (-6, 14), (-6, 15))]
    for m in (25, 59):
        for c, rows in ((-4, (-2, -1, 1, 2)), (-3, range(-3, 4)), (-2, (-1, 0, 1)), (-1, (0,))):
            red += [(k * c, m + r) for r in rows for k in (-1, 1)]
    for c, rows in ((-8, (-2, -1, 1, 2)), (-9, range(-3, 4)), (-10, (-1, 0, 1)), (-11, (0,))):
        red += [(k * c, 42 + r) for r in rows for k in (-1, 1)]
    return red, both(side), 85


@design
def stitch_chain():
    red, black, rows = chain()
    stitched('chain', red, black, rows).save('bookmark', 'stitch-chain', 300)


@design
def stitch_butterflies():
    red, black, rows = butterflies()
    stitched('butterflies', red, black, rows).save('bookmark', 'stitch-butterflies', 300)


@design
def stitch_vine():
    red, black, rows = vine()
    stitched('vine', red, black, rows, shift=.5).save('bookmark', 'stitch-vine', 300)


@design
def stitch_hearts():
    red, black, rows = hearts_folk()
    stitched('hearts', red, black, rows).save('bookmark', 'stitch-hearts', 300)


def folk_band(m):
    """Diamonds between two lines, around row m"""
    red, black = [], []
    for c in (-10, 0, 10):
        red += diamond(c, m, 4, True)
        black += [p for p in diamond(c, m, 6) if abs(p[0] - c) + abs(p[1] - m) == 6]
    for c in (-5, 5):
        red += diamond(c, m - 5, 1) + diamond(c, m + 5, 1)
    red = [p for p in red if abs(p[0]) < 14]
    black = [p for p in black if abs(p[0]) < 14]
    for r in (m - 9, m + 9):
        black += [(c, r) for c in range(-13, 14)]
    for r in (m - 11, m + 11):
        red += [(c, r) for c in range(-12, 14, 2)]
    return red, black


def folk_quote(name, rows):
    red, black = [], []
    for m in (12, 76):
        r, b = folk_band(m)
        red += r
        black += b
    d = stitched(name, red, black, 89)
    for text, font_name, size, c, y, maxw in rows:
        d.ink(text, font_name, size, c, 300, y, maxw=maxw, v='middle')
    d.save('bookmark', name, 300)


@design
def folk_have_a_book():
    folk_quote('folk-have-a-book', (('Ai carte,', GARAMOND_IT, 150, THREAD_BLACK, 780, 460), ('ai parte.', GARAMOND_IT, 176, THREAD_RED, 940, 470), ('PROVERB ROMÂNESC', SANS, 27, THREAD_BLACK, 1100, 400)))


@design
def folk_drop_by_drop():
    folk_quote('folk-drop-by-drop', (('Picătură', GARAMOND_IT, 130, THREAD_BLACK, 720, 460), ('cu picătură', GARAMOND_IT, 110, THREAD_BLACK, 840, 460), ('se face lacul.', GARAMOND_IT, 130, THREAD_RED, 980, 470), ('PROVERB ROMÂNESC', SANS, 27, THREAD_BLACK, 1110, 400)))
