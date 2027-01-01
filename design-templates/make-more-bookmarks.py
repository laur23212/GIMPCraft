# Bookmarks. make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
rules:   the words stay away from the upper edge, a hole for a ribbon may go there
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | bookmarks, a wish of the user | created
"""

MARK = (600, 1800)              # 5 x 15 cm at 300 dpi

@design
def bookmark_film():
    d = Board(MARK, '#121212')
    w, h = MARK

    def film(a):
        for i in range(25):
            for x in (26, w - 26 - 48):
                box(a, x, 20 + i * 73, 48, 40, '#f4efe4', 9)
    d.art('Film', film, 0)
    for i, name in enumerate(('month-in-photos-9', 'cat', 'venice-by-night-1', 'month-in-photos-3')):
        d.picture(name, 104, 40 + i * 400, w - 208, 376, 8, gray=i % 2 == 1)
    d.ink('I was here', HAND, 110, '#ffd23f', w / 2, 1640, maxw=390)
    d.save('bookmark', 'film-strip', 300)


@design
def bookmark_cat():
    d = Board(MARK, '#f6b93b')
    w, h = MARK
    ink = '#2a1c2e'

    def shelf(a):
        colors = ('#d6453d', '#2f6f73', '#f3e6cc', '#3d4f8f', '#e07a3f', '#7a3f6b', '#87a878')
        y = h
        r = a.r
        for i in range(9):
            hh, ww = (118, 104, 132, 96, 124, 110, 100, 128, 98)[i], (520, 470, 500, 430, 490, 450, 480, 400, 440)[i]
            x = w / 2 - ww / 2 + (i % 3 - 1) * 18
            y -= hh
            c = colors[i % 7]
            box(a, x, y, ww, hh + .5, c, 10)
            box(a, x + 40, y, 12, hh, dark(c, .2))
            box(a, x + ww - 52, y, 12, hh, dark(c, .2))
            box(a, x + 90, y + hh * .42, ww - 180, hh * .16, light(c, .45) if c != '#f3e6cc' else '#b59a6a', 6)
        cat(a, w / 2, y - 196, 200, '#2a1c2e', '#f6b93b')
    d.art('Books', shelf, 0)
    d.ink('Shh.', SOFT, 210, ink, w / 2, 110)
    d.ink('We are reading', GROT, 42, ink, w / 2, 330)
    d.save('bookmark', 'cat-on-books', 300)


@design
def bookmark_tulip():
    d = Board(MARK, '#efe4cd')
    w, h = MARK
    ink = '#3b2a22'
    d.frame(box_path(34, 34, w - 68, h - 68), ink, 3)
    d.place('tulip-cut', 50, 560, 510)
    d.ink('Where', EDIT, 120, ink, w / 2, 120)
    d.ink('was I?', EDIT_IT, 170, '#b8293f', w / 2, 240)
    d.ink('Between two lines, looking\nout of the window', GROT_TEXT, 30, ink, w / 2, 1480, spacing=.06)
    d.ink('THIS BOOK BELONGS TO', SANS, 22, ink, w / 2, 1610, letters=.2)
    d.rect(120, 1706, w - 240, 3, ink, 'Line')
    d.save('bookmark', 'old-tulip', 300)


@design
def mark_giraffe():
    d = Board(MARK, '#8fd3f4')
    w, h = MARK
    ink = '#4a3024'

    def zoo(a):
        cloud(a, 110, 330, 90, '#ffffff')
        cloud(a, 520, 640, 80, '#ffffff')
        cloud(a, 90, 980, 74, '#ffffff')
        disc(a, 500, 180, 76, '#ffe27a')
        # a very long neck
        box(a, 236, 640, 128, 1200, '#f6c15a')
        for i in range(13):
            y = 760 + i * 82
            a.shape([polar((268 if i % 2 else 334), y, q * 60, 30 * a.r.uniform(.8, 1.1)) for q in range(6)], '#b9692f')
        giraffe(a, 300, 560, 190)
        hills(a, 1660, 30, '#6cbf6a', 2, h + 40)
        for i in range(36):
            x = i * 17
            a.line([(x, h + 20), (x + a.r.uniform(-12, 12), h - a.r.uniform(110, 200))], 13, 3, '#4f9f58' if i % 2 else '#7fce79')
    d.art('Giraffe', zoo, 0, seed=3)
    d.ink('I am', PUFF, 90, ink, 40, 80, 'left')
    d.ink('THIS', PUFF, 130, '#e8503a', 40, 185, 'left')
    d.ink('far', PUFF, 110, ink, 380, 1330, 'left')
    d.save('bookmark', 'giraffe', 300)


@design
def mark_moon():
    d = Board(MARK, '#11182f')
    w, h = MARK
    gold, cream = '#e2bd6e', '#f7eeda'

    def sky(a):
        a.path(arch(36, 36, w - 72, h - 72), 'none', gold, 5)
        a.path(arch(54, 54, w - 108, h - 108), 'none', gold, 2)
        for i, k in enumerate((1.0, .55, 0, -.55, -1.0)):
            x, y, r = w / 2, 420 + i * 170, 62
            disc(a, x, y, r, '#1d2748')
            if i == 2:
                disc(a, x, y, r, cream)
            else:
                clipped(a, ring_path(x, y, r), lambda: (disc(a, x, y, r, cream), disc(a, x + (-44 if i < 2 else 44) * (1.5 if i in (1, 3) else .8), y, r, '#1d2748')))
            disc(a, x, y, r + 12, 'none', gold, 2)
        for i in range(34):
            x, y = a.r.uniform(80, w - 80), a.r.uniform(260, 1250)
            if abs(x - w / 2) > 90:
                twinkle(a, x, y, a.r.uniform(5, 17), gold)
        for s in (1, -1):
            a.sprig([(w / 2 + s * 20, 1700), (w / 2 + s * 120, 1680), (w / 2 + s * 205, 1600)], gold, 70, 7, .34, 46, thick=4)
    d.art('Sky', sky, 0, seed=7)
    d.ink('Read until', EDIT, 84, cream, w / 2, 1270)
    d.ink('the moon', EDIT_IT, 124, gold, w / 2, 1350)
    d.ink('gets tired', EDIT, 84, cream, w / 2, 1480, maxw=300)
    d.save('bookmark', 'moon-phases', 300)


@design
def mark_receipt():
    d = Board(MARK, '#e0533d')
    w, h = MARK
    ink = '#26211f'

    def paper(a):
        p = [(50, 60)] + [(50 + i * 25, 60 + (22 if i % 2 else 0)) for i in range(21)]
        q = [(550 - i * 25, h - 60 - (22 if i % 2 else 0)) for i in range(21)]
        shade(a, 50, 80, 500, h - 150, 0, 10, .2)
        poly(a, p + q, '#fffdf6')
        for y in (400, 1090, 1310):
            a.path('M90 %dH510' % y, 'none', ink, 4, dash='12 10')
        barcode(a, 110, 1500, 380, 110, ink)
    d.art('Paper', paper, 0)
    d.ink('THE\nLIBRARY', SLAB, 74, ink, w / 2, 130, spacing=-.2)
    d.ink('open until you yawn', TYPED, 30, ink, w / 2, 330)
    for i, (what, price) in enumerate((('1 x one more page', '0.00'), ('1 x and another', '0.00'), ('1 x new chapter', '0.00'), ('2 x tea, cold', '0.00'), ('1 x plot twist', 'ouch'), ('1 x crying, a bit', '0.00'))):
        y = 480 + i * 104
        d.ink(what, TYPED, 30, ink, 90, y, 'left', 'middle', maxw=310)
        d.ink(price, TYPED, 30, ink, 510, y, 'right', 'middle')
    d.ink('SLEEP', TYPED, 44, ink, 90, 1200, 'left', 'middle')
    d.ink('-3 hours', TYPED, 44, '#e0533d', 510, 1200, 'right', 'middle')
    d.ink('No regrets,\nno refunds', SURF, 52, ink, w / 2, 1332, spacing=-.36, maxw=400)
    d.ink('thank you for reading', TYPED, 28, ink, w / 2, 1640)
    d.save('bookmark', 'library-receipt', 300)


@design
def mark_photos():
    d = Board(MARK, '#ffd3df')
    w, h = MARK
    red = '#c92c4c'
    d.art('Strip', lambda a: ([a.path(heart_path(60 + (i % 5) * 120, 60 + (i // 5) * 124 + (i % 2) * 34, 15), '#ffbccd') for i in range(75)],
                              shade(a, 74, 90, w - 148, 1530, 8, 12, .2), box(a, 74, 90, w - 148, 1530, '#fffdf9', 8)), 0)
    for i, (name, f) in enumerate((('birthday-story-1', (.5, .5)), ('month-in-photos-2', (.5, .5)), ('birthday-story-2', (.5, .5)))):
        d.picture(name, 104, 120 + i * 440, w - 208, 416, 4, focus=f)
    d.ink('my favorite people', SURF, 58, red, w / 2, 1470, maxw=390)
    d.ink('(two are dogs)', HAND, 48, red, w / 2, 1546)
    d.ink('SUMMER 2027', SANS, 30, red, w / 2, 1690, letters=.24)
    d.save('bookmark', 'photo-strip', 300)


@design
def mark_fox():
    d = Board(MARK, '#f4b53a')
    w, h = MARK
    ink, cream = '#1e2c23', '#fff5de'

    def wood(a):
        disc(a, w / 2, 1130, 260, '#f8d27e')
        for x, s, c in ((40, 720, '#2f4a3a'), (560, 820, '#2f4a3a'), (180, 430, '#3f6350'), (430, 380, '#3f6350')):
            fir(a, x, 1560, s, c)
        hills(a, 1520, 24, ink, 2, h + 40)
    d.art('Wood', wood, 0)
    d.place('wild-1', 70, 1130, 470)
    d.ink('Shh.', SOFT, 190, ink, w / 2, 110)
    d.ink('The fox is at\nthe good part', EDIT_IT, 84, ink, w / 2, 320, spacing=-.1)
    d.ink('CHAPTER NINE, NO SPOILERS', SANS, 28, cream, w / 2, 1690, letters=.1, maxw=480)
    d.save('bookmark', 'quiet-fox', 300)


@design
def mark_pages():
    d = Board(MARK, '#2340d8')
    w, h = MARK
    yellow = '#ffe34d'
    words = ('one', 'more', 'page', 'one', 'more', 'page')
    y = 90
    for text in words:
        d.ink(text, ANTON, 300, yellow, w / 2, y, fit=w - 90)
        y = d.last[3] + 26
    d.ink('fine, sleep', SURF, 110, '#ffffff', w / 2, y + 20, fit=w - 130)
    d.save('bookmark', 'one-more-page', 300)


@design
def mark_folk():
    d = Board(MARK, '#fbf6ea')
    w, h = MARK
    red, black = '#b3202a', '#2a2023'

    def bands(a):

        # our own: a tree of life between two lines of diamonds, in crosses
        def cross(i, j, c):
            x, y, k = i * 12, j * 12, 4.6
            a.path('M%.1f %.1fl%.1f %.1fM%.1f %.1fl-%.1f %.1f' % (x - k, y - k, 2 * k, 2 * k, x + k, y - k, 2 * k, 2 * k), 'none', c, 3.4)
        for j0 in (4, 130):
            for i in range(1, 50):
                for j in range(17):
                    u, v = (i - 1) % 16 - 8, j - 8
                    m = abs(u) + abs(v)
                    if m in (8, 7) or (m < 4 and m != 2):
                        cross(i, j0 + j, red)
                    elif m == 5:
                        cross(i, j0 + j, black)
                cross(i, j0 - 2, black)
                cross(i, j0 + 18, black)
        for j in range(74, 122):
            for u in (0,):
                cross(25, j, black)
        for level, (j, wide) in enumerate(((114, 17), (102, 15), (90, 12), (80, 8))):
            for k in range(1, wide):
                for s in (-1, 1):
                    cross(25 + s * k, j - k // 2 - (k > wide * .6), black if k < wide - 4 else red)
            for s in (-1, 1):
                for du in range(-3, 4):
                    for dv in range(-3, 4):
                        if abs(du) + abs(dv) <= 3 and (abs(du) + abs(dv)) != 1:
                            cross(25 + s * (wide + 1) + du, j - wide // 2 - 3 + dv, red)
        for du in range(-4, 5):
            for dv in range(-4, 5):
                if abs(du) + abs(dv) <= 4 and abs(du) + abs(dv) != 2:
                    cross(25 + du, 70 + dv, red)
        for k in range(-7, 8):
            for q in range(3):
                if abs(k) <= 7 - q * 2:
                    cross(25 + k, 124 - q, red)
    d.art('Stitches', bands, 0)
    d.ink('Once upon', GARAMOND_IT, 110, black, w / 2, 380, maxw=480)
    d.ink('a time', GARAMOND_IT, 150, red, w / 2, 510)
    d.ink('I STOPPED HERE', SANS, 30, black, w / 2, 690, letters=.22)
    d.save('bookmark', 'once-upon-a-time', 300)


@design
def mark_list():
    d = Board(MARK, '#dfe8d5')
    w, h = MARK
    green, rust = '#2f4a38', '#c4572f'

    def page(a):
        box(a, 50, 470, w - 100, 1270, '#fbf8ee', 30)
        for i in range(10):
            box(a, 86, 530 + i * 118, 46, 46, 'none', 10, green, 5)
            a.path('M160 %dH510' % (580 + i * 118), 'none', '#cfd6c3', 4)
        for i in range(3):
            icon(a, 'check', 110, 550 + i * 118, 20, rust)
        for s, c in ((0, rust), (1, green), (2, '#e0a840'), (3, '#8a4a5a')):
            box(a, 84 + s * 50, 200 - (s % 2) * 34, 42, 210 + (s % 2) * 34, c, 5)
            box(a, 84 + s * 50, 236, 42, 10, light(c, .5))
        box(a, 300, 190, 42, 226, '#5c7f9a', 5, turn=-14)
        box(a, 60, 410, 480, 12, green, 4)
    d.art('Page', page, 0)
    d.ink('Read', SOFT, 110, green, 540, 130, 'right', maxw=190)
    d.ink('this\nyear', SURF, 66, rust, 540, 222, 'right', spacing=-.52, maxw=170)
    for i, text in enumerate(('The long one', 'The sad one', 'The one with maps', '', '', '', '', '', '', '')):
        if text:
            d.ink(text, HAND, 54, green, 164, 572 + i * 118, 'left', 'foot', maxw=340)
    d.save('bookmark', 'reading-list', 300)


@design
def mark_flowers():
    d = Board(MARK, '#fbf3ea')
    w, h = MARK
    ink, rose = '#40332f', '#c05a62'

    def stems(a):
        a.sprig([(300, 1840), (190, 1560), (130, 1230)], '#8fa384', 90, 9, .34, 46, thick=5)
        a.sprig([(310, 1840), (430, 1580), (490, 1290)], '#9db093', 90, 8, .34, 46, thick=5)
        for x, y, s, kind in ((190, 1500, 200, 'ranunculus'), (420, 1560, 220, 'rose'), (300, 1350, 170, 'anemone'), (130, 1700, 150, 'anemone'), (490, 1740, 160, 'ranunculus'), (300, 1740, 210, 'rose')):
            getattr(a, kind)(x, y, s, {'ranunculus': '#f2b8a2', 'rose': '#d9868c', 'anemone': '#fffaf3'}[kind])
    d.art('Flowers', stems, 1.0, seed=9)
    d.ink('Maria', COPPER, 210, rose, w / 2, 230, maxw=480)
    d.rule(w / 2, 480, 120, ink, 3)
    d.ink('is somewhere else\nright now. Please\nleave a message\nafter the chapter.', EDIT_IT, 68, ink, w / 2, 540, spacing=-.02)
    d.save('bookmark', 'bouquet', 300)


@design
def mark_three():
    """Three on a page, to print and cut"""
    d = Board(WIDE_CARD, '#ffffff')
    w, h = WIDE_CARD
    data = (('kyoto-1', 'Somewhere', 'far away', '#a5281a', '#fff1e0'), ('quiet-places-1', 'Somewhere', 'quiet', '#26382f', '#eef3e6'), ('look-up-1', 'Somewhere', 'above', '#16233f', '#ffe9bd'))
    for i, (photo, one, two, back, c) in enumerate(data):
        x = 100 + i * 650
        d.rect(x, 50, 600, h - 100, back, 'Mark')
        d.picture(photo, x + 40, 90, 520, 900, 'arch')
        d.ink(one, EDIT, 92, c, x + 300, 1060)
        d.ink(two, EDIT_IT, 150, c, x + 300, 1160, maxw=500)
        d.ink('PAGE', SANS, 30, c, x + 300, 1368, letters=.3)
    d.art('Cut', lambda a: [a.path('M%d 0V%d' % (x, h), 'none', '#9a9a9a', 3, dash='14 12') for x in (725, 1375)], 0)
    d.save('bookmark', 'three-to-print', 300)
