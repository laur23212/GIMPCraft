# More for the nursery, for school and for the faculty of education: posters for the wall of a classroom, sheets for children, pages
# for students. make-more-templates.py reads this file after the older ones, whose helpers it uses.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: make-more-nursery.py, make-more-school.py and make-more-campus.py have the older ones and the helpers
rules:   the words are Romanian. What is taught has to be right: the symbols of the elements, the numbers, the grammar, the APA examples.
         No slides here, GIMPCraft makes no presentations
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | templates for every category | created
"""


def dark_shape(d, color=.24):
    """Makes the layer that came last one flat dark shape"""
    layer = d.image.get_layers()[0]
    layer.levels(Gimp.HistogramChannel.VALUE, 0, 1, False, 1.0, color, color, False)


# ---- nursery ----

@design
def farm_sounds():
    d = Board(POSTER, '#bfe5ef')
    ink, white = '#3b4338', '#ffffff'
    cards = (('cow-head', 'vaca', 'Muuu!', '#f7c9b8'), ('sheep-head', 'oaia', 'Beee!', '#cfe3b5'), ('pig-head', 'porcul', 'Groh!', '#f9d98c'), ('white-hen', 'găina', 'Cot-cot!', '#f6c0a0'), ('dog-head', 'câinele', 'Ham-ham!', '#c9d4f0'), ('cat-head', 'pisica', 'Miau!', '#e3cdea'))

    def page(a):
        disc(a, 1640, 470, 70, '#ffdc74')
        cloud(a, 120, 470, 70, white)
        hills(a, 760, 90, '#a9d48c', 4, GH)
        hills(a, 1000, 70, '#8cc473', 4, GH, 1.3)
        for i, (_, _n, _s, c) in enumerate(cards):
            x, y = 110 + i % 2 * 782, 560 + i // 2 * 590
            panel(a, x, y, 752, 560, white, 60, drop='#6fa85c')
            box(a, x + 24, y + 24, 704, 380, c, 44)
    d.art('Meadow', page, 0)
    d.ink('Cine face așa?', BALOO, 250, ink, GX, 120, maxw=1480)
    d.ink('Arătăm, facem ca animalul, apoi râdem.', GROT_TEXT, 60, ink, GX, d.last[3] + 24, maxw=1300)
    for i, (p, n, s, c) in enumerate(cards):
        x, y = 110 + i % 2 * 782 + 376, 560 + i // 2 * 590
        paint(d, p, x, y + 408, 400, 'foot')
        d.ink(s, BALOO, 110, dark(c, .45), x - 330, y + 482, 'left', 'middle', maxw=420)
        d.ink(n, GROT_TEXT, 60, ink, x + 330, y + 486, 'right', 'middle', maxw=230)
    d.save('poster', 'farm-sounds', 150)


@design
def week_caterpillar():
    d = Board(WIDE_A4, '#e9f5dc')
    ink, green = '#36503a', '#7cb668'
    days_ = (('Luni', '#ee6b5f'), ('Marți', '#f2975a'), ('Miercuri', '#e9ad25'), ('Joi', '#6fae5c'), ('Vineri', '#4f8fd0'), ('Sâmbătă', '#8f74c4'), ('Duminică', '#e07aa6'))
    spots = [(560 + i * 255, 800 + (70 if i % 2 else -50)) for i in range(7)]

    def page(a):
        hills(a, 1180, 60, '#cfe8b4', 4, AH)
        hills(a, 1290, 50, '#b5db95', 4, AH, 1)
        for x in range(60, 2339, 120):
            for t in (-110, -90, -70):
                a.leaf(x + a.r.uniform(-20, 20), 1654, t, a.r.uniform(80, 150), green, .2, half=False)
        for x, y in spots:
            stroke(a, [(x - 40, y + 130), (x - 50, y + 230)], ink, 16)
            stroke(a, [(x + 40, y + 130), (x + 50, y + 230)], ink, 16)
            disc(a, x - 50, y + 234, 22, ink, ry=14)
            disc(a, x + 50, y + 234, 22, ink, ry=14)
        for (x, y), (_, c) in reversed(list(zip(spots, days_))):
            disc(a, x, y, 158, c)
            disc(a, x - 48, y - 70, 44, '#ffffff', opacity=.22)
        x, y = 300, 720
        for s in (-1, 1):
            stroke(a, [(x + s * 50, y - 170), (x + s * 74, y - 260), (x + s * 120, y - 300)], ink, 12)
            disc(a, x + s * 120, y - 300, 24, '#ee6b5f')
        disc(a, x, y, 200, '#9bd07e')
        disc(a, x - 60, y - 90, 50, '#ffffff', opacity=.25)
        for s in (-1, 1):
            disc(a, x + s * 66, y - 20, 30, '#ffffff')
            disc(a, x + s * 66 + 6, y - 16, 18, '#26362a')
            disc(a, x + s * 66 + 11, y - 23, 6, '#ffffff')
            disc(a, x + s * 112, y + 46, 30, '#f59a8a', opacity=.7)
        a.path('M%d %dq54 56 108 0' % (x - 54, y + 50), 'none', '#26362a', 12)
    d.art('Caterpillar', page, 0)
    d.ink('Omida săptămânii', BALOO, 210, ink, AX, 100, maxw=1700)
    for (x, y), (n, _c) in zip(spots, days_):
        d.ink(n, BALOO, 72, '#ffffff', x, y, v='middle', maxw=262)
    d.ink('Ce zi a fost ieri?   Ce zi e azi?   Ce zi va fi mâine?', GROT, 64, ink, AX, 1240, v='middle', maxw=1900)
    d.ink('Mută un cârlig de rufe pe ziua de azi.', HAND, 84, '#4f7f46', AX, 1356, v='middle')
    d.save('poster', 'week-caterpillar', 200)


@design
def four_seasons():
    d = Board(POSTER, '#fffaf0')
    ink = '#3d4447'
    cards = (('Primăvara', 'martie, aprilie, mai', '#d9efc9', '#9ccf7d', '#f7b9cb', 'cântă păsările, înfloresc pomii'), ('Vara', 'iunie, iulie, august', '#bfe6f5', '#7cbf5a', '#5aa64a', 'e cald, mâncăm pepene'),
             ('Toamna', 'septembrie, octombrie, noiembrie', '#fbe3bb', '#d9a25a', '#e5793a', 'cad frunzele, mergem la școală'), ('Iarna', 'decembrie, ianuarie, februarie', '#d6e4f4', '#ffffff', None, 'ninge, facem oameni de zăpadă'))

    def page(a):
        for i, (_, _m, sky, land, crown, _t) in enumerate(cards):
            x, y = 90 + i % 2 * 802, 430 + i // 2 * 950

            def scene():
                box(a, x, y, 772, 620, sky)
                if i < 3:
                    disc(a, x + 640, y + 120, (60, 84, 60)[i], ('#ffe394', '#ffce45', '#ffc46a')[i])
                disc(a, x + 200, y + 820, 420, land, ry=330)
                disc(a, x + 620, y + 840, 420, mix(land, ink, .06), ry=330)
                tx, ty = x + 330, y + 530
                trunk = '#8a5f41'
                a.path('M%d %dq26 -120 6 -240h40q-20 120 10 240Z' % (tx - 28, ty), trunk)
                for p in ([(tx, ty - 190), (tx - 70, ty - 280), (tx - 120, ty - 330)], [(tx, ty - 210), (tx + 60, ty - 290), (tx + 120, ty - 350)], [(tx, ty - 200), (tx - 6, ty - 320), (tx + 6, ty - 420)], [(tx - 60, ty - 270), (tx - 60, ty - 350)], [(tx + 56, ty - 284), (tx + 46, ty - 370)]):
                    stroke(a, p, trunk, 16)
                if crown:
                    for u, v, r in ((-110, -330, 105), (110, -340, 110), (0, -420, 120), (-30, -300, 100), (60, -290, 90)):
                        disc(a, tx + u, ty + v, r, mix(crown, '#ffffff' if u < 0 else ink, .1))
                    for _k in range(34):
                        u, v = polar(tx, ty - 350, a.r.uniform(0, 360), a.r.uniform(20, 200))
                        if i == 0:
                            a.path(petal_path(u, v, 5, 20, .5), '#ffffff')
                        elif i == 1:
                            a.leaf(u, v, a.r.uniform(-180, 0), 40, '#7cc462', .5, half=False)
                        else:
                            a.leaf(u, v, a.r.uniform(0, 180), 46, a.r.choice(('#f2b13c', '#c9482e', '#ef8a3c')), .5, half=False)
                else:
                    for u, v in ((-120, -336), (120, -356), (6, -424), (-60, -354), (46, -374)):
                        disc(a, tx + u, ty + v, 26, '#ffffff', ry=15)
                if i == 0:
                    for k, c in enumerate(('#ee6b5f', '#f0b429', '#8f74c4', '#ee6b5f')):
                        u = x + 470 + k * 72
                        stroke(a, [(u, y + 590), (u, y + 540)], '#5f9a4a', 7)
                        a.path(petal_path(u, y + 534, 5, 26, .5), c)
                        disc(a, u, y + 534, 8, '#fff3c4')
                elif i == 1:
                    a.path('M%d %dA90 90 0 0 0 %d %dZ' % (x + 520, y + 510, x + 700, y + 510), '#4f9a4a')
                    a.path('M%d %dA76 76 0 0 0 %d %dZ' % (x + 534, y + 510, x + 686, y + 510), '#ee5f5a')
                    for k in range(3):
                        disc(a, x + 580 + k * 30, y + 536 - (k % 2) * 8, 5, '#3b2320')
                elif i == 2:
                    for _k in range(18):
                        a.leaf(a.r.uniform(x + 30, x + 740), a.r.uniform(y + 540, y + 600), a.r.uniform(0, 180), 44, a.r.choice(('#f2b13c', '#c9482e', '#ef8a3c')), .5, half=False)
                else:
                    for _k in range(50):
                        disc(a, a.r.uniform(x, x + 772), a.r.uniform(y, y + 560), a.r.uniform(4, 9), '#ffffff')
                    disc(a, x + 610, y + 530, 74, '#ffffff', '#c5d5e8', 5)
                    disc(a, x + 610, y + 420, 52, '#ffffff', '#c5d5e8', 5)
                    for s in (-1, 1):
                        disc(a, x + 610 + s * 18, y + 410, 6, '#2c3338')
                    poly(a, [(x + 610, y + 420), (x + 652, y + 430), (x + 610, y + 434)], '#ef8a3c')
                    box(a, x + 570, y + 362, 80, 12, '#2c3338', 4)
                    box(a, x + 584, y + 312, 52, 54, '#2c3338', 6)
                    for k in range(3):
                        disc(a, x + 610, y + 496 + k * 34, 6, '#2c3338')
            clipped(a, box_path(x, y, 772, 620, 60), scene)
    d.art('Four trees', page, 0, seed=6)
    d.ink('Cele patru anotimpuri', BALOO, 200, ink, GX, 120, maxw=1540)
    for i, (n, m, _s, _l, c, t) in enumerate(cards):
        x, y = 90 + i % 2 * 802 + 386, 430 + i // 2 * 950
        d.ink(n, BALOO, 110, ('#d9607f', '#3f8a3a', '#cf6a24', '#4a7fb5')[i], x, y + 690, v='middle')
        d.ink(m, GROT, 44, ink, x, y + 776, v='middle', maxw=740)
        d.ink(t, GROT_TEXT, 44, '#6b7377', x, y + 838, v='middle', maxw=740)
    d.save('poster', 'four-seasons', 150)


@design
def scissors_practice():
    d = Board(PAGE_A4, '#ffffff')
    ink, line = '#3a4350', '#8c97a3'
    goals = ('#ee6b5f', '#f0b429', '#6fae5c', '#4f8fd0', '#8f74c4')

    def page(a):
        box(a, 70, 70, PW - 140, PH - 140, 'none', 50, '#8ecae6', 10)
        for i in range(5):
            y = 640 + i * 320
            n = 14
            f = (lambda t: 0, lambda t: 70 * math.sin(t * math.pi * 3), lambda t: -76 * (2 * abs((t * 4) % 1 - .5) * 2 - 1), lambda t: 76 if int(t * 7) % 2 else -76, lambda t: 80 * math.sin(t * math.pi * 7) * (.4 + .6 * t))[i]
            p = []
            for k in range(141):
                t = k / 140
                u, v = 340 + 900 * t, y + f(t)
                if i == 3 and p and abs(p[-1][1] - v) > 9:
                    p.append((u, p[-1][1]))
                p.append((u, v))
            stroke(a, p, line, 8, 1, '4 24', False)
            # the scissors, and where to go
            at(a, 232, y + f(0), lambda c=goals[i]: (stroke(a, [(-46, -34), (70, 24)], '#9aa6b2', 15, soft=False), stroke(a, [(-46, 34), (70, -24)], '#b8c2cc', 15, soft=False), disc(a, -66, -42, 28, 'none', c, 15), disc(a, -66, 42, 28, 'none', c, 15), disc(a, 6, 0, 7, '#5f6b77')), 1, 0)
            x, c = 1380, goals[i]
            q = y + f(1)
            if i == 0:
                a.path(star_path(x, q, 84), c)
            elif i == 1:
                a.path(heart_path(x, q, 70), c)
            elif i == 2:
                a.path(petal_path(x, q, 6, 84, .5), c)
                disc(a, x, q, 24, '#fff3c4')
            elif i == 3:
                poly(a, [(x - 66, q - 10), (x, q - 84), (x + 66, q - 10)], dark(c, .2))
                box(a, x - 52, q - 14, 104, 84, c)
                box(a, x - 16, q + 18, 32, 52, '#ffffff')
            else:
                disc(a, x, q, 74, c)
                for u in (-1, 1):
                    disc(a, x + u * 26, q - 14, 10, '#ffffff')
                a.path('M%d %dq30 34 60 0' % (x - 30, q + 16), 'none', '#ffffff', 9)
    d.art('Lines to cut', page, 0)
    d.ink('Micul croitor', BALOO, 190, ink, 140, 130, 'left')
    d.ink('Taie pe linia punctată și ajungi la surpriză.', GROT_TEXT, 50, ink, 146, 336, 'left')
    field(d, 'Numele meu:', 146, 480, 820, ink, ink)
    d.ink('Foarfecă cu vârful rotund, un om mare alături.', HAND, 62, '#e8604f', PX, 2160, v='middle')
    d.save('document', 'scissors-practice', 200)


@design
def shadow_match():
    d = Board(PAGE_A4, '#fff6e3')
    ink, line = '#3f4450', '#e9d7b2'
    things_ = ('bicycle', 'octopus', 'watering-can', 'dinosaur', 'pizza')
    shadows = (3, 0, 4, 1, 2)

    def page(a):
        box(a, 60, 60, PW - 120, PH - 120, '#ffffff', 50, '#f0b429', 10)
        for i in range(5):
            y = 640 + i * 336
            box(a, 130, y - 150, 480, 300, ('#fde3dd', '#dff0e6', '#e3ebf8', '#f9ecc9', '#ece3f4')[i], 44)
            box(a, PW - 610, y - 150, 480, 300, '#f2f2f0', 44, line, 4)
            disc(a, 660, y, 16, ink)
            disc(a, PW - 660, y, 16, ink)
    d.art('Page', page, 0)
    d.ink('A cui e umbra?', BALOO, 190, ink, PX, 120, maxw=1300)
    d.ink('Trage o linie de la fiecare la umbra lui.', GROT_TEXT, 50, ink, PX, 346)
    size = {'bicycle': 380, 'octopus': 290, 'watering-can': 280, 'dinosaur': 300, 'pizza': 250}

    def fitted(n, x, y, shade_):
        loaded = d._open('paint/' + n)
        w = min(size[n], 262 * loaded.get_width() / loaded.get_height())
        loaded.delete()
        paint(d, n, x, y, w, 'middle')
        if shade_:
            dark_shape(d)
    for i in range(5):
        y = 640 + i * 336
        fitted(things_[i], 370, y, False)
        fitted(things_[shadows[i]], PW - 370, y, True)
    d.ink('Gata? Acum caută-ți umbra ta.', HAND, 66, '#e0604f', PX, 2206, v='middle')
    d.save('document', 'shadow-match', 200)


@design
def color_the_castle():
    d = Board(PAGE_A4, '#ffffff')
    ink = '#2c2c34'
    white = '#ffffff'

    def castle(a):
        frame_of(a, 70, 70, PW - 140, PH - 140, ink, 7, 50)
        L = 9
        a.path('M74 1720Q420 1500 %d 1640T%d 1560V%dH74Z' % (PX, PW - 74, PH - 130), white, ink, L)
        # sun, clouds, a rainbow
        for r in (490, 440, 390, 340):
            a.path('M%d 900A%d %d 0 0 1 %d 900' % (PX - r, r, r, PX + r), 'none', ink, L)
        disc(a, 300, 560, 90, white, ink, L)
        for i in range(12):
            stroke(a, [polar(300, 560, i * 30, 116), polar(300, 560, i * 30, 156)], ink, L)
        for x, y, s in ((1370, 560, 1), (PX - 415, 930, .9), (PX + 415, 930, .9)):
            a.path('M%.0f %.0fa60 60 0 0 1 10 -118a84 84 0 0 1 150 -30a70 70 0 0 1 110 60a50 50 0 0 1 -10 88Z' % (x - 130, y + 60), white, ink, L)

        def tower(x, y, w, h, roof):
            box(a, x - w / 2, y, w, h, white, 0, ink, L)
            poly(a, [(x - w / 2 - 34, y), (x, y - roof), (x + w / 2 + 34, y)], white, ink, L)
            stroke(a, [(x, y - roof), (x, y - roof - 100)], ink, L)
            a.path('M%d %dq50 -26 90 8v-60q-40 -34 -90 -8Z' % (x, y - roof - 40), white, ink, L)
            a.path(arch(x - 30, y + 90, 60, 110), white, ink, L)
            for u, v in ((-w / 2 + 34, 270), (w / 2 - 84, 340), (-w / 2 + 50, 430)):
                box(a, x + u, y + v, 50, 26, white, 6, ink, 6)
        tower(PX, 1000, 260, 640, 250)
        tower(PX - 330, 1180, 220, 500, 210)
        tower(PX + 330, 1180, 220, 500, 210)
        p = [(PX - 240, 1700), (PX - 240, 1390)]
        for i in range(5):
            u = PX - 240 + i * 96
            p += [(u, 1340), (u + 54, 1340), (u + 54, 1390), (u + 96, 1390)]
        poly(a, p[:-1] + [(PX + 240, 1390), (PX + 240, 1700)], white, ink, L)
        a.path(arch(PX - 90, 1470, 180, 250), white, ink, L)
        for k in (-30, 30):
            stroke(a, [(PX + k, 1490), (PX + k, 1716)], ink, 6)
        disc(a, PX + 52, 1610, 9, ink)
        a.path('M%d 1720Q%d 1900 %d 2000T%d %d' % (PX - 90, PX - 60, PX - 260, PX - 330, PH - 134), 'none', ink, L)
        a.path('M%d 1720Q%d 1900 %d 2010T%d %d' % (PX + 90, PX + 130, PX - 20, PX + 20, PH - 134), 'none', ink, L)
        for x, y, s in ((230, 1940, 1), (400, 1830, .8), (1260, 1830, .85), (1430, 1950, 1.1), (1180, 2060, .9)):
            stroke(a, [(x, y), (x + 4, y + 130 * s)], ink, L)
            a.leaf(x + 4, y + 110 * s, -40, 70 * s, white, .4)
            a.path('M%.0f %.0fq36 -44 64 -42q-8 36 -64 52Z' % (x + 4, y + 100 * s), white, ink, 6)
            a.path(petal_path(x, y, 6, 62 * s, .5), white, ink, L)
            disc(a, x, y, 20 * s, white, ink, L)
        # a small dragon looks over the hill
        a.path('M1120 1700q-10 -120 90 -130q110 0 110 110v60q0 30 -200 30Z', white, ink, L)
        for k in range(3):
            poly(a, [(1150 + k * 46, 1584 - (k == 1) * 12), (1172 + k * 46, 1536 - (k == 1) * 12), (1196 + k * 46, 1584 - (k == 1) * 8)], white, ink, L)
        for u in (1180, 1250):
            disc(a, u, 1640, 17, white, ink, 6)
            disc(a, u + 3, 1643, 7, ink)
        a.path('M1180 1696q34 30 70 0', 'none', ink, L)
    d.art('Lines to color', castle, 0)
    d.ink('Colorează castelul', BALOO, 170, ink, PX, 120, maxw=1300)
    d.ink('Dragonul e prietenos. Ce culoare are?', GROT_TEXT, 50, ink, PX, 326)
    d.save('document', 'color-the-castle', 200)


# ---- school ----

@design
def periodic_table():
    d = Board(WIDE_A4, '#11182b')
    white = '#ffffff'
    symbols = ('H He Li Be B C N O F Ne Na Mg Al Si P S Cl Ar K Ca Sc Ti V Cr Mn Fe Co Ni Cu Zn Ga Ge As Se Br Kr Rb Sr Y Zr Nb Mo Tc Ru Rh Pd Ag Cd In Sn Sb Te I Xe Cs Ba La Ce Pr Nd Pm Sm Eu Gd '
               'Tb Dy Ho Er Tm Yb Lu Hf Ta W Re Os Ir Pt Au Hg Tl Pb Bi Po At Rn Fr Ra Ac Th Pa U Np Pu Am Cm Bk Cf Es Fm Md No Lr Rf Db Sg Bh Hs Mt Ds Rg Cn Nh Fl Mc Lv Ts Og').split()
    groups = (('metale alcaline', '#ef6f6c', (3, 11, 19, 37, 55, 87)), ('alcalino-pământoase', '#f29e4c', (4, 12, 20, 38, 56, 88)), ('metale tranziționale', '#e9c46a', (*range(21, 31), *range(39, 49), *range(72, 81), *range(104, 113))),
              ('alte metale', '#8ab17d', (13, 31, 49, 50, 81, 82, 83, 84, 113, 114, 115, 116)), ('semimetale', '#2a9d8f', (5, 14, 32, 33, 51, 52)), ('nemetale', '#4ea8de', (1, 6, 7, 8, 9, 15, 16, 17, 34, 35, 53, 85, 117)),
              ('gaze nobile', '#9b7fe0', (2, 10, 18, 36, 54, 86, 118)), ('lantanide', '#e58fb8', tuple(range(57, 72))), ('actinide', '#c77b98', tuple(range(89, 104))))
    color = {n: c for _, c, ns in groups for n in ns}
    s, x0, y0 = 118, 107, 380

    def spot(n):
        if 57 <= n <= 71:
            return 2 + n - 57, 7.3
        if 89 <= n <= 103:
            return 2 + n - 89, 8.3
        for start, row in ((1, 0), (3, 1), (11, 2), (19, 3), (37, 4), (55, 5), (87, 6)):
            if n >= start:
                first, period = start, row
        i = n - first
        if period == 0:
            return (0 if n == 1 else 17), 0
        if period < 3:
            return (i if i < 2 else i + 10), period
        if period > 4 and i > 1:
            i -= 14
        return i, period

    def page(a):
        for n in range(1, 119):
            c, r = spot(n)
            box(a, x0 + c * s + 3, y0 + r * s + 3, s - 6, s - 6, color[n], 12)
        for r, n in ((5, 57), (6, 89)):
            box(a, x0 + 2 * s + 3, y0 + r * s + 3, s - 6, s - 6, 'none', 12, color[n], 4)
        for i, (_, c, _n) in enumerate(groups):
            box(a, x0 + 2.35 * s + i % 3 * 400, y0 + 30 + i // 3 * 92, 46, 46, c, 10)
    d.art('Cells', page, 0)
    d.ink('Tabelul periodic', GROT, 150, white, 110, 90, 'left')
    d.ink('118 elemente, toate vecine', GROT_TEXT, 50, '#9fb0d6', AW - 110, 190, 'right', 'middle')
    for n, name in enumerate(symbols, 1):
        c, r = spot(n)
        x, y = x0 + c * s, y0 + r * s
        d.ink(str(n), GROT, 30, '#1a2136', x + 14, y + 12, 'left')
        d.ink(name, GROT, 54, '#11182b', x + s / 2, y + 74, v='middle')
    for r, t, n in ((5, '57–71', 57), (6, '89–103', 89)):
        d.ink(t, GROT, 30, color[n], x0 + 2.5 * s, y0 + (r + .5) * s, v='middle', maxw=100)
    for i, (t, _c, _n) in enumerate(groups):
        d.ink(t, GROT_TEXT, 32, white, x0 + 2.35 * s + i % 3 * 400 + 60, y0 + 53 + i // 3 * 92, 'left', 'middle', maxw=324)
    d.save('poster', 'periodic-table', 200)


@design
def punctuation_marks():
    d = Board(POSTER, '#fff4dc')
    ink = '#2b2f3a'
    rows = (('.', 'Punctul', 'Încheie o propoziție care spune ceva.', 'Plouă de trei zile.'), ('?', 'Semnul întrebării', 'Stă după o întrebare.', 'Mai este ciorbă?'), ('!', 'Semnul exclamării', 'Arată bucurie, mirare, poruncă.', 'Ce frumos ninge!'), (',', 'Virgula', 'Desparte cuvinte și părți din propoziție.', 'Am luat mere, pere și nuci.'),
            (':', 'Două puncte', 'Anunță o listă sau vorbele cuiva.', 'Avem trei pisici: Miț, Puf și Ghem.'), (';', 'Punctul și virgula', 'O pauză mai lungă decât virgula.', 'Seara citim; dimineața alergăm.'), ('…', 'Punctele de suspensie', 'Gândul rămâne neterminat.', 'Dacă aș fi știut…'), ('„ ”', 'Ghilimelele', 'Închid între ele vorbele cuiva.', 'Bunica zice: „Mai ia o plăcintă.”'))
    tones = ('#ee6b5f', '#4f8fd0', '#f0a429', '#6fae5c', '#8f74c4', '#e07aa6', '#3f9a93', '#d9803c')

    def page(a):
        for i in range(8):
            x, y = 90 + i % 2 * 802, 450 + i // 2 * 462
            panel(a, x, y, 772, 436, '#ffffff', 46, drop='#ecd9ae')
            box(a, x, y, 220, 436, tones[i], 46)
            box(a, x + 170, y, 50, 436, tones[i])
    d.art('Cards', page, 0)
    d.ink('Semnele de punctuație', BALOO, 190, ink, GX, 110, maxw=1560)
    d.ink('Micile semne care spun cum se citește.', GROT_TEXT, 58, '#6f6a5c', GX, 312)
    for i, (m, n, t, e) in enumerate(rows):
        x, y = 90 + i % 2 * 802, 450 + i // 2 * 462
        d.ink(m, GROT, 300 if len(m) < 3 else 200, '#ffffff', x + 110, y + 218, v='middle', maxw=170)
        d.ink(n, GROT, 52, ink, x + 256, y + 50, 'left', maxw=490)
        d.ink(wrap(t, 23), GROT_TEXT, 42, '#5c6270', x + 256, y + 130, 'left', spacing=.1, maxw=490)
        d.ink(wrap(e, 20), HAND, 58, dark(tones[i], .2), x + 256, y + 400, 'left', 'foot', spacing=-.1, maxw=490)
    d.ink('Citește cu voce tare: semnele se aud.', HAND, 76, ink, GX, 2376, v='middle')
    d.save('poster', 'punctuation-marks', 150)


@design
def figures_of_speech():
    d = Board(POSTER, '#1f2147')
    cream, gold = '#fbf3df', '#f5c664'
    rows = (('Epitetul', 'dă o însușire neașteptată', 'o liniște albastră'), ('Comparația', 'alătură doi termeni, cu „ca”, „precum”, „cât”', 'râde ca un pârâu'), ('Personificarea', 'dă lucrurilor puteri de om', 'vântul bate la ușă și se scuză'), ('Metafora', 'înlocuiește un cuvânt cu altul, fără „ca”', 'luna, felinarul câinilor treji'),
            ('Hiperbola', 'exagerează cu talent', 'am așteptat o mie de ani autobuzul'), ('Antiteza', 'pune față în față două contrarii', 'el, furtună; ea, seară senină'), ('Repetiția', 'spune de mai multe ori, ca să apese', 'departe, departe, tot mai departe'))

    def page(a):
        for _ in range(110):
            disc(a, a.r.uniform(0, GW), a.r.uniform(0, GH), a.r.uniform(1.5, 5), cream, opacity=a.r.uniform(.15, .7))
        disc(a, 1480, 290, 130, gold)
        disc(a, 1430, 260, 116, '#1f2147')
        for i in range(7):
            y = 560 + i * 244
            box(a, 110, y, GW - 220, 222, '#2b2e5e', 40)
            box(a, 110, y, 18, 222, ('#ee6b5f', '#f0a429', '#8fd08a', '#6fb7ef', '#b79cf0', '#f29ac0', gold)[i])
    d.art('Night', page, 0)
    d.ink('Figuri de stil', GLOOCK, 260, cream, 104, 110, 'left', maxw=1240)
    d.ink('cum spui altfel ce a mai fost spus', GARAMOND_IT, 84, gold, 112, 400, 'left')
    for i, (n, t, e) in enumerate(rows):
        y = 560 + i * 244
        d.ink(n, GLOOCK, 80, gold, 170, y + 76, 'left', 'middle', maxw=560)
        d.ink(wrap(t, 30), GROT_TEXT, 38, '#c3c6e8', 170, y + 166, 'left', 'middle', spacing=.02, maxw=620)
        d.ink(wrap(e, 22), GARAMOND_IT, 72, cream, 850, y + 111, 'left', 'middle', spacing=-.1, maxw=760)
    d.ink('Exemplele sunt ale noastre. Scrie și tu unul pentru fiecare.', GROT_TEXT, 50, '#c3c6e8', GX, 2356, v='middle', maxw=1520)
    d.save('poster', 'figures-of-speech', 150)


@design
def roman_numerals():
    d = Board(POSTER, '#efe4d0')
    ink, red, stone = '#3a2f28', '#a8362c', '#d9c8aa'
    signs = (('I', '1'), ('V', '5'), ('X', '10'), ('L', '50'), ('C', '100'), ('D', '500'), ('M', '1000'))

    def page(a):
        # a temple
        poly(a, [(110, 560), (GX, 250), (GW - 110, 560)], stone, '#b9a581', 8)
        poly(a, [(330, 522), (GX, 330), (GW - 330, 522)], '#efe4d0')
        box(a, 90, 560, GW - 180, 70, '#cbb791')
        for i in range(7):
            x = 130 + i * 218
            box(a, x - 10, 630, 206, 40, '#cbb791', 8)
            box(a, x, 670, 186, 640, stone)
            for k in range(4):
                box(a, x + 24 + k * 42, 690, 12, 600, '#c8b48e', 6)
            box(a, x + 8, 790, 170, 380, '#fbf5e8', 18)
            box(a, x - 10, 1300, 206, 40, '#cbb791', 8)
        box(a, 90, 1340, GW - 180, 44, '#cbb791')
        box(a, 60, 1384, GW - 120, 44, stone)
        for i in range(3):
            box(a, 110 + i * 520, 1900, 494, 300, '#fbf5e8', 24)
    d.art('Temple', page, 0)
    d.ink('Cifre romane', ROMAN, 170, red, GX, 90, maxw=1400)
    for i, (r, n) in enumerate(signs):
        x = 130 + i * 218 + 93
        d.ink(r, ROMAN, 170, red, x, 912, v='middle', maxw=150)
        d.ink(n, GROT, 60, ink, x, 1090, v='middle', maxw=150)
    d.ink('Semnul mai mic după cel mare se adună:  VI = 5 + 1 = 6', GROT, 54, ink, GX, 1520, v='middle', maxw=1540)
    d.ink('Semnul mai mic înaintea celui mare se scade:  IV = 5 – 1 = 4', GROT, 54, ink, GX, 1620, v='middle', maxw=1540)
    d.ink('Același semn se repetă de cel mult trei ori:  XXX = 30', GROT, 54, ink, GX, 1720, v='middle', maxw=1540)
    d.ink('Citim anii', GLOOCK, 76, red, GX, 1830, v='middle')
    for i, (r, n, t) in enumerate((('MDCCCLIX', '1859', 'Unirea Principatelor'), ('MCMXVIII', '1918', 'Marea Unire'), ('MMXXVII', '2027', 'anul acesta'))):
        x = 110 + i * 520 + 247
        d.ink(r, ROMAN, 84, red, x, 1974, v='middle', maxw=450)
        d.ink(n, GROT, 70, ink, x, 2070, v='middle')
        d.ink(t, GROT_TEXT, 40, '#7a6a58', x, 2146, v='middle', maxw=450)
    d.ink('Cum îți scrii ziua de naștere?  ____ . ____ . ________', GROT_TEXT, 54, ink, GX, 2326, v='middle', maxw=1540)
    d.save('poster', 'roman-numerals', 150)


@design
def food_plate():
    d = Board(POSTER, '#fdeccb')
    ink, green = '#38423a', '#4f9a52'

    def page(a):
        gingham(a, GW, GH, 110, '#f2b45a', .16)
        box(a, 70, 70, GW - 140, 440, '#fffaf0', 60)
        cx, cy, r = GX, 1300, 660
        disc(a, cx + 10, cy + 26, r + 50, '#000000', opacity=.12)
        disc(a, cx, cy, r + 50, '#ffffff')
        disc(a, cx, cy, r + 6, '#eef1ee')

        def wedge(t0, t1, c):
            poly(a, [(cx, cy)] + [polar(cx, cy, t0 + (t1 - t0) * k / 40, r - 12) for k in range(41)], c, '#ffffff', 16)
        wedge(90, 200, '#8cc56f')
        wedge(200, 270, '#f29a7e')
        wedge(-90, 0, '#e9c176')
        wedge(0, 90, '#b98fd0')
        # broccoli, carrot, tomato
        for x, y, s in ((560, 1500, 1), (800, 1690, .8)):
            box(a, x - 18 * s, y, 36 * s, 80 * s, '#a9d28b', 12)
            for u, v, q in ((-44, -6, 46), (44, -6, 46), (0, -46, 54), (0, 0, 46)):
                disc(a, x + u * s, y + v * s, q * s, '#3f8a45')
        a.path('M420 1270q150 -20 190 20q-40 60 -190 30q-40 -24 0 -50Z', '#f2833c')
        for t in (160, 180, 200):
            a.leaf(412, 1296, t, 70, '#4f9a52', .3, half=False)
        disc(a, 690, 1400, 60, '#e4503f')
        a.path(petal_path(690, 1352, 5, 30, .3), '#3f7a3c')
        # apple, grapes
        disc(a, 600, 960, 74, '#d9402f')
        disc(a, 650, 964, 70, '#e4503f')
        stroke(a, [(628, 900), (640, 850)], '#6b4a30', 9)
        a.leaf(640, 866, -20, 60, '#4f9a52', .5)
        disc(a, 790, 850, 54, '#f6b93c')
        disc(a, 790, 850, 44, '#fbd27a')
        for t in range(0, 360, 60):
            stroke(a, [(790, 850), polar(790, 850, t, 42)], '#f6b93c', 6)
        # bread, pasta of ears
        a.path('M1010 1000q-40 -130 80 -150q40 -40 120 -10q110 10 70 120l-8 110q-4 20 -24 20h-200q-22 0 -24 -22Z', '#c98a4a')
        a.path('M1042 996q-34 -96 64 -112q40 -34 96 -6q80 8 50 84l-8 90h-180Z', '#f6dfb2')
        for k in range(5):
            disc(a, 1330 + k % 3 * 50, 1160 + k // 3 * 50, 24, '#fff6dd', '#c9a05a', 5, ry=17)
        # fish, egg, beans
        at(a, 1180, 1440, lambda: (poly(a, [(90, 0), (170, -56), (170, 56)], '#6fa9c9'), disc(a, 0, 0, 120, '#8cc0db', ry=66), disc(a, -66, -14, 11, '#22313a'), a.path('M-30 -40q30 40 0 80', 'none', '#6fa9c9', 7)), 1, -8)
        disc(a, 980, 1640, 84, '#ffffff', ry=70)
        disc(a, 988, 1636, 36, '#f6b93c')
        for x, y, t in ((1150, 1620, 20), (1220, 1650, -30), (1180, 1700, 60)):
            at(a, x, y, lambda: a.path('M-34 0q0 -28 34 -26t34 26q0 26 -22 22q-12 -12 -24 0q-22 4 -22 -22Z', '#8a3f2e'), 1, t)
        # water
        poly(a, [(1480, 560), (1670, 560), (1646, 800), (1504, 800)], '#ffffff', '#9cc7dc', 8)
        poly(a, [(1488, 640), (1662, 640), (1646, 796), (1504, 796)], '#a9dbf0')
    d.art('Plate', page, 0)
    d.ink('Farfuria sănătoasă', BALOO, 210, green, GX, 120, maxw=1480)
    d.ink('Jumătate din farfurie: legume și fructe. Mai multe legume.', GROT_TEXT, 56, ink, GX, 360, maxw=1480)
    for t, x, y in (('fructe', 690, 1092), ('legume', 590, 1650), ('cereale\nintegrale', 1130, 1170), ('proteine', 1086, 1780)):
        d.ink(t, GROT, 58, '#ffffff' if t != 'cereale\nintegrale' else '#5c4220', x, y, v='middle', spacing=-.04)
    d.ink('apă', GROT, 54, '#3f7f9f', 1575, 720, v='middle')
    for i, (t, c) in enumerate((('mâncăm încet', '#4f9a52'), ('gustăm și ce nu știm', '#d9703c'), ('dulciurile, rar', '#9a6fb8'))):
        x = 90 + i * 530
        d.art('Advice', lambda a, x=x, c=c: box(a, x, 2100, 514, 130, c, 65), 0)
        d.ink(t, GROT, 50, '#ffffff', x + 257, 2165, v='middle', maxw=450)
    d.ink('Și mișcare, în fiecare zi: măcar până la parc și înapoi.', GROT_TEXT, 54, ink, GX, 2340, v='middle', maxw=1500)
    d.save('poster', 'food-plate', 150)


@design
def literary_genres():
    d = Board(POSTER, '#f6efe4')
    ink = '#2e2a2b'
    cols = (('EPIC', 'povestește', '#c4553b', 'Cine vorbește?\nun narator', 'Ce găsim?\nîntâmplări, personaje,\ntimp și loc', 'Specii:\nbasm, schiță, nuvelă,\nroman, baladă'), ('LIRIC', 'simte', '#3f7f8c', 'Cine vorbește?\neul liric', 'Ce găsim?\nsentimente, imagini,\nritm și rimă', 'Specii:\npastel, doină, elegie,\nodă, meditație'), ('DRAMATIC', 'joacă', '#7a5299', 'Cine vorbește?\npersonajele, între ele', 'Ce găsim?\nreplici, acte, scene,\nindicații scenice', 'Specii:\ncomedie, tragedie,\ndramă'))

    def page(a):
        for i, (_, _v, c, *_t) in enumerate(cols):
            x = 90 + i * 534
            box(a, x, 560, 506, 1560, '#ffffff', 50)
            a.path('M%d 610a50 50 0 0 1 50 -50h406a50 50 0 0 1 50 50v530h-506Z' % x, c)
            for k in range(2):
                box(a, x + 50, 1466 + k * 284, 406, 3, light(c, .5))
    d.art('Columns', page, 0)
    d.ink('Genurile literare', GLOOCK, 250, ink, GX, 110, maxw=1540)
    d.ink('trei feluri de a spune o lume', GARAMOND_IT, 90, '#8a6f5c', GX, 390)
    for i, (n, v, c, *t) in enumerate(cols):
        x = 90 + i * 534 + 253
        paint(d, ('open-book', 'quill-and-ink', 'theatre-masks')[i], x, 750, (330, 190, 330)[i], 'middle')
        d.ink(n, GLOOCK, 96, '#ffffff', x, 990, v='middle', maxw=440)
        d.ink(v, GARAMOND_IT, 72, '#ffffff', x, 1078, v='middle')
        for k, s in enumerate(t):
            head, rest = s.split('\n', 1)
            d.ink(head, GROT, 44, c, x, 1228 + k * 280 + (18 if k else 0), v='middle', maxw=440)
            d.ink(rest, GROT_TEXT, 42, ink, x, 1272 + k * 280 + (18 if k else 0), spacing=.1, maxw=440)
    d.ink('Nu știi ce gen e? Întreabă: cine vorbește aici?', GARAMOND_IT, 84, ink, GX, 2256, v='middle', maxw=1500)
    d.save('poster', 'literary-genres', 150)


@design
def units_staircase():
    d = Board(WIDE_A4, '#dff1f6')
    ink, white = '#26384a', '#ffffff'
    steps = (('km', 'kilometrul', '1 000 m'), ('hm', 'hectometrul', '100 m'), ('dam', 'decametrul', '10 m'), ('m', 'metrul', '1 m'), ('dm', 'decimetrul', '0,1 m'), ('cm', 'centimetrul', '0,01 m'), ('mm', 'milimetrul', '0,001 m'))
    tones = ('#ee6b5f', '#f2975a', '#f0b429', '#6fae5c', '#3fa79a', '#4f8fd0', '#8f74c4')

    def page(a):
        cloud(a, 1960, 520, 120, white)
        cloud(a, 1360, 430, 70, white)
        for i in range(7):
            x, y = 110 + i * 303, 420 + i * 120
            box(a, x, y, 303, 1450 - y, tones[i])
            box(a, x, y, 303, 20, light(tones[i], .4))
        box(a, 0, 1450, AW, 210, '#a9cf8c')
        for i in range(6):
            x, y = 110 + (i + 1) * 303, 420 + i * 120
            a.path('M%d %dq90 -60 130 40' % (x - 60, y - 36), 'none', ink, 9)
            poly(a, [(x + 92, y - 6), (x + 54, y - 2), (x + 80, y - 38)], ink)
    d.art('Stairs', page, 0)
    d.ink('Scara unităților de lungime', BALOO, 150, ink, 860, 90, 'left', maxw=1370)
    for i, (s, n, v) in enumerate(steps):
        x, y = 110 + i * 303 + 151, 420 + i * 120
        d.ink(s, BALOO, 130, white, x, y + 110, v='middle')
        d.ink(n, GROT, 42, white, x, y + 206, v='middle', maxw=280)
        d.ink(v, GROT_TEXT, 42, white, x, y + 266, v='middle', maxw=280)
        if i < 6:
            d.ink('× 10', GROT, 44, ink, 110 + (i + 1) * 303 + 66, y - 84, v='middle')
    d.ink('Cobor o treaptă: înmulțesc cu 10.    Urc o treaptă: împart la 10.', GROT, 60, ink, AX, 1552, v='middle', maxw=2100)
    d.save('poster', 'units-staircase', 200)


# ---- the faculty of education ----

@design
def practice_journal():
    d = Board(PAGE_A4, '#ffffff')
    ink, green, line, pale = '#26332e', '#2e7561', '#cfdcd6', '#eef6f2'

    def page(a):
        box(a, 0, 0, PW, 330, green)
        for i, (y, h) in enumerate(((640, 420), (1100, 300), (1440, 300), (1780, 380))):
            box(a, 110, y, PW - 220, h, pale if i % 2 == 0 else '#ffffff', 26, line, 3)
            for k in range(int((h - 110) // 62)):
                box(a, 150, y + 150 + k * 62, PW - 300, 2, line)
        for i in range(5):
            disc(a, 1160 + i * 84, 1854, 27, '#ffffff', green, 5)
    d.art('Page', page, 0)
    d.ink('Jurnal de practică', GLOOCK, 140, '#ffffff', 106, 70, 'left', maxw=1300)
    d.ink('o pagină pentru fiecare zi la grupă sau la clasă', GARAMOND_IT, 54, '#d3e8df', 110, 236, 'left')
    field(d, 'Data', 110, 450, 420, ink, line)
    field(d, 'Grupa / clasa', 580, 450, 480, ink, line)
    field(d, 'Ziua nr.', 1110, 450, 434, ink, line)
    field(d, 'Mentor', 110, 560, 690, ink, line)
    field(d, 'Activitatea', 850, 560, 694, ink, line)
    for y, t in ((640, 'Ce am văzut'), (1100, 'Ce am făcut eu'), (1440, 'Ce m-a surprins la copii'), (1780, 'Ce fac altfel mâine')):
        d.ink(t, GROT, 48, green, 150, y + 74, 'left', 'middle')
    d.ink('cum mă simt', GROT_TEXT, 36, ink, 1106, 1854, 'right', 'middle')
    d.ink('Numele copiilor nu apar aici. Scriem „o fetiță”, „un băiat de la masa din colț”.', GROT_TEXT, 36, '#6d7d76', PX, 2240, v='middle', maxw=1434)
    d.save('document', 'practice-journal', 200)


@design
def citation_guide():
    d = Board(POSTER, '#f7f4ee')
    ink, blue, orange, white = '#20263a', '#2f4bb0', '#e8743b', '#ffffff'
    rows = (('Carte', 'Popescu, A. (2021). |Titlul cărții|. Editura Exemplu.', '(Popescu, 2021)'), ('Articol în revistă', 'Ionescu, M., & Pop, D. (2022). Titlul articolului.\n|Titlul Revistei, 12|(3), 45–60.', '(Ionescu & Pop, 2022)'),
            ('Capitol în volum', 'Marin, E. (2020). Titlul capitolului. În R. Dobre (Ed.),\n|Titlul volumului| (pp. 71–98). Editura Exemplu.', '(Marin, 2020)'), ('Pagină de internet', 'Luca, S. (2024, 5 martie). |Titlul paginii|. Numele site-ului.\nhttps://www.exemplu.ro/pagina', '(Luca, 2024)'))

    def page(a):
        box(a, 0, 0, GW, 560, blue)
        for x, y in ((1330, 90), (1530, 90)):
            a.path('M%d %dh150v130q0 110 -130 130v-60q56 -14 60 -70h-80Z' % (x, y), '#4b67cf')
        for i in range(4):
            y = 640 + i * 318
            box(a, 100, y, GW - 200, 290, white, 34, '#dcd7ca', 3)
            box(a, 100, y, 22, 290, orange)
        box(a, 100, 1930, GW - 200, 290, '#e4e9fb', 34)
    d.art('Page', page, 0)
    d.ink('Cum citez corect', GLOOCK, 220, white, 104, 110, 'left', maxw=1190)
    d.ink('stilul APA, ediția a 7-a, pe scurt', GROT_TEXT, 66, '#cfd9fb', 110, 400, 'left')
    for i, (k, t, c) in enumerate(rows):
        y = 640 + i * 318
        d.ink(k, GROT, 50, orange, 166, y + 62, 'left', 'middle')
        d.ink(c, GROT, 42, blue, GW - 140, y + 62, 'right', 'middle')
        for j, words in enumerate(t.split('\n')):
            x = 166
            for k, part in enumerate(words.split('|')):
                if part:
                    based(d, part.strip(), GARAMOND_IT if k % 2 else GARAMOND, 56, ink, x + (13 if part[0] == ' ' else 0), y + 172 + j * 68)
                    layer = d.image.get_layers()[0]
                    x = layer.get_offsets()[1] + layer.get_width() + (13 if part[-1] == ' ' else 0)
    for i, t in enumerate(('Citat exact: adaugi pagina, (Popescu, 2021, p. 45).', 'Trei sau mai mulți autori: primul nume și „et al.”, (Marin et al., 2023).', 'Titlul cărții și al revistei se scriu cu litere cursive, la fel și volumul.')):
        d.ink(t, GROT_TEXT, 46, ink, 160, 1994 + i * 82, 'left', 'middle', maxw=1430)
    d.ink('Dacă ai luat ideea de la cineva, spune de la cine. Atât.', GARAMOND_IT, 72, blue, GX, 2326, v='middle', maxw=1540)
    d.save('poster', 'citation-guide', 150)


@design
def thesis_plan():
    d = Board(PAGE_A4, '#fdf8f0')
    ink, plum, amber, line = '#2f2433', '#5d3a78', '#e9a23b', '#ddd0e4'
    steps = (('octombrie', 'Aleg tema și coordonatorul', 'o întrebare, nu un titlu frumos'), ('noiembrie', 'Citesc și fac fișe', '20 de surse, notate de la început'), ('decembrie', 'Scriu cadrul teoretic', 'primul capitol, prost, dar scris'), ('ianuarie', 'Pregătesc instrumentele', 'chestionar, grilă, acorduri'), ('februarie – martie', 'Merg pe teren', 'la grupă, cu jurnalul la mine'), ('aprilie', 'Prelucrez datele', 'tabele, grafice, ce înseamnă'), ('mai', 'Scriu rezultatele și concluziile', 'apoi introducerea, la urmă'), ('iunie', 'Corectez, tipăresc, predau', 'cu trei zile înainte, nu cu trei ore'))

    def page(a):
        box(a, 0, 0, PW, 420, plum)
        disc(a, 1480, 80, 300, '#6f4a8c')
        box(a, 216, 520, 8, 1560, line)
        for i in range(8):
            y = 556 + i * 206
            disc(a, 220, y + 60, 46, plum if i % 2 else amber)
            box(a, 320, y - 30, 1224, 184, '#ffffff', 26, line, 3)
            tick(a, 1440, y + 34, 56, plum)
    d.art('Page', page, 0)
    d.ink('Licența, pas cu pas', GLOOCK, 150, '#ffffff', 106, 90, 'left', maxw=1400)
    d.ink('din octombrie până în iunie, câte puțin în fiecare săptămână', GARAMOND_IT, 56, '#e4d6ee', 110, 280, 'left', maxw=1400)
    for i, (m, t, s) in enumerate(steps):
        y = 556 + i * 206
        d.ink(str(i + 1), GROT, 50, '#ffffff', 220, y + 60, v='middle')
        d.ink(m, GROT, 34, '#b3761a', 360, y + 10, 'left', 'middle')
        d.ink(t, GROT, 50, ink, 360, y + 64, 'left', 'middle', maxw=1040)
        d.ink(s, GROT_TEXT, 38, '#786a80', 360, y + 120, 'left', 'middle', maxw=1040)
    d.ink('Cea mai bună lucrare este cea terminată.', GARAMOND_IT, 62, plum, PX, 2240, v='middle')
    d.save('document', 'thesis-plan', 200)


@design
def learning_cycle():
    d = Board(POSTER, '#fbf6ec')
    ink, white = '#2b3040', '#ffffff'
    parts_ = (('Trăiesc', 'experiența concretă', 'Facem ceva, cu mâinile\nși cu toate simțurile.', '#e8745a'), ('Mă uit înapoi', 'observarea reflexivă', 'Ce s-a întâmplat?\nCe am simțit?', '#e9a93b'), ('Înțeleg', 'conceptualizarea abstractă', 'Ce regulă se ascunde\nîn spate?', '#3f9a8b'), ('Încerc altfel', 'experimentarea activă', 'Unde mai pot folosi\nce am aflat?', '#4f74c4'))

    def page(a):
        cx, cy, r = GX, 1290, 470
        for i, (_, _n, _t, c) in enumerate(parts_):
            t0, t1 = -90 + i * 90 - 32, -90 + i * 90 + 42
            p = [polar(cx, cy, t0 + (t1 - t0) * k / 20, r + 80) for k in range(21)] + [polar(cx, cy, t1 + 13, r)] + [polar(cx, cy, t1 - (t1 - t0) * k / 20, r - 80) for k in range(21)] + [polar(cx, cy, t0 + 13, r)]
            poly(a, p, c)
        disc(a, cx, cy, 300, white)
    d.art('Circle', page, 0)
    paint(d, 'light-bulb', GX, 1290, 210, 'middle')
    d.ink('Cum învață oamenii', GLOOCK, 210, ink, GX, 120, maxw=1540)
    d.ink('ciclul învățării prin experiență, după David Kolb', GARAMOND_IT, 74, '#7a7466', GX, 360, maxw=1500)
    for i, (_, _n, _t, _c) in enumerate(parts_):
        x, y = polar(GX, 1290, -90 + i * 90 + 5, 470)
        d.ink(str(i + 1), GLOOCK, 120, white, x, y, v='middle')
    for (n, k, t, c), (x, y, al) in zip(parts_, ((GX, 520, 'center'), (1660, 1760, 'right'), (GX, 1880, 'center'), (94, 1760, 'left'))):
        d.ink(n, GLOOCK, 76, dark(c, .12), x, y, al, maxw=520)
        d.ink(k, GROT, 38, ink, x, y + 102, al, maxw=560)
        if al != 'center':
            d.ink(t, GROT_TEXT, 40, '#5c6070', x, y + 156, al, spacing=.06, maxw=560)
        else:
            d.ink(t.replace('\n', ' '), GROT_TEXT, 40, '#5c6070', x, y + 156, al, maxw=900)
    d.art('Foot', lambda a: box(a, 90, 2170, GW - 180, 210, '#eee5d2', 40), 0)
    d.ink('La clasă: poți intra în cerc din orice punct, dar treci prin toate patru.\nCopilul care „se joacă” e deja la pasul unu.', GROT_TEXT, 46, ink, GX, 2275, v='middle', spacing=.16, maxw=1480)
    d.save('poster', 'learning-cycle', 150)


@design
def portfolio_cover():
    d = Board(PAGE_A4, '#f9d9c6')
    ink, teal, coral, cream = '#2c3440', '#1f6f78', '#e5644a', '#fffaf1'

    def page(a):
        for x, y, r, c in ((1500, 260, 420, '#f6b99a'), (160, 2100, 520, teal), (1560, 2180, 330, coral)):
            disc(a, x, y, r, c)
        shade(a, 210, 330, 1234, 1560, 40, 24, .18)
        box(a, 210, 330, 1234, 1560, cream, 40)
        frame_of(a, 244, 364, 1166, 1492, coral, 4, 20)
    d.art('Cover', page, 0)
    paint(d, 'books-autumn', PX, 850, 420, 'foot')
    d.ink('Portofoliu', SURF, 250, teal, PX, 920, maxw=1060)
    d.ink('DE PRACTICĂ PEDAGOGICĂ', GROT, 50, coral, PX, 1220, letters=.06, maxw=1060)
    d.ink('Studentă:  Oana Crăciun', GLOOCK, 62, ink, PX, 1400, maxw=1060)
    d.ink('anul II, grupa 4, Pedagogia învățământului\nprimar și preșcolar', GROT_TEXT, 42, ink, PX, 1500, spacing=.14, maxw=1060)
    d.ink('Mentor:  prof. Viorica Deac, Grădinița „Licurici”', GROT_TEXT, 42, ink, PX, 1680, maxw=1060)
    d.ink('semestrul al II-lea, 2027', GARAMOND_IT, 54, coral, PX, 1760)
    d.save('document', 'portfolio-cover', 200)


@design
def student_clubs_fair():
    d = Board(POSTER, '#6c47e0')
    yellow, ink, white, mint = '#ffdd4a', '#20123f', '#ffffff', '#8ff0cf'
    stalls = ('teatru', 'robotică', 'drumeții', 'dezbateri', 'cor', 'șah', 'voluntariat', 'foto')

    def page(a):
        sunrays(a, GX, 1180, 20, 100, 2200, '#7a57ea', .5)
        for k, (x, c) in enumerate(((110, '#ff7a59'), (900, mint))):
            for j in range(2):
                y = 1020 + j * 500
                col = (('#ff7a59', yellow), (mint, '#ff9fd0'))[k][j]
                box(a, x + 30, y + 120, 684, 320, white)
                box(a, x + 10, y + 300, 724, 150, col, 16)
                for i in range(8):
                    a.path('M%.1f %.1fh%.1fv90a%.1f %.1f 0 0 1 %.1f 0Z' % (x + i * 93, y, 93, 46.5, 46.5, -93), col if i % 2 == 0 else white)
                box(a, x + 30, y + 80, 12, 250, ink)
                box(a, x + 702, y + 80, 12, 250, ink)
        box(a, 0, 1990, GW, 500, ink)
    d.art('Stalls', page, 0)
    for k, n in enumerate(('theatre-masks', 'little-robot', 'backpack', 'microphone', 'music-notes', 'chess-knight', 'watering-can', 'old-camera')):
        x, y = 110 + (k // 2 % 2) * 790 + 200 + k % 2 * 344, 1020 + k // 4 * 500
        loaded = d._open('paint/' + n)
        w = min(190, 190 * loaded.get_width() / loaded.get_height())
        loaded.delete()
        paint(d, n, x, y + 306, w, 'foot')
        d.ink(stalls[k], GROT, 52, ink, x, y + 376, v='middle', maxw=330)
    d.ink('TÂRGUL', ANTON, 330, yellow, 100, 120, 'left', fit=900)
    d.ink('cluburilor studențești', GROT, 150, white, 104, d.last[3] + 50, 'left', maxw=1550)
    d.ink('Ai 20 de ani și o seară liberă. Hai să-i găsim o ocupație.', GROT_TEXT, 58, mint, 110, d.last[3] + 44, 'left', maxw=1540)
    d.ink('Miercuri, 6 octombrie, 12 – 18', GROT, 112, yellow, GX, 2080, maxw=1540)
    d.ink('Curtea Universității din Văleni  ·  primii 100 primesc gogoși', GROT_TEXT, 56, white, GX, 2250, maxw=1540)
    d.save('poster', 'student-clubs-fair', 150)
