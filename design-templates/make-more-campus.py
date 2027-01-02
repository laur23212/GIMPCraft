# For the university and for those who teach: posters, slides and papers of students, and the sheets of a teacher. make-more-templates.py
# reads this file after make-more-nursery.py and make-more-school.py, whose helpers it uses.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: make-more-academic.py has the diplomas of a university, make-more-conferences.py the posters of conferences
rules:   the words are Romanian. Universities, people, results and numbers are invented, and an invented study says so by being about sleep
         or plants. What is written on has rows of 70 or more at 200 dpi
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | school templates | created
"""

SX4, SY4 = SLIDE


def bars(a, x, y, w, h, values, colors, gap=.34, r=10):
    """Columns that stand on y + h"""
    step = w / len(values)
    for i, v in enumerate(values):
        box(a, x + i * step + step * gap / 2, y + h * (1 - v), step * (1 - gap), h * v, colors[i % len(colors)], r)


# ---- university ----

@design
def research_poster():
    d = Board(POSTER, '#f3f5f8')
    navy, teal, coral, ink = '#14294d', '#1b8a8f', '#f0654a', '#22304a'

    def page(a):
        box(a, 0, 0, GW, 500, navy)
        box(a, 0, 500, GW, 16, coral)
        for x, y, w, h in ((80, 580, 500, 560), (80, 1170, 500, 620), (80, 1820, 500, 470), (610, 1390, 1064, 400), (610, 1820, 620, 470), (1260, 1820, 414, 470)):
            box(a, x, y, w, h, '#ffffff', 22)
            box(a, x, y, 12, 84, teal, 6)
        box(a, 610, 580, 1064, 780, teal, 22)
        box(a, 660, 880, 964, 430, '#ffffff', 16)
        for k in range(4):
            box(a, 720, 930 + k * 90, 860, 2, '#d5dde6')
        bars(a, 740, 930, 820, 320, (.42, .55, .71, .94), ('#b9d9da', '#8cc4c6', '#4fa3a6', coral), .4)
        a.path(ring_path(800, 1600, 120), 'none', '#d5dde6', 44)
        a.path('M800 1480A120 120 0 1 1 %.1f %.1f' % polar(800, 1600, -90 + 360 * .68, 120), 'none', coral, 44, cap='butt')
    d.art('Sections', page, 0)
    d.ink('Cum influențează somnul\nnota la examen?', GLOOCK, 120, '#ffffff', 80, 76, 'left', spacing=-.04, maxw=1330)
    d.ink('Irina Lupașcu, Vlad Cernat  ·  coordonator: conf. dr. Mara Olteanu', SANS, 44, '#bfe0e1', 80, 372, 'left', maxw=1330)
    d.ink('Facultatea de Psihologie, Universitatea „Orizont”', SANS, 40, '#ffffff', 80, 434, 'left', maxw=1330)
    paint(d, 'blue-crest', 1560, 90, 220)
    for x, y, t, text in ((110, 596, 'Întrebarea', 'Studenții dorm mai puțin în sesiune. Am vrut să aflăm dacă o oră de somn în plus se vede în notă.'), (110, 1186, 'Metoda', '120 de studenți au purtat o brățară timp de 3 săptămâni. Am comparat orele de somn cu notele de la 4 examene.'), (110, 1836, 'Limite', 'Un singur oraș, o singură sesiune, fără cafeaua declarată.')):
        d.ink(t, GLOOCK, 56, navy, x, y, 'left')
        d.ink(wrap(text, 24), SANS, 37, ink, x, y + 96, 'left', spacing=.2, maxw=440)
    d.ink('Cei care dorm 8 ore iau,\nîn medie, cu 1,4 puncte mai mult.', GLOOCK, 74, '#ffffff', 660, 630, 'left', spacing=0, maxw=964)
    for i, (k, v) in enumerate((('5 h', '6,1'), ('6 h', '6,6'), ('7 h', '7,1'), ('8 h', '7,5'))):
        d.ink(k, SANS, 38, ink, 842 + i * 205, 1284, v='middle')
        d.ink(v, SANS, 44, navy, 842 + i * 205, 1216 - (.42, .55, .71, .94)[i] * 320, v='foot') if i < 3 else d.ink(v, SANS, 44, '#ffffff', 842 + i * 205, 975)
    d.ink('68%', GLOOCK, 74, navy, 800, 1600, v='middle')
    d.ink('dorm sub 7 ore\nîn sesiune', GLOOCK, 62, navy, 1000, 1480, 'left', spacing=.02)
    d.ink('înainte de sesiune erau 31%', SANS, 40, ink, 1000, 1680, 'left')
    d.ink('Concluzia', GLOOCK, 56, navy, 640, 1836, 'left')
    d.ink(wrap('Somnul nu înlocuiește învățatul, dar îl ajută. Ultima noapte albă aduce mai puțin decât credem.', 32), SANS, 37, ink, 640, 1932, 'left', spacing=.2, maxw=560)
    d.ink('Contact', GLOOCK, 56, navy, 1290, 1836, 'left')
    d.ink('irina@exemplu.ro\nsala 214, marți\n10:00 – 12:00', SANS, 37, ink, 1290, 1932, 'left', spacing=.2, maxw=360)
    d.ink('Date inventate, pentru model. Scrie aici rezultatele tale.', SANS, 36, teal, GX, 2390, v='middle')
    d.save('poster', 'research-poster', 150)


@design
def thesis_defense():
    d = Board(SLIDE, '#f6f1e7')
    ink, green, gold = '#1f332b', '#2c5a48', '#c39a4a'

    def page(a):
        box(a, 0, 0, 640, SY4, green)
        for i in range(14):
            disc(a, 320, 540, 120 + i * 34, 'none', gold, 2, opacity=.42 - i * .026)
        box(a, 740, 690, 110, 6, gold)
    d.art('Page', page, 0)
    paint(d, 'green-laurels', 320, 540, 430, 'middle')
    d.ink('2027', GLOOCK, 120, '#f6f1e7', 320, 540, v='middle')
    d.ink('LUCRARE DE LICENȚĂ', SANS, 34, green, 740, 150, 'left', letters=.26)
    d.ink('Jocul ca metodă\nde învățare\nîn clasa pregătitoare', GLOOCK, 108, ink, 736, 226, 'left', spacing=-.04, maxw=1100)
    d.ink('Alexandra Mocanu', GLOOCK, 58, ink, 740, 740, 'left')
    d.ink('coordonator: lect. univ. dr. Paul Dragomir', GARAMOND_IT, 46, ink, 740, 824, 'left')
    d.ink('Facultatea de Științe ale Educației  ·  iulie 2027', SANS, 34, green, 740, 930, 'left')
    d.save('presentation', 'thesis-defense')


@design
def research_results():
    d = Board(SLIDE, '#ffffff')
    ink, violet, mint = '#211d3a', '#5b46d6', '#35c6a0'
    values = (.38, .47, .58, .66, .83, .92)

    def page(a):
        box(a, 0, 0, 26, SY4, violet)
        box(a, 1290, 150, 520, 780, '#f2f0fd', 36)
        for k in range(5):
            box(a, 130, 400 + k * 110, 1060, 2, '#e1def2')
        bars(a, 130, 400, 1060, 440, values, ('#cfc8f5', '#b6abf0', '#9a8bea', '#7c69e2', violet, mint), .36)
        box(a, 130, 839, 1060, 5, ink)
    d.art('Chart', page, 0)
    d.ink('Rezultatele cercetării', GROT, 84, ink, 130, 110, 'left')
    d.ink('elevi care citesc zilnic, după fiecare lună de club de lectură', GROT_TEXT, 38, violet, 132, 232, 'left', maxw=1060)
    for i, (v, m) in enumerate(zip(values, ('oct', 'nov', 'dec', 'ian', 'feb', 'mar'))):
        x = 130 + (i + .5) * 1060 / 6
        d.ink('%d%%' % round(v * 100 * .7), GROT, 42, ink, x, 400 + 440 * (1 - v) - 16, v='foot')
        d.ink(m, GROT_TEXT, 36, ink, x, 886, v='middle')
    d.ink('×2,4', GROT, 170, violet, 1550, 300, v='middle', maxw=440)
    d.ink('mai mulți cititori\nîn șase luni', GROT, 46, ink, 1550, 410, spacing=.02)
    d.ink(wrap('Cel mai mult a contat ca fiecare să își aleagă singur cartea.', 24), GROT_TEXT, 38, ink, 1550, 600, spacing=.14, maxw=440)
    d.ink('N = 86, clasele a V-a și a VI-a', GROT_TEXT, 28, violet, 1550, 870, v='middle', maxw=440)
    d.ink('Date inventate, pentru model', GROT_TEXT, 26, '#8d88a8', 130, 980, 'left')
    d.save('presentation', 'research-results')


@design
def course_outline():
    d = Board(PAGE_A4, '#ffffff')
    ink, wine, line = '#2a2530', '#7c2440', '#d8ccd0'
    weeks = (('1 – 2', 'Ce este educația? Idei vechi, întrebări noi'), ('3 – 4', 'Cum învață copiii: Piaget, Vîgotski'), ('5 – 6', 'Obiective, conținuturi, curriculum'), ('7 – 8', 'Metode active și lucrul în echipă'), ('9 – 10', 'Evaluarea care ajută'), ('11 – 12', 'Diferențiere și incluziune'), ('13 – 14', 'Proiectele voastre'))

    def page(a):
        box(a, 0, 0, PW, 470, wine)
        for i in range(3):
            box(a, 90 + i * 501, 530, 472, 200, '#f8f1f3', 22)
        table(a, 90, 880, [250, 1224], 7, 92, line, None, None, stripe='#fbf7f8', r=14)
        for i, (x, w, c) in enumerate(((90, 590, wine), (680, 442, '#b8566f'), (1122, 442, '#dfa3b0'))):
            box(a, x, 1720, w, 90, c)
    d.art('Page', page, 0)
    d.ink('PROGRAMA CURSULUI', SANS, 38, '#eac5cf', 90, 90, 'left', letters=.26)
    d.ink('Introducere\nîn pedagogie', GLOOCK, 130, '#ffffff', 86, 160, 'left', spacing=-.06, maxw=1100)
    paint(d, 'owl-on-books', 1400, 70, 300)
    for i, (k, v) in enumerate((('Când', 'joi, 12:00 – 14:00\nsala A3'), ('Credite', '5 ECTS\nexamen scris'), ('Profesor', 'dr. Simona Văleanu\nconsultații: marți, 15'))):
        d.ink(k, GLOOCK, 42, wine, 120 + i * 501, 560, 'left')
        d.ink(v, SANS, 38, ink, 120 + i * 501, 626, 'left', spacing=.06, maxw=420)
    d.ink('Săptămână cu săptămână', GLOOCK, 54, ink, 90, 790, 'left')
    for i, (k, v) in enumerate(weeks):
        d.ink(k, SANS, 42, wine, 215, 926 + i * 92, v='middle')
        d.ink(v, SANS, 40, ink, 370, 926 + i * 92, 'left', 'middle', maxw=1150)
    d.ink('Din ce se face nota', GLOOCK, 54, ink, 90, 1620, 'left')
    for x, t in ((385, 'examen 40%'), (901, 'proiect 30%'), (1343, 'seminar 30%')):
        d.ink(t, SANS, 42, '#ffffff' if x < 1300 else ink, x, 1765, v='middle')
    d.ink('Regulile casei', GLOOCK, 54, ink, 90, 1880, 'left')
    d.ink('•  Întrebările sunt binevenite oricând, și cele „prostești”.\n•  Temele întârziate se primesc, cu un punct mai puțin.\n•  Folosești AI? Spune cum și ce ai verificat.', SANS, 42, ink, 90, 1974, 'left', spacing=.2, maxw=1474)
    d.save('document', 'course-outline', 200)


@design
def public_lecture():
    d = Board(POSTER, '#efe6d6')
    ink, red, blue = '#17171c', '#dd3b2a', '#2344b8'

    def page(a):
        disc(a, 1180, 820, 640, red)
        for i in range(11):
            a.path('M%d %dA%d %d 0 0 1 %d %d' % (1180 - 60 - i * 54, 820, 60 + i * 54, 60 + i * 54, 1180 + 60 + i * 54, 820), 'none', '#efe6d6', 14)
        box(a, 540, 820, 1280, 660, blue)
        for i in range(8):
            box(a, 600 + i * 150, 880, 100, 540, '#efe6d6', opacity=.16)
        box(a, 0, 1480, GW, 16, ink)
    d.art('Hall', page, 0)
    d.ink('PRELEGERE\nPUBLICĂ', GROT, 76, ink, 110, 120, 'left', spacing=-.06)
    d.ink('intrarea liberă', GROT_TEXT, 50, red, 112, 330, 'left')
    d.ink('De ce uităm\nce am învățat?', GLOOCK, 250, ink, 100, 1560, 'left', spacing=-.1, maxw=1540)
    d.ink('prof. univ. dr. Horia Mânzatu', GROT, 66, red, 110, 2120, 'left', maxw=880)
    d.ink('despre memorie, somn și repetiție', GROT_TEXT, 48, ink, 110, 2210, 'left', maxw=880)
    d.ink('Miercuri, 17 martie, ora 18\nAula Magna, Universitatea „Orizont”', GROT, 48, ink, 1644, 2120, 'right', spacing=.1, maxw=620)
    d.ink('Urmează discuții și ceai. Locurile din față sunt cele mai bune.', GROT_TEXT, 42, ink, 110, 2370, 'left', 'middle', maxw=1534)
    d.save('poster', 'public-lecture', 150)


@design
def admission_poster():
    d = Board(POSTER, '#ffcb2e')
    ink, white, blue = '#161b33', '#ffffff', '#2b50e0'

    def page(a):
        a.path('M0 1180C420 1020 760 1330 1120 1190S1620 1010 1754 1080V2480H0Z', blue)
        a.path('M0 1290C420 1130 760 1440 1120 1300S1620 1120 1754 1190V2480H0Z', ink)
        for i in range(3):
            box(a, 110 + i * 521, 1800, 492, 330, '#ffffff', 36, opacity=.1)
        for x, y, r in ((1560, 190, 120), (1380, 420, 50), (1640, 480, 34)):
            disc(a, x, y, r, '#ffffff', opacity=.55)
    d.art('Waves', page, 0)
    d.ink('Admitere', GROT, 360, ink, 90, 120, 'left', maxw=1580)
    d.ink('2027', GROT, 360, blue, 90, d.last[3] + 40, 'left')
    paint(d, 'old-university', 1180, 1290, 980, 'foot')
    d.ink('Vino cu întrebări.\nPleci cu o meserie.', GROT, 124, white, 110, 1440, 'left', spacing=-.06, maxw=1500)
    for i, (k, v) in enumerate((('12', 'facultăți,\nde la arte la robotică'), ('1 – 16 iulie', 'înscrieri online\nsau la sediu'), ('640', 'de locuri\nfără taxă'))):
        d.ink(k, GROT, 84, '#ffcb2e', 356 + i * 521, 1850, maxw=440)
        d.ink(v, GROT_TEXT, 44, white, 356 + i * 521, 1968, spacing=.06, maxw=440)
    d.ink('admitere.exemplu.ro', GROT, 84, white, 110, 2260, 'left', 'middle')
    d.ink('Universitatea „Orizont”', GROT_TEXT, 50, '#c5cdf5', 1644, 2260, 'right', 'middle')
    d.save('poster', 'admission-poster', 150)


@design
def thesis_cover():
    d = Board(PAGE_A4, '#fbfaf6')
    ink, navy, gold = '#1d2433', '#1f3562', '#b58a3c'

    def page(a):
        frame_of(a, 90, 90, PW - 180, PH - 180, navy, 6)
        frame_of(a, 112, 112, PW - 224, PH - 224, gold, 2)
        ornament(a, PX, 1440, 620, gold)
        for x, y in ((112, 112), (PW - 112, 112), (112, PH - 112), (PW - 112, PH - 112)):
            a.path(petal_path(x, y, 4, 34, .36, 45), gold)
    d.art('Frame', page, 0)
    d.ink('UNIVERSITATEA „ORIZONT”', ROMAN, 56, navy, PX, 220, letters=.1)
    d.ink('Facultatea de Psihologie și Științe ale Educației', GARAMOND, 54, ink, PX, 312)
    d.ink('Specializarea: Pedagogia învățământului primar și preșcolar', GARAMOND_IT, 46, ink, PX, 392, maxw=1300)
    paint(d, 'blue-crest', PX, 510, 330)
    d.ink('LUCRARE DE LICENȚĂ', SANS, 56, gold, PX, 1000, letters=.3)
    d.ink('Povestea ca instrument\nde educație', GLOOCK, 118, navy, PX, 1110, spacing=-.02, maxw=1280)
    d.ink('Studiu la grupa mare', GARAMOND_IT, 62, ink, PX, 1500)
    d.ink('Coordonator științific', GARAMOND_IT, 46, ink, 210, 1690, 'left')
    d.ink('Conf. univ. dr. Liana Petcu', GLOOCK, 50, ink, 210, 1756, 'left', maxw=600)
    d.ink('Absolvent', GARAMOND_IT, 46, ink, PW - 210, 1860, 'right')
    d.ink('Teodor Mărgineanu', GLOOCK, 50, ink, PW - 210, 1926, 'right', maxw=600)
    d.ink('BRAȘOV, 2027', SANS, 44, navy, PX, 2140, letters=.2)
    d.save('document', 'thesis-cover', 200)


@design
def exam_session():
    d = Board(STORY_PAGE, '#16161d')
    w, h = STORY_PAGE
    lime, white, pink = '#d6ff3d', '#f5f4ee', '#ff7ab8'
    rows = (('25', 'IAN', 'Psihologie generală', 'luni, 9:00  ·  Aula 1', 1), ('28', 'IAN', 'Statistică', 'joi, 12:00  ·  sala 204', 0), ('01', 'FEB', 'Istoria educației', 'luni, 10:00  ·  oral', 0), ('04', 'FEB', 'Didactică', 'joi, 9:00  ·  sala 110', 0), ('09', 'FEB', 'Engleză', 'marți, 14:00  ·  online', 0))

    def page(a):
        for i, r in enumerate(rows):
            y = 620 + i * 196
            box(a, 60, y, w - 120, 172, lime if r[4] else '#26262f', 30)
            box(a, w - 160, y + 56, 60, 60, 'none', 14, '#16161d' if r[4] else '#5a5a68', 6)
            if r[4]:
                stroke(a, [(w - 148, y + 88), (w - 134, y + 102), (w - 108, y + 70)], '#16161d', 9, soft=False)
        box(a, 60, 1640, w - 120, 34, '#26262f', 17)
        box(a, 60, 1640, (w - 120) * .2, 34, pink, 17)
    d.art('List', page, 0)
    d.ink('Sesiune', GROT, 230, white, 54, 150, 'left', maxw=960)
    d.ink('cinci examene, apoi dorm', HAND, 84, lime, 60, 440, 'left')
    for i, (day, m, name, where, done) in enumerate(rows):
        y, c = 620 + i * 196, '#16161d' if done else white
        d.ink(day, GROT, 84, c if done else pink, 150, y + 66, v='middle')
        d.ink(m, GROT, 32, c, 150, y + 132, v='middle', letters=.1)
        d.ink(name, GROT, 54, c, 250, y + 62, 'left', 'middle', maxw=640)
        d.ink(where, GROT_TEXT, 36, c if done else '#b5b5c2', 250, y + 120, 'left', 'middle', maxw=640)
    d.ink('1 din 5', GROT, 44, white, 60, 1704, 'left')
    d.ink('Ne vedem la bibliotecă, etajul 2.', GROT_TEXT, 42, '#b5b5c2', w - 60, 1706, 'right')
    d.save('story', 'exam-session')


@design
def semester_abroad():
    d = Board(POSTER, '#f9e7cf')
    ink, blue, red = '#22345c', '#2f6fb5', '#e2533f'

    def page(a):
        a.path('M0 1500C500 1380 1200 1620 1754 1460V2480H0Z', blue)
        stroke(a, [(190, 1330), (430, 1060), (760, 1230), (1010, 1000), (1420, 690)], red, 9, 1, '4 28')
        for x, y in ((190, 1330), (760, 1230)):
            icon(a, 'pin', x, y - 64, 62, red, '#f9e7cf')
        for x, y, r, c, t in ((1480, 300, 130, red, -14), (1250, 430, 110, blue, 10)):
            a.group(lambda r=r, c=c: (disc(a, 0, 0, r, 'none', c, 8), disc(a, 0, 0, r * .78, 'none', c, 4), box(a, -r * 1.1, -26, r * 2.2, 52, '#f9e7cf', 0, c, 6)), 'translate(%d %d) rotate(%d)' % (x, y, t))
    d.art('Route', page, 0)
    d.ink('PLECAT', GROT, 36, red, 1480, 300, v='middle', letters=.1).transform_rotate(math.radians(-14), True, 0, 0)
    d.ink('SOSIT', GROT, 36, blue, 1250, 430, v='middle', letters=.1).transform_rotate(math.radians(10), True, 0, 0)
    d.ink('Un semestru\nîn altă țară', GLOOCK, 210, ink, 100, 130, 'left', spacing=-.08, maxw=1020)
    d.ink('seară de întrebări și răspunsuri\ncu studenți care tocmai s-au întors', GARAMOND_IT, 74, red, 106, d.last[3] + 50, 'left', spacing=.02)
    paint(d, 'paper-plane', 1460, 660, 360, 'middle')
    paint(d, 'globe', 1330, 1680, 430, 'foot')
    paint(d, 'backpack', 480, 1700, 340, 'foot')
    for i, (k, v) in enumerate((('Unde?', '28 de universități partenere'), ('Cât costă?', 'Ai bursă. Nu bogată, dar ajunge.'), ('Și examenele?', 'Se recunosc la întoarcere.'))):
        d.ink(k, GLOOCK, 74, '#ffd98a', 110, 1830 + i * 130, 'left')
        d.ink(v, GARAMOND, 66, '#ffffff', 720, 1834 + i * 130, 'left', maxw=930)
    d.ink('Marți, 16 noiembrie, ora 17  ·  Biblioteca, etajul 1', GROT, 58, '#ffffff', GX, 2310, v='middle', maxw=1540)
    d.save('poster', 'semester-abroad', 150)


# ---- for those who teach ----

@design
def teacher_week():
    d = Board(WIDE_A4, '#fdf7f0')
    ink, clay, sage = '#3c3733', '#c9694a', '#8aa37f'
    w = [170] + [300] * 5
    days = ('Luni', 'Marți', 'Miercuri', 'Joi', 'Vineri')

    def page(a):
        table(a, 90, 330, w, 6, 190, '#e0d2c2', clay, 90, r=24)
        for i, (y, hh, c) in enumerate(((330, 380, '#fbe6dc'), (740, 400, '#e6eddf'), (1170, 390, '#fdf0cf'))):
            box(a, 1800, y, 450, hh, c, 28)
            for k in range(4):
                if i < 2:
                    tick(a, 1834, y + 102 + k * 68, 36, clay if i == 0 else sage)
                    box(a, 1890, y + 138 + k * 68, 320, 3, '#c9b9a6')
                else:
                    box(a, 1834, y + 140 + k * 68, 376, 3, '#d9c48c')
    d.art('Table', page, 0)
    d.ink('Săptămâna mea la catedră', GLOOCK, 116, ink, 90, 110, 'left', maxw=1340)
    field(d, 'de la', 1560, 190, 320, ink, clay, GARAMOND, 54)
    field(d, 'până la', 1910, 190, 340, ink, clay, GARAMOND, 54)
    heads(d, 90, 330, w, 90, ('Ora',) + days, GLOOCK, 50, '#ffffff')
    for i in range(6):
        d.ink(str(i + 1), GLOOCK, 74, clay, 175, 515 + i * 190, v='middle')
    for y, t in ((330, 'De pregătit'), (740, 'De corectat'), (1170, 'De sunat, de scris')):
        d.ink(t, GLOOCK, 46, ink, 1834, y + 30, 'left', maxw=390)
    paint(d, 'mug-heart', 2170, 1530, 110, 'foot', name_='Coffee')
    d.save('document', 'teacher-week', 200)


@design
def attendance_sheet():
    d = Board(WIDE_A4, '#ffffff')
    ink, blue, line = '#26324a', '#2f67b1', '#b9c8dc'
    w = [70, 470] + [58] * 25 + [160]

    def page(a):
        box(a, 0, 0, AW, 230, '#e4eefa')
        table(a, 90, 270, w, 20, 59, line, blue, 70, stripe='#f4f8fd', width=2, r=14)
        for i in range(1, 5):
            box(a, 90 + 540 + i * 290 - 3, 270, 5, 70 + 20 * 59, blue)
    d.art('Table', page, 0)
    d.ink('Prezența', GROT, 120, ink, 90, 116, 'left', 'middle')
    field(d, 'Clasa', 760, 140, 330, ink, blue)
    field(d, 'Luna', 1130, 140, 420, ink, blue)
    field(d, 'Diriginte', 1590, 140, 660, ink, blue)
    heads(d, 90, 270, w, 70, ('Nr.', 'Numele elevului') + tuple('LMMJV' * 5) + ('Total',), GROT, 34, '#ffffff')
    for i in range(20):
        d.ink(str(i + 1), GROT_TEXT, 32, blue, 125, 370 + i * 59, v='middle')
    d.ink('P prezent   ·   A absent   ·   M motivat   ·   Î întârziat', GROT_TEXT, 36, ink, AX, 1588, v='middle')
    d.save('document', 'attendance-sheet', 200)


@design
def grading_rubric():
    d = Board(WIDE_A4, '#f6f4fb')
    ink, tones = '#2b2743', ('#4caf7d', '#8cc152', '#f2b632', '#ee7c5a')
    w = [380] + [445] * 4
    rows = (('Conținutul', 'Idei clare, toate explicate cu exemple.', 'Idei clare, cele mai multe explicate.', 'Câteva idei, explicate pe scurt.', 'Ideile lipsesc sau nu au legătură.'), ('Lucrul în echipă', 'Toți au avut un rol și s-au ajutat.', 'Aproape toți au participat.', 'Au lucrat doar doi sau trei.', 'A lucrat unul singur.'), ('Prezentarea', 'Vorbește liber, privește colegii.', 'Citește puțin, se aude bine.', 'Citește mult, vorbește încet.', 'Citește tot de pe foaie.'), ('Aspectul', 'Ordonat, imagini potrivite.', 'Ordonat, puține imagini.', 'Greu de urmărit pe alocuri.', 'Neterminat.'))

    def page(a):
        table(a, 90, 400, w, 4, 232, '#cfc9e4', '#2b2743', 120, r=24)
        for i, c in enumerate(tones):
            box(a, 90 + 380 + i * 445 + 2, 400, 443, 120, c)
        box(a, 2250 - 24, 400, 24, 24, '#f6f4fb')
        a.path('M%d 400h%da24 24 0 0 1 24 24v96h-%dZ' % (2250 - 48, 24, 48), tones[3])
    d.art('Table', page, 0)
    d.ink('Grilă de evaluare', GROT, 120, ink, 90, 90, 'left')
    d.ink('proiect în echipă: „Orașul nostru peste 50 de ani”', GROT_TEXT, 50, '#6a5fb0', 92, 250, 'left')
    field(d, 'Echipa', 1500, 150, 750, ink, ink)
    field(d, 'Data', 1500, 250, 750, ink, ink)
    heads(d, 90, 400, w, 120, ('Criteriul', 'Excelent', 'Bine', 'Pe drum', 'La început'), GROT, 54, '#ffffff')
    for i, r in enumerate(rows):
        y = 636 + i * 232
        d.ink(wrap(r[0], 10), GROT, 50, ink, 120, y, 'left', 'middle', spacing=-.02, maxw=330)
        for k in range(4):
            d.ink(wrap(r[k + 1], 20), GROT_TEXT, 39, ink, 500 + k * 445, y - 20, 'left', 'middle', spacing=.1, maxw=390)
            d.ink('%d p' % (4 - k), GROT, 32, dark(tones[k], .2), 885 + k * 445, y + 88, 'right', 'middle')
    field(d, 'Total', 90, 1560, 500, ink, ink, GROT, 50)
    field(d, 'Ce a ieșit cel mai bine', 700, 1560, 1550, ink, ink)
    d.save('document', 'grading-rubric', 200)


@design
def notes_for_home():
    d = Board(PAGE_A4, '#ffffff')
    cards = (('Azi am strălucit!', 'pentru că', 'gold-star', '#fff0c2', '#b57a10'), ('Am fost de ajutor', 'l-am ajutat pe', 'handprints', '#dff0dc', '#3f7f4a'), ('Am învățat ceva nou', 'întreabă-mă despre', 'light-bulb', '#dcebfa', '#2f6fb0'), ('Mâine încercăm din nou', 'mi-a fost greu să', 'little-chick', '#fbe0da', '#c0503c'))

    def cells(a):
        for i, (_, _, _, back, c) in enumerate(cards):
            x, y = i % 2 * PW / 2, i // 2 * PH / 2
            box(a, x + 40, y + 40, PW / 2 - 80, PH / 2 - 80, back, 50)
            box(a, x + 90, y + 640, PW / 2 - 180, 400, '#ffffff', 34)
            for k in range(3):
                box(a, x + 130, y + 800 + k * 86, PW / 2 - 260, 3, c, opacity=.5)
        a.path('M%.1f 0V%dM0 %.1fH%d' % (PW / 2, PH, PH / 2, PW), 'none', '#b9b9b9', 2, dash='10 12')
    d.art('Four notes', cells, 0)
    for i, (t, s, thing, _, c) in enumerate(cards):
        x, y = (i % 2 + .5) * PW / 2, i // 2 * PH / 2
        paint(d, thing, x, y + 250, (230, 280, 270, 230)[i], 'middle')
        d.ink(wrap(t, 14), BALOO, 84, c, x, y + 500, v='middle', spacing=-.28, maxw=660)
        d.ink(s + '...', HAND, 60, '#4a4a4a', x - PW / 4 + 130, y + 676, 'left')
        d.ink('Data: __________   Semnătura: __________', GROT_TEXT, 30, c, x, y + 1088, v='middle', maxw=660)
    d.save('document', 'notes-for-home', 200)


@design
def exit_tickets():
    d = Board(PAGE_A4, '#ffffff')
    asks = (('3 · 2 · 1', '3 lucruri pe care le-am aflat\n2 lucruri care m-au mirat\n1 întrebare pe care o am', '#2f5fd0'), ('Într-o propoziție', 'Lecția de azi a fost despre\n\nși contează pentru că', '#e2553f'), ('Semaforul', 'verde: am înțeles\ngalben: mai am de exersat\nroșu: am nevoie de ajutor', '#2f9a68'), ('Mesaj pentru mâine', 'La ora viitoare aș vrea să\n\nsau să repetăm', '#8a4fc0'))
    hh = PH / 4

    def cells(a):
        for i, (_, _, c) in enumerate(asks):
            y = i * hh
            box(a, 40, y + 34, PW - 80, hh - 68, light(c, .9), 36, c, 5)
            box(a, 40, y + 34, 420, hh - 68, c, 36)
            box(a, 420, y + 34, 40, hh - 68, c)
            for k in range(12):
                disc(a, 462, y + 60 + k * (hh - 120) / 11, 8, '#ffffff')
            if i == 2:
                for k, t in enumerate(('#2f9a68', '#f2b632', '#e2553f')):
                    disc(a, 1470, y + 160 + k * 130, 50, '#ffffff', t, 12)
            for k in range(3 if i != 2 else 0):
                box(a, 1060, y + 180 + k * 130, 460, 3, c, opacity=.5)
            if i:
                stroke(a, [(0, y), (PW, y)], '#b9b9b9', 2, 1, '10 12', False)
    d.art('Four tickets', cells, 0)
    for i, (t, q, c) in enumerate(asks):
        y = i * hh
        d.ink('BILET\nDE IEȘIRE', GROT, 62, '#ffffff', 240, y + 150, spacing=-.02)
        d.ink('nr. %03d' % (i + 1), TYPED, 42, light(c, .7), 240, y + 430, v='middle')
        d.ink(t, GROT, 62, c, 510, y + 84, 'left', maxw=1000)
        d.ink(q, GROT_TEXT, 42, '#2c2f3a', 510, y + 196, 'left', spacing=.4 if i % 2 == 0 else .2, maxw=530 if i != 2 else 850)
        d.ink('Nume: ____________________', GROT_TEXT, 36, '#2c2f3a', 510, y + hh - 84, 'left', 'middle')
    d.save('document', 'exit-tickets', 200)


@design
def lesson_observation():
    d = Board(PAGE_A4, '#fffefb')
    ink, teal, line = '#23353a', '#1f7f86', '#bfd4d4'
    w = [200, 760, 514]
    parts = (('5 min', 'Captarea atenției'), ('10 min', 'Recapitularea'), ('20 min', 'Lecția nouă'), ('10 min', 'Exersarea'), ('5 min', 'Încheierea'))

    def page(a):
        box(a, 0, 0, PW, 300, teal)
        table(a, 90, 660, w, 5, 150, line, '#23353a', 76, r=16)
        for i in range(5):
            for k in range(5):
                disc(a, 980 + k * 124, 1660 + i * 74, 22, '#ffffff', teal, 4)
            box(a, 90, 1697 + i * 74, PW - 180, 2, line)
        for x in (90, 842):
            box(a, x, 2060, 722, 210, '#eef6f5', 20)
    d.art('Form', page, 0)
    d.ink('Fișă de observare a lecției', GLOOCK, 104, '#ffffff', 90, 78, 'left', maxw=1470)
    d.ink('practica pedagogică', GARAMOND_IT, 56, '#cfe8e6', 92, d.last[3] + 16, 'left')
    for x, y, t, ww in ((90, 400, 'Student', 720), (850, 400, 'Mentor', 714), (90, 490, 'Școala', 720), (850, 490, 'Clasa', 330), (1210, 490, 'Data', 354), (90, 580, 'Tema lecției', 1474)):
        field(d, t, x, y, ww, ink, teal)
    heads(d, 90, 660, w, 76, ('Timp', 'Ce face profesorul', 'Ce fac elevii'), GROT, 40, '#ffffff')
    for i, (t, name) in enumerate(parts):
        d.ink(t, GROT, 42, teal, 190, 811 + i * 150, v='middle')
        d.ink(name, GARAMOND_IT, 42, ink, 320, 760 + i * 150, 'left')
    d.ink('Ce am observat', GLOOCK, 52, ink, 90, 1540, 'left')
    for k in range(5):
        d.ink(str(k + 1), GROT, 36, teal, 980 + k * 124, 1606, v='middle')
    for i, t in enumerate(('Scopul lecției e clar', 'Elevii participă', 'Explicațiile sunt pe înțeles', 'Timpul e bine împărțit', 'Atmosfera e calmă și prietenoasă')):
        d.ink(t, GROT_TEXT, 40, ink, 90, 1660 + i * 74, 'left', 'middle')
    d.ink('Ce iau cu mine', GLOOCK, 42, teal, 120, 2082, 'left')
    d.ink('Ce aș face altfel', GLOOCK, 42, teal, 872, 2082, 'left')
    d.save('document', 'lesson-observation', 200)


@design
def bloom_pyramid():
    d = Board(POSTER, '#fbf6ec')
    ink = '#2c2a3a'
    steps = (('A crea', 'inventează, compune, proiectează', '#8f5fc0'), ('A evalua', 'alege, argumentează, critică', '#4f7fd8'), ('A analiza', 'compară, descompune, deosebește', '#2fa39a'), ('A aplica', 'folosește, rezolvă, construiește', '#7fb24a'), ('A înțelege', 'explică, rezumă, dă un exemplu', '#f0b02e'), ('A-și aminti', 'numește, enumeră, recunoaște', '#ee6b4f'))

    def page(a):
        top, high = 560, 262
        for i, (_, _, c) in enumerate(steps):
            y0, y1 = top + i * high + 8, top + (i + 1) * high - 8
            half = lambda y: 200 + (y - top) / (6 * high) * 590
            poly(a, [(GX - half(y0), y0), (GX + half(y0), y0), (GX + half(y1), y1), (GX - half(y1), y1)], c, c, 14)
    d.art('Pyramid', page, 0)
    d.ink('Taxonomia lui Bloom', GROT, 170, ink, GX, 120, maxw=1540)
    d.ink('de la „țin minte” la „pot face ceva nou”', HAND, 90, '#8f5fc0', GX, d.last[3] + 40)
    for i, (t, v, c) in enumerate(steps):
        y = 560 + (i + .5) * 262
        wide = 2 * (200 + (i + .25) / 6 * 590) - 50
        d.ink(t, GROT, 96, '#ffffff', GX, y - 36, v='middle', maxw=wide)
        d.ink(v if i else 'inventează,\ncompune', GROT_TEXT, 46, '#ffffff', GX, y + 56, v='middle', maxw=wide, spacing=-.06)
    d.ink('Urcă treptele în ordine, dar nu te opri la prima.', GROT_TEXT, 56, ink, GX, 2260, v='middle')
    d.ink('varianta revizuită, 2001', GROT_TEXT, 38, '#7a7688', GX, 2350, v='middle')
    d.save('poster', 'bloom-pyramid', 150)


@design
def know_want_learned():
    d = Board(WIDE_A4, '#fffaf1')
    ink = '#37343f'
    cols = (('Știu', 'ce cred că știu deja', '#f2a93b', 'owl-on-books'), ('Vreau să știu', 'întrebările mele', '#e5604d', 'magnifying-glass'), ('Am învățat', 'la sfârșitul lecției', '#3f9a7c', 'light-bulb'))

    def page(a):
        for i, (_, _, c, _) in enumerate(cols):
            x = 90 + i * 733
            box(a, x, 370, 693, 1190, '#ffffff', 40, c, 7)
            a.path('M%d 680V410a40 40 0 0 1 40 -40h613a40 40 0 0 1 40 40V680Z' % x, c)
            for k in range(9):
                box(a, x + 50, 780 + k * 86, 593, 3, light(c, .55))
    d.art('Three columns', page, 0)
    d.ink('Ce știu, ce vreau, ce am învățat', GLOOCK, 110, ink, 90, 90, 'left', maxw=1430)
    field(d, 'Tema', 1640, 150, 610, ink, ink)
    field(d, 'Nume', 1640, 250, 610, ink, ink)
    d.ink('se completează cu creionul, se corectează cu plăcere', GARAMOND_IT, 52, '#8a7f76', 92, 240, 'left')
    for i, (t, s, c, thing) in enumerate(cols):
        x = 90 + i * 733
        paint(d, thing, x + 570, 525, (190, 200, 210)[i], 'middle')
        d.ink(wrap(t, 9), GLOOCK, 80, '#ffffff', x + 44, 490, 'left', 'middle', spacing=-.06, maxw=430)
        d.ink(s, SANS, 38, '#ffffff', x + 46, 626, 'left', 'middle', maxw=420)
    d.save('document', 'know-want-learned', 200)


@design
def active_methods():
    d = Board(POSTER, '#26304f')
    pale = '#fdf3e0'
    items = (('Mozaicul', 'Fiecare învață o parte, apoi le-o predă colegilor.', '#f7b733'), ('Ciorchinele', 'Scrii cuvântul în mijloc și legi tot ce îți trece prin minte.', '#7fd1ae'), ('Cubul', 'Șase fețe, șase sarcini: descrie, compară, explică...', '#f48c7f'), ('Gândește, discută, spune', 'Un minut singur, două cu un coleg, apoi cu toți.', '#8fb8f5'), ('Turul galeriei', 'Afișele stau pe pereți, echipele merg și comentează.', '#d3a6ee'), ('Pălăriile gânditoare', 'Aceeași problemă, privită pe rând în șase feluri.', '#ffd98a'))

    def page(a):
        for i, (_, _, c) in enumerate(items):
            x, y = 110 + i % 2 * 782, 640 + i // 2 * 570
            panel(a, x, y, 752, 540, pale, 46, drop='#1a2240')
            box(a, x, y, 752, 210, c, 46)
            box(a, x, y + 150, 752, 60, c)
            cx, cy, e = x + 630, y + 105, '#26304f'
            if i == 0:
                for u, v in ((-44, -44), (4, -44), (-44, 4), (4, 4)):
                    box(a, cx + u, cy + v, 42, 42, e, 8)
                disc(a, cx - 1, cy - 23, 12, e); disc(a, cx - 23, cy, 12, c); disc(a, cx + 25, cy, 12, e)
            elif i == 1:
                for t in range(0, 360, 60):
                    stroke(a, [(cx, cy), polar(cx, cy, t, 58)], e, 7, soft=False); disc(a, *polar(cx, cy, t, 60), 15, e)
                disc(a, cx, cy, 27, e)
            elif i == 2:
                poly(a, [(cx, cy - 66), (cx + 60, cy - 34), (cx, cy - 2), (cx - 60, cy - 34)], e); poly(a, [(cx - 60, cy - 22), (cx - 6, cy + 8), (cx - 6, cy + 72), (cx - 60, cy + 40)], e); poly(a, [(cx + 60, cy - 22), (cx + 6, cy + 8), (cx + 6, cy + 72), (cx + 60, cy + 40)], e)
            elif i == 3:
                for u, v, s in ((-30, -14, 44), (30, 22, 38)):
                    disc(a, cx + u, cy + v, s, e, c, 7, ry=s * .78); poly(a, [(cx + u - 10, cy + v + s * .6), (cx + u - 34 if u < 0 else cx + u + 34, cy + v + s * 1.2), (cx + u + 14, cy + v + s * .6)], e)
            elif i == 4:
                box(a, cx - 64, cy - 50, 56, 74, 'none', 4, e, 9); box(a, cx + 8, cy - 50, 56, 74, 'none', 4, e, 9)
                stroke(a, [(cx - 60, cy + 54), (cx, cy + 44), (cx + 60, cy + 54)], e, 8, 1, '2 18')
            else:
                box(a, cx - 70, cy + 24, 140, 18, e, 9); a.path('M%d %dq4 -84 44 -84t44 84Z' % (cx - 44, cy + 26), e)
    d.art('Cards', page, 0)
    d.ink('Șase metode active', GROT, 190, pale, 110, 120, 'left', maxw=1534)
    d.ink('pentru ore în care se aude și vocea elevilor', HAND, 96, '#f7b733', 114, d.last[3] + 40, 'left')
    for i, (t, s, c) in enumerate(items):
        x, y = 110 + i % 2 * 782, 640 + i // 2 * 570
        d.ink(wrap(t, 18), GROT, 66, '#26304f', x + 44, y + 105, 'left', 'middle', spacing=-.06, maxw=470)
        d.ink(wrap(s, 27), GROT_TEXT, 48, '#26304f', x + 44, y + 260, 'left', spacing=.12, maxw=665)
    d.save('poster', 'active-methods', 150)
