# For the school, from the first to the twelfth class: on the wall, in the folder, for the parents. make-more-templates.py reads this file
# after make-more-nursery.py, whose helpers it uses.
"""exports: the designs marked with @design, and wrap(), chalk()
used_by: make-more-templates.py, make-more-campus.py
related: make-more-nursery.py has panel(), table(), heads(), field() and the sizes
rules:   the words are Romanian. What is taught here has to be right: dates, rules, formulas and numbers are checked before a change.
         Names and schools are invented
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | school templates | created
"""

CHALK = '#f5f4ea'


def wrap(text, n):
    """Lines of at most n letters"""
    out = ['']
    for w in text.split(' '):
        if out[-1] and len(out[-1]) + len(w) + 1 > n:
            out.append(w)
        else:
            out[-1] = (out[-1] + ' ' + w).strip()
    return '\n'.join(out)


def chalk(a, w, h, board='#2f5548', wood='#b98552', edge=46):
    """The page is a blackboard"""
    box(a, 0, 0, w, h, wood)
    box(a, edge, edge, w - 2 * edge, h - 2 * edge, dark(board, .25))
    box(a, edge + 8, edge + 8, w - 2 * edge - 16, h - 2 * edge - 16, board)
    for _ in range(26):
        x, y = a.r.uniform(edge, w - edge - 500), a.r.uniform(edge, h - edge - 120)
        box(a, x, y, a.r.uniform(200, 480), a.r.uniform(40, 110), '#ffffff', 50, opacity=.022, turn=a.r.uniform(-12, 12))


# ---- classes 1 to 4 ----

@design
def multiplication_table():
    d = Board(POSTER, '#2b4a8b')
    yellow, ink = '#ffd34d', '#2b3a5c'

    def page(a):
        for _ in range(50):
            a.path(star_path(a.r.uniform(0, GW), a.r.uniform(0, GH), a.r.uniform(8, 22)), '#ffffff', opacity=.16)
        for i in range(10):
            x, y = 80 + i % 3 * 538, 440 + i // 3 * 500
            if i == 9:
                x = 80 + 538
            if i < 9:
                panel(a, x, y, 518, 480, '#fffdf4', 40, drop='#1e3569')
                a.path(box_path(x, y, 518, 92, 40), CRAYON[i % 6])
                box(a, x, y + 50, 518, 42, CRAYON[i % 6])
    d.art('Nine cards', page, 0)
    d.ink('Tabla înmulțirii', BALOO, 230, yellow, GX, 100, maxw=1480)
    d.ink('puțin în fiecare zi, și într-o lună o știi', HAND, 84, '#ffffff', GX, d.last[3] + 26)
    for i in range(9):
        x, y, n = 80 + i % 3 * 538, 440 + i // 3 * 500, i + 2
        d.ink('cu %d' % n, BALOO, 66, '#ffffff', x + 259, y + 46, v='middle')
        for c in (0, 1):
            d.ink('\n'.join('%d × %d = %d' % (n, k, n * k) for k in range(1 + c * 5, 6 + c * 5)), GROT_TEXT, 40, ink, x + 140 + c * 245, y + 284, v='middle', spacing=.42, maxw=226)
    paint(d, 'owl-on-books', 300, 2420, 290, 'foot')
    d.ink('Secretul: 7 × 8 = 56.\nCinci, șase, șapte, opt!', BALOO, 84, yellow, 900, 2180, v='middle', spacing=-.2, maxw=860)
    paint(d, 'light-bulb', 1540, 2400, 300, 'foot')
    d.save('poster', 'multiplication-table', 150)


@design
def class_timetable():
    d = Board(WIDE_A4, '#e9f2fb')
    ink, blue, coral = '#2f3e55', '#3f78c0', '#ee6b5f'
    w = [250] + [372] * 5
    days = ('Luni', 'Marți', 'Miercuri', 'Joi', 'Vineri')
    plan = (('Română', 'Matematică', 'Română', 'Matematică', 'Română'), ('Matematică', 'Română', 'Engleză', 'Română', 'Științe'), ('Muzică', 'Științe', 'Matematică', 'Sport', 'Desen'), ('Sport', 'Religie', 'Abilități practice', 'Engleză', 'Joc și mișcare'), ('', 'Lectură', '', 'Lectură', ''))
    tone = {'Română': '#fbdcd6', 'Matematică': '#d3e4f7', 'Științe': '#d9edcf', 'Engleză': '#fdeebb', 'Sport': '#fbe0c6', 'Muzică': '#e5daf5', 'Desen': '#e5daf5', 'Lectură': '#d6efec'}

    def page(a):
        for i in range(0, AW, 80):
            box(a, i, 0, 2, AH, '#dbe7f4')
        for i in range(0, AH, 80):
            box(a, 0, i, AW, 2, '#dbe7f4')
        table(a, 115, 400, w, 5, 210, '#c3d3e6', blue, 110, r=34)
        for j, row in enumerate(plan):
            for i, t in enumerate(row):
                if t:
                    box(a, 115 + 250 + i * 372 + 14, 510 + j * 210 + 14, 344, 182, tone.get(t, '#eeeeee'), 26)
    d.art('Table', page, 0)
    paint(d, 'backpack', 260, 30, 270)
    paint(d, 'alarm-clock', AW - 250, 50, 250)
    d.ink('Orarul meu', BALOO, 190, ink, AX, 70, maxw=1300)
    d.ink('clasa a III-a B  ·  școala începe la 8:00', HAND, 76, coral, AX, d.last[3] + 24)
    heads(d, 115, 400, w, 110, ('Ora',) + days, BALOO, 62, '#ffffff')
    for j, hour in enumerate(('8:00', '9:00', '10:00', '11:00', '12:00')):
        d.ink(hour, BALOO, 68, blue, 240, 615 + j * 210, v='middle')
        heads(d, 365, 510 + j * 210, w[1:], 210, plan[j], BALOO, 52, ink)
    d.ink('Nu uita: echipamentul de sport, luni și joi!', HAND, 58, ink, AX, 1610, v='middle')
    d.save('document', 'class-timetable', 200)


@design
def reading_journal():
    d = Board(PAGE_A4, '#f6efe2')
    ink, green, red = '#3f3a34', '#4f7f64', '#c8503f'

    def page(a):
        box(a, 0, 0, PW, 470, green)
        for i in range(4):
            y = 520 + i * 425
            panel(a, 90, y, PW - 180, 395, '#fffdf7', 30, '#d8c9ac', 4)
            box(a, 124, y + 34, 240, 327, '#f0e6d2', 14, '#cdbb97', 4)
            for k in range(3):
                box(a, 410, y + 226 + k * 60, 1110, 3, '#d8c9ac')
            for k in range(5):
                a.path(star_path(1236 + k * 66, y + 68, 30, .5), '#ffffff', '#e0a92e', 5)
    d.art('Four books', page, 0)
    paint(d, 'open-book', 300, 130, 400)
    d.ink('Jurnalul meu\nde lectură', GLOOCK, 136, '#fff8e6', 580, 84, 'left', spacing=-.02, maxw=980)
    d.ink('cărțile pe care le-am terminat (și cele pe care nu)', HAND, 54, '#dcebd9', 584, d.last[3] + 30, 'left', maxw=980)
    for i in range(4):
        y = 520 + i * 425
        d.ink('desenează\ncoperta', HAND, 46, '#a5967a', 244, y + 198, v='middle')
        field(d, 'Titlul', 410, y + 84, 760, ink, '#8f8672')
        field(d, 'Autorul', 410, y + 158, 700, ink, '#8f8672')
        field(d, 'Am terminat pe', 1140, y + 158, 380, ink, '#8f8672', size=34)
        d.ink('Mi-a plăcut pentru că', GROT_TEXT, 36, red, 410, y + 216, 'left', 'foot')
    d.ink('Numele: ______________________      Clasa: __________', GROT_TEXT, 42, ink, PX, 2270, v='middle')
    d.save('document', 'reading-journal', 200)


