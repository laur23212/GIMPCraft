# Screens of a phone, covers of albums, films, stamps, a receipt: things that people know, with their own photos in them.
# make-more-templates.py reads this file, it does not run alone. PHOTOS is the folder that photos/make-looks.py fills.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: photos/make-looks.py
rules:   every photo is a frame, so that a click replaces it
agent:   claude-opus-5-6 | anthropic | 2026-12-31 | more templates | created
"""

INTER = 'Inter Display Black'


def turned(x, y, w, h, turn):
    """The corners of a box around x, y"""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    return [(x + u * w / 2 * c - v * h / 2 * s, y + u * w / 2 * s + v * h / 2 * c) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))]


def slanted(d, name, x, y, w, h, turn, paper=None, border=0, foot=0, focus=(.5, .5), gray=False):
    """A photo around x, y, on paper if there is one. The photo itself stays upright, as one replaces it"""
    if paper:
        def sheet(a):
            def draw():
                shade(a, -w / 2 - border, -h / 2 - border, w + 2 * border, h + 2 * border + foot, 0, 16, .2)
                box(a, -w / 2 - border, -h / 2 - border, w + 2 * border, h + 2 * border + foot, paper)
            at(a, x, y, draw, 1, turn)
        d.art('Paper', sheet, 0)
    points = turned(x, y, w, h, turn)
    x1, y1 = min(p[0] for p in points), min(p[1] for p in points)
    x2, y2 = max(p[0] for p in points), max(p[1] for p in points)
    return d.picture(name, x1, y1, math.ceil(x2 - x1), math.ceil(y2 - y1), points, focus=focus, gray=gray)


def barcode(a, x, y, w, h, color):
    at_ = 0
    while at_ < w - 9:
        bar = a.r.choice((3, 3, 5, 8))
        box(a, x + at_, y, bar, h, color)
        at_ += bar + a.r.choice((3, 4, 6, 9))


@design
def new_album():
    d = Board(POST, '#ffffff')
    names = ('kyoto-1', 'month-in-photos-5', 'plant-something-1', 'small-reminder-1', 'just-listed-1', 'travel-diary-1', 'top-ten-1', 'espresso', 'scrapbook-1')
    for i, name in enumerate(names):
        d.picture(name, i % 3 * 362, i // 3 * 452, 356, 446)
    d.art('Hearts', lambda a: [a.path(heart_path(40 + i % 3 * 362, 412 + i // 3 * 452, 15), '#ffffff') for i in (0, 2, 3, 6, 7, 8)], 0)

    def window(a):
        shade(a, 230, 460, 620, 400, 34, 20, .3)
        box(a, 230, 460, 620, 400, '#f4f3f6', 34)
        box(a, 270, 640, 540, 84, '#ffffff', 14, '#d5d3da', 2)
        box(a, 230, 762, 620, 2, '#d5d3da')
        box(a, 539, 762, 2, 98, '#d5d3da')
        box(a, 600, 656, 3, 52, '#2f7bf6')
    d.art('Window', window, 0)
    d.ink('New album', GROT, 46, '#17171c', 540, 500)
    d.ink('Give these photos a name.', GROT_TEXT, 31, '#4a4952', 540, 570)
    d.ink('The best summer', GROT_TEXT, 36, '#17171c', 294, 682, 'left', 'middle')
    d.ink('Cancel', GROT_TEXT, 36, '#2f7bf6', 385, 812, v='middle')
    d.ink('Keep', GROT, 36, '#2f7bf6', 695, 812, v='middle')
    d.save('instagram-post', 'new-album')


@design
def camera_screen():
    d = Board(STORY_PAGE, '#0b0b0d')
    d.picture('kyoto-1', 0, 190, 1080, 1340, focus=(.52, .5))

    def lines(a):
        for i in (1, 2):
            box(a, i * 360, 190, 2, 1340, '#ffffff', opacity=.4)
            box(a, 0, 190 + i * 447, 1080, 2, '#ffffff', opacity=.4)
    d.art('Lines', lines, 0)

    def focus(a):
        a.path(box_path(410, 700, 260, 260), 'none', '#ffd23f', 5)
        for x, y, w, h in ((537, 700, 5, 20), (537, 940, 5, 20), (410, 827, 20, 5), (650, 827, 20, 5)):
            box(a, x, y, w, h, '#ffd23f')
        disc(a, 730, 800, 15, '#ffd23f')
        sunrays(a, 730, 800, 8, 22, 34, '#ffd23f', .4)
    d.art('Focus', focus, 0)

    def buttons(a):
        for x, big in ((420, False), (540, True), (660, False)):
            disc(a, x, 1450, 46 if big else 36, '#0b0b0d', opacity=.6)
        disc(a, 540, 1755, 82, 'none', '#ffffff', 9)
        disc(a, 540, 1755, 66, '#ffffff')
        disc(a, 900, 1755, 56, '#26262b')
        a.path('M872 1745A30 30 0 0 1 926 1740', 'none', '#ffffff', 7)
        a.path('M928 1766A30 30 0 0 1 874 1771', 'none', '#ffffff', 7)
        poly(a, [(934, 1718), (934, 1748), (906, 1744)], '#ffffff')
        poly(a, [(866, 1793), (866, 1763), (894, 1767)], '#ffffff')
        bolt(a, 90, 110, 30, '#ffffff')
        disc(a, 990, 110, 30, 'none', '#ffd23f', 5)
        disc(a, 990, 110, 19, 'none', '#ffd23f', 4)
        disc(a, 990, 110, 7, '#ffd23f')
    d.art('Buttons', buttons, 0)
    d.ink('0.5', GROT_TEXT, 27, '#ffffff', 420, 1450, v='middle')
    d.ink('1x', GROT, 33, '#ffd23f', 540, 1450, v='middle')
    d.ink('3', GROT_TEXT, 27, '#ffffff', 660, 1450, v='middle')
    for word, x, on in (('SLOW', 120, 0), ('VIDEO', 325, 0), ('PHOTO', 540, 1), ('PORTRAIT', 780, 0), ('PANO', 1000, 0)):
        d.ink(word, GROT if on else GROT_TEXT, 32, '#ffd23f' if on else '#ffffff', x, 1592, v='middle')
    d.picture('month-in-photos-4', 124, 1699, 112, 112, 18)
    d.ink('Kyoto, before breakfast', EDIT_IT, 62, '#ffffff', 540, 110, v='middle')
    d.save('story', 'camera-screen')


@design
def lock_screen():
    d = Board(STORY_PAGE, '#101826')
    d.picture('look-up-1', 0, 0, 1080, 1920)
    d.ink('Thursday, 31 December', GROT_TEXT, 46, '#ffffff', 540, 250)
    d.ink('23:58', GROT, 290, '#ffffff', 540, 330, letters=-.02)
    rows = (('MUM', 'Did you eat?', '#34c36b', 'now'), ('THIS YEAR', 'I am leaving now. It was nice with you.', '#ff8a3d', '1 min'),
            ('NEXT YEAR', 'I am at the door. Bring cake?', '#8b5cf6', '2 min'))
    for i, (who, what, tone, when) in enumerate(rows):
        y = 1130 + i * 196

        def card(a):
            box(a, 56, y, 968, 172, '#f6f4fa', 40, opacity=.92)
            box(a, 90, y + 38, 96, 96, tone, 24)
            if i == 0:
                a.path(heart_path(138, y + 86, 30), '#ffffff')
            elif i == 1:
                twinkle(a, 138, y + 86, 38, '#ffffff', .2)
            else:
                a.path(star_path(138, y + 86, 36), '#ffffff')
        d.art('Message', card, 0)
        d.ink(who, GROT, 30, '#17171c', 218, y + 42, 'left')
        d.ink(when, GROT_TEXT, 28, '#6b6975', 984, y + 42, 'right')
        d.ink(what, GROT_TEXT, 36, '#2b2a33', 218, y + 92, 'left', maxw=770)

    def foot(a):
        for x in (150, 930):
            disc(a, x, 1800, 56, '#0b0f18', opacity=.55)
        poly(a, [(134, 1768), (166, 1768), (158, 1796), (158, 1834), (142, 1834), (142, 1796)], '#ffffff')
        box(a, 898, 1782, 64, 44, '#ffffff', 10)
        box(a, 916, 1772, 28, 16, '#ffffff', 5)
        disc(a, 930, 1804, 13, '#0b0f18')
        box(a, 380, 1880, 320, 10, '#ffffff', 5)
    d.art('Buttons', foot, 0)
    d.save('story', 'lock-screen')


@design
def selected_shots():
    d = Board(POST, '#efe9dc')
    ink = '#1d1b18'
    for name, x, y, w, h, focus in (('big-plan-1', 90, 330, 420, 540, (.3, .5)), ('slow-magazine-1', 560, 0, 420, 520, (.6, .3)),
                                    ('umbrellas', 560, 556, 420, 440, (.5, .5)), ('live-tonight-1', 90, 906, 420, 444, (.5, .35))):
        d.picture(name, x, y, w, h, focus=focus, gray=True)
    d.ink('Selected\nshots', EDIT_IT, 128, ink, 90, 84, 'left', spacing=-.34)
    d.ink('Twelve months,\nfour photos.\nThe rest was blurred.', GROT_TEXT, 27, ink, 560, 1040, 'left', spacing=.05)
    d.ink('YOUR NAME', GROT, 22, ink, 560, 1272, 'left', letters=.1)
    d.ink('2026', GROT, 22, ink, 980, 1272, 'right', letters=.1)
    d.save('instagram-post', 'selected-shots')


@design
def pile_of_prints():
    d = Board(POST, '#23211f')
    paper = '#f4f1ea'
    for name, x, y, turn, focus in (('thirty-days-1', 170, 190, -13, (.6, .3)), ('versus-2', 880, 150, 9, (.5, .2)), ('birthday-story-2', 120, 720, 8, (.5, .4)),
                                    ('month-in-photos-2', 960, 680, -8, (.5, .5)), ('new-episode-1', 210, 1210, -7, (.6, .3)), ('versus-1', 890, 1190, 12, (.5, .2)),
                                    ('month-in-photos-3', 545, 1290, 3, (.5, .5))):
        slanted(d, name, x, y, 360, 380, turn, paper, 24, 66, focus, True)
    slanted(d, 'birthday-story-1', 540, 600, 520, 560, -5, '#fffdf8', 34, 130, (.5, .35))
    d.art('Tape', lambda a: tape(a, 512, 288, 210, 62, '#f0c24b', -8), 0)
    d.ink('Happy birthday, you!', HAND, 78, '#23211f', 576, 996, v='middle', turn=-5)
    d.save('instagram-post', 'pile-of-prints')


@design
def slow_summer():
    d = Board(SQUARE, '#e9e6df')
    ink = '#1f2420'
    d.grain(.04)
    d.art('Shadow', lambda a: glow(a, 552, 600, 440, '#4a463c', .5), 0)
    d.picture('plant-something-1', 175, 205, 730, 730, 'ellipse', focus=(.5, .1))

    def hole(a):
        disc(a, 540, 570, 365, 'none', '#ffffff', 3, opacity=.7)
        disc(a, 540, 570, 116, '#f6f4ee', opacity=.55)
        disc(a, 540, 570, 66, '#e9e6df')
        disc(a, 540, 570, 66, 'none', '#b9b4a6', 3)
        for t in (-62, 118):
            p = [polar(540, 570, t + k, r) for k, r in ((-9, 118), (-9, 363), (9, 363), (9, 118))]
            poly(a, p, '#ffffff', opacity=.22)
    d.art('Disc', hole, 0)
    d.art('Tape', lambda a: tape(a, 838, 330, 230, 70, '#e8c46a', 44), 0)
    d.ink('Slow summer', 'Corinthia Bold', 270, ink, 540, 44, fit=900, turn=-4)
    d.ink('SIDE A', SPACE, 27, ink, 70, 990, 'left')
    d.ink('NINE SONGS FOR A WINDOW SEAT', SPACE, 27, ink, 540, 990)
    d.ink('2027', SPACE, 27, ink, 1010, 990, 'right')
    d.save('instagram-post', 'slow-summer')


@design
def echoes():
    d = Board(SQUARE, '#17171a')
    white = '#f7f5f0'
    d.picture('live-tonight-1', 0, 0, 1080, 1080, gray=True, focus=(.5, .4))
    d.art('Shade', lambda a: box(a, -20, 560, 1120, 560, gradient(a, ['#0c0c0e00', '#0c0c0e'], 90, (0, 560, 1080, 520))), 0).set_opacity(80)
    d.ink('ECHOES', 'Kaushan Script Regular', 300, white, 540, 720, fit=900, turn=-5)
    for x, text, align in ((60, 'YOUR NAME\nFIRST ALBUM', 'left'), (1020, 'ELEVEN SONGS\n41 MINUTES', 'right')):
        d.ink(text, GROT, 28, white, x, 60, align, spacing=.02)
    d.ink('For those who answer', EDIT_IT, 46, white, 540, 1000)
    d.save('instagram-post', 'echoes')


@design
def long_way_home():
    d = Board(SQUARE, '#0d0c0e')
    red = '#ff4a3d'
    d.grain(.05)
    d.art('Glow', lambda a: glow(a, 540, 470, 560, '#7a4a1c', .55), 0)
    d.picture('venice-by-night-1', 170, 190, 740, 540, 46, (10, '#29262b'), focus=(.5, .62))
    d.art('Lines', lambda a: [box(a, 170, 190 + i * 9, 740, 3, '#000000', opacity=.22) for i in range(60)], 0)
    d.ink('YOUR NAME', SPACE, 28, red, 70, 70, 'left')
    d.ink('VOL. 1', SPACE, 28, red, 1010, 70, 'right')
    d.ink('Long way', 'Kaushan Script Regular', 230, red, 60, 640, 'left', fit=720, turn=-7)
    d.ink('home', 'Kaushan Script Regular', 230, red, 1000, 800, 'right', fit=470, turn=-7)
    d.ink('songs for the last tram', TYPED, 32, '#f3e9da', 70, 985, 'left')
    d.save('instagram-post', 'long-way-home')


@design
def new_roots():
    d = Board(SQUARE, '#c9f23c')
    ink = '#0d1207'
    d.picture('acid-meadow', 60, 330, 960, 690, focus=(.5, .2))
    d.ink('NEW ROOTS', INTER, 200, ink, 540, 70, fit=960)
    d.ink('YOUR BAND', GROT, 34, ink, 62, 262, 'left')
    d.ink('STUDIO ALBUM', GROT, 34, ink, 540, 262)
    d.ink('2027', GROT, 34, ink, 1018, 262, 'right')

    def badge(a):
        a.path(burst_path(850, 850, 18, 118, 146), '#ff5cc8')
    d.art('Badge', badge, 0)
    d.ink('12\nnew\nsongs', GROT, 46, ink, 850, 850, v='middle', spacing=-.2, turn=10)
    d.art('Code', lambda a: (box(a, 96, 906, 250, 84, '#c9f23c'), barcode(a, 108, 918, 230, 60, ink)), 0, seed=5)
    d.save('instagram-post', 'new-roots')


@design
def admit_one():
    d = Board(POST, '#ff6b35')
    ink, cream = '#1c1330', '#fff4e0'
    d.art('Rays', lambda a: sunrays(a, 540, 675, 22, 0, 1100, '#ff7f4a', .5), 0)

    def ticket(a):
        def draw():
            d_ = 'M-380 -560H380V-50A46 46 0 0 0 380 42' + 'V560H-380V42A46 46 0 0 0 -380 -50Z'
            a.group(lambda: a.path(d_, '#1c1330', opacity=.25), 'translate(14 26)')
            a.path(d_, cream)
            for i in range(17):
                box(a, -322 + i * 39, -7, 22, 6, '#1c1330', 3)
        at(a, 540, 675, draw)
    d.art('Ticket', ticket, 0)
    d.picture('concert', 196, 151, 688, 420, 14, focus=(.5, .5))
    d.ink('ADMIT ONE', ANTON, 90, cream, 540, 546, v='foot', fit=620)
    d.ink('The Saturday\nBand', SOFT, 124, ink, 540, 720, spacing=-.3, maxw=650)
    d.ink('live in the old garage', SOFT_IT, 46, ink, 540, d.last[3] + 26)
    y = d.last[3] + 38
    for x, a, b in ((300, 'DATE', '9 March'), (540, 'DOORS', '19:00'), (780, 'SEAT', 'Any')):
        d.ink(a, SPACE, 22, '#a34a26', x, y, letters=.1)
        d.ink(b, SPACE, 38, ink, x, y + 34)
    d.art('Code', lambda a: barcode(a, 250, 1140, 580, 60, ink), 0, seed=9)
    d.save('instagram-post', 'admit-one')


@design
def mood_board():
    d = Board(POST, '#f6f2ea')
    ink = '#26302e'
    d.picture('travel-diary-1', 60, 60, 560, 620)
    d.picture('month-in-photos-1', 644, 60, 376, 300)
    d.picture('just-listed-1', 644, 384, 376, 296)
    d.picture('month-in-photos-8', 60, 704, 300, 380)
    d.picture('scrapbook-1', 384, 704, 636, 380, focus=(.5, .6))
    d.art('Tape', lambda a: (tape(a, 340, 58, 180, 54, '#e2b65a', -3), tape(a, 1000, 380, 150, 50, '#e2b65a', 44)), 0)
    tones = (('#2f8c93', 'Bay'), ('#c98a4b', 'Cliff'), ('#efe0bd', 'Straw'), ('#4c6b45', 'Pine'), ('#26302e', 'Night'))
    for i, (tone, name) in enumerate(tones):
        d.art(name, lambda a: disc(a, 108 + i * 104, 1176, 44, tone), 0)
        d.ink(name, GROT_TEXT, 24, ink, 108 + i * 104, 1238)
    d.ink('Slow coast', EDIT_IT, 130, ink, 1020, 1132, 'right', fit=400)
    d.ink('IDEAS FOR THE SUMMER ROOM', GROT, 23, ink, 1020, 1262, 'right', letters=.06)
    d.save('instagram-post', 'mood-board')


@design
def photo_booth():
    d = Board(STORY_PAGE, '#8f1d2c')

    def curtain(a):
        for i in range(12):
            x = i * 92 - 10
            box(a, x, -30, 92, 1990, gradient(a, ['#7a1624', '#b52a3b', '#8f1d2c'], 0, (x, 0, 92, 1920)))
    d.art('Curtain', curtain, 0)
    strips = ((296, -4, ('versus-1', 'thirty-days-1', 'versus-2', 'new-episode-1'), 'us'), (776, 5, ('lost-cat-1', 'month-in-photos-2', 'birthday-story-1', 'birthday-story-2'), 'also us'))
    for x, turn, names, word in strips:
        cx, cy, w, h = x, 900, 400, 1480

        def sheet(a):
            def draw():
                shade(a, -w / 2, -h / 2, w, h, 0, 22, .3)
                box(a, -w / 2, -h / 2, w, h, '#fbf8f1')
            at(a, cx, cy, draw, 1, turn)
        d.art('Strip', sheet, 0)
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        for i, name in enumerate(names):
            v = -h / 2 + 30 + 160 + i * 338
            slanted(d, name, cx - v * s, cy + v * c, 340, 320, turn, focus=(.5, .25), gray=True)
        v = h / 2 - 50
        d.ink(word, HAND, 92, '#23191a', cx - v * s, cy + v * c - 14, v='middle', turn=turn)
    d.ink('4 photos, 1 euro, no dignity', EDIT_IT, 76, '#ffe9d2', 540, 1760, maxw=960)
    d.save('story', 'photo-booth')


@design
def contact_sheet():
    d = Board(POSTER, '#0c0b0b')
    amber, red = '#f29a2e', '#ff3b2f'
    names = ('kyoto-1', 'big-plan-1', 'umbrellas', 'live-tonight-1', 'quiet-places-1', 'front-page-1', 'concert', 'lost-cat-1', 'plant-something-1',
             'brightroom', 'slow-magazine-1', 'espresso', 'just-listed-1', 'birthday-story-1', 'smallroom')
    top, high = 60, 462
    for row in range(5):
        y = top + row * (high + 14)

        def film(a):
            box(a, -20, y, W + 40, high, '#1d1a19')
            for i in range(30):
                for k in (y + 12, y + high - 40):
                    box(a, 18 + i * 60, k, 34, 28, '#0c0b0b', 7)
        d.art('Film', film, 0)
        for i in range(3):
            d.picture(names[row * 3 + i], 48 + i * 560, y + 58, 538, 346, focus=(.5, .35), gray=True)
            d.ink('%d' % (row * 3 + i + 1), SPACE, 22, amber, 60 + i * 560, y + 417, 'left', 'middle')
            d.ink('SAFETY FILM  400' if i % 2 == 0 else '%dA' % (row * 3 + i + 1), SPACE, 20, amber, 330 + i * 560, y + 48, 'left', 'middle')

    def pen(a):
        p = [(48 + 269 + 330 * math.cos(math.radians(t)), top + 476 + 231 + 225 * math.sin(math.radians(t)) + t * .05) for t in range(-100, 285, 24)]
        stroke(a, p, red, 13)
        q = top + 2 * 476 + 231
        stroke(a, [(1210, q - 140), (1400, q + 10), (1660, q + 150)], red, 13)
        stroke(a, [(1670, q - 150), (1430, q), (1200, q + 160)], red, 13)
        arrow(a, [(740, top + 476 + 520), (640, top + 476 + 500), (560, top + 476 + 440)], red, 11)
    d.art('Red pen', pen, 0)
    d.ink('this one!', HAND, 130, red, 930, top + 476 + 530, v='middle', turn=-5)
    d.save('poster', 'contact-sheet', 150)


@design
def greetings_by_post():
    d = Board(POSTER, '#e9d9bd')
    ink, blue = '#22303c', '#2d5d7b'
    d.grain(.05)
    stamps = (('kyoto-1', '#c8402c', 'KYOTO'), ('travel-diary-1', '#24808a', 'THE COAST'), ('venice-by-night-1', '#23355c', 'VENICE'), ('month-in-photos-1', '#4c7a4a', 'THE LAKE'),
              ('look-up-1', '#5a3d78', 'THE STARS'), ('scrapbook-1', '#c98a2b', 'THE FIELDS'))
    w, h = 470, 600
    for i, (name, tone, word) in enumerate(stamps):
        x, y = 112 + i % 3 * 530, 770 + i // 3 * 690

        def stamp(a):
            shade(a, x + 8, y + 8, w - 16, h - 16, 0, 12, .16)
            box(a, x, y, w, h, '#fdfaf1')
            nx, ny = 13, 17
            for k in range(nx + 1):
                for v in (y, y + h):
                    disc(a, x + k * w / nx, v, 11, '#e9d9bd')
            for k in range(ny + 1):
                for v in (x, x + w):
                    disc(a, v, y + k * h / ny, 11, '#e9d9bd')
        d.art('Stamp', stamp, 0)
        d.picture(name, x + 38, y + 38, w - 76, h - 160)
        d.ink(word, SAIRA, 58, tone, x + 40, y + h - 72, 'left', 'middle', maxw=270)
        d.ink('%d' % (20 + i * 5), GLOOCK, 72, tone, x + w - 40, y + h - 72, 'right', 'middle')

    def mark(a):
        for r in (190, 176, 112):
            disc(a, 1290, 710, r, 'none', blue, 7)
        for i in range(5):
            stroke(a, [(1490 + k * 40, 630 + i * 38 + (14 if k % 2 else -14)) for k in range(8)], blue, 8)
    d.art('Postmark', mark, 0).set_opacity(80)
    d.ink('31 DEC\n2026', SAIRA, 72, blue, 1290, 710, v='middle', spacing=-.25)
    d.ink('Wish you', GLOOCK, 300, ink, 112, 170, 'left', fit=1100)
    d.ink('were here', EDIT_IT, 300, '#c8402c', 112, d.last[3] + 26, 'left', fit=960)
    d.ink('SIX PLACES WE STILL TALK ABOUT', SPACE, 40, ink, 112, 2290, 'left')
    d.ink('YOUR NAMES', SPACE, 40, ink, W - 112, 2290, 'right')
    d.rect(112, 2250, W - 224, 5, ink, 'Line')
    d.save('poster', 'greetings-by-post', 150)


@design
def good_day_receipt():
    d = Board(POSTER, '#f5a3b8')
    ink = '#2a2527'
    x, y, w, h = 387, 250, 980, 1960

    def paper(a):
        n = 28
        foot = ''.join('L%.1f %.1f' % (x + w - (i + .5) * w / n, y + h + 26) + 'L%.1f %.1f' % (x + w - (i + 1) * w / n, y + h) for i in range(n))
        top = ''.join('L%.1f %.1f' % (x + (i + .5) * w / n, y - 26) + 'L%.1f %.1f' % (x + (i + 1) * w / n, y) for i in range(n))
        d_ = 'M%.1f %.1f' % (x, y) + top + 'V%.1f' % (y + h) + foot + 'Z'
        a.group(lambda: a.path(d_, '#7a2f45', opacity=.28), 'translate(22 34)')
        a.path(d_, '#fdfbf6')
    d.art('Paper', paper, 0)
    left, right = x + 80, x + w - 80
    d.ink('ONE GOOD DAY', ANTON, 150, ink, W / 2, y + 90, fit=w - 160)
    d.ink('Sunday, no alarm\nTable by the window', TYPED, 44, ink, W / 2, d.last[3] + 44, spacing=.05)

    def dashes(row):
        d.art('Line', lambda a: [box(a, left + i * 28, row, 16, 4, ink) for i in range(int((right - left) / 28) + 1)], 0)
    y1 = d.last[3] + 50
    dashes(y1)
    items = (('1  Long breakfast', '3 h'), ('2  Coffees', 'free'), ('1  Walk, no phone', '40 min'), ('6  Bad jokes', '0.00'), ('1  Nap', 'worth it'), ('1  Call to mum', 'late'),
             ('3  Pages of a book', '12 min'), ('1  Dinner with you', 'yes'))
    d.ink('\n'.join(i[0] for i in items), TYPED, 54, ink, left, y1 + 60, 'left', spacing=.75)
    d.ink('\n'.join(i[1] for i in items), TYPED, 54, ink, right, y1 + 60, 'right', spacing=.75)
    y1 = d.last[3] + 64
    dashes(y1)
    d.ink('TOTAL', ANTON, 104, ink, left, y1 + 54, 'left')
    d.ink('ENOUGH', ANTON, 104, ink, right, y1 + 54, 'right')
    y1 = d.last[3] + 54
    dashes(y1)
    d.ink('No refunds. Please come again.', TYPED, 40, ink, W / 2, y1 + 50, maxw=w - 160)
    d.art('Code', lambda a: barcode(a, left, y1 + 140, w - 160, 150, ink), 0, seed=11)
    d.art('Heart', lambda a: a.path(heart_path(x + w - 40, y + 20, 92, 14), 'none', '#e5254f', 12), 0)
    d.save('poster', 'good-day-receipt', 150)


@design
def the_fox_who_stayed():
    d = Board(POSTER, '#20302f')
    cream, sun = '#f6e7cd', '#f2562f'
    d.picture('quiet-places-1', 0, 0, W, H, focus=(.4, .5))
    d.art('Color', lambda a: box(a, -30, -30, W + 60, H + 60, gradient(a, ['#0f2a33', '#2c5a57', '#e79a5b', '#1a1512'], 90, (0, 0, W, H))), 0).set_opacity(62)
    d.art('Sun', lambda a: disc(a, W / 2, 1180, 470, sun), 0)

    def ground(a):
        a.path(smooth([(-60, 1890), (300, 1850), (800, 1850), (1300, 1826), (W + 60, 1880)]) + 'V%dH-60Z' % (H + 60), '#14110f')
        for i in range(320):
            gx = a.r.uniform(-20, W + 20)
            a.line([(gx, 1910), (gx + a.r.uniform(-16, 16), 1880 - a.r.uniform(20, 110))], 9, 2, '#14110f')
    d.place('wild-1', 400, 1050, 1000, shadow=(0, 0, '#ffb27a', 24, .5))
    d.art('Ground', ground, 0, seed=4)
    d.ink('THE FOX', GOTHIC, 520, cream, W / 2, 210, fit=1180)
    d.ink('WHO STAYED', GOTHIC, 300, cream, W / 2, d.last[3] + 40, fit=1180)
    d.ink('Some doors are left open on purpose', EDIT_IT, 74, cream, W / 2, 110)
    credits = ('YOUR STUDIO PRESENTS  A FILM BY YOUR NAME  “THE FOX WHO STAYED”  WITH A FOX  A HOUSE  AND ONE LONG WINTER\n'
               'MUSIC BY THE NEIGHBOR  COSTUMES BY NATURE  CATERING BY GRANDMA  WRITTEN AND DIRECTED BY YOUR NAME')
    d.ink(credits, GOTHIC, 62, '#c9b79c', W / 2, 2090, maxw=1500, spacing=.05)
    d.ink('IN YOUR KITCHEN THIS FRIDAY', GOTHIC, 110, cream, W / 2, 2260, letters=.05)
    d.save('poster', 'the-fox-who-stayed', 150)


@design
def game_day():
    d = Board(POSTER, '#1636d6')
    white, lime = '#ffffff', '#d8ff3e'

    def back(a):
        poly(a, [(-40, 1720), (W + 40, 760), (W + 40, 2540), (-40, 2540)], lime)
        halftone(a, 0, 0, W, 1300, 34, '#2b52ff', 90, .6)
        for i in range(4):
            poly(a, [(-40, 1600 - i * 62), (W + 40, 640 - i * 62), (W + 40, 660 - i * 62), (-40, 1620 - i * 62)], white)
    d.art('Lines', back, 0)
    d.ink('GAME', SPEED, 800, white, W / 2 - 40, 110, fit=1520)
    d.ink('DAY', SPEED, 800, white, W / 2 + 60, d.last[3] + 36, fit=1180)
    d.place('walk-it-off-1', 400, 1120, 960, turn=-14, shadow=(26, 46, '#0a1650', 40, .5))
    d.ink('STREET FIVE', SPEED, 130, '#1636d6', 100, 2090, 'left')
    d.ink('vs', SPEED, 90, '#1636d6', 100, 2212, 'left')
    d.ink('THE COUSINS', SPEED, 130, '#1636d6', 220, 2200, 'left')
    d.ink('SAT 17:00', SPEED, 130, '#1636d6', W - 100, 2090, 'right')
    d.ink('School yard. Bring water.', GROT, 50, '#1636d6', W - 100, 2226, 'right')
    d.save('poster', 'game-day', 150)


@design
def cat_not_impressed():
    d = Board(POSTER, '#dcd6ca')
    ink = '#2a2723'

    def wall(a):
        box(a, -40, 2180, W + 80, 340, '#a98a6a')
        box(a, -40, 2130, W + 80, 60, '#f1ede4')
        glow(a, W / 2, 700, 1050, '#fff8e8', .9)
        for i in range(7):
            box(a, -40, 2196 + i * 52, W + 80, 3, '#8f7355')
    d.art('Wall', wall, 0)

    def frame(a):
        shade(a, 347, 250, 1060, 1280, 0, 40, .22)
        box(a, 347, 250, 1060, 1280, '#b98a3c')
        box(a, 361, 264, 1032, 1252, '#e0b765')
        box(a, 393, 296, 968, 1188, '#94692a')
        box(a, 405, 308, 944, 1164, '#f8f5ee')
    d.art('Frame', frame, 0)
    d.picture('lost-cat-1', 505, 408, 744, 964)

    def label(a):
        shade(a, 1010, 1660, 480, 300, 0, 10, .16)
        box(a, 1010, 1660, 480, 300, '#fffefa')
    d.art('Label', label, 0)
    d.ink('Cat, Not Impressed', GROT, 42, ink, 1046, 1700, 'left', maxw=410)
    d.ink('2026', GROT_TEXT, 32, ink, 1046, 1758, 'left')
    d.ink('Fur and attitude on sofa.\nGift of the neighbors, who\nnever came to pick it up.', GROT_TEXT, 30, '#5a554d', 1046, 1816, 'left', spacing=.06)
    d.save('poster', 'cat-not-impressed', 150)


@design
def four_moods():
    d = Board(POSTER, '#fff3dc')
    ink = '#1b1464'
    for i in range(4):
        d.picture('pop-cat-%d' % (i + 1), 70 + i % 2 * 817, 70 + i // 2 * 860, 797, 840, focus=(.5, .3))
    d.ink('FOUR MOODS', ANTON, 300, ink, W / 2, 1850, fit=W - 140)
    d.ink('hungry, hungry, asleep, hungry', SOFT_IT, 80, '#f2388f', W / 2, d.last[3] + 44, maxw=W - 140)
    d.save('poster', 'four-moods', 150)


@design
def vision_board():
    d = Board(POSTER, '#f5f0e6')
    names = ('kyoto-1', 'small-reminder-1', 'espresso', 'plant-something-1', 'top-ten-1', 'just-listed-1', 'look-up-1', 'birthday-story-1',
             'scrapbook-1', 'month-in-photos-5', 'travel-diary-1', 'month-in-photos-9', 'month-in-photos-6', 'concert', 'month-in-photos-8', 'venice-by-night-1',
             'month-in-photos-1', 'month-in-photos-3', 'brightroom', 'winter-letter-1')
    w, h, gap = 402, 463, 22
    x0, y0 = (W - 4 * w - 3 * gap) / 2, (H - 5 * h - 4 * gap) / 2
    for i, name in enumerate(names):
        d.picture(name, x0 + i % 4 * (w + gap), y0 + i // 4 * (h + gap), w, h)

    def label(a):
        shade(a, 437, 945, 880, 590, 0, 20, .22)
        box(a, 437, 945, 880, 590, '#fffdf8')
        a.path(box_path(465, 973, 824, 534), 'none', '#b5532f', 4)
    d.art('Label', label, 0)
    d.ink('2027', GLOOCK, 300, '#b5532f', W / 2, 1040, fit=620)
    d.ink('less hurry, more of this', EDIT_IT, 84, '#2a2723', W / 2, d.last[3] + 60, maxw=720)
    d.save('poster', 'vision-board', 150)


@design
def our_song():
    d = Board(POSTER, '#3a1730')
    cream, rose = '#ffeedd', '#ff8fa3'
    d.art('Glow', lambda a: (glow(a, 300, 300, 1100, '#a3365a', .7), glow(a, 1600, 2200, 1000, '#d9643a', .5)), 0)
    d.picture('scrapbook-1', 177, 170, 1400, 1300, 40, focus=(.5, .4))
    d.ink('Anna & Matei', GROT, 128, cream, 177, 1560, 'left', maxw=1160)
    d.ink('The song from the car, summer of 2019', GROT_TEXT, 56, '#e5b9b5', 177, 1716, 'left', maxw=1200)
    d.art('Heart', lambda a: a.path(heart_path(1500, 1630, 62), rose), 0)

    def bar(a):
        box(a, 177, 1862, 1400, 14, '#ffffff', 7, opacity=.28)
        box(a, 177, 1862, 830, 14, cream, 7)
        disc(a, 1007, 1869, 24, cream)
        disc(a, W / 2, 2130, 118, cream)
        for x in (836, 890):
            box(a, x, 2076, 30, 108, '#3a1730', 6)
        for side in (-1, 1):
            c = W / 2 + side * 300
            for k in (0, 1):
                poly(a, [(c + side * (k * 56 - 56), 2080), (c + side * (k * 56 + 2), 2130), (c + side * (k * 56 - 56), 2180)], cream)
            box(a, c + side * 62 - 7, 2080, 14, 100, cream, 4)
    d.art('Buttons', bar, 0)
    d.ink('2:14', GROT_TEXT, 42, '#e5b9b5', 177, 1910, 'left')
    d.ink('for ever', GROT_TEXT, 42, '#e5b9b5', 1577, 1910, 'right')
    d.ink('Turn it up, we are nearly there', EDIT_IT, 84, cream, W / 2, 2320, maxw=1300)
    d.save('poster', 'our-song', 150)


@design
def grandmas_recipe():
    d = Board(CARD, '#fbf3e3')
    ink, tomato, blue = '#2b2a33', '#cf3f28', '#3d64a8'
    d.art('Cloth', lambda a: ([box(a, i * 100, -30, 50, 760, blue, opacity=.5) for i in range(16)], [box(a, -30, i * 100, 1560, 50, blue, opacity=.5) for i in range(8)]), 0)
    d.art('Paper', lambda a: a.path(wavy_edge(), '#fbf3e3'), 0)
    d.place('pasta-thursday-1', 400, 60, 700, shadow=(10, 26, '#20304f', 34, .45))
    d.ink('Mussels on Thursday', SOFT, 150, tomato, 750, 850, fit=1220)
    d.ink('from the kitchen of Grandma Ileana', HAND, 66, blue, 750, d.last[3] + 30)
    y = d.last[3] + 70
    d.ink('YOU NEED', GROT, 38, tomato, 140, y, 'left', letters=.1)
    d.ink('400 g spaghetti\n1 kg mussels\n4 cloves of garlic\n2 tomatoes\nA glass of white wine\n(one for you, too)\nParsley, a lot', GARAMOND, 54, ink, 140, y + 74, 'left', spacing=.12)
    d.ink('THEN', GROT, 38, tomato, 730, y, 'left', letters=.1)
    d.ink('Fry the garlic until the\nneighbors ask. Tomatoes in,\nwine in, five minutes.\nMussels in, lid on. Those\nthat stay closed go out.\nMix with the pasta, shout\n“it is ready” twice.', GARAMOND, 54, ink, 730, y + 74, 'left', spacing=.12)
    d.rect(676, int(y), 4, 640, '#e0cfae', 'Line')
    d.ink('For four, or for two who are in love', HAND, 62, blue, 750, 1980, v='middle')
    d.save('card', 'grandmas-recipe', 300)


def wavy_edge():
    p = [(-40 + i * 60, 720 + (16 if i % 2 else -16)) for i in range(28)]
    return smooth(p) + 'V2160H-40Z'
