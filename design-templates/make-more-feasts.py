# More for feasts: weddings, birthdays, Easter and Christmas, tables, and babies. make-more-templates.py reads this file after the
# older ones, whose helpers it uses.
"""exports: the designs marked with @design, and firs(), sparks()
used_by: make-more-templates.py
related: farmyard.py paints the lantern, the eggs, the tree and the animals of the sea
rules:   the words are Romanian. Names, places and telephone numbers are invented. firefly-wedding, seating-fireflies and table-firefly
         belong together
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | templates for every category | created
"""

FW, FH = CARD
FX = FW / 2


def firs(a, w, foot, tall, color, n=12, vary=.5):
    """The outline of a forest, from the left to the right edge"""
    box(a, 0, foot - 4, w, a.h - foot + 8, color)
    for i in range(n):
        x, t = (i + .5) * w / n + a.r.uniform(-.3, .3) * w / n, tall * a.r.uniform(1 - vary, 1)
        for k in range(5):
            v, r = foot - t * (k / 5.6), t * (.2 - .034 * k)
            poly(a, [(x - r, v), (x, v - t * .34), (x + r, v)], color)


def sparks(a, n, x, y, w, h, color='#ffd97a', r=(3, 7)):
    for _ in range(n):
        u, v, s = a.r.uniform(x, x + w), a.r.uniform(y, y + h), a.r.uniform(*r)
        glow(a, u, v, s * 7, color, .55)
        disc(a, u, v, s, '#fff6d4')


# ---- weddings ----

@design
def passport_wedding():
    d = Board(CARD, '#1f2f4f')
    gold, navy = '#dcb974', '#1f2f4f'

    def cover(a):
        for i in range(70):
            a.path('M0 %dH%d' % (i * 30 + 8, FW), 'none', '#ffffff', 1.4, .035)
        frame_of(a, 70, 70, FW - 140, FH - 140, gold, 5, 50)
        for r in (330, 312):
            disc(a, FX, 1030, r, 'none', gold, 5 if r > 320 else 2)
        for k in (.34, .7):
            disc(a, FX, 1030, 312 * k, 'none', gold, 3.5, ry=312)
        a.path('M%d 1030H%d' % (FX - 312, FX + 312), 'none', gold, 3.5)
        for v in (-150, 150):
            a.path('M%d %dH%d' % (FX - 272, 1030 + v, FX + 272), 'none', gold, 3.5)
        disc(a, FX, 1030, 128, navy)
        a.path(heart_path(FX, 1030, 92), gold)
        laurel(a, FX, 1030, 400, gold, 15, 100, 200, .2)
        a.mirrored(lambda: laurel(a, FX, 1030, 400, gold, 15, 100, 200, .2))
        box(a, FX - 70, 1856, 140, 92, 'none', 14, gold, 6)
        disc(a, FX, 1902, 24, 'none', gold, 6)
        for s in (-1, 1):
            a.path('M%d 1902h%d' % (FX + s * 24, s * 46), 'none', gold, 6)
    d.art('Cover', cover, 0)
    d.ink('INVITAȚIE DE NUNTĂ', SANS, 50, gold, FX, 170, letters=.34)
    d.ink('PAȘAPORT', ROMAN, 190, gold, FX, 290, letters=.06, maxw=1120)
    d.ink('spre cea mai frumoasă călătorie', GARAMOND_IT, 72, gold, FX, 520)
    d.ink('Ilinca & Radu', GLOOCK, 136, gold, FX, 1500, maxw=1160)
    d.ink('SÂMBĂTĂ, 21 AUGUST 2027  ·  ORA 16', SANS, 46, gold, FX, 1680, letters=.14, maxw=1180)
    d.ink('Îmbarcare: Conacul din Deal, Sighișoara', GARAMOND_IT, 62, gold, FX, 1758, maxw=1180)
    d.save('card', 'passport-wedding', 300)


@design
def firefly_wedding():
    d = Board(CARD, '#16302c')
    cream, gold = '#fdf3d9', '#f3cf7f'

    def night(a):
        box(a, 0, 0, FW, FH, gradient(a, ('#0f2230', '#1b3d3a', '#2f5a48')))
        firs(a, FW, 1690, 760, '#1d413b', 11)
        firs(a, FW, 1860, 640, '#143029', 9)
        firs(a, FW, 2010, 430, '#0c211d', 12)
    d.art('Forest', night, 0)
    d.art('Lights', lambda a: (light_chain(a, -20, 90, 760, 120, 150, 9, ('#ffe3a0',), '#5d6f5c', 15, 4), light_chain(a, 740, 120, 1520, 70, 170, 9, ('#ffe3a0',), '#5d6f5c', 15, 4)), 0)
    d.art('Fireflies', lambda a: sparks(a, 40, 60, 1400, FW - 120, 620), 0)
    paint(d, 'firefly-lantern', FX, 2090, 700, 'foot')
    d.ink('SUB STELE, ÎN PĂDURE', SANS, 46, gold, FX, 390, letters=.3)
    d.ink('Ioana', VIBES, 250, cream, 560, 480)
    d.ink('și', GARAMOND_IT, 96, gold, FX + 20, 745)
    d.ink('Mircea', VIBES, 250, cream, 950, 800)
    d.ink('se căsătoresc sâmbătă, 3 iulie 2027, la ora 18', GARAMOND, 66, cream, FX, 1110, maxw=1240)
    d.ink('Poiana de la Cabana Ursului, Bran', GARAMOND_IT, 62, gold, FX, 1204, maxw=1240)
    d.ink('Luați un pulover. Licuricii îi aducem noi.', GARAMOND_IT, 52, cream, FX, 1296, maxw=1240)
    d.save('card', 'firefly-wedding', 300)


