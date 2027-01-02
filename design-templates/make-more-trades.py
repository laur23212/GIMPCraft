# More for those who sell, for small firms, for labels and tickets, and for banners. make-more-templates.py reads this file after the
# older ones, whose helpers it uses.
"""exports: the designs marked with @design, and seen_grid()
used_by: make-more-templates.py
related: farmyard.py paints the pizza, the jars and the robot, make-more-tickets.py has ticket_path(), make-more-online.py the
         sizes of banners
rules:   the words are Romanian. Firms, prices, names and telephone numbers are invented. What has to be seen of a YouTube banner is in its
         middle, 1546 x 423 pixels
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | templates for every category | created
"""

LEI = 'lei'


def hexagon(x, y, r, turn=30):
    return 'M' + 'L'.join('%.1f %.1f' % polar(x, y, k * 60 + turn, r) for k in range(6)) + 'Z'


# ---- to sell ----

@design
def pizza_poster():
    d = Board(POSTER, '#f7c53d')
    red, cream, ink = '#d5301f', '#fff6e0', '#2c1510'

    def back(a):
        sunrays(a, QX, 1240, 18, 300, 2200, '#ffd765', .5)
        box(a, 0, 2000, QW, 480, red)
        for i in range(13):
            disc(a, 67 + i * 135, 2000, 68, red)
    d.art('Rays', back, 0)
    d.ink('PIZZA', SLAB, 560, red, QX, 120, fit=1560)
    d.ink('cât roata carului', SURF, 170, ink, QX, d.last[3] + 24, maxw=1360)
    paint(d, 'pizza', QX, 1400, 1180, 'middle')
    price_burst(d, 1420, 970, 230, '#2c1510', cream, 'doar', '39 lei', None, 10)
    d.ink('Blat dospit 48 de ore, cuptor cu lemne', GROT, 84, cream, QX, 2100, maxw=1540)
    d.ink('Cuptorul Vechi  ·  Strada Morii 14  ·  0700 000 039', GROT_TEXT, 60, cream, QX, 2240, maxw=1540)
    d.ink('livrăm cât încă face aburi', HAND, 84, '#ffd765', QX, 2340)
    d.save('poster', 'pizza-poster', 150)


@design
def black_friday():
    d = Board(POST, '#0c0c0f')
    lime, white = '#d7ff3e', '#f6f5f0'
    w, h = POST

    def back(a):
        glow(a, 540, 560, 620, '#3a3a52', .7)
        for y, t, c in ((886, -4, lime), (1000, 2, white)):
            at(a, 540, y, lambda c=c: box(a, -700, -46, 1400, 92, c), 1, t)
    d.ink('BLACK', ANTON, 400, white, 540, 130, fit=960)
    d.ink('FRIDAY', ANTON, 400, white, 540, d.last[3] + 36, fit=960)
    d.art('Bands', back, 0)
    d.ink('REDUCERI  ★  REDUCERI  ★  REDUCERI', GROT, 52, '#0c0c0f', 540, 886, v='middle', maxw=1040).transform_rotate(math.radians(-4), True, 0, 0)
    d.ink('numai azi  ·  numai azi  ·  numai azi  ·  numai azi', GROT, 46, '#0c0c0f', 540, 1000, v='middle', maxw=1040).transform_rotate(math.radians(2), True, 0, 0)
    d.ink('-60%', ANTON, 220, lime, 70, 1092, 'left', tall=145)
    d.ink('la tot ce n-ai apucat\nsă cumperi la timp', GROT, 48, white, 1010, 1092, 'right', spacing=.06, maxw=520)
    d.ink('26 noiembrie  ·  magazin.exemplu.ro', GROT_TEXT, 38, white, 540, 1284, v='middle')
    d.save('instagram-post', 'black-friday')


