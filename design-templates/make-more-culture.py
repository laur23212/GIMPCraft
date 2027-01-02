# More posters for events and for the wall, covers, what a conference needs, and pages for own photos. make-more-templates.py reads
# this file after the older ones, whose helpers it uses.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: make-more-feasts.py has firs() and sparks(), farmyard.py paints the grapes, the wheat and the tree
rules:   the words are Romanian. Events, places, names and streets are invented, also the sky and the map. The cocktails have the usual
         measures, check them before a change. Every photo is a frame, so that a click replaces it
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | templates for every category | created
"""

VW, VH = POSTER
VX = VW / 2


# ---- events ----

@design
def museum_night():
    d = Board(POSTER, '#14163a')
    yellow, cream, violet = '#ffd75e', '#fff4d9', '#5a4ab0'

    def night(a):
        box(a, 0, 0, VW, VH, gradient(a, ('#0e1030', '#2a2468', '#6a4aa0')))
        for _ in range(120):
            disc(a, a.r.uniform(0, VW), a.r.uniform(0, 1500), a.r.uniform(1.5, 5), '#ffffff', opacity=a.r.uniform(.3, .95))
        for x, t in ((250, -24), (620, -8), (1130, 8), (1500, 24)):
            p = [(x - 24, 1830), (x + 24, 1830), polar(x, 1830, -90 + t + 7, 1750), polar(x, 1830, -90 + t - 7, 1750)]
            poly(a, p, '#fff2b8', opacity=.13)
        disc(a, 1380, 330, 150, cream)
        disc(a, 1330, 300, 132, '#1f1d54')
        hills(a, 1840, 40, '#1d1a48', 4, VH)
        box(a, 0, 1900, VW, 600, '#1d1a48')
    d.art('Night', night, 0)
    paint(d, 'old-university', VX, 1900, 1260, 'foot')
    d.art('Lamps', lambda a: [(glow(a, x, 1880, 170, '#ffd98a', .75), box(a, x - 5, 1740, 10, 170, '#0e1030'), disc(a, x, 1735, 24, '#fff0b8')) for x in (130, 1624)] and None, 0)
    d.ink('Noaptea', GLOOCK, 330, cream, 110, 150, 'left', maxw=1180)
    d.ink('muzeelor', GLOOCK, 330, yellow, 110, 480, 'left', maxw=1480)
    d.ink('statuile rămân treze o dată pe an', GARAMOND_IT, 86, cream, 120, 850, 'left')
    for i, (k, v) in enumerate((('15 mai', 'sâmbătă spre duminică'), ('18 – 02', 'intrare liberă'), ('9 muzee', 'un autobuz gratuit'))):
        x = 110 + i * 530
        d.ink(k, GROT, 100, yellow, x, 2020, 'left', maxw=470)
        d.ink(v, GROT_TEXT, 46, cream, x, 2150, 'left', maxw=470)
    d.ink('Primăria orașului  ·  noapteamuzeelor.exemplu.ro', GROT_TEXT, 44, '#b8b0e6', VX, 2350, v='middle', maxw=1500)
    d.save('poster', 'museum-night', 150)


@design
def harvest_day():
    d = Board(POSTER, '#f3d9a4')
    wine, ink, orange, cream = '#6b1f3a', '#3a2318', '#d9642c', '#fff6e2'

    def land(a):
        box(a, 0, 0, VW, VH, gradient(a, ('#f9e6b8', '#f6c98a', '#eaa261')))
        disc(a, VX, 1060, 430, '#fff0c4')
        hills(a, 1420, 110, '#c98a4a', 4, VH)
        hills(a, 1560, 90, '#a8683a', 4, VH, 1.2)
        for r in range(7):
            y = 1640 + r * 70
            stroke(a, [(-40, y + 60), (VX * .7, y), (VW + 40, y + 40)], '#8a5230', 20, .55)
        box(a, 0, 2000, VW, 480, wine)
    d.art('Hills', land, 0)
    paint(d, 'wheat-sheaf', 330, 2040, 620, 'foot')
    paint(d, 'wine-and-glass', VX + 60, 2050, 680, 'foot')
    paint(d, 'grapes', 1440, 2060, 520, 'foot')
    d.ink('Ziua', SURF, 200, orange, VX, 130)
    d.ink('RECOLTEI', SLAB, 400, wine, VX, 380, fit=1520)
    d.ink('must, pastramă și muzică până se termină', GARAMOND_IT, 92, ink, VX, d.last[3] + 50, maxw=1500)
    d.ink('Sâmbătă, 9 octombrie, de la 11', GLOOCK, 110, cream, VX, 2110, maxw=1540)
    d.ink('Piața Veche, Cotnari  ·  intrarea liberă, paharul 10 lei', GROT_TEXT, 54, '#f3cf9a', VX, 2270, maxw=1540)
    d.save('poster', 'harvest-day', 150)


@design
def city_run():
    d = Board(POSTER, '#ff5a36')
    white, ink, lime = '#ffffff', '#17171c', '#d9ff4a'

    def lanes(a):
        for i in range(7):
            a.path('M%d 2600C%d 1700 %d 1300 %d 900S%d 200 %d -100' % (-500 + i * 190, -300 + i * 190, 500 + i * 190, 560 + i * 190, 700 + i * 190, 1200 + i * 190), 'none', '#ffffff', 9, .5)
        box(a, 0, 1960, VW, 600, '#ff5a36')
        at(a, VX, 1390, lambda: (box(a, -560 + 18, -440 + 26, 1120, 880, '#000000', 44, opacity=.18), box(a, -560, -440, 1120, 880, white, 44), box(a, -560, -440, 1120, 190, ink, 44), box(a, -560, -310, 1120, 60, ink), [disc(a, u, v, 24, '#ff5a36') for u in (-500, 500) for v in (-385, 385)]), 1, -6)
    d.art('Track', lanes, 0)
    turn = lambda layer: layer.transform_rotate(math.radians(-6), True, 0, 0)
    d.ink('CROSUL', ANTON, 420, white, 100, 120, 'left', fit=1000)
    d.ink('ORAȘULUI', ANTON, 420, ink, 1654, d.last[3] + 40, 'right', fit=1220)
    turn(d.ink('10 KM', ANTON, 120, lime, VX - 36, 1045, v='middle', tall=116))
    turn(d.ink('0427', ANTON, 560, ink, VX, 1400, v='middle', fit=920))
    turn(d.ink('numele tău aici', GROT, 74, '#ff5a36', VX + 36, 1730, v='middle'))
    d.ink('Duminică, 23 mai, ora 9', GROT, 120, white, VX, 2050, maxw=1540)
    d.ink('3 km pentru familii, 10 km pentru încăpățânați', GROT_TEXT, 66, ink, VX, 2200, maxw=1540)
    d.ink('Start: Parcul Central  ·  înscrieri până pe 15 mai  ·  cros.exemplu.ro', GROT, 48, white, VX, 2320, maxw=1540)
    d.save('poster', 'city-run', 150)


@design
def christmas_market():
    d = Board(POSTER, '#173a4a')
    cream, red, gold = '#fff4de', '#c9363a', '#f3c667'

    def town(a):
        box(a, 0, 0, VW, VH, gradient(a, ('#0f2a3c', '#1f4f5f', '#47808a')))
        for _ in range(170):
            disc(a, a.r.uniform(0, VW), a.r.uniform(0, 2000), a.r.uniform(3, 11), '#ffffff', opacity=a.r.uniform(.4, .95))
        for x, w, hh, c in ((120, 260, 430, '#244a58'), (370, 220, 540, '#1d3f4e'), (1180, 240, 520, '#1d3f4e'), (1420, 230, 410, '#244a58'), (1640, 260, 560, '#1d3f4e')):
            house(a, x, 1850, w, hh, c, '#12303e', '#ffd98a', '#ffffff', None, 3)
        for x, c in ((270, red), (1484, '#3f7a58')):
            box(a, x - 230, 1560, 460, 340, '#8a5a38')
            box(a, x - 210, 1690, 420, 24, '#b98250')
            box(a, x - 200, 1590, 400, 100, '#ffdf9c')
            glow(a, x, 1640, 260, '#ffd98a', .5)
            for i in range(6):
                a.path('M%.1f 1440h84l8 120a46 46 0 0 1 -92 0Z' % (x - 252 + i * 84), c if i % 2 == 0 else cream)
            for i in range(5):
                bauble(a, x - 150 + i * 75, 1660, 20, (red, gold, cream)[i % 3])
        hills(a, 1880, 40, '#eef4f6', 5, VH)
        box(a, 0, 1930, VW, 560, '#eef4f6')
    d.art('Town', town, 0)
    d.art('Lights', lambda a: (light_chain(a, -20, 60, 900, 90, 120, 11, (gold, '#ff8f7a', cream), '#0f2a3c', 20, 5), light_chain(a, 860, 90, 1780, 50, 130, 11, (gold, '#ff8f7a', cream), '#0f2a3c', 20, 5)), 0)
    paint(d, 'christmas-tree', VX, 2010, 760, 'foot')
    d.ink('Târgul', SURF, 210, gold, VX, 250)
    d.ink('de Crăciun', SURF, 300, cream, VX, 500, maxw=1480)
    d.ink('1 – 26 decembrie  ·  Piața Mare', GROT, 110, red, VX, 2080, maxw=1540)
    d.ink('vin fiert, kürtős, colinde în fiecare seară la 19', GROT_TEXT, 60, '#1f4f5f', VX, 2220, maxw=1540)
    d.ink('Luni închidem. Și spiridușii dorm.', HAND, 76, '#1f4f5f', VX, 2320)
    d.save('poster', 'christmas-market', 150)


@design
def forest_cleanup():
    d = Board(POSTER, '#dcebd3')
    green, ink, yellow, cream = '#2f6b4a', '#17352a', '#f7c94a', '#fbfaf0'

    def forest(a):
        box(a, 0, 0, VW, VH, gradient(a, ('#dcebd3', '#e9f2df')))
        disc(a, 1330, 520, 230, '#fdf3c4')
        firs(a, VW, 1560, 560, '#bcd8b4', 9)
        firs(a, VW, 1660, 640, '#6fa57c', 9)
        firs(a, VW, 1850, 560, green, 8)
        box(a, 0, 1840, VW, 660, ink)
        hills(a, 1850, 40, ink, 5, VH)
    d.art('Forest', forest, 0)
    paint(d, 'cleaning-bucket', 1340, 1960, 560, 'foot')
    paint(d, 'autumn-hedgehog', 400, 1960, 430, 'foot')
    d.ink('Facem', GROT, 210, ink, 110, 130, 'left')
    d.ink('curat\nîn pădure', GROT, 330, green, 104, 350, 'left', spacing=-.1, maxw=1540)
    d.ink('Ea a stat curată 300 de ani. Apoi am venit noi la grătar.', GLOOCK, 64, ink, 112, d.last[3] + 44, 'left', maxw=1540)
    d.ink('Duminică, 11 aprilie, ora 10', GROT, 104, yellow, VX, 2040, maxw=1540)
    d.ink('Plecăm din parcarea de la Cabana Verde. Mănușile și sacii sunt la noi.', GROT_TEXT, 50, cream, VX, 2180, maxw=1540)
    d.ink('Înscriere: 0700 000 411  ·  la final, ceai și plăcintă', GROT, 50, cream, VX, 2290, maxw=1540)
    d.save('poster', 'forest-cleanup', 150)


# ---- for the wall ----

@design
def star_map():
    d = Board(POSTER, '#101a33')
    cream, gold = '#f6efdc', '#d9b877'

    def sky(a):
        cx, cy, r = VX, 980, 720
        disc(a, cx, cy, r + 34, 'none', gold, 3)
        disc(a, cx, cy, r, '#182647', gold, 6)
        for k in (.33, .66):
            disc(a, cx, cy, r * k, 'none', '#3c5080', 2)
        for i in range(12):
            a.path('M%.1f %.1fL%.1f %.1f' % (cx, cy, *polar(cx, cy, i * 30, r)), 'none', '#2c3d68', 2)
        for i in range(72):
            a.path('M%.1f %.1fL%.1f %.1f' % (*polar(cx, cy, i * 5, r + 8), *polar(cx, cy, i * 5, r + (28 if i % 6 == 0 else 18))), 'none', gold, 3)

        def stars():
            for i in range(26):
                t = i / 25
                glow(a, cx - 620 + 1240 * t, cy + 420 - 760 * t + math.sin(t * 7) * 40, 170, '#8fa6dc', .13)
            for _ in range(520):
                x, y = polar(cx, cy, a.r.uniform(0, 360), r * math.sqrt(a.r.random()))
                disc(a, x, y, a.r.choice((1.6, 1.6, 2.2, 3, 4.4)), '#ffffff', opacity=a.r.uniform(.4, 1))
        clipped(a, ring_path(cx, cy, r), stars)
        for pts, lines in (([(-330, -380), (-230, -420), (-130, -380), (-60, -310), (-80, -220), (60, -190), (90, -290)], ((0, 1), (1, 2), (2, 3), (3, 4), (4, 5), (5, 6), (6, 3))),
                           ([(260, 60), (330, -40), (420, 20), (500, -70), (580, 0)], ((0, 1), (1, 2), (2, 3), (3, 4))),
                           ([(-470, 130), (-400, 210), (-320, 190), (-260, 290), (-360, 360), (-450, 310)], ((0, 1), (1, 2), (2, 3), (3, 4), (4, 5), (5, 1))),
                           ([(20, 260), (110, 330), (80, 430), (-30, 440), (-70, 340), (220, 300), (300, 380)], ((0, 1), (1, 2), (2, 3), (3, 4), (4, 0), (1, 5), (5, 6)))):
            p = [(cx + u, cy + v) for u, v in pts]
            for i, j in lines:
                a.path('M%.1f %.1fL%.1f %.1f' % (*p[i], *p[j]), 'none', gold, 3, .9)
            for x, y in p:
                glow(a, x, y, 34, '#ffe9b0', .7)
                disc(a, x, y, 8, '#fffaf0')
    d.art('Sky', sky, 0)
    d.ink('Cerul din seara aceea', VIBES, 210, cream, VX, 1810, maxw=1440)
    d.ink('IOANA ȘI VICTOR', SANS, 58, gold, VX, 2060, letters=.3)
    d.ink('14 august 2021, ora 22:40  ·  plaja din Vama Veche', GARAMOND_IT, 64, cream, VX, 2160, maxw=1480)
    d.ink('43.75° N   28.57° E', SANS, 40, '#8fa0c8', VX, 2280, letters=.16)
    d.save('poster', 'star-map', 150)


@design
def our_town_map():
    d = Board(POSTER, '#f4efe6')
    ink, water, park, red = '#2b3138', '#a9cbd6', '#c5d6b0', '#d8432c'

    def town(a):
        x0, y0, w, h = 110, 110, VW - 220, 1780
        box(a, x0, y0, w, h, '#e9e2d5')

        def streets():
            a.shape([(300, 420), (620, 330), (760, 560), (560, 760), (330, 690)], park)
            a.shape([(1180, 1350), (1500, 1290), (1560, 1560), (1270, 1640)], park)
            river = [(-60, 1180), (300, 1060), (620, 1180), (900, 1010), (1180, 900), (1420, 1000), (1840, 760)]
            stroke(a, river, water, 130)
            for t in (-18, 74):
                for k in range(-16, 24):
                    off = k * 96 + a.r.uniform(-18, 18)
                    c = polar(VX, 1000, t + 90, off)
                    p, q = polar(*c, t, 1600 * a.r.uniform(.5, 1)), polar(*c, t + 180, 1600 * a.r.uniform(.5, 1))
                    a.path('M%.1f %.1fL%.1f %.1f' % (*p, *q), 'none', '#ffffff', 9 if k % 4 else 20)
            for r in (230, 430, 680):
                disc(a, VX, 1000, r, 'none', '#ffffff', 18)
            for i in range(8):
                a.path('M%.1f %.1fL%.1f %.1f' % (*polar(VX, 1000, i * 45 + 8, 90), *polar(VX, 1000, i * 45 + 8, 1500)), 'none', '#ffffff', 24)
            stroke(a, river, water, 96)
            for i in range(8):
                p, q = polar(VX, 1000, i * 45 + 8, 90), polar(VX, 1000, i * 45 + 8, 1500)
                if i in (0, 2, 5):
                    a.path('M%.1f %.1fL%.1f %.1f' % (*p, *q), 'none', '#ffffff', 24)
            disc(a, VX, 1000, 92, '#ffffff')
            disc(a, VX, 1000, 54, park)
        clipped(a, box_path(x0, y0, w, h), streets)
        frame_of(a, x0, y0, w, h, ink, 6)
        a.path(heart_path(1150, 700, 86), red)
        disc(a, 1150, 690, 22, '#ffffff')
    d.art('Map', town, 0)
    d.ink('ACASĂ', GROT, 210, ink, 104, 1985, 'left', letters=.02)
    d.ink('Strada Teiului 12', GLOOCK, 84, red, 1644, 1990, 'right', maxw=760)
    d.ink('etajul trei, a doua ușă pe stânga', GARAMOND_IT, 62, ink, 1644, 2106, 'right', maxw=760)
    d.ink('Familia Munteanu, din 2019', GROT_TEXT, 48, ink, 110, 2300, 'left')
    d.ink('47.16° N   27.59° E', GROT_TEXT, 48, ink, 1644, 2300, 'right')
    d.save('poster', 'our-town-map', 150)


@design
def paper_shapes():
    d = Board(POSTER, '#f2e8db')
    clay, blue, mustard, ink, blush = '#c4603f', '#2f4f66', '#e0a73c', '#2b2624', '#e9b9a2'

    def shapes(a):
        box(a, 130, 130, 720, 980, blush)
        disc(a, 1160, 560, 340, mustard)
        a.path(arch(880, 760, 620, 1180), blue)
        a.path(arch(980, 880, 420, 1060), '#f2e8db')
        a.path(arch(1080, 1000, 220, 940), clay)
        a.path('M240 1940C130 1640 220 1400 380 1310V1180H600V1310C760 1400 850 1640 740 1940Z', clay)
        for i in range(5):
            a.path('M%d %dq%d 60 %d 0' % (246 - min(i, 2) * 10 + 10, 1500 + i * 84, 245, 490), 'none', '#f2e8db', 10)
        stroke(a, [(490, 1190), (470, 900), (560, 560), (520, 260)], ink, 14)
        for t, k, l in ((-160, .12, 240), (-20, .22, 250), (-165, .4, 230), (-15, .52, 220), (-150, .68, 190), (-30, .8, 180), (-90, 1, 170)):
            x, y = 490 + 40 * math.sin(k * 3), 1190 - 930 * k
            a.leaf(x, y, t, l, (blue, ink)[int(k * 10) % 2], .44, half=False)
        box(a, 130, 1940, VW - 260, 18, ink)
    d.art('Shapes', shapes, 0)
    d.art('Paper grain', lambda a: [disc(a, a.r.uniform(0, VW), a.r.uniform(0, VH), a.r.uniform(1, 2.6), '#3a2c24', opacity=.16) for _ in range(900)] and None, 0)
    d.ink('formă, lut, lumină', GARAMOND_IT, 130, ink, 130, 2040, 'left')
    d.ink('NR. 7  ·  TIPĂRIT ACASĂ', SANS, 44, ink, 134, 2260, 'left', letters=.24)
    d.save('poster', 'paper-shapes', 150)


@design
def cocktail_guide():
    d = Board(POSTER, '#17423f')
    cream, gold = '#fbf1da', '#e7bd68'
    rows = (('Spritz', 'wine', '#f2763c', '90 ml prosecco\n60 ml Aperol\n30 ml apă minerală'), ('Negroni', 'tall', '#b8302c', '30 ml gin\n30 ml Campari\n30 ml vermut roșu'), ('Margarita', 'martini', '#d9dd8a', '50 ml tequila\n20 ml triplu sec\n15 ml suc de lime'),
            ('Mojito', 'tall', '#b9d98a', '45 ml rom, mentă\n20 ml suc de lime\nzahăr, sifon'), ('Dry Martini', 'martini', '#eef0d8', '60 ml gin\n10 ml vermut sec\no măslină'), ('Bellini', 'coupe', '#f6b48c', '100 ml prosecco\n50 ml piure\nde piersici'))

    def bar(a):
        frame_of(a, 70, 70, VW - 140, VH - 140, gold, 5)
        frame_of(a, 92, 92, VW - 184, VH - 184, gold, 2)
        for i, (_, kind, wine_, _t) in enumerate(rows):
            x, y = 390 + i % 2 * 790, 1010 + i // 2 * 620
            disc(a, x - 90, y - 170, 190, '#20544f')
            drink(a, x - 90, y, 340, kind, wine_, cream, w=7)
            if kind == 'martini':
                disc(a, x - 90 + 46, y - 300, 20, '#8fa63c' if 'Martini' in _ else '#b9d96a')
                stroke(a, [(x - 130, y - 390), (x + 20, y - 270)], gold, 6, soft=False)
            if _ == 'Mojito':
                for t in (-130, -90, -50):
                    a.leaf(x - 90, y - 330, t, 90, '#6fae5c', .5, half=False)
            if _ in ('Spritz', 'Negroni'):
                disc(a, x - 30, y - 350, 44, '#f6a23c', '#fbd9a0', 8)
            if _ == 'Bellini':
                disc(a, x - 20, y - 345, 34, '#f2906a')
    d.art('Glasses', bar, 0)
    d.ink('Barul de acasă', SURF, 220, gold, VX, 170, maxw=1400)
    d.ink('șase pahare pe care să le știi pe de rost', GARAMOND_IT, 84, cream, VX, d.last[3] + 24)
    for i, (name, _k, _c, text) in enumerate(rows):
        x, y = 515 + i % 2 * 790, 1010 + i // 2 * 620
        d.ink(name, GLOOCK, 84, gold, x, y - 340, 'left', maxw=340)
        d.ink(text, GROT_TEXT, 40, cream, x, y - 214, 'left', spacing=.22, maxw=305)
    d.ink('Un pahar de apă între ele. Mâine îți mulțumești.', GARAMOND_IT, 62, cream, VX, 2336, v='middle')
    d.save('poster', 'cocktail-guide', 150)


@design
def coffee_guide():
    d = Board(POSTER, '#f5e6d2')
    ink, coffee, milk, foam_, water_ = '#3b2117', '#5a3122', '#e9c9a0', '#fffaf0', '#a8714a'
    rows = (('Espresso', ((.34, coffee),), 'scurt și sincer'), ('Macchiato', ((.34, coffee), (.16, foam_)), 'cu o pată de spumă'), ('Americano', ((.28, coffee), (.56, water_)), 'espresso și apă fierbinte'), ('Cappuccino', ((.28, coffee), (.3, milk), (.3, foam_)), 'o treime din fiecare'), ('Flat white', ((.34, coffee), (.46, milk), (.07, foam_)), 'lapte mult, spumă puțină'), ('Latte', ((.2, coffee), (.58, milk), (.12, foam_)), 'pentru dimineți lungi'))

    def cups(a):
        for i, (_, layers, _t) in enumerate(rows):
            x, y = 470 + i % 2 * 814, 970 + i // 2 * 590
            p = 'M%d %dH%dL%d %dq-10 50 -60 50H%dq-50 0 -60 -50Z' % (x - 170, y - 290, x + 170, x + 130, y - 50, x - 70)
            a.path('M%d %dq130 -10 120 80t-150 90' % (x + 150, y - 240), 'none', ink, 26)
            a.path(p, '#ffffff')

            def fill():
                v = y
                for share, c in layers:
                    box(a, x - 200, v - share * 290, 400, share * 290 + 2, c)
                    v -= share * 290
            clipped(a, p, fill)
            a.path(p, 'none', ink, 12)
            box(a, x - 210, y + 14, 420, 22, ink, 11)
            for k in (-60, 0, 60):
                stroke(a, [(x + k, y - 312), (x + k - 12, y - 336), (x + k + 12, y - 360), (x + k, y - 384)], '#c9a583', 9)
    d.art('Cups', cups, 0)
    d.ink('Care e cafeaua ta?', GLOOCK, 210, ink, VX, 150, maxw=1480)
    d.ink('un ghid pentru cine răspunde greu dimineața', GARAMOND_IT, 84, '#a8502c', VX, d.last[3] + 40)
    for i, (name, _l, text) in enumerate(rows):
        x, y = 470 + i % 2 * 814, 970 + i // 2 * 590
        d.ink(name, GROT, 66, ink, x, y + 54)
        d.ink(text, GARAMOND_IT, 50, '#a8502c', x, y + 130)
    for k, (t, c) in enumerate((('espresso', coffee), ('lapte', milk), ('spumă', foam_), ('apă', water_))):
        x = 330 + k * 310
        d.art('Key', lambda a, x=x, c=c: box(a, x, 2376, 44, 44, c, 10, ink, 4), 0)
        d.ink(t, GROT_TEXT, 44, ink, x + 62, 2398, 'left', 'middle')
    d.save('poster', 'coffee-guide', 150)


# ---- covers ----

@design
def room_twelve():
    d = Board(BOOK, '#0e1216')
    w, h = BOOK
    red, pale = '#e03a2a', '#f4ead2'

    def hall(a):
        cx, cy = 800, 1230
        for k, c in ((1.0, '#12191f'), (.74, '#182229'), (.52, '#1f2c34'), (.36, '#283840')):
            box(a, cx - 800 * k, cy - 1230 * k, 1600 * k, 2460 * k, c)
        for sx in (-1, 1):
            for k0, k1 in ((.92, .78), (.68, .56), (.47, .4)):
                poly(a, [(cx + sx * 800 * k0, cy - 620 * k0), (cx + sx * 800 * k1, cy - 620 * k1), (cx + sx * 800 * k1, cy + 1230 * k1), (cx + sx * 800 * k0, cy + 1230 * k0)], '#0b0f12')
        glow(a, cx, cy + 40, 620, '#ff8a4a', .6)
        box(a, cx - 128, cy - 190, 256, 560, '#ffcf8a')
        poly(a, [(cx - 128, cy + 370), (cx + 128, cy + 370), (cx + 520, h), (cx - 520, h)], '#ffb25e', opacity=.3)
        disc(a, cx, cy - 20, 34, '#11161a')
        poly(a, [(cx - 52, cy + 30), (cx + 52, cy + 30), (cx + 44, cy + 210), (cx + 32, cy + 372), (cx + 6, cy + 372), (cx, cy + 230), (cx - 6, cy + 372), (cx - 32, cy + 372), (cx - 44, cy + 210)], '#11161a')
        poly(a, [(cx - 34, cy + 372), (cx + 34, cy + 372), (cx + 150, h), (cx - 150, h)], '#0b0f12', opacity=.55)
    d.art('Corridor', hall, 0)
    d.ink('CAMERA', ANTON, 360, pale, w / 2, 190, fit=1180)
    d.ink('12', ANTON, 360, red, w / 2, d.last[3] + 46, tall=330)
    d.ink('Nimeni nu a rezervat-o. Cineva a dormit în ea.', GARAMOND_IT, 68, pale, w / 2, 1990, maxw=1300)
    d.ink('NUMELE AUTORULUI', SANS, 74, pale, w / 2, 2160, letters=.2, maxw=1300)
    d.ink('roman polițist', GARAMOND_IT, 56, pale, w / 2, 2270)
    d.save('cover', 'room-twelve', 200)


@design
def quiet_poems():
    d = Board(BOOK, '#e8e3d6')
    w, h = BOOK
    ink, rust = '#2f3a36', '#b8573c'

    def branch_(a):
        disc(a, 1010, 860, 300, rust)
        for i in range(5):
            y = 1180 + i * 40
            a.path('M%d %dH%d' % (760 + i * 44, y, 1260 - i * 44), 'none', rust, 9, .8)
        a.sprig([(180, 1560), (560, 1290), (900, 980), (1180, 520)], ink, 190, 15, .26, 46, thick=9)
    d.art('Branch', branch_, 0, seed=8)
    d.ink('Poezii\npentru o vară\nscurtă', GLOOCK, 190, ink, 150, 1640, 'left', spacing=-.06, maxw=1300)
    d.ink('NUMELE AUTORULUI', SANS, 50, ink, 156, 170, 'left', letters=.26)
    d.ink('de citit cu voce joasă', GARAMOND_IT, 60, rust, 156, 250, 'left')
    d.save('cover', 'quiet-poems', 200)


@design
def travel_journal():
    d = Board(BOOK, '#1f5a5c')
    w, h = BOOK
    cream, orange, ink = '#fbf0da', '#ee8a4a', '#173c3e'

    def land(a):
        for i in range(15):
            p = [(u, 260 + i * 150 + 70 * math.sin(u / 260 + i * .55) + 40 * math.sin(u / 120 + i)) for u in range(-60, w + 120, 80)]
            stroke(a, p, '#2f7072', 8)
        box(a, 0, 0, 120, h, ink)
        shade(a, 290, 300, 1140, 760, 30)
        box(a, 290, 300, 1140, 760, cream, 30)
        frame_of(a, 320, 330, 1080, 700, orange, 5, 18)
        stroke(a, [(230, 2200), (420, 1900), (760, 2010), (980, 1760), (1400, 1560)], cream, 9, 1, '4 30')
    d.art('Map lines', land, 0)
    paint(d, 'suitcase', 880, 1960, 840, 'foot')
    paint(d, 'paper-plane', 1340, 1290, 300, 'middle')
    d.ink('Jurnal', SURF, 280, orange, 860, 400, maxw=900)
    d.ink('DE CĂLĂTORIE', GROT, 90, ink, 860, 730, letters=.06, maxw=900)
    d.ink('locuri, bilete și oameni de ținut minte', GARAMOND_IT, 58, ink, 860, 890, maxw=940)
    d.ink('al meu:  ________________', GROT_TEXT, 60, cream, 880, 2180)
    d.save('cover', 'travel-journal', 200)


@design
def family_recipes():
    d = Board(BOOK, '#f8efe0')
    w, h = BOOK
    red, green, ink = '#c0392f', '#5f8156', '#40281e'

    def cloth_(a):
        gingham(a, w, h, 80, red, .22)
        a.path(scallop(210, 240, 1180, 1120, 70), '#fffaf0')
        a.path(box_path(260, 290, 1080, 1020, 20), 'none', red, 4, dash='18 14')
    d.art('Cloth', cloth_, 0)
    for n, x, y, s in (('jar-of-pickles', 380, 2170, 430), ('jar-of-jam', 1220, 2170, 430), ('jar-of-zacusca', 800, 2260, 560)):
        paint(d, n, x, y, s, 'foot')
    d.ink('Rețetele', SURF, 250, red, w / 2, 400, maxw=980)
    d.ink('casei noastre', SURF, 170, green, w / 2, 700, maxw=940)
    d.ink('adunate de la bunici, mătuși\nși de pe spatele pachetelor de făină', GARAMOND_IT, 66, ink, w / 2, 980, spacing=-.02, maxw=980)
    d.ink('FAMILIA STĂNESCU', SANS, 46, ink, w / 2, 1190, letters=.24)
    d.save('cover', 'family-recipes', 200)


@design
def night_drive():
    d = Board(COVER, '#1a1238')
    w, h = COVER
    pink, cyan, cream = '#ff5f8f', '#62d9f2', '#ffe9d6'

    def road(a):
        box(a, 0, 0, w, 900, gradient(a, ('#150f33', '#4a1f66', '#c43f7a', '#ff9a5e')))
        for _ in range(70):
            disc(a, a.r.uniform(0, w), a.r.uniform(0, 480), a.r.uniform(1.5, 4.5), '#ffffff', opacity=a.r.uniform(.4, 1))
        p = [(0, 900)]
        x = 0
        while x < w:
            s, t = a.r.uniform(50, 120), a.r.uniform(60, 330) * (1 - .6 * math.exp(-((x - 750) / 260) ** 2))
            p += [(x, 900 - t), (x + s, 900 - t)]
            x += s
        poly(a, p + [(w, 900)], '#1a1238')
        for _ in range(130):
            u, v = a.r.uniform(10, w - 10), a.r.uniform(700, 890)
            if abs(u - 750) > 190:
                box(a, u, v, 7, 9, a.r.choice(('#ffd98a', cyan, pink)), opacity=.85)
        box(a, 0, 896, w, 610, '#120c28')
        poly(a, [(715, 896), (785, 896), (1420, h), (80, h)], '#241a44')
        for k in range(7):
            t0, t1 = (k / 7) ** 1.9, ((k + .5) / 7) ** 1.9
            y0, y1 = 900 + 600 * t0, 900 + 600 * t1
            poly(a, [(750 - 2 - 16 * t0, y0), (750 + 2 + 16 * t0, y0), (750 + 2 + 16 * t1, y1), (750 - 2 - 16 * t1, y1)], cream)
        for s, c in ((-1, pink), (1, cyan)):
            for k in range(4):
                stroke(a, [(750 + s * 30, 900), (750 + s * (170 + k * 30), 1100), (750 + s * (560 + k * 90), h + 20)], c, 12 - k * 2, .85 - k * .17)
            glow(a, 750 + s * 420, 1330, 300, c, .4)
    d.art('Road', road, 0)
    layer = d.ink('Drum de noapte', SURF, 230, cream, w / 2, 150, maxw=1300)
    d.shadow(layer, 0, 0, pink, 30, .9, 3)
    d.ink('UNSPREZECE PIESE, FĂRĂ PAUZĂ DE CAFEA', SANS, 36, cream, w / 2, 430, letters=.2, maxw=1240)
    d.ink('NUMELE TRUPEI', GROT, 50, cream, w / 2, 512, letters=.2)
    d.save('cover', 'night-drive', 200)


# ---- conferences ----

@design
def conference_badge():
    d = Board((1050, 1500), '#f3f1fa')
    w, h = 1050, 1500
    violet, ink, orange = '#4a35c9', '#1c1740', '#ff7a45'

    def back(a):
        box(a, 0, 0, w, 620, violet)
        for i in range(7):
            disc(a, 940, 560, 90 + i * 70, 'none', '#ffffff', 5, opacity=.28)
        box(a, w / 2 - 110, 60, 220, 40, '#f3f1fa', 20)
        box(a, 0, 1290, w, 210, orange)
        for i in range(11):
            for j in range(3):
                disc(a, 76 + i * 34, 1344 + j * 34, 6, '#ffffff', opacity=.6) if i < 4 else None
    d.art('Badge', back, 0)
    d.ink('Forumul\nOrașelor Mici', GROT, 112, '#ffffff', 76, 180, 'left', spacing=-.04, maxw=880)
    d.ink('Făgăraș, 23 – 25 septembrie 2027', GROT_TEXT, 42, '#d6cffa', 78, 490, 'left', maxw=880)
    d.ink('Carmen', GROT, 200, ink, 70, 720, 'left', maxw=900)
    d.ink('Voinescu', GROT, 110, ink, 74, 920, 'left', maxw=900)
    d.ink('Primăria Săliște\narhitectă', GROT_TEXT, 50, violet, 78, 1080, 'left', spacing=.06, maxw=900)
    d.ink('PARTICIPANT', GROT, 88, '#ffffff', w - 76, 1396, 'right', 'middle', maxw=660)
    d.save('ticket', 'conference-badge', 300)


@design
def speaker_announcement():
    d = Board(POST, '#0f3d3a')
    w, h = POST
    mint, cream, coral = '#9fe0c4', '#f7f2e4', '#ff8163'

    def back(a):
        disc(a, 760, 560, 420, '#1a5a54')
        for i in range(5):
            disc(a, 760, 560, 440 + i * 34, 'none', mint, 3, opacity=.5 - i * .09)
        box(a, 0, 930, w, 420, coral)
    d.art('Circles', back, 0)
    d.picture('podcast-talk-1', 440, 240, 640, 690, [(440, 930), (440, 560)] + [polar(760, 560, t, 320) for t in range(180, 361, 6)] + [(1080, 930)], focus=(.5, .3))
    d.ink('VORBEȘTE\nLA CONFERINȚĂ', GROT, 50, mint, 60, 76, 'left', spacing=-.02)
    d.ink('sâmbătă\nora 11', GARAMOND_IT, 84, cream, 60, 300, 'left', spacing=-.12)
    d.ink('Sonia Marinescu', GROT, 128, '#26110c', 60, 976, 'left', maxw=960)
    d.ink('Cum spui „nu știu” în fața a 200 de oameni', GARAMOND_IT, 62, '#26110c', 62, 1120, 'left', maxw=956)
    d.ink('Gala Educației  ·  Oradea, 16 octombrie', GROT_TEXT, 40, '#26110c', 62, 1246, 'left', maxw=956)
    d.save('instagram-post', 'speaker-announcement')


@design
def room_directions():
    d = Board(SIGN, '#f5f2ea')
    w, h = SIGN
    ink, blue, yellow = '#16203a', '#2450e0', '#ffcf3a'
    rows = (('Sala Mare', 'plenul și premiile', 0, blue, '#ffffff'), ('Ateliere 1 – 4', 'etajul întâi, pe scări', -90, yellow, ink), ('Cafea și covrigi', 'până la 10:30', 180, ink, '#ffffff'), ('Înscrieri', 'aici, în spatele tău', 90, '#ffffff', ink))

    def back(a):
        box(a, 0, 0, w, 520, ink)
        for i, (_, _t, t, c, k) in enumerate(rows):
            y = 590 + i * 410
            box(a, 110, y, w - 220, 370, c, 50, ink if c == '#ffffff' else None, 8 if c == '#ffffff' else 0)
            at(a, 320, y + 185, lambda k=k: (box(a, -110, -19, 190, 38, k, 8), stroke(a, [(10, -88), (104, 0), (10, 88)], k, 38, soft=False)), 1, t)
    d.art('Signs', back, 0)
    d.ink('Bine ați venit!', GROT, 200, '#ffffff', 110, 110, 'left', maxw=1560)
    d.ink('Conferința Bibliotecarilor, ediția a IX-a', GROT_TEXT, 72, yellow, 114, 350, 'left', maxw=1560)
    for i, (t, s, _a, c, k) in enumerate(rows):
        y = 590 + i * 410
        d.ink(t, GROT, 130, k, 530, y + 150, 'left', 'middle', maxw=1100)
        d.ink(s, GROT_TEXT, 62, k, 534, y + 272, 'left', 'middle', maxw=1100)
    d.ink('Te-ai rătăcit? Caută un om cu ecuson galben.', GROT_TEXT, 56, ink, w / 2, 2310, v='middle', maxw=1560)
    d.save('sign', 'room-directions', 76)


@design
def psychology_conference():
    d = Board(POSTER, '#f7e8de')
    ink, coral, blue = '#2a2140', '#ec6a5c', '#4f63c9'

    def thread(a):
        cx, cy = 560, 1150
        p = []
        for i in range(74):
            t = i * 47 + a.r.uniform(-16, 16)
            p.append(polar(cx, cy, t, a.r.uniform(150, 400)))
        stroke(a, p + [(1000, 1190)], coral, 13)
        q = [(1000, 1190)] + [polar(1290, 1150, 180 - i * 15, 290 - i * 2.9) for i in range(1, 92)]
        disc(a, 1290, 1150, 306, '#fdf6ee')
        stroke(a, q, blue, 13)
    d.art('Thread', thread, 0)
    d.ink('Mintea', GLOOCK, 400, ink, 100, 110, 'left', maxw=1500)
    d.ink('pe înțelesul tuturor', GLOOCK, 150, coral, 110, 470, 'left', maxw=1540)
    d.ink('conferință de psihologie pentru părinți, profesori\nși oameni obosiți', GARAMOND_IT, 76, ink, 1644, 1620, 'right', spacing=-.02, maxw=1540)
    d.art('Lines', lambda a: [box(a, 110, 1880 + i * 140, VW - 220, 4, ink) for i in range(4)] and None, 0)
    for i, (k, v) in enumerate((('anxietatea', 'dr. Ruxandra Olaru'), ('somnul adolescenților', 'dr. Petre Cozma'), ('cum ceri ajutor', 'Mona Dănilă, psihoterapeut'))):
        d.ink(k, GLOOCK, 66, ink, 110, 1952 + i * 140, 'left', 'middle', maxw=800)
        d.ink(v, GROT_TEXT, 48, blue, 1644, 1952 + i * 140, 'right', 'middle', maxw=720)
    d.ink('Duminică, 7 noiembrie 2027, ora 10  ·  Casa Studenților, Craiova', GROT, 56, ink, 110, 2370, 'left', 'middle', maxw=1534)
    d.save('poster', 'psychology-conference', 150)


@design
def farming_forum():
    d = Board(POSTER, '#fbe7b2')
    green, ink, orange, cream = '#3f6b3a', '#26351f', '#e07a2c', '#fffaea'

    def field_(a):
        box(a, 0, 0, VW, 1500, gradient(a, ('#fdf0c8', '#fbdc92')))
        disc(a, 1340, 1000, 250, orange)
        for y, hh, c in ((1180, 70, '#c9b35a'), (1290, 60, '#9aa84a')):
            hills(a, y, hh, c, 3, 1700)
        box(a, 0, 1385, VW, 620, '#7fa64a')
        for i in range(-12, 13):
            poly(a, [(VX + i * 46, 1390), (VX + i * 46 + 23, 1390), (VX + i * 330 + 165, 2010), (VX + i * 330, 2010)], '#5f8a3c')
        box(a, 0, 1990, VW, 500, green)
    d.art('Field', field_, 0)
    paint(d, 'wheat-sheaf', 430, 2040, 760, 'foot')
    d.ink('Pământul', GLOOCK, 330, ink, 100, 130, 'left', maxw=1540)
    d.ink('de mâine', GLOOCK, 330, green, 100, 440, 'left', maxw=1400)
    d.ink('FORUMUL FERMIERILOR TINERI', GROT, 54, orange, 112, 810, 'left', letters=.04, maxw=760)
    d.ink('26 – 27 februarie 2027', GROT, 120, cream, 110, 2090, 'left', maxw=1534)
    d.ink('Casa Agronomului, Slobozia  ·  sol, apă, fonduri, piață', GROT_TEXT, 60, '#dfe8c0', 112, 2240, 'left', maxw=1534)
    d.ink('Intrare liberă. Cizmele se lasă la ușă.', GROT_TEXT, 50, '#f8c65a', 112, 2340, 'left')
    d.save('poster', 'farming-forum', 150)


# ---- own photos ----

@design
def heart_of_photos():
    d = Board(POSTER, '#fdf1ee')
    wine, rose = '#8c2f45', '#e9a3aa'
    rows = ('.##.##.', '#######', '#######', '.#####.', '..###..', '...#...')
    size, gap = 206, 16
    names = ('new-post-1', 'month-in-photos-1', 'kyoto-1', 'month-in-photos-2', 'umbrellas', 'month-in-photos-3', 'top-ten-1', 'month-in-photos-4', 'cat', 'month-in-photos-5', 'venice-by-night-1', 'month-in-photos-6', 'espresso', 'month-in-photos-7', 'look-up-1', 'month-in-photos-8', 'travel-diary-1', 'month-in-photos-9', 'just-listed-1', 'scrapbook-1', 'plant-something-1', 'small-reminder-1', 'concert', 'homer-sea', 'peaches', 'weekend-sale-1', 'brightroom')
    x0, y0, k = (VW - 7 * size - 6 * gap) / 2, 360, 0
    for r, line in enumerate(rows):
        for c, mark in enumerate(line):
            if mark == '#':
                d.picture(names[k % len(names)], x0 + c * (size + gap), y0 + r * (size + gap), size, size, 26)
                k += 1
    d.ink('Tot ce iubim', VIBES, 250, wine, VX, 1800, maxw=1440)
    d.ink('DOI OAMENI, O PISICĂ, 2018 – 2027', SANS, 52, '#b85a6a', VX, 2100, letters=.2, maxw=1440)
    d.ink('Apasă pe orice pătrat și pune poza ta.', GARAMOND_IT, 60, wine, VX, 2230)
    d.save('poster', 'heart-of-photos', 150)


@design
def our_year():
    d = Board(WIDE_A4, '#f6f2ea')
    w, h = WIDE_A4
    ink, red = '#26292c', '#cf4a32'
    names = ('small-reminder-1', 'travel-diary-1', 'plant-something-1', 'peaches', 'top-ten-1', 'look-up-1', 'homer-sea', 'umbrellas', 'month-in-photos-3', 'kyoto-1', 'espresso', 'venice-by-night-1')
    d.ink('Anul nostru', GLOOCK, 170, ink, 90, 90, 'left')
    d.ink('2027', GLOOCK, 170, red, w - 90, 90, 'right')
    for i, name in enumerate(names):
        x, y = 90 + i % 4 * 546, 330 + i // 4 * 420
        d.picture(name, x, y, 521, 330)
        d.ink(MONTHS[i].lower(), GARAMOND_IT, 52, ink, x + 4, y + 366, 'left', 'middle')
        d.ink('%02d' % (i + 1), SANS, 34, red, x + 517, y + 366, 'right', 'middle')
    d.save('collage', 'our-year', 200)


@design
def family_tree():
    d = Board(POSTER, '#f7f1e2')
    ink, brown, green = '#3b352a', '#8a6445', '#8fae78'
    people = ((430, 560, 'Maria', '1948'), (VX, 430, 'Ion', '1945'), (1324, 560, 'Elena', '1951'), (330, 1060, 'Andrei', '1972'), (VX, 960, 'Ana', '1975'), (1424, 1060, 'Mihai', '1978'), (600, 1480, 'Sofia', '2004'), (1154, 1480, 'Luca', '2009'))

    def tree_(a):
        for x, y in ((300, 760), (700, 430), (1100, 400), (1460, 760), (VX, 760), (520, 1120), (1230, 1120), (250, 1240), (1510, 1240), (640, 1400), (1120, 1400)):
            for _ in range(20):
                u, v = polar(x, y, a.r.uniform(0, 360), a.r.uniform(40, 250))
                a.leaf(u, v, a.r.uniform(-180, 180), a.r.uniform(70, 130), a.r.choice((green, '#a9c48f', '#769a63', '#c9d8ae')), .5, half=False)
        a.path('M770 2120C830 1900 820 1700 800 1560C740 1420 560 1300 380 1180L420 1140C600 1230 760 1330 838 1420C850 1240 850 1100 860 980H900C905 1100 905 1240 916 1420C1000 1330 1160 1230 1340 1140L1376 1180C1200 1300 1010 1420 956 1560C930 1700 930 1900 990 2120C930 2090 830 2090 770 2120Z', brown)
        for i in range(5):
            stroke(a, [(830 + i * 24, 2060), (842 + i * 18, 1860), (836 + i * 20, 1660)], dark(brown, .2), 6, .6)
    d.art('Tree', tree_, 0, seed=12)
    faces_ = ('month-in-photos-2', 'faces-1', 'new-episode-1', 'cv-green-1', 'podcast-talk-1', 'versus-1', 'versus-2', 'weekend-sale-1')
    for (x, y, name, year), p in zip(people, faces_):
        r = 150
        d.picture(('room' if p == 'month-in-photos-2' else p) if p != 'faces-1' else 'mountains', x - r, y - r, 2 * r, 2 * r, 'ellipse', (14, '#fffaf0'), focus=(.5, .25))
        d.art('Name plate', lambda a, x=x, y=y: box(a, x - 130, y + 118, 260, 104, '#fffaf0', 30, brown, 4), 0)
        d.ink(name, GLOOCK, 54, ink, x, y + 152, v='middle', maxw=230)
        d.ink(year, SANS, 32, brown, x, y + 196, v='middle')
    d.ink('Familia Dumitrescu', VIBES, 210, ink, VX, 2160, maxw=1500)
    d.ink('rădăcini vechi, crengi încăpățânate', GARAMOND_IT, 62, brown, VX, 2390, v='middle')
    d.save('poster', 'family-tree', 150)


@design
def royal_pet():
    d = Board(POSTER, '#5b1f2b')
    gold, cream = '#e3b866', '#fbeed3'

    def wall(a):
        for i in range(8):
            for j in range(12):
                x, y = 110 + i * 220 + (110 if j % 2 else 0), 60 + j * 210
                a.path(petal_path(x, y, 4, 62, .5, 45), '#6b2836')
                disc(a, x, y, 12, '#7c3342')
        g = foil(a)
        shade(a, 250, 300, VW - 500, 1500, 30, 30, .4)
        box(a, 250, 300, VW - 500, 1500, g, 30)
        box(a, 296, 346, VW - 592, 1408, '#8a5f22', 20)
        box(a, 312, 362, VW - 624, 1376, g, 16)
        for x in (250, VW - 250):
            for y in (300, 1800):
                a.path(petal_path(x, y, 8, 110, .3), g)
                disc(a, x, y, 40, '#8a5f22')
                disc(a, x, y, 30, g)
        a.path(petal_path(VX, 300, 8, 130, .3), g)
        a.path('M%d 250l-90 -120 60 44 30 -84 30 84 60 -44 -90 120Z' % VX, g)
        box(a, 430, 1900, VW - 860, 320, g, 20)
        box(a, 446, 1916, VW - 892, 288, '#f3d79a', 12)
    d.art('Gilded frame', wall, 0)
    d.picture('cat', 380, 430, VW - 760, 1240, 'rect', (8, '#3a1a10'), focus=(.5, .4))
    d.ink('Majestatea Sa', VIBES, 104, '#3a1a10', VX, 1924)
    d.ink('Motan I', GLOOCK, 104, '#5b1f2b', VX, 2092)
    d.ink('Cuceritorul Canapelei, Stăpânul Frigiderului', GARAMOND_IT, 66, cream, VX, 2330, v='middle', maxw=1500)
    d.save('poster', 'royal-pet', 150)


@design
def plane_windows():
    d = Board(POSTCARD, '#e9edf1')
    w, h = POSTCARD
    ink, blue = '#26384a', '#2f78c2'

    def cabin(a):
        box(a, 0, 0, w, h, gradient(a, ('#f6f8fa', '#e3e8ed', '#cfd6dd')))
        for i in range(3):
            x = 130 + i * 530
            shade(a, x, 120, 480, 690, 220, 16, .14)
            box(a, x, 120, 480, 690, '#f9fafb', 220, '#c9d1d9', 4)
            box(a, x + 44, 164, 392, 602, '#b9c3cd', 180)
    d.art('Cabin', cabin, 0)
    for i, p in enumerate(('top-ten-1', 'homer-sea', 'look-up-1')):
        d.picture(p, 130 + i * 530 + 62, 182, 356, 566, 164)
    d.art('Blind', lambda a: (a.path('M722 346a164 164 0 0 1 164 -164h28a164 164 0 0 1 164 164v6H722Z', '#f1f3f5'), box(a, 860, 330, 80, 12, '#b9c3cd', 6)), 0)
    d.ink('Am plecat!', SURF, 190, blue, 130, 880, 'left')
    d.ink('Locul la geam a fost al meu.\nFlorile sunt la tine, mulțumim.', GROT_TEXT, 50, ink, w - 130, 916, 'right', spacing=.1, maxw=620)
    d.save('card', 'plane-windows', 300)