@design
def letter_wedding():
    d = Board(CARD, '#d9dfce')
    ink, sage, wine = '#3b4034', '#6d7d5c', '#a3262e'
    d.art('Paper', lambda a: [a.path('M%d 0V%d' % (i * 50, FH), 'none', '#ffffff', 2, .28) for i in range(31)] and None, 0)
    for s in (-1, 1):
        paint(d, 'eucalyptus-branch', FX + s * 560, 1180, 560, 'middle', flip=s > 0, turn=-s * 60)
    d.art('Card', lambda a: (shade(a, 210, 150, FW - 420, 1400, 8), box(a, 210, 150, FW - 420, 1400, '#fffdf7', 8), frame_of(a, 244, 184, FW - 488, 1332, '#c8b37c', 3)), 0)
    paint(d, 'sealed-envelope', FX, 2070, 1240, 'foot')
    d.ink('M  ·  Ș', ROMAN, 70, sage, FX, 226)
    d.ink('Cu bucurie vă scriem', GARAMOND_IT, 60, ink, FX, 330)
    d.ink('Maria', GLOOCK, 170, ink, FX, 424)
    d.ink('și Ștefan', GLOOCK, 170, ink, FX, 600, maxw=940)
    d.ink('se căsătoresc', GARAMOND_IT, 66, sage, FX, 812)
    d.ink('5 IUNIE 2027', SANS, 58, wine, FX, 908, letters=.24)
    d.ink('Biserica Sf. Nicolae, ora 15\nGrădina Conacului, ora 18', GARAMOND, 50, ink, FX, 996, spacing=.0, maxw=900)
    d.save('card', 'letter-wedding', 300)


@design
def ask_godparents():
    d = Board(CARD, '#fbf4ea')
    ink, rose, gold = '#4a3634', '#b6606a', '#c19a52'
    spread(d, 'paper-blush', 70)
    d.art('Edge', lambda a: (frame_of(a, 76, 76, FW - 152, FH - 152, gold, 4), [a.path(petal_path(x, y, 4, 30, .36, 45), gold) for x in (76, FW - 76) for y in (76, FH - 76)]), 0)

    def candles(a):
        for s in (-1, 1):
            x = FX + s * 118
            glow(a, x, 850, 250, '#ffd98a', .6)
            a.candle(x, 1740, 92, 860, '#fffaf0', '#f2b34a', True)
            for i in range(9):
                box(a, x - 46, 1010 + i * 62, 92, 7, '#eadcc2', 3)
    d.art('Candles', candles, 0)
    for x, y, w, n in ((470, 1650, 430, 'green-branch'), (1030, 1650, 430, 'green-branch')):
        paint(d, n, x, y, w, 'middle', flip=x > FX)
    for n, x, y, w in (('one-cream-rose', 560, 1690, 330), ('one-rose', 940, 1690, 330), ('one-white-rose', FX, 1740, 360), ('one-blossom', 720, 1560, 130), ('babys-breath', 1070, 1560, 180)):
        paint(d, n, x, y, w, 'middle')
    d.ink('DRAGII NOȘTRI', SANS, 48, gold, FX, 190, letters=.32)
    d.ink('Vreți să ne', VIBES, 190, ink, FX, 280)
    d.ink('fiți nași?', VIBES, 250, rose, FX, 480)
    d.ink('Ne trebuie doi oameni care știu deja cum se face.', GARAMOND_IT, 60, ink, FX, 1930, v='middle', maxw=1220)
    d.save('card', 'ask-godparents', 300)