@design
def star_path_chart():
    d = Board(POSTER, '#1f2b56')
    yellow, pale = '#ffd34d', '#fff6de'
    spots = [(240, 2140), (520, 2210), (800, 2150), (1080, 2210), (1360, 2130), (1530, 1900), (1290, 1770), (1010, 1830), (730, 1770), (450, 1830), (230, 1630), (440, 1420), (720, 1480), (1000, 1420), (1280, 1480), (1510, 1290), (1310, 1100), (1030, 1160), (750, 1090), (480, 1010)]

    def page(a):
        box(a, 0, 0, GW, GH, gradient(a, ('#151d40', '#2c3b78', '#5a4f96'), 90))
        for _ in range(150):
            disc(a, a.r.uniform(0, GW), a.r.uniform(0, GH), a.r.uniform(2, 6), '#ffffff', opacity=a.r.uniform(.3, .9))
        stroke(a, [(60, 2330)] + spots + [(560, 830), (800, 760)], '#8f8ad0', 18, .9, '2 40')
        for i, (x, y) in enumerate(spots):
            big = i % 5 == 4
            a.path(star_path(x, y, 118 if big else 96, .56), yellow if big else pale, '#e9a93a' if big else '#b9b3e6', 12)
    d.art('Sky', page, 0, seed=5)
    d.ink('Drumul stelelor', BALOO, 230, yellow, GX, 110, maxw=1480)
    d.ink('O faptă bună, o stea colorată. La fiecare stea aurie, o surpriză!', GROT_TEXT, 52, pale, GX, d.last[3] + 54, maxw=1440)
    for i, (x, y) in enumerate(spots):
        d.ink(str(i + 1), BALOO, 70, '#8a5a10' if i % 5 == 4 else '#4a4690', x, y + 6, v='middle')
    paint(d, 'little-rocket', 150, 2200 - 1010, 250)
    paint(d, 'ringed-planet', 1230, 560, 520)
    d.ink('Ai ajuns!', HAND, 110, pale, 720, 640, v='middle')
    d.ink('Călătoria lui  ____________________', BALOO, 76, pale, GX, 2390, v='middle')
    d.save('poster', 'star-path-chart', 150)


@design
def first_school_day():
    d = Board(SIGN, '#2f5548')
    w, h = SIGN
    yellow, pink = '#ffd86b', '#f7a8b0'
    d.art('Blackboard', lambda a: chalk(a, w, h, edge=60), 0)

    def marks(a):
        for x, y in ((330, 2200), (700, 2180), (1100, 2200), (1470, 2180)):
            stroke(a, [polar(x, y, i * 144 - 90, 64) for i in range(6)], yellow, 7, .9, soft=False)
        a.path(box_path(200, 1420, w - 400, 620, 40), 'none', CHALK, 6, .8, dash='26 18')
    d.art('Chalk', marks, 2)
    d.ink('Prima mea zi\nde școală', CAVEAT_BRUSH, 320, CHALK, w / 2, 230, spacing=-.16, maxw=1240)
    d.ink('clasa pregătitoare', CAVEAT_BRUSH, 150, yellow, w / 2, 880)
    d.ink('13 septembrie 2027', CAVEAT_BRUSH, 110, pink, w / 2, 1080)
    for i, (k, v) in enumerate((('Mă cheamă', 'Ilinca'), ('Am', '6 ani și jumătate'), ('Îmi place', 'pauza'), ('Când cresc mare vreau să fiu', 'veterinară de dinozauri'))):
        y = 1470 + i * 138
        d.ink(k, CAVEAT_BRUSH, 78, CHALK, 260, y, 'left', maxw=720)
        d.ink(v, CAVEAT_BRUSH, 92, yellow if i % 2 == 0 else pink, w - 260, y - 8, 'right', maxw=w - 560 - (d.last[2] - d.last[0]))
    paint(d, 'backpack', 330, 1370, 300, 'foot')
    paint(d, 'apple', 1490, 1370, 230, 'foot')
    d.save('sign', 'first-school-day', 76)


@design
def parts_of_speech():
    d = Board(POSTER, '#fdf3e3')
    ink = '#3a3d4a'
    kinds = (('Substantivul', 'numește ființe, lucruri, fenomene', 'copil, carte, ploaie'), ('Adjectivul', 'spune cum este', 'vesel, roșie, rece'), ('Verbul', 'arată ce face, ce este', 'aleargă, citește, sunt'), ('Pronumele', 'ține locul unui nume', 'eu, tu, ea, noi'), ('Numeralul', 'arată câte sunt sau al câtelea', 'doi, zece, al treilea'), ('Adverbul', 'spune unde, când, cum', 'aici, ieri, repede'))

    def page(a):
        for i in range(6):
            x, y = 110 + i % 2 * 782, 520 + i // 2 * 500
            panel(a, x, y, 752, 470, light(CRAYON[i], .7), 50)
            box(a, x + 40, y + 306, 672, 124, '#ffffff', 40)
            box(a, x + 40, y + 40, 20, 110, CRAYON[i], 10)
        panel(a, 110, 2050, 1534, 320, ink, 50)
    d.art('Cards', page, 0)
    d.ink('Părțile de vorbire', BALOO, 200, ink, GX, 120, maxw=1480)
    d.ink('cine, ce, cum și câți', HAND, 92, '#e0604f', GX, d.last[3] + 24)
    for i, (name, what, like) in enumerate(kinds):
        x, y = 110 + i % 2 * 782, 520 + i // 2 * 500
        d.ink(name, BALOO, 96, dark(CRAYON[i], .22), x + 90, y + 96, 'left', 'middle', maxw=610)
        d.ink(wrap(what, 26), GROT_TEXT, 46, ink, x + 44, y + 234, 'left', 'middle', spacing=.06, maxw=670)
        d.ink(like, HAND, 66, ink, x + 376, y + 368, v='middle', maxw=620)
    d.ink('Găsește-le pe toate:', GROT, 50, '#f2c65a', GX, 2100)
    d.ink('„Ieri, eu am văzut doi pisoi jucăuși.”', BALOO, 86, '#ffffff', GX, 2240, v='middle', maxw=1420)
    d.save('poster', 'parts-of-speech', 150)


@design
def sums_worksheet():
    d = Board(PAGE_A4, '#ffffff')
    ink, blue, coral = '#33405a', '#3f83c8', '#ee6b5f'
    sums = ((7, '+', 5), (9, '+', 8), (14, '−', 6), (6, '+', 7), (18, '−', 9), (12, '−', 4), (8, '+', 8), (15, '−', 7), (11, '+', 6))

    def page(a):
        for i in range(0, PW, 50):
            box(a, i, 0, 2, PH, '#e6eff8')
        for i in range(0, PH, 50):
            box(a, 0, i, PW, 2, '#e6eff8')
        box(a, 90, 90, PW - 180, 330, '#fff2c7', 50)
        for i in range(9):
            x, y = 90 + i % 3 * 501, 560 + i // 3 * 200
            box(a, x, y, 472, 170, '#ffffff', 36, blue, 5)
            box(a, x + 330, y + 30, 110, 110, '#eef5fc', 20, blue, 4)
        for k, y in enumerate((1260, 1670)):
            box(a, 90, y, PW - 180, 370, '#ffffff', 40, coral, 5)
            box(a, 1150, y + 232, 370, 100, '#fdeeea', 24, coral, 4)
        box(a, 90, 2080, PW - 180, 170, '#dff0dc', 50)
    d.art('Boxes', page, 0)
    d.ink('Adun și scad până la 20', BALOO, 110, ink, 150, 146, 'left', maxw=1060)
    field(d, 'Nume', 150, 356, 640, ink, ink)
    field(d, 'Data', 840, 356, 330, ink, ink)
    paint(d, 'calculator', 1390, 110, 210, name_='Calculator')
    d.ink('1. Calculează.', BALOO, 58, blue, 96, 470, 'left')
    for i, (p, o, q) in enumerate(sums):
        x, y = 90 + i % 3 * 501, 560 + i // 3 * 200
        d.ink('%d %s %d =' % (p, o, q), BALOO, 76, ink, x + 300, y + 86, 'right', 'middle')
    d.ink('2. Citește și rezolvă.', BALOO, 58, coral, 96, 1180, 'left')
    for k, (t, thing) in enumerate((('Ana are 8 mere. Primește încă 5 de la bunica. Câte mere are acum?', 'apple'), ('În autobuz sunt 16 copii. La prima stație coboară 7. Câți copii rămân?', 'school-bus'))):
        y = 1260 + k * 410
        paint(d, thing, 280, y + 185, 210 if k == 0 else 310, 'middle')
        d.ink(wrap(t, 38), GROT_TEXT, 48, ink, 480, y + 50, 'left', spacing=.14, maxw=1040)
        d.ink('Răspuns:', BALOO, 54, coral, 1120, y + 282, 'right', 'middle')
    d.ink('Cum a fost?   ușor   ○      așa și așa   ○      greu   ○', GROT, 50, '#3f6b3c', PX, 2165, v='middle', maxw=1380)
    d.save('document', 'sums-worksheet', 200)


