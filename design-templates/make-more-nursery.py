# For the nursery and the kindergarten: on the wall, at the door, for the parents and on the table. make-more-templates.py reads this file.
"""exports: the designs marked with @design, and panel(), table(), sheet_head()
used_by: make-more-templates.py, make-more-school.py, make-more-campus.py
related: classroom.py paints the toys, the bus and the school things
rules:   the words are Romanian, names and places are invented. What hangs on a wall is large, what is written on has room for a pen:
         rows of 70 or more at 200 dpi
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | school templates | created
"""

GW, GH = POSTER
GX = GW / 2
CRAYON = ('#ee6b5f', '#f2975a', '#f0b429', '#6fae5c', '#4f8fd0', '#8f74c4')


def panel(a, x, y, w, h, color, r=40, edge=None, width=5, drop=None):
    """A card with a flat shadow"""
    if drop:
        box(a, x + 8, y + 12, w, h, drop, r)
    box(a, x, y, w, h, color, r, edge, width if edge else 0)


def table(a, x, y, widths, rows, high, line, head=None, head_high=None, back='#ffffff', stripe=None, width=3, r=18):
    """The lines of a table. widths: of the columns. head: the color of its first row"""
    w, hh = sum(widths), head_high or (high if head else 0)
    h = hh + rows * high

    def inner():
        box(a, x, y, w, h, back)
        if stripe:
            for i in range(0, rows, 2):
                box(a, x, y + hh + i * high, w, high, stripe)
        if head:
            box(a, x, y, w, hh, head)
        u = x
        for c in widths[:-1]:
            u += c
            box(a, u - width / 2, y, width, h, line)
        for i in range(0 if head else 1, rows):
            box(a, x, y + hh + i * high - width / 2, w, width, line)
    clipped(a, box_path(x, y, w, h, r), inner)
    frame_of(a, x, y, w, h, line, width, r)
    return y + h


def heads(d, x, y, widths, high, words, font_name, size, ink):
    """The words in the middle of the columns of one row"""
    for c, word in zip(widths, words):
        if word:
            d.ink(word, font_name, size, ink, x + c / 2, y + high / 2, v='middle', maxw=c - 20)
        x += c


def field(d, label, x, y, w, ink, line, font_name=GROT_TEXT, size=42):
    """A word and a line to write on behind it"""
    d.ink(label, font_name, size, ink, x, y, 'left', 'foot')
    u = d.last[2] + 16
    d.rect(u, y + 2, x + w - u, 3, line, 'Line')


def tick(a, x, y, s, color, back='#ffffff'):
    box(a, x, y, s, s, back, s * .22, color, max(3, s * .08))


# ---- nursery ----

@design
def nursery_day_sheet():
    d = Board(PAGE_A4, '#fff8ec')
    ink, teal, coral, line = '#40474a', '#3f9a93', '#e8735f', '#d9cdb8'

    def page(a):
        box(a, 0, 0, PW, 500, '#bfe3dc')
        for i in range(9):
            disc(a, i * 210, 510, 120, '#fff8ec')
        for y, h in ((610, 540), (1190, 330), (1560, 330), (1930, 300)):
            panel(a, 90, y, PW - 180, h, '#ffffff', 34, line, 4)
        for i in range(4):
            box(a, 480, 700 + i * 106, 1020, 3, line)
            for k in range(3):
                disc(a, 1130 + k * 150, 660 + i * 106, 28, '#ffffff', teal, 5)
        for i in range(5):
            disc(a, 560 + i * 200, 1400, 62, ('#fbd250', '#fbd250', '#f5c3a0', '#a9c7de', '#c9b6e4')[i], ink, 4)
            for k in (-1, 1):
                disc(a, 560 + i * 200 + k * 20, 1388, 6, ink)
            m = (26, 12, 0, -16, 0)[i]
            if i == 4:
                stroke(a, [(740 + 620 - 24, 1386), (740 + 620 - 12, 1392)], ink, 5)
            a.path('M%d %dq26 %d 52 0' % (534 + i * 200, 1416 - min(0, m) / 2, m), 'none', ink, 6)
        for k in range(3):
            box(a, 130, 2040 + k * 66, PW - 260, 3, line)
    d.art('Sheet', page, 0)
    paint(d, 'little-chick', 250, 110, 250)
    d.ink('Ziua mea la creșă', BALOO, 138, ink, 950, 130, maxw=1100)
    d.ink('un bilețel pentru mama și tata', HAND, 68, teal, 950, d.last[3] + 26)
    field(d, 'Eu sunt', 110, 570, 760, ink, ink)
    field(d, 'Data', 930, 570, 600, ink, ink)
    d.ink('Am mâncat', BALOO, 58, coral, 130, 636, 'left')
    for i, w in enumerate(('Micul dejun', 'Gustarea', 'Prânzul', 'După somn')):
        d.ink(w, GROT_TEXT, 44, ink, 480, 660 + i * 106, 'left', 'middle')
    for k, w in enumerate(('puțin', 'jumătate', 'tot')):
        d.ink(w, GROT_TEXT, 36, teal, 1130 + k * 150, 1094, v='middle')
    paint(d, 'lunch-plate', 260, 760, 250)
    d.ink('Am fost', BALOO, 58, coral, 130, 1216, 'left')
    for i, w in enumerate(('vesel', 'liniștit', 'obosit', 'trist', 'somnoros')):
        d.ink(w, GROT_TEXT, 36, ink, 560 + i * 200, 1480, v='middle')
    d.ink('Am dormit', BALOO, 58, coral, 130, 1586, 'left')
    paint(d, 'little-bed', 300, 1676, 300)
    field(d, 'de la ora', 560, 1720, 420, ink, ink)
    field(d, 'până la ora', 1020, 1720, 480, ink, ink)
    field(d, 'Scutec schimbat la', 560, 1830, 940, ink, ink)
    d.ink('Vă mai spunem că...', BALOO, 58, coral, 130, 1950, 'left')
    d.ink('Mâine, vă rugăm să aduceți: ______________________', GROT_TEXT, 42, ink, PW / 2, 2272, v='middle', maxw=1400)
    d.save('document', 'nursery-day-sheet', 200)


