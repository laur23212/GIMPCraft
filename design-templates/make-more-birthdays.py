# Birthdays for grown-ups and for children, and everything for a new home. make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: goods.py and cradle.py paint what is placed here, make-more-watercolor.py has paint() and spread()
rules:   the words are Romanian. Names, addresses and telephone numbers are invented. A card is 5 x 7 inches, nothing smaller than 40
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | birthdays and new homes | created
"""

BW, BH = CARD
BX = BW / 2


def split_date(d, y, left, number, right, ink, accent, font_name=SANS, big=GLOOCK, size=50, x=None, wide=300):
    """Day | number | month, with a line above and below the words at both sides"""
    x = BX if x is None else x
    d.ink(number, big, size * 3, accent, x, y, v='middle')
    for s, words in ((-1, left), (1, right)):
        u = x + s * (size * 2.3 + wide / 2)
        for v in (-size * .95, size * .95):
            d.rect(u - wide / 2, y + v, wide, 3, accent, 'Line')
        d.ink(words, font_name, size, ink, u, y, v='middle', maxw=wide - 20, letters=.06)


def bubbles_of(a, n, colors, keep=None, r=(14, 60)):
    for i in range(n):
        x, y = a.r.uniform(0, a.w), a.r.uniform(0, a.h)
        if keep and keep[0] < x < keep[0] + keep[2] and keep[1] < y < keep[1] + keep[3]:
            continue
        s = a.r.uniform(*r)
        disc(a, x, y, s, colors[i % len(colors)], '#ffffff', 2, opacity=.5)
        disc(a, x - s * .32, y - s * .34, s * .18, '#ffffff', opacity=.8)


# ---- birthdays ----

@design
def neon_eighteen():
    d = Board(CARD, '#120a24')
    pink, blue, pale = '#ff4fa3', '#37d6ff', '#f5eaff'

    def wall(a):
        box(a, 0, 0, BW, BH, '#170d2e')
        for j in range(35):
            for i in range(-1, 11):
                x, y = i * 150 + (75 if j % 2 else 0), j * 61
                box(a, x, y, 144, 55, ('#1c1038', '#201342', '#190e33')[(i * 5 + j * 3) % 3], 4)
        glow(a, BX, 800, 900, pink, .5)
        glow(a, 300, 1700, 700, blue, .34)
        for k, (c, w, o) in enumerate(((pink, 44, .2), (pink, 24, .45), ('#ffd3ea', 9, 1))):
            a.path(box_path(170, 290, BW - 340, 940, 90), 'none', c, w, o)
        for c, w, o in ((blue, 40, .2), (blue, 22, .45), ('#d9f8ff', 8, 1)):
            for pts in ([(150, 1440), (330, 1390), (250, 1500), (430, 1450)], [(BW - 430, 1440), (BW - 250, 1390), (BW - 330, 1500), (BW - 150, 1450)]):
                stroke(a, pts, c, w, o, soft=False)
    d.art('Neon wall', wall, 0)
    d.dress(d.ink('18', BALOO, 760, pink, BX, 420), 'NEON')
    d.ink('MAJORAT', SPACE, 120, pale, BX, 130, letters=.28)
    d.ink('Denisa', SURF, 200, '#9beaff', BX, 1330)
    d.ink('devine, oficial, om mare', SPACE, 58, pale, BX, 1586)
    d.ink('VINERI, 19 MARTIE, ORA 21', SPACE, 74, pink, BX, 1730, letters=.04, maxw=1200)
    d.ink('Club Lumina, Strada Gării 7\nÎmbrăcați-vă în ceva care strălucește', GROT_TEXT, 52, pale, BX, 1840, spacing=.14)
    d.save('card', 'neon-eighteen', 300)


@design
def vinyl_thirty():
    d = Board(CARD, '#f3d9a4')
    ink, red, teal = '#3a1f1a', '#d9482b', '#2f7f7a'

    def record(a):
        for i, c in enumerate((red, '#ee8a3a', '#f3b84a', teal)):
            disc(a, BX, 1010, 740 - i * 56, c)
        vinyl(a, BX, 1010, 520, '#f3d9a4', '#1d1718')
        disc(a, BX, 1010, 60, '#f3d9a4')
        a.path('M1290 300L1330 330L1180 820L1120 870L1090 838L1150 800Z', '#e9e2d2', ink, 5)
        disc(a, 1310, 300, 56, '#e9e2d2', ink, 5)
        disc(a, 1310, 300, 20, ink)
    d.art('Record', record, 0)
    d.art('Foot', lambda a: a.path('M0 1560C400 1480 1100 1480 1500 1560V2100H0Z', '#f3d9a4'), 0)
    d.ink('30', GROOVY, 250, red, BX, 1010, v='middle')
    d.ink('Fața A s-a terminat', GROOVY, 120, ink, BX, 110, maxw=1280)
    d.ink('Întoarcem discul cu Răzvan', GROOVY, 124, ink, BX, 1600, maxw=1300)
    d.ink('Sâmbătă, 5 iunie, de la ora 20\nStrada Viilor 14, în curte', GROT, 62, red, BX, 1760, spacing=.08)
    d.ink('Aduceți o piesă preferată. Boxe avem.', GROT_TEXT, 48, ink, BX, 1950)
    d.save('card', 'vinyl-thirty', 300)


@design
def forty_label():
    d = Board(CARD, '#2a1a12')
    paper, ink, amber = '#f4e7cb', '#33190d', '#b8742a'

    def label(a):
        for i in range(10):
            y = i * 210
            box(a, 0, y, BW, 203, ('#3b2518', '#33200f', '#402a1b')[i % 3])
            for k in range(6):
                stroke(a, [(u, y + 20 + k * 32 + math.sin(u / 210 + k + i) * 7) for u in range(-30, 1600, 110)], '#24150c', 2.6, .5)
        a.path(notched(140, 130, BW - 280, BH - 260, 70), '#150c07', opacity=.5)
        a.path(notched(130, 118, BW - 260, BH - 260, 70), paper)
        a.path(notched(164, 152, BW - 328, BH - 328, 62), 'none', ink, 7)
        a.path(notched(186, 174, BW - 372, BH - 372, 58), 'none', amber, 3)
        for y in (770, 1310):
            box(a, 230, y, BW - 460, 7, ink)
            box(a, 230, y + 16, BW - 460, 3, ink)
        for s in (-1, 1):
            for i in range(7):
                x, y = BX + s * (350 + math.sin(i / 6 * math.pi) * 46), 870 + i * 62
                a.leaf(x, y, -90 + s * 50, 92, amber, .3)
                a.leaf(x, y, -90 - s * 30, 82, amber, .3)
    d.art('Label', label, 0)
    d.ink('DISTILAT LENT, CU RĂBDARE', ROMAN, 54, ink, BX, 300, letters=.14, maxw=1080)
    d.ink('Ediție limitată', BLACKLETTER, 210, ink, BX, 410, maxw=1080)
    d.ink('învechit în familie din 1987', GARAMOND_IT, 72, amber, BX, 650)
    d.ink('40', SLAB, 360, ink, BX, 1035, v='middle')
    d.ink('DE ANI', ROMAN, 54, amber, BX, 1232, letters=.4)
    d.ink('Cătălin Mureș', SLAB, 110, ink, BX, 1400, maxw=1060)
    d.ink('Sâmbătă, 16 octombrie 2027, ora 19', GARAMOND, 66, ink, BX, 1550)
    d.ink('Crama Veche, sala cu butoaie', GARAMOND, 66, ink, BX, 1636)
    d.ink('Se servește cu prieteni, la temperatura camerei.', GARAMOND_IT, 58, amber, BX, 1756, maxw=1060)
    d.save('card', 'forty-label', 300)


@design
def golden_fifty():
    d = Board(CARD, '#fbf7ee')
    gold, ink = '#b98a33', '#2b2620'

    def frame(a):
        for i in range(150):
            x, y = a.r.uniform(40, BW - 40), a.r.random() ** 2.4 * 900
            s = a.r.uniform(4, 15)
            (disc(a, x, y, s, a.r.choice(FOIL)) if i % 3 else box(a, x, y, s * 2, s, a.r.choice(FOIL), 2, turn=a.r.uniform(0, 180)))
        frame_of(a, 60, 60, BW - 120, BH - 120, foil(a, 40), 8)
    d.art('Golden rain', frame, 0)
    paint(d, 'balloons-black-gold', 270, 190, 420)
    paint(d, 'balloons-black-gold', BW - 270, 190, 420, flip=True)
    d.dress(d.ink('50', ABRIL, 640, gold, BX, 300), 'GOLD')
    d.ink('JUMĂTATE DE SECOL', ROMAN, 74, ink, BX, 930, letters=.2)
    d.ink('Mirela Georgescu', VIBES, 210, gold, BX, 1040, maxw=1240)
    d.ink('vă invită la masă, la dans\nși la povești care încep cu „mai ții minte?”', GARAMOND_IT, 70, ink, BX, 1290, spacing=.04)
    split_date(d, 1590, 'SÂMBĂTĂ', '11', 'SEPTEMBRIE', ink, gold)
    d.ink('Restaurant Casa cu Tei, ora 18:30', GARAMOND, 66, ink, BX, 1730)
    d.ink('CONFIRMĂRI LA 0700 000 000', SANS, 42, gold, BX, 1880, letters=.16)
    d.save('card', 'golden-fifty', 300)


@design
def sixty_in_the_garden():
    d = Board(CARD, '#f7faf3')
    green, rose, ink = '#4f6b4a', '#c4586c', '#37423a'
    spread(d, 'paper-sage', 55)
    d.art('Oval', lambda a: (disc(a, BX, 1020, 600, '#fffefa', '#b99a5a', 5, 820, .93), disc(a, BX, 1020, 576, 'none', '#b99a5a', 2, 796)), 0)
    paint(d, 'peonies-top', 330, 20, 700)
    paint(d, 'peonies-foot', BW - 250, BH - 10, 470, 'foot')
    d.ink('La mulți ani,', VIBES, 150, green, 850, 470, maxw=900)
    d.ink('mamaie!', VIBES, 260, rose, BX + 40, 610, maxw=960)
    d.ink('60', GLOOCK, 330, green, BX, 900)
    d.ink('de primăveri și un singur trandafir în păr', GARAMOND_IT, 60, ink, BX, 1190, maxw=960)
    d.ink('Duminică, 23 mai, ora 13\nÎn grădina casei, Aleea Salcâmilor 3', GARAMOND, 62, ink, BX, 1310, spacing=.08, maxw=980)
    d.ink('Florile le avem. Veniți voi.', GARAMOND_IT, 60, rose, BX - 90, 1510)
    d.save('card', 'sixty-in-the-garden', 300)


@design
def seventy_with_photo():
    d = Board(CARD, '#efe3d2')
    ink, brown = '#3d2c22', '#a0623a'

    def paper(a):
        for i in range(40):
            stroke(a, [(u, i * 54 + math.sin(u / 300 + i) * 9) for u in range(-20, 1560, 130)], '#dfcfb8', 2.4, .6)
        torn(a, 90, 1240, BW - 180, 760, '#fffaf0', '#ffffff', 12, 'tb')
    d.art('Paper', paper, 0)
    d.polaroid('sea', 330, 210, 840, 800, 44, 150, focus=(.5, .25))
    d.art('Tape', lambda a: (tape(a, 620, 130, 260, 84, '#d9b98a', -4)), 0)
    d.ink('vara lui 1977, la mare', HAND, 84, brown, BX, 1056)
    d.ink('70 de ani de Lucian', GLOOCK, 126, ink, BX, 1320, maxw=1180)
    d.ink('Aduceți fotografiile vechi. Le punem pe masă,\nlângă sarmale, și vedem cine recunoaște pe cine.', GARAMOND, 62, ink, BX, 1500, spacing=.08, maxw=1180)
    d.ink('Sâmbătă, 7 august 2027, ora 14', GLOOCK, 72, brown, BX, 1700)
    d.ink('Casa bunicilor, satul Poiana, nr. 52', GARAMOND_IT, 64, ink, BX, 1806)
    d.save('card', 'seventy-with-photo', 300)


@design
def wine_birthday():
    d = Board(CARD, '#f6ece4')
    wine, ink = '#7c1f38', '#35191f'

    def stains(a):
        for x, y, r in ((240, 250, 190), (1330, 1730, 230)):
            for k in range(3):
                disc(a, x + k * 4, y - k * 3, r - k * 5, 'none', wine, 12 - k * 4, opacity=.17)
        for _ in range(16):
            disc(a, a.r.uniform(60, 1440), a.r.uniform(60, 2040), a.r.uniform(4, 15), wine, opacity=.2)
    d.art('Wine stains', stains, 0)
    paint(d, 'wine-and-glass', BX, 1260, 640, 'foot')
    d.ink('Am prins', PLAY_IT, 150, ink, 500, 110)
    d.ink('un an bun', PLAY_IT, 190, wine, 850, 250, maxw=1000)
    d.ink('Georgiana face 35', PLAY, 110, ink, BX, 1330, maxw=1240)
    d.ink('Degustăm patru vinuri, trei brânzeturi\nși un tort. Nu neapărat în ordinea asta.', GARAMOND, 66, ink, BX, 1490, spacing=.06)
    d.ink('JOI, 18 NOIEMBRIE, ORA 19:30', SANS, 62, wine, BX, 1710, letters=.1)
    d.ink('Strada Podgoriei 9, etajul 2', GARAMOND_IT, 66, ink, BX, 1810)
    d.save('card', 'wine-birthday', 300)


@design
def sunset_lunch():
    d = Board(CARD, '#ff9a5a')
    cream = '#fff8ea'

    def blur(a):
        box(a, 0, 0, BW, BH, '#ff8f5c')
        for x, y, r, c, s in ((200, 300, 900, '#ff4f8b', .95), (1400, 700, 900, '#ffc44a', .95), (300, 1400, 900, '#ffb03a', .8), (1300, 1900, 900, '#ff3f86', .9), (760, 1000, 560, '#ff7a3a', .7)):
            glow(a, x, y, r, c, s)
        a.path(box_path(90, 90, BW - 180, BH - 180, 90), 'none', cream, 6)
    d.art('Colors of the evening', blur, 0)
    d.ink('Prânz lung,', SURF, 210, cream, BX, 330, maxw=1200)
    d.ink('tort la apus', SURF, 210, cream, BX, 590, maxw=1200)
    d.art('Sun', lambda a: [disc(a, BX, 1080, 92, cream)] + [stroke(a, [polar(BX, 1080, i * 30, 126), polar(BX, 1080, i * 30, 176)], cream, 11, soft=False) for i in range(12)], 0)
    d.ink('Ziua lui Sabin', SURF, 124, cream, BX, 1320)
    d.ink('SÂMBĂTĂ, 26 IUNIE, DE LA ORA 14', SANS, 58, cream, BX, 1530, letters=.1)
    d.ink('Terasa de pe Strada Mării 21\nHaine lejere, ochelari de soare, foame', SANS, 54, cream, BX, 1640, spacing=.08)
    d.ink('scrie-ne până pe 15 iunie: 0700 000 000', SANS, 44, cream, BX, 1870)
    d.save('card', 'sunset-lunch', 300)


@design
def big_birthday_cake():
    d = Board(CARD, '#dff0ee')
    ink, coral, teal = '#23444a', '#e5626f', '#2f8f8a'

    def table(a):
        confetti(a, (coral, '#f2c14e', teal, '#b79ad6'), 90, 40, 40, BW - 80, 1000, 26, (260, 120, 980, 560))
        box(a, 0, 1370, BW, 730, '#fffaf1')
        a.path(scallop(-60, 1310, BW + 120, 900, 74), '#fffaf1')
        for i in range(27):
            disc(a, 28 + i * 56, 1420, 9, coral)
    d.art('Table', table, 0)
    d.ink('Suflăm în', BALOO, 130, ink, BX, 130)
    d.ink('lumânări!', GROOVY, 260, coral, BX, 256, maxw=1200)
    paint(d, 'birthday-cake', BX, 1380, 850, 'foot')
    paint(d, 'gift-blue', 230, 1390, 290, 'foot')
    paint(d, 'cupcake-candle', BW - 210, 1390, 220, 'foot')
    d.ink('Smaranda împlinește 28', BALOO, 110, ink, BX, 1490, maxw=1260)
    d.ink('Duminică, 14 martie, ora 16\nStrada Cireșilor 30, apartamentul 4', GROT_TEXT, 62, ink, BX, 1650, spacing=.12)
    d.ink('Cadoul? Vino tu, cu poftă de dulce.', CAVEAT_BRUSH, 78, coral, BX, 1880)
    d.save('card', 'big-birthday-cake', 300)


@design
def phone_birthday():
    d = Board(PHONE_TALL, '#fdf1ee')
    w, h = PHONE_TALL
    ink, rose = '#4a2f35', '#d9697c'

    def back(a):
        for i in range(0, w, 72):
            box(a, i, 0, 36, h, '#fae3df')
        a.path(scallop(64, 84, w - 128, h - 168, 46), '#fffdfb')
    d.art('Stripes', back, 0)
    paint(d, 'balloons-pink', w / 2, 130, 520)
    paint(d, 'pink-satin-bow', 190, 800, 200)
    paint(d, 'pink-satin-bow', w - 190, 800, 200)
    d.ink('Ești invitată!', VIBES, 130, rose, w / 2, 980)
    d.ink('Carina', VIBES, 250, ink, w / 2, 1120, maxw=840)
    d.ink('sărbătorește', GARAMOND_IT, 54, ink, w / 2, 1364)
    d.ink('25', GLOOCK, 250, rose, w / 2, 1440)
    d.ink('DE ANI', SANS, 40, ink, w / 2, 1656, letters=.5)
    d.ink('10 aprilie 2027, ora 17:00', GLOOCK, 54, ink, w / 2, 1760)
    d.ink('Cafeneaua din Colț, Strada Florilor 2\nCod vestimentar: roz, mult roz', GARAMOND, 48, ink, w / 2, 1850, spacing=.08)
    d.art('Button', lambda a: box(a, 270, 2010, w - 540, 104, rose, 52), 0)
    d.ink('Confirm că vin', SANS, 46, '#ffffff', w / 2, 2062, v='middle')
    d.save('story', 'phone-birthday')


@design
def dinosaur_birthday():
    d = Board(CARD, '#d8efdb')
    ink, orange, green = '#274a3a', '#ef7f3a', '#4f9a63'

    def jungle(a):
        disc(a, 1180, 420, 230, '#ffe08a')
        hills(a, 1180, 120, '#a9d8a8', 4, BH)
        hills(a, 1330, 90, '#7fc088', 5, BH, 1.4)
        a.path('M180 1230L420 760L560 760L800 1230Z', '#b98a6a')
        a.path('M420 760L560 760L590 820L540 800L500 850L460 800L396 810Z', '#f2643a')
        for x, y, r in ((490, 660, 70), (560, 590, 88), (470, 530, 76)):
            disc(a, x, y, r, '#f4efe6', opacity=.85)
        for x, t in ((40, -60), (1460, -120), (20, -30), (1480, -150)):
            a.fern([(x, 1560), polar(x, 1560, t, 250), polar(x, 1560, t + 12, 500)], green, 110, 15, 9)
    d.art('Jungle', jungle, 0)
    d.ink('Rrroar!', PUFF, 300, orange, BX, 120, maxw=1260)
    paint(d, 'dinosaur', 880, 1480, 800, 'foot')
    d.art('Note', lambda a: box(a, 110, 1470, BW - 220, 540, '#fffbea', 60), 0)
    d.ink('Ștefănel face 6 ani', PUFF, 116, ink, BX, 1530, maxw=1140)
    d.ink('Săpăm după oase, mâncăm tort vulcan\nși tropăim cât putem de tare.', GROT_TEXT, 56, ink, BX, 1690, spacing=.1)
    d.ink('Sâmbătă, 9 octombrie, ora 11, Parcul Mare', GROT, 54, orange, BX, 1870, maxw=1160)
    d.save('card', 'dinosaur-birthday', 300)


@design
def space_birthday():
    d = Board(CARD, '#1b2350')
    yellow, pale, pink = '#ffd75e', '#eef2ff', '#ff8fa3'

    def space(a):
        box(a, 0, 0, BW, BH, gradient(a, ('#141a40', '#2b3580', '#5a4a9c'), 80))
        for _ in range(170):
            disc(a, a.r.uniform(0, BW), a.r.uniform(0, 1700), a.r.uniform(2, 7), '#ffffff', opacity=a.r.uniform(.4, 1))
        for x, y, r in ((210, 820, 44), (1310, 980, 52), (1180, 180, 36)):
            twinkle(a, x, y, r, yellow)
        stroke(a, [(260, 1560), (360, 1300), (620, 1240), (720, 1040)], '#ffffff', 8, .7, '4 30')
        disc(a, BX, 2560, 1000, '#f3e6c8')
        for x, y, r in ((420, 1740, 70), (960, 1690, 52), (1220, 1830, 84), (700, 1900, 46)):
            disc(a, x, y, r, '#e0cfa6', ry=r * .5)
    d.art('Space', space, 0)
    paint(d, 'ringed-planet', 300, 480, 420, 'middle')
    paint(d, 'little-rocket', 990, 800, 480, 'middle', turn=10)
    d.ink('3, 2, 1...', PUFF, 170, yellow, 480, 110)
    d.ink('Iris are 7!', PUFF, 230, pale, BX, 1210, maxw=1260)
    d.ink('Decolăm vineri, 7 mai, la ora 17', GROT, 66, yellow, BX, 1470, maxw=1260)
    d.ink('Baza de lansare: Strada Lunii 12\nEchipajul se întoarce pe Pământ la 20:00', GROT_TEXT, 54, '#3a2f5c', BX, 1700, spacing=.12)
    d.ink('Răspunde la 0700 000 000', GROT, 50, '#7a4aa0', BX, 1900)
    d.save('card', 'space-birthday', 300)


@design
def blue_bow_birthday():
    d = Board(CARD, '#f8fbff')
    blue, ink = '#4f7fb8', '#2f4a6b'

    def frame(a):
        for k, w in ((0, 9), (34, 3)):
            p = []
            x0, y0, x1, y1 = 130 + k, 150 + k, BW - 130 - k, BH - 130 - k
            nx, ny = 7, 10
            for (ax, ay), (bx, by), n in (((x0, y0), (x1, y0), nx), ((x1, y0), (x1, y1), ny), ((x1, y1), (x0, y1), nx), ((x0, y1), (x0, y0), ny)):
                for i in range(n * 8):
                    t = i / (n * 8)
                    o = math.sin(t * n * math.pi * 2) * 24
                    p.append((ax + (bx - ax) * t + (o if ax == bx else 0), ay + (by - ay) * t + (o if ay == by else 0)))
            a.path(smooth(p, True), 'none', blue, w)
    d.art('Wavy frame', frame, 0)
    d.art('Bow', lambda a: props_bow(a, BX, 180, 210, blue), 0)
    d.ink('o zi doar a ei', EDIT_IT, 96, blue, BX, 500)
    d.ink('Ilinca', EDIT, 360, ink, BX, 640, maxw=1060)
    d.ink('împlinește treizeci și doi de ani', EDIT_IT, 84, blue, BX, 1060, maxw=1060)
    d.ink('Brunch cu clătite, flori pe masă\nși nicio grabă', EDIT, 76, ink, BX, 1230, spacing=.06)
    d.ink('DUMINICĂ  ·  18 APRILIE  ·  ORA 11', SANS, 52, ink, BX, 1490, letters=.12, maxw=1080)
    d.ink('Casa Albastră, Strada Lacului 8', SANS, 50, blue, BX, 1590)
    d.ink('te așteptăm', VIBES, 130, blue, BX, 1730)
    d.save('card', 'blue-bow-birthday', 300)


def props_bow(a, x, y, s, color):
    """A bow of one line, as with a brush"""
    for k in (-1, 1):
        a.line([(x, y), (x + k * s * .5, y - s * .42), (x + k * s, y - s * .3), (x + k * s * .96, y + s * .16), (x + k * s * .5, y + s * .2), (x, y)], 15, 9, color)
        a.line([(x, y), (x + k * s * .3, y + s * .46), (x + k * s * .72, y + s * .72), (x + k * s * .6, y + s * 1.1)], 15, 5, color)
    disc(a, x, y, 22, color)


# ---- a new home ----

@design
def key_to_our_home():
    d = Board(CARD, '#fdf5ea')
    ink, red, sage = '#40342c', '#b8402f', '#7f9160'
    spread(d, 'paper-cream', 70)
    d.art('Frame', lambda a: (frame_of(a, 80, 80, BW - 160, BH - 160, '#c79a5a', 5, 30), frame_of(a, 104, 104, BW - 208, BH - 208, '#c79a5a', 2, 20)), 0)
    paint(d, 'house-key', BX + 20, 560, 820, 'middle')
    d.ink('Avem cheia!', KAUSHAN, 230, red, BX, 1000, maxw=1160)
    d.ink('Casa e goală, dar inima e plină.\nVeniți să o încălzim împreună.', GARAMOND_IT, 74, ink, BX, 1270, spacing=.04)
    split_date(d, 1560, 'SÂMBĂTĂ', '3', 'IULIE', ink, sage)
    d.ink('Strada Nucului 18, Brașov, ora 17:00', GARAMOND, 66, ink, BX, 1710)
    d.ink('Oana și Dragoș', KAUSHAN, 100, sage, BX, 1830)
    d.save('card', 'key-to-our-home', 300)


@design
def plants_housewarming():
    d = Board(CARD, '#f3c9a5')
    green, ink, cream = '#24503f', '#3a2a20', '#fff6e8'

    def room(a):
        box(a, 0, 0, BW, 1500, '#f6d5b6')
        a.path(arch(430, 120, 640, 860), cream)
        a.path(arch(460, 150, 580, 800), '#bfe0e8')
        disc(a, 900, 420, 84, '#fff1b0')
        clipped(a, arch(460, 150, 580, 800), lambda: (hills(a, 760, 60, '#8fc0a0', 3, 960), hills(a, 840, 50, '#6aa583', 4, 960, 1)))
        box(a, 738, 150, 24, 800, cream)
        box(a, 460, 540, 580, 24, cream)
        box(a, 0, 1330, BW, 770, '#c9805a')
        box(a, 0, 1330, BW, 16, '#a8633f')
        disc(a, BX, 1480, 640, '#f0e2c8', ry=90)
    d.art('Room', room, 0)
    paint(d, 'monstera', 240, 1460, 560, 'foot')
    paint(d, 'armchair', 830, 1480, 640, 'foot')
    paint(d, 'floor-lamp', 1290, 1470, 440, 'foot')
    paint(d, 'cactus', 1060, 950, 130, 'foot')
    d.art('Note', lambda a: box(a, 90, 1560, BW - 180, 450, green, 40), 0)
    d.ink('Casă nouă, plante multe', SOFT, 106, cream, BX, 1612, maxw=1220)
    d.ink('Petrecere de mutare, vineri, 22 octombrie, ora 19\nBulevardul Teilor 40, etajul 6, apartamentul 23', GROT_TEXT, 50, cream, BX, 1762, spacing=.12)
    d.ink('Dacă aduci o plantă, îi dăm numele tău.', SOFT_IT, 54, '#f3c9a5', BX, 1920)
    d.save('card', 'plants-housewarming', 300)


@design
def boxes_everywhere():
    d = Board(CARD, '#cfe3ec')
    ink, orange = '#22394a', '#dd6b32'

    def pile(a):
        for x, y, w, h, c in ((60, 1060, 400, 300, '#d8a875'), (1080, 1020, 380, 340, '#c99463'), (110, 800, 300, 260, '#e0b585'), (1120, 760, 290, 260, '#dcae7c')):
            box(a, x, y, w, h, c, 6)
            box(a, x + w / 2 - 30, y, 60, h * .36, '#efdcb8', opacity=.85)
            box(a, x, y, w, 12, mix(c, '#7a4f2a', .35))
        box(a, 0, 1350, BW, 750, '#fffaf0')
    d.art('Pile of boxes', pile, 0)
    for x, y, t, s in ((260, 1240, 'CĂRȚI\n(grele)', 56), (1270, 1230, 'NU ȘTIU', 60), (260, 950, 'CANI', 64), (1265, 910, 'CABLURI', 52)):
        d.ink(t, CAVEAT_BRUSH, s + 20, '#5a3a22', x, y, v='middle', spacing=-.1)
    paint(d, 'moving-box', BX, 1380, 760, 'foot')
    d.ink('Ne-am mutat!', GROT, 220, ink, BX, 130, maxw=1300)
    d.ink('Mai avem de desfăcut 27 de cutii', GROT_TEXT, 70, orange, BX, 360, maxw=1260)
    d.ink('Noua adresă', GROT, 60, orange, BX, 1470)
    d.ink('Strada Izvorului 5, scara B, ap. 11\nSibiu', GROT, 78, ink, BX, 1560, spacing=.02, maxw=1280)
    d.ink('Cafeaua e singurul lucru pe care l-am găsit sigur.\nTreceți pe la noi!', GROT_TEXT, 54, ink, BX, 1790, spacing=.1)
    d.save('card', 'boxes-everywhere', 300)


@design
def home_blessing():
    d = Board(CARD, '#fbf8f1')
    gold, ink, green = '#a87d2c', '#3b352b', '#6f8062'

    def frame(a):
        a.path(arch(110, 100, BW - 220, BH - 200), '#fffefa', gold, 6)
        a.path(arch(138, 128, BW - 276, BH - 256), 'none', gold, 2)
    d.art('Arch', frame, 0)
    paint(d, 'front-door', BX, 1120, 800, 'foot')
    for s in (-1, 1):
        paint(d, 'eucalyptus-branch', BX + s * 430, 340, 420, flip=s > 0, turn=s * 24)
    d.ink('Sfințirea casei', COPPER, 210, gold, BX, 1180, maxw=1100)
    d.ink('Cu bucurie și recunoștință, vă chemăm\nla sfințirea casei noastre și la masa de după.', GARAMOND_IT, 64, ink, BX, 1420, spacing=.04, maxw=1120)
    d.ink('Duminică, 5 septembrie 2027, ora 12', GLOOCK, 68, green, BX, 1620, maxw=1100)
    d.ink('Aleea Merilor 7, Râmnicu Vâlcea', GARAMOND, 64, ink, BX, 1720)
    d.ink('Familia Stănescu', COPPER, 120, gold, BX, 1820)
    d.save('card', 'home-blessing', 300)


@design
def blueprint_housewarming():
    d = Board(WIDE_CARD, '#1f4f8f')
    w, h = WIDE_CARD
    pale, yellow = '#eaf3ff', '#ffd86b'

    def plan(a):
        grid(a, 0, 0, w, h, 50, '#3a69a8', 2)
        frame_of(a, 50, 50, w - 100, h - 100, pale, 5)
        x, y, k = 150, 190, 1
        for p in ([(150, 190), (1080, 190), (1080, 1180), (760, 1180)], [(620, 1180), (150, 1180), (150, 190)], [(620, 190), (620, 420)], [(620, 560), (620, 700), (150, 700)], [(620, 700), (760, 700)], [(900, 700), (1080, 700)]):
            stroke(a, p, pale, 15, soft=False)
        a.path('M620 1180A140 140 0 0 1 760 1040V1180', 'none', pale, 4)
        a.path('M620 420A140 140 0 0 0 480 560H620', 'none', pale, 4)
        a.path('M760 700A140 140 0 0 0 900 560V700', 'none', pale, 4)
        box(a, 200, 240, 260, 170, 'none', 20, pale, 5)
        box(a, 200, 240, 260, 50, 'none', 16, pale, 5)
        disc(a, 850, 420, 90, 'none', pale, 5)
        for t in range(0, 360, 60):
            disc(a, *polar(850, 420, t, 126), 26, 'none', pale, 5)
        box(a, 210, 780, 200, 320, 'none', 14, pale, 5)
        for v in (800, 870):
            box(a, 228, v, 164, 54, 'none', 12, pale, 4)
        for i in range(4):
            disc(a, 940 + i % 2 * 64, 1020 + i // 2 * 64, 24, 'none', pale, 5)
        stroke(a, [(150, 130), (1080, 130)], yellow, 4)
        for u in (150, 1080):
            stroke(a, [(u, 108), (u, 152)], yellow, 5)
    d.art('Plan', plan, 0)
    for x, y, t in ((320, 500, 'canapeaua\ncea mare'), (990, 625, 'aici\nmâncăm'), (580, 900, 'aici dormim'), (890, 860, 'aici ardem\nclătite')):
        d.ink(t, HAND, 56, yellow, x, y, v='middle', spacing=-.05)
    d.ink('12 m de fericire', HAND, 52, yellow, 615, 66)
    x = 1180
    d.ink('PROIECT: ACASĂ', SPACE, 50, yellow, x, 180, 'left', letters=.1)
    d.ink('Inaugurăm\ncasa nouă', SPACE, 142, pale, x, 270, 'left', spacing=-.1, maxw=820)
    d.ink('Data: 20 noiembrie 2027\nOra: 18:00\nLocul: Strada Arhitecților 3\nScara: 1 la 1', GROT_TEXT, 58, pale, x, 650, 'left', spacing=.22)
    d.ink('Aveți voie să atingeți pereții.\nVopseaua s-a uscat.', HAND, 78, yellow, x, 1110, 'left', spacing=-.02, maxw=820)
    d.save('card', 'blueprint-housewarming', 300)


@design
def home_rules():
    d = Board(POSTER, '#f5efe4')
    w, h = POSTER
    ink, brick, sage = '#33302b', '#b5543a', '#7f8f72'

    def house_(a):
        a.path('M%d 190L%d 640H110Z' % (w / 2, w - 110), brick)
        a.path('M1230 250h150v280l-150 -120Z', dark(brick, .2))
        box(a, 190, 640, w - 380, 1640, '#fffdf7', 0, ink, 0)
        for i in range(9):
            a.path('M%d %dL%d %d' % (w / 2 - i * 88, 190 + i * 53, w / 2 + i * 88, 190 + i * 53), 'none', '#ffffff', 3, .22)
        a.path(heart_path(w / 2, 500, 70), '#f5efe4')
        box(a, 100, 2280, w - 200, 24, sage)
        for x in (150, w - 150):
            for y, r in ((2190, 92), (2070, 72), (1980, 50)):
                disc(a, x, y, r, sage)
    d.art('House', house_, 0)
    rows = (('ÎN CASA ASTA', SANS, 62, sage, .3, 46), ('ne iubim', KAUSHAN, 190, brick, 0, 40), ('RÂDEM TARE', GROT, 130, ink, 0, 46), ('ne cerem iertare', PLAY_IT, 124, sage, 0, 40), ('GĂTIM PENTRU MULȚI', GROT, 96, brick, 0, 46),
            ('pierdem șosete', CAVEAT_BRUSH, 170, ink, 0, 40), ('DORMIM DUMINICA', GROT, 104, sage, 0, 46), ('și lăsăm lumina aprinsă', PLAY_IT, 92, brick, 0, 44), ('pentru cine vine târziu', GARAMOND_IT, 92, ink, 0, 0))
    d.lines(w / 2, 740, rows, maxw=1180)
    d.ink('Familia Ardelean, din 2027', SANS, 50, ink, w / 2, 2350, letters=.1)
    d.save('poster', 'home-rules', 150)