@design
def wedding_reply():
    d = Board(WIDE_CARD, '#fffdf8')
    w, h = WIDE_CARD
    ink, green, gold = '#39423a', '#5c7459', '#c09a55'
    d.art('Side', lambda a: (box(a, 0, 0, 640, h, '#e3eadb'), frame_of(a, 46, 46, w - 92, h - 92, gold, 3)), 0)
    paint(d, 'leaf-wreath', 320, 560, 540, 'middle')
    d.ink('I & R', ROMAN, 96, green, 320, 560, v='middle')
    d.ink('21 august\n2027', GARAMOND_IT, 74, ink, 320, 960, spacing=-.02)
    d.ink('Răspundeți până la 1 iulie', SANS, 36, green, 320, 1190, letters=.04, maxw=500)
    d.ink('Veniți?', GLOOCK, 170, ink, 740, 150, 'left')

    def boxes(a):
        for y, n in ((540, 1), (540, 2), (960, 0), (960, 1), (960, 2)):
            x = (760, 1180, 1600)[n] if y == 960 else (760, 1180)[n - 1]
            box(a, x, y, 58, 58, '#ffffff', 10, green, 5)
    d.art('Boxes', boxes, 0)
    field(d, 'Numele', 740, 470, 1240, ink, gold, GARAMOND, 62)
    d.ink('Da, cu drag', GARAMOND, 60, ink, 845, 570, 'left', 'middle')
    d.ink('Nu, din păcate', GARAMOND, 60, ink, 1265, 570, 'left', 'middle')
    field(d, 'Câte persoane', 740, 740, 560, ink, gold, GARAMOND, 62)
    field(d, 'din care copii', 1360, 740, 620, ink, gold, GARAMOND, 62)
    d.ink('Ce mâncați?', GLOOCK, 66, green, 740, 840, 'left')
    for x, t in ((845, 'Carne'), (1265, 'Pește'), (1685, 'De post')):
        d.ink(t, GARAMOND, 60, ink, x, 990, 'left', 'middle')
    field(d, 'La ce melodie dansați sigur?', 740, 1160, 1240, ink, gold, GARAMOND, 62)
    d.ink('0700 000 021  ·  nunta@exemplu.ro', SANS, 42, green, 740, 1290, 'left')
    d.save('card', 'wedding-reply', 300)


# ---- feasts of the year and of a life ----

@design
def red_eggs_easter():
    d = Board(CARD, '#fbf3e4')
    red, ink = '#b3202c', '#45281f'

    def cloth_(a):
        for y in (70, FH - 70 - 17 * 11):
            stitches(a, 30, y, 11, 131, 17, lambda c, r: (red if (abs((c % 22) - 11) + abs(r - 8)) in (8, 7, 2, 1, 0) or ((c % 22) in (0, 1, 21) and 6 < r < 10) else ink if (abs((c % 22) - 11) + abs(r - 8)) == 5 else None))
    d.art('Stitches', cloth_, 0)
    d.ink('Hristos\na înviat!', GLOOCK, 250, red, FX, 350, spacing=-.08, maxw=1240)
    d.ink('Lumină în casă, pace în suflet\nși cozonacul crescut cât casa.', GARAMOND_IT, 78, ink, FX, d.last[3] + 64, spacing=-.02)
    paint(d, 'red-eggs', FX, 1820, 800, 'foot')
    d.save('card', 'red-eggs-easter', 300)


@design
def christmas_window():
    d = Board(CARD, '#8f2230')
    cream, gold, night_ = '#fff6e6', '#e7bd6c', '#27406a'

    def window(a):
        for i in range(0, 50):
            for j in range(0, 70):
                if (i + j) % 2 == 0:
                    disc(a, i * 31, j * 31, 3, '#ffffff', opacity=.1)
        p = arch(230, 180, FW - 460, 1500)
        a.path(arch(200, 150, FW - 400, 1560), cream)
        a.path(p, gradient(a, ('#1d3157', night_, '#6f88b4')))

        def out():
            for _ in range(90):
                disc(a, a.r.uniform(230, FW - 230), a.r.uniform(200, 1600), a.r.uniform(3, 9), '#ffffff', opacity=a.r.uniform(.5, 1))
            disc(a, 1000, 470, 80, '#fff2c8')
            hills(a, 1340, 70, '#c9d6ea', 4, 1700)
            for x, s in ((330, 120), (520, 90), (1120, 130)):
                house(a, x, 1420, s * 1.2, s, '#7c5a4a', '#4a3a3c', '#ffd98a', '#ffffff')
            hills(a, 1430, 60, '#f4f7fb', 3, 1700, 1.4)
        clipped(a, p, out)
        box(a, FX - 9, 180, 18, 1500, cream)
        box(a, 230, 800, FW - 460, 18, cream)
        box(a, 130, 1680, FW - 260, 70, cream, 14)
        box(a, 130, 1738, FW - 260, 16, '#dccbb0', 8)
    d.art('Window', window, 0)
    paint(d, 'christmas-tree', 1060, 1700, 640, 'foot')
    paint(d, 'mug-heart', 420, 1690, 230, 'foot')
    d.ink('Crăciun fericit!', VIBES, 200, cream, FX, 1775, maxw=1260)
    d.ink('Familia Ardeleanu', SANS, 42, gold, FX, 2030, letters=.2)
    d.save('card', 'christmas-window', 300)


