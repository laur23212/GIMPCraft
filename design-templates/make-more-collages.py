# Posters with photos as from a printer with one color, torn paper, old prints and very large letters.
# make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: photos/make-prints.py
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""


@design
def i_saw_that():
    d = Board(POSTER, '#ff7a4d')
    ink, cream = '#17110f', '#fbf1df'
    d.grain(.06)
    d.ink('I SAW', ANTON, 700, ink, W / 2, 110, fit=1560)
    d.ink('THAT.', ANTON, 700, ink, W / 2, 1510, fit=1560)
    d.art('Torn paper', lambda a: torn(a, -30, 1000, W + 60, 640, cream, '#ffffff', 15, 'tb'), 0, seed=21)
    d.crop(d.print_('cat-eyes', -40, 1040, 1840, ink), 0, 1050, W, 1585)
    d.art('Tapes', lambda a: (tape(a, 330, 1010, 300, 84, '#f2dc9a', -7), tape(a, 1450, 1640, 280, 84, '#f2dc9a', 5)), 0)
    d.ink('THE CAT, EVERY MORNING AT FIVE', TYPED, 46, ink, 96, 2370, 'left')
    d.ink('NO. 1', TYPED, 46, ink, W - 96, 2370, 'right')
    d.save('poster', 'i-saw-that', 150)


@design
def loud():
    d = Board(POSTER, '#ee3322')
    ink, cream = '#140d0d', '#f7ead3'
    d.grain(.07)
    d.ink('LOUD', GOTHIC, 1500, cream, W / 2, 120, fit=1600)
    d.crop(d.print_('crowd', 0, 960, 2000, ink))
    d.art('Paper', lambda a: at(a, 1230, 2140, lambda: torn(a, -390, -130, 780, 260, cream, '#ffffff', 8, 'lr'), 1, -4), 0, seed=3)
    d.art('Tape', lambda a: tape(a, 1230, 2004, 210, 64, '#e8b94a', 3), 0)
    d.ink('Five bands, one garage,\nno chairs. Sat 9 March.\nDoors at seven, 10 €', TYPED, 48, ink, 1230, 2140, v='middle', spacing=.1)
    d.ink('THE OLD GARAGE\n12 MAIN STREET', SAIRA, 66, cream, 90, 2280, 'left', spacing=-.12)
    d.save('poster', 'loud', 150)


@design
def city_rain():
    d = Board(POSTER, '#f3ead8')
    ink, blue, red = '#14181f', '#2447c9', '#e8442e'
    d.grain(.05)
    d.crop(d.print_('umbrellas', -180, 930, 2130, blue), 90, 940, W - 90, 2090)
    d.art('Bars', lambda a: [box(a, 90 + (W - 180) * i / 5 - 13, 900, 26, 1230, '#f3ead8') for i in range(1, 5)] +
          [box(a, 90 + (W - 180) * i / 5, 900 if side == 0 else 2090 - cut, (W - 180) / 5, cut + (40 if side == 0 else 50), '#f3ead8') for i, side, cut in
           ((0, 0, 150), (1, 1, 130), (2, 0, 60), (3, 1, 90), (4, 0, 190))], 0)
    d.ink('RAIN', GOTHIC, 900, ink, 90, 110, 'left', fit=1574)
    d.ink('again', EDIT_IT, 340, red, W - 100, 700, 'right')
    d.ink('PHOTOS OF\nWET STREETS', SPACE, 44, ink, 90, 2170, 'left', spacing=-.1)
    d.ink('4 - 30 NOVEMBER\nEVERY DAY, 11 - 19', SPACE, 44, ink, W / 2 + 20, 2170, spacing=-.1)
    d.ink('THE SMALL GALLERY\n12 MAIN STREET', SPACE, 44, ink, W - 90, 2170, 'right', spacing=-.1)
    d.save('poster', 'rain-again', 150)