@design
def nursery_routine():
    d = Board(POSTER, '#dff0ee')
    ink, coral = '#3b4650', '#e8735f'
    rows = (('7:30', 'Bună dimineața!', 'pupici la ușă și papuci', 'smiling-sun', '#fff0c4'), ('8:30', 'Micul dejun', 'lăptic, pâine, fructe', 'apple', '#fbdcd6'), ('9:30', 'Joacă și cântece', 'turnuri, trenulețe, tobe', 'stacking-rings', '#dfeed6'),
            ('10:30', 'Afară, la aer', 'nisip, frunze, bălți', 'toy-train', '#d3e6f6'), ('12:00', 'Prânzul', 'mâncăm singuri, cu lingura', 'lunch-plate', '#fff0c4'), ('13:00', 'Somnul', 'șșșt...', 'little-bed', '#e4dcf3'), ('16:00', 'Vin părinții!', 'cea mai frumoasă oră', 'backpack', '#fbdcd6'))

    def page(a):
        for i in range(0, GW, 110):
            for j in range(0, GH, 110):
                disc(a, i + 55, j + 55, 9, '#ecf7f5')
        for i, r in enumerate(rows):
            panel(a, 120, 480 + i * 270, GW - 240, 240, r[4], 60, drop='#c3dedb')
            box(a, 120, 480 + i * 270, 330, 240, '#ffffff', 60)
    d.art('Seven rows', page, 0)
    d.ink('Ziua noastră la creșă', BALOO, 172, ink, GX, 120, maxw=1480)
    d.ink('în fiecare zi la fel, ca să știm ce urmează', HAND, 84, coral, GX, d.last[3] + 36)
    for i, (hour, what, small, thing, _) in enumerate(rows):
        y = 600 + i * 270
        d.ink(hour, BALOO, 112, coral, 285, y, v='middle', maxw=270)
        d.ink(what, BALOO, 92, ink, 510, y - 34, 'left', 'middle', maxw=720)
        d.ink(small, GROT_TEXT, 46, ink, 512, y + 58, 'left', 'middle', maxw=720)
        paint(d, thing, GW - 320, y, {'stacking-rings': 150, 'backpack': 170, 'apple': 160, 'toy-train': 300, 'little-bed': 270}.get(thing, 200), 'middle')
    d.save('poster', 'nursery-routine', 150)


@design
def group_door_sign():
    d = Board(BIG_SIGN, '#cfe8f3')
    w, h = BIG_SIGN
    ink, yellow, coral = '#4a3b2c', '#f7c548', '#e8735f'

    def page(a):
        box(a, 0, 0, w, h, gradient(a, ('#bfe1f2', '#e6f4f6'), 90))
        for x, y, s in ((260, 230, 250), (2110, 300, 290), (1250, 130, 200)):
            cloud(a, x, y, s, '#ffffff')
        hills(a, 1240, 60, '#b9d99a', 4, h)
        hills(a, 1420, 50, '#94c378', 5, h, 1.1)
        bunting(a, -40, 40, w + 40, 40, 130, 15, CRAYON[:5], '#8a6f5c', 100, 7)
        a.path(scallop(560, 420, 1280, 660, 90), '#fffdf4')
    d.art('Meadow', page, 0)
    paint(d, 'little-chick', 330, 1560, 470, 'foot')
    paint(d, 'little-chick', w - 330, 1560, 470, 'foot', flip=True)
    paint(d, 'one-daisy', 700, 1400, 120, 'middle')
    paint(d, 'one-daisy', 1730, 1480, 150, 'middle')
    d.ink('GRUPA', GROT, 90, coral, w / 2, 510, letters=.34)
    d.ink('Puișorilor', BALOO, 300, ink, w / 2, 620, maxw=1120)
    d.ink('1 – 2 ani', BALOO, 110, coral, w / 2, 890, maxw=900)
    d.ink('Ne descălțăm la ușă și intrăm cu pași de pui.', GROT_TEXT, 76, ink, w / 2, 1190, v='middle', maxw=1060)
    d.ink('Educatoare: Mihaela și Corina', HAND, 104, '#ffffff', w / 2, 1580, v='middle')
    d.save('sign', 'group-door-sign', 76)


@design
def color_cards():
    d = Board(PAGE_A4, '#ffffff')
    cards = (('roșu', '#e2493f', 'apple', 420), ('galben', '#f2b824', 'rubber-duck', 470), ('albastru', '#3f83c8', 'footprints-blue', 420), ('verde', '#5a9e4b', 'monstera', 430))

    def cells(a):
        for i, (_, c, _, _) in enumerate(cards):
            x, y = i % 2 * PW / 2, i // 2 * PH / 2
            box(a, x + 36, y + 36, PW / 2 - 72, PH / 2 - 72, c, 60)
            disc(a, x + PW / 4, y + 480, 320, '#fffdf6')
        a.path('M%.1f 0V%dM0 %.1fH%d' % (PW / 2, PH, PH / 2, PW), 'none', '#b9b9b9', 2, dash='10 12')
    d.art('Four cards', cells, 0)
    for i, (word, _, thing, size) in enumerate(cards):
        x, y = (i % 2 + .5) * PW / 2, i // 2 * PH / 2
        paint(d, thing, x, y + 480, size, 'middle')
        d.ink(word, BALOO, 190, '#ffffff', x, y + 970, v='middle', maxw=640)
    d.save('document', 'color-cards', 200)


