# Signs, lists, certificates, CVs, planners, menus, cards and logos. make-more-templates.py reads this file,
# it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""


# ---- signs for a door or a table ----

DOOR = (1754, 1240)     # A5 at 212 dpi


@design
def sign_closed():
    d = Board(DOOR, '#fbf8f1')
    ink, rose = '#2a2526', '#d98c93'

    def bow(a):
        a.path(wavy(110, 110, DOOR[0] - 220, DOOR[1] - 220, 13, 96), 'none', rose, 14)
        box(a, DOOR[0] / 2 - 160, 70, 320, 90, '#fbf8f1')
        a.bow(DOOR[0] / 2, 112, 170, rose, .75)
    d.art('Frame', bow, 0, seed=3)
    d.ink('SORRY, WE ARE', SANS, 60, ink, DOOR[0] / 2, 380, letters=.24)
    d.ink('CLOSED', BODONI, 330, ink, DOOR[0] / 2, 500, fit=1240, letters=.02)
    d.ink('the cake was too good', EDIT_IT, 92, rose, DOOR[0] / 2, 860)
    d.save('sign', 'closed', 212)


@design
def sign_open():
    d = Board(DOOR, '#fff7e2')
    ink = '#22463b'

    def frame(a):
        r = a.r
        w, h = DOOR
        for i in range(86):
            x = 110 + i * (w - 220) / 85
            for y in (96, h - 96):
                k = r.uniform(17, 25)
                a.line([(x + r.uniform(-3, 3), y - k), (x + r.uniform(-4, 4), y + k)], 13, 11, ink)
        for i in range(56):
            y = 140 + i * (h - 280) / 55
            for x in (96, w - 96):
                k = r.uniform(17, 25)
                a.line([(x - k, y + r.uniform(-3, 3)), (x + k, y + r.uniform(-4, 4))], 13, 11, ink)
        for x, s in ((330, 1), (w - 330, -1)):
            for t in (-120, -90, -60):
                a.leaf(x, 985, t, 130, '#e8893a' if t == -90 else ink, .42, .05, half=False)
            stroke(a, [(x, 985), (x, 1030)], ink, 9)
    d.art('Frame', frame, 0, seed=5)
    d.ink('OPEN', GROT, 460, ink, DOOR[0] / 2, 240, fit=1200, letters=-.03)
    d.ink('and happy about it', SURF, 130, '#e8893a', DOOR[0] / 2, 730)
    d.ink('Monday to Saturday, 9 - 18', SANS, 58, ink, DOOR[0] / 2, 965, letters=.04)
    d.save('sign', 'open', 212)


@design
def reserved():
    d = Board((1500, 1050), '#f6f2ea')
    ink, gold = '#26221f', '#a8843f'

    def lines(a):
        for k, w in ((50, 3), (64, 1.5)):
            a.path(notched(k, k, 1500 - 2 * k, 1050 - 2 * k, 70), 'none', gold, w)
        for s in (1, -1):
            a.olive([(750 + s * 40, 830), (750 + s * 170, 812), (750 + s * 300, 846)], '#7f8a62', '#5a5836', 60, 9, thick=4)
    d.art('Lines', lines, 0, seed=2)
    d.art('Label', lambda a: box(a, 575, 226, 350, 84, 'none', 42, ink, 2.5), 0)
    d.ink('TABLE 5', SANS, 36, ink, 750, 268, v='middle', letters=.2)
    d.ink('Reserved', EDIT, 280, ink, 750, 390, letters=-.02)
    d.ink('FOR THE POP FAMILY', SANS, 42, ink, 750, 690, letters=.22)
    d.save('sign', 'reserved', 300)


# ---- for the wall of a class or a kitchen ----

@design
def class_rules():
    d = Board(POSTER, '#fdf6e6')
    ink = '#2b2a3a'
    colors = ('#ff6b5b', '#ffb72e', '#45b87c', '#3f9be0', '#9a6be0')

    def pencils(a):
        n = 9
        for i in range(n):
            c = colors[i % 5]
            w = W / n
            x = i * w
            long = 330 + 70 * math.sin(i * 1.9)
            for up in (True, False):
                y0, s = (-30, 1) if up else (H + 30, -1)
                box(a, x + 8, y0 if up else y0 - long, w - 16, long, c)
                box(a, x + 8, y0 if up else y0 - long, (w - 16) / 3, long, light(c, .22))
                box(a, x + 8 + (w - 16) * 2 / 3, y0 if up else y0 - long, (w - 16) / 3, long, dark(c, .12))
                e = y0 + s * long
                poly(a, [(x + 8, e), (x + w - 8, e), (x + w / 2, e + s * 150)], '#f3d3a4')
                poly(a, [(x + w / 2 - 28, e + s * 101), (x + w / 2 + 28, e + s * 101), (x + w / 2, e + s * 150)], c)
    d.art('Pencils', pencils, 0)
    d.ink('In our class', PUFF, 230, ink, W / 2, 590, maxw=1500)
    for i, text in enumerate(('we say good morning', 'we ask when we do not know', 'mistakes are allowed', 'nobody eats lunch alone', 'we laugh a lot')):
        y = 900 + i * 176
        d.rect(250, y, W - 500, 138, colors[i], 'Label', 69)
        d.ink(text, BALOO, 78, '#ffffff', W / 2, y + 70, v='middle', maxw=1130)
    d.save('poster', 'in-our-class', 150)