@design
def small_cup():
    d = Board(POST, '#e8b23c')
    ink, cream = '#2b120c', '#fff3dc'

    def back(a):
        stripes(a, -10, -10, 1100, 1370, 8, '#efc258', False)
        disc(a, 540, 560, 440, cream)
    d.art('Circle', back, 0)
    d.place('latte', 190, 210, 700, shadow=(10, 24, '#5a3a10', 28, .4))
    d.ink('Small cup,', PLAY, 150, ink, 540, 960, letters=-.02)
    d.ink('long talk.', PLAY_IT, 170, ink, 540, 1090, letters=-.02)
    d.ink('ESPRESSO 2 €', SPACE, 34, ink, 70, 60, 'left', letters=.08)
    d.ink('YOUR CAFÉ', SPACE, 34, ink, 1010, 60, 'right', letters=.08)
    d.save('instagram-post', 'small-cup')


@design
def delta():
    d = Board(POSTER, '#11252b')
    cream, sun, teal = '#fbf0da', '#f0592e', '#2c7f86'
    d.grain(.08)

    def picture(a):
        disc(a, W / 2, 900, 520, sun)
    d.art('Sun', picture, 0)
    d.ink('DELTA', ANTON, 900, cream, W / 2, 120, fit=1560)

    def water(a):
        a.path(smooth([(-60, 1330), (300, 1300), (800, 1340), (1300, 1295), (W + 60, 1330)]) + 'V%dH-60Z' % (H + 50), teal)
        for i in range(9):
            w = 560 - i * 44
            box(a, W / 2 - w / 2 + (i % 3 - 1) * 40, 1400 + i * 74, w, 26, sun, 13)
        for y, x, w in ((1480, 150, 260), (1640, 1290, 330), (1800, 210, 300), (1960, 1360, 240), (2080, 480, 340)):
            box(a, x, y, w, 12, '#58a5a8', 6)
        # a boat
        ink = '#0c1a1f'
        a.path('M560 1500Q880 1590 1230 1480Q1180 1610 1060 1620H720Q600 1600 560 1500Z', ink)
        stroke(a, [(940, 1500), (1190, 1700)], ink, 14)
        a.shape([(900, 1510), (890, 1380), (930, 1310), (985, 1310), (1010, 1390), (990, 1520)], ink)
        disc(a, 955, 1262, 44, ink)
        a.path('M880 1246Q955 1180 1034 1250Q955 1232 880 1246Z', ink)
        # reeds
        for side in (0, 1):
            for i in range(26):
                x = a.r.uniform(-20, 420) if side == 0 else W - a.r.uniform(-20, 420)
                h = a.r.uniform(500, 1050) * (1 - abs((x if side == 0 else W - x)) / 900)
                bend = a.r.uniform(20, 110) * (1 if side == 0 else -1)
                a.line([(x, H + 30), (x + bend * .3, H - h * .55), (x + bend, H - h)], 15, 4, ink)
                if i % 3 == 0:
                    a.line([(x + bend * .94, H - h * .93), (x + bend * 1.02, H - h - 90)], 34, 28, '#7a4a2a')
        # a pelican in the air
        def bird():
            a.shape([(-150, 10), (-60, -34), (60, -30), (130, 6), (40, 44), (-70, 44)], cream)
            a.shape([(-20, -10), (-90, -150), (-240, -240), (-180, -110), (-110, 10)], cream)
            a.shape([(30, -10), (90, -170), (230, -280), (190, -120), (90, 10)], cream)
            a.shape([(-240, -240), (-200, -120), (-164, -112), (-190, -190)], ink)
            a.shape([(230, -280), (196, -130), (160, -128), (184, -214)], ink)
            stroke(a, [(110, 4), (170, -34), (178, -72)], cream, 34)
            disc(a, 180, -80, 30, cream)
            a.shape([(196, -92), (340, -46), (280, -34), (200, -60)], '#f0a93a')
            disc(a, 188, -88, 6, ink)
        at(a, 1290, 1010, bird, .9, -6)
        at(a, 380, 1120, bird, .5, 4)
    d.art('Water', water, 0, seed=6)
    d.ink('Where the river\nforgets to hurry', EDIT_IT, 120, cream, W / 2, 2180, spacing=-.2)
    d.save('poster', 'delta', 150)


