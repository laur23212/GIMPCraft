# Posters and posts that sell one thing. make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: goods.py paints the things, their labels are empty so that the name of the brand is a text
rules:   the brands and the prices are invented. The thing is one layer: put your own photo without a background in its place
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | product posters | created
"""

QW, QH = POSTER
QX = QW / 2
SW4, SH4 = POST


def price_burst(d, x, y, r, color, ink, small, big, foot=None, turn=-8):
    d.art('Price', lambda a: a.path(burst_path(x, y, 20, r * .86, r), color), 0)
    d.ink(small, GROT, r * .2, ink, x, y - r * .42, v='middle', turn=turn)
    d.ink(big, GROT, r * .52, ink, x, y, v='middle', turn=turn, maxw=r * 1.5)
    if foot:
        d.ink(foot, GROT, r * .19, ink, x, y + r * .42, v='middle', turn=turn)


@design
def perfume_poster():
    d = Board(POSTER, '#f3c9c6')
    wine, cream = '#6e1f35', '#fff6ef'

    def silk(a):
        box(a, 0, 0, QW, QH, gradient(a, ('#f9ded8', '#efb9b8', '#d98a92'), 75))
        for i in range(13):
            y = 1500 + i * 86
            p = [(u, y + math.sin(u / 260 + i * .7) * 74 + math.sin(u / 117 + i) * 18) for u in range(-60, QW + 130, 70)]
            a.path(smooth(p + [(QW + 70, QH + 60), (-60, QH + 60)], True), ('#e7a3a6', '#dc8f97', '#eab0b0', '#d17f8b')[i % 4], opacity=.55)
        disc(a, QX, 1180, 560, '#fff1ea', opacity=.5)
        disc(a, QX, 1180, 430, '#fff8f3', opacity=.6)
    d.art('Silk', silk, 0)
    d.ink('Trandafir\nde seară', BODONI, 250, wine, QX, 110, spacing=-.34, maxw=1500)
    d.ink('APĂ DE PARFUM  ·  50 ML', SANS, 44, wine, QX, d.last[3] + 40, letters=.24)
    paint(d, 'one-peony', 400, 1720, 420, 'middle', turn=-20)
    paint(d, 'one-peony', 1390, 1690, 330, 'middle', turn=30)
    paint(d, 'perfume-bottle', QX, 1810, 800, 'foot')
    d.ink('Trandafir, piper roz și o urmă de ploaie.', GARAMOND_IT, 82, wine, QX, 1960)
    d.ink('249 lei', BODONI, 170, wine, QX, 2070)
    d.ink('PARFUMERIA MIREASMĂ  ·  @MIREASMA.EXEMPLU', SANS, 40, wine, QX, 2330, letters=.14, maxw=1500)
    d.save('poster', 'perfume-poster', 150)


@design
def serum_benefits():
    d = Board(POST, '#e8f1ea')
    green, ink = '#3d7358', '#21382d'

    def back(a):
        box(a, 0, 0, SW4, SH4, gradient(a, ('#f3f8f2', '#d3e6d9'), 60))
        disc(a, 770, 760, 400, '#ffffff', opacity=.6)
        for x, y, r in ((930, 300, 46), (1010, 420, 24), (520, 1180, 34), (1000, 1180, 52), (560, 420, 20)):
            disc(a, x, y, r, '#ffffff', '#bcd8c8', 2, opacity=.75)
            disc(a, x - r * .3, y - r * .34, r * .2, '#ffffff')
        for i in range(4):
            y = 610 + i * 108
            disc(a, 106, y, 34, green)
            a.path('M%d %dl13 14l24 -28' % (88, y), 'none', '#ffffff', 8)
    d.art('Light', back, 0)
    paint(d, 'serum-bottle', 790, 1170, 440, 'foot')
    d.ink('Piele\nodihnită,\nfără secrete', SOFT, 108, ink, 70, 74, 'left', spacing=-.1, maxw=900)
    for i, t in enumerate(('Hidratează 24 h', 'Fără parfum', 'Cu aloe și ovăz', 'Flacon reciclabil')):
        d.ink(t, GROT, 42, ink, 162, 610 + i * 108, 'left', 'middle', maxw=390)
    d.art('Foot', lambda a: box(a, 0, 1220, SW4, 130, green), 0)
    d.ink('Serul Dimineață, 30 ml', GROT, 46, '#ffffff', 70, 1285, 'left', 'middle')
    d.ink('89 lei', SOFT, 72, '#ffffff', SW4 - 70, 1285, 'right', 'middle')
    d.save('instagram-post', 'serum-benefits')


@design
def headphones_poster():
    d = Board(POSTER, '#ff5a36')
    dark_, cream = '#1c1420', '#fff4e6'

    def rings(a):
        box(a, 0, 0, QW, QH, '#ff5a36')
        for i in range(11):
            disc(a, QX, 1230, 1330 - i * 116, ('#ff6b45', '#ff5a36')[i % 2])
    d.art('Sound', rings, 0)
    d.ink('TARE', ANTON, 1120, dark_, QX, 110, fit=QW - 130)
    paint(d, 'headphones', QX, 1900, 1170, 'foot')
    d.ink('dar nu\npentru\nvecini', KAUSHAN, 170, cream, QX, 1500, v='middle', spacing=-.12)
    for x, big, small in ((330, '40 h', 'de muzică'), (QX, '180 g', 'pe cap'), (QW - 330, '0', 'cabluri')):
        d.ink(big, ANTON, 150, dark_, x, 1960)
        d.ink(small, GROT, 52, cream, x, 2140)
    d.ink('Căști Ecou 2  ·  399 lei  ·  ecou.exemplu.ro', GROT, 56, dark_, QX, 2310)
    d.save('poster', 'headphones-poster', 150)


@design
def sneakers_poster():
    d = Board(POSTER, '#d7ff3e')
    ink = '#131313'

    def tracks(a):
        box(a, 0, 0, QW, QH, '#d7ff3e')
        for i in range(7):
            stroke(a, [(-50, 1290 + i * 62), (520, 1260 + i * 62), (1180, 1010 + i * 62), (1810, 950 + i * 62)], ink, 8, .9)
        box(a, 0, 2110, QW, 370, ink)
    d.art('Running track', tracks, 0)
    d.ink('Scările', ANTON, 560, ink, 90, 110, 'left', fit=QW - 180)
    d.ink('sunt pentru încălzire', GROT, 128, ink, 100, d.last[3] + 46, 'left', maxw=QW - 200)
    d.place('walk-it-off-1', 300, 880, 1110, turn=-12, shadow=(24, 50, '#101400', 44, .45))
    price_burst(d, 1500, 1690, 210, '#ff4b2b', '#ffffff', 'acum', '-30%', 'până duminică')
    d.ink('Tenișii Maraton', GROT, 96, '#d7ff3e', 100, 2170, 'left')
    d.ink('mărimi 36 – 46, în patru culori', GROT_TEXT, 54, '#ffffff', 100, 2300, 'left')
    d.ink('279 lei', ANTON, 170, '#ffffff', QW - 100, 2295, 'right', 'middle')
    d.save('poster', 'sneakers-poster', 150)


@design
def honey_poster():
    d = Board(POSTER, '#ffc93c')
    brown, cream = '#5a2f0c', '#fff8e3'

    def comb(a):
        box(a, 0, 0, QW, QH, gradient(a, ('#ffd65a', '#ffb61e'), 80))
        for j in range(20):
            for i in range(9):
                x, y = i * 226 + (113 if j % 2 else 0), j * 196 - 60
                if abs(x - QX) < 330 and y < 1500 or a.r.random() < .34:
                    continue
                p = [polar(x, y, t * 60 + 30, 106) for t in range(6)]
                poly(a, p, '#ffab12' if a.r.random() < .5 else '#ffdf80', opacity=.75)
        drip = [(-40, -40), (-40, 190)]
        for i, v in enumerate((230, 330, 210, 430, 250, 300, 190, 380, 240)):
            drip += [(60 + i * 206, v), (60 + i * 206 + 103, v * .55)]
        a.path(smooth(drip + [(QW + 40, 160), (QW + 40, -40)], True), '#e88a00')
        a.path('M0 2010C500 1930 1250 1930 %d 2010V%dH0Z' % (QW, QH), brown)
        for x, y, t in ((300, 1010, 20), (1490, 900, -24), (250, 1440, 8)):
            def bee():
                for k in (-1, 1):
                    disc(a, k * 20 - 6, -44, 26, '#ffffff', brown, 4, 40, .85)
                disc(a, 0, 0, 62, '#ffd23f', brown, 6, 42)
                for u in (-20, 8, 34):
                    stroke(a, [(u, -36), (u + 4, 0), (u, 36)], brown, 13)
                disc(a, -44, -6, 7, brown)
            at(a, x, y, bee, 1.2, t)
    d.art('Honeycomb', comb, 0)
    d.ink('Miere de-aia\nbună', BALOO, 230, brown, QX, 440, spacing=-.2, maxw=1400)
    paint(d, 'honey-jar', QX + 20, 2030, 1120, 'foot')
    d.ink('Salcâm, tei și polifloră, direct de la stupină', GROT, 62, cream, QX, 2110, maxw=1560)
    d.ink('35 lei borcanul  ·  3 borcane la 95 lei', BALOO, 88, '#ffc93c', QX, 2200, maxw=1560)
    d.ink('Stupina Bunicului, Valea Florilor  ·  0700 000 000', GROT_TEXT, 48, cream, QX, 2345)
    d.save('poster', 'honey-poster', 150)


@design
def coffee_bag_poster():
    d = Board(POSTER, '#efe4d2')
    brown, red, cream = '#3a2116', '#c9472b', '#fff7ea'

    def back(a):
        box(a, 0, 0, QW, 1420, red)
        disc(a, QX, 1420, 690, cream)
        for i in range(36):
            t = i * 10
            stroke(a, [polar(QX, 1420, t, 730), polar(QX, 1420, t, 800 if i % 2 else 770)], cream, 9, soft=False)
        box(a, 0, 1420, QW, QH - 1420, '#efe4d2')
        a.path('M%d 1420A690 690 0 0 0 %d 1420Z' % (QX - 690, QX + 690), cream)
        for _ in range(34):
            x, y, t = a.r.uniform(40, QW - 40), a.r.uniform(1830, 2030), a.r.uniform(0, 180)
            if abs(x - QX) < 480:
                continue
            def bean():
                disc(a, 0, 0, 42, '#5b3320', ry=28)
                stroke(a, [(-38, 4), (-10, -7), (12, 7), (38, -4)], '#2e170d', 6)
            at(a, x, y, bean, 1, t)
    d.art('Sunrise', back, 0)
    d.ink('Lunea\nse bea tare', GLOOCK, 240, cream, QX, 110, spacing=-.14, maxw=1560)
    paint(d, 'coffee-bag', QX, 2040, 1060, 'foot')
    d.ink('Etiopia, prăjire medie  ·  note de caise și cacao', GROT, 56, brown, QX, 2110, maxw=1560)
    d.ink('250 g  ·  42 lei', GLOOCK, 130, red, QX, 2190)
    d.ink('Prăjitoria din Colț, Strada Morii 4', GROT_TEXT, 48, brown, QX, 2360)
    d.save('poster', 'coffee-bag-poster', 150)


@design
def candle_post():
    d = Board(POST, '#2c2430')
    gold, cream = '#f2c27a', '#fff3e0'

    def room(a):
        box(a, 0, 0, SW4, SH4, gradient(a, ('#2a2130', '#4a3038', '#2b1f26'), 80))
        glow(a, 540, 560, 640, '#ffb057', .62)
        disc(a, 540, 1180, 460, '#1f171d', ry=60, opacity=.55)
    d.art('Warm light', room, 0)
    paint(d, 'candle-jar', 540, 1200, 700, 'foot')
    d.ink('Stinge becul.', VIBES, 190, gold, 540, 70, maxw=960)
    d.ink('LUMÂNARE DIN CEARĂ DE SOIA  ·  ARDE 45 DE ORE', SANS, 32, cream, 540, 280, letters=.1, maxw=960)
    d.ink('Smochine & cedru', GARAMOND_IT, 64, cream, 80, 1240, 'left')
    d.ink('65 lei', GLOOCK, 76, gold, SW4 - 80, 1234, 'right')
    d.save('instagram-post', 'candle-post')


@design
def watch_poster():
    d = Board(POSTER, '#10231f')
    gold, pale = '#d9b36a', '#f1ece0'

    def back(a):
        box(a, 0, 0, QW, QH, gradient(a, ('#0c1b18', '#1c3d35', '#0c1b18'), 90))
        for i in range(60):
            r = (770, 830) if i % 5 else (740, 850)
            stroke(a, [polar(QX, 1150, i * 6, r[0]), polar(QX, 1150, i * 6, r[1])], gold, 4 if i % 5 else 11, .75, soft=False)
        glow(a, QX, 1150, 800, '#4f8a78', .5)
    d.art('Dial', back, 0)
    d.ink('Timpul tău', GARAMOND_IT, 170, pale, QX, 70)
    paint(d, 'wrist-watch', QX, 1150, 760, 'middle')
    d.ink('NU SE GRĂBEȘTE', ROMAN, 104, gold, QX, 2030, letters=.16, maxw=1520)
    d.ink('Ceas automat, curea din piele, garanție 5 ani', GARAMOND, 66, pale, QX, 2160)
    d.ink('1.290 lei  ·  Ceasornicăria Secunda', SANS, 52, gold, QX, 2280, letters=.06)
    d.save('poster', 'watch-poster', 150)


@design
def phone_launch():
    d = Board(POSTER, '#e9e6ff')
    ink, violet = '#17123a', '#5b3df5'

    def back(a):
        box(a, 0, 0, QW, QH, '#eeeaff')
        for x, y, r, c in ((250, 760, 900, '#b9a5ff'), (1560, 1180, 980, '#ffb3d9'), (700, 1960, 900, '#9ee0ff'), (1500, 260, 620, '#fff0b8')):
            glow(a, x, y, r, c, .95)
        for x, y, w in ((90, 1060, 470), (QW - 530, 1290, 440), (110, 1620, 430)):
            box(a, x, y, w, 210, '#ffffff', 50, '#ffffff', 3, .72)
    d.art('Color light', back, 0)
    d.ink('NOU', GROT, 60, violet, QX, 130, letters=.3)
    d.ink('Ține o zi.\nȘi încă una.', GROT, 226, ink, QX, 230, spacing=-.14, maxw=1560)
    paint(d, 'smartphone', QX + 40, 1950, 850, 'foot')
    for x, y, b, s in ((325, 1060, '52 h', 'baterie'), (QW - 310, 1290, '200 MP', 'cameră'), (325, 1620, '169 g', 'în buzunar')):
        d.ink(b, GROT, 82, ink, x, y + 34)
        d.ink(s, GROT_TEXT, 46, violet, x, y + 134)
    d.ink('Luna 9, de la 2.499 lei', GROT, 104, ink, QX, 2060)
    d.ink('Comandă până pe 1 martie și primești husa.', GROT_TEXT, 54, ink, QX, 2200)
    d.art('Button', lambda a: box(a, QX - 330, 2300, 660, 110, violet, 55), 0)
    d.ink('luna-9.exemplu.ro', GROT, 52, '#ffffff', QX, 2355, v='middle')
    d.save('poster', 'phone-launch', 150)


@design
def chocolate_poster():
    d = Board(POSTER, '#5b2c1e')
    cream, pink = '#ffeeda', '#ff9db0'

    def waves(a):
        box(a, 0, 0, QW, QH, '#4a2116')
        for i in range(9):
            y = 260 + i * 250
            p = [(u, y + math.sin(u / 250 + i * 1.3) * 90) for u in range(-90, QW + 180, 90)]
            a.path(smooth(p + [(QW + 90, QH + 90), (-90, QH + 90)], True), ('#5b2c1e', '#6b3625', '#7a4130', '#63301f')[i % 4])
        for _ in range(26):
            x, y = a.r.uniform(60, QW - 60), a.r.uniform(900, 1960)
            if abs(x - QX) > 430:
                at(a, x, y, lambda: poly(a, [(-26, -16), (20, -24), (30, 12), (-14, 22)], '#3a170e'), a.r.uniform(.7, 1.5), a.r.uniform(0, 180))
    d.art('Melted chocolate', waves, 0)
    d.ink('Doar', GROOVY, 200, pink, QX - 330, 130)
    d.ink('un pătrățel', GROOVY, 290, cream, QX, 320, maxw=1560)
    d.ink('(asta spui mereu)', CAVEAT_BRUSH, 110, pink, QX + 220, 670, turn=-4)
    paint(d, 'chocolate-bar', QX, 2000, 820, 'foot', turn=6)
    d.ink('Ciocolată neagră 70%, cu zmeură și sare de mare', GROT, 56, cream, QX, 2110, maxw=1560)
    d.ink('19,90 lei', GROOVY, 150, pink, QX, 2200)
    d.ink('Cofetăria Cacao & Co.', GROT_TEXT, 48, cream, QX, 2380)
    d.save('poster', 'chocolate-poster', 150)


@design
def handbag_post():
    d = Board(POST, '#f6f2ec')
    ink, clay = '#24201d', '#b5603e'

    def back(a):
        box(a, 0, 0, 540, SH4, '#e6d3c1')
        a.path(arch(190, 350, 700, 800), clay)
        disc(a, 540, 1150, 420, '#8f4529', ry=38, opacity=.5)
    d.art('Arch', back, 0)
    d.ink('Încape tot', EDIT, 150, ink, 540, 50, maxw=960)
    d.ink('și cartea, și umbrela, și ziua ta', EDIT_IT, 54, clay, 540, 256)
    paint(d, 'handbag', 540, 1160, 640, 'foot')
    d.ink('Geanta Tudora', EDIT, 64, ink, 80, 1206, 'left')
    d.ink('piele naturală, cusută de mână', SANS, 32, ink, 80, 1284, 'left')
    d.ink('480 lei', EDIT, 84, clay, SW4 - 80, 1212, 'right')
    d.save('instagram-post', 'handbag-post')


@design
def juice_poster():
    d = Board(POSTER, '#ff8a1f')
    green, cream, ink = '#1f7a4d', '#fff7e0', '#3b1a05'

    def splash(a):
        box(a, 0, 0, QW, QH, '#ffb02e')
        sunrays(a, QX, 1300, 18, 200, 2300, '#ffc255')
        for x, y, r in ((270, 1090, 210), (1510, 1350, 250), (250, 1760, 190), (1500, 760, 150)):
            disc(a, x, y, r, '#f26a12')
            disc(a, x, y, r * .9, '#fff0c9')
            for i in range(9):
                p = [polar(x, y, i * 40 + 4, r * .1), polar(x, y, i * 40 + 5, r * .8), polar(x, y, i * 40 + 20, r * .84), polar(x, y, i * 40 + 35, r * .8), polar(x, y, i * 40 + 36, r * .1)]
                poly(a, p, '#ff8f2a')
        box(a, 0, 2050, QW, 430, green)
        a.path(scallop(-80, 1990, QW + 160, 700, 70), green)
    d.art('Oranges', splash, 0)
    d.ink('Stors azi', PUFF, 300, ink, QX, 110, maxw=1560)
    d.ink('băut tot azi', PUFF, 190, green, QX, 440, maxw=1400)
    paint(d, 'juice-bottle', QX, 2070, 1000, 'foot')
    d.ink('Portocale, morcov și ghimbir. Atât.', GROT, 76, cream, QX, 2130, maxw=1560)
    d.ink('12 lei  ·  al treilea e din partea casei', PUFF, 84, '#ffd25e', QX, 2235, maxw=1560)
    d.ink('Baru’ cu Fructe, Piața Centrală', GROT_TEXT, 50, cream, QX, 2370)
    d.save('poster', 'juice-poster', 150)


@design
def armchair_sale():
    d = Board(POST, '#f4ede2')
    ink, green, mustard = '#26352f', '#2f5d4e', '#e3a63a'

    def back(a):
        box(a, 0, 0, SW4, 1010, '#dfe6dc')
        disc(a, 700, 620, 330, mustard)
        box(a, 0, 1010, SW4, 340, '#f4ede2')
        disc(a, 660, 1060, 430, '#d9ccb6', ry=44)
    d.art('Room', back, 0)
    paint(d, 'floor-lamp', 200, 1060, 260, 'foot')
    paint(d, 'armchair', 690, 1070, 660, 'foot')
    d.ink('Stai jos.', GLOOCK, 190, green, 70, 60, 'left', maxw=820)
    d.ink('Ai reduceri la fotolii.', GROT, 54, ink, 78, 270, 'left')
    price_burst(d, 940, 300, 120, '#c8492f', '#ffffff', 'până la', '-40%')
    d.ink('Fotoliul Siesta', GLOOCK, 66, ink, 70, 1150, 'left')
    d.ink('1.190 lei', GLOOCK, 84, '#c8492f', SW4 - 70, 1138, 'right')
    d.ink('Livrare gratuită în oraș  ·  siesta.exemplu.ro', GROT_TEXT, 36, ink, 70, 1256, 'left')
    d.save('instagram-post', 'armchair-sale')