@design
def ice_cream_poster():
    d = Board(POSTER, '#ffd9dc')
    pink, mint, ink, cream = '#ee6f86', '#8fd0bd', '#4b2432', '#fff8ef'

    def back(a):
        stripes(a, 0, 0, QW, QH, 9, '#ffe7e6')
        disc(a, 1130, 1420, 620, mint)
        p = 'M0 0H%dV330' % QW + ''.join('q%d %d %d 0' % (-73, (150, 260, 110, 210)[i % 4], -146.2) for i in range(12)) + 'Z'
        a.path(p, pink)
    d.art('Melting', back, 0)
    d.ink('Gelato', SURF, 380, cream, QX, 60, maxw=1300, tall=330)
    paint(d, 'ice-cream', 1150, 2290, 860, 'foot')
    d.ink('Azi avem', GLOOCK, 120, ink, 110, 800, 'left')
    for i, (t, c) in enumerate((('căpșuni de Ialomița', '#ee6f86'), ('vanilie adevărată', '#f0c05a'), ('ciocolată cu sare', '#7a4632'), ('fistic', '#7fae5c'), ('pepene', '#f2735f'), ('lapte cu orez', '#d9c3a4'))):
        y = 1040 + i * 128
        d.art('Dot', lambda a, y=y, c=c: disc(a, 142, y, 32, c), 0)
        d.ink(t, GROT, 62, ink, 204, y, 'left', 'middle', maxw=590)
    d.ink('o cupă', GROT_TEXT, 54, ink, 110, 1900, 'left')
    d.ink('9 lei', GLOOCK, 210, pink, 104, 1970, 'left')
    d.ink('Parcul Mare, lângă fântână, 10:00 – 22:00', GROT, 56, ink, 110, 2330, 'left', maxw=1540)
    d.save('poster', 'ice-cream-poster', 150)


@design
def lunch_menu():
    d = Board(PAGE_A4, '#f8f1e4')
    ink, red, green = '#2e2a26', '#c2412d', '#4c6b4a'
    days = (('Luni', 'Ciorbă de perișoare', 'Tocăniță de pui cu mămăligă', 'Măr copt'), ('Marți', 'Supă cremă de dovleac', 'Paste cu ciuperci', 'Chec cu cacao'), ('Miercuri', 'Borș de legume', 'Pește la cuptor, cartofi noi', 'Compot'), ('Joi', 'Supă de găluște', 'Sarmale cu smântână', 'Orez cu lapte'), ('Vineri', 'Ciorbă rădăuțeană', 'Musaca', 'Gogoși cu gem'))

    def page(a):
        gingham(a, PW, 380, 48, red, .32)
        box(a, 0, 380, PW, 14, red)
        a.path(scallop(310, 100, PW - 620, 400, 44), '#fffaf0')
        for i in range(5):
            y = 640 + i * 284
            box(a, 90, y, PW - 180, 256, '#fffdf7', 30)
            a.path('M120 %dH390V%dH120a30 30 0 0 1 -30 -30V%da30 30 0 0 1 30 -30Z' % (y, y + 256, y + 30), (red, green)[i % 2])
    d.art('Cards', page, 0)
    d.ink('Meniul zilei', SURF, 150, red, PX, 150, maxw=900)
    d.ink('12:00 – 15:30  ·  trei feluri, 38 lei', GROT, 46, ink, PX, 372, maxw=900)
    for i, (day, one, two, three) in enumerate(days):
        y = 640 + i * 284
        d.ink(day, GLOOCK, 66, '#fffaf0', 240, y + 128, v='middle', maxw=260)
        for k, (t, f, s) in enumerate(((one, GARAMOND, 62), (two, GLOOCK, 62), (three, GARAMOND_IT, 60))):
            d.ink(t, f, s, ink if k < 2 else red, 440, y + 52 + k * 76, 'left', 'middle', maxw=1060)
    d.ink('Porția de copil costă jumătate. Întrebați de varianta de post.', GROT_TEXT, 44, ink, PX, 2120, maxw=1440)
    d.ink('La Bunica Veta  ·  comenzi: 0700 000 038', GROT, 50, green, PX, 2200, maxw=1440)
    d.save('business', 'lunch-menu', 200)