@design
def front_page():
    d = Board(POSTER, '#eae2cf')
    ink = '#1d1a16'
    d.grain(.06)
    d.rect(80, 90, 300, 110, ink, 'Box')
    d.rect(86, 96, 288, 98, '#eae2cf', 'Box')
    d.ink('SUNNY,\nWITH CAKE', TYPED, 34, ink, 230, 145, v='middle')
    d.rect(W - 380, 90, 300, 110, ink, 'Box')
    d.rect(W - 374, 96, 288, 98, '#eae2cf', 'Box')
    d.ink('PRICE:\nONE HUG', TYPED, 34, ink, W - 230, 145, v='middle')
    d.ink('The Family Post', BLACKLETTER, 170, ink, W / 2, 84, maxw=900)
    for y, h in ((236, 10), (254, 3), (322, 3)):
        d.rect(80, y, W - 160, h, ink, 'Line')
    d.ink('SATURDAY, 14 JUNE', TYPED, 36, ink, 80, 290, 'left', 'middle')
    d.ink('SPECIAL BIRTHDAY EDITION', TYPED, 36, ink, W / 2, 290, v='middle')
    d.ink('NO. 30', TYPED, 36, ink, W - 80, 290, 'right', 'middle')
    d.ink('ANNA IS', SLAB, 330, ink, W / 2, 366, fit=W - 160)
    d.ink('THIRTY!', SLAB, 400, ink, W / 2, d.last[3] + 30, fit=W - 160)
    y = int(d.last[3]) + 36
    d.rect(80, y, W - 160, 5, ink, 'Line')
    d.ink('She says it does not hurt. The knees say something else.', PLAY_IT, 62, ink, W / 2, y + 28, maxw=W - 160)
    d.rect(80, y + 118, W - 160, 3, ink, 'Line')
    y += 150
    w = 860
    d.picture('stock-author-4', W / 2 - w / 2, y, w, 850, 'rect', (4, ink), focus=(.5, .12), gray=True)
    d.art('Print', lambda a: halftone(a, W / 2 - w / 2 + 6, y + 6, w - 12, 838, 15, ink, -90, .5), 0).set_opacity(26)
    left = ('“I AM NOT\nLATE, I AM\nFASHIONABLE”', 'Guests who know her\nbring a book. Others\narrive at eight and\nmeet each other in\nthe kitchen, where\nthe best parties\nhave always been.')
    right = ('CAKE SEEN\nLEAVING THE\nBAKERY', 'It has three floors,\nas witnesses report.\nThe police are not\nlooking for anybody.\nCandles were bought\nin two shops, since\none had too few.')
    for x, (title, text) in ((80, left), (W - 80 - 330, right)):
        d.ink(title, SLAB, 46, ink, x, y, 'left', maxw=336)
        d.rect(x, int(d.last[3]) + 24, 330, 3, ink, 'Line')
        d.ink(text, GARAMOND, 44, ink, x, d.last[3] + 52, 'left', maxw=336, spacing=-.02)
    y += 890
    d.rect(80, y, W - 160, 10, ink, 'Line')
    d.ink('WHERE AND WHEN', SLAB, 60, ink, 80, y + 40, 'left')
    d.ink('Saturday at seven, 12 Main Street, second floor.\nCome hungry. Leave when the neighbor knocks twice.', GARAMOND, 52, ink, 80, y + 130, 'left', maxw=1000)
    d.rect(1180, y + 36, 494, 190, ink, 'Box')
    d.ink('WANTED: PEOPLE WHO\nCAN DANCE. OR THINK\nTHEY CAN.', TYPED, 36, '#eae2cf', 1427, y + 131, v='middle', maxw=440)
    d.save('poster', 'front-page', 150)


