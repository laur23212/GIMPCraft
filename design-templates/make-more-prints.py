# Posters and cards. make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""

W, H = POSTER       # 1754 x 2480


# ---- posters ----

@design
def slow_down():
    d = Board(POSTER, '#fbeed3')
    red, orange, teal = '#d9432a', '#f39a2b', '#1f7a78'
    s = W / 14

    def signs(a):
        checker(a, 0, 0, 14, 2, s, red)
        checker(a, 0, H - 2 * s, 14, 2, s, red)
        arcs(a, W, H - 2 * s, 170, 62, 5, [orange, red, teal, orange, red], 44, 180, 270)
        arcs(a, 0, 2 * s, 170, 62, 5, [orange, red, teal, orange, red], 44, 0, 90)

        def flower():
            a.path(petal_path(0, 0, 8, 330, .22), '#ffffff', teal, 14)
            disc(a, 0, 0, 142, orange, teal, 14)
            for q in (-46, 46):
                disc(a, q, -22, 13, teal, ry=22)
            a.path('M-62 26Q0 96 62 26', 'none', teal, 13)
            for q in (-84, 84):
                disc(a, q, 22, 20, red, opacity=.6)
        at(a, 1290, 640, flower, .92, 12)
        twinkle(a, 300, 1960, 90, teal)
        twinkle(a, 430, 2070, 50, red)
        twinkle(a, 930, 480, 60, red)
    d.art('Patterns', signs, 0)
    d.ink('Slow', GROOVY, 640, red, 130, 700, 'left', maxw=1100)
    d.ink('down', GROOVY, 640, teal, W - 120, 1150, 'right', maxw=1240)
    d.ink('nobody is timing you', SURF, 124, red, W / 2, 1740)
    d.save('poster', 'slow-down', 150)


@design
def mountain_travel():
    d = Board(POSTER, '#f6ead2')
    ink = '#1d3b4c'
    x, y, w, h = 90, 90, W - 180, 1800

    def picture(a):
        def land():
            box(a, x, y, w, h, gradient(a, ['#f29b72', '#f8c795', '#fdeccb'], 90, (x, y, w, 1100)))
            disc(a, 1180, 660, 190, '#fff7e2')
            for q, r in ((520, 330), (1340, 420), (260, 560)):
                box(a, q - 230, r, 460, 20, '#fff7e2', 10, opacity=.7)
                box(a, q - 130, r + 38, 380, 16, '#fff7e2', 8, opacity=.5)
            peaks(a, [(330, 700, 460), (1450, 640, 520)], 1500, '#9aa9c4', '#fffaf0', '#7f90b0')
            peaks(a, [(860, 440, 620)], 1560, '#5f7ba1', '#fffaf0', '#48638a')
            hills(a, 1330, 70, '#4f8a80', 5, 1900)
            for i in range(26):
                q = 60 + i * 66
                fir(a, q, 1430 + 40 * math.sin(i * 1.3), a.r.uniform(130, 210), '#2f6a62')
            hills(a, 1520, 50, '#2f6a62', 4, 1900, 2)
            # a road, a small house and a train of trees
            a.path('M820 1900C780 1760 1080 1700 980 1610C920 1560 880 1560 900 1530L930 1530C950 1560 1090 1560 1100 1640C1110 1740 960 1780 1040 1900Z', '#f6ead2')
            house(a, 520, 1660, 170, 120, '#f6ead2', '#d5543a', '#f8c795')
            for q, r, s in ((180, 1880, 520), (330, 1900, 390), (1580, 1890, 600), (1420, 1900, 430), (60, 1900, 400)):
                fir(a, q, r, s, '#183f43')
        clipped(a, box_path(x, y, w, h), land)
    d.art('Mountains', picture, 0, seed=8)
    d.ink('CARPATHIANS', GOTHIC, 300, ink, W / 2, 1950, fit=w)
    d.ink('Go up. The view is on the house.', EDIT_IT, 92, '#d5543a', W / 2, 2290)
    d.save('poster', 'mountain-travel', 150)


@design
def seaside():
    d = Board(POSTER, '#2aa7b5')

    def beach(a):
        a.path(smooth([(-60, 1340), (330, 1270), (760, 1380), (1230, 1290), (W + 60, 1390)]) + 'V%dH-60Z' % (H + 50), '#ffffff')
        a.path(smooth([(-60, 1400), (330, 1330), (760, 1440), (1230, 1350), (W + 60, 1450)]) + 'V%dH-60Z' % (H + 50), '#f7dfb0')
        for y, c in ((1150, '#4bbac4'), (1010, '#4bbac4'), (860, '#38b0bc')):
            a.path(smooth([(q, y + 26 * math.sin(q / 150 + y)) for q in range(-60, W + 120, 90)]), 'none', c, 16)

        def umbrella(x, y, r, c1, c2):
            disc(a, x + r * .16, y + r * .2, r, '#8a6a4c', opacity=.25)
            for i in range(10):
                p, q = polar(x, y, i * 36, r), polar(x, y, i * 36 + 36, r)
                a.path('M%.1f %.1fL%.1f %.1fQ%.1f %.1f %.1f %.1fZ' % (x, y, *p, *polar(x, y, i * 36 + 18, r * .98), *q), c1 if i % 2 else c2)
            disc(a, x, y, r * .06, '#ffffff')

        def towel(x, y, w, h, c1, c2, t):
            def draw():
                box(a, -w / 2, -h / 2, w, h, c1, 8)
                for i in range(5):
                    box(a, -w / 2, -h / 2 + (i * 2 + 1) * h / 11, w, h / 11, c2)
            at(a, x, y, draw, 1, t)
        towel(520, 2070, 250, 520, '#ffffff', '#ef5a3c', 14)
        towel(1240, 2110, 250, 520, '#ffd23f', '#ffffff', -10)
        umbrella(330, 1740, 300, '#ef5a3c', '#ffffff')
        umbrella(1450, 1700, 250, '#ffd23f', '#ffffff')

        def ring_():
            disc(a, 0, 0, 105, 'none', '#ffffff', 62)
            for i in range(4):
                p, q = polar(0, 0, i * 90 + 24, 105), polar(0, 0, i * 90 + 66, 105)
                a.path('M%.1f %.1fA105 105 0 0 1 %.1f %.1f' % (*p, *q), 'none', '#ef5a3c', 62, cap='butt')
        at(a, 1480, 1090, ring_)
        disc(a, 900, 1790, 62, '#ef5a3c')
        a.path('M838 1790a62 62 0 0 1 124 0Z', '#ffffff')
        for x, y in ((880, 2230), (940, 2130), (870, 2020)):
            for k in (-16, 16):
                disc(a, x + k, y + k, 13, '#e0c189', ry=24)
    d.art('Beach', beach, 0)
    d.ink('SEA', ANTON, 700, '#ffffff', W / 2, 110, fit=1100)
    d.ink('you soon', SURF, 250, '#ffe14d', W / 2, 860)
    d.ink('JULY · AUGUST · EVERY DAY YOU CAN', SPACE, 44, '#7a5530', W / 2, 2400, letters=.12)
    d.save('poster', 'sea-you-soon', 150)


@design
def coffee_walker():
    d = Board(POSTER, '#e8c9a0')
    brown, cream, red = '#4b2a1b', '#fff4e0', '#e0482f'

    def walker(a):
        sunrays(a, W / 2, 1380, 20, 0, 1900, '#efd6b3')
        disc(a, 880, 2130, 420, '#c9a274', ry=36)
        ink = 26
        # legs, arms
        for p in ([(780, 1780), (720, 1930), (650, 2070)], [(970, 1780), (1060, 1920), (1120, 2050)]):
            stroke(a, p, brown, ink)
        for x, y, t in ((610, 2090, -6), (1160, 2060, -24)):
            def shoe():
                a.path('M-110 40Q-120 -50 -30 -60L30 -50Q60 -10 120 0Q150 10 146 40Z', cream, brown, 16)
                a.path('M-112 40H146', 'none', red, 20)
            at(a, x, y, shoe, 1, t, flip=x < 800)
        stroke(a, [(560, 1420), (400, 1500), (380, 1330)], brown, ink)
        stroke(a, [(1190, 1420), (1370, 1370), (1410, 1200)], brown, ink)
        for x, y, thumb in ((376, 1290, -1), (1420, 1160, 1)):
            disc(a, x, y, 66, cream, brown, 16)
            for k in (-1, 0, 1):
                box(a, x + k * 40 - 21, y - 112, 42, 84, cream, 21, brown, 14, turn=k * 16)
            box(a, x + thumb * 58 - 22, y - 36, 44, 76, cream, 21, brown, 14, turn=thumb * 58)
        # the paper cup
        poly(a, [(560, 1010), (1190, 1010), (1110, 1800), (640, 1800)], cream, brown, 22)
        poly(a, [(577, 1180), (1173, 1180), (1132, 1590), (618, 1590)], red, brown, 16)
        box(a, 520, 930, 710, 96, brown, 40)
        a.path('M590 930L620 850H1130L1160 930Z', brown)
        # a face
        for q in (780, 970):
            disc(a, q, 1330, 52, '#ffffff', brown, 12, ry=70)
            disc(a, q + 12, 1346, 26, brown, ry=38)
            disc(a, q + 22, 1328, 9, '#ffffff')
        a.path('M770 1450Q875 1580 980 1450Q875 1490 770 1450Z', brown, brown, 14)
        a.path('M836 1520Q875 1490 914 1520Q875 1552 836 1520Z', '#ff9a86')
        for q in (690, 1060):
            disc(a, q, 1440, 38, '#ff9a86', opacity=.75)
        for x in (760, 875, 990):
            a.line([(x, 790), (x - 36, 720), (x + 30, 650), (x - 8, 580)], 24, 12, cream)
        for x, y, r in ((300, 1000, 80), (1500, 900, 90), (1440, 1020, 46), (240, 1700, 60), (1540, 1660, 70)):
            twinkle(a, x, y, r, cream)
    d.art('Cup on a walk', walker, 0, seed=2)
    d.ink('But first,', SURF, 170, red, W / 2, 110)
    d.ink('COFFEE', GROOVY, 380, brown, W / 2, 300, fit=1300)
    d.ink('YOUR CAFÉ · 12 MAIN STREET · OPEN AT SEVEN', SPACE, 46, brown, W / 2, 2290, letters=.1)
    d.save('poster', 'but-first-coffee', 150)