@design
def salon_prices():
    d = Board(PAGE_A4, '#f3e3db')
    ink, rust, cream = '#3a2723', '#b9573f', '#fff8f1'
    groups = (('Păr', (('Tuns și coafat', '90'), ('Vopsit rădăcină', '160'), ('Balayage', '380'), ('Tratament cu keratină', '250'))), ('Bărbați și copii', (('Tuns', '60'), ('Tuns și barbă', '90'), ('Prima tunsoare', '40'))), ('Unghii', (('Manichiură simplă', '70'), ('Semipermanentă', '110'), ('Pedichiură', '120'))))

    def page(a):
        a.path('M0 0H%dV560C1240 760 900 420 520 600S120 700 0 620Z' % PW, rust)
        a.path('M0 0H%dV470C1240 670 900 330 520 510S120 610 0 530Z' % PW, '#c96a50')
        disc(a, 1310, 330, 250, '#f3e3db', opacity=.22)
    d.art('Waves', page, 0)
    paint(d, 'scissors-and-comb', 1330, 330, 430, 'middle')
    d.ink('Bucla', SURF, 260, cream, 90, 90, 'left')
    d.ink('SALON DE COAFURĂ', SANS, 44, cream, 104, 372, 'left', letters=.24)
    y = 800
    for name, rows in groups:
        d.ink(name, GLOOCK, 84, rust, 90, y, 'left')
        y += 130
        for t, p in rows:
            d.ink(t, GARAMOND, 62, ink, 90, y, 'left', 'middle')
            left = d.last[2] + 24
            d.ink(p + ' lei', GROT, 48, ink, PW - 90, y, 'right', 'middle')
            right = d.last[0] - 24
            d.art('Dots', lambda a, l=left, r=right, y=y: a.path('M%d %dH%d' % (l, y + 16, r), 'none', '#b79d92', 5, dash='1 18'), 0)
            y += 84
        y += 46
    d.ink('Programări: 0700 000 055  ·  marți – sâmbătă, 9 – 19', GROT, 46, rust, PX, 2240, v='middle', maxw=1474)
    d.save('business', 'salon-prices', 200)


@design
def back_soon():
    d = Board((1754, 1240), '#2e6f6a')
    w, h = 1754, 1240
    cream, yellow, ink = '#fff6e3', '#f8c64b', '#1e3f3d'

    def clock(a):
        frame_of(a, 50, 50, w - 100, h - 100, cream, 8, 60)
        disc(a, 480, 640, 352, yellow)
        disc(a, 480, 640, 306, cream)
        for i in range(12):
            a.path('M%.1f %.1fL%.1f %.1f' % (*polar(480, 640, i * 30, 268), *polar(480, 640, i * 30, 236 if i % 3 else 214)), 'none', ink, 16 if i % 3 == 0 else 8)
    d.art('Clock', clock, 0)
    d.art('Hours', lambda a: stroke(a, [(480, 640), polar(480, 640, -40, 140)], ink, 30), 0)
    d.art('Minutes', lambda a: (stroke(a, [(480, 640), polar(480, 640, -90, 210)], '#e0573c', 20), disc(a, 480, 640, 30, ink)), 0)
    d.ink('Revin', SURF, 230, yellow, 1270, 230, maxw=760)
    d.ink('imediat', SURF, 230, cream, 1270, 500, maxw=760)
    d.ink('Am fugit după covrigi.', GROT, 62, cream, 1270, 830, maxw=740)
    d.ink('Dacă e urgent: 0700 000 010', GROT_TEXT, 50, cream, 1270, 940, maxw=740)
    d.ink('Mută acele ceasului după nevoie.', HAND, 50, '#a9d3cc', 1270, 1060, maxw=740)
    d.save('sign', 'back-soon', 212)


# ---- logos and cards ----

@design
def bee_house():
    d = Board(LOGO, '#fff4d8')
    brown, amber = '#4a2f18', '#f2b233'

    def comb(a):
        a.path(hexagon(540, 420, 330), amber)
        a.path(hexagon(540, 420, 296), 'none', '#fff4d8', 8)
        for x, y in ((180, 210), (900, 210), (900, 630), (180, 630)):
            a.path(hexagon(x, y, 78), 'none', '#f3d48f', 10)
    d.art('Honeycomb', comb, 0)
    paint(d, 'painted-bee', 535, 425, 400, 'middle')
    d.ink('Stupina', SURF, 170, brown, 540, 768, maxw=820)
    d.ink('MIERE DIN DEALURI', SANS, 40, brown, 540, 1024, v='middle', letters=.3, maxw=820)
    d.save('logo', 'bee-house', 150)