@design
def kitchen_rules():
    d = Board(POSTER, '#fff4dc')
    red, green, ink = '#d8432b', '#4d7f4a', '#3a2418'

    def food(a):
        gingham_ = 74
        for i in range(int(W / gingham_) + 1):
            for j in range(4):
                if (i + j) % 2 == 0:
                    box(a, i * gingham_, H - 4 * gingham_ + j * gingham_, gingham_, gingham_, '#e9705a')
        # herbs and vegetables around the words
        a.lemon(230, 330, 330, '#f4c83c', 20)
        a.lemon(420, 480, 220, '#f4c83c', 0, True)
        for t in (150, 200):
            a.leaf(120, 260, t + 60, 170, green, .42)

        def tomato(x, y, s):
            a.shape([polar(x, y, k * 45, s * (.96 if k % 2 else 1.04)) for k in range(8)], red)
            a.shape([polar(x + s * .12, y + s * .2, k * 45, s * .8) for k in range(8)], dark(red, .12), opacity=.5)
            for k in range(6):
                a.leaf(x, y - s * .78, k * 60 + 12, s * .5, green, .3, half=False)
            a.line([(x - s * .5, y - s * .3), (x - s * .4, y - s * .5)], s * .1, s * .07, '#ffb3a0')
        tomato(1530, 340, 150)
        tomato(1340, 470, 100)

        def chili(x, y, s, t):
            p = [polar(*polar(x, y, t, s * u), t + 90, s * v) for u, v in ((0, 0), (.25, .1), (.55, .12), (.8, .02), (1.0, -.16))]
            a.line(p, s * .24, s * .03, '#c92a1c')
            a.line([p[0], polar(x, y, t + 190, s * .22)], s * .07, s * .05, green)
        chili(1470, 2090, 330, 190)
        chili(1610, 1990, 250, 215)

        def garlic(x, y, s):
            for dx in (-.42, .42, -.2, .2, 0):
                a.shape([(x + dx * s * .3, y - s * .7), (x + (dx + .36) * s, y - s * .05), (x + (dx + .3) * s, y + s * .55), (x + dx * s * .6, y + s * .72), (x + (dx - .3) * s, y + s * .55), (x + (dx - .36) * s, y - s * .05)],
                        mix('#fffaf0', '#e8d9d4', abs(dx) * 1.6), stroke='#d9c3bd', width=4)
            a.line([(x, y - s * .6), (x + s * .05, y - s * .95), (x + s * .16, y - s * 1.2)], s * .2, s * .1, '#e9dccb')
        garlic(280, 2010, 150)
        garlic(480, 2070, 105)
        a.sprig([(130, 1800), (190, 1500), (120, 1180)], green, 130, 12, .4, 46, thick=9)
        a.sprig([(W - 110, 1780), (W - 170, 1480), (W - 100, 1160)], '#6b8f57', 130, 12, .4, 46, thick=9)
    d.art('Food', food, 0, seed=9)
    d.ink('In this', SURF, 150, red, W / 2, 220)
    d.ink('kitchen', SURF, 300, red, W / 2, 400, maxw=760)
    y = 820
    for text in ('Taste before you add salt.', 'The cook does not wash up.', 'Nobody counts pancakes.', 'Dancing is allowed.', 'If it burned, it is crispy.', 'There is always one more chair.'):
        d.ink(text, SOFT_IT, 98, ink, W / 2, y, maxw=1180)
        y += 178
    d.save('poster', 'kitchen-rules', 150)


# ---- menus ----

@design
def bistro_menu():
    d = Board((1754, 2480), '#fdf3dc')
    brown, red, green = '#4a2417', '#d2452b', '#5f8a4e'

    def side(a):
        a.path(smooth([(1130, -40), (1060, 420), (1180, 860), (1070, 1330), (1190, 1800), (1080, 2520)]) + 'H1800V-40Z', brown)

        def pancake(x, y, s):
            disc(a, x, y + s * .3, s * 1.25, '#fdf3dc', ry=s * .3)
            for i in range(4):
                disc(a, x, y + s * (.16 - i * .17), s, '#d98f45', ry=s * .25)
                disc(a, x, y + s * (.11 - i * .17), s, '#f0b566', ry=s * .24)
            a.shape([(x - s * .6, y - s * .42), (x, y - s * .54), (x + s * .62, y - s * .42), (x + s * .7, y - s * .1), (x + s * .5, y + s * .1), (x + s * .4, y - s * .22), (x - s * .1, y - s * .2), (x - s * .2, y + s * .02), (x - s * .4, y - s * .2)], '#8a3d1c')
            box(a, x - s * .17, y - s * .7, s * .34, s * .2, '#ffe78f', s * .03)
        pancake(1440, 300, 200)

        def fish(x, y, s):
            a.shape([(x - s, y), (x - s * .5, y - s * .36), (x + s * .2, y - s * .34), (x + s * .7, y), (x + s * .2, y + s * .34), (x - s * .5, y + s * .36)], '#8fb9c4')
            poly(a, [(x + s * .6, y), (x + s * 1.1, y - s * .36), (x + s * .98, y), (x + s * 1.1, y + s * .36)], '#6d9dab')
            disc(a, x - s * .62, y - s * .06, s * .07, '#1d2a30')
            for i in range(4):
                a.path('M%.1f %.1fq%.1f %.1f 0 %.1f' % (x - s * .3 + i * s * .2, y - s * .17, s * .1, s * .17, s * .34), 'none', '#6d9dab', s * .03)
        disc(a, 1470, 780, 250, '#fdf3dc')
        disc(a, 1470, 780, 205, '#f1e2c2')
        fish(1450, 780, 160)
        a.lemon(1600, 900, 120, '#f4c83c', 0, True)
        a.sprig([(1330, 920), (1420, 960), (1530, 940)], green, 50, 8, .4, 46, thick=5)

        x, y = 1440, 1300
        a.path('M%d %dH%dQ%d %d %d %dH%dQ%d %d %d %dZ' % (x - 220, y - 30, x + 220, x + 210, y + 200, x + 90, y + 200, x - 90, x - 210, y + 200, x - 220, y - 30), '#f7e6c4')
        disc(a, x, y - 30, 220, '#fff6e2', ry=56)
        disc(a, x, y - 26, 192, '#e2562e', ry=44)
        for i in range(7):
            q = polar(0, 0, i * 51, 1)
            a.leaf(x + q[0] * 120, y - 28 + q[1] * 26, i * 60, 50, green, .5, half=False)
        disc(a, x + 40, y - 40, 40, '#ffffff', ry=13)

        x, y = 1470, 1940
        drink(a, x - 90, y, 430, 'wine', '#9c2440', ink='#fdf3dc', w=10)
        drink(a, x + 130, y, 330, 'tall', '#f2a13a', ink='#fdf3dc', w=9)
        cupcake(a, 1450, 2230, 120, '#ffd0d9', '#e2562e')
        for x, y, t in ((1220, 560, 20), (1650, 540, 150), (1240, 1080, -30), (1660, 1130, 200), (1250, 1620, 10), (1650, 1640, 160), (1300, 2110, -20), (1640, 2080, 210)):
            a.leaf(x, y, t, 74, green, .45, half=False)
    d.art('Food', side, 0, seed=6)
    d.ink('Menu', SURF, 330, red, 110, 120, 'left')
    y = 590
    for title, rows in (('Mornings', (('Pancakes and honey', '6'), ('Eggs as you like them', '5'), ('Bread, butter, jam', '4'))), ('Midday', (('Tomato soup, a lot of basil', '7'), ('Fish of the day, lemon', '15'), ('Chicken pie', '11'), ('Green salad', '6'))),
                        ('Sweet', (('Cupcake, a new one each day', '3'), ('Plum cake', '4'))), ('To drink', (('House wine', '4'), ('Orange soda', '3'), ('Coffee and refills', '2')))):
        d.ink(title, SOFT, 80, brown, 110, y, 'left')
        y += 122
        for dish, price in rows:
            d.ink(dish, GROT_TEXT, 46, brown, 110, y, 'left', maxw=700)
            d.ink(price, GROT, 46, red, 930, y, 'right')
            y += 80
        y += 56
    d.ink('Your Bistro, 12 Main Street', GROT, 40, brown, 110, 2370, 'left')
    d.save('business', 'bistro-menu', 212)


