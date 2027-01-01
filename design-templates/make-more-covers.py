# Covers of magazines, books, notebooks, albums and podcasts. make-more-templates.py reads this file,
# it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: pictures/SOURCES.md tells who made the photos and the paintings
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | covers, tickets, banners and more | created
"""

MAGAZINE = (1654, 2205)         # 21 x 28 cm at 200 dpi
BOOK = (1600, 2400)             # 2 : 3
COVER = (1500, 1500)


# ---- magazines ----

@design
def aloud_magazine():
    d = Board(MAGAZINE, '#d9ff3f')
    w, h = MAGAZINE
    ink = '#111111'
    d.grain(.04)
    d.ink('ALOUD', ANTON, 900, ink, w / 2, 130, fit=w - 120)
    d.place('kind-of-cool-1', -40, 745, 1740)
    d.rule(w / 2, 70, w - 120, ink, 4)
    for x, text, align in ((60, 'ISSUE 12', 'left'), (w / 2, 'FOR PEOPLE WHO INTERRUPT', 'center'), (w - 60, '8 €', 'right')):
        d.ink(text, SPACE, 30, ink, x, 30, align)
    d.ink('Say it\nlouder', EDIT_IT, 270, '#ff3d1f', 60, h - 70, 'left', 'foot', spacing=-.26)
    d.ink('HOW TO BE\nHEARD IN A\nFULL ROOM', SAIRA, 60, ink, 62, 930, 'left', spacing=-.14)
    d.ink('The woman who\nsaid no twelve\ntimes, politely', GROT, 46, ink, w - 60, 930, 'right', spacing=-.08)
    d.art('Seal', lambda a: a.path(burst_path(w - 250, h - 250, 20, 158, 186), '#ff3d1f'), 0)
    d.ink('40 pages\nof good\nquestions', GROT, 46, '#ffffff', w - 250, h - 250, v='middle', spacing=-.1)
    d.save('cover', 'aloud-magazine', 200)


@design
def elsewhere_magazine():
    d = Board(MAGAZINE, '#a92a14')
    w, h = MAGAZINE
    cream = '#fff4e4'
    d.full('kyoto-1', (.5, .5))
    d.art('Shade', lambda a: (glow(a, w / 2, -60, 1300, '#2a0703', 1, 760), glow(a, 300, h + 60, 1400, '#1a0402', 1, 1000)), 0)
    d.ink('Elsewhere', GLOOCK, 400, cream, w / 2, 150, fit=w - 150)
    d.ink('SLOW TRAVEL · AUTUMN 2027', SANS, 34, cream, 84, 80, 'left', letters=.2)
    d.ink('9 €', SANS, 34, cream, w - 84, 80, 'right', letters=.1)
    d.ink('Kyoto before\nbreakfast', EDIT_IT, 190, cream, 84, 1440, 'left', spacing=-.22)
    d.ink('Ten thousand gates, one vending\nmachine and nobody else awake', GROT_TEXT, 46, cream, 90, 1880, 'left', spacing=.02)
    d.rule(84 + (w - 168) / 2, 2030, w - 168, cream, 2)
    for x, text, align in ((84, 'Trains with\na view', 'left'), (w / 2, 'Packing one\nbag for two', 'center'), (w - 84, 'The art of\ngetting lost', 'right')):
        d.ink(text, GROT_TEXT, 36, cream, x, 2064, align, spacing=-.04)
    d.save('cover', 'elsewhere-magazine', 200)


@design
def garden_journal():
    d = Board(MAGAZINE, '#f3ead9')
    w, h = MAGAZINE
    green, red = '#23402f', '#c0392b'
    d.grain(.03)
    d.rect(70, 70, w - 140, h - 140, '#e7dcc4', 'Panel')
    d.ink('The Quiet', EDIT, 190, green, 130, 140, 'left')
    d.ink('Gardener', EDIT, 420, green, w / 2, 300, fit=w - 260, letters=-.02)
    d.place('tulip-cut', 420, 650, 900, shadow=(14, 20, '#4a3a20', 22, .28))
    d.ink('SPRING', SANS, 40, green, 130, 760, 'left', letters=.3)
    d.ink('Nº 4', EDIT_IT, 120, red, 130, 820, 'left')
    d.ink('Bulbs that\ncome back', EDIT_IT, 96, green, 130, 1560, 'left', spacing=-.16)
    d.ink('and how to thank them', GROT_TEXT, 34, green, 134, 1800, 'left')
    d.ink('Talking\nto moss', EDIT_IT, 96, green, w - 130, 1180, 'right', spacing=-.16)
    d.ink('It listens, slowly', GROT_TEXT, 34, green, w - 134, 1425, 'right')
    d.save('cover', 'quiet-gardener', 200)


# ---- books ----

@design
def storm_novel():
    d = Board(BOOK, '#1d2b33')
    w, h = BOOK
    cream = '#fbf3e2'
    d.full('homer-sea', (.42, .5))
    d.art('Shade', lambda a: glow(a, w / 2, h + 80, 1300, '#0e1a20', 1, 560), 0)
    d.rect(150, 250, w - 300, 830, cream, 'Label')
    d.art('Lines', lambda a: (box(a, 176, 276, w - 352, 778, 'none', 0, '#1d3a46', 3), box(a, 188, 288, w - 376, 754, 'none', 0, '#1d3a46', 1.4)), 0)
    d.ink('YOUR NAME', SANS, 46, '#1d3a46', w / 2, 350, letters=.3)
    d.ink('After', GLOOCK, 260, '#b8432a', w / 2, 480)
    d.ink('the weather', EDIT_IT, 210, '#1d3a46', w / 2, 730, maxw=1120)
    d.ink('A NOVEL', SANS, 36, '#1d3a46', w / 2, 965, letters=.34)
    d.ink('“I read it on the train and missed my stop.”', EDIT_IT, 62, cream, w / 2, 2190, shadow=(0, 2, '#0e1a20', 12, .8))
    d.ink('A READER, STILL ON THE TRAIN', SANS, 28, cream, w / 2, 2280, letters=.2, shadow=(0, 2, '#0e1a20', 12, .8))
    d.save('cover', 'storm-novel', 200)


@design
def star_novel():
    d = Board(BOOK, '#0c1626')
    w, h = BOOK
    gold, white = '#ffd98a', '#ffffff'
    d.full('look-up-1', (.5, 0))
    d.art('Orbit', lambda a: (arcs(a, w / 2, 1010, 430, 66, 5, '#ffe9bd', 3), disc(a, w / 2, 1010, 330, gradient(a, ['#ffe4a8', '#f2925a', '#c9486b'], 60, (470, 680, 660, 660))),
                              disc(a, *polar(w / 2, 1010, -38, 496), 30, white), disc(a, *polar(w / 2, 1010, 148, 628), 46, '#8fd0ff'), disc(a, *polar(w / 2, 1010, 60, 694), 20, gold)), 0)
    d.ink('EVERYTHING', BEBAS, 400, white, w / 2, 150, fit=w - 260, letters=.02)
    d.ink('above us', EDIT_IT, 340, white, w / 2, 860, fit=900)
    d.ink('YOUR NAME', BEBAS, 130, white, w / 2, 2130, letters=.16)
    d.ink('Book one of probably three', GROT_TEXT, 46, gold, w / 2, 2270)
    d.save('cover', 'star-novel', 200)


@design
def night_garden_book():
    d = Board(BOOK, '#10201c')
    w, h = BOOK
    gold, cream = '#d8b063', '#f6ead0'

    def plants(a):
        for k, s in ((54, 7), (76, 2.5)):
            box(a, k, k, w - 2 * k, h - 2 * k, 'none', 26, gold, s)

        def half():
            for x, y, t, n in ((110, 2300, -70, 9), (330, 2340, -84, 8), (560, 2350, -96, 6)):
                p = [(x, y), polar(x, y, t, 420), polar(x, y, t - 12, 820)]
                a.sprig(p, '#3f6b55', 170, n, .34, 46, thick=9)
            for x, y, t in ((250, 1640, -60), (160, 1160, -80)):
                a.sprig([(90, y + 500), (150, y + 250), (x, y)], '#2f5646', 130, 9, .36, 44, thick=8)
            a.sprig([(110, 110), (360, 210), (620, 170)], '#3f6b55', 130, 9, .34, 48, thick=8)
            a.sprig([(110, 130), (190, 420), (130, 760)], '#2f5646', 130, 9, .34, 48, thick=8)
        a.mirrored(half)
        for x, y, s, c in ((270, 1830, 190, '#e8615a'), (w - 290, 1790, 170, '#f0a24a'), (560, 2070, 150, '#f4d7c0'), (w - 560, 2090, 170, '#e8615a'), (800, 2210, 130, '#f0a24a')):
            a.cosmos(x, y, s, c)
        for x, y, s in ((150, 1500, 80), (w - 170, 1440, 86), (250, 300, 84), (w - 260, 290, 90)):
            a.daisy(x, y, s)
        disc(a, w / 2, 470, 150, cream)
        disc(a, w / 2 + 66, 440, 132, '#10201c')
        for x, y, r in ((560, 380, 22), (1060, 360, 26), (980, 560, 16), (620, 600, 15), (460, 520, 12), (1160, 520, 14)):
            twinkle(a, x, y, r * 1.6, gold)
        for x, y, t in ((440, 1480, 20), (1180, 1560, -25)):
            for fx in (1, -1):
                a.leaf(x, y, t - 90 + fx * 52, 92, cream, .7, .1, half=False)
                a.leaf(x, y, t - 90 + fx * 120, 62, gold, .7, .1, half=False)
            a.line([polar(x, y, t - 90, 34), polar(x, y, t + 90, 40)], 9, 5, gold)
    d.art('Plants', plants, 1.0, seed=8)
    d.ink('The garden', GLOOCK, 250, cream, w / 2, 790, maxw=1120)
    d.ink('after ten', EDIT_IT, 250, gold, w / 2, 1060)
    d.ink('YOUR NAME', SANS, 52, cream, w / 2, 1390, letters=.3)
    d.save('cover', 'garden-after-ten', 200)


@design
def bear_book():
    d = Board((2000, 2000), '#16305a')
    w, h = 2000, 2000

    def night(a):
        box(a, -40, -40, w + 80, h + 80, gradient(a, ['#132a52', '#27508a', '#5b8cc0']))
        for i in range(70):
            x, y = a.r.uniform(60, w - 60), a.r.uniform(60, 1300)
            disc(a, x, y, a.r.uniform(3, 8), '#fff3c9', opacity=.8)
        for x, y, r in ((220, 700, 46), (1800, 260, 54), (1720, 900, 36), (160, 240, 34)):
            twinkle(a, x, y, r, '#fff3c9')
        hills(a, 1560, 90, '#2d6a63', 4, h + 60)
        hills(a, 1690, 80, '#3d8a6c', 3, h + 60, 1.4)
        glow(a, 1290, 1150, 520, '#fff0b0', .7)
        disc(a, 1290, 1150, 270, '#ffe9a3')
        for x, y, r in ((1190, 1080, 46), (1370, 1230, 58), (1390, 1040, 30), (1230, 1270, 26)):
            disc(a, x, y, r, '#f2d27c')
        fir(a, 190, 1600, 330, '#1e4f4b')
        fir(a, 390, 1700, 240, '#266058')
        fir(a, 1830, 1640, 300, '#1e4f4b')
        # the bear sits with its back to the hill, and holds the moon
        a.shape([(620, 1880), (590, 1620), (700, 1440), (860, 1400), (1010, 1470), (1070, 1650), (1060, 1880)], '#8f5c3c')
        a.shape([(740, 1860), (730, 1680), (840, 1580), (950, 1680), (950, 1860)], '#c08a5e')
        a.line([(1000, 1560), (1130, 1480), (1210, 1390)], 120, 96, '#7d4e32')
        disc(a, 1216, 1384, 52, '#7d4e32')
        disc(a, 700, 1880, 92, '#7d4e32', ry=66)
        disc(a, 990, 1880, 92, '#7d4e32', ry=66)
        bear(a, 840, 1260, 230, '#8f5c3c')
    d.art('Night', night, 0, seed=4)
    d.ink('The bear who', PUFF, 170, '#ffffff', w / 2, 180, maxw=1500)
    d.ink('borrowed the moon', PUFF, 220, '#ffd35c', w / 2, 400, maxw=1760)
    d.ink('written by YOUR NAME, drawn on a Sunday', BALOO, 62, '#ffffff', w / 2, 700, maxw=1500)
    d.save('cover', 'bear-and-moon', 200)


@design
def peach_cookbook():
    d = Board(BOOK, '#f6e7cf')
    w, h = BOOK
    red, ink = '#b5382a', '#3a2115'
    d.picture('peaches', 0, 0, w, 1560, focus=(.5, .42))
    d.art('Band', lambda a: torn(a, -30, 1250, w + 60, 1200, '#fdf4e3', '#ffffff', 12, 't'), 0, seed=3)
    d.ink('Ripe', SOFT, 560, red, 90, 1350, 'left', fit=980)
    d.ink('enough', SURF, 240, ink, w - 100, 1660, 'right')
    d.ink('Eighty recipes for fruit\nthat waited for you', GROT_TEXT, 62, ink, 100, 2010, 'left')
    d.rule(w / 2, 2222, w - 200, ink, 3)
    d.ink('YOUR NAME', SAIRA, 66, ink, 100, 2264, 'left', letters=.08)
    d.ink('SUMMER KITCHEN', SAIRA, 66, red, w - 100, 2264, 'right', letters=.08)
    d.save('cover', 'ripe-cookbook', 200)


@design
def notebook_cover():
    d = Board(BOOK, '#2442c8')
    w, h = BOOK
    cream = '#fbf3df'

    def label(a):
        for i in range(-3, 26):
            poly(a, [(0, i * 130), (w, i * 130 - 520), (w, i * 130 - 455), (0, i * 130 + 65)], '#2f50dd')
        box(a, 0, 0, 150, h, '#ff5a36')
        box(a, 150, 0, 10, h, dark('#2442c8', .3), opacity=.5)
        shade(a, 400, 520, 960, 720, 40)
        box(a, 400, 520, 960, 720, cream, 40)
        box(a, 430, 550, 900, 660, 'none', 24, '#ff5a36', 7)
        for y in (1005, 1090, 1175):
            a.path('M500 %dH1260' % y, 'none', '#2442c8', 3, .5)
    d.art('Label', label, 0)
    d.ink('IDEAS', ANTON, 260, '#2442c8', 880, 590, tall=210)
    d.ink('and shopping lists', SURF, 76, '#ff5a36', 880, 825)
    d.ink('Name:', HAND, 62, '#1b2148', 500, 958, 'left')
    d.ink('Started:', HAND, 62, '#1b2148', 500, 1043, 'left')
    d.ink('Lost, please call:', HAND, 62, '#1b2148', 500, 1128, 'left')
    d.save('cover', 'ideas-notebook', 200)


# ---- for the ears ----

@design
def afterglow_album():
    d = Board(COVER, '#141018')
    d.full('live-tonight-1', (.5, .4), gray=True)
    d.art('Light', lambda a: (glow(a, 220, 1320, 900, '#ff5a3c', .75), glow(a, 1380, 240, 760, '#7a3cff', .6)), 0)
    d.dress(d.ink('afterglow', BLACK, 300, '#ff8a3c', 750, 1040, fit=1240, letters=-.02), 'AURA')
    d.ink('YOUR NAME', SPACE, 38, '#ffffff', 80, 80, 'left', letters=.04)
    d.ink('EIGHT SONGS FOR THE NIGHT BUS', SPACE, 38, '#ffffff', 1420, 80, 'right', letters=.04)
    d.save('cover', 'afterglow-album')


@design
def kitchen_playlist():
    d = Board(COVER, '#ffc42e')
    red, ink = '#e4402a', '#2a1710'

    def tiles(a):
        checker(a, 0, 1125, 12, 3, 125, '#fff7e6')
        for j in range(3):
            for i in range(12):
                if (i + j) % 2:
                    box(a, i * 125, 1125 + j * 125, 125.3, 125.3, red)
        box(a, 0, 1105, 1500, 22, ink)
    d.ink('Songs for', SURF, 150, ink, 90, 110, 'left')
    d.ink('STIRRING', ANTON, 500, red, 750, 280, fit=1320)
    d.place('on-air-1', 300, 540, 900, shadow=(10, 22, '#7a3a00', 26, .4))
    d.art('Tiles', tiles, 0)
    d.art('Seal', lambda a: a.path(burst_path(1250, 900, 18, 140, 164), ink), 0)
    d.ink('3 HOURS\nno skips', GROT, 46, '#ffc42e', 1250, 900, v='middle', spacing=-.06)
    d.save('cover', 'kitchen-playlist')


@design
def awkward_podcast():
    d = Board(COVER, '#5b2be0')
    d.art('Rays', lambda a: (sunrays(a, 750, 900, 24, 0, 1300, '#6b3cf0', .5), disc(a, 610, 960, 590, '#ff7ab8')), 0)
    d.place('did-you-hear-1', 0, 440, 1140)
    d.dress(d.ink('Awkward', BALOO, 300, '#ffd23f', 750, 90, fit=1260, letters=.03), 'BALLOON')
    d.ink('SILENCE', ANTON, 190, '#ffffff', 750, 395, letters=.06)
    d.rect(0, 1320, 1500, 180, '#17102e', 'Band')
    d.ink('The podcast where nobody fills the pause', GROT, 54, '#ffffff', 750, 1408, v='middle', maxw=1380)
    d.save('cover', 'awkward-podcast')