@design
def clay_studio():
    d = Board(LOGO, '#efe2d3')
    clay, dark_, sand = '#b85f3f', '#4a2b22', '#dca98a'

    def pots(a):
        disc(a, 540, 430, 300, sand, opacity=.55)
        a.path('M430 690C300 600 330 440 420 400V320H660V400C750 440 780 600 650 690Z', clay)
        a.path('M400 320H680', 'none', dark_, 20)
        for k, v in enumerate((470, 510, 550)):
            a.path('M%d %dq%d 26 %d 0' % (360 + (0, -4, 0)[k], v, 180, 360 + (0, 8, 0)[k]), 'none', '#efe2d3', 9)
        stroke(a, [(520, 300), (510, 200), (560, 120)], dark_, 8)
        for t, k in ((-150, .34), (-40, .55), (-130, .78), (-60, .95)):
            a.leaf(520 + 20 * k, 300 - 170 * k, t, 90, dark_, .4, half=False)
    d.art('Vase', pots, 0)
    d.ink('lut', GROT, 300, dark_, 540, 760, letters=-.03, tall=170)
    d.ink('ATELIER DE CERAMICĂ', SANS, 38, clay, 540, 992, v='middle', letters=.3)
    d.save('logo', 'clay-studio', 150)


@design
def happy_paw():
    d = Board(LOGO, '#dff0ea')
    teal, coral = '#1f6b66', '#f07a5f'

    def sign(a):
        a.path(ring_path(540, 400, 310), teal)
        a.path(heart_path(540, 470, 150), '#dff0ea')
        for x, y, r, t in ((372, 330, 50, -24), (478, 240, 56, -8), (602, 240, 56, 8), (708, 330, 50, 24)):
            a.group(lambda r=r: disc(a, 0, 0, r, '#dff0ea', ry=r * 1.32), 'translate(%d %d) rotate(%d)' % (x, y, t))
        for s in (-1, 1):
            box(a, 540 - 13, 400, 26, 104, coral, 8) if s > 0 else box(a, 540 - 52, 439, 104, 26, coral, 8)
    d.art('Paw', sign, 0)
    d.ink('Lăbuța', BALOO, 210, teal, 540, 760, maxw=840)
    d.ink('cabinet veterinar', GROT, 52, coral, 540, 1002, v='middle')
    d.save('logo', 'happy-paw', 150)


@design
def robot_club():
    d = Board(LOGO, '#2b3f6b')
    yellow, white = '#ffcf4a', '#ffffff'

    def back(a):
        a.path(petal_path(540, 400, 16, 372, .05), yellow)
    d.art('Gear', back, 0)
    paint(d, 'little-robot', 545, 720, 500, 'foot')
    d.ink('Roboțel', BALOO, 180, white, 540, 780, maxw=880)
    d.ink('CLUB DE ROBOTICĂ', GROT, 46, yellow, 540, 1010, v='middle', letters=.14)
    d.save('logo', 'robot-club', 150)


@design
def card_electrician():
    d = Board(VISIT, '#17181c')
    w, h = VISIT
    yellow, white = '#ffd22e', '#f6f5f0'

    def back(a):
        poly(a, [(0, 0), (420, 0), (300, h), (0, h)], yellow)
        bolt(a, 190, 300, 190, '#17181c')
    d.art('Bolt', back, 0)
    d.ink('Gheorghe Lup', GROT, 74, white, 460, 120, 'left', maxw=540)
    d.ink('electrician autorizat', GROT_TEXT, 42, yellow, 462, 214, 'left')
    d.ink('0700 000 220', GROT, 64, white, 460, 346, 'left')
    d.ink('Tablouri, prize, urgențe\nIași și împrejurimi', GROT_TEXT, 36, '#b9bac2', 462, 434, 'left', spacing=.1)
    d.save('business', 'card-electrician', 300)


@design
def card_dentist():
    d = Board(VISIT, '#e5f4f1')
    w, h = VISIT
    teal, ink = '#2f8f8a', '#26474a'

    def back(a):
        disc(a, 850, 300, 330, '#ffffff')
        disc(a, 850, 300, 372, 'none', '#bfe3dc', 5)
        for x, y, r in ((560, 90, 26), (1000, 560, 34), (600, 520, 14)):
            a.path(star_path(x, y, r, .36, 4), '#8fd0c6')
    d.art('Circle', back, 0)
    paint(d, 'milk-tooth', 840, 300, 330, 'middle')
    d.ink('dr. Alina Stoica', GLOOCK, 62, ink, 70, 130, 'left', maxw=400)
    d.ink('medic stomatolog', GARAMOND_IT, 50, teal, 72, 216, 'left')
    d.ink('0700 000 032\nstrada Zâmbetului 3, Sibiu\ndinti@exemplu.ro', SANS, 34, ink, 72, 370, 'left', spacing=.16, maxw=430)
    d.save('business', 'card-dentist', 300)