@design
def love_coupons():
    d = Board(PAGE_A4, '#fff4f1')
    colors = (('#e8707a', '#fff4ee'), ('#f7c9c4', '#8c2f3d'), ('#8c2f3d', '#ffe3da'), ('#fbe0c4', '#8c2f3d'), ('#f2978f', '#fff4ee'), ('#d9a5b5', '#4f1f2c'))
    rows = (('O oră', 'de masaj la spate,\nfără întrebări'), ('Mic dejun', 'la pat, cu firimituri\npermise'), ('Un film', 'ales de tine.\nChiar și acela.'), ('Vase spălate', 'de mine, o săptămână\nîntreagă'), ('O plimbare', 'fără telefoane,\ncu înghețată'), ('Am greșit', 'îți dau dreptate\no dată, pe loc'))

    def page(a):
        for i, (c, k) in enumerate(colors):
            x, y = 90 + i % 2 * 752, 480 + i // 2 * 590
            a.path(notched(x, y, 722, 540, 46), c)
            a.path(notched(x + 22, y + 22, 678, 496, 42), 'none', k, 3, dash='14 12')
            a.path(heart_path(x + 361, y + 96, 40), k)
    d.art('Coupons', page, 0)
    d.ink('Bonuri de dragoste', GLOOCK, 150, '#8c2f3d', PX, 130, maxw=1400)
    d.ink('se taie, se dăruiesc, se folosesc oricând', GARAMOND_IT, 66, '#8c2f3d', PX, 320)
    for i, ((c, k), (t, s)) in enumerate(zip(colors, rows)):
        x, y = 90 + i % 2 * 752 + 361, 480 + i // 2 * 590
        d.ink('BUN PENTRU', SANS, 34, k, x, y + 160, letters=.26)
        d.ink(t, GLOOCK, 92, k, x, y + 216, maxw=600)
        d.ink(s, GARAMOND_IT, 58, k, x, y + 336, spacing=-.04, maxw=600)
    d.save('document', 'love-coupons', 200)


@design
def silver_wedding():
    d = Board(CARD, '#eef0f2')
    ink, silver = '#3a4350', ('#77828f', '#dfe5ea', '#98a3af', '#ffffff', '#a9b3be', '#77828f')

    def page(a):
        g = gradient(a, silver, 24)
        frame_of(a, 80, 80, FW - 160, FH - 160, g, 10)
        frame_of(a, 108, 108, FW - 216, FH - 216, '#a9b3be', 2)
        for k in (0, 1):
            disc(a, FX - 92 + k * 184, 360, 130, 'none', g, 22)
        disc(a, FX - 92, 218, 17, '#ffffff', '#a9b3be', 4)
    d.art('Rings', page, 0)
    paint(d, 'white-roses-corner', 330, 50, 560)
    paint(d, 'white-roses-side', 1330, 2030, 300, 'foot')
    d.ink('25', BODONI, 640, '#8a95a2', FX, 560, letters=-.02)
    d.ink('DE ANI ÎMPREUNĂ', SANS, 58, ink, FX, 1120, letters=.3)
    d.ink('Lidia și Cornel', VIBES, 200, ink, FX, 1220, maxw=1200)
    d.ink('vă invită la nunta lor de argint', GARAMOND_IT, 70, ink, FX, 1450)
    d.ink('Sâmbătă, 11 septembrie 2027, ora 19\nRestaurantul Casa Veche, Iași', GARAMOND, 62, ink, FX, 1560, spacing=.06)
    d.save('card', 'silver-wedding', 300)


@design
def gone_fishing():
    d = Board(CARD, '#cfe6e2')
    ink, teal, orange = '#1f4548', '#3f8f92', '#e9793c'

    def lake(a):
        box(a, 0, 0, FW, FH, gradient(a, ('#fbe3b8', '#f9d2a0', '#cfe6e2')))
        disc(a, 420, 1010, 190, '#fff4d6')
        peaks(a, [(160, 960, 420), (1010, 900, 480), (1420, 980, 360), (600, 1030, 380)], 1260, '#8fbab2')
        firs(a, FW, 1260, 210, '#4f8a80', 20)
        box(a, 0, 1250, FW, FH - 1250, teal)
        for i in range(26):
            y = 1290 + i * 31
            x = a.r.uniform(0, FW - 300)
            box(a, x, y, a.r.uniform(120, 380), 7, '#ffffff', 4, opacity=.28)
    d.art('Lake', lake, 0)
    paint(d, 'fishing-rod', 1020, 960, 760)
    d.ink('La pensie!', SURF, 250, orange, FX, 150, maxw=1260)
    d.ink('Gata cu ședințele.\nÎncepe sezonul.', GLOOCK, 92, ink, FX, d.last[3] + 44, spacing=-.02)
    d.art('Board', lambda a: (shade(a, 130, 1560, FW - 260, 410, 30), box(a, 130, 1560, FW - 260, 410, '#fff8ea', 30)), 0)
    d.ink('Nelu închide laptopul după 41 de ani', GLOOCK, 66, ink, FX, 1615, maxw=1120)
    d.ink('Vineri, 25 iunie 2027, ora 18\nCabana de la lac, Snagov', GARAMOND, 66, ink, FX, 1720, spacing=.02)
    d.ink('Aduceți povești. Peștele e din comerț.', GARAMOND_IT, 54, teal, FX, 1890)
    d.save('card', 'gone-fishing', 300)