@design
def sunday_drive():
    d = Board(POSTER, '#3e6b5c')
    cream, coral, dark_ = '#f8edd6', '#e8613c', '#1e2f2b'
    d.grain(.08)

    def car(a):
        poly(a, [(-40, 1250), (W + 40, 930), (W + 40, H + 40), (-40, H + 40)], '#6fa08a')
        disc(a, 877, 1790, 760, dark_, ry=56, opacity=.4)
        # the body, seen from the side
        body = smooth([(150, 1610), (170, 1490), (330, 1440), (560, 1410), (690, 1260), (800, 1210), (1080, 1205), (1200, 1260), (1330, 1400), (1510, 1430), (1610, 1500), (1625, 1620)])
        a.path(body + 'L1600 1690H170Z', coral)
        a.path('M150 1580Q900 1530 1625 1580L1600 1690H170Z', dark(coral, .18))
        a.path('M160 1560Q880 1505 1622 1556', 'none', '#fff6e4', 11)
        # windows
        a.path(smooth([(640, 1400), (735, 1285), (815, 1250), (935, 1246)]) + 'V1400Z', '#cfe6e2')
        a.path('M972 1246' + smooth([(972, 1246), (1080, 1250), (1165, 1296), (1255, 1400)])[len('M972.0 1246.0'):] + 'H972Z', '#cfe6e2')
        for x in (760, 1070):
            poly(a, [(x, 1396), (x + 70, 1256), (x + 104, 1256), (x + 34, 1396)], '#ffffff', opacity=.5)
        stroke(a, [(953, 1410), (950, 1640)], dark(coral, .3), 6)
        stroke(a, [(640, 1420), (650, 1560), (690, 1640)], dark(coral, .3), 6)
        for x in (850, 1140):
            box(a, x, 1452, 78, 15, '#fff6e4', 7)
        # lights, bumpers
        disc(a, 196, 1510, 40, '#fff6e4', '#c9d2d2', 9)
        box(a, 1580, 1478, 40, 74, '#c8281e', 14)
        for x, w in ((110, 190), (1480, 180)):
            box(a, x, 1632, w, 36, '#dfe6e6', 18)
            box(a, x + 10, 1638, w - 20, 9, '#ffffff', 4)
        for x in (450, 1330):
            disc(a, x, 1680, 152, dark_)
            disc(a, x, 1690, 138, '#17201e')
            disc(a, x, 1690, 104, '#f8edd6')
            disc(a, x, 1690, 80, '#c9d2d2')
            disc(a, x, 1690, 62, '#e9eeee')
            for t in range(0, 360, 45):
                disc(a, *polar(x, 1690, t, 44), 8, '#8a9696')
            disc(a, x, 1690, 20, coral)
        # luggage on the roof
        box(a, 830, 1172, 330, 14, dark_, 6)
        box(a, 850, 1060, 180, 112, '#b9793f', 14)
        for x in (886, 984):
            box(a, x, 1060, 16, 112, '#7a4a22')
        box(a, 1050, 1096, 110, 76, '#e8c25a', 12)
        a.path('M910 1060q30 -34 60 0', 'none', '#7a4a22', 12)
    d.art('Car', car, 0)
    d.ink('SUNDAY', ANTON, 500, cream, W / 2, 130, fit=1560, letters=.02)
    d.ink('drive', SURF, 330, '#f2c14e', W - 120, 560, 'right')
    d.ink('Old cars, slow roads,\nlong lunches', PLAY, 84, cream, 110, 700, 'left', spacing=-.12)
    d.rect(110, 1960, W - 220, 6, dark_, 'Line')
    d.ink('MEET AT THE OLD STATION, 10 AM', ANTON, 104, dark_, W / 2, 2000, fit=W - 220)
    d.rect(110, 2150, W - 220, 6, dark_, 'Line')
    d.ink('Every first Sunday from May to October. Anything older than you is welcome.', GROT_TEXT, 48, dark_, W / 2, 2196, maxw=W - 220)
    d.save('poster', 'sunday-drive', 150)