@design
def parents_meeting():
    d = Board(POST, '#fff3d9')
    w, h = POST
    ink, blue, coral = '#2e3c57', '#2f6fb5', '#e8604f'

    def page(a):
        box(a, 0, 850, w, 500, blue)
        for i in range(9):
            disc(a, i * 135, 850, 78, '#fff3d9')
        box(a, 80, 940, w - 160, 250, '#ffffff', 40)
    d.art('Page', page, 0)
    d.ink('DRAGI PĂRINȚI,', GROT, 54, coral, w / 2, 90, letters=.16)
    d.ink('ne vedem\nla ședință!', BALOO, 200, ink, w / 2, 180, spacing=-.34, maxw=780)
    paint(d, 'school-house', w / 2, 880, 440, 'foot')
    d.ink('Joi, 21 octombrie, ora 18', BALOO, 76, ink, w / 2, 1020, v='middle', maxw=840)
    d.ink('sala 12, etajul 1  ·  clasa a II-a A', GROT_TEXT, 44, ink, w / 2, 1112, v='middle', maxw=840)
    d.ink('Scaunele sunt mici, dar durează doar o oră.', HAND, 56, '#ffffff', w / 2, 1266, v='middle', maxw=940)
    d.save('instagram-post', 'parents-meeting')


@design
def class_birthdays():
    d = Board(POSTER, '#fde6df')
    ink = '#4a3440'
    names = ('Ana 4\nRareș 19', 'Sofia 11', 'Luca 2\nMara 23', 'David 14\nEva 30', 'Ioan 8', 'Ilinca 17\nTudor 21', 'Matei 5', 'Carla 12\nVlad 28', 'Teodora 9\nNectarie 15', 'Dora 1\nPaul 27', 'Alex 6\nKevin 18', 'Crina 24')

    def page(a):
        bunting(a, -40, 30, GW + 40, 30, 90, 13, CRAYON, '#8a6f5c', 86, 6)
        for i in range(12):
            x, y = 110 + i % 3 * 522, 590 + i // 3 * 455
            c = CRAYON[(i * 2 + i // 3) % 6]
            panel(a, x, y + 60, 490, 370, '#ffffff', 40, drop='#efc9bf')
            box(a, x, y + 60, 490, 110, c, 40)
            box(a, x, y + 120, 490, 50, c)
            for k in range(3):
                u = x + 145 + k * 100
                box(a, u - 9, y + 6, 18, 60, '#fff3d0' if k % 2 else '#ffffff', 4, c, 3)
                a.path('M%d %dq-20 -26 0 -54q20 28 0 54Z' % (u, y + 2), '#f7b02c')
    d.art('Twelve cakes', page, 0)
    d.ink('Zilele noastre', BALOO, 200, ink, GX, 214, maxw=1400)
    d.ink('de naștere', HAND, 150, '#e0604f', GX, d.last[3] + 26)
    for i, (m, who) in enumerate(zip(MONTHS, names)):
        x, y = 110 + i % 3 * 522 + 245, 590 + i // 3 * 455
        d.ink(m.capitalize().replace('I', 'I', 1), BALOO, 66, '#ffffff', x, y + 114, v='middle')
        d.ink(who, HAND, 78, ink, x, y + 300, v='middle', spacing=.02, maxw=430)
    d.save('poster', 'class-birthdays', 150)


@design
def telling_time():
    d = Board(POSTER, '#d8eef0')
    ink, coral, teal = '#274249', '#ee6b5f', '#2b8a93'
    small = ((3, 0, 'ora 3 fix', '3:00'), (4, 15, 'patru și un sfert', '4:15'), (6, 30, 'șase și jumătate', '6:30'), (8, 45, 'nouă fără un sfert', '8:45'))

    def clock(a, x, y, r, hour, minute, rim, ticks=True):
        disc(a, x + r * .03, y + r * .06, r * 1.1, '#b5d6da')
        disc(a, x, y, r * 1.1, rim)
        disc(a, x, y, r, '#fffdf6')
        if ticks:
            for i in range(60):
                p = .94 if i % 5 else .9
                stroke(a, [polar(x, y, i * 6, r * p), polar(x, y, i * 6, r * .98)], ink, r * (.02 if i % 5 == 0 else .009), soft=False)
        stroke(a, [(x, y), polar(x, y, (hour % 12 + minute / 60) * 30 - 90, r * .46)], coral, r * .07, soft=False)
        stroke(a, [(x, y), polar(x, y, minute * 6 - 90, r * .6)], teal, r * .05, soft=False)
        disc(a, x, y, r * .07, ink)

    def page(a):
        clock(a, GX, 1005, 510, 10, 10, '#f7c548')
        for i, (hh, mm, _, _) in enumerate(small):
            x = 300 + i * 385
            panel(a, x - 180, 1730, 360, 620, '#ffffff', 44, drop='#b5d6da')
            clock(a, x, 1920, 132, hh, mm, CRAYON[i + 1])
    d.art('Clocks', page, 0)
    d.ink('Cât este ceasul?', BALOO, 220, ink, GX, 110, maxw=1480)
    for i in range(1, 13):
        x, y = polar(GX, 1005, i * 30 - 90, 380)
        d.ink(str(i), BALOO, 110, ink, x, y, v='middle')
        x, y = polar(GX, 1005, i * 30 - 90, 640)
        d.ink(str(i * 5 % 60).zfill(2), GROT_TEXT, 52, teal, x, y, v='middle')
    d.ink('acul mic\narată ora', HAND, 84, coral, 240, 500, v='middle')
    d.ink('acul mare\narată minutele', HAND, 84, teal, GW - 250, 500, v='middle')
    for i, (_, _, words, digits) in enumerate(small):
        x = 300 + i * 385
        d.ink(digits, BALOO, 100, ink, x, 2140, v='middle')
        d.ink(wrap(words, 11), GROT_TEXT, 44, ink, x, 2250, v='middle', spacing=.06, maxw=320)
    d.save('poster', 'telling-time', 150)


# ---- classes 5 to 8 ----

@design
def write_it_right():
    d = Board(POSTER, '#fff6e6')
    ink, red, blue = '#26262e', '#e5432f', '#2456c7'
    rows = (('sau', 'ceai sau lapte', 's-au', 'ei s-au jucat'), ('ia', 'ea ia cartea', 'i-a', 'i-a dat un măr'), ('la', 'merg la școală', 'l-a', 'l-a văzut ieri'), ('mai', 'mai vreau', 'm-ai', 'm-ai ajutat mult'), ('va', 'mâine va ploua', 'v-a', 'v-a spus deja'), ('nea', 'nea Ion', 'ne-a', 'ne-a plăcut filmul'))

    def page(a):
        box(a, 0, 0, GW, 560, red)
        for i in range(6):
            y = 620 + i * 262
            box(a, 110, y, 752, 236, '#ffffff', 20, ink, 6)
            box(a, 892, y, 752, 236, '#fbe4a8', 20, ink, 6)
    d.art('Rows', page, 0)
    d.ink('Cu sau\nfără cratimă?', GROT, 230, '#fff6e6', 110, 70, 'left', spacing=-.16, maxw=1090)
    paint(d, 'spiral-notebook', 1470, 300, 340, 'middle')
    for i, (p, pl, q, ql) in enumerate(rows):
        y = 738 + i * 262
        for x, word, like, c in ((110, p, pl, blue), (892, q, ql, red)):
            d.ink(word, GROT, 120, c, x + 44, y, 'left', 'middle', maxw=300)
            d.ink(wrap(like, 13), GROT_TEXT, 48, ink, x + 385, y, 'left', 'middle', spacing=.04, maxw=340)
    d.ink('Truc: dacă poți spune și la alt timp, „se vor juca”, atunci scrii cu cratimă: s-au jucat.', GROT_TEXT, 46, ink, GX, 2290, v='middle', maxw=1534)
    d.save('poster', 'write-it-right', 150)


@design
def solar_system():
    d = Board(POSTER, '#0d1230')
    pale, gold = '#f4f0e2', '#ffcf5a'
    planets = (('Mercur', 'cea mai mică', 34, '#b7a99a'), ('Venus', 'cea mai fierbinte', 56, '#e8c27a'), ('Pământ', 'casa noastră', 60, '#4f9bd6'), ('Marte', 'planeta roșie', 44, '#d9603f'), ('Jupiter', 'cea mai mare', 148, '#d9a877'), ('Saturn', 'cu inele largi', 120, '#e6cf9a'), ('Uranus', 'stă culcată pe o parte', 86, '#9fdbe0'), ('Neptun', 'vânturi uriașe', 82, '#4a6fd8'))

    def page(a):
        box(a, 0, 0, GW, GH, gradient(a, ('#0a0e26', '#1b1f52', '#2a1c4a'), 80))
        for _ in range(240):
            disc(a, a.r.uniform(0, GW), a.r.uniform(0, GH), a.r.uniform(1.5, 4.5), '#ffffff', opacity=a.r.uniform(.25, .9))
        glow(a, 0, 1400, 900, '#ffb02e', .7)
        disc(a, -260, 1400, 560, gradient(a, ('#fff0a8', '#ffb52e', '#f0762a'), 0, (-260, 1000, 560, 800)))
        for i, (_, _, r, c) in enumerate(planets):
            x, y = 620 + (i % 2) * 470 + (40 if i > 3 else 0), 560 + i * 232
            a.path('M0 %dQ%d %d %d %d' % (1400 + (y - 1400) * .5, x * .6, y - (1400 - y) * .06, GW, y + (y - 1400) * .12), 'none', '#8f95d8', 2.5, .3)
            if i == 5:
                for rr, o in ((1.95, .5), (1.7, .9), (1.45, .6)):
                    a.group(lambda rr=rr, o=o: a.path(ring_path(0, 0, r * rr, r * rr * .3), 'none', '#f2dfb4', 12, o), 'translate(%d %d) rotate(-16)' % (x, y))
            disc(a, x, y, r, c)
            def skin(i=i, x=x, y=y, r=r, c=c):
                if i == 2:
                    for u, v, s in ((-.4, -.3, .42), (.3, .2, .5), (-.1, .7, .3)):
                        a.path(smooth([polar(x + u * r, y + v * r, k * 51, r * s * a.r.uniform(.7, 1.1)) for k in range(7)], True), '#6fb36a')
                elif i in (4, 5, 7):
                    for k in range(-3, 4):
                        box(a, x - r, y + k * r * .28 - r * .05, 2 * r, r * .12, (light(c, .3), dark(c, .2))[k % 2], opacity=.7)
                    if i == 4:
                        disc(a, x + r * .36, y + r * .34, r * .22, '#c8553a', ry=r * .13)
                elif i in (0, 3):
                    for u, v, s in ((-.3, -.2, .2), (.3, .3, .16), (.2, -.5, .12)):
                        disc(a, x + u * r, y + v * r, r * s, dark(c, .2))
                a.path('M%.1f %.1fa%.1f %.1f 0 0 1 0 %.1fa%.1f %.1f 0 0 0 0 -%.1fZ' % (x + r * .2, y - r, r, r, 2 * r, r * 1.5, r * 1.3, 2 * r), '#000000', opacity=.22)
            clipped(a, ring_path(x, y, r), skin)
            if i == 5:
                def front():
                    a.group(lambda: a.path('M%.1f 0A%.1f %.1f 0 0 0 %.1f 0' % (-r * 1.7, r * 1.7, r * .51, r * 1.7), 'none', '#f2dfb4', 14), 'translate(%d %d) rotate(-16)' % (x, y))
                front()
    d.art('Planets', page, 0, seed=9)
    d.ink('Sistemul solar', GROT, 200, pale, 110, 110, 'left', maxw=1530)
    d.ink('opt planete și o stea', HAND, 100, gold, 116, d.last[3] + 24, 'left')
    for i, (name, what, r, _) in enumerate(planets):
        x, y = 620 + (i % 2) * 470 + (40 if i > 3 else 0), 560 + i * 232
        gap = r * (2.0 if i == 5 else 1) + 34
        d.ink(name, GROT, 66, pale, x + gap, y - 26, 'left', 'middle')
        d.ink(what, GROT_TEXT, 38, '#b9bce8', x + gap, y + 34, 'left', 'middle', maxw=GW - x - gap - 40)
    d.ink('Soarele', GROT, 66, '#7a3510', 40, 1400, 'left', 'middle', maxw=230)
    d.save('poster', 'solar-system', 150)


@design
def water_cycle():
    d = Board(BIG_SIGN, '#cfe9f5')
    w, h = BIG_SIGN
    ink, blue = '#1f4257', '#2577b8'

    def page(a):
        box(a, 0, 0, w, h, gradient(a, ('#a9d8f0', '#e3f4f8'), 90))
        for k in range(16):
            stroke(a, [polar(300, 420, k * 22.5, 176), polar(300, 420, k * 22.5, 232)], '#f9c23c', 18)
        disc(a, 300, 420, 150, '#fbcf4a')
        peaks(a, [(1640, 700, 280), (2250, 760, 300), (1960, 520, 330)], 1300, '#8fa4b8', '#ffffff', '#7b91a6')
        a.path('M1120 1700C1180 1300 1500 1160 1800 1120S2300 1080 2440 1060V1740H1100Z', '#9cc77c')
        a.path('M1100 1740C1180 1480 1480 1360 1800 1300S2300 1270 2440 1250V1740Z', '#7fb162')
        a.path('M1950 1070C1900 1180 2040 1240 1900 1320S1600 1380 1500 1480S1300 1540 1180 1560L1180 1640C1380 1620 1560 1600 1620 1500S1980 1420 2020 1320S1990 1180 2010 1070Z', '#4fa3d8')
        a.path('M0 1330C200 1290 380 1360 620 1330S1020 1290 1230 1420C1290 1500 1200 1620 1180 1740H0Z', '#3f95cf')
        for i in range(4):
            a.path('M%d %dq60 -30 120 0t120 0' % (120 + i * 210, 1440 + (i % 2) * 90), 'none', '#a9d8f0', 9)
        for x, y, s, c in ((1000, 400, 260, '#ffffff'), (1560, 400, 290, '#dfe9f0')):
            cloud(a, x, y, s, c)
        for k in range(12):
            stroke(a, [(1400 + k * 32, 500 + (k % 3) * 46), (1384 + k * 32, 552 + (k % 3) * 46)], blue, 11)
        for k in range(3):
            arrow(a, [(560 + k * 130, 1240), (530 + k * 130, 1080), (590 + k * 130, 980), (560 + k * 130, 850)], '#ffffff', 16)
        for x, y in ((1330, 1340), (1420, 1290), (2240, 1200), (2330, 1230)):
            fir(a, x, y, 90, '#4f8a58')
    d.art('Landscape', page, 0)
    d.ink('Circuitul apei în natură', GROT, 130, ink, w / 2, 50, maxw=1700)
    for i, (x, y, t, s) in enumerate(((520, 720, 'Evaporarea', 'soarele încălzește apa'), (1000, 560, 'Condensarea', 'vaporii devin nori'), (2090, 330, 'Precipitațiile', 'plouă sau ninge'), (1960, 1520, 'Scurgerea', 'apa ajunge din nou în mare'))):
        d.ink('%d. %s' % (i + 1, t), GROT, 74, ink if i != 3 else '#ffffff', x, y, v='middle', maxw=620)
        d.ink(s, GROT_TEXT, 46, ink if i != 3 else '#ffffff', x, y + 66, v='middle', maxw=620)
    d.ink('marea', HAND, 110, '#ffffff', 560, 1620, v='middle')
    d.save('sign', 'water-cycle', 76)


@design
def fractions_poster():
    d = Board(POSTER, '#fbe3cf')
    ink, red, crust = '#4a2c22', '#d9482f', '#d9974a'
    parts = ((1, 2, 'o jumătate'), (1, 3, 'o treime'), (1, 4, 'un sfert'), (3, 4, 'trei sferturi'), (2, 3, 'două treimi'), (5, 8, 'cinci optimi'))

    def pizza(a, x, y, r, n, m):
        disc(a, x, y, r * 1.08, '#fff7ea', '#e3c8a6', 5)
        for k in range(m):
            t0, t1 = -90 + k * 360 / m, -90 + (k + 1) * 360 / m
            mid = (t0 + t1) / 2
            u, v = polar(x, y, mid, r * .05)
            if k < n:
                for rr, c in ((1, crust), (.88, '#f6c453')):
                    p0, p1 = polar(u, v, t0 + 1, r * .93 * rr), polar(u, v, t1 - 1, r * .93 * rr)
                    a.path('M%.1f %.1fL%.1f %.1fA%.1f %.1f 0 %d 1 %.1f %.1fZ' % (u, v, *p0, r * .93 * rr, r * .93 * rr, 1 if 360 / m > 180 else 0, *p1), c)
                for j in range(max(1, 8 // m)):
                    q = polar(u, v, t0 + (j + .5) * (t1 - t0) / max(1, 8 // m), r * .58)
                    disc(a, *q, r * .1, red)
                    disc(a, q[0] - r * .03, q[1] - r * .03, r * .03, '#ee8a6a')
                q = polar(u, v, mid, r * .3)
                a.leaf(*q, mid + 40, r * .18, '#5a9e4b', width=.6)
            else:
                p0, p1 = polar(u, v, t0 + 1, r * .93), polar(u, v, t1 - 1, r * .93)
                a.path('M%.1f %.1fL%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1fZ' % (u, v, *p0, r * .93, r * .93, *p1), 'none', '#d9bd98', 5, dash='14 14')

    def page(a):
        for i in range(0, GW, 100):
            for j in range(0, 480, 100):
                if (i + j) // 100 % 2:
                    box(a, i, j, 100, 100, '#f4cdb0')
        box(a, 0, 480, GW, 8, red)
        for i, (n, m, _) in enumerate(parts):
            x, y = 110 + i % 2 * 782, 560 + i // 2 * 560
            panel(a, x, y, 752, 530, '#ffffff', 44, drop='#eccbb0')
            pizza(a, x + 262, y + 265, 200, n, m)
            box(a, x + 535, y + 196, 150, 12, ink, 6)
    d.art('Pizza', page, 0)
    d.ink('Fracții cu poftă', BALOO, 230, red, GX, 120, maxw=1480)
    d.ink('numărătorul: câte felii mănânci  ·  numitorul: în câte felii ai tăiat', GROT_TEXT, 44, ink, GX, 400, v='middle', maxw=1480)
    for i, (n, m, t) in enumerate(parts):
        x, y = 110 + i % 2 * 782 + 610, 560 + i // 2 * 560
        d.ink(str(n), BALOO, 130, red, x, y + 122, v='middle')
        d.ink(str(m), BALOO, 130, ink, x, y + 284, v='middle')
        d.ink(t.replace(' ', '\n', 1), HAND, 62, ink, x, y + 430, v='middle', spacing=-.1, maxw=240)
    d.ink('Dacă tai în mai multe felii, fiecare felie e mai mică!', HAND, 76, ink, GX, 2330, v='middle', maxw=1500)
    d.save('poster', 'fractions-poster', 150)


@design
def book_report():
    d = Board(PAGE_A4, '#fffdf8')
    ink, plum, line = '#3a3142', '#6f4a8e', '#cbbfd6'

    def page(a):
        box(a, 0, 0, 90, PH, plum)
        for i in range(12):
            disc(a, 45, 130 + i * 190, 18, '#fffdf8')
        for x, y, w, h in ((160, 620, 680, 560), (880, 620, 680, 560), (160, 1260, 1400, 420), (160, 1760, 820, 440), (1020, 1760, 540, 440)):
            box(a, x, y, w, h, '#f7f2fb', 26, line, 4)
        for x, y, w, n in ((200, 800, 600, 5), (920, 800, 600, 5), (200, 1430, 1320, 4), (200, 1930, 740, 4)):
            for k in range(n):
                box(a, x, y + k * 70, w, 3, line)
        for k in range(5):
            a.path(star_path(1108 + k * 92, 1960, 42, .5), '#ffffff', '#e0a92e', 6)
    d.art('Boxes', page, 0)
    d.ink('Fișă de lectură', GLOOCK, 140, ink, 160, 110, 'left')
    paint(d, 'books-purple', 1390, 130, 310)
    field(d, 'Titlul', 160, 380, 1400, ink, ink, GARAMOND, 54)
    field(d, 'Autorul', 160, 470, 840, ink, ink, GARAMOND, 54)
    field(d, 'Genul', 1040, 470, 520, ink, ink, GARAMOND, 54)
    field(d, 'Elevul', 160, 560, 840, ink, ink, GARAMOND, 54)
    field(d, 'Clasa', 1040, 560, 520, ink, ink, GARAMOND, 54)
    for x, y, t, s in ((200, 648, 'Personajele', 'cine sunt și cum sunt'), (920, 648, 'Locul și timpul', 'unde și când se întâmplă'), (200, 1288, 'Pe scurt', 'începutul, problema, finalul'), (200, 1788, 'Un citat care mi-a rămas în minte', 'și pagina')):
        d.ink(t, GLOOCK, 50, plum, x, y, 'left', maxw=740)
        d.ink(s, GARAMOND_IT, 38, ink, x, d.last[3] + 12, 'left')
    d.ink('Câte stele?', GLOOCK, 50, plum, 1290, 1788)
    d.ink('O recomand cuiva căruia\nîi place...', GARAMOND_IT, 40, ink, 1290, 2040, spacing=.04, maxw=470)
    d.save('document', 'book-report', 200)


@design
def stop_bullying():
    d = Board(POSTER, '#ffd23f')
    ink, red, white = '#1d1d26', '#ef4b3c', '#ffffff'

    def page(a):
        a.path('M150 180H1604a70 70 0 0 1 70 70V1260a70 70 0 0 1 -70 70H760L470 1590L520 1330H150a70 70 0 0 1 -70 -70V250a70 70 0 0 1 70 -70Z', red)
        for i, (x, skin, hair, shirt) in enumerate(((330, '#f3cdb2', '#5a3524', '#2f86b5'), (690, '#c98d66', '#211a1c', '#ffffff'), (1060, '#f6d6bf', '#d9973f', '#3f9a6b'), (1430, '#e0a67c', '#3a2a28', '#8f5fc0'))):
            y = 1930 + (i % 2) * 34
            if i in (0, 2):
                disc(a, x, y + 60, 166, hair, ry=210)
            a.path('M%d 2480C%d 2260 %d 2170 %d 2160S%d 2260 %d 2480Z' % (x - 250, x - 240, x - 150, x, x + 240, x + 250), shirt)
            box(a, x - 48, y + 90, 96, 150, dark(skin, .1), 40)
            disc(a, x, y, 138, skin, ry=154)
            a.path('M%d %dC%d %d %d %d %d %dC%d %d %d %d %d %dZ' % (x - 146, y - 10, x - 170, y - 210, x + 170, y - 210, x + 146, y - 10, x + 90, y - 96, x - 60, y - 84, x - 146, y - 10), hair)
            for k in (-1, 1):
                disc(a, x + k * 52, y + 10, 11, ink)
            a.path('M%d %dq36 34 72 0' % (x - 36, y + 66), 'none', ink, 9)
    d.art('Speech and friends', page, 0)
    d.ink('NU RÂDEM', ANTON, 330, white, 170, 260, 'left', maxw=1420)
    d.ink('DE NIMENI.', ANTON, 330, white, 170, d.last[3] + 50, 'left', maxw=1420)
    d.ink('Râdem împreună.', GROT, 130, ink, 170, d.last[3] + 60, 'left', maxw=1420)
    d.ink('Ai văzut? Ai pățit?\nSpune unui adult.', GROT, 84, ink, 820, 1500, 'left', 'middle', spacing=-.02, maxw=820)
    d.ink('Cabinetul de consiliere, etajul 2, în fiecare zi de la 10 la 14', GROT_TEXT, 50, ink, GX, 1710, v='middle', maxw=1560)
    d.save('poster', 'stop-bullying', 150)


@design
def romania_timeline():
    d = Board(BIG_SIGN, '#f4e9d2')
    w, h = BIG_SIGN
    ink, red, gold, blue = '#3a2c22', '#9e2f2a', '#c08a2e', '#2f4f7f'
    rows = (('106', 'Dacia devine\nprovincie romană'), ('1330', 'Bătălia de\nla Posada'), ('1475', 'Ștefan cel Mare\nînvinge la Vaslui'), ('1600', 'Mihai Viteazul\nunește cele trei țări'), ('1859', 'Unirea\nPrincipatelor'), ('1877', 'Independența'), ('1918', 'Marea Unire'), ('1989', 'Revoluția'), ('2007', 'Intrăm în Uniunea\nEuropeană'))

    def page(a):
        box(a, 50, 50, w - 100, h - 100, 'none', 20, gold, 6)
        box(a, 72, 72, w - 144, h - 144, 'none', 12, gold, 2)
        box(a, 130, 1006, w - 260, 18, ink, 9)
        for i in range(9):
            x = 300 + i * 225
            up = i % 2 == 0
            box(a, x - 3, 760 if up else 1020, 6, 250, (red, blue, gold)[i % 3])
            disc(a, x, 1015, 30, (red, blue, gold)[i % 3], '#f4e9d2', 8)
            box(a, x - 212, 470 if up else 1260, 424, 290, '#fffaf0', 24, (red, blue, gold)[i % 3], 5)
    spread(d, 'old-parchment-wide', 45)
    d.art('Line', page, 0)
    d.ink('Istoria României, pe scurt', GLOOCK, 150, ink, w / 2, 130, maxw=1900)
    d.ink('nouă clipe de ținut minte', GARAMOND_IT, 84, red, w / 2, d.last[3] + 24)
    for i, (year, what) in enumerate(rows):
        x, y = 300 + i * 225, (470 if i % 2 == 0 else 1260)
        d.ink(year, GLOOCK, 100, (red, blue, gold)[i % 3], x, y + 82, v='middle')
        d.ink(what, GARAMOND, 50, ink, x, y + 200, v='middle', spacing=.02, maxw=392)
    d.save('sign', 'romania-timeline', 76)


@design
def lab_rules():
    d = Board(POSTER, '#e7f6f1')
    ink, green, yellow = '#16403c', '#14907c', '#ffcf3f'
    rules = ('Port halat și ochelari de protecție.', 'Nu gust și nu miros direct substanțele.', 'Citesc eticheta de două ori.', 'Părul lung stă prins.', 'Dacă vărs ceva, spun imediat.', 'La final, strâng și mă spăl pe mâini.')

    def page(a):
        box(a, 0, 0, GW, 860, green)
        for _ in range(34):
            x, y, r = a.r.uniform(0, GW), a.r.uniform(0, 840), a.r.uniform(10, 50)
            disc(a, x, y, r, 'none', '#ffffff', 4, opacity=.28)
        a.path('M0 800C300 740 500 900 877 840S1500 760 1754 840V900H0Z', '#e7f6f1')
        for i in range(6):
            y = 960 + i * 226
            panel(a, 110, y, GW - 220, 196, '#ffffff', 98)
            disc(a, 208, y + 98, 98, yellow)
    d.art('Page', page, 0)
    d.ink('Reguli în\nlaborator', GROT, 250, '#ffffff', 120, 130, 'left', spacing=-.14, maxw=980)
    paint(d, 'laboratory-glass', 1390, 800, 560, 'foot')
    for i, t in enumerate(rules):
        y = 1058 + i * 226
        d.ink(str(i + 1), GROT, 110, ink, 208, y, v='middle')
        d.ink(t, GROT_TEXT, 62, ink, 360, y, 'left', 'middle', maxw=1210)
    d.ink('Chimia e frumoasă cu toate degetele la locul lor.', HAND, 76, green, GX, 2370, v='middle', maxw=1500)
    d.save('poster', 'lab-rules', 150)


# ---- classes 9 to 12 ----

@design
def exam_countdown():
    d = Board(PAGE_A4, '#f5f2ea')
    ink, orange, line = '#1f2430', '#f0582e', '#c9c3b4'
    w = [430, 250, 250, 250, 294]
    subjects = (('Româna', ('Eseuri: basmul, nuvela', 'Romanul, poezia', 'Comparații, comentarii')), ('Matematica', ('Funcții, logaritmi', 'Derivate, integrale', 'Matrice, geometrie')), ('La alegere', ('Capitolul 1', 'Capitolul 2', 'Capitolul 3')))

    def page(a):
        box(a, 0, 0, PW, 560, ink)
        box(a, 90, 560 - 90, 560, 180, orange, 20)
        table(a, 90, 740, w, 9, 112, line, '#1f2430', 92, stripe='#fbf9f3', r=16)
        for j in range(9):
            for k in range(3):
                tick(a, 90 + 430 + 125 + k * 250 - 24, 832 + j * 112 + 32, 48, ink)
        for i in range(12):
            box(a, 90 + i * 123.4, 1990, 104, 104, '#ffffff', 16, ink, 4)
    d.art('Plan', page, 0)
    d.ink('Planul meu\npentru BAC', GROT, 190, '#f5f2ea', 90, 84, 'left', spacing=-.14, maxw=1050)
    paint(d, 'alarm-clock', 1370, 110, 330)
    d.ink('mai sunt 90 de zile', GROT, 54, '#ffffff', 370, 560, v='middle', maxw=500)
    d.ink('Calm. Un capitol pe zi.', HAND, 70, ink, 1560, 640, 'right', 'middle')
    heads(d, 90, 740, w, 92, ('Ce învăț', 'am citit', 'am exersat', 'am repetat', 'data'), GROT, 40, '#f5f2ea')
    for i, (name, parts) in enumerate(subjects):
        for k, p in enumerate(parts):
            y = 888 + (i * 3 + k) * 112
            d.ink(name, GROT, 30, orange, 116, y - 24, 'left', 'middle')
            d.ink(p, GROT_TEXT, 36, ink, 116, y + 18, 'left', 'middle', maxw=385)
    d.ink('Variante rezolvate', GROT, 54, ink, 90, 1905, 'left')
    for i in range(12):
        d.ink(str(i + 1), GROT_TEXT, 44, '#9a9484', 142 + i * 123.4, 2042, v='middle')
    d.ink('Apă, somn, o plimbare. Și astea se pun în plan.', GROT_TEXT, 44, ink, 90, 2190, 'left', maxw=1400)
    d.save('document', 'exam-countdown', 200)


@design
def geometry_formulas():
    d = Board(POSTER, '#20343c')
    yellow, coral, mint = '#ffd86b', '#f79a86', '#8fe0c4'
    items = (('Pătrat', 'P = 4l', 'A = l²'), ('Dreptunghi', 'P = 2(L + l)', 'A = L · l'), ('Triunghi', 'P = a + b + c', 'A = b · h / 2'), ('Paralelogram', 'P = 2(a + b)', 'A = b · h'), ('Trapez', 'P = B + b + c + d', 'A = (B + b) · h / 2'), ('Cerc', 'L = 2πr', 'A = πr²'))
    d.art('Blackboard', lambda a: chalk(a, GW, GH, '#2d4a52', '#8a5f3f', 44), 0)

    def forms(a):
        for i in range(6):
            x, y, c = 470 + i % 2 * 814, 660 + i // 2 * 510, (yellow, coral, mint)[i % 3]
            p = {0: [(-120, -120), (120, -120), (120, 120), (-120, 120)], 1: [(-190, -110), (190, -110), (190, 110), (-190, 110)], 2: [(-180, 120), (60, -130), (190, 120)], 3: [(-110, -110), (210, -110), (110, 110), (-210, 110)], 4: [(-90, -110), (100, -110), (200, 110), (-200, 110)]}.get(i)
            if p:
                poly(a, [(x + u, y + v) for u, v in p], c, c, 9, .16)
                stroke(a, [(x + u, y + v) for u, v in p + p[:1]], c, 9, soft=False)
            else:
                disc(a, x, y, 126, c, opacity=.16)
                disc(a, x, y, 126, 'none', c, 9)
                stroke(a, [(x, y), (x + 126, y)], CHALK, 7, soft=False)
                disc(a, x, y, 9, CHALK)
            if i in (2, 3, 4):
                u = {2: 60, 3: -110, 4: -90}[i]
                stroke(a, [(x + u, y - 110 - (20 if i == 2 else 0)), (x + u, y + 115)], CHALK, 6, .9, '16 14', False)
                box(a, x + u, y + 88, 26, 26, 'none', 0, CHALK, 4)
        stroke(a, [(877, 540), (877, 2000)], CHALK, 4, .35, '4 22', False)
    d.art('Shapes', forms, 1.5)
    d.ink('Arii și perimetre', CAVEAT_BRUSH, 250, CHALK, GX, 130, maxw=1480)
    for i, (name, p, q) in enumerate(items):
        x, y, c = 470 + i % 2 * 814, 660 + i // 2 * 510, (yellow, coral, mint)[i % 3]
        d.ink(name, CAVEAT_BRUSH, 78, c, x, y - 186, v='middle')
        d.ink(p + '\n' + q, CAVEAT_BRUSH, 58, CHALK, x, y + 200, v='middle', spacing=-.12, maxw=700)
        for u, v, t in {0: ((0, 86, 'l'),), 1: ((0, 78, 'L'), (160, 0, 'l')), 2: ((20, 88, 'b'), (34, 10, 'h')), 3: ((40, 78, 'b'), (-78, -10, 'h')), 4: ((60, 78, 'B'), (20, -78, 'b'), (-58, 0, 'h')), 5: ((64, -34, 'r'),)}[i]:
            d.ink(t, CAVEAT_BRUSH, 54, CHALK, x + u, y + v, v='middle')
    d.ink('Teorema lui Pitagora:  a² = b² + c²', CAVEAT_BRUSH, 120, yellow, GX, 2160, v='middle', maxw=1400)
    d.ink('a e ipotenuza, adică latura cea mai lungă', CAVEAT_BRUSH, 66, CHALK, GX, 2280, v='middle')
    d.save('poster', 'geometry-formulas', 150)


@design
def essay_in_five():
    d = Board(PAGE_A4, '#f4f1ea')
    ink, tones = '#22304a', ('#e5533d', '#f0922e', '#e3b62c', '#3f9a78', '#3f6fc0')
    steps = (('Cârligul', 'Prima frază. O întrebare, o imagine, un fapt care te oprește din citit.'), ('Teza', 'Spune limpede ce crezi. Dacă nu încape într-o frază, mai gândește-te.'), ('Argumentele', 'Două sunt destule, dacă sunt bune. Fiecare are paragraful lui.'), ('Dovezile', 'Citate, scene, exemple. Nu povesti cartea, arată de ce contează.'), ('Încheierea', 'Nu repeta. Deschide o fereastră: ce se schimbă dacă ai dreptate?'))

    def page(a):
        for i, c in enumerate(tones):
            y = 560 + i * 318
            poly(a, [(90, y), (400, y), (460, y + 145), (400, y + 290), (90, y + 290)], c)
            box(a, 430, y, PW - 520, 290, '#ffffff', 20, opacity=.9)
            poly(a, [(90, y), (400, y), (460, y + 145), (400, y + 290), (90, y + 290)], c)
    d.art('Steps', page, 0)
    d.ink('Eseul\nîn cinci pași', GROT, 180, ink, 90, 90, 'left', spacing=-.16, maxw=1000)
    paint(d, 'quill-and-ink', 1400, 70, 300)
    for i, (name, what) in enumerate(steps):
        y = 560 + i * 318
        d.ink(str(i + 1), GROT, 210, '#ffffff', 250, y + 145, v='middle')
        d.ink(name, GROT, 74, dark(tones[i], .1), 520, y + 44, 'left')
        d.ink(wrap(what, 42), GROT_TEXT, 46, ink, 520, y + 136, 'left', spacing=.1, maxw=980)
    d.ink('La sfârșit, citește cu voce tare. Urechea găsește greșelile.', GROT_TEXT, 42, ink, PX, 2240, v='middle', maxw=1460)
    d.save('document', 'essay-in-five', 200)


@design
def career_day():
    d = Board(POSTER, '#2340d8')
    white, lime, pink = '#ffffff', '#d7ff4a', '#ff8fc0'

    def page(a):
        for i in range(7):
            x = 92 + i * 228
            high = 260 + i * 150
            box(a, x, 2080 - high, 202, high, (lime, pink, '#7cc4ff')[i % 3], 24)
        box(a, 0, 2080, GW, 400, '#16288f')
    d.art('Steps up', page, 0)
    d.ink('Ziua\ncarierei', GROT, 430, white, 100, 120, 'left', spacing=-.18, maxw=1260)
    d.ink('Ce te faci când ieși din liceu?', GROT, 74, lime, 110, d.last[3] + 50, 'left', maxw=1000)
    for i, (thing, size) in enumerate((('apple', 130), ('chef-hat', 180), ('drafting-compass', 130), ('stethoscope', 170), ('microscope', 150), ('laptop', 210), ('graduation-cap', 230))):
        paint(d, thing, 193 + i * 228 if i < 6 else 1550, 1826 - i * 150, size, 'foot')
    d.ink('Marți, 9 martie, de la 10:00, în sala de sport', GROT, 66, white, GX, 2150, maxw=1540)
    d.ink('20 de oameni, 20 de meserii, zero discursuri plictisitoare', GROT_TEXT, 54, pink, GX, 2244, maxw=1540)
    d.ink('Liceul „Orizont”  ·  clasele a XI-a și a XII-a', GROT_TEXT, 46, white, GX, 2344, maxw=1540)
    d.save('poster', 'career-day', 150)


@design
def freshers_ball():
    d = Board(POSTER, '#1a0b2e')
    pink, cyan, white = '#ff4fa3', '#5fe6ff', '#fff3fb'

    def page(a):
        box(a, 0, 0, GW, GH, gradient(a, ('#12061f', '#3a1060', '#7a1f78'), 90))
        for x, t, c in ((200, 62, pink), (520, 78, cyan), (1240, 102, pink), (1560, 118, cyan)):
            p, q = polar(x, -40, t - 7, 2300), polar(x, -40, t + 7, 2300)
            poly(a, [(x, -40), p, q], c, opacity=.15)
        box(a, GX - 4, 0, 8, 260, '#b9b6d8')
        mirror_ball(a, GX, 540, 300)
        for _ in range(60):
            twinkle(a, a.r.uniform(40, GW - 40), a.r.uniform(60, 1700), a.r.uniform(8, 30), a.r.choice((pink, cyan, white)))
        for i in range(13):
            x, hh = i * 146, a.r.uniform(200, 330)
            disc(a, x, GH - hh, 78, '#12061f')
            box(a, x - 104, GH - hh + 60, 208, 400, '#12061f', 90)
            if i % 2:
                stroke(a, [(x - 80, GH - hh + 120), (x - 130, GH - hh - 60), (x - 96, GH - hh - 190)], '#12061f', 42)
                stroke(a, [(x + 80, GH - hh + 120), (x + 124, GH - hh - 40), (x + 104, GH - hh - 200)], '#12061f', 42)
    d.art('Dance floor', page, 0, seed=7)
    d.ink('Balul', SURF, 330, white, GX, 880, shadow=(0, 0, pink, 24, 1.0))
    d.ink('bobocilor', SURF, 330, white, GX, d.last[3] + 20, maxw=1420, shadow=(0, 0, pink, 24, 1.0))
    y = d.last[3] + 70
    d.ink('VINERI, 29 OCTOMBRIE, ORA 19', GROT, 80, cyan, GX, y, maxw=1400, letters=.04)
    d.ink('Casa de Cultură a Studenților  ·  DJ din clasa a XII-a', GROT_TEXT, 54, white, GX, y + 116, maxw=1400)
    d.ink('Bilete la pauza mare, lângă cancelarie', GROT_TEXT, 54, pink, GX, y + 204, maxw=1400)
    d.save('poster', 'freshers-ball', 150)


@design
def graduation_ceremony():
    d = Board(CARD, '#14284a')
    w, h = CARD
    gold, pale = '#dfb765', '#f7efdc'

    def page(a):
        box(a, 0, 0, w, h, gradient(a, ('#0f2040', '#1f3a68'), 90))
        for i in range(36):
            t = i * 10
            if not 50 < t < 130:
                stroke(a, [polar(w / 2, 560, t, 380), polar(w / 2, 560, t, 470 + 30 * (i % 2))], gold, 4, .5, soft=False)
        frame_of(a, 60, 60, w - 120, h - 120, gold, 5)
        frame_of(a, 82, 82, w - 164, h - 164, gold, 2)
        scattered(a, 46, (200, 740, 1100, 1240), lambda x, y, k: a.path(star_path(x, y, a.r.uniform(8, 20)), gold, opacity=.7) if 110 < x < w - 110 and 110 < y < h - 110 else None)
    d.art('Night', page, 0)
    paint(d, 'graduation-cap', w / 2, 560, 620, 'middle')
    d.ink('PROMOȚIA 2027', SANS, 66, gold, w / 2, 930, letters=.34)
    d.ink('Cursul festiv', VIBES, 250, pale, w / 2, 1040, maxw=1200)
    d.ink('Doisprezece ani de sonerii se termină\ncu una singură, cea mai lungă.', GARAMOND_IT, 68, pale, w / 2, 1345, spacing=.04)
    d.ink('Vineri, 28 mai, ora 11', GLOOCK, 94, gold, w / 2, 1555)
    d.ink('Curtea Liceului „Orizont”', GARAMOND, 70, pale, w / 2, 1680)
    d.ink('Clasa a XII-a C și doamna dirigintă\nvă așteaptă cu flori și cu emoții.', GARAMOND, 58, pale, w / 2, 1800, spacing=.06)
    d.save('card', 'graduation-ceremony', 300)


@design
def notes_page():
    d = Board(PAGE_A4, '#fffef9')
    ink, teal, line = '#2b3a42', '#2b8a93', '#c8dadd'

    def page(a):
        box(a, 0, 0, PW, 250, '#d9eeee')
        box(a, 0, 1840, PW, PH - 1840, '#fdf3d6')
        box(a, 500, 250, 5, 1590, teal)
        box(a, 0, 1838, PW, 5, teal)
        for i in range(20):
            box(a, 540, 400 + i * 72, PW - 620, 3, line)
        for i in range(4):
            box(a, 90, 2010 + i * 76, PW - 180, 3, '#dccf9f')
        for i in range(5):
            box(a, 90, 460 + i * 270, 370, 210, 'none', 20, line, 4)
    d.art('Lines', page, 0)
    d.ink('Notițe', GROT, 110, ink, 90, 126, 'left', 'middle')
    field(d, 'Materia', 560, 110, 560, ink, teal)
    field(d, 'Data', 1170, 110, 390, ink, teal)
    field(d, 'Tema', 560, 200, 1000, ink, teal)
    d.ink('Întrebări și cuvinte-cheie', GROT, 34, teal, 90, 300, 'left', maxw=380)
    d.ink('le scriu după oră', HAND, 48, ink, 90, 350, 'left')
    d.ink('Ce am aflat', GROT, 44, teal, 540, 296, 'left')
    d.ink('pe scurt, cu desene și săgeți', HAND, 48, ink, 830, 292, 'left')
    d.ink('Rezumat în trei fraze', GROT, 44, teal, 90, 1880, 'left')
    d.ink('dacă îl pot explica bunicii, am înțeles', HAND, 48, ink, 600, 1874, 'left')
    d.save('document', 'notes-page', 200)


@design
def school_magazine():
    d = Board(PAGE_A4, '#f2c8d2')
    ink, red, cream = '#1f1a2b', '#e5392f', '#fff8ea'

    def page(a):
        box(a, 0, 670, PW, 1130, '#f7dde2')
        disc(a, PX, 1230, 480, '#ffd34d')
        for i in (-2, -1, 0, 1, 2, 10, 11, 12, 13, 14):
            stroke(a, [polar(PX, 1230, i * 15, 530), polar(PX, 1230, i * 15, 600)], red, 12)
        box(a, 0, 1960, PW, PH - 1960, ink)
    d.art('Cover', page, 0)
    d.ink('RECREAȚIA', ANTON, 400, red, PX, 90, fit=1474)
    d.ink('revista elevilor  ·  nr. 7  ·  primăvara 2027  ·  3 lei', GROT_TEXT, 44, ink, PX, d.last[3] + 36, maxw=1470)
    d.picture('eva', PX - 410, 820, 820, 1140, 'arch', border=(16, cream))
    d.ink('10 profesori,\n10 porecle', GROT, 76, ink, 90, 720, 'left', spacing=-.04, maxw=560)
    d.ink('Cine a inventat\ntemele?', GROT, 66, ink, PW - 90, 720, 'right', spacing=-.04, maxw=520)
    d.ink('„Am luat 4 și am\nsupraviețuit”', GROT, 92, cream, 90, 2020, 'left', spacing=-.06, maxw=900)
    d.ink('un interviu sincer\ncu șefa clasei', GROT_TEXT, 50, '#ffd34d', PW - 90, 2050, 'right', spacing=.06)
    d.save('document', 'school-magazine', 200)