@design
def under_the_sea():
    d = Board(CARD, '#3fa3c8')
    white, yellow, navy = '#ffffff', '#ffe07a', '#17486b'

    def sea(a):
        box(a, 0, 0, FW, FH, gradient(a, ('#8fdcea', '#48acd0', '#1f6f9f')))
        for i in range(6):
            x = 120 + i * 270
            poly(a, [(x, -20), (x + 120, -20), (x + 40 - i * 40, 1700), (x - 190 - i * 40, 1700)], '#ffffff', opacity=.07)
        for _ in range(34):
            disc(a, a.r.uniform(40, FW - 40), a.r.uniform(80, 1900), a.r.uniform(8, 30), 'none', '#ffffff', 4, opacity=.45)
        hills(a, 1880, 70, '#f6dfa6', 4, FH)
        for x, c in ((110, '#ee7f8e'), (1390, '#f2975a')):
            for k in (-36, -14, 8, 32):
                coral(a, x + k * 3, 1950, 120, c, -90 + k) if k in (-14, 32) else None
        for x in (290, 1200, 1270):
            stroke(a, [(x, 1940), (x - 30, 1800), (x + 24, 1680), (x - 10, 1540)], '#3f9a6c', 26)
        starfish(a, 560, 2010, 62, '#ee7f5a')
        shell(a, 1010, 2020, 64, '#f9b9b0')
    d.art('Sea', sea, 0)
    paint(d, 'blue-whale', 540, 1060, 840)
    paint(d, 'octopus', 1120, 1420, 520)
    paint(d, 'orange-fish', 1220, 1120, 300)
    paint(d, 'pink-fish', 260, 1700, 250, flip=True)
    d.ink('Ne scufundăm!', BALOO, 210, white, FX, 130, maxw=1260)
    d.ink('Ema face 4 ani', BALOO, 168, yellow, FX, d.last[3] + 42, maxw=1160)
    d.ink('Duminică, 20 iunie, ora 11\nBazinul Delfinul, strada Lacului 3', BALOO, 74, white, FX, d.last[3] + 50, spacing=-.2, maxw=1260)
    d.ink('Luați costum de baie și prosop.', HAND, 88, white, FX, d.last[3] + 44)
    d.save('card', 'under-the-sea', 300)


@design
def pizza_party():
    d = Board(CARD, '#e5402f')
    cream, ink = '#fff3dc', '#3a1712'

    def cloth_(a):
        gingham_ = 150
        for i in range(10):
            box(a, i * gingham_ * 2, 0, gingham_, FH, '#ffffff', opacity=.17)
        for i in range(14):
            box(a, 0, i * gingham_ * 2, FW, gingham_, '#ffffff', opacity=.17)
        a.path(scallop(150, 130, FW - 300, 560, 62), cream)
        a.path(scallop(150, 1640, FW - 300, 330, 62), cream)
    d.art('Table cloth', cloth_, 0)
    paint(d, 'pizza', FX, 740, 850)
    d.ink('Felia ta', SLAB, 200, '#c92f22', FX, 200, maxw=1060)
    d.ink('te așteaptă', SURF, 190, ink, FX, 430, maxw=1000)
    d.ink('Andrei împlinește 10 ani și face pizza cu voi', GROT, 56, ink, FX, 1680, maxw=1080)
    d.ink('VINERI, 15 OCTOMBRIE, ORA 17', GROT, 74, '#c92f22', FX, 1768, maxw=1080)
    d.ink('Strada Cuptorului 8  ·  șorțurile sunt la noi', GROT_TEXT, 52, ink, FX, 1874, maxw=1080)
    d.save('card', 'pizza-party', 300)


# ---- at the table ----