# ---- labels and tickets ----

@design
def pantry_labels():
    d = Board(PAGE_A4, '#ffffff')
    rows = (('Zacuscă', 'de vinete și gogoșari', 'jar-of-zacusca', '#d9642c', '#fff3e6'), ('Dulceață', 'de vișine, fără sâmburi', 'jar-of-jam', '#a8243c', '#fdeef0'), ('Murături', 'castraveți cu mărar', 'jar-of-pickles', '#63802f', '#f3f7e4'), ('Miere', 'de salcâm, de la unchiul', 'painted-bee', '#b87a14', '#fff6dc'))

    def page(a):
        for i in range(8):
            c, back = rows[i // 2][3:]
            x, y = 90 + i % 2 * 752, 110 + i // 2 * 540
            a.path(notched(x, y, 722, 500, 44), back, '#c9c2ba', 2)
            a.path(notched(x + 20, y + 20, 682, 460, 38), 'none', c, 5)
            box(a, x + 270, y + 392, 390, 3, c)
    d.art('Labels', page, 0)
    for i in range(8):
        name, what, pic, c, _ = rows[i // 2]
        x, y = 90 + i % 2 * 752, 110 + i // 2 * 540
        paint(d, pic, x + 136, y + 250, 186, 'middle')
        d.ink('FĂCUT ACASĂ', SANS, 30, c, x + 465, y + 78, letters=.24)
        d.ink(name, SURF, 104, c, x + 465, y + 130, maxw=400)
        d.ink(what, GARAMOND_IT, 46, '#3f322c', x + 465, y + 276, maxw=410)
        d.ink('pus la borcan în', SANS, 28, '#3f322c', x + 465, y + 408, letters=.06)
    d.save('document', 'pantry-labels', 200)


@design
def notebook_labels():
    d = Board(PAGE_A4, '#ffffff')
    rows = (('Matematică', 'calculator', '#4f8fd0', '#eaf3fb'), ('Română', 'quill-and-ink', '#d9544a', '#fdeeec'), ('Engleză', 'globe', '#3f9a86', '#e8f5f1'), ('Științe', 'magnifying-glass', '#6fae5c', '#eef7ea'), ('Desen', 'paint-box', '#8f74c4', '#f3eefa'), ('Muzică', 'violin', '#c27a2c', '#fcf3e6'), ('Istorie', 'old-university', '#a8674a', '#f9efe9'), ('Caiet de teme', 'pencil', '#e0902c', '#fff5e3'))

    def page(a):
        for i, (_, _, c, back) in enumerate(rows):
            x, y = 90 + i % 2 * 752, 110 + i // 2 * 540
            box(a, x, y, 722, 500, back, 50, c, 8)
            a.path('M%d %dh622a50 50 0 0 1 50 50v90h-722v-90a50 50 0 0 1 50 -50Z' % (x + 50, y), c)
            for k in range(3):
                box(a, x + 50, y + 258 + k * 90, 400, 3, c)
    d.art('Labels', page, 0)
    for i, (name, pic, c, _) in enumerate(rows):
        x, y = 90 + i % 2 * 752, 110 + i // 2 * 540
        d.ink(name, BALOO, 88, '#ffffff', x + 361, y + 72, v='middle', maxw=640)
        for k, t in enumerate(('Numele', 'Clasa', 'Școala')):
            d.ink(t, GROT_TEXT, 32, c, x + 50, y + 266 + k * 90, 'left')
        paint(d, pic, x + 590, y + 330, 220 if pic not in ('pencil', 'violin') else 190, 'middle')
    d.save('document', 'notebook-labels', 200)


@design
def museum_ticket():
    d = Board(TICKET, '#d9d4c7')
    w, h = TICKET
    ink, red, cream = '#1f2a3a', '#c8452e', '#f7f1e3'

    def paper(a):
        a.path(ticket_path(w, h, 30, 1480), cream)
        clipped(a, ticket_path(w, h, 30, 1480), lambda: (box(a, 30, 30, 640, h - 60, ink), [disc(a, 350, 400, r, 'none', '#e6b85c', 5) for r in (300, 262, 120)], [a.path('M%.1f %.1fL%.1f %.1f' % (*polar(350, 400, i * 30, 250), *polar(350, 400, i * 30, 214)), 'none', '#e6b85c', 14 if i % 3 == 0 else 6) for i in range(12)], stroke(a, [(350, 400), polar(350, 400, -130, 130)], cream, 20), stroke(a, [(350, 400), polar(350, 400, -60, 190)], cream, 13), disc(a, 350, 400, 20, red)))
        a.path('M1480 110V690', 'none', ink, 5, dash='4 20')
        a.group(lambda: barcode(a, 0, 0, 540, 110, ink), 'translate(1910 130) rotate(90)')
    d.art('Ticket', paper, 0)
    d.ink('BILET DE INTRARE', SANS, 40, red, 740, 130, 'left', letters=.26)
    d.ink('Muzeul\nCeasurilor', GLOOCK, 170, ink, 734, 210, 'left', spacing=-.1, maxw=690)
    d.ink('O oră aici ține cât vrei tu.', GARAMOND_IT, 60, ink, 740, 560, 'left', maxw=690)
    d.ink('Adult  ·  30 lei', GROT, 46, red, 740, 650, 'left')
    d.ink('ETAJUL', SANS, 30, ink, 1640, 180, letters=.2)
    d.ink('2', GLOOCK, 210, red, 1640, 236)
    d.ink('Seria C\nnr. 00412', GROT, 42, ink, 1640, 500, spacing=.1)
    d.save('ticket', 'museum-ticket', 300)


@design
def homemade_wine():
    d = Board((1050, 1400), '#f7efde')
    w, h = 1050, 1400
    wine, ink, gold = '#6b1f3a', '#3a2a26', '#b98a3a'

    def label(a):
        box(a, 0, 0, w, 34, wine)
        box(a, 0, h - 34, w, 34, wine)
        frame_of(a, 60, 84, w - 120, h - 168, gold, 4)
        frame_of(a, 76, 100, w - 152, h - 200, gold, 1.6)
        ornament(a, w / 2, 950, 520, gold)
    d.art('Label', label, 0)
    paint(d, 'grapes', w / 2, 140, 250)
    d.ink('Vinul lui', GARAMOND_IT, 90, ink, w / 2, 540)
    d.ink('Tataia', BLACKLETTER, 260, wine, w / 2, 650, maxw=820)
    d.ink('ROȘU DE CASĂ  ·  2026', SANS, 42, ink, w / 2, 1010, letters=.2)
    d.ink('Călcat cu picioarele, păzit de motan,\ngustat „doar ca să vedem”.', GARAMOND_IT, 48, ink, w / 2, 1100, spacing=0, maxw=840)
    d.ink('0,75 l   ·   se bea cu prieteni', SANS, 32, gold, w / 2, 1256, letters=.08)
    d.save('ticket', 'homemade-wine', 300)


@design
def luggage_tag():
    d = Board(TAG, '#f6e7d2')
    w, h = TAG
    teal, orange, cream = '#23646b', '#e9793c', '#fff8ea'

    def tag(a):
        a.path('M150 60H%dL%d 200V%dA70 70 0 0 1 %d %dH130A70 70 0 0 1 60 %dV200Z' % (w - 150, w - 60, h - 130, w - 130, h - 60, h - 130), teal)
        disc(a, w / 2, 160, 52, '#f6e7d2', orange, 14)
        clipped(a, box_path(60, 1330, w - 120, 50), lambda: [poly(a, [(60 + i * 60, 1330), (120 + i * 60, 1330), (70 + i * 60, 1380), (10 + i * 60, 1380)], orange if i % 2 else cream) for i in range(-1, 15)])
        for k in range(3):
            box(a, 130, 1000 + k * 110, w - 260, 3, cream)
    d.art('Tag', tag, 0)
    paint(d, 'suitcase', w / 2, 260, 440)
    d.ink('Valiza asta', SURF, 110, cream, w / 2, 660, maxw=680)
    d.ink('e a mea.', SURF, 110, '#ffc48f', w / 2, 812, maxw=680)
    for k, t in enumerate(('nume', 'telefon', 'dacă o găsiți, duceți-o la')):
        d.ink(t, GROT_TEXT, 32, '#a9d0cf', 130, 1010 + k * 110, 'left')
    d.save('ticket', 'luggage-tag', 300)


# ---- banners and wallpapers ----

@design
def youtube_science():
    d = Board(YOUTUBE, '#221a4f')
    w, h = YOUTUBE
    yellow, pink, mint = '#ffd84d', '#ff6f91', '#68e0c3'

    def space(a):
        box(a, 0, 0, w, h, gradient(a, ('#171240', '#33246e', '#5a3390')))
        for _ in range(150):
            disc(a, a.r.uniform(0, w), a.r.uniform(0, h), a.r.uniform(1.5, 5), '#ffffff', opacity=a.r.uniform(.3, .9))
        for x, y, r, c in ((260, 1180, 420, '#3f2c84'), (2380, 180, 360, '#6a3fa0')):
            disc(a, x, y, r, c)
        for i, r in enumerate((60, 30, 44)):
            disc(a, 180 + i * 120, 1060 + i * 90, r, '#4f3a9a')
    d.art('Space', space, 0)
    paint(d, 'ringed-planet', 2120, 320, 560, 'middle')
    paint(d, 'laboratory-glass', 400, 760, 520, 'middle')
    paint(d, 'little-rocket', 1930, 740, 290, 'middle')
    d.ink('De ce,', GROT, 190, '#ffffff', 700, 560, 'left')
    d.ink('totuși?', GROT, 190, yellow, d.last[2] + 50, 560, 'left')
    d.ink('știință pentru oameni curioși, în fiecare marți', GROT_TEXT, 50, mint, 706, 812, 'left', maxw=1050)
    d.save('banner', 'youtube-science')


@design
def facebook_cakes():
    d = Board(FACEBOOK, '#fde6e4')
    w, h = FACEBOOK
    wine, pink = '#7c2b3e', '#ee8f9f'

    def back(a):
        gingham(a, w, h, 60, pink, .16)
        a.path(scallop(70, 190, 900, 540, 50), '#fffaf6')
        box(a, 0, 800, w, 124, '#f6c3c6')
        for i in range(21):
            disc(a, i * 82, 800, 41, '#f6c3c6')
    d.art('Cloth', back, 0)
    paint(d, 'chocolate-cake', 1480, 830, 320, 'foot')
    paint(d, 'birthday-cake', 1210, 850, 480, 'foot')
    paint(d, 'cupcake-candle', 1540, 860, 150, 'foot')
    d.ink('Torturi de casă', SURF, 140, wine, 520, 260, maxw=780)
    d.ink('cu unt adevărat și nume scrise de mână', GARAMOND_IT, 52, wine, 520, 460, maxw=780)
    d.ink('Comenzi cu 3 zile înainte', GROT, 44, '#d4586f', 520, 556)
    d.ink('0700 000 077', GROT, 62, wine, 520, 624)
    d.save('banner', 'facebook-cakes')


@design
def linkedin_teacher():
    d = Board(LINKEDIN, '#24473f')
    w, h = LINKEDIN
    cream, yellow = '#f8f1e0', '#f5c653'

    def back(a):
        for _ in range(18):
            box(a, a.r.uniform(-50, w), a.r.uniform(0, h), a.r.uniform(160, 400), a.r.uniform(20, 60), '#ffffff', 30, opacity=.025, turn=a.r.uniform(-10, 10))
        box(a, 0, h - 26, w, 26, '#b98552')
        for i in range(4):
            a.path(star_path(760 + i * 62, 300, 19), 'none', yellow, 4)
    d.art('Board', back, 0)
    d.ink('Predau. Și învăț în fiecare zi.', GLOOCK, 74, cream, 470, 96, 'left', maxw=820)
    d.ink('profesoară de biologie  ·  mentor  ·  12 ani la catedră', GROT_TEXT, 32, yellow, 474, 204, 'left', maxw=820)
    paint(d, 'books-green', 1420, h - 24, 190, 'foot')
    paint(d, 'apple', 1425, 196, 84, 'middle')
    d.save('banner', 'linkedin-teacher')


@design
def desktop_april():
    d = Board(WIDE, '#f6e9dc')
    w, h = WIDE
    ink, green = '#3b4a44', '#6f9a80'

    def land(a):
        box(a, 0, 0, w, h, gradient(a, ('#cfe4ea', '#f3eadb', '#fbdcc6')))
        disc(a, 560, 560, 130, '#fff3d6')
        for y, hh, c in ((640, 120, '#b9d2c4'), (740, 100, '#93b9a0'), (850, 90, '#6f9a80'), (960, 60, '#4f7d66')):
            hills(a, y, hh, c, 4, h, y / 90)
        firs(a, 620, 1010, 210, '#3f6a56', 7)
        box(a, 0, 1010, w, 80, '#3f6a56')
    d.art('Hills', land, 0)
    d.art('Calendar card', lambda a: box(a, 1240, 120, 560, 600, '#fffdf8', 36, opacity=.86), 0)
    d.ink('aprilie', SURF, 96, green, 1520, 156)
    month_grid(d, 2027, 4, 1280, 300, 480, 380, GROT_TEXT, 36, ink, green, GROT, sunday='#d9705f')
    d.ink('Un lucru pe rând.', GARAMOND_IT, 72, ink, 120, 120, 'left')
    d.save('banner', 'desktop-april')


@design
def phone_peonies():
    d = Board(STORY_PAGE, '#2f3f3a')
    w, h = STORY_PAGE
    cream = '#f9efe2'

    def back(a):
        box(a, 0, 0, w, h, gradient(a, ('#22332f', '#35504a', '#22332f')))
        disc(a, 540, 1000, 330, 'none', '#d9b26a', 4)
        disc(a, 540, 1000, 312, 'none', '#d9b26a', 1.6)
    d.art('Ring', back, 0)
    for n, x, y, s in (('dark-branch', 250, 1480, 460), ('green-branch', 850, 1500, 460), ('eucalyptus-branch', 180, 1700, 460), ('one-peony', 300, 1660, 420), ('one-cream-rose', 640, 1740, 400), ('one-peach-peony', 920, 1650, 380), ('one-wine-rose', 560, 1500, 240), ('babys-breath', 950, 1420, 220), ('one-blossom', 420, 1440, 150)):
        paint(d, n, x, y, s, 'middle')
    d.ink('crește', VIBES, 170, cream, 540, 880, maxw=560)
    d.ink('ÎN RITMUL TĂU', SANS, 38, '#e3c384', 540, 1090, letters=.3)
    d.save('story', 'phone-peonies')


@design
def stream_thanks():
    d = Board(WIDE, '#1b1638')
    w, h = WIDE
    pink, cyan, white = '#ff5fa2', '#5be3f0', '#ffffff'

    def back(a):
        box(a, 0, 0, w, h, gradient(a, ('#1b1638', '#3a1f5e', '#6a2a6e')))
        for i in range(12):
            glow(a, a.r.uniform(0, w), a.r.uniform(0, h), a.r.uniform(60, 200), a.r.choice((pink, cyan)), .22)
        frame_of(a, 150, 400, 760, 428, cyan, 8, 30)
        box(a, 150, 400, 760, 428, '#0f0c22', 30, opacity=.55)
        for i in range(3):
            box(a, 1020, 400 + i * 150, 750, 128, '#ffffff', 30, opacity=.1)
        for i, c in enumerate((pink, cyan, '#ffd84d')):
            disc(a, 1100, 464 + i * 150, 38, c)
        a.path(heart_path(1100, 466, 20), white)
        a.path(star_path(1100, 614, 24), '#1b1638')
        icon(a, 'play', 1100, 764, 18, '#1b1638')
    d.art('Screen', back, 0)
    layer = d.ink('Gata pe azi!', BALOO, 220, white, w / 2, 110, maxw=1500)
    d.shadow(layer, 0, 0, pink, 24, .9, 4)
    for i, (k, v) in enumerate((('Mulțumesc', 'celor 312 care au stat până la capăt'), ('Joi, ora 20', 'încercăm din nou nivelul 7'), ('Urmărește', 'momentele bune apar mâine'))):
        d.ink(k, GROT, 42, white, 1170, 442 + i * 150, 'left', 'middle')
        d.ink(v, GROT_TEXT, 32, '#d8cdf0', 1170, 490 + i * 150, 'left', 'middle', maxw=570)
    d.ink('Aici merge ultimul tău clip', GROT_TEXT, 36, cyan, 530, 614, v='middle')
    d.ink('@numele_tau', GROT, 46, white, w / 2, 940, v='middle')
    d.save('banner', 'stream-thanks')
