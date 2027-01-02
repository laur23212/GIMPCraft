# Seating plans and table numbers, for weddings, christenings, birthdays and dinners. make-more-templates.py reads this file, it does
# not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: make-more-watercolor.py has paint(), spread() and BIG_SIGN, make-more-diplomas.py foil() and frame_of()
rules:   the words are Romanian and the guests are invented. Every table is a text of its own, so that one can be taken away or copied.
         A sign is printed 60 x 80 cm: names not smaller than 34. A table card is 5 x 7 inches
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | seating plans | created
"""

SW, SH = SIGN
SX = SW / 2
LW, LH = BIG_SIGN
TW, TH = CARD
TX = TW / 2

GUESTS = ('Ana Popa\nMihai Popa\nIoana Rusu\nVlad Rusu\nElena Toma\nDan Toma\nSara Ilie\nLuca Ilie', 'Maria Enache\nPetru Enache\nDiana Voicu\nRadu Voicu\nCarmen Stan\nPaul Stan\nIlinca Micu\nMatei Micu',
          'Irina Dobre\nVictor Dobre\nOana Lungu\nSorin Lungu\nDaria Neagu\nTudor Neagu\nEva Pavel\nFilip Pavel', 'Alina Matei\nGeorge Matei\nSimona Ene\nAndrei Ene\nLaura Radu\nCristi Radu\nMara Sava\nDavid Sava',
          'Bianca Luca\nȘtefan Luca\nCorina Olaru\nRareș Olaru\nRaluca Zamfir\nDoru Zamfir\nIza Badea\nToma Badea', 'Teodora Nistor\nEmil Nistor\nGabriela Petcu\nMarius Petcu\nAdina Coman\nLiviu Coman\nSofia Barbu\nNoah Barbu',
          'Larisa Grecu\nSilviu Grecu\nMonica Preda\nIonuț Preda\nNadia Manole\nBogdan Manole\nAmalia Tănase\nVictor Tănase', 'Roxana Iordan\nAurel Iordan\nClara Dinu\nȘerban Dinu\nDelia Albu\nCosmin Albu\nCarla Mocanu\nAlex Mocanu',
          'Viorica Sima\nNelu Sima\nAgata Florea\nHoria Florea\nLia Costin\nRemus Costin\nTeo Vasile\nAida Vasile', 'Olga Bucur\nIacob Bucur\nFlavia Cernea\nDinu Cernea\nIris Moga\nPavel Moga\nEma Lazăr\nRobert Lazăr',
          'Anca Roman\nTiberiu Roman\nJulia Marin\nOvidiu Marin\nCristina Bălan\nSebi Bălan\nMia Chiriac\nEric Chiriac', 'Valeria Crețu\nMircea Crețu\nIrma Pop\nCălin Pop\nTamara Sandu\nEdi Sandu\nZoe Anton\nMax Anton')


def tables(d, titles, x, y, across, down, title, names, n=8, gap=26, align='center', maxw=None, letters=0, spacing=.16):
    """x: the middles of the columns. title, names: font, size, color. across, down: how many, and how far apart the rows are"""
    for i, words in enumerate(titles):
        u, v = x[i % across], y + i // across * down
        d.ink(words, *title, u, v, align, letters=letters, maxw=maxw)
        d.ink('\n'.join(GUESTS[i % 12].split('\n')[:n]), *names, u, v + title[1] * .74 + gap, align, spacing=spacing, maxw=maxw)


# ---- seating plans ----

@design
def seating_peonies():
    d = Board(SIGN, '#fffdfb')
    ink, rose = '#40312f', '#b8606c'
    spread(d, 'paper-blush', 60)
    d.art('Page', lambda a: (box(a, 110, 110, SW - 220, SH - 220, '#fffdfb', opacity=.9), frame_of(a, 110, 110, SW - 220, SH - 220, '#c79a5a', 4), frame_of(a, 128, 128, SW - 256, SH - 256, '#c79a5a', 1.6)), 0)
    paint(d, 'peonies-top', 330, 20, 620)
    paint(d, 'peonies-foot', SW - 220, SH - 20, 380, 'foot')
    d.ink('Așezarea la mese', COPPER, 190, rose, 1070, 220, maxw=1150)
    d.ink('IOANA ȘI ANDREI  ·  12 IUNIE 2027', SANS, 38, ink, 1090, d.last[3] + 42, letters=.16, maxw=1000)
    tables(d, ['Masa %d' % (i + 1) for i in range(9)], (430, SX, SW - 430), 630, 3, 480, (GLOOCK, 56, rose), (GARAMOND, 43, ink), 6)
    d.save('sign', 'seating-peonies', 76)


@design
def seating_arch():
    d = Board(SIGN, '#8d9c80')
    ink, sage = '#3c4636', '#6f8062'

    def arch_(a):
        for i in range(30):
            a.path('M%d 0V%d' % (i * 64, SH), 'none', '#9dab90', 18, .5)
        a.path(arch(130, 110, SW - 260, SH - 200), '#fdfbf5')
        a.path(arch(162, 142, SW - 324, SH - 264), 'none', '#b99a5a', 4)
    d.art('Arch', arch_, 0)
    for s in (-1, 1):
        paint(d, 'eucalyptus-branch', SX + s * 560, 250, 520, flip=s > 0, turn=s * 22)
    d.ink('Găsește-ți', COPPER, 210, ink, SX, 290, maxw=900)
    d.ink('LOCUL', ROMAN, 130, sage, SX, 520, letters=.3)
    tables(d, ['MASA %d' % (i + 1) for i in range(12)], (375, 725, 1075, 1425), 780, 4, 450, (ROMAN, 40, sage), (GARAMOND, 41, ink), 6, 32, letters=.12, maxw=330)
    d.ink('Mulțumim că sunteți aici', VIBES, 72, sage, SX, 2150)
    d.save('sign', 'seating-arch', 76)


@design
def seating_black_gold():
    d = Board(SIGN, '#111317')
    gold, pale = '#dcb765', '#f4ecd9'

    def deco_(a):
        g = foil(a, 40)
        for m, w in ((56, 7), (80, 2.5)):
            frame_of(a, m, m, SW - 2 * m, SH - 2 * m, g, w)
        for x, y, t in ((80, 80, 0), (SW - 80, 80, 90), (SW - 80, SH - 80, 180), (80, SH - 80, 270)):
            for i in range(10):
                stroke(a, [(x, y), polar(x, y, t + i * 10, 250 if i % 2 else 200)], g, 3, soft=False)
            for r in (90, 150, 200):
                p = [polar(x, y, t + k * 5, r) for k in range(19)]
                stroke(a, p, g, 3)
        for s in (-1, 1):
            for i in range(5):
                stroke(a, [(SX + s * (360 - i * 46), 640 + i * 14), (SX + s * 40, 640 + i * 14)], g, 3, soft=False)
        a.path('M%d 610l44 60l-44 60l-44 -60Z' % SX, g)
        for x in (610, 1190):
            a.path('M%d 850V2180' % x, 'none', gold, 2, .5)
    d.art('Golden frame', deco_, 0)
    d.ink('SEARA DE GALĂ', DECO, 70, gold, SX, 210, letters=.34)
    d.dress(d.ink('Lista meselor', ABRIL, 200, gold, SX, 330, maxw=1240), 'GOLD')
    tables(d, ['MASA I', 'MASA II', 'MASA III', 'MASA IV', 'MASA V', 'MASA VI'], (330, SX, SW - 330), 850, 3, 670, (DECO, 58, gold), (EDIT, 50, pale), 8, 42, letters=.16, maxw=450, spacing=.0)
    d.save('sign', 'seating-black-gold', 76)


@design
def seating_hanging_cards():
    d = Board(BIG_SIGN, '#5b4535')
    ink = '#43352b'

    def wood(a):
        for i in range(8):
            y = i * LH / 8
            c = ('#6a5140', '#5f4837', '#715745', '#634b3a')[i % 4]
            box(a, 0, y, LW, LH / 8 - 5, c)
            for k in range(9):
                v = y + 16 + k * 22
                stroke(a, [(u, v + math.sin(u / 330 + k + i * 2) * 7) for u in range(-40, LW + 90, 120)], '#4a3628', 2.4, .32)
        for s in range(3):
            y = 470 + s * 395
            stroke(a, [(-20, y - 20), (600, y + 8), (1200, y + 18), (1800, y + 8), (2420, y - 20)], '#e9d7b4', 7)
    d.art('Wood and string', wood, 0)
    d.ink('Fiecare are locul lui', KAUSHAN, 190, '#fdf3e0', LW / 2, 110, maxw=1700)

    def cards(a):
        for i in range(12):
            x, y = 290 + i % 4 * 607, 478 + i // 4 * 395
            def card_():
                box(a, -245 + 8, 12, 490, 346, '#2a1c12', 6, opacity=.35)
                box(a, -245, 0, 490, 346, '#fdf8ec', 6)
                box(a, -12, -34, 24, 74, '#d9a86a', 5, '#9a6a3a', 2)
                a.path('M-12 2h24', 'none', '#9a6a3a', 3)
            at(a, x, y, card_, 1, (-1.6, 1.2, -.8, 1.8)[(i * 3) % 4])
    d.art('Cards', cards, 0)
    for i in range(12):
        x, y = 290 + i % 4 * 607, 478 + i // 4 * 395
        d.ink('Masa %d' % (i + 1), KAUSHAN, 62, '#a8552f', x, y + 52)
        g = GUESTS[i].split('\n')
        d.ink('\n'.join(g[:4]), GARAMOND, 39, ink, x - 116, y + 128, spacing=.02, maxw=220)
        d.ink('\n'.join(g[4:]), GARAMOND, 39, ink, x + 116, y + 128, spacing=.02, maxw=220)
    d.save('sign', 'seating-hanging-cards', 76)


@design
def seating_floor_plan():
    d = Board(BIG_SIGN, '#f7f4ec')
    ink, green, gold = '#2c3a35', '#3f6b5a', '#c79a41'
    x0, y0 = 1480, 850
    spots = [(1010, 420), (1420, 380), (1830, 420), (2120, 620), (1010, 860), (1010, 1300), (1420, 1390), (1830, 1300), (2120, 1090)]

    def plan(a):
        box(a, 0, 0, 720, LH, green)
        for i in range(12):
            disc(a, 0, LH, 120 + i * 80, 'none', '#ffffff', 2.5, opacity=.16)
        box(a, 790, 90, LW - 860, LH - 180, '#fffdf7', 30, '#d8cfba', 6)
        box(a, 1380, 690, 500, 330, '#efe3c8', 20, gold, 4)
        for i in range(10):
            for j in range(6):
                if (i + j) % 2:
                    box(a, 1390 + i * 48, 708 + j * 49, 48, 49, '#e4d3ad')
        for k, (x, y) in enumerate(spots):
            for t in range(8):
                u, v = polar(x, y, t * 45 + 22, 150)
                def chair():
                    box(a, -28, -22, 56, 44, '#dfe8df', 14, green, 4)
                at(a, u, v, chair, 1, t * 45 + 112)
            disc(a, x + 5, y + 7, 118, '#b8b09c', opacity=.4)
            disc(a, x, y, 116, '#ffffff', green, 6)
            disc(a, x, y, 98, 'none', gold, 2)
    d.art('Plan of the room', plan, 0)
    d.ink('Unde\nstăm?', GLOOCK, 210, '#fdf9ee', 360, 120, spacing=-.1, maxw=600)
    d.rule(360, 610, 160, gold, 5)
    d.ink('Caută numele în listă,\napoi masa pe plan.', GARAMOND_IT, 54, '#e5eee6', 360, 650)
    for i in range(9):
        g = GUESTS[i].split('\n')
        y = 830 + i * 88
        d.ink(str(i + 1), GLOOCK, 58, '#e9c77c', 110, y, 'center')
        d.ink('Familiile %s, %s,\n%s și %s' % tuple(g[k].split(' ')[1] for k in (0, 2, 4, 6)), GARAMOND, 36, '#fdf9ee', 165, y - 8, 'left', spacing=-.06)
    for i, (x, y) in enumerate(spots):
        d.ink(str(i + 1), GLOOCK, 110, green, x, y, v='middle')
    d.ink('RING DE DANS', SANS, 38, '#8a6a2a', 1630, 855, v='middle', letters=.2)
    d.save('sign', 'seating-floor-plan', 76)


@design
def seating_alphabet():
    d = Board(SIGN, '#f2efe9')
    ink, red = '#1b1b1b', '#c8402f'
    d.art('Lines', lambda a: ([box(a, x, 610, 3, 1640, '#c9c2b4') for x in (628, 1170)], box(a, 110, 540, SW - 220, 8, ink)), 0)
    d.ink('A – Z', GROT, 400, ink, 100, 130, 'left', maxw=1050)
    d.ink('Caută-te după\nnumele de familie.\nCifra este masa ta.', GROT_TEXT, 54, red, SW - 110, 250, 'right', spacing=.06)
    people = (('A', 'Albu Cosmin  8\nAlbu Delia  8\nAnton Zoe  12'), ('B', 'Badea Iza  5\nBadea Toma  5\nBarbu Sofia  6\nBălan Sebi  11\nBucur Olga  10'), ('C', 'Cernea Flavia  10\nChiriac Mia  11\nComan Adina  6\nCostin Lia  9\nCrețu Mircea  12'), ('D – E', 'Dinu Clara  8\nDobre Irina  3\nEnache Maria  2\nEne Simona  4'),
              ('F – G', 'Florea Agata  9\nFlorea Horia  9\nGrecu Larisa  7'), ('I – L', 'Ilie Sara  1\nIordan Roxana  8\nLazăr Ema  10\nLuca Bianca  5\nLungu Oana  3'), ('M – N', 'Manole Nadia  7\nMatei Alina  4\nMicu Ilinca  2\nMoga Iris  10\nNeagu Daria  3\nNistor Emil  6'), ('O – P', 'Olaru Corina  5\nPavel Eva  3\nPetcu Gabriela  6\nPopa Ana  1'),
              ('R', 'Radu Laura  4\nRoman Anca  11\nRusu Ioana  1'), ('S', 'Sandu Tamara  12\nSava Mara  4\nSima Viorica  9\nStan Carmen  2'), ('T', 'Tănase Amalia  7\nToma Elena  1\nToma Dan  1'), ('V – Z', 'Vasile Teo  9\nVoicu Diana  2\nVoicu Radu  2\nZamfir Raluca  5'))
    col, y = 0, 620
    for i, (letter, names) in enumerate(people):
        if i in (4, 8):
            col, y = col + 1, 620
        x = 110 + col * 542 + (20 if col else 0)
        d.ink(letter, GROT, 84, red, x, y, 'left')
        d.ink(names, GROT_TEXT, 42, ink, x, d.last[3] + 22, 'left', spacing=.14)
        y = d.last[3] + 62
    d.save('sign', 'seating-alphabet', 76)


@design
def seating_departures():
    d = Board(BIG_SIGN, '#16181d')
    yellow, pale = '#ffcf3f', '#f3f1ea'

    def board_(a):
        box(a, 70, 70, LW - 140, LH - 140, '#20242b', 24, '#3a404a', 6)
        for i in range(9):
            y = 490 + i * 112
            box(a, 120, y, LW - 240, 100, '#14161a' if i % 2 else '#191c21', 8)
            box(a, 120, y + 51, LW - 240, 2, '#2b3038')
        for x in (160, 210):
            disc(a, x + 20, 1560, 9, '#4fd18b' if x == 160 else yellow)
        def plane_():
            a.path('M0 -58C10 -58 14 -40 14 -20L62 14V28L14 12L10 44L26 56V64L0 57L-26 64V56L-10 44L-14 12L-62 28V14L-14 -20C-14 -40 -10 -58 0 -58Z', yellow)
        at(a, 210, 232, plane_, 1.3, 60)
    d.art('Board', board_, 0)
    d.ink('PLECĂRI SPRE PETRECERE', SAIRA, 190, yellow, 340, 150, 'left', letters=.03, maxw=1900)
    for x, w in ((160, 'MASA'), (400, 'DESTINAȚIA'), (980, 'PASAGERI'), (LW - 160, 'STARE')):
        d.ink(w, SAIRA, 54, '#9aa3b0', x, 410, 'right' if w == 'STARE' else 'left', letters=.1)
    places = ('PARIS', 'ROMA', 'LISABONA', 'ATENA', 'VIENA', 'ISTANBUL', 'PRAGA', 'NAPOLI', 'DUBROVNIK')
    for i, place in enumerate(places):
        y = 540 + i * 112
        g = GUESTS[i].split('\n')
        d.ink('%02d' % (i + 1), SAIRA, 84, yellow, 160, y, 'left', 'middle')
        d.ink(place, SAIRA, 84, pale, 400, y, 'left', 'middle', letters=.04)
        d.ink('fam. ' + ', '.join(g[k].split(' ')[1] for k in (0, 2, 4, 6)), SAIRA, 62, pale, 980, y, 'left', 'middle', letters=.02)
        d.ink(('ÎMBARCARE', 'LA TIMP', 'LA TIMP', 'ULTIMUL APEL')[i % 4], SAIRA, 58, '#4fd18b' if i % 4 else yellow, LW - 160, y, 'right', 'middle', letters=.03)
    d.ink('Ana și Victor  ·  poarta 21  ·  21 august 2027', SAIRA, 46, '#9aa3b0', LW / 2, 1540, letters=.06)
    d.save('sign', 'seating-departures', 76)


@design
def seating_teddy():
    d = Board(SIGN, '#eef4f8')
    ink, blue = '#3f4f5f', '#5f8fb4'

    def sky(a):
        for i in range(15):
            box(a, i * 120, 0, 60, SH, '#e2ecf3')
        a.path(scallop(120, 120, SW - 240, SH - 240, 62), '#fffefa')
        a.path(box_path(200, 200, SW - 400, SH - 400, 40), 'none', '#a9c7de', 4, dash='2 16')
    d.art('Stripes', sky, 0)
    paint(d, 'balloons-blue', 410, 236, 330)
    paint(d, 'balloons-blue', SW - 410, 236, 330, flip=True)
    paint(d, 'teddy-sitting', SX, 250, 380)
    d.ink('Botezul lui Matei', KAUSHAN, 150, blue, SX, 810, maxw=1200)
    d.ink('UNDE STĂM LA MASĂ', SANS, 44, ink, SX, d.last[3] + 34, letters=.3)
    tables(d, ['Ursulețul', 'Norișorul', 'Balonul', 'Steluța', 'Căluțul', 'Rățușca'], (480, SX, SW - 480), 1100, 3, 540, (KAUSHAN, 64, '#d98a5b'), (MONT, 35, ink), 8, 34, maxw=390)
    d.save('sign', 'seating-teddy', 76)


@design
def seating_lavender():
    d = Board(BIG_SIGN, '#fbf9fd')
    ink, plum = '#3e3550', '#7d68a8'
    spread(d, 'wash-lilac', 60)
    d.art('Page', lambda a: box(a, 560, 110, LW - 670, LH - 220, '#ffffff', 16, '#c9bce0', 4, .88), 0)
    paint(d, 'lavender-tall', 300, LH - 40, 720, 'foot')
    for x, y, s in ((420, 260, 130), (170, 420, 100)):
        paint(d, 'butterfly', x, y, s, 'middle', turn=12 if x > 300 else -20)
    d.ink('Bun venit la masă', VIBES, 210, plum, 1450, 190, maxw=1500)
    d.ink('IRINA & TUDOR  ·  17 IULIE 2027', SANS, 42, ink, 1450, d.last[3] + 34, letters=.22)
    tables(d, ['Masa %d' % (i + 1) for i in range(8)], (770, 1220, 1680, 2120), 620, 4, 480, (VIBES, 90, plum), (GARAMOND, 42, ink), 6, 30, maxw=390, spacing=.02)
    d.save('sign', 'seating-lavender', 76)


@design
def seating_conference_dinner():
    d = Board(SIGN, '#ffffff')
    ink, blue, sky_ = '#101a33', '#2450e0', '#e7edff'

    def shapes(a):
        box(a, 0, 0, SW, 620, blue)
        for i in range(8):
            disc(a, SW - 90, 620, 90 + i * 74, 'none', '#ffffff', 3, opacity=.5 - i * .05)
        for i in range(8):
            x, y = 110 + i % 2 * 800, 710 + i // 2 * 392
            box(a, x, y, 780, 360, sky_, 30)
            disc(a, x + 110, y + 110, 72, blue)
    d.art('Tables', shapes, 0)
    d.ink('Cina conferinței', GROT, 176, '#ffffff', 110, 150, 'left', maxw=1560)
    d.ink('Mesele sunt pe teme. Alege una sau caută-ți numele.', GROT_TEXT, 54, '#dbe4ff', 110, 370, 'left', maxw=1560)
    d.ink('Vineri, 24 septembrie, ora 20:00', GROT, 54, '#ffffff', 110, 470, 'left')
    themes = ('Orașe', 'Sănătate', 'Educație', 'Energie', 'Cultură', 'Hrană', 'Transport', 'Apă')
    for i, t in enumerate(themes):
        x, y = 110 + i % 2 * 800, 710 + i // 2 * 392
        g = GUESTS[i].split('\n')
        d.ink(str(i + 1), GROT, 88, '#ffffff', x + 110, y + 110, v='middle')
        d.ink(t, GROT, 64, ink, x + 215, y + 110, 'left', 'middle')
        d.ink('\n'.join(g[:3]), GROT_TEXT, 38, ink, x + 50, y + 204, 'left', spacing=.06, maxw=330)
        d.ink('\n'.join(g[3:6]), GROT_TEXT, 38, ink, x + 420, y + 204, 'left', spacing=.06, maxw=330)
    d.save('sign', 'seating-conference-dinner', 76)


# ---- table numbers ----

def table_word(d, word, number, font_name, size, ink, accent, y, x=None, small=(SANS, 54), letters=.4):
    x = d.w / 2 if x is None else x
    d.ink(word, *small, accent, x, y, letters=letters)
    d.ink(number, font_name, size, ink, x, d.last[3] + 60)


@design
def table_peonies():
    d = Board(CARD, '#fffdfb')
    spread(d, 'paper-blush', 50)
    paint(d, 'summer-corner', 470, -30, 1000)
    paint(d, 'summer-foot', TW - 430, TH + 20, 940, 'foot')
    d.ink('Masa', COPPER, 230, '#8a74bc', TX, 700)
    d.ink('1', BODONI, 720, '#40383a', TX, 940, maxw=900)
    d.save('card', 'table-peonies', 300)


@design
def table_deco():
    d = Board(CARD, '#0f2f2a')
    gold = '#dfbb6c'

    def fan(a):
        g = foil(a, 35)
        for m, w in ((60, 9), (88, 3)):
            frame_of(a, m, m, TW - 2 * m, TH - 2 * m, g, w)
        for y, k in ((88, 1), (TH - 88, -1)):
            for i in range(13):
                t = 12 + i * 13
                stroke(a, [polar(TX, y, k * t, 110), polar(TX, y, k * t, 400 if i % 2 else 340)], g, 6, soft=False)
            for r in (110, 250, 340):
                stroke(a, [polar(TX, y, k * (i * 6), r) for i in range(31)], g, 5)
        for s in (-1, 1):
            for i in range(4):
                stroke(a, [(TX + s * (TX - 90), 900 + i * 26), (TX + s * (420 + i * 34), 900 + i * 26), (TX + s * (420 + i * 34), 1200 - i * 26), (TX + s * (TX - 90), 1200 - i * 26)], g, 4, soft=False)
    d.art('Golden fans', fan, 0)
    d.ink('MASA', DECO, 110, gold, TX, 610, letters=.5)
    d.dress(d.ink('2', ABRIL, 720, gold, TX, 800), 'GOLD')
    d.save('card', 'table-deco', 300)


@design
def table_eucalyptus():
    d = Board(CARD, '#fdfcf8')
    ink = '#44503f'
    paint(d, 'leaf-wreath', TX, 980, 1240, 'middle')
    d.ink('MASA', ROMAN, 76, '#8a9a7c', TX, 660, letters=.5)
    d.ink('3', GLOOCK, 560, ink, TX, 800)
    d.ink('Ana & Vlad', VIBES, 130, ink, TX, 1830)
    d.save('card', 'table-eucalyptus', 300)


@design
def table_tall_number():
    d = Board(CARD, '#f4f1ea')
    ink = '#1d1d1b'
    d.ink('04', BODONI, 1500, ink, TX, TH - 130, v='foot', fit=1240)
    d.ink('masa', EDIT_IT, 360, '#b5543a', 130, 150, 'left')
    d.rect(150, 660, 4, 360, ink, 'Line')
    d.ink('Poftă bună,\nrâsete multe,\ndans obligatoriu.', GARAMOND, 76, ink, 200, 690, 'left', spacing=.06)
    d.save('card', 'table-tall-number', 300)


@design
def table_wine_label():
    d = Board(CARD, '#5a1b2c')
    wine, gold, paper = '#6e2136', '#b98a33', '#f8f0dd'

    def label(a):
        for i in range(24):
            a.path('M%d 0V%d' % (i * 66, TH), 'none', '#4d1525', 20, .5)
        a.path(notched(150, 170, TW - 300, TH - 340, 90), paper)
        a.path(notched(186, 206, TW - 372, TH - 412, 84), 'none', gold, 7)
        a.path(notched(206, 226, TW - 412, TH - 452, 80), 'none', gold, 2.5)
        for s in (-1, 1):
            a.line([(TX + s * 120, 1560), (TX + s * 300, 1530), (TX + s * 430, 1566)], 7, 2, gold)
        for i, n in enumerate((4, 3, 2, 1)):
            for k in range(n):
                x, y = TX + (k - (n - 1) / 2) * 56, 470 + i * 50
                disc(a, x, y, 30, '#7c2b48')
                disc(a, x - 9, y - 10, 8, '#c58aa0', opacity=.8)
        a.leaf(TX + 10, 440, -150, 150, '#7f9160', .6)
        a.leaf(TX + 10, 440, -36, 140, '#6a7d4e', .6)
        stroke(a, [(TX, 440), (TX + 6, 396), (TX + 34, 366)], '#8a6a3a', 9)
    d.art('Label', label, 0)
    d.ink('MASA NUMĂRUL', ROMAN, 62, wine, TX, 730, letters=.26)
    d.ink('5', ABRIL, 560, wine, TX, 860)
    d.ink('Fetească Neagră', VIBES, 150, gold, TX, 1620, maxw=980)
    d.ink('recolta 2027, servită între prieteni', GARAMOND_IT, 58, wine, TX, 1806)
    d.save('card', 'table-wine-label', 300)


@design
def table_old_book():
    d = Board(CARD, '#2f4a5c')
    gold, pale = '#e0b868', '#f3ead3'

    def cover(a):
        box(a, 0, 0, TW, TH, gradient(a, ('#243b4b', '#34536a', '#263e4f'), 20))
        g = foil(a, 50)
        frame_of(a, 90, 90, TW - 180, TH - 180, g, 10, 24)
        frame_of(a, 122, 122, TW - 244, TH - 244, g, 3, 14)
        for x, y, t in ((122, 122, 45), (TW - 122, 122, 135), (TW - 122, TH - 122, 225), (122, TH - 122, 315)):
            for k in (-34, 0, 34):
                a.leaf(*polar(x, y, t, 30), t + k, 190 if k else 240, gold, .3)
            disc(a, *polar(x, y, t, 300), 11, gold)
        for s in (-1, 1):
            for i in range(6):
                u, v = TX + s * (130 + i * 52), 1620 - math.sin(i / 5 * math.pi) * 34
                a.leaf(u, v, -90 + s * 46, 74, gold, .34)
                a.leaf(u, v, 90 - s * 46, 74, gold, .34)
            a.line([(TX + s * (110 + t * 60), 1620 - math.sin(t / 5 * math.pi) * 34) for t in range(6)], 6, 3, gold)
        a.path(heart_path(TX, 1616, 34), gold)
    d.art('Book cover', cover, 0)
    d.ink('CAPITOLUL', ROMAN, 86, gold, TX, 420, letters=.34)
    d.ink('Șase', BLACKLETTER, 520, pale, TX, 620, maxw=1060)
    d.ink('în care începe petrecerea', GARAMOND_IT, 84, gold, TX, 1210)
    d.ink('MASA 6', ROMAN, 64, pale, TX, 1740, letters=.3)
    d.save('card', 'table-old-book', 300)


@design
def table_starry():
    d = Board(CARD, '#141c3c')
    gold, pale = '#f0d28c', '#eef1ff'

    def sky(a):
        box(a, 0, 0, TW, TH, gradient(a, ('#0e1430', '#22306a', '#4a4a8c'), 80))
        for _ in range(240):
            disc(a, a.r.uniform(0, TW), a.r.uniform(0, TH), a.r.uniform(1.5, 5), '#ffffff', opacity=a.r.uniform(.3, .95))
        for x, y, r in ((210, 330, 44), (1290, 260, 34), (1330, 1500, 50), (190, 1620, 36)):
            twinkle(a, x, y, r, gold)
        disc(a, TX, 1000, 560, 'none', gold, 4)
        disc(a, TX, 1000, 584, 'none', gold, 2, opacity=.6)
        p = [(-330, -210), (-170, -310), (60, -260), (250, -330), (380, -120), (300, 120), (370, 300)]
        q = [(TX + u, 1000 + v) for u, v in p]
        stroke(a, q, pale, 2.6, .5, soft=False)
        for x, y in q:
            twinkle(a, x, y, 26, '#ffffff', .2)
    d.art('Night sky', sky, 0)
    d.ink('7', GLOOCK, 620, gold, TX, 1030, v='middle')
    d.ink('MASA', DECO, 90, pale, TX, 190, letters=.5)
    d.ink('Cassiopeia', VIBES, 190, pale, TX, 1660)
    d.ink('fiecare masă poartă numele unei constelații', GARAMOND_IT, 54, '#c9d0f2', TX, 1880)
    d.save('card', 'table-starry', 300)


@design
def table_city_postcard():
    d = Board(WIDE_CARD, '#fbf3e2')
    w, h = WIDE_CARD
    ink, red, blue = '#2c3a4a', '#c8433c', '#3f6f9a'

    def card_(a):
        for i in range(62):
            c = (red, '#fbf3e2', blue, '#fbf3e2')[i % 4]
            for y in (0, h - 52):
                poly(a, [(i * 36 - 30, y + 52), (i * 36 + 6, y + 52), (i * 36 + 24, y), (i * 36 - 12, y)], c)
        for i in range(46):
            c = (red, '#fbf3e2', blue, '#fbf3e2')[i % 4]
            for x in (0, w - 52):
                poly(a, [(x, i * 36 + 6), (x, i * 36 - 30), (x + 52, i * 36 - 12), (x + 52, i * 36 + 24)], c)
        box(a, 52, 52, w - 104, h - 104, '#fdf8ec')
        a.path('M1120 190V1310', 'none', '#cdbf9f', 4)
        a.path(box_path(1560, 190, 350, 420), '#ffffff', '#cdbf9f', 3, dash='2 12')
        for i in range(3):
            disc(a, 1440, 430, 150 - i * 22, 'none', ink, 5 if i == 0 else 3, opacity=.55)
        for i in range(5):
            stroke(a, [(1560 + k * 60, 330 + i * 46 + math.sin(k * 1.6) * 12) for k in range(8)], ink, 5, .45)
        for i in range(4):
            box(a, 1220, 820 + i * 118, 720, 3, '#cdbf9f')
    d.art('Postcard', card_, 0)
    d.picture('venice-by-night-1', 1580, 210, 310, 380, focus=(.5, .5))
    d.ink('Masa', KAUSHAN, 190, red, 590, 220)
    d.ink('8', ABRIL, 720, ink, 590, 440)
    d.ink('VENEȚIA', ROMAN, 120, blue, 590, 1130, letters=.2, maxw=900)
    d.ink('Aici ne-am plimbat prima\noară ținându-ne de mână.\nPovestiți-ne unde ați fost\nvoi, pe spatele cărții.', HAND, 92, ink, 1230, 742, 'left', spacing=.04, maxw=700)
    d.save('card', 'table-city-postcard', 300)


@design
def table_teddy():
    d = Board(CARD, '#fff9f2')
    ink, rose = '#6a4a3e', '#e0909a'

    def check(a):
        for i in range(0, TW, 100):
            box(a, i, 0, 50, TH, '#f6ccd1', opacity=.55)
        for j in range(0, TH, 100):
            box(a, 0, j, TW, 50, '#f6ccd1', opacity=.55)
        a.path(scallop(150, 150, TW - 300, TH - 300, 70), '#fffdf9')
        a.path(box_path(240, 240, TW - 480, TH - 480, 40), 'none', rose, 5, dash='2 18')
    d.art('Checks', check, 0)
    paint(d, 'pink-satin-bow', TX, 130, 400)
    paint(d, 'teddy-sitting', TX, 1850, 500, 'foot')
    d.ink('Masa', KAUSHAN, 190, rose, TX, 480)
    d.ink('9', BALOO, 560, ink, TX, 690)
    d.save('card', 'table-teddy', 300)


@design
def table_autumn():
    d = Board(CARD, '#fdf5e8')
    spread(d, 'paper-rust', 58)
    paint(d, 'autumn-foot', TW - 480, TH + 20, 1060, 'foot')
    d.ink('10', GLOOCK, 660, '#8c3b22', TX, 400, maxw=1100)
    d.ink('MASA', SANS, 74, '#43302a', TX, 230, letters=.6)
    d.ink('toamna se numără prietenii', VIBES, 120, '#b0522f', TX, 990, maxw=1260)
    d.save('card', 'table-autumn', 300)


@design
def table_modern():
    d = Board(WIDE_CARD, '#f4f5f7')
    w, h = WIDE_CARD
    ink, orange = '#14171f', '#ff6a2b'

    def shapes(a):
        box(a, 0, 0, 1000, h, orange)
        for i in range(6):
            disc(a, 0, h, 260 + i * 130, 'none', '#ffffff', 4, opacity=.4)
    d.art('Orange side', shapes, 0)
    d.ink('11', GROT, 900, '#ffffff', 500, h / 2, v='middle', maxw=820)
    d.ink('Masa 11', GROT, 130, ink, 1110, 190, 'left')
    d.ink('Energie și orașe', GROT_TEXT, 76, orange, 1110, 366, 'left', maxw=860)
    d.ink('Ana Popa\nMihai Popa\nIoana Rusu\nVlad Rusu\nElena Toma\nDan Toma', GROT_TEXT, 62, ink, 1110, 560, 'left', spacing=.26)
    d.ink('Cina conferinței, 24 septembrie 2027', GROT_TEXT, 44, '#6b7280', 1110, 1290, 'left')
    d.save('card', 'table-modern', 300)


@design
def table_numbers_page():
    d = Board(PAGE_A4, '#ffffff')
    styles = (('#f3e3dc', '#8a3f4a', 'one-peony'), ('#e6ece0', '#4c5f45', 'one-white-rose'), ('#e9e3f2', '#65508f', 'one-cosmos'), ('#fbeed3', '#96601c', 'one-orange-flower'))

    def cells(a):
        for i, (back, c, _) in enumerate(styles):
            x, y = i % 2 * PW / 2, i // 2 * PH / 2
            box(a, x + 40, y + 40, PW / 2 - 80, PH / 2 - 80, back, 18)
            box(a, x + 70, y + 70, PW / 2 - 140, PH / 2 - 140, '#fffefb', 10, c, 3)
        a.path('M%.1f 0V%dM0 %.1fH%d' % (PW / 2, PH, PH / 2, PW), 'none', '#b9b9b9', 2, dash='10 12')
    d.art('Four cards', cells, 0)
    for i, (_, c, flower) in enumerate(styles):
        x, y = (i % 2 + .5) * PW / 2, i // 2 * PH / 2
        paint(d, flower, x, y + 130, 210)
        d.ink('MASA', SANS, 40, c, x, y + 400, letters=.5)
        d.ink(str(i + 1), GLOOCK, 400, c, x, y + 490)
        d.ink('Sofia & Matei', VIBES, 84, c, x, y + 920)
    d.save('document', 'table-numbers-page', 200)
