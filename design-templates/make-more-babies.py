# Everything around a baby: a girl or a boy, birth, baby shower, christening, the first year. make-more-templates.py reads this file.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: cradle.py paints the stork, the prams and the small clothes
rules:   the words are Romanian and the babies are invented. Pink and blue are only a start, every layer can have another color.
         Photos are frames that can be replaced. A card is 5 x 7 inches, nothing smaller than 40
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | babies | created
"""

NW, NH = CARD
NX = NW / 2
NP, NQ = POST


def soft_sky(a, w, h, colors, clouds='#ffffff', n=7, foot=.96, stars=None):
    box(a, 0, 0, w, h, gradient(a, colors, 85))
    if stars:
        for _ in range(40):
            twinkle(a, a.r.uniform(40, w - 40), a.r.uniform(40, h * .7), a.r.uniform(8, 24), stars)
    for i in range(n):
        cloud(a, (i + .5) * w / n, h * foot + (i % 2) * 40, w / n * 1.5, clouds)


def gingham(a, w, h, step, color, opacity=.4):
    for i in range(0, int(w), step * 2):
        box(a, i, 0, step, h, color, opacity=opacity)
    for j in range(0, int(h), step * 2):
        box(a, 0, j, w, step, color, opacity=opacity)


def birth_card(title, word, name, back, color, ink, picture, size, line, details, check):
    d = Board(CARD, '#fffdfa')

    def frame(a):
        gingham(a, NW, NH, 50, back)
        a.path(scallop(130, 130, NW - 260, NH - 260, 64), '#fffdfa')
        a.path(box_path(214, 214, NW - 428, NH - 428, 36), 'none', color, 5, dash='2 18')
    d.art('Checks', frame, 0)
    paint(d, picture, NX, 980, size, 'foot')
    d.ink(title, SANS, 60, ink, NX, 1030, letters=.34)
    d.ink(word, KAUSHAN, 270, color, NX, 1100, maxw=1040)
    d.ink(name, GLOOCK, 130, ink, NX, 1440, maxw=1000)
    d.ink(line, GARAMOND_IT, 62, ink, NX, 1600, maxw=1000)
    d.ink(details, SANS, 48, color, NX, 1716, letters=.06, maxw=930)
    return d


@design
def its_a_girl():
    d = birth_card('ESTE', 'fetiță!', 'Ana-Sofia', '#f7c6d0', '#db6f87', '#5b3b44', 'stork-pink', 900, 'a venit pe lume și a schimbat tot', '3 MARTIE 2027  ·  07:42  ·  3.150 G  ·  50 CM', 0)
    d.save('card', 'its-a-girl', 300)


@design
def its_a_boy():
    d = birth_card('ESTE', 'băiat!', 'Matei-Ioan', '#bcd8ee', '#4f8fc0', '#33485c', 'stork-blue', 900, 'a sosit cu pumnii strânși și mult păr', '18 MAI 2027  ·  21:15  ·  3.480 G  ·  52 CM', 0)
    d.save('card', 'its-a-boy', 300)


@design
def boy_or_girl():
    d = Board(CARD, '#fdf4f1')
    pink, blue, ink = '#dd6f8a', '#4b8cc2', '#4b3f4a'

    def halves(a):
        box(a, 0, 0, NX, NH, '#f9cfd8')
        box(a, NX, 0, NX, NH, '#c5def2')
        disc(a, NX, 900, 560, '#fffdfa')
        a.path(ring_path(NX, 900, 528), 'none', '#dcc3b4', 5, dash='2 20')
    d.art('Two halves', halves, 0)
    paint(d, 'balloons-pink', 250, 90, 380)
    paint(d, 'balloons-blue', NW - 250, 90, 380)
    d.ink('Fetiță', KAUSHAN, 190, pink, NX - 120, 560)
    d.ink('sau', GARAMOND_IT, 92, ink, NX, 790)
    d.ink('băiat?', KAUSHAN, 190, blue, NX + 120, 860)
    paint(d, 'onesie-pink', 340, 1420, 380, 'middle', turn=-10)
    paint(d, 'onesie-blue', NW - 340, 1420, 380, 'middle', turn=10)
    d.ink('?', GLOOCK, 360, '#c79a5a', NX, 1420, v='middle')
    d.ink('Aflăm împreună, când se sparge balonul', GARAMOND_IT, 70, ink, NX, 1650, maxw=1320)
    d.ink('Sâmbătă, 12 iunie, ora 17', GLOOCK, 84, ink, NX, 1750)
    d.ink('Grădina bunicilor, Strada Viorelelor 6\nVino îmbrăcat în culoarea pe care pariezi', SANS, 50, ink, NX, 1876, spacing=.04)
    d.save('card', 'boy-or-girl', 300)


@design
def reveal_vote():
    d = Board(POST, '#fff8ef')
    pink, blue, ink = '#ef7f98', '#5b9bd1', '#443a46'

    def split(a):
        poly(a, [(0, 0), (700, 0), (380, NQ), (0, NQ)], pink)
        poly(a, [(700, 0), (NP, 0), (NP, NQ), (380, NQ)], blue)
        for i in range(12):
            twinkle(a, a.r.uniform(40, NP - 40), a.r.uniform(360, 1200), a.r.uniform(12, 32), '#ffffff')
        stroke(a, [(700, 0), (380, NQ)], '#fff8ef', 16, soft=False)
        box(a, 60, 60, NP - 120, 250, '#fff8ef', 60)
        for x, c in ((90, pink), (580, blue)):
            box(a, x, 1120, 410, 150, '#fff8ef', 75)
    d.art('Two colors', split, 0)
    d.ink('Ce crezi că e?', PUFF, 130, ink, NP / 2, 185, v='middle', maxw=860)
    paint(d, 'pacifier-coral', 280, 680, 390, 'middle', turn=-14)
    paint(d, 'pacifier-blue', 800, 850, 370, 'middle', turn=14)
    d.ink('EA', PUFF, 150, '#ffffff', 260, 930)
    d.ink('EL', PUFF, 150, '#ffffff', 830, 530, v='foot')
    d.ink('♥  comentează', GROT, 44, pink, 295, 1195, v='middle')
    d.ink('★  comentează', GROT, 44, blue, 785, 1195, v='middle')
    d.save('instagram-post', 'reveal-vote')


@design
def shower_in_the_clouds():
    d = Board(CARD, '#dfeaf4')
    ink, gold = '#4d5d70', '#c2974c'
    d.art('Sky', lambda a: soft_sky(a, NW, NH, ('#cfe0ef', '#eaf1f8', '#fdf6ee'), stars='#ffffff'), 0)
    paint(d, 'bear-on-the-moon', NX, 90, 780)
    d.ink('Petrecerea burticii', VIBES, 210, gold, NX, 960, maxw=1320)
    d.ink('în cinstea viitoarei mămici', GARAMOND_IT, 74, ink, NX, 1200)
    d.ink('Cristina', GLOOCK, 190, ink, NX, 1290)
    d.ink('DUMINICĂ, 11 APRILIE, ORA 15', SANS, 58, gold, NX, 1530, letters=.12)
    d.ink('Ceainăria Norișor, Strada Lunii 9', GARAMOND, 68, ink, NX, 1630)
    d.ink('Adu o carte pentru prima lui bibliotecă.', GARAMOND_IT, 62, ink, NX, 1740)
    d.save('card', 'shower-in-the-clouds', 300)


@design
def shower_washing_line():
    d = Board(WIDE_CARD, '#fbf3e6')
    w, h = WIDE_CARD
    ink, sage, clay = '#4f4a3c', '#7f9468', '#c9825b'
    spread(d, 'paper-sage', 45)
    d.art('Page', lambda a: frame_of(a, 60, 60, w - 120, h - 120, sage, 5, 40), 0)
    paint(d, 'baby-washing-line', w / 2, 100, 1900)
    d.ink('Se usucă hăinuțele,', GARAMOND_IT, 84, ink, w / 2, 650)
    d.ink('vine bebe!', KAUSHAN, 250, sage, w / 2, 740)
    d.ink('Te invităm la un baby shower pentru Alexandra', SOFT, 72, ink, w / 2, 1050, maxw=1600)
    d.ink('SÂMBĂTĂ, 9 OCTOMBRIE  ·  ORA 16  ·  STRADA LIVEZII 12', SANS, 50, clay, w / 2, 1170, letters=.08, maxw=1640)
    d.ink('Scutece, mărimea 2. Serios.', HAND, 76, ink, w / 2, 1265)
    d.save('card', 'shower-washing-line', 300)


@design
def we_are_expecting():
    d = Board(POST, '#f4e8dc')
    ink, clay = '#4a3a30', '#bd6b4b'

    def back(a):
        box(a, 0, 0, NP, NQ, '#f0e0d0')
        disc(a, NP / 2, 640, 440, '#fbf5ec')
        a.path(ring_path(NP / 2, 640, 466), 'none', clay, 4, dash='2 16')
    d.art('Circle', back, 0)
    d.ink('În curând vom fi', GARAMOND_IT, 84, ink, NP / 2, 70)
    paint(d, 'footprints-pink', 360, 590, 270, 'middle', turn=-8)
    paint(d, 'bootees-blue', 720, 620, 320, 'middle', turn=6)
    d.ink('3', GLOOCK, 300, clay, NP / 2, 900, v='middle')
    d.ink('Mama, tata și un bob de mazăre', KAUSHAN, 78, ink, NP / 2, 1130, maxw=940)
    d.ink('NOIEMBRIE 2027', SANS, 50, clay, NP / 2, 1244, letters=.3)
    d.save('instagram-post', 'we-are-expecting')


@design
def birth_poster():
    d = Board(POSTER, '#f7efe4')
    w, h = POSTER
    ink, clay, sage, blue, mustard = '#3d3a36', '#d98a66', '#93a886', '#7fa3bd', '#e3b04f'

    def blocks(a):
        box(a, 110, 110, 900, 900, '#f1d9c8', 40)
        box(a, 1050, 110, 594, 430, sage, 40)
        box(a, 1050, 580, 594, 430, blue, 40)
        box(a, 110, 1050, 594, 480, mustard, 40)
        box(a, 744, 1050, 900, 480, '#e9e1d2', 40)
        box(a, 110, 1570, w - 220, 800, clay, 40)
        # a clock at 7:42, and a ruler
        disc(a, 310, 1290, 130, '#fff8ea')
        for i in range(12):
            disc(a, *polar(310, 1290, i * 30, 106), 6, ink)
        stroke(a, [(310, 1290), polar(310, 1290, 7.7 * 30 - 90, 62)], ink, 13)
        stroke(a, [(310, 1290), polar(310, 1290, 42 * 6 - 90, 94)], ink, 9)
        for i in range(27):
            box(a, 800 + i * 30, 1420, 5, 70 if i % 5 == 0 else 40, ink)
    d.art('Blocks', blocks, 0)
    paint(d, 'baby-in-pink', 560, 560, 500, 'middle')
    d.ink('3.150', GROT, 170, '#ffffff', 1347, 300, v='middle')
    d.ink('grame', GROT_TEXT, 62, '#ffffff', 1347, 410)
    d.ink('3', GROT, 210, '#ffffff', 1347, 755, v='middle')
    d.ink('martie 2027', GROT_TEXT, 62, '#ffffff', 1347, 890)
    d.ink('7:42', GROT, 100, ink, 570, 1290, v='middle', maxw=230)
    d.ink('50 cm', GROT, 190, ink, 1194, 1230, v='middle')
    d.ink('Ana-Sofia', SOFT, 330, '#fffaf0', w / 2, 1660, maxw=1380)
    d.ink('fiica Ioanei și a lui Andrei', SOFT_IT, 88, '#fffaf0', w / 2, 2030)
    d.ink('MATERNITATEA DIN SIBIU  ·  ÎNTR-O ZI CU ZĂPADĂ', SANS, 44, '#fffaf0', w / 2, 2200, letters=.12)
    d.save('poster', 'birth-poster', 150)


@design
def milestone_cards():
    d = Board(PAGE_A4, '#ffffff')
    rows = (('1', 'lună', 'pacifier-blue', '#dcebf5', '#4f86ad'), ('3', 'luni', 'baby-rattle', '#fbe3dc', '#c9705a'), ('6', 'luni', 'rubber-duck', '#fdf0c8', '#b98a1f'), ('9', 'luni', 'rocking-horse', '#e6edd9', '#6d8a50'))

    def cells(a):
        for i, (_, _, _, back, c) in enumerate(rows):
            x, y = i % 2 * PW / 2, i // 2 * PH / 2
            box(a, x + 40, y + 40, PW / 2 - 80, PH / 2 - 80, back, 46)
            a.path(box_path(x + 68, y + 68, PW / 2 - 136, PH / 2 - 136, 30), 'none', c, 4, dash='2 14')
        a.path('M%.1f 0V%dM0 %.1fH%d' % (PW / 2, PH, PH / 2, PW), 'none', '#b9b9b9', 2, dash='10 12')
    d.art('Four cards', cells, 0)
    for i, (n, word, thing, _, c) in enumerate(rows):
        x, y = (i % 2 + .5) * PW / 2, i // 2 * PH / 2
        d.ink('AZI AM', SANS, 44, c, x, y + 130, letters=.4)
        d.ink(n, BALOO, 360, c, x, y + 220)
        d.ink(word, KAUSHAN, 120, c, x, y + 500)
        paint(d, thing, x, y + 1060, 380 if i != 1 else 300, 'foot')
    d.save('document', 'milestone-cards', 200)


@design
def month_by_month():
    d = Board(POST, '#eaf3f0')
    ink, coral, teal = '#35504f', '#ef7d6b', '#6fb0a6'

    def back(a):
        for i in range(0, NP + 90, 90):
            stroke(a, [(i, -20), (i, NQ + 20)], '#dcebe6', 40, soft=False)
        disc(a, 300, 1040, 240, coral)
    d.art('Stripes', back, 0)
    d.picture('meadow', 90, 90, 900, 690, 60, border=(20, '#ffffff'))
    d.ink('5', BALOO, 270, '#ffffff', 300, 1020, v='middle')
    d.ink('LUNI', GROT, 50, '#ffffff', 300, 1150, letters=.2)
    paint(d, 'rubber-duck', 900, 790, 220, 'middle')
    d.ink('Iustin', KAUSHAN, 150, ink, 590, 925, 'left')
    d.ink('7,2 kg  ·  65 cm  ·  doi dinți\nîi place: lingura de lemn\nnu-i place: căciula', GROT_TEXT, 40, ink, 596, 1132, 'left', spacing=.12, maxw=450)
    d.save('instagram-post', 'month-by-month')


@design
def turning_one():
    d = Board(CARD, '#fff6e9')
    ink, coral, teal, yellow = '#4a3b36', '#ee7564', '#57aaa2', '#f4bd4a'

    def party(a):
        for i in range(0, NW, 125):
            box(a, i, 0, 62, NH, '#fdeed8')
        bunting(a, -40, 70, NW + 40, 70, 150, 13, (coral, yellow, teal, '#b79ad6'), ink, 110, 7)
        confetti(a, (coral, yellow, teal, '#b79ad6'), 70, 60, 330, NW - 120, 900, 24, (380, 300, 760, 860))
    d.art('Party', party, 0)
    paint(d, 'balloons-rainbow', 240, 360, 400)
    paint(d, 'rocking-horse', NW - 270, 1290, 440, 'foot')
    d.ink('1', GROOVY, 860, coral, NX - 10, 330)
    d.ink('Un an de Maria', GROOVY, 170, ink, NX, 1330, maxw=1300)
    d.ink('A învățat să meargă. Acum fuge după tort.', GARAMOND_IT, 74, ink, NX, 1540, maxw=1320)
    d.ink('SÂMBĂTĂ, 14 AUGUST, ORA 12', SANS, 64, teal, NX, 1670, letters=.1)
    d.ink('Sala Piticot, Strada Castanilor 20\nCu tăierea turtei la ora 13', GARAMOND, 66, ink, NX, 1780, spacing=.04)
    d.save('card', 'turning-one', 300)


@design
def first_haircut_invitation():
    d = Board(CARD, '#eef3ea')
    ink, green, gold = '#3f4a3a', '#6b8a5c', '#b88a3c'
    spread(d, 'paper-sage', 50)
    d.art('Oval', lambda a: (disc(a, NX, 640, 470, '#fffdf7', gold, 5, 470), a.path(ring_path(NX, 640, 444), 'none', gold, 3, dash='2 16')), 0)
    paint(d, 'first-haircut', NX, 640, 640, 'middle')
    d.ink('Tăierea moțului', KAUSHAN, 200, green, NX, 1170, maxw=1320)
    d.ink('Luca a crescut, și bucla lui la fel.\nNașii taie, noi plângem puțin, apoi mâncăm.', GARAMOND_IT, 72, ink, NX, 1410, spacing=.04)
    d.ink('Duminică, 3 octombrie, ora 14', GLOOCK, 84, ink, NX, 1640)
    d.ink('Casa nașilor, Strada Merilor 15', GARAMOND, 66, ink, NX, 1760)
    d.ink('TAVA CU OBIECTE E PREGĂTITĂ. FACEȚI PARIURI.', SANS, 44, gold, NX, 1900, letters=.08, maxw=1320)
    d.save('card', 'first-haircut-invitation', 300)


@design
def christening_menu():
    d = Board(MENU, '#fffdf8')
    w, h = MENU
    ink, blue, gold = '#42505e', '#6a98bd', '#b9924a'

    def back(a):
        soft_sky(a, w, h, ('#d8e7f3', '#f4f8fb', '#ffffff'), n=5, foot=.985, clouds='#dbe9f4')
        frame_of(a, 50, 50, w - 100, h - 100, gold, 4, 30)
    d.art('Sky', back, 0)
    paint(d, 'pram-blue', w / 2, 120, 560)
    d.ink('Meniul botezului', VIBES, 150, blue, w / 2, 600, maxw=1000)
    d.ink('MATEI  ·  20 IUNIE 2027', SANS, 42, ink, w / 2, 800, letters=.2)
    y = 930
    for head, dish in (('La început', 'Platou cu brânzeturi, roșii și măsline\nRulouri cu somon fumat'), ('Pe la mijloc', 'Supă cremă de dovleac\nSarmale mici în foi de viță'), ('Felul mare', 'Mușchi la cuptor, piure cu unt\nPește cu legume pentru cei cuminți'), ('Pentru pitici', 'Pui crocant și cartofi zâmbitori'), ('La final', 'Tort cu vanilie și zmeură\nLăptic pentru sărbătorit')):
        d.ink(head, VIBES, 92, blue, w / 2, y)
        d.ink(dish, GARAMOND, 54, ink, w / 2, d.last[3] + 20, spacing=.04, maxw=980)
        y = d.last[3] + 50
    d.ink('Poftă bună!', VIBES, 100, gold, w / 2, 2390)
    d.save('card', 'christening-menu', 300)


@design
def christening_pram():
    d = Board(CARD, '#fbf6f2')
    ink, rose, gold = '#5a4740', '#c97f86', '#b88a3c'

    def page(a):
        a.path(arch(110, 100, NW - 220, NH - 200), '#fffdfa', gold, 5)
        a.path(arch(136, 126, NW - 272, NH - 252), 'none', gold, 2)
    spread(d, 'paper-blush', 70)
    d.art('Arch', page, 0)
    paint(d, 'pram-pink', NX, 230, 620)
    paint(d, 'peonies-foot', NW - 240, NH - 20, 390, 'foot')
    d.ink('Mă botez!', VIBES, 220, rose, NX, 760)
    d.ink('Eu sunt Eva-Maria și vă aștept, alături de părinții\nmei, Laura și Mihnea, și de nașii mei,\nAdela și Răzvan, la prima mea petrecere.', GARAMOND, 58, ink, NX, 1010, spacing=.06, maxw=1100)
    split_date(d, 1330, 'DUMINICĂ', '5', 'SEPTEMBRIE', ink, gold)
    d.ink('Biserica Sfântul Nicolae, ora 12:30\nRestaurant Livada, ora 15:00', GARAMOND_IT, 62, ink, NX, 1470, spacing=.06)
    d.ink('Vă pup!', VIBES, 130, rose, NX - 180, 1700)
    d.save('card', 'christening-pram', 300)


@design
def favour_tags():
    d = Board(PAGE_A4, '#ffffff')
    kinds = (('#f9dfe3', '#c8637a', 'footprints-pink'), ('#dbe9f4', '#4a80aa', 'footprints-blue'), ('#e7eddd', '#66804f', 'pram-sage'), ('#fbeccb', '#a87a1f', 'rubber-duck'))
    cw, ch = PW / 2, PH / 4

    def tags(a):
        for i in range(8):
            x, y = i % 2 * cw, i // 2 * ch
            back, c, _ = kinds[(i // 2 + i % 2) % 4]
            p = [(x + 50, y + 150), (x + 150, y + 50), (x + cw - 50, y + 50), (x + cw - 50, y + ch - 50), (x + 150, y + ch - 50), (x + 50, y + ch - 150)]
            poly(a, p, back, '#c9c9c9', 2)
            disc(a, x + 122, y + ch / 2, 24, '#ffffff', c, 5)
    d.art('Eight tags', tags, 0)
    for i in range(8):
        x, y = i % 2 * cw, i // 2 * ch
        _, c, thing = kinds[(i // 2 + i % 2) % 4]
        paint(d, thing, x + 290, y + ch / 2, 220, 'middle')
        d.ink('Mulțumim', KAUSHAN, 76, c, x + 590, y + 130, maxw=350)
        d.ink('că ați fost la\nbotezul meu', GARAMOND_IT, 44, '#4a4a4a', x + 590, y + 240)
        d.ink('Teodora', KAUSHAN, 66, c, x + 590, y + 356, maxw=350)
        d.ink('20 IUNIE 2027', SANS, 26, '#4a4a4a', x + 590, y + 456, letters=.16)
    d.save('document', 'favour-tags', 200)


@design
def baby_sleeping():
    d = Board((900, 2250), '#ffffff')
    w, h = 900, 2250
    night, yellow = '#2c3565', '#ffdf8f'

    def hanger(a):
        box(a, 0, 0, w, h, '#dde1f0')
        a.path(box_path(40, 40, w - 80, h - 80, 90), gradient(a, ('#232b57', '#3b4685', '#6a6fb0'), 90))
        disc(a, w / 2, 340, 210, '#dde1f0')
        a.path('M%d 340L40 200V330L%d 400Z' % (w / 2 - 190, w / 2 - 190), '#dde1f0')
        for _ in range(44):
            twinkle(a, a.r.uniform(90, w - 90), a.r.uniform(590, 1500), a.r.uniform(7, 20), yellow)
        clipped(a, box_path(40, 40, w - 80, h - 80, 90), lambda: [cloud(a, x, y, s, '#8489c4') for x, y, s in ((180, 2215, 260), (450, 2235, 320), (730, 2215, 260))])
    d.art('Hanger', hanger, 0, seed=8)
    paint(d, 'bear-on-the-moon', w / 2, 610, 640)
    d.ink('Șșșt...', KAUSHAN, 190, yellow, w / 2, 1290)
    d.ink('BEBE\nDOARME', BALOO, 180, '#ffffff', w / 2, 1590, spacing=-.3)
    d.ink('Soneria e în concediu.', HAND, 76, yellow, w / 2, 1975)
    d.save('ticket', 'baby-sleeping', 300)


@design
def welcome_home_baby():
    d = Board(BIG_SIGN, '#fdf3ec')
    w, h = BIG_SIGN
    ink, rose, gold = '#54404a', '#d9738b', '#c79a5a'

    def back(a):
        soft_sky(a, w, h, ('#fbdfe3', '#fdeee9', '#fffaf4'), n=8, foot=.97)
        light_chain(a, -30, 60, w + 30, 60, 170, 26, ('#ffd98a', '#fff0c4'), gold, 19, 5)
    d.art('Pink sky', back, 0)
    paint(d, 'balloons-pink', 300, 290, 470)
    paint(d, 'balloons-pink', w - 300, 290, 470, flip=True)
    paint(d, 'crib-mobile', w / 2, 190, 600)
    d.ink('Bine ai venit acasă,', GARAMOND_IT, 150, ink, w / 2, 740)
    d.ink('Daria!', KAUSHAN, 430, rose, w / 2, 890, maxw=1600)
    d.ink('Te-am așteptat nouă luni și o viață.', GARAMOND_IT, 96, ink, w / 2, 1400)
    d.save('sign', 'welcome-home-baby', 76)


@design
def name_poster():
    d = Board(POSTER, '#dfe9e1')
    w, h = POSTER
    ink, green = '#40564a', '#6d8f78'

    def jungle(a):
        box(a, 0, 0, w, h, gradient(a, ('#f2f6ee', '#d8e6d9'), 90))
        disc(a, w / 2, 1000, 640, '#fffdf6')
        hills(a, 1560, 60, '#b9d0b6', 4, h)
        hills(a, 1700, 60, '#9cbc9c', 5, h, 1.2)
        for x, t in ((-20, -50), (w + 20, -130), (-30, -18), (w + 30, -162)):
            a.fern([(x, 1800), polar(x, 1800, t, 380), polar(x, 1800, t + 14, 760)], green, 150, 17, 11)
    d.art('Jungle', jungle, 0)
    paint(d, 'elephant-sitting', w / 2, 1740, 900, 'foot')
    d.ink('DAVID', BALOO, 440, ink, w / 2, 1830, maxw=1480)
    d.ink('mic astăzi, mare în povești', GARAMOND_IT, 96, ink, w / 2, 2210)
    d.save('poster', 'name-poster', 150)


@design
def first_year_photos():
    d = Board(PAGE_A4, '#fdf6ee')
    ink, clay = '#54463d', '#cf7f5c'
    d.art('Back', lambda a: gingham(a, PW, 330, 33, '#f4d9c8', .55), 0)
    d.art('Title', lambda a: box(a, 210, 70, PW - 420, 220, '#fdf6ee', 110), 0)
    d.ink('Primul an al Ilincăi', KAUSHAN, 124, clay, PW / 2, 184, v='middle', maxw=1120)
    months = ('ianuarie', 'februarie', 'martie', 'aprilie', 'mai', 'iunie', 'iulie', 'august', 'septembrie', 'octombrie', 'noiembrie', 'decembrie')
    views = ('mia', 'meadow', 'sea', 'ana', 'mountains', 'room', 'meadow', 'sea', 'villa', 'ana', 'city', 'mia')
    for i, m in enumerate(months):
        x, y = 100 + i % 3 * 494, 380 + i // 3 * 468
        d.picture(views[i], x, y, 466, 360, 24, seed=i + 1)
        d.ink('%d' % (i + 1), BALOO, 56, clay, x + 14, y + 374, 'left')
        d.ink(m, GARAMOND_IT, 52, ink, x + 452, y + 374, 'right')
    d.ink('365 de dimineți, toate începute devreme', GARAMOND_IT, 46, ink, PW / 2, 2262)
    d.save('document', 'first-year-photos', 200)


@design
def twins_birth():
    d = Board(WIDE_CARD, '#fffaf3')
    w, h = WIDE_CARD
    ink, pink, blue = '#4d4450', '#d9738b', '#4f8cbc'

    def halves(a):
        box(a, 0, 0, w / 2, h, '#fbdde2')
        box(a, w / 2, 0, w / 2, h, '#d3e6f4')
        box(a, 90, 90, w - 180, h - 180, '#fffaf3', 60)
        stroke(a, [(w / 2, 560), (w / 2, 1100)], '#d9c6b6', 5, 1, '2 16')
    d.art('Two halves', halves, 0)
    d.ink('Am venit la pachet', KAUSHAN, 180, ink, w / 2, 150, maxw=1700)
    d.ink('gemenii Popescu, 2 aprilie 2027', GARAMOND_IT, 74, ink, w / 2, 372)
    for x, thing, name, c, text in ((590, 'baby-in-pink', 'Carla', pink, 'ora 10:04\n2.650 g, 47 cm'), (w - 590, 'baby-in-blue', 'Damian', blue, 'ora 10:09\n2.710 g, 48 cm')):
        s = -1 if x < w / 2 else 1
        paint(d, thing, x + s * 240, 800, 300, 'middle')
        d.ink(name, KAUSHAN, 130, c, x - s * 140, 660, maxw=390)
        d.ink(text, GARAMOND, 60, ink, x - s * 140, 850, spacing=.06)
    d.ink('Da, suntem obosiți. Da, suntem fericiți de două ori.', GARAMOND_IT, 78, ink, w / 2, 1190)
    d.save('card', 'twins-birth', 300)