@design
def bar_menu():
    d = Board((1754, 2480), '#14161c')
    gold, cream = '#d9b36a', '#f3e8d2'

    def deco(a):
        w, h = 1754, 2480
        for k, s in ((60, 5), (80, 2)):
            box(a, k, k, w - 2 * k, h - 2 * k, 'none', 0, gold, s)
        for fx, fy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
            x, y = (80 if fx > 0 else w - 80), (80 if fy > 0 else h - 80)
            for i in range(5):
                k = 70 + i * 44
                stroke(a, [(x + fx * k, y), (x + fx * k, y + fy * (300 - i * 44)), ], gold, 3, soft=False)
                stroke(a, [(x, y + fy * k), (x + fx * (300 - i * 44), y + fy * k)], gold, 3, soft=False)
        x = w / 2
        for i in range(19):
            t = -90 + (i - 9) * 9
            stroke(a, [polar(x, 560, t, 220), polar(x, 560, t, 360 if i % 2 else 320)], gold, 4)
        drink(a, x, 590, 380, 'martini', '#7fae8a', ink=cream, w=8)
        disc(a, x + 34, 262, 21, '#8a9a4a')
        disc(a, x + 34, 262, 7, '#c8452f')
        stroke(a, [(x - 30, 316), (x + 116, 200)], cream, 5)
    d.art('Lines', deco, 0)
    d.ink('THE LATE BAR', DECO, 170, cream, 877, 680, letters=.08, maxw=1300)
    d.ink('MIXED SLOWLY SINCE YESTERDAY', SANS, 36, gold, 877, 880, letters=.32)
    y0 = 1020
    for x, parts in ((210, (('CLASSICS', (('Negroni', 'gin, bitter, vermouth', '10'), ('Old Fashioned', 'bourbon, sugar, patience', '11'), ('Daiquiri', 'rum, lime, nothing else', '10'))),
                            ('WINE', (('White, from the hills', 'dry, stony', '6'), ('Red, from the cellar', 'plums and smoke', '7'))))),
                     (927, (('OURS', (('The Neighbor', 'plum brandy, honey, lemon', '9'), ('Last Tram', 'espresso, rum, orange', '10'), ('Garden Gate', 'gin, cucumber, dill', '10'))),
                            ('WITHOUT', (('Ginger and lime', 'sharp and kind', '6'), ('Elderflower', 'like June', '5')))))):
        y = y0
        for title, rows in parts:
            d.ink(title, DECO, 66, gold, x, y, 'left', letters=.12)
            y += 112
            for name, what, price in rows:
                d.ink(name, PLAY, 54, cream, x, y, 'left', maxw=500)
                d.ink(price, PLAY, 54, gold, x + 617, y, 'right')
                d.ink(what, GARAMOND_IT, 44, '#b9b2a4', x, y + 72, 'left')
                y += 160
            y += 60
    d.save('business', 'bar-menu', 212)


# ---- certificates, A4 lying down ----

CX, CY = WIDE_A4[0] / 2, WIDE_A4[1]


@design
def diploma():
    d = Board(WIDE_A4, '#fbf6e8')
    navy, gold = '#1f2f52', '#b8903f'

    def frame(a):
        w, h = WIDE_A4
        guilloche(a, w / 2, h / 2, 900, 620, '#efe4c8', 22, 11, 1.6, .3)
        box(a, 60, 60, w - 120, h - 120, 'none', 0, navy, 26)
        box(a, 92, 92, w - 184, h - 184, 'none', 0, gold, 5)
        box(a, 128, 128, w - 256, h - 256, 'none', 0, navy, 3)
        for fx, fy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
            flourish(a, 150 if fx > 0 else w - 150, 150 if fy > 0 else h - 150, 210, gold, 7, (fx, fy))
        seal(a, w / 2, 1335, 118, gold, navy)
        a.path(star_path(w / 2, 1335, 52), light(gold, .6))
        for x in (560, w - 560):
            stroke(a, [(x - 230, 1400), (x + 230, 1400)], navy, 4)
        stroke(a, [(CX - 560, 880), (CX + 560, 880)], gold, 4)
    d.art('Frame', frame, 0, seed=4)
    d.ink('DIPLOMA', ROMAN, 190, navy, CX, 260, letters=.16)
    d.ink('IS GIVEN WITH PLEASURE TO', SANS, 42, gold, CX, 520, letters=.34)
    d.ink('Maria Popescu', VIBES, 240, navy, CX, 630, maxw=1500)
    d.ink('for finishing the course in bookbinding, for asking good questions\nand for the only straight spine in the group.', GARAMOND, 60, navy, CX, 950, spacing=.04)
    for x, name, what in ((560, 'Ana Marin', 'TEACHER'), (WIDE_A4[0] - 560, '14 June 2027', 'DATE')):
        d.ink(name, VIBES if what == 'TEACHER' else GARAMOND_IT, 80 if what == 'TEACHER' else 66, navy, x, 1380, v='foot')
        d.ink(what, SANS, 32, gold, x, 1424, letters=.24)
    d.save('document', 'diploma', 200)