@design
def live_tonight():
    d = Board(POSTER, '#0f0f12')
    red, paper = '#ff3b1f', '#f3ede2'
    d.ink('NORA', GOTHIC, 900, red, W / 2, 90, fit=1574)
    d.art('Circle', lambda a: disc(a, W / 2, 1300, 700, red), 0)
    d.picture('stock-team-2', W / 2 - 600, 700, 1200, 1200, 'ellipse', gray=True, focus=(.5, .3))
    d.ink('VALE', GOTHIC, 900, paper, W / 2, 1520, tall=420)
    d.rect(620, 640, 514, 96, paper, 'Label', 48)
    d.ink('ONE NIGHT ONLY', SPACE, 40, '#0f0f12', W / 2, 688, v='middle', letters=.06)
    for x, text, align in ((90, '20', 'left'), (W / 2, 'AUGUST', 'center'), (W - 90, '21:00', 'right')):
        d.ink(text, GOTHIC, 260, paper, x, 2030, align, tall=170)
    d.rule(W / 2, 2246, 1574, red, 6)
    d.ink('The Old Factory, 12 Main Street', SPACE, 46, paper, 90, 2290, 'left')
    d.ink('Tickets at the door, 15 €', SPACE, 46, paper, W - 90, 2290, 'right')
    d.save('poster', 'live-tonight', 150)


@design
def spring_fair():
    d = Board(POSTER, '#fdf4e3')
    pink, orange, blue, green, yellow = '#f26d85', '#f58a3c', '#4a63d8', '#2f7a58', '#ffc93c'

    def flower(a, x, y, s, n, c, m, t=0):
        a.path(petal_path(x, y, n, s, .24, t), c)
        disc(a, x, y, s * .3, m)
        for i in range(n):
            disc(a, *polar(x, y, t + i * 360 / n, s * .5), s * .05, dark(c, .18))

    def leaf(a, x, y, t, s, c):
        p, q = (x, y), polar(x, y, t, s)
        m1, m2 = polar(*polar(x, y, t, s * .5), t + 90, s * .34), polar(*polar(x, y, t, s * .5), t - 90, s * .34)
        a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1fZ' % (*p, *m1, *q, *m2, *p), c)
        stroke(a, [polar(x, y, t, s * .12), polar(x, y, t, s * .82)], light(c, .4), s * .03)

    def meadow(a):
        for i in range(7):
            x = 60 + i * 272
            for k, (dx, t) in enumerate(((-70, -115), (70, -65), (0, -90))):
                leaf(a, x + dx, 2560, t + a.r.uniform(-8, 8), a.r.uniform(420, 640), green if k % 2 else '#5fa070')
        for i, (x, y, s, n, c, m) in enumerate(((170, 2120, 190, 8, pink, yellow), (520, 2250, 170, 6, blue, '#fdf4e3'), (860, 2080, 210, 9, orange, '#7a2f4a'), (1230, 2250, 180, 7, yellow, orange), (1580, 2110, 200, 8, pink, yellow),
                                                (340, 1960, 90, 6, yellow, orange), (690, 1960, 80, 5, pink, yellow), (1080, 1950, 90, 6, blue, yellow), (1400, 1980, 84, 5, orange, '#fdf4e3'))):
            stroke(a, [(x, 2520), (x + 10, (y + 2520) / 2), (x, y)], green, 18)
            flower(a, x, y, s, n, c, m, i * 11)
        for x, y, t, c in ((110, 130, 40, green), (330, 90, 80, '#5fa070'), (70, 380, 10, '#5fa070'), (1640, 130, 140, green), (1420, 90, 100, '#5fa070'), (1690, 380, 170, '#5fa070')):
            leaf(a, x, y, t, 260, c)
        flower(a, 150, 170, 170, 8, blue, yellow)
        flower(a, 1600, 170, 170, 7, orange, '#7a2f4a')

        def butterfly():
            for q in (-1, 1):
                a.shape([(0, 0), (q * 60, -90), (q * 130, -80), (q * 120, 0), (q * 40, 30)], pink)
                a.shape([(0, 10), (q * 40, 40), (q * 90, 60), (q * 70, 110), (q * 20, 80)], orange)
                disc(a, q * 84, -44, 17, '#ffffff')
            box(a, -8, -50, 16, 130, '#3a2438', 8)
        at(a, 1470, 1200, butterfly, 1, 24)
        at(a, 250, 1130, butterfly, .8, -20)
    d.art('Flowers', meadow, 0, seed=9)
    d.ink('THE LITTLE', BALOO, 110, green, W / 2, 330, letters=.06)
    d.ink('Spring', PUFF, 460, pink, W / 2, 470, maxw=1300)
    d.ink('fair', PUFF, 460, blue, W / 2, 890)
    d.ink('Plants, honey, music and a lot of cake', BALOO, 76, green, W / 2, 1370)
    d.rect(W / 2 - 450, 1500, 900, 150, orange, 'Label', 75)
    d.ink('SATURDAY 12 APRIL, 10 AM', BALOO, 64, '#ffffff', W / 2, 1576, v='middle')
    d.ink('In the park behind the school', BALOO, 58, green, W / 2, 1710)
    d.save('poster', 'spring-fair', 150)


@design
def winter_party():
    d = Board(POSTER, '#17375e')
    cream, red, gold = '#fdf3e0', '#d8372f', '#f5c451'

    def night(a):
        glow(a, W / 2, 1500, 1200, '#4f86b8', .8)
        for i in range(90):
            disc(a, a.r.uniform(0, W), a.r.uniform(260, 1900), a.r.uniform(4, 11), '#ffffff', opacity=a.r.uniform(.5, 1))
        for x, y, r in ((190, 700, 80), (1560, 780, 90), (260, 1230, 60), (1500, 1300, 56), (1390, 560, 46), (400, 500, 44)):
            snowflake(a, x, y, r, '#a9cbe6')
        light_chain(a, -20, 40, W / 2, 60, 130, 9, (red, gold, '#6fc39a', '#ffffff'), '#0d2240', 34, 8)
        light_chain(a, W / 2, 60, W + 20, 40, 130, 9, (gold, red, '#ffffff', '#6fc39a'), '#0d2240', 34, 8)
        for x, s in ((150, 760), (1620, 820), (410, 560), (1370, 600)):
            fir(a, x, 2260, s, '#1f6b57', '#ffffff')
        hills(a, 2210, 50, '#dcebf5', 3)
        for x, w, h, c in ((560, 250, 210, '#e8a25a'), (1190, 270, 240, '#c9584a')):
            house(a, x, 2280, w, h, c, '#7a3a36', gold, '#ffffff')
        # a snowman
        x = 877
        disc(a, x, 2230, 190, '#ffffff', ry=170)
        disc(a, x, 1985, 140, '#ffffff')
        disc(a, x, 1790, 108, '#ffffff')
        for y in (1950, 2020, 2150):
            disc(a, x, y, 14, '#22314a')
        box(a, x - 110, 1866, 220, 44, red, 20)
        box(a, x + 40, 1880, 50, 170, red, 14, turn=-8)
        for q in (-36, 36):
            disc(a, x + q, 1770, 11, '#22314a')
        poly(a, [(x, 1788), (x + 96, 1806), (x, 1816)], '#f58a3c')
        a.path('M%d 1836Q%d 1862 %d 1836' % (x - 40, x, x + 40), 'none', '#22314a', 8)
        box(a, x - 130, 1688, 260, 28, '#22314a', 12)
        box(a, x - 84, 1560, 168, 136, '#22314a', 10)
        box(a, x - 84, 1650, 168, 30, red)
        stroke(a, [(x - 130, 1960), (x - 260, 1880), (x - 310, 1800)], '#7a4a30', 16)
        stroke(a, [(x + 130, 1960), (x + 260, 1900), (x + 300, 1810)], '#7a4a30', 16)
        for q, h, c, r in ((300, 130, red, gold), (450, 100, '#6fc39a', cream), (1010, 130, gold, red), (1450, 110, red, cream)):
            gift(a, q, 2370, 150, h, c, r)
        hills(a, 2360, 26, '#ffffff', 4, phase=2)
    d.art('Winter night', night, 0, seed=14)
    d.ink('Merry', SURF, 330, gold, W / 2, 330)
    d.ink('& BRIGHT', GROT, 250, cream, W / 2, 690, letters=-.03)
    d.ink('Office party, games, mulled wine', GROT_TEXT, 70, cream, W / 2, 1000)
    d.rect(W / 2 - 400, 1130, 800, 130, red, 'Label', 65)
    d.ink('FRIDAY 18 DECEMBER · 7 PM', GROT, 50, cream, W / 2, 1196, v='middle')
    d.ink('The big room, second floor', GROT_TEXT, 54, cream, W / 2, 1310)
    d.save('poster', 'merry-and-bright', 150)