@design
def gate_sign():
    d = Board((1800, 2400), '#f3e9d2')
    ink, red = '#1b1a18', '#c9321f'
    d.grain(.04)
    d.rect(70, 70, 1660, 2260, ink, 'Border', 90)
    d.rect(94, 94, 1612, 2212, '#f3e9d2', 'Page', 72)
    d.rect(94, 94, 1612, 390, ink, 'Band', 72)
    d.rect(94, 300, 1612, 184, ink, 'Band')
    d.ink('PLEASE', ANTON, 240, '#f3e9d2', 900, 290, v='middle', letters=.12)
    d.ink('CLOSE', ANTON, 470, ink, 180, 570, 'left', tall=360)
    d.ink('THE', ANTON, 470, ink, 180, 1000, 'left', tall=360)
    d.ink('GATE', ANTON, 470, red, 180, 1430, 'left', tall=360)

    def dog(a):
        # a dog which already runs
        a.shape([(850, 1170), (960, 1120), (1180, 1140), (1330, 1080), (1400, 1140), (1370, 1230), (1180, 1290), (960, 1280), (860, 1250)], ink)
        a.shape([(1320, 1130), (1390, 1010), (1480, 990), (1560, 1050), (1640, 1070), (1630, 1120), (1520, 1140), (1440, 1190), (1360, 1200)], ink)
        a.shape([(1400, 1020), (1370, 1090), (1330, 1130), (1350, 1040)], ink)
        for p in ([(1310, 1220), (1420, 1310), (1560, 1290)], [(1240, 1250), (1330, 1370), (1470, 1400)], [(920, 1240), (820, 1330), (700, 1310)], [(980, 1260), (900, 1390), (770, 1420)]):
            a.line(p, 62, 28, ink)
        a.line([(870, 1190), (770, 1110), (740, 1000)], 40, 16, ink)
        disc(a, 1490, 1050, 11, '#f3e9d2')
        a.line([(1330, 1080), (1376, 1206)], 26, 26, red)
        for y, x, w in ((1100, 560, 130), (1190, 600, 150), (1280, 520, 120)):
            pass
    d.art('Dog', lambda a: a.group(lambda: dog(a), 'translate(-60 -60) scale(1.05)'), 0)
    d.rect(94, 1880, 1612, 200, ink, 'Band')
    d.rect(94, 1880, 1612, 426, ink, 'Band', 72)
    d.ink('THE DOG BELIEVES HE IS FREE', ANTON, 130, '#f3e9d2', 900, 1980, v='middle', maxw=1440, letters=.03)
    d.ink('THANK YOU', ANTON, 120, '#f3e9d2', 900, 2160, v='middle', letters=.16)
    d.save('sign', 'close-the-gate', 76)


@design
def night_train():
    d = Board(POSTER, '#c7301f')
    ink, cream = '#120c0c', '#f7ecd8'
    d.grain(.08)

    def scene(a):
        x = W / 2
        poly(a, [(x - 70, 1230), (x + 70, 1230), (W + 300, H + 40), (-300, H + 40)], '#8f1d12')
        for i in range(13):
            t = (i / 12) ** 2.2
            y = 1300 + t * 1200
            half = 110 + t * 760
            box(a, x - half, y, 2 * half, 10 + t * 46, '#5f0f08', 4)
        for side in (-1, 1):
            poly(a, [(x + side * 40, 1235), (x + side * 52, 1235), (x + side * 640, H + 40), (x + side * 540, H + 40)], ink)
        # the train, from the front, with its light
        glow(a, x, 1080, 1000, '#ffe3a0', .85)
        a.path('M%d 1300V900Q%d 700 %d 690Q%d 700 %d 900V1300Z' % (x - 250, x - 240, x, x + 240, x + 250), ink)
        a.path('M%d 940V860Q%d 770 %d 762V940Z' % (x - 190, x - 180, x - 14), '#f2a35a')
        a.path('M%d 940V860Q%d 770 %d 762V940Z' % (x + 190, x + 180, x + 14), '#f2a35a')
        disc(a, x, 1080, 74, '#fff6dc')
        for side in (-1, 1):
            disc(a, x + side * 170, 1170, 34, '#fff6dc')
        box(a, x - 280, 1270, 560, 60, ink, 14)
        # somebody who waits, seen from behind
        a.shape([(x - 190, H + 40), (x - 170, 1960), (x - 130, 1760), (x - 70, 1690), (x + 70, 1690), (x + 130, 1760), (x + 170, 1960), (x + 190, H + 40)], ink)
        disc(a, x, 1600, 84, ink, ry=96)
        a.path('M%d 1570Q%d 1530 %d 1572Q%d 1600 %d 1570Z' % (x - 190, x, x + 190, x, x - 190), ink)
        a.path('M%d 1560V1500Q%d 1440 %d 1500V1560Z' % (x - 96, x, x + 96), ink)
        box(a, x - 330, 2210, 170, 130, ink, 14)
        a.path('M%d 2212q28 -50 56 0' % (x - 273), 'none', ink, 16)
        a.line([(x - 150, 1820), (x - 210, 2020), (x - 236, 2190)], 86, 54, ink)
        for side in (-1, 1):
            stroke(a, [(x + side * 84, 1560), (x + side * 88, 1640)], '#ffd98a', 7)
            stroke(a, [(x + side * 134, 1770), (x + side * 176, 1980), (x + side * 190, 2300)], '#ffd98a', 7, opacity=.8)
    d.art('Train', scene, 0)
    d.ink('THE NIGHT TRAIN', GOTHIC, 700, cream, W / 2, 170, fit=1574)
    for x, name, align in ((90, 'ANA POP', 'left'), (W * .37, 'LEO MARIN', 'center'), (W * .63, 'MIA STAN', 'center'), (W - 90, 'TOM ILIE', 'right')):
        d.ink(name, SAIRA, 58, cream, x, 84, align, letters=.06)
    d.ink('Nobody bought a ticket back.', EDIT_IT, 96, cream, W / 2, d.last[3] + 470)
    d.ink('A FILM BY YOUR NAME', SAIRA, 64, cream, 90, 2330, 'left', letters=.08)
    d.ink('IN CINEMAS IN AUTUMN', SAIRA, 64, cream, W - 90, 2330, 'right', letters=.08)
    d.save('poster', 'night-train', 150)


