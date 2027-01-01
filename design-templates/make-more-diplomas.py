# Diplomas and certificates: for school, for contests, for work, and for the family. make-more-templates.py reads this file, it does
# not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: honors.py and paint-pictures.py paint what is placed here, into the folder PHOTOS/paint. make-more-watercolor.py has paint()
         and spread(), make-more-stitches.py the stitches
rules:   the words are Romanian. Names, schools and places are invented. Sizes are A4 at 200 dpi, nothing smaller than 34 (4 mm).
         The name of a file is also the name of its pictures, so it may not be used in another folder
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | diplomas | created
"""

AW, AH = WIDE_A4
AX, AY = AW / 2, AH / 2
PW, PH = PAGE_A4
PX = PW / 2
FOIL = ('#8d651f', '#e9c877', '#b98a33', '#fbeebb', '#c79a41', '#8d651f')
DIPLOMA = 'diploma'


def foil(a, turn=24, box_=None):
    """Gold that shines in stripes"""
    return gradient(a, FOIL, turn, box_)


def based(d, words, font_name, size, value, x, y, align='left', maxw=None):
    """The letters stand on y, also when some of them reach below it"""
    layer = d.ink(words, font_name, size, value, x, y, align, 'foot', maxw=maxw)
    real = layer.get_font_size()[0]
    low = d.ink('H', font_name, real, value, x, y, align, 'foot')
    _, left, _ = layer.get_offsets()
    layer.set_offsets(left, low.get_offsets()[2])
    d.image.remove_layer(low)
    d._texts.pop()
    return layer


def signed(d, y, people, ink, line=None, hand=VIBES, label=SANS, xs=None, wide=460, size=84, small=34, label_ink=None):
    """Lines to sign on. people: (name, what he or she is)"""
    xs = xs or (d.w * .25, d.w * .75)
    for x, (name, what) in zip(xs, people):
        d.rect(x - wide / 2, y, wide, 3, line or ink, 'Line')
        date = any(c.isdigit() for c in name)
        based(d, name, GARAMOND_IT if date else hand, 64 if date else size, ink, x, y - 22, 'center', maxw=wide)
        d.ink(what, label, small, label_ink or line or ink, x, y + 24, maxw=wide, letters=.08)


def frame_of(a, x, y, w, h, color, width, r=0):
    box(a, x, y, w, h, 'none', r, color, width)


def lace(a, x, y, w, h, high, color, n=9, wave=150, width=2.2):
    """A border of waves that cross, as on banknotes. x, y, w, h: its middle line"""
    nx, ny = max(1, round(w / wave)), max(1, round(h / wave))
    for k in range(n):
        shift = 2 * math.pi * k / n
        for x0, y0, x1, y1, m in ((x, y, x + w, y, nx), (x, y + h, x + w, y + h, nx), (x, y, x, y + h, ny), (x + w, y, x + w, y + h, ny)):
            p = []
            for i in range(m * 12 + 1):
                t = i / (m * 12)
                o = math.sin(t * m * 2 * math.pi + shift) * high * (.62 + .38 * math.cos(t * m * 4 * math.pi))
                p.append((x0 + (x1 - x0) * t + (o if x0 == x1 else 0), y0 + (y1 - y0) * t + (o if y0 == y1 else 0)))
            stroke(a, p, color, width)


def scattered(a, n, keep, draw):
    """draw(x, y, k) at n places, none of them in the box keep: x, y, w, h"""
    done = []
    for _ in range(4000):
        x, y = a.r.uniform(40, a.w - 40), a.r.uniform(40, a.h - 40)
        if (keep[0] < x < keep[0] + keep[2] and keep[1] < y < keep[1] + keep[3]) or any(math.dist((x, y), q) < 110 for q in done):
            continue
        done.append((x, y))
        draw(x, y, len(done))
        if len(done) == n:
            break


# ---- for work, courses and every solemn occasion ----

@design
def merit_diploma():
    d = Board(WIDE_A4, '#fdfbf5')
    navy = '#16284c'

    def sweep(a, flip):
        def draw():
            for off, fill in ((92, foil(a, 30)), (70, '#fdfbf5'), (56, foil(a, 60)), (0, gradient(a, ('#0e1c3a', '#27457c', '#14254a'), 35))):
                a.path('M-60 -60H%d C%d %d %d %d -60 %dZ' % (980 + off * 2.1, 620 + off, 130 + off, 260 + off, 300 + off, 860 + off * 1.5), fill)
            for i in range(9):
                a.path('M-60 %dC%d %d %d %d %d -60' % (760 - i * 60, 230 - i * 14, 250 - i * 20, 540 - i * 40, 110 - i * 8, 880 - i * 78), 'none', '#ffffff', 1.6, .13)
        if flip:
            a.group(draw, 'translate(%d %d) rotate(180)' % (AW, AH))
        else:
            draw()
    d.art('Blue corner', lambda a: sweep(a, False), 0)
    d.art('Blue corner', lambda a: sweep(a, True), 0)
    d.art('Frame', lambda a: frame_of(a, 62, 62, AW - 124, AH - 124, foil(a), 5), 0)
    paint(d, 'gold-medal', 1985, -6, 330, name_='Medal')
    d.ink('DIPLOMĂ', ROMAN, 200, navy, AX, 330, letters=.12)
    d.ink('de merit', VIBES, 150, '#b28332', AX, d.last[3] + 26)
    d.ink('SE ACORDĂ CU DEOSEBITĂ APRECIERE', SANS, 38, navy, AX, 752, letters=.26)
    d.ink('Andreea Munteanu', VIBES, 190, navy, AX, 842, maxw=1500)
    d.rule(AX, 1054, 980, '#c79a41', 4)
    d.ink('pentru rezultatele remarcabile obținute și pentru seriozitatea\ncu care a dus la bun sfârșit tot ce a început.', GARAMOND, 58, navy, AX, 1092, spacing=.02)
    signed(d, 1400, (('Radu Ionescu', 'DIRECTOR'), ('15 iunie 2027', 'DATA')), navy, '#b28332', xs=(AX - 400, AX + 190), wide=440)
    d.save(DIPLOMA, 'merit-diploma', 200)


@design
def black_tie_excellence():
    d = Board(WIDE_A4, '#121316')
    gold, pale = '#e0bd70', '#f4ead2'

    def deco(a):
        g = foil(a, 30)
        for m, w in ((58, 7), (84, 2.5)):
            k = 150
            p = [(m + k, m), (AW - m - k, m), (AW - m - k, m + k / 2), (AW - m - k / 2, m + k / 2), (AW - m - k / 2, m + k), (AW - m, m + k), (AW - m, AH - m - k), (AW - m - k / 2, AH - m - k),
                 (AW - m - k / 2, AH - m - k / 2), (AW - m - k, AH - m - k / 2), (AW - m - k, AH - m), (m + k, AH - m), (m + k, AH - m - k / 2), (m + k / 2, AH - m - k / 2), (m + k / 2, AH - m - k), (m, AH - m - k),
                 (m, m + k), (m + k / 2, m + k), (m + k / 2, m + k / 2), (m + k, m + k / 2)]
            a.path('M' + 'L'.join('%.1f %.1f' % q for q in p) + 'Z', 'none', g, w)
        for x, y, t in ((58, 58, 0), (AW - 58, 58, 90), (AW - 58, AH - 58, 180), (58, AH - 58, 270)):
            for i in range(7):
                stroke(a, [polar(x, y, t + 6 + i * 13, 26), polar(x, y, t + 6 + i * 13, 96)], g, 4, soft=False)
        for s in (-1, 1):
            for i in range(5):
                y = AY - 120 + i * 60
                l = 210 - abs(i - 2) * 50
                stroke(a, [(AX + s * (AX - 112), y), (AX + s * (AX - 112 - l), y)], g, 3, soft=False)
    d.art('Frame', deco, 0)
    paint(d, 'gold-laurels', AX, 116, 380)
    d.ink('2027', BODONI, 92, gold, AX, 292, v='middle')
    d.dress(d.ink('DIPLOMĂ DE EXCELENȚĂ', ROMAN, 128, gold, AX, 536, fit=1500, letters=.08), 'GOLD')
    d.ink('SE OFERĂ', SANS, 38, pale, AX, 722, letters=.5)
    d.ink('Ștefan Dumitrescu', VIBES, 200, pale, AX, 806, maxw=1400)
    d.ink('pentru o carieră construită cu răbdare, curaj și bun-gust,\nși pentru toți cei care au învățat de la el.', GARAMOND_IT, 60, '#cfc4a8', AX, 1066)
    signed(d, 1400, (('Irina Vasile', 'PREȘEDINTELE JURIULUI'), ('4 decembrie 2027', 'DATA')), pale, gold, xs=(AX - 480, AX + 480), wide=520)
    d.save(DIPLOMA, 'black-tie-excellence', 200)


@design
def engraved_certificate():
    d = Board(WIDE_A4, '#f7f4e6')
    green, deep = '#3f7a5f', '#1d3d33'

    def border(a):
        box(a, 50, 50, AW - 100, AH - 100, '#e6efdf')
        lace(a, 125, 125, AW - 250, AH - 250, 56, green, 12, 118, 1.9)
        box(a, 200, 200, AW - 400, AH - 400, '#f7f4e6')
        for m, w in ((50, 7), (66, 2), (186, 2), (200, 6)):
            frame_of(a, m, m, AW - 2 * m, AH - 2 * m, deep, w)
        for x in (125, AW - 125):
            for y in (125, AH - 125):
                box(a, x - 84, y - 84, 168, 168, '#f7f4e6', 0, deep, 6)
                guilloche(a, x, y, 72, 72, green, 12, 8, 1.7, .3)
                a.path(petal_path(x, y, 8, 26, .3), deep)
    d.art('Engraved border', border, 0)
    d.art('Fine lines', lambda a: guilloche(a, AX, 820, 720, 400, '#dfe6d2', 22, 12, 2, .26), 0)
    d.ink('Certificat de absolvire', BLACKLETTER, 190, deep, AX, 286, maxw=1660)
    d.ink('PRIN PREZENTUL SE ADEVEREȘTE CĂ', SANS, 38, green, AX, 538, letters=.24)
    d.ink('Maria-Ilinca Stoica', COPPER, 190, deep, AX, 630, maxw=1500)
    d.rule(AX, 850, 1100, green, 3)
    d.ink('a absolvit cursul de limba engleză, nivel avansat, cu durata\nde 120 de ore, și a obținut calificativul „foarte bine”.', GARAMOND, 60, deep, AX, 896, spacing=.02)
    signed(d, 1330, (('Dan Petrescu', 'DIRECTOR DE CURS'), ('28 mai 2027', 'DATA')), deep, green, hand=COPPER, xs=(600, AW - 600), wide=480)
    paint(d, 'red-wax-seal', AX, 1118, 262)
    d.ink('Seria CA  nr. 0127', TYPED, 36, green, AX, 1412)
    d.save(DIPLOMA, 'engraved-certificate', 200)


@design
def burgundy_honor():
    d = Board(PAGE_A4, '#fcf7ea')
    wine, gold = '#6d1f2f', '#b98a33'

    def frame(a):
        g = foil(a, 50)
        a.path(box_path(0, 0, PW, PH) + notched(150, 150, PW - 300, PH - 300, 120), gradient(a, ('#57172a', '#84283b', '#57172a'), 60))
        a.path(notched(150, 150, PW - 300, PH - 300, 120), '#fcf7ea', g, 12)
        a.path(notched(182, 182, PW - 364, PH - 364, 112), 'none', g, 3)
        frame_of(a, 56, 56, PW - 112, PH - 112, g, 5)
        for x in (150, PW - 150):
            for y in (150, PH - 150):
                a.path(petal_path(x, y, 8, 62, .3), g)
                a.path(petal_path(x, y, 8, 34, .3), wine)
        for s in (-1, 1):
            a.line([(PX + s * 60, 1010), (PX + s * 190, 990), (PX + s * 300, 1022), (PX + s * 420, 1006)], 9, 2, gold)
            a.line([(PX + s * 190, 990), (PX + s * 240, 954), (PX + s * 290, 968), (PX + s * 272, 992)], 6, 3, gold)
        a.path(petal_path(PX, 1008, 4, 32, .36, 45), gold)
    d.art('Frame', frame, 0)
    d.ink('Diplomă', BODONI, 250, wine, PX, 330, maxw=1100)
    d.ink('DE ONOARE', ROMAN, 92, gold, PX, 640, letters=.3)
    d.ink('se înmânează', GARAMOND_IT, 66, wine, PX, 830)
    d.ink('Elena Grigorescu', VIBES, 190, wine, PX, 1092, maxw=1180)
    d.ink('în semn de prețuire pentru cei patruzeci\nde ani petrecuți la catedră și pentru miile\nde caiete corectate cu grijă.', GARAMOND, 64, '#3f2a2a', PX, 1342, spacing=.06)
    paint(d, 'red-rosette', PX, 1640, 270, name_='Rosette')
    d.ink('40', GLOOCK, 92, wine, PX, 1640 + 131, v='middle')
    signed(d, 2010, (('Mihai Stan', 'DIRECTOR'), ('12 iunie 2027', 'DATA')), wine, gold, xs=(462, PW - 462), wide=360, size=78)
    d.save(DIPLOMA, 'burgundy-honor', 200)


@design
def white_roses_thanks():
    d = Board(WIDE_A4, '#fffefb')
    ink, sage = '#3d4a40', '#8a9a7c'
    spread(d, 'paper-sage', 55)
    d.art('Frame', lambda a: (box(a, 130, 130, AW - 260, AH - 260, '#fffefb', opacity=.86), frame_of(a, 130, 130, AW - 260, AH - 260, '#b99a3f', 5), frame_of(a, 150, 150, AW - 300, AH - 300, '#b99a3f', 2)), 0)
    d.place('paint/white-roses-corner', 24, 20, 760).set_name('White roses')
    d.place('paint/white-roses-corner', AW - 784, AH - 440, 760, flip=True, turn=0).set_name('White roses')
    d.ink('Certificat', COPPER, 290, ink, AX, 270)
    d.ink('DE APRECIERE', SANS, 58, sage, AX, d.last[3] + 24, letters=.42)
    d.ink('oferit cu recunoștință', GARAMOND_IT, 62, ink, AX, 730)
    d.ink('Ioana Cristea', GLOOCK, 130, ink, AX, 832, maxw=1300)
    d.ink('Mulțumim pentru timpul dăruit, pentru vorba bună\nși pentru că ai făcut lucrurile să pară ușoare.', GARAMOND, 62, ink, AX, 1030, spacing=.04)
    signed(d, 1370, (('Ana Marin', 'COORDONATOR'), ('8 martie 2027', 'DATA')), ink, sage, hand=COPPER, xs=(640, 1260), wide=460)
    d.save(DIPLOMA, 'white-roses-thanks', 200)


@design
def facets_participation():
    d = Board(WIDE_A4, '#ffffff')
    ink, teal = '#12303a', '#0f8f94'

    def facets(a):
        r = a.r
        cols, rows = 5, 7
        x0 = 1560
        p = {}
        for i in range(cols + 1):
            for j in range(rows + 1):
                edge = 250 * math.sin(j * 1.15) * (1 - i / cols) * .5
                p[i, j] = (x0 + edge + (AW + 40 - x0 - edge) * i / cols + (r.uniform(-46, 46) if 0 < i < cols else 0), -30 + (AH + 60) * j / rows + (r.uniform(-50, 50) if 0 < j < rows else 0))
        tones = ('#0b4f66', '#0f8f94', '#37b9a5', '#9fe0c8', '#0a3a52', '#f4b860', '#1a6f8c')
        for i in range(cols):
            for j in range(rows):
                for q in (((i, j), (i + 1, j), (i, j + 1)), ((i + 1, j), (i + 1, j + 1), (i, j + 1))):
                    t = tones[5] if r.random() < .07 else mix(r.choice(tones[:5]), tones[6], r.uniform(0, .5))
                    poly(a, [p[k] for k in q], t, t, 1.5)
    d.art('Facets', facets, 0, seed=8)
    x = 170
    d.rect(x, 190, 120, 14, teal, 'Line')
    d.ink('Diplomă de\nparticipare', GROT, 190, ink, x, 250, 'left', letters=-.03, spacing=-.16)
    d.ink('Se acordă participantului', GROT_TEXT, 48, '#55707a', x, 700, 'left')
    d.ink('Tudor Nistor', GROT, 124, teal, x, 782, 'left', letters=-.02, maxw=1250)
    d.ink('pentru prezența la conferința „Orașe care respiră”,\ndesfășurată la Brașov, între 7 și 9 mai 2027.', GROT_TEXT, 48, ink, x, 980, 'left', spacing=.12)
    for q, name, what in ((x, 'Alina Dobre', 'Organizator'), (x + 640, '9 mai 2027', 'Brașov')):
        d.rect(q, 1360, 480, 4, ink, 'Line')
        d.ink(name, HAND if what == 'Organizator' else GROT_TEXT, 88 if what == 'Organizator' else 50, ink, q, 1340, 'left', 'foot')
        d.ink(what, GROT_TEXT, 38, '#55707a', q, 1388, 'left')
    d.save(DIPLOMA, 'facets-participation', 200)


@design
def employee_of_the_month():
    d = Board(WIDE_A4, '#ffc93c')
    ink = '#1d1c22'

    def rays_(a):
        sunrays(a, 690, 830, 22, 0, 2400, '#ffd666', .5)
        disc(a, 690, 830, 600, '#ff7a45')
        a.path(burst_path(690, 830, 40, 556, 600), '#ffffff')
    d.art('Rays', rays_, 0)
    d.picture('new-episode-1', 690 - 500, 830 - 500, 1000, 1000, 'ellipse', border=(12, ink), focus=(.6, .2))

    def badge(a):
        a.path(petal_path(1090, 1270, 14, 190, .08), ink)
        a.path(star_path(1090, 1200, 48), '#ffc93c')
    d.art('Badge', badge, 0)
    d.ink('IUNIE', SAIRA, 84, '#ffffff', 1090, 1266)
    d.ink('2027', SAIRA, 72, '#ffc93c', 1090, 1348)
    x = 1400
    d.ink('Angajatul\nlunii', GROT, 210, ink, x, 210, 'left', letters=-.04, spacing=-.2, maxw=860)
    d.rect(x, 690, 760, 130, ink, 'Shape', 65)
    d.ink('Cristina Lupu', GROT, 84, '#ffc93c', x + 380, 755, v='middle', maxw=660)
    d.ink('Pentru că a răspuns la fiecare\ntelefon cu un zâmbet care s-a\nauzit și la celălalt capăt.', GROT_TEXT, 52, ink, x, 890, 'left', spacing=.12)
    d.rect(x, 1380, 560, 5, ink, 'Line')
    d.ink('Echipa ta', HAND, 104, ink, x, 1362, 'left', 'foot')
    d.ink('Cu mulțumiri', GROT_TEXT, 40, ink, x, 1408, 'left')
    d.save(DIPLOMA, 'employee-of-the-month', 200)


@design
def pottery_workshop():
    d = Board(PAGE_A4, '#f6ebdd')
    clay, ink = '#b9573a', '#41302a'

    def arches(a):
        for i, c in enumerate(('#e6c2a0', '#d99a70', '#b9573a')):
            w = 1180 - i * 190
            a.path('M%.1f %.1fV%.1fa%.1f %.1f 0 0 1 %.1f 0V%.1fZ' % (PX - w / 2, 1060, 130 + i * 95 + w / 2, w / 2, w / 2, w, 1060), c)
        box(a, 130, 1060, PW - 260, 26, ink, 13)
    d.art('Arches', arches, 0)

    def pots(a):
        def pot(x, y, s, p, c, band):
            right = [(x + u * s, y - v * s) for u, v in p]
            left = [(x - u * s, y - v * s) for u, v in reversed(p)]
            form = smooth(right) + smooth(left).replace('M', 'L', 1) + 'Z'
            a.path(form, c)
            clipped(a, form, lambda: (box(a, x + s * .16, y - 3 * s, s, 3 * s, dark(c, .25), opacity=.22), band(x, y, s)))
        def zigzag(x, y, s):
            for k in (1.0, 1.24):
                stroke(a, [(x - s + i * s * .16, y - s * (k + (.1 if i % 2 else 0))) for i in range(14)], ink, 9, soft=False)
        pot(PX - 290, 1060, 190, [(.42, 0), (.72, .5), (.78, 1.0), (.5, 1.5), (.26, 1.74), (.28, 2.0), (.4, 2.16)], '#f0dfc6', zigzag)
        pot(PX + 40, 1060, 200, [(.5, 0), (.86, .4), (.92, .8), (.7, 1.12), (.56, 1.22), (.62, 1.34)], '#3f5f5a', lambda x, y, s: [disc(a, x + (i - 3) * s * .28, y - s * .74, s * .07, '#f0dfc6') for i in range(7)])
        pot(PX + 340, 1060, 150, [(.34, 0), (.56, .6), (.5, 1.3), (.22, 1.9), (.18, 2.5), (.26, 2.7)], '#e3a33f', lambda x, y, s: [box(a, x - s, y - s * k, 2 * s, s * .1, '#f6ebdd') for k in (.66, .9, 1.14)])
        for dx, h, t in ((-30, 330, -8), (6, 400, 3), (34, 300, 12)):
            p = [(PX - 290 + dx * .4, 1060 - 408), (PX - 290 + dx * 1.2, 1060 - 408 - h * .6), (PX - 290 + dx * 2.6, 1060 - 408 - h * .84)]
            a.sprig(p, '#6f7f4f', 54, 7, .4, 44, thick=6)
    d.art('Pots', pots, 1, seed=6)
    d.ink('CERTIFICAT DE ATELIER', SANS, 48, clay, PX, 1160, letters=.34)
    d.ink('Ceramică la roată', SOFT, 150, ink, PX, 1250, maxw=1300)
    d.ink('Sorina Albu', SOFT_IT, 140, clay, PX, 1480, maxw=1200)
    d.rule(PX, 1660, 800, clay, 4)
    d.ink('a frământat, a modelat și a ars cu mâna ei șase vase,\ndintre care cinci chiar țin apa.', GARAMOND, 62, ink, PX, 1704, spacing=.05)
    signed(d, 2090, (('Vlad Olaru', 'OLAR'), ('20 august 2027', 'DATA')), ink, clay, hand=HAND, xs=(460, PW - 460), wide=440, size=92)
    d.save(DIPLOMA, 'pottery-workshop', 200)


@design
def volunteer_tree():
    d = Board(WIDE_A4, '#fff8ef')
    ink, coral, green = '#29423b', '#ef6a56', '#2f7d68'

    def tree(a):
        x, foot = 610, 1420
        a.line([(x, foot), (x - 14, 1120), (x + 10, 900), (x, 640)], 74, 18, '#7a5240')
        tips = []
        for y0, dx, dy in ((1120, -330, -260), (1060, 330, -290), (960, -270, -330), (920, 280, -350), (820, -150, -400), (800, 160, -410)):
            a.line([(x, y0), (x + dx * .5, y0 + dy * .42), (x + dx, y0 + dy)], 26, 7, '#7a5240')
            tips.append((x + dx, y0 + dy))
        r = a.r
        k = (coral, '#ffb35c', green, '#f59a8b', '#7fbfa4', '#ffd58a')
        spots = []
        for _ in range(5000):
            t, q = r.uniform(0, 360), math.sqrt(r.random())
            u, v = x + math.cos(math.radians(t)) * 470 * q, 610 + math.sin(math.radians(t)) * 400 * q
            s = r.uniform(34, 62)
            if all(math.dist((u, v), (p, w)) > (s + o) * .98 for p, w, o in spots):
                spots.append((u, v, s))
                a.path(heart_path(u, v, s, r.uniform(-34, 34)), k[len(spots) % 6])
            if len(spots) > 84:
                break
        for i in range(7):
            u = x - 470 + i * 155 + r.uniform(-30, 30)
            a.path(heart_path(u, foot + 30 + r.uniform(-12, 24), 26, r.uniform(-70, 70)), k[i % 6])
        a.path('M90 1430Q610 1370 1130 1430', 'none', ink, 6)
    d.art('Tree of hearts', tree, 1, seed=12)
    x = 1710
    d.ink('DIPLOMĂ DE VOLUNTARIAT', SPACE, 50, coral, x, 250, letters=.1, maxw=1040)
    d.ink('Mulțumim,', SOFT, 200, ink, x, 352, maxw=1040)
    d.ink('Matei Rusu!', SOFT, 200, green, x, 590, maxw=1040)
    d.ink('Ai plantat 212 copaci, ai cărat\n94 de găleți cu apă și ai găsit mereu\ncuvântul potrivit pentru cei obosiți.', GROT_TEXT, 50, ink, x, 860, spacing=.16)
    signed(d, 1340, (('Oana Barbu', 'COORDONATOR'), ('18 aprilie 2027', 'DATA')), ink, coral, hand=HAND, xs=(1450, 1960), wide=420, size=92)
    d.save(DIPLOMA, 'volunteer-tree', 200)


@design
def coding_course():
    d = Board(WIDE_A4, '#1b1d2b')
    mint, pink, sky, text_ = '#7ee2b8', '#ff8fab', '#82b7ff', '#e8eaf6'

    def window(a):
        glow(a, 420, 260, 900, '#4a3fa0', .7)
        glow(a, 2050, 1500, 900, '#136a72', .7)
        shade(a, 170, 170, AW - 340, AH - 340, 40, 20, .5)
        box(a, 170, 170, AW - 340, AH - 340, '#262a3d', 40)
        a.path('M170 290V210a40 40 0 0 1 40 -40H%da40 40 0 0 1 40 40V290Z' % (AW - 210), '#323750')
        for i, c in enumerate(('#ff6b6b', '#ffd166', '#5fd38d')):
            disc(a, 240 + i * 56, 230, 18, c)
        for i in range(11):
            box(a, 300, 372 + i * 96, 3, 60, '#454b69')
    d.art('Window', window, 0)
    d.ink('diploma.py', TYPED, 44, '#a6abc8', AX, 230, v='middle')
    for i in range(11):
        d.ink(str(i + 1), TYPED, 42, '#5d6385', 264, 402 + i * 96, 'right', 'middle')
    x, y = 360, 402
    rows = ((0, '# Se certifică faptul că', '#7f86ab', 56), (1, 'Alexandru Pop', mint, 128), (3, 'a terminat cursul „Python de la zero”:', text_, 56),
            (4, 'ore = 60', sky, 56), (5, 'proiecte = ["joc", "robot de chat", "site"]', sky, 56), (6, 'greșeli_reparate = "toate"', pink, 56), (7, 'print("Bravo!")', '#ffd166', 56))
    for row, words, c, size in rows:
        d.ink(words, SPACE if row == 1 else TYPED, size, c, x + (0 if row < 4 else 60), y + row * 96 + (48 if row == 1 else 0), 'left', 'middle', maxw=1500)
    for q, name, what in ((x, 'Bianca Ene', 'instructor'), (x + 620, '30.10.2027', 'data')):
        d.rect(q, 1330, 460, 3, '#5d6385', 'Line')
        d.ink(name, HAND if what[0] == 'i' else TYPED, 92 if what[0] == 'i' else 54, text_, q, 1312, 'left', 'foot')
        d.ink(what, TYPED, 38, '#a6abc8', q, 1356, 'left')

    def stamp(a):
        a.path(petal_path(1830, 1130, 12, 210, .1), mint)
        disc(a, 1830, 1130, 158, 'none', '#1b1d2b', 6)
        stroke(a, [(1750, 1080), (1690, 1134), (1750, 1188)], '#1b1d2b', 22, soft=False)
        stroke(a, [(1910, 1080), (1970, 1134), (1910, 1188)], '#1b1d2b', 22, soft=False)
        stroke(a, [(1858, 1050), (1802, 1216)], '#1b1d2b', 22, soft=False)
    d.art('Stamp', stamp, 0)
    d.save(DIPLOMA, 'coding-course', 200)


@design
def artwork_authenticity():
    d = Board(WIDE_A4, '#f4f1ea')
    ink, rust = '#23262b', '#a8472f'
    d.art('Mat', lambda a: (shade(a, 130, 190, 960, 1274, 0, 22, .3), box(a, 130, 190, 960, 1274, '#ffffff'), frame_of(a, 130, 190, 960, 1274, ink, 16)), 0)
    d.picture('paint/scene-summer-large', 236, 430, 748, 560, focus=(.5, .62))
    d.ink('Vară la mare', EDIT_IT, 70, ink, 610, 1060)
    d.ink('Lucrarea nr. 27 din 40', GROT_TEXT, 38, '#7b7a75', 610, 1152)
    x = 1230
    d.ink('Certificat de\nautenticitate', EDIT, 170, ink, x, 196, 'left', spacing=-.14, maxw=980)
    d.ink('Lucrarea alăturată este originală și poartă semnătura artistului.', GROT_TEXT, 36, '#5d5c58', x, 592, 'left', maxw=980)
    for i, (what, value) in enumerate((('Titlu', 'Vară la mare'), ('Artist', 'Ilie Corbu'), ('Tehnică', 'Acuarelă pe hârtie'), ('Dimensiuni', '60 × 45 cm'), ('Anul', '2027'))):
        y = 720 + i * 104
        based(d, what, GROT_TEXT, 40, rust, x, y)
        based(d, value, EDIT, 62, ink, x + 300, y, maxw=660)
        d.rect(x, y + 24, 970, 2, '#c9c4b8', 'Line')
    d.rect(x, 1400, 520, 4, ink, 'Line')
    d.ink('Ilie Corbu', BRUSH_SCRIPT, 130, ink, x + 30, 1384, 'left', 'foot')
    d.ink('Semnătura artistului', GROT_TEXT, 36, '#5d5c58', x, 1426, 'left')
    paint(d, 'blue-wax-seal', 2040, 1210, 230)
    d.save(DIPLOMA, 'artwork-authenticity', 200)


# ---- for school ----

@design
def kindergarten_graduation():
    d = Board(WIDE_A4, '#eaf6fd')
    navy, coral = '#2c3a63', '#f0705c'
    spread(d, 'page-blue', 90)
    d.art('Meadow', lambda a: (hills(a, 1420, 50, '#cfe7b4', 3, phase=1.0), hills(a, 1500, 40, '#b4d894', 3, phase=2.4)), 0, seed=3)

    def rainbow(a):
        for i, c in enumerate(('#f59a8b', '#fbc074', '#fbe08a', '#a9d8a0', '#93c6ee', '#c3aee6')):
            r = 640 - i * 50
            a.path('M%.1f 1400A%.1f %.1f 0 0 1 %.1f 1400' % (480 - r, r, r, 480 + r), 'none', c, 51, cap='butt')
    d.art('Rainbow', rainbow, 0)
    paint(d, 'soft-cloud', 2180, 60, 270)
    paint(d, 'soft-cloud', 330, 130, 300)
    paint(d, 'teddy-graduate', 480, 1560, 620, 'foot')
    paint(d, 'diploma-scroll', 900, 1540, 330, 'foot')
    paint(d, 'abc-blocks', 2160, 1570, 290, 'foot')
    x = 1590
    d.ink('Diplomă', BALOO, 250, coral, x, 210, maxw=1200)
    d.ink('DE ABSOLVIRE A GRĂDINIȚEI', BALOO, 68, navy, x, d.last[3] + 46, letters=.04)
    d.ink('Micul absolvent', HAND, 84, navy, x, 622)
    d.rect(x - 560, 730, 1120, 180, '#ffffff', 'Shape', 90)
    d.ink('Sofia Marinescu', BALOO, 112, coral, x, 820, v='middle', maxw=1000)
    d.ink('știe să numere, să cânte, să împartă jucăriile\nși este gata de clasa pregătitoare!', HAND, 84, navy, x, 960, spacing=-.02, maxw=1110)
    signed(d, 1360, (('Doamna Mioara', 'EDUCATOARE'), ('11 iunie 2027', 'DATA')), navy, hand=HAND, xs=(1370, 1790), wide=370, size=84)
    d.save(DIPLOMA, 'kindergarten-graduation', 200)


@design
def first_prize_wreath():
    d = Board(PAGE_A4, '#fffaf1')
    ink, rose = '#3a4a3c', '#c9505c'
    d.art('Frame', lambda a: (a.path(scallop(90, 90, PW - 180, PH - 180, 46), '#ffffff', '#e9b8b4', 5), frame_of(a, 150, 150, PW - 300, PH - 300, '#9fb592', 4, 20)), 0)
    paint(d, 'prize-wreath', PX, 200, 1130)
    d.ink('Premiul', KAUSHAN, 190, rose, PX, 520, maxw=510)
    d.ink('I', BODONI, 360, ink, PX, 740)
    d.ink('cu coroniță', CAVEAT, 90, ink, PX, 1018)
    d.ink('se acordă elevei', GARAMOND_IT, 66, ink, PX, 1356)
    d.ink('Daria Constantinescu', KAUSHAN, 140, rose, PX, 1450, maxw=1240)
    d.rule(PX, 1634, 1000, '#9fb592', 4)
    d.ink('din clasa a II-a B, pentru rezultate foarte bune\nla învățătură și purtare exemplară\nîn anul școlar 2026 – 2027.', GARAMOND, 64, ink, PX, 1674, spacing=.03)
    signed(d, 2070, (('Carmen Ilie', 'ÎNVĂȚĂTOARE'), ('Radu Ionescu', 'DIRECTOR')), ink, '#7f9f72', hand=HAND, xs=(480, PW - 480), wide=430, size=92)
    d.save(DIPLOMA, 'first-prize-wreath', 200)


@design
def class_of_2027():
    d = Board(WIDE_A4, '#101d3b')
    gold, cream = '#e6bd62', '#fbf4e2'

    def back(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#0b152d', '#1d3468', '#0b152d'), 20))
        glow(a, AX, 560, 1100, '#3a63b8', .5)
    d.art('Night', back, 0)
    d.ink('2027', ANTON, 900, '#1f3a73', AX, 250, fit=2060, letters=.02)
    d.art('Confetti', lambda a: confetti(a, (gold, '#f6dfa0', '#ffffff', '#6f93dc'), 110, 40, 30, AW - 80, AH - 60, 24, keep=(360, 470, AW - 720, 1190)), 0, seed=9)
    paint(d, 'graduation-cap', AX + 20, 90, 560)
    d.dress(d.ink('ABSOLVENT', ROMAN, 210, gold, AX, 560, fit=1480, letters=.1), 'GOLD')
    d.ink('Diplomă de sfârșit de liceu', VIBES, 124, cream, AX, d.last[3] + 50)
    d.ink('Luca Andrei Georgescu', EDIT, 150, cream, AX, 1000, maxw=1500)
    d.rule(AX, 1176, 1100, gold, 4)
    d.ink('Clasa a XII-a A · Colegiul „Grigore Antipa”', GARAMOND_IT, 62, '#cdd8f2', AX, 1204)
    signed(d, 1460, (('Simona Radu', 'DIRIGINTE'), ('4 iunie 2027', 'DATA')), cream, gold, xs=(AX - 420, AX + 420), wide=480)
    d.save(DIPLOMA, 'class-of-2027', 200)


@design
def reader_of_the_year():
    d = Board(WIDE_A4, '#f5e6c8')
    ink, red, green = '#3a2a24', '#b8432f', '#2f5d52'

    def shelf(a):
        box(a, 0, 0, AW, AH, green)
        for x, y, w, h in ((110, 110, AW - 220, AH - 220),):
            shade(a, x, y, w, h, 24, 14, .3)
            box(a, x, y, w, h, '#fbf1dc', 24)
            frame_of(a, x + 30, y + 30, w - 60, h - 60, '#d8b878', 4, 12)
    d.art('Page', shelf, 0)

    def spines(a):
        r = a.r
        x = 170
        k = (red, '#e3a33f', green, '#2c4a7c', '#8a5a7c', '#d98a5a', '#f0dcb4')
        i = 0
        while x < AW - 250:
            w, h = r.uniform(44, 88), r.uniform(170, 262)
            c = k[i % 7]
            i += 1
            box(a, x, 1480 - h, w, h, c, 5)
            tone = '#f6dfa0' if c != '#f0dcb4' else red
            for v in (.16, .22, .8):
                box(a, x, 1480 - h * (1 - v), w, 5, tone)
            if w > 62:
                box(a, x + w * .3, 1480 - h * .62, w * .4, h * .22, tone, 4)
            x += w + 3
        box(a, 140, 1480, AW - 280, 20, '#8a5a3a')
    d.art('Shelf of books', spines, 0, seed=14)
    d.place('paint/open-book', 200, 320, 450, turn=-8)
    d.place('paint/round-glasses', 270, 1020, 320, turn=-8)
    x = 1370
    d.ink('DIPLOMA', SANS, 52, red, x, 220, letters=.5)
    d.ink('Cititorul anului', SOFT, 200, ink, x, 306, maxw=1330)
    d.ink('este, fără nicio îndoială,', SOFT_IT, 70, ink, x, 560)
    d.ink('Ana-Maria Neagu', SURF, 140, red, x, 680, maxw=1300)
    d.ink('care a citit 48 de cărți și a povestit despre fiecare\nde parcă ar fi fost acolo.', SOFT_IT, 62, ink, x, 900, spacing=.04)
    d.ink('Biblioteca „Foaie verde”  ·  23 aprilie 2027', SANS, 42, green, x, 1104, letters=.05)
    d.save(DIPLOMA, 'reader-of-the-year', 200)


@design
def maths_olympiad():
    d = Board(WIDE_A4, '#2f4f45')
    chalk, yellow, pink = '#f3f4ec', '#ffe08a', '#ffb3b8'

    def board(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#b07a48', '#8f5c32', '#b07a48'), 70))
        for i in range(26):
            stroke(a, [(0, 14 + i * 66), (AW * .5, 8 + i * 66 + a.r.uniform(-12, 12)), (AW, 14 + i * 66)], '#7a4a26', 3, .35)
        box(a, 74, 74, AW - 148, AH - 148, '#1f3a32')
        box(a, 86, 86, AW - 172, AH - 172, gradient(a, ('#2b4a40', '#36594d', '#29473d'), 35))
        for _ in range(9):
            x, y = a.r.uniform(200, AW - 500), a.r.uniform(200, AH - 300)
            stroke(a, [(x, y), (x + 200, y - 30), (x + 420, y + 20)], '#ffffff', 90, .025)
    d.art('Blackboard', board, 0, seed=2)

    def drawings(a):
        w = 6
        poly(a, [(190, 480), (190, 210), (540, 480)], 'none', chalk, w)
        poly(a, [(190, 440), (230, 440), (230, 480)], 'none', chalk, 4)
        ox, oy = 1960, 400
        arrow(a, [(ox - 220, oy), (ox + 220, oy)], chalk, w)
        arrow(a, [(ox, oy + 110), (ox, oy - 250)], chalk, w)
        stroke(a, [(ox + t * 20, oy + 70 - t * t * 3.2) for t in range(-9, 10)], yellow, 8)
        disc(a, 330, 1290, 130, 'none', chalk, w)
        stroke(a, [(330, 1290), (460, 1290)], pink, w, soft=False)
        disc(a, 330, 1290, 8, chalk)
        for p in (((1880, 1200), (2060, 1200), (2060, 1380), (1880, 1380)), ((1950, 1130), (2130, 1130), (2130, 1310), (1950, 1310))):
            poly(a, p, 'none', chalk, w)
        for x, y in ((1880, 1200), (2060, 1200), (2060, 1380), (1880, 1380)):
            stroke(a, [(x, y), (x + 70, y - 70)], chalk, w, soft=False)
        box(a, 860, 1534, 620, 30, '#7a4a26', 6)
        box(a, 930, 1516, 110, 20, chalk, 8)
        box(a, 1070, 1518, 80, 18, yellow, 8)
        box(a, 1300, 1496, 130, 40, '#39436b', 6)
    d.art('Chalk drawings', drawings, 2, seed=5)
    for words, x, y, t in (('a² + b² = c²', 400, 530, 0), ('A = 3,14 · r²', 330, 1076, 0), ('V = l³', 2010, 1040, 0), ('f(x) = x²', 2010, 560, 0)):
        d.ink(words, CAVEAT, 72, chalk, x, y)
    d.dress(d.ink('Olimpiada\nde matematică', CAVEAT_BRUSH, 210, chalk, AX, 190, spacing=-.16, maxw=1080), 'CHALK')
    d.ink('DIPLOMĂ PENTRU LOCUL I', CAVEAT_BRUSH, 78, yellow, AX, 650, letters=.05)
    d.ink('Victor Enache', KAUSHAN, 170, chalk, AX, 780, maxw=1200)
    d.ink('clasa a VI-a, a rezolvat toate problemele\nși a mai găsit o soluție pe care nu o știa nimeni.', CAVEAT, 76, chalk, AX, 1010)
    signed(d, 1390, (('Dinu Savu', 'PROFESOR'), ('20 martie 2027', 'DATA')), chalk, yellow, hand=HAND, label=CAVEAT_BRUSH, xs=(AX - 340, AX + 340), wide=440, size=88, small=42)
    d.save(DIPLOMA, 'maths-olympiad', 200)


@design
def alphabet_day():
    d = Board(WIDE_A4, '#fff6dc')
    ink = '#31416b'
    k = ('#e2605a', '#4f9bd6', '#f2b53c', '#6fb36a', '#8f6cc4', '#f08a4b')

    def paper(a):
        grid(a, 0, 0, AW, AH, 62, '#f3e3b6', 2)
        box(a, 300, 360, AW - 600, 1090, '#ffffff', 50)
        frame_of(a, 300, 360, AW - 600, 1090, ink, 7, 50)
    d.art('Paper', paper, 0)

    def line_(a):
        y = lambda t: 92 + 120 * math.sin(math.pi * t)
        stroke(a, [(-20 + (AW + 40) * i / 20, y(i / 20)) for i in range(21)], ink, 6)
        for i in range(11):
            t = (i + .5) / 11
            x = -20 + (AW + 40) * t
            poly(a, [(x - 84, y(t - .036)), (x + 84, y(t + .036)), (x + 66, y(t) + 176), (x, y(t) + 148), (x - 66, y(t) + 176)], k[i % 6])
    d.art('Bunting', line_, 0)
    for i, letter in enumerate('ABCDEFGHIJK'):
        t = (i + .5) / 11
        d.ink(letter, BALOO, 110, '#ffffff', -20 + (AW + 40) * t, 92 + 120 * math.sin(math.pi * t) + 76, v='middle')
    d.ink('Sărbătoarea Abecedarului', BALOO, 124, k[0], AX, 440, maxw=1480)
    d.ink('Diploma micului cititor', HAND, 104, ink, AX, 590)
    d.ink('Ilinca Dobre', SURF, 180, k[1], AX, 740, maxw=1200)
    d.ink('a învățat toate literele, de la A la Z,\nși de azi înainte poate citi orice poveste.', HAND, 84, ink, AX, 990, spacing=-.02)
    signed(d, 1330, (('Doamna Lidia', 'ÎNVĂȚĂTOARE'), ('21 mai 2027', 'DATA')), ink, hand=HAND, xs=(AX - 300, AX + 300), wide=420, size=88)
    paint(d, 'abc-blocks', 260, 1610, 430, 'foot')
    paint(d, 'pencils-in-mesh', 2090, 1610, 330, 'foot')
    d.save(DIPLOMA, 'alphabet-day', 200)


@design
def best_primary_teacher():
    d = Board(PAGE_A4, '#fbf7ee')
    ink, red, green = '#33405e', '#d8453c', '#4f7f62'

    def notebook(a):
        for i in range(40):
            stroke(a, [(0, 150 + i * 58), (PW, 150 + i * 58)], '#d3e0ee', 3, soft=False)
        stroke(a, [(210, 0), (210, PH)], '#f2b3ae', 4, soft=False)
        for i in range(9):
            disc(a, 96, 230 + i * 235, 30, '#e3ddcf')
            disc(a, 98, 234 + i * 235, 25, '#cfc8b6')
    d.art('Notebook page', notebook, 0)
    x = 930
    d.ink('DIPLOMĂ', CAVEAT_BRUSH, 120, green, x, 200, letters=.2)
    d.ink('pentru', CAVEAT, 96, ink, x, 360)
    d.ink('cea mai bună\nînvățătoare', KAUSHAN, 200, red, x, 440, spacing=-.24, maxw=1240)
    d.ink('Doamna Gabriela', KAUSHAN, 140, ink, x, 980, maxw=1200)
    d.ink('Ne-ați învățat să citim, să socotim\nși să nu ne temem de greșeli.\nVă mulțumim pentru toate cele patru clase!', CAVEAT, 88, ink, x, 1190, spacing=-.03, maxw=1280)
    d.ink('Elevii clasei a IV-a C, 2027', CAVEAT_BRUSH, 66, green, x, 1548, letters=.03)
    paint(d, 'books-green', 1130, 2210, 640, 'foot')
    paint(d, 'apple', 1130, 2210 - 268, 250, 'foot')
    paint(d, 'daisies-bunch', 500, 2230, 430, 'foot')
    d.save(DIPLOMA, 'best-primary-teacher', 200)


@design
def little_scientist():
    d = Board(WIDE_A4, '#1a1f4b')
    yellow, white = '#ffd75e', '#ffffff'

    def space(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#12163a', '#2a2f78', '#5a3a8c'), 60))
        for x, y, r, c in ((400, 1300, 700, '#7a4fc0'), (1950, 380, 760, '#2f7fc0'), (1250, 800, 600, '#4a4fb0')):
            glow(a, x, y, r, c, .5)
        for _ in range(190):
            disc(a, a.r.uniform(0, AW), a.r.uniform(0, AH), a.r.choice((2.5, 3, 4, 6)), '#ffffff', opacity=a.r.uniform(.4, .95))
        for x, y, r in ((220, 220, 44), (1330, 130, 32), (2180, 900, 46), (700, 1540, 36), (1700, 1560, 30)):
            twinkle(a, x, y, r, yellow)
    d.art('Space', space, 0, seed=4)
    paint(d, 'little-rocket', 340, 400, 560)
    d.place('paint/ringed-planet', 1790, 90, 470).set_name('Planet')

    def moon(a):
        disc(a, 2190, 1610, 430, '#e9e3f5')
        for x, y, r in ((2050, 1400, 60), (2210, 1330, 38), (2270, 1480, 74), (1960, 1540, 40)):
            disc(a, x, y, r, '#cfc6e4')
            disc(a, x + r * .1, y + r * .12, r * .82, '#dbd3ec')
    d.art('Moon', moon, 0)
    x = 1290
    d.ink('Diploma', HAND, 110, yellow, x, 250)
    d.ink('Micului savant', BALOO, 210, white, x, 380, maxw=1240)
    d.ink('se decernează cercetătorului', HAND, 84, '#c9d3ff', x, 660)
    d.rect(x - 560, 782, 1120, 180, yellow, 'Shape', 90)
    d.ink('Filip Oprea', BALOO, 120, '#2a2f78', x, 872, v='middle', maxw=1000)
    d.ink('pentru un vulcan care chiar a erupt\nși pentru cele o mie de întrebări\ncare încep cu „de ce?”.', HAND, 88, white, x, 1020, spacing=-.02)
    signed(d, 1480, (('Lavinia Moga', 'PROFESOR'), ('10 mai 2027', 'DATA')), white, yellow, hand=HAND, xs=(990, 1510), wide=440, size=84)
    d.save(DIPLOMA, 'little-scientist', 200)


@design
def drawing_contest():
    d = Board(WIDE_A4, '#ffffff')
    ink = '#2b2f3a'
    k = ('#e2504a', '#f6a13c', '#f7d24e', '#6fb36a', '#4f9bd6', '#8f6cc4')

    def strokes_(a):
        r = a.r
        for i, c in enumerate(k):
            for side in (0, 1):
                y = (34 + i * 47) if side == 0 else AH - 34 - i * 47
                n = 15
                # a wide brush: many hairs next to each other
                x0, x1 = (-40, 1500 - i * 190) if side == 0 else (AW + 40, AW - 1560 + i * 190)
                for h in range(9):
                    o = (h - 4) * 5.4
                    e = x1 + r.uniform(-70, 40) * (1 if side == 0 else -1)
                    p = [(x0 + (e - x0) * j / n, y + o + math.sin(j * .55 + i) * 9) for j in range(n + 1)]
                    stroke(a, p, mix(c, '#ffffff', r.uniform(0, .22)), 7.5, .95)
    d.art('Brush strokes', strokes_, 1, seed=11)
    paint(d, 'paint-palette', 1940, 120, 640)
    x = 200
    d.ink('Concurs de desen', CAVEAT_BRUSH, 84, k[4], x, 372, 'left')
    d.ink('Diplomă', SURF, 300, ink, x, 462, 'left', maxw=1200)
    d.ink('PREMIUL PENTRU CULOARE', SPACE, 54, k[0], x, 926, 'left', letters=.06)
    d.ink('Mara Voicu, 9 ani', CAVEAT_BRUSH, 130, ink, x, 1020, 'left', maxw=1300)
    d.rect(x, 1164, 1240, 5, k[1], 'Line')
    d.ink('pentru lucrarea „Bunica zboară cu umbrela”', CAVEAT, 84, ink, x, 1192, 'left')
    d.ink('Juriul: Petru Lazăr  ·  1 iunie 2027', CAVEAT, 70, '#6b7080', x, 1316, 'left')
    d.save(DIPLOMA, 'drawing-contest', 200)


@design
def brave_patient():
    d = Board(PAGE_A4, '#dff3ee')
    teal, coral, ink = '#2f8f83', '#f0705c', '#2c4a4a'

    def back(a):
        sunrays(a, PX, 1420, 20, 0, 2200, '#cdebe4', .5)
        box(a, 0, 1940, PW, 420, '#bfe3c9')
        frame_of(a, 60, 60, PW - 120, PH - 120, '#ffffff', 16, 60)
        for x, y, s in ((220, 1150, 34), (1430, 1180, 40), (250, 1620, 42), (1420, 1640, 32)):
            a.path(heart_path(x, y, s, a.r.uniform(-20, 20)), '#f7a79b')
        for x, y, s in ((330, 1380, 30), (1330, 1400, 34)):
            box(a, x - s * .3, y - s, s * .6, s * 2, '#ffffff', 6)
            box(a, x - s, y - s * .3, s * 2, s * .6, '#ffffff', 6)
    d.art('Rays', back, 0)
    d.ink('Diplomă de curaj', BALOO, 190, coral, PX, 200, maxw=1340)
    d.ink('pentru cel mai viteaz pacient', HAND, 96, ink, PX, 420)
    d.rect(PX - 560, 560, 1120, 190, '#ffffff', 'Shape', 95)
    d.ink('Andrei', BALOO, 130, teal, PX, 655, v='middle', maxw=1000)
    d.ink('care a deschis gura mare, a stat cuminte\nși nici măcar nu a clipit la injecție.', HAND, 88, ink, PX, 800, spacing=-.02)
    paint(d, 'brave-teddy', PX, 2010, 700, 'foot')
    signed(d, 2170, (('Dr. Raluca Manea', 'MEDIC'), ('3 februarie 2027', 'DATA')), ink, teal, hand=HAND, xs=(480, PW - 480), wide=460, size=80)
    d.save(DIPLOMA, 'brave-patient', 200)


@design
def friend_of_nature():
    d = Board(WIDE_A4, '#e9dfc9')
    green, ink = '#3f6b45', '#3a3a2c'

    def kraft(a):
        for _ in range(900):
            x, y = a.r.uniform(0, AW), a.r.uniform(0, AH)
            stroke(a, [(x, y), polar(x, y, a.r.uniform(0, 360), a.r.uniform(6, 22))], a.r.choice(('#cdbf9f', '#f6efdf', '#bfae8a')), 2, .7)
    d.art('Recycled paper', kraft, 0, seed=7)

    def leaves_(a):
        for s in (1, -1):
            def side():
                for p, c, size in (([(-20, 1700), (210, 1280), (190, 800), (90, 420)], '#5f8a58', 190), ([(-40, 1560), (360, 1480), (660, 1560), (940, 1600)], '#86a86a', 150), ([(-30, 1200), (150, 900), (120, 560), (20, 240)], '#3f6b45', 150)):
                    a.sprig(p, c, size, 12, .4, 44, thick=9, pairs=True, shrink=.7)
            a.group(side, 'translate(%d 0) scale(%d 1)' % (0 if s > 0 else AW, s))
    d.art('Leaves', leaves_, 1.5, seed=21)
    paint(d, 'globe', AX, 110, 330)
    d.ink('Prietenul naturii', SOFT, 200, green, AX, 560, maxw=1380)
    d.ink('DIPLOMĂ VERDE', SPACE, 50, '#a8642f', AX, 800, letters=.3)
    d.ink('Denisa Toma', SOFT_IT, 150, ink, AX, 890, maxw=1100)
    d.ink('a strâns 31 de saci de plastic de pe malul Oltului\nși a convins încă opt colegi să vină cu ea.', GROT_TEXT, 48, ink, AX, 1094, spacing=.12)
    signed(d, 1380, (('Horia Bratu', 'CLUBUL DE MUNTE'), ('22 aprilie 2027', 'DATA')), ink, green, hand=HAND, xs=(AX - 270, AX + 270), wide=420, size=88)
    d.save(DIPLOMA, 'friend-of-nature', 200)


# ---- for sport, music and contests ----

@design
def top_scorer():
    d = Board(WIDE_A4, '#2f8f4e')
    white, yellow = '#ffffff', '#ffe14d'

    def pitch(a):
        for i in range(10):
            box(a, i * AW / 10, 0, AW / 10 + 1, AH, '#2f8f4e' if i % 2 else '#37a05a')
        w = 9
        frame_of(a, 70, 70, AW - 140, AH - 140, white, w)
        stroke(a, [(AX, 70), (AX, AH - 70)], white, w, soft=False)
        disc(a, AX, AY, 300, 'none', white, w)
        for s in (-1, 1):
            e = AX + s * (AX - 70)
            box(a, e if s < 0 else e - 250, AY - 380, 250, 760, 'none', 0, white, w)
            box(a, e if s < 0 else e - 100, AY - 190, 100, 380, 'none', 0, white, w)
        box(a, 430, 250, AW - 860, AH - 500, '#14512c', 30, opacity=.88)
    d.art('Pitch', pitch, 0)
    d.ink('GOLGHETERUL', ANTON, 300, yellow, AX, 320, fit=1260, letters=.01)
    d.ink('TURNEULUI', ANTON, 120, white, AX, d.last[3] + 34, letters=.34)
    d.ink('Rareș Pavel', KAUSHAN, 180, white, AX, 790, maxw=1100)
    d.ink('11 GOLURI  ·  6 MECIURI  ·  ZERO CARTONAȘE', SAIRA, 76, yellow, AX, 1030, letters=.04, maxw=1260)
    signed(d, 1290, (('Gelu Popa', 'ANTRENOR'), ('13 iunie 2027', 'DATA')), white, yellow, hand=HAND, xs=(AX - 260, AX + 260), wide=420, size=92)
    paint(d, 'football', 440, 1090, 430)
    paint(d, 'gold-cup', 1950, 1080, 450)
    d.save(DIPLOMA, 'top-scorer', 200)


@design
def podium_sport():
    d = Board(PAGE_A4, '#f5f5f2')
    red, ink = '#e0312e', '#17181c'

    def speed(a):
        poly(a, [(0, 0), (PW, 0), (PW, 620), (0, 1060)], ink)
        for i, (c, h) in enumerate(((red, 130), ('#f5f5f2', 26), ('#f6a13c', 58), ('#f5f5f2', 20), (red, 24))):
            y = 1060 + sum((130, 26, 58, 20, 24)[:i])
            poly(a, [(0, y), (PW, y - 440), (PW, y - 440 + h), (0, y + h)], c)
        for i in range(16):
            y = a.r.uniform(60, 900)
            x = a.r.uniform(-100, PW * .8)
            l = a.r.uniform(160, 520)
            poly(a, [(x, y), (x + l, y - l * .266), (x + l, y - l * .266 + 5), (x, y + 5)], '#4a4d57')
        halftone(a, 0, 2225, PW, 130, 30, '#cfcfc8', -90)
    d.art('Speed', speed, 0, seed=6)
    d.ink('LOCUL', SPEED, 260, '#ffffff', 130, 170, 'left')
    d.ink('1', SPEED, 760, red, 130, 400, 'left', tall=430)
    paint(d, 'gold-medal', 1180, -8, 620)
    d.ink('DIPLOMĂ SPORTIVĂ', SPEED, 130, ink, 130, 1350, 'left', maxw=1390)
    d.ink('Bogdan Cozma', SPEED, 230, red, 130, 1500, 'left', maxw=1390)
    d.rect(130, 1716, 1390, 8, ink, 'Line')
    d.ink('Crosul de toamnă, 10 km, categoria 18 – 35 de ani\nTimp: 34 min 12 s', GROT_TEXT, 54, ink, 130, 1756, 'left', spacing=.14)
    for q, name, what in ((130, 'Liviu Cernat', 'Arbitru'), (880, '3 octombrie 2027', 'Oradea')):
        d.rect(q, 2130, 600, 5, ink, 'Line')
        d.ink(name, HAND if what == 'Arbitru' else GROT_TEXT, 96 if what == 'Arbitru' else 54, ink, q, 2110, 'left', 'foot')
        d.ink(what, GROT_TEXT, 40, '#6b6d75', q, 2158, 'left')
    d.save(DIPLOMA, 'podium-sport', 200)


@design
def swimming_lanes():
    d = Board(WIDE_A4, '#c9f0fa')
    navy, orange = '#0e3f6e', '#ff7a45'

    def water(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#e8fbff', '#bfeaf7'), 90))
        for i, c in enumerate(('#8fd8ee', '#56bce0', '#2b97cc', '#1a73ad', '#0e4f86')):
            y = 990 + i * 130
            n = 7
            p = [(-60 + (AW + 120) * j / (n * 6), y + math.sin(j / 6 * 2 * math.pi + i * 1.3) * 34) for j in range(n * 6 + 1)]
            a.path(smooth(p) + 'L%d %dL-60 %dZ' % (AW + 60, AH + 40, AH + 40), c)
            stroke(a, [(x, v + 16) for x, v in p], '#ffffff', 5, .35)
        for _ in range(26):
            x, y, r = a.r.uniform(60, AW - 60), a.r.uniform(1200, 1600), a.r.uniform(8, 24)
            disc(a, x, y, r, 'none', '#ffffff', 3.5, opacity=.55)
    d.art('Water', water, 0, seed=3)

    def rope(a):
        for i in range(34):
            x = 20 + i * 70
            y = 1040 + math.sin(i * .5) * 16
            box(a, x, y, 62, 50, orange if i // 2 % 2 == 0 else '#ffffff', 16, dark(orange, .2) if i // 2 % 2 == 0 else '#bcd3e0', 3)
    d.art('Lane rope', rope, 0)
    d.ink('Diplomă de înot', BALOO, 220, navy, AX - 60, 150, maxw=1480)
    d.ink('Delfinul de argint', SURF, 104, orange, AX, 400)
    d.ink('Teodora Mihai', BALOO, 150, '#1a73ad', AX, 590, maxw=1400)
    d.ink('a înotat 50 de metri fără oprire și fără colac.', BALOO, 64, navy, AX, 800)
    d.ink('Bazinul „Delta”, grupa de avansați', BALOO, 50, '#1a73ad', AX, 904)
    paint(d, 'silver-medal', 2090, -8, 300)
    signed(d, 1440, (('Ina Sima', 'ANTRENOR'), ('27 iunie 2027', 'DATA')), '#ffffff', hand=HAND, label=BALOO, xs=(AX - 420, AX + 420), wide=520, size=90, small=40)
    d.save(DIPLOMA, 'swimming-lanes', 200)


@design
def dance_festival():
    d = Board(PAGE_A4, '#fdeef0')
    plum, rose = '#6a2f4f', '#d9778c'

    def ribbon(a):
        box(a, 0, 0, PW, PH, gradient(a, ('#fff8f6', '#fbdfe4', '#f6cdd6'), 100))
        path = [(-80, 1560), (260, 1330), (420, 1700), (180, 2010), (560, 2210), (1050, 1990), (1330, 2230), (1760, 2060)]
        for o, c, w in ((26, '#d98a9c', 78), (0, '#f2a9b8', 78), (-16, '#fbd0d8', 22)):
            stroke(a, [(x, y + o) for x, y in path], c, w)
        path = [(1240, -60), (1500, 180), (1330, 420), (1560, 560), (1760, 420)]
        for o, c, w in ((20, '#d98a9c', 58), (0, '#f2a9b8', 58), (-12, '#fbd0d8', 16)):
            stroke(a, [(x, y + o) for x, y in path], c, w)
        for _ in range(60):
            twinkle(a, a.r.uniform(60, PW - 60), a.r.uniform(60, PH - 60), a.r.uniform(6, 20), a.r.choice(('#ffffff', '#f3c77a')))
    d.art('Ribbon', ribbon, 0, seed=8)
    paint(d, 'pink-satin-bow', 420, 130, 470)
    d.ink('Festivalul', COPPER, 190, rose, PX, 560)
    d.ink('de dans', COPPER, 250, plum, PX, 740)
    d.ink('DIPLOMĂ PENTRU EXPRESIVITATE', SANS, 48, plum, PX, 1030, letters=.22, maxw=1240)
    d.ink('Amalia Tănase', VIBES, 200, plum, PX, 1150, maxw=1240)
    d.ink('pentru un solo care a lăsat sala fără cuvinte\nși apoi, multă vreme, fără scaune libere.', GARAMOND_IT, 64, plum, 930, 1410)
    d.ink('Corina Rădulescu', VIBES, 92, plum, 1130, 1664)
    d.ink('COREGRAF  ·  17 APRILIE 2027', SANS, 36, rose, 1130, 1778, letters=.14)
    d.save(DIPLOMA, 'dance-festival', 200)


@design
def piano_contest():
    d = Board(WIDE_A4, '#fbf9f4')
    ink, red = '#16161a', '#b3272d'

    def keys(a):
        n = 26
        w = AW / n
        box(a, 0, 1250, AW, 404, ink)
        box(a, 0, 1236, AW, 16, red)
        for i in range(n):
            box(a, i * w + 2, 1252, w - 4, 410, gradient(a, ('#e9e6de', '#ffffff'), 90, (0, 1252, AW, 300)), 8)
        for i in range(n + 1):
            if i % 7 in (1, 2, 4, 5, 6):
                box(a, i * w - w * .3, 1244, w * .6, 250, ink, 8)
                box(a, i * w - w * .2, 1250, w * .4, 218, '#34343c', 6)
    d.art('Piano keys', keys, 0)

    def staff(a):
        for i in range(5):
            stroke(a, [(-20, 250 + i * 34 + 60), (500, 190 + i * 34 + 20), (1100, 250 + i * 34), (1700, 200 + i * 34), (AW + 20, 120 + i * 34)], '#bdb7ab', 4)
    d.art('Staff', staff, 0)

    def notes(a):
        for x, y, up, pair in ((620, 290, 1, 1), (1000, 320, 1, 0), (1420, 262, 1, 1), (1900, 250, 1, 0), (2120, 196, 1, 0)):
            for j in range(2 if pair else 1):
                u, v = x + j * 110, y - j * 14
                a.group(lambda: disc(a, 0, 0, 27, ink, ry=20), 'translate(%.1f %.1f) rotate(-20)' % (u, v))
                stroke(a, [(u + 24, v - 6), (u + 24, v - 130)], ink, 7, soft=False)
            if pair:
                poly(a, [(x + 21, y - 142), (x + 137, y - 156), (x + 137, y - 130), (x + 21, y - 116)], ink)
            else:
                a.path('M%.1f %.1fc8 40 52 40 40 92c-4 -36 -30 -40 -40 -48Z' % (x + 24, y - 134), ink)
    d.art('Notes', notes, 0)
    d.place('paint/treble-clef', 170, 110, 200)
    d.ink('Concursul de pian', BODONI, 170, ink, AX, 490, maxw=1500)
    d.ink('DIPLOMĂ  ·  PREMIUL AL II-LEA', SANS, 48, red, AX, 708, letters=.26)
    d.ink('Octavian Rotaru', VIBES, 180, ink, AX, 800, maxw=1300)
    d.ink('Chopin, Nocturna nr. 20 în do diez minor', GARAMOND_IT, 62, ink, AX, 1020)
    d.ink('Maria Lungu', VIBES, 78, ink, 420, 1130, v='foot')
    d.ink('PREȘEDINTELE JURIULUI', SANS, 34, red, 420, 1152, letters=.1)
    d.ink('6 noiembrie 2027', GARAMOND_IT, 62, ink, AW - 420, 1130, v='foot')
    d.ink('DATA', SANS, 34, red, AW - 420, 1152, letters=.1)
    d.save(DIPLOMA, 'piano-contest', 200)


@design
def chess_tournament():
    d = Board(WIDE_A4, '#f3ead9')
    ink, brown = '#2f241f', '#8a5a3a'

    def board(a):
        s = AH / 8
        box(a, 0, 0, s * 5, AH, '#ecd9b8')
        for j in range(8):
            for i in range(5):
                if (i + j) % 2:
                    box(a, i * s, j * s, s + .5, s + .5, '#a8703f')
        box(a, s * 5, 0, 16, AH, ink)
        box(a, 0, 0, s * 5, AH, gradient(a, ('#2f241f', '#a8703f'), 90), opacity=.14)
        for x, y, r in ((380, 1368, 270), (730, 1526, 270)):
            glow(a, x + 20, y, r, '#1a1008', .7, r * .26)
    d.art('Chessboard', board, 0)
    d.place('paint/chess-king', 190, 540, 400)
    d.place('paint/chess-knight', 520, 830, 420)
    x = 1690
    d.ink('TURNEUL DE ȘAH', SPACE, 54, brown, x, 200, letters=.24)
    d.ink('Diplomă', GLOOCK, 240, ink, x, 300, maxw=1080)
    d.ink('Locul I la juniori', EDIT_IT, 100, brown, x, 580)
    d.ink('Eduard Sârbu', GLOOCK, 136, ink, x, 790, maxw=1080)
    d.rule(x, 964, 1000, brown, 4)
    d.ink('șapte partide, șapte victorii și un singur\nceai vărsat pe tablă.', EDIT, 66, ink, x, 1000, spacing=.04)
    signed(d, 1400, (('Tiberiu Micu', 'ARBITRU'), ('14 noiembrie 2027', 'DATA')), ink, brown, hand=HAND, xs=(1420, 1960), wide=440, size=92)
    d.save(DIPLOMA, 'chess-tournament', 200)


@design
def golden_chef():
    d = Board(WIDE_A4, '#d8453c')
    ink, red, gold = '#3a2a24', '#c9342c', '#d99a2b'

    def cloth_(a):
        s = 82.7
        box(a, 0, 0, AW, AH, '#fff8ee')
        for i in range(0, 30, 2):
            box(a, i * s, 0, s, AH, '#e2605a', opacity=.5)
            box(a, 0, i * s, AW, s, '#e2605a', opacity=.5)
        a.path(wavy(190, 190, AW - 380, AH - 380, 14, 92), '#fffaf0', '#ffffff', 10)
        a.path(wavy(226, 226, AW - 452, AH - 452, 12, 90), 'none', red, 5)
    d.art('Tablecloth', cloth_, 0)
    paint(d, 'chef-hat', AX, 120, 380)
    d.place('paint/whisk', 268, 560, 250, turn=-16)
    d.place('paint/gold-star', 1800, 660, 230, turn=14)
    d.ink('Bucătarul de aur', SURF, 210, red, AX + 20, 520, maxw=1120)
    d.ink('DIPLOMĂ DE MĂIESTRIE CULINARĂ', SANS, 46, gold, AX, 780, letters=.2)
    d.ink('Nicoleta Chirilă', KAUSHAN, 150, ink, AX, 876, maxw=1160)
    d.ink('pentru sarmalele care au convins juriul\nsă mai ceară o porție. Și încă una.', GARAMOND_IT, 70, ink, AX, 1076)
    signed(d, 1350, (('Chef Sandu Vlad', 'JURIU'), ('5 septembrie 2027', 'DATA')), ink, red, hand=HAND, xs=(AX - 350, AX + 350), wide=450, size=88)
    d.save(DIPLOMA, 'golden-chef', 200)


@design
def folk_festival():
    d = Board(WIDE_A4, '#fbf6ea')
    red, black = '#b3202a', '#2a2426'

    def weave(a):
        for i in range(0, AW, 9):
            stroke(a, [(i, 0), (i, AH)], '#f0e7d2', 2, soft=False)
        for j in range(0, AH, 9):
            stroke(a, [(0, j), (AW, j)], '#f0e7d2', 2, soft=False)
    d.art('Linen', weave, 0)
    half = int(AW / CELL / 2) + 1

    def band():
        r_, b_ = [], []
        for m in range(-half // 12 * 12 - 12, half + 13, 12):
            r_ += diamond(m, 7, 4, True) + diamond(m + 6, 7, 1)
            b_ += [(m + s * (6 - k), 7 + t * (1 + k)) for k in range(6) for s in (-1, 1) for t in (-1, 1)]
            r_ += [(m + 6 + u, v) for u, v in ((0, 1), (-1, 1), (1, 1), (0, 2), (0, 13), (-1, 13), (1, 13), (0, 12))]
        b_ += [(c, r) for c in range(-half, half + 1) for r in (-1, 15) if c % 2 == 0]
        r_ += [(c, r) for c in range(-half, half + 1) for r in (-3, 17)]
        return r_, b_
    r_, b_ = band()
    for top in (70, AH - 70 - 14 * CELL):
        d.art('Stitches', lambda a: (crosses(a, r_, red, AW, top), crosses(a, b_, black, AW, top)), 0, seed=5)
    d.ink('Festivalul de folclor', GLOOCK, 170, red, AX, 440, maxw=1700)
    d.ink('„Cântec de pe Mureș”', EDIT_IT, 92, black, AX, 638)
    d.ink('DIPLOMĂ  ·  MARELE PREMIU', SANS, 46, red, AX, 774, letters=.28)
    d.ink('Ansamblul „Spicul”', GLOOCK, 118, black, AX, 850, maxw=1500)
    d.ink('pentru portul păstrat, jocul fără cusur și strigăturile de la final.', GARAMOND_IT, 62, black, AX, 1000)
    signed(d, 1176, (('Floarea Pintea', 'JURIU'), ('15 august 2027', 'DATA')), black, red, hand=HAND, xs=(AX - 420, AX + 420), wide=480, size=84)
    d.save(DIPLOMA, 'folk-festival', 200)


# ---- for the family, and for fun ----

@design
def baptism_certificate():
    d = Board(PAGE_A4, '#fffefb')
    ink, blue = '#4a5a70', '#7f9bbd'
    spread(d, 'paper-ice', 80)
    d.art('Frame', lambda a: (a.path(notched(100, 100, PW - 200, PH - 200, 80), '#fffefb', '#c5a55a', 5, .94), a.path(notched(122, 122, PW - 244, PH - 244, 74), 'none', '#c5a55a', 2)), 0)
    paint(d, 'dove-wreath', PX, 170, 660)
    d.ink('Certificat de botez', COPPER, 190, ink, PX, 860, maxw=1240)
    d.ink('Matei Gabriel', VIBES, 190, blue, PX, 1100, maxw=1200)
    d.ink('a primit Sfânta Taină a Botezului\nîn ziua de 16 mai 2027, la Biserica „Sfânta Maria”.', GARAMOND, 62, ink, PX, 1336, spacing=.04)
    for i, (what, value) in enumerate((('PĂRINȚI', 'Laura și Cosmin Pârvu'), ('NAȘI', 'Diana și Sorin Ghica'), ('PREOT', 'Pr. Ioan Moraru'))):
        y = 1630 + i * 130
        based(d, what, SANS, 42, blue, 300, y)
        based(d, value, GARAMOND_IT, 70, ink, 620, y, maxw=740)
        d.rect(300, y + 28, PW - 600, 2, '#c5a55a', 'Line')
    d.ink('„Lăsați copiii să vină la Mine.”', GARAMOND_IT, 60, blue, PX, 2040)
    d.save(DIPLOMA, 'baptism-certificate', 200)


@design
def best_godparents():
    d = Board(WIDE_A4, '#fdf9f2')
    ink, gold = '#4a3b30', '#b18a3c'
    spread(d, 'paper-cream', 90)
    d.art('Frame', lambda a: (frame_of(a, 90, 90, AW - 180, AH - 180, foil(a, 20), 6, 40), frame_of(a, 112, 112, AW - 224, AH - 224, foil(a, 20), 2, 30)), 0)
    d.place('paint/champagne-left', -40, 1000, 760).set_name('Flowers')
    d.place('paint/champagne-right', AW - 720, 1000, 760).set_name('Flowers')
    d.art('Gold dust', lambda a: scattered(a, 60, (300, 190, AW - 600, 1230), lambda x, y, k: disc(a, x, y, a.r.uniform(3, 11), a.r.choice(('#d8b04f', '#f0d78c', '#c99a3e')))), 0, seed=5)
    d.ink('DIPLOMĂ', ROMAN, 74, gold, AX, 220, letters=.5)
    d.ink('Cei mai buni nași', COPPER, 290, ink, AX, 340, maxw=1760)
    d.ink('Roxana și Mihai', VIBES, 180, gold, AX, 690, maxw=1400)
    d.ink('Ne-ați ținut lumânarea, ne-ați ținut de mână\nși ne-ați ținut mereu partea.\nVă mulțumim că ne sunteți alături!', GARAMOND_IT, 68, ink, AX, 930, spacing=.03)
    d.ink('Cu drag, finii Andreea și Paul', GARAMOND, 60, gold, AX, 1236)
    d.ink('4 SEPTEMBRIE 2027', SANS, 40, ink, AX, 1352, letters=.3)
    d.save(DIPLOMA, 'best-godparents', 200)


@design
def dad_of_the_year():
    d = Board(WIDE_A4, '#1f4a5c')
    cream, orange, navy = '#fdf0d5', '#f08a3c', '#173845'

    def retro(a):
        box(a, 0, 0, AW, AH, '#1f6f78')
        sunrays(a, AX, 980, 26, 0, 1900, '#2a8a90', .5)
        for i, c in enumerate(('#f6c65a', orange, '#e2504a')):
            a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1fZ' % (AX - 1010 + i * 62, 1700, 1010 - i * 62, 1010 - i * 62, AX + 1010 - i * 62, 1700), c)
        a.path('M%.1f 1700A824 824 0 0 1 %.1f 1700Z' % (AX - 824, AX + 824), cream)
        frame_of(a, 50, 50, AW - 100, AH - 100, cream, 10, 30)
    d.art('Sunrise', retro, 0)
    d.ink('DIPLOMA OFICIALĂ DE', SAIRA, 76, cream, AX, 130, letters=.2)
    d.ink('Tatăl anului', SURF, 360, '#fdf0d5', AX, 250, fit=1640, shadow=(10, 12, navy, 0, 1.0))
    paint(d, 'mug-moustache', AX, 920, 290, 'middle')
    d.ink('Tati Marius', SURF, 130, '#e2504a', AX, 1096, maxw=1100)
    d.ink('repară orice, mai puțin glumele.\nAcelea sunt deja perfecte.', SAIRA, 74, navy, AX, 1274, spacing=-.16, letters=.02)
    d.ink('Semnat: Irina și Vlăduț', HAND, 72, '#e2504a', AX, 1512)
    paint(d, 'blue-rosette', 320, 900, 370)
    d.ink('Nr. 1', SAIRA, 92, navy, 320, 900 + 180, v='middle')
    paint(d, 'gold-cup', 2030, 960, 380)
    d.save(DIPLOMA, 'dad-of-the-year', 200)


@design
def best_grandmother():
    d = Board(PAGE_A4, '#fff4f1')
    ink, rose = '#5a3f48', '#c95f78'
    spread(d, 'paper-blush', 90)
    d.art('Lace', lambda a: (a.path(scallop(120, 120, PW - 240, PH - 240, 52), '#fffdfa', '#eab7bd', 5), [disc(a, x, y, 9, '#eab7bd') for x in range(196, PW - 180, 53) for y in (182, PH - 182)], frame_of(a, 210, 210, PW - 420, PH - 420, '#eab7bd', 3, 24)), 0)
    d.place('paint/peonies-top', 60, 50, 700).set_name('Peonies')
    d.place('paint/peonies-foot', PW - 590, PH - 690, 540).set_name('Peonies')
    d.ink('DIPLOMĂ', SANS, 56, rose, 1130, 330, letters=.5)
    d.ink('pentru', GARAMOND_IT, 72, ink, 1130, 440)
    d.ink('Cea mai bună', KAUSHAN, 150, ink, PX, 760, maxw=1120)
    d.ink('bunică', KAUSHAN, 320, rose, PX, 910, maxw=1060)
    d.ink('Buni Viorica', VIBES, 160, ink, PX, 1250, maxw=1100)
    d.ink('pentru clătitele de duminică,\npoveștile de seară și buzunarele\nîn care mereu era câte o bomboană.', GARAMOND, 66, ink, PX, 1425, spacing=.04)
    paint(d, 'yarn', 440, 2110, 380, 'foot')
    d.ink('Cu dragoste,\nnepoții', KAUSHAN, 74, rose, 820, 1860, maxw=420)
    d.save(DIPLOMA, 'best-grandmother', 200)


@design
def summer_camp():
    d = Board(WIDE_A4, '#ffd9a0')
    ink, cream = '#1f3b3a', '#fff3dc'

    def land(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#f5764f', '#fba35c', '#ffd58a', '#ffeebc'), 90, (0, 0, AW, 1150)))
        glow(a, 1900, 560, 330, '#fff6d8', .9)
        disc(a, 1900, 560, 104, '#fff3cf')
        peaks(a, [(320, 560, 560), (980, 690, 430), (1560, 620, 520), (2140, 520, 560)], 1200, '#7f6f8c', '#fff6ea', '#6a5c7a')
        hills(a, 1120, 50, '#4f7f74', 3, phase=.6)
        for i in range(34):
            x = i * 72 + a.r.uniform(-20, 20)
            if 520 < x < 1840:
                continue
            fir(a, x, 1260 + a.r.uniform(-30, 30), a.r.uniform(130, 230), a.r.choice(('#2f5d55', '#27504a', '#3a6b5e')))
        hills(a, 1270, 34, '#2f5d4f', 2, phase=2.0)
        hills(a, 1420, 26, ink, 2, phase=4.0)
    d.art('Mountains', land, 0, seed=10)
    d.ink('Tabăra „Poiana Ursului”', SPACE, 58, ink, AX, 130, letters=.06)
    d.ink('Diploma campistului', GROOVY, 200, '#fffaf0', AX, 236, maxw=1900, shadow=(0, 8, '#8f3a24', 0, .9))
    d.art('Board', lambda a: (shade(a, AX - 660, 560, 1320, 560, 30, 16, .3), box(a, AX - 660, 560, 1320, 560, cream, 30), frame_of(a, AX - 634, 586, 1268, 508, '#e2855a', 5, 18)), 0)
    d.ink('Casian Moldovan', GROOVY, 130, '#c9502f', AX, 640, maxw=1160)
    d.ink('a dormit în cort, a aprins focul cu un singur chibrit\nși a dus cântecul până la capăt, chiar și la ploaie.', GROT_TEXT, 46, ink, AX, 820, spacing=.12)
    d.ink('Șef de tabără: Nea Costel  ·  iulie 2027', HAND, 68, ink, AX, 988)
    paint(d, 'tent-and-fire', AX, 1600, 800, 'foot')
    d.save(DIPLOMA, 'summer-camp', 200)


@design
def santas_helper():
    d = Board(PAGE_A4, '#b3202a')
    red, green, cream = '#b3202a', '#2f5d45', '#fffaf0'

    def candy(a):
        box(a, 0, 0, PW, PH, '#ffffff')
        for i in range(-20, 16):
            poly(a, [(i * 124, PH), (i * 124 + PH, 0), (i * 124 + PH + 62, 0), (i * 124 + 62, PH)], red)
        shade(a, 90, 90, PW - 180, PH - 180, 36, 8, .25)
        box(a, 90, 90, PW - 180, PH - 180, cream, 36)
        frame_of(a, 122, 122, PW - 244, PH - 244, green, 5, 22)
        for _ in range(46):
            x, y = a.r.uniform(160, PW - 160), a.r.uniform(160, PH - 160)
            snowflake(a, x, y, a.r.uniform(14, 34), '#dbe6ea')
    d.art('Candy border', candy, 0, seed=12)
    d.ink('De la Polul Nord, atelierul de jucării', CAVEAT, 72, green, PX, 210)
    d.ink('Ajutorul lui', KAUSHAN, 170, green, PX, 330, maxw=1200)
    d.ink('Moș Crăciun', KAUSHAN, 260, red, PX, 530, maxw=1260)
    d.ink('este declarat în mod oficial', CAVEAT, 84, green, PX, 860)
    d.ink('Maia', KAUSHAN, 220, red, PX, 970, maxw=1100)
    d.rule(PX, 1204, 900, green, 4)
    d.ink('care a fost cuminte aproape tot anul,\na împodobit bradul și a lăsat fursecuri\nși lapte lângă șemineu.', CAVEAT, 84, '#4a3a36', PX, 1246, spacing=-.02)
    paint(d, 'christmas-mouse', 460, 2190, 440, 'foot')
    d.ink('Moș Crăciun', BRUSH_SCRIPT, 150, red, 1090, 1720)
    d.rect(820, 1858, 540, 4, green, 'Line')
    d.ink('24 decembrie 2027', CAVEAT, 66, green, 1090, 1880)
    paint(d, 'red-wax-seal', 1090, 1962, 210)
    d.save(DIPLOMA, 'santas-helper', 200)


@design
def happy_pensioner():
    d = Board(WIDE_A4, '#bfe6f2')
    navy, coral, cream = '#1f4a6b', '#ef6a56', '#fff6e2'

    def beach(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#8fd3ee', '#d8f3f6', '#fff0cf'), 90, (0, 0, AW, 1060)))
        glow(a, 290, 260, 420, '#fff2b0', .9)
        disc(a, 290, 260, 120, '#ffd75e')
        box(a, 0, 1010, AW, 300, '#3fa9c4')
        for i in range(4):
            stroke(a, [(x, 1060 + i * 52 + math.sin(x / 70 + i) * 7) for x in range(-40, AW + 80, 50)], '#ffffff', 5, .45)
        a.path('M-20 1290C400 1210 760 1330 1200 1270S1960 1220 %d 1300V%dH-20Z' % (AW + 20, AH + 20), '#f6dca6')
        a.path('M-20 1290C400 1210 760 1330 1200 1270S1960 1220 %d 1300' % (AW + 20), 'none', '#ffffff', 16, .8)
        for x, y, s in ((620, 200, 1), (860, 120, .7)):
            at(a, x, y, lambda: stroke(a, [(-60, 0), (-28, -22), (0, 6), (28, -22), (60, 0)], navy, 8), s)
    d.art('Seaside', beach, 0, seed=5)
    d.place('paint/deck-chair', 70, 560, 940).set_name('Deck chair')
    x = 1620
    d.ink('Diplomă de', SOFT, 130, navy, x, 170, maxw=1000)
    d.ink('pensionar fericit', SOFT, 200, coral, x, 320, maxw=1300)
    d.ink('Domnul Nelu Apostol', SOFT_IT, 120, navy, x, 540, maxw=1250)
    d.art('Card', lambda a: (shade(a, 1010, 730, 1220, 330, 34, 14, .25), box(a, 1010, 730, 1220, 330, cream, 34)), 0)
    d.ink('este scutit pe viață de ședințe, rapoarte\nși ceasul deșteptător și are voie să spună\n„nu pot, sunt ocupat” de la ora zece.', GROT_TEXT, 50, navy, x, 794, spacing=.14)
    d.ink('Îți vom simți lipsa!', HAND, 130, '#c9452f', x, 1350)
    d.ink('Colegii  ·  30 iulie 2027', HAND, 80, navy, x, 1490)
    d.save(DIPLOMA, 'happy-pensioner', 200)


@design
def pet_adoption():
    d = Board(PAGE_A4, '#f7e7d3')
    ink, teal, orange = '#3f2f27', '#2f7d7a', '#e8813f'
    d.art('Frame', lambda a: (box(a, 0, 0, PW, PH, teal), box(a, 70, 70, PW - 140, PH - 140, '#fdf4e6', 60), frame_of(a, 104, 104, PW - 208, PH - 208, orange, 6, 40)), 0)
    paint(d, 'paw-prints', 1370, 640, 300)
    d.place('paint/paw-prints', 1120, 1950, 360, turn=10)
    d.ink('Certificat de adopție', SOFT, 170, ink, PX, 260, maxw=1260)
    d.ink('Din acest moment, suntem o familie', HAND, 92, teal, PX, 470)
    d.picture('birthday-story-1', PX - 330, 620, 660, 660, 'ellipse', border=(20, orange), focus=(.5, .3))
    d.ink('Nuca', SOFT, 200, orange, PX, 1340, maxw=900)
    for i, (what, value) in enumerate((('Familia', 'Oana și Dragoș Crețu'), ('Născut', 'martie 2027'), ('Îi place', 'papucul stâng'))):
        y = 1660 + i * 112
        based(d, what, GROT, 46, teal, 250, y)
        based(d, value, HAND, 92, ink, 560, y, maxw=820)
        d.rect(250, y + 24, PW - 500, 3, '#e6cfae', 'Line')
    d.ink('Adăpostul „Patru lăbuțe”  ·  20 mai 2027', GROT_TEXT, 46, ink, 250, 2050, 'left', maxw=860)
    d.save(DIPLOMA, 'pet-adoption', 200)


@design
def old_parchment_diploma():
    d = Board(WIDE_A4, '#f3e3bf')
    ink, red = '#4a2c1a', '#8f2a24'
    loaded = d.full('paint/old-parchment-wide')
    loaded.set_name('Parchment')

    def frame(a):
        for m, w in ((120, 9), (144, 3)):
            frame_of(a, m, m, AW - 2 * m, AH - 2 * m, ink, w)
        for fx, fy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
            flourish(a, 168 if fx > 0 else AW - 168, 168 if fy > 0 else AH - 168, 260, ink, 8, (fx, fy))
    d.art('Ink frame', frame, 1.5, seed=3)
    d.ink('Diplomă', BLACKLETTER, 330, ink, AX, 230, maxw=1300)
    d.ink('de cavaler al mesei rotunde', BLACKLETTER, 100, red, AX, 580)
    d.ink('Facem știre tuturor că', GARAMOND_IT, 68, ink, AX, 740)
    d.ink('Sir Cristian cel Viteaz', BLACKLETTER, 170, red, AX, 836, maxw=1500)
    d.ink('a răpus balaurul din debara și apără de azi înainte castelul,\nprințesele și ultima felie de tort.', GARAMOND, 66, ink, AX, 1046, spacing=.03)
    paint(d, 'red-wax-seal', AX, 1216, 250)
    signed(d, 1376, (('Regele Arthur', 'REGELE'), ('Anul 2027', 'ÎN CASTEL')), ink, hand=COPPER, label=GARAMOND, xs=(770, AW - 770), wide=440, size=100, small=42)
    d.save(DIPLOMA, 'old-parchment-diploma', 200)


# ---- contests and courses ----

@design
def singing_contest():
    d = Board(PAGE_A4, '#2a1046')
    pink, sun, pale = '#ff6fa8', '#ffcb52', '#f3e6ff'

    def stage(a):
        box(a, 0, 0, PW, PH, gradient(a, ('#1a0a33', '#4a1a78', '#8a2a86'), 90))
        for x, turn, c in ((180, 16, '#ff8fc0'), (PX, 0, '#ffe2a0'), (PW - 180, -16, '#9fb8ff')):
            a.group(lambda c=c: poly(a, [(-40, 0), (40, 0), (500, 2800), (-500, 2800)], gradient(a, (c, '#4a1a78'), 90, (-500, 0, 1000, 2400)), opacity=.34), 'translate(%.1f -60) rotate(%.1f)' % (x, turn))
        for i in range(70):
            x, y = a.r.uniform(30, PW - 30), a.r.uniform(30, PH - 30)
            disc(a, x, y, a.r.uniform(3, 11), a.r.choice((pink, sun, '#ffffff')), opacity=a.r.uniform(.25, .8))
        disc(a, PX, 470, 330, '#ffffff', opacity=.1, ry=330)
    d.art('Stage', stage, 0, seed=11)
    paint(d, 'microphone', PX, 110, 470, name_='Microphone')
    d.ink('FESTIVALUL „GLAS DE MAI”', SANS, 50, sun, PX, 870, letters=.24)
    d.ink('Trofeul', GROOVY, 290, '#ffffff', PX, 960, maxw=1300)
    d.ink('pentru cea mai frumoasă voce', GARAMOND_IT, 72, pale, PX, 1290)
    d.ink('Antonia Vlaicu', VIBES, 200, sun, PX, 1410, maxw=1300)
    d.ink('a cântat fără microfon când s-a luat curentul,\niar sala a uitat să mai aprindă lumina.', GARAMOND, 62, pale, PX, 1680, spacing=.06)
    signed(d, 2090, (('Silviu Rus', 'PREȘEDINTELE JURIULUI'), ('22 mai 2027', 'DATA')), '#ffffff', sun, xs=(450, PW - 450), wide=500)
    d.save(DIPLOMA, 'singing-contest', 200)


@design
def theatre_festival():
    d = Board(WIDE_A4, '#fff4dc')
    red, gold, ink = '#a51d2d', '#c79a41', '#37161a'

    def curtain(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#fff8e6', '#f6e2b8'), 90))
        tones = ('#7c1220', '#b3202f', '#cf3744', '#a51d2d', '#7c1220')
        for s in (0, 1):
            for i in range(6):
                edge = lambda k: [(k * 76, 0), (k * 71, 620), (k * 48, 1060), (k * 64, AH)]
                left, right = smooth(edge(i)), smooth([(x + 2, y) for x, y in reversed(edge(i + 1))])
                form = left + right.replace('M', 'L', 1) + 'Z'
                draw = lambda form=form: a.path(form, gradient(a, tones, 0))
                a.group(draw, 'translate(%d 0) scale(-1 1)' % AW) if s else draw()
            tie = lambda: box(a, -30, 1040, 340, 44, gold, 22)
            a.group(tie, 'translate(%d 0) scale(-1 1)' % AW) if s else tie()
        n = 9
        for i in range(n):
            w = AW / n
            x = i * w
            a.path('M%.1f -10h%.1fv120a%.1f 110 0 0 1 -%.1f 0Z' % (x, w, w / 2, w), gradient(a, tones, 0))
            a.path('M%.1f 110a%.1f 110 0 0 1 -%.1f 0' % (x + w, w / 2, w), 'none', gold, 14)
    d.art('Curtain', curtain, 0)
    paint(d, 'theatre-masks', AX, 250, 480, name_='Masks')
    d.ink('FESTIVALUL DE TEATRU ȘCOLAR', SANS, 46, red, AX, 666, letters=.24)
    d.ink('Premiul pentru rol principal', GLOOCK, 112, ink, AX, 744, maxw=1420)
    d.ink('Luca Șerban', VIBES, 190, red, AX, 890, maxw=1300)
    d.ink('a fost un rege atât de convingător, încât la pauză\nregizorul i-a adus singur apa.', GARAMOND_IT, 60, ink, AX, 1130, spacing=.04)
    signed(d, 1440, (('Marina Duca', 'REGIZOR'), ('27 martie 2027', 'DATA')), ink, gold, xs=(AX - 340, AX + 340), wide=460)
    d.save(DIPLOMA, 'theatre-festival', 200)


@design
def photo_contest():
    d = Board(WIDE_A4, '#17181b')
    sun, pale = '#ffb52e', '#e9e6df'

    def film(a):
        box(a, 0, 0, AW, AH, '#17181b')
        for y in (40, AH - 100):
            for i in range(24):
                box(a, 30 + i * 98, y, 56, 60, '#f4efe4', 12)
        box(a, 0, 140, AW, 5, '#3b3d44')
        box(a, 0, AH - 145, AW, 5, '#3b3d44')
    d.art('Film', film, 0)
    d.picture('kyoto-1', 130, 210, 930, 1234, 'rect', border=(14, '#f4efe4'), focus=(.5, .5))
    x = 1180
    d.ink('27A', TYPED, 44, sun, AW - 130, 186, 'right')
    d.ink('CONCURS DE FOTOGRAFIE', SPACE, 46, sun, x, 240, 'left', letters=.1)
    d.ink('Fotografia\nanului', EDIT, 240, '#ffffff', x, 330, 'left', spacing=-.16, maxw=1020)
    d.ink('Matei Ardeleanu', EDIT_IT, 124, sun, x, 850, 'left', maxw=1020)
    d.ink('pentru „Dimineața, înaintea tuturor”,\no fotografie pentru care s-a trezit la patru\nși a așteptat două ore să plece un turist.', GROT_TEXT, 46, pale, x, 1010, 'left', spacing=.14, maxw=1020)
    d.rect(x, 1410, 460, 3, sun, 'Line')
    based(d, 'Olga Danciu', HAND, 92, '#ffffff', x, 1388)
    d.ink('Curator', GROT_TEXT, 38, sun, x, 1430, 'left')
    paint(d, 'old-camera', 1990, 1216, 330, name_='Camera')
    d.save(DIPLOMA, 'photo-contest', 200)


@design
def marathon_finisher():
    d = Board(WIDE_A4, '#ff5a36')
    ink, paper, blue = '#16204a', '#fffdf7', '#2456d6'

    def bib(a):
        for i in range(11):
            poly(a, [(-500 + i * 300, AH), (-380 + i * 300, AH), (520 + i * 300, 0), (400 + i * 300, 0)], '#ff7350')
        shade(a, 190, 170, AW - 380, AH - 340, 50, 26, .34)
        box(a, 190, 170, AW - 380, AH - 340, paper, 50)
        a.path('M240 170h%da50 50 0 0 1 50 50v190h-%dv-190a50 50 0 0 1 50 -50Z' % (AW - 480, AW - 380), blue)
        box(a, 190, 1290, AW - 380, 10, blue)
        for x in (270, AW - 270):
            for y in (250, AH - 250):
                disc(a, x, y, 26, '#ff5a36')
                disc(a, x, y, 26, 'none', '#c9ccd6', 8)
    d.art('Number', bib, 0)
    d.ink('MARATONUL DUNĂRII', SPEED, 150, '#ffffff', AX, 290, v='middle', letters=.02, maxw=1500)
    d.ink('42', SPEED, 560, ink, 330, 476, 'left', letters=-.03)
    d.ink(',195 km', SPEED, 190, '#ff5a36', 850, 886, 'left', v='foot')
    d.ink('FINALIST', SPEED, 150, blue, AW - 300, 490, 'right', maxw=760)
    d.ink('3:58:21', SPEED, 220, ink, AW - 300, 660, 'right', maxw=800)
    d.ink('Robert Iancu', SPEED, 170, ink, 330, 990, 'left', maxw=1000)
    d.ink('locul 412 din 1.806 și primul\ncare a zâmbit la poza de la sosire', GROT_TEXT, 46, ink, AW - 300, 990, 'right', spacing=.14)
    for x, name, what in ((330, 'Adi Neagoe', 'Director de cursă'), (1000, '3 octombrie 2027', 'Brăila'), (1560, 'Nr. 2714', 'Număr de concurs')):
        based(d, name, HAND if x == 330 else GROT_TEXT, 80 if x == 330 else 50, ink, x, 1380)
        d.ink(what, GROT_TEXT, 36, blue, x, 1402, 'left')
    d.save(DIPLOMA, 'marathon-finisher', 200)


@design
def first_aid_course():
    d = Board(WIDE_A4, '#f3faf6')
    green, ink = '#1f9a67', '#173a30'

    def kit(a):
        box(a, 0, 0, 760, AH, green)
        for i in range(-4, 16):
            poly(a, [(i * 130, 0), (i * 130 + 50, 0), (i * 130 - 500, AH), (i * 130 - 550, AH)], '#27a672', opacity=.8)
        box(a, 740, 0, AW, AH, '#f3faf6')
        shade(a, 130, 560, 500, 560, 60, 20, .3)
        a.path(box_path(270, 450, 220, 170, 50), 'none', '#f7f4ec', 40)
        box(a, 110, 560, 540, 500, '#f7f4ec', 60)
        box(a, 110, 780, 540, 16, '#d9d4c4')
        disc(a, 380, 810, 150, '#ffffff')
        box(a, 342, 708, 76, 204, green, 12)
        box(a, 278, 772, 204, 76, green, 12)
        beat = [(760, 176), (1500, 176), (1560, 120), (1610, 250), (1670, 50), (1730, 210), (1770, 176), (AW, 176)]
        stroke(a, beat, '#bfe3d3', 9, soft=False)
    d.art('First-aid kit', kit, 0)
    x = 890
    d.ink('CURS DE PRIM AJUTOR', SANS, 52, green, x, 290, 'left', letters=.24)
    d.ink('Mâini care\nștiu ce fac', SOFT, 200, ink, x, 380, 'left', spacing=-.1, maxw=1300)
    d.ink('Gabriela Stroe', SOFT_IT, 130, green, x, 850, 'left', maxw=1280)
    d.ink('a absolvit cursul de 16 ore: resuscitare, bandaje,\npoziția de siguranță și, mai ales, păstrarea calmului.', GROT_TEXT, 48, ink, x, 1020, 'left', spacing=.14)
    signed(d, 1390, (('Sorin Albu', 'INSTRUCTOR'), ('6 martie 2027', 'DATA')), ink, green, hand=HAND, xs=(x + 250, x + 880), wide=500, size=96)
    d.save(DIPLOMA, 'first-aid-course', 200)


@design
def blood_donor():
    d = Board(PAGE_A4, '#fff5f2')
    red, ink = '#d3283a', '#4a1a22'

    def drop(a):
        for i, c in enumerate(('#fde3de', '#fbcfc9')):
            r = 690 - i * 130
            disc(a, PX, 700, r, c)
        x, y, r = PX, 760, 330
        a.path('M%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fA%.1f %.1f 0 1 0 %.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1fZ' % (
            x, y - 590, x - 60, y - 400, x - r, y - 220, x - r, y, r, r, x + r, y, x + r, y - 220, x + 60, y - 400, x, y - 590), gradient(a, ('#ee4a55', '#c01f31'), 70))
        a.path('M%.1f %.1fC%.1f %.1f %.1f %.1f %.1f %.1f' % (x - 236, y + 30, x - 236, y - 120, x - 160, y - 240, x - 90, y - 330), 'none', '#ffffff', 26, .5)
        a.path(heart_path(x, y + 10, 150), '#ffffff')
        beat = [(x - 300, y + 4), (x - 70, y + 4), (x - 36, y - 46), (x + 4, y + 70), (x + 44, y - 20), (x + 64, y + 4), (x + 300, y + 4)]
        clipped(a, heart_path(x, y + 10, 150), lambda: stroke(a, beat, red, 13, soft=False))
    d.art('Drop', drop, 0)
    d.ink('Mulțumim,', VIBES, 190, red, PX, 1190)
    d.ink('donatorule!', SOFT, 190, ink, PX, 1390, maxw=1300)
    d.ink('Ovidiu Marcu', GLOOCK, 110, red, PX, 1630, maxw=1200)
    d.ink('A donat sânge de zece ori. Undeva, niște oameni\npe care nu-i va cunoaște sunt bine datorită lui.', GARAMOND, 60, ink, PX, 1790, spacing=.06)
    signed(d, 2110, (('Dr. Lia Moga', 'CENTRUL DE DONARE'), ('14 iunie 2027', 'DATA')), ink, red, hand=HAND, xs=(450, PW - 450), wide=480, size=92)
    d.save(DIPLOMA, 'blood-donor', 200)


# ---- at work and at home ----

@design
def years_of_service():
    d = Board(WIDE_A4, '#101a2e')
    gold, pale = '#d9b25f', '#e9e4d4'

    def back(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#0c1424', '#1c2c4c', '#0c1424'), 20))
        g = foil(a, 30)
        for i in range(25):
            p = [polar(660, 800, d_, 470 + i * 11) for d_ in range(118 + i * 2, 423 - i * 2, 4)]
            a.path('M' + 'L'.join('%.1f %.1f' % q for q in p), 'none', gold, 2.2, 1 - i * .036)
        frame_of(a, 60, 60, AW - 120, AH - 120, g, 4)
    d.art('Lines', back, 0)
    d.dress(d.ink('25', BODONI, 620, gold, 650, 790, v='middle'), 'GOLD')
    d.ink('DE ANI ÎMPREUNĂ', SANS, 50, pale, 650, 1090, letters=.28)
    x = 1290
    d.rect(x, 330, 3, 1000, gold, 'Line')
    x += 90
    d.ink('Diplomă de\nfidelitate', EDIT, 170, pale, x, 320, 'left', spacing=-.14, maxw=800)
    d.ink('Mariana Ispas', EDIT_IT, 124, gold, x, 726, 'left', maxw=800)
    d.ink('pentru un sfert de secol în care\na știut unde e fiecare dosar și\ncum își bea fiecare cafeaua.', GARAMOND, 62, pale, x, 890, 'left', spacing=.06)
    d.rect(x, 1290, 520, 3, gold, 'Line')
    based(d, 'Dragoș Pană', VIBES, 100, pale, x, 1268)
    d.ink('DIRECTOR GENERAL, 1 MARTIE 2027', SANS, 36, gold, x, 1314, 'left', letters=.08)
    d.save(DIPLOMA, 'years-of-service', 200)


@design
def best_colleague():
    d = Board(WIDE_A4, '#d7a877')
    ink = '#2b2a33'

    def board(a):
        box(a, 0, 0, AW, AH, '#d2a16c')
        for i in range(2600):
            x, y = a.r.uniform(0, AW), a.r.uniform(0, AH)
            disc(a, x, y, a.r.uniform(2, 7), a.r.choice(('#b98450', '#e3bd8e', '#c48f5a')), opacity=.6)
        frame_of(a, 0, 0, AW, AH, '#8a5a34', 90)

        def note(x, y, w, h, c, turn, pin):
            def draw():
                shade(a, -w / 2, -h / 2, w, h, 4, 16, .34)
                box(a, -w / 2, -h / 2, w, h, c)
                poly(a, [(w / 2 - 70, h / 2), (w / 2, h / 2 - 70), (w / 2 - 60, h / 2 - 60)], dark(c, .14))
                disc(a, 6, -h / 2 + 44, 24, '#000000', opacity=.18)
                disc(a, 0, -h / 2 + 36, 24, pin)
                disc(a, -7, -h / 2 + 29, 7, '#ffffff', opacity=.8)
            a.group(draw, 'translate(%.1f %.1f) rotate(%.1f)' % (x, y, turn))
        note(430, 480, 500, 470, '#ffe16b', -4, '#e4472f')
        note(440, 1130, 500, 470, '#a8e0c2', 3, '#2456d6')
        note(2000, 1190, 400, 390, '#ffb3c4', -3, '#1f9a67')
        note(1250, 800, 980, 1210, '#fffdf6', 0, '#e4472f')
    d.art('Cork board', board, 0, seed=6)
    d.ink('Ține minte\nziua tuturor', HAND, 92, ink, 430, 420, spacing=-.1, maxw=430)
    d.ink('Repară\nimprimanta', HAND, 92, ink, 440, 1070, spacing=-.1, maxw=430)
    d.ink('Aduce\ncovrigi', HAND, 92, ink, 2000, 1130, spacing=-.1, maxw=340)
    x = 1250
    d.ink('DIPLOMĂ PENTRU', SANS, 44, '#e4472f', x, 310, letters=.3)
    d.ink('Cel mai bun\ncoleg', SOFT, 150, ink, x, 390, spacing=-.1, maxw=860)
    d.ink('Paul Gavrilă', SURF, 116, '#2456d6', x, 730, maxw=860)
    d.ink('Votat în unanimitate la bucătărie,\nîntre două ședințe care puteau\nfi e-mailuri.', GARAMOND, 58, ink, x, 940, spacing=.05)
    d.rect(x - 250, 1290, 500, 3, ink, 'Line')
    based(d, 'Tot biroul', HAND, 100, ink, x, 1268, 'center')
    d.ink('5 februarie 2027', SANS, 38, '#77705f', x, 1312)
    paint(d, 'mug-heart', 1960, 400, 360, name_='Mug')
    d.save(DIPLOMA, 'best-colleague', 200)


@design
def best_mother():
    d = Board(WIDE_A4, '#fff3ee')
    ink, rose_ = '#5a3540', '#d0637a'
    spread(d, 'paper-blush', 60)
    d.art('Frame', lambda a: (a.path(scallop(150, 130, AW - 300, AH - 260, 64), '#fffaf6'), frame_of(a, 226, 206, AW - 452, AH - 412, '#e5a9b2', 4, 30)), 0)
    paint(d, 'peonies-top', AX + 30, -20, 640, name_='Peonies')
    d.ink('DIPLOMĂ', SANS, 50, rose_, AX, 560, letters=.5)
    d.ink('Mama anului', VIBES, 300, rose_, AX, 640, maxw=1500)
    d.ink('și a tuturor celorlalți ani', GARAMOND_IT, 70, ink, AX, 960)
    d.ink('pentru ghetele uscate pe calorifer, pentru „ai mâncat?”\nși pentru că știe mereu unde e cealaltă șosetă.', GARAMOND, 60, ink, AX, 1080, spacing=.05)
    signed(d, 1370, (('Ana și Tudor', 'COPIII'), ('8 martie 2027', 'DATA')), ink, rose_, hand=HAND, xs=(AX - 340, AX + 340), wide=460, size=100)
    d.save(DIPLOMA, 'best-mother', 200)


@design
def best_grandfather():
    d = Board(PAGE_A4, '#f0e4cd')
    ink, brown, green = '#35291f', '#8a4f2a', '#3f5f4a'

    def label(a):
        box(a, 0, 0, PW, PH, green)
        for i in range(-16, 24):
            stroke(a, [(i * 110, 0), (i * 110 + PH * .6, PH)], '#4a6e56', 3, soft=False)
            stroke(a, [(i * 110 + PH * .6, 0), (i * 110, PH)], '#4a6e56', 3, soft=False)
        a.path(notched(110, 110, PW - 220, PH - 220, 130), '#f0e4cd', '#d9b25f', 12)
        a.path(notched(144, 144, PW - 288, PH - 288, 122), 'none', brown, 4)
        ornament_y = 1010
        for s in (-1, 1):
            a.line([(PX + s * 40, ornament_y), (PX + s * 200, ornament_y - 16), (PX + s * 420, ornament_y)], 9, 2, brown)
        a.path(star_path(PX, ornament_y, 26), brown)
    d.art('Label', label, 0)
    paint(d, 'mug-moustache', PX, 250, 400, name_='Mug')
    d.ink('SE CERTIFICĂ FAPTUL CĂ', SANS, 44, brown, PX, 700, letters=.3)
    d.ink('Bunicul Ilie', SURF, 150, green, PX, 784, maxw=1200)
    d.ink('este cel mai bun', GARAMOND_IT, 76, ink, PX, 1080)
    d.ink('BUNIC', SLAB, 330, brown, PX, 1190, maxw=1160)
    d.ink('din lume', VIBES, 170, ink, PX, 1480)
    d.ink('Repară biciclete, spune povești cu final schimbat\nși trișează la table numai ca să câștigăm noi.', GARAMOND, 60, ink, PX, 1730, spacing=.06, maxw=1240)
    d.rect(PX - 250, 2040, 500, 3, brown, 'Line')
    based(d, 'Nepoții tăi', HAND, 100, ink, PX, 2018, 'center')
    d.ink('3 OCTOMBRIE 2027', SANS, 38, brown, PX, 2064, letters=.1)
    d.save(DIPLOMA, 'best-grandfather', 200)


@design
def first_milk_tooth():
    d = Board(WIDE_A4, '#d9ecfb')
    ink, pink = '#34406e', '#e5739a'

    def sky(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#c9d8fb', '#e6dcfb', '#fde4ee'), 60))
        for i in range(40):
            x, y = a.r.uniform(30, AW - 30), a.r.uniform(30, AH - 30)
            twinkle(a, x, y, a.r.uniform(12, 34), '#ffffff')
        shade(a, 800, 140, 1400, AH - 280, 70, 16, .16)
        box(a, 800, 140, 1400, AH - 280, '#ffffff', 70, opacity=.9)
        frame_of(a, 830, 170, 1340, AH - 340, '#f3b9cc', 6, 50)
    d.art('Sky', sky, 0, seed=9)
    paint(d, 'milk-tooth', 400, 640, 540, name_='Tooth')
    paint(d, 'fairy-pink', 530, 130, 440, name_='Tooth fairy')
    x = 1500
    d.ink('DE LA ZÂNA MĂSELUȚĂ', SANS, 50, pink, x, 270, letters=.24)
    d.ink('Primul dințișor', BALOO, 180, ink, x, 366, maxw=1140)
    d.ink('Diplomă de curaj pentru', GARAMOND_IT, 66, ink, x, 600)
    d.ink('Eva', SURF, 190, pink, x, 690, maxw=1100)
    d.ink('L-am găsit sub pernă, curat și lucios.\nL-am pus la loc de cinste, în palatul meu de dinți.\nSpală-i frumos și pe ceilalți!', HAND, 64, ink, x, 980)
    signed(d, 1400, (('Zâna Măseluță', 'CU DRAG'), ('12 februarie 2027', 'NOAPTEA, TÂRZIU')), ink, pink, hand=BRUSH_SCRIPT, xs=(x - 320, x + 320), wide=480, size=100)
    d.save(DIPLOMA, 'first-milk-tooth', 200)


@design
def garden_of_the_year():
    d = Board(WIDE_A4, '#f8f6e6')
    ink, green, coral = '#2f4a35', '#55803f', '#d9604a'
    d.art('Lawn', lambda a: (box(a, 0, 0, AW, AH, gradient(a, ('#e6f3f4', '#fbf8e6'), 90)), hills(a, 1330, 40, '#cfe0a8', 3, phase=.8), hills(a, 1450, 30, '#a9c67c', 3, phase=2.6)), 0, seed=3)
    paint(d, 'fence', 270, 1540, 540, 'foot', name_='Fence')
    paint(d, 'fence', AW - 270, 1540, 540, 'foot', name_='Fence')
    paint(d, 'jug-of-tulips', 330, 1600, 430, 'foot', name_='Tulips')
    paint(d, 'lavender-tall', AW - 300, 1610, 330, 'foot', name_='Lavender')
    paint(d, 'butterfly', 330, 480, 190, name_='Butterfly')
    paint(d, 'smiling-sun', AW - 330, 120, 300, name_='Sun')
    d.ink('STRADA TEILOR, CONCURSUL VECINILOR', SANS, 46, coral, AX, 190, letters=.18)
    d.ink('Grădina anului', SOFT, 200, green, AX, 280, maxw=1400)
    d.ink('Familia Bălan, la numărul 14', SOFT_IT, 100, coral, AX, 560, maxw=1300)
    d.ink('pentru lalelele care opresc bicicliștii,\npentru roșiile împărțite cu tot blocul\nși pentru piticul de lângă fântână.', GARAMOND, 62, ink, AX, 740, spacing=.05)
    signed(d, 1210, (('Nea Costică', 'VECINUL DE LA 16'), ('29 mai 2027', 'DATA')), ink, green, hand=HAND, xs=(AX - 300, AX + 300), wide=420, size=96)
    d.save(DIPLOMA, 'garden-of-the-year', 200)
