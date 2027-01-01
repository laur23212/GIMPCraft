# For home and for the people there: calendars, planners, postcards, cards for feasts, and things for school.
# make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | covers, tickets, banners and more | created
"""

import calendar

POSTCARD = (1800, 1200)         # 6 x 4 inches


def month_grid(d, year, month, x, y, w, h, font_name, size, ink, soft, names=None, first=0, sunday=None):
    """The days of a month, one text for each. names: the font of the line above"""
    days = ('M', 'T', 'W', 'T', 'F', 'S', 'S')
    weeks = calendar.Calendar(first).monthdayscalendar(year, month)
    step, row = w / 7, h / (len(weeks) + 1)
    for i, name in enumerate(days):
        d.ink(name, names or font_name, size * .8, soft, x + step * (i + .5), y + row / 2, v='middle')
    for j, week in enumerate(weeks):
        for i, day in enumerate(week):
            if day:
                d.ink(str(day), font_name, size, sunday if sunday and i == 6 else ink, x + step * (i + .5), y + row * (j + 1.5), v='middle')


# ---- calendars and planners ----

@design
def calendar_photo():
    d = Board(PAGE_A4, '#f4efe6')
    w, h = PAGE_A4
    ink, red = '#1f2420', '#d5472c'
    d.picture('top-ten-1', 0, 0, w, 1240, focus=(.5, .5))
    d.ink('March', EDIT_IT, 430, '#ffffff', w / 2, 860, shadow=(0, 6, '#0f1c14', 30, .5))
    d.ink('2027', SANS, 50, red, w - 110, 1320, 'right', letters=.16)
    d.ink('Be water. Or at least be on time.', EDIT_IT, 58, ink, 110, 1316, 'left')
    month_grid(d, 2027, 3, 90, 1420, w - 180, 850, EDIT, 84, ink, red, SANS, sunday=red)
    d.save('document', 'calendar-march', 200)


@design
def calendar_year():
    d = Board(POSTER, '#f8e9d2')
    ink, red, blue = '#1f2a44', '#e8502f', '#2e5fb3'

    def sun(a):
        for i, c in enumerate(('#f7b733', '#f28c3a', red, '#c8375a')):
            disc(a, W / 2, 720, 640 - i * 130, c)
        box(a, -40, 720, W + 80, 800, '#f8e9d2')
        for i in range(5):
            stroke(a, [(140 + i * 60, 640 + i * 24), (W - 140 - i * 60, 640 + i * 24)], '#f8e9d2', 5 + i * 4, soft=False)
    d.art('Sun', sun, 0)
    d.ink('2027', SOFT, 500, ink, W / 2, 200, fit=1100)
    for m in range(12):
        x, y = 110 + (m % 4) * 394, 800 + (m // 4) * 530
        d.ink(calendar.month_name[m + 1], SURF, 62, (red, blue)[(m + m // 4) % 2], x + 176, y, maxw=350)
        rows = ['Mo  Tu  We  Th  Fr  Sa  Su'] + ['  '.join('%2s' % (day or '') for day in week) for week in calendar.Calendar(0).monthdayscalendar(2027, m + 1)]
        d.words('\n'.join(rows), TYPED, 23, ink, x, y + 96, 'left', spacing=.8)
    d.ink('Three hundred and sixty five chances to go for a walk', GROT, 44, ink, W / 2, 2385, maxw=1500)
    d.save('poster', 'year-2027', 150)


@design
def day_planner():
    d = Board(PAGE_A4, '#fffaf1')
    w, h = PAGE_A4
    ink, peach, sage = '#37302a', '#ffd9c2', '#dbe5d3'

    def page(a):
        box(a, 90, 480, 700, 1750, peach, 36)
        for i in range(14):
            a.path('M250 %dH750' % (600 + i * 118), 'none', '#ffffff', 5)
        box(a, 840, 480, 724, 560, sage, 36)
        for i in range(3):
            box(a, 890, 640 + i * 124, 58, 58, '#ffffff', 16)
            a.path('M980 %dH1510' % (694 + i * 124), 'none', '#ffffff', 5)
        box(a, 840, 1090, 724, 340, '#fff0c9', 36)
        for i in range(8):
            a.path('M%d 1240h54l-7 110h-40Z' % (884 + i * 82), 'none', '#4f9bd1', 6)
        box(a, 840, 1480, 724, 750, '#ffffff', 36, '#eadfce', 5)
        for i in range(6):
            a.path('M890 %dH1514' % (1690 + i * 88), 'none', '#eadfce', 4)
        a.sprig([(w - 60, 40), (w - 200, 200), (w - 250, 420)], '#9fb08d', 110, 7, .36, 46, thick=6)
    d.art('Page', page, 0, seed=4)
    d.ink('Today is', EDIT_IT, 110, '#d97a50', 96, 110, 'left')
    d.ink('a good day', EDIT, 230, ink, 90, 225, 'left')
    for i in range(14):
        d.ink('%d:00' % (7 + i), GROT, 32, ink, 130, 572 + i * 118, 'left', 'middle')
    for text, y in (('Three things, not ten', 530), ('Water', 1136), ('Small wins and big thoughts', 1530)):
        d.ink(text, EDIT_IT, 70, ink, 890, y, 'left', maxw=620)
    d.save('document', 'day-planner', 200)


@design
def budget_planner():
    d = Board(PAGE_A4, '#eef6ee')
    w, h = PAGE_A4
    green, ink, pink = '#1f7a4d', '#16301f', '#ffb3c7'

    def page(a):
        box(a, 90, 560, w - 180, 300, green, 36)
        for i in range(2):
            a.path('M%d 600V820' % (90 + (i + 1) * (w - 180) / 3), 'none', '#4c9a73', 5)
        for k, x in enumerate((90, 847)):
            box(a, x, 920, 717, 940, '#ffffff', 36)
            for i in range(8):
                a.path('M%d %dH%d' % (x + 44, 1116 + i * 92, x + 673), 'none', '#dce9dd', 4)
        box(a, 90, 1910, w - 180, 320, pink, 36)
        # a pig for coins
        x, y = 1330, 330
        disc(a, x, y, 170, pink, ry=136)
        disc(a, x + 150, y - 10, 64, pink)
        disc(a, x + 196, y + 6, 32, '#ff8fab', ry=40)
        for q in (-10, 14):
            disc(a, x + 192 + q * .7, y + 4, 6, '#a23b58', ry=9)
        disc(a, x + 130, y - 42, 10, ink)
        poly(a, [(x + 90, y - 110), (x + 140, y - 160), (x + 150, y - 90)], '#ff8fab')
        for q in (-100, -40, 50, 100):
            box(a, x + q - 20, y + 90, 40, 80, pink, 12)
        box(a, x - 60, y - 136, 90, 12, '#a23b58', 6)
        disc(a, x - 16, y - 196, 52, '#ffc93c', '#e0a51c', 8)
        loops(a, x - 210, y - 10, 46, 16, 2, pink, 12)
    d.art('Page', page, 0)
    d.ink('Where did\nit go?', SOFT, 210, green, 90, 110, 'left', spacing=-.16)
    for i, (title, n) in enumerate((('Came in', '€'), ('Went out', '€'), ('Still here', '€'))):
        x = 90 + (w - 180) / 6 * (2 * i + 1)
        d.ink(title, GROT, 40, '#cfeedd', x, 612)
        d.ink(n + ' ............', GROT, 62, '#ffffff', x, 720)
    for x, title, rows in ((90, 'Had to', ('Rent', 'Electricity', 'Food', 'Phone', 'Bus', 'The cat')), (847, 'Wanted to', ('Coffee out', 'That one shirt', 'Books', 'Plants, again', 'A gift'))):
        d.ink(title, SURF, 76, green, x + 44, 962, 'left')
        for i, row in enumerate(rows):
            d.ink(row, GROT_TEXT, 38, ink, x + 48, 1162 + i * 92, 'left', 'middle')
            d.ink('€', GROT_TEXT, 38, ink, x + 668, 1162 + i * 92, 'right', 'middle')
    d.ink('Next month I will', SURF, 72, '#8a2344', 140, 1960, 'left')
    d.rect(140, 2160, w - 280, 5, '#8a2344', 'Line')
    d.save('document', 'budget', 200)


@design
def habit_tracker():
    d = Board(PAGE_A4, '#2a2350')
    w, h = PAGE_A4
    cream = '#fff4e0'
    colors = ('#ff8a6b', '#ffc44d', '#8ee0a8', '#7cc6ff', '#d4a5ff', '#ff9ecb')
    habits = ('Water before coffee', 'Ten pages', 'A walk, any walk', 'In bed by eleven', 'Call someone', 'No phone at dinner')

    def page(a):
        for k in range(6):
            x, y = 90 + (k % 2) * 757, 560 + (k // 2) * 540
            box(a, x, y, 717, 496, '#373066', 40)
            for i in range(31):
                disc(a, x + 72 + (i % 8) * 82, y + 190 + (i // 8) * 76, 28, colors[k] if i < (12, 9, 17, 6, 14, 10)[k] and i % 5 != 3 else 'none', colors[k], 5)
        for x, y, r in ((1380, 200, 60), (1500, 330, 34), (1270, 330, 26)):
            twinkle(a, x, y, r, colors[1])
    d.art('Page', page, 0)
    d.ink('Small things,', SOFT, 180, cream, 90, 120, 'left')
    d.ink('every day', SURF, 200, colors[1], 90, 300, 'left')
    for k, text in enumerate(habits):
        d.ink(text, GROT, 46, cream, 90 + (k % 2) * 757 + 46, 560 + (k // 2) * 540 + 82, 'left', 'middle', maxw=620)
    d.ink('A missed day is only a day.', EDIT_IT, 66, cream, w / 2, 2226)
    d.save('document', 'habit-tracker', 200)


@design
def meal_plan():
    d = Board(PAGE_A4, '#fff6e6')
    w, h = PAGE_A4
    red, green, ink = '#e2492f', '#4c8a50', '#3a2218'

    def page(a):
        for i in range(23):
            if i % 2 == 0:
                box(a, i * 76, 0, 76, 90, red)
        for i in range(7):
            y = 540 + i * 190
            box(a, 90, y, 980, 164, '#ffffff', 26, '#f0dcc0', 4)
            a.path('M330 %dv104' % (y + 30), 'none', '#f0dcc0', 4)
        box(a, 1120, 540, 444, 1304, '#dcebd3', 26)
        for i in range(11):
            box(a, 1160, 700 + i * 98, 42, 42, '#ffffff', 10)
            a.path('M1226 %dH1520' % (742 + i * 98), 'none', '#ffffff', 5)
        # vegetables at the foot
        for x, y, t in ((200, 2150, -12), (330, 2170, 9)):
            a.group(lambda: (a.shape([(-44, -110), (44, -110), (30, 40), (0, 150), (-30, 40)], '#f08a2c'), [a.leaf(0, -106, q, 120, green, .3, .1, half=False) for q in (-120, -90, -60)], [a.path('M%d %dh26' % (-26 + 20 * (k % 2), -60 + k * 42), 'none', '#d06f18', 5) for k in range(4)]), 'translate(%d %d) rotate(%d)' % (x, y, t))
        for x, s in ((560, 92), (730, 76)):
            disc(a, x, 2190, s, red)
            disc(a, x - s * .36, 2190 - s * .36, s * .2, light(red, .5))
            for q in range(5):
                a.leaf(x, 2190 - s * .9, q * 72, s * .5, green, .36, half=False)
        mushroom(a, 940, 2240, 110)
        a.lemon(1150, 2190, 210, '#f4c83c', 12)
        a.lemon(1330, 2220, 150, '#f4c83c', 0, True)
        for q in range(7):
            disc(a, 1480 + (q % 3) * 44, 2160 + (q // 3) * 44, 30, '#7b4a9a')
    d.art('Page', page, 0, seed=8)
    d.ink('What is for', SOFT, 150, ink, 90, 170, 'left')
    d.ink('dinner?', SURF, 240, red, 800, 215, 'left', maxw=760)
    for i, (day, food) in enumerate((('Monday', 'Something with pasta'), ('Tuesday', 'The other pasta'), ('Wednesday', 'Soup, so we feel better'), ('Thursday', 'Leftovers, renamed'), ('Friday', 'Pizza, obviously'), ('Saturday', 'We will see'), ('Sunday', 'At grandma’s'))):
        y = 622 + i * 190
        d.ink(day, GROT, 38, green, 126, y, 'left', 'middle', maxw=190)
        d.ink(food, HAND, 68, ink, 370, y, 'left', 'middle', maxw=660)
    d.ink('To buy', SURF, 78, green, 1160, 575, 'left')
    d.save('document', 'meal-plan', 200)


# ---- postcards ----

@design
def postcard_greetings():
    d = Board(POSTCARD, '#ffe2a8')
    w, h = POSTCARD
    red, teal, cream = '#e4472e', '#137a7f', '#fff5dc'

    def back(a):
        box(a, 0, 0, w, h, cream)
        box(a, 44, 44, w - 88, h - 88, gradient(a, ['#1a8d96', '#7ccbb8', '#ffe2a0'], 90, (0, 44, w, h - 88)))
        clipped(a, box_path(44, 44, w - 88, h - 88), lambda: (disc(a, 1420, 300, 130, '#ffd35c'),
                hills(a, 950, 70, '#2f8f6b', 4, h, .5), hills(a, 1050, 50, '#1f6f58', 3, h, 1.6)))
    d.art('Back', back, 0)
    d.ink('Greetings from', SURF, 150, cream, 110, 110, 'left')
    layer = d.ink('THE SEA', ANTON, 560, red, w / 2, 370, fit=1560)
    d.dress(layer, 'SPLICE')
    d.ink('the food is better than the photos', GROT, 52, cream, w / 2, 1065)
    d.save('card', 'postcard-sea', 300)


@design
def postcard_photo():
    d = Board(POSTCARD, '#fffdf7')
    w, h = POSTCARD
    for i, (name, f) in enumerate((('month-in-photos-7', (.5, .5)), ('venice-by-night-1', (.5, .6)), ('kyoto-1', (.5, .5)), ('month-in-photos-5', (.5, .5)))):
        d.picture(name, 50 + (i % 2) * 860, 50 + (i // 2) * 560, 840, 540, focus=f)
    d.art('Label', lambda a: a.path(ticket_path(900, 330, 0, 450, 1, 450, 435), '#fffdf7'), 0)
    d.ink('Still not', EDIT_IT, 110, '#c93a24', w / 2, 470)
    d.ink('coming home', EDIT, 150, '#1f2a33', w / 2, 590, maxw=820)
    d.save('card', 'postcard-four-places', 300)


@design
def postcard_back():
    d = Board(POSTCARD, '#fbf4e4')
    w, h = POSTCARD
    red, blue, ink = '#d8402f', '#24559c', '#2a2a33'

    def back(a):
        k, s = 0, 46
        for side in range(2):
            y = 0 if side == 0 else h - 34
            for i in range(-1, int(w / s) + 2):
                poly(a, [(i * s, y + 34), (i * s + 22, y), (i * s + 22 + s / 2, y), (i * s + s / 2, y + 34)], (red, blue)[i % 2])
        for side in range(2):
            x = 0 if side == 0 else w - 34
            box(a, x, 34, 34, h - 68, '#fbf4e4')
            for i in range(0, int(h / s) + 2):
                poly(a, [(x, i * s + 22), (x + 34, i * s), (x + 34, i * s + s / 2), (x, i * s + 22 + s / 2)], (red, blue)[i % 2])
        a.path('M900 130V1070', 'none', ink, 4)
        for i in range(4):
            a.path('M980 %dH1690' % (690 + i * 110), 'none', ink, 3)
        box(a, 1430, 120, 260, 320, '#ffffff', 0, '#cfc3a8', 4, 1, 0)
        a.path(scallop(1440, 130, 240, 300, 30), '#ffffff', '#cfc3a8', 3)
        box(a, 1466, 156, 188, 248, '#9fd3c7')
        clipped(a, box_path(1466, 156, 188, 248), lambda: (disc(a, 1600, 220, 34, '#ffd35c'), hills(a, 330, 20, '#3d8a6c', 2, 410), cat(a, 1550, 352, 54, '#e8893a')))
        arcs(a, 1330, 280, 84, 26, 2, [ink], 5)
        for i in range(4):
            squiggle(a, 1250, 250 + i * 24, 190, 7, 8, ink, 4)
    d.art('Back', back, 0, seed=2)
    d.ink('Dear you,', SURF, 110, blue, 110, 130, 'left')
    d.ink('the sun is out, the coffee is\nsmall and strong, and today\na cat followed me for three\nstreets. I did not stop it.\n\nWish you were here, but\nonly after I finish this cake.', HAND, 58, ink, 114, 320, 'left', spacing=.12)
    d.ink('Me', SURF, 96, red, 620, 940, 'left')
    for i, text in enumerate(('Your Friend', '12 Main Street', 'Your Town')):
        d.ink(text, HAND, 66, ink, 990, 680 + i * 110, 'left', 'foot')
    d.save('card', 'postcard-back', 300)


# ---- cards for feasts ----

@design
def valentine_toast():
    d = Board(CARD, '#ff8fa8')
    w, h = CARD
    ink, cream, red = '#5a1228', '#fff3e6', '#e3263f'

    def toast(a):
        for i in range(8):
            for j in range(11):
                if (i + j) % 2 == 0:
                    a.path(heart_path(100 + i * 186, 90 + j * 200, 30), '#ff9fb5')
        for x, t, face in ((500, -9, 0), (1000, 9, 1)):
            def one():
                a.path('M-230 -70C-330 -190 -220 -300 -90 -290H90C220 -300 330 -190 230 -70V240q0 50 -50 50H-180q-50 0 -50 -50Z', '#b9692f')
                a.path('M-198 -76C-290 -170 -190 -262 -84 -256H84C190 -262 290 -170 198 -76V226q0 34 -34 34H-164q-34 0 -34 -34Z', '#f6cf8e')
                if face == 0:
                    poly(a, [(-100, -120), (110, -140), (130, 60), (-90, 76)], '#ffe86b')
                else:
                    a.shape([(-130, -120), (0, -180), (130, -130), (150, 20), (60, 90), (-80, 80), (-150, 10)], red)
                for s in (-1, 1):
                    disc(a, s * 62, -20, 15, ink)
                    disc(a, s * 104, 22, 24, '#ff7a90', opacity=.8)
                a.path('M-24 8q24 32 48 0', 'none', ink, 10)
                for s in (-1, 1):
                    stroke(a, [(s * 120, 290), (s * 110, 370), (s * 150, 378)], ink, 13, soft=False)
            a.group(one, 'translate(%d 1180) rotate(%d)' % (x, t))
        a.path(heart_path(750, 830, 74), red)
        stroke(a, [(716, 1180), (750, 1210), (786, 1180)], ink, 13)
    d.art('Toast', toast, 0)
    d.ink('You are', SOFT, 210, cream, w / 2, 170)
    d.ink('my butter half', SURF, 190, ink, w / 2, 400, maxw=1280)
    d.ink('HAPPY VALENTINE’S DAY', GROT, 56, cream, w / 2, 1800)
    d.ink('from the other piece of toast', EDIT_IT, 78, ink, w / 2, 1890)
    d.save('card', 'butter-half', 300)


@design
def fathers_day():
    d = Board(CARD, '#1f4e5f')
    w, h = CARD
    cream, orange, ink = '#f8ecd4', '#f2833a', '#12303b'

    def tools(a):
        box(a, 90, 90, w - 180, h - 180, 'none', 30, cream, 7)
        for i in range(17):
            for j in range(12):
                disc(a, 190 + i * 70, 1040 + j * 76, 8, '#17404e')
        # hammer
        a.group(lambda: (box(a, -30, -40, 60, 620, orange, 24), box(a, -30, 120, 60, 22, dark(orange, .2)), a.path('M-170 -130H120q50 0 50 60v30H-170Z', cream), a.path('M-170 -130l-60 40v50h60Z', cream)), 'translate(420 1210) rotate(-8)')
        # wrench
        a.group(lambda: (box(a, -34, -10, 68, 520, cream, 30), disc(a, 0, -70, 112, cream), poly(a, [(-44, -200), (44, -200), (44, -70), (-44, -70)], '#1f4e5f'), disc(a, 0, 470, 22, '#1f4e5f')), 'translate(760 1260)')
        # a fine tie, hung with the tools
        a.group(lambda: (poly(a, [(-60, -90), (60, -90), (38, 20), (-38, 20)], orange), poly(a, [(-38, 20), (38, 20), (100, 470), (0, 580), (-100, 470)], orange),
                         [poly(a, [(-96 + 0, 180 + k * 130), (96, 110 + k * 130), (96, 150 + k * 130), (-96, 220 + k * 130)], cream, opacity=.0) for k in range(3)], [disc(a, q, 120 + k * 90, 15, cream) for k in range(4) for q in ((-22, 22) if k % 2 else (0,))]), 'translate(1100 1190) rotate(6)')
    d.art('Tools', tools, 0)
    d.ink('You can fix', SOFT, 180, cream, w / 2, 210, maxw=1180)
    d.ink('anything', SURF, 300, orange, w / 2, 400)
    d.ink('except the printer', EDIT_IT, 110, cream, w / 2, 820)
    d.ink('HAPPY FATHER’S DAY', GROT, 60, cream, w / 2, 1880)
    d.save('card', 'fix-anything', 300)


@design
def get_well():
    d = Board(CARD, '#dff0e4')
    w, h = CARD
    green, red, ink = '#2f7a59', '#e5533b', '#244236'

    def soup(a):
        disc(a, w / 2, 1820, 620, '#c3e0cc', ry=90)
        bear(a, w / 2, 900, 300)
        a.path('M%d 1240H%dQ%d 1780 %d 1790H%dQ%d 1780 %d 1240Z' % (w / 2 - 480, w / 2 + 480, w / 2 + 470, w / 2 + 230, w / 2 - 230, w / 2 - 470, w / 2 - 480), red)
        a.path('M%d 1240H%dq-6 70 -16 110H%dq-12 -50 -16 -110Z' % (w / 2 - 480, w / 2 + 480, w / 2 - 464), '#ffffff', opacity=.9)
        for i in range(9):
            a.path(heart_path(w / 2 - 400 + i * 100, 1296, 24), red)
        disc(a, w / 2, 1240, 480, '#ffffff', ry=82)
        disc(a, w / 2, 1244, 436, '#f6b64a', ry=64)
        for x, y, c in ((-260, -14, '#f0832e'), (-120, 22, '#f0832e'), (60, -26, '#f0832e'), (230, 16, '#f0832e')):
            disc(a, w / 2 + x, 1244 + y, 36, c, ry=17)
        for x, y, t in ((-190, 26, 20), (-30, -22, -30), (150, 26, 10), (310, -8, 40)):
            a.leaf(w / 2 + x, 1244 + y, t, 50, green, .5, half=False)
        # paws on the rim
        for s in (-1, 1):
            disc(a, w / 2 + s * 250, 1210, 74, '#9a6340', ry=56)
    d.art('Soup', soup, 0)
    d.ink('Get well', SOFT, 250, green, w / 2, 170)
    d.ink('soon, or at least', EDIT_IT, 92, ink, w / 2, 450)
    d.ink('stay for the soup', SURF, 108, ink, w / 2, 1890)
    d.save('card', 'get-well-soup', 300)


@design
def sympathy():
    d = Board(CARD, '#f1ede6')
    w, h = CARD
    ink = '#3d4440'

    def branch(a):
        a.eucalyptus([(1180, 2160), (1100, 1700), (900, 1280), (760, 900)], '#9fb0a2', 120, 15, '#8f8a78', 7)
        a.eucalyptus([(1330, 2160), (1290, 1820), (1200, 1540)], '#b7c4b6', 100, 9, '#a39d8a', 6)
        for x, y, s in ((1080, 1830, 210), (1280, 1660, 150), (890, 1990, 170)):
            a.anemone(x, y, s, '#fffdf8')
    d.art('Branch', branch, 1.0, seed=6)
    d.ink('With you,', EDIT, 200, ink, 130, 260, 'left')
    d.ink('quietly', EDIT_IT, 290, '#7d9183', 130, 460, 'left')
    d.ink('There are no right words.\nSo here are a few flowers,\nand a door that is open.', GROT_TEXT, 46, ink, 136, 920, 'left', spacing=.3)
    d.ink('ANA & TOM', SANS, 36, ink, 136, 1900, 'left', letters=.24)
    d.save('card', 'with-you', 300)


@design
def baby_photo():
    d = Board(CARD, '#fbe3d6')
    w, h = CARD
    ink, rose = '#5b3a34', '#d9785f'

    def rainbow(a):
        arcs(a, w / 2, 1120, 470, 62, 4, ['#f2b8a2', '#e9967a', '#d9785f', '#b9c7a5'], 50, 180, 360)
        for s in (-1, 1):
            cloud(a, w / 2 + s * 560, 1150, 130, '#ffffff')
        for x, y, r in ((180, 300, 26), (w - 190, 350, 32), (w - 120, 620, 18), (120, 560, 16)):
            twinkle(a, x, y, r * 1.5, '#e9967a')
    d.art('Rainbow', rainbow, 0)
    d.picture('birthday-story-1', w / 2 - 400, 720, 800, 800, 'ellipse', (22, '#ffffff'))
    d.ink('Hello, world', SURF, 170, rose, w / 2, 190)
    d.ink('Biscuit', GLOOCK, 260, ink, w / 2, 1580)
    for i, (title, text) in enumerate((('born', '14 May'), ('weight', '3.2 kg'), ('likes', 'naps'))):
        x = 360 + i * 390
        d.ink(title, EDIT_IT, 56, rose, x, 1850)
        d.ink(text, GROT, 52, ink, x, 1920)
    d.save('card', 'hello-world', 300)


@design
def graduation_photo():
    d = Board(CARD, '#111a2e')
    w, h = CARD
    gold, cream = '#e6b84c', '#fdf6e6'
    d.picture('front-page-1', 130, 130, w - 260, 1180, 40, focus=(.5, .5))

    def caps(a):
        confetti(a, [gold, cream, '#4f7bd9'], 60, 0, 0, w, h, 24, (150, 150, w - 300, 1900))
        box(a, 130, 1180, w - 260, 760, '#111a2e')

        def cap():
            poly(a, [(-210, 0), (0, -92), (210, 0), (0, 92)], '#0a1020')
            poly(a, [(-210, 0), (0, -92), (210, 0), (0, 92)], 'none', gold, 7)
            a.path('M-116 46V132Q0 200 116 132V46L0 96Z', '#0a1020', gold, 7)
            stroke(a, [(0, 0), (150, 34), (158, 150)], gold, 9, soft=False)
            poly(a, [(144, 146), (172, 146), (182, 216), (134, 216)], gold)
        a.group(cap, 'translate(%d 1180) rotate(-7)' % (w / 2))
    d.art('Cap', caps, 0, seed=5)
    d.ink('She did', EDIT, 220, cream, w / 2, 1390)
    d.ink('the homework', EDIT_IT, 220, gold, w / 2, 1580, maxw=1180)
    d.ink('MARA POP  ·  CLASS OF 2027', SANS, 46, cream, w / 2, 1840, letters=.16)
    d.save('card', 'did-the-homework', 300)


@design
def halloween_party():
    d = Board(CARD, '#2a1340')
    w, h = CARD
    orange, cream, lime = '#ff8a24', '#fff0d6', '#a6e84a'

    def night(a):
        box(a, 0, 0, w, h, gradient(a, ['#1b0b2e', '#4a1f63', '#b5482f']))
        disc(a, 1080, 560, 300, '#ffe6a6')
        disc(a, 1000, 480, 40, '#f2d184')
        disc(a, 1170, 640, 56, '#f2d184')
        for x, y, s in ((1240, 330, 64), (980, 800, 70), (330, 900, 60)):
            bat(a, x, y, s, '#1b0b2e')
        hills(a, 1640, 60, '#1b0b2e', 3, h + 40)
        # a crooked house
        poly(a, [(960, 1640), (980, 1120), (1220, 1120), (1260, 1640)], '#120720')
        poly(a, [(920, 1140), (1090, 860), (1290, 1130)], '#120720')
        box(a, 1190, 900, 50, 160, '#120720')
        for x, y in ((1020, 1220), (1130, 1220), (1020, 1400)):
            box(a, x, y, 66, 90, '#ffc94d', 30)
        box(a, 1130, 1450, 84, 190, '#ffc94d', 40)
        for x, y, s, f in ((230, 1830, 190, '#ffd35c'), (1290, 1880, 170, '#ffd35c'), (560, 1930, 130, '#ffd35c')):
            pumpkin(a, x, y, s, orange, f)
    d.art('Night', night, 0, seed=3)
    d.dress(d.ink('Boo', BALOO, 420, lime, 110, 190, 'left', letters=.02), 'DRIP')
    d.ink('is the dress code', SURF, 104, cream, 120, 660, 'left', maxw=760)
    d.ink('31 October\nfrom 8 until\nthe candy ends', GROT, 72, cream, 120, 1000, 'left', spacing=-.02)
    d.ink('13 Hill Road.\nThe door is open.\nIt is always open.', EDIT_IT, 74, orange, 120, 1290, 'left', spacing=-.06)
    d.save('card', 'boo-party', 300)


@design
def thanksgiving():
    d = Board(CARD, '#7a2f1d')
    w, h = CARD
    cream, gold = '#fbead0', '#eeb049'

    def leaves(a):
        r = a.r
        for i in range(110):
            t = i * 360 / 110 + r.uniform(-4, 4)
            p = polar(w / 2, h / 2, t, 1)
            x, y = w / 2 + (p[0] - w / 2) * r.uniform(560, 760), h / 2 + (p[1] - h / 2) * r.uniform(850, 1060)
            a.leaf(x, y, r.uniform(0, 360), r.uniform(150, 240), r.choice(('#d9642c', gold, '#a8481f', '#8c8a3a', '#e3893a')), .44, .1, vein='#7a2f1d')
        for x, y, s in ((210, 330, 120), (1300, 1800, 130)):
            pumpkin(a, x, y, s, '#ee8a35')
        a.path(ring_path(w / 2, h / 2, 560, 780), cream)
        a.path(ring_path(w / 2, h / 2, 530, 750), 'none', '#c2592b', 5)
    d.art('Leaves', leaves, 0, seed=11)
    d.ink('Come hungry,', EDIT_IT, 130, '#7a2f1d', w / 2, 560)
    d.ink('leave', SOFT, 260, '#c2592b', w / 2, 740)
    d.ink('slowly', SURF, 230, '#7a2f1d', w / 2, 980, maxw=900)
    d.ink('THANKSGIVING DINNER', SANS, 40, '#7a2f1d', w / 2, 1330, letters=.16)
    d.ink('Thursday, 4 pm, at ours', GROT, 50, '#7a2f1d', w / 2, 1410)
    d.ink('Bring elastic trousers', EDIT_IT, 62, '#c2592b', w / 2, 1500)
    d.save('card', 'come-hungry', 300)


@design
def easter_lunch():
    d = Board(CARD, '#fff3b8')
    w, h = CARD
    green, pink, blue = '#4b8b57', '#f2789f', '#5aa9dd'

    def meadow(a):
        disc(a, w / 2, 900, 560, '#ffe27a')
        rabbit(a, w / 2, 1210, 270, '#ffffff')
        hills(a, 1450, 60, '#8cc97f', 2, h + 40)
        for i, (x, y, s, c, t) in enumerate(((220, 1600, 120, pink, -14), (480, 1700, 140, blue, 8), (1030, 1700, 140, '#ff9f5a', -8), (1290, 1600, 120, '#a98be0', 14), (750, 1740, 150, '#ffd23f', 0))):
            egg(a, x, y, s, c, ['#ffffff', light(c, .5), '#ffffff'], t)
        for i in range(70):
            x = i * 22
            a.line([(x, h + 20), (x + a.r.uniform(-16, 16), h - a.r.uniform(170, 330))], 16, 3, green if i % 2 else '#6fb36c')
        for x, y, s in ((130, 1900, 100), (370, 1960, 84), (640, 1930, 96), (930, 1960, 88), (1160, 1920, 100), (1390, 1950, 90)):
            a.daisy(x, y, s)
    d.art('Meadow', meadow, 0, seed=2)
    d.ink('Some bunny', SOFT, 170, green, w / 2, 130, maxw=1260)
    d.ink('made lunch', SURF, 210, pink, w / 2, 320, maxw=1260)
    d.ink('Easter Sunday, 1 pm, in the garden', GROT, 54, green, w / 2, 590)
    d.save('card', 'some-bunny', 300)


@design
def anniversary_years():
    d = Board(CARD, '#0e1a14')
    w, h = CARD
    gold, cream = '#dcb661', '#f7eeda'
    d.picture('wedding-newspaper-1', 250, 250, 1000, 1000, 'ellipse', (12, gold), gray=True)

    def lines(a):
        box(a, 70, 70, w - 140, h - 140, 'none', 0, gold, 5)
        box(a, 92, 92, w - 184, h - 184, 'none', 0, gold, 2)
        laurel(a, w / 2, 750, 590, gold, 13)
    d.art('Lines', lines, 0)
    d.ink('fifty', EDIT_IT, 420, cream, w / 2, 1130, shadow=(0, 6, '#0e1a14', 30, .8))
    d.ink('YEARS OF SHARING ONE BLANKET', SANS, 44, gold, w / 2, 1590, letters=.14, maxw=1200)
    d.ink('Elena & Ion', GLOOCK, 130, cream, w / 2, 1690)
    d.ink('5 June 2027, 5 pm, same restaurant', GROT_TEXT, 46, cream, w / 2, 1870)
    d.save('card', 'fifty-years', 300)


@design
def recipe_card():
    d = Board(WIDE_CARD, '#fff8ea')
    w, h = WIDE_CARD
    red, ink = '#d9412f', '#3b2018'

    def page(a):
        for i in range(29):
            if i % 2 == 0:
                box(a, i * 75, 0, 75, 75, red)
                box(a, i * 75, h - 75, 75, 75, red)
        for i in range(6):
            a.path('M130 %dH860' % (720 + i * 108), 'none', '#efd9b9', 4)
            a.path('M960 %dH1970' % (720 + i * 108), 'none', '#efd9b9', 4)
        a.path('M910 560V1340', 'none', red, 4, dash='4 16')
    d.art('Page', page, 0)
    d.picture('month-in-photos-6', 1480, 150, 490, 360, 30)
    d.ink('From the kitchen of', GROT_TEXT, 40, ink, 130, 150, 'left')
    d.ink('Grandma, and now me', SURF, 130, red, 130, 220, 'left', maxw=1280)
    for i, (title, text) in enumerate((('Feeds', '6, or 4 of us'), ('Takes', '1 hour and gossip'))):
        d.ink(title, GROT, 42, red, 130 + i * 640, 455, 'left')
        d.ink(text, HAND, 60, ink, 290 + i * 640, 448, 'left')
    d.ink('You need', SOFT, 62, ink, 130, 552, 'left')
    d.ink('You do', SOFT, 62, ink, 960, 552, 'left')
    for i, text in enumerate(('3 eggs, warm from the coop', 'flour, until it feels right', '1 cup of sugar, she said two', 'berries, minus the ones you eat', 'butter, do not ask how much')):
        d.ink(text, HAND, 60, ink, 134, 706 + i * 108, 'left', 'foot', maxw=720)
    for i, text in enumerate(('Beat the eggs until your arm complains.', 'Add everything else, in any order.', 'Forty minutes in the oven. No peeking.', 'Peek.', 'Let it cool. Fail at letting it cool.')):
        d.ink(text, HAND, 60, ink, 964, 706 + i * 108, 'left', 'foot', maxw=1000)
    d.save('card', 'recipe-card', 300)


# ---- for school ----

@design
def worksheet_count():
    d = Board(PAGE_A4, '#ffffff')
    w, h = PAGE_A4
    ink = '#22305a'
    colors = ('#ff7a6b', '#ffc23d', '#5cc08b', '#5aa9f0', '#b184f0')

    def page(a):
        box(a, 0, 0, w, 420, '#ffe9a8')
        cloud(a, 1380, 110, 100, '#ffffff')
        cloud(a, 1130, 60, 66, '#ffffff')
        for i, draw in enumerate((lambda x, y: air_balloon(a, x, y, 62, [colors[0], '#ffffff']), lambda x, y: a.path(star_path(x, y, 58), colors[1]), lambda x, y: cat(a, x, y, 50, colors[1]), lambda x, y: egg(a, x, y, 58, colors[3], ['#ffffff', colors[1]]), lambda x, y: a.path(heart_path(x, y, 50), colors[0]))):
            y = 660 + i * 300
            box(a, 90, y - 120, w - 180, 260, '#f7f8fd', 40)
            for k in range((3, 5, 4, 6, 2)[i]):
                draw(190 + k * 150, y + 4)
            box(a, w - 300, y - 72, 160, 160, '#ffffff', 26, colors[i], 9)
        rabbit(a, 1500, 300, 110)
    d.art('Page', page, 0)
    d.ink('How many?', PUFF, 190, ink, 100, 90, 'left')
    d.ink('Count them and write the number', BALOO, 54, ink, 106, 300, 'left')
    d.ink('Name: ..............................', BALOO, 50, ink, 100, 458, 'left')
    d.ink('Well done! Color a star.', BALOO, 56, ink, 100, 2210, 'left', 'middle')
    d.art('Stars', lambda a: [a.path(star_path(1010 + i * 120, 2210, 50), 'none', '#ffc23d', 9) for i in range(5)], 0)
    d.save('document', 'how-many', 200)


@design
def lesson_plan():
    d = Board(PAGE_A4, '#fdf3e3')
    w, h = PAGE_A4
    ink = '#2b2a3a'
    parts = (('Hello', '5 minutes', '#ffb4a2', 'Attendance, and one joke'), ('Remember', '10 minutes', '#ffd98a', 'What we did on Monday.\nWho fed the class plant?'), ('New', '20 minutes', '#b8e0c8', 'Why leaves change color.\nTwo leaves, one glass, some water.'), ('Try', '15 minutes', '#b5d8f5', 'In groups of three. Loud is fine.'), ('Goodbye', '5 minutes', '#dcc8f5', 'One thing we learned, one thing\nwe still do not get.'))

    def page(a):
        box(a, 90, 90, w - 180, 380, ink, 36)
        y = 560
        for i, high in enumerate((210, 270, 430, 300, 270)):
            box(a, 90, y, 380, high, parts[i][2], 30)
            box(a, 490, y, w - 580, high, '#ffffff', 30)
            for k in range(1, int(high / 80) - (1 if i in (1, 2, 4) else 0)):
                a.path('M540 %dH%d' % (y + high - k * 62 + 20, w - 140), 'none', '#eee3d0', 4)
            y += high + 24
        for i, c in enumerate(('#ff8a6b', '#ffc23d', '#5cc08b')):
            a.group(lambda: (box(a, -20, -130, 40, 200, c), poly(a, [(-20, 70), (20, 70), (0, 116)], '#f3d3a4'), box(a, -20, -156, 40, 30, '#f6a5b5', 8)), 'translate(%d 280) rotate(%d)' % (1260 + i * 90, -16 + i * 14))
    d.art('Page', page, 0)
    d.ink('Lesson plan', PUFF, 150, '#fff3dc', 150, 160, 'left')
    d.ink('Science, class 3B, Tuesday', BALOO, 56, '#ffd98a', 156, 352, 'left')
    y = 560
    for (title, time, c, text), high in zip(parts, (210, 270, 430, 300, 270)):
        d.ink(title, PUFF, 62, ink, 136, y + 46, 'left', maxw=300)
        d.ink(time, BALOO, 40, ink, 138, y + 126, 'left')
        d.ink(text, GROT_TEXT, 38, ink, 540, y + 46, 'left', spacing=.08)
        y += high + 24
    d.ink('Bring: leaves, glasses, patience', BALOO, 52, ink, 96, 2226, 'left', 'middle')
    d.save('document', 'lesson-plan', 200)


@design
def comic_page():
    d = Board(PAGE_A4, '#ffffff')
    w, h = PAGE_A4
    ink = '#17171c'

    def panels(a):
        box(a, 0, 0, w, h, '#ffffff')
        for (x, y, ww, hh), c in zip(((70, 300, w - 140, 560), (70, 890, 740, 620), (840, 890, 744, 620), (70, 1540, w - 140, 720)), ('#8fd3ff', '#ffe27a', '#ffb0c4', '#4a3a8c')):
            box(a, x, y, ww, hh, c, 0, ink, 11)
        # one: a cat on a hill
        clipped(a, box_path(76, 306, w - 152, 548), lambda: (disc(a, 1330, 430, 90, '#fff3a0'), cloud(a, 320, 430, 90, '#ffffff'), hills(a, 740, 50, '#7cc77a', 2, 870), cat(a, 480, 690, 110, '#f2a35a')))
        # two: a fish falls from the sky
        clipped(a, box_path(76, 896, 728, 608), lambda: (sunrays(a, 440, 1200, 20, 0, 800, '#ffd23f', .5), a.shape([(270, 1200), (360, 1130), (480, 1136), (570, 1200), (480, 1264), (360, 1270)], '#5aa9dd', stroke=ink, width=8), poly(a, [(560, 1200), (660, 1130), (640, 1200), (660, 1270)], '#3d8bc0', ink, 8), disc(a, 340, 1184, 14, ink)))
        # three: very large eyes
        clipped(a, box_path(846, 896, 732, 608), lambda: cat(a, 1212, 1330, 300, '#f2a35a'))
        # four: night, and a full cat
        clipped(a, box_path(76, 1546, w - 152, 708), lambda: (disc(a, 1380, 1710, 84, '#ffe9a3'), [twinkle(a, x, y, 22, '#ffffff') for x, y in ((200, 1640), (560, 1610), (980, 1660), (1180, 1600), (760, 1700))], hills(a, 2120, 40, '#2f2568', 2, 2270), cat(a, 560, 2000, 150, '#f2a35a'), a.path('M800 2170h180', 'none', '#ffffff', 10), [stroke(a, [(830 + k * 36, 2130), (846 + k * 36, 2210)], '#ffffff', 7) for k in range(4)], poly(a, [(980, 2170), (1040, 2130), (1040, 2210)], '#ffffff'), disc(a, 792, 2170, 24, '#ffffff')))
        # balloons for the words
        for x, y, rx, ry, tx, ty in ((960, 480, 300, 110, 600, 620), (1210, 1000, 300, 74, 1210, 1140), (1120, 1940, 330, 120, 730, 1950)):
            poly(a, [(x - rx * .5, y + ry * .1), (x - rx * .1, y + ry * .8), (tx, ty)], '#ffffff', ink, 8)
            disc(a, x, y, rx, '#ffffff', ink, 8, ry=ry)
            disc(a, x, y, rx - 4, '#ffffff', ry=ry - 4)
    d.art('Panels', panels, 0, seed=3)
    d.dress(d.ink('THE HUNGRY CAT', ANTON, 160, '#ffd23f', w / 2, 90, fit=1240), 'COMIC')
    for text, x, y, ww in (('What a quiet, boring,\nfish-free day.', 960, 480, 470), ('OH.', 1210, 1000, 300), ('I take it back.\nI love the weather.', 1120, 1940, 500)):
        d.ink(text, BALOO, 50, ink, x, y, v='middle', spacing=-.2, maxw=ww)
    d.dress(d.ink('PLOP!', ANTON, 170, '#ff4b3a', 440, 1310, tall=150), 'HALFTONE')
    d.save('document', 'comic-page', 200)


@design
def storyboard():
    d = Board(WIDE_A4, '#20242c')
    w, h = WIDE_A4
    cream, orange = '#f3efe6', '#ff9a3c'
    shots = ('quiet-places-1', 'just-listed-1', 'espresso', 'umbrellas', 'kyoto-1', 'month-in-photos-9')
    texts = (('1', 'Wide. Fog. Nobody.', '4 s'), ('2', 'Inside. A phone rings.', '3 s'), ('3', 'Close. The coffee is cold.', '2 s'), ('4', 'Street. She runs.', '5 s'), ('5', 'A long way down.', '4 s'), ('6', 'Sun. Cut to black.', '6 s'))
    d.ink('Storyboard', GROT, 130, cream, 90, 80, 'left', letters=-.03)
    d.ink('The Phone Call, scene two', GROT_TEXT, 44, orange, w - 90, 130, 'right')
    for i, (photo, (n, text, time)) in enumerate(zip(shots, texts)):
        x, y = 90 + (i % 3) * 733, 290 + (i // 3) * 665
        d.picture(photo, x, y, 693, 390, 14)
        d.art('Number', lambda a, x=x, y=y: disc(a, x + 50, y + 50, 34, orange), 0)
        d.ink(n, GROT, 40, '#20242c', x + 50, y + 50, v='middle')
        d.ink(text, GROT, 40, cream, x, y + 430, 'left', maxw=560)
        d.ink(time, SPACE, 36, orange, x + 693, y + 434, 'right')
        d.rect(x, y + 530, 693, 3, '#4a505c', 'Line')
    d.save('document', 'storyboard', 200)


@design
def yearbook_page():
    d = Board(PAGE_A4, '#ffc93c')
    w, h = PAGE_A4
    ink, blue, cream = '#1a1f3d', '#2f4fd8', '#fff8e8'
    d.art('Back', lambda a: (checker(a, 0, 0, 23, 2, 72, ink), checker(a, 0, h - 144, 23, 2, 72, ink)), 0)
    d.dress(d.ink('CLASS 12B', SLAB, 230, '#c9302c', w / 2, 240, fit=1400), 'VARSITY')
    d.ink('most likely to be late, together', SURF, 84, ink, w / 2, 500)
    people = (('versus-1', 'Andrei', 'most likely to nap', (.5, .5)), ('versus-2', 'Irina', 'will run the world', (.5, .5)), ('weekend-sale-1', 'Daniel', 'knows every lyric', (.5, .02)), ('cv-green-1', 'Ioana', 'drew on every desk', (.5, .5)), ('thirty-days-1', 'Paul', 'forgot his book, daily', (.5, .2)), ('new-episode-1', 'Mara', 'laughed in every exam', (.5, .5)))
    for i, (photo, name, text, f) in enumerate(people):
        x, y = 110 + (i % 3) * 490, 680 + (i // 3) * 740
        d.art('Paper', lambda a, x=x, y=y: (shade(a, x, y, 454, 680, 0, 12, .12), box(a, x, y, 454, 680, cream)), 0)
        d.picture(photo, x + 26, y + 26, 402, 430, focus=f, gray=True)
        d.ink(name, SOFT, 62, blue, x + 227, y + 490)
        d.ink(text, HAND, 46, ink, x + 227, y + 580, maxw=410)
    d.save('document', 'yearbook', 200)