@design
def modern_certificate():
    d = Board(WIDE_A4, '#ffffff')
    ink, blue, coral = '#17213a', '#2447d8', '#ff6a4d'

    def shapes(a):
        w, h = WIDE_A4
        s = h / 4
        colors = (blue, coral, '#ffc94a', '#bfe0f2', ink)
        for j in range(4):
            for i in range(2):
                x, y = i * s, j * s
                back, front = colors[(i * 2 + j) % 5], colors[(i * 2 + j + 2) % 5]
                box(a, x, y, s + 1, s + 1, back)
                kind = (i + 2 * j) % 5
                if kind == 0:
                    a.path('M%.1f %.1fa%.1f %.1f 0 0 1 %.1f %.1fH%.1fZ' % (x, y, s, s, s, s, x), front)
                elif kind == 1:
                    disc(a, x + s / 2, y + s / 2, s * .36, front)
                elif kind == 2:
                    a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1fZ' % (x, y + s / 2, s / 2, s / 2, x + s, y + s / 2), front)
                    a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1fZ' % (x, y + s, s / 2, s / 2, x + s, y + s), front)
                elif kind == 3:
                    a.path(petal_path(x + s / 2, y + s / 2, 8, s * .42, .22), front)
                else:
                    twinkle(a, x + s / 2, y + s / 2, s * .45, front, .2)
    d.art('Pattern', shapes, 0)
    x = 1000
    d.ink('Certificate', GROT, 190, ink, x, 170, 'left', letters=-.03)
    d.ink('OF THINGS LEARNED', SPACE, 44, blue, x, 390, 'left', letters=.16)
    d.ink('This is to say that', GROT_TEXT, 46, ink, x, 570, 'left')
    d.ink('Victor Ionescu', GROT, 130, coral, x, 660, 'left', letters=-.02, maxw=1200)
    d.ink('completed twelve weeks of web development, built\nfour real websites and helped everybody else fix theirs.', GROT_TEXT, 46, ink, x, 850, 'left', spacing=.06)
    for q, name, what in ((x, 'Ana Marin', 'Head of the school'), (x + 620, '30 May 2027', 'Your town')):
        d.rect(q, 1330, 480, 4, ink, 'Line')
        d.ink(name, HAND if what[0] == 'H' else GROT_TEXT, 84 if what[0] == 'H' else 50, ink, q, 1310, 'left', 'foot')
        d.ink(what, GROT_TEXT, 36, '#6b7386', q, 1356, 'left')
    d.save('document', 'certificate', 200)


@design
def star_of_the_week():
    d = Board(WIDE_A4, '#bfe3f5')
    ink, yellow, pink = '#2a3a6b', '#ffcf3d', '#ff7a93'

    def sky(a):
        w, h = WIDE_A4
        sunrays(a, w / 2, 560, 24, 0, 1700, '#d1ecf8')
        for x, y, s in ((230, 300, 190), (2090, 340, 210), (330, 1190, 150), (2040, 1140, 160)):
            cloud(a, x, y, s, '#ffffff')
        hills(a, 1440, 40, '#8fcf8a', 3)
        a.path(star_path(w / 2, 480, 420, .52, 5), dark(yellow, .12))
        a.path(star_path(w / 2, 462, 410, .52, 5), yellow)
        for q in (-70, 70):
            disc(a, w / 2 + q, 440, 22, ink, ry=30)
            disc(a, w / 2 + q - 7, 428, 7, '#ffffff')
            disc(a, w / 2 + q * 1.9, 500, 26, pink, opacity=.7)
        a.path('M%.1f 500Q%.1f 570 %.1f 500' % (w / 2 - 46, w / 2, w / 2 + 46), 'none', ink, 12)
        confetti(a, (yellow, pink, '#ffffff', '#5a8bff'), 60, 60, 60, w - 120, 1300, 34, (500, 60, 1340, 1300))
        rabbit(a, 300, 1500, 110)
        bear(a, 2050, 1500, 120)
    d.art('Sky', sky, 0, seed=8)
    d.ink('Star of the week', PUFF, 180, ink, CX, 860, maxw=1700)
    d.rect(CX - 620, 1090, 1240, 190, '#ffffff', 'Label', 95)
    d.ink('Write a name here', PUFF, 100, pink, CX, 1186, v='middle', maxw=1100)
    d.ink('for helping without being asked', BALOO, 72, ink, CX, 1325)
    d.save('document', 'star-of-the-week', 200)


# ---- CVs ----

def _cv(d, x, y, w, title, rows, ink, accent, size=34, head=GROT, text=GROT_TEXT):
    """rows: (what, when, details)"""
    d.ink(title, head, size * 1.35, accent, x, y, 'left')
    y = d.last[3] + size * .7
    for what, when, details in rows:
        d.ink(what, head, size, ink, x, y, 'left', maxw=w * .7)
        low = d.last[3]
        if when:
            d.ink(when, text, size * .86, accent, x + w, y + size * .08, 'right')
        if details:
            d.ink(details, text, size * .92, ink, x, low + size * .42, 'left', spacing=.12, maxw=w)
        y = d.last[3] + size * 1.15
    return y + size * .5


WORK = (('Head of design, Studio North', '2023 - now', 'Six people, forty brands, one coffee machine. I plan the work,\ndraw the difficult parts and say no in a friendly way.'),
        ('Designer, The Print Room', '2019 - 2023', 'Books, posters and packaging. Two of the books won prizes,\nand all of them were printed on time.'),
        ('Assistant, Town Museum', '2017 - 2019', 'Signs, tickets and a small exhibition about lost umbrellas.'))
SCHOOL = (('Master in graphic design', '2017', 'University of Arts, Bucharest'), ('Bachelor in illustration', '2015', 'University of Arts, Cluj'))


@design
def cv_green():
    d = Board(PAGE_A4, '#fbf9f2')
    green, ink, sand = '#1f4a3f', '#22302b', '#e7d9b8'
    w, h = PAGE_A4
    d.rect(0, 0, 560, h, green, 'Side')
    d.picture('stock-team-6', 90, 110, 380, 380, 'ellipse', (10, sand), focus=(.35, .3))
    y = 580
    for title, text in (('Contact', '0700 000 000\nyou@yourname.com\nyourname.com\nCluj-Napoca'), ('I am good at', 'Books and covers\nBrand design\nType\nLeading small teams\nExplaining things'), ('Languages', 'Romanian, first\nEnglish, every day\nFrench, on holiday'),
                        ('After work', 'Pottery, long trains,\nother people’s dogs')):
        d.ink(title, SOFT, 48, sand, 90, y, 'left')
        d.ink(text, GROT_TEXT, 38, '#eef0e6', 90, d.last[3] + 30, 'left', spacing=.3, maxw=420)
        y = d.last[3] + 96
    d.ink('Ioana\nMunteanu', SOFT, 170, green, 650, 110, 'left', spacing=-.36, letters=-.03, maxw=900)
    d.ink('GRAPHIC DESIGNER', SPACE, 38, ink, 654, 470, 'left', letters=.14)
    d.ink('I make books that people keep and signs that people understand.\nI like clear briefs, honest feedback and paper with a little texture.', GROT_TEXT, 36, ink, 654, 560, 'left', spacing=.18, maxw=910)
    y = _cv(d, 654, 770, 910, 'Work', WORK, ink, '#b0762a', 42)
    y = _cv(d, 654, y, 910, 'School', SCHOOL, ink, '#b0762a', 42)
    _cv(d, 654, y, 910, 'Prizes', (('Most beautiful book, Bookfest', '2022', 'For a cookbook that smells of nothing, sadly'),), ink, '#b0762a', 42)
    d.save('document', 'cv-green', 200)


