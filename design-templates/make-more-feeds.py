# More for posts and stories, for videos, and bookmarks. make-more-templates.py reads this file after the older ones, whose helpers
# it uses.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: farmyard.py paints the whale, the piggy bank and the robot, make-more-bookmarks.py has MARK
rules:   the words are Romanian. Names and accounts are invented, and what is called true here is true
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | templates for every category | created
"""

PWI, PHI = POST
TWI, THI = THUMB
MWI, MHI = MARK


# ---- posts and stories ----

@design
def myth_or_truth():
    d = Board(POST, '#fff3e0')
    ink, red, green = '#26221f', '#e4472f', '#1f8a62'

    def back(a):
        box(a, 0, 0, PWI, 640, red)
        box(a, 0, 640, PWI, 710, green)
        a.path('M0 640' + ''.join('l45 -38l45 38' for _ in range(12)) + 'V700H0Z', green)
        box(a, 70, 330, PWI - 140, 230, '#fff3e0', 40)
        box(a, 70, 930, PWI - 140, 290, '#fff3e0', 40)
    d.art('Halves', back, 0)
    d.ink('MIT', GROT, 220, '#fff3e0', 66, 90, 'left')
    d.ink('ADEVĂR', GROT, 220, '#fff3e0', 66, 720, 'left', maxw=940)
    d.ink('„Cafeaua te deshidratează.”', GLOOCK, 76, ink, PWI / 2, 445, v='middle', maxw=860)
    d.ink(wrap('O cană de cafea e mai ales apă. Băută cu măsură, se pune la socoteală.', 36), GROT, 52, ink, PWI / 2, 1075, v='middle', spacing=.12, maxw=860)
    d.ink('salvează, ca să ai dreptate la masă  ·  @numele_tau', GROT_TEXT, 36, '#fff3e0', PWI / 2, 1286, v='middle', maxw=940)
    d.save('instagram-post', 'myth-or-truth')


@design
def monday_bingo():
    d = Board(POST, '#5b4bd6')
    yellow, ink, white = '#ffdb4d', '#221a52', '#ffffff'
    cells = ('a sunat\nalarma\nde 3 ori', 'cafea\nvărsată', 'am uitat\nparola', '„rapid,\no întrebare”', 'ședință\ncare era\nun email', 'șosete\ndiferite', 'LUNI\n(gratis)', 'prânz\nla birou', 'reply all', 'ploaie\nfără\numbrelă', 'baterie\n3%', 'am zis\n„de mâine”', 'te-am\nauzit,\nerai pe mut', 'al patrulea\nceai', 'culcat la\n9 seara', 'am\nsupra-\nviețuit')

    def board(a):
        box(a, 50, 330, PWI - 100, 940, ink, 40)
        for i in range(16):
            x, y = 74 + i % 4 * 236, 354 + i // 4 * 226
            box(a, x, y, 224, 214, yellow if i == 6 else white, 20)
            if i in (1, 4, 11):
                disc(a, x + 112, y + 107, 92, 'none', '#ff5f6d', 14, opacity=.85)
    d.art('Board', board, 0)
    d.ink('Bingo de luni', BALOO, 180, yellow, PWI / 2, 60, maxw=960)
    d.ink('bifează și dă mai departe unui coleg', GROT_TEXT, 44, white, PWI / 2, 244, maxw=940)
    for i, t in enumerate(cells):
        d.ink(t, GROT, 34, ink, 74 + i % 4 * 236 + 112, 354 + i // 4 * 226 + 107, v='middle', spacing=.06, maxw=190)
    d.ink('@numele_tau', GROT_TEXT, 36, white, PWI / 2, 1310, v='middle')
    d.save('instagram-post', 'monday-bingo')


@design
def inner_weather():
    d = Board(STORY_PAGE, '#5f8fd0')
    w, h = STORY_PAGE
    white = '#ffffff'
    rows = (('8:00', 'ceață', 'cloud'), ('11:00', 'soare, după cafea', 'sun'), ('14:00', 'somnolență', 'cloud'), ('17:00', 'vânt de plecat acasă', 'wind'), ('22:00', 'gânduri, izolat', 'moon'))

    def sky(a):
        box(a, 0, 0, w, h, gradient(a, ('#2f5fb0', '#5585cf', '#a06fa8')))
        disc(a, 840, 420, 150, '#ffe08a')
        cloud(a, 760, 560, 210, '#ffffff')
        cloud(a, 960, 240, 70, '#ffffff')
        box(a, 60, 980, w - 120, 680, '#ffffff', 50, opacity=.16)
        for i, (_, _t, k) in enumerate(rows):
            y = 1060 + i * 128
            if i:
                box(a, 110, y - 64, w - 220, 3, '#ffffff', opacity=.5)
            if k == 'cloud':
                cloud(a, 380, y + 20, 46, '#ffffff')
            elif k == 'sun':
                sunrays(a, 380, y, 10, 34, 54, '#ffe08a', .4)
                disc(a, 380, y, 28, '#ffe08a')
            elif k == 'moon':
                a.path('M392 %da40 40 0 1 0 26 56a32 32 0 0 1 -26 -56Z' % (y - 38), '#fff4cf')
            else:
                for v, l in ((-16, 70), (4, 90), (24, 56)):
                    a.path('M334 %dh%dq18 0 14 -14' % (y + v, l), 'none', '#ffffff', 8)
    d.art('Sky', sky, 0)
    d.ink('Interiorul meu', GROT, 72, white, 80, 150, 'left')
    d.ink('marți, după ședință', GROT_TEXT, 44, white, 82, 236, 'left')
    d.ink('17°', GROT, 330, white, 64, 400, 'left')
    d.ink('se simte ca luni', GROT, 62, white, 80, 760, 'left')
    d.ink('Avertizare galbenă de oboseală. Recomandăm supă.', GROT_TEXT, 40, white, 80, 860, 'left', maxw=920)
    for i, (t, v, _k) in enumerate(rows):
        y = 1060 + i * 128
        d.ink(t, GROT, 46, white, 110, y, 'left', 'middle')
        d.ink(v, GROT_TEXT, 44, white, 490, y, 'left', 'middle', maxw=480)
    d.ink('La tine cum e vremea?', GROT, 58, white, w / 2, 1750, v='middle')
    d.save('story', 'inner-weather')


@design
def search_bar():
    d = Board(POST, '#dfe7f5')
    ink, blue, gray = '#1d2433', '#2f66e0', '#8a93a6'
    rows = ('cum să spui nu fără să explici', 'cum să spui nu fără vină', 'cum să spui nu și să zâmbești', 'cum să spui nu șefului vineri la 5', 'cum să spui nu plăcintei (imposibil)')

    def page(a):
        for x, y, r, c in ((120, 150, 260, '#c9d8f5'), (980, 1240, 340, '#f8d8d0'), (960, 210, 130, '#fbe7b5')):
            disc(a, x, y, r, c)
        shade(a, 80, 380, PWI - 160, 760, 56, 18, .16)
        box(a, 80, 380, PWI - 160, 760, '#ffffff', 56)
        box(a, 120, 500, PWI - 240, 3, '#e3e7ef')
        for i in range(-1, 5):
            y = 440 if i < 0 else 572 + i * 118
            disc(a, 158, y - 4, 17, 'none', blue if i < 0 else gray, 6)
            a.path('M170 %dl14 14' % (y + 9), 'none', blue if i < 0 else gray, 7)
        box(a, 606, 412, 5, 56, blue)
    d.art('Search', page, 0)
    d.ink('Ce căutăm cu toții', GLOOCK, 116, ink, PWI / 2, 190, maxw=940)
    d.ink('cum să spui nu', GROT, 56, ink, 216, 440, 'left', 'middle')
    for i, t in enumerate(rows):
        d.ink(t, GROT_TEXT, 42, ink, 216, 572 + i * 118, 'left', 'middle', maxw=740)
    d.ink('Primul răspuns bun: „Nu pot. Mulțumesc.”', GARAMOND_IT, 62, ink, PWI / 2, 1222, v='middle', maxw=940)
    d.save('instagram-post', 'search-bar')


@design
def phone_note():
    d = Board(POST, '#f5c544')
    ink = '#2a2622'
    rows = (('pâine', 1), ('lapte', 1), ('răbdare', 0), ('roșii, din alea bune', 1), ('ceva dulce (pentru copii)', 1), ('ceva dulce (pentru mine, ascuns)', 0), ('de ce am venit?', 0))

    def page(a):
        for i in range(14):
            for j in range(18):
                disc(a, 40 + i * 78, 30 + j * 78, 5, '#ffffff', opacity=.5)
        shade(a, 130, 110, 820, 1130, 60, 24, .22)
        box(a, 130, 110, 820, 1130, '#fffdf5', 60)
        for i, (_, done) in enumerate(rows):
            y = 420 + i * 104
            disc(a, 222, y, 25, '#e0a21a' if done else 'none', '#e0a21a', 5)
            if done:
                stroke(a, [(211, y), (219, y + 10), (235, y - 11)], '#ffffff', 7, soft=False)
    d.art('Note', page, 0)
    d.ink('Notițe', GROT_TEXT, 40, '#c98a12', 196, 176, 'left')
    d.ink('Listă pentru piață', GROT, 78, ink, 192, 256, 'left', maxw=700)
    for i, (t, done) in enumerate(rows):
        d.ink(t, GROT_TEXT, 46, '#a39c90' if done else ink, 276, 420 + i * 104, 'left', 'middle', maxw=620)
    d.ink('editat azi, a patra oară', GROT_TEXT, 34, '#a39c90', 540, 1180, v='middle')
    d.save('instagram-post', 'phone-note')


# ---- thumbnails ----

@design
def piggy_savings():
    d = Board(THUMB, '#12b886')
    white, ink, yellow = '#ffffff', '#0b3d2e', '#ffe14d'

    def back(a):
        sunrays(a, 930, 400, 16, 60, 1300, '#27c795', .5)
        for x, y, r in ((700, 120, 42), (1200, 160, 54), (1190, 600, 46), (690, 610, 34)):
            disc(a, x, y, r, yellow, '#d9a91c', 7)
            disc(a, x, y, r * .68, 'none', '#d9a91c', 4)
    d.art('Rays', back, 0)
    paint(d, 'piggy-bank', 966, 690, 550, 'foot')
    for t, c, y, s in (('500 LEI', yellow, 90, 190), ('PE LUNĂ', white, 300, 190)):
        d.shadow(d.ink(t, ANTON, s, c, 50, y, 'left', fit=560), 6, 8, ink, 0, 1, 3)
    d.art('Band', lambda a: box(a, 44, 560, 560, 104, ink, 20), 0)
    d.ink('fără să mănânci orez', GROT, 50, white, 324, 612, v='middle', maxw=510)
    d.save('thumbnail', 'piggy-savings')


@design
def room_makeover():
    d = Board(THUMB, '#f4ede4')
    white, ink, coral = '#ffffff', '#26211e', '#ff5f45'
    d.picture('smallroom', 0, 0, 660, THI, [(0, 0), (660, 0), (560, THI), (0, THI)], gray=True)
    d.picture('brightroom', 560, 0, 720, THI, [(660, 0), (1280, 0), (1280, THI), (560, THI)])
    d.art('Line', lambda a: poly(a, [(648, 0), (672, 0), (572, THI), (548, THI)], white), 0)
    d.art('Labels', lambda a: (box(a, 40, 40, 250, 84, ink, 16), box(a, 960, 40, 280, 84, coral, 16), box(a, 0, 500, TWI, 220, ink, opacity=.72)), 0)
    d.ink('ÎNAINTE', GROT, 44, white, 165, 82, v='middle')
    d.ink('DUPĂ', GROT, 50, white, 1100, 82, v='middle')
    d.ink('CAMERĂ NOUĂ', ANTON, 140, white, 50, 536, 'left', tall=128)
    d.ink('cu 900 de lei', SURF, 104, '#ffd84d', 1236, 550, 'right', maxw=480)
    d.save('thumbnail', 'room-makeover')


@design
def cold_case():
    d = Board(THUMB, '#1b1512')
    red, paper, yellow = '#e2241f', '#f3e7cf', '#ffd23c'

    def board(a):
        box(a, 0, 0, TWI, THI, '#a9743f')
        for _ in range(1300):
            disc(a, a.r.uniform(0, TWI), a.r.uniform(0, THI), a.r.uniform(1, 3), a.r.choice(('#8a5a2c', '#c08a52')), opacity=.5)
        glow(a, 330, 300, 900, '#ffe3a8', .35)
        for x, y, w, h, t in ((700, 60, 210, 250, -6), (990, 90, 230, 190, 5), (760, 400, 250, 200, 4), (1060, 380, 180, 230, -5)):
            at(a, x + w / 2, y + h / 2, lambda w=w, h=h: (box(a, -w / 2 + 5, -h / 2 + 9, w, h, '#000000', 4, opacity=.3), box(a, -w / 2, -h / 2, w, h, paper, 4), box(a, -w / 2 + 14, -h / 2 + 14, w - 28, h - 60, '#4a5560')), 1, t)
        at(a, 805, 165, lambda: (disc(a, 0, -16, 44, '#222a31'), a.path('M-80 84Q-70 30 0 30T80 84Z', '#222a31')), 1, -6)
        at(a, 1105, 165, lambda: house(a, 0, 56, 90, 70, '#222a31', '#171d22', '#ffd98a'), 1, 5)
        at(a, 885, 480, lambda: (fir(a, -46, 62, 150, '#222a31'), fir(a, 40, 62, 120, '#222a31')), 1, 4)
        at(a, 1150, 470, lambda: (disc(a, 0, -14, 34, 'none', '#222a31', 12), box(a, -6, 20, 12, 60, '#222a31'), box(a, 0, 56, 26, 10, '#222a31')), 1, -5)
        for p in ([(800, 80), (1110, 110)], [(1110, 110), (880, 420)], [(880, 420), (1150, 400)], [(800, 80), (880, 420)]):
            stroke(a, p, red, 5, soft=False)
        for x, y in ((800, 80), (1110, 110), (880, 420), (1150, 400)):
            disc(a, x + 3, y + 4, 14, '#000000', opacity=.35)
            disc(a, x, y, 14, red)
            disc(a, x - 4, y - 4, 4, '#ffffff', opacity=.8)
    d.art('Board', board, 0)
    for t, y, c in (('CINE A', 90, '#ffffff'), ('LUAT TRENUL', 250, yellow), ('DE 23:40?', 410, '#ffffff')):
        d.shadow(d.ink(t, ANTON, 150, c, 46, y, 'left', tall=128, maxw=620), 6, 8, '#1b1512', 0, 1, 5)
    d.art('Tag', lambda a: box(a, 46, 592, 420, 76, red, 10), 0)
    d.ink('un caz din 1987', GROT, 46, '#ffffff', 256, 630, v='middle')
    d.save('thumbnail', 'cold-case')


@design
def ten_minute_workout():
    d = Board(THUMB, '#1f1fd6')
    lime, white = '#d8ff3a', '#ffffff'

    def back(a):
        for i in range(6):
            poly(a, [(700 + i * 130, 0), (760 + i * 130, 0), (560 + i * 130, THI), (500 + i * 130, THI)], '#3535ee')
        disc(a, 930, 350, 270, lime)
        disc(a, 930, 350, 226, 'none', '#1f1fd6', 12, opacity=.25)
        a.path('M930 124A226 226 0 0 1 %.1f %.1f' % polar(930, 350, -30, 226), 'none', '#1f1fd6', 26, cap='butt')
    d.art('Clock', back, 0)
    d.place('lift-something-1', 640, 210, 600, turn=-8, shadow=(10, 24, '#0a0a55', 26, .5))
    d.ink('10 MINUTE', ANTON, 190, lime, 46, 80, 'left', fit=560)
    d.ink('PE ZI', ANTON, 190, white, 46, d.last[3] + 32, 'left', fit=400)
    d.art('Tag', lambda a: box(a, 46, 560, 520, 104, white, 52), 0)
    d.ink('fără sală, fără scuze', GROT, 46, '#1f1fd6', 306, 612, v='middle', maxw=460)
    d.save('thumbnail', 'ten-minute-workout')


@design
def robots_explained():
    d = Board(THUMB, '#ffcf3f')
    ink, purple, white = '#221b46', '#6a45e8', '#ffffff'

    def back(a):
        halftone(a, 620, 0, 660, THI, 34, '#ffb400', 0)
        a.path(petal_path(940, 380, 18, 330, .07), purple)
        a.path('M660 90h250a36 36 0 0 1 36 36v70a36 36 0 0 1 -36 36h-60l-10 54l-64 -54h-116a36 36 0 0 1 -36 -36v-70a36 36 0 0 1 36 -36Z', white, ink, 7)
    d.art('Back', back, 0)
    paint(d, 'little-robot', 1010, 704, 470, 'foot')
    d.ink('Eu ce fac?', GROT, 50, ink, 785, 161, v='middle')
    d.ink('AI', GROT, 330, ink, 40, 60, 'left', tall=220)
    d.ink('pe înțelesul', GROT, 110, ink, 44, 336, 'left', maxw=500)
    d.ink('bunicii', GROT, 150, purple, 40, 440, 'left', maxw=560)
    d.art('Tag', lambda a: box(a, 44, 606, 330, 78, ink, 16), 0)
    d.ink('în 8 minute', GROT, 46, white, 209, 645, v='middle')
    d.save('thumbnail', 'robots-explained')


# ---- bookmarks ----

@design
def deep_whale():
    d = Board(MARK, '#0f4a74')
    cream = '#eaf6f6'

    def sea(a):
        box(a, 0, 0, MWI, MHI, gradient(a, ('#a5e0e6', '#3f9cc4', '#175a8a', '#0a2a4e')))
        for i in range(4):
            poly(a, [(80 + i * 150, -10), (150 + i * 150, -10), (20 + i * 130, 1810), (-140 + i * 130, 1810)], '#ffffff', opacity=.08)
        for _ in range(26):
            disc(a, a.r.uniform(30, 570), a.r.uniform(420, 1700), a.r.uniform(5, 18), 'none', '#ffffff', 3, opacity=.4)
        for x in (70, 130, 500, 550):
            stroke(a, [(x, 1810), (x - 18, 1690), (x + 20, 1590), (x - 6, 1480 + x % 60)], '#1d6f6a', 18)
    d.art('Sea', sea, 0)
    paint(d, 'blue-whale', 310, 800, 500)
    paint(d, 'pink-fish', 420, 1270, 150)
    paint(d, 'orange-fish', 190, 1400, 130, flip=True)
    d.ink('Încă un\ncapitol', SURF, 120, '#0d3f66', 300, 150, spacing=-.2, maxw=500)
    d.ink('și ies la\nsuprafață', GARAMOND_IT, 80, cream, 300, d.last[3] + 20, spacing=-.1)
    d.save('bookmark', 'deep-whale', 300)


@design
def reading_ruler():
    d = Board(MARK, '#f7c64a')
    ink, red = '#33241a', '#d5432e'

    def ruler(a):
        for i in range(0, 149):
            y = 120 + i * 11.2
            l = 110 if i % 10 == 0 else 74 if i % 5 == 0 else 46
            box(a, 0, y, l, 4, ink)
        disc(a, 520, 90, 24, '#ffffff', ink, 6)
    d.art('Ruler', ruler, 0)
    for k, t in enumerate(('am deschis-o', 'cine sunt toți\noamenii ăștia?', 'bine, hai\ncă e bună', 'nu mai răspund\nla telefon', 'e trei noaptea', 'nu vreau\nsă se termine')):
        y = 240 + k * 270
        d.ink(t, CAVEAT_BRUSH, 70, red if k == 4 else ink, 150, y, 'left', 'middle', spacing=-.2, maxw=420)
    d.ink('CÂT AM CITIT', GROT, 40, ink, 150, 90, 'left', 'middle', letters=.06)
    d.save('bookmark', 'reading-ruler', 300)


@design
def rainy_window():
    d = Board(MARK, '#3d5a6c')
    cream, amber = '#f8eeda', '#ffd08a'

    def window(a):
        box(a, 0, 0, MWI, MHI, '#2c4352')
        box(a, 50, 50, 500, 1180, gradient(a, ('#5f8296', '#87a5b1', '#b9c6c4')))

        def out():
            for x, w_, h_ in ((40, 130, 420), (150, 150, 560), (310, 120, 380), (420, 160, 500)):
                box(a, x, 1230 - h_, w_, h_, '#4a6878')
                for u in range(2):
                    for v in range(4):
                        if a.r.random() < .55:
                            box(a, x + 24 + u * 52, 1230 - h_ + 40 + v * 84, 26, 38, amber, 3)
            for _ in range(70):
                x, y = a.r.uniform(50, 560), a.r.uniform(40, 1200)
                stroke(a, [(x, y), (x - 10, y + a.r.uniform(26, 60))], '#ffffff', 3, .55, soft=False)
        clipped(a, box_path(50, 50, 500, 1180), out)
        frame_of(a, 50, 50, 500, 1180, cream, 22)
        box(a, 290, 50, 20, 1180, cream)
        box(a, 50, 600, 500, 20, cream)
        box(a, 20, 1226, 560, 46, cream, 8)
        box(a, 0, 1272, MWI, 540, '#2c4352')
    d.art('Window', window, 0)
    paint(d, 'mug-heart', 200, 1236, 190, 'foot')
    paint(d, 'books-autumn', 440, 1236, 230, 'foot')
    d.ink('Plouă.', SURF, 140, amber, 300, 1340)
    d.ink('Ce noroc.', SURF, 110, cream, 300, d.last[3] + 24)
    d.ink('am carte', GARAMOND_IT, 64, cream, 300, 1690)
    d.save('bookmark', 'rainy-window', 300)


@design
def stained_glass():
    d = Board(MARK, '#1d1b22')
    colors = ('#c23b3b', '#e0a13a', '#2f6f9f', '#3f8f6a', '#7b4a94', '#e7c96a', '#4fa3b8', '#d9694a')
    cream = '#fbeecb'

    def glass(a):
        p = arch(50, 60, 500, 1240)

        def panes():
            box(a, 0, 0, MWI, MHI, '#2f6f9f')
            for r, n in ((620, 12), (430, 12), (250, 12)):
                for i in range(n):
                    t0, t1 = i * 360 / n + r / 9, (i + 1) * 360 / n + r / 9
                    q = [(300, 560)] + [polar(300, 560, t0 + (t1 - t0) * k / 8, r * 1.5 if r > 600 else r) for k in range(9)]
                    poly(a, q, colors[(i * 3 + int(r / 100)) % 8], '#1d1b22', 9)
            for i in range(8):
                a.path('M' + 'L'.join('%.1f %.1f' % v for v in (polar(300, 560, i * 45, 40), polar(300, 560, i * 45 + 20, 105), polar(300, 560, i * 45, 170), polar(300, 560, i * 45 - 20, 105))) + 'Z', cream, '#1d1b22', 8)
            disc(a, 300, 560, 52, '#e0a13a', '#1d1b22', 9)
            glow(a, 300, 560, 480, '#fff4cf', .35)
        clipped(a, p, panes)
        a.path(p, 'none', '#1d1b22', 20)
        a.path(arch(34, 44, 532, 1272), 'none', '#d9b25a', 6)
    d.art('Glass', glass, 0)
    d.ink('Lumina\nvine prin\npovești', GLOOCK, 120, cream, 300, 1370, spacing=-.12, maxw=500)
    d.save('bookmark', 'stained-glass', 300)


@design
def reading_robot():
    d = Board(MARK, '#ffe2d1')
    ink, blue, coral = '#2f3e55', '#4f8fb0', '#ee7f5a'

    def back(a):
        for i in range(8):
            for j in range(23):
                a.path('M%d %dh18m-9 -9v18' % (40 + i * 76, 50 + j * 80), 'none', '#f8c4a8', 5)
        box(a, 50, 90, 500, 640, '#ffffff', 40)
        a.path('M250 726h100l-50 70Z', '#ffffff')
        for k, l in enumerate((.35,)):
            box(a, 100, 640, 400, 30, '#f3e3da', 15)
            box(a, 100, 640, 400 * l, 30, coral, 15)
    d.art('Bubble', back, 0)
    paint(d, 'little-robot', 300, 1560, 500, 'foot')
    d.ink('Se încarcă\npovestea…', BALOO, 100, ink, 300, 170, spacing=-.25, maxw=420)
    d.ink('35% citit', GROT, 46, coral, 300, 590, v='middle')
    d.ink('Nu deconectați\ncititorul!', GROT, 62, blue, 300, 1620, spacing=.02, maxw=500)
    d.save('bookmark', 'reading-robot', 300)