@design
def seating_fireflies():
    d = Board(SIGN, '#16302c')
    cream, gold = '#fdf3d9', '#f3cf7f'

    def night(a):
        box(a, 0, 0, SW, SH, gradient(a, ('#0f2230', '#1b3d3a', '#2f5a48')))
        firs(a, SW, 2120, 620, '#1d413b', 13)
        firs(a, SW, 2260, 420, '#122b26', 11)
        light_chain(a, -20, 60, 920, 90, 130, 10, ('#ffe3a0',), '#5d6f5c', 15, 4)
        light_chain(a, 880, 90, 1820, 50, 150, 10, ('#ffe3a0',), '#5d6f5c', 15, 4)
    d.art('Forest', night, 0)
    d.art('Jars', lambda a: [(glow(a, 360 + i % 3 * 540, 900 + i // 3 * 620, 330, '#ffd98a', .3), box(a, 150 + i % 3 * 540, 650 + i // 3 * 620, 420, 500, '#fff3cf', 70, '#e8cf96', 5, .16), box(a, 210 + i % 3 * 540, 596 + i // 3 * 620, 300, 54, '#b9c0ba', 12)) for i in range(6)] and None, 0)
    d.art('Fireflies', lambda a: sparks(a, 30, 40, 1880, SW - 80, 260), 0)
    d.ink('Unde s-au așezat licuricii', VIBES, 190, cream, SX, 250, maxw=1560)
    d.ink('CAUTĂ-ȚI NUMELE ÎN BORCAN', SANS, 42, gold, SX, 470, letters=.28)
    tables(d, ['Masa %d' % (i + 1) for i in range(6)], (360, 900, 1440), 700, 3, 620, (GLOOCK, 62, gold), (GARAMOND, 54, cream), 6, 30, maxw=360, spacing=-.06)
    d.ink('Ioana și Mircea  ·  3 iulie 2027', GARAMOND_IT, 72, cream, SX, 2200, v='middle')
    d.save('sign', 'seating-fireflies', 76)


@design
def table_firefly():
    d = Board(CARD, '#16302c')
    cream, gold = '#fdf3d9', '#f3cf7f'

    def night(a):
        box(a, 0, 0, FW, FH, gradient(a, ('#0f2230', '#1b3d3a', '#2f5a48')))
        firs(a, FW, 1820, 820, '#1d413b', 10)
        firs(a, FW, 1980, 480, '#122b26', 11)
    d.art('Forest', night, 0)
    d.art('Fireflies', lambda a: sparks(a, 50, 60, 260, FW - 120, 1700), 0)
    paint(d, 'firefly-lantern', FX, 1950, 1500, 'foot')
    d.ink('MASA', SANS, 90, gold, FX, 190, letters=.5)
    d.ink('3', GLOOCK, 640, '#5a3f22', FX, 1420, v='middle', tall=430)
    d.save('card', 'table-firefly', 300)


@design
def seating_vineyard():
    d = Board(SIGN, '#fbf3e6')
    wine, ink, olive = '#6b1f3a', '#3d2a2a', '#7b8a4c'

    def page(a):
        box(a, 0, 0, SW, 560, wine)
        for i in range(19):
            disc(a, i * 100, 560, 50, wine)
        for i in range(3):
            box(a, 150 + i * 520, 1420, 460, 4, '#d9c4a6')
        frame_of(a, 60, 60, SW - 120, SH - 120, '#c7a35c', 3)
    d.art('Page', page, 0)
    for s in (-1, 1):
        paint(d, 'grapes', SX + s * 680, 90, 330, flip=s > 0)
    d.ink('Cramele serii', GLOOCK, 170, '#fff3e0', SX, 150, maxw=980)
    d.ink('fiecare masă are soiul ei', GARAMOND_IT, 80, '#f1c9b4', SX, 372)
    tables(d, ('Fetească Neagră', 'Tămâioasă', 'Cabernet', 'Busuioacă', 'Merlot', 'Grasă de Cotnari'), (380, 900, 1420), 760, 3, 740, (GLOOCK, 58, wine), (GARAMOND, 50, ink), 8, 40, maxw=440, spacing=0)
    d.ink('Ana și Lucian  ·  Dealu Mare, 2 octombrie 2027', GARAMOND_IT, 64, olive, SX, 2240, v='middle', maxw=1500)
    d.save('sign', 'seating-vineyard', 76)


@design
def table_violin():
    d = Board(CARD, '#f7efe0')
    ink, brown, red = '#33231c', '#8a5232', '#a33a2c'

    def score(a):
        for r in range(6):
            y0 = 150 + r * 330
            for k in range(5):
                a.path('M90 %dH%d' % (y0 + k * 34, FW - 90), 'none', '#cdb894', 3)
            for i in range(11):
                x, k = 260 + i * 112, a.r.choice((0, 17, 34, 51, 68, 85, 102, 119))
                a.group(lambda: disc(a, 0, 0, 20, '#cdb894', ry=14), 'translate(%d %d) rotate(-20)' % (x, y0 + k))
                box(a, x + 15, y0 + k - 100, 5, 98, '#cdb894')
        disc(a, FX, 760, 460, '#fffaf0', '#c9a25a', 6)
    d.art('Score', score, 0)
    paint(d, 'violin', 1130, 1060, 640)
    d.ink('MASA', SANS, 68, brown, FX, 440, letters=.5)
    d.ink('6', BODONI, 600, ink, FX, 770, v='middle', tall=400)
    d.art('Label', lambda a: torn(a, 110, 1560, 820, 330, '#fffaf0', '#e9dcc2', 7, 'tb'), 0)
    d.ink('Vivaldi', GLOOCK, 130, red, 520, 1610)
    d.ink('Anotimpurile, toate patru', GARAMOND_IT, 62, ink, 520, 1772, maxw=720)
    d.save('card', 'table-violin', 300)


@design
def place_cards_page():
    d = Board(PAGE_A4, '#ffffff')
    ink, rose = '#40312f', '#b8606c'
    cards = (('Ana', 'one-peony'), ('Mihai', 'one-blue-flower'), ('Ioana', 'one-cosmos'), ('Vlad', 'one-orange-flower'), ('Elena', 'one-peach-peony'), ('Dan', 'one-anemone'), ('Sara', 'one-pansy'), ('Luca', 'one-daisy'))

    def page(a):
        for i in range(8):
            x, y = 87 + i % 2 * 740, 120 + i // 2 * 530
            box(a, x, y, 740, 530, ('#fff6f3', '#f3f7f6', '#f8f4fb', '#fff7ea')[(i + i // 2) % 4])
            a.path('M%d %dh740' % (x, y + 265), 'none', '#b9b1ac', 2, dash='5 12')
            frame_of(a, x, y, 740, 530, '#b9b1ac', 2)
    d.art('Cards', page, 0)
    for i, (name, flower) in enumerate(cards):
        x, y = 87 + i % 2 * 740, 120 + i // 2 * 530
        paint(d, flower, x + 120, y + 398, 170, 'middle')
        d.ink(name, VIBES, 130, ink, x + 450, y + 392, v='middle', maxw=480)
    d.ink('Taie pe linii, îndoaie pe punctat. Jumătatea de sus e spatele.', SANS, 34, rose, PX, 60, v='middle')
    d.save('document', 'place-cards-page', 200)


# ---- babies ----

@design
def be_my_godparent():
    d = Board(CARD, '#dfe9e2')
    ink, green, coral = '#3f4a44', '#6f9382', '#e0806a'

    def page(a):
        soft_sky(a, FW, FH, ('#cfe2dc', '#eef4ea', '#fff8ec'), '#ffffff', 6, .9)
        a.path(scallop(250, 210, FW - 500, 850, 56), '#fffdf8')
    d.art('Cloud paper', page, 0)
    paint(d, 'teddy-sitting', FX, 1940, 670, 'foot')
    paint(d, 'heart-balloon', 1130, 1150, 270)
    d.ink('Încă nu știu să vorbesc,\ndar vreau să te întreb ceva:', GARAMOND_IT, 70, ink, FX, 300, spacing=-.02, maxw=900)
    d.ink('Vrei să-mi fii', GLOOCK, 130, green, FX, 530, maxw=880)
    d.ink('nașă?', VIBES, 290, coral, FX, 700)
    d.ink('Cu drag, David', CAVEAT, 84, ink, FX, 2050, v='foot')
    d.save('card', 'be-my-godparent', 300)


@design
def whale_shower():
    d = Board(CARD, '#e6f1f6')
    ink, blue, sand = '#27465e', '#5f93c4', '#eec98a'
    spread(d, 'wash-blue', 80)

    def waves(a):
        for i, c in enumerate(('#bcd9e8', '#93bfd8', '#6fa3c6')):
            y = 1540 + i * 150
            p = 'M-20 %d' % y + ''.join('q62 -62 125 0t125 0' for _ in range(7)) + 'V%dH-20Z' % (FH + 20)
            a.path(p, c)
    d.art('Waves', waves, 0)
    paint(d, 'blue-whale', FX + 30, 1690, 1040, 'foot')
    d.art('Front wave', lambda a: a.path('M-20 1700' + ''.join('q62 -62 125 0t125 0' for _ in range(7)) + 'V2120H-20Z', '#5b92b9'), 0)
    d.ink('UN PUI DE BALENĂ E PE DRUM', SANS, 50, blue, FX, 170, letters=.16, maxw=1240)
    d.ink('Petrecerea\nburticii', GLOOCK, 210, ink, FX, 260, spacing=-.1)
    d.ink('pentru Alina și Tudor', GARAMOND_IT, 84, blue, FX, 700)
    d.ink('Sâmbătă, 8 mai 2027, ora 16\nCeainăria de pe Chei, Constanța', GARAMOND, 70, '#ffffff', FX, 1800, spacing=.02)
    d.ink('Mărturii, scutece și sfaturi bune, în ordinea asta.', GARAMOND_IT, 52, '#ffffff', FX, 1985, maxw=1260)
    d.save('card', 'whale-shower', 300)


@design
def christening_thanks():
    d = Board(WIDE_CARD, '#fbf7ef')
    w, h = WIDE_CARD
    ink, blue, gold = '#43484f', '#7f9fb8', '#c4a05a'
    spread(d, 'paper-ice', 55)
    d.art('Edge', lambda a: (frame_of(a, 56, 56, w - 112, h - 112, gold, 3), box(a, 190, 190, 820, 1120, '#ffffff', 410)), 0)
    d.picture('meadow', 226, 226, 748, 1048, 374, seed=4)
    d.art('Disc', lambda a: disc(a, 960, 1170, 190, '#eef4f8', '#c4a05a', 4), 0)
    paint(d, 'olive-wreath', 960, 1170, 420, 'middle')
    paint(d, 'white-dove', 960, 1170, 260, 'middle')
    d.ink('Mulțumesc', VIBES, 250, blue, 1510, 260, maxw=880)
    d.ink('că ați fost lângă mine\nîn ziua botezului meu.', GARAMOND, 82, ink, 1510, 580, spacing=0, maxw=860)
    d.ink('Am dormit la jumătate din slujbă,\ndar am simțit tot.', GARAMOND_IT, 60, ink, 1510, 820, spacing=0, maxw=860)
    d.ink('ILIE-ANDREI', SANS, 60, gold, 1540, 1060, letters=.26)
    d.ink('18 aprilie 2027', GARAMOND_IT, 62, ink, 1540, 1160)
    d.save('card', 'christening-thanks', 300)


@design
def baby_day_log():
    d = Board(PAGE_A4, '#fffaf2')
    ink, blue, coral, line = '#3d4652', '#7fa8c9', '#e5877a', '#dccfbb'
    w = [170, 330, 330, 330, 314]

    def page(a):
        box(a, 0, 0, PW, 430, '#dcebf4')
        for i in range(9):
            disc(a, i * 207, 432, 112, '#fffaf2')
        table(a, 90, 640, w, 13, 96, line, blue, 90, stripe='#f3f8fb')
        for i in range(13):
            y = 730 + i * 96 + 48
            for k in (0, 1):
                disc(a, 980 + k * 130, y, 24, '#ffffff', coral, 4)
        for x in (90, 842):
            box(a, x, 2010, 722, 230, '#fdeee6' if x == 90 else '#eaf3e6', 30)
    d.art('Table', page, 0)
    paint(d, 'bear-on-the-moon', 1380, 60, 300)
    d.ink('Ziua lui Bebe', BALOO, 150, ink, 90, 100, 'left')
    d.ink('cine a mâncat, cine a dormit, cine mai rezistă', HAND, 66, ink, 94, 282, 'left')
    field(d, 'Data', 90, 570, 560, ink, coral)
    field(d, 'Câte săptămâni are', 740, 570, 824, ink, coral)
    heads(d, 90, 640, w, 90, ('Ora', 'Lapte (ml sau min)', 'A dormit', 'Scutec', 'Observații'), GROT, 38, '#ffffff')
    for i in range(13):
        y = 730 + i * 96 + 48
        d.ink('ud', GROT_TEXT, 32, ink, 1016, y, 'left', 'middle')
        d.ink('plin', GROT_TEXT, 32, ink, 1146, y, 'left', 'middle')
    d.ink('Vitamina D, băiță, temperatură', BALOO, 46, coral, 130, 2034, 'left')
    d.ink('Ceva nou azi', BALOO, 46, '#6f9a5c', 882, 2034, 'left')
    d.save('document', 'baby-day-log', 200)


@design
def my_first_times():
    d = Board(PAGE_A4, '#fdf3ea')
    ink, rose, teal = '#4a3f45', '#dd7f82', '#5f9f98'
    items = (('Primul zâmbet', 'smiling-sun'), ('Prima noapte dormită', 'bear-on-the-moon'), ('Primul dințișor', 'milk-tooth'), ('Prima lingură', 'lunch-plate'), ('Primul cuvânt', 'rubber-duck'), ('Primul pas', 'bootees-blue'), ('Prima tunsoare', 'first-haircut'), ('Prima aniversare', 'cupcake-candle'))

    def page(a):
        for i in range(8):
            x, y = 90 + i % 2 * 752, 520 + i // 2 * 410
            panel(a, x, y, 722, 380, '#ffffff', 44, drop='#efdccb')
            for k in range(2):
                box(a, x + 290, y + 220 + k * 86, 390, 3, '#d9c6b6')
        bunting(a, -20, 40, PW + 20, 40, 70, 14, ('#f4b9b4', '#a9d3cd', '#f7d98f', '#b9c9e6'), '#c9a98c', 70, 4)
    d.art('Cards', page, 0)
    d.ink('Primele mele dăți', SURF, 150, rose, PX, 190, maxw=1400)
    field(d, 'Mă cheamă', 300, 470, 1050, ink, rose, GROT_TEXT, 48)
    for i, (t, p) in enumerate(items):
        x, y = 90 + i % 2 * 752, 520 + i // 2 * 410
        paint(d, p, x + 145, y + 190, 200 if p not in ('milk-tooth', 'rubber-duck') else 180, 'middle')
        d.ink(t, BALOO, 54, teal, x + 290, y + 50, 'left', maxw=400)
        d.ink('când și unde', HAND, 46, rose, x + 290, y + 126, 'left')
    d.ink('Mama scrie, eu doar le fac.', HAND, 64, ink, PX, 2240, v='middle')
    d.save('document', 'my-first-times', 200)