@design
def cv_plain():
    d = Board(PAGE_A4, '#ffffff')
    ink, red = '#141414', '#e03a1e'
    w, h = PAGE_A4
    d.ink('Andrei Vlad', GROT, 260, ink, 100, 110, 'left', fit=w - 200, letters=-.04)
    d.ink('Engineer who writes things down', EDIT_IT, 90, red, 104, d.last[3] + 46, 'left')
    y = d.last[3] + 70
    d.rect(100, y, w - 200, 6, ink, 'Line')
    y += 50
    rows = (('About', None), ('Work', WORK), ('School', SCHOOL))
    d.ink('About', GROT, 44, ink, 104, y, 'left')
    d.ink('Twelve years of bridges, two of them still my favorites. I like calm\nprojects, exact drawings and colleagues who ask “why” twice.', GROT_TEXT, 38, ink, 520, y, 'left', spacing=.16, maxw=1030)
    y = d.last[3] + 60
    for title, entries in (('Work', (('Lead engineer, Bridge & Co.', '2021 - now', 'Three bridges and one very long footpath. I run the team,\nthe budget and the Friday cake.'),
                                     ('Structural engineer, Danube Works', '2016 - 2021', 'Repairs under traffic, at night, mostly in the rain.'), ('Junior engineer, City Hall', '2014 - 2016', 'Learned how things are really decided.'))),
                           ('School', (('Master in structural engineering', '2014', 'Technical University, Cluj-Napoca'), ('One year in Delft', '2013', 'Water, wind and bicycles')))):
        d.rect(100, y, w - 200, 3, ink, 'Line')
        y += 44
        d.ink(title, GROT, 44, ink, 104, y, 'left')
        for what, when, details in entries:
            d.ink(what, GROT, 40, ink, 520, y, 'left', maxw=760)
            low = d.last[3]
            d.ink(when, SPACE, 34, red, w - 104, y + 4, 'right')
            d.ink(details, GROT_TEXT, 36, ink, 520, low + 18, 'left', spacing=.14, maxw=1030)
            y = d.last[3] + 46
        y += 14
    d.rect(100, y, w - 200, 3, ink, 'Line')
    y += 44
    d.ink('Tools', GROT, 44, ink, 104, y, 'left')
    d.ink('AutoCAD, Tekla, Python, a good pencil', GROT_TEXT, 38, ink, 520, y, 'left')
    d.rect(100, h - 190, w - 200, 6, ink, 'Line')
    for x, text, align in ((104, '0700 000 000', 'left'), (w / 2, 'you@yourname.com', 'center'), (w - 104, 'Cluj-Napoca', 'right')):
        d.ink(text, SPACE, 36, ink, x, h - 146, align)
    d.save('document', 'cv-plain', 200)


# ---- plans ----

