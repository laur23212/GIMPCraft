# Posters, prints, stickers and signs around one word in one of the title styles. The word is still a text.
# make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: app/operations/gimptitlecraft.h draws the styles. Board.dress() gives one to a text
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | covers, tickets, banners and more | created
"""

from things import _eyes, _smile

SHIRT, STICKERS = (2400, 2400), (2100, 1500)


@design
def variety_show():
    d = Board(POSTER, '#5c0f1c')
    gold, cream = '#f2c14e', '#fff0d2'

    def stage(a):
        box(a, 0, 0, W, H, '#7a1526')
        for i in range(25):
            x = i * W / 24
            a.path('M%.1f 0V%d' % (x, H), 'none', '#5c0f1c' if i % 2 else '#951c31', 34)
        glow(a, W / 2, 1050, 1100, '#ff9a5a', .55, 900)
        poly(a, [(W / 2 - 90, -40), (W / 2 + 90, -40), (1540, 2060), (214, 2060)], '#ffe7b0', opacity=.16)
        box(a, 0, 2060, W, 440, '#3a1a12')
        for i in range(9):
            a.path('M%.1f 2060L%.1f %d' % (W / 2 + (i - 4) * 200, W / 2 + (i - 4) * 330, H + 20), 'none', '#2a110b', 7)
        disc(a, W / 2, 2110, 620, '#ffe7b0', ry=86, opacity=.32)
        for i in range(13):
            disc(a, 77 + i * 133, 2060, 24, '#ffe9a8', '#c98a2c', 7)
        microphone(a, W / 2, 1660, 300, '#c9ccd6', '#2a2c34', '#16171c')
        for s in (-1, 1):
            a.path('M%d -40C%d 700 %d 1300 %d 2080H%dV-40Z' % (W / 2 + s * 740, W / 2 + s * 690, W / 2 + s * 820, W / 2 + s * 700, W / 2 + s * 920), '#8f1a2e')
    d.art('Stage', stage, 0)
    d.ink('The Friday', SURF, 200, gold, W / 2, 190)
    d.dress(d.ink('VARIETY', BALOO, 420, '#ff4a3d', W / 2, 470, fit=1400, letters=.05), 'MARQUEE')
    d.dress(d.ink('SHOW', BALOO, 420, '#ff4a3d', W / 2, 860, fit=1000, letters=.05), 'MARQUEE')
    d.ink('Singing, magic, and my uncle', EDIT_IT, 104, cream, W / 2, 2190)
    d.ink('EVERY FRIDAY AT 8  ·  THE OLD THEATER', GROT, 50, gold, W / 2, 2350)
    d.save('poster', 'variety-show', 150)


@design
def sunset_cinema():
    d = Board(POSTER, '#1a1238')
    cream = '#fff1dc'

    def sky(a):
        box(a, 0, 0, W, H, gradient(a, ['#1a1238', '#4a1f6b', '#c83f7a', '#ff8a52', '#ffc46b'], 90, (0, 0, W, 1750)))
        for i in range(70):
            disc(a, a.r.uniform(0, W), a.r.uniform(0, 700), a.r.uniform(2, 5), '#ffffff', opacity=.8)
        peaks(a, [(120, 1400, 330), (620, 1300, 420), (1150, 1360, 380), (1620, 1290, 400)], 1800, '#7a2a66')
        hills(a, 1700, 50, '#2f1a4a', 4, H + 40)
        # a screen in the field
        box(a, 430, 1380, 894, 470, '#f9efe0', 8, '#150d2b', 20)
        for x in (520, 1234):
            box(a, x - 10, 1850, 20, 130, '#150d2b')
        hills(a, 1960, 30, '#150d2b', 3, H + 40, 2)
        for i in range(7):
            x = 200 + i * 226
            box(a, x - 72, 2040 + (i % 2) * 34, 144, 130, '#2c1b4d', 20)
            for q in ((-30, 30) if i % 3 else (0,)):
                disc(a, x + q, 2020 + (i % 2) * 34, 32, '#0e0820')
        poly(a, [(0, 2000), (430, 1390), (430, 1840)], '#ffe9b0', opacity=.1)
        light_chain(a, -20, 250, W + 20, 200, 130, 17, ['#ffd98a', '#ffb56b'], '#0e0820', 17, 5)
    d.art('Field', sky, 0, seed=4)
    d.ink('the', SURF, 150, cream, 190, 372, 'left')
    d.dress(d.ink('SUNSET', BLACK, 340, '#ffc04a', W / 2, 560, fit=1480), 'STRIPES')
    d.ink('cinema', SURF, 300, cream, W / 2, 860, fit=1000)
    d.ink('Casa\\nBlanket'.replace('\\n', '\n'), SOFT, 120, '#4a1f6b', W / 2, 1610, v='middle', spacing=-.14)
    d.ink('Saturdays in July, when it gets dark. Bring a blanket, we have popcorn.', GROT, 52, cream, W / 2, 2300, maxw=1560)
    d.ink('THE FIELD BEHIND THE SCHOOL', SPACE, 44, '#ffc04a', W / 2, 2392)
    d.save('poster', 'sunset-cinema', 150)


@design
def riso_fair():
    d = Board(POSTER, '#f4efe2')
    red, blue = '#ff4d5e', '#3457d5'
    d.grain(.07)

    def shapes(a):
        disc(a, 1180, 1180, 480, red, opacity=.9)
        halftone(a, 260, 900, 1000, 1000, 40, blue, 50, .6)
        for i in range(6):
            stroke(a, [(120 + k * 60, 1930 + i * 40 + 24 * math.sin(k * .9)) for k in range(26)], blue if i % 2 else red, 12)
        a.path(star_path(330, 980, 150, .5, 8), red, opacity=.9)
        a.path('M1180 1720V1180', 'none', blue, 20)
        for t in (-150, -120, -60, -30):
            a.leaf(1180, 1560, t, 300, blue, .36, .12, half=False)
        for q in range(9):
            a.leaf(1180, 1080, q * 40, 220, blue, .42, 0, half=False)
        disc(a, 1180, 1080, 70, '#f4efe2')
    d.art('Shapes', shapes, 0, seed=3)
    d.dress(d.ink('PRINT', GROT, 600, red, W / 2, 170, fit=1540), 'MISPRINT')
    d.ink('fair', EDIT_IT, 420, blue, 1640, 560, 'right')
    d.ink('Ink on hands,\npaper everywhere', GROT, 76, blue, 110, 680, 'left', spacing=-.04)
    d.ink('4 AND 5 OCTOBER', GROT, 84, red, 110, 2230, 'left')
    d.ink('40 small presses, one large table. Free, like most opinions.', GROT, 46, blue, 112, 2350, 'left', maxw=1540)
    d.save('poster', 'print-fair', 150)


@design
def craft_club():
    d = Board(POSTER, '#dfe7ef')
    w, h = POSTER
    ink, red = '#2b3550', '#d0324a'

    def hoop(a):
        for i in range(30):
            a.path('M%d 0V%d' % (i * 60, h), 'none', '#d2dce7', 3)
        for i in range(42):
            a.path('M0 %dH%d' % (i * 60, w), 'none', '#d2dce7', 3)
        disc(a, w / 2 + 16, 1140, 745, '#1a2440', opacity=.14)
        disc(a, w / 2, 1110, 742, '#c9935a')
        disc(a, w / 2, 1110, 722, '#dcab72')
        disc(a, w / 2, 1110, 690, '#fbf5e8')
        box(a, w / 2 - 50, 322, 100, 80, '#b98a3a', 12)
        box(a, w / 2 - 20, 276, 40, 70, '#e0b45a', 8)
        for x, y, s, c in ((420, 800, 170, '#e0607e'), (1330, 820, 150, '#e9a13b'), (470, 1500, 150, '#e9a13b'), (1290, 1500, 180, '#e0607e'), (877, 620, 130, '#6f8fd0')):
            for t in (20, 160, 280):
                a.leaf(x, y, t, s * .95, '#5f8f62', .36, .1)
            a.daisy(x, y, s, c, '#ffe08a')
        a.sprig([(560, 1660), (760, 1720), (877, 1715)], '#5f8f62', 70, 6, .36, 46, thick=7)
        a.sprig([(1194, 1660), (994, 1720), (877, 1715)], '#5f8f62', 70, 6, .36, 46, thick=7)
        # a needle with its thread
        stroke(a, [(1180, 1330), (1400, 1500), (1560, 1400), (1640, 1700), (1480, 1900)], red, 8)
        poly(a, [(1470, 1880), (1500, 1900), (1290, 2110)], '#8c95a6')
    d.art('Hoop', hoop, 0, seed=6)
    d.dress(d.ink('Stitch', SURF, 400, red, w / 2, 860, fit=980), 'EMBROIDERY')
    d.ink('and complain', EDIT_IT, 128, ink, w / 2, 1270, maxw=620)
    d.ink('The craft club. Wednesdays at 6, until somebody finishes a sock.', GROT, 52, ink, w / 2, 2170, maxw=1540)
    d.ink('THREAD IS ON US', SANS, 52, red, w / 2, 2290, letters=.2)
    d.save('poster', 'craft-club', 150)


@design
def home_sampler():
    d = Board((2000, 2500), '#f2e8d5')
    w, h = 2000, 2500
    red, green, blue = '#b3262e', '#4d7a4b', '#2f4f86'

    def sampler(a):
        def cross(x, y, c, k=6.2):
            a.path('M%.1f %.1fl%.1f %.1fM%.1f %.1fl-%.1f %.1f' % (x - k, y - k, 2 * k, 2 * k, x + k, y - k, 2 * k, 2 * k), 'none', c, 4.6)
        box(a, 0, 0, w, h, '#f2e8d5')
        box(a, 60, 60, w - 120, h - 120, 'none', 0, '#8a5a34', 46)
        box(a, 60, 60, w - 120, h - 120, 'none', 0, '#a8734a', 20)
        s = 16
        for i in range(9, 116):
            for j, f in ((9, 1), (146, -1)):
                for k in range(5):
                    if (i + k) % 10 in (0,) or (i - k) % 10 == 0:
                        cross(i * s, (j + f * k) * s, red)
                cross(i * s, (j - f * 2) * s, green)
        for j in range(12, 144):
            for i, f in ((9, 1), (115, -1)):
                for k in range(5):
                    if (j + k) % 10 == 0 or (j - k) % 10 == 0:
                        cross((i + f * k) * s, j * s, red)
                cross((i - f * 2) * s, j * s, green)
        # a house between two trees
        x0, y0 = 62, 124
        for i in range(-13, 14):
            for j in range(18):
                window = (abs(abs(i) - 7) <= 2 and 4 <= j <= 9) or (abs(i) <= 2 and j < 9)
                cross((x0 + i) * s, (y0 - j) * s, '#e0b24a' if window else red)
        for j in range(13):
            for i in range(-16 + j, 17 - j):
                cross((x0 + i) * s, (y0 - 18 - j) * s, blue)
        for tx in (30, 94):
            for j in range(7):
                for i in (-1, 0, 1):
                    cross((tx + i) * s, (y0 - j) * s, '#7a4f2c')
            for i in range(-9, 10):
                for j in range(-11, 12):
                    if i * i / 81 + j * j / 121 <= 1:
                        cross((tx + i) * s, (y0 - 17 + j) * s, red if (i * 3 + j * 5) % 23 == 0 else green)
        for i in range(16, 110):
            cross(i * s, (y0 + 1) * s, green)
            if i % 3 == 0:
                cross(i * s, (y0 + 2) * s, green)
    d.art('Sampler', sampler, 0)
    d.dress(d.ink('HOME', BLACK, 420, red, w / 2, 400, fit=1180, letters=.06), 'CROSS_STITCH')
    d.ink('is where the charger is', GARAMOND_IT, 150, blue, w / 2, 900, maxw=1400)
    d.save('poster', 'home-sampler', 200)


@design
def paint_and_wine():
    d = Board(POSTER, '#fdfaf3')
    ink, wine = '#2a3350', '#8f2245'

    def paint(a):
        r = a.r
        for x, y, s, c in ((380, 1350, 420, '#8fc7e8'), (1330, 1480, 460, '#f3a6b8'), (860, 1820, 420, '#f6cf7a'), (1420, 1030, 260, '#a9d9b4'), (280, 1900, 260, '#c9b0e8')):
            for k in range(4):
                pts = [polar(x + r.uniform(-20, 20), y + r.uniform(-20, 20), i * 30, s * (1 - k * .16) * r.uniform(.8, 1.08)) for i in range(12)]
                a.shape(pts, c, opacity=.34)
            for k in range(9):
                t, far = r.uniform(0, 360), r.uniform(1.05, 1.4)
                disc(a, *polar(x, y, t, s * far), r.uniform(6, 26), c, opacity=.6)
        drink(a, 640, 1990, 760, 'wine', wine, ink=ink, w=13)
        # brushes in a jar
        for x0, t, c in ((1130, -13, '#e8573c'), (1210, -2, '#2f6fb0'), (1290, 10, '#3f8f63')):
            a.group(lambda: (box(a, -15, -760, 30, 560, '#d9a566', 12), box(a, -22, -840, 44, 110, '#b9bfca'), a.shape([(-30, -836), (-36, -930), (0, -1050), (34, -930), (30, -836)], c)), 'translate(%d 2050) rotate(%d)' % (x0, t))
        box(a, 1020, 1560, 380, 430, '#dfeef4', 40, ink, 11, .95)
        box(a, 1036, 1690, 348, 288, '#a8cfe0', 30, opacity=.8)
    d.art('Paint', paint, 0, seed=12)
    d.dress(d.ink('Paint', SOFT, 480, '#3c7fd0', 110, 150, 'left', fit=1180), 'WATERCOLOR')
    d.ink('& wine', EDIT_IT, 340, wine, 1650, 560, 'right')
    d.ink('You cannot do it wrong,\nafter the second glass\nyou will not care.', GROT, 60, ink, 116, 720, 'left', spacing=-.02)
    d.ink('THURSDAY 7 PM', GROT, 84, wine, 110, 2220, 'left')
    d.ink('Your Studio, 12 Main Street', GROT, 50, ink, 112, 2330, 'left')
    d.ink('25 €', ANTON, 220, ink, 1644, 2210, 'right', tall=170)
    d.save('poster', 'paint-and-wine', 150)


@design
def cookie_day():
    d = Board(POSTER, '#8fd6d0')
    ink, cream, pink = '#40241a', '#fff6e4', '#ff7fab'

    def bakery(a):
        for i in range(12):
            for j in range(17):
                disc(a, 80 + i * 150 + (j % 2) * 75, 80 + j * 150, 17, '#a6e2dc')

        def cookie(x, y, s, top=None):
            disc(a, x, y + s * .06, s, '#a8692e', opacity=.5)
            a.shape([polar(x, y, q * 24, s * a.r.uniform(.96, 1.04)) for q in range(15)], '#d99a52')
            if top:
                a.shape([polar(x, y, q * 30, s * a.r.uniform(.76, .9)) for q in range(12)], top)
                for q in range(16):
                    p = polar(x, y, q * 137.5 + a.r.uniform(-9, 9), s * .68 * math.sqrt((q + .5) / 16))
                    box(a, p[0], p[1], s * .17, s * .055, a.r.choice(('#ffffff', '#ffe14a', '#5aa9f0', '#ff5a5a')), s * .03, turn=a.r.uniform(0, 180))
            else:
                for q in range(11):
                    p = polar(x, y, q * 137.5, s * .78 * math.sqrt((q + .5) / 11))
                    a.shape([polar(*p, k * 72, s * .12 * a.r.uniform(.8, 1.2)) for k in range(5)], ink)
        cookie(420, 1300, 330)
        cookie(1290, 1240, 350, pink)
        cookie(860, 1650, 360, '#fff6e4')
        cookie(1480, 1830, 250)
        cookie(210, 1850, 260, '#9d6be8')
        box(a, 0, 2080, W, 420, cream)
        a.path(scallop(-60, 2080, W + 120, 600, 110), cream)
    d.art('Cookies', bakery, 0, seed=8)
    d.dress(d.ink('Cookie', BALOO, 480, '#ff86b7', W / 2, 180, fit=1460, letters=.04), 'COOKIE')
    d.ink('day', SURF, 330, ink, W / 2, 620)
    d.ink('Eat one, hide one, take one home', SOFT, 84, ink, W / 2, 2150, maxw=1500)
    d.ink('Saturday from 10. Your Bakery, 12 Main Street', GROT, 54, '#d8437c', W / 2, 2310)
    d.save('poster', 'cookie-day', 150)


@design
def street_festival():
    d = Board(POSTER, '#1b1c20')
    pink, cyan, yellow = '#ff3f8e', '#23d3ee', '#ffe23d'

    def wall(a):
        for j in range(32):
            for i in range(-1, 10):
                x = i * 200 + (100 if j % 2 else 0)
                box(a, x, j * 80, 192, 72, mix('#26272d', '#303239', a.r.random()), 4)
        for x, y, s, c in ((340, 1350, 420, cyan), (1400, 1500, 460, yellow), (900, 1900, 380, pink)):
            glow(a, x, y, s, c, .5)
            for k in range(70):
                p = polar(x, y, a.r.uniform(0, 360), s * a.r.uniform(.3, 1.15))
                disc(a, *p, a.r.uniform(2, 11), c, opacity=.8)
        # a crown and arrows by hand
        stroke(a, [(300, 590), (250, 380), (380, 490), (450, 330), (530, 490), (650, 370), (610, 590), (300, 590)], yellow, 24, soft=False)
        arrow(a, [(1180, 480), (1360, 420), (1520, 520)], cyan, 22, 90)
        # a spray can
        a.group(lambda: (box(a, -130, -330, 260, 620, '#e9ecf2', 26), box(a, -130, -160, 260, 300, pink), box(a, -130, -330, 60, 620, '#ffffff', 26, opacity=.5), a.path('M-130 -320Q-120 -410 -60 -420H60Q120 -410 130 -320Z', '#aeb4c0'), box(a, -44, -490, 88, 76, '#ffffff', 10), disc(a, -44, -452, 9, '#1b1c20'), a.path(bolt_path(0, -10, 100), yellow)), 'translate(1290 1700) rotate(14)')
        for k in range(60):
            t, far = a.r.uniform(176, 206), a.r.uniform(60, 420)
            disc(a, *polar(1340, 1240, t, far), a.r.uniform(3, 8 + far / 40), pink, opacity=.75)

    def bolt_path(x, y, s):
        return 'M' + 'L'.join('%.1f %.1f' % (x + u * s, y + v * s) for u, v in ((.18, -1), (-.46, .12), (-.04, .12), (-.2, 1), (.48, -.22), (.06, -.22), (.42, -1))) + 'Z'
    d.art('Wall', wall, 0, seed=5)
    d.dress(d.ink('Street', BRUSH_SCRIPT, 700, pink, W / 2, 660, fit=1380), 'SPRAY')
    d.ink('ART FESTIVAL', ANTON, 240, '#ffffff', 90, 1420, 'left', fit=880)
    d.ink('12 walls,\n30 artists,\none patient\nneighborhood', GROT, 74, '#ffffff', 96, 1680, 'left', spacing=-.04)
    d.rect(0, 2240, W, 240, yellow, 'Foot')
    d.ink('7 TO 9 JUNE', ANTON, 150, '#1b1c20', 90, 2360, 'left', 'middle')
    d.ink('bring old shoes', HAND, 120, '#1b1c20', W - 90, 2360, 'right', 'middle')
    d.save('poster', 'street-art', 150)


@design
def sports_day():
    d = Board(POSTER, '#0f5a3c')
    cream, red = '#fdf3dc', '#d8302f'

    def field(a):
        for i in range(9):
            if i % 2:
                box(a, 0, i * 276, W, 276, '#126846')
        disc(a, W / 2, 1540, 440, 'none', cream, 14)
        a.path('M0 1540H%d' % W, 'none', cream, 14)
        ball(a, W / 2, 1540, 310)
        for x, y, r in ((220, 1120, 60), (1540, 1830, 70), (1530, 1130, 44), (240, 1850, 48)):
            a.path(star_path(x, y, r), cream)
    d.art('Field', field, 0)
    d.ink('the great big', SURF, 170, cream, W / 2, 130)
    d.dress(d.ink('SPORTS', SLAB, 420, red, W / 2, 380, fit=1460), 'VARSITY')
    d.ink('day', SURF, 250, cream, W / 2, 750)
    d.ink('PARENTS AGAINST KIDS', SLAB, 110, cream, W / 2, 2090, fit=1500)
    d.ink('The kids are favorites. Saturday at 10, on the school field.', GROT, 54, cream, W / 2, 2250, maxw=1500)
    d.ink('Lemonade for everyone, medals too', EDIT_IT, 74, '#ffd35c', W / 2, 2340)
    d.save('poster', 'sports-day', 150)


@design
def paper_night():
    d = Board(POSTER, '#16324f')

    def layers(a):
        cols = ('#1d4266', '#25557f', '#2f6c98', '#3f86b0', '#62a6c6', '#93c6d9', '#c3e2e6')
        for i, c in enumerate(cols):
            k = 90 + i * 92
            pts = [polar(W / 2, 1480, q * 22.5, (1030 - i * 135) * (1 + .09 * math.sin(q * 1.9 + i * 1.3))) for q in range(16)]
            a.path(smooth([(x, y + 16) for x, y in pts], True), '#0b1c30', opacity=.34)
            a.shape(pts, c)
        # the moon, cut out, with its shadow
        for dy, c in ((14, '#0b1c30'), (0, '#ffd772')):
            a.path('M960 %da150 150 0 1 0 110 220a120 120 0 1 1 -110 -220Z' % (1280 + dy), c, opacity=.34 if dy else 1)
        for x, y, q in ((640, 1560, 30), (1120, 1480, 22), (760, 1660, 20), (560, 1420, 18)):
            a.path(star_path(x, y, q), '#fffaf0')
        # a small boat and a whale of paper
        poly(a, [(1060, 1290), (1260, 1290), (1210, 1350), (1110, 1350)], '#e8573c')
        poly(a, [(1160, 1140), (1160, 1280), (1250, 1280)], '#fffaf0')
        poly(a, [(1146, 1170), (1146, 1280), (1076, 1280)], '#f3e2c4')
        a.shape([(840, 1760), (940, 1670), (1100, 1670), (1190, 1760), (1260, 1730), (1240, 1820), (1140, 1860), (920, 1850)], '#16324f')
        disc(a, 910, 1760, 9, '#ffffff')
    d.art('Layers', layers, 0, seed=2)
    d.dress(d.ink('PAPER', BLACK, 400, '#ff7a59', W / 2, 180, fit=1420), 'PAPERCUT')
    d.ink('has a night life', EDIT_IT, 150, '#fdf0d5', W / 2, 540)
    d.ink('Scissors, glue and a story read aloud. Ages 6 to 96.', GROT, 52, '#fdf0d5', W / 2, 2280, maxw=1540)
    d.ink('FRIDAY 7 PM, THE LIBRARY', SANS, 50, '#ffc94d', W / 2, 2370, letters=.16)
    d.save('poster', 'paper-night', 150)


@design
def good_type():
    d = Board(POSTER, '#e7e2d8')
    ink = '#3b3a36'
    d.grain(.03)
    d.frame(box_path(80, 80, W - 160, H - 160), '#c9c2b3', 4)
    d.dress(d.ink('Less', EDIT, 800, '#6f7f6a', W / 2, 620, fit=1240), 'LETTERPRESS')
    d.ink('but with better bread', EDIT_IT, 140, ink, W / 2, 1400, maxw=1300)
    d.art('Bread', lambda a: a.group(lambda: (a.shape([(600, 1750), (640, 1610), (870, 1550), (1110, 1600), (1160, 1740), (1040, 1800), (720, 1806)], 'none', stroke=ink, width=7),
                              [stroke(a, [(740 + i * 90, 1640 - i % 2 * 10), (790 + i * 90, 1710)], ink, 7) for i in range(4)]), 'translate(0 90)'), 1.5, seed=3)
    d.ink('A THOUGHT FOR THE KITCHEN WALL', SANS, 36, ink, W / 2, 2230, letters=.24)
    d.save('poster', 'less-but-better', 150)


@design
def big_idea():
    d = Board(POSTER, '#fdfcf7')
    ink, yellow = '#22304a', '#ffd23f'

    def page(a):
        grid(a, 0, 0, W, H, 62, '#dfe7f0', 3)
        a.path('M190 0V%d' % H, 'none', '#f3a0a0', 5)
        disc(a, W / 2 + 80, 1420, 330, yellow, opacity=.85)
        a.line([(780, 1690), (770, 1600), (640, 1420), (720, 1160), (957, 1090), (1190, 1160), (1270, 1420), (1140, 1600), (1130, 1690)], 13, 13, ink)
        for y in (1720, 1780, 1840):
            a.line([(790, y), (1120, y - 14)], 15, 13, ink)
        a.line([(870, 1900), (1040, 1890)], 20, 18, ink)
        a.line([(880, 1680), (860, 1450), (920, 1390), (957, 1460), (1000, 1390), (1056, 1450), (1030, 1680)], 9, 9, ink)
        for t in (-160, -130, -105, -75, -50, -20):
            a.line([polar(957, 1420, t, 440), polar(957, 1420, t, 560)], 15, 11, ink)
        arrow(a, [(1480, 2040), (1390, 1900), (1240, 1830)], '#e8503a', 11, 60)
    d.art('Page', page, 2.0, seed=4)
    d.dress(d.ink('Big idea', SLAB, 420, ink, W / 2 + 70, 260, fit=1340), 'SKETCH')
    d.ink('we wrote it down this time', HAND, 130, '#e8503a', W / 2 + 80, 660, maxw=1300)
    d.ink('it is\nmostly coffee', HAND, 96, '#e8503a', 1480, 2080, spacing=-.2)
    d.ink('Workshop, Tuesday at 10, the small room', HAND, 92, ink, 270, 2330, 'left', maxw=1400)
    d.save('poster', 'big-idea', 150)


# ---- to wear and to stick ----

@design
def shirt_retro():
    d = Board(SHIRT, '#f3e7d0')
    w = 2400
    cols = ('#e9a23b', '#e0702f', '#c8432f', '#7c2f3a')
    d.art('Arcs', lambda a: (arcs(a, w / 2, 1330, 420, 110, 4, list(cols), 84, 180, 360), 
                             a.path('M870 1330a330 330 0 0 1 660 0Z', '#f6c75e')), 0)
    d.ink('NAP', SOFT, 430, '#3a2018', w / 2, 1480, fit=900)
    d.ink('enthusiast', SURF, 230, '#c8432f', w / 2, 1850)
    d.ink('EST. AFTER LUNCH', SANS, 64, '#3a2018', w / 2, 2170, letters=.3)
    d.save('shirt', 'nap-enthusiast', 300)


@design
def shirt_cat():
    d = Board(SHIRT, '#1d1d26')
    w = 2400

    def moon(a):
        disc(a, w / 2, 1130, 620, '#ffcf5c')
        for x, y, r in ((960, 820, 70), (1480, 1000, 100), (900, 1240, 50)):
            disc(a, x, y, r, '#f2b93e')
        cat(a, w / 2, 1290, 430, '#2c2c3a', '#ffcf5c')
        for x, y, r in ((480, 560, 50), (1950, 520, 64), (1990, 1320, 40), (420, 1240, 44)):
            twinkle(a, x, y, r * 1.4, '#ffcf5c')
    d.art('Moon', moon, 0)
    d.ink('NOT A', GROT, 200, '#ffffff', w / 2, 1830, letters=.02)
    d.ink('morning person', SURF, 230, '#ffcf5c', w / 2, 2030)
    d.save('shirt', 'not-a-morning-person', 300)


@design
def sticker_sheet():
    d = Board(STICKERS, '#cfe3ff')
    w, h = STICKERS
    ink = '#2a2440'

    def sheet(a):
        def stick(x, y, s, draw):
            shade(a, x - s * .9, y - s * .9, s * 1.8, s * 1.8, s * .9, 10, .1)
            disc(a, x, y, s * 1.02, '#ffffff')
            draw(x, y)
        stick(320, 330, 240, lambda x, y: (disc(a, x, y, 216, '#ffd35c'), cat(a, x, y + 20, 130, '#f2a35a')))
        stick(840, 330, 240, lambda x, y: (disc(a, x, y, 216, '#ff9fb5'), cupcake(a, x, y + 20, 130, '#fff3f6', '#e0406a')))
        stick(1780, 330, 240, lambda x, y: (disc(a, x, y, 216, '#8fd9b0'), mug(a, x - 10, y + 30, 120, '#ffffff', '#5a3320', '#ffffff')))
        stick(320, 1170, 240, lambda x, y: (disc(a, x, y, 216, '#b79bff'), a.path(heart_path(x, y + 6, 130), '#ff5a7f')))
        stick(1260, 1170, 240, lambda x, y: (disc(a, x, y, 216, '#7cc6ff'), bear(a, x, y + 14, 126)))
        stick(1780, 1170, 240, lambda x, y: (disc(a, x, y, 216, '#ffb56b'), a.path(star_path(x, y + 8, 160), '#fffbe8'), _eyes(a, x, y + 16, 130, ink), _smile(a, x, y + 40, 130, ink)))
    d.art('Stickers', sheet, 0)
    d.dress(d.ink('wow', PUFF, 250, '#ff5a7f', 1310, 200, maxw=420), 'STICKER')
    d.dress(d.ink('oh no', PUFF, 220, '#3f8cff', 795, 1060, maxw=470), 'STICKER')
    d.dress(d.ink('later, maybe', PUFF, 220, '#16b378', w / 2, 680, maxw=1300), 'STICKER')
    d.save('ticket', 'sticker-sheet', 300)


# ---- logos and a card ----

@design
def logo_barber():
    d = Board(LOGO, '#f3ead7')
    ink, red, blue = '#1f2329', '#c2352b', '#27497d'

    def sign(a):
        disc(a, 540, 540, 430, ink)
        disc(a, 540, 540, 404, 'none', '#f3ead7', 5)
        clipped(a, box_path(494, 300, 92, 340, 10), lambda: (box(a, 494, 300, 92, 340, '#f3ead7'), [poly(a, [(494, y), (586, y - 70), (586, y - 36), (494, y + 34)], (red, blue)[i % 2]) for i, y in enumerate(range(300, 760, 66))]))
        for y in (276, 640):
            box(a, 474, y, 132, 28, '#d9b36a', 10)
        disc(a, 540, 256, 30, '#d9b36a')
        for s in (-1, 1):
            a.path(star_path(540 + s * 210, 470, 34), '#d9b36a')
    d.art('Sign', sign, 0)
    d.ink('SHARP', SLAB, 130, '#f3ead7', 540, 700, fit=520)
    d.ink('& kind', SURF, 84, '#d9b36a', 540, 820)
    d.ink('19', ANTON, 70, '#f3ead7', 410, 470, v='middle')
    d.ink('87', ANTON, 70, '#f3ead7', 670, 470, v='middle')
    d.save('logo', 'sharp-and-kind')


@design
def logo_flowers():
    d = Board(LOGO, '#ffe9e4')
    ink, rose = '#7b2d3b', '#e0708a'

    def bunch(a):
        for x, y, t in ((540, 600, -90), (540, 600, -122), (540, 600, -58)):
            q = polar(x, y, t, 210)
            stroke(a, [(540, 760), (x + (q[0] - x) * .4, 620), q], ink, 7)
            a.ink_tulip(*q, 130, ink, 7, rose, t)
        for t in (-160, -20):
            a.ink_leaf(540, 690, t, 190, ink, 6, '#9fb58c')
    d.art('Bunch', bunch, 1.0, seed=4)
    d.ink('Tuesday', EDIT_IT, 190, ink, 540, 740)
    d.ink('FLOWERS FOR NO REASON', SANS, 38, ink, 540, 960, letters=.2)
    d.save('logo', 'tuesday-flowers')


@design
def logo_gym():
    d = Board(LOGO, '#121316')
    lime = '#d6ff3d'
    d.art('Bar', lambda a: ([box(a, 540 + s * k - ww / 2, 330 - hh / 2, ww, hh, lime, 10) for s in (-1, 1) for k, ww, hh in ((210, 54, 240), (280, 44, 180), (336, 32, 110))], box(a, 200, 314, 680, 32, lime, 8)), 0)
    d.ink('HEAVY', ANTON, 400, '#ffffff', 540, 520, fit=820)
    d.ink('but friendly', SURF, 130, lime, 540, 860)
    d.save('logo', 'heavy-but-friendly')


@design
def card_photo():
    d = Board(VISIT, '#f5efe6')
    w, h = VISIT
    ink, clay = '#2a2320', '#c65a38'
    d.picture('weekend-sale-1', 660, 0, 390, h, focus=(.5, .1))
    d.rect(640, 0, 20, h, clay, 'Line')
    d.ink('Your', EDIT, 130, ink, 60, 70, 'left')
    d.ink('Name', EDIT_IT, 130, clay, 60, 180, 'left')
    d.ink('Carpenter, sings while working', GROT_TEXT, 30, ink, 64, 340, 'left', maxw=540)
    for i, (kind, text) in enumerate((('phone', '0700 000 000'), ('web', 'yourwebsite.com'))):
        y = 462 + i * 62
        d.art('Sign', lambda a, kind=kind, y=y: icon(a, kind, 82, y, 18, clay), 0)
        d.ink(text, GROT, 30, ink, 118, y, 'left', 'middle')
    d.save('business', 'card-photo', 300)