@design
def new_year():
    d = Board(POSTER, '#0e0f1f')
    gold, cream = '#e9c46a', '#fff6e0'

    def sky(a):
        glow(a, W / 2, 900, 1100, '#3b3a78', .9)
        for x, y, r, c in ((330, 520, 300, gold), (1440, 430, 340, '#f29bb0'), (1500, 1190, 240, '#8fb8f0'), (240, 1240, 230, '#f29bb0')):
            firework(a, x, y, r, c, 24)
        stroke(a, [(W / 2, -40), (W / 2, 560)], '#8f8fb0', 8)
        for t in range(0, 360, 24):
            p = polar(W / 2, 850, t + 8, 460)
            twinkle(a, *p, 26 if t % 48 else 44, cream)
        mirror_ball(a, W / 2, 850, 330, '#454a7c', ('#fff6e0', '#c9b8ff', '#8d92d8', '#f0cf86', '#6a6fae'), 14)
        box(a, W / 2 - 46, 490, 92, 44, '#8f8fb0', 12)
        confetti(a, (gold, '#f29bb0', '#8fb8f0', cream), 60, 0, 1980, W, 520, 34, (240, 1900, W - 480, 460))
    d.art('Mirror ball', sky, 0, seed=21)
    d.ink('Hello,', SURF, 200, cream, W / 2, 1270)
    d.ink('NEW YEAR', ABRIL, 330, gold, W / 2, 1490, fit=1480)
    d.ink('MUSIC · SPARKLING WINE · TOO MUCH FOOD', SANS, 50, cream, W / 2, 1790, letters=.18, maxw=1480)
    for x, big, small in ((440, '31', 'DECEMBER'), (W / 2, '20:00', 'UNTIL LATE'), (1314, '35 €', 'WITH DINNER')):
        d.ink(big, ABRIL, 124, cream, x, 1950, v='top')
        d.ink(small, SANS, 36, gold, x, 2080, letters=.16)
    for x in (640, 1110):
        d.rect(x, 1945, 4, 170, gold, 'Line')
    d.ink('Your place, 12 Main Street', SANS, 50, cream, W / 2, 2230, letters=.06)
    d.save('poster', 'hello-new-year', 150)