@design
def plant_something():
    d = Board(POSTER, '#1f57c8')
    cream, ink, green = '#f6edd6', '#101820', '#8fbf5a'
    d.grain(.06)

    def paper(a):
        torn(a, -60, 1560, W + 120, 640, '#101820', '#f6edd6', 18, 't')
        halftone(a, 0, 1620, W, 560, 30, '#2c3c4c', 90)
        # a piece of a picture, cut with scissors
        cut = [(520, 760), (900, 690), (1280, 780), (1390, 1050), (1300, 1330), (1080, 1420), (1060, 1700), (1120, 1880), (640, 1880), (700, 1700), (690, 1430), (450, 1340), (370, 1060)]
        poly(a, [(877 + (x - 877) * 1.055, 1290 + (y - 1290) * 1.045) for x, y in cut], '#ffffff')

        at(a, 1290, 1990, lambda: torn(a, -360, -105, 720, 210, cream, '#ffffff', 7, 'lr'), 1, -3)

        def spade():
            a.path('M-60 120Q-64 260 0 330Q64 260 60 120Z', cream)
            box(a, -9, -230, 18, 360, cream)
            box(a, -56, -250, 112, 32, cream, 16)
        at(a, 330, 1870, spade, 1.05, 18)
    d.art('Paper', paper, 0, seed=15)
    cut = [(520, 760), (900, 690), (1280, 780), (1390, 1050), (1300, 1330), (1080, 1420), (1060, 1700), (1120, 1880), (640, 1880), (700, 1700), (690, 1430), (450, 1340), (370, 1060)]
    d.picture('card-meadow-04', 360, 680, 1040, 1210, cut, focus=(.5, .9))
    d.art('Tapes', lambda a: (tape(a, 480, 800, 220, 70, '#f2d98a', -32), tape(a, 1330, 860, 200, 70, '#f2d98a', 38)), 0)
    d.ink('Plant', EDIT, 400, cream, 110, 130, 'left', letters=-.02)
    d.ink('something', EDIT_IT, 400, cream, W - 100, 420, 'right', letters=-.02, maxw=1240)
    d.ink('Bring boots. We have\nthe trees and the tea.', TYPED, 50, ink, 1290, 1990, v='middle', spacing=.06)
    d.ink('SATURDAY 22 MARCH, 9 AM', SPACE, 56, cream, 110, 2300, 'left')
    d.ink('THE HILL BEHIND THE SCHOOL', SPACE, 56, cream, W - 110, 2300, 'right')
    d.save('poster', 'plant-something', 150)


