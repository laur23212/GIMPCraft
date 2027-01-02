# Conferences: diplomas for those who came, spoke, led and helped, and posters. make-more-templates.py reads this file after
# make-more-diplomas.py and make-more-academic.py, whose helpers it uses.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: make-more-diplomas.py has foil(), based(), signed() and the sizes, make-more-watercolor.py paint() and spread()
rules:   the words are Romanian. Names, universities, firms and addresses are invented. Diplomas are A4 at 200 dpi, nothing smaller than 34.
         Posters are 1754 x 2480, nothing smaller than 36
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | conferences | created
"""

CW, CH = POSTER
CX = CW / 2


def interlace(a, x, y, w, h, high, color, back, width=7, step=92):
    """Two bands that are woven around a rectangle, as in old manuscripts"""
    nx, ny = max(2, round(w / step)), max(2, round(h / step))
    for x0, y0, x1, y1, n in ((x, y, x + w, y, nx), (x + w, y, x + w, y + h, ny), (x + w, y + h, x, y + h, nx), (x, y + h, x, y, ny)):
        for over in (0, 1):
            for i in range(n):
                side = 1 if (i + over) % 2 else -1
                p = []
                for k in range(13):
                    t = (i + k / 12) / n
                    o = math.sin(k / 12 * math.pi) * high * side
                    p.append((x0 + (x1 - x0) * t + (o if x0 == x1 else 0), y0 + (y1 - y0) * t + (o if y0 == y1 else 0)))
                stroke(a, p, back, width * 2.2)
                stroke(a, p, color, width)
            for i in range(n):
                t = (i + .5) / n
                disc(a, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, high * .22, color)


def network(a, n, box_, colors, line, reach=260, keep=None, r=(5, 15)):
    """Points and the lines between those which are near"""
    x, y, w, h = box_
    p = []
    for _ in range(6000):
        q = (a.r.uniform(x, x + w), a.r.uniform(y, y + h))
        if (keep and keep[0] < q[0] < keep[0] + keep[2] and keep[1] < q[1] < keep[1] + keep[3]) or any(math.dist(q, o) < reach * .32 for o in p):
            continue
        p.append(q)
        if len(p) == n:
            break
    for i, q in enumerate(p):
        for o in p[:i]:
            far = math.dist(q, o)
            if far < reach:
                a.path('M%.1f %.1fL%.1f %.1f' % (*q, *o), 'none', line, 2.4, .75 * (1 - far / reach) + .1)
    for i, q in enumerate(p):
        disc(a, *q, a.r.uniform(*r), colors[i % len(colors)])


# ---- diplomas ----

@design
def conference_blue_waves():
    d = Board(WIDE_A4, '#ffffff')
    ink, blue = '#12305c', '#1f6fb5'

    def waves(a):
        for i, (c, o) in enumerate((('#cfe6f7', 1), ('#8cc3ea', .8), ('#3f93d2', .8), ('#1b5fa3', .95), ('#123a6e', 1))):
            y = 1400 + i * 56
            a.path('M-40 %dC%d %d %d %d %d %dS%d %d %d %dV1700H-40Z' % (y + 60, 420 + i * 60, y - 190 + i * 30, 820, y + 190, 1260 + i * 40, y + 20, 2050, y - 210 + i * 46, 2400, y - 60), c, opacity=o)
        for i in range(12):
            y = 1330 + i * 9
            a.path('M-40 %dC480 %d 900 %d 1300 %dS2050 %d 2400 %d' % (y + 60, y - 180, y + 170, y + 20, y - 190, y - 90), 'none', blue, 1.6, .22)
    d.art('Waves', waves, 0)
    d.art('Blue drop', lambda a: (disc(a, AW - 130, 60, 430, gradient(a, ('#3f93d2', '#123a6e'), 120)), disc(a, AW - 130, 60, 470, 'none', '#8cc3ea', 3), disc(a, AW - 130, 60, 510, 'none', '#cfe6f7', 2)), 0)
    d.ink('2027', BODONI, 150, '#ffffff', AW - 235, 130)
    d.ink('ediția a IX-a', GARAMOND_IT, 56, '#d9ecfa', AW - 235, d.last[3] + 24)
    x = 170
    d.ink('CONFERINȚA NAȚIONALĂ DE ȘTIINȚE', SANS, 40, blue, x, 170, 'left', letters=.18)
    d.ink('Certificat', GLOOCK, 230, ink, x - 8, 262, 'left')
    d.ink('de participare', EDIT_IT, 118, blue, x, d.last[3] + 22, 'left')
    d.ink('se acordă doamnei', SANS, 42, '#5d6f8c', x, 690, 'left')
    d.ink('Lavinia Codreanu', GLOOCK, 118, ink, x, 744, 'left', maxw=1400)
    d.rect(x, 880, 1180, 4, blue, 'Line')
    d.ink('pentru participarea la lucrările conferinței „Apa, aerul și orașul”,\ndesfășurată la Brașov în perioada 20 – 22 mai 2027.', GARAMOND, 58, ink, x, 908, 'left', spacing=.04)
    signed(d, 1236, (('Sergiu Manea', 'PREȘEDINTELE CONFERINȚEI'), ('22 mai 2027', 'DATA')), ink, blue, xs=(x + 260, x + 860), wide=480)
    d.save(DIPLOMA, 'conference-blue-waves', 200)


@design
def keynote_speaker():
    d = Board(WIDE_A4, '#14151b')
    gold, pale = '#dfb968', '#f6efe0'

    def light_(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#1d2030', '#14151b', '#0e0f14'), 60))
        for i in range(44):
            r = 250 + i * 26
            disc(a, 470, 800, r, 'none', gold, 1.8, opacity=max(.04, .5 - i * .0115))
        glow(a, 470, 800, 620, '#e7b85a', .36)
    d.art('Sound waves', light_, 0)
    paint(d, 'microphone', 470, 800, 600, 'middle')
    x = 1040
    d.ink('INVITAT SPECIAL', SANS, 44, gold, x, 250, 'left', letters=.4)
    d.ink('Diplomă', EDIT, 236, pale, x - 8, 340, 'left')
    d.ink('pentru cea mai bună prelegere', EDIT_IT, 80, gold, x, d.last[3] + 26, 'left', maxw=1100)
    d.rect(x, 748, 120, 5, gold, 'Line')
    d.ink('Octavian Bratu', VIBES, 190, pale, x, 800, 'left', maxw=1120)
    d.ink('care a vorbit 40 de minute fără nicio foaie\nși ne-a făcut să uităm de pauza de cafea.', GARAMOND_IT, 60, '#cfc8b8', x, 1010, 'left', spacing=.04)
    signed(d, 1350, (('Daria Filimon', 'GAZDA SERII'), ('16 octombrie 2027', 'DATA')), pale, gold, xs=(x + 230, x + 810), wide=450)
    d.save(DIPLOMA, 'keynote-speaker', 200)


@design
def medical_congress_certificate():
    d = Board(WIDE_A4, '#f4fbfa')
    teal, ink, coral = '#0f7f86', '#123c45', '#e8705f'

    def shapes(a):
        a.path('M0 0H720C640 300 820 560 700 860S640 1380 760 1654H0Z', gradient(a, ('#0c6b75', '#139a98'), 70))
        for i in range(7):
            a.path('M%d 0C%d 300 %d 560 %d 860S%d 1380 %d 1654' % tuple(v + 18 + i * 17 for v in (720, 640, 820, 700, 640, 760)), 'none', teal, 2, .5 - i * .06)
        for u, v, s, o in ((110, 130, 30, .25), (580, 190, 22, .3), (130, 1480, 40, .22), (560, 1370, 26, .28), (90, 820, 20, .3), (600, 760, 18, .25)):
            box(a, u - s / 3, v - s, s * 2 / 3, s * 2, '#ffffff', 4, opacity=o)
            box(a, u - s, v - s / 3, s * 2, s * 2 / 3, '#ffffff', 4, opacity=o)
    d.art('Green side', shapes, 0)
    paint(d, 'stethoscope', 350, 330, 480)
    d.ink('30', BODONI, 170, '#ffffff', 350, 1080)
    d.ink('DE CREDITE EMC', SANS, 44, '#d4f1ee', 350, d.last[3] + 28, letters=.18)
    x = 890
    d.ink('CONGRESUL NAȚIONAL DE MEDICINĂ INTERNĂ', SANS, 40, teal, x, 190, 'left', letters=.12, maxw=1300)
    d.ink('Certificat', GLOOCK, 210, ink, x - 8, 280, 'left')
    d.ink('de participare', EDIT_IT, 116, coral, x, d.last[3] + 20, 'left')
    d.ink('dr. Silvia Oancea', GLOOCK, 112, ink, x, 730, 'left', maxw=1240)
    d.rect(x, 874, 1240, 4, teal, 'Line')
    d.ink('medic primar, a participat la cele trei zile de lucrări\nși la atelierul practic de ecografie. Sibiu, 7 – 9 aprilie 2027.', GARAMOND, 58, ink, x, 910, 'left', spacing=.05, maxw=1300)
    signed(d, 1330, (('prof. dr. Iacob Nedelcu', 'PREȘEDINTELE CONGRESULUI'), ('9 aprilie 2027', 'DATA')), ink, teal, xs=(x + 300, x + 960), wide=520)
    d.save(DIPLOMA, 'medical-congress-certificate', 200)


@design
def byzantine_symposium():
    d = Board(WIDE_A4, '#f4e6c5')
    red, gold, ink = '#8a2323', '#b5862f', '#3a2418'
    spread(d, 'old-parchment-wide', 85)

    def border(a):
        interlace(a, 120, 120, AW - 240, AH - 240, 34, red, '#f0dfb8', 9, 104)
        frame_of(a, 62, 62, AW - 124, AH - 124, gold, 7)
        frame_of(a, 178, 178, AW - 356, AH - 356, gold, 5)
        for x in (120, AW - 120):
            for y in (120, AH - 120):
                disc(a, x, y, 66, '#f0dfb8', gold, 7)
                for t in range(0, 360, 90):
                    u, v = polar(x, y, t, 24)
                    a.path(heart_path(u, v, 22, t - 90), red)
                disc(a, x, y, 9, gold)
    d.art('Woven border', border, 0)
    d.ink('SIMPOZIONUL DE STUDII BIZANTINE', ROMAN, 54, red, AX, 268, letters=.16)
    d.ink('Diplomă', BLACKLETTER, 300, ink, AX, 372)
    d.ink('de participare', GARAMOND_IT, 92, red, AX, d.last[3] + 14)
    d.ink('Părintele Nicodim Albu', BLACKLETTER, 136, ink, AX, 816, maxw=1500)
    d.art('Ornament', lambda a: ornament(a, AX, 986, 900, gold), 0)
    d.ink('pentru comunicarea „Cetatea văzută de pe mare”, despre călători,\nhărți și zidurile Constantinopolului în secolul al XI-lea.', GARAMOND, 60, ink, AX, 1028, spacing=.04)
    paint(d, 'red-wax-seal', AX, 1186, 232)
    signed(d, 1368, (('Dorin Cazacu', 'DIRECTORUL INSTITUTULUI'), ('3 iunie 2027', 'DATA')), ink, red, hand=COPPER, xs=(620, AW - 620), wide=480, label_ink=red)
    d.save(DIPLOMA, 'byzantine-symposium', 200)


@design
def tech_summit_certificate():
    d = Board(WIDE_A4, '#0d1024')
    mint, pale = '#7df0d0', '#eef1ff'

    def mesh(a):
        box(a, 0, 0, AW, AH, '#0d1024')
        glow(a, 1900, 250, 1000, '#6a4dff', .85)
        glow(a, 2250, 1250, 900, '#ff5ca8', .7)
        glow(a, 1300, 1600, 800, '#1fb6ff', .5)
        for i in range(17):
            for j in range(12):
                x, y = 1420 + i * 58, 120 + j * 128 + (i % 2) * 64
                disc(a, x, y, 3 + 9 * (i / 16) * abs(math.sin(i * .6 + j)), '#ffffff', opacity=.5)
    d.art('Colored light', mesh, 0)
    d.art('Window', lambda a: (box(a, 110, 130, 1480, AH - 260, '#14183a', 40, '#4a50a0', 3, .9), [disc(a, 186 + i * 54, 204, 15, c) for i, c in enumerate(('#ff6b6b', '#ffd166', '#5fe0a0'))]), 0)
    d.ink('certificat.txt', TYPED, 38, '#8f97d6', 850, 186)
    x = 200
    d.ink('> PARTICIPANT CONFIRMAT', TYPED, 44, mint, x, 320, 'left')
    d.ink('Certificat', SPACE, 190, pale, x - 8, 420, 'left')
    d.ink('Radu Scutaru', SPACE, 108, mint, x, 690, 'left', maxw=1280)
    d.ink('a fost prezent la Zilele Programatorilor 2027:\ntrei zile, 42 de sesiuni, patru laptopuri descărcate\nși cel puțin o idee care merită continuată.', GROT_TEXT, 50, '#c6cbf2', x, 850, 'left', spacing=.14)
    signed(d, 1300, (('Ilinca Dorobanțu', 'organizator'), ('25 septembrie 2027', 'data')), pale, '#8f97d6', hand=HAND, label=TYPED, xs=(x + 230, x + 830), wide=460, size=92)
    d.ink('2027', ANTON, 560, '#ffffff', 1985, AY, v='middle', maxw=620).set_opacity(92)
    d.save(DIPLOMA, 'tech-summit-certificate', 200)


@design
def best_poster_award():
    d = Board(WIDE_A4, '#fff4df')
    red, blue, yellow, ink = '#e4472f', '#2456c7', '#f7b92f', '#1b1b25'

    def blocks(a):
        s = AH / 4
        x0 = AW - 3 * s
        for i in range(3):
            for j in range(4):
                x, y = x0 + i * s, j * s
                c = (red, blue, yellow, ink)[(i * 3 + j) % 4]
                e = ('#fff4df', yellow, red, '#fff4df')[(i * 3 + j) % 4]
                box(a, x, y, s + 1, s + 1, c)
                k = (i + j * 2) % 5
                if k == 0:
                    a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1fH%.1fZ' % (x, y, s, s, x + s, y + s, x), e)
                elif k == 1:
                    disc(a, x + s / 2, y + s / 2, s * .34, e)
                    disc(a, x + s / 2, y + s / 2, s * .15, c)
                elif k == 2:
                    for q in range(4):
                        box(a, x, y + q * s / 4, s, s / 8, e)
                elif k == 3:
                    a.path('M%.1f %.1fL%.1f %.1fL%.1f %.1fZ' % (x, y + s, x + s / 2, y, x + s, y + s), e)
                else:
                    for q in (0, s / 2):
                        a.path('M%.1f %.1fa%.1f %.1f 0 0 1 %.1f 0Z' % (x, y + q + s / 2, s / 2, s / 2, s), e)
    d.art('Shapes', blocks, 0)
    x = 130
    d.art('Label', lambda a: box(a, x, 140, 470, 84, red, 42), 0)
    d.ink('PREMIUL I', GROT, 46, '#ffffff', x + 235, 182, v='middle')
    d.ink('Cel mai\nbun poster', GROT, 180, ink, x - 8, 280, 'left', spacing=-.16)
    d.ink('Ioana Lepădatu', GROT, 84, blue, x, 760, 'left', maxw=880)
    d.ink('„Ce visează albinele când plouă”,\nsecțiunea Biologie, Conferința\nTinerilor Cercetători, ediția 2027.', GROT_TEXT, 50, ink, x, 880, 'left', spacing=.12, maxw=900)
    signed(d, 1390, (('Petre Voinea', 'Președintele juriului'), ('14 mai 2027', 'Data')), ink, red, hand=HAND, label=GROT_TEXT, xs=(x + 210, x + 700), wide=400, size=90, label_ink=ink)
    d.save(DIPLOMA, 'best-poster-award', 200)


@design
def organizer_thanks():
    d = Board(WIDE_A4, '#fff8f1')
    ink, coral, plum = '#3a2540', '#ef6f5b', '#7a4a8c'

    def blobs(a):
        for x, y, r, c in ((60, 40, 420, '#ffd9c9'), (2290, 120, 360, '#dccbf0'), (2260, 1600, 440, '#ffe2a8'), (40, 1620, 360, '#c9e8dc')):
            a.path(smooth([polar(x, y, i * 45, r * a.r.uniform(.84, 1.14)) for i in range(8)], True), c)
        for i in range(70):
            x, y = a.r.uniform(60, AW - 60), a.r.uniform(60, AH - 60)
            if 330 < x < AW - 330 and 190 < y < AH - 190:
                continue
            c = (coral, plum, '#f2b632', '#4aa58c')[i % 4]
            (disc(a, x, y, a.r.uniform(7, 15), c) if i % 3 else a.path(star_path(x, y, a.r.uniform(18, 30)), c))
    d.art('Confetti', blobs, 0)
    paint(d, 'mug-heart', 420, 1240, 330, 'foot', name_='Coffee')
    paint(d, 'pencils-in-mesh', AW - 400, 1250, 290, 'foot', name_='Pencils')
    d.ink('Mulțumim!', SURF, 300, coral, AX, 230, maxw=1500)
    d.ink('DIPLOMĂ PENTRU ORGANIZATORI ȘI VOLUNTARI', SANS, 44, plum, AX, 616, letters=.16)
    d.ink('Crina Văduva', GLOOCK, 128, ink, AX, 714, maxw=1300)
    d.ink('pentru ecusoanele lipite la miezul nopții,\npentru cafeaua care nu s-a terminat niciodată\nși pentru zâmbetul de la intrare.', GARAMOND, 62, ink, AX, 896, spacing=.06, maxw=1200)
    signed(d, 1380, (('Echipa conferinței', 'CU RECUNOȘTINȚĂ'), ('30 octombrie 2027', 'DATA')), ink, coral, hand=HAND, xs=(AX - 320, AX + 320), wide=480, size=92, label_ink=plum)
    d.save(DIPLOMA, 'organizer-thanks', 200)


@design
def session_moderator():
    d = Board(PAGE_A4, '#f5f3ee')
    ink, orange = '#191919', '#f0531c'

    def speech(a):
        box(a, 0, 0, PW, 1010, orange)
        a.path('M900 190a300 300 0 1 1 -210 514l-150 86l44 -170a300 300 0 0 1 316 -430Z', '#f5f3ee')
        a.path('M470 420a210 210 0 1 0 140 366l112 56l-34 -120a210 210 0 0 0 -218 -302Z', ink)
        for i in range(3):
            disc(a, 380 + i * 86, 636, 20, '#f5f3ee')
        for i, w in enumerate((330, 400, 240)):
            box(a, 760, 380 + i * 82, w, 24, orange, 12)
    d.art('Conversation', speech, 0)
    x = 130
    d.ink('Certificat de\nmoderator', GROT, 176, ink, x - 6, 1080, 'left', spacing=-.14, maxw=1400)
    y = d.last[3] + 70
    d.rect(x, y, PW - 2 * x, 6, ink, 'Line')
    for i, (k, v) in enumerate((('Nume', 'Matilda Grosu'), ('Sesiunea', 'Cine mai citește ziare?'), ('Conferința', 'Presa de mâine, Timișoara'), ('Data', '11 noiembrie 2027'))):
        d.ink(k, GROT_TEXT, 46, orange, x, y + 44 + i * 92, 'left')
        d.ink(v, GROT, 54, ink, 520, y + 38 + i * 92, 'left', maxw=1000)
    d.ink('A ținut timpul, a dat cuvântul și a pus întrebarea\npe care o aveam toți în minte.', GROT_TEXT, 46, ink, x, y + 430, 'left', spacing=.12)
    d.rect(x, 2170, 520, 3, ink, 'Line')
    based(d, 'Cezar Ivan', HAND, 96, ink, x + 10, 2148)
    d.ink('Coordonatorul conferinței', GROT_TEXT, 36, ink, x, 2192, 'left')
    d.save(DIPLOMA, 'session-moderator', 200)


@design
def teachers_conference():
    d = Board(WIDE_A4, '#fffaf0')
    green, ink, red = '#2f6b57', '#2c3a35', '#c9453a'

    def frame(a):
        box(a, 0, 0, AW, AH, green)
        for i in range(0, AW, 90):
            for j in range(0, AH, 90):
                disc(a, i + 45, j + 45, 6, '#5b937f')
        a.path(scallop(110, 110, AW - 220, AH - 220, 54), '#fffaf0')
        a.path(box_path(190, 190, AW - 380, AH - 380, 20), 'none', '#d9a441', 5)
    d.art('Green frame', frame, 0)
    paint(d, 'books-autumn', 460, 1380, 460, 'foot', name_='Books')
    paint(d, 'apple', 470, 1164, 180, 'foot', name_='Apple')
    paint(d, 'cup-of-pencils', AW - 440, 1390, 350, 'foot', name_='Pencils')
    d.ink('CONFERINȚA CADRELOR DIDACTICE', SANS, 46, green, AX, 262, letters=.2)
    d.ink('Diplomă de participare', GLOOCK, 156, ink, AX, 350, maxw=1640)
    d.ink('se acordă doamnei învățătoare', GARAMOND_IT, 62, ink, AX, 556)
    d.ink('Marcela Trandafir', VIBES, 190, red, AX, 640, maxw=1400)
    d.ink('pentru atelierul „Matematica se învață cu mere”\nși pentru ideile pe care le-am luat acasă, la clasă.', GARAMOND, 57, ink, AX, 880, spacing=.05)
    signed(d, 1280, (('Lidia Apostol', 'INSPECTOR'), ('27 august 2027', 'DATA')), ink, green, xs=(AX - 250, AX + 250), wide=400)
    d.save(DIPLOMA, 'teachers-conference', 200)


# ---- posters ----

def facts(d, y, rows, ink, small, x=(130, CX + 20), font_name=GROT, size=56, wide=700):
    """Two columns: a small word and a large one below"""
    for i, (k, v) in enumerate(rows):
        u, w = x[i % 2], y + i // 2 * 190
        d.ink(k, GROT_TEXT, 38, small, u, w, 'left')
        d.ink(v, font_name, size, ink, u, d.last[3] + 18, 'left', maxw=wide, spacing=-.02)


@design
def history_symposium():
    d = Board(POSTER, '#1c2340')
    gold, pale = '#e3b85f', '#f6ecd4'

    def church(a):
        box(a, 0, 0, CW, CH, gradient(a, ('#141a33', '#2c3a6b', '#7a5a7a', '#e0a06a'), 90, (0, 0, CW, 1700)))
        for _ in range(130):
            disc(a, a.r.uniform(0, CW), a.r.uniform(0, 900), a.r.uniform(1.5, 4), '#fff3d0', opacity=a.r.uniform(.3, .9))
        disc(a, CX, 900, 470, '#f3cf85', opacity=.28)
        disc(a, CX, 900, 400, '#f7dc9c', opacity=.5)
        def dome(x, y, w, h, c, roof):
            box(a, x - w * .42, y, w * .84, h, c)
            a.path('M%.1f %.1fa%.1f %.1f 0 0 1 %.1f 0Z' % (x - w / 2, y, w / 2, w * .46, w), roof)
            for i in range(-2, 3):
                a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1f' % (x + i * w * .17, y, x + i * w * .13, y - w * .3, x, y - w * .46), 'none', mix(roof, '#ffffff', .3), 3, .5)
            box(a, x - w / 2, y - 6, w, 16, mix(c, '#000000', .2))
            n = max(3, int(w / 64))
            for i in range(n):
                u = x - w * .36 + i * w * .72 / (n - 1)
                a.path('M%.1f %.1fv-%.1fa12 12 0 0 1 24 0v%.1fZ' % (u - 12, y + 84, 40, 40), '#ffd98a')
            stroke(a, [(x, y - w * .46), (x, y - w * .46 - 62)], gold, 7, soft=False)
            stroke(a, [(x - 17, y - w * .46 - 42), (x + 17, y - w * .46 - 42)], gold, 7, soft=False)
        for x, y, w in ((330, 1150, 250), (CW - 330, 1150, 250)):
            dome(x, y, w, 560, '#5b3f58', '#3d4a7c')
        for x, y, w in ((560, 1080, 320), (CW - 560, 1080, 320)):
            dome(x, y, w, 620, '#6b4a5e', '#46558c')
        dome(CX, 930, 560, 770, '#7d566a', '#5465a3')
        for i in range(5):
            x = CX - 400 + i * 200
            a.path('M%.1f 1700v-230a72 72 0 0 1 144 0v230Z' % (x - 72), '#2a1f38')
            a.path('M%.1f 1700v-222a58 58 0 0 1 116 0v222Z' % (x - 58), '#f2b860', opacity=.85)
        box(a, 0, 1640, CW, CH - 1640, '#1c2340')
        for i in range(36):
            x = i * 50
            box(a, x, 1600, 30, 44, '#1c2340')
    d.art('City', church, 0)
    d.ink('SIMPOZION INTERNAȚIONAL DE ISTORIE', SANS, 46, gold, CX, 110, letters=.14)
    d.ink('Orașul dintre', EDIT, 168, pale, CX, 180)
    d.ink('două mări', EDIT_IT, 196, gold, CX, d.last[3] + 2)
    d.ink('Biserici, negustori și călători în Bizanțul secolului al XI-lea', GARAMOND_IT, 64, pale, CX, 1730, maxw=1480)
    d.art('Line', lambda a: ornament(a, CX, 1862, 900, gold), 0)
    for x, one, two in ((400, '12 – 14 mai 2027', 'de la ora 9:30'), (CX + 477, 'Aula Mare', 'Facultatea de Istorie')):
        d.ink(one, EDIT, 84, pale, x, 1930)
        d.ink(two, GARAMOND_IT, 54, gold, x, 2026)
    d.ink('Ruxandra Bălan  ·  Teofil Marcu  ·  Anca Dragnea\nHoria Silvestru  ·  Eva Lindqvist  ·  Paolo Serra', GARAMOND, 54, pale, CX, 2142, spacing=.1)
    d.ink('INTRAREA LIBERĂ  ·  PROGRAM PE SIMPOZION-ISTORIE.EXEMPLU.RO', SANS, 36, gold, CX, 2352, letters=.06)
    d.save('poster', 'history-symposium', 150)


@design
def heart_congress():
    d = Board(POSTER, '#f6fbfb')
    ink, teal, red = '#0e3440', '#0f8a8f', '#e5484d'

    def heart_(a):
        box(a, 0, 0, CW, 1560, gradient(a, ('#0b5563', '#12898f', '#5cc3b8'), 75))
        for i in range(30):
            a.path('M%d 0V1560' % (i * 62), 'none', '#ffffff', 1.2, .12)
        for i in range(26):
            a.path('M0 %dH%d' % (i * 62, CW), 'none', '#ffffff', 1.2, .12)
        glow(a, CX, 1010, 700, '#b8fff0', .45)
        a.path(heart_path(CX + 14, 1090, 370), '#06333c', opacity=.3)
        a.path(heart_path(CX, 1068, 370), gradient(a, ('#ff7a70', '#e5484d', '#b3262f'), 65))
        a.path(heart_path(CX - 176, 936, 82, -24), '#ffffff', opacity=.28)
        q = [(0, 1040), (430, 1040), (510, 1040), (560, 960), (610, 1040), (690, 1040), (730, 1110), (800, 700), (880, 1290), (940, 1040), (1030, 1040), (1100, 930), (1170, 1040), (CW, 1040)]
        p = [(u, v + 50) for u, v in q]
        stroke(a, p, '#ffffff', 16, soft=False)
        disc(a, 1170, 1090, 22, '#ffffff')
        a.path('M0 1560V1500C420 1400 700 1620 1100 1520S1600 1440 1754 1490V1560Z', '#f6fbfb')
    d.art('Heart', heart_, 0)
    d.ink('CONGRESUL DE CARDIOLOGIE', GROT, 54, '#d6fbf5', 130, 120, 'left', letters=.06)
    d.ink('Inima,\nla timp', GROT, 250, '#ffffff', 120, 200, 'left', spacing=-.16)
    d.ink('Prevenție, diagnostic precoce și tehnologii noi,\nprezentate de cei care le folosesc zilnic.', GROT_TEXT, 54, ink, 130, 1600, 'left', spacing=.1)
    facts(d, 1790, (('Când', '23 – 25 septembrie 2027'), ('Unde', 'Centrul de Congrese, Iași'), ('Credite EMC', '18 credite'), ('Înscrieri', 'până pe 1 septembrie')), ink, teal, size=54)
    d.art('Button', lambda a: box(a, 130, 2210, CW - 260, 130, red, 65), 0)
    d.ink('congres-cardio.exemplu.ro', GROT, 56, '#ffffff', CX, 2275, v='middle')
    d.save('poster', 'heart-congress', 150)


@design
def thinking_machines():
    d = Board(POSTER, '#0a0c1c')
    mint, pink = '#74f2ce', '#ff6fb5'

    def head(a):
        box(a, 0, 0, CW, CH, '#0a0c1c')
        glow(a, 1150, 1080, 1050, '#5b3df5', .85)
        glow(a, 420, 1500, 760, '#ff4f9a', .5)
        glow(a, 1500, 400, 600, '#17c3ff', .42)
        p = [(640, 1960), (650, 1740), (560, 1700), (500, 1660), (504, 1560), (470, 1510), (486, 1470), (462, 1424), (400, 1400), (440, 1290), (452, 1120), (520, 920), (700, 770), (960, 720), (1210, 800), (1360, 1000), (1370, 1240), (1270, 1440), (1220, 1620), (1260, 1960)]
        p = [(u, 1960 - (1960 - v) * .93) for u, v in p]
        clip = smooth(p, True)
        a.path(clip, '#14173a', mint, 5, .9)
        clipped(a, clip, lambda: network(a, 74, (400, 700, 1010, 1240), (mint, pink, '#ffffff', '#8c7bff'), '#b9c0ff', 190, None, (6, 17)))
    d.art('Thinking head', head, 0)
    d.ink('CONFERINȚĂ DESPRE INTELIGENȚA ARTIFICIALĂ', SPACE, 44, mint, 130, 130, 'left', maxw=1490)
    d.ink('Mașini care\ngândesc?', SPACE, 206, '#ffffff', 120, 220, 'left', spacing=-.14, maxw=1500)
    d.ink('Da. Nu. Depinde pe cine întrebi.', SPACE, 54, pink, 130, d.last[3] + 34, 'left')
    d.art('Panel', lambda a: box(a, 90, 1990, CW - 180, 400, '#15193d', 40, '#4b51a5', 3, .94), 0)
    d.ink('9 octombrie 2027', SPACE, 76, '#ffffff', 150, 2050, 'left')
    d.ink('Hala Tipografiei, Cluj  ·  10:00 – 18:00', SPACE, 46, '#c3c8f4', 150, 2150, 'left')
    d.ink('12 vorbitori, 3 demonstrații și o dezbatere la final', GROT_TEXT, 44, '#c3c8f4', 150, 2230, 'left')
    d.ink('masini-care-gandesc.exemplu.ro', SPACE, 44, mint, 150, 2302, 'left')
    d.save('poster', 'thinking-machines', 150)


@design
def climate_conference():
    d = Board(POSTER, '#f9e7c4')
    ink = '#123f3b'

    def land(a):
        box(a, 0, 0, CW, CH, gradient(a, ('#f7c978', '#fbe4b4', '#fdf3da'), 90, (0, 0, CW, 1500)))
        disc(a, 1230, 1000, 250, '#f5883f')
        for i in range(4):
            disc(a, 1230, 1000, 320 + i * 76, 'none', '#f5a45f', 5, opacity=.6 - i * .13)
        def mill(x, y, s, turn):
            a.path('M%.1f %.1fL%.1f %.1fL%.1f %.1fL%.1f %.1fZ' % (x - .035 * s, y, x - .016 * s, y - s, x + .016 * s, y - s, x + .035 * s, y), '#fffdf6')
            for k in range(3):
                t = turn + k * 120
                q = [polar(x, y - s, t, 0), polar(*polar(x, y - s, t, .16 * s), t + 90, .05 * s), polar(x, y - s, t, .62 * s), polar(*polar(x, y - s, t, .12 * s), t - 90, .012 * s)]
                poly(a, q, '#fffdf6')
            disc(a, x, y - s, .035 * s, '#fffdf6')
        for i, (y, c) in enumerate(((1240, '#8fc3ae'), (1370, '#5ca58f'), (1520, '#2f8273'), (1680, '#1b635a'), (1850, ink))):
            if i == 1:
                mill(330, 1330, 330, 20)
                mill(560, 1370, 260, 64)
            if i == 2:
                mill(1500, 1520, 440, 42)
            p = [(x, y + math.sin(x / 260 + i * 1.7) * 62 + math.sin(x / 120 + i) * 20) for x in range(-100, CW + 160, 90)]
            a.path(smooth(p) + 'L%d %dL-100 %dZ' % (CW + 160, CH + 10, CH + 10), c)
            if i in (2, 3):
                for k in range(9):
                    x = (k * 211 + i * 97) % CW
                    fir(a, x, y + math.sin(x / 260 + i * 1.7) * 62 + 40, 92 if i == 2 else 130, mix(c, '#0c3a34', .35))
    d.art('Hills', land, 0)
    d.ink('Ce lăsăm\nîn urmă', SOFT, 268, ink, 120, 150, 'left', spacing=-.17)
    d.ink('Conferința pentru climă și orașe verzi', SOFT_IT, 72, ink, 130, d.last[3] + 44, 'left', maxw=1400)
    pale = '#fdf3da'
    d.ink('5 iunie', SOFT, 150, '#f7c978', 130, 1960, 'left')
    d.ink('Grădina Botanică, Craiova\nde la 9 dimineața, cu prânz local', GROT_TEXT, 50, pale, 130, 2136, 'left', spacing=.12)
    d.ink('Vino cu bicicleta.\nAvem unde să o lași.', SOFT_IT, 60, pale, CW - 130, 1990, 'right', spacing=.06)
    d.ink('orase-verzi.exemplu.ro', GROT, 48, '#f7c978', CW - 130, 2210, 'right')
    d.save('poster', 'climate-conference', 150)


@design
def education_conference():
    d = Board(POSTER, '#ffd84d')
    ink, blue, red = '#1d2144', '#2f5bd7', '#ee5340'

    def sun(a):
        sunrays(a, CX, 1660, 22, 300, 1900, '#ffe480', .5)
        disc(a, CX, 1660, 560, '#fff1b8')
        for x, y, s, c in ((250, 1160, 54, red), (1510, 1240, 62, blue), (1420, 1030, 34, red), (330, 1390, 30, blue)):
            a.path(star_path(x, y, s), c)
        for x, y, r, c in ((420, 1040, 30, '#ffffff'), (1330, 1330, 26, '#ffffff'), (1580, 1480, 20, red), (180, 1540, 24, blue)):
            disc(a, x, y, r, c)
    d.art('Sun', sun, 0)
    paint(d, 'globe', 560, 1660, 400, 'foot', name_='Globe')
    paint(d, 'little-rocket', 950, 1610, 340, 'foot', turn=8, name_='Rocket')
    paint(d, 'abc-blocks', 1270, 1590, 330, 'foot', name_='Blocks')
    paint(d, 'open-book', CX, 1980, 1240, 'foot', name_='Book')
    d.ink('CONFERINȚA NAȚIONALĂ DE EDUCAȚIE', GROT, 50, red, CX, 120, letters=.06)
    d.ink('Școala care\nte ține treaz', GROT, 246, ink, CX, 210, spacing=-.17, maxw=1560)
    d.ink('Pentru profesori, părinți și elevi curioși', GROT_TEXT, 60, ink, CX, d.last[3] + 50)
    d.art('Foot', lambda a: box(a, 0, 2040, CW, 440, ink), 0)
    for x, one, two in ((330, '6 – 7', 'noiembrie 2027'), (CX, '40', 'de ateliere'), (CW - 330, 'Arad', 'Colegiul „La Tei”')):
        d.ink(one, GROT, 120, '#ffd84d', x, 2096)
        d.ink(two, GROT_TEXT, 48, '#ffffff', x, 2236)
    d.ink('Înscriere gratuită pe scoala-treaza.exemplu.ro', GROT_TEXT, 46, '#ffffff', CX, 2352)
    d.save('poster', 'education-conference', 150)


@design
def women_who_lead():
    d = Board(POSTER, '#f6e3dc')
    wine, rose, ink = '#6e1f3a', '#d9748a', '#2c1620'

    def arches(a):
        for i, c in enumerate(('#efc9c0', '#e6aeb0', '#f3d8c6')):
            a.path(arch(118 + i * 516, 1010 - (60 if i == 1 else 0), 486, 780 + (60 if i == 1 else 0)), c)
        a.line([(0, 860), (500, 800), (1100, 900), (1760, 780)], 8, 3, rose)
    d.art('Arches', arches, 0)
    for i, who in enumerate(('ana', 'mia', 'eva')):
        up = 60 if i == 1 else 0
        d.picture(who, 148 + i * 516, 1040 - up, 426, 720 + up, 'arch', seed=i + 3)
    d.ink('FORUMUL FEMEILOR ÎN AFACERI', SANS, 48, wine, CX, 130, letters=.2)
    d.ink('Ele', PLAY_IT, 420, wine, 480, 200)
    d.ink('conduc.', PLAY_IT, 300, rose, 1030, 440)
    for i, (who, what) in enumerate((('Alina Sârbu', 'antreprenoare'), ('Maya Ioniță', 'inginer-șef'), ('Ema Ciobanu', 'investitoare'))):
        d.ink(who, GLOOCK, 62, ink, 361 + i * 516, 1830, maxw=470)
        d.ink(what, GARAMOND_IT, 54, wine, 361 + i * 516, 1910)
    d.art('Foot', lambda a: box(a, 0, 2040, CW, 440, wine), 0)
    d.ink('8 martie 2027, ora 17:00', GLOOCK, 96, '#fbeae3', CX, 2100, maxw=1480)
    d.ink('Casa Armatei, Constanța  ·  cu muzică și un pahar de spumant după', GARAMOND_IT, 56, '#f2c6c4', CX, 2226, maxw=1500)
    d.ink('LOCURI LIMITATE  ·  ELE-CONDUC.EXEMPLU.RO', SANS, 42, '#fbeae3', CX, 2338, letters=.12)
    d.save('poster', 'women-who-lead', 150)


@design
def architecture_talks():
    d = Board(POSTER, '#efe9dd')
    ink, red, blue, sand = '#1e1e1e', '#d9402b', '#2d4f8f', '#e9b44c'

    def towers(a):
        def tower(x, y, w, c, n, m, glass, kind=0):
            box(a, x, y, w, CH - y, c)
            gx, gy = w / (n + 1), 86
            for i in range(n):
                for j in range(m):
                    u, v = x + gx * (i + 1) - gx * .3, y + 60 + j * gy
                    if kind == 1:
                        a.path('M%.1f %.1fv-%.1fa%.1f %.1f 0 0 1 %.1f 0v%.1fZ' % (u, v + 52, 26, gx * .3, gx * .3, gx * .6, 26), glass)
                    elif kind == 2:
                        disc(a, u + gx * .3, v + 26, min(gx * .3, 26), glass)
                    else:
                        box(a, u, v, gx * .6, 50, glass, opacity=1 if (i * 7 + j * 3) % 5 else .45)
        tower(0, 1180, 330, sand, 3, 9, '#fff3d4')
        tower(1400, 1040, 354, blue, 4, 11, '#c9d8f2', 2)
        tower(300, 900, 330, ink, 3, 13, '#f3cf7a')
        tower(1090, 1330, 340, '#8fb0a0', 3, 7, '#eef6f0', 1)
        tower(610, 760, 500, red, 5, 14, '#ffd9cf', 1)
        a.path('M610 760L860 560L1110 760Z', ink)
        a.path('M1400 1040a177 177 0 0 1 354 0Z', ink)
        disc(a, 250, 920, 120, red)
    d.art('City', towers, 0)
    d.art('Panel', lambda a: box(a, 0, 1960, CW, 520, '#efe9dd'), 0)
    d.ink('Casele\nîn care', GROT, 220, ink, 120, 110, 'left', spacing=-.17)
    d.ink('trăim', GROT, 220, red, CW - 120, 110, 'right')
    d.ink('Zilele arhitecturii, ediția a VI-a', GROT_TEXT, 50, ink, CW - 120, 340, 'right', maxw=760)
    facts(d, 2020, (('18 – 20 iunie 2027', 'Prelegeri, tururi\nși machete'), ('Muzeul de Artă, Oradea', 'Studenții intră\ngratuit')), ink, red, size=84, wide=730)
    d.ink('zilele-arhitecturii.exemplu.ro', GROT, 46, blue, 120, 2350, 'left')
    d.save('poster', 'architecture-talks', 150)


@design
def literature_colloquium():
    d = Board(POSTER, '#f3ecdd')
    ink, red = '#231f1b', '#b3372b'

    def page(a):
        for i in range(30):
            y = 1240 + i * 40
            a.path('M130 %dH%d' % (y, CW - 130), 'none', '#cdbfa3', 2, .6)
        a.path('M210 1180V2400', 'none', red, 3, .5)
    d.art('Lines', page, 0)
    d.grain(.03)
    paint(d, 'quill-and-ink', 1290, 1770, 560, 'foot', name_='Quill')
    d.ink('„', ABRIL, 900, red, 120, 90, 'left')
    d.ink('Cine mai\nscrie\nscrisori?', ABRIL, 262, ink, 480, 150, 'left', spacing=-.2, maxw=1180)
    d.ink('Colocviu de literatură', EDIT_IT, 130, red, 250, 1210, 'left', maxw=840)
    d.ink('Scriitori, editori și cititori\ndespre corespondență,\njurnale și mesaje\nlăsate fără răspuns.', GARAMOND, 70, ink, 250, 1390, 'left', spacing=.08)
    d.ink('19 și 20 martie 2027', ABRIL, 92, ink, 250, 1850, 'left', maxw=1300)
    d.ink('Biblioteca Județeană, sala de lectură\nVineri de la 16:00, sâmbătă de la 10:00', GARAMOND, 62, ink, 250, 1974, 'left', spacing=.06)
    d.ink('Aduceți o scrisoare veche. O citim împreună.', EDIT_IT, 68, red, 250, 2190, 'left', maxw=1370)
    d.ink('INTRARE LIBERĂ', TYPED, 44, ink, 250, 2320, 'left')
    d.save('poster', 'literature-colloquium', 150)


@design
def startup_summit():
    d = Board(POSTER, '#ff5a36')
    cream, ink = '#fff3e2', '#1d1230'

    def sky(a):
        for i in range(9):
            disc(a, CX, 2500, 2300 - i * 240, mix('#ff5a36', '#ffc24a', i / 8))
        for i in range(36):
            twinkle(a, a.r.uniform(50, CW - 50), a.r.uniform(60, 1500), a.r.uniform(10, 34), cream)
    d.art('Sunrise', sky, 0)
    d.ink('ZBOR', ANTON, 900, cream, CX, 110, fit=1500)
    paint(d, 'little-rocket', CX + 20, 1600, 800, 'foot', turn=12, name_='Rocket')
    for x, y, w in ((300, 1750, 640), (900, 1800, 760), (1480, 1740, 620), (620, 1880, 820), (1250, 1890, 840)):
        paint(d, 'white-cloud', x, y, w, 'middle', name_='Smoke')
    d.art('Foot', lambda a: box(a, 0, 1940, CW, 540, cream), 0)
    d.ink('Conferința firmelor la început de drum', GROT, 70, ink, CX, 1990, maxw=1500)
    d.ink('28 mai', ANTON, 210, '#ff5a36', 130, 2110, 'left')
    d.ink('Fabrica de Idei, București\n20 de fondatori, 10 investitori,\nniciun discurs mai lung de 7 minute.', GROT_TEXT, 50, ink, 800, 2110, 'left', spacing=.14, maxw=840)
    d.ink('Bilete: zbor.exemplu.ro', GROT, 46, ink, 800, 2336, 'left')
    d.save('poster', 'startup-summit', 150)


@design
def call_for_papers():
    d = Board(POSTER, '#e9edf0')
    ink, blue = '#101820', '#1f46ff'

    def sheets(a):
        for i in range(9):
            t = -26 + i * 5.2
            def sheet(i=i):
                box(a, 18 - 480, 24 - 1120, 960, 1180, '#9fb0bc', 8, opacity=.25)
                box(a, -480, -1120, 960, 1180, '#ffffff' if i < 8 else blue, 8, '#c3ced6', 2)
                if i < 8:
                    for k in range(5):
                        box(a, -420, -1060 + k * 44, 560 - k * 50, 12, '#d5dde3', 6)
            at(a, 950, 1560, sheet, 1, t)
    d.art('Papers', sheets, 0)
    d.ink('TRIMITE\nLUCRAREA\nPÂNĂ\nPE 1 MAI', GROT, 190, '#ffffff', 668, 560, 'left', spacing=-.12, turn=15.6)
    d.ink('Apel la\nlucrări', GROT, 210, ink, 120, 110, 'left', spacing=-.16)
    d.art('Foot', lambda a: box(a, 0, 1760, CW, 720, ink), 0)
    d.ink('Conferința internațională de lingvistică aplicată', GROT, 60, '#ffffff', 120, 1830, 'left', maxw=1500)
    facts(d, 1970, (('Rezumate de 300 de cuvinte', 'până pe 1 mai 2027'), ('Răspunsul comitetului', '1 iunie 2027'), ('Conferința', '24 – 26 septembrie, Galați'), ('Limbi', 'română și engleză')), '#ffffff', '#8fa4ff', x=(120, CX + 60), size=56, wide=680)
    d.ink('lucrari@lingvistica.exemplu.ro', GROT, 44, '#8fa4ff', 120, 2372, 'left')
    d.save('poster', 'call-for-papers', 150)


@design
def conference_programme():
    d = Board(POSTER, '#fdf9f2')
    green, ink, sand = '#1f4d3f', '#22302b', '#e6b65a'

    def top(a):
        box(a, 0, 0, CW, 720, green)
        for i in range(13):
            arcs_ = 90 + i * 74
            disc(a, CW, 0, arcs_, 'none', sand, 4, opacity=.75 - i * .05)
        box(a, 0, 720, CW, 14, sand)
        y = 830
        a.path('M420 %dV2290' % y, 'none', '#cbd6cd', 4)
    d.art('Green top', top, 0)
    d.ink('PROGRAMUL CONFERINȚEI', SANS, 46, sand, 130, 130, 'left', letters=.2)
    d.ink('Satul viu', GLOOCK, 250, '#fdf9f2', 122, 220, 'left', maxw=1400)
    d.ink('Sâmbătă, 10 iulie 2027  ·  Căminul cultural din Valea Largă', GARAMOND_IT, 60, '#dfe8df', 130, 560, 'left', maxw=1480)
    rows = (('9:00', 'Înscriere și cafea', 'cu plăcintă de la doamna Floarea'), ('9:30', 'Bun venit', 'Traian Moraru, primarul comunei'),
            ('10:00', 'Casele de lemn și viața lor a doua', 'arh. Sanda Vlaicu'), ('11:30', 'Ce cântă copiii la hramul satului', 'Emanuel Roșca, etnograf'),
            ('13:00', 'Prânz în grădină', 'ciorbă, sarmale și umbră'), ('14:30', 'Afaceri mici, la țară', 'masă rotundă cu cinci producători'),
            ('16:00', 'Plimbare pe dealul cu meri', 'încălțăminte comodă'), ('18:00', 'Horă și rămas-bun', 'taraful din Valea Largă'))
    d.art('Dots', lambda a: [disc(a, 420, 872 + i * 178, 17, sand if i not in (4, 7) else green, '#fdf9f2', 6) for i in range(8)], 0)
    for i, (time, what, who) in enumerate(rows):
        y = 842 + i * 178
        d.ink(time, GLOOCK, 64, green, 370, y + 50, 'right', 'foot')
        based(d, what, GLOOCK, 64, ink, 490, y + 50, maxw=1130)
        based(d, who, GARAMOND_IT, 52, '#5f6f66', 490, y + 116, maxw=1130)
    d.ink('INTRARE LIBERĂ  ·  0700 000 000  ·  SATUL-VIU.EXEMPLU.RO', SANS, 40, green, CX, 2354, letters=.08)
    d.save('poster', 'conference-programme', 150)
