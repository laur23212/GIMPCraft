# More weddings: each design has one idea of its own, and none of them is another bunch of flowers.
# make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: make-wedding-templates.py has the first seven sets
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more weddings | created
"""

LINEN, GOLD = '#f6f0e4', '#c9a25a'


# ---- blue tiles ----

def tile(a, x, y, s, kind=0, blue='#24508f', white='#fbfaf5'):
    """One painted tile, x and y are its corner"""
    def draw():
        box(a, 1, 1, 98, 98, white)
        pale, yellow = '#8fb0d6', '#e6b64a'
        if kind == 0:
            for t in range(0, 360, 90):
                a.shape([polar(50, 50, t, 7), polar(50, 50, t - 20, 24), polar(50, 50, t, 40), polar(50, 50, t + 20, 24)], blue)
                a.shape([polar(50, 50, t + 45, 9), polar(50, 50, t + 32, 26), polar(50, 50, t + 45, 34), polar(50, 50, t + 58, 26)], pale)
                q = polar(50, 50, t + 45, 70.7)
                disc(a, *q, 30, 'none', blue, 3.4)
                disc(a, *q, 21, blue)
                disc(a, *q, 11, yellow)
            disc(a, 50, 50, 8, yellow, blue, 2.5)
        elif kind == 1:
            for t in range(0, 360, 90):
                q = polar(50, 50, t + 45, 70.7)
                disc(a, *q, 48, 'none', blue, 4)
                disc(a, *q, 40, 'none', pale, 3)
                for d in (-22, 0, 22):
                    e = polar(*q, t + 225 + d, 34)
                    a.leaf(*q, t + 225 + d, 34, blue, .3, 0, half=False)
            for t in range(0, 360, 45):
                a.leaf(50, 50, t, 20 if t % 90 else 27, yellow if t % 90 else blue, .4, 0, half=False)
    at(a, x, y, draw, s / 100)


def tiled_border(a, w, h, nx, ny, deep=1):
    sx, sy = w / nx, h / ny
    for i in range(nx):
        for j in range(ny):
            if min(i, j, nx - 1 - i, ny - 1 - j) < deep:
                tile(a, i * sx, j * sy, sx, (i + j) % 2)


def tile_page(size, nx, ny, blue='#24508f'):
    d = Board(size, '#dfe3e2')
    w, h = size
    s = w / nx
    inner = (s + 16, s + 16, w - 2 * s - 32, h - 2 * s - 32)

    def tiles(a):
        tiled_border(a, w, h, nx, ny)
        x, y, iw, ih = inner
        box(a, s, s, w - 2 * s, h - 2 * s, blue)
        box(a, *inner, '#fbfaf5')
        box(a, x + 12, y + 12, iw - 24, ih - 24, 'none', 0, '#8fb0d6', 3)
    d.art('Tiles', tiles, 0, seed=2)
    return d


@design
def tile_invitation():
    d = tile_page(CARD, 10, 14)
    blue, red = '#24508f', '#c2532d'
    d.lines(CW / 2, 440, (('WITH OUR FAMILIES', SANS, 38, blue, .3, 80), ('Inês', PLAY_IT, 230, blue, 0, 6), ('and', GARAMOND_IT, 84, red, 0, 18), ('Tomás', PLAY_IT, 230, blue, 0, 80), ('invite you to their wedding', GARAMOND_IT, 80, blue, 0, 64),
                          ('SATURDAY, 12 JUNE 2027', SANS, 46, red, .16, 26), ('five in the afternoon', GARAMOND, 70, blue, 0, 56), ('Quinta do Vale', PLAY, 84, blue, 0, 18), ('dinner and dancing in the courtyard', GARAMOND_IT, 66, blue, 0, 0)), maxw=980)
    d.save('card', 'tile-invitation', 300)


@design
def tile_menu():
    d = tile_page(MENU, 8, 18)
    blue, red = '#24508f', '#c2532d'
    rows = [('Menu', PLAY_IT, 200, blue, 0, 90)]
    for title, dishes in (('FIRST', ('Bread, olives, sheep’s cheese', 'Tomato soup, cold')), ('THEN', ('Grilled fish with lemon', 'Rice with clams')), ('LAST', ('Custard tarts, still warm', 'Coffee, port, more dancing'))):
        rows.append((title, SANS, 38, red, .3, 34))
        rows += [(x, GARAMOND, 66, blue, 0, 24 if i == 0 else 92) for i, x in enumerate(dishes)]
    rows.append(('12 June 2027', GARAMOND_IT, 58, red, 0, 0))
    d.lines(600, 560, rows, maxw=760)
    d.save('card', 'tile-menu', 300)


@design
def tile_table_number():
    d = tile_page((1200, 1500), 8, 10)
    d.ink('TABLE', SANS, 60, '#c2532d', 600, 400, letters=.4)
    d.ink('7', PLAY_IT, 640, '#24508f', 600, 780, v='middle')
    d.ink('Lisboa', GARAMOND_IT, 110, '#24508f', 600, 1110)
    d.save('card', 'tile-table-number', 300)


# ---- embroidery, as on a Romanian blouse ----

def stitches(a, x, y, cell, wide, rows, color_of):
    """color_of(column, row) says which thread, or None. Every stitch is a small cross"""
    paths = {}
    for i in range(wide):
        for j in range(rows):
            c = color_of(i, j)
            if c:
                u, v, k = x + i * cell, y + j * cell, cell * .82
                paths.setdefault(c, []).append('M%.1f %.1fl%.1f %.1fM%.1f %.1fl-%.1f %.1f' % (u, v, k, k, u + k, v, k, k))
    for c, p in paths.items():
        a.path(''.join(p), 'none', c, cell * .36, cap='round')


def star8(u, v, h):
    p, q = max(abs(u), abs(v)), min(abs(u), abs(v))
    return 1 <= q <= h and q + 1 <= p <= q + h


def folk_band(red, black, gold=None, period=28, rows=29):
    mid = rows // 2

    def color_of(i, j):
        u, v = (i % period) - period // 2, j - mid
        d = abs(u) + abs(v)
        far = (i % period) if i % period <= period // 2 else (i % period) - period
        e = abs(far) + abs(v)
        if j in (0, rows - 1):
            return black
        if j in (2, rows - 3):
            return red if i % 4 < 2 else None
        if abs(v) > mid - 4:
            return None
        if star8(u, v, 4):
            return red
        if u == 0 and v == 0:
            return black
        if d == 12:
            return black
        if d == 10 and (u % 2 == 0):
            return gold or red
        if e == 0 or e == 2:
            return red
        if e == 1:
            return gold or black
        if abs(v) in (8, 9, 10) and d > 13 and abs(far) <= 10 - abs(v):
            return red
        return None
    return color_of


@design
def folk_invitation():
    d = Board(CARD, '#f7f1e3')
    red, black, gold = '#b3202a', '#231c1c', '#d99a2b'

    def cloth(a):
        for k in range(0, CH, 9):
            a.path('M0 %dH%d' % (k, CW), 'none', '#e9dfc8', 1.6, .55)
        for k in range(0, CW, 9):
            a.path('M%d 0V%d' % (k, CH), 'none', '#e9dfc8', 1.6, .55)
        c = CW / 140
        band = folk_band(red, black, gold)
        for y in (70, CH - 70 - 29 * c):
            stitches(a, c * .1, y, c, 140, 29, lambda i, j: band(i, j))
        # the thin ones run down the sides
        def side(i, j):
            u, v = i - 4, j % 16 - 8
            if abs(u) + abs(v) == 4:
                return red
            if u == 0 and abs(v) <= 1 or v == 0 and abs(u) <= 1:
                return black
            if v == -8 and u == 0:
                return gold
        n = int((CH - 2 * (70 + 29 * c) - 60) / c)
        n -= n % 16 - 1
        top = CH / 2 - n * c / 2
        for x in (56, CW - 56 - 9 * c):
            stitches(a, x, top, c, 9, n, side)
    d.art('Embroidery', cloth, 0, seed=1)
    d.lines(CW / 2, 560, (('CU BUCURIE VĂ CHEMĂM', SANS, 42, red, .2, 70), ('Ileana', PLAY_IT, 220, black, 0, 0), ('& Matei', PLAY_IT, 220, black, 0, 70), ('se căsătoresc', GARAMOND_IT, 90, red, 0, 70), ('Sâmbătă, 21 august 2027, ora 15', GARAMOND, 72, black, 0, 22),
                          ('la biserica din deal,', GARAMOND, 72, black, 0, 14), ('apoi masă și joc până dimineața', GARAMOND_IT, 72, black, 0, 56), ('Răspundeți, vă rugăm, până la 1 iulie', SANS, 38, red, .06, 0)), maxw=1100)
    d.save('card', 'folk-invitation', 300)


@design
def folk_thanks():
    d = Board(WIDE_CARD, '#a81c26')
    cream = '#f9f1de'

    def cloth(a):
        c = 2100 / 196
        band = folk_band(cream, cream, '#f0b53a')
        for y in (60, 1500 - 60 - 29 * c):
            stitches(a, c * .1, y, c, 196, 29, band)
    d.art('Embroidery', cloth, 0, seed=1)
    d.ink('Vă mulțumim', PLAY_IT, 260, cream, 1050, 520, maxw=1700)
    d.ink('că ați dansat cu noi până dimineața', GARAMOND_IT, 100, cream, 1050, 830, maxw=1600)
    d.ink('ILEANA ȘI MATEI', SANS, 50, '#f0b53a', 1050, 990, letters=.3)
    d.save('card', 'folk-thank-you', 300)


# ---- black and gold ----

def deco(a, w, h, gold, inset=70):
    def fan(x, y, r, from_, to):
        n = 9
        for i in range(n + 1):
            t = from_ + (to - from_) * i / n
            stroke(a, [polar(x, y, t, r * .3), polar(x, y, t, r * (1 if i % 2 else .86))], gold, 5, soft=False)
            if i % 2 == 0:
                disc(a, *polar(x, y, t, r * .93), r * .022, gold)
        for q in (.3, .24, .16):
            a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1f' % (*polar(x, y, from_, r * q), r * q, r * q, *polar(x, y, to, r * q)), 'none', gold, 6)
    k = inset
    for z, width in ((k, 8), (k + 24, 3)):
        c = 150 - (z - k)
        p = []
        for (x, y, sx, sy) in ((z, z, 1, 1), (w - z, z, -1, 1), (w - z, h - z, -1, -1), (z, h - z, 1, -1)):
            q = [(x, y + sy * c), (x + sx * c * .5, y + sy * c), (x + sx * c * .5, y + sy * c * .5), (x + sx * c, y + sy * c * .5), (x + sx * c, y)]
            p += q if sx == sy else q[::-1]
        a.path('M' + 'L'.join('%.1f %.1f' % q for q in p) + 'Z', 'none', gold, width, cap='butt')
    fan(w / 2, k + 24, 250, 0, 180)
    fan(w / 2, h - k - 24, 250, 180, 360)
    for x, y in ((k + 36, k + 36), (w - k - 36, k + 36), (k + 36, h - k - 36), (w - k - 36, h - k - 36)):
        poly(a, [polar(x, y, t, 22) for t in range(0, 360, 90)], gold)


@design
def gold_invitation():
    d = Board(CARD, '#14181c')
    cream = '#f3e8cf'
    d.art('Gold', lambda a: deco(a, CW, CH, GOLD), 0, seed=1)
    d.lines(CW / 2, 440, (('AN EVENING IN BLACK AND GOLD', SANS, 38, GOLD, .22, 90), ('VIVIENNE', DECO, 200, cream, .06, 34), ('&', PLAY_IT, 130, GOLD, 0, 36), ('AUGUST', DECO, 200, cream, .06, 90), ('request the pleasure of your company', GARAMOND_IT, 70, cream, 0, 22), ('at their wedding', GARAMOND_IT, 70, cream, 0, 76),
                          ('31 DECEMBER, 7 PM', SANS, 54, GOLD, .18, 28), ('The Grand Hotel, winter garden', GARAMOND, 70, cream, 0, 0)), maxw=1120)
    d.save('card', 'gold-invitation', 300)


@design
def gold_menu():
    d = Board(MENU, '#14181c')
    cream = '#f3e8cf'
    d.art('Gold', lambda a: deco(a, 1200, 2700, GOLD), 0, seed=1)
    rows = [('MENU', DECO, 200, cream, .1, 90)]
    for title, dishes in (('SEVEN O’CLOCK', ('Oysters, champagne', 'Small things on toast')), ('EIGHT O’CLOCK', ('Beef, red wine, shallots', 'or mushrooms, for the kind')), ('MIDNIGHT', ('Chocolate and cherries', 'Fireworks, from the terrace'))):
        rows.append((title, SANS, 38, GOLD, .26, 36))
        rows += [(x, GARAMOND, 68, cream, 0, 24 if i == 0 else 100) for i, x in enumerate(dishes)]
    d.lines(600, 690, rows, maxw=880)
    d.save('card', 'gold-menu', 300)


@design
def gold_place_card():
    d = Board(PLACE, '#14181c')

    def lines_(a):
        box(a, 34, 34, 982, 532, 'none', 0, GOLD, 5)
        box(a, 48, 48, 954, 504, 'none', 0, GOLD, 2)
        for s, x in ((1, 48), (-1, 1002)):
            for i in range(7):
                t = -36 + i * 12
                stroke(a, [polar(x, 300, t if s > 0 else 180 - t, 40), polar(x, 300, t if s > 0 else 180 - t, 150 if i % 2 else 190)], GOLD, 4, soft=False)
            a.path('M%.1f %.1fA40 40 0 0 %d %.1f %.1f' % (x, 260, 1 if s > 0 else 0, x, 340), 'none', GOLD, 5)
    d.art('Gold', lines_, 0, seed=1)
    d.ink('Eleanor', PLAY_IT, 150, '#f3e8cf', 525, 270, v='middle', maxw=520)
    d.ink('TABLE THREE', SANS, 34, GOLD, 525, 400, letters=.3)
    d.save('card', 'gold-place-card', 300)


# ---- a drawn house ----

def cypress(a, x, y, s, color='#4c6448'):
    a.shape([(x, y - s), (x + s * .07, y - s * .7), (x + s * .1, y - s * .3), (x + s * .05, y), (x - s * .05, y), (x - s * .1, y - s * .3), (x - s * .07, y - s * .7)], color)
    a.shape([(x + s * .01, y - s * .95), (x + s * .07, y - s * .66), (x + s * .1, y - s * .3), (x + s * .045, y), (x + s * .02, y - s * .4)], dark(color, .22), opacity=.6)
    for i in range(12):
        v = a.r.uniform(.1, .85)
        a.line([(x - s * .05 * (1 - v * .4), y - s * v), (x - s * .02, y - s * (v + .07))], 4, 1.6, light(color, .28), opacity=.8)


@design
def villa_invitation():
    d = Board(CARD, '#fbf6ea')
    ink, rust, green = '#3b3a30', '#c0633a', '#4c6448'

    def land(a):
        y = 1660
        disc(a, 1120, 1130, 110, '#f6cf83')
        hills(a, 1420, 60, '#dfe3c3', 3, y + 200)
        hills(a, 1500, 50, '#c3cfa0', 4, y + 200, phase=2)
        for x, s in ((210, 130), (300, 100), (1300, 140), (1210, 96)):
            cypress(a, x, 1500, s, '#7d936a')
        # the house
        wall, shade_, roof = '#f3d9a8', '#dfb97e', '#c0633a'
        def windows(xs, top, w, h, round_=True):
            for x in xs:
                a.path(arch(x - w / 2, top, w, h) if round_ else box_path(x - w / 2, top, w, h), '#6f7f78')
                stroke(a, [(x, top + (w * .1 if round_ else 0)), (x, top + h)], '#f7ecd2', 4, soft=False)
                for s in (-1, 1):
                    box(a, x + s * w * .82 - w * .26, top + h * .16, w * .52, h * .84, '#6d8a70', 2)
        box(a, 400, y - 330, 700, 330, wall)
        box(a, 940, y - 330, 160, 330, shade_, opacity=.6)
        box(a, 640, y - 520, 220, 220, wall)
        box(a, 800, y - 520, 60, 220, shade_, opacity=.6)
        poly(a, [(366, y - 326), (430, y - 400), (1070, y - 400), (1134, y - 326)], roof)
        poly(a, [(612, y - 516), (680, y - 586), (820, y - 586), (888, y - 516)], roof)
        for x in range(410, 1110, 34):
            stroke(a, [(x + (750 - x) * .1, y - 396), (x, y - 330)], dark(roof, .22), 4, .7)
        for x in range(640, 880, 30):
            stroke(a, [(x + (750 - x) * .24, y - 582), (x, y - 520)], dark(roof, .22), 4, .7)
        windows((700, 800), y - 470, 40, 86)
        windows((470, 570, 930, 1030), y - 286, 46, 96)
        for i in range(5):
            x = 466 + i * 142
            a.path(arch(x - 46, y - 146, 92, 146), '#8b5f43' if i == 2 else '#5b4a3c')
        a.path(arch(716, y - 128, 68, 128), '#a8714c')
        # what grows around it
        for x, s in ((330, 420), (1180, 440), (250, 330), (1260, 340)):
            cypress(a, x, y + 6, s)
        a.shape([(-60, y + 30), (300, y - 14), (750, y + 6), (1200, y - 14), (CW + 60, y + 30), (CW + 60, CH + 60), (-60, CH + 60)], '#a9b980')
        a.shape([(700, y + 2), (800, y + 2), (850, y + 130), (1060, y + 280), (1330, CH + 60), (520, CH + 60), (640, y + 280), (680, y + 130)], '#f0dfb6')
        for i in range(9):
            for s in (-1, 1):
                v = i / 8
                x = 750 + s * (90 + v * 230) + v * v * 120
                yy = y + 30 + v * 380
                r = 20 + v * 44
                a.fern([(x, yy + r), (x + s * r * .2, yy), (x + s * r * .4, yy - r * 1.3)], '#7d936a', r * .5, 7, 3)
                for _ in range(4):
                    a.dot(x + a.r.uniform(-r, r) * .7, yy + a.r.uniform(-r, r) * .6, r * .13, a.r.choice(('#d9869a', '#f4c5c9', '#fbf6ea')))
        for x0, x1, yy in ((300, 716, y - 210), (784, 1200, y - 210)):
            light_chain(a, x0, yy + 150, x1, yy + 150, 34, 9, ('#ffe6a0',), ink, 9, 3)
    d.art('The house', land, 0, seed=8)
    d.lines(CW / 2, 170, (('COME TO TUSCANY WITH US', SANS, 40, rust, .26, 60), ('Giulia & Henrik', EDIT_IT, 230, ink, 0, 40), ('are getting married', EDIT, 92, green, 0, 60), ('20 JUNE 2027', SANS, 58, rust, .2, 26), ('Three days, one long table, no phones', GARAMOND, 70, ink, 0, 0)), maxw=1240)
    d.save('card', 'villa-invitation', 300)


# ---- the newspaper ----

@design
def wedding_paper():
    d = Board(PAGE_A4, '#f4eee0')
    ink, w = '#1c1a17', 1654
    m, inner = 90, 1654 - 180
    d.ink('The Wedding Times', BLACKLETTER, 190, ink, w / 2, 90, maxw=inner)
    y = int(d.last[3]) + 34
    d.rect(m, y, inner, 8, ink, 'Line')
    d.rect(m, y + 72, inner, 3, ink, 'Line')
    d.ink('SATURDAY, 5 JUNE 2027', SAIRA, 34, ink, m, y + 40, 'left', 'middle', letters=.06)
    d.ink('THE ONLY ISSUE', SAIRA, 34, ink, w / 2, y + 40, v='middle', letters=.06)
    d.ink('FREE, LIKE THE BAR', SAIRA, 34, ink, w - m, y + 40, 'right', 'middle', letters=.06)
    d.ink('SHE SAID YES', ABRIL, 200, ink, w / 2, y + 112, fit=inner)
    y = int(d.last[3]) + 40
    d.ink('Nora and Felix marry today. Families relieved.', PLAY_IT, 62, ink, w / 2, y, maxw=inner)
    y = int(d.last[3]) + 40
    d.rect(m, y, inner, 3, ink, 'Line')
    y += 30
    d.picture('stock-long-table', 480, y, 694, 620, 'rect', (3, ink), focus=(.4, .5), gray=True)
    d.ink('The table, one hour before you sat down at it.', GARAMOND_IT, 34, ink, 827, y + 640, maxw=690)
    left = ('How they met', 'Both wanted the last\nseat on the 8.14 train.\nHe stood up. She says\nhe also dropped his\nlunch on her shoes.\n\nFive years later the\nshoes are still here,\nand so is he.')
    right = ('The weather', 'Sunny in the morning,\ntears around two,\nwarm all evening.\n\nAfter midnight, loud\nsinging from the north\nside of the garden.\nTake a jacket.')
    for x, (title, text) in ((m, left), (1204, right)):
        d.ink(title, ABRIL, 60, ink, x, y, 'left', maxw=360)
        d.rect(x, int(d.last[3]) + 20, 360, 3, ink, 'Line')
        d.ink(text, GARAMOND, 42, ink, x, d.last[3] + 46, 'left', maxw=360, spacing=.02)
    y += 716
    d.rect(m, y, inner, 8, ink, 'Line')
    y += 40
    d.ink('Today', ABRIL, 72, ink, m, y, 'left')
    yy = y + 110
    for time, what in (('2.00', 'The ceremony, bring a tissue'), ('3.00', 'Photos, and something cold'), ('5.30', 'Dinner. Speeches, mostly short'), ('8.00', 'First dance, then everybody'), ('11.00', 'Soup, for those who need it')):
        d.ink(time, SAIRA, 46, ink, m, yy + 24, 'left', 'middle')
        d.ink(what, GARAMOND, 46, ink, m + 130, yy + 24, 'left', 'middle', maxw=560)
        d.rect(m, yy + 62, 700, 2, '#a59a85', 'Line')
        yy += 78
    x = 860
    d.rect(x, y, 704, 500, ink, 'Box')
    d.ink('Small ads', ABRIL, 60, '#f4eee0', x + 40, y + 36, 'left')
    d.ink('LOST: one bachelor. Do not return.\nWANTED: dancers. Experience not needed.\nFOUND: an earring, near the cake.\nFOR SALE: the groom’s old sofa. Please.\nTHANKS: to Mum, for everything,\nand to Dad, for the driving.', GARAMOND, 42, '#f4eee0', x + 40, y + 134, 'left', maxw=624, spacing=.06)
    y += 540
    d.rect(m, y, inner, 3, ink, 'Line')
    d.ink('Crossword on page two, if somebody makes a page two.', GARAMOND_IT, 38, ink, w / 2, y + 24, maxw=inner)
    d.save('document', 'wedding-newspaper', 200)


# ---- a boarding pass ----

@design
def boarding_pass():
    d = Board((2100, 1000), '#e9d5c3')
    navy, coral_, paper = '#1f3a56', '#e2674a', '#fffaf0'

    def ticket(a):
        shade(a, 90, 110, 1920, 780, 40, 20, .2)
        box(a, 90, 110, 1920, 780, paper, 40)
        clipped(a, box_path(90, 110, 1920, 780, 40), lambda: box(a, 90, 110, 1920, 150, navy))
        for y in (110, 890):
            disc(a, 1490, y, 34, '#e9d5c3')
        a.path('M1490 160V850', 'none', '#b8a998', 6, dash='4 20')
        a.path('M640 440C800 350 960 350 1110 440', 'none', coral_, 5, dash='2 16')
        at(a, 876, 372, lambda: a.path('M-46 0L-12 -8L4 -46H16L12 -10L38 -10L50 -26H58L52 0L58 26H50L38 10L12 10L16 46H4L-12 8Z', coral_), 1.1, 180)
        x = 1590
        for i in range(44):
            wide = a.r.choice((3, 5, 8))
            if x + wide > 1910:
                break
            box(a, x, 700, wide, 120, navy)
            x += wide + a.r.choice((3, 5, 7))
        a.path(heart_path(1910, 186, 32), coral_)
    d.art('Ticket', ticket, 0, seed=4)
    d.ink('BOARDING PASS', SAIRA, 76, paper, 150, 186, 'left', 'middle', letters=.12)
    d.ink('SAVE THE DATE', SAIRA, 54, paper, 1590, 186, 'left', 'middle', letters=.06)
    grey = '#8a7f74'
    for label, value, x, y, size in (('FROM', 'YOU', 150, 320, 190), ('TO', 'US', 1160, 320, 190)):
        d.ink(label, SANS, 34, grey, x, y, 'left', letters=.14)
        d.ink(value, GOTHIC, size, navy, x, y + 60, 'left')
    for label, value, x in (('PASSENGER', 'You, and one more', 150), ('FLIGHT', 'M & A 2027', 610), ('DATE', '17 JULY', 930), ('GATE', 'The old pier', 1160)):
        d.ink(label, SANS, 30, grey, x, 610, 'left', letters=.12)
        d.ink(value, SAIRA, 56, navy, x, 656, 'left', maxw=410)
    d.ink('Mara & Adrian are getting married. Tickets home are your own problem.', EDIT_IT, 54, coral_, 150, 780, 'left', maxw=1270)
    d.ink('Mara &\nAdrian', EDIT_IT, 130, navy, 1590, 320, 'left', maxw=340)
    d.ink('17 JULY 2027', SAIRA, 50, coral_, 1590, 620, 'left')
    d.save('card', 'boarding-pass', 300)


# ---- one real flower ----

@design
def camellia_invitation():
    d = Board((1000, 1400), '#f6d9d5')
    red, ink = '#a5122b', '#5a1020'
    d.ink('Ana', PLAY_IT, 330, red, 500, 90, fit=620)
    d.ink('Luca', PLAY_IT, 330, red, 500, 975, fit=700)
    d.place('camellia', 255, 385, 490, turn=-8, shadow=(0, 16, '#7a1020', 22, .35))
    d.ink('5 JUNE\n2027', SAIRA, 46, ink, 80, 640, 'left', 'middle', letters=.06)
    d.ink('5 PM\nSHARP', SAIRA, 46, ink, 920, 640, 'right', 'middle', letters=.06)
    d.ink('are getting married in the garden of Casa Rossa', GARAMOND_IT, 44, ink, 500, 1300, maxw=860)
    d.save('card', 'camellia-invitation', 200)


@design
def white_flower_date():
    d = Board((1400, 1000), '#33483a')
    cream = '#f7f3e6'
    d.place('cosmosw', 40, 130, 720, turn=14, shadow=(0, 18, '#0c150f', 26, .45))
    d.ink('Save\nthe date', EDIT_IT, 220, cream, 790, 170, 'left', spacing=-.2, maxw=560)
    d.ink('MARIA & PAUL', SANS, 42, '#e8c35a', 796, 600, 'left', letters=.2, maxw=540)
    d.ink('Saturday, 28 August 2027', GARAMOND, 54, cream, 796, 676, 'left', maxw=540)
    d.ink('A proper invitation follows', GARAMOND_IT, 48, cream, 796, 756, 'left', maxw=540)
    d.save('card', 'white-flower-save-the-date', 200)


# ---- the seventies ----

@design
def seventies_wedding():
    d = Board(CARD, '#fbeed3')
    brown, tones = '#5a2a18', ('#d9482b', '#ee8a2c', '#f5bd4a', '#8c9a4b')

    def rainbow(a):
        for i, c in enumerate(tones):
            r = 640 - i * 92
            a.path('M%.1f %dV%.1fA%d %d 0 0 1 %.1f %.1fV%d' % (CW / 2 - r, CH + 60, 1620, r, r, CW / 2 + r, 1620, CH + 60), 'none', c, 93, cap='butt')
        for x, y, s, c in ((170, 220, 100, tones[1]), (1330, 220, 100, tones[0]), (150, 1000, 74, tones[3]), (1350, 1000, 74, tones[2])):
            a.path(petal_path(x, y, 7, s, .3), c)
            disc(a, x, y, s * .3, '#fbeed3')
        a.path(heart_path(CW / 2, 1620, 90), tones[0])
    d.art('Rainbow', rainbow, 0, seed=3)
    d.ink('J + T', GROOVY, 190, brown, CW / 2, 1800, maxw=430)
    d.ink('Love is', GROOVY, 200, brown, CW / 2, 150)
    d.ink('all around', GROOVY, 230, tones[0], CW / 2, 350, fit=1080)
    d.ink('SO JANE AND TOM ARE GETTING MARRIED', SOFT, 50, brown, CW / 2, 610, maxw=1060)
    d.ink('7 August, 4 pm · Sunflower Farm\nFlares welcome, shoes optional', SOFT_IT, 66, brown, CW / 2, 700, maxw=1000, spacing=.05)
    d.save('card', 'seventies-wedding', 300)


# ---- winter ----

@design
def winter_wedding():
    d = Board(CARD, '#1f3a35')
    cream, gold = '#f6efdd', '#d9b36a'

    def wood(a):
        glow(a, CW / 2, 1700, 900, '#e8b45a', .35)
        for i in range(90):
            a.dot(a.r.uniform(0, CW), a.r.uniform(0, 1700), a.r.uniform(2, 7), '#ffffff', a.r.uniform(.35, .9))
        for x, s, c in ((120, 760, '#2f5a4e'), (330, 560, '#3a6a5a'), (1380, 780, '#2f5a4e'), (1170, 580, '#3a6a5a'), (-10, 520, '#477a68'), (1510, 540, '#477a68')):
            fir(a, x, 1960, s, c, '#f3f6f2')
        a.shape([(-60, 1930), (300, 1880), (750, 1920), (1200, 1880), (CW + 60, 1930), (CW + 60, CH + 60), (-60, CH + 60)], '#eef3ef')
        for x, h in ((560, 190), (650, 280), (750, 350), (850, 260), (940, 180)):
            glow(a, x, 1900 - h - 60, 130, '#ffd98a', .6)
            a.candle(x, 1960, 62, h, '#fbf4e2')
        for p in ([(CW / 2 - 40, 1990), (560, 2010), (420, 1970)], [(CW / 2 + 40, 1990), (940, 2010), (1080, 1970)]):
            a.fern(p, '#3a6a5a', 60, 18, 7)
            a.berries(p, '#c43a3a', '#3a6a5a', 7, 13)
    d.art('Winter', wood, 0, seed=5)
    d.lines(CW / 2, 210, (('WHEN IT SNOWS', SANS, 42, gold, .3, 60), ('Elena', VIBES, 280, cream, 0, 0), ('& Mihai', VIBES, 280, cream, 0, 60), ('are getting married', GARAMOND_IT, 84, cream, 0, 60), ('SATURDAY, 18 DECEMBER · 4 PM', SANS, 46, gold, .14, 26), ('The wooden church in the valley,', GARAMOND, 68, cream, 0, 14), ('mulled wine for cold hands', GARAMOND_IT, 68, cream, 0, 0)), maxw=1150)
    d.save('card', 'winter-wedding', 300)


# ---- the day in small pictures ----

@design
def day_in_pictures():
    d = Board(CARD, '#fdfaf3')
    ink, blush, sage = '#33413a', '#eab7a8', '#8fa58a'
    ys = [600 + i * 262 for i in range(5)]

    def pictures(a):
        stroke(a, [(CW / 2, 540), (CW / 2, 1860)], '#cdbfa8', 5, dash='2 16')
        for i, y in enumerate(ys):
            x = 390 if i % 2 == 0 else 1110
            disc(a, x, y, 116, light(blush if i % 2 == 0 else sage, .5))
            disc(a, CW / 2, y, 17, blush if i % 2 == 0 else sage)
        # rings, glasses, plate, note, bus
        x, y = 390, ys[0]
        disc(a, x - 28, y + 14, 46, 'none', '#c9983a', 12)
        disc(a, x + 30, y + 14, 46, 'none', '#dfb45c', 12)
        poly(a, [(x + 30, y - 40), (x + 6, y - 64), (x + 18, y - 80), (x + 42, y - 80), (x + 54, y - 64)], '#bfe0ea', ink, 4)
        x, y = 1110, ys[1]
        for s, t in ((-1, 12), (1, -12)):
            at(a, x + s * 34, y + 76, lambda: drink(a, 0, 0, 150, 'coupe', '#f3cf7a', '#ffffff', ink, 5), 1, t * -1)
        x, y = 390, ys[2]
        disc(a, x, y, 66, '#ffffff', ink, 5)
        disc(a, x, y, 42, 'none', '#d8cdb8', 4)
        for s in (-1, 1):
            stroke(a, [(x + s * 90, y - 56), (x + s * 90, y + 60)], ink, 8)
        for q in (-10, 0, 10):
            stroke(a, [(x - 90 + q, y - 62), (x - 90 + q, y - 26)], ink, 4)
        a.shape([(x + 90, y - 62), (x + 106, y - 40), (x + 104, y - 6), (x + 90, y)], ink)
        x, y = 1110, ys[3]
        for px, py in ((x - 40, y + 48), (x + 40, y + 30)):
            disc(a, px, py, 22, ink, ry=17)
        stroke(a, [(x - 21, y + 46), (x - 21, y - 50), (x + 59, y - 68), (x + 59, y + 28)], ink, 9, soft=False)
        x, y = 390, ys[4]
        disc(a, x, y - 4, 52, '#f6d488')
        disc(a, x + 24, y - 20, 46, light(blush, .5))
        for px, py, r in ((x + 52, y - 50, 13), (x + 66, y + 10, 9), (x - 66, y - 52, 9)):
            twinkle(a, px, py, r * 1.6, '#c9983a')
        for p in ([(150, 420), (250, 290), (420, 235)], [(CW - 150, 420), (CW - 250, 290), (CW - 420, 235)]):
            a.eucalyptus(p, sage, 56, 9)
        for p in ([(250, 1960), (480, 2010), (720, 1985)], [(CW - 250, 1960), (CW - 480, 2010), (CW - 720, 1985)]):
            a.eucalyptus(p, sage, 50, 9)
    d.art('Pictures', pictures, 0, seed=6)
    d.ink('Our day', EDIT_IT, 220, ink, CW / 2, 230)
    for i, (time, what, more) in enumerate((('3 PM', 'We say yes', 'under the big oak'), ('4 PM', 'Glasses up', 'and photos on the lawn'), ('6 PM', 'Dinner', 'sit where your name is'), ('8 PM', 'Dancing', 'the band knows ABBA'), ('MIDNIGHT', 'The last bus', 'or stay until breakfast'))):
        x, side = (840, 'left') if i % 2 == 0 else (660, 'right')
        d.ink(time, SANS, 38, '#b8735c', x, ys[i] - 84, side, letters=.16)
        d.ink(what, EDIT, 96, ink, x, ys[i] - 34, side, maxw=520)
        d.ink(more, GARAMOND_IT, 56, ink, x, ys[i] + 62, side, maxw=520)
    d.save('card', 'day-in-pictures', 300)


# ---- for the friends ----

@design
def bridesmaid():
    d = Board(CARD, '#f9dfe0')
    wine, rose = '#8a2440', '#e0899a'

    def bows(a):
        for i in range(0, 26):
            box(a, i * 120, 0, 60, CH, '#f6d2d6', opacity=.7)
        a.path(scallop(170, 170, CW - 340, CH - 340, 80), '#fffaf5')
        a.bow(CW / 2, 330, 250, rose, 1.0)
        for s in (-1, 1):
            at(a, CW / 2 + s * 118, 1810, lambda: drink(a, 0, 0, 430, 'coupe', '#f5c9a2', '#fffaf5', wine, 8), 1, s * 9)
        for x, y, r in ((CW / 2, 1290, 26), (CW / 2 - 70, 1330, 14), (CW / 2 + 74, 1336, 16), (CW / 2 + 20, 1220, 12)):
            twinkle(a, x, y, r * 1.6, '#e2ab4a')
        for x in (CW / 2 - 118, CW / 2 + 118):
            a.path(heart_path(x + (30 if x > CW / 2 else -30), 1330, 20), rose)
    d.art('Bow and glasses', bows, 0, seed=2)
    d.ink('Will you be my', EDIT, 120, wine, CW / 2, 750)
    d.ink('bridesmaid?', VIBES, 290, wine, CW / 2, 900, maxw=1020)
    d.save('card', 'bridesmaid', 300)


@design
def just_married():
    d = Board(WIDE_CARD, '#bfe0e2')
    ink, red, cream = '#2c3440', '#d9473a', '#fff8ea'

    def road(a):
        cloud(a, 330, 330, 190, '#ffffff')
        cloud(a, 1800, 260, 160, '#ffffff')
        hills(a, 1010, 60, '#a9cf9a', 4)
        hills(a, 1110, 40, '#85b67e', 5, phase=2)
        box(a, -60, 1240, 2220, 320, '#59626e')
        for i in range(9):
            box(a, 40 + i * 260, 1390, 140, 16, '#f3e6c4')
        x, y = 1180, 1270
        # an old small car, seen from the side
        a.shape([(x - 520, y - 90), (x - 520, y - 230), (x - 430, y - 300), (x - 330, y - 470), (x - 160, y - 540), (x + 60, y - 540), (x + 200, y - 440), (x + 290, y - 320), (x + 450, y - 290), (x + 540, y - 210), (x + 540, y - 90), (x + 400, y - 60), (x - 420, y - 60)], red)
        a.shape([(x - 340, y - 310), (x - 262, y - 440), (x - 150, y - 486), (x - 80, y - 490), (x - 80, y - 310)], '#e9f6f7')
        a.shape([(x - 40, y - 310), (x - 40, y - 490), (x + 46, y - 486), (x + 140, y - 420), (x + 208, y - 310)], '#e9f6f7')
        a.path('M%d %dV%d' % (x - 60, y - 500, y - 90), 'none', dark(red, .22), 8)
        box(a, x - 20, y - 268, 76, 16, cream, 8)
        a.shape([(x - 524, y - 190), (x + 540, y - 190), (x + 540, y - 168), (x - 524, y - 168)], cream)
        for wx in (x - 320, x + 330):
            disc(a, wx, y - 60, 122, dark(red, .28))
            disc(a, wx, y - 40, 104, ink)
            disc(a, wx, y - 40, 58, cream)
            disc(a, wx, y - 40, 22, red)
        disc(a, x + 512, y - 232, 30, '#ffe9a8', cream, 8)
        box(a, x - 560, y - 110, 70, 30, '#d7dde0', 12)
        box(a, x + 500, y - 110, 70, 30, '#d7dde0', 12)
        # what follows it
        for k, (cx, cy, t) in enumerate(((330, 1282, 20), (450, 1330, -14), (250, 1370, 40), (540, 1262, 8))):
            stroke(a, [(x - 540, y - 90), ((cx + x - 540) / 2, cy - 20 - k * 8), (cx, cy)], ink, 4)
            at(a, cx, cy, lambda: (box(a, -34, -22, 68, 44, '#dfe5e8', 6), box(a, -34, -8, 68, 16, ('#f0b53a', '#e8899a', '#5fa39a', '#f0b53a')[k])), 1, t)
        for i in range(9):
            a.path(heart_path(560 - i * 48 + a.r.uniform(-10, 10), 1010 - i * 58 + a.r.uniform(-20, 20), 18 + i * 3), a.r.choice((red, '#e8899a', cream)))
        # flowers on the front
        for fx, fy, s, c in ((x + 400, y - 330, 44, cream), (x + 460, y - 306, 34, '#f4c5c9'), (x + 350, y - 336, 30, '#f4c5c9')):
            a.ranunculus(fx, fy, s, c)
    d.art('The car', road, 0, seed=6)
    d.ink('Just married!', SURF, 270, ink, 1050, 130, maxw=1500)
    d.ink('DRIVE SLOWLY, YOU HAVE ALL THE TIME IN THE WORLD', SAIRA, 60, ink, 1050, 500, letters=.06, maxw=1700)
    d.save('card', 'just-married', 300)


# ---- small signs for the day ----

@design
def unplugged_ceremony():
    d = Board(SIGN, '#e8ebe0')
    green = '#35503f'

    def leaves(a):
        for p, s in (([(-40, 420), (330, 220), (760, 130)], 150), ([(-60, 160), (300, 90), (620, -20)], 140), ([(1840, 1980), (1470, 2180), (1040, 2270)], 150), ([(1860, 2240), (1500, 2310), (1180, 2420)], 140)):
            a.sprig(p, '#7a9478', s, 12, .4, 44, thick=9)
            a.eucalyptus([(x, y + 40) for x, y in p], '#a9bda5', 74, 10)
        for x, y, s in ((210, 330, 90), (430, 220, 64), (1590, 2080, 90), (1370, 2190, 64)):
            a.anemone(x, y, s, '#fffdf7')
    d.art('Leaves', leaves, 0, seed=4)
    d.lines(900, 620, (('Be here', EDIT_IT, 400, green, 0, 20), ('with us', EDIT_IT, 400, green, 0, 110), ('We have a photographer for the pictures.', EDIT, 92, green, 0, 26), ('For the moment, we need you.', EDIT, 92, green, 0, 110), ('PHONES AWAY UNTIL THE KISS, PLEASE', SANS, 58, '#b06a4c', .14, 0)), maxw=1440)
    d.save('sign', 'unplugged-ceremony', 76)


@design
def cards_and_gifts():
    d = Board((2000, 1400), '#24434a')
    cream, peach = '#f8efdf', '#f0a988'

    def things_(a):
        a.path(notched(70, 70, 1860, 1260, 90), 'none', peach, 5)
        a.path(notched(98, 98, 1804, 1204, 80), 'none', cream, 2.5)
        x, y = 1000, 1190
        gift(a, x - 330, y, 240, 150, '#f0a988', cream)
        gift(a, x - 200, y - 195, 150, 110, '#8fb8a8', '#f0c050')
        gift(a, x + 90, y, 190, 210, '#e8c37a', '#c2532d')
        box(a, x - 60, y - 96, 170, 116, cream, 6, turn=-6)
        a.path(heart_path(x + 26, y - 40, 22), '#c2532d')
    d.art('Presents', things_, 0, seed=2)
    d.ink('Cards & gifts', VIBES, 330, cream, 1000, 190, maxw=1560)
    d.ink('YOU CAME, THAT WAS THE GIFT.\nBUT WE ARE CURIOUS PEOPLE.', SANS, 46, peach, 1000, 690, letters=.14, maxw=1300, spacing=.15)
    d.save('sign', 'cards-and-gifts', 100)


@design
def photo_guest_book():
    d = Board(SIGN, '#f3e4d4')
    ink, rust = '#43302a', '#b8553a'

    def desk(a):
        for x, y, t, c in ((400, 1790, -8, '#8fb8c8'), (900, 1730, 3, '#e8b45a'), (1400, 1800, 9, '#c98f9a')):
            def shot():
                shade(a, -190, -230, 380, 450, 4, 16, .22)
                box(a, -190, -230, 380, 450, '#fffdf8', 4)
                box(a, -162, -202, 324, 320, c)
                for s, skin, hair in ((-1, '#e8b890', '#4a2c20'), (1, '#c98a62', '#2a1c1a')):
                    a.shape([(s * 70 - 80, 118), (s * 70 - 60, 40), (s * 70, 20), (s * 70 + 60, 40), (s * 70 + 80, 118)], '#fffaf0' if s < 0 else '#33414f')
                    disc(a, s * 62, -44, 66, hair, ry=70)
                    disc(a, s * 62, -30, 50, skin, ry=58)
                    a.path('M%.1f -16q18 20 36 0' % (s * 62 - 18), 'none', dark(skin, .5), 5)
                    for e in (-18, 18):
                        disc(a, s * 62 + e, -40, 5, '#2a1c1a')
            at(a, x, y, shot, 1, t)
            tape(a, x, y - 235, 130, 46, '#e9cf9a', t + 4)
        camera(a, 900, 1230, 210, '#f7f2e6', ink)
    d.art('Photos', desk, 0, seed=3)
    d.ink('Take a photo', EDIT_IT, 330, rust, 900, 170, maxw=1500)
    d.ink('STICK IT IN THE BOOK. WRITE US SOMETHING\nWE CAN STILL READ IN FORTY YEARS.', SANS, 56, ink, 900, 580, letters=.08, maxw=1420, spacing=.18)
    d.ink('Funny faces count double', HAND, 130, rust, 900, 2160, maxw=1400)
    d.save('sign', 'photo-guest-book', 76)

