# Diplomas for universities: degrees, titles, conferences, research, scholarships, contests of students. make-more-templates.py reads
# this file after make-more-diplomas.py, whose helpers it uses.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: make-more-diplomas.py has foil(), based(), signed(), lace() and the sizes. scholar.py and paint-pictures.py paint what is placed here
rules:   the words are Romanian. Names, universities and journals are invented: these are for ceremonies and as a gift, no official forms.
         A4 at 200 dpi, nothing smaller than 34
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | academic diplomas | created
"""


def ornament(a, x, y, w, color, size=26):
    """A line with a small flower in its middle"""
    for s in (-1, 1):
        a.line([(x + s * size * 1.8, y), (x + s * w * .3, y - size * .5), (x + s * w / 2, y)], 6, 1.5, color)
    a.path(petal_path(x, y, 4, size, .36, 45), color)
    a.path(petal_path(x, y, 4, size * .7, .36), color)


# ---- degrees and titles ----

@design
def bachelor_degree():
    d = Board(WIDE_A4, '#fbf7ea')
    navy, gold = '#1d2f57', '#a87d2c'

    def border(a):
        box(a, 0, 0, AW, AH, navy)
        box(a, 96, 96, AW - 192, AH - 192, '#fbf7ea')
        lace(a, 48, 48, AW - 96, AH - 96, 30, '#8fa3cf', 8, 96, 1.6)
        for m, w in ((96, 9), (116, 2.5)):
            frame_of(a, m, m, AW - 2 * m, AH - 2 * m, foil(a, 30), w)
        for x, y, t in ((116, 116, 0), (AW - 116, 116, 90), (AW - 116, AH - 116, 180), (116, AH - 116, 270)):
            for k, r in ((20, 190), (45, 250), (70, 190)):
                a.leaf(*polar(x, y, t + 45, 26), t + k, r * .8, gold, .22)
    d.art('Blue border', border, 0)
    paint(d, 'old-university', AX, 470, 1360, name_='University', opacity=14)
    paint(d, 'blue-crest', AX, 150, 190, name_='Coat of arms')
    d.ink('UNIVERSITATEA DIN VĂLENI', ROMAN, 56, navy, AX, 400, letters=.2)
    d.ink('Facultatea de Litere', GARAMOND_IT, 52, navy, AX, 482)
    d.ink('Diplomă de licență', BLACKLETTER, 200, navy, AX, 574, maxw=1500)
    d.ink('se conferă absolventei', GARAMOND_IT, 54, '#4d587a', AX, 820)
    d.ink('Ruxandra Ileana Moldoveanu', COPPER, 170, gold, AX, 900, maxw=1600)
    d.ink('titlul de licențiat în Filologie, promoția 2027,\ncu media generală 9,64.', GARAMOND, 58, navy, AX, 1116, spacing=.02)
    signed(d, 1420, (('Octavian Dima', 'RECTOR'), ('Smaranda Ilieș', 'DECAN'), ('2 iulie 2027', 'DATA')), navy, gold, hand=COPPER, xs=(580, AX, AW - 580), wide=440, size=88)
    d.save(DIPLOMA, 'bachelor-degree', 200)


@design
def master_degree():
    d = Board(WIDE_A4, '#fdfcf8')
    navy, gold, ink = '#14233f', '#c79a41', '#1c2433'

    def side(a):
        box(a, 0, 0, 690, AH, gradient(a, ('#0d1a33', '#213a68', '#0d1a33'), 90))
        for i in range(26):
            a.path('M0 %dC230 %d 460 %d 690 %d' % (i * 70 - 120, i * 70 + 60, i * 70 - 220, i * 70 - 20), 'none', '#ffffff', 1.8, .09)
        box(a, 690, 0, 16, AH, foil(a, 90))
        box(a, 716, 0, 4, AH, foil(a, 90))
    d.art('Blue side', side, 0)
    paint(d, 'blue-crest', 345, 250, 400, name_='Coat of arms')
    d.ink('UNIVERSITATEA\nDIN VĂLENI', ROMAN, 58, '#f3e6c4', 345, 790, letters=.14, spacing=.2)
    d.rect(285, 990, 120, 4, gold, 'Line')
    d.ink('Școala de Studii\nMasterale', GARAMOND_IT, 58, '#d6dcea', 345, 1030)
    d.ink('MMXXVII', ROMAN, 50, gold, 345, 1420, letters=.3)
    x = 850
    d.ink('Diplomă de', EDIT, 150, ink, x, 180, 'left')
    d.ink('Master', EDIT_IT, 330, navy, x - 6, 356, 'left')
    d.rect(x, 730, 1300, 4, gold, 'Line')
    d.ink('Se acordă domnului', GARAMOND, 54, '#5b6475', x, 768, 'left')
    d.ink('Andrei-Cristian Văleanu', EDIT, 124, ink, x, 850, 'left', maxw=1320)
    d.ink('pentru finalizarea programului „Politici publice europene”,\n120 de credite, și susținerea disertației cu nota 10.', GARAMOND, 56, ink, x, 1030, 'left', spacing=.04, maxw=1340)
    signed(d, 1400, (('Liviu Hagiu', 'RECTOR'), ('5 iulie 2027', 'DATA')), ink, gold, xs=(x + 240, x + 880), wide=480)
    d.save(DIPLOMA, 'master-degree', 200)


@design
def doctorate_diploma():
    d = Board(PAGE_A4, '#fbf5e6')
    wine, gold, ink = '#6b1a2e', '#a87d2c', '#35211f'

    def border(a):
        box(a, 0, 0, PW, PH, gradient(a, ('#57142a', '#85243e', '#57142a'), 50))
        box(a, 110, 110, PW - 220, PH - 220, '#fbf5e6')
        for i in range(19):
            for x in (55, PW - 55):
                a.path(petal_path(x, 55 + i * (PH - 110) / 18, 4, 30, .34, 45 * (i % 2)), '#d9b25f', opacity=.85)
        for i in range(1, 13):
            for y in (55, PH - 55):
                a.path(petal_path(55 + i * (PW - 110) / 13, y, 4, 30, .34, 45 * (i % 2)), '#d9b25f', opacity=.85)
        for m, w in ((110, 10), (134, 3)):
            frame_of(a, m, m, PW - 2 * m, PH - 2 * m, foil(a, 40), w)
    d.art('Burgundy border', border, 0)
    paint(d, 'doctor-cap', PX + 14, 176, 410, name_="Doctor's hat")
    d.ink('UNIVERSITATEA DIN VĂLENI', ROMAN, 52, wine, PX, 540, letters=.18)
    d.ink('Școala Doctorală de Istorie', GARAMOND_IT, 54, ink, PX, 618)
    d.art('Ornament', lambda a: ornament(a, PX, 742, 760, gold), 0)
    d.ink('conferă titlul de', GARAMOND_IT, 56, ink, PX, 800)
    d.ink('Doctor', BODONI, 330, wine, PX, 876, maxw=1200)
    d.ink('în Istorie', VIBES, 150, gold, PX, 1180)
    d.ink('doamnei', GARAMOND_IT, 54, ink, PX, 1370)
    d.ink('Teodora Anghelescu', GLOOCK, 118, ink, PX, 1446, maxw=1180)
    d.ink('pentru teza „Orașele de pe malul Dunării\nîn secolul al XIX-lea”, susținută public\ncu distincția Magna cum laude.', GARAMOND, 58, ink, PX, 1608, spacing=.04)
    paint(d, 'red-wax-seal', PX, 1876, 250)
    signed(d, 2030, (('Octavian Dima', 'RECTOR'), ('18 iunie 2027', 'DATA')), ink, gold, xs=(420, PW - 420), wide=380, size=76)
    d.save(DIPLOMA, 'doctorate-diploma', 200)


@design
def honoris_causa():
    d = Board(WIDE_A4, '#fffdf6')
    ink, gold = '#2b2620', '#a87d2c'
    spread(d, 'paper-cream', 60)

    def frame(a):
        g = foil(a, 30)
        a.path(notched(90, 90, AW - 180, AH - 180, 90), 'none', g, 10)
        a.path(notched(118, 118, AW - 236, AH - 236, 84), 'none', g, 3)
        for x in (90, AW - 90):
            for y in (90, AH - 90):
                a.path(petal_path(x, y, 8, 52, .3), g)
        for s in (-1, 1):
            for i in range(9):
                x, y = AX + s * (860 + math.sin(i / 8 * math.pi) * 60), 560 + i * 62
                a.leaf(x, y, -90 + s * 42, 96, gold, .3)
                a.leaf(x, y, -90 - s * 42, 96, gold, .3)
            a.line([(AX + s * (860 + math.sin(t / 8 * math.pi) * 60), 530 + t * 66) for t in range(9)], 5, 3, gold)
    d.art('Golden frame', frame, 0)
    d.ink('SENATUL UNIVERSITĂȚII DIN VĂLENI', ROMAN, 54, ink, AX, 210, letters=.18)
    d.ink('în ședința solemnă din 14 octombrie 2027, acordă titlul de', GARAMOND_IT, 56, '#6a5d48', AX, 300)
    d.ink('Doctor', BLACKLETTER, 260, '#96691a', AX, 420)
    d.ink('Honoris Causa', BLACKLETTER, 260, '#96691a', AX, 650, maxw=1480)
    d.ink('academicianului Horia Lăzărescu', EDIT, 124, ink, AX, 946, maxw=1560)
    d.ink('pentru cercetările sale asupra luminii\nși pentru generațiile de fizicieni pe care le-a format.', GARAMOND, 58, ink, AX, 1106, spacing=.04)
    paint(d, 'red-wax-seal', AX, 1276, 240)
    signed(d, 1410, (('Octavian Dima', 'RECTOR'), ('Elvira Crainic', 'PREȘEDINTELE SENATULUI')), ink, gold, xs=(620, AW - 620), wide=560)
    d.save(DIPLOMA, 'honoris-causa', 200)


@design
def summa_cum_laude():
    d = Board(WIDE_A4, '#0f3128')
    gold, pale = '#dcb968', '#f3ecd6'

    def back(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#0a241d', '#17483a', '#0a241d'), 30))
        for y in range(-1, 12):
            for x in range(-1, 17):
                a.path(petal_path(x * 150 + (y % 2) * 75, y * 150, 4, 42, .34, 45), 'none', '#ffffff', 2, .07)
        frame_of(a, 70, 70, AW - 140, AH - 140, foil(a, 30), 7)
        frame_of(a, 92, 92, AW - 184, AH - 184, foil(a, 30), 2)
    d.art('Green cloth', back, 0)
    paint(d, 'gold-laurels', AX, 124, 1080)
    d.ink('DISTINCȚIA', SANS, 40, pale, AX, 372, letters=.5)
    d.dress(d.ink('Summa', BODONI, 190, gold, AX, 456), 'GOLD')
    d.dress(d.ink('cum laude', VIBES, 160, gold, AX, 650), 'GOLD')
    d.ink('Ilinca Marinescu', EDIT, 124, pale, AX, 1136, maxw=1300)
    d.ink('șefă de promoție, Facultatea de Matematică, media 10', GARAMOND_IT, 58, '#cfd8c6', AX, 1276)
    signed(d, 1464, (('Petru Cernea', 'DECAN'), ('9 iulie 2027', 'DATA')), pale, gold, xs=(480, AW - 480), wide=460)
    d.save(DIPLOMA, 'summa-cum-laude', 200)


@design
def professor_emeritus():
    d = Board(PAGE_A4, '#f6efdd')
    green, gold, ink = '#24473d', '#a87d2c', '#2a2a22'

    def frame(a):
        for m, w, c in ((70, 12, green), (96, 3, green), (112, 3, gold)):
            frame_of(a, m, m, PW - 2 * m, PH - 2 * m, c, w)
        for x, sx in ((112, 1), (PW - 112, -1)):
            for y, sy in ((112, 1), (PH - 112, -1)):
                for l, b in ((330, 60), (230, 110)):
                    a.line([(x + sx * 20, y + sy * 20), (x + sx * l * .5, y + sy * b), (x + sx * l, y + sy * 34)], 9, 2, gold)
                    a.line([(x + sx * 20, y + sy * 20), (x + sx * b, y + sy * l * .5), (x + sx * 34, y + sy * l)], 9, 2, gold)
                a.leaf(x + sx * 30, y + sy * 30, math.degrees(math.atan2(sy, sx)), 190, green, .36)
                a.path(petal_path(x + sx * 40, y + sy * 40, 8, 40, .3), gold)
    d.art('Frame', frame, 0)
    d.ink('UNIVERSITATEA DIN VĂLENI', SANS, 44, green, PX, 330, letters=.3)
    d.ink('Profesor', BODONI, 220, ink, PX, 436)
    d.ink('emerit', VIBES, 280, gold, PX, 640)
    d.ink('se acordă cu aleasă prețuire', GARAMOND_IT, 58, ink, PX, 950)
    d.ink('prof. univ. dr. Vasile Dumbravă', GLOOCK, 96, green, PX, 1040, maxw=1200)
    d.ink('pentru patruzeci și doi de ani în care a predat,\na ascultat și a pus întrebarea potrivită\nexact când credeam că știm răspunsul.', GARAMOND, 60, ink, PX, 1204, spacing=.06)
    paint(d, 'books-green', PX - 170, 1916, 470, 'foot', name_='Books')
    paint(d, 'quill-and-ink', PX + 230, 1916, 300, 'foot', name_='Quill and ink')
    signed(d, 2070, (('Octavian Dima', 'RECTOR'), ('1 octombrie 2027', 'DATA')), ink, gold, xs=(480, PW - 480), wide=440, size=78)
    d.save(DIPLOMA, 'professor-emeritus', 200)


@design
def deans_list():
    d = Board(WIDE_A4, '#f3efe6')
    ink, rust = '#22201c', '#a4452c'
    d.art('Paper', lambda a: (shade(a, 130, 120, AW - 260, AH - 240, 0, 20, .22), box(a, 130, 120, AW - 260, AH - 240, '#fdfbf6')), 0)
    d.ink('D', BODONI, 1180, '#f3ede0', 1790, 1386, v='foot')
    x = 290
    d.rect(x, 280, 90, 90, rust, 'Shape')
    d.ink('V', BODONI, 74, '#fdfbf6', x + 45, 325, v='middle')
    d.ink('Universitatea din Văleni\nFacultatea de Economie', GROT_TEXT, 38, ink, x + 120, 284, 'left', spacing=.1)
    d.ink('Lista', EDIT, 290, ink, x - 8, 480, 'left')
    d.ink('decanului', EDIT_IT, 290, rust, x + 120, 700, 'left')
    d.ink('Semestrul I, anul universitar 2026 – 2027', GROT_TEXT, 42, '#77705f', x, 1030, 'left')
    d.rect(x, 1130, 1760, 3, ink, 'Line')
    d.ink('Mihnea Sârbulescu', EDIT, 110, ink, x, 1180, 'left', maxw=940)
    d.ink('anul al III-lea, media 9,87', GROT_TEXT, 42, '#77705f', x, 1330, 'left')
    based(d, 'Dana Voicu', VIBES, 110, ink, 1440, 1290, maxw=560)
    d.rect(1440, 1316, 600, 3, ink, 'Line')
    d.ink('Dana Voicu, decan', GROT_TEXT, 38, '#77705f', 1440, 1336, 'left')
    d.save(DIPLOMA, 'deans-list', 200)


# ---- research and conferences ----

@design
def best_thesis():
    d = Board(PAGE_A4, '#f7f5f0')
    red, ink = '#e4352b', '#161616'
    d.rect(0, 0, PW, 1090, red, 'Shape')
    d.art('Pages', lambda a: [poly(a, [(PX + 120 + i * 46, 1090), (PW + 40, 560 + i * 74), (PW + 40, 600 + i * 74), (PX + 166 + i * 46, 1090)], '#ffffff', opacity=.16 + i * .07) for i in range(8)], 0)
    d.ink('Cea mai\nbună\nlucrare\nde licență', GROT, 230, '#ffffff', 120, 120, 'left', letters=-.045, spacing=-.2, maxw=1400)
    d.ink('10', GROT, 330, ink, PW - 120, 1180, 'right', letters=-.05)
    d.ink('nota comisiei', GROT_TEXT, 42, ink, PW - 128, 1460, 'right')
    x = 120
    d.ink('Autoare', GROT_TEXT, 42, red, x, 1190, 'left')
    d.ink('Bianca\nTudorache', GROT, 130, ink, x, 1250, 'left', letters=-.03, spacing=-.14, maxw=860)
    d.rect(x, 1590, PW - 240, 4, ink, 'Line')
    for y, what, value in ((1640, 'Titlu', 'Cum se schimbă un cartier\ncând se deschide o bibliotecă'), (1800, 'Coordonator', 'conf. univ. dr. Remus Ilica'), (1900, 'Program', 'Sociologie urbană, promoția 2027')):
        d.ink(what, GROT_TEXT, 42, red, x, y, 'left')
        d.ink(value, GROT_TEXT, 48, ink, x + 400, y - 4, 'left', spacing=.08)
    signed(d, 2190, (('Sanda Creț', 'Președintele comisiei'), ('30 iunie 2027', 'Data')), ink, ink, hand=HAND, label=GROT_TEXT, xs=(x + 260, x + 940), wide=520, size=92)
    d.save(DIPLOMA, 'best-thesis', 200)


@design
def best_paper_award():
    d = Board(WIDE_A4, '#0e1430')
    ink, sun, pale = '#ffffff', '#ffb54a', '#aab6e6'

    def waves(a):
        n = 46
        for j in range(n):
            t = j / (n - 1)
            p = []
            for i in range(90):
                u = i / 89
                hill = 430 * math.exp(-((u - .62) ** 2) / .012 - ((t - .45) ** 2) / .035) + 260 * math.exp(-((u - .34) ** 2) / .02 - ((t - .7) ** 2) / .03) + 190 * math.exp(-((u - .84) ** 2) / .01 - ((t - .75) ** 2) / .02)
                p.append((1120 + u * 1400 - t * 120, 860 + t * 720 - hill + 14 * math.sin(u * 20 + t * 9)))
            a.path('M' + 'L'.join('%.1f %.1f' % q for q in p) + 'L%.1f %.1fL%.1f %.1fZ' % (p[-1][0], AH + 60, p[0][0], AH + 60), '#0e1430')
            a.path('M' + 'L'.join('%.1f %.1f' % q for q in p), 'none', gradient(a, (mix('#3b6cf0', '#35d0ba', t), mix('#ff5f8a', '#ffb54a', t), mix('#7a5cff', '#3b6cf0', t)), 0), 3.4, .95)
    d.art('Surface', waves, 0)
    x = 150
    d.rect(x, 170, 430, 84, sun, 'Shape', 42)
    d.ink('BEST PAPER AWARD', SPACE, 40, '#0e1430', x + 215, 212, v='middle')
    d.ink('Premiul pentru\ncel mai bun articol', SPACE, 170, ink, x, 320, 'left', letters=-.04, spacing=-.1, maxw=1800)
    d.ink('Iulia Stănescu, Radu Pavel, Noemi Kiss', SPACE, 68, sun, x, 740, 'left', letters=-.01, maxw=1200)
    d.ink('„Modele mici pentru date puține”', GROT_TEXT, 56, ink, x, 850, 'left')
    d.ink('Conferința de Învățare Automată\nIași, 21 – 23 mai 2027', GROT_TEXT, 46, pale, x, 966, 'left', spacing=.14)
    d.rect(x, 1420, 520, 3, pale, 'Line')
    based(d, 'Corneliu Radu', HAND, 96, ink, x, 1398)
    d.ink('Președintele comitetului', GROT_TEXT, 38, pale, x, 1440, 'left')
    d.save(DIPLOMA, 'best-paper-award', 200)


@design
def conference_speaker():
    d = Board(WIDE_A4, '#f6f4ff')
    ink, violet, coral = '#211a4d', '#6a4df0', '#ff6f61'

    def net(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#ffffff', '#efeaff', '#dff5f3'), 30))
        r = a.r
        nodes = []
        for _ in range(3000):
            x, y = r.uniform(-20, AW + 20), r.uniform(-20, AH + 20)
            far = math.hypot((x - 860) / 1020, (y - 850) / 720)
            if far > 1 and all(math.dist((x, y), q) > 105 for q in nodes):
                nodes.append((x, y))
        for i, p in enumerate(nodes):
            for q in nodes[:i]:
                l = math.dist(p, q)
                if l < 235:
                    stroke(a, [p, q], mix(violet, '#35c9bd', (p[0] + q[0]) / 2 / AW), 3, .5 * (1 - l / 300), soft=False)
        for i, (x, y) in enumerate(nodes):
            c = (violet, '#35c9bd', coral, '#ffc24a')[i % 4]
            s = r.choice((9, 12, 16, 24))
            disc(a, x, y, s * 2, c, opacity=.16)
            disc(a, x, y, s, c)
    d.art('Network', net, 0, seed=12)
    x = 230
    d.ink('CERTIFICAT DE PREZENTARE', SPACE, 44, violet, x, 300, 'left', letters=.14)
    d.ink('Eliza Brătescu', GROT, 200, ink, x, 392, 'left', letters=-.045, maxw=1480)
    d.ink('a susținut comunicarea', GROT_TEXT, 50, '#6b659a', x, 660, 'left')
    d.ink('Ce ne spun rețelele de ciuperci\ndespre rețelele de oameni', GROT, 86, coral, x, 746, 'left', letters=-.02, spacing=-.02, maxw=1400)
    d.ink('în secțiunea „Sisteme complexe”, la Conferința Națională\nde Științe Interdisciplinare, Timișoara, 8 – 10 octombrie 2027.', GROT_TEXT, 46, ink, x, 1000, 'left', spacing=.12)
    signed(d, 1380, (('Matei Olteanu', 'Comitetul științific'), ('10 octombrie 2027', 'Data')), ink, violet, hand=HAND, label=GROT_TEXT, xs=(x + 250, x + 860), wide=500, size=96)
    d.save(DIPLOMA, 'conference-speaker', 200)


@design
def student_science_session():
    d = Board(WIDE_A4, '#eaf7f3')
    ink, teal, coral = '#123a3c', '#1f8f86', '#d9536f'

    def cells(a):
        size = 128
        for j in range(-1, 9):
            for i in range(-1, 12):
                x, y = i * size * 1.732 + (j % 2) * size * .866, j * size * 1.5
                edge = math.hypot((x - 1350) / 1050, (y - 800) / 800)
                if edge > .8:
                    p = [polar(x, y, 30 + k * 60, size * .92) for k in range(6)]
                    c = ('#cdebe3', '#b5e0d6', '#f9d9de', '#fdeccb')[(i * 3 + j * 5) % 4]
                    poly(a, p, c, opacity=min(1, (edge - .7) * 1.6))
        p = [polar(2120, 330, 30 + k * 60, 100) for k in range(6)]
        for k in range(6):
            stroke(a, [p[k], p[(k + 1) % 6]], ink, 9, soft=False)
            if k % 2:
                stroke(a, [polar(2120, 330, 30 + k * 60, 78), polar(2120, 330, 90 + k * 60, 78)], ink, 7, soft=False)
        for k, c in ((0, coral), (2, '#f0a13f'), (4, teal)):
            q = polar(2120, 330, 30 + k * 60, 176)
            stroke(a, [p[k], q], ink, 9, soft=False)
            disc(a, *q, 30, c)
    d.art('Hexagons', cells, 0)
    paint(d, 'laboratory-glass', 420, 1480, 640, 'foot', name_='Laboratory glass')
    x = 1400
    d.ink('SESIUNEA DE COMUNICĂRI ȘTIINȚIFICE', SANS, 46, teal, x, 250, letters=.12)
    d.ink('Diplomă', SOFT, 270, ink, x, 330)
    d.ink('Premiul I, secțiunea Chimie', SOFT_IT, 90, coral, x, 650)
    d.ink('Sabina Florea', BALOO, 150, ink, x, 800, maxw=1200)
    d.ink('studentă în anul al II-lea, pentru un experiment\nreușit la prima încercare. Aproape.', GARAMOND, 60, ink, x, 1020, spacing=.05)
    signed(d, 1360, (('Aurel Mitran', 'PREȘEDINTELE JURIULUI'), ('15 mai 2027', 'DATA')), ink, teal, hand=HAND, xs=(x - 330, x + 330), wide=480, size=96)
    d.save(DIPLOMA, 'student-science-session', 200)


@design
def peer_reviewer():
    d = Board(PAGE_A4, '#fbfaf6')
    ink, blue, line = '#20242c', '#2c3a63', '#c9c6bb'

    def text_page(a):
        for i in range(18):
            y = 980 + i * 52
            for x0, x1 in ((120, 560), (PW - 560, PW - 120)):
                w = (x1 - x0) * (.55 if i % 8 == 7 else 1)
                box(a, x0, y, w, 12, '#e9e6dc', 6)
        for x, y, w in ((120, 1136, 300), (PW - 420, 1344, 300), (120, 1760, 360), (PW - 420, 1708, 300)):
            squiggle(a, x, y + 34, w, 9, 11, '#d5504a', 5)
    d.rect(120, 130, PW - 240, 8, ink, 'Line')
    d.ink('REVISTA DE ȘTIINȚE SOCIALE', SANS, 42, ink, 120, 168, 'left', letters=.14)
    d.ink('vol. 14, nr. 2', GARAMOND_IT, 48, ink, PW - 120, 164, 'right')
    d.rect(120, 246, PW - 240, 2, ink, 'Line')
    d.ink('Certificat\nde recenzor', BODONI, 210, blue, PX, 330, spacing=-.3)
    d.art('Lines of text', text_page, 0)
    d.rect(PX - 500, 930, 1000, 1000, '#fbfaf6', 'Shape')
    d.ink('i se mulțumește doamnei', GARAMOND_IT, 58, ink, PX, 950)
    d.ink('dr. Corina Aldea', EDIT, 130, ink, PX, 1040, maxw=940)
    d.ink('care a citit douăsprezece manuscrise\nîn 2027, la timp, cu atenție\nși cu o bunătate rară.', GARAMOND, 60, ink, PX, 1220, spacing=.06)
    paint(d, 'quill-and-ink', PX + 20, 1450, 380, name_='Quill and ink')
    signed(d, 2110, (('Ștefan Aron', 'REDACTOR-ȘEF'), ('20 decembrie 2027', 'DATA')), ink, blue, hand=COPPER, xs=(440, PW - 440), wide=480)
    d.save(DIPLOMA, 'peer-reviewer', 200)


@design
def research_internship():
    d = Board(PAGE_A4, '#ffffff')
    ink, blue, red = '#15233b', '#3f7fb8', '#e0655f'

    def back(a):
        box(a, 0, 0, 560, PH, gradient(a, ('#e3f0fa', '#f6fbff', '#fdeceb'), 90))
        for i in range(60):
            x, y = a.r.uniform(20, 540), a.r.uniform(20, PH - 20)
            s = a.r.uniform(8, 34)
            disc(a, x, y, s, 'none', blue if i % 2 else red, 3, opacity=.25)
        box(a, 560, 0, 6, PH, blue)
    d.art('Side', back, 0, seed=5)
    paint(d, 'dna-strand', 280, 440, 490, name_='DNA')
    x = 660
    d.ink('INSTITUTUL DE BIOLOGIE\nVALEA VERDE', SANS, 42, blue, x, 190, 'left', letters=.12, spacing=.14)
    d.ink('Stagiu de\ncercetare', GROT, 190, ink, x, 360, 'left', letters=-.045, spacing=-.18, maxw=920)
    d.ink('certificat de absolvire', SOFT_IT, 74, red, x, 750, 'left')
    d.rect(x, 900, 874, 3, ink, 'Line')
    d.ink('Darius Neamțu', GROT, 116, ink, x, 950, 'left', letters=-.03, maxw=880)
    d.ink('a lucrat opt săptămâni în\nlaboratorul de genetică a plantelor,\na secvențiat 340 de probe și n-a\nscăpat nicio eprubetă.', GROT_TEXT, 50, ink, x, 1120, 'left', spacing=.14)
    for i, (what, value) in enumerate((('Perioada', '5 iulie – 27 august 2027'), ('Ore', '320'), ('Calificativ', 'Excelent'))):
        y = 1560 + i * 92
        based(d, what, GROT_TEXT, 42, blue, x, y)
        based(d, value, GROT, 50, ink, x + 300, y, maxw=580)
        d.rect(x, y + 24, 874, 2, '#cdd8e4', 'Line')
    d.rect(x, 2080, 540, 3, ink, 'Line')
    based(d, 'Ligia Mureșan', HAND, 100, ink, x, 2058)
    d.ink('Coordonator de stagiu', GROT_TEXT, 40, blue, x, 2102, 'left')
    d.save(DIPLOMA, 'research-internship', 200)


@design
def laboratory_practice():
    d = Board(WIDE_A4, '#1f4f63')
    ink, pale, sun = '#153543', '#eef6f5', '#f2b33d'

    def back(a):
        grid(a, 0, 0, AW, AH, 58, '#2b6178', 2)
        shade(a, 830, 130, 1380, AH - 260, 30, 20, .3)
        box(a, 830, 130, 1380, AH - 260, pale, 30)
        disc(a, 420, 800, 350, '#2f7287')
        disc(a, 420, 800, 350, 'none', sun, 8)
        for i in range(48):
            stroke(a, [polar(420, 800, i * 7.5, 372), polar(420, 800, i * 7.5, 406 if i % 4 else 430)], pale, 5, .8, soft=False)
    d.art('Board', back, 0)
    paint(d, 'microscope', 420, 800, 430, 'middle', name_='Microscope')
    x = 1520
    d.ink('CERTIFICAT', SANS, 52, '#2f7287', x, 240, letters=.5)
    d.ink('Bune practici\nde laborator', SOFT, 160, ink, x, 330, spacing=-.1, maxw=1240)
    d.ink('obținut de', GARAMOND_IT, 58, ink, x, 690)
    d.ink('Ioana-Maria Rusu', SOFT_IT, 130, '#b9573a', x, 770, maxw=1200)
    d.ink('care poartă mereu ochelari de protecție, etichetează\ntot și știe unde este stingătorul.', GARAMOND, 58, ink, x, 980, spacing=.05)
    signed(d, 1340, (('Cezar Luncan', 'ȘEF DE LABORATOR'), ('11 martie 2027', 'DATA')), ink, '#2f7287', hand=HAND, xs=(x - 330, x + 330), wide=480, size=96)
    d.save(DIPLOMA, 'laboratory-practice', 200)


# ---- scholarships, mobility, schools ----

@design
def excellence_scholarship():
    d = Board(WIDE_A4, '#f9f3e3')
    navy, gold = '#1b2c52', '#b98a33'

    def back(a):
        clipped(a, box_path(0, 0, 800, AH), lambda: (box(a, 0, 0, 800, AH, navy), sunrays(a, 400, 560, 30, 0, 1700, '#2a4177', .5)))
        box(a, 800, 0, 12, AH, foil(a, 90))
        frame_of(a, 880, 80, AW - 960, AH - 160, gold, 4)
    d.art('Rays', back, 0)
    paint(d, 'golden-torch', 400, 190, 620, name_='Torch')
    x = 1570
    d.ink('FUNDAȚIA „DRUM BUN”', SANS, 46, gold, x, 210, letters=.3)
    d.ink('Bursă de\nexcelență', GLOOCK, 210, navy, x, 310, spacing=-.1, maxw=1260)
    d.ink('pentru anul universitar 2027 – 2028', GARAMOND_IT, 60, navy, x, 784)
    d.rule(x, 888, 760, gold, 4)
    d.ink('Denis-Gabriel Lupașcu', VIBES, 150, navy, x, 930, maxw=1240)
    d.ink('student la Informatică, primul din familia lui\ncare merge la facultate. Nu și ultimul.', GARAMOND, 58, navy, x, 1130, spacing=.05)
    signed(d, 1430, (('Alina Hristea', 'PREȘEDINTE'), ('1 septembrie 2027', 'DATA')), navy, gold, xs=(x - 330, x + 330), wide=480)
    d.save(DIPLOMA, 'excellence-scholarship', 200)


@design
def student_mobility():
    d = Board(WIDE_A4, '#2f6fb5')
    ink, sun, paper = '#173050', '#ffcf4a', '#fffaf0'
    x0, y0, w, h = 120, 240, AW - 240, 1180
    cut = 1610

    def ticket(a):
        for i in range(7):
            a.path('M-40 %dC600 %d 1500 %d %d %d' % (180 + i * 260, -60 + i * 260, 420 + i * 260, AW + 40, 120 + i * 260), 'none', '#ffffff', 4, .13, dash='26 26')
        shade(a, x0, y0, w, h, 40, 22, .3)
        box(a, x0, y0, w, h, paper, 40)
        a.path('M%d %dh%da40 40 0 0 1 40 40v150h-%dv-150a40 40 0 0 1 40 -40Z' % (x0 + 40, y0, w - 80, w), sun)
        for y in (y0, y0 + h):
            disc(a, cut, y, 44, '#2f6fb5')
        stroke(a, [(cut, y0 + 64), (cut, y0 + h - 60)], '#b9c7d6', 6, dash='22 20', soft=False)
        for i in range(35):
            wide = (5, 9, 14, 5, 7)[i * 7 % 5]
            box(a, cut + 90 + i * 12.5, y0 + 950, wide * .8, 130, ink)
        p = [(620, 690), (790, 610), (960, 610), (1130, 690)]
        a.path(smooth(p), 'none', '#2f6fb5', 6, dash='4 18')
    d.art('Boarding pass', ticket, 0)
    d.ink('CERTIFICAT DE MOBILITATE STUDENȚEASCĂ', SPACE, 58, ink, x0 + 70, y0 + 96, 'left', v='middle', maxw=1380)
    d.ink('2027', SPACE, 58, ink, x0 + w - 70, y0 + 96, 'right', v='middle')
    for x, short, town in ((400, 'CLJ', 'Cluj-Napoca'), (1330, 'LIS', 'Lisabona')):
        d.ink(short, GROT, 230, ink, x, 560, letters=-.03, maxw=480)
        d.ink(town, GROT_TEXT, 48, '#5b7086', x, 800)
    paint(d, 'paper-plane', 875, 540, 210, name_='Paper plane')
    d.ink('STUDENT', SPACE, 38, '#2f6fb5', x0 + 70, 930, 'left', letters=.1)
    d.ink('Oana Crișan', GROT, 130, ink, x0 + 70, 990, 'left', letters=-.03, maxw=1380)
    d.ink('a studiat un semestru la Facultatea de Arhitectură, a promovat\n30 de credite și și-a făcut prieteni în unsprezece limbi.', GROT_TEXT, 46, ink, x0 + 70, 1170, 'left', spacing=.14, maxw=1380)
    for i, (what, value) in enumerate((('PLECARE', '8 februarie'), ('ÎNTOARCERE', '2 iulie'), ('CREDITE', '30 din 30'))):
        d.ink(what, SPACE, 36, '#2f6fb5', cut + 90, 500 + i * 170, 'left', letters=.1)
        d.ink(value, GROT, 72, ink, cut + 90, 552 + i * 170, 'left', letters=-.02, maxw=480)
    based(d, 'Paula Zamfir', HAND, 84, ink, cut + 90, 1118, maxw=460)
    d.ink('Biroul de relații internaționale', GROT_TEXT, 34, '#5b7086', cut + 90, 1140, 'left', maxw=480)
    d.save(DIPLOMA, 'student-mobility', 200)


@design
def academic_summer_school():
    d = Board(WIDE_A4, '#ffd98a')
    ink, red, cream = '#2d2b45', '#d8502f', '#fff6e0'

    def view(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#ffb65c', '#ffd98a', '#fff0c4'), 90))
        sunrays(a, AX, 1060, 28, 0, 1900, '#fff3cf', .5)
        disc(a, AX, 1060, 470, '#fff6dc', opacity=.75)
        hills(a, 1280, 60, '#9cc27b', 3, phase=.6)
        hills(a, 1400, 46, '#6fa564', 3, phase=2.2)
        a.path('M%d 1390C%d 1480 %d 1560 %d %dH%dC%d 1570 %d 1480 %d 1390Z' % (AX - 70, AX - 110, AX - 250, AX - 420, AH, AX + 420, AX + 250, AX + 110, AX + 70), '#f4deb0')
    d.art('Sunny hills', view, 0, seed=4)
    paint(d, 'old-university', AX, 1410, 1000, 'foot', name_='University')
    paint(d, 'young-tree', 300, 1480, 330, 'foot', name_='Tree')
    paint(d, 'young-tree', AW - 300, 1480, 330, 'foot', name_='Tree', flip=True)
    d.ink('ȘCOALA DE VARĂ DIN VĂLENI', SANS, 48, red, AX, 110, letters=.3)
    d.ink('Filosofie la umbră', PLAY_IT, 190, ink, AX, 190, maxw=1800)
    d.ink('Diplomă pentru Răzvan Petcu', GROOVY, 96, red, AX, 426, maxw=1600)
    d.ink('care a pus întrebări și după ce s-a terminat cursul.', GARAMOND_IT, 62, ink, AX, 560)
    d.rect(AX - 620, 1494, 1240, 96, cream, 'Shape', 48)
    d.ink('Lector: dr. Ada Comșa  ·  19 – 30 iulie 2027', SANS, 44, ink, AX, 1542, v='middle', maxw=1160)
    d.save(DIPLOMA, 'academic-summer-school', 200)


@design
def language_certificate():
    d = Board(WIDE_A4, '#fffaf2')
    ink = '#242233'
    colors = ('#ef6351', '#2f7f8c', '#f4b942', '#5b6ee1', '#e58fb1', '#3f9b6b')
    words = ('Bună!', 'Hello!', 'Ciao!', '¡Hola!', 'Salut!', 'Hallo!', 'Olá!', 'Hei!')

    def tiles(a):
        for i in range(8):
            x, y = (i % 2) * 400, (i // 2) * 414
            box(a, x, y, 400, 414, colors[(i * 2 + i // 2) % 6])
            c = mix(colors[(i * 2 + i // 2) % 6], '#ffffff', .22)
            if i % 4 == 0:
                disc(a, x + 400, y + 414, 220, c) if i % 8 else a.path('M%d %dv-400a400 400 0 0 1 400 400Z' % (x, y + 414), c)
            elif i % 4 == 1:
                a.path('M%d %dh400a400 400 0 0 1 -400 400Z' % (x, y), c)
            elif i % 4 == 2:
                disc(a, x + 200, y + 207, 170, c)
            else:
                poly(a, [(x, y + 414), (x + 400, y + 414), (x + 400, y)], c)
    d.art('Tiles', tiles, 0)
    for i, word in enumerate(words):
        d.ink(word, GROT, 96, '#ffffff', (i % 2) * 400 + 200, (i // 2) * 414 + 207, v='middle', letters=-.03, maxw=350)
    x = 930
    d.ink('CENTRUL DE LIMBI MODERNE', SANS, 44, '#2f7f8c', x, 190, 'left', letters=.2)
    d.ink('Certificat de\ncompetență lingvistică', GROT, 132, ink, x, 270, 'left', letters=-.04, spacing=-.1, maxw=1290)
    d.ink('Natalia Ciobanu', SOFT_IT, 128, '#ef6351', x, 600, 'left', maxw=1290)
    d.ink('Limba germană, nivel general', GROT_TEXT, 50, ink, x, 800, 'left')
    d.ink('C1', GROT, 190, ink, AW - 130, 720, 'right', letters=-.04)
    for i, (what, level) in enumerate((('Ascultare', 5), ('Citire', 6), ('Conversație', 5), ('Scriere', 4))):
        y = 960 + i * 84
        based(d, what, GROT_TEXT, 44, ink, x, y + 34)
        d.art(what, lambda a, l=level, y=y: [disc(a, x + 440 + k * 74, y + 20, 24, colors[3] if k < l else '#e6e1ef') for k in range(6)], 0)
    signed(d, 1456, (('Irina Brad', 'Examinator'), ('24 aprilie 2027', 'Data')), ink, ink, hand=HAND, label=GROT_TEXT, xs=(x + 240, x + 880), wide=480, size=92)
    d.save(DIPLOMA, 'language-certificate', 200)


@design
def white_coat_ceremony():
    d = Board(PAGE_A4, '#2f8f8a')
    ink, teal = '#1d3d46', '#1f7a78'

    def coat(a):
        box(a, 0, 0, PW, PH, gradient(a, ('#3aa39c', '#1f7a78'), 90))
        poly(a, [(0, 380), (430, 0), (PW - 430, 0), (PW, 380), (PW, PH), (0, PH)], '#fbfdfd')
        poly(a, [(PX - 330, 0), (PX + 330, 0), (PX, 760)], '#9fd6d1')
        poly(a, [(PX - 330, 0), (PX - 200, 0), (PX, 420), (PX, 760)], '#bfe6e2')
        poly(a, [(PX + 330, 0), (PX + 200, 0), (PX, 420), (PX, 760)], '#8ccac4')
        for s in (-1, 1):
            p = [(PX + s * 330, 0), (PX + s * 520, 0), (PX + s * 470, 330), (PX + s * 600, 360), (PX + s * 10, 920), (PX, 760)]
            poly(a, [(x + s * 14, y + 18) for x, y in p], '#b9cfd3', opacity=.5)
            poly(a, p, '#ffffff', '#c3d6da', 5)
        stroke(a, [(PX, 900), (PX, 1010)], '#c3d6da', 5, soft=False)
    d.art('White coat', coat, 0)
    paint(d, 'stethoscope', PX, 300, 430, name_='Stethoscope')
    d.ink('CEREMONIA HALATULUI ALB', SANS, 50, teal, PX, 1060, letters=.24)
    d.ink('Bine ai venit,\ncolega noastră', EDIT, 170, ink, PX, 1160, spacing=-.14, maxw=1300)
    d.ink('Medeea Ionașcu', VIBES, 170, '#c2554a', PX, 1540, maxw=1200)
    d.ink('De azi porți halatul alb. Să-l porți cu răbdare,\ncu mâinile calde și cu inima trează.', GARAMOND, 62, ink, PX, 1764, spacing=.06)
    signed(d, 2100, (('Valentin Roșca', 'DECAN, FACULTATEA DE MEDICINĂ'), ('4 octombrie 2027', 'DATA')), ink, teal, xs=(470, PW - 440), wide=620, size=86)
    d.save(DIPLOMA, 'white-coat-ceremony', 200)


@design
def architecture_studio():
    d = Board(WIDE_A4, '#1c4e8c')
    white, pale = '#f4f9ff', '#a9cbef'

    def plan(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#1a4680', '#23599e', '#1a4680'), 20))
        grid(a, 0, 0, AW, AH, 40, '#2c66ad', 1.5)
        grid(a, 0, 0, AW, AH, 200, '#3a78c2', 2.5)
        frame_of(a, 60, 60, AW - 120, AH - 120, white, 5)
        x, y, w, h = 190, 360, 880, 800
        for m, t in ((0, 12), (26, 4)):
            frame_of(a, x + m, y + m, w - 2 * m, h - 2 * m, white, t)
        for p in (((x + 400, y), (x + 400, y + 300)), ((x + 400, y + 430), (x + 400, y + h)), ((x + 400, y + 520), (x + w, y + 520)), ((x, y + 430), (x + 270, y + 430))):
            stroke(a, p, white, 12, soft=False)
        for cx, cy, r, d0 in ((x + 400, y + 430, 130, 180), (x + 270, y + 430, 130, 0)):
            p = [polar(cx, cy, d0 + k * 9 if d0 else -k * 9, r) for k in range(11)]
            stroke(a, p, pale, 4, soft=False)
        for i in range(9):
            stroke(a, [(x + 560 + i * 32, y + 560), (x + 560 + i * 32, y + 720)], pale, 4, soft=False)
        frame_of(a, x + 70, y + 90, 220, 260, pale, 4)
        disc(a, x + 640, y + 250, 90, 'none', pale, 4)
        for k in range(6):
            disc(a, *polar(x + 640, y + 250, k * 60, 130), 28, 'none', pale, 4)
        frame_of(a, x + 70, y + 560, 240, 130, pale, 4)
        for q, s in (((x, y - 70), (x + w, y - 70)), ((x - 70, y), (x - 70, y + h))):
            stroke(a, (q, s), pale, 3, soft=False)
            for u, v in (q, s):
                stroke(a, [(u - 16, v + 16), (u + 16, v - 16)], white, 5, soft=False)
    d.art('Blueprint', plan, 0)
    d.ink('12,40 m', HAND, 52, white, 630, 222)
    d.ink('scara 1 : 50', HAND, 58, pale, 190, 1206, 'left')
    paint(d, 'drafting-compass', 960, 1500, 330, 'foot', name_='Compass')
    x = 1260
    d.ink('ATELIERUL DE ARHITECTURĂ', SPACE, 46, pale, x, 210, 'left', letters=.1)
    d.ink('Diplomă\nde proiect', SPACE, 190, white, x, 300, 'left', letters=-.05, spacing=-.14, maxw=960)
    d.ink('Vlad Cosma', HAND, 170, '#ffd25e', x, 740, 'left', maxw=940)
    d.ink('pentru „Casa cu o singură scară\nși trei răsărituri”, cel mai locuibil\nproiect din anul al IV-lea.', GROT_TEXT, 50, white, x, 950, 'left', spacing=.14)
    signed(d, 1380, (('Ema Sandu', 'îndrumător'), ('17 iunie 2027', 'data')), white, pale, hand=HAND, label=GROT_TEXT, xs=(x + 220, x + 710), wide=420, size=96)
    d.save(DIPLOMA, 'architecture-studio', 200)


# ---- students among themselves ----

@design
def best_lecturer():
    d = Board(WIDE_A4, '#26467a')
    ink, sun, cream = '#1d2f57', '#ffc545', '#fff7e6'

    def back(a):
        box(a, 0, 0, AW, AH, '#26467a')
        for i, (w, c) in enumerate(((1120, '#2f568f'), (900, '#3b69a8'), (680, '#ffc545'))):
            disc(a, 560, 900, w / 2, c)
        for i in range(34):
            x, y = a.r.uniform(40, AW - 40), a.r.uniform(40, AH - 40)
            twinkle(a, x, y, a.r.uniform(12, 30), '#ffe6a6')
        shade(a, 1080, 130, 1130, AH - 260, 46, 20, .3)
        box(a, 1080, 130, 1130, AH - 260, cream, 46)
    d.art('Evening', back, 0, seed=3)
    paint(d, 'owl-on-books', 560, 1480, 860, 'foot', name_='Owl on books')
    x = 1645
    d.ink('VOTAT DE STUDENȚI', SANS, 48, '#c2554a', x, 230, letters=.3)
    d.ink('Profesorul\nanului', GROOVY, 210, ink, x, 320, spacing=-.16, maxw=1000)
    d.ink('Lect. dr. Emil Sterian', SOFT, 84, '#c2554a', x, 770, maxw=980)
    d.ink('pentru cursurile la care am venit\nși lunea dimineața, pentru glumele\ndin notele de subsol și pentru că\na răspuns la toate e-mailurile.', GARAMOND, 60, ink, x, 910, spacing=.05)
    signed(d, 1380, (('Anul al II-lea', 'GRUPA 214'), ('7 iunie 2027', 'DATA')), ink, '#c2554a', hand=HAND, xs=(x - 260, x + 260), wide=420, size=96)
    d.save(DIPLOMA, 'best-lecturer', 200)


@design
def moot_court():
    d = Board(WIDE_A4, '#efe6d4')
    wood, gold, ink = '#3b2419', '#b98a33', '#2c1c14'

    def hall(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#f6efe0', '#e9dcc3'), 90))
        for s in (0, 1):
            x = 90 if not s else AW - 350
            box(a, x - 40, 130, 340, 60, '#d9c6a3')
            box(a, x - 20, 190, 300, 46, '#eadbbd')
            box(a, x, 236, 260, 1180, gradient(a, ('#cdb88f', '#fbf3df', '#c9b288'), 0))
            for i in range(6):
                box(a, x + 22 + i * 38, 262, 14, 1128, '#b9a277', 7, opacity=.55)
            box(a, x - 20, 1416, 300, 46, '#eadbbd')
            box(a, x - 40, 1462, 340, 60, '#d9c6a3')
        box(a, 0, 0, AW, 130, gradient(a, ('#3b2419', '#5a3a28'), 90))
        box(a, 0, 1522, AW, 132, gradient(a, ('#5a3a28', '#3b2419'), 90))
        box(a, 0, 126, AW, 8, gold)
        box(a, 0, 1518, AW, 8, gold)
    d.art('Columns', hall, 0)
    paint(d, 'justice-scales', AX, 180, 440, name_='Scales')
    d.ink('CONCURSUL DE PROCESE SIMULATE', SANS, 46, gold, AX, 556, letters=.26)
    d.ink('Cea mai bună pledoarie', GLOOCK, 150, ink, AX, 640, maxw=1480)
    d.ink('Alexia Dobrogeanu', VIBES, 170, '#8c2f3c', AX, 826, maxw=1400)
    d.ink('a apărat cu argumente, cu eleganță și în trei minute\nun client care, între noi fie vorba, era vinovat.', GARAMOND, 58, ink, AX, 1046, spacing=.05)
    signed(d, 1370, (('Jud. Sever Manta', 'PREȘEDINTELE COMPLETULUI'), ('26 martie 2027', 'DATA')), ink, gold, xs=(AX - 380, AX + 380), wide=560)
    d.save(DIPLOMA, 'moot-court', 200)


@design
def debate_champion():
    d = Board(WIDE_A4, '#fdf3e7')
    red, blue, ink = '#e4472f', '#2453c9', '#15172b'

    def bubbles_(a):
        halftone(a, 0, 0, AW, AH, 44, '#f6dcc0', 20, .3)
        a.path(box_path(110, 130, 1420, 760, 90) + 'M330 880L250 1120L620 880Z', red)
        a.path(box_path(1010, 780, 1220, 700, 90) + 'M1900 800L2080 590L2130 810Z', blue)
    d.art('Bubbles', bubbles_, 0)
    d.ink('CAMPION LA', ANTON, 130, '#ffe3d6', 210, 230, 'left')
    d.ink('DEZBATERI', ANTON, 330, '#ffffff', 204, 400, 'left', maxw=1240)
    d.ink('Filip Andronic', GROT, 130, '#ffffff', 1110, 880, 'left', letters=-.03, maxw=1020)
    d.ink('a convins juriul, adversarii și,\nla final, chiar și pe sine.', GROT_TEXT, 56, '#dfe8ff', 1110, 1050, 'left', spacing=.12)
    for x, name, what in ((1110, 'Carla Suciu', 'Arbitru principal'), (1690, '14 noiembrie 2027', 'Cupa universităților')):
        based(d, name, HAND if what[0] == 'A' else GROT_TEXT, 88 if what[0] == 'A' else 46, '#ffffff', x, 1336, maxw=440)
        d.rect(x, 1356, 440, 4, '#9db8ff', 'Line')
        d.ink(what, GROT_TEXT, 38, '#dfe8ff', x, 1380, 'left')
    d.ink('DA.', ANTON, 160, red, 300, 1220, 'left')
    d.ink('BA NU.', ANTON, 160, blue, 520, 1220, 'left')
    d.ink('CLUBUL DE DEZBATERI', SANS, 46, ink, 300, 1456, 'left', letters=.2)
    d.ink('Diplomă', SOFT_IT, 150, ink, 1890, 320)
    d.save(DIPLOMA, 'debate-champion', 200)


@design
def hackathon_winner():
    d = Board(WIDE_A4, '#120b2e')
    pink, cyan, sun = '#ff4fa3', '#39e6e0', '#ffe14d'

    def night(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#120b2e', '#2c1261', '#5a1a7a'), 90))
        for i in range(90):
            x, y, s = a.r.randrange(0, AW, 12), a.r.randrange(0, 1000, 12), a.r.choice((6, 6, 12))
            box(a, x, y, s, s, '#ffffff', opacity=a.r.uniform(.3, .9))
        for i in range(13):
            y = 1200 + (i / 12) ** 2 * 454
            stroke(a, [(0, y), (AW, y)], pink, 4, .8, soft=False)
        for i in range(-18, 19):
            stroke(a, [(AX + i * 66, 1200), (AX + i * 270, AH)], pink, 4, .8, soft=False)
        rows = ('..#########..', '#############', '#.#########.#', '#.#########.#', '#############', '...#######...', '....#####....', '.....###.....', '......#......',
                '.....###.....', '...#######...')
        for j, row in enumerate(rows):
            for i, c in enumerate(row):
                if c == '#':
                    box(a, AX - 169 + i * 26, 110 + j * 26, 26.5, 26.5, '#fff3a8' if i in (3, 4) and j < 5 else sun if i < 9 else '#e0a52e')
        frame_of(a, 50, 50, AW - 100, AH - 100, cyan, 8)
        for x in (50, AW - 50):
            for y in (50, AH - 50):
                box(a, x - 26, y - 26, 52, 52, sun)
    d.art('Pixel night', night, 0, seed=7)
    d.ink('HACKATHON 2027', ARCADE, 84, cyan, AX, 430)
    d.ink('CÂȘTIGĂTORI', ARCADE, 200, sun, AX, 540, maxw=1900)
    d.ink('Echipa „Punct și virgulă”', SPACE, 100, '#ffffff', AX, 850, letters=-.02, maxw=1700)
    d.ink('36 de ore, 4 colegi, 19 pizze, 1 aplicație care găsește\nsăli libere pentru învățat. Merge și demo-ul.', SPACE, 50, '#d9ccff', AX, 1000, letters=0, spacing=.16)
    d.rect(AX - 800, 1290, 1600, 200, '#120b2e', 'Shape', 20)
    for x, name, what in ((AX - 420, 'Tiberiu Nica', 'organizator'), (AX + 420, '28 martie 2027', 'data')):
        based(d, name, HAND if what[0] == 'o' else SPACE, 92 if what[0] == 'o' else 52, '#ffffff', x, 1392, 'center', maxw=600)
        d.rect(x - 260, 1410, 520, 4, cyan, 'Line')
        d.ink(what, SPACE, 38, cyan, x, 1430)
    d.save(DIPLOMA, 'hackathon-winner', 200)


@design
def student_association():
    d = Board(PAGE_A4, '#f5efe2')
    red, blue, sun, ink = '#e24a33', '#23519e', '#f5b82e', '#1b1b1f'

    def shapes(a):
        s = PW / 4
        for i, (cx, cy, kind, c, b) in enumerate((
                (0, 0, 'q', red, '#f5efe2'), (1, 0, 'c', sun, blue), (2, 0, 't', ink, '#f3cdbf'), (3, 0, 'h', '#f5efe2', red),
                (0, 1, 'l', blue, sun), (1, 1, 'h', red, '#f5efe2'), (2, 1, 'q', sun, blue), (3, 1, 'c', ink, '#f5efe2'))):
            x, y = cx * s, cy * s
            box(a, x, y, s + 1, s + 1, b)
            if kind == 'q':
                a.path('M%.1f %.1fv%.1fh%.1fa%.1f %.1f 0 0 0 -%.1f -%.1fZ' % (x, y, s, s, s, s, s, s), c)
            elif kind == 'c':
                disc(a, x + s / 2, y + s / 2, s * .38, c)
                disc(a, x + s / 2, y + s / 2, s * .16, b)
            elif kind == 't':
                poly(a, [(x, y + s), (x + s, y + s), (x + s / 2, y)], c)
            elif kind == 'h':
                for k in range(2):
                    a.path('M%.1f %.1fa%.1f %.1f 0 0 1 %.1f 0Z' % (x, y + s * (.5 + k * .5), s / 2, s / 2, s), c)
            else:
                for k in range(4):
                    box(a, x, y + k * s / 4, s, s / 8, c)
    d.art('Shapes', shapes, 0)
    x = 130
    d.ink('ASOCIAȚIA STUDENȚILOR DIN VĂLENI', GROT, 48, red, x, 930, 'left', letters=.02)
    d.ink('Diplomă de\nimplicare', GROT, 220, ink, x, 1010, 'left', letters=-.05, spacing=-.2, maxw=1400)
    d.rect(x, 1456, PW - 2 * x, 10, ink, 'Line')
    d.ink('Gelu Mărginean', GROT, 112, blue, x, 1514, 'left', letters=-.03, maxw=1390)
    d.ink('a organizat patru târguri de joburi, două baluri\nși o ședință care s-a terminat la timp.', GROT_TEXT, 52, ink, x, 1680, 'left', spacing=.14)
    signed(d, 2080, (('Crina Pop', 'Președinta asociației'), ('12 mai 2027', 'Data')), ink, ink, hand=HAND, label=GROT_TEXT, xs=(x + 260, x + 950), wide=520, size=96)
    d.save(DIPLOMA, 'student-association', 200)


@design
def freshman_duckling():
    d = Board(WIDE_A4, '#bfe6f5')
    ink, orange, sun = '#2c3a63', '#f0862e', '#ffd34d'

    def pond(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#dff4fb', '#bfe6f5'), 90))
        for i, c in enumerate(('#8fd0e8', '#6fbfdf', '#54abd2')):
            y = 1180 + i * 130
            p = [(-60 + k * 130, y + (22 if k % 2 else -22)) for k in range(21)]
            a.path(smooth(p) + 'L%d %dL-60 %dZ' % (AW + 60, AH + 40, AH + 40), c)
        x, y = 560, 1180
        a.path(smooth([(x - 420, y - 150), (x - 330, y - 60), (x - 230, y - 120), (x - 60, y - 190), (x + 130, y - 210), (x + 290, y - 110), (x + 290, y + 60), (x + 150, y + 170), (x - 120, y + 190), (x - 330, y + 100)], True), sun)
        disc(a, x + 150, y - 360, 225, sun)
        a.path(smooth([(x - 210, y - 60), (x - 60, y - 100), (x + 90, y - 40), (x + 20, y + 80), (x - 130, y + 90), (x - 250, y + 20)], True), '#f7bf2f')
        a.path(smooth([(x + 320, y - 370), (x + 430, y - 372), (x + 486, y - 330), (x + 400, y - 292), (x + 320, y - 296)], True), orange)
        stroke(a, [(x + 334, y - 334), (x + 400, y - 326), (x + 470, y - 332)], '#c4611a', 7)
        disc(a, x + 236, y - 400, 30, ink)
        disc(a, x + 246, y - 412, 10, '#ffffff')
        disc(a, x + 220, y - 310, 38, '#ffab6b', opacity=.7)
        p = [(-60 + k * 130, 1318 + (20 if k % 2 else -20)) for k in range(21)]
        a.path(smooth(p) + 'L%d %dL-60 %dZ' % (AW + 60, AH + 40, AH + 40), '#54abd2')
        for cx, r in ((560, 470), (560, 620)):
            a.path('M%d 1390A%d %d 0 0 0 %d 1390' % (cx - r, r, r * .14, cx + r), 'none', '#ffffff', 6, .6)
    d.art('Duckling', pond, 0, seed=2)
    paint(d, 'graduation-cap', 712, 520, 560, name_='Cap', turn=0)
    x = 1630
    d.ink('BALUL BOBOCILOR 2027', SANS, 50, orange, x, 210, letters=.24)
    d.ink('Diplomă', BALOO, 240, ink, x, 290, maxw=1100)
    d.ink('de boboc', BALOO, 240, ink, x, 520, maxw=1100)
    d.ink('Amalia Ghica', SURF, 120, orange, x, 790, maxw=1000)
    d.ink('a găsit sala de curs din prima, a dansat până la unu\nși a ajuns totuși la seminarul de la opt.', HAND, 64, ink, x, 1010)
    signed(d, 1440, (('Comisia de boboci', 'ANUL AL III-LEA'), ('22 octombrie 2027', 'DATA')), '#ffffff', '#ffffff', hand=HAND, xs=(x - 310, x + 310), wide=500, size=88)
    d.save(DIPLOMA, 'freshman-duckling', 200)


@design
def exam_survivor():
    d = Board(PAGE_A4, '#ffd23f')
    ink, red, blue = '#17171c', '#e63b2e', '#2b59c3'

    def comic(a):
        sunrays(a, PX, 900, 26, 0, 2000, '#ffe07a', .5)
        halftone(a, 0, 1500, PW, PH - 1500, 40, '#f5a623', 20, .5)
        a.path(burst_path(PX + 14, 720 + 18, 22, 540, 690), ink)
        a.path(burst_path(PX, 720, 22, 540, 690), '#ffffff', ink, 12)
        box(a, 134, 1504, PW - 240, 640, ink, 10)
        box(a, 114, 1484, PW - 240, 640, '#ffffff', 10, ink, 10)
    d.art('Bang', comic, 0)
    d.ink('SUPRAVIEȚUITOR', ANTON, 168, red, PX, 450, maxw=890)
    d.ink('al sesiunii', SURF, 150, blue, PX, 640)
    paint(d, 'mug-moustache', PX - 190, 850, 250, name_='Coffee')
    paint(d, 'books-navy', PX + 160, 1106, 380, 'foot', name_='Books')
    x = 180
    d.ink('Diplomă pentru', GROT_TEXT, 50, ink, x, 1536, 'left')
    d.ink('Sorin Bucur', GROT, 130, ink, x, 1606, 'left', letters=-.03, maxw=1200)
    d.ink('7 examene, 31 de cafele, o noapte de somn. Totalul\na fost rotunjit în favoarea studentului.', GROT_TEXT, 48, ink, x, 1780, 'left', spacing=.14)
    d.ink('Semnat: colegii de cameră  ·  februarie 2027', HAND, 66, red, x, 1990, 'left', maxw=1240)
    d.save(DIPLOMA, 'exam-survivor', 200)


@design
def class_reunion():
    d = Board(WIDE_A4, '#e9dfcc')
    ink, wine = '#33291f', '#8c2f3c'
    spread(d, 'paper-beige', 70)
    d.polaroid('espresso', 150, 190, 560, 470, 30, 130, seed=2)
    d.polaroid('concert', 420, 890, 560, 430, 30, 130, seed=4)
    d.ink('cafeaua dinaintea examenului', HAND, 50, ink, 430, 700, maxw=540)
    d.ink('balul, 2007', HAND, 54, ink, 700, 1362, maxw=540)
    d.art('Tape', lambda a: (tape(a, 340, 150, 190, 56, '#e9b04a', -4), tape(a, 610, 846, 190, 56, '#8fb6a8', 3)), 0)
    x = 1680
    d.ink('REVEDEREA PROMOȚIEI 2007', SANS, 48, wine, x, 220, letters=.22)
    d.ink('20', BODONI, 480, wine, x, 320)
    d.ink('de ani de la absolvire', VIBES, 130, ink, x, 750)
    d.ink('Diplomă pentru Mircea Soare', GLOOCK, 84, ink, x, 950, maxw=1080)
    d.ink('care n-a schimbat nici numărul de telefon,\nnici râsul, nici locul din ultima bancă.', GARAMOND, 60, ink, x, 1080, spacing=.05)
    signed(d, 1400, (('Colegii tăi', 'GRUPA 3'), ('19 iunie 2027', 'DATA')), ink, wine, hand=HAND, xs=(x - 300, x + 300), wide=440, size=100)
    d.save(DIPLOMA, 'class-reunion', 200)