@design
def week_plan():
    d = Board(WIDE_A4, '#fffaf0')
    ink = '#3b3550'
    w, h = WIDE_A4
    tones = ('#ffd9cf', '#ffe8b8', '#d8efd3', '#cfe8f3', '#dcd8f5', '#f9d5e5', '#f4ead6')

    def corners(a):
        for x, y, s, c, t in ((150, 130, 74, '#f2b53a', 20), (2190, 130, 78, '#e8705a', 0)):
            for k in (t + 150, t + 210, t + 30, t - 30):
                a.leaf(x, y, k, 130, '#7f9a6a', .36)
            a.cosmos(x, y, s, '#f3a24a') if s < 76 else a.daisy(x, y, s)
    d.ink('This week', SOFT, 150, ink, w / 2, 70, letters=-.02)
    d.ink('one thing at a time', HAND, 66, '#8a7fa8', w / 2, 212)
    d.art('Flowers', corners, 0, seed=4)
    gap, x0, y0 = 26, 80, 330
    cw, ch = (w - 2 * x0 - 3 * gap) / 4, (h - y0 - 80 - gap) / 2
    for i, day in enumerate(('Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday', 'Sunday', None)):
        x, y = x0 + (i % 4) * (cw + gap), y0 + (i // 4) * (ch + gap)
        d.rect(int(x), int(y), int(cw), int(ch), tones[i] if day else '#ffffff', 'Day', 30)
        d.ink(day or 'Do not forget', SOFT, 54, ink, x + 40, y + 36, 'left')

        def lines(a, x=x, y=y, day=day):
            for k in range(6):
                yy = y + 170 + k * 66
                if day:
                    stroke(a, [(x + 40, yy), (x + cw - 40, yy)], mix(tones[i], ink, .28), 3)
                else:
                    box(a, x + 40, yy - 38, 34, 34, 'none', 8, ink, 4)
                    stroke(a, [(x + 96, yy), (x + cw - 40, yy)], '#d8d3e2', 3)
        d.art('Lines', lines, 0)
    d.save('document', 'week-plan', 200)


@design
def to_do_list():
    d = Board(PAGE_A4, '#f6c7bd')
    red, paper = '#c23a2a', '#fffaf1'
    w, h = PAGE_A4
    d.art('Stripes', lambda a: stripes(a, -20, -20, w + 40, h + 40, 12, '#f3b7ab'), 0)
    d.frame(wavy(110, 120, w - 220, h - 240, 15, 90), paper, 0, 'Paper', paper)
    d.ink('To do', SURF, 300, red, w / 2, 230)
    d.ink('AND IT IS FINE IF NOT ALL OF IT', SANS, 38, red, w / 2, 560, letters=.2)

    def lines(a):
        for i in range(12):
            y = 740 + i * 104
            box(a, 230, y - 56, 54, 54, 'none', 12, red, 6)
            stroke(a, [(320, y), (w - 230, y)], '#e8b4a8', 4)
        stroke(a, [(242, 708), (258, 730), (300, 672)], red, 12)
    d.art('Lines', lines, 0)
    d.ink('write a list', HAND, 76, '#6b3a30', 330, 724, 'left', 'foot')
    d.ink('Tomorrow is also a day.', SOFT_IT, 64, red, w / 2, 2030)
    d.save('document', 'to-do-list', 200)


@design
def month_plan():
    d = Board(WIDE_A4, '#f4efe4')
    ink, red = '#20201e', '#d8412b'
    w, h = WIDE_A4
    d.grain(.02)
    d.ink('January', PLAY_IT, 260, ink, 90, 80, 'left')
    d.ink('2027', PLAY_IT, 260, red, w - 90, 80, 'right')
    x0, y0 = 90, 420
    cw, ch = (w - 180) / 7, 196

    def table(a):
        for i in range(8):
            stroke(a, [(x0 + i * cw, y0 + 70), (x0 + i * cw, y0 + 70 + 5 * ch)], ink, 2.5)
        for j in range(6):
            stroke(a, [(x0, y0 + 70 + j * ch), (w - 90, y0 + 70 + j * ch)], ink, 5 if j in (0, 5) else 2.5)
    d.art('Table', table, 0)
    for i, day in enumerate(('MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT', 'SUN')):
        d.ink(day, SPACE, 34, red if i > 4 else ink, x0 + (i + .5) * cw, y0 + 10, letters=.12)
    for n in range(1, 32):          # 1 January 2027 is a Friday
        k = n + 3
        d.ink(str(n), PLAY, 60, red if k % 7 > 4 else ink, x0 + (k % 7) * cw + 22, y0 + 70 + (k // 7) * ch + 20, 'left')
    d.save('document', 'month-plan', 200)


# ---- small cards ----

def _contact(d, x, y, rows, font_name, size, ink, sign, step, align='left'):
    d.art('Signs', lambda a: [icon(a, kind, x + size * .45, y + i * step, size * .46, sign, d.paper) for i, (kind, _) in enumerate(rows)], 0)
    for i, (_, text) in enumerate(rows):
        d.ink(text, font_name, size, ink, x + size * 1.4, y + i * step, 'left', 'middle')


@design
def card_monogram():
    d = Board(VISIT, '#1d3a34')
    gold, cream = '#d8b06a', '#f4ead6'
    d.ink('A', BODONI, 330, gold, 210, 110, tall=250)
    d.ink('M', BODONI, 330, gold, 330, 240, tall=250)
    d.rect(520, 120, 3, 360, gold, 'Line')
    d.ink('Ana Marin', PLAY, 60, cream, 580, 130, 'left')
    d.ink('ARCHITECT', SANS, 24, gold, 582, 214, 'left', letters=.3)
    d.ink('0700 000 000\nyou@yourname.com\n12 Main Street, Your City', SANS, 26, cream, 582, 360, 'left', spacing=.3)
    d.save('business', 'card-monogram', 300)


@design
def card_hills():
    d = Board(VISIT, '#f3ebdd')
    ink, orange = '#22282a', '#e0622c'

    def lines(a):
        # lines of the same height: they come close to each other and never meet
        def lift(x, k):
            return 90 * math.sin(x / 190 + .4) + 46 * math.sin(x / 83 + k * .13) + 70 * math.sin(x / 310 + k * .21)
        for k in range(26):
            a.path(smooth([(x, -150 + k * 29 + lift(x, k) * (1 - .012 * k)) for x in range(-40, 1110, 30)]), 'none', orange, 2.8 if k % 4 else 5)
    d.art('Lines of a map', lines, 0, seed=2)
    d.rect(0, 380, 700, 220, '#f3ebdd', 'Paper')
    d.ink('North Hill', GROT, 84, ink, 60, 420, 'left', letters=-.03)
    d.ink('Guided walks · 0700 000 000', GROT_TEXT, 28, ink, 62, 520, 'left')
    d.save('business', 'card-hills', 300)


@design
def card_script():
    d = Board(VISIT, '#f3c9c4')
    d.ink('HAIR', ANTON, 500, '#f8dad6', 525, 80, fit=960)
    d.ink('by Olivia', SURF, 150, '#5a1f2c', 525, 210)
    d.ink('0700 000 000   ·   12 MAIN STREET', SANS, 28, '#5a1f2c', 525, 500, letters=.14)
    d.save('business', 'card-script', 300)


@design
def card_flowers():
    d = Board(VISIT, '#fbf8ef')
    ink = '#3d4a38'
    for name, x, tall, flip in (('foxglove', 70, 420, False), ('cornflower', 175, 330, False), ('oxeye-daisy', 270, 270, False)):
        d.hulme(name, x, 612, tall, flip)
    d.hulme('cow-parsley', 985, 250, 330, True, -150)
    d.ink('Elena Stan', VIBES, 130, ink, 640, 160)
    d.ink('FLOWERS FOR WEDDINGS AND TUESDAYS', SANS, 21, ink, 640, 320, letters=.16, maxw=600)
    d.ink('0700 000 000\nyou@yourname.com', GARAMOND, 34, ink, 640, 420, spacing=.1)
    d.save('business', 'card-flowers', 300)


@design
def loyalty_card():
    d = Board(VISIT, '#2f6b52')
    cream, amber = '#fff3da', '#f0a93a'

    def cups(a):
        for i in range(10):
            x, y = 125 + (i % 5) * 200, 300 + (i // 5) * 170
            disc(a, x, y, 70, amber if i == 9 else cream)
            if i < 9:
                c = '#cfe0cf'
                a.path('M%d %dh56q4 44 -16 60h-24q-20 -16 -16 -60Z' % (x - 30, y - 28), c)
                a.path('M%d %dq26 0 20 22q-6 16 -24 14' % (x + 26, y - 20), 'none', c, 8)
    d.art('Cups', cups, 0)
    d.ink('Nine coffees', SURF, 84, cream, 60, 50, 'left')
    d.ink('and the tenth is ours', GROT_TEXT, 38, amber, 990, 96, 'right')
    d.ink('YOURS', GROT, 30, '#2f6b52', 925, 470, v='middle')
    d.save('business', 'loyalty-card', 300)


# ---- logos ----

@design
def logo_badge():
    d = Board(LOGO, '#f5e9d0')
    red, green = '#c8321f', '#23493c'

    def badge(a):
        a.path(petal_path(540, 540, 28, 420, .03), green)
        disc(a, 540, 540, 368, 'none', '#f5e9d0', 6)
        disc(a, 540, 540, 346, '#f5e9d0')
        for s in (-1, 1):
            a.path(star_path(540 + s * 215, 330, 26), red)
        for t in (-130, -90, -50):
            a.leaf(540, 858, t, 76, green, .4, half=False)
    d.art('Badge', badge, 0)
    d.ink('THE', SLAB, 60, green, 540, 312)
    d.rect(80, 420, 920, 250, red, 'Band', 26)
    d.ink('Bakehouse', SURF, 170, '#fff6e2', 540, 540, v='middle', maxw=820)
    d.ink('BREAD, SINCE 5 AM', SAIRA, 54, green, 540, 712, letters=.08)
    d.save('logo', 'bakehouse', 150)


@design
def logo_stripes():
    d = Board(LOGO, '#1f2226')
    cream = '#f3ead6'
    d.art('Stripes', lambda a: [a.path('M150 %dH760a%d %d 0 0 0 0 0' % (560 + i * 46, 1, 1), 'none', c, 30, cap='butt') for i, c in enumerate(('#2f8f86', '#f0b63a', '#ee7f32', '#d8432c'))], 0)
    d.ink('slow', SOFT, 250, cream, 140, 300, 'left', letters=-.04)
    d.ink('radio', SOFT, 250, cream, 940, 560, 'right', letters=-.04)
    d.rect(410, 540, 540, 10, '#1f2226', 'Gap')
    d.ink('ON AIR SINCE 1982', SPACE, 34, cream, 150, 800, 'left', letters=.12)
    d.save('logo', 'slow-radio', 150)


@design
def logo_olive():
    d = Board(LOGO, '#ecebdc')
    ink = '#3a4630'

    def ring(a):
        disc(a, 540, 540, 400, 'none', ink, 4, ry=470)
        disc(a, 540, 540, 380, 'none', ink, 2, ry=450)
        for s in (-1, 1):
            a.olive([(540 + s * 14, 420), (540 + s * 90, 330), (540 + s * 210, 300)], ink, ink, 70, 9, thick=5, ink=(ink, 3.5))
    d.art('Olive', ring, 0, seed=3)
    d.ink('Casa Verde', EDIT, 150, ink, 540, 470, maxw=640)
    d.ink('OIL FROM OUR OWN TREES', SANS, 28, ink, 540, 650, letters=.2, maxw=560)
    d.rule(540, 730, 120, ink, 3)
    d.ink('EST. 2016', SANS, 28, ink, 540, 760, letters=.3)
    d.save('logo', 'casa-verde', 150)


@design
def logo_peak():
    d = Board(LOGO, '#ffffff')
    ink, orange = '#14263a', '#f0642c'

    def peak(a):
        disc(a, 540, 400, 262, orange)

        def inside():
            peaks(a, [(430, 330, 330)], 700, ink, '#ffffff', '#22405e')
            peaks(a, [(660, 410, 250)], 700, '#22405e', '#ffffff', ink)
            for x, s in ((330, 120), (400, 150), (740, 140), (690, 110), (470, 100)):
                fir(a, x, 640, s, '#0c1825')
        clipped(a, ring_path(540, 400, 262), inside)
    d.art('Mountain', peak, 0, seed=4)
    d.ink('HIGHLINE', ANTON, 180, ink, 540, 720, letters=.06)
    d.ink('MOUNTAIN SCHOOL', SPACE, 44, orange, 540, 910, letters=.26)
    d.save('logo', 'highline', 150)


@design
def logo_wordmark():
    d = Board(LOGO, '#f0532b')
    cream = '#fff2dc'
    d.ink('mellow.', GROT, 300, cream, 540, 400, fit=900, letters=-.05)
    d.ink('furniture for lying around', EDIT_IT, 74, cream, 540, 680)
    d.save('logo', 'mellow', 150)


@design
def logo_signature():
    d = Board(LOGO, '#fbfaf7')
    ink, rose = '#1d1b1b', '#e2a59c'
    d.art('Circle', lambda a: disc(a, 620, 470, 250, rose), 0)
    d.ink('Clara Vale', VIBES, 280, ink, 540, 420, maxw=940)
    d.ink('PHOTOGRAPHY', SANS, 40, ink, 540, 720, letters=.46)
    d.save('logo', 'signature', 150)


# ---- slides, 16:9 ----

@design
def slide_bold():
    d = Board(SLIDE, '#f2eadb')
    red, ink = '#e23a22', '#17120f'
    d.ink('Big', ANTON, 700, red, 90, 90, 'left', tall=430)
    d.ink('PLAN', ANTON, 900, red, 90, 560, 'left', tall=430)
    d.picture('stock-space-1', 1130, 90, 700, 900, 'arch', focus=(.5, .4))
    d.ink('What we do next year,\nand what we stop doing', PLAY, 58, ink, 720, 96, 'left', spacing=-.04, maxw=390)
    d.ink('YOUR NAME\n12 JANUARY 2027', SPACE, 28, ink, 724, 300, 'left', spacing=.04)
    d.save('presentation', 'big-plan')


@design
def slide_numbers():
    d = Board(SLIDE, '#17120f')
    cream, red = '#f2eadb', '#ff5a3c'
    d.ink('Last year in three numbers', PLAY, 84, cream, 100, 90, 'left')
    for i, (big, small) in enumerate((('4 210', 'new readers, most of\nthem on rainy days'), ('37 %', 'fewer meetings, and\nnobody noticed'), ('1', 'office dog, promoted\nto head of morale'))):
        x = 100 + i * 590
        d.rect(x, 330, 530, 4, '#5a514a', 'Line')
        d.ink(big, ANTON, 300, red if i == 0 else cream, x, 420, 'left', tall=200)
        d.ink(small, GROT_TEXT, 42, cream, x, 740, 'left', spacing=.06)
    d.ink('YOUR COMPANY', SPACE, 28, '#a89d92', 100, 970, 'left', letters=.1)
    d.ink('2', SPACE, 28, '#a89d92', 1820, 970, 'right')
    d.save('presentation', 'three-numbers')


@design
def slide_project():
    d = Board(SLIDE, '#ffffff')
    ink = '#2a2f4a'

    def doodles(a):
        grid(a, -10, -10, 1940, 1100, 54, '#e4ebf5', 2)
        for x, y, s, c in ((150, 130, 210, '#ffd7e4'), (1760, 180, 250, '#d8f0dc'), (190, 960, 260, '#fff0b8'), (1740, 930, 220, '#d6e6ff')):
            a.path(petal_path(x, y, 5, s, .1, 12), c)
        w = 11
        # a lamp, a book, a planet, a pencil
        a.line([(140, 210), (90, 150), (100, 70), (170, 40), (240, 70), (250, 150), (200, 210), (140, 210)], w, w, ink)
        for i in range(3):
            a.line([(146, 236 + i * 24), (196, 232 + i * 24)], w, w, ink)
        for t in (-150, -110, -70, -30):
            a.line([polar(170, 125, t, 125), polar(170, 125, t, 165)], w, w, '#f2a93a')
        disc(a, 1740, 170, 74, '#8fc7f0', ink, w)
        a.path('M1610 210Q1740 270 1880 120', 'none', ink, w)
        for x, y, r in ((1590, 90, 22), (1860, 290, 26), (1640, 300, 14)):
            twinkle(a, x, y, r, '#f2a93a')

        def pencil():
            box(a, -150, -26, 230, 52, '#ffc93c', 0, ink, w)
            poly(a, [(80, -26), (150, 0), (80, 26)], '#f6dcb0', ink, w)
            box(a, -190, -26, 40, 52, '#f58a9a', 0, ink, w)
        at(a, 210, 930, pencil, 1, -38)
        a.path('M1590 900Q1670 860 1740 910Q1810 860 1890 900V1010Q1810 970 1740 1020Q1670 970 1590 1010Z', '#ffffff', ink, w)
        a.line([(1740, 912), (1740, 1018)], w, w, ink)
        squiggle(a, 700, 760, 520, 14, 12, '#f2708a', 12)
    d.art('Drawings', doodles, 0, seed=5)
    d.ink('Our science', GROT, 200, ink, 960, 280, letters=-.03)
    d.ink('project', GROT, 280, '#3f6be0', 960, 470, letters=-.03)
    d.ink('Ana, Victor and Mihai, class 7B', HAND, 70, ink, 960, 850)
    d.save('presentation', 'science-project')


@design
def slide_photo():
    d = Board(SLIDE, '#101a1c')
    d.full('foggy', (.5, .6))
    d.ink('Quiet places', EDIT_IT, 260, '#ffffff', 960, 330)
    d.ink('A TRAVEL TALK IN FORTY PICTURES', SANS, 42, '#ffffff', 960, 660, letters=.28)
    d.ink('Your name', SANS, 34, '#ffffff', 100, 970, 'left', letters=.06)
    d.ink('November 2027', SANS, 34, '#ffffff', 1820, 970, 'right', letters=.06)
    d.save('presentation', 'quiet-places')


@design
def slide_quote():
    d = Board(SLIDE, '#f7c948')
    ink = '#1c1a14'
    d.art('Shapes', lambda a: (disc(a, 1700, 200, 330, '#f2a93a'), a.path(petal_path(1650, 940, 8, 300, .2), '#e8552f'), disc(a, 1650, 940, 80, '#f7c948')), 0)
    d.ink('“If you cannot\nexplain it to your\ngrandmother, start\nagain.”', GROT, 150, ink, 100, 130, 'left', spacing=-.18, letters=-.03)
    d.ink('Somebody’s grandmother', GROT_TEXT, 44, ink, 106, 900, 'left')
    d.save('presentation', 'one-quote')


# ---- magazines ----

@design
def slow_magazine():
    d = Board((1654, 2205), '#d9d2c6')
    cream = '#fbf6ea'
    d.full('stock-team-1', (.5, .4), gray=True)
    d.ink('SLOW', BODONI, 700, cream, 827, 124, fit=1470)
    d.ink('NO. 7 · AUTUMN · 9 €', SANS, 34, cream, 92, 48, 'left', letters=.16)
    for y, big, small in ((1080, 'The art of\ndoing less', 'Five people who quit,\nand what they do at ten'), (1460, 'Bread', 'One recipe, three days'), (1700, 'Letters', 'Why we write by hand again')):
        d.ink(big, PLAY_IT, 92, cream, 92, y, 'left', spacing=-.2)
        d.ink(small, SANS, 40, cream, 94, d.last[3] + 22, 'left', spacing=.02)
    d.save('business', 'slow-magazine', 200)


@design
def table_magazine():
    d = Board((1654, 2205), '#f2542d')
    cream, ink = '#fff3dc', '#2a120a'
    d.grain(.03)
    d.ink('TABLE', ABRIL, 600, cream, 827, 120, fit=1470)
    d.place('fish', 250, 640, 1130, shadow=(16, 44, '#5a1500', 44, .45))
    d.ink('Eat well,\nwash up later', PLAY_IT, 170, cream, 92, 1720, 'left', spacing=-.24)
    d.ink('22 DISHES\nFOR FRIENDS WHO\nARRIVE EARLY', SAIRA, 70, ink, 1562, 1760, 'right', spacing=-.14)
    d.ink('ISSUE 12, MARCH 2027', SAIRA, 46, ink, 827, 44, letters=.12)
    d.save('business', 'table-magazine', 200)


@design
def how_we_recycle():
    d = Board((1080, 2600), '#eef4e6')
    green, ink = '#2f6b48', '#1f3328'
    tones = ('#3f8fd0', '#f0b63a', '#4fa36a', '#b98252')
    d.ink('What goes\nwhere?', GROT, 190, green, 540, 110, spacing=-.22, letters=-.03)
    d.ink('Two minutes now, less mess later', GROT_TEXT, 44, ink, 540, 520)
    texts = (('Paper', 'Boxes, letters, newspapers.\nFlat, please. No pizza boxes.'), ('Plastic and metal', 'Bottles, cans, foil.\nA quick rinse is enough.'), ('Glass', 'Jars and bottles.\nLids go to metal.'), ('Kitchen', 'Peels, coffee, eggshells.\nBecomes earth in six months.'))

    def bins(a):
        for i, c in enumerate(tones):
            y = 680 + i * 440
            left = i % 2 == 0
            box(a, 60, y, 960, 390, '#ffffff', 40)
            x = 220 if left else 860
            poly(a, [(x - 92, y + 120), (x + 92, y + 120), (x + 74, y + 330), (x - 74, y + 330)], c)
            box(a, x - 108, y + 88, 216, 42, dark(c, .15), 14)
            box(a, x - 30, y + 66, 60, 26, dark(c, .15), 10)
            if i == 0:
                for q, t in ((-34, -14), (30, 12)):
                    box(a, x + q - 40, y + 14, 80, 90, '#fbf6ea', 4, '#c9d6df', 4, turn=t)
                box(a, x - 108, y + 88, 216, 42, dark(c, .15), 14)
            elif i == 1:
                box(a, x - 50, y + 4, 44, 90, '#cfe8f3', 14)
                box(a, x + 14, y + 26, 50, 70, '#c9ced8', 8)
                box(a, x - 108, y + 88, 216, 42, dark(c, .15), 14)
            elif i == 2:
                box(a, x - 20, y - 10, 40, 100, '#8fc7a0', 14)
                box(a, x - 9, y - 30, 18, 40, '#8fc7a0', 6)
                box(a, x - 108, y + 88, 216, 42, dark(c, .15), 14)
            else:
                for t in (-140, -100, -60):
                    a.leaf(x, y + 96, t, 100, '#5f9553', .44)
                box(a, x - 108, y + 88, 216, 42, dark(c, .15), 14)
            for t in (0, 120, 240):
                p = [polar(x, y + 226, t + k, 44) for k in (-80, -40, 0)]
                arrow(a, p, '#ffffff', 11, 22)
    d.art('Bins', bins, 0, seed=3)
    for i, (title, text) in enumerate(texts):
        y = 680 + i * 440
        x = 380 if i % 2 == 0 else 110
        d.ink(title, GROT, 70, dark(tones[i], .2), x, y + 90, 'left', letters=-.02)
        d.ink(text, GROT_TEXT, 42, ink, x, y + 196, 'left', spacing=.1)
    d.ink('Not sure? Ask the neighbor on the second floor.', GROT, 38, green, 540, 2490, maxw=940)
    d.save('poster', 'what-goes-where', 100)