@design
def settling_in_guide():
    d = Board(PAGE_A4, '#fdf6ee')
    ink, sage, clay = '#3f463c', '#7f9b72', '#cf7355'
    days = (('Ziua 1', '30 de minute, împreună cu mama sau tata. Ne uităm, pipăim, plecăm.'), ('Ziua 2', 'O oră. Părintele stă pe scaun, copilul explorează.'), ('Ziua 3', 'Prima despărțire: zece minute. Spuneți „pa”, nu dispăreți.'), ('Ziua 4', 'Până la prânz. Jucăria preferată vine și ea.'), ('Ziua 5', 'Prânz și, poate, primul somn. Sunați oricând.'))

    def page(a):
        box(a, 0, 0, 560, PH, '#dfe8d5')
        a.path(arch(70, 130, 420, 640), '#fdf6ee')
        for i in range(5):
            disc(a, 690, 765 + i * 215, 62, clay if i == 0 else sage)
            if i < 4:
                stroke(a, [(690, 845 + i * 215), (690, 900 + i * 215)], sage, 6, 1, '2 14', False)
        panel(a, 620, 1830, 940, 380, '#ffffff', 36, sage, 4)
    d.art('Page', page, 0)
    paint(d, 'teddy-sitting', 280, 730, 340, 'foot')
    d.ink('Prima\nsăptămână\nla creșă', GLOOCK, 120, ink, 630, 130, 'left', spacing=-.04, maxw=940)
    d.ink('un plan blând, pentru copii și pentru părinți', GARAMOND_IT, 54, clay, 634, d.last[3] + 24, 'left', maxw=920)
    for i, (day, text) in enumerate(days):
        y = 765 + i * 215
        d.ink(str(i + 1), GLOOCK, 74, '#ffffff', 690, y, v='middle')
        d.ink(day, GLOOCK, 56, ink, 790, y - 70, 'left')
        words, cut = text.split(' '), ['']
        for w in words:
            cut[-1:] = [cut[-1] + w + ' '] if len(cut[-1] + w) < 40 else [cut[-1], w + ' ']
        d.ink('\n'.join(c.strip() for c in cut), GARAMOND, 46, ink, 790, y, 'left', maxw=780)
    d.ink('În ghiozdănel', GLOOCK, 62, clay, 670, 1866, 'left')
    d.ink('•  două rânduri de haine\n•  papuci cu nume\n•  scutece și șervețele', GARAMOND, 48, ink, 670, 1960, 'left', spacing=.1)
    d.ink('•  păturica lui\n•  o poză cu familia\n•  răbdare', GARAMOND, 48, ink, 1170, 1960, 'left', spacing=.1)
    d.ink('Dacă plânge', GLOOCK, 62, clay, 280, 870)
    d.ink('E normal. Plânsul\nspune „te iubesc”,\nnu „mă doare”.\n\nÎl luăm în brațe,\nîi cântăm și vă\ntrimitem o poză\nimediat ce râde.', GARAMOND_IT, 50, ink, 280, 970, spacing=.06, maxw=480)
    paint(d, 'baby-rattle', 280, 1540, 220)
    d.ink('Creșa Norișor\n0700 000 000', SANS, 44, ink, 280, 2030, spacing=.1)
    d.save('document', 'settling-in-guide', 200)


@design
def nursery_enrolment():
    d = Board(POSTER, '#fbd9c9')
    ink, coral, teal = '#45362f', '#e05f4d', '#2f8f8a'

    def page(a):
        disc(a, GX, 1060, 760, '#fff6e8')
        for i, c in enumerate(('#f7c548', '#7cc0b6', '#f2975a')):
            a.path('M%d %dA%d %d 0 0 1 %d %d' % (GX - 760 + i * 46, 1060, 760 - i * 46, 760 - i * 46, GX + 760 - i * 46, 1060), 'none', c, 46)
        box(a, 0, 1840, GW, GH - 1840, '#fff6e8')
        for i in range(10):
            disc(a, 88 + i * 176, 1840, 96, '#fff6e8')
    d.art('Rainbow', page, 0)
    d.ink('S-au deschis', HAND, 120, ink, GX, 480)
    d.ink('înscrierile\nla creșă', BALOO, 300, coral, GX, 620, spacing=-.34, maxw=990)
    paint(d, 'toy-train', GX, 1790, 1180, 'foot')
    for i, (k, v) in enumerate((('1 – 3 ani', 'grupe de 8 copii'), ('7:30 – 17:30', 'de luni până vineri'), ('gătim aici', 'mâncare proaspătă'))):
        x = 330 + i * 547
        d.ink(k, BALOO, 84, teal, x, 1900, maxw=480)
        d.ink(v, GROT_TEXT, 46, ink, x, 2004, maxw=480)
    d.ink('Veniți să ne cunoaștem: sâmbătă, 15 mai, între 10 și 13', GROT, 58, ink, GX, 2130, maxw=1500)
    d.ink('Creșa Trenulețul  ·  Strada Plopilor 4  ·  0700 000 000', GROT_TEXT, 48, coral, GX, 2240, maxw=1500)
    d.ink('Locurile se ocupă repede. Bebelușii cresc și mai repede.', HAND, 66, ink, GX, 2336)
    d.save('poster', 'nursery-enrolment', 150)