@design
def halloween():
    d = Board(POSTER, '#f0762b')
    black = '#1b1327'

    def night(a):
        disc(a, W / 2, 1180, 640, '#ffd98a')
        disc(a, W / 2, 1180, 540, '#ffe9b8')
        # an old house on a hill
        hills(a, 1840, 60, black, 2, phase=.6)
        a.path('M620 1850V1330H700V1180L790 1020L880 1180V1290H980V1180H960L1040 1050L1120 1180H1100V1850Z', black)
        poly(a, [(590, 1340), (660, 1210), (730, 1340)], black)
        box(a, 905, 1190, 40, 120, black)
        for x, y, w, h in ((750, 1190, 74, 110), (650, 1400, 60, 100), (860, 1360, 80, 110), (1015, 1230, 50, 90), (1015, 1420, 60, 110), (745, 1560, 74, 110)):
            a.path('M%d %dv-%da%d %d 0 0 1 %d 0v%dZ' % (x, y + h, h - w // 2, w // 2, w // 2, w, h - w // 2), '#ffb52e')
            a.path('M%d %dv-%dM%d %dh%d' % (x + w // 2, y + h, h, x, y + h - 40, w), 'none', black, 7)
        a.path('M860 1850V1690a60 60 0 0 1 120 0V1850Z', '#ffb52e')
        # a tree without leaves
        for p, w in (([(1420, 1900), (1400, 1600), (1440, 1330), (1400, 1120)], 58), ([(1420, 1500), (1540, 1380), (1560, 1240)], 26), ([(1420, 1420), (1300, 1310), (1290, 1190)], 24),
                     ([(1430, 1300), (1520, 1180), (1500, 1060)], 18), ([(1400, 1560), (1300, 1490), (1220, 1480)], 18), ([(1548, 1330), (1640, 1290), (1680, 1200)], 14)):
            a.line(p, w, w * .25, black)
        for x, y, s, t in ((420, 860, 150, 0), (1290, 780, 120, 0), (300, 1180, 90, 0), (1130, 900, 70, 0), (620, 960, 64, 0)):
            bat(a, x, y, s, black)
        for i in range(9):
            q = 60 + i * 120
            box(a, q, 1800, 26, 170, black, turn=a.r.uniform(-7, 7))
        box(a, 20, 1850, 1060, 18, black)
        for x, y, s in ((330, 2110, 190), (680, 2170, 140), (1360, 2090, 210), (1060, 2190, 110)):
            pumpkin(a, x, y, s, '#f58a3c', black if s > 150 else '#ffd98a')
        a.path(smooth([(-60, 1960), (400, 1920), (900, 1970), (1400, 1910), (W + 60, 1960)]) + 'V2500H-60Z', black, opacity=0.0)
    d.art('Night', lambda a: (a.path('M-40 1880H%dV%dH-40Z' % (W + 80, H + 60), black), night(a)), 0, seed=3)
    d.ink('BOO!', PUFF, 620, black, W / 2, 110, fit=1260)
    d.ink('Come in a costume or come as you are', GROT, 66, '#ffb52e', W / 2, 2330, maxw=1500)
    d.ink('31 October · 7 pm · Your place', GROT_TEXT, 50, '#ffe9b8', W / 2, 2410)
    d.save('poster', 'boo', 150)


@design
def grand_opening():
    d = Board(POSTER, '#103c37')
    gold, cream, coral = '#e6bb68', '#fbf1dc', '#f26b4e'

    def fans(a):
        # fans, as on old cinemas
        for y in (0, H):
            for i in range(5):
                x = i * W / 4
                for k, r in enumerate((250, 204, 158, 112, 66)):
                    disc(a, x, y, r, '#17504a' if k % 2 == 0 else '#103c37', gold, 5)
        # a ribbon through the middle, cut in two
        for side in (-1, 1):
            p = [(W / 2 + side * 1000, 1560), (W / 2 + side * 620, 1510), (W / 2 + side * 330, 1580), (W / 2 + side * 100, 1530)]
            q = [(x, y + 170) for x, y in p]
            a.path(smooth(p) + 'L%.1f %.1f' % (p[-1][0] + side * 60, 1620) + 'L%.1f %.1f' % q[-1] + smooth(q[::-1])[1:].replace(smooth(q[::-1])[1:].split('C')[0], '', 1) + 'Z', coral)
            stroke(a, [(x, y + 24) for x, y in p], '#ff9a80', 7)
            stroke(a, [(x, y + 146) for x, y in p], '#ff9a80', 7)

        def scissors():
            for f in (-1, 1):
                def blade():
                    a.path('M-16 0L-6 -330Q22 -300 26 0Z', '#dfe5ea')
                    a.path('M-22 -10H26L60 170H16Z', gold)
                    disc(a, 74, 240, 78, 'none', gold, 32, ry=94)
                a.group(blade, 'rotate(%d) scale(%d 1)' % (f * 17, f))
            disc(a, 0, 0, 19, '#103c37')
        at(a, W / 2, 1690, scissors, .84)
        confetti(a, (gold, coral, cream, '#6fc3a9'), 60, 120, 300, W - 240, 1650, 32, (210, 420, W - 420, 1000))
    d.art('Ribbon', fans, 0, seed=16)
    d.ink('YOU ARE INVITED TO THE', SANS, 54, gold, W / 2, 430, letters=.3)
    d.ink('Grand', PLAY_IT, 430, cream, W / 2, 550)
    d.ink('OPENING', ROMAN, 260, gold, W / 2, 960, fit=1300)
    d.ink('Cake, bubbles and 20% off everything', PLAY, 74, cream, W / 2, 1240)
    d.ink('SATURDAY 6 MAY · 10:00', SANS, 72, cream, W / 2, 2010, letters=.14)
    d.ink('Your Shop, 12 Main Street', PLAY, 60, gold, W / 2, 2120)
    d.save('poster', 'grand-opening', 150)


@design
def bake_sale():
    d = Board(POSTER, '#ffc4d6')
    red, cream, blue = '#c8243f', '#fff7ea', '#5fa8d8'
    d.art('Stripes', lambda a: stripes(a, -20, -40, W + 40, H + 80, 9, '#ffd6e2'), 0)
    d.frame(scallop(150, 150, W - 300, 1430, 120), cream, 0, 'Label', cream)

    def cakes(a):
        box(a, -40, 2180, W + 80, 340, red)
        for i in range(11):
            disc(a, i * 176, 2180, 88, cream)
        for x, y, s, c, p, h in ((330, 1880, 230, '#ff9fbe', blue, red), (880, 1840, 280, '#fff3dc', red, '#ff9fbe'), (1430, 1880, 230, '#a9dcc9', '#f5b83d', red)):
            cupcake(a, x, y, s, c, p, h)
    d.art('Cupcakes', cakes, 0, seed=6)
    d.ink('Bake', SURF, 420, red, W / 2, 330)
    d.ink('SALE', SOFT, 500, red, W / 2, d.last[3] - 30, letters=.02, fit=1080)
    d.ink('Everything for the new playground', BALOO, 66, '#7a3a48', W / 2, 1180, maxw=1160)
    d.ink('Friday after school', BALOO, 66, blue, W / 2, 1275)
    d.ink('Bring coins. Bring a box. Bring grandma.', BALOO, 74, cream, W / 2, 2340, maxw=1560)
    d.save('poster', 'bake-sale', 150)


@design
def football_cup():
    d = Board(POSTER, '#1f8a4c')
    white, yellow, dark_ = '#ffffff', '#ffe14d', '#0f3d26'

    def pitch(a):
        for i in range(8):
            if i % 2:
                box(a, 0, i * H / 8, W, H / 8, '#24975a')
        w = 14
        box(a, 90, 90, W - 180, H - 180, 'none', 0, white, w, .9)
        a.path('M90 1390H%d' % (W - 90), 'none', white, w, .9)
        disc(a, W / 2, 1390, 330, 'none', white, w, opacity=.9)
        for y, s in ((90, 1), (H - 90, -1)):
            a.path('M%d %dv%dh1000v%d' % (W / 2 - 500, y, s * 250, -s * 250), 'none', white, w, .45)
            a.path('M%d %dv%dh480v%d' % (W / 2 - 240, y, s * 130, -s * 130), 'none', white, w, .9)
        disc(a, W / 2 + 40, 1440, 330, dark_, opacity=.35, ry=320)
        ball(a, W / 2, 1390, 330, turn=12)
    d.art('Pitch', pitch, 0)
    d.ink('STREET', ANTON, 420, white, W / 2, 230, fit=1300)
    d.ink('CUP', ANTON, 420, yellow, W / 2, d.last[3] + 36, tall=310)
    d.rect(180, 1800, W - 360, 150, yellow, 'Label')
    d.ink('SUNDAY 14 JUNE · FIRST WHISTLE AT 9', ANTON, 84, dark_, W / 2, 1876, v='middle', maxw=1300)
    d.ink('5 against 5. Boots, bruises and sausages.', GROT, 66, white, W / 2, 1990)
    d.ink('Teams sign up at yourclub.com', GROT_TEXT, 52, white, W / 2, 2080)
    d.save('poster', 'street-cup', 150)


@design
def comedy_night():
    d = Board(POSTER, '#7a1020')
    cream, yellow = '#fff1d6', '#ffcf3d'

    def stage(a):
        for i in range(13):
            box(a, i * 135, 0, 68, 2050, '#8f1828')
            box(a, i * 135 + 46, 0, 22, 2050, '#5f0b18')
        poly(a, [(W / 2 - 120, -40), (W / 2 + 120, -40), (W / 2 + 640, 2090), (W / 2 - 640, 2090)], '#ffe9a8', opacity=.24)
        box(a, -20, 2050, W + 40, 460, '#3a0a12')
        disc(a, W / 2, 2100, 640, '#ffe9a8', ry=80, opacity=.75)
        # a stool and a glass of water
        for p in ([(1240, 1660), (1190, 2110)], [(1390, 1660), (1440, 2110)], [(1215, 1900), (1415, 1900)]):
            stroke(a, p, '#c98a4a', 20)
        box(a, 1190, 1630, 250, 40, '#e0a45c', 18)
        poly(a, [(1280, 1500), (1350, 1500), (1340, 1630), (1290, 1630)], '#dff1f7', opacity=.85)
        stroke(a, [(W / 2, 1130), (W / 2, 2090)], '#22161a', 26)
        disc(a, W / 2, 2100, 150, '#22161a', ry=34)
        microphone(a, W / 2, 1200, 330, '#d6dbe2', '#e8433f', '#22161a')
    d.art('Stage', stage, 0)
    d.ink('Stand', GROOVY, 390, yellow, W / 2 - 150, 120)
    d.ink('up!', GROOVY, 390, cream, W / 2 + 300, 430)
    d.ink('Three people, one microphone, no mercy', GROT, 64, cream, W / 2, 2205, maxw=1560)
    d.ink('Every first Friday, 8 pm · The Corner Bar · 8 €', GROT_TEXT, 52, yellow, W / 2, 2320, maxw=1560)
    d.save('poster', 'stand-up', 150)


@design
def book_club():
    d = Board(POSTER, '#f4ddb4')
    navy, red, teal = '#1e2a4a', '#d5482f', '#2f8276'

    def books(a):
        disc(a, W / 2, 1420, 640, '#f0c889')
        y = 2110
        for w, h, x, c, band in ((1050, 170, 0, navy, '#f0c23f'), (920, 130, 40, red, '#fff3da'), (980, 190, -30, teal, '#f4ddb4'), (780, 120, 30, '#f0a23a', navy), (860, 160, -20, '#7a4a8a', '#f7c9c0')):
            x0 = W / 2 - w / 2 + x
            box(a, x0, y - h, w, h, c, 22)
            box(a, x0 + w - 40, y - h + 14, 34, h - 28, '#fff8e8', 6)
            box(a, x0 + 70, y - h, 26, h, band)
            box(a, x0 + 120, y - h, 12, h, band)
            box(a, x0 + 220, y - h / 2 - 9, w * .45, 18, band, 9)
            y -= h
        # a cat asleep on top
        c = '#2a2430'
        a.shape([(560, y), (590, y - 190), (800, y - 290), (1060, y - 240), (1170, y - 60), (1150, y)], c)
        disc(a, 700, y - 120, 128, c, ry=108)
        for q in (-1, 1):
            poly(a, [(700 + q * 112, y - 160), (700 + q * 96, y - 262), (700 + q * 26, y - 218)], c)
            a.path('M%.1f %.1fq24 22 48 0' % (700 + q * 52 - 24, y - 124), 'none', '#f4ddb4', 8)
        poly(a, [(690, y - 92), (710, y - 92), (700, y - 78)], '#f29b8a')
        stroke(a, [(1140, y - 50), (1290, y - 20), (1330, y + 110), (1270, y + 180)], c, 44)
        for q, r, s in ((900, y - 370, 90), (1010, y - 480, 120), (1140, y - 610, 150)):
            d_ = 'M%.1f %.1fh%.1fL%.1f %.1fh%.1f' % (q, r - s / 2, s * .8, q, r + s / 2, s * .8)
            a.path(d_, 'none', navy, s * .16)
        box(a, -20, 2110, W + 40, 420, navy)
    d.art('Books', books, 0)
    d.ink('Book club', SOFT, 300, navy, W / 2, 130, fit=1480, letters=-.03)
    d.ink('for people who did not finish the book', SOFT_IT, 86, red, W / 2, 480)
    d.ink('Every second Tuesday at six, in the library', GROT, 66, '#f4ddb4', W / 2, 2210)
    d.ink('Tea is free. Opinions too.', GROT_TEXT, 54, '#f0c23f', W / 2, 2320)
    d.save('poster', 'book-club', 150)


@design
def lost_cat():
    d = Board(POSTER, '#ffe14d')
    ink = '#1a1a1a'
    d.ink('LOST', ANTON, 560, ink, W / 2, 100, fit=1534)

    d.picture('card-kitten-05', 110, 900, 860, 960, focus=(.4, .2))
    y = d.lines(1040, 910, (('Biscuit', GROT, 150, ink, -.03, 50), ('Gray and white, 4 years,', GROT_TEXT, 58, ink, 0, 26), ('a white nose and', GROT_TEXT, 58, ink, 0, 26), ('one torn ear.', GROT_TEXT, 58, ink, 0, 60),
                            ('Last seen on Sunday', GROT_TEXT, 58, ink, 0, 26), ('near the old bridge.', GROT_TEXT, 58, ink, 0, 60), ('Shy, but comes', GROT, 58, ink, 0, 26), ('for tuna.', GROT, 58, ink, 0, 0)), 'left', maxw=620)
    d.rect(110, 1950, W - 220, 260, ink, 'Bar')
    d.ink('0700 000 000', ANTON, 200, '#ffe14d', W / 2, 2080, v='middle')
    d.ink('Any time, also at night. Thank you!', GROT, 72, ink, W / 2, 2280)
    d.save('poster', 'lost-cat', 150)


@design
def carol_concert():
    d = Board(POSTER, '#1d2b52')
    gold, cream = '#e8c06a', '#fdf4e1'

    def town(a):
        glow(a, W / 2, 1050, 1000, '#4a5fa0', .9)
        x, y = W / 2, 820
        for i in range(8):
            t = i * 45
            k, r = (225, 26) if i % 2 == 0 else (120, 18)
            for side, tone in ((-1, gold), (1, light(gold, .4))):
                poly(a, [(x, y), polar(x, y, t + side * 22, r * 1.8), polar(x, y, t, k)], tone)
        for i in range(70):
            disc(a, a.r.uniform(0, W), a.r.uniform(40, 1900), a.r.uniform(3, 9), '#ffffff', opacity=a.r.uniform(.4, .95))
        hills(a, 1880, 60, '#31457a', 3)
        for q, w, h, c, r in ((180, 210, 170, '#c9674e', '#5f2f3a'), (420, 180, 230, '#e0a45c', '#7a3a36'), (1340, 200, 190, '#d98a6a', '#5f2f3a'), (1580, 220, 240, '#c98f4e', '#7a3a36')):
            house(a, q, 2040, w, h, c, r, '#ffd98a', '#ffffff')
        # a village church
        box(a, x - 230, 1760, 460, 290, '#f4e6cf')
        poly(a, [(x - 270, 1770), (x, 1580), (x + 270, 1770)], '#5f2f3a')
        poly(a, [(x - 270, 1770), (x, 1580), (x + 270, 1770), (x + 230, 1764), (x, 1604), (x - 230, 1764)], '#ffffff')
        box(a, x - 75, 1430, 150, 260, '#f4e6cf')
        poly(a, [(x - 100, 1436), (x, 1170), (x + 100, 1436)], '#5f2f3a')
        poly(a, [(x - 34, 1262), (x, 1170), (x + 34, 1262), (x, 1236)], '#ffffff')
        box(a, x - 5, 1090, 10, 90, gold)
        box(a, x - 26, 1114, 52, 10, gold)
        for q, w, h, y0 in ((0, 60, 90, 1590), (-150, 64, 130, 1960), (150, 64, 130, 1960)):
            a.path('M%.1f %.1fv-%.1fa%.1f %.1f 0 0 1 %.1f 0v%.1fZ' % (x + q - w / 2, y0, h - w / 2, w / 2, w / 2, w, h - w / 2), '#ffd98a')
        a.path('M%.1f 2050v-120a55 55 0 0 1 110 0v120Z' % (x - 55), '#7a3a36')
        hills(a, 2030, 34, '#ffffff', 3, phase=1)
        for q, s in ((60, 330), (300, 260), (590, 200), (1180, 210), (1460, 270), (1700, 340)):
            fir(a, q, 2140, s, '#24565a', '#ffffff')
        hills(a, 2130, 30, '#eaf1fa', 4, phase=3)
    d.art('Winter village', town, 0, seed=4)
    d.ink('Carols', VIBES, 420, cream, W / 2, 90)
    d.ink('BY CANDLELIGHT', ROMAN, 110, gold, W / 2, 470, letters=.12, fit=1240)
    d.ink('SUNDAY 20 DECEMBER, 6 PM', ROMAN, 82, '#1d2b52', W / 2, 2230, letters=.06)
    d.ink('The church on the hill. Everybody sings, also those who cannot.', GARAMOND_IT, 68, '#1d2b52', W / 2, 2350, maxw=1560)
    d.save('poster', 'carols', 150)


# ---- cards, 5 x 7 inches ----

CW, CH = CARD


@design
def striped_birthday():
    d = Board(CARD, '#fffdf6')
    blue = '#3f6aa8'
    d.art('Stripes', lambda a: stripes(a, -20, -30, CW + 40, CH + 60, 17, '#bcd2ec'), 0)
    d.frame(scallop(170, 190, CW - 340, CH - 380, 104), '#fffdf6', 0, 'Label', '#fffdf6')
    d.frame(scallop(206, 226, CW - 412, CH - 452, 100), blue, 5, 'Line')

    def cake_(a):
        w = 9
        x, y = CW / 2, 640
        for half, top, high in ((150, 0, 86), (106, -86, 76)):
            a.line([(x - half, y + top - high), (x - half, y + top)], w, w, blue)
            a.line([(x + half, y + top - high), (x + half, y + top)], w, w, blue)
            a.line([(x - half, y + top - high), (x, y + top - high + 6), (x + half, y + top - high)], w, w, blue)
            n = 5 if half > 120 else 4
            for i in range(n):
                u = 2 * half / n
                a.line([(x - half + i * u, y + top - high + 8), (x - half + (i + .5) * u, y + top - high + 38), (x - half + (i + 1) * u, y + top - high + 8)], w * .7, w * .7, blue)
        a.line([(x - 220, y), (x, y + 12), (x + 220, y)], w, w, blue)
        a.line([(x - 60, y + 14), (x - 80, y + 56), (x + 80, y + 56), (x + 60, y + 14)], w * .8, w * .8, blue)
        for q in (-50, 0, 50):
            a.line([(x + q, y - 164), (x + q, y - 218)], w, w, blue)
            a.shape([(x + q, y - 264), (x + q + 13, y - 238), (x + q, y - 224), (x + q - 13, y - 238)], '#f2b34a')
    d.art('Cake', cake_, 1.6, seed=3)
    d.art('Sparkles', lambda a: [twinkle(a, x, y, r, blue) for x, y, r in ((480, 500, 36), (1030, 470, 44), (430, 600, 20), (1080, 580, 22))], 0)
    y = d.lines(CW / 2, 770, (('COME AND CELEBRATE', SANS, 42, blue, .24, 60), ('Rose', VIBES, 330, blue, 0, 60), ('turns ten', PLAY_IT, 110, blue, 0, 90), ('SATURDAY 3 MAY · FROM 3 TO 6', SANS, 44, blue, .14, 34),
                              ('12 Garden Street, behind the blue gate', GARAMOND, 58, blue, 0, 70), ('Tell her mum: 0700 000 000', GARAMOND_IT, 56, blue, 0, 0)), maxw=980)
    d.save('card', 'striped-birthday', 300)


@design
def comic_birthday():
    d = Board(CARD, '#ffd400')
    red, blue, ink = '#f0342c', '#1f5fe0', '#14141c'

    def panels(a):
        halftone(a, 0, 0, CW, 900, 36, '#ffb000', 90)
        poly(a, [(-40, 1180), (CW + 40, 1010), (CW + 40, CH + 40), (-40, CH + 40)], blue)
        clipped(a, 'M-40 1180L%d 1010V%dH-40Z' % (CW + 40, CH + 40), lambda: (sunrays(a, 420, 1700, 18, 0, 1700, '#3b7bf5'), None))
        poly(a, [(930, 1080), (CW + 40, 1010), (CW + 40, CH + 40), (800, CH + 40)], red)
        clipped(a, 'M930 1080L%d 1010V%dH800Z' % (CW + 40, CH + 40), lambda: halftone(a, 800, 1000, 760, 1140, 36, '#ff6a4a', -90))
        stroke(a, [(-40, 1180), (CW + 40, 1010)], '#ffffff', 34, soft=False)
        stroke(a, [(930, 1080), (800, CH + 40)], '#ffffff', 34, soft=False)
        for off, c in ((26, ink), (0, '#ffffff')):
            a.path('M' + 'L'.join('%.1f %.1f' % polar(CW / 2 + off, 790 + off, i * 15, (600 if i % 4 else 540) if i % 2 else 440) for i in range(24)) + 'Z', c, ink, 14)

        def cloud_(x, y, s):
            for c, w in ((ink, 26), ('#ffffff', 0)):
                for q, r, k in ((-.9, .1, .42), (-.45, -.3, .5), (.15, -.38, .55), (.7, -.12, .48), (.4, .3, .5), (-.35, .32, .52), (.95, .22, .34)):
                    disc(a, x + q * s, y + r * s, k * s, c, c, w)
        cloud_(1160, 1620, 230)
        for x, y, r in ((170, 250, 90), (1340, 220, 70), (1230, 120, 40), (120, 1050, 46)):
            twinkle(a, x + 8, y + 8, r, ink, .2)
            twinkle(a, x, y, r, '#ffffff', .2)
        bolt(a, 300, 1880, 190, '#ffd400', ink, 14)
    d.art('Comic', panels, 0)
    d.ink('Join us to celebrate', 'Bangers Regular', 110, ink, CW / 2, 74, maxw=1000, letters=.03)
    d.ink('SAMUEL', 'Bangers Regular', 380, red, CW / 2, 560, fit=860, shadow=(12, 12, ink))
    d.ink('IS SIX!', 'Bangers Regular', 220, blue, CW / 2, 860, maxw=640, shadow=(9, 9, ink))
    d.ink('June 21\nat 4 pm', 'Bangers Regular', 120, ink, 1165, 1622, v='middle', spacing=-.1)
    d.ink('The Climbing Hall', 'Bangers Regular', 120, '#ffffff', 90, 1440, 'left', maxw=690, letters=.03)
    d.ink('12 Main Street', 'Bangers Regular', 90, '#ffd400', 90, 1570, 'left', letters=.03)
    d.ink('Capes welcome', 'Bangers Regular', 84, '#ffffff', 440, 1840, 'left', letters=.03, maxw=350)
    d.save('card', 'comic-birthday', 300)


@design
def animal_party():
    d = Board(CARD, '#fff3dc')
    green, brown, orange = '#4d8a57', '#5a3a26', '#ee7a35'

    def animals(a):
        bunting(a, -20, 60, CW / 2, 40, 120, 6, (orange, green, '#f5c451', '#7cc6e8'), brown, 110, 7)
        bunting(a, CW / 2, 40, CW + 20, 60, 120, 6, ('#7cc6e8', orange, green, '#f5c451'), brown, 110, 7)
        for x, y, t, s in ((-20, 1750, -40, 520), (40, 2000, -70, 560), (CW + 20, 1750, 220, 520), (CW - 40, 2000, 250, 560), (-20, 1500, -10, 340), (CW + 20, 1500, 190, 340)):
            n = 7
            p = [polar(x, y, t, s * i / 5) for i in range(6)]
            a.sprig(p, green if t % 20 else '#6fa873', 170, n, .34, 52, thick=12, pairs=True)
        box(a, -20, 1990, CW + 40, 160, '#8fc08a')
        giraffe(a, 1130, 1330, 150, 720)
        elephant(a, 400, 1610, 170)
        a.shape([(210, 2060), (200, 1860), (300, 1740), (500, 1740), (600, 1860), (590, 2060)], '#9fb1c4')
        elephant(a, 400, 1610, 170)
        a.shape([(590, 2060), (590, 1900), (680, 1820), (840, 1820), (930, 1900), (930, 2060)], '#f6c26a')
        disc(a, 760, 2000, 90, '#fff1d4', ry=110)
        lion(a, 760, 1680, 150)
        party_hat(a, 760, 1555, 170, '#7cc6e8', '#ffffff', orange, -6)
        party_hat(a, 392, 1478, 160, orange, '#fff3dc', '#f5c451', 5)
        party_hat(a, 1130, 1212, 120, '#e8506a', '#ffffff', '#f5c451', 0)
        box(a, -20, 2040, CW + 40, 120, '#8fc08a')
        confetti(a, (orange, '#7cc6e8', '#f5c451', '#e8506a'), 26, 120, 260, CW - 240, 940, 26, (240, 300, CW - 480, 900))
    d.art('Animals', animals, 0, seed=12)
    d.lines(CW / 2, 330, (('It’s going to be', BALOO, 84, brown, 0, 30), ('WILD', PUFF, 330, orange, .02, 50), ('Ava is turning three', BALOO, 104, green, 0, 50), ('Sunday 8 September, 11 am', BALOO, 66, brown, 0, 26),
                          ('12 Garden Street', BALOO, 66, brown, 0, 0)), maxw=1040)
    d.save('card', 'animal-party', 300)


@design
def disco_thirty():
    d = Board(CARD, '#5b1d8a')
    pink, orange, yellow, cream = '#ff5fa8', '#ff8a3c', '#ffd23f', '#fff1dc'

    def disco(a):
        for i, c in enumerate((pink, orange, yellow, '#5b1d8a')):
            r = 910 - i * 90
            a.path('M%.1f %.1fV%.1fA%.1f %.1f 0 0 1 %.1f %.1fV%.1fZ' % (CW / 2 - r, CH + 40, 1500, r, r, CW / 2 + r, 1500, CH + 40), c)
        for i in range(16):
            t = i * 22.5
            twinkle(a, *polar(CW / 2, 480, t, 470 + 60 * (i % 2)), 26 + 22 * (i % 3), cream)
        stroke(a, [(CW / 2, -40), (CW / 2, 180)], cream, 8)
        mirror_ball(a, CW / 2, 480, 310, '#7a3aa8', ('#ffffff', '#ffb8dc', '#ffd98a', '#c9a0f0', '#ff8ac2'), 13)
    d.art('Disco', disco, 0, seed=5)
    d.ink('Mia is', GROOVY, 170, cream, CW / 2, 930)
    d.ink('thirty', GROOVY, 420, yellow, CW / 2, 1090, fit=1080, shadow=(12, 14, '#e0307f'))
    d.ink('AND STILL DANCING', GROT, 66, cream, CW / 2, 1500, letters=.08)
    d.lines(CW / 2, 1640, (('Friday 9 May, 8 pm', GROT, 84, cream, 0, 34), ('Club Fever, 12 Main Street', GROT_TEXT, 58, cream, 0, 60), ('Wear something that shines', GROOVY, 84, yellow, 0, 0)), maxw=900)
    d.save('card', 'disco-thirty', 300)


@design
def football_birthday():
    d = Board(CARD, '#eef0e4')
    ink, green = '#17171c', '#2f9a57'

    def pitch(a):
        a.path('M-20 1330H%dV%dH-20Z' % (CW + 40, CH + 40), green)
        for i in range(4):
            box(a, i * 430 - 60, 1330, 215, CH, '#37a862')
        stroke(a, [(-20, 1330), (CW + 20, 1330)], '#ffffff', 16)
        ball(a, CW / 2, 800, 480, turn=0)
        for p in ([(130, 430), (250, 520)], [(80, 640), (230, 680)], [(CW - 130, 430), (CW - 250, 520)], [(CW - 80, 640), (CW - 230, 680)]):
            stroke(a, p, ink, 16)
    d.art('Ball', pitch, 0)
    d.ink('10', PUFF, 230, '#ffe14d', CW / 2, 800, v='middle')
    d.ink('KICK-OFF: SATURDAY, 2 PM', ANTON, 84, ink, CW / 2, 120, letters=.04)
    d.lines(CW / 2, 1420, (('Noah’s 10th', PUFF, 180, '#ffffff', 0, 36), ('birthday', PUFF, 180, '#ffe14d', 0, 70), ('Two teams, one cake, extra time for pizza', GROT, 58, '#ffffff', 0, 34), ('The green pitch, 12 Main Street', GROT_TEXT, 54, '#ffffff', 0, 0)), maxw=1300)
    d.save('card', 'football-birthday', 300)


@design
def pink_bows():
    d = Board(CARD, '#fff8f4')
    pink, wine = '#ee8fb0', '#8f2a4a'

    def bows(a):
        for x, y, s, t in ((CW / 2, 210, 190, 0), (210, 420, 150, -28), (CW - 210, 420, 150, 28), (150, 1050, 130, -8), (CW - 150, 1050, 130, 8), (210, 1660, 150, 24), (CW - 210, 1660, 150, -24), (CW / 2, 1830, 180, 0)):
            a.group(lambda x=x, y=y, s=s: a.bow(x, y, s, pink, .8), 'rotate(%d %d %d)' % (t, x, y))
        for x, y, r in ((470, 420, 40), (1070, 420, 30), (300, 790, 34), (1200, 780, 40), (410, 1470, 30), (1090, 1500, 36)):
            a.path(heart_path(x, y, r, a.r.uniform(-18, 18)), '#f7b9cd')
    d.art('Bows', bows, 0, seed=8)
    d.lines(CW / 2, 560, (('PLEASE COME TO', SANS, 44, wine, .26, 60), ('Olivia’s', VIBES, 300, wine, 0, 20), ('BIRTHDAY', ROMAN, 130, wine, .08, 80), ('Saturday 20 January, 2 pm', PLAY, 64, wine, 0, 30),
                          ('12 Garden Street', PLAY, 64, wine, 0, 70), ('Tea, sandwiches and one very tall cake', GARAMOND_IT, 60, wine, 0, 0)), maxw=880)
    d.save('card', 'pink-bows', 300)


@design
def cocktail_evening():
    d = Board(CARD, '#0f2f2c')
    gold, cream = '#d9b36a', '#f7ecd4'

    def deco(a):
        for k in (70, 92):
            box(a, k, k, CW - 2 * k, CH - 2 * k, 'none', 0, gold, 4)
        for fx, fy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
            x, y = (92 if fx > 0 else CW - 92), (92 if fy > 0 else CH - 92)
            for i in range(6):
                r = 60 + i * 46
                a.path('M%.1f %.1fA%.1f %.1f 0 0 %d %.1f %.1f' % (x + fx * r, y, r, r, fx * fy > 0, x, y + fy * r), 'none', gold, 5)
            for i in range(1, 6):
                stroke(a, [(x, y), polar(x, y, {(1, 1): 0, (-1, 1): 90, (-1, -1): 180, (1, -1): 270}[(fx, fy)] + i * 15, 290)], gold, 3)
        x = CW / 2
        for i in range(25):
            t = -90 + (i - 12) * 7.2
            stroke(a, [polar(x, 960, t, 330), polar(x, 960, t, 520 if i % 2 else 470)], gold, 5)
        drink(a, x, 1010, 640, 'coupe', '#e8794a', ink=cream, w=11)
        disc(a, x + 188, 370, 62, '#f5c451', gold, 5)
        disc(a, x + 188, 370, 46, '#fbe3a0')
        for i in range(6):
            stroke(a, [(x + 188, 370), polar(x + 188, 370, i * 60, 44)], '#f5c451', 6)
        for q, r, s in ((-60, 560, 13), (30, 600, 10), (-10, 520, 8), (80, 540, 9)):
            disc(a, x + q, r, s, cream, opacity=.8)
    d.art('Glass and frame', deco, 0)
    d.lines(CW / 2, 1130, (('The', GARAMOND_IT, 90, gold, 0, 10), ('COCKTAIL', DECO, 200, cream, .06, 40), ('EVENING', DECO, 130, cream, .22, 90), ('Thursday 5 June, from eight', GARAMOND, 74, cream, 0, 30), ('The bar behind the bookshelf', GARAMOND_IT, 70, gold, 0, 80),
                           ('DRESS LIKE IT IS 1925', SANS, 40, cream, .3, 0)), maxw=1120)
    d.save('card', 'cocktail-evening', 300)


@design
def valentine_flowers():
    d = Board(CARD, '#f9dcd6')
    red = '#b81d34'

    def heart(a):
        spots = []
        for i in range(34):
            t = i / 34 * 2 * math.pi
            x = 16 * math.sin(t) ** 3
            y = -(13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))
            spots.append((CW / 2 + x * 33, 900 + y * 35, t))
        for x, y, t in spots:
            out = math.degrees(math.atan2(y - 860, x - CW / 2))
            for k in (-40, 25):
                a.leaf(x, y, out + k + a.r.uniform(-15, 15), a.r.uniform(110, 160), a.r.choice(('#6f8560', '#8fa07a', '#5a7350')), .4)
            for k in (170, 215):
                a.leaf(x, y, out + k, a.r.uniform(80, 110), '#8fa07a', .38)
        for i, (x, y, t) in enumerate(spots):
            s = a.r.uniform(.88, 1.1)
            kind = i % 4
            if kind == 0:
                a.rose(x, y, 104 * s, '#d8394f')
            elif kind == 1:
                a.ranunculus(x, y, 80 * s, '#f2a0a8')
            elif kind == 2:
                a.anemone(x, y, 84 * s, '#fff6f2', '#4a1c2c')
            else:
                a.rose(x, y, 84 * s, '#f0c0b0')
    d.art('Heart of flowers', heart, 0, seed=6)
    d.ink('Still', EDIT_IT, 190, red, CW / 2, 790)
    d.ink('you.', EDIT_IT, 280, red, CW / 2, 950)
    d.ink('Always you.', EDIT, 130, red, CW / 2, 1700)
    d.ink('14 FEBRUARY, AND ALL THE OTHER DAYS', SANS, 38, red, CW / 2, 1900, letters=.2, maxw=1200)
    d.save('card', 'still-you', 300)


@design
def martisor():
    d = Board(CARD, '#f7f3ec')
    red, green = '#cf2436', '#5f8a5a'

    def string(a):
        # two threads around each other, a bow and two tassels
        def twist(p, n=60, r=15):
            q = along_(p, n)
            for i, (x, y, t) in enumerate(q[:-1]):
                x2, y2, _ = q[i + 1]
                c = red if i % 2 else '#ffffff'
                stroke(a, [polar(x, y, t + 90, -r * .5), ((x + x2) / 2, (y + y2) / 2), polar(x2, y2, t + 90, r * .5)], '#b9b2a6', r * 1.55)
                stroke(a, [polar(x, y, t + 90, -r * .5), ((x + x2) / 2, (y + y2) / 2), polar(x2, y2, t + 90, r * .5)], c, r * 1.25)
        x, y = CW / 2, 440
        twist([(x, y), (x - 170, y - 190), (x - 390, y - 130), (x - 330, y + 40), (x, y)])
        twist([(x, y), (x + 170, y - 190), (x + 390, y - 130), (x + 330, y + 40), (x, y)])
        twist([(x, y), (x - 70, y + 140), (x - 200, y + 260)], 26)
        twist([(x, y), (x + 90, y + 170), (x + 180, y + 330)], 30)
        disc(a, x, y, 34, red)
        disc(a, x - 9, y - 10, 10, '#f08a92')
        for px, py, c, t in ((x - 205, y + 266, red, 18), (x + 184, y + 340, '#ffffff', -10)):
            def tassel():
                disc(a, 0, 0, 34, c, '#b9b2a6' if c != red else None, 3)
                for i in range(9):
                    stroke(a, [((i - 4) * 5, 24), ((i - 4) * 10, 100), ((i - 4) * 13, 170 + (i % 2) * 8)], c if i % 2 else (dark(c, .12)), 11)
                box(a, -26, 28, 52, 16, red if c != red else '#ffffff', 6)
            at(a, px, py, tassel, 1, t)

        def snowdrop(px, py, s, t):
            a.stem(px, py, *polar(px, py, t, s * 2.25), .12, green, 13, 9)
            qx, qy = polar(px, py, t, s * 2.25)
            side = 1 if t > -90 else -1
            stroke(a, [(qx, qy), (qx + side * s * .4, qy - s * .1), (qx + side * s * .62, qy + s * .26)], green, 8)
            hx, hy = qx + side * s * .62, qy + s * .3
            for k in (128, 52, 90):
                a.leaf(hx, hy, k, s * (.9 if k != 90 else .95), '#ffffff', .5, .03, half=False, vein='#e3ebe0')
                a.leaf(hx, hy, k, s * .9, None, .5, .0, ink=('#c9d2c4', 3)) if k == 90 else None
            disc(a, hx, hy, s * .17, green, ry=s * .22)
        for px, s, t in ((330, 230, -100), (500, 280, -84), (700, 200, -98), (880, 290, -80), (1060, 240, -96), (1200, 200, -78)):
            for k in (-22, 18):
                a.leaf(px, 2140, t + k, s * 2.1, a.r.choice((green, '#7aa573')), .13, .1, half=False)
            snowdrop(px, 2140, s, t)
    from botanica import along as along_
    d.art('Mărțișor', string, 0, seed=5)
    d.ink('Mărțișor', VIBES, 280, red, CW / 2, 1000)
    d.ink('for you, for luck and for spring', GARAMOND_IT, 76, green, CW / 2, 1300)
    d.save('card', 'martisor', 300)


@design
def easter_wreath():
    d = Board(CARD, '#fdf7e8')
    green, plum = '#6f8f5a', '#6a3d5f'

    def wreath(a):
        x, y, r = CW / 2, 900, 500
        for i in range(40):
            t = i * 9
            p = polar(x, y, t, r)
            a.sprig([p, polar(*p, t + 68, 90), polar(*p, t + 58, 180)], a.r.choice((green, '#8fa873', '#a9bd8c')), 88, 7, .34, 46, thick=6)
        for i, (t, s) in enumerate(((14, 100), (58, 112), (100, 98), (142, 110), (188, 102), (232, 112), (308, 110), (348, 96))):
            p = polar(x, y, t, r + 6)
            egg(a, *p, s, ('#9fd0e6', '#f7c6d0', '#ffe08a', '#c9b8ec')[i % 4], (('#ffffff', '#f58a7a', '#ffd23f'), ('#ffffff', '#6a9fd8', '#ffffff'), ('#ffffff', '#f58a7a', '#8fc7a0'), ('#ffffff', '#ffd23f', '#f7c6d0'))[i % 4], t + 90 + a.r.uniform(-14, 14))
        for t in (36, 80, 121, 165, 210, 330):
            p = polar(x, y, t, r + a.r.uniform(-20, 30))
            (a.daisy if t % 2 else a.cosmos)(*p, 62 if t % 2 else 66, *(() if t % 2 else ('#f2b8c9',)))
        rabbit(a, x, y - 455, 170)
        a.bow(x, y - 285, 120, '#9fd0e6', .5)
    d.art('Wreath', wreath, 0, seed=9)
    d.lines(CW / 2, 760, (('Happy', PLAY_IT, 150, plum, 0, 34), ('Easter', SURF, 230, plum, 0, 0)), maxw=720)
    d.ink('May your nest be full and your chocolate well hidden', GARAMOND_IT, 72, plum, CW / 2, 1660, maxw=1240)
    d.ink('WITH LOVE, THE POP FAMILY', SANS, 42, plum, CW / 2, 1800, letters=.22)
    d.save('card', 'easter-wreath', 300)


@design
def winter_wreath():
    d = Board(CARD, '#f7f2e8')
    green, red, gold = '#33604f', '#b3252f', '#b98a3e'

    def wreath(a):
        x, y, r = CW / 2, 860, 470
        for i in range(52):
            t = i * 360 / 52
            p = polar(x, y, t, r + a.r.uniform(-26, 26))
            k = t + 90 + a.r.uniform(-46, 46)
            if i % 4 == 0:
                a.fern([p, polar(*p, k, 110), polar(*p, k + 8, 220)], '#5f8a72', 54, 15, 5)
            elif i % 4 == 2:
                a.eucalyptus([p, polar(*p, k, 100), polar(*p, k - 10, 200)], '#9ab5a5', 58, 7)
            else:
                a.sprig([p, polar(*p, k, 100), polar(*p, k + 10, 210)], green, 74, 12, .2, 38, thick=6, pairs=True)
        for i in range(9):
            t = i * 40 + 12
            p = polar(x, y, t, r)
            a.berries([p, polar(*p, t + 60, 90), polar(*p, t + 40, 170)], red, '#5a6b4a', 9, 14)
        for t in (68, 112, 90):
            p = polar(x, y, t, r + (20 if t == 90 else 0))
            for k in range(5):
                a.leaf(*p, k * 72 + t, 170 if t == 90 else 130, green, .5, .08)
            for k in range(7):
                disc(a, *polar(*p, k * 60, 30 if k < 6 else 0), 21, red)
        a.bow(x, y + r + 40, 190, red, 1.0)
    d.art('Wreath', wreath, 0, seed=3)
    d.lines(CW / 2, 660, (('warm', GARAMOND_IT, 130, green, 0, 24), ('WISHES', ROMAN, 150, green, .06, 40), ('for a slow winter', GARAMOND_IT, 84, gold, 0, 0)), maxw=640)
    d.ink('Merry Christmas and a gentle new year', GARAMOND, 80, green, CW / 2, 1760, maxw=1240)
    d.ink('THE POP FAMILY', SANS, 42, gold, CW / 2, 1900, letters=.3)
    d.save('card', 'winter-wreath', 300)


@design
def graduation():
    d = Board(CARD, '#152238')
    gold, cream = '#e2b659', '#fbf3e0'

    def cap(a):
        glow(a, CW / 2, 640, 760, '#3b5a8a', .9)
        laurel(a, CW / 2, 590, 430, gold, 11, 95, 232, .3)
        x, y = CW / 2, 500
        a.path('M%.1f %.1fV%.1fQ%.1f %.1f %.1f %.1fV%.1fZ' % (x - 190, y + 20, y + 190, x, y + 290, x + 190, y + 190, y + 20), '#0b1322')
        poly(a, [(x, y - 140), (x + 400, y), (x, y + 140), (x - 400, y)], '#0b1322')
        poly(a, [(x, y - 150), (x + 400, y - 14), (x, y + 122), (x - 400, y - 14)], '#24344f')
        stroke(a, [(x, y - 14), (x + 250, y + 30), (x + 268, y + 190)], gold, 11)
        disc(a, x, y - 14, 18, gold)
        disc(a, x + 268, y + 196, 22, gold)
        for i in range(7):
            stroke(a, [(x + 268 + (i - 3) * 5, y + 206), (x + 268 + (i - 3) * 9, y + 300)], gold if i % 2 else '#b98a35', 9)
        confetti(a, (gold, cream, '#6f92c9'), 46, 60, 60, CW - 120, 1000, 26, (300, 280, 900, 700))
    d.art('Cap', cap, 0, seed=7)
    d.lines(CW / 2, 1140, (('SHE DID IT', SANS, 54, gold, .4, 60), ('Maria Pop', VIBES, 280, cream, 0, 40), ('graduates', PLAY_IT, 130, gold, 0, 80), ('Friday 27 June, 5 pm, the main hall', PLAY, 64, cream, 0, 30), ('and after that, dinner at our place', PLAY, 64, cream, 0, 60),
                           ('CLASS OF 2027', SANS, 44, gold, .34, 0)), maxw=1240)
    d.save('card', 'graduation', 300)


@design
def housewarming():
    d = Board(CARD, '#f2b84b')
    ink, cream, red = '#2c2433', '#fff4dc', '#d9482f'

    def home(a):
        box(a, -20, 1840, CW + 40, 300, '#4d7f63')
        x = CW / 2
        box(a, x - 430, 960, 860, 890, cream)
        poly(a, [(x - 520, 990), (x, 560), (x + 520, 990)], red)
        box(a, x + 240, 600, 110, 250, red)
        for i, (dx, dy, s) in enumerate(((0, 10, 38), (46, -56, 48))):
            disc(a, x + 296 + dx, 550 + dy, s, cream)
        a.path(heart_path(x, 830, 84), cream)
        tones = ('#7cc6e8', '#ffd98a', '#7cc6e8', '#ffd98a')
        for k, (wx, wy) in enumerate(((x - 350, 1090), (x + 110, 1090), (x - 350, 1450), (x + 110, 1450))):
            if k == 3:
                continue
            box(a, wx, wy, 240, 250, tones[k])
            clipped(a, box_path(wx, wy, 240, 250), [lambda: [a.leaf(wx + 120, wy + 200, t, 150, '#4d7f63', .36) for t in (-140, -110, -80, -45)] and poly(a, [(wx + 80, wy + 190), (wx + 160, wy + 190), (wx + 145, wy + 250), (wx + 95, wy + 250)], red),
                                                    lambda: cat(a, wx + 120, wy + 190, 70, '#4a4458'), lambda: (box(a, wx + 40, wy + 60, 70, 90, red), box(a, wx + 130, wy + 100, 60, 60, '#ffd98a'))][k])
            box(a, wx, wy, 240, 250, 'none', 0, ink, 14)
            box(a, wx - 20, wy + 246, 280, 24, ink)
        box(a, x + 110, 1430, 230, 420, '#4d7f63')
        box(a, x + 150, 1480, 150, 150, '#ffd98a')
        disc(a, x + 150, 1680, 13, '#ffd98a')
        for q in (90, 220, 1280, 1420):
            disc(a, q, 1830, 90, '#3f6b53')
        light_chain(a, x - 520, 1000, x + 520, 1000, 60, 11, (red, '#7cc6e8', '#f2b84b'), ink, 24, 6)
    d.art('House', home, 0, seed=2)
    d.ink('We moved!', SOFT, 230, ink, CW / 2, 110, letters=-.03, maxw=1260)
    d.ink('Come and see what we did not unpack', SOFT_IT, 74, ink, CW / 2, 340)
    d.ink('Saturday 4 October, from five', GROT, 66, cream, CW / 2, 1915)
    d.ink('8 Hill Road · Ana and Tom', GROT_TEXT, 54, cream, CW / 2, 2010)
    d.save('card', 'we-moved', 300)


@design
def little_thanks():
    d = Board(CARD, '#f6f1e6')
    ink = '#2c2a2e'

    def ribbon(a):
        a.path(wavy(170, 330, CW - 340, CH - 520, 20, 330), 'none', ink, 12)
        box(a, CW / 2 - 150, 280, 300, 110, '#f6f1e6')
        a.bow(CW / 2, 330, 230, '#d8394f', .9, ink=(ink, 10, '#f0a0ac'))
        for x, y, r in ((390, 1700, 44), (1130, 590, 50), (1195, 500, 26)):
            a.path(heart_path(x, y, r, -12), '#f0a0ac', ink, 7)
    d.art('Ribbon', ribbon, 3.0, seed=6)
    d.ink('A small card\nfor a very\nbig thank\nyou.', HAND, 220, ink, CW / 2, 720, spacing=-.2, maxw=900)
    d.save('card', 'little-thank-you', 300)


@design
def sky_baby():
    d = Board(CARD, '#cfe8f3')
    navy, coral = '#2a4a6b', '#ee8470'

    def sky(a):
        for x, y, s, c in ((260, 330, 230, '#ffffff'), (1290, 520, 210, '#ffffff'), (150, 1180, 170, '#e6f3f8'), (1330, 1330, 190, '#e6f3f8')):
            cloud(a, x, y, s, c)
        air_balloon(a, CW / 2, 640, 330, (coral, '#fff4e0', '#f5c451'))
        air_balloon(a, 230, 700, 90, ('#7fb6cf', '#ffffff'))
        air_balloon(a, 1300, 930, 110, ('#f5c451', '#fff4e0'))
        bear(a, CW / 2, 1090, 62)
        box(a, CW / 2 - 63, 1135, 126, 100, '#b98252', 16)
        box(a, CW / 2 - 73, 1128, 146, 26, '#9a6a40', 10)
        for x, y, s in ((120, 1980, 330), (560, 2060, 360), (1020, 2050, 380), (1420, 1980, 330)):
            cloud(a, x, y, s, '#ffffff')
        box(a, -20, 2040, CW + 40, 120, '#ffffff')
        for x, y, r in ((560, 190, 22), (980, 230, 28), (430, 1000, 24), (1090, 700, 20)):
            a.path(star_path(x, y, r), '#f5c451')
    d.art('Sky', sky, 0, seed=3)
    d.lines(CW / 2, 1300, (('Hello, little', SOFT_IT, 100, navy, 0, 30), ('Luca', SOFT, 290, coral, -.02, 50), ('14 March · 3.4 kg · 51 cm', GROT, 62, navy, 0, 0)), maxw=1200)
    d.ink('Ana and Tom do not sleep, and are very happy', SOFT_IT, 58, navy, CW / 2, 1960, maxw=1240)
    d.save('card', 'hello-little-one', 300)