@design
def midsummer_supper():
    d = Board(CARD, '#e6d3a8')
    ink = '#2e2416'
    d.grain(.05)

    def old(a):
        glow(a, CW / 2, CH / 2, 1300, '#f7ebcb', .95)
        for k, w in ((60, 5), (78, 2), (150, 2)):
            box(a, k, k, CW - 2 * k, CH - 2 * k, 'none', 0, ink, w)
        # the band between the lines, as in old woodcuts
        for i in range(0, CW - 300, 9):
            for y in (82, CH - 148):
                stroke(a, [(150 + i, y), (150 + i, y + 66)], ink, 1.6)
        for i in range(0, CH - 300, 9):
            for x in (82, CW - 148):
                stroke(a, [(x, 150 + i), (x + 66, 150 + i)], ink, 1.6)
        paper = '#efdfb8'
        for x, y in ((115, 115), (CW - 115, 115), (115, CH - 115), (CW - 115, CH - 115)):
            box(a, x - 57, y - 57, 114, 114, paper, 0, ink, 5)
            a.path(petal_path(x, y, 8, 48, .2), 'none', ink, 4)
            disc(a, x, y, 14, ink)
            for i in range(8):
                stroke(a, [polar(x, y, i * 45, 18), polar(x, y, i * 45, 34)], ink, 2.5)

        def garland(cx, cy, flip):
            for side in (-1, 1):
                p = [(cx + side * u, cy + flip * v) for u, v in ((30, 0), (190, 60), (360, 20), (500, -10))]
                a.sprig(p, ink, 86, 9, .34, 44, stem=ink, thick=6, ink=(ink, 3.5))
                a.ink_flower(cx + side * 210, cy + flip * 66, 74, ink, 5, paper)
                a.ink_flower(cx + side * 380, cy + flip * 16, 54, ink, 4.5, paper)
            a.ink_flower(cx, cy + flip * 16, 104, ink, 6, paper, petals=6)
        garland(CW / 2, 300, 1)
        garland(CW / 2, CH - 300, -1)
        # a table candle holder
        x, y = CW / 2, 1365
        for dx, h in ((-130, 0), (0, -60), (130, 0)):
            box(a, x + dx - 17, y - 250 + h, 34, 150, paper, 4, ink, 5)
            a.path(smooth([(x + dx, y - 332 + h), (x + dx + 20, y - 290 + h), (x + dx, y - 258 + h), (x + dx - 20, y - 290 + h)], True), paper, ink, 4.5)
            a.path('M%.1f %.1fh76l-14 28h-48Z' % (x + dx - 38, y - 102 + h), ink)
        a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1f' % (x - 130, y - 74, x - 120, y + 20, x, y + 10, x + 120, y + 20, x + 130, y - 74), 'none', ink, 15)
        stroke(a, [(x, y - 140), (x, y + 90)], ink, 17)
        a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1fZ' % (x - 100, y + 120, x, y + 50, x + 100, y + 120), ink)
    d.art('Old print', old, 1.2, seed=4)
    d.lines(CW / 2, 500, (('YOU ARE EXPECTED AT THE', TYPED, 44, ink, .06, 50), ('Midsummer', BLACKLETTER, 250, ink, 0, 34), ('Supper', BLACKLETTER, 250, ink, 0, 0)), maxw=1060)
    d.ink('Saturday, the 21st of June, at eight', GARAMOND, 70, ink, CW / 2, 1510)
    d.ink('In the garden, under the old walnut tree', GARAMOND_IT, 66, ink, CW / 2, 1592)
    d.save('card', 'midsummer-supper', 300)


@design
def winter_letter():
    d = Board(PAGE_A4, '#fbfaf6')
    ink = '#33434a'
    w = PAGE_A4[0]
    d.picture('card-snow-14', 0, 1000, w, 1339, focus=(.5, 1))
    d.art('Mist', lambda a: box(a, -40, 960, w + 80, 760, gradient(a, ['#fbfaf6', '#fbfaf600'], 90, (0, 1010, w, 700))), 0)
    d.ink('Dear Santa,', VIBES, 170, '#a8261c', 170, 190, 'left')
    d.ink('I was good most of the year. For the rest I have an\nexplanation, and it is a long one.\n\nThis year I wish for snow, for less noise, and for a\ncake that nobody counts the slices of.', GARAMOND, 58, ink, 170, 440, 'left', spacing=.06)
    d.ink('Ana', VIBES, 150, ink, w - 220, 1010, 'right')
    d.save('document', 'winter-letter', 200)