# ---- kindergarten ----

@design
def alphabet_poster():
    d = Board(POSTER, '#fffaf0')
    ink = '#3a3f4a'
    words = 'avion,măr,pâine,balon,casă,dovleac,elefant,fluture,gărgăriță,hartă,iepure,înger,jucărie,kiwi,lup,mașină,nor,oaie,pește,quiz,rață,soare,șarpe,tren,țestoasă,urs,vulpe,waffle,xilofon,yoga,zebră'.split(',')
    letters = 'AĂÂBCDEFGHIÎJKLMNOPQRSȘTȚUVWXYZ'

    def cells(a):
        for i in range(31):
            x, y = 97 + i % 5 * 316, 420 + i // 5 * 284
            panel(a, x, y, 296, 262, light(CRAYON[(i * 5 + i // 5) % 6], .72), 44)
    d.art('Cards', cells, 0)
    d.ink('Alfabetul', BALOO, 250, '#e8604f', 120, 80, 'left', maxw=1000)
    d.ink('31 de litere,\no mie de povești', HAND, 84, ink, 1630, 130, 'right')
    for i, (c, w) in enumerate(zip(letters, words)):
        x, y = 97 + i % 5 * 316 + 148, 420 + i // 5 * 284
        d.ink(c + ' ' + c.lower(), BALOO, 138, dark(CRAYON[(i * 5 + i // 5) % 6], .12), x, y + 168, v='foot')
        d.ink(w, GROT_TEXT, 42, ink, x, y + 215, v='middle', maxw=270)
    paint(d, 'pencils-in-mesh', 620, 2400, 150, 'foot')
    paint(d, 'abc-blocks', 960, 2400, 270, 'foot')
    paint(d, 'crayons', 1380, 2400, 220, 'foot')
    d.save('poster', 'alphabet-poster', 150)


@design
def counting_poster():
    d = Board(POSTER, '#e6f2ea')
    ink = '#37474a'
    names = ('unu', 'doi', 'trei', 'patru', 'cinci', 'șase', 'șapte', 'opt', 'nouă', 'zece')
    spots = {1: [(0, 0)], 2: [(-1, 0), (1, 0)], 3: [(-1, .6), (1, .6), (0, -.7)], 4: [(-1, -.7), (1, -.7), (-1, .7), (1, .7)], 5: [(-1, -.8), (1, -.8), (0, 0), (-1, .8), (1, .8)]}

    def sign(a, i, x, y, s, c):
        if i % 5 == 0:
            a.path(star_path(x, y, s * 1.15), c)
        elif i % 5 == 1:
            a.path(heart_path(x, y, s), c)
        elif i % 5 == 2:
            disc(a, x, y, s * .9, c)
            stroke(a, [(x, y - s * .8), (x + s * .1, y - s * 1.3)], '#7a5a3c', 7)
            a.leaf(x + s * .08, y - s * 1.05, -20, s * .7, '#6fae5c')
        elif i % 5 == 3:
            for k in range(6):
                disc(a, *polar(x, y, k * 60, s * .62), s * .36, c)
            disc(a, x, y, s * .36, '#fff3c4')
        else:
            poly(a, [(x - s, y), (x - s * 1.5, y - s * .6), (x - s * 1.5, y + s * .6)], c)
            disc(a, x, y, s * 1.05, c, ry=s * .68)
            disc(a, x + s * .55, y - s * .14, s * .12, '#ffffff')

    def page(a):
        for i in range(10):
            x, y, c = 110 + i % 2 * 782, 400 + i // 2 * 400, CRAYON[i % 6]
            panel(a, x, y, 752, 372, '#ffffff', 50, drop='#c9dfd0')
            box(a, x, y, 290, 372, light(c, .66), 50)
            n = i + 1
            places = spots[n] if n < 6 else None
            if places:
                for u, v in places:
                    sign(a, i, x + 520 + u * 110, y + 186 + v * 100, 44, c)
            else:
                top = (n + 1) // 2
                for k in range(n):
                    row, m = (0, top) if k < top else (1, n - top)
                    j = k if k < top else k - top
                    sign(a, i, x + 520 + (j - (m - 1) / 2) * 86, y + (126 if row == 0 else 250), 29 if i % 5 != 4 else 25, c)
    d.art('Ten cards', page, 0)
    d.ink('Numărăm până la 10', BALOO, 190, ink, GX, 130, maxw=1500)
    for i, name in enumerate(names):
        x, y = 110 + i % 2 * 782 + 145, 400 + i // 2 * 400
        d.ink(str(i + 1), BALOO, 230, dark(CRAYON[i % 6], .1), x, y + 156, v='middle', maxw=240)
        d.ink(name, GROT_TEXT, 50, ink, x, y + 316, v='middle')
    d.save('poster', 'counting-poster', 150)


@design
def shapes_poster():
    d = Board(POSTER, '#26365c')
    pale = '#fff6e2'
    shapes = (('cerc', 'ca luna plină'), ('pătrat', 'ca o fereastră'), ('triunghi', 'ca un acoperiș'), ('dreptunghi', 'ca o ușă culcată'), ('oval', 'ca un ou'), ('romb', 'ca un zmeu'), ('stea', 'ca pe cer'), ('inimă', 'ca o îmbrățișare'))

    def face(a, x, y, s):
        for k in (-1, 1):
            disc(a, x + k * 44 * s, y, 11 * s, '#26365c')
            disc(a, x + k * 78 * s, y + 30 * s, 17 * s, '#ffffff', opacity=.35)
        a.path('M%.1f %.1fq%.1f %.1f %.1f 0' % (x - 26 * s, y + 22 * s, 26 * s, 32 * s, 52 * s), 'none', '#26365c', 8 * s)

    def page(a):
        for _ in range(60):
            disc(a, a.r.uniform(0, GW), a.r.uniform(0, GH), a.r.uniform(3, 8), '#ffffff', opacity=.18)
        for i in range(8):
            x, y, c = 470 + i % 2 * 814, 690 + i // 2 * 480, ('#f7c548', '#ee6b5f', '#7fc48a', '#6fb4e8', '#f2975a', '#b79ae6', '#ffe08a', '#f29ab0')[i]
            if i == 0: disc(a, x, y, 140, c)
            elif i == 1: box(a, x - 132, y - 132, 264, 264, c, 14)
            elif i == 2: poly(a, [(x, y - 130), (x + 160, y + 130), (x - 160, y + 130)], c, c, 16)
            elif i == 3: box(a, x - 210, y - 120, 420, 240, c, 14)
            elif i == 4: disc(a, x, y, 200, c, ry=132)
            elif i == 5: poly(a, [(x, y - 142), (x + 135, y), (x, y + 142), (x - 135, y)], c, c, 16)
            elif i == 6: a.path(star_path(x, y, 156, .56), c, c, 18)
            else: a.path(heart_path(x, y, 145), c)
            face(a, x, y + (50 if i == 2 else -24 if i == 7 else 0), 1)
    d.art('Shapes', page, 0)
    d.ink('Formele prietene', BALOO, 210, pale, GX, 130, maxw=1480)
    d.ink('Ce forme vezi acum în jurul tău?', HAND, 88, '#f7c548', GX, d.last[3] + 24)
    for i, (w, like) in enumerate(shapes):
        x, y = 470 + i % 2 * 814, 690 + i // 2 * 480
        d.ink(w, BALOO, 78, pale, x, y + 200, v='middle')
        d.ink(like, HAND, 54, '#b9c6e6', x, y + 262, v='middle')
    d.save('poster', 'shapes-poster', 150)


@design
def feelings_poster():
    d = Board(POSTER, '#fff4e6')
    ink = '#4a3a40'
    kinds = (('vesel', '#fbd250'), ('trist', '#8fb9e0'), ('furios', '#ee7a66'), ('speriat', '#b9a3e0'), ('mirat', '#f6b27a'), ('rușinat', '#f5b3bd'), ('obosit', '#b7c4b0'), ('mândru', '#8fcf9f'), ('liniștit', '#a3dad6'))

    def page(a):
        for i, (_, c) in enumerate(kinds):
            x, y, r = 350 + i % 3 * 527, 740 + i // 3 * 560, 200
            disc(a, x + 8, y + 14, r, '#ecd9c2')
            disc(a, x, y, r, c)
            e, m = y - 30, y + 74
            def eyes(ry=20, rx=16):
                for k in (-1, 1):
                    disc(a, x + k * 66, e, rx, ink, ry=ry)
            def lids(up):
                for k in (-1, 1):
                    a.path('M%d %dq28 %d 56 0' % (x + k * 66 - 28, e, -30 if up else 24), 'none', ink, 10)
            def mouth(w, h, y_=0):
                a.path('M%d %dq%d %d %d 0' % (x - w, m + y_, w, h, 2 * w), 'none', ink, 12)
            def brows(u, v):
                for k in (-1, 1):
                    stroke(a, [(x + k * 100, e - 50 + u), (x + k * 36, e - 50 + v)], ink, 11)
            if i == 0:
                eyes(); a.path('M%d %dh150a75 78 0 0 1 -150 0Z' % (x - 75, m - 16), ink); a.path('M%d %da40 24 0 0 1 72 0Z' % (x - 36, m + 54), '#ee6b5f')
            elif i == 1:
                eyes(); mouth(54, -56, 24); brows(14, -12); a.path('M%d %dq-26 40 0 54q26 -14 0 -54Z' % (x + 84, e + 34), '#4f8fd0')
            elif i == 2:
                eyes(17); brows(-22, 20); mouth(56, -40, 26)
            elif i == 3:
                for k in (-1, 1):
                    disc(a, x + k * 66, e, 36, '#ffffff', ink, 7); disc(a, x + k * 66, e, 11, ink)
                stroke(a, [(x - 62 + j * 25, m + 16 + (12 if j % 2 else -8)) for j in range(6)], ink, 11, soft=False)
            elif i == 4:
                eyes(24, 18); disc(a, x, m + 16, 28, ink, ry=38); brows(-34, -34)
            elif i == 5:
                lids(False); mouth(30, 20, 6)
                for k in (-1, 1):
                    disc(a, x + k * 112, e + 62, 38, '#ee6b80', opacity=.55)
            elif i == 6:
                lids(False); disc(a, x, m + 14, 22, ink, ry=16)
            elif i == 7:
                lids(True); mouth(70, 66, -10); a.path(star_path(x + 136, y - 148, 60, .48), '#f7b824', '#ffffff', 7)
            else:
                lids(False); mouth(46, 34)
    d.art('Nine faces', page, 0, seed=4)
    d.ink('Cum te simți azi?', BALOO, 220, ink, GX, 120, maxw=1480)
    d.ink('Toate emoțiile au voie la grădiniță.', HAND, 92, '#e0604f', GX, d.last[3] + 24)
    for i, (w, c) in enumerate(kinds):
        d.ink(w, BALOO, 92, dark(c, .42), 350 + i % 3 * 527, 1010 + i // 3 * 560, v='middle')
    d.ink('Arată cu degetul sau pune un cârlig cu numele tău.', GROT_TEXT, 52, ink, GX, 2330, v='middle', maxw=1480)
    d.save('poster', 'feelings-poster', 150)


@design
def today_board():
    d = Board(BIG_SIGN, '#fdf0d5')
    w, h = BIG_SIGN
    ink, blue, coral, green = '#3d4450', '#3f83c8', '#e8604f', '#5a9e4b'

    def page(a):
        box(a, 0, 0, w, 330, blue)
        for i in range(7):
            panel(a, 90 + i * 320, 420, 300, 190, light(CRAYON[(i + 2) % 6], .62) if i != 2 else CRAYON[4], 40)
        for x, ww in ((90, 1070), (1240, 1070)):
            panel(a, x, 680, ww, 420, '#ffffff', 46, drop='#ead7b0')
            panel(a, x, 1170, ww, 440, '#ffffff', 46, drop='#ead7b0')
        for i in range(3):
            box(a, 150 + i * 330, 820, 290, 220, '#fdf6e6', 30, '#d9c9a4', 5)
        for i in range(4):
            x = 1375 + i * 266
            disc(a, x, 1400, 104, ('#dff0d6', '#fff0b8', '#fbdcc4', '#dcebf7')[i], green if i == 0 else '#d9c9a4', 10 if i == 0 else 4)
        # sun, cloud, rain, snow
        for k in range(12):
            stroke(a, [polar(270, 1400, k * 30, 66), polar(270, 1400, k * 30, 92)], '#f2b02c', 10)
        disc(a, 270, 1400, 54, '#f9c93f')
        cloud(a, 515, 1410, 92, '#b9cbd9')
        cloud(a, 765, 1380, 92, '#93aabf')
        for k in range(4):
            stroke(a, [(712 + k * 36, 1446), (700 + k * 36, 1490)], blue, 9)
        snowflake(a, 1010, 1400, 82, '#6fb0dc')
    d.art('Board', page, 0)
    d.ink('Astăzi este...', BALOO, 220, '#ffffff', w / 2, 165, v='middle')
    for i, day in enumerate(('luni', 'marți', 'miercuri', 'joi', 'vineri', 'sâmbătă', 'duminică')):
        d.ink(day, BALOO, 72, '#ffffff' if i == 2 else ink, 240 + i * 320, 515, v='middle', maxw=270)
    d.ink('DATA', GROT, 50, coral, 150, 724, 'left', letters=.12)
    for i, t in enumerate(('14', 'aprilie', '2027')):
        d.ink(t, BALOO, 100, ink, 295 + i * 330, 930, v='middle', maxw=260)
    d.ink('PREZENȚI', GROT, 50, coral, 1300, 724, 'left', letters=.12)
    d.ink('18', BALOO, 250, green, 1510, 930, v='middle')
    d.ink('copii la grădiniță\n2 au rămas acasă', GROT_TEXT, 64, ink, 1690, 930, 'left', 'middle', spacing=.1, maxw=560)
    d.ink('VREMEA', GROT, 50, coral, 150, 1214, 'left', letters=.12)
    for i, t in enumerate(('soare', 'nori', 'ploaie', 'zăpadă')):
        d.ink(t, GROT_TEXT, 48, ink, 270 + i * 247, 1550, v='middle')
    d.ink('ANOTIMPUL', GROT, 50, coral, 1300, 1214, 'left', letters=.12)
    for i, (t, thing) in enumerate((('primăvară', 'one-tulip'), ('vară', 'smiling-sun'), ('toamnă', 'apple'), ('iarnă', 'snowy-pine'))):
        paint(d, thing, 1375 + i * 266, 1400, (60, 130, 110, 90)[i], 'middle')
        d.ink(t, GROT_TEXT, 46, ink, 1375 + i * 266, 1550, v='middle', maxw=240)
    d.save('sign', 'today-board', 76)


@design
def class_helpers():
    d = Board(POSTER, '#fbe7c6')
    ink, wood = '#4a3a2c', '#c9945c'
    jobs = (('Udă florile', 'one-daisy', 'Ilinca'), ('Așază masa', 'lunch-plate', 'Matei'), ('Sună clopoțelul', 'hand-bell', 'Sofia'), ('Strânge jucăriile', 'toy-train', 'Luca'), ('Împarte creioanele', 'crayons', 'Ana'), ('Duce cărțile', 'books-rose', 'David'))

    def page(a):
        box(a, 0, 0, GW, GH, '#f8dfb4')
        for i in range(0, GH, 124):
            box(a, 0, i, GW, 4, '#efcf9a')
        for i in range(6):
            x, y = 110 + i % 2 * 782, 560 + i // 2 * 590
            panel(a, x, y, 752, 550, '#fffdf6', 50, drop='#e0bd84')
            box(a, x + 70, y + 410, 612, 100, light(CRAYON[i], .62), 50)
            box(a, x + 346, y - 34, 60, 110, wood, 10)
            box(a, x + 352, y + 10, 48, 8, dark(wood, .3))
    d.art('Cards', page, 0)
    d.ink('Ajutoarele zilei', BALOO, 230, ink, GX, 120, maxw=1480)
    d.ink('Fiecare are o treabă importantă.', HAND, 94, '#d2563f', GX, d.last[3] + 30)
    for i, (job, thing, name) in enumerate(jobs):
        x, y = 486 + i % 2 * 782, 560 + i // 2 * 590
        paint(d, thing, x, y + 200, {'toy-train': 330, 'books-rose': 280, 'hand-bell': 210, 'crayons': 180}.get(thing, 190), 'middle')
        d.ink(job, BALOO, 74, ink, x, y + 358, v='middle', maxw=660)
        d.ink(name, HAND, 88, dark(CRAYON[i], .3), x, y + 458, v='middle')
    d.save('poster', 'class-helpers', 150)


@design
def coat_hook_labels():
    d = Board(PAGE_A4, '#ffffff')
    kids = (('Ana', 'easter-rabbit'), ('Luca', 'teddy-sitting'), ('Maria', 'elephant-sitting'), ('Andrei', 'dinosaur'), ('Sofia', 'little-chick'), ('David', 'winter-fox'), ('Ioana', 'spring-squirrel'), ('Mihai', 'autumn-hedgehog'))

    def cells(a):
        for i in range(8):
            x, y = i % 2 * PW / 2, i // 2 * PH / 4
            box(a, x + 30, y + 30, PW / 2 - 60, PH / 4 - 60, light(CRAYON[(i * 4 + i // 3) % 6], .66), 60)
            box(a, x + 54, y + 54, PW / 2 - 108, PH / 4 - 108, '#fffdf8', 44)
    d.art('Eight labels', cells, 0)
    for i, (name, thing) in enumerate(kids):
        x, y = i % 2 * PW / 2, i // 2 * PH / 4
        paint(d, thing, x + 230, y + PH / 8, 230 if thing != 'dinosaur' else 270, 'middle')
        d.ink(name, BALOO, 130, dark(CRAYON[(i * 4 + i // 3) % 6], .14), x + 565, y + PH / 8, v='middle', maxw=360)
    d.save('document', 'coat-hook-labels', 200)


@design
def kindergarten_show():
    d = Board(CARD, '#7c1f3c')
    w, h = CARD
    gold, cream, ink = '#f2c14e', '#fff6e2', '#4a2030'

    def stage(a):
        box(a, 0, 0, w, h, '#fff1d2')
        glow(a, w / 2, 900, 900, '#ffd98a', .8)
        for s in (0, 1):
            for i in range(5):
                x = i * 62
                u = (lambda v: w - v) if s else (lambda v: v)
                a.path('M%.1f 0C%.1f 700 %.1f 1200 %.1f 2100H%.1fC%.1f 1300 %.1f 700 %.1f 0Z' % (u(x), u(x + 20), u(x - 30 if x else 0), u(x * .5), u(x * .5 + 40), u(x + 26), u(x + 92), u(x + 64)), ('#a82c4c', '#8c2140')[i % 2])
        for i in range(6):
            a.path('M%d 0h270v120a135 120 0 0 1 -270 0Z' % (i * 250 - 10), ('#a82c4c', '#8c2140')[i % 2], gold, 6)
        box(a, 0, 1900, w, 200, '#8a5638')
        box(a, 0, 1890, w, 26, '#a9704a')
    d.art('Stage', stage, 0)
    d.ink('SERBAREA GRUPEI MARI', GROT, 58, '#a82c4c', w / 2, 330, letters=.1)
    d.ink('Rămas bun,\ngrădiniță!', BALOO, 210, ink, w / 2, 440, spacing=-.3, maxw=790)
    d.ink('Am învățat 12 cântece, 9 poezii\nși cum se leagă șireturile.\nVeniți să vedeți!', GROT_TEXT, 56, ink, w / 2, 900, spacing=.1, maxw=900)
    d.ink('Vineri, 11 iunie, ora 17', BALOO, 86, '#a82c4c', w / 2, 1170, maxw=940)
    d.ink('Grădinița Licurici, sala mare', GROT_TEXT, 52, ink, w / 2, 1286)
    paint(d, 'graduation-cap', w / 2, 1400, 330)
    paint(d, 'teddy-sitting', w / 2, 1940, 330, 'foot')
    d.ink('Aduceți batiste. Pentru părinți.', HAND, 78, cream, w / 2, 2010, v='middle')
    d.save('card', 'kindergarten-show', 300)


@design
def letter_tracing():
    d = Board(PAGE_A4, '#ffffff')
    ink, blue, coral, pale = '#3a4350', '#3f83c8', '#e8604f', '#b4bfca'

    def page(a):
        box(a, 70, 70, PW - 140, PH - 140, 'none', 50, '#f2c65a', 10)
        for i in range(5):
            y = 1090 + i * 220
            box(a, 130, y, PW - 260, 3, '#9fc0de')
            stroke(a, [(130, y + 66), (PW - 130, y + 66)], '#c9dcee', 3, 1, '14 14', False)
            box(a, 130, y + 132, PW - 260, 3, '#9fc0de')
        # the strokes of a large A, with their order
        pts = (((520, 420), (330, 890)), ((520, 420), (710, 890)), ((405, 720), (635, 720)))
        for p, q in pts:
            stroke(a, [p, q], '#dbe8f5', 74, soft=False)
        for p, q in pts:
            stroke(a, [p, q], blue, 7, 1, '4 20', False)
        for (p, q) in pts:
            disc(a, *p, 1, blue)
        for x, y in ((450, 440), (604, 440), (372, 690)):
            disc(a, x, y, 30, coral)
    d.art('Lines', page, 0)
    d.ink('Scriu litera A', BALOO, 140, ink, 140, 140, 'left')
    field(d, 'Numele meu:', 980, 250, 530, ink, ink)
    for i, (x, y) in enumerate(((450, 440), (604, 440), (372, 690))):
        d.ink(str(i + 1), GROT, 40, '#ffffff', x, y, v='middle')
    paint(d, 'apple', 1170, 410, 300)
    d.ink('A de la „abur”, „arici” și „acasă”.\nCe cuvânt cu A mai știi?', GROT_TEXT, 46, ink, 1170, 790, spacing=.12, maxw=700)
    for i, t in enumerate(('A  A  A  A  A  A', 'A  A  A', 'a  a  a  a  a  a  a', 'a  a  a', 'Ana  are')):
        layer = d.ink(t, 'Jost Medium', 172, pale, 150, 1090 + i * 220 + 132, 'left', 'foot', maxw=PW - 300)
    paint(d, 'pencil', 1310, 2140, 300, 'middle', turn=-8)
    d.ink('Bravo! Colorează steaua când ai terminat.', HAND, 58, coral, 140, 2205, 'left', 'middle')
    d.save('document', 'letter-tracing', 200)


@design
def hand_washing():
    d = Board(POSTER, '#d9eff6')
    ink, blue = '#2c4a5c', '#2f86b5'
    steps = ('Ud mâinile\ncu apă călduță', 'Pun săpun,\ncât o alună', 'Frec palmele\nși spun o poezie', 'Spăl între degete\nși degetul mare', 'Clătesc toată\nspuma', 'Șterg bine cu\nprosopul meu')

    def drop(a, x, y, s, c):
        a.path('M%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fZ' % (x, y - s, x + s * .2, y - s * .5, x + s * .62, y, x + s * .62, y + s * .3, s * .62, s * .62, x - s * .62, y + s * .3, x - s * .62, y, x - s * .2, y - s * .5, x, y - s), c)

    def hand(a, x, y, s, c, flip=1, turn=0):
        def one():
            for px, top, t in ((-34, -96, -14), (-12, -112, -4), (12, -110, 5), (34, -92, 15)):
                stroke(a, [(px * .9, -10), (px * 1.3, top)], c, 21)
            stroke(a, [(-34, 20), (-76, -22)], c, 22)
            box(a, -46, -30, 92, 92, c, 34)
            box(a, -34, 40, 68, 70, c, 10)
        at(a, x, y, one, s, turn, flip < 0)

    def page(a):
        bubbles_of(a, 46, ('#b9e0ee', '#c9e9f3', '#a9d6ea'), (90, 500, GW - 180, 1860), (20, 74))
        skin = ('#f2c6a4', '#e0a67c')
        for i in range(6):
            x, y = 110 + i % 2 * 782, 540 + i // 2 * 620
            panel(a, x, y, 752, 590, '#ffffff', 50, drop='#b5d8e6')
            cx, cy = x + 376, y + 190
            if i in (0, 4):
                box(a, cx - 190, cy - 130, 220, 34, '#9fb0bc', 16); box(a, cx - 2, cy - 130, 34, 66, '#9fb0bc', 10); box(a, cx - 120, cy - 166, 60, 30, '#e8604f', 12)
                for k in range(3):
                    drop(a, cx + 15 + (k - 1) * 30, cy - 20 + (k % 2) * 30, 24, '#5fb0dc')
                hand(a, cx - 40, cy + 110, .95, skin[0], 1, 60); hand(a, cx + 80, cy + 110, .95, skin[1], -1, -60)
            elif i == 1:
                hand(a, cx + 60, cy + 90, 1.2, skin[0], 1, 76)
                disc(a, cx + 40, cy + 44, 40, '#bfe6f2', blue, 4); disc(a, cx + 86, cy + 52, 26, '#dff4fa', blue, 4)
                drop(a, cx + 50, cy - 90, 34, '#7cc6e0')
            elif i == 2:
                hand(a, cx - 40, cy + 30, 1.25, skin[0], 1, 20); hand(a, cx + 40, cy + 30, 1.25, skin[1], -1, -20)
                for k in range(7):
                    disc(a, cx - 120 + k * 40, cy + 120 + (k % 2) * 16, 26, '#e6f6fb', '#9fd0e4', 4)
            elif i == 3:
                hand(a, cx - 56, cy + 30, 1.25, skin[0], 1, 34); hand(a, cx + 56, cy + 30, 1.25, skin[1], -1, -34)
                for u, v in ((-170, -60), (170, -70), (0, -120)):
                    arrow(a, [(cx + u - 34, cy + v), (cx + u, cy + v - 16), (cx + u + 34, cy + v)], blue, 9)
            else:
                box(a, cx - 170, cy - 100, 340, 210, '#f6c65a', 26); box(a, cx - 170, cy - 20, 340, 24, '#ffffff'); box(a, cx - 170, cy + 24, 340, 12, '#ffffff')
                hand(a, cx - 110, cy + 90, .9, skin[0], 1, 10); hand(a, cx + 110, cy + 90, .9, skin[1], -1, -10)
            disc(a, x + 70, y + 70, 50, blue)
    d.art('Six steps', page, 0, seed=3)
    paint(d, 'soap-bottle', 1480, 90, 340)
    d.ink('Mâini curate', BALOO, 250, ink, 110, 130, 'left', maxw=1150)
    d.ink('în șase pași și 20 de secunde', HAND, 96, blue, 116, d.last[3] + 36, 'left', maxw=1150)
    for i, t in enumerate(steps):
        x, y = 110 + i % 2 * 782, 540 + i // 2 * 620
        d.ink(str(i + 1), BALOO, 74, '#ffffff', x + 70, y + 70, v='middle')
        d.ink(t, BALOO, 60, ink, x + 376, y + 494, v='middle', spacing=-.2, maxw=680)
    d.save('poster', 'hand-washing', 150)
